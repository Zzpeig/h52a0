#ifndef __PARALOG_H
#define __PARALOG_H

#include <stdint.h>
#include <stdbool.h>
#include "./BSP/LogRecord/LogRecord.h"

// pos(bit3-2) + typeCode(bit1-0) packed into 1 byte
#define POS_TYPE_PACK(pos, typeCode)    (((pos)&0x03)<<2 | ((typeCode)&0x03))
#define POS_TYPE_UNPACK_POS(info)       (((info)>>2)&0x03)
#define POS_TYPE_UNPACK_TYPECODE(info)  ((info)&0x03)

// ---------------- 操作日志命名空间（buf[13]高4位，最多16个） ----------------
// 每个 ParaFat 实例写日志时打上自己的命名空间标签 ns，
// 显示/导出端据此路由到对应的名称查表函数，互不影响。
#define OPLOG_NS_MAIN  0   // 主参数 parafat
#define OPLOG_NS_PEAK  1   // 错峰参数 parafatPeak
#define OPLOG_NS_PDU   2   // 配电单元 parafatPdu（见 PowerDistributionUnit）
#define OPLOG_NS_SYS   3   // 系统级/整机事件（参数导入等，无实体参数；见 SysOpLogId）
#define OPLOG_NS_MAX   16  // buf[13]高4位（0-15）

// ---------------- OPLOG_NS_SYS（系统级/整机事件）的事件 ID ----------------
// 这类事件"没有实体参数"（例如参数导入），不能用任何实例的参数 ID。
// 放在本文件（纯 ASCII 的日志域头文件）里，使写入侧（MenuActive.cpp）与
// 名称表侧（MenuItem.cpp）都能引用；中文名表见 MenuItem.cpp 的 sysOpLogNameTable。
typedef enum {
    SYS_OPLOG_PEAK_IMPORT    = 1,   // 错峰参数导入
    SYS_OPLOG_PARAFAT_IMPORT = 2,   // 主参数(Parafat)导入
    SYS_OPLOG_PDU_IMPORT     = 3,   // 配电单元参数导入
    // 电池 SOC/SOH 重置：4 路各占一个 ID，通道号即 ID 本身（原借用主参数 63 号，已解耦）
    SYS_OPLOG_BAT_SOC1_RESET = 4,   // 电池1 SOC重置
    SYS_OPLOG_BAT_SOC2_RESET = 5,   // 电池2 SOC重置
    SYS_OPLOG_BAT_SOC3_RESET = 6,   // 电池3 SOC重置
    SYS_OPLOG_BAT_SOC4_RESET = 7,   // 电池4 SOC重置
    SYS_OPLOG_BAT_SOH1_RESET = 8,   // 电池1 SOH重置
    SYS_OPLOG_BAT_SOH2_RESET = 9,   // 电池2 SOH重置
    SYS_OPLOG_BAT_SOH3_RESET = 10,  // 电池3 SOH重置
    SYS_OPLOG_BAT_SOH4_RESET = 11,  // 电池4 SOH重置
} SysOpLogId;
// 名称查表回调：给定参数 ID 与字节位置，返回中文名（NULL=查无）
typedef const uint8_t* (*OpLogNameLookup)(uint8_t id, uint8_t pos);
// 注册某命名空间的名称查表函数（初始化时调用一次）
void ParaOpLog_RegisterNs(uint8_t ns, OpLogNameLookup fn);
// 按命名空间路由解析参数中文名（自带 position→0 兜底，未知 ns 返回通用占位）
const uint8_t* ParaOpLog_GetName(uint8_t ns, uint8_t id, uint8_t pos);
// 注册默认名表（主+错峰），由 MenuItem.cpp 实现，初始化时调用一次
void ParaOpLog_RegisterDefaultTables(void);

//项目	值
//3 字节最大值	16,777,215
//单位	分钟
//折合年数	16,777,215 ÷ 525,600 ≈ 31.92 年
//起点	2023-01-01 00:00
//终点	2054-11 左右

#define G_TS_BASE_YEAR 2023 //基准年定义

typedef struct {
    uint8_t  paraname;
    uint32_t old_value;
    uint32_t new_value;
    uint32_t timestamp_min;    // minutes since 2026-01-01 (0=RTC not set)
    uint8_t  position;         // 0-3 byte position
    uint8_t  val_type;         // 1=uint8, 2=uint16, 4=uint32
    uint8_t  ns;               // 命名空间标签（OPLOG_NS_*）
} ParaOpRecord;

extern LogRecord paraOpLog;

int8_t  paraOpLog_Init(uint32_t base_addr, uint32_t max_records);
int8_t  paraOpLog_Write(uint8_t paraname, uint32_t old_val, uint32_t new_val,
                         uint32_t ts_min, uint8_t position, uint8_t val_type,
                         uint8_t ns);
bool    paraOpLog_Read(uint32_t index, ParaOpRecord *record);
uint32_t paraOpLog_GetCount(void);
 

// 年份 → 2000 基点秒数偏移
// 公式: ((year-2000)*365 + 闰年数) * 86400
inline uint32_t YearToOffset(uint16_t year)
{
    uint16_t n = year - 2000;
    uint16_t leaps = (n + 3) / 4;
    return (uint32_t)(n * 365 + leaps) * 86400UL;
}

uint32_t paraOpLog_GetValidCount(void);

#endif
