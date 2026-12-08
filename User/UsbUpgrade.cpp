#include "UsbUpgrade.h"
#include <string.h>
#include "ff.h"
// gd32f4xx_fmc.h 自身不带 extern "C" 保护；若直接包含，其函数原型会落在
// gd32f4xx.h 的 extern "C" 块之外、被当成 C++ 修饰名，导致与 C 编译的
// gd32f4xx_fmc.c 链接时报 L6218E。显式包进 extern "C" 强制 C 链接。
extern "C" {
#include "gd32f4xx_fmc.h"
}
#include "./BSP/BACKUP_SRAM/backupsram.h"
#include "./BSP/UPGRADE_CODE/UpgradeCode.h"   // 复用 FLASH_BACKUP_START 宏(0x8100000)


// 复用工程内现成的 SHA-256（HttpUpdate.cpp，普通 C++ 链接，直接 extern）
extern void gd32_sha256(const uint8_t *data, uint32_t len, char *out);

// 复用 UpgradeCode.cpp 的软复位
extern void SoftReset(void);




// 与 UpgradeCode.cpp 完全一致的备份 SRAM 布局（UPGRADE_FLAG 占 slot 0/1/2，FILE_LENTH 占 slot 3）
#define USB_UPG_FLAG_0     0x5A5A5A5A
#define USB_UPG_FLAG_1     0xA5A5A5A5
#define USB_UPG_FLAG_2     0x12345678
#define USB_UPG_FLAG_SLOT  0
#define USB_UPG_LEN_SLOT   3

// 固件备份区统一使用 UpgradeCode.h 的 FLASH_BACKUP_START (0x8100000)，上限 512KB（0x8100000~0x8180000）
#define USB_UPG_MAX_SIZE   (512u * 1024u)
// 字库大小上限 256KB（运行区 0x080A0000 起的可用余量）；
// 注意：U 盘字库升级的写入目标是"暂存区 FONT_STAGE_BASE"（见下），
// 校验通过后才由阶段 3 搬到运行区 FONT_DATA_BASE。
#define USB_FONT_MAX_SIZE  (256u * 1024u)

/* 字库"备份模式"：写入目标为暂存区 FONT_STAGE_BASE（与串口/4G 路径共用的同一块，
   定义在 UpgradeCode.h），SHA256 校验通过后再由 FontStageMoveToRun() 整包搬到运行区
   FONT_DATA_BASE —— 校验通过前运行字库一个字节都不动，掉线/断电不会损坏字库；
   且暂存区在 bank1（与运行代码不同 bank），擦写不会 stall 取指、不会掐断 U 盘传输。 */

/* 每次 Tick（显示任务每帧调用一次）处理的块数，1 块 = 4KB。
   字库暂存区在 bank1（与运行代码不同 bank），不会 stall 取指；
   若目标改回 bank0（如搬运阶段），一块 = 1 次页擦(20~100ms) + 1024 次字编程，
   块数越多单次停摆越长，取 1 可把单次停摆压到最小，
   避免把 U 盘 MSC 传输/OTG 主机状态机掐断（曾导致字库升级整机卡死）。 */
#define USB_UPG_CHUNKS_PER_TICK  1u

// ---- 静态状态 ----
UsbUpgradeState UsbUpgrade::s_state    = USB_UPG_IDLE;
uint8_t  UsbUpgrade::s_progress = 0;
uint8_t  UsbUpgrade::s_err      = 0;
uint8_t  UsbUpgrade::s_mode     = USB_UPG_MODE_FW;
uint32_t UsbUpgrade::s_dstAddr  = FLASH_BACKUP_START;
uint32_t UsbUpgrade::s_maxSize  = USB_UPG_MAX_SIZE;
uint32_t UsbUpgrade::s_expLen   = 0;
uint32_t UsbUpgrade::s_written  = 0;
uint32_t UsbUpgrade::s_off      = 0;
uint8_t  UsbUpgrade::s_stage    = 0;

// 文件句柄与缓冲区（静态，避免栈溢出）
static FIL     s_fwFp;
static uint8_t s_buf[4096];
static char    s_shaRec[65];   // sha256.bin 中的 64 字节 ASCII hex
static bool    s_fwOpen = false;

// 大小写无关比较 64 字节 hex（兼容 PC 工具的大小写输出）
static bool sha_match(const char *a, const char *b)
{
    for (int i = 0; i < 64; i++) {
        char ca = a[i], cb = b[i];
        if (ca >= 'A' && ca <= 'F') ca += 32;
        if (cb >= 'A' && cb <= 'F') cb += 32;
        if (ca != cb) return false;
    }
    return true;
}

void UsbUpgrade::Reset(void)
{
    if (s_fwOpen) { f_close(&s_fwFp); s_fwOpen = false; }
    s_state    = USB_UPG_IDLE;
    s_progress = 0;
    s_err      = 0;
    s_mode     = USB_UPG_MODE_FW;
    s_dstAddr  = FLASH_BACKUP_START;
    s_maxSize  = USB_UPG_MAX_SIZE;
    s_expLen   = 0;
    s_written  = 0;
    s_off      = 0;
    s_stage    = 0;
}

void UsbUpgrade::Start(uint8_t mode)
{
    if (s_state != USB_UPG_IDLE) return;

    // 按模式选择文件名 / 目标地址 / 上限
    const char *fwName, *shaName;
    if (mode == USB_UPG_MODE_FONT) {
        s_mode    = USB_UPG_MODE_FONT;
        s_dstAddr = FONT_STAGE_BASE;    // 0x08180000，字库暂存区(bank1)；校验通过后由阶段 3 搬入运行区

        s_maxSize = USB_FONT_MAX_SIZE;
        fwName    = "0:/font.bin";
        shaName   = "0:/AuthFont.bin";
    } else {
        s_mode    = USB_UPG_MODE_FW;
        s_dstAddr = FLASH_BACKUP_START;  // 0x8100000，程序备份区
        s_maxSize = USB_UPG_MAX_SIZE;
        fwName    = "0:/GD32F470.bin";
        shaName   = "0:/AuthApp.bin";
    }

    FIL    shaFp;
    UINT   br = 0;
    uint8_t hdr[68];

    // 1) 打开 sha256 文件：前 4 字节小端 = 期望字节数，后 64 字节 = ASCII hex(SHA256)
    FRESULT res = f_open(&shaFp, shaName, FA_READ);
    if (res == FR_NOT_READY) { s_state = USB_UPG_NO_DISK; return; }
    if (res != FR_OK)        { s_state = USB_UPG_NO_SHA;  return; }
    if (f_size(&shaFp) < 68) { f_close(&shaFp); s_state = USB_UPG_NO_SHA; return; }
    res = f_read(&shaFp, hdr, 68, &br);
    f_close(&shaFp);
    if (res != FR_OK || br != 68) { s_state = USB_UPG_NO_SHA; return; }

    s_expLen = (uint32_t)hdr[0]
             | ((uint32_t)hdr[1] << 8)
             | ((uint32_t)hdr[2] << 16)
             | ((uint32_t)hdr[3] << 24);
    if (s_expLen == 0 || s_expLen > s_maxSize) { s_state = USB_UPG_NO_SHA; return; }
    memcpy(s_shaRec, &hdr[4], 64);
    s_shaRec[64] = 0;

    // 2) 打开固件/字库，校验大小
    res = f_open(&s_fwFp, fwName, FA_READ);
    if (res == FR_NOT_READY) { s_state = USB_UPG_NO_DISK; return; }
    if (res != FR_OK)        { s_state = USB_UPG_NO_FW;   return; }
    if (f_size(&s_fwFp) != s_expLen) { f_close(&s_fwFp); s_state = USB_UPG_SIZE_ERR; return; }

    s_fwOpen   = true;
    s_written  = 0;
    s_off      = 0;
    s_stage    = 1;
    s_progress = 0;
    s_state    = USB_UPG_WRITING;
}

void UsbUpgrade::Tick(void)
{
    // ---- 阶段 1：分块读取 U盘固件 -> 擦除/烧写备份区 ----
    if (s_state == USB_UPG_WRITING && s_stage == 1) {
        // 每帧处理的块数（见 USB_UPG_CHUNKS_PER_TICK 说明）
        for (uint32_t blk = 0; blk < USB_UPG_CHUNKS_PER_TICK && s_off < s_expLen; blk++) {
            uint32_t chunk = s_expLen - s_off;
            if (chunk > 4096) chunk = 4096;

            UINT br = 0;
            FRESULT res = f_read(&s_fwFp, s_buf, chunk, &br);
            if (res != FR_OK || br != chunk) {
                f_close(&s_fwFp); s_fwOpen = false;
                s_err = 1; s_state = USB_UPG_FAIL; return;
            }

            uint32_t page = s_dstAddr + s_off;
            fmc_unlock();
            fmc_flag_clear(FMC_FLAG_END | FMC_FLAG_OPERR | FMC_FLAG_WPERR
                           | FMC_FLAG_PGMERR | FMC_FLAG_PGSERR);
            if (FMC_READY != fmc_page_erase(page)) {
                fmc_lock(); f_close(&s_fwFp); s_fwOpen = false;
                s_err = 2; s_state = USB_UPG_FAIL; return;
            }
            uint32_t nwords = (chunk + 3u) / 4u;
            bool ok = true;
            for (uint32_t w = 0; w < nwords; w++) {
                if (FMC_READY != fmc_word_program(page + w * 4u,
                        *(const uint32_t *)(&s_buf[w * 4u]))) {
                    ok = false; break;
                }
            }
            fmc_lock();
            if (!ok) { f_close(&s_fwFp); s_fwOpen = false; s_err = 2; s_state = USB_UPG_FAIL; return; }

            s_off     += chunk;
            s_written += chunk;
            s_progress = (uint8_t)((s_written * 100ull) / s_expLen);
        }

        if (s_off >= s_expLen) {
            f_close(&s_fwFp); s_fwOpen = false;
            s_progress = 100;
            s_state = USB_UPG_VERIFYING;
            s_stage = 2;
        }
        return;
    }

    // ---- 阶段 2：对整个目标区做 SHA256 校验 ----
    if (s_state == USB_UPG_VERIFYING && s_stage == 2) {
        char result[65];
        gd32_sha256((const uint8_t *)s_dstAddr, s_expLen, result);
        if (!sha_match(result, s_shaRec)) {
            s_err = 3; s_state = USB_UPG_FAIL; return;
        }

        if (s_mode == USB_UPG_MODE_FONT) {
            /* 字库：暂存区(FONT_STAGE_BASE) 已校验通过，运行字库区至此一个字节都没被动过。
               下一帧再执行"暂存区 -> 运行字库区"的搬运（阶段 3），搬运期间不访问 U 盘。 */
            s_stage = 3;
            return;
        }

        // 固件：校验通过，写入升级标志 + 文件长度（包数），与 4G 升级路径完全一致
        uint32_t flag[3] = { USB_UPG_FLAG_0, USB_UPG_FLAG_1, USB_UPG_FLAG_2 };
        write_to_backup_sram(USB_UPG_FLAG_SLOT, flag, 3);
        // 设备端换算：字节数 -> 包数（每包 1024 字节），供 BOOT 拷贝
        uint32_t pack = (s_expLen + 1023u) / 1024u;
        write_to_backup_sram(USB_UPG_LEN_SLOT, &pack, 1);

        s_state = USB_UPG_OK;
        SoftReset();   // 重启进入 BOOT 拷贝
        return;
    }

    // ---- 阶段 3（仅字库）：暂存区 -> 运行字库区 搬运 + 刷新运行字模指针 ----
    if (s_state == USB_UPG_VERIFYING && s_stage == 3) {
        if (!FontStageMoveToRun(s_expLen)) {   // 公共实现：搬运 + 回读比对（UpgradeCode.cpp）
            s_err = 4; s_state = USB_UPG_FAIL; return;
        }
        // 搬运完成：刷新运行字模指针（与串口/4G 字库升级一致），不写标志、不重启、持久生效
        FontRunPtrRefresh();
        s_state = USB_UPG_FONT_OK;   // 字库成功（不重启）
        return;
    }
}
