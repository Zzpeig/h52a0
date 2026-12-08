#include "adc.h"
#include "./SYSTEM/delay/delay.h"
#include <math.h>

ADC::ADC()
{
}

ADC ::~ADC()
{
}

void ADC::init()
{
	     rcu_periph_clock_enable(RCU_ADC0);      /* 使能ADC0时钟 */
	     rcu_periph_clock_enable(RCU_GPIOC);     /* 使能GPIOA时钟 */
	     gpio_mode_set(GPIOC, GPIO_MODE_ANALOG, GPIO_PUPD_NONE, GPIO_PIN_4|GPIO_PIN_5);  /* AD采集引脚(PA5)模式设置,模拟输入 */   
	
	
	       adc_deinit();   /* 复位所有的ADC外设 */
 
    /* ADC时钟来自 APB2, 即PCLK2, 频率为120Mhz, ADC最大时钟一般不要超过36M
     * 在120M PCLK2条件下, 我们使用6分频, 得到PCLK2 / 6 = 20Mhz 的ADC时钟
     */  
    adc_clock_config(ADC_ADCCK_PCLK2_DIV6);                              /* 配置所有ADC时钟为PCLK2时钟6分频 */
  
    adc_sync_mode_config(ADC_SYNC_MODE_INDEPENDENT);                     /* ADC同步模式失能，所有ADC都独立工作 */
          
    adc_special_function_config(ADC0, ADC_SCAN_MODE, DISABLE);           /* 非扫描模式 */	
  
    adc_special_function_config(ADC0, ADC_CONTINUOUS_MODE, DISABLE);     /* 非连续模式 */	 
 
    adc_resolution_config (ADC0, ADC_RESOLUTION_12B);                    /* 12位分辨率 */
  
    adc_data_alignment_config(ADC0, ADC_DATAALIGN_RIGHT);                /* 数据右对齐 */

    adc_external_trigger_config(ADC0, ADC_ROUTINE_CHANNEL, EXTERNAL_TRIGGER_DISABLE);  /* 规则通道组外部触发失能 */
       
    adc_channel_length_config(ADC0, ADC_ROUTINE_CHANNEL, 1U);            /* 1个转换在规则序列中 也就是只转换规则序列0 */

    adc_enable(ADC0);                                                    /* 使能ADC0 */
    delay_ms(10);
    adc_calibration_enable(ADC0);                                        /* 使能ADC0校准复位 */
	
}

/**
 * @brief       获得ADC转换后的结果
 * @param       ch: 通道值 0~18，取值范围为：ADC_CHANNEL_0~ADC_CHANNEL_18
 * @retval      返回值:转换结果
 */

uint16_t ADC :: get_result(uint8_t channel)
{
    adc_routine_channel_config(ADC0, 0U, channel, ADC_SAMPLETIME_480);   /* 配置ADC0规则通道组，序列0对应通道采样时间为480个时钟周期 */

    adc_software_trigger_enable(ADC0, ADC_ROUTINE_CHANNEL);  /* 常规序列软件启动转换  */
 
    while(!adc_flag_get(ADC0, ADC_FLAG_EOC));                /* 等待转换结束 */

    adc_flag_clear(ADC0, ADC_FLAG_EOC);                      /* 清除常规序列转换结束标志位 */
 
    return (adc_routine_data_read(ADC0));                    /* 返回ADC0规则组采样值 */
}


/**
 * @brief       获取通道ch的转换值，取times次,然后平均
 * @param       ch      : 通道号, 0~18
 * @param       times   : 获取次数
 * @retval      通道ch的times次转换结果平均值
 */
uint16_t ADC :: get_result_average(uint8_t ch, uint8_t times)
{
    uint32_t temp_val = 0;
    uint8_t t;

    for (t = 0; t < times; t++) /* 获取times次数据 */
    {
        temp_val += get_result(ch);
        delay_ms(5);
    }

    return temp_val / times;    /* 返回平均值 */
}


int16_t ADC :: get_temp(uint16_t data)
{
   	float ftmp;
	   /* ---- N6 修复：先挡住 ADC 两端，避免除零 / NaN 被当成"正常温度" ----
	      data == 0 时 (1-ftmp)/ftmp 会除零得 inf，一路算到 NaN；
	      NaN 转 int16_t 的结果由编译器决定（ARMCC 实测落在 0），
	      即"传感器断线"会变成 0.00℃ 这种貌似正常的读数；
	      data 顶到满量程时则会算出 +300℃ 以上的假高温。
	      两种情况都是传感器未接/断线/短路，直接判故障。 */
	  if (data == 0 || data >= 4095)
	      return TEMP_SENSOR_FAULT;

	   ftmp=(float) data/4096;
	   ftmp=51000*(1-ftmp)/ftmp;//计算出电阻 Rt
     ftmp=log(ftmp/10000);  //log(Rt/R0)
	   ftmp=(float)298.15*ftmp/3950;
     ftmp=(float)(25-273.15f*ftmp)/(ftmp+1);   /* 273.15f：避免隐式转 double（#1035-D），M4F 上 double 为软件模拟 */
	
	  ftmp = ftmp*100;

	  /* 结果超出有效量程同样判故障（覆盖分压居中但 NTC 异常的边角情况）*/
	  if (ftmp < (float)TEMP_VALID_MIN || ftmp > (float)TEMP_VALID_MAX)
	      return TEMP_SENSOR_FAULT;
	
    return (int16_t)ftmp;    /* 返回平均值 */

}


