#include "display.h"

#define FONT_DATA_BASE 0x80A0000   //占用扇区9,第1页

uint16_t FONT_LEN=*(uint16_t *)FONT_DATA_BASE;//读取汉字长度

uint32_t ASC2_1206=FONT_DATA_BASE+8;//ASCII字模起始位置 固定为偏地址后8个字节
uint32_t FONT_1206=FONT_DATA_BASE+8+384*9;//汉字模起始位置 //总共384个ascii码，每个占9个字节 再加上8字节信息码
uint32_t FONT_TXT=FONT_DATA_BASE+(*((uint16_t *)FONT_DATA_BASE+3));//起始位置第4个字节，指定了汉字内码的偏移地址
uint32_t FONT_TXT2=FONT_TXT+FONT_LEN*2;//繁体汉字内码的偏移地址


#include "../KEY/key.h"   /* P2 extern 收敛：password/passwordshow 归位 key.h */


Display::Display(Item **ppItem, Item **ppSItem)
{
	m_FirstItem = ppItem;
	m_LayerCount = 1;
	// m_pkey =NULL;
	m_coursItem = 0;
	m_EnterStatus = 0;
	m_flash = 0;
	m_head = 0;

	m_CoursLine.st_locate = 1;
	m_CoursLine.st_TurnBackTrigger = 0;
	m_layer[m_LayerCount].curScreen = ppItem;
	m_layer[m_LayerCount].preScreen = ppSItem; // 在主界面按退出键

	m_pfun = NULL;
	m_SreenChange = 0;
	genterflag = 0;
	
	pEscCmdQueue = NULL;
	pEscQueueData = NULL;

}

Display::Display()
{
}

Display::~Display()
{
}


void Display::ShowChar(uint8_t x, uint8_t y, uint8_t chr, uint8_t size, uint8_t mode, uint8_t type)
{ 
    uint8_t temp, t, t1, x0 = x;
    uint8_t y0 = y;
    uint32_t offset = 0;
    
    // 根据类型调整字符偏移和字模起始位置
    if (type == RU) {
       
        chr = chr - 0xA0;
        offset = 192 * 9;
    } else {
        
        chr = chr - 0x20;
        // 检查字符范围（仅标准ASCII模式需要）
        if (chr > 94)
            return; // 0~94共95个字模
    }
    
    //////////////////////字模上半部分 宽6点，高8点/////////////////////////////
    for (t = 0; t < 6; t++)
    {
        y = y0; // 纵坐标复位

        temp = *((uint8_t *)ASC2_1206 + offset + 9 * chr + t);
        for (t1 = 0; t1 < 8; t1++)
        {
            if (temp & 0x80)
                oled.drawPoint(x, y, !mode);
            else
                oled.drawPoint(x, y, mode);
            temp <<= 1;
            y++;
        }
        x++;
    }
    
    //////////////////////字模下半部分 宽6点，高4点////////////////////////////
    x = x0;
    for (; t < 9; t++)
    {
        y = y0 + 8; ////纵坐标指向下半位置

        temp = *((uint8_t *)ASC2_1206 + offset + 9 * chr + t);
        for (t1 = 0; t1 < 8;) // t1，不能置于循环括号里加加
        {
            if (temp & 0x80)
                oled.drawPoint(x, y, !mode);
            else
                oled.drawPoint(x, y, mode);
            temp <<= 1;
            y++;
            t1++;		 // 若t1置于循环括号里加加，下面的判断就错过一个循环周期
            if (t1 == 4) // 如果取字模超半个字节，则
            {
                y = y0 + 8; // 纵坐标复位
                x++;		// 模坐标加1
            }
        }
        x++; // 完成一个字节取模模坐标加1
    }	
}






/**
 *@brief	显示汉字
 *@param  uint8_t x 横坐标,uint8_t y 纵坐标,const uint8_t *font_data 汉字,uint8_t mode 反白
 *@return
 */
void Display::ShowFont(uint8_t x, uint8_t y, const uint8_t *font_data, uint8_t mode)
{
	// 显示当前字符（复用原有逻辑）
	uint8_t temp, t, t1, x0 = x;
	uint8_t y0 = y;

	// 显示上半部分（12x8像素）
	for (t = 0; t < 12; t++)
	{
		y = y0;
		temp = font_data[t];
		for (t1 = 0; t1 < 8; t1++)
		{
			if (temp & 0x80)
				oled.drawPoint(x, y, !mode);
			else
				oled.drawPoint(x, y, mode);
			temp <<= 1;
			y++;
		}
		x++;
	}

	// 显示下半部分（12x4像素）
	x = x0;
	for (; t < 18; t++)
	{
		y = y0 + 8;
		temp = font_data[t];
		for (t1 = 0; t1 < 8;)
		{
			if (temp & 0x80)
				oled.drawPoint(x, y, !mode);
			else
				oled.drawPoint(x, y, mode);
			temp <<= 1;
			y++;
			t1++;
			if (t1 == 4)
			{
				y = y0 + 8;
				x++;
			}
		}
		x++;
	}
}

/**
 *@brief	获取字符或汉字在编码表的地址
 *@param 	uint16_t code 传入字符或汉字的16进制, CodeType code_type 传入字符类型（字符/汉字）
 *@return
 */
const uint8_t *Display::GetFontCode(uint16_t code, CodeType code_type)
{

	uint16_t *strHz;

	if (code_type == CHAR_TYPE)
	{
		// 字符类型
		uint16_t ascii_offset = code;
		return ((uint8_t*)ASC2_1206+ascii_offset * 9);
	}
	else if (code_type == FONT_TYPE)
	{
		// 汉字类型
		strHz = (uint16_t *)FONT_TXT;

		for (uint16_t i = 0; i < FONT_LEN; i++)
		{
			uint16_t tmp = strHz[i] >> 8 | strHz[i] << 8;
			if (code == tmp)
			{
				return ((uint8_t*)FONT_1206+i*18);
			}
		}
	}
	else if (code_type == FONT_TYPE2)
	{
		// 繁体字类型
		strHz = (uint16_t *)FONT_TXT2;

		for (uint16_t i = 0; i < FONT_LEN; i++)
		{
			uint16_t tmp = strHz[i] >> 8 | strHz[i] << 8;
			if (code == tmp)
			{
				return ((uint8_t*)FONT_1206+i*18+FONT_LEN*18);
			}
		}		
	}
	return NULL;
}



/**
 *@brief	屏幕显示项加载
 *@param
 *@return
 */
uint8_t Display::SetScreenItem(Item *pItem, uint8_t *pContext, void *plink, uint8_t *pParalist, uint8_t itemType, void *pPqraLimit)
{
	static Item *pset = NULL;

	if (pItem != NULL)
	{
		pset = pItem;
	}

	if (pset == NULL)
		return 0;

	pset->st_pContext = (uint32_t)pContext;
	pset->st_plink = plink;
	pset->st_pListPara = pParalist;
	pset->st_ItemType = itemType;
	pset->st_pParaLimitFun = pPqraLimit;
	pset->dec = 0;
	//pset->flag = flag;
	pset++;
	return 1;
}

/**
 *@brief	屏幕重定向函数
 *@param	Item *pItem 屏幕指针,uint8_t ctrl 跳转类型
 *@return
 */
void Display::reSet(Item *pItem, ScreenSkipType ctrl)
{
	m_pItem = pItem;
	//*m_pkey =KEYNONE;
	m_head = 0;
	m_coursItem = 0;
	m_CoursLine.st_locate = 1;
	m_EnterStatus = 0;

	m_flash = 0;

	if (ctrl == SKIP_PRE_SCREEN)
	{
		if (m_pfun(m_layer[m_LayerCount].preScreen) == 0)
			return;

		m_pItem = *m_layer[m_LayerCount].preScreen;

		if (m_LayerCount > 0)
		{
			m_LayerCount--;
			m_EnterStatus = 0;
			m_coursItem = m_layer[m_LayerCount].curScreenCoursItemNum;
			m_head = m_layer[m_LayerCount].st_LayerHead;

			m_layer[m_LayerCount].curScreen = m_layer[m_LayerCount + 1].preScreen;
		}
	}
	else if (ctrl == SKIP_NEXT_SCREEN)
	{
		if (pItem->dec == 1) // 将新界面设置为选择翻页
			m_EnterStatus = 3;
	}

	m_SreenChange = 1;
}


/**
 *@brief   绑定页面加载函数
 *@param
 *@return
*/
void Display::SetScreenFun(PTRFUN _pfun)
{
	m_pfun = _pfun;
	m_pfun(m_FirstItem);
	m_pItem = *m_FirstItem;
}
/**
 *@brief		显示数据拆分
 *@param
 *@return
*/

uint8_t  CurrentLanguage = 0;
const unsigned char * GetText(const unsigned char *Str,uint8_t flag)
{  //获取当前语言文本
	 if(flag==1)
   return Str + Str[0 * 2] + Str[0 *2 + 1] * 256;
   else	 
	 {
		 if(CurrentLanguage==3)
   return Str + Str[4 * 2] + Str[4 *2 + 1] * 256;			 
		 else
   return Str + Str[CurrentLanguage * 2] + Str[CurrentLanguage *2 + 1] * 256;
	 }
}

uint8_t Display::PrintPara(uint8_t *px, uint8_t *py, uint8_t *pi, void *pPara, uint8_t mode, uint8_t enterkey, uint8_t flash, uint8_t minbit)
{
	uint32_t tdata;

	Item rItem;

	uint8_t bitCount = 1, j, x = *px, y = *py, i = *pi;
	tdata = *(uint32_t *)pPara;   // 默认按32位读取，避免%F路径(minbit为数字)时高16位被截断

//	if (minbit == 0x0d) // minbit等于0x0d时输入为单字节数据
//	{
//		// uint8_t tmpd
//		tdata = *(uint8_t *)pPara;
//	}
//	else if (minbit == 0x0E)
//	{
//		tdata = *(uint32_t *)pPara;
//	}
	
	if(minbit == 'D'){ // minbit等于 字符 D 时输入为单字节数据
	  tdata = *(uint8_t *)pPara;
	}else if(minbit == 'd'){
		tdata = *(uint16_t *)pPara;
	}else if ( minbit == 'F' || minbit == 'G'){
		tdata = *(uint32_t *)pPara;
	}

	///////////////////计算数据长度////////////////////////////

	if ((minbit == 0) || (minbit > 10)) // minbit>10或等于0时，按实际数目输出
	{
		if (tdata >= 10)
		{
			bitCount = 2;
			if (tdata >= 100)
			{
				bitCount = 3;
				if (tdata >= 1000)
				{
					bitCount = 4;
					if (tdata >= 10000)
					{
						bitCount = 5;
						if (tdata >= 100000)
						{
							bitCount = 6;
							if (tdata >= 1000000)
							{
								bitCount = 7;
								if (tdata >= 10000000)
								{
									bitCount = 8;
								}
							}
						}
					}
				}
			}
		}
	}
	else if (minbit < 10) // 最大位数小于10
	{
		bitCount = minbit;
	}
	/////////////////////取出各位数据并转为ASCII码///////////////////////////////////

	uint8_t data[9];

	for (j = bitCount; j > 0; j--)
	{
		data[j - 1] = tdata % 10 + 0x30;
		tdata = tdata / 10;
		i++;
	}
	data[bitCount] = '\0';

	////////////////////////更改显示内容并写OLED///////////////////////////////////////
	rItem.st_pContext = (uint32_t)data;
	rItem.st_ItemType = enterkey;
	Print(x, y, mode, flash, &rItem, NULL); // 注这为递归调用

	x += 6 * bitCount;

	//////////////////////更新坐标///////////////////////////////////////////////////////
	*px = x;
	*py = y;
	*pi = i;

	return bitCount;
}




/**
 * @brief 【内联函数】根据光标模式和参数位置设置闪烁显示模式
 * @param pCoursline: 光标控制结构体指针（可为NULL，NULL时直接返回原始mode）
 * @param locate: 当前参数计数（目标参数索引）
 * @param mode: 原始光标模式（COURSMODE_2/3/4/5等）
 * @return uint8_t 计算后的闪烁模式（COURSMODE_0/4/5或原始mode）
 * @note 1. 内联特性：减少高频调用的函数栈开销，适配嵌入式场景
 *       2. 空指针防护：pCoursline为NULL时直接返回原始mode，避免崩溃
 *       3. 逻辑保留：完全对齐原函数的分支判断规则
 */
inline uint8_t setFlashMod(const CoursCtrl* pCoursline, uint8_t locate, uint8_t mode)
{
    // 空指针防护：光标控制结构体无效时，直接返回原始模式
    if (pCoursline == NULL) {
        return mode;
    }

    // 按原始模式分支计算闪烁模式（简化if-else为switch，更易读）
    switch (mode) {
        case COURSMODE_2:
            // 模式2：参数匹配则切换为COURSMODE_4，否则COURSMODE_0
            return (locate == pCoursline->st_locate) ? COURSMODE_4 : COURSMODE_0;
        
        case COURSMODE_3:
            // 模式3：参数匹配则切换为COURSMODE_5，否则COURSMODE_0
            return (locate == pCoursline->st_locate) ? COURSMODE_5 : COURSMODE_0;
        
        default:
            // 其他模式：直接返回原始值
            return mode;
    }
}

/**
 * @brief 【内联函数】计算光标模式对应的显示模式（含闪烁逻辑）
 * @param mode: 原始光标模式（COURSMODE_2/3/4/5等）
 * @param char_index: 当前字符索引
 * @param pItem: Item结构体指针（用于计算目标位置，可为NULL）
 * @param p_text: 当前文本指针（判断字符类型：ASCII/汉字，可为NULL）
 * @param flash: 闪烁使能（1=启用，0=禁用）
 * @return uint8_t 计算后的显示模式（DISP_MODE_NORMAL/DISP_MODE_FLASH/原始mode）
 * @note 1. 空指针防护：pItem/p_text为NULL时返回原始mode
 *       2. 完全保留原逻辑的showType计算、闪烁位运算规则
 *       3. 内联特性：减少高频调用的函数栈开销
 */
inline uint8_t calcDisplayMode(uint8_t mode, uint8_t char_index, const Item* pItem, 
                               const uint8_t* p_text, uint8_t flash)
{
    // 空指针防护：pItem/p_text无效时直接返回原始模式，避免崩溃
    if (pItem == NULL || p_text == NULL) {
        return mode;
    }

    // 按光标模式分支计算显示模式
    switch (mode)
    {
        case COURSMODE_5: {
            // 计算字符类型步长（ASCII=1，汉字=2）
            const uint8_t showType = (*p_text >= 128) ? 2 : 1;
            // 字符索引匹配目标位置时启用闪烁，否则正常显示
            return (char_index == (pItem->st_ItemType * showType)) 
                   ? (DISP_MODE_FLASH & flash)  // 闪烁使能（flash=1时生效）
                   : DISP_MODE_NORMAL;
        }
        case COURSMODE_4:
            // 强制闪烁（受flash使能控制）
            return DISP_MODE_FLASH & flash;
        case COURSMODE_3:
        case COURSMODE_2:
            // 强制正常显示
            return DISP_MODE_NORMAL;
        default:
            // 其他模式返回原始值
            return mode;
    }
}



/**
 * @brief 处理格式化标识 %D 的核心逻辑
 * @param[in/out] x: 显示X坐标（会被PrintPara修改）
 * @param[in/out] y: 显示Y坐标（会被PrintPara修改）
 * @param[in/out] char_index: 字符索引（会被PrintPara修改）
 * @param[in] format_total_count: 总占位符数量
 * @param[in/out] format_flag: 格式化标识位（会重置为0）
 * @param[in] mode: 原始显示模式
 * @param[in] flash: 闪烁使能
 * @param[in/out] pPara: 参数列表指针（会偏移+1）
 * @param[in/out] pCoursline: 光标控制结构体（可为NULL）
 * @param[in] m_coursItem: 光标项索引（类成员）
 * @param[in/out] p_text: 文本指针（空指针时跳过非法标识）
 * @param[out] char_step: 输出字符步长（格式化标识的字节偏移量）
 * @return void
 */
inline void Display::handleFormatD(uint8_t* x, uint8_t* y, uint8_t* pIdxStep,
                   uint8_t paraTotalCount, uint8_t* format_flag,
                   uint8_t mode, uint8_t flash, void ** pPara,
                   CoursCtrl* pCoursline, uint8_t m_coursItem,
                   uint8_t ctrlType)
{
    // 1. 空指针校验（避免崩溃）
    if (*pPara == NULL || pCoursline == NULL)
    {
        //*p_text += *char_step;  // 跳过非法标识，避免后续解析异常
        return;
    }
  
    // 2. 设置闪烁模式
    uint8_t displayMode = setFlashMod(pCoursline, paraTotalCount, mode);
    
    // 3. 调用printD显示十进制参数
    uint8_t paraCount = PrintPara(
        x,                      // 输出X坐标（更新后）
        y,                      // 输出Y坐标（更新后）
        pIdxStep,             // 字符索引（更新后）
        *pPara,                 // 参数列表指针
        displayMode,               // 显示模式
        pCoursline->st_keyEnter,// 光标回车状态
        flash,                  // 闪烁使能
        ctrlType                    // 预留参数
    );
  
		
		
		 // 4. 参数列表指针偏移（指向下一个参数）
		if(ctrlType == 'D'){
      *pPara = (uint8_t*)*pPara + 1; 
		}
		else if(ctrlType == 'd')
		{
			 *pPara = (uint16_t*)*pPara + 1; 
		}
    
  
    
    // 6. 光标定位判断（当前参数是光标选中项，且在光标行）
    if ((paraTotalCount == pCoursline->st_locate) &&  // 当前参数是光标选中项
        (m_coursItem * CHAR_ASCII_HEIGHT == *y))          // 光标行 = 当前行
    {
        // 更新光标选中参数的长度
        pCoursline->st_keyEnterCount = paraCount;
			
			
			
			  if( pCoursline->st_TurnBackTrigger == 1) //后退到前一个参数标签时触发
						{
							   pCoursline->st_keyEnter = paraCount-1;
							
							   pCoursline->st_TurnBackTrigger = 0;
						}
			
			
			
			
			

        // 确定参数类型（根据format_flag）
        if ((*format_flag & FLAG_BIT_2) == FLAG_BIT_2)
        {
            pCoursline->st_Paratype = (ctrlType == 'D')? 'Z':'z';
        }
        else if ((*format_flag & FLAG_BIT_1) == FLAG_BIT_1)
        {
            pCoursline->st_Paratype =(ctrlType == 'D')? 'O':'o'; 
            pCoursline->st_keyEnterCount = 1;  // 特殊类型：参数长度强制为1
        }
        else
        {
					pCoursline->st_Paratype =(ctrlType == 'D')? 'D':'d';
        }
        
        *format_flag = 0; // 重置格式化标识位
    }
}





/**
 * @brief 处理课程列表项的显示与参数校验
 * @param[in] pCoursline 课程行结构体指针（核心上下文）
 * @param[in] pPara 三级指针，指向列表数据的入口
 * @param[in] pItem 当前菜单项结构体指针
 * @param[in] mode 显示模式（COURSMODE_0/2/3/4/5等）
 * @param[in] flash 闪烁标记（用于显示控制）
 * @param[in,out] x 显示横坐标（输出后更新）
 * @param[in] y 显示纵坐标（仅用于定位判断）
 * @param[in] format_total_count 当前参数计数
 * @param[out] idx_step 输出字符偏移量（供外部更新索引）
 * @param[in,out] format_flag 格式标记（0/'l'/'x'）
 * @return 处理结果：0-成功，1-参数无效，2-内存异常
 */

inline int8_t Display::handleFormatList(CoursCtrl* pCoursline, void** pPara, Item* pItem, 
                                        uint8_t mode, uint8_t flash, uint8_t* x, uint8_t y,
                                        uint8_t paraTotalCount, uint8_t* idx_step, 
                                        uint8_t* format_flag)
{
    // --------------- 1. 入参快速校验（无效直接返回）---------------
    if (pCoursline == NULL || pPara == NULL || *pPara == NULL ||
        pItem == NULL || x == NULL || idx_step == NULL || format_flag == NULL)
    {
        return 1; // 参数无效
    }

    // --------------- 2. 三级指针分步解耦（语义化命名降低复杂度）---------------
    uint8_t ***pListGroup = (uint8_t ***)(*pPara);       // 列表组（原三级指针）
    uint8_t **pListOptions = NULL;                       // 列表选项数组（原二级指针）
    uint8_t *pDisplayData = NULL;                        // 单条显示数据（原一级指针）

    if (pListGroup == NULL || *pListGroup == NULL)
    {
        return 1;
    }
    pListOptions = *pListGroup; // 取出当前列表选项数组

    // --------------- 3. 计算列表有效选项数（带边界保护）---------------
    uint8_t validOptionCount = 0;
    uint8_t **pOptionIter = pListOptions;
    while (pOptionIter != NULL && *pOptionIter != NULL && validOptionCount < MAX_LIST_OPTION)
    {
        validOptionCount++;
        pOptionIter++;
    }

    // --------------- 4. 校验并获取目标列表项（越界重置为0）---------------
    uint8_t targetIndex = pItem->st_pListPara[paraTotalCount - 1];
    if (targetIndex >= validOptionCount)
    {
        targetIndex = 0;
        pItem->st_pListPara[paraTotalCount - 1] = 0;
    }
    pDisplayData = pListOptions[targetIndex];
    if (pDisplayData == NULL) // 空数据兜底
    {
        return 2; // 数据异常
    }

    // --------------- 5. 处理特殊标记文本（仅查找字符串，无内存分配）---------------
    uint16_t dispStrLen = strlen((const char *)pDisplayData);
    uint8_t *pRealText = NULL;
    if (pDisplayData[0] == MAGIC_CODE_0C)
    {
        // GetText仅查找字符串，无内存申请，无需释放
        pRealText = (uint8_t *)GetText(pDisplayData, pItem->flag);
        if (pRealText != NULL)
        {
            dispStrLen = strlen((const char *)pRealText);
        }
    }

    // --------------- 6. 确定光标显示模式 ---------------
    uint8_t displayMode = setFlashMod(pCoursline, paraTotalCount, mode);

    // --------------- 7. 构造显示项并输出（低版本初始化）---------------
    Item dispItem;
    memset(&dispItem, 0, sizeof(Item)); // 兼容低版本编译器初始化
    dispItem.st_pContext = (uint32_t)(pRealText ? pRealText : pDisplayData);
    dispItem.flag = pItem->flag;
    dispItem.st_ItemType = pCoursline->st_keyEnter;
    Print(*x, y, displayMode, flash, &dispItem, NULL);

    // --------------- 8. 更新显示坐标和偏移量 ---------------
    *x += CHAR_DISP_WIDTH * dispStrLen;
    *idx_step = dispStrLen;

    // --------------- 9. 标记当前菜单项参数类型 ---------------
    if ((paraTotalCount == pCoursline->st_locate) && (m_coursItem * 16 == y))
    {
        pCoursline->st_keyEnterCount = 1;
        pCoursline->st_Paratype = (*format_flag == 0) ? 'l' : 'x';
        *format_flag = 0; // 重置格式标记
			
			   if( pCoursline->st_TurnBackTrigger == 1) //后退到前一个参数标签时触发
						{
							   pCoursline->st_keyEnter = 0;
							
							   pCoursline->st_TurnBackTrigger = 0;
						}
			
    }

    // --------------- 10. 更新列表组指针（同步到外部）---------------
    pListGroup++;
    *pPara = pListGroup;

    return 0; // 处理成功
}

/**
 * 处理浮点型参数的显示逻辑（对齐handleFormatList命名风格）
 * @param pFormatStr    指向格式字符串的指针（会被修改）
 * @param pCoursline    课程控制结构体指针
 * @param pPara         参数数据指针（会被修改）
 * @param pFloatFlag    浮点标志位（会被修改）
 * @param mode          当前显示模式
 * @param formatCount   格式计数（原ParaCount）
 * @param coursItemIdx  课程项索引（原m_coursItem）
 * @param pX            显示X坐标（会被修改）
 * @param pY            显示Y坐标（会被修改）
 * @param pIdxStep      字符计数/步长（会被修改，原i）
 * @param flash         闪烁标志
 * @param pItem 
 * @return              处理后的格式字符串指针pFormatStr
 */
inline  uint8_t* Display::handleFormatFloat( uint8_t** pFormatStr, CoursCtrl* pCoursline, void **pPara, 
                                        uint8_t mode, uint8_t paraTotalCount, 
                                        uint8_t coursItemIdx, uint8_t* pX, uint8_t* pY, 
                                        uint8_t* pIdxStep, uint8_t flash,Item* pItem, uint8_t type )
{
    // --------------- 1. 入参快速校验（无效直接返回）---------------
    if (pCoursline == NULL || pFormatStr == NULL ||    pPara == NULL ||
                pX == NULL ||         pY == NULL || pIdxStep == NULL   )
    {
        return *pFormatStr; // 参数无效，返回原指针
    }

    // --------------- 2. 局部变量语义化命名 ---------------
         
    uint16_t multiple = 1;
		static uint8_t floatFlag=0;
		uint8_t	dismode;
	  uint8_t decimalBitCount = *(*pFormatStr + 3) - 0x30;
		
		for (int t = 0; t < decimalBitCount; t++)
		{
			multiple *= 10;
		}
		
		
		
		
		 uint32_t floatData; 
		
		      if((pItem->st_ItemType & SCREEN_BYTE_MASK) == SCREEN_ONE_BYTE)
					{
						floatData = (type=='F')?*((int8_t *)*pPara):*((uint8_t *)*pPara);
					}
		      else if ((pItem->st_ItemType & SCREEN_BYTE_MASK) == SCREEN_TWO_BYTE)
					{
						floatData = (type=='F')?*((int16_t *)*pPara):*((uint16_t *)*pPara);
					}
					else if ((pItem->st_ItemType & SCREEN_BYTE_MASK) == SCREEN_FOUR_BYTE)
					{
						floatData = (type=='F')?*((int32_t *)*pPara):*((uint32_t *)*pPara);
					}
		

    // --------------- 3. 处理浮点数整数部分 ---------------
		if( floatFlag == 0 )
    {
       
							
				if( type == 'F'){//有符号数转为无符号数

		   // 处理负数显示
			  dismode	= setFlashMod(pCoursline, 0xff, mode);
			
        if ((int32_t)floatData < 0)
        {
            floatData *= -1; // 转为正数
            ShowChar(*pX, *pY, '-', 12, dismode); // 绘制负号
            *pX += CHAR_DISP_WIDTH; // 坐标偏移（与handleFormatList对齐）
            (*pIdxStep)++;          // 步长计数
        }
		
			}
					
							
      
				
				 floatData /=multiple;//计算出整数部份
				
      	dismode	= setFlashMod(pCoursline, paraTotalCount, mode);		
        // 打印整数部分
      uint8_t  paraCount = PrintPara(pX, pY, pIdxStep, &floatData, dismode, 
                          pCoursline->st_keyEnter, flash, 0);

        // 标记当前菜单项参数类型（对齐handleFormatList逻辑）
        if ((paraTotalCount == pCoursline->st_locate) && (coursItemIdx * 16 == *pY))
        {
            pCoursline->st_keyEnterCount = paraCount;
            //pCoursline->st_Paratype = 'F';
					   pCoursline->st_Paratype =type;
					  if( pCoursline->st_TurnBackTrigger == 1) //后退到前一个参数标签时触发
						{
							   pCoursline->st_keyEnter = paraCount-1;
							
							   pCoursline->st_TurnBackTrigger = 0;
						}
					
					
					
        }

				if(decimalBitCount > 0)
				{
					 if (*(*pFormatStr + 2) == '.') // 检测小数点，切换到小数部分处理
          {
					  floatFlag = 1;
            // 更新参数指针和格式字符串指针
            return 0;
          }
				}
				else{ //小数位数为0时
						*pFormatStr += 4;	
				}
				
       
       
    }
   
    else if( floatFlag == 1){ // --------------- 4. 处理浮点数小数部分 ---------------
    
       if ((pItem->st_ItemType & 0x80) != 0x80)
				{

					pItem->dec = *(*pFormatStr + 3) - 0x30;
				}
								
        // 设置小数部分显示模式
        uint8_t	dismode	= setFlashMod(pCoursline, 0xff, mode);
        
        // 绘制小数点
        ShowChar(*pX, *pY, '.', 12, dismode);
        *pX += CHAR_DISP_WIDTH;
        (*pIdxStep)++;

        // 解析小数位数（带边界保护）
        decimalBitCount = *(*pFormatStr + 3) - 0x30;
        if (decimalBitCount > MAX_FLOAT_DECIMAL)
        {
            decimalBitCount = MAX_FLOAT_DECIMAL;
        }

        // 放大小数部分为整数
				
				if ((int32_t)floatData < 0)
        {
            floatData *= -1; // 转为正数
				}
				
				
       floatData = floatData % multiple; // 取出小数部

        // 重新设置显示模式
				
				dismode	= setFlashMod(pCoursline, paraTotalCount, mode);
				
  
        // 打印小数部分
       uint8_t paraCount = PrintPara(pX, pY, pIdxStep, &floatData, dismode, 
                          pCoursline->st_keyEnter, flash, decimalBitCount);
  

        // 标记当前菜单项参数类型
        if ((paraTotalCount == pCoursline->st_locate) && (coursItemIdx * 16 == *pY))
        {
            pCoursline->st_keyEnterCount = paraCount;
           // pCoursline->st_Paratype = 'F';
					   pCoursline->st_Paratype =type;
					   if( pCoursline->st_TurnBackTrigger == 1) //后退到前一个参数标签时触发
						{
							   pCoursline->st_keyEnter = paraCount-1;
							
							   pCoursline->st_TurnBackTrigger = 0;
						}
					
					
        }
				 floatFlag=0; //重置浮点标志
		   	*pFormatStr += 4;	
				
    }

    // --------------- 5. 更新参数指针和格式字符串指针 ---------------
    if ((pItem->st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
							{
								 *pPara = (uint16_t*)*pPara + 1; 
							}
							else if ((pItem->st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
							{
								 *pPara = (uint32_t*)*pPara + 1; 
							}
							
    

    return *pFormatStr;
}

/**
 * @brief  显示屏文本打印函数
 * @param  x: 起始X坐标
 * @param  y: 起始Y坐标
 * @param  mode: 显示模式（如正常/反显）
 * @param  flash: 闪烁使能（当前未使用，保留参数兼容）
 * @param  pItem: 文本项指针（含文本内容、标志位等）
 * @param  pCoursline: 光标控制指针（用于记录参数数量）
 * @retval 0: 成功，其他: 错误码（扩展错误处理）
 */

uint8_t Display::Print(uint8_t x, uint8_t y, uint8_t mode, uint8_t flash, Item *pItem, CoursCtrl *pCoursline)
{
	//  空指针校验（避免崩溃，增加错误返回）
    if (pItem == NULL || pItem->st_pContext == NULL)
    {
        return 1; // 错误码：参数无效
    }
	
	
	//  变量重命名（语义化命名，避免混淆）
	uint8_t format_total_count=0;
    uint8_t format_param_count = 0;          // 参数计数器（光标逻辑用）
    uint8_t char_step = 0;           // 字符步长（1=ASCII，2=汉字）
		uint8_t idx_step=0;              //字符索引
		uint8_t char_index = 0;
   
    void *pPara = pItem->st_plink;	
    uint8_t *p_text = (uint8_t *)pItem->st_pContext; // 文本内容指针
    CodeType char_type;              // 字符类型（ASCII/汉字）
    uint16_t unicode_code = 0;       // 汉字Unicode编码（拼接后）
    const uint8_t *font_data = NULL; // 字体数据指针
	//光标参数
	
    uint8_t disp_mode = mode; // 初始化显示模式为入参值（避免未初始化）	 
	
	 // 特殊文本标记处理（如动态获取文本）
    if (p_text[0] == MAGIC_CODE_0C)
    {
        p_text = (uint8_t *)GetText((uint8_t *)pItem->st_pContext, pItem->flag);
        // 二次校验：GetText返回可能为NULL
        if (p_text == NULL)
        {
            return 2; // 错误码：获取文本失败
        }
    }
	
	
	// 5. 循环解析文本（直到字符串结束）
   






		while (*p_text != '\0')
    {
		  
		    // 按光标模式分支处理显示模式

        disp_mode = calcDisplayMode(mode, char_index, pItem, p_text, flash);
		    // 超出屏幕底部，清屏后从头显示
        if (y > MAX_CHAR_POSY)//下边界越界处理
        {
           return 3;
        }         
		  
		 
		  
		  
        if (*p_text >= 128) {//中文,繁体中文,俄语
            // 校验：避免字符串末尾单个高字节导致越界
            if (*(p_text + 1) == '\0')
            {
                break; // 非法汉字（仅1字节），退出解析
            }
			
			  if (x + CHAR_CN_WIDTH  > MAX_CHAR_POSX) {
                return 3;     
            } 

		
		    // 拼接汉字编码（高字节<<8 + 低字节）
            unicode_code = ((uint16_t)*p_text << 8) | *(p_text + 1);
            char_step = 2; // 汉字占2字节（步长2）
		        idx_step = 2;
	       
// -------------------------- 光标&显示模式设置逻辑（核心优化） --------------------------

		
            // 特殊汉字处理（0xB043）
            if (unicode_code == CN_CODE_B043)//只要检查到字符编码为0xB043，就可认为是温度符号不用区分语言
            {
				//
                ShowChar(x, y, *p_text, CHAR_HEIGHT, disp_mode,RU);
                x += CHAR_ASCII_WIDTH; // 特殊汉字按ASCII宽度偏移
				
				// 字母C偏移1像素
                ShowChar(x, y, ASCII_CHAR_C, CHAR_HEIGHT, disp_mode,RU);
                x += CHAR_ASCII_WIDTH;
				
            }
			      else
            {
                // 9. 多语言字体选择（消除冗余分支）
                switch (CurrentLanguage)
                {
                    case 0: // 中文
					 
                        font_data = GetFontCode(unicode_code, (CodeType)FONT_TYPE_SIMPLIFIED_CN);
						 break;
                    case 1: // 英文
                         //处理英文的情况，应是 *p_text >= 128，之个位置不用处理
                        break;
                    case 2: // 俄语
                        ShowChar(x, y, *p_text, CHAR_HEIGHT, disp_mode,RU);
                        x += CHAR_ASCII_WIDTH;
					             	char_step = 1; //俄语偏移步长为1
										    idx_step = 1;
                        font_data = NULL; // 标记无需调用show_font
                        break;
                    case 3: //繁体中文
                        font_data = GetFontCode(unicode_code,  (CodeType)FONT_TYPE_TRADITIONAL_CN);
                        break;
                    default:
                        font_data = GetFontCode(unicode_code,  (CodeType)FONT_TYPE_SIMPLIFIED_CN);
                        break;
                }
				
				
				    

                // 10. 正常汉字显示（font_data有效时）
                if (font_data != NULL)
                {
                    ShowFont(x, y, font_data, disp_mode);
                }
                    x += CHAR_CN_WIDTH; // 汉字宽度偏移								
            }
        }
		    else{// 英文

				 if (x + CHAR_ASCII_WIDTH  > MAX_CHAR_POSX) {//右边界越界处理
               // return 3;
					       break;
				 }
				
				 if ((*(p_text) == FORMAT_CHAR_PERCENT) || (*(p_text) == FORMAT_CHAR_DOLLAR)){//参数显示
        
						
	  
				    format_total_count++;  // 总占位符数量（原ParaCount）
						if (*(p_text) == FORMAT_CHAR_PERCENT)
						{
							format_param_count++;  // 参数型占位符数量（原ParaCount2，用于光标逻辑）
						}
						
						// 初始化格式化标志位（原isx）
              uint8_t format_flag = 0;
						
						 	char_step = 2; // （步长2字节）% + d/D/F 等跳过任意两个字符
		          idx_step = 2;
						
                       
				      switch (*(p_text + 1))
							{
								case 'z':
									format_flag |= FLAG_BIT_2;//2
								case 'o':
									format_flag |= FLAG_BIT_1;//1
								case 'd':{
									         handleFormatD(&x, &y, &char_index,
													 format_total_count, &format_flag,
													 mode, flash, &pPara,
													 pCoursline, m_coursItem,
													 'd');
												   idx_step = 0;
									         break;
								}
								        
									break;
								case 'Z'://无操作
									format_flag |= FLAG_BIT_2;//2
								case 'O'://合并闪烁	,10进行数单字节0~255
									format_flag |= FLAG_BIT_1;//1
								case 'D':{//单独闪烁	,10进行数单字节0~255
								 
													 handleFormatD(&x, &y, &char_index,
													 format_total_count, &format_flag,
													 mode, flash, &pPara,
													 pCoursline, m_coursItem,
													  'D');
												   idx_step = 0;
									         break;
                 }
								case 'F':{
									        handleFormatFloat( &p_text,  pCoursline, &pPara, 
                                             mode, format_total_count, 
                                             m_coursItem, &x, &y, 
                                             &char_index,flash,pItem, 'F');
									
									           char_step = 0; 
                              idx_step = 0;									
														break;
								}
								case 'G':{
									          handleFormatFloat( &p_text,  pCoursline, &pPara, 
                                             mode, format_total_count, 
                                             m_coursItem, &x, &y, 
                                             &char_index,flash,pItem, 'G');
									
									           char_step = 0; 
                              idx_step = 0;									
								
									break;
                }
								case 'x':
									format_flag = 1;
								case 'l':{
									
														 handleFormatList(pCoursline, &pPara, pItem, mode, flash, 
                                           &x, y, format_total_count, &idx_step, 
                                           &format_flag);
		
									break;
								}
								default:
									 	ShowChar(x, y, *p_text, CHAR_ASCII_FONT_SIZE, disp_mode);
						      	x += CHAR_ASCII_WIDTH;
								    char_step = 1;          // 步长1字节
							      idx_step = 1;
								   if (*(p_text) == FORMAT_CHAR_PERCENT){
								     format_total_count--;  // 总占位符数量（原ParaCount）
							       format_param_count--;  // 参数型占位符数量（原ParaCount2，用于光标逻辑）
									 }
								
									break;
							}
				    } 
				 else{// 普通ASCII字符（如字母、数字、符号）：直接显示

							ShowChar(x, y, *p_text, CHAR_ASCII_FONT_SIZE, disp_mode);
							x += CHAR_ASCII_WIDTH;  // 按ASCII字符宽度偏移
							char_step = 1;          // 步长1字节
							idx_step = 1;
				  }

		} 

		// 指针偏移（按字符步长移动，避免重复p++）
        p_text += char_step;//更改子符指针
		    char_index += idx_step;//记录字符位置

	  }	//end while
	 // 13. 光标位置更新（确保计数有效）
    if (pCoursline != NULL && (m_coursItem * CHAR_HEIGHT == y))
    {
        pCoursline->st_locateCount = format_param_count;
    }

    return 0; // 成功
}

void Display::dealWithKeyUP(void)
{
	//gscreensleep = 180; // 屏幕休眠
	
//	if(key_staus[0] == 0) return;
//	 key_staus[0] = 0;
	
	Item *pItem = &m_pItem[m_head];
	if (m_EnterStatus == 0)
	{
		m_coursItem--;
		// if(m_coursItem<0)
		if (m_coursItem == 0xFF)
		{
			m_coursItem = 0;
			if (m_head > 0) // 表示滚屏存在
			{
				m_head--; // 更改滚屏首指针
			}
		}
	}

	if (m_EnterStatus == 3)
	{
		switch (m_CoursLine.st_Paratype)
		{
		case 'd':
		{
			uint16_t *pdat = (uint16_t *)pItem[m_coursItem].st_plink; // st_plink在为d的情况下为参数数组或单一参数
			uint16_t dat = 1;

			for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
			{
				dat *= 10;
			}

			pdat[m_CoursLine.st_locate - 1] += dat;

			// 上限值
			paralimit16 *pParalimit = (paralimit16 *)pItem[m_coursItem].st_pParaLimitFun;

			if(pParalimit != NULL)//if((pParalimit != NULL)&&(pParalimit->en == 1))
			{
				if (pdat[m_CoursLine.st_locate - 1] > pParalimit->max)
				{
					pdat[m_CoursLine.st_locate - 1] = pParalimit->max;
				}
			}

			break;
		}
		case 'o':
		{
			uint16_t *pdat = (uint16_t *)pItem[m_coursItem].st_plink;
			pdat[m_CoursLine.st_locate - 1]++;
			break;
		}
		case 'O':
		{
			uint8_t *pdat = (uint8_t *)pItem[m_coursItem].st_plink;
			pdat[m_CoursLine.st_locate - 1]++;
			break;
		}
		case 'D':
		{
			uint8_t *pdat = (uint8_t *)pItem[m_coursItem].st_plink;
			uint8_t dat = 1;

			for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
			{
				dat *= 10;
			}
			if ((uint16_t)pdat[m_CoursLine.st_locate - 1] + dat <= 255)
				pdat[m_CoursLine.st_locate - 1] += dat;

			// 上限值
			paralimit8 *pParalimit = (paralimit8 *)pItem[m_coursItem].st_pParaLimitFun;

			if(pParalimit != NULL)//if((pParalimit != NULL)&&(pParalimit->en == 1))
			{
				if (pdat[m_CoursLine.st_locate - 1] > pParalimit->max)
				{
					pdat[m_CoursLine.st_locate - 1] = pParalimit->max;
				}
			}

			break;
		}
		case 'F':
		{
			int16_t *pdat16;
			int32_t *pdat;
			int8_t *pdat8;

			if((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
			{
				 pdat8 = (int8_t *)pItem[m_coursItem].st_plink;
			}
			else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
			{
				pdat16 = (int16_t *)pItem[m_coursItem].st_plink;
			}
			else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
			{
				pdat = (int32_t *)pItem[m_coursItem].st_plink;
			}

			if (m_CoursLine.st_locate % 2 != 0)
			{ // 整数部分

				uint32_t dat = 1;

				for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
				{
					dat *= 10;
				}

				uint8_t tmp = 0;

				tmp = pItem[m_coursItem].dec;

				uint16_t times = 1;
				for (uint8_t t = 0; t < tmp; t++)
				{
					times *= 10; // 扩大小数位数的倍数
				}
				dat = dat * times;

				if((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
				{
					 pdat8[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					pdat16[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
			}
			else
			{ // 小数部分
				uint16_t dat = 1;

				for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
				{
					dat *= 10;
				}
				
				if((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
				{
					 pdat8[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					pdat16[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
			}

			// 上限值
			paralimit16 *pParalimit = (paralimit16 *)pItem[m_coursItem].st_pParaLimitFun;

			if(pParalimit != NULL)//if((pParalimit != NULL)&&(pParalimit->en == 1))
			{
        if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
				{
					if (pdat8[(m_CoursLine.st_locate - 1) / 2] > pParalimit->max)
					{
						pdat8[(m_CoursLine.st_locate - 1) / 2] = pParalimit->max;
					}
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					if (pdat16[(m_CoursLine.st_locate - 1) / 2] > pParalimit->max)
					{
						pdat16[(m_CoursLine.st_locate - 1) / 2] = pParalimit->max;
					}
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					if (pdat[(m_CoursLine.st_locate - 1) / 2] > pParalimit->max)
					{
						pdat[(m_CoursLine.st_locate - 1) / 2] = pParalimit->max;
					}
				}
			}

			break;
		}
		case 'G':
		{
			/*
			uint16_t *pdat16;
			uint32_t *pdat;

			if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
			{
				pdat16 = (uint16_t *)pItem[m_coursItem].st_plink;
			}
			else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
			{
				pdat = (uint32_t *)pItem[m_coursItem].st_plink;
			}

			if (m_CoursLine.st_locate % 2 != 0)
			{ // 整数部分

				uint32_t dat = 1;

				for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
				{
					dat *= 10;
				}

				uint8_t tmp = 0;

				tmp = pItem[m_coursItem].dec;

				uint16_t times = 1;
				for (uint8_t t = 0; t < tmp; t++)
				{
					times *= 10; // 扩大小数位数的倍数
				}
				dat = dat * times;

				if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					pdat16[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
			}
			else
			{ // 小数部分
				uint16_t dat = 1;

				for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
				{
					dat *= 10;
				}
				// pdat[(m_CoursLine.st_locate-1)/2]+=dat;
				if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					pdat16[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
			}

			paralimit16 *pParalimit = (paralimit16 *)pItem[m_coursItem].st_pParaLimitFun;
			// 上限值
			if(pParalimit != NULL)//if ((pParalimit != NULL)&&(pParalimit->en == 1))
			{

				if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					if (pdat16[(m_CoursLine.st_locate - 1) / 2] > pParalimit->max)
					{
						pdat16[(m_CoursLine.st_locate - 1) / 2] = pParalimit->max;
					}
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					if (pdat[(m_CoursLine.st_locate - 1) / 2] > pParalimit->max)
					{
						pdat[(m_CoursLine.st_locate - 1) / 2] = pParalimit->max;
					}
				}
			}
      */
			uint16_t *pdat16;
			uint32_t *pdat;
			uint8_t *pdat8;

			if((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
			{
				 pdat8 = (uint8_t *)pItem[m_coursItem].st_plink;
			}
			else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
			{
				pdat16 = (uint16_t *)pItem[m_coursItem].st_plink;
			}
			else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
			{
				pdat = (uint32_t *)pItem[m_coursItem].st_plink;
			}

			if (m_CoursLine.st_locate % 2 != 0)
			{ // 整数部分

				uint32_t dat = 1;

				for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
				{
					dat *= 10;
				}

				uint8_t tmp = 0;

				tmp = pItem[m_coursItem].dec;

				uint16_t times = 1;
				for (uint8_t t = 0; t < tmp; t++)
				{
					times *= 10; // 扩大小数位数的倍数
				}
				dat = dat * times;

				if((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
				{
					 pdat8[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					pdat16[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
			}
			else
			{ // 小数部分
				uint16_t dat = 1;

				for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
				{
					dat *= 10;
				}
				
				if((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
				{
					 pdat8[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					pdat16[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
			}

			// 上限值
			paralimit16 *pParalimit = (paralimit16 *)pItem[m_coursItem].st_pParaLimitFun;

			if(pParalimit != NULL)//if((pParalimit != NULL)&&(pParalimit->en == 1))
			{
        if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
				{
					if (pdat8[(m_CoursLine.st_locate - 1) / 2] > pParalimit->max)
					{
						pdat8[(m_CoursLine.st_locate - 1) / 2] = pParalimit->max;
					}
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					if (pdat16[(m_CoursLine.st_locate - 1) / 2] > pParalimit->max)
					{
						pdat16[(m_CoursLine.st_locate - 1) / 2] = pParalimit->max;
					}
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					if (pdat[(m_CoursLine.st_locate - 1) / 2] > pParalimit->max)
					{
						pdat[(m_CoursLine.st_locate - 1) / 2] = pParalimit->max;
					}
				}
			}

			break;
		}
		case 'x':
		case 'l':
		{
			uint8_t tmp;

			tmp = m_CoursLine.st_locate - 1;
			pItem[m_coursItem].st_pListPara[tmp]++;

			uint8_t ***pppdata;
			pppdata = (uint8_t ***)pItem[m_coursItem].st_plink; // 取得字符串列表指针，列表如 {{aa,bb,NULL},{cc,dd,NULL}}

			uint8_t **ppdata;
			ppdata = *(pppdata + tmp); // 取得字符串列表项目指针，项目如{aa,bb}

			uint8_t *pdata;
			pdata = ppdata[pItem[m_coursItem].st_pListPara[tmp]]; // 取得项目内容，如{aa}或{bb}

			if (pdata == NULL) // 若项目内容为空表示计数已达最大值
				pItem[m_coursItem].st_pListPara[tmp] = 0;

			break;
		}

		default:
			break;
		}
	}

	//*m_pkey=KEYNONE;
}

void Display::dealWithKeyDown(void)
{
	Item *pItem = &m_pItem[m_head];
	
//	 if(key_staus[1] == 0) return;
//	  key_staus[1] = 0;
	
	if (m_EnterStatus == 0)
	{
		m_coursItem++;

		if (m_pItem[m_coursItem].st_pContext == NULL)
		{
			m_coursItem--;
		}

		if (m_coursItem == WINDOW_MAX_ITEM) // 己达窗口最取大显示条目数，需进行滚屏设置
		{
			m_coursItem = WINDOW_MAX_ITEM - 1;
			m_head++;
			if (m_pItem[m_head + WINDOW_MAX_ITEM - 1].st_pContext == NULL)
			{
				m_head--; // 回减headItem，保持headItem不变
			}
		}
	}

	if (m_EnterStatus == 3)
	{

		switch (m_CoursLine.st_Paratype)
		{
		case 'd':
		{
			uint16_t *pdat = (uint16_t *)pItem[m_coursItem].st_plink;
			uint16_t dat = 1;

			for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
			{
				dat *= 10;
			}
			if ((int16_t)pdat[m_CoursLine.st_locate - 1] > 0)
				pdat[m_CoursLine.st_locate - 1] -= dat;

			// 下限值
			paralimit16 *pParalimit = (paralimit16 *)pItem[m_coursItem].st_pParaLimitFun;

			if(pParalimit != NULL)//if((pParalimit != NULL)&&(pParalimit->en == 1))
			{
				if (pdat[m_CoursLine.st_locate - 1] < pParalimit->min)
				{
					pdat[m_CoursLine.st_locate - 1] = pParalimit->min;
				}
			}
			break;
		}

		case 'o':
		{
			uint16_t *pdat = (uint16_t *)pItem[m_coursItem].st_plink;
			pdat[m_CoursLine.st_locate - 1]--;
			break;
		}
		case 'O':
		{
			uint8_t *pdat = (uint8_t *)pItem[m_coursItem].st_plink;
			pdat[m_CoursLine.st_locate - 1]--;
			break;
		}
		case 'D':
		{
			uint8_t *pdat = (uint8_t *)pItem[m_coursItem].st_plink;
			uint8_t dat = 1;

			for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
			{
				dat *= 10;
			}

			pdat[m_CoursLine.st_locate - 1] -= dat;

			// 下限值
			paralimit8 *pParalimit = (paralimit8 *)pItem[m_coursItem].st_pParaLimitFun;

			if(pParalimit != NULL)//if ((pParalimit != NULL)&&(pParalimit->en == 1))
			{
				if (pdat[m_CoursLine.st_locate - 1] < pParalimit->min)
				{
					pdat[m_CoursLine.st_locate - 1] = pParalimit->min;
				}
			}

			break;
		}
		case 'F':
		{
			
			int8_t  * pdat8;
			int16_t *pdat16;
			int32_t *pdat; //= (int16_t*)pItem[m_coursItem].st_plink;
			
      if((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
			{
				 pdat8 = (int8_t *)pItem[m_coursItem].st_plink;
			}
			else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
			{
				pdat16 = (int16_t *)pItem[m_coursItem].st_plink;
			}
			else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
			{
				pdat = (int32_t *)pItem[m_coursItem].st_plink;
			}

			if (m_CoursLine.st_locate % 2 != 0)
			{ // 整数部分
				uint32_t dat = 1;

				for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
				{
					dat *= 10;
				}

				uint8_t tmp = 0;

				tmp = pItem[m_coursItem].dec;

				uint16_t times = 1;
				for (uint8_t t = 0; t < tmp; t++)
				{
					times *= 10; // 扩大小数位数的倍数
				}
				dat = dat * times;

				
        if((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
				{
					 pdat8[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					pdat16[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
			}
			else
			{ // 小数部分
				uint16_t dat = 1;

				for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
				{
					dat *= 10;
				}
				
				if((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
				{
					 pdat8[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					pdat16[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
			}
			// 下限值
			paralimit16 *pParalimit = (paralimit16 *)pItem[m_coursItem].st_pParaLimitFun;
			if(pParalimit != NULL)//if ((pParalimit != NULL)&&(pParalimit->en == 1))
			{

				
				if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
				{
					if (pdat8[(m_CoursLine.st_locate - 1) / 2] > pParalimit->max)
					{
						pdat8[(m_CoursLine.st_locate - 1) / 2] = pParalimit->max;
					}
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					if (pdat16[(m_CoursLine.st_locate - 1) / 2] < pParalimit->min)
					{
						pdat16[(m_CoursLine.st_locate - 1) / 2] = pParalimit->min;
					}
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					if (pdat[(m_CoursLine.st_locate - 1) / 2] < pParalimit->min)
					{
						pdat[(m_CoursLine.st_locate - 1) / 2] = pParalimit->min;
					}
				}
			}

			break;
		}
		case 'G':
		{
			/*
			uint16_t *pdat16;
			uint32_t *pdat;

			if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
			{
				pdat16 = (uint16_t *)pItem[m_coursItem].st_plink;
			}
			else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
			{
				pdat = (uint32_t *)pItem[m_coursItem].st_plink;
			}

			if (m_CoursLine.st_locate % 2 != 0)
			{ // 整数部分
				uint32_t dat = 1;

				for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
				{
					dat *= 10;
				}

				uint8_t tmp = 0;

				tmp = pItem[m_coursItem].dec;

				uint16_t times = 1;
				for (uint8_t t = 0; t < tmp; t++)
				{
					times *= 10; // 扩大小数位数的倍数
				}
				dat = dat * times;

				// pdat[(m_CoursLine.st_locate-1)/2]+=dat;

				if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					pdat16[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
			}
			else
			{ // 小数部分
				uint16_t dat = 1;

				for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
				{
					dat *= 10;
				}
				// pdat[(m_CoursLine.st_locate-1)/2]+=dat;
				if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					pdat16[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
			}

			// 下限值
			paralimit16 *pParalimit = (paralimit16 *)pItem[m_coursItem].st_pParaLimitFun;
	    if(pParalimit != NULL)//if ((pParalimit != NULL)&&(pParalimit->en == 1))
			{

				if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					if (pdat16[(m_CoursLine.st_locate - 1) / 2] < pParalimit->min)
					{
						pdat16[(m_CoursLine.st_locate - 1) / 2] = pParalimit->min;
					}
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					if (pdat[(m_CoursLine.st_locate - 1) / 2] < pParalimit->min)
					{
						pdat[(m_CoursLine.st_locate - 1) / 2] = pParalimit->min;
					}
				}
			}
      */
			
			uint8_t  * pdat8;
			uint16_t *pdat16;
			uint32_t *pdat; //= (int16_t*)pItem[m_coursItem].st_plink;
			
      if((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
			{
				 pdat8 = (uint8_t *)pItem[m_coursItem].st_plink;
			}
			else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
			{
				pdat16 = (uint16_t *)pItem[m_coursItem].st_plink;
			}
			else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
			{
				pdat = (uint32_t *)pItem[m_coursItem].st_plink;
			}

			if (m_CoursLine.st_locate % 2 != 0)
			{ // 整数部分
				uint32_t dat = 1;

				for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
				{
					dat *= 10;
				}

				uint8_t tmp = 0;

				tmp = pItem[m_coursItem].dec;

				uint16_t times = 1;
				for (uint8_t t = 0; t < tmp; t++)
				{
					times *= 10; // 扩大小数位数的倍数
				}
				dat = dat * times;

				
        if((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
				{
					 pdat8[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					pdat16[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
			}
			else
			{ // 小数部分
				uint16_t dat = 1;

				for (uint8_t i = 0; i < m_CoursLine.st_keyEnterCount - m_CoursLine.st_keyEnter - 1; i++)
				{
					dat *= 10;
				}
				
				if((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
				{
					 pdat8[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					pdat16[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
			}
			// 下限值
			paralimit16 *pParalimit = (paralimit16 *)pItem[m_coursItem].st_pParaLimitFun;
			if(pParalimit != NULL)//if ((pParalimit != NULL)&&(pParalimit->en == 1))
			{

				
				if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_ONE_BYTE)
				{
					if (pdat8[(m_CoursLine.st_locate - 1) / 2] > pParalimit->max)
					{
						pdat8[(m_CoursLine.st_locate - 1) / 2] = pParalimit->max;
					}
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					if (pdat16[(m_CoursLine.st_locate - 1) / 2] < pParalimit->min)
					{
						pdat16[(m_CoursLine.st_locate - 1) / 2] = pParalimit->min;
					}
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					if (pdat[(m_CoursLine.st_locate - 1) / 2] < pParalimit->min)
					{
						pdat[(m_CoursLine.st_locate - 1) / 2] = pParalimit->min;
					}
				}
			}
			break;
		}
		case 'x':
		case 'l':
		{
			uint8_t tmp;
			// tmp= pItem[m_coursItem].st_Courslocat-1;
			tmp = m_CoursLine.st_locate - 1;

			if (pItem[m_coursItem].st_pListPara[tmp] > 0)
			{
				pItem[m_coursItem].st_pListPara[tmp]--;
			}
			else
			{
				uint8_t ***pppdata;
				pppdata = (uint8_t ***)pItem[m_coursItem].st_plink; // 取得字符串列表指针，列表如 {{aa,bb,NULL},{cc,dd,NULL}}

				uint8_t **ppdata;
				ppdata = *(pppdata + tmp); // 取得字符串列表项目指针，项目如{aa,bb}

				uint8_t *pdata;

				int8_t k = -1;
				while (pdata != NULL)
				{
					k++;
					pdata = ppdata[k]; // 取得项目内容，如{aa}或{bb}
				}
				pItem[m_coursItem].st_pListPara[tmp] = k - 1;
			}

			break;
		}
		default:
			break;
		}
	}

	//*m_pkey=KEYNONE;
}

void Display::dealWithKeyEnter(void)
{

 Item *pItem = &m_pItem[m_head];
	if (m_EnterStatus == -1)
	{
		m_EnterStatus++;
	}
	else if (m_EnterStatus == 0) // 0表示参数不可改，1表示跳到下一屏，2表一组参数可改，3表示单个参数可改
	{

		if ((pItem[m_coursItem].st_ItemType & PARA_MODIDI_OPTION) == NEXT_SCREEN) // 触发跳到下一屏
		{
//			if ((pItem[m_coursItem].st_plink == &passWord) && (delayPassWord == 0))
//			{
				// 密码界面
//				Item **ppItem = &pPASSWORD;
//				passWordToChange = (Item **)pItem[m_coursItem].st_pListPara;		//输入密码后的下一屏

//				if ((m_pfun(ppItem)) != 0)
//				{
//					Item *tmpItem = *ppItem;
//					if (m_LayerCount < SCREEN_MAX_LAYER)
//					{
//						m_layer[m_LayerCount].curScreenCoursItemNum = m_coursItem; // 保存当前层的光标所在行
//						m_layer[m_LayerCount].st_LayerHead = m_head;			   // 保存当前层的首条项目的位置
//						m_LayerCount++;

//						m_layer[m_LayerCount].preScreen = m_layer[m_LayerCount - 1].curScreen; // 将保存上一屏指针地址，用以恢复
//						m_layer[m_LayerCount].curScreen = ppItem;											   // 保存本次更新屏的指针地址
//						reSet(tmpItem, SKIP_NEXT_SCREEN);															   // 切换到下一层指针
//					}
//				}
//			}
//			else
//			{ // 非密码界面

				Item **ppItem = (Item **)pItem[m_coursItem].st_pListPara;
				
				//void *tmp = (Item **)pItem[m_coursItem].st_pParaLimitFun;

				if ((m_pfun(ppItem)) != 0)
				{
					Item *tmpItem = *ppItem;
					if (m_LayerCount < SCREEN_MAX_LAYER)
					{
						m_layer[m_LayerCount].curScreenCoursItemNum = m_coursItem; // 保存当前层的光标所在行
						m_layer[m_LayerCount].st_LayerHead = m_head;			   // 保存当前层的首条项目的位置
						m_LayerCount++;

						m_layer[m_LayerCount].preScreen = m_layer[m_LayerCount - 1].curScreen; // 将保存上一屏指针地址，用以恢复
						
					//	(*ppItem)->st_pParaLimitFun = tmp;
						
						m_layer[m_LayerCount].curScreen = ppItem;											   // 保存本次更新屏的指针地址
						reSet(tmpItem, SKIP_NEXT_SCREEN);															   // 切换到下一层指针
					}
				}
//			}
		}
		else if (m_layer[m_LayerCount].curScreen == m_FirstItem) // 在首页按下Enter进入菜单界面
		{

			reSet(NULL, SKIP_PRE_SCREEN); // 切换到上一层指针
			genterflag = 0;				  // 返回时将enterflag清零
		}
		else if ((pItem[m_coursItem].st_ItemType & PARA_MODIDI_OPTION) == MODIFI_PARA) // 进入数字参数编辑状态
		{
			m_EnterStatus = 3;
		}
		else
		{
			if ((pItem[m_coursItem].st_ItemType & PARA_MODIDI_OPTION) != NONE_DO)
				m_EnterStatus++;
		}
	}
	else if (m_EnterStatus == 3) // 数字参数编辑状态
	{
		m_CoursLine.st_keyEnter++;
		if (m_CoursLine.st_Paratype == 'l')
		{

			if (m_CoursLine.st_keyEnter == m_CoursLine.st_keyEnterCount)
			{
				m_CoursLine.st_locate++;
				if (m_CoursLine.st_locate > m_CoursLine.st_locateCount)
				{
					m_EnterStatus = 0;
					genterflag = 1;
					m_CoursLine.st_locate = 1;
					// SavePara(pItem[m_coursItem].st_pListPara);//保存参数到E2PROM
				}
			}
		}
		else
		{
			if (m_CoursLine.st_keyEnter == m_CoursLine.st_keyEnterCount)
			{
				m_CoursLine.st_keyEnter = 0;

//				if (m_CoursLine.st_Paratype == 'x') // 码密数据处理
//				{
//					if (m_CoursLine.st_locate > 0)
//					{
//						password[m_CoursLine.st_locate - 1] = passwordshow[m_CoursLine.st_locate - 1];
//						passwordshow[m_CoursLine.st_locate - 1] = 11; // 将显示值改为"*"
//					}
//				}
				
				   if (m_CoursLine.st_Paratype == 'x')
						{
								if (m_CoursLine.st_locate > 0)
								{
										uint8_t *pBuf = (uint8_t *)pItem[m_coursItem].st_pListPara;
										password[m_CoursLine.st_locate - 1] = pBuf[m_CoursLine.st_locate - 1];
										pBuf[m_CoursLine.st_locate - 1] = 11;   // 独立缓冲区变 *
								}
						}

				m_CoursLine.st_locate++;
				if (m_CoursLine.st_locate > m_CoursLine.st_locateCount)
				{
					m_CoursLine.st_locate = 1;
					
					
					///////参数确定，将缓存数据写具体位置///////////////////////
					if (pItem[m_coursItem].st_pListPara != NULL)
					{
						if ((m_CoursLine.st_Paratype == 'D') || (m_CoursLine.st_Paratype == 'O')) // 处于理单字节数据
						{
							uint8_t *plinkPara = (uint8_t *)pItem[m_coursItem].st_plink;
							uint8_t *pParalistPara = (uint8_t *)pItem[m_coursItem].st_pListPara;

							for (uint8_t i = 0; i < m_CoursLine.st_locateCount; i++)
								pParalistPara[i] = plinkPara[i];
						}
						else if (m_CoursLine.st_Paratype == 'd') // 处理双字节数据
						{
							uint16_t *plinkPara = (uint16_t *)pItem[m_coursItem].st_plink;
							uint16_t *pParalistPara = (uint16_t *)pItem[m_coursItem].st_pListPara;

							for (uint8_t i = 0; i < m_CoursLine.st_locateCount; i++)
								pParalistPara[i] = plinkPara[i];
						}
						else if ( // 处理双字节数据
							((m_CoursLine.st_Paratype == 'F') && ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)) ||
							((m_CoursLine.st_Paratype == 'G') && ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)))
						{
							uint16_t *plinkPara = (uint16_t *)pItem[m_coursItem].st_plink;
							uint16_t *pParalistPara = (uint16_t *)pItem[m_coursItem].st_pListPara;

							for (uint8_t i = 0; i < m_CoursLine.st_locateCount / 2; i++) // 浮点数要看成单个数据处理
								pParalistPara[i] = plinkPara[i];
						}
						else if ( // 处理四字节数据
							(m_CoursLine.st_Paratype == 'f') ||
							((m_CoursLine.st_Paratype == 'F') && ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)) ||
							((m_CoursLine.st_Paratype == 'G') && ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE))

						)
						{
							uint32_t *plinkPara = (uint32_t *)pItem[m_coursItem].st_plink;
							uint32_t *pParalistPara = (uint32_t *)pItem[m_coursItem].st_pListPara;

							for (uint8_t i = 0; i < m_CoursLine.st_locateCount / 2; i++) // 浮点数要看成单个数据处理
								pParalistPara[i] = plinkPara[i];
						}

						// SavePara(pItem[m_coursItem].st_pListPara);//保存参数到E2PROM
					}

					genterflag = 1;
					m_EnterStatus = 0;
				}
			}
		}
	}
	//*m_pkey=KEYNONE;
}

void Display::dealWithKeyEsc(void)
{
	// gscreensleep=180;
//	 if(key_staus[3] == 0) return;
//	    key_staus[3] = 0;
	Item *pItem = &m_pItem[m_head];
	if (m_EnterStatus == 0)
	{
		// 首页按下Esc
		if (m_layer[m_LayerCount].curScreen == m_FirstItem)
		{
		//	ctrl_bee &= 0xFD; // 蜂鸣器静音
		}
		else
		{
			m_EnterStatus--;
		}
		
		

		if( (pEscCmdQueue !=NULL) && (pEscQueueData !=NULL )){ //退出时发送消息
		 xQueueSend(*pEscCmdQueue, pEscQueueData, 0);
		 pEscCmdQueue = NULL;
		 pEscQueueData = NULL;	
		}
		
		
	}
	else if (m_EnterStatus == 3)
	{

		m_CoursLine.st_keyEnter--;
		if (m_CoursLine.st_keyEnter > 0x0E)
		{
      m_CoursLine.st_TurnBackTrigger = 1;//设置触发标志，等特屏幕刷新 st_keyEnter 的值 
			
			if (m_CoursLine.st_locate >= 1)
			{
				m_CoursLine.st_locate--;
				if (m_CoursLine.st_locate == 0)
				{
					m_EnterStatus = 0;
					m_CoursLine.st_keyEnter = 0;
					m_CoursLine.st_TurnBackTrigger = 0;
					m_CoursLine.st_locate = 1;
				}
			}
		}
	}

	if ((m_EnterStatus == -1) && (m_LayerCount > 0))
	{

		reSet(NULL, SKIP_PRE_SCREEN); // 切换到上一层指针
		genterflag = 0;				  // 返回时将enterflag清零
	}

	if ((m_EnterStatus == -1) && (m_LayerCount == 0)) // 在菜单界面按退出时的情况
	{
		// 进入到菜单界面

		m_layer[m_LayerCount].curScreenCoursItemNum = m_coursItem; // 保存当前层的光标所在行
		m_layer[m_LayerCount].st_LayerHead = m_head;			   // 保存当前层的首条项目的位置
		m_LayerCount++;
		m_layer[m_LayerCount].curScreen = m_FirstItem;
		;
		genterflag = 0; // 返回时将enterflag清零

		if ((m_pfun(m_FirstItem)) != 0)
		{

			Item *tmpItem = *m_FirstItem;
			reSet(tmpItem, SKIP_NEXT_SCREEN); // 进入到菜单界面
		}
	}
	//*m_pkey=KEYNONE;
}





void Display::HMI(void)
{
	Item *pItem = &display.m_pItem[display.m_head];
	// Display *pScreenMessage=this;
	uint8_t ItemlienCtr = 0, coursMode;

	// 清屏
	oled.screenClear();

	////////////////////////按键处理/////////////////////////////////////////////

	// DealWithKey(pItem);

	//////////////////光标闪烁控制//////////////////////////////
	{
		static uint32_t flash_tick = 0;
		if (m_EnterStatus == 3)
		{
			// 基于系统tick分频：约每250ms翻转一次，降低闪烁速度（亮/灭各250ms）
			uint32_t now = xTaskGetTickCount();
			if (now - flash_tick >= 250)
			{
				flash_tick = now;
				m_flash ^= 0x01;
			}
		}
		else
		{
			m_flash = 1;
			flash_tick = xTaskGetTickCount();
		}
	}

	if (m_SreenChange == 1)
	{
		pItem = &m_pItem[m_head];
		m_SreenChange = 0;
	}

	Item *disp_pItem = pItem;
	for (uint8_t i = 0; i < WINDOW_MAX_ITEM; i++)
	{
		if (disp_pItem->st_pContext == NULL)
			break;
		////////////////光标显示模式///////////////////////////////////////////

		if (m_coursItem == i)
		{
			if (m_EnterStatus == -1)
			{

				coursMode = 0;
			}
			if (m_EnterStatus == 0)
			{
				oled.rectangularFilling(0, ItemlienCtr, 127, ItemlienCtr + 12, 1); // 整行取反
				coursMode = 1;
			}
			if (m_EnterStatus == 1)
			{
				coursMode = 2;
			}
			if ((m_EnterStatus == 2) || (m_EnterStatus == 3))
			{
				if ((m_CoursLine.st_Paratype == 'l') || (m_CoursLine.st_Paratype == 'x') || (m_CoursLine.st_Paratype == 'O') || (m_CoursLine.st_Paratype == 'o'))
				{
					coursMode = 2;
				}
				else
				{
					coursMode = 3;
				}
			}
		}
		else
		{
			coursMode = 0;
		}
		////////////////更新显示内容///////////////////////////////////////////

		Print(0, ItemlienCtr, coursMode, m_flash, disp_pItem, &m_CoursLine);

		if (m_CoursLine.st_keyEnterCount == m_CoursLine.st_keyEnter) // 参数位数不能等于参数位位置号（由于数据位减操作导致他们相等）
		{
			if (m_CoursLine.st_keyEnterCount > 0)
				m_CoursLine.st_keyEnter--;
		}

		ItemlienCtr = ItemlienCtr + 16;
		disp_pItem++;
	}

	// return pScreenMessage;
}

void Display::AllocateDataSpace()
{
	pdisPlayItem = (Item *)pvPortMalloc(sizeof(Item) * (SCREEN_MAX_ITEM));
	pdisDisPlayData = (uint8_t *)pvPortMalloc(sizeof(uint8_t) * (SCREEN_MAX_DATA));
}






