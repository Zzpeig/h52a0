#include "./BSP/bitmap.h"   /* P2: bitmap 迁至 BSP（随 alarmType 同域） */
#include "AlarmText.h"   /* P2 God 头拆分：仅用告警显示三函数 */
#include "allpara.h"   /* P2: 参数 ID 词汇表（原经 God 头传递获得） */
#include "ff.h"
#include "ff_gen_drv.h"
#include <stdio.h>
#include "MenuActive.h"
//#include "MenuItem/MenuItem_m.h"
#include "./BSP/RunMon/RunMon.h"
#include "./BSP/ParaLog/ParaLog.h"
#include "./SYSTEM/RTC/rtc.h"
#include "PowerDistribution/PowerDistributionUnit.h"   // gPdu[]：12路PDU下电告警源
#include "JinGuiSwitch/JinGuiSwitch.h"                 // gJinGuiFaultCode[]/gJinGuiOverloadCode[]：京硅故障/过载告警源
#include "./BSP/PARAFAT/Cparafat.h"
#include "AlarmConfig.h"
#include "./BSP/LED/led.h"
#include "./SYSTEM/gpio/gpio.h"
#include "./BSP/CANRULELN/canruleln.h"
#include "DoConfig.h"
#include "MenuItem/MenuItem.h"     // User/MenuItem/




extern FATFS fatfs;
extern "C" void usb_mdelay(const uint32_t msec);
extern volatile uint8_t g_usb_need_replug;
extern Disk_drvTypeDef disk;

int16_t EnvHumidity = 9200;

// ==================== 干接点告警联动全局 ====================
AlarmDoLink_t gDryContactRule[16] = {0};
uint8_t       gDryContactLevel[5] = {0};









// 定义各告警位的宏
#define BIT_A_HIGH    (1 << A_HIGH)
#define BIT_B_HIGH    (1 << B_HIGH)
#define BIT_C_HIGH    (1 << C_HIGH)
#define BIT_A_LOW     (1 << A_LOW)
#define BIT_B_LOW     (1 << B_LOW)
#define BIT_C_LOW     (1 << C_LOW)
#define BIT_A_LACK    (1 << A_LACK)
#define BIT_B_LACK    (1 << B_LACK)
#define BIT_C_LACK    (1 << C_LACK)

#define AC_PHASE_A 0
#define AC_PHASE_B 1
#define AC_PHASE_C 2
 
 
extern GPIO io_port;
uint16_t ShowScreenDelay = SHOW_DELAY;

// 蜂鸣器使能：默认允许告警蜂鸣，掉电由BUZZER_ENABLE恢复
volatile uint8_t gBuzzerEnable = 1;
 
 
 // 交流电压默认值
#define AC_OVER_VOLT_DEFAULT    2800U  //280.0V
#define AC_UNDER_VOLT_DEFAULT   1500U  //150.0V
// 直流电压默认值
#define DC_OVER_VOLT_DEFAULT    5800U  //58.00V
#define DC_UNDER_VOLT_DEFAULT   4500U  //45.00V
// 交流频率默认值
#define AC_OVER_FRQ_DEFAULT     520U  //52.0Hz
#define AC_UNDER_FRQ_DEFAULT    480U  //48.0Hz
// 温度默认值
#define OVER_TEMP_DEFAULT       6000U //60.00℃
#define UNDER_TEMP_DEFAULT      1000U //10.00℃
// 湿度默认值
#define OVER_HUMI_DEFAULT       9500U //95%RH
#define UNDER_HUMI_DEFAULT      3500U //35%RN

#define OVER_INPUT_CUR_DEFAULT       500U //50A输入电流
#define UNDER_OUTPUT_CUR_DEFAULT     5000U//500A输出电流

#define PHASE_LOSS_DEFAULT 500U //50V

#define UINT16_MAX_VAL       0xFFFFU
#define HIGH_16BIT_SHIFT     16


// ========== 4. 全局阈值变量（初始化默认值） ==========
AlarmThdWithDiff_t acOverVoltThd   = {AC_OVER_VOLT_DEFAULT, 50};      // 交流过压阀值
AlarmThdWithDiff_t acUnderVoltThd  = {AC_UNDER_VOLT_DEFAULT, 50};     // 交流欠压阀值
AlarmThdWithDiff_t dcOverVoltThd   = {DC_OVER_VOLT_DEFAULT, 50};      // 直流过压阀值
AlarmThdWithDiff_t dcUnderVoltThd  = {DC_UNDER_VOLT_DEFAULT, 50};     // 直流欠压阀值
AlarmThdWithDiff_t acOverFrqThd    = {AC_OVER_FRQ_DEFAULT, 5};        // 交流过频阀值
AlarmThdWithDiff_t acUnderFrqThd   = {AC_UNDER_FRQ_DEFAULT, 5};       // 交流欠频阀值
AlarmThdWithDiff_t OverTempThd     = {OVER_TEMP_DEFAULT, 50};         // 过温阀值
AlarmThdWithDiff_t UnderTempThd    = {UNDER_TEMP_DEFAULT, 50};        // 欠温阀值
AlarmThdWithDiff_t OverHumiThd     = {OVER_HUMI_DEFAULT, 50};         // 过湿阀值
AlarmThdWithDiff_t UnderHumiThd    = {UNDER_HUMI_DEFAULT, 50};        // 欠湿阀值
AlarmThdWithDiff_t OverInPutCurThd  = {OVER_INPUT_CUR_DEFAULT,50};    //输入过流阀值
AlarmThdWithDiff_t OverOutPutCurThd  = {UNDER_OUTPUT_CUR_DEFAULT,50}; //输出过流阀值
AlarmThdWithDiff_t acPhaseLossVoltThd ={PHASE_LOSS_DEFAULT , 50};//缺相阀值
AlarmThdWithDiff_t OverDiThd ={0,0};                             //Di触发值
AlarmThdWithDiff_t OverDoThd ={0,0};                             //Do触发值
AlarmThdWithDiff_t AcStopThd ={0xA0,0};                          //Do触发值（取任意大于0x0E少于0xE0的值）


//---------------------------交流电流告警------------------------------------------------------------------
#define AC_ALARM_LEN 9

uint8_t AcTragerbuf[ALARM_BITMAP_BUF_LEN(AC_ALARM_LEN)];
uint8_t AcdisableAlarm[ALARM_BITMAP_BUF_LEN(AC_ALARM_LEN)];

Bitmap  AcVoltAlarmTriggerBitmap(AcTragerbuf, AC_ALARM_LEN);
Bitmap  DisableAcVoltAlarmBitmap(AcdisableAlarm, AC_ALARM_LEN);


//----------------------------通用告警--------------------------------------------------------------------
#define BASE_ALARM_LEN 11

uint8_t BaseTragerbuf[ALARM_BITMAP_BUF_LEN(BASE_ALARM_LEN)];
uint8_t BasedisableAlarm[ALARM_BITMAP_BUF_LEN(BASE_ALARM_LEN)];

Bitmap  BaseAlarmTriggerBitmap(BaseTragerbuf, BASE_ALARM_LEN);
Bitmap  DisableBaseAlarmBitmap(BasedisableAlarm, BASE_ALARM_LEN);


//----------------------------DI告警----------------------------------------------------------------------
#define DI_ALARM_LEN 10

uint8_t DiTragerbuf[ALARM_BITMAP_BUF_LEN(DI_ALARM_LEN)];
uint8_t DidisableAlarm[ALARM_BITMAP_BUF_LEN(DI_ALARM_LEN)];

Bitmap  DiAlarmTriggerBitmap(DiTragerbuf, DI_ALARM_LEN);
Bitmap  DisableDiAlarmBitmap(DidisableAlarm, DI_ALARM_LEN);


uint8_t diSource[DI_ALARM_LEN] = {0};


uint8_t DiSecondType[]   =  {MONITOR_DOOR,  MONITOR_WATER,  MONITOR_SMOKE,  MONITOR_LIGHTNING_PROTECTION,
														 MONITOR_FAN,   MONITOR_AIR_CONDITIONER, MONITOR_GENERATOR , MONITOR_LOAD_FUSE,   
														 MONITOR_BATT_FUSE, MONITOR_ENV_TEMP
																		 }; 

uint8_t diCtrMode[ALARM_BITMAP_BUF_LEN(DI_ALARM_LEN)] ;		
Bitmap  DiCtrModeBitmap(diCtrMode, DI_ALARM_LEN);		
																		 
//-----------------------------Do触发告警与市电停电告警																		 
																		 
#define DO_ALARM_LEN 5																		 
uint8_t DoTragerbuf[ALARM_BITMAP_BUF_LEN(DO_ALARM_LEN)];																		 
uint8_t DodisableAlarm[ALARM_BITMAP_BUF_LEN(DO_ALARM_LEN)];																		 

Bitmap  DoAlarmTriggerBitmap(DoTragerbuf, DO_ALARM_LEN);																		 
Bitmap  DisableDoAlarmBitmap(DodisableAlarm, DO_ALARM_LEN);

//---------------------------12路PDU一次下电告警------------------------------------------------------------------
#define PDU_ALARM_LEN  PDU_UNIT_COUNT   // 12
uint8_t PduTragerbuf[ALARM_BITMAP_BUF_LEN(PDU_ALARM_LEN)];
uint8_t PdudisableAlarm[ALARM_BITMAP_BUF_LEN(PDU_ALARM_LEN)];

Bitmap  PduAlarmTriggerBitmap(PduTragerbuf, PDU_ALARM_LEN);
Bitmap  DisablePduAlarmBitmap(PdudisableAlarm, PDU_ALARM_LEN);

//---------------------------京硅智能空开：故障/过载告警位图（12路）-----------------------------------
#define JINGUI_ALARM_LEN  JINGUI_TOTAL_USER   // 12
uint8_t JinGuiFaultTragerbuf[ALARM_BITMAP_BUF_LEN(JINGUI_ALARM_LEN)];
uint8_t JinGuiFaultDisable[ALARM_BITMAP_BUF_LEN(JINGUI_ALARM_LEN)];
uint8_t JinGuiOvlTragerbuf[ALARM_BITMAP_BUF_LEN(JINGUI_ALARM_LEN)];
uint8_t JinGuiOvlDisable[ALARM_BITMAP_BUF_LEN(JINGUI_ALARM_LEN)];

Bitmap  JinGuiFaultAlarmTriggerBitmap(JinGuiFaultTragerbuf, JINGUI_ALARM_LEN);
Bitmap  DisableJinGuiFaultAlarmBitmap(JinGuiFaultDisable, JINGUI_ALARM_LEN);
Bitmap  JinGuiOvlAlarmTriggerBitmap(JinGuiOvlTragerbuf, JINGUI_ALARM_LEN);
Bitmap  DisableJinGuiOvlAlarmBitmap(JinGuiOvlDisable, JINGUI_ALARM_LEN);
																		 

#define REC_ALARM_LEN   MODULE_NUM   // 每个整流模块 1 bit = 32
#define PV_ALARM_LEN    MODULE_NUM   // 每个光伏模块 1 bit = 32

uint8_t RecTriggerBuf[ALARM_BITMAP_BUF_LEN(REC_ALARM_LEN)];
uint8_t PvTriggerBuf[ALARM_BITMAP_BUF_LEN(PV_ALARM_LEN)];
uint8_t RecDisableBuf[ALARM_BITMAP_BUF_LEN(REC_ALARM_LEN)];
uint8_t PvDisableBuf[ALARM_BITMAP_BUF_LEN(PV_ALARM_LEN)];

Bitmap RecAlarmTriggerBitmap(RecTriggerBuf,  REC_ALARM_LEN);
Bitmap PvAlarmTriggerBitmap(PvTriggerBuf,    PV_ALARM_LEN);
Bitmap DisableRecAlarmBitmap(RecDisableBuf,  REC_ALARM_LEN);
Bitmap DisablePvAlarmBitmap(PvDisableBuf,    PV_ALARM_LEN);																	 
																		 
																		 
																		 
uint8_t doSource[DO_ALARM_LEN] = {0};																		 
																		 
																		 

bool doOutPut[10]={0};																 
																		 
void CheckGPIOStatus(void)
{
	  for(uint8_t i=0;i<DI_ALARM_LEN;i++){
	    if(io_port.get_input(i) == DiCtrModeBitmap.CheckBit(i)){
				    diSource[i] = 1;
			}
			else
			{
				    diSource[i] = 0;
			}
			
			
			if(doOutPut[i]){
				  io_port.set_output(i);
			}
			else
			{
				  io_port.clr_output(i);
			}

		}

}
																		 

/**
 * 解析双阈值（上限+下限），保留回差值不变
 * @param tmpdata: Flash读取的32位值压缩到16位变量（高16位=上限阈值，低16位=下限阈值）
 * @param over_thd: 上限阈值结构体（仅更新threshold，back_diff保留）
 * @param under_thd: 下限阈值结构体（仅更新threshold，back_diff保留）
 * 说明：若解析出的上限 < 下限（非法），则不更新阈值，保留原有默认值
 */
static void ParseDoubleThreshold(
    uint32_t tmpdata, 
    AlarmThdWithDiff_t *over_thd, 
    AlarmThdWithDiff_t *under_thd
) {
    // 空指针保护
    if (over_thd == NULL || under_thd == NULL) return;
	
    uint16_t overthreshold, underthreshold;
    
    // 解析高16位=上限阈值，低16位=下限阈值
    overthreshold = (tmpdata >> HIGH_16BIT_SHIFT) & UINT16_MAX_VAL;
    underthreshold = tmpdata & UINT16_MAX_VAL;
    
    // 合法性校验：上限必须 ≥ 下限，否则不更新（保留默认值）
    if (overthreshold < underthreshold) {
        return; // 非法数据，直接返回，不修改原有阈值
    }
	
    // 校验通过，更新阈值（回差值不变）
    over_thd->threshold = overthreshold;    
    under_thd->threshold = underthreshold;
}


/**
 * 解析DI告警类型（按字节逆序赋值）
 * @param tmpdata: Flash读取的16位数据
 * @param dest: 目标数组（DiSecondType）
 * @param start_idx: 数组起始索引
 * @param count: 要解析的DI数量（最多4个）
 * 字节序说明：tmpdata高字节(pdata8[3])→第一个DI，低字节(pdata8[0])→第四个DI
 */
static void ParseDIAlarmType(uint32_t tmpdata, uint8_t *dest, uint8_t start_idx, uint8_t count) {
    // 空指针/参数合法性保护
    if (dest == NULL || count > 4 || (start_idx + count) > 10) return;
    
    uint8_t *pdata8 = (uint8_t *)&tmpdata;
    for (uint8_t i = 0; i < count; i++) {
        if (start_idx + i >= 10) break; // 防止数组越界
        dest[start_idx + i] = pdata8[3 - i]; // 字节逆序赋值
    }
}


void LoadAlarmParaFromFlash(void) {
    uint32_t tmpdata;

    // 1. 加载交流电压阈值
    if (parafat.getPara(AC_VOLT_THD, &tmpdata) == GET_PARA_OK) {
        ParseDoubleThreshold(tmpdata, &acOverVoltThd, &acUnderVoltThd);
      
    }

    // 2. 加载交流频率阈值
    if (parafat.getPara(AC_FRQ_THD, &tmpdata) == GET_PARA_OK) {
        ParseDoubleThreshold(tmpdata, &acOverFrqThd, &acUnderFrqThd);
      
    }

    // 3. 加载温度阈值
    if (parafat.getPara(TEMP_THD, &tmpdata) == GET_PARA_OK) {
        ParseDoubleThreshold(tmpdata, &OverTempThd, &UnderTempThd);
       
    }
		
		
		// 4. 加载湿度阈值
    if (parafat.getPara(HUMI_THD, &tmpdata) == GET_PARA_OK) {
        ParseDoubleThreshold(tmpdata, &OverHumiThd, &UnderHumiThd);
      
    }
		
		// 5. 加载直流电压阈值
    if (parafat.getPara(DC_VOLT_THD, &tmpdata) == GET_PARA_OK) {
        ParseDoubleThreshold(tmpdata, &dcOverVoltThd, &dcUnderVoltThd);
       
    }
		

    // 6. 加载DI控制方式
    if (parafat.getPara(DI_MODE_CONFIG, &tmpdata) == GET_PARA_OK) {
        if (diCtrMode != NULL) {
            *(uint16_t*)diCtrMode = *((uint16_t*)&tmpdata + 1);
        }
    }

    // 7. 加载DI1~DI4告警类型
    if (parafat.getPara(DI_ALARM_TYPE1, &tmpdata) == GET_PARA_OK) {
        ParseDIAlarmType(tmpdata, DiSecondType, 0, 4);
    }

    // 8. 加载DI5~DI8告警类型
    if (parafat.getPara(DI_ALARM_TYPE2, &tmpdata) == GET_PARA_OK) {
        ParseDIAlarmType(tmpdata, DiSecondType, 4, 4);
    }

    // 9. 加载DI9~DI10告警类型
    if (parafat.getPara(DI_ALARM_TYPE3, &tmpdata) == GET_PARA_OK) {
        ParseDIAlarmType(tmpdata, DiSecondType, 8, 2);
    }

    // 10. 加载干接点规则与常态电平
    for (uint8_t i = 0; i < 16; i++) {
        if (parafat.getPara(DRY_CONTACT_RULE0 + i, &tmpdata) == GET_PARA_OK) {
            gDryContactRule[i].enable = (uint8_t)(tmpdata & 0xFF);
            gDryContactRule[i].node   = (uint8_t)((tmpdata >> 8) & 0xFF);
            gDryContactRule[i].index  = (uint8_t)((tmpdata >> 16) & 0xFF);
            gDryContactRule[i].doCh   = (uint8_t)((tmpdata >> 24) & 0xFF);
        }
    }
    for (uint8_t i = 0; i < 5; i++) {
        if (parafat.getPara(DRY_CONTACT_LVL0 + i, &tmpdata) == GET_PARA_OK) {
            gDryContactLevel[i] = (uint8_t)(tmpdata & 0xFF);
        }
    }

    // 11. 加载蜂鸣器使能（读不到时保持默认允许）
    if (parafat.getPara(BUZZER_ENABLE, &tmpdata) == GET_PARA_OK) {
        gBuzzerEnable = (tmpdata & 0xFF) ? 1 : 0;
    }
}



// ==================== 干接点运行联动 ====================
bool IsAlarmTriggered(uint8_t node, uint8_t index)
{
    switch (node) {
        case 0: return AcVoltAlarmTriggerBitmap.CheckBit(index);   // AC
        case 1: return BaseAlarmTriggerBitmap.CheckBit(index);     // BASE
        case 2: return DiAlarmTriggerBitmap.CheckBit(index);       // DI
        case 3: return DoAlarmTriggerBitmap.CheckBit(index);       // DO
        case 4: return RecAlarmTriggerBitmap.CheckBit(index);      // REC
        case 5: return PvAlarmTriggerBitmap.CheckBit(index);       // PV
        default: return false;
    }
}

void UpdateAlarmDoLink(void)
{
    for (uint8_t i = 0; i < 16; i++) {
        if (gDryContactRule[i].enable == 0)
            continue;

        uint8_t ch = gDryContactRule[i].doCh;  // 5~9 对应干接点 1~5
        if (ch < 5 || ch > 9)
            continue;

        bool triggered = IsAlarmTriggered(gDryContactRule[i].node, gDryContactRule[i].index);

        // gDryContactLevel[ch-5]: 0=常态低(触发高), 1=常态高(触发低)
        if (gDryContactLevel[ch - 5] == 0)
            doOutPut[ch] = triggered;   // 常态低 → 触发置高
        else
            doOutPut[ch] = !triggered;  // 常态高 → 触发拉低
    }
}

void AlarmConfig(void)
{
	  
	
	  
	
		DisableAcVoltAlarmBitmap.SetAll();
			
		static uint8_t AcMainType       =  DEVICE_AC ;
		static uint8_t AcSecondType     =  AC_VOLTAGE;
			
	static AlarmBehavior AcBehavior[] = {HIGH_V,HIGH_V,HIGH_V,
																			 LOW_V, LOW_V, LOW_V,
		    															 StopAC,StopAC,StopAC};

		static AlarmEnNum_t  AcCount    = {AC_ALARM_LEN,1};

		static const void * AcUpper [] = {&acOverVoltThd,&acOverVoltThd,&acOverVoltThd,
																			 NULL,          NULL,          NULL,
																			 NULL,          NULL,          NULL};

		static const void * AcLower [] = {NULL,               NULL,                   NULL,
																			 &acUnderVoltThd,    &acUnderVoltThd,        &acUnderVoltThd,
																			 &acPhaseLossVoltThd,&acPhaseLossVoltThd,&acPhaseLossVoltThd};

		static const void * AcSource[] = {&gmoduleAC->Vac[AC_PHASE_A], &gmoduleAC->Vac[AC_PHASE_B], &gmoduleAC->Vac[AC_PHASE_C],//过压
																			 &gmoduleAC->Vac[AC_PHASE_A], &gmoduleAC->Vac[AC_PHASE_B], &gmoduleAC->Vac[AC_PHASE_C],//欠压
																			 &gmoduleAC->Vac[AC_PHASE_A], &gmoduleAC->Vac[AC_PHASE_B], &gmoduleAC->Vac[AC_PHASE_C],//缺相
																			 };//全局初化无效，等gmoduleAC初始化完成后赋值才有效		
																			 
																			 

		gAlarmManager.AlarmRegList_AddNode(gAlarmManager.AlarmRegNode_Create(&AcMainType,
																														 &AcSecondType,
																														 AcBehavior,
																														 AcSource,
																														 AcUpper,
																														 AcLower,
																														 &AcCount,
																														 &AcVoltAlarmTriggerBitmap,
																			                       0x9E,
																			                       &DisableAcVoltAlarmBitmap
																					));

			
			
																			 
																			 
		DisableBaseAlarmBitmap.ClearAll();	//合部启用	
		
    DisableBaseAlarmBitmap.SetBit(10);//禁用交流停电告警
    DisableBaseAlarmBitmap.SetBit(5);	//禁交流频率低告警	
																			 
    //DiCtrModeBitmap.ClearAll();

    static uint8_t BaseMainType[]     = {DEVICE_DC,   DEVICE_DC,   DEVICE_DC,           DEVICE_AC, 
		                                     DEVICE_AC,   DEVICE_AC,   DEVICE_MONITOR_ITEM, DEVICE_MONITOR_ITEM, 
		                                     DEVICE_MONITOR_ITEM, DEVICE_MONITOR_ITEM,DEVICE_AC};
		
		static uint8_t BaseSecondType[]   =  {DC_VOLTAGE,   DC_VOLTAGE,  DC_CURRENT,  AC_CURRENT,
		                                      AC_FREQUENCY, AC_FREQUENCY,MONITOR_ENV_TEMP, MONITOR_ENV_TEMP,     
		                                      MONITOR_ENV_HUMIDITY,MONITOR_ENV_HUMIDITY,AC_POWER_OUT};  
		
  static AlarmBehavior BaseBehavior[] = {HIGH_V,LOW_V,HIGH_V,HIGH_V,HIGH_V,LOW_V,HIGH_V,LOW_V,HIGH_V,LOW_V,NO};
																																						   																	 
			static AlarmEnNum_t  BaseCount  = {BASE_ALARM_LEN,0};	

     static const void * BaseUpper []	= {&dcOverVoltThd,NULL, &OverOutPutCurThd	,&OverInPutCurThd,
   			                                 &acOverFrqThd, NULL, &OverTempThd      ,NULL,
																			   &OverHumiThd ,NULL,&AcStopThd};
		 
		 static const void * BaseLower []	= {NULL,&dcUnderVoltThd, NULL	,NULL,
   			                                 NULL, &acUnderFrqThd, NULL,&UnderTempThd,
																			   NULL,&UnderHumiThd,NULL};
		 
	  static const void * BaseSource[]  = {&BattVolt,&BattVolt,&gRecMange->totalModuleCurr,&gmoduleAC->totalInputCur,
			                                   &gmoduleAC->fqr,   &gmoduleAC->fqr, &tempVal[0], &tempVal[0],
			                                   &EnvHumidity,&EnvHumidity,&gmoduleAC->isAcStop};														 
																			   
	
																				 
			gAlarmManager.AlarmRegList_AddNode(gAlarmManager.AlarmRegNode_Create(BaseMainType,
																														 BaseSecondType,
																														 BaseBehavior,
																														 BaseSource,
																														 BaseUpper,
																														 BaseLower,
																														 &BaseCount,
																														 &BaseAlarmTriggerBitmap,
																			                       0xFE,
																			                       &DisableBaseAlarmBitmap
																					));
																				 
																				 
																				 
																				 
																				 
																				 
			DisableDiAlarmBitmap.ClearAll();	//合部启用															 
																				 
			static uint8_t DiMainType = DEVICE_MONITOR_ITEM;
				          
			

			
        static AlarmBehavior DiBehavior = UNNOMAL;
     
        static const void *DiSource[] = { &diSource[0],&diSource[1],&diSource[2],&diSource[3],&diSource[4],
				                                  &diSource[5],&diSource[6],&diSource[7],&diSource[8],&diSource[9]};

        static const void * DiUpper[] = {&OverDiThd};
				
				static AlarmEnNum_t  DiCount  = {DI_ALARM_LEN,1};
				
				
				
				gAlarmManager.AlarmRegList_AddNode(gAlarmManager.AlarmRegNode_Create(&DiMainType,
																														 DiSecondType,
																														 &DiBehavior,
																														 DiSource,
																														 DiUpper,
																														 NULL,
																														 &DiCount,
																														 &DiAlarmTriggerBitmap,
																			                       0x45,//0100 0101
																			                       &DisableDiAlarmBitmap
																					));		
				
				
				
				
				DisableDoAlarmBitmap.ClearAll();//全部启用
				
				static uint8_t DoMainType[] = {DEVICE_DC,DEVICE_DC,DEVICE_DC,DEVICE_DC,DEVICE_DC};
				
				static uint8_t DoSecondType[] = {DC_LOAD_OFF,DC_LOAD_OFF,DC_LOAD_OFF,DC_LOAD_OFF,DC_LOAD_OFF};
				
				static AlarmBehavior DoBehavior[] = {NO,NO,NO,NO,NO};
				
				static const void * DoUpper[] = {&OverDoThd};
				
				
				 static const void *DoSource[]= {&ctrlDownToDo[0].currentAlarm_,&ctrlDownToDo[1].currentAlarm_,&ctrlDownToDo[2].currentAlarm_,&ctrlDownToDo[3].currentAlarm_,&ctrlDownToDo[4].currentAlarm_};
				
				static AlarmEnNum_t  DoCount  = {DO_ALARM_LEN,1};
				 
				 
				gAlarmManager.AlarmRegList_AddNode(gAlarmManager.AlarmRegNode_Create(DoMainType,
																														 DoSecondType,
																														 DoBehavior,
																														 DoSource,
																														 DoUpper,
																														 NULL,
																														 &DoCount,
																														 &DoAlarmTriggerBitmap,
																			                       0xE5,//1110 0101
																			                       &DisableDoAlarmBitmap
																					));		
				
				
				
		  // ========== 12 路 PDU 一次下电告警（DEVICE_SWITCH_STATE / SWITCH_POWER_OFF）==========
    // 复用各 PDU 内 PowerDownManager::currentAlarm_（uint8：0=正常,1=电压低,2=电量低,3=容量低,4=超时）
    // 主类型=开关告警, 子类型=下电; 编号 0~11 区分第几路 -> 显示"开关1"~"开关12"
    {
        DisablePduAlarmBitmap.ClearAll();                      // 全部启用
        static const void *PduSource[PDU_ALARM_LEN];           // 12 个，sourceIncrease=1
        static const void *PduUpper[1];                        // 1 个， upperIncrease=0
        static uint8_t PduMainType = DEVICE_SWITCH_STATE;      // mainIncrease=0
        static uint8_t PduSecondType = SWITCH_POWER_OFF;       // secondIncrease=0
        static AlarmBehavior PduBehavior = NO;                 // behaviorIncrease=0
        static AlarmEnNum_t PduCount = {PDU_ALARM_LEN, 1};
        static const uint32_t pdu_upper_zero = 0;

        for (uint8_t i = 0; i < PDU_ALARM_LEN; i++) {
            PduSource[i] = (const void *)&gPdu[i].ctrl().currentAlarm_;  // ctrl() 返回内部 PowerDownManager&，currentAlarm_ 为 public
        }
        PduUpper[0] = (const void *)&pdu_upper_zero;

        gAlarmManager.AlarmRegList_AddNode(
            gAlarmManager.AlarmRegNode_Create(
                &PduMainType, &PduSecondType, &PduBehavior,
                PduSource, PduUpper, NULL,
                &PduCount,
                &PduAlarmTriggerBitmap,
                0x05,                                // UINT8 源, sourceInc=1, 其余=0
                &DisablePduAlarmBitmap
            ));
    }

		  // ========== 京硅智能空开 故障/过载告警（DEVICE_SWITCH_STATE）==========
    // 故障编码(uint32, 非0即告警) -> 子类型 SWITCH_FAULT；过载编码(uint8, 非0即告警) -> 子类型 SWITCH_CURRENT
    // 编号 = 路号 0~11；value 记录编码原值，可经历史记录反查具体故障位。
    {
        DisableJinGuiFaultAlarmBitmap.ClearAll();
        DisableJinGuiOvlAlarmBitmap.ClearAll();

        static const void *JinGuiFaultSource[JINGUI_ALARM_LEN];   // 32位编码源，sourceInc=1
        static const void *JinGuiOvlSource[JINGUI_ALARM_LEN];     // 8位编码源，sourceInc=1
        static const void *JinGuiUpper[1];
        static uint8_t JinGuiFaultMain = DEVICE_SWITCH_STATE;
        static uint8_t JinGuiFaultSecond = SWITCH_FAULT;
        static AlarmBehavior JinGuiFaultBehavior = BROKEN;        // 故障行为
        static uint8_t JinGuiOvlMain = DEVICE_SWITCH_STATE;
        static uint8_t JinGuiOvlSecond = SWITCH_CURRENT;
        static AlarmBehavior JinGuiOvlBehavior = HIGH_V;          // 过载/过流行为
        static AlarmEnNum_t JinGuiFaultCount = {JINGUI_ALARM_LEN, 1};
        static AlarmEnNum_t JinGuiOvlCount = {JINGUI_ALARM_LEN, 1};
        static const uint32_t jingui_upper_zero = 0;

        for (uint8_t i = 0; i < JINGUI_ALARM_LEN; i++) {
            JinGuiFaultSource[i] = (const void *)&gJinGuiData[i].faultCode;     // uint32
            JinGuiOvlSource[i]   = (const void *)&gJinGuiData[i].overloadCode;  // uint8
        }
        JinGuiUpper[0] = (const void *)&jingui_upper_zero;

        /* 故障编码节点：uint32 源(ctrlTypeBit bit0-1=00) + sourceInc=1 -> 0x04 */
        gAlarmManager.AlarmRegList_AddNode(
            gAlarmManager.AlarmRegNode_Create(
                &JinGuiFaultMain, &JinGuiFaultSecond, &JinGuiFaultBehavior,
                JinGuiFaultSource, JinGuiUpper, NULL,
                &JinGuiFaultCount,
                &JinGuiFaultAlarmTriggerBitmap,
                0x04,                              // UINT32 源, sourceInc=1
                &DisableJinGuiFaultAlarmBitmap
            ));

        /* 过载编码节点：uint8 源(ctrlTypeBit bit0-1=01) + sourceInc=1 -> 0x05 */
        gAlarmManager.AlarmRegList_AddNode(
            gAlarmManager.AlarmRegNode_Create(
                &JinGuiOvlMain, &JinGuiOvlSecond, &JinGuiOvlBehavior,
                JinGuiOvlSource, JinGuiUpper, NULL,
                &JinGuiOvlCount,
                &JinGuiOvlAlarmTriggerBitmap,
                0x05,                              // UINT8 源, sourceInc=1
                &DisableJinGuiOvlAlarmBitmap
            ));
    }

		  // ========== 整流模块告警 ==========
    DisableRecAlarmBitmap.ClearAll();

    static const void *RecSource[REC_ALARM_LEN];           // 32 个，sourceIncrease=1
    static const void *RecUpper[1];                        // 1 个， upperIncrease=0
    static uint8_t RecMainType = DEVICE_MODULE;            // 1 个， mainIncrease=0
    static uint8_t RecSecondType = MODULE_RECTIFIER;       // 1 个， secondIncrease=0
    static AlarmBehavior RecBehavior = UNNOMAL;            // 1 个， behaviorIncrease=0
    static AlarmEnNum_t RecCount = {REC_ALARM_LEN, 1};
    static const uint32_t alarm_upper_zero = 0;

    for (uint8_t i = 0; i < REC_ALARM_LEN; i++) {
        RecSource[i] = (const void *)&gRecData[i]._warnstatus;
    }
    RecUpper[0] = (const void *)&alarm_upper_zero;

    gAlarmManager.AlarmRegList_AddNode(
        gAlarmManager.AlarmRegNode_Create(
            &RecMainType, &RecSecondType, &RecBehavior,
            RecSource, RecUpper, NULL,
            &RecCount,
            &RecAlarmTriggerBitmap,
            0x04,                                // uint32, sourceInc=1, 其余=0
            &DisableRecAlarmBitmap
        ));

    // ========== 光伏模块告警 ==========
    DisablePvAlarmBitmap.ClearAll();

    static const void *PvSource[PV_ALARM_LEN];
    static const void *PvUpper[1];
    static uint8_t PvMainType = DEVICE_MODULE;
    static uint8_t PvSecondType = MODULE_PV;
    static AlarmBehavior PvBehavior = UNNOMAL;
    static AlarmEnNum_t PvCount = {PV_ALARM_LEN, 1};

    for (uint8_t i = 0; i < PV_ALARM_LEN; i++) {
        PvSource[i] = (const void *)&gPvData[i]._warnstatus;
    }
    PvUpper[0] = (const void *)&alarm_upper_zero;

    gAlarmManager.AlarmRegList_AddNode(
        gAlarmManager.AlarmRegNode_Create(
            &PvMainType, &PvSecondType, &PvBehavior,
            PvSource, PvUpper, NULL,
            &PvCount,
            &PvAlarmTriggerBitmap,
            0x04,
            &DisablePvAlarmBitmap
        ));
		
		
		
		
																				 
}   

// 函数：检查指定类型的DI告警是否触发
// 入参：alarm_type = 要检查的告警类型
// 返回值：true=触发告警，false=未触发/未找到类型

bool CheckDiAlarm(uint8_t alarm_type)
{    uint8_t idx;
	 // 安全遍历：范围 0 ~ DI_ALARM_LEN-1，杜绝越界
	for(idx=0;idx<DI_ALARM_LEN; idx++){
		   
		  // 找到对应告警类型的DI通道
	    if(DiSecondType[idx] == alarm_type ){
				   
				  // 检查该通道是否触发告警
				   if(DiAlarmTriggerBitmap.CheckBit(idx)){
						   return true;
					 }
			}
			
	}
	    
        return false;//找不到告警类型
				 
}


/**
 * @brief  统计【配置为指定类型】的DI告警通道总数（只算类型数量，不算触发）
 * @param  alarm_type: 要统计的告警类型
 * @retval 该类型的DI通道数量
 */
uint8_t GetDiAlarmTypeCount(uint8_t alarm_type)
{
    uint8_t idx;
    uint8_t type_count = 0;  // 类型计数

    // 遍历所有DI通道
    for(idx = 0; idx < DI_ALARM_LEN; idx++)
    {
        // 只要类型匹配，就计数 +1
        if(DiSecondType[idx] == alarm_type)
        {
            type_count++;
        }
    }

    return type_count;
}


/**
 * @brief  检查【指定告警类型】的【第n路】是否触发告警
 * @param  alarm_type: 告警类型
 * @param  n: 该类型下的第 n 路（ 从 1 开始）
 * @retval true = 触发, false = 未触发 / 序号越界 / 类型不存在
 */
bool CheckDiAlarmByTypeN(uint8_t alarm_type, uint8_t n)
{
    uint8_t match_count = 0;  // 记录匹配到该类型的序号
    uint8_t idx;

    // 遍历所有DI通道
    for (idx = 0; idx < DI_ALARM_LEN; idx++)
    {
        // 找到属于目标类型的通道
        if (DiSecondType[idx] == alarm_type)
        {
					
					  // 匹配到一个，序号+1
            match_count++;
            // 判断是不是我们要的第 n 路 从1开始
            if (match_count == n)
            {
                // 返回该路的触发状态
                return DiAlarmTriggerBitmap.CheckBit(idx);
            }

          
        }
    }

    // 走到这里 = 类型不存在 或 n 越界
    return false;
}



/**
 * @brief  单相对应欠压告警控制（缺相禁用/正常启用）
 * @param  phase: 相别（AC_PHASE_A/B/C）
 * @param  bit_low: 对应相欠压BIT位（BIT_A_LOW/B_LOW/C_LOW）
 * @param  alarm_subtype: 告警子类型（A_LOW/B_LOW/C_LOW）
 * @param  vac: 该相电压值
 * @retval 无
 */
static void PhaseUndervoltageAlarmCtrl( uint8_t alarm_idx, uint32_t vac)
{
	
	if (vac < acPhaseLossVoltThd.threshold) {
		
        // 缺相：禁用欠压告警
		    DisableAcVoltAlarmBitmap.SetBit(alarm_idx);
			 
        // 清除已触发的告警标志和实时告警
		     if(AcVoltAlarmTriggerBitmap.CheckBit(alarm_idx)){
					 AcVoltAlarmTriggerBitmap.ClearBit(alarm_idx);
					 
            Alarm tmpalarm = {
                DEVICE_AC, AC_VOLTAGE, LOW_V,
                alarm_idx, ALARM_UNRECOVER,
                0, 0, 0
            };
            gAlarmManager.MinusAlarm(&tmpalarm);
          }
				} else {
						// 正常：启用欠压告警
					 if (gmoduleAC->timeOutAcCount[alarm_idx%3] > 0U) {
						DisableAcVoltAlarmBitmap.ClearBit(alarm_idx);
					 }
						
				}
}





void AcOnLineDelect(void)
{
    // 前置校验：核心指针为空直接返回
    if (gmoduleAC == NULL || &gAlarmManager == NULL) {
        return;
    }

    // 校验阈值合法性：避免阈值为0导致误判
    if (acPhaseLossVoltThd.threshold == 0U) {
        return;
    }

    // -------------------------- 第一步：三相电压告警使能控制 --------------------------
		
		
    CRITICAL_ENTER(); 
    if (gmoduleAC->timeOutAcCount[AC_PHASE_A] > 0U) {
       // 设置A相使能
 
			   DisableAcVoltAlarmBitmap.ClearBit(A_HIGH);
			   DisableAcVoltAlarmBitmap.ClearBit(A_LOW);
			   DisableAcVoltAlarmBitmap.ClearBit(A_LACK);
			
			   DisableBaseAlarmBitmap.ClearBit(10);//启用交流停电告警
         DisableBaseAlarmBitmap.ClearBit(5);	//启交流频率低告警	
			
			
    }
    if (gmoduleAC->timeOutAcCount[AC_PHASE_B] > 0U) {
       // 设置B相使能

			   DisableAcVoltAlarmBitmap.ClearBit(B_HIGH);
			   DisableAcVoltAlarmBitmap.ClearBit(B_LOW);
			   DisableAcVoltAlarmBitmap.ClearBit(B_LACK);
			
			
			   DisableBaseAlarmBitmap.ClearBit(10);//启用交流停电告警
         DisableBaseAlarmBitmap.ClearBit(5);	//启交流频率低告警	
			   
    }
    if (gmoduleAC->timeOutAcCount[AC_PHASE_C] > 0U) {
        // 设置C相使能

			   DisableAcVoltAlarmBitmap.ClearBit(C_HIGH);
			   DisableAcVoltAlarmBitmap.ClearBit(C_LOW);
			   DisableAcVoltAlarmBitmap.ClearBit(C_LACK);
			
			
			   DisableBaseAlarmBitmap.ClearBit(10);//启用交流停电告警
         DisableBaseAlarmBitmap.ClearBit(5);	//启交流频率低告警	
			
    }


    // -------------------------- 第二步：缺相时禁用对应相欠压告警 --------------------------
    // A相控制
    PhaseUndervoltageAlarmCtrl(A_LOW, gmoduleAC->Vac[AC_PHASE_A]);
    // B相控制
    PhaseUndervoltageAlarmCtrl(B_LOW, gmoduleAC->Vac[AC_PHASE_B]);
    // C相控制
    PhaseUndervoltageAlarmCtrl(C_LOW, gmoduleAC->Vac[AC_PHASE_C]);

		CRITICAL_EXIT();
}





// 补充：DI通道范围常量
#define DI_CH_MIN         1       // 最小有效DI通道
#define DI_CH_MAX         10      // 最大有效DI通道（DI1-10）
#define DI_TYPE_MAX_VAL   3       // DI告警类型最大有效值（0-3）


/**
 * @brief 根据枚举类型的参数索引设置告警参数
 * @param paraIdx  枚举类型的参数索引（AlarmParaIdx）
 * @param val      要设置的数值（uint16_t）
 * @param ch       DI通道号（默认0，仅SET_DI_TYPE需要指定1-10）
 * @return bool    设置成功返回true，失败返回false
 */
bool SetAlarmPara(AlarmParaIdx paraIdx, uint16_t val, uint8_t ch)
{
    bool ret = false;

    // 通用校验：通道号合法性（仅DI相关参数需要）
    if ((paraIdx == SET_DI_TYPE) && (ch < DI_CH_MIN || ch > DI_CH_MAX)) {
        return false; // DI通道号超出范围
    }
    uint32_t tmpdata;
    // 按枚举值分支处理
    switch (paraIdx)
    {

        // ---------------- 交流电压阈值（32位：高16位过压，低16位欠压） ----------------
        case SET_OVER_AC_VOLT:  parafat.setPara(AC_VOLT_THD,  val, 0, 2); acOverVoltThd.threshold   = val; ret = true; break;
        case SET_LOW_AC_VOLT:   parafat.setPara(AC_VOLT_THD,  val, 1, 2); acUnderVoltThd.threshold  = val; ret = true; break;
				// ---------------- 交流频率阈值（32位：高16位过频，低16位欠频） ----------------
        case SET_OVER_AC_FRQ:   parafat.setPara(AC_FRQ_THD,  val, 0, 2); acOverFrqThd.threshold    = val; ret = true; break;
        case SET_LOW_AC_FRQ:    parafat.setPara(AC_FRQ_THD,  val, 1, 2); acUnderFrqThd.threshold   = val; ret = true; break;
				// ---------------- 温度阈值（32位：高16位过温，低16位欠温） ----------------
        case SET_OVER_TEMP:     parafat.setPara(TEMP_THD,    val, 0, 2); OverTempThd.threshold     = val; ret = true; break;
        case SET_LOW_TEMP:      parafat.setPara(TEMP_THD,    val, 1, 2); UnderTempThd.threshold    = val; ret = true; break;
				// ---------------- 湿度阈值（32位：高16位潮湿，低16位干燥） ----------------
        case SET_OVER_HUMI:     parafat.setPara(HUMI_THD,    val, 0, 2); OverHumiThd.threshold     = val; ret = true; break;
        case SET_LOW_HUMI:      parafat.setPara(HUMI_THD,    val, 1, 2); UnderHumiThd.threshold    = val; ret = true; break;
				// ---------------- 直流电压阈值（32位：高16位过压，低16位欠压） ----------------
        case SET_OVER_DC_VOLT:  parafat.setPara(DC_VOLT_THD, val, 0, 2); dcOverVoltThd.threshold   = val; ret = true; break;
        case SET_LOW_DC_VOLT:   parafat.setPara(DC_VOLT_THD, val, 1, 2); dcUnderVoltThd.threshold  = val; ret = true; break;
        // ---------------- 告警使能（简化：可扩展为32位存储多通道使能） ----------------
        case SET_ALARM_EN:
            if (val == 0 || val == 1) {
                // 若需存储到4字节参数，可扩展：tmpdata = (uint32_t)val;
                // parafat.setPara(ALARM_EN, tmpdata);
                ret = true;
            }
            break;
        // ---------------- DI模式配置（32位参数的高16位存储位图） ----------------
        case SET_DI_MODE:
            if (parafat.getPara(DI_MODE_CONFIG, &tmpdata) == GET_PARA_OK) {
                uint16_t* p16data = (uint16_t*)&tmpdata + 1; // 高16位（第2个16位）
                Bitmap diCtrModeBitmap((uint8_t*)p16data, DI_ALARM_LEN);
                val == 1 ? diCtrModeBitmap.SetBit(ch-1) : diCtrModeBitmap.ClearBit(ch-1);
                parafat.setPara(DI_MODE_CONFIG, tmpdata);
							
							  *(uint16_t*)diCtrMode = *p16data;
                ret = true;
            }
            break;

        // ---------------- DI告警类型（按通道分3组存储） ----------------
        case SET_DI_TYPE:
            uint16_t pid;
							uint8_t pos;
							if (ch <= 4)      { pid = DI_ALARM_TYPE1; pos = ch - 1; }
							else if (ch <= 8) { pid = DI_ALARM_TYPE2; pos = ch - 5; }
							else              { pid = DI_ALARM_TYPE3; pos = ch - 9; }
							parafat.setPara(pid, val, pos, 1);
							DiSecondType[ch-1] = val;
							ret = true;
            break;

        // ---------------- 无效ID/默认 ----------------
        case NO_ID:
        default:
            ret = false;
            break;
    }
    

    return ret;
}

/**
 * @brief 根据参数索引读取告警参数值
 * @param paraIdx  枚举类型的参数索引（AlarmParaIdx）
 * @param val      输出参数：读取到的数值（uint16_t）
 * @param ch       DI通道号（默认0，仅SET_DI_MODE/SET_DI_TYPE需要指定1-10）
 * @return bool    读取成功返回true，失败返回false
 */
bool GetAlarmPara(AlarmParaIdx paraIdx, uint16_t& val, uint8_t ch)
{
    // 初始化输出值为0，避免野值
    val = 0;
    uint32_t tmpdata = 0;

    // 通用校验：DI类参数的通道合法性
    if ((paraIdx == SET_DI_TYPE || paraIdx == SET_DI_MODE) && 
        (ch < DI_CH_MIN || ch > DI_CH_MAX)) {
        return false;
    }

    // 按枚举值分支读取参数
    switch (paraIdx)
    {
        // ---------------- 交流电压阈值（32位：高16位过压，低16位欠压） ----------------
        case SET_OVER_AC_VOLT:
            if (parafat.getPara(AC_VOLT_THD, &tmpdata) == GET_PARA_OK) {
                val = (tmpdata >> 16) & 0xFFFF; // 提取高16位（过压值）
                return true;
            }
            break;

        case SET_LOW_AC_VOLT:
            if (parafat.getPara(AC_VOLT_THD, &tmpdata) == GET_PARA_OK) {
                val = tmpdata & 0xFFFF; // 提取低16位（欠压值）
                return true;
            }
            break;

        // ---------------- 交流频率阈值（32位：高16位过频，低16位欠频） ----------------
        case SET_OVER_AC_FRQ:
            if (parafat.getPara(AC_FRQ_THD, &tmpdata) == GET_PARA_OK) {
                val = (tmpdata >> 16) & 0xFFFF; // 提取高16位（过频值）
                return true;
            }
            break;

        case SET_LOW_AC_FRQ:
            if (parafat.getPara(AC_FRQ_THD, &tmpdata) == GET_PARA_OK) {
                val = tmpdata & 0xFFFF; // 提取低16位（欠频值）
                return true;
            }
            break;

        // ---------------- 温度阈值（32位：高16位过温，低16位欠温） ----------------
        case SET_OVER_TEMP:
            if (parafat.getPara(TEMP_THD, &tmpdata) == GET_PARA_OK) {
                val = (tmpdata >> 16) & 0xFFFF; // 提取高16位（过温值）
                return true;
            }
            break;

        case SET_LOW_TEMP:
            if (parafat.getPara(TEMP_THD, &tmpdata) == GET_PARA_OK) {
                val = tmpdata & 0xFFFF; // 提取低16位（欠温值）
                return true;
            }
            break;
				   // ---------------- 湿度阈值（32位：高16位潮湿，低16位干燥） ----------------
        case SET_OVER_HUMI:
            if (parafat.getPara(HUMI_THD, &tmpdata) == GET_PARA_OK) {
                val = (tmpdata >> 16) & 0xFFFF; // 提取高16位（过温值）
                return true;
            }
            break;

        case SET_LOW_HUMI:
            if (parafat.getPara(HUMI_THD, &tmpdata) == GET_PARA_OK) {
                val = tmpdata & 0xFFFF; // 提取低16位（欠温值）
                return true;
            }
            break;


        // ---------------- 直流电压阈值（32位：高16位过压，低16位欠压） ----------------
        case SET_OVER_DC_VOLT:
            if (parafat.getPara(DC_VOLT_THD, &tmpdata) == GET_PARA_OK) {
                val = (tmpdata >> 16) & 0xFFFF; // 提取高16位（过压值）
                return true;
            }
            break;

        case SET_LOW_DC_VOLT:
            if (parafat.getPara(DC_VOLT_THD, &tmpdata) == GET_PARA_OK) {
                val = tmpdata & 0xFFFF; // 提取低16位（欠压值）
                return true;
            }
            break;

        // ---------------- 告警使能（简化：读取低16位第0位） ----------------
        case SET_ALARM_EN:
            // 若告警使能存储在32位参数的低1位，可扩展为：
            // if (parafat.getPara(ALARM_EN, &tmpdata) == GET_PARA_OK) {
            //     val = tmpdata & 0x01; // 提取使能状态（0/1）
            //     return true;
            // }
            // 暂按基础逻辑实现（需根据实际存储规则调整）
            val = 0; // 默认禁用，可替换为实际读取逻辑
            return true;
            break;

        // ---------------- DI模式配置 ----------------
        case SET_DI_MODE:
            if (parafat.getPara(DI_MODE_CONFIG, &tmpdata) == GET_PARA_OK) {
          
							  uint16_t * p16data = (uint16_t*)&tmpdata + 1; 
							     Bitmap diCtrModeBitmap((uint8_t*)p16data, DI_ALARM_LEN);
							     val = diCtrModeBitmap.CheckBit(ch-1)?1:0;
							
                return true;
            }
            break;

        // ---------------- DI告警类型（按通道读取对应字节的值） ----------------
        case SET_DI_TYPE:
            if (ch <= 4) { // DI1-4 → DI_ALARM_TYPE1
                if (parafat.getPara(DI_ALARM_TYPE1, &tmpdata) == GET_PARA_OK) {
                    uint8_t shift = (4 - ch) * 8; // 通道1→24位，通道2→16位，通道3→8位，通道4→0位
                    val = (tmpdata >> shift) & 0xFF; // 提取目标字节的值
                    return true;
                }
            } else if (ch <= 8) { // DI5-8 → DI_ALARM_TYPE2
                if (parafat.getPara(DI_ALARM_TYPE2, &tmpdata) == GET_PARA_OK) {
                    uint8_t shift = (8 - ch) * 8; // 通道5→24位，通道6→16位，通道7→8位，通道8→0位
                    val = (tmpdata >> shift) & 0xFF; // 提取目标字节的值
                    return true;
                }
            } else if (ch <= DI_CH_MAX) { // DI9-10 → DI_ALARM_TYPE3
                if (parafat.getPara(DI_ALARM_TYPE3, &tmpdata) == GET_PARA_OK) {
                    uint8_t shift = (12 - ch) * 8; // 通道9→8位，通道10→0位
                    val = (tmpdata >> shift) & 0xFF; // 提取目标字节的值
                    return true;
                }
            }
            break;

        // ---------------- 无效ID/默认 ----------------
        case NO_ID:
        default:
            val = 0;
            return false;
    }

    // 读取失败（如参数获取失败）
    return false;
}


void FlashLed(LED_TYPE type,bool on_off,bool logic)
{
	    if(logic){
				led.led_flash(type);
			}else{
				if(on_off){
					 led.led_on(type);
				 }else{
					 led.led_off(type);
				 }
			}
	
}




void Buzzing(bool logic)
{
	   if(logic){
			  io_port.flash_output(16);
		 }else{
			  io_port.set_output(16);
		 }
}

extern "C" void AlarmShowLed(void)
{
	// 1. 判断是否存在任何报警
	bool hasAlarm = AcVoltAlarmTriggerBitmap.HasAnyBitSet()
					|| BaseAlarmTriggerBitmap.HasAnyBitSet()
					|| DiAlarmTriggerBitmap.HasAnyBitSet()
					|| DoAlarmTriggerBitmap.HasAnyBitSet()
	        || RecAlarmTriggerBitmap.HasAnyBitSet()   // 模块故障
          || PvAlarmTriggerBitmap.HasAnyBitSet();   // PV故障

	// 2. 红灯控制：有报警 → 闪烁，无报警 → 常灭
	FlashLed(RED_LED, false, hasAlarm);

	// 3. 蜂鸣器：报警存在 且 报警已启用 且 用户允许蜂鸣 → 响
	bool buzzerOn = hasAlarm && gAlarmManager.alarmIsTrigger && (gBuzzerEnable != 0);
	Buzzing(buzzerOn);

	// 4. 屏幕显示计数递减
	if (ShowScreenDelay > 0) {
		ShowScreenDelay--;
	}

	// 5. 绿灯控制：屏幕关闭 → 闪烁；屏幕显示中 → 常亮
	bool screenOff = (ShowScreenDelay == 0);
	FlashLed(GREEN_LED, true, screenOff);
	
	
//	if(screenOff){
//		
//		  FlashLed(BACK_LIGHT, 1, false);//关背光
//	}
//	else
//	{
//		  FlashLed(BACK_LIGHT, 0, false);//开背光
//	}
	
	FlashLed(BACK_LIGHT, !screenOff, false);
		
}







// 导出失败后重新挂载 FatFS，恢复文件系统可用性；返回1成功，0失败（需用户重插U盘）
static uint8_t ExportRemountFatFS(void)
{
    f_mount(NULL, "0:/", 1);
    disk.is_initialized[0] = 0;          // 清除守卫标志，强制 disk_initialize 重新初始化USB盘
    if (FR_OK == f_mount(&fatfs, "0:/", 1)) {
        g_usb_need_replug = 0;           // 重挂载成功，文件系统已恢复，无需重插
        return 1U;
    }
    g_usb_need_replug = 1;               // 重挂载失败，需用户重新插拔U盘
    return 0U;
}

static int32_t ExportWriteText(FIL *file, const char *text)
{
    UINT bw = 0;
    uint32_t len = 0;
    FRESULT fr;

    if ((file == NULL) || (text == NULL)) {
        return -1;
    }

    len = (uint32_t)strlen(text);
    for (uint8_t retry = 0; retry < 3; retry++) {
        FSIZE_t pos = f_tell(file);          // 记录写入前文件位置
        fr = f_write(file, text, (UINT)len, &bw);
        if ((fr == FR_OK) && (bw == (UINT)len)) {
            return 0;                        // 写入成功
        }
        f_lseek(file, pos);                  // 回退，避免重试导致数据错位
        usb_mdelay(200U);                    // 等U盘内部GC/磨损均衡完成再重试
    }

    return -1;                               // 3次均失败
}

extern "C" int32_t ExportAlarmLogsToUsbTxt(const char *path)
{

    static FIL file;
    FRESULT fr;
    int32_t validCount = 0;

    static Alarm tmpAlarm;
    memset(&tmpAlarm, 0, sizeof(tmpAlarm));

    fr = f_open(&file, path, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK) {
        return -2;
    }

    ExportWriteText(&file, "序号,时间,编号,设备,行为,状态\r\n");

    uint32_t total = warnLog.GetValidCount();
    g_export_in_progress = 1;
    g_export_total = total;
    g_export_cur = 0;
    for (uint32_t i = 0; i < total; ++i) {
        if (!gAlarmManager.readAlarmLog(i, &tmpAlarm)) {
            continue;
        }

        void *DeviceList[] = {
            acAlarmList, dcAlarmList, batAlarmList,
            moduleAlarmList, monitorAlarmList, switchAlarmList
        };
        uint8_t **numberTextList = ChangeAlarmNumText(&tmpAlarm);
        uint8_t **timeTextList = ShowTimeText(tmpAlarm.timestamp);
        uint8_t **statusTextList = ShowAlarmStatu(&tmpAlarm);
        const char *numberText = "";
        const char *timeText = "";
        const char *statusText = "";
        const char *deviceText = "";
        const char *behaviorText = "";
        static char line[256];
        int len;

        if ((numberTextList != NULL) && (numberTextList[0] != NULL)) {
            numberText = (const char *)numberTextList[0];
        }
        if ((timeTextList != NULL) && (timeTextList[0] != NULL)) {
            timeText = (const char *)timeTextList[0];
        }
        if ((statusTextList != NULL) && (statusTextList[0] != NULL)) {
            statusText = (const char *)statusTextList[0];
        }

        if ((tmpAlarm.mainType >= DEVICE_AC) && (tmpAlarm.mainType <= DEVICE_SWITCH_STATE)) {
            const uint8_t * const *devList = (const uint8_t * const *)DeviceList[tmpAlarm.mainType - 1U];
            if (devList[tmpAlarm.secondType] != NULL) {
                deviceText = (const char *)devList[tmpAlarm.secondType];
            }
        }
        if (alarmBehaviorList[tmpAlarm.behavior] != NULL) {
            behaviorText = (const char *)alarmBehaviorList[tmpAlarm.behavior];
        }

        len = snprintf(line,
                       sizeof(line),
                       "%lu,%s,%s,%s,%s,%s\r\n",
                       (unsigned long)(i + 1U),
                       timeText,
                       numberText,
                       deviceText,
                       behaviorText,
                       statusText);

        if ((len <= 0) || (len >= (int)sizeof(line)) || (ExportWriteText(&file, line) < 0)) {
            g_export_cur = validCount;
            f_close(&file);
            g_export_in_progress = 0;
            if (!ExportRemountFatFS()) { g_usb_need_replug = 1; }
            return -3;
        }

        g_export_cur = validCount;  // 每条记录更新进度，避免长时间无响应

        if ((validCount & 0x1FF) == 0 && validCount > 0) {
            f_sync(&file);  // 每512条同步FAT目录项，防止拔出后0字节
        }

        validCount++;
    }

    fr = f_sync(&file);
    if (fr == FR_OK) {
        fr = f_close(&file);
    } else {
        f_close(&file);
    }

    if (fr != FR_OK) {
        g_export_in_progress = 0;
        if (!ExportRemountFatFS()) { g_usb_need_replug = 1; }
        return -3;
    }

    g_export_cur = total;
    vTaskDelay(pdMS_TO_TICKS(100));  // 等待 display 任务读到 100% 进度
    g_export_in_progress = 0;
    return validCount;
}

// ========== 时间戳格式化辅助（秒数 → "YYYY/MM/DD HH:MM:SS"） ==========
static void formatTimestamp(uint32_t sec2000, char *buf, uint16_t bufSize)
{
    DateTimeStruct dt;
    SecondsToDateTime_2000(sec2000, &dt);
    snprintf(buf, bufSize, "%04u/%02u/%02u %02u:%02u:%02u",
             dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second);
}

// ========== 运行监视值格式化（按 MonValueType） ==========
static void formatRunMonValue(uint32_t val, uint8_t val_type, char *buf, uint16_t bufSize)
{
    switch (val_type) {
        case MON_TYPE_INT16:  snprintf(buf, bufSize, "%d",   (int16_t)val);   break;
        case MON_TYPE_UINT16: snprintf(buf, bufSize, "%u",   (uint16_t)val);  break;
        case MON_TYPE_INT32:  snprintf(buf, bufSize, "%ld",  (int32_t)val);   break;
        case MON_TYPE_UINT8:  snprintf(buf, bufSize, "%u",   (uint8_t)val);   break;
        default:              snprintf(buf, bufSize, "%lu",  (unsigned long)val); break;
    }
}

// ========== 事件值格式化（按 mon_id 解析） ==========
static void formatEventValue(uint8_t mon_id, uint32_t val, uint8_t source,
                             char *buf, uint16_t bufSize)
{
    // mon_id=0: 系统状态
    if (mon_id == 0) {
        extern const uint8_t *chargeStatusText[];
        if (val < 7) {
            snprintf(buf, bufSize, "%s", (const char *)chargeStatusText[val]);
        } else {
            snprintf(buf, bufSize, "%lu", (unsigned long)val);
        }
        return;
    }

    // mon_id=1(整流) / 2(光伏): 模块开关机
    if (mon_id == 1 || mon_id == 2) {
        uint8_t modIdx  = (val >> 8) & 0xFF;
        uint8_t onoff   = val & 0xFF;
        extern const uint8_t *onoffText[];
        extern const uint8_t *eventSrcText[];
        const char *typeStr = (mon_id == 1) ? "Rect" : "PV";
        snprintf(buf, bufSize, "%s#%02u %s(%s)",
                 typeStr, modIdx + 1,
                 (const char *)onoffText[onoff & 1],
                 (const char *)eventSrcText[source & 1]);
        return;
    }

    // mon_id=3(RS485) / 4(CAN): 通信状态
    if (mon_id == 3 || mon_id == 4) {
        extern const uint8_t *commStatusText[];
        snprintf(buf, bufSize, "%s",
                 (const char *)((val <= 1) ? commStatusText[val] : commStatusText[0]));
        return;
    }

    // 其他: 通用数值
    snprintf(buf, bufSize, "%lu", (unsigned long)val);
}

// ==================== 导出运行日志 ====================
extern "C" int32_t ExportRunLogToUsbTxt(const char *path)
{
    static FIL file;
    FRESULT fr;
    int32_t validCount = 0;

    fr = f_open(&file, path, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK) {
        return -2;
    }

    ExportWriteText(&file, "序号,时间,变量名,值\r\n");

    uint32_t total = runLog_GetValidCount();
    g_export_in_progress = 1;
    g_export_total = total;
    g_export_cur = 0;
    extern const uint8_t *runMonNameTable[];

    RunMonRecord rec;
    static char line[256];
    char tsBuf[32], valBuf[24];
    const char *nameStr;

    for (uint32_t i = 0; i < total; ++i) {
        if (!runLog_Read(i, &rec)) {
            continue;
        }

        // 时间戳: ts_min(分钟，2000基准) → 秒 → 格式化
        uint32_t ts_sec = rec.ts_min * 60;
        formatTimestamp(ts_sec, tsBuf, sizeof(tsBuf));

        // 变量名
        if (rec.mon_id < g_monVarCount && runMonNameTable[rec.mon_id][0] != '\0') {
            nameStr = (const char *)runMonNameTable[rec.mon_id];
        } else {
            nameStr = "Unknown";
        }

        // 值
        formatRunMonValue(rec.value, rec.val_type, valBuf, sizeof(valBuf));

        int len = snprintf(line, sizeof(line),
                           "%lu,%s,%s,%s\r\n",
                           (unsigned long)(i + 1U),
                           tsBuf, nameStr, valBuf);

        if ((len <= 0) || (len >= (int)sizeof(line)) || (ExportWriteText(&file, line) < 0)) {
            g_export_cur = validCount;
            f_close(&file);
            g_export_in_progress = 0;
            if (!ExportRemountFatFS()) { g_usb_need_replug = 1; }
            return -3;
        }

        g_export_cur = validCount;

        if ((validCount & 0x1FF) == 0 && validCount > 0) {
            f_sync(&file);
        }

        validCount++;
    }

    fr = f_sync(&file);
    if (fr == FR_OK) {
        fr = f_close(&file);
    } else {
        f_close(&file);
    }

    if (fr != FR_OK) {
        g_export_in_progress = 0;
        if (!ExportRemountFatFS()) { g_usb_need_replug = 1; }
        return -3;
    }

    g_export_cur = total;
    vTaskDelay(pdMS_TO_TICKS(100));
    g_export_in_progress = 0;
    return validCount;
}

// ==================== 导出事件日志 ====================
extern "C" int32_t ExportEventLogToUsbTxt(const char *path)
{
    static FIL file;
    FRESULT fr;
    int32_t validCount = 0;

    fr = f_open(&file, path, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK) {
        return -2;
    }

    ExportWriteText(&file, "序号,时间,事件名,事件值\r\n");

    uint32_t total = eventLog_GetValidCount();
    g_export_in_progress = 1;
    g_export_total = total;
    g_export_cur = 0;
    extern const uint8_t *eventMonNameTable[];

    RunMonRecord rec;
    static char line[256];
    char tsBuf[32], valBuf[64];
    const char *nameStr;

    for (uint32_t i = 0; i < total; ++i) {
        if (!eventLog_Read(i, &rec)) {
            continue;
        }

        // 时间戳: ts_min(分钟，2000基准) → 秒 → 格式化
        uint32_t ts_sec = rec.ts_min * 60;
        formatTimestamp(ts_sec, tsBuf, sizeof(tsBuf));

        // 事件名
        if (rec.mon_id < g_eventMonCount && eventMonNameTable[rec.mon_id][0] != '\0') {
            nameStr = (const char *)eventMonNameTable[rec.mon_id];
        } else {
            nameStr = "Unknown";
        }

        // 事件值
        formatEventValue(rec.mon_id, rec.value, rec.source, valBuf, sizeof(valBuf));

        int len = snprintf(line, sizeof(line),
                           "%lu,%s,%s,%s\r\n",
                           (unsigned long)(i + 1U),
                           tsBuf, nameStr, valBuf);

        if ((len <= 0) || (len >= (int)sizeof(line)) || (ExportWriteText(&file, line) < 0)) {
            g_export_cur = validCount;
            f_close(&file);
            g_export_in_progress = 0;
            if (!ExportRemountFatFS()) { g_usb_need_replug = 1; }
            return -3;
        }

        g_export_cur = validCount;

        if ((validCount & 0x1FF) == 0 && validCount > 0) {
            f_sync(&file);
        }

        validCount++;
    }

    fr = f_sync(&file);
    if (fr == FR_OK) {
        fr = f_close(&file);
    } else {
        f_close(&file);
    }

    if (fr != FR_OK) {
        g_export_in_progress = 0;
        if (!ExportRemountFatFS()) { g_usb_need_replug = 1; }
        return -3;
    }

    g_export_cur = total;
    vTaskDelay(pdMS_TO_TICKS(100));
    g_export_in_progress = 0;
    return validCount;
}

// ==================== 导出参数操作日志 ====================
extern "C" int32_t ExportParaOpLogToUsbTxt(const char *path)
{
    static FIL file;
    FRESULT fr;
    int32_t validCount = 0;

    fr = f_open(&file, path, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK) {
        return -2;
    }

    ExportWriteText(&file, "序号,时间,参数名,旧值,新值\r\n");

    uint32_t total = paraOpLog_GetValidCount();
    g_export_in_progress = 1;
    g_export_total = total;
    g_export_cur = 0;
    ParaOpRecord rec;
    static char line[256];
    char tsBuf[32], oldBuf[24], newBuf[24];
    const char *subName;

    for (uint32_t i = 0; i < total; ++i) {
        if (!paraOpLog_Read(i, &rec)) {
            continue;
        }

        // 时间戳: timestamp_min(分钟，G_TS_BASE_YEAR基准) → 秒 → 格式化
        uint32_t ts_sec = rec.timestamp_min * 60 + YearToOffset(G_TS_BASE_YEAR);
        formatTimestamp(ts_sec, tsBuf, sizeof(tsBuf));

        // 参数子段名（按命名空间 ns 路由到对应名表）
        uint8_t id = rec.paraname;
        subName = (const char *)ParaOpLog_GetName(rec.ns, id, rec.position);
        if (!subName) subName = "?";

        // 旧值/新值（按 val_type 格式化，采样间隔 ID=62 始终十进制）
        if (id == 62) {
            snprintf(oldBuf, sizeof(oldBuf), "%lu", (unsigned long)rec.old_value);
            snprintf(newBuf, sizeof(newBuf), "%lu", (unsigned long)rec.new_value);
        } else {
            switch (rec.val_type) {
                case 1:
                    snprintf(oldBuf, sizeof(oldBuf), "%u",
                             (uint8_t)(rec.old_value >> ((3 - rec.position) * 8)));
                    snprintf(newBuf, sizeof(newBuf), "%u",
                             (uint8_t)(rec.new_value >> ((3 - rec.position) * 8)));
                    break;
                case 2:
                    snprintf(oldBuf, sizeof(oldBuf), "%u",
                             (uint16_t)(rec.old_value >> (rec.position == 0 ? 16 : 0)));
                    snprintf(newBuf, sizeof(newBuf), "%u",
                             (uint16_t)(rec.new_value >> (rec.position == 0 ? 16 : 0)));
                    break;
                default:
                    snprintf(oldBuf, sizeof(oldBuf), "0x%08lX", (unsigned long)rec.old_value);
                    snprintf(newBuf, sizeof(newBuf), "0x%08lX", (unsigned long)rec.new_value);
                    break;
            }
        }

        int len = snprintf(line, sizeof(line),
                           "%lu,%s,%s,%s,%s\r\n",
                           (unsigned long)(i + 1U),
                           tsBuf, subName, oldBuf, newBuf);

        if ((len <= 0) || (len >= (int)sizeof(line)) || (ExportWriteText(&file, line) < 0)) {
            g_export_cur = validCount;
            f_close(&file);
            g_export_in_progress = 0;
            if (!ExportRemountFatFS()) { g_usb_need_replug = 1; }
            return -3;
        }

        g_export_cur = validCount;

        if ((validCount & 0x1FF) == 0 && validCount > 0) {
            f_sync(&file);
        }

        validCount++;
    }

    fr = f_sync(&file);
    if (fr == FR_OK) {
        fr = f_close(&file);
    } else {
        f_close(&file);
    }

    if (fr != FR_OK) {
        g_export_in_progress = 0;
        if (!ExportRemountFatFS()) { g_usb_need_replug = 1; }
        return -3;
    }

    g_export_cur = total;
    vTaskDelay(pdMS_TO_TICKS(100));
    g_export_in_progress = 0;
    return validCount;
}
  
// ==================== Export PDU Flash raw data (pdu.bin) ====================
/* Dump PDU param page (FLASH_PARA_PDU = 0x08082000, 4KB, 12 units x 15 slots) to U-disk.
   Same format as parafat.bin / peak.bin: 5A5A5A5A header + 8-byte records. */
extern "C" int32_t ExportPduToUsbBin(const char *path)
{
    static FIL  file;
    FRESULT     fr;
    int32_t     validCount   = 0;
    int32_t     invalidCount = 0;

    fr = f_open(&file, path, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK) {
        printf("[PduBin] Cannot open %s (fr=%d)\r\n", path, (int)fr);
        return -2;
    }

    const uint32_t FLASH_ADDR  = 0x08082000u;    /* FLASH_PARA_PDU */
    const uint32_t FLASH_SIZE  = 0x1000u;        /* 4 KB */
    const uint32_t CHUNK_SIZE  = 256u;
    uint32_t       offset;

    g_export_in_progress = 1;
    g_export_total       = FLASH_SIZE;
    g_export_cur         = 0;

    /* ---- Write raw 4 KB flash to USB ---- */
    for (offset = 0u; offset < FLASH_SIZE; offset += CHUNK_SIZE) {
        uint32_t chunk = CHUNK_SIZE;
        if (offset + chunk > FLASH_SIZE) {
            chunk = FLASH_SIZE - offset;
        }

        UINT bw = 0;
        fr = f_write(&file, (const void *)(FLASH_ADDR + offset), chunk, &bw);
        if ((fr != FR_OK) || (bw != chunk)) {
            printf("[PduBin] write failed at 0x%08lX (fr=%d)\r\n",
                   (unsigned long)offset, (int)fr);
            f_close(&file);
            g_export_in_progress = 0;
            if (!ExportRemountFatFS()) { g_usb_need_replug = 1; }
            return -3;
        }
        g_export_cur = offset + chunk;
    }

    /* ---- Count valid records (8 bytes each, up to 180 = 12 x 15) ---- */
    for (uint32_t rec_off = 8u; rec_off < FLASH_SIZE; rec_off += 8u) {
        uint32_t rec_addr   = FLASH_ADDR + rec_off;
        uint8_t  first_byte = *(volatile uint8_t *)rec_addr;

        if (first_byte == 0xFFu) break;                   /* empty -> stop */

        if (*(volatile uint8_t *)(rec_addr + 7u) != 0xFFu) {
            invalidCount++;
            continue;
        }

        /* CRC8 over id(2B BE) + value(4B LE) = 6 bytes, poly 0x07 */
        uint8_t crc = 0u;
        for (uint32_t j = 0u; j < 6u; j++) {
            crc ^= *(volatile uint8_t *)(rec_addr + j);
            for (uint32_t k = 0u; k < 8u; k++) {
                crc = (crc & 0x80u) ? (uint8_t)((crc << 1u) ^ 0x07u) : (uint8_t)(crc << 1u);
            }
        }
        if (crc == *(volatile uint8_t *)(rec_addr + 6u)) validCount++;
        else                                            invalidCount++;
    }

    fr = f_sync(&file);
    if (fr == FR_OK) {
        fr = f_close(&file);
    } else {
        f_close(&file);
    }

    if (fr != FR_OK) {
        printf("[PduBin] sync/close failed (fr=%d)\r\n", (int)fr);
        g_export_in_progress = 0;
        if (!ExportRemountFatFS()) { g_usb_need_replug = 1; }
        return -3;
    }

    g_export_cur = FLASH_SIZE;
    vTaskDelay(pdMS_TO_TICKS(100u));
    g_export_in_progress = 0;
    printf("[PduBin] OK, valid=%ld invalid=%ld\r\n", (long)validCount, (long)invalidCount);
    return validCount;
}

// ==================== Export Parafat Flash raw data (parafat.bin) ====================
extern "C" int32_t ExportParafatToUsbBin(const char *path)
{
    static FIL  file;
    FRESULT     fr;
    int32_t     validCount   = 0;
    int32_t     invalidCount = 0;

    fr = f_open(&file, path, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK) {
        printf("[ParafatBin] Cannot open %s (fr=%d)\r\n", path, (int)fr);
        return -2;
    }

    const uint32_t FLASH_ADDR  = 0x08080000u;
    const uint32_t FLASH_SIZE  = 0x1000u;        /* 4 KB */
    const uint32_t CHUNK_SIZE  = 256u;
    uint32_t       offset;

    g_export_in_progress = 1;
    g_export_total       = FLASH_SIZE;
    g_export_cur         = 0;

    /* ---- Write raw 4 KB flash to USB ---- */
    for (offset = 0u; offset < FLASH_SIZE; offset += CHUNK_SIZE) {
        uint32_t chunk = CHUNK_SIZE;
        if (offset + chunk > FLASH_SIZE) {
            chunk = FLASH_SIZE - offset;
        }

        UINT bw = 0;
        fr = f_write(&file, (const void *)(FLASH_ADDR + offset), chunk, &bw);
        if ((fr != FR_OK) || (bw != chunk)) {
            printf("[ParafatBin] write failed at 0x%08lX (fr=%d)\r\n",
                   (unsigned long)offset, (int)fr);
            f_close(&file);
            g_export_in_progress = 0;
            if (!ExportRemountFatFS()) { g_usb_need_replug = 1; }
            return -3;
        }
        g_export_cur = offset + chunk;
    }

    /* ---- Scan record area: offset 8+, 8 bytes each, max 511 records ---- */
    const uint32_t RECORD_START = 8u;
    const uint32_t RECORD_END   = FLASH_SIZE;

    for (uint32_t rec_off = RECORD_START; rec_off < RECORD_END; rec_off += 8u) {
        uint32_t rec_addr   = FLASH_ADDR + rec_off;
        uint8_t  first_byte = *(volatile uint8_t *)rec_addr;

        /* paraname first byte 0xFF => empty, stop scanning */
        if (first_byte == 0xFFu) break;

        uint8_t valid_flag = *(volatile uint8_t *)(rec_addr + 7u);
        if (valid_flag != 0xFFu) {
            invalidCount++;
            continue;
        }

        /* CRC8 over paraname(2B BE) + value(4B LE) = 6 bytes */
        uint8_t crc = 0u;
        for (uint32_t j = 0u; j < 6u; j++) {
            crc ^= *(volatile uint8_t *)(rec_addr + j);
            for (uint32_t k = 0u; k < 8u; k++) {
                crc = (crc & 0x80u) ? (uint8_t)((crc << 1u) ^ 0x07u) : (uint8_t)(crc << 1u);
            }
        }
        uint8_t stored_crc = *(volatile uint8_t *)(rec_addr + 6u);
        if (crc == stored_crc) validCount++;
        else                   invalidCount++;
    }

    g_pf_export_valid   = (uint32_t)validCount;
    g_pf_export_invalid = (uint32_t)invalidCount;

    fr = f_sync(&file);
    if (fr == FR_OK) {
        fr = f_close(&file);
    } else {
        f_close(&file);
    }

    if (fr != FR_OK) {
        printf("[ParafatBin] sync/close failed (fr=%d)\r\n", (int)fr);
        g_export_in_progress = 0;
        if (!ExportRemountFatFS()) { g_usb_need_replug = 1; }
        return -3;
    }

    g_export_cur = FLASH_SIZE;
    vTaskDelay(pdMS_TO_TICKS(100u));
    g_export_in_progress = 0;
    printf("[ParafatBin] OK, valid=%ld invalid=%ld\r\n", (long)validCount, (long)invalidCount);
    return validCount;
}

extern "C" int32_t ExportPeakToUsbBin(const char *path)
{
    static FIL  file;
    FRESULT     fr;

    fr = f_open(&file, path, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK) {
        printf("[PeakBin] Cannot open %s (fr=%d)\r\n", path, (int)fr);
        return -2;
    }

    const uint32_t FLASH_ADDR  = 0x08081000u;   /* PEAK_IMPORT_PAGE */
    const uint32_t FLASH_SIZE  = 0x1000u;        /* 4 KB */
    const uint32_t CHUNK_SIZE  = 256u;
    uint32_t       offset;

    g_export_in_progress = 1;
    g_export_total       = FLASH_SIZE;
    g_export_cur         = 0;

    for (offset = 0u; offset < FLASH_SIZE; offset += CHUNK_SIZE) {
        uint32_t chunk = CHUNK_SIZE;
        if (offset + chunk > FLASH_SIZE) {
            chunk = FLASH_SIZE - offset;
        }

        UINT bw = 0;
        fr = f_write(&file, (const void *)(FLASH_ADDR + offset), chunk, &bw);
        if ((fr != FR_OK) || (bw != chunk)) {
            printf("[PeakBin] write failed at 0x%08lX (fr=%d)\r\n",
                   (unsigned long)offset, (int)fr);
            f_close(&file);
            g_export_in_progress = 0;
            if (!ExportRemountFatFS()) { g_usb_need_replug = 1; }
            return -3;
        }
        g_export_cur = offset + chunk;
    }

    fr = f_sync(&file);
    if (fr == FR_OK) {
        fr = f_close(&file);
    } else {
        f_close(&file);
    }

    if (fr != FR_OK) {
        printf("[PeakBin] sync/close failed (fr=%d)\r\n", (int)fr);
        g_export_in_progress = 0;
        if (!ExportRemountFatFS()) { g_usb_need_replug = 1; }
        return -3;
    }

    g_export_cur = FLASH_SIZE;
    vTaskDelay(pdMS_TO_TICKS(100u));
    g_export_in_progress = 0;
    printf("[PeakBin] OK, 4KB written\r\n");
    return 0;
}

// ==================== BuildCompactBin: parse raw BIN → compact valid-only buffer ====================
// 输入：raw_bin[1024]（从U盘读到的原始4096字节/1024 words）
// 输出：compact_buf[]（紧凑格式：[Magic][erase_count+1][valid_record_0][valid_record_1]...）
// 返回：>0=紧凑缓冲区word总数（含header 2 words），-1=magic错误，-2=无有效记录
// 副作用：compact_buf[1] = 原擦除次数 + 1（累加本机物理擦除）
extern "C" int32_t BuildCompactBin(const uint32_t raw_bin[1024], uint32_t compact_buf[1024])
{
    const uint32_t MAGIC = 0x5A5A5A5Au;

    /* 1) 魔数校验 */
    if (raw_bin[0] != MAGIC) {
        printf("[CompactBin] Magic mismatch (0x%08lX)\r\n", (unsigned long)raw_bin[0]);
        return -1;
    }

    /* 2) 复制 header: magic + 擦除次数+1（累加本次擦除） */
    compact_buf[0] = raw_bin[0];
    compact_buf[1] = raw_bin[1] + 1u;

    uint32_t word_idx = 2u;   /* 从 header 之后开始写有效记录 */
    uint32_t valid_cnt = 0u;
    const uint8_t *raw = (const uint8_t *)raw_bin;

    /* 3) 遍历所有记录（offset 8+，每条 8 字节），仅保留有效记录 */
    for (uint32_t rec_off = 8u; rec_off < 4096u; rec_off += 8u) {
        /* 空记录标记 → 停止扫描 */
        if (raw[rec_off] == 0xFFu) break;

        /* flag != 0xFF → 无效记录，跳过 */
        if (raw[rec_off + 7u] != 0xFFu) continue;

        /* CRC8 校验（paraname 2B BE + value 4B LE = 6 bytes） */
        uint8_t crc = 0u;
        for (uint32_t j = 0u; j < 6u; j++) {
            crc ^= raw[rec_off + j];
            for (uint32_t k = 0u; k < 8u; k++) {
                crc = (crc & 0x80u) ? (uint8_t)((crc << 1u) ^ 0x07u) : (uint8_t)(crc << 1u);
            }
        }
        if (crc != raw[rec_off + 6u]) continue;

        /* 有效记录：复制 2 words（8 字节） */
        compact_buf[word_idx++] = *(const uint32_t *)(&raw[rec_off]);
        compact_buf[word_idx++] = *(const uint32_t *)(&raw[rec_off + 4u]);
        valid_cnt++;
    }

    if (valid_cnt == 0u) {
        printf("[CompactBin] No valid records found\r\n");
        return -2;
    }

    printf("[CompactBin] %lu valid records → %lu words (erase_cnt: %lu→%lu)\r\n",
           (unsigned long)valid_cnt, (unsigned long)word_idx,
           (unsigned long)raw_bin[1], (unsigned long)compact_buf[1]);
    return (int32_t)word_idx;
}


