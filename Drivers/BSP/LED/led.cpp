#include "led.h"
#include  "./BSP/comm_bsp.h"

LED led;

LED::LED()
{
	green_led.gpio_rcu = RCU_GPIOC;
	green_led.gpio_periph = GPIOC;
	green_led.gpio_pin = GPIO_PIN_8;

	
#if OLED_LCD
	red_led.gpio_rcu = RCU_GPIOD;
	red_led.gpio_periph = GPIOD;
	red_led.gpio_pin = GPIO_PIN_2;
#else	
	red_led.gpio_rcu = RCU_GPIOC;
	red_led.gpio_periph = GPIOC;
	red_led.gpio_pin = GPIO_PIN_7;
#endif
	

	
	
	back_light.gpio_rcu = RCU_GPIOD;
	back_light.gpio_periph = GPIOD;
	back_light.gpio_pin = GPIO_PIN_12;
	
	
	
	led_gpio_init();
}

LED::~LED()
{
}

void LED::led_gpio_init()
{
	// 初始化时钟
	rcu_periph_clock_enable(green_led.gpio_rcu);
	rcu_periph_clock_enable(red_led.gpio_rcu);
	rcu_periph_clock_enable(back_light.gpio_rcu);

	// 配置输入输出
	gpio_mode_set(green_led.gpio_periph, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, green_led.gpio_pin);
	gpio_mode_set(red_led.gpio_periph, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, red_led.gpio_pin);
	gpio_mode_set(back_light.gpio_periph, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, back_light.gpio_pin);

	gpio_output_options_set(green_led.gpio_periph, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, green_led.gpio_pin); // 绿灯
	gpio_output_options_set(red_led.gpio_periph, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, red_led.gpio_pin);	  // 红灯
	gpio_output_options_set(back_light.gpio_periph, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, back_light.gpio_pin);	  // 背光灯

	// 初始化高电平，熄灭
	gpio_bit_reset(green_led.gpio_periph, green_led.gpio_pin);
	gpio_bit_reset(red_led.gpio_periph, red_led.gpio_pin);
	gpio_bit_reset(back_light.gpio_periph, back_light.gpio_pin);
}

void LED::led_flash(LED_TYPE led)
{
	// delay_ms(30);
	if (led == GREEN_LED)
	{
		gpio_bit_toggle(green_led.gpio_periph, green_led.gpio_pin);
	}
	else if (led == RED_LED)
	{
		gpio_bit_toggle(red_led.gpio_periph, red_led.gpio_pin);
	}
}


void LED::led_off(LED_TYPE led)
{
	
	if (led == GREEN_LED)
	{
		
		 gpio_bit_set(green_led.gpio_periph, green_led.gpio_pin);
	}
	else if (led == RED_LED)
	{
		
		  gpio_bit_set(red_led.gpio_periph, red_led.gpio_pin);
	}
	else if (led == BACK_LIGHT)
	{
		   gpio_bit_set(back_light.gpio_periph, back_light.gpio_pin);
	}
}

void LED::led_on(LED_TYPE led)
{
	
	if (led == GREEN_LED)
	{
	
		 gpio_bit_reset(green_led.gpio_periph, green_led.gpio_pin);
	}
	else if (led == RED_LED)
	{
		
		  gpio_bit_reset(red_led.gpio_periph, red_led.gpio_pin);
	}
  else if (led == BACK_LIGHT)
	{
		   gpio_bit_reset(back_light.gpio_periph, back_light.gpio_pin);
	}
}