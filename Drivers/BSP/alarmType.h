#ifndef  __ALARMTYPE_H
#define  __ALARMTYPE_H



#include "gd32f4xx.h"
#include "./SYSTEM/RTC/rtc.h"
#include "./BSP/LogRecord/LogRecord.h"
#include "./BSP/GeneralData.h"
#include "bitmap.h"
#include <string.h>
#include "../ParaAccess.h"   /* P2 参数访问注入 */




#define MAX_ALARM_TYPE 6
#define MAX_ALARM_MEM_TABLE 100
#define DEFAULT_TIMESTAMP    0x5E0E1C00  // 默认时间戳：2025-01-01 00:00:00

#define ALARM_CHECK_FAIL    -1
#define ALARM_CHECK_EMPTY   0

#define AC_STOP 0xE0
#define AC_ON   0x0E

/* P2 参数访问注入：告警优先级的持久化经此回调（User 层桥接参数系统） */
void AlarmType_SetParaAccess(PfnParaGet getFn, PfnParaSet setFn);






 enum{
	 A_HIGH =0,
	 B_HIGH,
	 C_HIGH,
	 A_LOW,
	 B_LOW,
	 C_LOW,
	 A_LACK,
	 B_LACK,
	 C_LACK
 };


 enum{
	 DCV_HIGH = 0,
	 DCV_LOW,
	 DCOI_HIGH,//直流电流过高
	 DCII_HIGH,//直流电流过高
	  FQR_HIGH,//频率过高
	   FQR_LOW, //频率过低
	 TEMP_HIGH,//温度过高
	  TEMP_LOW, //温度过低
	 HUMI_HIGH,//湿度过高
	  HUMI_LOW,//湿度过低
	    AC_OFF //交流停电
 };


enum{
	 FIRST_DOWN = 0,
	SECOND_DOWN = 1,
   THIRD_DOWN = 2,
	FOURTH_DOWN = 3,
	 FIFTH_DOWN = 4,
};
 


#define NO_NUM         0x7F            // 无编号标志，取告警编号的最大取值作为无编号标志


// 1. 交流告警枚举（NONE=0，依次递增）
typedef enum{
    AC_NONE = 0,          // 无状态
    AC_VOLTAGE,           // 电压（1）
    AC_CURRENT,           // 电流（2）
    AC_FREQUENCY,         // 频率（3）
    AC_LIGHTNING_PROTECTION,             // 防雷（4）
    AC_IO_SWITCH,         // 输入/输出开关（5）
    AC_POWER_OUT      // 停电（6）
}ACState;

// 2. 直流告警枚举（NONE=0，依次递增）
typedef enum{
    DC_NONE = 0,          // 无状态
    DC_VOLTAGE,           // 直流电压（1）
    DC_CURRENT,           // 负载电流（2）
    DC_LOAD_FUSE,         // 负载保险丝（3）
    DC_LOAD_OFF          // 一次下电（4）
}DCState ;

// 3. 电池告警枚举（NONE=0，依次递增）
typedef enum{
    BATTERY_NONE = 0,                  // 无状态
    BATTERY_VOLTAGE,                   // 电压（1）
    BATTERY_CELL_TEMP,                 // 电芯温度（2）
	  BATTERY_ENV_TEMP,                  // 环境温度（3）
    BATTERY_CHARGE_DISCHARGE_DIFF,     // 充放电压差（4）
    BATTERY_CHARGE_CURRENT,            // 充电电流（5）
    BATTERY_FUSE,                      // 保险丝（6）
    BATTERY_CHARGE,                    // 放电（7）
    BATTERY_POWER_OFF,                 // 下电（8）
    BATTERY_FAULT                      // 故障（9）
}BatteryState;

// 4. 模块类型告警枚举（NONE=0，依次递增）
typedef enum{
    MODULE_NONE = 0,          // 无模块
    MODULE_RECTIFIER,         // 整流器（1）
    MODULE_PV,                // 光伏（2）
    MODULE_DC_DC              // DC/DC（3）
}ModuleType;

// 5. 监控告警枚举（NONE=0，依次递增）
typedef enum{
    MONITOR_NONE = 0,                  // 无监控项
    MONITOR_DOOR,                      // 门磁（1）
    MONITOR_WATER,                     // 水浸（2）
    MONITOR_SMOKE,                     // 烟雾（3）
    MONITOR_LIGHTNING_PROTECTION,      // 防雷（4）
    MONITOR_FAN,                       // 风扇（5）
    MONITOR_AIR_CONDITIONER,           // 空调（6）
    MONITOR_GENERATOR,                 // 油机（7）
	  MONITOR_LOAD_FUSE,                 //负载保险丝 (8)
	  MONITOR_BATT_FUSE,                  //电池保险丝(9)
    MONITOR_ENV_TEMP,                  // 环境温度（10）
    MONITOR_ENV_HUMIDITY,              // 环境湿度（11）
	 
}MonitorItem;

// 6. 开关控制/扩展告警枚举（NONE=0，依次递增）
typedef enum{
    SWITCH_NONE = 0,                  // 无状态
    SWITCH_VOLTAGE,                   // 电压（1）
    SWITCH_CURRENT,                   // 电流（2）
    SWITCH_POWER_OFF,                 // 下电（3）
    SWITCH_FUSE,                      // 保险丝（4）
    SWITCH_FAULT,                     // 故障（5）
    SWITCH_REVERSE_CONNECTION,        // 反接（6）
    SWITCH_TEMPERATURE                // 温度（7）
} SwitchState;

//告警设备类型
typedef enum{
    DEVICE_NONE = 0,          // 0：无模块
    DEVICE_AC,          // 1：交流状态（对应原 ACState）
    DEVICE_DC,          // 2：直流状态（对应原 DCState）
    DEVICE_BATTERY,     // 3：电池状态（对应原 BatteryState）
    DEVICE_MODULE,       // 4：模块类型（对应原 ModuleType）
    DEVICE_MONITOR_ITEM,      // 5：监控项（对应原 MonitorItem）
    DEVICE_SWITCH_STATE       // 6：开关控制/扩展状态（对应原 SwitchState）
} DeviceType;

//告警优先级
typedef enum {
    PRIORITY_DISABLED = 0,  // 禁用
    PRIORITY_NORMAL   = 1,  // 一般
    PRIORITY_SECONDARY= 2,  // 次要
    PRIORITY_IMPORTANT= 3,  // 重要
	  PRIORITY_MAX = 4
} PriorityLevel;

// 告警恢复状态枚举
typedef enum {
    ALARM_UNRECOVER = 0,  // 未恢复（在当前告警中）
    ALARM_RECOVER = 1     // 已恢复（告警已消失）�
} AlarmRecoverState;

enum AlarmBehavior
{
	   NO=0,//无
	   LOW_V,//低
	   HIGH_V,//高
	   UNNOMAL,//异常
	   BREAK,//断开
	   DOWNELE,//下电
	   BROKEN,//故障
	   COMM_BROKEN,//通信故障
	   STOP_SUPPLY,//停电
	   RECOVER_SUPPLY, //恢复
	   LOW_VOLT,//低压
	   StopAC,
	   MAX_BEH
};



// 告警子类型专用类型
typedef uint8_t SecondAlarmType;



//告警信息数据结构
typedef struct{
	  
	DeviceType  mainType:4;//设备主类型,取值范围0~15
	SecondAlarmType secondType:4;//告警子类型,取值范围0~15
	AlarmBehavior behavior;   //告警行为类型
	uint8_t number:7;   //告警编号,取值范围0~127
	AlarmRecoverState isRecover:1;//告警恢复状态,  0=未恢复（在当前告警中），1=已恢复（告警已消失）
	/* N7：原为对齐预留位（全仓无任何读写），现用作"告警发生时刻的等级快照"，
	   取值 = PriorityLevel（0 = 未分级/旧记录，1 = 一般，2 = 次要，3 = 重要）。
	   为什么要快照：等级原先只在 SNMP/界面查询时用 GetPriorityTable() 现查，
	   一旦改动优先级配置，全部历史告警的等级会跟着一起变（历史被篡改）。
	   ⚠ 本字段必须保持 1 字节：saveAlarmLog()/readAlarmLog() 的 16 字节
	     读写缓冲区依赖 sizeof(Alarm) 不变（LOG_DATA_SIZE = 14 = 2 头 + 12 数据）。 */
	uint8_t NC;
	uint32_t value;     //告警当前数值
	uint32_t timestamp; // 告警产生时间戳（4字节，uint32_t）
	
}Alarm;


typedef void (*trap_callback_t)(Alarm *palarm, PriorityLevel level);

/**
 * @brief 告警源数据类型枚举，与 AlarmRegInfo.ctrlType 严格一一对应
 * ctrlType占2位位宽，取值范围0~3，枚举值严格对应，禁止任何越界使用
 * 枚举值 = ctrlType值 = switch分支case值，三位一体，保证匹配
 */
typedef enum
{
    DATA_TYPE_UINT32 = 0,    // 0：无符号32位整型（对应原ctrlType=0）
    DATA_TYPE_UINT8  = 1,    // 1：无符号8位整型（对应原ctrlType=1）
    DATA_TYPE_UINT16 = 2,    // 2：无符号16位整型（对应原ctrlType=2）
    DATA_TYPE_INT16  = 3     // 3：有符号16位整型（对应原ctrlType=3）
} AlarmDataType_E;



typedef struct {
    uint16_t threshold;  // 阈值（上限阈值 / 下限阈值）
    uint16_t back_diff;  // 阈值对应的独立回差值（上限回差 / 下限回差）
} AlarmThdWithDiff_t;

// 2. 封装告警数目 + 索引使能 结构体（替代原离散uint8_t变量：告警数量 + 索引使能位）
// 对应原 const uint8_t* alarm_count; 指针指向的数据，统一封装
typedef struct {
    uint8_t  alarm_num;     // 告警数目（原 *alarm_count）
    uint8_t  index_enable;  // 索引使能位（原 *(alarm_count+1) 指针偏移读取的数据）
} AlarmEnNum_t ;

/**
 * @brief 告警注册信息结构体（优化版）
 * 合并触发状态指针，支持位图记录多个告警的触发状态
 * - 每1个uint8_t单元可记录8个告警的触发状态（1位=1个告警）
 * - 超过8个告警时自动使用下一单元扩展，n个告警需 ceil(n/8) 个uint8_t
 */
typedef struct AlarmRegInfo {
    const void** alarm_source;    // 告警源：指向告警模拟量/数据的指针（多类型）
    const void** alarm_upper;     // 告警上限：指向告警阈值上限的指针（多类型）
    const void** alarm_lower;     // 告警下限：指向告警阈值下限的指针（多类型）
    const AlarmEnNum_t * alarm_cfg;  // 告警数量与配置，指向告警条数支持索引的指针（uint8_t类型）
    Bitmap* triggerMap;     // 告警触发状态位图指针（每一位记录一个告警的触发状态）
                                 // - 位值=1：对应告警触发
                                 // - 位值=0：对应告警未触发
                                 // - 字节数组索引：index = 告警序号 / 8
                                 // - 位偏移：offset = 告警序号 % 8
	
	  uint8_t  *mainType ;//设备主类型,取值范围0~15
	  uint8_t *secondType;//告警子类型,取值范围0~15
	  AlarmBehavior  * behavior;   //告警行为类型
	  AlarmDataType_E ctrlType:2; //数据类型控制 0=uint32_t ,1=uint8_t, 2=uint16_t, 3=int16_t
	  uint8_t sourceIncrease:1;    // 1bit: 0=alarm_source固定  1=按位偏移随alarm_count偏移
    uint8_t upperIncrease:1;     // 1bit: 0=alarm_upper固定   1=按位偏移随alarm_count偏移
	
    uint8_t lowerIncrease:1;     // 1bit: 0=alarm_lower固定   1=按位偏移随alarm_count偏移 
    uint8_t mainIncrease:1;      // 1bit: 0=pMainType指针固定  1=指针地址随alarm_count偏移
    uint8_t secondIncrease:1;    // 1bit: 0=pSecondType指针固定 1=指针地址随alarm_count偏移
	  uint8_t behaviorIncrease:1;  // 1bit: 0=behavior指针固定   1=指针地址随alarm_count偏移
		//uint8_t *isDisableAlarm ;
		 Bitmap * isDisableMap;
	
} AlarmRegInfo;

/**
 * @brief 告警注册信息链表节点
 */
typedef struct AlarmRegNode {
    AlarmRegInfo reg_info;       // 告警注册信息结构
    struct AlarmRegNode* next;   // 指向下一个注册节点的指针
} AlarmRegNode;

/**
 * @brief 告警注册链表管理结构体
 */
typedef struct AlarmRegList {
    AlarmRegNode* head;          // 链表头节点指针
    AlarmRegNode* tail;          // 链表尾节点指针（优化尾部插入效率）
    uint16_t node_count;         // 链表中节点数量
} AlarmRegList;


typedef struct ParaMap {
	  uint16_t paraName;
	  DeviceType devType;
} ParaMap;



enum AlarmParaIdx {
    NO_ID = 0,               // 无效ID
    SET_OVER_AC_VOLT,        // 交流过压阈值（对应原AC_VOLT_THD 35）
    SET_LOW_AC_VOLT,         // 交流欠压阈值
    SET_OVER_AC_FRQ,         // 交流过频阈值（对应原AC_FRQ_THD 36）
    SET_LOW_AC_FRQ,          // 交流欠频阈值
    SET_OVER_TEMP,        // 过温阈值（对应原TEMP_TMP 37）
    SET_LOW_TEMP,         // 欠温阈值
	  SET_OVER_HUMI,           // 湿度过高
	  SET_LOW_HUMI,            // 湿度过低
    SET_OVER_DC_VOLT,        // 直流过压阈值（对应原DC_VOLT_THD 35）
    SET_LOW_DC_VOLT,         // 直流欠压阈值
    SET_ALARM_EN,            // 告警使能（对应原ALARM_EN 36）
    SET_DI_MODE,             // DI模式配置（对应原DI_MODE_CONFIG 37）
    SET_DI_CTR,              // DI控制模式
    SET_DI_TYPE,             // DI告警类型（替代原DI_ALARM_TYPE1/2/3）
};




///**
// * @brief 计算存储n个告警所需的uint8_t数组长度
// * @param alarm_count 告警总数
// * @return 所需数组长度（向上取整）
// */
#define ALARM_BITMAP_BUF_LEN(alarm_count) \
    ( (alarm_count + 7) / 8 )  /* �ȼ��� ceil(alarm_count / 8) */

// --------------- 告警类封装 ---------------
class AlarmManager {
private:
    // 私有成员：多队列存储（替代原全局变量 alarTable）
//    Alarm alarmTable[MAX_VALID_PRIORITY][MAX_ALARM_MEM_TABLE];// 
//    uint8_t priorityIdTable[MAX_VALID_PRIORITY];
//    uint8_t alarmCount[MAX_VALID_PRIORITY];
    
    AlarmRegList alarmRegList;



     // ========== 替换原有队列变量 ==========
    uint8_t g_alarmQueueIdx;          // 队列当前存储位置
    uint8_t g_alarmTotalCount;        // 队列中告警数量
    Alarm alarmSingleTable[MAX_ALARM_MEM_TABLE];  // 单队列告警的统一存储数组

   

#if USE_RTOS
    SemaphoreHandle_t alarmMutex;
     SemaphoreHandle_t xAlarmRegMutex;
   
#endif

// ------------------------------ 内联辅助函数 ------------------------------
/**
 * @brief 初始化告警注册链表
 * @param list 指向链表管理结构体的指针
 */
static inline void AlarmRegList_Init(AlarmRegList* list) {
    if (list != NULL) {
        list->head = NULL;
        list->tail = NULL;
        list->node_count = 0;
    }
}

// 内联函数：获取数据类型长度（根据ctrlType）
static inline uint8_t get_data_type_len(uint8_t ctrlType) {
    switch (ctrlType) {
        case 0: return sizeof(uint32_t);  // uint32_t
        case 1: return sizeof(uint8_t);   // uint8_t
        case 2: return sizeof(uint16_t);  // uint16_t
        case 3: return sizeof(int16_t);   // int16_t
        default: return 0;  // 无效类型
    }
}

// 内联函数：根据ctrlType获取source值并转换为uint32_t（填充Alarm结构体value字段）
static inline uint32_t get_source_value_as_uint32(const void* source_addr, uint8_t ctrlType) {
    switch (ctrlType) {
        case DATA_TYPE_UINT32 : return (uint32_t)*(const uint32_t*)source_addr;  // uint32_t→uint32_t
        case DATA_TYPE_UINT8  : return (uint32_t)*(const uint8_t*)source_addr;   // uint8_t→uint32_t
        case DATA_TYPE_UINT16 : return (uint32_t)*(const uint16_t*)source_addr;  // uint16_t→uint32_t
        case DATA_TYPE_INT16  : return (uint32_t)*(const int16_t*)source_addr;   // int16_t→uint32_t（符号扩展不影响存储）
        default: return 0;
    }
}

/**
 * @brief 告警写日志
 * @param 告警信息数据块
 * @param 
 * @param 
 * @return bool 获取成功返回true，失败返回false
 */
static inline bool saveAlarmLog(Alarm *palarm){
	
	if(palarm == NULL){
		return false ;
	}
	
	 uint8_t saveBuf[16] = {0}; //16字节为写日志长度：第1字节填充，从第2字节写数据，直到第13字节（共12字节数据），第14、15字节为日志写校验值
	 
	 const uint8_t initPos = 2; //从日志的第二字节开始存放
	 
	 memcpy( &saveBuf[initPos],palarm,sizeof(Alarm));
	 
	 uint8_t ret;
	 
	 ret = warnLog.Log_Write(saveBuf);
	
	  return (ret == LOG_WRITE_OK);
	
}



bool set_priority(uint32_t* priority_storage, uint8_t type, PriorityLevel level);
bool get_priority(uint32_t priority_storage, uint8_t type, PriorityLevel* level);

bool AddAlarm(Alarm *palarm);
bool alarmPostProcess(Alarm *palarm, PriorityLevel level);
	

public:
	


volatile trap_callback_t alamTrapFun;
bool MinusAlarm(Alarm *palarm);
	
/**
 * @brief  读取指定序号的告警日志数据到Alarm结构体
 * @param  palarm  指向Alarm结构体的指针，用于存放读取的告警数据
 * @param  logIdx  需要读取的日志序号（对应Log_Read的index参数）
 * @retval true    读取成功，palarm中填充了相应的告警数据
 * @retval false   读取失败（空指针/日志序号无效/底层接口返回错误）
 * @note   与saveAlarmLog完全对称，使用16字节缓冲区（前2字节填充），底层有校验
 */
bool readAlarmLog(uint32_t logIdx, Alarm *palarm)
{
    // 1. 参数合法性校验：输出指针不能为空
    if (palarm == NULL)
    {
        return false;
    }

    // 2. 使用16字节读取缓冲区（与写日志完全一致，默认填0）
    uint8_t readBuf[16] = {0};
    const uint8_t initPos = 2;  // 与写日志对齐：从第2字节开始存放告警数据

    // 3. 调用底层日志接口，读取指定序号的日志数据到缓冲区
    int8_t ret = warnLog.Log_Read(logIdx, readBuf);
		
		if(readBuf[1] == 'H') return false;//排除日志中的无效记录

    // 4. 读取成功则拷贝数据到Alarm结构体，失败直接返回false
    if (ret >= 0)
    {
        // 从缓冲区的第2字节（共12字节Alarm数据）拷贝到目标结构体
        memcpy(palarm, &readBuf[initPos], sizeof(Alarm));
        return true;
    }
    else
    {
        return false;
    }
}   





    // 公有成员：告警优先级配置表（替代原全局变量 AlarmPriorityTable）
    uint32_t AlarmPriorityTable[MAX_ALARM_TYPE];// 

    // --------------- 私有成员函数 ---------------

   
    // --------------- 构造函数：初始化成员变量---------------
 AlarmManager() {
        alarmShowFresh = 1;

        // 1. 初始化优先级配置表为0（默认所有子类型均为最高优先级）
        for (uint8_t i = 0; i < MAX_ALARM_TYPE; i++) {
            AlarmPriorityTable[i] = 0xFFFFFFFF;
        }

        // 3. 初始化队列存储为0（清除所有旧数据）			
        memset(alarmSingleTable, 0, sizeof(alarmSingleTable));
				g_alarmQueueIdx = 0; 
				g_alarmTotalCount = 0; 
				
				AlarmRegList_Init( &alarmRegList );
				alarmIsTrigger = false;
				alamTrapFun = NULL;

// 4. FreeRTOS互斥锁初始化（创建成功后自动获得锁）
#if USE_RTOS
        alarmMutex = xSemaphoreCreateMutex();
        // 检查互斥锁创建是否成功（FreeRTOS内存不足时可能失败）
        if (alarmMutex == NULL) {
             printf("Error: 互斥锁创建失败，临界区保护失效！\n");
        }
				
				 xAlarmRegMutex = xSemaphoreCreateMutex();
				
				  if (xAlarmRegMutex == NULL) {
             printf("Error: 互斥锁创建失败，临界区保护失效！\n");
        }
				
#endif
}






//------------------ 析构函数------------------------------
 ~AlarmManager() {
        // FreeRTOS模式下删除互斥锁（确保资源释放）
#if USE_RTOS
        if (alarmMutex != NULL) {
            vSemaphoreDelete(alarmMutex);
            alarmMutex = NULL;
        }
				
				if (xAlarmRegMutex != NULL) {
            vSemaphoreDelete(xAlarmRegMutex);
            alarmMutex = NULL;
        }
				
				
#endif
}
 


volatile uint8_t alarmShowFresh;
volatile bool alarmIsTrigger;

/* 当前未恢复（实时）告警总数：0 = 系统无告警。
   AddAlarm() 入库时自增、MinusAlarm() 恢复时自减（见 alarmType.cpp）。
   供 SNMP systemStatus(1.3.6.1.4.1.61739.2.1.1.1) 读取 ——
   该对象修复前恒返回 0，会让 NMS 误判"设备永远正常"。 */
uint8_t GetActiveAlarmCount(void) const { return g_alarmTotalCount; }

/* N10：设备健康聚合（供 SNMP 单一 OID 判定"设备是否正常"）。
   返回**位图**，位定义与 MIB 对象 deviceHealthStatus(.2.1.1.9) 的 DESCRIPTION 严格一致：
     bit0 (0x01) 有未恢复告警            bit1 (0x02) 存在"重要"(PRIORITY_IMPORTANT)级未恢复告警
     bit2 (0x04) 保留 —— 交流停电由 SNMP 层叠加（本类不持有该数据）
     bit3 (0x08) 保留 —— 温度传感器故障由 SNMP 层叠加（N6 的 g_tempSensorFault）
     bit4 (0x10) 有未恢复的**模块**告警   bit5 (0x20) **电池**告警
     bit6 (0x40) **交流**告警            bit7 (0x80) 保留（恒 0）
   为什么必须封装在类内：alarmSingleTable / g_alarmQueueIdx 是 private 成员，
   调用方（SNMP 层）无法自行遍历。 */
uint8_t GetHealthFlags(void);

void LoadPriorityTabe(void);	
bool SetPriorityTabe( DeviceType dev,uint8_t type, PriorityLevel level);		
bool GetPriorityTable(DeviceType dev,uint8_t type, PriorityLevel *level);		
		
AlarmRegNode*AlarmRegNode_Create(uint8_t *mainType,
                                 uint8_t *secondType,
                                 AlarmBehavior *behavior,

                                 const void** source,
																 const void** upper,
																 const void** lower,
																 const AlarmEnNum_t * cfg,	 
																 //uint8_t* trigger_buf,
																 Bitmap* triggerMap,
																 uint8_t ctrlTypeBit = DATA_TYPE_UINT16,
				                         //uint32_t * isDisable = NULL
																  Bitmap * isDisableMap = NULL
																 );

int  AlarmRegList_AddNode(AlarmRegNode* node);
																 
int AlarmRegList_CheckAndUpdateTrigger(void);

																 
													 														 
																 
Alarm* ExtractAlarmByPriority(PriorityLevel targetLevel, uint8_t* pCount); 	

bool ReadRealTimeAlarm(uint8_t idx ,Alarm* pExtractedBuf, Alarm *palarm );												 

};


extern AlarmManager gAlarmManager;

int8_t alarm_bitmap_check(const uint8_t* bitmap_ptr, uint32_t bit_idx);
int8_t alarm_bitmap_clear(uint8_t* bitmap_ptr, uint32_t alarm_idx);
int8_t alarm_bitmap_set(uint8_t* bitmap_ptr, uint32_t alarm_idx);





#endif