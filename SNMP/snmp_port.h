/*
 * snmp_port.h —— SNMP 模块移植接口（端口层契约）
 * ============================================================================
 * 作用：SNMP 协议栈（SNMP/src/core、SNMP/src/mib、SNMP/snmp_agent.c）是纯 C 实现，
 *       只依赖标准库与本文档声明的"端口符号"。将其移植到新工程 / 新硬件时，
 *       只需在工程适配层（本工程为 SNMP/SnmpTask.cpp）提供下列符号，
 *       即可完整复用 SNMP v1/v2c/v3 + Trap 功能；业务处理（响应构造、读 gPdu 等）
 *       仍保留在工程内，不外移。
 *
 * 约定：协议栈内部不得再出现对工程 / 具体网卡（如 W5500 寄存器）的直接引用；
 *       所有外部依赖都收口到本文件声明的符号。
 * ============================================================================
 */
#ifndef SNMP_PORT_H
#define SNMP_PORT_H

#include <stdint.h>
#include "network/network_interface.h"   /* network_interface_t */
#include "core/snmp.h"                   /* _snmp_params / snmp_stats_t / _snmp_data ... */

#ifdef __cplusplus
extern "C" {
#endif

/* ============ 1. 网络收发层实例（必须提供）==============================
 * 提供任意一个实现了 network_interface_t 抽象的结构体实例即可（本工程为 W5500）。
 * 协议栈通过 netif->xxx 调用，不感知底层是 W5500 / LAN8720 / 裸 socket。
 * 移植到其他网卡：实现一份自己的 network_interface_t 实例，把下面这行的名字
 * 换成你的实例名，并在 SNMP 初始化前完成 netif->open()。
 */
extern const network_interface_t w5500_network_interface;

/* ============ 2. SNMP 运行参数实例（必须提供并初始化）====================
 * 包含 engineID、USM 用户、团体字、trap 目标等。
 * 本工程定义在 SnmpTask.cpp，由 SnmpNetLoadFromParam() 从 Flash 参数区加载；
 * engine_id 必须由网卡 MAC 派生（见 snmp_build_engine_id()），确保每台设备唯一。
 * 该实例的 extern 声明位于 inc/mib/rfc_1066.h（extern _snmp_params snmp_parameters），
 * 此处不再重复声明。
 */

/* ============ 3. 运行时节拍喂入（必须喂入）==============================
 * gtimeCount1s 在 core/snmp.c 中定义（初值 10），协议栈读取它作为 sysUpTime 与
 * v3 引擎时间。必须在 1 秒周期的节拍里自增，否则 v3 时间窗口校验（±150s）会在约
 * 150s 后静默丢弃报文：
 *        gtimeCount1s++;
 * 本工程已在 Drivers/BSP/TIMER/timer.c 的 TIMER6_IRQHandler() 中完成此自增
 * （TIMER6 每 500ms 中断、每 2 次即 1s 一次）；移植到新硬件时需在等价 1s 时基处补上。
 * gtimeCount10ms 为历史占位符号，当前代码已改用 gtimeCount1s，移植方无需提供。
 */

/* ============ 4. 事件回调（OBSERVE 钩子，必须由工程实现）================ */

/* 认证失败（USM 解密错 / 未知用户 / 时间窗越界等）：
 * 工程应入队 authenticationFailure trap。 */
void snmp_notify_auth_failure(void);

/* 链路状态变化：link_up=1 入队 linkUp trap，link_up=0 入队 linkDown trap。 */
void snmp_notify_link_change(int link_up);

/* 看门狗 / 诊断数据：返回 4 字节诊断量（snmp_agent 的 diag MIB 读取，out4 指向 4 字节缓冲）。 */
void wdg_diag_get(unsigned int *out4);

/* ============ 5. 账户 / 团体字配置接口（必须由工程从参数区读写）==========
 * 下列函数是 SnmpAcct 契约（声明见 SnmpAcct.h），实现见 SnmpTask.cpp。
 * 移植时须对接自己的参数存储（Flash / EEPROM / 菜单），否则 SNMP 账户与
 * 团体字无法持久化与读取。 */
void SnmpGetAcctConfig(uint8_t idx, uint8_t *ip4, uint8_t *en);
void SnmpSetAcctConfig(uint8_t idx, const uint8_t *ip4, uint8_t en);
void SnmpGetAcctPwd(uint8_t acct, uint8_t isPriv, uint8_t *out13);
uint8_t SnmpGetAcctPwdChanged(uint8_t acct);
int SnmpSetAcctPwd(uint8_t acct, const uint8_t *auth12, const uint8_t *priv12);
void SnmpGetCommConfig(char *ro13, char *rw13, uint8_t *en);
uint8_t SnmpGetCommChanged(void);
int SnmpSetCommField(uint8_t isWrite, const char *comm12);
int SnmpSetV1v2c(uint8_t en);

#ifdef __cplusplus
}
#endif
#endif /* SNMP_PORT_H */
