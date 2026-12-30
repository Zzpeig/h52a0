#include "4gNetWork.h"
#include <string.h>
extern u8 SETREST[];// 4G模块重启AT指令(定义在4gNetWork.cpp)
#include "./BSP/UPGRADE_CODE/UpgradeCode.h"   /* FONT_STAGE_BASE/FontStageMoveToRun/FontRunPtrRefresh */
u32 Binlen=0;
char sha256_result[65]; // 存储结果
u32 Download_Addr =0;



// 循环右移宏（适配ARM架构，避免移位溢出）
#define ROTR(x, n) (((x >> (n % 32)) | (x << (32 - (n % 32)))) & 0xFFFFFFFFUL)

// SHA-256标准64个常量（查表核心，只读存储，节省RAM）
static const uint32_t sha256_constants[] __attribute__((section(".rodata"))) = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

static void sha256_transform(uint32_t state[8], const uint8_t block[64]) {
    static uint32_t w[64];
    uint32_t a, b, c, d, e, f, g, h, t1, t2;
    int i;

    // 步骤1：将512位块转为64个32位字（大端序+掩码）
    for (i = 0; i < 16; i++) {
        w[i] = (((uint32_t)block[4*i] << 24) |
               ((uint32_t)block[4*i+1] << 16) |
               ((uint32_t)block[4*i+2] << 8) |
               ((uint32_t)block[4*i+3])) & 0xFFFFFFFFUL;
    }

    // 步骤2：扩展w[16]-w[63]（SHA-256标准消息扩展）
    for (i = 16; i < 64; i++) {
        // S0（消息扩展）：ROTR(x,7) ^ ROTR(x,18) ^ (x>>3)
        uint32_t s0 = (ROTR(w[i-15], 7) ^ ROTR(w[i-15], 18) ^ (w[i-15] >> 3)) & 0xFFFFFFFFUL;
        // S1（消息扩展）：ROTR(x,17) ^ ROTR(x,19) ^ (x>>10)
        uint32_t s1 = (ROTR(w[i-2], 17) ^ ROTR(w[i-2], 19) ^ (w[i-2] >> 10)) & 0xFFFFFFFFUL;
        w[i] = (w[i-16] + s0 + w[i-7] + s1) & 0xFFFFFFFFUL;
    }

    // 步骤3：初始化工作变量
    a = state[0];
    b = state[1];
    c = state[2];
    d = state[3];
    e = state[4];
    f = state[5];
    g = state[6];
    h = state[7];

    // 步骤4：64轮压缩（SHA-256标准参数，修正移位位数）
    for (i = 0; i < 64; i++) {
        // Σ1（压缩函数e的运算）：ROTR(e,6) ^ ROTR(e,11) ^ ROTR(e,25)（SHA-256标准）
        uint32_t S1 = (ROTR(e, 6) ^ ROTR(e, 11) ^ ROTR(e, 25)) & 0xFFFFFFFFUL;
        // Ch函数：(e & f) ^ ((~e) & g)
        uint32_t ch = ((e & f) ^ ((~e) & g)) & 0xFFFFFFFFUL;
        t1 = (h + S1 + ch + sha256_constants[i] + w[i]) & 0xFFFFFFFFUL;
        
        // Σ0（压缩函数a的运算）：ROTR(a,2) ^ ROTR(a,13) ^ ROTR(a,22)（SHA-256标准）
        uint32_t S0 = (ROTR(a, 2) ^ ROTR(a, 13) ^ ROTR(a, 22)) & 0xFFFFFFFFUL;
        // Maj函数：(a & b) ^ (a & c) ^ (b & c)
        uint32_t maj = ((a & b) ^ (a & c) ^ (b & c)) & 0xFFFFFFFFUL;
        t2 = (S0 + maj) & 0xFFFFFFFFUL;

        // 更新工作变量
        h = g;
        g = f;
        f = e;
        e = (d + t1) & 0xFFFFFFFFUL;
        d = c;
        c = b;
        b = a;
        a = (t1 + t2) & 0xFFFFFFFFUL;
    }

    // 步骤5：更新哈希状态（掩码保障32位）
    state[0] = (state[0] + a) & 0xFFFFFFFFUL;
    state[1] = (state[1] + b) & 0xFFFFFFFFUL;
    state[2] = (state[2] + c) & 0xFFFFFFFFUL;
    state[3] = (state[3] + d) & 0xFFFFFFFFUL;
    state[4] = (state[4] + e) & 0xFFFFFFFFUL;
    state[5] = (state[5] + f) & 0xFFFFFFFFUL;
    state[6] = (state[6] + g) & 0xFFFFFFFFUL;
    state[7] = (state[7] + h) & 0xFFFFFFFFUL;
}

/**
 * @brief GD32专用SHA-256计算函数（最终稳定版）
 * @param data 输入数据指针
 * @param len 输入数据长度（字节）
 * @param out 输出64字节的十六进制SHA-256结果（需提前分配空间）
 */


void gd32_sha256(const uint8_t *data, uint32_t len, char *out) {
    uint32_t state[8] = {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
    };
    uint8_t buffer[64];
    uint32_t i;
    uint32_t rem_len;
    uint64_t bit_len = (uint64_t)len * 8;

    // 1) Process all complete 64-byte blocks.
    i = 0;
    while ((i + 64) <= len) {
        sha256_transform(state, data + i);
        i += 64;
    }

    // 2) Build final block(s) with SHA-256 padding.
    rem_len = len - i;
    memset(buffer, 0, sizeof(buffer));
    if (rem_len > 0) {
        memcpy(buffer, data + i, rem_len);
    }
    buffer[rem_len] = 0x80;

    // If there is no room for length, emit one extra block.
    if (rem_len >= 56) {
        sha256_transform(state, buffer);
        memset(buffer, 0, sizeof(buffer));
    }

    // Append original bit length in big-endian.
    buffer[56] = (uint8_t)((bit_len >> 56) & 0xFF);
    buffer[57] = (uint8_t)((bit_len >> 48) & 0xFF);
    buffer[58] = (uint8_t)((bit_len >> 40) & 0xFF);
    buffer[59] = (uint8_t)((bit_len >> 32) & 0xFF);
    buffer[60] = (uint8_t)((bit_len >> 24) & 0xFF);
    buffer[61] = (uint8_t)((bit_len >> 16) & 0xFF);
    buffer[62] = (uint8_t)((bit_len >> 8) & 0xFF);
    buffer[63] = (uint8_t)(bit_len & 0xFF);
    sha256_transform(state, buffer);

    // 3) Convert digest to hex.
    {
        const char hex_chars[] = "0123456789abcdef";
        for (i = 0; i < 8U; i++) {
            out[i*8 + 0] = hex_chars[(state[i] >> 28) & 0x0F];
            out[i*8 + 1] = hex_chars[(state[i] >> 24) & 0x0F];
            out[i*8 + 2] = hex_chars[(state[i] >> 20) & 0x0F];
            out[i*8 + 3] = hex_chars[(state[i] >> 16) & 0x0F];
            out[i*8 + 4] = hex_chars[(state[i] >> 12) & 0x0F];
            out[i*8 + 5] = hex_chars[(state[i] >> 8) & 0x0F];
            out[i*8 + 6] = hex_chars[(state[i] >> 4) & 0x0F];
            out[i*8 + 7] = hex_chars[state[i] & 0x0F];
        }
    }
    out[64] = '\0';
}






// 解析4字节整数
u8* parse_u32(u8* ptr, u32 * value,u8 * startbuf) 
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
	
    while (*ptr >= '0' && *ptr <= '9') 
	{
        temp = temp * 10 + (*ptr - '0');
        ptr++;
		if (ptr >= startbuf + maxlen)
		{
			ptr = startbuf;
		}
    }
    if (temp > 10000000) return NULL; // 防止超出uint32_t范围
    *value = (uint32_t)temp;
    return ptr;
}

//HTTP升级处理
void HttpCo:: HttpUpDeal()
{	
	if(Uptry>=1)		
	{
//		u8 oddFlag=0;	//奇数标志位
		u16 Flen=0;		//当前帧已写入FALSH数量
//		u16 keepbuf=0;
		u16 data_len=0;
		u16 i_len=0;
		u8 *fbuf=NULL;
		u32 GetFound=0;//FLASH每次+2
		u16 Getlen=0;
		s32 actlengtest=0;//flash要写的长度
				
		char TopCheck[100]={0};
		char pyloadCheck[100]={0};
		sprintf(TopCheck, "/sys/a1xZleLqoYT/%s/thing/event/property/post",Device_Code);	//输入设备唯一码char TopCheck[100]={0};
		
		// HTTP未连接：升级中只允许处理断线重连，不进入HTTP数据解析
		// ZY型号HTTP数据帧(cid=1)发送失败：收到+MIPSEND: 1,0则重启4G，从当前断点续传
		if(g4GModel == MODEL_ZY)
		{
			u8 *pSendErr=NULL;
			if(poswrite<posread) poslength=USART_REC_SIZE-posread+poswrite;
			else poslength=poswrite-posread;
			pSendErr=find_substring_cyclic(Uart4G_Rxbuf,posread,"+MIPSEND: 1,0",poslength);
			if(pSendErr != NULL)
			{
				posread=poswrite;
				poslength=0;
				HttpResumeAfterReset=1;// 重启后从当前断点续传
				HttpNeedRelink=0;
				HttpRelinking=0;
				gNetCo.Queue_Init(&uartQueue);//清空队列
				Uart4Gtimeout=0;
				while(UART4G.isSendComplete() == false)
				{
					if(Uart4Gtimeout==10) break;
				}
				Uart4Gtimeout=(-1);
				UART4G.send((u8*)SETREST,strlen((char*)SETREST));//重启4G
				Set_Reset4G;//硬件复位
				Netinit=0;//重新初始化
				return ;
			}
		}
		// 4G模块重启后，等待初始化和MQTT恢复完成，再重连HTTP并续传当前分片
		if(HttpResumeAfterReset == 1 && Netinit==1 && gpingflag==0 && AtSet_Flag==0 && uartQueue.uart4Gque.count==0)
		{
			HttpResumeAfterReset=0;
			HttpNeedRelink=1;
		}

		if(HTTPNetstatus == 0)
		{
			// 有重连请求：清请求、置重连中，然后发送HTTP连接AT指令
			if(HttpNeedRelink == 1)
			{
				HttpNeedRelink=0;

				if(Uptry>3)
				{
					Uptry=0;
					HttpRelinking=0;
					gMqttCo.MQTT_Publish(TopCheck,"{\"id\":\"1\",\"version\":\"1.0\",\"params\":{\"YDT:process\":103},\"sys\":{\"ack\":1}}");
					FlFound=0;
					flashunlockflag=0;
					fmc_lock();
					AtSet_Flag=0;
					ResetCount=-1;
					uartHttpRx.Posread=uartHttpRx.Poswrite;
					uartHttpRx.Length=0;
					return ;
				}

				// 标记正在等待HTTP连接成功，避免重复发起连接
				// 重新发起TCP连接前清空4G发送队列，丢弃该连接残留的旧MIPOPEN/MIPSEND/GET帧，
				// 否则新连接指令会排在旧数据帧之后，未建链先发MIPSEND触发+CME ERROR: 552
				memset(&uartQueue.uart4Gque, 0, sizeof(uartQueue.uart4Gque));

				HttpRelinking=1;
				Uptry++;
				retry=MAX_RETRY;
				AtSet_Flag=0;
				ResetCount=-1;
				uartHttpRx.Posread=uartHttpRx.Poswrite;
				uartHttpRx.Length=0;
				gMqttCo.AIR780E_EstablishTCPConnection(1, LoadIP, parse_port_u16(LoadPort));
			}
			return ;
		}

		// HTTP连接已恢复：补发从当前断点开始的GET请求
		if(HttpRelinking == 1)
		{
			HttpRelinking=0;
			AtSet_Flag=0;
			ResetCount=-1;
			sprintf(GETHTTPDATA, "GET %s HTTP/1.1\r\nHost: %s\r\nRange: bytes=%d-%d\r\n\r\n", urlload, LoadIP,startbytes,endbytes);
			gNetCo.Net_SET((u8*)GETHTTPDATA,strlen(GETHTTPDATA),12,1);
			return ;
		}

		// 只处理HTTP数据帧(type=12)超时；type=3连接帧超时由AT_Deal重发
		if(ResetCount==(-1) && AtSet_Flag==1 && AtType==12)
		{
			if(Uptry>3)
			{
				Uptry=0;
				HttpNeedRelink=0;
				HttpRelinking=0;
				gMqttCo.MQTT_Publish(TopCheck,"{\"id\":\"1\",\"version\":\"1.0\",\"params\":{\"YDT:process\":103},\"sys\":{\"ack\":1}}");
				FlFound=0;
				flashunlockflag=0;
				fmc_lock();
				AtSet_Flag=0;
				uartHttpRx.Posread=uartHttpRx.Poswrite;
				uartHttpRx.Length=0;
				return ;
			}

			Uptry++;
			AtSet_Flag=0;
			sprintf(GETHTTPDATA, "GET %s HTTP/1.1\r\nHost: %s\r\nRange: bytes=%d-%d\r\n\r\n", urlload, LoadIP,startbytes,endbytes);
			gNetCo.Net_SET((u8*)GETHTTPDATA,strlen(GETHTTPDATA),12,1);
			return ;
		}
		else if(uartHttpRx.Length>0 )
		{
			u16 reclentmp=0;
						fbuf=find_substring_cyclic(uartHttpRx.HTTPRxbuf,uartHttpRx.Posread, "Content-Range: ",uartHttpRx.Length);
						if(fbuf != NULL )
						{
							reclentmp=fbuf-uartHttpRx.HTTPRxbuf;
							
							fbuf=find_substring_cyclic(uartHttpRx.HTTPRxbuf,reclentmp, "/",uartHttpRx.Length);
							
							//获取文件大小
							parse_u32(fbuf, &Binlen,uartHttpRx.HTTPRxbuf);	//限制10M文件   
							
						}
						else
						{
							return ;
						}
						fbuf=find_substring_cyclic(uartHttpRx.HTTPRxbuf,uartHttpRx.Posread, "Content-Length: ",uartHttpRx.Length);
						if(fbuf != NULL )
						{
							parse_u16(fbuf, &Getlen,uartHttpRx.HTTPRxbuf);
							checkstr(uartHttpRx.HTTPRxbuf,HTTP_REC_SIZE,uartHttpRx.Posread,uartHttpRx.Length, "\r\n\r\n");	//目的 获取http包头relen
							fbuf=find_substring_cyclic(uartHttpRx.HTTPRxbuf,uartHttpRx.Posread,  "\r\n\r\n",uartHttpRx.Length);
							if(fbuf != NULL)
							{
								data_len=uartHttpRx.Length-relen-4;//实际长度 - http头 - 4（换行符）
								if(data_len<Getlen)  //要收齐所有数据 才进行写入操作 否则容易引起中断操作导致写入失败
								{
									return ;
								}
									
								if(data_len>0 && flashunlockflag==0)//数据长度>0							
								{
									fmc_unlock();//解锁flash   函数会自己检测是否处于解锁状态
									 FlFound=0;
									flashunlockflag=1;
									u32 beralen=0;	//要擦除页数
									if(Binlen%4096>0)
									{
										
										beralen=(Binlen/4096+1);
									}
									else
									{
										beralen=Binlen/4096;
									}
									
								  fmc_flag_clear(FMC_FLAG_END | FMC_FLAG_OPERR | FMC_FLAG_WPERR | FMC_FLAG_PGMERR | FMC_FLAG_PGSERR);
									for(u32 i=0;i<beralen;i++)
									{
										fmc_page_erase(Download_Addr+(i*4096));
										
									}
									
									
								}
								
									uartHttpRx.Posread+=relen+4;
									uartHttpRx.Length=uartHttpRx.Poswrite-uartHttpRx.Posread;

									
									GetFound=FlFound;//开始写入前记录，目的重发时继续上一次的位置写入FLASH
									while(Flen<Getlen && flashunlockflag==1)
									{	
										
										
										actlengtest=uartHttpRx.Length;//数据长度部分
										
										if(actlengtest>0)
										{
											
											i_len=(actlengtest/4);
											 for(u32 i=0;i<i_len;i++)
											{
												uint32_t primask_value; // 保存中断状态的变量
												 // ========== 进入临界区：保存状态 + 关闭中断 ==========
												primask_value = __get_PRIMASK(); // 读取当前PRIMASK寄存器值（0=中断开启，1=中断关闭）
												__disable_irq(); // 关闭全局可屏蔽中断
												fmc_state_enum fmc_state;
												fmc_flag_clear(FMC_FLAG_END | FMC_FLAG_OPERR | FMC_FLAG_WPERR | FMC_FLAG_PGMERR | FMC_FLAG_PGSERR);
												
												fmc_state = fmc_word_program(Download_Addr+GetFound, *(u32*)(fbuf));
												
											  __set_PRIMASK(primask_value); // 恢复原有中断状态
												
												GetFound+=4;
												Flen+=4;
												fbuf+=4;
												uartHttpRx.Posread+=4;
												 
											}
											actlengtest=0;
											if(Flen>=Getlen )
											{
												ResetCount=-1;
												Uptry=1;
												FlFound+=Getlen;
												startbytes+=1024;
												endbytes+=1024;
												
												uartHttpRx.Posread=0;
												uartHttpRx.Poswrite=0;
												uartHttpRx.Length=0;
                                                                                                
												
												if(FlFound<Binlen)
												{
													u8 upprocess=0;
													if(Binlen>0)
													{
														upprocess=FlFound*100 /Binlen;
													}
													
													sprintf(TopCheck, "/sys/a1xZleLqoYT/%s/thing/event/property/post",Device_Code);	//输入设备唯一码
													// 同一进度不重复上报
													if(upprocess != LastUpProcess)
													{
														sprintf(pyloadCheck, "{\"id\":\"1\",\"version\":\"1.0\",\"params\":{\"YDT:process\":%d},\"sys\":{\"ack\":1}}",upprocess);	//输入设备唯一码
														gMqttCo.MQTT_Publish(TopCheck,pyloadCheck);
														LastUpProcess=upprocess;
													}
												}
												
												
											}
										}
										else if(ResetCount==(-1))	//在while里超时没收齐重发这一帧   ,若发了超时无响应则应该重发3次
										{
											retry=MAX_RETRY;
											AtSet_Flag=0;
											Uptry++;
											//理论上来讲10s的超时，无数据HTTP会自动踢掉
											sprintf(GETHTTPDATA, "GET %s HTTP/1.1\r\nHost: %s\r\nRange: bytes=%d-%d\r\n\r\n", urlload, LoadIP,startbytes,endbytes);
											
											if(find_substring_cyclic(uartHttpRx.HTTPRxbuf,uartHttpRx.Posread, CloseFlag,uartHttpRx.Length)!=NULL)
											{
												gMqttCo.AIR780E_EstablishTCPConnection(1, LoadIP, parse_port_u16(LoadPort));
											}
											gNetCo.Net_SET((u8*)GETHTTPDATA,strlen(GETHTTPDATA),12,1);
											return ;
										}
										
										if(FlFound>=Binlen && flashunlockflag==1)
										{
											
											
											Uptry=0;
											flashunlockflag=0;
											fmc_lock();//上锁flash
											
											/******开始从FLASH中拿数据相加校验**********/
											
											gd32_sha256((uint8_t *)Download_Addr, Binlen, sha256_result);
											
											
											
											AtSet_Flag=0;
											uartHttpRx.Posread=uartHttpRx.Poswrite;
											uartHttpRx.Length=0;
											
											if (strcmp(sha256_rec, sha256_result) == 0)	//校验成功
											{
												FlFound=0;
												
												sprintf(TopCheck, "/sys/a1xZleLqoYT/%s/thing/event/property/post",Device_Code);	//输入设备唯一码
												
												gMqttCo.MQTT_Publish(TopCheck,"{\"id\":\"1\",\"version\":\"1.0\",\"params\":{\"YDT:process\":100},\"sys\":{\"ack\":1}}");
												
												if(Download_Addr==FLASH_BACKUP_START)
												{
													Upflag=1;
												}
												else if(Download_Addr==FONT_STAGE_BASE)
												{
													/* SHA256 已校验暂存区；这里搬到运行区并刷新字模指针，搬失败则保持旧字库不变 */
													if(FontStageMoveToRun(Binlen)) FontRunPtrRefresh();
												}
												return ;
											}
											else	//校验失败
											{
												Download_Addr=0;
												FlFound=0;
												memset(sha256_rec,0,sizeof(sha256_rec));
												gMqttCo.MQTT_Publish(TopCheck,"{\"id\":\"1\",\"version\":\"1.0\",\"params\":{\"YDT:process\":103},\"sys\":{\"ack\":1}}");
												
												return ;
											}
										}
									}
									if(Flen>=Getlen && FlFound<Binlen && flashunlockflag==1)  //收完当前帧数据并且还没下载完成则继续下载
									{
										AtSet_Flag=0;
										sprintf(GETHTTPDATA, "GET %s HTTP/1.1\r\nHost: %s\r\nRange: bytes=%d-%d\r\n\r\n", urlload, LoadIP,startbytes,endbytes);
										gNetCo.Net_SET((u8*)GETHTTPDATA,strlen(GETHTTPDATA),12,1);
									}
				}
			}

		
		}
	}
}
