#ifndef __DISPLAY_H
#define __DISPLAY_H

#include <stdint.h>
#include "./BSP/OLED/oled.h"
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
#define SCREEN_BYTE_MASK 0x30

#define PARA_MODIDI_OPTION 0x03
#define MODIFI_ONE_PARA 3
#define MODIFI_PARA 2
#define NEXT_SCREEN 1
#define NONE_DO 0

#define COURSMODE_0 0   //未选中
#define COURSMODE_1 1   //整行选中
#define COURSMODE_2 2   // 列表文字参数闪烁
#define COURSMODE_3 3   // 数据参数闪烁
#define COURSMODE_4 4   //可变参数闪烁模块（选中多个闪烁）
#define COURSMODE_5 5   //可变参数闪烁模块（选中单个闪烁）



#define MAX_CHAR_POSX       122    // 最大X坐标（字符显示边界）
#define MAX_CHAR_POSY       58     // 最大Y坐标（字符显示边界）
#define CHAR_CN_WIDTH       12     // 汉字字符宽度（像素）
#define CHAR_HEIGHT         16     // 字符高度（像素，用于换行计算）
#define MAGIC_CODE_0C       0x0C   // 特殊文本标记（需根据实际含义修改宏名）
#define CN_CODE_B043        0xB043 // 特殊汉字编码（如"控"，需替换为实际含义）
#define FONT_TYPE_SIMPLIFIED_CN  2  // 默认字体类型（统一命名）
#define FONT_TYPE_TRADITIONAL_CN     3  // 语言3对应的字体类型

#define CHAR_ASCII_HEIGHT   16      // ASCII字符高度（像素，用于换行）
#define CHAR_ASCII_WIDTH    6       // ASCII字符宽度（像素，用于X坐标偏移）
#define CHAR_ASCII_FONT_SIZE 12     // ASCII字体尺寸（传给show_char的参数）
#define FORMAT_CHAR_PERCENT '%'     // 格式化占位符（%）
#define FORMAT_CHAR_DOLLAR  '$'     // 格式化占位符（$）
#define ASCII_CHAR_C 'C'            //  英文字符C
#define FLAG_BIT_1        0x01    // 格式化标识z/o对应的标志位
#define FLAG_BIT_2        0x02    // 格式化标识Z/O对应的标志位

#define PARAM_TYPE_Z 'Z'
#define PARAM_TYPE_O 'O'
#define PARAM_TYPE_D 'D'


// 显示模式（替代魔法值1/0）
#define DISP_MODE_NORMAL       0       // 正常显示
#define DISP_MODE_FLASH        1       // 闪烁/反显显示（根据硬件实际逻辑命名）


#define MAX_LIST_LENGTH  128     // 列表最大选项数（防止越界）
#define CHAR_WIDTH       6       // 字符显示宽度（像素）

#define MAX_LIST_OPTION     128   // 列表最大选项数（防止遍历越界）
#define CHAR_DISP_WIDTH     6     // 单个字符显示宽度（像素）

#define CHAR_DISP_WIDTH 6  // 字符显示宽度（与handleFormatList保持一致）
#define MAX_FLOAT_DECIMAL 4 // 最大小数位数









//// 第一步：定义第5个参数的默认值（根据实际需求修改，比如默认0/空字符串等）
//#define DEFAULT_E_VALUE 0  // 示例默认值，可替换为你需要的常量（如""、-1、NULL等）

//// 第二步：对外暴露统一宏名，兼容4/5参数调用
//#define DISPLAY_ITEM(...) DISPLAY_ITEM_IMPL(__VA_ARGS__, DEFAULT_E_VALUE)

//// 第三步：内层宏，固定解析5个参数（第5个兜底为默认值）
//#define DISPLAY_ITEM_IMPL(a, b, c, d, e, f ...) _display->SetScreenItem(a, b, c, d, e, f)


#define DISPLAY_ITEM(...) _display->SetScreenItem(__VA_ARGS__)


#define DISPLAY_ITEM_LINE_LINK ( _display->m_pItem[ _display->m_head + _display->m_coursItem ] ) .st_plink
#define DISPLAY_ITEM_LINE_LIST ( _display->m_pItem[ _display->m_head + _display->m_coursItem ] ) .st_pListPara
#define DISPLAY_ENTER_FLAG      _display->genterflag
#define DISPLAY_BUFF(x)         _display->pdisDisPlayData[x]
//#define DISPLAY_ITEM(a,b,c,d,e) _display->SetScreenItem(a,b,c,d,e)
//#define DISPLAY_ITEM(a,b,c,d,e,f) _display->SetScreenItem(a,b,c,d,e,f)
#define DISPLAY_ITEM_END(a)     _display->SetScreenItem(a)
#define DISPLAY_ITEM_BUFF       _display->pdisPlayItem
#define IS_EDIT_STATUS          (_display->m_EnterStatus == 3)?  true: false
	



#define RU 1
#define EN 0

//typedef uint8_t (*PTRFUN)(void *);
typedef uint8_t (*PTRFUN)(...);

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
	uint8_t flag;          //flag=1，表示重复显示，不受语言切换影响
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
	FONT_TYPE = 2,
	FONT_TYPE2= 3
} CodeType;

typedef enum
{
	SKIP_NEXT_SCREEN = 0,
	SKIP_PRE_SCREEN = 1
} ScreenSkipType;

typedef struct
{
	uint8_t st_locateCount : 4;       //记录参数标签（%，$）总个数
	uint8_t st_locate : 4;		        //当前光标所在的标签位置
	uint8_t st_keyEnterCount : 4;			//记录参数可以按下几次enter（标签内的数字数数目）
	uint8_t st_keyEnter : 4;					//记录当前按下几次enter（标签内光标所在位置）
	uint8_t st_Paratype;
	uint8_t st_TurnBackTrigger;       //回退到上一个标签参数时置1

} CoursCtrl;

class Display
{
private:
public:
	Item *m_pItem; // 屏幕项目指针
	Item **m_FirstItem;
   
  Item **getCurScreen(void) { return m_layer[m_LayerCount].curScreen; }
	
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
	
//	EventGroupHandle_t *xpCanEventGroup ;
//	
//	uint8_t escEventBit;
	
	QueueHandle_t *pEscCmdQueue;
	
	void * pEscQueueData;

	Display(Item **ppItem, Item **ppSItem);
	Display();
	~Display();
	
	
	void dealWithKeyUP(void);
	void dealWithKeyDown(void);
	void dealWithKeyEnter(void);
	void dealWithKeyEsc(void);

	
	void ShowChar(uint8_t x, uint8_t y, uint8_t chr, uint8_t size, uint8_t mode, uint8_t type = EN);
	void ShowFont(uint8_t x, uint8_t y, const uint8_t *font_data, uint8_t mode);
	
	
	const uint8_t *GetFontCode(uint16_t code, CodeType code_type);

	void HMI(void);
	void SetScreenFun(PTRFUN _pfun);
	uint8_t SetScreenItem(Item *pItem, uint8_t *pContext = NULL, void *plink = NULL, uint8_t *pParalist = NULL, uint8_t CtrlType = 0 ,void *pPqraLimit = NULL);
	void reSet(Item *pItem, ScreenSkipType ctrl);
	uint8_t Print(uint8_t x, uint8_t y, uint8_t mode, uint8_t flash, Item *pItem, CoursCtrl *pCoursline);
	uint8_t PrintPara(uint8_t *px, uint8_t *py, uint8_t *pi, void *pPara, uint8_t mode, uint8_t enterkey, uint8_t flash, uint8_t minbit);
	void AllocateDataSpace();
	
	
inline void handleFormatD(uint8_t* x, uint8_t* y, uint8_t* pIdxStep,
                   uint8_t paraTotalCount, uint8_t* format_flag,
                   uint8_t mode, uint8_t flash, void ** pPara,
                   CoursCtrl* pCoursline, uint8_t m_coursItem,
                  uint8_t ctrlType);
	
inline int8_t handleFormatList( CoursCtrl* pCoursline, void**pPara, Item* pItem, 
                              uint8_t mode, uint8_t flash, uint8_t* x, uint8_t y,
                              uint8_t paraTotalCount, uint8_t* idx_step, 
                              uint8_t* format_flag);


inline  uint8_t* handleFormatFloat( uint8_t** pFormatStr, CoursCtrl* pCoursCtrl, void**pPara, 
                                        uint8_t mode, uint8_t paraTotalCount, 
                                        uint8_t coursItemIdx, uint8_t* pX, uint8_t* pY, 
                                        uint8_t* pIdxStep, uint8_t flash, Item* pItem, uint8_t type);

	
};

extern Display display;

#endif
