#include "LogRecord.h"

//#define NDEBUG  // 发布版本：禁用断言（调试时注释掉这行）
#include <cassert> 

// 1. 先undef 系统默认的 assert（避免冲突）
#undef assert

// 2. 自定义 assert 宏（嵌入式裸机专用）
#define assert(condition) do { \
    if (!(condition)) { \
        /* 打印错误信息：文件名、行号、断言条件（需配置串口打印） */ \
        printf("Assert Failed! File: %s, Line: %d, Condition: %s\n", \
               __FILE__, __LINE__, #condition); \
        /* 死循环，避免程序继续运行（不触发 HardFault） */ \
        while(1); \
    } \
} while(0)



LogRecord::LogRecord(){
	
	 
	// logSectorValid = (LOG_MIN_SIZE * LOG_TOTAL_SIZE) / LOG_SECTOR_SIZE   //(50000*16)/4096
	// +(((LOG_MIN_SIZE * LOG_TOTAL_SIZE) % LOG_SECTOR_SIZE>0)?1:0);//         若不能需除需增加1个扇区
	   
}
LogRecord::~LogRecord(){}

	
LogRecord warnLog;	
	
int8_t LogRecord::BuileLog(void){
	
        uint8_t initdata[]=" H52A0_Intital";
	      uint8_t ret;
        // -------------------------- 1 擦除所有日志扇区 --------------------------
        if (EraseAllLogSectors() != LOG_CTRL_OK) {
            ret = LOG_ERASER_FAULT; // 擦除日志扇区失败
					  goto bulie_err;
        }
				
				current_log_mark = LOG_MARK_1;//写入第一条记录
				logInitOK = true;
				if(Log_Write(initdata) != LOG_WRITE_OK){
					logInitOK = false;
					ret = LOG_WRITE_FAULT;
					goto bulie_err;
				}

        // -------------------------- 3 标记初始化完成 --------------------------
        
				return LOG_CTRL_OK;
				
		bulie_err:		
		#ifdef LOG_RECORD
		printf("LOG bulie log ERR Code : %d \n",ret);
		#endif
		return ret;
				
				
}


//初始化
//操作：1，第一次上电时,擦除对应的Flash空间为写入作准备,
//      2，其后读取控制块，取得最后一条日志写入记录。
//      3，最后设置初始化成功标志。
//参数： 日志记录地址
//返回： LOG_CTRL_OK或 LOG_CTRL_NO_MEN，LOG_CTRL_FIND_NO

int8_t LogRecord::LogInit(uint32_t base,uint32_t logSize){
			 // -------------------------- 1. 日志参数计算 --------------------------
    // 校验日志数量范围（修正逻辑：0→最小，超限→最大）
	
	  assert((base & 0xFFF) == 0 && "base must be divisible by 4096!"); 
	
    if (logSize == 0) {
        logSize = LOG_MIN_SIZE;
    } else if (logSize > LOG_MAX_SIZE) {
        logSize = LOG_MAX_SIZE;
    }
		
	

    // 单扇区日志数（4096/16=256）
    logPerSector = LOG_SECTOR_SIZE / LOG_TOTAL_SIZE;
    //日志总需求字节数（需求条数 × 单条长度）
    total_log_bytes = logSize * LOG_TOTAL_SIZE;//50000*16
    // 有效扇区数（向上取整：总字节数 / 扇区大小）
    logSectorValid = (total_log_bytes + LOG_SECTOR_SIZE - 1) / LOG_SECTOR_SIZE;//196
    // 最大有效日志数（有效扇区数 × 单扇区日志数，保证≥需求数）
    logValidMax = logPerSector * logSectorValid;//256*196
    // 总扇区数（有效扇区+1个冗余扇区，用于循环擦写）
    logSectorTotal = logSectorValid + 1;//196+1
    // 最大日志数（总扇区数 × 单扇区日志数）
    logTotalMax = logPerSector * logSectorTotal;//256*197

    // -------------------------- 2. 地址分配 --------------------------
    logBase = base;                          // 日志数据区起始地址
		
    // -------------------------- 3. 初始化状态变量 --------------------------
    logCtrlSaveDelay = 0;                    // 控制块保存延迟清零
		
    logCtrl.write_idx = 0;                   // 当前写入索引清零（修正笔误：logGtrl→logCtrl）
    logCtrl.valid_count = 0;                 // 有效日志数清零
    logInitOK = false;                       // 初始化完成标记置假
	  current_log_mark = 0;                 // 标记默认值（兜底）
	  flash_read_error =false;
	
	  norflash_init();

		current_log_mark = get_latest_round_flag();
	 
		int32_t lastIdx = get_last_record_addr();//查找到最后一条记录
	 
		 if(lastIdx >=0){
				 
			 logCtrl.write_idx = ((lastIdx - logBase)/LOG_TOTAL_SIZE + 1)%logTotalMax;//恢复记录索引
						
			 if(logLastFlag ==0x55 || logLastFlag ==0xAA){  //若最后一个扇区,最后一条记录存在，则可能已存在扇区循环
				 
						logCtrl.valid_count = logValidMax;   //取最大有效记录
				 
			 }else{
				     
				 logCtrl.valid_count =  (logCtrl.write_idx < logValidMax)? logCtrl.write_idx : logValidMax;
			 }
			 
			 logInitOK = true;
			 
		 }
		 else{
				 
				if(BuileLog() != LOG_CTRL_OK ){
					 logInitOK = false;
					 return LOG_CTRL_INIT_FAULT; // 
					}
				 
		 }
				 
    return logInitOK ? LOG_CTRL_OK : LOG_CTRL_INIT_FAULT;
}				 
				 

//写日志
 int8_t LogRecord::Log_Write( uint8_t *log_data) {
	  int8_t ret = LOG_WRITE_OK;

	  // -------------------------- 1. 前置校验 --------------------------
    if (logInitOK == false) {
        ret = LOG_CTRL_INIT_FAULT; // 未初始化，直接返回错误
			  goto write_err;
    }
    if (log_data == NULL) {      // 修正：NULL → nullptr（C++标准）
        ret = LOG_NO_MEM;          // 注：此处返回LOG_NO_MEM语义略不符，建议新增LOG_PARAM_ERR=-5
			  goto write_err;
    }
	
    
    // -------------------------- 2. 控制块指针简化 --------------------------
    LogCtrlBlock *ctrl = &logCtrl;  
    const uint32_t log_base = logBase;
	
	
	// -------------------------- 3. 初始化控制块写入索引 --------------------------
    if (ctrl->write_idx == 0xFFFFFFFF) {
        ctrl->write_idx = 0; // 首次写入，重置无效索引
    }
    
	// -------------------------- 4. 核心标记切换逻辑（无冗余） --------------------------
    // 步骤1：计算当前日志的索引、所属扇区、扇区内偏移
    uint32_t current_log_idx = ctrl->write_idx % logTotalMax; // 当前日志索引（0~logTotalMax-1）
    uint32_t current_sector = current_log_idx / logPerSector; // 当前日志所属扇区（0~logSectorTotal-1）
    uint32_t sector_offset = current_log_idx % logPerSector;  // 扇区内偏移（0~255）

    // 步骤2：仅当「写入0号扇区第0条记录」时，切换标记（每轮仅触发一次）
    if (current_sector == 0 && sector_offset == 0) {
        current_log_mark = (current_log_mark == LOG_MARK_1) ? LOG_MARK_2 : LOG_MARK_1;
    }
    // -------------------------- 5. 计算日志写入地址（防越界） --------------------------
    const uint32_t log_idx = ctrl->write_idx % logTotalMax; // 确保索引在合法范围
    const uint32_t log_addr = log_base + log_idx * LOG_TOTAL_SIZE;
	
    // -------------------------- 6. 封装日志数据（含CRC） --------------------------
    uint8_t log_buf[LOG_TOTAL_SIZE] = {0};
	
	// 步骤1：先拷贝14字节业务数据
    memcpy(log_buf, log_data, LOG_DATA_SIZE); // 拷贝14字节业务数据
	
	// 步骤2：覆盖首字节为当前标记
    log_buf[LOG_MARK_OFFSET] = current_log_mark;
	
	// 步骤3：CRC计算
    const uint16_t crc = Log_CalcCRC(log_buf, LOG_DATA_SIZE); // 计算业务数据CRC
    log_buf[LOG_CRC_OFFSET] = crc & 0xFF;     // CRC低字节
    log_buf[LOG_CRC_OFFSET_H] = (crc >> 8) & 0xFF; // CRC高字节
	
     // -------------------------- 7. 写入Flash（带结果校验） --------------------------
    if (W25Q128_PageProgram(log_addr, log_buf, LOG_TOTAL_SIZE) != LOG_WRITE_OK) {
        ret = LOG_WRITE_FAULT; // 注：实际应新增LOG_FLASH_WRITE_ERR=-6，此处兼容原逻辑
			  goto write_err;
    }
	
	
	
    // -------------------------- 8. 预擦除下一个扇区（循环擦写核心逻辑） --------------------------
    const uint32_t sector_write_cnt = ctrl->write_idx % logPerSector; // 当前扇区内的记录偏移（0~255）
    // 当写入到扇区最后一条记录时，预擦除下一个待写入的扇区（避免写入时擦除阻塞）
    if (sector_write_cnt == (logPerSector - 1)) {
        // 计算下一个待写入的扇区号（循环取模，实现环形擦除）
        const uint32_t next_write_sector = ((ctrl->write_idx + 1) / logPerSector) % logSectorTotal;
        const uint32_t next_sector_addr = log_base + next_write_sector * LOG_SECTOR_SIZE;
        // 擦除扇区（带结果校验，擦除失败不影响当前写入，仅记录）
         if(W25Q128_EraseSector(next_sector_addr) != LOG_WRITE_OK){
					    ret = LOG_ERASER_FAULT; // 
			        goto write_err;
				 }
					 
    }


	// -------------------------- 9. 更新控制块参数（原子性） --------------------------
    ctrl->write_idx = (ctrl->write_idx + 1) % logTotalMax; // 写入索引+1，循环
    // 有效日志数不超过最大有效数（避免溢出）
    if (ctrl->valid_count < logValidMax) {
        ctrl->valid_count++;
    }

   
	
	return LOG_WRITE_OK;
		
    write_err:
		
		#ifdef LOG_RECORD
		printf("LOG ERR Code : %d \n",ret);
		#endif
		return ret;
		
}


//读日志
int8_t LogRecord::Log_Read(uint32_t index,uint8_t *log_data) {
	
	  LogCtrlBlock *ctrl = &logCtrl;
    uint32_t log_base = logBase;
  
    
    // 环形读取索引计算（从最新日志往向向偏移）
	   // 安全计算最后一条已写入日志的索引
    uint32_t last_written_idx = (ctrl->write_idx == 0) 
                                 ? (logTotalMax - 1)  // write_idx=0时，最后一条是缓冲区末尾
                                 : (ctrl->write_idx - 1);
    uint32_t read_idx = ( last_written_idx - index  + logTotalMax) % logTotalMax;
    uint32_t log_addr = log_base + read_idx * LOG_TOTAL_SIZE;
	
	  uint8_t log_buf[LOG_TOTAL_SIZE];
	  
	  uint16_t crc;
	  
	
	int8_t ret = LOG_WRITE_OK;
	
		if(logInitOK == false) {
			ret = LOG_CTRL_INIT_FAULT;
			goto read_err;
		}
			if(index >= logValidMax) {
				ret = LOG_OVER_INDEX;// 0~50175
				goto read_err;
			}
		if(log_data == NULL) {
			ret = LOG_NO_MEM ;
			goto read_err;
		}
    
   
    // 读取并校验
    if (W25Q128_ReadData(log_addr, log_buf, LOG_TOTAL_SIZE)!= LOG_READ_OK)
		{
			  	ret = LOG_READ_FAULT ;
	       	goto read_err;
		}
    
		crc = (log_buf[LOG_CRC_OFFSET_H] << 8) | log_buf[LOG_CRC_OFFSET];
		
    if(Log_CalcCRC(log_buf, LOG_DATA_SIZE) != crc){
			ret = LOG_READ_CRC_FAULT;
			goto read_err;
		}

    memcpy(log_data, log_buf, LOG_DATA_SIZE);
    return LOG_READ_OK;
		
		
		read_err:
		
		#ifdef LOG_RECORD
		printf("LOG Read ERR Code : %d \n",ret);
		#endif
		return ret;
}




/************************ 工具函数：纯字节判定 ************************/
int32_t LogRecord::sector_to_addr(int32_t sector) {
        // 1. 前置校验：初始化未完成时直接返回0
    if (logSectorTotal == 0) {
        return 0;
    }

    // 2. 核心：循环取模，实现扇区环形映射（支持正负越界）
    uint32_t sector_uint = 0;
    if (sector < 0) {
        // 负数越界：-1 → 最后一个扇区，-2 → 倒数第二个扇区...
        sector_uint = (uint32_t)(logSectorTotal + (sector % (int32_t)logSectorTotal));
    } else {
        // 正数越界：logSectorTotal → 0，logSectorTotal+1 → 1...
        sector_uint = (uint32_t)sector % logSectorTotal;
    }

    // 3. 计算Flash物理地址 = 日志区起始地址 + 扇区偏移地址
    return logBase + (sector_uint * LOG_SECTOR_SIZE);
}

int32_t LogRecord::record_to_addr(int32_t sector, uint32_t offset) {
    return sector_to_addr(sector) + offset * LOG_TOTAL_SIZE;
}

// 判定数据是否全为0xFF（空/非空核心）
bool LogRecord::is_all_0xff(const uint8_t *buf, uint32_t len) {
    for (uint32_t i = 0; i < len; i++) {
        if (buf[i] != 0xFF) {
            return false;
        }
    }
    return true;
}

// 判定指定记录是否为空（全0xFF）
bool LogRecord::is_record_empty(int32_t sector, uint32_t offset) {
    uint8_t rec_buf[LOG_TOTAL_SIZE] = {0};
    uint32_t rec_addr = record_to_addr(sector, offset);
    if (W25Q128_ReadData(rec_addr, rec_buf, LOG_TOTAL_SIZE) != 0) {
        return true; // 读取失败视为空
    }
    return is_all_0xff(rec_buf, LOG_TOTAL_SIZE);
}




/**控制块代码
 * @brief 读取指定扇区中「指定偏移记录」的写入标志（0xAA/0x55）
 * @param sector      目标扇区编号（0~196）
 * @param rec_offset  扇区内记录偏移（FIRST_REC_OFFSET/LAST_REC_OFFSET）
 * @return 成功：记录的写入标志（0xAA/0x55）；失败/空记录/参数非法：0xFF
 * @note 写入标志存储在记录的第1字节（rec_buf[1]），可按实际记录格式调整
 */
uint8_t LogRecord::get_sector_record_flag(int32_t sector, uint32_t rec_offset) {
     // 1. 入参越界 → 返回空标记
    if (sector < 0 || sector >= logSectorTotal || rec_offset >= logPerSector) {
        return INVALID_FLAG;
    }

    // 2. 计算目标记录的物理地址
  
    uint32_t rec_addr = record_to_addr( sector, rec_offset) ; // 目标记录地址
//		if (rec_addr == 0) { // 地址计算失败（如logBase未初始化）
//        return INVALID_FLAG;
//    }

    // 3. 读取记录完整数据
    uint8_t rec_buf[LOG_TOTAL_SIZE] = {0};
    int read_ret = W25Q128_ReadData(rec_addr, rec_buf, LOG_TOTAL_SIZE);
    if (read_ret != 0) { // Flash读取失败
        return INVALID_FLAG;
    }

    // 4. 提取并校验写入标志（仅允许0xAA/0x55）
    uint8_t write_flag = rec_buf[LOG_MARK_OFFSET];
    if (write_flag != 0xAA && write_flag != 0x55) {
        return INVALID_FLAG; // 标志非法
    }

    return write_flag;
}


//取得最新轮次的写入标记
uint8_t LogRecord::get_latest_round_flag(void) {
    // -------------------------- 前置校验（核心缺失） --------------------------
    // 1. 日志系统未初始化 → 直接返回无效标记
    if (logSectorTotal == 0 ) {
        return INVALID_FLAG;
    }
    // 2. 定义最后一个扇区（替代硬编码196，适配配置变更）
    const int32_t last_sector = logSectorTotal - 1;
    const uint32_t last_rec_offset = logPerSector-1;

    // -------------------------- 读取关键记录的标记 --------------------------
    // 读取0号扇区第一条记录的标记（新轮次判定核心）
    logFirstFlag = get_sector_record_flag(0, FIRST_REC_OFFSET);
    // 读取最后一个扇区最后一条记录的标记（旧轮次判定核心）
    logLastFlag = get_sector_record_flag(last_sector, last_rec_offset);

    // -------------------------- 核心判定逻辑（语义明确化） --------------------------
    // 场景1：0号扇区首条记录非空 → 处于新轮次，返回该标记（0x55/0xAA）
    if (logFirstFlag != INVALID_FLAG) {
        // 额外校验：标记合法性（避免读取到随机值）
        return (logFirstFlag == 0x55 || logFirstFlag == 0xAA) ? logFirstFlag : INVALID_FLAG;
    }
    // 场景2：0号扇区为空，但最后一个扇区最后一条记录非空 → 处于旧轮次，返回该标记
    else if (logLastFlag != INVALID_FLAG) {
        // 额外校验：标记合法性
        return (logLastFlag == 0x55 || logLastFlag == 0xAA) ? logLastFlag : INVALID_FLAG;
    }
    // 场景3：两者均为空 → 无任何有效记录，返回0xFF（空标记）
    else {
        return INVALID_FLAG;
    }
}

//判断读取指定扇区记录中否有效
bool LogRecord::is_record_valid(int32_t sector, uint32_t offset) {
    uint8_t rec_buf[LOG_TOTAL_SIZE] = {0};
    uint32_t rec_addr = (uint32_t)record_to_addr(sector, offset);
    if (W25Q128_ReadData(rec_addr, rec_buf, LOG_TOTAL_SIZE) != 0) {
        return false;
    }
    // 增加：不仅非空，还要标志匹配最新轮次
    return !is_all_0xff(rec_buf, LOG_TOTAL_SIZE);
}


// 二分法查找存在后一条有效记录的扇区
int32_t LogRecord::binary_find_last_written_sector(void) {
     // -------------------------- 前置校验 --------------------------
    if (logSectorTotal == 0) {
        return -1;
    }
  
    uint8_t latest_flag = current_log_mark;
		if(latest_flag == 0xFF){
			  return -1;
		}


    // -------------------------- 初始化二分参数 --------------------------
    int32_t left = 0;
    int32_t right = (int32_t)logSectorTotal - 1;
    int32_t target_sector = -1;
    const int32_t MAX_LOOP_CNT = 100;
    int32_t loop_cnt = 0;

    // -------------------------- 安全二分循环 --------------------------
    while (left <= right && loop_cnt < MAX_LOOP_CNT) {
        loop_cnt++;
        int32_t mid = left + ((right - left) >> 1); 

        if (mid < 0 || mid >= (int32_t)logSectorTotal) {
            right = mid - 1;
            continue;
        }

        uint8_t mid_flag = get_sector_record_flag(mid, FIRST_REC_OFFSET);
        if (mid_flag != 0x55 && mid_flag != 0xAA) {
            right = mid - 1;
            continue;
        }

        if (mid_flag == latest_flag) {
            target_sector = mid;
            left = mid + 1;
        } else {
            right = mid - 1;
        }
    }

    // -------------------------- 特殊场景处理 --------------------------
    if (loop_cnt >= MAX_LOOP_CNT) {
        return target_sector;
    }
    if (target_sector == -1) {
        target_sector = logSectorTotal - 1;
    }

    return target_sector;
}

// 二分法查找指定扇区内最后一条有效记录的扇区
int32_t LogRecord::binary_find_last_valid_record_in_sector(int32_t sector) {
       if (sector < 0 || sector >= logSectorTotal) return -1;

    int32_t left = 0, right = (int32_t)logPerSector - 1;
    int32_t last_rec = -1;
    int32_t loop_cnt = 0;
    const int32_t MAX_LOOP = 100; // 兜底：最多循环100次

    while (left <= right && loop_cnt < MAX_LOOP) {
        loop_cnt++; // 计数，避免死循环
        int32_t mid = left + (right - left) / 2;
        //if (is_record_valid(sector, (uint32_t)mid)) {
			    if(get_sector_record_flag(sector,(uint32_t)mid) != INVALID_FLAG){
            last_rec = mid;
            left = mid + 1;
					} else {
							right = mid - 1;
					}
    }
    return last_rec;
}


// 全局查找最后一条记录的地址（优化版）
int32_t LogRecord::get_last_record_addr(void) {
       // -------------------------- 前置校验（核心缺失项） --------------------------
    // 1. 日志系统未初始化 → 直接返回0
    if (logSectorTotal == 0 ) {
        return 0;
    }
    // 2. 获取最新轮次标记（优先用内存缓存，降级读Flash）
     uint8_t latest_flag = current_log_mark;
		 if( latest_flag == 0xFF) return -1;


     int32_t target_sector = -1;
     int32_t target_offset = -1;

  
		 target_sector = binary_find_last_written_sector();
     target_offset = binary_find_last_valid_record_in_sector(target_sector);
		

    if (target_sector == -1 || target_offset == -1) {
        return -1;
    }

    return (uint32_t)record_to_addr(target_sector, (uint32_t)target_offset);
}