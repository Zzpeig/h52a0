#include "display.h"


extern Item **passWordToChange;
extern uint8_t password[4] ;
extern uint8_t passwordshow[4];
extern uint16_t passWord;
extern uint8_t delayPassWord;
extern Item *pPASSWORD;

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
	m_CoursLine.st_EnterFlag = 0;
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

/*************************************************
名称：OLED_ShowChar
功能描述: 在显示缓存指定的坐标上显示一个字符,调用
OLED_Refresh_Gram后，在屏幕上显示一个字符
输入:  x:0~127,y:0~63,t:1 正常显示0,反白显示,
size:选择字体 16/12
返回:无
*************************************************/

void Display::show_char(uint8_t x, uint8_t y, uint8_t chr, uint8_t size, uint8_t mode)
{

	uint8_t temp, t, t1, x0 = x;
	uint8_t y0 = y;
	chr = chr - 0x20;
	if (chr > 94)
		return; // 0~94共95个字模
	//////////////////////字模上半部分 宽6点，高8点/////////////////////////////
	for (t = 0; t < 6; t++)
	{
		y = y0; // 纵坐标复位

		// temp=*((uint8_t *)ASC2_1206+9*chr+t);
		temp = *(uint8_t *)(&font6x12table[chr * 9] + t);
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

		// temp=*((uint8_t *)ASC2_1206+9*chr+t);
		temp = *(uint8_t *)(&font6x12table[chr * 9] + t);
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
				x++;		// 模坐档加1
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
void Display::show_font(uint8_t x, uint8_t y, const uint8_t *font_data, uint8_t mode)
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
const uint8_t *Display::get_font_code(uint16_t code, CodeType code_type)
{

	uint16_t *strHz;

	if (code_type == CHAR_TYPE)
	{
		// 字符类型
		uint16_t ascii_offset = code - 0x20;
		return &font6x12table[ascii_offset * 9];
	}
	else if (code_type == FONT_TYPE)
	{
		// 汉字类型
		strHz = (uint16_t *)fontText;

		for (uint8_t i = 0; i < FONT_LEN; i++)
		{
			uint16_t tmp = strHz[i] >> 8 | strHz[i] << 8;
			if (code == tmp)
			{
				return &font12table[i * 18];
			}
		}
	}

	return NULL;
}

/**
 *@brief		判断当前字符为字母还是汉字
 *@param
 *@return		1 字符 2 汉字
 */
CodeType Display::judgeCharOrFont(uint16_t code)
{
	uint8_t code_type_h = code >> 8;
	uint8_t code_type_l = (uint8_t)code;

	return (code_type_h == 0 && code_type_l < 0x7E) ? CHAR_TYPE : FONT_TYPE;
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
	pItem->dec = 0;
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
uint8_t Display::printD(uint8_t *px, uint8_t *py, uint8_t *pi, void *pPara, uint8_t mode, uint8_t enterkey, uint8_t flash, uint8_t minbit)
{
	uint32_t tdata;

	Item rItem;

	uint8_t bitCount = 1, j, x = *px, y = *py, i = *pi;
	tdata = *(uint16_t *)pPara;

	if (minbit == 0x0d) // minbit等于0x0d时输入为单字节数据
	{
		// uint8_t tmpd
		tdata = *(uint8_t *)pPara;
	}
	else if (minbit == 0x0E)
	{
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
	print(x, y, mode, flash, &rItem, NULL); // 注这为递归调用

	x += 6 * bitCount;

	//////////////////////更新坐标///////////////////////////////////////////////////////
	*px = x;
	*py = y;
	*pi = i;

	return bitCount;
}

/**
 *@brief		显示字符或汉字
 *@param
 *@return
*/
uint8_t Display::print(uint8_t x, uint8_t y, uint8_t mode, uint8_t flash, Item *pItem, CoursCtrl *pCoursline)
{

#define MAX_CHAR_POSX 122
#define MAX_CHAR_POSY 58
	// int16_t id;

	uint8_t qh, bitCount, ParaCount = 0, paraCount = 0, isfloat = 0, Mode = 0, *p = (uint8_t *)pItem->st_pContext, isx = 0;

	void *pPara = pItem->st_plink;
	uint8_t i = 0, ParaCount2 = 0;

	while (*p != '\0')
	{
		CodeType type = judgeCharOrFont(*p);

		qh = *p;
		if (qh >= 160)		//判断为汉字直接显示
		{

			// id=GetCNFontId(p);
			// id=m_poled->GetCNFontId2(p);	//找到字体对应的ID
			uint16_t code = ((uint16_t)(*p) << 8) | (*(p + 1));
			const uint8_t *id = get_font_code(code, FONT_TYPE);
			if (x > MAX_CHAR_POSX)
			{
				x = 0;
				y += 16;
			}
			if (y > MAX_CHAR_POSY)
			{
				y = x = 0;
				oled.clear();
			}

			//////////////////////设置光标及显示模式///////////////////////////////////////

			if (mode == COURSMODE_5)
			{
				if (i == pItem->st_ItemType * 2)
				{
					Mode = 1 & flash;
				}
				else
				{
					Mode = COURSMODE_0;
				}
			}
			else if (mode == COURSMODE_4)
			{
				Mode = 1 & flash;
			}
			else if (mode == COURSMODE_3)
			{
				Mode = 0;
			}
			else if (mode == COURSMODE_2)
			{
				Mode = COURSMODE_0;
			}
			else
			{
				Mode = mode;
			}

			// OLED_ShowFont_12x12(x,y,id,Mode);
			show_font(x, y, id, Mode);
			x += 12;

			p++;
			p++;
			i++;
			i++;
		}
		if (qh < 160)
		{

			if (x > MAX_CHAR_POSX)
			{
				x = 0;
				y += 16;

				if (y > MAX_CHAR_POSY)
				{
					y = x = 0;
					// OLED_Clear();
					oled.clear();
				}
			}

			if ((qh == '%') || (qh == '$'))
			{
				ParaCount++;
				if (qh == '%')
				{
					ParaCount2++;
				}
				i++;
				switch (*(p + 1))		//标识符后一个字符
				{
				case 'z':
					isx |= 0x02;
				case 'o':
					isx |= 0x01;
				case 'd':
				{
					//////////////////////设置光标及显示模式///////////////////////////////////////

					if (pCoursline != NULL)
					{
						if (mode == COURSMODE_2)
						{
							if (ParaCount == pCoursline->st_locate)
							{
								Mode = COURSMODE_4;
							}
							else
							{
								Mode = COURSMODE_0;
							}
						}
						else if (mode == COURSMODE_3)
						{
							if (ParaCount == pCoursline->st_locate)
							{
								Mode = COURSMODE_5;
							}
							else
							{
								Mode = COURSMODE_0;
							}
						}
						else
						{
							Mode = mode;
						}

						paraCount = printD(&x, &y, &i, pPara, Mode, pCoursline->st_keyEnter, flash, 0);

						uint16_t *ptemp;
						ptemp = (uint16_t *)pPara;
						ptemp++;
						pPara = ptemp;

						p++;
						p++;

						if ((ParaCount == pCoursline->st_locate) && (m_coursItem * 16 == y))
						{

							pCoursline->st_keyEnterCount = paraCount;

							if ((isx & 0x02) == 0x02)
							{
								pCoursline->st_Paratype = 'z';
								isx = 0;
							}
							else if ((isx & 0x01) == 0x01)
							{
								pCoursline->st_Paratype = 'o';
								pCoursline->st_keyEnterCount = 1;
								isx = 0;
							}
							else if (isx == 0)
							{
								pCoursline->st_Paratype = 'd';
								isx = 0;
							}
						}

						continue;
					}
					break;
				}
				case 'O':
					isx |= 0x02;
				case 'Z':
					isx |= 0x01;
				case 'D':
				{
					//////////////////////设置光标及显示模式///////////////////////////////////////

					if (pCoursline != NULL)
					{
						if (mode == COURSMODE_2)
						{
							if (ParaCount == pCoursline->st_locate)
							{
								Mode = COURSMODE_4;
							}
							else
							{
								Mode = COURSMODE_0;
							}
						}
						else if (mode == COURSMODE_3)
						{
							if (ParaCount == pCoursline->st_locate)
							{
								Mode = COURSMODE_5;
							}
							else
							{
								Mode = COURSMODE_0;
							}
						}
						else
						{
							Mode = mode;
						}

						paraCount = printD(&x, &y, &i, pPara, Mode, pCoursline->st_keyEnter, flash, 0x0d);

						// ((uint8_t *) pPara)++;
						uint8_t *ptemp;
						ptemp = (uint8_t *)pPara;
						ptemp++;
						pPara = ptemp;

						p++;
						p++;

						if ((ParaCount == pCoursline->st_locate) && (m_coursItem * 16 == y))
						{

							pCoursline->st_keyEnterCount = paraCount;

							if ((isx & 0x02) == 2)
							{
								pCoursline->st_Paratype = 'O';
								pCoursline->st_keyEnterCount = 1;
								isx = 0;
							}
							else if ((isx & 0x01) == 1)
							{
								pCoursline->st_Paratype = 'Z';
								isx = 0;
							}
							else if (isx == 0)
							{
								pCoursline->st_Paratype = 'D';
								isx = 0;
							}
						}

						continue;
					}
					break;
				}
				case 'f':
				{
					if (pCoursline != NULL)
					{
						float tfdata;
						//	uint8_t negativeflag=0;//负数标志位
						uint16_t tdata;
						if (isfloat == 0)
						{
							tfdata = *(float *)pPara;

							if (tfdata < 0)
							{
								tfdata *= -1; // 变为正数
								// negativeflag=1;
								// OLED_ShowChar(x,y,'-',12,Mode);//画负号
								show_char(x, y, '-', 12, Mode); // 画负号
								x += 6;
								i++;
							}
							tdata = (uint16_t)tfdata;

							if (mode == COURSMODE_2)
							{
								if (ParaCount == pCoursline->st_locate)
								{
									Mode = COURSMODE_4;
								}
								else
								{
									Mode = COURSMODE_0;
								}
							}
							else if (mode == COURSMODE_3)
							{
								if (ParaCount == pCoursline->st_locate)
								{
									Mode = COURSMODE_5;
								}
								else
								{
									Mode = COURSMODE_0;
								}
							}
							else
							{
								Mode = mode;
							}

							paraCount = printD(&x, &y, &i, &tdata, Mode, pCoursline->st_keyEnter, flash, 0);

							if ((ParaCount == pCoursline->st_locate) && (m_coursItem * 16 == y))
							{

								pCoursline->st_keyEnterCount = paraCount;

								pCoursline->st_Paratype = 'f';
							}

							if (*(p + 2) == '.')
							{
								isfloat = 1;
								continue;
							}
						}
						else // 设置小数部分
						{
							tfdata = *(float *)pPara;
							if (tfdata < 0)
							{
								tfdata *= -1;
							}
							// tfdata=*(float *)pPara-tdata;//取出小数部?
							tfdata = tfdata - tdata;
							if (mode == COURSMODE_2 || mode == COURSMODE_3)
							{
								Mode = COURSMODE_0;
							}
							else
							{
								Mode = mode;
							}

							//	OLED_ShowChar(x,y,'.',12,Mode);//画小数点
							show_char(x, y, '.', 12, Mode); // 画小数点

							x += 6;
							i++;
							bitCount = *(p + 3) - 0x30;
							if (bitCount > 4)
								bitCount = 4;
							for (uint8_t j = 0; j < bitCount; j++)
							{
								tfdata = tfdata * 10; // 计算小数部分显示的数位
							}
							tdata = (uint16_t)tfdata;

							if (mode == COURSMODE_2)
							{
								if (ParaCount == pCoursline->st_locate)
								{
									Mode = COURSMODE_4;
								}
								else
								{
									Mode = COURSMODE_0;
								}
							}
							else if (mode == COURSMODE_3)
							{
								if (ParaCount == pCoursline->st_locate)
								{
									Mode = COURSMODE_5;
								}
								else
								{
									Mode = COURSMODE_0;
								}
							}
							else
							{
								Mode = mode;
							}

							paraCount = printD(&x, &y, &i, &tdata, Mode, pCoursline->st_keyEnter, flash, bitCount);
							p++;
							p++;

							if ((ParaCount == pCoursline->st_locate) && (m_coursItem * 16 == y))
							{

								pCoursline->st_keyEnterCount = paraCount;

								pCoursline->st_Paratype = 'f';
							}
							isfloat = 0;
						}

						float *ptemp;

						//((float *)pPara)++;
						ptemp = ((float *)pPara);
						ptemp++;
						pPara = ptemp;
						p++;
						p++;

						continue;
					}
					break;
				}
				case 'F':
				{
					if (pCoursline != NULL)
					{

						// uint16_t tdata;

						int32_t int32_tdata;

						uint16_t multiple = 1;

						bitCount = *(p + 3) - 0x30; // 获取小数位数
						for (int t = 0; t < bitCount; t++)
						{
							multiple *= 10;
						}
						if (isfloat == 0)
						{
							if ((pItem->st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
							{
								int32_tdata = *((int16_t *)pPara);
							}
							else if ((pItem->st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
							{
								int32_tdata = *((int32_t *)pPara);
							}

							if (int32_tdata < 0)
							{
								int32_tdata *= -1; // 变为正数
								//	OLED_ShowChar(x,y,'-',12,Mode);//画负号
								show_char(x, y, '-', 12, Mode); // 画负号
								x += 6;
								i++;
							}

							int32_tdata = int32_tdata / multiple;
							if (mode == COURSMODE_2)
							{
								if (ParaCount == pCoursline->st_locate)
								{
									Mode = COURSMODE_4;
								}
								else
								{
									Mode = COURSMODE_0;
								}
							}
							else if (mode == COURSMODE_3)
							{
								if (ParaCount == pCoursline->st_locate)
								{
									Mode = COURSMODE_5;
								}
								else
								{
									Mode = COURSMODE_0;
								}
							}
							else
							{
								Mode = mode;
							}

							paraCount = printD(&x, &y, &i, &int32_tdata, Mode, pCoursline->st_keyEnter, flash, 0x0E);

							if ((ParaCount == pCoursline->st_locate) && (m_coursItem * 16 == y))
							{

								pCoursline->st_keyEnterCount = paraCount;

								pCoursline->st_Paratype = 'F';
							}

							if (*(p + 2) == '.')
							{
								isfloat = 1;
								continue;
							}
						}
						else // 设置小数部分
						{
							if ((pItem->st_ItemType & 0x80) != 0x80)
							{

								pItem->dec = *(p + 3) - 0x30;
							}

							if ((pItem->st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
							{
								int32_tdata = *((int16_t *)pPara);
							}
							else if ((pItem->st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
							{
								int32_tdata = *((int32_t *)pPara);
							}

							if (int32_tdata < 0)
							{
								int32_tdata *= -1;
							}

							if (mode == COURSMODE_2 || mode == COURSMODE_3)
							{
								Mode = COURSMODE_0;
							}
							else
							{
								Mode = mode;
							}

							// OLED_ShowChar(x,y,'.',12,Mode);//画小数点
							show_char(x, y, '.', 12, Mode); // 画小数点

							x += 6;
							i++;

							bitCount = *(p + 3) - 0x30;

							int32_tdata = int32_tdata % multiple; // 取出小数部

							if (mode == COURSMODE_2)
							{
								if (ParaCount == pCoursline->st_locate)
								{
									Mode = COURSMODE_4;
								}
								else
								{
									Mode = COURSMODE_0;
								}
							}
							else if (mode == COURSMODE_3)
							{
								if (ParaCount == pCoursline->st_locate)
								{
									Mode = COURSMODE_5;
								}
								else
								{
									Mode = COURSMODE_0;
								}
							}
							else
							{
								Mode = mode;
							}

							paraCount = printD(&x, &y, &i, &int32_tdata, Mode, pCoursline->st_keyEnter, flash, bitCount);
							p++;
							p++;

							if ((ParaCount == pCoursline->st_locate) && (m_coursItem * 16 == y))
							{

								pCoursline->st_keyEnterCount = paraCount;

								pCoursline->st_Paratype = 'F';
							}
							isfloat = 0;
						}

						if ((pItem->st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
						{

							int16_t *ptemp = (int16_t *)pPara;
							ptemp++;
							pPara = ptemp;
						}
						else if ((pItem->st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
						{
							int32_t *ptemp = (int32_t *)pPara;
							ptemp++;
							pPara = ptemp;
						}

						p++;
						p++;

						continue;
					}
					break;
				}

				case 'G':
				{

					if (pCoursline != NULL)
					{

						uint32_t uint32_tdata;

						uint16_t multiple = 1;

						bitCount = *(p + 3) - 0x30; // 获取小数位数
						for (int t = 0; t < bitCount; t++)
						{
							multiple *= 10;
						}
						if (isfloat == 0)
						{
							if ((pItem->st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
							{
								uint32_tdata = *((uint16_t *)pPara);
							}
							else if ((pItem->st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
							{
								uint32_tdata = *((uint32_t *)pPara);
							}

							uint32_tdata = uint32_tdata / multiple;
							if (mode == COURSMODE_2)
							{
								if (ParaCount == pCoursline->st_locate)
								{
									Mode = COURSMODE_4;
								}
								else
								{
									Mode = COURSMODE_0;
								}
							}
							else if (mode == COURSMODE_3)
							{
								if (ParaCount == pCoursline->st_locate)
								{
									Mode = COURSMODE_5;
								}
								else
								{
									Mode = COURSMODE_0;
								}
							}
							else
							{
								Mode = mode;
							}

							paraCount = printD(&x, &y, &i, &uint32_tdata, Mode, pCoursline->st_keyEnter, flash, 0x0E);

							if ((ParaCount == pCoursline->st_locate) && (m_coursItem * 16 == y))
							{

								pCoursline->st_keyEnterCount = paraCount;

								pCoursline->st_Paratype = 'F';
							}

							if (*(p + 2) == '.')
							{
								isfloat = 1;
								continue;
							}
						}
						else // 设置小数部分
						{
							if ((pItem->st_ItemType & 0x80) != 0x80)
							{

								pItem->dec = *(p + 3) - 0x30;
							}

							if ((pItem->st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
							{
								uint32_tdata = *((uint16_t *)pPara);
							}
							else if ((pItem->st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
							{
								uint32_tdata = *((uint32_t *)pPara);
							}

							if (mode == COURSMODE_2 || mode == COURSMODE_3)
							{
								Mode = COURSMODE_0;
							}
							else
							{
								Mode = mode;
							}

							// OLED_ShowChar(x,y,'.',12,Mode);//画小数点
							show_char(x, y, '.', 12, Mode); // 画小数点

							x += 6;
							i++;

							bitCount = *(p + 3) - 0x30;

							uint32_tdata = uint32_tdata % multiple; // 取出小数部

							if (mode == COURSMODE_2)
							{
								if (ParaCount == pCoursline->st_locate)
								{
									Mode = COURSMODE_4;
								}
								else
								{
									Mode = COURSMODE_0;
								}
							}
							else if (mode == COURSMODE_3)
							{
								if (ParaCount == pCoursline->st_locate)
								{
									Mode = COURSMODE_5;
								}
								else
								{
									Mode = COURSMODE_0;
								}
							}
							else
							{
								Mode = mode;
							}

							paraCount = printD(&x, &y, &i, &uint32_tdata, Mode, pCoursline->st_keyEnter, flash, bitCount);
							p++;
							p++;

							if ((ParaCount == pCoursline->st_locate) && (m_coursItem * 16 == y))
							{

								pCoursline->st_keyEnterCount = paraCount;

								pCoursline->st_Paratype = 'G';
							}
							isfloat = 0;
						}

						if ((pItem->st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
						{

							uint16_t *ptemp = (uint16_t *)pPara;
							ptemp++;
							pPara = ptemp;
						}
						else if ((pItem->st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
						{
							uint32_t *ptemp = (uint32_t *)pPara;
							ptemp++;
							pPara = ptemp;
						}

						p++;
						p++;

						continue;
					}
					break;
				}

				case 'x':
					isx = 1;

				case 'l':
				{
					if (pCoursline != NULL)
					{
						uint8_t *pdata, **ppdata, ***pppdata;
						pppdata = (uint8_t ***)pPara;
						ppdata = *pppdata;
						uint8_t **tmpp = *pppdata;

						uint8_t listLength = 0;
						//////////////////////计算选项数目////////////////////////////////////////
						while (*(tmpp++) != NULL)
						{
							listLength++;
						}
						////////////////////////////////////////////////////////////
						if (pItem->st_pListPara[ParaCount - 1] < listLength)	// 参数值少于选项数n才有效
							pdata = ppdata[pItem->st_pListPara[ParaCount - 1]]; // pItem->st_pListPara[ParaCount-1]取值为0~n-1
						else
						{
							pItem->st_pListPara[ParaCount - 1] = 0; // 将参数值更改为选项0
							pdata = ppdata[0];						// 若参数无效则选择选项0
						}
						bitCount = strlen((const char *)pdata);

						if (mode == COURSMODE_2)
						{
							if (ParaCount == pCoursline->st_locate)
							{
								Mode = COURSMODE_4;
							}
							else
							{
								Mode = COURSMODE_0;
							}
						}
						else if (mode == COURSMODE_3)
						{
							if (ParaCount == pCoursline->st_locate)
							{
								Mode = COURSMODE_5;
							}
							else
							{
								Mode = COURSMODE_0;
							}
						}
						else
						{
							Mode = mode;
						}
						Item rItem;

						rItem.st_pContext = (uint32_t)pdata;
						rItem.st_ItemType = pCoursline->st_keyEnter;
						print(x, y, Mode, flash, &rItem, NULL);

						x += 6 * bitCount;
						i += bitCount;
						pppdata++;
						pPara = pppdata;
						p++;
						p++;

						paraCount = bitCount;

						if ((ParaCount == pCoursline->st_locate) && (m_coursItem * 16 == y))
						{

							pCoursline->st_keyEnterCount = 1;
							if (isx == 0)
							{
								pCoursline->st_Paratype = 'l';
							}
							else
							{
								pCoursline->st_Paratype = 'x';
								isx = 0;
							}
						}

						continue;
					}
					break;
				}

				case '%':
					p++;
					break;
				default:
					i--;
					ParaCount--;
					ParaCount2--;
					break;
				}
			}

			if (mode == COURSMODE_5)
			{
				if (i == pItem->st_ItemType)
				{
					Mode = 1 & flash;
				}
				else
				{
					Mode = COURSMODE_0;
				}
			}
			else if (mode == COURSMODE_4)
			{
				Mode = 1 & flash;
			}
			else if (mode == COURSMODE_3)
			{
				Mode = COURSMODE_0;
			}
			else if (mode == COURSMODE_2)
			{
				Mode = COURSMODE_0;
			}
			else
			{
				Mode = mode;
			}

			show_char(x, y, *p, 12, Mode);

			x += 6;
			p++;
			i++;
		}
	}
	if ((pCoursline != NULL) && (m_coursItem * 16 == y)) // 为光标所在的行
	{
		pCoursline->st_locateCount = ParaCount2; // 统计设置参数数量;
	}

	return 0;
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

			if (pParalimit != NULL)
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

			if (pParalimit != NULL)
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
			int16_t *int16_tpdat;
			int32_t *pdat;

			if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
			{
				int16_tpdat = (int16_t *)pItem[m_coursItem].st_plink;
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

				if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					int16_tpdat[(m_CoursLine.st_locate - 1) / 2] += dat;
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
					int16_tpdat[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
			}

			// 上限值
			paralimit16 *pParalimit = (paralimit16 *)pItem[m_coursItem].st_pParaLimitFun;

			if (pParalimit != NULL)
			{

				if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					if (int16_tpdat[(m_CoursLine.st_locate - 1) / 2] > pParalimit->max)
					{
						int16_tpdat[(m_CoursLine.st_locate - 1) / 2] = pParalimit->max;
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
			uint16_t *uint16_tpdat;
			uint32_t *pdat;

			if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
			{
				uint16_tpdat = (uint16_t *)pItem[m_coursItem].st_plink;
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
					uint16_tpdat[(m_CoursLine.st_locate - 1) / 2] += dat;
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
					uint16_tpdat[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] += dat;
				}
			}

			paralimit16 *pParalimit = (paralimit16 *)pItem[m_coursItem].st_pParaLimitFun;
			// 上限值
			if (pParalimit != NULL)
			{

				if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					if (uint16_tpdat[(m_CoursLine.st_locate - 1) / 2] > pParalimit->max)
					{
						uint16_tpdat[(m_CoursLine.st_locate - 1) / 2] = pParalimit->max;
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

			if (pParalimit != NULL)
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

			if (pParalimit != NULL)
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
			int16_t *int16_tpdat;
			int32_t *pdat; //= (int16_t*)pItem[m_coursItem].st_plink;

			if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
			{
				int16_tpdat = (int16_t *)pItem[m_coursItem].st_plink;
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

				// pdat[(m_CoursLine.st_locate-1)/2]+=dat;

				if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					int16_tpdat[(m_CoursLine.st_locate - 1) / 2] -= dat;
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
					int16_tpdat[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
			}
			// 下限值
			paralimit16 *pParalimit = (paralimit16 *)pItem[m_coursItem].st_pParaLimitFun;
			if (pParalimit != NULL)
			{

				if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					if (int16_tpdat[(m_CoursLine.st_locate - 1) / 2] < pParalimit->min)
					{
						int16_tpdat[(m_CoursLine.st_locate - 1) / 2] = pParalimit->min;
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
			uint16_t *uint16_tpdat;
			uint32_t *pdat; //= (int16_t*)pItem[m_coursItem].st_plink;

			if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
			{
				uint16_tpdat = (uint16_t *)pItem[m_coursItem].st_plink;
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
					uint16_tpdat[(m_CoursLine.st_locate - 1) / 2] -= dat;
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
					uint16_tpdat[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
				else if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_FOUR_BYTE)
				{
					pdat[(m_CoursLine.st_locate - 1) / 2] -= dat;
				}
			}

			// 下限值
			paralimit16 *pParalimit = (paralimit16 *)pItem[m_coursItem].st_pParaLimitFun;
			if (pParalimit != NULL)
			{

				if ((pItem[m_coursItem].st_ItemType & SCREEN_FOUR_BYTE) == SCREEN_TWO_BYTE)
				{
					if (uint16_tpdat[(m_CoursLine.st_locate - 1) / 2] < pParalimit->min)
					{
						uint16_tpdat[(m_CoursLine.st_locate - 1) / 2] = pParalimit->min;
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
	// gscreensleep=180;
//	 if(key_staus[2] == 0) return;
//	   key_staus[2] = 0;
 Item *pItem = &m_pItem[m_head];
	if (m_EnterStatus == -1)
	{
		m_EnterStatus++;
	}
	else if (m_EnterStatus == 0) // 0表示参数不可改，1表示跳到下一屏，2表一组参数可改，3表示单个参数可改
	{

		if ((pItem[m_coursItem].st_ItemType & PARA_MODIDI_OPTION) == NEXT_SCREEN) // 触发跳到下一屏
		{
			if ((pItem[m_coursItem].st_plink == &passWord) && (delayPassWord == 0))
			{
				// 密码界面
				Item **ppItem = &pPASSWORD;
				passWordToChange = (Item **)pItem[m_coursItem].st_pListPara;		//输入密码后的下一屏

				if ((m_pfun(ppItem)) != 0)
				{
					Item *tmpItem = *ppItem;
					if (m_LayerCount < SCREEN_MAX_LAYER)
					{
						m_layer[m_LayerCount].curScreenCoursItemNum = m_coursItem; // 保存当前层的光标所在行
						m_layer[m_LayerCount].st_LayerHead = m_head;			   // 保存当前层的首条项目的位置
						m_LayerCount++;

						m_layer[m_LayerCount].preScreen = m_layer[m_LayerCount - 1].curScreen; // 将保存上一屏指针地址，用以恢复
						m_layer[m_LayerCount].curScreen = ppItem;											   // 保存本次更新屏的指针地址
						reSet(tmpItem, SKIP_NEXT_SCREEN);															   // 切换到下一层指针
					}
				}
			}
			else
			{ // 非密码界面

				Item **ppItem = (Item **)pItem[m_coursItem].st_pListPara;

				if ((m_pfun(ppItem)) != 0)
				{
					Item *tmpItem = *ppItem;
					if (m_LayerCount < SCREEN_MAX_LAYER)
					{
						m_layer[m_LayerCount].curScreenCoursItemNum = m_coursItem; // 保存当前层的光标所在行
						m_layer[m_LayerCount].st_LayerHead = m_head;			   // 保存当前层的首条项目的位置
						m_LayerCount++;

						m_layer[m_LayerCount].preScreen = m_layer[m_LayerCount - 1].curScreen; // 将保存上一屏指针地址，用以恢复
						m_layer[m_LayerCount].curScreen = ppItem;											   // 保存本次更新屏的指针地址
						reSet(tmpItem, SKIP_NEXT_SCREEN);															   // 切换到下一层指针
					}
				}
			}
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

				if (m_CoursLine.st_Paratype == 'x') // 码密数据处理
				{
					if (m_CoursLine.st_locate > 0)
					{
						password[m_CoursLine.st_locate - 1] = passwordshow[m_CoursLine.st_locate - 1];
						passwordshow[m_CoursLine.st_locate - 1] = 11; // 将显示值改为"*"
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

			m_CoursLine.st_keyEnter = 0;
			if (m_CoursLine.st_locate >= 1)
			{
				m_CoursLine.st_locate--;
				if (m_CoursLine.st_locate == 0)
				{
					m_EnterStatus = 0;
					m_CoursLine.st_keyEnter = 0;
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

		if (m_EnterStatus == 3)
		{
			m_flash ^= 0x01;
		}
		else
		{
			m_flash = 1;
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

		print(0, ItemlienCtr, coursMode, m_flash, disp_pItem, &m_CoursLine);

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

