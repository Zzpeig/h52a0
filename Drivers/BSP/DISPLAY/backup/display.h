#ifndef __DISPLAY_H
#define __DISPLAY_H

#include <stdint.h>
#include "./BSP/OLED/oled.h"
#include "./BSP/OLED/f1216.h"
#include <stdarg.h>
#include <string.h>
#include <stdio.h>
#include "./SYSTEM/delay/delay.h"
#include "FreeRTOS.h"
#include "task.h"
#include "event_groups.h"
#include "queue.h"


#define WINDOW_MAX_ITEM 4  // 一屏最多4行
#define SCREEN_MAX_LAYER 6 // 屏幕最大深度
#define SCREEN_MAX_ITEM 32 // 单屏最大行数
#define SCREEN_MAX_DATA 40 // 单屏最大缓存 SCREEN_MAX_DATA 个字节

#define SCREEN_ONE_BYTE 0x10
#define SCREEN_TWO_BYTE 0x20
#define SCREEN_FOUR_BYTE 0x30

#define PARA_MODIDI_OPTION 0x03
#define MODIFI_ONE_PARA 3
#define MODIFI_PARA 2
#define NEXT_SCREEN 1
#define NONE_DO 0

#define COURSMODE_0 0
#define COURSMODE_1 1
#define COURSMODE_2 2
#define COURSMODE_3 3
#define COURSMODE_4 4
#define COURSMODE_5 5

#define DISPLAY_ITEM_LINE_LINK ( _display->m_pItem[ _display->m_head + _display->m_coursItem ] ) .st_plink
#define DISPLAY_ITEM_LINE_LIST ( _display->m_pItem[ _display->m_head + _display->m_coursItem ] ) .st_pListPara
#define DISPLAY_ENTER_FLAG      _display->genterflag
#define DISPLAY_BUFF(x)         _display->pdisDisPlayData[x]
#define DISPLAY_ITEM(a,b,c,d,e) _display->SetScreenItem(a,b,c,d,e)
#define DISPLAY_ITEM_END(a)     _display->SetScreenItem(a)
#define DISPLAY_ITEM_BUFF       _display->pdisPlayItem
#define IS_EDIT_STATUS          (_display->m_EnterStatus == 3)?  true: false

typedef uint8_t (*PTRFUN)(void *);

typedef struct
{
	uint16_t min;
	uint16_t max;
} paralimit16;

typedef struct
{
	uint8_t min;
	uint8_t max;
} paralimit8;

#define ROW_MAX 24 // 一屏最多24行
#define SCREEN_MAX 30
//#define DISPLAY_BUFF 80
#define DATA_VAILD_LENGTH 10
#define CONTENT_LENGTH 40 // 屏幕128 一个汉字2字节，宽12像素（单个符号不超2字节） 故最多10个汉字 20个字节

// 显示使用
#pragma pack(push, 1)
typedef struct
{

	uint32_t st_pContext;  // 项目显示内容
	void *st_plink;		     // 项目跳转指针   下一屏指针或显示数组
	uint8_t *st_pListPara; //列表的参数
	uint8_t st_ItemType;   // 所指向屏幕的项目数   0~15  0：不可修改参数  1：指向一屏  2：可修改参数
	uint8_t dec;
	void *st_pParaLimitFun;
} Item;

typedef struct
{
	Item **preScreen;			   // 上一屏指针
	Item **curScreen;			   // 当前屏指针
	uint8_t curScreenCoursItemNum; // 当前屏第几行高亮
	uint8_t st_LayerHead;		   //
} LayerData;

#pragma pack(pop)

typedef enum
{
	CHAR_TYPE = 1,
	FONT_TYPE = 2
} CodeType;

typedef enum
{
	SKIP_NEXT_SCREEN = 0,
	SKIP_PRE_SCREEN = 1
} ScreenSkipType;

typedef struct
{
	uint8_t st_locateCount : 4;
	uint8_t st_locate : 4;		
	uint8_t st_keyEnterCount : 4;			//记录参数可以按下几次enter
	uint8_t st_keyEnter : 4;					//记录当前按下几次enter
	uint8_t st_Paratype;
	uint8_t st_EnterFlag;

} CoursCtrl;

class Display
{
private:
public:
	Item *m_pItem; // 屏幕项目指针
	Item **m_FirstItem;
	// Item **m_SecondItem;
	PTRFUN m_pfun;
	int8_t m_EnterStatus; // enter键的按键状态
	// KeyType *m_pkey;  //按键值

	uint8_t m_head;		 // 每屏幕项的位置 滚屏会被重新赋值
	uint8_t m_coursItem; // 记录每屏光标位置

	uint8_t m_LayerCount;				 // 层计数
	uint8_t m_flash;					 // 闪动效效生成
	uint8_t m_SreenChange;				 // 屏幕切换
	LayerData m_layer[SCREEN_MAX_LAYER]; // 储存各层显示信息
	CoursCtrl m_CoursLine;

	Item *pdisPlayItem;		  // 屏幕行参数 动态分配空间
	uint8_t *pdisDisPlayData; // 显示内容缓存 动态分配空间

	uint8_t genterflag;

  uint8_t key_staus[4];
	

	
	QueueHandle_t *pEscCmdQueue;
	
	void * pEscQueueData;

	Display(Item **ppItem, Item **ppSItem);
	Display();
	~Display();
	
	
	void dealWithKeyUP(void);
	void dealWithKeyDown(void);
	void dealWithKeyEnter(void);
	void dealWithKeyEsc(void);

	void show_char(uint8_t x, uint8_t y, uint8_t chr, uint8_t size, uint8_t mode);
	void show_font(uint8_t x, uint8_t y, const uint8_t *font_data, uint8_t mode);
	const uint8_t *get_font_code(uint16_t code, CodeType code_type);
	CodeType judgeCharOrFont(uint16_t code);
	void HMI(void);
	void SetScreenFun(PTRFUN _pfun);
	uint8_t SetScreenItem(Item *pItem, uint8_t *pContext = NULL, void *plink = NULL, uint8_t *pParalist = NULL, uint8_t CtrlType = 0, void *pPqraLimit = NULL);
	void reSet(Item *pItem, ScreenSkipType ctrl);
	uint8_t print(uint8_t x, uint8_t y, uint8_t mode, uint8_t flash, Item *pItem, CoursCtrl *pCoursline);
	uint8_t printD(uint8_t *px, uint8_t *py, uint8_t *pi, void *pPara, uint8_t mode, uint8_t enterkey, uint8_t flash, uint8_t minbit);
	void AllocateDataSpace();
};

extern Display display;

#endif
