/*************************************************************************
*WKS GD32F470ZIT6核心板
*FreeRTOS移植实验
*************************************************************************/
#include "freertos_demo.h"
#include "./BSP/PARAFAT/Cparafat.h"  // ./BSP/PARAFAT/
#include "AlarmConfig.h"           // User/
#include "./SYSTEM/gpio/gpio.h"
#include "./BSP/KEY/key.h"         // ./BSP/KEY/   xKeyEventGroup/key
#include "DoConfig.h"              // User/        AcOnLineDelect/ctrlDownToDo/doOutPut/UpdateAlarmDoLink
#include "./BSP/RN8209D/rn8209d.h" // grn8209d_1/2
#include "PbBatteryManager.h"      // User/        gBatteryManager
#include "./BSP/CANRULELN/canruleln.h"  // pcanRuleln0
#include "FunCallBacK.h"           // User/        xUartEventGroup
#include "./BSP/4G/4gNetWork.h"
#include "tcp.h"
#include "SnmpTask.h"
#include "./SYSTEM/can/can.h"
#include "./SYSTEM/ADC/ADC.h"
#include "./SYSTEM/RTC/rtc.h"
#include "PeakShavingManager.h"
#include "PowerDistribution/PowerDistributionUnit.h"
#include "JinGuiSwitch/JinGuiSwitch.h"




#include "./BSP/MENUITEMCTRL/menuItemCtrl.h"

#include  "InitAllFunAndPara.h"

extern ParaFat parafatPdu;   // PDU 配电单元专属 PARAFAT 实例（InitAllFunAndPara.cpp 定义）

/* ====== 编排层：配电单元(PDU) <->  京硅智能空开 的影子数据同步 ======
   解耦设计（A2/B2）：两个模块互不引用 —— PDU 不再调用 JinGuiTriggerOcSet()，
   京硅模块不再读 gPdu[]/PowerDownManager；跨模块的数据与请求统一由本函数"搬运"：
     1) 阈值  ：下电引擎设定的过流保护阈值 → 空开影子字段 setThd（0.01A）
     2) 目标态：下电决策结果 → 影子字段 pdStatus（0=下电 1=上电 3=不动作）
     3) 请求  ：取走 PDU 的"阈值已改"请求，转交京硅触发一次阈值同步
                （读 3005H → 比对 → 不一致则下发）
   调用位置：创建京硅任务前一次（保证首轮突发分/合闸用真实目标态）+ 每秒任务里一次。 */
#if (PDU_UNIT_COUNT != JINGUI_TOTAL_USER)
#error "PDU_UNIT_COUNT must equal JINGUI_TOTAL_USER (unit index mapping)"
#endif

#include "./BSP/RunMon/RunMon.h"   /* recordOcSyncFailEvent(): PDU 3005H sync-fail event record */

static void SyncJinGuiShadowFromPdu(void)
{
    static uint8_t s_ocFailLogCnt = 0;   /* event-log write count (diagnostic) */
    for (uint8_t i = 0; i < JINGUI_TOTAL_USER; i++) {
        gJinGuiData[i].setThd   = gPdu[i].ocProtectThreshold();
        if (gPdu[i].takeOcSyncReq()) {
            JinGuiTriggerOcSet(i);              /* 该路过流阈值已改：触发阈值同步 */
        }
        if (JinGuiTakeOcSyncFail(i)) {
            recordOcSyncFailEvent(i, gJinGuiData[i].ocProtect, gJinGuiData[i].setThd);
            if (s_ocFailLogCnt < 255) s_ocFailLogCnt++;
        }
        gJinGuiData[i].pdStatus = gPdu[i].ctrl().GetPowerDownStatus();
    }
}

//#include "./BSP/LED/led.h"
//#include "./BSP/LCD/lcd.h"

#include <stdio.h>
#include  "./BSP/comm_bsp.h"
#include "./BSP/RunMon/RunMon.h"

/*******************************************FreeRTOS配置***********************************************/

//START_TASK 任务 配置 
//包括: 任务句柄 任务优先级 堆栈大小 创建任务
#define START_TASK_PRIO 1                   /* 任务优先级 */
#define START_STK_SIZE  128                 /* 任务堆栈大小 */
TaskHandle_t            StartTask_Handler;  /* 任务句柄 */
void start_task(void *pvParameters);        /* 任务函数 */

//TASK1 任务 配置 按建
//包括: 任务句柄 任务优先级 堆栈大小 创建任务
#define KEY_SCAN_PRIO      3                   /* 任务优先级 */
#define TASK1_STK_SIZE  128                 /* 任务堆栈大小 */
TaskHandle_t            Task1Task_Handler;  /* 任务句柄 */
void keyScanTask(void *pvParameters);             /* 任务函数 */

//TASK2 任务 配置 AD
//包括: 任务句柄 任务优先级 堆栈大小 创建任务
#define GET_AD_PRIO      2                   /* 任务优先级 */
#define TASK2_STK_SIZE  256                 /* 任务堆栈大小 */
TaskHandle_t            Task2Task_Handler;  /* 任务句柄 */
void getAdTask(void *pvParameters);             /* 任务函数 */


//TASK3 任务 配置 校准
//包括: 任务句柄 任务优先级 堆栈大小 创建任务
#define CALIAB_RN8209_PRIO      2                   /* 任务优先级 */
#define TASK3_STK_SIZE  256                /* 任务堆栈大小 */
TaskHandle_t            Task3Task_Handler;  /* 任务句柄 */
void caliabRn8209Task(void *pvParameters);             /* 任务函数 */


//TASK4 任务 配置 显示
//包括: 任务句柄 任务优先级 堆栈大小 创建任务
#define SCREEN_PRIO      4                  /* 任务优先级 */
#define TASK4_STK_SIZE  256                /* 任务堆栈大小 */
TaskHandle_t            Task4Task_Handler;  /* 任务句柄 */
void ScreenTask(void *pvParameters);             /* 任务函数 */


//TASK5 任务 配置 CAN处理
//包括: 任务句柄 任务优先级 堆栈大小 创建任务
#define CAN_PRIO      3                   /* 任务优先级 */
#define TASK5_STK_SIZE  128                /* 任务堆栈大小 */
TaskHandle_t            Task5Task_Handler;  /* 任务句柄 */
void CanTask(void *pvParameters);  


//TASK6 任务 配置 CAN处理
//包括: 任务句柄 任务优先级 堆栈大小 创建任务
#define BATTMANAGER_PRIO      1                   /* 任务优先级 */
#define TASK6_STK_SIZE  256                /* 任务堆栈大小 */
TaskHandle_t            Task6Task_Handler;  /* 任务句柄 */
void BattManagerTask(void *pvParameters); 


#define RS485_PRIO      2                   /* 任务优先级 */
#define TASK7_STK_SIZE  256                /* 任务堆栈大小 */
TaskHandle_t            Task7Task_Handler;  /* 任务句柄 */
void RS485Task(void *pvParameters); 


#define RS485_4G_PRIO      2                   /* 任务优先级 */
#define TASK8_STK_SIZE  512                /* 任务堆栈大小 */
TaskHandle_t            Task8Task_Handler;  /* 任务句柄 */
void RS485_4G_Task(void *pvParameters); 


#define vStackTCP_PRIO      1                  /* 任务优先级 */
#define STACK_TCP_SIZE  512             /* 任务堆栈大小 */
TaskHandle_t            TCPTask_Handler;  /* 任务句柄 */
void vStackTCP_Task(void *pvParameters); 

/* LAN 任务（TCP/1363 + SNMP）轮询周期。
   原为 100ms：SNMP 每轮只处理一帧 ? 上限 10 次/秒，66 项轮询一轮要 ~7s。
   20ms ? 50 次/秒（实测每项 ~23.4ms，一轮 ~2.5s）。
   5ms  ? 200 次/秒（预期一轮 ~0.5~1.0s，受"每请求处理耗时 ~7~15ms"限制）。安全性依据：
     · 本任务优先级最低(1)，2~5 级任务可随时抢占，不会阻塞/饿死其它任务；
     · 每轮工作量有界（tcp::OnTick / SNMP::OnTick 都是"每轮最多一帧"的状态机，
       且无任何按轮数计的超时逻辑 ? 改周期不改变超时语义）；
     · 总线不冲突（W5500 独占 SPI2；记录用 W25Q128 在 SPI4，各自独立的互斥量）；
     · 空唤醒只做 5~6 次 W5500 寄存器读（几微秒），CPU 开销 <1%（见 gCpuIdleCnt 实测）。
   调整只需改这一个数：50ms 稳妥、10ms/5ms 更快、<5ms 收益递减且唤醒开销上升。 */
#define LAN_TICK_MS  5

extern "C" {
#include "usbh_core.h"
}

/* USB 主机任务优先级必须高于显示任务(SCREEN_PRIO=4)：
   ① U 盘 MSC 传输的推进与超时依赖主机被及时服务；若被高优先级任务长期饿死，
      主机可能自动挂起（SOF 停止），USB 库基于 SOF 帧号的超时随之失效 -> 整机卡死；
   ② U 盘升级（尤其字库）期间会长时间停摆（Flash 同 bank 擦写 stall 取指），
      优先级高于显示任务才能尽快把主机状态机推进、避免 OTG 挂起。
   实测背景：字库升级曾出现"进度 0% 永久卡死、必须复位、重启后 U 盘要插拔才识别"。 */
#define USB_PRIO      5
#define TASK9_STK_SIZE  512
TaskHandle_t            Task9Task_Handler;
void USB_Task(void *pvParameters);

/* 京硅智能空开（配电单元）读取轮询任务：30ms 节拍查询 12 路空开 */
#define JINGUI_PRIO        2
#define JINGUI_STK_SIZE    256
TaskHandle_t            JinGuiTask_Handler;
void JinGuiTask(void *pvParameters);



#define vStackSNMP_PRIO     1                  /* 任务优先级 */
#define SNMP_STK_SIZE  512                /* 任务堆栈大小 */
TaskHandle_t            SnmpTask_Handler;  /* 任务句柄 */


#define vStackMonitor_PRIO      1                   /* 任务优先级 */
#define STACK_MONITOR_SIZE  128                /* 任务堆栈大小 */
//TaskHandle_t            Task8Task_Handler;  /* 任务句柄 */
void vStackMonitor_Task(void *pvParameters); 



/* 任务函数 */

/******************************************************************************************************/

////LCD刷屏时使用的颜色 
//uint16_t lcd_discolor[11] = {WHITE, BLACK, BLUE, RED,MAGENTA, GREEN, CYAN, YELLOW,BROWN, BRRED, GRAY};                             
                
/*
函数名：freertos_demo
功能：FreeRTOS例程入口函数
参数：无
返回值：无
备注：无
*/



 
uint8_t uart0Sendbuff[4][24]={{"这是串口0"},
 {"这是串口1"},{"这是串口2"},{"这是串口3"}};
uint8_t datalen[4]={10,10,10,10};



extern CanPortA can0;
extern CanPortB can1;
extern ADC ad0;
uint8_t cantest[]={1,2,3,4,5,6,7,8};

extern int16_t tmp_ad1,tmp_ad2;


extern uint8_t portstatus[10];
extern GPIO io_port;
extern PowerDownConfig downConfig_t;
extern uint8_t hour, min, sec,ampm;




void freertos_demo(void)
{
    xTaskCreate((TaskFunction_t )start_task,            /* 任务函数 */
                (const char*    )"start_task",          /* 任务名称 */
                (uint16_t       )START_STK_SIZE,        /* 任务堆栈大小 */
                (void*          )NULL,                  /* 传入给任务函数的参数 */
                (UBaseType_t    )START_TASK_PRIO,       /* 任务优先级 */
                (TaskHandle_t*  )&StartTask_Handler);   /* 任务句柄 */
    vTaskStartScheduler();
}

/*
函数名：start_task
功能：启动任务
参数：pvParameters  传入参数(未用到)
返回值：无
备注：无
*/

/* ==================== N28：任务心跳 + 专职喂狗任务 ====================
   为什么不再用 idleHook 喂狗 ?：
     · idleHook 的判据是"CPU 有空闲" ? ? 某个任务【合法地】长期占着 CPU（如一次 5 s 的
       Flash 擦写 ?）? 就会被误复位 ?；
     · 反之，若某任务卡死而其它任务仍在跑 ? ? idleHook 照样喂狗 ? 卡死被【掩盖】??
   现在（判据 = "每个任务都在窗口内报过到" ?）：
     · 各轮询任务在主循环顶部调用 HB_REPORT(id) ?（自增一次，约 2 条指令 ?）
     · WdgFeedTask（优先级 2 ?、每 500 ms 一次 ?）逐个体检：
         全部报到 ? 喂狗 ?
         有任务超时 ? ? 【故意不喂】+ 把"是谁"写进 BKP SRAM slot 31 ?
                        ? 4 s 后看门狗复位 ? 与 N24 熔断保护联动 ???
     · ? 自我饿死检测：若本次体检比预期晚了 > 1.5 s ? ? 说明有任务（【含未注册的】?）
       在死占 CPU ? 同样判定异常 ? 不喂狗 ? ? 覆盖未注册任务 ???
     · ?? 若喂狗任务创建失败 ? ? 自动退回旧行为（idleHook 兜底 ?）? 不会失控 ?
   诊断入口（J-Link 直接读变量名 ?）：
     g_hb[]          各任务心跳计数（每个任务一个 ?）
     g_hbBadMask     ? 最近一次"未报到"的任务位图（0=全部健康 ?；0xFFFF=喂狗任务被饿死 ?）
                        —— 复位后去 BKP slot 31 / 崩溃记录 rec[13] 看 ?
     g_wdgFeedCnt    喂狗成功次数 ?      g_wdgSkipCnt  判定异常不喂的次数 ?
     g_wdgStarveCnt  本任务被饿死次数 ?  g_hbSeen[]    各任务上次报到的 tick ?
   设计取舍（如实记录 ?）：纯事件等待型任务（如 RS485Task 用 portMAX_DELAY 等 UART ?）
     不注册心跳 ? —— 因为"静默无数据"与"卡死"无法区分 ?；它们由自我饿死检测兜底 ?。 */
#include "./BSP/BACKUP_SRAM/backupsram.h"   /* N28：把"卡死任务位图"写进 BKP SRAM ? */

#define HB_CNT           11u
#define HB_TIMEOUT_MS    4000u      /* N28+：2.5 → 4 s ? 提高位图精度（只报真凶 ?、少牵连同伴 ?）*/      /* 每个任务 2.5 s 内必须报到一次 ?（含裕量 ?，可实测收紧 ?）*/
#define HB_CHECK_MS      500u       /* 体检周期 ? */
#define HB_STARVE_MS     1500u      /* 体检迟到超此值 ? 判定"被饿死"? */
#define WDT_STK_SIZE     128u
#define BKP_SLOT_HB_FAULT 31u       /* 与 gd32f4xx_it.cpp 里的同名宏语义一致 ?（卡死任务位图 ?）*/

#define HB_KEYSCAN   0u
#define HB_GETAD     1u
#define HB_SCREEN    2u
#define HB_CAN       3u
#define HB_RS485_4G  4u
#define HB_LAN       5u
#define HB_USB       6u
#define HB_BATT      7u
#define HB_RS485     8u             /* N28+：补注册 ?（事件驱动型，靠"阻塞≠卡死"规则安全 ?）*/
#define HB_RN8209    9u             /* N28+：补注册（校准任务 ?）*/
#define HB_JINGUI    10u            /* N28+：补注册（京硅轮询任务，定义在 JinGuiSwitch.cpp ?）*/

#define HB_REPORT(id)   (g_hb[(id)]++)

volatile uint32_t g_hb[HB_CNT];          /* 各任务心跳计数（J-Link 可读 ?）*/
volatile uint32_t g_hbLast[HB_CNT];      /* 上次读到的心跳值 ? */
volatile uint32_t g_hbSeen[HB_CNT];      /* 上次心跳变化的 tick ? */
volatile uint16_t g_hbBadMask;           /* 最近一次体检未报到的任务位图 ?（16 位 ? 支持 11+ 个任务 ?）*/
volatile uint32_t g_wdgFeedCnt;          /* 喂狗成功次数 ? */
volatile uint32_t g_wdgSkipCnt;          /* 判定异常、故意不喂的次数 ? */
volatile uint32_t g_wdgStarveCnt;        /* 本任务被饿死次数 ? */
volatile uint8_t  g_wdgTaskOk;           /* 1 = 喂狗任务已创建 ?（0 ? idleHook 兜底 ?）*/

/* ? 每个心跳索引对应的【任务句柄变量地址】?（取地址 ? 运行时读到最新句柄 ?，
   因为句柄由 xTaskCreate 在喂狗任务创建之后才写入 ?）。
   ?? 顺序必须与上面的 HB_xxx 编号严格一致 ?（表下标 = 心跳下标 ?）。 */
static TaskHandle_t *const s_hbHandlePtr[HB_CNT] = {
    &Task1Task_Handler,                 /* HB_KEYSCAN   = 0 ? */
    &Task2Task_Handler,                 /* HB_GETAD     = 1 ? */
    &Task4Task_Handler,                 /* HB_SCREEN    = 2 ? */
    &Task5Task_Handler,                 /* HB_CAN       = 3 ? */
    &Task8Task_Handler,                 /* HB_RS485_4G  = 4 ? */
    &TCPTask_Handler,                   /* HB_LAN       = 5 ? */
    &Task9Task_Handler,                 /* HB_USB       = 6 ? */
    &Task6Task_Handler,                 /* HB_BATT      = 7 ? */
    &Task7Task_Handler,                 /* HB_RS485     = 8 ? */
    &Task3Task_Handler,                 /* HB_RN8209    = 9 ? */
    &JinGuiTask_Handler,                /* HB_JINGUI    = 10 ? */
};

/* 把"卡死任务位图"写进 BKP SRAM ?（复位后仍可读 ? 供 N24 记录/事后定位 ?）*/
/* ? N29：给 SNMP 用的看门狗/心跳诊断取值口（C 链接 ? 供 SNMP/snmp_agent.c 调用 ?）
   OID 映射：1.3.6.1.4.1.61739.1.1.1.6=位图 7=喂狗次数 8=疑似卡死次数 9=被饿死次数 ? */
extern "C" void wdg_diag_get(unsigned int *out4)
{
    if (out4 == 0) {
        return;
    }
    out4[0] = (unsigned int)g_hbBadMask;
    out4[1] = (unsigned int)g_wdgFeedCnt;
    out4[2] = (unsigned int)g_wdgSkipCnt;
    out4[3] = (unsigned int)g_wdgStarveCnt;
}

static void hb_fault_persist(uint16_t mask)
{
    uint32_t w = (uint32_t)mask;
    backup_sram_init();
    write_to_backup_sram(BKP_SLOT_HB_FAULT, &w, 1u);
}

/* ? 专职喂狗任务（优先级 2 ?：高于 BattManager(1) ?、与低优先级任务时间片共存 ?）*/
static void WdgFeedTask(void *pvParameters)
{
    TickType_t lastChk = xTaskGetTickCount();
    TickType_t now;
    uint32_t   v;
    uint32_t   i;
    uint16_t   bad;                 /* N28+：扩容到 16 位（现监控 11 个任务 ? 8 位不够 ?）*/
    TaskHandle_t h;                 /* N28：被体检任务的句柄 ? */
    eTaskState   st;                /* N28：该任务当前状态 ?（eBlocked ? 视为健康 ?）*/

    (void)pvParameters;

    for (i = 0u; i < HB_CNT; i++) {
        g_hbLast[i] = g_hb[i];
        g_hbSeen[i] = lastChk;          /* 启动宽限：先给满一个窗口 ? */
    }
    g_wdgTaskOk = 1u;

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(HB_CHECK_MS));
        now = xTaskGetTickCount();

        bad = 0u;
        if ((now - lastChk) > (TickType_t)pdMS_TO_TICKS(HB_STARVE_MS)) {
            g_wdgStarveCnt++;           /* ? 我自己被饿死了 ? 有任务在死占 CPU ? */
            bad = 0xFFFFu;
        }
        lastChk = now;

        for (i = 0u; i < HB_CNT; i++) {
            /* ?? 关键规则："阻塞 ≠ 卡死" ?
               任务处于 eBlocked（等队列/事件/vTaskDelay ?）或 eSuspended（显式挂起 ?）
                 ? 它既没占 CPU、也没卡住 ? 视为【健康】? 不要求它报心跳 ?
               反之：既不阻塞、心跳又超时 ? 才是【真卡死】?（死循环 / 死等标志位 ?）
               —— 这条规则让"事件驱动型任务"（如 RS485Task 用 portMAX_DELAY 等 UART ?）
                  也能安全纳入监控 ??? */
            h = *(s_hbHandlePtr[i]);
            if (h != NULL) {
                st = eTaskGetState(h);
                if ((st == eBlocked) || (st == eSuspended)) {
                    g_hbLast[i] = g_hb[i];
                    g_hbSeen[i] = now;
                    continue;                    /* 健康 ? */
                }
            }
            v = g_hb[i];
            if (v != g_hbLast[i]) {              /* 报到了 ? 刷新时间戳 ? */
                g_hbLast[i] = v;
                g_hbSeen[i] = now;
            } else if ((now - g_hbSeen[i]) > (TickType_t)pdMS_TO_TICKS(HB_TIMEOUT_MS)) {
                bad |= (uint16_t)(1u << i);       /* ? 超时未报到 ? 该任务卡死 */
            }
        }

        g_hbBadMask = bad;
        if (bad == 0u) {
            fwdgt_counter_reload();      /* ? 全部健康 ? 才喂狗 ? */
            g_wdgFeedCnt++;
        } else {
            g_wdgSkipCnt++;
            hb_fault_persist(bad);       /* ? 记下"是谁"? ? 不喂 ? 4 s 后复位 ? */
        }
    }
}

void start_task(void *pvParameters)
{
    taskENTER_CRITICAL();           /* 进入临界区 */
    /* 创建任务1 */
    xTaskCreate((TaskFunction_t )keyScanTask,
                (const char*    )"keyScanTask",
                (uint16_t       )TASK1_STK_SIZE,
                (void*          )NULL,
                (UBaseType_t    )KEY_SCAN_PRIO,
                (TaskHandle_t*  )&Task1Task_Handler);
    /* 创建任务2 */
    xTaskCreate((TaskFunction_t )getAdTask,
                (const char*    )"getAdTask",
                (uint16_t       )TASK2_STK_SIZE,
                (void*          )NULL,
                (UBaseType_t    )GET_AD_PRIO,
                (TaskHandle_t*  )&Task2Task_Handler);
								
//		 /* 创建任务3 */
    xTaskCreate((TaskFunction_t )caliabRn8209Task,
                (const char*    )"caliabRn8209Task",
                (uint16_t       )TASK3_STK_SIZE,
                (void*          )NULL,
                (UBaseType_t    )CALIAB_RN8209_PRIO,
                (TaskHandle_t*  )&Task3Task_Handler);	

   	 /* 创建任务4 */
    xTaskCreate((TaskFunction_t )ScreenTask,
                (const char*    )"ScreenTask",
                (uint16_t       )TASK4_STK_SIZE,
                (void*          )NULL,
                (UBaseType_t    )SCREEN_PRIO,
                (TaskHandle_t*  )&Task4Task_Handler);		

      	 /* 创建任务5 */
   xTaskCreate((TaskFunction_t )CanTask,
								(const char*    )"CanTask",
								(uint16_t       )TASK5_STK_SIZE,
								(void*          )NULL,
								(UBaseType_t    )CAN_PRIO,
								(TaskHandle_t*  )&Task5Task_Handler);								
								
								
	      	 /* 创建任务6 */
   xTaskCreate((TaskFunction_t )BattManagerTask,
								(const char*    )"BattManager",
								(uint16_t       )TASK6_STK_SIZE,
								(void*          )NULL,
								(UBaseType_t    )BATTMANAGER_PRIO,
								(TaskHandle_t*  )&Task6Task_Handler);


 	 /* 创建任务7 */
   xTaskCreate((TaskFunction_t )RS485Task,
								(const char*    )"RS485",
								(uint16_t       )TASK7_STK_SIZE,
								(void*          )NULL,
								(UBaseType_t    )RS485_PRIO,
								(TaskHandle_t*  )&Task7Task_Handler);								
								
	 	 /* 创建任务8 */
   xTaskCreate((TaskFunction_t )RS485_4G_Task,
								(const char*    )"4G_Task",
								(uint16_t       )TASK8_STK_SIZE,
								(void*          )NULL,
								(UBaseType_t    )RS485_4G_PRIO,
								(TaskHandle_t*  )&Task8Task_Handler);		
								
	 	 /* 创建任务9 */
   xTaskCreate((TaskFunction_t )vStackTCP_Task,
								(const char*    )"LAN_Task",
								(uint16_t       )STACK_TCP_SIZE,
								(void*          )NULL,
								(UBaseType_t    )vStackTCP_PRIO,
								(TaskHandle_t*  )&TCPTask_Handler);


//   	 /* SNMP任务 */
//   xTaskCreate((TaskFunction_t )SNMP_Task,
//								(const char*    )"Snmp_Task",
//								(uint16_t       )SNMP_STK_SIZE,
//								(void*          )NULL,
//								(UBaseType_t    )vStackSNMP_PRIO,
//								(TaskHandle_t*  )&SnmpTask_Handler);


								

//  xTaskCreate(vStackMonitor_Task, 
//                "StackMon", 
//                STACK_MONITOR_SIZE, 
//                NULL, 
//                vStackMonitor_PRIO, 
//                NULL);								
								
								
								
    /* USB任务 */
    xTaskCreate((TaskFunction_t )USB_Task,
                (const char*    )"USB",
                (uint16_t       )TASK9_STK_SIZE,
                (void*          )NULL,
                (UBaseType_t    )USB_PRIO,
                (TaskHandle_t*  )&Task9Task_Handler);

    /* 京硅任务启动前先同步一次影子数据，避免首轮突发分/合闸使用默认目标态 */
    SyncJinGuiShadowFromPdu();

   xTaskCreate((TaskFunction_t )JinGuiTask,
                (const char*    )"JinGui",
                (uint16_t       )JINGUI_STK_SIZE,
                (void*          )NULL,
                (UBaseType_t    )JINGUI_PRIO,
                (TaskHandle_t*  )&JinGuiTask_Handler);

    /* ? N28：创建专职喂狗任务（优先级 2 ? —— 高于 BattManager(1) ?、
       与 GET_AD/RS485/JinGui(2) 时间片共存 ?）? 它必须能定时跑起来 ? */
    xTaskCreate((TaskFunction_t )WdgFeedTask,
                (const char*    )"WdgFeed",
                (uint16_t       )WDT_STK_SIZE,
                (void*          )NULL,
                (UBaseType_t    )2,
                (TaskHandle_t*  )NULL);

    vTaskDelete(StartTask_Handler); /* 删除开始任务 */
    taskEXIT_CRITICAL();            /* 退出临界区 */
}

/*
函数名：keyScanTask
功能：任务1
参数：pvParameters  传入参数(未用到)
返回值：无
备注：无
*/
void keyScanTask(void *pvParameters)
{
    uint32_t task1_num = 0;
	    
	  xKeyEventGroup = xEventGroupCreate();//创建按键事件组
//    key.setDisPlay(&display);
    while(1)
    {
        HB_REPORT(HB_KEYSCAN);      /* N28 心跳：按键任务活着 ? */
       
		
		
		     key.keyScan();        //按键扫描
			
			 	
        vTaskDelay(40);                                               /* 延时1000ticks */
    }
}

/*
函数名：getAdTask
功能：任务2
参数：pvParameters  传入参数(未用到)
返回值：无
备注：无
*/


uint8_t showflag = 1;


int16_t tmp1[10]={0};
int16_t tmp2[10]={0};
uint8_t stopFlag;







void CheckGPIOStatus(void);
uint8 testTrap =0;
 int16_t tempVal[2];                        /* 真实值 或 故障时占位值 2500 */
 volatile uint8_t g_tempSensorFault = 0;    /* N6：bit0/bit1 = 通道1/2 传感器故障 */

/* ---- 温度通道统一更新（N6 修复）-------------------------------------------
   故障判据：raw 为 TEMP_SENSOR_FAULT，或落在有效量程 [-50.00, +150.00]℃ 之外。
     · 故障：tempVal[ch] 保持修复前的占位值 2500，并把故障位置 1
     · 正常：tempVal[ch] 写真实值，并清故障位
   为什么故障时不改 tempVal[]：
     tempVal[0] 同时是 LCD（MenuItem.cpp）、YD/T1363（V2.2:433 / V3.0:588）和
     本机过温/欠温告警（AlarmConfig.cpp BaseSource）的输入。写哨兵会连带改变
     显示、协议报文和告警判据，风险外溢；改用独立的故障标志位，以上三处行为
     与修复前逐字节一致。
   修复前这里是 `tempVal[i] = raw < -5000 ? 2500 : raw;`，故障与"真 25.00℃"
   无法区分；"可区分"由 SNMP 层 TempGet() 依据本标志位完成。
   ------------------------------------------------------------------------- */
static void TempChannelUpdate(uint8_t ch, int16_t raw)
{
    if (raw == TEMP_SENSOR_FAULT || raw < TEMP_VALID_MIN || raw > TEMP_VALID_MAX)
    {
        tempVal[ch] = TEMP_FAULT_NOMINAL;
        g_tempSensorFault |= (uint8_t)(1u << ch);
    }
    else
    {
        tempVal[ch] = raw;
        g_tempSensorFault &= (uint8_t)~(1u << ch);
    }
}

void getAdTask(void *pvParameters)
{
    CanData rbuf={0};
    uint8_t times = 0;
	
   
		
    while(1)
    {
        HB_REPORT(HB_GETAD);        /* N28 心跳：AD 任务活着 ? */
        parafat.tickCommitCountdown(); // auto-commit dirty params after 5s idle
        parafatPdu.tickCommitCountdown();  // PDU 配电单元参数自动提交
        parafatPeak.tickCommitCountdown(); // 错峰参数自动提交
        gPeakShaving.Tick();           // 错峰控制每拍调度
			
			  tickRunMonCountdown();
        tickEventMonCheck();
			 //从AD通道14中获取得取样值,取10次采样平均值
       int16_t tmp_ad = ad0.get_result_average(14, 10);
			 tmp1[times]= ad0.get_temp(tmp_ad);//转换为温度值
			 //从AD通道15中获取得取样值,取10次采样平均值
       tmp_ad = ad0.get_result_average(15, 10);
			 tmp2[times]= ad0.get_temp(tmp_ad);//转换为温度值
			
			times++;
			if(times>=10)times=0;
			int32_t tmptotal=0;
			for(uint8_t i=0;i<10;i++)
			{
				tmptotal+=tmp1[i];
			}
			int16_t tmpReslut = tmptotal/10;
			TempChannelUpdate(0, tmpReslut);
			
		 tmptotal=0;
			for(uint8_t i=0;i<10;i++)
			{
				tmptotal+=tmp2[i];
			}
			 tmpReslut = tmptotal/10;
			TempChannelUpdate(1, tmpReslut);
			

		//	 SecondsToDateTime_2000(date_time, &dt);
				rtc_get_time(&hour, &min, &sec, &ampm);
			
			
			 AcOnLineDelect();
     
			
			
			 ctrlDownToDo[0].executePowerDown();
			 if( ctrlDownToDo[0].GetPowerDownStatus() == 0){//下电
				   doOutPut[0] = 1;
			 }else if( ctrlDownToDo[0].GetPowerDownStatus() == 1){//上电
				    doOutPut[0] = 0;
			 }
			 
			  ctrlDownToDo[1].executePowerDown();
			  if( ctrlDownToDo[1].GetPowerDownStatus() == 0){//下电
				   doOutPut[1] = 1;
			 }else if( ctrlDownToDo[1].GetPowerDownStatus() == 1){//上电
				    doOutPut[1] = 0;
			 }

			  ctrlDownToDo[2].executePowerDown();
			  if( ctrlDownToDo[2].GetPowerDownStatus() == 0){//下电
				   doOutPut[2] = 1;
			 }else if( ctrlDownToDo[2].GetPowerDownStatus() == 1){//上电
				    doOutPut[2] = 0;
			 }

			  ctrlDownToDo[3].executePowerDown();
			  if( ctrlDownToDo[3].GetPowerDownStatus() == 0){//下电
				   doOutPut[3] = 1;
			 }else if( ctrlDownToDo[3].GetPowerDownStatus() == 1){//上电
				    doOutPut[3] = 0;
			 }

			  ctrlDownToDo[4].executePowerDown();
			  if( ctrlDownToDo[4].GetPowerDownStatus() == 0){//下电
			  doOutPut[4] = 1;
			  }else if( ctrlDownToDo[4].GetPowerDownStatus() == 1){//上电
			  doOutPut[4] = 0;
			  }

			  // ====== 配电单元（12路）下电判定，紧接原5路 DO 之后 ======
			  for (uint8_t u = 0; u < PDU_UNIT_COUNT; u++) {
			      gPdu[u].execute();
			  }
			  SyncJinGuiShadowFromPdu();   /* 下电判定后：同步影子数据（阈值/目标态）并转交阈值同步请求 */

			  CheckGPIOStatus();
       gAlarmManager.AlarmRegList_CheckAndUpdateTrigger();
       UpdateAlarmDoLink();

 		 // 先等待DUPDIF更新并采集一拍（三路同拍），再读取换算
		   if(grn8209d_1.sampleDc() == 0){
			     battI1 = grn8209d_1.readDcCurrent_a()*100;
			     BattVolt = grn8209d_1.readDcVoltage()*100;
			   }
		   if(grn8209d_2.sampleDc() == 0){
			     battI2 = grn8209d_2.readDcCurrent_a()*100;
			   }
			 
			 if((battI1<=-50)||(battI1>=50)){
			   BaseBattI1 = battI1 * gBatteryManager.GetDiverterRangeBase200(0);
			 }
			 else
			 {
				  BaseBattI1 = 0;
			 }
			 showBatt1 = BaseBattI1;
			 
			  if((battI2<=-50)||(battI2>=50)){
			   BaseBattI2 = battI2 * gBatteryManager.GetDiverterRangeBase200(1);
				}
				else
				{
					 BaseBattI2 = 0;
				}
			 
         showBatt2 = BaseBattI2;
		
		// BattVolt 已在上面 sampleDc() 成功后读取，此处不再重复读取
		
		// 休眠控制：每20秒检查一次，轮换仍按60秒累计
			{
				static uint32_t sleepSecCounter   = 0;  // 休眠/唤醒检查间隔 20s
				static uint32_t rotationSecCounter = 0;  // 轮换计时间隔 60s（不变）
				sleepSecCounter++;
				rotationSecCounter++;
				if (sleepSecCounter >= SLEEP_CHECK_INTERVAL_SEC) {
					sleepSecCounter = 0;
					uint32_t rotateStep = 0;
					if (rotationSecCounter >= 60) {
						rotateStep = 1;
						rotationSecCounter = 0;
					}
					pcanRuleln0->sleepControlTick(rotateStep, SLEEP_CHECK_INTERVAL_SEC);
					//pcanRuleln1->sleepControlTick(1);//光伏模块暂不参与休眠
				}
			}
	   
       vTaskDelay(1000);                           /* 延时1000ticks */
    }
}


/*
函数名：getAdTask
功能：任务2
参数：pvParameters  传入参数(未用到)
返回值：无
备注：无
*/

void caliabRn8209Task(void *pvParameters)
{
     /* N28+ 心跳：校准任务（事件驱动型 ? 阻塞期间被规则跳过 ? 不会误报 ?）*/
     HB_REPORT(HB_RN8209);
     EventBits_t xEventBits;
    
    while(1)
    {

        xEventBits = xEventGroupWaitBits(
            xUartEventGroup,             // 事件组
            UART_EVENT_BIT_0 | UART_EVENT_BIT_1| UART_EVENT_BIT_2| UART_EVENT_BIT_3,// 等待的事件位
            pdTRUE,                  // 退出时清除事件位
            pdFALSE,                 // 等待任一事件位（或逻辑）
            portMAX_DELAY            // 无限等待
        );
			
			  if(( xEventBits & UART_EVENT_BIT_0 ) != 0) 
				{
					   showflag = 0;
					   Rn8209d::caliabRn8209(&grn8209d_1,&grn8209d_2);
					   showflag = 1;
				}
				else if( ( xEventBits & UART_EVENT_BIT_1 ) != 0 ){
					   showflag = 0;
					   Rn8209d::keyCaliabRn8209(&grn8209d_1,RN8209_CH_A);
					   showflag = 1;
				}
				else if( ( xEventBits & UART_EVENT_BIT_2 ) != 0 ){
					   showflag = 0;
					   Rn8209d::keyCaliabRn8209(&grn8209d_2,RN8209_CH_A);
					   showflag = 1;
				}
			  	else if( ( xEventBits & UART_EVENT_BIT_3 ) != 0 ){
					   showflag = 0;
					   Rn8209d::keyCaliabRn8209(&grn8209d_1,RN8209_CH_U);
					   showflag = 1;
				}
    }
}


void ScreenTask(void *pvParameters)
{
	   EventBits_t xEventBits;
     display.AllocateDataSpace();  
	   menuItemCtrl.setDisPlay(&display);
	   display.SetScreenFun((PTRFUN)MenuItemCtrl::loadingScreen);        //绑定页面渲染函数
	   
	  
    while(1)
    {
            
         HB_REPORT(HB_SCREEN);      /* N28 心跳：显示/菜单任务活着 ? */
         if(xKeyEventGroup != NULL){
			
														 
							 xEventBits = xEventGroupWaitBits(
									xKeyEventGroup,             // 事件组
									KEY_EVENT_UP | KEY_EVENT_DOWN | KEY_EVENT_ENTER | KEY_EVENT_ESC ,// 等待的按键事件位
									pdTRUE,                  // 退出时清除事件位
									pdFALSE,                 // 等待任一事件位（或逻辑）
									0 //portMAX_DELAY               
									);   
						
						
						 
						
							 if(( xEventBits & KEY_EVENT_UP ) != 0){
								display.dealWithKeyUP();
								 ShowScreenDelay = SHOW_DELAY;
							 }
							 if(( xEventBits & KEY_EVENT_DOWN ) != 0){
								display.dealWithKeyDown();
								  ShowScreenDelay = SHOW_DELAY;
							 }
							 if(( xEventBits & KEY_EVENT_ENTER ) != 0){
								display.dealWithKeyEnter();
								  ShowScreenDelay = SHOW_DELAY;
							 }
							 if(( xEventBits & KEY_EVENT_ESC ) != 0){
								display.dealWithKeyEsc();
								  ShowScreenDelay = SHOW_DELAY;
								  gAlarmManager.alarmIsTrigger = false;
							 }
			    
			 }
				   menuItemCtrl.screenSetDataProcess(NULL);        //检测当前页面所处位置		
				 
          display.HMI();                //数据显示与数据处理
				 
			  
#if OLED_LCD
			 
			   if(ShowScreenDelay == 0){
               oled.screenClear();   ;
				 }
#endif
				 
         
				 oled.reFreshGram();
                        
      vTaskDelay(80);                           /* 延时1000ticks */
    }
}


void CanTask(void *pvParameters)
{
     //EventBits_t xEventBits;
	   BaseType_t xResult;
	
	   CanData rbuf={0};
		 uint8_t canRutern=0;
		 
		 SendCmdData cmdData;
	   

		 

		 
	
		 
	  
    while(1)
    {
      
           

								HB_REPORT(HB_CAN);   /* N28 心跳：CAN 任务活着 ? */
								while(can0.receive_message(&rbuf)){
								 g_can_data_flag = 1;  // 标记收到 CAN 数据
								 pcanRuleln0->dealWithData(&rbuf);
								 pcanRuleln1->dealWithData(&rbuf);
								}
								
								
								
//								while(can1.receive_message(&rbuf)){
//								// pcanRuleln0->duleWithData(&rbuf);
//								 pcanRuleln1->dealWithData(&rbuf);
//								}
							
							
					
						 xResult = xQueueReceive(xCanCmdQueue, &cmdData, 0);
						     if (xResult == pdPASS) {
									   
									  pcanRuleln0->SendCmd(&cmdData);
									  pcanRuleln1->SendCmd(&cmdData);
								 }
						
								 
						   pcanRuleln0->pollingModuleCmd();
						   pcanRuleln1->pollingModuleCmd();
								 
								 
							 pcanRuleln0->moduleOnLineDetect();	 
					     pcanRuleln1->moduleOnLineDetect();

							 can0.poll_recovery();
							 can1.poll_recovery();
                        
             vTaskDelay(100);  
    }
}


int32_t testI = 250;


ChangeMode changmode = ChangeIdle;
void BattManagerTask(void *pvParameters)
{

	

	 while(1)
    {
			
		  HB_REPORT(HB_BATT);       /* N28 心跳：电池管理任务活着 ? */
		  gBatteryManager.UpdateBatCurrent(0,BaseBattI1);
			gBatteryManager.UpdateBatCurrent(1,BaseBattI2);
			gBatteryManager.UpdateBatCurrent(2,testI);
			gBatteryManager.UpdateBatCurrent(3,testI);
			gBatteryManager.CurLimitAndVolAdj();
			gBatteryManager.ChangeWorkMode(changmode);
			  vTaskDelay(999);  
		}

}


void RS485Task(void *pvParameters)
{
	  EventBits_t xEventBits;
	      while(1)
    { 

			
			    xEventBits = xEventGroupWaitBits(
            xUartEventGroup,             // 事件组
            ch_UART.rxEventBit, 
            pdTRUE,                  // 退出时清除事件位
            pdFALSE,                 // 等待任一事件位（或逻辑）
            portMAX_DELAY            // 无限等待
        );
			
		HB_REPORT(HB_RS485);   /* N28+ 心跳：RS485 任务每次唤醒报一次 ?
		                          （纯事件等待型 ? 阻塞期间由"阻塞≠卡死"规则跳过 ? 不会误报 ?）*/
		if(( xEventBits & ch_UART.rxEventBit ) != 0) 
		{
			g_rs485_data_flag = 1;  // 收到任何 RS485 数据（YDT1363/Modbus/升级）即表示链路正常
			UartOnRecvFrame(&ch_UART);
		}
			
			
			
			
			  
			 // vTaskDelay(500);
		}
}



uint32_t test_4G=0;


void RS485_4G_Task(void *pvParameters)
{
	
	
	  EventBits_t xEventBits;
	      while(1)
    { 

			
			 HB_REPORT(HB_RS485_4G);   /* N28 心跳：4G 任务活着 ? */
			 Net4GTask();
			
			
			 vTaskDelay(100);
		}
}




#define MONITOR_INTERVAL_MS     1000   // 每秒打印一次

/* N24：异常兜底的"健康清零"接口（定义于 gd32f4xx_it.cpp ?）
   ?? 必须放**文件作用域** —— ARMCC 不允许块作用域内的 extern "C" ?（error #335 ?）*/
extern "C" void fault_mark_healthy(void);
// 栈监控任务主函数
void vStackMonitor_Task(void *pvParameters)
{
    static uint32_t min_free_stack;

    while (1)
    {
//        printf("==================== 栈使用监控 ====================\r\n");

//        // 监控 RS485/4G 任务
//        if (Task8Task_Handler != NULL)
//        {
//            min_free_stack = uxTaskGetStackHighWaterMark(Task7Task_Handler);
//            printf("RS485任务  剩余最小栈: %-5lu 字 | 约 %-5lu 字节\r\n", 
//                   (unsigned long)min_free_stack,  (unsigned long)min_free_stack * 4);
//        }

//        // 监控网络任务（有就加）
//        if (Task1Task_Handler != NULL)
//        {
//            min_free_stack = uxTaskGetStackHighWaterMark(Task8Task_Handler);
//            printf("网络任务   剩余最小栈: %-5lu 字 | 约 %-5lu 字节\r\n", 
//                    (unsigned long)min_free_stack,  (unsigned long)min_free_stack * 4);
//        }

//        // 监控自身（可选）
//        min_free_stack = uxTaskGetStackHighWaterMark(NULL);
//        printf("监控任务   剩余最小栈: %-5lu 字 | 约 %-5lu 字节\r\n", 
//                    (unsigned long)min_free_stack,  (unsigned long)min_free_stack * 4);

//        printf("====================================================\r\n\r\n");

        // 延时
        vTaskDelay(pdMS_TO_TICKS(MONITOR_INTERVAL_MS));
    }
}









/* ============ CPU 空闲计数探针（configUSE_IDLE_HOOK = 1）============
   作用：量化"改轮询周期/加功能"对 CPU 占用的真实影响。
   用法：J-Link 连接后读 gCpuIdleCnt，间隔 1 秒读两次 -> 增量 Δ。
         · Δ 越大 = 越空闲；同一工况下 Δ 变小 = 新增占用变多。
         · 先测"LAN_TICK_MS = 20"的 Δ1，再测"= 5"的 Δ2：
           (Δ1-Δ2)/Δ1 即本次提速额外占用的 CPU 比例（预期 <1%）。
   开销：空闲循环每次多一条自增（约 1~2 周期），可忽略；无浮点、无临界区。 */
extern "C" {
volatile uint32_t gCpuIdleCnt = 0;      /* J-Link 变量名：gCpuIdleCnt */
}

extern "C" void vApplicationIdleHook(void)
{
    gCpuIdleCnt++;

    /* ============ N24：异常兜底的"健康清零" ============
       ? 放在**空闲钩子**里 ? **必然被执行** ?
          （?? 原先挂在 vStackMonitor_Task 里 ? —— 而它的 `xTaskCreate` 是**被注释掉**的 ?
             ? 钩子等于永不执行 ?，实测确认 ?）
       判据：系统连续运行满 30 s ? 认定"能正常跑起来" ? 清零"连续崩溃计数" ?
             ? 之后偶发崩溃仍是"闪灯 + 自动复位" ?（连续 4 次后熔断停机 ?）
       ?? 启动即崩（跑不到 30 s）? 永不清零 ? 计数累加 ? 4 次后停机保护 ?（正合设计 ?）
       ?? 只做一次（s_done 短路径）? 对空闲循环开销可忽略 ? */
    {
        static uint32_t s_done = 0;
        if ((s_done == 0u) && (xTaskGetTickCount() >= pdMS_TO_TICKS(30000))) {
            s_done = 1;
            fault_mark_healthy();          /* 声明于上方文件作用域 ? */
        }
    }
    /* ? N27：喂独立看门狗（FWDGT）?
       判据：本钩子能跑到 ? 说明所有任务都让出了 CPU ? 系统健康 ?
       反之：任一任务陷入硬死循环 / 死锁 / 长时间不让出 CPU ?
             ? 本钩子跑不到 ? 4 s 后看门狗复位 ?（复位会被 fault_check_boot_reset() 记账 ?）*/
    /* ? N28：改为【仅当喂狗任务未创建成功】时兜底 ?（正常由 WdgFeedTask 按心跳裁定 ?）
       —— 不再无条件喂狗：否则"任务卡死但 idle 仍能跑"会被喂狗掩盖 ? */
    if (g_wdgTaskOk == 0u) { fwdgt_counter_reload(); }
}

void vStackTCP_Task(void *pvParameters)
{
	 
    pSnmp->Init();
	
	  while(1){
        HB_REPORT(HB_LAN);      /* N28 心跳：网口/SNMP 任务活着 ? */
        // ==========================================
        // 【重点】直接调用 OnTick()，不要加任何连接判断！
        // OnTick 自己会处理：关闭、监听、连接、收数据、重连
        // ==========================================
		
       ptcp->OnTick(1363, NetOnRecvFrame);
			
			 pSnmp->OnTick(161);
			 
			
			 vTaskDelay(pdMS_TO_TICKS(LAN_TICK_MS));   /* 原 100ms，见 LAN_TICK_MS 定义 */
		}
}




void HardwareSetSysVoltage(uint32_t volSet)
{
	    pcanRuleln0->m_pModuleManage->setModuleVoltage = volSet;
	    pcanRuleln1->m_pModuleManage->setModuleVoltage = volSet;
}







extern usbh_host usb_host_msc;

void USB_Task(void *pvParameters)
{
    while(1)
    {
        HB_REPORT(HB_USB);          /* N28 心跳：USB 任务活着 ? */
        usbh_core_task(&usb_host_msc);
        vTaskDelay(2);
    }
}
