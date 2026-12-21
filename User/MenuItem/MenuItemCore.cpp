// ============================================================================
// MenuItemCore.cpp — B类内容（不含中文字符串）
// 对应 MenuItem.cpp 中不包含任何中文字符串的所有定义，移出以缩减 MenuItem.cpp 体积
// 与 MenuItem.cpp（开发）/ MenuItem_m.cpp（编译）共同链接
// ============================================================================

#include "./BSP/MENUITEMCTRL/menuItemCtrl.h"
#include "./BSP/MacroCtrDef.h"
#include "resource.h"
#include "./BSP/ParaLog/ParaLog.h"
#include "./BSP/RunMon/RunMon.h"
/* P2 God 头拆分：经核查本文件未使用 God 头任何声明，无需包含 */
#include "./BSP/PARAFAT/Cparafat.h"
#include "MenuItem/MenuItem.h"
#include "DoConfig.h"
#include "./BSP/4G/4gNetWork.h"   /* parafat 实例（P0 解耦：不再经上帝头传递） */
/* 2026-09-29 P0: include MenuActive.h explicitly. Activ prototypes (dcdcActiv,
   wrapper_xxx, SetXxxDownActive, ...) were previously obtained transitively via
   InitAllFunAndPara.h -> MenuItem.h -> MenuActive.h; MenuItem.h no longer
   includes MenuActive.h (header cycle broken, see docs coupling report). */
#include "MenuActive.h"
#include "PeakShavingManager.h"
#include "PeakFlashImport.h"
#include "PowerDistribution/PowerDistributionUnit.h"
#include "../JinGuiSwitch/JinGuiSwitch.h"
#include "MenuItemCore.h"

// 前向声明：GetItemLine 定义于 MenuActive.cpp（全局函数，未在头文件导出）
extern bool GetItemLine(Display *_display, uint8_t *pLineIndex);

// ==================== Item 指针声明 ====================

Item *pPASSWORD;

Item *pChangePwdMenu = NULL;

Item *pDcdcMenu = NULL;	// 首页首行项指针
Item *pMainMenu = NULL; // 主菜单页首行指针
Item *pCalibrationMenu = NULL; 	// 校准页首行指针
Item *pNewCalibMenu = NULL;      // 新校准页（硬件置零+单点增益）首行指针
Item *pSmrMenu = NULL; 	// 整流模块
Item *pPVMenu = NULL; 	// 整流模块
Item *pACMenu = NULL;   // 交流配电
Item *pJinGuiMenu = NULL; // 智能空开
Item *pPduSetMenu = NULL;         // 配电单元设置（选路 + 单元参数，已合并）
Item *pPduTimingMenu = NULL;      // 定时时段设置
Item *pPduDisclaimerMenu = NULL;  // 免责时段设置
Item *pUserPduMenu = NULL;        // user distribution menu
uint8_t gPduMenuUnit = 0;         // 当前选中的配电单元索引(0~PDU_UNIT_COUNT-1)
uint8_t gPduSlotIdx  = 0;         // 当前选中的定时/免责时段索引(0~4)
uint8_t gUserPduIdx  = 0;         // user type index (0-6)
Item *pTestMenu = NULL; 	// 整流模块
Item *pRtAlarmMenu = NULL;
Item *pHistoryMenu = NULL;//
Item *p4GModeMenu = NULL;  //4G操作界面
Item *p4GParamSetMenu = NULL;  //4G参数设置界面
Item *pSleepSetMenu    = NULL;  //休眠参数设置界面
Item *pModuleLimitMenu = NULL;  //整流模块限流子菜单
Item *pParaOpLogMenu = NULL;   // 操作日志页
Item *pUsbExportMenu = NULL;       // U盘导出选择菜单
Item *pSetTimeMenu = NULL;         // 时间设置菜单
Item *pPeakShavingMenu = NULL;      // 错峰用电主菜单
Item *pPeakSlotMenu    = NULL;      // 错峰时段表编辑子菜单
Item *pPeakStatsMenu   = NULL;      // 错峰统计信息子菜单
Item *pPeakDateMenu   = NULL;       // 错峰日期段设置子菜单
Item *pPeakImportMenu  = NULL;      // 错峰时段表导入子菜单
Item *pParafatImportMenu = NULL;     // Parafat参数U盘导入子菜单
Item *pPduImportMenu = NULL;         // 配电单元参数U盘导入子菜单
Item *pRestoreDefaultMenu = NULL;    // 恢复默认值菜单（擦除所有参数域）
Item *pNetSetMenu = NULL;            // 本机网络设置页（IP/掩码/网关）
Item *pSnmpAcctMenu = NULL;          // SNMP 账户设置页（账户/trap目标IP/使能）
Item *pSnmpPwdMenu = NULL;           // SNMP 账户密码页（N15：12 字符输入）
Item *pSnmpCommMenu = NULL;          // SNMP v1/v2c 帐户设置页（N16）
Item *pSnmpSetMenu = NULL;           // SNMP 设置主页（协议版本 + 子菜单入口）
Item *pSysCfgMenu = NULL;            // 系统配置主菜单（与"参数设置"同级）
Item *pLogMenu = NULL;               // 历史记录主菜单（与"参数设置"同级）
Item *pBuzzerMenu = NULL;            // 蜂鸣器设置子页（系统配置下）
Item *pUsbUpgradeMenu = NULL;         // U盘升级子菜单
Item *pUsbOpMenu = NULL;              // U盘操作父菜单
Item *pUsbImportUpgradeMenu = NULL;   // U盘导入/升级子菜单



Item *pPrio1AlarmMenu = NULL;//等级1告警
Item *pPrio2AlarmMenu = NULL;//等级2告警
Item *pPrio3AlarmMenu = NULL;//等级2告警

Item *pSetPrioAlarmMenu = NULL;//告警等级设置
Item *pSetAlarmThdMenu = NULL;//告警阀值设置
Item *pSetDiAlarmMenu = NULL;//告警阀值设置
Item *pDryContactMenu = NULL;
Item *pDryContactTypeMenu = NULL;
Item *pDryContactRuleMenu = NULL;

Item *pSetPrioACAlarmMenu   = NULL;//交流告警等级设置
Item *pSetPrioDCAlarmMenu   = NULL;//直流告警等级设置
Item *pSetPrioBatAlarmMenu  = NULL;//电池告警等级设置
Item *pSetPrioModuleAlarmMenu  = NULL;//模块告警等级设置
Item *pSetPrioMonitorAlarmMenu = NULL;//监控告警等级设置
Item *pSetPrioSwitchAlarmMenu  = NULL;//智能开关告警等级设置



Item *pSetPbManagerMenu = NULL;//铅酸电池管理设置

Item *pSetPbEqualParaMenu = NULL;
Item *pSetPbLimitParaMenu = NULL;
Item *pSetBattParaMenu = NULL;
Item *pSetTestParaMenu = NULL;



Item *pParamSetMenu = NULL;          // 参数设置页
Item *pAlarmSetMenu = NULL;          // 告警设置子页
Item *pPbBatterySetMenu = NULL;      // 铅酸电池设置子页
Item *pSetSocSohMenu = NULL;         // SOC/SOH设置子页
Item *pDownElectricParaMenu = NULL;
Item *pBaseDownElectricParaMenu = NULL;
Item *pExternDownElectricParaMenu = NULL;
Item *pBattDownChMenu = NULL;       // 电池下电对应DO路选择屏
uint8_t gBattDownChIdx = 1;         // 电池下电菜单选中索引(0~4)，默认1=第2路(与协议原SECOND_DOWN一致)



Item *pRunLogMenu       = NULL;  // 运行记录页
Item *pEventLogMenu     = NULL;  // 事件记录页
Item *pSysInfoMenu      = NULL;  // 系统信息页
Item *pBatTestLogMenu   = NULL;  // 测试记录页
Item *pRunMonSetMenu    = NULL;  // 监控设置页
Item *pMonVarSelMenu    = NULL;  // 周期变量选择子页
Item *pEventVarSelMenu  = NULL;  // 事件变量选择子页

// 记录清除菜单
Item *pRecordClearMenu        = NULL;  // 记录清除列表页
Item *pRecordClearWarnMenu    = NULL;  // 告警记录清除确认页
Item *pRecordClearRunMenu     = NULL;  // 运行记录清除确认页
Item *pRecordClearEventMenu   = NULL;  // 事件记录清除确认页
Item *pRecordClearParaOpMenu  = NULL;  // 操作日志清除确认页



Display display(&pDcdcMenu, &pMainMenu);	//注册首页与菜单


// ==================== 非中文字符串数组 ====================

const uint8_t *workModList3[] = {(const uint8_t *)"  ", (const uint8_t *)"CL", NULL};
const uint8_t *workModList4[] = {(const uint8_t *)"  ", (const uint8_t *)"SL", NULL};
void *Worklis[] = {workModList, Work_AC_Mode_Cur_List, workModList2, workModList3, workModList4};


// ==================== 整流模块 void* 包装 ====================

void *Workstatuslist[]={limtCurlist,swlist};
void *SwitchModule[]={ &swlist[0]};
void *PhaseListWrapper[]={phaseList};


// ==================== 共用开关列表 void* 包装 ====================

void *OnOfflist[]={onofflist};


// ==================== 错峰用电 void* 包装 ====================

void *PeakSlotStateList[] = {peakSlotStateList};
void *PeakActionList[] = {peakActionList};
void *PeakSchedList[] = {peakSchedList};
const uint8_t * peakQuarterList[] = {(const uint8_t *)":00",(const uint8_t *)":15",(const uint8_t *)":30",(const uint8_t *)":45",NULL};
void *PeakQuarterList[] = {peakQuarterList};

void *PeakImportStateList[] = {peakImportStateList};
void *PeakImportActList[] = { peakImportActList };

void *ParafatImportActList[] = { parafatImportActList };

void *ConnetStatusList[]={connetStatusList};


// ==================== 4G模块相关 ====================

u8 *imeilist[]={(u8 *)&gNetCo.IMEINUM[0]};
void *IMEICode[]={imeilist,NULL};


// ==================== 校准相关 void* 包装 ====================

void *CalibList[] = {caliblist};

void *NewCalibList[] = {newCalibList};
void *CalibZeroStateList[]= {calibZeroStateList};

const uint8_t *ordlist[] = {(const uint8_t *)"step0",(const uint8_t *)"step1", (const uint8_t *)"step2",(const uint8_t *)"step3",NULL};
void *OrdList[] = {ordlist};


// ==================== 测试页面相关 ====================

void *BattTypelist[]={batttypelist};

const uint8_t * languagelist[]={(const uint8_t *)"CN",(const uint8_t *)"EN",(const uint8_t *)"RU",(const uint8_t *)"FT",NULL};
void *Languagelist[]={languagelist};


// ==================== 告警相关非中文数组 ====================

const uint8_t * numberList[] = { (const uint8_t *)"0",(const uint8_t *)"1",(const uint8_t *)"2",(const uint8_t *)"3",(const uint8_t *)" ",NULL};

const uint8_t *recordUnvail1[]	= {(const uint8_t *)"no record"	,NULL};
const uint8_t *recordUnvail2[]	= {(const uint8_t *)" ",NULL};

const uint8_t *alarmStatuList[] = {(const uint8_t *)"happen",(const uint8_t *)"recover"	,NULL};

void *AlarmDisplayList[]={acAlarmList,numberList};

// 信号触发方式列表
void *DiTriggerList[]={diTriggerList};

// DI告警列表
const uint8_t * diAlarmList[] = {(const uint8_t *)"DI1",(const uint8_t *)"DI2",(const uint8_t *)"DI3",(const uint8_t *)"DI4",
                                 (const uint8_t *)"DI5",(const uint8_t *)"DI6",(const uint8_t *)"DI7",(const uint8_t *)"DI8",
                                 (const uint8_t *)"DI9",(const uint8_t *)"DI10",NULL};
void * DiAlarmList[]={diAlarmList};


// ==================== 告警等级相关 void* 包装 ====================

void * PrioAlarmList[]={prioAlarmList};
void *ModuleAlarmList[]={moduleAlarmList};
void *MonitorAlarmList[]={monitorAlarmList};


// ==================== 铅酸电池管理 void* 包装 ====================

void *ChangeModeList[] = {changeModeList};
void *LimitCurModeList[] = {limitCurModeList};


// ==================== 下电菜单 void* 包装 ====================

void *DownModeList[] = {downModeList};


// ==================== 密码输入 ====================

const u8 *PassWordList[]={(const u8 *)"0",(const u8 *)"1",(const u8 *)"2",(const u8 *)"3",(const u8 *)"4",
										      (const u8 *)"5",(const u8 *)"6",(const u8 *)"7",(const u8 *)"8",(const u8 *)"9",
										      (const u8 *)"*",(const u8 *)"*",NULL,

};

void *PassList[]={PassWordList,PassWordList,PassWordList,PassWordList};


// ==================== 权限状态列表 ====================

void *authStatusList[] = {authStatusTexts};

void *changePwdList[]={ChangePwdList};


// ==================== SOC/SOH 设置 void* 包装 ====================

const uint8_t *setChList[] = {
    (const uint8_t *)"1", (const uint8_t *)"2",
    (const uint8_t *)"3", (const uint8_t *)"4", NULL};
void *SetChList[]={setChList};


// ==================== 扩展下电 void* 包装 ====================

void *OnOffDnArrayList[] = {onOffDnList};


// ==================== 监控设置 void* 包装 ====================

void *OnoffRunMonList[]={onoffList_mon};


// ==================== 下电菜单 Item 指针 ====================

Item *pFirstBaseDownElectricParaMenu = NULL;
Item *pSecondBaseDownElectricParaMenu = NULL;
Item *pThirdBaseDownElectricParaMenu = NULL;
Item *pFourthBaseDownElectricParaMenu = NULL;
Item *pFifthBaseDownElectricParaMenu = NULL;

Item *pFirstExternDownElectricParaMenu = NULL;
Item *pSecondExternDownElectricParaMenu = NULL;
Item *pThirdExternDownElectricParaMenu = NULL;
Item *pFourthExternDownElectricParaMenu = NULL;
Item *pFifthExternDownElectricParaMenu = NULL;


// ==================== 协议告警相关 extern ====================


// ==================== 测试页面 ====================

uint8_t itemTestMenu(Display *_display)        //测试
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,20);
	   DISPLAY_BUFF(2)=15;
	DISPLAY_BUFF(3)=CurrentLanguage;
	 pTestMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pTestMenu, (uint8_t *)"Bee   %l",      OnOfflist,   ADDR8( DISPLAY_BUFF(0)),  MODIFI_PARA);
	  DISPLAY_ITEM(NULL,      (uint8_t *)"DO    %l",      OnOfflist,   ADDR8( DISPLAY_BUFF(1)), MODIFI_PARA);
	  DISPLAY_ITEM(NULL,      (uint8_t *)"DI    %D",    ADDR8( DISPLAY_BUFF(2)),  NULL,MODIFI_PARA);//2 3 4 5
		DISPLAY_ITEM(NULL,      (uint8_t *)"Language    %l", Languagelist,ADDR8( DISPLAY_BUFF(3)),MODIFI_PARA);//中、英、俄
	  DISPLAY_ITEM_END(NULL); // 结束

	  return 0;
}


// ==================== 告警优先级设置 wrapper 函数 ====================

uint8_t wrapper_SetPrioACPrioAlarmMenu(Display *_display)
{

	itemOnSetPrioAlarmMenu(_display, &pSetPrioACAlarmMenu);
	  return 0;
}

uint8_t wrapper_SetPrioDCPrioAlarmMenu(Display *_display)
{

	itemOnSetPrioAlarmMenu(_display, &pSetPrioDCAlarmMenu);
	  return 0;
}

uint8_t wrapper_SetPrioBatPrioAlarmMenu(Display *_display)
{

	itemOnSetPrioAlarmMenu(_display, &pSetPrioBatAlarmMenu);
	  return 0;
}

uint8_t wrapper_SetPrioModulePrioAlarmMenu(Display *_display)
{

	itemOnSetPrioAlarmMenu(_display, &pSetPrioModuleAlarmMenu);
	  return 0;
}


uint8_t wrapper_SetPrioMonitorPrioAlarmMenu(Display *_display)
{

	itemOnSetPrioAlarmMenu(_display, &pSetPrioMonitorAlarmMenu);
	  return 0;
}

uint8_t wrapper_SetPrioSwitchPrioAlarmMenu(Display *_display)
{

	itemOnSetPrioAlarmMenu(_display, &pSetPrioSwitchAlarmMenu);
	  return 0;
}


// ==================== 实时告警显示 ====================

uint8_t itemShowRTAlarm(Display * _display, Item **p)
{
	   memset( ADDR8( DISPLAY_BUFF(0)),0,20);
	   DISPLAY_BUFF(0) = 1;
	   //pPrio1AlarmMenu = DISPLAY_ITEM_BUFF;
	   *p= DISPLAY_ITEM_BUFF;

	   DISPLAY_ITEM(*p, (uint8_t *)"%O/$O", ADDR8( DISPLAY_BUFF(0)),NULL, MODIFI_PARA);
	   DISPLAY_ITEM(NULL, (uint8_t *)"%l%l%l",   ADDR( DISPLAY_BUFF(10)),ADDR8( DISPLAY_BUFF(2)), NONE_DO);
	   DISPLAY_ITEM_END(NULL);
	    return 0;
}


uint8_t wrapper_Prio1ShowAlarm(Display * _display)
{
	 itemShowRTAlarm( _display, &pPrio1AlarmMenu);
	 return 0;
}

uint8_t wrapper_Prio2ShowAlarm(Display * _display)
{
	 itemShowRTAlarm( _display, &pPrio2AlarmMenu);
	 return 0;
}

uint8_t wrapper_Prio3ShowAlarm(Display * _display)
{
	 itemShowRTAlarm( _display, &pPrio3AlarmMenu);
	 return 0;
}


// ==================== 历史告警 ====================

uint8_t itemHistoryMenu(Display *_display)
{
	  memset( ADDR8( DISPLAY_BUFF(0)),0,40);
	   DISPLAY_BUFF(0) = 1;
	   pHistoryMenu = DISPLAY_ITEM_BUFF;

	   DISPLAY_ITEM(pHistoryMenu, (uint8_t *)"%o/$o",ADDR8( DISPLAY_BUFF(0)),NULL, MODIFI_PARA);
	   DISPLAY_ITEM(NULL, (uint8_t *)"%l"           ,ADDR( DISPLAY_BUFF(22)),ADDR8( DISPLAY_BUFF(9)), NONE_DO);
	   DISPLAY_ITEM(NULL, (uint8_t *)"%l%l%l"       ,ADDR( DISPLAY_BUFF(10)),ADDR8( DISPLAY_BUFF(6)), NONE_DO);
	   DISPLAY_ITEM(NULL, (uint8_t *)"%l"           ,ADDR( DISPLAY_BUFF(26)),ADDR8( DISPLAY_BUFF(30)), NONE_DO);
	   DISPLAY_ITEM_END(NULL);
	    return 0;
}


// ==================== 操作日志名表查表函数 ====================

// 错峰参数名表查表（索引 = PeakShavingManager.h ID，1~8；其余不记日志）
const uint8_t* PeakOpLog_GetName(uint8_t id, uint8_t pos)
{
    if (pos > 3) pos = 0;
    if (id < 1 || id > 8) return NULL;
    return peakOpLogNameTable[id][pos];
}

// 注册默认命名空间名表（主 + 错峰 + 配电单元），初始化时调用一次
void ParaOpLog_RegisterDefaultTables(void)
{
    ParaOpLog_RegisterNs(OPLOG_NS_MAIN, MainOpLog_GetName);
    ParaOpLog_RegisterNs(OPLOG_NS_PEAK, PeakOpLog_GetName);
    ParaOpLog_RegisterNs(OPLOG_NS_PDU,  PduOpLog_GetName);   // 配电单元参数（12路×15槽）
    ParaOpLog_RegisterNs(OPLOG_NS_SYS,  SysOpLog_GetName);   // 系统级事件（参数导入等）
    // 注意：ParaLog.cpp 的"自检自填 LUT"只覆盖 MAIN / PEAK，SYS 与 PDU 一样必须在这里显式注册，
    //       否则该命名空间的日志会整片显示"未知参数"。
}


// ==================== 操作日志页面 ====================

uint8_t itemParaOpLogMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 40);
    DISPLAY_BUFF(0) = 1;

    pParaOpLogMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pParaOpLogMenu, (uint8_t *)"%o/$o",
                 ADDR8(DISPLAY_BUFF(0)), NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(4)),  ADDR8(DISPLAY_BUFF(8)),  NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(10)), ADDR8(DISPLAY_BUFF(9)),  NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(16)), ADDR8(DISPLAY_BUFF(14)), NONE_DO);
	  DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(22)), ADDR8(DISPLAY_BUFF(20)), NONE_DO);
    DISPLAY_ITEM_END(NULL);
    return 0;
}


// ==================== 下电菜单 wrapper 函数 ====================

uint8_t wrapper_FistDownParaMenu(Display *_display)
{

	  itemFirstDownElectricParaMenu( _display,&pFirstBaseDownElectricParaMenu);
	  return 0;
}


uint8_t wrapper_SecondDownParaMenu(Display *_display)
{

	  itemFirstDownElectricParaMenu( _display,&pSecondBaseDownElectricParaMenu);
	  return 0;
}

uint8_t wrapper_ThirdDownParaMenu(Display *_display)
{
    itemFirstDownElectricParaMenu(_display, &pThirdBaseDownElectricParaMenu);
    return 0;
}

uint8_t wrapper_FourthDownParaMenu(Display *_display)
{
    itemFirstDownElectricParaMenu(_display, &pFourthBaseDownElectricParaMenu);
    return 0;
}

uint8_t wrapper_FifthDownParaMenu(Display *_display)
{
    itemFirstDownElectricParaMenu(_display, &pFifthBaseDownElectricParaMenu);
    return 0;
}


// ==================== 扩展下电菜单 wrapper 函数 ====================

// 一次下电扩展参数
uint8_t itemFistExternDownElectricParaMenu(Display *_display)
{
    return itemExternDownElectricParaMenu_common(_display, &pFirstExternDownElectricParaMenu);
}

uint8_t wrapper_FistExternDownParaMenu(Display *_display)
{
    return itemFistExternDownElectricParaMenu(_display);
}

// 二次下电扩展参数
uint8_t itemSecondExternDownElectricParaMenu(Display *_display)
{
    return itemExternDownElectricParaMenu_common(_display, &pSecondExternDownElectricParaMenu);
}

uint8_t wrapper_SecondExternDownParaMenu(Display *_display)
{
    return itemSecondExternDownElectricParaMenu(_display);
}

// 三次下电扩展参数
uint8_t itemThirdExternDownElectricParaMenu(Display *_display)
{
    return itemExternDownElectricParaMenu_common(_display, &pThirdExternDownElectricParaMenu);
}

uint8_t wrapper_ThirdExternDownParaMenu(Display *_display)
{
    return itemThirdExternDownElectricParaMenu(_display);
}

// 四次下电扩展参数
uint8_t itemFourthExternDownElectricParaMenu(Display *_display)
{
    return itemExternDownElectricParaMenu_common(_display, &pFourthExternDownElectricParaMenu);
}

uint8_t wrapper_FourthExternDownParaMenu(Display *_display)
{
    return itemFourthExternDownElectricParaMenu(_display);
}

// 五次下电扩展参数
uint8_t itemFifthExternDownElectricParaMenu(Display *_display)
{
    return itemExternDownElectricParaMenu_common(_display, &pFifthExternDownElectricParaMenu);
}

uint8_t wrapper_FifthExternDownParaMenu(Display *_display)
{
    return itemFifthExternDownElectricParaMenu(_display);
}


// ==================== 运行记录页面 ====================

uint8_t itemRunLogMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 24);
    DISPLAY_BUFF(0) = 1;

    pRunLogMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pRunLogMenu, (uint8_t *)"%o/$o",
                 ADDR8(DISPLAY_BUFF(0)), NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(4)),  ADDR8(DISPLAY_BUFF(8)),  NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(10)), ADDR8(DISPLAY_BUFF(9)),  NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(16)), ADDR8(DISPLAY_BUFF(14)), NONE_DO);
    DISPLAY_ITEM_END(NULL);
    return 0;
}


// ==================== 事件记录页面 ====================

uint8_t itemEventLogMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 24);
    DISPLAY_BUFF(0) = 1;

    pEventLogMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pEventLogMenu, (uint8_t *)"%o/$o",
                 ADDR8(DISPLAY_BUFF(0)), NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(4)),  ADDR8(DISPLAY_BUFF(8)),  NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(10)), ADDR8(DISPLAY_BUFF(9)),  NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(16)), ADDR8(DISPLAY_BUFF(14)), NONE_DO);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

// ==================== 测试记录页面 ====================

uint8_t itemBatTestLogMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 24);
    DISPLAY_BUFF(0) = 1;

    pBatTestLogMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pBatTestLogMenu, (uint8_t *)"%o/$o",
                 ADDR8(DISPLAY_BUFF(0)), NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(4)),  ADDR8(DISPLAY_BUFF(8)),  NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(10)), ADDR8(DISPLAY_BUFF(9)),  NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(16)), ADDR8(DISPLAY_BUFF(14)), NONE_DO);
    DISPLAY_ITEM_END(NULL);
    return 0;
}


// ==================== 屏幕注册表 ====================

/**
 *@brief	 屏幕注册函数集合
 *@param	 结构体内容（屏幕指针 屏幕显示函数 屏幕数据更新处理函数）
 *@return
 */
ScreenMessageStruct screenMessageArray[] =
	{
		&pDcdcMenu, itemDcdcMenu, dcdcActiv,
		&pMainMenu, itemMainMenu, NULL,
		&pACMenu,  itemACMenu,  acDistributionActiv,
		&pJinGuiMenu, itemJinGuiMenu, JinGuiMenuActiv,
		&pPduSetMenu, itemPduSetMenu, PduSetActiv,
		&pPduTimingMenu, itemPduTimingMenu, PduTimingActiv,
		&pPduDisclaimerMenu, itemPduDisclaimerMenu, PduTimingActiv,
		&pUserPduMenu, itemUserPduMenu, UserPduActiv,
		&pParamSetMenu, itemParamSetMenu, NULL,
		&pSysCfgMenu,   itemSysCfgMenu,   NULL,     // 系统配置（与参数设置同级）
		&pLogMenu,      itemLogMenu,      NULL,     // 历史记录（与参数设置同级）
		&pAlarmSetMenu, itemAlarmSetMenu, NULL,
		&pPbBatterySetMenu, itemPbBatterySetMenu, NULL,
		&pCalibrationMenu,itemCalibrationMenu, calibrationFunc,
    &pNewCalibMenu, itemNewCalibMenu, newCalibActive,
    &pSmrMenu, itemSmrMenu, moduleActiv,
    &pPVMenu, itemPVMenu, modulePVActiv,
		&pTestMenu, itemTestMenu,testActiv,
		&pRtAlarmMenu,itemRtAlarmMenu,NULL,
		&pSetPrioAlarmMenu,itemSetPrioAlarmMenu,NULL,

		&pPrio1AlarmMenu, wrapper_Prio1ShowAlarm, wrapper_Prio1ShowRealTimeAlarm,//绑定一级告警显示
		&pPrio2AlarmMenu, wrapper_Prio2ShowAlarm, wrapper_Prio2ShowRealTimeAlarm,//绑定二级告警显示
		&pPrio3AlarmMenu, wrapper_Prio3ShowAlarm, wrapper_Prio3ShowRealTimeAlarm,//绑定三级告警显示



    &pSetPrioACAlarmMenu,       wrapper_SetPrioACPrioAlarmMenu,       wrapper_SetPrioACAlarm,
		&pSetPrioDCAlarmMenu,       wrapper_SetPrioDCPrioAlarmMenu,       wrapper_SetPrioDCAlarm,
		&pSetPrioBatAlarmMenu,      wrapper_SetPrioBatPrioAlarmMenu,      wrapper_SetPrioBatAlarm,
	  &pSetPrioModuleAlarmMenu,   wrapper_SetPrioModulePrioAlarmMenu,   wrapper_SetPrioModuleAlarm,
		&pSetPrioMonitorAlarmMenu,  wrapper_SetPrioMonitorPrioAlarmMenu,  wrapper_SetPrioMonitorAlarm,
		&pSetPrioSwitchAlarmMenu,   wrapper_SetPrioSwitchPrioAlarmMenu,   wrapper_SetPrioSwitchAlarm,


		&pHistoryMenu,           itemHistoryMenu,       ShowHistoryAlarm,  //历史告警
		&pParaOpLogMenu,         itemParaOpLogMenu,     ShowParaOpLog,     //操作日志
    &pUsbExportMenu,         itemUsbExportMenu,     ShowUsbExportSelect,    //U盘导出选择

    &pSetPbManagerMenu,      itemShowPbManagerMenu,  NULL,
		&pSetBattParaMenu,       itemShowBattParaMenu,  SetBattParaMenu,
		&pSetPbEqualParaMenu,    itemShowEqualParaMenu, SetEqualParaMenu,
    &pSetPbLimitParaMenu,    itemShowLimitParaMenu, SetLimitParaMenu,
    &pSetSocSohMenu,         itemSetSocSohMenu,     SetSocSohMenu,
	  &pSetAlarmThdMenu,   	   itemAlarmThdMenu,      SetAlarmThdMenu,
		&pSetDiAlarmMenu,        itemDiAlarmSetMenu,    SetDiAlarmThdMenu,
		&pDryContactMenu,        itemDryContactMenu,    NULL,
		&pDryContactTypeMenu,    itemDryContactTypeMenu,DryContactTypeActive,
		&pDryContactRuleMenu,    itemDryContactRuleMenu,DryContactRuleActive,
		&pDownElectricParaMenu,  itemDownElectricParaMenu,NULL,
		&pBattDownChMenu,        itemBattDownChMenu,    BattDownChActiv,
		&pBaseDownElectricParaMenu,itemBaseDownElectricParaMenu,NULL,

		&pFirstBaseDownElectricParaMenu,wrapper_FistDownParaMenu,SetFirstDownActive,
		&pSecondBaseDownElectricParaMenu,wrapper_SecondDownParaMenu,SetFirstSecondDownActive,
		&pThirdBaseDownElectricParaMenu,  wrapper_ThirdDownParaMenu,  SetThirdDownActive,
    &pFourthBaseDownElectricParaMenu, wrapper_FourthDownParaMenu, SetFourthDownActive,
    &pFifthBaseDownElectricParaMenu,  wrapper_FifthDownParaMenu,  SetFifthDownActive,


	  &pExternDownElectricParaMenu,itemExternDownElectricParaMenu,NULL,
		&pFirstExternDownElectricParaMenu,wrapper_FistExternDownParaMenu,SetFirstExternDownActive,
		&pSecondExternDownElectricParaMenu,wrapper_SecondExternDownParaMenu,SetSecondExternDownActive,
		&pThirdExternDownElectricParaMenu, wrapper_ThirdExternDownParaMenu,  SetThirdExternDownActive,
		&pFourthExternDownElectricParaMenu,wrapper_FourthExternDownParaMenu, SetFourthExternDownActive,
		&pFifthExternDownElectricParaMenu, wrapper_FifthExternDownParaMenu,  SetFifthExternDownActive,
		&p4GParamSetMenu,                item4GParamSetMenu,Set4GActive,
    &pSleepSetMenu,                  itemSleepSetMenu,  SetSleepActive,
    &pModuleLimitMenu,               itemModuleLimitMenu, SetModuleLimitActive,
    &pPeakShavingMenu,               itemPeakShavingMenu,  SetPeakShavingActive,
    &pPeakSlotMenu,                  itemPeakSlotMenu,     SetPeakSlotActive,
    &pPeakStatsMenu,                 itemPeakStatsMenu,    NULL,
    &pPeakDateMenu,                  itemPeakDateMenu,     SetPeakDateActive,
    &pPeakImportMenu,                itemPeakImportMenu,       SetPeakImportActive,
    &pParafatImportMenu,             itemParafatImportMenu,  SetParafatImportActive,
    &pPduImportMenu,                 itemPduImportMenu,      SetPduImportActive,   //配电单元参数导入
    &pRestoreDefaultMenu,            itemRestoreDefaultMenu, SetRestoreDefaultActive, //恢复默认值(擦除所有参数域)
    &pNetSetMenu,                    itemNetSetMenu,         SetNetSetActive,      //本机网络(IP/掩码/网关)
    &pSnmpAcctMenu,                  itemSnmpAcctMenu,       SetSnmpAcctActive,    //SNMP账户(trap目标IP/使能)
    &pSnmpPwdMenu,                   itemSnmpPwdMenu,        SetSnmpPwdActive,     //SNMP账户密码(N15)
    &pSnmpCommMenu,                  itemSnmpCommMenu,       SetSnmpCommActive,    //SNMP v1/v2c帐户(N16)
    &pSnmpSetMenu,                   itemSnmpSetMenu,        SetSnmpSetMenuActive, //SNMP设置主页(协议版本)
    &pBuzzerMenu,                    itemBuzzerMenu,         SetBuzzerActive,      //蜂鸣器设置(告警蜂鸣使能)
    &pUsbUpgradeMenu,                itemUsbUpgradeMenu,     UsbUpgradeActiv,     //U盘升级
    &pUsbOpMenu,                     itemUsbOpMenu,          NULL,                //U盘操作父菜单
    &pUsbImportUpgradeMenu,          itemUsbImportUpgradeMenu, NULL,              //U盘导入/升级子菜单
	  &p4GModeMenu                      ,item4GMenu,NULL,
		&pPASSWORD,  itemPasswordMenu, PasswordPageEnter,
    &pChangePwdMenu,itemChangePwdMenu, ChangePwdPageEnter,
    &pSetTimeMenu,  itemSetTimeMenu,  SetTimeActive,
		 &pRunLogMenu,       itemRunLogMenu,       ShowRunLog,
    &pEventLogMenu,     itemEventLogMenu,     ShowEventLog,
    &pBatTestLogMenu,   itemBatTestLogMenu,   ShowBatTestLog,
    &pSysInfoMenu,      itemSysInfoMenu,      ShowSysInfo,
    &pRunMonSetMenu,    itemRunMonSetMenu,    SetRunMonPara,
    &pMonVarSelMenu,    itemMonVarSelMenu,    ShowMonVarSel,
    &pEventVarSelMenu,  itemEventVarSelMenu,  ShowEventVarSel,

    // 记录清除（管理员权限，进入由 KeyEnterGateCb 拦截）
    &pRecordClearMenu,      itemRecordClearMenu,      NULL,
    &pRecordClearWarnMenu,  itemRecordClearWarnMenu,  ClearWarnLogActiv,
    &pRecordClearRunMenu,   itemRecordClearRunMenu,   ClearRunLogActiv,
    &pRecordClearEventMenu, itemRecordClearEventMenu, ClearEventLogActiv,
    &pRecordClearParaOpMenu,itemRecordClearParaOpMenu,ClearParaOpLogActiv,
		NULL
	};


// ==================== 页面判断函数 ====================

bool isParamSettingPage(Item **curScreen)
{
    return (

            curScreen == &pSetBattParaMenu ||
            curScreen == &pSetPbEqualParaMenu ||
            curScreen == &pSetPbLimitParaMenu ||

            curScreen == &pSetAlarmThdMenu ||
            curScreen == &pSetDiAlarmMenu ||
            curScreen == &pDryContactMenu ||
            curScreen == &pDryContactTypeMenu ||
            curScreen == &pDryContactRuleMenu ||
            curScreen == &pSetPrioACAlarmMenu ||
            curScreen == &pSetPrioDCAlarmMenu ||
            curScreen == &pSetPrioBatAlarmMenu ||
            curScreen == &pSetPrioModuleAlarmMenu ||
            curScreen == &pSetPrioMonitorAlarmMenu ||
            curScreen == &pSetPrioSwitchAlarmMenu ||


            curScreen == &pFirstBaseDownElectricParaMenu ||
            curScreen == &pSecondBaseDownElectricParaMenu ||
		        curScreen == &pThirdBaseDownElectricParaMenu ||
						curScreen == &pFourthBaseDownElectricParaMenu ||
						curScreen == &pFifthBaseDownElectricParaMenu ||

            curScreen == &pFirstExternDownElectricParaMenu ||
            curScreen == &pSecondExternDownElectricParaMenu ||
            curScreen == &pThirdExternDownElectricParaMenu ||
            curScreen == &pFourthExternDownElectricParaMenu ||
            curScreen == &pFifthExternDownElectricParaMenu ||

            curScreen == &p4GParamSetMenu ||
            curScreen == &pSleepSetMenu ||
            curScreen == &pCalibrationMenu||
          //  curScreen == &pNewCalibMenu||
		        curScreen == &pChangePwdMenu ||
            curScreen == &pRunMonSetMenu ||
            curScreen == &pMonVarSelMenu ||
            curScreen == &pEventVarSelMenu ||
            curScreen == &pModuleLimitMenu ||
            curScreen == &pPeakShavingMenu ||
            curScreen == &pPeakSlotMenu ||
            curScreen == &pPeakDateMenu ||
            curScreen == &pPeakImportMenu ||
            curScreen == &pUsbUpgradeMenu ||
            curScreen == &pParafatImportMenu ||
            curScreen == &pPduImportMenu ||
            curScreen == &pRestoreDefaultMenu ||
            curScreen == &pNetSetMenu ||
            curScreen == &pSnmpAcctMenu ||
            curScreen == &pSnmpPwdMenu ||
            curScreen == &pSnmpCommMenu ||
            curScreen == &pSnmpSetMenu ||
            curScreen == &pBuzzerMenu ||

            // 记录清除（管理员权限）
            curScreen == &pRecordClearMenu ||
            curScreen == &pRecordClearWarnMenu ||
            curScreen == &pRecordClearRunMenu ||
            curScreen == &pRecordClearEventMenu ||
            curScreen == &pRecordClearParaOpMenu );//||

            // 配电单元设置
//            curScreen == &pPduSetMenu ||
//            curScreen == &pPduUnitMenu ||
//            curScreen == &pPduTimingMenu ||
//            curScreen == &pPduDisclaimerMenu);
}

bool isUserSettingPage(Item **curScreen)
{
    return (curScreen == &pSetBattParaMenu ||
            curScreen == &pSetPbEqualParaMenu ||
            curScreen == &pSetPbLimitParaMenu ||
            curScreen == &pSetAlarmThdMenu ||
            curScreen == &pSetDiAlarmMenu ||
            curScreen == &pDryContactMenu ||
            curScreen == &pDryContactTypeMenu ||
            curScreen == &pDryContactRuleMenu ||
            curScreen == &pSetPrioACAlarmMenu ||
            curScreen == &pSetPrioDCAlarmMenu ||
            curScreen == &pSetPrioBatAlarmMenu ||
            curScreen == &pSetPrioModuleAlarmMenu ||
            curScreen == &pSetPrioMonitorAlarmMenu ||
            curScreen == &pSetPrioSwitchAlarmMenu ||
            curScreen == &pFirstBaseDownElectricParaMenu ||
            curScreen == &pSecondBaseDownElectricParaMenu||
		        curScreen == &pThirdBaseDownElectricParaMenu ||
            curScreen == &pFourthBaseDownElectricParaMenu ||
            curScreen == &pFifthBaseDownElectricParaMenu ||

            curScreen == &pFirstExternDownElectricParaMenu ||
            curScreen == &pSecondExternDownElectricParaMenu ||
            curScreen == &pThirdExternDownElectricParaMenu ||
            curScreen == &pFourthExternDownElectricParaMenu ||
            curScreen == &pFifthExternDownElectricParaMenu ||

            curScreen == &p4GParamSetMenu ||
            curScreen == &pSleepSetMenu ||
            // 修改密码属管理员权限（在 isParamSettingPage 中），不再放行用户级
            curScreen == &pRunMonSetMenu ||
            curScreen == &pMonVarSelMenu ||
            curScreen == &pEventVarSelMenu ||
            curScreen == &pModuleLimitMenu ||
            curScreen == &pPeakShavingMenu ||
            curScreen == &pPeakSlotMenu ||
            curScreen == &pPeakDateMenu);
}

// ==================== 配电单元设置菜单 ====================
// 列表中文数据在 MenuItem.cpp（GBK）定义，此处仅引用 extern 的 void* 包装（见 MenuItemCore.h）

static void PduLoadToBuff(Display *_display, uint8_t unit);   // 前置声明（供下方 PduSetActiv 调用）

// 合并屏 active：选路(buff20) + 该单元参数回写(buff0~17)
uint8_t PduSetActiv(Display *_display)
{
    // 选路：把当前列表选中值(0基路号)同步到全局单元索引
    gPduMenuUnit = DISPLAY_BUFF(20);
    if (gPduMenuUnit >= PDU_UNIT_COUNT) gPduMenuUnit = 0;

    uint8_t unit = gPduMenuUnit;

    // 逐行保存：仅当某行被确认(Enter)时，将该行 DISPLAY_BUFF 写回 gPdu。
    // SetParamByCmd -> setPara 仅标 dirty，落盘由主循环 tickCommitCountdown / 长按 Enter 统一提交。
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(0)))) {        // 名称
        gPdu[unit].SetParamByCmd(PDU_CMD_NAME, (float)(DISPLAY_BUFF(0) + 1)); // 列表0基索引→name协议值(1~52)
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(1)))) {        // 上电授权
        gPdu[unit].SetParamByCmd(PDU_CMD_AUTH, (float)DISPLAY_BUFF(1));
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(2)))) {        // 单元用途
        gPdu[unit].SetParamByCmd(PDU_CMD_USAGE, (float)DISPLAY_BUFF(2));
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(3)))) {        // 下电类型
        gPdu[unit].SetParamByCmd(PDU_CMD_DOWN_TYPE, (float)DISPLAY_BUFF(3));
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(4)))) {        // 供电截止(年-月-日)
        uint32_t date = (uint32_t)VALU16(DISPLAY_BUFF(4)) * 10000u
                      + (uint32_t)VALU16(DISPLAY_BUFF(6)) * 100u
                      + (uint32_t)VALU16(DISPLAY_BUFF(8));
        uint32_t iv = date;
        gPdu[unit].SetParamByCmd(PDU_CMD_CUTOFF, *(float*)&iv);
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(10)))) {       // 备电电量
        gPdu[unit].SetParamByCmd2(PDU2_CMD_BATTKWH, (float)VALU16(DISPLAY_BUFF(10))); // 定点整数，%F.1kWh 显示处理
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(12)))) {       // 过流保护阈值(3005H)
        uint16_t thd = VALU16(DISPLAY_BUFF(12));
        float oldF = 0;
        uint16_t oldThd = (gPdu[unit].GetParamByCmd(PDU_CMD_OC_THD, &oldF) == 0) ? (uint16_t)oldF : 0;
        gPdu[unit].SetParamByCmd(PDU_CMD_OC_THD, (float)thd);    // 定点整数(0.01A)，%F.2A 显示处理
        /* 仅当"值确实变了"才触发立即同步：长按 Enter 会反复进到本行，
           若无条件触发会把已完成的同步反复打回 phase=0（计数清零重读、该路 0x16 被长期挤掉）。 */
        if (thd != oldThd) {
            /* 只登记、不发帧（菜单任务直接发帧会与 JinGuiTask 抢 RS485 丢包）：
               JinGuiTask 下一拍借用本拍发送配额发该路 0x03 读 3005H。
               同时丢弃 PDU 的待同步标志，避免 1s 兜底再触发一次。 */
            JinGuiTriggerOcSetNow(unit, thd);
            gPdu[unit].takeOcSyncReq();
        }
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(14)))) {       // 一次下电时间
        gPdu[unit].SetParamByCmd(PDU_CMD_DOWN_TIME, (float)VALU16(DISPLAY_BUFF(14)));
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(16)))) {       // 一次下电电压
        gPdu[unit].SetParamByCmd(PDU_CMD_DOWN_VOLT, (float)VALU16(DISPLAY_BUFF(16))); // 已是0.01V单位
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(22)))) {       // 电量（京硅180AH 本周期输出电量）
        JinGuiTriggerEnergySet(unit, VALU32(DISPLAY_BUFF(22))); // kWh×100 原值；仅登记，由 JinGuiTask 串行下发（不持久化、不校验）
        DISPLAY_ENTER_FLAG = 0;
    }

    // 非编辑态（m_EnterStatus != 3）：把 gPdu 当前值载入 DISPLAY_BUFF 供显示（编辑期间不刷新，避免覆盖正在编辑的值）
    if (_display->m_EnterStatus != 3) {
        PduLoadToBuff(_display, unit);
    }
    return 0;
}

// 把 gPdu[unit] 当前字段载入 DISPLAY_BUFF（编辑前刷新）
static void PduLoadToBuff(Display *_display, uint8_t unit)
{
    float v;
    gPdu[unit].GetParamByCmd(PDU_CMD_NAME, &v);   DISPLAY_BUFF(0) = (uint8_t)(v > 0 ? v - 1 : 0); // name协议值(1~52)→列表0基索引
    gPdu[unit].GetParamByCmd(PDU_CMD_AUTH, &v);   DISPLAY_BUFF(1) = (uint8_t)v;
    gPdu[unit].GetParamByCmd(PDU_CMD_USAGE, &v);  DISPLAY_BUFF(2) = (uint8_t)v;
    gPdu[unit].GetParamByCmd(PDU_CMD_DOWN_TYPE, &v); DISPLAY_BUFF(3) = (uint8_t)v;
    gPdu[unit].GetParamByCmd(PDU_CMD_CUTOFF, &v); // 日期按位返回 YYYYMMDD
    {
        uint32_t date = *(uint32_t*)&v;
        uint16_t year  = (uint16_t)(date / 10000);
        uint8_t  month = (uint8_t)((date / 100) % 100);
        uint8_t  day   = (uint8_t)(date % 100);
        VALU16(DISPLAY_BUFF(4)) = year;
        VALU16(DISPLAY_BUFF(6)) = month;
        VALU16(DISPLAY_BUFF(8)) = day;
    }
    gPdu[unit].GetParamByCmd2(PDU2_CMD_BATTKWH, &v); VALU16(DISPLAY_BUFF(10)) = (uint16_t)v; // 定点整数，%F.1kWh 显示处理
    /* 过流阈值(3005H)：非编辑态显示"空开读回值"（gJinGuiData[].ocProtect，由京硅轮询 0x03 读 3005H 写入），
       不再显示本机设定值；编辑态因本函数整体不被调用而停止加载，保留用户正在修改的值。
       注：首次上电尚未读回时为 0.00A，读回一次后即显示空开实际值。 */
    if (unit < JINGUI_TOTAL_USER) VALU16(DISPLAY_BUFF(12)) = gJinGuiData[unit].ocProtect;  // 空开读回值 0.01A，%F.2A 显示
    else { gPdu[unit].GetParamByCmd(PDU_CMD_OC_THD, &v); VALU16(DISPLAY_BUFF(12)) = (uint16_t)v; }
    gPdu[unit].GetParamByCmd(PDU_CMD_DOWN_TIME, &v); VALU16(DISPLAY_BUFF(14)) = (uint16_t)v; // 一次下电时间(分)
    gPdu[unit].GetParamByCmd(PDU_CMD_DOWN_VOLT, &v); VALU16(DISPLAY_BUFF(16)) = (uint16_t)v; // 已是0.01V单位，%F.2V直接显示
    if (unit < JINGUI_TOTAL_USER) VALU32(DISPLAY_BUFF(22)) = gJinGuiData[unit].energy; // 京硅本周期电量 kWh×100（非编辑态载入，%F.2kWh 显示）
}

// 定时/免责时段 active：时段索引取自 DISPLAY_BUFF(0)（由 itemPduTimingMenu 初始化 + 全局 gPduSlotIdx 记忆）
uint8_t PduTimingActiv(Display *_display)
{
    /* 目标配电单元：本屏不显示"选路"行，故沿用上层"配电单元设置"屏
       (PduSetActiv)中选路行记入的全局 gPduMenuUnit(0~PDU_UNIT_COUNT-1)，
       越界时兜底为第1路 */
    uint8_t unit = gPduMenuUnit;
    if (unit >= PDU_UNIT_COUNT) unit = 0;
    bool isDisclaimer = (_display->getCurScreen() == &pPduDisclaimerMenu);

    uint8_t slot = DISPLAY_BUFF(0);      // 时段索引(0~4)，由"时段选择 %l"行维护
    if (slot >= 5) slot = 0;
    gPduSlotIdx = slot;                  // 记录当前时段，供下次进入界面初始化

    // 逐行保存：仅当某行被确认(Enter)时，将该行 DISPLAY_BUFF 写回 gPdu。
    // SetParamByCmd2 -> setPara 仅标 dirty，落盘由主循环 tickCommitCountdown / 长按 Enter 统一提交。
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(1)))) {        // 使能
        gPdu[unit].SetScheduleEn(isDisclaimer, slot, DISPLAY_BUFF(1));
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(2)))) {        // 起始时间(时:分)
        uint8_t hour   = DISPLAY_BUFF(2);
        uint8_t minute = DISPLAY_BUFF(3);
        float vs = (float)((uint16_t)hour << 8 | minute);       // 时<<8|分
        if (isDisclaimer) gPdu[unit].SetParamByCmd2((uint8_t)(PDU2_CMD_DISCL_S0 + slot*2), vs);
        else              gPdu[unit].SetParamByCmd2((uint8_t)(PDU2_CMD_TIMING_S0 + slot*2), vs);
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(4)))) {        // 时长(分)
        float vd = (float)VALU16(DISPLAY_BUFF(4));
        if (isDisclaimer) gPdu[unit].SetParamByCmd2((uint8_t)(PDU2_CMD_DISCL_D0 + slot*2), vd);
        else              gPdu[unit].SetParamByCmd2((uint8_t)(PDU2_CMD_TIMING_D0 + slot*2), vd);
        DISPLAY_ENTER_FLAG = 0;
    }

    // 非编辑态（m_EnterStatus != 3）：把该时段当前值载入 DISPLAY_BUFF 供显示（编辑期间不刷新，避免覆盖正在编辑的值）
    if (_display->m_EnterStatus != 3) {
        uint8_t en = 0; float vs, vd;
        gPdu[unit].GetScheduleEn(isDisclaimer, slot, &en);
        DISPLAY_BUFF(1) = en ? 1 : 0;
        if (isDisclaimer) {
            gPdu[unit].GetParamByCmd2((uint8_t)(PDU2_CMD_DISCL_S0 + slot*2), &vs);
            gPdu[unit].GetParamByCmd2((uint8_t)(PDU2_CMD_DISCL_D0 + slot*2), &vd);
        } else {
            gPdu[unit].GetParamByCmd2((uint8_t)(PDU2_CMD_TIMING_S0 + slot*2), &vs);
            gPdu[unit].GetParamByCmd2((uint8_t)(PDU2_CMD_TIMING_D0 + slot*2), &vd);
        }
        uint16_t packed = (uint16_t)vs;                     // GetParamByCmd2 返回 (时<<8)|分 打包值
        DISPLAY_BUFF(2) = (uint8_t)((packed >> 8) & 0xFF);  // 时（bit15~8）
        DISPLAY_BUFF(3) = (uint8_t)(packed & 0xFF);         // 分（bit7~0）
        VALU16(DISPLAY_BUFF(4)) = (uint16_t)vd;
    }
    return 0;
}

// ==================== 电池下电对应DO路 active ====================
// DISPLAY_BUFF(0)=选中的DO路索引(0~4)；仅当该行被确认(Enter)时才写入
// 全局 gBattDownCh(供YDT1363上报)并持久化到Flash
uint8_t BattDownChActiv(Display *_display)
{
    // 逐行保存：仅当选中行被确认(Enter)时，才写回全局+Flash
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(0)))) {
        uint8_t slot = DISPLAY_BUFF(0);
        if (slot > 4) slot = 1;         // 越界兜底第2路
        gBattDownChIdx = slot;
        SetBattDownCh(slot);            // 更新全局 gBattDownCh + 写入 Flash
        DISPLAY_ENTER_FLAG = 0;
    }

    // 非编辑态：把当前值 gBattDownChIdx 载入 DISPLAY_BUFF(0) 供显示
    // （编辑期间不刷新，避免覆盖正在编辑的值）
    if (_display->m_EnterStatus != 3) {
        DISPLAY_BUFF(0) = gBattDownChIdx;
    }
    return 0;
}

// ==================== user distribution active ====================
// UserPduClassify() implemented in MenuItem.cpp (GBK file, plain Chinese keywords).
uint8_t UserPduActiv(Display *_display)
{
    uint8_t navIdx = DISPLAY_BUFF(0);
    if (navIdx >= 7) navIdx = 0;
    gUserPduIdx = navIdx;

    uint32_t sumA = 0;   // current sum, 0.1A
    uint32_t sumE = 0;   // energy sum, kWh*100
    for (uint8_t i = 0; i < PDU_UNIT_COUNT; i++) {
        if (UserPduClassify(i) == navIdx) {
            sumA += gJinGuiData[i].val_a;
            sumE += gJinGuiData[i].energy;
        }
    }
    VALU16(DISPLAY_BUFF(1)) = (sumA > 0xFFFFu) ? 0xFFFFu : (uint16_t)sumA;
    VALU32(DISPLAY_BUFF(3)) = sumE;
    return 0;
}

