/*!
    \file    usbh_usr.c
    \brief   user application layer for USBFS host-mode MSC class operation

    \version 2022-04-26, V2.0.0, demo for GD32F4xx
*/

/*
    Copyright (c) 2022, GigaDevice Semiconductor Inc.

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

#include <string.h>
#include <stdio.h>
#include "usbh_usr.h"
#include "drv_usb_hw.h"
#include "ff.h"
#include "usbh_msc_core.h"
#include "usbh_msc_scsi.h"
#include "usbh_msc_bbb.h"

int32_t ExportAlarmLogsToUsbTxt(const char *path);
int32_t ExportRunLogToUsbTxt(const char *path);
int32_t ExportEventLogToUsbTxt(const char *path);
int32_t ExportParaOpLogToUsbTxt(const char *path);
int32_t ExportParafatToUsbBin(const char *path);
int32_t ExportPeakToUsbBin(const char *path);
int32_t ExportPduToUsbBin(const char *path);

extern uint8_t g_usb_export_type;
extern volatile uint8_t g_peak_bin_present;
extern volatile uint8_t g_parafat_bin_present;
extern volatile uint8_t g_pdu_bin_present;
extern volatile uint8_t g_usb_export_trigger;
extern volatile uint8_t g_usb_mounted;
extern volatile uint8_t g_usb_need_replug;
#if defined(__CC_ARM) || defined(__ARMCC_VERSION)
#define USBH_WEAK __weak
#elif defined(__GNUC__)
#define USBH_WEAK __attribute__((weak))
#else
#define USBH_WEAK
#endif

/* Fallback board hooks when gd32f470v_start.c is not linked in this target. */
USBH_WEAK void gd_eval_led_init(led_typedef_enum led_num)
{
    (void)led_num;
}

USBH_WEAK void gd_eval_led_on(led_typedef_enum led_num)
{
    (void)led_num;
}
USBH_WEAK void gd_eval_key_init(key_typedef_enum key_num, keymode_typedef_enum key_mode)
{
    (void)key_num;
    (void)key_mode;
}


USBH_WEAK uint8_t gd_eval_key_state_get(key_typedef_enum key)
{
    (void)key;
    return RESET;
}

extern usb_core_driver usbh_core;
extern usbh_host usb_host;

FATFS fatfs;
FIL file;

volatile uint8_t line_idx = 0;
volatile uint8_t usbh_usr_application_state = USBH_USR_FS_INIT;
static volatile uint8_t s_alarm_log_export_done = 0U;
static volatile uint8_t s_done_printed = 0U;
static volatile int32_t s_alarm_log_export_result = -127;

/*  points to the DEVICE_PROP structure of current device */
usbh_user_cb usr_cb =
{
    usbh_user_init,
    usbh_user_deinit,
    usbh_user_device_connected,
    usbh_user_device_reset,
    usbh_user_device_disconnected,
    usbh_user_over_current_detected,
    usbh_user_device_speed_detected,
    usbh_user_device_desc_available,
    usbh_user_device_address_assigned,
    usbh_user_configuration_descavailable,
    usbh_user_manufacturer_string,
    usbh_user_product_string,
    usbh_user_serialnum_string,
    usbh_user_enumeration_finish,
    usbh_user_userinput,
    usbh_usr_msc_application,
    usbh_user_device_not_supported,
    usbh_user_unrecovered_error
};

static uint8_t explore_disk     (char* path, uint8_t recu_level);

/*!
    \brief      user operation for host-mode initialization
    \param[in]  none
    \param[out] none
    \retval     none
*/
void usbh_user_init(void)
{
    static uint8_t startup = 0U;

    if (0U == startup) {
        startup = 1U;

        printf("[USB] Host Init OK\r\n");

        /* configure the LEDs and KEYs*/
        gd_eval_led_init(LED2);
        gd_eval_key_init(KEY_USER, KEY_MODE_GPIO);
    }
}

/*!
    \brief      deinitialize user state and associated variables
    \param[in]  none
    \param[out] none
    \retval     none
*/
void usbh_user_deinit(void)
{
    usbh_usr_application_state = USBH_USR_FS_INIT;
    s_alarm_log_export_done = 0U;
    s_alarm_log_export_result = -127;
    s_done_printed = 0U;
    g_usb_mounted = 0U;
}

/*!
    \brief      user operation for device attached
    \param[in]  none
    \param[out] none
    \retval     none
*/
void usbh_user_device_connected(void)
{
    printf("[USB] Device Connected\r\n");
    s_alarm_log_export_done = 0U;
    s_alarm_log_export_result = -127;
    s_done_printed = 0U;
    g_peak_bin_present     = 0U;   // 重新挂载前先清零
    g_parafat_bin_present  = 0U;
    g_pdu_bin_present      = 0U;
    g_usb_mounted          = 0U;   // 重新挂载前先清零
    g_usb_need_replug      = 0U;   // 重插后清除"请重插"提示
}

/*!
    \brief      user operation when unrecovered error happens
    \param[in]  none
    \param[out] none
    \retval     none
*/
void usbh_user_unrecovered_error (void)
{
    printf("[USB] Unrecovered Error!\r\n");
}

/*!
    \brief      user operation for device disconnect event
    \param[in]  none
    \param[out] none
    \retval     none
*/
void usbh_user_device_disconnected (void)
{
    printf("[USB] Device Disconnected\r\n");
    s_alarm_log_export_done = 0U;
    s_alarm_log_export_result = -127;
    s_done_printed = 0U;
    g_peak_bin_present    = 0U;   // 拔出后无 peak.bin
    g_parafat_bin_present = 0U;
    g_pdu_bin_present     = 0U;
    g_usb_mounted         = 0U;   // 拔出后未挂载
}

/*!
    \brief      user operation for reset USB Device
    \param[in]  none
    \param[out] none
    \retval     none
*/
void usbh_user_device_reset(void)
{
}

/*!
    \brief      user operation for detecting device speed
    \param[in]  device_speed: device speed
    \param[out] none
    \retval     none
*/
void usbh_user_device_speed_detected(uint32_t device_speed)
{
    printf("[USB] Speed Detected: %s\r\n",
           (1U == device_speed) ? "Full Speed(12M)" : "Low Speed(1.5M)");
}

/*!
    \brief      user operation when device descriptor is available
    \param[in]  device_desc: device descriptor
    \param[out] none
    \retval     none
*/
void usbh_user_device_desc_available(void *device_desc)
{
    (void)device_desc;
    printf("[USB] Device Descriptor OK\r\n");
}

/*!
    \brief      usb device is successfully assigned the address 
    \param[in]  none
    \param[out] none
    \retval     none
*/
void usbh_user_device_address_assigned(void)
{
    printf("[USB] Address Assigned\r\n");
}

/*!
    \brief      user operation when configuration descriptor is available
    \param[in]  cfg_desc: pointer to configuration descriptor
    \param[in]  itf_desc: pointer to interface descriptor
    \param[in]  ep_desc: pointer to endpoint descriptor
    \param[out] none
    \retval     none
*/
void usbh_user_configuration_descavailable(usb_desc_config *cfg_desc,
                                           usb_desc_itf *itf_desc,
                                           usb_desc_ep *ep_desc)
{
    (void)cfg_desc;
    (void)itf_desc;
    (void)ep_desc;
    printf("[USB] Config Descriptor OK\r\n");
}

/*!
    \brief      user operation when manufacturer string exists
    \param[in]  manufacturer_string: manufacturer string of usb device
    \param[out] none
    \retval     none
*/
void usbh_user_manufacturer_string(void *manufacturer_string)
{
    printf("[USB] Manufacturer: %s\r\n", (char *)manufacturer_string);
}

/*!
    \brief      user operation when product string exists
    \param[in]  product_string: product string of usb device
    \param[out] none
    \retval     none
*/
void usbh_user_product_string(void *product_string)
{
    printf("[USB] Product: %s\r\n", (char *)product_string);
}

/*!
    \brief      user operation when serialNum string exists
    \param[in]  serial_num_string: serialNum string of usb device
    \param[out] none
    \retval     none
*/
void usbh_user_serialnum_string(void *serial_num_string)
{
    printf("[USB] Serial: %s\r\n", (char *)serial_num_string);
}

/*!
    \brief      user response request is displayed to ask for application jump to class
    \param[in]  none
    \param[out] none
    \retval     none
*/
void usbh_user_enumeration_finish(void)
{
    printf("[USB] Enumeration Finished\r\n");
}

/*!
    \brief      user operation when device is not supported
    \param[in]  none
    \param[out] none
    \retval     none
*/
void usbh_user_device_not_supported(void)
{
    printf("[USB] Device Not Supported!\r\n");
}

/*!
    \brief      user action for application state entry
    \param[in]  none
    \param[out] none
    \retval     user response for user key
*/
usbh_user_status usbh_user_userinput(void)
{
    usbh_user_status usbh_usr_status = USR_IN_NO_RESP;

    /*key user is in polling mode to detect user action */
    if (RESET == gd_eval_key_state_get(KEY_USER)) {
        usbh_usr_status = USR_IN_RESP_OK;
    }

    printf("[USB] UserInput=%d (0:NoResp 1:OK)\r\n", (int)usbh_usr_status);
    return usbh_usr_status;
}

/*!
    \brief      user operation for device overcurrent detection event
    \param[in]  none
    \param[out] none
    \retval     none
*/
void usbh_user_over_current_detected (void)
{
}

/*!
    \brief      demo application for mass storage
    \param[in]  none
    \param[out] none
    \retval     status
*/
int usbh_usr_msc_application(void)
{
    switch(usbh_usr_application_state)
    {
        case USBH_USR_FS_INIT:
            /* initializes the file system*/
            printf("[USB] Mounting FAT FS...\r\n");
            if (FR_OK != f_mount(&fatfs, "0:/", 0)) {
                printf("[USB] Mount FAILED!\r\n");
                return(-1);
            }
            printf("[USB] Mount OK\r\n");
            g_usb_mounted = 1U;   // U盘已挂载

            // 检测 U盘根目录是否存在 peak.bin / parafat.bin
            {
                FILINFO fno;
                g_peak_bin_present     = (FR_OK == f_stat("0:/peak.bin",    &fno)) ? 1U : 0U;
                g_parafat_bin_present  = (FR_OK == f_stat("0:/parafat.bin", &fno)) ? 1U : 0U;
                g_pdu_bin_present      = (FR_OK == f_stat("0:/pdu.bin",     &fno)) ? 1U : 0U;
            }

            usbh_usr_application_state = USBH_USR_FS_READLIST;
            break;

        case USBH_USR_FS_READLIST:
            printf("[USB] Reading root dir...\r\n");
            explore_disk("0:/", 1);
            line_idx = 0;
            printf("[USB] Dir scan done\r\n");
            usbh_usr_application_state = USBH_USR_FS_DEMOEND;
            break;

        case USBH_USR_FS_WRITEFILE:
            usb_mdelay(100U);
            if (0U == s_alarm_log_export_done) {
                switch (g_usb_export_type) {
                    case 0:
                        printf("[USB] Exporting alarm logs to 0:/alarm.csv...\r\n");
                        s_alarm_log_export_result = ExportAlarmLogsToUsbTxt("0:/alarm.csv");
                        break;
                    case 1:
                        printf("[USB] Exporting run log to 0:/runlog.csv...\r\n");
                        s_alarm_log_export_result = ExportRunLogToUsbTxt("0:/runlog.csv");
                        break;
                    case 2:
                        printf("[USB] Exporting event log to 0:/eventlog.csv...\r\n");
                        s_alarm_log_export_result = ExportEventLogToUsbTxt("0:/eventlog.csv");
                        break;
                    case 3:
                        printf("[USB] Exporting paraop log to 0:/paraop.csv...\r\n");
                        s_alarm_log_export_result = ExportParaOpLogToUsbTxt("0:/paraop.csv");
                        break;
                    case 4:
                        printf("[USB] Exporting parafat flash to 0:/parafat.bin...\r\n");
                        s_alarm_log_export_result = ExportParafatToUsbBin("0:/parafat.bin");
                        break;
                    case 5:
                        printf("[USB] Exporting peak flash to 0:/peak.bin...\r\n");
                        s_alarm_log_export_result = ExportPeakToUsbBin("0:/peak.bin");
                        break;
                    case 6:
                        printf("[USB] Exporting PDU flash to 0:/pdu.bin...\r\n");
                        s_alarm_log_export_result = ExportPduToUsbBin("0:/pdu.bin");
                        break;
                    default:
                        printf("[USB] Unknown export type %d\r\n", (int)g_usb_export_type);
                        s_alarm_log_export_result = -1;
                        break;
                }
                s_alarm_log_export_done = 1U;
                if (s_alarm_log_export_result < 0) {
                    printf("[USB] Export FAILED, code=%d\r\n", (int)s_alarm_log_export_result);
                } else {
                    printf("[USB] Export OK, %d records written\r\n", (int)s_alarm_log_export_result);
                    /* 刚导出完 BIN 文件(4=parafat/5=peak/6=pdu)：立即重扫根目录刷新"存在标志"，
                       使同一次插盘周期内即可进入导入页做导入，无需拔插 U 盘 */
                    if (g_usb_export_type >= 4U) {
                        FILINFO fno;
                        g_peak_bin_present    = (FR_OK == f_stat("0:/peak.bin",    &fno)) ? 1U : 0U;
                        g_parafat_bin_present = (FR_OK == f_stat("0:/parafat.bin", &fno)) ? 1U : 0U;
                        g_pdu_bin_present     = (FR_OK == f_stat("0:/pdu.bin",     &fno)) ? 1U : 0U;
                        printf("[USB] bin present: peak=%d parafat=%d pdu=%d\r\n",
                               (int)g_peak_bin_present, (int)g_parafat_bin_present, (int)g_pdu_bin_present);
                    }
                }
            }
            usbh_usr_application_state = USBH_USR_FS_DEMOEND;
            break;
case USBH_USR_FS_DEMOEND:
            if (0U == s_done_printed) {
                printf("[USB] Done. U-disk ready.\r\n");
                s_done_printed = 1U;
            }
            /* 菜单触发导出请求：重置状态并跳回写文件状态 */
            if (g_usb_export_trigger) {
                g_usb_export_trigger = 0;
                s_alarm_log_export_done = 0U;
                s_alarm_log_export_result = -127;
                usbh_usr_application_state = USBH_USR_FS_WRITEFILE;
                printf("[USB] Export triggered by menu, type=%d\r\n", (int)g_usb_export_type);
                break;
            }
            gd_eval_led_on(LED2);
            break;

        default:
            break;
    }

    return(0);
}

/*!
    \brief      displays disk content
    \param[in]  path: pointer to root path
    \param[in]  recu_level: recursive level
    \param[out] none
    \retval     status
*/
static uint8_t explore_disk (char* path, uint8_t recu_level)
{
    FRESULT res;
    FILINFO fno;
    DIR dir;
    char *fn;

    res = f_opendir(&dir, path);

    if (res == FR_OK) {
        while (usbh_core.host.connect_status) {
            res = f_readdir(&dir, &fno);
            if (FR_OK != res || 0U == fno.fname[0]) {
                break;
            }

            if ('.' == fno.fname[0]) {
                continue;
            }

            fn = fno.fname;

            line_idx++;

            if (line_idx > 4) {
                line_idx = 0;
            }

            if (AM_DIR == fno.fattrib) {
            } else {
            }

            if ((AM_DIR == fno.fattrib) && (1U == recu_level)) {
                explore_disk(fn, 2);
            }
        }
    }

    return res;
}

