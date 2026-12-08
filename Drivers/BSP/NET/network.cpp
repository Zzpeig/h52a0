#include "network.h"
#define FW_VER_HIGH   	1
#define FW_VER_LOW    	0

u8 gMAC[6]={66,43,64,65,64,67};
u8 gIP[4]={192,168,12,112};
u8 gGW[4]={192,168,12,1};
u8 gMask[4]={255,255,255,0};
u8 gDNS[4]={114,114,114,114};

// SNMP v1 陷阱 agent-addr 用：以 C 链接返回本机 IP（与 gIP 同字节序 a.b.c.d）。
// 单独提供访问函数，避免 snmp_encode.c（C）直接引用 C++ 全局 gIP 导致的名字修饰链接失败。
extern "C" void snmp_get_local_ip(unsigned char *out)
{
    if (out) { out[0] = gIP[0]; out[1] = gIP[1]; out[2] = gIP[2]; out[3] = gIP[3]; }
}

uint8 txsize[MAX_SOCK_NUM] = {2,2,2,2,2,2,2,2};		// 选择8个Socket每个Socket发送缓存的大小，在w5500.c的void sysinit()有设置过程
uint8 rxsize[MAX_SOCK_NUM] = {2,2,2,2,2,2,2,2};		// 选择8个Socket每个Socket接收缓存的大小，在w5500.c的void sysinit()有设置过程

network gnetwork;

network::network()
{
//	  WIZ_SPI_Init();
//	  iinchip_init();
//	  w5500_reset();
//	
//	  setDefault();
//	  setNetPara();
//	  setKeepAlive(0);
}

void network::Init()
{
	  WIZ_SPI_Init();
	  iinchip_init();
	  w5500_reset();
	
	  setDefault();
	  setNetPara();
	 setKeepAlive(0);
	 setKeepAlive(1);
	 setKeepAlive(2);
	 setKeepAlive(3);
	 setKeepAlive(4);
	 setKeepAlive(5);
	 setKeepAlive(6);
	 setKeepAlive(7);
	  m_delaytimer=0;
	  m_constatus=0;
}

void network::setIP(u8 *pIP)
{
	memcpy(m_ConfigMsg.lip, pIP, 4);
}

void network::setMac(u8 *pMac)
{
	memcpy(m_ConfigMsg.mac, pMac, 6);
}

void network::setSub(u8 *pSub)
{
	memcpy(m_ConfigMsg.sub, pSub, 4);
}

void network::setGw(u8 *pGw)
{
	memcpy(m_ConfigMsg.gw, pGw, 4);
}

void network::setDns(u8 *pDns)
{
	memcpy(m_ConfigMsg.dns, pDns, 4);
}


void network::setDefault(void)															// 设置默认MAC、IP、GW、SUB、DNS
{  
 /* 全部取自全局量：gIP/gMask/gGW/gDNS 既有编译期初值（出厂默认），
    也可由 InitAllFunAndPara 从 Flash 参数（NET_LOCAL_IP/MASK/GW，ID 139~141）覆盖，
    因此现场改 IP 后无需重新编译烧录。 */
  memcpy(m_ConfigMsg.lip, gIP, 4);
  memcpy(m_ConfigMsg.sub, gMask, 4);
  memcpy(m_ConfigMsg.gw,  gGW, 4);
  memcpy(m_ConfigMsg.mac, gMAC,6);
  memcpy(m_ConfigMsg.dns,gDNS,4);

  m_ConfigMsg.dhcp=0;
  m_ConfigMsg.debug=1;
  m_ConfigMsg.fw_len=0;
  
  m_ConfigMsg.state=NORMAL_STATE;
  m_ConfigMsg.sw_ver[0]=FW_VER_HIGH;
  m_ConfigMsg.sw_ver[1]=FW_VER_LOW;  
}



void network::setNetPara(void)
{
	uint8 local_ip[6]={0,0,0,0,0,0};
	
	   setSHAR(m_ConfigMsg.mac);
     setSUBR(m_ConfigMsg.sub);
     setGAR(m_ConfigMsg.gw);
     setSIPR(m_ConfigMsg.lip);
	
	   getSIPR (local_ip);	
	   getSUBR(local_ip);
	   getGAR(local_ip);
	   getSHAR(local_ip);
	
	   
	    sysinit(txsize, rxsize);// 初始化8个socket
	    setRTR(2000);						// 设置超时时间
      setRCR(3);							// 设置最大重新发送次数
	
	     m_delaytimer=0;
	     m_constatus=0;
}

void network::setKeepAlive(SOCKET s)
{
	setkeepalive(s);
}
void network::OsReset(void)
{
	 iinchip_init();
	 w5500_reset();
	 setDefault();	
	 setNetPara();
	// sysinit(txsize, rxsize);// 初始化8个socket
	 setKeepAlive(0);
//	 setKeepAlive(1);
//	 setKeepAlive(2);
//	 setKeepAlive(3);
//	 setKeepAlive(4);
//	 setKeepAlive(5);
//	 setKeepAlive(6);
//	 setKeepAlive(7);
	 m_delaytimer=0;
	  m_constatus=0;
	
}
void network::ScanState(u8 *ptcp_err)
{
	if(m_delaytimer>3)
			{
						if(!(getPHYCFGR()&0x01))
					{
						//printf("网络没有连接 \r\n");
						// OsRest();
							m_constatus=0;
					}
					else
					{
						//printf("网络已经连接 \r\n");
						  m_constatus=1;
//						  if( *ptcp_err>100)//tcp错误超100次
//							{ 
//								 OsRest();//复位网络
//								*ptcp_err=0;
//							}
						
					}
					
			}
}

void  network::onTick(void)
{
	if(m_delaytimer<10)
	{
		  m_delaytimer++;
	}
}

bool network::CheckOnConnet(void)
{
	   if(!(getPHYCFGR()&0x01)){
			      return false;
		 }
		 else
		 {      
			       return true;
		 }
}

void ReSetW55000(void)
{
	  gnetwork.Init();
}

