#ifndef PEAK_FLASH_IMPORT_H
#define PEAK_FLASH_IMPORT_H

#include <stdint.h>
#include <stdbool.h>

// 导入状态机（供菜单显示任务读取）
typedef enum {
    PEAK_IMPORT_READY   = 0,  // 就绪（可导入）
    PEAK_IMPORT_RUNNING = 1,  // 导入中
    PEAK_IMPORT_OK      = 2,  // 成功
    PEAK_IMPORT_FAIL    = 3,  // 失败
    PEAK_IMPORT_OK_RESTART = 4 // 成功，部分参数需重启生效（RN8209校准/本机IP，仅 parafat 导入用）
} PeakImportState_E;

// 失败原因码（Peak 和 Parafat 共用）
#define PEAK_IMPORT_FAIL_NO_FILE   1   // U盘无 BIN 文件
#define PEAK_IMPORT_FAIL_SIZE      2   // 文件大小不为 4096
#define PEAK_IMPORT_FAIL_MAGIC     3   // 头部魔数错误（非本机导出）
#define PEAK_IMPORT_FAIL_ERASE     4   // 页擦除/烧写失败
#define PEAK_IMPORT_FAIL_RELOAD    5   // 重载失败

// Peak 导入参数
#define PEAK_BIN_MAGIC       0x5A5A5A5Au
#define PEAK_IMPORT_PAGE     0x08081000u

// Parafat 导入参数（与 Peak 共用 0x5A5A5A5A，同属 ParaFat 格式）
#define PARAFAT_BIN_MAGIC    0x5A5A5A5Au
#define PARAFAT_IMPORT_PAGE  0x08080000u

// PDU（配电单元）导入参数：Flash 0x08082000，12 路 × 15 槽 = 180 项
#define PDU_BIN_MAGIC        0x5A5A5A5Au
#define PDU_IMPORT_PAGE      0x08082000u

// 通用
#define PEAK_IMPORT_MAX_WORDS 1024u   // 4KB max buffer size (raw BIN read)

// 导入类型（Peak / Parafat / PDU 共用同一套状态机）
#define IMPORT_TYPE_PEAK     0u
#define IMPORT_TYPE_PARAFAT  1u
#define IMPORT_TYPE_PDU      2u

// ---- Peak 导入全局状态 ----
extern volatile uint8_t  g_peak_import_state;
extern volatile uint8_t  g_peak_import_failcode;
extern volatile uint32_t g_peak_import_progress;   // 已写入有效记录数
extern volatile uint32_t g_peak_import_total;      // 预扫总有效记录数
extern volatile uint32_t g_peak_import_valid;      // 同 progress，给菜单显示

// ---- Parafat 导入全局状态 ----
extern volatile uint8_t  g_pf_import_state;
extern volatile uint8_t  g_pf_import_failcode;
extern volatile uint32_t g_pf_import_progress;
extern volatile uint32_t g_pf_import_total;
extern volatile uint32_t g_pf_import_valid;

// ---- PDU（配电单元）导入全局状态 ----
extern volatile uint8_t  g_pdu_import_state;
extern volatile uint8_t  g_pdu_import_failcode;
extern volatile uint32_t g_pdu_import_progress;
extern volatile uint32_t g_pdu_import_total;
extern volatile uint32_t g_pdu_import_valid;
// U 盘根目录是否存在 pdu.bin（挂载时检测）
extern volatile uint8_t  g_pdu_bin_present;

// BuildCompactBin 公共函数（AlarmConfig.cpp，供导出使用）
extern "C" int32_t BuildCompactBin(const uint32_t raw_bin[1024], uint32_t compact_buf[1024]);

class PeakFlashImport {
public:
    // 进入页面时调用：复位指定类型的状态机到就绪
    static void Reset(uint8_t type);
    // Enter 确认后调用：开始一次导入
    //  type: IMPORT_TYPE_PEAK / IMPORT_TYPE_PARAFAT / IMPORT_TYPE_PDU
    static void Start(uint8_t type);
    // 每帧调用：推进状态机（校验+烧写+进度；完成后重载+写日志）
    static void Tick(void);
};

#endif // PEAK_FLASH_IMPORT_H
