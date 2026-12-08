/*!
    \file    gd32f4xx_it.c
    \brief   interrupt service routines

    \version 2023-06-25, V3.1.0, firmware for GD32F4xx
*/

/*
    Copyright (c) 2023, GigaDevice Semiconductor Inc.

    Redistribution and use in source and binary forms, with or without modification,
are permitted provided that the following conditions are met:

    1. Redistributions of source code must retain the above copyright notice, this
       list of conditions and the following disclaimer.
    2. Redistributions in binary form must reproduce the above copyright notice,
       this list of conditions and the following disclaimer in the documentation
       and/or other materials provided with the distribution.
    3. Neither the name of the copyright holder nor the names of its contributors
       may be used to endorse or promote products derived from this software without
       specific prior written permission.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT,
INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY
OF SUCH DAMAGE.
*/

#include "gd32f4xx_it.h"
#include "./SYSTEM/sys/sys.h"
#include "./SYSTEM/uart/uart.h"
extern "C" {
#include "usbh_core.h"
#include "drv_usbh_int.h"
}

extern "C" {


extern usb_core_driver usbh_core;
void usb_timer_irq(void);


/*!
    \brief    this function handles NMI exception
    \param[in]  none
    \param[out] none
    \retval     none
*/




void NMI_Handler(void)
{
}

/*!
    \brief    this function handles HardFault exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
#include "./BSP/BACKUP_SRAM/backupsram.h"   /* write/read_to_backup_sram ? */
#include "./BSP/LED/led.h"                    /* led.led_on(RED_LED) ? */
/* ?? 复位**不用** `SoftReset()` ? —— 它是 extern "C" 定义、在 C++ 里会名字不匹配（L6218E ?）；
   此处直接用**等价的 CMSIS 序列** ?（与 UpgradeCode.cpp:292 的 SoftReset() 完全一致 ?）：
     __set_FAULTMASK(1)  ? 屏蔽（可配置）异常，保证复位过程不被再次打断 ?
     NVIC_SystemReset()  ? 系统复位 ? */

/* ==================== N24：异常兜底（存现场 + 红灯指示 + 自动复位）====================
   背景：原先 HardFault/MemManage/BusFault/UsageFault 都是 `while(1)` 死循环 ?
         ? 现场表现是"死机、必须断电"，且无法取证 ?（现场最不友好的故障形态）。
   现在：① 异常现场存入 **Backup SRAM**（复位后仍在 ?；**无需改 scatter** ?）
         ② RED 灯快闪（闪几下 = 本次"连续崩溃"序号 ?）
         ③ `SoftReset()` 自动复位 ?（在异常里调用是安全的 ?：它先 __set_FAULTMASK(1) ?）
         ④ **防"重启死循环"**：连续崩溃 ≥ 4 次 ? 不再复位 ?，红灯常亮 + 死循环（等人介入 ?）
   ?? 取异常帧**不用汇编** ?：用 CMSIS 的 __get_MSP()/__get_PSP() 把**两处候选帧都存下来**
      （分析时挑"PC 落在合理区间"的那一份即可 ? —— 现场取证足够 ?，
       同时避开 ARMCC `__asm` 函数在 C++ 里的链接名风险 ?）。
   ?? **slot 分配**：0~3 = 升级流程专用（勿动 ?）；本模块用 **16~30** ?（BKP SRAM 4KB = 1024 字 ?）。
   ?? 本文件是 UTF-8 / GBK 皆可（只写中文**注释**、不写中文字符串字面量 ?）。 */
#define FAULT_MAGIC        0x4641554Cu   /* 'FAUL' ? 有记录标志 */
#define FAULT_HALT_CNT     4u            /* 连续崩溃达到此数 ? 停止自动复位 ? */
#define FAULT_HEALTHY_S    30u           /* 应用正常运行满 60 s ? 视为健康（见 vStackMonitor_Task ?）*/

#define BKP_SLOT_FAULT_MAGIC   16u       /* 记录起点 ?（下面 15 个字连续占用 16~30 ?）*/
#define BKP_SLOT_FAULT_CNT     17u
#define BKP_SLOT_FAULT_KIND    18u       /* 1=Hard 2=MemManage 3=Bus 4=Usage */
#define BKP_SLOT_FAULT_MSP     19u
#define BKP_SLOT_FAULT_PSP     20u
#define BKP_SLOT_FAULT_M_PC    21u
#define BKP_SLOT_FAULT_M_LR    22u
#define BKP_SLOT_FAULT_M_PSR   23u
#define BKP_SLOT_FAULT_P_PC    24u
#define BKP_SLOT_FAULT_P_LR    25u
#define BKP_SLOT_FAULT_P_PSR   26u
#define BKP_SLOT_FAULT_CFSR    27u
#define BKP_SLOT_FAULT_HFSR    28u
#define BKP_SLOT_FAULT_MMFAR   29u
#define BKP_SLOT_FAULT_BFAR    30u
#define BKP_SLOT_FAULT_WORDS   15u
/* N28：卡死任务位图（由 freertos_demo.cpp 的 WdgFeedTask 写入 ?；复位后仍可读 ?）
   位含义见 freertos_demo.cpp 的 HB_xxx（bit0=keyScan / bit1=getAd / bit2=Screen /
   bit3=Can / bit4=RS485_4G / bit5=LAN / bit6=USB / bit7=Batt /
   bit8=RS485 / bit9=caliabRn8209 / bit10=JinGui ?；0xFFFF=喂狗任务自身被饿死 ?）*/
#define BKP_SLOT_HB_FAULT      31u       /* 本记录占用字数（供 fault_dump_get ?）*/

static uint32_t fault_rd(uint32_t slot)
{
    uint32_t v = 0;
    read_from_backup_sram(slot, &v, 1);
    return v;
}

/* 红灯快闪 n 次（纯忙等：不依赖 SysTick / RTOS ? 异常上下文安全 ?）*/
static void fault_blink(uint32_t n)
{
    uint32_t k, i;
    for (k = 0; k < n; k++) {
        led.led_on(RED_LED);
        for (i = 0; i < 2000000u; i++) { }
        led.led_off(RED_LED);
        for (i = 0; i < 2000000u; i++) { }
        fwdgt_counter_reload();      /* ? N27：每闪一次喂一次狗 ?（忙等约 1 s ?）*/
    }
}

/* 异常公共处理：kind ? 1=HardFault / 2=MemManage / 3=BusFault / 4=UsageFault */
/* ? N27：熔断停机（红灯常亮 + 死循环）—— 必须【持续喂狗】?
   原因：熔断态本身是个 while(1) 死循环 ?，而看门狗 4 s 后会把设备复位 ?
        ? 又退化成"崩溃→复位→崩溃"的【重启死循环】???（熔断保护就白做了 ?）
   ?? 用"函数封装"而非直接写 while(1) ?：调用点在编译器看来"可能返回"?
      ? 不产生"无法到达的代码"告警 ?（ARMCC warning #111-D ?） */
static void fault_halt_forever(void)
{
    led.led_on(RED_LED);
    while (1) {
        fwdgt_counter_reload();          /* ? 持续喂狗 ? 熔断态保持不变 ? */
    }
}

/* ? N27：看门狗复位 ? 记为一次"卡死型崩溃"（与 HardFault 同等待遇 ?）
   · 看门狗复位【不经过】异常向量 ? ? 必须在启动时补判一次 ?
   · 必须在 main() 很靠前处调用（早于任何复位标志清除 ?）
   · 记录 kind = 5（看门狗 ?）；看门狗复位【没有异常帧】?
     ? MSP/PSP/PC/CFSR 一律填 0 ?（不做伪现场 ?，与 HardFault 的现场可区分 ?）
   · 判据与 fault_common() 完全一致 ?：
       人工复位(POR/EPR) ? 只把计数归零 ?
       软件复位(SWRST = 我们的自动复位) ? 不动计数 ?（否则熔断会被自己解除 ?）
       看门狗复位 ? 计数 +1 ? ? 达到 4 次即熔断 ? */
extern "C" void fault_check_boot_reset(void)
{
    uint8_t  wdg = 0;
    uint8_t  manual = 0;
    uint8_t  i;
    uint32_t cnt;
    uint32_t rec[BKP_SLOT_FAULT_WORDS];
    uint32_t zero = 0;

    if (rcu_flag_get(RCU_FLAG_FWDGTRST) == SET) wdg = 1u;      /* 独立看门狗 ? */
    if (rcu_flag_get(RCU_FLAG_WWDGTRST) == SET) wdg = 1u;      /* 窗口看门狗 ? */
    if (rcu_flag_get(RCU_FLAG_PORRST)   == SET) manual = 1u;   /* 人工上电 ? */
    if (rcu_flag_get(RCU_FLAG_EPRST)    == SET) manual = 1u;   /* 复位键 ? */
    rcu_all_reset_flag_clear();                                /* ? 读后立刻清 ? */

    if (manual != 0u) {                                        /* 人工复位 ? 计数归零 ? */
        backup_sram_init();
        write_to_backup_sram(BKP_SLOT_FAULT_CNT, &zero, 1u);
        return;
    }
    if (wdg == 0u) {                                           /* 普通上电/软复位 ? 不管 ? */
        return;
    }

    cnt = fault_rd(BKP_SLOT_FAULT_CNT);
    if (cnt > 100u) {                                          /* 钳位（BKP 上电随机值 ?）*/
        cnt = 0u;
    }
    cnt++;

    for (i = 0u; i < BKP_SLOT_FAULT_WORDS; i++) {
        rec[i] = 0u;
    }
    rec[0] = FAULT_MAGIC;
    rec[1] = cnt;
    rec[2] = 5u;                                               /* kind = 5 = 看门狗 ? */
    /* ? N28：把"卡死任务位图"存进 MMFAR 字段 ?（看门狗复位没有异常帧 ? 该字段空闲 ?）
       —— 这样【只读一次记录】就能看出是哪个任务卡死 ?（0 = 非任务心跳类卡死 ?）*/
    rec[13] = fault_rd(BKP_SLOT_HB_FAULT);

    backup_sram_init();
    write_to_backup_sram(BKP_SLOT_FAULT_MAGIC, rec, BKP_SLOT_FAULT_WORDS);

    fwdgt_counter_reload();                                    /* ? 闪灯是忙等 ? 先喂狗 ? */
    fault_blink(cnt);                                          /* 闪 cnt 次 = 第几次卡死 ? */

    if (cnt >= FAULT_HALT_CNT) {
        fault_halt_forever();                                  /* ? 熔断（红灯常亮 + 喂狗 ?）*/
    }
    __set_FAULTMASK(1);
    NVIC_SystemReset();                                        /* 与 HardFault 一致 ? 自动复位 ? */
    while (1) { }
}

/* 异常公共处理：kind ? 1=HardFault / 2=MemManage / 3=BusFault / 4=UsageFault */
static void fault_common(uint32_t kind)
{
    uint32_t msp = (uint32_t)__get_MSP();
    uint32_t psp = (uint32_t)__get_PSP();
    const uint32_t *fm = (const uint32_t *)msp;    /* MSP 候选帧 ? */
    const uint32_t *fp = (const uint32_t *)psp;    /* PSP 候选帧 ? */
    uint32_t rec[BKP_SLOT_FAULT_WORDS];
    uint32_t cnt;

    /* ?? N24 补充（关键）：用【复位来源】识别"人工重新上电" ? 清零熔断计数 ?
       ─────────────────────────────────────────────────────────────────────────
       问题：熔断计数存在 **Backup SRAM**（VBAT 域）? ? 若板上装了纽扣电池，
             一旦熔断，**连断电都清不掉** ? ? 只能抠电池或 J-Link 清记录 ?（不可接受 ?）。
       正解：`RCU_RSTSCK` 属 **VDD 域** ? ? **不受 VBAT 电池影响** ???
             · 上电复位(PORRSTF) / 复位键(EPRSTF) = **人工干预** ? **清零熔断计数** ?
               ? **断电重新上电即可恢复** ?（有电池也一样 ?）
             · 软件复位(SWRSTF = 我们的自动复位 ?) ? **保留计数** ?（熔断保护才有意义 ?）
       ?? 读后**必须立刻清标志** ? —— 否则复位来源会**累积**? 判据永久失效 ?
          （放在本函数"最先"执行 ?，等于每次崩溃都会清一次 ? 自洽 ?）*/
    {
        uint8_t manual = 0;
        if (rcu_flag_get(RCU_FLAG_PORRST) == SET) manual = 1u;   /* 掉电后重新上电 ? */
        if (rcu_flag_get(RCU_FLAG_EPRST)  == SET) manual = 1u;   /* 按了复位键 ? */
        rcu_all_reset_flag_clear();                              /* 立刻清 ? */

        if (manual != 0u) {
            uint32_t zero = 0;
            backup_sram_init();
            write_to_backup_sram(BKP_SLOT_FAULT_CNT, &zero, 1);   /* 计数归 0 ? 恢复容错 ? */
            /* ?? 只清"计数" ? —— 现场记录（PC/CFSR 等）保留 ?，便于事后取证 ? */
        }
    }

    /* ① 现场快照（两处候选帧都存 ? 事后可判定是哪一栈 ?）*/
    rec[0]  = FAULT_MAGIC;
    rec[1]  = fault_rd(BKP_SLOT_FAULT_CNT) + 1u;        /* 连续崩溃序号 ? */
    rec[2]  = kind;
    rec[3]  = msp;
    rec[4]  = psp;
    rec[5]  = fm[6];  rec[6]  = fm[5];  rec[7]  = fm[7]; /* MSP 帧：PC / LR / xPSR ? */
    rec[8]  = fp[6];  rec[9]  = fp[5];  rec[10] = fp[7]; /* PSP 帧：PC / LR / xPSR ? */
    rec[11] = *(volatile uint32_t *)0xE000ED28u;         /* CFSR  ? */
    rec[12] = *(volatile uint32_t *)0xE000ED2Cu;         /* HFSR  ? */
    rec[13] = *(volatile uint32_t *)0xE000ED34u;         /* MMFAR ? */
    rec[14] = *(volatile uint32_t *)0xE000ED38u;         /* BFAR  ? */

    backup_sram_init();                                  /* 幂等：确保备份域可写 ? */
    write_to_backup_sram(BKP_SLOT_FAULT_MAGIC, rec, BKP_SLOT_FAULT_WORDS);

    /* 清故障状态寄存器（写 1 清 ?）— 便于复位后判断/避免误读 ? */
    *(volatile uint32_t *)0xE000ED28u = 0xFFFFFFFFu;
    *(volatile uint32_t *)0xE000ED2Cu = 0xFFFFFFFFu;

    cnt = rec[1];

    /* ???? **计数器钳位（实测踩到的坑 ?）**：BKP SRAM 上电是**随机/残留值** ?
       （实测首轮读到 `0x3632992D` ? ? +1 后立刻 ≥ FAULT_HALT_CNT ? **首次崩溃就熔断** ?，
         表现为"设备停机、只能断电"? —— 比原来的死机更难恢复 ?）。
       因此：值离谱（>100）? 判定为垃圾值 ? 视为第 1 次崩溃 ?，并**把钳位后的值写回** ?。 */
    if (cnt > 100u) {
        cnt = 1u;
        rec[1] = 1u;
        write_to_backup_sram(BKP_SLOT_FAULT_CNT, &rec[1], 1);
    }

    /* ② 指示 + 复位（含"死循环"保护 ?）*/
    if (cnt >= FAULT_HALT_CNT) {
        fault_halt_forever();        /* ? N27：熔断（红灯常亮 + 持续喂狗 ?）*/          /* 红灯常亮 = 已停止自动复位，需人工介入 ? */
        while (1) { }
    }
    fault_blink(cnt);                 /* 闪 cnt 次 = 第几次连续崩溃 ? */
    __set_FAULTMASK(1);               /* = SoftReset() 的等价序列 ?（见文件头注释 ?）*/
    NVIC_SystemReset();               /* 自动复位 ?（不返回 ?）*/
    while (1) { }                     /* 兜底 ? */
}

/* 应用健康时调用 ? 清零"连续崩溃"计数 ?（vStackMonitor_Task 每秒节拍触发 ?）*/
extern "C" void fault_mark_healthy(void)
{
    uint32_t zero = 0;
    backup_sram_init();
    write_to_backup_sram(BKP_SLOT_FAULT_CNT, &zero, 1);
}

/* 读回现场（供菜单/串口/J-Link 核对 ?）：返回 1 = 有记录 ? */
extern "C" uint8_t fault_dump_get(uint32_t *out, uint8_t nwords)
{
    uint8_t i;
    if (out == 0) return 0;
    if (fault_rd(BKP_SLOT_FAULT_MAGIC) != FAULT_MAGIC) return 0;
    if (nwords > BKP_SLOT_FAULT_WORDS) nwords = BKP_SLOT_FAULT_WORDS;
    for (i = 0; i < nwords; i++) out[i] = fault_rd(BKP_SLOT_FAULT_MAGIC + i);
    return 1;
}

extern "C" void HardFault_Handler(void)
{
    fault_common(1u);                 /* N24：存现场 + 指示 + 自动复位 ? */
}

/*!
    \brief    this function handles MemManage exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
extern "C" void MemManage_Handler(void)
{
    fault_common(2u);                 /* N24 ? */
}

/*!
    \brief    this function handles BusFault exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
extern "C" void BusFault_Handler(void)
{
    fault_common(3u);                 /* N24 ? */
}

/*!
    \brief    this function handles UsageFault exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
extern "C" void UsageFault_Handler(void)
{
    fault_common(4u);                 /* N24 ? */
}

/*!
    \brief    this function handles SVC exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
#if (!SYS_SUPPORT_OS)
void SVC_Handler(void)
{
}
#endif

/*!
    \brief    this function handles DebugMon exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
void DebugMon_Handler(void)
{
}

/*!
    \brief    this function handles PendSV exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
#if (!SYS_SUPPORT_OS)
void PendSV_Handler(void)
{
}
#endif

/*!
    \brief    this function handles SysTick exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
#if (!SYS_SUPPORT_OS)
void SysTick_Handler(void)
{
 // HAL_IncTick();
}
#endif

// 串口断处理函数

	

void TIMER2_IRQHandler(void)
{
    usb_timer_irq();
}
	    void USART0_IRQHandler(void)
    {
        if (uart0::s_instances[UART_0]) {
            uart0::s_instances[UART_0]->handleInterrupt();
       }
    }
    void USART1_IRQHandler(void)
    {
        if (uart1::s_instances[UART_1]) {
            uart1::s_instances[UART_1]->handleInterrupt();
        }
    }
    
    void USART2_IRQHandler(void)
    {
        if (uart2::s_instances[UART_2]) {
            uart2::s_instances[UART_2]->handleInterrupt();
        }
    }
    
    void UART3_IRQHandler(void)
    {
        if (uart3::s_instances[UART_3]) {
            uart3::s_instances[UART_3]->handleInterrupt();
        }
    }
    
    void UART4_IRQHandler(void)
    {
        if (uart4::s_instances[UART_4]) {
            uart4::s_instances[UART_4]->handleInterrupt();
        }
    }
    
    void USART5_IRQHandler(void)
    {
        if (uart5::s_instances[UART_5]) {
            uart5::s_instances[UART_5]->handleInterrupt();
        }
    }
		
		
		
		/**
 * @breif       RTC WAKE UP中断服务函数
 * @param       无
 * @retval      无
 */
void RTC_WKUP_IRQHandler(void)
{   
    if(RESET != rtc_flag_get(RTC_FLAG_WT))     /* WK_UP中断? */   
    {       
        rtc_flag_clear(RTC_FLAG_WT);           /* 清除中断标志 */
        // printf("WKUP!\r\n");
    } 
    
    exti_flag_clear(EXTI_22);                  /* 清除中断线22的中断标志 */
}


/**
 * @breif       RTC闹钟中断服务函数
 * @param       无
 * @retval      无
 */
void RTC_Alarm_IRQHandler(void)
{
    if(RESET != rtc_flag_get(RTC_FLAG_ALRM0))  /* ALARM0中断? */
    {
        rtc_flag_clear(RTC_FLAG_ALRM0);        /* 清除中断标志 */       
        printf("ALARM0!\r\n");
    } 
    
    exti_flag_clear(EXTI_17);                  /* 清除中断线17的中断标志 */
}



    


#ifdef USE_USB_FS
void USBFS_IRQHandler(void)
{
    usbh_isr(&usbh_core);
}
#endif
}
   



