#ifndef POWERDOWNMANAGER_H
#define POWERDOWNMANAGER_H

#include <string>
#include <stdint.h>
#include "gd32f4xx.h"

#define DelayTime 10    // 来市电后延迟计数
#define MAX_TOTAL_MINUTE 1440  // 一天总分钟


 enum DoDownParaIdx {
    DO_NO_ID = 0,                // 无效ID

    // 通道1 下电参数（32位：高16位/低16位）
    SET_CH1_DOWN_VOLT,            // 下电电压
    SET_CH1_DOWN_RECOVER_V,       // 下电恢复电压
    SET_CH1_DOWN_ENERGY,          // 下电电量
    SET_CH1_DOWN_CAPACITY,        // 下电容量
    SET_CH1_DOWN_TIMMING1,        // 设置定时1
    SET_CH1_DOWN_TIMMING2,        // 设置定时2
    SET_CH1_DOWN_DISCLAIMER1,     // 设置免责1
    SET_CH1_DOWN_DISCLAIMER2,     // 设置免责2
	  SET_CH1_DOWN_MODE,            // 下电模式
    SET_CH1_DOWN_TIME_DELAY,      // 下电时间

    // 通道2 下电参数（32位：高16位/低16位）
    SET_CH2_DOWN_VOLT,           //下电电压
    SET_CH2_DOWN_RECOVER_V,      //下电恢复电压
    SET_CH2_DOWN_ENERGY,         //下电电量
    SET_CH2_DOWN_CAPACITY,       //下电容量
    SET_CH2_DOWN_TIMMING1,       //置定时1
    SET_CH2_DOWN_TIMMING2,       //设置定时2
    SET_CH2_DOWN_DISCLAIMER1,    //设置免责1
    SET_CH2_DOWN_DISCLAIMER2,    //设置免责2
		SET_CH2_DOWN_MODE,           //下电模式
    SET_CH2_DOWN_TIME_DELAY,     //下电时间

    // 通道3 下电参数（32位：高16位/低16位）
    SET_CH3_DOWN_VOLT,           // 下电电压
    SET_CH3_DOWN_RECOVER_V,      // 下电恢复电压
    SET_CH3_DOWN_ENERGY,         // 下电电量
    SET_CH3_DOWN_CAPACITY,       // 下电容量
    SET_CH3_DOWN_TIMMING1,       // 设置定时1
    SET_CH3_DOWN_TIMMING2,       // 设置定时2
    SET_CH3_DOWN_DISCLAIMER1,    // 设置免责1
    SET_CH3_DOWN_DISCLAIMER2,    // 设置免责2
    SET_CH3_DOWN_MODE,           // 下电模式
    SET_CH3_DOWN_TIME_DELAY,     // 下电时间

    // 通道4 下电参数（32位：高16位/低16位）
    SET_CH4_DOWN_VOLT,           // 下电电压
    SET_CH4_DOWN_RECOVER_V,      // 下电恢复电压
    SET_CH4_DOWN_ENERGY,         // 下电电量
    SET_CH4_DOWN_CAPACITY,       // 下电容量
    SET_CH4_DOWN_TIMMING1,       // 设置定时1
    SET_CH4_DOWN_TIMMING2,       // 设置定时2
    SET_CH4_DOWN_DISCLAIMER1,    // 设置免责1
    SET_CH4_DOWN_DISCLAIMER2,    // 设置免责2
    SET_CH4_DOWN_MODE,           // 下电模式
    SET_CH4_DOWN_TIME_DELAY,     // 下电时间

    // 通道5 下电参数（32位：高16位/低16位）
    SET_CH5_DOWN_VOLT,           // 下电电压
    SET_CH5_DOWN_RECOVER_V,      // 下电恢复电压
    SET_CH5_DOWN_ENERGY,         // 下电电量
    SET_CH5_DOWN_CAPACITY,       // 下电容量
    SET_CH5_DOWN_TIMMING1,       // 设置定时1
    SET_CH5_DOWN_TIMMING2,       // 设置定时2
    SET_CH5_DOWN_DISCLAIMER1,    // 设置免责1
    SET_CH5_DOWN_DISCLAIMER2,    // 设置免责2
    SET_CH5_DOWN_MODE,           // 下电模式
    SET_CH5_DOWN_TIME_DELAY,     // 下电时间
} ;





enum DownStatus
{
	
	   DOWN_ELECTRIC=0,
	   UP_ELECTRIC
	
};


// 告警标志枚举
enum AlarmFlag
{
  ALARM_NONE = 0,
  ALARM_LOW_VOLTAGE,
  ALARM_LOW_BATTERY,
  ALARM_LOW_CAPACITY,
  ALARM_TIMEOUT
};

// 下电模式枚举
enum PowerDownMode
{
	
  POWER_DOWN_VOLTAGE = 0,         //电压下电模式
  POWER_DOWN_TIME,            //时间下电模式
  POWER_DOWN_BATTERY,         //
  POWER_DOWN_CAPACITY,
  POWER_DOWN_TIMER,
	POWER_DOWN_DISCLAIMER,  //负责下电模式
	POWER_DOWN_MANUAL_DOWN,
	POWER_DOWN_MANUAL_UP,
	POWER_DOWN_NO //  无下电模式
};

// 配置结构体
typedef struct PDConfig
{
  uint16_t *voltage;
  uint8_t  *hour;
  uint8_t  *minute;
  uint8_t  *acPowerStatusFlag; // 市电停电标志 1=停电 0=正常
} PowerDownConfig;

// 定时/免责时间段
struct PowerDownSchedule
{
	uint8_t en;
  uint8_t hour;
  uint8_t minute;
  uint16_t duration;
};

// ===================================================================
// 定时/免责参数 32 位打包格式 —— 全工程唯一真源 (Single Source of Truth)
//   bit31-24 : en       使能 (1 字节)
//   bit21-11 : startMin 起始分钟 (11 位, 0~2047)
//   bit10-0  : duration 持续分钟 (11 位, 0~2047)
// 任何读写该格式的代码都必须经 PackSchedule / UnpackSchedule，禁止散写魔法数字。
// ===================================================================
#define SCH_EN_SHIFT   24u
#define SCH_MIN_SHIFT  11u
#define SCH_MIN_MASK   0x7FFu

static inline uint32_t PackSchedule(uint8_t en, uint16_t startMin, uint16_t durMin)
{
    return ((uint32_t)(en & 0xFFu)        << SCH_EN_SHIFT)
         | ((uint32_t)(startMin & SCH_MIN_MASK) << SCH_MIN_SHIFT)
         |  ((uint32_t)(durMin   & SCH_MIN_MASK));
}

static inline void UnpackSchedule(uint32_t val, uint8_t *en, uint16_t *startMin, uint16_t *durMin)
{
    if (en)       *en       = (uint8_t)((val >> SCH_EN_SHIFT)  & 0xFFu);
    if (startMin) *startMin = (uint16_t)((val >> SCH_MIN_SHIFT) & SCH_MIN_MASK);
    if (durMin)   *durMin   = (uint16_t)(val & SCH_MIN_MASK);
}

// 单定时器管理（容量扩到 5 通道预留：当前仅用 0/1，2~4 空闲）
// 使能位映射：定时通道→低5位 (bit i = 第 i 个定时通道, i=0..4)
//            免责通道→高5位 (bit(8+i) = 第 i 个免责通道, i=0..4)
class MultiTimer
{
public:
  static const uint8_t MAX_CHANNELS = 5;

  MultiTimer();
  bool addSchedule(uint8_t channel, PowerDownSchedule schedule);
  // 返回 true 表示：在 enableMask 指定的任一已使能通道的时间段内
  bool isWithinAnyEnabled(uint8_t enableMask) const;
  void execute(uint16_t currentTotal);

private:
  struct TimePeriod
  {
    uint16_t startMinute;
    uint16_t duration;
    uint16_t endMinute;

    TimePeriod(uint8_t hour, uint8_t minute, uint16_t dur)
        : startMinute(hour * 60 + minute),
          duration(dur),
          endMinute((startMinute + dur) % MAX_TOTAL_MINUTE) {}

    bool isCrossDay() const { return (startMinute + duration) >= MAX_TOTAL_MINUTE; }
  };

  bool current_state_[MAX_CHANNELS];
  PowerDownSchedule schedule_[MAX_CHANNELS];
  bool has_schedule_[MAX_CHANNELS];
  uint16_t currentTotal_cache_;
  bool isValidTime(unsigned char hour, unsigned char minute) const;
};

// 主下电管理类
class PowerDownManager
{
public:
  PowerDownManager();
  void PowerDownManager_config(PowerDownConfig *config);
  void SetChannelAuth(uint8_t en);  // 设置本实例通道授权(1=授权/0=非授权),未授权强制下电
 // void initGpio(uint32_t gpio_periph, uint32_t pin);
  void setMode(uint8_t st_downMode);
  void setTimingEnable(uint8_t en, uint8_t ch);
 // void setVoltageThresholds(uint16_t powerDownVoltage, uint16_t powerUpVoltage);
  void setVoltageDown(uint16_t powerDownVoltage);
  void setVoltageUp(uint16_t powerUpVoltage);
  void setTimeDelay(uint16_t timingdelay);
  void setBatteryThreshold(uint16_t threshold,uint16_t *batteryLevel);
  void setCapacityThreshold(uint8_t threshold,uint8_t *capacity);
  bool addTimerSchedule(uint8_t channel, PowerDownSchedule Schedule);
  bool addDisclaimerSchedule(uint8_t channel, PowerDownSchedule Schedule);
  void executePowerDown();

  // 设置定时/免责通道使能位（写入 setTimingEn）
  // 定时通道：低8位，bit(channel) 对应第 channel 个定时通道 (channel 0~4)
  // 免责通道：高8位，bit(8+channel) 对应第 channel 个免责通道 (channel 0~4)
  void setScheduleEnable(uint8_t channel, bool isDisclaimer, bool enable);

  AlarmFlag currentAlarm_;
  AlarmFlag GetAlarm();
  uint8_t GetPowerDownStatus();

private:
  void voltagePowerDown();
  void timePowerDown();
  void batteryPowerDown();
  void CapacityPowerDown();
  void timerPowerDown(uint8_t timerMask);
  void disclaimerPowerDown(uint8_t discMask);
  void manualPowerDown();
  void manualPowerUp();
  void setAlarm(AlarmFlag flag);

  void updatePowerStatus();  // 统一更新下电状态

  uint8_t PowerDown_flag_g[6];  // 各模式下电状态
  PowerDownConfig *config_;
  MultiTimer timer_manager_;
  MultiTimer disclaimer_manager_;

  uint16_t currentTotal;
  uint16_t stopTimeCount;
  uint8_t  battery_start_ready;
  uint8_t  Timer_start_ready;
  uint8_t  currentMode_;
  
  uint16_t DelayCount;
  uint8_t  PowerDown_flag;

  uint32_t gpio_port_;
  uint32_t gpio_pin_;
  uint16_t powerDownVoltage_;
  uint16_t powerUpVoltage_;
  uint16_t timingDelay;

  uint16_t *batteryLevel_;
  uint16_t batteryThreshold_;
  uint16_t battery_start;
  uint16_t battery_dischargedAmount;
  uint16_t setTimingEn;
  uint8_t lastmode;
  uint8_t  *capacity_;
  uint8_t  Capacity_threshold;
	bool isFirstJudgeDone;  // 新增：是否完成第一次有效判定（true=已完成）
  uint8_t channelAuth_;    // 通道授权三态：0=非授权(强制分闸/下电),1=授权动作态(强制合闸后转2),2=授权稳定态(走正常分合闸逻辑);默认2
};



#endif