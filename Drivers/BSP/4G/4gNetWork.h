#ifndef  NETWORK_H
#define  NETWORK_H


#include "./SYSTEM/sys/sys.h"
#include "./SYSTEM/delay/delay.h"
//#include  "InitAllFunAndPara.h"
#include "./SYSTEM/uart/uart.h"
#include "./BSP/NET/Types.h"


#include "./BSP/BACKUP_SRAM/backupsram.h"
#include  "InitAllFunAndPara.h"


#define  UPGRADE_FLAG 0
#define  FILE_LENTH   3   //占用位置 3

#define  UPGRADE_FLAG_0 0x5A5A5A5A
#define  UPGRADE_FLAG_1 0xA5A5A5A5
#define  UPGRADE_FLAG_2 0x12345678

#define MQTT_MAX_PACKET_SIZE 128
#define MAX_RETRY 3		//错误3次则重启
#define RESP_TIMEOUT 15 //等待15s
#define FLASH_BACKUP_START 0x8100000

//4G 复位引脚
#define Reset4G_PORT    GPIOD
#define Reset4G_PIN     GPIO_PIN_13
#define Set_Reset4G     { gpio_bit_set(Reset4G_PORT, Reset4G_PIN); }
#define Clr_Reset4G     { gpio_bit_reset(Reset4G_PORT, Reset4G_PIN); }
//#define FONT_DATA_BASE 0x80A0000 
#define IH_NMLEN   (32 - 4)     /* Image Name Length        */
#define BigtoLittle32(x)    ((((uint32_t)(x) & 0xff000000) >> 24) | \
                            (((uint32_t)(x) & 0x00ff0000) >> 8) | \
                            (((uint32_t)(x) & 0x0000ff00) << 8) | \
                            (((uint32_t)(x) & 0x000000ff) << 24))
							
// 定义队列缓冲区大小，可以根据实际需求调整
#define UART0_TX_SIZE (1028)   //后期改小
#define USART_TX_SIZE	(1028)		 //发送队列数组最大2K字节
#define MAX_QUEUE_SIZE  25    // 队列最大缓存帧数（如16帧） 队列太少容易被覆盖未发出去的队列


#define UART4G_TX_SIZE (8*1024)  //发送缓存数组缓存大小			//!!!!!!!!!!!!!!!!!!!!!!需要同步修改#define TRANSMIT_MAX_SIZE 8*1024 和 #defineJSON_BUF_SIZE 8*1024否则短板效应!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!


#define USART_REC_SIZE				(6*1024)		 /* 定义最大接收字节数 6K */   
#define MQTT_REC_SIZE				(6*1024)
#define HTTP_REC_SIZE				(2*1024)		//设置升级HTTP数据一帧2k
#define TCP_REC_SIZE				(100)

#define MAX_POLL_ITEMS 50
#define MAX_SUDD_CMD 60
#define JSON_BUF_SIZE (8*1024)  //发送缓存数组缓存大小


// 4G串口发送buf结构体
typedef struct {
    uint8_t buffer[USART_TX_SIZE];  // 数据缓冲区
	uint8_t type;				//AT指令类型
	uint16_t len;               // 实际数据长度（避免发送冗余数据）
} Uart4GQueueBuf;


// 串口0发送buf结构体
typedef struct {
    uint8_t buffer[UART0_TX_SIZE];  // 数据缓冲区
	uint8_t type;				//AT指令类型
	uint16_t len;               // 实际数据长度（避免发送冗余数据）
} UartQueueBuf;


// 串口0发送队列结构体
typedef struct {
	UartQueueBuf elem[MAX_QUEUE_SIZE];
    uint16_t head;                    // 队列头指针
    uint16_t tail;                    // 队列尾指针
	uint16_t  count;                 // 当前队列元素个数（快速判断空满）
} Uart0Queue;

// 串口4G发送队列结构体
typedef struct {
	Uart4GQueueBuf elem[MAX_QUEUE_SIZE];
    uint16_t head;                    // 队列头指针
    uint16_t tail;                    // 队列尾指针
	uint16_t  count;                 // 当前队列元素个数（快速判断空满）
} Uart4GQueue;

// 发送队列管理结构体   目的：不同结构体 数组大小不同
typedef struct 
{
	Uart0Queue uart0que;
	Uart4GQueue uart4Gque;
} UartQueue;





typedef struct  PollList
{
	u8 cid1;
	u8 cid2;
	u8 gid;
	u8 ver;
	u8 rtn;
	char data[20];//设置的参数
	
}PollList;


typedef struct 
{
	u8 gPollCount;		//轮询指令个数
	u8 gSuddCount;		//突发指令个数（多指令主题）
	u16 Poll_interval;	//轮询时间间隔
	PollList gPollList[MAX_POLL_ITEMS];	//轮询表
	PollList gSuddenCmd[MAX_SUDD_CMD];//突发表
}PollPara;

//4G串口MQTT接收数组
typedef struct 
{
	u8 MQTTRxbuf[MQTT_REC_SIZE];
	u16 Posread;
	u16 Poswrite;
	u16 Length;
} UartMQTTRx;

typedef struct 
{
	u8 HTTPRxbuf[HTTP_REC_SIZE];
	u16 Posread;
	u16 Poswrite;
	u16 Length;
} UartHTTPRx;

typedef struct 
{
	u8 TCPRxbuf[TCP_REC_SIZE];
	u16 Posread;
	u16 Poswrite;
	u16 Length;
} UartTCPRx;

class NetCo
{
	
	public:
		
			u8 Net_RestFlag;	
			char IMEINUM[15];	
			char ICCIDNUM[31];	//ICCID长度不固定(按\r\n结束)，预留30字符+结束符
			bool Net_SET(u8 Buf[],int len,u8 type=0,u8 id=0);
			void AT_Deal();
			void Heartbeat_Deal();//心跳包处理
			void NetInit() ;  
			void Queue_Init(UartQueue *queue) ;
			void DealwithRecdata();
			void CloseCheck(u8 * buf,u16 pos,u16 poslen);//断线检测
			void ResetNet();//重启
			void CheckRSSI();
			void CustomTcpLinkCtrl();
			void custom_tcpdealwithdata();
};


class HttpCo 
{
	public:
		void HttpUpDeal();

};


typedef void (*MQTTCallBack)(PollList* pThis,u8 *sendbuf);



class MqttCo 
{
	public:
		u8 OverFlag;		
		u8 ATOFlag;			
		u8 mqtt_packet_id;	
		u8 mqtt_subs_count;	
		char Mqtt_Topic[1024];//mqtt接收回来的主题
		MqttCo():OverFlag(0),ATOFlag(0),mqtt_packet_id(1){}
			
		u8 MQTT_HandleSuback(uint8_t* rec_data, uint16_t len) ;
		uint8_t AIR780E_EstablishTCPConnection(u8 cid, const char *server_ip, uint16_t server_port);
		uint8_t MqttInit(const char *broker_ip, uint16_t broker_port, uint8_t *client_id, const char *username, const char *password) ;
		uint8_t AIR780E_SendTCPData(const uint8_t *data, uint16_t length);
		uint8_t MQTT_Publish(const char *topic, const char *payload);
		uint8_t MQTT_Subscribe(const char* topic, uint8_t qos) ;
		bool is_mqtt_packet_complete(uint8_t* buffer) ;
		uint16_t BuildMQTTConnectPacket(uint8_t *buffer, uint8_t *client_id,const char *username, const char *password);
		void Auto_reconnect();	
		void MQTTDealData(u8* buffer,int pos ,int topic_max_len);
			
			
//		u8*  parse_string( u8* ptr, char* buffer, size_t buffer_size);	
		void  JsonDealData(char * topic,int pos ,u8* buffer);	
		char * generate_poll_response_json(); 
   char * Suddenresponse_json(u8 Suddentype);	
   u8 * ydt136Callback(MQTTCallBack _callbackfun);			
			
			PollPara gPollPara;
			char json_temp[JSON_BUF_SIZE];//含cid,gid,data  要>=json_buf数据长度
			u8 json_buf[JSON_BUF_SIZE];  //data数据段
			MQTTCallBack callbackfun;
		
};

typedef struct {
    const char* topic;
    uint8_t qos;
	uint8_t packid;
    uint8_t granted_qos;
    uint8_t status;  
} MQTTSubscription;




 typedef struct image_header
 {
   uint32_t ih_magic; /* Image Header Magic Number */
   uint32_t ih_hcrc;  /* Image Header CRC Checksum ???????У?? */
   uint32_t ih_time;  /* Image Creation Timestamp */
   uint32_t ih_size;  /* Image Data Size ???????С */
   uint32_t ih_load;  /* Data Load Address ????汾????????С */
   uint32_t ih_ep;   /* Entry Point Address ???????????????С */
   uint32_t ih_dcrc;  /* Image Data CRC Checksum ???????CRC */
   uint8_t ih_os;   /* Operating System */
   uint8_t ih_arch;  /* CPU architecture */
   uint8_t ih_type;  /* Image Type */
   uint8_t ih_comp;  /* Compression Type */
   uint8_t ih_name[IH_NMLEN]; /* Image Name */
   uint32_t ih_ocrc;  /* Old Image Data CRC Checksum ????汾???????CRC */
 } image_header_t; 
  /*允许用户编写时添加此文件头信息，用户只需要修改上面注释掉的参数*/
 u8* find_substring_cyclic(uint8_t *buf, u16 posread, const char* substr, u16 length);
void process_uart4G_queue(Uart4GQueue *queue);
 void process_uart_queue(Uart0Queue *queue);
 bool queue_is_empty(u16 count) ;
u8* checkstr(u8* buf, uint32_t buf_size, uint32_t start_pos, uint32_t search_len, const char* substring);
 
void ringBufferCopy(uint8_t* dest, const uint8_t* src, uint32_t len);
u8* parse_u16(u8* ptr, u16 * value,u8 * startbuf);
uint16_t parse_port_u16(const char *port);  
u8* parse_u8(u8* ptr, uint8_t* value,u8 * startbuf) ;
 
 //void SoftReset(void);
 void Printqueue(u8 StartBuf[],u8 Buf[],int len);
void Net4GTask();
extern "C" void ReSetCnt4G(void);
extern NetCo gNetCo; 
extern HttpCo gHttpCo;
extern MqttCo gMqttCo;
extern MQTTSubscription mqtt_subscriptions[MQTT_MAX_PACKET_SIZE];
extern u8 OVERSEND[];
extern const char CloseFlag[];
extern u8 OVERTCP[];
extern u8 ATOSEND[];
extern u8 HTTPCON[];
extern char GETHTTPDATA[150];
extern UartQueue uartQueue;
extern u16 AtCount;
extern volatile u16 poslength;
extern char LoadIP[50];
extern char LoadPort[10];
extern char urlload[50];
extern u32 startbytes;
extern u32 endbytes;
extern volatile s8 Uart4Gtimeout;
extern u8 TCPNetstatus; // TCP服务器连接状态：0未连接，1已连接
extern u8 MQTTNetstatus; // MQTT服务器连接状态：0未连接，1已连接
extern u8 HTTPNetstatus; // HTTP服务器连接状态：0未连接，1已连接
extern u8 Uptry;
extern u8 AtType; // 当前出队发送的AT帧类型，用于区分连接帧和数据帧超时
extern u8 HttpNeedRelink; // HTTP升级断线重连请求：断线后置1，由HttpUpDeal处理
extern u8 HttpRelinking; // HTTP升级重连中：连接指令已发出，等待连接成功后补发GET

extern u8 HttpResumeAfterReset; // 4G模块重启后恢复HTTP升级标志：1表示等待初始化完成后重连HTTP并续传
extern u8 Netinit; // 4G模块初始化完成标志：0未初始化，1已初始化
extern u8 LastUpProcess; // HTTP升级进度上报记录：0xFF表示尚未上报
extern char sha256_rec[65];
extern u8 Upflag;
extern volatile s8 ResetCount;
extern volatile u8 PinCount;
extern volatile u16 pollCount;
extern volatile u8 gpingflag;
extern volatile u8 UpdateTime;
extern uint32_t actualLength;
extern u8 Uart4G_Rxbuf[USART_REC_SIZE];
extern volatile u16 poswrite;
extern volatile u16 posread;
extern UartMQTTRx uartMqttRx;
extern UartHTTPRx uartHttpRx;
extern volatile u16 poslength;

extern uart3 UART4G;
extern u8 PingNum;
extern u8 Uart4G_TXbuf[UART4G_TX_SIZE];

extern u32 Tcppos;
extern char ServerIP[];
extern u8 Device_Code[16]; 
//http update
extern u32 FlFound;
extern u8 AtSet_Flag;
extern u8 flashunlockflag;
extern u32 relen;
extern s8 retry;
extern u32 Binlen;
 extern u8 CheckRSSIFlag;
 extern u32 Download_Addr;
//extern uart0 UART0;
extern u16 tcpport;
extern u8 tcpenable;
#define MODEL_HZ  0
#define MODEL_ZY  1
extern u8 g4GModel;   // 0=HZ, 1=ZY
extern char tcpconfig[4];
/* P1 依赖注入：注册 TCP 参数重载钩子（User 层实现，内部 getPara 直读参数镜像）。
   4G 层在每次发起/重连 TCP 前调用 → U 盘导入 NET_TCP_ENABLE/IP/PORT 即生效，无需重启。 */
void Net4G_SetTcpParamsReload(void (*fn)(void));
/* P2 依赖反转（2026-09-30）：注册 TCP 数据分发钩子（User 层实现，内部调 Common_Data_Process(&ch_4G,...)）。
   4G 层收到 TCP 数据后调用 → 传输层不直接调用 User 层协议分发函数，闭合最后一条 BSP→User 反向依赖。 */
void Net4G_SetTcpDataDispatch(uint8_t* (*fn)(uint8_t*, uint16_t, uint16_t*));
extern uint8_t send4G1363[4096+18];
#endif
 
 
 
 

 

