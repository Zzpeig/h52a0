/************************************************
 WKS GD32F470ZIT6核心板
 FreeRTOS移植实验
************************************************/
//#include "./SYSTEM/sys/sys.h"


#include "./SYSTEM/can/can.h"
#include "./SYSTEM/ADC/ADC.h"
#include "./SYSTEM/gpio/gpio.h"


#include "freertos_demo.h"

#include "./BSP/OLED/oled.h"
#include "./BSP/NET/network.h"
#include "./BSP/TIMER/timer.h"


#include <string.h>







#include  "InitAllFunAndPara.h"
#include "./SYSTEM/delay/delay.h"
#include "./SYSTEM/uart/uart.h"
#include "FunCallBack.h"

extern "C" {
#include "drv_usb_hw.h"
#include "drv_usb_core.h"
#include "usbh_usr.h"
#include "usbh_msc_core.h"
}

usbh_host usb_host_msc;
usb_core_driver usbh_core;

      //实例化一个对象










ADC ad0;
GPIO io_port;






network gnet;



uint32_t PbEnPara = 0;
uint32_t PbSetDelay = 0;
uint32_t PbSetThd = 0;

volatile uint8_t g_usb_export_type = 0;       // 默认导出告警记录

// U盘导出进度
volatile uint8_t  g_export_in_progress = 0;
volatile uint32_t g_export_cur = 0;
volatile uint32_t g_export_total = 0;

// U盘是否含有 peak.bin（USB 挂载成功后由 usbh_usr.c 置位）
volatile uint8_t  g_peak_bin_present = 0;

// U盘是否已挂载（f_mount 成功后由 usbh_usr.c 置位，拔出/断开清零；菜单据此决定是否允许进入 U盘操作）
volatile uint8_t  g_usb_mounted = 0;

// U盘导出因底层不可恢复而需用户重新插拔（ExportRemountFatFS 失败时置位，重插清零）
volatile uint8_t  g_usb_need_replug = 0;

// U盘导出触发请求（菜单设置，USB任务消费）
volatile uint8_t  g_usb_export_trigger = 0;

// Parafat Flash 导出统计（有效/无效记录数）
volatile uint32_t g_pf_export_valid   = 0;
volatile uint32_t g_pf_export_invalid = 0;

// Parafat参数U盘文件检测标志（由 USB 挂载成功后置位）
volatile uint8_t  g_parafat_bin_present = 0;

// PDU（配电单元）参数：U盘 pdu.bin 检测标志 + 导入状态机
volatile uint8_t  g_pdu_bin_present     = 0;
volatile uint8_t  g_pdu_import_state    = 0;
volatile uint8_t  g_pdu_import_failcode = 0;
volatile uint32_t g_pdu_import_progress = 0;
volatile uint32_t g_pdu_import_total    = 0;
volatile uint32_t g_pdu_import_valid    = 0;





extern "C" {
#include "gd32f4xx_fwdgt.h"
#include "gd32f4xx_dbg.h"
#include "gd32f4xx_rcu.h"
void fault_check_boot_reset(void);      /* 定义于 gd32f4xx_it.cpp（N27）? */
}

/* ==================== N27：独立看门狗（FWDGT）====================
   目的：抓住 HardFault 兜不住的那一类故障 ? —— 硬死循环 / 任务卡死 / 死锁
        （例如历史上"进入密码页卡死"? ? 以前只能靠断电恢复 ?，现在 4 s 自动复位 ?）
   选型：FWDGT（IRC32K 独立时钟 ? ? 主时钟故障也能复位 ?；WWDGT 依赖 APB1 ? 不用）
   超时：PSC=DIV64 × RLD=2000 ÷ 32000 = 4.0 s ?
        （先放宽到 4 s ?：本工程尚未逐个审计"长阻塞路径"?；
          待 Flash 擦写/USB 升级等路径补完喂狗后，可收紧到 2 s ?）
   ? DBG_FWDGT_HOLD：核心被 J-Link halt 时【冻结】看门狗 ???
        —— 否则我们每次 halt/单步 都会被狗咬复位 ?，调试寸步难行 ?
   选项位已实测：FMC_OBCTL0=0x2FFFAAED ? bit5 NWDG_HW=1 = 【软件模式】?
        ? 上电/复位后狗是【关闭】的 ? ? BOOT 无需喂狗 ?（且进 BOOT 走 SoftReset 复位 ?）
   ?? FWDGT 一旦使能【软件关不掉】?（只能靠复位 ?）? 升级/长阻塞路径必须喂狗 ? */
static void wdt_init(void)
{
    dbg_periph_enable(DBG_FWDGT_HOLD);          /* ? 调试冻结（必须先设 ?）*/
    rcu_osci_on(RCU_IRC32K);                    /* FWDGT 时钟源（保险 ?）*/
    (void)rcu_osci_stab_wait(RCU_IRC32K);
    fwdgt_write_enable();
    (void)fwdgt_config(2000u, FWDGT_PSC_DIV64); /* 64 × 2000 / 32000 = 4.0 s ? */
    fwdgt_counter_reload();
    fwdgt_enable();                             /* ? 使能（不可逆 ?）*/
}

int main(void)
{   
	  nvic_vector_table_set(NVIC_VECTTAB_FLASH, 0x00004000);
	 // fmc_wscnt_set(WS_WSCNT_2);
    delay_init(240);          //延时初始化
	  nvic_priority_group_set(NVIC_PRIGROUP_PRE4_SUB0);//设置中断分组
	  CmdPort.init(9600);    //调试接口配置
	  CmdPort.initInterrupt(6);//将串0串断配置为大于 configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY
	  CmdPort.setReceiveCallback(cmdReceiveHandler, &cmdCallbackData);//调试接口接收中断回调函数
  	CmdPort.SetSendInterrupt();
	  nvic_irq_enable(USART0_IRQn, 6, 0);
	  oled.init();
	  ad0.init();
	  io_port.init();
	  /* ? N27：看门狗复位补判（必须在很靠前处 ?；此时 LED 已可用 ? 便于"熔断红灯常亮"?）*/
	  fault_check_boot_reset();
	  InitALLPara();
   // 120MHz 时钟下，真正 500ms 定时中断
  timer6_int_init(49999, 1199);

    usb_gpio_config();
    usb_rcu_config();
    usb_timer_init();
    usb_vbus_config();
    usbh_class_register(&usb_host_msc, &usbh_msc);
    usbh_init(&usb_host_msc, &usbh_core,
#ifdef USE_USB_FS
              USB_CORE_ENUM_FS,
#elif defined(USE_USB_HS)
              USB_CORE_ENUM_HS,
#endif
              &usr_cb);
    usb_intr_config();
	
    wdt_init();                         /* ? N27：使能独立看门狗（4 s）? */
   freertos_demo();                    //运行FreeRTOS例程 

	
	  	
}







