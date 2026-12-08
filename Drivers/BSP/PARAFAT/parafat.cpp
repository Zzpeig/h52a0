#include "./BSP/PARAFAT/parafat.h"
#include "./BSP/FMC/fmc.h"
#include "./SYSTEM/usart/usart.h"
#include <string.h>






#define TOTAL_PARA_COUNT 511
#define TOTAL_PARA_SIZE  1024
#define MAX_PARA_RECORD  511
#define MIN_VALID_PARANAME 1  // 定义 paraname 的最小有效值
#define MAX_VALID_PARANAME 1000 // 定义 paraname 的最大有效值

#define PARAM_RECORD_SIZE 8
#define DATA_OFFSET 0
#define VALID_FLAG_OFFSET 7
#define CRC_OFFSET 6
#define PARAM_DATA_SIZE 6

#define FLASH_PARA 0x8080000   //占用扇区8,第1页
#define FLASH_PARA_START 0x8080008   //第一个参数保存位置
#define FLASH_PARA_END   0x8080FFF   //第一页结束



ParaTableEntry gparatable[TOTAL_PARA_COUNT];
uint8_t   ramparatable[TOTAL_PARA_SIZE];
uint8_t   ramIsReady = 0;
uint16_t  ramPoint = 0;   //参数表的位置指针
uint16_t  flashPoint = 0; //flash中的位置指针
uint16_t  totalrecord = 0;//总参数量
uint16_t  invalidRecordCount = 0;
uint16_t  validRecordCount = 0;
uint32_t  erasetims = 0;


MemoryBlock block_1byte;
MemoryBlock block_2byte;
MemoryBlock block_4byte;






// 日志输出函数
void log_error(const char* format, int8_t error_code, uint8_t type = 0, uint16_t a = 0, uint8_t b = 0) {
    char buffer[256];
    if (type == 0) {
        // 基本的错误日志，只包含错误消息、错误代码和参数名
        snprintf(buffer, sizeof(buffer), format, error_code);
    } else if (type == 1) {
        // 包含参数类型信息的错误日志
        snprintf(buffer, sizeof(buffer), format, error_code , a);
    } else if (type == 2) {
        // 包含 CRC 信息的错误日志
        snprintf(buffer, sizeof(buffer), format, error_code, a, b);
    }
      printf("log: %s" ,buffer);
}






// 空间分配函数
int8_t allocateMemorySpaces() {
    // 动态计算分区大小，保证每个分区至少能存放一个对应类型的数据
    uint16_t min_1byte_space = PARAM_TYPE_1_BYTE;
    uint16_t min_2byte_space = PARAM_TYPE_2_BYTE;
    uint16_t min_4byte_space = PARAM_TYPE_4_BYTE;

    uint16_t remaining_space = TOTAL_PARA_SIZE;
    uint16_t size_1byte = 0;
    uint16_t size_2byte = 0;
    uint16_t size_4byte = 0;

    // 先预留出每个分区的最小空间
    if (remaining_space >= min_1byte_space + min_2byte_space + min_4byte_space) {
        remaining_space -= (min_1byte_space + min_2byte_space + min_4byte_space);
        size_1byte = min_1byte_space;
        size_2byte = min_2byte_space;
        size_4byte = min_4byte_space;

        // 平均分配剩余空间
        uint16_t avg_remaining = remaining_space / 3;
        size_1byte += avg_remaining;
        size_2byte += avg_remaining;
        size_4byte += remaining_space - 2 * avg_remaining; // 最后一个分区拿剩余的
    } else {
        log_error("Not enough space to allocate for all parameter types code is %d\n", PARA_RAM_OUT_RANGE);
        return PARA_RAM_OUT_RANGE;
    }

    // 逐个成员赋值
    block_1byte.start = ramparatable;
    block_1byte.size = size_1byte;
    block_1byte.used = 0;

    block_2byte.start = ramparatable + size_1byte;
    block_2byte.size = size_2byte;
    block_2byte.used = 0;

    block_4byte.start = ramparatable + size_1byte + size_2byte;
    block_4byte.size = size_4byte;
    block_4byte.used = 0;
		
		ramIsReady = 1;

    return SET_PARA_OK;
}


// 封装 FMC 解锁和锁定操作
int8_t fmc_operation_with_lock(FmcOperation operation, void* args) {
    fmc_unlock();
    int8_t result = operation(args);
    fmc_lock();
    return result;
}


// 擦除参数数据所对应的MCU内部FLASH
int8_t paraFlashErase(void* args) {
    fmc_flag_clear(FMC_FLAG_END | FMC_FLAG_OPERR | FMC_FLAG_WPERR | FMC_FLAG_PGMERR | FMC_FLAG_PGSERR);
    fmc_state_enum fmc_state = fmc_page_erase(FLASH_PARA);
    if (fmc_state == FMC_READY) {
        return FLASH_OK;
    } else {
        log_error("Flash erase fault code is %d\n", FLASH_ERASE_FAULT);
        return FLASH_ERASE_FAULT;
    }
}


// 向 Flash 写入数据的通用函数
int8_t write_to_flash(void* args) {
    WriteFlashArgs* write_args = (WriteFlashArgs*)args;
    fmc_state_enum fmc_state;
    if (write_args->is32bit) {
        fmc_state = fmc_word_program(write_args->address, write_args->data32);
    } else {
        fmc_state = fmc_byte_program(write_args->address, write_args->data8);
    }
    if (fmc_state == FMC_READY) {
        return FLASH_OK;
    } else {
        log_error("Flash write fault code is %d\n", FLASH_SET_DATA_FAULT);
        return FLASH_SET_DATA_FAULT;
    }
}



// 计算 CRC8 的函数
uint8_t crc8(const uint8_t* data, uint32_t length) {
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




//查找参数表中查找参数 （二分查找）
int16_t findParaTable(uint16_t paraname){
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





//***************************************************
//检查paraname的有效性
//成功返回 GET_PARA_OK
//失败返回PARA_NO_FIND/PARA_TYPE_OUT_RANGE
//**************************************************
int8_t checkParaValid(uint16_t paraname, int16_t * id) {
    *id = findParaTable(paraname);
    if (*id < 0) return *id;
    if ((gparatable[*id].Type == 0) || (gparatable[*id].Type > 4)) {
			  log_error("Invalid parameter type code is %d\n", PARA_TYPE_OUT_RANGE);
        return PARA_TYPE_OUT_RANGE;
    }
    return GET_PARA_OK;
}



// 将参数记录标记为无效的函数
void markParameterInvalid(uint16_t fpoint) {
    invalidRecordCount++;
    // 计算要写入无效标志的地址
    uint32_t invalid_flag_addr = FLASH_PARA_START + PARAM_RECORD_SIZE * fpoint + VALID_FLAG_OFFSET;
    WriteFlashArgs args = {invalid_flag_addr, {0}, 0};
    // 执行写入操作
    int8_t result = fmc_operation_with_lock(write_to_flash, &args);
    if (result != FLASH_OK) {
        // 输出详细的错误日志
        log_error("Failed to mark parameter invalid at address 0x%08X\n", invalid_flag_addr);
    }
}


// 保存参数到Flash
int8_t setParaToFlash(void* args) {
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
        return FLASH_OUT_RANGE;
    }
    for (uint8_t i = 0; i < 7; i++) {           // 将保存数据写到Flash中
        WriteFlashArgs args = {FLASH_PARA_START + PARAM_RECORD_SIZE * flashPoint + i, {tmpdata[i]}, 0};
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

//*************************************
//初始化Flash参数
//设置Flash参数记录使用标志，前4字节为
//0X5A5A5A5A,表示FLASH已有记录
//后4字节表示FLASH擦除次数据
//*************************************
int8_t initParaData(void){
	
	   allocateMemorySpaces();
	
    if (*(volatile uint32_t *)FLASH_PARA != 0X5A5A5A5A) {
        // 擦除 FLASH 页
           if (fmc_operation_with_lock(paraFlashErase, NULL) != FLASH_OK) {
						log_error("Flash erase fault code is %d\n", FLASH_ERASE_FAULT);
            return FLASH_ERASE_FAULT;
        }
        // 增加擦除次数
        erasetims++;
           
				  // 写入标志 0X5A5A5A5A
        WriteFlashArgs args1 = {FLASH_PARA, {0X5A5A5A5A}, 1};
        if (fmc_operation_with_lock(write_to_flash, &args1) != FLASH_OK) {
					  log_error("Flash set flag fault code is %d\n", FLASH_SET_FLAG_FAULT);
            return FLASH_SET_FLAG_FAULT;
        }
        // 写入擦除次数
        WriteFlashArgs args2 = {FLASH_PARA + 4, {erasetims}, 1};
        if (fmc_operation_with_lock(write_to_flash, &args2) != FLASH_OK) {
					    log_error("Flash set erase times fault code is %d\n", FLASH_SET_ERASE_TIMES_FAULT);
            return FLASH_SET_ERASE_TIMES_FAULT;
        }
		
				
    }
    return FLASH_OK;
}

// 封装存储参数值的函数
void storeValue(MemoryBlock *block, ParamType type, uint32_t val, uint16_t offset) {
    switch (type) {
        case PARAM_TYPE_1_BYTE:
            block->start[offset] = (uint8_t)val;
            break;
        case PARAM_TYPE_2_BYTE:
            *(uint16_t *)&block->start[offset] = (uint16_t)val;
            break;
        case PARAM_TYPE_4_BYTE:
            *(uint32_t *)&block->start[offset] = (uint32_t)val;
            break;
        default:
            break;
    }
}

// 封装初始化参数信息的函数
void initParaInfo(ParaTableEntry *entry, uint16_t paraname, ParamType type, MemoryBlock *current_block, uint8_t *ramparatable) {
    entry->paraname = paraname;
    entry->Type = type;
    entry->Raddr = (uint16_t)(current_block->start - ramparatable) + current_block->used;
    entry->Faddr = -1;
}

// 创建参数的函数
int8_t increatePara(uint16_t paraname, ParamType type, uint32_t val) {
    // 系统状态和参数合法性检查
    if (ramIsReady == 0) {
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

    // 选择合适的内存块并处理对齐
    MemoryBlock *current_block;
    switch (type) {
        case PARAM_TYPE_1_BYTE:
            current_block = &block_1byte;
            break;
        case PARAM_TYPE_2_BYTE:
            current_block = &block_2byte;
            if (current_block->used % 2 != 0) {
                current_block->used++;
            }
            break;
        case PARAM_TYPE_4_BYTE:
            current_block = &block_4byte;
            if (current_block->used % 4 != 0) {
                current_block->used += 4 - (current_block->used % 4);
            }
            break;
        default:
            return PARA_TYPE_OUT_RANGE;
    }

    // 检查内存空间
    if (current_block->used + type > current_block->size) {
        log_error("Not enough space in the block for this parameter type code is %d\n", PARA_RAM_OUT_RANGE);
        return PARA_RAM_OUT_RANGE;
    }

    // 查找插入位置
    int insert_index = 0;
    while (insert_index < totalrecord && gparatable[insert_index].paraname < paraname) {
        insert_index++;
    }

    // 处理重复参数
    if (insert_index < totalrecord && gparatable[insert_index].paraname == paraname) {
       
			if(gparatable[insert_index].Type == type){//若类型相同则在内存原位置插入数据
        storeValue(current_block, type, val, gparatable[insert_index].Raddr);
			}
			else{//若类型不相同则在内存新位置插入数据，这种情将导致内存内存空间泄漏
			
			  log_error(" Memory leak caused by duplicate Para Names,The name is %d", paraname);
			  initParaInfo(&gparatable[insert_index], paraname, type, current_block, ramparatable);
				storeValue(current_block, type, val, current_block->used);
				current_block->used += type;
			}
        return SET_PARA_OK;
    }

    // 插入新参数
		//后移参数
		 if (totalrecord > insert_index) {
				for (int i = totalrecord; i > insert_index; i--) {
						gparatable[i] = gparatable[i - 1];
				}
		}
		 
    initParaInfo(&gparatable[insert_index], paraname, type, current_block, ramparatable);
    validRecordCount++;
    storeValue(current_block, type, val, current_block->used);
    current_block->used += type;
    totalrecord++;
    return SET_PARA_OK;
}

static int8_t checkValueRange(uint32_t val, uint32_t min, uint32_t max) {
    if (val < min || val > max) {
        log_error("Parameter value out of range code is %d the val is %d\n ", FLASH_SET_VAULE_OUT_RANGE, 1, val);
        return FLASH_SET_VAULE_OUT_RANGE;
    }
    return GET_PARA_OK;
}


// 检查内存是否越界的函数
int8_t check_memory_range(uint16_t addr, uint8_t size) {
    if (addr + size - 1 >= TOTAL_PARA_SIZE) {
        log_error("RAM parameter table out of range code is %d\n", PARA_RAM_OUT_RANGE);
        return PARA_RAM_OUT_RANGE;
    }
    return GET_PARA_OK;
}



//********************************************************
//从RAM中取参数
//paraname :要获取的参数
//*para :存放参数的指针
//成功: 返回 GET_PARA_OK
//失败: 返回 PARA_TYPE_OUT_RANGE/PARA_RAM_OUT_RANGE
//********************************************************
int8_t getPara(uint16_t paraname,void *para)
{
	  int16_t id;
    int8_t result = checkParaValid(paraname, &id);
    if (result != GET_PARA_OK) return result;

	
	   	 switch (gparatable[id].Type) {
        case PARAM_TYPE_1_BYTE:
            result = check_memory_range(gparatable[id].Raddr, PARAM_TYPE_1_BYTE);
            if (result != GET_PARA_OK) return result;
            *(uint8_t *)para = ramparatable[gparatable[id].Raddr];
            break;
        case PARAM_TYPE_2_BYTE:
            result = check_memory_range(gparatable[id].Raddr, PARAM_TYPE_2_BYTE);
            if (result != GET_PARA_OK) return result;
            memcpy(para, &ramparatable[gparatable[id].Raddr], PARAM_TYPE_2_BYTE);
            break;
        case PARAM_TYPE_4_BYTE:
            result = check_memory_range(gparatable[id].Raddr, PARAM_TYPE_4_BYTE);
            if (result != GET_PARA_OK) return result;
            memcpy(para, &ramparatable[gparatable[id].Raddr], PARAM_TYPE_4_BYTE);
            break;
        default:
            return PARA_TYPE_OUT_RANGE;
    }

    return GET_PARA_OK;
}



// 保存参数
int8_t setPara(uint16_t paraname, uint32_t val, uint32_t min , uint32_t max ) {
    int16_t id;
    int8_t result = checkParaValid(paraname, &id);
    if (result != GET_PARA_OK) return result;
	
    
		SaveParaToFlashArgs args = {paraname, val};
		result = fmc_operation_with_lock(setParaToFlash, &args);
    if (result != SET_PARA_OK) return result;
    if (gparatable[id].Raddr + gparatable[id].Type-1 >= TOTAL_PARA_SIZE) {
			   log_error("RAM parameter table out of range  code is %d the val is %d\n", PARA_RAM_OUT_RANGE,1,gparatable[id].Raddr);
        return FLASH_OUT_RANGE;
    }
		
		
		 switch (gparatable[id].Type) {
        case PARAM_TYPE_1_BYTE:
					
				    result = checkValueRange(val, (uint8_t)min, (uint8_t)max);
            if (result != GET_PARA_OK) return result;
				
            ramparatable[gparatable[id].Raddr] = (uint8_t)val;
            break;
        case PARAM_TYPE_2_BYTE:
					
					  result = checkValueRange(val, (uint16_t)min, (uint16_t)max);
            if (result != GET_PARA_OK) return result;
						 
            *(uint16_t *)&ramparatable[gparatable[id].Raddr] = (uint16_t)val;
            break;
        case PARAM_TYPE_4_BYTE:
					
				    result = checkValueRange(val, min, max);
            if (result != GET_PARA_OK) return result;
					
             *(uint32_t*)&ramparatable[gparatable[id].Raddr] = val;
            break;
        default:
            break;
    }
		
   
    return FLASH_OK;
}





// 从 Flash 加载参数的函数
int8_t loadParaFromFlash(void) {
    uint16_t fpoint = 0;
    
	  invalidRecordCount = 0;
	  // 检查特定 Flash 地址的值，判断是否已初始化
    if (*(volatile uint32_t *)FLASH_PARA == 0X5A5A5A5A) {
        log_error("Flash is initialized. Starting to load parameters...\n", 0);
        // 循环查找参数记录，同时进行边界检查
        while (fpoint < MAX_PARA_RECORD) {
            // 计算当前参数记录的起始地址
            uint32_t record_start_addr = FLASH_PARA_START + PARAM_RECORD_SIZE * fpoint;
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
                        uint32_t tmpdata = *(uint32_t *)&tmppara[2];
										
                        // 根据参数类型存储数据
                        switch (gparatable[id].Type) {
                            case 1:
                                *(uint8_t *)&ramparatable[gparatable[id].Raddr] = static_cast<uint8_t>(tmpdata);//加载参数
														     gparatable[id].Faddr = fpoint;//加载flash储存位置
														
                                break;
                            case 2:
                                *(uint16_t *)&ramparatable[gparatable[id].Raddr] = static_cast<uint16_t>(tmpdata);//加载参数
														      gparatable[id].Faddr = fpoint;//加载flash储存位置
                                break;
                            case 4:
                                *(uint32_t *)&ramparatable[gparatable[id].Raddr] = tmpdata;//加载参数
														      gparatable[id].Faddr = fpoint;//加载flash储存位置
                                break;
                            default:
                                // 理论上不会进入此分支，因为前面已经检查过参数类型
                                log_error("Unexpected parameter type %u for parameter %u\n",gparatable[id].Type,1,_paraname);
                                markParameterInvalid(fpoint);
														   
                                break;
                        }
												
                    } else {
                        // 未找到对应参数项或参数类型无效，标记为无效
                        markParameterInvalid(fpoint);
                        log_error("Parameter not found or invalid type during loading for parameter %u\n", valid_result);
                    }
                } else {
                    // CRC 校验失败，标记为无效
                    markParameterInvalid(fpoint);
                    log_error("CRC check failed during loading for parameter %u. Calculated CRC: 0x%02X, Stored CRC: 0x%02X\n", _paraname,2, calculated_crc, stored_crc);
                }
            }
						else{
							    //统计无效记录数目
							   invalidRecordCount++;
						}
            fpoint++;
        }
//        loadflashPoint = fpoint;
//				flashPoint = loadflashPoint;
				  flashPoint = fpoint;
    } else {
        log_error("Flash is not initialized. Skipping parameter loading...", 0);
    }
    return GET_PARA_OK;
}
//重新格式化flash空间的数据，去掉无效数据
int8_t reFormatFlash(uint32_t * rambuf, uint16_t buffer_size)
{
	
	
	    if (rambuf == NULL) {
        return PARA_RAM_NULL; // 缓冲区为空，返回错误码
     }
			
		  if (buffer_size < 2 * validRecordCount + 2 ) {
        return PARA_RAM_NOT_ENOUGH; // 缓冲区大小不足，返回错误码
    }


	
		 rambuf[0]= *(volatile uint32_t *)FLASH_PARA;
		 rambuf[1]= *((volatile uint32_t *)FLASH_PARA+1);
		   uint16_t fpoint = 0;
		   uint16_t rpoint = 0;
		   uint8_t  copyisover = 0;
		
		  while (fpoint < MAX_PARA_RECORD) {
            // 计算当前参数记录的起始地址
            uint32_t record_start_addr = FLASH_PARA_START + PARAM_RECORD_SIZE * fpoint;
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
											  rambuf[ 2+ (rpoint ++)]= *((volatile uint32_t *)(record_start_addr + 4));
											
											 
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
        }
			
				if( copyisover== 1){
					
					 int8_t erase_result =  fmc_operation_with_lock(paraFlashErase,NULL);
					
					if (erase_result != FLASH_OK) {
               log_error("Flash erase fault code is %d\n", erase_result);
              return erase_result;
           }
					
					
						// 将 RAM 缓冲区中的数据写回闪存
					for (uint16_t i = 0; i < 2 * validRecordCount + 2; i++) {
							uint32_t write_addr = FLASH_PARA + i * sizeof(uint32_t); // 动态调整写入地址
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



