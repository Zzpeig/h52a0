// ============================================================================
// MenuItemCore.cpp 鈥?B绫诲唴瀹癸紙涓嶅惈涓枃瀛楃涓诧級
// 瀵瑰簲 MenuItem.cpp 涓笉鍖呭惈浠讳綍涓枃瀛楃涓茬殑鎵€鏈夊畾涔夛紝绉诲嚭浠ョ缉鍑?MenuItem.cpp 浣撶Н
// 涓?MenuItem.cpp锛堝紑鍙戯級/ MenuItem_m.cpp锛堢紪璇戯級鍏卞悓閾炬帴
// ============================================================================

#include "./BSP/MENUITEMCTRL/menuItemCtrl.h"
#include "./BSP/MacroCtrDef.h"
#include "resource.h"
#include "./BSP/ParaLog/ParaLog.h"
#include "./BSP/RunMon/RunMon.h"
#include "InitAllFunAndPara.h"
#include "PeakShavingManager.h"
#include "PeakFlashImport.h"
#include "PowerDistribution/PowerDistributionUnit.h"
#include "../JinGuiSwitch/JinGuiSwitch.h"
#include "MenuItemCore.h"

// 鍓嶅悜澹版槑锛欸etItemLine 瀹氫箟浜?MenuActive.cpp锛堝叏灞€鍑芥暟锛屾湭鍦ㄥご鏂囦欢瀵煎嚭锛?
extern bool GetItemLine(Display *_display, uint8_t *pLineIndex);

// ==================== Item 鎸囬拡澹版槑 ====================

Item *pPASSWORD;

Item *pChangePwdMenu = NULL;

Item *pDcdcMenu = NULL;	// 棣栭〉棣栬椤规寚閽?
Item *pMainMenu = NULL; // 涓昏彍鍗曢〉棣栬鎸囬拡
Item *pCalibrationMenu = NULL; 	// 鏍″噯椤甸琛屾寚閽?
Item *pNewCalibMenu = NULL;      // 鏂版牎鍑嗛〉锛堢‖浠剁疆闆?鍗曠偣澧炵泭锛夐琛屾寚閽?
Item *pSmrMenu = NULL; 	// 鏁存祦妯″潡
Item *pPVMenu = NULL; 	// 鏁存祦妯″潡
Item *pACMenu = NULL;   // 浜ゆ祦閰嶇數
Item *pJinGuiMenu = NULL; // 鏅鸿兘绌哄紑
Item *pPduSetMenu = NULL;         // 閰嶇數鍗曞厓璁剧疆锛堥€夎矾 + 鍗曞厓鍙傛暟锛屽凡鍚堝苟锛?
Item *pPduTimingMenu = NULL;      // 瀹氭椂鏃舵璁剧疆
Item *pPduDisclaimerMenu = NULL;  // 鍏嶈矗鏃舵璁剧疆
Item *pUserPduMenu = NULL;        // user distribution menu
uint8_t gPduMenuUnit = 0;         // 褰撳墠閫変腑鐨勯厤鐢靛崟鍏冪储寮?0~PDU_UNIT_COUNT-1)
uint8_t gPduSlotIdx  = 0;         // 褰撳墠閫変腑鐨勫畾鏃?鍏嶈矗鏃舵绱㈠紩(0~4)
uint8_t gUserPduIdx  = 0;         // user type index (0-6)
Item *pTestMenu = NULL; 	// 鏁存祦妯″潡
Item *pRtAlarmMenu = NULL;
Item *pHistoryMenu = NULL;//
Item *p4GModeMenu = NULL;  //4G鎿嶄綔鐣岄潰
Item *p4GParamSetMenu = NULL;  //4G鍙傛暟璁剧疆鐣岄潰
Item *pSleepSetMenu    = NULL;  //浼戠湢鍙傛暟璁剧疆鐣岄潰
Item *pModuleLimitMenu = NULL;  //鏁存祦妯″潡闄愭祦瀛愯彍鍗?
Item *pParaOpLogMenu = NULL;   // 鎿嶄綔鏃ュ織椤?
Item *pUsbExportMenu = NULL;       // U鐩樺鍑洪€夋嫨鑿滃崟
Item *pSetTimeMenu = NULL;         // 鏃堕棿璁剧疆鑿滃崟
Item *pPeakShavingMenu = NULL;      // 閿欏嘲鐢ㄧ數涓昏彍鍗?
Item *pPeakSlotMenu    = NULL;      // 閿欏嘲鏃舵琛ㄧ紪杈戝瓙鑿滃崟
Item *pPeakStatsMenu   = NULL;      // 閿欏嘲缁熻淇℃伅瀛愯彍鍗?
Item *pPeakDateMenu   = NULL;       // 閿欏嘲鏃ユ湡娈佃缃瓙鑿滃崟
Item *pPeakImportMenu  = NULL;      // 閿欏嘲鏃舵琛ㄥ鍏ュ瓙鑿滃崟
Item *pParafatImportMenu = NULL;     // Parafat鍙傛暟U鐩樺鍏ュ瓙鑿滃崟
Item *pPduImportMenu = NULL;         // 閰嶇數鍗曞厓鍙傛暟U鐩樺鍏ュ瓙鑿滃崟
Item *pRestoreDefaultMenu = NULL;    // 鎭㈠榛樿鍊艰彍鍗曪紙鎿﹂櫎鎵€鏈夊弬鏁板煙锛?
Item *pNetSetMenu = NULL;            // 鏈満缃戠粶璁剧疆椤碉紙IP/鎺╃爜/缃戝叧锛?
Item *pSnmpAcctMenu = NULL;          // SNMP 璐︽埛璁剧疆椤碉紙璐︽埛/trap鐩爣IP/浣胯兘锛?
Item *pSnmpPwdMenu = NULL;           // SNMP 璐︽埛瀵嗙爜椤碉紙N15锛?2 瀛楃杈撳叆锛?
Item *pSnmpCommMenu = NULL;          // SNMP 鍥綋瀛?鍏卞瓨璁剧疆椤碉紙N16锛?
Item *pSysCfgMenu = NULL;            // 绯荤粺閰嶇疆涓昏彍鍗曪紙涓?鍙傛暟璁剧疆"鍚岀骇锛?
Item *pLogMenu = NULL;               // 鍘嗗彶璁板綍涓昏彍鍗曪紙涓?鍙傛暟璁剧疆"鍚岀骇锛?
Item *pUsbUpgradeMenu = NULL;         // U鐩樺崌绾у瓙鑿滃崟
Item *pUsbOpMenu = NULL;              // U鐩樻搷浣滅埗鑿滃崟
Item *pUsbImportUpgradeMenu = NULL;   // U鐩樺鍏?鍗囩骇瀛愯彍鍗?



Item *pPrio1AlarmMenu = NULL;//绛夌骇1鍛婅
Item *pPrio2AlarmMenu = NULL;//绛夌骇2鍛婅
Item *pPrio3AlarmMenu = NULL;//绛夌骇2鍛婅

Item *pSetPrioAlarmMenu = NULL;//鍛婅绛夌骇璁剧疆
Item *pSetAlarmThdMenu = NULL;//鍛婅闃€鍊艰缃?
Item *pSetDiAlarmMenu = NULL;//鍛婅闃€鍊艰缃?
Item *pDryContactMenu = NULL;
Item *pDryContactTypeMenu = NULL;
Item *pDryContactRuleMenu = NULL;

Item *pSetPrioACAlarmMenu   = NULL;//浜ゆ祦鍛婅绛夌骇璁剧疆
Item *pSetPrioDCAlarmMenu   = NULL;//鐩存祦鍛婅绛夌骇璁剧疆
Item *pSetPrioBatAlarmMenu  = NULL;//鐢垫睜鍛婅绛夌骇璁剧疆
Item *pSetPrioModuleAlarmMenu  = NULL;//妯″潡鍛婅绛夌骇璁剧疆
Item *pSetPrioMonitorAlarmMenu = NULL;//鐩戞帶鍛婅绛夌骇璁剧疆
Item *pSetPrioSwitchAlarmMenu  = NULL;//鏅鸿兘寮€鍏冲憡璀︾瓑绾ц缃?



Item *pSetPbManagerMenu = NULL;//閾呴吀鐢垫睜绠＄悊璁剧疆

Item *pSetPbEqualParaMenu = NULL;
Item *pSetPbLimitParaMenu = NULL;
Item *pSetBattParaMenu = NULL;
Item *pSetTestParaMenu = NULL;



Item *pParamSetMenu = NULL;          // 鍙傛暟璁剧疆椤?
Item *pAlarmSetMenu = NULL;          // 鍛婅璁剧疆瀛愰〉
Item *pPbBatterySetMenu = NULL;      // 閾呴吀鐢垫睜璁剧疆瀛愰〉
Item *pSetSocSohMenu = NULL;         // SOC/SOH璁剧疆瀛愰〉
Item *pDownElectricParaMenu = NULL;
Item *pBaseDownElectricParaMenu = NULL;
Item *pExternDownElectricParaMenu = NULL;
Item *pBattDownChMenu = NULL;       // 鐢垫睜涓嬬數瀵瑰簲DO璺€夋嫨灞?
uint8_t gBattDownChIdx = 1;         // 鐢垫睜涓嬬數鑿滃崟閫変腑绱㈠紩(0~4)锛岄粯璁?=绗?璺?涓庡崗璁師SECOND_DOWN涓€鑷?



Item *pRunLogMenu       = NULL;  // 杩愯璁板綍椤?
Item *pEventLogMenu     = NULL;  // 浜嬩欢璁板綍椤?
Item *pSysInfoMenu      = NULL;  // 绯荤粺淇℃伅椤?
Item *pBatTestLogMenu   = NULL;  // 娴嬭瘯璁板綍椤?
Item *pRunMonSetMenu    = NULL;  // 鐩戞帶璁剧疆椤?
Item *pMonVarSelMenu    = NULL;  // 鍛ㄦ湡鍙橀噺閫夋嫨瀛愰〉
Item *pEventVarSelMenu  = NULL;  // 浜嬩欢鍙橀噺閫夋嫨瀛愰〉

// 璁板綍娓呴櫎鑿滃崟
Item *pRecordClearMenu        = NULL;  // 璁板綍娓呴櫎鍒楄〃椤?
Item *pRecordClearWarnMenu    = NULL;  // 鍛婅璁板綍娓呴櫎纭椤?
Item *pRecordClearRunMenu     = NULL;  // 杩愯璁板綍娓呴櫎纭椤?
Item *pRecordClearEventMenu   = NULL;  // 浜嬩欢璁板綍娓呴櫎纭椤?
Item *pRecordClearParaOpMenu  = NULL;  // 鎿嶄綔鏃ュ織娓呴櫎纭椤?



Display display(&pDcdcMenu, &pMainMenu);	//娉ㄥ唽棣栭〉涓庤彍鍗?


// ==================== 闈炰腑鏂囧瓧绗︿覆鏁扮粍 ====================

const uint8_t *workModList3[] = {(const uint8_t *)"  ", (const uint8_t *)"CL", NULL};
const uint8_t *workModList4[] = {(const uint8_t *)"  ", (const uint8_t *)"SL", NULL};
void *Worklis[] = {workModList, Work_AC_Mode_Cur_List, workModList2, workModList3, workModList4};


// ==================== 鏁存祦妯″潡 void* 鍖呰 ====================

void *Workstatuslist[]={limtCurlist,swlist};
void *SwitchModule[]={ &swlist[0]};
void *PhaseListWrapper[]={phaseList};


// ==================== 鍏辩敤寮€鍏冲垪琛?void* 鍖呰 ====================

void *OnOfflist[]={onofflist};


// ==================== 閿欏嘲鐢ㄧ數 void* 鍖呰 ====================

void *PeakSlotStateList[] = {peakSlotStateList};
void *PeakActionList[] = {peakActionList};
void *PeakSchedList[] = {peakSchedList};
const uint8_t * peakQuarterList[] = {(const uint8_t *)":00",(const uint8_t *)":15",(const uint8_t *)":30",(const uint8_t *)":45",NULL};
void *PeakQuarterList[] = {peakQuarterList};

void *PeakImportStateList[] = {peakImportStateList};
void *PeakImportActList[] = { peakImportActList };

void *ParafatImportActList[] = { parafatImportActList };

void *ConnetStatusList[]={connetStatusList};


// ==================== 4G妯″潡鐩稿叧 ====================

u8 *imeilist[]={(u8 *)&gNetCo.IMEINUM[0]};
void *IMEICode[]={imeilist,NULL};


// ==================== 鏍″噯鐩稿叧 void* 鍖呰 ====================

void *CalibList[] = {caliblist};

void *NewCalibList[] = {newCalibList};
void *CalibZeroStateList[]= {calibZeroStateList};

const uint8_t *ordlist[] = {(const uint8_t *)"step0",(const uint8_t *)"step1", (const uint8_t *)"step2",(const uint8_t *)"step3",NULL};
void *OrdList[] = {ordlist};


// ==================== 娴嬭瘯椤甸潰鐩稿叧 ====================

void *BattTypelist[]={batttypelist};

const uint8_t * languagelist[]={(const uint8_t *)"CN",(const uint8_t *)"EN",(const uint8_t *)"RU",(const uint8_t *)"FT",NULL};
void *Languagelist[]={languagelist};


// ==================== 鍛婅鐩稿叧闈炰腑鏂囨暟缁?====================

const uint8_t * numberList[] = { (const uint8_t *)"0",(const uint8_t *)"1",(const uint8_t *)"2",(const uint8_t *)"3",(const uint8_t *)" ",NULL};

const uint8_t *recordUnvail1[]	= {(const uint8_t *)"no record"	,NULL};
const uint8_t *recordUnvail2[]	= {(const uint8_t *)" ",NULL};

const uint8_t *alarmStatuList[] = {(const uint8_t *)"happen",(const uint8_t *)"recover"	,NULL};

void *AlarmDisplayList[]={acAlarmList,numberList};

// 淇″彿瑙﹀彂鏂瑰紡鍒楄〃
void *DiTriggerList[]={diTriggerList};

// DI鍛婅鍒楄〃
const uint8_t * diAlarmList[] = {(const uint8_t *)"DI1",(const uint8_t *)"DI2",(const uint8_t *)"DI3",(const uint8_t *)"DI4",
                                 (const uint8_t *)"DI5",(const uint8_t *)"DI6",(const uint8_t *)"DI7",(const uint8_t *)"DI8",
                                 (const uint8_t *)"DI9",(const uint8_t *)"DI10",NULL};
void * DiAlarmList[]={diAlarmList};


// ==================== 鍛婅绛夌骇鐩稿叧 void* 鍖呰 ====================

void * PrioAlarmList[]={prioAlarmList};
void *ModuleAlarmList[]={moduleAlarmList};
void *MonitorAlarmList[]={monitorAlarmList};


// ==================== 閾呴吀鐢垫睜绠＄悊 void* 鍖呰 ====================

void *ChangeModeList[] = {changeModeList};
void *LimitCurModeList[] = {limitCurModeList};


// ==================== 涓嬬數鑿滃崟 void* 鍖呰 ====================

void *DownModeList[] = {downModeList};


// ==================== 瀵嗙爜杈撳叆 ====================

const u8 *PassWordList[]={(const u8 *)"0",(const u8 *)"1",(const u8 *)"2",(const u8 *)"3",(const u8 *)"4",
										      (const u8 *)"5",(const u8 *)"6",(const u8 *)"7",(const u8 *)"8",(const u8 *)"9",
										      (const u8 *)"*",(const u8 *)"*",NULL,

};

void *PassList[]={PassWordList,PassWordList,PassWordList,PassWordList};


// ==================== 鏉冮檺鐘舵€佸垪琛?====================

void *authStatusList[] = {authStatusTexts};

void *changePwdList[]={ChangePwdList};


// ==================== SOC/SOH 璁剧疆 void* 鍖呰 ====================

const uint8_t *setChList[] = {
    (const uint8_t *)"1", (const uint8_t *)"2",
    (const uint8_t *)"3", (const uint8_t *)"4", NULL};
void *SetChList[]={setChList};


// ==================== 鎵╁睍涓嬬數 void* 鍖呰 ====================

void *OnOffDnArrayList[] = {onOffDnList};


// ==================== 鐩戞帶璁剧疆 void* 鍖呰 ====================

void *OnoffRunMonList[]={onoffList_mon};


// ==================== 涓嬬數鑿滃崟 Item 鎸囬拡 ====================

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


// ==================== 鍗忚鍛婅鐩稿叧 extern ====================


// ==================== 娴嬭瘯椤甸潰 ====================

uint8_t itemTestMenu(Display *_display)        //娴嬭瘯
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,20);
	   DISPLAY_BUFF(2)=15;
	DISPLAY_BUFF(3)=CurrentLanguage;
	 pTestMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pTestMenu, (uint8_t *)"Bee   %l",      OnOfflist,   ADDR8( DISPLAY_BUFF(0)),  MODIFI_PARA);
	  DISPLAY_ITEM(NULL,      (uint8_t *)"DO    %l",      OnOfflist,   ADDR8( DISPLAY_BUFF(1)), MODIFI_PARA);
	  DISPLAY_ITEM(NULL,      (uint8_t *)"DI    %D",    ADDR8( DISPLAY_BUFF(2)),  NULL,MODIFI_PARA);//2 3 4 5
		DISPLAY_ITEM(NULL,      (uint8_t *)"Language    %l", Languagelist,ADDR8( DISPLAY_BUFF(3)),MODIFI_PARA);//涓€佽嫳銆佷縿
	  DISPLAY_ITEM_END(NULL); // 缁撴潫

	  return 0;
}


// ==================== 鍛婅浼樺厛绾ц缃?wrapper 鍑芥暟 ====================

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


// ==================== 瀹炴椂鍛婅鏄剧ず ====================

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


// ==================== 鍘嗗彶鍛婅 ====================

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


// ==================== 鎿嶄綔鏃ュ織鍚嶈〃鏌ヨ〃鍑芥暟 ====================

// 閿欏嘲鍙傛暟鍚嶈〃鏌ヨ〃锛堢储寮?= PeakShavingManager.h ID锛?~8锛涘叾浣欎笉璁版棩蹇楋級
const uint8_t* PeakOpLog_GetName(uint8_t id, uint8_t pos)
{
    if (pos > 3) pos = 0;
    if (id < 1 || id > 8) return NULL;
    return peakOpLogNameTable[id][pos];
}

// 娉ㄥ唽榛樿鍛藉悕绌洪棿鍚嶈〃锛堜富 + 閿欏嘲 + 閰嶇數鍗曞厓锛夛紝鍒濆鍖栨椂璋冪敤涓€娆?
void ParaOpLog_RegisterDefaultTables(void)
{
    ParaOpLog_RegisterNs(OPLOG_NS_MAIN, MainOpLog_GetName);
    ParaOpLog_RegisterNs(OPLOG_NS_PEAK, PeakOpLog_GetName);
    ParaOpLog_RegisterNs(OPLOG_NS_PDU,  PduOpLog_GetName);   // 閰嶇數鍗曞厓鍙傛暟锛?2璺?5妲斤級
    ParaOpLog_RegisterNs(OPLOG_NS_SYS,  SysOpLog_GetName);   // 绯荤粺绾т簨浠讹紙鍙傛暟瀵煎叆绛夛級
    // 娉ㄦ剰锛歅araLog.cpp 鐨?鑷鑷～ LUT"鍙鐩?MAIN / PEAK锛孲YS 涓?PDU 涓€鏍峰繀椤诲湪杩欓噷鏄惧紡娉ㄥ唽锛?
    //       鍚﹀垯璇ュ懡鍚嶇┖闂寸殑鏃ュ織浼氭暣鐗囨樉绀?鏈煡鍙傛暟"銆?
}


// ==================== 鎿嶄綔鏃ュ織椤甸潰 ====================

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


// ==================== 涓嬬數鑿滃崟 wrapper 鍑芥暟 ====================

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


// ==================== 鎵╁睍涓嬬數鑿滃崟 wrapper 鍑芥暟 ====================

// 涓€娆′笅鐢垫墿灞曞弬鏁?
uint8_t itemFistExternDownElectricParaMenu(Display *_display)
{
    return itemExternDownElectricParaMenu_common(_display, &pFirstExternDownElectricParaMenu);
}

uint8_t wrapper_FistExternDownParaMenu(Display *_display)
{
    return itemFistExternDownElectricParaMenu(_display);
}

// 浜屾涓嬬數鎵╁睍鍙傛暟
uint8_t itemSecondExternDownElectricParaMenu(Display *_display)
{
    return itemExternDownElectricParaMenu_common(_display, &pSecondExternDownElectricParaMenu);
}

uint8_t wrapper_SecondExternDownParaMenu(Display *_display)
{
    return itemSecondExternDownElectricParaMenu(_display);
}

// 涓夋涓嬬數鎵╁睍鍙傛暟
uint8_t itemThirdExternDownElectricParaMenu(Display *_display)
{
    return itemExternDownElectricParaMenu_common(_display, &pThirdExternDownElectricParaMenu);
}

uint8_t wrapper_ThirdExternDownParaMenu(Display *_display)
{
    return itemThirdExternDownElectricParaMenu(_display);
}

// 鍥涙涓嬬數鎵╁睍鍙傛暟
uint8_t itemFourthExternDownElectricParaMenu(Display *_display)
{
    return itemExternDownElectricParaMenu_common(_display, &pFourthExternDownElectricParaMenu);
}

uint8_t wrapper_FourthExternDownParaMenu(Display *_display)
{
    return itemFourthExternDownElectricParaMenu(_display);
}

// 浜旀涓嬬數鎵╁睍鍙傛暟
uint8_t itemFifthExternDownElectricParaMenu(Display *_display)
{
    return itemExternDownElectricParaMenu_common(_display, &pFifthExternDownElectricParaMenu);
}

uint8_t wrapper_FifthExternDownParaMenu(Display *_display)
{
    return itemFifthExternDownElectricParaMenu(_display);
}


// ==================== 杩愯璁板綍椤甸潰 ====================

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


// ==================== 浜嬩欢璁板綍椤甸潰 ====================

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

// ==================== 娴嬭瘯璁板綍椤甸潰 ====================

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


// ==================== 灞忓箷娉ㄥ唽琛?====================

/**
 *@brief	 灞忓箷娉ㄥ唽鍑芥暟闆嗗悎
 *@param	 缁撴瀯浣撳唴瀹癸紙灞忓箷鎸囬拡 灞忓箷鏄剧ず鍑芥暟 灞忓箷鏁版嵁鏇存柊澶勭悊鍑芥暟锛?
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
		&pSysCfgMenu,   itemSysCfgMenu,   NULL,     // 绯荤粺閰嶇疆锛堜笌鍙傛暟璁剧疆鍚岀骇锛?
		&pLogMenu,      itemLogMenu,      NULL,     // 鍘嗗彶璁板綍锛堜笌鍙傛暟璁剧疆鍚岀骇锛?
		&pAlarmSetMenu, itemAlarmSetMenu, NULL,
		&pPbBatterySetMenu, itemPbBatterySetMenu, NULL,
		&pCalibrationMenu,itemCalibrationMenu, calibrationFunc,
    &pNewCalibMenu, itemNewCalibMenu, newCalibActive,
    &pSmrMenu, itemSmrMenu, moduleActiv,
    &pPVMenu, itemPVMenu, modulePVActiv,
		&pTestMenu, itemTestMenu,testActiv,
		&pRtAlarmMenu,itemRtAlarmMenu,NULL,
		&pSetPrioAlarmMenu,itemSetPrioAlarmMenu,NULL,

		&pPrio1AlarmMenu, wrapper_Prio1ShowAlarm, wrapper_Prio1ShowRealTimeAlarm,//缁戝畾涓€绾у憡璀︽樉绀?
		&pPrio2AlarmMenu, wrapper_Prio2ShowAlarm, wrapper_Prio2ShowRealTimeAlarm,//缁戝畾浜岀骇鍛婅鏄剧ず
		&pPrio3AlarmMenu, wrapper_Prio3ShowAlarm, wrapper_Prio3ShowRealTimeAlarm,//缁戝畾涓夌骇鍛婅鏄剧ず



    &pSetPrioACAlarmMenu,       wrapper_SetPrioACPrioAlarmMenu,       wrapper_SetPrioACAlarm,
		&pSetPrioDCAlarmMenu,       wrapper_SetPrioDCPrioAlarmMenu,       wrapper_SetPrioDCAlarm,
		&pSetPrioBatAlarmMenu,      wrapper_SetPrioBatPrioAlarmMenu,      wrapper_SetPrioBatAlarm,
	  &pSetPrioModuleAlarmMenu,   wrapper_SetPrioModulePrioAlarmMenu,   wrapper_SetPrioModuleAlarm,
		&pSetPrioMonitorAlarmMenu,  wrapper_SetPrioMonitorPrioAlarmMenu,  wrapper_SetPrioMonitorAlarm,
		&pSetPrioSwitchAlarmMenu,   wrapper_SetPrioSwitchPrioAlarmMenu,   wrapper_SetPrioSwitchAlarm,


		&pHistoryMenu,           itemHistoryMenu,       ShowHistoryAlarm,  //鍘嗗彶鍛婅
		&pParaOpLogMenu,         itemParaOpLogMenu,     ShowParaOpLog,     //鎿嶄綔鏃ュ織
    &pUsbExportMenu,         itemUsbExportMenu,     ShowUsbExportSelect,    //U鐩樺鍑洪€夋嫨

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
    &pPduImportMenu,                 itemPduImportMenu,      SetPduImportActive,   //閰嶇數鍗曞厓鍙傛暟瀵煎叆
    &pRestoreDefaultMenu,            itemRestoreDefaultMenu, SetRestoreDefaultActive, //鎭㈠榛樿鍊?鎿﹂櫎鎵€鏈夊弬鏁板煙)
    &pNetSetMenu,                    itemNetSetMenu,         SetNetSetActive,      //鏈満缃戠粶(IP/鎺╃爜/缃戝叧)
    &pSnmpAcctMenu,                  itemSnmpAcctMenu,       SetSnmpAcctActive,    //SNMP璐︽埛(trap鐩爣IP/浣胯兘)
    &pSnmpPwdMenu,                   itemSnmpPwdMenu,        SetSnmpPwdActive,     //SNMP璐︽埛瀵嗙爜(N15)
    &pSnmpCommMenu,                  itemSnmpCommMenu,       SetSnmpCommActive,    //SNMP鍥綋瀛?鍏卞瓨(N16)
    &pUsbUpgradeMenu,                itemUsbUpgradeMenu,     UsbUpgradeActiv,     //U鐩樺崌绾?
    &pUsbOpMenu,                     itemUsbOpMenu,          NULL,                //U鐩樻搷浣滅埗鑿滃崟
    &pUsbImportUpgradeMenu,          itemUsbImportUpgradeMenu, NULL,              //U鐩樺鍏?鍗囩骇瀛愯彍鍗?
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

    // 璁板綍娓呴櫎锛堢鐞嗗憳鏉冮檺锛岃繘鍏ョ敱 KeyEnterGateCb 鎷︽埅锛?
    &pRecordClearMenu,      itemRecordClearMenu,      NULL,
    &pRecordClearWarnMenu,  itemRecordClearWarnMenu,  ClearWarnLogActiv,
    &pRecordClearRunMenu,   itemRecordClearRunMenu,   ClearRunLogActiv,
    &pRecordClearEventMenu, itemRecordClearEventMenu, ClearEventLogActiv,
    &pRecordClearParaOpMenu,itemRecordClearParaOpMenu,ClearParaOpLogActiv,
		NULL
	};


// ==================== 椤甸潰鍒ゆ柇鍑芥暟 ====================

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

            // 璁板綍娓呴櫎锛堢鐞嗗憳鏉冮檺锛?
            curScreen == &pRecordClearMenu ||
            curScreen == &pRecordClearWarnMenu ||
            curScreen == &pRecordClearRunMenu ||
            curScreen == &pRecordClearEventMenu ||
            curScreen == &pRecordClearParaOpMenu );//||

            // 閰嶇數鍗曞厓璁剧疆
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

// ==================== 閰嶇數鍗曞厓璁剧疆鑿滃崟 ====================
// 鍒楄〃涓枃鏁版嵁鍦?MenuItem.cpp锛圙BK锛夊畾涔夛紝姝ゅ浠呭紩鐢?extern 鐨?void* 鍖呰锛堣 MenuItemCore.h锛?

static void PduLoadToBuff(Display *_display, uint8_t unit);   // 鍓嶇疆澹版槑锛堜緵涓嬫柟 PduSetActiv 璋冪敤锛?

// 鍚堝苟灞?active锛氶€夎矾(buff20) + 璇ュ崟鍏冨弬鏁板洖鍐?buff0~17)
uint8_t PduSetActiv(Display *_display)
{
    // 閫夎矾锛氭妸褰撳墠鍒楄〃閫変腑鍊?0鍩鸿矾鍙?鍚屾鍒板叏灞€鍗曞厓绱㈠紩
    gPduMenuUnit = DISPLAY_BUFF(20);
    if (gPduMenuUnit >= PDU_UNIT_COUNT) gPduMenuUnit = 0;

    uint8_t unit = gPduMenuUnit;

    // 閫愯淇濆瓨锛氫粎褰撴煇琛岃纭(Enter)鏃讹紝灏嗚琛?DISPLAY_BUFF 鍐欏洖 gPdu銆?
    // SetParamByCmd -> setPara 浠呮爣 dirty锛岃惤鐩樼敱涓诲惊鐜?tickCommitCountdown / 闀挎寜 Enter 缁熶竴鎻愪氦銆?
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(0)))) {        // 鍚嶇О
        gPdu[unit].SetParamByCmd(PDU_CMD_NAME, (float)(DISPLAY_BUFF(0) + 1)); // 鍒楄〃0鍩虹储寮曗啋name鍗忚鍊?1~52)
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(1)))) {        // 涓婄數鎺堟潈
        gPdu[unit].SetParamByCmd(PDU_CMD_AUTH, (float)DISPLAY_BUFF(1));
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(2)))) {        // 鍗曞厓鐢ㄩ€?
        gPdu[unit].SetParamByCmd(PDU_CMD_USAGE, (float)DISPLAY_BUFF(2));
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(3)))) {        // 涓嬬數绫诲瀷
        gPdu[unit].SetParamByCmd(PDU_CMD_DOWN_TYPE, (float)DISPLAY_BUFF(3));
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(4)))) {        // 渚涚數鎴(骞?鏈?鏃?
        uint32_t date = (uint32_t)VALU16(DISPLAY_BUFF(4)) * 10000u
                      + (uint32_t)VALU16(DISPLAY_BUFF(6)) * 100u
                      + (uint32_t)VALU16(DISPLAY_BUFF(8));
        uint32_t iv = date;
        gPdu[unit].SetParamByCmd(PDU_CMD_CUTOFF, *(float*)&iv);
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(10)))) {       // 澶囩數鐢甸噺
        gPdu[unit].SetParamByCmd2(PDU2_CMD_BATTKWH, (float)VALU16(DISPLAY_BUFF(10))); // 瀹氱偣鏁存暟锛?F.1kWh 鏄剧ず澶勭悊
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(12)))) {       // 杩囨祦淇濇姢闃堝€?3005H)
        uint16_t thd = VALU16(DISPLAY_BUFF(12));
        float oldF = 0;
        uint16_t oldThd = (gPdu[unit].GetParamByCmd(PDU_CMD_OC_THD, &oldF) == 0) ? (uint16_t)oldF : 0;
        gPdu[unit].SetParamByCmd(PDU_CMD_OC_THD, (float)thd);    // 瀹氱偣鏁存暟(0.01A)锛?F.2A 鏄剧ず澶勭悊
        /* 浠呭綋"鍊肩‘瀹炲彉浜?鎵嶈Е鍙戠珛鍗冲悓姝ワ細闀挎寜 Enter 浼氬弽澶嶈繘鍒版湰琛岋紝
           鑻ユ棤鏉′欢瑙﹀彂浼氭妸宸插畬鎴愮殑鍚屾鍙嶅鎵撳洖 phase=0锛堣鏁版竻闆堕噸璇汇€佽璺?0x16 琚暱鏈熸尋鎺夛級銆?*/
        if (thd != oldThd) {
            /* 鍙櫥璁般€佷笉鍙戝抚锛堣彍鍗曚换鍔＄洿鎺ュ彂甯т細涓?JinGuiTask 鎶?RS485 涓㈠寘锛夛細
               JinGuiTask 涓嬩竴鎷嶅€熺敤鏈媿鍙戦€侀厤棰濆彂璇ヨ矾 0x03 璇?3005H銆?
               鍚屾椂涓㈠純 PDU 鐨勫緟鍚屾鏍囧織锛岄伩鍏?1s 鍏滃簳鍐嶈Е鍙戜竴娆°€?*/
            JinGuiTriggerOcSetNow(unit, thd);
            gPdu[unit].takeOcSyncReq();
        }
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(14)))) {       // 涓€娆′笅鐢垫椂闂?
        gPdu[unit].SetParamByCmd(PDU_CMD_DOWN_TIME, (float)VALU16(DISPLAY_BUFF(14)));
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(16)))) {       // 涓€娆′笅鐢电數鍘?
        gPdu[unit].SetParamByCmd(PDU_CMD_DOWN_VOLT, (float)VALU16(DISPLAY_BUFF(16))); // 宸叉槸0.01V鍗曚綅
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(22)))) {       // 鐢甸噺锛堜含纭?80AH 鏈懆鏈熻緭鍑虹數閲忥級
        JinGuiTriggerEnergySet(unit, VALU32(DISPLAY_BUFF(22))); // kWh脳100 鍘熷€硷紱浠呯櫥璁帮紝鐢?JinGuiTask 涓茶涓嬪彂锛堜笉鎸佷箙鍖栥€佷笉鏍￠獙锛?
        DISPLAY_ENTER_FLAG = 0;
    }

    // 闈炵紪杈戞€侊紙m_EnterStatus != 3锛夛細鎶?gPdu 褰撳墠鍊艰浇鍏?DISPLAY_BUFF 渚涙樉绀猴紙缂栬緫鏈熼棿涓嶅埛鏂帮紝閬垮厤瑕嗙洊姝ｅ湪缂栬緫鐨勫€硷級
    if (_display->m_EnterStatus != 3) {
        PduLoadToBuff(_display, unit);
    }
    return 0;
}

// 鎶?gPdu[unit] 褰撳墠瀛楁杞藉叆 DISPLAY_BUFF锛堢紪杈戝墠鍒锋柊锛?
static void PduLoadToBuff(Display *_display, uint8_t unit)
{
    float v;
    gPdu[unit].GetParamByCmd(PDU_CMD_NAME, &v);   DISPLAY_BUFF(0) = (uint8_t)(v > 0 ? v - 1 : 0); // name鍗忚鍊?1~52)鈫掑垪琛?鍩虹储寮?
    gPdu[unit].GetParamByCmd(PDU_CMD_AUTH, &v);   DISPLAY_BUFF(1) = (uint8_t)v;
    gPdu[unit].GetParamByCmd(PDU_CMD_USAGE, &v);  DISPLAY_BUFF(2) = (uint8_t)v;
    gPdu[unit].GetParamByCmd(PDU_CMD_DOWN_TYPE, &v); DISPLAY_BUFF(3) = (uint8_t)v;
    gPdu[unit].GetParamByCmd(PDU_CMD_CUTOFF, &v); // 鏃ユ湡鎸変綅杩斿洖 YYYYMMDD
    {
        uint32_t date = *(uint32_t*)&v;
        uint16_t year  = (uint16_t)(date / 10000);
        uint8_t  month = (uint8_t)((date / 100) % 100);
        uint8_t  day   = (uint8_t)(date % 100);
        VALU16(DISPLAY_BUFF(4)) = year;
        VALU16(DISPLAY_BUFF(6)) = month;
        VALU16(DISPLAY_BUFF(8)) = day;
    }
    gPdu[unit].GetParamByCmd2(PDU2_CMD_BATTKWH, &v); VALU16(DISPLAY_BUFF(10)) = (uint16_t)v; // 瀹氱偣鏁存暟锛?F.1kWh 鏄剧ず澶勭悊
    /* 杩囨祦闃堝€?3005H)锛氶潪缂栬緫鎬佹樉绀?绌哄紑璇诲洖鍊?锛坓JinGuiData[].ocProtect锛岀敱浜杞 0x03 璇?3005H 鍐欏叆锛夛紝
       涓嶅啀鏄剧ず鏈満璁惧畾鍊硷紱缂栬緫鎬佸洜鏈嚱鏁版暣浣撲笉琚皟鐢ㄨ€屽仠姝㈠姞杞斤紝淇濈暀鐢ㄦ埛姝ｅ湪淇敼鐨勫€笺€?
       娉細棣栨涓婄數灏氭湭璇诲洖鏃朵负 0.00A锛岃鍥炰竴娆″悗鍗虫樉绀虹┖寮€瀹為檯鍊笺€?*/
    if (unit < JINGUI_TOTAL_USER) VALU16(DISPLAY_BUFF(12)) = gJinGuiData[unit].ocProtect;  // 绌哄紑璇诲洖鍊?0.01A锛?F.2A 鏄剧ず
    else { gPdu[unit].GetParamByCmd(PDU_CMD_OC_THD, &v); VALU16(DISPLAY_BUFF(12)) = (uint16_t)v; }
    gPdu[unit].GetParamByCmd(PDU_CMD_DOWN_TIME, &v); VALU16(DISPLAY_BUFF(14)) = (uint16_t)v; // 涓€娆′笅鐢垫椂闂?鍒?
    gPdu[unit].GetParamByCmd(PDU_CMD_DOWN_VOLT, &v); VALU16(DISPLAY_BUFF(16)) = (uint16_t)v; // 宸叉槸0.01V鍗曚綅锛?F.2V鐩存帴鏄剧ず
    if (unit < JINGUI_TOTAL_USER) VALU32(DISPLAY_BUFF(22)) = gJinGuiData[unit].energy; // 浜鏈懆鏈熺數閲?kWh脳100锛堥潪缂栬緫鎬佽浇鍏ワ紝%F.2kWh 鏄剧ず锛?
}

// 瀹氭椂/鍏嶈矗鏃舵 active锛氭椂娈电储寮曞彇鑷?DISPLAY_BUFF(0)锛堢敱 itemPduTimingMenu 鍒濆鍖?+ 鍏ㄥ眬 gPduSlotIdx 璁板繂锛?
uint8_t PduTimingActiv(Display *_display)
{
    /* 鐩爣閰嶇數鍗曞厓锛氭湰灞忎笉鏄剧ず"閫夎矾"琛岋紝鏁呮部鐢ㄤ笂灞?閰嶇數鍗曞厓璁剧疆"灞?
       (PduSetActiv)涓€夎矾琛岃鍏ョ殑鍏ㄥ眬 gPduMenuUnit(0~PDU_UNIT_COUNT-1)锛?
       瓒婄晫鏃跺厹搴曚负绗?璺?*/
    uint8_t unit = gPduMenuUnit;
    if (unit >= PDU_UNIT_COUNT) unit = 0;
    bool isDisclaimer = (_display->getCurScreen() == &pPduDisclaimerMenu);

    uint8_t slot = DISPLAY_BUFF(0);      // 鏃舵绱㈠紩(0~4)锛岀敱"鏃舵閫夋嫨 %l"琛岀淮鎶?
    if (slot >= 5) slot = 0;
    gPduSlotIdx = slot;                  // 璁板綍褰撳墠鏃舵锛屼緵涓嬫杩涘叆鐣岄潰鍒濆鍖?

    // 閫愯淇濆瓨锛氫粎褰撴煇琛岃纭(Enter)鏃讹紝灏嗚琛?DISPLAY_BUFF 鍐欏洖 gPdu銆?
    // SetParamByCmd2 -> setPara 浠呮爣 dirty锛岃惤鐩樼敱涓诲惊鐜?tickCommitCountdown / 闀挎寜 Enter 缁熶竴鎻愪氦銆?
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(1)))) {        // 浣胯兘
        gPdu[unit].SetScheduleEn(isDisclaimer, slot, DISPLAY_BUFF(1));
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(2)))) {        // 璧峰鏃堕棿(鏃?鍒?
        uint8_t hour   = DISPLAY_BUFF(2);
        uint8_t minute = DISPLAY_BUFF(3);
        float vs = (float)((uint16_t)hour << 8 | minute);       // 鏃?<8|鍒?
        if (isDisclaimer) gPdu[unit].SetParamByCmd2((uint8_t)(PDU2_CMD_DISCL_S0 + slot*2), vs);
        else              gPdu[unit].SetParamByCmd2((uint8_t)(PDU2_CMD_TIMING_S0 + slot*2), vs);
        DISPLAY_ENTER_FLAG = 0;
    }
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(4)))) {        // 鏃堕暱(鍒?
        float vd = (float)VALU16(DISPLAY_BUFF(4));
        if (isDisclaimer) gPdu[unit].SetParamByCmd2((uint8_t)(PDU2_CMD_DISCL_D0 + slot*2), vd);
        else              gPdu[unit].SetParamByCmd2((uint8_t)(PDU2_CMD_TIMING_D0 + slot*2), vd);
        DISPLAY_ENTER_FLAG = 0;
    }

    // 闈炵紪杈戞€侊紙m_EnterStatus != 3锛夛細鎶婅鏃舵褰撳墠鍊艰浇鍏?DISPLAY_BUFF 渚涙樉绀猴紙缂栬緫鏈熼棿涓嶅埛鏂帮紝閬垮厤瑕嗙洊姝ｅ湪缂栬緫鐨勫€硷級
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
        uint16_t packed = (uint16_t)vs;                     // GetParamByCmd2 杩斿洖 (鏃?<8)|鍒?鎵撳寘鍊?
        DISPLAY_BUFF(2) = (uint8_t)((packed >> 8) & 0xFF);  // 鏃讹紙bit15~8锛?
        DISPLAY_BUFF(3) = (uint8_t)(packed & 0xFF);         // 鍒嗭紙bit7~0锛?
        VALU16(DISPLAY_BUFF(4)) = (uint16_t)vd;
    }
    return 0;
}

// ==================== 鐢垫睜涓嬬數瀵瑰簲DO璺?active ====================
// DISPLAY_BUFF(0)=閫変腑鐨凞O璺储寮?0~4)锛涗粎褰撹琛岃纭(Enter)鏃舵墠鍐欏叆
// 鍏ㄥ眬 gBattDownCh(渚沋DT1363涓婃姤)骞舵寔涔呭寲鍒癋lash
uint8_t BattDownChActiv(Display *_display)
{
    // 閫愯淇濆瓨锛氫粎褰撻€変腑琛岃纭(Enter)鏃讹紝鎵嶅啓鍥炲叏灞€+Flash
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(0)))) {
        uint8_t slot = DISPLAY_BUFF(0);
        if (slot > 4) slot = 1;         // 瓒婄晫鍏滃簳绗?璺?
        gBattDownChIdx = slot;
        SetBattDownCh(slot);            // 鏇存柊鍏ㄥ眬 gBattDownCh + 鍐欏叆 Flash
        DISPLAY_ENTER_FLAG = 0;
    }

    // 闈炵紪杈戞€侊細鎶婂綋鍓嶅€?gBattDownChIdx 杞藉叆 DISPLAY_BUFF(0) 渚涙樉绀?
    // 锛堢紪杈戞湡闂翠笉鍒锋柊锛岄伩鍏嶈鐩栨鍦ㄧ紪杈戠殑鍊硷級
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

