#ifndef CALL_BACK_H
#define CALL_BACK_H
#include "./BSP/Rn8209d/rn8209d.h"
#include "./BSP/PARAFAT/Cparafat.h"
#include "./SYSTEM/uart/uart.h"

#include "allpara.h"
#include "FreeRTOS.h"
#include "task.h"

#include "semphr.h"
#include "event_groups.h"


typedef void (*FunCallBack)(void * buf);

struct UartCallbackData {
    UARTBase* uartInstance; // 指向当前UART实例
    uint8_t* buffer;                 // 数据缓冲区
    uint32_t bufferSize;             // 缓冲区大小
	  volatile uint16_t* bufflenth;
	  EventGroupHandle_t  * pEventGroup;
	  uint32_t EventBit;
	  FunCallBack fun;
};



extern UartCallbackData cmdCallbackData; 
extern UartCallbackData Rs485_1_CallbackData; 
extern UartCallbackData Rs485_2_CallbackData; 
extern UartCallbackData Rs485_3_CallbackData; 
extern UartCallbackData callback4GData; 

void cmdReceiveHandler(void* userData);
void calib1SaveCallback(void *pdat);
void calib2SaveCallback(void *pdat);

extern SemaphoreHandle_t xSemaphore;
extern EventGroupHandle_t xUartEventGroup;





  
 // UART 定义事件位（通常用宏定义）
#define UART_EVENT_BIT_0 (1 << 0)  // 事件0
#define UART_EVENT_BIT_1 (1 << 1)  // 事件1
#define UART_EVENT_BIT_2 (1 << 2)  // 事件2
#define UART_EVENT_BIT_3 (1 << 3)  // 事件3
#define UART_EVENT_BIT_4 (1 << 4)  // 事件4[1363接收事件]
#define UART_EVENT_BIT_5 (1 << 5)  // 事件4[4G模块接收事件]
#define UART_EVENT_BIT_6 (1 << 6)  // RS485_1 京硅空开接收事件



#endif
