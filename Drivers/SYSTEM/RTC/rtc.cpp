/************************************************ 
* WKS GD32F470ZIT6核心板
* RTC 驱动代码	   
* 版本：V1.0								  
************************************************/	

#include "./SYSTEM/RTC/rtc.h"
#include "./BSP/LED/led.h"
#include "./SYSTEM/delay/delay.h"


rtc_parameter_struct rtc_initpara;  /* RTC参数结构体 */
    
/**
 * @brief       十进制转换为BCD码
 * @param       val : 要转换的十进制数 
 * @retval      BCD码
 */
static uint8_t rtc_dec2bcd(uint8_t val)
{
    uint8_t bcdhigh = 0;

    while (val >= 10)
    {
        bcdhigh++;
        val -= 10;
    }

    return ((uint8_t)(bcdhigh << 4) | val);
}

/**
 * @brief       BCD码转换为十进制数据
 * @param       val : 要转换的BCD码 
 * @retval      十进制数据
 */
static uint8_t rtc_bcd2dec(uint8_t val)
{
    uint8_t temp = 0;
    temp = (val >> 4) * 10;
    return (temp + (val & 0X0F));
}

/**
 * @brief       RTC时间设置
 * @param       hour,min,sec: 小时,分钟,秒钟 
 * @param       ampm        : AM/PM, 0=AM/24H; 1=PM/12H;
 * @retval      0,成功
 *              1,进入初始化模式失败
 */
uint8_t rtc_set_time(uint8_t hour, uint8_t min, uint8_t sec, uint8_t ampm)
{
    ErrStatus error_status = ERROR;   
  
    rtc_initpara.hour   = rtc_dec2bcd(hour);       
    rtc_initpara.minute = rtc_dec2bcd(min);       
    rtc_initpara.second = rtc_dec2bcd(sec);      
    rtc_initpara.am_pm  = ((uint32_t)ampm & 0X01);
    
    error_status = rtc_init(&rtc_initpara);   /* 根据参数初始化RTC寄存器 */
    
    if(ERROR == error_status) return 1;
    
    return 0;  
}

/**
 * @brief       RTC日期设置
 * @param       year,month,date : 年(0~99),月(1~12),日(1~31)
 * @param       week            : 星期(1~7,代表周一~周日)
 * @retval      0,成功
 *              1,进入初始化模式失败
 */
uint8_t rtc_set_date(uint8_t year, uint8_t month, uint8_t date, uint8_t week)
{
   ErrStatus error_status = ERROR;   
  
    rtc_initpara.year        = rtc_dec2bcd(year);       
    rtc_initpara.month       = rtc_dec2bcd(month);       
    rtc_initpara.date        = rtc_dec2bcd(date);      
    rtc_initpara.day_of_week = (week & 0X07);
    
    error_status = rtc_init(&rtc_initpara);   /* 根据参数初始化RTC寄存器 */
    
    if(ERROR == error_status) return 1;
    
    return 0;  
}

/**
 * @brief       获取RTC时间
 * @param       *hour,*min,*sec : 小时,分钟,秒钟
 * @param       *ampm           : AM/PM,0=AM/24H,1=PM.
 * @retval      无
 */
void rtc_get_time(uint8_t *hour, uint8_t *min, uint8_t *sec, uint8_t *ampm)
{
    rtc_current_time_get(&rtc_initpara);   /* 获取当前日期和时间 */
  
    *hour = rtc_bcd2dec(rtc_initpara.hour);
    *min  = rtc_bcd2dec(rtc_initpara.minute);
    *sec  = rtc_bcd2dec(rtc_initpara.second);
    *ampm = (uint8_t)(rtc_initpara.am_pm >> 22);
}

/**
 * @brief       获取RTC日期
 * @param       *year,*mon,*date: 年,月,日
 * @param       *week           : 星期
 * @retval      无
 */
void rtc_get_date(uint8_t *year, uint8_t *month, uint8_t *date, uint8_t *week)
{
    rtc_current_time_get(&rtc_initpara);   /* 获取当前日期和时间 */  
  
    *year  = rtc_bcd2dec(rtc_initpara.year);
    *month = rtc_bcd2dec(rtc_initpara.month);
    *date  = rtc_bcd2dec(rtc_initpara.date);
    *week  = rtc_initpara.day_of_week;
}

/* 月修正数据表 */
uint8_t const table_week[12] = {0, 3, 3, 6, 1, 4, 6, 2, 5, 0, 3, 5};

/**
 * @breif       获得现在是星期几, 输入公历日期得到星期(只允许1901-2099年)
 * @param       year,month,day：公历年月日
 * @retval      星期号(1~7,代表周1~周日)
 */
uint8_t rtc_get_week(uint16_t year, uint8_t month, uint8_t day)
{
    uint16_t temp2;
    uint8_t yearH, yearL;
    yearH = year / 100;
    yearL = year % 100;

    /*  如果为21世纪,年份数加100 */
    if (yearH > 19)yearL += 100;

    /*  所过闰年数只算1900年之后的 */
    temp2 = yearL + yearL / 4;
    temp2 = temp2 % 7;
    temp2 = temp2 + day + table_week[month - 1];

    if (yearL % 4 == 0 && month < 3)temp2--;

    temp2 %= 7;

    if (temp2 == 0)temp2 = 7;

    return temp2;
}

/**
 * @brief       RTC初始化
 *   @note 
 *              默认尝试使用LSE,当LSE启动失败后,切换为LSI.
 *              通过BKP寄存器0的值,可以判断RTC使用的是LSE/LSI:
 *              当BKP0==0X7050时,使用的是LSE
 *              当BKP0==0X7051时,使用的是LSI
 *              注意:切换LSI/LSE将导致时间/日期丢失,切换后需重新设置.
 *
 * @param       无
 * @retval      0,成功
 *              1,开启时钟失败
 */
uint8_t rtc_config(void)
{
    uint16_t prescaler_a = 0;     /* RTC异步分频值 */
    uint16_t prescaler_s  = 0;    /* RTC同步分频值 */
    uint8_t RTCSRC_FLAG = 0;
    uint16_t bkpflag = 0;
  
    rcu_periph_clock_enable(RCU_PMU);        /* 使能电源接口时钟 */
    pmu_backup_write_enable();               /* 备份域写使能 */   
    bkpflag = RTC_BKP0;                      /* 读取BKP0的值 */
    rcu_osci_on(RCU_LXTAL);                  /* 打开外部低速晶振 */
		
    if ((rcu_osci_stab_wait(RCU_LXTAL) == ERROR))       /* 开启CK_LXTAL失败? */
    { 
        rcu_osci_on(RCU_IRC32K);                        /* 打开CK_IRC32K时钟 */     
      
        if ((rcu_osci_stab_wait(RCU_IRC32K) == ERROR))  /* 开启CK_IRC32K失败? */
        {
            return 1;                                   /* 开启RTC时钟源失败 */
        }
        
        rcu_rtc_clock_config(RCU_RTCSRC_IRC32K);        /* 选择 CK_IRC32K时钟作为RTC的时钟源 */
        prescaler_s = 0x13F;                            /* RTC同步分频值(0~7FFF) */
        prescaler_a = 0x63;                             /* RTC异步分频值(0~0X7F) */
        RTC_BKP0 = 0X7051;                              /* 标记RTC使用LSI */
    }	
    else
    {  
        rcu_rtc_clock_config(RCU_RTCSRC_LXTAL);         /* 选择RCU_LXTAL时钟作为RTC的时钟源 */
        prescaler_s = 0xFF;
        prescaler_a = 0x7F;
        RTC_BKP0 = 0X7050;                              /* 标记RTC使用LSE */
    }
    
    rcu_periph_clock_enable(RCU_RTC);                   /* 使能RTC时钟 */
    rtc_register_sync_wait();                           /* 等待同步 */                  
    RTCSRC_FLAG = GET_BITS(RCU_BDCTL, 8, 9);            /* 获取RTC时钟源选择 */ 
    
    /* BKP0的内容既不是0X7050,也不是0X7051,说明是第一次配置,或者RTC时钟源没有配置，需要设置时间日期. */
    if(((bkpflag != 0x7050) && (bkpflag != 0x7051)) || (0x00 == RTCSRC_FLAG))    
    {
        rtc_initpara.factor_asyn = prescaler_a;    /* 设置RTC异步分频系数 */
        rtc_initpara.factor_syn = prescaler_s;     /* 设置RTC同步分频系数 */
        rtc_initpara.display_format = RTC_24HOUR;  /* RTC时间格式为24小时格式 */
        rtc_set_time(23, 59, 56, 0);               /* 设置时间 */
        rtc_set_date(23, 12, 19, 1);               /* 设置日期 */
    
    }  
    
    return 0;    
}

/**
 * @breif       设置闹钟时间(按星期闹铃,24小时制)
 * @param       week        : 星期几(1~7) 
 * @param       hour,min,sec: 小时,分钟,秒钟
 * @retval      无
 */
void rtc_set_alarma(uint8_t week, uint8_t hour, uint8_t min, uint8_t sec)
{
    rtc_alarm_struct  rtc_alarm; 
  
    rtc_alarm_disable(RTC_ALARM0);   /* 关闭RTC闹钟0 */
    rtc_alarm.alarm_mask = 0;
    rtc_alarm.weekday_or_date = RTC_ALARM_WEEKDAY_SELECTED;  /* 按星期闹铃 */
    rtc_alarm.alarm_day    = rtc_dec2bcd(week) ;             /* 星期设置 */
    rtc_alarm.alarm_hour   = rtc_dec2bcd(hour) ;             /* 小时设置 */
    rtc_alarm.alarm_minute = rtc_dec2bcd(min) ;              /* 分钟设置 */
    rtc_alarm.alarm_second = rtc_dec2bcd(sec);               /* 秒钟设置 */
    rtc_alarm.am_pm = RTC_AM;                                /* 24小时制 */  
    rtc_alarm_config(RTC_ALARM0, &rtc_alarm);                /* 配置RTC闹钟0 */ 
  
    rtc_interrupt_enable(RTC_INT_ALARM0);                    /* 使能闹钟0中断 */
    rtc_alarm_enable(RTC_ALARM0);                            /* 使能RTC闹钟0 */  
    rtc_flag_clear(RTC_FLAG_ALRM0);                          /* 清除RTC闹钟0发生标志 */   
  
    exti_flag_clear(EXTI_17);                                /* 清除Line17上的中断标志位 */
    exti_init(EXTI_17, EXTI_INTERRUPT, EXTI_TRIG_RISING);    /* 开启Line17上的中断，配置为上升沿触发中断 */
    nvic_irq_enable(RTC_Alarm_IRQn, 3, 0);                   /* 设置优先级，抢占优先级为1，响应优先级为2 */
}

/**
 * @breif       周期性唤醒定时器设置
 * @param       wksel
 *   @arg       000,RTC/16;001,RTC/8;010,RTC/4;011,RTC/2;
 *   @arg       10x,ck_spre,1Hz;11x,1Hz,且cnt值增加2^16(即cnt+2^16)
 *   @note      注意:RTC就是RTC的时钟频率,即RTCCLK!
 * @param       cnt: 自动重装载值.减到0,产生中断.
 * @retval      无
 */
void rtc_set_wakeup(uint8_t wksel, uint16_t cnt)
{    
    rtc_wakeup_disable();         /* 失能RTC自动唤醒 */
   
    rtc_wakeup_clock_set(wksel);  /* 设置RTC自动唤醒定时器时钟 */
    
    rtc_wakeup_timer_set(cnt);    /* 设置自动唤醒定时器值 */
    
    rtc_flag_clear(RTC_FLAG_WT);  /* 清除自动唤醒发生标志 */
   
    rtc_interrupt_enable(RTC_INT_WAKEUP);  /* 使能RTC自动唤醒中断 */
  
    rtc_wakeup_enable();                   /* 使能RTC自动唤醒功能 */
  
    exti_flag_clear(EXTI_22);                               /* 清除Line22上的中断标志位 */
    exti_init(EXTI_22, EXTI_INTERRUPT, EXTI_TRIG_RISING);   /* 开启Line22上的中断，配置为上升沿触发中断 */
    nvic_irq_enable(RTC_WKUP_IRQn, 4, 0);                   /* 设置优先级，抢占优先级为2，响应优先级为2 */
}


// --------------- 核心转换函数 ---------------
/**
 * @brief 以2000年为起始年，将时间日期转为4字节秒数（uint32_t）
 * @param dt：输入参数，时间日期结构体（需确保字段有效）
 * @param seconds：输出参数，转换后的秒数（2000-01-01 00:00:00对应0）
 * @return true：转换成功；false：输入参数无效（年份/月份/日期超出范围）
 */
bool DateTimeToSeconds_2000(DateTimeStruct *dt, uint32_t *seconds) {
    // 1. 入参校验
    if (dt == NULL || seconds == NULL) {
        return false;
    }

    // 2. 字段有效性校验（适配GD470 RTC范围）
    if (dt->year < START_YEAR || dt->year > END_YEAR) {
        return false; // 年份超出2000-2099
    }
    if (dt->month < 1 || dt->month > 12) {
        return false; // 月份超出1-12
    }
    if (dt->day < 1 || dt->day > 31) {
        return false; // 日期超出1-31（后续会进一步校验当月最大天数）
    }
    if (dt->hour > 23 || dt->minute > 59 || dt->second > 59) {
        return false; // 时分秒超出范围
    }

    // 3. 定义每月天数表（索引0=1月，索引11=12月；平年）
    uint8_t days_of_month[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    // 闰年判断：能被4整除（2000-2099年间，能被4整除即为闰年，无需判断100/400）
    bool is_leap = (dt->year % 4 == 0) ? true : false;
    if (is_leap) {
        days_of_month[1] = 29; // 闰年修正2月天数为29天
    }

    // 4. 校验日期是否超出当月最大天数
    if (dt->day > days_of_month[dt->month - 1]) {
        return false;
    }

    // 5. 计算总秒数
    uint32_t total_sec = 0;

    // 5.1 累加年份对应的秒数（从2000年到当前年份的前一年）
    for (uint16_t y = START_YEAR; y < dt->year; y++) {
        if (y % 4 == 0) {
            total_sec += (uint32_t)DAY_PER_LEAP_YEAR * SEC_PER_DAY;
        } else {
            total_sec += (uint32_t)DAY_PER_YEAR * SEC_PER_DAY;
        }
    }

    // 5.2 累加月份对应的秒数（从1月到当前月份的前一个月）
    for (uint8_t m = 1; m < dt->month; m++) {
        total_sec += (uint32_t)days_of_month[m - 1] * SEC_PER_DAY;
    }

    // 5.3 累加日期、小时、分钟、秒钟对应的秒数
    total_sec += (uint32_t)(dt->day - 1) * SEC_PER_DAY; // 日期从0开始（1号对应0天）
    total_sec += (uint32_t)dt->hour * SEC_PER_HOUR;
    total_sec += (uint32_t)dt->minute * SEC_PER_MIN;
    total_sec += dt->second;

    // 6. 输出结果
    *seconds = total_sec;
    return true;
}


/**
 * @brief 以2000年为起始年，将4字节秒数转为时间日期
 * @param seconds：输入秒数（0对应2000-01-01 00:00:00）
 * @param dt：输出参数，转换后的时间日期结构体
 */
void SecondsToDateTime_2000(uint32_t seconds, DateTimeStruct *dt) {
    if (dt == NULL) return;

    // 1. 分解时/分/秒
    dt->second = seconds % SEC_PER_MIN;
    uint32_t total_min = seconds / SEC_PER_MIN;
    dt->minute = total_min % SEC_PER_MIN;
    uint32_t total_hour = total_min / SEC_PER_MIN;
    dt->hour = total_hour % 24;
    uint32_t total_day = total_hour / 24; // 从2000-01-01开始的总天数

    // 2. 计算年份
    dt->year = START_YEAR;
    while (1) {
        bool is_leap = (dt->year % 4 == 0) ? true : false;
        uint16_t days_of_year = is_leap ? DAY_PER_LEAP_YEAR : DAY_PER_YEAR;
        if (total_day < days_of_year) break;
        total_day -= days_of_year;
        dt->year++;
    }

    // 3. 计算月份和日期
    uint8_t days_of_month[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (dt->year % 4 == 0) days_of_month[1] = 29;

    dt->month = 1;
    while (total_day >= days_of_month[dt->month - 1]) {
        total_day -= days_of_month[dt->month - 1];
        dt->month++;
    }
    dt->day = total_day + 1; // 日期从1开始
}















