#include "4GNetWork.h"
#include <string.h>
#include "./BSP/UPGRADE_CODE/UpgradeCode.h"   /* FONT_STAGE_BASE（原经 4gNetWork.h→InitAllFunAndPara.h 传递） */

u8 HTTPCON[100]="";	//连接HTTP服务器
char LoadIP[50]={0};
char LoadPort[10]={0};
char urlload[50]={0};
char GETHTTPDATA[150]={0};
char sha256_rec[65]={0};
extern u8 SETREST[];// 4G模块重启AT指令(定义在4gNetWork.cpp)

uint16_t parse_port_u16(const char *port)
{
    uint16_t value = 0;

    if(port == NULL) return 0;
    while(*port >= '0' && *port <= '9')
    {
        value = value * 10 + (uint16_t)(*port - '0');
        port++;
    }
    return value;
}

/* 构建MQTT CONNECT包 - 包含认证信息 */
uint16_t MqttCo::BuildMQTTConnectPacket(uint8_t *buffer, uint8_t *client_id,const char *username, const char *password)
{
	
    uint16_t len = 0;
    uint8_t connect_flags = 0;
    
    // 固定报头
    buffer[len++] = 0x10;  // CONNECT命令
    
    // 剩余长度位置(稍后填充)
    uint8_t remaining_length_pos = len++;
    
    // 可变报头
    buffer[len++] = 0x00;  // Protocol Name Length MSB
    buffer[len++] = 0x04;  // Protocol Name Length LSB
    buffer[len++] = 'M';
    buffer[len++] = 'Q';
    buffer[len++] = 'T';
    buffer[len++] = 'T';
    buffer[len++] = 0x04;  // Protocol Level (MQTT v3.1.1)   Air780E目前只支持v3.1.1
    
    // 连接标志
    connect_flags |= 0x02;  // Clean Session
    
    // 如果提供了用户名和密码，设置相应标志
    if (username != NULL) {
        connect_flags |= 0x80;  // User Name Flag
        
        if (password != NULL) {
            connect_flags |= 0x40;  // Password Flag
        }
    }
    
    buffer[len++] = connect_flags;
    
    // 保持活动时间
//    buffer[len++] = 0x3A;  // Keep Alive MSB
//    buffer[len++] = 0x98;  // Keep Alive LSB (秒)
    buffer[len++] = 0x03;  // Keep Alive MSB
    buffer[len++] = 0x84;  // Keep Alive LSB (秒)
	
    // 客户端ID
    uint16_t client_id_len = strlen((char*)client_id);
    buffer[len++] = (client_id_len >> 8) & 0xFF;
    buffer[len++] = client_id_len & 0xFF;
    memcpy(&buffer[len], client_id, client_id_len);
    len += client_id_len;
    
    // 添加用户名
    if (username != NULL) {
        uint16_t username_len = strlen(username);
        buffer[len++] = (username_len >> 8) & 0xFF;
        buffer[len++] = username_len & 0xFF;
        memcpy(&buffer[len], username, username_len);
        len += username_len;
        
        // 添加密码
        if (password != NULL) {
            uint16_t password_len = strlen(password);
            buffer[len++] = (password_len >> 8) & 0xFF;
            buffer[len++] = password_len & 0xFF;
            memcpy(&buffer[len], password, password_len);
            len += password_len;
        }
    }
    
    // 计算并填充剩余长度
    uint8_t remaining_length = len - 2;
    buffer[remaining_length_pos] = remaining_length;
	gNetCo.Net_SET(buffer, len ,11);
	
    return 0;
}



///* 掉线重新连接   心跳包发送*/
void MqttCo::Auto_reconnect()
{
	u8 Pingreq[2]={0xC0,0x00};	//心跳包
	u8 closebuf[]="MQTT断线,重连中";
	if(poswrite<posread)
	{
		poslength=USART_REC_SIZE-posread+poswrite;
	}
	else
	{
		poslength=poswrite-posread;
	}
	//直接用Uart4G_Rxbuf检测，可能会由于升级过程中带有0,CLOSED导致重连
//	if(find_substring_cyclic(uartMqttRx.MQTTRxbuf,uartMqttRx.Posread,CloseFlag,uartMqttRx.Length)!= NULL  && gpingflag==0)  
	if(find_substring_cyclic(uartMqttRx.MQTTRxbuf,uartMqttRx.Posread,CloseFlag,uartMqttRx.Length)!= NULL )  
	{
		
		gpingflag=0xff;
		uartMqttRx.Posread=uartMqttRx.Poswrite;
		uartMqttRx.Length=0;
		PingNum=0;
		PinCount=0;
		pollCount=0;
		Printqueue(NULL,closebuf,strlen((char * )closebuf));
		
		gMqttCo.AIR780E_EstablishTCPConnection(0, ServerIP, 1883); 
		
	}
	
	if(PinCount>=120)
	{
		PinCount=0;
		if(PingNum>=3)
		{
			u8 restbuf[]="4G心跳超时,重启4G模块";
			PingNum=0;
			gNetCo.Queue_Init(&uartQueue);//清空队列
			Uart4Gtimeout=0;
			while(UART4G.isSendComplete() == false)
			{
				if(Uart4Gtimeout==10) break;
			}
			Uart4Gtimeout=(-1);
			UART4G.send((u8*)SETREST,strlen((char*)SETREST));//重启4G
			Printqueue(NULL,restbuf,strlen((char*)restbuf));
			Set_Reset4G;//硬件复位
			Netinit=0;//重新初始化
			return ;
		}
		gNetCo.Net_SET(Pingreq,sizeof(Pingreq),11);
		
		
		PingNum++;
		
	}
	
}


///* 建立TCP连接 */
uint8_t MqttCo::AIR780E_EstablishTCPConnection(u8 cid, const char *server_ip, uint16_t server_port)
{
    u8 command[100];
    
    // 建立TCP连接
    if (g4GModel == MODEL_HZ)
    {
        sprintf((char*)command, "AT+CIPSTART=%d,TCP,%s,%d\r\n",cid, server_ip, server_port);
    }
    else
    {
        sprintf((char*)command, "AT+MIPOPEN=%d,\"TCP\",\"%s\",%d\r\n", cid, server_ip, server_port);
    }


	gNetCo.Net_SET(command,strlen((char*)command),3);		//配置IP
//	Reflag=0;	//清除发送标志位
    return 0;
}


///* 通过TCP发送数据 */
uint8_t MqttCo::AIR780E_SendTCPData(const uint8_t *data, uint16_t length)
{
		u8 uarterror[]="串口超时";	
				Uart4Gtimeout=0;//开始计时
				while(UART4G.isSendComplete() == false)	//保证在发送前串口未运行，否则会丢掉新串口数据
				{
					//需要增加计时
					if(Uart4Gtimeout==10)
					{
						Printqueue(NULL,uarterror,strlen((char*)uarterror));
						break ;
					}
					
				}
				Uart4Gtimeout=(-1);
			UART4G.send(data,length);
				
			
	
			PinCount=0;
		
    return 0;
}

/* 发布MQTT消息 */
uint8_t MqttCo::MQTT_Publish(const char *topic, const char *payload)
{
	if(gpingflag!=0)//已连接
	{
		return 0;
	}
	memset(Uart4G_TXbuf,0,sizeof(Uart4G_TXbuf));  
    uint16_t len = 0;
	
    // 固定报头
    Uart4G_TXbuf[len++] = 0x30;  // PUBLISH命令, QoS 0
    
    // 计算主题和有效载荷的总长度
    uint16_t topic_len = strlen(topic);	//包含2字节主题长度
    uint16_t payload_len = strlen(payload);
    uint32_t variable_header_len = 2 + topic_len; // 2字节主题长度字段
    uint32_t remaining_length = variable_header_len + payload_len;
    
	
    // 预计算剩余长度所需的字节数
    uint8_t required_bytes = 1;
    uint32_t temp = remaining_length;
    while (temp > 127) 
	{
        temp /= 128;
        required_bytes++;
    }
    
    // 为剩余长度字段预留空间
    len += required_bytes;
    
    // 写入主题名
    Uart4G_TXbuf[len++] = (topic_len >> 8) & 0xFF;
    Uart4G_TXbuf[len++] = topic_len & 0xFF;
    memcpy(&Uart4G_TXbuf[len], topic, topic_len);
    len += topic_len;
    
	//if(len+payload_len>=USART_TX_SIZE)
	if(len+payload_len>=UART4G_TX_SIZE)
	{
		return 1; //内存溢出
	}
    // 写入有效载荷
    memcpy(&Uart4G_TXbuf[len], payload, payload_len);
    len += payload_len;
  
    // 使用可变字节编码填充剩余长度（从原预留位置开始）
    uint8_t temp_pos = 1; // 固定报头后的位置
    do {
        uint8_t encodedByte = remaining_length % 128;
        remaining_length /= 128;
        if (remaining_length > 0) 
		{
            encodedByte |= 0x80;
        }
        Uart4G_TXbuf[temp_pos++] = encodedByte;
    } while (remaining_length > 0);

	u16 TotalPack = (len % 1024 > 1) ? len/1024 + 1 : len/1024;
	TotalPack=TotalPack*2;//一包有两帧
	if(uartQueue.uart4Gque.count+TotalPack>MAX_QUEUE_SIZE)
	{
		return 1; //空间不足
	}
	
	
	if(len>1024)
	{
		while(1)
		{
			if(Tcppos+1024<len)
			{
				gNetCo.Net_SET(Uart4G_TXbuf+Tcppos, 1024,11);
				Tcppos+=1024;
			}
			else
			{
				u32 endlen=len-Tcppos;
				
				gNetCo.Net_SET(Uart4G_TXbuf+Tcppos, endlen,11);
				Tcppos=0;
				break ;
			}
			
		}
		
	}
	else
	{
		gNetCo.Net_SET(Uart4G_TXbuf,len,11);
	}
	Tcppos=0;
    return 0;
}


/* 订阅主题 */
uint8_t MqttCo::MQTT_Subscribe(const char* topic, uint8_t qos) 
{
//    if (mqtt_subs_count >= MQTT_MAX_TOPICS || !mqtt_connected) return 0;
    
    uint8_t send_buf[255];
    uint16_t pos = 0;
    uint16_t topic_len = strlen(topic);
    
    /* 构建SUBSCRIBE报文 */
    send_buf[pos++] = 0x82;  // 报文类型(SUBSCRIBE) + 标志位
    
    /* 计算并编码剩余长度 */
    uint32_t remaining_len = 2 + 2 + topic_len + 1;  // Packet ID + 主题长度 + 主题 + QoS
    do {
        uint8_t byte = remaining_len % 128;
        remaining_len /= 128;
        if (remaining_len > 0) byte |= 0x80;
        send_buf[pos++] = byte;
    } while (remaining_len > 0);
    
    /* 添加Packet ID */
    send_buf[pos++] = (mqtt_packet_id >> 8) & 0xFF;
    send_buf[pos++] = mqtt_packet_id & 0xFF;
    
    /* 添加主题和QoS */
    send_buf[pos++] = (topic_len >> 8) & 0xFF;
    send_buf[pos++] = topic_len & 0xFF;
    memcpy(&send_buf[pos], topic, topic_len);
    pos += topic_len;
    send_buf[pos++] = qos;
    
    /* 保存订阅信息 */
    mqtt_subscriptions[mqtt_subs_count].topic = topic;
    mqtt_subscriptions[mqtt_subs_count].qos = qos;
	mqtt_subscriptions[mqtt_subs_count].packid=mqtt_packet_id;
    mqtt_subscriptions[mqtt_subs_count].status = 1;  // 等待确认
    mqtt_subs_count++;
    
    /* 发送SUBSCRIBE报文 */
    AIR780E_SendTCPData(send_buf, pos);
    
    /* 递增Packet ID */
    mqtt_packet_id = (mqtt_packet_id >= 255) ? 1 : mqtt_packet_id + 1;
    
    return 1;  // 发送成功
}

/* 处理SUBACK响应 */
u8 MqttCo::MQTT_HandleSuback(uint8_t* rec_data, uint16_t len) 
{
 //只取低8位，将来若有需要再修改此处扩大
//    uint16_t pos = 2;  // 跳过固定报头+packet_id高字节
//    
//    /* 解析Packet ID（修复警告的写法） */
//    uint16_t packet_id = received_data[pos] << 8; 
//    packet_id |= received_data[pos + 1];
//    pos += 2;  // 手动递增pos两次
    
	uint16_t pos = 3;  // 跳过固定报头+packet_id高字节
    
    /* 解析Packet ID（修复警告的写法） */
    uint8_t packet_id = rec_data[pos]; 
    pos += 1;  // 手动递增pos两次
	
	
    /* 查找对应的订阅请求 */
    for (int i = 0; i < mqtt_subs_count; i++) 
	{
        if (mqtt_subscriptions[i].status == 1 && mqtt_subscriptions[i].packid == packet_id) 
		{  // 等待确认的订阅
            mqtt_subscriptions[i].granted_qos = rec_data[pos];
            mqtt_subscriptions[i].status = 2;    // 已订阅
			
			memset(Uart4G_Rxbuf,0,sizeof(Uart4G_Rxbuf));
			
            return 1;	//成功订阅
        }
    }
	return 0;//异常
}


void MqttCo:: MQTTDealData(u8* buffer,int pos ,int topic_max_len)
{
	if(topic_max_len>sizeof(Mqtt_Topic))
	{
		return ;
	}
	u16 newPos=0;
	u16 remainlength=0;
		memset(Mqtt_Topic,0,sizeof(Mqtt_Topic));
		//提取主题
		if(topic_max_len>=MQTT_REC_SIZE-pos)
		{
			
			remainlength=MQTT_REC_SIZE-pos;//数组剩余长度
			memcpy(Mqtt_Topic, &buffer[pos], remainlength);
			newPos=topic_max_len-remainlength;
			memcpy(Mqtt_Topic+remainlength, &buffer[0], newPos);
			
		}
		else
		{
			memcpy(Mqtt_Topic, &buffer[pos], topic_max_len);
			newPos=topic_max_len+pos;//数据段开始长度
		}
		Mqtt_Topic[topic_max_len] = '\0';  // 添加字符串结束符
		
	 JsonDealData(Mqtt_Topic,newPos,buffer);
}


bool MqttCo::is_mqtt_packet_complete(uint8_t* buffer) 
{
		
		if(buffer[uartMqttRx.Posread%MQTT_REC_SIZE]==0x20 && buffer[(uartMqttRx.Posread+1)%MQTT_REC_SIZE]==0x02 && buffer[(uartMqttRx.Posread+2)%MQTT_REC_SIZE]==0 && buffer[(uartMqttRx.Posread+3)%MQTT_REC_SIZE]==0)//连接包响应
		{
			uartMqttRx.Posread+=4;	//跳过数据段	
			uartMqttRx.Posread %= MQTT_REC_SIZE;
			gpingflag=0;
			return true;
		}
		
		if(buffer[uartMqttRx.Posread%MQTT_REC_SIZE]!=0x30 || buffer[(uartMqttRx.Posread+1)%MQTT_REC_SIZE]==0 || uartMqttRx.Length==0)
		{
			return false; 
		}
		
		if(find_substring_cyclic(uartMqttRx.MQTTRxbuf,uartMqttRx.Posread,CloseFlag,uartMqttRx.Length)!= NULL )
		{
			return false;//断线此处不处理，在断线函数处理
		}
    // 解析剩余长度及占用字节数
    uint32_t remaining_len = 0;
    uint8_t len_bytes = 0;
	uint32_t multiplier = 1;  // 关键：引入权重因子
    
  
	
	
    // 核心：解析剩余长度（VLQ编码）
//    uint16_t ptr = 1;	// ptr-1:剩余长度所占字节  
	//uint16_t ptr = posread+1;	// ptr+1 +帧头 
		uint16_t ptr =uartMqttRx.Posread+1;
	u16 ptrlength=0;//已检查长度
		//while (ptrlength < poslength-Headlength-2) //总长减去帧头\r\n+RECE,0,xx : 减去换行符（2：\r\n）
		while (ptrlength < uartMqttRx.Length)
		{
		
		if(ptr>=MQTT_REC_SIZE)
		{
			ptr=0;
		}
		 uint8_t byte = buffer[ptr];
		ptr++;
		ptrlength++;
		remaining_len += (byte & 0x7F) * multiplier;  // 乘以128的幂次
		multiplier *= 128;  // 每个后续字节权重×128
		
		
	    len_bytes++;  // 关键修正：每解析一个剩余长度字节，计数+1
		 if (len_bytes > 4) 
		 {
            return false;
        }
		
		
		
        if ((byte & 0x80) == 0) break;  // 最高位为0时结束解析
        
		
		
		
    }
	// 如果剩余长度解析未完成（没有遇到最高位为0的字节）
	if ((buffer[ptr-1] & 0x80) != 0) 
	{
        return false;
    }
	
    uint16_t expected_total_len = 1;  // 固定报头首字节至少1字节
    // 计算完整报文总长度：固定报头长度（1+len_bytes） + 剩余长度
    expected_total_len += len_bytes + remaining_len;
	
	if(uartMqttRx.Length >= expected_total_len) 
	{
		
  	Printqueue(uartMqttRx.MQTTRxbuf,uartMqttRx.MQTTRxbuf+uartMqttRx.Posread,expected_total_len);
		
		
		int topic_length = (buffer[ptr] << 8) | buffer[ptr + 1];		//主题长度
		MQTTDealData(buffer,ptr+2,topic_length);				//MQTT解析数据
		
		uartMqttRx.Posread+=expected_total_len;		//所有帧头+帧尾+MQTT完整长度
		uartMqttRx.Posread %= MQTT_REC_SIZE;
		
			if(uartMqttRx.Poswrite<uartMqttRx.Posread)//注：不允许出现poswrite重置0后还大于posread,导致出现头尾碰撞,数据错位（出现该情况的可能性：只写不读）
			{
				uartMqttRx.Length=MQTT_REC_SIZE-uartMqttRx.Posread+uartMqttRx.Poswrite;
			}
			else
			{
				uartMqttRx.Length=uartMqttRx.Poswrite-uartMqttRx.Posread;
			}
		
		
	}

    return (uartMqttRx.Length >= expected_total_len);
}


/* 连接到MQTT代理服务器 */
uint8_t MqttCo::MqttInit(const char *broker_ip, uint16_t broker_port,uint8_t *client_id, const char *username, const char *password)
{
	
//	mqtt_subs_count=0;	//初始化订阅数
//	mqtt_packet_id=1;	//初始化订阅id
//    memset(mqtt_subscriptions, 0, sizeof(mqtt_subscriptions));
	PinCount=0;	//重置心跳包计时
	pollCount=0;//重置轮询包计时
    
  
    memset(Uart4G_TXbuf,0,sizeof(Uart4G_TXbuf));
  

    // 1.建立TCP连接
    AIR780E_EstablishTCPConnection(0, broker_ip, broker_port); 
		
 

    
	return 0;  
}




// 跳过空白字符
u8* skip_whitespace(u8* ptr) 
{
    while (*ptr == ' ' || *ptr == '\t' || *ptr == '\n' || *ptr == '\r') ptr++;
	
//	if (ptr >= Uart4G_Rxbuf + USART_REC_SIZE)
//	{
//		ptr = Uart4G_Rxbuf;
//	}
	if (ptr >= uartMqttRx.MQTTRxbuf + USART_REC_SIZE)
	{
		ptr = uartMqttRx.MQTTRxbuf;
	}
    return ptr;
}

// 解析单整数
u8* parse_u8(u8* ptr, uint8_t* value,u8 * startbuf) 
{
	
	
    uint32_t temp = 0;
	u16 maxlen=0;
	if(startbuf==Uart4G_Rxbuf)
	{
		maxlen=USART_REC_SIZE;
	}
	else if(startbuf==uartMqttRx.MQTTRxbuf)
	{
		maxlen=MQTT_REC_SIZE;
	}
	else if(startbuf==uartHttpRx.HTTPRxbuf)
	{
		maxlen=HTTP_REC_SIZE;
	}
	else
	{
		maxlen=USART_REC_SIZE;
	}
	
	
    while (*ptr >= '0' && *ptr <= '9') {
        temp = temp * 10 + (*ptr - '0');
        ptr++;
//		if (ptr >= Uart4G_Rxbuf + USART_REC_SIZE)
//		{
//            ptr = Uart4G_Rxbuf;
//        }
		if (ptr >= startbuf + maxlen)
		{
			ptr = startbuf;
		}
    }
    if (temp > 255) return NULL; // 超出uint8_t范围
    *value = (uint8_t)temp;
    return ptr;
}

// 解析两字节整数
u8* parse_u16(u8* ptr, u16 * value,u8 * startbuf) 
{
    uint32_t temp = 0;
	u16 maxlen=0;
	if(startbuf==Uart4G_Rxbuf)
	{
		maxlen=USART_REC_SIZE;
	}
	else if(startbuf==uartMqttRx.MQTTRxbuf)
	{
		maxlen=MQTT_REC_SIZE;
	}
	else if(startbuf==uartHttpRx.HTTPRxbuf)
	{
		maxlen=HTTP_REC_SIZE;
	}
	else
	{
		maxlen=USART_REC_SIZE;
	}
	
    while (*ptr >= '0' && *ptr <= '9') {
        temp = temp * 10 + (*ptr - '0');
        ptr++;
//		if (ptr >= Uart4G_Rxbuf + USART_REC_SIZE)
//		{
//            ptr = Uart4G_Rxbuf;
//        }
		if (ptr >= startbuf + maxlen)
		{
			ptr = startbuf;
		}
    }
    if (temp > 65535) return NULL; // 超出uint16_t范围
    *value = (uint16_t)temp;
    return ptr;
}





void MqttCo:: JsonDealData(char * topic,int pos ,u8* buffer) 
{
	
	u8 errorbuf[]="未能匹配数据";
	u8 *potacheck=NULL;//检查程序升级
	u8 *pfontcheck=NULL;//检查字库升级
	if (buffer == NULL) 
	{	
		return;
	}
	u8 *pyload=buffer+pos;
	
		char PollCheck[100]={0};
		char SingleCheck[100]={0};
		char MultiCheck[100]={0};
		char TopCheck[100]={0};
		memset(PollCheck,0,sizeof(PollCheck));
		memset(SingleCheck,0,sizeof(SingleCheck));
		memset(MultiCheck,0,sizeof(MultiCheck));
		memset(TopCheck,0,sizeof(TopCheck));	
		
		
		sprintf(PollCheck, "/sys/a1xZleLqoYT/%s/thing/service/property/set",Device_Code);	//输入设备唯一码
		sprintf(SingleCheck, "/sys/a1xZleLqoYT/%s/thing/service/YDT:cmd_send",Device_Code);	//输入设备唯一码
		sprintf(MultiCheck, "/sys/a1xZleLqoYT/%s/thing/service/YDT:multi_cmd_send",Device_Code);	//输入设备唯一码
		sprintf(TopCheck, "/sys/a1xZleLqoYT/%s/thing/event/property/post",Device_Code);	//输入设备唯一码
		
	if(strcmp(topic, PollCheck)==0 )//轮询设置命令处理
	{
		potacheck=find_substring_cyclic((u8*)buffer,(u16)pos, "\"YDT:h52c0_ota\":",uartMqttRx.Length);
		pfontcheck=find_substring_cyclic((u8*)buffer,(u16)pos, "\"YDT:h52c0_font\":",uartMqttRx.Length);
		if(find_substring_cyclic((u8*)buffer,(u16)pos, "\"sys_reboot\":",uartMqttRx.Length)!=NULL) //服务器下发重启4G指令
		{
			Uptry=0; //结束升级
			HttpNeedRelink=0;
			HttpRelinking=0;
			HttpResumeAfterReset=0; //清除残留的升级续传标志，避免影响下一次升级
			FlFound=0; //清除残留进度，避免下次升级从旧进度继续
			flashunlockflag=0;
			fmc_lock(); //升级被打断时若Flash仍解锁，重新上锁
			LastUpProcess=0xFF; //清除进度上报记录
			Netinit=0;//重新初始化，由NetInit统一清空队列并硬件复位4G
			return ;
		}
		else if(find_substring_cyclic((u8*)buffer,(u16)pos, "\"YDT:poll_cmd\"",uartMqttRx.Length)!=NULL)
		{
			
			gPollPara.gPollCount=0;  //参数
			pollCount=gPollPara.Poll_interval-10;	//计时清0
			memset(gPollPara.gPollList, 0, sizeof(gPollPara.gPollList));
			
			pyload=find_substring_cyclic((u8*)buffer,(u16)pos, "\"YDT:poll_cmd\":",uartMqttRx.Length);
			
			if (*pyload != '[') 
			{
				Printqueue(NULL,errorbuf,strlen((char*)errorbuf));
				return ;
			}
				
			pyload++; // 跳过[
			if (pyload >= buffer + MQTT_REC_SIZE)
			{
				pyload = buffer;
			}
			
			 while (gPollPara.gPollCount < MAX_POLL_ITEMS && *pyload != ']') 
			 {
				pyload = skip_whitespace(pyload);
				if (*pyload != '{') break;
				pyload++; // 跳过{
				if (pyload >= buffer + MQTT_REC_SIZE)
				{
					pyload = buffer;
				}
				PollList* item = &gPollPara.gPollList[gPollPara.gPollCount];
				 
				uint8_t found = 0;
				
				// 解析字段
				while (*pyload != '}') 
				{
					pyload = skip_whitespace(pyload);

						
					
					if (find_substring_cyclic(buffer,pyload-buffer, "\"cid1\":", 7)!=NULL&& (found&1)==0)
					{
						pyload=find_substring_cyclic(buffer,pyload-buffer, "\"cid1\":", 7); //超了范围会给我回到数组指针开头
						pyload = parse_u8(pyload, &item->cid1,buffer);
						 if (!pyload) break;
						found |= 1;
					}
					else if (find_substring_cyclic(buffer,pyload-buffer, "\"cid2\":", 7)!=NULL&& (found&2)==0) 
					{
						pyload=find_substring_cyclic(buffer,pyload-buffer, "\"cid2\":", 7);
						pyload = parse_u8(pyload, &item->cid2,buffer);
						if (!pyload) break;
						found |= 2;
					} 
					else if (find_substring_cyclic(buffer,pyload-buffer, "\"gid\":", 6)!=NULL  && (found&4)==0) 
					{
						pyload=find_substring_cyclic(buffer,pyload-buffer, "\"gid\":", 6);
						pyload = parse_u8(pyload, &item->gid,buffer);
						if (!pyload) break;
						found |= 4;
					}
					else if(find_substring_cyclic(buffer,pyload-buffer, "\"version\":", 10)!=NULL  && (found&8)==0)
					{
						pyload=find_substring_cyclic(buffer,pyload-buffer,"\"version\":", 10);
						pyload = parse_u8(pyload, &item->ver,buffer);
						if (!pyload) break;
						found |= 8;
						
					}
					else
					{
						pyload++;	//都找不到一直跳过直至“}”
						if (pyload >= buffer + MQTT_REC_SIZE)
						{
							pyload = buffer;
						}
					}
					
					pyload = skip_whitespace(pyload);
					if (*pyload == ',') pyload++; // 跳过,
					if (pyload >= buffer + MQTT_REC_SIZE)
					{
						pyload = buffer;
					}
				}
				
				if (*pyload != '}') break;
				pyload++; // 跳过}
					if (pyload >= buffer + MQTT_REC_SIZE)
					{
						pyload = buffer;
					}
					
				if (found >= 3) 
				{ // 至少需要cid1和cid2
				   gPollPara.gPollCount++;  // 计数+1
					
				}
				
				pyload = skip_whitespace(pyload);
				if (*pyload == ',') 
				{
					pyload++; // 跳过,
					if (pyload >= buffer + MQTT_REC_SIZE)
					{
						pyload = buffer;
					}
				}
			}
		}
		else if(find_substring_cyclic((u8*)buffer,(u16)pos, "\"report_interval\":",uartMqttRx.Length)!=NULL)
		{
			
			pyload=find_substring_cyclic((u8*)buffer,(u16)pos, "\"report_interval\":",uartMqttRx.Length);
			if (!pyload) 
			{
				Printqueue(NULL,errorbuf,strlen((char*)errorbuf));
				return ;
			}
			else
			{
				// 解析字段
				while (*pyload != '}') 
				{
				pyload = parse_u16(pyload, &gPollPara.Poll_interval,buffer);
				 if (!pyload) return ;
				}
				
				
			}
		}
		else if((potacheck!=NULL) || (pfontcheck !=NULL) )//监控程序/字库升级
		{
			
			pyload=find_substring_cyclic(pyload,0, "\"sha256\":\"",uartMqttRx.Length);
			if (!pyload) 
			{
				Printqueue(NULL,errorbuf,strlen((char*)errorbuf));
				return ;
			}
			else
			{
				if(Uptry>=1) //升级中不接受其他升级
				{
					return ;
				}
				size_t i = 0;
				/*****************校验码*****************************/
				
				while (*pyload != '\0' && *pyload != '"' && i < sizeof(sha256_rec) - 1) 
				{
					sha256_rec[i++] = *pyload++;
					if (pyload >= buffer + MQTT_REC_SIZE)
					{
						pyload = buffer;
					}
				}
				sha256_rec[i] = '\0'; // 添加字符串结束符
				
				
				
				
				/* **************下载IP  *************************/
				i=0;
				pyload=find_substring_cyclic(pyload,0, "http://", uartMqttRx.Length);
				// 读取字符串内容，直到遇到结束:或缓冲区满
				while (*pyload != '\0' && *pyload != ':' && i < sizeof(LoadIP) - 1) 
				{
					LoadIP[i++] = *pyload++;
					if (pyload >= buffer + MQTT_REC_SIZE)
					{
						pyload = buffer;
					}
				}
				LoadIP[i] = '\0'; // 添加字符串结束符
				pyload++;
				if (pyload >= buffer + MQTT_REC_SIZE)
					{
						pyload = buffer;
					}
				/****************端口号******************************/
				i=0;
				while (*pyload != '\0' && *pyload != '/' && i < sizeof(LoadPort) - 1) 
				{
					LoadPort[i++] = *pyload++;
					if (pyload >= buffer + MQTT_REC_SIZE)
					{
						pyload = buffer;
					}
				}
				LoadPort[i]='\0';
				
				/* **************下载路径  *************************/
				u16 lentmp=0;
				lentmp=pyload-buffer;
				pyload=find_substring_cyclic(buffer,lentmp, "/public/",uartMqttRx.Length);
				memset(urlload, 0, sizeof(urlload)); // 每次升级先清零，避免短路径残留上一次的路径尾巴
				urlload[0]='/';
				urlload[1]='p';
				urlload[2]='u';
				urlload[3]='b';
				urlload[4]='l';
				urlload[5]='i';
				urlload[6]='c';
				urlload[7]='/';
				i=8;
				// 读取字符串内容，直到遇到结束引号或缓冲区满
				while (*pyload != '\0' && *pyload != '"' && i < sizeof(urlload) - 1) 
				{
					urlload[i++] = *pyload++;
					if (pyload >= buffer + MQTT_REC_SIZE)
					{
						pyload = buffer;
					}
				}
				
				
				urlload[i] = '\0'; // 添加字符串结束符
				startbytes=0;
				endbytes=1023;
				/***************************************************/
				//sprintf((char*)HTTPCON,"AT+CIPSTART=%d,TCP,%s,%s\r\n",1,LoadIP,LoadPort);
				sprintf(GETHTTPDATA, "GET %s HTTP/1.1\r\nHost: %s\r\nRange: bytes=%d-%d\r\n\r\n", urlload, LoadIP,startbytes,endbytes);
			}
			
			if(potacheck!=NULL)
			{
				Download_Addr=FLASH_BACKUP_START;
			}
			else if(pfontcheck!=NULL)
			{
				Download_Addr=FONT_STAGE_BASE;   /* 字库：先写暂存区(与U盘同址0x08180000)，校验通过后再搬入运行区 */
			}
			
			Uptry=1;
			
			HttpNeedRelink=0; // 新一轮升级开始，清除上一次遗留的HTTP重连请求
			
			HttpRelinking=0; // 新一轮升级开始，清除等待重连成功状态

			LastUpProcess=0xFF; // 新一轮升级开始，清除进度上报记录
			gMqttCo.AIR780E_EstablishTCPConnection(1, LoadIP, parse_port_u16(LoadPort));
			
			gNetCo.Net_SET((u8*)GETHTTPDATA,strlen(GETHTTPDATA),12,1);
		}
	}
	else if(strcmp(topic,SingleCheck)==0)	//单指令突发
	{
		
		uint8_t found = 0;
		gPollPara.gSuddCount=0;
		memset(gPollPara.gSuddenCmd, 0, sizeof(PollList));
		pyload=find_substring_cyclic((u8*)buffer,(u16)pos,"\"params\":",uartMqttRx.Length);
		if (!pyload) 
		{
				Printqueue(NULL,errorbuf,strlen((char*)errorbuf));
				return ;
		}
			 while (*pyload != '}') 
			 {
				pyload = skip_whitespace(pyload);
				if (*pyload != '{') break;
				pyload++; // 跳过{
				if (pyload >= buffer + MQTT_REC_SIZE)
					{
						pyload = buffer;
					}
				PollList* item = &gPollPara.gSuddenCmd[0];
			
				
				// 解析字段
				while (*pyload != '}') 
				{
					pyload = skip_whitespace(pyload);
					
					 				
					if ((find_substring_cyclic(buffer,pyload-buffer, "\"cid1\":", 7)!=NULL && (found&1)==0))  //strncmp遇结束符自动结束比较，好处可以避免strstr直接找下一个指令内容
					{
						pyload = find_substring_cyclic(buffer,pyload-buffer, "\"cid1\":", 7);
						pyload = parse_u8(pyload, &item->cid1,buffer);
						 if (!pyload) break;
						found |= 1;
					}
					else if ((find_substring_cyclic(buffer,pyload-buffer, "\"cid2\":", 7)!=NULL&& (found&2)==0 )  )
					{
						pyload = find_substring_cyclic(buffer,pyload-buffer, "\"cid2\":", 7);
						pyload = parse_u8(pyload, &item->cid2,buffer);
						if (!pyload) break;
						found |= 2;
						
					}
					 else if(find_substring_cyclic(buffer,pyload-buffer, "\"gid\":", 6)!=NULL && (found&4)==0)
					{
						pyload = find_substring_cyclic(buffer,pyload-buffer, "\"gid\":", 6);
						pyload = parse_u8(pyload, &item->gid,buffer);
						if (!pyload) break;
						found |= 4;
					}
					else if(find_substring_cyclic(buffer,pyload-buffer, "\"data\":", 7)!=NULL && (found&0x10)==0)
					{
						pyload = find_substring_cyclic(buffer,pyload-buffer, "\"data\":", 7);
						if (!pyload) break;
						pyload = skip_whitespace(pyload);
						if (pyload < buffer + MQTT_REC_SIZE && *pyload == '\"') pyload++;
						uint8_t data_len = 0;
						while (pyload < buffer + MQTT_REC_SIZE &&
						       *pyload != '\"' && *pyload != ',' && *pyload != '}' &&
						       data_len < (sizeof(item->data) - 1))
						{
							item->data[data_len++] = *pyload++;
						}
						item->data[data_len] = '\0';
						found |= 0x10;
					}
					else if(find_substring_cyclic(buffer,pyload-buffer, "\"version\":", 10)!=NULL  && (found&8)==0)
					{
						pyload = find_substring_cyclic(buffer,pyload-buffer, "\"version\":", 10);	
						pyload = parse_u8(pyload, &item->ver,buffer);
						if (!pyload) break;
						found |= 8;
						
					}	
					else
					{
						pyload++;	//都找不到一直跳过直至“}”
						if (pyload >= buffer + MQTT_REC_SIZE)
						{
							pyload = buffer;
						}
					}
					if (*pyload == ',') 
					{
					
						pyload++; // 跳过,
						if (pyload >= buffer + MQTT_REC_SIZE)
						{
							pyload = buffer;
						}
					}
				
				}
				
				
			}
			 
		if ((found &3)== 3) 
		{ // 至少需要cid1和cid2
		   gPollPara.gSuddCount++;  // 计数+1
			found=0;
		}
		
		
		char *ptr= Suddenresponse_json(1);
		if(ptr !=NULL)
		{
			char ptrtopic[100]={0};
			memset(ptrtopic,0,sizeof(ptrtopic));
			sprintf(ptrtopic, "/sys/a1xZleLqoYT/%s/thing/service/YDT:cmd_send_reply",Device_Code);	//输入设备唯一码
			gMqttCo.MQTT_Publish(ptrtopic,ptr);
		}
		gPollPara.gSuddCount=0;
		memset(gPollPara.gSuddenCmd, 0, sizeof(gPollPara.gSuddenCmd));
		
		
		
	}
	else if(strcmp(topic, MultiCheck)==0)//多指令突发
	{
		gPollPara.gSuddCount=0;
		memset(gPollPara.gSuddenCmd, 0, sizeof(PollList));
		pyload=find_substring_cyclic((u8*)buffer,(u16)pos,"\"multi_cmd\":",uartMqttRx.Length);	
			if (*pyload != '[') 
			{
				Printqueue(NULL,errorbuf,strlen((char*)errorbuf));
				return ;
			}
			pyload++; // 跳过[
			if (pyload >= buffer + MQTT_REC_SIZE)
			{
				pyload = buffer;
			}
			 while (gPollPara.gSuddCount < MAX_SUDD_CMD && *pyload != ']') 
			 {
				pyload = skip_whitespace(pyload);
				if (*pyload != '{') break;
				pyload++; // 跳过{
				if (pyload >= buffer + MQTT_REC_SIZE)
					{
						pyload = buffer;
					}
				
				PollList* item = &gPollPara.gSuddenCmd[gPollPara.gSuddCount];
				uint8_t found = 0;
				
				// 解析字段
				while (*pyload != '}') 
				{
					pyload = skip_whitespace(pyload);
					

					 if ((find_substring_cyclic(buffer,pyload-buffer, "\"cid1\":", 7)!=NULL && (found&1)==0)) 
					{
						pyload = find_substring_cyclic(buffer,pyload-buffer, "\"cid1\":", 7);
						pyload = parse_u8(pyload, &item->cid1,buffer);
						 if (!pyload) break;
						found |= 1;
					}
					else if ((find_substring_cyclic(buffer,pyload-buffer, "\"cid2\":", 7)!=NULL && (found&2)==0 )  )
					{
						pyload = find_substring_cyclic(buffer,pyload-buffer, "\"cid2\":", 7);
						pyload = parse_u8(pyload, &item->cid2,buffer);
						if (!pyload) break;
						found |= 2;
						
					}
					 else if(find_substring_cyclic(buffer,pyload-buffer, "\"gid\":", 6)!=NULL && (found&4)==0)
					{
						pyload = find_substring_cyclic(buffer,pyload-buffer, "\"gid\":", 6);
						pyload = parse_u8(pyload, &item->gid,buffer);
						if (!pyload) break;
						found |= 4;
					}
					else if(find_substring_cyclic(buffer,pyload-buffer, "\"data\":", 7)!=NULL && (found&0x10)==0)
					{
						pyload = find_substring_cyclic(buffer,pyload-buffer, "\"data\":", 7);
						if (!pyload) break;
						pyload = skip_whitespace(pyload);
						if (pyload < buffer + MQTT_REC_SIZE && *pyload == '"') pyload++;
						uint8_t data_len = 0;
						while (pyload < buffer + MQTT_REC_SIZE &&
						       *pyload != '"' && *pyload != ',' && *pyload != '}' &&
						       data_len < (sizeof(item->data) - 1))
						{
							item->data[data_len++] = *pyload++;
						}
						item->data[data_len] = '\0';
						found |= 0x10;
					}
					else if(find_substring_cyclic(buffer,pyload-buffer, "\"version\":", 10)!=NULL  && (found&8)==0)
					{
						pyload = find_substring_cyclic(buffer,pyload-buffer, "\"version\":", 10);
						pyload = parse_u8(pyload, &item->ver,buffer);
						if (!pyload) break;
						found |= 8;
						
					}	
					
					else
					{
						pyload++;	//都找不到一直跳过直至“}”
						if (pyload >= buffer + MQTT_REC_SIZE)
					{
						pyload = buffer;
					}
					}
					
					pyload = skip_whitespace(pyload);
					if (*pyload == ',') 
					{
						pyload++; // 跳过,
						if (pyload >= buffer + MQTT_REC_SIZE)
						{
							pyload = buffer;
						}
					}
					
				}
				
				if (*pyload != '}') break;
				
				pyload++; // 跳过}，进入下一次循环
				if (pyload >= buffer + MQTT_REC_SIZE)
					{
						pyload = buffer;
					}
				
				if ((found &3)== 3) 
				{ // 至少需要cid1和cid2
				   gPollPara.gSuddCount++;  // 计数+1
					found=0;
				
				}
				
				pyload = skip_whitespace(pyload);
				if (*pyload == ',') 
				{
					pyload++; // 跳过,
					if (pyload >= buffer + MQTT_REC_SIZE)
					{
						pyload = buffer;
					}
		
				}
			}
			
			char *ptrdata=	Suddenresponse_json(2);
			if(ptrdata !=NULL)
			{
				char ptrtopic[100]={0};
				memset(ptrtopic,0,sizeof(ptrtopic));
				sprintf(ptrtopic, "/sys/a1xZleLqoYT/%s/thing/service/YDT:multi_cmd_send_reply",Device_Code);	//输入设备唯一码
				gMqttCo.MQTT_Publish(ptrtopic,ptrdata);
			}
			
			gPollPara.gSuddCount=0;
			memset(gPollPara.gSuddenCmd, 0, sizeof(gPollPara.gSuddenCmd));
	}
	else
	{
		Printqueue(NULL,errorbuf,strlen((char*)errorbuf));
	}
}


u8 * MqttCo::ydt136Callback(MQTTCallBack _callbackfun)
{
	  callbackfun = _callbackfun;
}





char * MqttCo::generate_poll_response_json() 
{
	
    if (gPollPara.gPollCount == 0) 
	{
		return NULL;
	}
	
    char* ptr = json_temp;
    s16 remaining = sizeof(json_temp);

    // 写入固定头部
    const char* fixed_header = "{\"version\":3.1,\"params\":{\"YDT:poll_resp\":[";
    size_t header_len = strlen(fixed_header);
    if (header_len >= remaining) return NULL;
    
    memcpy(ptr, fixed_header, header_len);
    ptr += header_len;
    remaining -= header_len;

    // 循环添加所有项目
    for (uint8_t i = 0; i < gPollPara.gPollCount; i++) 
	{
		
		
		//调用回调
		 if (callbackfun) 
		 {
			  callbackfun(&gPollPara.gPollList[i],json_buf);
		 }
		 else
		 {
			 return NULL;  // 写入失败
		 }
		 
       
			if( gPollPara.gPollList[i].rtn==0)
			{
				ptr += sprintf(ptr, "{\"cid1\":%u,\"cid2\":%u,\"gid\":%u,\"rtn\":%u,\"data\":\"%s\",\"version\":%u}",gPollPara.gPollList[i].cid1, gPollPara.gPollList[i].cid2,gPollPara.gPollList[i].gid, gPollPara.gPollList[i].rtn,&json_buf[13],gPollPara.gPollList[i].ver);

			}
			else
			{
				 ptr += sprintf(ptr,"{\"cid1\":%u,\"cid2\":%u,\"gid\":%u,\"rtn\":%u,\"err\":-3}",gPollPara.gPollList[i].cid1, gPollPara.gPollList[i].cid2,gPollPara.gPollList[i].gid,  gPollPara.gPollList[i].rtn);

			}
		 
		 
        // 添加逗号（最后一项除外）
        if (i < gPollPara.gPollCount - 1)
		{
            *ptr++ = ',';

        }
		
		
    }

    // 写入尾部

    memcpy(ptr, "]}}", 3);
    ptr += 3;

    // 添加字符串结束符
    *ptr = '\0';
	
	remaining-=strlen(ptr);
	if(remaining<0)
	{
		return NULL;
	}
	
	return json_temp;
}



char * MqttCo::Suddenresponse_json(u8 Suddentype) 
{
	char* ptr = json_temp;
    s16 remaining = sizeof(json_temp);
	uint8_t *pbuf=NULL;
	if(Suddentype==1)
	{
		int ptr_len=0;
		// 写入固定头部
		const char* fixed_header = "{\"data\":";
		size_t header_len = strlen(fixed_header);
		if (header_len >= remaining) return NULL;
		
		memcpy(ptr, fixed_header, header_len);
		ptr += header_len;
		remaining -= header_len;
		
		  
			// 为每个项目预留足够空间
			//pollSelct(&gPollPara.gSuddenCmd[0]);	
			//调用回调
		 if (callbackfun) 
		 {
			  callbackfun(&gPollPara.gSuddenCmd[0],json_buf);
		 }
		 else
		 {
			 return NULL;  // 写入失败
		 }
		 
			// 写入项目开始: 
			 if( gPollPara.gSuddenCmd[0].rtn==0)
			{
				ptr_len= snprintf(ptr, remaining,"{\"cid1\":%u,\"cid2\":%u,\"gid\":%u,\"rtn\":%u,\"data\":\"%s\",\"version\":%u}",gPollPara.gSuddenCmd[0].cid1, gPollPara.gSuddenCmd[0].cid2,gPollPara.gSuddenCmd[0].gid,  gPollPara.gSuddenCmd[0].rtn,&json_buf[13],gPollPara.gSuddenCmd[0].ver);
			}
			else
			{
				ptr_len= snprintf(ptr, remaining,"{\"cid1\":%u,\"cid2\":%u,\"gid\":%u,\"rtn\":%u,\"err\":-3}",gPollPara.gSuddenCmd[0].cid1, gPollPara.gSuddenCmd[0].cid2,gPollPara.gSuddenCmd[0].gid,  gPollPara.gSuddenCmd[0].rtn);

			}
			
			
			if (ptr_len <= 0 ) 
			 {
				return NULL;  // 写入失败
			 }
			 
	
			ptr += ptr_len;
			remaining -= ptr_len;
			 
		
		 // 写入尾部

		memcpy(ptr, "}", 1);
		ptr += 1;

		// 添加字符串结束符
		*ptr = '\0';
		remaining-=2;
			 
		if(remaining<0)
		{
			return NULL;
		}
		
		return json_temp;
	
	
	}
	else if(Suddentype==2)	
	{
		if (gPollPara.gSuddCount == 0) 
		{
			return NULL;
		}
		

		// 写入固定头部
		const char* fixed_header = "{\"data\":{\"resp\":[";
		size_t header_len = strlen(fixed_header);
		if (header_len >= remaining) return NULL;
		
		memcpy(ptr, fixed_header, header_len);
		ptr += header_len;
		remaining -= header_len;

		// 循环添加所有项目
		for (uint8_t i = 0; i < gPollPara.gSuddCount; i++) 
		{
			int ptr_len=0;
			// 为每个项目预留足够空间
			//pollSelct(&gPollPara.gSuddenCmd[i]);	
			//调用回调
			 if (callbackfun) 
			 {
				  callbackfun(&gPollPara.gSuddenCmd[i],json_buf);
			 }
			 else
			 {
				 return NULL;  // 写入失败
			 }
		 
			// 写入项目开始: {"cid1":
			
			if( gPollPara.gSuddenCmd[i].rtn==0)
			{
				ptr_len= snprintf(ptr, remaining,"{\"cid1\":%u,\"cid2\":%u,\"gid\":%u,\"rtn\":%u,\"data\":\"%s\",\"version\":%u}",gPollPara.gSuddenCmd[i].cid1, gPollPara.gSuddenCmd[i].cid2,gPollPara.gSuddenCmd[i].gid,  gPollPara.gSuddenCmd[i].rtn,&json_buf[13],gPollPara.gSuddenCmd[i].ver);
			}
			else
			{
				ptr_len= snprintf(ptr, remaining,"{\"cid1\":%u,\"cid2\":%u,\"gid\":%u,\"rtn\":%u,\"err\":-3}",gPollPara.gSuddenCmd[i].cid1, gPollPara.gSuddenCmd[i].cid2,gPollPara.gSuddenCmd[i].gid,  gPollPara.gSuddenCmd[i].rtn);

			}
			
			 if (ptr_len <= 0 ) 
			 {
				return NULL;  // 写入失败
			 }
			 
	
			ptr += ptr_len;
			remaining -= ptr_len;
			
			// 添加逗号（最后一项除外）
			if (i < gPollPara.gSuddCount - 1)
			{
				*ptr++ = ',';
				remaining -= 1;
			}
			
			
		}

		// 写入尾部

		memcpy(ptr, "]}}", 3);
		ptr += 3;
		// 添加字符串结束符
		*ptr = '\0';
		
		remaining-=4;
		
		if(remaining<0)
		{
			return NULL;
		}
		
		return json_temp;
	}
	return NULL;
}




