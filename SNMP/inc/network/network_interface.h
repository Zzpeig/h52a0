#ifndef _NETWORK_INTERFACE_H
#define _NETWORK_INTERFACE_H

#include <stdint.h>

/* 套接字状态（与底层 W5500 状态编码等值的抽象，上层只用这些，不碰具体寄存器） */
#define NET_SOCK_CLOSED  0x00
#define NET_SOCK_UDP     0x22

typedef struct
{
    int (*init)(uint8_t socket, uint16_t port);
    int (*receive)(uint8_t socket, uint8_t *buffer, uint16_t len, uint8_t *remote_ip, uint16_t *remote_port);
    int (*send)(uint8_t socket, uint8_t *buffer, uint16_t len, uint8_t *remote_ip, uint16_t remote_port);
    int (*is_connected)(uint8_t socket);
    int (*is_link_up)(void);                                    // 链路检测
    int (*check_network_status)(uint8_t socket, uint16_t port); // 统一网络状态检查
	  int  (* ckeck_reset)(void);
    /* 收口新增：让上层（SNMP 任务）彻底不碰 W5500 寄存器 */
    int (*open)(uint8_t socket, uint16_t port);   // 创建 UDP 监听 socket（内部 socket(Sn_MR_UDP)）
    int (*close)(uint8_t socket);                 // 关闭 socket
    int (*poll_state)(uint8_t socket);            // 返回 NET_SOCK_* 状态（getSn_SR）
    int (*rx_pending)(uint8_t socket);            // 返回接收缓冲可读字节数（getSn_RX_RSR）
    int (*get_eth_mac)(uint8_t *out_mac);         // 读取本机 MAC（getSHAR），用于生成 engineID
    const char *name;
} network_interface_t;

#endif // _NETWORK_INTERFACE_H
