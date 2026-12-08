#include "canruleln.h"
#include "FreeRTOS.h"
#include "task.h"
#include <string.h>
/* 2026-09-29 P1/P2 解耦：删除 BSP→User 反向包含（InitAllFunAndPara.h / PbBatteryManager.h）；
   电池放电状态经 CanRuleLn_SetBatteryDischargingGetter() 注入；参数读取经
   CanRuleLn_SetParaAccess() 注入（ParaAccess.h）——本模块不再依赖 PARAFAT，
   allpara.h 仅作参数 ID 词汇表（共享内核）。 */
#include "./BSP/RunMon/RunMon.h"
#include "allpara.h"        /* 参数 ID 词汇表（报告认可的共享内核，替代原 God 头传递获得） */
#include "../alarmType.h"   /* AC_STOP/AC_ON（市电停/上事件码） */

LeiNengSN    *glnRulebuf = NULL;
ModuleData   *gRecData=NULL;
ModuleManage *gRecMange=NULL;
ModuleCtrl   *gmoduleCtrl=NULL;
AcData *gmoduleAC=NULL;


LeiNengSN    *glnRulebufdc = NULL;
ModuleData   *gPvData=NULL;
ModuleManage *gPvMange=NULL;
ModuleCtrl   *gmoduleCtrldc=NULL;
AcData *gmoduleACdc=NULL;

CanRuleLn gcanRulelnAC(ACDC);
CanRuleLn gcanRulelnDC(PVDC);
CanRuleLn * pcanRuleln0=&gcanRulelnAC;
CanRuleLn * pcanRuleln1=&gcanRulelnDC;

/* ── P1 依赖注入：电池放电状态 getter（2026-09-29）──
   由 User 层注册回调，返回 true = 电池处于放电/测试态（休眠紧急唤醒计时依据）。
   未注册时按"非放电"处理（安全兜底：不触发紧急唤醒计时）。 */
static bool (*s_fnBatteryDischarging)(void) = NULL;
void CanRuleLn_SetBatteryDischargingGetter(bool (*fn)(void))
{
    s_fnBatteryDischarging = fn;
}

/* ── P2 参数访问注入：读 4 字节参数（User 层桥接到参数系统）──
   未注册时按"读取失败"处理，各参数走默认值（与读失败兜底一致）。 */
static PfnParaGet s_fnParaGet = NULL;
void CanRuleLn_SetParaAccess(PfnParaGet getFn, PfnParaSet setFn)
{
    (void)setFn;   /* 本模块只读参数 */
    s_fnParaGet = getFn;
}

// 队列句柄
QueueHandle_t xCanCmdQueue;




//无符号整型16位  
uint16_t bswap_16(uint16_t x)  
{  
    return (((uint16_t)(x) & 0x00ff) << 8) | \
           (((uint16_t)(x) & 0xff00) >> 8) ;  
}  
 
//无符号整型32位
uint32_t bswap_32(uint32_t x)  
{  
    return (((uint32_t)(x) & 0xff000000) >> 24) | \
           (((uint32_t)(x) & 0x00ff0000) >> 8) | \
           (((uint32_t)(x) & 0x0000ff00) << 8) | \
           (((uint32_t)(x) & 0x000000ff) << 24) ;  
} 
CanRuleLn::CanRuleLn(uint8_t _type)
{
	 m_psn=NULL;
	  *m_pModuleCount=0;
	  *m_pModuleMaxCount=0;
	  m_ModuleAddrlist=0;
	  *m_pModuleCommStatus=0;
	  m_WaitTimer=WAIT_REC_TIME;
	
	
	
	   
	

	
	  m_cmd=0;
    m_moduleType=_type;
	
	  initCmdList();

}


CanRuleLn::~CanRuleLn()
{
}

LeiNengSN *  CanRuleLn::deletSNList( LeiNengSN *psn)
{
		
	
	 if(psn->st_pPre!=NULL)//对当前模块序列号信息节点进行移除
		 { 
			 psn->st_pPre->st_pNext=psn->st_pNext;//将当前节点的前向节点的后向节点指针改为，当前节点的后向节点。
			
			if(psn->st_pNext!=NULL)//当前节点后向节点不为空
			 psn->st_pNext->st_pPre=psn->st_pPre; //将当前节点的后向节点的前向节点指针改为，当前节点的前向节点。
			 
		
			 LeiNengSN *pdel=psn;//暂存当前节点指节以用删除，释放内存
				psn=psn->st_pNext;//将当前节点指针，指向其后向节点
				//vPortFree(pdel);//释放当前模块序列号信息节点内存
			   pdel->st_snH=0;//（节点，设为未使用）序列号字段为空表示该节点未使用
			   pdel->st_snL=0;//（节点，设为未使用）序列号字段为空表示该节点未使用
				pdel=NULL;
		 }
		 else//若前向指针为空，则表示当前为第一个,因此需修改m_psn
		 {
			
			 m_psn=psn->st_pNext;//将当前节点的后向节点，传给首节点 
			 if(psn->st_pNext!=NULL)//当前节点后向节点不为空
			 psn->st_pNext->st_pPre=NULL;//将当前节点的后向节点的前向节点清空，作为首节点
			 
			 //vPortFree(psn);
			 psn->st_snH=0;//（节点，设为未使用）序列号字段为空表示该节点未使用
			 psn->st_snL=0;//（节点，设为未使用）序列号字段为空表示该节点未使用
		
			 psn=m_psn;//将当前节点指针，指向首节点
		 }
		 return psn;

}


LeiNengSN *CanRuleLn::applySNList(void)
{
	   for(uint8_t i=0;i<30;i++)
	   {
			  if((m_pLeiNengSN[i].st_snH==0)&&(m_pLeiNengSN[i].st_snL==0))
				{
					 return &m_pLeiNengSN[i];
				}
		 }
		 return NULL;
		 
}

void  CanRuleLn::moduleOnLineDetect()
{
	
	 LeiNengSN *psn=m_psn;    
      uint8_t addr;

	    while(psn!=NULL){ 
				
				   addr=psn->st_addr;
				   if((((uint32_t)1<<(addr-1))&(*m_pModuleCommStatus))!=0)//检测对应模块地址是否有效，若已在OK列表（m_ModuleAddrlistOK）登记（对应位置1）
					 {
  						 if(psn->st_onlinetimer>0)
						    psn->st_onlinetimer--;        // 则进行存活倒计时(若收到模块序号广播，则存活倒计数复位)   
					 }	

					 //移除掉线模块的信息
					 if(psn->st_onlinetimer==(uint16_t)0)//掉线超时
					 {
						 
						 
							  reSetData(addr);
						 
						   (*m_pModuleCommStatus)&=~((uint32_t)1<<(addr-1));//清除OK列表对应位
						    m_ModuleAddrlist&=~((uint32_t)1<<(addr-1));//清除地址分配表对应位 
						   (*m_pModuleCount)--;//模块存活数减1
                psn=deletSNList(psn);		 
					 }
					 else
					 {
						 psn=psn->st_pNext;
					 }
			}
			
			
				
				 setPublicData();
				
				   
				
			
				for(uint8_t i = 0 ;i<3 ;i++){
					if(m_pAcData->timeOutAcCount[i]>0){
					 m_pAcData->timeOutAcCount[i]--;					
					
					}
					else{
						 m_pAcData->Vac[i]=0;
						 m_pAcData->Iac[i]=0;
						
					}
				}
				   
				
				if((m_pAcData->Vac[0] == 0) && (m_pAcData->Vac[1] == 0) && (m_pAcData->Vac[2] == 0)){
					            m_pAcData->fqr = 0;
                      m_pAcData->isAcStop = AC_STOP;				
				}
				else{
					            m_pAcData->isAcStop = AC_ON;	
				}
				
				
				
				
				
				
			

}


void  CanRuleLn::initCmdList()
{
	  m_cmdlist[0]= CMD_GET_OUT_V;
	  m_cmdlist[1]= CMD_GET_OUT_I;
	  m_cmdlist[2]= CMD_GET_MODULE_STATUS;
	  m_cmdlist[3]= CMD_GET_AC_V;
	  m_cmdlist[4]= CMD_GET_AC_C;
	  m_cmdlist[5]= CMD_GET_AC_F;
	  m_cmdlist[6]= CMD_GET_SET_OUT_VOLTAGE;
	  m_cmdlist[7]= CMD_GET_SET_CURRENT_LIMIT;
	  m_cmdlist[8]= CMD_GET_PS;

		m_cmdlist[9]= CMD_GET_TMP;
    m_cmdlist[10]= CMD_GET_SN;
		m_cmdlist[11]= CMD_GET_INFO;
		
    m_cmdlist[12]= CMD_GET_SET_ONOFF;
    m_cmdlist[13]= CMD_GET_POWER;
	  m_cmdlist[14]= CMD_GET_ENERGY;	
    m_cmdlist[15]= CMD_SET_LED_FLASH;
		m_listEnd=15;
}
void  CanRuleLn::setPublicData()
{
		uint16_t acI[3]={0,0,0};
		uint32_t acP[3]={0,0,0};
		uint32_t totalI=0,totalPower = 0,totalRate = 0;
		uint8_t cntA = 0, cntB = 0, cntC = 0;
		
		for(uint8_t i = 0 ;i<m_pModuleManage->moduleMaxCount ;i++){
			totalI += m_pModuleData[i]._Io;//统计总输出电流
			totalPower += m_pModuleData[i]._inputPower;//统计总输入功率
			totalRate += m_pModuleData[i]._RateI;
			
			if( m_pModuleData[i]._phyaddr > 0){
				acI[m_pModuleData[i]._phyaddr - 1] += m_pModuleData[i]._Ii;//统计三相电流
				acP[m_pModuleData[i]._phyaddr - 1] += m_pModuleData[i]._inputPower;//统计各相功率
			}

			// 统计各相模块数（同一次遍历）
			if      (m_pModuleData[i]._phyaddr == 1) cntA++;
			else if (m_pModuleData[i]._phyaddr == 2) cntB++;
			else if (m_pModuleData[i]._phyaddr == 3) cntC++;
		}
		
		m_pModuleManage->totalModuleCurr = totalI/10;//总电流使留1位小数
		m_pModuleManage->totalRate = totalRate;//总额定容量
		m_pAcData->totalPowr = totalPower;
		
		for(uint8_t i = 0 ;i<3 ;i++){
			m_pAcData->Iac[i] = acI[i];
			m_pAcData->Pac[i] = acP[i];
		}

		// 各相模块数变化时，更新并重算限流值
		if (cntA != m_pModuleManage->moduleCountA ||
		    cntB != m_pModuleManage->moduleCountB ||
		    cntC != m_pModuleManage->moduleCountC)
		{
			m_pModuleManage->moduleCountA = cntA;
			m_pModuleManage->moduleCountB = cntB;
			m_pModuleManage->moduleCountC = cntC;
			applyPhasePowerLimit();
		}
}

void  CanRuleLn::reSetData(uint8_t addr)
{
	      if((addr==0) || (addr> MODULE_NUM)) return;
	   
	      uint8_t idx = addr - 1;
	
				  uint16_t setVolt = m_pModuleData[idx]._getV;     //获取输出电压设定值
				uint16_t setLimitI = m_pModuleData[idx]._getlimitI;//获取模块限流设定值
	      uint8_t  setFactor = m_pModuleData[idx]._loadfact;//获取模块带载率设置值 
	     
				memset(&m_pModuleData[idx],0,sizeof(ModuleData));//清零模块数据
	
				m_pModuleData[idx]._getV = setVolt;//重写输出电压设定值
				m_pModuleData[idx]._getlimitI = setLimitI;//重写限流设定值
				m_pModuleData[idx]._loadfact = setFactor;////重写模块带载率设置值 
				m_pModuleData[idx]._onoff = 1;
				m_pModuleManage->onoffReadyBitmap &= ~(1u << idx);  // 首次读取标记复位
}

uint8_t CanRuleLn::dataDistribution(PCanData pCanbuf)
 {
	 
	   Lnid * pid=(Lnid *)&pCanbuf->id;
	      Lndata *plndat=(Lndata *)pCanbuf->data;
	 
	  					if(bswap_16(plndat->st_cmdType)==CMD_GET_OUT_V)//获得模块输出电压
						  {
							          if((pid->st_sAddr == 0) || (pid->st_sAddr > MODULE_NUM)) return RULEERROR;
								       m_Maddr=pid->st_sAddr-1;
								       if(m_Maddr>=MODULE_NUM) return RULEERROR;
										
												{
												  	uint32_t tmpdat=bswap_32(plndat->st_cmdData);
//													  SET_DATA(VOLTAGE,m_Maddr,tmpdat/10);
//														SET_DATA(MODULETYPE,m_Maddr,pid->st_systemType);
													  
													  m_pModuleData[m_Maddr]._Vo = tmpdat/10;
													  m_pModuleData[m_Maddr]._type = pid->st_systemType;
												}								
											 
					     }
							else if(bswap_16(plndat->st_cmdType)==CMD_GET_OUT_I)//获得模块输出电流
							{          
								       if((pid->st_sAddr == 0) || (pid->st_sAddr > MODULE_NUM)) return RULEERROR;
								       m_Maddr=pid->st_sAddr-1;
								       if(m_Maddr>=MODULE_NUM) return RULEERROR;
								
												 //uint32_t tmpdat = GET_DATA(CURRENT,m_Maddr);
													  
                                         
								         uint32_t tmpdat=bswap_32(plndat->st_cmdData);
												 //SET_DATA(CURRENT,m_Maddr,tmpdat/10);
								          m_pModuleData[m_Maddr]._Io = tmpdat/10;
								              
								         									

							}
							else if(bswap_16(plndat->st_cmdType)==CMD_GET_AC_V)//获得交流电压
							{
								       if((pid->st_sAddr == 0) || (pid->st_sAddr > MODULE_NUM)) return RULEERROR;
								       m_Maddr=pid->st_sAddr-1;
								       if(m_Maddr>=MODULE_NUM) return RULEERROR;

											 uint32_t tmpdat=bswap_32(plndat->st_cmdData)/100;
											 //SET_DATA(VOLTAGE_AC,m_Maddr,tmpdat);
								         m_pModuleData[m_Maddr]._Va = tmpdat;

											if(m_pModuleData[m_Maddr]._type == ACDC)
											{
												//uint8_t phaseaddr=GET_DATA(PHASEPOSITION,m_Maddr);
												  uint8_t phaseaddr= m_pModuleData[m_Maddr]._phyaddr ;
												 
													 if( phaseaddr>0)
													 {
																if((uint16_t)tmpdat<800) tmpdat=0;
																 m_pAcData->Vac[phaseaddr-1]=(uint16_t)tmpdat;  //0 A 1B 2C
														 
														 
														    m_pAcData->timeOutAcCount[phaseaddr-1]=100;
													 }
													 
													 
											}


							}
							else if(bswap_16(plndat->st_cmdType)==CMD_GET_AC_C)//获得交流电流
							{
                                                
								                if((pid->st_sAddr == 0) || (pid->st_sAddr > MODULE_NUM)) return RULEERROR;
								                m_Maddr=pid->st_sAddr-1;
								                if(m_Maddr>=MODULE_NUM) return RULEERROR;	
												uint32_t tmpdat=bswap_32(plndat->st_cmdData);
												if((int32_t)tmpdat<25000&&(int32_t)tmpdat>0)//单模块输入交流电流不超过25A 
												{

      														//uint8_t phaseaddr=GET_DATA(PHASEPOSITION,m_Maddr);
													        uint8_t phaseaddr= m_pModuleData[m_Maddr]._phyaddr ;
																 if(phaseaddr > 0){
																				 
																	  //SET_DATA(CURRENT_AC,m_Maddr,tmpdat/10);
																	  m_pModuleData[m_Maddr]._Ii = tmpdat/10;
																	  m_pAcData->timeOutAcCount[phaseaddr-1]=100;
																 }

													
												}
													else// 负数设为0
													{
														  	//uint8_t phaseaddr=GET_DATA(PHASEPOSITION,m_Maddr);
														     uint8_t phaseaddr= m_pModuleData[m_Maddr]._phyaddr ;
																 if(phaseaddr > 0){
													            // SET_DATA(CURRENT_AC,m_Maddr,0);
																	   m_pModuleData[m_Maddr]._Ii = 0;
																	   m_pAcData->timeOutAcCount[phaseaddr-1]=100;
																 }
													}
													
										


							} 
					
              else if(bswap_16(plndat->st_cmdType)==CMD_GET_MODULE_STATUS)//获得模块状态
							{
								
								       if((pid->st_sAddr == 0) || (pid->st_sAddr > MODULE_NUM)) return RULEERROR;
								        m_Maddr=pid->st_sAddr-1;
								       if(m_Maddr>=MODULE_NUM) return RULEERROR;

													

											       uint32_t tmpdat=bswap_32(plndat->st_cmdData);

                            if ( m_pModuleData[m_Maddr]._setonff == MODULE_0FF)
								               m_pModuleData[m_Maddr]._warnstatus = tmpdat & 0xF4FFFFFF;
														else
													     m_pModuleData[m_Maddr]._warnstatus = tmpdat;
								

          

							}
              else if(bswap_16(plndat->st_cmdType)==CMD_GET_PS)//获得模块物理地址
							{
								      
								    if((pid->st_sAddr == 0) || (pid->st_sAddr > MODULE_NUM)) return RULEERROR;
								    m_Maddr=pid->st_sAddr-1;
								    if(m_Maddr>=MODULE_NUM) return RULEERROR;

									 uint32_t tmpdat=bswap_32(plndat->st_cmdData);
								    
								   if( tmpdat>0){
										 uint8_t tmpdat8 = tmpdat%3 ;
										 
								      tmpdat = tmpdat8 == 0 ? 3 : tmpdat8;
								
									    //SET_DATA(PHASEPOSITION,m_Maddr,tmpdat);
										  m_pModuleData[m_Maddr]._phyaddr = tmpdat;
									 }
													
																		
							}			
							else if(bswap_16(plndat->st_cmdType)==CMD_GET_AC_F)//获得模块频率
							{
								    
								    if((pid->st_sAddr == 0) || (pid->st_sAddr > MODULE_NUM)) return RULEERROR;
								    m_Maddr=pid->st_sAddr-1;
								    if(m_Maddr>=MODULE_NUM) return RULEERROR;
	
										uint32_t tmpdat=bswap_32(plndat->st_cmdData);
										
      								//SET_DATA(FREQUENCY,m_Maddr,tmpdat);
								        m_pModuleData[m_Maddr]._frq = tmpdat;
										 if(m_pModuleData[m_Maddr]._type ==ACDC)//只有在整流模块类形下，才读取交流信息。
											{
												m_pAcData->fqr=(uint16_t)tmpdat/10;
											}


							}
							else if(bswap_16(plndat->st_cmdType)==CMD_GET_TMP)//获得模块温度
							{
								      
								       if((pid->st_sAddr == 0) || (pid->st_sAddr > MODULE_NUM)) return RULEERROR;
								       m_Maddr=pid->st_sAddr-1;
								       if(m_Maddr>=MODULE_NUM) return RULEERROR;

										uint32_t tmpdat=bswap_32(plndat->st_cmdData);
											// SET_DATA(TEMP,m_Maddr,tmpdat/10);
								        m_pModuleData[m_Maddr]._Temp = tmpdat/10;
				
											 
							}
				      else if(bswap_16(plndat->st_cmdType)==CMD_GET_INFO)//获得模块信息
							{
								    if((pid->st_sAddr == 0) || (pid->st_sAddr > MODULE_NUM)) return RULEERROR;
								    m_Maddr=pid->st_sAddr-1;
								    if(m_Maddr>=MODULE_NUM) return RULEERROR;
					
									  uint32_t tmpdat=bswap_32(plndat->st_cmdData);
//										SET_DATA(MODULE_RATE_I,m_Maddr,(uint16_t)(tmpdat>>16));
//										SET_DATA(MODULE_EFFICIEN,m_Maddr,(uint8_t)tmpdat);
								      m_pModuleData[m_Maddr]._RateI = (uint16_t)(tmpdat>>16);
								      m_pModuleData[m_Maddr]._efficien = (uint8_t)tmpdat ;
								       
								
								

								    
				
							}
	
						  else if(bswap_16(plndat->st_cmdType)==CMD_GET_SET_ONOFF)//获取模块开关机状态
						  {
								
								  if((pid->st_sAddr == 0) || (pid->st_sAddr > MODULE_NUM)) return RULEERROR;
							      m_Maddr=pid->st_sAddr-1;
								  if(m_Maddr>MODULE_NUM) return RULEERROR;
									
								       uint32_t tmpdat=bswap_32(plndat->st_cmdData);
											 uint8_t oldOnOff = m_pModuleData[m_Maddr]._onoff;
								        m_pModuleData[m_Maddr]._onoff = (uint8_t )tmpdat;
                        if ((m_pModuleManage->onoffReadyBitmap >> m_Maddr) & 1) {
                            // 非首次读取，检测到变化才记录事件
                            if (oldOnOff != m_pModuleData[m_Maddr]._onoff) {
                                uint8_t src = (m_pModuleManage->onoffSrcBitmap >> m_Maddr) & 1;
                                recordModuleOnOffEvent(m_moduleType, m_Maddr,
                                                       m_pModuleData[m_Maddr]._onoff, src);
                            }
                        } else {
                            // 首次上线，只标记就绪不触发事件，避免初始化误报
                            m_pModuleManage->onoffReadyBitmap |= (1u << m_Maddr);
                        }
                        //uint8_t setonoff=GET_DATA(SET_ONOFF,m_Maddr);
								         uint8_t setonoff=m_pModuleData[m_Maddr]._setonff; 
								        if(setonoff != (uint8_t )tmpdat){
													
													//地址设置打包
															
															   pid->st_protocol=NORMAL;
																 pid->st_systemType=m_moduleType;
																 pid->st_dAddr=m_Maddr+1;
																 pid->st_sAddr=MONITOR_S;
																 pid->st_Snl=0;
																 pid->st_rev=0;
																 
																 plndat->st_eType=NO_ERROR;
																 plndat->st_mType=SET_DATA_CMD;
																 plndat->st_mAddrandFrame=0;
																 plndat->st_cmdType=bswap_16((uint16_t) m_cmdlist[SET_ONOFF_CMD]);//数据储存以小端模式，需转为大端模式发送
																 plndat->st_cmdData=bswap_32((uint32_t)setonoff);
													
													         if(m_pcan != NULL)
																	 {
																			 m_pcan->send(pCanbuf);
																	 }
	 
									               return SET_CMD;
													
												}

								

								

					     }
							else if(bswap_16(plndat->st_cmdType)==CMD_GET_SET_OUT_VOLTAGE)//获得设置输出电压
						  {
								       
							           if((pid->st_sAddr == 0) || (pid->st_sAddr > MODULE_NUM)) return RULEERROR;
							           m_Maddr=pid->st_sAddr-1;
								       if(m_Maddr>=MODULE_NUM) return RULEERROR;
										
												
												  	uint32_t tmpdat=bswap_32(plndat->st_cmdData);
													  //SET_DATA(GET_SET_VOLTAGE,m_Maddr,tmpdat/10);
								            m_pModuleData[m_Maddr]._getV = tmpdat/10;
								
								            if(tmpdat != m_pModuleManage->setModuleVoltage) //获取的设定值不等于监控设定值时，下发监控设定值
														{
															 //地址设置打包
															
															   pid->st_protocol=NORMAL;
																 pid->st_systemType=m_moduleType;
																 pid->st_dAddr=BROADCAST;//addr+1;
																 pid->st_sAddr=MONITOR_S;
																 pid->st_Snl=0;
																 pid->st_rev=0;
																 
																 plndat->st_eType=NO_ERROR;
																 plndat->st_mType=SET_DATA_CMD;
																 plndat->st_mAddrandFrame=0;
																 plndat->st_cmdType=bswap_16((uint16_t) m_cmdlist[SET_OUT_VOLTAGE]);//数据储存以小端模式，需转为大端模式发送
																 plndat->st_cmdData=bswap_32(m_pModuleManage->setModuleVoltage);
	 
															
															     if(m_pcan != NULL)
																	 {
																			 m_pcan->send(pCanbuf);
																	 }
									               return SET_CMD;
								 
														}
								
								
																
																		
											 
					     }
							 else if(bswap_16(plndat->st_cmdType)==CMD_GET_SET_CURRENT_LIMIT)//获得设置限流值
						  {
								       if((pid->st_sAddr == 0) || (pid->st_sAddr > MODULE_NUM)) return RULEERROR;
							           m_Maddr=pid->st_sAddr-1;
								       if(m_Maddr>=MODULE_NUM) return RULEERROR;
										
												{
												  	uint32_t tmpdat=bswap_32(plndat->st_cmdData);
													 // SET_DATA(GET_SET_CUR_LIMIT,m_Maddr,tmpdat/10);
													  m_pModuleData[m_Maddr]._getlimitI = tmpdat/10;
													
										// 有效限流值(A)，已综合负载率系数和相位功率限流
										uint16_t limitI = (uint16_t)(getEffectiveRateI(m_Maddr) * 100.0f); // A→0.01A

										  if((tmpdat/10 != limitI)&&(limitI>0)) //获取的设定值不等于监控设定值时，下发监控设定值
														{
															 //地址设置打包
															
                                 //SET_DATA(SET_CUR_LIMIT,m_Maddr,limitI);
															   m_pModuleData[m_Maddr]._setlimitI = limitI;
															
															   pid->st_protocol=NORMAL;
																 pid->st_systemType=m_moduleType;
																 pid->st_dAddr=m_Maddr+1;//addr+1;
																 pid->st_sAddr=MONITOR_S;
																 pid->st_Snl=0;
																 pid->st_rev=0;
																 
																 plndat->st_eType=NO_ERROR;
																 plndat->st_mType=SET_DATA_CMD;
																 plndat->st_mAddrandFrame=0;
																 plndat->st_cmdType=bswap_16((uint16_t) m_cmdlist[SET_CURRENT_LIMIT]);//数据储存以小端模式，需转为大端模式发送
																 plndat->st_cmdData=bswap_32(limitI*10);
	 
															    if(m_pcan != NULL)
																	 {
																			 m_pcan->send(pCanbuf);
																	 }
															
															
									               return SET_CMD;
								 
														}
																
												}								
											 
					     }
							 else if(bswap_16(plndat->st_cmdType)==CMD_GET_POWER)//获得输入功率
						  {
								       
							           if((pid->st_sAddr == 0) || (pid->st_sAddr > MODULE_NUM)) return RULEERROR;
							           m_Maddr=pid->st_sAddr-1;
								       if(m_Maddr>=MODULE_NUM) return RULEERROR;
										
												{
												  	uint32_t tmpdat=bswap_32(plndat->st_cmdData);
													 // SET_DATA(INPUT_POWER,m_Maddr,tmpdat/100);//单位0.1W
														m_pModuleData[m_Maddr]._inputPower = tmpdat/100;	
												}								
											 
					     }
							  else if(bswap_16(plndat->st_cmdType)==CMD_GET_ENERGY)//获得电能
						  {
								       if((pid->st_sAddr == 0) || (pid->st_sAddr > MODULE_NUM)) return RULEERROR;
							           m_Maddr=pid->st_sAddr-1;
								       if(m_Maddr>=MODULE_NUM) return RULEERROR;
										
												{
												  	uint32_t tmpdat=bswap_32(plndat->st_cmdData)/100;    //单位0.1KWH
													
													 // uint32_t preEnergy = GET_DATA(INPUT_ENERGY,m_Maddr);
													    uint32_t preEnergy = m_pModuleData[m_Maddr]._inputEnergy;
													
													 if((tmpdat>preEnergy)&&(preEnergy>0)){//1,新读取值必需大于初值(前一次取样值),且初始值需大于0
														 m_pAcData->totalEnergy += tmpdat- preEnergy;
														 //SET_DATA(INPUT_ENERGY,m_Maddr,tmpdat);
														 m_pModuleData[m_Maddr]._inputEnergy = tmpdat;
													 }
													 else {
														 //SET_DATA(INPUT_ENERGY,m_Maddr,tmpdat);
														 m_pModuleData[m_Maddr]._inputEnergy = tmpdat;
													 }
													
													
																
												}								
											 
					     }
									
 }
 
uint8_t CanRuleLn::dealWithData(PCanData pCanbuf)
{
	
	      LeiNengSN *pSn=m_psn;
        Lnid * pid=(Lnid *)&pCanbuf->id;
	      Lndata *plndat=(Lndata *)pCanbuf->data;
	
	      if(
					  (((pid->st_protocol)==NORMAL)&&((pid->st_systemType)==m_moduleType))
				  )
				{
					if(plndat->st_mType==READ_SERIAL_RESPONSE)//读模块序列号响应
					{
						
						   if((plndat->st_cmdType==0)&&(plndat->st_cmdData==0)) 
							{	
							
								  return RECV_SN_ERROR ;//排除序列号为0的情况
								
							}
						
						
						
						
						
					     while(pSn!=NULL)
							 {	

								if((pSn->st_snH==plndat->st_cmdType)&& //收到模块广播序列号已存在
									 (pSn->st_snL==plndat->st_cmdData)){ 
								   
										 
				              if(pSn->st_addr == 0) return RULEERROR;
										 
										  uint8_t addr=pSn->st_addr;
										 
										    if(
															( ((((uint32_t)1<<(addr-1))&m_ModuleAddrlist)!=0)&& //已分配模块地址
																((((uint32_t)1<<(addr-1))&(*m_pModuleCommStatus))==0) //模块不响应地址分配指令
															)
												  )
												      
												{
													  
																if(pid->st_sAddr==addr)//应对模块已成功分配，但监控收不到模块地址分配响应的情况
														 {
															 
															 (*m_pModuleCommStatus)|=((uint32_t)1<<(addr-1));//写入地址成功分配表对应位
															 m_pModuleManage->romveModuleMasklist=(*m_pModuleCommStatus);
															 if(*m_pModuleMaxCount<*m_pModuleCount)
							              	(*m_pModuleMaxCount)++;//模块有效数加1						
															
															 
														 }
													  else//模块地址分配失败，无响应返回
														{
															
															  deletSNList(pSn);
															  reSetData(addr);                     // 完整清理模块数据，避免残留数据导致同一模块出现在多个gPvData槽位
															 m_ModuleAddrlist&=~((uint32_t)1<<(addr-1));//清除地址分配表对应位
															 (*m_pModuleCount)--;//模块存活数减1
														
														}
													
												}
											  else if( ((((uint32_t)1<<(addr-1))&m_ModuleAddrlist)!=0)&& //已分配模块地址
													       ((((uint32_t)1<<(addr-1))&(*m_pModuleCommStatus))!=0) //模块已响应地址分配指令
												        )   
												{
													  pSn->st_onlinetimer=ONLINE_TIME;//侦测到有模块，复位时间计数
													   if(pid->st_sAddr!=addr)//模块已存信息已存在，获取模块ID地址与记录地址不致
																{
																	 
																  //地址设置打包
																  // pSn->st_onlinetimer=ONLINE_TIME;//侦测到有模块，复位时间计数
																	 pid->st_dAddr=BROADCAST;
																	 pid->st_sAddr=MONITOR_S;
																	 pid->st_Snl=0;
																	 pid->st_rev=0;
																	 
																	 plndat->st_mType=SET_MODULE_ADDR;
																	 plndat->st_mAddrandFrame= addr;//重新设置模块地址
																	 //序列号已在pCanbuf->data中不用再打包
																     if(m_pcan != NULL)
																		 {
																				 m_pcan->send(pCanbuf);
																		 }
																		 return SET_ADDR ;  
																}
													
												}
									      return MENERROR;
									 }//有相同序列号返回
								
									 if(pSn->st_pNext!=NULL)//查找下一序列号是否为空
									 {
										 pSn= pSn->st_pNext;//指向序列号列表的下一项	
									 }
									 else
									 {        //找到最后节点
										 break;//当前节点的后前节点为空，则当前节点为最后点节，
									 }
							 }
								if(pSn==NULL){//第一次检测到模块
								
										//pSn=(LeiNengSN *)pvPortMalloc (sizeof(LeiNengSN));//伸请内存
										pSn=applySNList();//伸请内存 静态
										if(pSn==NULL)return MENERROR;
										m_psn=pSn;
										pSn->st_pPre=NULL;
							  }
								else{
									    pSn->st_pNext=applySNList();//伸请内存 静态
							      	if(pSn->st_pNext==NULL)return MENERROR;
								       pSn->st_pNext->st_pPre=pSn;
								       pSn=pSn->st_pNext;
								
							  }
								
							 if(pSn!=NULL){
							 
								   pSn->st_snH=plndat->st_cmdType;//存入序列号高16位
								   pSn->st_snL=plndat->st_cmdData;//存入序列号低32位
								   pSn->st_pNext=NULL;//将指向下一序号表项指针清空
								   pSn->st_onlinetimer=FIRST_ONLINE_TIME;
								 
								 
									 for(uint8_t i=0;i<32;i++) {
									  
												if((((uint32_t)1<<i)&m_ModuleAddrlist)==0){//找到未分配的地址
												
														pSn->st_addr=i+1;//设置地址
													(*m_pModuleCount)++; 
													 m_ModuleAddrlist|=((uint32_t)1<<i);//将地址列表对应位置1，表示该位置已占用
												
													break;
												}
									 }
								 
								 
								 {//地址设置打包
									 pid->st_dAddr=BROADCAST;
									 pid->st_sAddr=MONITOR_S;
								   pid->st_Snl=0;
								   pid->st_rev=0;
									 
									 plndat->st_mType=SET_MODULE_ADDR;
									 plndat->st_mAddrandFrame= pSn->st_addr;
									 //序列号已在pCanbuf->data中不用再打包
	  
								 }
								 								 
							 }
					 
							 if(m_pcan != NULL)
							 {
									 m_pcan->send(pCanbuf);
							 }
							 return SET_ADDR ; 
							 
					}
					
					else if(plndat->st_mType==SET_DATA_RESPONSE)//设置模块数据据响应
					{  
						  if(bswap_16(plndat->st_cmdType)==CMD_SET_ADDR)
						  { 
								
								if((pid->st_sAddr == 0) || (pid->st_sAddr > MODULE_NUM)) return RULEERROR;
								m_Maddr=pid->st_sAddr-1;
														
								(*m_pModuleCommStatus)|=((uint32_t)1<<(bswap_32(plndat->st_cmdData)-1));//写入地址成功分配表对应位
								 m_pModuleManage->romveModuleMasklist=(*m_pModuleCommStatus);
				 
							
								if(*m_pModuleMaxCount<*m_pModuleCount)
								(*m_pModuleMaxCount)++;//模块有效数加1
								
							 
	
					     }
			
							
							 return _NONE_;
					}
					else if(plndat->st_mType==READ_DATA_RESPONSE)//读模块数据据响应
					{   
						
						   while(pSn!=NULL)//模块在线定时器复位
							 {
								 if(pid->st_sAddr==pSn->st_addr)
								 {
									 pSn->st_onlinetimer=ONLINE_TIME;
									 break;
								 }
									pSn=pSn->st_pNext;
							 }

               dataDistribution( pCanbuf);

					}
				
					
				
				}
							
  
				  return _NONE_;	
	          
}


void CanRuleLn::dealWithDataOnPort(void)
{
	  
	   if(m_pcan == NULL)
    {
        return;
    }
		
	   CanData canBuf;
	
	   while (m_pcan->receive_message(&canBuf)){
			 
			      dealWithData(&canBuf);
		 }
}



void CanRuleLn::bendPort(CanPortA *_canport)
{
	 
     	m_pcan  = _canport;
}

bool  CanRuleLn::pollingModuleCmd(void)
{

	  CanData canBuf;
	  Lnid * pid=(Lnid *)&canBuf.id;
		Lndata *plndat=(Lndata *)&canBuf.data;  
	
	      
	
	    if(m_WaitTimer>0)
			m_WaitTimer--;//让出总线时间倒计时
				
			if(((*m_pModuleCommStatus)!=0)&&(m_WaitTimer==0))
			{
	       
				  m_cmd++;
				  if(m_cmd==m_listEnd) m_cmd=0;

          m_WaitTimer=WAIT_REC_TIME;//所有指令轮询一轮后，等待一段时间，让出总线
				  {//设置打包

						 pid->st_protocol=NORMAL;
						 pid->st_systemType=m_moduleType;
						 pid->st_dAddr=BROADCAST;//addr+1;
						
			
						 pid->st_sAddr=MONITOR_S;
						 pid->st_Snl=0;
						 pid->st_rev=0;
						 
						 plndat->st_eType=NO_ERROR;
						 plndat->st_mType=READ_DATA;
						 plndat->st_mAddrandFrame=0;
						 plndat->st_cmdType=bswap_16((uint16_t) m_cmdlist[m_cmd]);//数据储存以小端模式，需转为大端模式发送
						 plndat->st_cmdData=0;	 
						
					
					}
				
				
					   if(m_pcan != NULL)
						 {
							   m_pcan->send(&canBuf);
						 }

						 return true;
					
			}

				
	
	
			return false;
	
}

void  CanRuleLn::SendCmd(SendCmdData *pdata)
{
	  if(pdata->modueType != m_moduleType) return ; //参数不属于当前模块，退出
	  
		CanData canBuf;
	  Lnid * pid=(Lnid *)&canBuf.id;
		Lndata *plndat=(Lndata *)&canBuf.data;  
	  
	   pid->st_protocol=NORMAL;
		 pid->st_systemType=m_moduleType;
		 pid->st_dAddr=pdata->addr;//addr+1
	
	
	   pid->st_sAddr=MONITOR_S;
		 pid->st_Snl=0;
		 pid->st_rev=0;
			 
		 plndat->st_eType=NO_ERROR;
		 plndat->st_mType=SET_DATA_CMD;
		 plndat->st_mAddrandFrame=0;
		 plndat->st_cmdType=bswap_16((uint16_t) m_cmdlist[pdata->cmdType]);//数据储存以小端模式，需转为大端模式发送
	   plndat->st_cmdData=bswap_32(pdata->data);
	
	
		 if(m_pcan != NULL)
		 {
				 m_pcan->send(&canBuf);
		 }

					
}



//void CanRuleLn::bendModuleMem(LeiNengSN **ppLnbur,ModuleData **ppmoduledata, ModuleManage **ppmange,ModuleCtrl **ppctrl,AcData **ppAcData)
void CanRuleLn::bendModuleMem(LeiNengSN** ppLnbur,
                             ModuleData** ppModuleData,
                             ModuleManage** ppManage,
                             ModuleCtrl** ppCtrl,
                             AcData** ppAcData)
{
	
	    // 1. 校验必填的二级指针是否为NULL（核心：避免野指针）
    if (ppLnbur == NULL || ppModuleData == NULL || ppManage == NULL || ppCtrl == NULL)
    {
        // printf("Error: bendModuleMem - 必填二级指针为空！\n");
        return;
    }

    // 2. 校验必填参数的解引用指针是否为NULL（避免空指针赋值）
    if (*ppLnbur == NULL || *ppModuleData == NULL || *ppManage == NULL || *ppCtrl == NULL)
    {
        // printf("Error: bendModuleMem - 解引用后的结构体指针为空！\n");
        return;
    }

    // 3. 赋值类成员变量（必填参数直接赋值，可选参数简化处理）
    m_pLeiNengSN = *ppLnbur;
    m_pModuleData = *ppModuleData;
    m_pModuleManage = *ppManage;
    m_pModuleCtrl = *ppCtrl;
    m_pAcData = (ppAcData != NULL) ? *ppAcData : NULL; // 简化三目运算符

    // 4. 记录ModuleManage中状态变量的地址（修正拼写错误，确保指针有效）
    m_pModuleCommStatus = &m_pModuleManage->moduleCommStatus;
    m_pModuleCount = &m_pModuleManage->moduleCount;
    m_pModuleMaxCount = &m_pModuleManage->moduleMaxCount;

    // 5. 初始化模块管理字段（用宏定义替代硬编码，添加注释）
    m_pModuleManage->setModuleVoltage = MODULE_TARGET_VOLTAGE; // 模块目标电压：53.5V（mV）
    m_pModuleManage->totalModuleCurr = 0;                     // 总模块电流初始化为0
	  m_pModuleManage->totalRate = 0; 
		
		
			for(uint8_t i = 0; i < MODULE_NUM; i++)
			{
					m_pLeiNengSN[i].st_snH = 0;
					m_pLeiNengSN[i].st_snL = 0;
					m_pLeiNengSN[i].st_pPre = NULL;
					m_pLeiNengSN[i].st_pNext = NULL;
					m_pLeiNengSN[i].st_addr = 0;
					m_pLeiNengSN[i].st_onlinetimer = 0;
			}
}



int applyModuleMem(LeiNengSN **ppLnbur,ModuleData ** ppData,ModuleManage ** ppmange,ModuleCtrl **ppctrl,AcData **ppAcData)
{
	 // 1. 校验必填参数（ppAcData为可选参数，不校验NULL）
    if (ppLnbur == NULL || ppData == NULL || ppmange == NULL || ppctrl == NULL)
    {
        return -1; // 必填参数为空，返回参数错误
    }


     // 2. 逐个独立分配内存，天然对齐
    *ppmange = (ModuleManage *)pvPortMalloc(sizeof(ModuleManage));
    if(*ppmange == NULL) return -2;
    memset(*ppmange, 0, sizeof(ModuleManage));  // 清零所有管理字段

    *ppctrl = (ModuleCtrl *)pvPortMalloc(sizeof(ModuleCtrl));
    if(*ppctrl == NULL) return -2;

    if(ppAcData != NULL)
    {
        *ppAcData = (AcData *)pvPortMalloc(sizeof(AcData));
        if(*ppAcData == NULL) return -2;
    }

    *ppData = (ModuleData *)pvPortMalloc(sizeof(ModuleData) * MODULE_NUM);
    if(*ppData == NULL) return -2;

    *ppLnbur = (LeiNengSN *)pvPortMalloc(sizeof(LeiNengSN) * MODULE_NUM);
    if(*ppLnbur == NULL) return -2;

		
		
		for (uint8_t i = 0; i < MODULE_NUM; i++)   //将所有开关状态初始化为关机
    {
        (*ppData)[i]._onoff = 1;
    }

    return 0; // 内存分配成功
	
}



// ===================================================================
//                   整流模块限流
// ===================================================================

/**
 * @brief 从Flash读取模块负载率并应用到所有模块的_loadfact
 *        上电初始化时调用一次；菜单设置保存后调用一次
 */
void CanRuleLn::applyModuleLoadFactor()
{
    uint32_t val;
    if (!s_fnParaGet || !s_fnParaGet(MODULE_C_FAC_EFF, &val))
        return;

    uint8_t factor = (uint8_t)((val >> 8) & 0xFF);   // ID71 Byte1: 模块负载率
    if (factor < 1 || factor > 150)
        return;

    // 遍历所有模块槽位（不区分在线/离线），reSetData 会保护离线模块的 _loadfact
    for (uint8_t i = 0; i < MODULE_NUM; i++) {
        m_pModuleData[i]._loadfact = factor;
    }
    // CAN 轮询会自动检测 _getlimitI ≠ _RateI × _loadfact，下发新限流值
}

/**
 * @brief 从Flash读取各相限功率/效率参数，计算各相单模块DC输出功率(W)
 *        公式: singlelimitP_X(W) = PWR_LIM_X(0.1kW) × EFF(%)
 *        电压换算推迟到 getEffectiveRateI() 中实时计算
 *        上电初始化时调用一次；菜单修改限功率/效率后调用一次；模块数变化时调用一次
 */
void CanRuleLn::applyPhasePowerLimit()
{
    uint32_t val;
    uint16_t pwrA = 0, pwrB = 0, pwrC = 0;
    uint8_t  eff  = 96;

    if (s_fnParaGet && s_fnParaGet(MODULE_POWER_AB, &val)) {
        pwrA = (uint16_t)((val >> 16) & 0xFFFF);   // ID70 高16: A相限功率
        pwrB = (uint16_t)(val & 0xFFFF);           // ID70 低16: B相限功率
    }
    if (s_fnParaGet && s_fnParaGet(MODULE_C_FAC_EFF, &val)) {
        pwrC = (uint16_t)((val >> 16) & 0xFFFF);   // ID71 高16: C相限功率
        eff  = (uint8_t)(val & 0xFF);              // ID71 Byte0: 模块效率
    }

    uint8_t cntA = m_pModuleManage->moduleCountA;
    uint8_t cntB = m_pModuleManage->moduleCountB;
    uint8_t cntC = m_pModuleManage->moduleCountC;

    // 单模块DC输出功率: pwr(0.1kW) × eff(%) = W
    // e.g. 421 × 96 = 40416W（该相总功率），再除以模块数得单模块功率
    if (cntA > 0) { m_pModuleManage->singlelimitP_A = (uint16_t)((uint32_t)pwrA * eff / cntA); }
    else          { m_pModuleManage->singlelimitP_A = 0; }

    if (cntB > 0) { m_pModuleManage->singlelimitP_B = (uint16_t)((uint32_t)pwrB * eff / cntB); }
    else          { m_pModuleManage->singlelimitP_B = 0; }

    if (cntC > 0) { m_pModuleManage->singlelimitP_C = (uint16_t)((uint32_t)pwrC * eff / cntC); }
    else          { m_pModuleManage->singlelimitP_C = 0; }
}


// ===================================================================
//                      模块休眠控制实现
// ===================================================================

/**
 * @brief 获取模块有效额定电流(A)，受负载率系数和相位限功率约束
 *        effectiveRateI = min(_RateI × _loadfact / 100, singlelimitP_phyX / V)
 *        用于 calcLoadRatio / shouldSkipSleep 的分母计算，反映模块真实最大输出能力
 *        电压换算在此实时计算，自动跟随 setModuleVoltage 变化
 */
float CanRuleLn::getEffectiveRateI(uint8_t idx)
{
    uint8_t rateI    = m_pModuleData[idx]._RateI;     // A
    uint8_t loadfact = m_pModuleData[idx]._loadfact;  // %
    float effective = (float)rateI * loadfact / 100.0f; // A（浮点）

    uint16_t vOut = m_pModuleManage->setModuleVoltage; // mV
    if (vOut == 0) return effective;  // 电压未就绪，只用负载率限流

    uint8_t phy = m_pModuleData[idx]._phyaddr;
    uint16_t phaseLimitP = 0;  // W（单模块）
    if      (phy == 1) phaseLimitP = m_pModuleManage->singlelimitP_A;
    else if (phy == 2) phaseLimitP = m_pModuleManage->singlelimitP_B;
    else if (phy == 3) phaseLimitP = m_pModuleManage->singlelimitP_C;

    if (phaseLimitP > 0) {
        // I(A) = P(W) × 1000 / V(mV)
        float phaseLimitI = (float)phaseLimitP * 1000.0f / (float)vOut;
        if (phaseLimitI < effective) effective = phaseLimitI;
    }
    return effective;
}

/**
 * @brief 初始化休眠控制所有成员变量
 */
void CanRuleLn::initSleepControl()
{
    m_sleepEnabled       = false;
    m_sleepMinCount      = 1;      // 默认至少保留1个模块
    m_sleepLoadRatio     = 500;    // 默认50.0%带载率触发休眠
    m_wakeLoadRatio      = 800;    // 默认80.0%带载率触发唤醒
    m_rotateTimeMin      = 1440;   // 默认24小时轮换一次
    m_dischargeWakeMin   = 30;     // 默认放电30分钟后强制唤醒

    m_sleepBitmap        = 0;
    m_rotateTimerMin     = 0;
    m_lastRotateIdx      = 0;
    m_lastModuleCount    = 0;
    m_sleepPhaseCount    = 0;
    m_sleepDischargeDebounce = 0;
    m_sleepDischargeTime     = 0;
    m_rotatePendingWakeIdx   = 0xFF;
    m_rotatePendingSleepIdx  = 0xFF;
    m_rotatePendingTimer     = 0;

    // 仿真测试
    m_simEnable   = false;
    m_simModuleIo = 0;

    // 防振荡
    m_skipSleepWarning  = false;
    m_skipSleepCurRatio  = 0;
    m_skipSleepPostRatio = 0;

    memset(m_sleepPhaseSort, 0, sizeof(m_sleepPhaseSort));

    // 立即经注入的参数访问接口加载正确参数，覆盖上面硬编码的临时默认值
    updateSleepParamsFromFlash();
}

/**
 * @brief 从Flash加载休眠参数到成员变量
 *        在 initSleepControl() 和 loadParaFromFlash() 之后调用
 */
void CanRuleLn::updateSleepParamsFromFlash()
{
    uint32_t val;

    if (s_fnParaGet && s_fnParaGet(SLEEP_EN_MIN, &val))
    {
        m_sleepEnabled  = (((val >> 24) & 0xFF) != 0);    // ID69 Byte3: 休眠使能
        m_sleepMinCount = (uint8_t)((val >> 16) & 0xFF);  // ID69 Byte2: 最小保留模块数
    }

    if (s_fnParaGet && s_fnParaGet(SLEEP_RATIO, &val))
    {
        m_sleepLoadRatio = (uint16_t)((val >> 16) & 0xFFFF);  // ID67 高16: 休眠带载率
        m_wakeLoadRatio  = (uint16_t)(val & 0xFFFF);          // ID67 低16: 唤醒带载率
    }

    if (s_fnParaGet && s_fnParaGet(SLEEP_TIME, &val))
    {
        m_rotateTimeMin    = (uint16_t)((val >> 16) & 0xFFFF); // ID68 高16: 轮换时间(分)
        m_dischargeWakeMin = (uint16_t)(val & 0xFFFF);         // ID68 低16: 放电唤醒时间(分)
    }
}

/**
 * @brief 休眠控制主入口（每周期调用一次）
 * @param elapsedMinutes 自上次调用以来经过的分钟数
 */
void CanRuleLn::sleepControlTick(uint32_t elapsedMinutes, uint32_t elapsedSeconds)
{
    if (m_pModuleManage == NULL)
        return;

    if (!m_sleepEnabled) {
        // 关闭休眠时，唤醒所有已休眠的模块
        if (m_sleepBitmap != 0)
            emergencyWakeAll();
        return;
    }

    if (*m_pModuleCount == 0)
        return;

    // ---- 0. 模块在线数变化：全部唤醒，重建排序，重新评估 ----
    if (*m_pModuleCount != m_lastModuleCount) {
        m_lastModuleCount = *m_pModuleCount;
        emergencyWakeAll();
        rebuildPhaseSortList();
        // 不 return，继续进入后续休眠/唤醒判断
    }

    // ---- 1. 异常唤醒检查：电池处于放电态时累计计时，超时强制唤醒 ----
    // 仅放电态累加 m_sleepDischargeTime，非放电态清零；不再使用 battLastedTime 历史累计
    /* P1: 电池状态经注入回调查询（User 层实现），BSP 不再依赖 PbBatteryManager */
    bool discharging = (s_fnBatteryDischarging != NULL) && s_fnBatteryDischarging();
    if (discharging) {
        m_sleepDischargeTime += elapsedSeconds;   // 仅放电态按实际间隔累加（秒）
        if (m_dischargeWakeMin > 0 && (m_sleepDischargeTime / 60) >= m_dischargeWakeMin) {
            emergencyWakeAll();                    // 内部会清零 m_sleepDischargeTime
            m_sleepDischargeDebounce = 3;          // 冷却期=3次调用(3×20s=1分钟)，防止抖动反复触发
        }
    } else {
        m_sleepDischargeTime = 0;                  // 非放电态清零，避免历史残留永久压制休眠
    }

    // 冷却期内跳过后续逻辑
    if (m_sleepDischargeDebounce > 0) {
        m_sleepDischargeDebounce--;
        return;
    }

    // ---- 2. 轮换处理（两阶段确认，每 tick 调用，内部用 pending 状态机）----
    if (m_rotateTimeMin > 0) {
        m_rotateTimerMin += elapsedMinutes;
    }
    rotateModules(elapsedSeconds);   // 有 pending 则确认/关旧模块；无 pending 且轮换计时到则发起新轮换（计时清零在内部发起时处理）


    // ---- 3. 休眠周期未激活时重建排序表（整个休眠周期内保持不变） ----
    if (m_sleepBitmap == 0) {
        rebuildPhaseSortList();
    }

    // ---- 4. 根据带载率决定休眠/唤醒 ----
    uint32_t awakeIo, awakeRateI;
    uint16_t loadRatio = calcLoadRatio(awakeIo, awakeRateI);
    uint8_t  awakeCount = getAwakeModuleCount();

    // 额定电流数据未就绪时跳过本轮决策，避免将 loadRatio=0 误判为轻载而错误休眠
    if (loadRatio == 0xFFFF) {
        return;
    }

    // 轮换 pending 进行中：暂停自动休眠/唤醒，避免自动休眠抢关旧模块导致无电池掉电
    // 旧模块的关闭完全交由 rotateModules 的两阶段确认逻辑在稳定延时后处理
    bool rotateBusy = (m_rotatePendingWakeIdx != 0xFF);

    // 负载低于休眠阈值 → 休眠一个模块（每tick最多一个）
    // 休眠前预判：确保后睡眠带载率不会触发立即唤醒
    if (!rotateBusy && loadRatio < m_sleepLoadRatio && awakeCount > m_sleepMinCount) {
        if (!shouldSkipSleep(awakeIo, awakeRateI)) {
            trySleepOneModule();
        }
    }

    // 负载高于唤醒阈值 → 唤醒一个模块（每tick最多一个）
    if (!rotateBusy && loadRatio > m_wakeLoadRatio && m_sleepBitmap != 0) {
        tryWakeOneModule();
    }
}

/**
 * @brief 获取当前唤醒中的模块数量
 *        唤醒 = 在线 + 不在休眠位图中
 */
uint8_t CanRuleLn::getAwakeModuleCount()
{
    uint8_t count = 0;
    uint32_t commStatus = *m_pModuleCommStatus;

    for (uint8_t i = 0; i < m_pModuleManage->moduleMaxCount; i++) {
        if ((commStatus & (1u << i)) != 0 &&           // 模块在线
            (m_sleepBitmap & (1u << i)) == 0) {         // 不在休眠中
            count++;
        }
    }
    return count;
}

/**
 * @brief 计算模块带载率（千分比）
 *        带载率 = (总输出电流 / 唤醒模块总额定电流) * 1000
 */
uint16_t CanRuleLn::calcLoadRatio(uint32_t &outAwakeIo, uint32_t &outAwakeRateI)
{
    uint32_t totalAwakeIo = 0;
    uint32_t totalAwakeRateI = 0;
    uint32_t commStatus = *m_pModuleCommStatus;

    if (m_simEnable) {
        // ---- 仿真模式：系统总电流固定，由唤醒模块共同分担 ----
        totalAwakeIo = m_simModuleIo;
        for (uint8_t i = 0; i < m_pModuleManage->moduleMaxCount; i++) {
            if ((commStatus & (1u << i)) != 0 &&
                (m_sleepBitmap & (1u << i)) == 0) {
                totalAwakeRateI += (uint32_t)getEffectiveRateI(i);
            }
        }
        if (totalAwakeRateI == 0) return 0xFFFF;
    } else {
        // ---- 正常模式：累积真实模块电流 ----
        for (uint8_t i = 0; i < m_pModuleManage->moduleMaxCount; i++) {
            if ((commStatus & (1u << i)) != 0 &&           // 模块在线
                (m_sleepBitmap & (1u << i)) == 0) {         // 不在休眠中
                totalAwakeIo += m_pModuleData[i]._Io;
                totalAwakeRateI += (uint32_t)getEffectiveRateI(i);
            }
        }
        if (totalAwakeRateI == 0) return 0xFFFF;  // 哨兵值：表示_RateI数据未就绪
    }

    // _Io / (effectiveRateI * 100) = 负载率，千分比: (_Io * 10) / effectiveRateI
    // 多模块聚合等效: sum(_Io) * 10 / sum(effectiveRateI)
    // effectiveRateI = min(_RateI × _loadfact/100, singlelimitP_X × 1000 / Vout)，反映模块真实最大输出能力
    outAwakeIo   = totalAwakeIo;
    outAwakeRateI = totalAwakeRateI;
    return (uint16_t)((totalAwakeIo * 10) / totalAwakeRateI);
}

/**
 * @brief 重建按相位排序的模块地址列表
 *        规则：按A(1)→B(2)→C(3)分组，组内按地址升序
 *        若所有模块相位为0，则按地址升序排列
 */
void CanRuleLn::rebuildPhaseSortList()
{
    m_sleepPhaseCount = 0;
    uint32_t commStatus = *m_pModuleCommStatus;

    // 收集所有在线模块的(地址, 相位)
    struct {
        uint8_t addr;
        uint8_t phase;
    } mods[MODULE_NUM];
    uint8_t modCount = 0;

    for (uint8_t i = 0; i < m_pModuleManage->moduleMaxCount; i++) {
        if ((commStatus & (1u << i)) != 0) {
            mods[modCount].addr  = i + 1;
            mods[modCount].phase = m_pModuleData[i]._phyaddr;
            modCount++;
        }
    }

    if (modCount == 0) return;

    // 判断是否所有相位都为0
    bool allPhaseZero = true;
    for (uint8_t i = 0; i < modCount; i++) {
        if (mods[i].phase > 0) { allPhaseZero = false; break; }
    }

    if (allPhaseZero) {
        // 全部相位为0 → 按地址升序
        for (uint8_t i = 0; i < modCount; i++) {
            m_sleepPhaseSort[i] = mods[i].addr;
        }
        m_sleepPhaseCount = modCount;
    } else {
        // 按相位分组：A(1) → B(2) → C(3)，组内按地址升序
        m_sleepPhaseCount = 0;
        for (uint8_t ph = 1; ph <= 3; ph++) {
            for (uint8_t i = 0; i < modCount; i++) {
                if (mods[i].phase == ph) {
                    m_sleepPhaseSort[m_sleepPhaseCount++] = mods[i].addr;
                }
            }
        }
        // 相位为0的模块放最后
        for (uint8_t i = 0; i < modCount; i++) {
            if (mods[i].phase == 0) {
                m_sleepPhaseSort[m_sleepPhaseCount++] = mods[i].addr;
            }
        }
    }
}

/**
 * @brief 在排序列表中查找候选休眠/唤醒模块
 * @param mode FIND_SLEEP: 从末尾找可休眠模块  FIND_WAKE: 从开头找可唤醒模块
 * @return 模块索引(0-based)，-1 表示无候选
 */
int8_t CanRuleLn::findCandidate(CanRuleLn::SleepCandidate mode)
{
    if (m_sleepPhaseCount == 0) return -1;
    uint32_t commStatus = *m_pModuleCommStatus;

    if (mode == FIND_SLEEP) {
        // 从末尾向前：在线 + 开机 + 不在休眠位图
        for (int8_t idx = (int8_t)(m_sleepPhaseCount - 1); idx >= 0; idx--) {
            uint8_t addr = m_sleepPhaseSort[idx];
            if (addr == 0 || addr > MODULE_NUM) continue;
            uint8_t i = addr - 1;
            if ((commStatus & (1u << i)) == 0) continue;
            if (m_pModuleData[i]._onoff != MODULE_0N) continue;
            if ((m_sleepBitmap & (1u << i)) != 0) continue;
            return (int8_t)i;
        }
    } else { // FIND_WAKE
        // 从开头向后：在线 + 在休眠位图
        for (uint8_t idx = 0; idx < m_sleepPhaseCount; idx++) {
            uint8_t addr = m_sleepPhaseSort[idx];
            if (addr == 0 || addr > MODULE_NUM) continue;
            uint8_t i = addr - 1;
            if ((commStatus & (1u << i)) == 0) continue;
            if ((m_sleepBitmap & (1u << i)) == 0) continue;
            return (int8_t)i;
        }
    }
    return -1;
}

/**
 * @brief 尝试休眠一个模块（每次只休眠一个）
 *        优先休眠排序列表中靠后的模块
 */
void CanRuleLn::trySleepOneModule()
{
    uint8_t awakeCount = getAwakeModuleCount();
    if (awakeCount <= m_sleepMinCount) return; // 已达最小保留数

    int8_t candidate = findCandidate(FIND_SLEEP);
    if (candidate < 0) return;

    m_pModuleData[candidate]._setonff = MODULE_0FF;
    m_sleepBitmap |= (1u << candidate);
    m_pModuleManage->onoffSrcBitmap |= (1u << candidate); // 标记为自动控制来源
}

/**
 * @brief 尝试唤醒一个模块（每次只唤醒一个）
 *        优先唤醒排序列表中靠前的模块
 */
void CanRuleLn::tryWakeOneModule()
{
    if (m_sleepBitmap == 0) return;

    int8_t candidate = findCandidate(FIND_WAKE);
    if (candidate < 0) return;

    m_pModuleData[candidate]._setonff = MODULE_0N;
    m_sleepBitmap &= ~(1u << candidate);
    m_pModuleManage->onoffSrcBitmap |= (1u << candidate); // 标记为自动控制来源
}

/**
 * @brief 预判休眠后是否会触发立即唤醒（防振荡保护）
 *        找到候选休眠模块，计算后睡眠带载率，若超过唤醒阈值则跳过本次休眠
 * @return true  = 会振荡，应跳过休眠
 *         false = 安全，可以休眠
 */
bool CanRuleLn::shouldSkipSleep(uint32_t totalAwakeIo, uint32_t totalAwakeRateI)
{
    m_skipSleepWarning = false;

    // ---- 1. 找到候选休眠模块 ----
    int8_t candidateIdx = findCandidate(FIND_SLEEP);
    if (candidateIdx < 0) return true; // 无候选模块，跳过

    // ---- 2. 计算后睡眠带载率（totalAwakeIo/awakeRateI 由 calcLoadRatio 传入，无需重复计算） ----
    uint32_t candidateRateI = (uint32_t)getEffectiveRateI(candidateIdx);
    if (candidateRateI >= totalAwakeRateI) return true; // 安全检查，避免除零

    uint32_t postRateI = totalAwakeRateI - candidateRateI;
    if (postRateI == 0) return true;

    uint16_t curRatio  = (uint16_t)((totalAwakeIo * 10) / totalAwakeRateI);
    uint16_t postRatio = (uint16_t)((totalAwakeIo * 10) / postRateI);

    // ---- 3. 判断：后睡眠带载率是否达到唤醒阈值 ----
    if (postRatio >= m_wakeLoadRatio) {
        m_skipSleepWarning  = true;  // 告警：振荡风险
        // 仅当前后值变化时才写入事件记录，避免连续重复记录
        if (curRatio != m_skipSleepCurRatio || postRatio != m_skipSleepPostRatio) {
            recordSleepSkipEvent(curRatio, postRatio);
        }
        m_skipSleepCurRatio  = curRatio;
        m_skipSleepPostRatio = postRatio;
        return true;                               // 跳过休眠
    }

    return false; // 安全，允许休眠
}

/**
 * @brief 模块轮换（两阶段确认式，避免无电池时"先关后开"掉电）
 *        阶段1（发起）：轮换计时到时，先给一个休眠模块发开机命令，记录待休眠旧模块，本次不关机
 *        阶段2（确认）：下一轮确认新模块已真实开机(_onoff==MODULE_0N)后，再给旧模块发关机命令
 *        每 tick 调用；pending 状态机驱动，带超时防止模块故障卡死
 */
void CanRuleLn::rotateModules(uint32_t elapsedSeconds)
{
    const uint16_t ROTATE_PENDING_TIMEOUT  = 300;  // 总超时(秒，5min)：等待开机确认，超时放弃避免卡死

    // ---- 阶段2：已有 pending（已发开机命令，等待确认）----
    if (m_rotatePendingWakeIdx != 0xFF) {
        uint8_t wake = m_rotatePendingWakeIdx;
        bool wakeOk = ((*m_pModuleCommStatus) & (1u << wake)) != 0  // 模块在线
                   && (m_sleepBitmap & (1u << wake)) == 0           // 已不在休眠位图
                   && (m_pModuleData[wake]._onoff == MODULE_0N);    // 模块真实返回已开机

        if (!wakeOk) {
            // 尚未确认开机：累计等待时长，超时则放弃本次轮换
            m_rotatePendingTimer += (uint16_t)elapsedSeconds;
            if (m_rotatePendingTimer >= ROTATE_PENDING_TIMEOUT) {
                m_rotatePendingWakeIdx  = 0xFF;
                m_rotatePendingSleepIdx = 0xFF;
                m_rotatePendingTimer    = 0;
                m_lastRotateIdx = (m_lastRotateIdx + 1) % m_sleepPhaseCount; // 推进索引，避免故障模块反复尝试
            }
            return;
        }

        // 已确认开机：ROTATE_SETTLE_SEC=0，下一任务周期立即关旧模块（无需额外稳定延时累积）

        // 执行关旧模块（仅当仍满足最小保留数）
        if (m_rotatePendingSleepIdx != 0xFF) {
            uint8_t si = m_rotatePendingSleepIdx;
            if (((*m_pModuleCommStatus) & (1u << si)) != 0
                && (m_sleepBitmap & (1u << si)) == 0
                && getAwakeModuleCount() > m_sleepMinCount) {
                m_pModuleData[si]._setonff = MODULE_0FF;
                m_sleepBitmap |= (1u << si);
                m_pModuleManage->onoffSrcBitmap |= (1u << si);
            }
        }
        // 清空 pending
        m_rotatePendingWakeIdx  = 0xFF;
        m_rotatePendingSleepIdx = 0xFF;
        m_rotatePendingTimer    = 0;
        return; // 完成一对轮换
    }

    // ---- 阶段1：无 pending，且轮换计时到，发起新轮换（仅发开机，不关机）----
    if (m_sleepPhaseCount == 0) return;
    if (m_rotateTimeMin > 0 && m_rotateTimerMin < m_rotateTimeMin) return; // 计时未到

    for (uint8_t n = 0; n < m_sleepPhaseCount; n++) {
        uint8_t idx = (m_lastRotateIdx + n) % m_sleepPhaseCount;
        uint8_t addr = m_sleepPhaseSort[idx];
        if (addr == 0 || addr > MODULE_NUM) continue;
        uint8_t i = addr - 1;

        // 找休眠中的模块
        if (((*m_pModuleCommStatus) & (1u << i)) == 0) continue;
        if ((m_sleepBitmap & (1u << i)) == 0) continue;

        // 唤醒此模块（仅打开发机标记，本次不关任何模块）
        m_pModuleData[i]._setonff = MODULE_0N;
        m_sleepBitmap &= ~(1u << i);
        m_pModuleManage->onoffSrcBitmap |= (1u << i);

        // 找一个非休眠模块作为"待休眠候选"，本次仅记录，不关机
        uint8_t pendingSleep = 0xFF;
        for (uint8_t m = 0; m < m_sleepPhaseCount; m++) {
            uint8_t sIdx = (idx + m_sleepPhaseCount - 1 - m) % m_sleepPhaseCount;
            if (sIdx == idx) continue;
            uint8_t sAddr = m_sleepPhaseSort[sIdx];
            if (sAddr == 0 || sAddr > MODULE_NUM) continue;
            uint8_t si = sAddr - 1;

            if (((*m_pModuleCommStatus) & (1u << si)) == 0) continue;
            if ((m_sleepBitmap & (1u << si)) != 0) continue;
            if (m_pModuleData[si]._onoff != MODULE_0N) continue;
            if (getAwakeModuleCount() <= m_sleepMinCount) continue; // 关后不低于保留数
            pendingSleep = si;
            break;
        }

        // 建立 pending，等待新模块确认开机后再关旧模块
        m_rotatePendingWakeIdx  = i;
        m_rotatePendingSleepIdx = pendingSleep;
        m_rotatePendingTimer    = 0;
        m_rotateTimerMin        = 0; // 发起轮换后清零计时，避免重复发起
        m_lastRotateIdx = (idx + 1) % m_sleepPhaseCount;
        return;
    }

    // 没找到可轮换的模块，索引+1
    if (m_sleepPhaseCount > 0) {
        m_lastRotateIdx = (m_lastRotateIdx + 1) % m_sleepPhaseCount;
    }
}

/**
 * @brief 异常情况：唤醒所有休眠模块
 *        用于电池长时间放电等需要全功率输出的场景
 */
void CanRuleLn::emergencyWakeAll()
{
    m_sleepDischargeTime = 0;   // 退出休眠，放电累计计时清零
    m_rotateTimerMin = 0;       // 退出休眠，轮换计时清零，避免上次休眠累计带入下次
    m_rotatePendingWakeIdx = 0xFF;   // 清除轮换 pending，避免唤醒后误关旧模块
    m_rotatePendingSleepIdx = 0xFF;
    m_rotatePendingTimer = 0;
    if (m_sleepBitmap == 0) return;

    for (uint8_t i = 0; i < m_pModuleManage->moduleMaxCount; i++) {
        if ((m_sleepBitmap & (1u << i)) != 0) {
            // 模块在线则发送开机命令
            if (((*m_pModuleCommStatus) & (1u << i)) != 0) {
                m_pModuleData[i]._setonff = MODULE_0N;
                m_pModuleManage->onoffSrcBitmap |= (1u << i);
            }
            m_sleepBitmap &= ~(1u << i);
        }
    }
}

// ===================================================================
//                      仿真测试接口实现
// ===================================================================

void CanRuleLn::setSimEnable(bool enable)
{
    m_simEnable = enable;
}

void CanRuleLn::setSimModuleIo(uint16_t io)
{
    m_simModuleIo = io;
}

void CanRuleLn::getSimStatus(uint16_t *io, uint8_t *awakeCount, uint32_t *sleepBitmap)
{
    if (io)          *io          = m_simModuleIo;
    if (awakeCount)  *awakeCount  = getAwakeModuleCount();
    if (sleepBitmap) *sleepBitmap = m_sleepBitmap;
}













