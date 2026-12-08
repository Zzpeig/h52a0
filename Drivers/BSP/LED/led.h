#ifndef __LED_H
#define __LED_H

#include <stdint.h>
#include "gd32f4xx.h"
#include "./SYSTEM/delay/delay.h"

typedef enum
{
	GREEN_LED = 0,
	RED_LED,
	BACK_LIGHT
} LED_TYPE;


typedef struct
{
	rcu_periph_enum gpio_rcu;
	uint32_t gpio_periph;
	uint32_t gpio_pin;

} LED_GPIO_Config;

class LED
{
private:
public:
	LED_GPIO_Config green_led;
	LED_GPIO_Config red_led;
  LED_GPIO_Config back_light;

	LED();
	~LED();
	void led_gpio_init();
	void led_flash(LED_TYPE led);
  void led_off(LED_TYPE led);
  void led_on(LED_TYPE led);
};

extern LED led;

#endif
