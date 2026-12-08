#ifndef RFC_1066_H
#define RFC_1066_H

#include <stdint.h>
#include "./core/snmp.h"

// 系统站点信息结构体
typedef struct
{
    char sys_contact[256];  // 系统联系人
    char sys_name[256];     // 系统名称
    char sys_location[256]; // 系统位置
} site_info_t;

extern site_info_t *site_info; // 全局站点信息指针
void save_site_info(void);     // 保存站点信息的函数声明
// extern uint32_t uptime_sec;  // 系统运行时间(秒)

// 网络接口信息结构体
struct netif
{
    char name[8];        // 接口名称，如 "eth0"（原为[2]：strcpy 越界且 strlen 无终止符）
    uint8_t link_type;   // 链路类型
    uint32_t mtu;        // 最大传输单元
    uint32_t link_speed; // 链路速度
    uint32_t ts;         // ifLastChange：最近一次 ifOperStatus 变化时的 sysUpTime（1/100 秒）
    uint8_t  last_oper;  // 上一次 ifOperStatus 取值；仅在状态变化时刷新 ts
    uint8_t hwaddr[6];   // 硬件地址(MAC地址)

    // 为支持 MIB-2 接口组而添加的计数器
    struct
    {
        uint32_t ifinoctets;        // 接收字节数
        uint32_t ifoutoctets;       // 发送字节数
        uint32_t ifinucastpkts;     // 接收到的单播包
        uint32_t ifoutucastpkts;    // 发送的单播包
        uint32_t ifindiscards;      // 接收丢弃包数
        uint32_t ifoutdiscards;     // 发送丢弃包数
        uint32_t ifinerrors;        // 接收错误数
        uint32_t ifouterrors;       // 发送错误数
        uint32_t ifinnucastpkts;    // 接收的非单播包
        uint32_t ifoutnucastpkts;   // 发送的非单播包
        uint32_t ifinunknownprotos; // 未知协议数据包
        uint32_t ifoutqlen;         // 发送队列长度
    } mib2_counters;

    // 用于链表连接的指针
    struct netif *next;
};

// ARP表项结构体
struct etharp_entry
{
    uint8_t state;      // ARP表项状态
    uint8_t ethaddr[6]; // MAC地址
    uint32_t ipaddr;    // IP地址
};

#define ARP_TABLE_SIZE 10

#define ETHARP_STATE_STABLE 1

extern _snmp_params snmp_parameters;

int netif_is_up(struct netif *netif);

int netif_is_link_up(struct netif *netif);

// ifLastChange 用的链路状态采样：由 SNMP 任务周期调用（SNMP::OnTick() 开头），
// 必须早于 OnTick() 里"链路断则 return"的分支，否则断线期间采不到样。
// link_up：调用方用**同一次** getPHYCFGR() 读数传入（1=link up），
//          避免在 SNMP 任务的高频循环里重复读 SPI。
// 副作用：检测到变化时刷新 ifLastChange，并触发 linkUp / linkDown 标准 trap
//        （经 snmp_notify_link_change() 入队，见 SnmpTask.cpp）。
void netif_poll_link_state(int link_up);

// ---- MIB-2 接口计数器累加接口（ifTable 的 10/11/13/14/16/17/20 列）-----------
// 起因：mib2_counters 此前"只被读、从未被写"，导致 ifInOctets/ifOutOctets 等
//       13 个计数器恒为 0，NMS 的接口流量监控完全失效。
// 现在由 W5500 收发路径（SNMP/src/network/w5500_network_interface.c）回调累加。
// 计数口径：socket 缓冲区里取到的 IP 载荷字节数，不含以太帧头/CRC —— 与 RFC 2863
//           "含成帧字符"的口径略有差异，是嵌入式 W5500 方案的通行近似做法。
void snmp_if_count_rx(int bytes);    // bytes>0: ifInOctets/ifInUcastPkts；bytes<=0: ifInErrors
void snmp_if_count_tx(int bytes);    // bytes>0: ifOutOctets/ifOutUcastPkts；bytes<=0: ifOutErrors
void snmp_if_count_rx_discard(void); // 接收缓冲区不足、本次读取会被截断时调用 → ifInDiscards

void rfc_1066_init(void);

#endif
/***   End Of File   ***/
