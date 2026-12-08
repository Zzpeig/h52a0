#include "./BSP/PARAFAT/Cparafat.h"
#include "./BSP/FMC/fmc.h"
#include <string.h>

/* ── P2 解耦（2026-09-29）：三实例定义迁入模块（原在 User/InitAllFunAndPara.cpp）──
   PARAFAT 模块自此自包含（类 + 实例 + FMC 烧写），可整体移植。
   extern 声明不变：parafat 在本头文件；parafatPeak 在 PeakShavingManager.h；
   parafatPdu 在 PowerDistributionUnit.h。 */
ParaFat parafat;
ParaFat parafatPeak;
ParaFat parafatPdu;

//#include <iostream>
#include <new>
// ================================
// FreeRTOS 必须头文件
// ================================
#include "FreeRTOS.h"
#include "task.h"
#include "portmacro.h"
#include "./BSP/ParaLog/ParaLog.h"
#include "./SYSTEM/RTC/rtc.h"





// 日志记录函数
void log_error(const char* format, int16_t error_code=0, uint8_t type=0 , uint16_t a=0 , uint16_t b=0 ) {
    char buffer[256];
    if (type == 0) {
        // 简单的错误日志，只包含错误信息和错误代码
        snprintf(buffer, sizeof(buffer), format, error_code);
    } else if (type == 1) {
        // 包含一个额外参数的错误信息
        snprintf(buffer, sizeof(buffer), format, error_code , a);
    } else if (type == 2) {
        // 包含 CRC 信息的错误信息
        snprintf(buffer, sizeof(buffer), format, error_code, a, b);
    }
    printf("log:%s" ,buffer);
}





//擦除FLASH
// 【必须屏蔽中断】Flash 页擦除耗时数十毫秒，期间 CPU 从 Flash 取指会被 FMC 硬件阻塞。
// 若此时 SysTick(1ms)/其他 ISR 抢占，并试图从 Flash 取中断向量或执行 ISR 代码，
// 会触发精确总线错误(CFSR.BFSR.PRECISERR=1) -> HardFault。
// 实测崩溃现场（"恢复出厂设置"触发）：PC 停在 HardFault_Handler，
// 栈帧中 fault 前 PC = 0x080385B9，落在 xPortSysTickHandler 区间 0x080385A4~0x080385D0，
// 即擦除被 SysTick 打断所致。
// 注意：启动阶段（调度器未运行、无 SysTick）擦除一直正常，故该缺陷仅在运行期擦除时暴露。
int8_t paraFlashErase(void* args) {
	    WriteFlashArgs* write_args = (WriteFlashArgs*)args;
      int8_t result;

      taskENTER_CRITICAL();                 // 擦除全程屏蔽中断（含 SysTick），擦完立即恢复
      fmc_flag_clear(FMC_FLAG_END | FMC_FLAG_OPERR | FMC_FLAG_WPERR | FMC_FLAG_PGMERR | FMC_FLAG_PGSERR);
      fmc_state_enum fmc_state = fmc_page_erase(write_args->address);
      result = (fmc_state == FMC_READY) ? FLASH_OK : FLASH_ERASE_FAULT;
      taskEXIT_CRITICAL();

      if (result != FLASH_OK) {
        log_error("Flash erase fault code is %d\n", FLASH_ERASE_FAULT);   // 临界区外打印
      }
      return result;
}

// 向 Flash 写入数据的通用函数
// 单字编程窗口约几十微秒，同样需屏蔽中断避免同类总线错误（写入量小，不影响实时性）。
int8_t write_to_flash(void* args) {
    WriteFlashArgs* write_args = (WriteFlashArgs*)args;
    fmc_state_enum fmc_state;
    int8_t result;

    taskENTER_CRITICAL();
	  fmc_flag_clear(FMC_FLAG_END | FMC_FLAG_OPERR | FMC_FLAG_WPERR | FMC_FLAG_PGMERR | FMC_FLAG_PGSERR);
    if (write_args->is32bit) {
        fmc_state = fmc_word_program(write_args->address, write_args->data32);
    } else {
        fmc_state = fmc_byte_program(write_args->address, write_args->data8);
    }
    result = (fmc_state == FMC_READY) ? FLASH_OK : FLASH_SET_DATA_FAULT;
    taskEXIT_CRITICAL();

    if (result != FLASH_OK) {
        log_error("Flash write fault code is %d\n", FLASH_SET_DATA_FAULT);  // 临界区外打印
    }
    return result;
}


int8_t ParaFat::memerycheck(void)
{
	    if(( gparatable == NULL)||( ramparatable == NULL))
			{
				 log_error(" Para ram init fault %d\n", PARA_RAM_INIT_FAULT);
         return PARA_RAM_INIT_FAULT;
			}
			
			
		return PARA__RAM_NULL_OK;
}

//flash 操作封装
int8_t ParaFat::fmc_operation_with_lock(FmcOperation operation, void* args) {
     fmc_unlock();
     int8_t result = operation(args);
     fmc_lock();
     return result;
}


// 内存分配函数
int8_t ParaFat:: allocateMemorySpaces() {
    // Allocate all RAM to 4-byte block (1/2-byte types unused)
    block_4byte.start = ramparatable;
    block_4byte.size = TOTAL_PARA_SIZE;
    block_4byte.used = 0;

    return FLASH_OK;
}

// 封装存储参数值的函数
void ParaFat::storeValue(MemoryBlock *block, ParamType type, uint32_t val, uint16_t offset) {
    // Only 4-byte type used; 1/2-byte deprecated
    memcpy(&block->start[offset], &val, 4);
}



// 封装初始化参数信息的函数
void ParaFat::initParaInfo(ParaTableEntry *entry, uint16_t paraname, ParamType type, MemoryBlock *current_block) {
    entry->paraname = paraname;
    entry->Type = type;
    entry->Raddr = (uint16_t)(current_block->start - ramparatable) + current_block->used;
    entry->Faddr = -1;
}

// 计算 CRC8 的函数
uint8_t ParaFat::crc8(const uint8_t* data, uint32_t length) {
    // 定义 CRC8 的多项式，这里使用 0x07
    uint8_t polynomial = 0x07;
    // 初始化 CRC 寄存器为 0
    uint8_t crc = 0;
    for (uint32_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (uint8_t j = 0; j < 8; ++j) {
            if (crc & 0x80) {
                crc = (crc << 1) ^ polynomial;
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

//检查paraname的有效性
int8_t ParaFat::checkParaValid(uint16_t paraname, int16_t * id) {
    *id = findParaTable(paraname);
    if (*id < 0) return *id;
    if ((gparatable[*id].Type == 0) || (gparatable[*id].Type > 4)) {
			  log_error("Invalid parameter type code is %d\n", PARA_TYPE_OUT_RANGE);
        return PARA_TYPE_OUT_RANGE;
    }
    return GET_PARA_OK;
}

//查找参数表中查找参数 （二分查找）
int16_t ParaFat::findParaTable(uint16_t paraname){
	 // 对 paraname 进行有效性检查
	if (paraname < MIN_VALID_PARANAME || paraname > MAX_VALID_PARANAME) {
		
		   log_error("out of range code is %d the Paraname is %d\n", PARA_NO_FIND,1,paraname);
			return PARA_NO_FIND;
		
	}

	  int16_t left = 0;
    int16_t right = validRecordCount - 1;

				while (left <= right) {
						int16_t mid = left + (right - left) / 2;
						if (gparatable[mid].paraname == paraname) {
								return mid;
						} else if (gparatable[mid].paraname < paraname) {
								left = mid + 1;
						} else {
								right = mid - 1;
						}
				}
				
	      log_error("Parameter not found code is %d the Paraname is %d\n", PARA_NO_FIND,1,paraname);
				return PARA_NO_FIND;

	
}


// 将参数记录标记为无效的函数
void ParaFat::markParameterInvalid(uint16_t fpoint) {
    invalidRecordCount++;
    // 计算要写入无效标志的地址
    uint32_t invalid_flag_addr = flashaddr+FLAG_LENTH + PARAM_RECORD_SIZE * fpoint + VALID_FLAG_OFFSET;
    WriteFlashArgs args = {invalid_flag_addr, {0}, 0};
    // 执行写入操作
    int8_t result = fmc_operation_with_lock(write_to_flash, &args);
    if (result != FLASH_OK) {
        // 输出详细的错误日志
        log_error("Failed to mark parameter invalid at address 0x%08X\n", invalid_flag_addr);
    }
}

// 检查内存是否越界的函数
int8_t ParaFat::check_memory_range(uint16_t addr, uint8_t size) {
    if (addr + size - 1 >= TOTAL_PARA_SIZE) {
        log_error("RAM parameter table out of range code is %d\n", PARA_RAM_OUT_RANGE);
        return PARA_RAM_OUT_RANGE;
    }
    return GET_PARA_OK;
}
// 保存参数到Flash
int8_t ParaFat::setParaToFlash(void* args) {
    ScopedLock lock(m_mutex);
    SaveParaToFlashArgs* save_args = (SaveParaToFlashArgs*)args;
	
	   int16_t id;
     int8_t result = checkParaValid(save_args->paraname, &id);
    if (result != GET_PARA_OK) return result;
   
    uint8_t tmpdata[8];
    tmpdata[0] = *(((uint8_t*)&save_args->paraname) + 1); // 高位字节在前，以大端模式在Flash中存储paraname
    tmpdata[1] = *(((uint8_t*)&save_args->paraname) + 0); // 低位字节在后，以大端模式在Flash中存储paraname
    *(uint32_t*)&tmpdata[2] = save_args->data;        // 暂存参数
    tmpdata[6] = crc8(tmpdata, 6);          // 写入校验码
    if (flashPoint >= MAX_PARA_RECORD) {
        log_error("Flash point out of range code is %d\n", FLASH_OUT_RANGE);
			  if(reFormatFlashInClass()<0) {
					log_error("Flash write para failed\n");
					return FLASH_SET_DATA_FAULT;
				}
    }
    for (uint8_t i = 0; i < 7; i++) {           // 将保存数据写到Flash中
        WriteFlashArgs args = {flashaddr+FLAG_LENTH + PARAM_RECORD_SIZE * flashPoint + i, {tmpdata[i]}, 0};
        if (fmc_operation_with_lock(write_to_flash, &args) != FLASH_OK) { // 写入新数据
            log_error("Save data fault code is %d\n", FLASH_SET_DATA_FAULT);
            return FLASH_SET_DATA_FAULT;
        }
    }
		
		 if (gparatable[id].Faddr >= 0) { // 若Flash己存在该记录数据
				markParameterInvalid(gparatable[id].Faddr);
      }
		 
    gparatable[id].Faddr = flashPoint; // 保存新记录在flash中的位置
    flashPoint++; // 指向下一条记录的位置
    return SET_PARA_OK;
}
//检查参数有效范围
int8_t ParaFat::checkValueRange(uint32_t val, uint32_t min, uint32_t max) {
    if (val < min || val > max) {
        log_error("Parameter value out of range code is %d the val is %d\n ", FLASH_SET_VAULE_OUT_RANGE, 1, val);
        return FLASH_SET_VAULE_OUT_RANGE;
    }
    return GET_PARA_OK;
}

//重新格式化flash
int8_t ParaFat::reFormatFlash(uint32_t * rambuf, uint16_t buffer_size) {
    ScopedLock lock(m_mutex);
     
	   //检查内存  
	  if(memerycheck()<0)return PARA_RAM_INIT_FAULT;

   	if (rambuf == NULL) {
        return PARA_RAM_NULL; // 缓冲区为空，返回错误码
     }
			
		  if (buffer_size < 2 * validRecordCount + 2 ) {
        return PARA_RAM_NOT_ENOUGH; // 缓冲区大小不足，返回错误码
    }


	
		 rambuf[0]= *(volatile uint32_t *)flashaddr;      //读出写入标志
		 rambuf[1]= *((volatile uint32_t *)flashaddr+1);  //读出擦除次数
		   uint16_t fpoint = 0;
		   uint16_t rpoint = 0;
		   uint8_t  copyisover = 0;
		
		  while (fpoint < MAX_PARA_RECORD) {
            // 计算当前参数记录的起始地址
            uint32_t record_start_addr = flashaddr+FLAG_LENTH + PARAM_RECORD_SIZE * fpoint;
            // 检查是否遇到空记录
            if (*(volatile uint8_t *)(record_start_addr + DATA_OFFSET) == 0XFF) {
                log_error("Reached the end of valid parameter records at index %u\n",  fpoint);
                break;
            }
            log_error("Loading parameter record at index %u\n", fpoint);
            // 检查参数记录是否有效
            if (*(volatile uint8_t *)(record_start_addr + VALID_FLAG_OFFSET) == 0XFF) {
                uint8_t tmppara[PARAM_DATA_SIZE] = {0};
                // 提取参数数据
                for (uint8_t i = 0; i < PARAM_DATA_SIZE; i++) {
                    tmppara[i] = *(volatile uint8_t *)(record_start_addr + i);
                }
                // 进行 CRC 校验
                uint8_t calculated_crc = crc8(tmppara, PARAM_DATA_SIZE);
                uint8_t stored_crc = *(volatile uint8_t *)(record_start_addr + CRC_OFFSET);
								 uint16_t _paraname;
                if (calculated_crc == stored_crc) {
                    _paraname = (tmppara[0] << 8) | tmppara[1];
                    int16_t id;
                    int8_t valid_result = checkParaValid(_paraname, &id);
                    if (valid_result == GET_PARA_OK) {
											
											  if (2 + rpoint + 2 > buffer_size) {
														log_error("RAM buffer overflow at index %u\n", fpoint);
														return PARA_RAM_OVERFLOW; // 内存写入缓冲区溢出
												}
											
										
                        rambuf[ 2+ (rpoint ++)]= *((volatile uint32_t *)record_start_addr);
												rambuf[ 2+ (rpoint ++)]= *((volatile uint32_t *)record_start_addr + 1);
											
											 
											  if( rpoint >= 2 * validRecordCount )
												{
													 log_error("Reached the end of valid parameter records at index %u\n",  fpoint);
													  copyisover = 1;
                            break;
												}
												
                    } 
                } 
            }
            fpoint++;
            vTaskDelay(1); // feed watchdog in reFormatFlash scan loop
        }
			
				if( copyisover== 1){
					  WriteFlashArgs args1 = {flashaddr, {0}, 1};
					 int8_t erase_result =  fmc_operation_with_lock(paraFlashErase,&args1);
					
					if (erase_result != FLASH_OK) {
               log_error("Flash erase fault code is %d\n", erase_result);
              return erase_result;
           }
					
					  rambuf[1]+=1;//擦除次数加1
					 
						// 将 RAM 缓冲区中的数据写回闪存
					for (uint16_t i = 0; i < 2 * validRecordCount + 2; i++) {
							uint32_t write_addr = flashaddr + i * sizeof(uint32_t); // 动态调整写入地址
							WriteFlashArgs args = {write_addr, rambuf[i], 1};
							if (fmc_operation_with_lock(write_to_flash, &args) != FLASH_OK) {
									log_error("Flash set flag fault code is %d\n", FLASH_SET_FLAG_FAULT);
									return FLASH_SET_FLAG_FAULT;
						   }
					}
					
					    loadParaFromFlash();
					
					   log_error("Flash refomated code is %d\n", FLASH_OK);
					  return FLASH_OK;
				}
				
				 log_error("Flash refomat fault code is %d\n", FLASH_REFOMAT_FAULT);
				 return FLASH_REFOMAT_FAULT;

}


int8_t ParaFat::reFormatFlashInClass(void)
{
//	    log_error("Reformat flash start>>>>>>>>>>>>>>>>>>>>>\n");
//			   uint32_t *ramRefomatBuff ;
//					try {
//								ramRefomatBuff = new uint32_t [(2*validRecordCount+2)*4];
//								delete[] ramRefomatBuff;
//						 } catch(const std::bad_alloc& e){
//								 log_error("Memory is no enught,reformat flash is failed\n");
//									return FLASH_REFOMAT_FAULT;
//						 }
//			
//						  reFormatFlash(ramRefomatBuff, 2*validRecordCount+2);
//			        delete[] ramRefomatBuff;
//			log_error("Reformat flash finish>>>>>>>>>>>>>>>>>>>>\n");			 
//						 return FLASH_OK;
			
	 log_error("Reformat flash start>>>>>>>>>>>>>>>>>>>>>\n");

    uint32_t buff_size = 2 * validRecordCount + 2;
    uint32_t *ramRefomatBuff = NULL;

    // Mutex already held by caller. No vTaskSuspendAll needed.

    ramRefomatBuff = (uint32_t *)pvPortMalloc(buff_size * 4);
    if (ramRefomatBuff == NULL) {
        log_error("Memory is not enough\n");
        return FLASH_REFOMAT_FAULT;
    }

    // 执行格式化
    int8_t ret = reFormatFlash(ramRefomatBuff, buff_size);

    // 释放内存
    vPortFree(ramRefomatBuff);
    ramRefomatBuff = NULL;

    log_error("Reformat flash finish>>>>>>>>>>>>>>>>>>>>\n");
    return ret;
	
	
}


// 构造函数
ParaFat::ParaFat() {
					
    
    m_mutex = xSemaphoreCreateRecursiveMutex();

    ramIsReady = 0;
    ramPoint = 0;
    flashPoint = 0;
    totalrecord = 0;
    invalidRecordCount = 0;
    validRecordCount = 0;
    erasetims = 0;
    m_commit_countdown = 0;
    m_opLogNs = 0;
    m_opLogEnabled = 1;
    memset(m_dirty_map, 0, sizeof(m_dirty_map));

    m_opLogNs = 0;
    m_opLogEnabled = 1;
    block_4byte.start = NULL;
    block_4byte.size = 0;
    block_4byte.used = 0;
}

// 析构函数
ParaFat::~ParaFat() {
    // Do NOT delete: gparatable/ramparatable owned by caller, not by new
}

// 获取有效记录数
uint16_t ParaFat::getValidRecordCount() const {
    ScopedLock lock(m_mutex);
    return validRecordCount;
}

// 以下函数需要根据原代码逻辑进行具体实现，这里暂时留空
int8_t ParaFat::initParaData(uint32_t _flashaddr,void *paratable, void *ramtable) {
    ScopedLock lock(m_mutex);
	

	//伸请内存空间

	gparatable = (ParaTableEntry *)paratable;
	
	if(gparatable == NULL) return PARA_RAM_INIT_FAULT;
	
	ramparatable = (uint8_t *)ramtable;
	
	if(ramparatable == NULL) return PARA_RAM_INIT_FAULT;
	
	flashaddr =  _flashaddr;
	

 	// 首先进行内存空间分配
    int8_t alloc_result = allocateMemorySpaces();
    if (alloc_result != FLASH_OK) {
        log_error("Memory allocation failed with code %d\n", alloc_result);
        return alloc_result;
    }

    // 检查 FLASH 页标志
    if (*(volatile uint32_t *)flashaddr != 0X5A5A5A5A) {
        // 擦除 FLASH 页
			    WriteFlashArgs args1 = {flashaddr, {0}, 1};
        if (fmc_operation_with_lock(paraFlashErase, &args1) != FLASH_OK) {
            log_error("Flash erase fault code is %d\n", FLASH_ERASE_FAULT);
            return FLASH_ERASE_FAULT;
        }
        // 增加擦除次数
        erasetims++;

        // 写标志 0X5A5A5A5A
        WriteFlashArgs args2 = {flashaddr, {0X5A5A5A5A}, 1};
        if (fmc_operation_with_lock(write_to_flash, &args2) != FLASH_OK) {
            log_error("Flash set flag fault code is %d\n", FLASH_SET_FLAG_FAULT);
            return FLASH_SET_FLAG_FAULT;
        }

        // 写擦除次数
        WriteFlashArgs args3 = {flashaddr + 4, {erasetims}, 1};
        if (fmc_operation_with_lock(write_to_flash, &args3) != FLASH_OK) {
            log_error("Flash set erase times fault code is %d\n", FLASH_SET_ERASE_TIMES_FAULT);
            return FLASH_SET_ERASE_TIMES_FAULT;
        }
    }

    // 初始化参数表和记录数
    memset(gparatable, 0, sizeof(ParaTableEntry)*TOTAL_PARA_COUNT);
    totalrecord = 0;
    validRecordCount = 0;
    invalidRecordCount = 0;
		flashPoint = 0;
    ramIsReady = 1;  // 标记 RAM 已准备好

    m_commit_countdown = 0;
    m_opLogNs = 0;
    m_opLogEnabled = 1;
    memset(m_dirty_map, 0, sizeof(m_dirty_map));
    return FLASH_OK;
}
//增加参数
int8_t ParaFat::increatePara(uint16_t paraname, ParamType type, uint32_t val) {
    ScopedLock lock(m_mutex);
    //检查内存  
	  if(memerycheck()<0)return PARA_RAM_INIT_FAULT;
	  // 检查系统状态
    if (!ramIsReady) {
        log_error("ram is not ready is %d\n", PARA_RAM_IS_NOT_RRADY);
        return PARA_RAM_IS_NOT_RRADY;
    }
    if (totalrecord >= TOTAL_PARA_COUNT) {
        log_error("Total parameter count exceeded code is %d\n", PARA_RAM_OUT_RANGE);
        return PARA_RAM_OUT_RANGE;
    }
    if (type != PARAM_TYPE_1_BYTE && type != PARAM_TYPE_2_BYTE && type != PARAM_TYPE_4_BYTE) {
        log_error("Invalid parameter type code is %d\n", PARA_TYPE_OUT_RANGE);
        return PARA_TYPE_OUT_RANGE;
    }

    // All params use 4-byte block only
    MemoryBlock* current_block = &block_4byte;
    if (current_block->used % 4 != 0) {
        current_block->used += 4 - (current_block->used % 4);
    }

    // 检查内存空间是否足够
    if (current_block->used + type > current_block->size) {
        log_error("Not enough space in the block for this parameter type code is %d\n", PARA_RAM_OUT_RANGE);
        return PARA_RAM_OUT_RANGE;
    }

    // 查找插入位置
    int insert_index = 0;
    while (insert_index < totalrecord && gparatable[insert_index].paraname < paraname) {
        insert_index++;
    }

    // 检查参数是否已存在
    if (insert_index < totalrecord && gparatable[insert_index].paraname == paraname) {
        if (gparatable[insert_index].Type == type) {
            // 参数类型相同，更新数据
            storeValue(current_block, type, val, gparatable[insert_index].Raddr);
        } else {
            // 参数类型不同，拒绝操作（避免内存泄漏）
            log_error(" Rejected: duplicate paraname %d has different type (was %d)\n", paraname, 1, gparatable[insert_index].Type);
            return PARA_TYPE_OUT_RANGE;
        }
        return SET_PARA_OK;
    }

    // 插入新参数
    if (totalrecord > insert_index) {
        for (int i = totalrecord; i > insert_index; i--) {
            gparatable[i] = gparatable[i - 1];
        }
    }

    initParaInfo(&gparatable[insert_index], paraname, type, current_block);
    validRecordCount++;
    storeValue(current_block, type, val, current_block->used);
    current_block->used += type;
    totalrecord++;
	return SET_PARA_OK;;
}
//加载flash
int8_t ParaFat::loadParaFromFlash(void) {
    ScopedLock lock(m_mutex);
	  uint16_t fpoint = 0;
    invalidRecordCount = 0;
	  validaLoadCount = 0;
	
	 //检查内存  
	  if(memerycheck()<0)return PARA_RAM_INIT_FAULT;
	
	// 检查 Flash 地址的值是否已经初始化
    if (*(volatile uint32_t *)flashaddr != 0X5A5A5A5A) {
        log_error("Flash is not initialized. Cannot load parameters. code is %d\n", FLASH_REFOMAT_FAULT);
        return FLASH_REFOMAT_FAULT;
    }
	
	 // 循环查找有效的参数记录
    while (fpoint < MAX_PARA_RECORD) {
        // 计算当前参数记录的起始地址
        uint32_t record_start_addr = flashaddr+FLAG_LENTH + PARAM_RECORD_SIZE * fpoint;

        // 检查是否到达有效记录的末尾
        if (*(volatile uint8_t *)(record_start_addr + DATA_OFFSET) == 0XFF) {
            break;
        }

       

        // 检查当前参数记录是否有效
        if (*(volatile uint8_t *)(record_start_addr + VALID_FLAG_OFFSET) == 0XFF) {
            uint8_t tmppara[PARAM_DATA_SIZE] = {0};

            // 读取参数数据
            for (uint8_t i = 0; i < PARAM_DATA_SIZE; i++) {
                tmppara[i] = *(volatile uint8_t *)(record_start_addr + i);
            }

            // 计算 CRC 校验
            uint8_t calculated_crc = crc8(tmppara, PARAM_DATA_SIZE);
            uint8_t stored_crc = *(volatile uint8_t *)(record_start_addr + CRC_OFFSET);
            uint16_t _paraname = (tmppara[0] << 8) | tmppara[1];

            if (calculated_crc == stored_crc) {
                int16_t id;
                int8_t valid_result = checkParaValid(_paraname, &id);

                if (valid_result == GET_PARA_OK) {
                    uint32_t tmpdata = *(uint32_t *)&tmppara[2];

                    // Store as 4-byte (only supported type)
                    if (gparatable[id].Type == PARAM_TYPE_4_BYTE) {
                        memcpy(&ramparatable[gparatable[id].Raddr], &tmpdata, 4);
                        gparatable[id].Faddr = fpoint;
                        validaLoadCount++;
                    } else {
                        log_error("Unexpected parameter type %u for parameter %u\n", gparatable[id].Type, 1, _paraname);
                        markParameterInvalid(fpoint);
                    }
                } else {
                    // 未找到对应的参数或类型无效，标记为无效
                    log_error("Parameter not found or invalid type during loading for parameter %u. code is %d\n", _paraname, valid_result);
					          markParameterInvalid(fpoint);
                }
            } else {
                // CRC 校验失败，标记为无效
                log_error("CRC check failed during loading for parameter %u. Calculated CRC: 0x%02X, Stored CRC: 0x%02X\n", _paraname, 2, calculated_crc, stored_crc);
				        markParameterInvalid(fpoint);
            }
        } else {
            // 统计无效记录的数量
            invalidRecordCount++;
        }

        fpoint++;
	
    }


		
    log_error("Flash load done: %u valid, %u skipped\n", validaLoadCount, invalidRecordCount);
    ramIsReady = 1; // 标记 RAM 已准备好
		flashPoint = fpoint;//更新flashPoint

    m_commit_countdown = 0;
    m_opLogNs = 0;
    m_opLogEnabled = 1;
    memset(m_dirty_map, 0, sizeof(m_dirty_map));
	
	return FLASH_OK;
    
}
//获取参数
int8_t ParaFat::getPara(uint16_t paraname, void * para) {
    ScopedLock lock(m_mutex);
     int16_t id;
	
	   //检查内存  
	  if(memerycheck()<0)return PARA_RAM_INIT_FAULT;
	
    int8_t result = checkParaValid(paraname, &id);
    if (result != GET_PARA_OK) return result;

	
    // Only 4-byte type supported
    result = check_memory_range(gparatable[id].Raddr, PARAM_TYPE_4_BYTE);
    if (result != GET_PARA_OK) return result;
    memcpy(para, &ramparatable[gparatable[id].Raddr], 4);

    return GET_PARA_OK;
}

//设置参数到ram及flash
int8_t ParaFat::setPara(uint16_t paraname, uint32_t val, uint8_t position, uint8_t type) {
    ScopedLock lock(m_mutex);
      int16_t id;

       if(memerycheck()<0)return PARA_RAM_INIT_FAULT;

    int8_t result = checkParaValid(paraname, &id);
    if (result != GET_PARA_OK) return result;

    // Check RAM boundary FIRST (before Flash write)
    if (gparatable[id].Raddr + gparatable[id].Type - 1 >= TOTAL_PARA_SIZE) {
        log_error("RAM parameter table out of range  code is %d the val is %d\n", PARA_RAM_OUT_RANGE, 1, gparatable[id].Raddr);
        return FLASH_OUT_RANGE;
    }

		
		if (type != 1 && type != 2 && type != 4) {
        log_error("Invalid type code\n", PARA_TYPE_OUT_RANGE);
        return PARA_TYPE_OUT_RANGE;
    }

		
 
    // --- Snap old value before overwriting RAM ---
    uint32_t old_val;
    memcpy(&old_val, &ramparatable[gparatable[id].Raddr], 4);

       // --- Merge by type + position ---
    uint32_t new_val = old_val;
    switch (type) {
        case 1: {   // uint8_t
            uint8_t byteIdx = 3 - position;
            new_val = (old_val & ~(0xFFUL << (byteIdx * 8)))
                    | ((val & 0xFFUL) << (byteIdx * 8));
            ramparatable[gparatable[id].Raddr + byteIdx] = (uint8_t)val;
            break;
        }
        case 2: {   // uint16_t
            if (position == 0) {  // high 16 bits
                new_val = (old_val & 0x0000FFFFUL) | ((val & 0xFFFFUL) << 16);
                memcpy(&ramparatable[gparatable[id].Raddr + 2], &val, 2);
            } else {              // low 16 bits
                new_val = (old_val & 0xFFFF0000UL) | (val & 0xFFFFUL);
                memcpy(&ramparatable[gparatable[id].Raddr], &val, 2);
            }
            break;
        }
        case 4:     // uint32_t whole
        default:
            new_val = val;
            memcpy(&ramparatable[gparatable[id].Raddr], &val, 4);
            break;
    }

     // --- Get timestamp (minutes since 2026-01-01) ---
    uint32_t ts_min = 0;
    {
        DateTimeStruct dt = {0};
        uint8_t week = 0, rtc_year = 0;
        rtc_get_time(&dt.hour, &dt.minute, &dt.second, 0);
        rtc_get_date(&rtc_year, &dt.month, &dt.day, &week);
        dt.year = rtc_year + 2000;
        uint32_t ts_sec;
				
				DateTimeToSeconds_2000(&dt, &ts_sec);	
				uint32_t offset = YearToOffset(G_TS_BASE_YEAR);
				
				if (ts_sec >= offset)
        ts_min = (ts_sec - offset) / 60;
    
    }

    // --- Write parameter operation log ---
    if (m_opLogEnabled) {
        paraOpLog_Write((uint8_t)paraname, old_val, new_val, ts_min, position, type, m_opLogNs);
    }

    // Mark dirty and start commit countdown
    DIRTY_SET(id);
    m_commit_countdown = COMMIT_TIMEOUT_S;

    return SET_PARA_OK;

		
}

// Batch flush all dirty params to Flash
int8_t ParaFat::commitDirtyParams(void)
{
    if (!DIRTY_ANY()) return FLASH_OK;

    ScopedLock lock(m_mutex);

    for (int16_t i = 0; i < totalrecord; i++) {
        if (DIRTY_GET(i)) {
            uint32_t val;
            memcpy(&val, &ramparatable[gparatable[i].Raddr], 4);
            SaveParaToFlashArgs args = {gparatable[i].paraname, val};
            int8_t result = setParaToFlash(&args);
            if (result != SET_PARA_OK) {
                log_error("commitDirty: flash write failed for id=%d\n", i);
                return result;
            }
            DIRTY_CLEAR(i);
        }
    }
    m_commit_countdown = 0;
    return FLASH_OK;
}

// Called from getAdTask every 1s — auto-commit after COMMIT_TIMEOUT_S idle
void ParaFat::tickCommitCountdown(void)
{
    if (m_commit_countdown > 0) {
        if (!DIRTY_ANY()) { m_commit_countdown = 0; return; }
        m_commit_countdown--;
        if (m_commit_countdown == 0) {
            commitDirtyParams();
        }
    }
}

int8_t ParaFat::ErasePara(void)
{
    ScopedLock lock(m_mutex);
	  WriteFlashArgs args1 = {flashaddr, {0}, 1};
	int8_t result=fmc_operation_with_lock(paraFlashErase,&args1);
    if (result == FLASH_OK) {
        /* 恢复出厂设置用：擦除本参数域整页后，必须同时清掉"脏标记 + 提交倒计时 + 记录指针"，
           否则 tickCommitCountdown() 到点会把 RAM 里的旧值重新写回 Flash，导致恢复失效。
           参数值本身在重启后由 increatePara() 的注册默认值重建（RAM 此刻仍是旧值，故需重启）。 */
        memset(m_dirty_map, 0, sizeof(m_dirty_map));
        m_commit_countdown = 0;
        flashPoint = 0;
    }
		return  result;
}