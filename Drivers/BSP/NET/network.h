#ifndef _NETWORK_H_
#define _NETWORK_H_

#ifdef __cplusplus
 extern "C" {
#endif

#include "w5500.h"

/* P2 extern 收敛：本机网络参数（定义于 network.cpp） */
extern u8 gIP[4], gMask[4], gGW[4];
	 
#ifdef __cplusplus
}
#endif

class network{
	
private:

CONFIG_MSG  m_ConfigMsg;


public:
	
u8  m_delaytimer;
u8  m_constatus;


	
network();
void Init();
void setIP(u8 *pIP);
void setMac(u8 *pMac);
void setSub(u8 *pSub);
void setGw(u8 *pGw);
void setDns(u8 *pDns);
void setNetPara(void);
void setDefault(void);
void setKeepAlive(SOCKET s);
void OnTick(void);
void OsReset(void);
void ScanState(u8 *ptcp_err);
void onTick(void);	
bool CheckOnConnet(void);
	
};

extern 	network gnetwork;

#endif
