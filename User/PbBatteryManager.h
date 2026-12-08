#ifndef PB_BATTERY_MANAGER_H
#define PB_BATTERY_MANAGER_H

#include "gd32f4xx.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include <string.h>
#include "./BSP/GeneralData.h"

// ========== 必要的枚举/宏定义 ==========
// 充电模式枚举
typedef enum {
    ChargeModeIdle = 0,        // 空闲
    ChargeModeFloat = 1,       // 浮充
    ChargeModeEqual = 2,       // 均充
    ChargeModeTest = 3         // 测试模式
} ChargeMode_E;

// 电压调节方向枚举
typedef enum {
    VolAdjDirIdle = 0,         // 无调节
    VolAdjStateUp = 1,         // 升压
    VolAdjStateDown = 2        // 降压
} VolAdjState_E;

// 充电状态枚举
typedef enum
{
  IdleStatus = 0,      // 空闲
  FloatStatus = 1,     // 浮充状态
  EqualStatus = 2,     // 均充状态
  TestStatus = 3,      // 放电状态
  DisChargeStatus = 4, // 测试状态
  FaultStatus = 5,     // 故障状态
  HoldStatus = 6       // 保持态（错峰不充不放）
} ChargeStatus_E;

// 错峰命令枚举（供 PeakShavingManager 驱动）
typedef enum
{
  PEAK_CMD_RELEASE = 0,   // 交还正常充电控制
  PEAK_CMD_DISCHARGE = 1, // 放电（进测试态）
  PEAK_CMD_HOLD = 2       // 不充不放（进保持态）
} PeakCmd_E;



// 电压锁定状态枚举
typedef enum {
    VolLockStateIdle = 0,      // 未锁定
    VolLockStateLock = 1       // 锁定
} VolLockState_E;


// 限流工作模式
typedef enum {
    GlobalTracking = 0,      // 全局跟踪
    SingleTracking = 1       // 单路跟踪
} TrackingMode;


typedef enum {
	  ChangeIdle = 0,
    EnterToEqual  ,  // 从浮充状态进入均充状态（浮转均）
    ExitFromEqual,     // 从均充状态退出到浮充状态（均转浮）
    EnterToTest,       // 从浮充状态进入测试状态（浮转测）
    ExitFromTest       // 从测试状态退出到浮充状态（测转浮）
} ChangeMode;



// 电池测试结果结构体（原代码未定义，简化补充）
typedef struct {
    uint32_t dischargeCap;     // 放电容量(0.0001AH)
    uint32_t endVoltage;       // 结束电压
    uint32_t testDuration;     // 测试时长(ms)
    uint8_t isTestComplete;    // 测试完成标志
} BatTestResultTypeDef;

// 关键宏定义（根据实际场景调整）
#define BATTERY_CHANNEL_MAX    4       // 电池通道数
#define FILTER_WINDOW_SIZE     8       // 滤波窗口大小
#define VOL_MULTIPLE           10      // 电压放大倍数(0.01V → 整数)
#define TIMER_EQUAL_MAX_EXIT_TIME 3600000  // 均充最大退出时间(1小时，ms)
#define TIMER_TEST_DURATION_MS 3600000     //测试时长
#define TIMER_EQUAL_EXIT_TIME    60000  // 均充退出时间(1分钟，ms)
#define TIMER_FLOAT_LOCK_DURATION_MS  600000   // 均充锁定时间(10分钟，ms)

//#define UINT32_MAX             0xFFFFFFFF




// 浮充→均充触发阈值（500AH电池示例）
#define CURRENT_FLOAT_TO_EQUAL_THRESHOLD  2500U  // 25A（0.01A单位，0.05C）
#define VOLTAGE_FLOAT_TO_EQUAL_THRESHOLD  1296U  // 12.96V（0.01V单位，均充14.4V的90%）
#define FLOAT_TO_EQUAL_DEBOUNCE_CNT       5U     // 防抖周期（5个周期，约50ms）

#define ENTER_DISCHARGE_THRESHOLD -100 //进入放电状态电流阀值
#define DISCHARGE_ULOCK_FLOAT_LOCK_THD  1800000 //放电30分钟解锁浮充锁定

// 防抖动宏定义（关键！解决状态反复横跳）
#define STATE_SWITCH_DEBOUNCE_CNT 5  // 状态切换需连续3次满足条件


// GD32F470ZT6 (768KB RAM) 合法RAM区间（主SRAM+扩展SRAM）
#define RAM_START_ADDR       0x20000000UL  // RAM起始地址（Cortex-M4标准）
#define RAM_END_ADDR         0x200BFFFFUL  // 修正：覆盖全部768KB RAM
// 指针合法性校验：非NULL + 地址在合法RAM范围内
#define IS_VALID_POINTER(p)  ((p != NULL) && ((uint32_t)p >= RAM_START_ADDR) && ((uint32_t)p <= RAM_END_ADDR))


#define BAT_CAP_MAX_VAL            1250U  // 单路最大额定容量1250AH,(uint16_t,保留1位小数)
//#define BAT_CUR_MAX_VAL            100000L // 单路最大电流±1000.00A,放大100倍(int32_t,保留2位小数)
#define MAX_VALID_TIME_DIFF_MS     2000U   // 最大有效时间差2000ms(2秒)【溢出防护核心】
#define MIN_VALID_TIME_DIFF_MS     1U      // 最小有效时间差1ms
#define TIME_CONVERT_CONSTANT      36000U  // 核心公式常量:0.0001A * h = 0.0001A * ms / 36000

// ========== 48V铅酸电池电压修正阈值 (放大100倍，0.01V单位) ==========
#define BAT_48V_DEPLETE_VOL        4000U   // 48V电池深度放电电压 40.00V → SOC=0%
#define BAT_48V_FULL_VOL           5400U   // 48V电池满充电压 54.00V → SOC修正95%+
#define BAT_48V_SOC_CORRECTION_MIN 95U     // 满充时SOC最低修正值
#define BAT_48V_AGING_CALC_VOL    4450U   // 老化估算触底电压 44.50V（距切断43.2V留1.3V余量）

// ========== 均充电流系数（0.01C 单位，单字节，存 PB_SET_THD / ID 22）==========
// 存储布局：Byte3=均充启动系数, Byte2=均充退出系数, Byte1/Byte0=保留(0)
// 绝对电流(0.01A) = 系数 × 总额定容量(Ah)，见 PbBatteryManager.cpp 的 EqCurAbs()
#define PB_EQUAL_START_COEF_DEFAULT 5U    // 启动系数默认 0.05C
#define PB_EQUAL_EXIT_COEF_DEFAULT  1U    // 退出系数默认 0.01C
#define PB_EQUAL_COEF_MIN           1U    // 系数下限 0.01C
#define PB_EQUAL_COEF_MAX           250U  // 系数上限 2.50C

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

// ========== 电池通道信息结构体（保持原定义） ==========
typedef struct
{
    uint16_t ratedCapFixed;    // 电池额定容量(固定值，1Ah)
    uint16_t actualCap;        // 电池实际容量(衰减值，1Ah)
    //uint16_t initCap;          // 初始容量备份
	  uint16_t temp;             // 温度(0.01度)
	
	  uint16_t diverterRange;    //分流器量程 单位为A
	  int16_t  soc;              // 剩余容量百分比
    int16_t  soh;              // 健康度百分比
	  int32_t current_limit;     // 动态限流值(0.01A)
	  
	  
    int32_t  batCurrent;       // 实时电流  1 表示0.01A, 正=充电 负=放电
    uint32_t  chargeAh;        // 累计充电安时 0.0001AH
    uint32_t  dischargeAh;     // 累计放电安时 0.0001AH
    uint32_t  totalChargeAh;   // 总充电安时 0.0001AH
    uint32_t  totalDisChargeAh;// 总放电安时 0.0001AH
    
    uint32_t lastTickMs;       // 上一次更新电流的Tick值(ms)
    int32_t  filtered_current;  // 滤波后电流(0.01A)
 
    bool    chargeChEn;         // 通道使能
    uint8_t fault_flag;        // 故障标志位
    float L;                   // 电流比例系数
}BatChannelInfo;

// ========== 电池管理类（重构核心） ==========
class PbBatteryManager
{
private:
    // 私有成员变量（小驼峰+统一m_前缀）
    BatChannelInfo     m_batCh[BATTERY_CHANNEL_MAX];//电池通道
    uint16_t           m_totalRatedCap;      //总额定容量 1AH
    
    //实时电压与设定电压

    uint16_t           *m_pBatVolSet;        //实时电池电压



      uint16_t           m_FloatVolt;      //浮充电压
      uint16_t           m_EqualVolt;      //均充电压
      uint16_t           m_TestVolt;       //测试电压
      uint16_t           m_LowLimitVolt;   //最低调节电压
    
 
    TrackingMode       m_limitTrackingMod;   // 限流跟踪模式
    uint8_t            m_curLimitCoeff;      // 10 表示系数为 0.1 



    //计数器
    uint32_t           m_equalExitTimer;     // 均充退出计时
    uint32_t           m_equalExitMaxTimer;  // 均充最长计时
    uint32_t           m_floatLockTimer;   // 浮充锁定计时
    uint32_t           m_testTimer;          //  测试时计时
		uint32_t           m_disChageTimer;

    //计数器时长设置
		uint32_t         m_equalExitDurationSet;      //设置均充退出计时
		uint32_t         m_equalExitMaxDurationSet;  // 设置均充最长计时
		uint32_t         m_floatLockDurationSet;  //设置浮充锁定时间
		uint32_t         m_testDurationSet;    // 设置测试时长
		
		
		
		//实时数据
    int32_t            m_targetLimitCur;       //目标限流值
    int32_t            m_targetAdjChargeCur ;  //目标调节电流
    int32_t            m_totalChargeCur;     // 总充电电流
		uint32_t           m_adjTargetVol;       // 调节电压
		uint32_t           m_actualStep;
		ChargeMode_E       m_chargeMode;          //当前充电模式
    ChargeMode_E       m_preTestChargeMode;   //前一个充电模式
    VolAdjState_E      m_volAdjDir;           //电压调节方向
    ChargeStatus_E     m_workStatus;          //当前工作状态
    VolLockState_E     m_lockState;           //锁定状态
		
    uint8_t            m_equalStartCoef;      // 均充启动系数（0.01C，PB_EQUAL_COEF_MIN~MAX）
    uint8_t            m_equalExitCoef;       // 均充退出系数（0.01C，PB_EQUAL_COEF_MIN~MAX）


  
  
  
    

		bool               m_setAutoEqualEn;     // 自电均充使能
		bool               m_setAutoEqualPeriodEn; // 周期均充使能(0禁用/1使能)
		uint32_t           m_autoEqualPeriodDaysX10; // 周期均充周期值(0.1天精度,默认1800=180天)
		uint64_t           m_autoEqualCycleTimer; // 周期均充计数(ms),持久化到BKP
		uint32_t           m_autoEqualBkpWriteTimer; // BKP写节流计时(ms)
		bool               m_isPbBattery;        // 电池类型：1=铅酸, 0=非铅酸（锂电等）
		bool               m_exitEqualCtr;       //手动均充转浮充
		bool               m_exitTestCtr;       //手动测试转浮充用
		bool               m_enterEqualCtr;     //手动浮充转均充用
		bool               m_enterTestCtr;      //手动专测试
		bool               m_floatLockFlag;      //浮充锁定标志
		
		
		
		
    bool               m_isInitOk;           
	 

	 
  
  

		uint8_t            m_windowIdx[BATTERY_CHANNEL_MAX];   // 窗口当前索引
    int32_t            m_currentWindow[BATTERY_CHANNEL_MAX][FILTER_WINDOW_SIZE]; // 滑动滤波窗口
    
		
    BatResetCtrl         m_batResetCtrl;     //复位控制
    BatTestResultTypeDef m_batTestResult;    // 电池测试结果变量
		
		
	  uint32_t           m_timeDiffMs;           //类成员内部ms计数
	
		uint8_t m_oscLockCount;    // 换向锁死计数器
    float   m_deviationIntegral; // 偏差积分（阻尼用）
     bool   m_isCurStable;     // 电流是否稳定标识
    uint8_t m_sameDirCount;
	   bool    m_prevAdjustExecuted;
	

    // 新增：状态切换防抖动计数器（核心！解决反复横跳）
    uint8_t            m_chargeStateDebounceCnt;  // 充电态切换防抖
    uint8_t            m_faultStateDebounceCnt;   // 故障态切换防抖
    uint8_t            m_floatToEqualDebounceCnt;
	  uint8_t            m_prevAcStop;          // 上一时刻市电状态（用于检测市电恢复沿）
	
		
		VolAdjState_E m_prevAdjDir ;  // 新增：上一次调节方向（初始化默认值）
    int16_t m_socPermilCache[BATTERY_CHANNEL_MAX];   // SOC缓存（原static变量提升为成员）
    int16_t m_sohPermilCache[BATTERY_CHANNEL_MAX];   // SOH缓存
    int32_t m_lastAhCache[BATTERY_CHANNEL_MAX];      // 安时余数缓存
    uint32_t m_preTestDischargeAh[BATTERY_CHANNEL_MAX];  // 测试态放电安时缓存（原static变量提升为成员）
    uint32_t m_dischargeRef[BATTERY_CHANNEL_MAX];    // 放电基准点 totalDisChargeAh 快照
    int16_t  m_dischargeRefSoc[BATTERY_CHANNEL_MAX]; // 基准点SOC（permil）
    bool m_dischargeTracking[BATTERY_CHANNEL_MAX];   // 是否在追踪窗口
    
    // ===== 错峰控制成员 =====
    PeakCmd_E m_peakCmd;                             // 错峰命令
    uint32_t m_peakDischargeVolFloor;                // 放电电压下限(0.01V×VOL_MULTIPLE)
		uint32_t m_holdTargetVol;                        // HOLD(不充不放)锁存电压，避免母线电压正反馈爬升
    uint8_t m_peakSafeSoc;                           // 放电安全SOC下限(%)
    bool m_peakDischargeActive;                      // 错峰放电接管中
    bool m_peakHoldActive;                           // 错峰保持接管中
		
  

    // 私有函数（状态机核心逻辑拆分）
    uint32_t GetTimeDiffMs(void);                            // 获取时间差（原函数）
    void CalculateTotalChargePara(void);                   // 计算总充电电流（原函数）
    uint16_t SafeReadLowLimitVol(void);                      // 安全读取低压保护值
    uint16_t SafeReadFloatVol(void);                         // 安全读取浮充电压
    uint16_t SafeReadEqualVol(void);                         // 安全读取均充电压
    uint16_t SafeReadBatVol(void);                           // 安全读取电池电压
    uint16_t SafeReadTestVol(void);                          // 安全读取测试电压

    void EqualTimerTimeoutHandler(bool islock = true);                     // 均充超时处理（改为成员函数）
    void CurrentFilter(uint8_t ch);                                // 电流滑动滤波（新增）
    bool CheckFaultState(void);                              // 检查故障状态（新增）

    // 状态机子函数（按状态拆分，逻辑解耦）
    void HandleIdleState(void);            // 处理空闲态
    void HandleChargingState(void); // 处理充电态
    void HandleDischargingState(void);                       // 处理放电态
    void HandleTestState(void);     // 处理测试态
    void HandleFaultState(void);                             // 处理故障态

    // 充电态子状态处理
    void HandleCCAdjSubState( uint32_t lowLimitVoltage, uint32_t maxLimitVoltage); // 恒流调压
    void HandleEqualSubState( uint32_t equalVol);             // 均充
    void HandleFloatSubState( uint32_t floatVol);                                                          // 浮充
    void HandleFloatLockSubState( uint32_t lowLimitVoltage);    // 浮充锁定
    void CalcSocSoh(uint8_t ch);
		
public:
	   

      void  UpdateBatCurrent(uint8_t ch, int32_t cur001A);
      void  InitSingleBatteryChannel(uint8_t chIdx);
      void  InitBatteryManager ( uint16_t* pBatVoltage );
																	
			uint16_t GetBattCap(uint8_t ch);													
		      uint8_t GetBattNum(void);
      uint16_t GetResidualCap(void);
      int16_t GetTotalCapCurr(void);
                               


    // 构造函数（初始化所有变量，解决未初始化漏洞）
    PbBatteryManager()
    {
        // 数组初始化
        memset(m_batCh, 0, sizeof(m_batCh));
        memset(m_currentWindow, 0, sizeof(m_currentWindow));
        memset(m_windowIdx, 0, sizeof(m_windowIdx));

        // 基础变量初始化
        m_curLimitCoeff = 10;
			  m_limitTrackingMod = GlobalTracking;

			
        m_pBatVolSet = NULL; //母排电压或电池电压
			  m_FloatVolt = 5350;
			  m_EqualVolt = 5640;
			  m_TestVolt  = 4800;
        m_LowLimitVolt = 4800;
			
			
        m_totalRatedCap = 0;
        
        m_setAutoEqualEn = false;
        m_setAutoEqualPeriodEn = true;   // 周期均充默认使能
        m_autoEqualPeriodDaysX10 = 1800;   // 默认180天(0.1天精度)
        m_autoEqualCycleTimer = 0;
        m_autoEqualBkpWriteTimer = 0;
        m_totalChargeCur = 0;
       
        m_equalExitTimer = 0;
        m_equalExitMaxTimer = 0;
        m_floatLockTimer = 0;
        m_testTimer = 0;
				m_disChageTimer = 0;
       
        m_targetLimitCur = 0;
				m_timeDiffMs = 0;


        m_adjTargetVol = 0;
        m_chargeMode = ChargeModeIdle;
        m_preTestChargeMode = ChargeModeIdle;
        m_volAdjDir = VolAdjDirIdle;
        m_workStatus = IdleStatus;
        m_lockState = VolLockStateIdle;



        m_isInitOk = true;
        m_prevAdjDir = VolAdjDirIdle;


        //各计数初值赋值
			  m_floatLockDurationSet = TIMER_FLOAT_LOCK_DURATION_MS;//默认 锁定1分钟
				m_equalExitMaxDurationSet = TIMER_EQUAL_MAX_EXIT_TIME;
				m_equalExitDurationSet = TIMER_EQUAL_EXIT_TIME;
				m_testDurationSet = TIMER_TEST_DURATION_MS;
				
        m_floatLockFlag = false;
        m_enterTestCtr = false;
;
        m_exitTestCtr = false;//手动测试转浮充
				m_exitEqualCtr = false;//手动均充转浮充
				m_enterEqualCtr =  false;//手动浮充转均充
				
				
				
				
				
				
        // 防抖动计数器初始化
        m_chargeStateDebounceCnt = 0;
        m_faultStateDebounceCnt = 0;
				m_floatToEqualDebounceCnt = 0;
				
				
				m_equalExitCoef = PB_EQUAL_EXIT_COEF_DEFAULT; // 均充退出系数(0.01C)

	

        // 测试结果初始化
        memset(&m_batTestResult, 0, sizeof(m_batTestResult));
        memset(&m_batResetCtrl, 0, sizeof(m_batResetCtrl));

        // 错峰成员初始化
        m_peakCmd = PEAK_CMD_RELEASE;
        m_peakDischargeVolFloor = 0;
			 m_holdTargetVol = 0;
        m_peakSafeSoc = 0;
        m_peakDischargeActive = false;
        m_peakHoldActive = false;
    }

    // 核心入口函数（重构后）
    void CurLimitAndVolAdj(void);
		uint16_t GetBatSoc(uint8_t ch);
		uint16_t GetBatSoh(uint8_t ch);
		int32_t GetBatCurrent(uint8_t ch);
	  void LoadBattPara(void);
		void ChangeWorkMode(ChangeMode  changemode);
		void ResetSocSoh(uint8_t ch, BatResetType type, int16_t target_soc, int16_t target_soh);
		void SetPbBatteryManagerPara(SetParaId paraid,void *pPara);
		void * GetPbBatteryManagerPara(SetParaId paraid);
		ChargeStatus_E GetPbBatteryManagerChargeStatus(void);
    void SaveSocSohToBkp(uint8_t ch);
    bool ReadSocSohFromBkp(uint8_t ch, uint16_t &soc, uint16_t &actCap);
    void SaveEqPeriodCntToBkp(void);    // 周期均充计数持久化(带CRC8)
    bool ReadEqPeriodCntFromBkp(void);  // 读取并校验,失败返回false(计数应从0开始)
		void SetBattCap(uint8_t ch, uint16_t *val);
		uint16_t  GetTotalCap(void);
		uint16_t  GetTotalRatedCap(void);     // 获取总额定容量(1AH)，用于百分比参数换算
		uint16_t  GetTotalSOC(void);
		float GetDiverterRangeBase200(uint8_t ch);
		void * GetWorkStatusAddr(void) { return (void *)&m_workStatus; }

    // ===== 错峰控制接口 =====
    void HandleHoldState(void);                  // 保持态处理
    void SetPeakCmd(PeakCmd_E cmd);              // 设置错峰命令
    void SetPeakDischargeVolFloor(uint32_t vol); // 设置放电电压下限
    void SetPeakSafeSoc(uint8_t soc);            // 设置放电安全SOC
    bool IsPeakControlled(void) const;           // 是否被错峰接管
};

extern PbBatteryManager gBatteryManager;


#endif
