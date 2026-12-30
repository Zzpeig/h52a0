#include "./BSP/4G/4gNetWork.h"

#include <string.h>
/* 2026-09-29 P0 解耦：4gNetWork.h 不再包含 InitAllFunAndPara.h（打断 BSP?User 头级循环）。
   2026-09-30 P2 移植性收尾：本文件不再包含 ChannelDef.h、不再定义 Channel_T ch_4G ——
   4G 作为纯传输层，仅经 Net4G_SetTcpDataDispatch 注册的回调上抛字节，不依赖 User 层通道/协议类型；
   ch_4G 的存储定义已移至 User/InitAllFunAndPara.cpp（与 ch_UART/ch_TCP 并列），由应用侧初始化其协议引擎。 */
extern void SoftReset(void);

/* 取调度器状态用（只调用只读 API，不做任何阻塞） */
#include "FreeRTOS.h"
#include "task.h"

/* ============ 诊断快照（只往 RAM 写数，不改变任何行为，可随时删除）============
   目的：确认 "AT_Deal 里 delay_ms(2000) 那两处" 到底运行在什么上下文，
         从而判断能否把它换成安全的阻塞延时（vTaskDelay）。
   读取方式：J-Link 读 g_atDealSnap（符号表里查地址）。含义：
     [0] 命中次数           [1] IPSR      （非 0 = 在中断里 -> 绝不能阻塞）
     [2] PRIMASK            （非 0 = 全局关中断 -> 绝不能阻塞）
     [3] BASEPRI            （非 0 = 处于临界区 -> 绝不能阻塞）
     [4] uxSchedulerSuspended（非 0 = 调度器挂起 -> 绝不能阻塞）
     [5] pxCurrentTCB      （读 +52 得任务名）
     [6] xTickCount        （发生时刻）
   依赖符号直接 extern 声明，避免引入 FreeRTOS 头文件。 */
extern "C" {
volatile uint32_t g_atDealSnap[8] = {0};
extern void * volatile pxCurrentTCB;      /* tasks.c 全局，可跨文件引用（非 static） */
}
static void AtDealSnap(void)
{
    g_atDealSnap[0]++;
    g_atDealSnap[1] = __get_IPSR();
    g_atDealSnap[2] = __get_PRIMASK();
    g_atDealSnap[3] = __get_BASEPRI();
    g_atDealSnap[4] = (uint32_t)xTaskGetSchedulerState();  /* 2 = RUNNING */
    g_atDealSnap[5] = (uint32_t)pxCurrentTCB;
    g_atDealSnap[6] = (uint32_t)xTaskGetTickCount();
}

/* 只有"确定能安全阻塞"时才允许用 vTaskDelay。
   ?? 实测教训：单看 xTaskGetSchedulerState() 不够 —— 启动早期（tick 仍为 0、
   pxCurrentTCB 还是 NULL）它就可能返回 RUNNING，此时调用 vTaskDelay 会破坏
   任务链表，表现为"运行一段时间后整机冻结、SysTick 停止、无 Fault"。
   因此这里把 5 个前置条件全部查一遍，任一不满足就退回原来的忙等（行为与改前一致）。 */
static int AtDealCanBlock(void)
{
    return (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)  /* 调度器已启动 */
        && (pxCurrentTCB != NULL)                              /* 有当前任务 */
        && (__get_IPSR() == 0)                                 /* 不在中断里 */
        && (__get_PRIMASK() == 0)                              /* 中断未被全局屏蔽 */
        && (__get_BASEPRI() == 0);                             /* 不处于临界区 */
}




//uart0    UART0(UART_0);
uart3    UART4G(UART_3);

/*通用*/
u8 SHOWOFF[]="ATE0\r\n";								//关闭回显
u8 ATCSQ[]="AT+CSQ\r\n";//查询网络质量
/* ===== HZ AT commands ===== */
u8 GETIMEI[]="AT+CGSN\r\n"; 							//查询设备IMEI号
u8 SETREST[]="AT+RESET\r\n";							//重启
u8 GETCREG[]="AT+CREG?\r\n";		//0,0:未注册；ME 当前没有搜索要注册业务的新运营商   0,1：已注册，本地网   0，2：未注册，但 ME 正在搜索要注册业务的新运营商
u8 SETBOUND[]="AT+IPR=115200\r\n";

u8 GETCCID[]="AT+ICCID\r\n";

u8 ONFFUPDATE[]="AT+UPGRADE=AUTO,0,0\r\n";			//关闭自动升级
u8 OVERTCP[]="AT+CIPCLOSE=0,1\r\n";		//关闭TCP连接  快关模式
u8 ATCIPMODE[]="AT+CIPMUX=1\r\n";	//多链接
u8 ATCSTT[]="AT+CSTT\r\n";//启动任务
u8 ATCIICR[]="AT+CIICR\r\n";//激活任务
u8 ATSEND[25]="AT+CIPSEND\r\n";
u8 ATCHECK[]="AT+CIPSTATUS\r\n";
u8 ATCGA[]="AT+CGATT?\r\n";
//char ServerIP[]="121.196.235.52";
u8 ATCIFSR[]="AT+CIFSR\r\n";
char ServerIP[]="221.4.129.74";

u8 ATHEART[]="AT^HEARTCONFIG=1,2,180\r\n";
/* ===== ZY AT commands ===== */
u8 GETHZIMEI[]="AT+CGSN=1\r\n"; 							//查询设备IMEI号
u8 GETCCID_ZY[]="AT+MCCID\r\n";
// u8 ATMIPOPEN[]="AT+MIPOPEN=0,\"TCP\",\"120.27.12.119\",2040\r\n";


u8 AtSet_Flag=0;//AT指令发送标志位 正确响应可继续发送：0，发送AT等待响应中：1，超时重发：2
u8 PingNum=0;//心跳包错误次数
u8 Uart4G_TXbuf[UART4G_TX_SIZE]={0}; 
u8 AtType=0; //发送AT类型
static u16 s_atSendLen=0; // 记录当前出队发送的 type=11 数据长度
static u8 s_zyLenMatched=0; // ZY 回显长度是否与 s_atSendLen 一致
s8 retry=MAX_RETRY;
NetCo gNetCo;
HttpCo gHttpCo;
MqttCo gMqttCo;
MQTTSubscription mqtt_subscriptions[MQTT_MAX_PACKET_SIZE];		//最多订阅128条（可扩容）

u32 relen;//剩余长度
u8 flashunlockflag;
u8 Netinit=0;
u8 gDeviceInfoReportFlag=0;//上传IMEI标志位
const char CloseFlag[]="CLOSED";
UartQueue uartQueue;
u32 startbytes=0;
u32 endbytes=1023;
u8 Uptry=0;
static volatile u16 s_upIdleCnt=300; // 升级中type=12发送看门狗(秒)：连续5分钟无type=12发出则判升级失败
u8 HttpNeedRelink=0; // HTTP升级断线重连请求：0不需要重连，1需要重连
u8 HttpRelinking=0; // HTTP升级重连过程：0空闲，1已发出连接指令并等待连接成功

u8 HttpResumeAfterReset=0; // 4G模块重启后恢复HTTP升级标志：1表示等待初始化完成后重连HTTP并续传
u8 LastUpProcess=0xFF; // HTTP升级进度上报记录：0xFF表示尚未上报

u8 Upflag=0;	//1：升级成功重启
u32 FlFound=0;//FLASH每次+2
u32 Tcppos=0;

volatile u8 gpingflag=0xff;	//0：已连接MQTT计时 0xff:未连接MQTT  // ISR读+任务写,必须volatile
volatile s8 ResetCount=-1;//重发计时
volatile u8 PinCount=0;	//心跳包计时发送
volatile u16 pollCount=0;//轮询指令计时发送
volatile u8 UpdateTime=0;//升级等待	
u16 AtCount=0;//at指令发送倒计时重置
volatile s8 Uart4Gtimeout=-1;	//串口等待发送超时


u8 Uart4G_Rxbuf[USART_REC_SIZE]; //多次接收串口三中断数据，直至收齐  总缓冲区
UartMQTTRx uartMqttRx;
UartHTTPRx uartHttpRx;
UartTCPRx uartTcpRx;

volatile u16 poswrite=0;	//4G串口写入位置
volatile u16 posread=0;	//4G串口读取位置
volatile u16 poslength=0;
u8 Device_Code[16]; 
u8 RECDatatmp[USART_REC_SIZE]={0};
u8 MQTTNetstatus=0;	//MQTT服务器连接状态  0:未连接   1：已连接
volatile u16 MqttConnFailCnt=0;	//MQTT未连接计时(秒)，1Hz累加；连上或重启初始化时清零
u8 HTTPNetstatus=0;	//HTTP服务器连接状态  0:未连接   1：已连接
u8 RSSI=0;//接收信号强度 
u8 CheckRSSIFlag=0;	//查询网络质量

#define POLL_VERSION    34
const uint8_t poll_table[][3] = {
    {64, 65, 0},
    {64, 67, 0},
    {64, 68, 0},
    {65, 65, 0},
    {65, 67, 0},
    {65, 68, 0},
    {66, 65, 0},
    {66, 67, 0},
    {66, 68, 0},
    {67, 65, 0},
    {67, 67, 0},
    {67, 68, 0},
    {67, 225, 0},
    {67, 226, 0},
    {68, 65, 0},
    {68, 67, 0},
    {68, 68, 0},
    {74, 65, 1},  // 注意：这里 gMqttCo.gPollPara.gPollList 里没有 gid 字段，直接忽略即可
    {74, 67, 0},
    {74, 68, 0},
    {225, 65, 0},
    {225, 67, 0},
    {225, 68, 0},
    {64, 210, 0},
};

//自定义TCP连接
u8 tcpenable=0;//使能连接
u8 g4GModel = MODEL_HZ;
char tcpconfig[4]={8,135,10,183};//ip
u16 tcpport=37079;	//端口号

/* P1 依赖注入：TCP 参数重载钩子（User 层注册实现，内部 getPara 直读参数镜像）。
   每次发起/重连 TCP 前调用 → U 盘导入 NET_TCP_ENABLE/IP/PORT 即生效，无需重启。 */
static void (*s_tcpParamsReload)(void) = NULL;
void Net4G_SetTcpParamsReload(void (*fn)(void)) { s_tcpParamsReload = fn; }

/* P2 依赖反转（2026-09-30）：TCP 数据分发回调（User 层注册），替代直接调用 Common_Data_Process。 */
static uint8_t* (*s_tcpDispatch)(uint8_t*, uint16_t, uint16_t*) = NULL;
void Net4G_SetTcpDataDispatch(uint8_t* (*fn)(uint8_t*, uint16_t, uint16_t*)) { s_tcpDispatch = fn; }

u8 TCPNetstatus=0; // TCP服务器连接状态：0未连接，1已连接
u8 connectflag=0x00;
uint8_t send4G1363[4096+18];//定义 数据段长+数据段长

volatile u8 TcpconnectTime=0;//TCP重新连接计时
//循环查找子字符串函数并返回子字符串末尾
u8 * find_substring_cyclic(uint8_t *buf, u16 ptrread, const char* substr, u16 length)
{
	u16 maxlen = 0;
    // 入参合法性校验（指针必须非空，子串不能为空）
    if (buf == NULL || substr == NULL || *substr == '\0') 
	{
        return NULL;
    }
	
	if(buf==Uart4G_Rxbuf)
	{
		maxlen=USART_REC_SIZE;
	}
	else if(buf==uartMqttRx.MQTTRxbuf)
	{
		maxlen=MQTT_REC_SIZE;
	}
	else if(buf==uartHttpRx.HTTPRxbuf)
	{
		maxlen=HTTP_REC_SIZE;
	}
	else
	{
		maxlen=USART_REC_SIZE;
	}
    // 子字符串长度（转为uint8_t指针，兼容二进制数据）
    const uint8_t *substr_ptr = (const uint8_t*)substr;
    u16 substr_len = (u16)strlen(substr);

    // 不可能找到的情况（提前返回，提升效率）
    if ( substr_len>maxlen || substr_len > length) 
	{
        return NULL;
    }

    // 调整最大检索长度（不超过缓冲区总长度）
    if (length > maxlen) 
	{
        length = maxlen;
    }

    // 计算起始指针位置（循环处理：posread超过BUF_MAX_LEN时卷回开头）
    uint8_t *start_ptr = buf + (ptrread % maxlen);
    u16 searched_len = 0;  // 已检索长度（控制循环退出）

    // 循环查找：直到检索长度用完
    while (searched_len <= length - substr_len) {
        uint8_t match = 1;
        const uint8_t *sub_ptr = substr_ptr;  // 子串当前比较指针
        uint8_t *buf_ptr = start_ptr;         // 缓冲区当前比较指针

        // 逐字节比较子字符串（纯指针操作，无数组下标）
        for (u16 i = 0; i < substr_len; i++) 
		{
            // 比较当前字节（如果不匹配，标记后跳出）
            if (*buf_ptr != *sub_ptr) 
			{
                match = 0;
                break;
            }

            // 子串指针向后移动
            sub_ptr++;

            // 缓冲区指针向后移动（到达末尾时卷回开头）
            buf_ptr++;
            if (buf_ptr >= buf + maxlen) 
			{
                buf_ptr = buf;
            }
        }

        // 完全匹配：返回末位置的索引（指针转索引）
        if (match) 
		{
            return buf_ptr;
        }

        // 起始指针向后移动（准备下一轮查找）
        start_ptr++;
        if (start_ptr >= buf + maxlen) {
            start_ptr = buf;
        }

        searched_len++;  // 检索长度计数+1
    }

    // 遍历指定长度后未找到
    return NULL;
}


void NetCo::  Queue_Init(UartQueue *queue) 
{
    if (queue == NULL) return;
	 memset(queue, 0, sizeof(UartQueue));
}

//串口4G入队
bool queue_4Genqueue(Uart4GQueue *queue, u8* data, uint16_t len,u8 type,u8 id)
{
	
    // 1. 检查参数有效性
    if (data == NULL || len == 0) return false;

    // 2. 检查队列是否已满
    if (queue->count >= MAX_QUEUE_SIZE) 
	{
        return false;
    }

    // 3. 检查数据长度是否超出单帧最大限制（超出则截断）
    if (len > USART_TX_SIZE) 	
	{
		 return false;   //发送错误的数据格式会导致断线，截断无意义
//        len = USART_TX_SIZE;   
   
    }

    // 4. 拷贝数据到队尾
	memset(queue->elem[queue->tail].buffer,0,sizeof(queue->elem[queue->tail].buffer));
    memcpy(queue->elem[queue->tail].buffer, data, len);
	
    queue->elem[queue->tail].len = len;
	 queue->elem[queue->tail].type=type;
    // 5. 移动队尾指针（循环队列：取模避免越界）
    queue->tail = (queue->tail + 1) % MAX_QUEUE_SIZE;
    queue->count++;

    return true;
}

//串口0入队函数
bool uart0queue_enqueue(Uart0Queue *queue, u8* data, uint16_t len,u8 type)
{

	
    // 1. 检查参数有效性
    if (data == NULL || len == 0) return false;

    // 2. 检查队列是否已满
    if (queue->count >= MAX_QUEUE_SIZE) 
	{
        return false;
    }

    // 3. 检查数据长度是否超出单帧最大限制（超出则截断）
    if (len > UART0_TX_SIZE) 	
	{
		 return false;
//        len = UART0_TX_SIZE;
   
    }

    // 4. 拷贝数据到队尾
    memcpy(queue->elem[queue->tail].buffer, data, len);
	
	
    queue->elem[queue->tail].len = len;
	 queue->elem[queue->tail].type=type;
    // 5. 移动队尾指针（循环队列：取模避免越界）
    queue->tail = (queue->tail + 1) % MAX_QUEUE_SIZE;
    queue->count++;

	
	
    return true;
}


//串口0入队操作
void Printqueue(u8 StartBuf[],u8 Buf[],int len)
{
	u16 newlen=0;
	if (Buf == NULL || len == 0) return ;
	if(StartBuf==NULL)
	{
		uart0queue_enqueue(&uartQueue.uart0que, Buf, len,0);
	}
	else 
	{
		if(posread+len>=USART_REC_SIZE)
		{
			newlen=USART_REC_SIZE-posread;
			uart0queue_enqueue(&uartQueue.uart0que, Buf, newlen,0);
			len=len-newlen;
			uart0queue_enqueue(&uartQueue.uart0que, StartBuf, len,0);
		}
		else
		{
			uart0queue_enqueue(&uartQueue.uart0que, Buf, len,0);
		}
	}
}




bool queue_is_empty(u16 count) 
{
    return (count == 0);
}
//串口4G出队	
void process_uart4G_queue(Uart4GQueue *queue)
{
	u8 uarterror[]="串口异常";	
	if(AtSet_Flag==2 && ResetCount==(-1))
	{
		//  还原上一次队列数据

			queue->head=(queue->head - 1 + MAX_QUEUE_SIZE) % MAX_QUEUE_SIZE;
		

		queue->count++;
		AtSet_Flag=0;
		posread=poswrite;	//我都重发了 ，不关心以前接收的数据
		poslength=0;
		
		if(retry>0)
		{
			retry--;
		}
	}
    // 轮询模式：直接出队发送（串口发送阻塞直到完成）
    if (!queue_is_empty(queue->count))
	{
		if(AtSet_Flag==0)
		{
			AtType=queue->elem[queue->head].type;
			if(AtType==12) s_upIdleCnt=300; // 有type=12的HTTP数据发出，重置5分钟倒计时
			if(AtType==11)
			{
				s_atSendLen = queue->elem[queue->head].len;
				s_zyLenMatched = 0;
			}
				Uart4Gtimeout=0;//开始计时
				while(UART4G.isSendComplete() == false)	//保证在发送前串口未运行，否则会丢掉新串口数据
				{
					//需要增加计时
					if(Uart4Gtimeout==10)
					{
						Printqueue(NULL,uarterror,strlen((char*)uarterror));
						break ;
					}
					
				}
				Uart4Gtimeout=(-1);
		
				AtSet_Flag=1;
				ResetCount=0;//开始计时
				
				UART4G.send(queue->elem[queue->head].buffer,queue->elem[queue->head].len);
				Printqueue(NULL,queue->elem[queue->head].buffer, queue->elem[queue->head].len);
				
				 // 3. 移动队头指针（循环队列）
				queue->head = (queue->head + 1) % MAX_QUEUE_SIZE;
				queue->count--;
				
		}
    }
}
//串口0出队
void process_uart_queue(Uart0Queue *queue)
{
   u8 uarterror[]="串口异常";	

	
    // 轮询模式：直接出队发送（串口发送阻塞直到完成）
    if (!queue_is_empty(queue->count))
	{
				Uart4Gtimeout=0;//开始计时
				while(CmdPort.isSendComplete() == false)
				{
					//需要增加计时
					if(Uart4Gtimeout==10)
					{
						Printqueue(NULL,uarterror,strlen((char*)uarterror));
						break ;
					}
				}
				Uart4Gtimeout=(-1);
				if(queue->elem[queue->head].len>UART0_TX_SIZE)
				{
					queue->elem[queue->head].len=UART0_TX_SIZE;
				}
				
				
	
	
				CmdPort.send(queue->elem[queue->head].buffer,queue->elem[queue->head].len);
			//	for(uint16_t i=0;i<queue->elem[queue->head].len;i++)
			//	 printf("%s",queue->elem[queue->head].buffer[i]);
				 // 3. 移动队头指针（循环队列）
				queue->head = (queue->head + 1) % MAX_QUEUE_SIZE;
				queue->count--;

				
		
    }
}




u8* checkstr(u8* buf, uint32_t buf_size, uint32_t start_pos, uint32_t search_len, const char* substring)
{
    // 安全检查：空指针、无效缓冲区大小、无效查找长度
    if (buf == NULL || buf_size == 0 || substring == NULL || search_len == 0)
        return NULL;

    int needle_len = strlen(substring);
    // 子串长度为0 或 子串长度超过查找范围，直接返回未找到
    if (needle_len == 0 || needle_len > search_len)
        return NULL;

    // 遍历查找范围内的每个起始位置（环形遍历，避免越界）
    for (uint32_t i = 0; i <= search_len - needle_len; i++)
    {
        // 计算当前查找起始位置的环形索引（核心：取模绕回）
        uint32_t curr_idx = (start_pos + i) % buf_size;
        uint8_t match = 1; // 标记是否匹配
		relen=i;	//用于监控升级指令里的数据HTTP包头
        // 逐字节比较（处理跨缓冲区末尾的情况）
        for (int j = 0; j < needle_len; j++)
        {
            // 计算当前比较字节的环形索引（确保不越界）
            uint32_t byte_idx = (curr_idx + j) % buf_size;
            // 字节不匹配，标记并跳出
            if (buf[byte_idx] != substring[j])
            {
                match = 0;
                break;
            }
        }

        // 所有字节匹配，返回实际地址
        if (match)
        {
//			relen=i;
            return &buf[curr_idx];
        }
    }

	
    return NULL; // 未找到匹配
}



const unsigned int crc32tab[] = 
{
    0x00000000L, 0x77073096L, 0xee0e612cL, 0x990951baL,
    0x076dc419L, 0x706af48fL, 0xe963a535L, 0x9e6495a3L,
    0x0edb8832L, 0x79dcb8a4L, 0xe0d5e91eL, 0x97d2d988L,
    0x09b64c2bL, 0x7eb17cbdL, 0xe7b82d07L, 0x90bf1d91L,
    0x1db71064L, 0x6ab020f2L, 0xf3b97148L, 0x84be41deL,
    0x1adad47dL, 0x6ddde4ebL, 0xf4d4b551L, 0x83d385c7L,
    0x136c9856L, 0x646ba8c0L, 0xfd62f97aL, 0x8a65c9ecL,
    0x14015c4fL, 0x63066cd9L, 0xfa0f3d63L, 0x8d080df5L,
    0x3b6e20c8L, 0x4c69105eL, 0xd56041e4L, 0xa2677172L,
    0x3c03e4d1L, 0x4b04d447L, 0xd20d85fdL, 0xa50ab56bL,
    0x35b5a8faL, 0x42b2986cL, 0xdbbbc9d6L, 0xacbcf940L,
    0x32d86ce3L, 0x45df5c75L, 0xdcd60dcfL, 0xabd13d59L,
    0x26d930acL, 0x51de003aL, 0xc8d75180L, 0xbfd06116L,
    0x21b4f4b5L, 0x56b3c423L, 0xcfba9599L, 0xb8bda50fL,
    0x2802b89eL, 0x5f058808L, 0xc60cd9b2L, 0xb10be924L,
    0x2f6f7c87L, 0x58684c11L, 0xc1611dabL, 0xb6662d3dL,
    0x76dc4190L, 0x01db7106L, 0x98d220bcL, 0xefd5102aL,
    0x71b18589L, 0x06b6b51fL, 0x9fbfe4a5L, 0xe8b8d433L,
    0x7807c9a2L, 0x0f00f934L, 0x9609a88eL, 0xe10e9818L,
    0x7f6a0dbbL, 0x086d3d2dL, 0x91646c97L, 0xe6635c01L,
    0x6b6b51f4L, 0x1c6c6162L, 0x856530d8L, 0xf262004eL,
    0x6c0695edL, 0x1b01a57bL, 0x8208f4c1L, 0xf50fc457L,
    0x65b0d9c6L, 0x12b7e950L, 0x8bbeb8eaL, 0xfcb9887cL,
    0x62dd1ddfL, 0x15da2d49L, 0x8cd37cf3L, 0xfbd44c65L,
    0x4db26158L, 0x3ab551ceL, 0xa3bc0074L, 0xd4bb30e2L,
    0x4adfa541L, 0x3dd895d7L, 0xa4d1c46dL, 0xd3d6f4fbL,
    0x4369e96aL, 0x346ed9fcL, 0xad678846L, 0xda60b8d0L,
    0x44042d73L, 0x33031de5L, 0xaa0a4c5fL, 0xdd0d7cc9L,
    0x5005713cL, 0x270241aaL, 0xbe0b1010L, 0xc90c2086L,
    0x5768b525L, 0x206f85b3L, 0xb966d409L, 0xce61e49fL,
    0x5edef90eL, 0x29d9c998L, 0xb0d09822L, 0xc7d7a8b4L,
    0x59b33d17L, 0x2eb40d81L, 0xb7bd5c3bL, 0xc0ba6cadL,
    0xedb88320L, 0x9abfb3b6L, 0x03b6e20cL, 0x74b1d29aL,
    0xead54739L, 0x9dd277afL, 0x04db2615L, 0x73dc1683L,
    0xe3630b12L, 0x94643b84L, 0x0d6d6a3eL, 0x7a6a5aa8L,
    0xe40ecf0bL, 0x9309ff9dL, 0x0a00ae27L, 0x7d079eb1L,
    0xf00f9344L, 0x8708a3d2L, 0x1e01f268L, 0x6906c2feL,
    0xf762575dL, 0x806567cbL, 0x196c3671L, 0x6e6b06e7L,
    0xfed41b76L, 0x89d32be0L, 0x10da7a5aL, 0x67dd4accL,
    0xf9b9df6fL, 0x8ebeeff9L, 0x17b7be43L, 0x60b08ed5L,
    0xd6d6a3e8L, 0xa1d1937eL, 0x38d8c2c4L, 0x4fdff252L,
    0xd1bb67f1L, 0xa6bc5767L, 0x3fb506ddL, 0x48b2364bL,
    0xd80d2bdaL, 0xaf0a1b4cL, 0x36034af6L, 0x41047a60L,
    0xdf60efc3L, 0xa867df55L, 0x316e8eefL, 0x4669be79L,
    0xcb61b38cL, 0xbc66831aL, 0x256fd2a0L, 0x5268e236L,
    0xcc0c7795L, 0xbb0b4703L, 0x220216b9L, 0x5505262fL,
    0xc5ba3bbeL, 0xb2bd0b28L, 0x2bb45a92L, 0x5cb36a04L,
    0xc2d7ffa7L, 0xb5d0cf31L, 0x2cd99e8bL, 0x5bdeae1dL,
    0x9b64c2b0L, 0xec63f226L, 0x756aa39cL, 0x026d930aL,
    0x9c0906a9L, 0xeb0e363fL, 0x72076785L, 0x05005713L,
    0x95bf4a82L, 0xe2b87a14L, 0x7bb12baeL, 0x0cb61b38L,
    0x92d28e9bL, 0xe5d5be0dL, 0x7cdcefb7L, 0x0bdbdf21L,
    0x86d3d2d4L, 0xf1d4e242L, 0x68ddb3f8L, 0x1fda836eL,
    0x81be16cdL, 0xf6b9265bL, 0x6fb077e1L, 0x18b74777L,
    0x88085ae6L, 0xff0f6a70L, 0x66063bcaL, 0x11010b5cL,
    0x8f659effL, 0xf862ae69L, 0x616bffd3L, 0x166ccf45L,
    0xa00ae278L, 0xd70dd2eeL, 0x4e048354L, 0x3903b3c2L,
    0xa7672661L, 0xd06016f7L, 0x4969474dL, 0x3e6e77dbL,
    0xaed16a4aL, 0xd9d65adcL, 0x40df0b66L, 0x37d83bf0L,
    0xa9bcae53L, 0xdebb9ec5L, 0x47b2cf7fL, 0x30b5ffe9L,
    0xbdbdf21cL, 0xcabac28aL, 0x53b39330L, 0x24b4a3a6L,
    0xbad03605L, 0xcdd70693L, 0x54de5729L, 0x23d967bfL,
    0xb3667a2eL, 0xc4614ab8L, 0x5d681b02L, 0x2a6f2b94L,
    0xb40bbe37L, 0xc30c8ea1L, 0x5a05df1bL, 0x2d02ef8dL 
};
 

unsigned int crc32( const unsigned char *buf, unsigned int size)
{
    unsigned int i, crc;
    crc = 0xFFFFFFFF;
    
    for (i = 0; i < size; i++)
    {
        crc = crc32tab[(crc ^ buf[i]) & 0xff] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFF;
}






void NetCo:: Heartbeat_Deal()
{
	u8 heartok[]="心跳正常";
	u16 ptr=uartMqttRx.Posread;
  ptr %= MQTT_REC_SIZE;
	char test=0xd0;
	u16 heartlength=0;//心跳包0xD0前长度
	
	u8 *Heartpos=find_substring_cyclic(uartMqttRx.MQTTRxbuf,ptr, &test,uartMqttRx.Length);//0xD0位置+1
	u8 *startaddr=&uartMqttRx.MQTTRxbuf[ptr];

		
		if(uartMqttRx.Poswrite<uartMqttRx.Posread)
		{
			uartMqttRx.Length=MQTT_REC_SIZE-uartMqttRx.Posread+uartMqttRx.Poswrite;
		}
		else
		{
			uartMqttRx.Length=uartMqttRx.Poswrite-uartMqttRx.Posread;
		}
		if(gpingflag==0xFF)
		{
			return ;
		}
		
		if(Heartpos!= NULL)
		{
			if(Heartpos>startaddr)
			{
				heartlength=Heartpos+1-startaddr;
			}
			else
			{
				heartlength=Heartpos+1-uartMqttRx.MQTTRxbuf+(uartMqttRx.MQTTRxbuf+MQTT_REC_SIZE-startaddr);
				
			}
	
			if(Heartpos<uartMqttRx.MQTTRxbuf+MQTT_REC_SIZE)
			{
				if(*Heartpos==0)
				{
						retry=MAX_RETRY;
						AtSet_Flag=0;
						Printqueue(NULL,heartok,strlen((char * )heartok));
						PingNum=0;
						uartMqttRx.Posread=(ptr + heartlength) % MQTT_REC_SIZE;
					
						if(uartMqttRx.Poswrite<uartMqttRx.Posread)//注：不允许出现poswrite重置0后还大于posread,导致出现头尾碰撞,数据错位（出现该情况的可能性：只写不读）
						{
							uartMqttRx.Length=MQTT_REC_SIZE-uartMqttRx.Posread+uartMqttRx.Poswrite;
						}
						else
						{
							uartMqttRx.Length=uartMqttRx.Poswrite-uartMqttRx.Posread;
						}

				}
			}

		}
		
	
	
}


u16 findIMEI( u8* buf, u16 pos, u16 len)
{
    // 安全判断
    if (buf == NULL || pos < 0 || len < 0) {
        return -1;
    }

    // 要检查的结束位置
    int end = pos + len;

    // 剩余长度都不够 15，直接不用找
    if (len < 15) {
        return -0;
    }

    int count = 0;   // 当前连续数字个数
    int start = -1;  // 连续段起始索引

    // 从 pos 开始，查 len 个字节
    for (int i = pos; i < end; i++)
    {
        // 严格判断 0x30 ~ 0x39（数字）
        if (buf[i] >= 0x30 && buf[i] <= 0x39)
        {
            count++;
            if (count == 1)
            {
                start = i;  // 记录连续段开头
            }
            if (count == 15)
            {
                return start;  // 找到！返回索引
            }
        }
        else
        {
            count = 0;   // 断了，重置
            start = -1;
        }
    }

    return 0;  // 没找到
}



u16 findICCID(u8* buf, u16 pos, u16 len)
{
    u8 *p;
    u16 idx;
    u16 i;
    u16 start = 0;
    int valid = 0;

    if (buf == NULL || len < 5) return 0;

    p = find_substring_cyclic(buf, pos, "CCID:", len);
    if (p == NULL) return 0;

    // find_substring_cyclic返回的是子串末字符的下一位置(即冒号之后)，无需再跳过"CCID:"5字符
    // 直接从p开始跳过空格等分隔符，定位ICCID首个字母/数字
    idx = (u16)(p - buf);
    for (i = 0; i < len; i++)
    {
        u8 c = buf[idx];
        bool isAlnum = ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'));
        if (isAlnum)
        {
            start = idx;
            break;
        }
        idx++;
        if (idx >= USART_REC_SIZE) idx = 0;
    }
    if (i >= len) return 0;   // 冒号后没找到ICCID起始

    // 从ICCID起始一直收集到连续0x0D,0x0A结束，不再固定19位
    for (; i < len; i++)
    {
        u8 c = buf[idx];
        u16 nextIdx = idx + 1;
        if (nextIdx >= USART_REC_SIZE) nextIdx = 0;
        if (c == 0x0D && buf[nextIdx] == 0x0A)   // 连续\r\n作为结束
        {
            return (valid > 0) ? start : 0;
        }
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
        {
            valid++;
        }
        idx++;
        if (idx >= USART_REC_SIZE) idx = 0;
    }
    return 0;
}

void ConnStatus_Common(void)
{
    Printqueue(Uart4G_Rxbuf, Uart4G_Rxbuf + posread, poslength);
    posread = poswrite;
    poslength = 0;
    retry = MAX_RETRY;
    AtSet_Flag = 0;
    ResetCount = -1;
}

static void CheckMipSendLen(void)
{
	u8 *p = find_substring_cyclic(Uart4G_Rxbuf,posread,"+MIPSEND:",poslength);
	u16 rsp_channel=0;
	u16 rsp_len=0;

	if(p == NULL) return;
	while(p < Uart4G_Rxbuf + USART_REC_SIZE && (*p < '0' || *p > '9')) p++;
	p = parse_u16(p, &rsp_channel, Uart4G_Rxbuf);
	if(p == NULL) return;
	while(p < Uart4G_Rxbuf + USART_REC_SIZE && (*p < '0' || *p > '9')) p++;
	p = parse_u16(p, &rsp_len, Uart4G_Rxbuf);
	if(p != NULL && rsp_len == s_atSendLen) s_zyLenMatched = 1;
}

static void AdvancePosreadTo(u8 *p)
{
	if(p > Uart4G_Rxbuf + posread)
	{
		posread += p - (Uart4G_Rxbuf + posread);
	}
	else if(p < Uart4G_Rxbuf + posread)
	{
		posread += (Uart4G_Rxbuf + USART_REC_SIZE) - (Uart4G_Rxbuf + posread) + (p - Uart4G_Rxbuf);
	}
	posread %= USART_REC_SIZE;
	if(poswrite < posread)
	{
		poslength = USART_REC_SIZE - posread + poswrite;
	}
	else
	{
		poslength = poswrite - posread;
	}
}

void NetCo:: AT_Deal()
{
		
	if( (AtType!=0xFF && AtType!=12) || (g4GModel == MODEL_ZY && AtType==0xFF) ) // ZY的0xFF需等待>提示
	{
		u8 errorbuf[]="数据异常";
		u8 restbuf[]="重启4G模块";
		u8 configbuf[]="配置成功";
		u8 simbuf[30]="查询卡号：";
		u8 uarterror[]="串口异常";	
		u8 TCPCON[50]="";
		if(retry==0 && ResetCount<0)
		{
			
			Uart4Gtimeout=0;//开始计时
			while(UART4G.isSendComplete() == false)	//保证在发送前串口未运行，否则会丢掉新串口数据
			{
				//需要增加计时
				if(Uart4Gtimeout==10)
				{
					Printqueue(NULL,uarterror,strlen((char*)uarterror));
					break ;
				}
				
			}
			Uart4Gtimeout=(-1);
			
			UART4G.send((u8*)SETREST,strlen((char*)SETREST));//重启 
			Printqueue(NULL,restbuf,strlen((char*)restbuf));
			Set_Reset4G; //硬件复位
			
			AtSet_Flag=0;
			AtType=0;
			Netinit=0;
			gpingflag=0xff;
			connectflag=0;
			AtDealSnap(); if (AtDealCanBlock()) vTaskDelay(pdMS_TO_TICKS(2000)); else delay_ms(2000);
			posread=poswrite;
			poslength=0;
		}
		else if(ResetCount>=0 && ResetCount<RESP_TIMEOUT && AtSet_Flag==1 && poswrite!=posread)	
		{
			if(ResetCount==RESP_TIMEOUT-1 && poslength!=0  )  
			{
				Printqueue(NULL,errorbuf,strlen((char*)errorbuf));
				ResetCount=-1;
			}
					if(g4GModel == MODEL_ZY && AtType==0xFF) // ZY等待>提示后再发数据
					{
						if(find_substring_cyclic(Uart4G_Rxbuf,posread,">",poslength)!= NULL)
						{
							posread=poswrite;
							poslength=0;
							retry=MAX_RETRY;
							AtSet_Flag=0;
						}
					}
					else if(AtType==0)	//配置AT指令
					{
						if(find_substring_cyclic(Uart4G_Rxbuf,posread, "OK",poslength)!= NULL)  
						{
						//Printqueue(Uart4G_Rxbuf,Uart4G_Rxbuf+posread,poslength);
						//	Printqueue(NULL,configbuf,strlen((char*)configbuf));
							posread=poswrite;
							poslength=0;
							retry=MAX_RETRY;
							AtSet_Flag=0;
						}
					}
					else if(AtType==11)	//数据发送
					{
						if(g4GModel == MODEL_ZY)
						{
							u8 *pOK = NULL;
							CheckMipSendLen();//检测发送和接收长度是否一致
							pOK = find_substring_cyclic(Uart4G_Rxbuf,posread,"OK\r\n",poslength);
							u8 *perror = find_substring_cyclic(Uart4G_Rxbuf,posread,"+MIPSEND: 0,0",poslength);
							if(pOK != NULL && s_zyLenMatched)
							{
								AdvancePosreadTo(pOK);//posread 只推进到OK\r\n 之后
								retry=MAX_RETRY;
								AtSet_Flag=0;
							}
							else if(pOK != NULL && perror != NULL)// 收到OK但发送失败，认为4G串口异常，复位4G模块
							{
								//Printqueue(NULL,uarterror,strlen((char*)uarterror));
								Uart4Gtimeout=0;
								while(UART4G.isSendComplete() == false)
								{
									if(Uart4Gtimeout==10) break;
								}
								Uart4Gtimeout=(-1);
								UART4G.send((u8*)SETREST,strlen((char*)SETREST));
								Printqueue(NULL,restbuf,strlen((char*)restbuf));
								Set_Reset4G;
								Netinit=0;
								connectflag=0;
								if(Uptry>=1)
								{
									// 保留startbytes/endbytes等升级上下文，初始化完成后由HttpUpDeal重连HTTP并续传
									HttpResumeAfterReset=1;
									HttpNeedRelink=0;
									HttpRelinking=0;
								}
								else
								{
									HttpResumeAfterReset=0;
								}
								AtDealSnap(); if (AtDealCanBlock()) vTaskDelay(pdMS_TO_TICKS(2000)); else delay_ms(2000);
							}
						}
						else
						{
							u8 *pSendOk = find_substring_cyclic(Uart4G_Rxbuf,posread,"SEND OK\r\n",poslength);
							if(pSendOk != NULL)
							{
								AdvancePosreadTo(pSendOk);//posread 只推进到 SEND OK\r\n 之后
								retry=MAX_RETRY;
								AtSet_Flag=0;
							}
						}
					}
					else if(AtType==1)	//查询卡号IMEI
					{
						if(find_substring_cyclic(Uart4G_Rxbuf,posread, "OK",poslength)!= NULL)
						{
							u16 startpos=findIMEI(Uart4G_Rxbuf,posread,poslength);//连续15个字符才算正确
							if(startpos!=0)
							{
								memset(Device_Code,0,sizeof(Device_Code));
								strncpy(IMEINUM,(const char *)&Uart4G_Rxbuf[startpos],15);
								memcpy(Device_Code,IMEINUM,sizeof(IMEINUM));
						
								sprintf((char*)simbuf, "查询IMEI号： %s\r\n", IMEINUM);
								Printqueue(NULL,simbuf,strlen((char * )simbuf));
								posread=poswrite;
								poslength=0;
								retry=MAX_RETRY;
								AtSet_Flag=0;
							}
						}
					}
					else if(AtType==2  )	//无OK响应的AT指令
					{		
						if(find_substring_cyclic(Uart4G_Rxbuf,posread, "ERROR",poslength)!= NULL)
						{
							posread=poswrite;
							poslength=0;
							retry=0;	//重启
						}
						else
						{
							
							posread=poswrite;
							poslength=0;
							
							retry=MAX_RETRY;
							AtSet_Flag=0;
						}
					}
				
					else if(AtType==3)	//配置连接  IP
					{
						if(g4GModel == MODEL_HZ)
						{
							if(find_substring_cyclic(Uart4G_Rxbuf,posread, "0, ALREADY CONNECT",poslength)!= NULL)
							{
								MQTTNetstatus=0;
								ConnStatus_Common();
								gpingflag=0xff;
								sprintf((char*)OVERTCP,"AT+CIPCLOSE=%d,1\r\n",0);
								gNetCo.Net_SET(OVERTCP,strlen((char*)OVERTCP));	//断开TCP
								
								 gMqttCo.AIR780E_EstablishTCPConnection(0, ServerIP, 1883); 	
								
								
							}
							else if(find_substring_cyclic(Uart4G_Rxbuf,posread, "0, CONNECT FAIL",poslength)!= NULL) //STATE: PDP DEACT CONNECT FAIL
							{
								MQTTNetstatus=0;
								ConnStatus_Common();
								gpingflag=0xff;
								 gMqttCo.AIR780E_EstablishTCPConnection(0, ServerIP, 1883); 
								
								
							}
							else if(find_substring_cyclic(Uart4G_Rxbuf,posread, "0, CONNECT OK",poslength)!= NULL)
							{
								MQTTNetstatus=1;
								ConnStatus_Common();
								
	//							gMqttCo.BuildMQTTConnectPacket(Uart4G_TXbuf,Device_Code,NULL,NULL);  //发送连接包
								gMqttCo.BuildMQTTConnectPacket(Uart4G_TXbuf,Device_Code,"yz_FSU","a1xZleLqoY");
							}						
							else if(find_substring_cyclic(Uart4G_Rxbuf,posread, "1, ALREADY CONNECT",poslength)!= NULL)
							{
								HTTPNetstatus=0;
								ConnStatus_Common();
								
								sprintf((char*)OVERTCP,"AT+CIPCLOSE=%d,1\r\n",1);
								gNetCo.Net_SET(OVERTCP,strlen((char*)OVERTCP));	//断开HTTP
								
								gMqttCo.AIR780E_EstablishTCPConnection(1, LoadIP, parse_port_u16(LoadPort));
								
								
							}
							else if(find_substring_cyclic(Uart4G_Rxbuf,posread, "1, CONNECT FAIL",poslength)!= NULL) //STATE: PDP DEACT CONNECT FAIL
							{
								HTTPNetstatus=0;
								ConnStatus_Common();
								// 交由HttpUpDeal统一计数(Uptry++)、超限判失败并停止重连，避免此处紧循环
								HttpNeedRelink=1;
							}
							else if(find_substring_cyclic(Uart4G_Rxbuf,posread, "1, CONNECT OK",poslength)!= NULL)
							{
								HTTPNetstatus=1;
								ConnStatus_Common();
							}
							else if(find_substring_cyclic(Uart4G_Rxbuf,posread, "2, ALREADY CONNECT",poslength)!= NULL)
							{
								TCPNetstatus=0;
								connectflag=0;
								ConnStatus_Common();
								
								sprintf((char*)OVERTCP,"AT+CIPCLOSE=%d,1\r\n",2);
								gNetCo.Net_SET(OVERTCP,strlen((char*)OVERTCP));	//断开TCP
								
								connectflag=1;
								if (s_tcpParamsReload) s_tcpParamsReload();   // 重连前刷新 TCP 参数（U盘导入即生效）
	//							sprintf((char*)TCPCON,"AT+CIPSTART=%d,TCP,%s,%d\r\n",2, tcpconfig,tcpport);
								sprintf((char*)TCPCON,"AT+CIPSTART=%d,TCP,%d.%d.%d.%d,%d\r\n",2, tcpconfig[0],tcpconfig[1],tcpconfig[2],tcpconfig[3],tcpport);
								gNetCo.Net_SET(TCPCON,strlen((char*)TCPCON),3);
								
							}
							else if(find_substring_cyclic(Uart4G_Rxbuf,posread, "2, CONNECT FAIL",poslength)!= NULL) //STATE: PDP DEACT CONNECT FAIL
							{
								TCPNetstatus=0;
								connectflag=0;
								
								ConnStatus_Common();
								
								
							}
							else if(find_substring_cyclic(Uart4G_Rxbuf,posread, "2, CONNECT OK",poslength)!= NULL)
							{
								connectflag=1;
								TCPNetstatus=1;
								TcpconnectTime=0;//连接成功，重置计时
								ConnStatus_Common();
							}
						}
						else if(g4GModel == MODEL_ZY)
						{

							if(find_substring_cyclic(Uart4G_Rxbuf,posread,"+MIPOPEN: 0,0",poslength)!= NULL)
							{
								MQTTNetstatus=1;
								ConnStatus_Common();
								gMqttCo.BuildMQTTConnectPacket(Uart4G_TXbuf,Device_Code,"yz_FSU","a1xZleLqoY");
							}
							else if(find_substring_cyclic(Uart4G_Rxbuf,posread,"+MIPOPEN: 1,0",poslength)!= NULL)
							{
								HTTPNetstatus=1;
								ConnStatus_Common();
							}
							else if(find_substring_cyclic(Uart4G_Rxbuf,posread,"+MIPOPEN: 2,0",poslength)!= NULL)
							{
								connectflag=1;
								TCPNetstatus=1;
								TcpconnectTime=0;//连接成功，重置计时
								ConnStatus_Common();
							}
							else if(find_substring_cyclic(Uart4G_Rxbuf,posread,"+MIPOPEN",poslength)!= NULL)  //连接失败(result非0)
							{
								// TCP(cid=2)失败：置位断开，60秒后由TcpconnectTime触发重连
								if(find_substring_cyclic(Uart4G_Rxbuf,posread,"+MIPOPEN: 2,",poslength)!= NULL)
								{
									connectflag=0;
									ConnStatus_Common();
								}
								// HTTP(cid=1)失败：丢弃该连接残留的MIPSEND/GET帧，交由HttpUpDeal统一计数(Uptry++)、超限判失败并停止重连，不重启
								else if(find_substring_cyclic(Uart4G_Rxbuf,posread,"+MIPOPEN: 1,",poslength)!= NULL)
								{
									HTTPNetstatus=0;
									memset(&uartQueue.uart4Gque, 0, sizeof(uartQueue.uart4Gque));
									ConnStatus_Common();
									HttpNeedRelink=1;
								}
								else  // MQTT(cid=0)失败：重启4G模块
								{
									u8 linkFailBuf[]="MIPOPEN连接失败,重启4G模块";
									gNetCo.Queue_Init(&uartQueue);//清空队列
									Uart4Gtimeout=0;
									while(UART4G.isSendComplete() == false)
									{
										if(Uart4Gtimeout==10) break;
									}
									Uart4Gtimeout=(-1);
									UART4G.send((u8*)SETREST,strlen((char*)SETREST));//重启4G
									Printqueue(NULL,linkFailBuf,strlen((char*)linkFailBuf));
									if(Uptry>=1)                    // 正在升级中
									{
										HttpResumeAfterReset=1;     // 打标记：重启后要续传升级
										HttpNeedRelink=0;
										HttpRelinking=0;
									}
									else
									{
										HttpResumeAfterReset=0;     // 非升级：重启后不需要续传
									}
									Set_Reset4G;//硬件复位
									Netinit=0;//重新初始化
								}
							}
							else if(find_substring_cyclic(Uart4G_Rxbuf,posread,"+CME ERROR:",poslength)!= NULL)  //连接失败(result非0)
							{
								// 此处按升级中的HTTP(cid=1)连接失败处理，清残留队列并触发统一重连
								if(Uptry>=1 )
								{
									HTTPNetstatus=0;
									memset(&uartQueue.uart4Gque, 0, sizeof(uartQueue.uart4Gque));
									ConnStatus_Common();
									HttpNeedRelink=1;
								}
								else
								{
									// 非升级场景按连接状态区分：MQTT未连接立即重发；TCP未连接置断开，交由60s周期重连
									if(MQTTNetstatus==0)
									{
										ResetCount=-1; // MQTT未连接，重发当前失败的AT连接指令
									}
									else if(tcpenable==1 && TCPNetstatus==0)
									{
										TCPNetstatus=0;
										connectflag=0; // TCP未连接，交给CustomTcpLinkCtrl按60s计时重连
										ConnStatus_Common(); // 清错误响应与AT状态，防止超时机制再次触发重发
									}
									else
									{
										ConnStatus_Common();
									}
								}
							}
						}
						
					}
					else if(AtType==4)
					{
						if(find_substring_cyclic(Uart4G_Rxbuf,posread,"STATE: IP INITIAL",poslength)!= NULL)
						{
							Printqueue(Uart4G_Rxbuf,Uart4G_Rxbuf+posread,poslength);
							retry=MAX_RETRY;
							posread=poswrite;
							poslength=0;
							AtSet_Flag=0;
							
						}
						else
						{
							Uart4Gtimeout=0;//开始计时
							while(UART4G.isSendComplete() == false)	//保证在发送前串口未运行，否则会丢掉新串口数据
							{
								//需要增加计时
								if(Uart4Gtimeout==10)
								{
									Printqueue(NULL,uarterror,strlen((char*)uarterror));
									break ;
								}
								
							}
							Uart4Gtimeout=(-1);
							
							UART4G.send((u8*)SETREST,strlen((char*)SETREST));//重启 
							Printqueue(NULL,restbuf,strlen((char*)restbuf));
							Set_Reset4G; //硬件复位
							
							AtSet_Flag=0;
							AtType=0;
							Netinit=0;
							gpingflag=0xff;
							AtDealSnap(); if (AtDealCanBlock()) vTaskDelay(pdMS_TO_TICKS(2000)); else delay_ms(2000);
							posread=poswrite;
							poslength=0;
							
						}
					}
					else if(AtType==5)//网络质量查询
					{
						u8 *pNet = NULL; 
					
						pNet=find_substring_cyclic(Uart4G_Rxbuf,posread,"+CSQ: ",poslength);
						if(pNet!= NULL)
						{
							parse_u8(pNet,&RSSI,Uart4G_Rxbuf); 
							Printqueue(Uart4G_Rxbuf,Uart4G_Rxbuf+posread,poslength);
							retry=MAX_RETRY;
							posread=poswrite;
							poslength=0;
							AtSet_Flag=0;
							
						}
						
					}
					else if(AtType==6)//CCID
					{
						if(find_substring_cyclic(Uart4G_Rxbuf,posread,"OK",poslength)!= NULL)
						{
							u16 startpos=findICCID(Uart4G_Rxbuf,posread,poslength);
							if(startpos!=0)
							{
								u8 n=0;
								memset(ICCIDNUM,0,sizeof(ICCIDNUM));
								// ICCID允许字母数字混合，拷贝时同样放行字母
								while(n<(sizeof(ICCIDNUM)-1))
								{
									u16 ridx = (startpos + n) % USART_REC_SIZE;  //环形缓冲回绕
									u8 c = Uart4G_Rxbuf[ridx];
									bool isAlnum = ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'));
									if(!isAlnum) break;
									ICCIDNUM[n]=(char)c;
									n++;
								}
								ICCIDNUM[n]=0;
								posread=poswrite;
								poslength=0;
								retry=MAX_RETRY;
								AtSet_Flag=0;
							}
						}
					}
					else if(AtType==8)//网卡检测
					{
						if(find_substring_cyclic(Uart4G_Rxbuf,posread,"CREG: 0,1",poslength)!= NULL)
						{
							Printqueue(Uart4G_Rxbuf,Uart4G_Rxbuf+posread,poslength);
							retry=MAX_RETRY;
							posread=poswrite;
							poslength=0;
							AtSet_Flag=0;
						}
					}
					
					
		}
		else if(ResetCount==(-1) && AtSet_Flag==1)	
		{
				AtSet_Flag=2;
		}
	}
	else
	{
		if(Uptry>=1 && AtType==12)
		{
			return;
		}
		
			AtSet_Flag=0;
	}
}




bool NetCo::Net_SET(u8 Buf[],int len,u8 type,u8 id)
{
    if (Buf == NULL || len == 0) return false;
	
	if(type==11 || type==12)
	{
		if(uartQueue.uart4Gque.count>MAX_QUEUE_SIZE-2)
		{
			
			u8 quebuf[]="入队失败：4G队列已满";
			Printqueue(NULL,quebuf,strlen((char*)quebuf));
			
			return false;
		}
		
		if(g4GModel == MODEL_HZ)
		{
			sprintf((char*)ATSEND,"AT+CIPSEND=%d,%d\r\n",id,len);
		}
		else
		{
			sprintf((char*)ATSEND,"AT+MIPSEND=%d,%d\r\n",id,len);
		}
		
		gNetCo.Net_SET(ATSEND,strlen((char*)ATSEND),0xFF);
	}
	
    return queue_4Genqueue(&uartQueue.uart4Gque, Buf, len,type,id);
}


void NetCo::NetInit()
{
	u8 ATCIPSP[30]="AT+CIPSPRT=0\r\n";
	u8 ATCIPSTATUS[20]="AT+CIPSTATUS\r\n";
	if(Netinit==0)
	{
		
		Queue_Init(&uartQueue);// 4G发送队列统一在初始化时清空，各复位分支无需重复调用
		retry=MAX_RETRY;// 初始化时恢复重发次数，各复位分支无需重复设置
		ResetCount=-1;// 初始化时清除重发计时，初始为-1表示空闲，各复位分支无需重复设置
		gDeviceInfoReportFlag=0;// 初始化时清除设备信息上报标志，各复位分支无需重复设置
		TCPNetstatus=0;
		connectflag=0;// TCP连接标志统一在初始化时置断开，各复位分支无需重复设置
		MQTTNetstatus=0;
		HTTPNetstatus=0;
		PinCount=0;
		pollCount=0;
		posread=0;
		poswrite=0;
		poslength=0;
		AtSet_Flag=0;
		AtType=0;
		gpingflag=0xff;
		rcu_periph_clock_enable(RCU_GPIOD);
		gpio_mode_set(Reset4G_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, Reset4G_PIN);
		gpio_output_options_set(Reset4G_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, Reset4G_PIN);
		Clr_Reset4G;      // 先明确低电平（通电）
		Set_Reset4G;      // 拉高断电/复位
		vTaskDelay(pdMS_TO_TICKS(500));   // 保持足够脉宽，具体按 ML307C 硬件复位/掉电要求
		Clr_Reset4G;      // 拉低恢复
		vTaskDelay(pdMS_TO_TICKS(5000));  // 等模块开机到 AT 就绪，再发指令

		gMqttCo.gPollPara.Poll_interval = 600;
		int count = sizeof(poll_table) / sizeof(poll_table[0]);
		 gMqttCo.gPollPara.gPollCount=count;
		for (int i = 0; i < gMqttCo.gPollPara.gPollCount; i++) 
		{
			gMqttCo.gPollPara.gPollList[i].cid1 = poll_table[i][0];
			gMqttCo.gPollPara.gPollList[i].cid2 = poll_table[i][1];
			gMqttCo.gPollPara.gPollList[i].gid = poll_table[i][2];
			gMqttCo.gPollPara.gPollList[i].ver  =POLL_VERSION    ;
		}
		
		Netinit=1;
		Net_SET(SHOWOFF,strlen((char*)SHOWOFF));  //关闭回显
			
		if(g4GModel == MODEL_HZ)
		{
			Net_SET(GETIMEI,strlen((char*)GETIMEI),1); //查询卡号
			Net_SET(GETCCID,strlen((char*)GETCCID),6); // query ICCID
			
			Net_SET(GETCREG,strlen((char*)GETCREG),8);
			// Net_SET(SETBOUND,strlen((char*)SETBOUND)); //设置波特率115200
			Net_SET(ONFFUPDATE,strlen((char*)ONFFUPDATE)); //关闭自动升级
			
			Net_SET(ATHEART,strlen((char*)ATHEART));//启动第二路的心跳包功能
			Net_SET(ATCGA,strlen((char*)ATCGA)); 
			Net_SET(ATCIPSTATUS,strlen((char*)ATCIPSTATUS),4); 
			Net_SET(ATCIPMODE,strlen((char*)ATCIPMODE)); 
			Net_SET(ATCSTT,strlen((char*)ATCSTT)); 
			Net_SET(ATCIICR,strlen((char*)ATCIICR)); 
			Net_SET(ATCIFSR,strlen((char*)ATCIFSR),2); 
			// Net_SET(ATCHECK,strlen((char*)ATCHECK)); 
			Net_SET(ATCIPSP,strlen((char*)ATCIPSP));  //关闭发送响应格式
		}
		else if(g4GModel == MODEL_ZY)
		{
			Net_SET(GETHZIMEI,strlen((char*)GETHZIMEI),1); //查询卡号IMEI
			Net_SET(GETCCID_ZY,strlen((char*)GETCCID_ZY),6); //ICCID
		
		}
		
	  gMqttCo.AIR780E_EstablishTCPConnection(0, ServerIP, 1883); 
		
		
		
	}
	
}


void NetCo::CloseCheck(u8 * buf,u16 pos,u16 poslen)//断线检测
{
        u8 *pMQTT_close = NULL; 
        u8 *pHTTP_close = NULL; 
		u8 *pTCP_close = NULL; 
		u8 *pDisconn = NULL;
		u16 postmp=0;
		u16 poslentmp=0;
	
        uint32_t newlength=0;//第二段写入长度
        uint32_t reaminLength=0;//第一段写入长度
        char Mqttclose[15]="0, CLOSED";
        char Httpclose[15]="1, CLOSED";
		char Tcpclose[15]="2, CLOSED";
	
	
		postmp=pos;
		poslentmp=poslen;

		if(g4GModel == MODEL_ZY)
		{
			u16 disconn_id=0;
			pDisconn = find_substring_cyclic(buf,pos, "+MIPURC: \"disconn\",",poslentmp);
			if(pDisconn != NULL)
			{
				parse_u16(pDisconn, &disconn_id, buf);
				if(disconn_id==0) pMQTT_close = pDisconn;
				else if(disconn_id==1) pHTTP_close = pDisconn;
				else if(disconn_id==2) pTCP_close = pDisconn;
			}
		}
		else if(g4GModel == MODEL_HZ)
		{
			 pMQTT_close = find_substring_cyclic(buf,pos, Mqttclose,poslentmp);
			 pHTTP_close = find_substring_cyclic(buf,pos, Httpclose,poslentmp);
			 pTCP_close = find_substring_cyclic(buf,pos, Tcpclose,poslentmp);
		}
		
        if(pMQTT_close != NULL) 
        {
                MQTTNetstatus=0;
                if(uartMqttRx.Poswrite+ strlen(CloseFlag)>=MQTT_REC_SIZE)
                {
                        
                        reaminLength=MQTT_REC_SIZE-uartMqttRx.Poswrite;
                        memcpy(uartMqttRx.MQTTRxbuf+uartMqttRx.Poswrite,CloseFlag ,reaminLength);
                        uartMqttRx.Poswrite=0;
                        newlength=strlen(CloseFlag)-reaminLength;
                        memcpy(uartMqttRx.MQTTRxbuf, CloseFlag+reaminLength, newlength);
                        uartMqttRx.Poswrite+=newlength;
                }
                else
                {
                        memcpy(uartMqttRx.MQTTRxbuf+uartMqttRx.Poswrite,CloseFlag,strlen(CloseFlag));
                        uartMqttRx.Poswrite+=strlen(CloseFlag);
                }
        
                if(uartMqttRx.Poswrite<uartMqttRx.Posread)//注：不允许出现poswrite重置0后还大于posread,导致出现头尾碰撞,数据错位（出现该情况的可能性：只写不读）
                {
                        uartMqttRx.Length=MQTT_REC_SIZE-uartMqttRx.Posread+uartMqttRx.Poswrite;
                }
                else
                {
                        uartMqttRx.Length=uartMqttRx.Poswrite-uartMqttRx.Posread;
                }
        }
        
        
         
        if(pHTTP_close != NULL) 
        {
				HTTPNetstatus=0;
				if(Uptry>=1) HttpNeedRelink=1; // 升级过程中HTTP断线，只标记重连请求，实际连接由HttpUpDeal发起
				memcpy(uartHttpRx.HTTPRxbuf+uartHttpRx.Poswrite,CloseFlag,strlen(CloseFlag));
				uartHttpRx.Poswrite+=strlen(CloseFlag);
				uartHttpRx.Length=uartHttpRx.Poswrite-uartHttpRx.Posread;

        }
		
		 if(pTCP_close != NULL) 
        {
				TCPNetstatus=0;
				memcpy(uartTcpRx.TCPRxbuf+uartTcpRx.Poswrite,CloseFlag,strlen(CloseFlag));
				uartTcpRx.Poswrite+=strlen(CloseFlag);
				uartTcpRx.Length=uartTcpRx.Poswrite-uartTcpRx.Posread;
        }

		
		while(1)
		{
			/*循环检测确保断线CLOSE没遗漏*/
			if(g4GModel == MODEL_ZY)
			{
				u16 disconn_id=0;
				pMQTT_close = NULL;
				pHTTP_close = NULL;
				pTCP_close = NULL;
				pDisconn = find_substring_cyclic(buf,postmp, "+MIPURC: \"disconn\",",poslentmp);
				if(pDisconn != NULL)
				{
					parse_u16(pDisconn, &disconn_id, buf);
					if(disconn_id==0) pMQTT_close = pDisconn;
					else if(disconn_id==1) pHTTP_close = pDisconn;
					else if(disconn_id==2) pTCP_close = pDisconn;
				}
			}
			else if(g4GModel == MODEL_HZ)
			{
				pMQTT_close = find_substring_cyclic(buf,postmp, Mqttclose,poslentmp);
				pHTTP_close = find_substring_cyclic(buf,postmp, Httpclose,poslentmp);
				pTCP_close = find_substring_cyclic(buf,postmp, Tcpclose,poslentmp);
			}
		
			if(pMQTT_close!=NULL)
			{
				if(pMQTT_close>(buf+postmp))
				{
					posread+=pMQTT_close-(buf+postmp);
					
				}
				else if(pMQTT_close<(buf+postmp))
				{
					posread+=(buf+USART_REC_SIZE)-(buf+postmp)+(pMQTT_close-buf);//末尾剩余字节+头字节
					
				}
				 posread %= USART_REC_SIZE;
			}
			else if(pHTTP_close!=NULL)
			{
				if(pHTTP_close>(buf+postmp))
				{
					posread+=pHTTP_close-(buf+postmp);
					 
				}
				else if(pHTTP_close<(buf+postmp))
				{
					posread+=(buf+USART_REC_SIZE)-(buf+postmp)+(pHTTP_close-buf);//末尾剩余字节+头字节
					 
				}
				posread %= USART_REC_SIZE;
			}
			else if(pTCP_close!=NULL)
			{
				if(pTCP_close>(buf+postmp))
				{
					posread+=pTCP_close-(buf+postmp);
					 
				}
				else if(pTCP_close<(buf+postmp))
				{
					posread+=(buf+USART_REC_SIZE)-(buf+postmp)+(pTCP_close-buf);//末尾剩余字节+头字节
					 
				}
				posread %= USART_REC_SIZE;
				
				
			}
			else 
			{
				break;
			}
			
			postmp=posread;
			 if (poswrite < postmp)
			 {
				poslentmp = USART_REC_SIZE - postmp + poswrite;
			 }
			else
			{    
				poslentmp = poswrite - posread;
			}
		}
		
		
		
		
		
		
}


void NetCo::DealwithRecdata()
{
	uint32_t newlength=0;//第二段写入长度
	uint32_t reaminLength=0;//第一段写入长度
	
	u8 *p_start = NULL;  // 帧头起始指针
	uint16_t channel = 0;   // 通道号
	uint16_t data_len = 0; // 纯数据长度
	uint8_t *p_data = NULL;// 纯数据起始地址
	u8 *pfind=NULL;
	u16 pstartlen=0;
	
		if(poswrite<posread)
		{
			poslength=USART_REC_SIZE-posread+poswrite;
		}
		else
		{
			poslength=poswrite-posread;
		}
	 // =====================  Step1~3：按型号查找帧头并解析通道号/长度 =====================
	 if(g4GModel == MODEL_ZY)
	 {
		 const char *zyHead = "+MIPURC: \"rtcp\",";
		 p_start = find_substring_cyclic(Uart4G_Rxbuf,posread, zyHead,poslength);
		 if(p_start == NULL)
		 {
			  CloseCheck(Uart4G_Rxbuf,posread,poslength);
			  return;
		 }
		 pfind = p_start;
		 pfind = parse_u16(pfind, &channel,Uart4G_Rxbuf);
		 if(pfind == NULL) return;
		 if (*pfind == ',') pfind++;
		 if (pfind >= Uart4G_Rxbuf + USART_REC_SIZE) pfind = Uart4G_Rxbuf;
		 pfind = parse_u16(pfind, &data_len,Uart4G_Rxbuf);
		 if(pfind == NULL) return;
		 if (*pfind == ',') pfind++;
		 if (pfind >= Uart4G_Rxbuf + USART_REC_SIZE) pfind = Uart4G_Rxbuf;
		 p_data = pfind;
	 }
	 else
	 {
		 p_start = find_substring_cyclic(Uart4G_Rxbuf,posread, "+RECEIVE,",poslength);
		 if(p_start == NULL)
		 {
			  CloseCheck(Uart4G_Rxbuf,posread,poslength);
			  return;
		 }
		 p_data = find_substring_cyclic( Uart4G_Rxbuf,posread+9, ":\r\n",poslength);
		 if(p_data == NULL) return;
		 pfind=parse_u16(p_start, &channel,Uart4G_Rxbuf);
		 if (*pfind == ',') pfind++; // 跳过,
		 if (pfind >= Uart4G_Rxbuf + USART_REC_SIZE)
		 {
			 pfind = Uart4G_Rxbuf;
		 }
		 pfind=parse_u16(pfind, &data_len,Uart4G_Rxbuf);
	 }
			
			
			if(p_data<(Uart4G_Rxbuf+posread))//说明循环回开头了
			{
					pstartlen=(Uart4G_Rxbuf + USART_REC_SIZE)-(Uart4G_Rxbuf+posread) + ((u8*)p_data - Uart4G_Rxbuf);
			}
			else
			{
					pstartlen=((u8*)p_data - (Uart4G_Rxbuf+posread));  // 4G前缀长度
			}
												
            // =====================  Step4：合法性判断（防止越界）=====================
            if(channel >= 6 || data_len == 0 || poslength-pstartlen<data_len)
               return ;
	
			memset(RECDatatmp,0,sizeof(RECDatatmp));
			if(p_data+data_len>Uart4G_Rxbuf + USART_REC_SIZE)
			{
				
				reaminLength=(Uart4G_Rxbuf + USART_REC_SIZE)-p_data;
				memcpy(RECDatatmp, p_data,reaminLength);
				newlength=data_len-reaminLength;
				memcpy(RECDatatmp+reaminLength, Uart4G_Rxbuf, newlength);
			}
			else
			{
				memcpy(RECDatatmp,p_data,data_len);
			}	
			 // =====================  Step5：按通道存数据（去掉帧头，只存纯数据）=====================
          switch(channel)
          {
                case 0:  // 服务器0 → 存buf0
					if(data_len>MQTT_REC_SIZE)
					{
						return ;
					}
					else
					{
							if(uartMqttRx.Poswrite+ data_len>=MQTT_REC_SIZE)
							{
								
								reaminLength=MQTT_REC_SIZE-uartMqttRx.Poswrite;
								memcpy(uartMqttRx.MQTTRxbuf+uartMqttRx.Poswrite,RECDatatmp ,reaminLength);
								uartMqttRx.Poswrite=0;
								newlength=data_len-reaminLength;
								memcpy(uartMqttRx.MQTTRxbuf, RECDatatmp+reaminLength, newlength);
								uartMqttRx.Poswrite+=newlength;
							}
							else
							{
								memcpy(uartMqttRx.MQTTRxbuf+uartMqttRx.Poswrite,RECDatatmp,data_len);
								uartMqttRx.Poswrite+=data_len;
							}
						
						if(uartMqttRx.Poswrite<uartMqttRx.Posread)//注：不允许出现poswrite重置0后还大于posread,导致出现头尾碰撞,数据错位（出现该情况的可能性：只写不读）
						{
							uartMqttRx.Length=MQTT_REC_SIZE-uartMqttRx.Posread+uartMqttRx.Poswrite;
						}
						else
						{
							uartMqttRx.Length=uartMqttRx.Poswrite-uartMqttRx.Posread;
						}
						
					}
                    break;
                case 1:  // 服务器1 → 存buf1
						if(data_len>HTTP_REC_SIZE)
						{
							return ;
						}
						else
						{
							if(uartHttpRx.Poswrite+ data_len>=HTTP_REC_SIZE)
							{
								
								reaminLength=HTTP_REC_SIZE-uartHttpRx.Poswrite;
								memcpy(uartHttpRx.HTTPRxbuf+uartHttpRx.Poswrite,RECDatatmp ,reaminLength);
								uartHttpRx.Poswrite=0;
								newlength=data_len-reaminLength;
								memcpy(uartHttpRx.HTTPRxbuf, RECDatatmp+reaminLength, newlength);
								uartHttpRx.Poswrite+=newlength;
							}
							else
							{
								memcpy(uartHttpRx.HTTPRxbuf+uartHttpRx.Poswrite,RECDatatmp,data_len);
								uartHttpRx.Poswrite+=data_len;
							}

							if(uartHttpRx.Poswrite<uartHttpRx.Posread)//注：不允许出现poswrite重置0后还大于posread,导致出现头尾碰撞,数据错位（出现该情况的可能性：只写不读）
							{
								uartHttpRx.Length=HTTP_REC_SIZE-uartHttpRx.Posread+uartHttpRx.Poswrite;
							}
							else
							{
								uartHttpRx.Length=uartHttpRx.Poswrite-uartHttpRx.Posread;
							}
							
						}
						break;
				case 2:  // 服务器2 → 存buf2
						if(data_len>TCP_REC_SIZE)
						{
							return ;
						}
						else
						{
							
								memcpy(uartTcpRx.TCPRxbuf+uartTcpRx.Poswrite,RECDatatmp,data_len);
								uartTcpRx.Poswrite+=data_len;
							

							if(uartTcpRx.Poswrite<uartTcpRx.Posread)//注：不允许出现poswrite重置0后还大于posread,导致出现头尾碰撞,数据错位（出现该情况的可能性：只写不读）
							{
								uartTcpRx.Length=TCP_REC_SIZE-uartTcpRx.Posread+uartTcpRx.Poswrite;
							}
							else
							{
								uartTcpRx.Length=uartTcpRx.Poswrite-uartTcpRx.Posread;
							}
							
						}
                    break;
                default: break;
            }
			

			posread+=pstartlen+data_len+2;
			posread %= USART_REC_SIZE;
		return ;
}
void NetCo::ResetNet()
{
	
	if(Upflag==1 &&uartQueue.uart4Gque.count==0 && AtSet_Flag==0) //保证发送最后一帧并成功响应再重启，避免丢失进度100
	{
		
		Uart4Gtimeout=0;//开始计时
		while(UART4G.isSendComplete() == false)	//保证发送最后一帧再重启
		{
			//需要增加计时
			if(Uart4Gtimeout==10)
			{
				
				break ;
			}
			
		}
		Uart4Gtimeout=(-1);
		
				
		uint32_t upgrade_flag[3];
		//可以重启监控了
			upgrade_flag[0] = UPGRADE_FLAG_0;
			upgrade_flag[1] = UPGRADE_FLAG_1;
			upgrade_flag[2] = UPGRADE_FLAG_2;
			 
			write_to_backup_sram(UPGRADE_FLAG,upgrade_flag,3);//写入升级标
		
			uint16_t packNum = ( Binlen%1024 == 0)? Binlen/1024:Binlen/1024+1;
		
			write_to_backup_sram(FILE_LENTH,(uint32_t *)&packNum,1);//写入升级标

		//Set_Reset4G; //硬件复位4G模块   此处复位容易造成串口发完但网络层tcp数据还未发送,INIT处有复位4G

		vTaskDelay(pdMS_TO_TICKS(2000)); // 等待进度100的QoS0报文由4G模块真正发到服务器后再重启
		SoftReset(); //重启
		
	}
	
	
}

void NetCo::CheckRSSI()
{
	if( CheckRSSIFlag==1)
	{
		CheckRSSIFlag=0;
		Net_SET(ATCSQ,strlen((char*)ATCSQ),5);  
	}
}		


void NetCo::custom_tcpdealwithdata()
{
	 uint16_t sendLen = 0;
	
	u8* pEnd = (u8*)memchr(uartTcpRx.TCPRxbuf, 0x0D, uartTcpRx.Length);//找单字符
	if(pEnd==NULL)
	{
		return ;
	}
		
		
	 if (s_tcpDispatch == NULL) return;
	 uint8_t *psend = s_tcpDispatch(uartTcpRx.TCPRxbuf, uartTcpRx.Length, &sendLen);
	 if(sendLen == 0)
	 {
	    sendLen= strlen((const char *)psend);//获取数据段长度
	 }

	if (psend && sendLen > 0 &&sendLen<=1024)
	{
		gNetCo.Net_SET(psend,sendLen,11,2);
		
	}
		uartTcpRx.Posread=0;
		uartTcpRx.Poswrite=0;
		uartTcpRx.Length=0;
		memset(uartTcpRx.TCPRxbuf,0,sizeof(uartTcpRx.TCPRxbuf));
	
}

void NetCo::CustomTcpLinkCtrl ()
{
	if(Netinit==0)//重启置0后需先初始化才能执行TCP连接相关操作
	{
		return ;
	}

	if(find_substring_cyclic(uartTcpRx.TCPRxbuf,uartTcpRx.Posread, "CLOSED",uartTcpRx.Length)!=NULL)//断线重连机制：HZ/ZY统一写入CLOSED
	{
		connectflag=0;
		uartTcpRx.Posread=0;
		uartTcpRx.Poswrite=0;
		uartTcpRx.Length=0;
		memset(uartTcpRx.TCPRxbuf,0,sizeof(uartTcpRx.TCPRxbuf));
	}
	
	if (s_tcpParamsReload) s_tcpParamsReload();   // 发起连接前刷新 TCP 参数（U盘导入即生效）
	if(tcpenable==1 &&  connectflag==0x00 &&TcpconnectTime==0)
	{
		TcpconnectTime+=60;
		connectflag=1;//置位已连接
		u8 TCPCON[50]="";
		if(g4GModel == MODEL_HZ)
		{
			sprintf((char*)TCPCON,"AT+CIPSTART=%d,TCP,%d.%d.%d.%d,%d\r\n",2, tcpconfig[0],tcpconfig[1],tcpconfig[2],tcpconfig[3],tcpport);
		}
		else
		{
			sprintf((char*)TCPCON,"AT+MIPOPEN=%d,\"TCP\",\"%d.%d.%d.%d\",%d\r\n",2, tcpconfig[0],tcpconfig[1],tcpconfig[2],tcpconfig[3],tcpport);
		}
		gNetCo.Net_SET(TCPCON,strlen((char*)TCPCON),3);
		
	}
	
	if(tcpenable==0 && connectflag==0x01)
	{
		connectflag=0;//置位已断开
		if(TCPNetstatus==1)
		{
			if(g4GModel == MODEL_HZ)
			{
				sprintf((char*)OVERTCP,"AT+CIPCLOSE=%d,1\r\n",2);
			}
			else
			{
				sprintf((char*)OVERTCP,"AT+MIPCLOSE=%d\r\n",2);
			}
			gNetCo.Net_SET(OVERTCP,strlen((char*)OVERTCP));	//断开TCP
			TCPNetstatus=0;
		}
		
	}
}


void Net4GTask()
{
	
	
	gNetCo.NetInit();

	process_uart4G_queue(&uartQueue.uart4Gque);
	process_uart_queue(&uartQueue.uart0que);	//串口0打印数据
	gNetCo.AT_Deal();		//AT指令接收处理

	gNetCo.DealwithRecdata();//解析接收数组,将数据存进想要的服务器数组

	gMqttCo.is_mqtt_packet_complete(uartMqttRx.MQTTRxbuf);//检测到是mqtt包 那就收完了再打印
	gMqttCo.Auto_reconnect();	//掉线以及心跳包发送
	gNetCo.Heartbeat_Deal();	//心跳包响应处理
	gHttpCo.HttpUpDeal();		//HTTP升级处理
	gNetCo.ResetNet();	//升级完成重启
	gNetCo.CheckRSSI();//网络信号强度检测
	gNetCo.CustomTcpLinkCtrl();
	gNetCo.custom_tcpdealwithdata();
	if(pollCount>gMqttCo.gPollPara.Poll_interval)
	{
		pollCount=0;

			
		// posread=poswrite;
		// poslength=0;
	
		char ptrtopic[100];
		char *payload=	gMqttCo.generate_poll_response_json();
		if(payload !=NULL)
		{
			memset(ptrtopic,0,sizeof(ptrtopic));
			sprintf(ptrtopic, "/sys/a1xZleLqoYT/%s/thing/event/property/post",Device_Code);	//输入设备唯一码
			gMqttCo.MQTT_Publish(ptrtopic,payload);
		}

		if(gDeviceInfoReportFlag == 0 && gpingflag == 0)
		{
			char DeviceInfoPayload[96]={0};

			if(gNetCo.IMEINUM[0] != '\0' && gNetCo.ICCIDNUM[0] != '\0')
			{
				memset(ptrtopic,0,sizeof(ptrtopic));
				sprintf(ptrtopic, "/sys/a1xZleLqoYT/%s/thing/event/property/post",Device_Code);
				sprintf(DeviceInfoPayload, "{\"params\":{\"imei\":\"%.15s\",\"iccid\":\"%.30s\"}}", gNetCo.IMEINUM, gNetCo.ICCIDNUM);
				if(gMqttCo.MQTT_Publish(ptrtopic,DeviceInfoPayload) == 0)
				{
					gDeviceInfoReportFlag = 1;
				}
			}
		}
		
		
	}

	//MQTT连续2分钟未连接：重启4G并重新初始化；升级中保留断点，初始化完成后由HttpUpDeal续传
	if(MqttConnFailCnt>=120)
	{
		u8 restbuf[]="MQTT断线超时,重启4G模块";
		MqttConnFailCnt=0;
		gNetCo.Queue_Init(&uartQueue);//清空队列
		Uart4Gtimeout=0;
		while(UART4G.isSendComplete() == false)
		{
			if(Uart4Gtimeout==10) break;
		}
		Uart4Gtimeout=(-1);
		UART4G.send((u8*)SETREST,strlen((char*)SETREST));//重启4G
		Printqueue(NULL,restbuf,strlen((char*)restbuf));
		if(Uptry>=1)
		{
			HttpResumeAfterReset=1;
			HttpNeedRelink=0;
			HttpRelinking=0;
		}
		else
		{
			HttpResumeAfterReset=0;
		}
		Set_Reset4G;//硬件复位
		Netinit=0;//重新初始化
		return;
	}

	
}

// 环形缓冲区分段拷贝（全局函数）
void ringBufferCopy(uint8_t* dest, const uint8_t* src, uint32_t len)
{
    if (poswrite + len >= USART_REC_SIZE)
    {
        uint32_t remainLen = USART_REC_SIZE - poswrite;
        memcpy(dest + poswrite, src, remainLen);

        poswrite = 0;
        uint32_t newLen = len - remainLen;
        memcpy(dest, src + remainLen, newLen);
        poswrite += newLen;
    }
    else
    {
        memcpy(dest + poswrite, src, len);
        poswrite += len;
    }

    // 更新有效数据长度
    if (poswrite < posread)
        poslength = USART_REC_SIZE - posread + poswrite;
    else
        poslength = poswrite - posread;
}


extern "C" void ReSetCnt4G(void)
{
	
	  if(ResetCount>=0)//指令超时重发
		{
			ResetCount++;
			if(ResetCount>RESP_TIMEOUT)
			{
				ResetCount=-1;        
			}
		}
		
		if(gpingflag==0)//MQTT心跳计时，论询计时
		{
						PinCount++;
						pollCount++;
		}

		//MQTT未连接连续计时：已连上或4G未初始化完成时不计时并清零，保证连上后重置、重启后重新计时
		if(MQTTNetstatus==1 || Netinit==0)
		{
			MqttConnFailCnt=0;
		}
		else if(MqttConnFailCnt<0xFFFF)
		{
			MqttConnFailCnt++;
		}
		
		if(Uart4Gtimeout>=0)//串口超时发送
		{
						Uart4Gtimeout++;
		}
		
                
		if(UpdateTime>0)//升级超时重发
		{
						UpdateTime++;
		}

		if(TcpconnectTime>0)
		{
			TcpconnectTime--;
		}

		// 升级中连续5分钟未发出type=12数据，认为升级失败并清零Uptry
		if(Uptry>=1)
		{
			if(s_upIdleCnt>0)
			{
				s_upIdleCnt--;
			}
			else
			{
				Uptry=0;
				s_upIdleCnt=300;
			}
		}
		else
		{
			s_upIdleCnt=300;
		}
		
}



