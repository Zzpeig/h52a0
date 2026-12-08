#ifndef __SNMP_H
#define __SNMP_H

#include <stdint.h>

// 配置
#define SNMPV3_BUF_MAX    512    // 与你原来保持一致
//#define SOCK_SNMP_V3      3      // 固定 Socket 号

class SNMP
{
public:
    // 构造函数
    SNMP();

    // 【核心】OnTick 轮询函数（和你的TCP风格完全一样）
    void     OnTick(uint16_t port);

    // 外部实现的 SNMP 处理函数
    uint16_t snmp_process(uint8_t *data, uint16_t len, uint8_t *out_data);

private:
    // 私有成员（状态、缓存）
    uint8_t  m_sock;
    uint8_t  m_state;
    uint8_t  m_rx_buf[SNMPV3_BUF_MAX];
};

#endif