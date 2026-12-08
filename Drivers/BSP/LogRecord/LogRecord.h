#ifndef __LOGRECORD_H
#define __LOGRECORD_H

#include "gd32f4xx.h"
#include <string.h>
#include "./BSP/NORFLASH/norflash.h"
#include "FreeRTOS.h"   // 新增：taskYIELD（分步擦除让出 CPU）
#include "task.h"





/************************ 基础配置宏 ************************/
#define LOG_MIN_SIZE      10U        // 日志最少总数（添加U避免符号扩展）
#define LOG_DEFAULT_SIZE  50000U     // 日志默认总数
#define LOG_MAX_SIZE      1000000U   // 日志最大总数
#define LOG_DATA_SIZE     14U        // 业务数据长度
#define LOG_CRC_SIZE      2U         // CRC校验长度
#define LOG_TOTAL_SIZE    (LOG_DATA_SIZE + LOG_CRC_SIZE) // 单条日志总长度（避免硬编码）
#define LOG_SECTOR_SIZE   4096U      // W25Q128扇区大小（标准4KB）
#define LOG_CTRL_SIZE     LOG_SECTOR_SIZE  // 控制块占用大小（1个扇区）
#define LOG_INIT_FLAG     0xA5A5U    // 初始化标记（添加U）
#define LOG_MARK_1         0x55U // 标记1
#define LOG_MARK_2         0xAAU // 标记2

/************************ 扇区偏移宏 ************************/
#define FIRST_REC_OFFSET   0U        // 扇区内第一条记录的偏移
#define LAST_REC_OFFSET    255U      // 扇区内最后一条记录的偏移（需确认是否匹配LOG_TOTAL_SIZE）
#define LOG_MARK_OFFSET    0U    // 日志标记位偏移（首字节）
/************************ 状态码宏 ************************/
#define LOG_WRITE_OK       0
#define LOG_READ_OK        0
#define LOG_CTRL_OK        0
#define LOG_ERASER_OK      0
#define LOG_NO_MEM         -1        // 修正笔误：MEN → MEM
#define LOG_CTRL_FIND_NO   -2
#define LOG_CTRL_INIT_FAULT -3
#define LOG_READ_FAULT     -4
#define LOG_WRITE_FAULT     -5
#define LOG_ERASER_FAULT    -6
#define LOG_READ_CRC_FAULT  -7
#define LOG_OVER_INDEX      -8
#define INVALID_FLAG       0xFF      // 无效/空标记（Flash擦除后默认值）

/************************ 控制块操作宏 ************************/
#define CTRL_BLOCK_DELAY   61U       // 延迟时间（添加U）
#define CTRL_BLOCK_SAVE    1U        // 控制块保存状态
#define CTRL_BLOCK_IDLE    0U        // 控制块空闲状态

/************************ CRC偏移宏 ************************/
#define LOG_CRC_OFFSET     14U       // CRC低字节偏移（对应LOG_DATA_SIZE）
#define LOG_CRC_OFFSET_H   15U       // CRC高字节偏移

/************************ 扇区状态枚举 ************************/
typedef enum {
    SECTOR_STATE_EMPTY,      // 空扇区（首尾全0xFF）
    SECTOR_STATE_NOT_FULL,   // 非空未写满
    SECTOR_STATE_FULL        // 满扇区
} SectorState;

/************************ 日志控制块结构 ************************/
typedef struct {
    uint32_t write_idx;      // 当前写入索引（对应扇区内的日志偏移）
    uint32_t valid_count;    // 有效日志数量
    uint32_t reserve;        // 预留字节（对齐用）
} LogCtrlBlock;  // 大小：12字节（3×uint32_t）

/************************ 控制块记录槽结构 ************************/
typedef struct {
    LogCtrlBlock ctrl_data;  // 控制块数据（12字节）
    uint8_t valid_flag;      // 有效标记（0x00=无效，0xFF=有效）
    uint8_t reserve;         // 预留字节（对齐用）
    uint16_t crc;            // 记录槽CRC（校验ctrl_data+valid_flag+reserve）
} LogCtrlSlot;   // 大小：16字节（12+1+1+2）

/************************ 控制块扇区配置宏（修正计算） ************************/
#define LOG_CTRL_SLOT_SIZE    sizeof(LogCtrlSlot)  // 记录槽大小（16字节，避免硬编码）
#define LOG_CTRL_SLOT_COUNT   ((LOG_SECTOR_SIZE / LOG_CTRL_SLOT_SIZE) - 1U)  // 控制块扇区内可存储的记录槽数量
// 计算：4096 / 16 -1 = 255个记录槽（剩余16字节预留）

uint16_t ModbusCRC(uint8_t *data,uint32_t len);

class LogRecord{

private:

    uint32_t total_log_bytes;  //日志需求日节数
    uint32_t logValidMax;     //最大有效日志数
	uint32_t logTotalMax;     //最志最大数
	uint32_t logBase;         //SPI Flash 日志基地址

	uint16_t logSectorValid;  //需求少有效扇区数
	uint16_t logPerSector;    //单扇区日志数
	uint16_t logSectorTotal;  //总日志扇区数
	uint16_t logCtrlSaveDelay;
  uint8_t  logFirstFlag;    //第一条记录标记
  uint8_t  logLastFlag;     //最后一条记录标记


	bool flash_read_error; // Flash读取异常标记（初始化=false）

	bool logInitOK;
	
	LogCtrlBlock logCtrl;
	
    uint8_t current_log_mark; // 当前日志写入标记（0x55/0xAA）
    bool is_mark_switched;    // 标记本轮是否已切换过标记（避免重复切换）
	
	    // 批量擦除日志扇区（新增核心方法）
		int8_t W25Q128_EraseSector(uint32_t sector_addr){
			
			  if( norflash_erase_sector(sector_addr/LOG_SECTOR_SIZE) != NORFLASH_OK){
			    return LOG_ERASER_FAULT;
				}
				return LOG_ERASER_OK;
    }	
		
		int8_t W25Q128_ReadData(uint32_t rec_addr, uint8_t *rec_buf, uint32_t size){
			
			   if(norflash_read(rec_buf, rec_addr, size)!=NORFLASH_OK){
					    return LOG_READ_FAULT;
				 }
			   return LOG_READ_OK;
    }

    int8_t W25Q128_PageProgram(uint32_t rec_addr, uint8_t *rec_buf, uint32_t size){
			
			  if (norflash_write_16Byte( rec_buf,  rec_addr,  size) !=NORFLASH_OK){
					   return LOG_WRITE_FAULT;
				}
			   return LOG_WRITE_OK;
    }			
			
   
	
	
	
	
public:
	

inline uint16_t GetLogNum(void){
	
			return logCtrl.write_idx;
}

inline uint32_t GetValidCount(void) {   // 新增
    return logCtrl.valid_count;
}

	
	int8_t EraseAllLogSectors() {
        // 遍历所有日志扇区（从logBase开始，共logSectorTotal个扇区）
        for (uint16_t i = 0; i < logSectorTotal; i++) {
            uint32_t sector_addr = logBase + i * LOG_SECTOR_SIZE;
            // 擦除单个扇区，失败则返回错误
            if (W25Q128_EraseSector(sector_addr) != NORFLASH_OK) {
                return LOG_CTRL_INIT_FAULT;
            }
            // 每擦完一个扇区让出 CPU（改动 D：消除 ScreenTask 长时间忙等冻界面，
            // 让 getAdTask/keyScanTask 可插空运行；写入靠 norflash 层递归锁正确排队）
            // 仅调度器运行后 yield；裸跑初始化阶段无其它任务，跳过避免误触 PendSV。
            if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
                taskYIELD();
            }
 
        }
        return LOG_CTRL_OK;
    }
		
		uint16_t Log_CalcCRC(uint8_t *data, uint32_t len) {
			    
			   return ModbusCRC(data,len);
			
		}


    LogRecord();
   ~LogRecord();
    int8_t LogInit(uint32_t base,uint32_t logSize = LOG_MIN_SIZE);


	int8_t Log_Write( uint8_t *log_data);
	int8_t Log_Read(uint32_t index,uint8_t *log_data);
	
	int32_t sector_to_addr(int32_t sector);
	int32_t record_to_addr(int32_t sector, uint32_t offset);
  bool is_record_empty(int32_t sector, uint32_t offset);
	   bool is_all_0xff(const uint8_t *buf, uint32_t len);
       bool is_record_valid(int32_t sector, uint32_t offset);
	uint8_t get_sector_record_flag(int32_t sector, uint32_t rec_offset);
	uint8_t get_latest_round_flag(void);
	int32_t binary_find_last_written_sector(void);
	int32_t binary_find_last_valid_record_in_sector(int32_t sector);
	int32_t get_last_record_addr(void);
	int8_t BuileLog(void);

	// 清除全部日志：擦除本实例所有日志扇区并重置运行时指针（不留 init marker）
	int8_t ClearAll(void) {
		if (EraseAllLogSectors() != LOG_CTRL_OK)
			return LOG_ERASER_FAULT;
		logCtrl.write_idx  = 0;
		logCtrl.valid_count = 0;
		current_log_mark = LOG_MARK_1;
		logInitOK = true;
		return LOG_CTRL_OK;
	}

	


};

uint16_t Log_CalcCRC(uint8_t *data, uint16_t len);

extern LogRecord warnLog;	

#endif


