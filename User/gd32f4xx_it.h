/*!
    \file    gd32f4xx_it.h
    \brief   the header file of the ISR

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

#ifndef GD32F4XX_IT_H
#define GD32F4XX_IT_H

#include "gd32f4xx.h"

/* ==================== N24：异常兜底（定义于 gd32f4xx_it.cpp）====================
   HardFault / MemManage / BusFault / UsageFault ⇒
     ① 现场存入 **Backup SRAM**（复位后仍在 ✓；slot 16~30 ✓，0~3 是升级流程专用勿动 ✗）
     ② RED 灯快闪（次数 = 本次"连续崩溃"序号 ✓）
     ③ `SoftReset()` 自动复位 ✓
     ④ 连续崩溃 ≥ 4 次 ⇒ 停止自动复位，红灯常亮 + 死循环（防启动死循环 ✗）
   · fault_mark_healthy() ：应用正常运行满 60 s 后调用 ⇒ 清零连续崩溃计数 ✓
                            （由 freertos_demo.cpp 的 vStackMonitor_Task 每秒节拍触发 ✓）
   · fault_dump_get()     ：读回现场（供菜单/串口/J-Link 核对 ✓）；返回 1 = 有记录 ✓ */
#ifdef __cplusplus
extern "C" {
#endif
void    fault_mark_healthy(void);
uint8_t fault_dump_get(uint32_t *out, uint8_t nwords);
/* N27：看门狗复位补判（启动时调用一次）⇒ 计入"连续崩溃"并复用熔断保护 ✓ */
void    fault_check_boot_reset(void);
#ifdef __cplusplus
}
#endif

///* function declarations */
///* this function handles NMI exception */
//void NMI_Handler(void);
///* this function handles HardFault exception */
//void HardFault_Handler(void);
///* this function handles MemManage exception */
//void MemManage_Handler(void);
///* this function handles BusFault exception */
//void BusFault_Handler(void);
///* this function handles UsageFault exception */
//void UsageFault_Handler(void);
///* this function handles SVC exception */
//void SVC_Handler(void);
///* this function handles DebugMon exception */
//void DebugMon_Handler(void);
///* this function handles PendSV exception */
//void PendSV_Handler(void);
///* this function handles SysTick exception */
//void SysTick_Handler(void);

#endif /* GD32F4XX_IT_H */
