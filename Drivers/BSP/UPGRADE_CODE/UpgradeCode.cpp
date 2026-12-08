#include "./BSP/UPGRADE_CODE/UpgradeCode.h"



#include "./SYSTEM/uart/uart.h"
#include "./BSP/BACKUP_SRAM/backupsram.h"

#include <string.h>
#include <stdlib.h>


#define  UPGRADE_FLAG 0   //占用位置 0，1，2 1个位置4个字节
#define  FILE_LENTH   3   //占用位置 3
#define  UPGRADE_FLAG_0 0x5A5A5A5A
#define  UPGRADE_FLAG_1 0xA5A5A5A5
#define  UPGRADE_FLAG_2 0x12345678

UpgradeCode comUpgrade;

const char updatahead[]="MNC-EN";
const char CurrVer[]="0.0";
const char updataOK[]="{\"reply\":\"OK\"}";
const char updataErr[]="{\"reply\":\"ERROR\",\"type\":";
const char updataCRCErr[]="\"CheckSum Error\"}";
const char updataLen[]="\"Length Error\"}";
const char updataPacketErr[]="\"Current Packet Error\"}";
const char updataCmdErr[]="\"Command Error\"}";



//uint32_t ASC2_1206;//ASCII字模起始位置 固定为偏地址后8个字节
//uint32_t FONT_1206;//汉字模起始位置 //总共95个ascii码，每个占9个字节 再加上8字节信息码
//uint32_t FONT_TXT;//起始位置第4个字节，指定了汉字内码的偏移地址
//uint16_t FONT_LEN;


int8_t CheckCrc16(uint8_t *addr,uint32_t num,uint8_t *pcrc)
{
	unsigned short CRC_Temp = 0xFFFF; 
    uint8_t i;
    //uint16_t num=1043;
    
    while (num--) 
    {
      CRC_Temp ^= *addr++; 
      for (i = 0; i < 8; i++) 
      { 
          if (CRC_Temp & 1) 
          { 
              CRC_Temp >>= 1; 
              CRC_Temp ^= 0xA001; 
          } 
          else
          { 
              CRC_Temp >>= 1; 
          } 
       } 
     } 
    
		 if(CRC_Temp==*((uint16_t *)pcrc))
		 {
			   return 0;
			 
		 }
		 else
		 {
			   *((uint16_t *)pcrc)=CRC_Temp;
			   return -1;
		 }
  
}



UpgradeCode::UpgradeCode(void)
{
	
	

		 packlen=0;
		upDataErrCount=0;
		isUpDataTimeOut=TIMEOUT;

		*strDatatype=NULL;
		*strVer=NULL;
		*strCmd=NULL;
		  
	   UpdateFlag =0 ;
	   pTX_BUF = NULL;
     pRX_BUF = NULL;
	
	
		upgrade_flag[0]=0;
		upgrade_flag[1]=0;
		upgrade_flag[2]=0;
}




UpgradeCode::~UpgradeCode(void)
{
}


int8_t UpgradeCode::getInfodata(uint8_t *str)
{  uint8_t *tmphead=NULL;
	   tmphead = (uint8_t *)strstr((const char *)str,"H52C0");
	  if(tmphead==NULL) return -1;//不是本监控型号
      tmphead = (uint8_t *)strstr((const char *)str,"Data_Type");

	                    strtok(( char *)tmphead ,":\"");//Data_Type
	  strDatatype=(uint8_t *)strtok(NULL ,":\", ");////Data_Type内容
	                    strtok(NULL ,":\", ");//Ver
	       strVer=(uint8_t *)strtok(NULL ,":\", ");//Ver内容
	                    strtok(NULL ,":\", ");//Command
	       strCmd=(uint8_t *)strtok(NULL ,":\", ");//Command内容
	
	      return 0;
	
}
//	


bool UpgradeCode::InitUpgrade(uint8_t * send ,uint8_t *recv)
{
	
	if((send == NULL) || (recv == NULL)) return false;
	   pTX_BUF = send;
     pRX_BUF = recv;
	   
	  return true;
}


/* ============ 字库"备份模式"公共实现（串口 / 4G / U盘 三条路径共用） ============ */

/* 刷新运行字模指针：display.cpp 取模要用（与原来各升级路径直接写这 5 个全局一致） */
void FontRunPtrRefresh(void)
{
	FONT_LEN  = *(uint16_t *)FONT_DATA_BASE;                          /* 汉字长度 */
	ASC2_1206 = FONT_DATA_BASE + 8;                                   /* ASCII 字模起始(固定偏移 8 字节) */
	FONT_1206 = FONT_DATA_BASE + 8 + 384 * 9;                         /* 汉字模起始 */
	FONT_TXT  = FONT_DATA_BASE + (*((uint16_t *)FONT_DATA_BASE + 3)); /* 汉字内码偏移 */
	FONT_TXT2 = FONT_TXT + FONT_LEN * 2;                              /* 繁体内码偏移 */
}

/* 把字库暂存区(FONT_STAGE_BASE, bank1) 整包搬到运行区(FONT_DATA_BASE, bank0)，并回读比对。
   返回 1=成功 0=失败。调用前提：暂存区内容已通过校验(CRC16 / SHA256)。
   搬运期间不访问网络/U盘：任何中断只影响本次搬运，校验通过前旧字库一直可用。 */
uint8_t FontStageMoveToRun(uint32_t len)
{
	uint32_t off = 0;

	if (len == 0u || len > FONT_STAGE_MAX_SIZE) return 0;

	fmc_unlock();
	while (off < len) {
		uint32_t chunk = len - off;
		if (chunk > 4096u) chunk = 4096u;

		uint32_t dst = FONT_DATA_BASE + off;
		const uint32_t *src = (const uint32_t *)(FONT_STAGE_BASE + off);

		fmc_flag_clear(FMC_FLAG_END | FMC_FLAG_OPERR | FMC_FLAG_WPERR | FMC_FLAG_PGMERR | FMC_FLAG_PGSERR);
		if (FMC_READY != fmc_page_erase(dst)) { fmc_lock(); return 0; }

		for (uint32_t w = 0; w < (chunk + 3u) / 4u; w++) {
			if (FMC_READY != fmc_word_program(dst + w * 4u, src[w])) { fmc_lock(); return 0; }
		}
		off += chunk;
	}
	fmc_lock();

	/* 回读比对：确认真写进运行区（写失败/漏写会被抓住） */
	for (uint32_t i = 0; i < len; i++) {
		if (*(const uint8_t *)(FONT_DATA_BASE + i) != *(const uint8_t *)(FONT_STAGE_BASE + i)) return 0;
	}
	return 1;
}

void  UpgradeCode::SaveDataToFlash(uint16_t num,uint8_t *pdata)
{ 
	   fmc_state_enum  fmc_state;
	
	
	   fmc_unlock();
		  
	   fmc_flag_clear(FMC_FLAG_END | FMC_FLAG_OPERR | FMC_FLAG_WPERR | FMC_FLAG_PGMERR | FMC_FLAG_PGSERR);
		 
		 if((num-1)%4==0)//每4K擦除一次
	   {
			  fmc_state = fmc_page_erase(updataflashaddr+((num-1)*1024));
		 }
		 
		  
     
		 for(uint16_t i=0;i<256;i++)
		 {
		    fmc_state = fmc_word_program(updataflashaddr+((num-1)*1024) + 4 * i, *((uint32_t *)pdata + i));
		 }
		 
	  	fmc_lock();
		 
	
}


uint8_t * UpgradeCode::ReplyUpData(uint8_t cmd, uint8_t* asw,uint16_t * _plen)
{ uint8_t *psend=NULL,tt_size,_lenth,tt_size1=0;
	   *_plen=0;
	
	     if(pTX_BUF == NULL) return NULL;
	
	     if(asw==NULL)//返回0K
			 {
				  if((cmd==UPDATE_INIT)||(cmd==UPDATE_DOING))
					{tt_size=strlen(updataOK);
						_lenth=19+tt_size+3;
						psend=pTX_BUF;//send1363buf;//数据发送缓冲
					 memset(psend,0,_lenth);	//清零
					 memcpy(psend,updatahead,6);//写入头
					 memcpy(&psend[19],updataOK,tt_size);//回复 "reply":"Ok"
						
						
					}
				 
			 }
			 else//返回Error
			 {
				 
				   tt_size=strlen(updataErr);
				   tt_size1=strlen((const char *)asw);
						_lenth=19+tt_size+tt_size1+3;
				   psend=pTX_BUF;//send1363buf;//数据发送缓冲
					 memset(psend,0,_lenth);	//清零
					 memcpy(psend,updatahead,6);//写入头
					 memcpy(&psend[19],updataErr,tt_size);//回复 "reply":"ERROR"
				   strcat((char *)&psend[19],(const char *)asw);//写入错误类型
				 
				 
				 
				 
			 }
	
	
	
	    *((uint16_t*)&psend[6])=1;//填充版本号
				psend[8]=cmd;//命令
			*((uint16_t*)&psend[9])=_lenth;//长度
			  CheckCrc16(psend,_lenth-3,&psend[19+tt_size+tt_size1]);//设算校验和，_lenth-3扣除两字节CRC及0D，校验和数据回写到&psend[19+tt_size+tt_size1]
		  *((uint16_t*)&psend[_lenth-1])=0x0D;
	    *_plen=_lenth;//数据长度
			 return psend;
}






void UpgradeCode::ErrEscUpData(void)
{
	
	if(UpdateFlag>0)
	{
		UpdateFlag=0;
  }
}


bool UpgradeCode::IsInUpgrade(void)
{
	return UpdateFlag>0 ? true:false;
}

void UpgradeCode::CheckUpgradeTimeOut(void)
{
	   if(isUpDataTimeOut>0)
		{
			isUpDataTimeOut--;
		}
		if(isUpDataTimeOut==0)
		{
		
				ErrEscUpData();//清除标志位，释放分配的内存空间
			
		}
}


void SoftReset(void)
{
	
	__set_FAULTMASK(1);
	NVIC_SystemReset();
	
}


uint8_t * UpgradeCode::UpDateFlash(uint8_t *pdat,uint16_t * _plen,uint8_t ch)
{
	uint8_t *psend=NULL;
	UpDateInfo *upInfo;
	upInfo=(UpDateInfo *)&pdat[7];//由于字节对齐，要取命令字段的前一个字节

	isUpDataTimeOut=TIMEOUT;//升级通信超时
	if(upInfo->upcmd==UPDATE_INIT)//dat的内存空间由外部函数释放
	{
		uint8_t *pdata=&pdat[19];
		
		  
		

		   if(getInfodata(pdata)==-1)return 0;//型号不对结束升级
		
			 if(strDatatype==NULL) return 0;//无效类型结束升级
		   if(strcmp((const char *)strDatatype,"Code")==0)
			 {
				 updataflashaddr=FLASH_BACKUP_START;//程序备份空间
			 }
			 else if(strcmp((const char *)strDatatype,"HTML")==0)
			 {
				 updataflashaddr=0x8180000;//网页空间
			 }
			 else if(strcmp((const char *)strDatatype,"Font")==0)
			 {
				 updataflashaddr=FONT_STAGE_BASE;//字库空间,与display.cpp运行取模地址一致(0x080A0000)
			 }
			 else
			 {
				  return 0;//无效类型结束升级
			 }
			if(strVer==NULL) return 0;//无效版本号结束升级
			 
      if(strcmp((const char *)strVer,CurrVer)<=0)	return 0;	//若升级版本少于等于当前版本，结束本次升级
			 
				if(strCmd==NULL) return 0;   //无效命令号结束升级 
			 if(strcmp((const char *)strCmd,"Upgrade")==0)
			 {
				      UpdateFlag=ch;//1;//将通信设置为升级模式（数字节结束一帧），非升级模式为0D结束一帧


						  packlen=1046;//设置接收包长为1046
				     psend= ReplyUpData(UPDATE_INIT, NULL, _plen);//回复 "reply":"Ok"
				      upDataErrCount=0;//超时清零
				      PackNum=1;//数据包序号初始化
				     //fmc_unlock();//解锁flash
			
				 
				     
			 }	
       else
			 {
				 
				      
				       psend= ReplyUpData(UPDATE_INIT, (uint8_t *)updataCmdErr, _plen);//类型,校验错误 回复 "reply":"ERROR","Command Error"
				    //无效命令号结束升级 
			 }				 
				 
			 
		
		
		
		
		
	}
	else if((upInfo->upcmd==UPDATE_START)&&(UpdateFlag>0))
	{
	}
	else if((upInfo->upcmd==UPDATE_DOING)&&(UpdateFlag>0))
	{
		
		    if(CheckCrc16(&pdat[19],1024,&pdat[1043])==0)//升级帧每帧长度为1045
				{
					
					    if(PackNum==upInfo->cpcount)//目标包正确
							{
								   
								   SaveDataToFlash(PackNum,&pdat[19]);
                   // isUnlockFlash=1;//已经开始升级，已解锁flash,并擦除改写部分flash
								    psend= ReplyUpData(UPDATE_DOING, NULL, _plen);//回复 "reply":"Ok"
								    upDataErrCount=0;//超时清零
								 
										if(upInfo->tpcount==PackNum)//若当前包为最后一包，更改接收包长为22
										{
											 packlen=22;//校验包长为22
										}	
								    PackNum++;
							}
							else//目标包不正确
							{
                     upDataErrCount++;
								    if(upDataErrCount>10)//错误数超限
										{
											     ErrEscUpData();
											     psend[0]='\0';
													
										}
										else//未超限，则正常返回
										{
								       psend=     ReplyUpData(UPDATE_DOING, (uint8_t *)updataPacketErr, _plen);//类型,校验错误 回复 "reply":"ERROR","Current Packet Error"
										}
							}
					
					
				}
				else
				{
                     upDataErrCount++;
								    if(upDataErrCount>10)//错误数超限
										{
											    ErrEscUpData();
											    psend[0]='\0';
													
										}
										else//未超限，则正常返回
										{
					            psend=  ReplyUpData(UPDATE_INIT, (uint8_t *)updataCRCErr, _plen);//类型,校验错误 回复 "reply":"ERROR","CheckSum Error"
										}
				}
		
	}
	else if((upInfo->upcmd==UPDATE_STOP)&&(UpdateFlag>0))
	{
		if((PackNum-1)==upInfo->tpcount)//目标总包数正确  (（PackNum-1）:因为最后一包PackNum多加一）
				{
					   
					 if(CheckCrc16((uint8_t *)updataflashaddr,(PackNum-1)*1024,&pdat[19])==0)//升级帧每帧长度为1045
					 {
					   // fmc_lock();//上锁flash

						 UpdateFlag=0;
						 if(updataflashaddr==FLASH_BACKUP_START)//执行区的升级才重启
						 {
							 				 
							    upgrade_flag[0] = UPGRADE_FLAG_0;
					        upgrade_flag[1] = UPGRADE_FLAG_1;
					        upgrade_flag[2] = UPGRADE_FLAG_2;
							 
							 	write_to_backup_sram(UPGRADE_FLAG,upgrade_flag,3);//写入升级标
							  write_to_backup_sram(FILE_LENTH,(uint32_t *)&upInfo->tpcount, 1);//写入文件长度
							 
							 
							   upgrade_flag[0] = 0;
					        upgrade_flag[1] = 0;
					        upgrade_flag[2] = 0;
							 
							   read_from_backup_sram(UPGRADE_FLAG,upgrade_flag, 3);
							 
							 
							  SoftReset();//重启CPU
							 
							 
						 }
						 else if(updataflashaddr==FONT_STAGE_BASE)//字库：先搬入运行区再刷新指针
						 {
							/* CRC16 已校验暂存区整段；校验通过前运行字库一个字节都没动，
							   搬运失败则保持旧字库不变（暂存区是坏包，重下一次即可）。 */
							if(FontStageMoveToRun((uint32_t)(PackNum-1)*1024u)) FontRunPtrRefresh();
							 
							 

							 
						 }

					 }
				}
				
		
	}
	else if(upInfo->upcmd==UPDATE_ERR)
	{
            
		                upDataErrCount++;
								    if(upDataErrCount>10)//错误数超限
										{
											    ErrEscUpData();
											     psend[0]='\0';
													
										}//未超时，则正常返回错误
										else
										{
		                     psend= ReplyUpData(UPDATE_INIT, (uint8_t *)updataLen, _plen);//类型,长度错误   回复 "reply":"ERROR","Length Error"
										}

		
	}
	
	return psend;
}


uint8_t * UpgradeCode::handle_received_data(uint16_t * lenth) {
    uint8_t * psend = NULL;
	
	
	  if(pRX_BUF == NULL) {
			*lenth = 0;
			return NULL;
		}
	  

        
			
        if (UpdateFlag == 1) {
            psend = UpDateFlash(pRX_BUF, lenth, 1);
        } else if (memcmp(pRX_BUF, "MNC-EN", 6) == 0) {
            if (UpdateFlag == 0) {
                psend = UpDateFlash(pRX_BUF, lenth, 1);
            } else {
                psend = NULL;
                *lenth = 0;
            }
        }

     
		
  
    return psend;
}

void UpgradeCode::SetUpgrade(uint8_t *recvbuf)
{
	
	       if(recvbuf !=NULL )
				 {
					 pRX_BUF = recvbuf;
	         UpdateFlag = 1;
				 }
}



extern "C" void CheckChannelsUpgradeTime(void);   /* 见 InitAllFunAndPara.cpp */

/* 升级通信超时喂狗（TIMER6 中断调用，每 0.5s 一次）。
   实际升级跑在各通道实例 ch->upgrade 上（串口 ch_UART / 网口 ch_TCP / 4G ch_4G），
   原实现只喂全局单例 comUpgrade ? ch->upgrade.isUpDataTimeOut 永不递减，
   升级中断后 UpdateFlag 永远是 1（所有收到的帧都被当升级帧解析）? 必须断电才能恢复。
   现补齐各通道实例：30s 无帧 ? CheckUpgradeTimeOut() 归零 ? ErrEscUpData() 清标志 ? 自动恢复。 */
extern "C" void CheckUpDgradeTime(void)
{
	  comUpgrade.CheckUpgradeTimeOut();
	  CheckChannelsUpgradeTime();
}


