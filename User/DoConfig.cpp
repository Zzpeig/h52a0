#include "DoConfig.h"
#include "./BSP/PARAFAT/Cparafat.h"
#include "allpara.h"

#define  POWER_DOWN_VOLTAGE   4200   // 电压下电阈值（示例值）
#define  DI_CH_MIN            1      // DI通道最小值
#define  DI_CH_MAX            10     // DI通道最大值
#define  DI_ALARM_LEN         10     // DI告警长度



PowerDownManager ctrlDownToDo[10];

// 电池下电对应DO路(全局): 0~4 = 第1~5路，默认1(第2路)，与协议原 SECOND_DOWN 一致
uint8_t gBattDownCh = 1;

// 各通道参数ID映射表: [通道0~4][PARA1~PARA7]
const uint16_t ChannelParamTable[][7] = {
    // 通道1
    { DO_DOWN_CH1_PARA1, DO_DOWN_CH1_PARA2, DO_DOWN_CH1_PARA3, DO_DOWN_CH1_PARA4, DO_DOWN_CH1_PARA5, DO_DOWN_CH1_PARA6, DO_DOWN_CH1_PARA7 },
    // 通道2
    { DO_DOWN_CH2_PARA1, DO_DOWN_CH2_PARA2, DO_DOWN_CH2_PARA3, DO_DOWN_CH2_PARA4, DO_DOWN_CH2_PARA5, DO_DOWN_CH2_PARA6, DO_DOWN_CH2_PARA7 },
    // 通道3
    { DO_DOWN_CH3_PARA1, DO_DOWN_CH3_PARA2, DO_DOWN_CH3_PARA3, DO_DOWN_CH3_PARA4, DO_DOWN_CH3_PARA5, DO_DOWN_CH3_PARA6, DO_DOWN_CH3_PARA7 },
    // 通道4
    { DO_DOWN_CH4_PARA1, DO_DOWN_CH4_PARA2, DO_DOWN_CH4_PARA3, DO_DOWN_CH4_PARA4, DO_DOWN_CH4_PARA5, DO_DOWN_CH4_PARA6, DO_DOWN_CH4_PARA7 },
    // 通道5
    { DO_DOWN_CH5_PARA1, DO_DOWN_CH5_PARA2, DO_DOWN_CH5_PARA3, DO_DOWN_CH5_PARA4, DO_DOWN_CH5_PARA5, DO_DOWN_CH5_PARA6, DO_DOWN_CH5_PARA7 },
};


// 查表: [subIdx 0~9] -> {pIdx(ChannelParamTable下标), half(0=高16位,1=低16位,2=完整32位)}
static const struct { uint8_t pIdx; uint8_t half; } g_getMap[10] = {
    {0, 0}, {0, 1}, {1, 0}, {1, 1}, {2, 2}, {3, 2}, {4, 2}, {5, 2}, {6, 0}, {6, 1}
};

// 函数功能：读取下电参数（高16位/低16位）
// 输入：paraIdx-参数枚举  ch-通道(本函数未使用，保留接口兼容)
// 输出：val-读取到的16位值
// 返回：true-读取成功 false-读取失败
bool GetDoDownPara(DoDownParaIdx paraIdx, uint32_t& val, uint8_t ch)
{
    val = 0;
    uint32_t tmpdata = 0;

    // 有效性检查: DO_NO_ID=0, 有效范围 1(SET_CH1_DOWN_VOLT) ~ 50(SET_CH5_DOWN_TIME_DELAY)
    if (paraIdx == DO_NO_ID || paraIdx < SET_CH1_DOWN_VOLT || paraIdx > SET_CH5_DOWN_TIME_DELAY)
        return false;

    uint8_t chIdx  = (paraIdx - 1) / 10;   // 通道: 0~4
    uint8_t subIdx = (paraIdx - 1) % 10;   // 参数: 0=下电电压 ~ 9=下电延时
    const uint16_t* p = ChannelParamTable[chIdx];

    if (parafat.getPara(p[g_getMap[subIdx].pIdx], &tmpdata) != GET_PARA_OK)
        return false;

    switch (g_getMap[subIdx].half) {
        case 0:  val = (tmpdata >> 16) & 0xFFFF; break;  // 高16位
        case 1:  val = tmpdata & 0xFFFF;         break;  // 低16位
        default: val = tmpdata;                  break;  // 完整32位
    }
    return true;
}


// 查表: [subIdx 0~9] -> {pIdx(ChannelParamTable下标), pos(0/1=半字位置, 2=完整32位)}
static const struct { uint8_t pIdx; uint8_t pos; } g_setMap[10] = {
    {0, 0}, {0, 1}, {1, 0}, {1, 1}, {2, 2}, {3, 2}, {4, 2}, {5, 2}, {6, 0}, {6, 1}
};

// 函数功能：写入下电参数（修改高16位/低16位）
// 输入：paraIdx-参数枚举  val-待写入的16位值  ch-通道(本函数未使用，保留接口兼容)
// 返回：true-写入成功 false-写入失败
bool SetDoDownPara(DoDownParaIdx paraIdx, void *val)
{
    if (!val) return false;

    // 有效性检查: DO_NO_ID=0, 有效范围 1(SET_CH1_DOWN_VOLT) ~ 50(SET_CH5_DOWN_TIME_DELAY)
    if (paraIdx == DO_NO_ID || paraIdx < SET_CH1_DOWN_VOLT || paraIdx > SET_CH5_DOWN_TIME_DELAY)
        return false;

    uint8_t chIdx  = (paraIdx - 1) / 10;   // 通道: 0~4
    uint8_t subIdx = (paraIdx - 1) % 10;   // 参数: 0=下电电压 ~ 9=下电延时
    PowerDownManager *ch = &ctrlDownToDo[chIdx];
    const uint16_t* p = ChannelParamTable[chIdx];
    uint16_t tmp16 = *(uint16_t*)val;

    // subIdx 4~7: 定时/免责段，位打包 + 双 schedule，逻辑特殊，单独处理
    if (subIdx >= 4 && subIdx <= 7) {
        uint8_t *tmp8 = (uint8_t*)val;
        uint16_t startMin = (uint16_t)tmp8[1] * 60 + tmp8[2];
        uint16_t durMin   = (uint16_t)tmp8[3] * 60 + tmp8[4];
        uint32_t tmpdata  = PackSchedule(tmp8[0], startMin, durMin);

        PowerDownSchedule sch;
        sch.hour     = tmp8[1];
        sch.minute   = tmp8[2];
        sch.duration = tmp8[3] * 60 + tmp8[4];

        // subIdx 4,5 = 定时段(通道0,1); subIdx 6,7 = 免责段(通道0,1)
        uint8_t chIdx = (subIdx <= 5) ? (uint8_t)(subIdx - 4) : (uint8_t)(subIdx - 6);
        bool isDisclaimer = (subIdx > 5);
        if (!isDisclaimer)
            ch->addTimerSchedule(chIdx, sch);
        else
            ch->addDisclaimerSchedule(chIdx, sch);

        // 同步设置 setTimingEn 对应通道使能位（方案X：低8位定时/高8位免责）
        ch->setScheduleEnable(chIdx, isDisclaimer, sch.en != 0);

        // p index: subIdx-2 → p[2]=定时1, p[3]=定时2, p[4]=免责1, p[5]=免责2
        parafat.setPara(p[subIdx - 2], tmpdata);
        return true;
    }

    // subIdx 0/1/2/3/8/9: 单 half 写入 + 对应的运行态 setter
    const uint8_t pIdx = g_setMap[subIdx].pIdx;
    const uint8_t pos  = g_setMap[subIdx].pos;
    if (pos != 2)
        parafat.setPara(p[pIdx], tmp16, pos, 2);

    switch (subIdx) {
        case 0:  ch->setVoltageDown(tmp16); break;
        case 1:  ch->setVoltageUp(tmp16);   break;
        case 2:  ch->setBatteryThreshold(tmp16, NULL); break;
        case 3:  ch->setCapacityThreshold((uint8_t)tmp16, NULL); break;
        case 8:  ch->setMode((uint8_t)tmp16); break;
        case 9:  ch->setTimeDelay(tmp16);    break;
        default: return false;
    }
    return true;
}


// 最大通道数
#define MAX_CHANNEL 5


void LoadDoDownParamFromFlash(PowerDownManager* doDown, uint8_t ch)
{
     if (!doDown || ch < 1 || ch > MAX_CHANNEL)
        return;
    
		 
	  // 数组从0开始：ch=1 → index=0
    uint8_t index = ch - 1;
		 
    uint32_t tmpdata;
    uint16_t h, l;
    PowerDownSchedule sch;

    // 直接从表中取当前通道的7个参数
    const uint16_t* p = ChannelParamTable[index];

    // 电压
    if (parafat.getPara(p[0], &tmpdata) == GET_PARA_OK) {
        h = (tmpdata >> 16) & 0xFFFF;
        l = tmpdata & 0xFFFF;
       // doDown->setVoltageThresholds(h, l);
			  doDown->setVoltageDown(h);
			  doDown->setVoltageUp(l);
    }

    // 电量/容量
    if (parafat.getPara(p[1], &tmpdata) == GET_PARA_OK) {
        h = (tmpdata >> 16) & 0xFFFF;
        l = tmpdata & 0xFFFF;
        doDown->setBatteryThreshold(h, NULL);
        doDown->setCapacityThreshold((uint8_t)l, NULL);
    }

    // 定时（i=2→通道0, i=3→通道1）
    for (int i = 2; i <= 3; i++) {
        if (parafat.getPara(p[i], &tmpdata) == GET_PARA_OK) {
            // 存储格式统一经 UnpackSchedule 解析 (Single Source of Truth)
            uint8_t  en;
            uint16_t sMin, dMin;
            UnpackSchedule(tmpdata, &en, &sMin, &dMin);
            sch.en      = en;
            sch.hour    = sMin / 60;
            sch.minute  = sMin % 60;
            sch.duration = dMin;

            uint8_t ch = (uint8_t)(i - 2);
            doDown->addTimerSchedule(ch, sch);
            doDown->setScheduleEnable(ch, false, en != 0);
        }
    }

    // 免责（i=4→通道0, i=5→通道1）
    for (int i = 4; i <= 5; i++) {
        if (parafat.getPara(p[i], &tmpdata) == GET_PARA_OK) {
            // 存储格式统一经 UnpackSchedule 解析 (Single Source of Truth)
            uint8_t  en;
            uint16_t sMin, dMin;
            UnpackSchedule(tmpdata, &en, &sMin, &dMin);
            sch.en      = en;
            sch.hour    = sMin / 60;
            sch.minute  = sMin % 60;
            sch.duration = dMin;
            uint8_t dch = (uint8_t)(i - 4);
            doDown->addDisclaimerSchedule(dch, sch);
            doDown->setScheduleEnable(dch, true, en != 0);
        }
    }

    // 模式/使能
    if (parafat.getPara(p[6], &tmpdata) == GET_PARA_OK) {
        h = (tmpdata >> 16) & 0xFF;
        l = tmpdata & 0xFFFF;
        doDown->setMode((uint8_t)h);
        doDown->setTimeDelay(l);
    }
}


// ==================== 电池下电对应DO路 (主参数 DO_BATT_DOWN_CH) ====================

// 函数功能：从Flash载入"电池下电"对应DO路到全局 gBattDownCh
// 输入：无
// 输出：无（更新全局 gBattDownCh）
void LoadBattDownChFromFlash(void)
{
    uint32_t tmpdata = 0;

    if (parafat.getPara(DO_BATT_DOWN_CH, &tmpdata) == GET_PARA_OK) {
        gBattDownCh = (tmpdata <= 4) ? (uint8_t)tmpdata : 1;   // 越界兜底第2路
    } else {
        gBattDownCh = 1;
    }
}

// 函数功能：设置"电池下电"对应DO路（菜单修改时调用，同时更新全局与Flash）
// 输入：ch-0~4 对应第1~5路
// 输出：无
void SetBattDownCh(uint8_t ch)
{
    if (ch > 4) ch = 1;                 // 越界兜底第2路
    gBattDownCh = ch;
    parafat.setPara(DO_BATT_DOWN_CH, (uint32_t)ch);
}