#ifndef __USB_UPGRADE_H
#define __USB_UPGRADE_H

#include <stdint.h>

// 升级类型（菜单"应用/字库"二选一，对应 DISPLAY_BUFF(5) 的值）
enum UsbUpgradeMode {
    USB_UPG_MODE_FW   = 0,  // 应用（固件）
    USB_UPG_MODE_FONT = 1   // 字库
};

// 升级状态（索引对应 MenuItem.cpp 中的 usbUpgradeStateList 字符串表）
enum UsbUpgradeState {
    USB_UPG_IDLE      = 0,  // 就绪
    USB_UPG_NO_DISK   = 1,  // U盘未挂载
    USB_UPG_NO_SHA    = 2,  // 缺少/无法读取 sha256.bin(或 sha256_font.bin)
    USB_UPG_NO_FW     = 3,  // 缺少 GD32F470.bin(或 font.bin)
    USB_UPG_SIZE_ERR  = 4,  // 文件大小与 sha256 不符
    USB_UPG_WRITING   = 5,  // 烧写中
    USB_UPG_VERIFYING = 6,  // 校验中
    USB_UPG_OK        = 7,  // 固件成功（即将重启）
    USB_UPG_FAIL      = 8,  // 失败
    USB_UPG_OPEN_ERR  = 9,  // 打开文件失败
    USB_UPG_FONT_OK   = 10  // 字库成功（刷新字模，不重启）
};

class UsbUpgrade {
public:
    static void Start(uint8_t mode);
    static void Tick(void);
    static void Reset(void);
    static UsbUpgradeState GetState(void) { return s_state; }
    static uint8_t  GetProgress(void)     { return s_progress; }
    static uint8_t  GetErrCode(void)      { return s_err; }
private:
    static UsbUpgradeState s_state;
    static uint8_t  s_progress;   // 0~100
    static uint8_t  s_err;        // 失败码
    static uint8_t  s_mode;       // USB_UPG_MODE_FW / USB_UPG_MODE_FONT
    static uint32_t s_dstAddr;    // Flash 目标地址（固件=FLASH_BACKUP_START / 字库=FONT_DATA_BASE）
    static uint32_t s_maxSize;    // 该模式允许的最大文件字节数
    static uint32_t s_expLen;     // 期望字节数
    static uint32_t s_written;    // 已写入字节数
    static uint32_t s_off;        // 当前文件偏移
    static uint8_t  s_stage;      // 0=未开始 1=烧写 2=校验
};

#endif // __USB_UPGRADE_H
