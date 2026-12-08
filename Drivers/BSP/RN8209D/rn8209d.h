#ifndef RN8209D_H
#define RN8209D_H

#include "gd32f4xx.h"



#define RN8209_CS1_PORT               GPIOG
#define RN8209_CS1_PIN                GPIO_PIN_3
#define RN8209_CS1_CLK                RCU_GPIOG


#define RN8209_CS2_PORT               GPIOC
#define RN8209_CS2_PIN                GPIO_PIN_6
#define RN8209_CS2_CLK                RCU_GPIOC



// -------------------------- RN8209 寄存器地址定义 --------------------------
#define RN8209_SYSCON       0x00    // 系统控制寄存器（2字节，写保护）
#define RN8209_EMUCON       0x01    // 计量控制寄存器（2字节，写保护）
#define RN8209_HFCONST      0x02    // 电表常数寄存器（2字节，写保护）
#define RN8209_PSTART       0x03    // 有功启动阈值（2字节，写保护）
#define RN8209_DSTART       0x04    // 自定义启动阈值（2字节，写保护）
#define RN8209_GPQA         0x05    // A通道功率增益（2字节，写保护）
#define RN8209_GPQB         0x06    // B通道功率增益（2字节，写保护）
#define RN8209_PhSA         0x07    // A通道相位校正（1字节，写保护）
#define RN8209_PhSB         0x08    // B通道相位校正（1字节，写保护）
#define RN8209_QPhsCal      0x09    // 无功相位补偿（2字节，写保护）
#define RN8209_APOSA        0x0A    // A通道有功Offset（2字节，写保护）
#define RN8209_APOSB        0x0B    // B通道有功Offset（2字节，写保护）
#define RN8209_RPOSA        0x0C    // A通道无功Offset（2字节，写保护）
#define RN8209_RPOSB        0x0D    // B通道无功Offset（2字节，写保护）
#define RN8209_IARMSOS      0x0E    // A通道电流有效值Offset（2字节，写保护）
#define RN8209_IBRMSOS      0x0F    // B通道电流有效值Offset（2字节，写保护）
#define RN8209_IBGain       0x10    // B通道电流增益（2字节，写保护）
#define RN8209_D2FPL        0x11    // 自定义功率低16位（2字节，写保护）
#define RN8209_D2FPH        0x12    // 自定义功率高16位（2字节，写保护）
#define RN8209_EMUCON2      0x17    // 计量控制寄存器2（2字节，写保护）
#define RN8209_PFCNT        0x20    // 有功快速脉冲计数（2字节，写保护）
#define RN8209_DFCNT        0x21    // 自定义快速脉冲计数（2字节，写保护）
#define RN8209_IARMS        0x22    // A通道电流有效值（3字节，只读）
#define RN8209_IBRMS        0x23    // B通道电流有效值（3字节，只读）
#define RN8209_URMS         0x24    // 电压有效值（3字节，只读）
#define RN8209_UFREQ        0x25    // 电压频率（2字节，只读）
#define RN8209_PowerPA      0x26    // A通道有功功率（4字节，只读）
#define RN8209_PowerPB      0x27    // B通道有功功率（4字节，只读）
#define RN8209_PowerQ       0x28    // 无功功率（4字节，只读）
#define RN8209_EnergyP      0x29    // 有功能量（3字节，读写）
#define RN8209_EnergyP2     0x2A    // 有功能量2（3字节，读写）
#define RN8209_EnergyD      0x2B    // 自定义能量（3字节，读写）
#define RN8209_EnergyD2     0x2C    // 自定义能量2（3字节，读写）
#define RN8209_EMUStatus    0x2D    // 计量状态寄存器（3字节，只读）

#define RN8209_SPL_IA       0x30    //IA通通ADC采样值， 20位有符号数，最高位为符号位
#define RN8209_SPL_IB       0x31    //IB通通ADC采样值， 20位有符号数，最高位为符号位
#define RN8209_SPL_U        0x32    //U通通ADC采样值， 20位有符号数，最高位为符号位

#define RN8209_DCIAH        0x13    // IA通道DC offset高16位（20bit补码bit19~4），写保护
#define RN8209_DCIBH        0x14    // IB通道DC offset高16位（20bit补码bit19~4），写保护
#define RN8209_DCUH         0x15    // U通道DC offset高16位（20bit补码bit19~4），写保护
#define RN8209_DCL          0x16    // 三通道DC offset低4位（Bit11~8=U,Bit7~4=IB,Bit3~0=IA），写保护


#define RN8209_UFREQ2       0x35    // 电压频率2（3字节，只读）
#define RN8209_IE           0x40    // 中断允许寄存器（1字节，写保护）
#define RN8209_IF           0x41    // 中断标志寄存器（1字节，只读）
#define RN8209_RIF          0x42    // 复位中断状态（1字节，只读）
#define RN8209_SysStatus    0x43    // 系统状态寄存器（1字节，只读）
#define RN8209_DeviceID     0x7F    // RN8209 DeviceID （3字节，只读）

#define RN8209_CH_A         0x01    //电流通道A
#define RN8209_CH_B         0x02    //电流通道B
#define RN8209_CH_U         0x03    //电压通道U

#define RN8209_DUPDIF 0x01


// -------------------------- 直流模式配置参数 --------------------------
#define DC_IB         5.0f    // 额定电流（A）
#define DC_UN         220.0f  // 额定电压（V）
#define CALIB_POINTS  5       // 校准点数（建议≥3）
#define CONFIRM_TIMEOUT 300  // 等待确认超时时间（s）


// 校准参数存储（实际应用中应存放在非易失性存储器）
typedef struct {
    int32_t  dc_offset_a;   // IA通道ADC域偏置（20bit补码，写入DCIAH/DCL）
    int32_t  dc_offset_b;   // IB通道ADC域偏置（20bit补码，写入DCIBH/DCL）
    int32_t  dc_offset_u;   // U通道ADC域偏置（20bit补码，写入DCUH/DCL）
    int32_t  ia_zero;       // 电流A零点偏移（LSB）
	  int32_t  ina_zero;      // 电流A负零点偏移（LSB）
	  int32_t  ib_zero;       // 电流B零点偏移（LSB）
	  int32_t  inb_zero;      // 电流B负零点偏移（LSB）
    int32_t  u_zero;        // 电压零点偏移（LSB）
    int16_t  ia_rmsos;      // A通道有效值Offset硬件补偿（IARMSOS，有符号16bit）
    int16_t  ib_rmsos;      // B通道有效值Offset硬件补偿（IBRMSOS，有符号16bit）
//	  int32_t ia_short_zero;  //a短接校零
//	  int32_t ib_short_zero;  //b短接校零
//	
	
	
    float    kia;           // 电流A转换系数（A/LSB）
	  float    kina;          // 电流A负转换系数（A/LSB）
	  float    kib;           // 电流B转换系数（A/LSB）
	  float    kinb;          // 电流B负转换系数（A/LSB）
    float    ku;            // 电压转换系数（V/LSB）
} rn8209_calib_param_t;


// 回调函数类型定义
typedef void (*SaveParaCallback)(void* userData);

typedef void (*LoadParaCallback)(void* userData);

class Rn8209d{
	
public:	
  Rn8209d();
	~Rn8209d();
	void init( uint8_t num = 1,rn8209_calib_param_t * pcalib_param =NULL);

	void writeEnable(void);
  void cmd_reset(void);
  void writeProtect(void); 
  void select_channel_a(void); 
  void select_channel_b(void);

  uint8_t readReg8(uint8_t reg_addr);
  void writeReg8(uint8_t reg_addr, uint8_t data);
  uint16_t read_reg_16(uint8_t reg_addr);
  void writeReg16(uint8_t reg_addr, uint16_t data);
  uint32_t readReg24(uint8_t reg_addr);
  uint32_t read_reg_32(uint8_t reg_addr);

  void set_hfconst(uint16_t hfconst);
  uint32_t readRms(uint8_t ch);
  uint32_t read_urms(void);
  uint32_t read_energy_p(void);
  void set_emucon(uint16_t emucon);
	
	void dcModeConfig(void); 
	int32_t calibDcOffset(uint8_t ch);   // 采集某通道ADC直流偏置（零输入，读SPL瞬时值均值）
	void writeDcOffset(int32_t a, int32_t b, int32_t u); // 写三通道DC offset到硬件寄存器
	void writeRmsOs(int16_t iaOs, int16_t ibOs);          // 写有效值Offset硬件补偿(IARMSOS/IBRMSOS)
	float calibGain(float std_value, uint8_t ch);        // 单点增益校准（正负增益同值）
	uint8_t calibZero(uint8_t ch);       // 单通道置零：采集偏置→更新dc_offset→写硬件→软件零点归0
	
  float readDcCurrent_a(void); 
	float readDcCurrent_b(void); 
	
	float readDcVoltage(void);
	
	uint8_t sampleDc(void);   // 等待一次DUPDIF更新并采集三路有效值，返回0成功/1超时
	
	void saveCalibParam(void);
  void loadCalibParam(void);
	
	uint8_t twoPointCalib(float point1, float point2 ,uint8_t ch);
	
	int8_t getCurrentSigned(uint8_t ch=RN8209_CH_A);

	int32_t getZero(uint8_t ch, int8_t sign);        // 按通道与方向读取零点偏差（ia/ina/ib/inb/u）
	void    setZero(uint8_t ch, int8_t sign, int32_t v); // 按通道与方向写回零点偏差并触发持久化
	void    applyZero(uint8_t ch, int8_t sign, int32_t v); // 仅写回零点偏差到内存（不持久化），供实时预览
	
	int8_t caliabCurrentVoltage(void);
	
	uint8_t waitForConfirmation(void);
	
	int8_t waitForInput(float *value);
	
	
  static uint8_t *m_cmd_data;
	
	float m_hp;
	
	float m_lp;
	
	uint8_t key_set_OK;
	
  static void caliabRn8209(Rn8209d *prn8209_1,Rn8209d *prn8209_2);
	static void keyCaliabRn8209(Rn8209d *prn8209_x,uint8_t ch);
	 SaveParaCallback m_saveparaCallback;
	 LoadParaCallback m_loadparaCallback;

private:
	rcu_periph_enum m_periph;
  uint32_t m_gpio_periph;
  uint32_t m_pin;
  rn8209_calib_param_t calib_param ; // 校准参数

  int32_t m_raw_ia;   // A通道电流有效值原始缓存（24bit）
  int32_t m_raw_ib;   // B通道电流有效值原始缓存（24bit）
  int32_t m_raw_u;    // 电压有效值原始缓存（24bit）
  int8_t  m_sign_a;   // A通道方向（采样时刻）
  int8_t  m_sign_b;   // B通道方向（采样时刻）
 
 
};



extern  Rn8209d grn8209d_1;
extern  Rn8209d grn8209d_2;

extern rn8209_calib_param_t calib_param_1;
extern rn8209_calib_param_t calib_param_2;


#endif
