#ifndef MENULTEM_H
#define MENULTEM_H
#include "gd32f4xx.h"
#include "./BSP/DISPLAY/display.h"
/* 2026-09-29 P0 解耦：不再包含 MenuActive.h（本头文件所有声明自含，
   原包含构成 MenuActive?MenuItem 头级循环） */


#define AUTH_NONE  0
#define AUTH_USER  1
#define AUTH_ADMIN 2



extern uint16_t dcvotage;
extern uint16_t moduI;
extern uint16_t battTtotalI;
extern uint16_t battSoc;
extern uint16_t temp;
extern uint16_t humi;
extern uint16_t loadI;

extern uint8_t mode;
extern uint8_t acmode;
extern uint8_t shave;
extern uint8_t glimit;
extern uint8_t sleepFlag;
extern uint8_t  CurrentLanguage;




extern const uint8_t * acAlarmList[];
extern const uint8_t * dcAlarmList[];
extern const uint8_t * batAlarmList[];
extern const uint8_t * moduleAlarmList[];

extern const uint8_t MODULE_TYPE_RECTIFIER[];
extern const uint8_t MODULE_TYPE_PV[];
extern const uint8_t MODULE_TYPE_UNKNOWN[];
extern const uint8_t * monitorAlarmList[];
extern const uint8_t * switchAlarmList[];
extern const uint8_t * numberList[];
extern const uint8_t * alarmBehaviorList[];
extern const uint8_t *branchList[];

extern const uint8_t *recordUnvail1[];
extern const uint8_t *recordUnvail2[];
extern const uint8_t *alarmStatuList[];


extern Item *pPASSWORD;
/* P2 extern 收敛：password/passwordshow 已归位 key.h（定义在 key.cpp），使用方含 key.h */

extern Item *p4GParamSetMenu;   // 4G参数设置子菜单
extern Item *pSleepSetMenu;     // 休眠参数设置子菜单
extern Item *pModuleLimitMenu;  // 整流模块限流子菜单
extern Item *pPeakShavingMenu;   // 错峰用电主菜单
extern Item *pPeakSlotMenu;      // 错峰时段表编辑子菜单
extern Item *pPeakStatsMenu;      // 错峰统计信息子菜单
extern Item *pPeakDateMenu;      // 错峰日期段设置子菜单
extern Item *pPeakImportMenu;    // 错峰时段表导入子菜单
extern Item *pParafatImportMenu; // Parafat参数U盘导入子菜单
extern Item *pACMenu;           // 交流配电菜单

/* 2026-09-29 P0 解耦：SetBattParaMenu/SetEqualParaMenu/SetLimitParaMenu/
   SetAlarmThdMenu/SetDiAlarmThdMenu 的原型已随实现移至 MenuActive.h（extern "C"），
   此处不再重复声明（避免 C/C++ 链接规范冲突 #337） */
uint8_t itemParaOpLogMenu(Display *_display);
uint8_t itemUsbExportMenu(Display *_display);
uint8_t itemSleepSetMenu(Display *_display);
uint8_t itemModuleLimitMenu(Display *_display);
uint8_t itemPeakShavingMenu(Display *_display);
uint8_t itemPeakSlotMenu(Display *_display);
uint8_t itemPeakStatsMenu(Display *_display);
uint8_t itemPeakDateMenu(Display *_display);
uint8_t itemPeakImportMenu(Display *_display);
uint8_t itemParafatImportMenu(Display *_display);
uint8_t itemSetSocSohMenu(Display *_display);
uint8_t itemSetTimeMenu(Display *_display);

extern Item *pUsbExportMenu;         // U盘导出选择子菜单
extern Item *pSetSocSohMenu;         // SOC/SOH设置子菜单
extern Item *pSetTimeMenu;           // 时间设置子菜单

uint8_t PasswordPageEnter(Display *_display);
uint8_t ChangePwdPageEnter(Display *_display);

bool isParamSettingPage(Item **curScreen);
bool isUserSettingPage(Item **curScreen);

#define DISPLAY_BATT_CUR_IF_ENABLE(PARA_ID, ...)                   \
do {                                                               \
    void *getFlag = gBatteryManager.GetPbBatteryManagerPara(PARA_ID); \
    if (getFlag != NULL) {                                         \
        if (*(bool *)getFlag) {                                    \
            /* 执行传入的任意语句（支持多个、多行） */              \
            __VA_ARGS__;                                           \
        }                                                          \
        getFlag = NULL; /* 避免野指针 */                            \
    }                                                              \
} while (0)





#endif

