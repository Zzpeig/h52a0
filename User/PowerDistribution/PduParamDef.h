#ifndef PDU_PARAM_DEF_H
#define PDU_PARAM_DEF_H

#include "BSP/PARAFAT/Cparafat.h"

// 配电单元参数 Flash 页：紧接错峰参数(0x08081000)之后，占 4KB
// 12 路 × 15 槽 = 180 项，parafatPdu 的 ID 空间 1..180（< MAX_VALID_PARANAME 250）
#define FLASH_PARA_PDU      0x08082000

#define PDU_UNIT_COUNT      12
#define PDU_PARA_PER_UNIT   15
#define PDU_PARA_BASE       1

// 每路 15 个槽的局部索引（与存储打包顺序一致）
enum PduSlot {
    PDU_SLOT_A = 0,   // 一次下电时间(min, 低16) + 一次下电电压(V, 高16)
    PDU_SLOT_B,       // 一次下电使能(8) + 配电单元名称(8) + 上电授权(8) + 下电类型(8)
    PDU_SLOT_C,       // 供电截止日期 4字节
    PDU_SLOT_D,       // 恢复电压(V, 低16) + 过流保护阈值(0.01A, 高16，对应京硅3005H)
    PDU_SLOT_G,       // 用途(8) + 一次下电备电电量(KWH, 高24)
    PDU_SLOT_T0, PDU_SLOT_T1, PDU_SLOT_T2, PDU_SLOT_T3, PDU_SLOT_T4, // 定时×5
    PDU_SLOT_F0, PDU_SLOT_F1, PDU_SLOT_F2, PDU_SLOT_F3, PDU_SLOT_F4  // 免责×5
};

// 计算某路某槽的全局 parafat ID
static inline uint16_t PduParaId(uint8_t unit, uint8_t slot)
{
    return (uint16_t)(PDU_PARA_BASE + (uint16_t)unit * PDU_PARA_PER_UNIT + slot);
}

// 铁塔智能空开 COMMAND_TYPE（协议层，对应外部命令）
enum PduCmd {
    PDU_CMD_DOWN_EN    = 0x80, // 一次下电使能   00H禁/01H允（暂不用）
    PDU_CMD_DOWN_TIME  = 0x81, // 一次下电时间(分钟)
    PDU_CMD_DOWN_VOLT  = 0x82, // 一次下电电压(V)
    PDU_CMD_NAME       = 0xA0, // 配电单元名称(01H-34H: 移动5G/联通4G/电信专网/FSU/光伏/自定义...)
    PDU_CMD_CUTOFF     = 0xA1, // 供电截止日期   默认 2999-12-31
    PDU_CMD_AUTH       = 0xA2, // 上电授权       00H未授权/01H授权
    PDU_CMD_USAGE      = 0xA3, // 配电单元用途   0直流输出..255其他
    PDU_CMD_OC_THD     = 0xA4, // 过流保护阈值(0.01A)，对应京硅 3005H
    PDU_CMD_DOWN_TYPE  = 0xA5  // 下电类型       00H禁/01H电压/02H停电时间/03H备电电量
};

// 铁塔自定义参数命令类型（表 A11-35 单配电单元扩展参数列表）
// 仅覆盖电量 / 定时下电 / 免责下电 三类；
// 注意 A0H~A5H 与 PduCmd 名称类字段重叠，此处严格按协议原文重定义，二者并行存在
enum PduCmd2 {
    PDU2_CMD_BATTKWH   = 0xA0, // 配电单元一次下电备电电量(kWh)
    PDU2_CMD_TIMING_EN  = 0xA1, // 配电单元定时下电使能 00H禁/01H允
    PDU2_CMD_TIMING_S0  = 0xA2, // 定时下电时段一起始时间(时-分)
    PDU2_CMD_TIMING_D0  = 0xA3, // 定时下电时段一时长(分钟,0~1440)
    PDU2_CMD_TIMING_S1  = 0xA4, // 定时下电时段二起始时间
    PDU2_CMD_TIMING_D1  = 0xA5, // 定时下电时段二时长
    PDU2_CMD_TIMING_S2  = 0xA6, // 定时下电时段三起始时间
    PDU2_CMD_TIMING_D2  = 0xA7, // 定时下电时段三时长
    PDU2_CMD_TIMING_S3  = 0xA8, // 定时下电时段四起始时间
    PDU2_CMD_TIMING_D3  = 0xA9, // 定时下电时段四时长
    PDU2_CMD_TIMING_S4  = 0xAA, // 定时下电时段五起始时间
    PDU2_CMD_TIMING_D4  = 0xAB, // 定时下电时段五时长
    PDU2_CMD_DISCL_EN   = 0xAC, // 配电单元免责时段使能 00H禁/01H允
    PDU2_CMD_DISCL_S0   = 0xAD, // 免责时段一起始时间
    PDU2_CMD_DISCL_D0   = 0xAE, // 免责时段一时长(分钟,0~1440)
    PDU2_CMD_DISCL_S1   = 0xAF, // 免责时段二起始时间
    PDU2_CMD_DISCL_D1   = 0xB0, // 免责时段二时长
    PDU2_CMD_DISCL_S2   = 0xB1, // 免责时段三起始时间
    PDU2_CMD_DISCL_D2   = 0xB2, // 免责时段三时长
    PDU2_CMD_DISCL_S3   = 0xB3, // 免责时段四起始时间
    PDU2_CMD_DISCL_D3   = 0xB4, // 免责时段四时长
    PDU2_CMD_DISCL_S4   = 0xB5, // 免责时段五起始时间
    PDU2_CMD_DISCL_D4   = 0xB6  // 免责时段五时长
};

// 位域偏移 / 掩码
#define PDU_A_TIME_MASK       0xFFFFu
#define PDU_A_VOLT_SHIFT      16u
#define PDU_B_EN_SHIFT        0u
#define PDU_B_NAME_SHIFT      8u
#define PDU_B_AUTH_SHIFT      16u
#define PDU_B_TYPE_SHIFT      24u
#define PDU_D_RECOVER_MASK    0xFFFFu
#define PDU_D_OC_SHIFT        16u
#define PDU_G_USAGE_MASK      0xFFu
#define PDU_G_ENERGY_SHIFT    8u
#define PDU_G_ENERGY_MASK     0xFFFFFFu

#endif // PDU_PARAM_DEF_H
