#include "./BSP/MENUITEMCTRL/menuItemCtrl.h"
#include "./BSP/MacroCtrDef.h"
#include <string.h>   // strcpy、strcat 函数
#include  "InitAllFunAndPara.h"
#include "MenuActive.h"
#include "./BSP/PARAFAT/Cparafat.h"
#include "./BSP/CANRULELN/canruleln.h"
#include "./BSP/Rn8209d/rn8209d.h"
#include "PbBatteryManager.h"
#include "FunCallBacK.h"
#include "MenuItem/MenuItem.h"
#include "./BSP/KEY/key.h"   /* P2: password/passwordshow/adminPassWord（extern 收敛） */
#include "DoConfig.h"
#include "./BSP/4G/4gNetWork.h"
#include "./BSP/ParaLog/ParaLog.h"
#include "./BSP/RunMon/RunMon.h"
#include "BatTestLog.h"
#include "PeakShavingManager.h"
#include "PeakFlashImport.h"
#include "gd32f4xx_fmc.h"
#include "./SYSTEM/RTC/rtc.h"
#include "ff.h"
#include "UsbUpgrade.h"
#include "AlarmConfig.h"
#include "PowerDistribution/PowerDistributionUnit.h"   // gPdu[] / PDU 参数导入重载

extern ParaFat parafatPdu;   // 配电单元参数 parafat 实例（InitAllFunAndPara.cpp 定义）

#include "SnmpAcct.h"   /* P2: SNMP 账户/团体字/重载接口（原裸 extern "C" 收敛至此，报告 §4.2-2） */

// itemSysInfoMenu 定义于 MenuItem.cpp（含中文菜单构造），此处声明供 ShowSysInfo 调用
extern uint8_t itemSysInfoMenu(Display *_display);

uint16_t dcvotage = 2000;
uint16_t moduI = 3000;
uint16_t battTtotalI = 4000;
uint16_t battSoc = 5000;
uint16_t temp = 6000;
uint16_t humi = 7000;
uint16_t loadI = 8000;

//uint8_t mode = 0;
uint8_t acmode = 0;
uint8_t shave = 0;
uint8_t glimit = 0;
uint8_t sleepFlag = 0;

uint8_t PasswordPageEnter(Display *_display)
{

	  extern uint8_t  g_auth_level;
   // extern bool     g_admin_active;
    extern TickType_t g_last_key_tick;
   if( DISPLAY_ENTER_FLAG == 1){
    uint16_t input = (uint16_t)password[0] * 1000U
                   + (uint16_t)password[1] * 100U
                   + (uint16_t)password[2] * 10U
                   + (uint16_t)password[3];

    /* 用户密码直读参数镜像（ID 59 PASS_WORD_FLASH）：U 盘导入后立即生效，无需重启。
       读不到记录时沿用编译期默认 0x2FBD（与 FlashParaInit 兜底一致）。
       注意 getPara 按参数类型 memcpy 4 字节，缓冲必须为 32 位。 */
    uint32_t savedPwd32 = 0x2FBD;
    parafat.getPara(PASS_WORD_FLASH, &savedPwd32);
    uint16_t savedPwd = (uint16_t)savedPwd32;

    if (input == adminPassWord) {
        g_auth_level   = AUTH_ADMIN;    // 管理员激活
    } else if (input == savedPwd) {
        g_auth_level   = AUTH_USER;     // 用户激活（30s超时）
        g_last_key_tick = xTaskGetTickCount();
    }
    memset(password, 0, sizeof(password));
		DISPLAY_ENTER_FLAG = 0;
    
	}
    return 0;
}


// ==================== 记录清除（擦除对应 Flash 区 + 重置记录指针）====================
// 权限由菜单进入层 KeyEnterGateCb 拦截；此处再判一次双保险。
// 交互：确认页"是/否"列表默认"否"，选"是"按 Enter 才执行，执行后由确认页复位为"否"。

uint8_t ClearWarnLogActiv(Display *_display)
{
    if (DISPLAY_ENTER_FLAG == 1) {
        extern uint8_t g_auth_level;
        if (g_auth_level != AUTH_ADMIN) return 0;   // 双保险
        extern LogRecord warnLog;
        warnLog.ClearAll();
        DISPLAY_BUFF(0) = 0;   // 复位"是/否"为"否"
    }
    DISPLAY_ENTER_FLAG = 0;
    return 0;
}

uint8_t ClearRunLogActiv(Display *_display)
{
    if (DISPLAY_ENTER_FLAG == 1) {
        extern uint8_t g_auth_level;
        if (g_auth_level != AUTH_ADMIN) return 0;
        extern LogRecord runLog;
        runLog.ClearAll();
        DISPLAY_BUFF(0) = 0;
    }
    DISPLAY_ENTER_FLAG = 0;
    return 0;
}

uint8_t ClearEventLogActiv(Display *_display)
{
    if (DISPLAY_ENTER_FLAG == 1) {
        extern uint8_t g_auth_level;
        if (g_auth_level != AUTH_ADMIN) return 0;
        extern LogRecord eventLog;
        eventLog.ClearAll();
        DISPLAY_BUFF(0) = 0;
    }
    DISPLAY_ENTER_FLAG = 0;
    return 0;
}

uint8_t ClearParaOpLogActiv(Display *_display)
{
    if (DISPLAY_ENTER_FLAG == 1) {
        extern uint8_t g_auth_level;
        if (g_auth_level != AUTH_ADMIN) return 0;
        extern LogRecord paraOpLog;
        paraOpLog.ClearAll();
        DISPLAY_BUFF(0) = 0;
    }
    DISPLAY_ENTER_FLAG = 0;
    return 0;
}


uint8_t ChangePwdPageEnter(Display *_display)
{
    /* 双保险：修改密码仅管理员可操作（进入已由 KeyEnterGateCb 拦截，
       此处再判一次，与记录清除系列同模式——防绕过入口校验） */
    extern uint8_t g_auth_level;
    if (g_auth_level != AUTH_ADMIN) return 0;

    uint8_t row = _display->m_head + _display->m_coursItem;

    if (DISPLAY_ENTER_FLAG != 1) return 0;
	   DISPLAY_ENTER_FLAG = 0;

    // 把当前行输入的 4 位数字打包存入对应槽位
    uint16_t input = (uint16_t)password[0] * 1000U
                   + (uint16_t)password[1] * 100U
                   + (uint16_t)password[2] * 10U
                   + (uint16_t)password[3];

    if (row == 1)       VALU16(DISPLAY_BUFF(2)) = input;   // 第一次输入存 BUFF(1)
    else if (row == 2)  VALU16(DISPLAY_BUFF(4)) = input;   // 第二次输入存 BUFF(2)

    memset(password, 0, sizeof(password));
   

    // 两行都有值（!=0）时自动比对
    uint16_t p1 = VALU16(DISPLAY_BUFF(2));
    uint16_t p2 = VALU16(DISPLAY_BUFF(4));

    if (p1 != 0 && p2 != 0)
    {
        if (p1 == p2 && p1 >= 1 && p1 <= 9999)
        {
			parafat.setPara(PASS_WORD_FLASH, (uint32_t)p1);
			parafat.commitDirtyParams();  // 密码立即写入Flash，不延时
            DISPLAY_BUFF(0) = 2;   // 修改成功
        }
        else
        {
            DISPLAY_BUFF(0) = 1;   // 不匹配
        }
    }
    else
    {
        DISPLAY_BUFF(0) = 0;       // 待修改
    }

    return 0;
}

uint8_t ** ChangeAlarmNumText(Alarm * pAlarm)
{
	 static uint8_t str[20] = {0};	
   static uint8_t * strLis[] = {str,NULL};
	 
	 switch(pAlarm->mainType){
		 
		 case DEVICE_AC:
			 
						if ( pAlarm->number<NO_NUM){
							
							
							
							 snprintf((char *)str,20,"%c%s",
											 (char )(pAlarm->number%3+0x41),
											 (const char *)branchList[pAlarm->mainType]);
						 }else{
							str[0]=0;
						 }
						break;
		 
		 case DEVICE_DC:
		 case DEVICE_BATTERY:	 
		 case DEVICE_MODULE:	
		 case DEVICE_SWITCH_STATE: 
			 
						if ( pAlarm->number<NO_NUM ){
							 
							 snprintf((char *)str,20,"%s%u",(const char *)branchList[pAlarm->mainType], pAlarm->number+1);
							
						}else{
								str[0]=0;
						}
						break;  
				
			case DEVICE_MONITOR_ITEM:
				 
		       if ( pAlarm->number<NO_NUM ){
							 
						 snprintf((char *)str,20,"%s%u: ",(const char *)branchList[pAlarm->mainType], pAlarm->number+1);
							
						}else{
								str[0]=0;
						}
						break; 
			default :str[0]=0;
						break;
		 
	 }
	    
;	
	 
	 return strLis;
	
}





uint8_t **ShowTimeText(uint32_t date_time)
{
	     static uint8_t str[20] = {0};
			 static uint8_t * strLis[] = {str,NULL};
			 DateTimeStruct dt;
			 
			 SecondsToDateTime_2000(date_time, &dt);
	     // 月/日/时/分/秒必须补零：原来的 %u 会产出 "2023/12/20 3:17:2" 这种残缺时间，
	     // 告警 trap 文本、告警日志、界面显示都会带着它。
	     snprintf((char *)str,20,"%u/%02u/%02u %02u:%02u:%02u",
			 dt.year,dt.month,dt.day,dt.hour,dt.minute,dt.second
				 );
			 
			  return strLis;
}

uint8_t **ShowAlarmStatu(Alarm * pAlarm)
{
	     static uint8_t str[20] = {0};
			 static uint8_t * strLis[] = {str,NULL};
			 
			 //uint8_t alarmStatu = pAlarm->isRecover;
			 if(pAlarm->mainType == DEVICE_MODULE)
			        snprintf((char *)str,20,"%s code:%x", 
							(const char *)alarmStatuList[pAlarm->isRecover],pAlarm->value);
			 else
			         snprintf((char *)str,20,"%s code:%u", 
							(const char *)alarmStatuList[pAlarm->isRecover],pAlarm->value);
			 
			 return strLis;
			 
}


bool GetItemLine(Display *_display,uint8_t *pLineIndex)
{
	    if(((DISPLAY_ITEM_LINE_LINK==pLineIndex)||
				 (DISPLAY_ITEM_LINE_LIST==pLineIndex ))
				   &&(DISPLAY_ENTER_FLAG == 1)){						 
						 return true;
			}				 
	          return false;
}

bool GetItemLineNoEnter(Display *_display,uint8_t *pLineIndex)
{
	
	    if(((DISPLAY_ITEM_LINE_LINK==pLineIndex)||
				 (DISPLAY_ITEM_LINE_LIST==pLineIndex ))
				){				 
						 return true;
			}					 
	          return false;
}

static inline bool isEditStatus(Display *_display) {
    return (_display->m_EnterStatus == 3);
}

uint8_t dcdcActiv(Display *_display)
{
	// 首页第一行：交流停电优先显示"停电"(workModList[6])；否则显示电池工作模式
    if (gmoduleAC != NULL && gmoduleAC->isAcStop == AC_STOP) {
        DISPLAY_BUFF(0) = 6;   // 停电
    } else {
        uint8_t mode = GetDisplayBattStatus();   // 错峰放电时自动映射 TestStatus→DisChargeStatus
        DISPLAY_BUFF(0) = mode > 0 ? mode - 1 : 0;
    }
	
	// 错峰时段子状态 → 首页第二 %l (DISPLAY_BUFF(1) = pdisDisPlayData[1])
    if (gPeakShaving.IsEnabled()) {
        DISPLAY_BUFF(1) = (uint8_t)(gPeakShaving.GetCurrentSlotState() + 1); // 1=低谷 2=平段 3=高峰 4=尖峰
    } else {
        DISPLAY_BUFF(1) = 0; // 未开启，空白
    }
	
	// 第3个%l：错峰时显示充放电状态，非错峰保持削峰原逻辑
	if (gPeakShaving.IsEnabled()) {
	    DISPLAY_BUFF(2) = (uint8_t)(gPeakShaving.GetCurrentAction() + 2); // 2=待机 3=充电 4=放电
	} else {
	    DISPLAY_BUFF(2) = shave; // 削峰
	}
	
	DISPLAY_BUFF(3) = glimit;
		DISPLAY_BUFF(4) = sleepFlag; // 休眠
	VALU16(DISPLAY_BUFF(5)) = gRecMange->totalModuleCurr+gPvMange->totalModuleCurr;
	VALU16(DISPLAY_BUFF(7)) = gBatteryManager.GetBatSoc(0);
	VALU16(DISPLAY_BUFF(9)) = gBatteryManager.GetBatSoc(1);
	VALU16(DISPLAY_BUFF(11)) = gBatteryManager.GetBatSoh(0);
	VALU16(DISPLAY_BUFF(13)) = gBatteryManager.GetBatSoh(1);
}



uint8_t moduleActiv(Display *_display)
{
		// 将第 N 个连续模块号(DISPLAY_BUFF(0)=1,2..)翻译为 gRecData 实际数组下标
		// gRecData 按物理地址索引(下标=物理地址-1)，稀疏排列，不能用 DISPLAY_BUFF(0)-1 直接映射
		// moduleCommStatus bit i=1 表示物理地址 i+1 的模块在线
		uint8_t u8Ch = MODULE_NUM;
		uint8_t cnt  = 0;
		if(DISPLAY_BUFF(0) > 0)
		{
			for (uint8_t i = 0; i < MODULE_NUM; i++)
			{
				if (((gRecMange->moduleCommStatus) >> i) & 1)
				{
					cnt++;
					if (cnt == DISPLAY_BUFF(0))
					{
						u8Ch = i;
						break;
					}
				}
			}
		}

		 DISPLAY_BUFF(1) = gRecMange->moduleCount;//获取模块数量;

		if(!isEditStatus(_display))//非编辑状态时刷新数据
	{
		if(u8Ch < MODULE_NUM && DISPLAY_BUFF(0) > 0)
		{
			DISPLAY_BUFF(14) = 1 - gRecData[u8Ch]._onoff;
		}
	}

			  if(DISPLAY_BUFF(0) != DISPLAY_BUFF(19)){//页面不一样时刷新一次
				  if (DISPLAY_BUFF(19) != 0) {
						 SendCmdData cmdData;

						 cmdData.addr = DISPLAY_BUFF(19);//上一个模块的地址
						 cmdData.modueType = ACDC;
						 cmdData.cmdType = SET_LED_FLASH;
						 cmdData.data = 0;//常亮
            xQueueSend(xCanCmdQueue, &cmdData, 0);
        }

				 if (DISPLAY_BUFF(0) != 0) {
						 SendCmdData cmdData;

						 cmdData.addr = (u8Ch < MODULE_NUM) ? (u8Ch + 1) : 0;//当前模块物理地址
						 cmdData.modueType = ACDC;
						 cmdData.cmdType = SET_LED_FLASH;
						 cmdData.data = 2;//1Hz 闪烁
            xQueueSend(xCanCmdQueue, &cmdData, 0);
        }
			 DISPLAY_BUFF(19) = DISPLAY_BUFF(0);
		}

	if((DISPLAY_BUFF(0)<=DISPLAY_BUFF(1)) && DISPLAY_BUFF(0)>0 && u8Ch < MODULE_NUM)
	{
		VALU16( DISPLAY_BUFF(4))  = gRecData[u8Ch]._Vo;
		VALU16( DISPLAY_BUFF(6))  = gRecData[u8Ch]._Io;
		VALU16( DISPLAY_BUFF(8))  = gRecData[u8Ch]._Va;
		VALU16( DISPLAY_BUFF(10)) = gRecData[u8Ch]._Ii;
		VALU16( DISPLAY_BUFF(12)) = gRecData[u8Ch]._Temp;

		DISPLAY_BUFF(16) = gRecData[u8Ch]._phyaddr;  // 相位 0=无,1=A,2=B,3=C

		VALU16( DISPLAY_BUFF(20)) = gRecData[u8Ch]._getV;
		VALU16( DISPLAY_BUFF(22)) = gRecData[u8Ch]._getlimitI;

		uint32_t warn_status = gRecData[u8Ch]._warnstatus;

		if( (warn_status & MODULE_FAULT) != 0 )
		{
				DISPLAY_BUFF(2) = 2;//故障
		}
		else if( (warn_status & LIMIT_I_MODE) != 0)
		{
				DISPLAY_BUFF(2) = 0;//限流
		}else{
				DISPLAY_BUFF(2) = 1;//正常
		}

		DISPLAY_BUFF(3) = gRecData[u8Ch]._onoff;
	}

	if(GetItemLine( _display, ADDR8( DISPLAY_BUFF(0) ) ) )
	{
		DISPLAY_ENTER_FLAG=0;
	}
	else if(GetItemLine( _display, ADDR8( DISPLAY_BUFF(14) ) ) )
	{
		if(u8Ch < MODULE_NUM)
		{
			gRecData[u8Ch]._setonff = DISPLAY_BUFF(14);
			gRecMange->onoffSrcBitmap &= ~(1u << u8Ch);  // 用户主动 → bit 清零
			DISPLAY_ENTER_FLAG=0;
		}
	}


	return 0;
}



uint8_t modulePVActiv(Display *_display)
{
		// 将第 N 个连续模块号(DISPLAY_BUFF(0)=1,2..)翻译为 gPvData 实际数组下标
		// gPvData 按物理地址索引(下标=物理地址-1)，稀疏排列，不能用 DISPLAY_BUFF(0)-1 直接映射
		// moduleCommStatus bit i=1 表示物理地址 i+1 的模块在线
		uint8_t u8Ch = MODULE_NUM;
		uint8_t cnt  = 0;
		if(DISPLAY_BUFF(0) > 0)
		{
			for (uint8_t i = 0; i < MODULE_NUM; i++)
			{
				if (((gPvMange->moduleCommStatus) >> i) & 1)
				{
					cnt++;
					if (cnt == DISPLAY_BUFF(0))
					{
						u8Ch = i;
						break;
					}
				}
			}
		}

		DISPLAY_BUFF(1) = gPvMange->moduleCount; // 获取模块数量

		if(!isEditStatus(_display)) // 非编辑状态时刷新数据
	{
		if(u8Ch < MODULE_NUM && DISPLAY_BUFF(0) > 0)
		{
			DISPLAY_BUFF(14) = 1 - gPvData[u8Ch]._onoff;
		}
	}

		// 页面不一样时刷新一次 LED 闪烁
	if(DISPLAY_BUFF(0) != DISPLAY_BUFF(19))
	{
		if (DISPLAY_BUFF(19) != 0) {
			SendCmdData cmdData;

				cmdData.addr = DISPLAY_BUFF(19); // 上一个模块的地址
			cmdData.modueType = PVDC;
			cmdData.cmdType = SET_LED_FLASH;
				cmdData.data = 0; // 常亮
			xQueueSend(xCanCmdQueue, &cmdData, 0);
		}

		if (DISPLAY_BUFF(0) != 0) {
			SendCmdData cmdData;

				cmdData.addr = (u8Ch < MODULE_NUM) ? (u8Ch + 1) : 0; // 当前模块物理地址
			cmdData.modueType = PVDC;
			cmdData.cmdType = SET_LED_FLASH;
				cmdData.data = 2; // 1Hz 闪烁
			xQueueSend(xCanCmdQueue, &cmdData, 0);
		}

		DISPLAY_BUFF(19) = DISPLAY_BUFF(0);
	}

	if((DISPLAY_BUFF(0)<=DISPLAY_BUFF(1)) && DISPLAY_BUFF(0)>0 && u8Ch < MODULE_NUM)
	{
		VALU16( DISPLAY_BUFF(4))  = gPvData[u8Ch]._Vo;
		VALU16( DISPLAY_BUFF(6))  = gPvData[u8Ch]._Io;
		VALU16( DISPLAY_BUFF(8))  = gPvData[u8Ch]._Va;
		VALU16( DISPLAY_BUFF(10)) = gPvData[u8Ch]._Ii;
		VALU16( DISPLAY_BUFF(12)) = gPvData[u8Ch]._Temp;

		VALU16( DISPLAY_BUFF(20)) = gPvData[u8Ch]._getV;
		VALU16( DISPLAY_BUFF(22)) = gPvData[u8Ch]._getlimitI;

		uint32_t warn_status = gPvData[u8Ch]._warnstatus;

		if( (warn_status & MODULE_FAULT) != 0 )
		{
				DISPLAY_BUFF(2) = 2; // 故障
		}
		else if( (warn_status & LIMIT_I_MODE) != 0)
		{
				DISPLAY_BUFF(2) = 0; // 限流
		}else{
				DISPLAY_BUFF(2) = 1; // 正常
		}

		DISPLAY_BUFF(3) = gPvData[u8Ch]._onoff;
	}

	if(GetItemLine( _display, ADDR8( DISPLAY_BUFF(0) ) ) )
	{
		DISPLAY_ENTER_FLAG=0;
	}
	else if(GetItemLine( _display, ADDR8( DISPLAY_BUFF(14) ) ) )
	{
		if(u8Ch < MODULE_NUM)
		{
			gPvData[u8Ch]._setonff = DISPLAY_BUFF(14);
			gPvMange->onoffSrcBitmap &= ~(1u << u8Ch);   // 用户主动 → bit 清零
			DISPLAY_ENTER_FLAG=0;
		}
	}


	return 0;
}


uint8_t calibrationFunc(Display *_display)      //校准
{
	  Rn8209d *prn8209d;
	  uint8_t event;
	
													switch ( DISPLAY_BUFF(0) ){
														case 0: VALU16( DISPLAY_BUFF(6) ) = battI1;
																		prn8209d = &grn8209d_1;
																		event = UART_EVENT_BIT_1;
																		break;
														case 1: VALU16( DISPLAY_BUFF(6) ) = battI2; 
																		prn8209d = &grn8209d_2;
																		event = UART_EVENT_BIT_2;
																		break;
														case 2: VALU16( DISPLAY_BUFF(6) ) = BattVolt ; 
																		prn8209d = &grn8209d_1;
																		event = UART_EVENT_BIT_3;
																		break;
														default:VALU16( DISPLAY_BUFF(6) ) = 0;
																		prn8209d = NULL;
																		event = 0;
																		break;
														
													}
	

			     if(GetItemLine( _display,ADDR8( DISPLAY_BUFF(2) ) ) ){
			                    

			                       if( prn8209d != NULL ){
																	  prn8209d->m_lp = (float)VALU16( DISPLAY_BUFF(2) )/100;//设置校准低点
														 }
			 
			                        DISPLAY_ENTER_FLAG=0;
		 }
			else if(GetItemLine( _display,ADDR8( DISPLAY_BUFF(4) ) ) ){
			                        
			                       if( prn8209d != NULL ){
																	  prn8209d->m_hp = (float)VALU16( DISPLAY_BUFF(4) )/100;//设置校准高点
														 }
														 
			                         DISPLAY_ENTER_FLAG=0;
		 }
		  else if(GetItemLine( _display,ADDR8( DISPLAY_BUFF(1) ) ) ){
		
			                          if( prn8209d != NULL ){
																	
																	switch ( DISPLAY_BUFF(1) ){
																		
																			case 0:  xEventGroupSetBits(xUartEventGroup, event); //事件触发
																		         DISPLAY_BUFF(1) += 1;
																		         break;
																		case 1:  prn8209d->key_set_OK = 1;
																			         DISPLAY_BUFF(1) += 1;//电流通道确认电流方向
																		         break;
																		case 2:  prn8209d->key_set_OK = 1;
																			         DISPLAY_BUFF(1) += 1;//确认低点
																		         break;
																		case 3:  prn8209d->key_set_OK = 1;
																			         DISPLAY_BUFF(1) += 1;//确认高点
																		         break;
																		default: DISPLAY_BUFF(1) = 0;
																		         break;
																	}
																	
																	if( DISPLAY_BUFF(1) >=4 )  DISPLAY_BUFF(1) = 0;
			
																}	 			 
			                         DISPLAY_ENTER_FLAG=0;
		 }
			
}

// ==================== 新校准菜单处理（硬件置零 + 单点增益） ====================
// 6项映射：0=1-A电流 1=1-B电流 2=1-电压 3=2-A电流 4=2-B电流 5=2-电压

static void getNewCalibTarget(uint8_t idx, Rn8209d **prn, uint8_t *ch)
{
    if (idx < 3) { *prn = &grn8209d_1; } else { *prn = &grn8209d_2; }
    switch (idx % 3) {
        case 0: *ch = RN8209_CH_A; break;
        case 1: *ch = RN8209_CH_B; break;
        default:*ch = RN8209_CH_U; break;
    }
}

uint8_t newCalibActive(Display *_display)
{
    if (_display == NULL) return 0;

    // 置零校准异步状态机：0=空闲  1=校准中（屏幕显示"校准中"）  触发后本帧先显示再下帧执行
    static uint8_t  g_calibZeroBusy = 0;
    static uint8_t  g_calibZeroCh   = 0;
    static Rn8209d *g_calibZeroPrn  = NULL;

    uint8_t idx = DISPLAY_BUFF(0);
    if (idx > 5) idx = 5;

    Rn8209d *prn = NULL;
    uint8_t  ch  = RN8209_CH_A;
    getNewCalibTarget(idx, &prn, &ch);

    // 第2行（当前值）：实时显示置零及校准后的最终结果（×100，2位小数）
    if (prn != NULL) {
        float val = 0.0f;
        if (ch == RN8209_CH_A)      val = prn->readDcCurrent_a();
        else if (ch == RN8209_CH_B) val = prn->readDcCurrent_b();
        else if (ch == RN8209_CH_U) val = prn->readDcVoltage();
        VALU16(DISPLAY_BUFF(2)) = (uint16_t)(int16_t)(val * 100.0f);
    } else {
        VALU16(DISPLAY_BUFF(2)) = 0;
    }

    // 校准进行中：执行阻塞式 calibZero（约数秒，期间屏幕停在"校准中"），完成后恢复"关闭"
    if (g_calibZeroBusy) {
        if (g_calibZeroPrn != NULL) {
            g_calibZeroPrn->calibZero(g_calibZeroCh);
        }
        g_calibZeroBusy = 0;
        DISPLAY_BUFF(4) = 2;   // 恢复"关闭"
        DISPLAY_ENTER_FLAG = 0;
        return 0;
    }

    // 第3行（置零）：列表 {开启=0, 校准中=1, 关闭=2}
    // 选"开启"(DISPLAY_BUFF(4)==0)并 Enter → 进入校准中状态，本帧先显示"校准中"再返回，下帧执行校准
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(4)))) {
        if (DISPLAY_BUFF(4) == 0 && prn != NULL) {
            g_calibZeroBusy = 1;
            g_calibZeroCh   = ch;
            g_calibZeroPrn  = prn;
            DISPLAY_BUFF(4) = 1;   // 校准中
            DISPLAY_ENTER_FLAG = 0;
            return 0;              // 本帧渲染"校准中"，下帧执行 calibZero
        }
        DISPLAY_BUFF(4) = 2;   // 恢复默认"关闭"
        DISPLAY_ENTER_FLAG = 0;
    }

    // 第4行（校准值）：输入标准源值 Enter → 单点增益校准
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(6)))) {
        if (prn != NULL) {
            float std_val = (float)(int16_t)VALU16(DISPLAY_BUFF(6)) / 100.0f;
            prn->calibGain(std_val, ch);
        }
        DISPLAY_ENTER_FLAG = 0;
    }

    // 第5行（零点偏差）：按当前电流方向显示 ia_zero/ina_zero 或 ib_zero/inb_zero；电压显示 u_zero
    // 选中该行（含编辑态）时把屏幕编辑值实时写回 calib_param，使实时电流值（第2行）随零点偏差即时变化；
    // 按 Enter 才持久化到 Flash；若进入编辑后未按 Enter 即退出，则恢复进入编辑前的初始值。
		uint8_t selLine8 = (prn != NULL && GetItemLineNoEnter(_display, ADDR8(DISPLAY_BUFF(8)))) ? 1 : 0;
		
		if(selLine8)
    {
        static int32_t g_zeroBak = 0;      // 进入编辑前的零点快照
        static int8_t  g_zeroSign = 0;     // 进入编辑时锁定的方向（避免编辑期间方向翻转写错字段）
        static uint8_t g_zeroEditing = 0;  // 1=已进入编辑且尚未保存
       

        if (prn != NULL && IS_EDIT_STATUS ) {
            // 编辑态：进入瞬间锁定方向、保存初始值快照，之后全程用锁定方向写回，避免翻转错位
            if (!g_zeroEditing) {
                g_zeroSign = (ch == RN8209_CH_U) ? 0 : prn->getCurrentSigned(ch);
                g_zeroBak = prn->getZero(ch, g_zeroSign);
                g_zeroEditing = 1;
            }
            int32_t newZero = (int32_t)VALU32(DISPLAY_BUFF(8));
            if (ch == RN8209_CH_A)      prn->applyZero(RN8209_CH_A, g_zeroSign, newZero);
            else if (ch == RN8209_CH_B) prn->applyZero(RN8209_CH_B, g_zeroSign, newZero);
            else if (ch == RN8209_CH_U) prn->applyZero(RN8209_CH_U, 0, newZero);
        } else {
            // 退出编辑态的本帧：按 Enter 确认(genterflag=1) → 持久化；否则(如 Esc) → 恢复进入编辑前的初始值
            if (prn != NULL && g_zeroEditing) {
                if (DISPLAY_ENTER_FLAG == 1) {
                    prn->saveCalibParam();   // calib_param 已是编辑期间最后一帧实时预览写入的值
                } else {
                    if (ch == RN8209_CH_A)      prn->applyZero(RN8209_CH_A, g_zeroSign, g_zeroBak);
                    else if (ch == RN8209_CH_B) prn->applyZero(RN8209_CH_B, g_zeroSign, g_zeroBak);
                    else if (ch == RN8209_CH_U) prn->applyZero(RN8209_CH_U, 0, g_zeroBak);
                }
                g_zeroEditing = 0;
                DISPLAY_ENTER_FLAG = 0;
            }
          
        }
				
    }
		
		   // 非编辑态刷新显示当前零点值（显示用实时方向，正常刷新）
            if (prn != NULL && !IS_EDIT_STATUS) {
                int32_t zero = 0;
                if (ch == RN8209_CH_A)      zero = prn->getZero(RN8209_CH_A, prn->getCurrentSigned(RN8209_CH_A));
                else if (ch == RN8209_CH_B) zero = prn->getZero(RN8209_CH_B, prn->getCurrentSigned(RN8209_CH_B));
                else if (ch == RN8209_CH_U) zero = prn->getZero(RN8209_CH_U, 0);
                VALU32(DISPLAY_BUFF(8)) = (uint32_t)zero;
            }

    return 0;
}

uint8_t testActiv(Display *_display) 
{
/*	
//		 if(GetItemLine( _display,ADDR8( DISPLAY_BUFF(0) ) ) ){
//			      DISPLAY_ENTER_FLAG=0;
//		
//	
//								 if(DISPLAY_BUFF(0) == 0){
//										 
//											io_port.set_output(16);
//								 } if(DISPLAY_BUFF(0) == 1){
//									 
//											 io_port.clr_output(16);
//								 }
//		 }else if(GetItemLine( _display,ADDR8( DISPLAY_BUFF(1) ) ) ){
//	            DISPLAY_ENTER_FLAG=0; 
//							
//			       if(DISPLAY_BUFF(1) == 1){
//        			 for(uint8_t i = 0;i<16;i++)
//							 { 
//								 io_port.set_output(i);
//							 }
//						 }
//						 else if(DISPLAY_BUFF(1) == 0){
//							 for(uint8_t i = 0;i<16;i++)
//							 { 
//								 io_port.clr_output(i);
//							 }

//						 }
//		 }else if(GetItemLineNoEnter( _display,ADDR8( DISPLAY_BUFF(2) ) ) ){
//			       DISPLAY_ENTER_FLAG=0; 
//			      
//			       for(uint8_t i = 0;i<10;i++){
//         			 if(io_port.get_input(i) == false)
//							 {
//								   DISPLAY_BUFF(2) = i+1;
//							 }
//						 }
			 
//		 }
//	else if(GetItemLineNoEnter( _display,ADDR8( DISPLAY_BUFF(3) ) ) ){
//					       DISPLAY_ENTER_FLAG=0; 
//		             CurrentLanguage=DISPLAY_BUFF(3);
		
//	}

*/


}



uint8_t SetAlarmPrioActiv(Display * _display, Item** targetItem)
{
	
	 // ========== 1. 入参核心校验（避免空指针崩溃） ==========
    if (_display == NULL) {
	        return 0; // 返回0表示执行失败
    }
		
		
		if(DISPLAY_BUFF(0) == 0){
			 DISPLAY_BUFF(0) = 1;
		}
			

	    const uint8_t currLay = _display->m_LayerCount; // 取得当前层

	    // ========== 2. 定义设备配置映射表（整合所有配置，避免错位） ==========
    typedef struct {
	        Item**      pItem;      // 菜单item指针
	        DeviceType  devType;    // 设备类型
	        void*       devList;    // 设备列表指针
    } AlarmPrioMapItem;

    const AlarmPrioMapItem prioMap[] = {
        {&pSetPrioACAlarmMenu,        DEVICE_AC,           acAlarmList},
        {&pSetPrioDCAlarmMenu,        DEVICE_DC,           dcAlarmList},
        {&pSetPrioBatAlarmMenu,       DEVICE_BATTERY,      batAlarmList},
        {&pSetPrioModuleAlarmMenu,    DEVICE_MODULE,       moduleAlarmList},
        {&pSetPrioMonitorAlarmMenu,   DEVICE_MONITOR_ITEM, monitorAlarmList},
        {&pSetPrioSwitchAlarmMenu,    DEVICE_SWITCH_STATE, switchAlarmList}
    };
	    const uint8_t prioMapSize = sizeof(prioMap) / sizeof(prioMap[0]); // 自动计算数组长度

	    // ========== 3. 多层指针非空校验（核心健壮性保障） ==========
    if (_display->m_layer == NULL || 
        _display->m_layer[currLay].curScreen == NULL )
		{
        return 0;
    }

	    // 提取目标指针并强转为Item**，保证类型匹配
  //  Item** targetItem = (Item**)(*_display->m_layer[currLay].curScreen)->st_pParaLimitFun;

	    // ========== 4. 查找匹配的设备类型（修复无符号类型+遍历效率问题） ==========
	    int8_t currDevIdx = -1; // 用int存储索引，避免无符号类型赋值-1异常
    for (uint8_t i = 0; i < prioMapSize; i++) {
        if (targetItem == prioMap[i].pItem) {
	            currDevIdx = i; // 记录匹配到的数组索引（而非devType-1），更安全
	            break; // 匹配到后立即退出循环，提升效率
        }
    }

	    // 未匹配到目标：直接返回失败
    if (currDevIdx < 0 || currDevIdx >= (int8_t)prioMapSize) {
        return 0;
    }

	    // ========== 5. 处理优先级配置逻辑（仅匹配成功后执行） ==========
	    // 4.1 设置设备列表到显示缓冲区（适配VOID_VALU的void**类型）
    VOID_VALU(DISPLAY_BUFF(10)) = (void*)prioMap[currDevIdx].devList;

	    // 4.2 处理第一行数据（DISPLAY_BUFF(0)）
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(0)))) {
        DISPLAY_ENTER_FLAG = 0;
    }

	    // 4.3 处理第二行数据（DISPLAY_BUFF(1)）：设置优先级表
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(1)))) {
	        // 严格校验参数合法性，防止非法值传入
        if (DISPLAY_BUFF(0) > 0 && 
            DISPLAY_BUFF(1) >= PRIORITY_DISABLED && 
            DISPLAY_BUFF(1) < PRIORITY_MAX) {
            gAlarmManager.SetPriorityTabe(
                prioMap[currDevIdx].devType,
                DISPLAY_BUFF(0),
                (PriorityLevel)DISPLAY_BUFF(1)
            );
        }
        DISPLAY_ENTER_FLAG = 0;
    }

	    // 4.4 非编辑状态：刷新优先级数据
    if (!isEditStatus(_display)) {
	        PriorityLevel level = PRIORITY_DISABLED; // 初始化默认值，避免脏数据
	        // 获取当前优先级并更新显示缓冲区		
        if (gAlarmManager.GetPriorityTable(prioMap[currDevIdx].devType, DISPLAY_BUFF(0), &level)) {
            DISPLAY_BUFF(1) = level;
        }
    }

	    // ========== 6. 返回执行结果 ==========
	    return 1; // 1=执行成功，0=失败/未匹配
}



											



uint8_t wrapper_SetPrioACAlarm(Display * _display)
{
	  SetAlarmPrioActiv(_display, &pSetPrioACAlarmMenu);
	
	  return 1;
}

uint8_t wrapper_SetPrioDCAlarm(Display * _display)
{
	  SetAlarmPrioActiv(_display, &pSetPrioDCAlarmMenu);
	
	 return 1;
}

uint8_t wrapper_SetPrioBatAlarm(Display * _display)
{
	  SetAlarmPrioActiv(_display, &pSetPrioBatAlarmMenu);
	
	 return 1;
}

uint8_t wrapper_SetPrioModuleAlarm(Display * _display)
{
	  SetAlarmPrioActiv(_display, &pSetPrioModuleAlarmMenu);
	
	 return 1;
}

uint8_t wrapper_SetPrioMonitorAlarm(Display * _display)
{
	  SetAlarmPrioActiv(_display, &pSetPrioMonitorAlarmMenu);
	
	 return 1;
}

uint8_t wrapper_SetPrioSwitchAlarm(Display * _display)
{
	  SetAlarmPrioActiv(_display, &pSetPrioSwitchAlarmMenu);
	
	 return 1;
}



	uint8_t ShowRealTimeAlarm(Display * _display,Item** targetItem)//实时告警展示
{
	 
	 // 1. 入参校验：核心指针非空判断
    if (_display == NULL) {
        return 0;
    }

	    const uint8_t currLay = _display->m_LayerCount; // 取得当前层

	    // 2. 定义告警设备列表（补充const，避免意外修改）
    void* DeviceList[] = {
        acAlarmList, dcAlarmList, batAlarmList,
        moduleAlarmList, monitorAlarmList, switchAlarmList
    };

		 // 定义映射表：函数指针 → 枚举标识
		typedef struct {
				Item  ** pItem;
				PriorityLevel  level;
		} MapItem;
				
		
	    // 3. 优先级映射表（修正字段名，统一用id）
    const MapItem itemMap[] = {
        {&pPrio1AlarmMenu, PRIORITY_NORMAL},
        {&pPrio2AlarmMenu, PRIORITY_SECONDARY},
        {&pPrio3AlarmMenu, PRIORITY_IMPORTANT},
	        {NULL, PRIORITY_MAX} // 结束标记
    };

	    // 4. 变量初始化（修复无符号类型赋值-1的问题）
    PriorityLevel currItemLevel =PRIORITY_DISABLED; // 
	    static PriorityLevel lastItemLevel = PRIORITY_DISABLED; // 静态变量初始化为0（优先级从1开始）
	    static Alarm* Alarmbuff = NULL;   // 静态指针初始化为NULL
    static uint8_t alarmCount = 0;
    Alarm tmpAlarm ; 
	    memset(&tmpAlarm, 0, sizeof(tmpAlarm));// 初始化告警结构体，避免脏数据
	    // 5. 非空校验：防止访问空指针
    if (_display->m_layer == NULL || 
        _display->m_layer[currLay].curScreen == NULL)
		{
        return 0;
    }

	    // 6. 查找当前界面所属的告警优先级
    // Item** targetItem = (Item**)(*_display->m_layer[currLay].curScreen)->st_pParaLimitFun;
    for (int i = 0; itemMap[i].pItem != NULL; i++) {
        if (itemMap[i].pItem == targetItem) {
            currItemLevel = itemMap[i].level; // 
            break;
        }
    }

	    // 7. 优先级合法性校验
	    if (currItemLevel == PRIORITY_DISABLED  || currItemLevel >= PRIORITY_MAX) { // PRIORITY_MAX需定义
        return 0;
    }

	    // 8. 优先级变化或告警发生变化时，重新获取告警数据
    if ((lastItemLevel != (uint8_t)currItemLevel)||(gAlarmManager.alarmShowFresh == 1)) {
	        // 调用ExtractAlarmByPriority,取出对应优先级告警存到显示buff中。
        Alarmbuff = gAlarmManager.ExtractAlarmByPriority(
            currItemLevel, 
	            &alarmCount // DISPLAY_BUFF(1)存储告警总数
        );
	        lastItemLevel = currItemLevel; // 更新上次优先级
			  gAlarmManager.alarmShowFresh = 0;
    }

		
	    // 9. 告警数量校验
    if (alarmCount == 0 || Alarmbuff == NULL) {
	       // return 0; // 无告警或数据为空，直接返回
				DISPLAY_BUFF(0) =1;
				DISPLAY_BUFF(1) =0;
				VOID_VALU(DISPLAY_BUFF(10)) = NULL;
				VOID_VALU(DISPLAY_BUFF(14)) = NULL;
				VOID_VALU(DISPLAY_BUFF(18)) = NULL;
			
				 DISPLAY_BUFF(2) = 0;                    // 告警号（重置）
	       DISPLAY_BUFF(3) = 0;  // 告警子类型
	       DISPLAY_BUFF(4) = 0;    // 告警行为
			
			
    }
		else{
        DISPLAY_BUFF(1)=alarmCount;
		   
	    // 10. 告警索引边界修正（DISPLAY_BUFF(0)是当前显示的告警索引）
	    if (DISPLAY_BUFF(0) < 1) {            // 小于最小边界（1），转到最大边界
        DISPLAY_BUFF(0) = DISPLAY_BUFF(1);
    }
	    if (DISPLAY_BUFF(0) > DISPLAY_BUFF(1)) { // 超过最大边界，转到最小边界
        DISPLAY_BUFF(0) = 1;
    }

	    // 11. 读取单条告警数据
    if (gAlarmManager.ReadRealTimeAlarm(DISPLAY_BUFF(0), Alarmbuff, &tmpAlarm) == false) {
        return 0;
    }

	    // 12. 校验告警主类型，防止DeviceList数组越界
    if (tmpAlarm.mainType < 1 || tmpAlarm.mainType > sizeof(DeviceList)/sizeof(DeviceList[0])) {
        return 0;
    }

	    // 13. 填充告警显示数据
	    VOID_VALU(DISPLAY_BUFF(10)) = ChangeAlarmNumText(&tmpAlarm); // 告警编号
	    VOID_VALU(DISPLAY_BUFF(14)) = DeviceList[tmpAlarm.mainType - 1]; // 告警设备
	    VOID_VALU(DISPLAY_BUFF(18)) = alarmBehaviorList; // 告警行为列表

	    DISPLAY_BUFF(2) = 0;                    // 告警号（重置）
	    DISPLAY_BUFF(3) = tmpAlarm.secondType;  // 告警子类型
	    DISPLAY_BUFF(4) = tmpAlarm.behavior;    // 告警行为
	}

	    // 14. 函数返回值（补充缺失的return）
	    return 1; // 返回1表示执行成功，0表示无数据/失败
	
}

	



uint8_t wrapper_Prio1ShowRealTimeAlarm(Display * _display)
{
	 ShowRealTimeAlarm( _display,&pPrio1AlarmMenu);
	 return 1;
}

uint8_t wrapper_Prio2ShowRealTimeAlarm(Display * _display)
{
	 ShowRealTimeAlarm( _display,&pPrio2AlarmMenu);
	 return 1;
}

uint8_t wrapper_Prio3ShowRealTimeAlarm(Display * _display)
{
	 ShowRealTimeAlarm( _display,&pPrio3AlarmMenu);
	 return 1;
}



	uint8_t  ShowHistoryAlarm(Display * _display)//历史告警展示
{
		 // 1. 入参校验：核心指针非空判断
    if (_display == NULL) {
        return 0;
    }

	    const uint8_t currLay = _display->m_LayerCount; // 取得当前层

	    // 2. 定义告警设备列表（补充const，避免意外修改）
    void* DeviceList[] = {
        acAlarmList, dcAlarmList, batAlarmList,
        moduleAlarmList, monitorAlarmList, switchAlarmList
    };

		 // 定义映射表：函数指针 → 枚举标识
		typedef struct {
				Item  ** pItem;
				PriorityLevel  level;
		} MapItem;
				
		
	    // 3. 优先级映射表（修正字段名，统一用id）
    const MapItem itemMap[] = {
        {&pPrio1AlarmMenu, PRIORITY_NORMAL},
        {&pPrio2AlarmMenu, PRIORITY_SECONDARY},
        {&pPrio3AlarmMenu, PRIORITY_IMPORTANT},
	        {NULL, PRIORITY_MAX} // 结束标记
    };

	    // 4. 变量初始化（修复无符号类型赋值-1的问题）
//    PriorityLevel currItemLevel =PRIORITY_DISABLED; // 
	//    static PriorityLevel lastItemLevel = PRIORITY_DISABLED; // 静态变量初始化为0（优先级从1开始）
	    static Alarm* Alarmbuff = NULL;   // 静态指针初始化为NULL
    static uint8_t alarmCount = 0;
    Alarm tmpAlarm ; 
	    memset(&tmpAlarm, 0, sizeof(tmpAlarm));// 初始化告警结构体，避免脏数据
		
			VALU16( DISPLAY_BUFF(2))=warnLog.GetLogNum();//获取告警数
		
		if(VALU16( DISPLAY_BUFF(0)) > VALU16( DISPLAY_BUFF(2) )) {
			 VALU16( DISPLAY_BUFF(0)) = 1;
		}
		
			if(VALU16( DISPLAY_BUFF(0)) == VALU16( DISPLAY_BUFF(4) )&&(gAlarmManager.alarmShowFresh == 0)){//访问记录无变化且告警没有刷新，直接退出
			return 0;
		}
			gAlarmManager.alarmShowFresh = 0;//清除刷新标志
		
			VALU16( DISPLAY_BUFF(4)) = VALU16( DISPLAY_BUFF(0)); //更新记录访问位置,以便下次比较
		
		  void * NoRecord[]={ recordUnvail1,recordUnvail2 };//显示数据无效
		
		if(gAlarmManager.readAlarmLog(VALU16( DISPLAY_BUFF(0))-1, &tmpAlarm)==false){
			
			
			
			   VOID_VALU(DISPLAY_BUFF(22)) = NoRecord[0];
			   VOID_VALU(DISPLAY_BUFF(10)) = NoRecord[1];
         VOID_VALU(DISPLAY_BUFF(14)) = NoRecord[1];
         VOID_VALU(DISPLAY_BUFF(18)) = NoRecord[1];
			   VOID_VALU(DISPLAY_BUFF(26)) = NoRecord[1];
			 
			
			    DISPLAY_BUFF(6) = 0;                   
          DISPLAY_BUFF(7) = 0;  
          DISPLAY_BUFF(8) = 0;   
			    DISPLAY_BUFF(30) = 0;  
			
			  return 0;
		}
		
		
	    // 12. 校验告警主类型，防止DeviceList数组越界
    if (tmpAlarm.mainType < 1 || tmpAlarm.mainType > sizeof(DeviceList)/sizeof(DeviceList[0])) {
        return 0;
    }

	    // 13. 填充告警显示数据
	    VOID_VALU(DISPLAY_BUFF(10)) = ChangeAlarmNumText(&tmpAlarm); // 告警编号
	    VOID_VALU(DISPLAY_BUFF(14)) = DeviceList[tmpAlarm.mainType - 1]; // 告警设备
	    VOID_VALU(DISPLAY_BUFF(18)) = alarmBehaviorList; // 告警行为列表
		VOID_VALU(DISPLAY_BUFF(22)) = ShowTimeText(tmpAlarm.timestamp);
		VOID_VALU(DISPLAY_BUFF(26)) = ShowAlarmStatu(&tmpAlarm);

	    DISPLAY_BUFF(6) = 0;                    // 告警号（重置）
	    DISPLAY_BUFF(7) = tmpAlarm.secondType;  // 告警子类型
	    DISPLAY_BUFF(8) = tmpAlarm.behavior;    // 告警行为
		DISPLAY_BUFF(9) = 0; 
		DISPLAY_BUFF(30) = 0;
	//}

	    // 14. 函数返回值（补充缺失的return）
	    return 1; // 返回1表示执行成功，0表示无数据/失败
}

// ========== 参数操作日志 ==========

// 格式化 uint32_t 为字符串列表（供 %l 显示）
static uint8_t **paraOpLogValText(uint32_t val, uint8_t val_type, uint8_t position, uint8_t id, const char *prefix)
{
   static uint8_t bufA[24], bufB[24];
    static uint8_t *listA[] = {bufA, NULL};
    static uint8_t *listB[] = {bufB, NULL};
    static uint8_t toggle = 0;
    uint8_t **list = (toggle ^= 1) ? listA : listB;
    uint8_t *buf = list[0];

    // 采样间隔(PARA_RUNMON_INTERVAL_S=62)始终用十进制
    if (id == PARA_RUNMON_INTERVAL_S) {
        snprintf((char *)buf, 24, "%s:%lu", prefix, (unsigned long)val);
        return list;
    }

    switch (val_type) {
        case 1:  snprintf((char *)buf, 24, "%s:%d",
                    prefix, (uint8_t)(val >> ((3 - position) * 8)));  break;
        case 2:  snprintf((char *)buf, 24, "%s:%d",
                    prefix, (uint16_t)(val >> (position == 0 ? 16 : 0))); break;
        default: snprintf((char *)buf, 24, "%s:0x%08lX", prefix, (unsigned long)val);   break;
    }
    return list;
}

#define TS_2000_TO_2026_SEC  820540800UL   // 2000-01-01 → 2026-01-01 秒数
uint8_t ShowParaOpLog(Display *_display)
{
   if (_display == NULL) return 0;

    uint32_t rawCount = paraOpLog_GetValidCount();
    if (rawCount == 0) return 0;
    VALU16(DISPLAY_BUFF(2)) = (uint16_t)rawCount;

    // 边界检查
    if (VALU16(DISPLAY_BUFF(0)) > VALU16(DISPLAY_BUFF(2)))
        VALU16(DISPLAY_BUFF(0)) = VALU16(DISPLAY_BUFF(2));
    if (VALU16(DISPLAY_BUFF(0)) < 1)
        VALU16(DISPLAY_BUFF(0)) = 1;

    // 去重（static 变量，不受 itemParaOpLogMenu 中 memset 影响）
    if (VALU16(DISPLAY_BUFF(0)) == VALU16(DISPLAY_BUFF(26))
        && VALU16(DISPLAY_BUFF(2)) == VALU16(DISPLAY_BUFF(28)))
        return 0;
    VALU16(DISPLAY_BUFF(26)) = VALU16(DISPLAY_BUFF(0));
    VALU16(DISPLAY_BUFF(28)) = VALU16(DISPLAY_BUFF(2));

    // 读取：index 0 = 最新
    uint32_t readIdx = VALU16(DISPLAY_BUFF(0)) - 1;
    extern const uint8_t *recordUnvail1[];
    extern const uint8_t *recordUnvail2[];

    ParaOpRecord record;
    if (!paraOpLog_Read(readIdx, &record)) {
        VOID_VALU(DISPLAY_BUFF(4))  = recordUnvail1;
        VOID_VALU(DISPLAY_BUFF(10)) = recordUnvail2;
        VOID_VALU(DISPLAY_BUFF(16)) = recordUnvail2;
        VOID_VALU(DISPLAY_BUFF(20)) = recordUnvail2;
        return 0;
    }

    // Line 2: 时间戳（恢复为 2000 基点秒 → ShowTimeText）
    uint32_t ts_sec = record.timestamp_min * 60 +  YearToOffset(G_TS_BASE_YEAR);
    VOID_VALU(DISPLAY_BUFF(4)) = ShowTimeText(ts_sec);
    DISPLAY_BUFF(8) = 0;

    // Line 3: 子段中文名（按命名空间 ns 路由到对应名表）
    uint8_t id = record.paraname;
    const uint8_t *subName = ParaOpLog_GetName(record.ns, id, record.position);
    if (subName) {
        static const uint8_t *subNameList[2];
        subNameList[0] = subName;
        subNameList[1] = NULL;
        VOID_VALU(DISPLAY_BUFF(10)) = (void *)subNameList;
    } else {
        VOID_VALU(DISPLAY_BUFF(10)) = (void *)recordUnvail2;
    }
    DISPLAY_BUFF(9) = 0;

    // Line 4: Old / New（按 val_type 格式化）
    VOID_VALU(DISPLAY_BUFF(16)) = paraOpLogValText(record.old_value, record.val_type,record.position,record.paraname,(const char *)"Old");
    VOID_VALU(DISPLAY_BUFF(22)) = paraOpLogValText(record.new_value, record.val_type,record.position,record.paraname,(const char *)"New");
    DISPLAY_BUFF(14) = 0;
    DISPLAY_BUFF(20) = 0;

    return 1;
}

// ==================== U盘导出类型选择 ====================
uint8_t ShowUsbExportSelect(Display *_display)
{
    if (_display == NULL) return 0;
    extern volatile uint8_t g_usb_export_type;
    extern volatile uint8_t  g_export_in_progress;
    extern volatile uint8_t  g_usb_export_trigger;
    extern volatile uint32_t g_export_cur;
    extern volatile uint32_t g_export_total;
    extern volatile uint8_t  g_usb_need_replug;
    extern volatile uint32_t g_pf_export_valid;
    extern volatile uint32_t g_pf_export_invalid;
    
    // 导出进行中：刷新进度显示，忽略按键
    if (g_export_in_progress) {
        *(uint16_t*)ADDR8(DISPLAY_BUFF(1)) = (uint16_t)g_export_cur;
        *(uint16_t*)ADDR8(DISPLAY_BUFF(3)) = (uint16_t)g_export_total;
        *(uint16_t*)ADDR8(DISPLAY_BUFF(5)) = (uint16_t)((g_export_total > 0)
            ? ((g_export_cur * 1000ULL) / g_export_total) : 0U);
        DISPLAY_BUFF(7) = 1;  // "导出中..."
        if (DISPLAY_ENTER_FLAG) DISPLAY_ENTER_FLAG = 0;
        return 0;
    }
    
    // Enter确认后处理
    if (DISPLAY_ENTER_FLAG == 1) {
        if (_display->m_coursItem == 3) {
            // 开始导出：设置触发标志，USB任务消费后自动清零
            g_usb_export_trigger = 1;
        } else if (_display->m_coursItem == 0) {
            // 导出类型选择
            g_usb_export_type = DISPLAY_BUFF(0);
        }
        DISPLAY_ENTER_FLAG = 0;
    }
    
    // 非编辑状态时刷新显示缓存
    if (!IS_EDIT_STATUS) {
        DISPLAY_BUFF(0) = g_usb_export_type;
        DISPLAY_BUFF(7) = (g_usb_need_replug ? 2U : 0U);  // 2=请重插U盘, 0=开始导出

        // Parafat 导出统计 (仅 type==4 时有效)
        *(uint16_t*)ADDR8(DISPLAY_BUFF(9))  = (uint16_t)g_pf_export_valid;
        *(uint16_t*)ADDR8(DISPLAY_BUFF(11)) = (uint16_t)g_pf_export_invalid;
    }
    return 0;
}

// 根据 MonValueType 格式化 uint32_t 为字符串列表
static uint8_t **runMonValText(uint32_t val, uint8_t val_type)
{
    static uint8_t bufA[24], bufB[24];
    static uint8_t *listA[] = {bufA, NULL};
    static uint8_t *listB[] = {bufB, NULL};
    static uint8_t toggle = 0;
    uint8_t **list = (toggle ^= 1) ? listA : listB;
    uint8_t *buf = list[0];

    switch (val_type) {
        case 0:  snprintf((char *)buf, 24, "Val:%d",   (int16_t)val);  break;
        case 1:  snprintf((char *)buf, 24, "Val:%u",   (uint16_t)val); break;
        case 2:  snprintf((char *)buf, 24, "Val:%ld",  (long) val);  break;
			  case 4:  snprintf((char *)buf, 24, "Val:%u",   (uint8_t)val);  break;  // 新增
        default: snprintf((char *)buf, 24, "Val:%lu",  (unsigned long)val);           break;
    }
    return list;
}


uint8_t ShowRunLog(Display *_display)
{
    if (_display == NULL) return 0;

    uint32_t rawCount = runLog_GetValidCount();
    if (rawCount == 0) return 0;
    VALU16(DISPLAY_BUFF(2)) = (uint16_t)rawCount;

    if (VALU16(DISPLAY_BUFF(0)) > VALU16(DISPLAY_BUFF(2)))
        VALU16(DISPLAY_BUFF(0)) = VALU16(DISPLAY_BUFF(2));
    if (VALU16(DISPLAY_BUFF(0)) < 1)
        VALU16(DISPLAY_BUFF(0)) = 1;

    // 去重
    if (VALU16(DISPLAY_BUFF(0)) == VALU16(DISPLAY_BUFF(20))
        && VALU16(DISPLAY_BUFF(2)) == VALU16(DISPLAY_BUFF(22)))
        return 0;
    VALU16(DISPLAY_BUFF(20)) = VALU16(DISPLAY_BUFF(0));
    VALU16(DISPLAY_BUFF(22)) = VALU16(DISPLAY_BUFF(2));

    uint32_t readIdx = VALU16(DISPLAY_BUFF(0)) - 1;
    extern const uint8_t *runMonNameTable[];
    extern const uint8_t *recordUnvail1[];
    extern const uint8_t *recordUnvail2[];

    RunMonRecord rec;
    if (!runLog_Read(readIdx, &rec)) {
        VOID_VALU(DISPLAY_BUFF(4))  = recordUnvail1;
        VOID_VALU(DISPLAY_BUFF(10)) = recordUnvail2;
        VOID_VALU(DISPLAY_BUFF(16)) = recordUnvail2;
        return 0;
    }

    // Line 2: 时间戳
    uint32_t ts_sec = rec.ts_min * 60;
    VOID_VALU(DISPLAY_BUFF(4)) = ShowTimeText(ts_sec);
    DISPLAY_BUFF(8) = 0;

    // Line 3: 变量名
    if (rec.mon_id < g_monVarCount && runMonNameTable[rec.mon_id][0] != '\0') {
        static const uint8_t *list[2];
        list[0] = runMonNameTable[rec.mon_id];
        list[1] = NULL;
        VOID_VALU(DISPLAY_BUFF(10)) = (void *)list;
    } else {
        VOID_VALU(DISPLAY_BUFF(10)) = (void *)recordUnvail2;
    }
    DISPLAY_BUFF(9) = 0;

    // Line 4: 值
    VOID_VALU(DISPLAY_BUFF(16)) = runMonValText(rec.value, rec.val_type);
    DISPLAY_BUFF(14) = 0;

    return 1;
}


uint8_t ShowEventLog(Display *_display)
{
    if (_display == NULL) return 0;

    uint32_t rawCount = eventLog_GetValidCount();//改动1
    if (rawCount == 0) return 0;
    VALU16(DISPLAY_BUFF(2)) = (uint16_t)rawCount;

    if (VALU16(DISPLAY_BUFF(0)) > VALU16(DISPLAY_BUFF(2)))
        VALU16(DISPLAY_BUFF(0)) = VALU16(DISPLAY_BUFF(2));
    if (VALU16(DISPLAY_BUFF(0)) < 1)
        VALU16(DISPLAY_BUFF(0)) = 1;

    // 去重
    if (VALU16(DISPLAY_BUFF(0)) == VALU16(DISPLAY_BUFF(20))
        && VALU16(DISPLAY_BUFF(2)) == VALU16(DISPLAY_BUFF(22)))
        return 0;
    VALU16(DISPLAY_BUFF(20)) = VALU16(DISPLAY_BUFF(0));
    VALU16(DISPLAY_BUFF(22)) = VALU16(DISPLAY_BUFF(2));

    uint32_t readIdx = VALU16(DISPLAY_BUFF(0)) - 1;
    extern const uint8_t *eventMonNameTable[];
    extern const uint8_t *recordUnvail1[];
    extern const uint8_t *recordUnvail2[];

    RunMonRecord rec;
    if (!eventLog_Read(readIdx, &rec)) {
        VOID_VALU(DISPLAY_BUFF(4))  = recordUnvail1;
        VOID_VALU(DISPLAY_BUFF(10)) = recordUnvail2;
        VOID_VALU(DISPLAY_BUFF(16)) = recordUnvail2;
        return 0;
    }

    // Line 2: 时间戳
    uint32_t ts_sec = rec.ts_min * 60;
    VOID_VALU(DISPLAY_BUFF(4)) = ShowTimeText(ts_sec);
    DISPLAY_BUFF(8) = 0;

    // Line 3: 变量名
    if (rec.mon_id < g_eventMonCount && eventMonNameTable[rec.mon_id][0] != '\0') {
        static const uint8_t *list[2];
        list[0] = eventMonNameTable[rec.mon_id];
        list[1] = NULL;
        VOID_VALU(DISPLAY_BUFF(10)) = (void *)list;
    } else {
        VOID_VALU(DISPLAY_BUFF(10)) = (void *)recordUnvail2;
    }
    DISPLAY_BUFF(9) = 0;

    // Line 4: 值
    extern const uint8_t *chargeStatusText[];
    extern const uint8_t *commStatusText[];
    extern const uint8_t *onoffText[];
    extern const uint8_t *eventSrcText[];
    static const uint8_t *eventValList[2];

    if (rec.mon_id == 0 && rec.value < 7) {
        // 系统状态：错峰放电时将 TestStatus 映射为 DisChargeStatus 显示
        uint8_t displayVal = rec.value;
        if (gPeakShaving.IsEnabled() &&
            gPeakShaving.GetCurrentAction() == PEAK_ACT_DISCHG &&
            rec.value == TestStatus) {
            displayVal = DisChargeStatus;
        }
        eventValList[0] = chargeStatusText[displayVal];
        eventValList[1] = NULL;
        VOID_VALU(DISPLAY_BUFF(16)) = (void *)eventValList;
    }
    else if (rec.mon_id == 1 || rec.mon_id == 2) {
        // 模块开关机: value = (idx<<8) | onoff
        uint8_t modIdx  = (rec.value >> 8) & 0xFF;
        uint8_t onoff   = rec.value & 0xFF;
        uint8_t src     = rec.source;
        static uint8_t modEvtBuf[24];
        const uint8_t *typeStr = (rec.mon_id == 1) ? MODULE_TYPE_RECTIFIER : MODULE_TYPE_PV;
        snprintf((char *)modEvtBuf, 24, "%s#%02d %s(%s)",
                 typeStr, modIdx + 1,
                 onoffText[onoff & 1], eventSrcText[src & 1]);
        static const uint8_t *modList[2];
        modList[0] = modEvtBuf;
        modList[1] = NULL;
        VOID_VALU(DISPLAY_BUFF(16)) = (void *)modList;
    }
    else if (rec.mon_id == 3 || rec.mon_id == 4) {
        // 通信状态: value = 0/1
        eventValList[0] = (rec.value <= 1) ? commStatusText[rec.value]
                                           : MODULE_TYPE_UNKNOWN;
        eventValList[1] = NULL;
        VOID_VALU(DISPLAY_BUFF(16)) = (void *)eventValList;
    }
    else if (rec.mon_id == 5) {
        // 休眠防振荡跳过: value = (当前带载率 << 16) | 后睡眠带载率
        uint16_t curRatio  = (rec.value >> 16) & 0xFFFF;
        uint16_t postRatio = rec.value & 0xFFFF;
        static uint8_t sleepSkipBuf[24];
        snprintf((char *)sleepSkipBuf, 24, "%u->%u", curRatio, postRatio);
        static const uint8_t *skipList[2];
        skipList[0] = sleepSkipBuf;
        skipList[1] = NULL;
        VOID_VALU(DISPLAY_BUFF(16)) = (void *)skipList;
    }
    else if (rec.mon_id == 6) {
        // CAN总线错误: value = (port << 8) | err
        uint8_t port = (rec.value >> 8) & 0xFF;
        uint8_t err  = rec.value & 0xFF;
        static uint8_t canErrBuf[20];
        snprintf((char *)canErrBuf, 20, "CAN%u err=%u", port, err);
        static const uint8_t *canErrList[2];
        canErrList[0] = canErrBuf;
        canErrList[1] = NULL;
        VOID_VALU(DISPLAY_BUFF(16)) = (void *)canErrList;
    }
    else if (rec.mon_id == EVENT_MON_PDU_OC_SYNC_FAIL) {
        // 配电单元过流阈值同步失败: value = (unit<<28) | (读回值<<14) | 设定值，单位 0.01A
        uint8_t  unit = (uint8_t)((rec.value >> 28) & 0x0F);
        uint16_t rd   = (uint16_t)((rec.value >> 14) & 0x3FFF);
        uint16_t set  = (uint16_t)( rec.value        & 0x3FFF);
        static uint8_t ocFailBuf[24];
        snprintf((char *)ocFailBuf, 24, "%u# %u.%02uA->%u.%02uA",
                 (unsigned)(unit + 1),
                 (unsigned)(rd / 100),  (unsigned)(rd % 100),
                 (unsigned)(set / 100), (unsigned)(set % 100));
        static const uint8_t *ocFailList[2];
        ocFailList[0] = ocFailBuf;
        ocFailList[1] = NULL;
        VOID_VALU(DISPLAY_BUFF(16)) = (void *)ocFailList;
    }
    else {
        VOID_VALU(DISPLAY_BUFF(16)) = runMonValText(rec.value, rec.val_type);
    }
		
		
		
		
    DISPLAY_BUFF(14) = 0;

    return 1;
}

// ==================== 测试记录页刷新 ====================
uint8_t ShowBatTestLog(Display *_display)
{
    if (_display == NULL) return 0;

    uint32_t rawCount = batTestLog_GetValidCount();
    if (rawCount == 0) return 0;
    VALU16(DISPLAY_BUFF(2)) = (uint16_t)rawCount;

    if (VALU16(DISPLAY_BUFF(0)) > VALU16(DISPLAY_BUFF(2)))
        VALU16(DISPLAY_BUFF(0)) = VALU16(DISPLAY_BUFF(2));
    if (VALU16(DISPLAY_BUFF(0)) < 1)
        VALU16(DISPLAY_BUFF(0)) = 1;

    // 去重
    if (VALU16(DISPLAY_BUFF(0)) == VALU16(DISPLAY_BUFF(20))
        && VALU16(DISPLAY_BUFF(2)) == VALU16(DISPLAY_BUFF(22)))
        return 0;
    VALU16(DISPLAY_BUFF(20)) = VALU16(DISPLAY_BUFF(0));
    VALU16(DISPLAY_BUFF(22)) = VALU16(DISPLAY_BUFF(2));

    uint32_t readIdx = VALU16(DISPLAY_BUFF(0)) - 1;
    uint8_t  buf[14] = {0};
    if (!batTestLog_Read(readIdx, buf)) {
        extern const uint8_t *recordUnvail1[];
        extern const uint8_t *recordUnvail2[];
        VOID_VALU(DISPLAY_BUFF(4))  = recordUnvail1;
        VOID_VALU(DISPLAY_BUFF(10)) = recordUnvail2;
        VOID_VALU(DISPLAY_BUFF(16)) = recordUnvail2;
        return 0;
    }

    uint16_t recTsMin    = *(uint16_t *)(buf + 0);
    uint16_t endVolX100  = *(uint16_t *)(buf + 2);
    uint16_t durMin      = *(uint16_t *)(buf + 4);
    uint16_t capX10      = *(uint16_t *)(buf + 6);
    uint8_t  complete    = buf[8];

    // 业务合理性校验：过滤 BuileLog 初始化占位记录(" H52A0_Intital")及损坏数据
    // 结束电压(0.01V)应在 10.00V~100.00V；测试时长(分钟)应 >=1
    if (endVolX100 < 1000 || endVolX100 > 10000 || durMin < 1) {
        extern const uint8_t *recordUnvail1[];
        extern const uint8_t *recordUnvail2[];
        VOID_VALU(DISPLAY_BUFF(4))  = recordUnvail1;
        VOID_VALU(DISPLAY_BUFF(10)) = recordUnvail2;
        VOID_VALU(DISPLAY_BUFF(16)) = recordUnvail2;
        return 0;
    }

    // Line 2: 记录时间
    uint32_t ts_sec = (uint32_t)recTsMin * 60;
    VOID_VALU(DISPLAY_BUFF(4)) = ShowTimeText(ts_sec);
    DISPLAY_BUFF(8) = 0;

    // Line 3: 结束电压 + 完成标志
    static uint8_t lineVol[24];
    const char *suffix = complete ? "" : " noEnd";
    snprintf((char *)lineVol, sizeof(lineVol), "电压:%u.%02uV%s",
             endVolX100 / 100, endVolX100 % 100, suffix);
    static const uint8_t *volList[2];
    volList[0] = lineVol;
    volList[1] = NULL;
    VOID_VALU(DISPLAY_BUFF(10)) = (void *)volList;
    DISPLAY_BUFF(9) = 0;

    // Line 4: 时长 + 放电容量
    static uint8_t lineCap[24];
    snprintf((char *)lineCap, sizeof(lineCap), "时长:%u分 容量:%u.%uAH",
             durMin, capX10 / 10, capX10 % 10);
    static const uint8_t *capList[2];
    capList[0] = lineCap;
    capList[1] = NULL;
    VOID_VALU(DISPLAY_BUFF(16)) = (void *)capList;
    DISPLAY_BUFF(14) = 0;

    return 1;
}

// ==================== 系统信息页刷新 ====================
// 纯只读信息页，重建菜单项（软件版本串由 itemSysInfoMenu 内 snprintf 生成）
uint8_t ShowSysInfo(Display *_display)
{
    if (_display == NULL) return 0;
    itemSysInfoMenu(_display);
    return 1;
}

uint8_t SetRunMonPara(Display *_display)
{
    // 采样间隔范围约束（5~3600 秒）
    if (g_sample_interval_s < 5)   g_sample_interval_s = 5;
    if (g_sample_interval_s > 3600) g_sample_interval_s = 3600;
	      if (DISPLAY_ENTER_FLAG == 1) {
        parafat.setPara(PARA_RUNMON_INTERVAL_S, g_sample_interval_s);
        DISPLAY_ENTER_FLAG = 0;
    }
	  //saveSampleInterval();
    return 0;
}

uint8_t ShowMonVarSel(Display *_display)
{
    if (_display == NULL) return 0;

    DISPLAY_BUFF(1) = g_monVarCount;
    if (DISPLAY_BUFF(0) > DISPLAY_BUFF(1))
        DISPLAY_BUFF(0) = DISPLAY_BUFF(1);
    if (DISPLAY_BUFF(0) < 1)
        DISPLAY_BUFF(0) = 1;

    uint8_t idx = DISPLAY_BUFF(0) - 1;
    extern const uint8_t *runMonNameTable[];
    extern const uint8_t *recordUnvail2[];

    // Line 2: 变量名
    if (runMonNameTable[idx][0] != '\0') {
        static const uint8_t *list[2];
        list[0] = runMonNameTable[idx];
        list[1] = NULL;
        VOID_VALU(DISPLAY_BUFF(4)) = (void *)list;
    } else {
        VOID_VALU(DISPLAY_BUFF(4)) = (void *)recordUnvail2;
    }
    DISPLAY_BUFF(8) = 0;

    // Line 3: 使能/禁用 — 仅当光标在"使能"行(其 st_plink == ADDR8(DISPLAY_BUFF(10)))的 Enter 确认才写 Flash
    // 行0(索引 %O/$O)也是 MODIFI_PARA，Enter 同样置 DISPLAY_ENTER_FLAG，必须区分，否则会误写使能
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(10)))) {
        uint8_t newEn = DISPLAY_BUFF(10);
        if (newEn != g_monVarTable[idx].enabled) {
            setMonVarEn(idx, newEn);
        }
        DISPLAY_ENTER_FLAG = 0;
    }

    // 非编辑状态时从变量加载显示缓存
    if (!isEditStatus(_display)) {
        DISPLAY_BUFF(10) = g_monVarTable[idx].enabled;
    }

    return 0;
}


uint8_t ShowEventVarSel(Display *_display)
{
    if (_display == NULL) return 0;

    extern const uint8_t g_eventMonCount;
      DISPLAY_BUFF(1) = g_eventMonCount;
    if (DISPLAY_BUFF(0) > DISPLAY_BUFF(1))
        DISPLAY_BUFF(0) = DISPLAY_BUFF(1);
    if (DISPLAY_BUFF(0) < 1)
        DISPLAY_BUFF(0) = 1;

    uint8_t idx = DISPLAY_BUFF(0) - 1;
    extern const uint8_t *eventMonNameTable[];
    extern const uint8_t *recordUnvail2[];

    // Line 2: 事件名
    if (eventMonNameTable[idx][0] != '\0') {
        static const uint8_t *list[2];
        list[0] = eventMonNameTable[idx];
        list[1] = NULL;
        VOID_VALU(DISPLAY_BUFF(4)) = (void *)list;
    } else {
        VOID_VALU(DISPLAY_BUFF(4)) = (void *)recordUnvail2;
    }
    DISPLAY_BUFF(8) = 0;

    // Line 3: 使能/禁用 — 仅当光标在"使能"行(其 st_plink == ADDR8(DISPLAY_BUFF(10)))的 Enter 确认才写 Flash
    // 行0(索引 %O/$O)也是 MODIFI_PARA，Enter 同样置 DISPLAY_ENTER_FLAG，必须区分，否则会误写使能
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(10)))) {
        uint8_t newEn = DISPLAY_BUFF(10);
        if (newEn != g_eventMonTable[idx].enabled) {
            setEventMonEn(idx, newEn);
        }
        DISPLAY_ENTER_FLAG = 0;
    }

    // 非编辑状态时从变量加载显示缓存
    if (!isEditStatus(_display)) {
        DISPLAY_BUFF(10) = g_eventMonTable[idx].enabled;
    }

    return 0;
}







typedef struct ParaMapItem ParaMapItem;

typedef enum { DATA_U8, DATA_U16, DATA_BOOL } DataType;
	// 刷新阶段特殊处理函数类型（通用化设计）
typedef void (*RefreshSpecialHandler)(Display * _display, const ParaMapItem *item, void *para_val);

	// 6. 定义设置阶段特殊处理函数类型
typedef void (*SetSpecialHandler)(Display * _display, uint8_t buff_val);


typedef struct ParaMapItem {
	    uint8_t                buff_idx;          // 显示缓冲区索引
	    DataType               data_type;         // 数据类型
	    SetSpecialHandler      special_handler;   // 设置阶段特殊处理（NULL=无）
	    RefreshSpecialHandler  refresh_handler;   // 刷新阶段特殊处理（NULL=无）
	    uint32_t               custom_tag;        // 直接填入原有 SetParaId 值
} ParaMapItem;



	

	// 定义参数设置回调（替代 gBatteryManager.SetPbBatteryManagerPara）
typedef void (*ParaSetCallback)(uint32_t custom_tag, void *pPara);

	// 定义参数获取回调（替代 gBatteryManager.GetPbBatteryManagerPara）
typedef void *(*ParaGetCallback)(uint32_t custom_tag);

	// 新增：通用参数操作结构体（封装两个回调）
typedef struct {
	    ParaSetCallback set_para; // 参数设置函数
	    ParaGetCallback get_para; // 参数获取函数
} ParaOperateHandler;


	// 核心函数
	// 函数参数新增：通用参数操作回调 + 映射表 + 长度（彻底解耦）
uint8_t MenuActiveFun(Display * _display, 
                      const ParaMapItem * para_map,
                      uint8_t MapLen,
                      const ParaOperateHandler *para_handler) {
	    // 空指针保护（新增para_handler校验）
    if (_display == NULL || para_map == NULL || para_handler == NULL) return 1;
    if (para_handler->set_para == NULL || para_handler->get_para == NULL) return 2;


	    // ========== 第一步：处理参数设置分支（统一 DATA_U8 处理） ==========
    for (uint8_t i = 0; i < MapLen; i++) {
        const ParaMapItem *item = &para_map[i];
	        // 匹配当前缓冲区项
        if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(item->buff_idx)))) {
	            DISPLAY_ENTER_FLAG = 0; // 统一设置标志位
            
	            // 处理设置阶段特殊逻辑（仅工作模式）
            if (item->special_handler != NULL) {
                item->special_handler(_display, VALU8(DISPLAY_BUFF(item->buff_idx)));
            }
	            // 处理普通参数设置（U8/U16 统一逻辑）
	        // 处理普通参数设置（无特殊逻辑）
            else {
                void *pPara = NULL;
                if (item->data_type == DATA_U8 ) {
                    pPara = ADDR8(DISPLAY_BUFF(item->buff_idx));
                } else if (item->data_type == DATA_U16) {
                    pPara = ADDR16(DISPLAY_BUFF(item->buff_idx));
                }
                if (pPara != NULL) {
                   // gBatteryManager.SetPbBatteryManagerPara(item->para_id, pPara);
									 para_handler->set_para(item->custom_tag, pPara);
                }
            }
	            break; // 匹配到一个后退出循环
        }
    }

	    // ========== 第二步：处理非编辑状态的缓冲区刷新（解耦特殊处理） ==========
    if (!isEditStatus(_display)) {
        for (uint8_t i = 0; i < MapLen; i++) {
            const ParaMapItem *item = &para_map[i];
    
					  // 通用化：通过回调获取参数（不再直接调用gBatteryManager）
            void *para_val = para_handler->get_para(item->custom_tag);
            if (para_val == NULL) continue;

	            // 优先调用刷新阶段特殊处理（如延时参数缩放）
            if (item->refresh_handler != NULL) {
                item->refresh_handler(_display, item, para_val);
            }
	            // 普通参数默认刷新逻辑
            else {
                switch (item->data_type) {
                    case DATA_BOOL:
                        VALU8(DISPLAY_BUFF(item->buff_idx)) = *(bool*)para_val;
                        break;
                    case DATA_U8:
                        VALU8(DISPLAY_BUFF(item->buff_idx)) = *(uint8_t*)para_val;
                        break;
                    case DATA_U16:
                        VALU16(DISPLAY_BUFF(item->buff_idx)) = *(uint16_t*)para_val;
                        break;
                    default: break;
                }
            }
        }
    }

    return 0;
}
		

	// 工作模式设置阶段特殊处理函数
static void handle_work_mode(Display * _display, uint8_t buff_val) {
    ChargeStatus_E status = gBatteryManager.GetPbBatteryManagerChargeStatus();
    switch (buff_val) {
	        case 1: // 转浮充
            if (status == EqualStatus) gBatteryManager.ChangeWorkMode(ExitFromEqual);
            else if (status == TestStatus) gBatteryManager.ChangeWorkMode(ExitFromTest);
            break;
	        case 2: gBatteryManager.ChangeWorkMode(EnterToEqual); break; // 转均充
	        case 3: gBatteryManager.ChangeWorkMode(EnterToTest); break;  // 转测试
        default: break;
    }
	    VALU8(DISPLAY_BUFF(1)) = 0; // 重置缓冲区值
}


	// 延时参数刷新阶段特殊处理函数
static void refresh_delay_param(Display * _display, const ParaMapItem *item, void *para_val) {
    if (para_val == NULL || item == NULL) return;
	    // 延时参数：32位实际值 转 8位显示值（除以缩放系数）
    VALU8(DISPLAY_BUFF(item->buff_idx)) = (*(uint32_t*)para_val) / DELAY_SCALE;
}

// 注：均充启动/退出电流已改为 0.01C 单字节系数（PB_SET_THD，ID 22），显示值即存储值，
//     原 refresh_equal_cur_pct（存储 0.01A ÷ 总容量 → 反算 0.01C 显示）已不再需要。

/*
	// 映射表初始化（所有函数已定义）
static const ParaMapItem PbParaMap[] = {
	    // 缓冲区索引 | 数据类型   | 设置阶段特殊处理       | 刷新阶段特殊处理       | 自定义标签（原有 SetParaId）
	    {0,          DATA_U8,    NULL,                  refresh_delay_param,    SetAutoEqualEn},          // 自动均充
	    {1,          DATA_U8,    handle_work_mode,      NULL,                   SetCurLimitCoeff},        // 工作模式（特殊项）
	    {2,          DATA_U8,    NULL,                  NULL,                   SetCurLimitCoeff},        // 限流系数
	    {3,          DATA_U8,    NULL,                  NULL,                   SetTrackMode},            // 限流追踪模式
	    {4,          DATA_U8,    NULL,                  NULL,                   SetIsPbBattery},          // 电池类型（铅酸/锂电）
	    {5,          DATA_U8,    NULL,                  refresh_delay_param,    SetEqualExitMaxDuration}, // 均充最大延时
	    {6,          DATA_U8,    NULL,                  refresh_delay_param,    SetEqualExitDuration},    // 均充退出时长
	    {7,          DATA_U8,    NULL,                  refresh_delay_param,    SetFloatLockDuration},    // 浮充锁定时长
	    {8,          DATA_U8,    NULL,                  refresh_delay_param,    SetBattTestDuration},     // 电池测试时长
	    {9,          DATA_U8,    NULL,                  NULL,                   SetEqualStartCoef},       // 均充启动系数
    {11,         DATA_U8,    NULL,                  NULL,                   SetEqualExitCoef},        // 均充退出系数
    {15,         DATA_U16,   NULL,                  NULL,                   SetBattRateCap1},         // 电池容量1
	    {17,         DATA_U16,   NULL,                  NULL,                   SetBattRateCap2},         // 电池容量2
	    {19,         DATA_U16,   NULL,                  NULL,                   SetBattRateCap3},         // 电池容量3
	    {21,         DATA_U16,   NULL,                  NULL,                   SetBattRateCap4},         // 电池容量4
	    {23,         DATA_U8,    NULL,                  NULL,                   SetBattCurEn1},           // 电池分路1使能
	    {24,         DATA_U8,    NULL,                  NULL,                   SetBattCurEn2},           // 电池分路2使能
	    {25,         DATA_U8,    NULL,                  NULL,                   SetBattCurEn3},           // 电池分路3使能
	    {26,         DATA_U8,    NULL,                  NULL,                   SetBattCurEn4},           // 电池分路4使能
	    {27,         DATA_U16,   NULL,                  NULL,                   SetBattCurRange1},        // 分路1量程
	    {29,         DATA_U16,   NULL,                  NULL,                   SetBattCurRange2},        // 分路2量程
	    {31,         DATA_U16,   NULL,                  NULL,                   SetBattCurRange3},        // 分路3量程
	    {33,         DATA_U16,   NULL,                  NULL,                   SetBattCurRange4},        // 分路4量程
};
#define MAP_LEN (sizeof(PbParaMap)/sizeof(ParaMapItem))
*/




static const ParaMapItem PbBattParaMap[] = {
	    // 缓冲区索引 | 数据类型   | 设置阶段特殊处理 | 刷新阶段特殊处理 | 自定义标签（SetParaId）
	    {1,          DATA_U8,    NULL,                  NULL,                   SetBattCurEn1},           // 电池分路1使能（X=1）
	    {2,          DATA_U8,    NULL,                  NULL,                   SetBattCurEn2},           // 电池分路2使能（X=2）
	    {3,          DATA_U8,    NULL,                  NULL,                   SetBattCurEn3},           // 电池分路3使能（X=3）
	    {4,          DATA_U8,    NULL,                  NULL,                   SetBattCurEn4},           // 电池分路4使能（X=4）
	    {5,          DATA_U16,   NULL,                  NULL,                   SetBattRateCap1},         // 电池容量1（X=5）
	    {7,          DATA_U16,   NULL,                  NULL,                   SetBattRateCap2},         // 电池容量2（X=7）
	    {9,          DATA_U16,   NULL,                  NULL,                   SetBattRateCap3},         // 电池容量3（X=9）
	    {11,         DATA_U16,   NULL,                  NULL,                   SetBattRateCap4},         // 电池容量4（X=11）
	    {13,         DATA_U16,   NULL,                  NULL,                   SetBattCurRange1},        // 分路1量程（X=13）
	    {15,         DATA_U16,   NULL,                  NULL,                   SetBattCurRange2},        // 分路2量程（X=15）
	    {17,         DATA_U16,   NULL,                  NULL,                   SetBattCurRange3},        // 分路3量程（X=17）
	    {19,         DATA_U16,   NULL,                  NULL,                   SetBattCurRange4},        // 分路4量程（X=19）
};
#define PbBattParaMap_LEN (sizeof(PbBattParaMap)/sizeof(ParaMapItem))



static const ParaMapItem PbEqualParaMap[] = {
	    // 缓冲区索引 | 数据类型   | 设置阶段特殊处理       | 刷新阶段特殊处理       | 自定义标签（SetParaId）
	    {0,          DATA_U8,    handle_work_mode,      NULL,                   SetCurLimitCoeff},        // 充电模式切换（X=0，工作模式特殊处理）
	    {1,          DATA_U8,    NULL,                  NULL,                     SetAutoEqualEn},          // 自动均充（X=1，延时参数刷新）
			{2,          DATA_U16,   NULL,                  NULL,                   SetBattFloatVolt},        // 浮充电压
			{4,          DATA_U16,   NULL,                  NULL,                   SetBattEqualVolt},        // 均充电压
	    {6,          DATA_U8,    NULL,                  refresh_delay_param,    SetEqualExitMaxDuration}, // 均充持续时长（X=6，延时参数刷新）
	    {7,          DATA_U8,    NULL,                  refresh_delay_param,    SetEqualExitDuration},    // 均充退出延时（X=7，延时参数刷新）
	    {8,          DATA_U8,    NULL,                  refresh_delay_param,    SetFloatLockDuration},    // 浮充锁定时长（X=8，延时参数刷新）
	    {9,          DATA_U8,    NULL,                  NULL,                   SetEqualStartCoef},       // 均充启动系数(0.01C)（X=9）
	    {11,         DATA_U8,    NULL,                  NULL,                   SetEqualExitCoef},        // 均充退出系数(0.01C)（X=11）
	    {13,         DATA_U8,    NULL,                  NULL,                   SetAutoEqualPeriodEn},    // 周期均充使能（X=13，开/关）
	    {14,         DATA_U16,   NULL,                  NULL,                   SetAutoEqualPeriod},     // 均充周期(0.1天精度)（X=14）
	    // 注：浮充电压/均充电压无对应SetParaId，若需添加可补充自定义标签
	    };
#define PbEqualParaMap_LEN (sizeof(PbEqualParaMap)/sizeof(ParaMapItem))



static const ParaMapItem PbLimitParaMap[] = {
	    // 缓冲区索引 | 数据类型   | 设置阶段特殊处理 | 刷新阶段特殊处理 | 自定义标签（SetParaId）
	    {0,          DATA_U8,    NULL,                  NULL,                   SetTrackMode},            // 限流模式切换（X=0，限流追踪模式）
	    {1,          DATA_U8,    NULL,                  NULL,                   SetCurLimitCoeff},        // 限流系数（X=1）
    {2,          DATA_U8,    NULL,                  NULL,                   SetIsPbBattery},          // 电池类型（铅酸/锂电,X=2）
		{5,          DATA_U16,   NULL,                  NULL,                   SetLowLimitVolt},        // 最低调节电压（安全电压）
			{7,          DATA_U16,   NULL,                  NULL,                   SetBattTestVolt},        // 测试电压
	    {9,          DATA_U8,    NULL,                  refresh_delay_param,    SetBattTestDuration},     // 测试持续时长（X=9，延时参数刷新）
	    // 注：安全电压/测试电压无对应SetParaId，若需添加可补充自定义标签
};
#define PbLimitParaMap_LEN (sizeof(PbLimitParaMap)/sizeof(ParaMapItem))



	// 适配gBatteryManager的参数设置回调
static void pb_para_set_callback(uint32_t custom_tag, void *pPara) {
	  
		   SetParaId para_id = (SetParaId)custom_tag; // 复用原 para_id 值
    gBatteryManager.SetPbBatteryManagerPara(para_id, pPara);
}

	// 适配gBatteryManager的参数获取回调
static void *pb_para_get_callback(uint32_t custom_tag) {
	
		  SetParaId para_id = (SetParaId)custom_tag; // 复用原 para_id 值
    return gBatteryManager.GetPbBatteryManagerPara(para_id);
}

	// 定义铅酸电池的参数操作处理器（可复用）
static const ParaOperateHandler pb_para_handler = {
   pb_para_set_callback,
   pb_para_get_callback
};


uint8_t SetBattParaMenu(Display * _display)
{
	    MenuActiveFun(_display, PbBattParaMap, PbBattParaMap_LEN, &pb_para_handler);
      return 1;
}

uint8_t SetEqualParaMenu(Display * _display)
{
	    MenuActiveFun(_display, PbEqualParaMap, PbEqualParaMap_LEN, &pb_para_handler);
      return 1;
}

uint8_t SetLimitParaMenu(Display * _display)
{
	    MenuActiveFun(_display, PbLimitParaMap, PbLimitParaMap_LEN, &pb_para_handler);
      return 1;
}

uint8_t SetSocSohMenu(Display * _display)
{
    if (DISPLAY_ENTER_FLAG == 1) {
        DISPLAY_ENTER_FLAG = 0;

        uint8_t row  = _display->m_coursItem; // 0=分路, 1=SOC, 2=SOH
        uint8_t ch   = VALU8(DISPLAY_BUFF(0)); // 分路0-3

        if (row == 1) {
            // 设置SOC，SOH填当前值（ResetSocSoh签名要求四个参数）
            uint8_t socVal = VALU8(DISPLAY_BUFF(1));
            if (socVal > 100) socVal = 100;
            gBatteryManager.ResetSocSoh(ch, BAT_RESET_SOC_ONLY,
                                        (int16_t)socVal * 100,
                                        (int16_t)gBatteryManager.GetBatSoh(ch));
        } 
//				else if (row == 2) {
//            // 设置SOH，SOC填当前值
//            uint8_t sohVal = VALU8(DISPLAY_BUFF(2));
//            if (sohVal > 100) sohVal = 100;
//            gBatteryManager.ResetSocSoh(ch, BAT_RESET_SOH_ONLY,
//                                        (int16_t)gBatteryManager.GetBatSoc(ch),
//                                        (int16_t)sohVal * 100);
//        }
    }
    return 1;
}


static const ParaMapItem AlarmSetParaMap[] = {
	    // 缓冲区索引 | 数据类型   | 设置阶段特殊处理 | 刷新阶段特殊处理 | 自定义标签（SetParaId）
    {0,          DATA_U16,    NULL,               NULL,             SET_OVER_AC_VOLT},           
    {2,          DATA_U16,     NULL,               NULL,            SET_LOW_AC_VOLT},       
    {4,          DATA_U16,     NULL,               NULL,            SET_OVER_AC_FRQ},         
    {6,          DATA_U16,     NULL,               NULL,            SET_LOW_AC_FRQ},      
		{8,          DATA_U16,     NULL,               NULL,            SET_OVER_TEMP},        
		{10,         DATA_U16,     NULL,               NULL,            SET_LOW_TEMP},      
    {12,         DATA_U16,     NULL,               NULL,            SET_OVER_HUMI}, 
    {14,         DATA_U16,     NULL,               NULL,            SET_LOW_HUMI}, 
    {16,         DATA_U16,     NULL,               NULL,            SET_OVER_DC_VOLT}, 		
		{18,         DATA_U16,     NULL,               NULL,            SET_LOW_DC_VOLT}, 
		
	    // 注：安全电压/测试电压无对应SetParaId，若需添加可补充自定义标签
};
#define AlarmSetMap_LEN (sizeof(AlarmSetParaMap)/sizeof(ParaMapItem))
	

static void alarm_para_set_callback(uint32_t custom_tag, void *pPara) {
	  
		   AlarmParaIdx para_id = (AlarmParaIdx)custom_tag; // 复用原 para_id 值
   
	   SetAlarmPara(para_id, *(uint16_t *)pPara,0);
	
}

	// 适配告警系统的参数获取回调
static void *alarm_para_get_callback(uint32_t custom_tag) {
	static uint16_t dat;
		  AlarmParaIdx para_id = (AlarmParaIdx)custom_tag; // 复用原 para_id 值
	  ;
	 if(GetAlarmPara(para_id, dat, 0)){
		 return &dat;
	 }
	 else
	 {
		   return NULL;
	 }
	 
   
}

	// 定义告警参数操作处理器（可复用）
static const ParaOperateHandler alarm_para_handler = {
   alarm_para_set_callback,
   alarm_para_get_callback
};



uint8_t  SetAlarmThdMenu(Display *_display)
{
	   MenuActiveFun(_display, AlarmSetParaMap, AlarmSetMap_LEN, &alarm_para_handler);
}


uint8_t SetDiAlarmThdMenu(Display *_display)
{
						// 1. 选择了第 0 行（告警通道/序号）
							if (GetItemLineNoEnter(_display, ADDR8(DISPLAY_BUFF(0)))) {
									uint16_t val;
									
									// 通道发生变化 → 重新加载该通道的告警类型、触发方式
									if (VALU8(DISPLAY_BUFF(10)) != VALU8(DISPLAY_BUFF(0))) {
											// 读取告警类型
											if (GetAlarmPara(SET_DI_TYPE, val, VALU8(DISPLAY_BUFF(0)) + 1)) {
													VALU8(DISPLAY_BUFF(1)) = (uint8_t)val;
											}
											// 读取触发方式
											if (GetAlarmPara(SET_DI_MODE, val, VALU8(DISPLAY_BUFF(0)) + 1)) {
													VALU8(DISPLAY_BUFF(2)) = (uint8_t)val;
											}
											
											// 更新缓存标记
											VALU8(DISPLAY_BUFF(10)) = VALU8(DISPLAY_BUFF(0));
									}
									
									DISPLAY_ENTER_FLAG = 0;
							}
							// 2. 编辑第 1 行 → 保存告警类型
							else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(1)))) {
									uint16_t tmp16 = VALU8(DISPLAY_BUFF(1));
									SetAlarmPara(SET_DI_TYPE, tmp16, VALU8(DISPLAY_BUFF(0)) + 1);
									DISPLAY_ENTER_FLAG = 0;
							}
							// 3. 编辑第 2 行 → 保存触发方式（修复：原代码重复判断行1）
							else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(2)))) {
									uint16_t tmp16 = VALU8(DISPLAY_BUFF(2));
									SetAlarmPara(SET_DI_MODE, tmp16, VALU8(DISPLAY_BUFF(0)) + 1);
									DISPLAY_ENTER_FLAG = 0;
							}
							
						 // 非编辑状态 → 同步显示参数（防止界面不刷新）
							if (!isEditStatus(_display)) {
									uint16_t val;
									
									// 同步告警类型显示
									if (VALU8(DISPLAY_BUFF(9)) != VALU8(DISPLAY_BUFF(1))) {
											GetAlarmPara(SET_DI_TYPE, val, VALU8(DISPLAY_BUFF(0)) + 1);
											VALU8(DISPLAY_BUFF(1)) = (uint8_t)val;
											VALU8(DISPLAY_BUFF(9)) = VALU8(DISPLAY_BUFF(1));
									}
									
									// 同步触发方式显示（修复：原代码用错宏）
									if (VALU8(DISPLAY_BUFF(8)) != VALU8(DISPLAY_BUFF(2))) {
											GetAlarmPara(SET_DI_MODE, val, VALU8(DISPLAY_BUFF(0)) + 1);
											VALU8(DISPLAY_BUFF(2)) = (uint8_t)val;
											VALU8(DISPLAY_BUFF(8)) = VALU8(DISPLAY_BUFF(2));
									}
							}

    // 必须添加返回值
    return 0;

}

// ==================== 干接点：触发类型设置 ====================
extern void FillRuleIndexList(uint8_t node);

uint8_t DryContactTypeActive(Display *_display)
{
    // 通道切换 → 载入该通道已存电平
    if (GetItemLineNoEnter(_display, ADDR8(DISPLAY_BUFF(0)))) {
        uint8_t ch = VALU8(DISPLAY_BUFF(0));
        if (VALU8(DISPLAY_BUFF(8)) != ch) {
            VALU8(DISPLAY_BUFF(1)) = gDryContactLevel[ch];
            VALU8(DISPLAY_BUFF(8)) = ch;
        }
        DISPLAY_ENTER_FLAG = 0;
    }
    // 电平编辑保存
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(1)))) {
        uint8_t ch  = VALU8(DISPLAY_BUFF(0));
        uint8_t lvl = VALU8(DISPLAY_BUFF(1));
        uint8_t old = gDryContactLevel[ch];
        if (lvl != old) {
            gDryContactLevel[ch] = lvl;
            parafat.setPara(DRY_CONTACT_LVL0 + ch, (uint32_t)lvl);
            uint32_t ts_min = 0;
            {
                DateTimeStruct dt = {0};
                uint8_t week = 0, rtc_year = 0;
                rtc_get_time(&dt.hour, &dt.minute, &dt.second, 0);
                rtc_get_date(&rtc_year, &dt.month, &dt.day, &week);
                dt.year = rtc_year + 2000;
                uint32_t ts_sec;
                if (DateTimeToSeconds_2000(&dt, &ts_sec)) {
                    uint32_t offset = YearToOffset(G_TS_BASE_YEAR);
                    if (ts_sec >= offset) ts_min = (ts_sec - offset) / 60;
                }
            }
            paraOpLog_Write(DRY_CONTACT_LVL0 + ch, (uint32_t)old, (uint32_t)lvl, ts_min, 0, 1, OPLOG_NS_MAIN);
        }
        DISPLAY_ENTER_FLAG = 0;
    }
    // 非编辑 → 同步显示
    if (!isEditStatus(_display)) {
        uint8_t ch = VALU8(DISPLAY_BUFF(0));
        if (VALU8(DISPLAY_BUFF(8)) != ch) {
            VALU8(DISPLAY_BUFF(1)) = gDryContactLevel[ch];
            VALU8(DISPLAY_BUFF(8)) = ch;
        }
    }
    return 0;
}

// ==================== 干接点：规则设置 ====================
static uint8_t RuleIndexCountOf2(uint8_t node) {
    switch (node) {
        case 0: return 9;  case 1: return 11; case 2: return 10;
        case 3: return 5;  case 4: return 32; case 5: return 32;
        default: return 9;
    }
}

static void DryContactRuleSave(Display *_display, uint8_t rule)
{
    uint8_t enable = VALU8(DISPLAY_BUFF(1));
    uint8_t node   = VALU8(DISPLAY_BUFF(2));
    uint8_t index  = VALU8(DISPLAY_BUFF(3));
    uint8_t doCh   = (uint8_t)(VALU8(DISPLAY_BUFF(4)) + 5); // 干接点1~5 → 5..9
    AlarmDoLink_t *r = &gDryContactRule[rule];
    uint32_t old32 = ((uint32_t)r->enable) | ((uint32_t)r->node<<8) | ((uint32_t)r->index<<16) | ((uint32_t)r->doCh<<24);
    r->enable = enable; r->node = node; r->index = index; r->doCh = doCh;
    uint32_t new32 = ((uint32_t)enable) | ((uint32_t)node<<8) | ((uint32_t)index<<16) | ((uint32_t)doCh<<24);
    if (new32 != old32) {
        parafat.setPara(DRY_CONTACT_RULE0 + rule, new32);
        uint32_t ts_min = 0;
        {
            DateTimeStruct dt = {0};
            uint8_t week = 0, rtc_year = 0;
            rtc_get_time(&dt.hour, &dt.minute, &dt.second, 0);
            rtc_get_date(&rtc_year, &dt.month, &dt.day, &week);
            dt.year = rtc_year + 2000;
            uint32_t ts_sec;
            if (DateTimeToSeconds_2000(&dt, &ts_sec)) {
                uint32_t offset = YearToOffset(G_TS_BASE_YEAR);
                if (ts_sec >= offset) ts_min = (ts_sec - offset) / 60;
            }
        }
        paraOpLog_Write(DRY_CONTACT_RULE0 + rule, old32, new32, ts_min, 0, 4, OPLOG_NS_MAIN);
    }
}

uint8_t DryContactRuleActive(Display *_display)
{
    // 规则选择切换 → 重载该规则各字段
    if (GetItemLineNoEnter(_display, ADDR8(DISPLAY_BUFF(0)))) {
        uint8_t rule = VALU8(DISPLAY_BUFF(0));
        if (VALU8(DISPLAY_BUFF(8)) != rule) {
            AlarmDoLink_t *r = &gDryContactRule[rule];
            VALU8(DISPLAY_BUFF(1)) = r->enable;
            VALU8(DISPLAY_BUFF(2)) = r->node;
            VALU8(DISPLAY_BUFF(3)) = r->index;
            VALU8(DISPLAY_BUFF(4)) = (r->doCh >= 5 && r->doCh <= 9) ? (uint8_t)(r->doCh - 5) : 0;
            FillRuleIndexList(r->node);
            VALU8(DISPLAY_BUFF(8)) = rule;
            VALU8(DISPLAY_BUFF(9)) = r->node;
        }
        DISPLAY_ENTER_FLAG = 0;
    }
    // 节点切换 → 刷新告警下标列表并钳制下标
    else if (GetItemLineNoEnter(_display, ADDR8(DISPLAY_BUFF(2)))) {
        uint8_t node = VALU8(DISPLAY_BUFF(2));
        if (VALU8(DISPLAY_BUFF(9)) != node) {
            FillRuleIndexList(node);
            uint8_t maxIdx = RuleIndexCountOf2(node);
            if (maxIdx > 0 && VALU8(DISPLAY_BUFF(3)) >= maxIdx) VALU8(DISPLAY_BUFF(3)) = 0;
            VALU8(DISPLAY_BUFF(9)) = node;
        }
        DISPLAY_ENTER_FLAG = 0;
    }
    // 各值字段保存（使能/下标/目标DO）
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(1)))) { DryContactRuleSave(_display, VALU8(DISPLAY_BUFF(0))); DISPLAY_ENTER_FLAG = 0; }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(3)))) { DryContactRuleSave(_display, VALU8(DISPLAY_BUFF(0))); DISPLAY_ENTER_FLAG = 0; }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(4)))) { DryContactRuleSave(_display, VALU8(DISPLAY_BUFF(0))); DISPLAY_ENTER_FLAG = 0; }
    // 节点行在 Enter 时也需保存（与上方 NoEnter 分支可同时成立）
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(2)))) { DryContactRuleSave(_display, VALU8(DISPLAY_BUFF(0))); DISPLAY_ENTER_FLAG = 0; }

    // 非编辑 → 同步
    if (!isEditStatus(_display)) {
        uint8_t rule = VALU8(DISPLAY_BUFF(0));
        if (VALU8(DISPLAY_BUFF(8)) != rule) {
            AlarmDoLink_t *r = &gDryContactRule[rule];
            VALU8(DISPLAY_BUFF(1)) = r->enable;
            VALU8(DISPLAY_BUFF(2)) = r->node;
            VALU8(DISPLAY_BUFF(3)) = r->index;
            VALU8(DISPLAY_BUFF(4)) = (r->doCh >= 5 && r->doCh <= 9) ? (uint8_t)(r->doCh - 5) : 0;
            FillRuleIndexList(r->node);
            VALU8(DISPLAY_BUFF(8)) = rule;
            VALU8(DISPLAY_BUFF(9)) = r->node;
        }
    }
    return 0;
}


	// 下电参数菜单映射表 (与 itemFirstDownElectricParaMenu 一一对应)
static const ParaMapItem FirstDownElectricParaMap[] = {
	    // 缓冲区索引 | 数据类型   | 设置阶段特殊处理 | 刷新阶段特殊处理 | 自定义标签（SetParaId）
	    {0,          DATA_U8,    NULL,            NULL,            SET_CH1_DOWN_MODE},      // 下电模式 (U8类型)
	    {2,          DATA_U16,   NULL,            NULL,            SET_CH1_DOWN_VOLT},      // 下电电压 (U16类型)
	    {4,          DATA_U16,   NULL,            NULL,            SET_CH1_DOWN_TIME_DELAY},      // 下电时间 (U16类型)
	    {6,          DATA_U16,   NULL,            NULL,            SET_CH1_DOWN_RECOVER_V},      //  恢复电压 (U16类型)
	    {8,          DATA_U16,   NULL,            NULL,            SET_CH1_DOWN_ENERGY},      // 下电电量 (U16类型)
	    {10,         DATA_U16,   NULL,            NULL,            SET_CH1_DOWN_CAPACITY},      // 下电容量 (U16类型)
};

	// 数组长度宏定义
#define FirstDownElectricParaMap_LEN (sizeof(FirstDownElectricParaMap)/sizeof(ParaMapItem))

static const ParaMapItem SecondDownElectricParaMap[] = {
	    // 缓冲区索引 | 数据类型   | 设置阶段特殊处理 | 刷新阶段特殊处理 | 自定义标签（SetParaId）
	    {0,          DATA_U8,    NULL,            NULL,            SET_CH2_DOWN_MODE},      // 下电模式 (U8类型)
	    {2,          DATA_U16,   NULL,            NULL,            SET_CH2_DOWN_VOLT},      // 下电电压 (U16类型)
	    {4,          DATA_U16,   NULL,            NULL,            SET_CH2_DOWN_TIME_DELAY},      // 下电时间 (U16类型)
	    {6,          DATA_U16,   NULL,            NULL,            SET_CH2_DOWN_RECOVER_V},      //  恢复电压(U16类型)
	    {8,          DATA_U16,   NULL,            NULL,            SET_CH2_DOWN_ENERGY},      // 下电电量(U16类型)
	    {10,         DATA_U16,   NULL,            NULL,            SET_CH2_DOWN_CAPACITY},      // 下电容量(U16类型)
};

	// 数组长度宏定义
#define SecondDownElectricParaMap_LEN (sizeof(SecondDownElectricParaMap)/sizeof(ParaMapItem))

static const ParaMapItem ThirdDownElectricParaMap[] = {
	    {0,          DATA_U8,    NULL,            NULL,            SET_CH3_DOWN_MODE},
	    {2,          DATA_U16,   NULL,            NULL,            SET_CH3_DOWN_VOLT},
	    {4,          DATA_U16,   NULL,            NULL,            SET_CH3_DOWN_TIME_DELAY},
	    {6,          DATA_U16,   NULL,            NULL,            SET_CH3_DOWN_RECOVER_V},
	    {8,          DATA_U16,   NULL,            NULL,            SET_CH3_DOWN_ENERGY},
	    {10,         DATA_U16,   NULL,            NULL,            SET_CH3_DOWN_CAPACITY},
};
#define ThirdDownElectricParaMap_LEN (sizeof(ThirdDownElectricParaMap)/sizeof(ParaMapItem))

static const ParaMapItem FourthDownElectricParaMap[] = {
	    {0,          DATA_U8,    NULL,            NULL,            SET_CH4_DOWN_MODE},
	    {2,          DATA_U16,   NULL,            NULL,            SET_CH4_DOWN_VOLT},
	    {4,          DATA_U16,   NULL,            NULL,            SET_CH4_DOWN_TIME_DELAY},
	    {6,          DATA_U16,   NULL,            NULL,            SET_CH4_DOWN_RECOVER_V},
	    {8,          DATA_U16,   NULL,            NULL,            SET_CH4_DOWN_ENERGY},
	    {10,         DATA_U16,   NULL,            NULL,            SET_CH4_DOWN_CAPACITY},
};
#define FourthDownElectricParaMap_LEN (sizeof(FourthDownElectricParaMap)/sizeof(ParaMapItem))

static const ParaMapItem FifthDownElectricParaMap[] = {
	    {0,          DATA_U8,    NULL,            NULL,            SET_CH5_DOWN_MODE},
	    {2,          DATA_U16,   NULL,            NULL,            SET_CH5_DOWN_VOLT},
	    {4,          DATA_U16,   NULL,            NULL,            SET_CH5_DOWN_TIME_DELAY},
	    {6,          DATA_U16,   NULL,            NULL,            SET_CH5_DOWN_RECOVER_V},
	    {8,          DATA_U16,   NULL,            NULL,            SET_CH5_DOWN_ENERGY},
	    {10,         DATA_U16,   NULL,            NULL,            SET_CH5_DOWN_CAPACITY},
};
#define FifthDownElectricParaMap_LEN (sizeof(FifthDownElectricParaMap)/sizeof(ParaMapItem))



static void downelectric_para_set_callback(uint32_t custom_tag, void *pPara) {
	  
		   DoDownParaIdx para_id = (DoDownParaIdx)custom_tag; // 复用原 para_id 值
   
	   SetDoDownPara(para_id, pPara);
	
}

	// 适配下电系统的参数获取回调
static void *downelectric_para_get_callback(uint32_t custom_tag) {
	static uint32_t dat;
		  DoDownParaIdx para_id = (DoDownParaIdx)custom_tag; // 复用原 para_id 值
	
	 if(GetDoDownPara(para_id, dat,0)){
		 return &dat;
	 }
	 else
	 {
		   return NULL;
	 }
	 
   
}

	// 定义下电参数操作处理器（可复用）
static const ParaOperateHandler downelectric_para_handler = {
   downelectric_para_set_callback,
   downelectric_para_get_callback
};

uint8_t  SetFirstDownActive(Display *_display)
{
	   MenuActiveFun(_display, FirstDownElectricParaMap, FirstDownElectricParaMap_LEN, &downelectric_para_handler);
}

uint8_t  SetFirstSecondDownActive(Display *_display)
{
	   MenuActiveFun(_display, SecondDownElectricParaMap, SecondDownElectricParaMap_LEN, &downelectric_para_handler);
}

uint8_t SetThirdDownActive(Display *_display)
{
    MenuActiveFun(_display, ThirdDownElectricParaMap, ThirdDownElectricParaMap_LEN, &downelectric_para_handler);
    return 0;
}

uint8_t SetFourthDownActive(Display *_display)
{
    MenuActiveFun(_display, FourthDownElectricParaMap, FourthDownElectricParaMap_LEN, &downelectric_para_handler);
    return 0;
}

uint8_t SetFifthDownActive(Display *_display)
{
    MenuActiveFun(_display, FifthDownElectricParaMap, FifthDownElectricParaMap_LEN, &downelectric_para_handler);
    return 0;
}


// ==================== 扩展下电参数：定时/免责 解包/打包工具 ====================
// Flash 32位格式定义见 PowerDownManager.h 的 PackSchedule/UnpackSchedule (Single Source of Truth):
//   [enable:8bit][startMin:11bit][durationMin:11bit]
// 缓冲区5字节格式: [enable][startH][startM][durH][durM]

static uint8_t get_extern_group_base(DoDownParaIdx tag) {
    uint32_t base_tag;
    if      (tag >= SET_CH1_DOWN_TIMMING1 && tag <= SET_CH1_DOWN_DISCLAIMER2) base_tag = SET_CH1_DOWN_TIMMING1;
    else if (tag >= SET_CH2_DOWN_TIMMING1 && tag <= SET_CH2_DOWN_DISCLAIMER2) base_tag = SET_CH2_DOWN_TIMMING1;
    else if (tag >= SET_CH3_DOWN_TIMMING1 && tag <= SET_CH3_DOWN_DISCLAIMER2) base_tag = SET_CH3_DOWN_TIMMING1;
    else if (tag >= SET_CH4_DOWN_TIMMING1 && tag <= SET_CH4_DOWN_DISCLAIMER2) base_tag = SET_CH4_DOWN_TIMMING1;
    else                                                                      base_tag = SET_CH5_DOWN_TIMMING1;
    return (uint8_t)((tag - base_tag) * 5);
}

// 在 refresh 阶段保存 Display 指针，供 set_callback（无 _display 参数）使用
static Display *g_pd_extern = NULL;

// 刷新处理函数：从32位打包值中提取各字节 (统一经 UnpackSchedule)
static void refresh_extern_byte_en(Display *_display, const ParaMapItem *item, void *para_val) {
    g_pd_extern = _display;
    uint32_t val = *(uint32_t*)para_val;
    uint8_t en;
    UnpackSchedule(val, &en, NULL, NULL);
    VALU8(DISPLAY_BUFF(item->buff_idx)) = en;
}
static void refresh_extern_byte_sh(Display *_display, const ParaMapItem *item, void *para_val) {
    g_pd_extern = _display;
    uint32_t val = *(uint32_t*)para_val;
    uint16_t startMin;
    UnpackSchedule(val, NULL, &startMin, NULL);
    VALU8(DISPLAY_BUFF(item->buff_idx)) = (uint8_t)(startMin / 60);
}
static void refresh_extern_byte_sm(Display *_display, const ParaMapItem *item, void *para_val) {
    g_pd_extern = _display;
    uint32_t val = *(uint32_t*)para_val;
    uint16_t startMin;
    UnpackSchedule(val, NULL, &startMin, NULL);
    VALU8(DISPLAY_BUFF(item->buff_idx)) = (uint8_t)(startMin % 60);
}
static void refresh_extern_byte_dh(Display *_display, const ParaMapItem *item, void *para_val) {
    g_pd_extern = _display;
    uint32_t val = *(uint32_t*)para_val;
    uint16_t durMin;
    UnpackSchedule(val, NULL, NULL, &durMin);
    VALU8(DISPLAY_BUFF(item->buff_idx)) = (uint8_t)(durMin / 60);
}
static void refresh_extern_byte_dm(Display *_display, const ParaMapItem *item, void *para_val) {
    g_pd_extern = _display;
    uint32_t val = *(uint32_t*)para_val;
    uint16_t durMin;
    UnpackSchedule(val, NULL, NULL, &durMin);
    VALU8(DISPLAY_BUFF(item->buff_idx)) = (uint8_t)(durMin % 60);
}

// 扩展下电参数获取回调
static void *downelectric_extern_para_get_callback(uint32_t custom_tag) {
    static uint32_t dat;
    DoDownParaIdx para_id = (DoDownParaIdx)custom_tag;
    if (GetDoDownPara(para_id, dat, 0)) {
        return &dat;
    }
    return NULL;
}

// 扩展下电参数设置回调（从缓冲区读取5字节，打包写回Flash）
// 注意：ParaSetCallback 签名无 _display，通过 g_pd_extern（refresh_handler 保存）获取缓冲
static void downelectric_extern_para_set_callback(uint32_t custom_tag, void *pPara) {
    Display *_display = g_pd_extern;
    if (!_display) return;
    DoDownParaIdx para_id = (DoDownParaIdx)custom_tag;
    uint8_t base = get_extern_group_base(para_id);
    uint8_t tmp8[5];
    tmp8[0] = VALU8(DISPLAY_BUFF(base));
    tmp8[1] = VALU8(DISPLAY_BUFF(base + 1));
    tmp8[2] = VALU8(DISPLAY_BUFF(base + 2));
    tmp8[3] = VALU8(DISPLAY_BUFF(base + 3));
    tmp8[4] = VALU8(DISPLAY_BUFF(base + 4));
    SetDoDownPara(para_id, tmp8);
}

static const ParaOperateHandler downelectric_extern_para_handler = {
    downelectric_extern_para_set_callback,
    downelectric_extern_para_get_callback
};

// --- 各通道扩展下电 ParaMapItem 数组 (4组x5字段=20项) ---
// 布局: T1[buf0..4] T2[buf5..9] D1[buf10..14] D2[buf15..19]
// 每组: [en=0][startH=1][startM=2][durH=3][durM=4]

static const ParaMapItem FirstExternDownElectricParaMap[] = {
    {0,  DATA_U8, NULL, refresh_extern_byte_en, SET_CH1_DOWN_TIMMING1},
    {1,  DATA_U8, NULL, refresh_extern_byte_sh, SET_CH1_DOWN_TIMMING1},
    {2,  DATA_U8, NULL, refresh_extern_byte_sm, SET_CH1_DOWN_TIMMING1},
    {3,  DATA_U8, NULL, refresh_extern_byte_dh, SET_CH1_DOWN_TIMMING1},
    {4,  DATA_U8, NULL, refresh_extern_byte_dm, SET_CH1_DOWN_TIMMING1},
    {5,  DATA_U8, NULL, refresh_extern_byte_en, SET_CH1_DOWN_TIMMING2},
    {6,  DATA_U8, NULL, refresh_extern_byte_sh, SET_CH1_DOWN_TIMMING2},
    {7,  DATA_U8, NULL, refresh_extern_byte_sm, SET_CH1_DOWN_TIMMING2},
    {8,  DATA_U8, NULL, refresh_extern_byte_dh, SET_CH1_DOWN_TIMMING2},
    {9,  DATA_U8, NULL, refresh_extern_byte_dm, SET_CH1_DOWN_TIMMING2},
    {10, DATA_U8, NULL, refresh_extern_byte_en, SET_CH1_DOWN_DISCLAIMER1},
    {11, DATA_U8, NULL, refresh_extern_byte_sh, SET_CH1_DOWN_DISCLAIMER1},
    {12, DATA_U8, NULL, refresh_extern_byte_sm, SET_CH1_DOWN_DISCLAIMER1},
    {13, DATA_U8, NULL, refresh_extern_byte_dh, SET_CH1_DOWN_DISCLAIMER1},
    {14, DATA_U8, NULL, refresh_extern_byte_dm, SET_CH1_DOWN_DISCLAIMER1},
    {15, DATA_U8, NULL, refresh_extern_byte_en, SET_CH1_DOWN_DISCLAIMER2},
    {16, DATA_U8, NULL, refresh_extern_byte_sh, SET_CH1_DOWN_DISCLAIMER2},
    {17, DATA_U8, NULL, refresh_extern_byte_sm, SET_CH1_DOWN_DISCLAIMER2},
    {18, DATA_U8, NULL, refresh_extern_byte_dh, SET_CH1_DOWN_DISCLAIMER2},
    {19, DATA_U8, NULL, refresh_extern_byte_dm, SET_CH1_DOWN_DISCLAIMER2},
};
#define FirstExternDownElectricParaMap_LEN (sizeof(FirstExternDownElectricParaMap)/sizeof(ParaMapItem))

static const ParaMapItem SecondExternDownElectricParaMap[] = {
    {0,  DATA_U8, NULL, refresh_extern_byte_en, SET_CH2_DOWN_TIMMING1},
    {1,  DATA_U8, NULL, refresh_extern_byte_sh, SET_CH2_DOWN_TIMMING1},
    {2,  DATA_U8, NULL, refresh_extern_byte_sm, SET_CH2_DOWN_TIMMING1},
    {3,  DATA_U8, NULL, refresh_extern_byte_dh, SET_CH2_DOWN_TIMMING1},
    {4,  DATA_U8, NULL, refresh_extern_byte_dm, SET_CH2_DOWN_TIMMING1},
    {5,  DATA_U8, NULL, refresh_extern_byte_en, SET_CH2_DOWN_TIMMING2},
    {6,  DATA_U8, NULL, refresh_extern_byte_sh, SET_CH2_DOWN_TIMMING2},
    {7,  DATA_U8, NULL, refresh_extern_byte_sm, SET_CH2_DOWN_TIMMING2},
    {8,  DATA_U8, NULL, refresh_extern_byte_dh, SET_CH2_DOWN_TIMMING2},
    {9,  DATA_U8, NULL, refresh_extern_byte_dm, SET_CH2_DOWN_TIMMING2},
    {10, DATA_U8, NULL, refresh_extern_byte_en, SET_CH2_DOWN_DISCLAIMER1},
    {11, DATA_U8, NULL, refresh_extern_byte_sh, SET_CH2_DOWN_DISCLAIMER1},
    {12, DATA_U8, NULL, refresh_extern_byte_sm, SET_CH2_DOWN_DISCLAIMER1},
    {13, DATA_U8, NULL, refresh_extern_byte_dh, SET_CH2_DOWN_DISCLAIMER1},
    {14, DATA_U8, NULL, refresh_extern_byte_dm, SET_CH2_DOWN_DISCLAIMER1},
    {15, DATA_U8, NULL, refresh_extern_byte_en, SET_CH2_DOWN_DISCLAIMER2},
    {16, DATA_U8, NULL, refresh_extern_byte_sh, SET_CH2_DOWN_DISCLAIMER2},
    {17, DATA_U8, NULL, refresh_extern_byte_sm, SET_CH2_DOWN_DISCLAIMER2},
    {18, DATA_U8, NULL, refresh_extern_byte_dh, SET_CH2_DOWN_DISCLAIMER2},
    {19, DATA_U8, NULL, refresh_extern_byte_dm, SET_CH2_DOWN_DISCLAIMER2},
};
#define SecondExternDownElectricParaMap_LEN (sizeof(SecondExternDownElectricParaMap)/sizeof(ParaMapItem))

static const ParaMapItem ThirdExternDownElectricParaMap[] = {
    {0,  DATA_U8, NULL, refresh_extern_byte_en, SET_CH3_DOWN_TIMMING1},
    {1,  DATA_U8, NULL, refresh_extern_byte_sh, SET_CH3_DOWN_TIMMING1},
    {2,  DATA_U8, NULL, refresh_extern_byte_sm, SET_CH3_DOWN_TIMMING1},
    {3,  DATA_U8, NULL, refresh_extern_byte_dh, SET_CH3_DOWN_TIMMING1},
    {4,  DATA_U8, NULL, refresh_extern_byte_dm, SET_CH3_DOWN_TIMMING1},
    {5,  DATA_U8, NULL, refresh_extern_byte_en, SET_CH3_DOWN_TIMMING2},
    {6,  DATA_U8, NULL, refresh_extern_byte_sh, SET_CH3_DOWN_TIMMING2},
    {7,  DATA_U8, NULL, refresh_extern_byte_sm, SET_CH3_DOWN_TIMMING2},
    {8,  DATA_U8, NULL, refresh_extern_byte_dh, SET_CH3_DOWN_TIMMING2},
    {9,  DATA_U8, NULL, refresh_extern_byte_dm, SET_CH3_DOWN_TIMMING2},
    {10, DATA_U8, NULL, refresh_extern_byte_en, SET_CH3_DOWN_DISCLAIMER1},
    {11, DATA_U8, NULL, refresh_extern_byte_sh, SET_CH3_DOWN_DISCLAIMER1},
    {12, DATA_U8, NULL, refresh_extern_byte_sm, SET_CH3_DOWN_DISCLAIMER1},
    {13, DATA_U8, NULL, refresh_extern_byte_dh, SET_CH3_DOWN_DISCLAIMER1},
    {14, DATA_U8, NULL, refresh_extern_byte_dm, SET_CH3_DOWN_DISCLAIMER1},
    {15, DATA_U8, NULL, refresh_extern_byte_en, SET_CH3_DOWN_DISCLAIMER2},
    {16, DATA_U8, NULL, refresh_extern_byte_sh, SET_CH3_DOWN_DISCLAIMER2},
    {17, DATA_U8, NULL, refresh_extern_byte_sm, SET_CH3_DOWN_DISCLAIMER2},
    {18, DATA_U8, NULL, refresh_extern_byte_dh, SET_CH3_DOWN_DISCLAIMER2},
    {19, DATA_U8, NULL, refresh_extern_byte_dm, SET_CH3_DOWN_DISCLAIMER2},
};
#define ThirdExternDownElectricParaMap_LEN (sizeof(ThirdExternDownElectricParaMap)/sizeof(ParaMapItem))

static const ParaMapItem FourthExternDownElectricParaMap[] = {
    {0,  DATA_U8, NULL, refresh_extern_byte_en, SET_CH4_DOWN_TIMMING1},
    {1,  DATA_U8, NULL, refresh_extern_byte_sh, SET_CH4_DOWN_TIMMING1},
    {2,  DATA_U8, NULL, refresh_extern_byte_sm, SET_CH4_DOWN_TIMMING1},
    {3,  DATA_U8, NULL, refresh_extern_byte_dh, SET_CH4_DOWN_TIMMING1},
    {4,  DATA_U8, NULL, refresh_extern_byte_dm, SET_CH4_DOWN_TIMMING1},
    {5,  DATA_U8, NULL, refresh_extern_byte_en, SET_CH4_DOWN_TIMMING2},
    {6,  DATA_U8, NULL, refresh_extern_byte_sh, SET_CH4_DOWN_TIMMING2},
    {7,  DATA_U8, NULL, refresh_extern_byte_sm, SET_CH4_DOWN_TIMMING2},
    {8,  DATA_U8, NULL, refresh_extern_byte_dh, SET_CH4_DOWN_TIMMING2},
    {9,  DATA_U8, NULL, refresh_extern_byte_dm, SET_CH4_DOWN_TIMMING2},
    {10, DATA_U8, NULL, refresh_extern_byte_en, SET_CH4_DOWN_DISCLAIMER1},
    {11, DATA_U8, NULL, refresh_extern_byte_sh, SET_CH4_DOWN_DISCLAIMER1},
    {12, DATA_U8, NULL, refresh_extern_byte_sm, SET_CH4_DOWN_DISCLAIMER1},
    {13, DATA_U8, NULL, refresh_extern_byte_dh, SET_CH4_DOWN_DISCLAIMER1},
    {14, DATA_U8, NULL, refresh_extern_byte_dm, SET_CH4_DOWN_DISCLAIMER1},
    {15, DATA_U8, NULL, refresh_extern_byte_en, SET_CH4_DOWN_DISCLAIMER2},
    {16, DATA_U8, NULL, refresh_extern_byte_sh, SET_CH4_DOWN_DISCLAIMER2},
    {17, DATA_U8, NULL, refresh_extern_byte_sm, SET_CH4_DOWN_DISCLAIMER2},
    {18, DATA_U8, NULL, refresh_extern_byte_dh, SET_CH4_DOWN_DISCLAIMER2},
    {19, DATA_U8, NULL, refresh_extern_byte_dm, SET_CH4_DOWN_DISCLAIMER2},
};
#define FourthExternDownElectricParaMap_LEN (sizeof(FourthExternDownElectricParaMap)/sizeof(ParaMapItem))

static const ParaMapItem FifthExternDownElectricParaMap[] = {
    {0,  DATA_U8, NULL, refresh_extern_byte_en, SET_CH5_DOWN_TIMMING1},
    {1,  DATA_U8, NULL, refresh_extern_byte_sh, SET_CH5_DOWN_TIMMING1},
    {2,  DATA_U8, NULL, refresh_extern_byte_sm, SET_CH5_DOWN_TIMMING1},
    {3,  DATA_U8, NULL, refresh_extern_byte_dh, SET_CH5_DOWN_TIMMING1},
    {4,  DATA_U8, NULL, refresh_extern_byte_dm, SET_CH5_DOWN_TIMMING1},
    {5,  DATA_U8, NULL, refresh_extern_byte_en, SET_CH5_DOWN_TIMMING2},
    {6,  DATA_U8, NULL, refresh_extern_byte_sh, SET_CH5_DOWN_TIMMING2},
    {7,  DATA_U8, NULL, refresh_extern_byte_sm, SET_CH5_DOWN_TIMMING2},
    {8,  DATA_U8, NULL, refresh_extern_byte_dh, SET_CH5_DOWN_TIMMING2},
    {9,  DATA_U8, NULL, refresh_extern_byte_dm, SET_CH5_DOWN_TIMMING2},
    {10, DATA_U8, NULL, refresh_extern_byte_en, SET_CH5_DOWN_DISCLAIMER1},
    {11, DATA_U8, NULL, refresh_extern_byte_sh, SET_CH5_DOWN_DISCLAIMER1},
    {12, DATA_U8, NULL, refresh_extern_byte_sm, SET_CH5_DOWN_DISCLAIMER1},
    {13, DATA_U8, NULL, refresh_extern_byte_dh, SET_CH5_DOWN_DISCLAIMER1},
    {14, DATA_U8, NULL, refresh_extern_byte_dm, SET_CH5_DOWN_DISCLAIMER1},
    {15, DATA_U8, NULL, refresh_extern_byte_en, SET_CH5_DOWN_DISCLAIMER2},
    {16, DATA_U8, NULL, refresh_extern_byte_sh, SET_CH5_DOWN_DISCLAIMER2},
    {17, DATA_U8, NULL, refresh_extern_byte_sm, SET_CH5_DOWN_DISCLAIMER2},
    {18, DATA_U8, NULL, refresh_extern_byte_dh, SET_CH5_DOWN_DISCLAIMER2},
    {19, DATA_U8, NULL, refresh_extern_byte_dm, SET_CH5_DOWN_DISCLAIMER2},
};
#define FifthExternDownElectricParaMap_LEN (sizeof(FifthExternDownElectricParaMap)/sizeof(ParaMapItem))

uint8_t SetFirstExternDownActive(Display *_display)
{
    MenuActiveFun(_display, FirstExternDownElectricParaMap, FirstExternDownElectricParaMap_LEN, &downelectric_extern_para_handler);
    return 0;
}

uint8_t SetSecondExternDownActive(Display *_display)
{
    MenuActiveFun(_display, SecondExternDownElectricParaMap, SecondExternDownElectricParaMap_LEN, &downelectric_extern_para_handler);
    return 0;
}

uint8_t SetThirdExternDownActive(Display *_display)
{
    MenuActiveFun(_display, ThirdExternDownElectricParaMap, ThirdExternDownElectricParaMap_LEN, &downelectric_extern_para_handler);
    return 0;
}

uint8_t SetFourthExternDownActive(Display *_display)
{
    MenuActiveFun(_display, FourthExternDownElectricParaMap, FourthExternDownElectricParaMap_LEN, &downelectric_extern_para_handler);
    return 0;
}

uint8_t SetFifthExternDownActive(Display *_display)
{
    MenuActiveFun(_display, FifthExternDownElectricParaMap, FifthExternDownElectricParaMap_LEN, &downelectric_extern_para_handler);
    return 0;
}


uint8_t  Set4GActive(Display *_display)
{
	if(GetItemLine( _display,ADDR8( DISPLAY_BUFF(0) ) ) )//连接使能
	{
		tcpenable=DISPLAY_BUFF(0);
		parafat.setPara(NET_TCP_ENABLE, tcpenable, 0, 4);
		DISPLAY_ENTER_FLAG=0;
	}
	else if(GetItemLine( _display,ADDR8( DISPLAY_BUFF(1) ) ) )//4G型号
	{
		g4GModel = DISPLAY_BUFF(1);
		parafat.setPara(NET_4G_MODEL, g4GModel, 0, 4);
		DISPLAY_ENTER_FLAG=0;
	}
	else if(GetItemLine( _display,ADDR8( DISPLAY_BUFF(2) ) ) )//端口号
	{
		tcpport=VALU16(DISPLAY_BUFF(2));
		parafat.setPara(NET_TCP_PORT, tcpport, 1, 2);
		DISPLAY_ENTER_FLAG=0;
	}
	else if(GetItemLine( _display,ADDR8( DISPLAY_BUFF(5) ) ) )//IP
	{
		for(u8 i=0;i<4;i++)
		{
			tcpconfig[i]=DISPLAY_BUFF(5+i);
		}
		parafat.setPara(NET_TCP_IP, *(uint32_t*)tcpconfig, 0, 4);
		DISPLAY_ENTER_FLAG=0;
	}
	
	 if(!isEditStatus(_display))
	 {//非编辑状态时刷新数据
			 DISPLAY_BUFF(0) = tcpenable;	
			 DISPLAY_BUFF(1) = g4GModel;
			VALU16(DISPLAY_BUFF(2))=tcpport;
			VALU32(DISPLAY_BUFF(5))=*(u32*)&tcpconfig;
		 
		 
	 }	
	
}


// ==================== 本机网络设置（IP / 掩码 / 网关，ID 139~141）====================
// 交互与 4G 页一致：编辑态按 Enter 落盘，非编辑态每帧用运行变量刷新显示。
// 注意：IP 改动本次上电不会立即生效（W5500 寄存器已配置），断电重启后由
//       network::Init() -> setDefault() 采用新的 gIP/gMask/gGW 下发到芯片。
uint8_t SetNetSetActive(Display *_display)
{
    extern u8 gIP[4], gGW[4], gMask[4];   // 定义于 Drivers/BSP/NET/network.cpp

    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(0))))        // 本机 IP
    {
        for (uint8_t i = 0; i < 4; i++) gIP[i] = DISPLAY_BUFF(0 + i);
        parafat.setPara(NET_LOCAL_IP, *(uint32_t *)gIP, 0, 4);
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(4))))   // 子网掩码
    {
        for (uint8_t i = 0; i < 4; i++) gMask[i] = DISPLAY_BUFF(4 + i);
        parafat.setPara(NET_LOCAL_MASK, *(uint32_t *)gMask, 0, 4);
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(8))))   // 默认网关
    {
        for (uint8_t i = 0; i < 4; i++) gGW[i] = DISPLAY_BUFF(8 + i);
        parafat.setPara(NET_LOCAL_GW, *(uint32_t *)gGW, 0, 4);
        DISPLAY_ENTER_FLAG = 0;
    }

    if (!isEditStatus(_display))   // 非编辑态刷新（编辑期间不覆盖用户正在改的值）
    {
        for (uint8_t i = 0; i < 4; i++) {
            DISPLAY_BUFF(0 + i) = gIP[i];
            DISPLAY_BUFF(4 + i) = gMask[i];
            DISPLAY_BUFF(8 + i) = gGW[i];
        }
    }
    return 0;
}


// ==================== SNMP 账户设置（trap 目标 IP + 账户使能，ID 142~149）====================
// 账户下拉切换只改"当前编辑哪个账户"（g_snmp_acct_sel），不写 Flash；
// 在 Trap目标IP / 账户使能 行确认时才落盘，落盘对象为当前选中的账户。
uint8_t SetSnmpAcctActive(Display *_display)
{
    extern uint8_t g_snmp_acct_sel;   // 定义于 MenuItem.cpp

    static const uint8_t trap_id[4] = { SNMP_TRAP_IP1, SNMP_TRAP_IP2, SNMP_TRAP_IP3, SNMP_TRAP_IP4 };

    uint8_t aip[4];
    uint8_t ip[4];
    uint8_t en = 1;
    for (uint8_t i = 0; i < 4; i++) aip[i] = DISPLAY_BUFF(1 + i);
    uint8_t aen = (DISPLAY_BUFF(5) != 0) ? 1u : 0u;

    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(1))))        // Trap 目标 IP 确认
    {
        SnmpSetAcctConfig(g_snmp_acct_sel, aip, aen);
        parafat.setPara(trap_id[g_snmp_acct_sel], IP4(aip[0], aip[1], aip[2], aip[3]), 0, 4);
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(5))))   // 账户使能确认
    {
        /* 使能由 SnmpSetAcctConfig 内部写进打包参数 SNMP_USER_EN 的对应字节，
           并同步 users[i].enabled / trap_targets[i].enabled，此处无需再写。 */
        SnmpSetAcctConfig(g_snmp_acct_sel, aip, aen);
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(0))))   // 账户切换：仅记忆，不落盘
    {
        if (DISPLAY_BUFF(0) <= 3) g_snmp_acct_sel = DISPLAY_BUFF(0);
        DISPLAY_ENTER_FLAG = 0;
    }

    if (!isEditStatus(_display))   // 非编辑态刷新：跟随当前选中的账户
    {
        SnmpGetAcctConfig(g_snmp_acct_sel, ip, &en);
        DISPLAY_BUFF(0) = g_snmp_acct_sel;
        for (uint8_t i = 0; i < 4; i++) DISPLAY_BUFF(1 + i) = ip[i];
        DISPLAY_BUFF(5) = en;
    }
    return 0;
}


// ==================== N15：SNMP 账户密码页（12 字符固定）====================
// 界面与键位说明见 MenuItem.cpp 的 itemSnmpPwdMenu()。
// 本文件负责状态机：装载 → 改字符/换位 → 两遍输入 → 提交落盘。
#include "./MenuItem/MenuItemCore.h"     /* SNMP_PW_LEN / SNMP_PWD_CHARSET / SNMP_PWD_NCHARS */
#include "SnmpAcct.h"                    /* SnmpGet/SetAcctPwd 等（P2 收敛） */

char    g_snmp_pwd_buf[SNMP_PW_LEN + 1] = {0};   /* 当前编辑缓冲（12 字符 + NUL ✓）
                                                   ⭐ 这里存的是**字符本身**；菜单层用它做
                                                      "框架列表索引 ⇄ 字符"的双向同步 ✓ */
uint8_t g_snmp_pwd_stage = 0;                    /* 0=第一遍 1=待比对 2=已完成（不匹配由 s_mismatch 表达 ✓）*/
char    g_snmp_pwd_hint[26] = {0};               /* 页面第 2 行提示 ⭐ **每帧刷新内容** ✓
                                                     Item 里存的是本数组的**地址** ⇒ 改内容即改显示 ✓
                                                     ⚠️ 之前把提示写在 itemSnmpPwdMenu() 里 ✗，而它只在
                                                        进入页面时调一次 ⇒ 提示永远不更新 ✗ */
static char s_snmp_pwd_first[SNMP_PW_LEN + 1] = {0};   /* 第一遍的副本（用于两遍比对 ✓） */
static uint8_t s_mismatch     = 0;               /* 两遍不一致 ⇒ 提示"不匹配" ✓ */
static uint8_t s_blankErr     = 0;               /* 提交被"有空位"拦下 ⇒ 提示"有空位" ✓ */
static uint8_t s_forceRealign = 0;               /* 请求下一帧强制重新对齐索引 ✓ */

/* 字符 → 列表索引（不在字符集内则返回 0 = 空位 ✓ ⇒ 索引恒合法 ✓）
   ⚠️ **非 static**：菜单层（MenuItem.cpp）也要用它把"该位当前字符"预置成列表选中项 ✓ */
uint8_t snmpPwdCharIdx(uint8_t c)
{
    const char *p = strchr(SNMP_PWD_CHARSET, (int)c);
    return (p == NULL) ? SNMP_PWD_BLANK : (uint8_t)(p - SNMP_PWD_CHARSET);
}

/* 把整个缓冲清成"空位"（= 字符集第 0 项 "*" ✓）⇒ 页面 12 位全显示 * ✓ */
static void snmpPwdBufClear(void)
{
    for (uint8_t i = 0; i < SNMP_PW_LEN; i++) g_snmp_pwd_buf[i] = SNMP_PWD_CHARSET[SNMP_PWD_BLANK];
    g_snmp_pwd_buf[SNMP_PW_LEN] = 0;
}

/* ==================== 密码页"视图"数据 ====================
   ⭐ 照官方密码输入页（MenuItemCore.cpp 的 PassWordList / PassList ✓）：
      **一张字符表 + 每位一个索引** —— 索引指向 "*" 就显示 *，指向数字/字母就显示字符本身 ✓
   ⚠️ 曾用"当前位长表 + 其它位短表（只含 *）"✗ ⇒ 短表里没有真实字符 ⇒ 该位只能显示 * ✗ */
static uint8_t        s_pwdChar[SNMP_PWD_NCHARS][2];             /* 每个字符 2 字节：字符 + NUL */
static const uint8_t *s_pwdCharsetInner[SNMP_PWD_NCHARS + 1];    /* 内层：64 个选项（NULL 结尾）*/
static void          *s_pwdGroupsList[SNMP_PW_LEN];             /* 外层：12 个组（全指向同一张表）*/
uint8_t               g_snmp_pwd_sel[SNMP_PW_LEN];               /* 12 位索引（= st_pListPara ✓）*/
static uint8_t        s_pwdViewReady = 0;

/* 幂等初始化（MenuActive.cpp 每帧调；MenuItem.cpp 渲染时也调 ⇒ 谁先跑都安全 ✓） */
void snmpPwdViewInit(void)
{
    if (s_pwdViewReady) return;
    for (uint8_t i = 0; i < SNMP_PWD_NCHARS; i++) {
        s_pwdChar[i][0] = (uint8_t)SNMP_PWD_CHARSET[i];
        s_pwdChar[i][1] = 0;
        s_pwdCharsetInner[i] = s_pwdChar[i];
    }
    s_pwdCharsetInner[SNMP_PWD_NCHARS] = NULL;
    for (uint8_t i = 0; i < SNMP_PW_LEN; i++) {
        s_pwdGroupsList[i] = (void *)s_pwdCharsetInner;   /* ⭐ 12 位同一张表（照 PassList ✓）*/
        g_snmp_pwd_sel[i]  = SNMP_PWD_BLANK;              /* 未设置 = "*" ✓ */
    }
    s_pwdViewReady = 1;
}

void *snmpPwdGroupsGet(void) { snmpPwdViewInit(); return (void *)s_pwdGroupsList; }

uint8_t SetSnmpPwdActive(Display *_display)
{
    extern uint8_t g_snmp_acct_sel;   // 定义于 MenuItem.cpp（上一页选中的账户 0~3）

    static uint8_t s_loaded_acct = 0xFF;
    uint8_t acct = (g_snmp_acct_sel <= 3) ? g_snmp_acct_sel : 0;

    /* 进入本页 / 换账户 ⇒ **一律清空**（绝不显示原密码 ✗ 用户明确要求 ✓）
       —— 改密码只需"输两遍新密码" ✓
       ⚠️ 框架的列表索引由下面的每帧同步负责 ✓ 这里只清字符缓冲 + 请求重新对齐 ✓ */
    if (s_loaded_acct != acct) {
        s_loaded_acct      = acct;
        snmpPwdBufClear();                 /* 12 位全空位（"*"，不会被写入密码 ✓）*/
        g_snmp_pwd_stage   = 0;
        s_mismatch         = 0;
        s_blankErr         = 0;
        s_forceRealign     = 1;            /* 强制下一帧重新对齐索引 ✓ */
        DISPLAY_ENTER_FLAG = 0;
    }

    /* ── ⭐ 每帧：索引 ⇄ 字符 双向同步（必须在这里做 ✓ 本函数每帧调用）
       规则：① 正在编辑的那一位 ⇒ 索引 = 它当前字符的下标 ⇒ **显示真实内容** ✓
             ② 其余 11 位（以及非编辑态全部）⇒ 索引 = "*" ⇒ 显示 * ✓
       两条"必须"：
         • 位切换时**先把上一位字符存回 buf** —— 它的索引马上会被清 0，不存就丢字符 ✗
         • 位切换时把 st_keyEnter 归 0 —— 否则右移一次后卡在 1 ⇒ Enter 无法连按右移 ✗ */
    {
        static uint8_t s_lastSlot  = 0;
        static uint8_t s_lastStage = 0xFF;
        uint8_t slot = 0;

        snmpPwdViewInit();                       /* 幂等 ✓ */

        if (s_lastStage != g_snmp_pwd_stage || s_forceRealign) {   /* 装载/清空/已完成 ⇒ 重新对齐 */
            s_lastStage    = g_snmp_pwd_stage;
            s_lastSlot     = 0;
            s_forceRealign = 0;
        }

        if (_display->m_EnterStatus == 3) {      /* 编辑态 ⇒ 亮出当前位 */
            slot = _display->m_CoursLine.st_locate;
            if (slot > SNMP_PW_LEN) slot = 0;
        }

        if (slot != s_lastSlot) {                /* 位切换（含进出编辑态）*/
            if (s_lastSlot >= 1U && s_lastSlot <= SNMP_PW_LEN) {
                uint8_t k = g_snmp_pwd_sel[s_lastSlot - 1U];
                if (k < SNMP_PWD_NCHARS) {
                    g_snmp_pwd_buf[s_lastSlot - 1U] = (char)SNMP_PWD_CHARSET[k];
                }
            }
            if (slot >= 1U) {
                g_snmp_pwd_sel[slot - 1U] = snmpPwdCharIdx((uint8_t)g_snmp_pwd_buf[slot - 1U]);
            }
            _display->m_CoursLine.st_keyEnter = 0;
            s_lastSlot = slot;
        }

        for (uint8_t i = 0; i < SNMP_PW_LEN; i++) {
            if (slot != (uint8_t)(i + 1U)) g_snmp_pwd_sel[i] = SNMP_PWD_BLANK;   /* 遮挡 ✓ */
        }
    }

    /* ── ⭐ 每帧：刷新第 2 行提示（只改内容 ✓ Item 里存的是 g_snmp_pwd_hint 的地址 ⇒ 即改即显 ✓）*/
    {
        uint8_t nFilled = 0;
        for (uint8_t i = 0; i < SNMP_PW_LEN; i++) {
            if (g_snmp_pwd_buf[i] != SNMP_PWD_CHARSET[SNMP_PWD_BLANK]) nFilled++;
        }
        if (nFilled > 0)              s_mismatch = 0;   /* 已开始重输 ⇒ 撤掉"不匹配"提示，恢复操作提示 ✓ */
        if (nFilled == SNMP_PW_LEN)   s_blankErr = 0;   /* 12 位补齐 ⇒ 撤掉"有空位"提示 ✓ */

        {
            /* 中文串从 MenuItem.cpp（GBK）取 ✓ —— 本文件是 UTF-8，中文字面量会被编译器误读 ✗ */
            const char *t = snmpPwdHintText(g_snmp_pwd_stage, s_mismatch, s_blankErr);

            uint8_t k = 0;
            while (t[k] != 0 && k < sizeof(g_snmp_pwd_hint) - 1U) { g_snmp_pwd_hint[k] = t[k]; k++; }
            g_snmp_pwd_hint[k] = 0;
        }
    }

    /* ⭐ 提交信号 = 框架在"第 12 位再按 Enter"时置的 genterflag=1
          （display.cpp:2102 `st_locate > st_locateCount` ⇒ m_EnterStatus=0 + genterflag=1 ✓）
          —— 这就是"Enter 到最后一位保存所有字符" ✓ */
    if (DISPLAY_ENTER_FLAG == 1)
    {
        DISPLAY_ENTER_FLAG = 0;

        /* ① 空位拦截：任一位仍为 "*"（空位）⇒ 拒绝提交，且**不动 stage**（用户继续补即可 ✓）
              （防"漏改某位" ⇒ 密码与 NMS 侧对不上 ⇒ 账户锁死 ✓） */
        for (uint8_t i = 0; i < SNMP_PW_LEN; i++) {
            if (g_snmp_pwd_buf[i] == SNMP_PWD_CHARSET[SNMP_PWD_BLANK]) {
                s_blankErr = 1;                       /* 提示"有空位!请补齐12位" ✓ */
                return 0;
            }
        }

        if (g_snmp_pwd_stage == 1U) {
            /* 第二遍 ⇒ 比对 ✓ */
            s_mismatch = 0;
            if (memcmp(s_snmp_pwd_first, g_snmp_pwd_buf, SNMP_PW_LEN) == 0) {
                /* 两遍一致 ⇒ 提交：auth 与 priv **成对写入同值** ✓ + 重算 Ku 立即生效 ✓ */
                if (SnmpSetAcctPwd(acct, (const uint8_t *)g_snmp_pwd_buf,
                                        (const uint8_t *)g_snmp_pwd_buf) == 0)
                    g_snmp_pwd_stage = 2;             /* 提示"修改完成!同步改NMS" ✓ */
            } else {
                /* 不一致 ⇒ 提示"不匹配!请重新输入" + 清空重来（不给"部分写入"的机会 ✓） */
                s_mismatch       = 1;
                g_snmp_pwd_stage = 0;
                snmpPwdBufClear();
            }
        } else if (g_snmp_pwd_stage == 0U) {
            /* 第一遍 ⇒ 存底 + 清空，提示"请再输一次" ✓（防手误 = 防账户锁死 ✓） */
            memcpy(s_snmp_pwd_first, g_snmp_pwd_buf, SNMP_PW_LEN);
            g_snmp_pwd_stage = 1;
            s_mismatch       = 0;
            snmpPwdBufClear();                        /* ⇒ 页面 12 位全变 "*" ✓ */
        } else {
            /* stage 2（已完成）⇒ 再确认一次 = 重新开始一轮编辑 ✓ */
            g_snmp_pwd_stage = 0;
            s_mismatch       = 0;
            snmpPwdBufClear();
        }
    }

    return 0;
}


/* ==================== N16：v1/v2c 帐户设置（读/写团体字双行，明文单次输入）====================
   界面（MenuItem.cpp 的 itemSnmpCommMenu）：标题行 + "读：" + "写：" 两行 12 位明文 + 提示行。
   协议版本开关已上移至 SNMP设置主页（SetSnmpSetMenuActive）。
   2026-09-28 修订（需求变更）：
     ① 取消"默认团体字禁开启"闸门——协议版本选 v1/v2c 即启用（SnmpSetV1v2c 不再检查 179 位图）；
     ② 读/写两行**同屏明文**显示（不再用下拉切换、不再用 '*' 占位）；
     ③ 空位显示**空格**（SNMP_COMM_CHARSET[0] = 空字符）；首个空格 = 串尾，提交时转 '\0'；
        全部为空格（空串）拒绝提交。长度 1~12，即改即生效（无需重启）。
     ④ 单次输入直接提交（末位 Enter）；进入页面已有管理员权限门（curScreen 判定）。
   行判定：按框架 Item 的 st_pListPara 指针对号（m_pItem[m_head + m_coursItem]），
   不依赖行号硬编码。操作日志：落盘成功后逐段写 paraOpLog
  （SNMP_COMM_RO0..2 / RW0..2，OPLOG_NS_MAIN，名表见 paraSubNameTable 172~179）。 */
char    g_snmp_comm_ro[SNMP_PW_LEN + 1] = {0};    /* 读团体字编辑缓冲（明文；' '=空字符/串尾）*/
char    g_snmp_comm_rw[SNMP_PW_LEN + 1] = {0};    /* 写团体字编辑缓冲 */
uint8_t g_snmp_comm_sel_ro[SNMP_PW_LEN];          /* 读行 12 位索引（= st_pListPara）*/
uint8_t g_snmp_comm_sel_rw[SNMP_PW_LEN];          /* 写行 12 位索引 */
char    g_snmp_comm_hint[26] = {0};               /* 页面提示行（每帧刷新内容）*/
static uint8_t s_comm_done     = 0;               /* 提交成功 ⇒ 提示"修改完成"（下次编辑清除）*/
static uint8_t s_comm_blankErr = 0;               /* 空串被拒 */
static uint8_t s_comm_sameErr  = 0;               /* 读写团体字相同被拒 */
static uint8_t s_comm_failErr  = 0;               /* 落盘失败 */

static uint8_t        s_commChar[SNMP_COMM_NCHARS][2];          /* 每字符 2 字节：字符 + NUL */
static const uint8_t *s_commCharsetInner[SNMP_COMM_NCHARS + 1]; /* 内层：字符选项（NULL 结尾）*/
static void          *s_commGroupsRO[SNMP_PW_LEN];             /* 读行：12 个组（同一张表）*/
static void          *s_commGroupsRW[SNMP_PW_LEN];             /* 写行：12 个组 */
static uint8_t        s_commViewReady = 0;

/* 字符 → 列表索引（N16 专用字符集：空格 = 空字符；不在表内/'\0' → 空格位）*/
static uint8_t snmpCommCharIdx(uint8_t c)
{
    if (c == '\0') return SNMP_COMM_BLANK;
    const char *p = strchr(SNMP_COMM_CHARSET, (int)c);
    return (p == NULL) ? SNMP_COMM_BLANK : (uint8_t)(p - SNMP_COMM_CHARSET);
}

/* 进入页面装载（MenuItem.cpp 的 itemSnmpCommMenu 调用）：明文回显当前值 + 清状态 */
void snmpCommPageLoad(void)
{
    char ro[SNMP_PW_LEN + 1];
    char rw[SNMP_PW_LEN + 1];
    snmpCommViewInit();
    SnmpGetCommConfig(ro, rw, NULL);
    for (uint8_t i = 0; i < SNMP_PW_LEN; i++) {
        g_snmp_comm_ro[i] = (ro[i] == '\0') ? ' ' : ro[i];
        g_snmp_comm_rw[i] = (rw[i] == '\0') ? ' ' : rw[i];
    }
    s_comm_done = 0; s_comm_blankErr = 0; s_comm_sameErr = 0; s_comm_failErr = 0;
}

/* 幂等初始化（MenuActive.cpp 每帧调；MenuItem.cpp 渲染时也调 ⇒ 谁先跑都安全） */
void snmpCommViewInit(void)
{
    if (s_commViewReady) return;
    for (uint8_t i = 0; i < SNMP_COMM_NCHARS; i++) {
        s_commChar[i][0] = (uint8_t)SNMP_COMM_CHARSET[i];
        s_commChar[i][1] = 0;
        s_commCharsetInner[i] = s_commChar[i];
    }
    s_commCharsetInner[SNMP_COMM_NCHARS] = NULL;
    for (uint8_t i = 0; i < SNMP_PW_LEN; i++) {
        s_commGroupsRO[i] = (void *)s_commCharsetInner;
        s_commGroupsRW[i] = (void *)s_commCharsetInner;
        g_snmp_comm_sel_ro[i] = SNMP_COMM_BLANK;
        g_snmp_comm_sel_rw[i] = SNMP_COMM_BLANK;
    }
    s_commViewReady = 1;
}

void *snmpCommGroupsRoGet(void) { snmpCommViewInit(); return (void *)s_commGroupsRO; }
void *snmpCommGroupsRwGet(void) { snmpCommViewInit(); return (void *)s_commGroupsRW; }

/* 操作日志时间戳（分钟，自 G_TS_BASE_YEAR 基点；RTC 未设时返回 0）——照干接点页写法 */
static uint32_t SnmpOpLogTsMin(void)
{
    DateTimeStruct dt = {0};
    uint8_t week = 0, rtc_year = 0;
    uint32_t ts_min = 0, ts_sec = 0;

    rtc_get_time(&dt.hour, &dt.minute, &dt.second, 0);
    rtc_get_date(&rtc_year, &dt.month, &dt.day, &week);
    dt.year = rtc_year + 2000;
    if (DateTimeToSeconds_2000(&dt, &ts_sec)) {
        uint32_t offset = YearToOffset(G_TS_BASE_YEAR);
        if (ts_sec >= offset) ts_min = (ts_sec - offset) / 60;
    }
    return ts_min;
}

/* 提交一行团体字（isWrite: 0=读 1=写）：首个空格截断 → 校验 → 落盘 + 操作日志。
   返回 0 = 成功（s_comm_done 置位）；非 0 = 失败（错误提示已置位）。 */
static uint8_t snmpCommSubmitLine(uint8_t isWrite)
{
    const char *srcbuf = (isWrite != 0) ? g_snmp_comm_rw : g_snmp_comm_ro;

    /* 明文提交：首个 ' '（空字符）= 串尾，其后丢弃；'\0' 填充成 12 字节（1~12 字符） */
    char comm[SNMP_PW_LEN + 1];
    uint8_t len = 0;
    for (uint8_t i = 0; i < SNMP_PW_LEN; i++) {
        if (srcbuf[i] == ' ') break;
        comm[i] = srcbuf[i];
        len++;
    }
    for (uint8_t i = len; i < SNMP_PW_LEN; i++) comm[i] = '\0';
    comm[SNMP_PW_LEN] = 0;

    if (len == 0) {                          /* 全空格 = 空串 ⇒ 拒绝 */
        s_comm_blankErr = 1;
        return 1;
    }

    /* 提交前先取旧值（供操作日志逐段比对旧→新） */
    char roOld[SNMP_PW_LEN + 1];
    char rwOld[SNMP_PW_LEN + 1];
    SnmpGetCommConfig(roOld, rwOld, NULL);
    const char *oldStr = (isWrite != 0) ? rwOld : roOld;

    int r = SnmpSetCommField(isWrite, comm);
    if (r == 0) {
        /* 操作日志：逐段记录（仅记录发生变化的段；'\0' 填充段随内容一起记） */
        static const uint16_t comm_log_id[2][3] = {
            { SNMP_COMM_RO0, SNMP_COMM_RO1, SNMP_COMM_RO2 },
            { SNMP_COMM_RW0, SNMP_COMM_RW1, SNMP_COMM_RW2 },
        };
        uint32_t ts_min = SnmpOpLogTsMin();
        for (uint8_t seg = 0; seg < 3; seg++) {
            uint32_t ov = 0, nv = 0;
            for (uint8_t b = 0; b < 4; b++) {
                ov |= (uint32_t)(uint8_t)oldStr[seg * 4 + b] << (24 - b * 8);
                nv |= (uint32_t)(uint8_t)comm[seg * 4 + b] << (24 - b * 8);
            }
            if (ov != nv) {
                paraOpLog_Write(comm_log_id[isWrite][seg], ov, nv, ts_min, 0, 4, OPLOG_NS_MAIN);
            }
        }
        s_comm_sameErr = 0; s_comm_failErr = 0; s_comm_blankErr = 0;
        s_comm_done = 1;                     /* 提示"修改完成!立即生效" */
        return 0;
    } else if (r == -3) {
        s_comm_sameErr = 1;                  /* 读写团体字不能相同 */
    } else {
        s_comm_failErr = 1;                  /* 落盘失败 */
    }
    return 1;
}

uint8_t SetSnmpCommActive(Display *_display)
{
    /* ── 每帧：双行明文同步 + 串尾 Enter 提交检测。
       非编辑行：buf → sel（镜像显示真实字符）；
       编辑行：sel → buf（UP/DOWN 的修改即时入 buf，供提交与提示使用）。
       行判定按 Item 的 st_pListPara 指针对号，不依赖行号硬编码。 */
    {
        snmpCommViewInit();
        uint8_t editing = (_display->m_EnterStatus == 3) ? 1u : 0u;
        Item  *cur = &_display->m_pItem[_display->m_head + _display->m_coursItem];
        uint8_t onRo = (cur->st_pListPara == g_snmp_comm_sel_ro) ? 1u : 0u;
        uint8_t onRw = (cur->st_pListPara == g_snmp_comm_sel_rw) ? 1u : 0u;

        /* 串尾 Enter 提交：编辑态内光标右移一位 = 上一位被 Enter 确认；
           若上一位字符是空格（串尾）⇒ 立即提交该行并退出编辑态。
           （框架的 Enter 在编辑态只做右移，走到第 12 位越界才置 genterflag；
             此检测让"改到串尾即可提交"，不必走满 12 位。） */
        static uint8_t s_prevEdit = 0, s_prevOnRo = 0, s_prevOnRw = 0, s_prevLoc = 0;
        if (editing && s_prevEdit &&
            ((onRo && s_prevOnRo) || (onRw && s_prevOnRw)) &&
            (_display->m_CoursLine.st_locate == (uint8_t)(s_prevLoc + 1U)) &&
            (s_prevLoc >= 1U))
        {
            uint8_t isW = onRw;
            const char *b = isW ? g_snmp_comm_rw : g_snmp_comm_ro;
            if (b[s_prevLoc - 1U] == ' ') {
                uint8_t err = snmpCommSubmitLine(isW);
                if (err == 0) {              /* 成功 ⇒ 退出编辑态，回到明文显示 */
                    _display->m_EnterStatus = 0;
                    _display->m_CoursLine.st_keyEnter = 0;
                    _display->m_CoursLine.st_locate = 1;
                    editing = 0;
                }
                /* 失败（空串/相同/落盘失败）⇒ 保持编辑态，提示行显示原因 */
            }
        }
        s_prevEdit = editing;
        s_prevOnRo = onRo; s_prevOnRw = onRw;
        s_prevLoc  = editing ? _display->m_CoursLine.st_locate : 0;
        if (s_prevLoc > SNMP_PW_LEN) s_prevLoc = SNMP_PW_LEN;

        if (!editing) {
            for (uint8_t i = 0; i < SNMP_PW_LEN; i++) {
                g_snmp_comm_sel_ro[i] = snmpCommCharIdx((uint8_t)g_snmp_comm_ro[i]);
                g_snmp_comm_sel_rw[i] = snmpCommCharIdx((uint8_t)g_snmp_comm_rw[i]);
            }
        } else if (onRo) {
            for (uint8_t i = 0; i < SNMP_PW_LEN; i++) {
                g_snmp_comm_sel_rw[i] = snmpCommCharIdx((uint8_t)g_snmp_comm_rw[i]);
                g_snmp_comm_ro[i] = (char)SNMP_COMM_CHARSET[g_snmp_comm_sel_ro[i]];
            }
        } else if (onRw) {
            for (uint8_t i = 0; i < SNMP_PW_LEN; i++) {
                g_snmp_comm_sel_ro[i] = snmpCommCharIdx((uint8_t)g_snmp_comm_ro[i]);
                g_snmp_comm_rw[i] = (char)SNMP_COMM_CHARSET[g_snmp_comm_sel_rw[i]];
            }
        }

        if (editing) {                               /* 编辑中 ⇒ 撤上次提交的状态提示 */
            s_comm_done = 0; s_comm_blankErr = 0;
            s_comm_sameErr = 0; s_comm_failErr = 0;
        }
    }

    /* ── 每帧：刷新提示行（Item 里存的是 g_snmp_comm_hint 的地址 ⇒ 改内容即改显示）*/
    {
        const char *t = snmpCommHintText(s_comm_done, s_comm_sameErr, s_comm_failErr, s_comm_blankErr);
        uint8_t k = 0;
        while (t[k] != 0 && k < sizeof(g_snmp_comm_hint) - 1U) { g_snmp_comm_hint[k] = t[k]; k++; }
        g_snmp_comm_hint[k] = 0;
    }

    if (DISPLAY_ENTER_FLAG == 1)                     /* 读/写行：走满 12 位越界 = 提交该行 */
    {
        DISPLAY_ENTER_FLAG = 0;

        /* 判定提交的是哪一行：按 Item 的 st_pListPara 指针对号 */
        Item  *cur = &_display->m_pItem[_display->m_head + _display->m_coursItem];
        uint8_t isWrite = (cur->st_pListPara == g_snmp_comm_sel_rw) ? 1u : 0u;
        (void)snmpCommSubmitLine(isWrite);
    }

    return 0;
}

/* ==================== SNMP 设置主页（协议版本 + 子菜单入口）====================
   协议版本下拉：v3 = 仅 v3（enable_v1v2c=0）；v1/v2c = 同时启用 v1/v2c 兼容通道
   （v3 主通道恒开）。确认即写 SNMP_V1V2C_EN(172) 并记操作日志（状态变化才记）。 */
uint8_t SetSnmpSetMenuActive(Display *_display)
{
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(0))))          /* 协议版本确认 */
    {
        uint8_t want = (DISPLAY_BUFF(0) != 0) ? 1u : 0u;
        uint8_t old  = 0;
        SnmpGetCommConfig(NULL, NULL, &old);
        int r = SnmpSetV1v2c(want);
        if ((r == 0) && (want != old)) {
            paraOpLog_Write(SNMP_V1V2C_EN, (uint32_t)old, (uint32_t)want,
                            SnmpOpLogTsMin(), 0, 1, OPLOG_NS_MAIN);
        }
        DISPLAY_ENTER_FLAG = 0;
    }

    if (!isEditStatus(_display)) {                              /* 非编辑态回显实际状态 */
        uint8_t en = 0;
        SnmpGetCommConfig(NULL, NULL, &en);
        DISPLAY_BUFF(0) = en;                    /* 0=v3 1=v1/v2c */
    }

    return 0;
}

/* ==================== 蜂鸣器设置 ====================
   0=否(禁止告警蜂鸣) 1=是(允许告警蜂鸣)。确认即写 BUZZER_ENABLE(180) 并同步运行标志。 */
uint8_t SetBuzzerActive(Display *_display)
{
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(0))))          /* 告警蜂鸣确认 */
    {
        uint8_t want = (DISPLAY_BUFF(0) != 0) ? 1u : 0u;
        parafat.setPara(BUZZER_ENABLE, (uint32_t)want, 0, 1);
        gBuzzerEnable = want;
        DISPLAY_ENTER_FLAG = 0;
    }

    if (!isEditStatus(_display)) {                              /* 非编辑态回显实际状态 */
        DISPLAY_BUFF(0) = gBuzzerEnable ? 1 : 0;
    }

    return 0;
}


// ==================== 休眠参数设置 ====================
uint8_t  SetSleepActive(Display *_display)
{
	if(GetItemLine( _display, ADDR8( DISPLAY_BUFF(0) ) ) )// 休眠使能（ID69 Byte3, type=1/pos=0）
	{
		parafat.setPara(SLEEP_EN_MIN, (uint32_t)(DISPLAY_BUFF(0) ? 1u : 0u), 0, 1);
		DISPLAY_ENTER_FLAG=0;
	}
	else if(GetItemLine( _display, ADDR8( DISPLAY_BUFF(1) ) ) )// 最小保留模块数（ID69 Byte2, type=1/pos=1）
	{
		parafat.setPara(SLEEP_EN_MIN, (uint32_t)DISPLAY_BUFF(1), 1, 1);
		DISPLAY_ENTER_FLAG=0;
	}
	else if(GetItemLine( _display, ADDR8( DISPLAY_BUFF(2) ) ) )// 休眠带载率（ID67 高16, type=2/pos=0）
	{
		uint16_t v = VALU16(DISPLAY_BUFF(2));
		if (v > 1000) v = 1000;
		parafat.setPara(SLEEP_RATIO, (uint32_t)v, 0, 2);
		DISPLAY_ENTER_FLAG=0;
	}
	else if(GetItemLine( _display, ADDR8( DISPLAY_BUFF(4) ) ) )// 唤醒带载率（ID67 低16, type=2/pos=1）
	{
		uint16_t v = VALU16(DISPLAY_BUFF(4));
		if (v > 1000) v = 1000;
		parafat.setPara(SLEEP_RATIO, (uint32_t)v, 1, 2);
		DISPLAY_ENTER_FLAG=0;
	}
	else if(GetItemLine( _display, ADDR8( DISPLAY_BUFF(6) ) ) )// 轮换时间 分（ID68 高16, type=2/pos=0）
	{
		parafat.setPara(SLEEP_TIME, (uint32_t)VALU16(DISPLAY_BUFF(6)), 0, 2);
		DISPLAY_ENTER_FLAG=0;
	}
	else if(GetItemLine( _display, ADDR8( DISPLAY_BUFF(8) ) ) )// 放电唤醒时间 分（ID68 低16, type=2/pos=1）
	{
		parafat.setPara(SLEEP_TIME, (uint32_t)VALU16(DISPLAY_BUFF(8)), 1, 2);
		DISPLAY_ENTER_FLAG=0;
	}
	
	// 参数变更后同步到CanRuleLn实例
	pcanRuleln0->updateSleepParamsFromFlash();
	pcanRuleln1->updateSleepParamsFromFlash();
	
	if(!isEditStatus(_display))
	{//非编辑状态时刷新显示数据（按合并 ID 的位域取字段）
		uint32_t val;
		if (parafat.getPara(SLEEP_EN_MIN, &val) == GET_PARA_OK)
		{
			DISPLAY_BUFF(0) = (uint8_t)((val >> 24) & 0xFF);   // Byte3: 休眠使能
			DISPLAY_BUFF(1) = (uint8_t)((val >> 16) & 0xFF);   // Byte2: 最小保留模块数
		}
		if (parafat.getPara(SLEEP_RATIO, &val) == GET_PARA_OK)
		{
			VALU16(DISPLAY_BUFF(2)) = (uint16_t)((val >> 16) & 0xFFFF);  // 高16: 休眠带载率
			VALU16(DISPLAY_BUFF(4)) = (uint16_t)(val & 0xFFFF);          // 低16: 唤醒带载率
		}
		if (parafat.getPara(SLEEP_TIME, &val) == GET_PARA_OK)
		{
			VALU16(DISPLAY_BUFF(6)) = (uint16_t)((val >> 16) & 0xFFFF);  // 高16: 轮换时间(分)
			VALU16(DISPLAY_BUFF(8)) = (uint16_t)(val & 0xFFFF);          // 低16: 放电唤醒时间(分)
		}
	}
	
	return 0;
}


// ==================== 整流模块限流设置 ====================
uint8_t  SetModuleLimitActive(Display *_display)
{
	if(GetItemLine( _display, ADDR8( DISPLAY_BUFF(0) ) ) )// 模块负载率（ID71 Byte1, type=1/pos=2）
	{
		uint8_t factor = DISPLAY_BUFF(0);
		if (factor < 1)   factor = 1;
		if (factor > 150) factor = 150;
		parafat.setPara(MODULE_C_FAC_EFF, (uint32_t)factor, 2, 1);

		// 立即应用到所有整流模块
		pcanRuleln0->applyModuleLoadFactor();
		//pcanRuleln1->applyModuleLoadFactor();

		DISPLAY_ENTER_FLAG=0;
	}
	else if(GetItemLine( _display, ADDR8( DISPLAY_BUFF(1) ) ) )// 模块效率（ID71 Byte0, type=1/pos=3）
	{
		uint8_t eff = DISPLAY_BUFF(1);
		if (eff < 1)   eff = 1;
		if (eff > 100) eff = 100;
		parafat.setPara(MODULE_C_FAC_EFF, (uint32_t)eff, 3, 1);

		pcanRuleln0->applyPhasePowerLimit();
		//pcanRuleln1->applyPhasePowerLimit();

		DISPLAY_ENTER_FLAG=0;
	}
	else if(GetItemLine( _display, ADDR8( DISPLAY_BUFF(2) ) ) )// A相限功率（ID70 高16, type=2/pos=0）
	{
		uint16_t val = VALU16(DISPLAY_BUFF(2));
		if (val < 1) val = 1;
		parafat.setPara(MODULE_POWER_AB, (uint32_t)val, 0, 2);

		pcanRuleln0->applyPhasePowerLimit();
		//pcanRuleln1->applyPhasePowerLimit();

		DISPLAY_ENTER_FLAG = 0;
	}
	else if(GetItemLine( _display, ADDR8( DISPLAY_BUFF(4) ) ) )// B相限功率（ID70 低16, type=2/pos=1）
	{
		uint16_t val = VALU16(DISPLAY_BUFF(4));
		if (val < 1) val = 1;
		parafat.setPara(MODULE_POWER_AB, (uint32_t)val, 1, 2);

		pcanRuleln0->applyPhasePowerLimit();
		//pcanRuleln1->applyPhasePowerLimit();

		DISPLAY_ENTER_FLAG = 0;
	}
	else if(GetItemLine( _display, ADDR8( DISPLAY_BUFF(6) ) ) )// C相限功率（ID71 高16, type=2/pos=0）
	{
		uint16_t val = VALU16(DISPLAY_BUFF(6));
		if (val < 1) val = 1;
		parafat.setPara(MODULE_C_FAC_EFF, (uint32_t)val, 0, 2);

		pcanRuleln0->applyPhasePowerLimit();
		//pcanRuleln1->applyPhasePowerLimit();

		DISPLAY_ENTER_FLAG = 0;
	}

	if(!isEditStatus(_display))
	{//非编辑状态时刷新显示数据（按合并 ID 的位域取字段）
		uint32_t val;
		if (parafat.getPara(MODULE_C_FAC_EFF, &val) == GET_PARA_OK)
		{
			VALU16(DISPLAY_BUFF(6)) = (uint16_t)((val >> 16) & 0xFFFF);  // 高16: C相限功率
			DISPLAY_BUFF(0) = (uint8_t)((val >> 8) & 0xFF);              // Byte1: 模块负载率
			DISPLAY_BUFF(1) = (uint8_t)(val & 0xFF);                     // Byte0: 模块效率
		}
		if (parafat.getPara(MODULE_POWER_AB, &val) == GET_PARA_OK)
		{
			VALU16(DISPLAY_BUFF(2)) = (uint16_t)((val >> 16) & 0xFFFF);  // 高16: A相限功率
			VALU16(DISPLAY_BUFF(4)) = (uint16_t)(val & 0xFFFF);          // 低16: B相限功率
		}
	}
	
	return 0;
}

// ==================== 错峰用电参数设置 ====================
uint8_t SetPeakShavingActive(Display *_display)
{
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(0)))) // 错峰使能
    {
        gPeakShaving.SetEnable(DISPLAY_BUFF(0));
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(1)))) // 安全放电SOC
    {
        uint8_t v = DISPLAY_BUFF(1);
        if (v > 100) v = 100;
        gPeakShaving.SetSafeSoc(v);
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(2)))) // 安全放电电压
    {
        gPeakShaving.SetSafeVolt(VALU16(DISPLAY_BUFF(2)));
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(4)))) // 尖峰电价
    {
        gPeakShaving.SetPrice(0, VALU16(DISPLAY_BUFF(4)));
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(6)))) // 高峰电价
    {
        gPeakShaving.SetPrice(1, VALU16(DISPLAY_BUFF(6)));
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(8)))) // 平段电价
    {
        gPeakShaving.SetPrice(2, VALU16(DISPLAY_BUFF(8)));
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(10)))) // 低谷电价
    {
        gPeakShaving.SetPrice(3, VALU16(DISPLAY_BUFF(10)));
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(12)))) // 当前编辑表
    {
        uint8_t v = DISPLAY_BUFF(12);
        if (v > 4) v = 4;
        gPeakShaving.SetActiveSched(v);
        DISPLAY_ENTER_FLAG = 0;
    }

    if (!isEditStatus(_display))
    {//非编辑状态时刷新显示数据
        DISPLAY_BUFF(0) = gPeakShaving.GetEnable();
        DISPLAY_BUFF(1) = gPeakShaving.GetSafeSoc();
        VALU16(DISPLAY_BUFF(2)) = gPeakShaving.GetSafeVolt();
        VALU16(DISPLAY_BUFF(4)) = gPeakShaving.GetPrice(0);
        VALU16(DISPLAY_BUFF(6)) = gPeakShaving.GetPrice(1);
        VALU16(DISPLAY_BUFF(8)) = gPeakShaving.GetPrice(2);
        VALU16(DISPLAY_BUFF(10)) = gPeakShaving.GetPrice(3);
        DISPLAY_BUFF(12) = gPeakShaving.GetActiveSched();
    }
    return 0;
}

// ==================== 错峰时段表编辑 ====================
uint8_t SetPeakSlotActive(Display *_display)
{
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(0)))) // 编辑表
    {
        uint8_t v = DISPLAY_BUFF(0);
        if (v > 4) v = 4;
        gPeakShaving.SetActiveSched(v);
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLineNoEnter(_display, ADDR8(DISPLAY_BUFF(1)))) // 小时
    {
        uint8_t v = DISPLAY_BUFF(1);
        if (v > 23) v = 23;
        gPeakShaving.SetEditHour(v);
			
			  uint8_t sched = gPeakShaving.GetActiveSched();
        uint8_t hour  = gPeakShaving.GetEditHour();
        uint8_t q     = gPeakShaving.GetEditQuarter();
        DISPLAY_BUFF(0) = sched;
        //DISPLAY_BUFF(1) = hour;
        DISPLAY_BUFF(2) = q;
        uint8_t sub, act;
        gPeakShaving.GetSlot(sched, hour, q, &sub, &act);
        DISPLAY_BUFF(3) = sub;
        DISPLAY_BUFF(4) = act;
			
			
			
			
			
			
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(2)))) // 时段
    {
        uint8_t v = DISPLAY_BUFF(2);
        if (v > 3) v = 3;
        gPeakShaving.SetEditQuarter(v);
			
			  uint8_t sched = gPeakShaving.GetActiveSched();
        uint8_t hour  = gPeakShaving.GetEditHour();
        uint8_t q     = gPeakShaving.GetEditQuarter();
        DISPLAY_BUFF(0) = sched;
        DISPLAY_BUFF(1) = hour;
        //DISPLAY_BUFF(2) = q;
        uint8_t sub, act;
        gPeakShaving.GetSlot(sched, hour, q, &sub, &act);
        DISPLAY_BUFF(3) = sub;
        DISPLAY_BUFF(4) = act;
			
			
			
			
			
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(3)))) // 子状态（仅写当前15分钟段）
    {
        uint8_t sched = gPeakShaving.GetActiveSched();
        uint8_t hour  = gPeakShaving.GetEditHour();
        uint8_t q     = gPeakShaving.GetEditQuarter();
        uint8_t sub = DISPLAY_BUFF(3) & 0x03;
        uint8_t act = DISPLAY_BUFF(4) & 0x03;
        gPeakShaving.SetSlot(sched, hour, q, sub, act);
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(4)))) // 动作（仅写当前15分钟段）
    {
        uint8_t sched = gPeakShaving.GetActiveSched();
        uint8_t hour  = gPeakShaving.GetEditHour();
        uint8_t q     = gPeakShaving.GetEditQuarter();
        uint8_t sub = DISPLAY_BUFF(3) & 0x03;
        uint8_t act = DISPLAY_BUFF(4) & 0x03;
        gPeakShaving.SetSlot(sched, hour, q, sub, act);
        DISPLAY_ENTER_FLAG = 0;
    }

    if (!isEditStatus(_display))
    {//非编辑状态时刷新显示数据
        uint8_t sched = gPeakShaving.GetActiveSched();
        uint8_t hour  = gPeakShaving.GetEditHour();
        uint8_t q     = gPeakShaving.GetEditQuarter();
        DISPLAY_BUFF(0) = sched;
        DISPLAY_BUFF(1) = hour;
        DISPLAY_BUFF(2) = q;
        uint8_t sub, act;
        gPeakShaving.GetSlot(sched, hour, q, &sub, &act);
        DISPLAY_BUFF(3) = sub;
        DISPLAY_BUFF(4) = act;
    }
    return 0;
}

// ==================== 错峰日期段设置 ====================
uint8_t SetPeakDateActive(Display *_display)
{
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(0)))) // 表
    {
        uint8_t v = DISPLAY_BUFF(0);
        if (v > 4) v = 4;
        gPeakShaving.SetActiveSched(v);
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(1)))) // 起始月
    {
        uint8_t s = gPeakShaving.GetActiveSched();
        uint16_t st, en;
        gPeakShaving.GetDate(s, &st, &en);
        uint8_t mo = DISPLAY_BUFF(1); if (mo < 1) mo = 1; if (mo > 12) mo = 12;
        uint8_t da = DISPLAY_BUFF(2); if (da < 1) da = 1; if (da > 31) da = 31;
        gPeakShaving.SetDate(s, (uint16_t)((mo << 8) | da), en);
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(2)))) // 起始日
    {
        uint8_t s = gPeakShaving.GetActiveSched();
        uint16_t st, en;
        gPeakShaving.GetDate(s, &st, &en);
        uint8_t mo = DISPLAY_BUFF(1); if (mo < 1) mo = 1; if (mo > 12) mo = 12;
        uint8_t da = DISPLAY_BUFF(2); if (da < 1) da = 1; if (da > 31) da = 31;
        gPeakShaving.SetDate(s, (uint16_t)((mo << 8) | da), en);
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(3)))) // 结束月
    {
        uint8_t s = gPeakShaving.GetActiveSched();
        uint16_t st, en;
        gPeakShaving.GetDate(s, &st, &en);
        uint8_t mo = DISPLAY_BUFF(3); if (mo < 1) mo = 1; if (mo > 12) mo = 12;
        uint8_t da = DISPLAY_BUFF(4); if (da < 1) da = 1; if (da > 31) da = 31;
        gPeakShaving.SetDate(s, st, (uint16_t)((mo << 8) | da));
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(4)))) // 结束日
    {
        uint8_t s = gPeakShaving.GetActiveSched();
        uint16_t st, en;
        gPeakShaving.GetDate(s, &st, &en);
        uint8_t mo = DISPLAY_BUFF(3); if (mo < 1) mo = 1; if (mo > 12) mo = 12;
        uint8_t da = DISPLAY_BUFF(4); if (da < 1) da = 1; if (da > 31) da = 31;
        gPeakShaving.SetDate(s, st, (uint16_t)((mo << 8) | da));
        DISPLAY_ENTER_FLAG = 0;
    }

    if (!isEditStatus(_display))
    {//非编辑状态时刷新显示数据
        uint8_t s = gPeakShaving.GetActiveSched();
        uint16_t st, en;
        gPeakShaving.GetDate(s, &st, &en);
        DISPLAY_BUFF(0) = s;
        DISPLAY_BUFF(1) = (uint8_t)(st >> 8);
        DISPLAY_BUFF(2) = (uint8_t)(st & 0xFF);
        DISPLAY_BUFF(3) = (uint8_t)(en >> 8);
        DISPLAY_BUFF(4) = (uint8_t)(en & 0xFF);
    }
    return 0;
}

/* U盘导入 BIN 文件就绪检查
   说明：g_xxx_bin_present 原先只在 U 盘挂载时检测一次。若本次插盘后才用菜单导出 BIN
   文件，或挂载时的检测有误，该标志会一直是 0，则按"导入"后毫无反应（静默忽略）。
   这里在按下导入前按需重查一次文件，并同步标志；文件不存在时由调用者给出"失败"反馈。 */
static bool importBinReady(const char *path, volatile uint8_t *present)
{
    FILINFO fno;
    if (f_stat(path, &fno) != FR_OK) {
        *present = 0U;
        return false;
    }
    *present = 1U;
    return true;
}

// ==================== 错峰时段表导入（U盘 peak.bin） ====================
uint8_t SetPeakImportActive(Display *_display)
{
    if (_display == NULL) return 0;

    // Enter 确认（密码控制已由页面级 Auth 保护）
    // MODIFI_PARA 导致 ENTER 分两步（进入/退出编辑态），此处同时检测进入编辑态瞬间
    // 实现单次 ENTER 触发导入；完成后（OK/FAIL）按ENTER自动复位再导入，无需退出页面
    if ((IS_EDIT_STATUS && _display->m_coursItem == 3) || DISPLAY_ENTER_FLAG == 1) {
        if (!importBinReady("0:/peak.bin", &g_peak_bin_present)) {
            g_peak_import_state    = PEAK_IMPORT_FAIL;      // U盘无 peak.bin -> 可见反馈
            g_peak_import_failcode = PEAK_IMPORT_FAIL_NO_FILE;
        } else if (g_peak_import_state == PEAK_IMPORT_READY) {
            PeakFlashImport::Start(IMPORT_TYPE_PEAK);
        } else if (g_peak_import_state == PEAK_IMPORT_OK
                   || g_peak_import_state == PEAK_IMPORT_FAIL) {
            PeakFlashImport::Reset(IMPORT_TYPE_PEAK);
            PeakFlashImport::Start(IMPORT_TYPE_PEAK);
        }
        _display->m_EnterStatus = 0;
        DISPLAY_ENTER_FLAG = 0;
    }

    // 每帧推进状态机（分批烧写，更新进度）
    PeakFlashImport::Tick();

    // 刷新状态行、进度、有效记录数
    // BUFF(0)=状态(%l), BUFF(1-2)=进度(%d, uint16_t), BUFF(3-4)=有效数(%d, uint16_t)
    DISPLAY_BUFF(0) = g_peak_import_state;
    uint16_t pct = (g_peak_import_total > 0)
        ? (uint16_t)((g_peak_import_progress * 100ULL) / g_peak_import_total) : 0;
    *(uint16_t*)ADDR8(DISPLAY_BUFF(1)) = pct;
    *(uint16_t*)ADDR8(DISPLAY_BUFF(3)) = (uint16_t)g_peak_import_valid;

    return 0;
}

// ==================== 恢复默认值（擦除所有参数域） ====================
// 供菜单页显示：0=就绪 1=擦除完成(待重启) 2=失败
volatile uint8_t g_restore_default_state = 0;

uint8_t SetRestoreDefaultActive(Display *_display)
{
    extern ParaFat parafatPeak;   // 错峰参数实例（InitAllFunAndPara.cpp 定义）
    extern uint8_t g_auth_level;  // parafatPdu 已在本文件上方 extern

    // 交互与"记录清除"完全一致：确认页"是/否"列表默认"否"，选"是"按 Enter 才执行
    if (DISPLAY_ENTER_FLAG == 1) {
        if (g_auth_level != AUTH_ADMIN) {
            // 权限不足：给出可见反馈（原先静默 return 会表现为"按键无反应"），
            // 并且不能提前 return —— 否则跳过下面的 DISPLAY_ENTER_FLAG = 0。
            g_restore_default_state = 3u;   // 3 = 需管理员权限
            DISPLAY_BUFF(1) = 0;
        } else {
            // 三个参数域各占 1 个 Flash 页，逐个擦除：
            //   0x08080000 主参数 parafat / 0x08081000 错峰 parafatPeak / 0x08082000 配电 parafatPdu
            // 擦除只清 Flash；RAM 仍是旧值，故必须断电重启，重启后由注册默认值重建。
            int8_t r1 = parafat.ErasePara();
            int8_t r2 = parafatPeak.ErasePara();
            int8_t r3 = parafatPdu.ErasePara();

            g_restore_default_state = ((r1 == FLASH_OK) && (r2 == FLASH_OK) && (r3 == FLASH_OK)) ? 1u : 2u;
            DISPLAY_BUFF(1) = 0;   // 复位"是/否"为"否"
            _display->m_EnterStatus = 0;   // 执行后退出编辑态（与参数导入一致）
        }
    }

    // 关键：本页显示内容只在"进入页面"时构造一次（loadingScreen），
    // 因此状态行必须由本函数每帧刷新，否则擦完仍显示"就绪"（本缺陷的表现）。
    DISPLAY_BUFF(0) = g_restore_default_state;

    DISPLAY_ENTER_FLAG = 0;
    return 0;
}

// ==================== Parafat参数U盘导入 ====================
uint8_t SetParafatImportActive(Display *_display)
{
    if (_display == NULL) return 0;

    // Enter 确认触发导入（与 Peak 导入一致的交互逻辑）
    if ((IS_EDIT_STATUS && _display->m_coursItem == 3) || DISPLAY_ENTER_FLAG == 1) {
        if (!importBinReady("0:/parafat.bin", &g_parafat_bin_present)) {
            g_pf_import_state    = PEAK_IMPORT_FAIL;         // U盘无 parafat.bin -> 可见反馈
            g_pf_import_failcode = PEAK_IMPORT_FAIL_NO_FILE;
        } else if (g_pf_import_state == PEAK_IMPORT_READY) {
            PeakFlashImport::Start(IMPORT_TYPE_PARAFAT);
        } else if (g_pf_import_state == PEAK_IMPORT_OK
                   || g_pf_import_state == PEAK_IMPORT_OK_RESTART
                   || g_pf_import_state == PEAK_IMPORT_FAIL) {
            PeakFlashImport::Reset(IMPORT_TYPE_PARAFAT);
            PeakFlashImport::Start(IMPORT_TYPE_PARAFAT);
        }
        _display->m_EnterStatus = 0;
        DISPLAY_ENTER_FLAG = 0;
    }

    // 每帧推进状态机（分批烧写）
    PeakFlashImport::Tick();

    // 刷新显示：与 Peak 完全一致
    // BUFF(0)=状态(%l), BUFF(1-2)=进度(%d 百分比), BUFF(3-4)=有效数(%d 条数)
    DISPLAY_BUFF(0) = g_pf_import_state;
    uint16_t pct = (g_pf_import_total > 0)
        ? (uint16_t)((g_pf_import_progress * 100ULL) / g_pf_import_total) : 0;
    *(uint16_t*)ADDR8(DISPLAY_BUFF(1)) = pct;
    *(uint16_t*)ADDR8(DISPLAY_BUFF(3)) = (uint16_t)g_pf_import_valid;

    return 0;
}

// ==================== 配电单元参数U盘导入 ====================
uint8_t SetPduImportActive(Display *_display)
{
    if (_display == NULL) return 0;

    // Enter 确认触发导入（与 Parafat / Peak 导入完全一致的交互逻辑）
    if ((IS_EDIT_STATUS && _display->m_coursItem == 3) || DISPLAY_ENTER_FLAG == 1) {
        if (!importBinReady("0:/pdu.bin", &g_pdu_bin_present)) {
            g_pdu_import_state    = PEAK_IMPORT_FAIL;        // U盘无 pdu.bin -> 可见反馈
            g_pdu_import_failcode = PEAK_IMPORT_FAIL_NO_FILE;
        } else if (g_pdu_import_state == PEAK_IMPORT_READY) {
            PeakFlashImport::Start(IMPORT_TYPE_PDU);
        } else if (g_pdu_import_state == PEAK_IMPORT_OK
                   || g_pdu_import_state == PEAK_IMPORT_FAIL) {
            PeakFlashImport::Reset(IMPORT_TYPE_PDU);
            PeakFlashImport::Start(IMPORT_TYPE_PDU);
        }
        _display->m_EnterStatus = 0;
        DISPLAY_ENTER_FLAG = 0;
    }

    // 每帧推进状态机（分批烧写）
    PeakFlashImport::Tick();

    // 刷新显示：与 Parafat 导入一致
    // BUFF(0)=状态(%l), BUFF(1-2)=进度(%d 百分比), BUFF(3-4)=有效数(%d 条数)
    DISPLAY_BUFF(0) = g_pdu_import_state;
    uint16_t pct = (g_pdu_import_total > 0)
        ? (uint16_t)((g_pdu_import_progress * 100ULL) / g_pdu_import_total) : 0;
    *(uint16_t*)ADDR8(DISPLAY_BUFF(1)) = pct;
    *(uint16_t*)ADDR8(DISPLAY_BUFF(3)) = (uint16_t)g_pdu_import_valid;

    return 0;
}

// ==================== U盘升级（GD32F470.bin + sha256.bin） ====================
uint8_t UsbUpgradeActiv(Display *_display)
{
    if (_display == NULL) return 0;

    // Enter 路由：每次 Enter 都消费 genterflag，按行号区分，避免标志泄漏到其它行
    // 行0=类型选择(应用/字库，由列表控件自身处理，无需动作)
    // 行3=升级按钮：触发升级（BUFF(5)=0 应用 / 1 字库）
   // if (DISPLAY_ENTER_FLAG == 1) {
//      if (_display->m_coursItem == 3) {
//					 if (DISPLAY_ENTER_FLAG == 1) {
//            UsbUpgradeState st = UsbUpgrade::GetState();
//            if (st == USB_UPG_IDLE || st == USB_UPG_OK || st == USB_UPG_FAIL
//                    || st == USB_UPG_FONT_OK) {
//                UsbUpgrade::Reset();
//                UsbUpgrade::Start((uint8_t)DISPLAY_BUFF(5));
//            }
//					 DISPLAY_ENTER_FLAG = 0;   // 必须消费，防止行0的 Enter 泄漏到行3
//        }
//      }
	     if( GetItemLine(_display, ADDR8( DISPLAY_BUFF(5)))){
				        DISPLAY_ENTER_FLAG = 0; 
			 }
	     else if( GetItemLine(_display, ADDR8( DISPLAY_BUFF(4))))
			 {
				 DISPLAY_ENTER_FLAG = 0;
				 UsbUpgradeState st = UsbUpgrade::GetState();
            if (st == USB_UPG_IDLE || st == USB_UPG_OK || st == USB_UPG_FAIL
                    || st == USB_UPG_FONT_OK) {
                UsbUpgrade::Reset();
                UsbUpgrade::Start((uint8_t)DISPLAY_BUFF(5));
            }
			 }
	
	
	
	
    if (!isEditStatus(_display)){
				// 每帧推进状态机（分块烧写 + 校验）
				UsbUpgrade::Tick();

		// 刷新显示：BUFF(0)=状态(%l), BUFF(1-2)=进度(%d 百分比)
			// BUFF(5) 保留为类型选择（0=应用 / 1=字库），字库模式状态表偏移 +11
			DISPLAY_BUFF(0) = (uint8_t)UsbUpgrade::GetState() + (DISPLAY_BUFF(5) == 1 ? 11u : 0u);
				uint16_t pct = UsbUpgrade::GetProgress();
				*(uint16_t*)ADDR8(DISPLAY_BUFF(1)) = pct;
		}

    return 0;
}

// ==================== 统一 BIN 导入状态机（Peak + Parafat 共用） ====================
// Peak 全局状态（供显示任务读取）
volatile uint8_t  g_peak_import_state    = PEAK_IMPORT_READY;
volatile uint8_t  g_peak_import_failcode = 0;
volatile uint32_t g_peak_import_progress = 0;
volatile uint32_t g_peak_import_total    = 0;
volatile uint32_t g_peak_import_valid    = 0;

// Parafat 全局状态
volatile uint8_t  g_pf_import_state    = PEAK_IMPORT_READY;
volatile uint8_t  g_pf_import_failcode = 0;
volatile uint32_t g_pf_import_progress = 0;
volatile uint32_t g_pf_import_total    = 0;
volatile uint32_t g_pf_import_valid    = 0;

// ---- 内部状态机（Peak 和 Parafat 共用） ----
static uint32_t s_import_buf[PEAK_IMPORT_MAX_WORDS];  // 共用的唯一 4KB 缓冲区
static uint8_t  s_importType   = 0;   // IMPORT_TYPE_PEAK 或 IMPORT_TYPE_PARAFAT
static uint32_t s_importPage   = 0;   // Flash 目标页地址
static uint32_t s_importMagic  = 0;   // BIN 魔数
static uint8_t  s_phase        = 0;   // 0=idle 1=program 2=reload
static uint32_t s_scanOff      = 0;   // s_import_buf 中当前扫描偏移(字节)
static uint32_t s_flashPos     = 0;   // Flash 当前写入位置(word序号)
static uint32_t s_validWritten = 0;   // 已写入有效记录数
static uint32_t s_totalValid   = 0;   // 预扫得到的总有效记录数
static bool     s_active       = false;

// CRC8 计算 (poly=0x07)
static uint8_t calcCrc8(const uint8_t *data, uint32_t len)
{
    uint8_t crc = 0u;
    for (uint32_t i = 0u; i < len; i++) {
        crc ^= data[i];
        for (uint32_t k = 0u; k < 8u; k++) {
            crc = (crc & 0x80u) ? (uint8_t)((crc << 1u) ^ 0x07u) : (uint8_t)(crc << 1u);
        }
    }
    return crc;
}

void PeakFlashImport::Reset(uint8_t type)
{
    if (type == IMPORT_TYPE_PARAFAT) {
        g_pf_import_state    = PEAK_IMPORT_READY;
        g_pf_import_failcode = 0;
        g_pf_import_progress = 0;
        g_pf_import_total    = 0;
        g_pf_import_valid    = 0;
    } else if (type == IMPORT_TYPE_PDU) {
        g_pdu_import_state    = PEAK_IMPORT_READY;
        g_pdu_import_failcode = 0;
        g_pdu_import_progress = 0;
        g_pdu_import_total    = 0;
        g_pdu_import_valid    = 0;
    } else {
        g_peak_import_state    = PEAK_IMPORT_READY;
        g_peak_import_failcode = 0;
        g_peak_import_progress = 0;
        g_peak_import_total    = 0;
        g_peak_import_valid    = 0;
    }
    s_phase        = 0;
    s_scanOff      = 0;
    s_flashPos     = 0;
    s_validWritten = 0;
    s_totalValid   = 0;
    s_active       = false;
}

static void setImportFail(uint8_t code)
{
    if (s_importType == IMPORT_TYPE_PARAFAT) {
        g_pf_import_state    = PEAK_IMPORT_FAIL;
        g_pf_import_failcode = code;
    } else if (s_importType == IMPORT_TYPE_PDU) {
        g_pdu_import_state    = PEAK_IMPORT_FAIL;
        g_pdu_import_failcode = code;
    } else {
        g_peak_import_state    = PEAK_IMPORT_FAIL;
        g_peak_import_failcode = code;
    }
    s_active = false;
}

static void setImportProgress(void)
{
    if (s_importType == IMPORT_TYPE_PARAFAT) {
        g_pf_import_progress = s_validWritten;
        g_pf_import_total    = s_totalValid;
        g_pf_import_valid    = s_validWritten;
    } else if (s_importType == IMPORT_TYPE_PDU) {
        g_pdu_import_progress = s_validWritten;
        g_pdu_import_total    = s_totalValid;
        g_pdu_import_valid    = s_validWritten;
    } else {
        g_peak_import_progress = s_validWritten;
        g_peak_import_total    = s_totalValid;
        g_peak_import_valid    = s_validWritten;
    }
}

void PeakFlashImport::Start(uint8_t type)
{
    if (s_active) return;
    s_active = true;
    s_importType = type;

    // 根据类型确定参数
    const char *fname;
    uint32_t    magic;
    uint32_t    page;
    const char *bak_prefix;
    if (type == IMPORT_TYPE_PARAFAT) {
        fname       = "0:/parafat.bin";
        magic       = PARAFAT_BIN_MAGIC;
        page        = PARAFAT_IMPORT_PAGE;
        bak_prefix  = "0:/parafat_bak_";
        g_pf_import_state    = PEAK_IMPORT_RUNNING;
        g_pf_import_failcode = 0;
        g_pf_import_progress = 0;
        g_pf_import_total    = 0;
        g_pf_import_valid    = 0;
    } else if (type == IMPORT_TYPE_PDU) {
        fname       = "0:/pdu.bin";
        magic       = PDU_BIN_MAGIC;
        page        = PDU_IMPORT_PAGE;
        bak_prefix  = "0:/pdu_bak_";
        g_pdu_import_state    = PEAK_IMPORT_RUNNING;
        g_pdu_import_failcode = 0;
        g_pdu_import_progress = 0;
        g_pdu_import_total    = 0;
        g_pdu_import_valid    = 0;
    } else {
        fname       = "0:/peak.bin";
        magic       = PEAK_BIN_MAGIC;
        page        = PEAK_IMPORT_PAGE;
        bak_prefix  = "0:/peak_bak_";
        g_peak_import_state    = PEAK_IMPORT_RUNNING;
        g_peak_import_failcode = 0;
        g_peak_import_progress = 0;
        g_peak_import_total    = 0;
        g_peak_import_valid    = 0;
    }
    s_importMagic = magic;
    s_importPage  = page;
    s_phase       = 0;
    s_scanOff     = 0;
    s_flashPos    = 0;
    s_validWritten = 0;
    s_totalValid  = 0;

    // 1) 打开 U盘 BIN 文件
    FIL fp;
    FRESULT res = f_open(&fp, fname, FA_READ);
    if (res != FR_OK) { setImportFail(PEAK_IMPORT_FAIL_NO_FILE); return; }

    // 2) 大小校验
    if (f_size(&fp) != 4096) { f_close(&fp); setImportFail(PEAK_IMPORT_FAIL_SIZE); return; }

    // 3) 读取整页到共用 buffer
    UINT br = 0;
    res = f_read(&fp, s_import_buf, 4096, &br);
    f_close(&fp);
    if (res != FR_OK || br != 4096) { setImportFail(PEAK_IMPORT_FAIL_SIZE); return; }

    // 4) 魔数校验
    if (s_import_buf[0] != magic) { setImportFail(PEAK_IMPORT_FAIL_MAGIC); return; }

    // 5) 预扫：统计有效记录数（用于进度显示）
    {
        const uint8_t *raw = (const uint8_t *)s_import_buf;
        for (uint32_t off = 8u; off < 4096u; off += 8u) {
            if (raw[off] == 0xFFu) break;
            if (raw[off + 7u] != 0xFFu) continue;
            uint8_t crc = calcCrc8(&raw[off], 6u);
            if (crc != raw[off + 6u]) continue;
            s_totalValid++;
        }
    }
    if (s_totalValid == 0u) { setImportFail(PEAK_IMPORT_FAIL_MAGIC); return; }

    // 6) 备份当前 Flash 页到 U盘（best-effort）
    {
        static uint8_t flashCopy[4096];
        memcpy(flashCopy, (const void *)page, 4096);
        uint8_t yy=0, mo=0, da=0, wk=0, hh=0, mm=0, ss=0, ap=0;
        rtc_get_date(&yy, &mo, &da, &wk);
        rtc_get_time(&hh, &mm, &ss, &ap);
        char bakName[48];
        snprintf(bakName, sizeof(bakName),
                 "%s%04u%02u%02u_%02u%02u.bin", bak_prefix,
                 (unsigned)(2000u + yy), (unsigned)mo, (unsigned)da,
                 (unsigned)hh, (unsigned)mm);
        FIL bakFp;
        if (FR_OK == f_open(&bakFp, bakName, FA_WRITE | FA_CREATE_ALWAYS)) {
            UINT bw = 0;
            f_write(&bakFp, flashCopy, 4096, &bw);
            f_close(&bakFp);
        }
    }

    // 7) 擦除 Flash 页 + 写 Header
    uint32_t erase_cnt = s_import_buf[1] + 1u;  // 累加擦除次数
    fmc_unlock();
    fmc_flag_clear(FMC_FLAG_END | FMC_FLAG_OPERR | FMC_FLAG_WPERR
                   | FMC_FLAG_PGMERR | FMC_FLAG_PGSERR);
    if (FMC_READY != fmc_page_erase(page)) {
        fmc_lock();
        setImportFail(PEAK_IMPORT_FAIL_ERASE);
        return;
    }
    // 写 Header：magic + erase_cnt
    if (FMC_READY != fmc_word_program(page + 0u, magic)
     || FMC_READY != fmc_word_program(page + 4u, erase_cnt)) {
        fmc_lock();
        setImportFail(PEAK_IMPORT_FAIL_ERASE);
        return;
    }

    // 8) 进入 Tick 阶段：从 record 区域开始扫描
    s_phase    = 1;
    s_scanOff  = 8u;
    s_flashPos = 2u;  // Header 占 2 words
    setImportProgress();
}

void PeakFlashImport::Tick(void)
{
    if (!s_active) return;

    if (s_phase == 1) {
        const uint8_t *raw = (const uint8_t *)s_import_buf;
        uint32_t batch = 0u;
        // 每帧最多处理 32 条记录（校验+烧写 2 words 每条）
        for (; batch < 32u && s_scanOff < 4096u; batch++) {
            if (raw[s_scanOff] == 0xFFu) break;          // 空记录→停止
            if (raw[s_scanOff + 7u] != 0xFFu) {           // 无效标记→跳过
                s_scanOff += 8u;
                continue;
            }
            uint8_t crc = calcCrc8(&raw[s_scanOff], 6u);
            if (crc != raw[s_scanOff + 6u]) {             // CRC 不匹配→跳过
                s_scanOff += 8u;
                continue;
            }
            // 有效记录：烧写 2 words
            uint32_t w0 = *(const uint32_t *)(&raw[s_scanOff]);
            uint32_t w1 = *(const uint32_t *)(&raw[s_scanOff + 4u]);
            if (FMC_READY != fmc_word_program(s_importPage + s_flashPos * 4u, w0)
             || FMC_READY != fmc_word_program(s_importPage + (s_flashPos + 1u) * 4u, w1)) {
                fmc_lock();
                setImportFail(PEAK_IMPORT_FAIL_ERASE);
                return;
            }
            s_flashPos += 2u;
            s_validWritten++;
            s_scanOff   += 8u;
            setImportProgress();
        }

        // 扫描完毕
        if (s_scanOff >= 4096u || raw[s_scanOff] == 0xFFu) {
            s_phase = 2;
        }
        return;
    }

    if (s_phase == 2) {
        fmc_lock();

        // 重载参数
        int8_t r;
        if (s_importType == IMPORT_TYPE_PARAFAT) {
            r = parafat.loadParaFromFlash();
            if (r == 0) {
                /* 参数镜像已更新：同步重载 SNMP 运行时结构（trap IP / 账户使能 /
                   v3 密码 + snmp_init_keys() 密钥重派生 / 团体字 / v1v2c 开关），
                   导入即生效，无需重启。函数可重入、内含合法性校验
                   （非法密码/团体字跳过并保留现值），实现见 SNMP/SnmpTask.cpp。 */
                SnmpNetLoadFromParam();
                /* 休眠参数（SLEEP_RATIO/SLEEP_TIME/SLEEP_EN_MIN，ID 67~69）：
                   消费方是 CanRuleLn 实例的运行时缓存，导入后立即重载，
                   下个休眠 tick（≤20s）即按新参数决策，无需重启。
                   仅 pcanRuleln0 参与休眠（光伏侧有意停用，见 freertos_demo.cpp）。 */
                pcanRuleln0->updateSleepParamsFromFlash();
            }
        } else if (s_importType == IMPORT_TYPE_PDU) {
            r = parafatPdu.loadParaFromFlash();
            for (uint8_t u = 0; u < PDU_UNIT_COUNT; u++) {
                gPdu[u].Init(u, &parafatPdu);   // 重新加载 12 路配电单元参数
                gPdu[u].requestOcSync();        // 导入后过流阈值可能与空开不一致：请求重新同步 3005H
            }
        } else {
            r = parafatPeak.loadParaFromFlash();
            gPeakShaving.Init();
        }

        // 写操作日志
        uint32_t ts_min = 0;
        {
            DateTimeStruct dt = {0};
            uint8_t week = 0, rtc_year = 0;
            rtc_get_time(&dt.hour, &dt.minute, &dt.second, 0);
            rtc_get_date(&rtc_year, &dt.month, &dt.day, &week);
            dt.year = rtc_year + 2000;
            uint32_t ts_sec;
            if (DateTimeToSeconds_2000(&dt, &ts_sec)) {
                uint32_t offset = YearToOffset(G_TS_BASE_YEAR);
                if (ts_sec >= offset) ts_min = (ts_sec - offset) / 60;
            }
        }
        /* 参数导入属"无实体参数"的系统级事件：走独立命名空间 OPLOG_NS_SYS，
           不再借用主参数空间的 78/79/80（79/80 与 CH3 下电参数撞号）。
           ID 见 Drivers/BSP/ParaLog/ParaLog.h 的 SysOpLogId；名表由 SysOpLog_GetName 提供。 */
        if (s_importType == IMPORT_TYPE_PARAFAT) {
            paraOpLog_Write(SYS_OPLOG_PARAFAT_IMPORT, 0, 1, ts_min, 0, 1, OPLOG_NS_SYS);
        } else if (s_importType == IMPORT_TYPE_PDU) {
            paraOpLog_Write(SYS_OPLOG_PDU_IMPORT,     0, 1, ts_min, 0, 1, OPLOG_NS_SYS);
        } else {
            paraOpLog_Write(SYS_OPLOG_PEAK_IMPORT,    0, 1, ts_min, 0, 1, OPLOG_NS_SYS);
        }

        if (r != 0) {
            setImportFail(PEAK_IMPORT_FAIL_RELOAD);
        } else {
            if (s_importType == IMPORT_TYPE_PARAFAT) {
                /* parafat 导入成功：SNMP/密码已即时生效，但 RN8209 校准(121~130)与
                   本机 IP(139~141) 缓存在计量芯片/W5500 寄存器，需重启才生效——
                   用专用状态提示（见《参数导入生效性审查报告》§5/§8.4）。 */
                g_pf_import_state    = PEAK_IMPORT_OK_RESTART;
                g_pf_import_failcode = 0;
            } else if (s_importType == IMPORT_TYPE_PDU) {
                g_pdu_import_state    = PEAK_IMPORT_OK;
                g_pdu_import_failcode = 0;
            } else {
                g_peak_import_state    = PEAK_IMPORT_OK;
                g_peak_import_failcode = 0;
            }
        }
        s_active = false;
        return;
    }
}

// ==================== 时间设置（RTC读写） ====================
// 非编辑态：每帧从RTC读取并刷新显示（实时走时）
// 编辑态  ：暂停读取RTC，保留用户正在修改的值
// Enter确认：按当前行写回RTC（第0行=日期，第1行=时间）
uint8_t SetTimeActive(Display *_display)
{
    if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(0)))) // 日期行 年-月-日
    {
        uint8_t yy = DISPLAY_BUFF(0); if (yy > 99) yy = 99;
        uint8_t mo = DISPLAY_BUFF(1); if (mo < 1) mo = 1; if (mo > 12) mo = 12;
        uint8_t da = DISPLAY_BUFF(2); if (da < 1) da = 1; if (da > 31) da = 31;
        uint8_t wk = rtc_get_week((uint16_t)(2000 + yy), mo, da); // 自动计算星期
        rtc_set_date(yy, mo, da, wk);
        DISPLAY_ENTER_FLAG = 0;
    }
    else if (GetItemLine(_display, ADDR8(DISPLAY_BUFF(3)))) // 时间行 时:分:秒
    {
        uint8_t hh = DISPLAY_BUFF(3); if (hh > 23) hh = 23;
        uint8_t mm = DISPLAY_BUFF(4); if (mm > 59) mm = 59;
        uint8_t ss = DISPLAY_BUFF(5); if (ss > 59) ss = 59;
        rtc_set_time(hh, mm, ss, 0);
        DISPLAY_ENTER_FLAG = 0;
    }

    if (!isEditStatus(_display))
    {//非编辑态：实时读取RTC刷新显示
        uint8_t yy, mo, da, wk, hh, mm, ss, ap;
        rtc_get_date(&yy, &mo, &da, &wk);
        rtc_get_time(&hh, &mm, &ss, &ap);
        DISPLAY_BUFF(0) = yy;
        DISPLAY_BUFF(1) = mo;
        DISPLAY_BUFF(2) = da;
        DISPLAY_BUFF(3) = hh;
        DISPLAY_BUFF(4) = mm;
        DISPLAY_BUFF(5) = ss;
        DISPLAY_BUFF(6) = wk;
    }
    return 0;
}

// ==================== 交流配电数据显示 ====================
uint8_t acDistributionActiv(Display *_display)
{
	if (gmoduleAC == NULL) return 0;

	// A相电压 + 功率 (0.1V, 0.1W→kW×10)
	VALU16(DISPLAY_BUFF(0)) = gmoduleAC->Vac[0];
	VALU16(DISPLAY_BUFF(2)) = (uint16_t)gmoduleAC->Pac[0];

	// B相电压 + 功率
	VALU16(DISPLAY_BUFF(4)) = gmoduleAC->Vac[1];
	VALU16(DISPLAY_BUFF(6)) = (uint16_t)gmoduleAC->Pac[1];

	// C相电压 + 功率
	VALU16(DISPLAY_BUFF(8))  = gmoduleAC->Vac[2];
	VALU16(DISPLAY_BUFF(10)) = (uint16_t)gmoduleAC->Pac[2];

	// A/B/C相电流 (0.1A)
	VALU16(DISPLAY_BUFF(12)) = gmoduleAC->Iac[0];
	VALU16(DISPLAY_BUFF(14)) = gmoduleAC->Iac[1];
	VALU16(DISPLAY_BUFF(16)) = gmoduleAC->Iac[2];

	// 频率 (0.1Hz)
	VALU16(DISPLAY_BUFF(18)) = gmoduleAC->fqr;

	// 总电能 (kWh×10, 4字节 → DISPLAY_BUFF[20])
	*(uint32_t *)ADDR(DISPLAY_BUFF(20)) = gmoduleAC->totalEnergy;// 单位0.1kWh, %F.1会自除10

	return 1;
}
