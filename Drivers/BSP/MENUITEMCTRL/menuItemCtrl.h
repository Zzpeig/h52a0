#ifndef __MENU_DESIGH_H
#define __MENU_DESIGH_H

#include <stdint.h>
#include "./BSP/DISPLAY/display.h"




//typedef uint8_t (*PTRFUN)(void *);
typedef uint8_t (*PTRFUN)(...);
typedef uint8_t (*DISPLAY_PTRFUN)(Display *);

typedef struct
{
	Item **ppScreen;  // 屏幕指针
	DISPLAY_PTRFUN pItemfun;  // 屏幕项加载函数
	DISPLAY_PTRFUN pActivfun; // 屏幕数据处理函数
} ScreenMessageStruct;

class MenuItemCtrl
{
	private:
		
	public:
	MenuItemCtrl();
	~MenuItemCtrl();
	
Display * m_pdisplay;
void screenSetDataProcess(void *p);
void setDisPlay(Display * _pdisplay);
static	uint8_t loadingScreen(Item **ppItem);
static	ScreenMessageStruct *m_pScreenMessage;
static  Display * s_pdisplay;
	
};

extern MenuItemCtrl menuItemCtrl;
extern ScreenMessageStruct screenMessageArray[];


extern Item *pSetPrioACAlarmMenu   ;//交流告警等级设置
extern Item *pSetPrioDCAlarmMenu   ;//直流告警等级设置
extern Item *pSetPrioBatAlarmMenu  ;//电池告警等级设置
extern Item *pSetPrioModuleAlarmMenu  ;//模块告警等级设置
extern Item *pSetPrioMonitorAlarmMenu ;//监控告警等级设置
extern Item *pSetPrioSwitchAlarmMenu  ;//智能开关告警等级设置

// ==================== U盘升级 ====================
uint8_t itemUsbUpgradeMenu(Display *_display);
uint8_t UsbUpgradeActiv(Display *_display);


extern Item *pPrio1AlarmMenu ;//等级1告警
extern Item *pPrio2AlarmMenu ;//等级2告警
extern Item *pPrio3AlarmMenu ;//等级2告警













#endif
