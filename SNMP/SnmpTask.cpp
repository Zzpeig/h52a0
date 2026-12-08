#include <stdio.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"
#include "portmacro.h"
#include "semphr.h"
#include "SnmpTask.h"
#include "./BSP/BACKUP_SRAM/backupsram.h"   /* engineBoots 掉电保持（SNMP v3） */
#include "./BSP/PARAFAT/Cparafat.h"          /* 参数持久化：SNMP 账户/trap 目标（ID 139~149） */
#include "allpara.h"                         /* NET_LOCAL_* / SNMP_TRAP_IP1..4 / SNMP_USER_EN1..4 / SNMP_PW_* */
/* 收口：SNMP 任务不再依赖 w5500.h/socket.h，固定使用的 socket 索引在此本地定义（原值 6，见 socket.h） */
#ifndef SOCK_SNMP_V3
#define SOCK_SNMP_V3 6
#endif
/* 2026-09-29 P0 解耦：SnmpTask.h 不再包含 InitAllFunAndPara.h（打断 User?SNMP 头级循环），
   本文件用到的 AlarmToString 改为就地原型（定义于 User/InitAllFunAndPara.cpp） */
int AlarmToString(Alarm *alarm, char *buf, int buf_len);

/* ==================== N15：账户密码（12 字符固定）====================
   密码固定 12 个字符（>= RFC 3414 要求的 8 ?），按 4 字节/ID 切片存主参数域
   （ID 147~171，见 allpara.h）。字节序与 SYS_FACTORY_NAME 一致：**高字节在前 = 字符顺序** ?。
   Ku 派生用库自带的 snmp_init_keys()（它按 auth_pass/priv_pass 重算 users[].auth_key/priv_key ?）。 */
#define SNMP_PWD_LEN   12U                  /* 固定长度：与"末位 Enter = 确认"的输入规则配套 ? */

/* ?? snmp_crypto.c 是 C 文件（C 链接），而本文件是 C++ ? 必须用 extern "C" 声明，
   否则会被 C++ 名字修饰 ? 链接期 Undefined symbol snmp_init_keys() (L6218E) ?
   （snmp_crypto.h 里也没有 extern "C" 包裹，直接 include 同样会踩坑 ?） */
extern "C" void snmp_init_keys(void);       /* 按 auth_pass/priv_pass 重派生 users[].auth_key/priv_key */

/* 校验 12 字符密码：只允许 ASCII 可见字符（0x21~0x7E）且必须 NUL 结尾。
   ?? 拒收非 ASCII：菜单是全角/中文环境，若混入全角字符，NMS 侧按半角配置必然对不上 ? */
static uint8_t SnmpPwdIsValid(const char *p)
{
    if (p == NULL) return 0;
    for (uint8_t i = 0; i < SNMP_PWD_LEN; i++) {
        uint8_t c = (uint8_t)p[i];
        if (c < 0x21U || c > 0x7EU) return 0;
    }
    return (p[SNMP_PWD_LEN] == '\0') ? 1U : 0U;
}

/* ==================== N16：v1/v2c 团体字（12 字节定长存储，可变长度 1~12）==================== */
#define SNMP_COMM_LEN 12U    /* 存储长度：3 段 × 4 字节；实际字符 1~12，'\0' 填充 */

/* 校验 12 字节团体字：与 N15 密码同一字符集口径（ASCII 可见 0x21~0x7E），
   另外排除 '*'（菜单空位/屏蔽符，不可作为团体字内容）。
   可变长度 1~12：首个 '\0' 之后必须全 0；至少 1 个字符。
   拒收非 ASCII：NMS 侧按半角配置，混入全角必然对不上。 */
static uint8_t SnmpCommIsValid(const char *p)
{
    if (p == NULL) return 0;
    uint8_t n = 0;
    for (uint8_t i = 0; i < SNMP_COMM_LEN; i++) {
        uint8_t c = (uint8_t)p[i];
        if (c == 0U) {                                  /* 首个 NUL 之后必须全 0 */
            for (uint8_t j = i; j < SNMP_COMM_LEN; j++)
                if (p[j] != 0) return 0;
            break;
        }
        if (c < 0x21U || c > 0x7EU || c == '*') return 0;
        n++;
    }
    return (n > 0) ? 1U : 0U;
}




SNMP gSnmp;
SNMP *pSnmp = &gSnmp;

//#define TEST_TRAP 1
extern "C"
{
#include "./core/snmp.h"
#include "./core/snmp_decode.h"
#include "./core/snmp_trap_simple.h"
#include "./network/network_interface.h"
#include "./mib/rfc_1066.h"
}
#include "snmp_port.h"   /* 移植端口层契约：声明所有工程必须提供的符号（见 snmp_port.h） */


/* B 方案（收敛到企业号 .0.N 子树）：告警/心跳通知 OID 改为 1.3.6.1.4.1.61739.0.N，
   与 SNMPv1 PDU 的 specific-trap 字段对齐（snmp_encode.c 按 trap OID 末段推导 specific-trap）。
     1.3.6.1.4.1.61739.0.3  -> alarmTrap   （通知 OID，即 snmpTrapOID.0 的值，N=3）
     1.3.6.1.4.1.61739.10.4 -> alarmText   （通知中唯一 varbind 的 OID，OCTET STRING，仍留在 psModule10.4）
   与 MIB 的 psTraps 3 / psModule10 4 对应。 */
#define ALARM_TRAP_OID 1, 3, 6, 1, 4, 1, 61739, 0, 3
#define ALARM_TEXT_OID 1, 3, 6, 1, 4, 1, 61739, 10, 4

/* 标准 trap 前缀 snmpTraps = 1.3.6.1.6.3.1.1.5，linkDown = .5.3，linkUp = .5.4 */
#define LINK_TRAP_OID 1, 3, 6, 1, 6, 3, 1, 1, 5

/* N11：心跳 trap。收敛到企业号 .0 子树（N=5）：1.3.6.1.4.1.61739.0.5 */
#define HEARTBEAT_TRAP_OID 1, 3, 6, 1, 4, 1, 61739, 0, 5

/* N11：心跳周期（毫秒）。为什么需要心跳：以前 NMS 无法区分
   "设备死机"与"设备正常但无告警"。有了周期心跳，NMS 只要"超过 2~3 个周期
   没收到心跳"即可判定设备失联。
   60s 的取舍：远小于大多数 NMS 的失联判定窗口，又不产生可观流量
   （每目标 1440 帧/天，单帧约 100 字节）。 */
#define SNMP_HEARTBEAT_PERIOD_MS 60000UL

/* 上一次发出心跳的 tick（用 tick 差值控周期 ? 与任务循环速率无关） */
static TickType_t s_heartbeat_last_tick = 0;

/* 前向声明：ProcessTrapQueue() 定义在文件前部，而 send_link_trap() 在文件后部 */
static int send_link_trap(int link_up, int version, void *auth);

/* 备份 SRAM 槽位分配：0/1/2 = 升级标志，3 = 文件长度，4 = SNMP engineBoots */
#define SNMP_BOOTS_IDX  4

uint8_t snmp_data[SNMPV3_BUF_MAX]; 
TaskHandle_t xSNMPReceiveHandle;
TaskHandle_t xSNMPProcessHandle;

QueueHandle_t xSNMPQueue = NULL;

_snmp_params snmp_parameters = {
    1,                                                                        // enabled
    0,                                                                        // OLD1
    1,                                                                        // use_v3
    1,                                                                        // enable_v1v2c（编译期兜底；实际上电由 SNMP_V1V2C_EN(172) 持久化值覆盖，默认 0=仅 v3）
    "public",                                                                 // read_community
    "private",                                                                // write_community
    /* engine_id（N26：改为「每台唯一」）—— 新式格式（RFC 3411 §5 item 3）：
       [0..3] = 0x80（首比特 1）+ 31 位企业号 61739（0x00F12B）；
       [4]    = format = 3（MAC 地址，6 字节）；
       [5..10]= MAC ? 共 11 字节（SIZE(5..32) ?）
       ?? 这里 MAC 先填占位全 0，运行期由 snmp_build_engine_id() 用 W5500 真实 MAC 覆盖；
          覆盖必然发生在"能收到 v3 报文"之前（收报文要求 W5500 就绪）? 安全。 */
    {0x80, 0x00, 0xF1, 0x2B, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, // engine_id
    11, // engine_id_len（4 + 1 + 6 = 11）
    0,  // boots
    1,  // traps_enabled（全局 trap 总开关：影响所有目标、所有 trap 类型）
    1,  // authen_traps_enabled（11.30 snmpEnableAuthenTraps：只管"认证失败 trap"，见 RFC 3418）
    // {192, 168, 12, 112}, // trap_ip
    0, // current_user_index
    {  // trap_targets —— 每个账户一个固定 NMS（trap 固定指向）
       // 设计：4 个账户各占一个目标槽，IP 各不相同 => 一条告警会为每个账户各发一条 trap，
       //       每条用该账户自己的 auth/priv 密钥认证+加密，NMS 侧必须用对应账户密码才能解密。
       // ? 绝不能让多个目标指向同一个 IP:port —— 那会把同一条告警重复发 N 份，
       //   而且 11.29 snmpOutTraps 会 +N（历史上就是这么出现"+3"的）。
       // ? 目前这些 IP 仍是编译期常量，没有菜单/Flash 改写路径（现场更换 NMS 需重新编译烧录）。
     {// 目标1 = admin 的 NMS（读写账户）
         {192, 168, 12, 115}, // target_ip
         162,                 // target_port
         1,                   // enabled = 1
         0                    // user_index = 0 -> admin
     },
     {// 目标2 = USER1 的 NMS（只读账户）
         {192, 168, 12, 116}, // target_ip
         162,                 // target_port
         1,                   // enabled = 1
         1                    // user_index = 1 -> USER1
     },
     {// 目标3 = USER2 的 NMS（只读账户）
         {192, 168, 12, 117}, // target_ip
         162,                 // target_port
         1,                   // enabled = 1
         2                    // user_index = 2 -> USER2
     },
     {// 目标4 = USER3 的 NMS（只读账户）
         {192, 168, 12, 118}, // target_ip
         162,                 // target_port
         1,                   // enabled = 1
         3                    // user_index = 3 -> USER3
     },
     {// 目标5（保留占位，不启用；留作第 5 个接收端预留）
         {192, 168, 12, 115}, // target_ip
         162,                 // target_port
         0,                   // enabled = 0：不发送
         0                    // user_index
     }},
    { // users  —— P1：固定 4 个账号，全部 AUTH_SHA + PRIV_AES
      // 用户名固定；auth_key/priv_key 只是"非零占位"——启动时 snmp_init_keys()
      // 会用 auth_pass/priv_pass 重新派生，所以这两个数组内容不参与实际认证。
     {// [0] admin：管理员 —— 读 + 写 + 收 trap
      // ? 密码目前是编译期常量：全工程没有任何菜单/Flash 写入 auth_pass / priv_pass 的路径
      //   （原先注释写"密码后续可由菜单修改并持久化"，与实现不符，已更正）。
      //   现场改密码 = 改这里的字符串 + 重新编译烧录。
      "admin",           // username（固定）
      "Admin@123456",    // auth_pass（出厂默认，12 字符，满足 RFC 3414 的 >=8）
      "Admin@123456",    // priv_pass
      AUTH_SHA,          // auth_type
      PRIV_AES,          // priv_type
      {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
       0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10}, // auth_key（占位，启动时重派生）
      {0x10, 0x0F, 0x0E, 0x0D, 0x0C, 0x0B, 0x0A, 0x09,
       0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01}, // priv_key（占位）
      USER_LEVEL_READ_WRITE, 1},   // enabled=1（由 SNMP_USER_EN1 持久化）
     {// [1] USER1：客户监控 —— 只读 + 收 trap；密码为固定默认值，不允许修改
      "USER1",           // username（固定）
      "User@123456",     // auth_pass（与 USER2/USER3 相同的固定默认值）
      "User@123456",     // priv_pass
      AUTH_SHA,          // auth_type
      PRIV_AES,          // priv_type
      {0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18,
       0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20}, // auth_key（占位）
      {0x20, 0x1F, 0x1E, 0x1D, 0x1C, 0x1B, 0x1A, 0x19,
       0x18, 0x17, 0x16, 0x15, 0x14, 0x13, 0x12, 0x11}, // priv_key（占位）
      USER_LEVEL_READ, 1},    // enabled=1（由 SNMP_USER_EN2/3/4 持久化）
     {// [2] USER2：客户监控 —— 只读 + 收 trap；密码固定不可改
      "USER2",           // username（固定）
      "User@123456",     // auth_pass
      "User@123456",     // priv_pass
      AUTH_SHA,          // auth_type
      PRIV_AES,          // priv_type
      {0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18,
       0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20}, // auth_key（占位）
      {0x20, 0x1F, 0x1E, 0x1D, 0x1C, 0x1B, 0x1A, 0x19,
       0x18, 0x17, 0x16, 0x15, 0x14, 0x13, 0x12, 0x11}, // priv_key（占位）
      USER_LEVEL_READ, 1},    // enabled=1（由 SNMP_USER_EN2/3/4 持久化）
     {// [3] USER3：客户监控 —— 只读 + 收 trap；密码固定不可改
      "USER3",           // username（固定）
      "User@123456",     // auth_pass
      "User@123456",     // priv_pass
      AUTH_SHA,          // auth_type
      PRIV_AES,          // priv_type
      {0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18,
       0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20}, // auth_key（占位）
      {0x20, 0x1F, 0x1E, 0x1D, 0x1C, 0x1B, 0x1A, 0x19,
       0x18, 0x17, 0x16, 0x15, 0x14, 0x13, 0x12, 0x11}, // priv_key（占位）
      USER_LEVEL_READ, 1},    // enabled=1（由 SNMP_USER_EN2/3/4 持久化）
    }};

	// 全局缓冲区：仅SNMP_Process_Task使用，命名加前缀标识归属
_trap_varbinding g_snmp_trap_bindings[1] = {0};  // 存储6个变量绑定


/* ==================== 本机网络/SNMP 账户参数加载（ID 139~149）====================
   由 InitAllFunAndPara.cpp 的参数加载段调用（在 SNMP::Init() 之前），
   把 Flash 中的持久化值应用到 snmp_parameters：
     SNMP_TRAP_IP1..4 -> trap_targets[0..3].target_ip（每账户一个 NMS）
     SNMP_USER_EN1..4 -> users[0..3].enabled，并同步到 trap_targets[i].enabled
                        （账户禁用 = 既不接受该账户认证，也不向其上报 trap）
   参数不存在时保留 SnmpTask.cpp 里的编译期默认值（115/116/117/118、全使能），
   因此旧设备首次升级后行为与升级前完全一致。 */
void SnmpNetLoadFromParam(void)
{
    static const uint16_t trap_ip_id[4] = { SNMP_TRAP_IP1, SNMP_TRAP_IP2, SNMP_TRAP_IP3, SNMP_TRAP_IP4 };
    uint32_t val;
    uint32_t en_all = 0x01010101u;   // 4 账户使能打包：Byte3=admin ... Byte0=USER3

    if (parafat.getPara(SNMP_USER_EN, &en_all) != GET_PARA_OK)
    {
        en_all = 0x01010101u;        // 参数缺失（旧设备首次升级）→ 保持全启用
    }

    for (uint8_t i = 0; i < 4; i++)
    {
        /* IP4(a,b,c,d) 打包为 a | b<<8 | c<<16 | d<<24，拆包后 ip[0]=a ... ip[3]=d */
        if (parafat.getPara(trap_ip_id[i], &val) == GET_PARA_OK)
        {
            snmp_parameters.trap_targets[i].target_ip[0] = (unsigned char)( val        & 0xFF);
            snmp_parameters.trap_targets[i].target_ip[1] = (unsigned char)((val >>  8) & 0xFF);
            snmp_parameters.trap_targets[i].target_ip[2] = (unsigned char)((val >> 16) & 0xFF);
            snmp_parameters.trap_targets[i].target_ip[3] = (unsigned char)((val >> 24) & 0xFF);
        }

        /* 使能字节：索引 0 对应 Byte3(admin)、索引 3 对应 Byte0(USER3) */
        uint8_t en = (uint8_t)((en_all >> ((3 - i) * 8)) & 0xFF);
        snmp_parameters.users[i].enabled        = (en != 0) ? 1 : 0;
        // 账户使能与 trap 目标使能保持一致（一一对应）
        snmp_parameters.trap_targets[i].enabled = snmp_parameters.users[i].enabled;
    }

    /* 第 5 个目标是历史保留占位（enabled=0，不发送），此处不动。 */

    /* ==================== N15：账户密码（ID 147~171）====================
       把 24 个 4 字节段拼回 8 个 12 字符密码（**大端：高字节在前 = 字符顺序** ?），
       写进 users[].auth_pass / priv_pass，然后整体重派生 Ku ? **立即生效、无需重启** ?。
       ?? 参数缺失（旧设备首次升级）或内容非法 ? 该账户**保持编译期默认密码** ? 行为与升级前一致 ?。 */
    {
        static const uint16_t pw_id[4][2][3] = {
            { { SNMP_PW_ADM_A0, SNMP_PW_ADM_A1, SNMP_PW_ADM_A2 },
              { SNMP_PW_ADM_P0, SNMP_PW_ADM_P1, SNMP_PW_ADM_P2 } },
            { { SNMP_PW_U1_A0,  SNMP_PW_U1_A1,  SNMP_PW_U1_A2  },
              { SNMP_PW_U1_P0,  SNMP_PW_U1_P1,  SNMP_PW_U1_P2  } },
            { { SNMP_PW_U2_A0,  SNMP_PW_U2_A1,  SNMP_PW_U2_A2  },
              { SNMP_PW_U2_P0,  SNMP_PW_U2_P1,  SNMP_PW_U2_P2  } },
            { { SNMP_PW_U3_A0,  SNMP_PW_U3_A1,  SNMP_PW_U3_A2  },
              { SNMP_PW_U3_P0,  SNMP_PW_U3_P1,  SNMP_PW_U3_P2  } },
        };
        uint8_t any_loaded = 0;

        for (uint8_t acct = 0; acct < 4; acct++) {
            for (uint8_t kind = 0; kind < 2; kind++) {          /* 0=auth 1=priv */
                char buf[SNMP_PWD_LEN + 1];
                uint8_t ok = 1;

                for (uint8_t seg = 0; seg < 3; seg++) {
                    uint32_t v = 0;
                    if (parafat.getPara(pw_id[acct][kind][seg], &v) != GET_PARA_OK) { ok = 0; break; }
                    for (uint8_t b = 0; b < 4; b++) {
                        buf[seg * 4 + b] = (char)((v >> (24 - b * 8)) & 0xFF);  /* 大端 ? */
                    }
                }
                if (!ok) continue;                              /* 读不到 ? 保持默认 ? */
                buf[SNMP_PWD_LEN] = '\0';
                if (!SnmpPwdIsValid(buf)) continue;             /* 非法 ? 保持默认 ?（防把账户写坏） */

                char *dst = (kind == 0) ? snmp_parameters.users[acct].auth_pass
                                        : snmp_parameters.users[acct].priv_pass;
                memset(dst, 0, MAX_PASSWORD_LEN);               /* 先清满 20 字节，避免残留 ? */
                memcpy(dst, buf, SNMP_PWD_LEN + 1);
                any_loaded = 1;
            }
        }

        if (any_loaded) {
            snmp_init_keys();       /* 按新密码重派生全部 Ku ? 改完立即生效 ?（无需重启） */
        }
    }

    /* ==================== N16：v1/v2c 共存开关 + 团体字（ID 172~178）====================
       团体字：3 段拼 12 字节（大端字符序，'\0' 填充）→ read/write_community。
       非法（含非可打印 ASCII / '*' / 全空）→ 保持编译期默认（public/private）→
       行为与升级前完全一致（ID 只增不改，旧设备读不到 = 走默认）。
       共存开关：读 SNMP_V1V2C_EN（默认 0 = 仅 v3，覆盖编译期的测试值）。 */
    {
        static const uint16_t comm_id[2][3] = {
            { SNMP_COMM_RO0, SNMP_COMM_RO1, SNMP_COMM_RO2 },   /* 0 = 读团体字 */
            { SNMP_COMM_RW0, SNMP_COMM_RW1, SNMP_COMM_RW2 },   /* 1 = 写团体字 */
        };
        for (uint8_t kind = 0; kind < 2; kind++) {
            char buf[SNMP_COMM_LEN + 1];
            uint8_t ok = 1;

            for (uint8_t seg = 0; seg < 3; seg++) {
                uint32_t v = 0;
                if (parafat.getPara(comm_id[kind][seg], &v) != GET_PARA_OK) { ok = 0; break; }
                for (uint8_t b = 0; b < 4; b++) {
                    buf[seg * 4 + b] = (char)((v >> (24 - b * 8)) & 0xFF);
                }
            }
            if (!ok) continue;                              /* 读不到 → 保持默认 */
            buf[SNMP_COMM_LEN] = '\0';
            if (!SnmpCommIsValid(buf)) continue;            /* 非法 → 保持默认（防写坏通道） */

            char *dst = (kind == 0) ? snmp_parameters.read_community
                                    : snmp_parameters.write_community;
            memset(dst, 0, MAX_COMMUNITY_NAME);             /* 先清满，避免残留 */
            memcpy(dst, buf, SNMP_COMM_LEN);
        }

        uint32_t v1v2c = 0;
        if (parafat.getPara(SNMP_V1V2C_EN, &v1v2c) == GET_PARA_OK) {
            snmp_parameters.enable_v1v2c = (v1v2c != 0) ? 1 : 0;
        }
    }
}


/* ==================== 账户配置读写接口（供设置菜单使用）====================
   菜单层不直接引用 _snmp_params 结构，改走这两个函数，保持模块边界清晰。
   idx: 0..3 对应 admin / USER1 / USER2 / USER3（越界直接返回，不做任何修改）。 */
extern "C" void SnmpGetAcctConfig(uint8_t idx, uint8_t *ip4, uint8_t *en)
{
    if (idx >= MAX_SNMPV3_USERS) return;

    if (ip4 != NULL) {
        for (uint8_t i = 0; i < 4; i++) {
            ip4[i] = snmp_parameters.trap_targets[idx].target_ip[i];
        }
    }
    if (en != NULL) {
        *en = snmp_parameters.users[idx].enabled;
    }
}

extern "C" void SnmpSetAcctConfig(uint8_t idx, const uint8_t *ip4, uint8_t en)
{
    if (idx >= MAX_SNMPV3_USERS) return;

    if (ip4 != NULL) {
        for (uint8_t i = 0; i < 4; i++) {
            snmp_parameters.trap_targets[idx].target_ip[i] = ip4[i];
        }
    }

    /* 账户使能与 trap 目标使能保持一致：禁用账户 => 既不能认证，也不上报 trap */
    snmp_parameters.users[idx].enabled            = (en != 0) ? 1 : 0;
    snmp_parameters.trap_targets[idx].enabled     = snmp_parameters.users[idx].enabled;

    /* 4 个账户使能合并存在 SNMP_USER_EN 的 4 个字节里，且索引与 position 一一对应：
         idx 0 -> pos 0 -> Byte3 = admin
         idx 1 -> pos 1 -> Byte2 = USER1
         idx 2 -> pos 2 -> Byte1 = USER2
         idx 3 -> pos 3 -> Byte0 = USER3
       只写目标字节，不影响其他账户（无需读-改-写）。 */
    parafat.setPara(SNMP_USER_EN, (uint32_t)snmp_parameters.users[idx].enabled, (uint8_t)idx, 1);
}

/* ==================== 账户密码读写接口（供设置菜单使用，N15）====================
   ?? **必须成对提交**：一次同时写 auth 与 priv —— 只改其中一个会让该账户**立即不可用** ?
      （NMS 侧改了认证密码却没改加密密码 ? 认证通过但解密失败 ? 报文被丢弃）。
   入参必须是 12 个 **ASCII 可见字符**；返回值 0=成功，<0=失败。 */
extern "C" void SnmpGetAcctPwd(uint8_t acct, uint8_t isPriv, uint8_t *out13)
{
    if (acct >= MAX_SNMPV3_USERS || out13 == NULL) return;

    const char *src = (isPriv != 0) ? snmp_parameters.users[acct].priv_pass
                                    : snmp_parameters.users[acct].auth_pass;
    memcpy(out13, src, SNMP_PWD_LEN);
    out13[SNMP_PWD_LEN] = '\0';
}

/* 该账户是否"已改过默认密码"（bit7=admin.auth ... bit0=USER3.priv）。
   供菜单显示状态，回答审计问题"是否已改为非默认密码" ? */
extern "C" uint8_t SnmpGetAcctPwdChanged(uint8_t acct)
{
    uint32_t chg = 0;
    if (acct >= MAX_SNMPV3_USERS) return 0;
    if (parafat.getPara(SNMP_PW_CHANGED, &chg) != GET_PARA_OK) return 0;
    return (uint8_t)((chg >> (6 - acct * 2)) & 0x03U);   /* 返回 2 位：bit1=auth 已改, bit0=priv 已改 */
}

extern "C" int SnmpSetAcctPwd(uint8_t acct, const uint8_t *auth12, const uint8_t *priv12)
{
    static const uint16_t pw_id[4][2][3] = {
        { { SNMP_PW_ADM_A0, SNMP_PW_ADM_A1, SNMP_PW_ADM_A2 },
          { SNMP_PW_ADM_P0, SNMP_PW_ADM_P1, SNMP_PW_ADM_P2 } },
        { { SNMP_PW_U1_A0,  SNMP_PW_U1_A1,  SNMP_PW_U1_A2  },
          { SNMP_PW_U1_P0,  SNMP_PW_U1_P1,  SNMP_PW_U1_P2  } },
        { { SNMP_PW_U2_A0,  SNMP_PW_U2_A1,  SNMP_PW_U2_A2  },
          { SNMP_PW_U2_P0,  SNMP_PW_U2_P1,  SNMP_PW_U2_P2  } },
        { { SNMP_PW_U3_A0,  SNMP_PW_U3_A1,  SNMP_PW_U3_A2  },
          { SNMP_PW_U3_P0,  SNMP_PW_U3_P1,  SNMP_PW_U3_P2  } },
    };
    uint32_t chg_word = 0;

    if (acct >= MAX_SNMPV3_USERS) return -1;
    if (!SnmpPwdIsValid((const char *)auth12)) return -2;
    if (!SnmpPwdIsValid((const char *)priv12)) return -2;

    /* 1) 落盘：2 个密码 × 3 段 ? 6 个参数（大端打包 ?） */
    for (uint8_t kind = 0; kind < 2; kind++) {
        const uint8_t *p = (kind == 0) ? auth12 : priv12;
        for (uint8_t seg = 0; seg < 3; seg++) {
            uint32_t v = ((uint32_t)p[seg * 4 + 0] << 24)
                       | ((uint32_t)p[seg * 4 + 1] << 16)
                       | ((uint32_t)p[seg * 4 + 2] <<  8)
                       |  (uint32_t)p[seg * 4 + 3];
            if (parafat.setPara(pw_id[acct][kind][seg], v, 0, 4) != SET_PARA_OK) return -3;
        }
    }

    /* 2) 置"已改过默认密码"的 2 个位（该账户 auth+priv）：bit(7-2a) 与 bit(6-2a) */
    if (parafat.getPara(SNMP_PW_CHANGED, &chg_word) != GET_PARA_OK) chg_word = 0;
    chg_word |= (uint32_t)(0x03U << (6 - acct * 2));
    parafat.setPara(SNMP_PW_CHANGED, chg_word, 0, 4);

    /* 3) 写 RAM + 重派生 Ku ? **立即生效**（无需重启 ?；改密码后 NMS 需同步改凭证 ?） */
    memset(snmp_parameters.users[acct].auth_pass, 0, MAX_PASSWORD_LEN);
    memcpy(snmp_parameters.users[acct].auth_pass, auth12, SNMP_PWD_LEN + 1);
    memset(snmp_parameters.users[acct].priv_pass, 0, MAX_PASSWORD_LEN);
    memcpy(snmp_parameters.users[acct].priv_pass, priv12, SNMP_PWD_LEN + 1);
    snmp_init_keys();

    return 0;
}

/* ==================== N16：v1/v2c 共存开关 + 团体字（菜单接口，C 链接）====================
   菜单层（MenuActive.cpp）只走这几个函数，不直接引用 _snmp_params。
   生效链路：落盘 parafat → 写 RAM → 即时生效（v1/v2c 报文校验与 trap 团体字
   都每次比对 RAM，无需重启）。 */

/* 读当前配置。ro13/rw13 至少 SNMP_COMM_LEN+1 字节（12 字符 + NUL），可传 NULL 不取；
   en：1=v1/v2c 共存已开启。 */
extern "C" void SnmpGetCommConfig(char *ro13, char *rw13, uint8_t *en)
{
    if (ro13 != NULL) {
        memcpy(ro13, snmp_parameters.read_community, SNMP_COMM_LEN);
        ro13[SNMP_COMM_LEN] = '\0';
    }
    if (rw13 != NULL) {
        memcpy(rw13, snmp_parameters.write_community, SNMP_COMM_LEN);
        rw13[SNMP_COMM_LEN] = '\0';
    }
    if (en != NULL) {
        *en = (snmp_parameters.enable_v1v2c != 0) ? 1u : 0u;
    }
}

/* 读"已改过默认团体字"位图（供菜单/审计提示）：bit0=读已改 bit1=写已改 */
extern "C" uint8_t SnmpGetCommChanged(void)
{
    uint32_t chg = 0;
    if (parafat.getPara(SNMP_COMM_CHANGED, &chg) != GET_PARA_OK) return 0;
    return (uint8_t)(chg & 0x03U);
}

/* 写单个团体字。isWrite：0=读团体字 1=写团体字；comm12 为 12 字符（未满用 '\0' 占位，
   菜单侧传 12 位缓冲，由本函数负责校验/剔除空位后的语义——这里约定菜单已保证
   连续前缀无空位，'*' 会被判非法拒收）。
   返回 0 成功；-1 参数错；-2 内容非法；-3 与另一团体字相同（读写混叠，禁止）；
   -4 落盘失败（RAM 不改动，保持原值）。 */
extern "C" int SnmpSetCommField(uint8_t isWrite, const char *comm12)
{
    static const uint16_t comm_id[2][3] = {
        { SNMP_COMM_RO0, SNMP_COMM_RO1, SNMP_COMM_RO2 },
        { SNMP_COMM_RW0, SNMP_COMM_RW1, SNMP_COMM_RW2 },
    };
    char buf[SNMP_COMM_LEN + 1];
    uint8_t kind = (isWrite != 0) ? 1u : 0u;

    if (comm12 == NULL) return -1;
    memcpy(buf, comm12, SNMP_COMM_LEN);
    buf[SNMP_COMM_LEN] = '\0';
    if (!SnmpCommIsValid(buf)) return -2;

    /* 读/写团体字不允许相同：VACM 规范名映射读优先，相同会让 SET 的写权限被 roGroup 吃掉 */
    {
        const char *other = (kind != 0) ? snmp_parameters.read_community
                                        : snmp_parameters.write_community;
        if (strncmp(buf, other, SNMP_COMM_LEN) == 0) return -3;
    }

    /* 1) 落盘 3 段（大端字符序，'\0' 填充） */
    for (uint8_t seg = 0; seg < 3; seg++) {
        uint32_t v = 0;
        for (uint8_t b = 0; b < 4; b++) {
            v |= (uint32_t)(uint8_t)buf[seg * 4 + b] << (24 - b * 8);
        }
        if (parafat.setPara(comm_id[kind][seg], v, 0, 4) != SET_PARA_OK) return -4;
    }

    /* 2) 置"已改默认"位（bit0=读 bit1=写）——审计 + 共存开启闸门用 */
    {
        uint32_t chg = 0;
        if (parafat.getPara(SNMP_COMM_CHANGED, &chg) != GET_PARA_OK) chg = 0;
        chg |= (uint32_t)0x01U << kind;
        parafat.setPara(SNMP_COMM_CHANGED, chg, 0, 4);
    }

    /* 3) 写 RAM → 即时生效 */
    {
        char *dst = (kind != 0) ? snmp_parameters.write_community
                                : snmp_parameters.read_community;
        memset(dst, 0, MAX_COMMUNITY_NAME);
        memcpy(dst, buf, SNMP_COMM_LEN);
    }
    return 0;
}

/* v1/v2c 共存开关（2026-09-28 修订：取消"默认团体字禁开启"闸门——开启即用。
   安全边界 = 菜单进入层的管理员权限判定 + SNMP_COMM_CHANGED 审计位图仍记录是否改过默认值）。
   返回 0 成功；-1 状态未变；-3 落盘失败。 */
extern "C" int SnmpSetV1v2c(uint8_t en)
{
    uint8_t want = (en != 0) ? 1u : 0u;

    if (want == ((snmp_parameters.enable_v1v2c != 0) ? 1u : 0u)) return -1;

    if (parafat.setPara(SNMP_V1V2C_EN, (uint32_t)want, 0, 1) != SET_PARA_OK) return -3;
    snmp_parameters.enable_v1v2c = want;
    return 0;
}

// ===================== 第二步：改造send_alarm_trap函数 =====================


int send_alarm_trap(Alarm *palarm, int version, void *auth)
{
	static char g_alarm_buf[100];
	 
	   memset(g_alarm_buf, 0, sizeof(g_alarm_buf));
	
	  // 1. 构造Trap主OID（栈上小变量，消耗可忽略）
	  //    B 方案：通知 OID 与 varbind OID 已分离，各 9 段独立节点，不再共用 alarmHistory。
    _oid trap_oid = {9, {ALARM_TRAP_OID}};
		
		AlarmToString(palarm,g_alarm_buf, sizeof(g_alarm_buf));
		
		_oid alarm_text_oid = {9, {ALARM_TEXT_OID}};
		memcpy(&g_snmp_trap_bindings[0].oid, &alarm_text_oid, sizeof(_oid));
		g_snmp_trap_bindings[0].data = g_alarm_buf;
    g_snmp_trap_bindings[0].data_length = strlen(g_alarm_buf);
    g_snmp_trap_bindings[0].type = ASN_OCTET_STRING;
		
    // 必须 return：本函数声明为 int，原来走完没有 return（编译警告 #940-D），
    // 属于未定义行为。trap_send() 返回的就是打包后的报文长度，与调用方
    // ProcessTrapQueue() 的 pkt_len 语义一致。
    return trap_send(g_snmp_trap_bindings, 1, &trap_oid, version, auth);
}



/* ============ N26：设备唯一的 snmpEngineID（RFC 3411 §5 新式格式）============
   原状（已废弃）：engineID 是编译期常量 `80 00 1F 88 00 … 01`，全厂设备相同 ?
     ① 违反 RFC 3411 §5「engineID 必须在管理域内唯一」；
     ② 第 5 字节 0x00 是「reserved, unused」? 后段无标准定义；且内嵌企业号
        0x001F88(8072) 与设备 MIB 企业号 61739（1.3.6.1.4.1.61739）不一致；
     ③ 多台设备接同一个 NMS 时：USM 的 (boots,time) 时间窗缓存按 engineID 索引
        ? 互相判超窗 ? 采集断续；且 Kul 相同 ? 加密密钥重用。
   新式编码（共 11 字节）：
     [0..3] 0x80 0x00 0xF1 0x2B  ← 首比特 1 + 31 位企业号 61739(0x00F12B)
     [4]    0x03                  ← format = 3 ? MAC 地址（6 字节）
     [5..10] W5500 内的本机 MAC    ← 每台唯一（canonical order）
   幂等 + 自愈：W5500 未就绪时读到全 0 / 全 FF ? 不采用，下次调用再试。
   （收 v3 报文必须先有 W5500 ? 首次成功覆盖必然早于任何 v3 报文 ? 安全。） */
static uint8_t s_engineIdBuilt = 0;

static void snmp_build_engine_id(void)
{
    uint8_t hw_mac[6];
    uint8_t i;
    uint8_t all_zero = 1, all_ones = 1;

    if (s_engineIdBuilt) return;

    w5500_network_interface.get_eth_mac(hw_mac);      /* 本机 MAC（经网络抽象层，由 W5500 提供） */

    for (i = 0; i < 6; i++) {
        if (hw_mac[i] != 0x00u) all_zero = 0;
        if (hw_mac[i] != 0xFFu) all_ones = 0;
    }
    if (all_zero || all_ones) return;          /* W5500 未就绪 ? 不用假 MAC */

    snmp_parameters.engine_id[0] = 0x80u;      /* 首比特 = 1 ? 新式（§5 item 3）*/
    snmp_parameters.engine_id[1] = 0x00u;      /* 企业号 61739 = 0x00F12B */
    snmp_parameters.engine_id[2] = 0xF1u;
    snmp_parameters.engine_id[3] = 0x2Bu;
    snmp_parameters.engine_id[4] = 0x03u;      /* format = 3 ? MAC */
    for (i = 0; i < 6; i++) snmp_parameters.engine_id[5 + i] = hw_mac[i];
    snmp_parameters.engine_id_len = 11u;       /* 4 + 1 + 6 = 11 */

    s_engineIdBuilt = 1;
}

//_RX_STR rx_info[4];
const network_interface_t *netif = &w5500_network_interface;
// SNMP 接收任务（生产者）

SNMP::SNMP(){
	 
      m_sock = SOCK_SNMP_V3;
	    m_trap_queue = xQueueCreate(5, sizeof(TrapMsg_t));
}

void SNMP::Init(void)
{
     /* engineBoots：每次上电/复位 +1 且掉电保持（RFC3414 要求）。
        原实现恒为 0 ? 设备一旦复位，NMS 端缓存的 engineBoots/engineTime 不会被判定失效，
        v3 请求被时间窗口校验(±150s)静默丢弃，只能等 NMS 重新发现才恢复
        —— 现场表现就是"SNMP 忽然没数据、过一会儿又自己好了"。
        注：备份 SRAM 时钟此前从未使能（backup_sram_init 无调用点），这里一并补上。 */
     backup_sram_init();
     {
         unsigned int boots = 0;
         read_from_backup_sram(SNMP_BOOTS_IDX, &boots, 1);
         if (boots == 0xFFFFFFFFu || boots > 0x7FFFFFFFu) boots = 0;   /* 首次上电/未初始化 */
         boots++;
         write_to_backup_sram(SNMP_BOOTS_IDX, &boots, 1);
         snmp_parameters.boots = boots;
     }

     snmp_build_engine_id();     /* N26：用 W5500 的真实 MAC 生成设备唯一 engineID */

	     snmp_init(&snmp_parameters); // 初始化SNMP

     // 初始化SNMP Trap系统
       trap_init();
       SendColdStartTrap();
}



void SNMP::OnTick(uint16_t port)
{
    uint8_t ch = m_sock;

    snmp_build_engine_id();     /* N26：幂等；W5500 刚就绪时补建（此后立即返回） */
    uint8_t state = netif->poll_state(ch);
	  SNMP_Message_t xMessage;

    // 链路状态采样（ifLastChange 用）：必须在下面"链路断则 return"之前，
    // 否则断线期间根本采不到样。与 NMS 是否来读无关，能捕捉到两次轮询之间的插拔。
    // 与下面的网线检测共用同一次 PHY 读数，避免重复 SPI 访问。
    uint8_t phy = netif->is_link_up();
    netif_poll_link_state(phy & 0x01);

    // 网线检测
    if (!(phy & 0x01))
    {
        if (state != NET_SOCK_CLOSED)
        {
            netif->close(ch);
        }
        return;
    }

    /* N11：周期心跳 —— 放在"网线检测之后、switch 之前"
       · 只要有网线就会走到这里 ? 与"NMS 有没有来读"完全无关 ?
       · ProcessTrapQueue() 在 SOCK_UDP 分支里是**无条件**调用的（不在 if(rx_len>0) 内）
         ? 空闲时心跳也能被发出去 ?
       · 时间基准用 FreeRTOS tick 差值，与任务循环速率无关（vStackTCP_Task 是无延时循环）? */
    {
        TickType_t now_tick = xTaskGetTickCount();
        if ((now_tick - s_heartbeat_last_tick) >= pdMS_TO_TICKS(SNMP_HEARTBEAT_PERIOD_MS)) {
            s_heartbeat_last_tick = now_tick;
            SendHeartbeatTrap();
        }
    }

    switch (state)
    {
        case NET_SOCK_CLOSED:
            // 创建UDP Socket
            netif->open(ch, port);
            break;

        case NET_SOCK_UDP:
        {
            // 读取接收数据长度
            uint16_t rx_len = netif->rx_pending(ch);

            if (rx_len > 0)
            {
                /* 原此处声明了未使用的 uint32_t remote_ip; / uint16_t remote_port;（编译告警 #177-D），
                   收发实际都用 xMessage.remote_ip / xMessage.remote_port，故删除。 */

                // 防止溢出
                if (rx_len > SNMPV3_BUF_MAX)
                    rx_len = SNMPV3_BUF_MAX;

							
					    uint16_t recvlen = netif->receive(ch, snmp_data, SNMPV3_BUF_MAX, xMessage.remote_ip, &xMessage.remote_port);

                // 2. 处理SNMP报文（同步处理）
							uint16_t out_len = 0;	
						  if(recvlen>0){
								
								  xMessage.data_length = recvlen;
								  out_len = snmp_process(snmp_data, xMessage.data_length, snmp_data);
							}
              

                // 3. 回复响应
                if (out_len > 0 && out_len <= SNMPV3_BUF_MAX)
                {
                     // 11.2 snmpOutPkts：所有"送出"的 SNMP 报文都算（这里是各类型应答）。
                     // ? 11.28 snmpOutGetResponses 不在这里累加 —— 原来只要回包就 +1，
                     //   把 SET 应答、REPORT、noAccess 应答全算成了 GetResponse，数字虚高。
                     //   正确的计数点在被判定为"生成 GetResponse"的地方（见 snmp_decode.c
                     //   handle_v3_normal_request：仅 GET / GETNEXT / GETBULK）。
                     if (snmp_stats)
                     {
                         snmp_stats->out.packets++;
                     }
                     if (netif->send(SOCK_SNMP_V3, snmp_data, out_len,
                               xMessage.remote_ip, xMessage.remote_port) != 0)
											{
													// 发送失败处理
													// snmp_stats.processing_errors++;
											}
                }
            }
						
						
						ProcessTrapQueue();
						
            break;
        }

        default:
            // 异常状态重置
            netif->close(ch);
            break;
    }
}



/* 按 version（0=SNMPv1, 1=SNMPv2c, 3=SNMPv3）与 auth 打包一条 trap 到全局 snmp_buffer，
   返回报文长度；<=0 表示失败。auth 语义随版本：v1/v2c 时传团体字字符串（如 read_community），
   v3 时传 &user_index（走 USM）。 */
static int build_trap_packet(TrapMsg_t *msg, int version, void *auth)
{
    if (msg->standard_trap_oid.len > 0)
    {
        /* linkDown / linkUp 必须带 ifIndex varbind（RFC 2863），走 send_link_trap */
        if ((msg->standard_trap_oid.len == 10) &&
            (msg->standard_trap_oid.val[8] == 5) &&
            ((msg->standard_trap_oid.val[9] == 3) || (msg->standard_trap_oid.val[9] == 4)))
        {
            return send_link_trap(msg->standard_trap_oid.val[9] == 4, version, auth);
        }
        return trap_send_simple(&msg->standard_trap_oid, version, auth);
    }
    return send_alarm_trap(&msg->alarm, version, auth);
}

void SNMP::ProcessTrapQueue()
{
 TrapMsg_t msg;

    if (xQueueReceive(m_trap_queue, &msg, 0) != pdPASS)
        return;

    // 11.30 snmpEnableAuthenTraps 被置 disabled(2) 时，丢弃队列中的告警 trap。
    // 注意：traps_enabled 只在 RAM 中、不持久化，掉电/复位后自动回到 1（允许发送），
    //       因此不会被"永久静音"；这也是它作为临时告警总开关的安全前提。
    if (!snmp_parameters.traps_enabled)
        return;

    // 遍历所有目标
    for (int i = 0; i < MAX_TRAP_TARGETS; i++)
    {
        if (!snmp_parameters.trap_targets[i].enabled)
            continue;

        int pkt_len = 0;
        void *auth = &snmp_parameters.trap_targets[i].user_index;

        // ================================
        // 每个目标 → 单独打包！
        // ================================
        if (msg.standard_trap_oid.len > 0)
        {
            /* linkDown / linkUp 必须带 ifIndex varbind（RFC 2863），不能走不带 varbind 的
               trap_send_simple()，故按 OID 分发。用 OID 判别而不是给 TrapMsg_t 加字段：
               队列消息一律 memset 清零，若加一个 link_up 字段，默认值 0 会被误当成"link down"。 */
            if ((msg.standard_trap_oid.len == 10) &&
                (msg.standard_trap_oid.val[8] == 5) &&
                ((msg.standard_trap_oid.val[9] == 3) || (msg.standard_trap_oid.val[9] == 4)))
            {
                pkt_len = send_link_trap(msg.standard_trap_oid.val[9] == 4, 3, auth);
            }
            else
            {
                pkt_len = trap_send_simple(&msg.standard_trap_oid, 3, auth);
            }
        }
        else
        {

					    pkt_len=send_alarm_trap(&msg.alarm , 3, auth);
        }

        // ================================
        // 每个目标 → 单独发送！
        // ================================
        if (pkt_len > 0)
        {
            // 11.29 snmpOutTraps：只有真正发出去才算一次
            // （原实现 out.traps 从不累加，恒为 0，导致"告警到底发出去没有"无从判断）
            int sent = netif->send(
                m_sock,
                snmp_buffer,
                pkt_len,
                snmp_parameters.trap_targets[i].target_ip,
                snmp_parameters.trap_targets[i].target_port
            );
            if ((sent > 0) && (snmp_stats))
            {
                snmp_stats->out.packets++;   // 11.2 snmpOutPkts：trap 也是"送出的 SNMP 报文"，原来漏计
                snmp_stats->out.traps++;     // 11.29 snmpOutTraps
            }
        }

        // ---- v1/v2c trap：enable_v1v2c 开启时，自动跟随发送团体字版（v1 + v2c），供仅支持 v1/v2c 的 NMS 接收 ----
        if (snmp_parameters.enable_v1v2c)
        {
            void *auth = snmp_parameters.read_community;   // 团体字（默认 "public"）
            int legacy_versions[2] = {0, 1};               // 0 = SNMPv1, 1 = SNMPv2c
            for (int v = 0; v < 2; v++)
            {
                int pkt_len2 = build_trap_packet(&msg, legacy_versions[v], auth);
                if (pkt_len2 > 0)
                {
                    int sent = netif->send(m_sock, snmp_buffer, pkt_len2,
                                           snmp_parameters.trap_targets[i].target_ip,
                                           snmp_parameters.trap_targets[i].target_port);
                    if ((sent > 0) && (snmp_stats))
                    {
                        snmp_stats->out.packets++;
                        snmp_stats->out.traps++;
                    }
                }
            }
        }
    }
}


//发送业务报警（入队）
void SNMP::SendAlarmToQueue(int no, Alarm *alarm)
{
    if (alarm == NULL) {
        return;
    }
    
    TrapMsg_t msg;
		
		memset(&msg, 0, sizeof(TrapMsg_t));

    // 复制告警结构体
    memcpy(&msg.alarm, alarm, sizeof(Alarm));
    msg.alarm_no = no;

    // 标准Trap OID清零
    msg.standard_trap_oid.len = 0;

    // 发送到队列
    if (xQueueSend(m_trap_queue, &msg, 0) != pdPASS) { if (snmp_stats) snmp_stats->trapQueueDrops++; }   /* 队列满则丢弃并计数 */
}



//发送标准 Trap（coldStart /authFailure）（入队）
void SNMP::SendStandardTrapToQueue(_oid *oid)
{
    TrapMsg_t msg ;
	  
	   memset(&msg, 0, sizeof(TrapMsg_t));

    // 标准Trap OID
    memcpy(&msg.standard_trap_oid, oid, sizeof(_oid));



    if (xQueueSend(m_trap_queue, &msg, 0) != pdPASS) { if (snmp_stats) snmp_stats->trapQueueDrops++; }   /* 队列满则丢弃并计数 */
}


void SNMP::SendColdStartTrap(void)
{
    // 函数内部 static 定义标准 coldStart OID
    // len = 子标识个数：1.3.6.1.6.3.1.1.5.1 共 10 个（数组也是 10 个元素）。
    // 原来误写成 8，编码时只取前 8 个，发出的 trap OID 被截断成 1.3.6.1.6.3.1.1
    // （一个中间节点），NMS 无法识别为 coldStart。
    static const _oid coldStart_oid = {
        10,
        {1,3,6,1,6,3,1,1,5,1}
    };

    TrapMsg_t msg ;
		
		 memset(&msg, 0, sizeof(TrapMsg_t));
		
    memcpy(&msg.standard_trap_oid, &coldStart_oid, sizeof(_oid));

    if (xQueueSend(m_trap_queue, &msg, 0) != pdPASS) { if (snmp_stats) snmp_stats->trapQueueDrops++; }   /* 队列满则丢弃并计数 */
}


void SNMP::SendAuthFailureTrap(void)
{
    // 函数内部 static 定义标准 authFailure OID
    // len = 子标识个数：1.3.6.1.6.3.1.1.5.5 共 10 个（数组也是 10 个元素）。
    // 原来误写成 8，发出的 trap OID 被截断成 1.3.6.1.6.3.1.1，
    // NMS 收到后认不出是 authenticationFailure。
    static const _oid authFailure_oid = {
        10,
        {1,3,6,1,6,3,1,1,5,5}
    };

    TrapMsg_t msg ;
		
	  memset(&msg, 0, sizeof(TrapMsg_t));
		
    memcpy(&msg.standard_trap_oid, &authFailure_oid, sizeof(_oid));

    if (xQueueSend(m_trap_queue, &msg, 0) != pdPASS) { if (snmp_stats) snmp_stats->trapQueueDrops++; }   /* 队列满则丢弃并计数 */
			
}


// ---- 标准 trap：linkDown(1.3.6.1.6.3.1.1.5.3) / linkUp(1.3.6.1.6.3.1.1.5.4) ----
// RFC 2863 §3.2 规定这两个 trap **必须**携带 ifIndex varbind，NMS 靠它定位是哪个端口
// （不带的话 Zabbix 之类的接口自动发现认不出来）。原文件 snmp_trap_simple.c 里虽有
// 带 ifIndex 绑定的模板，但整段是注释掉的，这里用 trap_send() 正式实现。
static int send_link_trap(int link_up, int version, void *auth)
{
    static _oid linkDown_oid = {10, {LINK_TRAP_OID, 3}};
    static _oid linkUp_oid   = {10, {LINK_TRAP_OID, 4}};
    static _oid ifIndex_oid  = {11, {1, 3, 6, 1, 2, 1, 2, 2, 1, 1, 1}};  // ifIndex.1
    static _trap_varbinding vbs[1];
    static int if_index = 1;        // 本设备只有 eth0，ifIndex 恒为 1

    memcpy(&vbs[0].oid, &ifIndex_oid, sizeof(_oid));
    vbs[0].data        = &if_index;
    vbs[0].data_length = sizeof(if_index);
    vbs[0].type        = ASN_INT;

    return trap_send(vbs, 1, link_up ? &linkUp_oid : &linkDown_oid, version, auth);
}

void SNMP::SendHeartbeatTrap(void)
{
    /* 标准 trap（不带自定义 varbind）：由 ProcessTrapQueue() 走 trap_send_simple()，
       库内部会补上两个必备 varbind —— sysUpTime.0 与 snmpTrapOID.0
       ? NMS 既能知道"设备还活着"，也能从 sysUpTime 看出是否刚重启过 ?
       是否发送、发给谁，由 ProcessTrapQueue() 按 traps_enabled / 各目标 enabled 过滤 ? */
    static _oid heartbeat_oid = {9, {HEARTBEAT_TRAP_OID}};
    SendStandardTrapToQueue(&heartbeat_oid);
}


void SNMP::SendLinkTrap(int link_up)
{
    static _oid linkDown_oid = {10, {LINK_TRAP_OID, 3}};
    static _oid linkUp_oid   = {10, {LINK_TRAP_OID, 4}};

    // 复用现有入队路径：11.30 总开关、每个目标各自 auth/priv 认证、11.29 计数
    // 都由 ProcessTrapQueue() 统一处理，这里不做任何特殊化。
    SendStandardTrapToQueue(link_up ? &linkUp_oid : &linkDown_oid);
}


// ---- 供 C 侧调用：认证失败 -> 入队 authenticationFailure trap ----
// 调用方：snmp_decode.c 的 build_v3_error_report()（C 编译，故用 extern "C" 暴露）。
// 调用上下文与 OnTick() 同任务（snmp_process 在 SNMP 任务里执行），因此 xQueueSend 线程安全。
// 限流在调用侧完成；是否真正发出由 ProcessTrapQueue() 依 snmp_parameters.traps_enabled
// （即 11.30 snmpEnableAuthenTraps）判定。
extern "C" void snmp_notify_auth_failure(void)
{
    if (pSnmp == NULL)
        return;

    pSnmp->SendAuthFailureTrap();
}

// ---- 供 C 侧调用：链路状态变化 -> 入队 linkUp / linkDown trap ----
// 调用方：rfc_1066.c 的 netif_poll_link_state()，由 SNMP::OnTick() 每 5ms 采样一次，
// 且刻意放在"链路断则 return"之前，因此断线事件同样能入队；只是链路断了发不出去，
// 要等恢复后由 ProcessTrapQueue() 补发（队列 FIFO，NMS 会先收到 linkDown 再收到 linkUp）。
extern "C" void snmp_notify_link_change(int link_up)
{
    if (pSnmp == NULL)
        return;

    pSnmp->SendLinkTrap(link_up);
}



