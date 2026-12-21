#ifndef ALARM_CONFIG_H
#define ALARM_CONFIG_H

#include "gd32f4xx.h"
#include "./BSP/alarmType.h"



#define SHOW_DELAY 360



extern uint16_t ShowScreenDelay;

// 蜂鸣器使能开关：0=禁止告警蜂鸣，1=允许告警蜂鸣（默认1，掉电保存于BUZZER_ENABLE）
extern volatile uint8_t gBuzzerEnable;

/* 环境湿度（0.01%RH）。本工程无湿度传感器，该值为系统占位常量，
   被 AlarmConfig.cpp 的湿度上限/下限判据引用；SNMP psEnvhum 亦读此值，
   保证"告警判据"与"NMS 显示"同源（修复前 SNMP 侧硬编码 9000，与本值不一致）。 */
extern int16_t EnvHumidity;

extern Bitmap  AcVoltAlarmTriggerBitmap;
extern Bitmap  BaseAlarmTriggerBitmap;
extern Bitmap  DoAlarmTriggerBitmap;
extern Bitmap  DisableBaseAlarmBitmap;

// === 新增 ===
extern Bitmap  RecAlarmTriggerBitmap;      // 整流模块告警位图
extern Bitmap  PvAlarmTriggerBitmap;       // 光伏模块告警位图
extern Bitmap  DisableRecAlarmBitmap;      // 整流告警禁用位图
extern Bitmap  DisablePvAlarmBitmap;       // 光伏告警禁用位图

// ==================== 干接点告警联动 ====================
typedef enum {
    ALARM_NODE_AC   = 0,
    ALARM_NODE_BASE = 1,
    ALARM_NODE_DI   = 2,
    ALARM_NODE_DO   = 3,
    ALARM_NODE_REC  = 4,
    ALARM_NODE_PV   = 5
} AlarmNodeType;

typedef struct {
    uint8_t enable;  // 0=禁用 1=启用
    uint8_t node;    // AlarmNodeType
    uint8_t index;   // 节点内告警下标
    uint8_t doCh;    // 目标干接点通道 5..9（对应干接点1~5）
} AlarmDoLink_t;

extern AlarmDoLink_t gDryContactRule[16];
extern uint8_t       gDryContactLevel[5];   // 0=常态低(触发高) 1=常态高(触发低)

extern uint8_t DiSecondType[10];

// 运行联动接口
bool IsAlarmTriggered(uint8_t node, uint8_t index);
void UpdateAlarmDoLink(void);



extern AlarmThdWithDiff_t acOverVoltThd   ;      // 交流过压阀值
extern AlarmThdWithDiff_t acUnderVoltThd  ;     // 交流欠压阀值
extern AlarmThdWithDiff_t dcOverVoltThd   ;      // 直流过压阀值
extern AlarmThdWithDiff_t dcUnderVoltThd  ;     // 直流欠压阀值
extern AlarmThdWithDiff_t acOverFrqThd    ;        // 交流过频阀值
extern AlarmThdWithDiff_t acUnderFrqThd   ;       // 交流欠频阀值
extern AlarmThdWithDiff_t OverTempThd     ;         // 过温阀值
extern AlarmThdWithDiff_t UnderTempThd    ;        // 欠温阀值
extern AlarmThdWithDiff_t OverHumiThd     ;         // 过湿阀值
extern AlarmThdWithDiff_t UnderHumiThd    ;        // 欠湿阀值
extern AlarmThdWithDiff_t OverInPutCurThd  ;    //输入过流阀值
extern AlarmThdWithDiff_t OverOutPutCurThd ; //输出过流阀值














#ifdef __cplusplus
extern "C" {
#endif
	
	
	
	
	

// ==================== 告警配置初始化 ====================
/**
 * @brief 从Flash加载告警参数
 */
void LoadAlarmParaFromFlash(void);

/**
 * @brief 初始化告警配置（注册所有告警节点）
 */
void AlarmConfig(void);

/**
 * @brief 交流在线检测（控制告警使能）
 */
void AcOnLineDelect(void);

// ==================== DI告警检测 ====================
/**
 * @brief 检查指定类型的DI告警是否触发
 * @param alarm_type 告警类型
 * @return true=已触发, false=未触发
 */
bool CheckDiAlarm(uint8_t alarm_type);

/**
 * @brief 统计指定类型的DI告警通道数量
 * @param alarm_type 告警类型
 * @return 该类型的DI通道数量
 */
uint8_t GetDiAlarmTypeCount(uint8_t alarm_type);

/**
 * @brief 检查指定类型的第n路DI告警是否触发
 * @param alarm_type 告警类型
 * @param n 第n路（从1开始）
 * @return true=已触发, false=未触发/越界
 */
bool CheckDiAlarmByTypeN(uint8_t alarm_type, uint8_t n);


bool GetAlarmPara(AlarmParaIdx paraIdx, uint16_t& val, uint8_t ch = 0);

bool SetAlarmPara(AlarmParaIdx paraIdx, uint16_t val, uint8_t ch = 0);


// ==================== LED和蜂鸣器控制 ====================
/**
 * @brief 告警LED显示控制（供外部C代码调用）
 */
extern "C" void AlarmShowLed(void);

#ifdef __cplusplus
}
#endif



#endif // ALARM_CONFIG_H