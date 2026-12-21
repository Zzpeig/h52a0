// ============================================================================
// MenuItem.cpp — A类内容（仅含中文字符串的定义）
// B类内容（不含中文）已移出到 MenuItemCore.cpp
// 生成工具仅需遍历本文件，大幅减少解析量
// ============================================================================

#include "./BSP/MENUITEMCTRL/menuItemCtrl.h"
#include "./BSP/MacroCtrDef.h"
#include "resource.h"
#include "./BSP/ParaLog/ParaLog.h"
#include "./BSP/RunMon/RunMon.h"
#include "./BSP/NET/Types.h"   /* P2 God 头拆分：u8/uint16（SysGetFactoryName 就地声明） */
#include "allpara.h"   /* P2: 参数 ID 词汇表（原经 God 头传递获得） */
/* 2026-09-29 P0: explicit includes (were transitive via the god header) */
#include "./BSP/PARAFAT/Cparafat.h"
#include "PbBatteryManager.h"
#include "MenuItem.h"
#include "../BSP/KEY/key.h"   /* P2 extern 收敛：passwordshow */
#include "./BSP/CANRULELN/canruleln.h"
#include "./BSP/4G/4gNetWork.h"
#include "PeakShavingManager.h"
#include "PeakFlashImport.h"
#include "MenuItemCore.h"
#include "../JinGuiSwitch/JinGuiSwitch.h"
#include "../PowerDistribution/PowerDistributionUnit.h"
#include "UsbUpgrade.h"
#include "AlarmConfig.h"
#include "SysVersion.h"
#include <stdio.h>

//////////////////////////////////////////////主界面////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// 下标与 PeakSlotState_E 对齐：0=空白(未开启) 1=低谷 2=平段 3=高峰 4=尖峰
const uint8_t *Work_AC_Mode_Cur_List[] = {(const uint8_t *)"    ", (const uint8_t *)"低谷/", (const uint8_t *)"平段/", (const uint8_t *)"高峰/", (const uint8_t *)"尖峰/", NULL};
const uint8_t *workModList[] = {(const uint8_t *)"浮充", (const uint8_t *)"均充", (const uint8_t *)"测试", (const uint8_t *)"放电", (const uint8_t *)"故障", (const uint8_t *)"待机", (const uint8_t *)"停电", NULL};
const uint8_t *workModList2[] = {(const uint8_t *)"    ", (const uint8_t *)"削峰", (const uint8_t *)"待机", (const uint8_t *)"充电", (const uint8_t *)"放电", NULL};



uint8_t itemDcdcMenu(Display *_display) // 主界面
{
  void *getFlag =NULL;

	pDcdcMenu = DISPLAY_ITEM_BUFF ;
    // 错峰时段子状态 → 首页第二 %l (DISPLAY_BUFF(1) = pdisDisPlayData[1])
//    if (gPeakShaving.IsEnabled()) {
//        DISPLAY_BUFF(1) = (uint8_t)(gPeakShaving.GetCurrentSlotState() + 1); // 1=低谷 2=平段 3=高峰 4=尖峰
//    } else {
//        DISPLAY_BUFF(1) = 0; // 未开启，空白
//    }
	    DISPLAY_ITEM(pDcdcMenu, (uint8_t *)"%l  %l%l %l %l", Worklis, display.pdisDisPlayData, NONE_DO);
	    DISPLAY_ITEM(NULL, (uint8_t *)"直流电压      %F.2V", (uint8_t*)&BattVolt, 0, SCREEN_TWO_BYTE);
	    DISPLAY_ITEM(NULL, (uint8_t *)"输出电流      %F.1A",  ADDR8( DISPLAY_BUFF(5)), 0, SCREEN_TWO_BYTE);

	   DISPLAY_BATT_CUR_IF_ENABLE(SetBattCurEn1,
      DISPLAY_ITEM(NULL, (uint8_t *)"电池电流1     %F.2A",  (uint8_t*)&showBatt1, 0, SCREEN_TWO_BYTE);
			DISPLAY_ITEM(NULL, (uint8_t *)"电池SOC1   %F.2%",  (uint8_t*)ADDR8( DISPLAY_BUFF(7)), 0, SCREEN_TWO_BYTE);
	    DISPLAY_ITEM(NULL, (uint8_t *)"电池SOH1   %F.2%",  (uint8_t*)ADDR8( DISPLAY_BUFF(11)), 0, SCREEN_TWO_BYTE);
     );

		 DISPLAY_BATT_CUR_IF_ENABLE(SetBattCurEn2,
      DISPLAY_ITEM(NULL, (uint8_t *)"电池电流2     %F.2A",  (uint8_t*)&showBatt2, 0, SCREEN_TWO_BYTE);
			DISPLAY_ITEM(NULL, (uint8_t *)"电池SOC2   %F.2%",  (uint8_t*)ADDR8( DISPLAY_BUFF(9)), 0, SCREEN_TWO_BYTE);
	    DISPLAY_ITEM(NULL, (uint8_t *)"电池SOH2   %F.2%",  (uint8_t*)ADDR8( DISPLAY_BUFF(13)), 0, SCREEN_TWO_BYTE);
     );

	   DISPLAY_ITEM(NULL, (uint8_t *)"温度    %F.2℃", &tempVal[0], 0, SCREEN_TWO_BYTE);  /* N6: 传感器故障时显示 -327.68℃，明显超量程即表示未接/坏 */			   //
	  // DISPLAY_ITEM(NULL, (uint8_t *)"温度2    %F.2℃", &tmp_val2, 0, SCREEN_TWO_BYTE);			   //
	   DISPLAY_ITEM_END(NULL);																   // 结束

	return 0;
}


 //////////////////////////////////////////////////////主菜单/////////////////////////////////////////////////////////////

uint8_t itemMainMenu(Display *_display) // 主菜单
{
	 pMainMenu = DISPLAY_ITEM_BUFF;
	 DISPLAY_ITEM(pMainMenu, (uint8_t *)"参数设置",   NULL,(uint8_t *)(&pParamSetMenu),NEXT_SCREEN);
	 DISPLAY_ITEM(NULL, (uint8_t *)"系统配置",   NULL,(uint8_t *)(&pSysCfgMenu),NEXT_SCREEN);
	 DISPLAY_ITEM(NULL, (uint8_t *)"实时告警", NULL,(uint8_t *)(&pRtAlarmMenu),NEXT_SCREEN);
	 DISPLAY_ITEM(NULL,  (uint8_t *)"交流配电",    NULL, (uint8_t *)(&pACMenu), NEXT_SCREEN);
	 DISPLAY_ITEM(NULL,  (uint8_t *)"整流模块",    NULL, (uint8_t *)(&pSmrMenu),  NEXT_SCREEN);
	 DISPLAY_ITEM(NULL,  (uint8_t *)"智能空开",    NULL, (uint8_t *)(&pJinGuiMenu), NEXT_SCREEN);
	 DISPLAY_ITEM(NULL,  (uint8_t *)"用户配电",    NULL, (uint8_t *)(&pUserPduMenu), NEXT_SCREEN);
	 DISPLAY_ITEM(NULL,  (uint8_t *)"光伏模块",    NULL, (uint8_t *)(&pPVMenu),  NEXT_SCREEN);
	  DISPLAY_ITEM(NULL, (uint8_t *)"4G模块",    NULL, (uint8_t *)(&p4GModeMenu),  NEXT_SCREEN);
	  DISPLAY_ITEM(NULL, (uint8_t *)"历史记录",       NULL,(uint8_t *)(&pLogMenu),NEXT_SCREEN);
    DISPLAY_ITEM(NULL, (uint8_t *)"系统信息", NULL, (uint8_t *)(&pSysInfoMenu),    NEXT_SCREEN);
	 DISPLAY_ITEM(NULL, (uint8_t *)"TEST",       NULL,  (uint8_t *)(&pTestMenu), NEXT_SCREEN);
	 DISPLAY_ITEM_END(NULL); // 结束

	return 0;
}

/////////////////////////////////////////////////参数设置主菜单////////////////////////////////////////////////////////////////
// 仅保留"影响设备运行的业务参数"。与系统/权限/网络/记录/维护/升级相关项
// 已迁至同级的「系统配置」菜单（itemSysCfgMenu）。
uint8_t itemParamSetMenu(Display *_display)
{
    pParamSetMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pParamSetMenu, (uint8_t *)"告警设置",      NULL,(uint8_t *)(&pAlarmSetMenu),     NEXT_SCREEN);
    DISPLAY_ITEM(NULL,          (uint8_t *)"铅酸电池设置",  NULL,(uint8_t *)(&pPbBatterySetMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL,          (uint8_t *)"下电设置"   ,   NULL,(uint8_t *)(&pDownElectricParaMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL,          (uint8_t *)"干接点设置",    NULL,(uint8_t *)(&pDryContactMenu),     NEXT_SCREEN);
    DISPLAY_ITEM(NULL,          (uint8_t *)"监控设置",      NULL, (uint8_t *)(&pRunMonSetMenu),   NEXT_SCREEN);
    DISPLAY_ITEM(NULL,          (uint8_t *)"电压电流校准",  NULL,(uint8_t *)(&pNewCalibMenu),       NEXT_SCREEN);
    DISPLAY_ITEM(NULL,          (uint8_t *)"休眠设置",      NULL,(uint8_t *)(&pSleepSetMenu),          NEXT_SCREEN);
    DISPLAY_ITEM(NULL,          (uint8_t *)"整流模块限流",  NULL,(uint8_t *)(&pModuleLimitMenu),      NEXT_SCREEN);
    DISPLAY_ITEM(NULL,          (uint8_t *)"错峰用电设置",  NULL,(uint8_t *)(&pPeakShavingMenu),      NEXT_SCREEN);
    DISPLAY_ITEM(NULL,          (uint8_t *)"配电单元设置",  NULL,(uint8_t *)(&pPduSetMenu),            NEXT_SCREEN);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

///////////////////////////////////////////////系统配置主菜单（与参数设置同级）////////////////////////////////////////////////
// 时钟 / 权限 / 网络 / 记录 / 维护 / 升级 —— 这些子页本身仍在 isParamSettingPage()
// 列表内，因此"进入具体设置页需管理员权限"的规则完全不变。
// 蜂鸣器设置页下拉项：0=否(禁止告警蜂鸣) 1=是(允许告警蜂鸣)
const uint8_t *buzzerEnableInner[] = {
    (const uint8_t *)"否",
    (const uint8_t *)"是",
    NULL
};
void *buzzerEnableList[] = { buzzerEnableInner };

uint8_t itemSysCfgMenu(Display *_display)
{
    pSysCfgMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pSysCfgMenu, (uint8_t *)"时间设置",      NULL,(uint8_t *)(&pSetTimeMenu),   NEXT_SCREEN);
    DISPLAY_ITEM(NULL,        (uint8_t *)"密码输入",      NULL,(uint8_t *)(&pPASSWORD),        NEXT_SCREEN);
    DISPLAY_ITEM(NULL,        (uint8_t *)"本机网络设置",  NULL,(uint8_t *)(&pNetSetMenu),            NEXT_SCREEN);
    DISPLAY_ITEM(NULL,        (uint8_t *)"SNMP设置",      NULL,(uint8_t *)(&pSnmpSetMenu),           NEXT_SCREEN);   /* SNMP：协议版本 + 账户子菜单 */
    DISPLAY_ITEM(NULL,        (uint8_t *)"4G参数设置",    NULL,(uint8_t *)(&p4GParamSetMenu),       NEXT_SCREEN);
    DISPLAY_ITEM(NULL,        (uint8_t *)"蜂鸣器设置",    NULL,(uint8_t *)(&pBuzzerMenu),            NEXT_SCREEN);
    DISPLAY_ITEM(NULL,        (uint8_t *)"记录清除",      NULL,(uint8_t *)(&pRecordClearMenu),       NEXT_SCREEN);
    DISPLAY_ITEM(NULL,        (uint8_t *)"恢复出厂设置",  NULL,(uint8_t *)(&pRestoreDefaultMenu),    NEXT_SCREEN);
    extern volatile uint8_t g_usb_mounted;
    if (g_usb_mounted) {
        DISPLAY_ITEM(NULL,    (uint8_t *)"U盘操作",       NULL,(uint8_t *)(&pUsbOpMenu),             NEXT_SCREEN);
    } else {
        DISPLAY_ITEM(NULL,    (uint8_t *)"U盘操作(需U盘)", NULL, NULL, NONE_DO);
    }
    DISPLAY_ITEM_END(NULL);
    return 0;
}

///////////////////////////////////////////////////蜂鸣器设置子页////////////////////////////////////////////////
// 菜单位置：系统配置 → 蜂鸣器设置。选择"是"允许告警蜂鸣，"否"禁止。
uint8_t itemBuzzerMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 20);

    uint32_t val = 0;
    if (parafat.getPara(BUZZER_ENABLE, &val) == GET_PARA_OK) {
        DISPLAY_BUFF(0) = (val & 0xFF) ? 1 : 0;
    } else {
        DISPLAY_BUFF(0) = gBuzzerEnable ? 1 : 0;   // 未存过则用当前运行值（默认允许）
    }

    pBuzzerMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pBuzzerMenu, (uint8_t *)"告警蜂鸣     %l", (void *)buzzerEnableList, ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

///////////////////////////////////////////////////历史记录主菜单（与参数设置同级）////////////////////////////////////////////////
// 汇集全部"记录浏览"入口：告警/运行/事件/测试记录 + 操作日志。
// 这些页面本来就在 isParamSettingPage() 之外（无需权限即可查看），迁移后权限行为不变。
uint8_t itemLogMenu(Display *_display)
{
    pLogMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pLogMenu, (uint8_t *)"告警记录", NULL,(uint8_t *)(&pHistoryMenu),   NEXT_SCREEN);
    DISPLAY_ITEM(NULL,     (uint8_t *)"运行记录", NULL,(uint8_t *)(&pRunLogMenu),    NEXT_SCREEN);
    DISPLAY_ITEM(NULL,     (uint8_t *)"事件记录", NULL,(uint8_t *)(&pEventLogMenu),  NEXT_SCREEN);
    DISPLAY_ITEM(NULL,     (uint8_t *)"测试记录", NULL,(uint8_t *)(&pBatTestLogMenu),NEXT_SCREEN);
    DISPLAY_ITEM(NULL,     (uint8_t *)"操作日志", NULL,(uint8_t *)(&pParaOpLogMenu), NEXT_SCREEN);
    DISPLAY_ITEM_END(NULL);
    return 0;
}



uint8_t itemUsbExportMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 10);  // 清空显示缓存，避免上一页面残留值
    g_usb_export_type = 5;                  // 默认导出类型：错峰参数

static 	const uint8_t *usbExpList[] = {
        (const uint8_t *)"告警记录",
        (const uint8_t *)"运行记录",
        (const uint8_t *)"事件记录",
        (const uint8_t *)"操作日志",
        (const uint8_t *)"Parafat参数",
        (const uint8_t *)"错峰参数",
        (const uint8_t *)"配电单元参数",
        NULL

    };

static void *UsbExpList[]={usbExpList};

static const uint8_t *usbExpActList[] = {
        (const uint8_t *)"开始导出",
        (const uint8_t *)"导出中...",
        (const uint8_t *)"请重插U盘",
        NULL
    };
static void *UsbExpActList[]={usbExpActList};

    pUsbExportMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pUsbExportMenu, (uint8_t *)"导出类型: %l",(void *)UsbExpList, ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"进度: %d/%d", (void *)ADDR8(DISPLAY_BUFF(1)), NULL, NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"完成: %F.1%", (void *)ADDR8(DISPLAY_BUFF(5)), NULL, SCREEN_TWO_BYTE|MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l", (void *)UsbExpActList, ADDR8(DISPLAY_BUFF(7)), MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"Parafat: 有效%u  无效%u", (void *)ADDR8(DISPLAY_BUFF(9)), NULL, NONE_DO);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

///////////////////////////////////////////////记录清除菜单////////////////////////////////////////////////////////////////
// 是/否选择列表（默认"否"=0）
static const uint8_t *yesNoList[] = {
    (const uint8_t *)"否",
    (const uint8_t *)"是",
    NULL
};
static void *yesNoListWrap[] = { yesNoList };

// 记录清除列表页：选择要清除的记录类型
uint8_t itemRecordClearMenu(Display *_display)
{
    pRecordClearMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pRecordClearMenu, (uint8_t *)"告警记录", NULL, (uint8_t *)(&pRecordClearWarnMenu),   NEXT_SCREEN);
    DISPLAY_ITEM(NULL,             (uint8_t *)"运行记录", NULL, (uint8_t *)(&pRecordClearRunMenu),    NEXT_SCREEN);
    DISPLAY_ITEM(NULL,             (uint8_t *)"事件记录", NULL, (uint8_t *)(&pRecordClearEventMenu),  NEXT_SCREEN);
    DISPLAY_ITEM(NULL,             (uint8_t *)"操作日志", NULL, (uint8_t *)(&pRecordClearParaOpMenu), NEXT_SCREEN);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

// 通用确认页构造宏不便展开，分别写 4 个确认页（结构一致）
uint8_t itemRecordClearWarnMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 1);   // 默认"否"
    pRecordClearWarnMenu = DISPLAY_ITEM_BUFF;
  	DISPLAY_ITEM(pRecordClearWarnMenu, (uint8_t *)"清除告警记录: %l", (void *)yesNoListWrap, ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

uint8_t itemRecordClearRunMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 1);
    pRecordClearRunMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pRecordClearRunMenu, (uint8_t *)"清除运行记录: %l", (void *)yesNoListWrap, ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

uint8_t itemRecordClearEventMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 1);
    pRecordClearEventMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pRecordClearEventMenu, (uint8_t *)"清除事件记录: %l", (void *)yesNoListWrap, ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

uint8_t itemRecordClearParaOpMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 1);
    pRecordClearParaOpMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pRecordClearParaOpMenu, (uint8_t *)"清除操作日志: %l", (void *)yesNoListWrap, ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

/////////////////////////////////////////////////系统信息菜单////////////////////////////////////////////////////////////////
// 纯只读信息页：采集器名称 / 软件版本号 / 厂家名称 / 设备编号
// 软件版本号 = V主版本.次版本.编译序号(4位补零)，编译序号由 tools/build_num.bat 每次编译自增
// 厂家名称取自主参数 SYS_FACTORY_NAME0~4(20字节ASCII，默认 "Mentech-power")
void SysGetFactoryName(char *out, uint8_t outSize);   // 定义于 InitAllFunAndPara.cpp

uint8_t itemSysInfoMenu(Display *_display)
{
    if (_display == NULL) return 0;
    pSysInfoMenu = DISPLAY_ITEM_BUFF;

    // 软件版本号字符串
    static uint8_t s_swVerStr[32] = {0};
    snprintf((char *)s_swVerStr, sizeof(s_swVerStr),
             "软件版本号:V%d.%d.%04u", SYS_VER_MAIN, SYS_VER_SUB, (unsigned int)SYS_BUILD_NUM);

    // 厂家名称字符串(取自主参数，默认 "Mentech-power")
    static uint8_t s_factoryStr[40] = {0};
    {
        char name[24] = {0};
        SysGetFactoryName(name, sizeof(name));
        snprintf((char *)s_factoryStr, sizeof(s_factoryStr), "厂家名称:%s", name);
    }

    DISPLAY_ITEM(pSysInfoMenu, (uint8_t *)"采集器名称:" SYS_COLLECTOR_NAME, NULL, NULL, NONE_DO);
    DISPLAY_ITEM(NULL,          s_swVerStr,   NULL, NULL, NONE_DO);
    DISPLAY_ITEM(NULL,          s_factoryStr, NULL, NULL, NONE_DO);
    DISPLAY_ITEM(NULL,          (uint8_t *)"设备编号:" SYS_DEVICE_SN, NULL, NULL, NONE_DO);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

/////////////////////////////////////////////////告警设置子菜单////////////////////////////////////////////////////////////////
uint8_t itemAlarmSetMenu(Display *_display)
{
    pAlarmSetMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pAlarmSetMenu, (uint8_t *)"告警阀值设置",   NULL,(uint8_t *)(&pSetAlarmThdMenu),      NEXT_SCREEN);
    DISPLAY_ITEM(NULL,           (uint8_t *)"交流告警优先级", NULL,(uint8_t *)(&pSetPrioACAlarmMenu),    NEXT_SCREEN);
    DISPLAY_ITEM(NULL,           (uint8_t *)"直流告警优先级", NULL,(uint8_t *)(&pSetPrioDCAlarmMenu),    NEXT_SCREEN);
    DISPLAY_ITEM(NULL,           (uint8_t *)"电池告警优先级", NULL,(uint8_t *)(&pSetPrioBatAlarmMenu),   NEXT_SCREEN);
    DISPLAY_ITEM(NULL,           (uint8_t *)"模块告警优先级", NULL,(uint8_t *)(&pSetPrioModuleAlarmMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL,           (uint8_t *)"监控告警优先级", NULL,(uint8_t *)(&pSetPrioMonitorAlarmMenu),NEXT_SCREEN);
    DISPLAY_ITEM(NULL,           (uint8_t *)"开关告警优先级", NULL,(uint8_t *)(&pSetPrioSwitchAlarmMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL,           (uint8_t *)"DI告警配置",    NULL,(uint8_t *)(&pSetDiAlarmMenu),        NEXT_SCREEN);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

// ===== 干接点联动用列表 =====
static const uint8_t *dryContactChList[] = {
    (const uint8_t *)"干接点1",(const uint8_t *)"干接点2",(const uint8_t *)"干接点3",
    (const uint8_t *)"干接点4",(const uint8_t *)"干接点5",NULL};
void * DryContactChList[] = {dryContactChList};
static const uint8_t *dryContactLevelList[] = {
    (const uint8_t *)"低",(const uint8_t *)"高",NULL};
void *DryContactLevelList[] = {dryContactLevelList};
static const uint8_t *ruleList[] = {
    (const uint8_t *)"规则1",(const uint8_t *)"规则2",(const uint8_t *)"规则3",(const uint8_t *)"规则4",
    (const uint8_t *)"规则5",(const uint8_t *)"规则6",(const uint8_t *)"规则7",(const uint8_t *)"规则8",
    (const uint8_t *)"规则9",(const uint8_t *)"规则10",(const uint8_t *)"规则11",(const uint8_t *)"规则12",
    (const uint8_t *)"规则13",(const uint8_t *)"规则14",(const uint8_t *)"规则15",(const uint8_t *)"规则16",NULL};
void * RuleList[] = { ruleList};
static const uint8_t *enableList[] = {
    (const uint8_t *)"禁用",(const uint8_t *)"启用",NULL};
void * EnableList[] = { enableList};
static const uint8_t *nodeList[] = {
    (const uint8_t *)"AC",(const uint8_t *)"BASE",(const uint8_t *)"DI",
    (const uint8_t *)"DO",(const uint8_t *)"REC",(const uint8_t *)"PV",NULL};
void * NodeList[] = {nodeList};
static const uint8_t *acIndexList[] = {
    (const uint8_t *)"过压A相",(const uint8_t *)"过压B相",(const uint8_t *)"过压C相",
    (const uint8_t *)"欠压A相",(const uint8_t *)"欠压B相",(const uint8_t *)"欠压C相",
    (const uint8_t *)"缺相A相",(const uint8_t *)"缺相B相",(const uint8_t *)"缺相C相",NULL};
void * AcIndexList[]={acIndexList};
static const uint8_t *baseIndexList[] = {
    (const uint8_t *)"直流过压",(const uint8_t *)"直流欠压",(const uint8_t *)"直流过流",
    (const uint8_t *)"交流过流",(const uint8_t *)"交流过频",(const uint8_t *)"交流欠频",
    (const uint8_t *)"环境过温",(const uint8_t *)"环境欠温",(const uint8_t *)"环境过湿",
    (const uint8_t *)"环境欠湿",(const uint8_t *)"交流停电",NULL};
void * BaseIndexList[]={baseIndexList};
static const uint8_t *doIndexList[] = {
    (const uint8_t *)"第1次下电",(const uint8_t *)"第2次下电",(const uint8_t *)"第3次下电",
    (const uint8_t *)"第4次下电",(const uint8_t *)"第5次下电",NULL};
void * DoIndexList[] = {doIndexList};
static char     gRecNameBuf[32][16];
static char     gPvNameBuf[32][16];
static char     gDiIdxBuf[10][16];
static const uint8_t *RecIndexList[33];
static const uint8_t *PvIndexList[33];
static const uint8_t *DiIndexList[11];
const uint8_t *gRuleIndexList[33];   // 规则页"告警下标"动态列表（内容随节点变化）
void * RuleIndexList[] = {gRuleIndexList};
static uint8_t  gRuleIndexCount = 0;

///////////////////////////////////////////////////干接点设置（容器）////////////////////////////////////////////////////////////////
uint8_t itemDryContactMenu(Display *_display)
{
    pDryContactMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pDryContactMenu, (uint8_t *)"触发类型设置", NULL,(uint8_t *)(&pDryContactTypeMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL,           (uint8_t *)"规则设置",     NULL,(uint8_t *)(&pDryContactRuleMenu),  NEXT_SCREEN);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

///////////////////////////////////////////////////干接点：触发类型设置////////////////////////////////////////////////////////////////
uint8_t itemDryContactTypeMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 20);
    VALU8(DISPLAY_BUFF(8)) = 0xFF;   // 通道缓存标记
    pDryContactTypeMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pDryContactTypeMenu, (uint8_t *)"干接点: %l",   DryContactChList,      ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,                (uint8_t *)"常态电平: %l", DryContactLevelList,  ADDR8(DISPLAY_BUFF(1)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

///////////////////////////////////////////////////干接点：规则设置////////////////////////////////////////////////////////////////
uint8_t itemDryContactRuleMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 40);
    uint8_t rule = VALU8(DISPLAY_BUFF(0));
    AlarmDoLink_t *r = &gDryContactRule[rule];
    VALU8(DISPLAY_BUFF(1)) = r->enable;
    VALU8(DISPLAY_BUFF(2)) = r->node;
    VALU8(DISPLAY_BUFF(3)) = r->index;
    VALU8(DISPLAY_BUFF(4)) = (r->doCh >= 5 && r->doCh <= 9) ? (uint8_t)(r->doCh - 5) : 0;
    VALU8(DISPLAY_BUFF(8)) = 0xFF;   // 规则缓存标记
    VALU8(DISPLAY_BUFF(9)) = 0xFF;   // 节点缓存标记
    FillRuleIndexList(r->node);
    pDryContactRuleMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pDryContactRuleMenu, (uint8_t *)"规则: %l",     RuleList,        ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,                (uint8_t *)"使能: %l",      EnableList,      ADDR8(DISPLAY_BUFF(1)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,                (uint8_t *)"告警节点: %l",  NodeList,        ADDR8(DISPLAY_BUFF(2)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,                (uint8_t *)"告警下标: %l",  RuleIndexList,  ADDR8(DISPLAY_BUFF(3)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,                (uint8_t *)"目标DO: %l",    DryContactChList,ADDR8(DISPLAY_BUFF(4)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

/////////////////////////////////////////////////铅酸电池设置子菜单////////////////////////////////////////////////////////////////
uint8_t itemPbBatterySetMenu(Display *_display)
{
    pPbBatterySetMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pPbBatterySetMenu, (uint8_t *)"电池参数",      NULL,(uint8_t *)(&pSetBattParaMenu),   NEXT_SCREEN);
    DISPLAY_ITEM(NULL,               (uint8_t *)"电池充电设置",  NULL,(uint8_t *)(&pSetPbEqualParaMenu),NEXT_SCREEN);
    DISPLAY_ITEM(NULL,               (uint8_t *)"限流与测试设置",NULL,(uint8_t *)(&pSetPbLimitParaMenu),NEXT_SCREEN);
    DISPLAY_ITEM(NULL,               (uint8_t *)"SOC设置",   NULL,(uint8_t *)(&pSetSocSohMenu),     NEXT_SCREEN);
    DISPLAY_ITEM(NULL,               (uint8_t *)"电压电流校准",  NULL,(uint8_t *)(&pCalibrationMenu),   NEXT_SCREEN);
    DISPLAY_ITEM_END(NULL);
    return 0;
}


///////////////////////////////////////////////////整流模块//////////////////////////////////////////////////////////////////////////
const uint8_t * swlist[]={(const uint8_t *)"开机",(const uint8_t *)"关机",(const uint8_t *)"休眠",(const uint8_t *)"--",NULL};
const uint8_t * limtCurlist[]={(const uint8_t *)"限流",(const uint8_t *)"正常",(const uint8_t *)"故障",(const uint8_t *)"--",NULL};
const uint8_t * phaseList[]={(const uint8_t *)"无",(const uint8_t *)"A相",(const uint8_t *)"B相",(const uint8_t *)"C相",NULL};

uint8_t itemSmrMenu(Display *_display)//整流
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,20);


	 static SendCmdData cmdData;

	  cmdData.addr = 0;//广播所有模块
	  cmdData.modueType = ACDC;
	  cmdData.cmdType = SET_LED_FLASH;
	  cmdData.data = 0;//常亮



	  _display->pEscCmdQueue = &xCanCmdQueue;//设置退出时发送消息内容
		_display->pEscQueueData = &cmdData;



	  DISPLAY_BUFF(0) = 1;
	  pSmrMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pSmrMenu, (uint8_t *)"当前模块    %O/$O",    ADDR8( DISPLAY_BUFF(0)),  NULL, MODIFI_PARA);
	  DISPLAY_ITEM(NULL,     (uint8_t *)"工作状态    %l/%l",   Workstatuslist, ADDR8( DISPLAY_BUFF(2)), MODIFI_PARA);
	  DISPLAY_ITEM(NULL,     (uint8_t *)"输出 %F.2V  %F.2A",    ADDR8( DISPLAY_BUFF(4)),  NULL,SCREEN_TWO_BYTE);//2 3 4 5
	  DISPLAY_ITEM(NULL,     (uint8_t *)"输入 %F.1V  %F.2A",    ADDR8( DISPLAY_BUFF(8)),  NULL,SCREEN_TWO_BYTE);// 6 7 8 9
	  DISPLAY_ITEM(NULL,     (uint8_t *)"温度        %F.2℃",		ADDR8( DISPLAY_BUFF(12)),   NULL,SCREEN_TWO_BYTE);
		DISPLAY_ITEM(NULL,     (uint8_t *)"电压设置值   %F.2V",		ADDR8( DISPLAY_BUFF(20)),   NULL,SCREEN_TWO_BYTE);
		DISPLAY_ITEM(NULL,     (uint8_t *)"限流设置值   %F.2A",		ADDR8( DISPLAY_BUFF(22)),   NULL,SCREEN_TWO_BYTE);
		DISPLAY_ITEM(NULL,     (uint8_t *)"相位          %l",       PhaseListWrapper, ADDR8( DISPLAY_BUFF(16)), NULL);
    DISPLAY_ITEM(NULL,     (uint8_t *)" %l",     SwitchModule,ADDR8( DISPLAY_BUFF(14)),MODIFI_PARA);	//0 1

	  DISPLAY_ITEM_END(NULL); // 结束

	  return 0;
}


////////////////////////////////////////////////////////光伏模块/////////////////////////////////////////////////////////////


uint8_t itemPVMenu(Display *_display)//
{
    memset( ADDR8( DISPLAY_BUFF(0)),0,20);

	  static SendCmdData cmdData;

	  cmdData.addr = 0;//广播所有模块
	  cmdData.modueType = PVDC;
	  cmdData.cmdType = SET_LED_FLASH;
	  cmdData.data = 0;//常亮



	  _display->pEscCmdQueue = &xCanCmdQueue;//设置退出时发送消息内容
		_display->pEscQueueData = &cmdData;


	  DISPLAY_BUFF(0) = 1;
	  pPVMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pPVMenu, (uint8_t *)"当前模块    %O/$O",    ADDR8( DISPLAY_BUFF(0)),  NULL, MODIFI_PARA);
	  DISPLAY_ITEM(NULL,     (uint8_t *)"工作状态    %l/%l",   Workstatuslist, ADDR8( DISPLAY_BUFF(2)), MODIFI_PARA);
	  DISPLAY_ITEM(NULL,     (uint8_t *)"输出 %F.2V  %F.2A",    ADDR8( DISPLAY_BUFF(4)),  NULL,SCREEN_TWO_BYTE);//2 3 4 5
	  DISPLAY_ITEM(NULL,     (uint8_t *)"输入 %F.1V  %F.2A",    ADDR8( DISPLAY_BUFF(8)),  NULL,SCREEN_TWO_BYTE);// 6 7 8 9
	  DISPLAY_ITEM(NULL,     (uint8_t *)"温度        %F.2℃",		ADDR8( DISPLAY_BUFF(12)),   NULL,SCREEN_TWO_BYTE);
    DISPLAY_ITEM(NULL,     (uint8_t *)"电压设置值   %F.2V",		ADDR8( DISPLAY_BUFF(20)),   NULL,SCREEN_TWO_BYTE);
		DISPLAY_ITEM(NULL,     (uint8_t *)"限流设置值   %F.2A",		ADDR8( DISPLAY_BUFF(22)),   NULL,SCREEN_TWO_BYTE);
    DISPLAY_ITEM(NULL,     (uint8_t *)" %l",     SwitchModule,ADDR8( DISPLAY_BUFF(14)),MODIFI_PARA);	//0 1

	  DISPLAY_ITEM_END(NULL); // 结束

	  return 0;
}

////////////////////////////////////////////////////////4G模块/////////////////////////////////////////////////////////////


const uint8_t * onofflist[]={(const uint8_t *)"关",(const uint8_t *)"开",NULL};

// ---------------- 错峰用电菜单列表 ----------------
const uint8_t * peakSlotStateList[] = {(const uint8_t *)"低谷",(const uint8_t *)"平段",(const uint8_t *)"高峰",(const uint8_t *)"尖峰",NULL};
const uint8_t * peakActionList[] = {(const uint8_t *)"不充不放",(const uint8_t *)"充电",(const uint8_t *)"放电",NULL};
const uint8_t * peakSchedList[] = {(const uint8_t *)"表1",(const uint8_t *)"表2",(const uint8_t *)"表3",(const uint8_t *)"表4",(const uint8_t *)"表5",NULL};

// 错峰时段表导入页：状态文本 / 导入动作列表
const uint8_t * peakImportStateList[] = {
    (const uint8_t *)"就绪",
    (const uint8_t *)"导入中",
    (const uint8_t *)"成功",
    (const uint8_t *)"失败",
    (const uint8_t *)"成功,部分需重启",
    NULL
};

const uint8_t * peakImportActList[] = { (const uint8_t *)"导入", NULL };

// U盘升级状态文本（索引与 UsbUpgradeState 枚举一一对应）
// 应用模式用 0~10，字库模式用 11~21（仅"缺文件/缺sha"文案不同）；显示时按模式 +11 偏移
// 内层：真正的字符串列表
const uint8_t * usbUpgradeStateListInner[] = {
    // ---- 应用模式（固件） ----
    (const uint8_t *)"就绪",
    (const uint8_t *)"U盘未挂载",
    (const uint8_t *)"缺AuthApp.bin",
    (const uint8_t *)"缺GD32F470.bin",
    (const uint8_t *)"大小不符",
    (const uint8_t *)"升级中",
    (const uint8_t *)"校验中",
    (const uint8_t *)"成功",
    (const uint8_t *)"失败",
    (const uint8_t *)"打开失败",
    (const uint8_t *)"字库成功",   // 仅字库模式出现
    // ---- 字库模式（FONT） ----
    (const uint8_t *)"就绪",
    (const uint8_t *)"U盘未挂载",
    (const uint8_t *)"缺AuthFont.bin",
    (const uint8_t *)"缺font.bin",
    (const uint8_t *)"大小不符",
    (const uint8_t *)"升级中",
    (const uint8_t *)"校验中",
    (const uint8_t *)"成功",
    (const uint8_t *)"失败",
    (const uint8_t *)"打开失败",
    (const uint8_t *)"字库成功",
    NULL
};
// 外层 void* 包装：框架按 void*[] 解引用（先取 [0] 得内层列表，再按值索引）。
// 与 PeakImportStateList / ParafatImportActList 完全一致，否则会把字符串指针当列表指针
// 二次解引用导致一进界面 HardFault（"少了一层"）。
void * usbUpgradeStateList[] = { usbUpgradeStateListInner };

const uint8_t * usbUpgradeTypeListInner[] = {
    (const uint8_t *)"应用",
    (const uint8_t *)"字库",
    NULL
};
void * usbUpgradeTypeList[] = { usbUpgradeTypeListInner };

const uint8_t * usbUpgradeActListInner[] = {
    (const uint8_t *)"升级",
    NULL
};
void * usbUpgradeActList[] = { usbUpgradeActListInner };

const uint8_t * connetStatusList[]={(const uint8_t *)"未连接",(const uint8_t *)"已连接",NULL};


extern u8 TCPNetstatus;
extern u8 MQTTNetstatus;	//MQTT服务器连接状态  0:未连接   1：已连接
extern u8 HTTPNetstatus;	//HTTP服务器连接状态  0:未连接   1：已连接
extern u8 RSSI;//接收信号强度
extern u8 CheckRSSIFlag;	//查询网络质量


uint8_t item4GMenu(Display *_display)//
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,20);
	 CheckRSSIFlag = 1;

	  p4GModeMenu = DISPLAY_ITEM_BUFF;
	  DISPLAY_ITEM(p4GModeMenu, (uint8_t *)"MQTT状态   %l",  ConnetStatusList, &MQTTNetstatus, NONE_DO);
	  DISPLAY_ITEM(NULL,        (uint8_t *)"HTTP状态   %l",  ConnetStatusList, &HTTPNetstatus, NONE_DO);
    DISPLAY_ITEM(NULL,        (uint8_t *)"TCP状态    %l",  ConnetStatusList, &TCPNetstatus, NONE_DO);
		DISPLAY_ITEM(NULL,        (uint8_t *)"信号强度    %D",   &RSSI,  NULL, NONE_DO);
		DISPLAY_ITEM(NULL,        (uint8_t *)"IMEI:%l",          IMEICode, ADDR8( DISPLAY_BUFF(4)), NONE_DO);


	  DISPLAY_ITEM_END(NULL); // 结束

	  return 0;
}


////////////////////////////////////////////////////////4G参数设置菜单/////////////////////////////////////////////////////////////

// 0=HZ, 1=ZY
static const uint8_t *fourGModelListInner[] = {
    (const uint8_t *)"HZ",
    (const uint8_t *)"ZY",
    NULL
};
static void *fourGModelList[] = { fourGModelListInner };
uint8_t item4GParamSetMenu(Display *_display)
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,20);

   DISPLAY_BUFF(0) = tcpenable;
   VALU32(DISPLAY_BUFF(5)) = *(u32*)&tcpconfig;
   VALU16(DISPLAY_BUFF(2)) = tcpport;
   DISPLAY_BUFF(1) = g4GModel;

   p4GParamSetMenu = DISPLAY_ITEM_BUFF;
   DISPLAY_ITEM(p4GParamSetMenu, (uint8_t *)"TCP连接   %l",    OnOfflist,   ADDR8( DISPLAY_BUFF(0)),  MODIFI_PARA);
   DISPLAY_ITEM(NULL,             (uint8_t *)"IP: %D.%D.%D.%D", ADDR8( DISPLAY_BUFF(5)), NULL, SCREEN_TWO_BYTE|MODIFI_PARA);
   DISPLAY_ITEM(NULL,             (uint8_t *)"PORT号:   %G.0",  ADDR8( DISPLAY_BUFF(2)), NULL, SCREEN_TWO_BYTE|MODIFI_PARA);
   DISPLAY_ITEM(NULL,             (uint8_t *)"4G型号:   %l",  fourGModelList, ADDR8( DISPLAY_BUFF(1)), MODIFI_PARA);

   DISPLAY_ITEM_END(NULL);
   return 0;
}


////////////////////////////////////////////////////////本机网络 + SNMP 账户设置/////////////////////////////////////////////////////////////

// SNMP 账户名列表（外层 void* 包装，与框架的 void*[] 解引用约定一致）
const uint8_t *snmpAcctListInner[] = {
    (const uint8_t *)"admin",
    (const uint8_t *)"USER1",
    (const uint8_t *)"USER2",
    (const uint8_t *)"USER3",
    NULL
};
void *snmpAcctList[] = { snmpAcctListInner };

// 本机网络设置页：IP / 子网掩码 / 网关
// 参数：NET_LOCAL_IP(139) / NET_LOCAL_MASK(140) / NET_LOCAL_GW(141)
// 显示源用运行变量 gIP/gMask/gGW（上电已从 Flash 回读），修改后经 setPara 持久化。
uint8_t itemNetSetMenu(Display *_display)
{
    extern u8 gIP[4], gGW[4], gMask[4];   // 定义于 Drivers/BSP/NET/network.cpp

    memset(ADDR8(DISPLAY_BUFF(0)), 0, 20);
    for (uint8_t i = 0; i < 4; i++) {
        DISPLAY_BUFF(0 + i) = gIP[i];     // BUFF 0~3  本机 IP
        DISPLAY_BUFF(4 + i) = gMask[i];   // BUFF 4~7  子网掩码
        DISPLAY_BUFF(8 + i) = gGW[i];     // BUFF 8~11 默认网关
    }

    pNetSetMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pNetSetMenu, (uint8_t *)"IP   %D.%D.%D.%D", ADDR8(DISPLAY_BUFF(0)), NULL, SCREEN_TWO_BYTE | MODIFI_PARA);
    DISPLAY_ITEM(NULL,        (uint8_t *)"掩码 %D.%D.%D.%D", ADDR8(DISPLAY_BUFF(4)), NULL, SCREEN_TWO_BYTE | MODIFI_PARA);
    DISPLAY_ITEM(NULL,        (uint8_t *)"网关 %D.%D.%D.%D", ADDR8(DISPLAY_BUFF(8)), NULL, SCREEN_TWO_BYTE | MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

// SNMP 账户设置页：账户选择 + 该账户的 trap 目标 IP + 账户使能
// 参数：SNMP_TRAP_IP1..4(142~145) / SNMP_USER_EN(146，4 账户使能打包 4×1B)
//       账户 admin/USER1/USER2/USER3 依次对应 idx 0~3 与 position 0~3(Byte3~Byte0)
uint8_t g_snmp_acct_sel = 0;   // 当前编辑的账户索引 0~3（切换后显示/保存的都是该账户）

uint8_t itemSnmpAcctMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 20);
    if (g_snmp_acct_sel > 3) g_snmp_acct_sel = 0;
    DISPLAY_BUFF(0) = g_snmp_acct_sel;          // BUFF 0    账户下拉索引

    uint8_t aip[4] = {0, 0, 0, 0};
    uint8_t aen = 1;
    SnmpGetAcctConfig(g_snmp_acct_sel, aip, &aen);
    for (uint8_t i = 0; i < 4; i++) DISPLAY_BUFF(1 + i) = aip[i];  // BUFF 1~4 该账户 trap 目标 IP
    DISPLAY_BUFF(5) = aen;                                        // BUFF 5   该账户使能

    pSnmpAcctMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pSnmpAcctMenu, (uint8_t *)"SNMP账户   %l",          (void *)snmpAcctList, ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,          (uint8_t *)"IP %D.%D.%D.%D", ADDR8(DISPLAY_BUFF(1)), NULL, SCREEN_TWO_BYTE | MODIFI_PARA);
    DISPLAY_ITEM(NULL,          (uint8_t *)"账户使能   %l",          (void *)OnOfflist,    ADDR8(DISPLAY_BUFF(5)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,          (uint8_t *)"修改密码",               NULL,(uint8_t *)(&pSnmpPwdMenu), NEXT_SCREEN);   /* N15 */
    DISPLAY_ITEM_END(NULL);
    return 0;
}

/* ==================== N15：SNMP 账户密码页（12 位逐位输入）====================
   只针对"上一页选中的账户"（g_snmp_acct_sel），本页不再选账户（省一行）。
   ---------------------------------------------------------------------------
   完全采用框架的"一行多参数"原生能力（照 MenuItemCore.cpp 的 "%l%l%l" 范式），
   不再自造"位/字符/提交"三行（那样既绕、又踩了两层嵌套的坑）：
     - 一行 12 个 %l  ==> st_locateCount = 12（display.cpp:1166 按行统计占位符数）
     - MODIFI_PARA     ==> 非编辑态按 Enter **一步**进编辑态
                           （display.cpp:2083 `== MODIFI_PARA` ==> m_EnterStatus = 3）
     - 编辑态 UP/DOWN  ==> 改 st_pListPara[st_locate-1]（= 该位的字符下标）
                           （display.cpp:1560 / 1982）
     - 编辑态 Enter    ==> st_keyEnter++ ==> 等于 1 时 st_locate++（**右移一位**）
                           越过第 12 位 ==> m_EnterStatus=0 + genterflag=1
                           （= **末位 Enter = 提交** 信号，display.cpp:2102）
     - 编辑态 Esc      ==> st_keyEnter-- 下溢 ==> st_locate--（**左移一位**）
                           在第 1 位再按 ==> 退出编辑态（display.cpp:2228）
     - 当前位自动闪烁  ==> setFlashMod(st_locate)（display.cpp:670）==> 天然指示"在改哪一位"
   ---------------------------------------------------------------------------
   显示规则：
     - 正在编辑的那一位 ==> 显示"它当前的字符"（看清在改什么）
     - 其余 11 位        ==> 显示 "*"（防旁窥）
     - 不在编辑态        ==> 12 位全部显示 "*"
   实现要点：每帧只维护两个 static 表（地址固定，框架会长期持有这两个指针）：
     s_pwdGroups[]  ==> st_plink     ：12 个"组"，框架每个 %l 前进一组（display.cpp:701）
     s_pwdSel[]     ==> st_pListPara ：12 位各自的选中索引（display.cpp:644）
   ---------------------------------------------------------------------------
   两道闸门（提交状态机在 MenuActive.cpp 的 SetSnmpPwdActive()）：
     ① 输两遍（一致才落盘 ==> 防手误 ==> 防账户锁死）
     ② 任一位仍为 "*"（空位）==> 拒绝提交
     落盘后提示"请同步修改 NMS 凭证" */
/* 视图数据（字符表 / 12 个组 / 12 个索引）全部搬到了 MenuActive.cpp
   ==> 因为"索引同步"必须**每帧**做（那里由 SetSnmpPwdActive 每帧调用），
       而本函数按框架惯例**只在进入页面时**调用一次。
   本函数只负责：调用一次幂等初始化 + 把两个指针交给 Item（st_plink / st_pListPara）*/

/* 密码页第 2 行提示文字 ?? 必须放在**本文件（GBK 编码）**里：
   MenuActive.cpp 是 UTF-8 ? 中文**字符串字面量**在那边会被 ARMCC 按 GBK 误读 ?
   "missing closing quote" ?（把引号当成字符串的一部分吃掉了）。
   返回值是静态常量串 ?；MenuActive.cpp 每帧拷进 g_snmp_pwd_hint ? */
const char *snmpPwdHintText(uint8_t stage, uint8_t mismatch, uint8_t blankErr)
{
    if (stage == 2U) return "修改完成!同步改NMS";
    if (mismatch)    return "不匹配!请重新输入";
    if (stage == 1U) return "第二轮输入";
    if (blankErr)    return "有空位!请补齐12位";
    return "第一轮输入";
}

uint8_t itemSnmpPwdMenu(Display *_display)
{
    /* 幂等初始化（字符表 + 12 个组 + 12 个索引）—— 本函数与 SetSnmpPwdActive 谁先跑都安全
       ?? 索引同步 + 提示文字都在 MenuActive.cpp 的 SetSnmpPwdActive()（**每帧**调用）里做 ?
          （本函数按框架惯例只在**进入页面**时调用一次 ? 放这里的内容不会刷新 ?） */
    snmpPwdViewInit();

    pSnmpPwdMenu = DISPLAY_ITEM_BUFF;
    /* 一行 12 个 %l ==> 框架原生"UP/DOWN 改字符、ENTER 右移、ESC 左移"
       ? 第 2 行提示用 g_snmp_pwd_hint：Item 里存的是它的**地址** ?
          MenuActive.cpp 每帧刷它的内容 ? 提示实时更新 ?（NONE_DO = 进入该行不响应 Enter）*/
    DISPLAY_ITEM(pSnmpPwdMenu, (uint8_t *)"PW:%l%l%l%l%l%l%l%l%l%l%l%l",
                 snmpPwdGroupsGet(), g_snmp_pwd_sel, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)g_snmp_pwd_hint, NULL, NULL, NONE_DO);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

/* ==================== SNMP 设置主页（协议版本 + 子菜单入口）====================
   菜单位置：「系统配置 → SNMP设置」。
     ① 协议版本下拉：v3 = 仅 v3（enable_v1v2c=0）；v1/v2c = 同时启用 v1/v2c 兼容通道
        （v3 主通道恒开，use_v3 不在此处关闭）；确认即写 SNMP_V1V2C_EN(172) 并记操作日志
     ② v3帐户设置 → pSnmpAcctMenu（沿用现有账户页）
     ③ v1/v2c帐户设置 → pSnmpCommMenu（N16 团体字，明文单次输入） */

const uint8_t *snmpProtoInner[] = {
    (const uint8_t *)"v3",
    (const uint8_t *)"v1/v2c",
    NULL
};
void *snmpProtoList[] = { snmpProtoInner };

uint8_t itemSnmpSetMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 20);

    uint8_t en = 0;
    SnmpGetCommConfig(NULL, NULL, &en);
    DISPLAY_BUFF(0) = en;                    // BUFF 0  协议版本：0=v3 1=v1/v2c

    pSnmpSetMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pSnmpSetMenu, (uint8_t *)"协议版本 %l", (void *)snmpProtoList, ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,          (uint8_t *)"v3帐户设置",      NULL, (uint8_t *)(&pSnmpAcctMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL,          (uint8_t *)"v1/v2c帐户设置",  NULL, (uint8_t *)(&pSnmpCommMenu), NEXT_SCREEN);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

/* ==================== N16：SNMP v1/v2c 帐户设置页（团体字）====================
   菜单位置：「系统配置 → SNMP设置 → v1/v2c帐户设置」。
   协议版本开关已上移至 SNMP设置主页。本页读/写两行同屏明文（无下拉、无 '*' 占位）：
     ① "读：" 12 位明文——UP/DOWN 改字符、ENTER 右移、末位 Enter 提交该行
     ② "写：" 12 位明文——同上
     空位 = 空格（空字符），行内首个空格 = 串尾；全空格 = 空串拒绝
   落盘走 SnmpSetCommField（RAM 即时生效），操作日志在 MenuActive.cpp 的
   SetSnmpCommActive() 里按段写（SNMP_COMM_RO0..2 / RW0..2）。 */

/* 提示文字（本文件是 GBK ? 中文串安全；MenuActive.cpp 每帧拷进 g_snmp_comm_hint）*/
const char *snmpCommHintText(uint8_t done, uint8_t sameErr, uint8_t failErr, uint8_t blankErr)
{
    if (done)     return "修改完成!立即生效";
    if (sameErr)  return "读写团体字不能相同";
    if (failErr)  return "保存失败!请重试";
    if (blankErr) return "至少1个字符";
    return "空格处Enter提交";
}

uint8_t itemSnmpCommMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 20);

    snmpCommPageLoad();      /* 每次进入页面：明文回显当前值 + 清状态（定义于 MenuActive.cpp）*/

    pSnmpCommMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pSnmpCommMenu, (uint8_t *)"团体字", NULL, NULL, NONE_DO);
    /* 读/写两行同屏明文，各 12 个 %l：UP/DOWN 改字符、ENTER 右移、末位 Enter 提交该行；
       空位显示空格，行内首个空格 = 串尾 */
    DISPLAY_ITEM(NULL,          (uint8_t *)"读:%l%l%l%l%l%l%l%l%l%l%l%l",
                 snmpCommGroupsRoGet(), g_snmp_comm_sel_ro, MODIFI_PARA);
    DISPLAY_ITEM(NULL,          (uint8_t *)"写:%l%l%l%l%l%l%l%l%l%l%l%l",
                 snmpCommGroupsRwGet(), g_snmp_comm_sel_rw, MODIFI_PARA);
    DISPLAY_ITEM(NULL,          (uint8_t *)g_snmp_comm_hint, NULL, NULL, NONE_DO);
    DISPLAY_ITEM_END(NULL);
    return 0;
}


////////////////////////////////////////////////////////休眠参数设置菜单/////////////////////////////////////////////////////////////

uint8_t itemSleepSetMenu(Display *_display)
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,20);

   // 从flash读取当前休眠参数到显示缓冲区
   uint32_t val;
   if (parafat.getPara(SLEEP_EN_MIN, &val) == GET_PARA_OK)
   {
       DISPLAY_BUFF(0) = (uint8_t)((val >> 24) & 0xFF);   // Byte3: 休眠使能
       DISPLAY_BUFF(1) = (uint8_t)((val >> 16) & 0xFF);   // Byte2: 最小保留模块数
   }
   if (parafat.getPara(SLEEP_RATIO, &val) == GET_PARA_OK)
   {
       VALU16(DISPLAY_BUFF(2)) = (uint16_t)((val >> 16) & 0xFFFF);  // 高16: 休眠带载率
       VALU16(DISPLAY_BUFF(4)) = (uint16_t)(val & 0xFFFF);          // 低16: 唤醒带载率
   }
   if (parafat.getPara(SLEEP_TIME, &val) == GET_PARA_OK)
   {
       VALU16(DISPLAY_BUFF(6)) = (uint16_t)((val >> 16) & 0xFFFF);  // 高16: 轮换时间(分)
       VALU16(DISPLAY_BUFF(8)) = (uint16_t)(val & 0xFFFF);          // 低16: 放电唤醒时间(分)
   }

   pSleepSetMenu = DISPLAY_ITEM_BUFF;
   DISPLAY_ITEM(pSleepSetMenu, (uint8_t *)"休眠使能     %l",         OnOfflist,  ADDR8( DISPLAY_BUFF(0)),  MODIFI_PARA);
   DISPLAY_ITEM(NULL,           (uint8_t *)"最小保留模块  %D",       ADDR8( DISPLAY_BUFF(1)),NULL,  MODIFI_PARA);
   DISPLAY_ITEM(NULL,           (uint8_t *)"休眠带载率    %G.1%",     ADDR8( DISPLAY_BUFF(2)),NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
   DISPLAY_ITEM(NULL,           (uint8_t *)"唤醒带载率    %G.1%",     ADDR8( DISPLAY_BUFF(4)),NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
   DISPLAY_ITEM(NULL,           (uint8_t *)"轮换时间      %G.0 min", ADDR8( DISPLAY_BUFF(6)),NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
   DISPLAY_ITEM(NULL,           (uint8_t *)"放电唤醒时间  %G.0 min",  ADDR8( DISPLAY_BUFF(8)),NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
   DISPLAY_ITEM_END(NULL);
   return 0;
}




////////////////////////////////////////////////////////整流模块限流菜单/////////////////////////////////////////////////////////////

uint8_t itemModuleLimitMenu(Display *_display)
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,20);

   // 从flash读取当前参数到显示缓冲区
   uint32_t val;
   if (parafat.getPara(MODULE_C_FAC_EFF, &val) == GET_PARA_OK)
   {
       VALU16(DISPLAY_BUFF(6)) = (uint16_t)((val >> 16) & 0xFFFF);  // 高16: C相限功率
       DISPLAY_BUFF(0) = (uint8_t)((val >> 8) & 0xFF);              // Byte1: 模块负载率
       DISPLAY_BUFF(1) = (uint8_t)(val & 0xFF);                     // Byte0: 模块效率
   }
   if (parafat.getPara(MODULE_POWER_AB, &val) == GET_PARA_OK)
   {
       VALU16(DISPLAY_BUFF(2)) = (uint16_t)((val >> 16) & 0xFFFF);  // 高16: A相限功率
       VALU16(DISPLAY_BUFF(4)) = (uint16_t)(val & 0xFFFF);          // 低16: B相限功率
   }

   pModuleLimitMenu = DISPLAY_ITEM_BUFF;
   DISPLAY_ITEM(pModuleLimitMenu, (uint8_t *)"模块负载率  %D%",      ADDR8( DISPLAY_BUFF(0)),  NULL,  MODIFI_PARA);
   DISPLAY_ITEM(NULL,              (uint8_t *)"模块效率    %D%",      ADDR8( DISPLAY_BUFF(1)),  NULL,  MODIFI_PARA);
   DISPLAY_ITEM(NULL,              (uint8_t *)"A相限功率   %G.1(kW)",    ADDR8( DISPLAY_BUFF(2)),  NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
   DISPLAY_ITEM(NULL,              (uint8_t *)"B相限功率   %G.1(kW)",    ADDR8( DISPLAY_BUFF(4)),  NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
   DISPLAY_ITEM(NULL,              (uint8_t *)"C相限功率   %G.1(kW)",    ADDR8( DISPLAY_BUFF(6)),  NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
   DISPLAY_ITEM_END(NULL);
   return 0;
}





////////////////////////////////////////////////////////错峰用电主菜单/////////////////////////////////////////////////////////////

uint8_t itemPeakShavingMenu(Display *_display)
{
   extern volatile uint8_t g_peak_bin_present;
   extern volatile uint8_t g_usb_export_type;
   memset( ADDR8( DISPLAY_BUFF(0)),0,20);


   pPeakShavingMenu = DISPLAY_ITEM_BUFF;
   DISPLAY_ITEM(pPeakShavingMenu, (uint8_t *)"错峰使能     %l",   OnOfflist,        ADDR8( DISPLAY_BUFF(0)),  MODIFI_PARA);
   DISPLAY_ITEM(NULL,             (uint8_t *)"安全放电SOC   %D%",  ADDR8( DISPLAY_BUFF(1)), NULL,                MODIFI_PARA);
   DISPLAY_ITEM(NULL,             (uint8_t *)"安全放电电压  %G.2V", ADDR8( DISPLAY_BUFF(2)), NULL,              SCREEN_TWO_BYTE|MODIFI_PARA);
   DISPLAY_ITEM(NULL,             (uint8_t *)"尖峰电价      %G.1分", ADDR8( DISPLAY_BUFF(4)), NULL,             SCREEN_TWO_BYTE|MODIFI_PARA);
   DISPLAY_ITEM(NULL,             (uint8_t *)"高峰电价      %G.1分", ADDR8( DISPLAY_BUFF(6)), NULL,             SCREEN_TWO_BYTE|MODIFI_PARA);
   DISPLAY_ITEM(NULL,             (uint8_t *)"平段电价      %G.1分", ADDR8( DISPLAY_BUFF(8)), NULL,             SCREEN_TWO_BYTE|MODIFI_PARA);
   DISPLAY_ITEM(NULL,             (uint8_t *)"低谷电价      %G.1分", ADDR8( DISPLAY_BUFF(10)), NULL,            SCREEN_TWO_BYTE|MODIFI_PARA);
   DISPLAY_ITEM(NULL,             (uint8_t *)"当前编辑表    %l",   PeakSchedList,   ADDR8( DISPLAY_BUFF(12)), MODIFI_PARA);
   DISPLAY_ITEM(NULL,             (uint8_t *)"时段表编辑",          NULL, (uint8_t *)(&pPeakSlotMenu),  NEXT_SCREEN);
   DISPLAY_ITEM(NULL,             (uint8_t *)"日期段设置",          NULL, (uint8_t *)(&pPeakDateMenu),  NEXT_SCREEN);
   DISPLAY_ITEM(NULL,             (uint8_t *)"统计信息",            NULL, (uint8_t *)(&pPeakStatsMenu), NEXT_SCREEN);

   DISPLAY_ITEM_END(NULL);
   return 0;
}


////////////////////////////////////////////////////错峰时段表编辑菜单/////////////////////////////////////////////////////////////

uint8_t itemPeakSlotMenu(Display *_display)
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,8);

   uint8_t sched = gPeakShaving.GetActiveSched();
   uint8_t hour  = gPeakShaving.GetEditHour();
   uint8_t q     = gPeakShaving.GetEditQuarter();
   DISPLAY_BUFF(0) = sched;
   DISPLAY_BUFF(1) = hour;
   DISPLAY_BUFF(2) = q;
   uint8_t sub, act;
   gPeakShaving.GetSlot(sched, hour, q, &sub, &act);
   DISPLAY_BUFF(3) = sub;
   DISPLAY_BUFF(4) = act;

   pPeakSlotMenu = DISPLAY_ITEM_BUFF;
   DISPLAY_ITEM(pPeakSlotMenu, (uint8_t *)"编辑表     %l",  PeakSchedList,    ADDR8( DISPLAY_BUFF(0)), MODIFI_PARA);
   DISPLAY_ITEM(NULL,          (uint8_t *)"小时       %O",  ADDR8( DISPLAY_BUFF(1)), NULL,            MODIFI_PARA);
   DISPLAY_ITEM(NULL,          (uint8_t *)"时段       %l",  PeakQuarterList,  ADDR8( DISPLAY_BUFF(2)), MODIFI_PARA);
   DISPLAY_ITEM(NULL,          (uint8_t *)"子状态     %l",  PeakSlotStateList, ADDR8( DISPLAY_BUFF(3)), MODIFI_PARA);
   DISPLAY_ITEM(NULL,          (uint8_t *)"动作       %l",  PeakActionList,    ADDR8( DISPLAY_BUFF(4)), MODIFI_PARA);
   DISPLAY_ITEM_END(NULL);
   return 0;
}


////////////////////////////////////////////////////错峰统计信息菜单（只读）/////////////////////////////////////////////////////////////

uint8_t itemPeakStatsMenu(Display *_display)
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,20);

   PeakShavingStats_T st;
   gPeakShaving.GetStats(&st);
   VALU16(DISPLAY_BUFF(0))  = (uint16_t)(st.peak_kWh     * 10.0f + 0.5f);
   VALU16(DISPLAY_BUFF(2))  = (uint16_t)(st.high_kWh     * 10.0f + 0.5f);
   VALU16(DISPLAY_BUFF(4))  = (uint16_t)(st.flat_kWh     * 10.0f + 0.5f);
   VALU16(DISPLAY_BUFF(6))  = (uint16_t)(st.valley_kWh   * 10.0f + 0.5f);
   VALU16(DISPLAY_BUFF(8))  = (uint16_t)(st.charge_kWh   * 10.0f + 0.5f);
   VALU16(DISPLAY_BUFF(10)) = (uint16_t)(st.discharge_kWh* 10.0f + 0.5f);
   VALU16(DISPLAY_BUFF(12)) = (uint16_t)(st.totalCost    * 10.0f + 0.5f);

   pPeakStatsMenu = DISPLAY_ITEM_BUFF;
   DISPLAY_ITEM(pPeakStatsMenu, (uint8_t *)"尖峰停留h   %G.1", ADDR8( DISPLAY_BUFF(0)),  NULL, SCREEN_TWO_BYTE);
   DISPLAY_ITEM(NULL,           (uint8_t *)"高峰停留h   %G.1", ADDR8( DISPLAY_BUFF(2)),  NULL, SCREEN_TWO_BYTE);
   DISPLAY_ITEM(NULL,           (uint8_t *)"平段停留h   %G.1", ADDR8( DISPLAY_BUFF(4)),  NULL, SCREEN_TWO_BYTE);
   DISPLAY_ITEM(NULL,           (uint8_t *)"低谷停留h   %G.1", ADDR8( DISPLAY_BUFF(6)),  NULL, SCREEN_TWO_BYTE);
   DISPLAY_ITEM(NULL,           (uint8_t *)"充电h       %G.1", ADDR8( DISPLAY_BUFF(8)),  NULL, SCREEN_TWO_BYTE);
   DISPLAY_ITEM(NULL,           (uint8_t *)"放电h       %G.1", ADDR8( DISPLAY_BUFF(10)), NULL, SCREEN_TWO_BYTE);
   DISPLAY_ITEM(NULL,           (uint8_t *)"总费用元     %G.1", ADDR8( DISPLAY_BUFF(12)), NULL, SCREEN_TWO_BYTE);
   DISPLAY_ITEM_END(NULL);
   return 0;
}


////////////////////////////////////////////////////错峰日期段设置菜单/////////////////////////////////////////////////////////////

uint8_t itemPeakDateMenu(Display *_display)
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,10);

   uint8_t s = gPeakShaving.GetActiveSched();
   uint16_t st, en;
   gPeakShaving.GetDate(s, &st, &en);
   DISPLAY_BUFF(0) = s;
   DISPLAY_BUFF(1) = (uint8_t)(st >> 8);
   DISPLAY_BUFF(2) = (uint8_t)(st & 0xFF);
   DISPLAY_BUFF(3) = (uint8_t)(en >> 8);
   DISPLAY_BUFF(4) = (uint8_t)(en & 0xFF);

   pPeakDateMenu = DISPLAY_ITEM_BUFF;
   DISPLAY_ITEM(pPeakDateMenu, (uint8_t *)"表         %l", PeakSchedList,    ADDR8( DISPLAY_BUFF(0)), MODIFI_PARA);
   DISPLAY_ITEM(NULL,          (uint8_t *)"起始月日   %D.%D", ADDR8( DISPLAY_BUFF(1)), NULL,          MODIFI_PARA);
   DISPLAY_ITEM(NULL,          (uint8_t *)"结束月日   %D.%D", ADDR8( DISPLAY_BUFF(3)), NULL,          MODIFI_PARA);
   DISPLAY_ITEM_END(NULL);
   return 0;
}


////////////////////////////////////////////////////错峰时段表导入菜单（需密码+U盘peak.bin）/////////////////////////////////////////////////////////////

uint8_t itemPeakImportMenu(Display *_display)
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,12);

   PeakFlashImport::Reset(IMPORT_TYPE_PEAK);     // 进入页面时复位状态机到就绪

   pPeakImportMenu = DISPLAY_ITEM_BUFF;
   DISPLAY_ITEM(pPeakImportMenu, (uint8_t *)"状态: %l",      (void *)PeakImportStateList, ADDR8( DISPLAY_BUFF(0)), NONE_DO);
   DISPLAY_ITEM(NULL,            (uint8_t *)"进度: %d%",    ADDR8( DISPLAY_BUFF(1)), NULL,                          NONE_DO);
   DISPLAY_ITEM(NULL,            (uint8_t *)"有效: %d 条",  ADDR8( DISPLAY_BUFF(3)), NULL,                          NONE_DO);
   DISPLAY_ITEM(NULL,            (uint8_t *)"导入",          (void *)PeakImportActList,  ADDR8( DISPLAY_BUFF(5)), MODIFI_PARA);
   DISPLAY_ITEM_END(NULL);
   return 0;
}

////////////////////////////////////////////////////Parafat参数U盘导入菜单/////////////////////////////////////////////////////////////

const uint8_t * parafatImportActList[] = { (const uint8_t *)"导入", NULL };

uint8_t itemParafatImportMenu(Display *_display)
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,12);

   PeakFlashImport::Reset(IMPORT_TYPE_PARAFAT);     // 进入页面时复位状态机到就绪

   pParafatImportMenu = DISPLAY_ITEM_BUFF;
   // BUFF(0)=状态(%l), BUFF(1-2)=进度(%d), BUFF(3-4)=有效(%d), BUFF(5)=导入
   DISPLAY_ITEM(pParafatImportMenu, (uint8_t *)"状态: %l",   (void *)PeakImportStateList, ADDR8( DISPLAY_BUFF(0)), NONE_DO);
   DISPLAY_ITEM(NULL,               (uint8_t *)"进度: %d%",  ADDR8( DISPLAY_BUFF(1)), NULL,                          NONE_DO);
   DISPLAY_ITEM(NULL,               (uint8_t *)"有效: %d 条",ADDR8( DISPLAY_BUFF(3)), NULL,                          NONE_DO);
   DISPLAY_ITEM(NULL,               (uint8_t *)"导入",        (void *)ParafatImportActList,  ADDR8( DISPLAY_BUFF(5)), MODIFI_PARA);
   DISPLAY_ITEM_END(NULL);
   return 0;
}

////////////////////////////////////////////////////配电单元参数U盘导入菜单/////////////////////////////////////////////////////////////

uint8_t itemPduImportMenu(Display *_display)
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,12);

   PeakFlashImport::Reset(IMPORT_TYPE_PDU);     // 进入页面时复位状态机到就绪

   pPduImportMenu = DISPLAY_ITEM_BUFF;
   // BUFF(0)=状态(%l), BUFF(1-2)=进度(%d), BUFF(3-4)=有效(%d), BUFF(5)=导入
   DISPLAY_ITEM(pPduImportMenu,     (uint8_t *)"状态: %l",    (void *)PeakImportStateList, ADDR8( DISPLAY_BUFF(0)), NONE_DO);
   DISPLAY_ITEM(NULL,               (uint8_t *)"进度: %d%",   ADDR8( DISPLAY_BUFF(1)), NULL,                          NONE_DO);
   DISPLAY_ITEM(NULL,               (uint8_t *)"有效: %d 条", ADDR8( DISPLAY_BUFF(3)), NULL,                          NONE_DO);
   DISPLAY_ITEM(NULL,               (uint8_t *)"导入",        (void *)ParafatImportActList,  ADDR8( DISPLAY_BUFF(5)), MODIFI_PARA);
   DISPLAY_ITEM_END(NULL);
   return 0;
}

/////////////////////////////////////////////////////U盘升级菜单/////////////////////////////////////////////////////////////

extern volatile uint8_t g_restore_default_state;   // 定义于 MenuActive.cpp

// 状态文字（选完"是"擦除完成后回显）
const uint8_t *restoreDefaultStateListInner[] = {
    (const uint8_t *)"就绪",
    (const uint8_t *)"已擦除,请重启",
    (const uint8_t *)"擦除失败",
    (const uint8_t *)"需管理员权限",
    NULL
};
// 外层 void* 包装：框架按 void*[] 解引用（先取 [0] 得内层列表，再按值索引）。
// 与 PeakImportStateList / ParafatImportActList 完全一致，否则会把字符串指针当列表指针
// 二次解引用导致一进界面 HardFault（"少了一层"）。
void *restoreDefaultStateList[] = { restoreDefaultStateListInner };

// 恢复出厂设置确认页：沿用"记录清除"的 是/否 确认模式（默认"否"），避免误触即擦
uint8_t itemRestoreDefaultMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(1)), 0, 1);      // 默认"否"
    DISPLAY_BUFF(0) = g_restore_default_state;

    pRestoreDefaultMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pRestoreDefaultMenu, (uint8_t *)"擦除3个参数区: %l", (void *)yesNoListWrap, ADDR8(DISPLAY_BUFF(1)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,                (uint8_t *)"状态: %l",          (void *)restoreDefaultStateList, ADDR8(DISPLAY_BUFF(0)), NONE_DO);
    DISPLAY_ITEM_END(NULL);
    return 0;
}


uint8_t itemUsbUpgradeMenu(Display *_display)
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,12);

   UsbUpgrade::Reset();     // 进入页面时复位状态机到就绪

   pUsbUpgradeMenu = DISPLAY_ITEM_BUFF;
   // 第0行=类型选择(应用/字库, BUFF(5)=0/1，仅选择)；BUFF(0)=状态；BUFF(1-2)=进度；第3行=升级按钮(BUFF(4))
   DISPLAY_ITEM(pUsbUpgradeMenu, (uint8_t *)"类型: %l", (void *)usbUpgradeTypeList,  ADDR8( DISPLAY_BUFF(5)), MODIFI_PARA);
   DISPLAY_ITEM(NULL,            (uint8_t *)"状态: %l", (void *)usbUpgradeStateList, ADDR8( DISPLAY_BUFF(0)), NONE_DO);
   DISPLAY_ITEM(NULL,            (uint8_t *)"进度: %d%", ADDR8( DISPLAY_BUFF(1)), NULL,                          NONE_DO);
   DISPLAY_ITEM(NULL,            (uint8_t *)"%l",        (void *)usbUpgradeActList,    ADDR8( DISPLAY_BUFF(4)), MODIFI_PARA);
   DISPLAY_ITEM_END(NULL);
   return 0;
}

/////////////////////////////////////////////////////////   校准界面    //////////////////////////////////////////////

const uint8_t *caliblist[] ={(const uint8_t *)"电流1A", (const uint8_t *)"电流2A", (const uint8_t *)"电压",NULL};


uint8_t itemUsbOpMenu(Display *_display)
{
    pUsbOpMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pUsbOpMenu, (uint8_t *)"导出",       NULL, (uint8_t *)(&pUsbExportMenu),         NEXT_SCREEN);
    DISPLAY_ITEM(NULL,        (uint8_t *)"导入/升级", NULL, (uint8_t *)(&pUsbImportUpgradeMenu),  NEXT_SCREEN);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

uint8_t itemUsbImportUpgradeMenu(Display *_display)
{
    pUsbImportUpgradeMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pUsbImportUpgradeMenu, (uint8_t *)"错峰参数导入",    NULL, (uint8_t *)(&pPeakImportMenu),    NEXT_SCREEN);
    DISPLAY_ITEM(NULL,               (uint8_t *)"Parafat参数导入", NULL, (uint8_t *)(&pParafatImportMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL,               (uint8_t *)"配电单元参数导入", NULL, (uint8_t *)(&pPduImportMenu),   NEXT_SCREEN);
    DISPLAY_ITEM(NULL,               (uint8_t *)"U盘升级",          NULL, (uint8_t *)(&pUsbUpgradeMenu),     NEXT_SCREEN);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

uint8_t itemCalibrationMenu(Display *_display)
{
	memset( ADDR8(DISPLAY_BUFF(0) ),0,8);

	pCalibrationMenu = DISPLAY_ITEM_BUFF;
	 DISPLAY_ITEM(pCalibrationMenu, (uint8_t *)"校准 %l", CalibList,              ADDR8( DISPLAY_BUFF(0)),MODIFI_PARA);
	 DISPLAY_ITEM(NULL, (uint8_t *)"低点:   %F.2",       ADDR8( DISPLAY_BUFF(2)), NULL, SCREEN_TWO_BYTE|MODIFI_PARA); // pSetPara
	 DISPLAY_ITEM(NULL, (uint8_t *)"高点:   %F.2",       ADDR8( DISPLAY_BUFF(4)), NULL, SCREEN_TWO_BYTE|MODIFI_PARA);
	 DISPLAY_ITEM(NULL, (uint8_t *)"校准值: %F.2",       ADDR8( DISPLAY_BUFF(6)), NULL, SCREEN_TWO_BYTE);
	 DISPLAY_ITEM(NULL, (uint8_t *)"%l",                 OrdList,                 ADDR8( DISPLAY_BUFF(1)),MODIFI_PARA);
	 DISPLAY_ITEM_END(NULL); // 结束
	return 0;
}


// ==================== 新校准菜单（硬件置零 + 单点增益） ====================

// 6项映射：0=1-A电流 1=1-B电流 2=1-电压 3=2-A电流 4=2-B电流 5=2-电压
const uint8_t *newCalibList[] = {

    (const uint8_t *)"1-电流A",
    (const uint8_t *)"1-电流B",
    (const uint8_t *)"1-电压",
    (const uint8_t *)"2-电流A",
    (const uint8_t *)"2-电流B",
    (const uint8_t *)"2-电压",
    NULL
};

const uint8_t *calibZeroStateList[] = {(const uint8_t *)"开启", (const uint8_t *)"校准中", (const uint8_t *)"关闭", NULL};


uint8_t itemNewCalibMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 20);

    pNewCalibMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_BUFF(4) = 2;  // 置零行默认"关闭"(列表: 开启=0 校准中=1 关闭=2)
    DISPLAY_ITEM(pNewCalibMenu, (uint8_t *)"通道: %l",  NewCalibList, ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"当前值: %F.2",       ADDR8(DISPLAY_BUFF(2)), NULL, SCREEN_TWO_BYTE);
    DISPLAY_ITEM(NULL, (uint8_t *)"置零: %l",           CalibZeroStateList,   ADDR8(DISPLAY_BUFF(4)), MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"校准值: %F.2",       ADDR8(DISPLAY_BUFF(6)), NULL, SCREEN_TWO_BYTE|MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"零点偏差: %F.0",      ADDR8(DISPLAY_BUFF(8)), NULL, SCREEN_FOUR_BYTE|MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}


//////////////////////////////////////////////////测试//////////////////////////////////////////////////////////////



const uint8_t * batttypelist[]={(const uint8_t *)"锂电",(const uint8_t *)"铅酸",NULL};



uint8_t itemRtAlarmMenu(Display *_display)//实时告警
{
	 memset( ADDR8( DISPLAY_BUFF(0)),0,20);

	  pRtAlarmMenu = DISPLAY_ITEM_BUFF;

	  DISPLAY_ITEM(pRtAlarmMenu, (uint8_t *)"一般告警",  NULL,(uint8_t *)(&pPrio1AlarmMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL,				 (uint8_t *)"次要告警",  NULL,(uint8_t *)(&pPrio2AlarmMenu), NEXT_SCREEN);
	  DISPLAY_ITEM(NULL, 				 (uint8_t *)"重要告警",  NULL,(uint8_t *)(&pPrio3AlarmMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL, 				 (uint8_t *)"告警等级设置",NULL,(uint8_t *)(&pSetPrioAlarmMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL, 				 (uint8_t *)"告警阀值设置",NULL,(uint8_t *)(&pSetAlarmThdMenu), NEXT_SCREEN);
	  DISPLAY_ITEM(NULL, 				 (uint8_t *)"DI告警值设置",NULL,(uint8_t *)(&pSetDiAlarmMenu), NEXT_SCREEN);
	  DISPLAY_ITEM_END(NULL); // 结束
	   return 0;
}





//-----------------------------------------------------------------------------------------------------------------------





uint8_t itemSetPrioAlarmMenu(Display *_display) //设置告警等级
{
	 memset( ADDR8( DISPLAY_BUFF(0)),0,20);

	  pSetPrioAlarmMenu = DISPLAY_ITEM_BUFF;

	  DISPLAY_ITEM(pSetPrioAlarmMenu, (uint8_t *)"交流告警",  NULL,(uint8_t *)(&pSetPrioACAlarmMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL,				      (uint8_t *)"直流告警",  NULL,(uint8_t *)(&pSetPrioDCAlarmMenu), NEXT_SCREEN);
 	  DISPLAY_ITEM(NULL,				      (uint8_t *)"电池告警",  NULL,(uint8_t *)(&pSetPrioBatAlarmMenu), NEXT_SCREEN);
	  DISPLAY_ITEM(NULL, 				      (uint8_t *)"模块告警",  NULL,(uint8_t *)(&pSetPrioModuleAlarmMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL, 				      (uint8_t *)"监控告警",  NULL,(uint8_t *)(&pSetPrioMonitorAlarmMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL, 				      (uint8_t *)"智能开关告警",  NULL,(uint8_t *)(&pSetPrioSwitchAlarmMenu), NEXT_SCREEN);
	  DISPLAY_ITEM_END(NULL); // 结束
	   return 0;

}




const uint8_t * prioAlarmList[] = {(const uint8_t *)"禁用告警",(const uint8_t *)"一般告警",(const uint8_t *)"次要告警",(const uint8_t *)"重要告警",NULL};


const uint8_t * acAlarmList[]={(const uint8_t *)"无",(const uint8_t *)"电压",(const uint8_t *)"输入电流",(const uint8_t *)"频率",
                               (const uint8_t *)"防雷",(const uint8_t *)"交流开关",(const uint8_t *)"停电",NULL};
//void *AcAlarmList[]={acAlarmList};



const uint8_t * dcAlarmList[]={(const uint8_t *)"无",(const uint8_t *)"电压",(const uint8_t *)"输出电流",
                               (const uint8_t *)"负载熔丝",(const uint8_t *)"一次下电",NULL};
//void *DcAlarmList[]={dcAlarmList};



const uint8_t * batAlarmList[]={(const uint8_t *)"无",(const uint8_t *)"电压",(const uint8_t *)"电芯温度",(const uint8_t *)"环境温度",
                               (const uint8_t *)"充放电压差",(const uint8_t *)"充电电流",(const uint8_t *)"熔丝",(const uint8_t *)"放电",
                               (const uint8_t *)"二次下电",(const uint8_t *)"故障",NULL};
//void *BatAlarmList[]={batAlarmList};


const uint8_t * moduleAlarmList[]={(const uint8_t *)"无",(const uint8_t *)"整流",(const uint8_t *)"光伏",(const uint8_t *)"DC/DC",
                                    NULL};

const uint8_t MODULE_TYPE_RECTIFIER[] = "整流";
const uint8_t MODULE_TYPE_PV[]        = "光伏";
const uint8_t MODULE_TYPE_UNKNOWN[]   = "未知";


const uint8_t * monitorAlarmList[]={(const uint8_t *)"无",(const uint8_t *)"门禁",(const uint8_t *)"水浸",(const uint8_t *)"烟雾",
                                    (const uint8_t *)"防雷",(const uint8_t *)"风扇",(const uint8_t *)"空调",(const uint8_t *)"油机",
                                    (const uint8_t *)"负载熔丝",(const uint8_t *)"电池熔丝",(const uint8_t *)"环境温度",(const uint8_t *)"环境湿度",NULL};



const uint8_t * switchAlarmList[]={(const uint8_t *)"无",(const uint8_t *)"电压",(const uint8_t *)"电流",(const uint8_t *)"下电",
                               (const uint8_t *)"熔丝",(const uint8_t *)"故障",(const uint8_t *)"反接",(const uint8_t *)"温度",NULL};
//void *SwitchAlarmList[]={switchAlarmList};


const uint8_t * alarmBehaviorList[] = {(const uint8_t *)" ",(const uint8_t *)"过低",(const uint8_t *)"过高",(const uint8_t *)"异常",(const uint8_t *)"断开"
	                                     ,(const uint8_t *)"下电",(const uint8_t *)"故障",(const uint8_t *)"通信断",(const uint8_t *)"到期",(const uint8_t *)"恢复",(const uint8_t *)"低压",(const uint8_t *)"停电",NULL};

const uint8_t *branchList[] = {(const uint8_t *)" ",(const uint8_t *)"相",(const uint8_t *)"分路",(const uint8_t *)"分路",
                               (const uint8_t *)"模块",(const uint8_t *)"DI",(const uint8_t *)"智能开关",NULL};

const uint8_t *dataTimeList[] =  {(const uint8_t *)"年",(const uint8_t *)"月",(const uint8_t *)"日",(const uint8_t *)"时",(const uint8_t *)"分",(const uint8_t *)"秒",NULL};

static void InitRuleIndexLists(void) {
    static bool inited = false;
    if (inited) return;
    for (uint8_t i = 0; i < 32; i++) {
        snprintf(gRecNameBuf[i], sizeof(gRecNameBuf[i]), "整流模块%d", i + 1);
        RecIndexList[i] = (const uint8_t *)gRecNameBuf[i];
        snprintf(gPvNameBuf[i], sizeof(gPvNameBuf[i]), "光伏模块%d", i + 1);
        PvIndexList[i] = (const uint8_t *)gPvNameBuf[i];
    }
    RecIndexList[32] = NULL;
    PvIndexList[32]  = NULL;
    inited = true;
}

static uint8_t RuleIndexCountOf(uint8_t node) {
    switch (node) {
        case 0: return 9;  case 1: return 11; case 2: return 10;
        case 3: return 5;  case 4: return 32; case 5: return 32;
        default: return 9;
    }
}

void FillRuleIndexList(uint8_t node) {
    InitRuleIndexLists();
    uint8_t n = RuleIndexCountOf(node);
    const uint8_t **src = NULL;
    if (node == 0)      src = acIndexList;
    else if (node == 1) src = baseIndexList;
    else if (node == 2) {
        for (uint8_t i = 0; i < 10; i++) {
            uint8_t t = (DiSecondType[i] < 12) ? DiSecondType[i] : 0;
            snprintf(gDiIdxBuf[i], sizeof(gDiIdxBuf[i]), "DI%d(%s)", i + 1, (const char *)monitorAlarmList[t]);
            DiIndexList[i] = (const uint8_t *)gDiIdxBuf[i];
        }
        DiIndexList[10] = NULL;
        src = DiIndexList;
        n = 10;
    }
    else if (node == 3) src = doIndexList;
    else if (node == 4) src = RecIndexList;
    else if (node == 5) src = PvIndexList;
    for (uint8_t i = 0; i < n; i++) gRuleIndexList[i] = src[i];
    gRuleIndexList[n] = NULL;
    gRuleIndexCount = n;
}


uint8_t itemOnSetPrioAlarmMenu(Display *_display,Item **p)
{
	   memset( ADDR8( DISPLAY_BUFF(0)),0,20);

	  DISPLAY_BUFF(0) = 1;
	 // pSetPrioACAlarmMenu = DISPLAY_ITEM_BUFF;
	*p = DISPLAY_ITEM_BUFF;


	DISPLAY_ITEM(*p, (uint8_t *)"告警类型: %l",  ADDR( DISPLAY_BUFF(10)),ADDR8( DISPLAY_BUFF(0)), MODIFI_PARA);
	DISPLAY_ITEM(NULL,                    (uint8_t *)"优先级:   %l",  PrioAlarmList,ADDR8( DISPLAY_BUFF(1)), MODIFI_PARA);
	DISPLAY_ITEM_END(NULL);
	 return 0;
}


/////////////////////////////////////////////////密码输入页////////////////////////////////////////////////////////////////


const uint8_t *authStatusTexts[] = {
    (const uint8_t *)"未授权",
    (const uint8_t *)"用户授权",
    (const uint8_t *)"管理员授权",
    NULL
};

uint8_t itemPasswordMenu(Display *_display)
{
	  extern uint8_t g_auth_level;
    pPASSWORD = DISPLAY_ITEM_BUFF;
	  DISPLAY_ITEM(pPASSWORD, (uint8_t *)"%l", authStatusList, (uint8_t *)&g_auth_level, NONE_DO);
    DISPLAY_ITEM(NULL,      (uint8_t*)"密码: %x%x%x%x",PassList,passwordshow,MODIFI_PARA);
	  DISPLAY_ITEM(NULL,      (uint8_t *)"修改密码", NULL,(uint8_t *)(&pChangePwdMenu), NEXT_SCREEN);
	 // DISPLAY_ITEM(NULL,      (uint8_t *)"时间设置", NULL,(uint8_t *)(&pSetTimeMenu),   NEXT_SCREEN);

    DISPLAY_ITEM_END(NULL);
    return 0;
}

////////////////////////////////////////////////////时间设置菜单/////////////////////////////////////////////////////////////
// 第一行设置日期(年-月-日)，第二行设置时间(时:分:秒)
// 非编辑态直接取RTC实时刷新；编辑态暂停读取，等待用户设置，Enter确认后写回RTC
uint8_t itemSetTimeMenu(Display *_display)
{
   memset( ADDR8( DISPLAY_BUFF(0)),0,10);

   uint8_t yy, mo, da, wk, hh, mm, ss, ap;
   rtc_get_date(&yy, &mo, &da, &wk);
   rtc_get_time(&hh, &mm, &ss, &ap);
   DISPLAY_BUFF(0) = yy;   // 年(0~99, 代表2000~2099)
   DISPLAY_BUFF(1) = mo;   // 月
   DISPLAY_BUFF(2) = da;   // 日
   DISPLAY_BUFF(3) = hh;   // 时
   DISPLAY_BUFF(4) = mm;   // 分
   DISPLAY_BUFF(5) = ss;   // 秒
   DISPLAY_BUFF(6) = wk;   // 星期(备份)

   pSetTimeMenu = DISPLAY_ITEM_BUFF;
   DISPLAY_ITEM(pSetTimeMenu, (uint8_t *)"日期 %D-%D-%D", ADDR8( DISPLAY_BUFF(0)), NULL, MODIFI_PARA);
   DISPLAY_ITEM(NULL,         (uint8_t *)"时间 %D:%D:%D", ADDR8( DISPLAY_BUFF(3)), NULL, MODIFI_PARA);
   DISPLAY_ITEM_END(NULL);
   return 0;
}

const u8 *ChangePwdList[]={(const u8 *)"待修改",(const u8 *)"不匹配,修改失败",(const u8 *)"修改成功",NULL};


uint8_t itemChangePwdMenu(Display *_display)
{

	  memset( ADDR8( DISPLAY_BUFF(0)),0,6);
	  memset( ADDR8( DISPLAY_BUFF(6)),11,8);

    pChangePwdMenu = DISPLAY_ITEM_BUFF;
	  DISPLAY_ITEM(pChangePwdMenu, (uint8_t *)"%l", changePwdList, ADDR8( DISPLAY_BUFF(0)), NONE_DO);
    DISPLAY_ITEM(NULL,           (uint8_t *)"一次输入新密码 %x%x%x%x",PassList, ADDR8( DISPLAY_BUFF(6)), MODIFI_PARA);
	  DISPLAY_ITEM(NULL,           (uint8_t *)"再次输入新密码 %x%x%x%x",PassList, ADDR8( DISPLAY_BUFF(10)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}




// ========== 参数操作日志中文名称表（索引=allpara.h中ID，1~63） ==========
// pos: 0=Byte3(MSB), 1=Byte2, 2=Byte1, 3=Byte0(LSB)
const uint8_t *paraSubNameTable[][4] = {
    /*0*/ {NULL, NULL, NULL, NULL},
    /*1*/ {(const uint8_t *)"电流1A系数",     NULL, NULL, NULL},
    /*2*/ {(const uint8_t *)"电流1A负系数",   NULL, NULL, NULL},
    /*3*/ {(const uint8_t *)"电流1B系数",     NULL, NULL, NULL},
    /*4*/ {(const uint8_t *)"电流1B负系数",   NULL, NULL, NULL},
    /*5*/ {(const uint8_t *)"电流1A零点",     NULL, NULL, NULL},
    /*6*/ {(const uint8_t *)"电流1A负零点",   NULL, NULL, NULL},
    /*7*/ {(const uint8_t *)"电流1B零点",     NULL, NULL, NULL},
    /*8*/ {(const uint8_t *)"电流1B负零点",   NULL, NULL, NULL},
    /*9*/ {(const uint8_t *)"电压1系数",      NULL, NULL, NULL},
    /*10*/{(const uint8_t *)"电压1零点",      NULL, NULL, NULL},
    /*11*/{(const uint8_t *)"电流2A系数",     NULL, NULL, NULL},
    /*12*/{(const uint8_t *)"电流2A负系数",   NULL, NULL, NULL},
    /*13*/{(const uint8_t *)"电流2B系数",     NULL, NULL, NULL},
    /*14*/{(const uint8_t *)"电流2B负系数",   NULL, NULL, NULL},
    /*15*/{(const uint8_t *)"电流2A零点",     NULL, NULL, NULL},
    /*16*/{(const uint8_t *)"电流2A负零点",   NULL, NULL, NULL},
    /*17*/{(const uint8_t *)"电流2B零点",     NULL, NULL, NULL},
    /*18*/{(const uint8_t *)"电流2B负零点",   NULL, NULL, NULL},
    /*19*/{(const uint8_t *)"电压2系数",      NULL, NULL, NULL},
    /*20*/{(const uint8_t *)"电压2零点",      NULL, NULL, NULL},
    /*21*/{(const uint8_t *)"限流追踪模式",(const uint8_t *)"限流系数",
           (const uint8_t *)"调压步长",    (const uint8_t *)"自动均充使能"},
    /*22*/{(const uint8_t *)"均充启动系数",  (const uint8_t *)"均充退出系数", NULL, NULL},
    /*23*/{(const uint8_t *)"均充保持延时",(const uint8_t *)"均充最长退出",
           (const uint8_t *)"浮充锁定时长",(const uint8_t *)"测试持续时长"},
    /*24*/{(const uint8_t *)"分路1额定容量",(const uint8_t *)"分路2额定容量",
           (const uint8_t *)"分路3额定容量",(const uint8_t *)"分路4额定容量"},
    /*25*/{(const uint8_t *)"分路1电流使能",(const uint8_t *)"分路2电流使能",
           (const uint8_t *)"分路3电流使能",(const uint8_t *)"分路4电流使能"},
    /*26*/{(const uint8_t *)"分路1电流量程",(const uint8_t *)"分路2电流量程",
           (const uint8_t *)"分路3电流量程",(const uint8_t *)"分路4电流量程"},
    /*27*/{(const uint8_t *)"浮充电压",    (const uint8_t *)"均充电压",      NULL, NULL},
    /*28*/{(const uint8_t *)"测试电压",    (const uint8_t *)"安全下限电压",  NULL, NULL},
    /*29*/{(const uint8_t *)"交流告警等级", NULL, NULL, NULL},
    /*30*/{(const uint8_t *)"直流告警等级", NULL, NULL, NULL},
    /*31*/{(const uint8_t *)"电池告警等级", NULL, NULL, NULL},
    /*32*/{(const uint8_t *)"模块告警等级", NULL, NULL, NULL},
    /*33*/{(const uint8_t *)"监控告警等级", NULL, NULL, NULL},
    /*34*/{(const uint8_t *)"开关告警等级", NULL, NULL, NULL},
    /*35*/{(const uint8_t *)"交流过压阈值",(const uint8_t *)"交流欠压阈值", NULL, NULL},
    /*36*/{(const uint8_t *)"频率上限阈值",(const uint8_t *)"频率下限阈值", NULL, NULL},
    /*37*/{(const uint8_t *)"温度上限阈值",(const uint8_t *)"温度下限阈值", NULL, NULL},
    /*38*/{(const uint8_t *)"湿度上限阈值",(const uint8_t *)"湿度下限阈值", NULL, NULL},
    /*39*/{(const uint8_t *)"直流过压阈值",(const uint8_t *)"直流欠压阈值", NULL, NULL},
    /*40*/{(const uint8_t *)"告警使能",    NULL, NULL, NULL},
    /*41*/{(const uint8_t *)"DI模式配置",  NULL, NULL, NULL},
    /*42*/{(const uint8_t *)"DI1告警类型",(const uint8_t *)"DI2告警类型",
           (const uint8_t *)"DI3告警类型",(const uint8_t *)"DI4告警类型"},
    /*43*/{(const uint8_t *)"DI5告警类型",(const uint8_t *)"DI6告警类型",
           (const uint8_t *)"DI7告警类型",(const uint8_t *)"DI8告警类型"},
    /*44*/{(const uint8_t *)"DI9告警类型",(const uint8_t *)"DI10告警类型",NULL, NULL},
    /*45*/{(const uint8_t *)"下电1下电电压",(const uint8_t *)"下电1恢复电压", NULL, NULL},
    /*46*/{(const uint8_t *)"下电1电量阈值",(const uint8_t *)"下电1容量阈值", NULL, NULL},
    /*47*/{(const uint8_t *)"下电1定时T1",  NULL, NULL, NULL},
    /*48*/{(const uint8_t *)"下电1定时T2",  NULL, NULL, NULL},
    /*49*/{(const uint8_t *)"下电1免责T3",  NULL, NULL, NULL},
    /*50*/{(const uint8_t *)"下电1免责T4",  NULL, NULL, NULL},
    /*51*/{(const uint8_t *)"下电1下电模式",(const uint8_t *)"下电1延时时间", NULL, NULL},
    /*52*/{(const uint8_t *)"下电2下电电压",(const uint8_t *)"下电2恢复电压", NULL, NULL},
    /*53*/{(const uint8_t *)"下电2电量阈值",(const uint8_t *)"下电2容量阈值", NULL, NULL},
    /*54*/{(const uint8_t *)"下电2定时T1",  NULL, NULL, NULL},
    /*55*/{(const uint8_t *)"下电2定时T2",  NULL, NULL, NULL},
    /*56*/{(const uint8_t *)"下电2免责T3",  NULL, NULL, NULL},
    /*57*/{(const uint8_t *)"下电2免责T4",  NULL, NULL, NULL},
    /*58*/{(const uint8_t *)"下电2下电模式",(const uint8_t *)"下电2延时时间", NULL, NULL},
    /*59*/{(const uint8_t *)"用户密码",       NULL, NULL, NULL},
    /*60*/{(const uint8_t *)"周期监控使能",   NULL, NULL, NULL},
    /*61*/{(const uint8_t *)"事件监控使能",   NULL, NULL, NULL},
    /*62*/{(const uint8_t *)"采样间隔",       NULL, NULL, NULL},
    /*63*/{(const uint8_t *)"电池下电对应DO路", NULL, NULL, NULL}, // 历史: SOC/SOH重置日志曾借用63号，已迁至 OPLOG_NS_SYS
    /*64*/{(const uint8_t *)"TCP连接使能",   NULL, NULL, NULL},
    /*65*/{(const uint8_t *)"TCP IP地址",    NULL, NULL, NULL},
    /*66*/{(const uint8_t *)"TCP端口号",     NULL, NULL, NULL},
    /*67*/{(const uint8_t *)"休眠带载率",   (const uint8_t *)"唤醒带载率",     NULL, NULL},
    /*68*/{(const uint8_t *)"模块轮换时间", (const uint8_t *)"放电唤醒时间",   NULL, NULL},
    /*69*/{(const uint8_t *)"休眠使能",     (const uint8_t *)"最小休眠模块数", NULL, NULL},
    /*70*/{(const uint8_t *)"A相限功率",    (const uint8_t *)"B相限功率",     NULL, NULL},
    /*71*/{(const uint8_t *)"C相限功率",    (const uint8_t *)"★保留(p1勿用)",(const uint8_t *)"模块负载率", (const uint8_t *)"模块效率"},
    /*72*/{NULL, NULL, NULL, NULL},  // 已释放：放电唤醒时间 → 并入 ID68 低16
    /*73*/{NULL, NULL, NULL, NULL},  // 已释放：模块负载率 → 并入 ID71 Byte1
    /*74*/{NULL, NULL, NULL, NULL},  // 已释放：模块效率 → 并入 ID71 Byte0
    /*75*/{NULL, NULL, NULL, NULL},  // 已释放：A相限功率 → 并入 ID70 高16
    /*76*/{NULL, NULL, NULL, NULL},  // 已释放：B相限功率 → 并入 ID70 低16
    /*77*/{NULL, NULL, NULL, NULL},  // 已释放：C相限功率 → 并入 ID71 高16
    /*78*/{(const uint8_t *)"错峰参数导入",  NULL, NULL, NULL},
    /*79*/{(const uint8_t *)"下电3下电电压",(const uint8_t *)"下电3恢复电压", NULL, NULL},
    /*80*/{(const uint8_t *)"下电3电量阈值",(const uint8_t *)"下电3容量阈值", NULL, NULL},
    /*81*/{(const uint8_t *)"下电3定时T1",  NULL, NULL, NULL},
    /*82*/{(const uint8_t *)"下电3定时T2",  NULL, NULL, NULL},
    /*83*/{(const uint8_t *)"下电3免责T3",  NULL, NULL, NULL},
    /*84*/{(const uint8_t *)"下电3免责T4",  NULL, NULL, NULL},
    /*85*/{(const uint8_t *)"下电3下电模式",(const uint8_t *)"下电3延时时间", NULL, NULL},
    /*86*/{(const uint8_t *)"下电4下电电压",(const uint8_t *)"下电4恢复电压", NULL, NULL},
    /*87*/{(const uint8_t *)"下电4电量阈值",(const uint8_t *)"下电4容量阈值", NULL, NULL},
    /*88*/{(const uint8_t *)"下电4定时T1",  NULL, NULL, NULL},
    /*89*/{(const uint8_t *)"下电4定时T2",  NULL, NULL, NULL},
    /*90*/{(const uint8_t *)"下电4免责T3",  NULL, NULL, NULL},
    /*91*/{(const uint8_t *)"下电4免责T4",  NULL, NULL, NULL},
    /*92*/{(const uint8_t *)"下电4下电模式",(const uint8_t *)"下电4延时时间", NULL, NULL},
    /*93*/{(const uint8_t *)"下电5下电电压",(const uint8_t *)"下电5恢复电压", NULL, NULL},
    /*94*/{(const uint8_t *)"下电5电量阈值",(const uint8_t *)"下电5容量阈值", NULL, NULL},
    /*95*/{(const uint8_t *)"下电5定时T1",  NULL, NULL, NULL},
    /*96*/{(const uint8_t *)"下电5定时T2",  NULL, NULL, NULL},
    /*97*/{(const uint8_t *)"下电5免责T3",  NULL, NULL, NULL},
    /*98*/{(const uint8_t *)"下电5免责T4",  NULL, NULL, NULL},
    /*99*/{(const uint8_t *)"下电5下电模式",(const uint8_t *)"下电5延时时间", NULL, NULL},
    /*100*/{(const uint8_t *)"干接点规则1",  NULL, NULL, NULL},
    /*101*/{(const uint8_t *)"干接点规则2",  NULL, NULL, NULL},
    /*102*/{(const uint8_t *)"干接点规则3",  NULL, NULL, NULL},
    /*103*/{(const uint8_t *)"干接点规则4",  NULL, NULL, NULL},
    /*104*/{(const uint8_t *)"干接点规则5",  NULL, NULL, NULL},
    /*105*/{(const uint8_t *)"干接点规则6",  NULL, NULL, NULL},
    /*106*/{(const uint8_t *)"干接点规则7",  NULL, NULL, NULL},
    /*107*/{(const uint8_t *)"干接点规则8",  NULL, NULL, NULL},
    /*108*/{(const uint8_t *)"干接点规则9",  NULL, NULL, NULL},
    /*109*/{(const uint8_t *)"干接点规则10", NULL, NULL, NULL},
    /*110*/{(const uint8_t *)"干接点规则11", NULL, NULL, NULL},
    /*111*/{(const uint8_t *)"干接点规则12", NULL, NULL, NULL},
    /*112*/{(const uint8_t *)"干接点规则13", NULL, NULL, NULL},
    /*113*/{(const uint8_t *)"干接点规则14", NULL, NULL, NULL},
    /*114*/{(const uint8_t *)"干接点规则15", NULL, NULL, NULL},
    /*115*/{(const uint8_t *)"干接点规则16", NULL, NULL, NULL},
    /*116*/{(const uint8_t *)"干接点1常态电平", NULL, NULL, NULL},
    /*117*/{(const uint8_t *)"干接点2常态电平", NULL, NULL, NULL},
    /*118*/{(const uint8_t *)"干接点3常态电平", NULL, NULL, NULL},
    /*119*/{(const uint8_t *)"干接点4常态电平", NULL, NULL, NULL},
    /*120*/{(const uint8_t *)"干接点5常态电平", NULL, NULL, NULL},
    /*121*/{(const uint8_t *)"采样1A通道偏置",  NULL, NULL, NULL},
    /*122*/{(const uint8_t *)"采样1B通道偏置",  NULL, NULL, NULL},
    /*123*/{(const uint8_t *)"采样1电压偏置",   NULL, NULL, NULL},
    /*124*/{(const uint8_t *)"采样2A通道偏置",  NULL, NULL, NULL},
    /*125*/{(const uint8_t *)"采样2B通道偏置",  NULL, NULL, NULL},
    /*126*/{(const uint8_t *)"采样2电压偏置",   NULL, NULL, NULL},
    /*127*/{(const uint8_t *)"采样1A有效值偏置", NULL, NULL, NULL},
    /*128*/{(const uint8_t *)"采样1B有效值偏置", NULL, NULL, NULL},
    /*129*/{(const uint8_t *)"采样2A有效值偏置", NULL, NULL, NULL},
    /*130*/{(const uint8_t *)"采样2B有效值偏置", NULL, NULL, NULL},
    /*131*/{(const uint8_t *)"均充周期",         NULL, NULL, NULL},
    /*132*/{(const uint8_t *)"均充使能",         NULL, NULL, NULL},
    /*133*/{(const uint8_t *)"4G型号", NULL, NULL, NULL},
    /*134*/{(const uint8_t *)"厂家名称1",        NULL, NULL, NULL},
    /*135*/{(const uint8_t *)"厂家名称2",        NULL, NULL, NULL},
    /*136*/{(const uint8_t *)"厂家名称3",        NULL, NULL, NULL},
    /*137*/{(const uint8_t *)"厂家名称4",        NULL, NULL, NULL},
    /*138*/{(const uint8_t *)"厂家名称5",        NULL, NULL, NULL},
    /*139*/{(const uint8_t *)"本机IP",           NULL, NULL, NULL},
    /*140*/{(const uint8_t *)"子网掩码",         NULL, NULL, NULL},
    /*141*/{(const uint8_t *)"默认网关",         NULL, NULL, NULL},
    /*142*/{(const uint8_t *)"SNMPadmin上报告警IP", NULL, NULL, NULL},
    /*143*/{(const uint8_t *)"SNMP_USER1上报IP",  NULL, NULL, NULL},
    /*144*/{(const uint8_t *)"SNMP_USER2上报IP",  NULL, NULL, NULL},
    /*145*/{(const uint8_t *)"SNMP_USER3上报IP",  NULL, NULL, NULL},
    /*146*/{(const uint8_t *)"SNMPadmin账户使能", (const uint8_t *)"SNMP_USER1使能",
            (const uint8_t *)"SNMP_USER2使能",    (const uint8_t *)"SNMP_USER3使能"},
    /*147*/{NULL, NULL, NULL, NULL},  // SNMP admin 认证密码段1（N15 密码页不写操作日志）
    /*148*/{NULL, NULL, NULL, NULL},  // SNMP admin 认证密码段2
    /*149*/{NULL, NULL, NULL, NULL},  // SNMP admin 认证密码段3
    /*150*/{NULL, NULL, NULL, NULL},  // SNMP admin 隐私密码段1
    /*151*/{NULL, NULL, NULL, NULL},  // SNMP admin 隐私密码段2
    /*152*/{NULL, NULL, NULL, NULL},  // SNMP admin 隐私密码段3
    /*153*/{NULL, NULL, NULL, NULL},  // SNMP USER1 认证密码段1
    /*154*/{NULL, NULL, NULL, NULL},  // SNMP USER1 认证密码段2
    /*155*/{NULL, NULL, NULL, NULL},  // SNMP USER1 认证密码段3
    /*156*/{NULL, NULL, NULL, NULL},  // SNMP USER1 隐私密码段1
    /*157*/{NULL, NULL, NULL, NULL},  // SNMP USER1 隐私密码段2
    /*158*/{NULL, NULL, NULL, NULL},  // SNMP USER1 隐私密码段3
    /*159*/{NULL, NULL, NULL, NULL},  // SNMP USER2 认证密码段1
    /*160*/{NULL, NULL, NULL, NULL},  // SNMP USER2 认证密码段2
    /*161*/{NULL, NULL, NULL, NULL},  // SNMP USER2 认证密码段3
    /*162*/{NULL, NULL, NULL, NULL},  // SNMP USER2 隐私密码段1
    /*163*/{NULL, NULL, NULL, NULL},  // SNMP USER2 隐私密码段2
    /*164*/{NULL, NULL, NULL, NULL},  // SNMP USER2 隐私密码段3
    /*165*/{NULL, NULL, NULL, NULL},  // SNMP USER3 认证密码段1
    /*166*/{NULL, NULL, NULL, NULL},  // SNMP USER3 认证密码段2
    /*167*/{NULL, NULL, NULL, NULL},  // SNMP USER3 认证密码段3
    /*168*/{NULL, NULL, NULL, NULL},  // SNMP USER3 隐私密码段1
    /*169*/{NULL, NULL, NULL, NULL},  // SNMP USER3 隐私密码段2
    /*170*/{NULL, NULL, NULL, NULL},  // SNMP USER3 隐私密码段3
    /*171*/{NULL, NULL, NULL, NULL},  // SNMP 密码已改标志（不单独记日志）
    /*172*/{(const uint8_t *)"SNMP v1/v2c共存", NULL, NULL, NULL},
    /*173*/{(const uint8_t *)"SNMP读团体字段1", NULL, NULL, NULL},
    /*174*/{(const uint8_t *)"SNMP读团体字段2", NULL, NULL, NULL},
    /*175*/{(const uint8_t *)"SNMP读团体字段3", NULL, NULL, NULL},
    /*176*/{(const uint8_t *)"SNMP写团体字段1", NULL, NULL, NULL},
    /*177*/{(const uint8_t *)"SNMP写团体字段2", NULL, NULL, NULL},
    /*178*/{(const uint8_t *)"SNMP写团体字段3", NULL, NULL, NULL},
    /*179*/{(const uint8_t *)"SNMP团体字已改标志", NULL, NULL, NULL}
};

// ========== 错峰参数操作日志中文名称表（索引=PeakShavingManager.h中ID，1~8） ==========
// 时段表(100~224)按方案(a)不记操作日志，故此处不列
// pos: 0=Byte3(MSB), 1=Byte2, 2=Byte1, 3=Byte0(LSB)
const uint8_t *peakOpLogNameTable[][4] = {
    /*0*/ {NULL, NULL, NULL, NULL},
    /*1*/ {(const uint8_t *)"错峰使能",        NULL, NULL, NULL},
    /*2*/ {(const uint8_t *)"安全放电SOC下限", NULL, NULL, NULL},
    /*3*/ {(const uint8_t *)"安全放电电压",    NULL, NULL, NULL},
    /*4*/ {(const uint8_t *)"尖峰电价",        NULL, NULL, NULL},
    /*5*/ {(const uint8_t *)"高峰电价",        NULL, NULL, NULL},
    /*6*/ {(const uint8_t *)"平段电价",        NULL, NULL, NULL},
    /*7*/ {(const uint8_t *)"低谷电价",        NULL, NULL, NULL},
    /*8*/ {(const uint8_t *)"当前编辑时间表",  NULL, NULL, NULL},
};
// ========== 配电单元参数操作日志中文名称表（索引 = parafatPdu 参数 ID）==========
// parafatPdu 参数 ID = PduParaId(unit,slot) = 1 + unit*15 + slot（unit 0~11 → 显示 "1#~12#"）
// 行 = 每路 15 个槽（PduSlot 顺序），列 = 落日志的 position：
//   val_type=1（1字节）：0=bit31-24, 1=bit23-16, 2=bit15-8, 3=bit7-0
//   val_type=2（2字节）：0=高16位语义值，1/2/3=低16位原值（备注：起始/时长/电量为手工语义记录）
//   写侧实现见 PowerDistributionUnit.cpp 的 flushByte / flushHalf / flushSchedule / pduOpLog
const uint8_t *pduOpLogNameTable[PDU_PARA_PER_UNIT][4] = {
    /*A 一次下电电压(高16) / 一次下电时间(低16)*/
    {(const uint8_t *)"下电电压", (const uint8_t *)"下电时间", NULL, NULL},
    /*B 下电类型 / 上电授权 / 配电单元名称 / 一次下电使能*/
    {(const uint8_t *)"下电类型", (const uint8_t *)"上电授权", (const uint8_t *)"单元名称", (const uint8_t *)"下电使能"},
    /*C 供电截止日期：年(高16) / 月(bit15-8) / 日(bit7-0)*/
    {(const uint8_t *)"供电截止年", NULL, (const uint8_t *)"供电截止月", (const uint8_t *)"供电截止日"},
    /*D 过流保护阈值(高16) / 恢复电压(低16)*/
    {(const uint8_t *)"过流阈值", (const uint8_t *)"恢复电压", NULL, NULL},
    /*G 备电电量(高24) / 配电单元用途(bit7-0)*/
    {(const uint8_t *)"备电电量", NULL, NULL, (const uint8_t *)"单元用途"},
    /*T0~T4 定时下电：使能 / 起始时间 / 时长*/
    {(const uint8_t *)"定时段1使能", (const uint8_t *)"定时段1起始", (const uint8_t *)"定时段1时长", NULL},
    {(const uint8_t *)"定时段2使能", (const uint8_t *)"定时段2起始", (const uint8_t *)"定时段2时长", NULL},
    {(const uint8_t *)"定时段3使能", (const uint8_t *)"定时段3起始", (const uint8_t *)"定时段3时长", NULL},
    {(const uint8_t *)"定时段4使能", (const uint8_t *)"定时段4起始", (const uint8_t *)"定时段4时长", NULL},
    {(const uint8_t *)"定时段5使能", (const uint8_t *)"定时段5起始", (const uint8_t *)"定时段5时长", NULL},
    /*F0~F4 免责下电：使能 / 起始时间 / 时长*/
    {(const uint8_t *)"免责段1使能", (const uint8_t *)"免责段1起始", (const uint8_t *)"免责段1时长", NULL},
    {(const uint8_t *)"免责段2使能", (const uint8_t *)"免责段2起始", (const uint8_t *)"免责段2时长", NULL},
    {(const uint8_t *)"免责段3使能", (const uint8_t *)"免责段3起始", (const uint8_t *)"免责段3时长", NULL},
    {(const uint8_t *)"免责段4使能", (const uint8_t *)"免责段4起始", (const uint8_t *)"免责段4时长", NULL},
    {(const uint8_t *)"免责段5使能", (const uint8_t *)"免责段5起始", (const uint8_t *)"免责段5时长", NULL},
};

// 配电单元参数名查表（OPLOG_NS_PDU 命名空间回调，注册见 MenuItemCore.cpp）
// 返回形如 "3#下电时间"；屏幕宽 128px（汉字 12px/ASCII 6px），名称控制在 10 个汉字以内
const uint8_t* PduOpLog_GetName(uint8_t id, uint8_t pos)
{
    static uint8_t nameBuf[2][24];
    static uint8_t bufIdx = 0;
    uint8_t  n = 0;
    uint8_t  unit, slot, num;
    uint16_t idx;
    const uint8_t *fld;
    uint8_t *b;

    if (id < PDU_PARA_BASE || pos > 3) return NULL;
    idx  = (uint16_t)(id - PDU_PARA_BASE);
    unit = (uint8_t)(idx / PDU_PARA_PER_UNIT);
    slot = (uint8_t)(idx % PDU_PARA_PER_UNIT);
    if (unit >= PDU_UNIT_COUNT) return NULL;
    fld = pduOpLogNameTable[slot][pos];
    if (fld == NULL) return NULL;

    b   = nameBuf[bufIdx = (uint8_t)((bufIdx + 1) & 0x01)];
    num = (uint8_t)(unit + 1);                      // 路号 1~12
    if (num >= 10) b[n++] = (uint8_t)('0' + (num / 10));
    b[n++] = (uint8_t)('0' + (num % 10));
    b[n++] = (uint8_t)('#');
    while (*fld && n < 22) b[n++] = *fld++;
    b[n] = 0;
    return b;
}




///////////////////////////////////////////////// SOC/SOH设置子菜单 ////////////////////////////////////////////////////////////////

uint8_t itemSetSocSohMenu(Display *_display)
{
    pSetSocSohMenu = DISPLAY_ITEM_BUFF;
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 40);
    DISPLAY_ITEM(pSetSocSohMenu, (uint8_t *)"目标分路: %l",  (void *)SetChList,      ADDR8(DISPLAY_BUFF(0)),  MODIFI_PARA);
    DISPLAY_ITEM(NULL,            (uint8_t *)"SOC设定值: %D%", ADDR8(DISPLAY_BUFF(1)), NULL,                    MODIFI_PARA);
  //  DISPLAY_ITEM(NULL,            (uint8_t *)"SOH设定值: %D%", ADDR8(DISPLAY_BUFF(2)), NULL,                    MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}





uint8_t  itemAlarmThdMenu(Display *_display)
{
	  memset( ADDR8( DISPLAY_BUFF(0)),0,40);

	   pSetAlarmThdMenu = DISPLAY_ITEM_BUFF;

	     DISPLAY_ITEM(pSetAlarmThdMenu            , (uint8_t *)"交流过压   %G.1V" ,  ADDR8( DISPLAY_BUFF(0)),  NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)"交流欠压   %G.1V" ,  ADDR8( DISPLAY_BUFF(2)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)"频率上限   %G.1Hz" ,  ADDR8( DISPLAY_BUFF(4)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)"频率下限   %G.1Hz" ,  ADDR8( DISPLAY_BUFF(6)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)"温度上限   %G.2℃" ,  ADDR8( DISPLAY_BUFF(8)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)"温度下限   %G.2℃" ,  ADDR8( DISPLAY_BUFF(10)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)"湿度上限   %G.2%RH" ,  ADDR8( DISPLAY_BUFF(12)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)"湿度下限   %G.2%RH" ,  ADDR8( DISPLAY_BUFF(14)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)"直流过压   %G.2V" ,  ADDR8( DISPLAY_BUFF(16)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)"直流欠压   %G.2V" ,  ADDR8( DISPLAY_BUFF(18)), NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
       DISPLAY_ITEM_END(NULL);
	    return 0;
}



const uint8_t * diTriggerList[] = {(const uint8_t *)"有信号触发",(const uint8_t *)"无信号触发",NULL};




uint8_t itemDiAlarmSetMenu(Display *_display)
{
	  memset( ADDR8( DISPLAY_BUFF(0)),0,40);

	   // 初始化缓存标记位
	   VALU8(DISPLAY_BUFF(10))=0xFF;
	   VALU8(DISPLAY_BUFF(9))=0xFF;
	   VALU8(DISPLAY_BUFF(8))=0xFF;
	  pSetDiAlarmMenu = DISPLAY_ITEM_BUFF;

	  DISPLAY_ITEM(pSetDiAlarmMenu, (uint8_t *)"%l",      DiAlarmList,ADDR8( DISPLAY_BUFF(0)), MODIFI_PARA);
	  DISPLAY_ITEM(NULL , (uint8_t *)"告警类型: %l",   MonitorAlarmList,ADDR8( DISPLAY_BUFF(1)), MODIFI_PARA);
	  DISPLAY_ITEM(NULL , (uint8_t *)"触发方式: %l",   DiTriggerList,   ADDR8( DISPLAY_BUFF(2)), MODIFI_PARA);
	  DISPLAY_ITEM_END(NULL);
	   return 0;

}









//------------------------------铅酸电池管理菜单------------------------------------


const uint8_t *changeModeList[] = {(const uint8_t *)"无",(const uint8_t *)"转浮充",(const uint8_t *)"转均充", (const uint8_t *)"转测试",NULL};

const uint8_t *limitCurModeList[]={(const uint8_t *)"全路追踪",(const uint8_t *)"单路追踪",NULL};



uint8_t itemShowPbManagerMenu(Display *_display)
{
	    pSetPbManagerMenu = DISPLAY_ITEM_BUFF;
	    DISPLAY_ITEM(pSetPbManagerMenu,(uint8_t *)"电池参数"      ,NULL,(uint8_t *)(&pSetBattParaMenu),NEXT_SCREEN);
	    DISPLAY_ITEM(NULL             ,(uint8_t *)"限流与测试设置",NULL,(uint8_t *)(&pSetPbLimitParaMenu),NEXT_SCREEN);
	    DISPLAY_ITEM(NULL             ,(uint8_t *)"电池充电设置"  ,NULL,(uint8_t *)(&pSetPbEqualParaMenu),NEXT_SCREEN);
	    DISPLAY_ITEM(NULL             ,(uint8_t *)"SOC/SOH设置"   ,NULL,(uint8_t *)(&pSetSocSohMenu),     NEXT_SCREEN);
	 //   DISPLAY_ITEM(NULL             ,(uint8_t *)"电池测试设置",(uint8_t *)(&pSetTestParaMenu),NULL,NEXT_SCREEN);

	     DISPLAY_ITEM_END(NULL);
       return 0;
}



uint8_t itemShowBattParaMenu(Display *_display)
{
	    pSetBattParaMenu = DISPLAY_ITEM_BUFF;
	    memset( ADDR8( DISPLAY_BUFF(0)),0,40);


	     DISPLAY_ITEM(pSetBattParaMenu,             (uint8_t *)"电池分路1   %l"    ,    OnOfflist,               ADDR8( DISPLAY_BUFF(1)),     MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)"电池分路2   %l" ,       OnOfflist,               ADDR8( DISPLAY_BUFF(2)),     MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)"电池分路3   %l" ,       OnOfflist,               ADDR8( DISPLAY_BUFF(3)),     MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)"电池分路4   %l" ,       OnOfflist,               ADDR8( DISPLAY_BUFF(4)),     MODIFI_PARA);
	     DISPLAY_ITEM(NULL,             (uint8_t *)"电池容量1  %dAH" ,   ADDR8( DISPLAY_BUFF(5)),         NULL,                    MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)"电池容量2  %dAH" ,   ADDR8( DISPLAY_BUFF(7)),         NULL,                    MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)"电池容量3  %dAH" ,   ADDR8( DISPLAY_BUFF(9)),         NULL,                    MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)"电池容量4  %dAH" ,   ADDR8( DISPLAY_BUFF(11)),         NULL,                    MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)"分路1量程   %dA" ,    ADDR8( DISPLAY_BUFF(13)),        NULL,     MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)"分路2量程   %dA" ,    ADDR8( DISPLAY_BUFF(15)),        NULL,     MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)"分路3量程   %dA" ,    ADDR8( DISPLAY_BUFF(17)),        NULL,     MODIFI_PARA);
			 DISPLAY_ITEM(NULL,             (uint8_t *)"分路4量程   %dA" ,    ADDR8( DISPLAY_BUFF(19)),        NULL,     MODIFI_PARA);


	     DISPLAY_ITEM_END(NULL);
       return 0;

}

uint8_t itemShowEqualParaMenu(Display *_display)
{
	   pSetPbEqualParaMenu = DISPLAY_ITEM_BUFF;
	   memset( ADDR8( DISPLAY_BUFF(0)),0,40);
	   DISPLAY_ITEM(pSetPbEqualParaMenu, (uint8_t *)"充电模式切换   %l"    , ChangeModeList,          ADDR8( DISPLAY_BUFF(0)),  MODIFI_PARA);
	   DISPLAY_ITEM(NULL            , (uint8_t *)"自动均充       %l"    ,  OnOfflist,              ADDR8( DISPLAY_BUFF(1)),  MODIFI_PARA);
	   DISPLAY_ITEM(NULL            , (uint8_t *)"浮充电压     %F.2V"   ,  ADDR8( DISPLAY_BUFF(2)),    NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	   DISPLAY_ITEM(NULL            , (uint8_t *)"均充电压     %F.2V"   ,  ADDR8( DISPLAY_BUFF(4)),    NULL,  SCREEN_TWO_BYTE|MODIFI_PARA);
	   DISPLAY_ITEM(NULL            , (uint8_t *)"均充持续时长 %G.1h" ,  ADDR8( DISPLAY_BUFF(6)),     NULL,                     SCREEN_ONE_BYTE|MODIFI_PARA);
	   DISPLAY_ITEM(NULL            , (uint8_t *)"均充退出延时 %G.1h" ,  ADDR8( DISPLAY_BUFF(7)),     NULL,                     SCREEN_ONE_BYTE|MODIFI_PARA);
	   DISPLAY_ITEM(NULL            , (uint8_t *)"浮充锁定时长 %G.1h" ,  ADDR8( DISPLAY_BUFF(8)),     NULL,                     SCREEN_ONE_BYTE|MODIFI_PARA);
	   DISPLAY_ITEM(NULL            , (uint8_t *)"均充启动系数 %G.2C" ,  ADDR8( DISPLAY_BUFF(9)),         NULL,                     SCREEN_ONE_BYTE|MODIFI_PARA);
     DISPLAY_ITEM(NULL            , (uint8_t *)"均充退出系数 %G.2C" ,  ADDR8( DISPLAY_BUFF(11)),        NULL,                     SCREEN_ONE_BYTE|MODIFI_PARA);
     DISPLAY_ITEM(NULL            , (uint8_t *)"周期均充使能 %l"    ,  OnOfflist,               ADDR8( DISPLAY_BUFF(13)),       MODIFI_PARA);
     DISPLAY_ITEM(NULL            , (uint8_t *)"均充周期   %G.1天"   ,  ADDR8( DISPLAY_BUFF(14)),        NULL,                     SCREEN_TWO_BYTE|MODIFI_PARA);

    DISPLAY_ITEM_END(NULL);
      return 0;

}



uint8_t itemShowLimitParaMenu(Display *_display)
{
	    pSetPbLimitParaMenu = DISPLAY_ITEM_BUFF;
	    memset( ADDR8( DISPLAY_BUFF(0)),0,40);

	    DISPLAY_ITEM(pSetPbLimitParaMenu, (uint8_t *)"限流模式   %l"    ,  LimitCurModeList,           ADDR8( DISPLAY_BUFF(0)),    MODIFI_PARA);
	    DISPLAY_ITEM(NULL,                (uint8_t *)"限流系数       %G.2C" ,  ADDR8( DISPLAY_BUFF(1)),       NULL,                    SCREEN_ONE_BYTE|MODIFI_PARA);
    DISPLAY_ITEM(NULL,                (uint8_t *)"电池类型      %l",      BattTypelist,                   ADDR8( DISPLAY_BUFF(2)),    MODIFI_PARA);
     DISPLAY_ITEM(NULL,               (uint8_t *)"安全电压      %F.2V" ,  ADDR8( DISPLAY_BUFF(5)),         NULL,                   SCREEN_TWO_BYTE|MODIFI_PARA);
	    DISPLAY_ITEM(NULL,                (uint8_t *)"测试电压      %F.2V" ,  ADDR8( DISPLAY_BUFF(7)),         NULL,                   SCREEN_TWO_BYTE|MODIFI_PARA);
	    DISPLAY_ITEM(NULL,                (uint8_t *)"测试持续时长  %G.1h" ,  ADDR8( DISPLAY_BUFF(9)),        NULL,                    SCREEN_ONE_BYTE|MODIFI_PARA);

	    DISPLAY_ITEM_END(NULL);
       return 0;
}



// 电池下电对应DO路列表（含 void* 外层包装：框架按 uint8_t*** 解引用，必须先取[0]得内层字符串列表）
static const uint8_t *gBattDownChListInner[] = {
    (const uint8_t *)"第1路", (const uint8_t *)"第2路", (const uint8_t *)"第3路",
    (const uint8_t *)"第4路", (const uint8_t *)"第5路", NULL};
void *BattDownChList[] = { (void *)gBattDownChListInner };

uint8_t itemDownElectricParaMenu(Display *_display)
{
	      pDownElectricParaMenu = DISPLAY_ITEM_BUFF;
	      memset( ADDR8( DISPLAY_BUFF(0)),0,40);

	      DISPLAY_ITEM(pDownElectricParaMenu,(uint8_t *)"基本设置",    NULL, (uint8_t *)(&pBaseDownElectricParaMenu),  NEXT_SCREEN);
	      DISPLAY_ITEM(NULL                 ,(uint8_t *)"扩展设置",    NULL, (uint8_t *)(&pExternDownElectricParaMenu),  NEXT_SCREEN);
	      DISPLAY_ITEM(NULL                 ,(uint8_t *)"电池下电",    NULL, (uint8_t *)(&pBattDownChMenu),              NEXT_SCREEN);

	      DISPLAY_ITEM_END(NULL);
        return 0;
}

// 电池下电对应DO路选择（列表导航，选中值存 gBattDownChIdx）
uint8_t itemBattDownChMenu(Display *_display)
{
    pBattDownChMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_BUFF(0) = gBattDownChIdx;   // 载入选路索引（%l 列表项必须先初始化）
    DISPLAY_ITEM(pBattDownChMenu, (uint8_t *)"电池下电   %l", (void *)BattDownChList, ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}


uint8_t itemBaseDownElectricParaMenu(Display *_display)
{
	      pBaseDownElectricParaMenu = DISPLAY_ITEM_BUFF;
	      memset( ADDR8( DISPLAY_BUFF(0)),0,40);
	      DISPLAY_ITEM(pBaseDownElectricParaMenu,(uint8_t *)"一次下电",    NULL, (uint8_t *)(&pFirstBaseDownElectricParaMenu),  NEXT_SCREEN);
	      DISPLAY_ITEM(NULL                     ,(uint8_t *)"二次下电",    NULL, (uint8_t *)(&pSecondBaseDownElectricParaMenu),  NEXT_SCREEN);
	      DISPLAY_ITEM(NULL                     ,(uint8_t *)"三次下电",    NULL, (uint8_t *)(&pThirdBaseDownElectricParaMenu), NEXT_SCREEN);
        DISPLAY_ITEM(NULL                     ,(uint8_t *)"四次下电",    NULL, (uint8_t *)(&pFourthBaseDownElectricParaMenu), NEXT_SCREEN);
        DISPLAY_ITEM(NULL                     ,(uint8_t *)"五次下电",    NULL, (uint8_t *)(&pFifthBaseDownElectricParaMenu), NEXT_SCREEN);

	      DISPLAY_ITEM_END(NULL);
        return 0;
}



const uint8_t *downModeList[] = {(const uint8_t *)"电压下电",(const uint8_t *)"时间下电",(const uint8_t *)"电量下电", (const uint8_t *)"容量下电",
                                 (const uint8_t *)"手动下电",(const uint8_t *)"手动上电",(const uint8_t *)"无",  NULL};

// ==================== 配电单元设置菜单（中文列表 + item 函数，GBK）====================
// 列表数据（含 void* 外层包装：框架按 uint8_t*** 解引用，必须先取[0]得内层字符串列表）
static const uint8_t *gPduUnitListInner[] = {
    (const uint8_t *)"第1单元", (const uint8_t *)"第2单元", (const uint8_t *)"第3单元",
    (const uint8_t *)"第4单元", (const uint8_t *)"第5单元", (const uint8_t *)"第6单元",
    (const uint8_t *)"第7单元", (const uint8_t *)"第8单元", (const uint8_t *)"第9单元",
    (const uint8_t *)"第10单元",(const uint8_t *)"第11单元",(const uint8_t *)"第12单元", NULL};
void *PduUnitList[] = { (void *)gPduUnitListInner };

// 配电单元名称表（铁塔 A11-26 单配电单元参数列表，COMMAND_TYPE A0H，01H~34H 共52项）
static const uint8_t *gPduNameListInner[] = {
    (const uint8_t *)"移动5G",(const uint8_t *)"移动其他",(const uint8_t *)"联通5G",
    (const uint8_t *)"联通其它",(const uint8_t *)"电信5G",(const uint8_t *)"电信其它",
    (const uint8_t *)"广电5G",(const uint8_t *)"广电其它",(const uint8_t *)"铁塔",
    (const uint8_t *)"行业外",(const uint8_t *)"移动2G",(const uint8_t *)"移动3G",
    (const uint8_t *)"移动4G",(const uint8_t *)"移动微波",(const uint8_t *)"移动传输",
    (const uint8_t *)"移动专网",(const uint8_t *)"联通2G",(const uint8_t *)"联通3G",
    (const uint8_t *)"联通4G",(const uint8_t *)"联通微波",(const uint8_t *)"联通传输",
    (const uint8_t *)"联通专网",(const uint8_t *)"电信2G",(const uint8_t *)"电信3G",
    (const uint8_t *)"电信4G",(const uint8_t *)"电信微波",(const uint8_t *)"电信传输",
    (const uint8_t *)"电信专网",(const uint8_t *)"广电2G",(const uint8_t *)"广电3G",
    (const uint8_t *)"广电4G",(const uint8_t *)"广电微波",(const uint8_t *)"广电传输",
    (const uint8_t *)"广电专网",(const uint8_t *)"铁塔FSU",(const uint8_t *)"地震仪",
    (const uint8_t *)"IDU",(const uint8_t *)"公安厅",(const uint8_t *)"公安局",
    (const uint8_t *)"海事局",(const uint8_t *)"中海油",(const uint8_t *)"无人机仓库",
    (const uint8_t *)"应急局",(const uint8_t *)"海兰信",(const uint8_t *)"六分科技",
    (const uint8_t *)"军民融合办",(const uint8_t *)"有线电视",(const uint8_t *)"交警监控",
    (const uint8_t *)"千寻网络",(const uint8_t *)"航标处",(const uint8_t *)"光伏",
    (const uint8_t *)"自定义", NULL};
void *PduNameList[] = { (void *)gPduNameListInner };

// 配电单元用途（0直流输出/1扩展直流输入/2铅酸电池/3铁锂电池/4整流扩展/5扩展直流输出/255其他）
static const uint8_t *gPduUsageListInner[] = {
    (const uint8_t *)"直流输出",(const uint8_t *)"扩展直流输入",(const uint8_t *)"铅酸电池",
    (const uint8_t *)"铁锂电池",(const uint8_t *)"整流扩展",(const uint8_t *)"扩展直流输出",
    (const uint8_t *)"其他", NULL};
void *PduUsageList[] = { (void *)gPduUsageListInner };

// 下电类型（00H禁/01H电压/02H停电时间/03H备电电量）
static const uint8_t *gPduDownTypeListInner[] = {
    (const uint8_t *)"禁止",(const uint8_t *)"电压",(const uint8_t *)"停电时间",(const uint8_t *)"备电电量", NULL};
void *PduDownTypeList[] = { (void *)gPduDownTypeListInner };

// 通用 是/否
static const uint8_t *gPduYesNoListInner[] = { (const uint8_t *)"否",(const uint8_t *)"是", NULL };
void *PduYesNoList[] = { (void *)gPduYesNoListInner };

// 定时/免责时段选择（1~5）
static const uint8_t *gPduSlotListInner[] = {
    (const uint8_t *)"时段1",(const uint8_t *)"时段2",(const uint8_t *)"时段3",
    (const uint8_t *)"时段4",(const uint8_t *)"时段5", NULL};
void *PduSlotList[] = { (void *)gPduSlotListInner };

// ---- 屏1：配电单元设置（选路 + 该单元全部参数，原"单元参数"子屏已合并到此）----
uint8_t itemPduSetMenu(Display *_display)
{
    pPduSetMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_BUFF(20) = gPduMenuUnit;  // 选路状态存于 buff(20)，与下方参数(0~17)不冲突
    DISPLAY_ITEM(pPduSetMenu, (uint8_t *)"配电单元   %l", (void *)PduUnitList, ADDR8(DISPLAY_BUFF(20)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,          (uint8_t *)"配电名称   %l", (void *)PduNameList,     ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA); // PDU_CMD_NAME
    DISPLAY_ITEM(NULL,          (uint8_t *)"上电授权   %l", (void *)PduYesNoList,    ADDR8(DISPLAY_BUFF(1)), MODIFI_PARA); // PDU_CMD_AUTH
    DISPLAY_ITEM(NULL,          (uint8_t *)"单元用途   %l", (void *)PduUsageList,    ADDR8(DISPLAY_BUFF(2)), MODIFI_PARA); // PDU_CMD_USAGE
    DISPLAY_ITEM(NULL,          (uint8_t *)"下电类型   %l", (void *)PduDownTypeList, ADDR8(DISPLAY_BUFF(3)), MODIFI_PARA); // PDU_CMD_DOWN_TYPE
    DISPLAY_ITEM(NULL,          (uint8_t *)"供电截止   %d-%d-%d", ADDR8(DISPLAY_BUFF(4)), NULL, MODIFI_PARA); // 年(4,5)-月(6,7)-日(8,9) 均双字节 PDU_CMD_CUTOFF
    DISPLAY_ITEM(NULL,          (uint8_t *)"一次下电时间 %d分", ADDR8(DISPLAY_BUFF(14)), NULL, MODIFI_PARA); // (14,15) PDU_CMD_DOWN_TIME
    DISPLAY_ITEM(NULL,          (uint8_t *)"一次下电电压 %F.2V", ADDR8(DISPLAY_BUFF(16)), NULL, SCREEN_TWO_BYTE|MODIFI_PARA); // (16,17) PDU_CMD_DOWN_VOLT
    DISPLAY_ITEM(NULL,          (uint8_t *)"备电电量   %F.1kWh", ADDR8(DISPLAY_BUFF(10)), NULL, SCREEN_TWO_BYTE|MODIFI_PARA); // (10,11) PDU2_CMD_BATTKWH
    DISPLAY_ITEM(NULL,          (uint8_t *)"过流阈值   %F.2A",  ADDR8(DISPLAY_BUFF(12)), NULL, SCREEN_TWO_BYTE|MODIFI_PARA); // (12,13) PDU_CMD_OC_THD 过流保护阈值 0.01A
    DISPLAY_ITEM(NULL,          (uint8_t *)"定时时段设置", NULL, (uint8_t *)(&pPduTimingMenu),     NEXT_SCREEN);
    DISPLAY_ITEM(NULL,          (uint8_t *)"免责时段设置", NULL, (uint8_t *)(&pPduDisclaimerMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL,          (uint8_t *)"电量       %F.2kWh", ADDR8(DISPLAY_BUFF(22)), NULL, SCREEN_FOUR_BYTE|MODIFI_PARA); // (22~25) 京硅180AH本周期输出电量 kWh×100，仅下发不持久化
    DISPLAY_ITEM_END(NULL);
    return 0;
}

// ---- 屏3/4：定时/免责时段设置（选时段 + 该时段 使能/起始/时长）----
uint8_t itemPduTimingMenu(Display *_display)
{
    pPduTimingMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_BUFF(0) = gPduSlotIdx;  // 时段选择状态存于 buff(0)，与下方参数(1~5)不冲突
    DISPLAY_ITEM(pPduTimingMenu, (uint8_t *)"时段选择   %l", (void *)PduSlotList, ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,            (uint8_t *)"使能       %l", (void *)PduYesNoList, ADDR8(DISPLAY_BUFF(1)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,            (uint8_t *)"起始时间   %D时%D分", ADDR8(DISPLAY_BUFF(2)), NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL,            (uint8_t *)"时长       %d分", ADDR8(DISPLAY_BUFF(4)), NULL, MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

uint8_t itemPduDisclaimerMenu(Display *_display)
{
    pPduDisclaimerMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_BUFF(0) = gPduSlotIdx;  // 时段选择状态存于 buff(0)，与下方参数(1~5)不冲突
    DISPLAY_ITEM(pPduDisclaimerMenu, (uint8_t *)"时段选择   %l", (void *)PduSlotList, ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,               (uint8_t *)"使能       %l", (void *)PduYesNoList, ADDR8(DISPLAY_BUFF(1)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,               (uint8_t *)"起始时间   %D时%D分", ADDR8(DISPLAY_BUFF(2)), NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL,               (uint8_t *)"时长       %d分", ADDR8(DISPLAY_BUFF(4)), NULL, MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}


uint8_t  itemFirstDownElectricParaMenu(Display *_display, Item ** p)
{
	    *p = DISPLAY_ITEM_BUFF;
	    memset( ADDR8( DISPLAY_BUFF(0)),0,40);

	     DISPLAY_ITEM(*p,                            (uint8_t *)"下电模式   %l",    DownModeList, ADDR8( DISPLAY_BUFF(0)),  MODIFI_PARA);
	     DISPLAY_ITEM(NULL                          ,(uint8_t *)"下电电压   %F.2V",   ADDR8( DISPLAY_BUFF(2)),NULL,    SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL                          ,(uint8_t *)"下电时间   %dmin",   ADDR8( DISPLAY_BUFF(4)),NULL,                    MODIFI_PARA);
	     DISPLAY_ITEM(NULL                          ,(uint8_t *)"恢复电压   %F.2V",   ADDR8( DISPLAY_BUFF(6)),NULL,    SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL                          ,(uint8_t *)"下电电量   %F.1KWH",   ADDR8( DISPLAY_BUFF(8)),NULL,    SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM(NULL                          ,(uint8_t *)"下电容量   %F.1AH",   ADDR8( DISPLAY_BUFF(10)),NULL,    SCREEN_TWO_BYTE|MODIFI_PARA);
	     DISPLAY_ITEM_END(NULL);
       return 0;
}





uint8_t itemExternDownElectricParaMenu(Display *_display)
{
	      pExternDownElectricParaMenu = DISPLAY_ITEM_BUFF;
	      memset( ADDR8( DISPLAY_BUFF(0)),0,40);
	      DISPLAY_ITEM(pExternDownElectricParaMenu,(uint8_t *)"一次下电",    NULL, (uint8_t *)(&pFirstExternDownElectricParaMenu),  NEXT_SCREEN);
	      DISPLAY_ITEM(NULL                       ,(uint8_t *)"二次下电",    NULL, (uint8_t *)(&pSecondExternDownElectricParaMenu),  NEXT_SCREEN);
	      DISPLAY_ITEM(NULL                       ,(uint8_t *)"三次下电",    NULL, (uint8_t *)(&pThirdExternDownElectricParaMenu),   NEXT_SCREEN);
	      DISPLAY_ITEM(NULL                       ,(uint8_t *)"四次下电",    NULL, (uint8_t *)(&pFourthExternDownElectricParaMenu),  NEXT_SCREEN);
	      DISPLAY_ITEM(NULL                       ,(uint8_t *)"五次下电",    NULL, (uint8_t *)(&pFifthExternDownElectricParaMenu),   NEXT_SCREEN);

	      DISPLAY_ITEM_END(NULL);
        return 0;
}




const uint8_t *onOffDnList[] = {(const uint8_t *)"禁用", (const uint8_t *)"启用", NULL};

// 共用显示函数：定时/免责 各5字段 × 4组 = 20行
uint8_t itemExternDownElectricParaMenu_common(Display *_display, Item **p)
{
    *p = DISPLAY_ITEM_BUFF;
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 40);

    // 定时1: buf[0..4]
    DISPLAY_ITEM(*p,                          (uint8_t *)"定时1启用    %l",  OnOffDnArrayList, ADDR8(DISPLAY_BUFF(0)),  MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"定时1起点时  %Dh",  ADDR8(DISPLAY_BUFF(1)),  NULL,  MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"定时1起点分  %Dmin",ADDR8(DISPLAY_BUFF(2)),  NULL,  MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"定时1时长时  %Dh",  ADDR8(DISPLAY_BUFF(3)),  NULL,  MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"定时1时长分  %Dmin",ADDR8(DISPLAY_BUFF(4)),  NULL,  MODIFI_PARA);
    // 定时2: buf[5..9]
    DISPLAY_ITEM(NULL,                        (uint8_t *)"定时2启用    %l",  OnOffDnArrayList, ADDR8(DISPLAY_BUFF(5)),  MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"定时2起点时  %Dh",  ADDR8(DISPLAY_BUFF(6)),  NULL,  MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"定时2起点分  %Dmin",ADDR8(DISPLAY_BUFF(7)),  NULL,  MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"定时2时长时  %Dh",  ADDR8(DISPLAY_BUFF(8)),  NULL,  MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"定时2时长分  %Dmin",ADDR8(DISPLAY_BUFF(9)),  NULL,  MODIFI_PARA);
    // 免责1: buf[10..14]
    DISPLAY_ITEM(NULL,                        (uint8_t *)"免责1启用    %l",  OnOffDnArrayList, ADDR8(DISPLAY_BUFF(10)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"免责1起点时  %Dh",  ADDR8(DISPLAY_BUFF(11)), NULL,  MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"免责1起点分  %Dmin",ADDR8(DISPLAY_BUFF(12)), NULL,  MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"免责1时长时  %Dh",  ADDR8(DISPLAY_BUFF(13)), NULL,  MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"免责1时长分  %Dmin",ADDR8(DISPLAY_BUFF(14)), NULL,  MODIFI_PARA);
    // 免责2: buf[15..19]
    DISPLAY_ITEM(NULL,                        (uint8_t *)"免责2启用    %l",  OnOffDnArrayList, ADDR8(DISPLAY_BUFF(15)), MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"免责2起点时  %Dh",  ADDR8(DISPLAY_BUFF(16)), NULL,  MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"免责2起点分  %Dmin",ADDR8(DISPLAY_BUFF(17)), NULL,  MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"免责2时长时  %Dh",  ADDR8(DISPLAY_BUFF(18)), NULL,  MODIFI_PARA);
    DISPLAY_ITEM(NULL,                        (uint8_t *)"免责2时长分  %Dmin",ADDR8(DISPLAY_BUFF(19)), NULL,  MODIFI_PARA);

    DISPLAY_ITEM_END(NULL);
    return 0;
}



//Item *pCtrlDownElectricParaMenu = NULL;
//Item *pBaseDownElectricParaMenu = NULL;
//Item *pExternDownElectricParaMenu = NULL;

// ========== 运行记录/事件 中文名表（索引 = mon_id） ==========
const uint8_t *runMonNameTable[] = {
    (const uint8_t *)"系统电压",    // 0
    (const uint8_t *)"电池电流1",  // 1
    (const uint8_t *)"电池电流2",  // 2
    (const uint8_t *)"整流总电流", // 3
    (const uint8_t *)"光伏总电流", // 4

};




const uint8_t *eventMonNameTable[] = {
    (const uint8_t *)"系统状态",          // 0
    (const uint8_t *)"整流模块开关机",     // 1
    (const uint8_t *)"光伏模块开关机",     // 2
    (const uint8_t *)"RS485通信状态",     // 3
    (const uint8_t *)"CAN通信状态",       // 4
    (const uint8_t *)"休眠防振荡跳过",     // 5
    (const uint8_t *)"CAN总线错误",      // 6
    (const uint8_t *)"阈值未同步",       // 7
};

// 充电状态文本（值 0~5）
const uint8_t *chargeStatusText[] = {
    (const uint8_t *)"空闲",
    (const uint8_t *)"浮充",
    (const uint8_t *)"均充",
    (const uint8_t *)"测试",
    (const uint8_t *)"放电",
    (const uint8_t *)"故障",
    (const uint8_t *)"保持态",
};

// 通信状态文本
const uint8_t *commStatusText[] = {
    (const uint8_t *)"异常",
    (const uint8_t *)"正常",
};

// 开关机文本
const uint8_t *onoffText[] = {
    (const uint8_t *)"开机",
    (const uint8_t *)"关机",
};

// 事件来源文本
const uint8_t *eventSrcText[] = {
    (const uint8_t *)"用户",
    (const uint8_t *)"自动",
};




//监视记录设置
uint8_t itemRunMonSetMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 40);
    pRunMonSetMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pRunMonSetMenu, (uint8_t *)"采样间隔: %d s",
                 (uint8_t *)&g_sample_interval_s, NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"周期变量设置",
                 NULL, (uint8_t *)(&pMonVarSelMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL, (uint8_t *)"事件变量设置",
                 NULL, (uint8_t *)(&pEventVarSelMenu), NEXT_SCREEN);

    DISPLAY_ITEM_END(NULL);
    return 0;
}

const uint8_t *onoffList_mon[] = {(const uint8_t *)"禁用", (const uint8_t *)"启用", NULL};

//监视周期变量选择子页
uint8_t itemMonVarSelMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 20);
    DISPLAY_BUFF(0) = 1;

    pMonVarSelMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pMonVarSelMenu, (uint8_t *)"%O/$O",ADDR8(DISPLAY_BUFF(0)), NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",       ADDR(DISPLAY_BUFF(4)), ADDR8(DISPLAY_BUFF(8)), NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"使能: %l", OnoffRunMonList, ADDR8(DISPLAY_BUFF(10)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}

//监视事件变量选择子页
uint8_t itemEventVarSelMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 20);
    DISPLAY_BUFF(0) = 1;

    pEventVarSelMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pEventVarSelMenu, (uint8_t *)"%O/$O", ADDR8(DISPLAY_BUFF(0)), NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",                ADDR(DISPLAY_BUFF(4)), ADDR8(DISPLAY_BUFF(8)), NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"使能: %l",           OnoffRunMonList, ADDR8(DISPLAY_BUFF(10)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}


// ==================== 交流配电菜单 ====================
uint8_t itemACMenu(Display *_display)
{
	memset(ADDR8(DISPLAY_BUFF(0)), 0, 24);

	pACMenu = DISPLAY_ITEM_BUFF;
	DISPLAY_ITEM(pACMenu, (uint8_t *)"A相 %F.1V  %F.1W",  ADDR8(DISPLAY_BUFF(0)),  NULL, SCREEN_TWO_BYTE);
	DISPLAY_ITEM(NULL,     (uint8_t *)"B相 %F.1V  %F.1W",  ADDR8(DISPLAY_BUFF(4)),  NULL, SCREEN_TWO_BYTE);
	DISPLAY_ITEM(NULL,     (uint8_t *)"C相 %F.1V  %F.1W",  ADDR8(DISPLAY_BUFF(8)),  NULL, SCREEN_TWO_BYTE);
	DISPLAY_ITEM(NULL,     (uint8_t *)"A相电流 %F.2A     ",   ADDR8(DISPLAY_BUFF(12)), NULL, SCREEN_TWO_BYTE);
	DISPLAY_ITEM(NULL,     (uint8_t *)"B相电流 %F.2A     ",   ADDR8(DISPLAY_BUFF(14)), NULL, SCREEN_TWO_BYTE);
	DISPLAY_ITEM(NULL,     (uint8_t *)"C相电流 %F.2A     ",   ADDR8(DISPLAY_BUFF(16)), NULL, SCREEN_TWO_BYTE);
	DISPLAY_ITEM(NULL,     (uint8_t *)"频率 %F.1Hz     ",     ADDR8(DISPLAY_BUFF(18)), NULL, SCREEN_TWO_BYTE);
	DISPLAY_ITEM(NULL,     (uint8_t *)"总电能 %F.1kWh",       ADDR(DISPLAY_BUFF(20)), NULL, SCREEN_FOUR_BYTE);
	DISPLAY_ITEM_END(NULL);

	return 0;
}

// ==================== 智能空开菜单 ====================
static const uint8_t *gJinGuiRouteListInner[] = {
    (const uint8_t *)"第1路",  (const uint8_t *)"第2路",  (const uint8_t *)"第3路",
    (const uint8_t *)"第4路",  (const uint8_t *)"第5路",  (const uint8_t *)"第6路",
    (const uint8_t *)"第7路",  (const uint8_t *)"第8路",  (const uint8_t *)"第9路",
    (const uint8_t *)"第10路", (const uint8_t *)"第11路", (const uint8_t *)"第12路", NULL};
static const uint8_t *gJinGuiOnlineListInner[] = {(const uint8_t *)"离线", (const uint8_t *)"在线", NULL};
static const uint8_t *gJinGuiSwitchListInner[] = {(const uint8_t *)"合闸", (const uint8_t *)"分闸", NULL};
/* 外层 void* 包装：框架按 void*[] 解引用（先取[0]得内层列表再按值索引）。
   与 usbUpgradeStateList 完全一致，否则会把字符串指针当列表指针二次解引用导致 HardFault。 */
void *gJinGuiRouteList[]  = { (void *)gJinGuiRouteListInner };
void *gJinGuiOnlineList[] = { (void *)gJinGuiOnlineListInner };
void *gJinGuiSwitchList[] = { (void *)gJinGuiSwitchListInner };

uint8_t itemJinGuiMenu(Display *_display) // 智能空开
{
    pJinGuiMenu = DISPLAY_ITEM_BUFF;
    // 进入菜单时默认第 1 路，避免复用 DISPLAY_BUFF(0)=1 残留其它菜单/上次的脏值导致跳路。

	   DISPLAY_BUFF(0) = 0;
    /* 第 1 行：分路选择（%l 显示当前路名，列表放第3参数，值放第4参数，值由 JinGuiMenuActiv 按上下键写入 DISPLAY_BUFF(0)） */
    DISPLAY_ITEM(pJinGuiMenu, (uint8_t *)"分路选择   %l",  (void *)gJinGuiRouteList, ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    /* 以下为实时数据（由 JinGuiMenuActiv 填充 DISPLAY_BUFF） */
    DISPLAY_ITEM(NULL, (uint8_t *)"在线状态   %l",  (void *)gJinGuiOnlineList, ADDR8(DISPLAY_BUFF(1)), NULL);
    DISPLAY_ITEM(NULL, (uint8_t *)"分/合闸    %l",  (void *)gJinGuiSwitchList, ADDR8(DISPLAY_BUFF(2)), NULL);
    DISPLAY_ITEM(NULL, (uint8_t *)"电压       %F.2V",  ADDR8(DISPLAY_BUFF(3)), NULL, SCREEN_TWO_BYTE);
    DISPLAY_ITEM(NULL, (uint8_t *)"电流       %F.1A",  ADDR8(DISPLAY_BUFF(5)), NULL, SCREEN_TWO_BYTE);
    DISPLAY_ITEM(NULL, (uint8_t *)"功率       %F.2kW", ADDR8(DISPLAY_BUFF(7)), NULL, SCREEN_TWO_BYTE);
    DISPLAY_ITEM(NULL, (uint8_t *)"电能       %G.2kWh", ADDR8(DISPLAY_BUFF(9)), NULL, SCREEN_TWO_BYTE);
    DISPLAY_ITEM(NULL, (uint8_t *)"过流阈值   %F.2A",  ADDR8(DISPLAY_BUFF(11)), NULL, SCREEN_TWO_BYTE); // (11,12) 空开3005H读回值 0.01A
    DISPLAY_ITEM_END(NULL);

    return 0;
}

// ==================== 用户配电菜单 ====================
// 导航列表：中国移动/中国联通/中国电信/广电/行业外客户/铁塔自用/光伏
static const uint8_t *gUserRouteListInner[] = {
    (const uint8_t *)"中国移动", (const uint8_t *)"中国联通", (const uint8_t *)"中国电信",
    (const uint8_t *)"广电",     (const uint8_t *)"行业外客户", (const uint8_t *)"铁塔自用",
    (const uint8_t *)"光伏", NULL};
void *gUserRouteList[] = { (void *)gUserRouteListInner };

uint8_t itemUserPduMenu(Display *_display) // 用户配电
{
    pUserPduMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_BUFF(0) = gUserPduIdx;   // 导航索引暂存（0~6），避免残留脏值
    /* 第 1 行：导航选择，%l 显示当前用户类型 */
    DISPLAY_ITEM(pUserPduMenu, (uint8_t *)"导航选择   %l", (void *)gUserRouteList, ADDR8(DISPLAY_BUFF(0)), MODIFI_PARA);
    /* 第 2 行：用户电流 = 归类分路的电流总和（0.1A） */
    DISPLAY_ITEM(NULL, (uint8_t *)"用户电流   %F.1A",   ADDR8(DISPLAY_BUFF(1)), NULL, SCREEN_TWO_BYTE);
    /* 第 3 行：用户电量 = 归类分路的电量总和（kWh×100，%G.2 显示 2 位小数） */
    DISPLAY_ITEM(NULL, (uint8_t *)"用户电量   %G.2kWh", ADDR8(DISPLAY_BUFF(3)), NULL, SCREEN_FOUR_BYTE);
    DISPLAY_ITEM_END(NULL);

    return 0;
}

// 名称表访问：供 UserPduActiv 按关键字归类（pdu 配电名称索引需 -1 才对应本表下标）
const uint8_t* MainPduGetName(uint8_t nameIdx)
{
    if (nameIdx >= sizeof(gPduNameListInner)/sizeof(gPduNameListInner[0])) return NULL;
    return gPduNameListInner[nameIdx];
}

// 按配电名称关键字归类：0=中国移动 1=中国联通 2=中国电信 3=广电 4=行业外客户 5=铁塔自用 6=光伏
// 注意：pdu 配电名称(name_)为协议值 1~N，需 -1 才对上名称表下标。
uint8_t UserPduClassify(uint8_t unit)
{
    if (unit >= PDU_UNIT_COUNT) return 4;                   // 越界归入行业外客户
    float v = 0;
    gPdu[unit].GetParamByCmd(PDU_CMD_NAME, &v);             // 名称协议值(1~52)
    if (v <= 0) return 4;                                   // 未设置
    const uint8_t *n = MainPduGetName((uint8_t)((uint8_t)v - 1));
    if (n == NULL) return 4;
    if (strstr((const char *)n, "移动") != NULL) return 0;
    if (strstr((const char *)n, "联通") != NULL) return 1;
    if (strstr((const char *)n, "电信") != NULL) return 2;
    if (strstr((const char *)n, "广电") != NULL) return 3;
    if (strstr((const char *)n, "铁塔") != NULL) return 5;
    if (strstr((const char *)n, "光伏") != NULL) return 6;
    return 4;                                               // 不含上述字样 → 行业外客户
}

// 注意：保留在 MenuItem.cpp 中，因为需要 paraSubNameTable 的完整定义做 sizeof
// ========== 系统级/整机事件名表（OPLOG_NS_SYS）==========
// 事件 ID 定义在 Drivers/BSP/ParaLog/ParaLog.h 的 SysOpLogId（纯 ASCII 日志域头文件，
// 写入侧 MenuActive.cpp 与这里都要用）。
// 背景：参数导入这类事件"没有实体参数"，原先借用主参数空间的 78/79/80 号，
//       其中 79/80 与 DO_DOWN_CH3_PARA1 / DO_DOWN_CH3_PARA2 撞号；
//       改用独立命名空间后彻底解耦（ID 从 1 起即可，不必再挤进参数 ID 中段）。
//
// 系统级事件名表（索引 = SysOpLogId）
const uint8_t *sysOpLogNameTable[][4] = {
    /*0*/ {NULL, NULL, NULL, NULL},
    /*1*/ {(const uint8_t *)"错峰参数导入",     NULL, NULL, NULL},
    /*2*/ {(const uint8_t *)"Parafat参数导入",  NULL, NULL, NULL},
    /*3*/ {(const uint8_t *)"配电单元参数导入", NULL, NULL, NULL},
    /*4*/ {(const uint8_t *)"电池1 SOC重置",    NULL, NULL, NULL},
    /*5*/ {(const uint8_t *)"电池2 SOC重置",    NULL, NULL, NULL},
    /*6*/ {(const uint8_t *)"电池3 SOC重置",    NULL, NULL, NULL},
    /*7*/ {(const uint8_t *)"电池4 SOC重置",    NULL, NULL, NULL},
    /*8*/ {(const uint8_t *)"电池1 SOH重置",    NULL, NULL, NULL},
    /*9*/ {(const uint8_t *)"电池2 SOH重置",    NULL, NULL, NULL},
    /*10*/{(const uint8_t *)"电池3 SOH重置",    NULL, NULL, NULL},
    /*11*/{(const uint8_t *)"电池4 SOH重置",    NULL, NULL, NULL},
};

const uint8_t* SysOpLog_GetName(uint8_t id, uint8_t pos)
{
    if (pos > 3) pos = 0;
    if (id >= sizeof(sysOpLogNameTable)/sizeof(sysOpLogNameTable[0])) return NULL;
    return sysOpLogNameTable[id][pos];
}


const uint8_t* MainOpLog_GetName(uint8_t id, uint8_t pos)
{
    if (pos > 3) pos = 0;
    if (id >= sizeof(paraSubNameTable)/sizeof(paraSubNameTable[0])) return NULL;
    return paraSubNameTable[id][pos];
}


