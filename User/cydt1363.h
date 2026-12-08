#ifndef CYDT1363_H
#define CYDT1363_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>


#define  COM_INPUT 0
#define MQTT_INPUT 1
#define  NET_INPUT 2

#define FOUR_BYTE 0
#define DATA_BUF



// 前置声明类
class CYDT1363;

// ==============================
// 回调函数类型：参数是 CYDT1363*
// ==============================
typedef bool (*ProtocolProcessCallBack)(CYDT1363* pThis);




class CYDT1363
{
	
private:	
	
		
			
		uint8_t m_cid1;
		uint8_t m_cid2;
		uint8_t m_rtn;
		uint8_t m_addr;
		uint8_t m_ver;
		uint8_t m_dataflag;
		uint8_t m_MyVer;	  // 
//		uint8_t m_BigVer;  // 0:F 最新版协议 0x22 ,1:F0 最初版协议 0x22 ,2：TA2.0 铁塔2.0协议 0x10
		uint16_t m_datlen;
		uint16_t m_sdatlen; 
			
		uint8_t m_monitor_addr;	
			
		uint16_t m_warnCount[2];//获取告警计数


    uint8_t intputType;
    uint8_t m_gid;
		uint8_t *m_databuf;
	
     // 回调指针
    ProtocolProcessCallBack m_pCallBack;
	
	
public:	
	
		uint8_t *m_senddata;	
    uint8_t *m_recvdata;

    uint16_t m_CID;

		CYDT1363(void);
		~CYDT1363(void);
     
     // 注册外部回调
    void RegisterCallBack(ProtocolProcessCallBack cb);

		void Init(uint8_t * pdat, uint8_t main_addr);
//		void SetVersion(uint8_t dat);//设置协议版本

		void set1363Data(uint8_t dat_type,void *pdat);//设置1363数据
		uint8_t   Get1363Data(uint8_t *pdat);//获得1363数据	
		bool DuleWith1363Data(void);
		void Set1363Packet(void);	
	
		uint8_t   Getdatalen(uint16_t *op,uint8_t *pdat);	
		void SetDataLen(uint16_t datlen);

		void  HextoAscii(uint8_t *op,uint8_t dat);//16进制码A转为ASCii码		
		void  SetOneByteData(uint8_t dat,uint8_t def=1);
		void  SetTowByeteData(uint16_t dat,uint8_t def=1);
		void  SetTowByeteDataL(uint16_t dat,uint8_t def=1);
		void  SetFourByteData(float dat,uint8_t def=1);	
		void  SetOneByteSwitchStatus(uint8_t dat,uint32_t logic,uint8_t def=1);
    void  SetFourByteU32Data(uint32_t dat,uint8_t def=1);
		
		uint8_t  AsciitoHexOneByte(uint8_t *op,uint8_t* pdat);	
		uint8_t  AsciitoHex16(uint16_t *op,uint8_t* pdat);//16位ASCii码转为16进制码	
		uint8_t  AsciitoHex(uint8_t *op,uint8_t* pdat);	
		uint8_t  AsciitoHex32L(uint32_t *op32 ,uint8_t* pdat);//ASCII码转为32位 小端模式（浮点数用）
		uint8_t GetVersion(void);
		void  ReturnValidData(void);
		void ReturnInvalidData(uint8_t rtn);
    void  SetDataFlag(void);
	  void SetInvalidCode(uint8_t rtn);
		uint16_t SetCid(uint8_t cid1,uint8_t cid2);
		
		bool GetCommandGroud(uint8_t * CmdG);
		bool GetCommandType(uint8_t * Type,bool Isoffset=false);
		bool GetCommandData(void * Data,bool IsData=true, bool Isoffset=false);
		
		void SetInputType(uint8_t type){
			      intputType = type;
		}
		uint8_t GetInputType(void){
			   return intputType ;
		}
		
		uint8_t GetRtn(void){
			  return m_rtn;
		}
		
	  void SetGid(uint8_t gid){
			  m_gid = gid;
		}
		
		void SetDatbuf(uint8_t * buf){
			  m_databuf = buf;
		}
		void ClrSendBuf(void){
			 // m_senddata[0]='\0';//清空发送内容
	      m_sdatlen=0;   //清空发送数数据长度
	      m_rtn=0;//复位rtn
		}

	
};



extern CYDT1363 com1363;



#endif