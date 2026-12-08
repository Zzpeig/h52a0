#include "key.h"
#include  "./BSP/comm_bsp.h"


#define KEY_IS_PRESSED(s)  ((s) == 0)   /* active-low, pin pulled GND by button */
#define KEY_IS_RELEASED(s) ((s) == 1)   /* pull-up returns pin to HIGH */

#ifndef AUTH_NONE
	#define AUTH_NONE  0
	#define AUTH_USER  1
	#define AUTH_ADMIN 2
#endif


uint8_t  g_auth_level      = AUTH_NONE;

uint16_t adminPassWord     = 8888;       // 管理员密码
uint16_t passWord = 0x2FBD;

uint8_t delayPassWord;
uint8_t gscreensleep;

uint8_t password[4] = {0, 0, 0, 0};
uint8_t passwordshow[4] = {11, 11, 11, 11};
uint8_t ctrl_bee;


//bool       g_authed          = false;
TickType_t g_last_key_tick   = 0;


KEY key;
EventGroupHandle_t xKeyEventGroup  ;



KEY::KEY()
{
	key_up.gpio_rcu = RCU_GPIOD;
	key_up.gpio_periph = GPIOD;
	key_up.gpio_pin = GPIO_PIN_3;
	key_up.state = KEY_STATE_IDLE;
	key_up.press_time = 0;
	key_up.longPressMs = KEY_LONGPRESS_MS_DEFAULT;

	key_down.gpio_rcu = RCU_GPIOC;
	key_down.gpio_periph = GPIOC;
	key_down.gpio_pin = GPIO_PIN_9;
	key_down.state = KEY_STATE_IDLE;
	key_down.press_time = 0;
	key_down.longPressMs = KEY_LONGPRESS_MS_DEFAULT;

	key_enter.gpio_rcu = RCU_GPIOA;
	key_enter.gpio_periph = GPIOA;
	key_enter.gpio_pin = GPIO_PIN_8;
	key_enter.state = KEY_STATE_IDLE;
	key_enter.press_time = 0;
	key_enter.longPressMs = KEY_LONGPRESS_MS_DEFAULT;


	
	
	#if OLED_LCD
	
	key_esc.gpio_rcu = RCU_GPIOC;
	key_esc.gpio_periph = GPIOC;
	key_esc.gpio_pin = GPIO_PIN_7;
	

#else	

  key_esc.gpio_rcu = RCU_GPIOD;
	key_esc.gpio_periph = GPIOD;
	key_esc.gpio_pin = GPIO_PIN_2;


#endif
	
	
	m_longPressCb = NULL;
	m_enterGateCb = NULL;
	
	key_esc.state = KEY_STATE_IDLE;
	key_esc.press_time = 0;
	key_esc.longPressMs = KEY_ESC_LONGPRESS_MS;   // ESC 长按 1s -> 回调里复位重启
	
	keyGpioInit();
}

KEY::~KEY()
{
}
/**
 *@brief	按键初始化配置
 *@param
 *@return
 */
void KEY::keyGpioInit()
{
	// 初始化时钟
	rcu_periph_clock_enable(key_up.gpio_rcu);
	rcu_periph_clock_enable(key_down.gpio_rcu); // down 与 esc 一致
	rcu_periph_clock_enable(key_enter.gpio_rcu);

	// 配置输入输出
	gpio_mode_set(key_up.gpio_periph, GPIO_MODE_INPUT, GPIO_PUPD_PULLUP, key_up.gpio_pin);
	gpio_mode_set(key_down.gpio_periph, GPIO_MODE_INPUT, GPIO_PUPD_PULLUP, key_down.gpio_pin);
	gpio_mode_set(key_enter.gpio_periph, GPIO_MODE_INPUT, GPIO_PUPD_PULLUP, key_enter.gpio_pin);
	gpio_mode_set(key_esc.gpio_periph, GPIO_MODE_INPUT, GPIO_PUPD_PULLUP, key_esc.gpio_pin);
}

/**
 *@brief 按键扫描函数
 *@param
 *@return
 */
void KEY::keyScan()
{
	// 静态变量记录上次扫描时间
	static uint32_t last_scan_time = 0;
	uint32_t current_time = xTaskGetTickCount();

    /* 15min idle → auto-lock */
    if (g_auth_level == AUTH_USER && (xTaskGetTickCount() - g_last_key_tick > pdMS_TO_TICKS(30 * 1000)))
    {
        g_auth_level = AUTH_NONE;
    }
    /* Any key press refreshes watchdog */
//    if (!gpio_input_bit_get(key_up.gpio_periph, key_up.gpio_pin) ||
//        !gpio_input_bit_get(key_down.gpio_periph, key_down.gpio_pin) ||
//        !gpio_input_bit_get(key_enter.gpio_periph, key_enter.gpio_pin) ||
//        !gpio_input_bit_get(key_esc.gpio_periph, key_esc.gpio_pin))
//    {
//        g_last_key_tick = xTaskGetTickCount();
//    }
	// 限制扫描频率（如每10ms扫描一次）
	if (current_time - last_scan_time < 2)
	{
		return;
	}
	last_scan_time = current_time;

	// 定义按键数组（便于统一处理）
	KEY_Config *keys[] = {&key_up, &key_down, &key_enter, &key_esc};
	const uint8_t key_count = sizeof(keys) / sizeof(keys[0]);

//	// 遍历所有按键
	for (uint8_t i = 0; i < key_count; i++)
	{
		KEY_Config *key = keys[i];
		uint8_t pin_state = gpio_input_bit_get(key->gpio_periph, key->gpio_pin); // 读取引脚电平


		switch (key->state)
		{
		case KEY_STATE_IDLE:
			if (KEY_IS_PRESSED(pin_state))
			{ // 检测到按下（假设低电平有效）
				key->state = KEY_STATE_PRESSED;
				key->press_time = current_time;
			}
			break;

		case KEY_STATE_PRESSED:
			if (current_time - key->press_time >= KEY_DEBOUNCE_MS)
			{
				if (KEY_IS_PRESSED(pin_state))
				{ // 消抖后确认按下
					key->state = KEY_STATE_CONFIRMED;
					// 触发按下事件
					keyPressed(key);
				}
				else
				{ // 抖动导致误判
					key->state = KEY_STATE_IDLE;
				}
			}
			break;

		case KEY_STATE_CONFIRMED:
			if (KEY_IS_RELEASED(pin_state))
			{ // 检测到释放
				key->state = KEY_STATE_RELEASED;
			}
			else
			{
				// 持续按下（可在此检测长按）
				/* 长按判定时间按按键独立配置（key.h 的 longPressMs）：
				   Enter=长按1s 保存持久化 / ESC=长按3s 复位重启监控 */
				if (current_time - key->press_time >= key->longPressMs)
				{
					keyLongPressed(key);
					key->state = KEY_STATE_LONG_PRESSED;//KEY_STATE_RELEASED; // 避免重复触发
				}
			}
			break;
			
            /* 长按动作已在上一步 keyLongPressed() 里由注册回调完成
               （Enter=参数持久化 / ESC=复位重启），这里只保持状态：
               松手回 IDLE；长按期间不再产生 keyReleased，故不会出短按事件 */
            case KEY_STATE_LONG_PRESSED:
                if (!KEY_IS_PRESSED(pin_state))
                {
                    key->state = KEY_STATE_IDLE;
                }
                break;

		case KEY_STATE_RELEASED:
			if (KEY_IS_RELEASED(pin_state))
			{ // 确认释放
				key->state = KEY_STATE_IDLE;
				// 触发释放事件（可选）
				keyReleased(key);
			}
			break;
		}
	}
}

/**
 *@brief	短按响应
 *@param
 *@return
 */
void KEY::keyPressed(KEY_Config *key)
{
}

/**
 *@brief	长按响应
 *@param
 *@return
 */
void KEY::keyLongPressed(KEY_Config *key)
{

	   if (m_longPressCb) m_longPressCb(key);
}

/**
 *@brief	释放响应
 *@param
 *@return
 */
void KEY::keyReleased(KEY_Config *key)
{
	
	g_last_key_tick = xTaskGetTickCount();//按键延时，密码有效时间
	if (key == &key_up)
	{
		if(xKeyEventGroup != NULL){
				
			 xEventGroupSetBits( xKeyEventGroup, KEY_EVENT_UP);//发送CAN FIFO0中断接收事件标志

			}
		//m_pdisplay->key_staus[0]=1;
		
	}
	else if (key == &key_down)
	{
		if(xKeyEventGroup != NULL){
				
			 xEventGroupSetBits( xKeyEventGroup, KEY_EVENT_DOWN);//发送CAN FIFO0中断接收事件标志

			}

	
	}
	else if (key == &key_enter)
	{


		     // 回调：Enter 门禁
    if (m_enterGateCb && !m_enterGateCb(key)) {
        return;
    }
		
		if(xKeyEventGroup != NULL){
				
			 xEventGroupSetBits( xKeyEventGroup, KEY_EVENT_ENTER);

			}
		
		
	}
	else if (key == &key_esc)
	{
		if(xKeyEventGroup != NULL){
					
		     xEventGroupSetBits( xKeyEventGroup, KEY_EVENT_ESC);//发送CAN FIFO0中断接收事件标志
	
				}
		//m_pdisplay->key_staus[3]=1;
	
	}
}


/* 注：ESC 长按复位与 Enter 长按保存共用同一套机制：
   keyScan() 状态机（CONFIRMED 里满 longPressMs）-> keyLongPressed()
   -> m_longPressCb -> InitAllFunAndPara.cpp 的 KeyLongPressCb（ESC 分支 SoftReset()）。
   两键阈值都在 key.h：KEY_LONGPRESS_MS_DEFAULT(Enter) / KEY_ESC_LONGPRESS_MS(ESC)。 */







