#include "PeakShavingManager.h"
#include "./SYSTEM/RTC/rtc.h"
#include "PbBatteryManager.h"
#include "./BSP/PARAFAT/Cparafat.h"

// 全局实例
PeakShavingManager gPeakShaving;

// ============ 初始化 ============
void PeakShavingManager::Init(void)
{
    uint32_t val;
    if (parafatPeak.getPara(PEAK_PARA_ENABLE, &val) == GET_PARA_OK) m_enabled = (val != 0);
    else m_enabled = false;

    if (parafatPeak.getPara(PEAK_PARA_SAFE_SOC, &val) == GET_PARA_OK) m_safeSoc = (uint8_t)val;
    else m_safeSoc = 50;

    if (parafatPeak.getPara(PEAK_PARA_SAFE_VOLT, &val) == GET_PARA_OK) m_safeVolt = (uint16_t)val;
    else m_safeVolt = 4600;   // 46.00V 默认

    for (int i = 0; i < 4; i++) {
        uint16_t id = PEAK_PARA_PRICE_PEAK + i;
        if (parafatPeak.getPara(id, &val) == GET_PARA_OK) m_price[i] = (uint16_t)val;
        else m_price[i] = (i == 0) ? 120 : (i == 1) ? 90 : (i == 2) ? 60 : 30;
    }

    if (parafatPeak.getPara(PEAK_PARA_ACTIVE_SCHED, &val) == GET_PARA_OK) m_activeSched = (uint8_t)val;
    else m_activeSched = 0;

    for (int s = 0; s < 5; s++) {
        uint32_t d;
        if (parafatPeak.getPara(PEAK_SCHED_DATE(s), &d) == GET_PARA_OK) {
            m_dateCache[s][0] = (uint16_t)(d >> 16);
            m_dateCache[s][1] = (uint16_t)(d & 0xFFFF);
        } else {
            m_dateCache[s][0] = 0x0101;
            m_dateCache[s][1] = 0x1231;
        }
        for (int h = 0; h < 24; h++) {
            if (parafatPeak.getPara(PEAK_SCHED_SLOT(s, h), &val) == GET_PARA_OK) m_slotCache[s][h] = val;
            else m_slotCache[s][h] = 0; // 默认：低谷 + 不充不放
        }
    }

    m_active      = false;
    m_curState    = PEAK_SLOT_FLAT;
    m_curAction   = PEAK_ACT_IDLE;
    m_editHour    = 0;
    m_editQuarter = 0;
    m_lastHour    = 0xFF;
    m_lastSlotIdx = 0xFF;
    m_lastSched   = 0xFF;
    m_lastAction  = PEAK_ACT_CHARGE; // 强制首拍下发命令
    memset(&m_stats, 0, sizeof(m_stats));
}

// ============ 每拍调用（getAdTask 1Hz）============
void PeakShavingManager::Tick(void)
{
    if (!m_enabled) {
        if (m_active) ExitPeakShaving();
        return;
    }
    if (!m_active) EnterPeakShaving();

    uint8_t hh, mm, ss, ap;
    rtc_get_time(&hh, &mm, &ss, &ap);
    uint8_t slotIdx = (hh % 24) * 4 + (mm / 15); // 0..95
    uint8_t sched   = GetActiveScheduleIndex();

    uint8_t h = slotIdx / 4, i = slotIdx % 4;
    uint8_t sub, act;
    GetSlot(sched, h, i, &sub, &act);
    m_curState = (PeakSlotState_E)sub;
    PeakAction_E action = (PeakAction_E)act;

    // 安全放电预检（SOC 过低则禁止放电，改为不充不放）
    if (action == PEAK_ACT_DISCHG && !CheckSafeDischarge()) {
        action = PEAK_ACT_IDLE;
    }

    // 同槽同方案同最终 action，跳过重复派发（安全检查已提前完成）
    if (slotIdx == m_lastSlotIdx && sched == m_lastSched && action == m_lastAction) {
        return;
    }
    m_lastSlotIdx = slotIdx;
    m_lastSched   = sched;

    m_curAction = action;
    m_lastAction = action;
    ExecuteAction(action);
    UpdateStats();
}

// ============ 进入/退出 ============
void PeakShavingManager::EnterPeakShaving(void)
{
    m_active = true;
    // 强制首拍下发：清空变化跟踪
    m_lastSlotIdx = 0xFF;
    m_lastSched   = 0xFF;
    m_lastAction  = PEAK_ACT_CHARGE;
}

void PeakShavingManager::ExitPeakShaving(void)
{
    m_active = false;
    gBatteryManager.SetPeakCmd(PEAK_CMD_RELEASE); // 交还正常充电控制
}

// ============ 当前生效时间表（按日期区间匹配）============
uint8_t PeakShavingManager::GetActiveScheduleIndex(void) const
{
    uint8_t y, m, d, w;
    rtc_get_date(&y, &m, &d, &w);
    uint16_t cur = ((uint16_t)m << 8) | d;
    for (uint8_t s = 0; s < 5; s++) {
        uint16_t st = m_dateCache[s][0];
        uint16_t en = m_dateCache[s][1];
        if (st <= en) {
            if (cur >= st && cur <= en) return s;
        } else { // 跨年区间
            if (cur >= st || cur <= en) return s;
        }
    }
    return m_activeSched; // 无匹配则用编辑表
}

// ============ 动作执行（驱动 PbBatteryManager 状态机）============
void PeakShavingManager::ExecuteAction(PeakAction_E act)
{
    switch (act) {
        case PEAK_ACT_CHARGE: // 充电：交还正常充电控制（PID 浮充）
            gBatteryManager.SetPeakCmd(PEAK_CMD_RELEASE);
            break;
        case PEAK_ACT_DISCHG: // 放电：进测试态，强制地板电压
            if (//!gBatteryManager.IsPeakControlled() &&
                gBatteryManager.GetPbBatteryManagerChargeStatus() != TestStatus) {
                gBatteryManager.SetPeakDischargeVolFloor((uint32_t)m_safeVolt * VOL_MULTIPLE);
                gBatteryManager.SetPeakSafeSoc(m_safeSoc);
                gBatteryManager.SetPeakCmd(PEAK_CMD_DISCHARGE);
            }
            break;
        case PEAK_ACT_IDLE: // 不充不放：保持态
        default:
            gBatteryManager.SetPeakCmd(PEAK_CMD_HOLD);
            break;
    }
}

// ============ 安全放电检查 ============
bool PeakShavingManager::CheckSafeDischarge(void) const
{
    // GetBatSoc 返回 permil(0~10000)
    return gBatteryManager.GetBatSoc(0) >= (uint16_t)m_safeSoc * 100;
}

// ============ 统计（近似：按 1 秒=1/3600 小时，1kW 负载估算）============
void PeakShavingManager::UpdateStats(void)
{
    float dh = 1.0f / 3600.0f;
    switch (m_curState) {
        case PEAK_SLOT_PEAK:   m_stats.peak_kWh   += dh; break;
        case PEAK_SLOT_HIGH:   m_stats.high_kWh   += dh; break;
        case PEAK_SLOT_FLAT:   m_stats.flat_kWh   += dh; break;
        case PEAK_SLOT_VALLEY: m_stats.valley_kWh += dh; break;
    }
    float price = (m_curState == PEAK_SLOT_PEAK) ? m_price[0]
                : (m_curState == PEAK_SLOT_HIGH) ? m_price[1]
                : (m_curState == PEAK_SLOT_FLAT) ? m_price[2]
                                                 : m_price[3];
    m_stats.totalCost += dh * (price / 100.0f); // 分/kWh -> 元/kWh
    if (m_curAction == PEAK_ACT_CHARGE)  m_stats.charge_kWh    += dh;
    if (m_curAction == PEAK_ACT_DISCHG)  m_stats.discharge_kWh += dh;
}

void PeakShavingManager::GetStats(PeakShavingStats_T *out) const
{
    if (out) *out = m_stats;
}
void PeakShavingManager::ResetStats(void)
{
    memset(&m_stats, 0, sizeof(m_stats));
}

// ============ 参数读写（回写 parafatPeak）============
void PeakShavingManager::SetEnable(uint8_t v)
{
    m_enabled = (v != 0);
    parafatPeak.setPara(PEAK_PARA_ENABLE, m_enabled ? 1 : 0, 0, 4);
}
void PeakShavingManager::Enable(bool en)
{
    SetEnable(en ? 1 : 0);
}
void PeakShavingManager::SetSafeSoc(uint8_t v)
{
    m_safeSoc = v;
    parafatPeak.setPara(PEAK_PARA_SAFE_SOC, v, 0, 4);
}
void PeakShavingManager::SetSafeVolt(uint16_t v)
{
    m_safeVolt = v;
    parafatPeak.setPara(PEAK_PARA_SAFE_VOLT, v, 0, 4);
}
void PeakShavingManager::SetPrice(uint8_t idx, uint16_t v)
{
    if (idx < 4) {
        m_price[idx] = v;
        parafatPeak.setPara(PEAK_PARA_PRICE_PEAK + idx, v, 0, 4);
    }
}
void PeakShavingManager::SetActiveSched(uint8_t v)
{
    m_activeSched = (v > 4) ? 4 : v;
    parafatPeak.setPara(PEAK_PARA_ACTIVE_SCHED, m_activeSched, 0, 4);
}
void PeakShavingManager::GetDate(uint8_t s, uint16_t *startMMDD, uint16_t *endMMDD) const
{
    if (s < 5) {
        if (startMMDD) *startMMDD = m_dateCache[s][0];
        if (endMMDD)   *endMMDD   = m_dateCache[s][1];
    }
}
void PeakShavingManager::SetDate(uint8_t s, uint16_t startMMDD, uint16_t endMMDD)
{
    if (s < 5) {
        m_dateCache[s][0] = startMMDD;
        m_dateCache[s][1] = endMMDD;
        parafatPeak.setOpLogEnabled(false);   // 时段表不记逐条日志（方案a）
        parafatPeak.setPara(PEAK_SCHED_DATE(s), ((uint32_t)startMMDD << 16) | endMMDD, 0, 4);
        parafatPeak.setOpLogEnabled(true);
    }
}

// 单小时 4 时段编解码：子状态占低4bit，动作占高4bit（每时段 8bit）
void PeakShavingManager::SetSlot(uint8_t s, uint8_t h, uint8_t i, uint8_t subState, uint8_t action)
{
    if (s > 4 || h > 23 || i > 3) return;
    uint32_t enc = m_slotCache[s][h];
    enc &= ~((uint32_t)0xF << (i * 4));        // 清子状态
    enc &= ~((uint32_t)0xF << (16 + i * 4));   // 清动作
    enc |=  ((uint32_t)(subState & 0xF) << (i * 4));
    enc |=  ((uint32_t)(action   & 0xF) << (16 + i * 4));
    m_slotCache[s][h] = enc;
    parafatPeak.setOpLogEnabled(false);   // 时段表不记逐条日志（方案a）
    parafatPeak.setPara(PEAK_SCHED_SLOT(s, h), enc, 0, 4);
    parafatPeak.setOpLogEnabled(true);
}
void PeakShavingManager::GetSlot(uint8_t s, uint8_t h, uint8_t i, uint8_t *subState, uint8_t *action) const
{
    if (s > 4 || h > 23 || i > 3) {
        if (subState) *subState = 0;
        if (action)   *action   = 0;
        return;
    }
    uint32_t enc = m_slotCache[s][h];
    if (subState) *subState = (uint8_t)((enc >> (i * 4)) & 0xF);
    if (action)   *action   = (uint8_t)((enc >> (16 + i * 4)) & 0xF);
}
