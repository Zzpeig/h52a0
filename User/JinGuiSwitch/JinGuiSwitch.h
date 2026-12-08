#ifndef __JINGUI_SWITCH_H
#define __JINGUI_SWITCH_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define JINGUI_TOTAL_USER    12      /* 京硅智能空开数量，地址 0x11~0x1C */
#define JINGUI_ADDR_BASE     0x11    /* 第 1 路空开通信地址；第 n 路 = BASE + (n-1) */

/* 下标 → 空开通信地址：全工程唯一映射点（原来的 (0x10 | ((i%12)+1)) 只写在 .cpp 里）。
   配电单元下标与空开下标一一对应，编译期一致性校验见 freertos_demo.cpp。 */
static inline uint8_t JinGuiAddrOfUnit(uint8_t unit)
{
    return (uint8_t)(JINGUI_ADDR_BASE + (unit % JINGUI_TOTAL_USER));
}

#define JINGUI_ONLINE_MAX    100     /* 在线计数上限（收到有效响应即充值到该值） */
#define JINGUI_OFFLINE_MAX   60      /* 离线检测阈值（暂未使用，保留与 exp 对应） */

/* 单个京硅智能空开（配电单元）读取态，独立于铁塔 gPdu[] */
typedef struct {
    uint8_t  addr;        /* 通信地址 0x11~0x1C */
    uint8_t  online;      /* 1=在线 0=离线 */
    uint8_t  offline;     /* 1=离线 0=在线 */
    uint16_t onlineCnt;   /* 在线计数（收到响应充值到 ONLINE_MAX，定时递减） */
    uint8_t  status;      /* 开关状态 0=合闸 1=分闸（来自 0x16 响应 pdat[36] bit7） */
    uint16_t val_u;       /* 电压 0.01V（0x16 响应 p[3..6] 4字节大端，单位 V×100） */
    int16_t  val_a;       /* 电流 0.1A（可负；0x16 响应 p[7..10] 32-bit /10） */
    uint16_t val_b;       /* B相电流 0.01A（暂未使用，保留） */
    uint16_t val_p;       /* 功率 0.01kW（0x16 响应 p[11..14] 4字节大端，单位 kW×100） */
    uint16_t val_e;       /* 电能：本周期输出电量，实际值×100（0x16 响应 p[15..18] 4字节大端，取低16位） */
    uint16_t val_t;       /* 温度 0.1℃（暂未使用，保留） */
    uint16_t val_c;       /* 漏电 0.001A（暂未使用，保留） */
    uint8_t  rateI;       /* 电流百分比（0x16 响应 p[44]） */
    uint16_t ocProtect;   /* 过流保护阈值 0.01A（读回 3005H，用于与 PDU 设定值比对同步） */
    uint16_t alarmStatus1;/* 设备告警状态字1（0x16 响应 p[37..38]，含过载故障脱扣 bit15） */
    uint16_t alarmStatus2;/* 设备告警状态字2（0x16 响应 p[39..40]，含过流告警 bit7） */
    uint32_t faultCode;   /* 32位故障编码 = (状态字2屏蔽bit7过流告警)<<16 | (状态字1屏蔽bit15过载故障脱扣)，非0即告警 */
    uint8_t  overloadCode;/* 8位过载编码  = bit0过流告警(状态字2 bit7) | bit1过载故障脱扣(状态字1 bit15)，非0即告警 */
    uint32_t energy;      /* 本周期输出电量 kWh×100（0x16 响应 p[15..18] 完整32位；对应寄存器 180AH） */

    /* ---- 影子数据（由编排层写入，本模块只读；用于与配电单元模块解耦）----
       本模块不再 include / 访问 gPdu[] 与 PowerDownManager。 */
    uint16_t setThd;      /* 下电引擎设定的过流保护阈值 0.01A（原 gPdu[i].ocProtectThreshold()） */
    uint8_t  pdStatus;    /* 下电决策目标态 0=下电 1=上电 3=不动作（原 gPdu[i].ctrl().GetPowerDownStatus()） */
} JinGuiSwitchData;

extern JinGuiSwitchData gJinGuiData[JINGUI_TOTAL_USER];

/* ---- 过流保护阈值(3005H)同步策略 ----
   s_ocPhase=0 期间该路每拍只发一帧：读 3005H(0x03) 或 下发(0x10)。
   完成条件（优先级从高到低）：
     1) 收到有效 0x03 应答且 读回值 == 设定值  -> phase=1（完成）
     2) 发送尝试数 s_ocTryCnt 达到 JINGUI_OC_TRY_MAX -> phase=1（放弃，转 0x16，绝不死占该路）
   连续 JINGUI_OC_BLIND_TRY 次读都没有任何应答时，直接"盲下发"一次设定值
   （保证读应答丢失时设置也能下发出去），之后继续读复核。
   触发时机（phase 何时被置 0）：
     1) 该路"离线->在线"沿（首次上线 / 掉线恢复）→ JinGuiOcSyncOnOnline() 自动对齐一次；
     2) 菜单就地改阈值 → JinGuiTriggerOcSetNow()；
     3) 协议/网管/U 盘参数改动 → 编排层取件 → JinGuiTriggerOcSet()。
   记日志策略：以上三种触发的失败都记一条事件记录（s_ocNeedLog=1）。
   区别只在"设备是否存在"：未安装的空开永远不会产生上线沿 → 不会触发 1)、也不会被空发帧，
   自然不刷无用记录；一旦上线（有应答 = 空开确实存在），对齐失败就是真实异常
   （拒绝写入 3005H / 被自身钳位），必须可见。
   上电不对任何一路做全量对齐（s_ocPhase 初值=1）：未安装的空开既不会被空发帧，
   也不会进入对齐；已安装的会在其首次上线时对齐。
   注1：读回与设定值不一致时，每一轮都重新下发一次（单次写入可能被从站忽略，重发可自愈）。
   注2：s_ocReadCnt 只在收到有效 0x03 应答时自增（真值计数），放弃兜底一律由 s_ocTryCnt 负责。
   注3：Modbus 异常应答（0x83/0x86/0x90…）会被计入 s_ocExcCnt/s_ocExcCode，便于区分
        "从站没应答"与"从站拒绝写入"（异常码 0x02 非法地址 / 0x03 非法数据值 …）。 */
#define JINGUI_OC_TRY_MAX    12   /* 单路阈值同步最多发 12 帧（读或写），约 12 圈 ≈29s；改小可缩短占用 */
#define JINGUI_OC_BLIND_TRY   2   /* 连续 2 次读无任何应答 -> 盲下发设定值 */
#define JINGUI_OC_BURST_TICKS 6   /* "连续占拍"窗口：读到不一致并补写后，该路接下来若干拍继续占用发送配额
                                     （窗口内只发读 3005H，应答若仍不一致 handler 立刻再补一帧写）
                                     -> 形成"写/读交替"，把节奏从"每圈一次"压到"每拍一次"；
                                     读回一旦等于设定值立即完成并清窗口。0=关闭（回到每圈一次）。 */
#define JINGUI_OC_WRITE_FC  0x10  /* 写指令功能码：0x10=写多个寄存器(数量1，现用) / 0x06=写单个寄存器 */

void JinGuiSwitch_Init(void);
void JinGuiRecvCallback(uint8_t *buf);   /* RS485_1 接收回调入口 */
void JinGuiOnTick(void);                 /* 30ms 轮询节拍 */
void JinGuiOutLineCheckCount(void);      /* 离线递减检测 */
/* 菜单设置过流保护阈值后调用：重置该路阈值同步状态，触发"读3005H->比对->不一致则下发" */
void JinGuiTriggerOcSet(uint8_t idx);

/* 菜单/协议"就地设置阈值"后的立即同步入口：写入影子设定值(必须) + 登记优先查询。
   由 JinGuiOnTick 在下一个拍子先用本次发送配额发该路 0x03 读 3005H，
   不必等 1s 编排同步，也不必等 s_curIdx 轮到该路。
   注意：本函数只登记、不发送（绝不能在菜单任务里直接发帧，会与 JinGuiTask 抢总线丢包）。 */
void JinGuiTriggerOcSetNow(uint8_t idx, uint16_t val001A);

/* 编排层取走"阈值同步失败"标志（读后清零）：返回 1 表示该路刚发生
   "12 帧发完/尝试耗尽，但空开读回值仍不等于设定值"。读回值与设定值请从
   gJinGuiData[idx].ocProtect / .setThd 取（本模块不直接写日志，保持解耦）。 */
uint8_t JinGuiTakeOcSyncFail(uint8_t idx);

/* 设置本周期输出电量（功能码0x10，寄存器180AH，单位kWh×100，4字节大端）。
   仅下发一帧，不等待/不校验响应，不持久化。
   注意：不要在菜单/其它任务里直接调用（会与 JinGuiTask 的轮询帧冲突导致丢包），
   菜单应调用 JinGuiTriggerEnergySet() 登记请求，由 JinGuiTask 串行下发。 */
void JinGuiSendEnergyWrite(uint8_t idx, uint32_t val001kWh);

/* 菜单设置本周期电量后调用：仅登记待发请求（值+标志），实际帧由 JinGuiTask
   在 JinGuiOnTick 中按"每周期只发一条"的串行节奏下发，避免与轮询帧冲突。 */
void JinGuiTriggerEnergySet(uint8_t idx, uint32_t val001kWh);

/* 每个轮询节拍把各路"下电决策目标态"换算成突发目标态（1=分闸 / 0=合闸），仅取数不下发。
   数据源：gJinGuiData[i].pdStatus（影子字段，由编排层 SyncJinGuiShadowFromPdu 同步）。
   本模块不再直接访问 gPdu[] / PowerDownManager —— 需要下电引擎状态时由编排层搬运。 */
void JinGuiRefreshBurstTarget(void);

void JinGuiTask(void *pvParameters);     /* FreeRTOS 轮询任务 */

#ifdef __cplusplus
}
#endif

/* ---- 以下为 C++ 接口（菜单/显示），不参与 C 链接 ---- */
class Display;   /* 前向声明，避免引入 display.h 完整依赖 */
/* 菜单支持：当前菜单显示的分路索引（0~JINGUI_TOTAL_USER-1），由菜单"分路选择"项上下键切换 */
extern uint8_t gJinGuiMenuIdx;
/* 菜单 active 函数：把 gJinGuiData[gJinGuiMenuIdx] 的实时数据填入 DISPLAY_BUFF，供 itemJinGuiMenu 显示 */
uint8_t JinGuiMenuActiv(Display *_display);

#endif /* __JINGUI_SWITCH_H */
