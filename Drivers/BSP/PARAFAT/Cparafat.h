#ifndef __CPARAFAT_H
#define __CPARAFAT_H

#include "./SYSTEM/sys/sys.h"
#include <functional>
#include "FreeRTOS.h"
#include "semphr.h"


#define TOTAL_PARA_COUNT 511    //总记录条数
#define TOTAL_PARA_SIZE  1024   //缓冲内存大小
#define MAX_PARA_RECORD  511    //最大记录数
#define MIN_VALID_PARANAME 1  //最小有效记录名
#define MAX_VALID_PARANAME 250 //最大有效记录名

#define FLAG_LENTH        8
#define PARAM_RECORD_SIZE 8
#define DATA_OFFSET 0
#define VALID_FLAG_OFFSET 7
#define CRC_OFFSET 6
#define PARAM_DATA_SIZE 6

#define FLASH_PARA 0x8080000   //参数记起始位置
#define FLASH_PARA_START 0x8080008   //第一条记录位置
#define FLASH_PARA_END   0x8080FFF   //最后条记录位置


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

#define PARA__RAM_NULL_OK (int8_t)3
#define PARA_RAM_OUT_RANGE     (int8_t)-10
#define PARA_RAM_IS_NOT_RRADY  (int8_t)-12
#define PARA_RAM_NULL          (int8_t)-13
#define PARA_RAM_NOT_ENOUGH    (int8_t)-14
#define PARA_RAM_OVERFLOW      (int8_t)-16
#define PARA_RAM_INIT_FAULT    (int8_t)-17


// 参数类型
typedef enum {
    PARAM_TYPE_1_BYTE = 1,
    PARAM_TYPE_2_BYTE = 2,
    PARAM_TYPE_4_BYTE = 4
} ParamType;

//参数记录结构
typedef struct
{
    uint16_t paraname;
    uint8_t  Type;
    uint16_t Raddr;
    int16_t Faddr; // 记录flash位置
} ParaTableEntry;

//记录内存块
typedef struct {
    uint8_t *start;
    uint16_t size;
    uint16_t used;
} MemoryBlock;

//Flash 操作Flash回调函数
typedef int8_t (*FmcOperation)(void* args);

// Flash统一接口
typedef struct {
    uint32_t address;
    union {
        uint32_t data32;
        uint8_t data8;
    };
    uint8_t is32bit;
} WriteFlashArgs;

// 内存转Flash结构
typedef struct {
    uint16_t paraname;
    uint32_t data;
} SaveParaToFlashArgs;

//参数文件结构
class ParaFat {
public:
    ParaFat();  // 
    ~ParaFat(); //

    int8_t initParaData(uint32_t _flashaddr,void *paratable, void *ramtable);
    int8_t increatePara(uint16_t paraname, ParamType type, uint32_t val);
    int8_t loadParaFromFlash(void);
    int8_t getPara(uint16_t paraname, void * para);
   // int8_t setPara(uint16_t paraname, uint32_t val, uint32_t min = 0, uint32_t max = 0xFFFFFFFF);

    int8_t setPara(uint16_t paraname, uint32_t val, uint8_t position = 0, uint8_t type = 4);
    // position: type=1→0/1/2/3, type=2→0=高16/1=低16, type=4→固定0
    // type:     1=uint8_t, 2=uint16_t, 4=uint32_t
    int8_t commitDirtyParams(void);  // batch flush all dirty params to Flash
    void   tickCommitCountdown(void); // called every 1s from getAdTask
    int8_t ErasePara(void);

    int8_t reFormatFlash(uint32_t * rambuf, uint16_t buffer_size);

    uint16_t getValidRecordCount() const;

    void   setOpLogNamespace(uint8_t ns) { m_opLogNs = ns; }
    void   setOpLogEnabled(bool en)      { m_opLogEnabled = en ? 1 : 0; }
    

private:


    ParaTableEntry *gparatable;
    uint8_t *ramparatable;
    uint8_t ramIsReady;
    uint16_t ramPoint;   //内存指针
    uint16_t flashPoint; // flash 指针
    uint16_t totalrecord; // 总记录数
    uint16_t invalidRecordCount;
    uint16_t validRecordCount;
    uint16_t validaLoadCount;//有效加载数
    uint32_t erasetims;

    uint32_t flashaddr;

    uint8_t m_opLogNs;        // 操作日志命名空间标签（OPLOG_NS_*）
    uint8_t m_opLogEnabled;   // 1=写操作日志, 0=不写

    mutable SemaphoreHandle_t m_mutex;

    // Dirty-flag write-back cache
    #define COMMIT_TIMEOUT_S 30
    uint64_t m_dirty_map[8];       // 512-bit bitmap for up to 511 params
    volatile uint32_t m_commit_countdown; // seconds until auto-commit (0=idle)
    #define DIRTY_SET(id)   (m_dirty_map[(id)>>6] |=  (1ULL << ((id) & 63)))
    #define DIRTY_CLEAR(id) (m_dirty_map[(id)>>6] &= ~(1ULL << ((id) & 63)))
    #define DIRTY_GET(id)   (m_dirty_map[(id)>>6] &   (1ULL << ((id) & 63)))
    #define DIRTY_ANY()                                         \
        (m_dirty_map[0] | m_dirty_map[1] | m_dirty_map[2] | m_dirty_map[3] | \
         m_dirty_map[4] | m_dirty_map[5] | m_dirty_map[6] | m_dirty_map[7])

    // RAII guard: auto-unlock on scope exit (handles early returns)
    struct ScopedLock {
        SemaphoreHandle_t h;
        ScopedLock(SemaphoreHandle_t mtx) : h(mtx) {
            if (h) xSemaphoreTakeRecursive(h, portMAX_DELAY);
        }
        ~ScopedLock() {
            if (h) xSemaphoreGiveRecursive(h);
        }
    };

    MemoryBlock block_4byte;  // all params use 4-byte block only
	  
	
	 
	 int8_t fmc_operation_with_lock(FmcOperation operation, void* args);
	 int8_t setParaToFlash(void* args); 
	 int8_t checkParaValid(uint16_t paraname, int16_t * id);
   uint8_t crc8(const uint8_t* data, uint32_t length); 
   int16_t findParaTable(uint16_t paraname);
	 int8_t reFormatFlashInClass(void);
	
	
	 void storeValue(MemoryBlock *block, ParamType type, uint32_t val, uint16_t offset);
	 void initParaInfo(ParaTableEntry *entry, uint16_t paraname, ParamType type, MemoryBlock *current_block);
	 void markParameterInvalid(uint16_t fpoint);
	
	 int8_t check_memory_range(uint16_t addr, uint8_t size); 
	 int8_t allocateMemorySpaces();	
	 int8_t checkValueRange(uint32_t val, uint32_t min, uint32_t max);
   int8_t memerycheck(void);
};

extern ParaFat parafat;

/* ── P2 门面：参数读写统一入口（2026-09-29）──
   新代码优先使用这两个函数而非直接引用实例；语义与成员函数一致，内部走现有互斥。
   （BSP 服务层则应使用 ParaAccess.h 注入，不引用本实例。） */
inline int8_t ParaGet(uint16_t paraname, void *para) { return parafat.getPara(paraname, para); }
inline int8_t ParaSet(uint16_t paraname, uint32_t val, uint8_t position = 0, uint8_t type = 4)
{ return parafat.setPara(paraname, val, position, type); }


#endif // __CPARAFAT_H

