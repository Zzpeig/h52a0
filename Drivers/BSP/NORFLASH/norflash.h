/************************************************ 
* WKS GD32F470ZIT6核心板
* NOR FLASH(25QXX) 驱动代码  
* 版本：V1.0								  
************************************************/	

#ifndef __norflash_H
#define __norflash_H

#include "./SYSTEM/sys/sys.h"
#include "FreeRTOS.h"              // 新增：递归互斥量 + xTaskGetSchedulerState
#include "semphr.h"                // 新增：xSemaphoreCreateRecursiveMutex / TakeRecursive / GiveRecursive
#include "task.h"                  // 新增：xTaskGetSchedulerState（判断调度器是否已启动）

extern SemaphoreHandle_t g_norflash_spi_mutex;   // 新增：SPI4 全局递归互斥量（保护 norflash_* 全部访问）


/* NORFLASH 片选信号 */
#define NORFLASH_CS(x)      do{  \
                                if(x) { \
                                    __enable_irq();  /* 拉高片选时，恢复中断 */ \
                                    gpio_bit_write(GPIOF, GPIO_PIN_6, SET); \
                                } else { \
                                    gpio_bit_write(GPIOF, GPIO_PIN_6, RESET); \
																	   __disable_irq(); /* 拉低片选时，关闭中断 */ \
                                } \
                            }while(0)    


/* FLASH芯片列表 */
#define W25Q80      0XEF13          /* W25Q80   芯片ID */
#define W25Q16      0XEF14          /* W25Q16   芯片ID */
#define W25Q32      0XEF15          /* W25Q32   芯片ID */
#define W25Q64      0XEF16          /* W25Q64   芯片ID */
#define W25Q128     0XEF17          /* W25Q128  芯片ID */
#define W25Q256     0XEF18          /* W25Q256  芯片ID */
#define BY25Q64     0X6816          /* BY25Q64  芯片ID */
#define BY25Q128    0X6817          /* BY25Q128 芯片ID */
#define NM25Q64     0X5216          /* NM25Q64  芯片ID */
#define NM25Q128    0X5217          /* NM25Q128 芯片ID */

extern uint16_t g_norflash_type;    /* 定义FLASH芯片型号 */
 
/* 指令表 */
#define FLASH_WriteEnable           0x06 
#define FLASH_WriteDisable          0x04 
#define FLASH_ReadStatusReg1        0x05 
#define FLASH_ReadStatusReg2        0x35 
#define FLASH_ReadStatusReg3        0x15 
#define FLASH_WriteStatusReg1       0x01 
#define FLASH_WriteStatusReg2       0x31 
#define FLASH_WriteStatusReg3       0x11 
#define FLASH_ReadData              0x03 
#define FLASH_FastReadData          0x0B 
#define FLASH_FastReadDual          0x3B 
#define FLASH_FastReadQuad          0xEB  
#define FLASH_PageProgram           0x02 
#define FLASH_PageProgramQuad       0x32 
#define FLASH_BlockErase            0xD8 
#define FLASH_SectorErase           0x20 
#define FLASH_ChipErase             0xC7 
#define FLASH_PowerDown             0xB9 
#define FLASH_ReleasePowerDown      0xAB 
#define FLASH_DeviceID              0xAB 
#define FLASH_ManufactDeviceID      0x90 
#define FLASH_JedecDeviceID         0x9F 
#define FLASH_Enable4ByteAddr       0xB7
#define FLASH_Exit4ByteAddr         0xE9
#define FLASH_SetReadParam          0xC0 
#define FLASH_EnterQPIMode          0x38
#define FLASH_ExitQPIMode           0xFF



#define NORFLASH_SECTOR_SIZE    4096U
#define NORFLASH_MAX_ADDR       0x1000000U //16*1024*1024 16M
#define NORFLASH_WRITE_TIMEOUT  500U

#define NORFLASH_OK          0   // 写入成功
#define NORFLASH_WRITE_PARAM_ERR  -1   // 参数错误
#define NORFLASH_WRITE_ERASE_ERR  -2   // 扇区擦除失败
#define NORFLASH_WRITE_IO_ERR     -3   // 读写操作失败
#define NORFLASH_WRITE_VERIFY_ERR -4   // 数据校验失败
#define NORFLASH_WRITE_BACKUP_ERR -5   // 数据备份失败
#define NORFLASH_TIMEOUT_ERR       -6   //访问超时
#define NORFLASH_READ_IO_ERR      -7   //读错误  
#define NORFLASH_OP_ERR           -8   //访问错误
#define NORFLASH_ADDR_ERR         -9   //flash地址错误
#define NORFLASH_PARAM_ERR        -10  //参数错误
#define NORFLASH_WRITE_PROTECT_ERR -11 //写保护
#define NORFLASH_ENABLE_ERR        -12 //保能错误

/* 静态函数 */
static int8_t norflash_wait_busy(uint32_t out_time = 0xffffff);               /* 等待空闲 */
static int8_t norflash_send_address(uint32_t address);/* 发送地址 */
static int8_t norflash_status_ok(void);

/* 普通函数 */
int8_t norflash_init(void);                   /* 初始化SPI NOR FLASH */
int16_t norflash_read_id(uint16_t *ret);            /* 读取FLASH ID */
int8_t norflash_write_enable(void);           /* 写使能 */
int8_t norflash_read_sr(uint8_t regno,uint8_t *ret = NULL);    /* 读取状态寄存器 */
int8_t norflash_write_sr(uint8_t regno,uint8_t sr);   /* 写状态寄存器 */

int8_t norflash_erase_chip(void);             /* 整片擦除 */
int8_t norflash_erase_sector(uint32_t saddr); /* 扇区擦除 */
int8_t norflash_read(uint8_t *pbuf, uint32_t addr, uint16_t datalen);     /* 读取flash */
//int8_t norflash_write(uint8_t *pbuf, uint32_t addr, uint16_t datalen);    /* 写入flash */

//int8_t norflash_write_page(uint8_t *pbuf, uint32_t addr, uint16_t datalen);    /* 写入page */
//int8_t norflash_write_nocheck(uint8_t *pbuf, uint32_t addr, uint16_t datalen); /* 写flash,不带擦除 */
int8_t norflash_write_16Byte(uint8_t *pbuf, uint32_t addr, uint16_t datalen);/*最多写16个字节，写数据前进行写入检查*/
#endif















