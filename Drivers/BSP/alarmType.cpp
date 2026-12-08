//#include <stdio.h>
//#include <string.h>

#include "./BSP/alarmType.h"
/* 2026-09-29 P2 解耦：参数读写改经 AlarmType_SetParaAccess() 注入（ParaAccess.h，
   声明见 alarmType.h），本模块不再依赖 PARAFAT；allpara.h 仅作参数 ID 词汇表。 */
#include "allpara.h"

AlarmManager gAlarmManager;

/* ── P2 参数访问注入（2026-09-29）──
   告警优先级的持久化经此回调（User 层桥接参数系统）。未注册时不持久化。 */
static PfnParaGet s_fnParaGet = NULL;
static PfnParaSet s_fnParaSet = NULL;
void AlarmType_SetParaAccess(PfnParaGet getFn, PfnParaSet setFn)
{
    s_fnParaGet = getFn;
    s_fnParaSet = setFn;
}


/**
 * @brief  设置指定告警的触发状态（对应位图位置1），带临界区保护
 * @param  trigger_ptr  告警触发状态位图指针（uint8_t数组/单变量指针，非NULL）
 * @param  alarm_idx    告警序号（从0开始，如0~63对应8字节数组）
 * @return int8_t       0=设置成功，-1=参数异常（指针NULL/序号非法）
 * @note   临界区保护避免多线程/中断同时修改位图导致数据错乱
 */
int8_t alarm_bitmap_set(uint8_t* bitmap_ptr, uint32_t alarm_idx)
{
    // 1. 核心参数校验：指针不能为空
    if (bitmap_ptr == NULL)
    {
        return -1;
    }

    // 4. 核心逻辑（与原宏一致）：定位字节+置1
    uint32_t arr_idx = alarm_idx / 8;    // 数组索引（支持超过8位的多字节位图）
    uint8_t bit_offset = alarm_idx % 8;  // 位偏移（0~7）
    bitmap_ptr[arr_idx] |= (1U << bit_offset);  // 1U避免符号位溢出

    return 0;
}

/**
 * @brief  清除指定告警的触发状态（对应位图位置0），带临界区保护
 * @param  trigger_ptr  告警触发状态位图指针（uint8_t数组/单变量指针，非NULL）
 * @param  alarm_idx    告警序号（从0开始）
 * @return int8_t       0=清除成功，-1=参数异常（指针NULL/序号非法）
 */
int8_t alarm_bitmap_clear(uint8_t* bitmap_ptr, uint32_t alarm_idx)
{
    // 1. 核心参数校验
    if (bitmap_ptr == NULL)
    {
        return -1;
    }


    // 4. 核心逻辑（与原宏一致）：定位字节+置0
    uint32_t arr_idx = alarm_idx / 8;
    uint8_t bit_offset = alarm_idx % 8;
    bitmap_ptr[arr_idx] &= ~(1U << bit_offset);  // 掩码取反后按位与，仅目标位清0

    return 0;
}


/**
 * @brief 检查告警相关位图中指定序号的位是否被置1（通用接口）
 * @param bitmap_ptr 告警位图指针（uint8_t数组，每一位对应一个告警的状态：触发/使能等）
 * @param bit_idx    告警位序号（从0开始，对应位图中的第N位）
 * @return int8_t    0=位未置1，1=位已置1，-1=参数异常（指针为空）
 * @note  适用于告警触发状态（alarm_trigger）、告警使能标志（alarm_enable）等位图检查
 */
int8_t alarm_bitmap_check(const uint8_t* bitmap_ptr, uint32_t bit_idx) {
    if (bitmap_ptr == NULL) {
        return -1;
    }
    uint8_t target_byte = bitmap_ptr[bit_idx / 8];
    uint8_t bit_mask = 1U << (bit_idx % 8);  // 加U避免移位溢出
    return (target_byte & bit_mask) ? 1 : 0;
}





// 定义静态内存缓冲区，最多存储100条告警记录
#define MAX_EXTRACT_ALARM_COUNT MAX_ALARM_MEM_TABLE
static Alarm s_extractAlarmBuf[MAX_EXTRACT_ALARM_COUNT];

/**
 * @brief 创建新的告警注册节点
 * @param source 告警源指针
 * @param upper 告警上限指针
 * @param lower 告警下限指针
 * @param count 告警可能数目指针（非NULL，且值>0）
 * @param trigger_buf 告警触发状态存储缓冲区（需提前分配，长度=ALARM_TRIGGER_BUF_LEN(*count)）
 * @return 成功返回节点指针，失败返回NULL
 */
AlarmRegNode*  AlarmManager::AlarmRegNode_Create(
                                               uint8_t *mainType,
                                               uint8_t *secondType,
                                               AlarmBehavior *behavior,
                                               const void** source, 
                                               const void** upper, 
                                               const void** lower, 
                                               const AlarmEnNum_t * cfg,
                                               Bitmap* triggerMap,
                                               uint8_t ctrlTypeBit,
																							 Bitmap * isDisableMap
                                               ) {
    // 1. 入参合法性校验（完善版）
    if ( mainType == NULL || secondType == NULL || behavior == NULL|| triggerMap == NULL || source == NULL )	  
    {
        return NULL; // 非法入参，创建失败
    }
		
		if( upper == NULL && lower == NULL)//两个参考值同时为空时才返回空
		{
			  return NULL; // 非法入参，创建失败
		}
		
    #if USE_RTOS
    // FreeRTOS模式：检查资源是否初始化
    if (xAlarmRegMutex == NULL) {
        return NULL; // 未初始化RTOS资源
    }
    // 获取互斥锁（超时100ms，避免永久阻塞）
    BaseType_t xMutexResult = xSemaphoreTake(xAlarmRegMutex, pdMS_TO_TICKS(100));
    if (xMutexResult != pdPASS) {
        return NULL; // 互斥锁获取失败
    }
    #else
    // 裸机模式：临界区保护-关闭全局中断，防止重入
    __disable_irq();
    #endif

    AlarmRegNode* node = NULL;
    // 2. 内存分配（按模式切换）
    #if USE_RTOS
    node = (AlarmRegNode*)pvPortMalloc(sizeof(AlarmRegNode)); // FreeRTOS内存分配
    #else
    node = (AlarmRegNode*)malloc(sizeof(AlarmRegNode));       // 标准库内存分配
    #endif

    if (node != NULL) {
        // ? 优化：内存分配后立即清零，根治脏内存BUG
        memset(node, 0, sizeof(AlarmRegNode));

        // ? 修复：逗号改分号，语法合规，赋值生效
        node->reg_info.mainType = mainType;
        node->reg_info.secondType = secondType;
        node->reg_info.behavior = behavior;
        node->reg_info.alarm_source = source;
        node->reg_info.alarm_upper = upper;
        node->reg_info.alarm_lower = lower;
        node->reg_info.alarm_cfg = cfg;
        node->reg_info.triggerMap = triggerMap;
        
        // ?? 位运算拆分ctrlTypeBit，完全正确，无需修改
        node->reg_info.ctrlType       = (AlarmDataType_E)(0x03 & ctrlTypeBit);
        node->reg_info.sourceIncrease = (0x04 & ctrlTypeBit) >> 2;
        node->reg_info.upperIncrease  = (0x08 & ctrlTypeBit) >> 3;
        node->reg_info.lowerIncrease  = (0x10 & ctrlTypeBit) >> 4;
			  node->reg_info.mainIncrease  =  (0x20 & ctrlTypeBit) >> 5;
			  node->reg_info.secondIncrease = (0x40 & ctrlTypeBit) >> 6;
			  node->reg_info.behaviorIncrease   = (0x80 & ctrlTypeBit) >> 7;
        node->reg_info.isDisableMap = isDisableMap;
        node->next = NULL;
        // 初始化触发状态缓冲区为0（所有告警默认未触发）
        //memset(trigger_buf, 0, ALARM_BITMAP_BUF_LEN(alarmCnt));
				triggerMap->ClearAll();
    }

    // ? 核心修复：统一解锁/开中断，防止死锁/中断未恢复
    #if USE_RTOS
    xSemaphoreGive(xAlarmRegMutex);
    #else
    __enable_irq();
    #endif

    return node;
}

/**
 * @brief 向链表添加告警注册节点
 * @param list 链表管理结构体指针
 * @param node 要添加的节点指针
 * @return 成功返回0，失败返回-1
 */
int  AlarmManager::AlarmRegList_AddNode(AlarmRegNode* node) {
	AlarmRegList* list = &alarmRegList;
	
	
    if (list == NULL || node == NULL) {
        return -1;
    }

    if (list->head == NULL) {
        list->head = node;
        list->tail = node;
    } else {
        list->tail->next = node;
        list->tail = node;
    }

    list->node_count++;
    return 0;
}



/**
 * @brief 设置指定类型的优先级（其他类型保持不变）
 * @param priority_storage 32位优先级存储变量的指针（非空）
 * @param type 类型索引（1~16 有效，0 无效）
 * @param level 优先级（0~3，对应 PriorityLevel）
 * @return bool 设置成功返回true，失败返回false（空指针/无效索引/优先级越界）
 */
 bool AlarmManager::set_priority(uint32_t* priority_storage, uint8_t type, PriorityLevel level) {
    // 参数合法性检查：指针非空 + 类型索引1~16 + 优先级0~3
    if (priority_storage == NULL || type == 0 || type > 16 || level > PRIORITY_IMPORTANT) {
        return false;
    }

    // 位偏移计算：索引1→0×2=bit0~1，索引16→15×2=bit30~31
    const uint8_t bit_offset = (type - 1) * 2;
    const uint32_t mask = ~((uint32_t)0x03 << bit_offset);  // 清除目标位的掩码
    *priority_storage = (*priority_storage & mask) | ((uint32_t)level << bit_offset);  // 清除旧值+写新值

    return true;
}
 

bool AlarmManager::SetPriorityTabe( DeviceType dev,uint8_t type, PriorityLevel level){
	bool ret = false;
	uint16_t PataTable[]={ ALARM_PRIO_DEV_AC,ALARM_PRIO_DEV_DC,ALARM_PRIO_DEV_BATTERY,
		                     ALARM_PRIO_DEV_MODULE,ALARM_PRIO_DEV_MONITOR,ALARM_PRIO_DEV_SWITCH};
	
	 ret = set_priority(&AlarmPriorityTable[dev-1], type, level);
	
		if (s_fnParaSet) s_fnParaSet(PataTable[dev-1], AlarmPriorityTable[dev-1]);
	
	return ret;
	
}








/**
 * @brief 获取指定类型的优先级
 * @param priority_storage 32位优先级存储变量
 * @param type 类型索引（1~16 有效，0 无效）
 * @param level 输出参数：存储查询到的优先级（非空）
 * @return bool 获取成功返回true，失败返回false（空指针/无效索引）
 */
bool AlarmManager::get_priority(uint32_t priority_storage, uint8_t type, PriorityLevel* level) {
    if (level == NULL || type == 0 || type > 16) {
        return false;
    }

    const uint8_t bit_offset = (type - 1) * 2;
    *level = (PriorityLevel)((priority_storage >> bit_offset) & 0x03);  // 提取2位有效值

    return true;
}


bool  AlarmManager::GetPriorityTable(DeviceType dev,uint8_t type, PriorityLevel *level){
	
	        return  get_priority(AlarmPriorityTable[dev-1],  type, level);
}





void AlarmManager::LoadPriorityTabe(void){
	


       	
	  ParaMap PataMapTable[]={ ALARM_PRIO_DEV_AC,       DEVICE_AC,                 //交流类告警优先级
			                       ALARM_PRIO_DEV_DC,       DEVICE_DC,                 //直流类告警优先级
			                       ALARM_PRIO_DEV_BATTERY,  DEVICE_BATTERY,            //电池类告警优先级
			                       ALARM_PRIO_DEV_MODULE,   DEVICE_MODULE,             //模块类告警优先级
	                           ALARM_PRIO_DEV_MONITOR,  DEVICE_MONITOR_ITEM,       //监控类告警优先级
		                         ALARM_PRIO_DEV_SWITCH,   DEVICE_SWITCH_STATE        //开关类告警优先级
		};

		  uint32_t tmpPriority;

	   for(uint8_t i = 0; i<6; i++){
	      if(s_fnParaGet && s_fnParaGet(PataMapTable[i].paraName, &tmpPriority)){
		 
		          AlarmPriorityTable[PataMapTable[i].devType-1] = tmpPriority;

	      }
			}
		
	
}


// 获取当前RTC时间戳，写入 palarm->timestamp（AddAlarm/MinusAlarm 共用）
static inline void getCurrTimestamp(Alarm *palarm)
{
    DateTimeStruct settime = {0};
    uint8_t week = 0;
    uint8_t rtc_year = 0;

    rtc_get_time(&settime.hour, &settime.minute, &settime.second, 0);
    rtc_get_date(&rtc_year, &settime.month, &settime.day, &week);
    settime.year = rtc_year + 2000;

    if (!DateTimeToSeconds_2000(&settime, &palarm->timestamp)) {
        palarm->timestamp = DEFAULT_TIMESTAMP;
    }
}


/**
 * @brief 产生告警信息,产生实时告警信息,产生告警历日志
 * @param 告警信息数据块
 * @param 
 * @param 
 * @return bool 获取成功返回true，失败返回false
 */


bool AlarmManager::alarmPostProcess(Alarm *palarm, PriorityLevel level) {
    if (!saveAlarmLog(palarm)) return false;
    if (alamTrapFun != NULL) {
        alamTrapFun(palarm, level);
    }
    return true;
}

/* N10：设备健康聚合位图（位定义见 alarmType.h 的声明注释）。
   只统计"未恢复"的条目；空槽位用 mainType == 0 识别
   —— AddAlarm() 会拒绝 mainType == 0，因此它恒为可靠的"空"标识。 */
uint8_t AlarmManager::GetHealthFlags(void)
{
    uint8_t flags = 0;

    if (g_alarmTotalCount > 0) flags |= 0x01;              /* bit0：有未恢复告警 */

    for (uint8_t i = 0; i < MAX_ALARM_MEM_TABLE; i++)
    {
        const Alarm &a = alarmSingleTable[i];
        if (a.mainType == 0) continue;                     /* 空槽位 */
        if (a.isRecover != ALARM_UNRECOVER) continue;      /* 只算未恢复 */

        if ((DeviceType)a.mainType == DEVICE_MODULE)  flags |= 0x10;   /* bit4 */
        if ((DeviceType)a.mainType == DEVICE_BATTERY) flags |= 0x20;   /* bit5 */
        if ((DeviceType)a.mainType == DEVICE_AC)      flags |= 0x40;   /* bit6 */

        PriorityLevel lv = PRIORITY_DISABLED;
        if (GetPriorityTable((DeviceType)a.mainType, a.secondType, &lv)
            && lv >= PRIORITY_IMPORTANT) {
            flags |= 0x02;                                 /* bit1：存在重要级 */
        }
    }
    return flags;
}

bool AlarmManager::AddAlarm(Alarm *palarm) {
    // 1. 入参校验：指针非空
    if (palarm == NULL) {
        return false;
    }

    PriorityLevel level = PRIORITY_DISABLED;
    bool ret = false;

    // 3. 主类型校验：mainType 必须在 [1, MAX_ALARM_TYPE] 范围内（排除0）
    if ((palarm->mainType == 0) || (palarm->mainType > MAX_ALARM_TYPE)) {
        return false;
    }

    // 4. 获取警报优先级：根据主类型配置和子类型计算（保留原有逻辑）
    ret = get_priority(AlarmPriorityTable[palarm->mainType - 1], 
                       palarm->secondType,  // 修正原代码拼写错误 secondTye→secondType
                       &level);

    if (!ret) {
        return false;  // 优先级获取失败，添加失败
    }

    // 保留原有优先级过滤逻辑：仅处理 <= PRIORITY_IMPORTANT 的告警
    if (level > PRIORITY_IMPORTANT) return false;
    // 禁用告警直接返回成功（不存储）
    if (level == PRIORITY_DISABLED) return true;        

    // ========== 关键修改1：替换为单队列索引 ==========
    // 原：uint8_t * const pQueueIdx =  &priorityIdTable[level-1];
    uint8_t * const pQueueIdx = &g_alarmQueueIdx;  // 单队列全局索引

    // 5. 时间戳处理
    getCurrTimestamp(palarm);

    // 6. 进入临界区（双场景适配，保留原有逻辑）
    if (!EnterCritical(alarmMutex)) {
        return false;
    }
		
	
     
    do{ // 确保临界区成对退出（避免后续维护加 break/return 导致漏退出）
        // ========== 关键修改2：存入单队列 ==========
        // 原：alarmTable[level - 1][*pQueueIdx] = *palarm;
        alarmSingleTable[*pQueueIdx] = *palarm;  // 所有告警存入单个数组

        // ========== 关键修改3：更新单队列计数 ==========
        // 原：if(alarmCount[level - 1]<MAX_ALARM_MEM_TABLE)
        if (g_alarmTotalCount < MAX_ALARM_MEM_TABLE) {
            g_alarmTotalCount++;  // 单队列总数自增
        }

        // 队列索引自增（逻辑保留，仅操作单队列索引）
        (*pQueueIdx)++;  

        // 队列满判断：当前索引 >= 最大值时，重置为0（覆盖最旧数据）
        if (*pQueueIdx >= MAX_ALARM_MEM_TABLE) {
            *pQueueIdx = 0;  // 覆盖最旧数据
        }
				
					alarmIsTrigger = true;//设置告警触发
    }while(0);
		

    // 8. 退出临界区（保留原有逻辑）
    ExitCritical(alarmMutex);

    /* N7：把"告警发生时刻"的等级快照进 NC（原对齐预留字节），
       使历史记录的等级不再随优先级配置改动而变化。
       必须在 alarmPostProcess() 之前赋值 —— 它内部会写日志。 */
    palarm->NC = (uint8_t)level;

    return alarmPostProcess(palarm, level);
}








/**
 * @brief 消除告警信息,消除实时告警信息,产生告警恢复日志
 * @param 告警信息数据块
 * @param 
 * @param 
 * @return bool 获取成功返回true，失败返回false
 */
bool AlarmManager::MinusAlarm(Alarm *palarm) {
    // 1. 入参校验：指针非空 + 主类型有效（1~MAX_ALARM_TYPE）
    if ((palarm == NULL) || (palarm->mainType == 0) || (palarm->mainType > MAX_ALARM_TYPE)) {
        return false;
    }

    PriorityLevel level = PRIORITY_DISABLED;
    bool ret = false;

    // 2. 获取警报优先级：根据主类型配置和子类型计算
    ret = get_priority(AlarmPriorityTable[palarm->mainType - 1], 
                       palarm->secondType,
                       &level);
    if (!ret) {
        return false;  // 优先级获取失败，删除失败
    }

    // 3. 禁用优先级无需处理，视为成功（避免误操作空队列）
    if (level == PRIORITY_DISABLED) {
        palarm->isRecover = ALARM_RECOVER;  // 标记为恢复状态
        return true;
    }

    // 4. 优先级有效性校验（仅处理已定义的有效优先级）
    if (level < PRIORITY_NORMAL || level > PRIORITY_IMPORTANT) { // 注意：原PRIORITY_NORMAL改为PRIORITY_GENERAL（与枚举一致）
        return false;  
    }

    // ========== 关键修改1：替换为单队列变量 ==========
    // 原：多队列索引映射 → 现：单队列全局变量
    uint8_t *const pQueueIdx = &g_alarmQueueIdx;       // 单队列索引指针（类成员）
    const size_t COMPARE_BYTES = 4;                    // 仅比较前4字节（关键字段）
    int8_t targetPos = -1;                             // 目标告警位置（-1 表示未找到）

    // 进入临界区（复用已有临界区函数）
    if (!EnterCritical(alarmMutex)) {
        return false;
    }

    // do-while(0) 确保临界区成对退出
    do {
        // 计算有效参数：避免无符号数下溢出（适配单队列）
        const uint8_t currentIdx = *pQueueIdx;
        int8_t count = g_alarmTotalCount;  // 单队列实际存储数（类成员）
        
        // 队列空，无需查找
        if (count <= 0) {
            break;  
        }
        // 计算队列最后一个有效位置（最新告警位置）
        const uint8_t lastPos = (currentIdx == 0) ? (MAX_ALARM_MEM_TABLE - 1) : (currentIdx - 1);

        // 5. 查找目标告警：遍历单队列全部有效数据（最新→最旧，找到即停止）
        for (uint8_t i = 0; i < count; i++) {
            uint8_t scanPos = (lastPos - i + MAX_ALARM_MEM_TABLE) % MAX_ALARM_MEM_TABLE;
            Alarm *currAlarm = &alarmSingleTable[scanPos];  // 单队列数组（类成员）
            
            // 比较前4字节（关键字段），匹配则记录位置
            if (memcmp(currAlarm, palarm, COMPARE_BYTES) == 0) {
                targetPos = scanPos;
                break;
            }
        }

        // 未找到目标告警：退出循环
        if (targetPos == -1) {
            break;  
        }

        // 6. 核心逻辑：单队列场景下的平移（复用原分段平移逻辑，仅调整数组）
        if (targetPos != lastPos) {
            if (targetPos < lastPos) {
                // 场景1：目标在前半段 → 常规连续左移（单队列全局平移）
                uint8_t copyLen = lastPos - targetPos;              // 需平移的元素个数
                Alarm *src = &alarmSingleTable[targetPos + 1];    // 源起始位置（目标下一个元素）
                Alarm *dest = &alarmSingleTable[targetPos];       // 目标起始位置（目标元素）
                memcpy(dest, src, copyLen * sizeof(Alarm));         // 批量平移

                // 清空原lastPos位置
                memset(&alarmSingleTable[lastPos], 0, sizeof(Alarm));
            } else {
                // 场景2：目标在右半段（循环队列跨边界）→ 分段平移
                Alarm zeroData = alarmSingleTable[0];  // 暂存0号位置数据（用于补尾）

                // 步骤2：右半段平移（targetPos+1 ~ MAX-1 → targetPos ~ MAX-2）
                uint8_t rightLen = MAX_ALARM_MEM_TABLE - targetPos - 1;
                if (rightLen > 0) {
                    Alarm *srcRight = &alarmSingleTable[targetPos + 1];
                    Alarm *destRight = &alarmSingleTable[targetPos];
                    memcpy(destRight, srcRight, rightLen * sizeof(Alarm));
                }

                // 步骤3：左半段平移（1 ~ lastPos → 0 ~ lastPos-1）
                uint8_t leftLen = lastPos;  // 1~lastPos 共lastPos个元素
                if (leftLen > 0) {
                    Alarm *srcLeft = &alarmSingleTable[1];
                    Alarm *destLeft = &alarmSingleTable[0];
                    memcpy(destLeft, srcLeft, leftLen * sizeof(Alarm));
                }

                // 步骤4：补尾（zeroData 写到队列最后一位）
                alarmSingleTable[MAX_ALARM_MEM_TABLE - 1] = zeroData;

                // 步骤5：清空原lastPos位置
                memset(&alarmSingleTable[lastPos], 0, sizeof(Alarm));
            }
        } else {
            // 场景3：目标是lastPos → 直接清空，无需平移
            memset(&alarmSingleTable[lastPos], 0, sizeof(Alarm));
        }

        // 7. 更新单队列实际存储数（确保不小于0）
        count--;
        if (count < 0) {
            count = 0;
        }
        g_alarmTotalCount = (uint8_t)count;  // 更新单队列计数（类成员）
        
        // 8. 更新单队列索引（复用原边界处理逻辑）
        if (count <= 0) {
            // 场景1：删除后队列空 → 强制设为0
            *pQueueIdx = 0;
        } else {
            // 场景2：删除后队列非空 → 索引回退1位（循环处理边界）
            *pQueueIdx = (currentIdx == 0) ? (MAX_ALARM_MEM_TABLE - 1) : (currentIdx - 1);
        }

    } while (0);

    // 退出临界区
    ExitCritical(alarmMutex); 
  
    // 处理结果：找到目标告警才需要更新恢复状态
    if (targetPos != -1) {
        palarm->isRecover = ALARM_RECOVER;  // 标记告警已恢复

        getCurrTimestamp(palarm);
        /* N7：恢复记录同样做等级快照（与 AddAlarm 对称），必须在写日志之前 */
        palarm->NC = (uint8_t)level;
        return alarmPostProcess(palarm, level);
    } else {
        // 未找到目标告警 → 返回false
        return false;
    }
}


/**
 * @brief 提取指定优先级的告警数据
 */
Alarm* AlarmManager::ExtractAlarmByPriority(PriorityLevel targetLevel, uint8_t* pCount) {
     // 1. 入参校验
    if (targetLevel <= PRIORITY_DISABLED || targetLevel >= PRIORITY_MAX) {
        if (pCount != NULL) *pCount = 0;
        return NULL;
    }
    if (pCount != NULL) *pCount = 0;

    // 2. 进入临界区
    if (!EnterCritical(alarmMutex)) {
        if (pCount != NULL) *pCount = 0;
        return NULL;
    }

    uint8_t matchCount = 0;
    PriorityLevel curLevel;

    do {
        // 3. 先统计匹配告警数量（但最多只处理100条）
        uint8_t totalMatchCount = 0;
        for (uint8_t i = 0; i < g_alarmTotalCount; i++) {
            if (alarmSingleTable[i].mainType == 0) continue;

            bool ret = get_priority(AlarmPriorityTable[alarmSingleTable[i].mainType - 1],
                                   alarmSingleTable[i].secondType,
                                   &curLevel);
            if (!ret || curLevel == PRIORITY_DISABLED) continue;

            if (curLevel == targetLevel) {
                totalMatchCount++;
                // 提前终止统计，最多只处理100条
                if (totalMatchCount >= MAX_EXTRACT_ALARM_COUNT) {
                    break;
                }
            }
        }

        // 实际要处理的数量 = 匹配数和100的较小值（超出100的直接丢弃）
        matchCount = (totalMatchCount > MAX_EXTRACT_ALARM_COUNT) ? MAX_EXTRACT_ALARM_COUNT : totalMatchCount;
        if (matchCount == 0) break;

        // 4. 使用静态缓冲区，不再动态分配内存
        uint8_t bufIdx = 0;  // 缓冲区0位=最新数据
        uint8_t latestPos = (g_alarmQueueIdx == 0) ? (MAX_ALARM_MEM_TABLE - 1) : (g_alarmQueueIdx - 1);

        // 遍历规则：从latestPos开始，往前遍历，最多取matchCount条（不超过100）
        for (uint8_t i = 0; i < g_alarmTotalCount && bufIdx < matchCount; i++) {
            uint8_t scanPos = (latestPos - i + MAX_ALARM_MEM_TABLE) % MAX_ALARM_MEM_TABLE;
            Alarm* currAlarm = &alarmSingleTable[scanPos];

            if (currAlarm->mainType == 0) continue;

            bool ret = get_priority(AlarmPriorityTable[currAlarm->mainType - 1],
                                   currAlarm->secondType,
                                   &curLevel);
            if (!ret || curLevel != targetLevel) continue;

            // 按「最新→最旧」填充静态缓冲区
            memcpy(&s_extractAlarmBuf[bufIdx], currAlarm, sizeof(Alarm));
            bufIdx++;
        }
    } while (0);

    // 6. 退出临界区
    ExitCritical(alarmMutex);

    // 7. 输出实际获取的数量（最多100）
    if (pCount != NULL) *pCount = matchCount;

    // 返回静态缓冲区地址（无数据时返回NULL）
    return (matchCount > 0) ? s_extractAlarmBuf : NULL;
}








/**
 * @brief 读取不同优先级的实时告警信息（小ID对应最新告警）
 * @param idx  数据索引（1=最新，2=次新，...，extractedCount=最旧）
 * @param pExtractedBuf 查找告警位置
 * @param palarm 告警信息指针
 * @return bool 获取成功返回true，失败返回false
 * @note 1. idx=1 始终是该优先级下最新的告警数据；
 *       2. 内部自动按「最新→最旧」提取数据，无需外部处理顺序。
 */
bool AlarmManager::ReadRealTimeAlarm(uint8_t idx,Alarm* pExtractedBuf, Alarm *palarm) {
    // 1. 基础入参校验
    if ((palarm == NULL)||(pExtractedBuf == NULL)) {
        return false;
    }
 
    if (idx < 1 || idx > MAX_ALARM_MEM_TABLE) {
        return false;
    }

    // 3. 读取数据：idx=1 → 缓冲区0位（最新），idx=2 → 缓冲区1位（次新）...
    *palarm = pExtractedBuf[idx - 1];



    return true;
}


/**
 * @brief 遍历所有告警节点，检测阈值并更新触发状态
 * 核心规则：
 * 1. 仅当告警位未触发（alarm_trigger对应位为0）时，才进行阈值比较
 * 2. alarm_source 在 [alarm_lower, alarm_upper] 内 → 正常（保持0）
 * 3. alarm_source 超出范围 → 触发（设为1）
 * 4. 每个节点按 alarm_count 循环处理所有告警位
 * @return int 成功遍历的节点数，失败返回-1（如互斥锁获取失败）
 */

#define ALARM_BACK_DIFF    5U  // 回差幅度，按需修改，推荐5，核心配置项
int AlarmManager::AlarmRegList_CheckAndUpdateTrigger(void) {
    AlarmRegList* list = &alarmRegList;
    int traversed_node = 0;  // 记录成功遍历的节点数
static	  uint8_t  delayTime = 0;
	    
	    if(delayTime<10){//启动后延时1分钟才产生告警
				   delayTime++;
				   return 0;
			}
	

    // 1. 校验链表有效性
    if (list == NULL || list->head == NULL) {
        return 0;  // 链表为空，遍历0个节点
    }

    // 线程安全保护，防止并发操作/中断重入，原代码保留
    #if USE_RTOS
    if (xAlarmRegMutex == NULL) {
        return ALARM_CHECK_FAIL;
    }
    BaseType_t xMutexResult = xSemaphoreTake(xAlarmRegMutex, pdMS_TO_TICKS(100));
    if (xMutexResult != pdPASS) {
        return ALARM_CHECK_FAIL;
    }
    #else
    __disable_irq();
    #endif

    // 遍历链表所有节点
    AlarmRegNode* curr_node = list->head;
    while (curr_node != NULL) {
        AlarmRegInfo* info = &curr_node->reg_info;

        // 校验节点核心参数，原代码保留，无需新增任何校验
        if (  info->mainType == NULL || info->secondType == NULL || info->behavior == NULL ||
					   info->alarm_source == NULL || info->alarm_upper == NULL || info->triggerMap == NULL) {
            curr_node = curr_node->next;
            continue;
        }
				
				
        uint8_t total_alarm;
				uint8_t alarmNumberInc = 0;
				
				if(info->alarm_cfg == NULL){
      				total_alarm = 1;
				}
				else{
					 if(info->alarm_cfg->alarm_num>0){
						       total_alarm = info->alarm_cfg->alarm_num;
						       alarmNumberInc = info->alarm_cfg->index_enable;
					 }
					 else{
						  total_alarm = 1;
					 }
					 
				}
				
				
				
        
        uint8_t data_len = get_data_type_len(info->ctrlType);
        if (data_len == 0) {
            curr_node = curr_node->next;
            continue;
        }

        // 遍历当前节点的所有告警位
        for (uint8_t alarm_idx = 0; alarm_idx < total_alarm; alarm_idx++) {
					
					


					     if( info->isDisableMap !=NULL ){
								 if(info->isDisableMap->CheckBit(alarm_idx)){
									   continue;
								 }
								 
								 
							 }
					
		
					  const void* source_addr = NULL;
            const void* upper_addr = NULL;
            const void* lower_addr = NULL;
					
					  const uint8_t* main_addr = info->mainType;
					  const uint8_t* second_addr = info->secondType;
					  const AlarmBehavior* behavior_addr = info->behavior;


             if(info->alarm_source != NULL)
            {
							if(info->sourceIncrease == 0) {
									source_addr = info->alarm_source[0];
							} else {
									source_addr = info->alarm_source[alarm_idx];
							}
						}

            // ===== alarm_upper 偏移逻辑 ===== 与source完全一致
						  if(info->alarm_upper != NULL)
            {
							if(info->upperIncrease == 0) {
									upper_addr = info->alarm_upper[0];
							} else {
									upper_addr = info->alarm_upper[alarm_idx];
							}
						}

            // ===== alarm_lower 偏移逻辑 ===== 与source完全一致
						 if(info->alarm_lower != NULL)
            {
							if(info->lowerIncrease == 0) {
									lower_addr = info->alarm_lower[0];
							} else {
									lower_addr = info->alarm_lower[alarm_idx];
							}
						}
						
						
						if (info->mainIncrease > 0 && main_addr != NULL) {
                   main_addr = &(info->mainType[alarm_idx]); 
            }
						
						if (info->secondIncrease > 0 && second_addr != NULL) {
                   second_addr = &(info->secondType[alarm_idx]); 
            }
		
						if (info->behaviorIncrease > 0 && behavior_addr != NULL) {
               behavior_addr = &(info->behavior[alarm_idx]); 
            }
						
						
						// 容错：数据源为空跳过本次循环
            if(source_addr == NULL) {
                continue;
            }


            // ====================== 核心修改开始 ======================
            int is_normal = 1;  // 本次判定的最终正常状态
            // ? 核心1：读取当前告警位的【状态】- 复用 info->alarm_trigger ！！
            // 这一步是回差防抖的灵魂：拿到当前是【正常0】还是【告警中1】
//            int8_t is_alarming = alarm_bitmap_check(info->alarm_trigger, alarm_idx);
//						       if(is_alarming == -1){//返回异常跳过当前节点
//										    continue;
//									 }
						int8_t is_alarming = info->triggerMap->CheckBit(alarm_idx);
						
						

            // ? 核心2：按数据类型做【带回差的双向判定】，无任何冗余逻辑
            switch (info->ctrlType) {
                case DATA_TYPE_UINT32:
                {
                    uint32_t source_val = *(const uint32_t*)source_addr;
                    uint32_t lower_val = 0;
                    uint32_t upper_val = UINT32_MAX;
                    if (lower_addr != NULL) lower_val = *(const uint32_t*)lower_addr;
                    if (upper_addr != NULL) upper_val = *(const uint32_t*)upper_addr;

//                    if (!is_alarming) { // 当前正常 → 用【原始阈值】触发告警
//                        is_normal = (source_val >= lower_val) && (source_val <= upper_val);
//                    } else { // 当前告警中 → 用【回差阈值】恢复正常，核心回差逻辑
//                        uint32_t lower_recover = lower_val + ALARM_BACK_DIFF;
//                        uint32_t upper_recover = upper_val - ALARM_BACK_DIFF;
//                        is_normal = (source_val > lower_recover) && (source_val < upper_recover);
//                    }
//                    break;
									     // 无回差：直接比较
									    is_normal = (source_val >= lower_val) && (source_val <= upper_val);
                      break;
                }
                case DATA_TYPE_UINT16:
                {
                    uint16_t source_val = *(const uint16_t*)source_addr;
                    uint16_t lower_val = 0;
                    uint16_t upper_val = UINT16_MAX;
									  uint16_t lower_backdiff = 0;
									  uint16_t upper_backdiff = 0;
																		
									
									
									  //读取下限阈值 + 下限独立回差 【原有地址偏移逻辑完全保留，只改读取方式】
										if (lower_addr != NULL) {
												// 把void*地址 强制转换为 我们定义的结构体指针，安全无风险
												const AlarmThdWithDiff_t* pLowerCfg = (const AlarmThdWithDiff_t*)lower_addr;
												lower_val = pLowerCfg->threshold;    // 读取下限阈值
												lower_backdiff = pLowerCfg->back_diff;// 读取下限独立回差
										}
										//读取上限阈值 + 上限独立回差 【原有地址偏移逻辑完全保留，只改读取方式】
										if (upper_addr != NULL) {
												// 把void*地址 强制转换为 我们定义的结构体指针，安全无风险
												const AlarmThdWithDiff_t* pUpperCfg = (const AlarmThdWithDiff_t*)upper_addr;
												upper_val = pUpperCfg->threshold;    // 读取上限阈值
												upper_backdiff = pUpperCfg->back_diff;// 读取上限独立回差
										}
									
										
										
										 if(lower_val >= upper_val) {
													is_normal = 1;
													break;
											}
									     

                    if (!is_alarming) {
                        is_normal = (source_val >= lower_val) && (source_val <= upper_val);
                    } else {
																					
											  uint16_t lower_recover = (lower_val + lower_backdiff) < UINT16_MAX ? (lower_val + lower_backdiff) : UINT16_MAX;
                        uint16_t upper_recover = (upper_val - upper_backdiff) > 0 ? (upper_val - upper_backdiff) : 0;
											
											
											
										    if(lower_recover >= upper_recover) {
                         lower_recover = lower_val;
                         upper_recover = upper_val;
                        }
												
                        is_normal = (source_val > lower_recover) && (source_val < upper_recover);
                    }
                    break;
                }
                case DATA_TYPE_UINT8:
                {
                    uint8_t source_val = *(const uint8_t*)source_addr;
                    uint8_t lower_val = 0;
                    uint8_t upper_val = UINT8_MAX;
                    if (lower_addr != NULL) lower_val = *(const uint8_t*)lower_addr;
                    if (upper_addr != NULL) upper_val = *(const uint8_t*)upper_addr;

                         //单字节（数字量）判断不支持回差
									      is_normal = (source_val >= lower_val) && (source_val <= upper_val);
                    break;
                }
                case DATA_TYPE_INT16: // 有符号数兼容，比如负数温度/电流，逻辑不变
                {
                    int16_t source_val = *(const int16_t*)source_addr;
                    int16_t lower_val = INT16_MIN;
                    int16_t upper_val = INT16_MAX;
                    if (lower_addr != NULL) lower_val = *(const int16_t*)lower_addr;
                    if (upper_addr != NULL) upper_val = *(const int16_t*)upper_addr;

                    if (!is_alarming) {
                        is_normal = (source_val >= lower_val) && (source_val <= upper_val);
                    } else {
                        int16_t lower_recover = lower_val + ALARM_BACK_DIFF;
                        int16_t upper_recover = upper_val - ALARM_BACK_DIFF;
                        is_normal = (source_val > lower_recover) && (source_val < upper_recover);
                    }
                    break;
                }
                default:
                    is_normal = 1;
                    break;
            }

            // ? 核心3：状态跳变时才执行Add/MinusAlarm，杜绝重复调用！！
            // 这是解决你原代码「反复告警」的核心
            if (is_normal) {
                // 正常：只有【之前告警中】，现在才需要恢复
                if (is_alarming) {
                    Alarm tmpalarm = {
                     (DeviceType )((*main_addr)&0x0F), (*second_addr)&0x0F, *behavior_addr,
									(alarmNumberInc == 1)?alarm_idx:NO_NUM, ALARM_UNRECOVER, 0,
                        get_source_value_as_uint32(source_addr, info->ctrlType), 0
                    };
                    MinusAlarm(&tmpalarm);
                    //alarm_bitmap_clear(info->alarm_trigger, alarm_idx); // 清除状态位
										info->triggerMap->ClearBit(alarm_idx);
										alarmShowFresh = 1;
                }
            } else {
                // 异常：只有【之前正常】，现在才需要触发
                if (!is_alarming) {
                    Alarm tmpalarm = {
                     (DeviceType )((*main_addr)&0x0F), (*second_addr)&0x0F, *behavior_addr,
                    (alarmNumberInc == 1)?alarm_idx:NO_NUM, ALARM_UNRECOVER, 0,
                        get_source_value_as_uint32(source_addr, info->ctrlType), 0
                    };
                    AddAlarm(&tmpalarm);
                    //alarm_bitmap_set(info->alarm_trigger, alarm_idx); // 置位状态位
										info->triggerMap->SetBit(alarm_idx);
										alarmShowFresh = 1;
                }
            }
            // ====================== 核心修改结束 ======================

        }
        traversed_node++;
        curr_node = curr_node->next;
    }

    // 解锁/开中断，原代码保留
    #if USE_RTOS
    xSemaphoreGive(xAlarmRegMutex);
    #else
    __enable_irq();
    #endif

    return traversed_node;
}



























