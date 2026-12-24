#include "./BSP/MENUITEMCTRL/menuItemCtrl.h"
#include "./SYSTEM/gpio/gpio.h"
#include "./BSP/Rn8209d/rn8209d.h"
#include "./BSP/MacroCtrDef.h"
#include "./BSP/CANRULELN/canruleln.h"
#include "FunCallBack.h"
#include "resource.h"
#include "MenuItem.h"
#include "PbBatteryManager.h"
#include "./BSP/4G/4gNetWork.h"
#include "./BSP/ParaLog/ParaLog.h"
#include "./BSP/RunMon/RunMon.h"

Item *pPASSWORD;

Item *pChangePwdMenu = NULL;

Item *pDcdcMenu = NULL;	// 首页首行项指针
Item *pMainMenu = NULL; // 主菜单页首行指针
Item *pCalibrationMenu = NULL; 	// 校准页首行指针
Item *pSmrMenu = NULL; 	// 整流模块
Item *pPVMenu = NULL; 	// 整流模块
Item *pTestMenu = NULL; 	// 整流模块
Item *pRtAlarmMenu = NULL;
Item *pHistoryMenu = NULL;//
Item *p4GModeMenu = NULL;  //4G操作界面
Item *pParaOpLogMenu = NULL;   // 操作日志页
Item *pUsbExportMenu = NULL;       // U盘导出选择菜单



Item *pPrio1AlarmMenu = NULL;//等级1告警
Item *pPrio2AlarmMenu = NULL;//等级2告警
Item *pPrio3AlarmMenu = NULL;//等级2告警

Item *pSetPrioAlarmMenu = NULL;//告警等级设置
Item *pSetAlarmThdMenu = NULL;//告警阀值设置
Item *pSetDiAlarmMenu = NULL;//告警阀值设置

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
Item *pDownElectricParaMenu = NULL;
Item *pBaseDownElectricParaMenu = NULL;
Item *pExternDownElectricParaMenu = NULL;



Item *pRunLogMenu       = NULL;  // 运行记录页
Item *pEventLogMenu     = NULL;  // 事件记录页
Item *pRunMonSetMenu    = NULL;  // 监控设置页
Item *pMonVarSelMenu    = NULL;  // 周期变量选择子页
Item *pEventVarSelMenu  = NULL;  // 事件变量选择子页



Display display(&pDcdcMenu, &pMainMenu);	//注册首页与菜单


//////////////////////////////////////////////主界面////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const uint8_t *Work_AC_Mode_Cur_List[] = {(const uint8_t *)"    ", (const uint8_t *)REST0000 /* 尖峰 */, (const uint8_t *)REST0001 /* 高峰 */, (const uint8_t *)REST0002 /* 平段 */, (const uint8_t *)REST0003 /* 低谷 */, NULL};
const uint8_t *workModList[] = {(const uint8_t *)REST0004 /* 浮充 */, (const uint8_t *)REST0005 /* 均充 */, (const uint8_t *)REST0006 /* 测试 */, (const uint8_t *)REST0007 /* 放电 */, (const uint8_t *)REST0008 /* 停电 */, NULL};
const uint8_t *workModList2[] = {(const uint8_t *)"    ", (const uint8_t *)REST0009 /* 削峰 */, NULL};
const uint8_t *workModList3[] = {(const uint8_t *)"  ", (const uint8_t *)"CL", NULL};
const uint8_t *workModList4[] = {(const uint8_t *)"  ", (const uint8_t *)"SL", NULL};
void *Worklis[] = {workModList, Work_AC_Mode_Cur_List, workModList2, workModList3, workModList4};



uint8_t itemDcdcMenu(Display *_display) // 主界面
{
  void *getFlag =NULL;

	pDcdcMenu = DISPLAY_ITEM_BUFF ;
	    DISPLAY_ITEM(pDcdcMenu, (uint8_t *)"%l  %l %l %l %l", Worklis, display.pdisDisPlayData, NONE_DO);
	    DISPLAY_ITEM(NULL, (uint8_t *)REST0157 /* 直流电压      %F.2V */, (uint8_t*)&BattVolt, 0, SCREEN_TWO_BYTE);
	    DISPLAY_ITEM(NULL, (uint8_t *)REST0194 /* 输出电流      %F.1A */,  ADDR8( DISPLAY_BUFF(5)), 0, SCREEN_TWO_BYTE);
	
	   DISPLAY_BATT_CUR_IF_ENABLE(SetBattCurEn1, 
      DISPLAY_ITEM(NULL, (uint8_t *)REST0159 /* 电池电流1     %F.2A */,  (uint8_t*)&showBatt1, 0, SCREEN_TWO_BYTE);
			DISPLAY_ITEM(NULL, (uint8_t *)REST0195 /* 电池SOC1   %F.2% */,  (uint8_t*)ADDR8( DISPLAY_BUFF(7)), 0, SCREEN_TWO_BYTE);
     );
		 
		 DISPLAY_BATT_CUR_IF_ENABLE(SetBattCurEn2, 
      DISPLAY_ITEM(NULL, (uint8_t *)REST0161 /* 电池电流2     %F.2A */,  (uint8_t*)&showBatt2, 0, SCREEN_TWO_BYTE);
			DISPLAY_ITEM(NULL, (uint8_t *)REST0196 /* 电池SOC2   %F.2% */,  (uint8_t*)ADDR8( DISPLAY_BUFF(9)), 0, SCREEN_TWO_BYTE);
     );

	   DISPLAY_ITEM(NULL, (uint8_t *)REST0197 /* 温度    %F.2℃ */, &tempVal[0], 0, SCREEN_TWO_BYTE);			   //
	  // DISPLAY_ITEM(NULL, (uint8_t *)"温度2    %F.2℃", &tmp_val2, 0, SCREEN_TWO_BYTE);			   //
	   DISPLAY_ITEM_END(NULL);																   // 结束

	return 0;
}


 //////////////////////////////////////////////////////主菜单/////////////////////////////////////////////////////////////

uint8_t itemMainMenu(Display *_display) // 主菜单
{
	 pMainMenu = DISPLAY_ITEM_BUFF;
	 DISPLAY_ITEM(pMainMenu, (uint8_t *)REST0207 /* 参数设置 */,   NULL,(uint8_t *)(&pParamSetMenu),NEXT_SCREEN);
	 DISPLAY_ITEM(NULL, (uint8_t *)REST0015 /* 实时告警 */, NULL,(uint8_t *)(&pRtAlarmMenu),NEXT_SCREEN);
	 DISPLAY_ITEM(NULL,  (uint8_t *)REST0017 /* 交流配电 */,    NULL, 0, SCREEN_TWO_BYTE);
	 DISPLAY_ITEM(NULL,  (uint8_t *)REST0018 /* 整流模块 */,    NULL, (uint8_t *)(&pSmrMenu),  NEXT_SCREEN);
	 DISPLAY_ITEM(NULL,  (uint8_t *)REST0019 /* 光伏模块 */,    NULL, (uint8_t *)(&pPVMenu),  NEXT_SCREEN);
	  DISPLAY_ITEM(NULL, (uint8_t *)REST0198 /* 4G模块 */,    NULL, (uint8_t *)(&p4GModeMenu),  NEXT_SCREEN);
	  DISPLAY_ITEM(NULL, (uint8_t *)REST0325 /* 告警记录 */,       NULL,(uint8_t *)(&pHistoryMenu),NEXT_SCREEN);
	  DISPLAY_ITEM(NULL, (uint8_t *)REST0326 /* 运行记录 */, NULL, (uint8_t *)(&pRunLogMenu),      NEXT_SCREEN);
    DISPLAY_ITEM(NULL, (uint8_t *)REST0327 /* 事件记录 */, NULL, (uint8_t *)(&pEventLogMenu),    NEXT_SCREEN);
	 DISPLAY_ITEM(NULL, (uint8_t *)"TEST",       NULL,  (uint8_t *)(&pTestMenu), NEXT_SCREEN);
	 DISPLAY_ITEM_END(NULL); // 结束

	return 0;
}

/////////////////////////////////////////////////参数设置主菜单////////////////////////////////////////////////////////////////
uint8_t itemParamSetMenu(Display *_display)
{
    pParamSetMenu = DISPLAY_ITEM_BUFF;
	  DISPLAY_ITEM(pParamSetMenu, (uint8_t *)REST0208 /* 密码输入 */,      NULL,(uint8_t *)(&pPASSWORD),        NEXT_SCREEN);
    DISPLAY_ITEM(NULL         , (uint8_t *)REST0209 /* 告警设置 */,      NULL,(uint8_t *)(&pAlarmSetMenu),     NEXT_SCREEN);
    DISPLAY_ITEM(NULL,          (uint8_t *)REST0210 /* 铅酸电池设置 */, NULL,(uint8_t *)(&pPbBatterySetMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL,          (uint8_t *)REST0179 /* 下电设置 */   ,  NULL,(uint8_t *)(&pDownElectricParaMenu), NEXT_SCREEN);
	  DISPLAY_ITEM(NULL,          (uint8_t *)REST0328 /* 监控设置 */,     NULL, (uint8_t *)(&pRunMonSetMenu),   NEXT_SCREEN);
	  DISPLAY_ITEM(NULL,          (uint8_t *)REST0229 /* 操作日志 */,     NULL,(uint8_t *)(&pParaOpLogMenu),        NEXT_SCREEN);
    DISPLAY_ITEM(NULL,          (uint8_t *)"U盘导出选择", NULL,(uint8_t *)(&pUsbExportMenu),        NEXT_SCREEN);
    DISPLAY_ITEM_END(NULL);
    return 0;
}


/////////////////////////////////////////////////铅酸电池设置子菜单////////////////////////////////////////////////////////////////
uint8_t itemPbBatterySetMenu(Display *_display)
{
    pPbBatterySetMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pPbBatterySetMenu, (uint8_t *)REST0130 /* 电池参数 */,      NULL,(uint8_t *)(&pSetBattParaMenu),   NEXT_SCREEN);
    DISPLAY_ITEM(NULL,               (uint8_t *)REST0132 /* 电池充电设置 */,  NULL,(uint8_t *)(&pSetPbEqualParaMenu),NEXT_SCREEN);
    DISPLAY_ITEM(NULL,               (uint8_t *)REST0131 /* 限流与测试设置 */,NULL,(uint8_t *)(&pSetPbLimitParaMenu),NEXT_SCREEN);
    DISPLAY_ITEM(NULL,               (uint8_t *)REST0016 /* 电压电流校准 */,  NULL,(uint8_t *)(&pCalibrationMenu),   NEXT_SCREEN);
    DISPLAY_ITEM_END(NULL);
    return 0;
}


///////////////////////////////////////////////////整流模块//////////////////////////////////////////////////////////////////////////
const uint8_t * swlist[]={(const uint8_t *)REST0020 /* 开机 */,(const uint8_t *)REST0021 /* 关机 */,(const uint8_t *)REST0022 /* 休眠 */,(const uint8_t *)"--",NULL};
const uint8_t * limtCurlist[]={(const uint8_t *)REST0023 /* 限流 */,(const uint8_t *)REST0024 /* 正常 */,(const uint8_t *)REST0025 /* 故障 */,(const uint8_t *)"--",NULL};
void *Workstatuslist[]={limtCurlist,swlist};
void *SwitchModule[]={ &swlist[0]};
uint8_t itemSmrMenu(Display *_display)//整流
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,20);
	
	
	 static SendCmdData cmdData;
						 
	  cmdData.addr = 0;//广播所有模块
	  cmdData.modueType = ACDC;
	  cmdData.cmdType = SET_LED_FLASH;
	  cmdData.data = 0;//常亮
	  
	
	
	  _display->pEscCmdQueue = &xCanCmdQueue;//设置退出时发送消息内容
		_display->pEscQueueData = &cmdData;	
	
	 
	
	
	  DISPLAY_BUFF(0) = 1;
	  pSmrMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pSmrMenu, (uint8_t *)REST0026 /* 当前模块    %O/$O */,    ADDR8( DISPLAY_BUFF(0)),  NULL, MODIFI_PARA); 
	  DISPLAY_ITEM(NULL,     (uint8_t *)REST0027 /* 工作状态    %l/%l */,   Workstatuslist, ADDR8( DISPLAY_BUFF(2)), MODIFI_PARA);
	  DISPLAY_ITEM(NULL,     (uint8_t *)REST0028 /* 输出 %F.2V  %F.2A */,    ADDR8( DISPLAY_BUFF(4)),  NULL,SCREEN_TWO_BYTE);//2 3 4 5	
	  DISPLAY_ITEM(NULL,     (uint8_t *)REST0029 /* 输入 %F.1V  %F.2A */,    ADDR8( DISPLAY_BUFF(8)),  NULL,SCREEN_TWO_BYTE);// 6 7 8 9	
	  DISPLAY_ITEM(NULL,     (uint8_t *)REST0030 /* 温度        %F.2℃ */,		ADDR8( DISPLAY_BUFF(12)),   NULL,SCREEN_TWO_BYTE);		
		DISPLAY_ITEM(NULL,     (uint8_t *)REST0128 /* 电压设置值   %F.2V */,		ADDR8( DISPLAY_BUFF(20)),   NULL,SCREEN_TWO_BYTE);
		DISPLAY_ITEM(NULL,     (uint8_t *)REST0129 /* 限流设置值   %F.2A */,		ADDR8( DISPLAY_BUFF(22)),   NULL,SCREEN_TWO_BYTE);
    DISPLAY_ITEM(NULL,     (uint8_t *)" %l",     SwitchModule,ADDR8( DISPLAY_BUFF(14)),MODIFI_PARA);	//0 1
	
	  DISPLAY_ITEM_END(NULL); // 结束

	  return 0;
}


////////////////////////////////////////////////////////光伏模块/////////////////////////////////////////////////////////////


uint8_t itemPVMenu(Display *_display)//
{
    memset( ADDR8( DISPLAY_BUFF(0)),0,20);
	
	  static SendCmdData cmdData;
						 
	  cmdData.addr = 0;//广播所有模块
	  cmdData.modueType = PVDC;
	  cmdData.cmdType = SET_LED_FLASH;
	  cmdData.data = 0;//常亮
	  
	
	
	  _display->pEscCmdQueue = &xCanCmdQueue;//设置退出时发送消息内容
		_display->pEscQueueData = &cmdData;	
	
	
	  DISPLAY_BUFF(0) = 1;
	  pPVMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pPVMenu, (uint8_t *)REST0026 /* 当前模块    %O/$O */,    ADDR8( DISPLAY_BUFF(0)),  NULL, MODIFI_PARA); 
	  DISPLAY_ITEM(NULL,     (uint8_t *)REST0027 /* 工作状态    %l/%l */,   Workstatuslist, ADDR8( DISPLAY_BUFF(2)), MODIFI_PARA);
	  DISPLAY_ITEM(NULL,     (uint8_t *)REST0028 /* 输出 %F.2V  %F.2A */,    ADDR8( DISPLAY_BUFF(4)),  NULL,SCREEN_TWO_BYTE);//2 3 4 5	
	  DISPLAY_ITEM(NULL,     (uint8_t *)REST0029 /* 输入 %F.1V  %F.2A */,    ADDR8( DISPLAY_BUFF(8)),  NULL,SCREEN_TWO_BYTE);// 6 7 8 9	
	  DISPLAY_ITEM(NULL,     (uint8_t *)REST0030 /* 温度        %F.2℃ */,		ADDR8( DISPLAY_BUFF(12)),   NULL,SCREEN_TWO_BYTE);
    DISPLAY_ITEM(NULL,     (uint8_t *)REST0128 /* 电压设置值   %F.2V */,		ADDR8( DISPLAY_BUFF(20)),   NULL,SCREEN_TWO_BYTE);
		DISPLAY_ITEM(NULL,     (uint8_t *)REST0129 /* 限流设置值   %F.2A */,		ADDR8( DISPLAY_BUFF(22)),   NULL,SCREEN_TWO_BYTE);		
    DISPLAY_ITEM(NULL,     (uint8_t *)" %l",     SwitchModule,ADDR8( DISPLAY_BUFF(14)),MODIFI_PARA);	//0 1
	
	  DISPLAY_ITEM_END(NULL); // 结束

	  return 0;
}

////////////////////////////////////////////////////////4G模块/////////////////////////////////////////////////////////////

const uint8_t * connetStatusList[]={(const uint8_t *)REST0199 /* 未连接 */,(const uint8_t *)REST0200 /* 已连接 */,NULL};
void *ConnetStatusList[]={connetStatusList};


u8 *imeilist[]={(u8 *)&gNetCo.IMEINUM[0]};
void *IMEICode[]={imeilist,NULL};


extern u8 MQTTNetstatus;	//MQTT服务器连接状态  0:未连接   1：已连接
extern u8 HTTPNetstatus;	//HTTP服务器连接状态  0:未连接   1：已连接
extern u8 RSSI;//接收信号强度 
extern u8 CheckRSSIFlag;	//查询网络质量


uint8_t item4GMenu(Display *_display)//
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,20);
	 CheckRSSIFlag = 1;
	
	  DISPLAY_BUFF(0) = 1;
	  p4GModeMenu = DISPLAY_ITEM_BUFF;
	  DISPLAY_ITEM(p4GModeMenu, (uint8_t *)REST0201 /* MQTT状态   %l */,  ConnetStatusList, &MQTTNetstatus, NONE_DO); 
	  DISPLAY_ITEM(NULL,        (uint8_t *)REST0202 /* HTTP状态   %l */,  ConnetStatusList, &HTTPNetstatus, NONE_DO); 
    DISPLAY_ITEM(NULL,        (uint8_t *)REST0203 /* 信号强度    %D */,    &RSSI,  NULL, NONE_DO); 
	DISPLAY_ITEM(NULL,        (uint8_t *)"IMEI:%l",          IMEICode, ADDR8( DISPLAY_BUFF(4)), NONE_DO);
	
	
	  DISPLAY_ITEM_END(NULL); // 结束

	  return 0;
}



///////////////////////////////////////////////////////////   校准界面    //////////////////////////////////////////////

const uint8_t *caliblist[] ={(const uint8_t *)REST0031 /* 电流1A */, (const uint8_t *)REST0032 /* 电流2A */, (const uint8_t *)REST0033 /* 电压 */,NULL};
void *CalibList[] = {caliblist};

const uint8_t *ordlist[] = {(const uint8_t *)"step0",(const uint8_t *)"step1", (const uint8_t *)"step2",(const uint8_t *)"step3",NULL};
void *OrdList[] = {ordlist};


uint8_t itemCalibrationMenu(Display *_display)
{
	memset( ADDR8(DISPLAY_BUFF(0) ),0,8);
	 
	pCalibrationMenu = DISPLAY_ITEM_BUFF;
	 DISPLAY_ITEM(pCalibrationMenu, (uint8_t *)REST0034 /* 校准 %l */, CalibList,              ADDR8( DISPLAY_BUFF(0)),MODIFI_PARA);
	 DISPLAY_ITEM(NULL, (uint8_t *)REST0035 /* 低点:   %F.2 */,       ADDR8( DISPLAY_BUFF(2)), NULL, SCREEN_TWO_BYTE|MODIFI_PARA); // pSetPara
	 DISPLAY_ITEM(NULL, (uint8_t *)REST0036 /* 高点:   %F.2 */,       ADDR8( DISPLAY_BUFF(4)), NULL, SCREEN_TWO_BYTE|MODIFI_PARA);
	 DISPLAY_ITEM(NULL, (uint8_t *)REST0037 /* 校准值: %F.2 */,       ADDR8( DISPLAY_BUFF(6)), NULL, SCREEN_TWO_BYTE);
	 DISPLAY_ITEM(NULL, (uint8_t *)"%l",                 OrdList,                 ADDR8( DISPLAY_BUFF(1)),MODIFI_PARA);
	 DISPLAY_ITEM_END(NULL); // 结束
	return 0;
}


//////////////////////////////////////////////////测试//////////////////////////////////////////////////////////////

const uint8_t * onofflist[]={(const uint8_t *)REST0038 /* 关 */,(const uint8_t *)REST0039 /* 开 */,NULL};
void *OnOfflist[]={onofflist};
const uint8_t * languagelist[]={(const uint8_t *)REST0040 /* CN */,(const uint8_t *)REST0041 /* EN */,(const uint8_t *)REST0042 /* RU */,(const uint8_t *)REST0043 /* FT */,NULL};
void *Languagelist[]={languagelist};


uint8_t itemTestMenu(Display *_display)        //测试
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,20);
	   DISPLAY_BUFF(2)=15;
	DISPLAY_BUFF(3)=CurrentLanguage;
	 pTestMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pTestMenu, (uint8_t *)"Bee   %l",      OnOfflist,   ADDR8( DISPLAY_BUFF(0)),  MODIFI_PARA); 
	  DISPLAY_ITEM(NULL,      (uint8_t *)"DO    %l",      OnOfflist,   ADDR8( DISPLAY_BUFF(1)), MODIFI_PARA);
	  DISPLAY_ITEM(NULL,      (uint8_t *)"DI    %D",    ADDR8( DISPLAY_BUFF(2)),  NULL,MODIFI_PARA);//2 3 4 5	
		DISPLAY_ITEM(NULL,      (uint8_t *)REST0044 /* Language    %l */, Languagelist,ADDR8( DISPLAY_BUFF(3)),MODIFI_PARA);//中、英、俄
	  DISPLAY_ITEM_END(NULL); // 结束

	  return 0;
}


uint8_t itemRtAlarmMenu(Display *_display)//实时告警
{
	 memset( ADDR8( DISPLAY_BUFF(0)),0,20);
	
	  pRtAlarmMenu = DISPLAY_ITEM_BUFF;
	
	  DISPLAY_ITEM(pRtAlarmMenu, (uint8_t *)REST0050 /* 一般告警 */,  NULL,(uint8_t *)(&pPrio1AlarmMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL,				 (uint8_t *)REST0051 /* 次要告警 */,  NULL,(uint8_t *)(&pPrio2AlarmMenu), NEXT_SCREEN); 	
	  DISPLAY_ITEM(NULL, 				 (uint8_t *)REST0052 /* 重要告警 */,  NULL,(uint8_t *)(&pPrio3AlarmMenu), NEXT_SCREEN); 
    DISPLAY_ITEM(NULL, 				 (uint8_t *)REST0053 /* 告警等级设置 */,NULL,(uint8_t *)(&pSetPrioAlarmMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL, 				 (uint8_t *)REST0163 /* 告警阀值设置 */,NULL,(uint8_t *)(&pSetAlarmThdMenu), NEXT_SCREEN);
	  DISPLAY_ITEM(NULL, 				 (uint8_t *)REST0164 /* DI告警值设置 */,NULL,(uint8_t *)(&pSetDiAlarmMenu), NEXT_SCREEN);
	  DISPLAY_ITEM_END(NULL); // 结束
	   return 0;
}






//-----------------------------------------------------------------------------------------------------------------------





uint8_t itemSetPrioAlarmMenu(Display *_display) //设置告警等级
{
	 memset( ADDR8( DISPLAY_BUFF(0)),0,20);
	
	  pSetPrioAlarmMenu = DISPLAY_ITEM_BUFF;
	
	  DISPLAY_ITEM(pSetPrioAlarmMenu, (uint8_t *)REST0054 /* 交流告警 */,  NULL,(uint8_t *)(&pSetPrioACAlarmMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL,				      (uint8_t *)REST0055 /* 直流告警 */,  NULL,(uint8_t *)(&pSetPrioDCAlarmMenu), NEXT_SCREEN);
 	  DISPLAY_ITEM(NULL,				      (uint8_t *)REST0056 /* 电池告警 */,  NULL,(uint8_t *)(&pSetPrioBatAlarmMenu), NEXT_SCREEN);
	  DISPLAY_ITEM(NULL, 				      (uint8_t *)REST0057 /* 模块告警 */,  NULL,(uint8_t *)(&pSetPrioModuleAlarmMenu), NEXT_SCREEN); 
    DISPLAY_ITEM(NULL, 				      (uint8_t *)REST0058 /* 监控告警 */,  NULL,(uint8_t *)(&pSetPrioMonitorAlarmMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL, 				      (uint8_t *)REST0059 /* 智能开关告警 */,  NULL,(uint8_t *)(&pSetPrioSwitchAlarmMenu), NEXT_SCREEN); 	
	  DISPLAY_ITEM_END(NULL); // 结束
	   return 0;
	
}




const uint8_t * prioAlarmList[] = {(const uint8_t *)REST0060 /* 禁用告警 */,(const uint8_t *)REST0050 /* 一般告警 */,(const uint8_t *)REST0051 /* 次要告警 */,(const uint8_t *)REST0052 /* 重要告警 */,NULL};
void * PrioAlarmList[]={prioAlarmList};


const uint8_t * acAlarmList[]={(const uint8_t *)REST0061 /* 无 */,(const uint8_t *)REST0033 /* 电压 */,(const uint8_t *)REST0062 /* 输入电流 */,(const uint8_t *)REST0063 /* 频率 */,
                               (const uint8_t *)REST0064 /* 防雷 */,(const uint8_t *)REST0065 /* 交流开关 */,(const uint8_t *)REST0008 /* 停电 */,NULL};
//void *AcAlarmList[]={acAlarmList};



const uint8_t * dcAlarmList[]={(const uint8_t *)REST0061 /* 无 */,(const uint8_t *)REST0033 /* 电压 */,(const uint8_t *)REST0068 /* 输出电流 */,
                               (const uint8_t *)REST0069 /* 负载熔丝 */,(const uint8_t *)REST0070 /* 一次下电 */,NULL};
//void *DcAlarmList[]={dcAlarmList};



const uint8_t * batAlarmList[]={(const uint8_t *)REST0061 /* 无 */,(const uint8_t *)REST0033 /* 电压 */,(const uint8_t *)REST0071 /* 电芯温度 */,(const uint8_t *)REST0072 /* 环境温度 */,
                               (const uint8_t *)REST0073 /* 充放电压差 */,(const uint8_t *)REST0074 /* 充电电流 */,(const uint8_t *)REST0075 /* 熔丝 */,(const uint8_t *)REST0007 /* 放电 */,
                               (const uint8_t *)REST0076 /* 二次下电 */,(const uint8_t *)REST0025 /* 故障 */,NULL};
//void *BatAlarmList[]={batAlarmList};


const uint8_t * moduleAlarmList[]={(const uint8_t *)REST0061 /* 无 */,(const uint8_t *)REST0077 /* 整流 */,(const uint8_t *)REST0078 /* 光伏 */,(const uint8_t *)"DC/DC",
                                    NULL};
void *ModuleAlarmList[]={moduleAlarmList};


const uint8_t * monitorAlarmList[]={(const uint8_t *)REST0061 /* 无 */,(const uint8_t *)REST0079 /* 门禁 */,(const uint8_t *)REST0080 /* 水浸 */,(const uint8_t *)REST0081 /* 烟雾 */,
                                    (const uint8_t *)REST0064 /* 防雷 */,(const uint8_t *)REST0082 /* 风扇 */,(const uint8_t *)REST0083 /* 空调 */,(const uint8_t *)REST0084 /* 油机 */,
                                    (const uint8_t *)REST0069 /* 负载熔丝 */,(const uint8_t *)REST0165 /* 电池熔丝 */,(const uint8_t *)REST0072 /* 环境温度 */,(const uint8_t *)REST0085 /* 环境湿度 */,NULL};
void *MonitorAlarmList[]={monitorAlarmList};



const uint8_t * switchAlarmList[]={(const uint8_t *)REST0061 /* 无 */,(const uint8_t *)REST0033 /* 电压 */,(const uint8_t *)REST0086 /* 电流 */,(const uint8_t *)REST0087 /* 下电 */,
                               (const uint8_t *)REST0075 /* 熔丝 */,(const uint8_t *)REST0025 /* 故障 */,(const uint8_t *)REST0088 /* 反接 */,(const uint8_t *)REST0089 /* 温度 */,NULL};
//void *SwitchAlarmList[]={switchAlarmList};


const uint8_t * numberList[] = { (const uint8_t *)"0",(const uint8_t *)"1",(const uint8_t *)"2",(const uint8_t *)"3",(const uint8_t *)" ",NULL};

const uint8_t * alarmBehaviorList[] = {(const uint8_t *)" ",(const uint8_t *)REST0102 /* 过低 */,(const uint8_t *)REST0103 /* 过高 */,(const uint8_t *)REST0092 /* 异常 */,(const uint8_t *)REST0204 /* 断开 */
	                                     ,(const uint8_t *)REST0087 /* 下电 */,(const uint8_t *)REST0025 /* 故障 */,(const uint8_t *)REST0093 /* 通信断 */,(const uint8_t *)REST0094 /* 到期 */,(const uint8_t *)REST0205 /* 恢复 */,(const uint8_t *)REST0096 /* 低压 */,(const uint8_t *)REST0008 /* 停电 */,NULL};

const uint8_t *branchList[] = {(const uint8_t *)" ",(const uint8_t *)REST0097 /* 相 */,(const uint8_t *)REST0098 /* 分路 */,(const uint8_t *)REST0098 /* 分路 */,
                               (const uint8_t *)REST0099 /* 模块 */,(const uint8_t *)"DI",(const uint8_t *)REST0101 /* 智能开关 */,NULL}	;																		 
								

const uint8_t *dataTimeList[] =  {(const uint8_t *)REST0105 /* 年 */,(const uint8_t *)REST0106 /* 月 */,(const uint8_t *)REST0107 /* 日 */,(const uint8_t *)REST0108 /* 时 */,(const uint8_t *)REST0109 /* 分 */,(const uint8_t *)REST0110 /* 秒 */,NULL};															 
															 
const uint8_t *recordUnvail1[]	= {(const uint8_t *)"no record"	,NULL};
const uint8_t *recordUnvail2[]	= {(const uint8_t *)" ",NULL};

const uint8_t *alarmStatuList[] = {(const uint8_t *)"happen",(const uint8_t *)"recover"	,NULL};
																			 
uint8_t itemOnSetPrioAlarmMenu(Display *_display,Item **p)
{
	   memset( ADDR8( DISPLAY_BUFF(0)),0,20);
	
	  DISPLAY_BUFF(0) = 1;
	 // pSetPrioACAlarmMenu = DISPLAY_ITEM_BUFF;
	*p = DISPLAY_ITEM_BUFF;
	
	
	DISPLAY_ITEM(*p, (uint8_t *)REST0066 /* 告警类型: %l */,  ADDR( DISPLAY_BUFF(10)),ADDR8( DISPLAY_BUFF(0)), MODIFI_PARA);
	DISPLAY_ITEM(NULL,                    (uint8_t *)REST0067 /* 优先级:   %l */,  PrioAlarmList,ADDR8( DISPLAY_BUFF(1)), MODIFI_PARA);      
	DISPLAY_ITEM_END(NULL); 
	 return 0;
}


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

void *AlarmDisplayList[]={acAlarmList,numberList};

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

/////////////////////////////////////////////////密码输入页////////////////////////////////////////////////////////////////

const u8 *PassWordList[]={(const u8 *)"0",(const u8 *)"1",(const u8 *)"2",(const u8 *)"3",(const u8 *)"4",										 
										      (const u8 *)"5",(const u8 *)"6",(const u8 *)"7",(const u8 *)"8",(const u8 *)"9",	
										      (const u8 *)"*",(const u8 *)"*",NULL,	
										
};


void *PassList[]={PassWordList,PassWordList,PassWordList,PassWordList};


const uint8_t *authStatusTexts[] = {
    (const uint8_t *)REST0219 /* 未授权 */,
    (const uint8_t *)REST0221 /* 用户授权 */,
    (const uint8_t *)REST0222 /* 管理员授权 */,
    NULL
};
void *authStatusList[] = {authStatusTexts};

uint8_t itemPasswordMenu(Display *_display)
{
	  extern uint8_t g_auth_level;
    pPASSWORD = DISPLAY_ITEM_BUFF;
	  DISPLAY_ITEM(pPASSWORD, (uint8_t *)"%l", authStatusList, (uint8_t *)&g_auth_level, NONE_DO);
    DISPLAY_ITEM(NULL,      (uint8_t*)REST0218 /* 密码: %x%x%x%x */,PassList,passwordshow,MODIFI_PARA);	
	  DISPLAY_ITEM(NULL,      (uint8_t *)REST0223 /* 修改密码 */, NULL,(uint8_t *)(&pChangePwdMenu), NEXT_SCREEN);
	
    DISPLAY_ITEM_END(NULL);
    return 0;
}

const u8 *ChangePwdList[]={(const u8 *)REST0224 /* 待修改 */,(const u8 *)REST0225 /* 不匹配,修改失败 */,(const u8 *)REST0226 /* 修改成功 */,NULL};

void *changePwdList[]={ChangePwdList};

uint8_t itemChangePwdMenu(Display *_display)
{
    
	  memset( ADDR8( DISPLAY_BUFF(0)),0,6);
	  memset( ADDR8( DISPLAY_BUFF(6)),11,8);
	
    pChangePwdMenu = DISPLAY_ITEM_BUFF;
	  DISPLAY_ITEM(pChangePwdMenu, (uint8_t *)"%l", changePwdList, ADDR8( DISPLAY_BUFF(0)), NONE_DO);
    DISPLAY_ITEM(NULL,           (uint8_t *)REST0227 /* 一次输入新密码 %x%x%x%x */,PassList, ADDR8( DISPLAY_BUFF(6)), MODIFI_PARA);
	  DISPLAY_ITEM(NULL,           (uint8_t *)REST0228 /* 再次输入新密码 %x%x%x%x */,PassList, ADDR8( DISPLAY_BUFF(10)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}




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




// ========== 参数操作日志中文名称表（索引=allpara.h中ID，1~59） ==========
// pos: 0=Byte3(MSB), 1=Byte2, 2=Byte1, 3=Byte0(LSB)
const uint8_t *paraSubNameTable[60][4] = {
    /*0*/ {NULL, NULL, NULL, NULL},
    /*1*/ {(const uint8_t *)REST0230 /* 电流1A系数 */,     NULL, NULL, NULL},
    /*2*/ {(const uint8_t *)REST0231 /* 电流1A负系数 */,   NULL, NULL, NULL},
    /*3*/ {(const uint8_t *)REST0232 /* 电流1B系数 */,     NULL, NULL, NULL},
    /*4*/ {(const uint8_t *)REST0233 /* 电流1B负系数 */,   NULL, NULL, NULL},
    /*5*/ {(const uint8_t *)REST0234 /* 电流1A零点 */,     NULL, NULL, NULL},
    /*6*/ {(const uint8_t *)REST0235 /* 电流1A负零点 */,   NULL, NULL, NULL},
    /*7*/ {(const uint8_t *)REST0236 /* 电流1B零点 */,     NULL, NULL, NULL},
    /*8*/ {(const uint8_t *)REST0237 /* 电流1B负零点 */,   NULL, NULL, NULL},
    /*9*/ {(const uint8_t *)REST0238 /* 电压1系数 */,      NULL, NULL, NULL},
    /*10*/{(const uint8_t *)REST0239 /* 电压1零点 */,      NULL, NULL, NULL},
    /*11*/{(const uint8_t *)REST0240 /* 电流2A系数 */,     NULL, NULL, NULL},
    /*12*/{(const uint8_t *)REST0241 /* 电流2A负系数 */,   NULL, NULL, NULL},
    /*13*/{(const uint8_t *)REST0242 /* 电流2B系数 */,     NULL, NULL, NULL},
    /*14*/{(const uint8_t *)REST0243 /* 电流2B负系数 */,   NULL, NULL, NULL},
    /*15*/{(const uint8_t *)REST0244 /* 电流2A零点 */,     NULL, NULL, NULL},
    /*16*/{(const uint8_t *)REST0245 /* 电流2A负零点 */,   NULL, NULL, NULL},
    /*17*/{(const uint8_t *)REST0246 /* 电流2B零点 */,     NULL, NULL, NULL},
    /*18*/{(const uint8_t *)REST0247 /* 电流2B负零点 */,   NULL, NULL, NULL},
    /*19*/{(const uint8_t *)REST0248 /* 电压2系数 */,      NULL, NULL, NULL},
    /*20*/{(const uint8_t *)REST0249 /* 电压2零点 */,      NULL, NULL, NULL},
    /*21*/{(const uint8_t *)REST0250 /* 限流追踪模式 */,(const uint8_t *)REST0251 /* 限流系数 */,
           (const uint8_t *)REST0252 /* 调压步长 */,    (const uint8_t *)REST0253 /* 自动均充使能 */},
    /*22*/{(const uint8_t *)REST0254 /* 均充进入电流阈 */,(const uint8_t *)REST0255 /* 均充退出电流阈 */, NULL, NULL},
    /*23*/{(const uint8_t *)REST0256 /* 均充保持延时 */,(const uint8_t *)REST0257 /* 均充最长退出 */,
           (const uint8_t *)REST0258 /* 浮充锁定时长 */,(const uint8_t *)REST0259 /* 测试持续时长 */},
    /*24*/{(const uint8_t *)REST0260 /* 分路1额定容量 */,(const uint8_t *)REST0261 /* 分路2额定容量 */,
           (const uint8_t *)REST0262 /* 分路3额定容量 */,(const uint8_t *)REST0263 /* 分路4额定容量 */},
    /*25*/{(const uint8_t *)REST0264 /* 分路1电流使能 */,(const uint8_t *)REST0265 /* 分路2电流使能 */,
           (const uint8_t *)REST0266 /* 分路3电流使能 */,(const uint8_t *)REST0267 /* 分路4电流使能 */},
    /*26*/{(const uint8_t *)REST0268 /* 分路1电流量程 */,(const uint8_t *)REST0269 /* 分路2电流量程 */,
           (const uint8_t *)REST0270 /* 分路3电流量程 */,(const uint8_t *)REST0271 /* 分路4电流量程 */},
    /*27*/{(const uint8_t *)REST0272 /* 浮充电压 */,    (const uint8_t *)REST0273 /* 均充电压 */,      NULL, NULL},
    /*28*/{(const uint8_t *)REST0274 /* 测试电压 */,    (const uint8_t *)REST0275 /* 安全下限电压 */,  NULL, NULL},
    /*29*/{(const uint8_t *)REST0276 /* 交流告警等级 */, NULL, NULL, NULL},
    /*30*/{(const uint8_t *)REST0277 /* 直流告警等级 */, NULL, NULL, NULL},
    /*31*/{(const uint8_t *)REST0278 /* 电池告警等级 */, NULL, NULL, NULL},
    /*32*/{(const uint8_t *)REST0279 /* 模块告警等级 */, NULL, NULL, NULL},
    /*33*/{(const uint8_t *)REST0280 /* 监控告警等级 */, NULL, NULL, NULL},
    /*34*/{(const uint8_t *)REST0281 /* 开关告警等级 */, NULL, NULL, NULL},
    /*35*/{(const uint8_t *)REST0282 /* 交流过压阈值 */,(const uint8_t *)REST0283 /* 交流欠压阈值 */, NULL, NULL},
    /*36*/{(const uint8_t *)REST0284 /* 频率上限阈值 */,(const uint8_t *)REST0285 /* 频率下限阈值 */, NULL, NULL},
    /*37*/{(const uint8_t *)REST0286 /* 温度上限阈值 */,(const uint8_t *)REST0287 /* 温度下限阈值 */, NULL, NULL},
    /*38*/{(const uint8_t *)REST0288 /* 湿度上限阈值 */,(const uint8_t *)REST0289 /* 湿度下限阈值 */, NULL, NULL},
    /*39*/{(const uint8_t *)REST0290 /* 直流过压阈值 */,(const uint8_t *)REST0291 /* 直流欠压阈值 */, NULL, NULL},
    /*40*/{(const uint8_t *)REST0292 /* 告警使能 */,    NULL, NULL, NULL},
    /*41*/{(const uint8_t *)REST0293 /* DI模式配置 */,  NULL, NULL, NULL},
    /*42*/{(const uint8_t *)REST0294 /* DI1告警类型 */,(const uint8_t *)REST0295 /* DI2告警类型 */,
           (const uint8_t *)REST0296 /* DI3告警类型 */,(const uint8_t *)REST0297 /* DI4告警类型 */},
    /*43*/{(const uint8_t *)REST0298 /* DI5告警类型 */,(const uint8_t *)REST0299 /* DI6告警类型 */,
           (const uint8_t *)REST0300 /* DI7告警类型 */,(const uint8_t *)REST0301 /* DI8告警类型 */},
    /*44*/{(const uint8_t *)REST0302 /* DI9告警类型 */,(const uint8_t *)REST0303 /* DI10告警类型 */,NULL, NULL},
    /*45*/{(const uint8_t *)REST0304 /* 下电1下电电压 */,(const uint8_t *)REST0305 /* 下电1恢复电压 */, NULL, NULL},
    /*46*/{(const uint8_t *)REST0306 /* 下电1电量阈值 */,(const uint8_t *)REST0307 /* 下电1容量阈值 */, NULL, NULL},
    /*47*/{(const uint8_t *)REST0308 /* 下电1定时T1 */,  NULL, NULL, NULL},
    /*48*/{(const uint8_t *)REST0309 /* 下电1定时T2 */,  NULL, NULL, NULL},
    /*49*/{(const uint8_t *)REST0310 /* 下电1免责T3 */,  NULL, NULL, NULL},
    /*50*/{(const uint8_t *)REST0311 /* 下电1免责T4 */,  NULL, NULL, NULL},
    /*51*/{(const uint8_t *)REST0312 /* 下电1下电模式 */,(const uint8_t *)REST0313 /* 下电1延时时间 */, NULL, NULL},
    /*52*/{(const uint8_t *)REST0314 /* 下电2下电电压 */,(const uint8_t *)REST0315 /* 下电2恢复电压 */, NULL, NULL},
    /*53*/{(const uint8_t *)REST0316 /* 下电2电量阈值 */,(const uint8_t *)REST0317 /* 下电2容量阈值 */, NULL, NULL},
    /*54*/{(const uint8_t *)REST0318 /* 下电2定时T1 */,  NULL, NULL, NULL},
    /*55*/{(const uint8_t *)REST0319 /* 下电2定时T2 */,  NULL, NULL, NULL},
    /*56*/{(const uint8_t *)REST0320 /* 下电2免责T3 */,  NULL, NULL, NULL},
    /*57*/{(const uint8_t *)REST0321 /* 下电2免责T4 */,  NULL, NULL, NULL},
    /*58*/{(const uint8_t *)REST0322 /* 下电2下电模式 */,(const uint8_t *)REST0323 /* 下电2延时时间 */, NULL, NULL},
    /*59*/{(const uint8_t *)REST0324 /* 用户密码 */, NULL, NULL, NULL},
};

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
uint8_t itemUsbExportMenu(Display *_display)
{
    static const uint8_t *usbExpList[] = {
        (const uint8_t *)"告警记录",
        (const uint8_t *)"运行记录",
        (const uint8_t *)"事件记录",
        (const uint8_t *)"操作日志",
        NULL
    };
    pUsbExportMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pUsbExportMenu, (uint8_t *)"导出类型: %l",
                 (void *)usbExpList, ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

/////////////////////////////////////////////////告警设置子菜单////////////////////////////////////////////////////////////////
uint8_t itemAlarmSetMenu(Display *_display)
{
    pAlarmSetMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pAlarmSetMenu, (uint8_t *)REST0163 /* 告警阀值设置 */,   NULL,(uint8_t *)(&pSetAlarmThdMenu),      NEXT_SCREEN);
    DISPLAY_ITEM(NULL,           (uint8_t *)REST0211 /* 交流告警优先级 */, NULL,(uint8_t *)(&pSetPrioACAlarmMenu),    NEXT_SCREEN);
    DISPLAY_ITEM(NULL,           (uint8_t *)REST0212 /* 直流告警优先级 */, NULL,(uint8_t *)(&pSetPrioDCAlarmMenu),    NEXT_SCREEN);
    DISPLAY_ITEM(NULL,           (uint8_t *)REST0213 /* 电池告警优先级 */, NULL,(uint8_t *)(&pSetPrioBatAlarmMenu),   NEXT_SCREEN);
    DISPLAY_ITEM(NULL,           (uint8_t *)REST0214 /* 模块告警优先级 */, NULL,(uint8_t *)(&pSetPrioModuleAlarmMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL,           (uint8_t *)REST0215 /* 监控告警优先级 */, NULL,(uint8_t *)(&pSetPrioMonitorAlarmMenu),NEXT_SCREEN);
    DISPLAY_ITEM(NULL,           (uint8_t *)REST0216 /* 开关告警优先级 */, NULL,(uint8_t *)(&pSetPrioSwitchAlarmMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL,           (uint8_t *)REST0217 /* DI告警配置 */,    NULL,(uint8_t *)(&pSetDiAlarmMenu),        NEXT_SCREEN);
    DISPLAY_ITEM_END(NULL);
    return 0;
}



uint8_t  itemAlarmThdMenu(Display *_display)
{
	  memset( ADDR8( DISPLAY_BUFF(0)),0,40);
	
	   pSetAlarmThdMenu = DISPLAY_ITEM_BUFF;
	  
	     DISPLAY_ITEM(pSetAlarmThdMenu            , (uint8_t *)REST0166 /* 交流过压   %G.1V */ ,  ADDR8( DISPLAY_BUFF(0)),  NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)REST0167 /* 交流欠压   %G.1V */ ,  ADDR8( DISPLAY_BUFF(2)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)REST0168 /* 频率上限   %G.1Hz */ ,  ADDR8( DISPLAY_BUFF(4)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)REST0169 /* 频率下限   %G.1Hz */ ,  ADDR8( DISPLAY_BUFF(6)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)REST0170 /* 温度上限   %G.2℃ */ ,  ADDR8( DISPLAY_BUFF(8)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)REST0171 /* 温度下限   %G.2℃ */ ,  ADDR8( DISPLAY_BUFF(10)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)REST0172 /* 湿度上限   %G.2%RH */ ,  ADDR8( DISPLAY_BUFF(12)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)REST0173 /* 湿度下限   %G.2%RH */ ,  ADDR8( DISPLAY_BUFF(14)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)REST0174 /* 直流过压   %G.2V */ ,  ADDR8( DISPLAY_BUFF(16)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)REST0175 /* 直流欠压   %G.2V */ ,  ADDR8( DISPLAY_BUFF(18)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
       DISPLAY_ITEM_END(NULL); 
	    return 0;
}

const uint8_t * diAlarmList[] = {(const uint8_t *)"DI1",(const uint8_t *)"DI2",(const uint8_t *)"DI3",(const uint8_t *)"DI4",
                                 (const uint8_t *)"DI5",(const uint8_t *)"DI6",(const uint8_t *)"DI7",(const uint8_t *)"DI8",
                                 (const uint8_t *)"DI9",(const uint8_t *)"DI10",NULL};
void * DiAlarmList[]={diAlarmList};


const uint8_t * diTriggerList[] = {(const uint8_t *)REST0176 /* 有信号触发 */,(const uint8_t *)REST0177 /* 无信号触发 */,NULL};
                                
void * DiTriggerList[]={diTriggerList};


uint8_t itemDiAlarmSetMenu(Display *_display)
{
	  memset( ADDR8( DISPLAY_BUFF(0)),0,40);
	
	   // 初始化缓存标记位
	   VALU8(DISPLAY_BUFF(10))=0xFF;
	   VALU8(DISPLAY_BUFF(9))=0xFF;
	   VALU8(DISPLAY_BUFF(8))=0xFF;
	  pSetDiAlarmMenu = DISPLAY_ITEM_BUFF;
	
	  DISPLAY_ITEM(pSetDiAlarmMenu, (uint8_t *)"%l",      DiAlarmList,ADDR8( DISPLAY_BUFF(0)), MODIFI_PARA);
	  DISPLAY_ITEM(NULL , (uint8_t *)REST0066 /* 告警类型: %l */,   MonitorAlarmList,ADDR8( DISPLAY_BUFF(1)), MODIFI_PARA);
	  DISPLAY_ITEM(NULL , (uint8_t *)REST0178 /* 触发方式: %l */,   DiTriggerList,   ADDR8( DISPLAY_BUFF(2)), MODIFI_PARA);
	  DISPLAY_ITEM_END(NULL); 
	   return 0;
	
}











//------------------------------铅酸电池管理菜单------------------------------------


const uint8_t *changeModeList[] = {(const uint8_t *)REST0061 /* 无 */,(const uint8_t *)REST0112 /* 转浮充 */,(const uint8_t *)REST0113 /* 转均充 */, (const uint8_t *)REST0114 /* 转测试 */,NULL};
void *ChangeModeList[] = {changeModeList};

const uint8_t *limitCurModeList[]={(const uint8_t *)REST0115 /* 全路追踪 */,(const uint8_t *)REST0116 /* 单路追踪 */,NULL};
void *LimitCurModeList[] = {limitCurModeList};



uint8_t itemShowPbManagerMenu(Display *_display)
{
	    pSetPbManagerMenu = DISPLAY_ITEM_BUFF;
	    DISPLAY_ITEM(pSetPbManagerMenu,(uint8_t *)REST0130 /* 电池参数 */      ,NULL,(uint8_t *)(&pSetBattParaMenu),NEXT_SCREEN);
	    DISPLAY_ITEM(NULL             ,(uint8_t *)REST0131 /* 限流与测试设置 */,NULL,(uint8_t *)(&pSetPbLimitParaMenu),NEXT_SCREEN);
	    DISPLAY_ITEM(NULL             ,(uint8_t *)REST0132 /* 电池充电设置 */  ,NULL,(uint8_t *)(&pSetPbEqualParaMenu),NEXT_SCREEN);
	 //   DISPLAY_ITEM(NULL             ,(uint8_t *)"电池测试设置",(uint8_t *)(&pSetTestParaMenu),NULL,NEXT_SCREEN);
	
	     DISPLAY_ITEM_END(NULL); 
       return 0;
}



uint8_t itemShowBattParaMenu(Display *_display)
{ 
	    pSetBattParaMenu = DISPLAY_ITEM_BUFF;
	    memset( ADDR8( DISPLAY_BUFF(0)),0,40);
	
	     
	     DISPLAY_ITEM(pSetBattParaMenu,             (uint8_t *)REST0133 /* 电池分路1   %l */    ,    OnOfflist,               ADDR8( DISPLAY_BUFF(1)),     MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)REST0134 /* 电池分路2   %l */ ,       OnOfflist,               ADDR8( DISPLAY_BUFF(2)),     MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)REST0135 /* 电池分路3   %l */ ,       OnOfflist,               ADDR8( DISPLAY_BUFF(3)),     MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)REST0136 /* 电池分路4   %l */ ,       OnOfflist,               ADDR8( DISPLAY_BUFF(4)),     MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)REST0137 /* 电池容量1  %dAH */ ,   ADDR8( DISPLAY_BUFF(5)),         NULL,                    MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)REST0138 /* 电池容量2  %dAH */ ,   ADDR8( DISPLAY_BUFF(7)),         NULL,                    MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)REST0139 /* 电池容量3  %dAH */ ,   ADDR8( DISPLAY_BUFF(9)),         NULL,                    MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)REST0140 /* 电池容量4  %dAH */ ,   ADDR8( DISPLAY_BUFF(11)),         NULL,                    MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)REST0141 /* 分路1量程   %dA */ ,    ADDR8( DISPLAY_BUFF(13)),        NULL,     MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)REST0142 /* 分路2量程   %dA */ ,    ADDR8( DISPLAY_BUFF(15)),        NULL,     MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)REST0143 /* 分路3量程   %dA */ ,    ADDR8( DISPLAY_BUFF(17)),        NULL,     MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)REST0144 /* 分路4量程   %dA */ ,    ADDR8( DISPLAY_BUFF(19)),        NULL,     MODIFI_PARA);

	
	     DISPLAY_ITEM_END(NULL); 
       return 0;
	
}

uint8_t itemShowEqualParaMenu(Display *_display)
{
	   pSetPbEqualParaMenu = DISPLAY_ITEM_BUFF;
	   memset( ADDR8( DISPLAY_BUFF(0)),0,40);
	   DISPLAY_ITEM(pSetPbEqualParaMenu, (uint8_t *)REST0118 /* 充电模式切换   %l */    , ChangeModeList,          ADDR8( DISPLAY_BUFF(0)),  MODIFI_PARA); 
	   DISPLAY_ITEM(NULL            , (uint8_t *)REST0117 /* 自动均充       %l */    ,  OnOfflist,              ADDR8( DISPLAY_BUFF(1)),  MODIFI_PARA);
	   DISPLAY_ITEM(NULL            , (uint8_t *)REST0145 /* 浮充电压     %F.2V */   ,  ADDR8( DISPLAY_BUFF(2)),    NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	   DISPLAY_ITEM(NULL            , (uint8_t *)REST0146 /* 均充电压     %F.2V */   ,  ADDR8( DISPLAY_BUFF(4)),    NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	   DISPLAY_ITEM(NULL            , (uint8_t *)REST0147 /* 均充持续时长 %G.1h */ ,  ADDR8( DISPLAY_BUFF(6)),     NULL,                     SCREEN_ONE_BYTE|MODIFI_PARA);
	   DISPLAY_ITEM(NULL            , (uint8_t *)REST0148 /* 均充退出延时 %G.1h */ ,  ADDR8( DISPLAY_BUFF(7)),     NULL,                     SCREEN_ONE_BYTE|MODIFI_PARA);
	   DISPLAY_ITEM(NULL            , (uint8_t *)REST0149 /* 浮充锁定时长 %G.1h */ ,  ADDR8( DISPLAY_BUFF(8)),     NULL,                     SCREEN_ONE_BYTE|MODIFI_PARA);
	   DISPLAY_ITEM(NULL            , (uint8_t *)REST0150 /* 启动电流     %G.2A */ ,  ADDR8( DISPLAY_BUFF(9)),         NULL,                     SCREEN_TWO_BYTE|MODIFI_PARA);
     DISPLAY_ITEM(NULL            , (uint8_t *)REST0151 /* 结束电流     %G.2A */ ,  ADDR8( DISPLAY_BUFF(11)),        NULL,                     SCREEN_TWO_BYTE|MODIFI_PARA);
	   
	    DISPLAY_ITEM_END(NULL); 
      return 0;
	
}



uint8_t itemShowLimitParaMenu(Display *_display)
{
	    pSetPbLimitParaMenu = DISPLAY_ITEM_BUFF;
	    memset( ADDR8( DISPLAY_BUFF(0)),0,40);
	
	    DISPLAY_ITEM(pSetPbLimitParaMenu, (uint8_t *)REST0180 /* 限流模式   %l */    ,  LimitCurModeList,           ADDR8( DISPLAY_BUFF(0)),    MODIFI_PARA);
	    DISPLAY_ITEM(NULL,                (uint8_t *)REST0152 /* 限流系数       %G.2C */ ,  ADDR8( DISPLAY_BUFF(1)),       NULL,                    SCREEN_ONE_BYTE|MODIFI_PARA);
	    DISPLAY_ITEM(NULL,                (uint8_t *)REST0121 /* 电压调整步长   %D mV */ ,  ADDR8( DISPLAY_BUFF(2)),       NULL,                     MODIFI_PARA);
	    DISPLAY_ITEM(NULL,                (uint8_t *)REST0153 /* 调整阀值      %G.2A */ ,  ADDR8( DISPLAY_BUFF(3)),        NULL,                    SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,               (uint8_t *)REST0154 /* 安全电压      %F.2V */ ,  ADDR8( DISPLAY_BUFF(5)),         NULL,                   SCREEN_TWO_BYTE|MODIFI_PARA);
	    DISPLAY_ITEM(NULL,                (uint8_t *)REST0155 /* 测试电压      %F.2V */ ,  ADDR8( DISPLAY_BUFF(7)),         NULL,                   SCREEN_TWO_BYTE|MODIFI_PARA);
	    DISPLAY_ITEM(NULL,                (uint8_t *)REST0156 /* 测试持续时长  %G.1h */ ,  ADDR8( DISPLAY_BUFF(9)),        NULL,                    SCREEN_ONE_BYTE|MODIFI_PARA);
	   
	    DISPLAY_ITEM_END(NULL); 
       return 0;
}



uint8_t itemDownElectricParaMenu(Display *_display)
{
	      pDownElectricParaMenu = DISPLAY_ITEM_BUFF;
	      memset( ADDR8( DISPLAY_BUFF(0)),0,40);
	
	      DISPLAY_ITEM(pDownElectricParaMenu,(uint8_t *)REST0181 /* 基本设置 */,    NULL, (uint8_t *)(&pBaseDownElectricParaMenu),  NEXT_SCREEN);
	      DISPLAY_ITEM(NULL                 ,(uint8_t *)REST0182 /* 扩展设置 */,    NULL, (uint8_t *)(&pExternDownElectricParaMenu),  NEXT_SCREEN);
	
	      DISPLAY_ITEM_END(NULL); 
        return 0;
}

Item *pFirstBaseDownElectricParaMenu = NULL; 
Item *pSecondBaseDownElectricParaMenu = NULL; 

uint8_t itemBaseDownElectricParaMenu(Display *_display)
{
	      pBaseDownElectricParaMenu = DISPLAY_ITEM_BUFF;
	      memset( ADDR8( DISPLAY_BUFF(0)),0,40);
	      DISPLAY_ITEM(pBaseDownElectricParaMenu,(uint8_t *)REST0070 /* 一次下电 */,    NULL, (uint8_t *)(&pFirstBaseDownElectricParaMenu),  NEXT_SCREEN);
	      DISPLAY_ITEM(NULL                     ,(uint8_t *)REST0076 /* 二次下电 */,    NULL, (uint8_t *)(&pSecondBaseDownElectricParaMenu),  NEXT_SCREEN);
	
	      DISPLAY_ITEM_END(NULL); 
        return 0;
}



const uint8_t *downModeList[] = {(const uint8_t *)REST0183 /* 电压下电 */,(const uint8_t *)REST0184 /* 时间下电 */,(const uint8_t *)REST0185 /* 电量下电 */, (const uint8_t *)REST0186 /* 容量下电 */,
                                 (const uint8_t *)REST0187 /* 手动下电 */,(const uint8_t *)REST0188 /* 手动上电 */,(const uint8_t *)REST0061 /* 无 */,  NULL};
void *DownModeList[] = {downModeList};


uint8_t  itemFirstDownElectricParaMenu(Display *_display, Item ** p)
{
	    *p = DISPLAY_ITEM_BUFF;
	    memset( ADDR8( DISPLAY_BUFF(0)),0,40);
	    
	     DISPLAY_ITEM(*p,                            (uint8_t *)REST0189 /* 下电模式   %l */,    DownModeList, ADDR8( DISPLAY_BUFF(0)),  MODIFI_PARA);
	     DISPLAY_ITEM(NULL                          ,(uint8_t *)REST0190 /* 下电电压   %F.2V */,   ADDR8( DISPLAY_BUFF(2)),NULL,    SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL                          ,(uint8_t *)REST0206 /* 下电时间   %dmin */,   ADDR8( DISPLAY_BUFF(4)),NULL,                    MODIFI_PARA);
	     DISPLAY_ITEM(NULL                          ,(uint8_t *)REST0192 /* 恢复电压   %F.2V */,   ADDR8( DISPLAY_BUFF(6)),NULL,    SCREEN_TWO_BYTE|MODIFI_PARA);
//	     DISPLAY_ITEM(NULL                          ,(uint8_t *)"下电电量   %F.1KWH",   ADDR8( DISPLAY_BUFF(8)),NULL,    SCREEN_TWO_BYTE|MODIFI_PARA);
//	     DISPLAY_ITEM(NULL                          ,(uint8_t *)"下电容量   %F.1AH",   ADDR8( DISPLAY_BUFF(10)),NULL,    SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM_END(NULL); 
       return 0;
}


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



Item *pFirstExternDownElectricParaMenu = NULL; 
Item *pSecondExternDownElectricParaMenu = NULL; 


uint8_t itemExternDownElectricParaMenu(Display *_display)
{
	      pExternDownElectricParaMenu = DISPLAY_ITEM_BUFF;
	      memset( ADDR8( DISPLAY_BUFF(0)),0,40);
	      DISPLAY_ITEM(pExternDownElectricParaMenu,(uint8_t *)REST0070 /* 一次下电 */,    NULL, (uint8_t *)(&pFirstExternDownElectricParaMenu),  NEXT_SCREEN);
//	      DISPLAY_ITEM(NULL                       ,(uint8_t *)"二次下电",    NULL, (uint8_t *)(&pSecondExternDownElectricParaMenu),  NEXT_SCREEN);
	
	      DISPLAY_ITEM_END(NULL); 
        return 0;
}




uint8_t itemFistExternDownElectricParaMenu(Display *_display)
{
	      pFirstExternDownElectricParaMenu = DISPLAY_ITEM_BUFF;
	       
	      memset( ADDR8( DISPLAY_BUFF(0)),0,40);
	DISPLAY_ITEM(pFirstExternDownElectricParaMenu,(uint8_t *)REST0193 /* [启用][起点->时长] */,    NULL,NULL,  NONE_DO);
	DISPLAY_ITEM(NULL,                            (uint8_t *)"T1[0][10:3->10:32]",    NULL,NULL,  NONE_DO);
	DISPLAY_ITEM(NULL                            ,(uint8_t *)"T2[0][2:30->14:3 ]",    NULL,NULL,  NONE_DO);
	
	      DISPLAY_ITEM_END(NULL); 
        return 0;
}





//Item *pCtrlDownElectricParaMenu = NULL;
//Item *pBaseDownElectricParaMenu = NULL;
//Item *pExternDownElectricParaMenu = NULL;

// ========== 运行记录/事件 中文名表（索引 = mon_id） ==========
const uint8_t *runMonNameTable[] = {
    (const uint8_t *)REST0329 /* 系统电压 */,    // 0
    (const uint8_t *)REST0330 /* 电池电流1 */,  // 1
    (const uint8_t *)REST0331 /* 电池电流2 */,  // 2
    (const uint8_t *)REST0332 /* 整流总电流 */, // 3
    (const uint8_t *)REST0333 /* 光伏总电流 */, // 4

};



//运行记录界面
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

const uint8_t *eventMonNameTable[] = {
    (const uint8_t *)"系统状态",          // 0
    (const uint8_t *)"整流模块开关机",     // 1
    (const uint8_t *)"光伏模块开关机",     // 2
    (const uint8_t *)"RS485通信状态",     // 3
    (const uint8_t *)"CAN通信状态",       // 4
};




//事件记录界面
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


//监视记录设置
uint8_t itemRunMonSetMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 40);
    pRunMonSetMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pRunMonSetMenu, (uint8_t *)REST0335 /* 采样间隔: %d s */,
                 (uint8_t *)&g_sample_interval_s, NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)REST0336 /* 周期变量设置 */,
                 NULL, (uint8_t *)(&pMonVarSelMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL, (uint8_t *)REST0337 /* 事件变量设置 */,
                 NULL, (uint8_t *)(&pEventVarSelMenu), NEXT_SCREEN);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

const uint8_t *onoffList_mon[] = {(const uint8_t *)REST0338 /* 禁用 */, (const uint8_t *)REST0339 /* 启用 */, NULL};

//监视周期变量选择子页
uint8_t itemMonVarSelMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 20);
    DISPLAY_BUFF(0) = 1;

    pMonVarSelMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pMonVarSelMenu, (uint8_t *)"%O/$O",
                 ADDR8(DISPLAY_BUFF(0)), NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(4)), ADDR8(DISPLAY_BUFF(8)), NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)REST0340 /* 使能: %l */,
                 onoffList_mon, ADDR8(DISPLAY_BUFF(10)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

//监视事件变量选择子页
uint8_t itemEventVarSelMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 20);
    DISPLAY_BUFF(0) = 1;

    pEventVarSelMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pEventVarSelMenu, (uint8_t *)"%O/$O",
                 ADDR8(DISPLAY_BUFF(0)), NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(4)), ADDR8(DISPLAY_BUFF(8)), NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)REST0340 /* 使能: %l */,
                 onoffList_mon, ADDR8(DISPLAY_BUFF(10)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}






/**
 *@brief	 屏幕注册函数集合
 *@param	 结构体内容（屏幕指针 屏幕显示函数 屏幕数据更新处理函数）
 *@return
 */
ScreenMessageStruct screenMessageArray[] =
	{
		&pDcdcMenu, itemDcdcMenu, dcdcActiv,
		&pMainMenu, itemMainMenu, NULL,
		&pParamSetMenu, itemParamSetMenu, NULL,
		&pAlarmSetMenu, itemAlarmSetMenu, NULL,
		&pPbBatterySetMenu, itemPbBatterySetMenu, NULL,
		&pCalibrationMenu,itemCalibrationMenu, calibrationFunc,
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
	  &pSetAlarmThdMenu,   	   itemAlarmThdMenu,      SetAlarmThdMenu,
		&pSetDiAlarmMenu,        itemDiAlarmSetMenu,    SetDiAlarmThdMenu,
		&pDownElectricParaMenu,  itemDownElectricParaMenu,NULL,
		&pBaseDownElectricParaMenu,itemBaseDownElectricParaMenu,NULL,
		&pFirstBaseDownElectricParaMenu,wrapper_FistDownParaMenu,SetFirstDownActive,
		&pSecondBaseDownElectricParaMenu,wrapper_SecondDownParaMenu,SetFirstSecondDownActive,
		
		&pExternDownElectricParaMenu,itemExternDownElectricParaMenu,NULL,
		&pFirstExternDownElectricParaMenu,itemFistExternDownElectricParaMenu,NULL,
	  &p4GModeMenu                      ,item4GMenu,NULL,
		&pPASSWORD,  itemPasswordMenu, PasswordPageEnter, 
    &pChangePwdMenu,itemChangePwdMenu, ChangePwdPageEnter,
		 &pRunLogMenu,       itemRunLogMenu,       ShowRunLog,
    &pEventLogMenu,     itemEventLogMenu,     ShowEventLog,
    &pRunMonSetMenu,    itemRunMonSetMenu,    SetRunMonPara,
    &pMonVarSelMenu,    itemMonVarSelMenu,    ShowMonVarSel,
    &pEventVarSelMenu,  itemEventVarSelMenu,  ShowEventVarSel,
		NULL
	};

	bool isParamSettingPage(Item **curScreen)
{
    return (
            
            curScreen == &pSetBattParaMenu ||
            curScreen == &pSetPbEqualParaMenu ||
            curScreen == &pSetPbLimitParaMenu ||
		
            curScreen == &pSetAlarmThdMenu ||
            curScreen == &pSetDiAlarmMenu ||
            curScreen == &pSetPrioACAlarmMenu ||
            curScreen == &pSetPrioDCAlarmMenu ||
            curScreen == &pSetPrioBatAlarmMenu ||
            curScreen == &pSetPrioModuleAlarmMenu ||
            curScreen == &pSetPrioMonitorAlarmMenu ||
            curScreen == &pSetPrioSwitchAlarmMenu ||
            
          
            curScreen == &pFirstBaseDownElectricParaMenu ||
            curScreen == &pSecondBaseDownElectricParaMenu ||
            curScreen == &pCalibrationMenu||
		        curScreen == &pChangePwdMenu);
}

bool isUserSettingPage(Item **curScreen)
{
    return (curScreen == &pSetAlarmThdMenu ||
            curScreen == &pSetDiAlarmMenu ||
            curScreen == &pSetPrioACAlarmMenu ||
            curScreen == &pSetPrioDCAlarmMenu ||
            curScreen == &pSetPrioBatAlarmMenu ||
            curScreen == &pSetPrioModuleAlarmMenu ||
            curScreen == &pSetPrioMonitorAlarmMenu ||
            curScreen == &pSetPrioSwitchAlarmMenu ||
            curScreen == &pFirstBaseDownElectricParaMenu ||
            curScreen == &pSecondBaseDownElectricParaMenu||
		        curScreen == &pChangePwdMenu);
}


// Check if current screen root is within the parameter-setting menu subtree
