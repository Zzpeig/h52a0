#ifndef  __CANRULE_LN_H
#define  __CANRULE_LN_H

#include "./SYSTEM/can/can.h"
#include "./BSP/GeneralData.h"
#include "../ParaAccess.h"   /* P2 参数访问注入 */

#define MODULE_NUM 32


//------AccessObject---------
#define MONITOR_S   0xF0
#define BROADCAST   0



//--------Protocol----------
#define  CURRENT_SHARE 0
#define  NORMAL 1
#define  SOFTWARE_UPLOAD 2
#define  LOOP_MEASUREMENT 3



//------DuleWithObject-------
#define _NONE_ 0
#define SET_ADDR 1
#define SET_MODULE_TP 2
#define SET_CMD 3




#define MENERROR 0x0F
#define RULEERROR 0x0E
#define RECV_SN_ERROR 0x0D

#define ONLINE_TIME 500
#define FIRST_ONLINE_TIME 500
#define WAIT_TIME 0
#define WAIT_REC_TIME 1

#define WARNNING_STATUS 0
#define INPUT_ENERGY   WARNNING_STATUS+4
#define VOLTAGE        INPUT_ENERGY + 4
#define CURRENT        VOLTAGE + 2
#define VOLTAGE_AC     CURRENT + 2
#define CURRENT_AC     VOLTAGE_AC + 2
#define FREQUENCY      CURRENT_AC + 2
#define TEMP           FREQUENCY + 2
#define GET_SET_VOLTAGE    TEMP + 2
#define GET_SET_CUR_LIMIT  GET_SET_VOLTAGE + 2
#define SET_CUR_LIMIT      GET_SET_CUR_LIMIT + 2
#define INPUT_POWER        SET_CUR_LIMIT + 2
#define WRANNING           INPUT_POWER + 2
#define SET_ONOFF          WRANNING + 1
#define PHASEPOSITION      SET_ONOFF + 1
#define ONOFF              PHASEPOSITION + 1
#define MODULETYPE         ONOFF + 1
#define MODULE_RATE_I      MODULETYPE + 1
#define MODULE_EFFICIEN    MODULE_RATE_I + 1
#define LOAD_FACTOR          MODULE_EFFICIEN + 1


//--------SystemType---------
#define BROADCAST 0
#define MONITOR   1
#define ACDC      2
#define PVDC      3
#define OVER_DET  4



//---------MessageType-------
#define SET_DATA_CMD 0
#define SET_DATA_RESPONSE 1
#define READ_DATA 2
#define READ_DATA_RESPONSE 3
#define READ_SERIAL_RESPONSE 7
#define SET_MODULE_ADDR 10

//-----------CMD-------------

#define CMD_SET_LED_FLASH  98//模块指示灯
#define CMD_GET_SET_ONOFF 33 //模块开关机
#define CMD_SET_ADDR 13     //设置模块地址
#define CMD_SET_OUT_VOLTAGE 8 //设置输出电压
#define CMD_SET_CURRENT_LIMIT 20  //设置输出限流

#define CMD_GET_MODULE_STATUS 7    //读取模块状态字
#define CMD_GET_PS 77   //读模块设置的物理地址
#define CMD_GET_AC_V 2  //读交流输入电压
#define CMD_GET_AC_C 24  //读交流输入电流
#define CMD_GET_AC_F 30  //读交流频率
#define CMD_GET_OUT_V 0  //读输出电压
#define CMD_GET_OUT_I 1  // 读输出电流
#define CMD_GET_TMP 4    //读取模块温度
#define CMD_GET_SN 12    //读取模块序列号
#define CMD_GET_INFO 99   //读取模块特征值
#define CMD_GET_SET_OUT_VOLTAGE 8 //设置输出电压
#define CMD_GET_SET_CURRENT_LIMIT 20  //设置输出限流
#define CMD_GET_POWER 97 //获取输入功率
#define CMD_GET_ENERGY 96 //获取输入电量


//----------USER_CMD--------------

#define GET_OUT_V 0
#define GET_OUT_I 1
#define GET_STATUS 2
#define GET_AC_V   3
#define GET_AC_I   4
#define GET_AC_F   5
#define GET_OUT_VOLTAGE 6
#define GET_CURRENT_LIMIT 7

#define GET_ONOFF  12
#define GET_INPUT_POWR  13
#define GET_INPUT_ENERGY  14




#define SET_LED_FLASH 15
#define SET_OUT_VOLTAGE 6
#define SET_CURRENT_LIMIT 7
#define SET_ONOFF_CMD  12


//----------ErroType----------
#define NO_ERROR 0
#define OTHER_ERROR 1
#define CMD_ERROR 2
#define DATA_ERROR 3
#define ADDR_ERROR 4

#define MODULE_0N 0
#define MODULE_0FF 1


//------交流相位定定---------------
#define PH_C 0
#define PH_A 1
#define PH_B 2




//------------告警定义------------
#define FAN_FAULT  (uint32_t)((1u<<5)|(1u<<6))|(1u<<29))
#define OUTPUT_LOW (uint32_t)(1u<<2)
#define OUTPUT_HIGHT (uint32_t)((1u<<1)|(1u<<26))
#define INPUT_HIGHT (uint32_t)(1u<<3)
#define INPUT_LOW (uint32_t)(1u<<4)
#define TEMP_HIGHT (uint32_t)((1u<<7)|(1u<<9)|(1u<<10)|(1u<<19)|(1u<<21))
#define LIMIT_I_MODE (uint32_t)(2u<<17)
#define LIMIT_P_MODE (uint32_t)(1u<<17)
#define DCDC_OFF     (uint32_t)((1u<<24)|(1u<<25))
#define MODULE_FAULT  ~((uint32_t)(LIMIT_I_MODE|LIMIT_P_MODE| DCDC_OFF))



#define MODULE_TARGET_VOLTAGE 53500


typedef struct _LeiNengSN
{
		uint32_t   st_snL;
		uint16_t		st_snH;
		uint16_t    st_onlinetimer;
		_LeiNengSN  * st_pNext;
		_LeiNengSN  * st_pPre;
		uint8_t    st_addr;		
}LeiNengSN;

//雷能数据帧ID格式
typedef struct
{
		uint32_t st_Snl:6;
		uint32_t st_sAddr:8;
		uint32_t st_dAddr:8;
		uint32_t st_systemType:5;
		uint32_t st_protocol:2;
		uint32_t st_rev:3;
	
}Lnid;

//雷能数据帧格式
typedef struct
{
		uint32_t st_mType: 4;
		uint32_t st_eType:4;
		uint32_t st_mAddrandFrame:8;
		uint32_t st_cmdType:16;
		uint32_t st_cmdData;
		
}Lndata;



//模块控制
typedef struct{
	uint32_t setData;
	int8_t isCmd;
	uint8_t setAddr;
	int8_t setCmd;
	uint8_t NC;
		
}
ModuleCtrl;


// 定义指令结构体
typedef struct {
    uint32_t data ;
    uint8_t  addr;  // 用于传递参数，如速度值
	  uint8_t  cmdType;
	  uint8_t  modueType;
} SendCmdData;





class CanRuleLn
{
	private:
	  	LeiNengSN *m_psn,*m_pLeiNengSN;
	    uint16_t m_WaitTimer;
	    
	    //================ 模块休眠控制 ================
	    bool     m_sleepEnabled;       // 休眠使能开关
	    uint8_t  m_sleepMinCount;      // 最小保留模块数（休眠后至少保留的在线模块数）
	    uint16_t m_sleepLoadRatio;     // 休眠带载率阈值（千分比，低于此值触发休眠）
	    uint16_t m_wakeLoadRatio;      // 唤醒带载率阈值（千分比，高于此值触发唤醒）
	    uint16_t m_rotateTimeMin;      // 休眠轮换时间（分钟）
	    uint16_t m_dischargeWakeMin;   // 电池放电异常唤醒时间（分钟）
	    
	    uint32_t m_sleepBitmap;        // 休眠位图：bit=1 表示该模块处于休眠状态
	    uint32_t m_rotateTimerMin;     // 轮换计时器（累计分钟）
	    uint8_t  m_lastRotateIdx;      // 上次轮换的模块在排序列表中的索引
	    uint8_t  m_lastModuleCount;    // 上一周期的模块在线数，用于检测变化
	    uint8_t  m_sleepPhaseSort[MODULE_NUM]; // 按相位排序的模块地址列表
	    uint8_t  m_sleepPhaseCount;    // 排序列表有效条目数
	    uint8_t  m_sleepDischargeDebounce; // 放电唤醒冷却计数器（防抖）
    uint32_t m_sleepDischargeTime;     // 休眠放电累计计时(秒)，仅放电态累加，退出休眠清零

    // 轮换两阶段确认状态（避免无电池时"先关后开"掉电）
    uint8_t  m_rotatePendingWakeIdx;   // 已发开机命令、等待回读确认已开机的模块索引（0xFF=无）
    uint8_t  m_rotatePendingSleepIdx;  // 待休眠的旧模块索引（0xFF=无）
    uint16_t m_rotatePendingTimer;     // pending 计时(秒)：含开机确认等待 + 开机后稳定延时

	    //================ 仿真测试 ================
    bool     m_simEnable;           // 仿真模式使能
    uint16_t m_simModuleIo;         // 仿真系统总输出电流（0.01A）

    // 休眠防振荡：预判休眠后带载率是否会触发唤醒
    bool     m_skipSleepWarning;      // 预判告警标志（用于外部查询）
    uint16_t m_skipSleepCurRatio;     // 当前带载率（千分比，事件记录用）
    uint16_t m_skipSleepPostRatio;    // 预判后睡眠带载率（千分比，事件记录用）

    enum SleepCandidate { FIND_SLEEP, FIND_WAKE };
    int8_t findCandidate(SleepCandidate mode);  // 查找候选休眠/唤醒模块（返回index，-1=无）
    bool shouldSkipSleep(uint32_t totalAwakeIo, uint32_t totalAwakeRateI);  // 预判振荡保护（接收已算好的累加值）
    void trySleepOneModule();                           // 尝试休眠一个模块
    void tryWakeOneModule();                            // 尝试唤醒一个模块
    float getEffectiveRateI(uint8_t idx);               // 获取模块有效额定电流(A)，受负载率系数和相位限功率约束（返回浮点，避免整数截断）

			


	public:
	    uint8_t m_cmdlist[30];
	    ModuleData *m_pModuleData;
	    ModuleManage *m_pModuleManage;
	    ModuleCtrl *m_pModuleCtrl;
      AcData *m_pAcData;	
	    uint8_t *m_pModuleCount;
	    uint8_t *m_pModuleMaxCount;
	
	    uint32_t *m_pModuleCommStatus;	
	    uint32_t m_ModuleAddrlist;
	  
	
	   	
		

		  uint8_t m_listEnd;
	    uint8_t m_Maddr;
			uint8_t m_cmd;
			uint8_t m_moduleType;
			
	    CanPortA *m_pcan;
		
			
		
	  
	
	CanRuleLn(uint8_t _type);
 ~CanRuleLn();
 
 LeiNengSN *applySNList(void);
 LeiNengSN * deletSNList( LeiNengSN *psn);
 uint8_t dealWithData(PCanData pCanbuf);	 
	
 void Init(uint8_t prol);
 void moduleOnLineDetect();
 bool pollingModuleCmd(void);
 void bendPort(CanPortA *_canport);
 void dealWithDataOnPort(void);
 void bendModuleMem(LeiNengSN** ppLnbur,
                             ModuleData** ppModuleData,
                             ModuleManage** ppManage,
                             ModuleCtrl** ppCtrl,
                             AcData** ppAcData);
 void SendCmd(SendCmdData *pdata);
 
 virtual uint8_t dataDistribution(PCanData pCanbuf);
 virtual void reSetData(uint8_t addr);
 virtual void setPublicData();
 virtual void initCmdList();
 
 //================ 模块休眠控制接口 ================
 void initSleepControl();                            // 初始化休眠控制（上电加载参数后调用）
 void sleepControlTick(uint32_t elapsedMinutes, uint32_t elapsedSeconds);     // 每周期调用，执行休眠/唤醒/轮换逻辑
 void rebuildPhaseSortList();                        // 重建按相位排序的模块列表
 uint8_t getAwakeModuleCount();                      // 获取当前唤醒模块数
uint16_t calcLoadRatio(uint32_t &outAwakeIo, uint32_t &outAwakeRateI);  // 计算带载率，同时输出累加值供 shouldSkipSleep 复用
 void rotateModules(uint32_t elapsedSeconds);        // 轮换一个休眠模块（两阶段确认，elapsedSeconds用于开机后稳定延时）
void emergencyWakeAll();                            // 异常唤醒全部休眠模块
void updateSleepParamsFromFlash();                  // 从flash加载休眠参数到成员变量

//================ 整流模块限流接口 ================
void applyModuleLoadFactor();                       // 从flash加载模块负载率并应用到所有模块的_loadfact
void applyPhasePowerLimit();                        // 从flash读取各相限功率/效率，计算各相单模块输出功率(W)到ModuleManage

//================ 仿真测试接口 ================
void setSimEnable(bool enable);                     // 开启/关闭仿真模式
void setSimModuleIo(uint16_t io);                   // 设置仿真系统总输出电流（0.01A）
void getSimStatus(uint16_t *io, uint8_t *awakeCount, uint32_t *sleepBitmap); // 获取仿真状态
};


extern LeiNengSN    *glnRulebuf;


extern ModuleCtrl   *gmoduleCtrl;


extern LeiNengSN    *glnRulebufdc ;


extern ModuleCtrl   *gmoduleCtrldc;



extern CanRuleLn * pcanRuleln0;
extern CanRuleLn * pcanRuleln1;

/* P1 依赖注入：注册"电池放电状态"查询回调（User 层实现；true=电池处于放电/测试态）。
   BSP 层不再 include User/PbBatteryManager.h；未注册时按"非放电"处理。 */
void CanRuleLn_SetBatteryDischargingGetter(bool (*fn)(void));

/* P2 参数访问注入：注册参数读取回调（User 层桥接参数系统；本模块只读，setFn 传 NULL）。 */
void CanRuleLn_SetParaAccess(PfnParaGet getFn, PfnParaSet setFn);

extern QueueHandle_t xCanCmdQueue;


uint32_t getData(uint8_t*data,uint8_t type,uint8_t nb,uint8_t dat_len,uint8_t max_num);
void setData(uint8_t *data,uint8_t type,uint8_t nb,uint8_t dat_len,uint8_t max_num,uint32_t val);
void * getDataAddr(uint8_t*data,uint8_t type,uint8_t nb,uint8_t dat_len,uint8_t max_num);


	

#define GET_MODULE_DATA(w,x,y) getData(w,x,y,sizeof(ModuleData),MODULE_NUM)
#define SET_MODULE_DATA(w,x,y,z) setData(w,x,y,sizeof(ModuleData),MODULE_NUM,z)
#define GET_MODULE_DATA_ADDR(w,x,y) getDataAddr(w,x,y,sizeof(ModuleData),MODULE_NUM)

int applyModuleMem(LeiNengSN **ppLnbur,ModuleData ** ppData,ModuleManage ** ppmange,ModuleCtrl **ppctrl,AcData **ppAcData);



#endif
