#include "./BSP/ParaLog/ParaLog.h"
#include <string.h>







LogRecord paraOpLog;

int8_t paraOpLog_Init(uint32_t base_addr, uint32_t max_records)
{
    return paraOpLog.LogInit(base_addr, max_records);
}

int8_t paraOpLog_Write(uint8_t paraname, uint32_t old_val, uint32_t new_val,
                        uint32_t ts_min, uint8_t position, uint8_t val_type,
                        uint8_t ns)
{
    uint8_t buf[16];
    memset(buf, 0, sizeof(buf));

    // buf[0] 由 Log_Write 覆写为轮次标记（0x55/0xAA），不可存业务数据。
    // ns 存入 buf[13] 高4位（bit7-4），与 position/typeCode 共用1字节。
    buf[1] = paraname;
    memcpy(&buf[2], &old_val, 4);
    memcpy(&buf[6], &new_val, 4);
    buf[10] = (uint8_t)(ts_min);
    buf[11] = (uint8_t)(ts_min >> 8);
    buf[12] = (uint8_t)(ts_min >> 16);
    // type: 1→0, 2→1, 4→2
    uint8_t typeCode = (val_type == 2) ? 1 : (val_type == 1) ? 0 : 2;
    // buf[13]: bit7-4=ns, bit3-2=position, bit1-0=typeCode
    buf[13] = POS_TYPE_PACK(position, typeCode) | ((ns & 0x0F) << 4);

    return paraOpLog.Log_Write(buf);
}

bool paraOpLog_Read(uint32_t index, ParaOpRecord *record)
{
    if (record == NULL) return false;
    uint8_t buf[16];
    if (paraOpLog.Log_Read(index, buf) != LOG_READ_OK) return false;

    record->paraname       = buf[1];
    record->old_value      = *(uint32_t*)&buf[2];
    record->new_value      = *(uint32_t*)&buf[6];
    record->timestamp_min  = (uint32_t)buf[10]
                           | ((uint32_t)buf[11] << 8)
                           | ((uint32_t)buf[12] << 16);
    record->position       = POS_TYPE_UNPACK_POS(buf[13]);
    uint8_t typeCode       = POS_TYPE_UNPACK_TYPECODE(buf[13]);
    record->val_type       = (typeCode == 0) ? 1 : (typeCode == 1) ? 2 : 4;
    record->ns             = (buf[13] >> 4) & 0x0F;  // 高4位
    return true;
}

uint32_t paraOpLog_GetCount(void)
{
    return paraOpLog.GetLogNum();
}

// ---------------- 命名空间注册表 ----------------
static OpLogNameLookup g_opLogNsLut[OPLOG_NS_MAX] = {0};

void ParaOpLog_RegisterNs(uint8_t ns, OpLogNameLookup fn)
{
    if (ns < OPLOG_NS_MAX) g_opLogNsLut[ns] = fn;
}

// 由 MenuItem.cpp 提供的外部查表函数（非 static，可跨编译单元链接）
extern const uint8_t* MainOpLog_GetName(uint8_t id, uint8_t pos);
extern const uint8_t* PeakOpLog_GetName(uint8_t id, uint8_t pos);

const uint8_t* ParaOpLog_GetName(uint8_t ns, uint8_t id, uint8_t pos)
{
    if (pos > 3) pos = 0;
    if (ns >= OPLOG_NS_MAX) return (const uint8_t*)"未知参数";

    // 自检自填：不依赖任何外部初始化调用，首次查名时直接用 extern 函数填充 LUT。
    // 彻底消除跨编译单元初始化顺序 / C++ 全局构造在嵌入式环境不可靠等问题。
    if (g_opLogNsLut[ns] == NULL) {
        if (ns == OPLOG_NS_MAIN && MainOpLog_GetName != NULL)
            g_opLogNsLut[OPLOG_NS_MAIN] = MainOpLog_GetName;
        else if (ns == OPLOG_NS_PEAK && PeakOpLog_GetName != NULL)
            g_opLogNsLut[OPLOG_NS_PEAK] = PeakOpLog_GetName;
    }

    OpLogNameLookup fn = g_opLogNsLut[ns];
    if (fn) {
        const uint8_t* nm = fn(id, pos);
        if (nm) return nm;
        nm = fn(id, 0);   // 兜底到主段名
        if (nm) return nm;
    }
    return (const uint8_t*)"未知参数";
}

uint32_t paraOpLog_GetValidCount(void)
{
    return paraOpLog.GetValidCount();
}