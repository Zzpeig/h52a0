#include "cydt1363.h"



CYDT1363 com1363;

CYDT1363::CYDT1363(void)
{
}

CYDT1363::~CYDT1363(void)
{
}


/***********************************************************/
//Ascii码转16进制数
//op:接收数据缓冲区
//pdat:待转换数据缓冲区
//返回:0转换失败,1转换成功
/***********************************************************/
uint8_t CYDT1363::AsciitoHex(uint8_t *op,uint8_t* pdat)//Ascii码转16进制数
{ 
	uint8_t i=2,tmp;
	  if(*pdat<0x30||*pdat>0x46) return 0;
	    if(*(pdat+1)<0x30||*(pdat+1)>0x46) return 0;
	   *op=0;
	while(i--)
	{
	    if( *pdat<0x40)
			{
				  tmp=*pdat-0x30;
				
			}
			if(*pdat>0x40)
			{
				tmp=*pdat-0x37;
			}
			   pdat++;
			
			  *op=*op|(tmp<<(i*4));
		}
	  return 1;
}

/***********************************************************/
//Ascii码转半字节十六进制数
//op:接收数据缓冲区
//pdat:待转换数据缓冲区
//返回:0转换失败,1转换成功
/***********************************************************/
uint8_t CYDT1363::AsciitoHexOneByte(uint8_t *op,uint8_t* pdat)//Ascii码转半字节十六进制数
{
	   if(*pdat<0x30||*pdat>0x46) return 0;
	      if( *pdat<0x40)
			{
				  *op=*pdat-0x30;
				
			}
			if(*pdat>0x40)
			{
				*op=*pdat-0x37;
			}
			return 1;
}


/***********************************************************/
//Ascii码转两字节16进制数
//op:接收数据缓冲区
//pdat:待转换数据缓冲区
//返回:0转换失败,1转换成功
/***********************************************************/
uint8_t CYDT1363::AsciitoHex16(uint16_t *op,uint8_t* pdat)//16位ASCii码转为16进制码
{ 
	  uint8_t i=4,tmp;
	  if(*pdat<0x30||*pdat>0x46) return 0;
	    if(*(pdat+1)<0x30||*(pdat+1)>0x46) return 0;
	      if(*(pdat+2)<0x30||*(pdat+2)>0x46) return 0;
	         if(*(pdat+3)<0x30||*(pdat+3)>0x46) return 0;
	   uint16_t result=0;
	while(i--)
	{
	    if( *pdat<0x40)
			{
				  tmp=*pdat-0x30;
				
			}
			if(*pdat>0x40)
			{
				tmp=*pdat-0x37;
			}
			   pdat++;
			
			  result=result|(tmp<<(i*4));
		}
	   *op=result;
	  return 1;
}

/***********************************************************/
//Ascii码转4字节浮点数（小端模式）
//op32:接收数据缓冲区
//pdat:待转换数据缓冲区
//返回:0转换失败,1转换成功
/***********************************************************/
uint8_t CYDT1363::AsciitoHex32L(uint32_t *op32 ,uint8_t* pdat)//Ascii码转4字节浮点数（小端模式）
{
	  if(*pdat<0x30||*pdat>0x46) return 0;
	    if(*(pdat+1)<0x30||*(pdat+1)>0x46) return 0;
	      if(*(pdat+2)<0x30||*(pdat+2)>0x46) return 0;
	         if(*(pdat+3)<0x30||*(pdat+3)>0x46) return 0;
	if(*(pdat+4)<0x30||*(pdat+4)>0x46) return 0;
	    if(*(pdat+5)<0x30||*(pdat+5)>0x46) return 0;
	      if(*(pdat+6)<0x30||*(pdat+6)>0x46) return 0;
	         if(*(pdat+7)<0x30||*(pdat+7)>0x46) return 0;
	
	uint32_t tmp32=0;
	     
	    AsciitoHex(((uint8_t*)&tmp32+3), &pdat[6]);
	    AsciitoHex(((uint8_t*)&tmp32+2), &pdat[4]);
	    AsciitoHex(((uint8_t*)&tmp32+1), &pdat[2]);
	    AsciitoHex(((uint8_t*)&tmp32+0), &pdat[0]);
	
	   *op32=tmp32;
	
	   return 1;
	
}




/***********************************************************/
//16进制数码转两字节Ascii码
//op:接收数据缓冲区
//pdat:待转换数据缓冲区
//返回:无
//注：转换结果为两字节，注意偏移量为2
/***********************************************************/
void  CYDT1363::HextoAscii(uint8_t *op,uint8_t dat )//16进制码A转为ASCii码
{ uint8_t i=2,tmp;
	
	
		 while(i--)
		{
			 tmp=(dat>>(4*i))&0x0f;
				if(tmp<10)
				{
					*op=tmp+0x30;
				}
				else
				{
					*op=tmp+0x37;
				}
					op++;
				
		}
	
	     
	   
}
/***********************************************************/
//设置单字节数据到1363发送缓冲区
//dat:待转换数据
//def:默认取1,正常发送,非1发送0x20
//返回:无
//注：转换结果为两字节，注意偏移量为2
/***********************************************************/
void CYDT1363::SetOneByteData(uint8_t dat,uint8_t def)//设置单字节数据
{
	if(def==1)
	{
	   HextoAscii(&m_senddata[13+m_sdatlen], dat);
	}
	else
	{
		m_senddata[13+m_sdatlen]=0x20;
		m_senddata[13+m_sdatlen+1]=0x20;
	}
	   m_sdatlen+=2;
}
/***********************************************************/
//设置双字节数据到1363发送缓冲区（大端模式）
//dat:待转换数据
//def:默认取1,正常发送,非1发送0x20
//返回:无
//注：转换结果为两字节，注意偏移量为4
/***********************************************************/
void CYDT1363::SetTowByeteData(uint16_t dat,uint8_t def)
{
	
	
	    SetOneByteData(*((uint8_t *)&dat+1),def);
	    SetOneByteData(*((uint8_t *)&dat),def);
	
}
/***********************************************************/
//设置双字节数据到1363发送缓冲区（小端模式）
//dat:待转换数据
//def:默认取1,正常发送,非1发送0x20
//返回:无
//注：转换结果为两字节，注意偏移量为4
/***********************************************************/
void CYDT1363::SetTowByeteDataL(uint16_t dat,uint8_t def)
{
	
	
	    SetOneByteData(*((uint8_t *)&dat),def);
	    SetOneByteData(*((uint8_t *)&dat+1),def);
	
}
/***********************************************************/
//设置4字节数据(浮点数)到1363发送缓冲区
//dat:待转换数据（浮点数）
//def:默认取1,正常发送,非1发送0x20
//返回:无
//注：转换结果为8字节，注意偏移量为8
/***********************************************************/
void CYDT1363::SetFourByteData(float dat,uint8_t def)//设置4字节数据（浮点数）
{
	   
	for(uint8_t j=0;j<4;j++)	
		{
			SetOneByteData(*((uint8_t *)&dat+j),def);
			
		}


}
/***********************************************************/
//设置开关量单字节到1363发送缓冲区
//dat:为logic非零时的发送值，
//logic：为非零时，发送值为dat,为0时发送值为0
//def:默认取1,正常发送,非1发送0x20
//注：转换结果为2字节，注意偏移量为2
/***********************************************************/
void CYDT1363::SetOneByteSwitchStatus(uint8_t dat,uint32_t logic,uint8_t def)//设置开关量单字节到1363发送缓冲区
{
	   if(def==1)
		 {
			 if(logic !=0 )
			 {
					 HextoAscii(&m_senddata[13+m_sdatlen], dat);
			 }
			 else
			 {
					 HextoAscii(&m_senddata[13+m_sdatlen], 0);
			 }
		 }
		 else
		 {
			  m_senddata[13+m_sdatlen]=0x20;
		    m_senddata[13+m_sdatlen+1]=0x20;
		 }
		 
		  m_sdatlen+=2;
}




void CYDT1363::SetFourByteU32Data(uint32_t dat,uint8_t def)//设置4字节数据 大端发送
{
	   
	
//	for(uint8_t j=3;j>=0;j--)	
//		{
//			SetOneByteData(*((uint8_t *)&dat+j),def);
//			
//		}
	
	 for(uint8_t j=0;j<4;j++)	
		{
			SetOneByteData(*((uint8_t *)&dat+(3-j)),def);
			
		}


}





void CYDT1363::SetDataFlag(void)
{
	
	
	  SetOneByteData(m_dataflag);
	
}





/***********************************************************/
//无效响应返回
//rtn:异常的rtn值
/***********************************************************/
void CYDT1363::ReturnInvalidData(uint8_t rtn)//无效响应
{
	  m_rtn=rtn;
	  SetDataLen(m_sdatlen);
	  Set1363Packet();
	
}


void CYDT1363::ReturnValidData(void)//无效响应
{
	 // m_rtn=rtn;
	  SetDataLen(m_sdatlen);
	  Set1363Packet();
	
}

void CYDT1363::SetInvalidCode(uint8_t rtn)
{
	 m_rtn=rtn;
}


/***********************************************************/
//获取数据长度
//op:接收数据缓冲区
//pdat:待转换数据缓冲区
//返回:0获取失败,1获取成功
/************************************************************/
uint8_t   CYDT1363::Getdatalen(uint16_t *op,uint8_t *pdat)//获取数据长度
{
	
	uint8_t lensum[4];
	   //lensum=pdat[9];
	   AsciitoHexOneByte(&lensum[0],&pdat[0]);
	   AsciitoHexOneByte(&lensum[1],&pdat[1]);
     AsciitoHexOneByte(&lensum[2],&pdat[2]);
	   AsciitoHexOneByte(&lensum[3],&pdat[3]);
	
	   if(((lensum[0]+lensum[1]+lensum[2]+lensum[3])&0x0F)!=0) return 0;
	   
	   uint16_t result=0;
     AsciitoHex16(&result,&pdat[0]);
	
	    *op=result&0x0FFF;
		 
	     return 1;
}


/***********************************************************/
//设置数据长度到1363发送缓冲区
//datlen:待设置长度
//返回:无
/************************************************************/
void CYDT1363::SetDataLen(uint16_t datlen)//设置数据长度到1363发送缓冲区
{
	uint8_t L1=0,L2=0,L3=0,LCHKSUM=0,tmp=0;
	uint16_t tmpdat=0;
	
	 L1 =    (uint8_t)(datlen>>8)&0x0F;    
	 L2 =  (((uint8_t)datlen) &0xF0)>>4;
   L3 =    (uint8_t)datlen &0x0F;
	 LCHKSUM =  ~((L1 + L2 + L3)%16) +1  ;
	 LCHKSUM<<=4;
  tmpdat=(LCHKSUM<<8)| datlen;
	
	   tmp=(tmpdat&0xff00)>>8;
	   HextoAscii(&m_senddata[9],tmp);//Len1
		 tmp=(uint8_t)tmpdat;
	   HextoAscii(&m_senddata[11],tmp);//Len2
	
	  
	
}


/***********************************************************/
//设置发送缓冲区指针 设置版本号
//pdat:发送缓冲区指针
/************************************************************/
void CYDT1363::Init(uint8_t * pdat, uint8_t main_addr)//初始化
{
	m_senddata=pdat;
	m_dataflag=0;
	m_MyVer=0x22;
//	m_BigVer=0;
	m_warnCount[0]=0;
	m_warnCount[1]=0;
	intputType = 0;
	m_gid = 0;
	m_databuf = NULL;
	 m_monitor_addr=main_addr;
	
	
}


// 注册回调
void CYDT1363::RegisterCallBack(ProtocolProcessCallBack cb)
{
    m_pCallBack = cb;
}


/***********************************************************/
//最终打包1363数据
//返回：无
/************************************************************/
void CYDT1363::Set1363Packet(void)//最终打包1363数据
{
	uint16_t tmp_sum=0;
	
	  m_senddata[0]=0x7E;
	  /* 响应VER回显请求版本(m_ver)：平台用哪个版本请求，就按该版本响应。
	     注：m_ver 由帧解析(pdat[1])填入；若为0(异常帧)则退回 m_MyVer。 */
	  HextoAscii(&m_senddata[1], (m_ver != 0) ? m_ver : m_MyVer);
	  HextoAscii(&m_senddata[3],m_monitor_addr);
	  HextoAscii(&m_senddata[5],m_cid1);
	  HextoAscii(&m_senddata[7],m_rtn);
	 
	
	  for(uint16_t i=1;i<m_sdatlen+13;i++)
		{
				tmp_sum+=m_senddata[i];
		}
		
		
		 tmp_sum = ~(tmp_sum%65536)+1;
		
		uint8_t tmp=(tmp_sum&0xff00)>>8;
	   HextoAscii(&m_senddata[m_sdatlen+13],tmp);//Len1
		 tmp=(uint8_t)tmp_sum;
	   HextoAscii(&m_senddata[m_sdatlen+15],tmp);//Len2
		
		  m_senddata[m_sdatlen+17]=0x0D;
		  m_senddata[m_sdatlen+18]='\0';
		
		
		
}



/***********************************************************/
//获得1363请求
//pdat:待转换数据缓冲区
//返回:0获取失败（长度错误,校验错误）,
//1获取成功（取得 CID1，CID2,版本号,设置参数指针等信息）
/************************************************************/
uint8_t   CYDT1363::Get1363Data(uint8_t *pdat)//获得1363设求
{  
                             
	      m_senddata[0]='\0';//清空发送内容
	      m_sdatlen=0;   //清空发送数数据长度
	      m_rtn=0;//复位rtn
	
	      //取得基本数据信息
	      AsciitoHex(&m_cid2,&pdat[7]);//CID2
	      AsciitoHex(&m_cid1,&pdat[5]);//CID1
	      AsciitoHex(&m_addr,&pdat[3]);//地址
		    AsciitoHex(&m_ver, &pdat[1]);//版本号
	
	      if(Getdatalen(&m_datlen,&pdat[9])==0)//验证数据长度是否正常
				{
					   m_rtn=3;//长度错误
					   SetDataLen(m_sdatlen);
					   Set1363Packet();
					   return 0;
				}
				
				
		  uint16_t	tmp_sum= 0;
				
				AsciitoHex16(&tmp_sum,&pdat[m_datlen+13]);//获取数据校验和
				
				for(uint16_t i=1;i<m_datlen+13;i++) //计算数据校验和
				{
						  tmp_sum+=pdat[i];
					}
				
				if(tmp_sum!=0)//验证校验和是否正确
				{
						m_rtn=2;//校验和错误
						SetDataLen(m_sdatlen);
						Set1363Packet();
						return 0;
				}
				 
///////////////////////////获取接收数据////////////////////////////////				
				
	      m_recvdata=&pdat[13];
				
				m_CID =( m_cid1<<8)| m_cid2;
				
				return 1;

}




/***********************************************************/
//1363协议打包处理
//返回：无
/************************************************************/
bool CYDT1363::DuleWith1363Data(void)//1363协议打包处理
{
	  if (m_cid2 == 0x4f || m_cid2 == 0x50)//返回版本号及地址请求。
    {
        /* 4FH：响应帧VER段只回本机支持的协议版本——
           请求30H(V3.0)回30H，其它(22H/未知/0)一律回22H(V2.2)；
           50H 不约束VER，保持原样回显。 */
        if (m_cid2 == 0x4f) {
            m_ver = (m_ver == 0x30) ? 0x30 : m_MyVer;
        }
        m_rtn = 0;
        SetDataLen(m_sdatlen);
        Set1363Packet();
			  
			  return true;
    }
    else if (m_addr == m_monitor_addr)
    {
        // ==============================
        // 调用外部回调：传入 this 指针
        // ==============================
        if (m_pCallBack != NULL)
        {
           return m_pCallBack(this);
					  
        }

        return false;
      
    }
}


/***********************************************************/
//获取版本号
//返回：版本号
/************************************************************/
uint8_t CYDT1363::GetVersion(void)
{
	   return m_ver;
}
/***********************************************************/
//获取CID
//返回：CID1_CID2 cid1在高8位，cid2在低8位
/************************************************************/
uint16_t  CYDT1363::SetCid(uint8_t cid1,uint8_t cid2)
{
	 	m_CID =( cid1<<8)| cid2;
}


bool CYDT1363::GetCommandGroud(uint8_t * CmdG)
{
	 if(GetInputType()==COM_INPUT){ 
  	if( AsciitoHex(CmdG,&m_recvdata[0])==0){
			      SetInvalidCode(6);
			      return false;
		 }
	 }else if(GetInputType()==MQTT_INPUT){
		    *CmdG = m_gid ;
	 }
		 
		 return true;
}


bool CYDT1363::GetCommandType(uint8_t * Type,bool Isoffset)
{
	uint8_t offset = 0;
	offset = Isoffset ? 2:0;
	 if(GetInputType()==COM_INPUT){ 
  	if( AsciitoHex(Type,&m_recvdata[0+offset])==0){
			      SetInvalidCode(6);
			      return false;
		 }
	 }else if(GetInputType()==MQTT_INPUT){
	  	if( AsciitoHex(Type,&m_databuf[0+offset])==0){
			      SetInvalidCode(6);
			      return false;
		 }
	 }
		 
		 return true;
}


bool CYDT1363::GetCommandData(void * Data,bool IsData, bool Isoffset)
{
	 uint8_t offset = Isoffset ? 2 : 0;
   uint32_t tmpdat=0;
    if (IsData)
    {
        if (GetInputType() == COM_INPUT)
        {

            if (AsciitoHex32L( (uint32_t *)Data, (uint8_t *)&m_recvdata[2 + offset]) == 0)
            {
                SetInvalidCode(6);
                return false;
            }
						 
        }
        else if (GetInputType() == MQTT_INPUT)
        {
            if (AsciitoHex32L((uint32_t *)Data, (uint8_t *)&m_databuf[2 + offset]) == 0)
            {
                SetInvalidCode(6);
                return false;
            }
        }
    }
    else
    {
        // 传出指针：把外部指针指向内部缓冲区（正确写法）
        if (GetInputType() == COM_INPUT)
        {
            *(uint8_t **)Data = (uint8_t *)&m_recvdata[2 + offset];
        }
        else if (GetInputType() == MQTT_INPUT)
        {
            *(uint8_t **)Data = (uint8_t *)&m_databuf[1 + offset/2];
        }
    }

    return true;
}




