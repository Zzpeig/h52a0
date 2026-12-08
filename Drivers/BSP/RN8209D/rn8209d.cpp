#include "rn8209d.h"
#include "./SYSTEM/SPI/SPI.h"
#include "./SYSTEM/delay/delay.h"
//#include <stdio.h>
#include <string.h>
#include <math.h>

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
//#include "./BSP/PARAFAT/Cparafat.h"

SPI spi1(SPI_1);

Rn8209d grn8209d_1;
Rn8209d grn8209d_2;

// ========== SPI 总线互斥锁（两片RN8209共享SPI1，无锁会导致并发访问冲突） ==========
static SemaphoreHandle_t g_spi_mutex = NULL;

static void spi_lock(void) {
    if (g_spi_mutex == NULL) {
        // 懒初始化：首次SPI访问时调度器已启动，递归锁允许内部函数嵌套加锁
        g_spi_mutex = xSemaphoreCreateRecursiveMutex();
    }
    if (g_spi_mutex != NULL) {
        // 有限超时（100ms），避免异常情况下永久卡死；正常SPI事务仅微秒级，绰绰有余
        xSemaphoreTakeRecursive(g_spi_mutex, pdMS_TO_TICKS(100));
    }
}

static void spi_unlock(void) {
    if (g_spi_mutex != NULL) {
        xSemaphoreGiveRecursive(g_spi_mutex);
    }
}

rn8209_calib_param_t calib_param_1={ 0,0,0, 6712, -3736,0,0,25186 ,0,0,8.55010439e-005f ,8.22485235e-005f ,1.0f,1.0f,8.64407957e-006f};
rn8209_calib_param_t calib_param_2={ 0,0,0, 2815, -157 ,0,0,25186 ,0,0,8.20854184e-005f ,8.2170649e-005f  ,1.0f,1.0f,8.64407957e-006f};


// 等待用户通过串口发送"OK"确认（超时返回0）
uint8_t Rn8209d::waitForConfirmation(void) {

   uint32_t timeout = CONFIRM_TIMEOUT ; //1ms为单位

	 uint8_t *pcmd = m_cmd_data;

    printf("请输入对应信号，完成后发送'OK'确认...\r\n");

    while(timeout--) {

        // 核心逻辑：在输入字符串中查找"OK" 
        if((strstr((const char *)pcmd, "OK") != NULL) || (key_set_OK == 1))
				{
					  key_set_OK = 0;
					  printf("确认收到，开始校准...\r\n");
					  memset(m_cmd_data,0,20);
            return 1; // 确认成功
				}


				vTaskDelay(1000); //  delay_ms(1000);     /* 延时1000ticks  1 ticks 1ms  */ 
    }
    memset(m_cmd_data,0,20);
    printf("超时未确认，校准失败！\r\n");
    return 0;
}
	   
int8_t Rn8209d::waitForInput(float *value){

	  uint32_t timeout = CONFIRM_TIMEOUT ; //1ms为单位
	   uint8_t *pcmd = m_cmd_data;
	   memset(m_cmd_data,0,20);
	   printf("请输入参考点需放大100倍...\r\n");
	
	    while(timeout--) {
        
        if(strstr((const char *)pcmd, "SetPoint") != NULL)
				{
					 uint8_t *dat=( uint8_t *)strstr((const char *)pcmd, ":");
					
					 dat++;//指向数据字符开始位置
					
					 uint8_t datlen = strlen((const char *)dat);//查找数字字符串长度
					
					 if(datlen>6){memset(m_cmd_data,0,20);return -1;}//数字字符串长度大于6个字符，设置失败
					
					 float datapoint = 0;
						
					 for(uint8_t i=0; i<datlen; i++){
						
						  if((dat[i]<0x30)||(dat[i]>0x39)){memset(m_cmd_data,0,20);return -1;}//认证输入字符有效性，非数字字符设置失败
							
						  datapoint =datapoint+pow((float)10, (datlen - i)-1) * (dat[i] - 0x30);//换算出实际数值
					
					 }
					 
					 if(datapoint>999999){memset(m_cmd_data,0,20);return -1;}
					
					 *value = datapoint/100;
						 
					 printf("设置设为 %.2f \r\n",* value);
						 
					 memset(m_cmd_data,0,20);
						 
           return 0; // 确认成功
				}
				
       vTaskDelay(1000);// delay_ms(1000);      /* 延时1000ticks  1 ticks 1ms  */  //	delay_ms(1);
			}
			  
			 return -1;
		
	
	
}


Rn8209d::Rn8209d()
{
	
}
	

Rn8209d::~Rn8209d()
{
	
}

void Rn8209d::init(uint8_t num,rn8209_calib_param_t * pcalib_param )
{
	 
		if(num == 1)
	{
		  m_periph = RN8209_CS1_CLK;
		  m_gpio_periph = RN8209_CS1_PORT;
      m_pin = RN8209_CS1_PIN;
	}
	else if(num == 2)
	{
		  m_periph = RN8209_CS2_CLK;
		  m_gpio_periph = RN8209_CS2_PORT;
      m_pin = RN8209_CS2_PIN;
	}

	
    rcu_periph_clock_enable(m_periph);

	  // 配置CS引脚为推挽输出
    gpio_mode_set(m_gpio_periph, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, m_pin);
    gpio_output_options_set(m_gpio_periph, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, m_pin);
    
    // 初始化CS为高电平（未选中）
    gpio_bit_set(m_gpio_periph, m_pin);
	

	
	
	
	
	spi1.init();
	spi1.m_spi_init_struct.clock_polarity_phase = SPI_CK_PL_LOW_PH_2EDGE;// CPOL=0, CPHA=1
	spi1.m_spi_init_struct.prescale = SPI_PSC_128;              // 分频128（APB2=120MHz → 937.5KHz < 1.7MHz）
	spi1.reinit_spi();
	

	
	
	calib_param.dc_offset_a = 0;
	calib_param.dc_offset_b = 0;
	calib_param.dc_offset_u = 0;
	calib_param.ia_zero = 0;
	calib_param.ib_zero = 0;
	calib_param.u_zero = 0;
	calib_param.kia = 1;// 8.55690669e-005;
	calib_param.kib = 1;
	calib_param.ku = 8.64407957e-006;//调试获得
	
	key_set_OK=0;
		
	if(pcalib_param != NULL)
	calib_param = * pcalib_param;
	
	/* 兜底：Flash 中 K_U1 缺失或为 0 时，电压转换系数 ku 会是 0 → 直流电压恒显示 0。
	   此处回填本函数上方同样的默认增益（调试获得），保证未校准/参数丢失时仍能读到电压 */
	if (calib_param.ku == 0.0f) calib_param.ku = 8.64407957e-006f;
 
	
	m_saveparaCallback = NULL;
	m_loadparaCallback = NULL;
	
	// 采样缓存初始化
	m_raw_ia = 0;
	m_raw_ib = 0;
	m_raw_u  = 0;
	m_sign_a = 0;
	m_sign_b = 0;
	
}


// -------------------------- 3. RN8209特殊命令 --------------------------
/**
 * @brief  发送写使能命令（0xEA + 0xE5），允许写保护寄存器
 */
void Rn8209d::writeEnable(void) {
    spi_lock();
    gpio_bit_reset(m_gpio_periph, m_pin); // 拉低CS，选中芯片
    delay_us(3);                           // 确保CS稳定（>2.5us）
    
    spi1.read_write_byte(0xEA);              // 发送命令字节0xEA
    delay_us(3);                           // 字节间隔>2.5us
    spi1.read_write_byte(0xE5);              // 发送数据字节0xE5
    delay_us(3);
    
    gpio_bit_set(m_gpio_periph, m_pin);   // 拉高CS，结束通信
    delay_us(3);
    spi_unlock();
}



/**
 * @brief  命令复位（0xEA + 0xFA），等效于外部引脚复位
 */
void Rn8209d::cmd_reset(void) {
    spi_lock();
    writeEnable();                         // 先写使能（递归锁内嵌套加锁，安全）
    delay_us(10);
    
    gpio_bit_reset(m_gpio_periph, m_pin); // 拉低CS
    delay_us(3);
    
    spi1.read_write_byte(0xEA);              // 命令字节0xEA
    delay_us(3);
     spi1.read_write_byte(0xFA);              // 数据字节0xFA
    delay_us(3);
    
    gpio_bit_set(m_gpio_periph, m_pin);   // 拉高CS
    delay_us(20);                          // 复位后等待>15us
    spi_unlock();
}


/**
 * @brief  发送写保护命令（0xEA + 0xDC），禁止写保护寄存器
 */
void Rn8209d::writeProtect(void) {
    spi_lock();
    gpio_bit_reset(m_gpio_periph, m_pin); // 拉低CS
    delay_us(3);
    
    spi1.read_write_byte(0xEA);              // 命令字节0xEA
   delay_us(3);
    spi1.read_write_byte(0xDC);              // 数据字节0xDC
    delay_us(3);
    
    gpio_bit_set(m_gpio_periph, m_pin);   // 拉高CS
    delay_us(3);
    spi_unlock();
}


/**
 * @brief  选择电流通道A（0xEA + 0x5A），用于电能计量
 */
void Rn8209d::select_channel_a(void) {
    spi_lock();
    writeEnable();                         // 先写使能（递归锁内嵌套加锁，安全）
    delay_us(10);
    
    gpio_bit_reset(m_gpio_periph, m_pin); // 拉低CS
    delay_us(3);
    
     spi1.read_write_byte(0xEA);              // 命令字节0xEA
    delay_us(3);
     spi1.read_write_byte(0x5A);              // 数据字节0x5A
    delay_us(3);
    
    gpio_bit_set(m_gpio_periph, m_pin);   // 拉高CS
    delay_us(3);
    
    writeProtect();                        // 写保护
    spi_unlock();
}

/**
 * @brief  选择电流通道B（0xEA + 0xA5），用于电能计量
 */
void Rn8209d::select_channel_b(void) {
   spi_lock();
   writeEnable();                         // 先写使能（递归锁内嵌套加锁，安全）
    delay_us(10);
    
    gpio_bit_reset(m_gpio_periph, m_pin); // 拉低CS
    delay_us(3);
    
     spi1.read_write_byte(0xEA);              // 命令字节0xEA
    delay_us(3);
     spi1.read_write_byte(0xA5);              // 数据字节0xA5
    delay_us(3);
    
    gpio_bit_set(m_gpio_periph, m_pin);   // 拉高CS
    delay_us(3);
    
    writeProtect();                        // 写保护
    spi_unlock();
}
// -------------------------- 4. RN8209寄存器读写 --------------------------

/**
 * @brief  读8位寄存器
 * @param  reg_addr：寄存器地址（0x00~0x7F）
 * @return 寄存器值（8位）
 */
uint8_t Rn8209d::readReg8(uint8_t reg_addr) {
    uint8_t rx_data = 0;
    
    spi_lock();
    gpio_bit_reset(m_gpio_periph, m_pin); // 拉低CS
    delay_us(3);
    
    // 发送读命令（bit7=0，bit6~0=地址）
     spi1.read_write_byte(reg_addr & 0x7F);
    delay_us(3);
    
    // 接收数据
     spi1.read_write_byte(0x00,&rx_data); // 发送空数据，读取接收值
   delay_us(3);
    
    gpio_bit_set(m_gpio_periph, m_pin); // 拉高CS
    delay_us(3);
    spi_unlock();
    
    return rx_data;
}

/**
 * @brief  写8位寄存器（仅写非保护寄存器，保护寄存器需先使能）
 * @param  reg_addr：寄存器地址（0x00~0x7F）
 * @param  data：要写入的数据（8位）
 */
void Rn8209d::writeReg8(uint8_t reg_addr, uint8_t data) {
    spi_lock();
    writeEnable();                         // 写保护寄存器需先使能（递归锁内嵌套加锁，安全）
    delay_us(10);
    
    gpio_bit_reset(m_gpio_periph, m_pin); // 拉低CS
    delay_us(3);
    
    // 发送写命令（bit7=1，bit6~0=地址）
     spi1.read_write_byte(reg_addr | 0x80);
     delay_us(3);
    
    // 发送数据
     spi1.read_write_byte(data);
    delay_us(3);
    
    gpio_bit_set(m_gpio_periph, m_pin);   // 拉高CS
    delay_us(3);
    
    writeProtect();                        // 写保护
    spi_unlock();
}

/**
 * @brief  读16位寄存器（先读高字节，再读低字节）
 * @param  reg_addr：寄存器地址（0x00~0x7F）
 * @return 寄存器值（16位，高字节在前）
 */
uint16_t  Rn8209d::read_reg_16(uint8_t reg_addr) {
    uint16_t rx_data = 0;
    uint8_t rx_h = 0, rx_l = 0;
    
    spi_lock();
    gpio_bit_reset(m_gpio_periph, m_pin); // 拉低CS
    delay_us(3);
    
    // 发送读命令
    spi1.read_write_byte(reg_addr & 0x7F);
    delay_us(3);
    
    // 读高字节
    spi1.read_write_byte(0x00,&rx_h);
    delay_us(3);
    
    // 读低字节
    spi1.read_write_byte(0x00,& rx_l );
    delay_us(3);
    
    gpio_bit_set(m_gpio_periph, m_pin);   // 拉高CS
    delay_us(3);
    spi_unlock();
    
    rx_data = (rx_h << 8) | rx_l;
    return rx_data;
}

/**
 * @brief  写16位寄存器（先写高字节，再写低字节，保护寄存器需先使能）
 * @param  reg_addr：寄存器地址（0x00~0x7F）
 * @param  data：要写入的数据（16位，高字节在前）
 */
void Rn8209d::writeReg16(uint8_t reg_addr, uint16_t data) {
    uint8_t tx_h = (data >> 8) & 0xFF;
    uint8_t tx_l = data & 0xFF;
    
    spi_lock();
    writeEnable();                         // 写保护寄存器需先使能（递归锁内嵌套加锁，安全）
    delay_us(10);
    
    gpio_bit_reset(m_gpio_periph, m_pin); // 拉低CS
    delay_us(3);
    
    // 发送写命令
    spi1.read_write_byte(reg_addr | 0x80);
    delay_us(3);
    
    // 写高字节
    spi1.read_write_byte(tx_h);
    delay_us(3);
    
    // 写低字节
    spi1.read_write_byte(tx_l);
    delay_us(3);
    
    gpio_bit_set(m_gpio_periph, m_pin);   // 拉高CS
    delay_us(3);
    
    writeProtect();                        // 写保护
    spi_unlock();
}

/**
 * @brief  读24位寄存器（先高字节→中字节→低字节）
 * @param  reg_addr：寄存器地址（0x00~0x7F）
 * @return 寄存器值（24位，高字节在前）
 */
uint32_t Rn8209d::readReg24(uint8_t reg_addr) {
    uint32_t rx_data = 0;
    uint8_t rx_h = 0, rx_m = 0, rx_l = 0;
    
    spi_lock();
    gpio_bit_reset(m_gpio_periph, m_pin); // 拉低CS
    delay_us(3);
    
    // 发送读命令
    spi1.read_write_byte(reg_addr & 0x7F);
    delay_us(3);
    
    // 读高字节（bit23~16）
    spi1.read_write_byte(0x00,&rx_h);
    delay_us(3);
    
    // 读中字节（bit15~8）
    spi1.read_write_byte(0x00,&rx_m );
    delay_us(3);
    
    // 读低字节（bit7~0）
    spi1.read_write_byte(0x00,&rx_l);
    delay_us(3);
    
    gpio_bit_set(m_gpio_periph, m_pin);   // 拉高CS
    delay_us(3);
    spi_unlock();
    
    rx_data = ((uint32_t)rx_h << 16) | ((uint32_t)rx_m << 8) | rx_l;
    return rx_data;
}

/**
 * @brief  读32位寄存器（先高字节→中高字节→中低字节→低字节）
 * @param  reg_addr：寄存器地址（0x00~0x7F）
 * @return 寄存器值（32位，高字节在前）
 */
uint32_t Rn8209d::read_reg_32(uint8_t reg_addr) {
    uint32_t rx_data = 0;
    uint8_t rx_hh = 0, rx_h = 0, rx_l = 0, rx_ll = 0;
    
    spi_lock();
    gpio_bit_reset(m_gpio_periph, m_pin); // 拉低CS
    delay_us(3);
    
    // 发送读命令
    spi1.read_write_byte(reg_addr & 0x7F);
    delay_us(3);
    
    // 读高2字节（bit31~24）
    spi1.read_write_byte(0x00,&rx_hh);
    delay_us(3);
    
    // 读高1字节（bit23~16）
    spi1.read_write_byte(0x00,&rx_h);
    delay_us(3);
    
    // 读低1字节（bit15~8）
    spi1.read_write_byte(0x00,&rx_l);
    delay_us(3);
    
    // 读低2字节（bit7~0）
    spi1.read_write_byte(0x00,&rx_ll);
    delay_us(3);
    
    gpio_bit_set(m_gpio_periph, m_pin);   // 拉高CS
    delay_us(3);
    spi_unlock();
    
    rx_data = ((uint32_t)rx_hh << 24) | ((uint32_t)rx_h << 16) | ((uint32_t)rx_l << 8) | rx_ll;
    return rx_data;
}

// -------------------------- 5. 常用功能函数 --------------------------
/**
 * @brief  设置电表常数HFConst（0x02寄存器，16位，写保护）
 * @param  hfconst：电表常数计算值（公式见RN8209手册3.2.2）
 */
void Rn8209d::set_hfconst(uint16_t hfconst) {
      writeReg16(RN8209_HFCONST, hfconst);
}

/**
 * @brief  读A通道电流有效值（0x22寄存器，24位，只读）
 * @return 电流有效值（LSB，需根据硬件参数转换为实际电流值）
 *         转换公式：实际电流 = 寄存器值 × KiA（KiA=Ib/RMSIAreg，Ib为额定电流）
 */
uint32_t  Rn8209d::readRms(uint8_t ch) {
	
	if(ch == RN8209_CH_A)
    return readReg24(RN8209_IARMS);
	else if(ch == RN8209_CH_B)
		return readReg24(RN8209_IBRMS);
	else if(ch == RN8209_CH_U)
		return readReg24(RN8209_URMS);
	
	return 0;
		
}

/**
 * @brief  读电压有效值（0x24寄存器，24位，只读）
 * @return 电压有效值（LSB，转换公式：实际电压=寄存器值 × Ku，Ku=Un/RMSUreg）
 */
uint32_t  Rn8209d::read_urms(void) {
    return readReg24(RN8209_URMS);
}

/**
 * @brief  读有功能量（0x29寄存器，24位，默认读后不清零）
 * @return 有功能量（单位：1/EC kWh，EC为电表常数）
 */
uint32_t Rn8209d::read_energy_p(void) {
    return readReg24(RN8209_EnergyP);
}

/**
 * @brief  设置计量控制寄存器EMUCON（0x01寄存器，16位，写保护）
 * @param  emucon：配置值（bit0=PRUN使能PF脉冲，bit1=DRUN使能QF脉冲等）
 */
void Rn8209d::set_emucon(uint16_t emucon) {
    writeReg16(RN8209_EMUCON, emucon);
}


// -------------------------- 直流模式核心配置 --------------------------
/**
 * @brief  配置RN8209为直流测量模式（关闭交流功能及高通滤波器）
 */
void Rn8209d::dcModeConfig(void) {
  //  rn8209_init(); // 基础初始化（SPI+GPIO）
    
   writeEnable();
    
    // 1. 系统控制寄存器：关闭交流频率跟踪、相位补偿
    writeReg16(RN8209_SYSCON, 0x0062);
    // 2. 计量控制寄存器：禁用交流周期同步、脉冲输出、关闭电流，电压通道的高通滤波器。
    writeReg16(RN8209_EMUCON, 0x4060);
    // 3. 计量控制寄存器2：关闭高通滤波器（关键！）、交流滤波
    writeReg16(RN8209_EMUCON2, 0x0000);
    // 4. 关闭中断（直流测量无需中断）
    writeReg8(RN8209_IE, 0x00);
    
    // 5. 回写硬件DC offset偏置（上电复位后寄存器归0，需从校准参数恢复）
    writeDcOffset(calib_param.dc_offset_a,
                  calib_param.dc_offset_b,
                  calib_param.dc_offset_u);

    // 5b. 回写有效值Offset硬件补偿（上电复位后 IARMSOS/IBRMSOS 归0，需从校准参数恢复）
    writeRmsOs(calib_param.ia_rmsos, calib_param.ib_rmsos);
    
    writeProtect();
}


// -------------------------- 校表函数 --------------------------
/**
 * @brief  采集某通道的ADC直流偏置（零输入时调用，读SPL瞬时值20bit补码均值）
 * @param  ch：RN8209_CH_A / CH_B / CH_U
 * @return 20bit有符号补码偏置值
 * @note   SPL_IA/IB/U 与 DCIAH/DCL 同为20bit补码，格式匹配，直接写入无需转换
 */
int32_t Rn8209d::calibDcOffset(uint8_t ch) {
    // 官方流程：读 RMS 有效值（IARMS/IBRMS/URMS，24bit）10 次平均，作为直流偏置估计
    // 返回 24bit 均值，投影成 20bit 偏置由 writeDcOffset 统一处理（先平均、后投影）
    uint8_t reg = (ch == RN8209_CH_A) ? RN8209_IARMS :
                  (ch == RN8209_CH_B) ? RN8209_IBRMS : RN8209_URMS;

    int64_t sum = 0;
    for (uint8_t i = 0; i < 10; i++) {
        int32_t v = (int32_t)readReg24(reg);   // 24bit RMS（无符号，0 输入时接近 0）
        sum += v;
        vTaskDelay(pdMS_TO_TICKS(30));          // 间隔，避开同一更新窗口
    }
    return (int32_t)(sum / 10);                 // 先平均（24bit），保持 24bit 返回
}

/**
 * @brief  将三通道ADC偏置写入硬件DC offset寄存器（DCIAH/DCIBH/DCUH/DCL）
 * @param  a/b/u：三通道20bit有符号补码偏置
 * @note   DCL位域：Bit3~0=IA, Bit7~4=IB, Bit11~8=U
 */
void Rn8209d::writeDcOffset(int32_t a, int32_t b, int32_t u) {
    // 入参 a/b/u 为 24bit RMS 均值（来自 calibDcOffset，未经移位）。
    // DC offset 寄存器 20bit = RMS[23:4]：DCIAH 高16位 = RMS[23:8]，DCL 低4位 = RMS[7:4]。
    // 不取负，方向纠错由 calibZero 的"验证后变大→取反重写"闭环处理。
    int32_t na = a;
    int32_t nb = b;
    int32_t nu = u;

    // 笔记§3步骤3：20bit直流偏置 = RMS[23:4]（右移4位整体）
    // DCIAH = RMS[23:8]（高16位），DCL低4位 = RMS[7:4]
    writeReg16(RN8209_DCIAH, (uint16_t)((na >> 8) & 0xFFFF));   // bit[23:8]
    writeReg16(RN8209_DCIBH, (uint16_t)((nb >> 8) & 0xFFFF));
    writeReg16(RN8209_DCUH,  (uint16_t)((nu >> 8) & 0xFFFF));

    uint16_t dcl = 0;
    dcl |= (uint16_t)((na >> 4) & 0x0F);   // Bit3~0 = IA[RMS 7:4]
    dcl |= (uint16_t)((nb >> 4) & 0x0F) << 4;   // Bit7~4 = IB[RMS 7:4]
    dcl |= (uint16_t)((nu >> 4) & 0x0F) << 8;   // Bit11~8 = U[RMS 7:4]
    writeReg16(RN8209_DCL, dcl);

    writeProtect();
}

void Rn8209d::writeRmsOs(int16_t iaOs, int16_t ibOs) {
    // 写有效值Offset硬件补偿：IARMSOS(0x0E)/IBRMSOS(0x0F)，2字节，需在写保护解除区间内
    writeEnable();
    writeReg16(RN8209_IARMSOS, (uint16_t)iaOs);
    writeReg16(RN8209_IBRMSOS, (uint16_t)ibOs);
    writeProtect();
}

/**
 * @brief  单点增益校准：k = std_value / raw，正负增益同值（实验验证能否覆盖负向）
 * @param  std_value：标准源值（A 或 V）
 * @param  ch：RN8209_CH_A / CH_B / CH_U
 * @return 计算出的转换系数 k（A/LSB 或 V/LSB）；失败返回 0
 * @note   暂不持久化，实验结果待定
 */
float Rn8209d::calibGain(float std_value, uint8_t ch) {
    sampleDc();   // 采集一拍到 m_raw_*（确保读到最新 RMS）

    int32_t raw  = (int32_t)readRms(ch);
    int32_t zero = 0;

    // 扣除软件零点（置零时记录的残余 RMS），用纯信号算增益
    if (ch == RN8209_CH_A)      { zero = calib_param.ia_zero; }
    else if (ch == RN8209_CH_B){ zero = calib_param.ib_zero; }
    else if (ch == RN8209_CH_U){ zero = calib_param.u_zero; }

    int32_t signal = raw - zero;
    if (signal <= 0) return 0.0f;         // 信号无效，防除零

    float k = std_value / (float)signal;

    if (ch == RN8209_CH_A)      { calib_param.kia = k;  calib_param.kina = k; }
    else if (ch == RN8209_CH_B){ calib_param.kib = k;  calib_param.kinb = k; }
    else if (ch == RN8209_CH_U){ calib_param.ku  = k; }

    saveCalibParam();   // 持久化（标记脏位，30秒延时提交；长按Enter立即提交）

    return k;
}

/**
 * @brief  单通道置零：采集当前通道ADC偏置→写硬件DC offset→记残余RMS为软件零点
 * @param  ch：RN8209_CH_A / CH_B / CH_U
 * @return 0 成功
 * @note   只更新当前通道偏置，另两通道沿用 calib_param 中已存值；
 *         硬件扣偏置后仍可能有残余（噪声RMS本底），将其记为软件零点 *_zero，
 *         换算时 (raw - *_zero) 进一步扣除，使零输入读数归零
 */
uint8_t Rn8209d::calibZero(uint8_t ch) {
    // ===== 步骤1：清硬件DC offset + 清有效值Offset，让 RMS 反映纯 ADC 偏置（HPF 已在 dcModeConfig 关闭）=====
    writeDcOffset(0, 0, 0);
    writeRmsOs(0, 0);              // 清 IARMSOS/IBRMSOS，避免残留补偿污染后续采样基准
    vTaskDelay(pdMS_TO_TICKS(400));   // 等 RMS 稳定（>286ms 更新周期）

    // ===== 步骤2：读 RMS 10 次平均，求 IARMS1/IBRMS1/URMS1 =====
    int32_t off = calibDcOffset(ch);  // 24bit RMS 均值（calibDcOffset 内已先平均后返回）

    if (ch == RN8209_CH_A)      calib_param.dc_offset_a = off;
    else if (ch == RN8209_CH_B) calib_param.dc_offset_b = off;
    else if (ch == RN8209_CH_U) calib_param.dc_offset_u = off;
    else return 1;

    // ===== 步骤3：第一次写入 =====
    writeDcOffset(calib_param.dc_offset_a,
                  calib_param.dc_offset_b,
                  calib_param.dc_offset_u);

    // ===== 步骤3-验证：等待 2 秒后重读 RMS 10 次平均 =====
    vTaskDelay(pdMS_TO_TICKS(2000));   // 官方：等待 2 秒

    uint8_t vreg = (ch == RN8209_CH_A) ? RN8209_IARMS :
                   (ch == RN8209_CH_B) ? RN8209_IBRMS : RN8209_URMS;
    int64_t sum2 = 0;
    for (uint8_t i = 0; i < 10; i++) {
        sum2 += (int32_t)readReg24(vreg);
        vTaskDelay(pdMS_TO_TICKS(30));
    }
    int32_t rms2 = (int32_t)(sum2 / 10);

    // 判定：校正后有效值反而变大（方向写反）→ 取反（~值，保持20bit补码）重写
    if (rms2 > off) {
        int32_t inv = (~off) & 0xFFFFFF;   // 24bit 取反
        if (ch == RN8209_CH_A)      calib_param.dc_offset_a = inv;
        else if (ch == RN8209_CH_B) calib_param.dc_offset_b = inv;
        else if (ch == RN8209_CH_U) calib_param.dc_offset_u = inv;
        writeDcOffset(calib_param.dc_offset_a,
                      calib_param.dc_offset_b,
                      calib_param.dc_offset_u);
        vTaskDelay(pdMS_TO_TICKS(400));
    }

    // ===== 步骤4：有效值 Offset 校正（IARMSOS/IBRMSOS，笔记第4节）=====
    // 前提：直流 DC offset 已写并稳定（前面已 vTaskDelay 2000+400）
    // 笔记第123行：有效值 offset 校正前同样需稳定 2s，让 IARMS 充分收敛
    vTaskDelay(pdMS_TO_TICKS(2000));
    // 读 A、B 通道 RMS 多次平均（U 通道无 URMSOS 寄存器，不处理）
    int64_t sumA = 0, sumB = 0;
    uint8_t n = 0;
    for (uint8_t i = 0; i < 10; i++) {
        if (sampleDc() != 0) break;   // 超时则停止采样
        int32_t ra = (int32_t)readReg24(RN8209_IARMS);
        int32_t rb = (int32_t)readReg24(RN8209_IBRMS);
        if (ra & 0x800000) continue;  // 跳过 bit23 无效数据拍
        if (rb & 0x800000) continue;
        sumA += ra;
        sumB += rb;
        n++;
        vTaskDelay(pdMS_TO_TICKS(30));
    }
    if (n > 0) {
        int32_t avgA = (int32_t)(sumA / n);
        int32_t avgB = (int32_t)(sumB / n);
        // 笔记公式：IARMSOS = ~[(avg)^2 / 2^8] 取低16位（avg为24bit，平方用uint64防溢出）
        uint64_t sqA = (uint64_t)avgA * (uint64_t)avgA;
        uint64_t sqB = (uint64_t)avgB * (uint64_t)avgB;
        int16_t osA = (int16_t)(~(int32_t)(sqA / 256));   // 取反后强转int16=取低16位
        int16_t osB = (int16_t)(~(int32_t)(sqB / 256));
        // 仅更新当前通道对应的 rmsos，保留另一通道已校准的值
        if (ch == RN8209_CH_A)      calib_param.ia_rmsos = osA;
        else if (ch == RN8209_CH_B) calib_param.ib_rmsos = osB;
        // U通道无独立rmsos寄存器，不处理
        writeRmsOs(calib_param.ia_rmsos, calib_param.ib_rmsos);
    }

    // ===== 步骤5：硬件扣偏+有效值补偿后残余 RMS 记为软件零点（稳定后取32拍平均，过滤无效位）=====
    uint8_t zreg = vreg;
    vTaskDelay(pdMS_TO_TICKS(500));   // 等待寄存器生效后残余RMS稳定
    int64_t sumz = 0;
    uint8_t got = 0;
    for (uint8_t i = 0; i < 32; i++) {
        if (sampleDc() != 0) break;   // 超时则停止采样，使用已收集值
        int32_t raw = (int32_t)readReg24(zreg);
        if (raw & 0x800000) continue;  // 跳过 bit23 无效数据拍
        sumz += raw;
        got++;
        vTaskDelay(pdMS_TO_TICKS(30));
    }
    // 至少采到1拍才更新零点，否则保留原有值不变
    if (got > 0) {
        int32_t zeroVal = (int32_t)(sumz / got);   // 取平均，抑制噪声/过渡期漂移
        if (ch == RN8209_CH_A) {
            calib_param.ia_zero  = zeroVal;
            calib_param.ina_zero = zeroVal;
        } else if (ch == RN8209_CH_B) {
            calib_param.ib_zero  = zeroVal;
            calib_param.inb_zero = zeroVal;
        } else if (ch == RN8209_CH_U) {
            calib_param.u_zero = zeroVal;
        }
    }

    saveCalibParam();   // 持久化

    return 0;
}

uint8_t Rn8209d::twoPointCalib(float point1, float point2, uint8_t ch)
{  int32_t raw_reg[2];
	 float *pk;
	int32_t * pzero;
	int8_t _signed;
	    
	     printf("\r\n====等待确认电流流向====\r\n");
	    if(!waitForConfirmation()) return 1;
	         _signed = getCurrentSigned(ch);
	
	    if(ch == RN8209_CH_A){ 
				  printf("\r\n====校准电流通道A====\r\n");
       	if( _signed == 1){
						   pk = &calib_param.kia; 
						   pzero = &calib_param.ia_zero;
						   printf("\r\n====校准正增益====\r\n");
					 }
					 else if(_signed == -1){
						   pk = &calib_param.kina; 
						   pzero = &calib_param.ina_zero;
						   printf("\r\n====校准负增益====\r\n");
					 }
					 else {
						    printf("符号位异常，校准失败\r\n");
						    return 1;
					 }
					 
				 } else if(ch == RN8209_CH_B){
					   printf("\r\n====校准电流通道B====\r\n");
					 if( _signed == 1){
						   pk = &calib_param.kib; 
						   pzero = &calib_param.ib_zero;
						    printf("\r\n====校准正增益====\r\n");
					 }
					 else if(_signed == -1){
						   pk = &calib_param.kinb; 
						   pzero = &calib_param.inb_zero;
						    printf("\r\n====校准负增益====\r\n");
					 }
					 else {
						    printf("符号位异常，校准失败\r\n");
						    return 1;
					 }
				 } else if(ch == RN8209_CH_U){
					     pk = &calib_param.ku; 
						   pzero = &calib_param.u_zero;
				 }
	
	
	
	
	       printf("\r\n===== 开始增益校准 =====\r\n");
	       printf("设置第一个校准点 %.2f\r\n",point1);
	       if(!waitForConfirmation()) return 1;
	
	         
	        raw_reg[0] = (int32_t)readRms(ch);
	       
	
	
	        printf("设置第二个校准点 %.2f\r\n",point2);
	       if(!waitForConfirmation()) return 1;
					 
	        raw_reg[1] = (int32_t)readRms(ch);
	    
	
	       *pk =  (float)( point2 - point1)/(raw_reg[1] -  raw_reg[0]);
	
	      printf("设置k = %f\r\n",*pk);
	
	      *pzero = (float)(raw_reg[1]*(*pk) - point2)/(*pk);
	      
      printf("设置zero = %d\r\n",*pzero);


      saveCalibParam();

      printf("\r\n===== 校准完成 =====\r\n");
      return 0;
}




// -------------------------- 测量函数（校准后使用） --------------------------
/**
 * @brief  读取校准后的实际直流电流A
 * @return 实际电流值（A）
 */
float Rn8209d::readDcCurrent_a(void) {
    // 从上一拍缓存取值换算（不等待DUPDIF，等待已由sampleDc统一完成）
    if ((m_raw_ia & (1 << 23)) != 0) {
        // 最高位为1，视为无效数据，返回0
        return 0.0f;
    }

    float   *pkia;
    int32_t *pzero;
    if (m_sign_a == 1) {
        pkia  = &calib_param.kia;
        pzero = &calib_param.ia_zero;
    } else if (m_sign_a == -1) {
        pkia  = &calib_param.kina;
        pzero = &calib_param.ina_zero;
    } else {
        printf("符号位异常，数据无效\r\n");
        return 0.0f;
    }

    // 零点补偿和转换
    int32_t i_reg = m_raw_ia - (*pzero);
    if (i_reg <= 0) return 0.0f;          // 信号弱于零点/噪声，归零
    return (float)i_reg * (*pkia) * m_sign_a;
}

// -------------------------- 测量函数（校准后使用） --------------------------
/**
 * @brief  读取校准后的实际直流电流B
 * @return 实际电流值（A）
 */
float Rn8209d::readDcCurrent_b(void) {
    // 从上一拍缓存取值换算（不等待DUPDIF，等待已由sampleDc统一完成）
    if ((m_raw_ib & (1 << 23)) != 0) {
        // 最高位为1，视为无效数据，返回0
        return 0.0f;
    }

    float   *pkib;
    int32_t *pzero;
    if (m_sign_b == 1) {
        pkib  = &calib_param.kib;
        pzero = &calib_param.ib_zero;
    } else if (m_sign_b == -1) {
        pkib  = &calib_param.kinb;
        pzero = &calib_param.inb_zero;
    } else {
        printf("符号位异常，数据无效\r\n");
        return 0.0f;
    }

    // 零点补偿和转换
    int32_t i_reg = m_raw_ib - (*pzero);
    if (i_reg <= 0) return 0.0f;          // 信号弱于零点/噪声，归零
    return (float)i_reg * (*pkib) * m_sign_b;
}

/**
 * @brief  读取校准后的实际直流电压
 * @return 实际电压值（V）
 */
float Rn8209d::readDcVoltage(void) {
    // 从上一拍缓存取值换算（不等待DUPDIF，等待已由sampleDc统一完成）
    if ((m_raw_u & (1 << 23)) != 0) {
        // 最高位为1，视为无效数据，返回0
        return 0.0f;
    }

    // 最高位为0，数据有效，进行零点补偿和转换
    int32_t u_reg = m_raw_u - calib_param.u_zero;
    if (u_reg <= 0) return 0.0f;          // 信号弱于零点/噪声，归零
    return (float)u_reg * calib_param.ku;
}


int8_t Rn8209d::getCurrentSigned(uint8_t ch)
{
	 int32_t raw_reg;
	    if(ch == RN8209_CH_A)
			{
				   raw_reg = readReg24(RN8209_SPL_IA);
				
				    if((raw_reg & 0x00080000) == 0)
						return 1;
						else
						return -1;
			}
			else if(ch == RN8209_CH_B)
			{
				     raw_reg = readReg24(RN8209_SPL_IB);
				
				    if((raw_reg & 0x00080000) == 0)
						return 1;
						else
						return -1;
			}
			
			return 0;
}

int32_t Rn8209d::getZero(uint8_t ch, int8_t sign)
{
    if (ch == RN8209_CH_A)      return (sign >= 0) ? calib_param.ia_zero  : calib_param.ina_zero;
    else if (ch == RN8209_CH_B) return (sign >= 0) ? calib_param.ib_zero  : calib_param.inb_zero;
    else if (ch == RN8209_CH_U) return calib_param.u_zero;
    return 0;
}

void Rn8209d::setZero(uint8_t ch, int8_t sign, int32_t v)
{
    applyZero(ch, sign, v);
    saveCalibParam();
}

void Rn8209d::applyZero(uint8_t ch, int8_t sign, int32_t v)
{
    if (ch == RN8209_CH_A) {
        if (sign >= 0) calib_param.ia_zero  = v; else calib_param.ina_zero = v;
    } else if (ch == RN8209_CH_B) {
        if (sign >= 0) calib_param.ib_zero  = v; else calib_param.inb_zero = v;
    } else if (ch == RN8209_CH_U) {
        calib_param.u_zero = v;
    }
}

/**
 * @brief  等待一次完整RMS数据更新（DUPDIF置位）并采集三路有效值到内部缓存
 * @note   DUPDIF为"读后清零"标志：先读IF清历史，再等待新的置位。
 *         IARMS/IBRMS/URMS三路在同一拍同步更新，共享同一个DUPDIF，
 *         因此只等待一次即可覆盖所有通道，保证同一拍采样。
 * @return 0 成功；1 超时（超时时保持上一拍缓存值不变）
 */
uint8_t Rn8209d::sampleDc(void) {
    // 直接等待DUPDIF置位（读IF即清零，读到1时即为"消费"本次更新，不会丢上一拍）
    uint32_t timeout = 500;                       // 500ms（UPMODE=0周期约286ms，留余量）
    while (!(readReg8(RN8209_IF) & RN8209_DUPDIF)) {
        vTaskDelay(1);                            // 让出CPU，避免忙等
        if (--timeout == 0) return 1;             // 超时，缓存保持上一拍值
    }

    // 同一拍内连读三路有效值
    m_raw_ia = (int32_t)readReg24(RN8209_IARMS);
    m_raw_ib = (int32_t)readReg24(RN8209_IBRMS);
    m_raw_u  = (int32_t)readReg24(RN8209_URMS);

    // 同拍方向（紧跟有效值读取，时间上最接近）
    m_sign_a = getCurrentSigned(RN8209_CH_A);
    m_sign_b = getCurrentSigned(RN8209_CH_B);

    return 0;
}








int8_t  Rn8209d::caliabCurrentVoltage(void)
{ 
	     if(m_cmd_data != NULL){
				 
				
				  uint8_t *result =NULL;			 
						result= (uint8_t *)strstr((const char *)m_cmd_data, "setA");
						    
						  if(result !=NULL){
								
								    printf("设置电流通道A\r\n");
								
								    printf("设置电流通道 低点 例(SetPoint:100)\r\n");
								    if( waitForInput(&m_lp)<0) return 0;
								
								    printf("设置电流通道 高点 例(SetPoint:4500)\r\n");
								    if( waitForInput(&m_hp)<0) return 0;
								
								     twoPointCalib(m_lp, m_hp, RN8209_CH_A);
								     memset(m_cmd_data,0,20);
								     return 0;
								
							}
						 
							
							 result= (uint8_t *)strstr((const char *)m_cmd_data, "setB");
						    
						  if(result !=NULL){
								
								    printf("设置电流通道B\r\n");
								
								    printf("设置电流通道 低点 例(SetPoint:100)\r\n");
								    if( waitForInput(&m_lp)<0) return 0;
								
								    printf("设置电流通道 高点 例(SetPoint:4500)\r\n");
								    if( waitForInput(&m_hp)<0) return 0;
								
								     twoPointCalib(m_lp, m_hp, RN8209_CH_B);
								     memset(m_cmd_data,0,20);
								      return 0;
							}
							
							
							 result= (uint8_t *)strstr((const char *)m_cmd_data, "setV");
						    
						  if(result !=NULL){
								    printf("设置电压通道\r\n");
								     printf("设置电流通道 低点 例(SetPoint:4200)\r\n");
								    if( waitForInput(&m_lp)<0) return 0;
								
								    printf("设置电流通道 高点 例(SetPoint:5500)\r\n");
								    if( waitForInput(&m_hp)<0) return 0;
								
								     twoPointCalib(m_lp, m_hp, RN8209_CH_U);
								     memset(m_cmd_data,0,20);
								    return 0;
							}
						 
						 
				
						 
						 
					
				 
				 
				 
			 }
			 
	
	
}


void  Rn8209d::caliabRn8209(Rn8209d*prn8209_1,Rn8209d *prn8209_2){
	       if(m_cmd_data != NULL){
					 
				  uint8_t *result =NULL;
				  result= (uint8_t *)strstr((const char *)m_cmd_data, "calib");
				 
				   if(result !=NULL){
						  result= (uint8_t *)strstr((const char *)m_cmd_data, "CH1");
						   if(result != NULL){
								    printf("设置采样端口1\r\n");
								   prn8209_1->caliabCurrentVoltage();
								   //return;
							 }
						 
							 
					 
						  result= (uint8_t *)strstr((const char *)m_cmd_data, "CH2");
						   if(result != NULL){
								    printf("设置采样端口2\r\n");
								   prn8209_2->caliabCurrentVoltage();
								   //return;
							 }
							 
							 
							 
					   memset(m_cmd_data,0,20);   
					 }
					     
					       return;
					 
				 
        }
}

void  Rn8209d::keyCaliabRn8209(Rn8209d *prn8209_x,uint8_t ch)
{
	      prn8209_x->twoPointCalib(prn8209_x->m_lp, prn8209_x->m_hp, ch);
}




// -------------------------- 校准参数管理 --------------------------
/**
 * @brief  保存校准参数到Flash（示例，需根据MCU型号实现）
 */
void Rn8209d::saveCalibParam(void) {
    // 实际应用中应将calib_param写入MCU的非易失性存储器

	     if(m_saveparaCallback)
			 {
				 m_saveparaCallback((void *)&calib_param);			 
				 
			 }
	
	
}

/**
 * @brief  从Flash加载校准参数
 */
void Rn8209d::loadCalibParam(void) {
    // 实际应用中应从MCU的非易失性存储器读取
    // 例如：flash_read(FLASH_CALIB_ADDR, (uint8_t*)&calib_param, sizeof(calib_param));
	
	       if(m_loadparaCallback)
			 {
				 m_loadparaCallback((void *)&calib_param);			 
				 
			 }
	
}


