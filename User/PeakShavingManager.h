#ifndef PEAK_SHAVING_MANAGER_H
#define PEAK_SHAVING_MANAGER_H

#include <stdint.h>
#include <stdbool.h>

// 独立 PARAFAT 对象（在 InitAllFunAndPara.cpp 定义）
class ParaFat;
extern ParaFat parafatPeak;

// Flash 基址：独立 4KB 页（与主参数 0x08080000 不同页）
#define FLASH_PARA_PEAK  0x08081000

// ---------------- 参数 ID（parafatPeak 独立命名空间，1~250）----------------
#define PEAK_PARA_ENABLE        1   // 使能(0/1)
#define PEAK_PARA_SAFE_SOC      2   // 安全放电 SOC 下限(%)
#define PEAK_PARA_SAFE_VOLT     3   // 安全放电电压(0.01V)
#define PEAK_PARA_PRICE_PEAK    4   // 尖峰电价(分/kWh)
#define PEAK_PARA_PRICE_HIGH    5   // 高峰电价(分/kWh)
#define PEAK_PARA_PRICE_FLAT    6   // 平段电价(分/kWh)
#define PEAK_PARA_PRICE_VALLEY  7   // 低谷电价(分/kWh)
#define PEAK_PARA_ACTIVE_SCHED  8   // 当前编辑的时间表(0~4)

// 时间表 s(0~4) 第 h(0~23) 小时，4 字节打包 4 个时段：
//   时段 i(0~3) 占 8bit：bit[i*4 +0..3] = 子状态(4bit)；bit[16 + i*4 +0..3] = 动作(4bit)
#define PEAK_SCHED_SLOT(s,h)    (100 + (s)*25 + (h))
// 时间表 s 日期范围：uint32，高16=startMMDD，低16=endMMDD
#define PEAK_SCHED_DATE(s)      (100 + (s)*25 + 24)

// ---------------- 枚举 ----------------
typedef enum {
    PEAK_SLOT_VALLEY = 0,  // 低谷
    PEAK_SLOT_FLAT   = 1,  // 平段
    PEAK_SLOT_HIGH   = 2,  // 高峰
    PEAK_SLOT_PEAK   = 3   // 尖峰
} PeakSlotState_E;

typedef enum {
    PEAK_ACT_IDLE   = 0,   // 不充不放
    PEAK_ACT_CHARGE = 1,   // 充电
    PEAK_ACT_DISCHG = 2    // 放电
} PeakAction_E;

// ---------------- 统计结构 ----------------
typedef struct {
    float peak_kWh;     // 尖峰时段停留(小时，近似)
    float high_kWh;     // 高峰时段停留
    float flat_kWh;     // 平段时段停留
    float valley_kWh;   // 低谷时段停留
    float charge_kWh;   // 充电动作累计(小时，近似)
    float discharge_kWh;// 放电动作累计(小时，近似)
    float totalCost;    // 总费用(元，近似，按1kW计)
} PeakShavingStats_T;

class PeakShavingManager {
public:
    void Init(void);
    void Tick(void);
    void Enable(bool en);
    bool IsEnabled(void) const { return m_enabled; }
    PeakSlotState_E GetCurrentSlotState(void) const { return m_curState; }
    PeakAction_E     GetCurrentAction(void) const { return m_curAction; }

    // 参数访问（供菜单使用）
    uint8_t  GetEnable(void) const { return m_enabled ? 1 : 0; }
    uint8_t  GetSafeSoc(void) const { return m_safeSoc; }
    uint16_t GetSafeVolt(void) const { return m_safeVolt; }
    uint16_t GetPrice(uint8_t idx) const { return (idx < 4) ? m_price[idx] : 0; }
    uint8_t  GetActiveSched(void) const { return m_activeSched; }
    void GetDate(uint8_t s, uint16_t *startMMDD, uint16_t *endMMDD) const;

    void SetEnable(uint8_t v);
    void SetSafeSoc(uint8_t v);
    void SetSafeVolt(uint16_t v);
    void SetPrice(uint8_t idx, uint16_t v);
    void SetActiveSched(uint8_t v);
    void SetDate(uint8_t s, uint16_t startMMDD, uint16_t endMMDD);

    void SetSlot(uint8_t s, uint8_t h, uint8_t i, uint8_t subState, uint8_t action);
    void GetSlot(uint8_t s, uint8_t h, uint8_t i, uint8_t *subState, uint8_t *action) const;

    void GetStats(PeakShavingStats_T *out) const;
    void ResetStats(void);

    // 时段表编辑子菜单辅助
    uint8_t  GetEditHour(void) const { return m_editHour; }
    void     SetEditHour(uint8_t h) { m_editHour = (h > 23) ? 23 : h; }
    uint8_t  GetEditQuarter(void) const { return m_editQuarter; }
    void     SetEditQuarter(uint8_t q) { m_editQuarter = (q > 3) ? 3 : q; }

private:
    void EnterPeakShaving(void);
    void ExitPeakShaving(void);
    uint8_t GetActiveScheduleIndex(void) const;
    void ExecuteAction(PeakAction_E act);
    void UpdateStats(void);
    bool CheckSafeDischarge(void) const;

    bool     m_enabled;
    bool     m_active;
    PeakSlotState_E m_curState;
    PeakAction_E    m_curAction;
    uint8_t  m_activeSched;     // 当前编辑的时间表
    uint8_t  m_editHour;        // 时段表编辑子菜单当前编辑小时
    uint8_t  m_editQuarter;     // 时段表编辑子菜单当前编辑时段(0-3, 每15分钟一段)
    uint8_t  m_safeSoc;         // %
    uint16_t m_safeVolt;        // 0.01V
    uint16_t m_price[4];        // 尖峰/高峰/平段/低谷 电价(分/kWh)
    uint32_t m_slotCache[5][24];// 时段表内存缓存
    uint16_t m_dateCache[5][2]; // 各表 start/end MMDD

    PeakShavingStats_T m_stats;
    uint8_t  m_lastHour;
    uint8_t  m_lastSlotIdx;
    uint8_t  m_lastSched;
    PeakAction_E m_lastAction;
};

extern PeakShavingManager gPeakShaving;

#endif // PEAK_SHAVING_MANAGER_H
