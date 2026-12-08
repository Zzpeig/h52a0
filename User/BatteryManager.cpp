#include "BatteryManager.h"
#define TEST 1

// ===================== 底层硬件接口弱实现，可直接对接实际驱动 =====================
__attribute__((weak)) void HardwareSetSysVoltage(uint32_t volSet)
{
    (void)volSet;
}

__attribute__((weak)) void HardwareLoadSocSoh(uint8_t ch, int16_t* pSoc, int16_t* pSoh)
{
    (void)ch;(void)pSoc;(void)pSoh;
}

__attribute__((weak)) void HardwareSaveSocSoh(uint8_t ch, int16_t soc, int16_t soh)
{
    (void)ch;(void)soc;(void)soh;
}

// 功能：保存指定通道的电池额定容量(固定值)到NV存储(FLASH/EEPROM)
// 参数：ch=电池通道号, cap01Ah=额定容量值(单位:0.01Ah, uint16_t, 和你的SetRatedCap入参一致)
__attribute__((weak)) void HardwareSaveRatedCap(uint8_t ch, uint16_t cap01Ah)
{
    (void)ch;
    (void)cap01Ah;
}

// 功能：从NV存储(FLASH/EEPROM)加载指定通道的电池额定容量到上层
// 参数：ch=电池通道号, pCap01Ah=容量回写指针(上层传变量地址，底层给这个地址赋值)
__attribute__((weak)) void HardwareLoadRatedCap(uint8_t ch, uint16_t* pCap01Ah)
{
    (void)ch;
    (void)pCap01Ah;
}

// ??? 新增【限流系数 保存】弱接口 - 与上面风格完全一致
__attribute__((weak)) void HardwareSaveCurLimitCoeff(uint8_t coeff10x)
{
    (void)coeff10x;
}

__attribute__((weak)) void HardwareLoadCurLimitCoeff(uint8_t *coeff10x)
{
    (void)coeff10x;
}




__attribute__((weak)) void HardwareSaveAutoEqualEn(uint8_t* En)
{
    (void)En;
}

__attribute__((weak)) void HardwareLoadAutoEqualEn(uint8_t* En)
{
    (void)En;
}






// ??? 新增【实际容量 保存】弱接口 - 严格对齐你的风格，带通道号ch+传数值
__attribute__((weak)) void HardwareSaveActualCap(uint8_t ch, uint16_t cap01Ah)
{
    (void)ch;
    (void)cap01Ah;
}

// ??? 新增【实际容量 读取】弱接口 - 严格对齐你的风格，带通道号ch+传指针回写
__attribute__((weak)) void HardwareLoadActualCap(uint8_t ch, uint16_t* pCap01Ah)
{
    (void)ch;
    (void)pCap01Ah;
}



	
		

		




void PbBatteryManager::CalcSocSoh(uint8_t ch)
{
    // 1. 严格边界检查
    if (ch >= BATTERY_CHANNEL_MAX) {
        return;
    }
    BatChannelInfo* pBat = &batCh[ch];
    
    // 静态缓存：16位整型（0.01%精度）
    static int16_t soc_permil[BATTERY_CHANNEL_MAX] = {0};  
    static int16_t soh_permil[BATTERY_CHANNEL_MAX] = {0};
		static int32_t lastAh[BATTERY_CHANNEL_MAX] ={0};

    // ========== 核心优化：执行重置（按目标设定值更新） ==========
    if (bat_reset_ctrl.reset_request && bat_reset_ctrl.reset_channel == ch) {
        switch (bat_reset_ctrl.reset_type) {
            case BAT_RESET_SOC_ONLY:
                // 重置SOC缓存 → 设为目标值（无目标值则置0）
                soc_permil[ch] = (bat_reset_ctrl.target_soc_permil != -1) 
                                 ? bat_reset_ctrl.target_soc_permil 
                                 : 0;
                // 同步更新pBat->soc（目标设定值）
                if (bat_reset_ctrl.target_soc_permil != -1) {
                    pBat->soc = soc_permil[ch];
                }
                break;

            case BAT_RESET_SOH_ONLY:
                // 重置SOH缓存 → 设为目标值（无目标值则置0）
                soh_permil[ch] = (bat_reset_ctrl.target_soh_permil != -1) 
                                 ? bat_reset_ctrl.target_soh_permil 
                                 : 0;
                // 同步更新pBat->soh（目标设定值）
                if (bat_reset_ctrl.target_soh_permil != -1) {
                    pBat->soh = soh_permil[ch];
                }
                break;

            case BAT_RESET_SOC_SOH:
                // 重置SOC缓存
                soc_permil[ch] = (bat_reset_ctrl.target_soc_permil != -1) 
                                 ? bat_reset_ctrl.target_soc_permil 
                                 : 0;
                // 重置SOH缓存
                soh_permil[ch] = (bat_reset_ctrl.target_soh_permil != -1) 
                                 ? bat_reset_ctrl.target_soh_permil 
                                 : 0;
                // 同步更新存储值
                if (bat_reset_ctrl.target_soc_permil != -1) {
                    pBat->soc = soc_permil[ch];
                }
                if (bat_reset_ctrl.target_soh_permil != -1) {
                    pBat->soh = soh_permil[ch];
                }
                break;

            default:
                break;
        }

        // 清空重置请求（避免重复执行）
        bat_reset_ctrl.reset_request = false;
        bat_reset_ctrl.reset_type = BAT_RESET_NONE;
        bat_reset_ctrl.reset_channel = 0;
        bat_reset_ctrl.target_soc_permil = 0;
        bat_reset_ctrl.target_soh_permil = 0;
				lastAh[ch] = 0;//清空上一个累计周期的余数
    }

    // 2. 首次同步逻辑（重置后从目标设定值开始）
    if (soc_permil[ch] == 0 && pBat->soc != 0) {
        soc_permil[ch] = (pBat->soc > 10000) ? 10000 : (pBat->soc < 0) ? 0 : static_cast<int16_t>(pBat->soc);
    }

    // 3. 读取原始充放电累计值（0.0001Ah）
    const int32_t current_charge_ah = static_cast<int32_t>(pBat->chargeAh);
    const int32_t current_discharge_ah = static_cast<int32_t>(pBat->dischargeAh);
    const int32_t net_ah_raw = current_charge_ah - current_discharge_ah + lastAh[ch];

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
        int32_t soc_temp = static_cast<int32_t>(soc_permil[ch]) + delta_soc_permil;
        soc_permil[ch] = static_cast<int16_t>(
            (soc_temp > 10000) ? 10000 : (soc_temp < 0) ? 0 : soc_temp
        );
				lastAh[ch] = (net_ah_raw ) % actual_cap; //保留余数，累加到下一周期计算
				
				if(delta_soc_permil > 0){
					pBat->totalChargeAh += pBat->chargeAh;
				}else if(delta_soc_permil < 0){
						pBat->totalDisChargeAh += pBat->dischargeAh;
				}
        pBat->chargeAh = 0;  
        pBat->dischargeAh = 0;
    }

    // 6. 电压修正（16位适配）
    const uint16_t batVoltage = SafeReadBatVol();
    if (batVoltage <= BAT_48V_DEPLETE_VOL) {
        soc_permil[ch] = 0;
        pBat->soc = 0;
    } else if (batVoltage >= BAT_48V_FULL_VOL && soc_permil[ch] < (static_cast<int16_t>(BAT_48V_SOC_CORRECTION_MIN) * 100)) {
        int32_t soc_correction_temp = (static_cast<int32_t>(BAT_48V_SOC_CORRECTION_MIN) * 100) + (static_cast<int32_t>(soc_permil[ch]) / 20);
        soc_permil[ch] = static_cast<int16_t>(
            (soc_correction_temp > 10000) ? 10000 : soc_correction_temp
        );
    }

    // 7. 赋值最终SOC
    pBat->soc = soc_permil[ch];

    // 8. SOH同步初始值+更新（16位）
    if (soh_permil[ch] == 0 && pBat->soh != 0) {
        soh_permil[ch] = (pBat->soh > 10000) ? 10000 : (pBat->soh < 0) ? 0 : static_cast<int16_t>(pBat->soh);
    }
    if (pBat->ratedCapFixed > 0) {
        int32_t soh_temp = (static_cast<int32_t>(pBat->actualCap) * 10000) / pBat->ratedCapFixed;
        soh_permil[ch] = static_cast<int16_t>(
            (soh_temp > 10000) ? 10000 : (soh_temp < 0) ? 0 : soh_temp
        );
    } else {
        soh_permil[ch] = 0;
    }
    pBat->soh = soh_permil[ch];
}
// 构造函数 - 初始化所有变量默认值
PbBatteryManager::PbBatteryManager()
{
		memset(this, 0, sizeof(PbBatteryManager));
		this->curLimitCoeff = CUR_LIMIT_COEFF_DEFAULT;
	
		this->pBatVoltage = NULL;
		this->pFloatVolSet = NULL;
		this->pEqualVolSet = NULL;
		//this->pAutoEqualEn = NULL;
	
		this->chargeMode = ChargeModeFloat;
		this->volAdjDir = VolAdjDirIdle;
	  this->lockState = VolLockStateIdle; // 非锁定均充状态
		this->isInitOk = false;
	 

		// 初始化4路电池所有参数 + FreeRTOS Tick初始值
		uint32_t currTick = xTaskGetTickCount();
		for(uint8_t i = 0; i < BATTERY_CHANNEL_MAX; i++)
		{
				batCh[i].ratedCapFixed = 0;
				batCh[i].actualCap = 0;
				batCh[i].initCap = 0;
				batCh[i].soc = 100;
				batCh[i].soh = 100;
				batCh[i].chargeAh = 0;
				batCh[i].dischargeAh = 0;
				batCh[i].lastTickMs = currTick;
			  batCh[i].L=0;
			  batCh[i].filtered_current=0;
			  batCh[i].current_limit=0;
		}
		
		 step1=50;//mv
		 step2=20;//mV
	   setAutoEqualEn = 0;//浮充(禁用均充)
		 batTestModeEn = 0;//电池测试禁用
		 limitBattCurrEn = 1; //使能
		 testDurationSet = 2 * 3600 *1000 ; //ms  2小时
		
		 temp_comp_enable = true;
		 soc_step_limit_enable = true;
		 BatResetCtrl bat_reset_ctrl = {BAT_RESET_NONE, 0, false, 0, 0};
}

    

PbBatteryManager::~PbBatteryManager()
{
        this->SaveSocSoh();
    }

   

void PbBatteryManager::InitManager(void)
{
		this->LoadBattPara();
	
		xVolParamMutex = xSemaphoreCreateRecursiveMutex();

		this->isInitOk = true;
	  
	  this->adjTargetVol =(uint32_t)SafeReadFloatVol() * VOL_MULTIPLE;
	  this->m_softLandToFloatEn = false;  // 初始关闭软着陆
    this->m_targetFloatVol = 0U;  

    this->m_floatLockEn = false;
    this->m_floatLockCurThd = 500;  // 示例：5A（根据电池容量调整，如 0.01C）
    this->m_isBatDischarged = false;
	
}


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
    bat_reset_ctrl.reset_type = type;
    bat_reset_ctrl.reset_channel = ch;
    bat_reset_ctrl.reset_request = true;
    bat_reset_ctrl.target_soc_permil = valid_soc; // 传入目标SOC
    bat_reset_ctrl.target_soh_permil = valid_soh; // 传入目标SOH
    __enable_irq();
}





// 初始化电池额定容量 → 初始化后：额定容量永久固定，新电池实际容量=额定容量
void PbBatteryManager::SetRatedCap(uint8_t ch, uint16_t cap01Ah)
{
		if(ch >= BATTERY_CHANNEL_MAX || !this->isInitOk) return;
		batCh[ch].ratedCapFixed = (cap01Ah > BAT_CAP_MAX_VAL) ? BAT_CAP_MAX_VAL : cap01Ah;
		batCh[ch].actualCap = batCh[ch].ratedCapFixed;  // 新电池实际容量等于额定容量
		batCh[ch].initCap = batCh[ch].ratedCapFixed;
		HardwareSaveRatedCap(ch, batCh[ch].ratedCapFixed);
}

    // ========== 【新增核心函数】设置电池实际容量 - 电池老化后校准必备 ==========
    // 调用场景：电池循环充放电老化后，通过标定得到真实实际容量，调用此函数修正，SOC立即精准
void PbBatteryManager::SetActualCap(uint8_t ch, uint16_t cap01Ah)
{
		if(ch >= BATTERY_CHANNEL_MAX || !this->isInitOk || cap01Ah == 0) return;
		batCh[ch].actualCap = (cap01Ah > batCh[ch].ratedCapFixed) ? batCh[ch].ratedCapFixed : cap01Ah;
		this->CalcSocSoh(ch); // 修正后立即刷新SOC/SOH
		 HardwareSaveActualCap(ch, batCh[ch].actualCap);
}

// ========== 【核心函数】更新电流+基于FreeRTOS Tick精准计算充放电安时 ==========
void PbBatteryManager::UpdateBatCurrent(uint8_t ch, int32_t cur001A)
{
		// 1. 安全校验：通道越界/类未初始化 直接返回
		if(ch >= BATTERY_CHANNEL_MAX || !this->isInitOk) return;

		// 2. 电流值安全钳位：防止采集异常导致的超大电流值
		if(cur001A > BAT_CUR_MAX_VAL) cur001A = BAT_CUR_MAX_VAL;
		else if(cur001A < -BAT_CUR_MAX_VAL) cur001A = -BAT_CUR_MAX_VAL;

		// 3. 获取FreeRTOS当前Tick + 安全计算真实时间差，完美解决溢出回卷问题
		uint32_t currTickMs = xTaskGetTickCount();
		uint32_t timeDiffMs = SafeGetTickTimeDiffMs(currTickMs, batCh[ch].lastTickMs);

		// 4. 双层业务防护：只处理有效时间差，规避任务卡死/溢出导致的错误电量累加
		if((timeDiffMs >= MIN_VALID_TIME_DIFF_MS) && (timeDiffMs <= MAX_VALID_TIME_DIFF_MS))
		{
				// 核心公式：0.0001Ah = (0.0001A × 真实时间差ms) / 36000 物理逻辑绝对正确，无单位错误
				int32_t addAh;
			


				if(addAh != 0)
				{
						if(cur001A > 0)
						{
							  addAh = static_cast<int32_t>(cur001A * timeDiffMs) / TIME_CONVERT_CONSTANT;
								batCh[ch].chargeAh += addAh;    // 充电：累加充电安时
						}
						else if(cur001A < 0)
						{
							  //uint32_t curA= abs(cur001A);
							  addAh = static_cast<int32_t>(abs(cur001A) * timeDiffMs) / TIME_CONVERT_CONSTANT;
								batCh[ch].dischargeAh +=addAh; // 放电：累加放电安时(取绝对值)
						}
				}
		}

		// 5. 更新实时电流+本次Tick值，供下次计算使用
		batCh[ch].batCurrent = cur001A;
		batCh[ch].lastTickMs = currTickMs;

		// 6. 立即重新计算SOC/SOH，保证数据实时精准
		this->CalcSocSoh(ch);
}


//设置均充使指针赋值接口
int8_t PbBatteryManager::SetAutoEqualEn( uint8_t en)
{
	 
		if(!this->isInitOk)  return -1;
		setAutoEqualEn = en;
	
	  return 0;
	
}

		
// 浮充电压指针赋值接口
int8_t PbBatteryManager::SetFloatVolPointer(uint16_t* pVol)
{
		if(!this->isInitOk || !IS_VALID_POINTER(pVol)) return 1; // 校验合法性
		this->pFloatVolSet = pVol; // 唯一赋值入口
		return 0;
}

// 均充电压指针赋值接口
int8_t PbBatteryManager::SetEqualVolPointer(uint16_t* pVol)
{
		if(!this->isInitOk || !IS_VALID_POINTER(pVol)) return -1;
		this->pEqualVolSet = pVol;
		return 0;
}
					
		
// 电池实时电压指针赋值接口
int8_t PbBatteryManager::SetBatVoltage(uint16_t* pVol)
{
		if(!this->isInitOk || !IS_VALID_POINTER(pVol)) return -1;
				 pBatVoltage = pVol;
	
		for(uint8_t ch=0; ch<4; ch++)
				 this->CalcSocSoh(ch); // 更新电压后立即修正SOC
	
	  return 0;
}
		
		


//最代调整电压指针赋值接口
int8_t PbBatteryManager::SetLowLimitVoltage(uint16_t* pVol)
{
		if(!this->isInitOk || !IS_VALID_POINTER(pVol)) return -1;
				 pLowLimitVolSet = pVol;
	   
	 return 0;
		
}

int8_t PbBatteryManager::SetBattTestVoltage(uint16_t* pVol)
{
	  	if(!this->isInitOk || !IS_VALID_POINTER(pVol)) return -1;
				 pTestVoltage = pVol;
	   
	 return 0;
}

int8_t PbBatteryManager::SetCurLimitCoeff(uint8_t coeff10x)//在界面或通信函数中调用
{
		if(!this->isInitOk) return -1;
	
		 if(coeff10x == 0) return -1;
	
		this->curLimitCoeff = coeff10x;
	
		 tatolRaredCap = 0;
	
		for(uint8_t i = 0; i < BATTERY_CHANNEL_MAX; i++)
		{
				tatolRaredCap += batCh[i].ratedCapFixed ;
		}
		
		 HardwareSaveCurLimitCoeff(coeff10x);
		
		 curLimitVal = curLimitCoeff * tatolRaredCap ;  //电池单位为 0.01A  即 5000 表示50.00A   (100AH)100 * (0.2)20 = 20A(2000)=20 00
     
		 equalDalay = 100/curLimitCoeff * 3600 * 1000; //系数的倒数就是理论放电时长
		 return 0;
}





void PbBatteryManager::TotalChargeCurVolAdj(int32_t totalChargeCur)
{  
    const uint32_t lowLimitVoltage = (uint32_t)SafeReadLowLimitVol() * VOL_MULTIPLE;
    const uint32_t floatVol = (uint32_t)SafeReadFloatVol() * VOL_MULTIPLE;
    const uint32_t maxLimitVoltage = (this->chargeMode == ChargeModeEqual) ? 
                                    (uint32_t)SafeReadEqualVol() * VOL_MULTIPLE : floatVol;

    taskENTER_CRITICAL();

    // 2. 浮充锁定阶段：禁止升压，仅做欠压保护
    if (this->m_floatLockEn)
    {
        // 检测是否放电（电流为负表示放电）
        if (totalChargeCur < 0)
        {
            this->m_isBatDischarged = true;
        }

        // 唤醒条件：经历过放电 + 充电电流 > 锁定解除阈值
        if (this->m_isBatDischarged && (totalChargeCur >= m_floatLockCurThd))
        {
            this->m_floatLockEn = false;  // 解除锁定，恢复恒流调压
					  this->m_isBatDischarged = false;	
            this->volAdjDir = VolAdjDirIdle;
					  this->lockState = VolLockStateIdle;
					  this->timerEqualLock = 0;		
					 
					
        }
        // 未唤醒：仅钳位低压，禁止任何升压
        else
        {
            if (this->adjTargetVol < lowLimitVoltage)
            {
                this->adjTargetVol = lowLimitVoltage; // 仅低压保护
            }
            // 强制保持浮充电压，禁止升压
            else if (this->adjTargetVol != floatVol)
            {
                this->adjTargetVol = floatVol;
            }
            this->volAdjDir = VolAdjDirIdle;
        }
    }
    // 3. 正常恒流调压阶段（均充或浮充锁定已解除）
    else
    {
        if (totalChargeCur > curLimitVal)
        {
            this->volAdjDir = VolAdjStateDown;
            adjTargetVol -= 5;
            if (adjTargetVol < lowLimitVoltage) 
                adjTargetVol = lowLimitVoltage;
        }
        else if (
					        ((totalChargeCur>=TOTAL_EQUAL_CHARGE_ENTER_THRESHOLD)||(this->workStatus == EqualStatus))&& 
					                                                       (totalChargeCur < (curLimitVal * 9 / 10))
								)
        {
            this->volAdjDir = VolAdjStateUp;
            adjTargetVol += 5;
            if (adjTargetVol > maxLimitVoltage) 
                adjTargetVol = maxLimitVoltage;
        }
        else
        {
					   adjTargetVol = floatVol;
            this->volAdjDir = VolAdjDirIdle;
					    
        }
    }

    taskEXIT_CRITICAL();
}


    
 void PbBatteryManager::updateCellCurrentLimit(uint8_t cell_idx)
{
	 
    // 1. 严格边界检查
    if (cell_idx >= BATTERY_CHANNEL_MAX) {
        return;
    }
    BatChannelInfo *cell = &batCh[cell_idx];
    
    // 修复：final_rate/temp_comp_rate是uint8_t（整型），不能初始化为0.0f（浮点）
    uint8_t final_rate = 0;
    uint8_t temp_comp_rate = curLimitCoeff; // 设定的限流系数（uint8_t整型）

    // 2. 电流温度补偿：仅使能且base_rate≥触发阈值时执行
    if (temp_comp_enable && curLimitCoeff >= TEMP_COMP_TRIGGER_RATE) {
        // 温度偏离绝对值（fabsf有定义，cell->temp为整型，转浮点计算）
        uint16_t temp_diff = static_cast<uint16_t>(fabsf(static_cast<float>(cell->temp) - TEMP_BASE));
        
        // 高低温统一降流，幅度差异化（修复浮点转整型的精度问题）
        if (cell->temp > TEMP_BASE) {
            // 高温：每℃降0.005C → 转换为整型计算（*1000避免浮点）
            uint16_t high_temp_drop = (temp_diff * HIGH_TEMP_DROP_STEP) / 100;
            // 防下溢：降流后不小于0
            temp_comp_rate = (temp_comp_rate > high_temp_drop) ? (temp_comp_rate - high_temp_drop) : 0;
        } else if (cell->temp < TEMP_BASE) {
            // 低温：每℃降0.002C → 整型直接计算
            uint16_t low_temp_drop = temp_diff * LOW_TEMP_DROP_STEP;
            temp_comp_rate = (temp_comp_rate > low_temp_drop) ? (temp_comp_rate - low_temp_drop) : 0;
        }

        // 补偿后倍率约束（动态上限+弹性下限）
        const uint8_t comp_upper = curLimitCoeff;    // 上限=原始base_rate
        const uint8_t comp_lower = (curLimitCoeff < 30) ? curLimitCoeff : 30; // 下限=0.3C或输入值（取小）
        // 用整型版max/min替代浮点版my_fmaxf/my_fminf
        temp_comp_rate = my_fmax_u8(comp_lower, my_fmin_u8(comp_upper, temp_comp_rate));
    }
    // 禁用温补 → temp_comp_rate保持原始base_rate

    // 3. SOC分段限流：仅使能时执行（修复浮点精度+类型转换）soc单位是 0.01 10000 表示 100.00%
    const float curr_soc = static_cast<float>(cell->soc) / 100.0f;
    if (soc_step_limit_enable) {
        if (curr_soc < 80.0f) {
            final_rate = temp_comp_rate;
        } else if (curr_soc <= 95.0f) {
            final_rate = 10;           // 强制0.1C（整型，对应10/10=1 → 0.1C）
        } else {
            final_rate = 5;            // 强制0.05C（整型，对应5/10=0.5 → 0.05C）
        }
    } else {
        // 禁用SOC分段 → 全程使用temp_comp_rate
        final_rate = temp_comp_rate;
    }

    // 4. 最终限流值计算（全整型，防除0+保底0.1A）
    // 修复：整型计算，避免浮点精度损失；ratedCapFixed单位为Ah，final_rate为0.01C单位 10 表示 0.1C  500AH * 0.1C = 50A =>50.00A 表示为(500 * 10)
    int32_t current_limit = (cell->ratedCapFixed * final_rate) ;
    // 保底0.1A（100mA，根据实际单位调整，此处假设单位为10mA）
    cell->current_limit = my_fmax_i32(10, current_limit);
}
void PbBatteryManager::filterCellCurrent(uint8_t cell_idx)
{
    // 1. 严格边界检查（第一层防护）
    if (cell_idx >= BATTERY_CHANNEL_MAX) {
        return;
    }
    BatChannelInfo *cell = &batCh[cell_idx];
    
    // 2. 变量类型统一 + 初始化（避免野值）
    const int32_t raw_current = cell->batCurrent;  // 原始电流（有符号，支持充放电）
    int32_t *const window = current_window[cell_idx];  // 滤波窗口（有符号类型）
    const uint8_t idx = window_idx[cell_idx];
    float window_avg = 0.0f;
    uint8_t valid_cnt = 0;
    
    // 3. 计算历史均值（仅有效数据：非负电流）
    for (uint8_t i = 0; i < FILTER_WINDOW_SIZE; i++) {
        if (window[i] >= 0) {  // window为int32_t，>=0判断有效（筛选充电电流）
            window_avg += static_cast<float>(window[i]);
            valid_cnt++;
        }
    }
    
    // 4. 偏离判断 + 防抖动 + 除0保护（核心优化）
    bool is_deviate = false;
    static uint8_t normal_cnt[BATTERY_CHANNEL_MAX] = {0};  // 防抖动正常计数
    if (valid_cnt > 0) {
        window_avg /= static_cast<float>(valid_cnt);
        
        // 双重除0保护：均值过小则跳过偏离判断（避免除以0 + 无意义的小电流判断）
        const float MIN_AVG_FOR_JUDGE = 0.01f;
        if (window_avg > MIN_AVG_FOR_JUDGE) {
            const float DEVIATE_THRESHOLD = 0.2f;  // 20%偏离阈值（宏定义更易维护）
            // 直接使用fabsf（你确认有定义）
            const float delta_ratio = fabsf(static_cast<float>(raw_current) - window_avg) / window_avg;
            
            if (delta_ratio > DEVIATE_THRESHOLD) {
                is_deviate = true;
                normal_cnt[cell_idx] = 0;  // 偏离则清零正常计数
                
                // 偏离计数递增（防溢出）
                if (deviate_cnt[cell_idx] < MAX_DEVIATE_CNT) {
                    deviate_cnt[cell_idx]++;
                }
            } else {
                // 防抖动：连续2个周期正常才清零偏离计数
                normal_cnt[cell_idx]++;
                if (normal_cnt[cell_idx] >= 2) {
                    deviate_cnt[cell_idx] = 0;
                    cell->fault_flag &= ~0x01;  // 消除电流持续偏离告警
                    normal_cnt[cell_idx] = 0;
                }
            }
        }
    }
    
    // 5. 分级处理：临时偏离滤波 / 持续偏离告警（替换roundf）
    int32_t processed_current = raw_current;  // 默认使用原始电流
    if (is_deviate) {
        // 临时偏离（<阈值周期）：用均值替代，过滤毛刺
        if (deviate_cnt[cell_idx] < DEVIATE_CNT_THRESHOLD) {
            // 替换roundf：手动实现四舍五入（兼容无roundf的环境）
            processed_current = static_cast<int32_t>(window_avg + 0.5f);
        } else {
            // 持续偏离（≥阈值周期）：触发告警，保留原始值
            cell->fault_flag |= 0x01;  // 置位电流持续偏离告警
        }
    }
    
    // 6. 数值故障告警：补充触发逻辑 + 类型统一
    const uint16_t max_reasonable_current = (cell->ratedCapFixed * MAX_REASONABLE_CURRENT_RATIO) / 10;
    if (processed_current >= 0 && processed_current <= static_cast<int32_t>(max_reasonable_current)) {
        cell->fault_flag &= ~0x02;  // 消除传感器数值故障告警
    } else {
        cell->fault_flag |= 0x02;    // 补充：超出范围触发告警
    }
    
    // 7. 更新滑动窗口（确保类型匹配）
    window[idx] = processed_current;
    window_idx[cell_idx] = (idx + 1) % FILTER_WINDOW_SIZE;
    
    // 8. 计算最终滤波电流（重新统计有效数据，避免复用之前的valid_cnt）
    uint64_t filtered_sum = 0;  // 用uint64_t防止溢出
    uint8_t filtered_valid_cnt = 0;
    for (uint8_t i = 0; i < FILTER_WINDOW_SIZE; i++) {
        if (window[i] >= 0) {
            filtered_sum += window[i];
            filtered_valid_cnt++;
        }
    }
    
    // 最终滤波值：整型均值，无有效数据取处理后的电流
    if (filtered_valid_cnt > 0) {
        cell->filtered_current = static_cast<int32_t>(filtered_sum / filtered_valid_cnt);
    } else {
        cell->filtered_current = processed_current;
    }
}
	 
//输入：电流与限流值的比值，	
//输出：调整步长（单位为mV）	 
 uint8_t PbBatteryManager::getGradeStep(float adjust_L)
{
	 float deviation = fabsf(adjust_L - 1.0f); // 偏离度
    uint8_t step = 10; // 默认步长 10mV
    
    // 分级步长规则
    if (deviation > 0.2f) {        // 严重偏离: 50mV
        step = step1;//调整50mV
    } else if (deviation > 0.05f) { // 中度偏离: 20mV
        step = step2;
    } // 轻微偏离: 10mV（默认）
    
    return step;
	
}

uint32_t PbBatteryManager::SingleMaxLimitCurVolAdj(uint32_t &targetVol)
{
	     // 1. 初始化电压边界（放大10倍，与原逻辑对齐）
   uint32_t volt_lower = (uint32_t)SafeReadLowLimitVol() * VOL_MULTIPLE;

	  
	     for (uint8_t i = 0; i < BATTERY_CHANNEL_MAX; i++) {
        updateCellCurrentLimit(i);    // 动态限流
        filterCellCurrent(i);         // 电流滤波
        // 计算比例系数（避免除以0）
       batCh[i].L = (float)batCh[i].filtered_current / my_fmaxf(batCh[i].current_limit, 10);
    }
			 
		 // 4. 计算加权平均+最大值约束的调节依据adjust_L
    float total_cap = 0.0f;
    float weighted_L = 0.0f;
    float max_L = 0.0f;
    for (uint8_t i = 0; i < BATTERY_CHANNEL_MAX; i++) {
        total_cap += batCh[i].ratedCapFixed;
        weighted_L += batCh[i].L * batCh[i].ratedCapFixed;  // 按容量加权
        max_L = my_fmaxf(max_L, batCh[i].L);              // 取最大L值（短板）
    }
		
		// 总容量为0时用最大L值，否则用加权平均
    weighted_L = (total_cap > 0) ? (weighted_L / total_cap) : max_L;
    // 调节依据：兼顾整体（加权）和短板（最大L的90%）
    float adjust_L = my_fmaxf(weighted_L, max_L * 0.9f);
		
		
		  // 5. 死区判断（无需调节，直接返回原targetVol）
    if (adjust_L >= (1.0f - DEADBAND_THRESHOLD) && 
        adjust_L <= (1.0f + DEADBAND_THRESHOLD)) {
        return targetVol;
    }
		
		
		 // 6. 计算调节方向和分级步长
    int8_t adj_direction = (adjust_L > 1.0f + DEADBAND_THRESHOLD) ? -1 : 1;
    uint8_t step = getGradeStep(adjust_L);  // 分级步长（2/5/8）
    targetVol += (uint32_t)(adj_direction * step);  // 转换为整数
    
    // 7. 更新调压状态（与原逻辑对齐）
    if (adj_direction < 0) {
        this->volAdjDir = VolAdjStateDown;  // 降压
    } else {
        this->volAdjDir = VolAdjStateUp;    // 升压
    }
		
		
		
		 // 8. 电压边界约束（不低于下限）
    targetVol = (uint32_t)my_fmax_i32((int32_t)volt_lower, (int32_t)targetVol);
    
		
	  return targetVol;
		
	
}



uint32_t PbBatteryManager::GetTimeDiffMs(void)
{
    static uint32_t lastTickMs = 0U;
    uint32_t currTickMs = xTaskGetTickCount();
    uint32_t timeDiffMs = SafeGetTickTimeDiffMs(currTickMs, lastTickMs);
    lastTickMs = currTickMs;
    return timeDiffMs;
}

/**
 * @brief  计算总充电电流(累加正/负电流，测试模式需放电电流)
 * @param  无
 * @retval 总电流(充电正/放电负,单位:mA)
 */
int32_t PbBatteryManager::CalculateTotalChargeCur(void)
{
    int32_t totalChargeCur = 0U;
    for (uint8_t i = 0U; i < BATTERY_CHANNEL_MAX; i++)
    {
        totalChargeCur += batCh[i].batCurrent; // 【修改】直接累加所有电流(含放电)，适配测试模式电量计算
    }
    return totalChargeCur;
}


/**
 * @brief  均充锁定状态处理(锁定期间禁用均充)
 * @param  timeDiffMs: 时间差(单位:ms)
 * @retval 无
 */
void PbBatteryManager::HandleEqualLockState(uint32_t timeDiffMs)
{
    if (this->lockState == VolLockStateLock)
    {
        if (this->timerEqualLock > timeDiffMs)
        {
            this->timerEqualLock -= timeDiffMs;
        }
        else
        {
            this->timerEqualLock = 0U;
					  this->m_floatLockEn = false; 
            this->lockState = VolLockStateIdle; /* 锁定超时,恢复空闲 */
        }
    }
}


/**
 * @brief  总电流退出均充条件处理
 * @param  totalChargeCur: 总充电电流
 * @param  floatVol: 浮充电压(放大后)
 * @retval 无
 */
void PbBatteryManager::HandleExitEqualCondition(int32_t totalChargeCur)
{
    if ((this->lockState != VolLockStateLock) && (totalChargeCur < TOTAL_EQUAL_CHARGE_EXIT_THRESHOLD))
    {
        const uint32_t floatVol = (uint32_t)SafeReadFloatVol() * VOL_MULTIPLE;
        this->volAdjDir = VolAdjDirIdle;
        
      
        if ((this->chargeMode == ChargeModeEqual) && (this->workStatus == EqualStatus))
        {
            EqualTimerTimeoutHandler();
        }
    }
}

/**
 * @brief  处理电池测试模式(核心逻辑-适配最新需求)
 * @param  totalChargeCur: 总电流
 * @param  timeDiffMs: 时间差
 * @param  targetVol: 目标电压(引用传递,直接修改)
 * @retval 无
 */
void PbBatteryManager::HandleBatTestMode(int32_t totalChargeCur, uint32_t timeDiffMs)
{
    const uint32_t lowLimitVoltage = (uint32_t)SafeReadLowLimitVol() * VOL_MULTIPLE; // 低压保护值(放大10倍)
    const uint32_t batVoltage = (uint32_t)SafeReadBatVol() * VOL_MULTIPLE;         // 实时电池电压(放大10倍)
	  const uint32_t testVoltageSet = (uint32_t)SafeReadTestVol() * VOL_MULTIPLE;
	  static uint32_t pre00001AH[BATTERY_CHANNEL_MAX]={0};//4个电流分路的初始放电量  单位为0.0001AH
	

    if (batTestModeEn == 1) // 测试模式使能
    {
        if (workStatus != TestStatus) // 首次进入测试模式
        {
            preTestChargeMode = this->chargeMode;  // 【保留】仅保存测试前的充电模式(浮/均充)
       
					  this->chargeMode = ChargeModeTest;     //将工作模式设为测试模式
            this->workStatus = TestStatus;         // 切换到测试状态
            testTimer = 0;                   // 重置测试计时器
            batTestResult.dischargeCap = 0;  // 重置放电电量
            // 【新增】记录测试前的锁定状态，无需额外变量，退出时直接解除即可
					
					for(uint8_t i=0; i<BATTERY_CHANNEL_MAX;i++)
					{
						  pre00001AH[i] = batCh[i].totalDisChargeAh;
					}
					
					
					
					
        }

        // 1. 强制输出测试电压(不低于低压保护值，核心需求)
        adjTargetVol = (testVoltageSet < lowLimitVoltage) ? lowLimitVoltage : testVoltageSet;

        // 2. 累计测试时长
        if (testTimer < UINT32_MAX) // 仅在未溢出时累加
				{
						if (testTimer > UINT32_MAX - timeDiffMs)
						{
								testTimer = UINT32_MAX;
						}
						else
						{
								testTimer += timeDiffMs;
						}
				}

        

        // 4. 测试退出条件判断(双重条件：电压低于设定值 或 时长超设定值)
        uint8_t exitTestFlag = 0;
        if (static_cast<uint32_t>(batVoltage) < testVoltageSet) // 电压条件
        {
            exitTestFlag = 1;
        }
        if (testTimer > testDurationSet) // 时长条件
        {
            exitTestFlag = 1;
        }

        if (exitTestFlag) // 满足任一条件，退出测试模式
        {
            // 【核心修改1】记录测试结果
            batTestModeEn = 0;                    // 关闭测试模式
            batTestResult.endVoltage = batVoltage;// 退出时的电池电压
            batTestResult.testDuration = testTimer;// 累计测试时长
            batTestResult.isTestComplete = 1;     // 标记测试完成

            // 【核心修改2】仅恢复测试前的浮/均充模式，不恢复工作状态
            this->chargeMode = preTestChargeMode;

            // 【核心修改3】测试前若为均充锁定状态，强制解除锁定
            if (this->lockState == VolLockStateLock)
            {
                this->lockState = VolLockStateIdle;
                this->timerEqualLock = 0U; // 重置锁定计时器，彻底解除
            }

            // 工作状态不手动恢复，由后续浮/均充逻辑自动判定
						
						batTestResult.dischargeCap = 0;
						
						//记录电池测试时的总放电电量
						for(uint8_t i=0; i<BATTERY_CHANNEL_MAX;i++)
					 {
						    if(batCh[i].totalDisChargeAh >= pre00001AH[i]){
						      batTestResult.dischargeCap += batCh[i].totalDisChargeAh - pre00001AH[i];
								}
								else{
									batTestResult.dischargeCap += (batCh[i].totalDisChargeAh + (UINT32_MAX - pre00001AH[i]) + 1); 
								}
					 }
        }
    }
}



/**
 * @brief  电压钳位+计时保护(浮充/均充)
 * @param  totalChargeCur: 总充电电流
 * @param  floatVol: 浮充电压(放大后)
 * @param  equalVol: 均充电压(放大后)
 * @param  timeDiffMs: 时间差(单位:ms)
 * @retval 无
 */
void PbBatteryManager::HandleVoltageClampAndTiming(int32_t totalChargeCur, uint32_t timeDiffMs)
{
    const uint32_t floatVol = (uint32_t)SafeReadFloatVol() * VOL_MULTIPLE;
    const uint32_t equalVol = (uint32_t)SafeReadEqualVol() * VOL_MULTIPLE;

    taskENTER_CRITICAL();  // 新增临界区保护
	
    if(limitBattCurrEn ==1 )
    {
        if (totalChargeCur >= 0)
        {
            if (this->chargeMode == ChargeModeFloat)// || (this->lockState == VolLockStateLock))
            {
                this->workStatus = FloatStatus;
                this->equalExitTimer = 0U;
                this->equalExitMaxTimer = 0U;
                adjTargetVol = (adjTargetVol > floatVol) ? floatVol : adjTargetVol;
            }
            else
            {
                if ((this->workStatus == EqualStatus)|| (totalChargeCur >= TOTAL_EQUAL_CHARGE_ENTER_THRESHOLD))
                {
                    this->workStatus = EqualStatus;
                   
										
                    if (adjTargetVol >= equalVol)
                    {
                        if (this->equalExitMaxTimer < TIMER_EQUAL_MAX_EXIT_TIME)
                        {
                            this->equalExitMaxTimer += timeDiffMs;
                        }
												
												 if ((this->equalExitTimer < TIMER_EQUAL_EXIT_TIME)&&(totalChargeCur<TOTAL_EQUAL_CHARGE_EXIT_THRESHOLD))
												{
														this->equalExitTimer += timeDiffMs;
												}
												
												
												
                    }
                    else
                    {
                        this->equalExitMaxTimer = 0U;
											  this->equalExitTimer = 0U;
                    }
										
										
										
										
										
                    if (((this->equalExitMaxTimer >= TIMER_EQUAL_MAX_EXIT_TIME )|| (this->equalExitTimer >= TIMER_EQUAL_EXIT_TIME)) )
                    {
                        EqualTimerTimeoutHandler();
                    }
                }
                else
                {
                    this->workStatus = FloatStatus;
                    this->equalExitTimer = 0U;
                    this->equalExitMaxTimer = 0U;
                }
                adjTargetVol = (adjTargetVol > equalVol) ? equalVol : adjTargetVol;
            }
        }
        else
        {
            this->workStatus = DisChargeStatus;
            adjTargetVol = floatVol;
        }
    }
    else
    {
        adjTargetVol = floatVol;
        workStatus = FloatStatus;
        if(totalChargeCur<0) workStatus = DisChargeStatus;
        volAdjDir = VolAdjDirIdle;
        equalExitTimer = 0;
        equalExitMaxTimer = 0;
        timerEqualLock = TIMER_EQUAL_CHARGE_LOCK;
        lockState = VolLockStateIdle;
    }

    taskEXIT_CRITICAL();
}


/**
 * @brief  充电模式切换(根据自动均充使能)
 * @param  无
 * @retval 无
 */
void PbBatteryManager::HandleChargeModeSwitch(void)
{
    this->chargeMode = (this->setAutoEqualEn == 1U) ? ChargeModeEqual : ChargeModeFloat;
}


/**
 * @brief  充电电流限制与电压调节核心函数(最终版)
 * @param  无
 * @retval 无
 */
void PbBatteryManager::CurLimitAndVolAdj(void)
{
    /* 1. 安全时间差计算 */
    uint32_t timeDiffMs = GetTimeDiffMs();

    /* 2. 前置安全校验 */
    if (!this->isInitOk || this->pFloatVolSet == NULL || this->pEqualVolSet == NULL ||
        this->pBatVoltage == NULL || this->pLowLimitVolSet == NULL)
    {
        return;
    }

    /* 3. 计算总电流(临界区保护) */
    taskENTER_CRITICAL();
    int32_t totalChargeCur = CalculateTotalChargeCur();
    taskEXIT_CRITICAL();


		
		if(batTestModeEn == 0)//非测试模式
		{
			 
			  HandleEqualLockState(timeDiffMs);//均充锁定状态处理
			
			  HandleChargeModeSwitch();//充电模式切换
        
			
			  TotalChargeCurVolAdj(totalChargeCur);//调节目标电压
			
			  HandleVoltageClampAndTiming(totalChargeCur, timeDiffMs);//电压钳位+计时保护(浮充/均充)
		}
		else{//电池测试模式
			
			      
             HandleBatTestMode(totalChargeCur, timeDiffMs);// 处理电池测试模式
		}
		

    /* 10. 硬件电压输出 */
    HardwareSetSysVoltage(adjTargetVol);
}




// ========== 所有读取类接口，含新增的额定/实际容量读取 ==========
uint8_t PbBatteryManager::GetBatSoc(uint8_t ch)
{
		if(ch >= BATTERY_CHANNEL_MAX || !this->isInitOk) return 1;
		return batCh[ch].soc;
	
	  return 0;
}

uint8_t PbBatteryManager::GetBatSoh(uint8_t ch)
{
		if(ch >= BATTERY_CHANNEL_MAX || !this->isInitOk) return 0;
		return batCh[ch].soh;
	
	 
}

int32_t PbBatteryManager::GetBatCurrent(uint8_t ch)
{
		if(ch >= BATTERY_CHANNEL_MAX || !this->isInitOk) return 0;
		return batCh[ch].batCurrent;
}


uint16_t PbBatteryManager::GetBatRatedCap(uint8_t ch)
{
		if(ch >= BATTERY_CHANNEL_MAX || !this->isInitOk) return 0;
		return batCh[ch].ratedCapFixed;
}

uint16_t PbBatteryManager::GetBatActualCap(uint8_t ch)
{
		if(ch >= BATTERY_CHANNEL_MAX || !this->isInitOk) return 0;
		return batCh[ch].actualCap;
}


void PbBatteryManager::LoadBattPara(void)
{
	
		 
		tatolRaredCap = 0;
	 
	
		for(uint8_t i = 0; i < BATTERY_CHANNEL_MAX; i++)
		{
				int16_t soc = 10000, soh = 10000;  //单位为0.01%
				HardwareLoadSocSoh(i, &soc, &soh);
			
			
#ifdef TEST			
				     
			      soc = 5000;// 2000;//单位为0.01%
			
#endif			
			
			
			
			
			
				batCh[i].soc = soc;
				batCh[i].soh = soh;
			
         uint16_t capfix = 0;
			
				 HardwareLoadRatedCap(i, &capfix);
			 
			
#ifdef TEST			
				     
			      capfix = 500;//模拟一个500AH的电池容量
			
#endif
			
				 if(capfix <= BAT_CAP_MAX_VAL){
				 batCh[i].ratedCapFixed = capfix;
				 tatolRaredCap += capfix;
				 }
			
				 uint16_t actualCap = 0;
				 HardwareLoadActualCap(i, &actualCap);
				 
				 
				 
#ifdef TEST			
				     
			      actualCap = 500;//模拟一个500AH的电池容量,单位为1AH
			
#endif				 
				 
				 if(actualCap <= BAT_CAP_MAX_VAL)
					batCh[i].actualCap = actualCap;
			
		}
		
		 HardwareLoadCurLimitCoeff(&curLimitCoeff);
			
		
#ifdef TEST			
				     
			      curLimitCoeff = 10;//模拟0.1C的充电系数
			
#endif			
		
		 curLimitVal = curLimitCoeff * tatolRaredCap ;  //电池单位为 0.01A  即 5000 表示50.00A   (100AH)100 * (0.2)20 = 20A( 2000)=20 00
		
		 equalDalay = 100/curLimitCoeff * 3600 * 1000; //系数的倒数就是理论放电时长
		
		 HardwareLoadAutoEqualEn(&setAutoEqualEn);
		
		
#ifdef TEST			
				     
			      setAutoEqualEn = 1;//模拟均充使能
			
#endif		
		
}


void PbBatteryManager::SaveSocSoh(void)
{
	for(uint8_t i = 0; i < BATTERY_CHANNEL_MAX; i++)
	{
			HardwareSaveSocSoh(i, batCh[i].soc, batCh[i].soh);
	}
}


