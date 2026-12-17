#include  "InitAllFunAndPara.h"
/* 2026-09-29 P0 解耦：原上帝头（InitAllFunAndPara.h）的包含清单移入本实现文件 ——
   组装层（FlashParaInit 等）本就触达全部模块，显式列出符合"谁使用谁包含"。 */
#include "./SYSTEM/delay/delay.h"
#include "./SYSTEM/uart/uart.h"
#include "./SYSTEM/gpio/gpio.h"
#include "./BSP/PARAFAT/Cparafat.h"
#include "./BSP/Rn8209d/rn8209d.h"
#include "./BSP/CANRULELN/canruleln.h"
#include "./BSP/alarmType.h"
#include "./BSP/LED/led.h"
#include "./BSP/KEY/key.h"
#include "./BSP/4G/4gNetWork.h"
#include "./BSP/BACKUP_SRAM/backupsram.h"
#include "./BSP/NET/network.h"
#include "./BSP/NET/tcp.h"
#include "./BSP/DISPLAY/display.h"
#include "MenuItem/MenuItem.h"
#include "FunCallBack.h"
#include "PbBatteryManager.h"
#include "PowerDownManager.h"
#include "AlarmConfig.h"
#include "DoConfig.h"
#include "task.h"
#include "semphr.h"
#include "SnmpTask.h"
#include <stdio.h>                       // snprintf(厂家信息上报的版本号字符串)
#include "SysVersion.h"                  // 软件/硬件版本号 + 设备标识(CID2=51H 厂家信息)
#include "./SYSTEM/RTC/rtc.h"            // rtc_get_date/rtc_set_date(CID2=4DH/4EH 时间命令)
#include "./BSP/ParaLog/ParaLog.h"
#include "./BSP/RunMon/RunMon.h"
#include "BatTestLog.h"
#include "PeakShavingManager.h"
#include "PowerDistribution/PowerDistributionUnit.h"
#include "AlarmText.h"   /* P2 God 头拆分：ShowTimeText（AlarmToString 用） */
#include "./BSP/UPGRADE_CODE/UpgradeCode.h"   /* P2 归位：SoftReset 声明 */
#include "JinGuiSwitch/JinGuiSwitch.h"



Channel_T  ch_UART;
Channel_T  ch_TCP;
Channel_T  ch_4G;   /* 2026-09-30 P2 移植性收尾：ch_4G 存储定义由 4gNetWork.cpp 移至此（与 ch_UART/ch_TCP 并列）。
                      4G 作为纯传输层不再依赖 Channel_T；其协议引擎由本文件初始化（ch_4G.ydt1363.Init/RegisterCallBack、ch_4G.send）。 */

/* P1 依赖注入：电池是否处于放电/测试态（供 BSP/CanRuleLn 回调；枚举语义判断留在 User 层，
   BSP 层不再 include PbBatteryManager.h） */
static bool User_BatteryDischarging(void)
{
    ChargeStatus_E s = gBatteryManager.GetPbBatteryManagerChargeStatus();
    return (s == DisChargeStatus || s == TestStatus);
}

/* P2 门面桥：BSP 服务层参数访问（canruleln/RunMon/alarmType 注入用，不再依赖 PARAFAT 实例） */
static bool User_ParaGet(uint16_t id, uint32_t *val)
{
    return (parafat.getPara(id, val) == GET_PARA_OK);
}
static void User_ParaSet(uint16_t id, uint32_t val)
{
    parafat.setPara(id, val);
}

/* P1 依赖注入（2026-09-29）：TCP 参数重载（User 层实现，内部 getPara 直读参数镜像）。
   4G 层每次发起/重连 TCP 前经 Net4G_SetTcpParamsReload() 注册的钩子调用 →
   U 盘导入 NET_TCP_ENABLE/IP/PORT 即生效，无需重启；菜单修改（写全局+setPara）保持一致。 */
void User_TcpParamsReload(void)
{
    uint32_t val;
    if (parafat.getPara(NET_TCP_ENABLE, &val) == GET_PARA_OK) tcpenable = (uint8_t)val;
    if (parafat.getPara(NET_TCP_IP, &val) == GET_PARA_OK)     *(uint32_t*)tcpconfig = val;
    if (parafat.getPara(NET_TCP_PORT, &val) == GET_PARA_OK)   tcpport = (uint16_t)val;
    if (parafat.getPara(NET_4G_MODEL, &val) == GET_PARA_OK) g4GModel = (uint8_t)val;
}

/* P2 依赖反转（2026-09-30）：TCP 数据分发包装，转发到本文件实现的 Common_Data_Process(&ch_4G, ...)。
   经 Net4G_SetTcpDataDispatch() 注册给 4G 层，使 4G 传输层不再直接调用本文件的协议分发函数。 */
static uint8_t* User_TcpDataDispatch(uint8_t* buf, uint16_t len, uint16_t* out_len)
{
    return Common_Data_Process(&ch_4G, buf, len, out_len);
}

/* 各通道升级实例的"通信超时"喂狗：由 TIMER6 中断里的 CheckUpDgradeTime() 每 0.5s 调用一次。
   每次收到升级帧 UpDateFlash() 都会把 isUpDataTimeOut 重置为 60(TIMEOUT)，即 30s 无帧判超时；
   CheckUpgradeTimeOut() 归零时会调用 ErrEscUpData() 清 UpdateFlag —— 设备自动退出升级模式。
   修复背景：原实现只喂全局单例 comUpgrade，而实际升级跑在各通道的 ch->upgrade 上，
   现场卡死时读到 ch_UART.upgrade.isUpDataTimeOut 恒为满值 60、UpdateFlag 恒为 1，
   设备把所有收到的帧都当升级帧解析，只能断电恢复。 */
extern "C" void CheckChannelsUpgradeTime(void)
{
	ch_UART.upgrade.CheckUpgradeTimeOut();
	ch_TCP.upgrade.CheckUpgradeTimeOut();
	ch_4G.upgrade.CheckUpgradeTimeOut();
}


//初始化电流电压校准参数



//初始化flash及内存空间
/* P2: parafat 实例定义迁至 BSP/PARAFAT/parafat.cpp（extern 声明见 Cparafat.h） */

CanPortA can0(CAN0_PERIPH);
CanPortB can1(CAN1_PERIPH);

uint8_t gParaTable[sizeof(ParaTableEntry)*TOTAL_PARA_COUNT];
uint8_t gRamTable[TOTAL_PARA_SIZE];

// 错峰独立参数区（parafatPeak，Flash 0x08081000，与主参数区不同页）
/* P2: parafatPeak 实例定义迁至 BSP/PARAFAT/parafat.cpp（extern 见 PeakShavingManager.h） */
uint8_t gParaTablePeak[sizeof(ParaTableEntry)*TOTAL_PARA_COUNT];
uint8_t gRamTablePeak[TOTAL_PARA_SIZE];

// 配电单元独立参数区（parafatPdu，Flash 0x08082000，紧接错峰参数之后，占 4KB）
// 12 路 × 15 槽 = 180 项，ID 空间 1..180（< MAX_VALID_PARANAME 250）
/* P2: parafatPdu 实例定义迁至 BSP/PARAFAT/parafat.cpp（extern 声明于使用方） */
uint8_t gParaTablePdu[sizeof(ParaTableEntry)*TOTAL_PARA_COUNT];
uint8_t gRamTablePdu[TOTAL_PARA_SIZE];

uint16_t BattVolt;
int16_t battI1,battI2,BaseBattI1,BaseBattI2,showBatt1,showBatt2;


uint8_t hour, min, sec,ampm;

PowerDownConfig downConfig_t={(uint16_t *)&BattVolt,&hour,&min,NULL};


uint8_t sendbuf1363[4096+18];//定义 数据段长+数据段长
uint8_t recvbuf1363[1046];//升级,数据,DMA/ISR填充后通过volatile recvDatLen同步
volatile uint16_t recvDatLen = 0;

uint8_t netsendbuf[2048];



uint32_t acLastedTime = 0,battLastedTime = 0;

static void KeyLongPressCb(KEY_Config *k)
{
    /* ESC 长按（阈值见 key.h 的 KEY_ESC_LONGPRESS_MS，当前 3s）-> 复位重启监控。
       与 Enter 长按保存走同一套机制：keyScan() 状态机到点 -> keyLongPressed()
       -> 本回调，区别只在各键自己的 longPressMs 阈值。 */
    if (k == &key.key_esc) {
        SoftReset();                     // 直接重启（不返回）
        return;
    }

    if (k == &key.key_enter) {
        parafat.commitDirtyParams();
        parafatPdu.commitDirtyParams();    // PDU 配电单元参数落盘
        parafatPeak.commitDirtyParams();   // 错峰参数落盘
    }
}

static bool KeyEnterGateCb(KEY_Config *k)
{
   Item **cur = display.getCurScreen();
   extern uint8_t g_auth_level;
    // 不在任何参数设置页 → 放行（导航不受限）
    if (!isParamSettingPage(cur) && !isUserSettingPage(cur))
        return true;

    // 在参数页 → 按权限判断
    if (g_auth_level == AUTH_ADMIN)
        return isParamSettingPage(cur);   // 管理员：全参数页
    if (g_auth_level == AUTH_USER)
        return isUserSettingPage(cur);    // 用户：部分页

    return false;  // 未授权，参数页拦截
}


// ==============================
// Modbus CRC16 标准算法
// ==============================
uint16_t Modbus_CRC16(uint8_t *pdata, uint16_t len)
{
    uint16_t crc = 0xFFFF;
    uint16_t i, j;

    for(i = 0; i < len; i++)
    {
        crc ^= pdata[i];
        for(j = 0; j < 8; j++)
        {
            if(crc & 0x0001)
            {
                crc >>= 1;
                crc ^= 0xA001;
            }
            else
            {
                crc >>= 1;
            }
        }
    }
    return crc;
}


// ==============================
// Modbus RTU 帧合法性校验函数
// 返回：1 = 有效帧    0 = 无效帧
// ==============================
uint8_t CheckModbusRTUFrame(uint8_t *pbuf, uint16_t len)
{
    uint16_t cal_crc;    // 计算的CRC
    uint16_t rcv_crc;    // 收到的CRC

    // 1. 空指针 / 长度非法
    if(pbuf == NULL || len < 4 || len > 256)
    {
        return 0;
    }

    // 2. 从机地址不能是 0x00（广播可根据需求打开）
    if(pbuf[0] == 0x00)
    {
        // 若允许广播地址，注释此行
        // return 0;
    }

    // 3. 功能码范围判断（标准Modbus功能码）
    if(pbuf[1] < 0x01 || pbuf[1] > 0x7F)
    {
        return 0;
    }

    // 4. 提取帧中的 CRC (最后两个字节，低字节在前)
    rcv_crc = ((uint16_t)pbuf[len-1] << 8) | pbuf[len-2];

    // 5. 计算 CRC (除最后2个字节外，全部参与计算)
    cal_crc = Modbus_CRC16(pbuf, len - 2);

    // 6. 校验对比
    if(cal_crc == rcv_crc)
    {
        return 1;   // 有效Modbus帧
    }
    else
    {
        return 0;   // 校验错误
    }
}








#define MAX_LEN 1046


uint8_t *DealWithData_Channel(
    Channel_T *ch,
    uint8_t *pdat,
    uint16_t *plen
)
{
    *plen = 0;
    if (!ch || !pdat) return NULL;

    if (pdat[0] == 0x7E)
    {
        if (ch->ydt1363.Get1363Data(pdat) == 0)
            return ch->ydt1363.m_senddata;

        if (ch->ydt1363.DuleWith1363Data())
            return ch->ydt1363.m_senddata;
    }
    else if (ch->isModBusRtu)
    {
        ch->isModBusRtu = 0;
    }

    return NULL;
}




uint8_t *Common_Data_Process(
    Channel_T *ch,
    uint8_t *pbuf,
    uint16_t datlen,
    uint16_t *out_len
)
{
    *out_len = 0;
    if (!ch || !pbuf) return NULL;

    // ==========================================
    // 【你的核心思路：两种情况合并判断】
    // ==========================================
    uint8_t need_upgrade = 0;

    // 情况1：已经在升级中
    if (ch->upgrade.IsInUpgrade())
    {
        need_upgrade = 1;
    }
    // 情况2：未升级，但收到了 MNC-EN 升级命令
    else
    {
        for (uint16_t t = 0; t < MAX_LEN - 6; t++)
        {
            if ((pbuf[t]   == 'M') && (pbuf[t+1] == 'N') &&
                (pbuf[t+2] == 'C') && (pbuf[t+3] == '-') &&
                (pbuf[t+4] == 'E') && (pbuf[t+5] == 'N'))
            {
                ch->upgrade.SetUpgrade(&pbuf[t]); // 进入升级
                need_upgrade = 1;
                break;
            }
        }
    }

    // ==========================================
    // 统一：只要需要升级，全部交给升级模块处理
    // 【关键：第一帧绝对不会丢！】
    // ==========================================
    if (need_upgrade)
    {
        return ch->upgrade.handle_received_data(out_len);
    }

    // ==========================================
    // 正常业务流程（1363 / Modbus）
    // ==========================================
    uint16_t t = 0;
    for (t = 0; t < MAX_LEN; t++)
    {
        if (pbuf[t] == 0x7E) break;
    }

    if (t >= MAX_LEN)
    {
        if (CheckModbusRTUFrame(pbuf, datlen) == 0)
            return NULL;
        t = 0;
        ch->isModBusRtu = 1;
    }

    return DealWithData_Channel(ch, &pbuf[t], out_len);
}




// ============================================================
// 统一帧处理（所有通道共用）
// ============================================================
bool ChannelOnRecvFrame(Channel_T *ch)
{
    uint16_t sendLen = 0;
    uint8_t *psend = Common_Data_Process(ch, ch->rxBuffer, *ch->rxLength, &sendLen);

    if (psend == NULL)
        return false;  // 噪声/无效数据

    if (sendLen == 0)
        sendLen = strlen((const char *)psend);

    if (psend && sendLen > 0)
        ch->send(psend, sendLen);

    return true;
}


bool UartOnRecvFrame(Channel_T *ch)
{
    return ChannelOnRecvFrame(ch);
}


uint8_t * NetOnRecvFrame(uint8* rx_buf, uint16 rx_len, uint16* out_tx_len)
{
    static volatile uint16_t tcpRxLen;
    ch_TCP.rxBuffer = rx_buf;
    tcpRxLen = rx_len;
    ch_TCP.rxLength = &tcpRxLen;

    ChannelOnRecvFrame(&ch_TCP);

    *out_tx_len = 0;
    return NULL;  // 已通过 ch_TCP.send 发送
}





/* 按固定字节数下发 ASCII 字符串(不足补 0x00)，用于厂家信息各定长字段 */
static void SysAsciiFill(CYDT1363* pDev, const char *s, uint8_t len)
{
    for (uint8_t i = 0; i < len; i++) {
        uint8_t c = 0x00;
        if (s != NULL && s[i] != '\0') c = (uint8_t)s[i];
        pDev->SetOneByteData(c);
    }
}

/* 获取设备(监控模块)厂家信息 —— CID2=51H（表格A5-9/A5-10/A5-11）
   请求：SOI VER ADR CID1 51H LENGTH(0000H) CHKSUM EOI（LENID=00H，无COMMAND_INFO）
   响应：SOI VER ADR RTN LENGTH DATA_INFO CHKSUM EOI
   DATA_INFO(90字节，全部ASCII，不足位补00H)：
     采集器名称(30) + 软件版本(20) + 厂家名称(20) + 设备编号(20)
   说明：本命令与 CID1 无关，任意 CID1 均可响应（见 Ydt1363Version 的 CID2 兜底路由）。 */
bool ydtDevInfo(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    char buf[32];

    /* 1) 采集器名称(30字节) */
    SysAsciiFill(pDev, SYS_COLLECTOR_NAME, 30);

    /* 2) 软件版本(20字节)：V主.次.编译序号(4位补零) */
    buf[0] = '\0';
    snprintf(buf, sizeof(buf), "V%d.%d.%04u",
             SYS_VER_MAIN, SYS_VER_SUB, (unsigned int)SYS_BUILD_NUM);
    SysAsciiFill(pDev, buf, 20);

    /* 3) 厂家名称(20字节)：来自主参数，默认 "Mentech-power" */
    SysGetFactoryName(buf, sizeof(buf));
    SysAsciiFill(pDev, buf, 20);

    /* 4) 设备编号(20字节) */
    SysAsciiFill(pDev, SYS_DEVICE_SN, 20);

    return true;
}

/* 获取监控模块时间 —— CID2=4DH（表格A5-1/A5-2）
   请求：SOI VER ADR CID1 4DH LENGTH(0000H) CHKSUM EOI（LENID=00H，无数据）
   响应：SOI VER ADR RTN LENGTH DATA_INFO CHKSUM EOI（LENID=0EH）
   DATA_INFO = DATA_TIME(7字节，表格A3-3)：
     年(2字节整型,高字节在前) + 月(1) + 日(1) + 时(1) + 分(1) + 秒(1)
   说明：协议A5章"通用命令"，任意 CID1 均可响应。 */
bool ydtTimeGet(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    uint8_t yy = 0, mo = 0, dd = 0, wk = 0, hh = 0, mi = 0, ss = 0, ap = 0;
    rtc_get_date(&yy, &mo, &dd, &wk);
    rtc_get_time(&hh, &mi, &ss, &ap);

    uint16_t year = (uint16_t)(START_YEAR + yy);       // RTC年份0~99 → 2000~2099

    pDev->SetOneByteData((uint8_t)(year >> 8));        // 年 高字节(整型数先高后低)
    pDev->SetOneByteData((uint8_t)(year & 0xFF));      // 年 低字节
    pDev->SetOneByteData(mo);                          // 月
    pDev->SetOneByteData(dd);                          // 日
    pDev->SetOneByteData(hh);                          // 时
    pDev->SetOneByteData(mi);                          // 分
    pDev->SetOneByteData(ss);                          // 秒

    return true;
}

/* 设定监控模块时间 —— CID2=4EH（表格A5-3/A5-4）
   请求：SOI VER ADR CID1 4EH LENGTH(000EH) COMMAND_INFO CHKSUM EOI
   COMMAND_INFO = COMMAND_TIME(7字节，表格A3-3)：
     年(2字节整型,高字节在前) + 月 + 日 + 时 + 分 + 秒
   响应：LENID=00H（空）
   注：年份允许 2000~2099，超范围回 RTN=06H(无效数据)；星期由 rtc_get_week() 自动计算；
       协议A5章"通用命令"，任意 CID1 均可响应。 */
bool ydtTimeSet(CYDT1363* pDev)
{
    if (pDev == NULL) return false;

    /* 取 COMMAND_INFO 首地址(COM:ASCII十六进制 / MQTT:二进制)，逐字节解析出 7 字节时间 */
    uint8_t *p = NULL;
    if (!pDev->GetCommandData(&p, false)) return false;

    uint8_t t[7] = {0};
    if (pDev->GetInputType() == MQTT_INPUT) {
        for (uint8_t i = 0; i < 7; i++) t[i] = p[i];
    } else {
        for (uint8_t i = 0; i < 7; i++) {
            if (pDev->AsciitoHex(&t[i], &p[2 * i]) == 0) {
                pDev->SetInvalidCode(6);               // 报文格式错误
                return true;
            }
        }
    }

    uint16_t year = (uint16_t)(((uint16_t)t[0] << 8) | t[1]);
    uint8_t  mo = t[2], dd = t[3], hh = t[4], mi = t[5], ss = t[6];

    if (year < START_YEAR || year > END_YEAR) {
        pDev->SetInvalidCode(6);                       // 年份超范围：无效数据
        return true;
    }
    if (mo < 1) mo = 1; if (mo > 12) mo = 12;
    if (dd < 1) dd = 1; if (dd > 31) dd = 31;
    if (hh > 23) hh = 23;
    if (mi > 59) mi = 59;
    if (ss > 59) ss = 59;

    uint8_t wk = rtc_get_week(year, mo, dd);           // 自动计算星期
    rtc_set_date((uint8_t)(year - START_YEAR), mo, dd, wk);
    rtc_set_time(hh, mi, ss, 0);

    return true;
}

// ==============================================
// YDT1363中间层接口
// ydtmap ydt1363映射表  //不同版本应对应不同的映射表
// mapLen ydt1363映射表长度
// pDev  CYDT1363 实例对象指针
// ==============================================
bool Ydt1363Version(ydtmap *ydtmap,uint8_t mapLen,CYDT1363* pDev)
{ bool ret = false;
	      
	  if(pDev == NULL||ydtmap == NULL) return false;
	
	  int i;
    for ( i = 0; i < mapLen; i++) {
        if (ydtmap[i].CidCode == pDev->m_CID) {
					
           ret = ydtmap[i].fun(pDev);  // 调用匹配的函数
				
          if(pDev->GetInputType()==MQTT_INPUT){			
						 break;
					 }						
					 if(ret){
					  pDev->ReturnValidData();
					 }

					   break;
            
        }
    }
		
		if(i == mapLen){
			 /* 协议A5章"通用命令"：与 CID1 无关，映射表未命中时按 CID2 兜底，使任意 CID1 均可响应
			    4DH 获取监控模块时间 / 4EH 设定监控模块时间 / 51H 获取设备(监控模块)厂家信息 */
			 bool handled = false;
			 switch(pDev->m_CID & 0x00FF){
				 case 0x4D: ret = ydtTimeGet(pDev); handled = true; break;
				 case 0x4E: ret = ydtTimeSet(pDev); handled = true; break;
				 case 0x51: ret = ydtDevInfo(pDev); handled = true; break;
				 default: break;
			 }
			 if(handled){
				 if(pDev->GetInputType()!=MQTT_INPUT && ret){
					 pDev->ReturnValidData();
				 }
			 } else {
				 pDev->ReturnInvalidData(4);//无效CID
			 }
			 ret = true;
		}
	
		return ret;
}






/* ============ YDT1363 协议版本路由表 ============
   平台用哪个版本请求，就路由到该版本的映射表；表内无匹配版本 -> RTN=01H(VER错)。
   新增协议版本：在 ydtV30Map 等实现后，往本表追加一行即可。 */
typedef struct {
    uint8_t  ver;    /* 协议版本号(VER)，如 0x22/0x30 */
    ydtmap  *map;    /* 该版本的 CID 映射表 */
    uint8_t  len;    /* 映射表长度 */
} ydtVerRoute_t;

static const ydtVerRoute_t g_ydtVerRoute[] = {
    { 0x22, ydtV22Map, 0 },   /* V2.2 */
    { 0x30, ydtV30Map, 0 },   /* V3.0 */
};
#define YDT_VER_ROUTE_CNT (sizeof(g_ydtVerRoute)/sizeof(g_ydtVerRoute[0]))

/* 按版本查映射表；找到返回 true 并输出 map/len，否则返回 false。
   len==0 表示"运行时取该版本的默认表长"（V2.2->v22MapLen, V3.0->v30MapLen） */
static bool Ydt1363FindRoute(uint8_t ver, ydtmap **outMap, uint8_t *outLen)
{
    for (uint8_t i = 0; i < YDT_VER_ROUTE_CNT; i++) {
        if (g_ydtVerRoute[i].ver == ver) {
            *outMap = g_ydtVerRoute[i].map;
            uint8_t len = g_ydtVerRoute[i].len;
            if (len == 0) {
                len = (ver == 0x30) ? v30MapLen : v22MapLen;
            }
            *outLen = len;
            return true;
        }
    }
    return false;
}

bool External1363ProtocolHandler(CYDT1363* pDev)
{
	bool ret = true;
    if (pDev == NULL) return false;
    const uint8_t Version = pDev->GetVersion();

    ydtmap *map = NULL;
    uint8_t len = 0;
    if (Ydt1363FindRoute(Version, &map, &len)) {
        ret = Ydt1363Version(map, len, pDev);   /* 路由到对应版本映射表 */
    } else { // 版本不存在：返回协议定义的 RTN=01H(VER错)
        pDev->ReturnInvalidData(1);
        ret = true;
    }

     return ret;
}


void Mqtt1363ProtocolHandler(PollList* pThis,uint8_t * sendbuf)
{
	 CYDT1363 Dev;  
    if (pThis == NULL || sendbuf) {
			 pThis->rtn = 6;//无效指令
			 
		}
		memset(sendbuf,0,JSON_BUF_SIZE);
		Dev.ClrSendBuf();//清空上次发送，复位长度
		Dev.SetCid(pThis->cid1,pThis->cid2);
		Dev.Init(sendbuf,1);
		Dev.SetInputType(MQTT_INPUT);
		Dev.SetGid(pThis->gid);
		Dev.SetDatbuf((uint8_t *)pThis->data);
	 
    const uint8_t Version = pThis->ver;

    ydtmap *map = NULL;
    uint8_t len = 0;
    if (Ydt1363FindRoute(Version, &map, &len)) {
        pThis->rtn = Ydt1363Version(map, len, &Dev) ? Dev.GetRtn() : 6;
    } else { // 版本不存在：返回协议定义的 RTN=01H(VER错)
        pThis->rtn = 1;
    }
   
    
}





/*
uint8_t * NetDealWithData(uint8* rx_buf, uint16 rx_len, uint16* out_tx_len)
{
	 static uint8_t send_buf[2048] = {0};
		
	 if((rx_buf == NULL)||(out_tx_len == NULL)) return NULL;
	
	 * out_tx_len = 0;//初始发送数据长度设为0
	
	 memset(send_buf,0,2048);//调用前清空发送缓冲
	 
	 
		 if(rx_buf[0] == 0x7E){
		 
			 CYDT1363 net1363;
			 
			 net1363.Init(send_buf,1);
			 
			 net1363.RegisterCallBack(External1363ProtocolHandler);
			 
			if(net1363.Get1363Data(rx_buf)==0){ //接收校验
				
			* out_tx_len = strlen((const char *)send_buf);
				
			return net1363.m_senddata;//返回错误信息(长度或校验错误）
			}
			
			net1363.DuleWith1363Data();//处理打包数据
			
			* out_tx_len = strlen((const char *)send_buf);
			
			return net1363.m_senddata;//返回打包信息
	}
	//else if()
}


*/







// ==============================================
// 参数初始化
// ==============================================
/* 读取厂家名称：主参数 SYS_FACTORY_NAME0~4(5×4字节) → 20字节ASCII(按字符顺序,高字节在前)。
   out 末尾自动补 '\0'；参数缺失或读失败的字节填 0。 */
void SysGetFactoryName(char *out, uint8_t outSize)
{
    if (out == NULL || outSize == 0) return;
    uint8_t n = (uint8_t)(((uint16_t)(outSize - 1) < 20u) ? (outSize - 1) : 20u);
    for (uint8_t i = 0; i < n; i++) out[i] = 0;
    for (uint8_t g = 0; g < 5; g++) {
        uint32_t v = 0;
        if (parafat.getPara((uint16_t)(SYS_FACTORY_NAME0 + g), &v) != GET_PARA_OK) continue;
        for (uint8_t b = 0; b < 4; b++) {
            uint8_t idx = (uint8_t)(g * 4 + b);
            if (idx >= n) break;
            out[idx] = (char)((v >> (24 - b * 8)) & 0xFF);   // 高字节在前=字符顺序
        }
    }
    out[n] = '\0';
}

void FlashParaInit(void)
{
      parafat.initParaData(FLASH_PARA,gParaTable,gRamTable);
	   //创建参数
	
//校准参数	
			parafat.increatePara(K_I1_A, PARAM_TYPE_4_BYTE, *(uint32_t *)&calib_param_1.kia); //若传入的是浮点数，应取地址，将地址强制转为整数，再解引用。
			parafat.increatePara(K_I1_NA, PARAM_TYPE_4_BYTE, *(uint32_t *)&calib_param_1.kina); 
			parafat.increatePara(K_U1, PARAM_TYPE_4_BYTE, *(uint32_t *)&calib_param_1.ku); 
			parafat.increatePara(ZERO_I1_A, PARAM_TYPE_4_BYTE, calib_param_1.ia_zero); 
			parafat.increatePara(ZERO_I1_NA, PARAM_TYPE_4_BYTE, calib_param_1.ina_zero); 
			parafat.increatePara(ZERO_U1, PARAM_TYPE_4_BYTE, calib_param_1.u_zero); 
		parafat.increatePara(K_I2_A, PARAM_TYPE_4_BYTE, *(uint32_t *)&calib_param_2.kia); 
		parafat.increatePara(K_I2_NA, PARAM_TYPE_4_BYTE, *(uint32_t *)&calib_param_2.kina);  
		parafat.increatePara(ZERO_I2_A, PARAM_TYPE_4_BYTE, calib_param_2.ia_zero); 
		parafat.increatePara(ZERO_I2_NA, PARAM_TYPE_4_BYTE, calib_param_2.ina_zero);
		/* P1 补注册(2026-09-18)：以下10个标定参数原先只有宏定义、从未注册，
		   导致 FunCallBacK.cpp 的 calib1SaveCallback/calib2SaveCallback 中
		   "先 getPara 判 GET_PARA_OK 再 setPara" 的写法恒失败，标定值无法持久化。
		   注：increatePara 内部按 ID 升序插入，故此处追加不影响既有参数的 RAM 地址。 */
		parafat.increatePara(K_I1_B,     PARAM_TYPE_4_BYTE, *(uint32_t *)&calib_param_1.kib);//电流采样1B正增益
		parafat.increatePara(ZERO_I1_B,  PARAM_TYPE_4_BYTE, calib_param_1.ib_zero);        //电流采样1B正零点
		parafat.increatePara(K_I1_NB,    PARAM_TYPE_4_BYTE, *(uint32_t *)&calib_param_1.kinb);//电流采样1B负增益
		parafat.increatePara(ZERO_I1_NB, PARAM_TYPE_4_BYTE, calib_param_1.inb_zero);       //电流采样1B负零点
		parafat.increatePara(K_I2_B,     PARAM_TYPE_4_BYTE, *(uint32_t *)&calib_param_2.kib);//电流采样2B正增益
		parafat.increatePara(ZERO_I2_B,  PARAM_TYPE_4_BYTE, calib_param_2.ib_zero);        //电流采样2B正零点
		parafat.increatePara(K_I2_NB,    PARAM_TYPE_4_BYTE, *(uint32_t *)&calib_param_2.kinb);//电流采样2B负增益
		parafat.increatePara(ZERO_I2_NB, PARAM_TYPE_4_BYTE, calib_param_2.inb_zero);       //电流采样2B负零点
		parafat.increatePara(K_U2,       PARAM_TYPE_4_BYTE, *(uint32_t *)&calib_param_2.ku);//电压采样2增益
		parafat.increatePara(ZERO_U2,    PARAM_TYPE_4_BYTE, calib_param_2.u_zero);         //电压采样2零点
	
	//硬件DC offset偏置（2片×3通道）
		parafat.increatePara(DC_OFFSET_1_A, PARAM_TYPE_4_BYTE, (uint32_t)calib_param_1.dc_offset_a);
		parafat.increatePara(DC_OFFSET_1_B, PARAM_TYPE_4_BYTE, (uint32_t)calib_param_1.dc_offset_b);
		parafat.increatePara(DC_OFFSET_1_U, PARAM_TYPE_4_BYTE, (uint32_t)calib_param_1.dc_offset_u);
	parafat.increatePara(DC_OFFSET_2_A, PARAM_TYPE_4_BYTE, (uint32_t)calib_param_2.dc_offset_a);
	parafat.increatePara(DC_OFFSET_2_B, PARAM_TYPE_4_BYTE, (uint32_t)calib_param_2.dc_offset_b);
	parafat.increatePara(DC_OFFSET_2_U, PARAM_TYPE_4_BYTE, (uint32_t)calib_param_2.dc_offset_u);

	//RN8209有效值Offset硬件补偿（IARMSOS/IBRMSOS，4字节容器存储，高16位为0）
	parafat.increatePara(RMSOS_I1_A, PARAM_TYPE_4_BYTE, (uint32_t)(uint16_t)calib_param_1.ia_rmsos);
	parafat.increatePara(RMSOS_I1_B, PARAM_TYPE_4_BYTE, (uint32_t)(uint16_t)calib_param_1.ib_rmsos);
	parafat.increatePara(RMSOS_I2_A, PARAM_TYPE_4_BYTE, (uint32_t)(uint16_t)calib_param_2.ia_rmsos);
	parafat.increatePara(RMSOS_I2_B, PARAM_TYPE_4_BYTE, (uint32_t)(uint16_t)calib_param_2.ib_rmsos);
	
//电池参数	
			parafat.increatePara(PB_EN_PARA, PARAM_TYPE_4_BYTE,  0x000A0101); //bit0=自动均充使能,bit8=电池类型(1=铅酸)
			parafat.increatePara(PB_SET_DELAY, PARAM_TYPE_4_BYTE, 0x01B40578);
			parafat.increatePara(PB_SET_THD, PARAM_TYPE_4_BYTE, 0x05010000); // 均充启动系数5=0.05C / 退出系数1=0.01C（见 PbBatteryManager.h）
			parafat.increatePara(PB_RATE_CAP, PARAM_TYPE_4_BYTE, 0x0A0A0A0A);
			parafat.increatePara(PB_CUR_EN, PARAM_TYPE_4_BYTE, 0x01000000);//
			parafat.increatePara(PB_CUR_RANGE, PARAM_TYPE_4_BYTE, 0x14141414);//设置默认值为200A
			parafat.increatePara(PB_FLOAT_EQUAL, PARAM_TYPE_4_BYTE, 0x14E61608);
			parafat.increatePara(PB_TEST_LOW, PARAM_TYPE_4_BYTE, 0x12C012C0);
			parafat.increatePara(PB_SET_EQUAL_PERIOD, PARAM_TYPE_4_BYTE, 1800); //周期均充默认180天(0.1天精度)
		parafat.increatePara(PB_SET_AUTO_EQUAL_EN, PARAM_TYPE_4_BYTE, 1);  //周期均充使能(默认开启, ParaFat仅支持4字节参数)

//厂家名称(20字节ASCII,5x4字节; 默认"Mentech-power", 按字符顺序(高字节在前)打包)
		parafat.increatePara(SYS_FACTORY_NAME0, PARAM_TYPE_4_BYTE, 0x4D656E74); //"Ment"
		parafat.increatePara(SYS_FACTORY_NAME1, PARAM_TYPE_4_BYTE, 0x6563682D); //"ech-"
		parafat.increatePara(SYS_FACTORY_NAME2, PARAM_TYPE_4_BYTE, 0x706F7765); //"powe"
		parafat.increatePara(SYS_FACTORY_NAME3, PARAM_TYPE_4_BYTE, 0x72000000); //"r" + 补0
		parafat.increatePara(SYS_FACTORY_NAME4, PARAM_TYPE_4_BYTE, 0x00000000); //补0
			
//告警参数			

			parafat.increatePara(ALARM_PRIO_DEV_AC,     PARAM_TYPE_4_BYTE, 0xFFFFFFFF);
			parafat.increatePara(ALARM_PRIO_DEV_DC,     PARAM_TYPE_4_BYTE, 0xFFFFFFFF);
			parafat.increatePara(ALARM_PRIO_DEV_BATTERY,PARAM_TYPE_4_BYTE, 0xFFFFFFFF);
			parafat.increatePara(ALARM_PRIO_DEV_MODULE, PARAM_TYPE_4_BYTE, 0xFFFFFFFF);
			parafat.increatePara(ALARM_PRIO_DEV_MONITOR,PARAM_TYPE_4_BYTE, 0xFFFFFFFF);
			parafat.increatePara(ALARM_PRIO_DEV_SWITCH, PARAM_TYPE_4_BYTE, 0xFFFFFFFF);

			parafat.increatePara(AC_VOLT_THD,PARAM_TYPE_4_BYTE,(2800<<16)|1500);
			parafat.increatePara(AC_FRQ_THD,PARAM_TYPE_4_BYTE,(520<<16)|480);
			parafat.increatePara(TEMP_THD,PARAM_TYPE_4_BYTE,(6000<<16)|1000);
			parafat.increatePara(HUMI_THD,PARAM_TYPE_4_BYTE,(9500<<16)|3500);
			parafat.increatePara(DC_VOLT_THD,PARAM_TYPE_4_BYTE,(5800<<16)|4500);
			
			parafat.increatePara(DI_MODE_CONFIG,PARAM_TYPE_4_BYTE,0);//DI工作模式，所有DI全使能
			
			parafat.increatePara(DI_ALARM_TYPE1,PARAM_TYPE_4_BYTE,(MONITOR_DOOR<<24)|
																													 (MONITOR_WATER<<16)|
																													 (MONITOR_SMOKE<<8)|
																													 (MONITOR_LIGHTNING_PROTECTION));
																											
			parafat.increatePara(DI_ALARM_TYPE2,PARAM_TYPE_4_BYTE,(MONITOR_FAN<<24)|
																													 (MONITOR_AIR_CONDITIONER<<16)|
																													 (MONITOR_GENERATOR<<8)|
																													 (MONITOR_LOAD_FUSE));	

			parafat.increatePara(DI_ALARM_TYPE3,PARAM_TYPE_4_BYTE,(MONITOR_BATT_FUSE<<24)|
																													 (MONITOR_ENV_TEMP<<16)|
																													 (0<<8)|
																													 (0));	





//下电参数

    	parafat.increatePara(DO_DOWN_CH1_PARA1,PARAM_TYPE_4_BYTE,(4700<<16)|5000);
      parafat.increatePara(DO_DOWN_CH1_PARA2,PARAM_TYPE_4_BYTE,(50<<16)|10);// KWH/AH
			parafat.increatePara(DO_DOWN_CH1_PARA3,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));//使能/时/分钟
			parafat.increatePara(DO_DOWN_CH1_PARA4,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));//使能/时/分钟
      parafat.increatePara(DO_DOWN_CH1_PARA5,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));//使能/时/分钟
			parafat.increatePara(DO_DOWN_CH1_PARA6,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));//使能/时/分钟
			parafat.increatePara(DO_DOWN_CH1_PARA7,PARAM_TYPE_4_BYTE,(POWER_DOWN_VOLTAGE<<16)|0);//电压下电/禁用

      parafat.increatePara(DO_DOWN_CH2_PARA1,PARAM_TYPE_4_BYTE,(4700<<16)|5000);
      parafat.increatePara(DO_DOWN_CH2_PARA2,PARAM_TYPE_4_BYTE,(50<<16)|10);// KWH/AH
			parafat.increatePara(DO_DOWN_CH2_PARA3,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));//使能/时/分钟
			parafat.increatePara(DO_DOWN_CH2_PARA4,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));//使能/时/分钟
      parafat.increatePara(DO_DOWN_CH2_PARA5,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));//使能/时/分钟
			parafat.increatePara(DO_DOWN_CH2_PARA6,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));//使能/时/分钟
			parafat.increatePara(DO_DOWN_CH2_PARA7,PARAM_TYPE_4_BYTE,(POWER_DOWN_VOLTAGE<<16)|0);//电压下电/定时下电

      // 通道3 下电参数
      parafat.increatePara(DO_DOWN_CH3_PARA1,PARAM_TYPE_4_BYTE,(4700<<16)|5000);
      parafat.increatePara(DO_DOWN_CH3_PARA2,PARAM_TYPE_4_BYTE,(50<<16)|10);
      parafat.increatePara(DO_DOWN_CH3_PARA3,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));
      parafat.increatePara(DO_DOWN_CH3_PARA4,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));
      parafat.increatePara(DO_DOWN_CH3_PARA5,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));
      parafat.increatePara(DO_DOWN_CH3_PARA6,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));
      parafat.increatePara(DO_DOWN_CH3_PARA7,PARAM_TYPE_4_BYTE,(POWER_DOWN_VOLTAGE<<16)|0);

      // 通道4 下电参数
      parafat.increatePara(DO_DOWN_CH4_PARA1,PARAM_TYPE_4_BYTE,(4700<<16)|5000);
      parafat.increatePara(DO_DOWN_CH4_PARA2,PARAM_TYPE_4_BYTE,(50<<16)|10);
      parafat.increatePara(DO_DOWN_CH4_PARA3,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));
      parafat.increatePara(DO_DOWN_CH4_PARA4,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));
      parafat.increatePara(DO_DOWN_CH4_PARA5,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));
      parafat.increatePara(DO_DOWN_CH4_PARA6,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));
      parafat.increatePara(DO_DOWN_CH4_PARA7,PARAM_TYPE_4_BYTE,(POWER_DOWN_VOLTAGE<<16)|0);

      // 通道5 下电参数
      parafat.increatePara(DO_DOWN_CH5_PARA1,PARAM_TYPE_4_BYTE,(4700<<16)|5000);
      parafat.increatePara(DO_DOWN_CH5_PARA2,PARAM_TYPE_4_BYTE,(50<<16)|10);
      parafat.increatePara(DO_DOWN_CH5_PARA3,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));
      parafat.increatePara(DO_DOWN_CH5_PARA4,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));
      parafat.increatePara(DO_DOWN_CH5_PARA5,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));
      parafat.increatePara(DO_DOWN_CH5_PARA6,PARAM_TYPE_4_BYTE,PackSchedule(0, 0, 0));
      parafat.increatePara(DO_DOWN_CH5_PARA7,PARAM_TYPE_4_BYTE,(POWER_DOWN_VOLTAGE<<16)|0);

      // 干接点告警联动规则（默认全禁用：enable=0）
      parafat.increatePara(DRY_CONTACT_RULE0,  PARAM_TYPE_4_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_RULE1,  PARAM_TYPE_4_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_RULE2,  PARAM_TYPE_4_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_RULE3,  PARAM_TYPE_4_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_RULE4,  PARAM_TYPE_4_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_RULE5,  PARAM_TYPE_4_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_RULE6,  PARAM_TYPE_4_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_RULE7,  PARAM_TYPE_4_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_RULE8,  PARAM_TYPE_4_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_RULE9,  PARAM_TYPE_4_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_RULE10, PARAM_TYPE_4_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_RULE11, PARAM_TYPE_4_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_RULE12, PARAM_TYPE_4_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_RULE13, PARAM_TYPE_4_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_RULE14, PARAM_TYPE_4_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_RULE15, PARAM_TYPE_4_BYTE, 0);
      // 干接点常态电平（默认常态低=0）
      parafat.increatePara(DRY_CONTACT_LVL0, PARAM_TYPE_1_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_LVL1, PARAM_TYPE_1_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_LVL2, PARAM_TYPE_1_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_LVL3, PARAM_TYPE_1_BYTE, 0);
      parafat.increatePara(DRY_CONTACT_LVL4, PARAM_TYPE_1_BYTE, 0);


      parafat.increatePara(PASS_WORD_FLASH, PARAM_TYPE_4_BYTE, 0x2FBD);
//      parafat.increatePara(PARA_RUNMON_EN,   PARAM_TYPE_4_BYTE, 0);  // 位图存使能状态
//      parafat.increatePara(PARA_EVENTMON_EN, PARAM_TYPE_4_BYTE, 0);
			
			parafat.increatePara(PARA_RUNMON_EN,   PARAM_TYPE_4_BYTE, 0x001F);  // 5 个变量启用(bits 0~4)
      parafat.increatePara(PARA_EVENTMON_EN, PARAM_TYPE_4_BYTE, 0x007F);  // 7 个事件全部启用(bits 0~6)
			
      parafat.increatePara(PARA_RUNMON_INTERVAL_S, PARAM_TYPE_4_BYTE, DEFAULT_SAMPLE_INTERVAL_S);

//电池下电对应DO路(0~4=第1~5路)，默认第2路(索引1)
parafat.increatePara(DO_BATT_DOWN_CH, PARAM_TYPE_4_BYTE, 1);

//4G参数
parafat.increatePara(NET_TCP_ENABLE, PARAM_TYPE_4_BYTE, 0);
parafat.increatePara(NET_TCP_IP,     PARAM_TYPE_4_BYTE, *(uint32_t*)tcpconfig);
parafat.increatePara(NET_TCP_PORT,   PARAM_TYPE_4_BYTE, 37079);
parafat.increatePara(NET_4G_MODEL, PARAM_TYPE_4_BYTE, MODEL_HZ);

/* 本机网络参数（W5500 本机 IP/掩码/网关）+ SNMP 账户配置（trap 目标 IP / 账户使能）
   ID 139~149，2026-09-21 新增。出厂默认值沿用原硬编码值：
   本机 IP/掩码/网关 与 network.cpp 的 gIP/gMask/gGW 一致；trap 目标与 SnmpTask.cpp 的
   trap_targets[0..3] 一致（admin/USER1/USER2/USER3 → 115/116/117/118）。 */
parafat.increatePara(NET_LOCAL_IP,   PARAM_TYPE_4_BYTE, IP4(192,168,12,112)); // 本机 IP
parafat.increatePara(NET_LOCAL_MASK, PARAM_TYPE_4_BYTE, IP4(255,255,255,0));  // 子网掩码
parafat.increatePara(NET_LOCAL_GW,   PARAM_TYPE_4_BYTE, IP4(192,168,12,1));   // 网关

parafat.increatePara(SNMP_TRAP_IP1,  PARAM_TYPE_4_BYTE, IP4(192,168,12,115)); // admin 的 NMS
parafat.increatePara(SNMP_TRAP_IP2,  PARAM_TYPE_4_BYTE, IP4(192,168,12,116)); // USER1 的 NMS
parafat.increatePara(SNMP_TRAP_IP3,  PARAM_TYPE_4_BYTE, IP4(192,168,12,117)); // USER2 的 NMS
parafat.increatePara(SNMP_TRAP_IP4,  PARAM_TYPE_4_BYTE, IP4(192,168,12,118)); // USER3 的 NMS

// SNMP 4 账户使能合并为 1 个 ID：Byte3=admin / Byte2=USER1 / Byte1=USER2 / Byte0=USER3
parafat.increatePara(SNMP_USER_EN,   PARAM_TYPE_4_BYTE, 0x01010101);  // 4 账户全启用

/* ==================== SNMP 账户密码（ID 147~171，N15）====================
   8 个密码（4 账户 × auth/priv）× 12 字符，按 4 字节/ID 切片。
   字节序与 SYS_FACTORY_NAME 一致：**高字节在前 = 字符顺序**（大端 ASCII）。
   默认值 = 原硬编码密码（12 字符，满足 RFC 3414 的 >=8）
     admin  = "Admin@123456"    USER1~3 = "User@123456"
   ? 默认值与 SnmpTask.cpp 里 users[] 的编译期初值**逐字节相同** ?
      升级后行为与升级前完全一致（密码页未做修改时，加载层写回的还是同一串）。 */
parafat.increatePara(SNMP_PW_ADM_A0, PARAM_TYPE_4_BYTE, 0x41646D69); // "Admi"
parafat.increatePara(SNMP_PW_ADM_A1, PARAM_TYPE_4_BYTE, 0x6E403132); // "n@12"
parafat.increatePara(SNMP_PW_ADM_A2, PARAM_TYPE_4_BYTE, 0x33343536); // "3456"
parafat.increatePara(SNMP_PW_ADM_P0, PARAM_TYPE_4_BYTE, 0x41646D69);
parafat.increatePara(SNMP_PW_ADM_P1, PARAM_TYPE_4_BYTE, 0x6E403132);
parafat.increatePara(SNMP_PW_ADM_P2, PARAM_TYPE_4_BYTE, 0x33343536);

parafat.increatePara(SNMP_PW_U1_A0,  PARAM_TYPE_4_BYTE, 0x55736572); // "User"
parafat.increatePara(SNMP_PW_U1_A1,  PARAM_TYPE_4_BYTE, 0x6E403132); // "n@12"
parafat.increatePara(SNMP_PW_U1_A2,  PARAM_TYPE_4_BYTE, 0x33343536); // "3456"
parafat.increatePara(SNMP_PW_U1_P0,  PARAM_TYPE_4_BYTE, 0x55736572);
parafat.increatePara(SNMP_PW_U1_P1,  PARAM_TYPE_4_BYTE, 0x6E403132);
parafat.increatePara(SNMP_PW_U1_P2,  PARAM_TYPE_4_BYTE, 0x33343536);

parafat.increatePara(SNMP_PW_U2_A0,  PARAM_TYPE_4_BYTE, 0x55736572);
parafat.increatePara(SNMP_PW_U2_A1,  PARAM_TYPE_4_BYTE, 0x6E403132);
parafat.increatePara(SNMP_PW_U2_A2,  PARAM_TYPE_4_BYTE, 0x33343536);
parafat.increatePara(SNMP_PW_U2_P0,  PARAM_TYPE_4_BYTE, 0x55736572);
parafat.increatePara(SNMP_PW_U2_P1,  PARAM_TYPE_4_BYTE, 0x6E403132);
parafat.increatePara(SNMP_PW_U2_P2,  PARAM_TYPE_4_BYTE, 0x33343536);

parafat.increatePara(SNMP_PW_U3_A0,  PARAM_TYPE_4_BYTE, 0x55736572);
parafat.increatePara(SNMP_PW_U3_A1,  PARAM_TYPE_4_BYTE, 0x6E403132);
parafat.increatePara(SNMP_PW_U3_A2,  PARAM_TYPE_4_BYTE, 0x33343536);
parafat.increatePara(SNMP_PW_U3_P0,  PARAM_TYPE_4_BYTE, 0x55736572);
parafat.increatePara(SNMP_PW_U3_P1,  PARAM_TYPE_4_BYTE, 0x6E403132);
parafat.increatePara(SNMP_PW_U3_P2,  PARAM_TYPE_4_BYTE, 0x33343536);

parafat.increatePara(SNMP_PW_CHANGED, PARAM_TYPE_4_BYTE, 0x00000000);  // 8 位全 0 = 都未改过

/* N16：v1/v2c 共存开关 + 团体字（ID 172~179，默认仅 v3 + public/private）
   团体字按 4 字节/ID 大端字符序切片，'\0' 填充空闲字节：
     "public" = 'p''u''b''l' | 'i''c'\0'\0' | \0\0\0\0
     "private"= 'p''r''i''v' | 'a''t''e'\0' | \0\0\0\0' */
parafat.increatePara(SNMP_V1V2C_EN,   PARAM_TYPE_4_BYTE, 0x00000000);  // 默认关闭（仅 v3）
parafat.increatePara(SNMP_COMM_RO0,   PARAM_TYPE_4_BYTE, 0x7075626C);  // "publ"
parafat.increatePara(SNMP_COMM_RO1,   PARAM_TYPE_4_BYTE, 0x69630000);  // "ic"
parafat.increatePara(SNMP_COMM_RO2,   PARAM_TYPE_4_BYTE, 0x00000000);
parafat.increatePara(SNMP_COMM_RW0,   PARAM_TYPE_4_BYTE, 0x70726976);  // "priv"
parafat.increatePara(SNMP_COMM_RW1,   PARAM_TYPE_4_BYTE, 0x61746500);  // "ate"
parafat.increatePara(SNMP_COMM_RW2,   PARAM_TYPE_4_BYTE, 0x00000000);
parafat.increatePara(SNMP_COMM_CHANGED, PARAM_TYPE_4_BYTE, 0x00000000);// 2 位全 0 = 都未改

/* 休眠控制参数（合并 ID，2026-09-20；位域布局见 allpara.h） */
parafat.increatePara(SLEEP_RATIO,   PARAM_TYPE_4_BYTE, ((uint32_t)700 << 16) | 850);   // 高16=休眠带载率70.0% | 低16=唤醒带载率85.0%
parafat.increatePara(SLEEP_TIME,    PARAM_TYPE_4_BYTE, ((uint32_t)1440 << 16) | 30);   // 高16=轮换1440分(24h) | 低16=放电唤醒30分
parafat.increatePara(SLEEP_EN_MIN,  PARAM_TYPE_4_BYTE, ((uint32_t)2 << 16));           // Byte3=休眠使能(默认0关) | Byte2=最小保留模块数2

/* 整流模块限流参数（合并 ID） */
parafat.increatePara(MODULE_POWER_AB,   PARAM_TYPE_4_BYTE, ((uint32_t)421 << 16) | 421); // 高16=A相42.1kW | 低16=B相42.1kW
parafat.increatePara(MODULE_C_FAC_EFF,  PARAM_TYPE_4_BYTE,
                     ((uint32_t)421 << 16) | ((uint32_t)100 << 8) | 96);                 // 高16=C相42.1kW | Byte1=负载率100% | Byte0=效率96%


//从flash 中 加载参数///////////////////////////////////////////////////
/* P2 门面注入（2026-09-30 修正时序）：必须在 FlashParaInit 内任何参数读取之前注册——
   本函数后部的 pcanRuleln0->updateSleepParamsFromFlash() 依赖此回调读取休眠参数；
   原注册点在 InitCAN()，晚于本次读取，导致开机休眠参数未装载（已修复）。 */
CanRuleLn_SetParaAccess(User_ParaGet, NULL);

   parafat.loadParaFromFlash();
   /* 用户密码（ID 59）不再开机拷贝到 passWord 全局变量：
      登录处（MenuActive.cpp PasswordPageEnter）已改为 getPara 直读，
      U 盘导入后立即生效，无需重启。passWord 变量保留但不再参与登录。 */

// Load 4G params（开机首载；重载钩子 User_TcpParamsReload 定义于本文件顶部，已注册给 4G 层）
User_TcpParamsReload();
Net4G_SetTcpParamsReload(User_TcpParamsReload);
Net4G_SetTcpDataDispatch(User_TcpDataDispatch);

/* 本机网络参数 + SNMP 账户配置 回读到运行变量。
   注意：本函数（FlashParaInit）在 gnetwork.Init() 之前执行（见本文件下方），
   因此这里写入的 gIP/gMask/gGW 会被 setDefault()/setNetPara() 采用并下发到 W5500。 */
{
    uint32_t val;
    extern u8 gIP[4], gGW[4], gMask[4];   // 定义于 Drivers/BSP/NET/network.cpp

    if (parafat.getPara(NET_LOCAL_IP,   &val) == GET_PARA_OK) *(uint32_t*)gIP   = val;
    if (parafat.getPara(NET_LOCAL_MASK, &val) == GET_PARA_OK) *(uint32_t*)gMask = val;
    if (parafat.getPara(NET_LOCAL_GW,   &val) == GET_PARA_OK) *(uint32_t*)gGW   = val;

    // SNMP 侧：把 trap 目标 IP 与账户使能应用进去（定义于 SNMP/SnmpTask.cpp）
    extern void SnmpNetLoadFromParam(void);
    SnmpNetLoadFromParam();
}

// Load 休眠控制参数到 CanRuleLn 实例
pcanRuleln0->updateSleepParamsFromFlash();
//pcanRuleln1->updateSleepParamsFromFlash();

// ========== 错峰参数（独立 parafatPeak 区，Flash 0x08081000）==========
parafatPeak.initParaData(FLASH_PARA_PEAK, gParaTablePeak, gRamTablePeak);
parafatPeak.increatePara(PEAK_PARA_ENABLE,       PARAM_TYPE_4_BYTE, 0);      // 默认关闭
parafatPeak.increatePara(PEAK_PARA_SAFE_SOC,     PARAM_TYPE_4_BYTE, 50);     // 安全放电 SOC 下限 50%
parafatPeak.increatePara(PEAK_PARA_SAFE_VOLT,    PARAM_TYPE_4_BYTE, 4600);   // 安全放电电压 46.00V
parafatPeak.increatePara(PEAK_PARA_PRICE_PEAK,   PARAM_TYPE_4_BYTE, 120);    // 尖峰电价 1.20元/kWh
parafatPeak.increatePara(PEAK_PARA_PRICE_HIGH,   PARAM_TYPE_4_BYTE, 90);     // 高峰电价 0.90元/kWh
parafatPeak.increatePara(PEAK_PARA_PRICE_FLAT,   PARAM_TYPE_4_BYTE, 60);     // 平段电价 0.60元/kWh
parafatPeak.increatePara(PEAK_PARA_PRICE_VALLEY, PARAM_TYPE_4_BYTE, 30);     // 低谷电价 0.30元/kWh
parafatPeak.increatePara(PEAK_PARA_ACTIVE_SCHED, PARAM_TYPE_4_BYTE, 0);      // 当前编辑表 0
for (uint8_t s = 0; s < 5; s++) {
    for (uint8_t h = 0; h < 24; h++) {
        parafatPeak.increatePara(PEAK_SCHED_SLOT(s, h), PARAM_TYPE_4_BYTE, 0); // 默认低谷+不充不放
    }
    parafatPeak.increatePara(PEAK_SCHED_DATE(s), PARAM_TYPE_4_BYTE, ((uint32_t)0x0101 << 16) | 0x1231); // 全年
}
parafatPeak.loadParaFromFlash();
parafatPeak.setOpLogNamespace(OPLOG_NS_PEAK);   // 错峰实例日志打上 PEAK 命名空间标签
ParaOpLog_RegisterDefaultTables();             // 注册主+错峰名称查表
gPeakShaving.Init();

    // ========== 配电单元参数（独立 parafatPdu 区，Flash 0x08082000）==========
    parafatPdu.initParaData(FLASH_PARA_PDU, gParaTablePdu, gRamTablePdu);
    for (uint8_t u = 0; u < PDU_UNIT_COUNT; u++) {
        parafatPdu.increatePara(PduParaId(u, PDU_SLOT_A), PARAM_TYPE_4_BYTE, ((uint32_t)4700 << 16) | 120); // 一次下电电压4700=47.00V(高16)/一次下电时间120min(低16)
        parafatPdu.increatePara(PduParaId(u, PDU_SLOT_B), PARAM_TYPE_4_BYTE,
                                ((uint32_t)1 << 24) | ((uint32_t)1 << 16) | ((uint32_t)1 << 8) | 1);        // 类型1/授权1/名称1/使能1
        parafatPdu.increatePara(PduParaId(u, PDU_SLOT_C), PARAM_TYPE_4_BYTE, 29991231);                     // 截止日期 2999-12-31
        parafatPdu.increatePara(PduParaId(u, PDU_SLOT_D), PARAM_TYPE_4_BYTE, ((uint32_t)6300 << 16) | 5000); // 过流保护阈值6300=63.00A(高16)/恢复电压5000=50.00V(低16)
        parafatPdu.increatePara(PduParaId(u, PDU_SLOT_G), PARAM_TYPE_4_BYTE, ((uint32_t)100 << 8));         // 用途0(低8)/一次下电备电电量100=10.0kWh(高24)
        for (uint8_t i = 0; i < 5; i++) {
            parafatPdu.increatePara(PduParaId(u, (uint8_t)(PDU_SLOT_T0 + i)), PARAM_TYPE_4_BYTE, 0);
            parafatPdu.increatePara(PduParaId(u, (uint8_t)(PDU_SLOT_F0 + i)), PARAM_TYPE_4_BYTE, 0);
        }
    }
    parafatPdu.loadParaFromFlash();
    for (uint8_t u = 0; u < PDU_UNIT_COUNT; u++) {
        gPdu[u].Init(u, &parafatPdu);
    }

}

void InGRN8209(void)
{
	  //加载校准数据
	 	parafat.getPara(K_I1_A,& calib_param_1.kia);
		parafat.getPara(K_I1_NA,& calib_param_1.kina);
		parafat.getPara(K_U1,& calib_param_1.ku); 
		parafat.getPara(ZERO_I1_A, &calib_param_1.ia_zero); 
		parafat.getPara(ZERO_I1_NA, &calib_param_1.ina_zero); 
		parafat.getPara(ZERO_U1,  &calib_param_1.u_zero); 
		parafat.getPara(K_I2_A,& calib_param_2.kia);
		parafat.getPara(K_I2_NA,& calib_param_2.kina);
		parafat.getPara(ZERO_I2_A, &calib_param_2.ia_zero); 
		parafat.getPara(ZERO_I2_NA, &calib_param_2.ina_zero);
		// P1 补加载(2026-09-18)：与 FlashParaInit() 中的补注册配套，否则写进 Flash 的标定值读不回来
		parafat.getPara(K_I1_B,     &calib_param_1.kib);
		parafat.getPara(ZERO_I1_B,  &calib_param_1.ib_zero);
		parafat.getPara(K_I1_NB,    &calib_param_1.kinb);
		parafat.getPara(ZERO_I1_NB, &calib_param_1.inb_zero);
		parafat.getPara(K_I2_B,     &calib_param_2.kib);
		parafat.getPara(ZERO_I2_B,  &calib_param_2.ib_zero);
		parafat.getPara(K_I2_NB,    &calib_param_2.kinb);
		parafat.getPara(ZERO_I2_NB, &calib_param_2.inb_zero);
		parafat.getPara(K_U2,       &calib_param_2.ku);
		parafat.getPara(ZERO_U2,    &calib_param_2.u_zero);
	
	//加载硬件DC offset偏置
		parafat.getPara(DC_OFFSET_1_A, (uint32_t *)&calib_param_1.dc_offset_a);
		parafat.getPara(DC_OFFSET_1_B, (uint32_t *)&calib_param_1.dc_offset_b);
		parafat.getPara(DC_OFFSET_1_U, (uint32_t *)&calib_param_1.dc_offset_u);
	parafat.getPara(DC_OFFSET_2_A, (uint32_t *)&calib_param_2.dc_offset_a);
	parafat.getPara(DC_OFFSET_2_B, (uint32_t *)&calib_param_2.dc_offset_b);
	parafat.getPara(DC_OFFSET_2_U, (uint32_t *)&calib_param_2.dc_offset_u);

	//加载有效值Offset硬件补偿（IARMSOS/IBRMSOS，16bit有符号）
	uint32_t rmsos_tmp = 0;
	parafat.getPara(RMSOS_I1_A, &rmsos_tmp); calib_param_1.ia_rmsos = (int16_t)(uint16_t)rmsos_tmp;
	parafat.getPara(RMSOS_I1_B, &rmsos_tmp); calib_param_1.ib_rmsos = (int16_t)(uint16_t)rmsos_tmp;
	parafat.getPara(RMSOS_I2_A, &rmsos_tmp); calib_param_2.ia_rmsos = (int16_t)(uint16_t)rmsos_tmp;
	parafat.getPara(RMSOS_I2_B, &rmsos_tmp); calib_param_2.ib_rmsos = (int16_t)(uint16_t)rmsos_tmp;
	
	
  	/* 历史遗留修复：3975ab2 给 rn8209_calib_param_t 新增 ia_rmsos/ib_rmsos 两个 int16 后，
	   rn8209d.cpp 里两处校准参数初始值未同步补位，整组浮点初值前移两位，导致：
	   kia/kina 变成 1.0、kib 拿到电压增益、kinb=0、ku=0（直流电压恒为 0）。
	   参数区被整片擦除/首次烧录时用的是这组错位默认值，故此处按特征一次性纠正并回写 Flash；
	   已按新固件重新校准过的机器（kia/kina 不为 1.0）不会被改动。 */
	if ((calib_param_1.kia == 1.0f) && (calib_param_1.kina == 1.0f)) {
		calib_param_1.kia  = 8.55010439e-005f;
		calib_param_1.kina = 8.22485235e-005f;
		calib_param_1.kib  = 1.0f;
		calib_param_1.kinb = 1.0f;
		calib_param_1.ku   = 8.64407957e-006f;
		parafat.setPara(K_I1_A,  *(uint32_t *)&calib_param_1.kia);
		parafat.setPara(K_I1_NA, *(uint32_t *)&calib_param_1.kina);
		parafat.setPara(K_U1,    *(uint32_t *)&calib_param_1.ku);
	}
	if ((calib_param_2.kia == 1.0f) && (calib_param_2.kina == 1.0f)) {
		calib_param_2.kia  = 8.20854184e-005f;
		calib_param_2.kina = 8.2170649e-005f;
		calib_param_2.kib  = 1.0f;
		calib_param_2.kinb = 1.0f;
		calib_param_2.ku   = 8.64407957e-006f;
		parafat.setPara(K_I2_A,  *(uint32_t *)&calib_param_2.kia);
		parafat.setPara(K_I2_NA, *(uint32_t *)&calib_param_2.kina);
	}

grn8209d_1.init(1,&calib_param_1);
	grn8209d_2.init(2,&calib_param_2);
	 	
	grn8209d_1.m_saveparaCallback = calib1SaveCallback;
	grn8209d_2.m_saveparaCallback = calib2SaveCallback;
	
	// MCU复位时RN8209可能未掉电，主动复位芯片，确保寄存器（含DC offset）回到默认值
	grn8209d_1.cmd_reset();
	grn8209d_2.cmd_reset();
	delay_ms(50);   // 复位后等待稳定
	
	grn8209d_1.dcModeConfig();
	grn8209d_2.dcModeConfig();
	

}







// ============================================================
// 各通道发送函数（单点绑定用）
// ============================================================
void RS4851_Send(uint8_t *buf, uint16_t len) { gRS485_1.send(buf, len); }
void RS4852_Send(uint8_t *buf, uint16_t len) { gRS485_2.send(buf, len); }
void RS4853_Send(uint8_t *buf, uint16_t len) { gRS485_3.send(buf, len); }
void Tcp_Send(uint8_t *buf, uint16_t len)     { send(SOCK_TCPS, buf, len); }
void Net4G_Send(uint8_t *buf, uint16_t len)   { gNetCo.Net_SET(buf, len, 11, 2); }

void InitRS485(void) 
{
	gRS485_1.init(9600);
	gRS485_2.init(9600);
	gRS485_3.init(9600);
	
	gRS485_1.setReceiveCallback(cmdReceiveHandler, &Rs485_1_CallbackData);
	gRS485_2.setReceiveCallback(cmdReceiveHandler, &Rs485_2_CallbackData);
	gRS485_3.setReceiveCallback(cmdReceiveHandler, &Rs485_3_CallbackData);
	
  rtc_config();
     // 创建事件组
  xUartEventGroup = xEventGroupCreate();//创建串口事件组
	

	
	ch_UART.ydt1363.Init(sendbuf1363,1);
	ch_UART.ydt1363.RegisterCallBack(External1363ProtocolHandler);
	ch_UART.upgrade.InitUpgrade(sendbuf1363 ,recvbuf1363);
	ch_UART.send       = RS4852_Send;
	ch_UART.rxEventBit = UART_EVENT_BIT_4;
	ch_UART.rxBuffer   = recvbuf1363;
	ch_UART.rxLength   = &recvDatLen;
	
	//4G接口初始化
	UART4G.init(115200);
	UART4G.setCopyCallback(ringBufferCopy); // 开启环形
  UART4G.setReceiveCallback(cmdReceiveHandler, &callback4GData);
	UART4G.SetSendInterrupt();
	gNetCo.Queue_Init(&uartQueue);
	gMqttCo.gPollPara.Poll_interval = 30;
	gMqttCo.ydt136Callback(Mqtt1363ProtocolHandler);
	
	
	 ch_4G.ydt1363.Init(send4G1363,1);
   ch_4G.ydt1363.RegisterCallBack(External1363ProtocolHandler);
	 ch_4G.send = Net4G_Send;

	 // 京硅智能空开（配电单元）读取模块初始化：填充 12 路地址与默认离线态
	 JinGuiSwitch_Init();

}



static void Can0ErrorReport(uint32_t err) { recordCanBusError(0, (uint8_t)err); }
static void Can1ErrorReport(uint32_t err) { recordCanBusError(1, (uint8_t)err); }

void InitCAN(void)
{
	can0.init(CAN_BAUD_125K);
	can0.stop();
	can0.start();
	
	can1.init(CAN_BAUD_125K);
	can1.stop();
	can1.start();
	can0.set_errcallbacks(Can0ErrorReport);
	can1.set_errcallbacks(Can1ErrorReport);
	
	 xCanCmdQueue = xQueueCreate(10, sizeof(SendCmdData));//创建CAN消息队列
	
	 applyModuleMem(&glnRulebuf,&gRecData,&gRecMange,&gmoduleCtrl,&gmoduleAC);
	 applyModuleMem(&glnRulebufdc,&gPvData,&gPvMange,&gmoduleCtrldc,&gmoduleACdc);
	 // 运行时注入市电停电标志：gmoduleAC 此刻已指向真实 AcData（静态初始化期它还是 NULL，
	 // 不能在 downConfig_t 初始化列表里写 &gmoduleAC->isAcStop，否则会固化非法地址导致解引用崩）
	 downConfig_t.acPowerStatusFlag = &gmoduleAC->isAcStop;
	 for (uint8_t u = 0; u < PDU_UNIT_COUNT; u++) {
	     gPdu[u].SetRuntimeConfig(&downConfig_t);   // 12 个配电单元共享同一 downConfig_t（含正确停电标志）
	 }
	 pcanRuleln0->bendModuleMem(&glnRulebuf,&gRecData,&gRecMange,&gmoduleCtrl,&gmoduleAC);//雷能模块伸请内存
	 pcanRuleln0->bendPort(&can0);
	 pcanRuleln1->bendModuleMem(&glnRulebufdc,&gPvData,&gPvMange,&gmoduleCtrldc,&gmoduleACdc);//雷能模块伸请内存
	 pcanRuleln1->bendPort(&can0);
	 g_monVarTable[3].addr = (void *)&gRecMange->totalModuleCurr;//初始化运行参数监测总整流模块电流
   g_monVarTable[4].addr = (void *)&gPvMange->totalModuleCurr; //初始化运行参数监测总整光伏块电流
	 // P1 依赖注入：电池放电状态 getter（CanRuleLn）+ 事件监控"电池工作状态"地址（RunMon）
	 CanRuleLn_SetBatteryDischargingGetter(User_BatteryDischarging);
	 g_eventMonTable[0].addr = (void *)gBatteryManager.GetWorkStatusAddr();
	 // P2 门面注入：BSP 服务层参数访问（canruleln/RunMon/alarmType 不再依赖 PARAFAT 实例）
	 RunMon_SetParaAccess(User_ParaGet, User_ParaSet);
	 AlarmType_SetParaAccess(User_ParaGet, User_ParaSet);
	
	// 初始化休眠控制（设置默认值，后续由 updateSleepParamsFromFlash 覆盖）
	pcanRuleln0->initSleepControl();
	//pcanRuleln1->initSleepControl();

	// 加载模块限流参数并应用到所有整流模块
	pcanRuleln0->applyModuleLoadFactor();
//	pcanRuleln1->applyModuleLoadFactor();

	// 计算各相单模块输出功率
	//pcanRuleln0->applyPhasePowerLimit();
	//pcanRuleln1->applyPhasePowerLimit();
}

void InitBattManager(void)
{
	gBatteryManager.InitBatteryManager ( (uint16_t *)&BattVolt );
}


/* ==========================================================================================
 * N21：SNMP 标准 MIB-2 站点信息（sysContact / sysName / sysLocation）掉电保持
 * ------------------------------------------------------------------------------------------
 * 背景：`SNMP/src/mib/rfc_1066.c` 的 `save_site_info()` 原是一个**空函数**（只剩注释掉的 printf ?）
 *       ? 通过 SNMP SET 这三个字段（.1.3.6.1.2.1.1.4/5/6.0，MAX-ACCESS read-write ?）
 *       只改 RAM，**重启即回编译期默认值** ?。
 * 方案：在 W25Q128 划**一个专用扇区**保存整块 776 B（一次擦 + 49 次 16 B 写；SET 是低频操作 ?）。
 *
 * ? 地址选择（**绝不能踩已有区域**）—— 启动时各日志的实际占用（见下面 InitAlarmManager）：
 *     warnLog     0x00000000 ~ 0x000C4FFF（197 扇区，50000 条）
 *     paraOpLog   0x000C5000 ~ 0x000EDFFF（ 41 扇区，10000 条）
 *     runLog      0x000EE000 ~ 0x00116FFF（ 41 扇区，10000 条）
 *     eventLog    0x00117000 ~ 0x0011FFFF（  9 扇区， 2000 条）
 *     batTestLog  0x00120000 ~ 0x00124FFF（  5 扇区， 1000 条 ? 4 数据 + 1 环形）
 *   ? 本模块用 **0x00125000（扇区 293）**，即紧随其后的第一个空闲扇区 ?
 *   ? `SPI_Flash_Layout.md` 里"空闲起点 0x00120000"的说法**已过时**（batTestLog 是后加的 ?），
 *     若照那份文档挑地址会**直接毁掉电池测试日志** ?。
 *
 * 数据布局（小端、与 NOR Flash 原样一致）：
 *     [0..3]    magic = 0x53495445 ("SITE")，判断本扇区是否写过
 *     [4..5]    crc16 = ModbusCRC(数据区)，判断内容是否完整
 *     [6..7]    保留 = 0
 *     [8..263]   sysContact  (256 B，NUL 结尾)
 *     [264..519] sysName     (256 B)
 *     [520..775] sysLocation (256 B)
 *   ? **magic + CRC 双校验**：任何一步不过 ? 直接返回失败，上层继续用编译期默认值 ?
 *      ? **绝不会给出"写一半掉电"造成的半截脏字符串** ?
 * ======================================================================================== */
#define SNMP_SITE_FLASH_ADDR    0x00125000U                     /* 物理地址（4KB 对齐） */
#define SNMP_SITE_FLASH_SECTOR  (SNMP_SITE_FLASH_ADDR / 4096U)  /* 扇区号 293（norflash_erase_sector 收扇区号 ?） */
#define SNMP_SITE_MAGIC         0x53495445U                     /* "SITE" */
#define SNMP_SITE_STR_LEN       256U                            /* 与 site_info_t 的 char[256] 对齐 ? */
#define SNMP_SITE_DATA_OFF      8U                              /* 数据区起点 */
#define SNMP_SITE_BLOB_SIZE     (SNMP_SITE_DATA_OFF + 3U * SNMP_SITE_STR_LEN)   /* = 776 B */

/* static：776 B 放静态区 ? **不占任务栈** ?（本模块只在初始化与 SNMP SET 时被调用，无并发访问 ?） */
static uint8_t s_snmp_site_buf[SNMP_SITE_BLOB_SIZE];

/* 把 src 拷进 dst[256] 并保证 NUL 结尾（SET 路径最长接受 254 字符，此处再兜一次底 ?） */
static void snmpSiteCopyIn(char *dst, const char *src)
{
    memset(dst, 0, SNMP_SITE_STR_LEN);          /* 先清满 256 B ? 比较 / 落盘结果都确定 ? */
    if (src == NULL) { return; }
    strncpy(dst, src, SNMP_SITE_STR_LEN - 1U);
    dst[SNMP_SITE_STR_LEN - 1U] = '\0';
}

/* ? 擦前先比对（**保护擦除寿命**）：Flash 里现存的三个字段与本次要写的**完全相同**
   ? 直接返回成功、**不擦不写** ?。
   意义：W25Q128 单扇区擦除寿命典型 **10 万次** —— 若 NMS 反复下发同一组值，
   原实现会**每个 SET 擦一次**（改 3 个字段就是 3 次 ?）；加上这道比对后，
   擦除只被"**真正发生改动**"消耗 ?。
   返回 1 = 一致（可跳过写），0 = 不一致 / 未写过 / magic 或 CRC 不过 ? */
static int snmpSiteFlashMatches(const char *contact, const char *name, const char *location)
{
    uint32_t magic, i;
    uint16_t crc, crc_calc;
    char tmp[SNMP_SITE_STR_LEN];
    const char *src[3];

    if (norflash_read(s_snmp_site_buf, SNMP_SITE_FLASH_ADDR, SNMP_SITE_BLOB_SIZE) != NORFLASH_OK) {
        return 0;
    }

    magic =  (uint32_t)s_snmp_site_buf[0]
           | ((uint32_t)s_snmp_site_buf[1] << 8)
           | ((uint32_t)s_snmp_site_buf[2] << 16)
           | ((uint32_t)s_snmp_site_buf[3] << 24);
    if (magic != SNMP_SITE_MAGIC) {
        return 0;
    }

    crc      = (uint16_t)(s_snmp_site_buf[4] | ((uint16_t)s_snmp_site_buf[5] << 8));
    crc_calc = ModbusCRC(&s_snmp_site_buf[SNMP_SITE_DATA_OFF], 3U * SNMP_SITE_STR_LEN);
    if (crc != crc_calc) {
        return 0;
    }

    src[0] = contact; src[1] = name; src[2] = location;
    for (i = 0; i < 3U; i++) {
        snmpSiteCopyIn(tmp, src[i]);
        if (memcmp(tmp, &s_snmp_site_buf[SNMP_SITE_DATA_OFF + i * SNMP_SITE_STR_LEN], SNMP_SITE_STR_LEN) != 0) {
            return 0;
        }
    }
    return 1;
}

/* 落盘：先擦扇区（norflash_write_16Byte 要求目标为 0xFF ?），再按 16 B 分块写（该函数单次上限 16 B ?）
   返回 0 = 成功，-1 = 失败 */
extern "C" int SnmpSiteInfoSave(const char *contact, const char *name, const char *location)
{
    uint32_t off;
    uint16_t crc;

    /* ? 与 Flash 现值完全一致 ? 不擦不写（保护擦除寿命 ?）
       ? 必须放在下面往 s_snmp_site_buf 写新内容**之前** —— 两者共用同一块静态缓冲 ? */
    if (snmpSiteFlashMatches(contact, name, location)) {
        return 0;
    }

    memset(s_snmp_site_buf, 0, sizeof(s_snmp_site_buf));
    snmpSiteCopyIn((char *)&s_snmp_site_buf[SNMP_SITE_DATA_OFF],                          contact);
    snmpSiteCopyIn((char *)&s_snmp_site_buf[SNMP_SITE_DATA_OFF + SNMP_SITE_STR_LEN],      name);
    snmpSiteCopyIn((char *)&s_snmp_site_buf[SNMP_SITE_DATA_OFF + 2U * SNMP_SITE_STR_LEN], location);

    crc = ModbusCRC(&s_snmp_site_buf[SNMP_SITE_DATA_OFF], 3U * SNMP_SITE_STR_LEN);

    s_snmp_site_buf[0] = (uint8_t)(SNMP_SITE_MAGIC);
    s_snmp_site_buf[1] = (uint8_t)(SNMP_SITE_MAGIC >> 8);
    s_snmp_site_buf[2] = (uint8_t)(SNMP_SITE_MAGIC >> 16);
    s_snmp_site_buf[3] = (uint8_t)(SNMP_SITE_MAGIC >> 24);
    s_snmp_site_buf[4] = (uint8_t)(crc);
    s_snmp_site_buf[5] = (uint8_t)(crc >> 8);

    if (norflash_erase_sector(SNMP_SITE_FLASH_SECTOR) != NORFLASH_OK) {
        return -1;
    }

    for (off = 0; off < SNMP_SITE_BLOB_SIZE; off += 16U) {
        uint16_t n = (uint16_t)((SNMP_SITE_BLOB_SIZE - off >= 16U) ? 16U : (SNMP_SITE_BLOB_SIZE - off));
        if (norflash_write_16Byte(&s_snmp_site_buf[off], SNMP_SITE_FLASH_ADDR + off, n) != NORFLASH_OK) {
            return -1;
        }
    }
    return 0;
}

/* 上电读取：magic + CRC 双校验通过才回填
   返回 1 = 成功（上层用读到的值），0 = 校验不过/未写过（上层继续用编译期默认值 ?） */
extern "C" int SnmpSiteInfoLoad(char *contact, char *name, char *location)
{
    uint32_t magic;
    uint16_t crc, crc_calc;

    if (contact == NULL || name == NULL || location == NULL) {
        return 0;
    }

    if (norflash_read(s_snmp_site_buf, SNMP_SITE_FLASH_ADDR, SNMP_SITE_BLOB_SIZE) != NORFLASH_OK) {
        return 0;
    }

    magic  =  (uint32_t)s_snmp_site_buf[0]
           | ((uint32_t)s_snmp_site_buf[1] << 8)
           | ((uint32_t)s_snmp_site_buf[2] << 16)
           | ((uint32_t)s_snmp_site_buf[3] << 24);
    if (magic != SNMP_SITE_MAGIC) {
        return 0;                       /* 扇区从未写过（读出全 0xFF ?）? 用默认值 ? */
    }

    crc      = (uint16_t)(s_snmp_site_buf[4] | ((uint16_t)s_snmp_site_buf[5] << 8));
    crc_calc = ModbusCRC(&s_snmp_site_buf[SNMP_SITE_DATA_OFF], 3U * SNMP_SITE_STR_LEN);
    if (crc != crc_calc) {
        return 0;                       /* 写一半掉电 ? 用默认值 ?（不给脏数据 ?） */
    }

    snmpSiteCopyIn(contact,  (const char *)&s_snmp_site_buf[SNMP_SITE_DATA_OFF]);
    snmpSiteCopyIn(name,     (const char *)&s_snmp_site_buf[SNMP_SITE_DATA_OFF + SNMP_SITE_STR_LEN]);
    snmpSiteCopyIn(location, (const char *)&s_snmp_site_buf[SNMP_SITE_DATA_OFF + 2U * SNMP_SITE_STR_LEN]);
    return 1;
}

/* 供 SNMP 层调用：把 Flash 里的站点信息读回 site_info ?（定义在 SNMP/src/mib/rfc_1066.c ?） */
extern "C" int load_site_info(void);

void InitAlarmManager(void)//需要CAN初始化后调用
{
	 	warnLog.LogInit(0,50000);	//告警日志记录初始化
	  paraOpLog_Init(0x000C5000, 10000);//参数操作日志初始化
	  runLog_Init(0x000EE000, 10000);//运行状态记录初始化
    eventLog_Init(0x00117000, 2000);//事件记录初始化
    batTestLog_Init(0x00120000, 1000);//电池测试记录初始化(扇区288起)
    load_site_info();                 //N21:把Flash里的SNMP站点信息(sysContact/sysName/sysLocation)读回site_info
                                      //    ? 必须放在上面各LogInit之后——norflash_init()由 LogRecord::LogInit 调用 ?
	  gAlarmManager.LoadPriorityTabe();
	  gAlarmManager.alamTrapFun = SendAlarmTrap; //添加SNMP trap 回调函数，在产生告警时，发送trap
	  LoadAlarmParaFromFlash();
	  AlarmConfig();
}

void InitCtrlDownElectricManager(void)//需要CAN初始化后调用
{
	downConfig_t.acPowerStatusFlag = &gmoduleAC->isAcStop;//重新绑定下电标志
	
	for(uint8_t i=0; i<10;i++){
			  
			 ctrlDownToDo[i].PowerDownManager_config(&downConfig_t);
			 ctrlDownToDo[i].setMode(POWER_DOWN_VOLTAGE);
			
		}
	
		LoadDoDownParamFromFlash(&ctrlDownToDo[0],1);
		LoadDoDownParamFromFlash(&ctrlDownToDo[1],2);
		LoadDoDownParamFromFlash(&ctrlDownToDo[2],3);
		LoadDoDownParamFromFlash(&ctrlDownToDo[3],4);
		LoadDoDownParamFromFlash(&ctrlDownToDo[4],5);

		LoadBattDownChFromFlash();   // 载入"电池下电"对应DO路(供YDT1363上报使用)
	
	
}

void InitALLPara(void)
{
	

	FlashParaInit();          //参数初化
	InGRN8209();              //电压电流采样初始化

	
  InitRS485();  //初始RS485

  InitCAN();    //初始化CAN
	loadMonEnFromFlash(); //加载监视参数
  InitBattManager(); //初始化电池管
  InitAlarmManager(); //初始化告警管理
  InitCtrlDownElectricManager();//初始化下电管理	

	gnetwork.Init();
	
	
  ch_TCP.ydt1363.Init(netsendbuf,1);
	ch_TCP.ydt1363.RegisterCallBack(External1363ProtocolHandler);
	ch_TCP.upgrade.InitUpgrade(netsendbuf ,ptcp->m_rxinfo.rx_buff);
  ch_TCP.send = Tcp_Send;
	
	
 key.m_longPressCb = KeyLongPressCb;
 key.m_enterGateCb = KeyEnterGateCb;
	
	
	
}

extern "C" void GetLastedTime(void)
{
	const ChargeStatus_E currStatus = gBatteryManager.GetPbBatteryManagerChargeStatus();
	
	if(currStatus == FloatStatus || currStatus == EqualStatus){
     acLastedTime ++;
	}
	 
	if(currStatus == TestStatus || currStatus == DisChargeStatus){
		battLastedTime ++;
	}
	
}





const char *alarmNameTable[ALARM_CLASS_MAX][16] = {
    // --------------------- AC 交流 (0) ---------------------
    {
        "",          // AC_NONE
        "Voltage",       // AC_VOLTAGE
        "Current",       // AC_CURRENT
        "Frequency",     // AC_FREQUENCY
        "LightningProtection",  // AC_LIGHTNING_PROTECTION
        "IoSwitch",      // AC_IO_SWITCH
        "AcPowerOut",      // AC_POWER_OUT
        "", "", "", "", "", "", "", "", ""  // 补空
    },
    // --------------------- DC 直流 (1) ---------------------
    {
        "",          // DC_NONE
        "Voltage",       // DC_VOLTAGE
        "Current",       // DC_CURRENT
        "LoadFuse",      // DC_LOAD_FUSE
        "LoadOff",       // DC_LOAD_OFF
        "", "", "", "", "", "", "", "", "", "", ""
    },
    // --------------------- 电池 (2) ---------------------
    {
        "",              // BATTERY_NONE
        "Voltage",           // BATTERY_VOLTAGE
        "CellTemp",          // BATTERY_CELL_TEMP
        "EnvTemp",           // BATTERY_ENV_TEMP
        "ChargeDischargeDiff",// BATTERY_CHARGE_DISCHARGE_DIFF
        "ChargeCurrent",     // BATTERY_CHARGE_CURRENT
        "Fuse",              // BATTERY_FUSE
        "Charge",            // BATTERY_CHARGE
        "PowerOff",          // BATTERY_POWER_OFF
        "Fault",             // BATTERY_FAULT
        "", "", "", "", "", ""
    },
    // --------------------- 模块 (3) ---------------------
    {
        "",          // MODULE_NONE
        "Rectifier",     // MODULE_RECTIFIER
        "Pv",            // MODULE_PV
        "DcDc",          // MODULE_DC_DC
        "", "", "", "", "", "", "", "", "", "", "", ""
    },
    // --------------------- 监控 (4) ---------------------
    {
        "",              // MONITOR_NONE
        "Door",              // MONITOR_DOOR
        "Water",             // MONITOR_WATER
        "Smoke",             // MONITOR_SMOKE
        "LightningProtection",// MONITOR_LIGHTNING_PROTECTION
        "Fan",               // MONITOR_FAN
        "AirConditioner",    // MONITOR_AIR_CONDITIONER
        "Generator",         // MONITOR_GENERATOR
        "LoadFuse",          // MONITOR_LOAD_FUSE
        "BattFuse",          // MONITOR_BATT_FUSE
        "EnvTemp",           // MONITOR_ENV_TEMP
        "EnvHumidity",       // MONITOR_ENV_HUMIDITY
        "", "", "", ""
    },
    // --------------------- 智能开关 (5) ---------------------
    {
        "",              // SWITCH_NONE
        "Voltage",           // SWITCH_VOLTAGE
        "Current",           // SWITCH_CURRENT
        "PowerOff",          // SWITCH_POWER_OFF
        "Fuse",              // SWITCH_FUSE
        "Fault",             // SWITCH_FAULT
        "ReverseConnection", // SWITCH_REVERSE_CONNECTION
        "Temperature",       // SWITCH_TEMPERATURE
        "", "", "", "", "", "", "", ""
    }
};


// 告警行为字符串表（与枚举一一对应）
const char *AlarmBehaviorStr[] = {
    "",           // NO
    "Low",         // LOW_V
    "High",        // HIGH_V
    "Unnormal",     // UNNOMAL（原拼写错误 "Unnomal"，会原样出现在 trap 文本里）
    "Break",        // BREAK
    "Downele",      // DOWNELE
    "Broken",       // BROKEN
    "CommBroken",   // COMM_BROKEN
    "StopSupply",   // STOP_SUPPLY
    "RecoverSupply",// RECOVER_SUPPLY
    "LowVolt",      // LOW_VOLT
    "PhaseLoss",    // PhaseLoss
    "MaxBeh"        // MAX_BEH
};



/**
 * @brief 组装告警字符串并发送SNMP告警Trap
 * @param palarm  告警结构体指针
 * @param PriorityLevel 告警等级
 */
void SendAlarmTrap(Alarm *palarm, PriorityLevel level)
{
    static int mun = 0;
    
    if (palarm == NULL)
    {
        return;
    }
    
    mun++;
    
    if (mun > 0x7FFF)
    {
        mun = 0;
    }
    
    // 直接发送 Alarm 结构体到队列，不再封装字符串
    pSnmp->SendAlarmToQueue(mun, palarm);
}






uint8_t SnmpGetBattStatus()
{
	 return GetDisplayBattStatus();
}


uint8_t GetDisplayBattStatus(void)
{
	uint8_t status = gBatteryManager.GetPbBatteryManagerChargeStatus();
	if (gPeakShaving.IsEnabled() &&
	    gPeakShaving.GetCurrentAction() == PEAK_ACT_DISCHG &&
	    status == TestStatus) {
		return DisChargeStatus;   // 错峰放电时对外显示"放电"
	}
	return status;
}


void * SnmpGetBattPara(SetParaId id)
{
	 
	 return (void *)gBatteryManager.GetPbBatteryManagerPara(id);
}


void SnmpSetBattPara(SetParaId id,uint16_t Para)
{
	 
	gBatteryManager.SetPbBatteryManagerPara(id, &Para);
}



int16_t GetLoadCurr(void)
{ int16_t ret;
	   ret = gRecMange->totalModuleCurr+gPvMange->totalModuleCurr- gBatteryManager.GetTotalCapCurr();
	ret = (ret > 0)?ret:0;
	return ret;
	
}



int16_t GetOutCurr(void)
{ int16_t ret;
	   ret = gRecMange->totalModuleCurr+gPvMange->totalModuleCurr;
	ret = (ret > 0)?ret:0;
	return ret;
	
}

int16_t GetTotalBattCurr(void)
{
	  return gBatteryManager.GetTotalCapCurr();
}

uint16_t snmpGetBattSoc(void)
{
	  return gBatteryManager.GetTotalSOC();
}

/* 当前未恢复告警总数（0 = 无告警）。供 SNMP systemStatus(.2.1.1.1) 读取，
   把该对象从"恒 0 的占位值"变成真实健康指标。 */
uint8_t SnmpGetActiveAlarmCount(void)
{
	  return gAlarmManager.GetActiveAlarmCount();
}

/* 环境湿度占位常量（与告警引擎同源），供 SNMP psEnvhum(.5.1.1.5) 读取。
   修复要点：SNMP 侧原来是硬编码 9000，而告警引擎用的是 EnvHumidity(9200)，
   导致 NMS 显示 90.00%RH 与设备实际判据 92.00%RH 对不上。 */
int16_t SnmpGetEnvHumidity(void)
{
	  return EnvHumidity;
}


/* ---------------------------------------------------------------------------
 * N9：在线模块数聚合（整流 / 光伏）
 * ---------------------------------------------------------------------------
 * 为什么需要：SNMP 的模块表固定暴露 16 行，空槽位也返回 0 ? NMS 必须**遍历到
 *   空值**才知道有几台模块在线。有了这两个聚合点，一次 GET 即可判定。
 *
 * 口径（关键）：与 YD/T1363 的 ydtE1A1()（Ydt1363Version30.cpp:1176-1185）**完全一致**
 *   —— 在 moduleMaxCount 个槽位中，统计 moduleCommStatus 对应位为 1（通信正常）的个数。
 *   这样 SNMP 与 1363 报送的"整流模块数量"构造上就一致，不会出现两个口径。
 *
 * 为什么钳到 32：moduleCommStatus 是 uint32_t 位图，移位越界是 UB（模块规格虽为
 *   最多 16，这里仍做防御）。
 * 空指针保护：gRecMange/gPvMange 由 InitCAN() 分配，SNMP 若先启动则返回 0。
 * ------------------------------------------------------------------------- */
/* 计数扫描上界（必须钳位，原因有二）：
   ① 16 —— SNMP 模块表固定 **16 行**（= 产品规格的模块上限，超出只呈现前 16 个）。
        固件层并没有 16 的约束：moduleMaxCount 的硬上限来自 CAN 地址检查
        `sAddr > MODULE_NUM(=32)`，而且它是"历史峰值"、单调不减。
        若不钳到 16，现场一旦接了 17~32 个模块，本聚合值就会**大于表里能看到的
        最大行号**（NMS 侧出现"在线 20 台但表只有 16 行"的自相矛盾），
        并且会**违反 MIB 的 SYNTAX Integer32 (0..16) 声明**。
   ② 32 —— moduleCommStatus 是 uint32_t 位图，移位越界是 UB（防御性）。
   注意：真正被计数的是"通信正常"的位（= 在线）；moduleMaxCount 只是**扫描上界**，
   超出的位恒为 0，因此这个上界**不会抬高计数结果**。 */
#define SNMP_MODULE_SCAN_MAX  16

static uint8_t SnmpCountOnlineModules(const ModuleManage *m)
{
    if (m == NULL) return 0;
    uint8_t maxCnt = m->moduleMaxCount;
    if (maxCnt > SNMP_MODULE_SCAN_MAX) maxCnt = SNMP_MODULE_SCAN_MAX;
    uint8_t n = 0;
    for (uint8_t i = 0; i < maxCnt; i++) {
        if ((m->moduleCommStatus & ((uint32_t)1u << i)) != 0) n++;
    }
    return n;
}

uint8_t SnmpGetRectOnlineCount(void)
{
    return SnmpCountOnlineModules(gRecMange);
}

/* ---------------------------------------------------------------------------
 * N10：设备健康聚合（单一 OID 判定"设备是否正常"）
 * ---------------------------------------------------------------------------
 * 目标：让 NMS **只读一个点**就能判断设备是否需要关注，不必拉几十个点。
 *   0 = 健康；非 0 = 异常，且是**位图** ? 一眼看出"哪一类"不正常。
 *
 * 位定义（与 MIB deviceHealthStatus 的 DESCRIPTION 严格一致）：
 *   bit0 0x01 有未恢复告警            bit1 0x02 存在"重要"级未恢复告警
 *   bit2 0x04 交流停电（isAcStop）    bit3 0x08 温度传感器故障
 *   bit4 0x10 有未恢复的模块告警      bit5 0x20 电池告警
 *   bit6 0x40 交流告警               bit7 0x80 保留（恒 0）
 *
 * ? bit3 的价值：温度传感器故障**在本机 LCD 上看不出来**（tempVal[] 有意保留
 *   25.00℃ 占位，见 N6），以前只有逐个读 SNMP 温度点才能发现 —— 现在这个聚合点
 *   直接把它暴露出来。bit0/1/4/5/6 由 AlarmManager::GetHealthFlags() 提供
 *   （告警队列是 private，只能类内遍历）。 */
int SnmpGetDeviceHealthStatus(void)
{
    uint8_t flags = gAlarmManager.GetHealthFlags();           /* bit0,1,4,5,6 */

    /* ? isAcStop **不是布尔量**：取值是 AC_STOP(0xE0) / AC_ON(0x0E)，两者都非 0，
       因此写成 `if (isAcStop)` 会**恒为真**（实机验证时正是靠"A 相 221.3V 却报停电"
       才发现这个坑）。必须用 == AC_STOP 判断，与既有代码一致：
         MenuActive.cpp:292（LCD 显示"停电"）、PbBatteryManager.cpp:276（停电→恢复上升沿）。 */
    if (gmoduleAC != NULL && gmoduleAC->isAcStop == AC_STOP) flags |= 0x04;   /* bit2 交流停电 */
    if (g_tempSensorFault != 0)                              flags |= 0x08;   /* bit3 温度传感器故障 */

    return (int)flags;
}

uint8_t SnmpGetPvOnlineCount(void)
{
    return SnmpCountOnlineModules(gPvMange);
}



int AlarmToString(Alarm *alarm, char *buf, int buf_len)
{
    if (alarm == NULL || buf == NULL || buf_len <= 0)
    {
        return 0;
    }

    memset(buf, 0, buf_len);

    // 时间
    char time_buf[20] = {0};
    uint8_t **pStr = ShowTimeText(alarm->timestamp);
    if (pStr != NULL && pStr[0] != NULL)
    {
        strncpy(time_buf, (char *)pStr[0], sizeof(time_buf)-1);
        time_buf[sizeof(time_buf)-1] = '\0';
    }

    // 描述拼接组件
    char str_number[14]  = {0};
    char str_content[21] = {0};
    char str_action[21]  = {0};

    if (alarm->number >= NO_NUM)
    {
        strcpy(str_number, "");
    }
    else if (alarm->mainType == DEVICE_AC)
    {
        uint8_t mb = alarm->number % 3 + 1;
        switch (mb)
        {
            case 1: strcpy(str_number, "Phase A"); break;
            case 2: strcpy(str_number, "Phase B"); break;
            case 3: strcpy(str_number, "Phase C"); break;
            default: strcpy(str_number, "Unknown Phase"); break;
        }
    }
    else
    {
        uint8_t mb = alarm->number + 1;
        snprintf(str_number, sizeof(str_number)-1, "Branch %d", mb);
    }

    uint8_t mainType = alarm->mainType > 0 ? alarm->mainType - 1 : 0;
    uint8_t secondType = alarm->secondType;
    const uint8_t MAX_ROW = 6;
    const uint8_t MAX_COL = 16;

    if (mainType < MAX_ROW && secondType < MAX_COL)
    {
        strncpy(str_content, alarmNameTable[mainType][secondType], sizeof(str_content)-1);
    }
    else
    {
        strcpy(str_content, "UnknownAlarm");
    }

    int beh_max = sizeof(AlarmBehaviorStr) / sizeof(AlarmBehaviorStr[0]) - 1;
    if (alarm->behavior <= beh_max)
    {
        strncpy(str_action, AlarmBehaviorStr[alarm->behavior], sizeof(str_action)-1);
    }
    else
    {
        strcpy(str_action, "UnknownBehavior");
    }

    // 等级
    char level_buf[10] = {0};
    static const char * const level_str[] = {"Invalid", "Info", "Minor", "Major", "Critical"};
    const uint8_t LEVEL_MAX_IDX = sizeof(level_str)/sizeof(level_str[0]) - 1;

    PriorityLevel level = PRIORITY_DISABLED;
    uint8_t readOk = gAlarmManager.GetPriorityTable(alarm->mainType, alarm->secondType, &level);
    uint8_t use_level = (readOk && level <= LEVEL_MAX_IDX) ? level : PRIORITY_DISABLED;

    strncpy(level_buf, level_str[use_level], sizeof(level_buf)-1);
    level_buf[sizeof(level_buf)-1] = '\0';

    // 状态
    char status_buf[6] = {0};
    if (alarm->isRecover == 0)
    {
        strcpy(status_buf, "Alarm");
    }
    else
    {
        strcpy(status_buf, "Clear");
    }

    // ===================== 【完全正确】6个%s 对应 6个参数 =====================
    snprintf(buf, buf_len, "%s %s %s %s %s %s",
             time_buf,
             str_number,
             str_content,
             str_action,
             level_buf,
             status_buf);

    return strlen(buf);
}


void SnmpAlarmHistGet(uint8_t col, uint8_t row, void **val, int *len)
{
    // 静态局部缓冲区（N7：100 → 256 字节，与 MIB 的 SIZE(0..255) 对齐）
    static char alarm_buf[256];

    if (val == NULL || len == NULL)
    {
        return;
    }

    *val = NULL;
    *len = 0;
    memset(alarm_buf, 0, sizeof(alarm_buf));

    /* 行边界校验（N7 修复）：
       row 是 SNMP 表后缀，1 基（1 = 最新）；
       有效条数应当用 valid_count，而不是 GetLogNum()（那是环形写指针，不是条数）。 */
    if (row == 0) return;
    if ((uint32_t)row > warnLog.GetValidCount()) return;

    Alarm tmpAlarm;
    memset(&tmpAlarm, 0, sizeof(Alarm));
    /* ? N7 修复 off-by-one：表分发器(oid_signal_mib.c:241)传进来的 row 是 1 基，
       而日志索引是 0 基。原代码直接 readAlarmLog(row) ? 整体错位一条，
       **最新那条告警永远读不到**。这里统一 row-1。 */
    if (!gAlarmManager.readAlarmLog((uint32_t)(row - 1), &tmpAlarm))
    {
        return;
    }

    // 调用封装函数
    int str_len = AlarmToString(&tmpAlarm, alarm_buf, sizeof(alarm_buf));

    // 返回结果
    *val = alarm_buf;
    *len = str_len;
}


/* ---------------------------------------------------------------------------
 * N7：按列取告警历史的结构化字段
 * ---------------------------------------------------------------------------
 * 为什么需要：原来整张告警表只有"行号 + 一整行文本"两列，NMS 拿到的是一串
 *     "2023/12/20 18:10:58 Branch 1 Door Unnormal Major Alarm"
 *   无法按时间 / 等级 / 类型做结构化检索与统计；更关键的是**告警发生时的数值**
 *   （Alarm.value）根本没有出口 —— 只有本机 LCD 的 ShowAlarmStatu() 能看到。
 *   本函数把底层 Alarm（12 字节，存在 W25Q128 日志里）的字段逐个暴露出来。
 *
 * row 语义与 SNMP 表后缀完全一致：1 起、1 = 最新（与 SnmpAlarmHistGet 对齐）。
 * 取不到时返回 ALARM_FIELD_NA（与 SNMP 侧 SNMP_VALUE_NOT_AVAILABLE 同值）。
 * ------------------------------------------------------------------------- */
#define ALARM_FIELD_NA   (-32768)   /* 必须与 SNMP 侧 SNMP_VALUE_NOT_AVAILABLE 一致 */

int SnmpAlarmFieldGet(uint8_t col, uint32_t row)
{
    if (row == 0) return ALARM_FIELD_NA;

    uint32_t validCount = warnLog.GetValidCount();
    if (validCount == 0 || row > validCount) return ALARM_FIELD_NA;

    /* 列 1 / 9 只依赖行号，无需读 Flash */
    if (col == 1) return (int)row;                    /* 行号：1 = 最新 */
    if (col == 9) return (int)(validCount - (row - 1)); /* 记录序号：1 = 最旧，单调递增 */

    Alarm a;
    memset(&a, 0, sizeof(Alarm));
    if (!gAlarmManager.readAlarmLog(row - 1, &a)) return ALARM_FIELD_NA;

    switch (col)
    {
        case 3:  /* 发生时刻：以 2000-01-01 为基点的秒数（与 ShowTimeText 同源） */
            return (int)a.timestamp;

        case 4:  /* 等级：优先用"发生时刻快照"(NC)；旧记录 NC=0 ? 退回现查 */
            if (a.NC != 0) return (int)a.NC;
            {
                PriorityLevel lv = PRIORITY_DISABLED;
                if (gAlarmManager.GetPriorityTable((DeviceType)a.mainType, a.secondType, &lv))
                    return (int)lv;
                return 0;
            }

        case 5:  return (int)a.mainType;      /* 设备主类型 1~6 */
        case 6:  return (int)a.secondType;    /* 告警子类型 0~15 */
        case 7:  return (int)a.isRecover;     /* 0 = 未恢复（当前告警）/ 1 = 已恢复 */
        case 8:  return (int)a.value;         /* ? 告警发生时的实测数值 */

        default: return ALARM_FIELD_NA;
    }
}

