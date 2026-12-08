#ifndef  __GENERAL_DATA_H
#define  __GENERAL_DATA_H


#define USE_RTOS 1   // 0=裸机场景，1=FreeRTOS场景（按需修改)

// --------------- 场景依赖头文件（自动适配）---------------
#if USE_RTOS
// FreeRTOS依赖（需确保项目已配置FreeRTOS）
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#endif
#include <stdint.h>
#include <stdbool.h>

#define    DELAY_SCALE  360000 //0.1小时 6（分钟） * 60（秒） * 1000（毫秒）



//模块交流数数据
typedef struct{
	 uint16_t Vac[3];
	 uint16_t Iac[3];
	 uint32_t Pac[3];         // 各相输入功率（0.1W）
	 uint16_t fqr;
	 uint32_t totalEnergy;
	 uint32_t totalPowr;
	 uint8_t timeOutAcCount[3];
	 uint16_t totalInputCur;
	 uint8_t isAcStop;
}
AcData;

extern AcData *gmoduleAC;
extern AcData *gmoduleACdc;


//模块数据
typedef struct{
	
	uint32_t _warnstatus;  //模块告警状态0
	uint32_t _inputEnergy; //输入电能 4
	//---------------------------
	uint16_t _Vo;//输出电压 8
	uint16_t _Io;//输出电流 10
	
	uint16_t _Va;//输入电压 12
	uint16_t _Ii;//输入电流 14
	
	uint16_t _frq;//交流频率 16
	uint16_t _Temp;//模块温度 18
	
	uint16_t _getV;//设定电压20
	uint16_t _getlimitI;//设定限流值;22
	
	uint16_t _setlimitI;//设置限流值;24
	uint16_t _inputPower;//输入功率 26
	//-------------------------
	uint8_t _warnning;//告警 28
	uint8_t _setonff;//设置开关机 29
	
	uint8_t _phyaddr;//物理地址 30
	uint8_t _onoff;//开关状态 31
	uint8_t _type;//模块类型 32
	uint8_t _RateI;// 模块客定电流 33
	
	uint8_t _efficien;//效率 34
	uint8_t _loadfact;//负载率 35
} ModuleData;


extern ModuleData   *gRecData;
extern ModuleData   *gPvData;



//模块管理
typedef struct{
	uint32_t moduleCommStatus;
	uint32_t romveModuleMasklist;
	uint8_t  moduleCount;//更新模块实时数量
	uint8_t  moduleMaxCount;//已获取模块最大数数量	
	uint8_t  moduleCountPrev;  //上一次模块总数（用于检测变化）
	uint8_t  moduleCountA;     //A相模块数
	uint8_t  moduleCountB;     //B相模块数
	uint8_t  moduleCountC;     //C相模块数
	uint16_t singlelimitP_A;   //A相单模块输出功率（W）
	uint16_t singlelimitP_B;   //B相单模块输出功率（W）
	uint16_t singlelimitP_C;   //C相单模块输出功率（W）
	uint16_t setModuleVoltage;
	uint16_t totalModuleCurr;
	uint16_t totalRate;//总额定容量
	uint32_t onoffSrcBitmap;   // 开关机来源: bit i → 0=用户主动, 1=自动/休眠
	uint32_t onoffReadyBitmap; // 首次 _onoff 读取标记: bit i → 1=已就绪, 0=未就绪
}
ModuleManage;


typedef enum{
	 NoPara = 0,
	 SetTrackMode,
	 SetCurLimitCoeff,
	 SetIsPbBattery,
	 SetAutoEqualEn,
	 SetEqualStartCoef,
	 SetEqualExitCoef,
	 SetEqualExitDuration,
	 SetEqualExitMaxDuration,
	 SetFloatLockDuration,
	 SetBattTestDuration,
	 SetBattRateCap1,    
	 SetBattRateCap2,
	 SetBattRateCap3,
	 SetBattRateCap4,
	 SetBattCurEn1,
	 SetBattCurEn2,
	 SetBattCurEn3,
	 SetBattCurEn4,
	 SetBattCurRange1,
	 SetBattCurRange2,
	 SetBattCurRange3,
	 SetBattCurRange4,
	 SetBattFloatVolt,
	 SetBattEqualVolt,
	 SetBattTestVolt,
	 SetLowLimitVolt,
	 SetResetSocSoh,
	 SetAutoEqualPeriodEn,   // 周期均充使能(0禁用/1使能),存于PB_EN_PARA bit8-15
	 SetAutoEqualPeriod      // 周期均充周期值(0.1天精度),存于PB_SET_EQUAL_PERIOD(131)
	 
}SetParaId;




extern ModuleManage *gRecMange;    //在canruleln中定义
extern ModuleManage *gPvMange;  //在canruleln中定义


//系统参数
extern uint16_t BattVolt;   //系统电压
/* 温度值（0.01℃）：正常为真实值；传感器故障时保持修复前的占位值 2500（= 25.00℃）。
   注意：tempVal[0] 同时被 LCD / YD-T1363 / 本机过温欠温告警判据引用，因此这里
   刻意不写哨兵，保证"传感器故障"不会连带改变显示、协议和告警行为。
   对外可区分性由 SNMP 层完成，见下面的 g_tempSensorFault。 */
extern int16_t tempVal[2];  //环境或电池 温度 在main中定义
/* 温度传感器故障标志（N6）：bit0 = 通道1，bit1 = 通道2，1 = 该通道传感器故障。
   由 freertos_demo.cpp 的 TempChannelUpdate() 维护；
   SNMP TempGet() 据此把对应温度点返回 SNMP_VALUE_NOT_AVAILABLE(-32768)，
   使 NMS 能区分"真实的 25.00℃"与"传感器未接/断线/短路"。 */
extern volatile uint8_t g_tempSensorFault;
extern int16_t battI1,battI2,BaseBattI1,BaseBattI2,showBatt1,showBatt2;//电池电流 battI1,battI2为实际电流，battI1,battI2为展示电流





//全局函数声明



//C++文件中定义的普通函数
#ifdef __cplusplus  
extern "C" {
#endif

// U盘导出类型选择 (0=告警, 1=运行记录, 2=事件记录, 3=操作日志)
extern volatile uint8_t g_usb_export_type;

// U盘导出进度（供显示任务读取）
extern volatile uint8_t  g_export_in_progress;
extern volatile uint32_t g_export_cur;
extern volatile uint32_t g_export_total;

// U盘是否含有 peak.bin（由 USB 挂载成功后置位，拔出清零；显示任务据此决定是否允许进入导入页）
extern volatile uint8_t  g_peak_bin_present;

// U盘是否已挂载（f_mount 成功后置位，拔出/断开清零；菜单据此决定是否允许进入 U盘操作）
extern volatile uint8_t  g_usb_mounted;

// U盘导出因底层不可恢复而需用户重插（ExportRemountFatFS 失败时置位，重插清零）
extern volatile uint8_t  g_usb_need_replug;

// U盘导出触发请求（菜单 → USB任务单向通知）
extern volatile uint8_t  g_usb_export_trigger;

// Parafat参数U盘文件检测标志
extern volatile uint8_t  g_parafat_bin_present;

// PDU（配电单元）参数导入（pdu.bin）
extern volatile uint8_t  g_pdu_bin_present;
extern volatile uint8_t  g_pdu_import_state;
extern volatile uint8_t  g_pdu_import_failcode;
extern volatile uint32_t g_pdu_import_progress;
extern volatile uint32_t g_pdu_import_total;
extern volatile uint32_t g_pdu_import_valid;

// Parafat Flash 导出统计
extern volatile uint32_t g_pf_export_valid;
extern volatile uint32_t g_pf_export_invalid;
	
	  int16_t  GetOutCurr(void);
    int16_t  GetLoadCurr(void);
	  int16_t  GetTotalBattCurr(void);
	  uint8_t  SnmpGetBattStatus();
	  uint16_t snmpGetBattSoc(void);
	  uint8_t  SnmpGetActiveAlarmCount(void);
	  int16_t  SnmpGetEnvHumidity(void);
	  /* N9：在线模块数聚合（口径与 YD/T1363 ydtE1A1 一致） */
	  uint8_t  SnmpGetRectOnlineCount(void);
	  uint8_t  SnmpGetPvOnlineCount(void);
	  /* N10：设备健康聚合位图（0 = 健康；位定义见 MIB deviceHealthStatus） */
	  int      SnmpGetDeviceHealthStatus(void);
    void * SnmpGetBattPara(SetParaId id);
	  void   SnmpSetBattPara(SetParaId id,uint16_t Para);
  	void SnmpAlarmHistGet(uint8_t col, uint8_t row, void **val, int *len);
	/* N7：按列取告警历史的结构化字段（C 文件可直接调用）。
	   row 语义与 SNMP 表后缀一致：1 起、1 = 最新。
	   col：1=行号 3=时间(2000基点秒) 4=等级快照 5=主类型 6=子类型 7=恢复状态 8=告警数值 9=记录序号
	   取不到时返回 SNMP_VALUE_NOT_AVAILABLE(-32768)。 */
	int    SnmpAlarmFieldGet(uint8_t col, uint32_t row);
//	  uint32_t AlarmLog_GetTotalNum(void);
//	  bool AlarmLog_ReadItem(uint32_t logIdx, Alarm *pAlarm);
	
#ifdef __cplusplus
}
#endif

#define CRITICAL_SECTION_WAIT_MS  500  // 等待 500ms，可按需修改（如 1000=1秒）
 
/**
 * @brief 进入临界区（双场景适配）
 * @return true=进入成功，false=FreeRTOS场景获取锁失败
 */
static inline bool EnterCritical( SemaphoreHandle_t alarmMutex) {
#if USE_RTOS
    // FreeRTOS 模式：通过互斥锁实现临界区
    if (alarmMutex == NULL) {
        printf("EnterCritical Error: 互斥锁句柄为NULL，拒绝进入临界区\n");
        return false;
    }

    // 转换超时时间：ms → FreeRTOS 系统节拍数（tick）
    TickType_t timeout_ticks = pdMS_TO_TICKS(CRITICAL_SECTION_WAIT_MS);
    if (xSemaphoreTake(alarmMutex, timeout_ticks) == pdPASS) {
        return true;  // 成功获取互斥锁，进入临界区
    } else {
        printf("EnterCritical Error: 等待互斥锁超时（%dms），无法进入临界区\n", CRITICAL_SECTION_WAIT_MS);
        return false;  // 超时失败
    }
#else
    // 裸机模式：关闭全局中断（Cortex-M 内核通用指令，其他内核需调整）
    __disable_irq();
    return true;  // 裸机无失败场景
#endif
}

/**
 * @brief 退出临界区（双场景适配）
 */
static inline void ExitCritical( SemaphoreHandle_t alarmMutex) {
#if USE_RTOS
    // FreeRTOS 模式：释放互斥锁（仅当句柄有效时操作）
    if (alarmMutex != NULL) {
        // 释放互斥锁（若当前任务未持有锁，xSemaphoreGive 会返回 pdFALSE，不影响）
        BaseType_t ret = xSemaphoreGive(alarmMutex);
        if (ret != pdPASS) {
            printf("ExitCritical Warning: 释放互斥锁失败（可能未持有锁）\n");
        }
    }
#else
    // 裸机模式：开启全局中断（与 __disable_irq 成对）
    __enable_irq();
#endif
}		

/**
 * @brief 进入/退出临界区（裸 taskENTER_CRITICAL 封装，无互斥锁版本）
 * @note  适用于无需互斥锁的简单场景（如告警队列保护）
 */
#define CRITICAL_ENTER() taskENTER_CRITICAL()
#define CRITICAL_EXIT()  taskEXIT_CRITICAL()

#endif

