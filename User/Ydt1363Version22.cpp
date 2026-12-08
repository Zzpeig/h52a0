#include  "InitAllFunAndPara.h"
#define _NORMAL 0
#define _HIGH 2
#define _LOW  1
#define _LACK 3
#define _FUSE_BREAK 3
#define _FUSU_BREAK 4
#define  _LIGHTNING_FAULT 0xE1
#define  _AC_OFF 0xE0
#define  _DOWN_ELECR 0x80
#include "./BSP/PARAFAT/Cparafat.h"
#include "AlarmConfig.h"           // SetAlarmPara/OverInPutCurThd/MODULE_FAULT/LIMIT_I_MODE
#include "PbBatteryManager.h"      // gBatteryManager/ChargeStatus_E/EnterToEqual/ExitFromEqual/EqualStatus/TestStatus/ExitFromTest/EnterToTest
#include "./BSP/CANRULELN/canruleln.h"
#include "DoConfig.h"

 
namespace Ydt_Vsion22 {

bool ydt4041(CYDT1363* pDev){
	
	
	if(pDev == NULL) return false;
	
	  uint8_t command_group=0;
	
       if(!pDev->GetCommandGroud(&command_group)){
						     return false;
					 }
	
	     
	      pDev->SetDataFlag();//dataflag
	
	     
	      if(command_group==0xff)
	      pDev->SetOneByteData(1);//交流瓶数
			 
	      pDev->SetOneByteData(1);//输入路数
	      
			  pDev->SetFourByteData((float)gmoduleAC->Vac[0]/10);//A相电压
	      pDev->SetFourByteData((float)gmoduleAC->Vac[1]/10);//B相电压
	      pDev->SetFourByteData((float)gmoduleAC->Vac[2]/10);//C相电压
	      pDev->SetFourByteData((float)gmoduleAC->fqr/10);//频率
	      
			  pDev->SetOneByteData(4);//自定义数
			  pDev->SetFourByteData((float)gmoduleAC->totalEnergy/10);//市电电能  (数据以浮点数,标准单位发送)totalEnergy单位是0.1kWh
        pDev->SetFourByteData(0,0x20);//油机电能
			  pDev->SetFourByteData((float)gmoduleAC->totalPowr/10);//输入功率
			  pDev->SetFourByteData(0,0x20);//燃料余量
			
			  pDev->SetFourByteData((float)gmoduleAC->Iac[0]/100);//A相电流
	      pDev->SetFourByteData((float)gmoduleAC->Iac[1]/100);//B相电流
	      pDev->SetFourByteData((float)gmoduleAC->Iac[2]/100);//C相电流
	
	
	      return true;
	
	
}

bool ydt4043(CYDT1363* pDev){
	
	  if(pDev == NULL) return false;
	   
	   uint8_t command_group=0;
	
	   if(!pDev->GetCommandGroud(&command_group)){
						     return false;
					 }
	
	
	const uint8_t mode = gBatteryManager.GetPbBatteryManagerChargeStatus();
  const uint8_t mod = ((mode ==TestStatus)|| (mode ==DisChargeStatus))? 2:0 ; //设置供电方式
	
	
	 
	   pDev->SetDataFlag();//dataflag
	
	 
	   if(command_group==0xff)
	   pDev->SetOneByteData(1);//交流瓶数
		 
		 pDev->SetOneByteData(1);//输出开关数
		 pDev->SetOneByteData(0);//开关M状态
		 pDev->SetOneByteData(1);//自定义P=1
		 pDev->SetOneByteData(mod);//供电方式
		 
		 return true;
	
}
bool ydt4044(CYDT1363* pDev){
	
	
	
	   if(pDev == NULL) return false;
	
	   uint8_t command_group=0; 
	
	    if(!pDev->GetCommandGroud(&command_group)){
						     return false;
					 }
	
	
	
 uint8_t acAlarmV[8]={0};
	//检查交流电压告警
	acAlarmV[0] = AcVoltAlarmTriggerBitmap.CheckBit(A_HIGH)?_HIGH:
	              AcVoltAlarmTriggerBitmap.CheckBit(A_LOW) ?_LOW:
	              AcVoltAlarmTriggerBitmap.CheckBit(A_LACK)?_LACK:_NORMAL;
	
	acAlarmV[1] = AcVoltAlarmTriggerBitmap.CheckBit(B_HIGH)?_HIGH:
	              AcVoltAlarmTriggerBitmap.CheckBit(B_LOW) ?_LOW:
	              AcVoltAlarmTriggerBitmap.CheckBit(B_LACK)?_LACK:_NORMAL;
	
	
	acAlarmV[2] = AcVoltAlarmTriggerBitmap.CheckBit(C_HIGH)?_HIGH:
	              AcVoltAlarmTriggerBitmap.CheckBit(C_LOW) ?_LOW:
	              AcVoltAlarmTriggerBitmap.CheckBit(C_LACK)?_LACK:_NORMAL;
	
	
	//检查交流频率告警
	acAlarmV[3] = AcVoltAlarmTriggerBitmap.CheckBit(FQR_HIGH)?_HIGH:
	              AcVoltAlarmTriggerBitmap.CheckBit( FQR_LOW)? _LOW:_NORMAL;
		
  //检查防雷告警		
	acAlarmV[5] = CheckDiAlarm(MONITOR_LIGHTNING_PROTECTION)?_LIGHTNING_FAULT:_NORMAL;
	
	//检查交流停电告警
	acAlarmV[7] = AcVoltAlarmTriggerBitmap.CheckBit(AC_OFF)?_AC_OFF:_NORMAL;
	           
	

	
	   pDev->SetDataFlag();//dataflag
	
	  
		 
	  if(command_group==0xff)
	  pDev->SetOneByteData(1);//交流瓶数
		
		pDev->SetOneByteData(1);//输入路数
		pDev->SetOneByteSwitchStatus(acAlarmV[0],1);//A相电压
		pDev->SetOneByteSwitchStatus(acAlarmV[1],1);//B相电压
		pDev->SetOneByteSwitchStatus(acAlarmV[2],1);//C相电压
		pDev->SetOneByteSwitchStatus(acAlarmV[3],1);//频率告警
	  pDev->SetOneByteData(1);//熔丝数
		pDev->SetOneByteSwitchStatus(acAlarmV[4],1);//熔丝1告警
		pDev->SetOneByteSwitchStatus(acAlarmV[5],1);//防雷
		pDev->SetOneByteData(3);//自定义数P=3
		pDev->SetOneByteSwitchStatus(acAlarmV[6],1);//交流主开关
		pDev->SetOneByteSwitchStatus(acAlarmV[7],1);//交流停电
		pDev->SetOneByteData(0);//油机告警
		pDev->SetOneByteData(0);//A相电流告警
		pDev->SetOneByteData(0);//B相电流告警
		pDev->SetOneByteData(0);//C相电流告警
		
		return true;
}






bool ydt4046(CYDT1363* pDev){
	
	     if(pDev == NULL) return false;
	
	
	     pDev->SetFourByteData((float)acOverVoltThd.threshold/10);//电压告警上限
	     pDev->SetFourByteData((float)acUnderVoltThd.threshold/10);//电压告警下限
	     pDev->SetFourByteData((float)OverInPutCurThd.threshold/10);//电流告警上限
	     pDev->SetFourByteData((float)acOverFrqThd.threshold/10);//频率上限
	     pDev->SetFourByteData((float)acUnderFrqThd.threshold/10);//频率下限
	     pDev->SetOneByteData(5);//自定义数P=5
	     pDev->SetFourByteData(0,0x20);//油机额定功率
	     pDev->SetFourByteData(0,0x20);//燃料余量下限
	     pDev->SetFourByteData(0,0x20);//燃料箱额定容量
	     pDev->SetFourByteData(0,0x20);//发电机启动时间
	     pDev->SetFourByteData(0,0x20);//发电机关闭时间
	
	
	     return true;
	
}




bool ydt4048(CYDT1363* pDev){
	
	 if(pDev == NULL) return false;
	
	 uint32_t cmd_dat=0;
	 uint8_t cmd_type=0;
	

	
	  
	       if(!pDev->GetCommandType(&cmd_type)){//command_type
					      return false;
				 }
				 

				 if(!pDev->GetCommandData(&cmd_dat)){//command_data
					      return false;
				 }
	  

	
	
	
		
		uint16_t tmp16dat = 0;
		if(cmd_type==0x80)//交流电压高阀值
			{
				  tmp16dat=*((float*)&cmd_dat)*10;
				  SetAlarmPara(SET_OVER_AC_VOLT,tmp16dat);
				
			}
			else if(cmd_type==0x81)//交流电压低阀值
			{
				  tmp16dat=*((float*)&cmd_dat)*10;
				   SetAlarmPara(SET_LOW_AC_VOLT,tmp16dat);
			}
			else if(cmd_type==0x82)//交流电流高阀值
			{
		        tmp16dat=*((float*)&cmd_dat)*10;
				   OverInPutCurThd.threshold = tmp16dat;
			}
			else if(cmd_type==0x83)//交流频率高阀值
			{
				  tmp16dat=*((float*)&cmd_dat)*10;
				  SetAlarmPara(SET_OVER_AC_FRQ,tmp16dat);
			}
			else if(cmd_type==0x84)//交流频率低阀值
			{
				 tmp16dat=*((float*)&cmd_dat)*10;
				 SetAlarmPara(SET_LOW_AC_FRQ,tmp16dat);
			}
			else//无效命令
			{
				 
				 pDev->SetInvalidCode(5);
			}
	
      return true;
  
	
}




bool ydt4141(CYDT1363* pDev){
	
	   if(pDev == NULL) return false;
	
	      pDev->SetDataFlag();//dataflag
	      pDev->SetFourByteData((float)BattVolt/100);//直流电压 
	      pDev->SetOneByteData(gRecMange->moduleMaxCount);//模块数目
	      
	       for(uint8_t i=0;i<gRecMange->moduleMaxCount;i++)//历编所有在线的整流模块
					{
						    	
											pDev->SetFourByteData((float)gRecData[i]._Io/100);//输出电流
											pDev->SetOneByteData(2);//自定义数
											pDev->SetFourByteData((float)gRecData[i]._Temp/100);//模块温度
											pDev->SetFourByteData((float)gRecData[i]._Va/10);//输入电压
											
										
					}
					
					return true;
	
	
}


bool ydt4143(CYDT1363* pDev){
	   
	    if(pDev == NULL) return false;
	
	const uint8_t mode = gBatteryManager.GetPbBatteryManagerChargeStatus();
  const uint8_t chargeStatus = mode>0?mode -1:0; //充电状态
	  
	
	     pDev->SetDataFlag();//dataflag
	
	     pDev->SetOneByteData(gRecMange->moduleMaxCount);//模块数目
	
	      for(uint8_t i=0;i<gRecMange->moduleMaxCount;i++)//历编所有在线的整流模块
				{
					         pDev->SetOneByteData(gRecData[i]._onoff);//模块开关机 
					   
					         pDev->SetOneByteSwitchStatus(1,((gRecData[i]._warnstatus&LIMIT_I_MODE) == 0));//限流状态
					
					         pDev->SetOneByteData(chargeStatus);
					
					         pDev->SetOneByteData(1);//自定义
					
					         pDev->SetOneByteData(gRecData[i]._phyaddr);
					
				}  
	
				return true;
	
	
}


bool ydt4144(CYDT1363* pDev){
	  
	     if(pDev == NULL) return false;
	     
	      pDev->SetDataFlag();//dataflag
	
	      pDev->SetOneByteData(gRecMange->moduleMaxCount);//模块数目
	
	      for(uint8_t i=0;i<gRecMange->moduleMaxCount;i++)//历编所有在线的整流模块
				{
					  pDev->SetOneByteSwitchStatus(1,((gRecData[i]._warnstatus&MODULE_FAULT)!= 0));//模块故障
					  pDev->SetOneByteData(2);//自定义
					  pDev->SetOneByteSwitchStatus(1,((gRecMange->moduleCommStatus&((uint32_t)1<<i))== 0)); //通信故障
					  pDev->SetOneByteData(0);//授权
				}
	      
				return true;
}

bool ydt4145(CYDT1363* pDev){
		  
	  if(pDev == NULL) return false;
	
	  uint8_t cmd_type=0;
	  uint8_t cmd_id=0; 
	 
	

	
	       if(!pDev->GetCommandType(&cmd_type)){//command_type
					      return false;
				 }
				 

				 if(!pDev->GetCommandType(&cmd_id,true)){//command_id
					      return false;
				 }
	  
	
	       if(cmd_type==0x10)//转均充
				 {
					 gBatteryManager.ChangeWorkMode(EnterToEqual);
				
				 }
				 else if(cmd_type==0x1F)//转浮充
				 {
					  ChargeStatus_E status = gBatteryManager.GetPbBatteryManagerChargeStatus();
					  if (status == EqualStatus) gBatteryManager.ChangeWorkMode(ExitFromEqual);
            else if (status == TestStatus) gBatteryManager.ChangeWorkMode(ExitFromTest);	
				 
				 }
				  else if(cmd_type==0x11)//转测试
        {
				 gBatteryManager.ChangeWorkMode(EnterToTest);	
			
				 
			  }
			else if(cmd_type==0x20)//开机
			{
					
					    if((cmd_id>gRecMange->moduleMaxCount)||(cmd_id==0))
							{
								pDev->SetInvalidCode(6);
							}
							else
							{
								 gRecData[cmd_id-1]._setonff = 0;
								 gRecMange->onoffSrcBitmap &= ~(1u << (cmd_id-1));  // 用户主动
							}
			}
			else if(cmd_type==0x2F)//关机
			{
			  	   if((cmd_id>gRecMange->moduleMaxCount)||(cmd_id==0))
							{
								pDev->SetInvalidCode(6);
							}
							else
							{
								 gRecData[cmd_id-1]._setonff = 1;
								 gRecMange->onoffSrcBitmap &= ~(1u << (cmd_id-1));  // 用户主动
							}
			}
				else
				{pDev->SetInvalidCode(6);}
				
				 return true;
				 
}

bool ydt4241(CYDT1363* pDev){
	
	    if(pDev == NULL) return false;
	
	uint8_t command_group=0;
	uint8_t batt_N=gBatteryManager.GetBattNum(),load_M=0,batt_temp_Q=2;//电流分路数，负载分路数，电池温度数
	       

	
	
           if(!pDev->GetCommandGroud(&command_group)){
						     return false;
					 }
	
	
	
	
					  pDev->SetDataFlag();//dataflag
					
					if(command_group==0xff)
					  pDev->SetOneByteData(1);//直流屏数量 M＝ 1表105
					
					  pDev->SetFourByteData((float)BattVolt/100);//直流电压//表106
	          pDev->SetFourByteData((float)GetLoadCurr()/10); //负载总电流
					  pDev->SetOneByteData(batt_N);//电池路数
					  for(uint8_t i=0;i<batt_N;i++){
					   pDev->SetFourByteData((float)gBatteryManager.GetBatCurrent(i)/100);//电池电流
					  }
					  pDev->SetOneByteData(load_M);//负载分路数
						for(uint8_t i=0;i<load_M;i++){
					   pDev->SetFourByteData(0);//负载电流
						}
						pDev->SetOneByteData(12+batt_temp_Q);//自定义当我
					  pDev->SetFourByteData((float)BattVolt/100);//电池电压
					  pDev->SetFourByteData((float)1440);//后备时间
					  pDev->SetFourByteData((float)gBatteryManager.GetResidualCap());//是池剩余容量Ah
	          pDev->SetFourByteData((float)batt_temp_Q);//电池温度数
						for(uint8_t i=0 ; i<batt_temp_Q ; i++){
							 pDev->SetFourByteData((float)tempVal[i]/100);//电池温度  N6: 故障时为 -327.68℃
						}
						pDev->SetFourByteData((float)gRecMange->totalModuleCurr/10); //整流器电流
						pDev->SetFourByteData((float)gPvMange->totalModuleCurr/10); //光伏电流
						pDev->SetFourByteData(0,0x20); //风机电流
						pDev->SetFourByteData(0,0x20); //燃料电池电流
						pDev->SetFourByteData((float)gmoduleACdc->totalEnergy/1000); //光伏电量
						pDev->SetFourByteData(0,0x20); //风机电量
						pDev->SetFourByteData(0,0x20); //燃料电池电量
						pDev->SetFourByteData(0,0x20); //负载总电量
						
						return true;
}

bool ydt4243(CYDT1363* pDev){
     if(pDev == NULL) return false;
	
	     uint8_t command_group=0;
	
	  if(!pDev->GetCommandGroud(&command_group)){
						     return false;
					 }
	 
	const uint8_t mode = gBatteryManager.GetPbBatteryManagerChargeStatus();
  const uint8_t chargeStatus = mode>0?mode -1:0; //充电状态
	 
	 
	   pDev->SetDataFlag();//dataflag
		 pDev->SetOneByteData(chargeStatus);
		 pDev->SetOneByteData(0);//节能状态
		 pDev->SetOneByteData(0);//削峰状态
		 pDev->SetOneByteData(0);//错峰时段
	 
	   return true;
	
}
bool ydt4244(CYDT1363* pDev){
      if(pDev == NULL) return false;
	
	     uint8_t command_group=0;
	
	  if(!pDev->GetCommandGroud(&command_group)){
						     return false;
					 }
	 uint8_t DcAlarm[3]={0};
	 
	const uint8_t battFuseCnt = GetDiAlarmTypeCount(MONITOR_BATT_FUSE);
	const uint8_t loadFuseCnt = GetDiAlarmTypeCount(MONITOR_LOAD_FUSE);
	const uint8_t tempCnt = 2;
	 
		DcAlarm[0] =  BaseAlarmTriggerBitmap.CheckBit(DCV_HIGH)?_HIGH:
		                      BaseAlarmTriggerBitmap.CheckBit(DCV_LOW)?_LOW:_NORMAL;
		

		DcAlarm[1] =  BaseAlarmTriggerBitmap.CheckBit(TEMP_HIGH)?_HIGH:
		                      BaseAlarmTriggerBitmap.CheckBit(TEMP_LOW)?_LOW:_NORMAL;
		
		DcAlarm[2] = 0;//电池2告警暂时无效
	  pDev->SetDataFlag();//dataflag
		
		if(command_group==0xff)	
		 pDev->SetOneByteData(1);//直流配电屏数量 M
		 pDev->SetOneByteSwitchStatus(DcAlarm[0],1);//过压欠压告警	
		
	   pDev->SetOneByteData(battFuseCnt);
		for(uint8_t i=0 ; i<battFuseCnt; i++ ){
	   pDev->SetOneByteSwitchStatus(_FUSE_BREAK, CheckDiAlarmByTypeN(MONITOR_BATT_FUSE, i+1));//电池熔丝告警	
    }
		
		 pDev->SetOneByteData(loadFuseCnt);
		for(uint8_t i=0 ; i<loadFuseCnt; i++ ){
	   pDev->SetOneByteSwitchStatus(_FUSU_BREAK, CheckDiAlarmByTypeN(MONITOR_LOAD_FUSE, i+1));//电池熔丝告警	
    }
		
		pDev->SetOneByteData(0);//绝缘
		pDev->SetOneByteData(2+tempCnt);//自定义
		pDev->SetOneByteSwitchStatus(_DOWN_ELECR, DoAlarmTriggerBitmap.CheckBit(gBattDownCh));//下电告警(电池下电对应DO路由菜单配置)
		
		pDev->SetOneByteData(tempCnt);
		for(uint8_t i=0; i<tempCnt ; i++){
	  pDev->SetOneByteSwitchStatus(DcAlarm[1+i],1);//温度告警	
		}
		
		
		 return true;
		
	}


// ===== ydt4246/4248 辅助函数 =====

// ydt4248: float* 编码 → uint16_t → SetAlarmPara（阈值设置通用模式）
static inline void setAlarmFromFloat(uint32_t cmd_dat, uint16_t mul, AlarmParaIdx id) {
    uint16_t tmpdat = *((float*)&cmd_dat) * mul;
    SetAlarmPara(id, tmpdat);
}

// ydt4248: float* 编码 → uint16_t → SetBattCap（电池容量设置通用模式）
static inline void setBattCapFromFloat(uint32_t cmd_dat, uint8_t idx) {
    uint16_t tmpdat = *((float*)&cmd_dat);
    gBatteryManager.SetBattCap(idx, &tmpdat);
}

// ydt4248: float* 编码 → uint16_t → SetPbBatteryManagerPara（电池参数通用模式）
static inline void setBattParaU16FromFloat(uint32_t cmd_dat, uint16_t mul, SetParaId id) {
    uint16_t tmpdat = *((float*)&cmd_dat) * mul;
    gBatteryManager.SetPbBatteryManagerPara(id, &tmpdat);
}


bool ydt4246(CYDT1363* pDev){
	
	     if(pDev == NULL) return false;
	
	     const uint8_t batt_N = gBatteryManager.GetBattNum();

	     // ── 加载所有蓄电池参数 ──
	     const uint8_t  curLimitCoeff = *(uint8_t *)gBatteryManager.GetPbBatteryManagerPara(SetCurLimitCoeff);
	     const uint8_t  enEqualPeriod = *(uint8_t *)gBatteryManager.GetPbBatteryManagerPara(SetAutoEqualPeriodEn); // 周期均充使能(存PB_SET_AUTO_EQUAL_EN, 整字独占)
	     const uint16_t equalV        = *(uint16_t*)gBatteryManager.GetPbBatteryManagerPara(SetBattEqualVolt);
	     const uint16_t floatV        = *(uint16_t*)gBatteryManager.GetPbBatteryManagerPara(SetBattFloatVolt);
	     const uint16_t testV         = *(uint16_t*)gBatteryManager.GetPbBatteryManagerPara(SetBattTestVolt);
	     const uint32_t testT         = *(uint32_t*)gBatteryManager.GetPbBatteryManagerPara(SetBattTestDuration);

	     uint32_t tmp32 = 0;
	     uint16_t secondDownMod = GetDoDownPara(SET_CH2_DOWN_MODE, tmp32)      ? (uint16_t)tmp32 : 0;
	     uint16_t battDownV     = GetDoDownPara(SET_CH2_DOWN_VOLT, tmp32)      ? (uint16_t)tmp32 : 0;
	     uint16_t battDownT     = GetDoDownPara(SET_CH2_DOWN_TIME_DELAY, tmp32) ? (uint16_t)tmp32 : 0;

	     // ── 数据上报 ──
	      pDev->SetFourByteData((float)dcOverVoltThd.threshold/100);
	      pDev->SetFourByteData((float)dcUnderVoltThd.threshold/100);
	      pDev->SetOneByteData(22+batt_N);
	      pDev->SetFourByteData(batt_N);
	      for(uint8_t i=0;i<batt_N;i++){
					 pDev->SetFourByteData((float)gBatteryManager.GetBattCap(i+1));
				}
	      pDev->SetFourByteData((float)floatV/100);
	      pDev->SetFourByteData((float)curLimitCoeff/100);
	      pDev->SetFourByteData((float)OverTempThd.threshold/100);
	      pDev->SetFourByteData((float)UnderTempThd.threshold/100);
	      /* 节能使能(AEH)：取自休眠使能参数 SLEEP_ENABLE (0=禁止/1=允许) */
	      uint32_t sleepEn = 0;
	      if (parafat.getPara(SLEEP_EN_MIN, &sleepEn) != GET_PARA_OK) sleepEn = 0;
	      pDev->SetFourByteData((float)(uint8_t)((sleepEn >> 24) & 0xFF));  // ID69 Byte3: 休眠使能

	      /* 整流器最小开机数量(AFH)：取自休眠最小保留模块数 SLEEP_MIN_COUNT */
	      uint32_t sleepMin = 0;
	      if (parafat.getPara(SLEEP_EN_MIN, &sleepMin) != GET_PARA_OK) sleepMin = 0;
	      pDev->SetFourByteData((float)(uint8_t)((sleepMin >> 16) & 0xFF));  // ID69 Byte2: 最小保留模块数

	      /* 整流器轮换周期(B0H)：取自休眠轮换周期 SLEEP_ROTATE_TIME 低16位（单位：分钟）
	         注: getPara 固定读4字节，该参数按 type=2/pos=1 只占低16位，高16位将来可能被邻居参数占用 */
	      uint32_t sleepRotate = 0;
	      if (parafat.getPara(SLEEP_TIME, &sleepRotate) != GET_PARA_OK) sleepRotate = 0;
	      pDev->SetFourByteData((float)((sleepRotate >> 16) & 0xFFFF));  // ID68 高16: 轮换周期(分)

	      pDev->SetFourByteData((float)30);
				  
	      pDev->SetFourByteData((float)((secondDownMod == 6)?0:secondDownMod+1));
				  uint16_t sdMod = (secondDownMod<6)?1:0;
				pDev->SetFourByteData((float)sdMod);
	      pDev->SetFourByteData((float)battDownV/100);
	      pDev->SetFourByteData((float)battDownT);
	      pDev->SetFourByteData((float)enEqualPeriod);   // 周期均充使能(B6H)
	      pDev->SetFourByteData((float)equalV/100);
	      /* 电池均充周期(B8H, 单位: 天)：取自周期均充周期值 PB_SET_EQUAL_PERIOD (0.1天精度) → 换算为天
	         注: 整字参数(getPara 读4字节安全)，范围5~3650(0.5~365天)，越界取默认1800(180天) */
	      uint32_t eqPeriodX10 = 1800;
	      if (parafat.getPara(PB_SET_EQUAL_PERIOD, &eqPeriodX10) != GET_PARA_OK) eqPeriodX10 = 1800;
	      if (eqPeriodX10 < 5 || eqPeriodX10 > 3650) eqPeriodX10 = 1800;
	      pDev->SetFourByteData((float)eqPeriodX10 / 10.0f);   // 电池均充周期(B8H, 天)
          pDev->SetFourByteData((float)0);
	      pDev->SetFourByteData((float)testV/100);
	      pDev->SetFourByteData((float)120);
	      pDev->SetFourByteData((float)testT/DELAY_SCALE/10);
	      pDev->SetFourByteData(0,0x20);
	      pDev->SetFourByteData((float)4);   // 负载下电模式(BEH, 固定04)
		
	
	   return true;
}


bool ydt4248(CYDT1363* pDev){
	
	   if(pDev == NULL) return false;
	
	 uint32_t cmd_dat=0;
	 uint8_t cmd_type=0;
	
        if(!pDev->GetCommandType(&cmd_type))  return false;
        if(!pDev->GetCommandData(&cmd_dat))   return false;
	
	     // ── 阈值类（×100 → SetAlarmPara）──
	     if      (cmd_type==0x80)  setAlarmFromFloat(cmd_dat, 100, SET_OVER_DC_VOLT);
	     else if (cmd_type==0x81)  setAlarmFromFloat(cmd_dat, 100, SET_LOW_DC_VOLT);
	     else if (cmd_type==0xAA)  setAlarmFromFloat(cmd_dat, 100, SET_OVER_TEMP);
	     else if (cmd_type==0xAB)  setAlarmFromFloat(cmd_dat, 100, SET_LOW_TEMP);

	     // ── 节能使能（0/1 → 休眠使能参数，整字）──
	     else if (cmd_type==0xAE)
	     {
	         uint32_t tmpdat = (uint32_t)(*((float*)&cmd_dat));
	         parafat.setPara(SLEEP_EN_MIN, (tmpdat != 0) ? 1 : 0, 0, 1);
	         pcanRuleln0->updateSleepParamsFromFlash();
	         pcanRuleln1->updateSleepParamsFromFlash();
	     }
	     // ── 整流器最小开机数量（整字 → 休眠最小保留模块数）──
	     else if (cmd_type==0xAF)
	     {
	         uint32_t tmpdat = (uint32_t)(*((float*)&cmd_dat));
	         parafat.setPara(SLEEP_EN_MIN, tmpdat, 1, 1);
	         pcanRuleln0->updateSleepParamsFromFlash();
	         pcanRuleln1->updateSleepParamsFromFlash();
	     }
	     // ── 整流器轮换周期（单位:分钟，只写低16位，保护高16位未来邻居参数）──
	     else if (cmd_type==0xB0)
	     {
	         uint16_t tmpdat = (uint16_t)(*((float*)&cmd_dat));
	         parafat.setPara(SLEEP_TIME, tmpdat, 0, 2);
	         pcanRuleln0->updateSleepParamsFromFlash();
	         pcanRuleln1->updateSleepParamsFromFlash();
	     }

	     // ── 电池容量（×1 → SetBattCap(1~4)）──
	     else if (cmd_type>=0xA0 && cmd_type<=0xA3)
	         setBattCapFromFloat(cmd_dat, cmd_type - 0xA0 + 1);

	     // ── 电池参数（×100 → SetPbBatteryManagerPara）──
	     else if (cmd_type==0xA8)  setBattParaU16FromFloat(cmd_dat, 100, SetBattFloatVolt);
	     else if (cmd_type==0xA9)  setBattParaU16FromFloat(cmd_dat, 100, SetCurLimitCoeff);
	     else if (cmd_type==0xB7)  setBattParaU16FromFloat(cmd_dat, 100, SetBattEqualVolt);
	     // ── 电池均充周期（单位:天 → ×10 存 0.1天精度，整字，范围5~3650）──
	     else if (cmd_type==0xB8)
	     {
	         uint32_t tmpdat = (uint32_t)(*((float*)&cmd_dat) * 10);
	         if (tmpdat < 5)    tmpdat = 5;
	         if (tmpdat > 3650) tmpdat = 3650;
	         parafat.setPara(PB_SET_EQUAL_PERIOD, tmpdat, 0, 4);
	     }
	     else if (cmd_type==0xBA)  setBattParaU16FromFloat(cmd_dat, 100, SetBattTestVolt);

	     // ── 特殊处理项 ──
	     else if (cmd_type==0xB2)  // 下电模式（需值域映射）
	     {
	         uint16_t tmpdat = (uint16_t)(*((float*)&cmd_dat));
	         if (tmpdat < 7) {
	             tmpdat = (tmpdat == 0) ? 6 : tmpdat - 1;
	             SetDoDownPara(SET_CH2_DOWN_MODE, &tmpdat);
	         } else {
	             pDev->SetInvalidCode(5);
	         }
	     }
	     else if (cmd_type==0xB4)  // 下电电压
	     {
	         uint16_t tmpdat = *((float*)&cmd_dat) * 100;
	         SetDoDownPara(SET_CH2_DOWN_VOLT, &tmpdat);
	     }
	     else if (cmd_type==0xB5)  // 下电延时
	     {
	         uint16_t tmpdat = (uint16_t)(*((float*)&cmd_dat));
	         SetDoDownPara(SET_CH2_DOWN_TIME_DELAY, &tmpdat);
	     }
	     else if (cmd_type==0xB6)  // 周期均充使能（uint8_t）：写独立参数 PB_SET_AUTO_EQUAL_EN，与4246读取侧一致
	     {
	         uint8_t tmpdat = (uint8_t)(*((float*)&cmd_dat));
	         gBatteryManager.SetPbBatteryManagerPara(SetAutoEqualPeriodEn, &tmpdat);
	     }
	     else if (cmd_type==0xBC)  // 测试时长（×10 → uint32_t）
	     {
	         uint32_t tmpdat = (uint32_t)(*((float*)&cmd_dat)) * 10;
	         gBatteryManager.SetPbBatteryManagerPara(SetBattTestDuration, &tmpdat);
	     }
	     else  // 无效命令
	     {
	         pDev->SetInvalidCode(5);
	     }
	
	     return true;
	
}


bool ydt4341(CYDT1363* pDev){
	
	
	  if(pDev == NULL) return false;
	
	      pDev->SetDataFlag();//dataflag
	      pDev->SetOneByteData(gPvMange->moduleMaxCount);//模块数目
	
	       for(uint8_t i=0;i<gPvMange->moduleMaxCount;i++)//历编所有在线的整流模块
				{
					   pDev->SetFourByteData((float)gPvData[i]._Vo/100);//直流电压
             pDev->SetFourByteData((float)gPvData[i]._Io/100);//输出电流		
             pDev->SetOneByteData(2);//自定义数	
             pDev->SetFourByteData((float)gPvData[i]._Temp/100);//模块温度
						 pDev->SetFourByteData((float)gPvData[i]._Va/10);//输入电压					
					
				}
				
				return true;
	
}


bool ydt4343(CYDT1363* pDev){
	
	    if(pDev == NULL) return false;
	
	      pDev->SetDataFlag();//dataflag
	      pDev->SetOneByteData(gPvMange->moduleMaxCount);//模块数目
	
	        for(uint8_t i=0;i<gPvMange->moduleMaxCount;i++)//历编所有在线的整流模块
				{
					    pDev->SetOneByteData(gPvData[i]._onoff);//模块开关机 
					    pDev->SetOneByteData(0);//自定义数	
				}
	
	      return true;
	
}


bool ydt4344(CYDT1363* pDev){
	   
	       if(pDev == NULL) return false;
	     
	      pDev->SetDataFlag();//dataflag
	
	      pDev->SetOneByteData(gPvMange->moduleMaxCount);//模块数目
	
	      for(uint8_t i=0;i<gPvMange->moduleMaxCount;i++)//历编所有在线的整流模块
				{
					  pDev->SetOneByteSwitchStatus(1,((gPvData[i]._warnstatus&MODULE_FAULT)!= 0));//模块故障
					  pDev->SetOneByteData(2);//自定义
					  pDev->SetOneByteSwitchStatus(1,((gPvMange->moduleCommStatus&((uint32_t)1<<i))== 0)); //通信故障
					  pDev->SetOneByteData(0);//授权
				}
	      
				return true;
	
}


bool ydt4345(CYDT1363* pDev){
	
	     if(pDev == NULL) return false;
	
	  uint8_t cmd_type=0;
	  uint8_t cmd_id=0; 
	 
	

	
	       if(!pDev->GetCommandType(&cmd_type)){//command_type
					      return false;
				 }
				 

				 if(!pDev->GetCommandType(&cmd_id,true)){//command_id
					      return false;
				 }
	  
	
	      if(cmd_type==0x10)//开机
			{
					
					    if((cmd_id>gPvMange->moduleMaxCount)||(cmd_id==0))
							{
								pDev->SetInvalidCode(6);
							}
							else
							{
								 gPvData[cmd_id-1]._setonff = 0;
								 gPvMange->onoffSrcBitmap &= ~(1u << (cmd_id-1));   // 用户主动
							}
			}
			else if(cmd_type==0x1F)//关机
			{
			  	  if((cmd_id>gPvMange->moduleMaxCount)||(cmd_id==0))
							{
								pDev->SetInvalidCode(6);
							}
							else
							{
								 gPvData[cmd_id-1]._setonff = 1;
								 gPvMange->onoffSrcBitmap &= ~(1u << (cmd_id-1));   // 用户主动
							}
			}
				else
				{pDev->SetInvalidCode(6);}
				
				 return true;
	
}




bool ydtE141(CYDT1363* pDev){
	
	  if(pDev == NULL) return false;
	     
	   pDev->SetDataFlag();//dataflag
	
	   pDev->SetFourByteData((float)25);//环境温度
	   pDev->SetFourByteData((float)90);//相对湿度
	   pDev->SetFourByteData((float)gRecMange->totalRate);//整流模块总容量
	   pDev->SetFourByteData((float)gPvMange->totalRate);//光伏模块总容量
	   pDev->SetFourByteData((float) gBatteryManager.GetTotalCap());//电池总容量
	   pDev->SetFourByteData((float) gBatteryManager.GetTotalSOC());//SOC
	   pDev->SetFourByteData(100);//SOH
	   pDev->SetFourByteData((float) battLastedTime);//电池连续放电时间 min
	   pDev->SetFourByteData((float) acLastedTime);//市电连续供电时间 s
	   pDev->SetFourByteData(0,0x20);//油机连续供电时间 min
	   pDev->SetFourByteData(0,0x20);//光伏连续供电时间 min
	
	   pDev->SetFourByteData(0,0x20);//尖峰累计用电量
	   pDev->SetFourByteData(0,0x20);//高峰累计用电量
	   pDev->SetFourByteData(0,0x20);//平时累计用电量
	   pDev->SetFourByteData(0,0x20);//低谷累计用电量
	   pDev->SetFourByteData(0,0x20);//尖峰累计电费
	   pDev->SetFourByteData(0,0x20);//高峰累计电费
	   pDev->SetFourByteData(0,0x20);//平时累计电费
	   pDev->SetFourByteData(0,0x20);//低谷累计电费
	   pDev->SetFourByteData(0,0x20);//累计收益
	   pDev->SetFourByteData(0,0x20);//PUE
		 
		 return true;
	  
}



}








// 映射表数组
ydtmap ydtV22Map[] = {
	  {0x4041, Ydt_Vsion22::ydt4041},
    {0x4043, Ydt_Vsion22::ydt4043},
		{0x4044, Ydt_Vsion22::ydt4044},
		{0x4046, Ydt_Vsion22::ydt4046},
		{0x4048, Ydt_Vsion22::ydt4048},
		{0x4141, Ydt_Vsion22::ydt4141},
		{0x4143, Ydt_Vsion22::ydt4143},
		{0x4144, Ydt_Vsion22::ydt4144},
		{0x4145, Ydt_Vsion22::ydt4145},
		{0x4241, Ydt_Vsion22::ydt4241},
		{0x4243, Ydt_Vsion22::ydt4243},
		{0x4244, Ydt_Vsion22::ydt4244},
		{0x4246, Ydt_Vsion22::ydt4246},
		{0x4248, Ydt_Vsion22::ydt4248},
		{0x4341, Ydt_Vsion22::ydt4341},
		{0x4343, Ydt_Vsion22::ydt4343},
		{0x4344, Ydt_Vsion22::ydt4344},
		{0x4345, Ydt_Vsion22::ydt4345},
		{0xE141, Ydt_Vsion22::ydtE141},
		
		
};

uint8_t v22MapLen = sizeof(ydtV22Map) / sizeof(ydtmap);
