#ifndef GD32F470_ADC_H
#define GD32F470_ADC_H
#include "gd32f4xx.h"

/* ---------------------------------------------------------------------------
 * 温度通道的"故障"语义（N6 修复）
 * ---------------------------------------------------------------------------
 * 温度统一以 0.01℃ 为单位，真实有效量程 -50.00℃ ~ +150.00℃，即
 * TEMP_VALID_MIN ~ TEMP_VALID_MAX。
 * NTC 分压经 ADC 换算后，若结果落在该量程之外（或采样值顶到 ADC 两端），
 * 说明传感器未接 / 断线 / 短路 —— 一律按 TEMP_SENSOR_FAULT 处理。
 *
 * 为什么不再用"带内值"兜底：
 *   修复前故障时返回 2500（= 25.00℃），与真实的 25.00℃ 完全无法区分 ——
 *   NMS、本机 LCD、YD/T 1363 主站都看不出传感器已经坏了。
 *   哨兵值 -32768 在任何接口（SNMP 整数 / LCD %F.2℃ / 1363 float）上都明显
 *   超出量程，一眼可辨；且与 SNMP 侧 SNMP_VALUE_NOT_AVAILABLE 取值一致。
 *
 * 关键：故障只经"标志位"上报，tempVal[] 本身保持修复前的占位值 2500。
 *   原因：tempVal[0] 同时是 LCD（MenuItem.cpp）、YD/T1363（V2.2/V3.0）和
 *   本机过温/欠温告警（AlarmConfig.cpp BaseSource）的输入，牵一发动全身。
 *   对外"可区分"由 SNMP 层完成：TempGet() 发现 g_tempSensorFault 置位时，
 *   返回 SNMP_VALUE_NOT_AVAILABLE(-32768)，NMS 即可区分"真 25.00℃"和"传感器坏"。
 * ------------------------------------------------------------------------- */
#define TEMP_SENSOR_FAULT     (-32768)  /* 传感器故障：ADC 层内部哨兵（与 SNMP 侧同值）*/
#define TEMP_VALID_MIN        (-5000)   /* 有效下限 -50.00℃（沿用原 < -5000 判据）*/
#define TEMP_VALID_MAX        (15000)   /* 有效上限 +150.00℃ */
#define TEMP_FAULT_NOMINAL    (2500)    /* 故障时 tempVal[] 的占位值 = 25.00℃（修复前行为）*/

class ADC{
	
public:
ADC();
~ADC();
void init();
	
uint16_t get_result(uint8_t channel);
	
uint16_t get_result_average(uint8_t ch, uint8_t times);	
int16_t get_temp(uint16_t data);	
	
};



#endif 


