#include "PowerDownManager.h"
#include "../BSP/alarmType.h"   /* P2 God 头拆分：AC_STOP/AC_ON（原经 God 头传递获得） */
#include "./BSP/PARAFAT/Cparafat.h"

// 电源状态宏定义：外部可根据此状态执行控制
#define POWER_STATUS_OFF      0    // 下电
#define POWER_STATUS_ON       1    // 上电
#define POWER_STATUS_HOLD     3    // 不动作（保持当前状态）

// ===================== MultiTimer =====================
/**
 * @brief  构造函数：初始化定时器状态
 * @note   默认上电状态，无定时任务
 */
MultiTimer::MultiTimer()
    : current_state_(), has_schedule_()
{
    for (uint8_t i = 0; i < MAX_CHANNELS; i++) {
        current_state_[i] = true;
        has_schedule_[i] = false;
    }
}

/**
 * @brief  添加定时/免责时间段（指定通道 0/1）
 * @param  channel  通道索引（0 或 1）
 * @param  schedule 定时时间段结构体
 * @return 配置成功返回true，时间非法或通道越界返回false
 */
bool MultiTimer::addSchedule(uint8_t channel, PowerDownSchedule schedule)
{
    if (channel >= MAX_CHANNELS)
        return false;

    // 时间合法性校验（0-23小时，0-59分钟）
    if (!isValidTime(schedule.hour, schedule.minute))
        return false;

    schedule_[channel] = schedule;
    has_schedule_[channel] = true;
    return true;
}

/**
 * @brief  判断 enableMask 指定的任一已使能通道是否处于其时间段内
 * @param  enableMask 使能位掩码（bit i 对应通道 i）
 * @return true=有任一已使能通道生效（处于时间段内）
 */
bool MultiTimer::isWithinAnyEnabled(uint8_t enableMask) const
{
    for (uint8_t i = 0; i < MAX_CHANNELS; i++) {
        if ((enableMask & (1u << i)) && has_schedule_[i]) {
            TimePeriod activePeriod(schedule_[i].hour, schedule_[i].minute, schedule_[i].duration);
            bool within;
            if (!activePeriod.isCrossDay()) {
                within = (currentTotal_cache_ >= activePeriod.startMinute &&
                          currentTotal_cache_ < activePeriod.endMinute);
            } else {
                within = (currentTotal_cache_ >= activePeriod.startMinute ||
                          currentTotal_cache_ < activePeriod.endMinute);
            }
            if (within)
                return true;
        }
    }
    return false;
}

/**
 * @brief  执行定时逻辑判断（每个控制周期调用一次）
 * @param  currentTotal 当前时间总分钟数
 */
void MultiTimer::execute(uint16_t currentTotal)
{
    currentTotal_cache_ = currentTotal;
    // 逐通道计算状态：处于时间段内 → 下电；不在 → 上电
    for (uint8_t i = 0; i < MAX_CHANNELS; i++) {
        if (!has_schedule_[i]) {
            current_state_[i] = true;
            continue;
        }
        TimePeriod activePeriod(schedule_[i].hour, schedule_[i].minute, schedule_[i].duration);
        bool within;
        if (!activePeriod.isCrossDay()) {
            within = (currentTotal >= activePeriod.startMinute &&
                      currentTotal < activePeriod.endMinute);
        } else {
            within = (currentTotal >= activePeriod.startMinute ||
                      currentTotal < activePeriod.endMinute);
        }
        current_state_[i] = !within;
    }
}

/**
 * @brief  时间合法性判断
 */
bool MultiTimer::isValidTime(unsigned char hour, unsigned char minute) const
{
    return (hour < 24) && (minute < 60);
}

// ===================== PowerDownManager =====================
/**
 * @brief  主类构造函数
 * @note   初始化所有参数、阈值、标志
 * @note   默认状态：不动作(POWER_STATUS_HOLD)
 */
PowerDownManager::PowerDownManager()
{
    currentMode_ = POWER_DOWN_NO;               // 默认无工作模式
    currentAlarm_ = ALARM_NONE;     // 默认无告警
    PowerDown_flag = POWER_STATUS_HOLD;  // 初始状态：不动作

    // 电压上下电阈值（默认值）
    powerDownVoltage_ = 4600;
    powerUpVoltage_   = 5000;

    // 时间下电默认延时（分钟）
    timingDelay = 360;

    // 电量/容量默认阈值
    batteryThreshold_ = 5;
    Capacity_threshold = 15;

    // 计数变量初始化
    battery_dischargedAmount = 0;
    battery_start = 0;
    battery_start_ready = 0;
    Timer_start_ready = 0;
    DelayCount = DelayTime;

    // 指针安全初始化
    config_ = NULL;
    batteryLevel_ = NULL;
    capacity_ = NULL;
    lastmode =0xFF;
    // 所有下电子模式默认：上电状态
    for (uint8_t i = 0; i < 6; i++)
        PowerDown_flag_g[i] = UP_ELECTRIC;
				
		isFirstJudgeDone = false;  // 刚开机：还没做过任何有效判断
		setTimingEn = 0;           // 定时/免责使能位初始全关，由 LoadDoDownParamFromFlash/SetDoDownPara 设置
		channelAuth_ = 2;          // 通道默认授权稳定态(正常操作DO)
		}

/**
 * @brief  外部配置接口：传入系统实时数据指针
 * @param  config 包含电压、时间、市电状态的指针结构体
 */
void PowerDownManager::PowerDownManager_config(PowerDownConfig *config)
{
    config_ = config;
}

void PowerDownManager::SetChannelAuth(uint8_t en)
{
    channelAuth_ = (en != 0) ? 1 : 0;   // 1=授权 / 0=非授权
}

/**
 * @brief  设置当前工作模式
 * @param  st_downMode 模式组合（主模式+定时+免责）
 */
void PowerDownManager::setMode(uint8_t st_downMode)
{
    currentMode_ = st_downMode;
}

/**
 * @brief  设置电压上下电阈值
 */


void PowerDownManager::setVoltageDown(uint16_t powerDownVoltage)
{
	   powerDownVoltage_ = powerDownVoltage;
}

void PowerDownManager::setVoltageUp(uint16_t powerUpVoltage)
{
	  powerUpVoltage_   = powerUpVoltage;
}




/**
 * @brief  设置时间下电延时（分钟）
 */
void PowerDownManager::setTimeDelay(uint16_t timingdelay)
{
    timingDelay = timingdelay;
}

/**
 * @brief  设置电量下电阈值
 * @param  threshold 放电量阈值
 * @param  batteryLevel 实时电量指针
 */
void PowerDownManager::setBatteryThreshold(uint16_t threshold, uint16_t *batteryLevel)
{
    batteryThreshold_ = threshold;
	  if(batteryLevel!=NULL)
    batteryLevel_ = batteryLevel;
}

/**
 * @brief  设置容量下电阈值
 */
void PowerDownManager::setCapacityThreshold(uint8_t threshold, uint8_t *capacity)
{
    Capacity_threshold = threshold;
	 if(capacity!=NULL)
    capacity_ = capacity;
}

/**
 * @brief  添加定时下电时间段（指定通道 0~4，当前仅用 0/1）
 */
bool PowerDownManager::addTimerSchedule(uint8_t channel, PowerDownSchedule Schedule)
{
    return timer_manager_.addSchedule(channel, Schedule);
}

/**
 * @brief  添加免责下电时间段（指定通道 0~4，当前仅用 0/1）
 */
bool PowerDownManager::addDisclaimerSchedule(uint8_t channel, PowerDownSchedule Schedule)
{
    return disclaimer_manager_.addSchedule(channel, Schedule);
}

/**
 * @brief  设置定时/免责通道使能位，写入 setTimingEn
 * @param  channel     通道索引（0~4，当前仅用 0/1）
 * @param  isDisclaimer true=免责通道（写入高8位），false=定时通道（写入低8位）
 * @param  enable      使能/禁用
 */
void PowerDownManager::setScheduleEnable(uint8_t channel, bool isDisclaimer, bool enable)
{
    if (channel >= MultiTimer::MAX_CHANNELS)
        return;
    uint8_t bit = isDisclaimer ? (uint8_t)(8u + channel) : channel;
    if (enable)
        setTimingEn |= (uint16_t)(1u << bit);
    else
        setTimingEn &= (uint16_t)~(uint16_t)(1u << bit);
}

/**
 * @brief  设置定时免责使能
 */
void PowerDownManager::setTimingEnable(uint8_t en, uint8_t ch)
{






}







/**
 * @brief  统一计算总电源状态
 * @rule   任意子模式下电 → 总下电
 *         所有子模式上电 → 总上电
 */
void PowerDownManager::updatePowerStatus()
{
    
	
	 // 1. 无下模式 → 永远不动作
    if((currentMode_ & 0x0F) == POWER_DOWN_NO)
    {
        PowerDown_flag = POWER_STATUS_HOLD;
        return;
    }

    // ==========================================
    // 核心：未完成自动判断逻辑 → 只看免责与定时
    // ==========================================
    if (!isFirstJudgeDone)
    {
				// 只有 定时+免责 都为上电 → 输出上电
				// 否则 → 输出下电
//				PowerDown_flag = ((PowerDown_flag_g[POWER_DOWN_TIMER] == UP_ELECTRIC)&&
//												 (PowerDown_flag_g[POWER_DOWN_DISCLAIMER]==UP_ELECTRIC)) 
//												 ? POWER_STATUS_ON : POWER_STATUS_OFF;
			
			  PowerDown_flag = POWER_STATUS_HOLD;
        return;
    }
	
	
	
	  // 默认上电
    PowerDown_flag = POWER_STATUS_ON;

    // 遍历所有6种模式
    for (uint8_t i = 0; i < 6; i++)
    {
        if (PowerDown_flag_g[i] == DOWN_ELECTRIC)
        {
            PowerDown_flag = POWER_STATUS_OFF;
            break;
        }
    }
		isFirstJudgeDone = false ;
}




/**
 * @brief  主执行函数（外部必须周期性调用）
 * @note   执行所有下电逻辑，最终输出PowerDown_flag
 */
void PowerDownManager::executePowerDown()
{  
    
	  // 未配置数据指针 → 不运行
	  if (config_ == NULL) {
	      DelayCount = 0;          // 无配置清空延时计数
	      return;
	  }

	  // 通道未授权 → 强制输出下电状态(不执行任何下电逻辑)
	  if (channelAuth_ == 0) {
	      PowerDown_flag = POWER_STATUS_OFF;
	      return;
	  }
    else if (channelAuth_ == 1) {
	      PowerDown_flag = POWER_STATUS_ON;
			  channelAuth_ = 2;//切到授权稳定态
	      return;
	  }
		
		
    // 获取当前工作模式（低4位）
    uint8_t currmode = currentMode_ & 0x0F;
		
		
	
    // ==============================================
    //  禁止下电 → 直接清空延时并返回
    // ==============================================
    if (currmode == POWER_DOWN_NO) {
  
        battery_start_ready = 0;
        Timer_start_ready   = 0;
        return;
    }
		
		
		//=================================================
		// 检查当前模式是与上一次模式的一致性，判定模式是不切换
		//=================================================
		
		if( lastmode !=currmode ){//当工作模式发生切换时，重启所有标志及计数
			 DelayCount = DelayTime;    //清除延时计数
			 battery_start_ready = 0;  // 清除电池模式进入标志
			 Timer_start_ready = 0;    // 清除时间模式进入标志
			
			 lastmode =currmode;          //更新上一次模式
			
			
		// ============================
    // 切换模式 → 清空所有旧的下电状态
    // 否则新模式无法正常控制输出
    // ============================
			 for(uint8_t i=0;i<6;i++){    //将所有输出恢复为上电状态
				  PowerDown_flag_g[i] = UP_ELECTRIC;
			 }

		}
    
		


    // ==============================================
    // 当前时间换算：小时 + 分钟 → 总分钟数
    // ==============================================
    currentTotal = config_->hour[0] * 60 + config_->minute[0];

    // ==============================================
    // 执行对应下电模式
    // ==============================================
    switch (currmode)
    {
        case POWER_DOWN_VOLTAGE:
           
            voltagePowerDown();
            break;

        case POWER_DOWN_TIME:
           
            timePowerDown();
            break;

        case POWER_DOWN_BATTERY:
           
            batteryPowerDown();
            break;

        case POWER_DOWN_CAPACITY:
         
            CapacityPowerDown();
            break;

        case POWER_DOWN_MANUAL_DOWN:
           
            manualPowerDown();
            return;
				
				case POWER_DOWN_MANUAL_UP:
           
            manualPowerUp();
            return;

        default:
            break;
    }

    // ==============================================
    // 定时下电：setTimingEn 低8位逐通道使能（bit i = 第 i 个定时通道）
    // ==============================================
    if (setTimingEn & 0x00FF) {
        timerPowerDown((uint8_t)(setTimingEn & 0x00FF));
    } else {
        PowerDown_flag_g[POWER_DOWN_TIMER] = UP_ELECTRIC;
    }

    // ==============================================
    // 免责下电：setTimingEn 高8位逐通道使能（bit(8+i) = 第 i 个免责通道）
    // ==============================================
    if (setTimingEn & 0xFF00) {
        disclaimerPowerDown((uint8_t)((setTimingEn >> 8) & 0x00FF));
    } else {
        PowerDown_flag_g[POWER_DOWN_DISCLAIMER] = UP_ELECTRIC;
    }

    // ==============================================
    // 最终输出总下电状态
    // ==============================================
    updatePowerStatus();
}

/**
 * @brief  手动下电接口
 */
void PowerDownManager::manualPowerDown()
{
    PowerDown_flag = POWER_STATUS_OFF;//不操作，交由外部处理
	  
}

void PowerDownManager::manualPowerUp()
{
    PowerDown_flag = POWER_STATUS_ON;//不操作，交由外部处理
	
}



/**
 * @brief  电压下电逻辑
 */
void PowerDownManager::voltagePowerDown()
{
    // 电压 ≤ 下电阈值 → 延迟后下电
    if ((*config_->voltage <= powerDownVoltage_)&&(PowerDown_flag_g[POWER_DOWN_VOLTAGE]==1))
    {
			  if(DelayCount==0){DelayCount=DelayTime;}
			 
        if (DelayCount > 0) DelayCount--;
        if (DelayCount == 1)
        {
            PowerDown_flag_g[POWER_DOWN_VOLTAGE] = DOWN_ELECTRIC;
            setAlarm(ALARM_LOW_VOLTAGE);
           
					
        }
    }
    // 电压 ≥ 上电阈值 → 延迟后上电
    else if ((*config_->voltage >= powerUpVoltage_)&&(PowerDown_flag_g[POWER_DOWN_VOLTAGE]==0))
    {
			   if(DelayCount==0){DelayCount=DelayTime;}
			
        if (DelayCount > 0) DelayCount--;
        if (DelayCount == 1)
        {
            PowerDown_flag_g[POWER_DOWN_VOLTAGE] = UP_ELECTRIC;
            setAlarm(ALARM_NONE);
            
        }
    }
}

/**
 * @brief  时间下电逻辑（停电后延时下电）
 */
void PowerDownManager::timePowerDown()
{
    // 市电停电 → 开始倒计时
    if (*config_->acPowerStatusFlag == AC_STOP)
    {
        if (Timer_start_ready == 0)
        {
            stopTimeCount = timingDelay*60;
            Timer_start_ready = 1;
        }
        if (stopTimeCount > 0) stopTimeCount--;

        // 计时到 → 下电
        if (stopTimeCount == 1)
        {
            PowerDown_flag_g[POWER_DOWN_TIME] = DOWN_ELECTRIC;
            setAlarm(ALARM_TIMEOUT);
        }
    }
    // 市电恢复 → 复位计时，保持上电
    else
    {
        Timer_start_ready = 0;
        stopTimeCount = timingDelay;
        PowerDown_flag_g[POWER_DOWN_TIME] = UP_ELECTRIC;
        setAlarm(ALARM_NONE);
    }
}

/**
 * @brief  电量下电逻辑（放电量达到阈值）
 */
void PowerDownManager::batteryPowerDown()
{
    if (batteryLevel_ == NULL) return;

    if (*config_->acPowerStatusFlag == AC_STOP)
    {
        // 首次进入：记录起始电量
        if (battery_start_ready == 0)
        {
            battery_start = *batteryLevel_;
            battery_start_ready = 1;
            battery_dischargedAmount = 0;
        }

        // 计算已放电量
        int32_t diff = (int32_t)battery_start - *batteryLevel_;
        if (diff > 0) battery_dischargedAmount = diff;

        // 达到阈值 → 延迟下电
        if (battery_dischargedAmount >= batteryThreshold_)
        {
            if (DelayCount > 0) DelayCount--;
            if (DelayCount == 1)
            {
                PowerDown_flag_g[POWER_DOWN_BATTERY] = DOWN_ELECTRIC;
                setAlarm(ALARM_LOW_BATTERY);
                
            }
        }
    }
    // 市电恢复 → 复位电量统计
    else
    {
        battery_start_ready = 0;
        battery_dischargedAmount = 0;
        PowerDown_flag_g[POWER_DOWN_BATTERY] = UP_ELECTRIC;
        setAlarm(ALARM_NONE);
    }
}

/**
 * @brief  容量下电逻辑
 */
void PowerDownManager::CapacityPowerDown()
{
    if (capacity_ == NULL) return;

    if (*config_->acPowerStatusFlag == AC_STOP)
    {
        // 容量低于阈值 → 下电
        if (*capacity_ <= Capacity_threshold)
        {
            if (DelayCount > 0) DelayCount--;
            if (DelayCount == 1)
            {
                PowerDown_flag_g[POWER_DOWN_CAPACITY] = DOWN_ELECTRIC;
                setAlarm(ALARM_LOW_CAPACITY);
               
            }
        }
    }
    else
    {
        PowerDown_flag_g[POWER_DOWN_CAPACITY] = UP_ELECTRIC;
        setAlarm(ALARM_NONE);
    }
}

/**
 * @brief  定时下电逻辑（timerMask：低8位使能位，bit i 对应第 i 个定时通道）
 */
void PowerDownManager::timerPowerDown(uint8_t timerMask)
{
    timer_manager_.execute(currentTotal);
    // 任一已使能通道处于时间段内 → 下电
    bool down = timer_manager_.isWithinAnyEnabled(timerMask);
    PowerDown_flag_g[POWER_DOWN_TIMER] = down ? DOWN_ELECTRIC : UP_ELECTRIC;
    isFirstJudgeDone = true;
}

/**
 * @brief  免责下电逻辑（仅停电时生效）
 * @param  discMask 高8位使能位映射（bit i 对应第 i 个免责通道）
 * @note  免责语义：免责时间段内若市电停电，则豁免供电、允许下电；
 *        市电正常或不在免责时间段，则保持供电。
 */
void PowerDownManager::disclaimerPowerDown(uint8_t discMask)
{
    // 市电正常 → 免责不生效
    if (*config_->acPowerStatusFlag == AC_ON)
    {
        PowerDown_flag_g[POWER_DOWN_DISCLAIMER] = UP_ELECTRIC;
        return;
    }

    // 执行定时判断
    disclaimer_manager_.execute(currentTotal);
    bool within = disclaimer_manager_.isWithinAnyEnabled(discMask);
    // 既有行为：时间段内 → 下电（within=true → DOWN）
    PowerDown_flag_g[POWER_DOWN_DISCLAIMER] = within ? DOWN_ELECTRIC : UP_ELECTRIC;
    isFirstJudgeDone = true;
}

/**
 * @brief  设置内部告警状态
 */
void PowerDownManager::setAlarm(AlarmFlag flag)
{
    currentAlarm_ = flag;
	  isFirstJudgeDone = true;
}

/**
 * @brief  获取当前告警类型（外部接口）
 */
AlarmFlag PowerDownManager::GetAlarm()
{
    return currentAlarm_;
}

/**
 * @brief  获取最终电源状态（核心外部接口）
 * @return 0:下电 1:上电 3:不动作
 */
uint8_t PowerDownManager::GetPowerDownStatus()
{
    return PowerDown_flag;
}