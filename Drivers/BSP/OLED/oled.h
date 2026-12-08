#ifndef __OLED_H
#define __OLED_H

#include "gd32f4xx.h"
// D/C
#define OLED_RS_PORT GPIOE
#define OLED_RS_PIN GPIO_PIN_4
#define Set_OLED_RS                              \
    {                                            \
        gpio_bit_set(OLED_RS_PORT, OLED_RS_PIN); \
    }
#define Clr_OLED_RS                                \
    {                                              \
        gpio_bit_reset(OLED_RS_PORT, OLED_RS_PIN); \
    }
// RES
#define OLED_RST_PORT GPIOE
#define OLED_RST_PIN GPIO_PIN_3
#define Set_OLED_RST                               \
    {                                              \
        gpio_bit_set(OLED_RST_PORT, OLED_RST_PIN); \
    }
#define Clr_OLED_RST                               \
    {                                              \
        gpio_bit_reset(OLED_RST_PORT, OLED_RST_PIN); \
    }		
		

//CS		
#define LCD_CS_PORT GPIOD
#define LCD_CS_PIN  GPIO_PIN_7
#define Clr_LCD_CS                               \
    {                                            \
        gpio_bit_reset(LCD_CS_PORT, LCD_CS_PIN); \
    }		                                     
#define Set_LCD_CS                               \
    {                                            \
        gpio_bit_set(LCD_CS_PORT, LCD_CS_PIN);   \
    }			



#define ROW_HIGHT 16

class OLED
{

private:
    uint8_t GRAM[128][8];

public:
    OLED(void);
    ~OLED();
    void init();
    uint8_t writeCmd(uint8_t cmd);
    uint8_t writeData(uint8_t dat);
    void reFreshGram(void);
    void clear(void);
    void drawPoint(uint8_t x, uint8_t y, uint8_t t);
    void row_hightlight(uint8_t row);
    void rectangularFilling(uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2, uint8_t dot);
    void screenClear(void);
};

extern OLED oled;

#endif
