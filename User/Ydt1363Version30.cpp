#include  "InitAllFunAndPara.h"
#include "./BSP/PARAFAT/Cparafat.h"
#include "AlarmConfig.h"
#include "PbBatteryManager.h"
#include "./BSP/CANRULELN/canruleln.h"
#include "DoConfig.h"
#include  "PeakShavingManager.h"   // gPeakShaving (错峰使能状态)
#include  "PowerDistribution/PowerDistributionUnit.h"  // gPdu[] / PDU_CMD_DOWN_TYPE (BEH 统一下电类型)
#include  "JinGuiSwitch/JinGuiSwitch.h"               // gJinGuiData[] (E241 租户电流/电量)
#include  "MenuItem/MenuItemCore.h"                    // UserPduClassify() 用户归类(与租户索引一致)
#include  "SysVersion.h"                               // SYS_COLLECTOR_NAME / SYS_VER_* (E1A1 系统信息)

/* ================================================================
   YDT1363 协议 V3.0（VER=30H）处理实现
   ----------------------------------------------------------------
   说明：
   - V3.0 帧结构与 V2.2 完全一致（SOI+VER+ADR+CID1+CID2+LENGTH+
     COMMAND_INFO+CHKSUM+EOI），CID 编码规则相同，故底层解析/打包
     (CYDT1363) 完全复用，无需改动。
   - V3.0 各命令的 DATA_INFO 内容与 V2.2 存在差异，因此各 CID 处理
     函数必须独立实现（不可复用 Ydt_Vsion22::*）。
   - 本文件为 V3.0 骨架：已建立全部 CID 占位函数与映射表，
     内部按协议填充。映射表在 InitAllFunAndPara.cpp 的版本路由表中启用。
   ================================================================ */

/* 与 V2.2 保持一致的业务常量（如 V3.0 有变化，在各函数内单独处理） */
#define _NORMAL 0
#define _HIGH 2
#define _LOW  1
#define _LACK 3
#define _FUSE_BREAK 3
#define _FUSU_BREAK 4
#define _LIGHTNING_FAULT 0xE1
#define _AC_OFF 0xE0
#define _DOWN_ELECR 0x80

namespace Ydt_Vsion30 {

/* ---------------- CID1=40H 交流配电部分 ---------------- */

/* 获取模拟量量化数据（浮点数） —— V3.0 版
   DATA_INFO 结构（单屏单路：M=1, N=1）：
     (command_group==0xFF 时) 交流屏数量 M (1字节)
      本屏交流配电数量 N (1字节)
      输入相电压 L1/L2/L3 (各4字节, 浮点)
      交流输入频率 (4字节)
      铁塔自定义字段数量 a=1 (1字节)
      交流总电量 (4字节)
      厂家自定义字段数量 b=0 (1字节)
      交流屏输出电流 L1/L2/L3 (各4字节) —— 位于每屏数据末尾
   注：与 V2.2 的扁平结构不同（V3.0 分层：M屏 × N路），且 V3.0 无功率/油机/燃料字段。 */
bool ydt4041(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }

    pDev->SetDataFlag();

    /* 多屏请求：返回交流屏数量 M（V3.0差异: 本机为单屏，固定M=1） */
    if (command_group == 0xFF) {
        pDev->SetOneByteData(1);   // 交流屏数量 M（本机单屏）
    }

    /* ---- 第 1 屏数据 ---- */
    /* V3.0差异: 本机为单屏单路，固定N=1，未做多路遍历 */
    pDev->SetOneByteData(1);       // 本屏交流配电数量 N

    /* 第 1 路交流配电遥测（表格A6-5） */
    pDev->SetFourByteData((float)gmoduleAC->Vac[0] / 10);   // 输入相电压 L1
    pDev->SetFourByteData((float)gmoduleAC->Vac[1] / 10);   // 输入相电压 L2
    pDev->SetFourByteData((float)gmoduleAC->Vac[2] / 10);   // 输入相电压 L3
    pDev->SetFourByteData((float)gmoduleAC->fqr / 10);      // 交流输入频率
    pDev->SetOneByteData(1);                                // 铁塔自定义字段数量 a = 1
    pDev->SetFourByteData((float)gmoduleAC->totalEnergy / 10); // 交流总电量(0.1kWh -> kWh)
    pDev->SetOneByteData(0);                                // 厂家自定义字段数量 b = 0

    /* 本屏末尾：交流屏输出电流 L1/L2/L3 */
    pDev->SetFourByteData((float)gmoduleAC->Iac[0] / 100);  // 交流屏输出电流 L1
    pDev->SetFourByteData((float)gmoduleAC->Iac[1] / 100);  // 交流屏输出电流 L2
    pDev->SetFourByteData((float)gmoduleAC->Iac[2] / 100);  // 交流屏输出电流 L3

    return true;
}

/* 获取开关输入状态 —— V3.0 版
   DATA_INFO = DATA_FLAG + RUN_STATE：
     (command_group==0xFF 时) 交流屏数量 M (1字节)
      一屏遥信(表格A6-9)：监测的输出开关数量 N(1) + 交流输出空开状态(1)
                          + 铁塔自定义字段数量 a=1(1) + 自定义字节(系统供电方式,1)
                          + 厂家自定义字段数量 b=0(1)
   开关状态：0x00闭合 / 0x01断开 / 0x02未配置
   系统供电方式：00市电1 / 01市电2(油机) / 02电池 / 03太阳能 */
bool ydt4043(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }

    /* V3.0差异: 本工程无"油机/太阳能"概念，系统供电方式仅能区分 市电(00)/电池(02)，
       无法产生 V3.0 的 01市电2(油机)/03太阳能；按电池放电状态判定。 */
    const uint8_t mode = gBatteryManager.GetPbBatteryManagerChargeStatus();
    const uint8_t supplyMode = ((mode == TestStatus) || (mode == DisChargeStatus)) ? 0x02 : 0x00;

    pDev->SetDataFlag();

    if (command_group == 0xFF) {
        pDev->SetOneByteData(1);   // 交流屏数量 M（本机单屏）
    }

    /* 一屏遥信（表格A6-9） */
    /* V3.0差异: 本机单屏单路，固定N=1 */
    pDev->SetOneByteData(1);           // 监测的输出开关数量 N
    /* V3.0差异: 本工程暂无"交流输出空开状态"数据项, 填0(00闭合)待处理 */
    pDev->SetOneByteData(0x00);        // 交流输出空开状态
    pDev->SetOneByteData(1);           // 铁塔自定义字段数量 a = 1
    pDev->SetOneByteData(supplyMode);  // 自定义字节：系统供电方式
    pDev->SetOneByteData(0);           // 厂家自定义字段数量 b = 0

    return true;
}

/* 获取告警状态 —— V3.0 版
   DATA_INFO = DATA_FLAG + WARN_STATE：
     (command_group==0xFF 时) 交流配电屏数量 M (1字节)
      一屏告警(表格A6-13)：本屏交流配电数量 N(1)
        + 第1..N路告警(表格A6-14, 每路10字节)
        + 输出电流 L1/L2/L3(各1字节, 00正常/02高于上限)
   一路告警(表格A6-14) 10 字节：
      1 输入线/相电压L1  2 输入线/相电压L2  3 输入线/相电压L3  4 输入频率
      5 监测熔丝/开关数量L  6 交流输出熔丝/空开断(1*L)  7 交流避雷器异常
      8 铁塔自定义字段数量 a=2  9 交流输入主空开/熔丝断  10 交流停电
      11 厂家自定义字段数量 b=0
   告警字节：00正常 01低于下限 02高于上限 03缺相 04熔丝断 05开关断开/损坏 E0停电 E1防雷器坏 */
bool ydt4044(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }

    /* 三相电压告警 */
    uint8_t vL1 = AcVoltAlarmTriggerBitmap.CheckBit(A_HIGH) ? _HIGH :
                  AcVoltAlarmTriggerBitmap.CheckBit(A_LOW)  ? _LOW  :
                  AcVoltAlarmTriggerBitmap.CheckBit(A_LACK) ? _LACK : _NORMAL;
    uint8_t vL2 = AcVoltAlarmTriggerBitmap.CheckBit(B_HIGH) ? _HIGH :
                  AcVoltAlarmTriggerBitmap.CheckBit(B_LOW)  ? _LOW  :
                  AcVoltAlarmTriggerBitmap.CheckBit(B_LACK) ? _LACK : _NORMAL;
    uint8_t vL3 = AcVoltAlarmTriggerBitmap.CheckBit(C_HIGH) ? _HIGH :
                  AcVoltAlarmTriggerBitmap.CheckBit(C_LOW)  ? _LOW  :
                  AcVoltAlarmTriggerBitmap.CheckBit(C_LACK) ? _LACK : _NORMAL;

    /* 频率告警 */
    uint8_t vFqr = AcVoltAlarmTriggerBitmap.CheckBit(FQR_HIGH) ? _HIGH :
                   AcVoltAlarmTriggerBitmap.CheckBit(FQR_LOW)  ? _LOW  : _NORMAL;

    /* 避雷器告警 */
    uint8_t vLightning = CheckDiAlarm(MONITOR_LIGHTNING_PROTECTION) ? _LIGHTNING_FAULT : _NORMAL;

    /* 交流停电告警 */
    uint8_t vAcOff = AcVoltAlarmTriggerBitmap.CheckBit(AC_OFF) ? _AC_OFF : _NORMAL;

    pDev->SetDataFlag();

    if (command_group == 0xFF) {
        pDev->SetOneByteData(1);       // 交流配电屏数量 M
    }

    /* V3.0差异: 本机单屏单路，固定N=1 */
    pDev->SetOneByteData(1);           // 本屏交流配电数量 N

    /* 第 1 路告警（表格A6-14，10 字节） */
    pDev->SetOneByteSwitchStatus(vL1, 1);        // 1 输入线/相电压 L1
    pDev->SetOneByteSwitchStatus(vL2, 1);        // 2 输入线/相电压 L2
    pDev->SetOneByteSwitchStatus(vL3, 1);        // 3 输入线/相电压 L3
    pDev->SetOneByteSwitchStatus(vFqr, 1);       // 4 输入频率
    /* V3.0差异: 本工程暂无"交流输出熔丝/空开"数据项, 按1路固定填1 */
    pDev->SetOneByteData(1);                     // 5 监测熔丝/开关数量 L
    /* V3.0差异: 本工程暂无"交流输出熔丝/空开断"数据项, 填0(正常)待处理 */
    pDev->SetOneByteSwitchStatus(_NORMAL, 1);    // 6 交流输出熔丝/空开断
    pDev->SetOneByteSwitchStatus(vLightning, 1); // 7 交流避雷器异常
    pDev->SetOneByteData(2);                     // 8 铁塔自定义字段数量 a = 2
    /* V3.0差异: 本工程暂无"交流输入主空开/熔丝断"数据项, 填0(正常)待处理 */
    pDev->SetOneByteSwitchStatus(_NORMAL, 1);    // 9 交流输入主空开/熔丝断
    pDev->SetOneByteSwitchStatus(vAcOff, 1);     // 10 交流停电
    pDev->SetOneByteData(0);                     // 11 厂家自定义字段数量 b = 0

    /* 本屏末尾：输出电流 L1/L2/L3（00正常 / 02高于上限） */
    /* V3.0差异: 本工程暂无"交流屏输出电流告警"数据项, 填0(正常)待处理 */
    pDev->SetOneByteSwitchStatus(_NORMAL, 1);    // 输出电流 L1
    pDev->SetOneByteSwitchStatus(_NORMAL, 1);    // 输出电流 L2
    pDev->SetOneByteSwitchStatus(_NORMAL, 1);    // 输出电流 L3

    return true;
}

/* 获取参数（浮点数） —— V3.0 版
   DATA_INFO = DATAF（表格A6-17 交流配电部分参数）：
     交流电压高阈值(80H,4) 交流电压低阈值(81H,4) 交流电流高阈值(82H,4)
     交流输入频率上限(83H,4) 交流输入频率下限(84H,4)
     铁塔自定义字段数量 a=1(1) 油机额定功率(A0H,4) 厂家自定义字段数量 b=0(1)
   注：本命令(46H 获取参数)协议未定义 DATA_FLAG，DATA_INFO 直接由 DATAF 组成，
       不发送数据标志字节（与 V2.2 实现一致）；多发 1 字节会使上位机整体错位。 */
bool ydt4046(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    pDev->SetFourByteData((float)acOverVoltThd.threshold / 10);   // 交流电压高阈值(80H)
    pDev->SetFourByteData((float)acUnderVoltThd.threshold / 10);  // 交流电压低阈值(81H)
    pDev->SetFourByteData((float)OverInPutCurThd.threshold / 10); // 交流电流高阈值(82H)
    pDev->SetFourByteData((float)acOverFrqThd.threshold / 10);    // 交流输入频率上限(83H)
    pDev->SetFourByteData((float)acUnderFrqThd.threshold / 10);   // 交流输入频率下限(84H)
    pDev->SetOneByteData(1);                                      // 铁塔自定义字段数量 a = 1
    /* V3.0差异: 本工程暂无"油机额定功率"数据项, 填0待处理(协议4字节) */
    pDev->SetFourByteData(0);                                     // 油机额定功率(A0H)
    pDev->SetOneByteData(0);                                      // 厂家自定义字段数量 b = 0

    return true;
}

/* 设定参数（浮点数） —— V3.0 版
   COMMAND_INFO = COMMAND_TYPE(1字节) + DATAF
   支持类型（表格A6-17）：80H交流电压高 81H交流电压低 82H交流电流高
                        83H频率上限 84H频率下限；其它类型 -> RTN=05H(命令类型错) */
bool ydt4048(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t  cmd_type = 0;
    uint32_t cmd_dat  = 0;

    if (!pDev->GetCommandType(&cmd_type)) {   // COMMAND_TYPE
        return false;
    }
    if (!pDev->GetCommandData(&cmd_dat)) {    // DATAF
        return false;
    }

    uint16_t tmp16dat = 0;
    if (cmd_type == 0x80) {                   // 交流电压高阈值
        tmp16dat = *((float*)&cmd_dat) * 10;
        SetAlarmPara(SET_OVER_AC_VOLT, tmp16dat);
    } else if (cmd_type == 0x81) {            // 交流电压低阈值
        tmp16dat = *((float*)&cmd_dat) * 10;
        SetAlarmPara(SET_LOW_AC_VOLT, tmp16dat);
    } else if (cmd_type == 0x82) {            // 交流电流高阈值
        tmp16dat = *((float*)&cmd_dat) * 10;
        OverInPutCurThd.threshold = tmp16dat;
    } else if (cmd_type == 0x83) {            // 交流输入频率上限
        tmp16dat = *((float*)&cmd_dat) * 10;
        SetAlarmPara(SET_OVER_AC_FRQ, tmp16dat);
    } else if (cmd_type == 0x84) {            // 交流输入频率下限
        tmp16dat = *((float*)&cmd_dat) * 10;
        SetAlarmPara(SET_LOW_AC_FRQ, tmp16dat);
    } else {                                  // 无效命令类型
        pDev->SetInvalidCode(5);
    }

    return true;
}

/* ---------------- CID1=41H 整流模块 ---------------- */

/* 获取整流模块模拟量（浮点数） —— V3.0 版（表格A7-3/A7-4）
   DATAF：整流模块输出电压(4,V) + 监控模块数量 M(1)
          + 每模块{ 输出电流(4,A) + 铁塔自定义a=1(1) + 机内温度(4) + 厂家自定义b=0(1) }
   注：本命令 V3.0 所需数据项(输出电压/输出电流/机内温度)本工程均有，无缺失字段。 */
bool ydt4141(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    pDev->SetDataFlag();
    pDev->SetFourByteData((float)BattVolt / 100);           // 整流模块输出电压(V)
    pDev->SetOneByteData(gRecMange->moduleMaxCount);        // 监控的整流模块数量 M

    for (uint8_t i = 0; i < gRecMange->moduleMaxCount; i++) {
        pDev->SetFourByteData((float)gRecData[i]._Io / 100);   // 模块输出电流(A)
        pDev->SetOneByteData(1);                               // 铁塔自定义字段数量 a = 1
        pDev->SetFourByteData((float)gRecData[i]._Temp / 100); // 整流模块机内温度
        pDev->SetOneByteData(0);                               // 厂家自定义字段数量 b = 0
    }

    return true;
}

/* 获取整流模块开关输入状态 —— V3.0 版（表格A7-7/A7-8）
   RUN_STATE：整流模块数量 M(1) + 每模块{ 关机(1) + 限流(1) + 充电状态(1)
              + 铁塔a=1(1) + 防盗(1) + 厂家b=0(1) }
   关机:00否/01是; 限流:00限流/01不限流; 充电:00浮充/01均充/02测试; 防盗:00开启/01关闭 */
bool ydt4143(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    const uint8_t mode = gBatteryManager.GetPbBatteryManagerChargeStatus();
    const uint8_t chargeStatus = mode > 0 ? mode - 1 : 0;   // 充电状态

    pDev->SetDataFlag();
    pDev->SetOneByteData(gRecMange->moduleMaxCount);        // 整流模块数量 M

    for (uint8_t i = 0; i < gRecMange->moduleMaxCount; i++) {
        pDev->SetOneByteData(gRecData[i]._onoff);                                        // 关机
        pDev->SetOneByteSwitchStatus(1, ((gRecData[i]._warnstatus & LIMIT_I_MODE) == 0)); // 限流(00限流/01不限流)
        pDev->SetOneByteData(chargeStatus);                                              // 充电状态
        pDev->SetOneByteData(1);                                                         // 铁塔自定义字段数量 a = 1
        /* V3.0差异: 本工程暂无"整流模块防盗"数据项, 填0待处理(协议1字节) */
        pDev->SetOneByteData(0);                                                         // 整流模块防盗
        pDev->SetOneByteData(0);                                                         // 厂家自定义字段数量 b = 0
    }

    return true;
}

/* 获取整流模块告警信息 —— V3.0 版（表格A7-11/A7-12）
   WARN_STATE：整流模块数量 M(1) + 每模块{ 整流模块故障(1) + 铁塔a=2(1)
               + 整流模块通讯断(1) + 整流模块未鉴权告警(1) + 厂家b=0(1) } */
bool ydt4144(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    pDev->SetDataFlag();
    pDev->SetOneByteData(gRecMange->moduleMaxCount);        // 整流模块数量 M

    for (uint8_t i = 0; i < gRecMange->moduleMaxCount; i++) {
        pDev->SetOneByteSwitchStatus(1, ((gRecData[i]._warnstatus & MODULE_FAULT) != 0)); // 整流模块故障
        pDev->SetOneByteData(2);                                                          // 铁塔自定义字段数量 a = 2
        pDev->SetOneByteSwitchStatus(1, ((gRecMange->moduleCommStatus & ((uint32_t)1 << i)) == 0)); // 通讯断
        /* V3.0差异: 本工程暂无"整流模块鉴权"机制, 填0(00正常)待处理(协议1字节) */
        pDev->SetOneByteSwitchStatus(1, 0);                                               // 整流模块未鉴权告警
        pDev->SetOneByteData(0);                                                          // 厂家自定义字段数量 b = 0
    }

    return true;
}

/* 整流模块遥控 —— V3.0 版（表格A7-13/A7-14）
   COMMAND_INFO = COMMAND_TYPE(1) + COMMAND_ID(1)
   10H均充 1FH浮充 11H测试 20H开模块 2FH关模块 30H防盗开启 3FH防盗关闭 12H解锁 */
bool ydt4145(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t cmd_type = 0;
    uint8_t cmd_id = 0;

    if (!pDev->GetCommandType(&cmd_type)) {          // COMMAND_TYPE
        return false;
    }
    if (!pDev->GetCommandType(&cmd_id, true)) {      // COMMAND_ID
        return false;
    }

    if (cmd_type == 0x10) {                          // 转均充
        gBatteryManager.ChangeWorkMode(EnterToEqual);
    } else if (cmd_type == 0x1F) {                   // 转浮充
        ChargeStatus_E status = gBatteryManager.GetPbBatteryManagerChargeStatus();
        if (status == EqualStatus) gBatteryManager.ChangeWorkMode(ExitFromEqual);
        else if (status == TestStatus) gBatteryManager.ChangeWorkMode(ExitFromTest);
    } else if (cmd_type == 0x11) {                   // 转测试
        gBatteryManager.ChangeWorkMode(EnterToTest);
    } else if (cmd_type == 0x20) {                   // 开整流模块
        if ((cmd_id > gRecMange->moduleMaxCount) || (cmd_id == 0)) {
            pDev->SetInvalidCode(6);
        } else {
            gRecData[cmd_id - 1]._setonff = 0;
            gRecMange->onoffSrcBitmap &= ~(1u << (cmd_id - 1));   // 用户主动
        }
    } else if (cmd_type == 0x2F) {                   // 关整流模块
        if ((cmd_id > gRecMange->moduleMaxCount) || (cmd_id == 0)) {
            pDev->SetInvalidCode(6);
        } else {
            gRecData[cmd_id - 1]._setonff = 1;
            gRecMange->onoffSrcBitmap &= ~(1u << (cmd_id - 1));   // 用户主动
        }
    } else if (cmd_type == 0x30) {                   // 整流模块防盗开启（全部）
        /* V3.0差异: 本工程暂无"整流模块防盗"数据项/接口, 无操作待处理 */
    } else if (cmd_type == 0x3F) {                   // 整流模块防盗关闭（全部）
        /* V3.0差异: 本工程暂无"整流模块防盗"数据项/接口, 无操作待处理 */
    } else if (cmd_type == 0x12) {                   // 整流模块解锁
        if ((cmd_id > gRecMange->moduleMaxCount) || (cmd_id == 0)) {
            pDev->SetInvalidCode(6);
        } else {
            /* V3.0差异: 本工程暂无"整流模块鉴权/解锁"机制, 无操作待处理 */
        }
    } else {                                         // 无效命令
        pDev->SetInvalidCode(6);
    }

    return true;
}

/* ===== 模块信息读取公用（铁塔自定义 41H/85H 整流、43H/86H 太阳能） ===== */

/* 输出 len 字节 ASCII 字段（协议规定"不足的字节以 20H 填入"）：
   str 为以 '\0' 结尾的字符串；工程暂无该项数据时传 NULL，整段填 20H(空格)；
   超过 len 的部分截断。 */
static void setAsciiPad(CYDT1363* pDev, const char* str, uint8_t len)
{
    uint8_t i = 0;
    if (str != NULL) {
        while ((i < len) && (str[i] != '\0')) {
            pDev->SetOneByteData((uint8_t)str[i]);
            i++;
        }
    }
    while (i < len) {
        pDev->SetOneByteData(0x20);     // 空格填充
        i++;
    }
}

/* 20 字节 ASCII 字段（模块信息用：软件版本/型号/序列号/生产日期） */
static void setAscii20(CYDT1363* pDev, const char* str)
{
    setAsciiPad(pDev, str, 20);
}

/* 输出 20 字节"模块序列号"字段：取雷能 CAN 读序列号响应的 48 位序列号
   （st_snH 高16位 + st_snL 低32位），格式化为 12 位大写 16 进制 ASCII（如 0A1B2C3D4E5F），
   其余字节由 setAscii20 以 20H 填充。
   list  ：整流用 glnRulebuf / 太阳能用 glnRulebufdc（CAN 序列号链表）
   idx   ：模块 0 基索引（对应 CAN 地址 idx+1，与 gRecData[]/gPvData[] 下标一致）
   找不到该地址的节点、或节点未使用（snH/snL 全为 0）时按"无该数据"整段填 20H。 */
static void setModuleSnAscii20(CYDT1363* pDev, LeiNengSN* list, uint8_t idx)
{
    static const char hexdig[] = "0123456789ABCDEF";
    char    buf[13];
    uint8_t found = 0;

    for (LeiNengSN* p = list; p != NULL; p = p->st_pNext) {
        if ((p->st_addr == (uint8_t)(idx + 1)) && ((p->st_snH != 0u) || (p->st_snL != 0u))) {
            for (uint8_t i = 0; i < 4; i++) {
                buf[i] = hexdig[((uint32_t)p->st_snH >> ((3u - i) * 4u)) & 0x0Fu];
            }
            for (uint8_t i = 0; i < 8; i++) {
                buf[4 + i] = hexdig[(p->st_snL >> ((7u - i) * 4u)) & 0x0Fu];
            }
            buf[12] = '\0';
            found = 1;
            break;
        }
    }

    setAscii20(pDev, found ? buf : NULL);
}

/* 一个整流模块信息块（表格A7-19，b=0 时共 81 字节）：
   软件版本(20) + 型号(20) + 序列号(20) + 厂家自定义信息字段数量b=0(1) + 生产日期(20)
   数据源：序列号取雷能 CAN 的 48 位序列号转 12 位大写16进制 ASCII；
           软件版本/型号/生产日期工程暂无来源，按协议以 20H 填充。 */
static void setRecModuleInfoBlock(CYDT1363* pDev, uint8_t idx)
{
    setAscii20(pDev, NULL);                          // 整流模块软件版本（暂无数据源）
    setAscii20(pDev, NULL);                          // 整流模块型号（暂无数据源）
    setModuleSnAscii20(pDev, glnRulebuf, idx);       // 整流模块序列号（CAN SN → 12位16进制ASCII）
    pDev->SetOneByteData(0);                         // 厂家自定义信息字段数量 b = 0（自定义信息 b*20 = 0）
    setAscii20(pDev, NULL);                          // 整流模块生产日期（暂无数据源）
}

/* 获取整流模块信息（41H/85H） —— V3.0 版（表格A7-15~A7-19）
   请求：SOI VER ADR 41H 85H LENGTH(0002H) COMMAND_GROUP CHKSUM EOI
     COMMAND_GROUP：FFH=获取所有整流模块 / 01H~nnH=获取第n个整流模块
   响应：DATA_INFO（本命令未定义 DATA_FLAG，故不调用 SetDataFlag）：
     FFH      → 整流模块数量 M(1) + M×一个模块信息块(81)
     01H~nnH  → 一个模块信息块(81)
   注：协议备注"FFH 回应帧信息量很大，建议逐个模块获取"，本实现按最小发送缓冲(TCP 2048)
       限制最多返回 REC_INFO_MAX_BLOCKS 个模块块（1 + 12*81 = 973 字节 → 1965 字符帧），
       避免超出缓冲区导致越界写；超出部分请按 01H~nnH 逐个模块获取。 */
#define REC_INFO_MAX_BLOCKS  12u

bool ydt4185(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }

    const uint8_t moduleNum = gRecMange->moduleMaxCount;    // 整流模块数量 M

    if (command_group == 0xFF) {                            // 所有整流模块
        uint8_t m = (moduleNum > REC_INFO_MAX_BLOCKS) ? REC_INFO_MAX_BLOCKS : moduleNum;
        pDev->SetOneByteData(m);                            // 整流模块数量 M
        for (uint8_t i = 0; i < m; i++) {
            setRecModuleInfoBlock(pDev, i);
        }
    } else if ((command_group >= 0x01) && (command_group <= moduleNum)) {  // 指定模块
        setRecModuleInfoBlock(pDev, (uint8_t)(command_group - 1));
    } else {
        pDev->SetInvalidCode(6);                            // 模块号越界：无效数据
    }

    return true;
}

/* ---------------- CID1=42H 直流配电部分 ---------------- */

/* ===== ydt4248 辅助函数（V3.0 独立，不复用 V2.2 的 static 实现） ===== */
/* float* 编码 → uint16_t ×mul → SetAlarmPara */
static inline void setAlarmFromFloat(uint32_t cmd_dat, uint16_t mul, AlarmParaIdx id) {
    uint16_t tmpdat = (uint16_t)(*((float*)&cmd_dat) * mul);
    SetAlarmPara(id, tmpdat);
}
/* float* 编码 → uint16_t → SetBattCap */
static inline void setBattCapFromFloat(uint32_t cmd_dat, uint8_t idx) {
    uint16_t tmpdat = (uint16_t)(*((float*)&cmd_dat));
    gBatteryManager.SetBattCap(idx, &tmpdat);
}
/* float* 编码 → uint16_t ×mul → SetPbBatteryManagerPara */
static inline void setBattParaU16FromFloat(uint32_t cmd_dat, uint16_t mul, SetParaId id) {
    uint16_t tmpdat = (uint16_t)(*((float*)&cmd_dat) * mul);
    gBatteryManager.SetPbBatteryManagerPara(id, &tmpdat);
}

/* 获取直流配电模拟量（浮点数） —— V3.0 版（表格A9-3/A9-4）
   DATAF：直流屏数量 M(1) + 每屏{
            直流输出电压(4,V) + 负载总电流(4,A)
          + 太阳能总输出功率(4,kW) + 太阳能累计发电量(4,kWh)
          + 监测外接电池分路电流数量 M(1) + 外接电池分路电流(M*4)
          + 监测直流分路数量 N(1) + 直流分路电流1~N(N*4)
          + 铁塔自定义字段数量 a=3+1+m(1) + 电池电压(4) + 电池后备时间(4)
          + 电池剩余容量(4) + 电池组数量 m(4) + 电池温度(m*4)
          + 厂家自定义字段数量 b=0(1) }
   注：m=电池组数量（本工程取外接电池分路数 GetBattNum）。 */
bool ydt4241(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }

    const uint8_t batt_N = gBatteryManager.GetBattNum();   // 外接电池分路电流数量 M
    const uint8_t load_N = 0;                              // 直流分路数量 N（暂无）
    const uint8_t battGrp_m = batt_N;                      // 电池组数量 m

    pDev->SetDataFlag();

    if (command_group == 0xFF) {
        pDev->SetOneByteData(1);   // 直流屏数量 M（本机单屏）
    }

    pDev->SetFourByteData((float)BattVolt / 100);          // 直流输出电压(V)
    pDev->SetFourByteData((float)GetLoadCurr() / 10);      // 负载总电流(A)
    /* 太阳能总输出功率/累计发电量：取自 DC(光伏)侧聚合数据 gmoduleACdc（雷能CAN命令97/96，单位0.001W/0.001kWh）。
       使用前判空，避免分配失败时访问崩溃。 */
    uint32_t pvPower  = (gmoduleACdc != NULL) ? gmoduleACdc->totalPowr   : 0;
    uint32_t pvEnergy = (gmoduleACdc != NULL) ? gmoduleACdc->totalEnergy : 0;
    pDev->SetFourByteData((float)pvPower / 1000000.0f);    // 太阳能总输出功率(kW, 0.001W->kW)
    pDev->SetFourByteData((float)pvEnergy / 1000.0f);      // 太阳能累计发电量(kWh, 0.001kWh->kWh)

    /* 外接电池分路电流 */
    pDev->SetOneByteData(batt_N);                          // 监测外接电池分路电流数量 M
    for (uint8_t i = 0; i < batt_N; i++) {
        pDev->SetFourByteData((float)gBatteryManager.GetBatCurrent(i) / 100);  // 电池分路电流(充电+/放电-)
    }

    /* 直流分路 */
    pDev->SetOneByteData(load_N);                          // 监测直流分路数量 N
    for (uint8_t i = 0; i < load_N; i++) {
        pDev->SetFourByteData(0);                          // 直流分路电流（无分路，不循环）
    }

    pDev->SetOneByteData(3 + 1 + battGrp_m);               // 铁塔自定义字段数量 a = 3+1+m
    pDev->SetFourByteData((float)BattVolt / 100);          // 电池电压(V)
    /* 电池后备时间(hrs) = 电池剩余容量(Ah) / 负载总电流(A)，上限24h，保留小数下发
       注: GetResidualCap()单位Ah; GetLoadCurr()单位0.1A
       负载为0时若电池有容量则后备时间视为无限长(取上限24h)，无容量才记0 */
    const uint16_t residualAh  = gBatteryManager.GetResidualCap();
    const uint16_t loadCurr01A = (uint16_t)GetLoadCurr();
    float backupHrs;
    if (loadCurr01A == 0) {
        backupHrs = (residualAh > 0) ? 24.0f : 0.0f;
    } else {
        backupHrs = (float)residualAh * 10.0f / (float)loadCurr01A;
        if (backupHrs > 24.0f) backupHrs = 24.0f;
    }
    pDev->SetFourByteData(backupHrs);                      // 电池后备时间(hrs, 上限24)
    pDev->SetFourByteData((float)gBatteryManager.GetResidualCap());  // 电池剩余容量(Ah)
    pDev->SetFourByteData((float)battGrp_m);               // 电池组数量 m
    for (uint8_t i = 0; i < battGrp_m; i++) {
        /* V3.0差异: 本工程最多2路采样温度(tempVal[2])，无分电池组温度数据项。
           越界通道填0，保证温度字段个数仍等于电池组数m(协议 m*4 字节) */
        /* N6: tempVal[i] 在传感器故障时为 -32768，换算后为 -327.68℃ ——
           主站据此可判该温度字段无效（明显超量程），不再与 25.00℃ 混淆 */
        float t = (i < 2) ? ((float)tempVal[i] / 100.0f) : 0.0f;
        pDev->SetFourByteData(t);                          // 电池温度(℃)
    }
    pDev->SetOneByteData(0);                               // 厂家自定义字段数量 b = 0

    return true;
}

/* 直流配电"开关状态"应答体（表格A9-30~A9-33，DC_STATE）
   4280(获取开关状态) 与 4243(获取直流配电开关输入状态) 的 DC_STATE 完全相同，共用本函数。
   DATA_INFO = DATA_FLAG + DC_STATE：
     command_group=FFH       → 直流屏数量 M=1(1) + 一个直流屏运行状态(5字节)
     command_group=01H~nnH   → 一个直流屏运行状态(5字节)
   一个直流屏运行状态 = 电池充放电状态(1) + 节能状态(1) + 铁塔a=1(1) + 削峰状态(1) + 厂家b=0(1)
   充放电:00浮充/01均充/02测试/03放电; 节能:00非节能/01节能; 削峰:00否/01是
   数据源：充放电 = gBatteryManager.GetPbBatteryManagerChargeStatus()；
           节能   = 休眠使能(合并ID69 Byte3)；
           削峰   = 错峰使能 gPeakShaving.IsEnabled() */
static void dcSwitchStateReply(CYDT1363* pDev, uint8_t command_group)
{
    const uint8_t mode = gBatteryManager.GetPbBatteryManagerChargeStatus();
    const uint8_t chargeStatus = (mode > 0) ? (uint8_t)(mode - 1) : 0;   // 充放电状态

    /* 节能状态：取自 SLEEP_EN_MIN 的 Byte3 (0=禁止/1=允许)，与 4246 的"节能使能(AEH)"同源 */
    uint32_t sleepEn = 0;
    if (parafat.getPara(SLEEP_EN_MIN, &sleepEn) != GET_PARA_OK) sleepEn = 0;
    const uint8_t saveStatus = ((((sleepEn >> 24) & 0xFF) != 0) ? 1u : 0u);   // ID69 Byte3: 休眠使能

    /* 削峰状态：取错峰使能状态 gPeakShaving.IsEnabled()，与 4246 的"电池备电模式(BDH)"同源 */
    const uint8_t peakStatus = gPeakShaving.IsEnabled() ? 1u : 0u;

    pDev->SetDataFlag();

    if (command_group == 0xFF) {
        pDev->SetOneByteData(1);   // 直流屏数量 M（本机单屏）
    }
    pDev->SetOneByteData(chargeStatus);                    // 电池充放电状态
    pDev->SetOneByteData(saveStatus);                      // 节能状态(00H非节能/01H节能)
    pDev->SetOneByteData(1);                               // 铁塔自定义字段数量 a = 1
    pDev->SetOneByteData(peakStatus);                      // 削峰状态(00H否/01H是)
    pDev->SetOneByteData(0);                               // 厂家自定义字段数量 b = 0
}

/* 获取直流配电开关输入状态（42H/43H） */
bool ydt4243(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }

    dcSwitchStateReply(pDev, command_group);

    return true;
}

/* 获取开关状态 —— V3.0 版（表格A9-30/A9-31/A9-32/A9-33）
   请求：SOI VER ADR 42H 80H LENGTH(0002H) COMMAND_GROUP CHKSUM EOI
     COMMAND_GROUP：FFH=多个直流屏时获取所有直流屏数据；
                    01H~nnH=多个直流屏时获取第n个直流屏数据（单个直流屏时获取本屏数据）
   响应：DATA_INFO = DATA_FLAG + DC_STATE（注1：由 DATA_FLAG 和 DC_STATE 依次组成；
        DATA_FLAG 见表格A2-5；DC_STATE 见表格A9-32/33，与 4243 内容一致）
   注：本机为单直流屏，M 固定 1；响应体与 4243 共用 dcSwitchStateReply()。 */
bool ydt4280(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }

    dcSwitchStateReply(pDev, command_group);

    return true;
}

/* 获取直流配电告警 —— V3.0 版（表格A9-7/A9-8）
   一屏告警：直流电压(1) + 电池回路开关数量m(1) + 电池回路断1~m(m*1)
          + 直流负载回路/开关数量m(1) + 负载回路/开关状态1~m(m*1)
          + 绝缘告警(1,未用) + 铁塔a=1+1+m(1) + 电池下电告警(1)
          + 电池组数量m(1) + 电池温度告警1~m(m*1) + 厂家b=0(1) */
bool ydt4244(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }

    const uint8_t battFuseCnt = GetDiAlarmTypeCount(MONITOR_BATT_FUSE);   // 电池回路开关数量 m
    const uint8_t loadFuseCnt = GetDiAlarmTypeCount(MONITOR_LOAD_FUSE);   // 负载回路/开关数量 m
    const uint8_t tempCnt = 2;                                            // 电池组数量 m

    const uint8_t vDc = BaseAlarmTriggerBitmap.CheckBit(DCV_HIGH) ? _HIGH :
                        BaseAlarmTriggerBitmap.CheckBit(DCV_LOW)  ? _LOW  : _NORMAL;

    pDev->SetDataFlag();

    if (command_group == 0xFF) {
        pDev->SetOneByteData(1);           // 直流屏数量 M（本机单屏）
    }

    pDev->SetOneByteSwitchStatus(vDc, 1);  // 直流电压告警

    /* 电池回路 */
    pDev->SetOneByteData(battFuseCnt);     // 电池回路开关数量 m
    for (uint8_t i = 0; i < battFuseCnt; i++) {
        pDev->SetOneByteSwitchStatus(_FUSE_BREAK, CheckDiAlarmByTypeN(MONITOR_BATT_FUSE, i + 1)); // 电池回路断
    }

    /* 负载回路 */
    pDev->SetOneByteData(loadFuseCnt);     // 直流负载回路/开关数量 m
    for (uint8_t i = 0; i < loadFuseCnt; i++) {
        pDev->SetOneByteSwitchStatus(_FUSU_BREAK, CheckDiAlarmByTypeN(MONITOR_LOAD_FUSE, i + 1)); // 负载回路/开关状态
    }

    /* V3.0差异: "绝缘告警"为协议未用项, 填0(正常) */
    pDev->SetOneByteData(0);               // 绝缘告警（未用项）
    pDev->SetOneByteData(1 + 1 + tempCnt); // 铁塔自定义字段数量 a = 1+1+m
    pDev->SetOneByteSwitchStatus(_DOWN_ELECR, DoAlarmTriggerBitmap.CheckBit(gBattDownCh)); // 电池下电告警(对应DO路由菜单配置)
    pDev->SetOneByteData(tempCnt);         // 电池组数量 m
    for (uint8_t i = 0; i < tempCnt; i++) {
        /* V3.0差异: 本工程暂无分电池组"电池温度告警"数据项, 填0(正常)待处理 */
        pDev->SetOneByteSwitchStatus(_NORMAL, 1);   // 电池温度告警
    }
    pDev->SetOneByteData(0);               // 厂家自定义字段数量 b = 0

    return true;
}

/* 获取直流配电参数（浮点数） —— V3.0 版（表格A9-11）
   DATAF：直流电压高阈值(80H,4) 直流电压低阈值(81H,4)
        + 铁塔自定义字段数量 a=1+m*2+22(1) + 电池组数量 m(4) + 电池组容量1~m(m*4)
        + 浮充电压(A8H,4) + 电池充电电流系数(A9H,4) + 电池高温告警阈值(AAH,4)
        + 电池低温告警阈值(ABH,4) + 节能使能(AEH,4) + 整流器最小开机数量(AFH,4)
        + 整流器轮换周期(B0H,4) + 电池检测持续时间(B1H,4) + 电池下电模式(B2H,4)
        + 电池下电使能(B3H,4) + 电池下电电压(B4H,4) + 电池下电时间(B5H,4)
        + 周期均充使能(B6H,4) + 均充电压值(B7H,4) + 电池均充周期(B8H,4)
        + 电池周期测试使能(B9H,4) + 测试终止电压(BAH,4) + 电池测试周期(BBH,4)
        + 电池测试终止时间(BCH,4) + 电池备电模式(BDH,4) + 负载下电模式(BEH,4)
        + 外接电池组类别1~m(C0H~,m*4) + 外接电池放电容量系数(C8H,4)
        + 厂家自定义字段数量 b=0(1)
   注：本命令(46H 获取参数)协议未定义 DATA_FLAG，DATA_INFO 直接由 DATAF 组成，
       不发送数据标志字节（与 V2.2 实现一致）；多发 1 字节会使上位机整体错位。 */
bool ydt4246(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    const uint8_t batt_N = gBatteryManager.GetBattNum();   // 电池组数量 m

    const uint8_t  curLimitCoeff = *(uint8_t *)gBatteryManager.GetPbBatteryManagerPara(SetCurLimitCoeff);
    const uint8_t  enEqualPeriod = *(uint8_t *)gBatteryManager.GetPbBatteryManagerPara(SetAutoEqualPeriodEn); // 周期均充使能(存PB_SET_AUTO_EQUAL_EN, 整字独占)
    const uint16_t equalV        = *(uint16_t*)gBatteryManager.GetPbBatteryManagerPara(SetBattEqualVolt);
    const uint16_t floatV        = *(uint16_t*)gBatteryManager.GetPbBatteryManagerPara(SetBattFloatVolt);
    const uint16_t testV         = *(uint16_t*)gBatteryManager.GetPbBatteryManagerPara(SetBattTestVolt);
    const uint32_t testT         = *(uint32_t*)gBatteryManager.GetPbBatteryManagerPara(SetBattTestDuration);

    uint32_t tmp32 = 0;
    uint16_t battDownMod = GetDoDownPara(SET_CH2_DOWN_MODE, tmp32)      ? (uint16_t)tmp32 : 0;
    uint16_t battDownV   = GetDoDownPara(SET_CH2_DOWN_VOLT, tmp32)      ? (uint16_t)tmp32 : 0;
    uint16_t battDownT   = GetDoDownPara(SET_CH2_DOWN_TIME_DELAY, tmp32) ? (uint16_t)tmp32 : 0;

    pDev->SetFourByteData((float)dcOverVoltThd.threshold / 100);   // 直流电压高阈值(80H)
    pDev->SetFourByteData((float)dcUnderVoltThd.threshold / 100);  // 直流电压低阈值(81H)

    pDev->SetOneByteData(1 + batt_N * 2 + 22);                     // 铁塔自定义字段数量 a = 1+m*2+22
    pDev->SetFourByteData((float)batt_N);                          // 电池组数量 m
    for (uint8_t i = 0; i < batt_N; i++) {
        pDev->SetFourByteData((float)gBatteryManager.GetBattCap(i + 1));  // 电池组容量1~m (A0H~)
    }

    pDev->SetFourByteData((float)floatV / 100);                    // 浮充电压(A8H)
    pDev->SetFourByteData((float)curLimitCoeff / 100);             // 电池充电电流系数(A9H)
    pDev->SetFourByteData((float)OverTempThd.threshold / 100);     // 电池高温告警阈值(AAH)
    pDev->SetFourByteData((float)UnderTempThd.threshold / 100);    // 电池低温告警阈值(ABH)
    /* 节能使能(AEH)：取自 SLEEP_EN_MIN 的 Byte3 (0=禁止/1=允许) */
    uint32_t sleepEn = 0;
    if (parafat.getPara(SLEEP_EN_MIN, &sleepEn) != GET_PARA_OK) sleepEn = 0;
    pDev->SetFourByteData((float)(uint8_t)((sleepEn >> 24) & 0xFF));   // 节能使能(AEH) ← ID69 Byte3

    /* 整流器最小开机数量(AFH)：取自 SLEEP_EN_MIN 的 Byte2 */
    uint32_t sleepMin = 0;
    if (parafat.getPara(SLEEP_EN_MIN, &sleepMin) != GET_PARA_OK) sleepMin = 0;
    pDev->SetFourByteData((float)(uint8_t)((sleepMin >> 16) & 0xFF));  // 整流器最小开机数量(AFH) ← ID69 Byte2

    /* 整流器轮换周期(B0H)：取自 SLEEP_TIME 高16位（单位：分钟）
       注: ID68 = 2+2 合并槽，高16位=轮换时间、低16位=放电唤醒时间，位域见 allpara.h */
    uint32_t sleepRotate = 0;
    if (parafat.getPara(SLEEP_TIME, &sleepRotate) != GET_PARA_OK) sleepRotate = 0;
    pDev->SetFourByteData((float)((sleepRotate >> 16) & 0xFFFF));  // 整流器轮换周期(B0H) ← ID68 高16
    pDev->SetFourByteData((float)30);                              // 电池检测持续时间(B1H, 与V2.2一致: 30)
    pDev->SetFourByteData((float)((battDownMod == 6) ? 0 : battDownMod + 1)); // 电池下电模式(B2H)
    pDev->SetFourByteData((float)((battDownMod < 6) ? 1 : 0));     // 电池下电使能(B3H)
    pDev->SetFourByteData((float)battDownV / 100);                 // 电池下电电压(B4H)
    pDev->SetFourByteData((float)battDownT);                       // 电池下电时间(B5H)
    pDev->SetFourByteData((float)enEqualPeriod);                   // 周期均充使能(B6H)
    pDev->SetFourByteData((float)equalV / 100);                    // 均充电压值(B7H)
    /* 电池均充周期(B8H, 单位: 天)：取自周期均充周期值 PB_SET_EQUAL_PERIOD (0.1天精度) → 换算为天
       注: 整字参数(getPara 读4字节安全)，范围5~3650(0.5~365天)，越界取默认1800(180天) */
    uint32_t eqPeriodX10 = 1800;
    if (parafat.getPara(PB_SET_EQUAL_PERIOD, &eqPeriodX10) != GET_PARA_OK) eqPeriodX10 = 1800;
    if (eqPeriodX10 < 5 || eqPeriodX10 > 3650) eqPeriodX10 = 1800;
    pDev->SetFourByteData((float)eqPeriodX10 / 10.0f);             // 电池均充周期(B8H, 天)
    /* V3.0差异: 本工程暂无"电池周期测试使能"数据项, 填0待处理(协议4字节) */
    pDev->SetFourByteData(0);                                      // 电池周期测试使能(B9H)
    pDev->SetFourByteData((float)testV / 100);                     // 测试终止电压(BAH)
    pDev->SetFourByteData((float)120);                             // 电池测试周期(BBH, 与V2.2一致: 120)
    pDev->SetFourByteData((float)testT / DELAY_SCALE / 10);        // 电池测试终止时间(BCH)
    /* 电池备电模式(BDH)：0=普通模式 / 1=错峰模式（取错峰使能状态）*/
    pDev->SetFourByteData((float)(gPeakShaving.IsEnabled() ? 1 : 0));   // 电池备电模式(BDH)
    pDev->SetFourByteData((float)4);                               // 负载下电模式(BEH, 固定04)
    for (uint8_t i = 0; i < batt_N; i++) {
        /* V3.0差异: 本工程暂无"外接电池组类别"数据项, 填0(铅酸默认)待处理(协议4字节) */
        pDev->SetFourByteData(0);                                  // 外接电池组类别1~m (C0H~)
    }
    pDev->SetFourByteData((float)1);                               // 外接电池放电容量系数(C8H, 固定1)
    pDev->SetOneByteData(0);                                       // 厂家自定义字段数量 b = 0

    return true;
}

/* 设置直流配电参数（浮点数） —— V3.0 版（表格A9-13）
   COMMAND_INFO = COMMAND_TYPE(1) + DATAF
   命令类型：80H直流电压高 81H直流电压低 A0H~A7H电池组容量 A8H浮充电压
            A9H充电电流系数 AAH高温阈值 ABH低温阈值 B2H下电模式 B4H下电电压
            B5H下电时间 B7H均充电压 BAH测试终止电压；其它 -> RTN=05H */
bool ydt4248(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint32_t cmd_dat  = 0;
    uint8_t  cmd_type = 0;

    if (!pDev->GetCommandType(&cmd_type)) return false;
    if (!pDev->GetCommandData(&cmd_dat))  return false;

    /* 阈值类（×100 → SetAlarmPara） */
    if (cmd_type == 0x80) {
        setAlarmFromFloat(cmd_dat, 100, SET_OVER_DC_VOLT);
    } else if (cmd_type == 0x81) {
        setAlarmFromFloat(cmd_dat, 100, SET_LOW_DC_VOLT);
    } else if (cmd_type == 0xAA) {
        setAlarmFromFloat(cmd_dat, 100, SET_OVER_TEMP);
    } else if (cmd_type == 0xAB) {
        setAlarmFromFloat(cmd_dat, 100, SET_LOW_TEMP);
    }
    /* 节能使能（0/1 → 休眠使能参数，整字） */
    else if (cmd_type == 0xAE) {
        uint32_t tmpdat = (uint32_t)(*((float*)&cmd_dat));
        parafat.setPara(SLEEP_EN_MIN, (tmpdat != 0) ? 1 : 0, 0, 1);
        pcanRuleln0->updateSleepParamsFromFlash();
        pcanRuleln1->updateSleepParamsFromFlash();
    }
    /* 整流器最小开机数量（整字 → 休眠最小保留模块数） */
    else if (cmd_type == 0xAF) {
        uint32_t tmpdat = (uint32_t)(*((float*)&cmd_dat));
        parafat.setPara(SLEEP_EN_MIN, tmpdat, 1, 1);
        pcanRuleln0->updateSleepParamsFromFlash();
        pcanRuleln1->updateSleepParamsFromFlash();
    }
    /* 整流器轮换周期（单位:分钟，只写低16位，保护高16位未来邻居参数） */
    else if (cmd_type == 0xB0) {
        uint16_t tmpdat = (uint16_t)(*((float*)&cmd_dat));
        parafat.setPara(SLEEP_TIME, tmpdat, 0, 2);
        pcanRuleln0->updateSleepParamsFromFlash();
        pcanRuleln1->updateSleepParamsFromFlash();
    }
    /* 电池容量（×1 → SetBattCap(1~4)） */
    else if (cmd_type >= 0xA0 && cmd_type <= 0xA3) {
        setBattCapFromFloat(cmd_dat, cmd_type - 0xA0 + 1);
    }
    /* 电池参数（×100 → SetPbBatteryManagerPara） */
    else if (cmd_type == 0xA8) {
        setBattParaU16FromFloat(cmd_dat, 100, SetBattFloatVolt);
    } else if (cmd_type == 0xA9) {
        setBattParaU16FromFloat(cmd_dat, 100, SetCurLimitCoeff);
    } else if (cmd_type == 0xB7) {
        setBattParaU16FromFloat(cmd_dat, 100, SetBattEqualVolt);
    }
   
    /* 下电模式（值域映射） */
    else if (cmd_type == 0xB2) {
        uint16_t tmpdat = (uint16_t)(*((float*)&cmd_dat));
        if (tmpdat < 7) {
            tmpdat = (tmpdat == 0) ? 6 : tmpdat - 1;
            SetDoDownPara(SET_CH2_DOWN_MODE, &tmpdat);
        } else {
            pDev->SetInvalidCode(5);
        }
    }
    /* 下电电压 */
    else if (cmd_type == 0xB4) {
        uint16_t tmpdat = (uint16_t)(*((float*)&cmd_dat) * 100);
        SetDoDownPara(SET_CH2_DOWN_VOLT, &tmpdat);
    }
    /* 下电时间 */
    else if (cmd_type == 0xB5) {
        uint16_t tmpdat = (uint16_t)(*((float*)&cmd_dat));
        SetDoDownPara(SET_CH2_DOWN_TIME_DELAY, &tmpdat);
    }
    /* 周期均充使能（uint8_t）：写独立参数 PB_SET_AUTO_EQUAL_EN，与4246读取侧一致 */
    else if (cmd_type == 0xB6) {
        uint8_t tmpdat = (uint8_t)(*((float*)&cmd_dat));
        gBatteryManager.SetPbBatteryManagerPara(SetAutoEqualPeriodEn, &tmpdat);
    }
		 /* 电池均充周期（单位:天 → ×10 存 0.1天精度，整字，范围5~3650） */
    else if (cmd_type == 0xB8) {
        uint32_t tmpdat = (uint32_t)(*((float*)&cmd_dat) * 10);
        if (tmpdat < 5)    tmpdat = 5;
        if (tmpdat > 3650) tmpdat = 3650;
        parafat.setPara(PB_SET_EQUAL_PERIOD, tmpdat, 0, 4);
    } 
		/*测试电压*/
		else if (cmd_type == 0xBA) {
        setBattParaU16FromFloat(cmd_dat, 100, SetBattTestVolt);
    }
    /* 电池测试终止时间（×10 → uint32_t） */
    else if (cmd_type == 0xBC) {
        uint32_t tmpdat = (uint32_t)(*((float*)&cmd_dat)) * 10;
        gBatteryManager.SetPbBatteryManagerPara(SetBattTestDuration, &tmpdat);
    }
    /* 电池备电模式（BDH）：0=普通模式(错峰禁用) / 1=错峰模式(错峰使能) */
    else if (cmd_type == 0xBD) {
        uint8_t tmpdat = (uint8_t)(*((float*)&cmd_dat));
        gPeakShaving.SetEnable((tmpdat != 0) ? 1 : 0);   // 更新错峰使能(运行态+Flash)
    }
    /* 负载下电模式（BEH）：统一设置全部PDU下电类型
       00H=禁止下电 / 01H=电压下电 / 02H=停电时间下电 / 03H=备电电量下电
       取值与 PDU_CMD_DOWN_TYPE 定义一一对应(mapDownType: 0->NO/1->VOLTAGE/2->TIME/3->BATTERY)。
       04H=占位保留：不修改任何参数、正常返回；其余取值返回无效命令码 */
    else if (cmd_type == 0xBE) {
        uint8_t t = (uint8_t)(*((float*)&cmd_dat));
        if (t <= 3) {
            for (uint8_t i = 0; i < PDU_UNIT_COUNT; i++) {
                gPdu[i].SetParamByCmd(PDU_CMD_DOWN_TYPE, (float)t);   // 逐路写类型(持久化+立即生效)
            }
        } else if (t != 4) {
            pDev->SetInvalidCode(5);   // 仅 0~4 有效；4 为占位保留(不修改、正常返回)
        }
    }
    else {
        pDev->SetInvalidCode(5);   // 无效命令类型
    }

    return true;
}

/* ---------------- CID1=43H 太阳能模块 ---------------- */

/* 获取太阳能模块模拟量（浮点数） —— V3.0 版（表格A8-1/A8-2/A8-3/A8-4）
   命令：SOI VER ADR 43H 41H LENGTH(00H) CHKSUM EOI，无COMMAND_INFO
   DATAF：太阳能模块数量 M(1) + 每模块{
            模块输入电压(4,V) + 模块输入电流(4,A)
          + 模块输出电压(4,V) + 模块输出电流(4,A)
          + 铁塔自定义字段数量 a=0(1) + 厂家自定义字段数量 b=0(1) }
   注：V3.0 无"模块温度"字段(V2.2有)，按协议不下发。 */
bool ydt4341(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    pDev->SetDataFlag();                                    // DATA_FLAG
    pDev->SetOneByteData(gPvMange->moduleMaxCount);         // 监控的模块数量 M

    for (uint8_t i = 0; i < gPvMange->moduleMaxCount; i++) {
        pDev->SetFourByteData((float)gPvData[i]._Va / 10);   // 模块输入电压(V)
        pDev->SetFourByteData((float)gPvData[i]._Ii / 100);  // 模块输入电流(A)
        pDev->SetFourByteData((float)gPvData[i]._Vo / 100);  // 模块输出电压(V)
        pDev->SetFourByteData((float)gPvData[i]._Io / 100);  // 模块输出电流(A)
        pDev->SetOneByteData(0);                             // 铁塔自定义字段数量 a=0
        pDev->SetOneByteData(0);                             // 厂家自定义字段数量 b=0
    }

    return true;
}

/* 获取太阳能模块开关输入状态 —— V3.0 版（表格A8-5/A8-6/A8-7/A8-8）
   命令：SOI VER ADR 43H 43H LENGTH(00H) CHKSUM EOI
   RUN_STATE：太阳能模块数量 M(1) + 每模块{
            工作状态(1, 00H正常/01H故障) + 开关机状态(1, 00H开机/01H关机)
          + 铁塔自定义字段数量 a=0(1) + 厂家自定义字段数量 b=0(1) }
   注：V2.2 无"工作状态"与"厂家自定义字段"两项，V3.0 按协议补齐。 */
bool ydt4343(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    pDev->SetDataFlag();                                    // DATA_FLAG
    pDev->SetOneByteData(gPvMange->moduleMaxCount);         // 太阳能模块数量 M

    for (uint8_t i = 0; i < gPvMange->moduleMaxCount; i++) {
        /* 工作状态：模块告警状态含 MODULE_FAULT 判为故障(01H)，否则正常(00H) */
        uint8_t workState = ((gPvData[i]._warnstatus & MODULE_FAULT) != 0) ? 1 : 0;
        pDev->SetOneByteData(workState);                    // 工作状态
        pDev->SetOneByteData(gPvData[i]._onoff);            // 开关机状态(00H开机/01H关机)
        pDev->SetOneByteData(0);                            // 铁塔自定义字段数量 a=0
        pDev->SetOneByteData(0);                            // 厂家自定义字段数量 b=0
    }

    return true;
}

/* 获取太阳能模块告警信息 —— V3.0 版（表格A8-9/A8-10/A8-11/A8-12）
   命令：SOI VER ADR 43H 44H LENGTH(00H) CHKSUM EOI
   WARN_STATE：太阳能模块数量 M(1) + 每模块{
            太阳能模块故障(1, 00H正常/01H故障)
          + 铁塔自定义字段数量 a=1(1) + 太阳能模块通讯断(1, 00H正常/01H通讯断)
          + 厂家自定义字段数量 b=0(1) }
   注：V3.0 无"授权"字段(V2.2有)，且 a 固定为1(表示后面有1个铁塔自定义字段=通讯断)。 */
bool ydt4344(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    pDev->SetDataFlag();                                    // DATA_FLAG
    pDev->SetOneByteData(gPvMange->moduleMaxCount);         // 太阳能模块数量 M

    for (uint8_t i = 0; i < gPvMange->moduleMaxCount; i++) {
        /* 太阳能模块故障：告警状态含 MODULE_FAULT 判为故障(01H)，否则正常(00H) */
        uint8_t fault = ((gPvData[i]._warnstatus & MODULE_FAULT) != 0) ? 1 : 0;
        pDev->SetOneByteData(fault);                        // 太阳能模块故障
        pDev->SetOneByteData(1);                            // 铁塔自定义字段数量 a=1
        /* 太阳能模块通讯断：moduleCommStatus 对应位为0表示通讯断(01H) */
        pDev->SetOneByteData((gPvMange->moduleCommStatus & ((uint32_t)1 << i)) ? 0 : 1);
        pDev->SetOneByteData(0);                            // 厂家自定义字段数量 b=0
    }

    return true;
}

/* 遥控太阳能模块开关机 —— V3.0 版（表格A8-13/A8-14/A8-15）
   COMMAND_INFO = COMMAND_TYPE(1) + COMMAND_ID(1)
   COMMAND_TYPE：10H=开太阳能模块 / 1FH=关太阳能模块
   COMMAND_ID  ：01H~FEH，为太阳能模块编号
   说明：_setonff 语义 0=开机/1=关机，与协议 10H开/1FH关 呼应。 */
bool ydt4345(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t cmd_type = 0;
    uint8_t cmd_id   = 0;

    if (!pDev->GetCommandType(&cmd_type))      return false;   // COMMAND_TYPE
    if (!pDev->GetCommandType(&cmd_id, true))  return false;   // COMMAND_ID(offset=2)

    if (cmd_type == 0x10) {          // 开太阳能模块
        if ((cmd_id > gPvMange->moduleMaxCount) || (cmd_id == 0)) {
            pDev->SetInvalidCode(6);
        } else {
            gPvData[cmd_id - 1]._setonff = 0;
            gPvMange->onoffSrcBitmap &= ~(1u << (cmd_id - 1));   // 用户主动
        }
    } else if (cmd_type == 0x1F) {   // 关太阳能模块
        if ((cmd_id > gPvMange->moduleMaxCount) || (cmd_id == 0)) {
            pDev->SetInvalidCode(6);
        } else {
            gPvData[cmd_id - 1]._setonff = 1;
            gPvMange->onoffSrcBitmap &= ~(1u << (cmd_id - 1));   // 用户主动
        }
    } else {
        pDev->SetInvalidCode(6);
    }

    return true;
}

/* 一个太阳能(光伏)模块信息块（表格A8-19，b=0 时共 81 字节）：
   软件版本(20) + 型号(20) + 厂家自定义信息字段数量b=0(1) + 序列号(20) + 生产日期(20)
   注：与整流模块表A7-19 相比，b 字段位置不同（这里在序列号之前），按协议原表实现。
   数据源：序列号取雷能 CAN 的 48 位序列号转 12 位大写16进制 ASCII；
           软件版本/型号/生产日期工程暂无来源，按协议以 20H 填充。 */
static void setPvModuleInfoBlock(CYDT1363* pDev, uint8_t idx)
{
    setAscii20(pDev, NULL);                             // 太阳能模块软件版本（暂无数据源）
    setAscii20(pDev, NULL);                             // 太阳能模块型号（暂无数据源）
    pDev->SetOneByteData(0);                            // 厂家自定义信息字段数量 b = 0（自定义信息 b*20 = 0）
    setModuleSnAscii20(pDev, glnRulebufdc, idx);        // 太阳能模块序列号（CAN SN → 12位16进制ASCII）
    setAscii20(pDev, NULL);                             // 太阳能模块生产日期（暂无数据源）
}

/* 获取太阳能模块信息（43H/86H） —— V3.0 版（表格A8-15~A8-19）
   请求：SOI VER ADR 43H 86H LENGTH(0002H) COMMAND_GROUP CHKSUM EOI
     COMMAND_GROUP：FFH=获取所有太阳能模块 / 01H~nnH=获取第n个太阳能模块
   响应：DATA_INFO（本命令未定义 DATA_FLAG，故不调用 SetDataFlag）：
     FFH      → 太阳能模块数量 M(1) + M×一个模块信息块(81)
     01H~nnH  → 一个模块信息块(81)
   注：同 4185，FFH 最多返回 REC_INFO_MAX_BLOCKS(12) 个模块块，避免超出最小发送缓冲。 */
bool ydt4386(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }

    const uint8_t moduleNum = gPvMange->moduleMaxCount;     // 太阳能模块数量 M

    if (command_group == 0xFF) {                            // 所有太阳能模块
        uint8_t m = (moduleNum > REC_INFO_MAX_BLOCKS) ? REC_INFO_MAX_BLOCKS : moduleNum;
        pDev->SetOneByteData(m);                            // 太阳能模块数量 M
        for (uint8_t i = 0; i < m; i++) {
            setPvModuleInfoBlock(pDev, i);
        }
    } else if ((command_group >= 0x01) && (command_group <= moduleNum)) {  // 指定模块
        setPvModuleInfoBlock(pDev, (uint8_t)(command_group - 1));
    } else {
        pDev->SetInvalidCode(6);                            // 模块号越界：无效数据
    }

    return true;
}

/* ---------------- CID1=E1H 监控模块信息 ---------------- */

/* 远程遥控复位（E1H/A0H） —— V3.0 版（表格A10-1/A10-2/A10-3）
   请求：SOI VER ADR E1H A0H LENGTH COMMAND_INFO CHKSUM EOI（LENID=04H）
     COMMAND_INFO = COMMAND_TYPE(1) + COMMAND_ID(1)
     远程复位CSU：COMMAND_TYPE=80H，COMMAND_ID=FFH
     （协议注：COMMAND_ID 为无效值，没有任何意义，目的是遵循命令格式 -> 不校验）
   响应：SOI VER ADR E1H RTN LENGTH 空 CHKSUM EOI（LENID=00H，无 DATA_INFO）
   动作：收到 80H(远程复位CSU) 立即执行 SoftReset() 重启监控（直接复位）。
   注：响应帧由调用方在回调返回后才打包发送（InitAllFunAndPara.cpp : Ydt1363Version），
       所以"直接复位"时平台收不到 RTN=00H 的应答，只能靠设备掉线/重连来判断。
   其它：COMMAND_TYPE 非 80H -> RTN=05H，不复位。 */
bool ydtE1A0(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t cmd_type = 0;
    if (!pDev->GetCommandType(&cmd_type)) {    // COMMAND_TYPE
        return false;
    }

    if (cmd_type != 0x80) {                    // 本命令仅定义 80H=远程复位CSU
        pDev->SetInvalidCode(5);               // RTN=05H 命令类型错
        return true;
    }

    SoftReset();                               // 直接重启监控（不返回）

    return true;                               // 实际不可达，保持返回路径完整
}

/* 获取监控告警（E1H/44H） —— V3.0 版（表格A10-7/A10-8/A10-9）
   请求：SOI VER ADR E1H 44H LENGTH(0000H) CHKSUM EOI（LENID=00H，无 COMMAND_INFO）
   响应：DATA_INFO = DATA_FLAG + WARN_STATE（表格A10-8 注1）：
     DATA_FLAG(1) + 输入干接点数量 M(1) + M×输入干接点告警(1，00H正常/01H故障)
   数据源：DI 告警触发位（AlarmConfig.cpp 的 DiAlarmTriggerBitmap，DI_ALARM_LEN=10 路），
           用 IsAlarmTriggered(2, i) 读取（node=2 即 DI），与 4044/4244/4344 中防雷等
           DI 类告警取的是同一份状态。
   注：M 取实际干接点路数，即 DiSecondType[] 的尺寸（与 DI_ALARM_LEN=10 一致）。 */
bool ydtE144(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    const uint8_t diNum = (uint8_t)(sizeof(DiSecondType) / sizeof(DiSecondType[0]));  // 输入干接点数量 M

    pDev->SetDataFlag();                          // DATA_FLAG（见表格A10-8 注1）

    pDev->SetOneByteData(diNum);                  // 输入干接点数量 M
    for (uint8_t i = 0; i < diNum; i++) {
        /* 触发→01H故障，未触发→00H正常 */
        pDev->SetOneByteSwitchStatus(1, IsAlarmTriggered(2, i));
    }

    return true;
}

/* 获取系统信息（E1H/A1H） —— V3.0 版（表格A10-4/A10-5/A10-6）
   请求：SOI VER ADR E1H A1H LENGTH(0000H) CHKSUM EOI（LENID=00H，无 COMMAND_INFO）
   响应：DATA_INFO = 系统信息（表格A10-6，共 37 字节）：
     监控模块自身型号(32, ASCII, 不足的字节以 20H 填入)
   + 系统容量(4, 浮点数)
   + 整流模块数量(1)
   注 1：本命令协议未定义 DATA_FLAG（表格A10-5 的注只说"DATA_INFO内容见表格A10-6"，
         与 A10-8 那样明确写出"DATA_INFO由DATA_FLAG和WARN_STATE依次组成"不同），
         故不调用 SetDataFlag。
   注 2：协议表格A10-6 的序号从 2 开始（源文档笔误），内容就是上述 3 项。
   注 3：系统容量 = 在线模块数量 × 模块额定容量，整流模块数量为在线数量（通信断不算）。
         本实现按"在线模块的 _RateI(A) 求和"等价计算，可兼容不同额定模块混插。 */
bool ydtE1A1(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    const uint8_t moduleNum = gRecMange->moduleMaxCount;   // 已获取模块数

    uint8_t onlineNum = 0;                                 // 整流模块数量(在线)
    float   sysCap    = 0.0f;                              // 系统容量(A)
    for (uint8_t i = 0; i < moduleNum; i++) {
        if ((gRecMange->moduleCommStatus & ((uint32_t)1u << i)) != 0) {   // 通信正常=在线
            onlineNum++;
            sysCap += (float)gRecData[i]._RateI;                           // 模块额定容量(A)
        }
    }

    setAsciiPad(pDev, SYS_COLLECTOR_NAME, 32);             // 监控模块自身型号(如 "H52A0")
    pDev->SetFourByteData(sysCap);                         // 系统容量(浮点)
    pDev->SetOneByteData(onlineNum);                       // 整流模块数量(在线, 通信断不算)

    return true;
}

/* 注：V3.0 协议(CID1=E1H)仅定义 44H获取监控告警/96H获取FTP参数/97H设置FTP参数/
   A0H远程遥控复位/A1H获取系统信息/F0H~F6H电源升级，不存在 E141(V2.2遗留的厂家自定义
   命令)，故不实现；上述命令中目前已实现 44H、A0H 与 A1H。 */

/* ---------------- CID1=E2H 租户配电 ---------------- */

/* 获取租户模拟量数据（浮点数） —— V3.0 版（表格A11-1/A11-3/A11-4）
   请求：SOI VER ADR E2H 41H LENGTH(0002H) COMMAND_GROUP CHKSUM EOI
   COMMAND_GROUP：FFH=所有租户 / 00H=租户数量 / 01H~nnH=第n个租户
   DATA_INFO = DATA_FLAG + DATAF：
     - FFH 时：租户数量 M(1) + M×{ 租户负载电流(4,A) + 铁塔a=1(1)
                                    + 租户总电量(4,kWh) + 厂家b=0(1) }
     - 01H~nnH 时：单个租户{ 租户负载电流(4,A) + a=1(1) + 总电量(4,kWh) + b=0(1) }
   租户由配电单元名称自动归类，固定7类（与 UserPduClassify 及协议名称编码 01H~07H 一致）：
     0移动 1联通 2电信 3广电 4行业外 5铁塔自用 6光伏（索引+1 = 协议编号）
   数据源：UserPduClassify() 归类；电流取 gJinGuiData[i].val_a/10(0.1A→A)，
           电量取 gJinGuiData[i].energy/100(×100→kWh)。 */
#define TENANT_COUNT 7

/* 租户级参数（内存数组，不持久化）：索引 0~6 对应
   移动/联通/电信/广电/行业外/铁塔自用/光伏。
   说明：租户为聚合概念，其下电参数无独立持久化来源，暂存于此内存数组(不写Flash)，
         由 E248(设置租户参数) 更新，供 E246(获取租户参数) 读取。
   注意：协议租户名称编码 = 租户索引 + 1（01H移动 ... 07H光伏），无需查表。 */
typedef struct {
    uint8_t  downEn;        // 一次下电使能 00H禁/01H允
    uint32_t downTimeMin;   // 一次下电时间(分钟)
    uint32_t downVolt;      // 一次下电电压(0.01V定点, 48V→4800)
} TenantParam_T;

static TenantParam_T s_tenantParam[TENANT_COUNT];   // static 存储期，自动零初始化

bool ydtE241(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }

    /* 汇总各类租户：负载电流(0.1A累加) 与 总电量(kWh×100累加) */
    int32_t  tenantCurr01A[TENANT_COUNT] = {0};
    uint32_t tenantEnergyX100[TENANT_COUNT] = {0};

    for (uint8_t i = 0; i < PDU_UNIT_COUNT; i++) {
        uint8_t t = UserPduClassify(i);               // 按配电名称归类(0~6)
        tenantCurr01A[t]    += (int32_t)gJinGuiData[i].val_a;     // 0.1A
        tenantEnergyX100[t] += gJinGuiData[i].energy;             // kWh×100
    }

    pDev->SetDataFlag();

    if (command_group == 0xFF) {                     // 所有租户
        pDev->SetOneByteData(TENANT_COUNT);          // 租户数量 M=7
        for (uint8_t t = 0; t < TENANT_COUNT; t++) {
            pDev->SetFourByteData((float)tenantCurr01A[t] / 10.0f);   // 租户负载电流(A)
            pDev->SetOneByteData(1);                                  // 铁塔自定义字段数量 a=1
            pDev->SetFourByteData((float)tenantEnergyX100[t] / 100.0f);// 租户总电量(kWh)
            pDev->SetOneByteData(0);                                  // 厂家自定义字段数量 b=0
        }
    } else if (command_group == 0x00) {              // 仅租户数量
        pDev->SetOneByteData(TENANT_COUNT);          // 租户数量 M=7
    } else if (command_group >= 0x01 && command_group <= TENANT_COUNT) {  // 指定租户
        uint8_t t = command_group - 1;
        pDev->SetFourByteData((float)tenantCurr01A[t] / 10.0f);       // 租户负载电流(A)
        pDev->SetOneByteData(1);                                      // 铁塔自定义字段数量 a=1
        pDev->SetFourByteData((float)tenantEnergyX100[t] / 100.0f);   // 租户总电量(kWh)
        pDev->SetOneByteData(0);                                      // 厂家自定义字段数量 b=0
    } else {
        pDev->SetInvalidCode(6);                     // 超出范围，返回无效命令码
    }

    return true;
}

/* 获取租户告警信息 —— V3.0 版（表格A11-5/A11-6/A11-7/A11-8）
   请求：SOI VER ADR E2H 44H LENGTH(0002H) COMMAND_GROUP CHKSUM EOI
   COMMAND_GROUP：FFH=所有租户 / 01H~nnH=第n个租户
   DATA_INFO = DATA_FLAG + WARN_STATE：
     - FFH 时：租户数量 M(1) + M×{ 租户一次下电告警(1, 00H正常/80H异常)
                                  + 租户负载分路断告警(1, 00H正常/03H回路断)
                                  + 铁塔自定义字段数量 a=0(1)
                                  + 厂家自定义数量 b=0(1) }
     - 01H~nnH 时：单个租户{ 同上4字节 }
   租户归类同 E241(UserPduClassify)。
   注：本工程无"租户负载分路断"数据项，固定填00H(正常)待处理。 */
bool ydtE244(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }

    /* 汇总各类租户的一次下电告警：该租户下任一路PDU告警非0 即置1 */
    uint8_t tenantDownAlarm[TENANT_COUNT] = {0};
    for (uint8_t i = 0; i < PDU_UNIT_COUNT; i++) {
        uint8_t t = UserPduClassify(i);               // 按配电名称归类(0~6)
        if (gPdu[i].ctrl().GetAlarm() != ALARM_NONE) {
            tenantDownAlarm[t] = 1;                   // 该租户有配电单元下电告警
        }
    }

    pDev->SetDataFlag();

    if (command_group == 0xFF) {                     // 所有租户
        pDev->SetOneByteData(TENANT_COUNT);          // 租户数量 M=7
        for (uint8_t t = 0; t < TENANT_COUNT; t++) {
            pDev->SetOneByteData(tenantDownAlarm[t] ? 0x80 : 0x00);  // 租户一次下电告警
            pDev->SetOneByteData(0x00);                              // 租户负载分路断告警(暂无数据项待处理)
            pDev->SetOneByteData(0);                                 // 铁塔自定义字段数量 a=0
            pDev->SetOneByteData(0);                                 // 厂家自定义数量 b=0
        }
    } else if (command_group >= 0x01 && command_group <= TENANT_COUNT) {  // 指定租户
        uint8_t t = command_group - 1;
        pDev->SetOneByteData(tenantDownAlarm[t] ? 0x80 : 0x00);      // 租户一次下电告警
        pDev->SetOneByteData(0x00);                                  // 租户负载分路断告警(暂无数据项待处理)
        pDev->SetOneByteData(0);                                     // 铁塔自定义字段数量 a=0
        pDev->SetOneByteData(0);                                     // 厂家自定义数量 b=0
    } else {
        pDev->SetInvalidCode(6);                     // 超出范围，返回无效命令码
    }

    return true;
}

/* 获取租户参数（浮点数） —— V3.0 版（表格A11-9/A11-10/A11-11/A11-12）
   请求：SOI VER ADR E2H 46H LENGTH(0002H) COMMAND_GROUP CHKSUM EOI
   COMMAND_GROUP：FFH=所有租户 / 01H~nnH=第n个租户
   DATA_INFO = DATAF（注意：本命令协议未定义 DATA_FLAG，故不调用 SetDataFlag）
     - FFH 时：租户数量 M(1) + M×[单租户参数]
     - 01H~nnH 时：单个租户参数
   单租户参数(表格A11-12)：
     租户一次下电使能(4, 80H) + 租户一次下电时间(4, 81H, 分钟)
   + 租户一次下电电压(4, 82H, V) + 铁塔自定义字段数量 a=1(1)
   + 租户名称(4, A0H) + 厂家自定义字段数量 b=0(1)
   数据源：s_tenantParam[]（内存数组，不持久化）；租户名称 = 租户索引+1（协议 01H~07H）。 */
bool ydtE246(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }

    if (command_group == 0xFF) {                     // 所有租户
        pDev->SetOneByteData(TENANT_COUNT);          // 租户数量 M=7
        for (uint8_t t = 0; t < TENANT_COUNT; t++) {
            pDev->SetFourByteData((float)s_tenantParam[t].downEn);       // 租户一次下电使能(80H)
            pDev->SetFourByteData((float)s_tenantParam[t].downTimeMin);  // 租户一次下电时间(81H, 分钟)
            pDev->SetFourByteData((float)s_tenantParam[t].downVolt / 100.0f);  // 租户一次下电电压(82H, 0.01V→V)
            pDev->SetOneByteData(1);                                     // 铁塔自定义字段数量 a=1
            pDev->SetFourByteData((float)(t + 1));           // 租户名称(A0H)
            pDev->SetOneByteData(0);                                     // 厂家自定义字段数量 b=0
        }
    } else if (command_group >= 0x01 && command_group <= TENANT_COUNT) {  // 指定租户
        uint8_t t = command_group - 1;
        pDev->SetFourByteData((float)s_tenantParam[t].downEn);           // 租户一次下电使能(80H)
        pDev->SetFourByteData((float)s_tenantParam[t].downTimeMin);      // 租户一次下电时间(81H, 分钟)
        pDev->SetFourByteData((float)s_tenantParam[t].downVolt / 100.0f); // 租户一次下电电压(82H, 0.01V→V)
        pDev->SetOneByteData(1);                                         // 铁塔自定义字段数量 a=1
        pDev->SetFourByteData((float)(t + 1));               // 租户名称(A0H)
        pDev->SetOneByteData(0);                                         // 厂家自定义字段数量 b=0
    } else {
        pDev->SetInvalidCode(6);                     // 超出范围，返回无效命令码
    }

    return true;
}

/* 设置租户参数（浮点数） —— V3.0 版（表格A11-13/A11-14）
   请求：SOI VER ADR E2H 48H LENGTH COMMAND_GROUP COMMAND_TYPE DATAF CHKSUM EOI
   COMMAND_INFO = COMMAND_GROUP(1) + COMMAND_TYPE(1) + DATAF(4, IEEE754浮点小端)
   COMMAND_GROUP：FFH=设置所有租户 / 01H~nnH=设置第n个租户
   COMMAND_TYPE（铁塔自定义 A0H~CFH 范围内，取值同表格A11-12）：
     80H 租户一次下电使能(00H禁止/01H允许)
     81H 租户一次下电时间(分钟)
     82H 租户一次下电电压(V)
    注：A0H 租户名称不可设置（由配电单元名称自动对应）；
       其它命令类型 -> RTN=05H；COMMAND_GROUP 越界 -> RTN=06H。
   行为：1) 更新租户级内存参数 s_tenantParam[]（供 E246 回读；电压按0.01V定点、时间按分钟）；
         2) 逐路下发到该租户对应的所有配电单元(PDU)——E248 的 COMMAND_TYPE
            80H/81H/82H 与 PduCmd 的 PDU_CMD_DOWN_EN/DOWN_TIME/DOWN_VOLT 数值一致，
            由 SetParamByCmd 持久化到 Flash 并立即生效。
   注：82H 协议单位为V，内部(s_tenantParam 与 PDU)统一按0.01V定点存储，故 ×100；81H 分钟两侧一致。 */
bool ydtE248(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t  group    = 0;
    uint8_t  cmd_type = 0;
    uint32_t cmd_dat  = 0;

    /* COMMAND_INFO 依次为 COMMAND_GROUP(偏移0) + COMMAND_TYPE(偏移1) + DATAF(偏移2) */
    if (!pDev->GetCommandGroud(&group))                return false;
    if (!pDev->GetCommandType(&cmd_type, true))        return false;
    if (!pDev->GetCommandData(&cmd_dat, true, true))   return false;

    if (group != 0xFF && (group < 0x01 || group > TENANT_COUNT)) {
        pDev->SetInvalidCode(6);                       // COMMAND_GROUP 超出范围
        return true;
    }
    if (cmd_type != 0x80 && cmd_type != 0x81 && cmd_type != 0x82) {
        pDev->SetInvalidCode(5);                       // 无效命令类型(含不可设置的A0H名称)
        return true;
    }

    float fval = *((float *)&cmd_dat);

    /* FFH 设置全部租户；01H~nnH 设置指定租户 */
    uint8_t first = (group == 0xFF) ? 0 : (uint8_t)(group - 1);
    uint8_t last  = (group == 0xFF) ? (TENANT_COUNT - 1) : (uint8_t)(group - 1);

    for (uint8_t t = first; t <= last; t++) {
        float outVal = fval;

        /* 1) 更新租户级内存参数（供 E246 回读） */
        if (cmd_type == 0x80) {
            outVal = (fval != 0.0f) ? 1.0f : 0.0f;              // 归一为 00H/01H
            s_tenantParam[t].downEn = (uint8_t)outVal;          // 租户一次下电使能
        } else if (cmd_type == 0x81) {
            s_tenantParam[t].downTimeMin = (uint32_t)fval;      // 租户一次下电时间(分钟)
        } else {
            s_tenantParam[t].downVolt = (uint32_t)(fval * 100.0f);  // 租户一次下电电压(0.01V定点, 48V→4800)
            outVal = (float)s_tenantParam[t].downVolt;              // 直接下发(PDU内部即0.01V)
        }

        /* 2) 下发到该租户对应的所有配电单元(PDU)：
              COMMAND_TYPE(80H/81H/82H) 与 PduCmd(PDU_CMD_DOWN_EN/DOWN_TIME/DOWN_VOLT)
              数值一致，直接复用；逐路持久化到 Flash 并立即生效 */
        for (uint8_t i = 0; i < PDU_UNIT_COUNT; i++) {
            if (UserPduClassify(i) != t) continue;              // 非本租户的配电单元跳过
            gPdu[i].SetParamByCmd(cmd_type, outVal);
        }
    }

    return true;
}

/* 获取配电单元模拟量数据（浮点数） —— V3.0 版（表格A11-15/A11-16/A11-17/A11-18）
   请求：SOI VER ADR E2H A3H LENGTH(0002H) COMMAND_GROUP CHKSUM EOI
   COMMAND_GROUP：FFH=所有配电单元 / 00H=配电单元数量 / 01H~nnH=第n个配电单元
   DATA_INFO = DATA_FLAG + DATAF：
     - FFH 时：配电单元数量 M(1) + M×{ 配电单元电流(4,A) + 铁塔自定义字段数量a=3(1)
                                     + 配电单元总电量(4,kWh) + 配电单元机内温度(4,℃)
                                     + 配电单元序号(1) + 厂家自定义数量b=0(1) }
     - 01H~nnH 时：单个配电单元{ 同上8字节 }
   数据源：电流/电量取京硅 gJinGuiData[i]（0.1A→A、kWh×100→kWh）；序号 = 槽位 i+1。
   注：本工程京硅驱动暂未解析"机内温度"(val_t)，固定填0待处理。 */
bool ydtE2A3(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }

    pDev->SetDataFlag();

    if (command_group == 0xFF) {                     // 所有配电单元
        pDev->SetOneByteData(PDU_UNIT_COUNT);        // 配电单元数量 M=12
        for (uint8_t i = 0; i < PDU_UNIT_COUNT; i++) {
            pDev->SetFourByteData((float)gJinGuiData[i].val_a / 10.0f);    // 配电单元电流(A)
            pDev->SetOneByteData(3);                                       // 铁塔自定义字段数量 a=3
            pDev->SetFourByteData((float)gJinGuiData[i].energy / 100.0f);   // 配电单元总电量(kWh)
            pDev->SetFourByteData(0);                                      // 机内温度(℃) 暂无数据项,填0待处理
            pDev->SetOneByteData((uint8_t)(i + 1));                        // 配电单元序号(物理槽位)
            pDev->SetOneByteData(0);                                       // 厂家自定义字段数量 b=0
        }
    } else if (command_group == 0x00) {              // 仅配电单元数量
        pDev->SetOneByteData(PDU_UNIT_COUNT);        // 配电单元数量 M=12
    } else if (command_group >= 0x01 && command_group <= PDU_UNIT_COUNT) {  // 指定配电单元
        uint8_t i = command_group - 1;
        pDev->SetFourByteData((float)gJinGuiData[i].val_a / 10.0f);        // 配电单元电流(A)
        pDev->SetOneByteData(3);                                           // 铁塔自定义字段数量 a=3
        pDev->SetFourByteData((float)gJinGuiData[i].energy / 100.0f);       // 配电单元总电量(kWh)
        pDev->SetFourByteData(0);                                          // 机内温度(℃) 暂无数据项,填0待处理
        pDev->SetOneByteData((uint8_t)(i + 1));                            // 配电单元序号(物理槽位)
        pDev->SetOneByteData(0);                                           // 厂家自定义字段数量 b=0
    } else {
        pDev->SetInvalidCode(6);                     // 超出范围，返回无效命令码
    }

    return true;
}

/* 获取配电单元告警数据 —— V3.0 版（表格A11-19/A11-20/A11-21/A11-22）
   请求：SOI VER ADR E2H A4H LENGTH(0002H) COMMAND_GROUP CHKSUM EOI
   COMMAND_GROUP：FFH=所有配电单元 / 01H~nnH=第n个配电单元（协议无00H）
   DATA_INFO = DATA_FLAG + WARN_STATE：
     - FFH 时：配电单元数量 M(1) + M×{ 一次下电告警(1,00H正常/80H异常)
                                     + 断告警(1,00H正常/03H回路断)
                                     + 过温告警(1,00H正常/02H高于上限)
                                     + 过流告警(1,00H正常/80H异常)
                                     + 故障告警(1,00H正常/80H异常)
                                     + 反接告警(1,00H正常/80H异常)
                                     + 配电单元序号(1) + a=0(1) + b=0(1) }
     - 01H~nnH 时：单个配电单元{ 同上9字节 }
   数据源：一次下电告警取 gPdu[i].ctrl().GetAlarm()；过流/故障告警取京硅
           gJinGuiData[i].overloadCode(bit0 过流) / faultCode(其它故障位)。
   注：本工程暂无"断告警/过温告警/反接告警"数据项，固定填00H(正常)待处理。 */
bool ydtE2A4(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }

    pDev->SetDataFlag();

    if (command_group == 0xFF) {                     // 所有配电单元
        pDev->SetOneByteData(PDU_UNIT_COUNT);        // 配电单元数量 M=12
        for (uint8_t i = 0; i < PDU_UNIT_COUNT; i++) {
            pDev->SetOneByteData((gPdu[i].ctrl().GetAlarm() != ALARM_NONE) ? 0x80 : 0x00);  // 一次下电告警
            pDev->SetOneByteData(0x00);                                  // 断告警(暂无数据项待处理)
            pDev->SetOneByteData(0x00);                                  // 过温告警(暂无数据项待处理)
            pDev->SetOneByteData((gJinGuiData[i].overloadCode & 0x01) ? 0x80 : 0x00);  // 过流告警(京硅 bit0)
            pDev->SetOneByteData((gJinGuiData[i].faultCode != 0) ? 0x80 : 0x00);       // 故障告警(京硅其它故障位)
            pDev->SetOneByteData(0x00);                                  // 反接告警(暂无数据项待处理)
            pDev->SetOneByteData((uint8_t)(i + 1));                      // 配电单元序号(物理槽位)
            pDev->SetOneByteData(0);                                     // 铁塔自定义字段数量 a=0
            pDev->SetOneByteData(0);                                     // 厂家自定义数量 b=0
        }
    } else if (command_group >= 0x01 && command_group <= PDU_UNIT_COUNT) {  // 指定配电单元
        uint8_t i = command_group - 1;
        pDev->SetOneByteData((gPdu[i].ctrl().GetAlarm() != ALARM_NONE) ? 0x80 : 0x00);  // 一次下电告警
        pDev->SetOneByteData(0x00);                                      // 断告警(暂无数据项待处理)
        pDev->SetOneByteData(0x00);                                      // 过温告警(暂无数据项待处理)
        pDev->SetOneByteData((gJinGuiData[i].overloadCode & 0x01) ? 0x80 : 0x00);  // 过流告警(京硅 bit0)
        pDev->SetOneByteData((gJinGuiData[i].faultCode != 0) ? 0x80 : 0x00);       // 故障告警(京硅其它故障位)
        pDev->SetOneByteData(0x00);                                      // 反接告警(暂无数据项待处理)
        pDev->SetOneByteData((uint8_t)(i + 1));                          // 配电单元序号(物理槽位)
        pDev->SetOneByteData(0);                                         // 铁塔自定义字段数量 a=0
        pDev->SetOneByteData(0);                                         // 厂家自定义数量 b=0
    } else {
        pDev->SetInvalidCode(6);                     // 超出范围，返回无效命令码
    }

    return true;
}

/* ===== 日期 / 起始时间 4 字节字段的"非浮点"编解码 =====
   协议里"供电截止日期(A1H)"与"时段起始时间(A2H~B5H)"虽然位于浮点数 DATAF 中，
   但内容是按字节定义的原始图案，不是浮点数值，必须原样收发：
     - 供电截止日期：年(整型2字节,先高字节后低字节) + 月(1) + 日(1) → 字节序 年H 年L 月 日
     - 时段起始时间：0x00-00-时-分（"高位的2个字节补0"）            → 字节序 00 00 时 分
   与协议同类的"核容启动时间"注(0x00-xx-xx-00 代表 0x00-时-分-00，高位补0)可互相印证：
   这类字段按书写顺序原样落地，不能按"数值小端"或"浮点数值"发送。 */
static bool isScheduleStartCmd(uint8_t cmdType)
{
    /* 定时下电 A2H/A4H/A6H/A8H/AAH 与免责 ADH/AFH/B1H/B3H/B5H 的起始时间项 */
    if (cmdType >= (uint8_t)PDU2_CMD_TIMING_S0 && cmdType <= (uint8_t)PDU2_CMD_TIMING_S4) {
        return (((cmdType - (uint8_t)PDU2_CMD_TIMING_S0) & 0x01u) == 0u);
    }
    if (cmdType >= (uint8_t)PDU2_CMD_DISCL_S0 && cmdType <= (uint8_t)PDU2_CMD_DISCL_S4) {
        return (((cmdType - (uint8_t)PDU2_CMD_DISCL_S0) & 0x01u) == 0u);
    }
    return false;
}

/* 按协议字节顺序原样下发 4 字节：SetFourByteData 只能发浮点，故先把 4 字节拼成
   uint32（低位对应先发的字节）再按位当作 float 下发，线上字节图案即 b0 b1 b2 b3 */
static void setRaw4Byte(CYDT1363 *pDev, uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3)
{
    uint32_t raw = (uint32_t)b0 | ((uint32_t)b1 << 8)
                 | ((uint32_t)b2 << 16) | ((uint32_t)b3 << 24);
    pDev->SetFourByteData(*(float *)&raw);
}

/* 获取配电单元参数（浮点数） —— V3.0 版（表格A11-23/A11-24/A11-25/A11-26）
   请求：SOI VER ADR E2H A5H LENGTH(0002H) COMMAND_GROUP CHKSUM EOI
   COMMAND_GROUP：01H~nnH=第n个配电单元（协议无 FFH/00H：全部上送会超过4096字节）
   DATA_INFO = DATAF（注意：本命令协议未定义 DATA_FLAG，故不调用 SetDataFlag）
   单配电单元参数(表格A11-26)，共39字节：
     一次下电使能(4,80H) + 一次下电时间(4,81H,分钟) + 一次下电电压(4,82H,V)
   + a=7(1) + 名称(4,A0H) + 供电截止日期(4,A1H,年2+月1+日1) + 上电授权(4,A2H)
   + 用途(4,A3H) + 过流告警阈值(4,A4H,A) + 下电类型(4,A5H) + 序号(1) + b=0(1)
   数据源：gPdu[i].GetParamByCmd()。
   注：内部截止日期为十进制 YYYYMMDD，需按协议拆为字节"年H 年L 月 日"（见表A3-3）；
       内部过流阈值为0.01A、一次下电电压为0.01V，协议单位分别为A、V，需 /100。 */
bool ydtE2A5(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }
    if (command_group < 0x01 || command_group > PDU_UNIT_COUNT) {
        pDev->SetInvalidCode(6);                     // 仅 01H~0CH 有效
        return true;
    }

    uint8_t i  = (uint8_t)(command_group - 1);
    float   fv = 0.0f;

    gPdu[i].GetParamByCmd(PDU_CMD_DOWN_EN,   &fv); pDev->SetFourByteData(fv);          // 一次下电使能(80H)
    gPdu[i].GetParamByCmd(PDU_CMD_DOWN_TIME, &fv); pDev->SetFourByteData(fv);          // 一次下电时间(81H, 分钟)
    gPdu[i].GetParamByCmd(PDU_CMD_DOWN_VOLT, &fv); pDev->SetFourByteData(fv / 100.0f); // 一次下电电压(82H, 0.01V→V)
    pDev->SetOneByteData(7);                                                           // 铁塔自定义字段数量 a=7
    gPdu[i].GetParamByCmd(PDU_CMD_NAME,      &fv); pDev->SetFourByteData(fv);          // 配电单元名称(A0H)

    /* 供电截止日期(A1H)：内部十进制 YYYYMMDD → 协议"年(2字节,先高字节后低字节)+月+日"，
       4 字节按 年H 年L 月 日 原样下发（例：2999-12-31 → 0B B7 0C 1F） */
    uint32_t dateDec = 0;
    gPdu[i].GetParamByCmd(PDU_CMD_CUTOFF, (float *)&dateDec);
    uint32_t cutYear = dateDec / 10000u;
    setRaw4Byte(pDev,
                (uint8_t)((cutYear >> 8) & 0xFFu),         // 年 高字节
                (uint8_t)(cutYear & 0xFFu),                // 年 低字节
                (uint8_t)((dateDec / 100u) % 100u),        // 月
                (uint8_t)(dateDec % 100u));                // 日 —— 供电截止日期(A1H)

    gPdu[i].GetParamByCmd(PDU_CMD_AUTH,      &fv); pDev->SetFourByteData(fv);          // 上电授权(A2H)
    gPdu[i].GetParamByCmd(PDU_CMD_USAGE,     &fv); pDev->SetFourByteData(fv);          // 配电单元用途(A3H)
    gPdu[i].GetParamByCmd(PDU_CMD_OC_THD,    &fv); pDev->SetFourByteData(fv / 100.0f); // 过流告警阈值(A4H, 0.01A→A)
    gPdu[i].GetParamByCmd(PDU_CMD_DOWN_TYPE, &fv); pDev->SetFourByteData(fv);          // 下电类型(A5H)
    pDev->SetOneByteData((uint8_t)(i + 1));                                            // 配电单元序号(物理槽位)
    pDev->SetOneByteData(0);                                                           // 厂家自定义字段数量 b=0

    return true;
}

/* 设置配电单元参数（浮点数） —— V3.0 版（表格A11-27/A11-28）
   请求：SOI VER ADR E2H A6H LENGTH COMMAND_GROUP COMMAND_TYPE DATAF CHKSUM EOI
   COMMAND_INFO = COMMAND_GROUP(1) + COMMAND_TYPE(1) + DATAF(4, IEEE754浮点小端)
   COMMAND_GROUP：FFH=设置所有配电单元 / 01H~nnH=设置第n个配电单元
   COMMAND_TYPE（表格A11-26 单配电单元参数，铁塔自定义 A0H~CFH 范围）：
     80H 一次下电使能 / 81H 一次下电时间(分钟) / 82H 一次下电电压(V)
     A0H 名称 / A1H 供电截止日期(年2+月1+日1) / A2H 上电授权
     A3H 用途 / A4H 过流告警阈值(A) / A5H 下电类型
   行为：逐路下发到目标配电单元，由 SetParamByCmd 持久化到 Flash 并立即生效。
   注：A1H 需由"年H 年L 月 日"（表A3-3）换算为内部十进制 YYYYMMDD；
       A4H/82H 协议单位分别为A/V，内部为0.01A/0.01V，需 ×100。
       其它命令类型 -> RTN=05H；COMMAND_GROUP 越界 -> RTN=06H。 */
bool ydtE2A6(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t  group    = 0;
    uint8_t  cmd_type = 0;
    uint32_t cmd_dat  = 0;

    if (!pDev->GetCommandGroud(&group))                return false;
    if (!pDev->GetCommandType(&cmd_type, true))        return false;
    if (!pDev->GetCommandData(&cmd_dat, true, true))   return false;

    if (group != 0xFF && (group < 0x01 || group > PDU_UNIT_COUNT)) {
        pDev->SetInvalidCode(6);                       // COMMAND_GROUP 超出范围
        return true;
    }
    /* 仅支持工程已实现的 PduCmd：80H~82H 与 A0H~A5H */
    if (!(((cmd_type >= PDU_CMD_DOWN_EN) && (cmd_type <= PDU_CMD_DOWN_VOLT)) ||
          ((cmd_type >= PDU_CMD_NAME)    && (cmd_type <= PDU_CMD_DOWN_TYPE)))) {
        pDev->SetInvalidCode(5);                       // 无效命令类型
        return true;
    }

    float fval = *((float *)&cmd_dat);

    /* 与工程内部表示不同的两项需换算 */
    if (cmd_type == PDU_CMD_CUTOFF) {
        /* 协议：年(2字节,先高字节后低字节)+月+日，即线上字节序为 年H 年L 月 日，
           而 cmd_dat 是这 4 字节按小端拼成的 32 位：byte0→bit0~7 */
        uint32_t yy = ((cmd_dat & 0xFFu) << 8) | ((cmd_dat >> 8) & 0xFFu);
        uint32_t mm = (cmd_dat >> 16) & 0xFFu;
        uint32_t dd = (cmd_dat >> 24) & 0xFFu;
        uint32_t dateDec = yy * 10000u + mm * 100u + dd;   // → 十进制 YYYYMMDD
        fval = *(float *)&dateDec;
    } else if (cmd_type == PDU_CMD_OC_THD) {
        fval = fval * 100.0f;                          // A → 0.01A
    } else if (cmd_type == PDU_CMD_DOWN_VOLT) {
        fval = fval * 100.0f;                          // V → 0.01V
    }

    uint8_t first = (group == 0xFF) ? 0 : (uint8_t)(group - 1);
    uint8_t last  = (group == 0xFF) ? (PDU_UNIT_COUNT - 1) : (uint8_t)(group - 1);

    for (uint8_t i = first; i <= last; i++) {
        gPdu[i].SetParamByCmd(cmd_type, fval);         // 逐路持久化+立即生效
    }

    return true;
}

/* 获取配电单元扩展参数（浮点数） —— V3.0 版（表格A11-33/A11-34/A11-35）
   请求：SOI VER ADR E2H ACH LENGTH(0002H) COMMAND_GROUP CHKSUM EOI
   COMMAND_GROUP：01H~nnH=第n个配电单元（协议无 FFH/00H）
   DATA_INFO = DATAF（注意：本命令协议未定义 DATA_FLAG，故不调用 SetDataFlag）
   单配电单元扩展参数(表格A11-35)：
     铁塔自定义字段数量 a=24(1) + A0H~B6H 共23个4字节字段 + 配电单元序号(1)
   + 厂家自定义字段数量 b=0(1)（定义字段数据长度 n=b*4=0，无后续数据）
   A0H~B6H 依次为：备电电量、定时下电使能、定时时段一~五的起始/时长、
                    免责时段使能、免责时段一~五的起始/时长；
   起始时间按协议原样下发 4 字节 0x00-00-时-分（非浮点值），时长单位为分钟[0,1440]。
   数据源：gPdu[i].GetParamByCmd2()——PduCmd2 命令号与协议 COMMAND_TYPE 一一对应。 */
bool ydtE2AC(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t command_group = 0;
    if (!pDev->GetCommandGroud(&command_group)) {
        return false;
    }
    if (command_group < 0x01 || command_group > PDU_UNIT_COUNT) {
        pDev->SetInvalidCode(6);                     // 仅 01H~0CH 有效
        return true;
    }

    uint8_t i = (uint8_t)(command_group - 1);

    pDev->SetOneByteData(24);                        // 铁塔自定义字段数量 a=24
    /* A0H~B6H：PduCmd2 命令号与协议 COMMAND_TYPE 一致，按表格顺序连续输出 */
    for (uint8_t cmd = PDU2_CMD_BATTKWH; cmd <= PDU2_CMD_DISCL_D4; cmd++) {
        float fv = 0.0f;
        gPdu[i].GetParamByCmd2(cmd, &fv);
        if (isScheduleStartCmd(cmd)) {
            /* 时段起始时间：内部"时<<8|分" → 协议 4 字节原样 00 00 时 分（非浮点值） */
            uint16_t hm = (uint16_t)fv;
            setRaw4Byte(pDev, 0u, 0u,
                        (uint8_t)((hm >> 8) & 0xFFu),    // 时
                        (uint8_t)(hm & 0xFFu));          // 分
        } else {
            pDev->SetFourByteData(fv);                   // 其余字段为浮点数值
        }
    }
    pDev->SetOneByteData((uint8_t)(i + 1));          // 配电单元序号(物理槽位)
    pDev->SetOneByteData(0);                         // 厂家自定义字段数量 b=0（n=b*4=0）

    return true;
}

/* 设置配电单元扩展参数（浮点数） —— V3.0 版（表格A11-36/A11-37）
   请求：SOI VER ADR E2H ADH LENGTH COMMAND_GROUP COMMAND_TYPE DATAF CHKSUM EOI
   COMMAND_INFO = COMMAND_GROUP(1) + COMMAND_TYPE(1) + DATAF(4, IEEE754浮点小端)
   COMMAND_GROUP：01H~nnH=设置第n个配电单元的扩展参数（协议无 FFH）
   COMMAND_TYPE（表格A11-35 单配电单元扩展参数，铁塔自定义 A0H~CFH 范围）：
     A0H 备电电量(kWh) / A1H 定时下电使能 / A2H~ABH 定时时段一~五 起始/时长
     ACH 免责时段使能 / ADH~B6H 免责时段一~五 起始/时长
     起始时间为协议 4 字节 0x00-00-时-分（非浮点值）；时长单位为分钟[0,1440]。
     行为：写入目标配电单元，由 SetParamByCmd2 持久化到 Flash 并更新下电时段表。
   注：其它命令类型 -> RTN=05H；COMMAND_GROUP 越界 -> RTN=06H。 */
bool ydtE2AD(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t  group    = 0;
    uint8_t  cmd_type = 0;
    uint32_t cmd_dat  = 0;

    if (!pDev->GetCommandGroud(&group))                return false;
    if (!pDev->GetCommandType(&cmd_type, true))        return false;
    if (!pDev->GetCommandData(&cmd_dat, true, true))   return false;

    if (group < 0x01 || group > PDU_UNIT_COUNT) {
        pDev->SetInvalidCode(6);                       // COMMAND_GROUP 超出范围(本命令无 FFH)
        return true;
    }
    if (cmd_type < PDU2_CMD_BATTKWH || cmd_type > PDU2_CMD_DISCL_D4) {
        pDev->SetInvalidCode(5);                       // 无效命令类型
        return true;
    }

    float fval = *((float *)&cmd_dat);
    if (isScheduleStartCmd(cmd_type)) {
        /* 时段起始时间：协议 4 字节原样 00 00 时 分（非浮点值），
           cmd_dat 为这 4 字节的小端拼装 → 时 = byte2、分 = byte3 */
        uint16_t hm = (uint16_t)((((uint32_t)cmd_dat >> 16) & 0xFFu) << 8)
                    |  (uint16_t) (((uint32_t)cmd_dat >> 24) & 0xFFu);
        fval = (float)hm;                              // 换算成数值"时<<8|分"后再写入
    }
    gPdu[group - 1].SetParamByCmd2(cmd_type, fval);    // 持久化+立即生效

    return true;
}

} // namespace Ydt_Vsion30

/* ---------------- CID 映射表（V3.0） ---------------- */
ydtmap ydtV30Map[] = {
    {0x4041, Ydt_Vsion30::ydt4041},
    {0x4043, Ydt_Vsion30::ydt4043},
    {0x4044, Ydt_Vsion30::ydt4044},
    {0x4046, Ydt_Vsion30::ydt4046},
    {0x4048, Ydt_Vsion30::ydt4048},
    {0x4141, Ydt_Vsion30::ydt4141},
    {0x4143, Ydt_Vsion30::ydt4143},
    {0x4144, Ydt_Vsion30::ydt4144},
    {0x4145, Ydt_Vsion30::ydt4145},
    {0x4185, Ydt_Vsion30::ydt4185},
    {0x4241, Ydt_Vsion30::ydt4241},
    {0x4243, Ydt_Vsion30::ydt4243},
    {0x4244, Ydt_Vsion30::ydt4244},
    {0x4246, Ydt_Vsion30::ydt4246},
    {0x4248, Ydt_Vsion30::ydt4248},
    {0x4280, Ydt_Vsion30::ydt4280},
    {0x4341, Ydt_Vsion30::ydt4341},
    {0x4343, Ydt_Vsion30::ydt4343},
    {0x4344, Ydt_Vsion30::ydt4344},
    {0x4345, Ydt_Vsion30::ydt4345},
    {0x4386, Ydt_Vsion30::ydt4386},
    {0xE144, Ydt_Vsion30::ydtE144},
    {0xE1A0, Ydt_Vsion30::ydtE1A0},
    {0xE1A1, Ydt_Vsion30::ydtE1A1},
    {0xE241, Ydt_Vsion30::ydtE241},
    {0xE244, Ydt_Vsion30::ydtE244},
    {0xE246, Ydt_Vsion30::ydtE246},
    {0xE248, Ydt_Vsion30::ydtE248},
    {0xE2A3, Ydt_Vsion30::ydtE2A3},
    {0xE2A4, Ydt_Vsion30::ydtE2A4},
    {0xE2A5, Ydt_Vsion30::ydtE2A5},
    {0xE2A6, Ydt_Vsion30::ydtE2A6},
    {0xE2AC, Ydt_Vsion30::ydtE2AC},
    {0xE2AD, Ydt_Vsion30::ydtE2AD},
};

uint8_t v30MapLen = sizeof(ydtV30Map) / sizeof(ydtmap);
