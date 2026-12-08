#include "./network/network_interface.h"
#include "BSP/NET/w5500.h"
#include "BSP/NET/socket.h"
#include "./mib/rfc_1066.h"   // snmp_if_count_rx/tx/rx_discard：维护 MIB-2 接口计数器

//#include "FreeRTOS.h"
//#include "task.h"  // 临界区必须的头文件

#define PHYCFGR_LNK_ON 0x01 // Link up status bit
#define MAX_RETRY 3

static int w5500_init(uint8_t sock, uint16_t port)
{
    return socket(sock, Sn_MR_UDP, port, 0);
}

static int w5500_receive(uint8_t sock, uint8_t *buffer, uint16_t len, uint8_t *remote_ip, uint16_t *remote_port)
{
	
	
    uint16_t available = getSn_RX_RSR(sock);
	
    if (available > 0)
    {
			 // 进入临界区：整个收包过程不被任务打断
       // taskENTER_CRITICAL();
          if (len > available)
            len = available;
				    int ret = recvfrom(sock, buffer, len, remote_ip, remote_port);
				  // 退出临界区
      //  taskEXIT_CRITICAL();
        // recvfrom 返回的是【报文真实长度】（socket.c:395）。若它大于本次读取上限 len，
        // 说明报文超长：驱动已只拷贝 len 字节、并按真实长度丢弃了整包。
        // 这里计一次 ifInDiscards，且不把截断后的报文交给上层解析。
        if (ret > (int)len)
        {
            snmp_if_count_rx_discard();
            return 0;
        }
        snmp_if_count_rx(ret);
        return ret;
    }
			
    return 0;
}

static int w5500_send(uint8_t sock, uint8_t *buffer, uint16_t len, uint8_t *remote_ip, uint16_t remote_port)
{

	   
	  int ret = sendto(sock, buffer, len, remote_ip, remote_port);
	
    snmp_if_count_tx(ret);

    return ret;
}

static int w5500_is_connected(uint8_t sock)
{
    return (getSn_SR(sock) != SOCK_CLOSED);
}

static int w5500_is_link_up(void)
{
    // 检测PHY链接状态
    return (getPHYCFGR() & PHYCFGR_LNK_ON);
}

// 检查 W5500 是否复位
static int W5500_Check_Reset(void)
{
    uint8_t ip[4];
    
    // 读取 W5500 自身IP寄存器
    ip[0] = IINCHIP_READ(SIPR0);  
    ip[1] = IINCHIP_READ(SIPR1);
    ip[2] = IINCHIP_READ(SIPR2);
    ip[3] = IINCHIP_READ(SIPR3);

    // 判断：如果IP全0 → 复位了
    if( ip[0]==0 && ip[1]==0 && ip[2]==0 && ip[3]==0 )
    {
			  ReSetW55000();
        return 1; // 复位了
    }
    else
    {
        return 0; // 正常
    }
}


// 统一网络状态检查函数
static int w5500_check_network_status(uint8_t sock, uint16_t port)
{
    // 首先检查物理链路状态
    if (!w5500_is_link_up())
    {
        // 链路断开
        return -1;
    }

		
		int ret = W5500_Check_Reset();
    // 然后检查socket连接状态
    if (!w5500_is_connected(sock))
    {
        // 重新初始化socket
        if (socket(sock, Sn_MR_UDP, port, 0))
        {
            return 0; // 重新初始化成功
        }
        else
        {
            return -2; // 重新初始化失败
        }
    }

    return 0; // 网络状态正常
}


static int w5500_open(uint8_t sock, uint16_t port)
{
    return socket(sock, Sn_MR_UDP, port, 0);
}

static int w5500_close(uint8_t sock)
{
    close(sock);
    return 0;
}

static int w5500_poll_state(uint8_t sock)
{
    return getSn_SR(sock);
}

static int w5500_rx_pending(uint8_t sock)
{
    return getSn_RX_RSR(sock);
}

static int w5500_get_eth_mac(uint8_t *out_mac)
{
    getSHAR(out_mac);
    return 0;
}

const network_interface_t w5500_network_interface = {
    .init = w5500_init,
    .receive = w5500_receive,
    .send = w5500_send,
    .is_connected = w5500_is_connected,
    .is_link_up = w5500_is_link_up,
    .check_network_status = w5500_check_network_status,
	  .ckeck_reset = W5500_Check_Reset,
    .open = w5500_open,
    .close = w5500_close,
    .poll_state = w5500_poll_state,
    .rx_pending = w5500_rx_pending,
    .get_eth_mac = w5500_get_eth_mac,
    .name = "W5500"};

		
static unsigned int my_rand_seed = 0x12345678;

int rand(void)
{
    // 标准线性同余随机算法（完全不依赖任何库）
    my_rand_seed = my_rand_seed * 1103515245 + 12345;
    return (unsigned int)(my_rand_seed / 65536) % 32768;
}

void srand(unsigned int seed)
{
    my_rand_seed = seed;
}
