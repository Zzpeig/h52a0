/************************************************ 
* WKS GD32F470ZIT6核心板
* NOR FLASH(25QXX) 驱动代码  
* 版本：V1.0								  
************************************************/	

#include "./SYSTEM/SPI/spi.h"
#include "./SYSTEM/delay/delay.h"
#include "./SYSTEM/uart/uart.h"
#include "norflash.h"



#define Debug_NorFlash

SPI spi4(SPI_4);

SemaphoreHandle_t g_norflash_spi_mutex = NULL;   // 新增：SPI4 全局递归互斥量

/* 仅在调度器运行后加/放锁：启动前（InitALLPara 等裸跑阶段）单线程无并发，
   且 FreeRTOS 的 Take/Give 不能在调度器未启动时调用（否则访问 TCB → HardFault）。
   运行时（多任务）正常加锁，保护 SPI4 并发访问。 */
static inline void norflash_spi_lock_take(void) {
    if (g_norflash_spi_mutex && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
        xSemaphoreTakeRecursive(g_norflash_spi_mutex, portMAX_DELAY);
    }
}
static inline void norflash_spi_lock_give(void) {
    if (g_norflash_spi_mutex && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
        xSemaphoreGiveRecursive(g_norflash_spi_mutex);
    }
}


uint16_t g_norflash_type = 0;     /* 默认是W25Q128 */

/**
 * @brief       初始化SPI NOR FLASH
 * @param       无
 * @retval      无
 */
int8_t norflash_init(void)//0
{
    uint8_t temp;
	  int8_t spi_ret;

    rcu_periph_clock_enable(RCU_GPIOF);    /* NORFLASH CS脚 时钟使能 */

    /* 设置CS引脚PF6 推挽输出 */
    gpio_mode_set(GPIOF, GPIO_MODE_OUTPUT, GPIO_PUPD_PULLUP, GPIO_PIN_6);
    gpio_output_options_set(GPIOF, GPIO_OTYPE_PP, GPIO_OSPEED_MAX, GPIO_PIN_6);

    NORFLASH_CS(1);                     /* F_CS拉高，取消片选 */

    /* 创建 SPI4 全局递归互斥量（仅一次，调度器启动后调用 norflash_init） */
    if (g_norflash_spi_mutex == NULL) {
        g_norflash_spi_mutex = xSemaphoreCreateRecursiveMutex();
    }

    spi4.init();                        /* 初始化SPI4 */
    spi4.set_speed(SPI_SPEED_4);        /* SPI4 切换到高速状态 30Mhz */
    
   spi_ret = norflash_read_id(&g_norflash_type);   /* 读取FLASH ID. */
	    if(spi_ret != SPI_TRANSFER_SUCCESS ) { 
				
				#ifdef Debug_NorFlash
				
				printf("NorFlash 0 ErrCode %d \n",NORFLASH_OP_ERR);
				 
				#endif
				
				
				
					return NORFLASH_OP_ERR; 
					}
    
    if (g_norflash_type == W25Q256)     /* SPI FLASH为W25Q256, 必须使能4字节地址模式 */
    {
       spi_ret = norflash_read_sr(3,&temp);     /* 读取状态寄存器3，判断地址模式 */
			
			if(spi_ret != SPI_TRANSFER_SUCCESS ) { 
				
				  	#ifdef Debug_NorFlash
				
				printf("NorFlash 0 ErrCode %d \n",NORFLASH_OP_ERR);
				 
				#endif
					return NORFLASH_OP_ERR; 
					}

        if ((temp & 0X01) == 0)         /* 如果不是4字节地址模式,则进入4字节地址模式 */
        {
            spi_ret = norflash_write_enable();    /* 写使能 */
					  if(spi_ret != SPI_TRANSFER_SUCCESS ) { 
							
							   	#ifdef Debug_NorFlash
				
									printf("NorFlash 0 ErrCode %d \n",NORFLASH_OP_ERR);
									 
									#endif
					       return NORFLASH_OP_ERR; 
					   }
						
            temp |= 1 << 1;             /* ADP=1, 上电4位地址模式 */
            spi_ret = norflash_write_sr(3, temp); /* 写SR3 */
						if(spi_ret != SPI_TRANSFER_SUCCESS ) { 
							
							
							   	#ifdef Debug_NorFlash
				
									printf("NorFlash 0 ErrCode %d \n",NORFLASH_OP_ERR);
									 
									#endif
					       return NORFLASH_OP_ERR; 
					   } 
            
            NORFLASH_CS(0);
						 
            spi_ret = spi4.read_write_byte(FLASH_Enable4ByteAddr);    /* 使能4字节地址指令 */
						if(spi_ret != SPI_TRANSFER_SUCCESS ) { 
								  NORFLASH_CS(1);
							    
							   	#ifdef Debug_NorFlash
				
									printf("NorFlash 0 ErrCode %d \n",NORFLASH_OP_ERR);
									 
									#endif
					       return NORFLASH_OP_ERR; 
					   }
						 
            NORFLASH_CS(1);
        }
    }
     return NORFLASH_OK;
    //printf("ID:%x\r\n", g_norflash_type);

}

/**
 * @brief       等待空闲
 * @param       无
 * @retval      无
 */
static int8_t norflash_wait_busy(uint32_t out_time)//1
{
	 uint8_t sr1_val = 0;
    uint32_t timeout = out_time;  // 超时阈值（可根据Flash型号调整，如扇区擦除需增大）

    /* 循环检测BUSY位（SR1的BIT0） */
    while (timeout--)
    {
        /* 1. 读取状态寄存器1（BUSY位所在寄存器） */
        if (norflash_read_sr(1, &sr1_val) != NORFLASH_OK)
        {
					  	#ifdef Debug_NorFlash
				
							printf("NorFlash 1 ErrCode %d \n",NORFLASH_OP_ERR);
							 
							#endif
            return NORFLASH_OP_ERR;  // 读SR失败，直接返回错误
        }

        /* 2. 检测BUSY位：0=空闲，1=忙 */
        if ((sr1_val & 0x01) == 0)
        {
            return NORFLASH_OK;  // BUSY位清零，等待完成
        }

        /* 3. 短延时，降低CPU占用（可选，根据系统需求调整） */
        delay_us(10);
			}
		 /* 超时未清零，返回超时错误 */
				#ifdef Debug_NorFlash
				
				printf("NorFlash 1 ErrCode %d \n",NORFLASH_TIMEOUT_ERR);
				 
				#endif
    return NORFLASH_TIMEOUT_ERR;
}

static int8_t norflash_status_ok(void)
{
	  uint8_t sr1_val = 0 ;
	  int8_t ret = NORFLASH_OK;
	  /* 1. 读取状态寄存器1（BUSY位所在寄存器） */
        if (norflash_read_sr(1, &sr1_val) != NORFLASH_OK)
        {

					  ret = NORFLASH_OP_ERR;  // 新增错误码：写保护
						goto status_err;
        }
	
				// 检测写使能位（WEL位）
				if (!(sr1_val & 0x02))
				{
						ret = NORFLASH_ENABLE_ERR;  // 未写使能
						goto status_err;
				}
				// 检测写保护（WP位或BP位）
				if ((sr1_val & 0x04) || (sr1_val & 0x38))  // 0x04=WP位，0x38=BP[2:0]位
				{
						ret = NORFLASH_WRITE_PROTECT_ERR;  // 新增错误码：写保护
						goto status_err;
				}
			
				

				
				return NORFLASH_OK;
status_err:
				
	  #ifdef Debug_NorFlash
				
		printf("NorFlash 14 ErrCode %d \n",ret);
				 
		#endif
		
    return ret;	
	
}


/**
 * @brief       25QXX写使能
 *   @note      将S1寄存器的WEL置位
 * @param       无
 * @retval      无
 */
int8_t norflash_write_enable(void)//2
{
	  uint8_t spi_ret = SPI_TRANSFER_SUCCESS;
    NORFLASH_CS(0);
    spi_ret = spi4.read_write_byte(FLASH_WriteEnable);   /* 发送写使能 */
	    if(spi_ret != SPI_TRANSFER_SUCCESS){
				NORFLASH_CS(1);
				
				#ifdef Debug_NorFlash
				
				printf("NorFlash 2 ErrCode %d \n",NORFLASH_OP_ERR);
				 
				#endif
				
				return NORFLASH_OP_ERR;
			}
    NORFLASH_CS(1);
		return NORFLASH_OK;
}

/**
 * @brief       25QXX发送地址
 *   @note      根据芯片型号的不同, 发送24ibt / 32bit地址
 * @param       address : 要发送的地址
 * @retval      0或非0
 */
static int8_t norflash_send_address(uint32_t address)//3
{
	  uint8_t spi_ret = SPI_TRANSFER_SUCCESS;
	
	     // 1. 极简地址校验（根据实际Flash最大地址调整，示例取0x2000000）
    if (address >= NORFLASH_MAX_ADDR){
			
				#ifdef Debug_NorFlash
				
				printf("NorFlash 3 ErrCode %d \n",NORFLASH_ADDR_ERR);
				 
				#endif
			
			return NORFLASH_ADDR_ERR;
		}
	
    if (g_norflash_type == W25Q256) /*  只有W25Q256支持4字节地址模式 */
    {
       spi_ret = spi4.read_write_byte((uint8_t)((address)>>24)); /* 发送 bit31 ~ bit24 地址 */
			 	if (spi_ret != SPI_TRANSFER_SUCCESS) goto spi_err;
    } 
    spi_ret = spi4.read_write_byte((uint8_t)((address)>>16));     /* 发送 bit23 ~ bit16 地址 */
			if (spi_ret != SPI_TRANSFER_SUCCESS) goto spi_err;
    spi_ret = spi4.read_write_byte((uint8_t)((address)>>8));      /* 发送 bit15 ~ bit8  地址 */
			if (spi_ret != SPI_TRANSFER_SUCCESS) goto spi_err;
    spi_ret = spi4.read_write_byte((uint8_t)address);             /* 发送 bit7  ~ bit0  地址 */
		 	if (spi_ret != SPI_TRANSFER_SUCCESS) goto spi_err;
		
		
		return NORFLASH_OK;
		
spi_err: // SPI失败统一处理
		NORFLASH_CS(1);
				
				#ifdef Debug_NorFlash
				
				printf("NorFlash 3 ErrCode %d \n",NORFLASH_OP_ERR);
				 
				#endif
    return NORFLASH_OP_ERR;			
		
}

/**
 * @brief       读取25QXX的状态寄存器，25QXX一共有3个状态寄存器
 *   @note      状态寄存器1：
 *              BIT7  6   5   4   3   2   1   0
 *              SPR   RV  TB BP2 BP1 BP0 WEL BUSY
 *              SPR:默认0,状态寄存器保护位,配合WP使用
 *              TB,BP2,BP1,BP0:FLASH区域写保护设置
 *              WEL:写使能锁定
 *              BUSY:忙标记位(1,忙;0,空闲)
 *              默认:0x00
 *
 *              状态寄存器2：
 *              BIT7  6   5   4   3   2   1   0
 *              SUS   CMP LB3 LB2 LB1 (R) QE  SRP1
 *
 *              状态寄存器3：
 *              BIT7      6    5    4   3   2   1   0
 *              HOLD/RST  DRV1 DRV0 (R) (R) WPS ADP ADS
 *
 * @param       regno: 状态寄存器号，范围:1~3
 * @retval      状态寄存器值
 */
int8_t norflash_read_sr(uint8_t regno,uint8_t *ret)//4
{
	   
	
    uint8_t byte = 0, command = 0;
    uint8_t spi_ret = SPI_TRANSFER_SUCCESS;
	
	   /* 1. 校验寄存器号合法性 */
    if (regno < 1 || regno > 3)
    {
			  NORFLASH_CS(1);
				
				#ifdef Debug_NorFlash
				
				printf("NorFlash 4 ErrCode %d \n",NORFLASH_PARAM_ERR);
				 
				#endif
			
        return NORFLASH_PARAM_ERR;
    }
	
	
    switch (regno)
    {
        case 1:
            command = FLASH_ReadStatusReg1;  /* 读状态寄存器1指令 */
            break;

        case 2:
            command = FLASH_ReadStatusReg2;  /* 读状态寄存器2指令 */
            break;

        case 3:
            command = FLASH_ReadStatusReg3;  /* 读状态寄存器3指令 */
            break;

        default:
					
				  #ifdef Debug_NorFlash
				
				  printf("NorFlash 4 ErrCode %d \n",NORFLASH_PARAM_ERR);
				 
				  #endif
				  
           return NORFLASH_PARAM_ERR; // 冗余保护
    }
		
		
  
    NORFLASH_CS(0);
    spi_ret = spi4.read_write_byte(command);      /* 发送读寄存器命令 */
		
		if (spi_ret != SPI_TRANSFER_SUCCESS) goto spi_err;
		
    spi_ret = spi4.read_write_byte(0Xff,&byte);  /* 读取一个字节 */
					
	  if (spi_ret != SPI_TRANSFER_SUCCESS) goto spi_err;
		
    NORFLASH_CS(1);
		
    
		if(ret != NULL)
		{			
			  *ret = byte;
			
		}
					
    return NORFLASH_OK;
		
spi_err: // SPI失败统一处理
    NORFLASH_CS(1);
		
		#ifdef Debug_NorFlash
				
		printf("NorFlash 4 ErrCode %d \n",NORFLASH_OP_ERR);
				 
		#endif
		
    return NORFLASH_OP_ERR;			
		
}

/**
 * @brief       写25QXX状态寄存器
 *   @note      寄存器说明见norflash_read_sr函数说明
 * @param       regno: 状态寄存器号，范围:1~3
 * @param       sr   : 要写入状态寄存器的值
 * @retval      无
 */
int8_t norflash_write_sr(uint8_t regno, uint8_t sr)//5
{
    uint8_t command = 0;
	   uint8_t spi_ret = SPI_TRANSFER_SUCCESS;
	
	    /* 1. 校验寄存器号合法性 */
    if (regno < 1 || regno > 3)
    {
        
			      #ifdef Debug_NorFlash
				
						printf("NorFlash 5 ErrCode %d \n",NORFLASH_PARAM_ERR);
								 
						#endif
			
			   return NORFLASH_PARAM_ERR;
    }

    switch (regno)
    {
        case 1:
            command = FLASH_WriteStatusReg1;  /* 写状态寄存器1指令 */
            break;

        case 2:
            command = FLASH_WriteStatusReg2;  /* 写状态寄存器2指令 */
            break;

        case 3:
            command = FLASH_WriteStatusReg3;  /* 写状态寄存器3指令 */
            break;

        default:
					
				   	#ifdef Debug_NorFlash
				
						printf("NorFlash 5 ErrCode %d \n",NORFLASH_PARAM_ERR);
								 
						#endif
				
           return NORFLASH_PARAM_ERR; // 冗余保护
    }
   
    NORFLASH_CS(0);
    spi_ret = spi4.read_write_byte(command);  /* 发送写状态寄存器命令 */
		if (spi_ret != SPI_TRANSFER_SUCCESS) goto spi_err;
				
    spi_ret = spi4.read_write_byte(sr);       /* 写入一个字节 */
		if (spi_ret != SPI_TRANSFER_SUCCESS) goto spi_err;
						
    NORFLASH_CS(1);
		
		return NORFLASH_OK;
					
spi_err: // SPI失败统一处理
    NORFLASH_CS(1);
		
		#ifdef Debug_NorFlash
				
		printf("NorFlash 5 ErrCode %d \n",NORFLASH_OP_ERR);
				 
		#endif
		
    return NORFLASH_OP_ERR;	
					
					
}

/**
 * @brief       读取芯片ID
 * @param       无
 * @retval      FLASH芯片ID
 *   @note      芯片ID列表见: norflash.h, 芯片列表部分
 */
int16_t norflash_read_id(uint16_t *ret)//6
{
    uint8_t tmph, tmpl;
    uint8_t spi_ret;

    // 1. 最简参数校验：空指针直接返回错误
	   
	  
    if (ret == NULL){
			
			#ifdef Debug_NorFlash
				
			printf("NorFlash 6 ErrCode %d \n",NORFLASH_PARAM_ERR);
								 
			#endif
			
			return NORFLASH_PARAM_ERR;
		}

    NORFLASH_CS(0);
    // 2. 发送读ID命令 + 空字节（分步检测SPI，仅保留核心失败判断）
    spi_ret = spi4.read_write_byte(FLASH_ManufactDeviceID);
    if (spi_ret != SPI_TRANSFER_SUCCESS) goto spi_err; // 失败直接跳转

    spi4.read_write_byte(0);    // 无关紧要的空字节，无需检测
    spi4.read_write_byte(0);
    spi4.read_write_byte(0);

    // 3. 读取ID（检测关键SPI步骤）
    spi_ret = spi4.read_write_byte(0xFF, &tmph);
    if (spi_ret != SPI_TRANSFER_SUCCESS) goto spi_err;
    spi_ret = spi4.read_write_byte(0xFF, &tmpl);
    if (spi_ret != SPI_TRANSFER_SUCCESS) goto spi_err;

    NORFLASH_CS(1);
    // 4. 赋值+返回ID（非负数，区分错误码）
    *ret = (tmph << 8) | tmpl;
    return NORFLASH_OK;

spi_err: // SPI失败统一处理
    NORFLASH_CS(1);
		
			#ifdef Debug_NorFlash
				
			printf("NorFlash 6 ErrCode %d \n",NORFLASH_OP_ERR);
								 
			#endif
		
    return NORFLASH_OP_ERR;
}

int8_t norflash_read(uint8_t *pbuf, uint32_t addr, uint16_t datalen)//7
{
    uint16_t i;
    uint8_t spi_ret = SPI_TRANSFER_SUCCESS;
	
	  norflash_spi_lock_take();  /* 取 SPI4 锁 */

	  if (pbuf == NULL || datalen == 0 || addr >= NORFLASH_MAX_ADDR){
			#ifdef Debug_NorFlash
				
			printf("NorFlash 7 ErrCode %d \n",NORFLASH_PARAM_ERR);
								 
			#endif
			norflash_spi_lock_give();
			return NORFLASH_PARAM_ERR;
		}
	

    NORFLASH_CS(0);
     spi_ret = spi4.read_write_byte(FLASH_ReadData);       /* 发送读取命令 */
	  if(spi_ret != SPI_TRANSFER_SUCCESS ) goto spi_err ;
	   
    spi_ret =  norflash_send_address(addr);                /* 发送地址 */
	  if(spi_ret != NORFLASH_OK ) goto spi_err;
    
    for(i=0;i<datalen;i++)
    {
       spi_ret =  spi_ret = spi4.read_write_byte(0XFF,&pbuf[i]);   /* 循环读取 */
			  if(spi_ret != SPI_TRANSFER_SUCCESS ) goto spi_err;
			
    }
    
    NORFLASH_CS(1);
		norflash_spi_lock_give();  /* 释放 SPI4 锁 */
		return NORFLASH_OK ;
		
	spi_err: // SPI失败统一处理
    NORFLASH_CS(1);
		norflash_spi_lock_give();  /* 释放 SPI4 锁 */
		
		#ifdef Debug_NorFlash
				
		printf("NorFlash 7 ErrCode %d \n",NORFLASH_OP_ERR);
								 
		#endif
		
		
    return NORFLASH_OP_ERR;		
		
}


int8_t norflash_write_16Byte(uint8_t *pbuf, uint32_t addr, uint16_t datalen)//8
{
    uint16_t i;
    int8_t spi_ret = SPI_TRANSFER_SUCCESS;
	  int8_t ret = NORFLASH_OK;
	  uint8_t g_norflash_buf[16]={0};

	  norflash_spi_lock_take();  /* 取 SPI4 锁（内部 norflash_read 递归取锁合法） */

	   /* 1. 参数合法性校验（极简） */
    if (pbuf == NULL || datalen == 0 || datalen >16){
    
			  ret = NORFLASH_PARAM_ERR;
        goto write_err; // 失败跳转，统一关闭片选
			 
    }

		    
		
		
		 if (norflash_read(g_norflash_buf, addr, datalen) != NORFLASH_OK){
					ret = NORFLASH_WRITE_IO_ERR;
          goto write_err; // 失败跳转，统一关闭片选
      }
		
		
		  for(uint8_t i=0 ; i<datalen; i++){
				  
				  if( g_norflash_buf[i] != 0xFF){
						
							ret = NORFLASH_WRITE_PROTECT_ERR;
              goto write_err; // 失败跳转，统一关闭片选
						
					}
						
			}
		
		
		/* 2. 写使能（检测SPI失败） */
    spi_ret = norflash_write_enable(); // 需改造norflash_write_enable返回SPI状态
    if (spi_ret != SPI_TRANSFER_SUCCESS)
    {

			  ret = NORFLASH_OP_ERR;
        goto write_err; // 失败跳转，统一关闭片选
    }

		spi_ret = norflash_status_ok();
		if(spi_ret != NORFLASH_OK)
		{


			  ret = NORFLASH_OP_ERR;
        goto write_err; // 失败跳转，统一关闭片选
    
		}
		
		 spi_ret = norflash_wait_busy(50000);  /* 等待上一次写入结束（改动 B：收紧 167s→500ms） */
		if (spi_ret != SPI_TRANSFER_SUCCESS)
		{
				ret = NORFLASH_TIMEOUT_ERR;
				goto write_err;
		}
		
		
		NORFLASH_CS(0);	
		
		/* 3. 发送写页命令（检测SPI失败） */
    spi_ret = spi4.read_write_byte(FLASH_PageProgram);
    if (spi_ret != SPI_TRANSFER_SUCCESS)
    {
        ret = NORFLASH_OP_ERR;
        goto write_err; // 失败跳转，统一关闭片选
    }
		
    /* 4. 发送地址（复用地址发送函数的错误检测） */
    spi_ret = norflash_send_address(addr);
    if (spi_ret != NORFLASH_OK)
    {
        spi_ret = NORFLASH_ADDR_ERR;
        goto write_err;
    }
		
		
     /* 5. 循环写入数据（检测每一步SPI） */
    for(i=0;i<datalen;i++)
    {
        spi_ret = spi4.read_write_byte(pbuf[i]);          /* 循环写 */
			  if (spi_ret != SPI_TRANSFER_SUCCESS)
        {
            ret = NORFLASH_WRITE_IO_ERR;
            goto write_err;
        }
    }
    
    NORFLASH_CS(1);
    spi_ret = norflash_wait_busy(50000);  /* 等待写入结束（改动 B：收紧 167s→500ms） */
		if (spi_ret != SPI_TRANSFER_SUCCESS)
		{
				ret = NORFLASH_TIMEOUT_ERR;
				goto write_err;
		}
		
		 norflash_spi_lock_give();  /* 释放 SPI4 锁 */
		 return NORFLASH_OK;
		/* 错误统一处理：关闭片选，返回错误码 */
write_err:

		 norflash_spi_lock_give();  /* 释放 SPI4 锁 */
		
		 #ifdef Debug_NorFlash
				
		 printf("NorFlash 15 ErrCode %d \n",ret);
								 
		 #endif
		
    NORFLASH_CS(1);
    return ret;
}

///**
// * @brief       擦除整个芯片
// *   @note      等待时间超长...
// * @param       无
// * @retval      无
// */
int8_t norflash_erase_chip(void)//11
{
       uint8_t spi_ret = SPI_TRANSFER_SUCCESS;
    int8_t ret = NORFLASH_OK;

    /* 1. 写使能 + 检测失败 */
    spi_ret = norflash_write_enable(); // 依赖改造后的写使能函数（返回SPI状态）
    if (spi_ret != SPI_TRANSFER_SUCCESS)
    {
			  ret = NORFLASH_OP_ERR;
        goto erase_err; // 失败跳转，统一关闭片选	
    }

    /* 2. 等待Flash空闲（擦除前确保无其他操作） */
    spi_ret = norflash_wait_busy(500000);  /* 改动 B：收紧默认 167s→5s */
    if (spi_ret != NORFLASH_OK)
    {
			  ret = NORFLASH_TIMEOUT_ERR;
        goto erase_err; // 失败跳转，统一关闭片选
    }

    /* 3. 发送芯片擦除命令 + SPI错误检测 */
    NORFLASH_CS(0);
    spi_ret = spi4.read_write_byte(FLASH_ChipErase); // 发送整片擦除指令0xC7
    if (spi_ret != SPI_TRANSFER_SUCCESS)
    {
   			ret = NORFLASH_OP_ERR;
        goto erase_err; // 失败跳转，统一关闭片选
    }
    NORFLASH_CS(1);

    /* 4. 等待擦除完成（整片擦除耗时极长，需放大超时阈值） */
    spi_ret =norflash_wait_busy(200000); // 整片擦除忙等待（改动 B：收紧默认 167s→2s）
    if (spi_ret != NORFLASH_OK)
    {
			  ret = NORFLASH_TIMEOUT_ERR;
        goto erase_err; // 失败跳转，统一关闭片选
    }

    return NORFLASH_OK;

/* 错误统一处理：复位片选，返回错误码 */
erase_err:
    NORFLASH_CS(1);
		
		 #ifdef Debug_NorFlash	
		 printf("NorFlash 11 ErrCode %d \n",ret);					 
		 #endif 
		
    return ret;
}

///**
// * @brief       擦除一个扇区
// *   @note      注意,这里是扇区地址,不是字节地址!!
// *              擦除一个扇区的最少时间:150ms
// *
// * @param       saddr : 扇区地址 根据实际容量设置
// * @retval      无
// */
int8_t norflash_erase_sector(uint32_t saddr)//12
{
    uint32_t phy_addr; // 物理地址（saddr × 4096）
    uint8_t spi_ret = SPI_TRANSFER_SUCCESS;
    int8_t ret = NORFLASH_OK;

	  norflash_spi_lock_take();  /* 取 SPI4 锁 */

    /* 1. 计算物理地址 + 校验地址合法性（避免越界） */
    phy_addr = saddr * NORFLASH_SECTOR_SIZE;
    if (phy_addr >= NORFLASH_MAX_ADDR)
    {
        //return NORFLASH_PARAM_ERR; // 扇区编号过大，物理地址超界
			  ret = NORFLASH_PARAM_ERR;
        goto erase_err; // 失败跳转，统一关闭片选
    }

	   /* 2. 写使能 + 检测失败 */
    spi_ret = norflash_write_enable(); // 依赖改造后的写使能函数（返回SPI状态）
    if (spi_ret != SPI_TRANSFER_SUCCESS)
    {
        //return NORFLASH_OP_ERR;
			  ret = NORFLASH_OP_ERR;
        goto erase_err; // 失败跳转，统一关闭片选
    }

	   /* 3. 擦除前等待Flash空闲 */
    spi_ret = norflash_wait_busy(50000); // 扇区擦除超时：50000×10us = 500ms（改动 B：收紧默认 167s）
    if (spi_ret != NORFLASH_OK)
    {
       // return NORFLASH_TIMEOUT_ERR;
			  ret = NORFLASH_TIMEOUT_ERR;
        goto erase_err; // 失败跳转，统一关闭片选
    }
	
  
     /* 4. 发送扇区擦除指令 + SPI错误检测 */

    NORFLASH_CS(0);
		
    spi_ret = spi4.read_write_byte(FLASH_SectorErase); // 扇区擦除指令0x20
    if (spi_ret != SPI_TRANSFER_SUCCESS)
    {
        ret = NORFLASH_OP_ERR;
        goto erase_err; // 失败跳转，统一关闭片选
    }
		
      /* 5. 发送物理地址 + 检测地址发送失败 */
    spi_ret = norflash_send_address(phy_addr);
    if (spi_ret != NORFLASH_OK)
    {
        ret = NORFLASH_ADDR_ERR;
        goto erase_err;
    }
		
    NORFLASH_CS(1);
		
   /* 6. 等待扇区擦除完成（扇区擦除耗时约5-50ms） */
    spi_ret = norflash_wait_busy(50000); // 扇区擦除超时：50000×10us = 500ms（改动 B：收紧默认 167s）
    if (spi_ret != NORFLASH_OK)
    {
        //return NORFLASH_TIMEOUT_ERR;
			  ret = NORFLASH_TIMEOUT_ERR;
        goto erase_err;
    }

		
		
		 norflash_spi_lock_give();  /* 释放 SPI4 锁 */
   return NORFLASH_OK;		
		
	/* 错误统一处理：复位片选，返回错误码 */
		
erase_err:
		 norflash_spi_lock_give();  /* 释放 SPI4 锁 */
    NORFLASH_CS(1);
		#ifdef Debug_NorFlash	
		printf("NorFlash 12 ErrCode %d \n",ret);					 
		#endif 
    return ret;			
		
}



/**
 * @brief       SPI在一页(0~65535)内写入少于256个字节的数据
 *   @note      在指定地址开始写入最大256字节的数据
 * @param       pbuf    : 数据存储区
 * @param       addr    : 开始写入的地址(最大32bit)
 * @param       datalen : 要写入的字节数(最大256),该数不应该超过该页的剩余字节数!!!
 * @retval      无
 */
//int8_t norflash_write_page(uint8_t *pbuf, uint32_t addr, uint16_t datalen)//8
//{
//    uint16_t i;
//    uint8_t spi_ret = SPI_TRANSFER_SUCCESS;
//	  int8_t ret = NORFLASH_OK;
//	
//	   /* 1. 参数合法性校验（极简） */
//    if (pbuf == NULL || datalen == 0)
//    {
//			  ret = NORFLASH_PARAM_ERR;
//        goto write_err; // 失败跳转，统一关闭片选
//			 
//    }


//		/* 2. 写使能（检测SPI失败） */
//    spi_ret = norflash_write_enable(); // 需改造norflash_write_enable返回SPI状态
//    if (spi_ret != SPI_TRANSFER_SUCCESS)
//    {

//			  ret = NORFLASH_OP_ERR;
//        goto write_err; // 失败跳转，统一关闭片选
//    }

//		spi_ret = norflash_status_ok();
//		if(spi_ret != NORFLASH_OK)
//		{


//			  ret = NORFLASH_OP_ERR;
//        goto write_err; // 失败跳转，统一关闭片选
//    
//		}
//		
//		 spi_ret = norflash_wait_busy(50000);  /* 等待上一次写入结束（改动 B：收紧 167s→500ms） */
//		if (spi_ret != SPI_TRANSFER_SUCCESS)
//		{
//				ret = NORFLASH_TIMEOUT_ERR;
//				goto write_err;
//		}
//		
//		
//		NORFLASH_CS(0);	
//		
//		/* 3. 发送写页命令（检测SPI失败） */
//    spi_ret = spi4.read_write_byte(FLASH_PageProgram);
//    if (spi_ret != SPI_TRANSFER_SUCCESS)
//    {
//        ret = NORFLASH_OP_ERR;
//        goto write_err; // 失败跳转，统一关闭片选
//    }
//		
//    /* 4. 发送地址（复用地址发送函数的错误检测） */
//    spi_ret = norflash_send_address(addr);
//    if (spi_ret != NORFLASH_OK)
//    {
//        spi_ret = NORFLASH_ADDR_ERR;
//        goto write_err;
//    }
//		
//		
//     /* 5. 循环写入数据（检测每一步SPI） */
//    for(i=0;i<datalen;i++)
//    {
//        spi_ret = spi4.read_write_byte(pbuf[i]);          /* 循环写 */
//			  if (spi_ret != SPI_TRANSFER_SUCCESS)
//        {
//            ret = NORFLASH_WRITE_IO_ERR;
//            goto write_err;
//        }
//    }
//    
//    NORFLASH_CS(1);
//    spi_ret = norflash_wait_busy();       /* 等待写入结束 */
//		if (spi_ret != SPI_TRANSFER_SUCCESS)
//		{
//				ret = NORFLASH_TIMEOUT_ERR;
//				goto write_err;
//		}
//		
//		 return NORFLASH_OK;
//		/* 错误统一处理：关闭片选，返回错误码 */
//write_err:
//		
//		 #ifdef Debug_NorFlash
//				
//		 printf("NorFlash 8 ErrCode %d \n",ret);
//								 
//		 #endif
//		
//    NORFLASH_CS(1);
//    return ret;
//}

///**
// * @brief       无检验写SPI FLASH
// *   @note      必须确保所写的地址范围内的数据全部为0XFF,否则在非0XFF处写入的数据将失败!
// *              具有自动换页功能
// *              在指定地址开始写入指定长度的数据,但是要确保地址不越界!
// *
// * @param       pbuf    : 数据存储区
// * @param       addr    : 开始写入的地址(最大32bit)
// * @param       datalen : 要写入的字节数(最大65535)
// * @retval      无
// */
//int8_t norflash_write_nocheck(uint8_t *pbuf, uint32_t addr, uint16_t datalen)//9
//{
//    uint16_t pageremain;
//	  int8_t write_ret = NORFLASH_OK;
//	  /* 1. 核心参数校验（极简） */
//    if (pbuf == NULL || datalen == 0)
//    {
//         #ifdef Debug_NorFlash
//				
//		      printf("NorFlash 9 ErrCode %d \n",NORFLASH_PARAM_ERR);
//								 
//		      #endif
//			  return NORFLASH_PARAM_ERR;
//    }

//	
//	
//    pageremain = 256 - addr % 256;  /* 单页剩余的字节数 */

//    if (datalen <= pageremain)      /* 不大于256个字节 */
//    {
//        pageremain = datalen;
//    }

//    while (1)
//    {
//        /* 当写入字节比页内剩余地址还少的时候, 一次性写完
//         * 当写入直接比页内剩余地址还多的时候, 先写完整个页内剩余地址, 然后根据剩余长度进行不同处理
//         */
//        /* 2. 写入当前页，检测页写入结果 */
//        write_ret = norflash_write_page(pbuf, addr, pageremain);
//        if (write_ret != NORFLASH_OK)
//        {
//					    #ifdef Debug_NorFlash
//				
//		          printf("NorFlash 9 ErrCode %d \n",NORFLASH_WRITE_IO_ERR);
//								 
//		          #endif
//            return NORFLASH_WRITE_IO_ERR; // 页写入失败，直接返回
//        }

//        /* 3. 判断是否写入完成 */
//        if (datalen == pageremain)   /* 写入结束了 */
//        {
//            break;
//        }
//        else     /* datalen > pageremain */
//        {
//					  /* 4. 未完成则更新指针/地址/长度 */
//            pbuf += pageremain;         /* pbuf指针地址偏移,前面已经写了pageremain字节 */
//            addr += pageremain;         /* 写地址偏移,前面已经写了pageremain字节 */
//            datalen -= pageremain;      /* 写入总长度减去已经写入了的字节数 */

//             /* 5. 更新下一页可写入长度 */
//             pageremain = (datalen > 256) ? 256 : datalen;
//        }
//    }
//		
//		  return NORFLASH_OK;
//}


///**
// * @brief NOR Flash 精准写入（仅备份写入位置前的有效数据）
// * @param pbuf: 待写入数据缓冲区（非空）
// * @param addr: 写入起始地址（Flash 范围内）
// * @param datalen: 待写入数据长度（>0）
// * @retval 0:成功; -1:入参错; -2:擦除失败; -3:写入错; -4:校验错; -5:备份失败
// */
// 

//int8_t norflash_write(uint8_t *pbuf, uint32_t addr, uint16_t datalen)//10
//{
//	   static uint8_t g_norflash_buf[4096]={0};   /* 扇区缓存 */
//      // 1. 入参严格校验
//    if (pbuf == NULL || datalen == 0 || 
//        addr >= NORFLASH_MAX_ADDR || 
//        (addr + datalen) > NORFLASH_MAX_ADDR || 
//        datalen > (NORFLASH_MAX_ADDR - addr)) // 替代原datalen>扇区大小的限制（支持跨扇区）
//    {
//        
//			   #ifdef Debug_NorFlash
//				
//		     printf("NorFlash 10 ErrCode %d \n",NORFLASH_WRITE_PARAM_ERR);
//								 
//		     #endif
//			  return NORFLASH_WRITE_PARAM_ERR;
//    }

//    uint16_t write_len = datalen;          // 剩余待写入长度
//    uint8_t *write_ptr = pbuf;             // 新数据指针
//    uint32_t curr_addr = addr;             // 当前写入地址

//    while (write_len > 0)
//    {
//        // 2. 重新计算当前扇区参数（跨扇区关键）
//        uint32_t secpos = curr_addr / NORFLASH_SECTOR_SIZE;         // 当前目标扇区
//        uint32_t sector_base_addr = secpos * NORFLASH_SECTOR_SIZE; // 当前扇区起始地址
//        uint16_t secoff = curr_addr % NORFLASH_SECTOR_SIZE;         // 当前地址在扇区内的偏移
//        uint16_t curr_sector_write_len = NORFLASH_SECTOR_SIZE - secoff;
//        curr_sector_write_len = (curr_sector_write_len > write_len) ? write_len : curr_sector_write_len;

//        // 3. 校验待写入区域是否需要擦除（仅校验当前扇区的写入区域）
//        bool need_erase = false;
//        if (norflash_read(g_norflash_buf, curr_addr, curr_sector_write_len) != NORFLASH_OK)
//        {
//             #ifdef Debug_NorFlash
//				
//		         printf("NorFlash 10 ErrCode %d \n",NORFLASH_WRITE_IO_ERR);
//								 
//		         #endif
//					
//					
//					  return NORFLASH_WRITE_IO_ERR; // 读取待写入区域失败
//        }

//        for (uint16_t i = 0; i < curr_sector_write_len; i++)
//        {
//            if (g_norflash_buf[i] != 0xFF)
//            {
//                need_erase = true;
//                break; // 待写入区域非空，需要擦除扇区
//            }
//        }

//        // 4. 如需擦除：备份前序数据 → 擦除 → 还原 + 写入新数据
//        if (need_erase)
//        {
//            // 4.1 备份当前扇区中「写入位置前的有效数据」（0 ~ secoff-1）
//            uint16_t backup_len = secoff;
//            if (backup_len > 0)
//            {
//                if (norflash_read(g_norflash_buf, sector_base_addr, backup_len) != NORFLASH_OK)
//                {
//                   #ifdef Debug_NorFlash
//				
//		               printf("NorFlash 10 ErrCode %d \n",NORFLASH_WRITE_BACKUP_ERR);
//								 
//		               #endif 
//									
//									 return NORFLASH_WRITE_BACKUP_ERR; // 备份失败
//                }
//            }

//            // 4.2 擦除当前扇区（整扇区变为0xFF）
//            if (norflash_erase_sector(secpos) != NORFLASH_OK)
//            {
//							
//							  #ifdef Debug_NorFlash
//				
//		            printf("NorFlash 10 ErrCode %d \n",NORFLASH_WRITE_ERASE_ERR);
//								 
//		            #endif 
//                return NORFLASH_WRITE_ERASE_ERR; // 擦除失败
//            }

//            // 4.3 还原备份的前序数据
//            if (backup_len > 0)
//            {
//                if (norflash_write_nocheck(g_norflash_buf, sector_base_addr, backup_len) != NORFLASH_OK)
//                {
//									
//									  #ifdef Debug_NorFlash
//				
//		                printf("NorFlash 10 ErrCode %d \n",NORFLASH_WRITE_IO_ERR);
//								 
//		                #endif 
//                    return NORFLASH_WRITE_IO_ERR; // 还原失败
//                }
//            }

//            // 4.4 写入当前扇区的新数据
//            if (norflash_write_nocheck(write_ptr, curr_addr, curr_sector_write_len) != NORFLASH_OK)
//            {
//                
//							  
//								#ifdef Debug_NorFlash
//				
//		            printf("NorFlash 10 ErrCode %d \n",NORFLASH_WRITE_IO_ERR);
//								 
//		            #endif 
//							
//							  return NORFLASH_WRITE_IO_ERR; // 写入失败
//            }

//            // 4.5 校验写入结果
//            if (norflash_read(g_norflash_buf, curr_addr, curr_sector_write_len) != NORFLASH_OK)
//            {
//                
//							  #ifdef Debug_NorFlash
//				
//		            printf("NorFlash 10 ErrCode %d \n",NORFLASH_WRITE_IO_ERR);
//								 
//		            #endif 
//							  
//							  return NORFLASH_WRITE_IO_ERR; // 校验读取失败
//            }
//            for (uint16_t i = 0; i < curr_sector_write_len; i++)
//            {
//                if (g_norflash_buf[i] != write_ptr[i])
//                {
//                    
//									  #ifdef Debug_NorFlash
//				
//		                printf("NorFlash 10 ErrCode %d \n",NORFLASH_WRITE_VERIFY_ERR);
//								 
//		                #endif 
//									
//									  return NORFLASH_WRITE_VERIFY_ERR; // 校验失败
//                }
//            }
//        }
//        // 5. 无需擦除：直接写入并校验
//        else
//        {
//            if (norflash_write_nocheck(write_ptr, curr_addr, curr_sector_write_len) != NORFLASH_OK)
//            {
//                
//							    #ifdef Debug_NorFlash
//				
//		                printf("NorFlash 10 ErrCode %d \n",NORFLASH_WRITE_IO_ERR);
//								 
//		                #endif
//							
//							   return NORFLASH_WRITE_IO_ERR; // 直接写入失败
//            }

//            // 校验写入结果
//            if (norflash_read(g_norflash_buf, curr_addr, curr_sector_write_len) != NORFLASH_OK)
//            {
//                
//							    #ifdef Debug_NorFlash
//				
//		              printf("NorFlash 10 ErrCode %d \n",NORFLASH_WRITE_IO_ERR);
//								 
//		              #endif
//							
//							   return NORFLASH_WRITE_IO_ERR; // 校验读取失败
//            }
//            for (uint16_t i = 0; i < curr_sector_write_len; i++)
//            {
//                if (g_norflash_buf[i] != write_ptr[i])
//                {
//                    
//									   #ifdef Debug_NorFlash
//				
//		                printf("NorFlash 10 ErrCode %d \n",NORFLASH_WRITE_VERIFY_ERR);
//								 
//		                #endif 
//									
//									  return NORFLASH_WRITE_VERIFY_ERR; // 校验失败
//                }
//            }
//        }

//        // 6. 更新参数，处理剩余数据
//        write_len -= curr_sector_write_len;
//        write_ptr += curr_sector_write_len;
//        curr_addr += curr_sector_write_len;
//    }

//    return NORFLASH_OK; // 所有数据写入成功
//}





























