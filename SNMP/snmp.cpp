#include "snmp.h"

#include "w5500.h"
#include <stdio.h>
#include <string.h>
#include "socket.h"


SNMP::SNMP()
{
    m_sock = SOCK_SNMP_V3;  // 固定SNMP使用的socket
    m_state = SOCK_CLOSED;
}

// ==============================================
// SNMP 主状态机 OnTick
// 与 TCP OnTick 格式 100% 统一
// ==============================================
void SNMP::OnTick(uint16_t port)
{
    uint8_t ch = m_sock;
    uint8_t state = getSn_SR(ch);

    // 网线检测
    if (!(getPHYCFGR() & 0x01))
    {
        if (state != SOCK_CLOSED)
        {
            close(ch);
        }
        return;
    }

    switch (state)
    {
        case SOCK_CLOSED:
            // 创建UDP Socket
            socket(ch, Sn_MR_UDP, port, 0x00);
            break;

        case SOCK_UDP:
        {
            // 读取接收数据长度
            uint16_t rx_len = getSn_RX_RSR(ch);

            if (rx_len > 0)
            {
                uint32_t remote_ip;
                uint16_t remote_port;

                // 防止溢出
                if (rx_len > SNMPV3_BUF_MAX)
                    rx_len = SNMPV3_BUF_MAX;

                // 1. 接收数据
               // recvfrom(ch, m_rx_buf, rx_len, remote_ip, &remote_port);

                // 2. 处理SNMP报文（同步处理）
                uint16_t out_len = snmp_process(m_rx_buf, rx_len, m_rx_buf);

                // 3. 回复响应
                if (out_len > 0 && out_len <= SNMPV3_BUF_MAX)
                {
                  //  sendto(ch, m_rx_buf, out_len, remote_ip, remote_port);
                }
            }
            break;
        }

        default:
            // 异常状态重置
            close(ch);
            break;
    }
}

// ==============================================
// SNMP 业务处理函数（你原来的逻辑，外部实现）
// ==============================================
uint16_t SNMP::snmp_process(uint8_t *data, uint16_t len, uint8_t *out_data)
{
    // ==============================
    // 在这里放你原来的 snmp_process 代码
    // ==============================
    return 0;
}