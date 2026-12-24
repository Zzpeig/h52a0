# 京硅智能空开（配电单元）读取模块说明

本模块从 `RS485_1` 串口轮询读取京硅智能空开（配电单元）的运行数据（电压 / 电流 / 功率 / 电能 / 温度 / 漏电 / 开关状态），并维护每路空开的在线 / 离线状态。模块仅实现**读取**，分合闸下发为后续 TODO。

---

## 一、基本信息

| 项 | 值 |
|---|---|
| 物理串口号 | `gRS485_1`（USART2，9600，自带 64B DMA 缓冲 `RS485_1_RX_BUF_SIZE`） |
| 空开数量 | `JINGUI_TOTAL_USER = 12`，地址 `0x11 ~ 0x1C` |
| 查询方式 | 每 200ms 推进一路（轮询），发 `0x16` 全量遥测帧（addr 16 18 04 00 10） |
| 协议 | 私有 Modbus-RTU 类（功能码 `0x16` 全量遥测 + CRC16） |
| 任务 | `JinGuiTask`（FreeRTOS 任务，200ms 节拍） |
| 与铁塔关系 | 数据存于独立结构 `gJinGuiData[]`，与铁塔 `gPdu[]` 互不干扰 |

---

## 二、文件清单

| 文件 | 作用 |
|---|---|
| `User/JinGuiSwitch/JinGuiSwitch.h` | 数据结构 `JinGuiSwitchData`、全局数组 `gJinGuiData[12]`、接口声明 |
| `User/JinGuiSwitch/JinGuiSwitch.cpp` | 轮询 / 解析 / 在线管理 / 接收回调 / FreeRTOS 任务实现 |
| `User/FunCallBacK.cpp` | `Rs485_1_CallbackData` 回调结构（绑定 `JinGuiRecvCallback`，大缓冲 `rs485_1_rxbuf[1050]` + 独立长度 `rs485_1_rxlen`） |
| `User/InitAllFunAndPara.cpp` | `InitRS485()` 内 `gRS485_1.init(9600)` + 回调注册 + `JinGuiSwitch_Init()` 调用；`RS4851_Send` 发送封装 |
| `User/freertos_demo.cpp` | `xTaskCreate(JinGuiTask, ...)` 任务创建 |
| `Projects/MDK-ARM/GD32F470.uvprojx` | 已加入 `JinGuiSwitch.cpp` 参与编译 |

---

## 三、数据结构

`JinGuiSwitch.h`：

```c
typedef struct {
    uint8_t  addr;        /* 通信地址 0x11~0x1C */
    uint8_t  online;      /* 1=在线 0=离线 */
    uint8_t  offline;     /* 1=离线 0=在线 */
    uint16_t onlineCnt;   /* 在线计数（收到响应充值到 ONLINE_MAX，定时递减） */
    uint8_t  status;      /* 开关状态 0=合闸 1=分闸 */
    uint16_t val_u;       /* 电压 0.1V */
    uint16_t val_a;       /* A相电流 0.01A */
    uint16_t val_b;       /* B相电流 0.01A */
    uint16_t val_p;       /* 功率 0.1W */
    uint16_t val_e;       /* 电能 0.01kWh */
    uint16_t val_t;       /* 温度 0.1℃ */
    uint16_t val_c;       /* 漏电 0.001A */
} JinGuiSwitchData;

extern JinGuiSwitchData gJinGuiData[JINGUI_TOTAL_USER];  /* 12 路 */
```

宏：`JINGUI_TOTAL_USER=12`、`JINGUI_ONLINE_MAX=100`、`JINGUI_OFFLINE_MAX=60`（保留）。

---

## 四、完整数据流

```
[启动期]  串口初始化 → 回调绑定 → 模块初始化 → 任务创建
   │
[运行期]  JinGuiTask(200ms 节拍)
   │  ├─ JinGuiOnTick ──┐
   │                    │ 逐路轮询（s_curIdx 0..11）
   │                    ▼
   │            JinGuiSendCmdData(idx)
   │              → 构造 0x16 全量遥测帧(addr,0x16,0x18,0x04,0x00,0x10)+CRC16
   │              → RS4851_Send → gRS485_1.send → RS485_1 总线
   │                                    │
[空开响应]                               │
   ◄──────── 京硅空开响应帧 ────────────┘
   │
   ▼  中断: DMA 收满 → cmdReceiveHandler
   ├─ getReceivedData → rs485_1_rxbuf[], rs485_1_rxlen
   └─ 调 Rs485_1_CallbackData.fun = JinGuiRecvCallback(buf)
            │
            ▼  JinGuiRecvCallback（运行在 ISR 上下文，只做轻量操作）
       ├─ memcpy 把帧拷到 ISR→任务 缓冲 s_rxFrame[] + 记录 s_rxLen
       └─ 返回；到达通知由 cmdReceiveHandler 经 xUartEventGroup/UART_EVENT_BIT_6 置位唤醒任务
   │
   ▼  JinGuiTask（任务上下文，每 200ms 节拍）
       ├─ xEventGroupWaitBits(UART_EVENT_BIT_6) 等待 ISR 通知（超时 200ms 仍继续轮询查询）
       ├─ 被唤醒后拷出 s_rxFrame 到局部 frame[]
       ├─ CheckModbusRTUFrame(CRC) + JinGuiFindIndexByAddr(addr)
       │     └─ 非京硅帧 → memcpy cmdbuf[2]（保留命令接口形态，无人消费）
       └─ 京硅帧 → DealWithJinGuiData(frame, len)
                        → 解析 val_u/a/e/rateI/status
                        → 写入 gJinGuiData[idx]
                        → JinGuiOnLineCount  标记在线、充值 onlineCnt
   │
   ▼  JinGuiTask 每 200ms: JinGuiOutLineCheckCount()
      onlineCnt 递减，归零 → offline=1, online=0
```

---

## 五、启动期初始化

**① 串口初始化** — `InitAllFunAndPara.cpp`（`InitRS485()` 内）
```cpp
gRS485_1.init(9600);
gRS485_1.setReceiveCallback(cmdReceiveHandler, &Rs485_1_CallbackData);
```

**② 回调数据结构** — `FunCallBacK.cpp`
```cpp
UartCallbackData Rs485_1_CallbackData = {
     &gRS485_1,
     &rs485_1_rxbuf[0],   // 64 字节缓冲（RS485_1_RX_BUF_SIZE），京硅 0x16 响应最长 47 字节
     &rs485_1_rxlen,      // 独立长度，避免与 CmdPort 的 cmdlen 在中断中抢占
     &xUartEventGroup, UART_EVENT_BIT_6,  // 事件组通知（ISR→任务），替代手写标志
     (void(*)(void*))JinGuiRecvCallback   // 接收入口：仅拷贝+置事件位，解析在任务中
};
```

**③ 模块初始化** — `InitAllFunAndPara.cpp`（`InitRS485()` 末尾）
```cpp
JinGuiSwitch_Init();   // 填 gJinGuiData[12] 默认地址 0x11~0x1C，初始 offline
```

**④ 任务创建** — `freertos_demo.cpp`
```cpp
xTaskCreate((TaskFunction_t )JinGuiTask, "JinGui", JINGUI_STK_SIZE, NULL, JINGUI_PRIO, &JinGuiTask_Handler);
```

---

## 六、运行期关键函数

| 函数 | 位置 | 作用 |
|---|---|---|
| `JinGuiTask` | JinGuiSwitch.cpp | FreeRTOS 任务，200ms 节拍驱动轮询 + 离线检测 |
| `JinGuiOnTick` | JinGuiSwitch.cpp | 推进 `s_curIdx`，调用 `JinGuiSendCmdData` 发一路读查询 |
| `JinGuiSendCmdData` | JinGuiSwitch.cpp | 构造 0x16 全量遥测帧（addr/0x16/0x1804/0x0010/CRC）并经 `RS4851_Send` 发出 |
| `JinGuiRecvCallback` | JinGuiSwitch.cpp | RS485_1 接收回调（ISR）：仅拷贝帧到缓冲 + 置 `s_rxPending` 标志，不做解析 |
| `DealWithJinGuiData` | JinGuiSwitch.cpp | 解析 0x16 响应（pdat[7..] 电流/电能/电压/百分比/分合闸）存入 `gJinGuiData` |
| `JinGuiOnLineCount` | JinGuiSwitch.cpp | 收到有效响应：标记 online、充值 `onlineCnt` |
| `JinGuiOutLineCheckCount` | JinGuiSwitch.cpp | 每 200ms 递减 `onlineCnt`，归零判离线 |
| `JinGuiFindIndexByAddr` | JinGuiSwitch.cpp | 地址 → 数组索引，找不到返回 -1 |
| `RS4851_Send` | InitAllFunAndPara.cpp | 发送封装：`gRS485_1.send` |
| `cmdReceiveHandler` | FunCallBacK.cpp | 串口中断回调：取 DMA 数据 → 调 `.fun` |
| `CheckModbusRTUFrame` | InitAllFunAndPara.cpp | CRC16 校验，返回 1 为有效帧 |

---

## 七、查询 / 响应帧格式

**查询帧（主机 → 空开，8 字节，exp 的 0x16 全量遥测命令）**
```
[addr][0x16][0x18][0x04][0x00][0x10][CRC_L][CRC_H]
   │      功能码   寄存器0x1804高/低  个数0x0010高/低  CRC16(低/高)
```
> 注意：与早前移植的 `0x03 0x0001 0x004B` 不同，京硅真实协议用自定义功能码 `0x16` 拉全量遥测；
> `0x0001/0x004B` 为臆造参数，已废弃。

**响应帧（空开 → 主机，0x16，约 47 字节）**（偏移移植自 exp `DealWithJinGuiData` 京硅分支）
```
pdat[0]    = 从站地址
pdat[1]    = 0x16
pdat[7..10]  = 电流（32-bit 有符号，/10 → val_a，单位 0.1A）
pdat[15..18] = 累计电能（32-bit → val_e）
pdat[3..6]   = 电压（4 字节大端，单位 V 2 位小数，原值=V×100 → val_u，单位 0.01V；依据《批量读取关键数据包及状态字.md》附录E）
pdat[36] bit7 = 1 → 分闸 / 0 → 合闸（val_status）
pdat[44]   = 电流百分比（→ rateI）
pdat[..]   = CRC16 两字节（由 CheckModbusRTUFrame 校验）
```

---

## 八、注意事项

1. **总线独占**：RS485_1 现被京硅 200ms 轮询独占。串口升级（MNC-EN）实际入口在 **RS485_2（`ch_UART`）**，不在 RS485_1；RS485_1 原命令接口（`cmdbuf[2]`）仍保留但无人消费。
2. **未实现分合闸**：`JinGuiDriveByPduState()` 按约定留空。后续若需 `gPdu[i].ctrl().GetPowerDownStatus()`（0=下电 / 1=上电）→ 空开分闸 / 合闸（0x05 写帧，见 exp `SetJinGuiDataCmd`），在此函数补充，并经 `RS4851_Send` 下发。
3. **与铁塔独立**：数据存 `gJinGuiData[]`，与铁塔 `gPdu[]` 互不干扰。
4. **并发安全**：RS485_1 使用独立接收长度 `rs485_1_rxlen`，避免与 `CmdPort` 共用 `cmdlen` 在中断中被抢占改写。

---

## 九、可调参数

| 参数 | 位置 | 说明 |
|---|---|---|
| `JINGUI_TOTAL_USER` | JinGuiSwitch.h | 空开数量（改数量时同步调整地址映射 `0x10\|((i%12)+1)`） |
| `JINGUI_ONLINE_MAX` | JinGuiSwitch.h | 在线计数上限（100）；约 100×200ms≈20s 无响应判离线 |
| `JinGuiTask` 的 `delay=200ms` | JinGuiSwitch.cpp | 轮询节拍（每路一发，12 路一轮 ≈ 2.4s） |
| 波特率 9600 | InitAllFunAndPara.cpp `gRS485_1.init(9600)` | 须与空开一致 |
