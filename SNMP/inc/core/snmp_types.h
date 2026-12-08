/*
 * snmp_types.h —— SNMP 协议栈自包含类型别名
 * ============================================================================
 * 目的：SNMP 协议栈核心（core / mib / asn1 / crypto）不再依赖工程的
 *       BSP/NET/types.h（W5500 驱动自带头），使其可独立移植到任意工程：
 *       仅需标准库 + snmp_port.h 声明的端口符号。
 *
 * 说明：这里只定义协议栈实际用到的少量别名（u8/u16/u32、uint8/uint16/uint32）。
 *       基础类型【刻意与常见 W5500 工程 types.h 保持一致】（u32/uint32 = unsigned long），
 *       以便同一编译单元内即便与工程 types.h 重复 typedef，也因"C99 允许重复 typedef
 *       相同类型"（本工程 uC99=1）而不冲突——包含顺序无关，零风险。
 *
 * 新工程若未提供 types.h，直接使用本文件即可；若另行提供，也须保持同名同类型。
 * ============================================================================
 */
#ifndef SNMP_TYPES_H
#define SNMP_TYPES_H

#include <stdint.h>   /* uint32_t：gtimeCount1s 等运行期类型统一为固定宽度 */

typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned long  u32;

typedef unsigned char  uint8;
typedef unsigned short uint16;
typedef unsigned long  uint32;

#endif /* SNMP_TYPES_H */
