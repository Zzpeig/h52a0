#ifndef DO_CONFIG_H
#define DO_CONFIG_H

#include "gd32f4xx.h"
#include "PowerDownManager.h"


extern bool doOutPut[10];	
extern PowerDownManager ctrlDownToDo[10];

// 电池下电对应DO路(全局): 0~4 = 第1~5路，默认1(第2路)
// 上电时由 LoadBattDownChFromFlash() 载入一次，菜单修改时更新
extern uint8_t gBattDownCh;


#ifdef __cplusplus
extern "C" {
#endif

// ==================== DO掉电配置参数读写 ====================

/**
 * @brief 读取掉电参数
 * @param paraIdx 参数索引
 * @param val 读取到的值（32位）
 * @param ch 通道号（预留，当前未使用）
 * @return true=成功, false=失败
 */
bool GetDoDownPara(DoDownParaIdx paraIdx, uint32_t& val, uint8_t ch = 0);

/**
 * @brief 设置掉电参数
 * @param paraIdx 参数索引
 * @param val 要设置的值指针
 * @return true=成功, false=失败
 */
bool SetDoDownPara(DoDownParaIdx paraIdx, void *val);

/**
 * @brief 从Flash加载掉电参数到指定通道
 * @param doDown PowerDownManager对象指针
 * @param ch 通道号（1或2）
 */
void LoadDoDownParamFromFlash(PowerDownManager* doDown, uint8_t ch);

/**
 * @brief 从Flash载入"电池下电"对应DO路到全局 gBattDownCh（上电调用一次）
 */
void LoadBattDownChFromFlash(void);

/**
 * @brief 设置"电池下电"对应DO路（菜单修改时调用，同时写入Flash）
 * @param ch 0~4 = 第1~5路，越界自动兜底为1(第2路)
 */
void SetBattDownCh(uint8_t ch);

#ifdef __cplusplus
}
#endif

#endif // DO_CONFIG_H