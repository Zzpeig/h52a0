#ifndef GD32F470_UART_H
#define GD32F470_UART_H

#include "gd32f4xx.h"

// 定义接收缓冲区大小
#define DEFAULT_RECEIVE_BUFFER_SIZE 1024
#define TRANSMIT_MAX_SIZE 1024

/* RS485_1（京硅智能空开）专用接收缓冲尺寸。
   京硅 0x16 响应帧最长 47 字节，取 64 留余量；
   同时约束 uart2 别名(DMA 内部缓冲)、rs485_1_rxbuf 中转数组、及任务侧 s_rxFrame 解析缓冲。 */
#define RS485_1_RX_BUF_SIZE 64

/* RS485_2（ch_UART：1363 与"串口升级"共用）专用接收缓冲尺寸。
   ！硬约束：必须 ≥ 串口升级数据帧长度 1045 字节
   （UpgradeCode::UpDateFlash 里 CheckCrc16(&pdat[19],1024,&pdat[1043])，帧长固定 1045）。
   原因：RX DMA 为非循环模式(number=BUFFER_SIZE)，一旦收满 BUFFER_SIZE 就传完停机，
   且 IDLE 中断只上报 BUFFER_SIZE 字节 —— 缓冲小于帧长时，长帧只有头部被搬进上层缓冲、
   其余字节当场丢失（残留/0x00），上层 CRC 永远不过，表现为"升级卡在某个百分比、
   PackNum 停在 1、upDataErrCount 停在 0"。2048 与 uart3(UART4G) 共用同一模板实例，
   不额外增加 Flash；仅本实例多占 1.75KB RAM。 */
#define RS485_2_RX_BUF_SIZE 2048



// 串口端口枚举
typedef enum {
    UART_0,
    UART_1,
    UART_2,
    UART_3,
    UART_4,
    UART_5,
    UART_MAX
} UART_Port;

// 数据位枚举
typedef enum {
    DATA_BITS_8,
    DATA_BITS_9
} DataBits;

// 停止位枚举
typedef enum {
    STOP_BITS_1,
    STOP_BITS_0_5,
    STOP_BITS_2,
    STOP_BITS_1_5
} StopBits;

// 校验位枚举
typedef enum {
    PARITY_NONE,
    PARITY_ODD,
    PARITY_EVEN
} Parity;

// 流控制枚举
typedef enum {
    FLOW_CONTROL_NONE,
    FLOW_CONTROL_RTS,
    FLOW_CONTROL_CTS,
    FLOW_CONTROL_RTS_CTS
} FlowControl;

// 回调函数类型定义
typedef void (*ReceiveCallback)(void* userData);
typedef void (*TransmitCompleteCallback)(void* userData);  // 新增发送完成回调
  typedef void (*CopyCallback)(uint8_t* dest, const uint8_t* src, uint32_t len);


// ###########################
// 1. 创建一个通用串口基类
// ###########################
class UARTBase {
public:
    virtual ~UARTBase() {};
    // 这里可以放你需要用到的串口公共接口（根据你的实际需要加）
    // virtual void send(const uint8_t* data, uint32_t len) = 0;
    virtual uint16_t getReceivedLength(){};
    virtual	uint16_t getReceivedData(uint8_t* buffer, uint32_t bufferSize){};
};




// 模板类，缓冲区大小通过模板参数指定
template <uint32_t BUFFER_SIZE = DEFAULT_RECEIVE_BUFFER_SIZE>
class UART : public UARTBase
{
public:
    // 构造函数和析构函数
    UART(UART_Port port);
    ~UART();
    
    // 初始化串口
    bool init(uint32_t baudrate, 
			       uint8_t UseDma = 1,
             DataBits databits = DATA_BITS_8, 
             StopBits stopbits = STOP_BITS_1, 
             Parity parity = PARITY_NONE, 
             FlowControl flowcontrol = FLOW_CONTROL_NONE);
    
    // 发送数据
    bool send(const uint8_t* data, uint32_t length);
    
    // 检查发送是否完成
    bool isSendComplete() const;
    
    // 获取接收到的数据（覆盖基类虚函数）
    virtual uint16_t getReceivedData(uint8_t* buffer, uint32_t bufferSize);
    
    // 清除接收缓冲区
    void clearReceiveBuffer();
    
    // 设置RS485控制引脚
    void setRs485ControlPins(uint32_t gpio_periph, uint32_t tx_en_pin);
    
    // 使能RS485发送模式
    void rs485EnableTransmit();
    
    // 使能RS485接收模式
    void rs485EnableReceive();
    
    // 设置接收回调函数
    void setReceiveCallback(ReceiveCallback callback, void* userData = 0);
    
		// 设置发送中断回调函数
		void setSendCallback(TransmitCompleteCallback callback ,void* userData = 0 );
    // 中断处理函数
    void handleInterrupt();
		
		
		//void copyToRingBuffer(uint8_t* destBuffer, const uint8_t* srcBuffer, uint32_t copyLen);
		//获取接收长度
		bool getReceiveLenth( uint16_t * length);
		
		 // 初始化中断
    void initInterrupt(uint8_t prio=6);
	
    
    // 静态实例数组，用于中断处理
    static UART* s_instances[UART_MAX];
		
		void setCopyCallback(void (*callback)(uint8_t*, const uint8_t*, uint32_t));
		
		bool SetSendInterrupt(void);
		
	//  static void receiveHandler(void* userData);
    
private:
    // 初始化GPIO
    void initGPIO();
    
    // 初始化DMA
    void initDMA();
    
   
    
    // 串口端口
    UART_Port m_port;
    
    // 波特率
    uint32_t m_baudrate;
    
    // USART外设基地址
    uint32_t m_usart;
    
    // DMA相关参数
    uint32_t m_dmaPeriph;
    dma_channel_enum m_txDmaChannel;
    dma_channel_enum m_rxDmaChannel;
		dma_subperipheral_enum m_txSub_periph;
		dma_subperipheral_enum m_rxSub_periph;
    
    // RS485控制引脚
    uint32_t m_rs485Gpio;
    uint32_t m_rs485TxEnPin;
    
    // 接收缓冲区和相关变量（缓冲区DMA写入，不标volatile；长度/完成标志ISR修改，必须volatile）
    uint8_t m_receiveBuffer[BUFFER_SIZE];
    volatile uint32_t m_receiveLength;
    volatile bool m_receiveComplete;
		
		// 发送相关状态
    volatile bool m_transmitComplete;  // 新增发送完成标志
    
    // 回调函数和用户数据
    ReceiveCallback m_receiveCallback;
		TransmitCompleteCallback m_transmitCompleteCallback;  // 新增发送完成回调
		CopyCallback             m_copyCallback;
		 
    void* m_receiveUserData;
	  void* m_transmitUserData;  // 新增发送回调用户数据

};







 





template <uint32_t BUFFER_SIZE>
UART<BUFFER_SIZE>* UART<BUFFER_SIZE>::s_instances[UART_MAX] = {0};


//显式实例化模板类,定义不同接缓冲区大小的串口类
template class UART<256>;
template class UART<RS485_1_RX_BUF_SIZE>;   /* gRS485_1 京硅空开，缓冲见 RS485_1_RX_BUF_SIZE */
template class UART<2048>;

//定义类别名,该别名绑定串口中断
typedef  UART<256>  uart0;  //绑定串口中断0
typedef  UART<RS485_2_RX_BUF_SIZE>  uart1;  //绑定串口中断1（RS485_2/升级口，缓冲见 RS485_2_RX_BUF_SIZE）
typedef  UART<RS485_1_RX_BUF_SIZE>  uart2;  //绑定串口中断2（京硅空开，缓冲见 RS485_1_RX_BUF_SIZE）
typedef  UART<2048>  uart3;  //绑定串口中断3
typedef  UART<256>  uart4;  //绑定串口中断4
typedef  UART<256>  uart5;  //绑定串口中断5

extern uart5  gRS485_3;
extern uart1  gRS485_2;
extern uart2  gRS485_1;
extern uart0   CmdPort;

// void receiveHandler(void* userData);
#endif // UART_H

