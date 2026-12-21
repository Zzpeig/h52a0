#ifndef MENU_ACTIVE_H
#define MENU_ACTIVE_H

#include "gd32f4xx.h"
#include "./BSP/DISPLAY/display.h"
// 前向声明
//struct Display;
//typedef struct Display Display;

//struct Item;
//typedef struct Item Item;

#ifdef __cplusplus
extern "C" {
#endif

// ==================== DC/DC 和模块相关 ====================

/**
 * @brief DC/DC激活函数
 * @param _display 显示对象指针
 * @return 状态码
 */
uint8_t dcdcActiv(Display *_display);

/**
 * @brief 整流模块激活函数
 * @param _display 显示对象指针
 * @return 状态码
 */
uint8_t moduleActiv(Display *_display);

/**
 * @brief PV模块激活函数
 * @param _display 显示对象指针
 * @return 状态码
 */
uint8_t modulePVActiv(Display *_display);

/**
 * @brief 校准功能
 * @param _display 显示对象指针
 * @return 状态码
 */
uint8_t calibrationFunc(Display *_display);
uint8_t newCalibActive(Display *_display);   // 新校准菜单（硬件置零+单点增益）

/**
 * @brief 测试激活函数
 * @param _display 显示对象指针
 * @return 状态码
 */
uint8_t testActiv(Display *_display);

// ==================== 告警优先级设置 ====================

/**
 * @brief 设置告警优先级激活函数
 * @param _display 显示对象指针
 * @param targetItem 目标菜单项指针
 * @return 状态码
 */
uint8_t SetAlarmPrioActiv(Display *_display, Item** targetItem);

/**
 * @brief 包装器：设置交流告警优先级
 */
uint8_t wrapper_SetPrioACAlarm(Display *_display);

/**
 * @brief 包装器：设置直流告警优先级
 */
uint8_t wrapper_SetPrioDCAlarm(Display *_display);

/**
 * @brief 包装器：设置电池告警优先级
 */
uint8_t wrapper_SetPrioBatAlarm(Display *_display);

/**
 * @brief 包装器：设置模块告警优先级
 */
uint8_t wrapper_SetPrioModuleAlarm(Display *_display);

/**
 * @brief 包装器：设置监控项告警优先级
 */
uint8_t wrapper_SetPrioMonitorAlarm(Display *_display);

/**
 * @brief 包装器：设置开关状态告警优先级
 */
uint8_t wrapper_SetPrioSwitchAlarm(Display *_display);

// ==================== 实时告警显示 ====================

/**
 * @brief 显示实时告警
 * @param _display 显示对象指针
 * @param targetItem 目标菜单项指针
 * @return 状态码
 */
uint8_t ShowRealTimeAlarm(Display *_display, Item** targetItem);

/**
 * @brief 包装器：显示优先级1实时告警
 */
uint8_t wrapper_Prio1ShowRealTimeAlarm(Display *_display);

/**
 * @brief 包装器：显示优先级2实时告警
 */
uint8_t wrapper_Prio2ShowRealTimeAlarm(Display *_display);

/**
 * @brief 包装器：显示优先级3实时告警
 */
uint8_t wrapper_Prio3ShowRealTimeAlarm(Display *_display);

// ==================== 记录显示 ====================

/**
 * @brief 显示历史告警
 * @param _display 显示对象指针
 * @return 状态码
 */
uint8_t ShowHistoryAlarm(Display *_display);

uint8_t ShowParaOpLog(Display *_display);
uint8_t ShowUsbExportSelect(Display *_display);

uint8_t ShowRunLog(Display *_display);
uint8_t ShowEventLog(Display *_display);
uint8_t ShowBatTestLog(Display *_display);
uint8_t ShowSysInfo(Display *_display);
uint8_t SetRunMonPara(Display *_display);
uint8_t ShowMonVarSel(Display *_display);
uint8_t ShowEventVarSel(Display *_display);
uint8_t  Set4GActive(Display *_display);
uint8_t  SetSleepActive(Display *_display);
uint8_t  SetModuleLimitActive(Display *_display);
uint8_t  SetPeakShavingActive(Display *_display);
uint8_t  SetPeakSlotActive(Display *_display);
uint8_t  SetPeakDateActive(Display *_display);
uint8_t  SetPeakImportActive(Display *_display);
uint8_t  SetParafatImportActive(Display *_display);
uint8_t  SetPduImportActive(Display *_display);     // PDU params import from U-disk (pdu.bin)
uint8_t  SetRestoreDefaultActive(Display *_display); // 恢复默认值（擦除所有参数域，需重启生效）
uint8_t  acDistributionActiv(Display *_display);   // 交流配电数据显示
uint8_t  SetTimeActive(Display *_display);         // 时间设置（RTC读写）

// ==================== 铅酸电池参数设置 ====================

/**
 * @brief 设置电池参数菜单
 * @param _display 显示对象指针
 * @return 状态码
 */
uint8_t SetBattParaMenu(Display *_display);

/**
 * @brief 设置均充参数菜单
 * @param _display 显示对象指针
 * @return 状态码
 */
uint8_t SetEqualParaMenu(Display *_display);

/**
 * @brief 设置限流参数菜单
 * @param _display 显示对象指针
 * @return 状态码
 */
uint8_t SetLimitParaMenu(Display *_display);

uint8_t SetSocSohMenu(Display *_display);

// ==================== 告警阈值设置 ====================

/**
 * @brief 设置告警阈值菜单
 * @param _display 显示对象指针
 * @return 状态码
 */
uint8_t SetAlarmThdMenu(Display *_display);

/**
 * @brief 设置DI告警阈值菜单
 * @param _display 显示对象指针
 * @return 状态码
 */
uint8_t SetDiAlarmThdMenu(Display *_display);

// ==================== 干接点告警联动 ====================
uint8_t DryContactTypeActive(Display *_display);
uint8_t DryContactRuleActive(Display *_display);

// ==================== 掉电参数设置 ====================

/**
 * @brief 设置第一路掉电参数
 * @param _display 显示对象指针
 * @return 状态码
 */
uint8_t SetFirstDownActive(Display *_display);

/**
 * @brief 设置第二路掉电参数
 * @param _display 显示对象指针
 * @return 状态码
 */
uint8_t SetFirstSecondDownActive(Display *_display);

/**
 * @brief 设置第三路掉电参数
 */
uint8_t SetThirdDownActive(Display *_display);

/**
 * @brief 设置第四路掉电参数
 */
uint8_t SetFourthDownActive(Display *_display);

/**
 * @brief 设置第五路掉电参数
 */
uint8_t SetFifthDownActive(Display *_display);

// ==================== 扩展下电参数（定时/免责） ====================
uint8_t SetFirstExternDownActive(Display *_display);
uint8_t SetSecondExternDownActive(Display *_display);
uint8_t SetThirdExternDownActive(Display *_display);
uint8_t SetFourthExternDownActive(Display *_display);
uint8_t SetFifthExternDownActive(Display *_display);

// 记录清除（需管理员权限，由菜单进入层 KeyEnterGateCb 拦截）
uint8_t ClearWarnLogActiv(Display *_display);
uint8_t ClearRunLogActiv(Display *_display);
uint8_t ClearEventLogActiv(Display *_display);
uint8_t ClearParaOpLogActiv(Display *_display);

// 本机网络 / SNMP 账户设置页（2026-09-21 新增）
uint8_t SetNetSetActive(Display *_display);
uint8_t SetSnmpAcctActive(Display *_display);
uint8_t SetSnmpPwdActive(Display *_display);      // N15：SNMP 账户密码页（12 字符输入 + 两遍确认）
uint8_t SetSnmpCommActive(Display *_display);     // N16：SNMP v1/v2c 帐户设置页（团体字，明文单次输入）
uint8_t SetSnmpSetMenuActive(Display *_display);  // SNMP 设置主页（协议版本切换）
uint8_t SetBuzzerActive(Display *_display);       // 蜂鸣器设置（告警蜂鸣使能）


#ifdef __cplusplus
}
#endif

#endif // MENU_ACTIVE_H