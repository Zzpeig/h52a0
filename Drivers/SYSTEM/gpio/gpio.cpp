#include"gpio.h"



GPIO::GPIO()
{
}
GPIO::~GPIO()
{
}
void  GPIO::init(void)
{
	
	//DI≈‰÷√
	rcu_periph_clock_enable(RCU_GPIOA);
	rcu_periph_clock_enable(RCU_GPIOB);
	rcu_periph_clock_enable(RCU_GPIOC);
	rcu_periph_clock_enable(RCU_GPIOE);
	rcu_periph_clock_enable(RCU_GPIOF);
	rcu_periph_clock_enable(RCU_GPIOG);
	
	
	
	
	gpio_mode_set(GPIOA, GPIO_MODE_INPUT, GPIO_PUPD_PULLUP,  GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5| GPIO_PIN_6 | GPIO_PIN_7);
	gpio_mode_set(GPIOB, GPIO_MODE_INPUT, GPIO_PUPD_PULLUP,  GPIO_PIN_0 | GPIO_PIN_1);
	gpio_mode_set(GPIOC, GPIO_MODE_INPUT, GPIO_PUPD_PULLUP,  GPIO_PIN_1);
	gpio_mode_set(GPIOF, GPIO_MODE_INPUT, GPIO_PUPD_PULLUP,  GPIO_PIN_10);
	
	
	in_port[0].gpio_periph = GPIOB;in_port[0].pin = GPIO_PIN_0;
	in_port[1].gpio_periph = GPIOB;in_port[1].pin = GPIO_PIN_1;
	in_port[2].gpio_periph = GPIOA;in_port[2].pin = GPIO_PIN_6;
	in_port[3].gpio_periph = GPIOA;in_port[3].pin = GPIO_PIN_7;
	in_port[4].gpio_periph = GPIOA;in_port[4].pin = GPIO_PIN_4;
	in_port[5].gpio_periph = GPIOA;in_port[5].pin = GPIO_PIN_5;
	in_port[6].gpio_periph = GPIOA;in_port[6].pin = GPIO_PIN_2;
	in_port[7].gpio_periph = GPIOA;in_port[7].pin = GPIO_PIN_3;
	in_port[8].gpio_periph = GPIOF;in_port[8].pin = GPIO_PIN_10;
	in_port[9].gpio_periph = GPIOC;in_port[9].pin = GPIO_PIN_1;
	
	gpio_mode_set(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE,  GPIO_PIN_15  ); 
	gpio_output_options_set(GPIOA, GPIO_OTYPE_OD, GPIO_OSPEED_50MHZ, GPIO_PIN_15 );
	
	gpio_mode_set(GPIOB, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE,  GPIO_PIN_2 | GPIO_PIN_11 ); 
	gpio_output_options_set(GPIOB, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_2 | GPIO_PIN_11);
	
	gpio_mode_set(GPIOC, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_13 ); 
	gpio_output_options_set(GPIOC, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_13);
	
	
	gpio_mode_set(GPIOE, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE,  GPIO_PIN_5 | GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_11 | GPIO_PIN_12 | 
	                                                       GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15); 
	gpio_output_options_set(GPIOE, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ,  GPIO_PIN_5 | GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_11 | GPIO_PIN_12 | 
	                                                        GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15); 
																													
	gpio_mode_set(GPIOF, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE,  GPIO_PIN_15); 
	gpio_output_options_set(GPIOF, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_15);
	
	gpio_mode_set(GPIOG, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_7 | GPIO_PIN_12); 
	gpio_output_options_set(GPIOG, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_7 | GPIO_PIN_12); 
	
	out_port[0].gpio_periph = GPIOB;out_port[0].pin = GPIO_PIN_2;
	out_port[1].gpio_periph = GPIOF;out_port[1].pin = GPIO_PIN_15;
	out_port[2].gpio_periph = GPIOG;out_port[2].pin = GPIO_PIN_0;
	out_port[3].gpio_periph = GPIOG;out_port[3].pin = GPIO_PIN_1;
	out_port[4].gpio_periph = GPIOE;out_port[4].pin = GPIO_PIN_7;
	out_port[5].gpio_periph = GPIOE;out_port[5].pin = GPIO_PIN_8;
	out_port[6].gpio_periph = GPIOE;out_port[6].pin = GPIO_PIN_11;
	out_port[7].gpio_periph = GPIOE;out_port[7].pin = GPIO_PIN_12;
	out_port[8].gpio_periph = GPIOE;out_port[8].pin = GPIO_PIN_13;
	out_port[9].gpio_periph = GPIOE;out_port[9].pin = GPIO_PIN_14;
	out_port[10].gpio_periph = GPIOE;out_port[10].pin = GPIO_PIN_15;
	out_port[11].gpio_periph = GPIOB;out_port[11].pin = GPIO_PIN_11;
	out_port[12].gpio_periph = GPIOG;out_port[12].pin = GPIO_PIN_7;
	out_port[13].gpio_periph = GPIOC;out_port[13].pin = GPIO_PIN_13;
	out_port[14].gpio_periph = GPIOE;out_port[14].pin = GPIO_PIN_5;
	out_port[15].gpio_periph = GPIOG;out_port[15].pin = GPIO_PIN_12;
	out_port[16].gpio_periph = GPIOA;out_port[16].pin = GPIO_PIN_15;//∑‰√˘∆˜
	
   for(uint8_t i = 0; i<16; i++)
	 {
		 clr_output(i);
	 }

 set_output(16);

}
void  GPIO::set_output(uint8_t io_num)
{
	gpio_bit_set(out_port[io_num].gpio_periph, out_port[io_num].pin);
}
void  GPIO::clr_output(uint8_t io_num)
{
	gpio_bit_reset(out_port[io_num].gpio_periph, out_port[io_num].pin);
}
bool  GPIO::get_input(uint8_t io_num)
{
//	   if(gpio_input_bit_get(in_port[io_num].gpio_periph, in_port[io_num].pin) == SET)
//		 {
//			  return true;
//		 }
//		 else 
//		 {
//			  return false;
//		 }
	
	  return gpio_input_bit_get(in_port[io_num].gpio_periph, in_port[io_num].pin) == SET;
	
}


void  GPIO::flash_output(uint8_t io_num)
{
	  gpio_bit_toggle(out_port[io_num].gpio_periph, out_port[io_num].pin);
}