#ifndef GPIO_H
#define GPIO_H

#include "./SYSTEM/sys/sys.h"


typedef struct{
	   uint32_t gpio_periph;          // ¶Ë¿Ú
	   uint32_t pin;      // Òý½Å
} IO_PORT;


class GPIO
{
private:
	 IO_PORT in_port[10];
   IO_PORT out_port[17];
	
public:	
	


	
	GPIO();
	~GPIO();
	void init(void);
	void set_output(uint8_t io_num);
	void clr_output(uint8_t io_num);
	bool get_input(uint8_t io_num);
  void  flash_output(uint8_t io_num);
};



#endif


