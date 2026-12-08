#include "PbBatteryManager.h"
#include "./BSP/PARAFAT/Cparafat.h"   /* parafat 实例（P0 解耦：不再经上帝头传递） */
#include "./SYSTEM/RTC/rtc.h"
#include "./BSP/ParaLog/ParaLog.h"
#include "BatTestLog.h"
#include "allpara.h"
#include <math.h>

#include  "InitAllFunAndPara.h"
#define TEST 1


#define    SAVE_NONE     0
#define    SAVE_EN_PARA  1
#define    SAVE_SET_THD  2
#define    SAVE_SET_DELAY 3
#define    SAVE_SET_CAP   4
#define    SAVE_SET_CurEn   5
#define    SAVE_SET_CurRange 6
#define    SAVE_FLOAT_EQAUL 7
#define    SAVE_TEST_LOW    8

#define    CAP_SCALE 10   //储存参数 1表示 10AH时，10表示100AH,因此最大容量为 2550AH
#define    RANGE_SCALE 10  //储存参数 1表示 10A ,  10表示100A, 因此最大量程为 2550A

#define SOC_SOH1_BKP RTC_BKP1  //定义储存SOC1 actualCap1 备份寄存器
#define SOC_SOH2_BKP RTC_BKP2  //定义储存SOC2 actualCap2 备份寄存器
#define SOC_SOH3_BKP RTC_BKP3  //定义储存SOC3 actualCap3 备份寄存器
#define SOC_SOH4_BKP RTC_BKP4  //定义储存SOC4 actualCap4 备份寄存器
#define SOC_SOH_CRC_BKP RTC_BKP5

// 周期均充计数持久化备份寄存器（BKP6=计数低32位, BKP7=计数高32位, BKP8=CRC8校验）
#define EQ_PERIOD_CNT_LO_BKP RTC_BKP6
#define EQ_PERIOD_CNT_HI_BKP RTC_BKP7
#define EQ_PERIOD_CNT_CRC_BKP RTC_BKP8


extern uint32_t PbEnPara ;
extern uint32_t PbSetDelay ;
extern uint32_t PbSetThd ;
  uint32_t PbSetRateCap;
	uint32_t PbSetCurEn;
  uint32_t PbSetCurRange;
	uint32_t PbFloatEqual;
	uint32_t PbTestLow;



PbBatteryManager gBatteryManager;


//辅助函数//

//#define CRC8_INIT_VALUE    0x00
#define CRC8_INIT_VALUE 0xFF  // 改为非0初始值（如0xFF）

/**
 * @brief CRC8 校验多项式 (x^8 + x^2 + x^1 + 1) -> 0x07
 * 这是工业中最常用的 CRC8 多项式，适配多数 IC 通信/存储校验场景
 */
#define CRC8_POLYNOMIAL    0x07

/**
 * @brief 计算单个字节的 CRC8 值
 * @param crc_in: 输入的初始 CRC 值
 * @param data: 待校验的单个字节
 * @return 计算后的 CRC8 值
 */
uint8_t crc8_byte(uint8_t crc_in, uint8_t data)
{
    uint8_t crc = crc_in;
    crc ^= data;  // 先与输入数据异或
    
    // 逐位计算（8位）
    for (uint8_t i = 0; i < 8; i++)
    {
        if (crc & 0x80)  // 检查最高位是否为1
        {
            crc = (crc << 1) ^ CRC8_POLYNOMIAL;
        }
        else
        {
            crc <<= 1;
        }
    }
    
    return crc;
}

/**
 * @brief 计算字节数组的 CRC8 校验值
 * @param data: 待校验的字节数组
 * @param length: 数组长度
 * @return 最终的 CRC8 校验值
 */
uint8_t crc8_array(const uint8_t *data, size_t length)
{
    // 参数合法性检查（工业场景必备）
    if (data == NULL || length == 0)
    {
        return CRC8_INIT_VALUE;
    }
    
    uint8_t crc = CRC8_INIT_VALUE;
    for (size_t i = 0; i < length; i++)
    {
        crc = crc8_byte(crc, data[i]);
    }
    
    return crc;
}





















// ===================== 底层硬件接口弱实现，可直接对接实际驱动 =====================
__attribute__((weak)) void HardwareSetSysVoltage(uint32_t volSet)
{
    (void)volSet;
}



// SOC/SOH 重置日志的事件 ID（4 路各占一个，见 ParaLog.h 的 SysOpLogId）
static uint8_t BatSocResetOpLogId(uint8_t ch)
{
    static const uint8_t lut[BATTERY_CHANNEL_MAX] = {
        SYS_OPLOG_BAT_SOC1_RESET, SYS_OPLOG_BAT_SOC2_RESET,
        SYS_OPLOG_BAT_SOC3_RESET, SYS_OPLOG_BAT_SOC4_RESET
    };
    return lut[(ch < BATTERY_CHANNEL_MAX) ? ch : 0];
}

static uint8_t BatSohResetOpLogId(uint8_t ch)
{
    static const uint8_t lut[BATTERY_CHANNEL_MAX] = {
        SYS_OPLOG_BAT_SOH1_RESET, SYS_OPLOG_BAT_SOH2_RESET,
        SYS_OPLOG_BAT_SOH3_RESET, SYS_OPLOG_BAT_SOH4_RESET
    };
    return lut[(ch < BATTERY_CHANNEL_MAX) ? ch : 0];
}

// 均充电流系数(0.01C) → 绝对电流(0.01A)：0.01C × 容量(Ah) = 0.01A 值
static inline int32_t EqCurAbs(uint8_t coef, uint16_t capAh)
{
    return (int32_t)coef * (int32_t)capAh;
}

void PbBatteryManager::SaveSocSohToBkp(uint8_t ch)
{
    // 校验通道号合法性
    if (ch >= BATTERY_CHANNEL_MAX || BATTERY_CHANNEL_MAX > 4) {
        return; // 限制最多4个通道，适配CRC汇总寄存器的32位容量
    }

    // 1. 组装SOC(2字节)+SOH(2字节)到32位缓冲区
    uint32_t soc_soh_buf = 0;
    // 低16位：完整SOC（2字节，无精度丢失）
    ((uint16_t *)&soc_soh_buf)[0] = (uint16_t)m_batCh[ch].soc;
    // 高16位：完整actualCap（2字节，单位1Ah）
    ((uint16_t *)&soc_soh_buf)[1] = (uint16_t)m_batCh[ch].actualCap;

    // 2. 计算当前通道SOC+actualCap的CRC8（基于4字节完整数据）
    uint8_t crc8 = crc8_array((uint8_t *)&soc_soh_buf, 4);

    // 3. 将SOC+SOH写入对应备份寄存器
    switch(ch) {
        case 0: SOC_SOH1_BKP = soc_soh_buf; break;
        case 1: SOC_SOH2_BKP = soc_soh_buf; break;
        case 2: SOC_SOH3_BKP = soc_soh_buf; break;
        case 3: SOC_SOH4_BKP = soc_soh_buf; break;
        default: return;
    }

    // 4. 更新CRC汇总寄存器（仅新增的1个寄存器，存储4个通道的CRC）
    uint32_t crc_total_buf = SOC_SOH_CRC_BKP; // 先读取当前CRC寄存器值
    // 清除当前通道的旧CRC位，再写入新CRC
    crc_total_buf &= ~(0xFF << (ch * 8));    // 掩码：对应通道的8位清零
    crc_total_buf |= (uint32_t)crc8 << (ch * 8); // 新CRC写入对应位段
    SOC_SOH_CRC_BKP = crc_total_buf;          // 写回CRC汇总寄存器
}

/**
 * @brief 从备份寄存器读取指定通道的完整2字节SOC/2字节actualCap，并校验CRC
 * @param ch: 电池通道号（0~3）
 * @param soc: 输出参数，存储读取的完整2字节SOC（0~10000）
 * @param actCap: 输出参数，存储读取的完整2字节actualCap（0~65535，单位1Ah）
 * @return true: 读取成功且CRC校验通过；false: 校验失败或通道错误
 */
bool PbBatteryManager::ReadSocSohFromBkp(uint8_t ch, uint16_t &soc, uint16_t &actCap)
{
    // 校验通道号合法性
    if (ch >= BATTERY_CHANNEL_MAX || BATTERY_CHANNEL_MAX > 4) {
        return false;
    }

    // 1. 读取对应通道的SOC+SOH数据
    uint32_t soc_soh_buf = 0;
    switch(ch) {
        case 0: soc_soh_buf = SOC_SOH1_BKP; break;
        case 1: soc_soh_buf = SOC_SOH2_BKP; break;
        case 2: soc_soh_buf = SOC_SOH3_BKP; break;
        case 3: soc_soh_buf = SOC_SOH4_BKP; break;
        default: return false;
    }

    // 2. 解析完整2字节SOC和actualCap（无精度丢失）
    soc = ((uint16_t *)&soc_soh_buf)[0]; // 低16位=SOC
    actCap = ((uint16_t *)&soc_soh_buf)[1]; // 高16位=actualCap

    // 3. 读取CRC汇总寄存器，提取当前通道的CRC值
    uint32_t crc_total_buf = SOC_SOH_CRC_BKP;
    uint8_t stored_crc = (crc_total_buf >> (ch * 8)) & 0xFF; // 提取对应8位的CRC

    // 4. 重新计算当前通道数据的CRC，验证一致性
    uint8_t calc_crc = crc8_array((uint8_t *)&soc_soh_buf, 4);
    if (calc_crc != stored_crc) {
        return false; // CRC校验失败，数据异常
    }

    return true; // 读取成功且校验通过
}

// ========== 周期均充计数持久化(BKP6/7=计数, BKP8=CRC8) ==========
void PbBatteryManager::SaveEqPeriodCntToBkp(void)
{
    uint32_t lo = (uint32_t)(m_autoEqualCycleTimer & 0xFFFFFFFFULL);
    uint32_t hi = (uint32_t)(m_autoEqualCycleTimer >> 32);
    uint8_t buf[8];
    memcpy(buf, &lo, 4);
    memcpy(buf + 4, &hi, 4);
    uint8_t crc = crc8_array(buf, 8);
    EQ_PERIOD_CNT_LO_BKP = lo;
    EQ_PERIOD_CNT_HI_BKP = hi;
    EQ_PERIOD_CNT_CRC_BKP = crc;
}

bool PbBatteryManager::ReadEqPeriodCntFromBkp(void)
{
    uint32_t lo = EQ_PERIOD_CNT_LO_BKP;
    uint32_t hi = EQ_PERIOD_CNT_HI_BKP;
    uint8_t stored_crc = (uint8_t)EQ_PERIOD_CNT_CRC_BKP;
    uint8_t buf[8];
    memcpy(buf, &lo, 4);
    memcpy(buf + 4, &hi, 4);
    uint8_t calc_crc = crc8_array(buf, 8);
    if (calc_crc != stored_crc) {
        m_autoEqualCycleTimer = 0;
        return false; // 校验失败,计数从0开始
    }
    m_autoEqualCycleTimer = ((uint64_t)hi << 32) | lo;
    return true;
}

// ========== 核心函数实现 ==========
void PbBatteryManager::CurLimitAndVolAdj(void)
{
    // 市电停电→恢复的上升沿检测（铅酸需从49V重新爬升）
    if (gmoduleAC && gmoduleAC->isAcStop == AC_ON && m_prevAcStop == AC_STOP)
    {
        if (m_isPbBattery)
            m_adjTargetVol = 4900 * VOL_MULTIPLE;  // 铅酸：从49V重新爬升（mV）
    }
    m_prevAcStop = gmoduleAC ? gmoduleAC->isAcStop : m_prevAcStop;

    // 1. 安全时间差计算
    m_timeDiffMs = GetTimeDiffMs();

    // 周期均充计数累加(仅使能且处于浮充状态)
    if (m_setAutoEqualPeriodEn && m_workStatus == FloatStatus && m_isPbBattery) {
        if (m_autoEqualCycleTimer < UINT64_MAX - m_timeDiffMs) {
            m_autoEqualCycleTimer += m_timeDiffMs;
        }
        // BKP写节流:每60s持久化一次,避免频繁写备份域
        m_autoEqualBkpWriteTimer += m_timeDiffMs;
        if (m_autoEqualBkpWriteTimer >= 60000) {
            m_autoEqualBkpWriteTimer = 0;
            SaveEqPeriodCntToBkp();
        }
    }

    // 4. 计算总电流(临界区保护)
    taskENTER_CRITICAL();
    CalculateTotalChargePara();
    taskEXIT_CRITICAL();

    // 5. 故障检查（检测到故障时设置 m_workStatus = FaultStatus，由switch统一分发处理）
    CheckFaultState();

    // 5.5 错峰接管（故障时不接管，安全优先）
    if (m_workStatus != FaultStatus)
    {
        switch (m_peakCmd)
        {
            case PEAK_CMD_DISCHARGE:
                // 安全检查已在 Tick() 的 CheckSafeDischarge() 完成，此处不拦截 HoldStatus
                // 避免 HoldStatus 残留导致放电永久锁死
                if (m_workStatus != TestStatus)
                {
                    m_preTestChargeMode = m_chargeMode;
                    m_testTimer = 0;
                    m_batTestResult.dischargeCap = 0;
                    m_workStatus = TestStatus;
                }
                m_peakDischargeActive = true;
                m_peakHoldActive = false;
                break;
            case PEAK_CMD_HOLD:
                if (m_workStatus != HoldStatus) {
                    m_workStatus = HoldStatus;
                    // 采样进入HOLD瞬间的电池电压作为闭环起点
                    m_holdTargetVol = (uint32_t)SafeReadBatVol() * VOL_MULTIPLE;
                    // 以锁存电压作为闭环起点，避免第一拍从旧遗留电压突跳
                    m_adjTargetVol = m_holdTargetVol;
                }
                m_peakHoldActive = true;
                m_peakDischargeActive = false;
                break;
            case PEAK_CMD_RELEASE:
            default:
                if (m_peakDischargeActive || m_peakHoldActive)
                {
                    m_peakDischargeActive = false;
                    m_peakHoldActive = false;
                    if (m_workStatus == HoldStatus || m_workStatus == TestStatus)
                        m_workStatus = IdleStatus;
                }
                break;
        }
    }

    // 6. 状态机核心逻辑（按主状态分发）
    switch (m_workStatus)
    {
        case IdleStatus:
            HandleIdleState();
            break;
        case FloatStatus:
        case EqualStatus:
            HandleChargingState();
            break;
        case DisChargeStatus:
            HandleDischargingState();
            break;
        case TestStatus:
            HandleTestState();
            break;
        case HoldStatus:
            HandleHoldState();
            break;
        case FaultStatus:
            HandleFaultState();
            break;
        default:
            m_workStatus = IdleStatus; // 异常状态回退到空闲
            break;
    }

    // 7. 硬件电压输出
    HardwareSetSysVoltage(m_adjTargetVol);
}

// ========== 状态机子函数实现 ==========
void PbBatteryManager::HandleIdleState(void)
{
    // 1. 判断是否进入充电态（带防抖动）
    if (m_totalChargeCur >= ENTER_DISCHARGE_THRESHOLD && !m_enterTestCtr)
    {
        m_chargeStateDebounceCnt++;
           if (m_chargeStateDebounceCnt >= STATE_SWITCH_DEBOUNCE_CNT)
						{
								// 默认进入浮充（基础状态）
								m_workStatus = FloatStatus;
								m_chargeMode = ChargeModeFloat;
								m_chargeStateDebounceCnt = 0;

						}
    }
    // 2. 判断是否进入放电态
    else if (m_totalChargeCur < ENTER_DISCHARGE_THRESHOLD && !m_enterTestCtr )
    {
        m_workStatus = DisChargeStatus;
			  m_chargeStateDebounceCnt = 0;
			  m_disChageTimer = 0;
    }
    // 3. 判断是否进入测试态
    else if (m_enterTestCtr && !m_peakDischargeActive && !m_peakHoldActive)
    {
        m_workStatus = TestStatus;
        m_preTestChargeMode = m_chargeMode; // 保存测试前模式
        m_chargeMode = ChargeModeTest;
        m_testTimer = 0;
        m_batTestResult.dischargeCap = 0;
			  m_chargeStateDebounceCnt = 0;
    }
    // 4. 空闲态默认电压（浮充电压）
    else
    {
        m_chargeStateDebounceCnt = 0;
        m_adjTargetVol = SafeReadFloatVol() * VOL_MULTIPLE;
    }
}

void PbBatteryManager::HandleChargingState(void)
{
    const uint32_t lowLimitVoltage = (uint32_t)SafeReadLowLimitVol() * VOL_MULTIPLE;
    const uint32_t floatVol = (uint32_t)SafeReadFloatVol() * VOL_MULTIPLE;
    const uint32_t equalVol = (uint32_t)SafeReadEqualVol() * VOL_MULTIPLE;
    const uint32_t maxLimitVoltage = (m_chargeMode == ChargeModeEqual) ? equalVol : floatVol;

    taskENTER_CRITICAL();

    // 1. 浮充锁定状态处理
    if (m_lockState == VolLockStateLock)
    {
        if (m_floatLockTimer > m_timeDiffMs)
        {
            m_floatLockTimer -= m_timeDiffMs;
        }
        else
        {
            m_floatLockTimer = 0U;
            m_floatLockFlag = false;
            m_lockState = VolLockStateIdle;
        }
    }

    // 2. 按充电子状态处理
    if (m_floatLockFlag)
    {
        // 浮充锁定子态
        HandleFloatLockSubState(lowLimitVoltage);
    }
    else if (m_workStatus == EqualStatus)
    {
        // 均充子态
        HandleEqualSubState(equalVol);
    }
    else if (m_workStatus == FloatStatus)
    {
        // 浮充子态
        HandleFloatSubState(floatVol);
    }

    // 3. 恒流调压（所有充电态都需要）
    HandleCCAdjSubState( lowLimitVoltage, maxLimitVoltage);

    // 4. 电压钳位（防止超上限/下限）
    m_adjTargetVol = (m_adjTargetVol < lowLimitVoltage) ? lowLimitVoltage : m_adjTargetVol;
    m_adjTargetVol = (m_chargeMode  == ChargeModeEqual) ? 
                    (m_adjTargetVol > equalVol ? equalVol : m_adjTargetVol) :
                    (m_adjTargetVol > floatVol ? floatVol : m_adjTargetVol);

    // 5. 充电切放电/空闲判断（临界区内，防止状态不一致）
    if (m_totalChargeCur < ENTER_DISCHARGE_THRESHOLD)
    {
        m_workStatus = DisChargeStatus;
        m_adjTargetVol = floatVol;
			  m_disChageTimer = 0;
    }
//    else if (m_totalChargeCur <= 0 && m_adjTargetVol == floatVol)
//    {
//        m_workStatus = IdleStatus;
//    }

    taskEXIT_CRITICAL();
}

void PbBatteryManager::HandleDischargingState(void)
{
    taskENTER_CRITICAL();
    // 放电态强制浮充电压，标记放电
    m_adjTargetVol = (uint32_t)SafeReadFloatVol() * VOL_MULTIPLE;
    //m_isBatDischarged = true;
    m_volAdjDir = VolAdjDirIdle;
	
	  // ========== 2. 关键状态重置 ==========
  
    m_equalExitTimer = 0;
    m_equalExitMaxTimer = 0;
    m_floatToEqualDebounceCnt = 0;
	
	   if (m_disChageTimer < UINT32_MAX - m_timeDiffMs)
        {
            m_disChageTimer += m_timeDiffMs;
        }
        else
        {
            m_disChageTimer = UINT32_MAX;
        }
	
				if(m_disChageTimer > DISCHARGE_ULOCK_FLOAT_LOCK_THD){
					
					  m_floatLockFlag = false;
            m_floatLockTimer = 0;
            m_lockState = VolLockStateIdle;
					
				}
	
	
	
	
	

    // 放电结束判断（电流为0且电压正常）
	  bool isCurIdle = (m_totalChargeCur >= ENTER_DISCHARGE_THRESHOLD) ;
    if (isCurIdle)
    {
			  m_chargeStateDebounceCnt++;
			  if (m_chargeStateDebounceCnt >= STATE_SWITCH_DEBOUNCE_CNT){
          m_workStatus = FloatStatus;//放电结束后进入浮充状态
					m_chargeStateDebounceCnt=0;
				}
    }
		else
		{
			   m_chargeStateDebounceCnt=0;
		}
    taskEXIT_CRITICAL();
}

void PbBatteryManager::HandleTestState(void)
{
    const uint32_t lowLimitVoltage = (uint32_t)SafeReadLowLimitVol() * VOL_MULTIPLE;
    const uint32_t batVoltage = (uint32_t)SafeReadBatVol() * VOL_MULTIPLE;
    const uint32_t testVoltageSet = m_peakDischargeActive
        ? (uint32_t)m_peakDischargeVolFloor
        : (uint32_t)SafeReadTestVol() * VOL_MULTIPLE;
    // 使用成员变量 m_preTestDischargeAh（避免static多实例共享问题）

    taskENTER_CRITICAL();

    // 1. 首次进入测试态初始化
    if (m_testTimer == 0)
    {
        for(uint8_t i=0; i<BATTERY_CHANNEL_MAX; i++)
        {
            m_preTestDischargeAh[i] = m_batCh[i].totalDisChargeAh;
        }
    }

    // 2. 强制输出测试电压（不低于低压保护）
    m_adjTargetVol = (testVoltageSet < lowLimitVoltage) ? lowLimitVoltage : testVoltageSet;

    // 3. 测试时长累加（防溢出）
    if (m_testTimer < UINT32_MAX)
    {
        if (m_testTimer > UINT32_MAX - m_timeDiffMs)
        {
            m_testTimer = UINT32_MAX;
        }
        else
        {
            m_testTimer += m_timeDiffMs;
        }
    }

    // 4. 测试退出条件
    bool exitTestFlag = false;
    if (m_peakDischargeActive)
    {
        bool socLow = (GetBatSoc(0) < (uint16_t)m_peakSafeSoc * 100);
        if (batVoltage < testVoltageSet || socLow) exitTestFlag = true;
    }
    else
    {
        if (batVoltage < testVoltageSet) exitTestFlag = true;
        if (m_testTimer > m_testDurationSet) exitTestFlag = true;
    }

    if (exitTestFlag || m_exitTestCtr)
    {
        m_enterTestCtr = false;
        if (m_peakDischargeActive)
        {
            // 错峰放电到安全限：进入不充不放（保持），不回充电
            m_peakDischargeActive = false;
            m_peakHoldActive = true;
            m_workStatus = HoldStatus;
            // 采样进入HOLD瞬间的电池电压作为闭环起点（与 PEAK_CMD_HOLD 入口一致）
            m_holdTargetVol = (uint32_t)SafeReadBatVol() * VOL_MULTIPLE;
            m_adjTargetVol = m_holdTargetVol;
        }
        else
        {
			  m_exitTestCtr = false;
        m_batTestResult.endVoltage = batVoltage;
        m_batTestResult.testDuration = m_testTimer;
        m_batTestResult.isTestComplete = 1;
        m_chargeMode = m_preTestChargeMode;
        m_workStatus = IdleStatus; // 回退到空闲，由状态机自动判断下一步
			  m_adjTargetVol = (uint32_t)SafeReadFloatVol() * VOL_MULTIPLE;
			
        // 计算放电容量（修复溢出逻辑）
        m_batTestResult.dischargeCap = 0;
        for(uint8_t i=0; i<BATTERY_CHANNEL_MAX; i++)
        {
            if(m_batCh[i].totalDisChargeAh >= m_preTestDischargeAh[i])
            {
                m_batTestResult.dischargeCap += m_batCh[i].totalDisChargeAh - m_preTestDischargeAh[i];
            }
            else
            {
                // 正确处理uint32_t溢出
                m_batTestResult.dischargeCap += (m_batCh[i].totalDisChargeAh + (UINT32_MAX - m_preTestDischargeAh[i]) + 1);
            }
        }

        // 保存测试记录到 Flash（独立 LogRecord 实例 batTestLog）
        {
            // 结束电压：SafeReadBatVol() 单位为 0.01V，直接作为 ×100 值
            uint16_t endVoltageX100 = (uint16_t)SafeReadBatVol();
            // 测试时长：ms → 分钟
            uint32_t durMin32 = m_testTimer / 60000U;
            uint16_t testDurationMin = (durMin32 > 0xFFFFUL) ? 0xFFFF : (uint16_t)durMin32;
            // 放电容量：0.0001AH → 0.1AH（÷1000），饱和保护
            uint32_t capX10_32 = m_batTestResult.dischargeCap / 1000U;
            uint16_t dischargeCapX10 = (capX10_32 > 0xFFFFUL) ? 0xFFFF : (uint16_t)capX10_32;
            batTestLog_WriteNow(endVoltageX100, testDurationMin, dischargeCapX10,
                                (uint8_t)m_batTestResult.isTestComplete);
        }
        }
    }

    taskEXIT_CRITICAL();
}

// ========== 错峰"不充不放"电流闭环参数（约1Hz调节节奏） ==========
#define PEAK_HOLD_CUR_DEADBAND  30     // 电流死区 ±0.3A（0.01A单位），区内不调、判定为已达0
#define PEAK_HOLD_CUR_FAST      300    // 偏差 >3A 用快步长
#define PEAK_HOLD_STEP_SLOW     5      // 慢步长 0.005V/拍（0.01V单位）
#define PEAK_HOLD_STEP_FAST     30     // 快步长 0.030V/拍（0.01V单位）

void PbBatteryManager::HandleHoldState(void)
{
    // 错峰"不充不放"改为电流闭环：
    // 以总电池电流 m_totalChargeCur 为反馈(0.01A, 正=充电/负=放电)，
    // 动态微调输出电压，把净电流压到死区内。锁存电压 m_holdTargetVol 仅作闭环起点。
    // 上限钳到浮充电压(防过充)，下限钳到低压保护(防过放)。
    const uint32_t lowLimitVoltage = (uint32_t)SafeReadLowLimitVol() * VOL_MULTIPLE;
    const uint32_t floatVol = (uint32_t)SafeReadFloatVol() * VOL_MULTIPLE;

    taskENTER_CRITICAL();

    int32_t cur = m_totalChargeCur;

    if (cur > -PEAK_HOLD_CUR_DEADBAND && cur < PEAK_HOLD_CUR_DEADBAND)
    {
        // 电流已≈0，保持当前电压不动
        m_volAdjDir = VolAdjDirIdle;
    }
    else if (cur >= PEAK_HOLD_CUR_DEADBAND)
    {
        // 实际在充电 → 降压一步，抑制充电电流
        uint32_t step = (cur >= PEAK_HOLD_CUR_FAST) ? PEAK_HOLD_STEP_FAST : PEAK_HOLD_STEP_SLOW;
        m_adjTargetVol = (m_adjTargetVol > lowLimitVoltage + step) ? (m_adjTargetVol - step) : lowLimitVoltage;
        m_volAdjDir = VolAdjStateDown;
    }
    else
    {
        // 实际在放电 → 升压一步，抑制放电电流
        uint32_t step = (cur <= -PEAK_HOLD_CUR_FAST) ? PEAK_HOLD_STEP_FAST : PEAK_HOLD_STEP_SLOW;
        m_adjTargetVol = (m_adjTargetVol + step < floatVol) ? (m_adjTargetVol + step) : floatVol;
        m_volAdjDir = VolAdjStateUp;
    }

    taskEXIT_CRITICAL();
}

void PbBatteryManager::SetPeakCmd(PeakCmd_E c) { m_peakCmd = c; }
void PbBatteryManager::SetPeakDischargeVolFloor(uint32_t mv) { m_peakDischargeVolFloor = mv; }
void PbBatteryManager::SetPeakSafeSoc(uint8_t s) { m_peakSafeSoc = s; }
bool PbBatteryManager::IsPeakControlled(void) const { return m_peakDischargeActive || m_peakHoldActive; }

void PbBatteryManager::HandleFaultState(void)
{
    taskENTER_CRITICAL();
    // 故障态：强制浮充电压，关闭限流，仅保留低压保护
    m_adjTargetVol = (uint32_t)SafeReadFloatVol() * VOL_MULTIPLE;
    m_volAdjDir = VolAdjDirIdle;
  //  m_limitBattCurrEn = 0;
    m_floatLockFlag = false;
    m_lockState = VolLockStateIdle;
    // 故障清除判断
    if (m_faultStateDebounceCnt >= STATE_SWITCH_DEBOUNCE_CNT)
    {
        bool faultClear = true;
        for(uint8_t i=0; i<BATTERY_CHANNEL_MAX; i++)
        {
           if (m_batCh[i].fault_flag != 0 )//|| m_deviateCnt[i] >= 5) // 偏离计数超5次为故障
					  {
                faultClear = false;
                break;
            }
        }
        if (faultClear)
        {
            m_workStatus = IdleStatus;
            m_faultStateDebounceCnt = 0;
        }
    }
    else
    {
        m_faultStateDebounceCnt++;
    }
    taskEXIT_CRITICAL();
}

// ===================== 【全局通用】FreeRTOS无符号Tick安全时间差计算函数 - 解决溢出核心 =====================
static uint32_t SafeGetTickTimeDiffMs(uint32_t ulCurrentTick, uint32_t ulPreviousTick)
{
    uint32_t ulTimeDiffMs = 0;
    // 无符号数安全减法，完美兼容FreeRTOS Tick溢出回卷，数学上绝对正确
    if(ulCurrentTick >= ulPreviousTick)
    {
        ulTimeDiffMs = ulCurrentTick - ulPreviousTick;
    }
    else
    {
        // 溢出回卷专用计算逻辑，GD32+FreeRTOS通用无BUG
        ulTimeDiffMs = (0xFFFFFFFF - ulPreviousTick) + ulCurrentTick + 1;
    }
    return ulTimeDiffMs;
}




// ========== 异步重置SOC/SOH（菜单/SNMP触发，CalcSocSoh中执行） ==========
void PbBatteryManager::ResetSocSoh(uint8_t ch, BatResetType type, int16_t target_soc, int16_t target_soh)
{
    // 1. 无效参数校验
    if (ch >= BATTERY_CHANNEL_MAX || type == BAT_RESET_NONE) {
        return;
    }

    // 2. 目标值范围校验（0.01%精度，0~10000）
    int16_t valid_soc = (target_soc == -1) ? -1 :
                        (target_soc > 10000) ? 10000 : (target_soc < 0) ? 0 : target_soc;
    int16_t valid_soh = (target_soh == -1) ? -1 :
                        (target_soh > 10000) ? 10000 : (target_soh < 0) ? 0 : target_soh;

    // 3. 原子操作设置重置请求（避免中断/多线程冲突）
    __disable_irq();
    m_batResetCtrl.reset_type = type;
    m_batResetCtrl.reset_channel = ch;
    m_batResetCtrl.reset_request = true;
    m_batResetCtrl.target_soc_permil = valid_soc;
    m_batResetCtrl.target_soh_permil = valid_soh;
    __enable_irq();
}

// ========== 【核心函数】SOC/SOH估算 ==========
void PbBatteryManager::CalcSocSoh(uint8_t ch)
{
    // 1. 严格边界检查
    if (ch >= BATTERY_CHANNEL_MAX) {
        return;
    }
    BatChannelInfo* pBat = &m_batCh[ch];
    // 使用成员变量缓存（避免static多实例共享问题）

    // ========== 异步重置：检测并执行 ==========
    bool resetExecuted = false;
    BatResetType executedType = BAT_RESET_NONE;
    int16_t oldSocPermil = m_socPermilCache[ch];
    int16_t oldSohPermil = m_sohPermilCache[ch];
    if (m_batResetCtrl.reset_request && m_batResetCtrl.reset_channel == ch) {
        resetExecuted = true;
        executedType = m_batResetCtrl.reset_type;
        switch (m_batResetCtrl.reset_type) {
            case BAT_RESET_SOC_ONLY:
                m_socPermilCache[ch] = (m_batResetCtrl.target_soc_permil != -1)
                                 ? m_batResetCtrl.target_soc_permil
                                 : 0;
                if (m_batResetCtrl.target_soc_permil != -1) {
                    pBat->soc = m_socPermilCache[ch];
                }
                break;

            case BAT_RESET_SOH_ONLY:
                m_sohPermilCache[ch] = (m_batResetCtrl.target_soh_permil != -1)
                                 ? m_batResetCtrl.target_soh_permil
                                 : 0;
                if (m_batResetCtrl.target_soh_permil != -1) {
                    pBat->soh = m_sohPermilCache[ch];
                }
                break;

            case BAT_RESET_SOC_SOH:
                m_socPermilCache[ch] = (m_batResetCtrl.target_soc_permil != -1)
                                 ? m_batResetCtrl.target_soc_permil
                                 : 0;
                m_sohPermilCache[ch] = (m_batResetCtrl.target_soh_permil != -1)
                                 ? m_batResetCtrl.target_soh_permil
                                 : 0;
                if (m_batResetCtrl.target_soc_permil != -1) {
                    pBat->soc = m_socPermilCache[ch];
                }
                if (m_batResetCtrl.target_soh_permil != -1) {
                    pBat->soh = m_sohPermilCache[ch];
                }
                break;

            default:
                resetExecuted = false;
                break;
        }

        // 清空重置请求（避免重复执行）
        m_batResetCtrl.reset_request = false;
        m_batResetCtrl.reset_type = BAT_RESET_NONE;
        m_batResetCtrl.reset_channel = 0;
        m_batResetCtrl.target_soc_permil = 0;
        m_batResetCtrl.target_soh_permil = 0;
        m_lastAhCache[ch] = 0;//清空上一个累计周期的余数
    }

    // 2. 首次同步逻辑（重置后从目标设定值开始）
    if (m_socPermilCache[ch] == 0 && pBat->soc != 0) {
        m_socPermilCache[ch] = (pBat->soc > 10000) ? 10000 : (pBat->soc < 0) ? 0 : static_cast<int16_t>(pBat->soc);
    }

    // 3. 读取原始充放电累计值（0.0001Ah）
    const int32_t current_charge_ah = static_cast<int32_t>(pBat->chargeAh);
    const int32_t current_discharge_ah = static_cast<int32_t>(pBat->dischargeAh);
    const int32_t net_ah_raw = current_charge_ah - current_discharge_ah + m_lastAhCache[ch];

    // 4. 计算SOC增量（0.01%精度，纯整型）
    int16_t delta_soc_permil = 0;
		 const int32_t actual_cap = static_cast<int32_t>(pBat->actualCap);
    if (pBat->actualCap > 0) {
       
        if (actual_cap >= 1) {
            int32_t delta_temp = (net_ah_raw ) / actual_cap;
					  
            delta_soc_permil = static_cast<int16_t>(
                (delta_temp > 10000) ? 10000 : (delta_temp < -10000) ? -10000 : delta_temp
            );
        }
    }

    // 5. 0.01%变化即更新SOC
    if (delta_soc_permil != 0) {
        int32_t soc_temp = static_cast<int32_t>(m_socPermilCache[ch]) + delta_soc_permil;
        m_socPermilCache[ch] = static_cast<int16_t>(
            (soc_temp > 10000) ? 10000 : (soc_temp < 0) ? 0 : soc_temp
        );
				m_lastAhCache[ch] = (net_ah_raw ) % actual_cap; //保留余数，累加到下一周期计算
				
				if(delta_soc_permil > 0){
					pBat->totalChargeAh += pBat->chargeAh;
				}else if(delta_soc_permil < 0){
						pBat->totalDisChargeAh += pBat->dischargeAh;
				}
        pBat->chargeAh = 0;  
        pBat->dischargeAh = 0;
    }

    // 6. 电压修正（仅在浮充+低尾电流条件下，防止充电电压误判真实SOC）
    const uint16_t batVoltage = SafeReadBatVol();
    if (batVoltage <= BAT_48V_DEPLETE_VOL) {
        m_socPermilCache[ch] = 0;
        pBat->soc = 0;
    } else if (batVoltage >= BAT_48V_FULL_VOL
               && m_workStatus == FloatStatus                          // 条件1: 浮充态，电压已稳定在浮充值
               && m_totalChargeCur > 0                                 // 条件2: 确有充电电流（排除静置误判）
               && m_totalChargeCur < (int32_t)(m_totalRatedCap * 1.5f) // 条件3: 尾电流<0.015C，极化效应可忽略
               && m_socPermilCache[ch] < (static_cast<int16_t>(BAT_48V_SOC_CORRECTION_MIN) * 100)) {
        // 目标SOC = 95% + 当前SOC/20（电压表征电池已满时的置信校准）
        int32_t target_soc = (static_cast<int32_t>(BAT_48V_SOC_CORRECTION_MIN) * 100) + (static_cast<int32_t>(m_socPermilCache[ch]) / 20);
        if (target_soc > 10000) target_soc = 10000;

        // 变化率钳位：每次最多修正50（0.50%），防止任何残留异常导致SOC跳变
        int16_t delta = static_cast<int16_t>(target_soc) - m_socPermilCache[ch];
        if (delta > 50) {
            delta = 50;
        } else if (delta < -50) {
            delta = -50;
        }
        m_socPermilCache[ch] += delta;
    }

    // 7. 赋值最终SOC
    pBat->soc = m_socPermilCache[ch];

    // ========== 实际容量老化追踪（满充→低SOC放电容积法）==========
    int16_t curSocPermil = m_socPermilCache[ch];
    uint32_t curDischargeAh = pBat->totalDisChargeAh;

    // A. 满充触发：SOC≥95%时记录放电基准点，开启追踪
    if (curSocPermil >= 9500 && !m_dischargeTracking[ch]) {
        m_dischargeRef[ch] = curDischargeAh;
        m_dischargeRefSoc[ch] = curSocPermil;
        m_dischargeTracking[ch] = true;
    }

    // B. 电压触底：满充→44.5V放电安时法直接反推实际容量（物理电压，无循环依赖）
    if (batVoltage <= BAT_48V_AGING_CALC_VOL && m_dischargeTracking[ch]) {
        uint32_t fullDischargeAh = curDischargeAh - m_dischargeRef[ch];
        if (fullDischargeAh >= 50 && fullDischargeAh <= (uint32_t)pBat->ratedCapFixed) {
            // EMA平滑
            uint32_t newCap = (pBat->actualCap * 9 + fullDischargeAh * 1) / 10;
            if (newCap < 1) newCap = 1;
            pBat->actualCap = (uint16_t)newCap;
            SaveSocSohToBkp(ch);
        }
        m_dischargeTracking[ch] = false;
    }

     // 8. SOH同步更新
		 if (pBat->ratedCapFixed > 0) {
            int32_t soh_temp = (static_cast<int32_t>(pBat->actualCap) * 10000) / pBat->ratedCapFixed;
            m_sohPermilCache[ch] = static_cast<int16_t>(
                (soh_temp > 10000) ? 10000 : (soh_temp < 0) ? 0 : soh_temp
            );
        } else {
            m_sohPermilCache[ch] = 0;
        }
        pBat->soh = m_sohPermilCache[ch];
		

    // 9. 持久化到备份寄存器（BKP不掉电，重置操作同样写入）
    SaveSocSohToBkp(ch);

    // 10. 重置时生成操作日志（记录旧值→新值）
    if (resetExecuted) {
        DateTimeStruct dt = {0};
        uint8_t week = 0, rtc_year = 0;
        rtc_get_time(&dt.hour, &dt.minute, &dt.second, 0);
        rtc_get_date(&rtc_year, &dt.month, &dt.day, &week);
        dt.year = rtc_year + 2000;
        uint32_t ts_sec;
        if (DateTimeToSeconds_2000(&dt, &ts_sec)) {
            uint32_t offset = YearToOffset(G_TS_BASE_YEAR);
            uint32_t ts_min = (ts_sec >= offset) ? (ts_sec - offset) / 60 : 0;
            // SOC记录（事件ID按通道选择, position=0/val_type=2 → 值取bit[31:16]）
            // 说明：SOC/SOH 无实体参数（值存RTC_BKP），且4路各占一个事件ID，故不再借用主参数63号
            if (executedType == BAT_RESET_SOC_ONLY || executedType == BAT_RESET_SOC_SOH) {
                paraOpLog_Write(BatSocResetOpLogId(ch), (uint32_t)(uint16_t)oldSocPermil << 16,
                                (uint32_t)(uint16_t)m_socPermilCache[ch] << 16, ts_min, 0, 2, OPLOG_NS_SYS);
            }
            // SOH记录（事件ID按通道选择, position=1/val_type=2 → 值取bit[15:0]）
            if (executedType == BAT_RESET_SOH_ONLY || executedType == BAT_RESET_SOC_SOH) {
                paraOpLog_Write(BatSohResetOpLogId(ch), (uint32_t)(uint16_t)oldSohPermil,
                                (uint32_t)(uint16_t)m_sohPermilCache[ch], ts_min, 1, 2, OPLOG_NS_SYS);
            }
        }
    }
}







void PbBatteryManager::CurrentFilter(uint8_t ch)
{
    // 滑动滤波实现

        // 新电流入队
        m_currentWindow[ch][m_windowIdx[ch]] = m_batCh[ch].batCurrent;
        m_windowIdx[ch] = (m_windowIdx[ch] + 1) % FILTER_WINDOW_SIZE;

        // 计算滤波后电流
        int64_t sum = 0; // 防止溢出
        for(uint8_t j=0; j<FILTER_WINDOW_SIZE; j++)
        {
            sum += m_currentWindow[ch][j];
        }
        m_batCh[ch].filtered_current = (int32_t)(sum / FILTER_WINDOW_SIZE);

}

void PbBatteryManager::UpdateBatCurrent(uint8_t ch, int32_t cur001A)
{
		// 1. 安全校验：通道越界/类未初始化 直接返回（必须先检查越界再访问数组）
		if(ch >= BATTERY_CHANNEL_MAX || !this->m_isInitOk) return;
	
	  if(m_batCh[ch].chargeChEn == false) return;

		// 2. 电流值安全钳位：防止采集异常导致的超大电流值
	
	  const int32_t divterMaxRange = m_batCh[ch].diverterRange * 100;  
	
		if(cur001A > divterMaxRange) {//正方向超分流器量程
			 m_batCh[ch].batCurrent = divterMaxRange+1;
			return ;//直接返回不更新电量
		}
		else if(cur001A < (divterMaxRange * -1)){//负方向超分流器量程
			m_batCh[ch].batCurrent = (divterMaxRange * -1)-1;
			  return;//直接返回不更新电量
		}
	
	
	  CurrentFilter(ch);

		// 3. 获取FreeRTOS当前Tick + 安全计算真实时间差，完美解决溢出回卷问题
		uint32_t currTickMs = xTaskGetTickCount();
		uint32_t timeDiffMs = SafeGetTickTimeDiffMs(currTickMs, m_batCh[ch].lastTickMs);

		// 4. 双层业务防护：只处理有效时间差，规避任务卡死/溢出导致的错误电量累加
		if((timeDiffMs >= MIN_VALID_TIME_DIFF_MS) && (timeDiffMs <= MAX_VALID_TIME_DIFF_MS))
		{
				// 核心公式：0.0001Ah = (0.0001A × 真实时间差ms) / 36000 物理逻辑绝对正确，无单位错误
				int32_t addAh;
				{
						if(cur001A > 0)
						{
							  addAh = static_cast<int32_t>(cur001A * timeDiffMs) / TIME_CONVERT_CONSTANT;
								m_batCh[ch].chargeAh += addAh;    // 充电：累加充电安时
						}
						else if(cur001A < ENTER_DISCHARGE_THRESHOLD)//少于放电阀值时才统计放电电量
						{
							  //uint32_t curA= abs(cur001A);
							  addAh = static_cast<int32_t>(abs(cur001A) * timeDiffMs) / TIME_CONVERT_CONSTANT;
								m_batCh[ch].dischargeAh +=addAh; // 放电：累加放电安时(取绝对值)
						}
				}
		}

		// 5. 更新实时电流+本次Tick值，供下次计算使用
		m_batCh[ch].batCurrent = cur001A;
		m_batCh[ch].lastTickMs = currTickMs;

		// 6. 立即重新计算SOC/SOH，保证数据实时精准
		this->CalcSocSoh(ch);
}

bool PbBatteryManager::CheckFaultState(void)
{
   // 标记是否有任意通道存在故障
    bool has_fault = false;

    // 故障检查：传感器故障/电压异常
    for(uint8_t i=0; i<BATTERY_CHANNEL_MAX; i++)
    {

          const int32_t divterMaxRange = m_batCh[i].diverterRange * 100;

          
					bool is_sensor_fault = (m_batCh[i].batCurrent >  divterMaxRange || m_batCh[i].batCurrent <  (divterMaxRange * -1));
          
          if(is_sensor_fault){
						    m_batCh[i].fault_flag |= 0x01; // 置位电流超量程
					}else{
						  m_batCh[i].fault_flag &= ~0x01;
					}
					

          bool is_batVolit_fault = (SafeReadBatVol() < SafeReadLowLimitVol() - 100);   
					
            if(is_batVolit_fault){
						    m_batCh[i].fault_flag |= 0x02; // 置位电压异常
					}else{
						  m_batCh[i].fault_flag &= ~0x02;
					}




        // -------------------------- 新增故障状态汇总 --------------------------
        // 只要当前通道有故障，标记整体故障状态
        if (m_batCh[i].fault_flag != 0)
        {
            has_fault = true;
        }
    }

    // 更新整体工作状态
    if (has_fault)
    {
        m_workStatus = FaultStatus;
        return true;
    }
    else
    {
        // 无故障时恢复工作状态（需根据实际业务补充正常状态枚举）
        //m_workStatus = IdleStatus; 
        return false;
    }
}


#ifndef MIN_ADJ_STEP
#define MIN_ADJ_STEP       5U      // 最小调节步长（U表示无符号整数）
#endif

#ifndef MAX_ADJ_STEP
#define MAX_ADJ_STEP       100U     // 最大调节步长（保留50，通过衰减抑制振荡）
#endif

#ifndef BIG_DEVIATION_RATIO
#define BIG_DEVIATION_RATIO  0.15f // 大偏差阈值（15%）
#endif

#ifndef MID_DEVIATION_RATIO
#define MID_DEVIATION_RATIO  0.05f // 中偏差阈值（5%）
#endif

#ifndef STEP_DECAY_FACTOR
#define STEP_DECAY_FACTOR   0.6f   // 步长衰减系数
#endif



// 新增：定义"偏差较小"的阈值（建议用中偏差阈值作为分界）
#ifndef SMALL_DEVIATION_RATIO
#define SMALL_DEVIATION_RATIO 0.05f // 偏差<5%视为"较小"
#endif



#define HYSTERESIS_THRESHOLD      50      // 基础阈值：50（0.5A），0.01A单位
#define MIN_CUR_STABLE_THRESHOLD  0.12f   // 稳定相对阈值：12%（10A→120，0.01A单位）
#define OSCILLATION_LOCK_COUNT    2       // 换向锁死次数
#define OSCILLATION_FILTER_CNT    2       // 连续同方向过滤次数
#define INTEGRAL_LIMIT            40      // 积分限幅：40（0.4A），0.01A单位
#define FAST_ADJ_RATIO            0.15f   // 快速调节阈值：15%


void PbBatteryManager::HandleCCAdjSubState( uint32_t lowLimitVoltage, uint32_t maxLimitVoltage)
{
    // 非铅酸电池不参与PID调压限流
    if (!m_isPbBattery) {
        m_volAdjDir = VolAdjDirIdle;
        return;
    }
    // 边界判断
    if (m_targetLimitCur == 0) {
        m_volAdjDir = VolAdjDirIdle;
        m_prevAdjDir = VolAdjDirIdle;
        m_oscLockCount = 0;
        m_deviationIntegral = 0.0f;
        m_sameDirCount = 0;
        m_prevAdjustExecuted = false;
        return;
    }

    // 1. 计算电流偏差（0.01A单位，数量级匹配）
    int32_t curDeviation = static_cast<int32_t>(m_targetAdjChargeCur) - static_cast<int32_t>(m_targetLimitCur);

    // 2. 状态差异化缩放（浮充/均充）
    float stateScale = 1.0f;
//    if (m_workStatus == FloatStatus) {
//        stateScale = 0.6f; // 浮充降低灵敏度
//    } else if (m_workStatus == EqualStatus) {
//        stateScale = 0.85f; // 均充适度灵敏
//    }
    curDeviation = static_cast<int32_t>(static_cast<float>(curDeviation) * stateScale);

    // 3. 判断电流是否稳定（0.01A单位）
    int32_t stableAbsThreshold = static_cast<int32_t>(m_targetLimitCur * MIN_CUR_STABLE_THRESHOLD);
    m_isCurStable = (abs(curDeviation) < stableAbsThreshold);

    // 4. 计算动态滞后阈值（0.01A单位，四舍五入避免截断）
    float dynamicHysteresisFloat = 0.0f;
    if (m_isCurStable) {
        dynamicHysteresisFloat = static_cast<float>(HYSTERESIS_THRESHOLD) * 0.5f;//1.3f; // 65（0.65A）
    } else {
        dynamicHysteresisFloat = static_cast<float>(HYSTERESIS_THRESHOLD) * 0.5f; // 25（0.25A）
    }
    int32_t dynamicHysteresis = static_cast<int32_t>(dynamicHysteresisFloat + 0.5f);

    // 5. 滞后处理（过滤小偏差，抗振荡）
    if (abs(curDeviation) < dynamicHysteresis) {
        curDeviation = 0;
        m_deviationIntegral = 0.0f;
        m_sameDirCount = 0;
    } else {
        // 积分阻尼（抵消惯性超调）
        m_deviationIntegral += static_cast<float>(curDeviation) * 0.08f;
        if (fabs(m_deviationIntegral) > INTEGRAL_LIMIT) {
            m_deviationIntegral = INTEGRAL_LIMIT * (m_deviationIntegral > 0 ? 1 : -1);
        }
        curDeviation -= static_cast<int32_t>(m_deviationIntegral);
    }

    // 6. 偏差比例计算（用于后续步长/过滤判断）
    float deviationRatio = 0.0f;
    if (m_targetLimitCur > 0) {
        deviationRatio = static_cast<float>(abs(curDeviation)) / static_cast<float>(m_targetLimitCur);
    }

    // 7. 动态步长计算
    uint32_t dynamicAdjStep = MIN_ADJ_STEP; // MIN_ADJ_STEP需适配0.01A单位（比如设为5，代表0.05A）
    if (deviationRatio >= FAST_ADJ_RATIO) {
        dynamicAdjStep = static_cast<uint32_t>(MAX_ADJ_STEP * STEP_DECAY_FACTOR * 0.7f);
    } else if (deviationRatio >= MID_DEVIATION_RATIO) {
        dynamicAdjStep = MIN_ADJ_STEP + static_cast<uint32_t>(
            (MAX_ADJ_STEP * STEP_DECAY_FACTOR * 0.8f - MIN_ADJ_STEP) *
            (deviationRatio - MID_DEVIATION_RATIO) /
            (BIG_DEVIATION_RATIO - MID_DEVIATION_RATIO)
        );
    }

    // 8. 提前定义调节方向
    VolAdjState_E curAdjDir = VolAdjDirIdle;

    // 9. 方向一致性校验
    if (curDeviation > 0) {
        curAdjDir = VolAdjStateDown; // 实际电流>目标，降压
    } else if (curDeviation < 0) {
        // 升压条件（适度放宽）
        bool canBoost = ((m_workStatus == FloatStatus) || (m_workStatus == EqualStatus)) && 
                        (m_targetAdjChargeCur < (m_targetLimitCur * 0.98f));
        if (canBoost) {
            curAdjDir = VolAdjStateUp; // 实际电流<目标，升压
        }
    }

    // 10. 连续同方向过滤+换向锁死（核心抗振荡）
    // 10.1 连续同方向计数
    if (curAdjDir == m_prevAdjDir && curAdjDir != VolAdjDirIdle) {
        m_sameDirCount++;
    } else if (curAdjDir != VolAdjDirIdle) {
        m_sameDirCount = 1; // 首次非Idle方向，计数初始化为1
    } else {
        m_sameDirCount = 0;
    }

    // 10.2 换向锁死判断
    bool isDirectionChange = (curAdjDir != m_prevAdjDir) && (curAdjDir != VolAdjDirIdle) && (m_prevAdjDir != VolAdjDirIdle);
    bool isSmallDeviation = (deviationRatio < SMALL_DEVIATION_RATIO);
    if (isDirectionChange && isSmallDeviation) {
        dynamicAdjStep = MIN_ADJ_STEP;
        m_oscLockCount++;
        if (m_oscLockCount <= OSCILLATION_LOCK_COUNT) {
            curAdjDir = m_prevAdjDir; // 锁死方向
            m_sameDirCount = 0;
        } else {
            m_oscLockCount = 0;
        }
    } else {
        if (m_oscLockCount > 0) m_oscLockCount--;
    }

    // 10.3 调节允许判断（兼顾回调与抗振荡）
    bool isFirstAdjust = (m_sameDirCount == 1) && !m_prevAdjustExecuted;
    bool isBigDeviation = (deviationRatio >= FAST_ADJ_RATIO);
    bool isContinuousAdjust = (m_sameDirCount >= OSCILLATION_FILTER_CNT);
    bool canAdjust = isFirstAdjust || isContinuousAdjust || isBigDeviation;
    if (!canAdjust && curAdjDir != VolAdjDirIdle) {
        curAdjDir = VolAdjDirIdle;
    }

    // 11. 实际步长计算（差异化平滑）
    if (deviationRatio >= FAST_ADJ_RATIO) {
        m_actualStep = dynamicAdjStep / 2; // 大偏差减半，抗超调
    } else {
        m_actualStep = MIN_ADJ_STEP; // 小偏差最小步长，平滑
    }

    // 12. 最终调压执行
    m_prevAdjustExecuted = false;
    if (curAdjDir == VolAdjStateDown) {
        m_volAdjDir = VolAdjStateDown;
        m_adjTargetVol -= m_actualStep;
        if (m_adjTargetVol < lowLimitVoltage) m_adjTargetVol = lowLimitVoltage;
        m_prevAdjustExecuted = true;
    } else if (curAdjDir == VolAdjStateUp) {
        m_volAdjDir = VolAdjStateUp;
        m_adjTargetVol += m_actualStep;
        if (m_adjTargetVol > maxLimitVoltage) m_adjTargetVol = maxLimitVoltage;
        m_prevAdjustExecuted = true;
    } else {
        m_volAdjDir = VolAdjDirIdle;
        m_deviationIntegral = 0.0f;
        m_sameDirCount = 0;
    }

    // 更新上次调节方向
    m_prevAdjDir = curAdjDir;
}
void PbBatteryManager::HandleEqualSubState(uint32_t equalVol)
{
    // 均充最大时长计时：进入均充态即开始累加，不依赖 m_adjTargetVol 是否到顶。
    // 目的：作为电流检测失效时的最后兜底，必须独立于电压/电流检测，避免
    // 因 m_adjTargetVol 到不了 equalVol 而失去兜底意义。
    if (m_equalExitMaxTimer < UINT32_MAX - m_timeDiffMs)
    {
        m_equalExitMaxTimer += m_timeDiffMs;
    }
    else
    {
        m_equalExitMaxTimer = UINT32_MAX;
    }

    // 均充退出计时（仅电流低于阈值时，仍保留对电流的依赖）
    if (m_totalChargeCur < EqCurAbs(m_equalExitCoef, GetTotalRatedCap()) && m_equalExitTimer < UINT32_MAX - m_timeDiffMs)
    {
        m_equalExitTimer += m_timeDiffMs;
    }
    else if (m_totalChargeCur >= EqCurAbs(m_equalExitCoef, GetTotalRatedCap()))
    {
        m_equalExitTimer = 0; // 电流回升，清零计时
    }

    // 均充超时判断
    if (m_equalExitMaxTimer >= m_equalExitMaxDurationSet || m_equalExitTimer >= m_equalExitDurationSet)
    {
        EqualTimerTimeoutHandler();
    }
		
		if(m_exitEqualCtr)//手动专浮充
				{
					 m_exitEqualCtr = false; 
					 EqualTimerTimeoutHandler(false);
				}
}

void PbBatteryManager::HandleFloatSubState( uint32_t floatVol)
{
	
    // 铅酸：仅裁剪上限；锂电：直接等于浮充电压（无PID调节）
    if (m_isPbBattery)
        m_adjTargetVol = (m_adjTargetVol > floatVol) ? floatVol : m_adjTargetVol;
    else
        m_adjTargetVol = floatVol;
    m_equalExitTimer = 0;
    m_equalExitMaxTimer = 0;
	
	
	
	  if( m_enterTestCtr ){ //是否进入测试模式
			  m_workStatus = TestStatus;
        m_preTestChargeMode = m_chargeMode; // 保存测试前模式
        m_chargeMode = ChargeModeTest;
        m_testTimer = 0;
        m_batTestResult.dischargeCap = 0;
			  m_chargeStateDebounceCnt = 0;
		}
		
		if(m_enterEqualCtr){
			   m_enterEqualCtr = false;
			   m_workStatus = EqualStatus; 
				 m_chargeMode = ChargeModeEqual;
         m_floatToEqualDebounceCnt = 0; // 重置防抖计数
		}
	
  // ========== 浮充→均充触发逻辑（核心：区分mode和status） ==========
    // 非铅酸电池（锂电等）不转均充
    if (m_isPbBattery)
    {
    // 前置条件拆解：
   
    // 1. 系统当前状态是浮充（能进入此函数，必然满足m_workStatus=FloatStatus）
    // 2. 未锁定（防止反复切换）
    // 3. 使能自动均充（功能开关）
    // 4. 充电电流>0（排除放电/空闲）
    if (
           !m_floatLockFlag  
        && m_setAutoEqualEn   
//        && m_totalChargeCur > 0
		   )
			{
					// 仅判断电流条件：实际充电电流 ≥ 触发阈值
					bool isCurrentTrigger = (m_totalChargeCur >= EqCurAbs(m_equalStartCoef, GetTotalRatedCap()));
					if (isCurrentTrigger)
					{
							// 防抖计数累加（防止电流抖动误触发）
							m_floatToEqualDebounceCnt++;
							if (m_floatToEqualDebounceCnt >= FLOAT_TO_EQUAL_DEBOUNCE_CNT)
							{
									// 状态对齐：系统实际状态切换为均充（向外部目标模式对齐）
									m_workStatus = EqualStatus; 
									m_chargeMode = ChargeModeEqual;
									m_floatToEqualDebounceCnt = 0; // 重置防抖计数
									printf("Float->Equal triggered! TargetMode=Equal, Cur: %d\r\n", m_totalChargeCur);
							}
					}
					else
					{
							// 电流不满足，重置防抖计数
							m_floatToEqualDebounceCnt = 0;
					}
			}
			else
			{
					// 任意前置条件不满足，强制重置防抖计数（避免残留）
					m_floatToEqualDebounceCnt = 0;
			}
    }

    // ========== 周期均充触发(与电流触发并列,仅浮充状态) ==========
    if (m_isPbBattery
        && m_workStatus == FloatStatus
        && !m_floatLockFlag
        && m_setAutoEqualPeriodEn
        && m_autoEqualCycleTimer >= (uint64_t)m_autoEqualPeriodDaysX10 * 8640000ULL)
    {
        m_workStatus = EqualStatus;
        m_chargeMode = ChargeModeEqual;
        m_floatToEqualDebounceCnt = 0;
        m_autoEqualCycleTimer = 0;   // 触发即重置(与均充结束重置双保险)
        SaveEqPeriodCntToBkp();
        printf("Float->Equal by period! period=%d days\r\n", m_autoEqualPeriodDaysX10/10);
    }
}

void PbBatteryManager::HandleFloatLockSubState( uint32_t lowLimitVoltage)
{
    // 浮充锁定：仅低压保护
    if (m_adjTargetVol < lowLimitVoltage)
    {
        m_adjTargetVol = lowLimitVoltage;
    }

    m_volAdjDir = VolAdjDirIdle;

}

// ========== 辅助函数实现 ==========
// ==========均充退出处理函数========
//islock true:设置退出后锁定浮充(默认) false:不锁定浮充
void PbBatteryManager::EqualTimerTimeoutHandler(bool islock)
{
    // 改为成员函数，修复this指针问题
    const uint32_t floatVol = (uint32_t)SafeReadFloatVol() * VOL_MULTIPLE;
    m_lockState = VolLockStateLock;
	 if(islock){
      m_floatLockTimer = m_floatLockDurationSet;
      m_floatLockFlag = true;
	 }
	 else
	 {
		   m_floatLockTimer = 0;
       m_floatLockFlag = false;
	 }
    m_workStatus = FloatStatus;
	  m_chargeMode = ChargeModeFloat;
    m_equalExitTimer = 0;
    m_equalExitMaxTimer = 0;
    m_adjTargetVol = floatVol;
    // 均充结束:重置周期均充计数(使能关闭时亦清零,下次使能重新计)
    m_autoEqualCycleTimer = 0;
    SaveEqPeriodCntToBkp();
}




// 单节电池初始化（SOC=100%、SOH=100%、容量500AH）
void PbBatteryManager::InitSingleBatteryChannel(uint8_t chIdx) {
    if (chIdx >= BATTERY_CHANNEL_MAX) {
        return;  // 防止通道越界
    }

    BatChannelInfo& batCh = m_batCh[chIdx];  // 引用简化代码

    // ========== 核心：容量初始化（500AH） ==========
    batCh.ratedCapFixed = 500;  // 额定容量500AH
    batCh.actualCap =500;      // 实际容量初始=额定容量
    //batCh.initCap = 500;        // 初始容量备份

    // ========== 核心：SOC、SOH初始化100% ==========
    batCh.soc = 10000;   // 剩余容量百分比100.00%
    batCh.soh = 10000;   // 健康度百分比100.00%（实际容量/额定容量=1）

    // ========== 电流/安时相关初始化 ==========
    batCh.batCurrent = 0;                // 初始电流0A
    batCh.filtered_current = 0;          // 滤波后电流0A
    batCh.current_limit = m_targetLimitCur; // 单路限流值=全局限流值（50A）
    batCh.chargeAh = 0;                  // 累计充电安时0
    batCh.dischargeAh = 0;               // 累计放电安时0
    batCh.totalChargeAh = 0;             // 总充电安时0
    batCh.totalDisChargeAh = 0;          // 总放电安时0

    // ========== 其他参数初始化 ==========
    batCh.lastTickMs = 0;    // 计时初始化为0
    batCh.temp = 2500;       // 初始温度25℃（0.01℃单位）
    batCh.fault_flag = 0;    // 无故障
    batCh.L = 0.0f;          // 电流比例系数初始0
}


void PbBatteryManager::InitBatteryManager( uint16_t* pBatVoltage)
 {
    // ========== 第一步：初始化指针变量（解决NULL问题） ==========
	  m_pBatVolSet = pBatVoltage;

    // ========== 第二步：初始化每节电池参数（核心需求） ==========
    for (uint8_t i = 0; i < BATTERY_CHANNEL_MAX; i++) {
        InitSingleBatteryChannel(i);
    }

    // ========== 第三步：初始化限流参数（0.1C） ==========
    // 0.1C限流计算：500AH * 0.1 = 50A → 转换为0.01A单位（50*100=5000）
    // m_targetLimitCur = 500 *10; //500Ah (500) * 0.1C(10) = 5000 (50.00A)
    //  m_curLimitCoeff = 10;  // 10表示系数0.1（与0.1C匹配）

    // ========== 第四步：初始化其他核心参数 ==========


    m_isInitOk = true;             // 初始化完成，放行核心逻辑
    m_isPbBattery = true;          // 默认铅酸电池，保持向后兼容
		m_prevAcStop = AC_ON;   // 初始假设市电正常
    if (m_isPbBattery)
        m_adjTargetVol = 4900 * VOL_MULTIPLE;  // 铅酸：从49V开始爬升（mV）
    else
        m_adjTargetVol = (uint32_t)SafeReadFloatVol() * VOL_MULTIPLE;  // 锂电：直接用浮充电压
    // ========== 第五步：初始化状态机/计时器 ==========
    m_workStatus = IdleStatus;
    m_chargeMode = ChargeModeFloat;
    m_lockState = VolLockStateIdle;
    m_floatLockFlag = false;
;
    m_equalExitTimer = 0;
    m_equalExitMaxTimer = 0;
    m_floatLockTimer = 0;
    m_testTimer = 0;
		
		m_equalStartCoef = PB_EQUAL_START_COEF_DEFAULT; // 0.05C 启动系数
//    m_equalEnterVolThd = (uint32_t)(SafeReadEqualVol() * 0.9f); // 均充电压的90%
		

    // ========== 第六步：初始化滤波/故障相关参数 ==========
   // memset(m_deviateCnt, 0, sizeof(m_deviateCnt));
    memset(m_currentWindow, 0, sizeof(m_currentWindow));
    memset(m_windowIdx, 0, sizeof(m_windowIdx));
    for (uint8_t i = 0; i < BATTERY_CHANNEL_MAX; i++) {
        m_batCh[i].fault_flag = 0;
			  m_batCh[i].diverterRange = 100 ;//
			  m_batCh[i].chargeChEn = false;
        //m_batCh[i].deviate_cnt = 0;
    }
    
    memset(m_socPermilCache, 0, sizeof(m_socPermilCache));
    memset(m_sohPermilCache, 0, sizeof(m_sohPermilCache));
    memset(m_lastAhCache, 0, sizeof(m_lastAhCache));
    memset(m_preTestDischargeAh, 0, sizeof(m_preTestDischargeAh));
    memset(m_dischargeRef, 0, sizeof(m_dischargeRef));
    memset(m_dischargeRefSoc, 0, sizeof(m_dischargeRefSoc));
    memset(m_dischargeTracking, 0, sizeof(m_dischargeTracking));
		
		LoadBattPara();//加载存存参数
		
		
}



// ========== 占位函数（需根据硬件实现） ==========



uint16_t PbBatteryManager::GetBatSoc(uint8_t ch)
{
		if(ch >= BATTERY_CHANNEL_MAX || !this->m_isInitOk) return 0;
		return m_batCh[ch].soc;
}

uint16_t PbBatteryManager::GetBatSoh(uint8_t ch)
{
		if(ch >= BATTERY_CHANNEL_MAX || !this->m_isInitOk) return 0;
		return m_batCh[ch].soh;
}





int32_t PbBatteryManager::GetBatCurrent(uint8_t ch)
{
		if(ch >= BATTERY_CHANNEL_MAX || !this->m_isInitOk) return 0;
		return m_batCh[ch].batCurrent;
}








void PbBatteryManager::LoadBattPara(void)
{
	
		 
		m_totalRatedCap = 0;
	 
		for(uint8_t i = 0; i < BATTERY_CHANNEL_MAX; i++)
		{

		    m_batCh[i].soc = 10000;
				m_batCh[i].soh = 10000;

			uint16_t tmp_soc, tmp_actCap ;
			if(ReadSocSohFromBkp(i,tmp_soc, tmp_actCap)){
				m_batCh[i].soc = tmp_soc;
				m_batCh[i].actualCap = tmp_actCap;
				// 从actualCap推导SOH
				if (m_batCh[i].ratedCapFixed > 0) {
					m_batCh[i].soh = (int32_t)m_batCh[i].actualCap * 10000 / m_batCh[i].ratedCapFixed;
				}
			}

		
		}

		
   if(parafat.getPara(PB_FLOAT_EQUAL, &PbFloatEqual)  == GET_PARA_OK){
		 
		 
		     m_FloatVolt = (PbFloatEqual&0xFFFF0000)>>16;
			
			   m_EqualVolt = (PbFloatEqual&0x0000FFFF);
		 
	 }
		
		
		   if(parafat.getPara(PB_TEST_LOW, &PbTestLow)  == GET_PARA_OK){
		 
		 
		     m_TestVolt = (PbTestLow&0xFFFF0000)>>16;
			
			   m_LowLimitVolt = (PbTestLow&0x0000FFFF);
		 
	 }
		
		
		
		

   if(parafat.getPara(PB_CUR_EN, &PbSetCurEn)  == GET_PARA_OK){
		 
		  uint8_t tmpData = static_cast<uint8_t>((PbSetCurEn&0xFF000000)>>24);
		   m_batCh[0].chargeChEn = (tmpData == 1);
		   
		    tmpData = static_cast<uint8_t>((PbSetCurEn&0x00FF0000)>>16);
		    m_batCh[1].chargeChEn = (tmpData == 1);
		 
		    tmpData = static_cast<uint8_t>((PbSetCurEn&0x0000FF00)>>8);
		    m_batCh[2].chargeChEn = (tmpData == 1);
		 
		    tmpData = static_cast<uint8_t>(PbSetCurEn&0x000000FF);
		    m_batCh[3].chargeChEn = (tmpData == 1);
		 
		 
	 }

      if(parafat.getPara(PB_CUR_RANGE, &PbSetCurRange)  == GET_PARA_OK){
				
			  m_batCh[0].diverterRange = ((PbSetCurRange&0xFF000000)>>24) * RANGE_SCALE;	
        m_batCh[1].diverterRange = ((PbSetCurRange&0x00FF0000)>>16) * RANGE_SCALE;  	
        m_batCh[2].diverterRange = ((PbSetCurRange&0x0000FF00)>>8) * RANGE_SCALE;
        m_batCh[3].diverterRange = (PbSetCurRange&0x000000FF) * RANGE_SCALE;	
			}



		if(parafat.getPara(PB_RATE_CAP, &PbSetRateCap)  == GET_PARA_OK){ //加载电池额定容量
			  

   		
			  m_batCh[0].ratedCapFixed = ((PbSetRateCap&0xFF000000)>>24) * CAP_SCALE;	
        m_batCh[1].ratedCapFixed = ((PbSetRateCap&0x00FF0000)>>16) * CAP_SCALE;  	
        m_batCh[2].ratedCapFixed = ((PbSetRateCap&0x0000FF00)>>8) * CAP_SCALE;
         m_batCh[3].ratedCapFixed = (PbSetRateCap&0x000000FF) * CAP_SCALE;		

         m_batCh[0].actualCap =  m_batCh[0].ratedCapFixed ;
         m_batCh[1].actualCap =  m_batCh[1].ratedCapFixed ;
			   m_batCh[2].actualCap =  m_batCh[2].ratedCapFixed ;
			   m_batCh[3].actualCap =  m_batCh[3].ratedCapFixed ;
		}
		
		
		
		
		
		if(parafat.getPara(PB_EN_PARA, &PbEnPara)  == GET_PARA_OK){
			 
			  	m_limitTrackingMod = (TrackingMode)((PbEnPara&0xFF000000)>>24);
				m_curLimitCoeff = (PbEnPara&0x00FF0000)>>16;
				m_setAutoEqualEn =(static_cast<uint8_t>(PbEnPara & 0x000000FF) == 1);
				m_isPbBattery = (static_cast<uint8_t>((PbEnPara&0x0000FF00)>>8) == 1); // bit8-15: 电池类型(1=铅酸)
		}
		// 周期均充使能独立参数(不再占用PB_EN_PARA bit8-15, 避免与电池类型冲突)
		uint32_t autoEqualPeriodEn = 0;
		if(parafat.getPara(PB_SET_AUTO_EQUAL_EN, &autoEqualPeriodEn) == GET_PARA_OK){
			m_setAutoEqualPeriodEn = (static_cast<uint8_t>(autoEqualPeriodEn & 0xFF) == 1);
		}

		// 周期均充周期值(0.1天精度,范围5~3650即0.5~365天,默认/越界=1800)
		{
			uint32_t periodRaw = 1800;
			if(parafat.getPara(PB_SET_EQUAL_PERIOD, &periodRaw) == GET_PARA_OK){
				// periodRaw 保持默认
			}
			if(periodRaw < 5 || periodRaw > 3650) periodRaw = 1800;
			m_autoEqualPeriodDaysX10 = periodRaw;
		}

		// 周期均充计数从BKP恢复(使能打开且校验通过才续计,否则从0)
		m_autoEqualCycleTimer = 0;
		if(m_setAutoEqualPeriodEn){
			if(!ReadEqPeriodCntFromBkp()){
				m_autoEqualCycleTimer = 0; // 校验失败从0计数
			}
		}
		
		
		if(parafat.getPara(PB_SET_THD, &PbSetThd)== GET_PARA_OK){
			// Byte3=均充启动系数, Byte2=均充退出系数（0.01C 单字节），越界直接钳制为默认
			uint8_t coefEn = (uint8_t)((PbSetThd >> 24) & 0xFF);
			uint8_t coefEx = (uint8_t)((PbSetThd >> 16) & 0xFF);

			if (coefEn < PB_EQUAL_COEF_MIN || coefEn > PB_EQUAL_COEF_MAX) coefEn = PB_EQUAL_START_COEF_DEFAULT;
			if (coefEx < PB_EQUAL_COEF_MIN || coefEx > PB_EQUAL_COEF_MAX) coefEx = PB_EQUAL_EXIT_COEF_DEFAULT;

			m_equalStartCoef = coefEn;
			m_equalExitCoef  = coefEx;

			// 钳制结果与寄存器不一致时静默回写（只规范化高16位，低16位不关心）
			uint32_t fixed = ((uint32_t)coefEn << 24) | ((uint32_t)coefEx << 16);
			if ((PbSetThd & 0xFFFF0000UL) != fixed) {
				parafat.setOpLogEnabled(false);
				parafat.setPara(PB_SET_THD, fixed);
				parafat.setOpLogEnabled(true);
			}
		}	
		
		
		
		if(parafat.getPara(PB_SET_DELAY, &PbSetDelay)== GET_PARA_OK){
			
			
			   m_equalExitDurationSet = ((PbSetDelay&0xFF000000)>>24) * DELAY_SCALE;//单位取0.1小时 转算成毫秒
			   m_equalExitMaxDurationSet =((PbSetDelay&0x00FF0000)>>16) * DELAY_SCALE;//单位取0.1小时 转算成毫秒
			   m_floatLockDurationSet = ((PbSetDelay&0x0000FF00)>>8) * DELAY_SCALE;//单位取0.1小时 转算成毫秒
			   m_testDurationSet =(PbSetDelay&0x000000FF) * DELAY_SCALE;//单位取0.1小时 转算成毫秒
		}
		
				

}






uint32_t PbBatteryManager::GetTimeDiffMs(void)
{
    static uint32_t lastTickMs = 0U;
    uint32_t currTickMs = xTaskGetTickCount();
    uint32_t timeDiffMs = SafeGetTickTimeDiffMs(currTickMs, lastTickMs);
    lastTickMs = currTickMs;
    return timeDiffMs;
}

void PbBatteryManager::CalculateTotalChargePara(void)
{
    // 需实现：计算总充电电流（累加所有通道滤波后电流）
    int32_t total = 0;
	  uint16_t totalRatedCap = 0;
	
    for(uint8_t i=0; i<BATTERY_CHANNEL_MAX; i++)
    {    
			  
         if( m_batCh[i].chargeChEn){
					 total += m_batCh[i].filtered_current;
			     totalRatedCap += m_batCh[i].actualCap;
					 
					 
					  m_batCh[i].current_limit = m_curLimitCoeff * m_batCh[i].actualCap;
					 
				 }
			   
			
			
    }
		
		m_totalChargeCur = total; //计算总电流
		m_totalRatedCap = totalRatedCap;//计算总容量
		m_targetLimitCur = m_curLimitCoeff * m_totalRatedCap ; //计算总限流
		
		m_targetAdjChargeCur = m_totalChargeCur;
		
		if(m_limitTrackingMod == SingleTracking){ //单路追踪模式
			uint32_t maxdiff = 0;
			uint8_t maxindex=0xff;
			
			  for(uint8_t i=0; i<BATTERY_CHANNEL_MAX; i++){
           
			        if( m_batCh[i].chargeChEn){
								int32_t  diffs =  abs( m_batCh[i].filtered_current - m_batCh[i].current_limit);
								
							     if(diffs>maxdiff){
										    maxdiff = diffs;
										    maxindex = i;
										  
									 }										 
	
							} 
				 }
			   
				if((maxindex != 0xFF) && (maxindex < BATTERY_CHANNEL_MAX)){
				    m_targetAdjChargeCur = m_batCh[maxindex].filtered_current;
				    m_targetLimitCur = m_batCh[maxindex].current_limit;
				}
			
			
    }
			 
			
			
			
		
		
		
		
		

}





uint16_t PbBatteryManager::SafeReadLowLimitVol(void)
{
    // 需实现：安全读取低压保护值（0.01V）
    return m_LowLimitVolt;
}

uint16_t PbBatteryManager::SafeReadFloatVol(void)
{
    // 需实现：安全读取浮充电压（0.01V）
    return m_FloatVolt;
}

uint16_t PbBatteryManager::SafeReadEqualVol(void)
{
    // 需实现：安全读取均充电压（0.01V）
    return m_EqualVolt;
}

uint16_t PbBatteryManager::SafeReadBatVol(void)
{
    // 需实现：安全读取电池电压（0.01V）
    return *m_pBatVolSet;
}

uint16_t PbBatteryManager::SafeReadTestVol(void)
{
    // 需实现：安全读取测试电压（0.01V）
    return m_TestVolt;
}


void PbBatteryManager::ChangeWorkMode(ChangeMode changemode)
{
  
	
	      switch(changemode){
					case EnterToEqual: //浮转均
						if (!m_isPbBattery) break; // 非铅酸电池不转均充
						if(m_workStatus == FloatStatus){
							m_enterEqualCtr = 0;
						  m_enterEqualCtr = 1;
						}
						break;
					case ExitFromEqual: //均转浮
						if(m_workStatus == EqualStatus){
							  m_exitEqualCtr = 0;
								m_exitEqualCtr = 1;
						}
						break;
					case EnterToTest: //浮转测
						if(m_workStatus == FloatStatus){
							   m_enterTestCtr = 0;
							   m_enterTestCtr = 1;
						}
						break;
					case ExitFromTest: //测转浮
						if(m_workStatus == TestStatus){
							   m_exitTestCtr = 0;
							   m_exitTestCtr = 1;
						}
						break;
					default:
						break;
					
				};
	
	
}


void PbBatteryManager::SetPbBatteryManagerPara(SetParaId paraid, void *pPara)
{
    if (pPara == NULL) return;

    switch (paraid)
    {
        //--------PB_EN_PARA (21) 4×uint8------
        case SetTrackMode:
        {
            TrackingMode inputMode = *(TrackingMode *)pPara;
            if (inputMode != GlobalTracking && inputMode != SingleTracking)
            {
                m_limitTrackingMod = GlobalTracking;
                break;
            }
            m_limitTrackingMod = inputMode;
            parafat.setPara(PB_EN_PARA, (uint8_t)m_limitTrackingMod, 0, 1);
            break;
        }
        case SetCurLimitCoeff:
        {
            uint8_t curLimitCoeff = *(uint8_t *)pPara;
            if (curLimitCoeff <= 100) {
                m_curLimitCoeff = curLimitCoeff;
                parafat.setPara(PB_EN_PARA, m_curLimitCoeff, 1, 1);
            }
            break;
        }
        case SetIsPbBattery:
        {
            uint8_t val = *(uint8_t *)pPara;
            m_isPbBattery = (val == 1);
            parafat.setPara(PB_EN_PARA, val, 2, 1);
            break;
        }
        case SetAutoEqualEn:
        {
            uint8_t raw = *(uint8_t *)pPara;
            m_setAutoEqualEn = (raw == 1);
            parafat.setPara(PB_EN_PARA, raw, 3, 1);
            break;
        }
        case SetAutoEqualPeriodEn:
        {
            uint8_t raw = *(uint8_t *)pPara;
            m_setAutoEqualPeriodEn = (raw == 1);
            parafat.setPara(PB_SET_AUTO_EQUAL_EN, (uint32_t)raw, 0, 4); // 周期均充使能独立参数(ParaFat仅支持4字节, type=4整字), 不再占用PB_EN_PARA bit8-15
            // 设置使能时重置周期计数(使能打开则从0重新计)
            m_autoEqualCycleTimer = 0;
            m_autoEqualBkpWriteTimer = 0;
            SaveEqPeriodCntToBkp();
            break;
        }
        case SetAutoEqualPeriod:
        {
            uint32_t val = *(uint16_t *)pPara; // 菜单经 PbEqualParaMap(DATA_U16)仅写入2字节
            if(val < 5 || val > 3650) val = 1800; // 0.5~365天(0.1天精度),越界取默认180天
            m_autoEqualPeriodDaysX10 = val;
            parafat.setPara(PB_SET_EQUAL_PERIOD, val, 0, 4);
            // 设置周期时重置计数,避免改周期后立即误触发
            m_autoEqualCycleTimer = 0;
            m_autoEqualBkpWriteTimer = 0;
            SaveEqPeriodCntToBkp();
            break;
        }

        // ──── PB_SET_THD (22)：Byte3=启动系数, Byte2=退出系数 (0.01C, 单字节) ────
        case SetEqualStartCoef:
        {
            uint8_t coef = *(uint8_t *)pPara;   // 菜单输入即 0.01C 系数
            if (coef < PB_EQUAL_COEF_MIN || coef > PB_EQUAL_COEF_MAX) coef = PB_EQUAL_START_COEF_DEFAULT;
            m_equalStartCoef = coef;
            parafat.setPara(PB_SET_THD, coef, 0, 1);   // Byte3
            break;
        }

        case SetEqualExitCoef:
        {
            uint8_t coef = *(uint8_t *)pPara;
            if (coef < PB_EQUAL_COEF_MIN || coef > PB_EQUAL_COEF_MAX) coef = PB_EQUAL_EXIT_COEF_DEFAULT;
            m_equalExitCoef = coef;
            parafat.setPara(PB_SET_THD, coef, 1, 1);   // Byte2
            break;
        }

        // ──── PB_SET_DELAY (23) 4×uint8 ────
        case SetEqualExitDuration:
        {
            uint8_t tmp = *(uint8_t *)pPara;
            m_equalExitDurationSet = (uint32_t)tmp * DELAY_SCALE;
            parafat.setPara(PB_SET_DELAY, tmp, 0, 1);
            break;
        }
        case SetEqualExitMaxDuration:
        {
            uint8_t tmp = *(uint8_t *)pPara;
            // 最小保留1小时(单位0.1h)：防止设为0导致进入均充即立即退出(兜底失效)
            if (tmp < 10) tmp = 10;
            m_equalExitMaxDurationSet = (uint32_t)tmp * DELAY_SCALE;
            parafat.setPara(PB_SET_DELAY, tmp, 1, 1);
            break;
        }
        case SetFloatLockDuration:
        {
            uint8_t tmp = *(uint8_t *)pPara;
            m_floatLockDurationSet = (uint32_t)tmp * DELAY_SCALE;
            parafat.setPara(PB_SET_DELAY, tmp, 2, 1);
            break;
        }
        case SetBattTestDuration:
        {
            uint8_t tmp = *(uint8_t *)pPara;
            m_testDurationSet = (uint32_t)tmp * DELAY_SCALE;
            parafat.setPara(PB_SET_DELAY, tmp, 3, 1);
            break;
        }

        // ──── PB_RATE_CAP (24) 4×uint8（存时缩放 CAP_SCALE） ────
        case SetBattRateCap1:
        {
            uint16_t tmp = *(uint16_t *)pPara;
            m_batCh[0].ratedCapFixed = tmp;
            m_batCh[0].actualCap     = tmp;
            m_batCh[0].soc           = 10000;  // 重置SOC为100%
            m_batCh[0].soh           = 10000;  // 重置SOH为100%
            m_socPermilCache[0]      = 10000;
            m_sohPermilCache[0]      = 10000;
            m_lastAhCache[0]         = 0;
            m_dischargeTracking[0]  = false;  // 重置老化追踪窗口
            parafat.setPara(PB_RATE_CAP, tmp / CAP_SCALE, 0, 1);
            break;
        }
        case SetBattRateCap2:
        {
            uint16_t tmp = *(uint16_t *)pPara;
            m_batCh[1].ratedCapFixed = tmp;
            m_batCh[1].actualCap     = tmp;
            m_batCh[1].soc           = 10000;
            m_batCh[1].soh           = 10000;
            m_socPermilCache[1]      = 10000;
            m_sohPermilCache[1]      = 10000;
            m_lastAhCache[1]         = 0;
            m_dischargeTracking[1]  = false;  // 重置老化追踪窗口
            parafat.setPara(PB_RATE_CAP, tmp / CAP_SCALE, 1, 1);
            break;
        }
        case SetBattRateCap3:
        {
            uint16_t tmp = *(uint16_t *)pPara;
            m_batCh[2].ratedCapFixed = tmp;
            m_batCh[2].actualCap     = tmp;
            m_batCh[2].soc           = 10000;
            m_batCh[2].soh           = 10000;
            m_socPermilCache[2]      = 10000;
            m_sohPermilCache[2]      = 10000;
            m_lastAhCache[2]         = 0;
            m_dischargeTracking[2]  = false;  // 重置老化追踪窗口
            parafat.setPara(PB_RATE_CAP, tmp / CAP_SCALE, 2, 1);
            break;
        }
        case SetBattRateCap4:
        {
            uint16_t tmp = *(uint16_t *)pPara;
            m_batCh[3].ratedCapFixed = tmp;
            m_batCh[3].actualCap     = tmp;
            m_batCh[3].soc           = 10000;
            m_batCh[3].soh           = 10000;
            m_socPermilCache[3]      = 10000;
            m_sohPermilCache[3]      = 10000;
            m_lastAhCache[3]         = 0;
            m_dischargeTracking[3]  = false;  // 重置老化追踪窗口
            parafat.setPara(PB_RATE_CAP, tmp / CAP_SCALE, 3, 1);
            break;
        }

        // ──── PB_CUR_EN (25) 4×uint8 ────
        case SetBattCurEn1:
        {
            uint8_t tmp = *(uint8_t *)pPara;
            m_batCh[0].chargeChEn = (tmp == 1);
            parafat.setPara(PB_CUR_EN, tmp, 0, 1);
            break;
        }
        case SetBattCurEn2:
        {
            uint8_t tmp = *(uint8_t *)pPara;
            m_batCh[1].chargeChEn = (tmp == 1);
            parafat.setPara(PB_CUR_EN, tmp, 1, 1);
            break;
        }
        case SetBattCurEn3:
        {
            uint8_t tmp = *(uint8_t *)pPara;
            m_batCh[2].chargeChEn = (tmp == 1);
            parafat.setPara(PB_CUR_EN, tmp, 2, 1);
            break;
        }
        case SetBattCurEn4:
        {
            uint8_t tmp = *(uint8_t *)pPara;
            m_batCh[3].chargeChEn = (tmp == 1);
            parafat.setPara(PB_CUR_EN, tmp, 3, 1);
            break;
        }

        // ──── PB_CUR_RANGE (26) 4×uint8（存时缩放 RANGE_SCALE） ────
        case SetBattCurRange1:
        {
            uint16_t tmp = *(uint16_t *)pPara;
            m_batCh[0].diverterRange = tmp;
            parafat.setPara(PB_CUR_RANGE, tmp / RANGE_SCALE, 0, 1);
            break;
        }
        case SetBattCurRange2:
        {
            uint16_t tmp = *(uint16_t *)pPara;
            m_batCh[1].diverterRange = tmp;
            parafat.setPara(PB_CUR_RANGE, tmp / RANGE_SCALE, 1, 1);
            break;
        }
        case SetBattCurRange3:
        {
            uint16_t tmp = *(uint16_t *)pPara;
            m_batCh[2].diverterRange = tmp;
            parafat.setPara(PB_CUR_RANGE, tmp / RANGE_SCALE, 2, 1);
            break;
        }
        case SetBattCurRange4:
        {
            uint16_t tmp = *(uint16_t *)pPara;
            m_batCh[3].diverterRange = tmp;
            parafat.setPara(PB_CUR_RANGE, tmp / RANGE_SCALE, 3, 1);
            break;
        }

        // ──── PB_FLOAT_EQUAL (27) 2×uint16 ────
        case SetBattFloatVolt:
        {
            uint16_t tmp = *(uint16_t *)pPara;
            m_FloatVolt = tmp;
            if (m_workStatus == FloatStatus || m_workStatus == IdleStatus)
                m_adjTargetVol = tmp * 10;
            parafat.setPara(PB_FLOAT_EQUAL, tmp, 0, 2);
            break;
        }
        case SetBattEqualVolt:
        {
            uint16_t tmp = *(uint16_t *)pPara;
            m_EqualVolt = tmp;
            if (m_workStatus == EqualStatus)
                m_adjTargetVol = tmp * 10;
            parafat.setPara(PB_FLOAT_EQUAL, tmp, 1, 2);
            break;
        }

        // ──── PB_TEST_LOW (28) 2×uint16 ────
        case SetBattTestVolt:
        {
            uint16_t tmp = *(uint16_t *)pPara;
            m_TestVolt = tmp;
            parafat.setPara(PB_TEST_LOW, tmp, 0, 2);
            break;
        }
        case SetLowLimitVolt:
        {
            uint16_t tmp = *(uint16_t *)pPara;
            m_LowLimitVolt = tmp;
            parafat.setPara(PB_TEST_LOW, tmp, 1, 2);
            break;
        }



        default:
            break;
    }
}


void * PbBatteryManager::GetPbBatteryManagerPara(SetParaId paraid)
{
	        switch (paraid)
    {
        case SetTrackMode:
            return (void *)&m_limitTrackingMod;
        case SetCurLimitCoeff:
            return (void *)&m_curLimitCoeff;
        case SetAutoEqualEn:
            return (void *)&m_setAutoEqualEn;
        case SetAutoEqualPeriodEn:
            return (void *)&m_setAutoEqualPeriodEn;
        case SetAutoEqualPeriod:
            return (void *)&m_autoEqualPeriodDaysX10;
        case SetEqualStartCoef:
            return (void *)&m_equalStartCoef;
        case SetEqualExitCoef:
            return (void *)&m_equalExitCoef;
				case SetEqualExitDuration:
            return (void *)&m_equalExitDurationSet;
        case SetEqualExitMaxDuration:
            return (void *)&m_equalExitMaxDurationSet;
        case SetFloatLockDuration:
            return (void *)&m_floatLockDurationSet;
       
				case SetBattTestDuration:
            return (void *)&m_testDurationSet;
				
				case SetBattRateCap1:
				    return (void *)&m_batCh[0].ratedCapFixed;
				
				case SetBattRateCap2:
					 return (void *)&m_batCh[1].ratedCapFixed;
				
				case SetBattRateCap3:
					 return (void *)&m_batCh[2].ratedCapFixed;
				
				case SetBattRateCap4:
					 return (void *)&m_batCh[3].ratedCapFixed;
				
				case SetBattCurEn1:
				    return (void *)&m_batCh[0].chargeChEn;
				
				case SetBattCurEn2:
					 return (void *)&m_batCh[1].chargeChEn;
				
				case SetBattCurEn3:
					 return (void *)&m_batCh[2].chargeChEn;
				
				case SetBattCurEn4:
					 return (void *)&m_batCh[3].chargeChEn;
				
				case SetBattCurRange1:
				   return (void *)&m_batCh[0].diverterRange;
				
				case SetBattCurRange2:
					 return (void *)&m_batCh[1].diverterRange;
				
				case SetBattCurRange3:
					 return (void *)&m_batCh[2].diverterRange;
				
				case SetBattCurRange4:
					 return (void *)&m_batCh[3].diverterRange;
				
				case SetBattFloatVolt:
				   return (void *)&m_FloatVolt;
				
				case SetBattEqualVolt:
				   return (void *)&m_EqualVolt;
				
				case SetBattTestVolt:
				   return (void *)&m_TestVolt;
				
				case SetIsPbBattery:
				    return (void *)&m_isPbBattery;
				
					case SetLowLimitVolt:
				   return (void *)&m_LowLimitVolt;
				
				
        default:
            return NULL; // 返回空指针表示参数无效
    }
}


ChargeStatus_E PbBatteryManager::GetPbBatteryManagerChargeStatus(void)
{
	    return m_workStatus;
}



uint16_t PbBatteryManager::GetBattCap(uint8_t ch)
{
	 // 1. 通道合法性校验：必须 1~BATTERY_CHANNEL_MAX
    if (ch == 0 || ch > BATTERY_CHANNEL_MAX)
    {
        return 0; // 非法通道直接返回0
    }

    uint8_t cnt = 0;

    // 2. 遍历所有通道，只计数【使能的通道】
    for (uint8_t i = 0; i < BATTERY_CHANNEL_MAX; i++)
    {
        // 只统计使能的充电通道
        if (m_batCh[i].chargeChEn)
        {
            cnt++;
            
            // 找到第 ch 个使能的通道，返回电容量
            if (cnt == ch)
            {
                return m_batCh[i].actualCap;
            }
        }
    }

    // 3. 没有找到足够的使能通道，返回0
    return 0;
}
uint8_t PbBatteryManager::GetBattNum(void)
{ uint8_t cnt = 0;
	      for (uint8_t i = 0; i < BATTERY_CHANNEL_MAX; i++) {
   
        // 只统计使能的充电通道
        if (m_batCh[i].chargeChEn){
        
					 cnt++;
				}
			}
			return cnt;
}


// 设置指定逻辑通道的电池容量值
// ch: 逻辑电池通道号(从1开始)
// val: 容量值指针
void PbBatteryManager::SetBattCap(uint8_t ch, uint16_t *val)
{
    // 1. 参数合法性检查：容量值指针不能为空
    if (val == NULL)
    {
        return;
    }

    // 获取系统支持的最大电池数量
    uint8_t battNum = GetBattNum();
    // 逻辑通道超出范围，直接返回
    if (ch > battNum)
    {
        return;
    }

    // 通道容量参数ID数组：对应通道1~4的容量设置命令
    const SetParaId ParaBattID[] = {SetBattRateCap1, SetBattRateCap2, SetBattRateCap3, SetBattRateCap4};
    // 计算数组长度，防止越界
    const uint8_t paraNum = sizeof(ParaBattID) / sizeof(ParaBattID[0]);

    uint8_t cnt = 0;  // 使能通道计数器（必须初始化为0）
    uint8_t idx = 0;

    // 2. 遍历所有物理通道，查找【第ch个使能的通道】
    for (idx = 0; idx < BATTERY_CHANNEL_MAX; idx++)
    {
        // 只统计已使能的充电通道
        if (m_batCh[idx].chargeChEn)
        {
            cnt++;

            // 找到目标逻辑通道，退出循环
            if (cnt == ch)
            {
                break;
            }
        }
    }

    // 3. 未找到有效使能通道 / 通道索引越界 → 退出
    if (idx >= BATTERY_CHANNEL_MAX || idx >= paraNum)
    {
        return;
    }

    // 4. 调用底层接口，设置对应物理通道的电池容量
    SetPbBatteryManagerPara(ParaBattID[idx], val);
}

uint16_t PbBatteryManager::GetResidualCap(void)
{ uint32_t totalCap=0;
	     for (uint8_t i = 0; i < BATTERY_CHANNEL_MAX; i++) {
   
        // 只统计使能的充电通道
        if (m_batCh[i].chargeChEn){
        
					    totalCap += m_batCh[i].actualCap * m_batCh[i].soc ;
				}
			}
				uint16_t ret = totalCap/10000;
				
				return ret;
}


uint16_t  PbBatteryManager::GetTotalSOC(void)
{
	 uint16_t ret=GetResidualCap()*100/GetTotalCap();
	
	return ret;
}




uint16_t  PbBatteryManager::GetTotalCap(void)
{
	   uint32_t totalCap=0;
	     for (uint8_t i = 0; i < BATTERY_CHANNEL_MAX; i++) {
   
        // 只统计使能的充电通道
        if (m_batCh[i].chargeChEn){
        
					    totalCap += m_batCh[i].actualCap  ;
				}
			}
				//uint16_t ret = totalCap;
				
				return totalCap;
}

// 获取总额定容量(1AH)，用于百分比参数换算
uint16_t PbBatteryManager::GetTotalRatedCap(void)
{
    return (m_totalRatedCap > 0) ? m_totalRatedCap : 1;  // 兜底防除零
}

int16_t PbBatteryManager:: GetTotalCapCurr(void) //0.1A
{
	  int16_t ret = m_totalChargeCur/10;
	
	 return ret;
}

float PbBatteryManager::GetDiverterRangeBase200(uint8_t ch)
{
	  return (float)m_batCh[0].diverterRange/200;
}


