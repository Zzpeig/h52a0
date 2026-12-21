#ifndef MENUITEMCORE_H
#define MENUITEMCORE_H

#include "./BSP/MENUITEMCTRL/menuItemCtrl.h"
#include "gd32f4xx.h"
#include "./BSP/NET/Types.h"

// ============================================================================
// MenuItemCore.h — B类内容声明（不含中文字符串）
// 对应 MenuItemCore.cpp 中定义的全局变量/数组/函数
// 被 MenuItem.cpp（开发）和 MenuItem_m.cpp（编译）引用
// ============================================================================

// === Item 指针（原 L10-81） ===
extern Item *pPASSWORD;
extern Item *pChangePwdMenu;
extern Item *pDcdcMenu;
extern Item *pMainMenu;
extern Item *pCalibrationMenu;
extern Item *pNewCalibMenu;
extern Item *pSmrMenu;
extern Item *pPVMenu;
extern Item *pACMenu;
extern Item *pJinGuiMenu;
// === 配电单元设置菜单 ===
extern Item *pPduSetMenu;        // 配电单元设置（选路 + 单元参数，已合并）
extern Item *pPduTimingMenu;     // 定时时段设置
extern Item *pPduDisclaimerMenu; // 免责时段设置
extern Item *pUserPduMenu;       // 用户配电（按运营商归类累加）
extern uint8_t gPduMenuUnit;     // 当前选中的配电单元索引(0~PDU_UNIT_COUNT-1)
extern uint8_t gPduSlotIdx;      // 当前选中的定时/免责时段索引(0~4)
extern uint8_t gUserPduIdx;      // 当前选中的用户类型索引(0~6)
extern Item *pTestMenu;
extern Item *pRtAlarmMenu;
extern Item *pHistoryMenu;
extern Item *p4GModeMenu;
extern Item *p4GParamSetMenu;
extern Item *pSleepSetMenu;
extern Item *pModuleLimitMenu;
extern Item *pParaOpLogMenu;
extern Item *pUsbExportMenu;
extern Item *pSetTimeMenu;
extern Item *pPeakShavingMenu;
extern Item *pPeakSlotMenu;
extern Item *pPeakStatsMenu;
extern Item *pPeakDateMenu;
extern Item *pPeakImportMenu;
extern Item *pParafatImportMenu;
extern Item *pPduImportMenu;      // 配电单元参数U盘导入子菜单
extern Item *pRestoreDefaultMenu; // 恢复默认值菜单（擦除所有参数域）
extern Item *pNetSetMenu;         // 本机网络设置页（IP/掩码/网关）
extern Item *pSnmpSetMenu;        // SNMP 设置主页（协议版本 list + 子菜单入口）
extern Item *pSnmpAcctMenu;       // SNMP v3 账户设置页（账户/trap目标IP/使能）
extern Item *pSnmpPwdMenu;        // SNMP 账户密码页（N15：12 字符输入 + 两遍确认 + 是/否确认）
extern Item *pSnmpCommMenu;       // SNMP v1/v2c 帐户设置页（N16：读/写团体字，明文单次输入）

/* ==================== N15：密码字符集（菜单层与状态机共用）====================
   86 个 ASCII 可见字符，顺序"由常用到生僻"（默认密码含 @ ⇒ 紧跟字母数字之后 ✓）。
   ⭐ 只收 ASCII 可见字符：非 ASCII（全角/中文）在 NMS 侧按半角配置必然对不上 ✗
   ⭐ 长度固定 12（与"末位 Enter = 确认"的输入规则配套 ✓）；SNMP_PW_LEN 与
      SnmpTask.cpp 的 SNMP_PWD_LEN 必须一致（同为 12 ✓）。 */
#define SNMP_PW_LEN        12U
/* ⭐ 字符集（**顺序 = ↓ 键的顺序** ✓）：索引 0 = "*" 是**空位/屏蔽符**
   —— 它不会被写入密码（提交前会被拦截 ✓），只用于"未编辑的位显示 *" ✓。
   其余 63 个：0-9 a-z A-Z @（全部落在 SnmpPwdIsValid 允许的 0x21~0x7E 内 ✓）。
   ⚠️ 增删字符必须同步 SNMP_PWD_NCHARS ✓ */
#define SNMP_PWD_CHARSET   "*0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ@"
#define SNMP_PWD_NCHARS    64U      /* strlen(SNMP_PWD_CHARSET) == 64 ✓ */
#define SNMP_PWD_BLANK     0U       /* "*" 的下标 = 空位（不可提交 ✓） */

/* 字符 → 列表索引（0..NCHARS-1；不在字符集内返回 0 ✓）——定义于 MenuActive.cpp ✓
   ⚠️ 非 static：菜单层要用它把"该位当前字符"预置成列表选中项 ✓ */
uint8_t snmpPwdCharIdx(uint8_t c);

/* ==================== N15：密码页"视图"数据（定义于 MenuActive.cpp）====================
   ⭐ 完全照官方"密码输入页"的做法（MenuItemCore.cpp 的 PassWordList / PassList ✓）：
      **一张字符表 + 每位一个索引** —— 索引指向 "*"（= SNMP_PWD_BLANK）就显示 *，
      指向数字/字母就**显示该字符本身** ⇒ 编辑当前位时天然看得见内容 ✓。
   ⚠️ 反面教训：曾让"当前位用长表、其它位用只含 * 的短表" ✗ —— 框架是按索引取表项
      （handleFormatList:650 `pListOptions[targetIndex]`），短表里根本没有真实字符
      ⇒ 该位只能显示 "*" ✗（= "编辑时看不到改了什么" ✓）。
   ⚠️ 另一个教训：`itemXxxMenu()` **只在进入页面时调用一次**（框架惯例 ✓），
      所以"每帧同步"必须放在 `SetXxxActive()` 里 ✓。 */
extern uint8_t g_snmp_pwd_sel[SNMP_PW_LEN];   /* 12 位索引（= Item 的 st_pListPara ✓）*/
extern char    g_snmp_pwd_hint[26];           /* 页面第 2 行提示（**每帧刷新内容** ✓）*/
void   *snmpPwdGroupsGet(void);               /* 12 个"组"（全指向同一张字符表 ✓）*/
void    snmpPwdViewInit(void);                /* 幂等初始化（两个入口谁先跑都安全 ✓）*/

/* 第 2 行提示文字（定义于 MenuItem.cpp = GBK 文件 ⇒ 中文串安全 ✓）
   ⚠️ 不能在 UTF-8 文件里写中文字面量：ARMCC 会按 GBK 误读 ⇒ "missing closing quote" ✗ */
const char *snmpPwdHintText(uint8_t stage, uint8_t mismatch, uint8_t blankErr);

/* ==================== N16：v1/v2c 团体字"视图"数据（定义于 MenuActive.cpp）====================
   读/写两行同屏明文显示（各 12 位）；空位 = 空格（SNMP_COMM_CHARSET[0]，不是 '*'）。
   字符集与 N15 密码页独立：首位是空格（空字符/串尾），不含 '*'。 */
#define SNMP_COMM_CHARSET   " 0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ@"
#define SNMP_COMM_NCHARS    64U      /* strlen(SNMP_COMM_CHARSET) == 64 */
#define SNMP_COMM_BLANK     0U       /* 空格的下标 = 空字符/串尾 */
extern uint8_t g_snmp_comm_sel_ro[SNMP_PW_LEN];   /* 读行 12 位索引（= Item 的 st_pListPara）*/
extern uint8_t g_snmp_comm_sel_rw[SNMP_PW_LEN];   /* 写行 12 位索引 */
extern char    g_snmp_comm_hint[26];              /* 页面提示（每帧刷新内容）*/
void   *snmpCommGroupsRoGet(void);                /* 读行 12 个"组" */
void   *snmpCommGroupsRwGet(void);                /* 写行 12 个"组" */
void    snmpCommViewInit(void);                   /* 幂等初始化 */
void    snmpCommPageLoad(void);                   /* 进入页面：明文回显当前值 + 清状态 */
const char *snmpCommHintText(uint8_t done, uint8_t sameErr, uint8_t failErr, uint8_t blankErr);
extern Item *pSysCfgMenu;         // 系统配置主菜单（与"参数设置"同级）
extern Item *pLogMenu;            // 历史记录主菜单（与"参数设置"同级）
extern Item *pBuzzerMenu;         // 蜂鸣器设置子页（系统配置下）

// 新增设置页的渲染函数（定义于 MenuItem.cpp）
uint8_t itemNetSetMenu(Display *_display);
uint8_t itemSnmpAcctMenu(Display *_display);
uint8_t itemSnmpPwdMenu(Display *_display);   // SNMP 账户密码页（N15）
uint8_t itemSnmpCommMenu(Display *_display);  // SNMP v1/v2c 帐户设置页（N16）
uint8_t itemSnmpSetMenu(Display *_display);   // SNMP 设置主页（协议版本 + 子菜单入口）
uint8_t itemSysCfgMenu(Display *_display);   // 系统配置主菜单
uint8_t itemLogMenu(Display *_display);      // 历史记录主菜单
uint8_t itemBuzzerMenu(Display *_display);   // 蜂鸣器设置子页

// SNMP 账户配置读写接口（定义于 SNMP/SnmpTask.cpp，C 链接）
// 菜单层不直接引用 _snmp_params 结构，统一走这两个函数。
#ifdef __cplusplus
extern "C" {
#endif
extern void SnmpGetAcctConfig(unsigned char idx, unsigned char *ip4, unsigned char *en);
extern void SnmpSetAcctConfig(unsigned char idx, const unsigned char *ip4, unsigned char en);
/* N16：v1/v2c 共存开关 + 团体字（定义于 SNMP/SnmpTask.cpp）
   团体字 12 字节定长缓冲（1~12 字符，'\0' 填充），字符集同 N15（不含 '*'）。 */
extern void    SnmpGetCommConfig(char *ro13, char *rw13, unsigned char *en);
extern unsigned char SnmpGetCommChanged(void);                       /* bit0=读已改 bit1=写已改 */
extern int     SnmpSetCommField(unsigned char isWrite, const char *comm12);
extern int     SnmpSetV1v2c(unsigned char en);
#ifdef __cplusplus
}
#endif
extern Item *pUsbUpgradeMenu;
extern Item *pUsbOpMenu;
extern Item *pUsbImportUpgradeMenu;
extern Item *pPrio1AlarmMenu;
extern Item *pPrio2AlarmMenu;
extern Item *pPrio3AlarmMenu;
extern Item *pSetPrioAlarmMenu;
extern Item *pSetAlarmThdMenu;
extern Item *pSetDiAlarmMenu;
extern Item *pDryContactMenu;
extern Item *pDryContactTypeMenu;
extern Item *pDryContactRuleMenu;
extern Item *pSetPrioACAlarmMenu;
extern Item *pSetPrioDCAlarmMenu;
extern Item *pSetPrioBatAlarmMenu;
extern Item *pSetPrioModuleAlarmMenu;
extern Item *pSetPrioMonitorAlarmMenu;
extern Item *pSetPrioSwitchAlarmMenu;
extern Item *pSetPbManagerMenu;
extern Item *pSetPbEqualParaMenu;
extern Item *pSetPbLimitParaMenu;
extern Item *pSetBattParaMenu;
extern Item *pSetTestParaMenu;
extern Item *pParamSetMenu;
extern Item *pAlarmSetMenu;
extern Item *pPbBatterySetMenu;
extern Item *pSetSocSohMenu;
extern Item *pDownElectricParaMenu;
extern Item *pBaseDownElectricParaMenu;
extern Item *pExternDownElectricParaMenu;
extern Item *pBattDownChMenu;     // 电池下电对应DO路选择屏
extern uint8_t gBattDownChIdx;    // 电池下电菜单选中索引(0~4，默认1=第2路)
extern Item *pRunLogMenu;
extern Item *pEventLogMenu;
extern Item *pSysInfoMenu;
extern Item *pBatTestLogMenu;
extern Item *pRunMonSetMenu;
extern Item *pMonVarSelMenu;
extern Item *pEventVarSelMenu;
extern Item *pFirstBaseDownElectricParaMenu;
extern Item *pSecondBaseDownElectricParaMenu;
extern Item *pThirdBaseDownElectricParaMenu;
extern Item *pFourthBaseDownElectricParaMenu;
extern Item *pFifthBaseDownElectricParaMenu;
extern Item *pFirstExternDownElectricParaMenu;
extern Item *pSecondExternDownElectricParaMenu;
extern Item *pThirdExternDownElectricParaMenu;
extern Item *pFourthExternDownElectricParaMenu;
extern Item *pFifthExternDownElectricParaMenu;

// 记录清除菜单（管理员权限，由 KeyEnterGateCb 拦截进入）
extern Item *pRecordClearMenu;                 // 记录清除列表页
extern Item *pRecordClearWarnMenu;             // 告警记录清除确认页
extern Item *pRecordClearRunMenu;              // 运行记录清除确认页
extern Item *pRecordClearEventMenu;            // 事件记录清除确认页
extern Item *pRecordClearParaOpMenu;           // 操作日志清除确认页

// === Display 全局对象 ===
extern Display display;

// === 非中文字符串数组 ===
extern const uint8_t *workModList3[];
extern const uint8_t *workModList4[];
extern const uint8_t *peakQuarterList[];
extern const uint8_t *ordlist[];
extern const uint8_t *languagelist[];
extern const uint8_t *numberList[];
extern const uint8_t *recordUnvail1[];
extern const uint8_t *recordUnvail2[];
extern const uint8_t *alarmStatuList[];
extern const u8 *PassWordList[];
extern const uint8_t *diAlarmList[];
extern const uint8_t *setChList[];
extern u8 *imeilist[];

// === void* 包装数组 ===
extern void *Worklis[];
extern void *Workstatuslist[];
extern void *SwitchModule[];
extern void *PhaseListWrapper[];
extern void *OnOfflist[];
extern void *PeakQuarterList[];
extern void *IMEICode[];
extern void *CalibList[];
extern void *NewCalibList[];
extern void *CalibZeroStateList[];
extern void *OrdList[];
extern void *BattTypelist[];
extern void *Languagelist[];
extern void *AlarmDisplayList[];
extern void *DiAlarmList[];
extern void *PassList[];

// === 外部变量声明 ===
extern u8 TCPNetstatus;
extern u8 MQTTNetstatus;
extern u8 HTTPNetstatus;
extern u8 RSSI;
extern u8 CheckRSSIFlag;

// === 错峰用电菜单 void* 包装（不含中文，指针数组） ===
extern void *PeakSchedList[];
extern void *PeakSlotStateList[];
extern void *PeakActionList[];
extern void *PeakImportStateList[];
extern void *PeakImportActList[];
extern void *ParafatImportActList[];
extern void *ConnetStatusList[];
extern void *ChangeModeList[];
extern void *LimitCurModeList[];
extern void *DownModeList[];
extern void *PrioAlarmList[];
extern void *DiTriggerList[];
extern void *ModuleAlarmList[];
extern void *MonitorAlarmList[];
extern void *OnoffRunMonList[];
extern void *changePwdList[];
extern void *authStatusList[];
extern void *SetChList[];
extern void *OnOffDnArrayList[];

// === B类函数声明 ===
uint8_t itemTestMenu(Display *_display);
uint8_t wrapper_SetPrioACPrioAlarmMenu(Display *_display);
uint8_t wrapper_SetPrioDCPrioAlarmMenu(Display *_display);
uint8_t wrapper_SetPrioBatPrioAlarmMenu(Display *_display);
uint8_t wrapper_SetPrioModulePrioAlarmMenu(Display *_display);
uint8_t wrapper_SetPrioMonitorPrioAlarmMenu(Display *_display);
uint8_t wrapper_SetPrioSwitchPrioAlarmMenu(Display *_display);
uint8_t itemShowRTAlarm(Display *_display, Item **p);
uint8_t wrapper_Prio1ShowAlarm(Display *_display);
uint8_t wrapper_Prio2ShowAlarm(Display *_display);
uint8_t wrapper_Prio3ShowAlarm(Display *_display);
uint8_t itemHistoryMenu(Display *_display);

// 操作日志注册
const uint8_t* MainOpLog_GetName(uint8_t id, uint8_t pos);
const uint8_t* PeakOpLog_GetName(uint8_t id, uint8_t pos);
const uint8_t* PduOpLog_GetName(uint8_t id, uint8_t pos);   // 配电单元（定义于 MenuItem.cpp）
const uint8_t* SysOpLog_GetName(uint8_t id, uint8_t pos);   // 系统级事件（定义于 MenuItem.cpp）
void ParaOpLog_RegisterDefaultTables(void);

uint8_t itemParaOpLogMenu(Display *_display);

// 系统信息菜单（含中文，定义于 MenuItem.cpp）
uint8_t itemSysInfoMenu(Display *_display);

// 下电菜单 wrapper
uint8_t wrapper_FistDownParaMenu(Display *_display);
uint8_t wrapper_SecondDownParaMenu(Display *_display);
uint8_t wrapper_ThirdDownParaMenu(Display *_display);
uint8_t wrapper_FourthDownParaMenu(Display *_display);
uint8_t wrapper_FifthDownParaMenu(Display *_display);
uint8_t wrapper_FistExternDownParaMenu(Display *_display);
uint8_t wrapper_SecondExternDownParaMenu(Display *_display);
uint8_t wrapper_ThirdExternDownParaMenu(Display *_display);
uint8_t wrapper_FourthExternDownParaMenu(Display *_display);
uint8_t wrapper_FifthExternDownParaMenu(Display *_display);

uint8_t itemFistExternDownElectricParaMenu(Display *_display);
uint8_t itemSecondExternDownElectricParaMenu(Display *_display);
uint8_t itemThirdExternDownElectricParaMenu(Display *_display);
uint8_t itemFourthExternDownElectricParaMenu(Display *_display);
uint8_t itemFifthExternDownElectricParaMenu(Display *_display);

// 电池下电对应DO路选择屏（列表导航）
uint8_t itemBattDownChMenu(Display *_display);
uint8_t BattDownChActiv(Display *_display);

// 运行/事件记录
uint8_t itemRunLogMenu(Display *_display);
uint8_t itemEventLogMenu(Display *_display);
uint8_t itemBatTestLogMenu(Display *_display);

// 记录清除菜单
uint8_t itemRecordClearMenu(Display *_display);
uint8_t itemRecordClearWarnMenu(Display *_display);
uint8_t itemRecordClearRunMenu(Display *_display);
uint8_t itemRecordClearEventMenu(Display *_display);
uint8_t itemRecordClearParaOpMenu(Display *_display);

// 页面判断
bool isParamSettingPage(Item **curScreen);
bool isUserSettingPage(Item **curScreen);

// === A 类中文数组前向声明（MenuItemCore.cpp 引用） ===
extern const uint8_t *workModList[];
extern const uint8_t *workModList2[];
extern const uint8_t *Work_AC_Mode_Cur_List[];
extern const uint8_t *swlist[];
extern const uint8_t *limtCurlist[];
extern const uint8_t *phaseList[];
extern const uint8_t *onofflist[];
extern const uint8_t *caliblist[];
extern const uint8_t *newCalibList[];
extern const uint8_t *calibZeroStateList[];
extern const uint8_t *batttypelist[];
extern const uint8_t *peakSlotStateList[];
extern const uint8_t *peakActionList[];
extern const uint8_t *peakSchedList[];
extern const uint8_t *peakImportStateList[];
extern const uint8_t *peakImportActList[];
extern const uint8_t *parafatImportActList[];
extern const uint8_t *connetStatusList[];
extern const uint8_t *prioAlarmList[];
extern const uint8_t *acAlarmList[];
extern const uint8_t *moduleAlarmList[];
extern const uint8_t *monitorAlarmList[];
extern const uint8_t *alarmBehaviorList[];
extern const uint8_t *diTriggerList[];
extern const uint8_t *changeModeList[];
extern const uint8_t *limitCurModeList[];
extern const uint8_t *downModeList[];
extern const uint8_t *onoffList_mon[];
extern const uint8_t *authStatusTexts[];
extern const uint8_t *ChangePwdList[];
extern const uint8_t *onOffDnList[];
extern const uint8_t *paraSubNameTable[][4];
extern const uint8_t *peakOpLogNameTable[][4];

// A类函数声明（MenuItemCore.cpp 的 screenMessageArray 引用）
uint8_t itemDcdcMenu(Display *_display);
uint8_t itemMainMenu(Display *_display);
uint8_t itemParamSetMenu(Display *_display);
uint8_t itemUsbExportMenu(Display *_display);
uint8_t itemAlarmSetMenu(Display *_display);
uint8_t itemPbBatterySetMenu(Display *_display);
uint8_t itemSmrMenu(Display *_display);
uint8_t itemJinGuiMenu(Display *_display);
uint8_t itemPVMenu(Display *_display);
uint8_t item4GMenu(Display *_display);
uint8_t item4GParamSetMenu(Display *_display);
uint8_t itemSleepSetMenu(Display *_display);
uint8_t itemModuleLimitMenu(Display *_display);
uint8_t itemPeakShavingMenu(Display *_display);
uint8_t itemPeakSlotMenu(Display *_display);
uint8_t itemPeakStatsMenu(Display *_display);
uint8_t itemPeakDateMenu(Display *_display);
uint8_t itemPeakImportMenu(Display *_display);
uint8_t itemParafatImportMenu(Display *_display);
uint8_t itemPduImportMenu(Display *_display);      // 配电单元参数U盘导入
uint8_t itemRestoreDefaultMenu(Display *_display); // 恢复默认值（擦除所有参数域）
// 干接点告警联动
uint8_t itemDryContactMenu(Display *_display);
uint8_t itemDryContactTypeMenu(Display *_display);
uint8_t itemDryContactRuleMenu(Display *_display);
extern void FillRuleIndexList(uint8_t node);
uint8_t itemCalibrationMenu(Display *_display);
uint8_t itemNewCalibMenu(Display *_display);
uint8_t itemRtAlarmMenu(Display *_display);
uint8_t itemSetPrioAlarmMenu(Display *_display);
uint8_t itemOnSetPrioAlarmMenu(Display *_display, Item **p);
uint8_t itemPasswordMenu(Display *_display);
uint8_t itemSetTimeMenu(Display *_display);
uint8_t itemChangePwdMenu(Display *_display);
uint8_t itemSetSocSohMenu(Display *_display);
uint8_t itemAlarmThdMenu(Display *_display);
uint8_t itemDiAlarmSetMenu(Display *_display);
uint8_t itemShowPbManagerMenu(Display *_display);
uint8_t itemShowBattParaMenu(Display *_display);
uint8_t itemShowEqualParaMenu(Display *_display);
uint8_t itemShowLimitParaMenu(Display *_display);
uint8_t itemDownElectricParaMenu(Display *_display);
uint8_t itemBaseDownElectricParaMenu(Display *_display);
uint8_t itemFirstDownElectricParaMenu(Display *_display, Item **p);
uint8_t itemExternDownElectricParaMenu(Display *_display);
uint8_t itemExternDownElectricParaMenu_common(Display *_display, Item **p);
uint8_t itemRunMonSetMenu(Display *_display);
uint8_t itemMonVarSelMenu(Display *_display);
uint8_t itemEventVarSelMenu(Display *_display);
uint8_t itemACMenu(Display *_display);
uint8_t JinGuiMenuActiv(Display *_display);

// 配电单元设置菜单
uint8_t itemPduSetMenu(Display *_display);
uint8_t itemPduTimingMenu(Display *_display);
uint8_t itemPduDisclaimerMenu(Display *_display);
uint8_t PduTimingActiv(Display *_display);
uint8_t PduSetActiv(Display *_display);

// 用户配电菜单（按配电名称关键字归类，累加各分路电流/电量）
uint8_t itemUserPduMenu(Display *_display);
uint8_t UserPduActiv(Display *_display);
uint8_t UserPduClassify(uint8_t unit);            // 实现在 MenuItem.cpp（GBK，直接用中文关键字）
extern void *gUserRouteList[];                     // 用户类型导航列表

// 配电单元设置列表（void* 包装，供 %l 使用）
extern void *PduUnitList[];      // 12 路
extern void *PduNameList[];      // 52 项名称
extern void *PduUsageList[];     // 7 项用途
extern void *PduDownTypeList[];  // 4 项下电类型
extern void *PduYesNoList[];     // 2 项(否/是)
extern void *PduSlotList[];      // 5 时段

// U盘操作菜单
uint8_t itemUsbUpgradeMenu(Display *_display);
uint8_t itemUsbOpMenu(Display *_display);
uint8_t itemUsbImportUpgradeMenu(Display *_display);


#endif // MENUITEMCORE_H
