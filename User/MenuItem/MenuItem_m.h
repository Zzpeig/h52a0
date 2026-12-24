#ifndef MENULTEM_H
#define MENULTEM_H
#include "gd32f4xx.h"
#include "./BSP/DISPLAY/display.h"
#include "MenuActive.h"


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
extern const uint8_t * monitorAlarmList[];
extern const uint8_t * switchAlarmList[];
extern const uint8_t * numberList[];
extern const uint8_t * alarmBehaviorList[];
extern const uint8_t *branchList[];

extern const uint8_t *recordUnvail1[];
extern const uint8_t *recordUnvail2[];
extern const uint8_t *alarmStatuList[];


extern Item *pPASSWORD;
extern uint8_t passwordshow[4];
extern uint8_t password[4];


uint8_t SetBattParaMenu(Display * _display);
uint8_t SetEqualParaMenu(Display * _display);
uint8_t SetLimitParaMenu(Display * _display);
uint8_t SetAlarmThdMenu(Display * _display);
uint8_t itemParaOpLogMenu(Display *_display);
uint8_t SetDiAlarmThdMenu(Display *_display);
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

