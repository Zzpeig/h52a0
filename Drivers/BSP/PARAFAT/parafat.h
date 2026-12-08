
#include "./SYSTEM/sys/sys.h"

#ifndef __PARAFAT_H
#define __PARAFAT_H

#define   FLOAT_VOLTAGE  1
#define EQUALLY_VOLTAGE  2
#define BATTERY_CAPACITY 3


#define FLASH_OK (int8_t)0
#define FLASH_ERASE_FAULT    						(int8_t)-1
#define FLASH_SET_FLAG_FAULT 						(int8_t)-2
#define FLASH_SET_ERASE_TIMES_FAULT   	(int8_t)-3
#define FLASH_SET_VAULE_OUT_RANGE 			(int8_t)-4
#define FLASH_SET_INVALID_FALG_FAULT    (int8_t)-6
#define FLASH_SET_DATA_FAULT            (int8_t)-7
#define FLASH_OUT_RANGE                 (int8_t)-9
#define FLASH_CRC_FAULT                 (int8_t)-11
#define FLASH_REFOMAT_FAULT             (int8_t)-15


#define GET_PARA_OK (int8_t)1
#define SET_PARA_OK (int8_t)2
#define PARA_TYPE_OUT_RANGE  (int8_t)-5
#define PARA_NO_FIND         (int8_t)-8

#define PARA_RAM_OUT_RANGE     (int8_t)-10
#define PARA_RAM_IS_NOT_RRADY  (int8_t)-12
#define PARA_RAM_NULL          (int8_t)-13
#define PARA_RAM_NOT_ENOUGH    (int8_t)-14
#define PARA_RAM_OVERFLOW      (int8_t)-16



// 定义枚举类型
typedef enum {
    PARAM_TYPE_1_BYTE = 1,
    PARAM_TYPE_2_BYTE = 2,
    PARAM_TYPE_4_BYTE = 4
} ParamType;


typedef struct
{
 uint16_t paraname;
 uint8_t  Type;
 uint16_t Raddr;
 int16_t Faddr;//在flash中的位置
} ParaTableEntry;


// 内存块结构体
typedef struct {
    uint8_t *start;
    uint16_t size;
    uint16_t used;
} MemoryBlock;


// 封装 FMC 解锁和锁定操作
typedef int8_t (*FmcOperation)(void* args);

// 向 Flash 写入数据的通用函数 参数封装
typedef struct {
    uint32_t address;
    union {
        uint32_t data32;
        uint8_t data8;
    };
    uint8_t is32bit;
} WriteFlashArgs;


// 保存参数到Flash 参数封装
typedef struct {
    uint16_t paraname;
    uint32_t data;
} SaveParaToFlashArgs;

int8_t initParaData(void);
int8_t increatePara(uint16_t paraname,ParamType type,uint32_t val);
int8_t loadParaFromFlash(void);

	

int8_t getPara(uint16_t paraname,void * para);


int8_t setPara(uint16_t paraname, uint32_t val, uint32_t min=0 , uint32_t max = 0xFFFFFFFF); 
  
int8_t fmc_operation_with_lock(FmcOperation operation, void* args);
int8_t paraFlashErase(void* args);

int8_t reFormatFlash(uint32_t * rambuf, uint16_t buffer_size);

extern uint16_t validRecordCount;




#endif