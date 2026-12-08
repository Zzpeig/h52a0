#ifndef __CHANNEL_DEF_H
#define __CHANNEL_DEF_H

/* ── P2 解耦（2026-09-29）：从 InitAllFunAndPara.h 迁出的"通道-协议"最小定义 ──
   目的：让 BSP/4G 等传输层只依赖本窄头，而非整张 God 头。
   注：Channel_T 内嵌 CYDT1363（协议对象，User 层），彻底反转留待后续增量。 */
#include <stdint.h>
#include "FreeRTOS.h"                        /* FreeRTOS.h 须先于 event_groups.h */
#include "event_groups.h"                    /* EventBits_t */
#include "./BSP/NET/Types.h"                 /* u8/uint16 等通道类型 */
#include "./BSP/UPGRADE_CODE/UpgradeCode.h"  /* UpgradeCode */
#include "cydt1363.h"                        /* CYDT1363 */

typedef  void (* FunSend)(uint8_t * buf,uint16_t len);

typedef struct
{
    UpgradeCode          upgrade;
    CYDT1363             ydt1363;
    uint8_t              isModBusRtu;
    FunSend              send;
    // 接收侧绑定（单点配置）
    EventBits_t          rxEventBit;
    uint8_t*             rxBuffer;
    volatile uint16_t*   rxLength;
} Channel_T;

/* 协议帧分发（定义于 User/InitAllFunAndPara.cpp） */
uint8_t *Common_Data_Process(
    Channel_T *ch,
    uint8_t *pbuf,
    uint16_t datlen,
    uint16_t *out_len
);
bool UartOnRecvFrame(Channel_T *ch);
bool ChannelOnRecvFrame(Channel_T *ch);

/* ── P2 God 头拆分迁入（2026-09-29）：通道运行实例 + YDT 映射 + 升级接收缓冲 ── */
extern Channel_T  ch_UART;   /* 定义于 InitAllFunAndPara.cpp */
extern Channel_T  ch_TCP;    /* 定义于 InitAllFunAndPara.cpp */
extern Channel_T  ch_4G;     /* 定义于 4gNetWork.cpp */

extern uint8_t           recvbuf1363[1046];        /* 串口升级/协议接收缓冲（InitAllFunAndPara.cpp） */
extern volatile uint16_t recvDatLen;

uint8_t *NetOnRecvFrame(uint8* rx_buf, uint16 rx_len, uint16* out_tx_len);

/* YDT1363 协议版本映射表（V1.2/V2.2/V3.0，定义于各自 Ydt1363VersionNN.cpp） */
typedef bool (*YdtFun)(CYDT1363* pDev);
typedef struct {
    uint16_t CidCode;    /* 设备CID编码 */
    YdtFun    fun;       /* 对应的功能回调函数指针 */
} ydtmap;

extern ydtmap ydtV22Map[];
extern ydtmap ydtV12Map[];
extern ydtmap ydtV30Map[];
extern uint8_t v22MapLen;
extern uint8_t v30MapLen;

#endif /* __CHANNEL_DEF_H */
