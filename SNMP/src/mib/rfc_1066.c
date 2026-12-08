// rfc_1066.c

// Standard Includes
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#include "./asn1/asn.1.h"
#include "./mib/mib.h"
#include "./mib/rfc_1066.h"
#include "./mib/oid_signal_mib.h"

int rfc_1066_handler(void **data, int *data_len, _oid *oid, int request_type, int data_type, void *data_in, int data_in_len, int *error);

// set oid to 1.3.6.1.2.1
_mib_handler rfc_1066_mib = {rfc_1066_handler, 6, {1, 3, 6, 1, 2, 1}};

// Data that should be elsewhere
/* N13：sysDescr 原为 "nrgSmart" —— 那是**产品族名**，不是本机型号。
   NMS 设备发现（走标准 MIB-2）时会把 sysDescr 当成设备型号显示，
   于是列表里出现"nrgSmart"这种与实物不符、且与厂商分支 identModel("H52A0")
   不一致的型号串。现改为与 identModel 型号前缀一致、并标明固件平台的串。
   ★ 若要改成其它型号串（例如对外销售型号 MTS-48），只改这一行即可。 */
const char sys_des[] = {"H52A0 FreeRTOS"};
// sysObjectID.0：必须落在本厂商自己的企业号下。
// 原值 532058 是别家/模板遗留的企业号，与数据树根 61739 自相矛盾，
// 会导致 NMS 按 sysObjectID 匹配设备模板时找不到厂商 MIB。统一为 61739。
const _oid sys_oid = {7, {1, 3, 6, 1, 4, 1, 61739}};
static unsigned int temp_int;
static int temp_str[7];

struct netif *netif_list = NULL;

static struct etharp_entry arp_table[ARP_TABLE_SIZE];

/* N13：sysContact / sysName 的默认值原为 "nrgSmart Support" / "nrgSmart Device"（产品族名）。
   NMS 普遍拿 sysName 当设备名显示 ? 默认值应与型号一致，不再出现族名。
   sysLocation 的 "Default Location" 是中性默认值，保留。
   ? 注意：save_site_info() 目前是**空函数**（不落盘），所以这三个值被 SET 之后
   只在本次运行内有效，重启即回到这里定义的默认值。 */
site_info_t site_info_default = {
    "H52A0 Support",
    "H52A0",
    "Default Location"};
site_info_t *site_info = &site_info_default;

/*****************************
 * Dynamic Config
 * ***************************/

static int set_string(void **data_out, int *data_out_len, char *to, char *from, unsigned int max_length, unsigned int length, int data_type, int *error)
{
    if (data_type != ASN_OCTET_STRING)
    {
        *error = snmp_WRONG_TYPE;
        return ASN_NULL;
    }

    if (length >= max_length)
    {
        *error = snmp_WRONG_TYPE;
        return ASN_NULL;
    }

    strncpy((char *)to, (char *)from, length);
    to[length] = '\0';

    *data_out = to;
    *data_out_len = strlen((char *)*data_out);
    return ASN_OCTET_STRING;
}

// 供"可读写整数"叶子使用（如 11.30 snmpEnableAuthenTraps）。
// 注意：varbind 解码后 data_in 指向 vb_data.val.intv —— 一个【主机序 int】，
// 不是报文里的大端字节串（见 snmp_decode.c 的 process_varbindings：
//   memcpy(&vb_data.val.intv, &len, sizeof(len));
//   set_value = &vb_data.val.intv;   ← value 是 int，len 也被当成了值）
// 且该分支传入的 data_in_len 是"值"而非长度，所以这里不能用它做长度校验。
static int set_int(void **data_out, int *data_out_len, int *to, void *from, unsigned int length, int data_type, int *error)
{
    (void)length;   // 见上：此路径下它不代表长度

    if (data_type != ASN_INT)
    {
        *error = snmp_WRONG_TYPE;
        return ASN_NULL;
    }

    *to = *(int *)from;
    *data_out = to;
    *data_out_len = (int)sizeof(int);
    return ASN_INT;
}

/* ------------------------------------------------------------------------------------------
 * N21：站点信息（sysContact / sysName / sysLocation）掉电保持
 * ------------------------------------------------------------------------------------------
 * 原实现是一个**空函数**（只剩注释掉的 printf ?）? SNMP SET（.1.3.6.1.2.1.1.4/5/6.0，
 * MAX-ACCESS read-write ?）只改 RAM，**重启即回编译期默认值** ?。
 *
 * 真正的擦写实现在 **`User/InitAllFunAndPara.cpp`** ? —— 原因：NOR Flash 驱动头
 * `Drivers/BSP/NORFLASH/norflash.h` 含**默认参数**（`= 0xffffff` / `= NULL` 等）
 * ? 是 **C++ 专用头** ?，**本文件是 C 文件、不能 include** ?。故这里只留两个 `extern` 接口，
 * 由 C++ 侧用 `extern "C"` 定义（? C 链接、名字不加修饰 ?）。
 *
 * 存储位置与数据布局见 InitAllFunAndPara.cpp 的 N21 段落（W25Q128 扇区 293 = 0x00125000 ?）。
 * ? 设计取舍：SET 时**整块擦写**（一次擦 + 49×16 B 写 ?）—— 站点信息是低频操作 ?；
 *    读取时 **magic + CRC 双校验**，任何一步不过就退回编译期默认值 ?
 *    ? **绝不会出现"写一半掉电"导致半截脏字符串** ?。
 * ---------------------------------------------------------------------------------------- */
extern int SnmpSiteInfoSave(const char *contact, const char *name, const char *location);  /* 0 = 成功 */
extern int SnmpSiteInfoLoad(char *contact, char *name, char *location);                    /* 1 = 成功 */

void save_site_info(void)
{
    (void)SnmpSiteInfoSave(site_info->sys_contact, site_info->sys_name, site_info->sys_location);
}

/* 上电时由 `InitAlarmManager()` 调用（见 User/InitAllFunAndPara.cpp ?）：
   把 Flash 里的站点信息读回 `site_info` ?。返回 1 = 读到了 / 0 = 用编译期默认值 ? */
int load_site_info(void)
{
    return SnmpSiteInfoLoad(site_info->sys_contact, site_info->sys_name, site_info->sys_location);
}

// lwIP specific includes
int snmp_sys(void **data, int *data_len, _oid *oid, int request_type, int data_type, void *data_in, int data_in_len, int *error)
{
    *error = snmp_NO_ERROR;
    int ret;
    uint32_t uptime_sec; // 将变量声明移到函数开头

    if (request_type == SET_REQUEST_PDU)
    {
        if (snmp_parameters.users[snmp_parameters.current_user_index].user_level != USER_LEVEL_READ_WRITE)
        {
            *error = snmp_NO_ACCESS;
            return ASN_NULL;
        }
        switch (oid->val[SNMP_BRANCH_OID_IDX])
        {
        case 4: // Contact
            ret = set_string(data, data_len, site_info->sys_contact, data_in, 255, data_in_len, data_type, error);
            if (*error == snmp_NO_ERROR)
                save_site_info();
            return ret;
        case 5: // OID
            ret = set_string(data, data_len, site_info->sys_name, data_in, 255, data_in_len, data_type, error);
            if (*error == snmp_NO_ERROR)
                save_site_info();
            return ret;
        case 6: // sUptime
            ret = set_string(data, data_len, site_info->sys_location, data_in, 255, data_in_len, data_type, error);
            if (*error == snmp_NO_ERROR)
                save_site_info();
            return ret;
        default:
            *error = snmp_NOT_WRITABLE;
            return ASN_NULL;
        }
    }
    else if (request_type == GET_NEXT_REQUEST_PDU)
    {
        // this function owns every item from
        // 1.3.6.1.2.1.1

        // handle incrementing the oid
        // 0 1 2 3 4 5 6 7 8
        // 1 2 3 4 5 6 7 8 9
        // 1.3.6.1.2.1.1
        // 1.3.6.1.2.1.1.1.0  description
        // 1.3.6.1.2.1.1.2.0
        if (oid->len < 8)
        {
            oid->val[SNMP_BRANCH_OID_IDX] = 1;
            oid->val[8] = 0;
            oid->len = 9;
        }
        else
        {
            oid->val[SNMP_BRANCH_OID_IDX]++;
            oid->val[8] = 0;
            oid->len = 9;
        }
    }

    if ((oid->len != 9) && (oid->val[8] != 0))
    {
        // *error=snmp_NO_SUCH_NAME;
        // return ASN_NULL;
        return NO_SUCH_OBJECT;
    }

    switch (oid->val[SNMP_BRANCH_OID_IDX])
    {
    case 1: // description
        *data = (void *)sys_des;
        *data_len = strlen(sys_des);
        return ASN_OCTET_STRING;
    case 2: // OID
        *data = (void *)&sys_oid;
        return ASN_OID;
    case 3: // sUptime
        uptime_sec = gtimeCount1s;   // 真实运行秒数（timer.c 的 1Hz 时基递增）
        /* 按【无符号】计算：sysUpTime 是 32 位无符号 TimeTicks
           （单位 0.01s ? 2^32 对应 497.1 天回绕；原写法走有符号赋值，行为不确定）。
           ? 遗留限制（未修）：编码器目前只按有符号编码 ——
             mib.c:145 取 (int *)snmp_data，asn.1.c:117 asn_encode_int() 形参是 int，
             且 asn.1.c:141 的"5 字节正数"分支实际不可达（value>=0 时高 bit 恒 0）。
           ? 248.5~497.1 天这一段仍会被编成【负的 sysUpTime】发给 NMS（业务数据不受影响）。
             彻底消除需让 INTEGER 保持有符号、TIMETICKS/COUNTER/GAUGE 改按无符号编码，
             且必须【同时】改两遍：asn_bytes_to_encode()（长度预计算）与 asn_encode_int()
             （见 mib_add_var_binding，两遍不一致会导致整包长度错误）。 */
        temp_int = (unsigned int)uptime_sec * 100u; // TimeTicks 单位 = 0.01s
        *data = (void *)&temp_int;
        return ASN_SNMP_TIMETICKS;
    case 4:
        *data = (void *)site_info->sys_contact;
        *data_len = strlen(site_info->sys_contact);
        return ASN_OCTET_STRING;
    case 5:
        *data = (void *)site_info->sys_name;
        *data_len = strlen(site_info->sys_name);
        return ASN_OCTET_STRING;
    case 6:
        *data = (void *)site_info->sys_location;
        *data_len = strlen(site_info->sys_location);
        return ASN_OCTET_STRING;
    case 7:
        temp_int = 0;
        *data = &temp_int;
        return ASN_INT;
    // case 8:
    // 	temp_int=0;
    // 	*data=&temp_int;
    // 	return ASN_INT;
    default:
        // *error = snmp_NO_SUCH_NAME;
        // return ASN_NULL;
        return NO_SUCH_OBJECT;
    }
}

// 创建一个网络接口实体并添加到链表中
// W5500 底层接口（Drivers/BSP/NET/w5500.c）
extern void          getSHAR(unsigned char *addr);  // 读真实 MAC（SHAR 寄存器）
extern unsigned char getPHYCFGR(void);              // 读 PHY 状态，bit0 = LINK

static struct netif g_snmp_netif;

// ifSpecific（ifTable 第 22 列）：RFC 1213 规定它是"介质专用 MIB"的对象标识符引用，
// 当该信息未知时**必须取值 OBJECT IDENTIFIER { 0 0 }**。
// 原实现错误地返回了 ifOutErrors 计数（类型与语义都不对）。
static const _oid ifSpecific_null_oid = {2, {0, 0}};

// 注册真实网络接口（W5500）。
// 原实现用 malloc 造 3 个假接口(e0/e1/e2 + 伪造 MAC)，实测 malloc 未成功，
// 导致 netif_list 为空 -> ifNumber=0、ifTable 全部 noSuchInstance，
// NMS 从标准根 walk 到接口组就断。现改为静态单个真实接口，不依赖堆。
void netif_create_examples(void)
{
    struct netif *n = &g_snmp_netif;

    memset(n, 0, sizeof(struct netif));
    n->name[0] = 'e'; n->name[1] = 't'; n->name[2] = 'h';
    n->name[3] = '0'; n->name[4] = '\0';
    n->link_type  = 6;          // ethernetCsmacd
    n->mtu        = 1500;
    n->link_speed = 100000000;  // W5500 为 10/100M，按 100M 上报
    n->ts         = 0;
    // ifLastChange 的基准：把"当前"运行状态记为初值，这样链路一直正常时 ifLastChange 保持 0
    // （RFC 2863：当前状态是在网管子系统本次初始化之前进入的 -> 取值为 0），
    // 只有真实发生链路变化才刷新 ts。若不设初值，第一次读 ifOperStatus 会被误判成"变化"。
    n->last_oper  = (getPHYCFGR() & 0x01) ? 1 : 2;
    getSHAR(n->hwaddr);         // 真实 MAC
    memset(&n->mib2_counters, 0, sizeof(n->mib2_counters)); // W5500 无字节计数器
    n->next = NULL;

    netif_list = n;
}
// 网络接口状态检查函数
// 检查网络接口是否处于运行状态
int netif_is_up(struct netif *netif)
{
    // 这里应该检查网络接口是否已启动
    // 在实际实现中，可能需要检查接口的flags或其他状态字段
    // 简单实现：假设接口总是处于启动状态
    return 1;
}

// 检查网络接口的链路是否处于活动状态
int netif_is_link_up(struct netif *netif)
{
    (void)netif;
    // W5500 PHYCFGR bit0 = LINK，与 Drivers/BSP/NET/network.cpp 的用法一致，
    // 这样 ifOperStatus 就反映真实链路状态，而不是恒为 up。
    return (getPHYCFGR() & 0x01) ? 1 : 0;
}

/* C++ 侧（SnmpTask.cpp）提供：链路状态变化 -> 入队 linkUp / linkDown trap */
extern void snmp_notify_link_change(int link_up);

// ---- ifLastChange 的链路状态采样 ---------------------------------------------
// 必须由 SNMP 任务周期性调用（SNMP::OnTick() 开头，见 SnmpTask.cpp），
// 且必须放在 OnTick() 里"链路断则 return"那个分支**之前**。
//
// 起因（实测发现）：原先只在"读 ifOperStatus"时比对状态，导致两次轮询之间发生的
// 插拔完全看不见 —— 拔线 10s 再插回，期间没有任何人来读，last_oper 一直停在 1，
// 插回后读到的仍是 1，于是判定"无变化"，ifLastChange 永不刷新（实测恒为 5500）。
// 周期性采样（与 NMS 是否来读无关）才能捕捉到这种瞬断。
void netif_poll_link_state(int link_up)
{
    uint8_t oper = link_up ? 1 : 2;

    if (oper != g_snmp_netif.last_oper)
    {
        g_snmp_netif.last_oper = oper;
        g_snmp_netif.ts = (uint32_t)gtimeCount1s * 100u; // 1/100 秒

        // 链路变化 -> linkUp / linkDown 标准 trap（RFC 2863，带 ifIndex varbind）。
        // 说明：netif_create_examples() 用"上电当时的 PHY 状态"初始化 last_oper（而非 0），
        //       所以不会因为初值为 0 而在首次采样时凭空发一条 linkUp。
        //       但上电瞬间 PHY 往往尚未 link（实测如此：上电约 13s 后链路才 up），
        //       随后链路真正 up 时**会**发出一条 linkUp —— 这是正确行为：接口确实发生了状态变化。
        snmp_notify_link_change(link_up);
    }
}

// ---- MIB-2 接口计数器实现 -----------------------------------------------------
// 只做累加，不改变任何收发行为；收发由不同任务调用，且各自操作互不重叠的字段
// （rx 只写 ifin*，tx 只写 ifout*），因此无需加锁。
void snmp_if_count_rx(int bytes)
{
    if (bytes > 0)
    {
        g_snmp_netif.mib2_counters.ifinoctets    += (uint32_t)bytes;
        g_snmp_netif.mib2_counters.ifinucastpkts += 1;
    }
    else
    {
        g_snmp_netif.mib2_counters.ifinerrors++;
    }
}

void snmp_if_count_tx(int bytes)
{
    if (bytes > 0)
    {
        g_snmp_netif.mib2_counters.ifoutoctets    += (uint32_t)bytes;
        g_snmp_netif.mib2_counters.ifoutucastpkts += 1;
    }
    else
    {
        g_snmp_netif.mib2_counters.ifouterrors++;
    }
}

void snmp_if_count_rx_discard(void)
{
    g_snmp_netif.mib2_counters.ifindiscards++;
}

// index 0-x
struct netif *get_netif(int index)
{
    struct netif *netif;
    int i;

    for (i = 0, netif = netif_list; (i < index) && (netif != NULL); i++, netif = netif->next)
        ;
    return netif;
}

int snmp_interface(void **data, int *data_len, _oid *oid, int request_type, int data_type, void *data_in, int data_in_len, int *error)
{
    struct netif *netif;
    int i;
    *error = snmp_NO_ERROR;

    if (request_type == SET_REQUEST_PDU)
    {
        *error = snmp_READ_ONLY;
        return ASN_NULL;
    }
    else if (request_type == GET_NEXT_REQUEST_PDU)
    {
        // handle incrementing the oid
        // 0 1 2 3 4 5 6 7 8 9
        // 1 2 3 4 5 6 7 8 9 A
        // 1.3.6.1.2.1.2
        // 1.3.6.1.2.1.2.1.0      num_interfaces
        // 1.3.6.1.2.1.2.2        ifEntry
        // 1.3.6.1.2.1.2.2.x      item
        // 1.3.6.1.2.1.2.2.x.y    item.index
        // 1.3.6.1.2.1.2.2        table
        // 1.3.6.1.2.1.2.2.1      table_entry
        // 1.3.6.1.2.1.2.2.1.1    table_index
        // 1.3.6.1.2.1.2.2.1.x.y  x=column, y=index
        // 0 1 2 3 4 5 6 7 8 9 A
        if (oid->len < 8) // setup for the first leaf element
        {
            oid->val[SNMP_BRANCH_OID_IDX] = 1;
            oid->val[8] = 0;
            oid->len = 9;
        }
        else if (oid->val[SNMP_BRANCH_OID_IDX] == 1) // entering table
        {
            oid->val[SNMP_BRANCH_OID_IDX] = 2;  // table
            oid->val[8] = 1;  // table_entry
            oid->val[9] = 1;  // column
            oid->val[10] = 1; // row
            oid->len = 11;
        }
        else if (oid->val[SNMP_BRANCH_OID_IDX] == 2) // in table
        {
            if (get_netif(oid->val[10]) == NULL) // no more rows
            {
                oid->val[9]++;
                oid->val[10] = 1;
                oid->len = 11;
            }
            else
            {
                oid->val[10]++;
                oid->len = 11;
            }
        }
        else
        {
            *error = snmp_NO_SUCH_NAME;
            return ASN_NULL;
        }
    }

    if (oid->len < 8)
    {
        // *error=snmp_NO_SUCH_NAME;
        // return ASN_NULL;
        return NO_SUCH_OBJECT;
    }

    switch (oid->val[SNMP_BRANCH_OID_IDX])
    {
    case 1: // num_interfaces
        if (oid->val[8] != 0)
            break;
        for (i = 0, netif = netif_list; netif != NULL; i++, netif = netif->next)
            ;
        temp_int = i;
        *data = &temp_int;
        return ASN_INT;

    case 2: // ifEntry
            // 0 1 2 3 4 5 6 7 8 9 A
        // 1.3.6.1.2.1.2.2        table
        // 1.3.6.1.2.1.2.2.1      table_entry
        // 1.3.6.1.2.1.2.2.1.1    table_index
        // 1.3.6.1.2.1.2.2.1.x.y  x=column, y=index

        if (oid->len != 11)
            break;
        netif = get_netif(oid->val[10] - 1);
        if (netif == NULL)
            break; // no interface on that index

        switch (oid->val[9])
        {
        case 1: // ifIndex
            temp_int = oid->val[10];
            *data = &temp_int;
            return ASN_INT;
        case 2: // ifDesc
            *data = netif->name;
            *data_len = strlen(netif->name);
            return ASN_OCTET_STRING;
        case 3: // ifType
            temp_int = netif->link_type;
            *data = &temp_int;
            return ASN_INT;
        case 4: // ifMtu
            temp_int = netif->mtu;
            *data = &temp_int;
            return ASN_INT;
        case 5: // ifSpeed
            temp_int = netif->link_speed;
            *data = &temp_int;
            return ASN_SNMP_GAUGE;
        case 6: // ifPhysAddress
            *data = netif->hwaddr;
            *data_len = 6;
            return ASN_OCTET_STRING;
        case 7: // ifAdminStatus：管理状态（"期望"值）
            // RFC 2863：ifAdminStatus 表示期望的状态，只有被管理性地关闭才为 down(2)，
            // 网线插拔不影响它。原实现与 ifOperStatus 共用一条分支，一拔网线就报 down，
            // NMS 会把端口误判成"被管理员禁用"（常直接置灰）。
            temp_int = 1; // up
            *data = &temp_int;
            return ASN_INT;
        case 8: // ifOperStatus：实际运行状态，取真实 PHY LINK
            if ((netif_is_up(netif)) && (netif_is_link_up(netif)))
                temp_int = 1;
            else
                temp_int = 2;
            // ifLastChange 只在状态"变化"时刷新（RFC 2863：最近一次 ifOperStatus 变化的
            // sysUpTime；接口自上次初始化后从未变化则为 0）。原实现 ts 恒为 0、从不更新。
            if ((uint8_t)temp_int != netif->last_oper)
            {
                netif->last_oper = (uint8_t)temp_int;
                netif->ts = (uint32_t)gtimeCount1s * 100u; // 1/100 秒
            }
            *data = &temp_int;
            return ASN_INT;
        case 9: // ifLastChange：最近一次 ifOperStatus 变化时的 sysUpTime（1/100 秒）
            temp_int = netif->ts;
            *data = &temp_int;
            return ASN_SNMP_TIMETICKS;
        case 10: // ifInOctets
            temp_int = netif->mib2_counters.ifinoctets;
            *data = &temp_int;
            return ASN_SNMP_COUNTER;
        case 11: // ifInUcastPkts
            temp_int = netif->mib2_counters.ifinucastpkts;
            *data = &temp_int;
            return ASN_SNMP_COUNTER;
        case 12: // ifInNUcastPkts
            temp_int = netif->mib2_counters.ifinnucastpkts;
            *data = &temp_int;
            return ASN_SNMP_COUNTER;
        case 13: // ifInDiscards
            temp_int = netif->mib2_counters.ifindiscards;
            *data = &temp_int;
            return ASN_SNMP_COUNTER;
        case 14: // ifInErrors
            temp_int = netif->mib2_counters.ifinerrors;
            *data = &temp_int;
            return ASN_SNMP_COUNTER;
        case 15: // ifInUnknownProtos
            temp_int = netif->mib2_counters.ifinunknownprotos;
            *data = &temp_int;
            return ASN_SNMP_COUNTER;
        case 16: // ifOutOctets
            temp_int = netif->mib2_counters.ifoutoctets;
            *data = &temp_int;
            return ASN_SNMP_COUNTER;
        case 17: // ifOutUcastPkts
            temp_int = netif->mib2_counters.ifoutucastpkts;
            *data = &temp_int;
            return ASN_SNMP_COUNTER;
        case 18: // ifOutNUcastPkts
            temp_int = netif->mib2_counters.ifoutnucastpkts;
            *data = &temp_int;
            return ASN_SNMP_COUNTER;
        case 19: // ifOutDiscards
            temp_int = netif->mib2_counters.ifoutdiscards;
            *data = &temp_int;
            return ASN_SNMP_COUNTER;
        case 20: // ifOutErrors
            temp_int = netif->mib2_counters.ifouterrors;
            *data = &temp_int;
            return ASN_SNMP_COUNTER;
        case 21: // ifOutQLen
            temp_int = netif->mib2_counters.ifoutqlen;
            *data = &temp_int;
            return ASN_SNMP_GAUGE;
        case 22: // ifSpecific
            // RFC 1213：未知时返回 OBJECT IDENTIFIER { 0 0 }（不能返回计数器）
            *data = (void *)&ifSpecific_null_oid;
            return ASN_OID;
        default:
            return NO_SUCH_OBJECT;
        }
    }

    // *error = snmp_NO_SUCH_NAME;
    // return ASN_NULL;
    return NO_SUCH_INSTANCE;
}

struct etharp_entry *get_arp_entry(int index)
{
    int i;
    int j;
    struct etharp_entry *arp = arp_table;

    for (j = -1, i = 0; i < ARP_TABLE_SIZE; i++)
    {
        if (arp[i].state == ETHARP_STATE_STABLE)
        {
            j++;
            if (j == index)
                return &arp[i];
        }
    }
    return NULL;
}

int snmp_at(void **data, int *data_len, _oid *oid, int request_type, int data_type, void *data_in, int data_in_len, int *error)
{
    struct etharp_entry *arp;

    *error = snmp_NO_ERROR;

    // 1 2 3 4 5 6 7 8 9 A
    // 0 1 2 3 4 5 6 7 8 9
    // 1.3.6.1.2.1.3.1.1   atEntry
    // 1.3.6.1.2.1.3.1.1.1 atIfIndex
    // 1.3.6.1.2.1.3.1.1.2 atPhysAddress
    // 1.3.6.1.2.1.3.1.1.3 atNetAddress

    // 1.3.6.1.2.1.3                          .at
    // 1.3.6.1.2.1.3.1                        .at.atTable
    // 1.3.6.1.2.1.3.1.1                      .at.atTable.atEntry
    // 1.3.6.1.2.1.3.1.1.1                    .at.atTable.atEntry.atIfIndex
    // 1.3.6.1.2.1.3.1.1.2                    .at.atTable.atEntry.atPhysAddr
    // 1.3.6.1.2.1.3.1.1.3                    .at.atTable.atEntry.atNetAddress
    // 1.3.6.1.2.1.3.1.1.x.y                  x=1-3 y=index
    // 0 1 2 3 4 5 6 7 8 9 A

    if (request_type == SET_REQUEST_PDU)
    {
        *error = snmp_READ_ONLY;
        return ASN_NULL;
    }
    else if (request_type == GET_NEXT_REQUEST_PDU)
    {
        // 0 1 2 3 4 5 6  7       8       9 A
        // 1.3.6.1.2.1.3 .1      .1      .x.y
        //             at.atTable.atEntry.X.Y
        if (oid->len < 10)
        {
            oid->val[SNMP_BRANCH_OID_IDX] = 1;  // at.atTable
            oid->val[8] = 1;  // at.atTable.atEntry
            oid->val[9] = 1;  // at.atTable.atEntry.atIfIndex
            oid->val[10] = 1; // at.atTable.atEntry.atIfIndex.1
            oid->len = 11;
        }
        else if (oid->len > 11) // asking for something greater
        {
            // check if the next index is available
            if (get_arp_entry(oid->val[10]) == NULL) // nope
            {
                oid->val[9]++;    // get next table column
                oid->val[10] = 1; // set to first row
                oid->len = 11;
            }
            else // yep
            {
                oid->val[10]++;
                oid->len = 11;
            }
        }
        else if (get_arp_entry(oid->val[10]) == NULL) // check if next row is invalid
        {
            oid->val[9]++;
            oid->val[10] = 1;
            oid->len = 11;
        }
        else
        {
            oid->val[10]++;
            oid->len = 11;
        }
    }

    if (oid->len != 11)
    {
        // *error=snmp_NO_SUCH_NAME;
        // return ASN_NULL;
        return NO_SUCH_OBJECT;
    }

    arp = get_arp_entry(oid->val[10] - 1);
    if (arp == NULL)
    {
        // *error=snmp_NO_SUCH_NAME;
        // return ASN_NULL;
        return NO_SUCH_INSTANCE;
    }

    switch (oid->val[9])
    {
    case 1: // atEntry
        temp_int = oid->val[10];
        *data = &temp_int;
        return ASN_INT;
    case 2: // atPhysAddress
        memcpy(temp_str, arp->ethaddr, 6);
        *data = temp_str;
        *data_len = 6;
        return ASN_OCTET_STRING;
    case 3: // atNetAddress
        // IpAddress 是网络序（4 字节按 a.b.c.d），而 ipaddr 是小端 u32；
        // 直接 memcpy 会发出颠倒的地址（192.168.1.1 会变成 1.1.168.192）。
        {
            unsigned char *ipb = (unsigned char *)temp_str;
            ipb[0] = (unsigned char)(arp->ipaddr >> 24);
            ipb[1] = (unsigned char)(arp->ipaddr >> 16);
            ipb[2] = (unsigned char)(arp->ipaddr >> 8);
            ipb[3] = (unsigned char)(arp->ipaddr);
        }
        *data = temp_str;
        *data_len = 4;
        return ASN_SNMP_IPADDRESS;
    // case 4: // end of mib
    //     return END_OF_MIB_VIEW;
    default:
        // *error = snmp_NO_SUCH_NAME;
        // return ASN_NULL;
        return NO_SUCH_OBJECT;
    }
}

#ifdef USE_LWIP
int snmp_ip(void **data, int *data_len, _oid *oid, int request_type, int data_type, void *data_in, int data_in_len, int *error)
{
    struct netif *netif;
    *error = snmp_NO_ERROR;

    if (request_type == SET_REQUEST_PDU)
    {
        switch (oid->val[SNMP_BRANCH_OID_IDX])
        {
        case 1: // Contact
            temp_int = 2;
            *data = &temp_int;
            return ASN_INT;
        case 2: // OID
            temp_int = 255;
            *data = &temp_int;
            return ASN_INT;
        default:
            *error = snmp_NO_SUCH_NAME;
            return ASN_NULL;
        }
    }
    else if (request_type == GET_NEXT_REQUEST_PDU)
    {
        // 0 1 2 3 4 5 6 7  8 9
        // 1.3.6.1.2.1.4         .ip
        // 1.3.6.1.2.1.4.1 .0    .ip.ipForwarding
        // ...
        // 1.3.6.1.2.1.4.19.0    .ip.ipFragCreat
        // then table
        // 1.3.6.1.2.1.4.20      .ip.AddrTable
        // 1.3.6.1.2.1.4.20.1    .ip.AddrTable.ipAddrEntry
        // 1.3.6.1.2.1.4.20.1.x   .ip.AddrTable.ipAddrEntry.X

        // 0 1 2 3 4 5  6   7        8           9 A
        // 1.3.6.1.2.1 .4 .20       .1          .x.y
        //             .ip.AddrTable.ipAddrEntry.X.Y

        if (oid->len < 8) // setup for the first leaf elements
        {
            oid->val[SNMP_BRANCH_OID_IDX] = 1;
            oid->val[8] = 0;
            oid->len = 9;
        }
        else if (oid->val[SNMP_BRANCH_OID_IDX] < 19)
        {
            oid->val[SNMP_BRANCH_OID_IDX]++;
            oid->val[8] = 0;
            oid->len = 9;
        }
        else if (oid->val[SNMP_BRANCH_OID_IDX] == 19) // entering table
        {
            oid->val[SNMP_BRANCH_OID_IDX] = 20; // table
            oid->val[8] = 1;  // table_entry
            oid->val[9] = 1;  // column
            oid->val[10] = 1; // row
            oid->len = 11;
        }
        else if (oid->val[SNMP_BRANCH_OID_IDX] == 20) // in table
        {
            if (get_netif(oid->val[10]) == NULL) // no more rows
            {
                oid->val[9]++;
                oid->val[10] = 1;
                oid->len = 11;
            }
            else
            {
                oid->val[10]++;
                oid->len = 11;
            }
        }
        else
        {
            *error = snmp_NO_SUCH_NAME;
            return ASN_NULL;
        }
    }

    if (oid->len < 9)
    {
        *error = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }

    temp_int = 0;
    switch (oid->val[SNMP_BRANCH_OID_IDX])
    {
    case 1: // ipForwarding
#if IP_FORWARD
        temp_int = 1;
#else
        temp_int = 2;
#endif
        *data = &temp_int;
        return ASN_INT;
    case 2: // ipDefaultTTL
        temp_int = (unsigned int)IP_DEFAULT_TTL;
        *data = &temp_int;
        return ASN_INT;
    case 3: // ipInReceives
        *data = &lwip_stats.ip.recv;
        return ASN_SNMP_COUNTER;
    case 4: // ipInHdrErrors
        temp_int = lwip_stats.ip.chkerr +
                   lwip_stats.ip.lenerr +
                   lwip_stats.ip.proterr +
                   lwip_stats.ip.opterr +
                   lwip_stats.ip.err;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 5:                // ipInAddrErrors
        *data = &temp_int; // lwip_stats.ip.addrerr;
        return ASN_SNMP_COUNTER;
    case 6: // ipForwDatagrams
        *data = &lwip_stats.ip.fw;
        return ASN_SNMP_COUNTER;
    case 7: // ipInUnknownProtos
        *data = &lwip_stats.ip.proterr;
        return ASN_SNMP_COUNTER;
    case 8: // ipInDiscards
        *data = &lwip_stats.ip.memerr;
        return ASN_SNMP_COUNTER;
    case 9:                // ipInDelivers
        *data = &temp_int; // lwip_stats.ip.delivered;
        return ASN_SNMP_COUNTER;
    case 10:               // ipOutRequests
        *data = &temp_int; // lwip_stats.ip.outreq;
        return ASN_SNMP_COUNTER;
    case 11:               // ipOutDiscards
        *data = &temp_int; // lwip_stats.ip.outmemerr;
        return ASN_SNMP_COUNTER;
    case 12:               // ipOutNoRoutes
        *data = &temp_int; // lwip_stats.ip.outnoroute;
        return ASN_SNMP_COUNTER;
    case 13: // ipReasmTimeout
        temp_int = 0;
#if IP_REASSEMBLY
        temp_int = IP_REASS_MAXAGE;
#endif
        *data = &temp_int;
        return ASN_INT;
    case 14: // ipReasmReqds
        temp_int = 0;
#if (IP_REASSEMBLY || IP_FRAG)
        temp_int = lwip_stats.ip_frag.recv;
#endif
        *data = &temp_int;
        return ASN_SNMP_COUNTER;

    case 15: // ipReasmOKs
        temp_int = 0;
#if (IP_REASSEMBLY || IP_FRAG)
        temp_int = lwip_stats.ip_frag.fragasm;
#endif
        *data = &temp_int;
        return ASN_SNMP_COUNTER;

    case 16: // ipReasmFails
        temp_int = 0;
#if (IP_REASSEMBLY || IP_FRAG)
        temp_int = lwip_stats.ip_frag.err;
#endif
        *data = &temp_int;
        return ASN_SNMP_COUNTER;

    case 17: // ipFragsOKs
        temp_int = 0;
#if (IP_FRAG)
        temp_int = lwip_stats.ip_frag.xmit;
#endif
        *data = &temp_int;
        return ASN_SNMP_COUNTER;

    case 18: // ipFragFails
        // current LWIP implementation doesn't support not fragmenting
        // outgoing packets if IP_FRAG is enabled, so none fail
        temp_int = 0;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;

    case 19: // ipFragCreates
        temp_int = 0;
#if (IP_FRAG)
        temp_int = lwip_stats.ip_frag.xmit;
#endif
        *data = &temp_int;
        return ASN_SNMP_COUNTER;

    case 20: // ipAddrTable
        // 0 1 2 3 4 5 6  7 8 9
        // 1.3.6.1.2.1.4.20.1       ipAddrEntry      : SEQUENCE
        // 1.3.6.1.2.1.4.20.1.1     ipAdEntAddr      : IPAddress
        // 1.3.6.1.2.1.4.20.1.2     ipAdEntIfIndex   : INTEGER
        // 1.3.6.1.2.1.4.20.1.3     ipAdEntNetMask   : IpAddress
        // 1.3.6.1.2.1.4.20.1.4     ipAdEntBcastAddr : INTEGER
        if (oid->len != 11)
        {
            *error = snmp_NO_SUCH_NAME;
            return ASN_NULL;
        }
        netif = get_netif(oid->val[10] - 1);
        if (netif == NULL)
        {
            *error = snmp_NO_SUCH_NAME;
            return ASN_NULL;
        }
        switch (oid->val[9])
        {
        case 1: // ipAddrEntry
            memcpy(temp_str, &netif->ip_addr.u_addr.ip4.addr, 4);
            *data = temp_str;
            *data_len = 4;
            return ASN_SNMP_IPADDRESS;

        case 2:
            temp_int = oid->val[8];
            *data = &temp_int;
            return ASN_INT;

        case 3:
            memcpy(temp_str, &netif->netmask.u_addr.ip4.addr, 4);
            *data = temp_str;
            *data_len = 4;
            return ASN_SNMP_IPADDRESS;

        case 4:
            temp_int = 1;
            *data = &temp_int;
            return ASN_INT;

        default:
            *error = snmp_NO_SUCH_NAME;
            return ASN_NULL;
        }
    case 23: // ipRoutingDiscards
        // current LWIP implementation doesn't support not fragmenting
        // outgoing packets if IP_FRAG is enabled, so none fail
        temp_int = 0;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    default:
        *error = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }
}

int snmp_icmp(void **data, int *data_len, _oid *oid, int request_type, int data_type, void *data_in, int data_in_len, int *error)
{
    *error = snmp_NO_ERROR;

    if (request_type == SET_REQUEST_PDU)
    {
        *error = snmp_READ_ONLY;
        return ASN_NULL;
    }
    else if (request_type == GET_NEXT_REQUEST_PDU)
    {
        // this function owns every item from
        // 1.3.6.1.2.1.5

        // handle incrementing the oid
        // 0 1 2 3 4 5 6 7 8
        // 1 2 3 4 5 6 7 8 9
        // 1.3.6.1.2.1.5
        // 1.3.6.1.2.1.5.1.0
        // 1.3.6.1.2.1.5.2.0
        if (oid->len < 8)
        {
            oid->val[SNMP_BRANCH_OID_IDX] = 1;
            oid->val[8] = 0;
            oid->len = 9;
        }
        else
        {
            oid->val[SNMP_BRANCH_OID_IDX]++;
            oid->val[8] = 0;
            oid->len = 9;
        }
    }

    if ((oid->len != 9) && (oid->val[8] != 0))
    {
        *error = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }

    switch (oid->val[SNMP_BRANCH_OID_IDX])
    {
    case 1: // icmpInMsgs
        temp_int = lwip_stats.icmp.recv;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 2: // icmpInErrors
        temp_int = lwip_stats.icmp.err + lwip_stats.icmp.lenerr;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 3:           // icmpInDestUnreachs
        temp_int = 0; // lwip_stats.icmp.indestunreach;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 4:           // icmpInTimeExcds
        temp_int = 0; // lwip_stats.icmp.intimeexcds;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 5:           // icmpInParmProbs
        temp_int = 0; // lwip_stats.icmp.inparamprob;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 6:           // icmpInSrcQuenchs
        temp_int = 0; // lwip_stats.icmp.insrcquench;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 7:           // icmpInRedirects
        temp_int = 0; // lwip_stats.icmp.inredirects;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 8:           // icmpInEchos
        temp_int = 0; // lwip_stats.icmp.inecho;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 9:           // icmpInEchoReply
        temp_int = 0; // lwip_stats.icmp.inechoreply;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 10:          // icmpInTimestamps
        temp_int = 0; // lwip_stats.icmp.intimestamps;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 11:          // icmpInTimestampsReps
        temp_int = 0; // lwip_stats.icmp.intimestampreply;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 12:          // icmpInAddrMasks
        temp_int = 0; // lwip_stats.icmp.inaddrmasks;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 13:          // icmpInAddrMasksReps
        temp_int = 0; // lwip_stats.icmp.inaddrmaskreply;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 14: // icmpOutMsgs
        temp_int = lwip_stats.icmp.xmit;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 15: // icmpOutErrors
        temp_int = lwip_stats.icmp.err;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 16:          // icmpOutDestUnreachs
        temp_int = 0; // lwip_stats.icmp.outunreach;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 17:          // icmpOutTimeExcds
        temp_int = 0; // lwip_stats.icmp.outtimeexcds;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 18:          // icmpOutParamProbs
        temp_int = 0; // lwip_stats.icmp.outparamprobs;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 19:          // icmpOutSrcQuenchs
        temp_int = 0; // lwip_stats.icmp.outsrcquench;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 20:          // icmpOutRedirects
        temp_int = 0; // lwip_stats.icmp.outredirects;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 21:          // icmpOutEchos
        temp_int = 0; // lwip_stats.icmp.outecho;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 22: // icmpOutEchoReps
        temp_int = lwip_stats.icmp.xmit;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 23:          // icmpOutTimestamps
        temp_int = 0; // lwip_stats.icmp.outtimestamps;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 24:          // icmpOutTimestampReps
        temp_int = 0; // lwip_stats.icmp.outtimestampreply;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 25:          // icmpOutAddrMasks
        temp_int = 0; // lwip_stats.icmp.outaddrmasks;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 26:          // icmpOutAddrMaskReps
        temp_int = 0; // lwip_stats.icmp.outaddrmaskreply;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;

    default:
        *error = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }
}

struct tcp_pcb *get_tcp(int index)
{
    struct tcp_pcb *pcb;
    int i = 0;

    // check listening tcb's first
    for (pcb = tcp_listen_pcbs.pcbs; (i < index) && (pcb != NULL); i++, pcb = pcb->next)
        ;
    if (pcb != NULL)
        return pcb;
    // check active pcb's
    for (pcb = tcp_active_pcbs; (i < index) && (pcb != NULL); i++, pcb = pcb->next)
        ;
    if (pcb != NULL)
        return pcb;
    // check time-wait pcb's
    for (pcb = tcp_tw_pcbs; (i < index) && (pcb != NULL); i++, pcb = pcb->next)
        ;

    return pcb;
}

int snmp_tcp(void **data, int *data_len, _oid *oid, int request_type, int data_type, void *data_in, int data_in_len, int *error)
{
    struct tcp_pcb *pcb;

    *error = snmp_NO_ERROR;

    if (request_type == SET_REQUEST_PDU)
    {
        *error = snmp_READ_ONLY;
        return ASN_NULL;
    }
    else if (request_type == GET_NEXT_REQUEST_PDU)
    {
        // this function owns every item from
        // 1.3.6.1.2.1.6

        if (oid->len < 8) // setup for the first leaf elements
        {
            oid->val[SNMP_BRANCH_OID_IDX] = 1;
            oid->val[8] = 0;
            oid->len = 9;
        }
        else if (oid->val[SNMP_BRANCH_OID_IDX] < 12 || oid->val[SNMP_BRANCH_OID_IDX] == 14 || oid->val[SNMP_BRANCH_OID_IDX] == 15)
        {
            oid->val[SNMP_BRANCH_OID_IDX]++;
            oid->val[8] = 0;
            oid->len = 9;
        }
        else if (oid->val[SNMP_BRANCH_OID_IDX] == 12) // entering table
        {
            oid->val[SNMP_BRANCH_OID_IDX] = 13; // table
            oid->val[8] = 1;  // table_entry
            oid->val[9] = 1;  // column
            oid->val[10] = 1; // row
            oid->len = 11;
        }
        else if (oid->val[SNMP_BRANCH_OID_IDX] == 13) // in table
        {
            if (oid->len < 11)
            {
                oid->val[8] = 1;
                oid->val[9] = 1;
                oid->val[10] = 1;
                oid->len = 11;
            }
            else if (get_tcp(oid->val[10]) == NULL) // no more rows
            {
                if (oid->val[9] < 5)
                {
                    oid->val[9]++;
                    oid->val[10] = 1;
                    oid->len = 11;
                }
                else // Exit the table
                {
                    oid->val[SNMP_BRANCH_OID_IDX]++;
                    oid->val[8] = 0;
                    oid->len = 9;
                }
            }
            else
            {
                oid->val[10]++;
                oid->len = 11;
            }
        }
        else
        {
            *error = snmp_NO_SUCH_NAME;
            return ASN_NULL;
        }
    }

    switch (oid->val[SNMP_BRANCH_OID_IDX])
    {
    case 1:           // tcpRtoAlgorithm
        temp_int = 4; // van jacobson's algorithm
        *data = &temp_int;
        return ASN_INT;
    case 2:              // tcpRtoMin
        temp_int = 1000; // not sure just yet
        *data = &temp_int;
        return ASN_INT;
    case 3:              // tcpRtoMax
        temp_int = 6000; // not sure just yet
        *data = &temp_int;
        return ASN_INT;
    case 4: // tcpMaxConn
        temp_int = MEMP_NUM_TCP_PCB;
        *data = &temp_int;
        return ASN_INT;
    case 5:           // tcpActiveOpens
        temp_int = 0; // lwip_stats.tcp.activeopens;
        *data = &temp_int;
        return ASN_INT;
    case 6:           // tcpPassiveOpens
        temp_int = 0; // lwip_stats.tcp.passiveopens;
        *data = &temp_int;
        return ASN_INT;
    case 7:           // tcpAttemptFails
        temp_int = 0; // lwip_stats.tcp.attemptfails;
        *data = &temp_int;
        return ASN_INT;
    case 8:           // tcpEstabResets
        temp_int = 0; // lwip_stats.tcp.estabresets;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 9: // tcpCurrEstab
        temp_int = 0;
        for (pcb = tcp_active_pcbs; pcb != NULL; pcb = pcb->next)
        {
            if ((pcb->state == ESTABLISHED) || (pcb->state == CLOSE_WAIT))
                temp_int++;
        }
        *data = &temp_int;
        return ASN_SNMP_GAUGE;
    case 10: // tcpInSegs
        temp_int = lwip_stats.tcp.recv;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 11: // tcpOutSegs
        temp_int = lwip_stats.tcp.xmit;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 12:          // tcpRetransSegs
        temp_int = 0; // lwip_stats.tcp.retransmit;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 13: // tcpConnTable
        // 0 1 2 3 4 5 6  7 8 9
        // 1.3.6.1.2.1.6.13.1       tcpConnEntry
        // 1.3.6.1.2.1.6.13.1.1     tcpConnState
        // 1.3.6.1.2.1.6.13.1.2     tcpConnLocalAddress
        // 1.3.6.1.2.1.6.13.1.3     tcpConnLocalPort
        // 1.3.6.1.2.1.6.13.1.4     tcpConnRemoteAddress
        // 1.3.6.1.2.1.6.13.1.5     tcpConnRemotePort
        if (oid->len != 11)
        {
            *error = snmp_NO_SUCH_NAME;
            return ASN_NULL;
        }
        pcb = get_tcp(oid->val[10] - 1);
        if (pcb == NULL)
        {
            *error = snmp_NO_SUCH_NAME;
            return ASN_NULL;
        }
        switch (oid->val[9])
        {
        case 1: // tcpConnState
            temp_int = pcb->state;
            *data = &temp_int;
            return ASN_INT;
        case 2: // tcpConnLocalAddress
            memcpy(temp_str, &pcb->local_ip.u_addr.ip4.addr, 4);
            *data = temp_str;
            return ASN_SNMP_IPADDRESS;
        case 3: // tcpConnLocalPort
            temp_int = pcb->local_port;
            *data = &temp_int;
            return ASN_INT;
        case 4: // tcpConnRemoteAddress
            memcpy(temp_str, &pcb->remote_ip.u_addr.ip4.addr, 4);
            *data = temp_str;
            return ASN_SNMP_IPADDRESS;
        case 5: // tcpConnRemotePort
            temp_int = pcb->remote_port;
            *data = &temp_int;
            return ASN_INT;
        }
    case 14: // tcpInErrors
        temp_int = 0;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 15: // tcpOutRst
        temp_int = 0;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    default:
        *error = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }
}

int snmp_udp(void **data, int *data_len, _oid *oid, int request_type, int data_type, void *data_in, int data_in_len, int *error)
{
    *error = snmp_NO_ERROR;

    if (request_type == SET_REQUEST_PDU)
    {
        *error = snmp_READ_ONLY;
        return ASN_NULL;
    }
    else if (request_type == GET_NEXT_REQUEST_PDU)
    {
        // this function owns every item from
        // 1.3.6.1.2.1.7

        // handle incrementing the oid
        // 0 1 2 3 4 5 6 7 8
        // 1 2 3 4 5 6 7 8 9
        // 1.3.6.1.2.1.7
        // 1.3.6.1.2.1.7.1.0
        // 1.3.6.1.2.1.7.2.0
        if (oid->len < 8)
        {
            oid->val[SNMP_BRANCH_OID_IDX] = 1;
            oid->val[8] = 0;
            oid->len = 9;
        }
        else
        {
            oid->val[SNMP_BRANCH_OID_IDX]++;
            oid->val[8] = 0;
            oid->len = 9;
        }
    }

    if ((oid->len != 9) && (oid->val[8] != 0))
    {
        *error = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }

    switch (oid->val[SNMP_BRANCH_OID_IDX])
    {
    case 1: // udpInDatagrams
        temp_int = lwip_stats.udp.recv;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 2:           // udpNoPorts
        temp_int = 0; // lwip_stats.udp.noport;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 3: // udpInErrors
        temp_int = lwip_stats.udp.err;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 4: // udpOutDatagrams
        temp_int = lwip_stats.udp.xmit;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    default:
        *error = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }
}

int snmp_egp(void **data, int *data_len, _oid *oid, int request_type, int data_type, void *data_in, int data_in_len, int *error)
{
    *error = snmp_NO_ERROR;

    if (request_type == SET_REQUEST_PDU)
    {
        *error = snmp_READ_ONLY;
        return ASN_NULL;
    }
    else if (request_type == GET_NEXT_REQUEST_PDU)
    {
        // this function owns every item from
        // 1.3.6.1.2.1.1

        // handle incrementing the oid
        // 0 1 2 3 4 5 6 7 8
        // 1 2 3 4 5 6 7 8 9
        // 1.3.6.1.2.1.1
        // 1.3.6.1.2.1.1.1.0  description
        // 1.3.6.1.2.1.1.2.0
        if (oid->len < 8)
        {
            oid->val[SNMP_BRANCH_OID_IDX] = 1;
            oid->val[8] = 0;
            oid->len = 9;
        }
        else
        {
            oid->val[SNMP_BRANCH_OID_IDX]++;
            oid->val[8] = 0;
            oid->len = 9;
        }
    }

    if ((oid->len != 9) && (oid->val[8] != 0))
    {
        *error = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }

    switch (oid->val[SNMP_BRANCH_OID_IDX])
    {
        /*
            case 1:
                temp_int=0;
                *data=&temp_int;
                return ASN_SNMP_COUNTER;
            case 2:
                temp_int=0;
                *data=&temp_int;
                return ASN_SNMP_COUNTER;
            case 3:
                temp_int=0;
                *data=&temp_int;
                return ASN_SNMP_COUNTER;
            case 4:
                temp_int=0;
                *data=&temp_int;
                return ASN_SNMP_COUNTER;
            case 6:
                temp_int=0;
                *data=&temp_int;
                return ASN_INT;
                */
    default:
        *error = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }
}

int snmp_null(void **data, int *data_len, _oid *oid, int request_type, int data_type, void *data_in, int data_in_len, int *error)
{
    *error = snmp_NO_ERROR;

    if (request_type == SET_REQUEST_PDU)
    {
        *error = snmp_READ_ONLY;
        return ASN_NULL;
    }
    else if (request_type == GET_NEXT_REQUEST_PDU)
    {
        // this function owns every item from
        // 1.3.6.1.2.1.1

        // handle incrementing the oid
        // 0 1 2 3 4 5 6 7 8
        // 1 2 3 4 5 6 7 8 9
        // 1.3.6.1.2.1.1
        // 1.3.6.1.2.1.1.1.0  description
        // 1.3.6.1.2.1.1.2.0
        if (oid->len < 8)
        {
            oid->val[SNMP_BRANCH_OID_IDX] = 1;
            oid->val[8] = 0;
            oid->len = 9;
        }
        else
        {
            oid->val[SNMP_BRANCH_OID_IDX]++;
            oid->val[8] = 0;
            oid->len = 9;
        }
    }

    if ((oid->len != 9) && (oid->val[8] != 0))
    {
        *error = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }

    switch (oid->val[SNMP_BRANCH_OID_IDX])
    {
    default:
        *error = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }
}

int snmp_transmission(void **data, int *data_len, _oid *oid, int request_type, int data_type, void *data_in, int data_in_len, int *error)
{
    *error = snmp_NO_ERROR;

    if (request_type == SET_REQUEST_PDU)
    {
        *error = snmp_READ_ONLY;
        return ASN_NULL;
    }
    else if (request_type == GET_NEXT_REQUEST_PDU)
    {
        // this function owns every item from
        // 1.3.6.1.2.1.1

        // handle incrementing the oid
        // 0 1 2 3 4 5 6 7 8
        // 1 2 3 4 5 6 7 8 9
        // 1.3.6.1.2.1.1
        // 1.3.6.1.2.1.1.1.0  description
        // 1.3.6.1.2.1.1.2.0
        if (oid->len < 8)
        {
            oid->val[SNMP_BRANCH_OID_IDX] = 1;
            oid->val[8] = 0;
            oid->len = 9;
        }
        else
        {
            oid->val[SNMP_BRANCH_OID_IDX]++;
            oid->val[8] = 0;
            oid->len = 9;
        }
    }

    if ((oid->len != 9) && (oid->val[8] != 0))
    {
        *error = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }

    switch (oid->val[SNMP_BRANCH_OID_IDX])
    {
    default:
        *error = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }
}

#endif // USE_LWIP 结束：下面 snmp_snmp 只用 snmp_stats，与 lwip 无关，必须参与编译

int snmp_snmp(void **data, int *data_len, _oid *oid, int request_type, int data_type, void *data_in, int data_in_len, int *error)
{
    *error = snmp_NO_ERROR;

    if (request_type == SET_REQUEST_PDU)
    {
        switch (oid->val[SNMP_BRANCH_OID_IDX])
        {
        case 30: // snmpEnableAuthenTraps : INTEGER { enabled(1), disabled(2) }，可读写
            // 原实现只回了个 0、什么都不存 —— SET 名义成功却不生效（静默失效）
            if (snmp_parameters.users[snmp_parameters.current_user_index].user_level != USER_LEVEL_READ_WRITE)
            {
                *error = snmp_NO_ACCESS;
                return ASN_NULL;
            }
            {
                int v = 0;
                if (set_int(data, data_len, &v, data_in, data_in_len, data_type, error) == ASN_NULL)
                    return ASN_NULL;
                if ((v != 1) && (v != 2))
                {
                    *error = snmp_BAD_VALUE;   // 只接受 enabled(1) / disabled(2)
                    return ASN_NULL;
                }
                // 11.30 只控制"认证失败 trap"（RFC 3418），不再兼作全局 trap 总开关
                snmp_parameters.authen_traps_enabled = (v == 1) ? 1 : 0;
                temp_int = v;
            }
            *data = &temp_int;
            return ASN_INT;
        default:
            *error = snmp_NO_SUCH_NAME;
            return ASN_NULL;
        }
    }
    else if (request_type == GET_NEXT_REQUEST_PDU)
    {
        // this function owns every item from
        // 1.3.6.1.2.1.1

        // handle incrementing the oid
        // 0 1 2 3 4 5 6 7 8
        // 1 2 3 4 5 6 7 8 9
        // 1.3.6.1.2.1.1
        // 1.3.6.1.2.1.1.1.0  description
        // 1.3.6.1.2.1.1.2.0
        if (oid->len < 8)
        {
            oid->val[SNMP_BRANCH_OID_IDX] = 1;
            oid->val[8] = 0;
            oid->len = 9;
        }
        else
        {
            oid->val[SNMP_BRANCH_OID_IDX]++;
            if (oid->val[SNMP_BRANCH_OID_IDX] == 7 || oid->val[SNMP_BRANCH_OID_IDX] == 23) // Skip these OIDs as they are unused
            {
                oid->val[SNMP_BRANCH_OID_IDX]++;
            }
            oid->val[8] = 0;
            oid->len = 9;
        }
    }

    if ((oid->len != 9) && (oid->val[8] != 0))
    {
        *error = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }

    switch (oid->val[SNMP_BRANCH_OID_IDX])
    {
    case 1: // In Pkts (current)
        temp_int = snmp_stats->in.packets;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 2: // Out Pkts (obsolete)
        temp_int = snmp_stats->out.packets;
        ;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 3: // In Bad Versions
        temp_int = snmp_stats->badVersions;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 4: // In bad community names
        temp_int = snmp_stats->badCommunityNames;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 5: // In bad community uses
        temp_int = snmp_stats->badCommunityUses;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 6: // In ASN Parse errors
        temp_int = snmp_stats->asnParseErrs;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 7: // Not defined in RFC
        temp_int = 0;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 8: // In Too bigs
        temp_int = snmp_stats->in.tooBigs;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 9: // In no such names
        temp_int = snmp_stats->in.noSuchNames;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 10: // In bad values
        temp_int = snmp_stats->in.badValues;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 11: // In Read Onlys
        temp_int = snmp_stats->in.readOnlys;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 12: // In Gen Errs
        temp_int = snmp_stats->in.generalErrors;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 13: // In total Req Vars（本工程未统计，恒 0）
        temp_int = 0;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 14: // In total Set vars（本工程未统计，恒 0）
        temp_int = 0;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 15: // InGetRequests
        temp_int = snmp_stats->in.getRequests;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 16: // In GetNexts
        temp_int = snmp_stats->in.getNexts;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 17: // In Set requests
        temp_int = snmp_stats->in.setRequests;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 18: // In Get Responses
        temp_int = snmp_stats->in.getResponses;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 19: // SNMP traps in
        temp_int = snmp_stats->in.traps;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 20: // Out too bigs
        temp_int = snmp_stats->out.tooBigs;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 21: // Out No Such Names
        temp_int = snmp_stats->out.noSuchNames;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 22: // Out bad values
        temp_int = snmp_stats->out.badValues;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 23: // Not defined
        temp_int = 0;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 24: // Out General Errors
        temp_int = snmp_stats->out.generalErrors;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 25: // Out Get Requests
        temp_int = snmp_stats->out.getRequests;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 26: // Out Get Nexts
        temp_int = snmp_stats->out.getNexts;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 27: // Out Set Requests
        temp_int = snmp_stats->out.setRequests;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 28: // Out Get Responses
        temp_int = snmp_stats->out.getResponses;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 29: // Out SNMP traps
        temp_int = snmp_stats->out.traps;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 30: // snmpEnableAuthenTraps : INTEGER { enabled(1), disabled(2) }（RFC 3418）
        // RFC 3418 里此对象只决定"认证失败 trap"是否发送，与业务告警 trap 无关。
        // 原来它读写 traps_enabled（全局总开关），导致置 disabled(2) 会把业务告警 trap
        // 一起停掉；现在改读写 authen_traps_enabled，语义与 RFC 对齐。
        temp_int = snmp_parameters.authen_traps_enabled ? 1 : 2;
        *data = &temp_int;
        return ASN_INT;
    case 31: // SNMP silent drops
        temp_int = snmp_stats->silentDrops;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    case 32: // SNMP Proxy Drops
        temp_int = snmp_stats->proxyDrops;
        *data = &temp_int;
        return ASN_SNMP_COUNTER;
    default:
        // 未实现的叶子：返回 v2 noSuchObject（err-status 保持 0，与其它组行为一致）；
        // GET_NEXT 时让 rfc_1066_handler 的循环继续向后查找，而不是以 NULL 中断遍历
        return NO_SUCH_OBJECT;
    }
}

// 未实现的 MIB-2 组：一律返回 v2 noSuchObject（不置 error，err-status 保持 0）。
// 行为与"该组原本未注册"完全一致；GET_NEXT 时由 rfc_1066_handler 的循环继续向后查找。
static int snmp_null_group(void **data, int *data_len, _oid *oid, int request_type, int data_type, void *data_in, int data_in_len, int *error)
{
    (void)data; (void)data_len; (void)oid; (void)request_type; (void)data_type;
    (void)data_in; (void)data_in_len; (void)error;
    return NO_SUCH_OBJECT;
}

// 数组下标 = (MIB-2 组号 - 1)。本次仅启用 1(system)/2(interfaces)/3(at)/11(snmp)，
// 其余保持占位，对外行为与改动前返回 noSuchObject 一致。
snmp_request rfc_1066_handlers[] = {
    snmp_sys,        // 1  system
    snmp_interface,  // 2  interfaces
    snmp_null_group, // 3  at           (RFC1213 已废弃该组；原为硬编码假 ARP 数据，改为不实现)
    snmp_null_group, // 4  ip           (snmp_ip 依赖 lwip，本次未启用)
    snmp_null_group, // 5  icmp
    snmp_null_group, // 6  tcp
    snmp_null_group, // 7  udp
    snmp_null_group, // 8  egp
    snmp_null_group, // 9  cmot
    snmp_null_group, // 10 transmission
    snmp_snmp        // 11 snmp    <- 本次启用：1.3.6.1.2.1.11.x 统计计数器
};

int rfc_1066_handler(void **data, int *data_len, _oid *oid, int request_type, int data_type, void *data_in, int data_in_len, int *error)
{
    int reply;

    if (snmp_parameters.users[snmp_parameters.current_user_index].user_level == USER_LEVEL_NONE)
    {
        *error = snmp_NO_ACCESS;
        return ASN_NULL;
    }
    //// debug_printf("rfc_1066_handler called with :");
    // print_oid(oid);

    // 1 2 3 4 5 6 7   Length
    // 0 1 2 3 4 5 6   val[x]
    // 1.3.6.1.2.1     RFC 1066
    // 1.3.6.1.2.1.1   system
    // 1.3.6.1.2.1.2   interface
    // 1.3.6.1.2.1.3   at
    //  ...

    if (request_type == GET_NEXT_REQUEST_PDU) // find next
    {
        if (oid->len == 6) // start of this tree, add element for next branch
        {
            oid->val[6] = 1; // set to first element in the tree
            oid->len = 7;
        }

        while ((oid->val[6] - 1) < (sizeof(rfc_1066_handlers) / sizeof(snmp_request)))
        {
            // request this handler for it's get_next, it might not be in this branch
            reply = rfc_1066_handlers[oid->val[6] - 1](data, data_len, oid, request_type, data_type, data_in, data_in_len, error);

            // if this current branch doesn't have it, go up one
            // if (*error==snmp_NO_SUCH_NAME)
            // {
            //     oid->val[6]++;
            //     oid->len=7;
            // }
            // GETNEXT：本组没有"下一个对象"时继续往后找。
            // NO_SUCH_INSTANCE 也必须继续——例如接口表为空时 snmp_interface
            // 会返回它，旧代码直接把它当结果发出去，NMS 会认为 walk 到此结束。
            if (reply == NO_SUCH_OBJECT || reply == NO_SUCH_INSTANCE)
            {
                oid->val[6]++;
                oid->len = 7;
                *error = snmp_NO_ERROR; // 清掉上一组可能留下的错误码
            }
            else
            {
                return reply;
            }
        }

        // *error=snmp_NO_SUCH_NAME;
        // return ASN_NULL;
        return NO_SUCH_OBJECT;
    }

    if (oid->val[6] > (sizeof(rfc_1066_handlers) / sizeof(snmp_request)) || oid->val[6] == 0)
    {
        // *error=snmp_NO_SUCH_NAME;
        // return ASN_NULL;
        return NO_SUCH_OBJECT;
    }
    return rfc_1066_handlers[oid->val[6] - 1](data, data_len, oid, request_type, data_type, data_in, data_in_len, error);
}

void rfc_1066_init(void)
{
    netif_create_examples();
    // at 组（ARP 表）已废弃、不再实现，这里不再填充示例条目。
    // 原实现硬编码 2 条假记录（MAC 00:11:22:33:44:55 / 10:21:32:43:54:65，
    // IP 192.168.1.1 / 192.168.1.2），会让 NMS 看到两个不存在的邻居，
    // 且 atIfIndex 还会指向并不存在的 2 号接口 —— 比空表更糟。
    memset(arp_table, 0, sizeof(arp_table));

    mib_register((void *)&rfc_1066_mib);
}
/***   End Of File   ***/
