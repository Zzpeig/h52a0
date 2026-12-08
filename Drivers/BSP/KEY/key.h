#ifndef __KEY_H
#define __KEY_H

#include "gd32f4xx.h"
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "event_groups.h"

#define KEY_DEBOUNCE_MS 2
#define KEY_LONGPRESS_MS_DEFAULT  1000U    // 一般按键长按判定 1s（Enter：长按=参数持久化）
#define KEY_ESC_LONGPRESS_MS      3000U    // ESC 长按 3s（= 复位重启监控，走同一个长按回调）

typedef enum
{
	KEY_STATE_IDLE = 0,	 // 空闲
	KEY_STATE_PRESSED,	 // 按下（未消抖）
	KEY_STATE_CONFIRMED, // 确认按下（消抖后）
	KEY_STATE_RELEASED,	 // 释放
	KEY_STATE_LONG_PRESSED
} Key_state;

typedef enum
{
	KEYNONE = 0,
	KEYUP,
	KEYDOWN,
	KEYENTER,
	KEYESC
} KeyType;

typedef struct
{
	rcu_periph_enum gpio_rcu;
	uint32_t gpio_periph;
	uint32_t gpio_pin;
	Key_state state;	 // 当前状态
	uint32_t press_time; // 按下时间（用于长按检测）
	uint32_t longPressMs; // 该键的长按判定时间(ms)：Enter/ESC 均为 1000

} KEY_Config;


//typedef void (*LongPressCallback)(KEY_Config *key);

class KEY
{
private:
public:
	KEY_Config key_up;
	KEY_Config key_down;
	KEY_Config key_enter;
	KEY_Config key_esc;
 // Display * m_pdisplay;
  void (*m_longPressCb)(KEY_Config *key);
  bool (*m_enterGateCb)(KEY_Config *key); 

	KEY();
	~KEY();

	void keyGpioInit();
	void keyScan();
	void keyPressed(KEY_Config *key);
	void keyLongPressed(KEY_Config *key);
	void keyReleased(KEY_Config *key);

 // void setDisPlay(Display * _pdisplay);
};

extern KEY key;
extern EventGroupHandle_t xKeyEventGroup;
extern uint16_t passWord;
extern uint8_t  password[4];       /* 菜单密码输入缓冲（P2 extern 收敛，定义于 key.cpp） */
extern uint8_t  passwordshow[4];   /* 菜单密码显示掩码 */
extern uint16_t adminPassWord;     /* 管理员密码（8888） */


 // UART 定义事件位（通常用宏定义）
#define KEY_EVENT_UP    (1 << 0)  // 事件0
#define KEY_EVENT_DOWN  (1 << 1)  // 事件1
#define KEY_EVENT_ENTER (1 << 2)  // 事件2
#define KEY_EVENT_ESC   (1 << 3)  // 事件2




#endif
