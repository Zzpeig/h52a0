#ifndef  __BATTERY_MANAGER_H
#define  __BATTERY_MANAGER_H

#include <string.h>
#include "gd32f4xx.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include <math.h>

// ===================== 宏定义 - 核心参数区 =====================
#define BATTERY_CHANNEL_MAX        4U      // 固定4路电池分路
#define BAT_CAP_MAX_VAL            1250U  // 单路最大额定容量1250AH,(uint16_t,保留1位小数)
#define BAT_CUR_MAX_VAL            100000L // 单路最大电流±1000.00A,放大100倍(int32_t,保留2位小数)
#define CUR_LIMIT_START_THRESHOLD  500L    // 限流启动阀值5.00A,放大100倍
#define CUR_CHARGE_EXIT_THRESHOLD  300L    // 充电电流退出阀值3.00A,放大100倍
#define TIME_CONVERT_CONSTANT      36000U  // 核心公式常量:0.0001A * h = 0.0001A * ms / 36000
#define MAX_VALID_TIME_DIFF_MS     2000U   // 最大有效时间差2000ms(2秒)【溢出防护核心】
#define MIN_VALID_TIME_DIFF_MS     1U      // 最小有效时间差1ms

#define TIMER_EQUAL_MAX_EXIT_TIME    12*3600*1000   // 均充最大时长值:12h = 12*3600s
#define TIMER_EQUAL_EXIT_TIME         2*3600*1000   // 均充退出时长    2h =  2*3600s


#define TIMER_EQUAL_CHARGE_LOCK    86400*1000  // 均充退出后锁定时间:24h =24*3600s = 24 * 3600 * 1000ms
#define CUR_LIMIT_COEFF_DEFAULT     10U     // 默认限流系数0.1,放大100倍(系数=值/10)

// ========== 48V铅酸电池电压修正阈值 (放大100倍，0.01V单位) ==========
#define BAT_48V_DEPLETE_VOL        4000U   // 48V电池深度放电电压 40.00V → SOC=0%
#define BAT_48V_FULL_VOL           5400U   // 48V电池满充电压 54.00V → SOC修正95%+
#define BAT_48V_SOC_CORRECTION_MIN 95U     // 满充时SOC最低修正值

//#define TOTAL_CHARGE_CUR_LIMIT       40000L  // 总充电电流阈值，400.00A（放大100倍，根据你的充电器/电池参数修改
#define TOTAL_EQUAL_CHARGE_EXIT_THRESHOLD  300L  // 总电流退出阈值（放大100倍 → 3.00A，5+10+20=35A × 0.4）
#define TOTAL_EQUAL_CHARGE_ENTER_THRESHOLD 500L  // 均充入电阀值
#define DEFAULT_FLOAT_VOL    5350U  // 53.50V，单位0.01V
#define DEFAULT_EQUAL_VOL    5640U  // 56.40V，单位0.01V
#define DEFAULT_BATT_VOL     5350U  // 
#define DEFAULT_LOW_VOL      4320U  

// GD32F470ZT6 (768KB RAM) 合法RAM区间（主SRAM+扩展SRAM）
#define RAM_START_ADDR       0x20000000UL  // RAM起始地址（Cortex-M4标准）
#define RAM_END_ADDR         0x200BFFFFUL  // 修正：覆盖全部768KB RAM
// 指针合法性校验：非NULL + 地址在合法RAM范围内
#define IS_VALID_POINTER(p)  ((p != NULL) && ((uint32_t)p >= RAM_START_ADDR) && ((uint32_t)p <= RAM_END_ADDR))


#define CRITICAL_ENTER()     xSemaphoreTake(xVolParamMutex, portMAX_DELAY)
#define CRITICAL_EXIT()      xSemaphoreGive(xVolParamMutex)


#define FILTER_WINDOW_SIZE 8           // 滑动滤波窗口大小

#define DEADBAND_THRESHOLD 0.02f       // 死区阈值（±2%）


// 温度补偿触发阈值（仅base_rate≥此值时启用温度补偿）
#define TEMP_COMP_TRIGGER_RATE 50 //表示0.5

#define TEMP_BASE 2500

#define HIGH_TEMP_DROP_STEP 5    // 高温降流步长（每℃降0.05C）
#define LOW_TEMP_DROP_STEP 2     // 低温降流步长（每℃降0.02C）


#define MAX_DEVIATE_CNT 30            // 偏离最大计数（防止溢出，可选）
#define DEVIATE_CNT_THRESHOLD 5        // 持续偏离阈值（比如5个周期）

#define MAX_REASONABLE_CURRENT_RATIO 80  // 最大合理电流倍率（相对于标称容量）0.8C

#define UINT32_MAX 0xFFFFFFFF

#define VOL_MULTIPLE 10

// 自定义浮点数最值函数声明（替代fminf/fmaxf）
static inline float my_fminf(float a, float b) {
    return (a < b) ? a : b;
}

static inline float my_fmaxf(float a, float b) {
    return (a > b) ? a : b;
}

static uint8_t my_fmax_u8(uint8_t a, uint8_t b) {
    return (a > b) ? a : b;
}

// 工具函数：安全最小值（适配uint8_t）
static uint8_t my_fmin_u8(uint8_t a, uint8_t b) {
    return (a < b) ? a : b;
}

// 工具函数：安全最大值（适配int32_t，用于最终限流值）
static int32_t my_fmax_i32(int32_t a, int32_t b) {
    return (a > b) ? a : b;
}



// ===================== 枚举定义 - 严格大驼峰命名 =====================
typedef enum
{
    ChargeModeFloat = 0,  // 浮充模式
    ChargeModeEqual,       // 均充模式
	  ChargeModeTest
	  
}ChargeMode_E;

typedef enum
{
	  FloatStatus = 0,  // 浮充状态
	  EqualStatus,
    DisChargeStatus,
    TestStatus  
}ChargeStatus_E;


typedef enum
{
    VolAdjDirIdle = 0,  // 空闲状态，不调压
    VolAdjStateUp,        // 升压调节
    VolAdjStateDown,      // 降压调节
   // VolAdjStateLock       // 均充锁定状态，禁止再次均充
}VolAdjState_E;


typedef enum  {
    VolLockStateIdle,    // 未锁定
    VolLockStateLock     // 均充锁定
}VolLockState_E;



// 单路电池参数结构体 - 【核心升级：明确区分 额定容量(固定) / 实际容量(衰减)】
typedef struct
{
		uint16_t ratedCapFixed;    // 电池额定容量(固定值，0.01Ah)，出厂标定，永不修改！用于限流/硬件保护
		uint16_t actualCap;        // 电池实际容量(衰减值，0.01Ah)，参与SOC计算，随老化变小！核心计算基准
		uint16_t initCap;          // 初始容量备份，兼容历史逻辑
		int32_t  batCurrent;       // 实时电流  1 表示0.01A, 正=充电 负=放电

		uint32_t  chargeAh;         // 累计充电安时 0.0001AH 【单位正确，纯整型】
		uint32_t  dischargeAh;      // 累计放电安时 0.0001AH 【单位正确，纯整型】
	  
	  uint32_t  totalChargeAh;         // 累计充电安时 0.0001AH 【单位正确，纯整型】
		uint32_t  totalDisChargeAh;      // 累计放电安时 0.0001AH 【单位正确，纯整型】
	
		int16_t  soc;              // 剩余容量百分比 = (剩余安时 / 实际容量) * 100.00% 精准无虚标
		int16_t  soh;              // 健康度百分比 = (实际容量 / 额定容量) * 100.00% 工业级标准公式
		uint32_t lastTickMs;       // 记录上一次更新电流的FreeRTOS Tick值(ms)，每路独立计时，互不干扰	
	  int32_t filtered_current; // 滤波后电流(A)  0.01A
    int16_t current_limit;    // 动态限流值(A)  0.01A
	  uint16_t temp;          //0.01度   25度 2500
	  uint8_t fault_flag;     // 故障标志位：0x01=电流持续偏离故障，0x02=传感器数值故障
	  float L;                // 电流比例系数(real_current/current_limit)
}BatChannelInfo;


// 重置类型枚举（明确重置范围）
typedef enum {
    BAT_RESET_SOC_ONLY = 0,    // 仅重置SOC缓存
    BAT_RESET_SOH_ONLY,        // 仅重置SOH缓存
    BAT_RESET_SOC_SOH,         // 同时重置SOC+SOH缓存
    BAT_RESET_NONE             // 无重置
} BatResetType;


// 全局重置控制结构体（按通道管理重置请求）
typedef struct {
     BatResetType reset_type;   // 重置类型
    uint8_t reset_channel;     // 待重置通道（0~BATTERY_CHANNEL_MAX-1）
    bool reset_request;        // 重置请求标记（true=需要重置）
    int16_t target_soc_permil; // SOC目标设定值（0.01%精度，如10000=100.00%）
    int16_t target_soh_permil; // SOH目标设定值（0.01%精度，如9850=98.50%）
} BatResetCtrl;


/**
 * @brief 电池测试结果结构体
 */
typedef struct {
    uint16_t endVoltage;    /* 测试退出时的电池电压(放大10倍，单位:mV) */
    uint32_t testDuration;  /* 累计测试时长(单位:ms) */
    uint32_t dischargeCap;  /* 放电电量(单位:mAh) */
    uint8_t  isTestComplete;/* 测试完成标志(1=完成，0=未完成) */
} BatTestResultTypeDef;


// ===================== 【全局通用】FreeRTOS无符号Tick安全时间差计算函数 - 解决溢出核心 =====================
static uint32_t SafeGetTickTimeDiffMs(uint32_t ulCurrentTick, uint32_t ulPreviousTick)
{
    uint32_t ulTimeDiffMs = 0;
    // 无符号数安全减法，完美兼容FreeRTOS Tick溢出回卷，数学上绝对正确
    if(ulCurrentTick >= ulPreviousTick)
    {
        ulTimeDiffMs = ulCurrentTick - ulPreviousTick;
    }
    else
    {
        // 溢出回卷专用计算逻辑，GD32+FreeRTOS通用无BUG
        ulTimeDiffMs = (0xFFFFFFFF - ulPreviousTick) + ulCurrentTick + 1;
    }
    return ulTimeDiffMs;
}


class PbBatteryManager
{
  private:
        // ========== 私有成员变量 - 小驼峰命名规范 ==========
			BatChannelInfo     batCh[BATTERY_CHANNEL_MAX];
			uint8_t            curLimitCoeff;      // 10 表示系数为 0.1 

			uint16_t           *pFloatVolSet;      // 实时电压 0.01V
			uint16_t           *pEqualVolSet;      // 实时电压 0.01V
			uint16_t           *pBatVoltage;       // 实时电压 0.01V
	    uint16_t           *pTestVoltage;      // 实时电压 0.01V
	
			uint16_t            tatolRaredCap;     //总额定容量 1AH
			uint16_t           *pLowLimitVolSet;

			uint8_t            setAutoEqualEn;
	    uint8_t            batTestModeEn;
	    uint8_t            limitBattCurrEn;
	
			uint32_t           equalExitTimer;     //均充计数
			uint32_t           equalExitMaxTimer;   //恒压计数
			uint32_t           timerEqualLock;     //均充锁定计数
	
	    uint32_t           testTimer;
	    uint32_t           testDurationSet;    //测试时长
	
			int32_t            curLimitVal;
			int32_t            equalDalay;		//单位为ms
			
			
			uint32_t           adjTargetVol;
	
			ChargeMode_E       chargeMode;
	    ChargeMode_E       preTestChargeMode;
			
			VolAdjState_E      volAdjDir;
			ChargeStatus_E     workStatus;
	    VolLockState_E       lockState ;
			SemaphoreHandle_t xVolParamMutex ;
			uint8_t step1;      //调节步长1 50mV
			uint8_t step2;      //调节步长1 20mV
			bool  isInitOk;
			
			bool  temp_comp_enable;
			bool  soc_step_limit_enable;
			
			bool m_softLandToFloatEn;  // 软着陆到浮充使能标志
      uint32_t m_targetFloatVol; // 目标浮充电压（软着陆目标值）
			
			 bool m_floatLockEn;          // 浮充锁定使能（锁定后禁止升压）
       int32_t m_floatLockCurThd;  // 浮充锁定解除电流阈值（如 0.01C，单位：mA）
       bool m_isBatDischarged;      // 电池是否经历过放电（用于唤醒充电）
			
			
			
	uint8_t deviate_cnt[BATTERY_CHANNEL_MAX];  // 每路电池的偏离计数（记录持续偏离20%的周期数）

    // 滑动滤波窗口（每路电池一个窗口）
    int32_t current_window[BATTERY_CHANNEL_MAX][FILTER_WINDOW_SIZE];
    uint8_t window_idx[BATTERY_CHANNEL_MAX];   // 窗口当前索引
			
	  BatResetCtrl bat_reset_ctrl;		
		BatTestResultTypeDef batTestResult;    /* 【核心】电池测试结果变量 */	
			


 // 新增：安全读取浮充电压（带校验+默认值+临界区保护）
inline uint16_t SafeReadFloatVol(void)
{
    uint16_t vol = DEFAULT_FLOAT_VOL;
    CRITICAL_ENTER(); // 进入临界区，防止并发修改
    if(IS_VALID_POINTER(pFloatVolSet))
    {
        vol = * pFloatVolSet;
    }
    CRITICAL_EXIT(); // 退出临界区
    return vol;
}		


inline uint16_t SafeReadTestVol(void)
{
    uint16_t vol = DEFAULT_FLOAT_VOL;
    CRITICAL_ENTER(); // 进入临界区，防止并发修改
    if(IS_VALID_POINTER(pTestVoltage))
    {
        vol = * pTestVoltage;
    }
    CRITICAL_EXIT(); // 退出临界区
    return vol;
}	

				

// 新增：安全读取均充电压（带校验+默认值+临界区保护）
inline uint16_t SafeReadEqualVol(void)
{
    uint16_t vol = DEFAULT_EQUAL_VOL;
    CRITICAL_ENTER();
    if(IS_VALID_POINTER(pEqualVolSet))
    {
        vol = * pEqualVolSet;
    }
    CRITICAL_EXIT();
    return vol;
}

inline uint16_t SafeReadBatVol(void)
{
    uint16_t vol = DEFAULT_EQUAL_VOL;
    CRITICAL_ENTER();
    if(IS_VALID_POINTER(pBatVoltage))
    {
        vol = * pBatVoltage;
    }
    CRITICAL_EXIT();
    return vol;
}

 // 新增：安全读取下限电压（带校验+默认值+临界区保护）
inline uint16_t SafeReadLowLimitVol(void)
{
    uint16_t vol = DEFAULT_FLOAT_VOL;
    CRITICAL_ENTER(); // 进入临界区，防止并发修改
    if(IS_VALID_POINTER(pFloatVolSet))
    {
        vol = (* pLowLimitVolSet > DEFAULT_LOW_VOL) ? * pLowLimitVolSet : DEFAULT_LOW_VOL ;
    }
    CRITICAL_EXIT(); // 退出临界区
    return vol;
}	


    
inline void EqualTimerTimeoutHandler(void)
{
	  const uint32_t floatVol = (uint32_t)SafeReadFloatVol() * VOL_MULTIPLE;
    // 1. 重置目标电压为浮充电压

    // 2. 锁定均充模式
	 lockState = VolLockStateLock     ;//设置为均充锁定状态（不能进入均充）
    // 3. 启动均充锁定计时（防止反复切换）
   timerEqualLock = TIMER_EQUAL_CHARGE_LOCK;
		
  
		this->m_floatLockEn = true;  // 直接进入浮充锁定
		// 4. 切换工作状态为浮充
    workStatus = FloatStatus;
    // 5. 清零所有均充计时器（避免残留）
    equalExitTimer = 0;
    equalExitMaxTimer = 0;
}






	
 
inline void TotalChargeCurVolAdj(int32_t totalChargeCur);

inline uint32_t SingleMaxLimitCurVolAdj(uint32_t &targetVol);


    // 内部私有函数声明
   void updateCellCurrentLimit(uint8_t cell_idx);
   void filterCellCurrent(uint8_t cell_idx);
   uint8_t getGradeStep(float adjust_L);

	public:	
	void CalcSocSoh(uint8_t ch);
	PbBatteryManager();
	~PbBatteryManager();
	void InitManager(void);
	void SetRatedCap(uint8_t ch, uint16_t cap01Ah);
	void SetActualCap(uint8_t ch, uint16_t cap01Ah);
	
  int8_t SetFloatVolPointer(uint16_t* pVol);
	int8_t SetEqualVolPointer(uint16_t* pVol);
	int8_t SetBatVoltage(uint16_t* pVol);
  int8_t SetLowLimitVoltage(uint16_t* pVol);
	int8_t SetBattTestVoltage(uint16_t* pVol);
	
	int8_t SetCurLimitCoeff(uint8_t coeff10x);
	int8_t SetAutoEqualEn( uint8_t en);
    
  
 
   uint8_t GetBatSoc(uint8_t ch);
   uint8_t GetBatSoh(uint8_t ch);
   int32_t GetBatCurrent(uint8_t ch);
   uint16_t GetBatRatedCap(uint8_t ch);
	 uint16_t GetBatActualCap(uint8_t ch);
	 
	   void LoadBattPara(void);
     void SaveSocSoh(void);
		 
		 void UpdateBatCurrent(uint8_t ch, int32_t cur001A);
     void CurLimitAndVolAdj(void);
		 void ResetSocSoh(uint8_t ch, BatResetType type, int16_t target_soc, int16_t target_soh);

     uint32_t GetTimeDiffMs(void);
		 int32_t CalculateTotalChargeCur(void);
		 void HandleEqualLockState(uint32_t timeDiffMs);
		 void HandleExitEqualCondition(int32_t totalChargeCur);
		// void CalculateDischargeCapacity(int32_t totalChargeCur, uint32_t timeDiffMs); 
     void HandleBatTestMode(int32_t totalChargeCur, uint32_t timeDiffMs);
     void HandleVoltageClampAndTiming(int32_t totalChargeCur, uint32_t timeDiffMs);
     void HandleChargeModeSwitch(void);
};

#endif
