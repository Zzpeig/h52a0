#ifndef  __TCP_H
#define  __TCP_H

#include "w5500.h"
#include <stdio.h>
#include <string.h>
#include "socket.h"

//#include "http_server.h"


// 先定义函数指针类型（放类前面）
typedef uint8* (*TCPDataHandler)(uint8* rx_buf, uint16 rx_len, uint16* out_tx_len);

typedef struct __rx_str
{
	u8 rx_buff[2048];
	u16 rx_len;//接收的长度
	u16 tx_len;//要发送的长度
}_RX_STR;


class tcp{
	
public:
	_RX_STR m_rxinfo;
 
  

// 新增：外部数据处理函数指针
//TCPDataHandler pDataHandler;  
	
 tcp();
~tcp();
	
void OnTick(uint16 port,TCPDataHandler pDataHandler);


};
extern tcp *ptcp;




















#endif



