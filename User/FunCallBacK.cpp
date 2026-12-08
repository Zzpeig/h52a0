#include "FunCallBack.h"
#include "./BSP/4G/4gNetWork.h"
#include "JinGuiSwitch/JinGuiSwitch.h"

extern uint8_t recvbuf1363[1046];
extern volatile uint16_t recvDatLen;

/* RS485_1 接收缓冲：京硅 0x16 响应帧最长 47 字节，取 RS485_1_RX_BUF_SIZE(64) 留余量。
   仅作 getReceivedData 的 memcpy 中转目标，真正 DMA 缓冲在 gRS485_1(UART<RS485_1_RX_BUF_SIZE>)。 */
uint8_t rs485_1_rxbuf[RS485_1_RX_BUF_SIZE];
/* RS485_1 独立接收长度，避免与 CmdPort 共用 cmdlen 在中断中被抢占改写 */
uint16_t rs485_1_rxlen = 0;

uint8_t cmdbuf[4][20]={0};
uint16_t cmdlen;

uint8_t * Rn8209d::m_cmd_data = &cmdbuf[0][0];



// 信号量句柄
SemaphoreHandle_t xUARTRxSemaphore;

// 事件组句柄
EventGroupHandle_t xUartEventGroup  ;





void showReceive( void *buf)
{
	//printf("%s", (uint8_t *)buf);
}


UartCallbackData cmdCallbackData = {
	 &CmdPort, // 
	 &cmdbuf[0][0],
	 20,
	 &cmdlen,
	 &xUartEventGroup,
	 UART_EVENT_BIT_0,
	 showReceive
};

UartCallbackData Rs485_1_CallbackData = {
	 &gRS485_1, // 
	 &rs485_1_rxbuf[0],
	 RS485_1_RX_BUF_SIZE,
	 &rs485_1_rxlen,
	 &xUartEventGroup,
	 UART_EVENT_BIT_6,
	 (void(*)(void*))JinGuiRecvCallback
};


UartCallbackData Rs485_2_CallbackData = {
	 &gRS485_2, // 
	 recvbuf1363,
	 1046,
	 &recvDatLen,
	 &xUartEventGroup,
	 UART_EVENT_BIT_4,
	 showReceive
};

UartCallbackData Rs485_3_CallbackData = {
	 &gRS485_3, // 
	 &cmdbuf[3][0],
	 20,
	 &cmdlen,
	 NULL,
	 0,
	 showReceive
};


UartCallbackData callback4GData={
	  &UART4G,
	  &Uart4G_Rxbuf[0],
	  2048,
	  &cmdlen,
	 NULL,//&xUartEventGroup,
   0,//UART_EVENT_BIT_5,
	  NULL
};


typedef void (*Cmd1Callback)(void* cmdData);

Cmd1Callback CalibCallbackFun = NULL;
void* CmdData;

void cmdReceiveHandler(void* userData) {
    if (userData == NULL) {
        return; // 无效参数处理
    }

		 BaseType_t xHigherPriorityTaskWoken = pdFALSE;
     
    UartCallbackData* callbackData = static_cast<UartCallbackData*>(userData);

    // 验证UART实例有效性
    if (callbackData->uartInstance == NULL || callbackData->buffer == NULL) {
        return;
    }

    // 调用UART实例的getReceivedData获取数据到缓冲区
		
	
    uint16_t actualLength = callbackData->uartInstance->getReceivedData(
        callbackData->buffer, 
        callbackData->bufferSize
    );
         *callbackData->bufflenth=actualLength;
		  // 发送信号量通知任务数据已接收
     // xSemaphoreGiveFromISR(xUARTRxSemaphore, &xHigherPriorityTaskWoken);
      // 如果需要，进行任务切换
     // portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
		
		 if(callbackData->fun != NULL )
		 {
			    callbackData->fun( callbackData->buffer );
		 }
		
		
		 if(callbackData->pEventGroup !=NULL){
			 xEventGroupSetBitsFromISR( * callbackData->pEventGroup, callbackData->EventBit,&xHigherPriorityTaskWoken );
			 portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
		 }
}

//-------------------------以上为调试接口接口处理--------------------------------------------------

void calib1SaveCallback(void *pdat)
{
	  rn8209_calib_param_t * paradata = ( rn8209_calib_param_t * )pdat;
	
	  float k=0;
	  uint32_t zero = 0;
	  uint8_t result = 0;
	  result=parafat.getPara(K_I1_A,& k);
	  if(( k!=paradata->kia )  && (result == GET_PARA_OK))
	  parafat.setPara(K_I1_A,*(uint32_t *)&paradata->kia);
		
		result=parafat.getPara(ZERO_I1_A,& zero);
		if((zero != paradata->ia_zero) && (result == GET_PARA_OK))
	  parafat.setPara(ZERO_I1_A,paradata->ia_zero);
		
		
		result=parafat.getPara(K_I1_NA,& k);
	  if(( k!=paradata->kina )  && (result == GET_PARA_OK))
	  parafat.setPara(K_I1_NA,*(uint32_t *)&paradata->kina);
		
		result=parafat.getPara(ZERO_I1_NA,& zero);
		if((zero != paradata->ina_zero) && (result == GET_PARA_OK))
	  parafat.setPara(ZERO_I1_NA,paradata->ina_zero);
		
		
		
		result=parafat.getPara(K_I1_B,& k);
	  if(( k!=paradata->kib )  && (result == GET_PARA_OK))
	  parafat.setPara(K_I1_B,*(uint32_t *)&paradata->kib);
		
		result=parafat.getPara(ZERO_I1_B,& zero);
		if((zero != paradata->ib_zero) && (result == GET_PARA_OK))
	  parafat.setPara(ZERO_I1_B,paradata->ib_zero);
		
		result=parafat.getPara(K_I1_NB,& k);
	  if(( k!=paradata->kinb )  && (result == GET_PARA_OK))
	  parafat.setPara(K_I1_NB,*(uint32_t *)&paradata->kinb);
		
		result=parafat.getPara(ZERO_I1_NB,& zero);
		if((zero != paradata->inb_zero) && (result == GET_PARA_OK))
	  parafat.setPara(ZERO_I1_NB,paradata->inb_zero);
		
		
		
		
		
		
		
		result=parafat.getPara(K_U1,& k);
		if((k!= paradata->ku) && (result == GET_PARA_OK))
		parafat.setPara(K_U1,*(uint32_t *)&paradata->ku);
		
		result=parafat.getPara(ZERO_U1,& zero);
		if((zero!= paradata->u_zero) && (result == GET_PARA_OK))
 	  parafat.setPara(ZERO_U1,paradata->u_zero);
	
	//硬件DC offset偏置
		result=parafat.getPara(DC_OFFSET_1_A,& zero);
		if((zero != (uint32_t)paradata->dc_offset_a) && (result == GET_PARA_OK))
		parafat.setPara(DC_OFFSET_1_A,(uint32_t)paradata->dc_offset_a);
		
		result=parafat.getPara(DC_OFFSET_1_B,& zero);
		if((zero != (uint32_t)paradata->dc_offset_b) && (result == GET_PARA_OK))
		parafat.setPara(DC_OFFSET_1_B,(uint32_t)paradata->dc_offset_b);
		
	result=parafat.getPara(DC_OFFSET_1_U,& zero);
	if((zero != (uint32_t)paradata->dc_offset_u) && (result == GET_PARA_OK))
  parafat.setPara(DC_OFFSET_1_U,(uint32_t)paradata->dc_offset_u);

	//有效值Offset硬件补偿（IARMSOS/IBRMSOS）
	if(parafat.getPara(RMSOS_I1_A,& zero)==GET_PARA_OK && (zero != (uint32_t)(uint16_t)paradata->ia_rmsos))
		parafat.setPara(RMSOS_I1_A,(uint32_t)(uint16_t)paradata->ia_rmsos);

	if(parafat.getPara(RMSOS_I1_B,& zero)==GET_PARA_OK && (zero != (uint32_t)(uint16_t)paradata->ib_rmsos))
		parafat.setPara(RMSOS_I1_B,(uint32_t)(uint16_t)paradata->ib_rmsos);

}

void calib2SaveCallback(void *pdat)
{
	   rn8209_calib_param_t * paradata = ( rn8209_calib_param_t * )pdat;
	
	  float k=0;
	  uint32_t zero = 0;
	  uint8_t result = 0;
	  result = parafat.getPara(K_I2_A,& k);//从Flash获取校准值
	  if(( k!=paradata->kia ) && (result == GET_PARA_OK))//若Flash中的记录与当前值不一致（从Flash中有效读取）
	  parafat.setPara(K_I2_A,*(uint32_t *)&paradata->kia);//写入Flash
		
		result=parafat.getPara(ZERO_I2_A,& zero);
		if((zero != paradata->ia_zero) && (result == GET_PARA_OK))
	  parafat.setPara(ZERO_I2_A,paradata->ia_zero);
		
		result=parafat.getPara(K_I2_NA,& k);
	  if(( k!=paradata->kina )  && (result == GET_PARA_OK))
	  parafat.setPara(K_I2_NA,*(uint32_t *)&paradata->kina);
		
		result=parafat.getPara(ZERO_I2_NA,& zero);
		if((zero != paradata->ina_zero) && (result == GET_PARA_OK))
	  parafat.setPara(ZERO_I2_NA,paradata->ina_zero);
		
		
		result=parafat.getPara(K_I2_B,& k);
	  if(( k!=paradata->kib )  && (result == GET_PARA_OK))
	  parafat.setPara(K_I2_B,*(uint32_t *)&paradata->kib);
		
		result=parafat.getPara(ZERO_I2_B,& zero);
		if((zero != paradata->ib_zero) && (result == GET_PARA_OK))
	  parafat.setPara(ZERO_I2_B,paradata->ib_zero);
		
		result=parafat.getPara(K_I2_NB,& k);
	  if(( k!=paradata->kinb )  && (result == GET_PARA_OK))
	  parafat.setPara(K_I2_NB,*(uint32_t *)&paradata->kinb);
		
		result=parafat.getPara(ZERO_I2_NB,& zero);
		if((zero != paradata->inb_zero) && (result == GET_PARA_OK))
	  parafat.setPara(ZERO_I2_NB,paradata->inb_zero);
		
		
		
		result=parafat.getPara(K_U2,& k);
		if((k!= paradata->ku) && (result == GET_PARA_OK))
		parafat.setPara(K_U2,*(uint32_t *)&paradata->ku);
		
		result=parafat.getPara(ZERO_U2,& zero);
		if((zero!= paradata->u_zero) && (result == GET_PARA_OK))
 	  parafat.setPara(ZERO_U2,paradata->u_zero);
	
	//硬件DC offset偏置
		result=parafat.getPara(DC_OFFSET_2_A,& zero);
		if((zero != (uint32_t)paradata->dc_offset_a) && (result == GET_PARA_OK))
		parafat.setPara(DC_OFFSET_2_A,(uint32_t)paradata->dc_offset_a);
		
		result=parafat.getPara(DC_OFFSET_2_B,& zero);
		if((zero != (uint32_t)paradata->dc_offset_b) && (result == GET_PARA_OK))
		parafat.setPara(DC_OFFSET_2_B,(uint32_t)paradata->dc_offset_b);
		
	result=parafat.getPara(DC_OFFSET_2_U,& zero);
	if((zero != (uint32_t)paradata->dc_offset_u) && (result == GET_PARA_OK))
		parafat.setPara(DC_OFFSET_2_U,(uint32_t)paradata->dc_offset_u);

	//有效值Offset硬件补偿（IARMSOS/IBRMSOS）
	if(parafat.getPara(RMSOS_I2_A,& zero)==GET_PARA_OK && (zero != (uint32_t)(uint16_t)paradata->ia_rmsos))
		parafat.setPara(RMSOS_I2_A,(uint32_t)(uint16_t)paradata->ia_rmsos);

	if(parafat.getPara(RMSOS_I2_B,& zero)==GET_PARA_OK && (zero != (uint32_t)(uint16_t)paradata->ib_rmsos))
		parafat.setPara(RMSOS_I2_B,(uint32_t)(uint16_t)paradata->ib_rmsos);
}




//-------------------------------校准回调函数------------------------------------------------------

//void canRecvCallBack(void *)
//{
//	  BaseType_t xHigherPriorityTaskWoken = pdFALSE;
//	
//		 xEventGroupSetBitsFromISR( xCanEventGroup, CAN_EVENT_BIT_0,&xHigherPriorityTaskWoken );
//	
//	   portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
//	
//}




