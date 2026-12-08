#include "oled.h"
#include "./SYSTEM/SPI/spi.h"
#include "./SYSTEM/delay/delay.h"
#include  "./BSP/comm_bsp.h"




OLED oled;

SPI spi3(SPI_3);

OLED::OLED(void)
{
}

OLED::~OLED()
{
}

void OLED::init()
{
	rcu_periph_clock_enable(RCU_GPIOE); /*D/C */
	gpio_mode_set(OLED_RS_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, OLED_RS_PIN);
	gpio_output_options_set(OLED_RS_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_MAX, OLED_RS_PIN);

	rcu_periph_clock_enable(RCU_GPIOE); /* RST */
	gpio_mode_set(OLED_RST_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, OLED_RST_PIN);
	gpio_output_options_set(OLED_RST_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_MAX, OLED_RST_PIN);
	
	rcu_periph_clock_enable(RCU_GPIOD); /*CS */
	gpio_mode_set(LCD_CS_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, LCD_CS_PIN);
	gpio_output_options_set(LCD_CS_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_MAX, LCD_CS_PIN);
	

	spi3.init();

#if OLED_LCD	
	
	Clr_OLED_RST;
	delay_ms(10);
	Set_OLED_RST;
	delay_ms(10);

	writeCmd(0xae); // Set Display Off
	writeCmd(0xd5); // Display divide ratio/osc. freq. mode
	writeCmd(0x80);
	writeCmd(0xa8); // Multiplex ration mode:63
	writeCmd(0x3f);
	writeCmd(0xd3); // Set Display Offset
	writeCmd(0x00);
	writeCmd(0x40); // Set Display Start Line
	writeCmd(0xad); // DC-DC Control Mode Set
	writeCmd(0x8a); // 0X8A: OFF 0X8B: ON

	writeCmd(0xa0); // 设置屏幕翻180,
	writeCmd(0xc0); // 设置屏幕翻180,
	writeCmd(0xda);
	writeCmd(0x12); // Common pads hardware: alternative
	writeCmd(0x81); // Contrast control
	writeCmd(0xe0);
	writeCmd(0xd9); // Set pre-charge period
	writeCmd(0x22);

	writeCmd(0xdb); // VCOM deselect level mode
	writeCmd(0x18);
	writeCmd(0xa4); // 设置完整显示
	writeCmd(0xa6); // 设置正常显示
	writeCmd(0xaf); // 设置显示开
	
#else

    Set_LCD_CS;    // 片选拉高，释放模块
    Set_OLED_RST;   // 复位拉高
    Clr_OLED_RS;    // 默认命令模式



  
			    // 2. 初始化命令序列
    writeCmd(0xE2); // 软复位
    delay_ms(200);     
    
    writeCmd(0xA2); // 偏压比 1/9
    delay_ms(10);
    
    writeCmd(0xA1); // SEG方向
    delay_ms(10);
    
    writeCmd(0xC0); // COM方向 (6点钟视角)
    delay_ms(10);
    
    writeCmd(0x24); // 调节电阻比率
    delay_ms(10);
    
    writeCmd(0x81); // 电子音量命令
    delay_ms(10);
    writeCmd(0x1F); // 对比度值 (0x00-0x3F)
    delay_ms(10);	
    
    writeCmd(0x2F); // 开启电源 (内置升压)
    delay_ms(200);     

    writeCmd(0xB0); // 设置页
    writeCmd(0x10); // 设置列高4位
    writeCmd(0x00); // 设置列低4位
    writeCmd(0xAF); // 显示开启
    writeCmd(0xA6); // 正常显示
	
	
	
	
#endif	

	clear();
	reFreshGram();
}

/*************************************************
名称：writeCmd
功能描述:OLED写命令
输入:OLED命令
返回:SPI异常码
*************************************************/

uint8_t OLED::writeCmd(uint8_t cmd)
{
	uint8_t res;
	
	Clr_LCD_CS;    // 片选拉低
	Clr_OLED_RS; // RS 为0时写命令
	res = spi3.read_write_byte(cmd);
	Set_OLED_RS;
	Set_LCD_CS;    // 片选拉高
	
	
	
	
	
	
//#if OLED_LCD
//		Clr_OLED_RS; // RS 为0时写命令
//		res = spi3.read_write_byte(cmd);
//		Set_OLED_RS;	
//#else 	
//	
//	
//		Clr_LCD_CS;    // 片选拉低
//		Clr_OLED_RS;    // A0拉低=命令模式
//		delay_us(1);   // 时序稳定延时
//		res = spi3.read_write_byte(cmd);  // 硬件SPI传输
//		delay_us(1);
//		Set_LCD_CS;    // 片选拉高
//	
//#endif 	

	return res;
}

/*************************************************
名称：writeData
功能描述:OLED写数据
输入::OLED数据
返回:SPI异常码
*************************************************/
uint8_t OLED::writeData(uint8_t dat)
{
	uint8_t res;
	Clr_LCD_CS;    // 片选拉低
	Set_OLED_RS;
	; // RS 为1时写数据
	res = spi3.read_write_byte(dat);
	Set_OLED_RS;
	Set_LCD_CS;    // 片选拉高
	return res;
	
//#if OLED_LCD
//    Set_OLED_RS;;
//	  res = spi3.read_write_byte(dat);
//	  Set_OLED_RS;
//	
//#else 

//	  Clr_LCD_CS;    // 片选拉低
//    Set_OLED_RS;    // A0拉高=数据模式
//    delay_us(1);   // 时序稳定延时
//    res = spi3.read_write_byte(dat);  // 硬件SPI传输
//    delay_us(1);
//    Set_LCD_CS;    // 片选拉高
//	
//#endif 	
	
	
	
	
	
}
/*************************************************
名称：reFreshGram
功能描述:刷新显示到OLED
输入::
返回:
*************************************************/
void OLED::reFreshGram(void)
{
	uint8_t i, n;
	for (i = 0; i < 8; i++)
	{
		writeCmd(0xb0 + i); // 设置页地址（0~7）
		
		//writeCmd(0x02);	 // 设置显示位置—列低地址,偏移了2列
#if OLED_LCD	 
		writeCmd(0x02);
#else 
		writeCmd(0x04);
#endif		
		
		
		writeCmd(0x10);	 // 设置显示位置—列高地址
		for (n = 0; n < 128; n++)
			writeData(GRAM[n][i]); // 128
	}
}

/*************************************************
名称：clear
功能描述:清显示缓存，调用OLED_Refresh_Gram后，清屏
输入:
返回:无
*************************************************/
void OLED::clear(void)
{
	uint8_t i, n;
	for (i = 0; i < 8; i++)
	{
		for (n = 0; n < 128; n++) // 128
		{
			GRAM[n][i] = 0X00;
		}
	}
}

/**
 *@brief	画点
 *@param  uint8_t x 横坐标 uint8_t 纵坐标 uint8_t 是否反白
 *@return
 */
void OLED::drawPoint(uint8_t x, uint8_t y, uint8_t t)
{
	uint8_t pos, bx, temp = 0;
	if (x > 127 || y > 63)
		return; // 超出范围了.
	pos = 7 - y / 8;
	bx = y % 8;
	temp = 1 << (7 - bx);
	if (t)
		GRAM[127 - x][pos] |= temp;
	else
		GRAM[127 - x][pos] &= ~temp;
}

/**
 *@brief	矩形填充函数
 *@param 	uint8_t 左上角横坐标 uint8_t 左上角纵坐标 uint8_t 右下角横坐标 uint8_t 右下角纵坐标 uint8_t dot 是否反白
 *@return
 */
void OLED::rectangularFilling(uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2, uint8_t dot)
{
	uint8_t x, y;
	for (x = x1; x <= x2; x++)
	{
		for (y = y1; y <= y2; y++)
			drawPoint(x, y, dot);
	}
}
void OLED::screenClear(void)
{
	rectangularFilling(0, 0, 127, 63, 0);
}
