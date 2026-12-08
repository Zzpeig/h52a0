#include "./SYSTEM/SPI/spi.h"
#include "./SYSTEM/delay/delay.h"

/* ============ 诊断快照（只往 RAM 写数，不改变行为，可随时删除）============
   目的：net_reset() 启动期和运行期都会被调用，需确认运行期的调用上下文，
         以判断能否把它内部的 delay_ms(160) 换成阻塞延时。
   读取：J-Link 读 g_netResetSnap —— [0]次数 [1]IPSR [2]PRIMASK [3]BASEPRI
         [4]调度器状态 [5]pxCurrentTCB [6]tick */
#include "FreeRTOS.h"
#include "task.h"

extern void * volatile pxCurrentTCB;
volatile uint32_t g_netResetSnap[8] = {0};
static void NetResetSnap(void)
{
    g_netResetSnap[0]++;
    g_netResetSnap[1] = __get_IPSR();
    g_netResetSnap[2] = __get_PRIMASK();
    g_netResetSnap[3] = __get_BASEPRI();
    g_netResetSnap[4] = (uint32_t)xTaskGetSchedulerState();
    g_netResetSnap[5] = (uint32_t)pxCurrentTCB;
    g_netResetSnap[6] = (uint32_t)xTaskGetTickCount();
}


//	/******w5500引脚定义************
#define WIZ_SCS_RESET_PORT      GPIOG 
#define WIZ_SCS			    GPIO_PIN_11	//  
#define WIZ_RESET_PIN		GPIO_PIN_10


//#define WIZ_INT			  GPIO_PIN_7	//GPIO_Pin_7	// PD7

	



SPI spi2(SPI_2);

 extern "C" {
	void net_port_init(void)
	{
		 
			rcu_periph_clock_enable(RCU_GPIOG);    /*D/C */
			gpio_mode_set(WIZ_SCS_RESET_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, WIZ_SCS|WIZ_RESET_PIN );
			gpio_output_options_set(WIZ_SCS_RESET_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_MAX, WIZ_SCS|WIZ_RESET_PIN); 
		
			spi2.init();
	}

	uint8_t net_read_write( uint8_t tx ,uint8_t *rx)
	{
				spi2.read_write_byte(tx,rx);
	}


	void net_scs_ctrl(uint8_t val)
	{
		if(val == 0)
		{
			gpio_bit_reset(WIZ_SCS_RESET_PORT, WIZ_SCS); 
		}
		else if(val == 1)
		{
			gpio_bit_set(WIZ_SCS_RESET_PORT, WIZ_SCS);
		}
			
		
	}


	void net_reset(void)
	{
		NetResetSnap();          /* 诊断：记录本次调用的上下文（只写内存） */
		gpio_bit_reset(WIZ_SCS_RESET_PORT, WIZ_RESET_PIN);
		delay_us(2);  
		gpio_bit_set(WIZ_SCS_RESET_PORT, WIZ_RESET_PIN);
		delay_ms(160);

		
	}
}