#include "menuItemCtrl.h"

MenuItemCtrl menuItemCtrl;

ScreenMessageStruct* MenuItemCtrl::m_pScreenMessage=screenMessageArray;
Display * MenuItemCtrl::s_pdisplay;

MenuItemCtrl::MenuItemCtrl()
{
}

MenuItemCtrl::~MenuItemCtrl()
{
}


/**
 *@brief	加载页面
 *@param  Item **ppItem 页面指针
 *@return
 */
uint8_t MenuItemCtrl::loadingScreen(Item **ppInitScreen)
{
	ScreenMessageStruct *pScreenMessage = m_pScreenMessage;

	while (pScreenMessage->ppScreen != NULL)
	{
		if (ppInitScreen == pScreenMessage->ppScreen)
		{
			pScreenMessage->pItemfun(s_pdisplay);
			return 1;
		}
		pScreenMessage++;
	}

	return 0;
}

/**
 *@brief		屏幕数据更新与设置处理函数
 *@param
 *@return
 */
void MenuItemCtrl::screenSetDataProcess(void *p)
{
	ScreenMessageStruct *pScreenMessage = m_pScreenMessage;

	Item **ppBeSearchedScreen = m_pdisplay -> m_layer[m_pdisplay->m_LayerCount].curScreen;
	while (pScreenMessage->ppScreen != NULL)
	{
		if (ppBeSearchedScreen == pScreenMessage->ppScreen)
		{
			if (pScreenMessage->pActivfun != NULL)
			{
				pScreenMessage->pActivfun(m_pdisplay);
				return;
			}
			else
			{
				return;
			}
		}
		pScreenMessage++;
	}
}
void MenuItemCtrl::setDisPlay(Display * _pdisplay)
{
	 m_pdisplay = _pdisplay;
	 s_pdisplay = m_pdisplay;
}

