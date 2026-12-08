#include "tcp.h"

#include "FreeRTOS.h"
#include "task.h"  // 临界区必须的头文件

tcp gtcp;
tcp *ptcp=&gtcp;


//u8 netdatbuf[2048];


tcp::tcp(){};
tcp::~tcp(){};	


	   
void tcp::OnTick(uint16 port,TCPDataHandler pDataHandler)
{
	 	// 外部处理函数必须先绑定
	if (pDataHandler == NULL)
		return;

	uint8 ch = SOCK_TCPS;
	uint8 state = getSn_SR(ch);

	// 网线检测
	if (!(getPHYCFGR() & 0x01))
	{
		if (state != SOCK_CLOSED)
		{
			disconnect(ch);
			close(ch);
		}
		return;
	}

	switch (state)
	{
		case SOCK_CLOSED:
			socket(ch, Sn_MR_TCP, port, 0x00);
			
			break;

		case SOCK_INIT:
			listen(ch);
			
			break;

		case SOCK_LISTEN:
			break;

		case SOCK_ESTABLISHED:
			// 清除中断
			setSn_IR(ch, 0xFF);

			// 直接使用类内成员 m_rxinfo
			m_rxinfo.rx_len = getSn_RX_RSR(ch);

			if (m_rxinfo.rx_len > 0)
			{
				// 缓冲区安全保护
				if (m_rxinfo.rx_len >= sizeof(m_rxinfo.rx_buff))
				{
					m_rxinfo.rx_len = sizeof(m_rxinfo.rx_buff) - 1;
				}

				// 接收数据
				
     
				recv(ch, m_rxinfo.rx_buff, m_rxinfo.rx_len);  
      
				
				m_rxinfo.rx_buff[m_rxinfo.rx_len] = 0x00;

				// 调用外部函数指针（固定内存、不释放）
				uint16 send_len = 0;
				uint8* psend = pDataHandler(m_rxinfo.rx_buff, m_rxinfo.rx_len, &send_len);

				// 发送外部返回的数据
				if (psend != NULL && send_len > 0)
				{
				
					send(ch, psend, send_len);
				
				}

				
			}
	
			break;

		case SOCK_CLOSE_WAIT:
			disconnect(ch);
			close(ch);
			break;

		default:
			disconnect(ch);
			close(ch);
			break;
	}
		

}	





