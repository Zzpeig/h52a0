#include "JinGuiSwitch.h"
#include <string.h>
#include "FreeRTOS.h"
#include "task.h"
#include "event_groups.h"
#include "FunCallBacK.h"   /* xUartEventGroup / UART_EVENT_BIT_6 */
#include "./BSP/DISPLAY/display.h"
#include "./BSP/MENUITEMCTRL/menuItemCtrl.h"
#include "./BSP/MacroCtrDef.h"
/* 解耦说明：本模块不再引用配电单元（PowerDistributionUnit）。
   所需的"设定阈值 / 下电决策目标态"改由编排层（freertos_demo.cpp 的 SyncJinGuiShadowFromPdu）
   写入 gJinGuiData[i].setThd / .pdStatus，本模块只读自己的数据。 */

/* 外部符号（来自本工程其它 TU，避免头文件循环依赖） */
extern void     RS4851_Send(uint8_t *buf, uint16_t len);
extern uint16_t Modbus_CRC16(uint8_t *pdata, uint16_t len);
extern uint8_t  CheckModbusRTUFrame(uint8_t *pbuf, uint16_t len);
extern uint8_t  cmdbuf[4][20];
extern uint16_t rs485_1_rxlen;         /* RS485_1 接收长度（cmdReceiveHandler 写入，独立变量） */

JinGuiSwitchData gJinGuiData[JINGUI_TOTAL_USER];

uint8_t gJinGuiMenuIdx = 0;             /* 菜单当前显示分路索引 0~(JINGUI_TOTAL_USER-1) */

static uint8_t s_curIdx = 0;            /* 当前轮询的空开索引 0~(JINGUI_TOTAL_USER-1) */

/* 突发指令（分合闸）下发状态机（统一表示：1=分闸 / 0=合闸，与 gJinGuiData.status 一致）：
   s_burstTarget[i] : 下电引擎要求的"目标态" 1=分闸 0=合闸（由 JinGuiRefreshBurstTarget 每周期刷新）。
   s_lastSent[i]    : 本机上次已下发的目标态（0xFF=尚未下发过，首轮必发）。
   s_forcePoll[i]   : 突发发送后置位，强制该空开"下一轮必须走回读轮询"（无论目标态是否变化），
                      用于确认上一次突发是否成功；回读完成后清零。 */
static uint8_t s_burstTarget[JINGUI_TOTAL_USER];
static uint8_t s_lastSent[JINGUI_TOTAL_USER];
static uint8_t s_forcePoll[JINGUI_TOTAL_USER];

/* 过流保护阈值(3005H)同步状态机（阈值同步优先于 0x16 批量查询）：
   s_ocPhase[i]  : 0=阈值同步中（该路轮到时只发 0x03 读 3005H 或 0x10 下发）；1=完成/放弃，走正常 0x16。
   s_ocReadCnt[i]: 收到有效 0x03 应答的次数（真值计数，只看"读到了几次真值"）。
   s_ocTryCnt[i] : 发送尝试次数（读+写合计），达到 JINGUI_OC_TRY_MAX 即放弃——防止从站不应答时死占该路。
   s_ocWritten[i]: 本次同步已下发设定值的次数（每次读到不一致就下发一次，便于丢帧自愈）。
   s_ocExcCode[i]: 该路最近一次 Modbus 异常应答的异常码（0x02非法地址/0x03非法数据值/0x04从站故障…）。
   s_ocExcCnt[i] : 该路 Modbus 异常应答次数（用于区分"没应答"与"被拒绝"）。 */
static uint8_t s_ocPhase[JINGUI_TOTAL_USER];
static uint8_t s_ocReadCnt[JINGUI_TOTAL_USER];
static uint8_t s_ocTryCnt[JINGUI_TOTAL_USER];
static uint8_t s_ocWritten[JINGUI_TOTAL_USER];
static uint8_t s_ocExcCode[JINGUI_TOTAL_USER];
static uint8_t s_ocExcCnt[JINGUI_TOTAL_USER];
/* s_ocBurst[i]: "连续占拍"剩余拍数。读到不一致并补写后置 JINGUI_OC_BURST_TICKS，
   窗口内该路继续每拍发读、由应答驱动补写（写/读交替）；一致即清零完成任务。 */
static uint8_t s_ocBurst[JINGUI_TOTAL_USER];
/* s_ocFail[i]: 阈值同步"失败"标志（尝试耗尽但读回值仍≠设定值）。
   由编排层通过 JinGuiTakeOcSyncFail() 取走并落一条操作日志，本模块自身不写日志。 */
static uint8_t s_ocFail[JINGUI_TOTAL_USER];
/* s_ocNeedLog[i]: 本次同步失败是否记一条操作日志（1=记）。
   取值：菜单/协议/U盘"设置动作触发" = 1；该路"离线->在线"自动对齐 = 1
   —— 能产生上线沿就说明该路有有效应答（空开确实存在、可寻址），
      此时"3005H 对齐不上"是真实异常（空开拒绝写入 / 被自身钳位），必须可见；
   仅上电初始值为 0（第一帧应答产生的上线沿会立刻置 1）。 */
static uint8_t s_ocNeedLog[JINGUI_TOTAL_USER];

/* 优先查询对象：0=无；n(1~12)=把本拍的发送对象换成第 n-1 路（菜单/协议刚改阈值的那一路）。
   菜单只写该字节、JinGuiTask 只清该字节，单字节访问，无需临界区。
   注意：只是"借用一拍发送配额"，s_curIdx 照常推进——不能吞掉轮转，否则会饿死其它 11 路。 */
static uint8_t s_prioOc;

/* 菜单设置"本周期电量"的待发请求：菜单侧只登记，由 JinGuiTask 在轮转节奏内串行下发，
   避免与 0x16 轮询帧/突发帧在同一 RS485_1 上叠加导致丢包。 */
static volatile uint8_t  s_energyPending[JINGUI_TOTAL_USER];
static volatile uint32_t s_energyValue[JINGUI_TOTAL_USER];

/* 京硅地址映射：分路 i(0~11) 固定对应空开地址 0x11~0x1C */
static inline uint8_t JinGuiAddrOf(uint8_t idx) { return (uint8_t)(0x11 + idx); }

/* ISR(接收回调) -> 任务 的帧传递缓冲：回调只做拷贝，真正的字段解析在 JinGuiTask 中完成。
   尺寸与 RS485_1_RX_BUF_SIZE 保持一致（京硅 0x16 响应最长 47 字节，取 64 留余量）。 */
static uint8_t  s_rxFrame[RS485_1_RX_BUF_SIZE];
static volatile uint16_t s_rxLen = 0;   /* ISR 写入帧长，任务读出；事件组仅作"到达"通知 */

/* addr -> 索引；找不到返回 -1 */
static int JinGuiFindIndexByAddr(uint8_t addr)
{
    for (int i = 0; i < JINGUI_TOTAL_USER; i++) {
        if (gJinGuiData[i].addr == addr)
            return i;
    }
    return -1;
}

void JinGuiSwitch_Init(void)
{
    for (int i = 0; i < JINGUI_TOTAL_USER; i++) {
        JinGuiSwitchData *d = &gJinGuiData[i];
        d->addr      = JinGuiAddrOfUnit((uint8_t)i);     /* 0x11..0x1C（映射点见 JinGuiSwitch.h） */
        d->online    = 0;
        d->offline   = 1;
        d->onlineCnt = 0;
        d->status    = 0;
        d->val_u = d->val_a = d->val_b = 0;
        d->val_p = d->val_e = d->val_t = d->val_c = 0;
        d->rateI = 0;
        d->ocProtect = 0;
        d->energy    = 0;
        /* 影子数据默认值：阈值 0；目标态 3=不动作（编排层尚未同步前不主动改变空开分合闸） */
        d->setThd    = 0;
        d->pdStatus  = 3;
    }
    s_curIdx = 0;
    /* 突发目标态/已下发态初始：
       s_lastSent 置 0xFF（未下发），保证首轮各路都发一次突发建立初始分/合闸态；
       s_burstTarget/s_forcePoll 初始 0（由 JinGuiRefreshBurstTarget 每周期刷新）。 */
    for (uint8_t i = 0; i < JINGUI_TOTAL_USER; i++) {
        s_lastSent[i] = 0xFF;
        s_burstTarget[i] = 0;
        s_forcePoll[i] = 0;
        s_ocPhase[i] = 1;          /* 上电不同步：等该路首次上线（离线->在线沿）时再对齐一次 */
        s_ocReadCnt[i] = 0;
        s_ocTryCnt[i] = 0;
        s_ocWritten[i] = 0;
        s_ocExcCode[i] = 0;
        s_ocExcCnt[i] = 0;
        s_ocBurst[i] = 0;
        s_ocFail[i] = 0;
        s_ocNeedLog[i] = 0;        /* 上线对齐不记日志（现场可能无空开，失败属正常） */
        s_prioOc = 0;              /* 优先查询对象清零（上电无优先请求） */
    }
}

/* 京硅读取指令帧（exp 的 0x16 全量遥测命令）：addr 16 18 04 00 10 + CRC16。
   不断轮询：每节拍针对当前索引发一帧，逐路循环。 */
static void JinGuiSendCmdData(uint8_t idx)
{
    static uint8_t buf[8];   /* static：DMA 异步发送，栈缓冲会被复用导致发错 */
    uint8_t addr = gJinGuiData[idx].addr;
    buf[0] = addr;
    buf[1] = 0x16;
    buf[2] = 0x18;   /* 寄存器地址高字节 0x1804 */
    buf[3] = 0x04;   /* 寄存器地址低字节 */
    buf[4] = 0x00;   /* 个数高字节 */
    buf[5] = 0x10;   /* 个数低字节 */
    uint16_t crc = Modbus_CRC16(buf, 6);
    buf[6] = (uint8_t)(crc & 0xFF);
    buf[7] = (uint8_t)(crc >> 8);
    RS4851_Send(buf, 8);
}

static void JinGuiOcSyncOnOnline(uint8_t idx);   /* 前置声明：上线沿触发阈值对齐（定义见文件后部） */

/* 收到有效响应 -> 充值在线计数并标记在线（对应 exp 的 JinGuiOnLineCount）。
   检测"离线->在线"沿：该路刚上线时做一次过流阈值(3005H)对齐；失败会记一条事件记录
   （有应答即证明空开存在，对齐失败属真实异常，见 s_ocNeedLog 说明）。
   说明：上电不做 12 路全量对齐（s_ocPhase 初值=1），改由本沿触发——
   现场未安装的空开不会在每次上电被空发 JINGUI_OC_TRY_MAX 帧 0x03。 */
static void JinGuiOnLineCount(uint8_t idx)
{
    JinGuiSwitchData *d = &gJinGuiData[idx];
    uint8_t wasOffline = (uint8_t)(d->online == 0);
    d->onlineCnt = JINGUI_ONLINE_MAX;
    d->online    = 1;
    d->offline   = 0;
    if (wasOffline)
        JinGuiOcSyncOnOnline(idx);   /* 首次/重新上线：对齐一次阈值 */
}

void JinGuiOutLineCheckCount(void)
{
    for (int i = 0; i < JINGUI_TOTAL_USER; i++) {
        JinGuiSwitchData *d = &gJinGuiData[i];
        if (d->onlineCnt > 0)
            d->onlineCnt--;
        if (d->onlineCnt == 0) {
            d->online  = 0;
            d->offline = 1;
            /* 离线：除电量(val_e) 与 分/合闸(status) 外，其它实时数据全部清零 */
            d->val_u = 0;
            d->val_a = 0;
            d->val_b = 0;
            d->val_p = 0;
            d->val_t = 0;
            d->val_c = 0;
            d->rateI = 0;
        }
    }
}

/* 解析京硅 0x16 全量遥测响应（调用前已通过 Modbus CRC 校验），
   偏移移植自 exp 的 DealWithJinGuiData（京硅 p[1]==0x16 分支）。 */
static void JinGuiSendOcWrite(uint8_t idx, uint16_t val001A);   // 前置声明（0x03 分支内调用）

/* 阈值同步"放弃"统一出口：置 phase=1、关闭占拍窗口；若最终读回值仍不等于设定值，
   置"同步失败"标志（s_ocFail），由编排层取走并落一条操作日志。 */
static void JinGuiOcGiveUp(uint8_t idx)
{
    s_ocPhase[idx] = 1;
    s_ocBurst[idx] = 0;
    /* s_ocNeedLog=1（设置动作触发 / 该路上线自动对齐）且最终读回≠设定 → 记一条"同步失败" */
    if (s_ocNeedLog[idx] && gJinGuiData[idx].ocProtect != gJinGuiData[idx].setThd)
        s_ocFail[idx] = 1;
    s_ocNeedLog[idx] = 0;            /* 一次同步最多记一条 */
}
//#pragma O0
static void DealWithJinGuiData(uint8_t *p, uint16_t len)
{
    int idx = JinGuiFindIndexByAddr(p[0]);
    if (idx < 0)
        return;
    JinGuiSwitchData *d = &gJinGuiData[idx];

    /* Modbus 异常应答：p[1] 最高位置 1（0x83=读异常 / 0x86=写异常 / 0x90=寄存器异常），
       p[2] 为异常码（0x01非法功能 / 0x02非法地址 / 0x03非法数据值 / 0x04从站故障…）。
       单独统计，用于区分"从站没应答"与"从站明确拒绝"（写 3005H 失败时能直接看到原因）。 */
    if ((p[1] & 0x80u) != 0) {
        if (len >= 5) s_ocExcCode[idx] = p[2];
        if (s_ocExcCnt[idx] < 0xFF) s_ocExcCnt[idx]++;
        JinGuiOnLineCount((uint8_t)idx);   /* 有应答即视为在线 */
        return;
    }

    /* 过流保护阈值(3005H)读响应：addr 03 02 <HI> <LO> CRC(2)。 */
    if (p[1] == 0x03) {
        if (len < 7)
            return;
        uint16_t rd = (uint16_t)((p[3] << 8) | p[4]);   /* 读回的 0.01A 值 */
        d->ocProtect = rd;
        JinGuiOnLineCount((uint8_t)idx);

        s_ocReadCnt[idx]++;              /* 有效应答计数（真值计数，只统计"读到过几次"） */

        /* 与 PDU 设定值(0.01A)比对：
           - 一致 -> 完成（读回已是最新值，转 0x16 批量）；
           - 不一致 -> 每一轮都重新下发一次设定值：单次写入可能被从站忽略/丢帧，重发可自愈
             （实测：旧逻辑"每次都写"时 48->68 能生效，改成"只写一次"后 38/64 都没进去）。
             之后继续读复核，直到读到一致或发送尝试数达到 JINGUI_OC_TRY_MAX 放弃。 */
        uint16_t set = gJinGuiData[idx].setThd;  /* 设定值 0.01A（影子数据，编排层同步） */
        if (rd == set) {
            s_ocPhase[idx] = 1;          /* 已一致：完成，不再发任何写 */
            s_ocBurst[idx] = 0;          /* 清掉连续占拍窗口 */
        } else {
            JinGuiSendOcWrite(idx, set); /* 不一致：立刻补一帧写（本次写有"刚读到的读回值"作依据） */
            if (s_ocWritten[idx] < 0xFF) s_ocWritten[idx]++;
            s_ocBurst[idx] = JINGUI_OC_BURST_TICKS;   /* 开启/续期连续占拍：下一拍继续读复核 */
        }
        if (s_ocPhase[idx] == 0 && s_ocTryCnt[idx] >= JINGUI_OC_TRY_MAX)
            JinGuiOcGiveUp(idx);         /* 尝试耗尽：放弃转入批量（必要时置"同步失败"标志） */
        return;
    }

    if (p[1] != 0x16)
        return;                        /* 仅处理 0x16 遥测响应 */
    if (len < 47)
        return;                        /* 0x16 响应至少 47 字节（数据至 pdat[44] + 2 CRC） */

    /* 电流：pdat[7..10] 32-bit 有符号，/10 得 0.1A（exp pst_I） */
    int32_t i_tmp = (int32_t)((p[7] << 24) | (p[8] << 16) | (p[9] << 8) | p[10]);
    d->val_a = (int16_t)(i_tmp / 10);

    /* 本周期输出电量：pdat[15..18] 32-bit，单位 kWh×100（寄存器 180AH，保留2位小数）
       val_e 为 uint16 仅保留低16位（兼容旧引用）；energy 保存完整32位供菜单读写 */
    d->val_e  = (uint32_t)((p[15] << 24) | (p[16] << 16) | (p[17] << 8) | p[18]);
    d->energy = (uint32_t)((p[15] << 24) | (p[16] << 16) | (p[17] << 8) | p[18]);

    /* 电压：pdat[3..6] 4 字节大端，单位 V 2 位小数（原值=V×100）→ 0.01V
       依据《批量读取关键数据包及状态字.md》附录E（p[3~6]=电压） */
    uint32_t tmpV = (uint32_t)((p[3] << 24) | (p[4] << 16) | (p[5] << 8) | p[6]);
    if (tmpV <= 6000)          /* 0~60.00V 合理范围 */
        d->val_u = (uint16_t)tmpV;

    /* 功率：p[11..14] 4字节大端，单位 kW 2位小数（原值=kW×100）→ 0.01kW
       依据《批量读取关键数据包及状态字.md》（1808H=功率） */
    uint32_t tmpP = (uint32_t)((p[11] << 24) | (p[12] << 16) | (p[13] << 8) | p[14]);
    if (tmpP <= 100000)        /* 0~1000.00kW 合理范围 */
        d->val_p = (uint16_t)tmpP;

    /* 电流百分比：pdat[44]（exp rateI） */
    d->rateI = p[44];

    /* 告警状态字：状态字1=p[37..38]，状态字2=p[39..40]（大端） */
    d->alarmStatus1 = (uint16_t)((p[37] << 8) | p[38]);
    d->alarmStatus2 = (uint16_t)((p[39] << 8) | p[40]);

    /* 告警编码派生（作为 JinGuiSwitchData 成员）：
       故障编码(32位) = (状态字2 屏蔽bit7过流告警)<<16 | (状态字1 屏蔽bit15过载故障脱扣)
       过载编码(8位)  = bit0过流告警(状态字2 bit7) | bit1过载故障脱扣(状态字1 bit15)
       两者均"非0即告警"，供 AlarmConfig 注册。 */
    d->faultCode = ((uint32_t)(d->alarmStatus2 & (uint16_t)~0x0080u) << 16)
                 | (uint32_t)(d->alarmStatus1 & (uint16_t)~0x8000u);
    d->overloadCode = (uint8_t)(((d->alarmStatus2 & 0x0080u) ? 0x01u : 0x00u)
                              | ((d->alarmStatus1 & 0x8000u) ? 0x02u : 0x00u));

    /* 分/合闸：pdat[36] bit7 置位=分闸（exp bit_break） */
    d->status = (p[36] & 0x80) ? 0 : 1;

    JinGuiOnLineCount((uint8_t)idx);    /* 成功解析即视为在线 */

    /* 回读确认 + 自愈重发：将空开实际分/合闸态与目标态比对（统一 1=分闸 / 0=合闸）。
       一致 -> 确认已下发成功（s_lastSent=目标态，停止重发）；
       不一致 -> 置 s_lastSent=0xFF，下一轮 JinGuiOnTick 该路触发突发重发。 */
    if (d->status == s_burstTarget[idx])
        s_lastSent[idx] = s_burstTarget[idx];         /* 已对齐：确认成功 */
    else
        s_lastSent[idx] = 0xFF;                       /* 未对齐：触发重发 */
}
//#pragma O

/* RS485_1 接收回调入口（由 cmdReceiveHandler 经 Rs485_1_CallbackData.fun 调用）。
   运行在 UART 接收中断(ISR)上下文：仅做"拷贝 + 置标志"，不做任何解析/字段解释，
   真正的 CRC 校验、地址分流与字段解析在 JinGuiTask 任务中完成。 */
void JinGuiRecvCallback(uint8_t *buf)
{
    uint16_t len = rs485_1_rxlen;
    if (len < 5 || len > RS485_1_RX_BUF_SIZE)
        return;                         /* 长度异常：不拷、不置标志 */

    /* 把帧从 DMA 缓冲(rs485_1_rxbuf)拷到 ISR->任务 缓冲。
       rs485_1_rxbuf 会在下次 DMA 接收时被覆盖，必须在此拷贝出来。
       到达通知由 cmdReceiveHandler 经 xUartEventGroup/UART_EVENT_BIT_6 统一置位，无需手写标志。 */
    memcpy(s_rxFrame, buf, len);
    s_rxLen = len;
}

/* 突发指令：向指定空开发分/合闸写帧（功能码 0x10，寄存器 3000H）。
   closeCmd: 统一表示 1=分闸 / 0=合闸（与 gJinGuiData.status 读取态一致）。地址固定 0x11+idx。 */
static void JinGuiSendBurstCmd(uint8_t idx, uint8_t closeCmd)
{
  static  uint8_t buf[11];
    buf[0] = JinGuiAddrOf(idx);   /* 从站地址 0x11~0x1C */
    buf[1] = 0x10;                /* 功能码：写多个寄存器 */
    buf[2] = 0x30; buf[3] = 0x00; /* 寄存器 3000H */
    buf[4] = 0x00; buf[5] = 0x01; /* 寄存器数量 1 */
    buf[6] = 0x02;                /* 数据字节数 */
    buf[7] = 0x00;                /* 数据高字节 */
    buf[8] = (closeCmd != 0) ? 0x33 : 0xAA;  /* 统一值->物理值：1=分闸(0x33) 0=合闸(0xAA) */
    uint16_t crc = Modbus_CRC16(buf, 9);
    buf[9] = (uint8_t)(crc & 0xFF);
    buf[10] = (uint8_t)(crc >> 8);
    RS4851_Send(buf, 11);
}

/* 读过流保护阈值：功能码 0x03，寄存器 3005H，数量 1。
   请求：addr 03 30 05 00 01 + CRC；应答：addr 03 02 <HI> <LO> + CRC */
static void JinGuiSendOcRead(uint8_t idx)
{
    static uint8_t buf[8];
    buf[0] = JinGuiAddrOf(idx);
    buf[1] = 0x03;
    buf[2] = 0x30;   /* 寄存器地址高字节 */
    buf[3] = 0x05;   /* 寄存器地址低字节 3005H */
    buf[4] = 0x00;   /* 数量高字节 */
    buf[5] = 0x01;   /* 数量低字节 */
    uint16_t crc = Modbus_CRC16(buf, 6);
    buf[6] = (uint8_t)(crc & 0xFF);
    buf[7] = (uint8_t)(crc >> 8);
    RS4851_Send(buf, 8);
}

/* 写过流保护阈值 3005H（0.01A，大端）。功能码由 JINGUI_OC_WRITE_FC 选择：
   0x10=写多个寄存器(数量1) / 0x06=写单个寄存器 —— 个别空开可能只实现其中一个，留一行宏便于对照。 */
static void JinGuiSendOcWrite(uint8_t idx, uint16_t val001A)
{
#if (JINGUI_OC_WRITE_FC == 0x06)
    static uint8_t buf[8];
    buf[0] = JinGuiAddrOf(idx);
    buf[1] = 0x06;                 /* 写单个寄存器 */
    buf[2] = 0x30; buf[3] = 0x05;  /* 寄存器 3005H */
    buf[4] = (uint8_t)(val001A >> 8);    /* 数据高字节 */
    buf[5] = (uint8_t)(val001A & 0xFF);  /* 数据低字节 */
    uint16_t crc = Modbus_CRC16(buf, 6);
    buf[6] = (uint8_t)(crc & 0xFF);
    buf[7] = (uint8_t)(crc >> 8);
    RS4851_Send(buf, 8);
#else
    static uint8_t buf[11];
    buf[0] = JinGuiAddrOf(idx);
    buf[1] = 0x10;                 /* 写多个寄存器（数量 1） */
    buf[2] = 0x30; buf[3] = 0x05;  /* 寄存器 3005H */
    buf[4] = 0x00; buf[5] = 0x01;  /* 数量 1 */
    buf[6] = 0x02;                 /* 数据字节数 */
    buf[7] = (uint8_t)(val001A >> 8);    /* 数据高字节 */
    buf[8] = (uint8_t)(val001A & 0xFF);  /* 数据低字节 */
    uint16_t crc = Modbus_CRC16(buf, 9);
    buf[9] = (uint8_t)(crc & 0xFF);
    buf[10] = (uint8_t)(crc >> 8);
    RS4851_Send(buf, 11);
#endif
}

/* 进入"阈值同步"：复位该路同步状态（不改 setThd、不碰优先请求与日志标志）。 */
static void JinGuiOcSyncEnter(uint8_t idx)
{
    s_ocPhase[idx]   = 0;   /* 进入阈值同步：读->比对->不一致则下发->复核到一致 */
    s_ocReadCnt[idx] = 0;
    s_ocTryCnt[idx]  = 0;
    s_ocWritten[idx] = 0;
    s_ocExcCode[idx] = 0;
    s_ocExcCnt[idx]  = 0;
    s_ocBurst[idx]   = 0;
    s_ocFail[idx]    = 0;
}

/* 该路"离线->在线"沿触发：对齐一次过流阈值(3005H)。
   失败同样记一条事件记录（s_ocNeedLog=1）：能上线就证明空开存在，
   "对齐不上"是真实异常（空开拒绝写入 3005H / 被钳到别的值），需要运维可见。
   同时登记优先查询：借下一拍发送配额，让刚上线的这一路尽快完成对齐
   （只借一拍，s_curIdx 照常推进，不会饿死其它路）。 */
static void JinGuiOcSyncOnOnline(uint8_t idx)
{
    JinGuiOcSyncEnter(idx);
    s_ocNeedLog[idx] = 1;                /* 上线对齐失败也记一条（空开已证明存在） */
    s_prioOc = (uint8_t)(idx + 1);       /* 下一拍借用发送配额发该路 0x03（0=无） */
}

void JinGuiTriggerOcSet(uint8_t idx)
{
    if (idx >= JINGUI_TOTAL_USER)
        return;
    JinGuiOcSyncEnter(idx);
    s_ocNeedLog[idx] = 1;   /* 设置动作触发：失败时记一条操作日志 */
}

/* 菜单/协议"就地设置阈值"后调用：写入影子设定值 + 登记优先查询（只登记，不发帧）。
   必须同时写 setThd：若影子还是旧设定值，0x03 应答会拿旧值比对，
   可能出现"误判一致"而提前结束，导致刚设的新阈值永远不下发。 */
void JinGuiTriggerOcSetNow(uint8_t idx, uint16_t val001A)
{
    if (idx >= JINGUI_TOTAL_USER)
        return;
    gJinGuiData[idx].setThd = val001A;   /* 影子设定值（16 位单次写入，跨任务安全） */
    JinGuiOcSyncEnter(idx);
    s_ocNeedLog[idx] = 1;                /* 设置动作触发：失败时记一条操作日志 */
    s_prioOc = (uint8_t)(idx + 1);       /* 下一拍借用发送配额发该路 0x03（0=无） */
}

/* 编排层取走"阈值同步失败"标志（读后清零）：1=该路刚失败（尝试耗尽但读回≠设定值） */
uint8_t JinGuiTakeOcSyncFail(uint8_t idx)
{
    if (idx >= JINGUI_TOTAL_USER)
        return 0;
    uint8_t r = s_ocFail[idx];
    s_ocFail[idx] = 0;
    return r;
}

/* 设置本周期输出电量：功能码 0x10，寄存器 180AH，数量 2（4字节=2寄存器），
   数据 4 字节大端，单位 kWh×100（协议：kWh 保留2位小数）。
   仅下发一帧，不等待响应、不校验成功、不持久化。 */
void JinGuiSendEnergyWrite(uint8_t idx, uint32_t val001kWh)
{
    if (idx >= JINGUI_TOTAL_USER)
        return;
    static uint8_t buf[13];
    buf[0]  = JinGuiAddrOf(idx);
    buf[1]  = 0x10;
    buf[2]  = 0x18; buf[3] = 0x0A;  /* 寄存器 180AH 本周期输出电量 */
    buf[4]  = 0x00; buf[5] = 0x02;  /* 数量 2（4 字节 = 2 个寄存器） */
    buf[6]  = 0x04;                 /* 数据字节数 */
    buf[7]  = (uint8_t)(val001kWh >> 24);
    buf[8]  = (uint8_t)(val001kWh >> 16);
    buf[9]  = (uint8_t)(val001kWh >> 8);
    buf[10] = (uint8_t)(val001kWh & 0xFF);
    uint16_t crc = Modbus_CRC16(buf, 11);
    buf[11] = (uint8_t)(crc & 0xFF);
    buf[12] = (uint8_t)(crc >> 8);
    RS4851_Send(buf, 13);
}

/* 菜单设置本周期电量后调用：仅登记待发请求，实际帧由 JinGuiTask 串行下发 */
void JinGuiTriggerEnergySet(uint8_t idx, uint32_t val001kWh)
{
    if (idx >= JINGUI_TOTAL_USER)
        return;
    s_energyValue[idx]   = val001kWh;
    s_energyPending[idx] = 1;
}

/* 找出"阈值同步连续占拍"窗口打开的那一路（s_ocBurst>0），返回 0xFF 表示没有。
   作用是让该路连着几拍都能拿到发送配额（写/读交替），而不是等一整圈才轮到一次。 */
static uint8_t JinGuiFindBurstUnit(void)
{
    for (uint8_t i = 0; i < JINGUI_TOTAL_USER; i++) {
        if (s_ocBurst[i] > 0 && s_ocPhase[i] == 0)   /* 只认仍在同步中的路，已完成/放弃的不占拍 */
            return i;
    }
    return 0xFF;
}

void JinGuiOnTick(void)
{
    /* 每个任务周期只处理一个空开（s_curIdx），按轮换推进，每周期只发一条指令：
       1) 目标态变化（含首轮 0xFF -> 真实态）且未处于"突发后回读"状态 -> 发突发（分合闸）；
       2) 否则 -> 发轮询（0x16 批量查询），并清除回读标志。
       s_forcePoll 在突发后置 1，使下一轮（无论目标态是否变化）强制走轮询回读，
       以确认上一次突发是否成功；回读轮次 s_forcePoll 清零，后续重新判定目标态。
       实际发送优先级：分/合闸突发 > 阈值同步(读3005H) > 待发电量 > 0x16 轮询；
       本拍发送对象 = 优先路（菜单/协议刚改阈值的那一路，借用一拍配额）或当前轮转路 s_curIdx。 */
    uint8_t idx;
    if (s_prioOc != 0) {
        idx = (uint8_t)(s_prioOc - 1);   /* 优先路：直接用掉本拍发送配额（s_curIdx 照常推进） */
        s_prioOc = 0;
    } else {
        idx = JinGuiFindBurstUnit();     /* 阈值同步"连续占拍"：窗口打开时本拍继续服务该路 */
        if (idx == 0xFF) {
            if (s_curIdx >= JINGUI_TOTAL_USER)
                s_curIdx = 0;
            idx = s_curIdx;
        }
    }

    uint8_t tgt = s_burstTarget[idx];   /* 来自 JinGuiRefreshBurstTarget 刷新的下电决策目标态：1=分闸 0=合闸 */

    /* 分/合闸（安全相关）最高优先：阈值同步期间该路只发 0x03 读帧，若被它挤在后面，
       下电判定已经出来但空开迟迟不动作（原来最多被挡 5 圈）。 */
    if ((s_lastSent[idx] != tgt) && (s_forcePoll[idx] == 0)) {
        JinGuiSendBurstCmd(idx, tgt);   /* tgt 已是统一表示 1=分闸/0=合闸 */
        s_lastSent[idx] = tgt;
        s_forcePoll[idx] = 1;           /* 突发后下一轮该路强制轮询回读 */
        s_curIdx++;
        return;
    }

    /* 阈值同步中（phase=0）：本拍只发阈值相关帧。
       - 连续 JINGUI_OC_BLIND_TRY 次读都没收到任何应答 -> 盲下发一次设定值（保证设置能下去）；
       - 否则发 0x03 读 3005H，交给应答处理里比对/下发/复核；
       - 发送尝试数达到 JINGUI_OC_TRY_MAX -> 放弃转 0x16（从站一直不应答也不会死占该路）。 */
    if (s_ocPhase[idx] == 0) {
        /* 连续占拍窗口（读到不一致并补写后由 handler 开启）：窗口内继续发读 3005H，
           应答若仍不一致 handler 会立刻再补一帧写 -> 形成"写/读交替"，每拍一轮（≈0.2~0.35s）。 */
        if (s_ocBurst[idx] > 0) {
            s_ocBurst[idx]--;
            JinGuiSendOcRead(idx);
            s_ocTryCnt[idx]++;
            if (s_ocTryCnt[idx] >= JINGUI_OC_TRY_MAX)
                JinGuiOcGiveUp(idx);    /* 尝试耗尽：放弃（关窗口 + 必要时置失败标志） */
            s_curIdx++;
            return;
        }
        if (s_ocReadCnt[idx] == 0 && s_ocWritten[idx] == 0 &&
            s_ocTryCnt[idx] >= JINGUI_OC_BLIND_TRY) {
            uint16_t set = gJinGuiData[idx].setThd;
            if (set != 0) {                     /* setThd==0 视为未配置，不盲写（避免把 0 灌进空开） */
                JinGuiSendOcWrite(idx, set);
                s_ocWritten[idx] = 1;
            }
        } else {
            JinGuiSendOcRead(idx);
        }
        s_ocTryCnt[idx]++;
        if (s_ocTryCnt[idx] >= JINGUI_OC_TRY_MAX)
            JinGuiOcGiveUp(idx);        /* 尝试耗尽：放弃，转入 0x16 批量 */
        s_curIdx++;
        return;
    }

    /* 电量待发：优先于 0x16 轮询（仍遵循"每周期只发一条"）。
       仅下发不等响应、不校验；已在总线空闲窗口内串行发出，避免与轮询帧叠加丢包。 */
    if (s_energyPending[idx]) {
        JinGuiSendEnergyWrite(idx, s_energyValue[idx]);
        s_energyPending[idx] = 0;
        s_curIdx++;
        return;
    }

    JinGuiSendCmdData(idx);             /* 轮询（0x16 批量查询）：常规轮询或突发后回读 */
    s_forcePoll[idx] = 0;

    s_curIdx++;
}

void JinGuiRefreshBurstTarget(void)
{
    /* 每周期刷新各路"目标态"：仅从影子数据取决策结果，不下发。
       配电单元参数(PDU_CMD_*)只作为数据喂给下电引擎，下电引擎的决策结果由编排层
       每秒写入 gJinGuiData[i].pdStatus，本模块不直接参与下电控制。
       统一表示法：1=分闸 / 0=合闸（与 gJinGuiData.status 读取态一致）。
       pdStatus 取 0=需下电(分闸) / 1=上电(合闸) / 3=不动作。 */
    for (uint8_t i = 0; i < JINGUI_TOTAL_USER; i++) {
        uint8_t st = gJinGuiData[i].pdStatus;  /* 0=下电 1=上电 3=不动作（编排层同步） */
        if (st == 3) {
            /* HOLD/不动作：本周期不主动改变设备状态，保留上一周期算出的
               s_burstTarget（正常逻辑得出的目标态），不在此覆盖，避免把
               可能过期的 s_lastSent(旧分闸值) 锁死为目标、吞掉新授权合闸。 */
            continue;
        }
        /* 0=下电(分闸) / 1=上电(合闸) -> 统一表示 1=分闸 0=合闸 */
        s_burstTarget[i] = (st == 0) ? 1 : 0;
    }
}

/* ⭐ N28+：接入看门狗心跳（g_hb 定义于 freertos_demo.cpp ✓，编号 HB_JINGUI = 10 ✓）*/
extern volatile uint32_t g_hb[];
#define HB_JINGUI    10u
#define HB_REPORT(id)   (g_hb[(id)]++)

void JinGuiTask(void *pvParameters)
{
    (void)pvParameters;
    vTaskDelay(pdMS_TO_TICKS(1000));    /* 上电先等空开自身就绪，避免首轮帧无响应 */
    const TickType_t delay = pdMS_TO_TICKS(200);  /* 每 200ms 发一路读查询 */
    for (;;) {
        HB_REPORT(HB_JINGUI);           /* ⭐ N28+ 心跳：每 200 ms 一轮 ✓（阻塞时由规则跳过 ✓）*/
        JinGuiRefreshBurstTarget();     /* 先刷新各路下电决策目标态（仅取数，不下发） */
        JinGuiOnTick();                 /* 再按 s_curIdx 轮换：本周期只发一路（突发或轮询） */
        JinGuiOutLineCheckCount();      /* 每 200ms 递减 onlineCnt，约 20s 无响应判离线 */

        /* 等待 ISR 经事件组通知的接收帧（无帧则超时 200ms 后继续下一轮查询）。
           rs485_1_rxbuf 会被 DMA 覆盖，数据已由 JinGuiRecvCallback 拷到 s_rxFrame。 */
        EventBits_t bits = xEventGroupWaitBits(xUartEventGroup, UART_EVENT_BIT_6,
                                               pdTRUE, pdFALSE, delay);
        if (bits & UART_EVENT_BIT_6) {
            uint16_t len = s_rxLen;
            static uint8_t frame[RS485_1_RX_BUF_SIZE];   /* static：移出任务栈，避免栈溢出踩踏 DealWithJinGuiData 的 p 参数 */
            memcpy(frame, s_rxFrame, len);   /* 先拷出到局部，避免 ISR 覆盖 s_rxFrame */

            /* 非合法 Modbus 帧 或 非京硅地址 -> 还原到 cmdbuf[2]，保留原命令接口行为 */
            if (CheckModbusRTUFrame(frame, len) == 0 || JinGuiFindIndexByAddr(frame[0]) < 0) {
                uint16_t c = (len > 20) ? 20 : len;
                memcpy(&cmdbuf[2][0], frame, c);
            } else {
                DealWithJinGuiData(frame, len);
            }
            vTaskDelay(pdMS_TO_TICKS(200));   /* 成功收到并解析后才延时 200ms，给从站留处理间隔 */
        }
    }
}

/* 菜单 active：把当前选中分路 gJinGuiData[gJinGuiMenuIdx] 的实时数据填入 DISPLAY_BUFF。
   DISPLAY_BUFF(0) 由 itemJinGuiMenu 的"分路选择"项上下键修改，此处回读同步索引。 */
uint8_t JinGuiMenuActiv(Display *_display)
{
    /* DISPLAY_BUFF(0) 为列表 0 基索引（0=第1路...11=第12路），与 gJinGuiRouteListInner 下标一致 */
    uint8_t idx = DISPLAY_BUFF(0);
    if (idx >= JINGUI_TOTAL_USER)
        idx = 0;
    gJinGuiMenuIdx = idx;

    JinGuiSwitchData *d = &gJinGuiData[gJinGuiMenuIdx];

    if (_display->m_EnterStatus != 3) {   /* 非编辑态刷新实时数据（编辑态时保留用户选择不动） */
        /* 注意：不要回写 DISPLAY_BUFF(0)，分路号由菜单框架（上下键/确定）维护，
           回写会覆盖用户刚选中的值导致"一确定就跳路"。 */
        DISPLAY_BUFF(1) = d->online;                   /* 在线状态 0/1 -> 列表"离线"/"在线" */
        DISPLAY_BUFF(2) = d->status;  /* 1=分闸 0=合闸 -> 列表"合闸"/"分闸" */
        VALU16(DISPLAY_BUFF(3)) = d->val_u;            /* 电压 0.01V */
        VALU16(DISPLAY_BUFF(5)) = d->val_a;            /* 电流 0.1A */
        VALU16(DISPLAY_BUFF(7)) = d->val_p;            /* 功率 0.01kW */
        VALU16(DISPLAY_BUFF(9)) = d->val_e;            /* 电能 实际值×100（%G.2 显示） */
        VALU16(DISPLAY_BUFF(11)) = d->ocProtect;       /* 过流保护阈值 0.01A（空开3005H读回值，%F.2A 显示） */
    }
    return 0;
}
