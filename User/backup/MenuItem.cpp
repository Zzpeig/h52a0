#include "./BSP/MENUITEMCTRL/menuItemCtrl.h"
#include "./SYSTEM/gpio/gpio.h"
#include "./BSP/Rn8209d/rn8209d.h"
#include "./BSP/MacroCtrDef.h"
#include "./BSP/CANRULELN/canruleln.h"
#include "FunCallBack.h"
extern GPIO io_port;
extern int16_t tmp_val1,tmp_val2;
extern uint16_t I1,I2,U1;


Item *pDcdcMenu = NULL;	// 首页首行项指针
Item *pMainMenu = NULL; // 主菜单页首行指针
Item *pCalibrationMenu = NULL; 	// 校准页首行指针
Item *pSmrMenu = NULL; 	// 整流模块
Item *pPVMenu = NULL; 	// 整流模块
Item *pTestMenu = NULL; 	// 整流模块


Display display(&pDcdcMenu, &pMainMenu);	//注册首页与菜单

uint16_t dcvotage = 2000;
uint16_t moduI = 3000;
uint16_t battTtotalI = 4000;
uint16_t battSoc = 5000;
uint16_t temp = 6000;
uint16_t humi = 7000;
uint16_t loadI = 8000;



uint8_t mode = 0;
uint8_t acmode = 0;
uint8_t shave = 0;
uint8_t glimit = 0;
uint8_t sleepFlag = 0;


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


//////////////////////////////////////////////主界面////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const uint8_t *Work_AC_Mode_Cur_List[] = {(const uint8_t *)"    ", (const uint8_t *)"尖峰", (const uint8_t *)"高峰", (const uint8_t *)"平段", (const uint8_t *)"低谷", NULL};
const uint8_t *workModList[] = {(const uint8_t *)"浮充", (const uint8_t *)"均充", (const uint8_t *)"测试", (const uint8_t *)"放电", (const uint8_t *)"停电", NULL};
const uint8_t *workModList2[] = {(const uint8_t *)"    ", (const uint8_t *)"削峰", NULL};
const uint8_t *workModList3[] = {(const uint8_t *)"  ", (const uint8_t *)"CL", NULL};
const uint8_t *workModList4[] = {(const uint8_t *)"  ", (const uint8_t *)"SL", NULL};
void *Worklis[] = {workModList, Work_AC_Mode_Cur_List, workModList2, workModList3, workModList4};



uint8_t itemDcdcMenu(Display *_display) // 主界面
{


	pDcdcMenu = DISPLAY_ITEM_BUFF ;
	 DISPLAY_ITEM(pDcdcMenu, (uint8_t *)"%l  %l %l %l %l", Worklis, display.pdisDisPlayData, NONE_DO);
	 DISPLAY_ITEM(NULL, (uint8_t *)"直流电压    %F.2V", (uint8_t*)&U1, 0, SCREEN_TWO_BYTE);
	 DISPLAY_ITEM(NULL, (uint8_t *)"电流1      %F.2A",  (uint8_t*)&I1, 0, SCREEN_TWO_BYTE);
	 DISPLAY_ITEM(NULL, (uint8_t *)"电流2      %F.2A",  (uint8_t*)&I2, 0, SCREEN_TWO_BYTE);
//	 DISPLAY_ITEM(NULL, (uint8_t *)"电池电流    %F.1A", &battTtotalI, 0, SCREEN_TWO_BYTE); // BATT_SOC
//	 DISPLAY_ITEM(NULL, (uint8_t *)"电池SOC     %F.2%", &battSoc, 0, SCREEN_TWO_BYTE);	   //
	 DISPLAY_ITEM(NULL, (uint8_t *)"温度1    %F.2℃", &tmp_val1, 0, SCREEN_TWO_BYTE);			   //
	 DISPLAY_ITEM(NULL, (uint8_t *)"温度2    %F.2℃", &tmp_val2, 0, SCREEN_TWO_BYTE);			   //
	 DISPLAY_ITEM_END(NULL);																   // 结束

	return 0;
}

uint8_t dcdcActiv(Display *_display)
{
	DISPLAY_BUFF(0) = mode;
	DISPLAY_BUFF(1) = acmode;
	DISPLAY_BUFF(2) = shave; // 削峰
	DISPLAY_BUFF(3) = glimit;
	DISPLAY_BUFF(4) = sleepFlag; // 休眠
}


 //////////////////////////////////////////////////////主菜单/////////////////////////////////////////////////////////////

uint8_t itemMainMenu(Display *_display) // 主菜单
{
	 pMainMenu = DISPLAY_ITEM_BUFF;
	 DISPLAY_ITEM(pMainMenu, (uint8_t *)"实时告警", NULL, 0, SCREEN_TWO_BYTE); // pSetPara
	 DISPLAY_ITEM(NULL, (uint8_t *)"电压电流校准", NULL, (uint8_t *)(&pCalibrationMenu), NEXT_SCREEN);
	 DISPLAY_ITEM(NULL, (uint8_t *)"交流配电", NULL, 0, SCREEN_TWO_BYTE);
	 DISPLAY_ITEM(NULL, (uint8_t *)"整流模块",    NULL, (uint8_t *)(&pSmrMenu),  NEXT_SCREEN);
	 DISPLAY_ITEM(NULL, (uint8_t *)"光伏模块",    NULL, (uint8_t *)(&pPVMenu),  NEXT_SCREEN);
	 DISPLAY_ITEM(NULL, (uint8_t *)"TEST",       NULL,  (uint8_t *)(&pTestMenu), NEXT_SCREEN);
	 DISPLAY_ITEM_END(NULL); // 结束

	return 0;
}


///////////////////////////////////////////////////整流模块//////////////////////////////////////////////////////////////////////////
const uint8_t * swlist[]={(const uint8_t *)"开机",(const uint8_t *)"关机",(const uint8_t *)"休眠",(const uint8_t *)"--",NULL};
const uint8_t * limtCurlist[]={(const uint8_t *)"限流",(const uint8_t *)"正常",(const uint8_t *)"故障",(const uint8_t *)"--",NULL};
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
    DISPLAY_ITEM(pSmrMenu, (uint8_t *)"当前模块    %O/$O",    ADDR8( DISPLAY_BUFF(0)),  NULL, MODIFI_PARA); 
	  DISPLAY_ITEM(NULL,     (uint8_t *)"工作状态    %l/%l",   Workstatuslist, ADDR8( DISPLAY_BUFF(2)), MODIFI_PARA);
	  DISPLAY_ITEM(NULL,     (uint8_t *)"输出 %F.2V  %F.2A",    ADDR8( DISPLAY_BUFF(4)),  NULL,SCREEN_TWO_BYTE);//2 3 4 5	
	  DISPLAY_ITEM(NULL,     (uint8_t *)"输入 %F.1V  %F.2A",    ADDR8( DISPLAY_BUFF(8)),  NULL,SCREEN_TWO_BYTE);// 6 7 8 9	
	  DISPLAY_ITEM(NULL,     (uint8_t *)"温度        %F.2℃",		ADDR8( DISPLAY_BUFF(12)),   NULL,SCREEN_TWO_BYTE);		
    DISPLAY_ITEM(NULL,     (uint8_t *)" %l",     SwitchModule,ADDR8( DISPLAY_BUFF(14)),MODIFI_PARA);	//0 1
	
	  DISPLAY_ITEM_END(NULL); // 结束

	  return 0;
}



uint8_t moduleActiv(Display *_display)    													//模块动作
{
	  
	
	
	
	   DISPLAY_BUFF(1) = gmoduleMange->moduleCount;//获取模块数量
	
	
   	 if(!isEditStatus(_display)){//非编辑状态时刷新数据
				 DISPLAY_BUFF(14) = 1- GET_MODULE_DATA(MCR_DATA_ADDR,ONOFF,DISPLAY_BUFF(0)-1);	
				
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
						 
						 cmdData.addr = DISPLAY_BUFF(0);//上一个模块的地址
						 cmdData.modueType = ACDC;
						 cmdData.cmdType = SET_LED_FLASH;
						 cmdData.data = 2;//1Hz 闪烁
            xQueueSend(xCanCmdQueue, &cmdData, 0);
        }
			
				 
	
			 DISPLAY_BUFF(19) = DISPLAY_BUFF(0);
			 
		}
		
		
		
			if((DISPLAY_BUFF(0)<=gmoduleMange->moduleMaxCount) && DISPLAY_BUFF(0)>0){//当前页面下不断刷新
				
					
					VALU16( DISPLAY_BUFF(4)) = GET_MODULE_DATA(MCR_DATA_ADDR,VOLTAGE,DISPLAY_BUFF(0)-1);
					VALU16( DISPLAY_BUFF(6)) = GET_MODULE_DATA(MCR_DATA_ADDR,CURRENT,DISPLAY_BUFF(0)-1);
					VALU16( DISPLAY_BUFF(8)) = GET_MODULE_DATA(MCR_DATA_ADDR,VOLTAGE_AC,DISPLAY_BUFF(0)-1);
					VALU16( DISPLAY_BUFF(10)) = GET_MODULE_DATA(MCR_DATA_ADDR,CURRENT_AC,DISPLAY_BUFF(0)-1);
					VALU16( DISPLAY_BUFF(12)) = GET_MODULE_DATA(MCR_DATA_ADDR,TEMP,DISPLAY_BUFF(0)-1);
				
				  uint32_t warn_status = GET_MODULE_DATA(MCR_DATA_ADDR,WARNNING_STATUS,DISPLAY_BUFF(0)-1);
				
				  if( (warn_status&MODULE_FAULT) != 0 ){
						 DISPLAY_BUFF(2) = 2;//故障
					}
					else if( (warn_status&LIMIT_I_MODE) != 0){
						 DISPLAY_BUFF(2) = 0;//限流
					}else{
						  DISPLAY_BUFF(2) = 1;//正常
					}
				
				  DISPLAY_BUFF(3) =  GET_MODULE_DATA(MCR_DATA_ADDR,ONOFF,DISPLAY_BUFF(0)-1);			

			}

	
	
	  if(GetItemLine( _display,ADDR8( DISPLAY_BUFF(0) ) ) ){
			      DISPLAY_ENTER_FLAG=0;
		}
		else if(GetItemLine( _display,ADDR8( DISPLAY_BUFF(14) ) ) ){
			       
			
			   SET_MODULE_DATA(MCR_DATA_ADDR,SET_ONOFF,DISPLAY_BUFF(0)-1,DISPLAY_BUFF(14)); 
			
			   DISPLAY_ENTER_FLAG=0;
			
		}
	
	
	
	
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
    DISPLAY_ITEM(pPVMenu, (uint8_t *)"当前模块    %O/$O",    ADDR8( DISPLAY_BUFF(0)),  NULL, MODIFI_PARA); 
	  DISPLAY_ITEM(NULL,     (uint8_t *)"工作状态    %l/%l",   Workstatuslist, ADDR8( DISPLAY_BUFF(2)), MODIFI_PARA);
	  DISPLAY_ITEM(NULL,     (uint8_t *)"输出 %F.2V  %F.2A",    ADDR8( DISPLAY_BUFF(4)),  NULL,SCREEN_TWO_BYTE);//2 3 4 5	
	  DISPLAY_ITEM(NULL,     (uint8_t *)"输入 %F.1V  %F.2A",    ADDR8( DISPLAY_BUFF(8)),  NULL,SCREEN_TWO_BYTE);// 6 7 8 9	
	  DISPLAY_ITEM(NULL,     (uint8_t *)"温度        %F.2℃",		ADDR8( DISPLAY_BUFF(12)),   NULL,SCREEN_TWO_BYTE);		
    DISPLAY_ITEM(NULL,     (uint8_t *)" %l",     SwitchModule,ADDR8( DISPLAY_BUFF(14)),MODIFI_PARA);	//0 1
	
	  DISPLAY_ITEM_END(NULL); // 结束

	  return 0;
}


uint8_t modulePVActiv(Display *_display)    													//模块动作
{
	  
	
	   DISPLAY_BUFF(1) = gmoduleMangedc->moduleCount;//获取模块数量
	
	
   	 if(!isEditStatus(_display)){//非编辑状态时刷新数据
				 DISPLAY_BUFF(14) = 1- GET_MODULE_DATA(PHO_DATA_ADDR,ONOFF,DISPLAY_BUFF(0)-1);	
				
			}
		
		
		  if(DISPLAY_BUFF(0) != DISPLAY_BUFF(19)){//页面不一样时刷新一次			
				  if (DISPLAY_BUFF(19) != 0) {
						 SendCmdData cmdData;
						 
						 cmdData.addr = DISPLAY_BUFF(19);//上一个模块的地址
						 cmdData.modueType = PVDC;
						 cmdData.cmdType = SET_LED_FLASH;
						 cmdData.data = 0;//常亮
            xQueueSend(xCanCmdQueue, &cmdData, 0);
        }
					
				 if (DISPLAY_BUFF(0) != 0) {
						 SendCmdData cmdData;
						 
						 cmdData.addr = DISPLAY_BUFF(0);//上一个模块的地址
						 cmdData.modueType = PVDC;
						 cmdData.cmdType = SET_LED_FLASH;
						 cmdData.data = 2;//1Hz 闪烁
            xQueueSend(xCanCmdQueue, &cmdData, 0);
        }
			
				 
	
			 DISPLAY_BUFF(19) = DISPLAY_BUFF(0);
			 
		}
		
		
		
			if((DISPLAY_BUFF(0)<=gmoduleMangedc->moduleMaxCount) && DISPLAY_BUFF(0)>0){//当前页面下不断刷新
				
					
					VALU16( DISPLAY_BUFF(4)) = GET_MODULE_DATA(PHO_DATA_ADDR,VOLTAGE,DISPLAY_BUFF(0)-1);
					VALU16( DISPLAY_BUFF(6)) = GET_MODULE_DATA(PHO_DATA_ADDR,CURRENT,DISPLAY_BUFF(0)-1);
					VALU16( DISPLAY_BUFF(8)) = GET_MODULE_DATA(PHO_DATA_ADDR,VOLTAGE_AC,DISPLAY_BUFF(0)-1);
					VALU16( DISPLAY_BUFF(10)) = GET_MODULE_DATA(PHO_DATA_ADDR,CURRENT_AC,DISPLAY_BUFF(0)-1);
					VALU16( DISPLAY_BUFF(12)) = GET_MODULE_DATA(PHO_DATA_ADDR,TEMP,DISPLAY_BUFF(0)-1);
				
				  uint32_t warn_status = GET_MODULE_DATA(PHO_DATA_ADDR,WARNNING_STATUS,DISPLAY_BUFF(0)-1);
				
				  if( (warn_status&MODULE_FAULT) != 0 ){
						 DISPLAY_BUFF(2) = 2;//故障
					}
					else if( (warn_status&LIMIT_I_MODE) != 0){
						 DISPLAY_BUFF(2) = 0;//限流
					}else{
						  DISPLAY_BUFF(2) = 1;//正常
					}
				
				  DISPLAY_BUFF(3) =  GET_MODULE_DATA(PHO_DATA_ADDR,ONOFF,DISPLAY_BUFF(0)-1);			

			}

	
	
	  if(GetItemLine( _display,ADDR8( DISPLAY_BUFF(0) ) ) ){
			      DISPLAY_ENTER_FLAG=0;
		}
		else if(GetItemLine( _display,ADDR8( DISPLAY_BUFF(14) ) ) ){
			       
			
			   SET_MODULE_DATA(PHO_DATA_ADDR,SET_ONOFF,DISPLAY_BUFF(0)-1,DISPLAY_BUFF(14)); 
			
			   DISPLAY_ENTER_FLAG=0;
			
		}
	
	
		
		
		
		
		
	
	
}








///////////////////////////////////////////////////////////   校准界面    //////////////////////////////////////////////

const uint8_t *caliblist[] ={(const uint8_t *)"电流1A", (const uint8_t *)"电流2A", (const uint8_t *)"电压",NULL};
void *CalibList[] = {caliblist};

const uint8_t *ordlist[] = {(const uint8_t *)"step0",(const uint8_t *)"step1", (const uint8_t *)"step2",(const uint8_t *)"step3",NULL};
void *OrdList[] = {ordlist};


uint8_t itemCalibrationMenu(Display *_display)
{
	memset( ADDR8(DISPLAY_BUFF(0) ),0,8);
	 
	pCalibrationMenu = DISPLAY_ITEM_BUFF;
	 DISPLAY_ITEM(pCalibrationMenu, (uint8_t *)"校准 %l", CalibList,              ADDR8( DISPLAY_BUFF(0)),MODIFI_PARA);
	 DISPLAY_ITEM(NULL, (uint8_t *)"低点:   %F.2",       ADDR8( DISPLAY_BUFF(2)), NULL, SCREEN_TWO_BYTE|MODIFI_PARA); // pSetPara
	 DISPLAY_ITEM(NULL, (uint8_t *)"高点:   %F.2",       ADDR8( DISPLAY_BUFF(4)), NULL, SCREEN_TWO_BYTE|MODIFI_PARA);
	 DISPLAY_ITEM(NULL, (uint8_t *)"校准值: %F.2",       ADDR8( DISPLAY_BUFF(6)), NULL, SCREEN_TWO_BYTE);
	 DISPLAY_ITEM(NULL, (uint8_t *)"%l",                 OrdList,                 ADDR8( DISPLAY_BUFF(1)),MODIFI_PARA);
	 DISPLAY_ITEM_END(NULL); // 结束
	return 0;
}

uint8_t calibrationFunc(Display *_display)
{
	  Rn8209d *prn8209d;
	  uint8_t event;
	
													switch ( DISPLAY_BUFF(0) ){
														case 0: VALU16( DISPLAY_BUFF(6) ) = I1;
																		prn8209d = &grn8209d_1;
																		event = UART_EVENT_BIT_1;
																		break;
														case 1: VALU16( DISPLAY_BUFF(6) ) = I2; 
																		prn8209d = &grn8209d_2;
																		event = UART_EVENT_BIT_2;
																		break;
														case 2: VALU16( DISPLAY_BUFF(6) ) = U1 ; 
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
															  prn8209d->m_lp = (float)VALU16( DISPLAY_BUFF(2) )/100;//置设校准低点
														 }
			 
			                        DISPLAY_ENTER_FLAG=0;
		 }
			else if(GetItemLine( _display,ADDR8( DISPLAY_BUFF(4) ) ) ){
			                        
			                       if( prn8209d != NULL ){
															  prn8209d->m_hp = (float)VALU16( DISPLAY_BUFF(4) )/100;//置设校准高点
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
																	
																	if( DISPLAY_BUFF(1) >=4 )  DISPLAY_BUFF(0) = 0;
			
																}
			 
			 
			 
			 
			                         DISPLAY_ENTER_FLAG=0;
		 }
			
			
			
			
}



//////////////////////////////////////////////////测试//////////////////////////////////////////////////////////////

const uint8_t * testlist[]={(const uint8_t *)"关",(const uint8_t *)"开",NULL};
void *Testlist[]={testlist};



uint8_t itemTestMenu(Display *_display)//整流
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,20);
	   DISPLAY_BUFF(2)=15;
	 pTestMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pTestMenu, (uint8_t *)"Bee   %l",      Testlist,   ADDR8( DISPLAY_BUFF(0)),  MODIFI_PARA); 
	  DISPLAY_ITEM(NULL,      (uint8_t *)"DO    %D",    ADDR8( DISPLAY_BUFF(1)),  NULL, MODIFI_PARA);
	  DISPLAY_ITEM(NULL,      (uint8_t *)"DO_1  %D",    ADDR8( DISPLAY_BUFF(3)),  NULL, MODIFI_PARA);
	  DISPLAY_ITEM(NULL,      (uint8_t *)"DI    %D",    ADDR8( DISPLAY_BUFF(2)),  NULL,MODIFI_PARA);//2 3 4 5	
	  DISPLAY_ITEM_END(NULL); // 结束

	  return 0;
}


uint8_t testActiv(Display *_display) 
{
		 if(GetItemLine( _display,ADDR8( DISPLAY_BUFF(0) ) ) ){
			      DISPLAY_ENTER_FLAG=0;
		
	
								 if(DISPLAY_BUFF(0) == 0){
										 
											io_port.set_output(16);
								 } if(DISPLAY_BUFF(0) == 1){
									 
											 io_port.clr_output(16);
								 }
		 }else if(GetItemLineNoEnter( _display,ADDR8( DISPLAY_BUFF(1) ) ) ){
	            DISPLAY_ENTER_FLAG=0; 
							

			 
			         for(uint8_t i = 0;i<16;i++){
								    if((DISPLAY_BUFF(1) % 2== 0)&&(DISPLAY_BUFF(1) < 10)){
											 io_port.set_output(i);
										}
										else{
											  io_port.clr_output(i);
										}
							 }
			}else if(GetItemLineNoEnter( _display,ADDR8( DISPLAY_BUFF(3) ) ) ){
	            DISPLAY_ENTER_FLAG=0; 
							

			 
			         for(uint8_t i = 0;i<16;i++){
								    if(((DISPLAY_BUFF(3)+1)  % 2== 0)&&(DISPLAY_BUFF(3) < 10)){
											 io_port.set_output(i);
										}
										else{
											  io_port.clr_output(i);
										}
							 }
		 }else if(GetItemLineNoEnter( _display,ADDR8( DISPLAY_BUFF(2) ) ) ){
			       DISPLAY_ENTER_FLAG=0; 
			      
			       for(uint8_t i = 0;i<10;i++){
         			 if(io_port.get_input(i) == false)
							 {
								   DISPLAY_BUFF(2) = i+1;
							 }
						 }
			 
		 }
	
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
		&pCalibrationMenu,itemCalibrationMenu, calibrationFunc,
    &pSmrMenu, itemSmrMenu, moduleActiv, 
    &pPVMenu, itemPVMenu, modulePVActiv,
		&pTestMenu, itemTestMenu,testActiv,
		NULL};
