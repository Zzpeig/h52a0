#ifndef ALL_PARA_H
#define ALL_PARA_H

#include "gd32f4xx.h"


#define K_I1_A      1    //电流采样1A通首正增益系数
#define K_I1_NA     2    //电流采样1A通首负增益系数
#define K_I1_B      3    //电流采样1B通首正增益系数
#define K_I1_NB     4    //电流采样1B通首负增益系数  
#define ZERO_I1_A   5    //电流采样1A通首正零点
#define ZERO_I1_NA  6    //电流采样1A通首负零点
#define ZERO_I1_B   7    //电流采样1B通首正零点
#define ZERO_I1_NB  8    //电流采样1B通首负零点
#define K_U1        9    //电压采样增益系数
#define ZERO_U1     10   //电压采样增益系数



#define K_I2_A      11    //电流采样2A通首正增益系数
#define K_I2_NA     12    //电流采样2A通首负增益系数
#define K_I2_B      13    //电流采样2B通首正增益系数
#define K_I2_NB     14    //电流采样2B通首负增益系数  
#define ZERO_I2_A   15    //电流采样2A通首正零点
#define ZERO_I2_NA  16    //电流采样2A通首负零点
#define ZERO_I2_B   17    //电流采样2B通首正零点
#define ZERO_I2_NB  18    //电流采样2B通首负零点
#define K_U2        19    //电压采样增益系数
#define ZERO_U2     20    //电压采样增益系数


#define PB_EN_PARA     21    //铅酸电池设置使能参数
#define PB_SET_THD     22    //均充启动/退出电流系数(0.01C, 各占1字节: Byte3/Byte2)
#define PB_SET_DELAY   23    //铅酸电池设置延时值
#define PB_RATE_CAP    24    //电池1~4额定容量
#define PB_CUR_EN      25    //电池电流1~4通显
#define PB_CUR_RANGE   26    //电池分流器1~4设置
#define PB_FLOAT_EQUAL 27    //浮均充参数
#define PB_TEST_LOW    28    //测试电压最低下限电压



#define ALARM_PRIO_DEV_AC         29   //交流类告警优先级
#define ALARM_PRIO_DEV_DC         30   //直流类告警优先级   
#define ALARM_PRIO_DEV_BATTERY    31   //电池类告警优先级
#define ALARM_PRIO_DEV_MODULE     32   //模块类告警优先级
#define ALARM_PRIO_DEV_MONITOR    33   //监控类告警优先级
#define ALARM_PRIO_DEV_SWITCH     34   //开关类告警优先级



#define  AC_VOLT_THD  35     //交流电压阀值
#define  AC_FRQ_THD   36     //交流频率阀值
#define  TEMP_THD     37     //温度阀值
#define  HUMI_THD     38
#define  DC_VOLT_THD  39     //直流电压阀值
#define  ALARM_EN     40   //预留未注册(AlarmConfig.cpp:914/1054 读写均已注释；启用前须先在 FlashParaInit() 中 increatePara)
#define  DI_MODE_CONFIG     41
#define  DI_ALARM_TYPE1     42    //DI1/DI2/DI3/DI4
#define  DI_ALARM_TYPE2     43    //DI5/DI6/DI7/DI8
#define  DI_ALARM_TYPE3     44    //DI9/DI10(/DI11/D12 无效）

#define DO_DOWN_CH1_PARA1  45    //下电电压/恢复电压
#define DO_DOWN_CH1_PARA2  46    //电量/容量
#define DO_DOWN_CH1_PARA3  47    //免责使能/免责起点/免责时长
#define DO_DOWN_CH1_PARA4  48    //免责使能/免责起点/免责时长
#define DO_DOWN_CH1_PARA5  49    //免责使能/免责起点/免责时长
#define DO_DOWN_CH1_PARA6  50    //免责使能/免责起点/免责时长
#define DO_DOWN_CH1_PARA7  51    //工作模式/下电时长



#define DO_DOWN_CH2_PARA1  52    //下电电压/恢复电压
#define DO_DOWN_CH2_PARA2  53    //电量/容量
#define DO_DOWN_CH2_PARA3  54    //使能/使能/定时起点/定时时长
#define DO_DOWN_CH2_PARA4  55    //使能/使能/定时起点/定时时长
#define DO_DOWN_CH2_PARA5  56    //免责使能/免责起点/免责时长
#define DO_DOWN_CH2_PARA6  57    //免责使能/免责起点/免责时长
#define DO_DOWN_CH2_PARA7  58    //工作模式/下电时长




#define PASS_WORD_FLASH  59    // 用户密码(Flash持久化)

#define PARA_RUNMON_EN    60   // 运行监控使能位图 (uint32_t, 50位)
#define PARA_EVENTMON_EN  61   // 事件监控使能位图 (uint32_t, 20位)
#define PARA_RUNMON_INTERVAL_S  62   // 采样间隔（秒）

#define DO_BATT_DOWN_CH  63   // 电池下电对应DO路(0~4=第1~5路, 默认1=第2路)

#define NET_TCP_ENABLE   64   // TCP连接使能 (uint8_t)
#define NET_TCP_IP       65   // TCP IP地址 (4 bytes)
#define NET_TCP_PORT     66   // TCP端口号 (uint16_t)
#define NET_4G_MODEL   133  // 4G model (0=HZ, 1=ZY)

/* ── 合并 ID（2026-09-20）：一个 ID 内按位域/分字节装多个字段 ──
   硬约束：同一 ID 内"写入 type"必须统一，否则操作日志按 [ID][pos] 查名会串。
     pos 语义：type=1 → 0/1/2/3 = Byte3/Byte2/Byte1/Byte0
               type=2 → 0 = 高16位，非0 = 低16位
   休眠组（各自原独立 ID 已并入，释放 72 之后）：
     ID67 (2+2)   : 高16=休眠带载率(千分比)          | 低16=唤醒带载率(千分比)
     ID68 (2+2)   : 高16=轮换时间(分钟)              | 低16=放电异常唤醒时间(分钟)
     ID69 (1+1)   : Byte3=休眠使能(0/1)              | Byte2=最小保留模块数
   整流模块限流组：
     ID70 (2+2)   : 高16=A相限功率(0.1kW)            | 低16=B相限功率(0.1kW)
     ID71 (2+1+1) : 高16=C相限功率(0.1kW) | Byte1=模块负载率(1~150%) | Byte0=模块效率(1~100%)
   原独立宏已删除：SLEEP_ENABLE(67)/SLEEP_MIN_COUNT(68)/SLEEP_LOAD_RATIO(69)/
   WAKE_LOAD_RATIO(70)/SLEEP_ROTATE_TIME(71)/SLEEP_DISCHARGE_TIME(72)/
   MODULE_LOAD_FACTOR(73)/MODULE_EFFICIENCY(74)/MODULE_POWER_LIMIT_A(75)/
   MODULE_POWER_LIMIT_B(76)/MODULE_POWER_LIMIT_C(77) */
#define SLEEP_RATIO         67  // 2+2: 高16=休眠带载率 | 低16=唤醒带载率
#define SLEEP_TIME          68  // 2+2: 高16=轮换时间(分) | 低16=放电唤醒时间(分)
#define SLEEP_EN_MIN        69  // 1+1: Byte3=休眠使能 | Byte2=最小保留模块数
#define MODULE_POWER_AB     70  // 2+2: 高16=A相限功率 | 低16=B相限功率
#define MODULE_C_FAC_EFF    71  // 2+1+1: 高16=C相限功率 | Byte1=负载率 | Byte0=效率

// 错峰用电参数宏定义见 PeakShavingManager.h（独立 parafatPeak 命名空间，勿在此重复定义）

// 通道3~5 下电参数（79~99，真实参数，非日志专用）
#define DO_DOWN_CH3_PARA1  79    // 下电电压/恢复电压
#define DO_DOWN_CH3_PARA2  80    // 电量/容量
#define DO_DOWN_CH3_PARA3  81    // 定时期1
#define DO_DOWN_CH3_PARA4  82    // 定时期2
#define DO_DOWN_CH3_PARA5  83    // 免责期1
#define DO_DOWN_CH3_PARA6  84    // 免责期2
#define DO_DOWN_CH3_PARA7  85    // 工作模式/下电时长

#define DO_DOWN_CH4_PARA1  86    // 下电电压/恢复电压
#define DO_DOWN_CH4_PARA2  87    // 电量/容量
#define DO_DOWN_CH4_PARA3  88    // 定时期1
#define DO_DOWN_CH4_PARA4  89    // 定时期2
#define DO_DOWN_CH4_PARA5  90    // 免责期1
#define DO_DOWN_CH4_PARA6  91    // 免责期2
#define DO_DOWN_CH4_PARA7  92    // 工作模式/下电时长

#define DO_DOWN_CH5_PARA1  93    // 下电电压/恢复电压
#define DO_DOWN_CH5_PARA2  94    // 电量/容量
#define DO_DOWN_CH5_PARA3  95    // 定时期1
#define DO_DOWN_CH5_PARA4  96    // 定时期2
#define DO_DOWN_CH5_PARA5  97    // 免责期1
#define DO_DOWN_CH5_PARA6  98    // 免责期2
#define DO_DOWN_CH5_PARA7  99    // 工作模式/下电时长

// 干接点告警联动规则（每规则4字节: enable|node|index|doCh）
#define DRY_CONTACT_RULE0   100
#define DRY_CONTACT_RULE1   101
#define DRY_CONTACT_RULE2   102
#define DRY_CONTACT_RULE3   103
#define DRY_CONTACT_RULE4   104
#define DRY_CONTACT_RULE5   105
#define DRY_CONTACT_RULE6   106
#define DRY_CONTACT_RULE7   107
#define DRY_CONTACT_RULE8   108
#define DRY_CONTACT_RULE9   109
#define DRY_CONTACT_RULE10  110
#define DRY_CONTACT_RULE11  111
#define DRY_CONTACT_RULE12  112
#define DRY_CONTACT_RULE13  113
#define DRY_CONTACT_RULE14  114
#define DRY_CONTACT_RULE15  115
// 干接点常态电平（每路1字节: 0=常态低/触发高, 1=常态高/触发低）
#define DRY_CONTACT_LVL0    116
#define DRY_CONTACT_LVL1    117
#define DRY_CONTACT_LVL2    118
#define DRY_CONTACT_LVL3    119
#define DRY_CONTACT_LVL4    120

// RN8209 硬件DC offset偏置（2片 × 3通道，20bit有符号补码）
#define DC_OFFSET_1_A  121   // RN8209_1 通道A ADC偏置
#define DC_OFFSET_1_B  122   // RN8209_1 通道B ADC偏置
#define DC_OFFSET_1_U  123   // RN8209_1 通道U ADC偏置
#define DC_OFFSET_2_A  124   // RN8209_2 通道A ADC偏置
#define DC_OFFSET_2_B  125   // RN8209_2 通道B ADC偏置
#define DC_OFFSET_2_U  126   // RN8209_2 通道U ADC偏置

// RN8209 有效值Offset硬件补偿（IARMSOS/IBRMSOS，有符号16bit，断电持久化）
#define RMSOS_I1_A   127   // RN8209_1 通道A 有效值Offset (IARMSOS)
#define RMSOS_I1_B   128   // RN8209_1 通道B 有效值Offset (IBRMSOS)
#define RMSOS_I2_A   129   // RN8209_2 通道A 有效值Offset (IARMSOS)
#define RMSOS_I2_B   130   // RN8209_2 通道B 有效值Offset (IBRMSOS)

#define PB_SET_EQUAL_PERIOD 131   //周期均充周期值(0.1天精度,默认1800=180天)
#define PB_SET_AUTO_EQUAL_EN 132  //周期均充使能(0=禁用/1=使能,默认开启)

//厂家名称(20字节ASCII,5x4字节存储,默认"Mentech-power",供CID2=51H上报与系统信息页显示)
#define SYS_FACTORY_NAME0 134
#define SYS_FACTORY_NAME1 135
#define SYS_FACTORY_NAME2 136
#define SYS_FACTORY_NAME3 137
#define SYS_FACTORY_NAME4 138

// ==================== 本机网络 + SNMP 账户配置（139~149）====================
// 本机 W5500 网络参数（出厂默认值与 Drivers/BSP/NET/network.cpp 的 gIP/gGW/gMask 一致）
#define NET_LOCAL_IP     139   // 本机IP(4字节,按字节序存 {a,b,c,d} 对应 ip a.b.c.d，默认192.168.12.112)
#define NET_LOCAL_MASK   140   // 子网掩码(4字节,默认255.255.255.0)
#define NET_LOCAL_GW     141   // 默认网关(4字节,默认192.168.12.1)

// SNMP 4 个账户的 trap 上报目标 IP（每账户一个，取代原先 SnmpTask.cpp 里的编译期常量；
// 出厂默认值沿用原硬编码 115/116/117/118，与账户 admin/USER1/USER2/USER3 一一对应）
#define SNMP_TRAP_IP1    142   // admin 账户 trap 目标(默认192.168.12.115)
#define SNMP_TRAP_IP2    143   // USER1 账户 trap 目标(默认192.168.12.116)
#define SNMP_TRAP_IP3    144   // USER2 账户 trap 目标(默认192.168.12.117)
#define SNMP_TRAP_IP4    145   // USER3 账户 trap 目标(默认192.168.12.118)

// SNMP 4 个账户使能：合并为 1 个 ID（4×1B 打包，与 PB_EN_PARA 同惯例）
//   Byte3 = admin | Byte2 = USER1 | Byte1 = USER2 | Byte0 = USER3
//   每字节 0=禁用该账户（认证拒绝 + 该账户 trap 不上报）1=启用
//   单独改某账户：setPara(SNMP_USER_EN, 0/1, pos, 1)，pos = 0(admin)/1(USER1)/2(USER2)/3(USER3)
#define SNMP_USER_EN     146   // 默认 0x01010101（4 账户全启用）

// ==================== SNMP 账户密码（147~171，N15）====================
// 8 个密码（4 账户 × auth/priv）× 12 字符，按 4 字节/ID 切片。
//   ? 字节序与 SYS_FACTORY_NAME 一致：**高字节在前 = 字符顺序**
//      （见 InitAllFunAndPara.cpp 的 SysGetFactoryName(): out = v >> (24-b*8)）
//   每个密码占 3 个 ID：_A0/_P0 = 字符 0~3、_X1 = 字符 4~7、_X2 = 字符 8~11
//   ID 布局（便于用公式寻址：ID = SNMP_PW_BASE + 账户*6 + (priv?3:0) + 段号）
#define SNMP_PW_BASE     147   // 基址（公式用）
//   admin（idx 0）
#define SNMP_PW_ADM_A0   147   // "Admi"
#define SNMP_PW_ADM_A1   148   // "n@12"
#define SNMP_PW_ADM_A2   149   // "3456"
#define SNMP_PW_ADM_P0   150
#define SNMP_PW_ADM_P1   151
#define SNMP_PW_ADM_P2   152
//   USER1（idx 1）
#define SNMP_PW_U1_A0    153   // "User"
#define SNMP_PW_U1_A1    154   // "n@12"
#define SNMP_PW_U1_A2    155   // "3456"
#define SNMP_PW_U1_P0    156
#define SNMP_PW_U1_P1    157
#define SNMP_PW_U1_P2    158
//   USER2（idx 2）
#define SNMP_PW_U2_A0    159
#define SNMP_PW_U2_A1    160
#define SNMP_PW_U2_A2    161
#define SNMP_PW_U2_P0    162
#define SNMP_PW_U2_P1    163
#define SNMP_PW_U2_P2    164
//   USER3（idx 3）
#define SNMP_PW_U3_A0    165
#define SNMP_PW_U3_A1    166
#define SNMP_PW_U3_A2    167
#define SNMP_PW_U3_P0    168
#define SNMP_PW_U3_P1    169
#define SNMP_PW_U3_P2    170
//   "已改过默认密码"标志位图（8 位 = 4 账户 × (auth,priv)）：
//     bit7=admin.auth bit6=admin.priv bit5=USER1.auth ... bit0=USER3.priv（1=已改）
//   ? 为什么必须有它：否则无法区分"从没改过"与"改成了与默认相同的值"，
//      审计问"是否已改为非默认密码"时无法回答。
//   ?? 只增不改：旧设备升级后读不到这些 ID ? 沿用编译期默认密码 ? 行为与升级前完全一致。
#define SNMP_PW_CHANGED  171   // 默认 0x00000000（全部未改）

// ==================== SNMP v1/v2c 共存开关与团体字（172~179，N16）====================
// 团体字可变长度 1~12 字符，仍按 3 个 4 字节 ID 切片（大端：高字节在前 = 字符顺序，
// 与密码/厂家名一致）；'\0' 填充空闲字节。菜单输入复用 N15 的 12 位字符框架。
#define SNMP_V1V2C_EN   172   // 1 字节：1=开启 v1/v2c 共存 0=仅 v3（默认 0；开启即用，无默认团体字闸门）
#define SNMP_COMM_RO0   173   // 读团体字 段1（字符 0~3，默认 "publ"）
#define SNMP_COMM_RO1   174   // 读团体字 段2（字符 4~7，默认 "ic" + 填充）
#define SNMP_COMM_RO2   175   // 读团体字 段3（字符 8~11）
#define SNMP_COMM_RW0   176   // 写团体字 段1（默认 "priv"）
#define SNMP_COMM_RW1   177   // 写团体字 段2（默认 "ate" + 填充）
#define SNMP_COMM_RW2   178   // 写团体字 段3
// "已改过默认团体字"标志位图：bit1=写团体字已改 bit0=读团体字已改（1=已改）
//   用途：审计"是否仍为默认团体字 public/private"（2026-09-28 起不再作为开启闸门）。
#define SNMP_COMM_CHANGED 179 // 默认 0x00000000（都未改）

// 蜂鸣器使能（1字节: 0=禁止告警蜂鸣 1=允许告警蜂鸣，默认1）
#define BUZZER_ENABLE    180

#define PARA_END  (BUZZER_ENABLE+1) //参数最大边界(=181)

// 4 字节 IP 打包（小端序与 u8 ip[4]={a,b,c,d} 的内存布局一致，可直接 *(uint32_t*)ip 存取）
#define IP4(a,b,c,d) ((uint32_t)(a) | ((uint32_t)(b)<<8) | ((uint32_t)(c)<<16) | ((uint32_t)(d)<<24))

// 操作日志记录专用 ID 已改用"独立命名空间"方案，不再占用主参数 ID：
//   OPLOG_NS_SYS + SysOpLogId（见 Drivers/BSP/ParaLog/ParaLog.h 与 User/MenuItem/MenuItem.cpp）
// 原 PARA_OP_PEAK_IMPORT(78) / PARA_OP_PDU_IMPORT(80) 全工程无引用，已删除；
// 它们原先插在参数 ID 中段，其中 79/80 与 DO_DOWN_CH3_PARA1/PARA2 撞号。
// 注：主参数名表 paraSubNameTable 里 78/80 两行仍保留，用于兼容改动前写入的历史日志。
#endif
