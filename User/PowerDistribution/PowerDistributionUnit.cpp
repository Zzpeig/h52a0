#include "PowerDistributionUnit.h"
#include "BSP/ParaLog/ParaLog.h"    // paraOpLog_Write / OPLOG_NS_PDU / YearToOffset
#include "SYSTEM/RTC/rtc.h"         // rtc_get_time / DateTimeToSeconds_2000（手工日志时间戳）

PowerDistributionUnit::PowerDistributionUnit()
    : unitIdx_(0), parafatPdu_(NULL),
      enable_(0), name_(0), auth_(0), downType_(0),
      cutoffDate_(0), usage_(0), battKwh_(0), ocThd_(0), ocSyncReq_(false),
      slotA_(0), slotB_(0), slotC_(0), slotD_(0), slotG_(0)
{
    for (uint8_t i = 0; i < 5; i++) { slotTiming_[i] = 0; slotDisclaimer_[i] = 0; }
}

void PowerDistributionUnit::SetRuntimeConfig(PowerDownConfig* cfg)
{
    pdu_.PowerDownManager_config(cfg);
}

uint8_t PowerDistributionUnit::mapDownType(uint8_t t)
{
    switch (t) {
        case 1: return POWER_DOWN_VOLTAGE;
        case 2: return POWER_DOWN_TIME;
        case 3: return POWER_DOWN_BATTERY;
        default: return POWER_DOWN_NO;
    }
}

/* ==================== 槽位写入：字段级操作日志 ====================
   PDU 每路参数按 15 个 32 位槽打包存储，一个槽里常含多个字段。
   原先整槽 setPara(...,0,4) 只留一条"整槽 32 位快照"，日志里读不出改的是哪个字段；
   现改为按字段写入，落日志的 position/val_type 与显示端掩码规则一一对应：
     val_type=1（1字节）：显示 (v >> ((3-position)*8)) & 0xFF
     val_type=2（2字节）：position=0 显示 v>>16，其余 position 显示 v & 0xFFFF
   于是每条记录都能直接读出"第几路-哪个字段-旧值→新值"（名表见 PduOpLog_GetName）。 */

void PowerDistributionUnit::flushByte(uint8_t slot, uint8_t pos, uint32_t val)
{
    /* 1 字节字段：pos 0=bit31-24, 1=bit23-16, 2=bit15-8, 3=bit7-0 */
    if (parafatPdu_) parafatPdu_->setPara(PduParaId(unitIdx_, slot), val, pos, 1);
}

void PowerDistributionUnit::flushHalf(uint8_t slot, uint8_t pos, uint32_t val)
{
    /* 2 字节字段：pos 0=高16位, 1=低16位 */
    if (parafatPdu_) parafatPdu_->setPara(PduParaId(unitIdx_, slot), val, pos, 2);
}

/* 整槽写入但屏蔽 parafat 的自动日志：
   槽内非字节对齐字段（备电电量24位、时段起始/时长11位）无法用 position/val_type 表达，
   改由 pduOpLog() 手工补一条语义记录，避免同一次改动留两条记录（一条整槽原始值 + 一条语义值）。 */
void PowerDistributionUnit::flushSlotQuiet(uint8_t slot, uint32_t val)
{
    if (!parafatPdu_) return;
    parafatPdu_->setOpLogEnabled(false);
    parafatPdu_->setPara(PduParaId(unitIdx_, slot), val, 0, 4);
    parafatPdu_->setOpLogEnabled(true);
}

/* 手工落一条配电单元操作日志（命名空间 OPLOG_NS_PDU）。
   传入值需按显示端掩码规则预置位：
     val_type=1：传 语义值 << ((3-pos)*8)；val_type=2：pos=0 传 语义值 << 16，其余 pos 传 原值 */
void PowerDistributionUnit::pduOpLog(uint8_t slot, uint32_t oldVal, uint32_t newVal,
                                     uint8_t pos, uint8_t type)
{
    uint32_t ts_min = 0;
    uint32_t ts_sec = 0;
    DateTimeStruct dt = {0};
    uint8_t week = 0, rtc_year = 0;

    rtc_get_time(&dt.hour, &dt.minute, &dt.second, 0);
    rtc_get_date(&rtc_year, &dt.month, &dt.day, &week);
    dt.year = (uint16_t)(rtc_year + 2000);
    if (DateTimeToSeconds_2000(&dt, &ts_sec)) {
        uint32_t offset = YearToOffset(G_TS_BASE_YEAR);
        if (ts_sec >= offset) ts_min = (ts_sec - offset) / 60;
    }
    paraOpLog_Write((uint8_t)PduParaId(unitIdx_, slot), oldVal, newVal,
                    ts_min, pos, type, OPLOG_NS_PDU);
}



/* 定时/免责某段写入：按字段落日志
   - 使能位在槽内 bit31-24：1 字节即可精确表达（position=0，自动日志）
   - 起始/时长是 11 位位域：静默写整槽 + 手工语义记录
       起始 → position=1/val_type=2（原值=分钟，显示端取低16位）
       时长 → position=2/val_type=2（同上） */
void PowerDistributionUnit::flushSchedule(uint8_t slot, uint32_t oldWord, uint32_t newWord)
{
    uint8_t  oldEn, newEn;
    uint16_t oldStart, newStart, oldDur, newDur;

    if (oldWord == newWord) return;
    UnpackSchedule(oldWord, &oldEn, &oldStart, &oldDur);
    UnpackSchedule(newWord, &newEn, &newStart, &newDur);

    if (oldEn != newEn) flushByte(slot, 0, newEn ? 1u : 0u);

    if (oldStart != newStart || oldDur != newDur) {
        flushSlotQuiet(slot, newWord);
        if (oldStart != newStart) pduOpLog(slot, oldStart, newStart, 1, 2);
        if (oldDur   != newDur)   pduOpLog(slot, oldDur,   newDur,   2, 2);
    }
}

void PowerDistributionUnit::applySchedules()
{
    for (uint8_t i = 0; i < 5; i++) {
        uint8_t en; uint16_t start, dur;
        UnpackSchedule(slotTiming_[i], &en, &start, &dur);
        if (en) {
            PowerDownSchedule s; s.en = 1; s.hour = (uint8_t)(start / 60); s.minute = (uint8_t)(start % 60); s.duration = dur;
            pdu_.addTimerSchedule(i, s);
            pdu_.setScheduleEnable(i, false, true);
        }
        UnpackSchedule(slotDisclaimer_[i], &en, &start, &dur);
        if (en) {
            PowerDownSchedule s; s.en = 1; s.hour = (uint8_t)(start / 60); s.minute = (uint8_t)(start % 60); s.duration = dur;
            pdu_.addDisclaimerSchedule(i, s);
            pdu_.setScheduleEnable(i, true, true);
        }
    }
}

void PowerDistributionUnit::loadFromFlash()
{
    if (!parafatPdu_) return;
    uint32_t v;
    // A: 时间 + 电压
    if (parafatPdu_->getPara(PduParaId(unitIdx_, PDU_SLOT_A), &v) == GET_PARA_OK) {
        slotA_ = v;
        pdu_.setTimeDelay((uint16_t)(v & PDU_A_TIME_MASK));
        pdu_.setVoltageDown((uint16_t)(v >> PDU_A_VOLT_SHIFT));
    }
    // B: 使能 + 名称 + 授权 + 类型
    if (parafatPdu_->getPara(PduParaId(unitIdx_, PDU_SLOT_B), &v) == GET_PARA_OK) {
        slotB_ = v;
        enable_   = (uint8_t)((v >> PDU_B_EN_SHIFT)   & 0xFF);
        name_     = (uint8_t)((v >> PDU_B_NAME_SHIFT)  & 0xFF);
        auth_     = (uint8_t)((v >> PDU_B_AUTH_SHIFT)  & 0xFF);
        downType_ = (uint8_t)((v >> PDU_B_TYPE_SHIFT)  & 0xFF);
        pdu_.SetChannelAuth(auth_);
        pdu_.setMode(mapDownType(downType_));
    }
    // C: 截止日期
    if (parafatPdu_->getPara(PduParaId(unitIdx_, PDU_SLOT_C), &v) == GET_PARA_OK) {
        slotC_ = v; cutoffDate_ = v;
    }
    // D: 恢复电压 + 过流阈值
    if (parafatPdu_->getPara(PduParaId(unitIdx_, PDU_SLOT_D), &v) == GET_PARA_OK) {
        slotD_ = v;
        pdu_.setVoltageUp((uint16_t)(v & PDU_D_RECOVER_MASK));
        ocThd_ = (uint16_t)(v >> PDU_D_OC_SHIFT);
    }
    // G: 用途 + 备电电量KWH
    if (parafatPdu_->getPara(PduParaId(unitIdx_, PDU_SLOT_G), &v) == GET_PARA_OK) {
        slotG_ = v;
        usage_   = (uint8_t)(v & PDU_G_USAGE_MASK);
        battKwh_= (v >> PDU_G_ENERGY_SHIFT) & PDU_G_ENERGY_MASK;
        // 下电类型=03H(备电电量)的实际执行需 batteryLevel 指针支撑，由 SetRuntimeConfig 后续接入；此处仅持久化
    }
    // E / F: 定时 / 免责
    for (uint8_t i = 0; i < 5; i++) {
        if (parafatPdu_->getPara(PduParaId(unitIdx_, (uint8_t)(PDU_SLOT_T0 + i)), &v) == GET_PARA_OK) slotTiming_[i] = v;
        if (parafatPdu_->getPara(PduParaId(unitIdx_, (uint8_t)(PDU_SLOT_F0 + i)), &v) == GET_PARA_OK) slotDisclaimer_[i] = v;
    }
    applySchedules();
}

void PowerDistributionUnit::Init(uint8_t unitIdx, ParaFat* pdu)
{
    unitIdx_ = unitIdx;
    parafatPdu_ = pdu;
    /* 日志命名空间标签：必须放在 parafatPdu.initParaData() 之后设置
       （initParaData 会把 m_opLogNs 复位为 0=主参数）；本函数在 InitAllFunAndPara 中
       紧接 initParaData/loadParaFromFlash 调用，故此处设置有效，12 路重复写同值无害 */
    if (parafatPdu_) parafatPdu_->setOpLogNamespace(OPLOG_NS_PDU);
    loadFromFlash();
}

int PowerDistributionUnit::SetParamByCmd(uint8_t cmdType, float val)
{
    if (!parafatPdu_) return -1;
    uint32_t iv = *(uint32_t*)&val;     // 协议层 4 字节（浮点按位转，用于日期等整型语义）
    uint16_t u = (uint16_t)val;
    uint8_t  b = (uint8_t)val;
    switch (cmdType) {
        /* 值未变则只更新内存/下发引擎，不写 Flash、不记日志（避免无意义的日志与 dirty 提交） */
        case PDU_CMD_DOWN_TIME:    // 0x81 一次下电时间(min) → 槽A 低16位（position=1）
            if ((uint16_t)(slotA_ & PDU_A_TIME_MASK) != u) {
                slotA_ = (slotA_ & 0xFFFF0000u) | ((uint32_t)u & PDU_A_TIME_MASK);
                flushHalf(PDU_SLOT_A, 1, u);
            }
            pdu_.setTimeDelay(u);
            break;
        case PDU_CMD_DOWN_VOLT:    // 0x82 一次下电电压(V) → 槽A 高16位（position=0）
            if ((uint16_t)(slotA_ >> PDU_A_VOLT_SHIFT) != u) {
                slotA_ = (slotA_ & 0x0000FFFFu) | ((uint32_t)u << PDU_A_VOLT_SHIFT);
                flushHalf(PDU_SLOT_A, 0, u);
            }
            pdu_.setVoltageDown(u);
            break;
        case PDU_CMD_NAME:         // 0xA0 配电单元名称 → 槽B bit15-8（position=2）
            if ((uint8_t)((slotB_ >> PDU_B_NAME_SHIFT) & 0xFFu) != b) {
                slotB_ = (slotB_ & ~(0xFFu << PDU_B_NAME_SHIFT)) | ((uint32_t)b << PDU_B_NAME_SHIFT);
                flushByte(PDU_SLOT_B, 2, b);
            }
            name_ = b;
            break;
        case PDU_CMD_AUTH:         // 0xA2 上电授权 → 槽B bit23-16（position=1）
            if ((uint8_t)((slotB_ >> PDU_B_AUTH_SHIFT) & 0xFFu) != b) {
                slotB_ = (slotB_ & ~(0xFFu << PDU_B_AUTH_SHIFT)) | ((uint32_t)b << PDU_B_AUTH_SHIFT);
                flushByte(PDU_SLOT_B, 1, b);
            }
            auth_ = b;
            pdu_.SetChannelAuth(auth_);
            break;
        case PDU_CMD_DOWN_TYPE:    // 0xA5 下电类型 → 槽B bit31-24（position=0）
            if ((uint8_t)((slotB_ >> PDU_B_TYPE_SHIFT) & 0xFFu) != b) {
                slotB_ = (slotB_ & ~(0xFFu << PDU_B_TYPE_SHIFT)) | ((uint32_t)b << PDU_B_TYPE_SHIFT);
                flushByte(PDU_SLOT_B, 0, b);
            }
            downType_ = b;
            pdu_.setMode(mapDownType(downType_));
            break;
        case PDU_CMD_CUTOFF: {     // 0xA1 供电截止日期（整槽十进制 YYYYMMDD）→ 拆 年/月/日 三条记录
            if (cutoffDate_ != iv) {
                uint32_t oy = cutoffDate_ / 10000u, om = (cutoffDate_ / 100u) % 100u, od = cutoffDate_ % 100u;
                uint32_t ny = iv / 10000u,          nm = (iv / 100u) % 100u,          nd = iv % 100u;
                slotC_ = iv;
                cutoffDate_ = iv;
                flushSlotQuiet(PDU_SLOT_C, slotC_);
                /* 日期是十进制打包值，无法用字节位域表达 → 手工记语义值：
                   年 position=0/type=2（显示 v>>16），月 position=2/type=1（显示 bit15-8），
                   日 position=3/type=1（显示 bit7-0） */
                if (oy != ny) pduOpLog(PDU_SLOT_C, oy << 16, ny << 16, 0, 2);
                if (om != nm) pduOpLog(PDU_SLOT_C, om << 8,  nm << 8,  2, 1);
                if (od != nd) pduOpLog(PDU_SLOT_C, od,       nd,       3, 1);
            }
            break;
        }
        case PDU_CMD_USAGE:        // 0xA3 配电单元用途 → 槽G bit7-0（position=3）
            if ((uint8_t)(slotG_ & PDU_G_USAGE_MASK) != b) {
                slotG_ = (slotG_ & ~PDU_G_USAGE_MASK) | ((uint32_t)b & PDU_G_USAGE_MASK);
                flushByte(PDU_SLOT_G, 3, b);
            }
            usage_ = b;
            break;
        case PDU_CMD_OC_THD:       // 0xA4 过流保护阈值(0.01A) → 槽D 高16位（position=0）
            if ((uint16_t)(slotD_ >> PDU_D_OC_SHIFT) != u) {
                slotD_ = (slotD_ & PDU_D_RECOVER_MASK) | ((uint32_t)u << PDU_D_OC_SHIFT);
                flushHalf(PDU_SLOT_D, 0, u);
            }
            ocThd_ = u;
            ocSyncReq_ = true;  /* 只登记请求：由编排层取走并转交京硅（读3005H->比对->不一致下发） */
            break;
        case PDU_CMD_DOWN_EN:      // 0x80 一次下电使能 → 槽B bit7-0（position=3）
            if ((uint8_t)(slotB_ & 0xFFu) != b) {
                slotB_ = (slotB_ & ~0xFFu) | (uint32_t)b;
                flushByte(PDU_SLOT_B, 3, b);
            }
            enable_ = b;
            break;
        default:
            return -1;
    }
    return 0;
}

int PowerDistributionUnit::GetParamByCmd(uint8_t cmdType, float* val)
{
    if (!val || !parafatPdu_) return -1;
    uint32_t iv = 0;
    uint16_t u = 0;
    switch (cmdType) {
        case PDU_CMD_DOWN_TIME:  u = (uint16_t)(slotA_ & 0xFFFFu); break;
        case PDU_CMD_DOWN_VOLT:  u = (uint16_t)(slotA_ >> 16); break;
        case PDU_CMD_NAME:       u = name_; break;
        case PDU_CMD_AUTH:       u = auth_; break;
        case PDU_CMD_DOWN_TYPE:  u = downType_; break;
        case PDU_CMD_CUTOFF:     iv = cutoffDate_; break;
        case PDU_CMD_USAGE:      u = usage_; break;
        case PDU_CMD_OC_THD:     u = ocThd_; break;
        case PDU_CMD_DOWN_EN:    u = enable_; break;
        default: return -1;
    }
    if (cmdType == PDU_CMD_CUTOFF) *(uint32_t*)val = iv;   // 日期按位返回
    else *val = (float)u;
    return 0;
}

// ===================== PduCmd2（铁塔 A11-35 扩展参数）=====================
// 电量 / 定时下电(5段) / 免责下电(5段)，命令号 0xA0~0xB6。
// 与 PduCmd 在 0xA0~0xA5 数值重叠但语义不同，故独立成函数避免 switch 冲突。

// 统一设/清 5 段定时或免责的 en 位（保留各自 start/dur）
static void SetSchedulesEnable(uint32_t* slots, uint8_t en)
{
    for (uint8_t i = 0; i < 5; i++) {
        uint8_t e; uint16_t s, d;
        UnpackSchedule(slots[i], &e, &s, &d);
        slots[i] = PackSchedule(en ? 1 : 0, s, d);
    }
}

// 写某个定时/免责段的 start 或 dur，保留其余字段
static void SetScheduleField(uint32_t* slots, uint8_t idx, bool isStart, uint16_t val)
{
    uint8_t e; uint16_t s, d;
    UnpackSchedule(slots[idx], &e, &s, &d);
    if (isStart) s = val; else d = val;
    slots[idx] = PackSchedule(e, s, d);
}

int PowerDistributionUnit::SetParamByCmd2(uint8_t cmdType, float val)
{
    if (!parafatPdu_) return -1;

    uint8_t  b  = (uint8_t)val;
    uint16_t u  = (uint16_t)val;
    uint16_t startMin;
    switch (cmdType) {
        case PDU2_CMD_BATTKWH: {  // 0xA0 备电电量 kWh → slotG 高24位（保留低8位 usage）
            uint32_t kwh = (uint32_t)val & PDU_G_ENERGY_MASK;
            if (battKwh_ != kwh) {
                uint32_t oldKwh = battKwh_;
                battKwh_ = kwh;
                slotG_ = (slotG_ & PDU_G_USAGE_MASK) | ((battKwh_ << PDU_G_ENERGY_SHIFT) & ~PDU_G_USAGE_MASK);
                flushSlotQuiet(PDU_SLOT_G, slotG_);
                /* 24 位字段无法用 1/2 字节 position 表达 → 手工记 kWh 语义值
                   （position=0/type=2，显示端取 v>>16） */
                pduOpLog(PDU_SLOT_G, oldKwh << 16, kwh << 16, 0, 2);
            }
            break;
        }
        case PDU2_CMD_TIMING_EN: {  // 0xA1 定时下电总使能（5段逐个比对，只有变化的段落日志）
            uint32_t oldSlot[5];
            for (uint8_t i = 0; i < 5; i++) oldSlot[i] = slotTiming_[i];
            SetSchedulesEnable(slotTiming_, b);
            for (uint8_t i = 0; i < 5; i++) {
                flushSchedule((uint8_t)(PDU_SLOT_T0 + i), oldSlot[i], slotTiming_[i]);
            }
            applySchedules();
            break;
        }
        case PDU2_CMD_TIMING_S0: case PDU2_CMD_TIMING_S1: case PDU2_CMD_TIMING_S2:
        case PDU2_CMD_TIMING_S3: case PDU2_CMD_TIMING_S4: {  // 起始时间 0xA2/0xA4/0xA6/0xA8/0xAA
            uint8_t idx = (uint8_t)((cmdType - PDU2_CMD_TIMING_S0) / 2);
            uint32_t oldSlot = slotTiming_[idx];
            startMin = (uint16_t)((u >> 8) & 0xFFu) * 60 + (uint16_t)(u & 0xFFu);  // 时<<8|分
            SetScheduleField(slotTiming_, idx, true, startMin);
            flushSchedule((uint8_t)(PDU_SLOT_T0 + idx), oldSlot, slotTiming_[idx]);
            applySchedules();
            break;
        }
        case PDU2_CMD_TIMING_D0: case PDU2_CMD_TIMING_D1: case PDU2_CMD_TIMING_D2:
        case PDU2_CMD_TIMING_D3: case PDU2_CMD_TIMING_D4: {  // 时长 0xA3/0xA5/0xA7/0xA9/0xAB
            uint8_t idx = (uint8_t)((cmdType - PDU2_CMD_TIMING_D0) / 2);
            uint32_t oldSlot = slotTiming_[idx];
            SetScheduleField(slotTiming_, idx, false, u);
            flushSchedule((uint8_t)(PDU_SLOT_T0 + idx), oldSlot, slotTiming_[idx]);
            applySchedules();
            break;
        }
        case PDU2_CMD_DISCL_EN: {  // 0xAC 免责时段总使能（5段逐个比对）
            uint32_t oldSlot[5];
            for (uint8_t i = 0; i < 5; i++) oldSlot[i] = slotDisclaimer_[i];
            SetSchedulesEnable(slotDisclaimer_, b);
            for (uint8_t i = 0; i < 5; i++) {
                flushSchedule((uint8_t)(PDU_SLOT_F0 + i), oldSlot[i], slotDisclaimer_[i]);
            }
            applySchedules();
            break;
        }
        case PDU2_CMD_DISCL_S0: case PDU2_CMD_DISCL_S1: case PDU2_CMD_DISCL_S2:
        case PDU2_CMD_DISCL_S3: case PDU2_CMD_DISCL_S4: {  // 0xAD/0xAF/0xB1/0xB3/0xB5
            uint8_t idx = (uint8_t)((cmdType - PDU2_CMD_DISCL_S0) / 2);
            uint32_t oldSlot = slotDisclaimer_[idx];
            startMin = (uint16_t)((u >> 8) & 0xFFu) * 60 + (uint16_t)(u & 0xFFu);
            SetScheduleField(slotDisclaimer_, idx, true, startMin);
            flushSchedule((uint8_t)(PDU_SLOT_F0 + idx), oldSlot, slotDisclaimer_[idx]);
            applySchedules();
            break;
        }
        case PDU2_CMD_DISCL_D0: case PDU2_CMD_DISCL_D1: case PDU2_CMD_DISCL_D2:
        case PDU2_CMD_DISCL_D3: case PDU2_CMD_DISCL_D4: {  // 0xAE/0xB0/0xB2/0xB4/0xB6
            uint8_t idx = (uint8_t)((cmdType - PDU2_CMD_DISCL_D0) / 2);
            uint32_t oldSlot = slotDisclaimer_[idx];
            SetScheduleField(slotDisclaimer_, idx, false, u);
            flushSchedule((uint8_t)(PDU_SLOT_F0 + idx), oldSlot, slotDisclaimer_[idx]);
            applySchedules();
            break;
        }
        default:
            return -1;
    }
    return 0;
}

int PowerDistributionUnit::GetParamByCmd2(uint8_t cmdType, float* val)
{
    if (!val || !parafatPdu_) return -1;
    uint8_t  en; uint16_t s, d;
    uint8_t  idx;
    switch (cmdType) {
        case PDU2_CMD_BATTKWH:   *val = (float)battKwh_; break;
        case PDU2_CMD_TIMING_EN: {
            /* 协议只有1个总使能，本地为5段独立使能：
               5段全部使能才上报1；只要有1段为0即上报0（与写入侧"置1全写1/置0全写0"配套） */
            uint8_t allEn = 1;
            for (uint8_t k = 0; k < 5; k++) {
                UnpackSchedule(slotTiming_[k], &en, &s, &d);
                if (!en) { allEn = 0; break; }
            }
            *val = (float)allEn;
            break;
        }
        case PDU2_CMD_TIMING_S0: case PDU2_CMD_TIMING_S1: case PDU2_CMD_TIMING_S2:
        case PDU2_CMD_TIMING_S3: case PDU2_CMD_TIMING_S4:
            idx = (uint8_t)((cmdType - PDU2_CMD_TIMING_S0) / 2);
            UnpackSchedule(slotTiming_[idx], &en, &s, &d);
            *val = (float)((uint16_t)(s / 60) << 8 | (s % 60));  // 时<<8|分
            break;
        case PDU2_CMD_TIMING_D0: case PDU2_CMD_TIMING_D1: case PDU2_CMD_TIMING_D2:
        case PDU2_CMD_TIMING_D3: case PDU2_CMD_TIMING_D4:
            idx = (uint8_t)((cmdType - PDU2_CMD_TIMING_D0) / 2);
            UnpackSchedule(slotTiming_[idx], &en, &s, &d); *val = (float)d;
            break;
        case PDU2_CMD_DISCL_EN: {
            /* 同定时下电：5段全使能才上报1，任一为0上报0 */
            uint8_t allEn = 1;
            for (uint8_t k = 0; k < 5; k++) {
                UnpackSchedule(slotDisclaimer_[k], &en, &s, &d);
                if (!en) { allEn = 0; break; }
            }
            *val = (float)allEn;
            break;
        }
        case PDU2_CMD_DISCL_S0: case PDU2_CMD_DISCL_S1: case PDU2_CMD_DISCL_S2:
        case PDU2_CMD_DISCL_S3: case PDU2_CMD_DISCL_S4:
            idx = (uint8_t)((cmdType - PDU2_CMD_DISCL_S0) / 2);
            UnpackSchedule(slotDisclaimer_[idx], &en, &s, &d);
            *val = (float)((uint16_t)(s / 60) << 8 | (s % 60));
            break;
        case PDU2_CMD_DISCL_D0: case PDU2_CMD_DISCL_D1: case PDU2_CMD_DISCL_D2:
        case PDU2_CMD_DISCL_D3: case PDU2_CMD_DISCL_D4:
            idx = (uint8_t)((cmdType - PDU2_CMD_DISCL_D0) / 2);
            UnpackSchedule(slotDisclaimer_[idx], &en, &s, &d); *val = (float)d;
            break;
        default:
            return -1;
    }
    return 0;
}

// 单段使能读写（定时/免责每段独立 en 位）
int PowerDistributionUnit::SetScheduleEn(bool isDisclaimer, uint8_t idx, uint8_t en)
{
    if (!parafatPdu_ || idx >= 5) return -1;
    uint32_t* slots = isDisclaimer ? slotDisclaimer_ : slotTiming_;
    uint32_t oldSlot = slots[idx];
    uint8_t e; uint16_t s, d;
    UnpackSchedule(slots[idx], &e, &s, &d);
    slots[idx] = PackSchedule(en ? 1 : 0, s, d);
    flushSchedule((uint8_t)((isDisclaimer ? PDU_SLOT_F0 : PDU_SLOT_T0) + idx), oldSlot, slots[idx]);
    applySchedules();
    return 0;
}

int PowerDistributionUnit::GetScheduleEn(bool isDisclaimer, uint8_t idx, uint8_t* en)
{
    if (!en || !parafatPdu_ || idx >= 5) return -1;
    uint32_t* slots = isDisclaimer ? slotDisclaimer_ : slotTiming_;
    uint8_t e; uint16_t s, d;
    UnpackSchedule(slots[idx], &e, &s, &d);
    *en = e ? 1 : 0;
    return 0;
}

// 12 个配电单元实例定义（头文件仅 extern 声明）
PowerDistributionUnit gPdu[PDU_UNIT_COUNT];
