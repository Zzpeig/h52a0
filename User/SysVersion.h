#ifndef __SYS_VERSION_H
#define __SYS_VERSION_H

#include "build_num.h"

// ==================== 软件版本（3域）====================
// 主版本号：1字节，可通过代码修改
#define SYS_VER_MAIN   1
// 次版本号：1字节，可通过代码修改
#define SYS_VER_SUB    0
// 编译序号：4字节，由 tools/build_num.bat 每次编译自增（见 build_num.h 的 SYS_BUILD_NUM）

// ==================== 硬件版本 ====================
// 底板硬件版本（默认 1.0，可代码修改）
#define BOARD_HW_VER_STR      "1.0"
// 主板硬件版本（默认 1.0，可代码修改）
#define MAINBOARD_HW_VER_STR  "1.0"

// ==================== 设备标识（CID2=51H 厂家信息上报 / 系统信息页显示）====================
// 采集器名称：协议字段 30 字节 ASCII
#define SYS_COLLECTOR_NAME    "H52A0"
// 设备编号：协议字段 20 字节 ASCII
#define SYS_DEVICE_SN         "01"

// 厂家名称：存于主参数 SYS_FACTORY_NAME0~4（5×4字节，默认 "Mentech-power"）
// 由 SysGetFactoryName() 读取（见 InitAllFunAndPara.h）

#endif // __SYS_VERSION_H
