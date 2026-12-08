# 参数 ID 数据表（自动生成）

> 本文件由同目录 `gen_para_list.ps1` **自动生成**，请勿手工编辑。
> 名称取自 `allpara.h` / `PeakShavingManager.h` 的行尾注释；注册类型与默认值取自 `InitAllFunAndPara.cpp` 的 `increatePara(...)`（多行注册只取首行）。
> 状态列：`✅ 已注册` = 已注册；`⚠️ 未注册` = 有宏定义但无 `increatePara`（注意：未注册的参数即使代码在读写也会静默失效）。
> 「是否有读写」不在此表判断 —— 部分参数通过数组或 ID 算术偏移间接访问，文本扫描会误报为无读写；请查同目录 `PARA_ID_INDEX.md`。
> 架构分析、问题清单、改造优先级见同目录 `PARA_ID_LIST.md`；读写位置见 `PARA_ID_INDEX.md`。
>
> 刷新命令（工程根目录执行）：
>
> ```powershell
> powershell -ExecutionPolicy Bypass -File docs\gen_para_list.ps1    # 刷新数据表
> powershell -ExecutionPolicy Bypass -File docs\gen_para_index.ps1   # 刷新读写索引
> ```

## 1. 主参数域 parafat（ID 1~138）

| ID | 宏 | 名称 | 注册类型 | 默认值 | 状态 |
|---|---|---|---|---|---|
| 1 | K_I1_A | 电流采样1A通首正增益系数 | 4B | *(uint32_t *)&calib_param_1.kia | ✅ 已注册 |
| 2 | K_I1_NA | 电流采样1A通首负增益系数 | 4B | *(uint32_t *)&calib_param_1.kina | ✅ 已注册 |
| 3 | K_I1_B | 电流采样1B通首正增益系数 | 4B | *(uint32_t *)&calib_param_1.kib | ✅ 已注册 |
| 4 | K_I1_NB | 电流采样1B通首负增益系数 | 4B | *(uint32_t *)&calib_param_1.kinb | ✅ 已注册 |
| 5 | ZERO_I1_A | 电流采样1A通首正零点 | 4B | calib_param_1.ia_zero | ✅ 已注册 |
| 6 | ZERO_I1_NA | 电流采样1A通首负零点 | 4B | calib_param_1.ina_zero | ✅ 已注册 |
| 7 | ZERO_I1_B | 电流采样1B通首正零点 | 4B | calib_param_1.ib_zero | ✅ 已注册 |
| 8 | ZERO_I1_NB | 电流采样1B通首负零点 | 4B | calib_param_1.inb_zero | ✅ 已注册 |
| 9 | K_U1 | 电压采样增益系数 | 4B | *(uint32_t *)&calib_param_1.ku | ✅ 已注册 |
| 10 | ZERO_U1 | 电压采样增益系数 | 4B | calib_param_1.u_zero | ✅ 已注册 |
| 11 | K_I2_A | 电流采样2A通首正增益系数 | 4B | *(uint32_t *)&calib_param_2.kia | ✅ 已注册 |
| 12 | K_I2_NA | 电流采样2A通首负增益系数 | 4B | *(uint32_t *)&calib_param_2.kina | ✅ 已注册 |
| 13 | K_I2_B | 电流采样2B通首正增益系数 | 4B | *(uint32_t *)&calib_param_2.kib | ✅ 已注册 |
| 14 | K_I2_NB | 电流采样2B通首负增益系数 | 4B | *(uint32_t *)&calib_param_2.kinb | ✅ 已注册 |
| 15 | ZERO_I2_A | 电流采样2A通首正零点 | 4B | calib_param_2.ia_zero | ✅ 已注册 |
| 16 | ZERO_I2_NA | 电流采样2A通首负零点 | 4B | calib_param_2.ina_zero | ✅ 已注册 |
| 17 | ZERO_I2_B | 电流采样2B通首正零点 | 4B | calib_param_2.ib_zero | ✅ 已注册 |
| 18 | ZERO_I2_NB | 电流采样2B通首负零点 | 4B | calib_param_2.inb_zero | ✅ 已注册 |
| 19 | K_U2 | 电压采样增益系数 | 4B | *(uint32_t *)&calib_param_2.ku | ✅ 已注册 |
| 20 | ZERO_U2 | 电压采样增益系数 | 4B | calib_param_2.u_zero | ✅ 已注册 |
| 21 | PB_EN_PARA | 铅酸电池设置使能参数 | 4B | 0x000A0101 | ✅ 已注册 |
| 22 | PB_SET_THD | 均充启动/退出电流系数(0.01C, 各占1字节: Byte3/Byte2) | 4B | 0x05010000 | ✅ 已注册 |
| 23 | PB_SET_DELAY | 铅酸电池设置延时值 | 4B | 0x01B40578 | ✅ 已注册 |
| 24 | PB_RATE_CAP | 电池1~4额定容量 | 4B | 0x0A0A0A0A | ✅ 已注册 |
| 25 | PB_CUR_EN | 电池电流1~4通显 | 4B | 0x01000000 | ✅ 已注册 |
| 26 | PB_CUR_RANGE | 电池分流器1~4设置 | 4B | 0x14141414 | ✅ 已注册 |
| 27 | PB_FLOAT_EQUAL | 浮均充参数 | 4B | 0x14E61608 | ✅ 已注册 |
| 28 | PB_TEST_LOW | 测试电压最低下限电压 | 4B | 0x12C012C0 | ✅ 已注册 |
| 29 | ALARM_PRIO_DEV_AC | 交流类告警优先级 | 4B | 0xFFFFFFFF | ✅ 已注册 |
| 30 | ALARM_PRIO_DEV_DC | 直流类告警优先级 | 4B | 0xFFFFFFFF | ✅ 已注册 |
| 31 | ALARM_PRIO_DEV_BATTERY | 电池类告警优先级 | 4B | 0xFFFFFFFF | ✅ 已注册 |
| 32 | ALARM_PRIO_DEV_MODULE | 模块类告警优先级 | 4B | 0xFFFFFFFF | ✅ 已注册 |
| 33 | ALARM_PRIO_DEV_MONITOR | 监控类告警优先级 | 4B | 0xFFFFFFFF | ✅ 已注册 |
| 34 | ALARM_PRIO_DEV_SWITCH | 开关类告警优先级 | 4B | 0xFFFFFFFF | ✅ 已注册 |
| 35 | AC_VOLT_THD | 交流电压阀值 | 4B | (2800<<16)/1500 | ✅ 已注册 |
| 36 | AC_FRQ_THD | 交流频率阀值 | 4B | (520<<16)/480 | ✅ 已注册 |
| 37 | TEMP_THD | 温度阀值 | 4B | (6000<<16)/1000 | ✅ 已注册 |
| 38 | HUMI_THD |  | 4B | (9500<<16)/3500 | ✅ 已注册 |
| 39 | DC_VOLT_THD | 直流电压阀值 | 4B | (5800<<16)/4500 | ✅ 已注册 |
| 40 | ALARM_EN | 预留未注册(AlarmConfig.cpp:914/1054 读写均已注释；启用前须先在 FlashParaInit() 中 increatePara) | - | - | ⚠️ 未注册 |
| 41 | DI_MODE_CONFIG |  | 4B | 0 | ✅ 已注册 |
| 42 | DI_ALARM_TYPE1 | DI1/DI2/DI3/DI4 | 4B | (MONITOR_DOOR<<24)/ | ✅ 已注册 |
| 43 | DI_ALARM_TYPE2 | DI5/DI6/DI7/DI8 | 4B | (MONITOR_FAN<<24)/ | ✅ 已注册 |
| 44 | DI_ALARM_TYPE3 | DI9/DI10(/DI11/D12 无效） | 4B | (MONITOR_BATT_FUSE<<24)/ | ✅ 已注册 |
| 45 | DO_DOWN_CH1_PARA1 | 下电电压/恢复电压 | 4B | (4700<<16)/5000 | ✅ 已注册 |
| 46 | DO_DOWN_CH1_PARA2 | 电量/容量 | 4B | (50<<16)/10 | ✅ 已注册 |
| 47 | DO_DOWN_CH1_PARA3 | 免责使能/免责起点/免责时长 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 48 | DO_DOWN_CH1_PARA4 | 免责使能/免责起点/免责时长 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 49 | DO_DOWN_CH1_PARA5 | 免责使能/免责起点/免责时长 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 50 | DO_DOWN_CH1_PARA6 | 免责使能/免责起点/免责时长 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 51 | DO_DOWN_CH1_PARA7 | 工作模式/下电时长 | 4B | (POWER_DOWN_VOLTAGE<<16)/0 | ✅ 已注册 |
| 52 | DO_DOWN_CH2_PARA1 | 下电电压/恢复电压 | 4B | (4700<<16)/5000 | ✅ 已注册 |
| 53 | DO_DOWN_CH2_PARA2 | 电量/容量 | 4B | (50<<16)/10 | ✅ 已注册 |
| 54 | DO_DOWN_CH2_PARA3 | 使能/使能/定时起点/定时时长 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 55 | DO_DOWN_CH2_PARA4 | 使能/使能/定时起点/定时时长 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 56 | DO_DOWN_CH2_PARA5 | 免责使能/免责起点/免责时长 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 57 | DO_DOWN_CH2_PARA6 | 免责使能/免责起点/免责时长 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 58 | DO_DOWN_CH2_PARA7 | 工作模式/下电时长 | 4B | (POWER_DOWN_VOLTAGE<<16)/0 | ✅ 已注册 |
| 59 | PASS_WORD_FLASH | 用户密码(Flash持久化) | 4B | 0x2FBD | ✅ 已注册 |
| 60 | PARA_RUNMON_EN | 运行监控使能位图 (uint32_t, 50位) | 4B | 0 | ✅ 已注册 |
| 61 | PARA_EVENTMON_EN | 事件监控使能位图 (uint32_t, 20位) | 4B | 0 | ✅ 已注册 |
| 62 | PARA_RUNMON_INTERVAL_S | 采样间隔（秒） | 4B | DEFAULT_SAMPLE_INTERVAL_S | ✅ 已注册 |
| 63 | DO_BATT_DOWN_CH | 电池下电对应DO路(0~4=第1~5路, 默认1=第2路) | 4B | 1 | ✅ 已注册 |
| 64 | NET_TCP_ENABLE | TCP连接使能 (uint8_t) | 4B | 0 | ✅ 已注册 |
| 65 | NET_TCP_IP | TCP IP地址 (4 bytes) | 4B | *(uint32_t*)tcpconfig | ✅ 已注册 |
| 66 | NET_TCP_PORT | TCP端口号 (uint16_t) | 4B | 37079 | ✅ 已注册 |
| 67 | SLEEP_RATIO | 2+2: 高16=休眠带载率 / 低16=唤醒带载率 | 4B | ((uint32_t)700 << 16) / 850 | ✅ 已注册 |
| 68 | SLEEP_TIME | 2+2: 高16=轮换时间(分) / 低16=放电唤醒时间(分) | 4B | ((uint32_t)1440 << 16) / 30 | ✅ 已注册 |
| 69 | SLEEP_EN_MIN | 1+1: Byte3=休眠使能 / Byte2=最小保留模块数 | 4B | ((uint32_t)2 << 16) | ✅ 已注册 |
| 70 | MODULE_POWER_AB | 2+2: 高16=A相限功率 / 低16=B相限功率 | 4B | ((uint32_t)421 << 16) / 421 | ✅ 已注册 |
| 71 | MODULE_C_FAC_EFF | 2+1+1: 高16=C相限功率 / Byte1=负载率 / Byte0=效率 | 4B |  | ✅ 已注册 |
| 79 | DO_DOWN_CH3_PARA1 | 下电电压/恢复电压 | 4B | (4700<<16)/5000 | ✅ 已注册 |
| 80 | DO_DOWN_CH3_PARA2 | 电量/容量 | 4B | (50<<16)/10 | ✅ 已注册 |
| 81 | DO_DOWN_CH3_PARA3 | 定时期1 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 82 | DO_DOWN_CH3_PARA4 | 定时期2 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 83 | DO_DOWN_CH3_PARA5 | 免责期1 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 84 | DO_DOWN_CH3_PARA6 | 免责期2 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 85 | DO_DOWN_CH3_PARA7 | 工作模式/下电时长 | 4B | (POWER_DOWN_VOLTAGE<<16)/0 | ✅ 已注册 |
| 86 | DO_DOWN_CH4_PARA1 | 下电电压/恢复电压 | 4B | (4700<<16)/5000 | ✅ 已注册 |
| 87 | DO_DOWN_CH4_PARA2 | 电量/容量 | 4B | (50<<16)/10 | ✅ 已注册 |
| 88 | DO_DOWN_CH4_PARA3 | 定时期1 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 89 | DO_DOWN_CH4_PARA4 | 定时期2 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 90 | DO_DOWN_CH4_PARA5 | 免责期1 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 91 | DO_DOWN_CH4_PARA6 | 免责期2 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 92 | DO_DOWN_CH4_PARA7 | 工作模式/下电时长 | 4B | (POWER_DOWN_VOLTAGE<<16)/0 | ✅ 已注册 |
| 93 | DO_DOWN_CH5_PARA1 | 下电电压/恢复电压 | 4B | (4700<<16)/5000 | ✅ 已注册 |
| 94 | DO_DOWN_CH5_PARA2 | 电量/容量 | 4B | (50<<16)/10 | ✅ 已注册 |
| 95 | DO_DOWN_CH5_PARA3 | 定时期1 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 96 | DO_DOWN_CH5_PARA4 | 定时期2 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 97 | DO_DOWN_CH5_PARA5 | 免责期1 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 98 | DO_DOWN_CH5_PARA6 | 免责期2 | 4B | PackSchedule(0, 0, 0) | ✅ 已注册 |
| 99 | DO_DOWN_CH5_PARA7 | 工作模式/下电时长 | 4B | (POWER_DOWN_VOLTAGE<<16)/0 | ✅ 已注册 |
| 100 | DRY_CONTACT_RULE0 |  | 4B | 0 | ✅ 已注册 |
| 101 | DRY_CONTACT_RULE1 |  | 4B | 0 | ✅ 已注册 |
| 102 | DRY_CONTACT_RULE2 |  | 4B | 0 | ✅ 已注册 |
| 103 | DRY_CONTACT_RULE3 |  | 4B | 0 | ✅ 已注册 |
| 104 | DRY_CONTACT_RULE4 |  | 4B | 0 | ✅ 已注册 |
| 105 | DRY_CONTACT_RULE5 |  | 4B | 0 | ✅ 已注册 |
| 106 | DRY_CONTACT_RULE6 |  | 4B | 0 | ✅ 已注册 |
| 107 | DRY_CONTACT_RULE7 |  | 4B | 0 | ✅ 已注册 |
| 108 | DRY_CONTACT_RULE8 |  | 4B | 0 | ✅ 已注册 |
| 109 | DRY_CONTACT_RULE9 |  | 4B | 0 | ✅ 已注册 |
| 110 | DRY_CONTACT_RULE10 |  | 4B | 0 | ✅ 已注册 |
| 111 | DRY_CONTACT_RULE11 |  | 4B | 0 | ✅ 已注册 |
| 112 | DRY_CONTACT_RULE12 |  | 4B | 0 | ✅ 已注册 |
| 113 | DRY_CONTACT_RULE13 |  | 4B | 0 | ✅ 已注册 |
| 114 | DRY_CONTACT_RULE14 |  | 4B | 0 | ✅ 已注册 |
| 115 | DRY_CONTACT_RULE15 |  | 4B | 0 | ✅ 已注册 |
| 116 | DRY_CONTACT_LVL0 |  | 1B | 0 | ✅ 已注册 |
| 117 | DRY_CONTACT_LVL1 |  | 1B | 0 | ✅ 已注册 |
| 118 | DRY_CONTACT_LVL2 |  | 1B | 0 | ✅ 已注册 |
| 119 | DRY_CONTACT_LVL3 |  | 1B | 0 | ✅ 已注册 |
| 120 | DRY_CONTACT_LVL4 |  | 1B | 0 | ✅ 已注册 |
| 121 | DC_OFFSET_1_A | RN8209_1 通道A ADC偏置 | 4B | (uint32_t)calib_param_1.dc_offset_... | ✅ 已注册 |
| 122 | DC_OFFSET_1_B | RN8209_1 通道B ADC偏置 | 4B | (uint32_t)calib_param_1.dc_offset_... | ✅ 已注册 |
| 123 | DC_OFFSET_1_U | RN8209_1 通道U ADC偏置 | 4B | (uint32_t)calib_param_1.dc_offset_... | ✅ 已注册 |
| 124 | DC_OFFSET_2_A | RN8209_2 通道A ADC偏置 | 4B | (uint32_t)calib_param_2.dc_offset_... | ✅ 已注册 |
| 125 | DC_OFFSET_2_B | RN8209_2 通道B ADC偏置 | 4B | (uint32_t)calib_param_2.dc_offset_... | ✅ 已注册 |
| 126 | DC_OFFSET_2_U | RN8209_2 通道U ADC偏置 | 4B | (uint32_t)calib_param_2.dc_offset_... | ✅ 已注册 |
| 127 | RMSOS_I1_A | RN8209_1 通道A 有效值Offset (IARMSOS) | 4B | (uint32_t)(uint16_t)calib_param_1.... | ✅ 已注册 |
| 128 | RMSOS_I1_B | RN8209_1 通道B 有效值Offset (IBRMSOS) | 4B | (uint32_t)(uint16_t)calib_param_1.... | ✅ 已注册 |
| 129 | RMSOS_I2_A | RN8209_2 通道A 有效值Offset (IARMSOS) | 4B | (uint32_t)(uint16_t)calib_param_2.... | ✅ 已注册 |
| 130 | RMSOS_I2_B | RN8209_2 通道B 有效值Offset (IBRMSOS) | 4B | (uint32_t)(uint16_t)calib_param_2.... | ✅ 已注册 |
| 131 | PB_SET_EQUAL_PERIOD | 周期均充周期值(0.1天精度,默认1800=180天) | 4B | 1800 | ✅ 已注册 |
| 132 | PB_SET_AUTO_EQUAL_EN | 周期均充使能(0=禁用/1=使能,默认开启) | 4B | 1 | ✅ 已注册 |
| 134 | SYS_FACTORY_NAME0 |  | 4B | 0x4D656E74 | ✅ 已注册 |
| 135 | SYS_FACTORY_NAME1 |  | 4B | 0x6563682D | ✅ 已注册 |
| 136 | SYS_FACTORY_NAME2 |  | 4B | 0x706F7765 | ✅ 已注册 |
| 137 | SYS_FACTORY_NAME3 |  | 4B | 0x72000000 | ✅ 已注册 |
| 138 | SYS_FACTORY_NAME4 |  | 4B | 0x00000000 | ✅ 已注册 |
| 139 | NET_LOCAL_IP | 本机IP(4字节,按字节序存 {a,b,c,d} 对应 ip a.b.c.d，默认192.168.12.112) | 4B | IP4(192,168,12,112) | ✅ 已注册 |
| 140 | NET_LOCAL_MASK | 子网掩码(4字节,默认255.255.255.0) | 4B | IP4(255,255,255,0) | ✅ 已注册 |
| 141 | NET_LOCAL_GW | 默认网关(4字节,默认192.168.12.1) | 4B | IP4(192,168,12,1) | ✅ 已注册 |
| 142 | SNMP_TRAP_IP1 | admin 账户 trap 目标(默认192.168.12.115) | 4B | IP4(192,168,12,115) | ✅ 已注册 |
| 143 | SNMP_TRAP_IP2 | USER1 账户 trap 目标(默认192.168.12.116) | 4B | IP4(192,168,12,116) | ✅ 已注册 |
| 144 | SNMP_TRAP_IP3 | USER2 账户 trap 目标(默认192.168.12.117) | 4B | IP4(192,168,12,117) | ✅ 已注册 |
| 145 | SNMP_TRAP_IP4 | USER3 账户 trap 目标(默认192.168.12.118) | 4B | IP4(192,168,12,118) | ✅ 已注册 |
| 146 | SNMP_USER_EN | 默认 0x01010101（4 账户全启用） | 4B | 0x01010101 | ✅ 已注册 |
| 147 | SNMP_PW_ADM_A0 | "Admi" | 4B | 0x41646D69 | ✅ 已注册 |
| 147 | SNMP_PW_BASE | 基址（公式用） | - | - | ⚠️ 未注册 |
| 148 | SNMP_PW_ADM_A1 | "n@12" | 4B | 0x6E403132 | ✅ 已注册 |
| 149 | SNMP_PW_ADM_A2 | "3456" | 4B | 0x33343536 | ✅ 已注册 |
| 150 | SNMP_PW_ADM_P0 |  | 4B | 0x41646D69 | ✅ 已注册 |
| 151 | SNMP_PW_ADM_P1 |  | 4B | 0x6E403132 | ✅ 已注册 |
| 152 | SNMP_PW_ADM_P2 |  | 4B | 0x33343536 | ✅ 已注册 |
| 153 | SNMP_PW_U1_A0 | "User" | 4B | 0x55736572 | ✅ 已注册 |
| 154 | SNMP_PW_U1_A1 | "n@12" | 4B | 0x6E403132 | ✅ 已注册 |
| 155 | SNMP_PW_U1_A2 | "3456" | 4B | 0x33343536 | ✅ 已注册 |
| 156 | SNMP_PW_U1_P0 |  | 4B | 0x55736572 | ✅ 已注册 |
| 157 | SNMP_PW_U1_P1 |  | 4B | 0x6E403132 | ✅ 已注册 |
| 158 | SNMP_PW_U1_P2 |  | 4B | 0x33343536 | ✅ 已注册 |
| 159 | SNMP_PW_U2_A0 |  | 4B | 0x55736572 | ✅ 已注册 |
| 160 | SNMP_PW_U2_A1 |  | 4B | 0x6E403132 | ✅ 已注册 |
| 161 | SNMP_PW_U2_A2 |  | 4B | 0x33343536 | ✅ 已注册 |
| 162 | SNMP_PW_U2_P0 |  | 4B | 0x55736572 | ✅ 已注册 |
| 163 | SNMP_PW_U2_P1 |  | 4B | 0x6E403132 | ✅ 已注册 |
| 164 | SNMP_PW_U2_P2 |  | 4B | 0x33343536 | ✅ 已注册 |
| 165 | SNMP_PW_U3_A0 |  | 4B | 0x55736572 | ✅ 已注册 |
| 166 | SNMP_PW_U3_A1 |  | 4B | 0x6E403132 | ✅ 已注册 |
| 167 | SNMP_PW_U3_A2 |  | 4B | 0x33343536 | ✅ 已注册 |
| 168 | SNMP_PW_U3_P0 |  | 4B | 0x55736572 | ✅ 已注册 |
| 169 | SNMP_PW_U3_P1 |  | 4B | 0x6E403132 | ✅ 已注册 |
| 170 | SNMP_PW_U3_P2 |  | 4B | 0x33343536 | ✅ 已注册 |
| 171 | SNMP_PW_CHANGED | 默认 0x00000000（全部未改） | 4B | 0x00000000 | ✅ 已注册 |
| 172 | SNMP_V1V2C_EN | 1 字节：1=开启 v1/v2c 共存 0=仅 v3（默认 0；开启即用，无默认团体字闸门） | 4B | 0x00000000 | ✅ 已注册 |
| 173 | SNMP_COMM_RO0 | 读团体字 段1（字符 0~3，默认 "publ"） | 4B | 0x7075626C | ✅ 已注册 |
| 174 | SNMP_COMM_RO1 | 读团体字 段2（字符 4~7，默认 "ic" + 填充） | 4B | 0x69630000 | ✅ 已注册 |
| 175 | SNMP_COMM_RO2 | 读团体字 段3（字符 8~11） | 4B | 0x00000000 | ✅ 已注册 |
| 176 | SNMP_COMM_RW0 | 写团体字 段1（默认 "priv"） | 4B | 0x70726976 | ✅ 已注册 |
| 177 | SNMP_COMM_RW1 | 写团体字 段2（默认 "ate" + 填充） | 4B | 0x61746500 | ✅ 已注册 |
| 178 | SNMP_COMM_RW2 | 写团体字 段3 | 4B | 0x00000000 | ✅ 已注册 |
| 179 | SNMP_COMM_CHANGED | 默认 0x00000000（都未改） | 4B | 0x00000000 | ✅ 已注册 |

## 2. 错峰域 parafatPeak

| ID | 宏 | 名称 | 注册类型 | 默认值 | 状态 |
|---|---|---|---|---|---|
| 1 | PEAK_PARA_ENABLE | 使能(0/1) | 4B | 0 | ✅ 已注册 |
| 2 | PEAK_PARA_SAFE_SOC | 安全放电 SOC 下限(%) | 4B | 50 | ✅ 已注册 |
| 3 | PEAK_PARA_SAFE_VOLT | 安全放电电压(0.01V) | 4B | 4600 | ✅ 已注册 |
| 4 | PEAK_PARA_PRICE_PEAK | 尖峰电价(分/kWh) | 4B | 120 | ✅ 已注册 |
| 5 | PEAK_PARA_PRICE_HIGH | 高峰电价(分/kWh) | 4B | 90 | ✅ 已注册 |
| 6 | PEAK_PARA_PRICE_FLAT | 平段电价(分/kWh) | 4B | 60 | ✅ 已注册 |
| 7 | PEAK_PARA_PRICE_VALLEY | 低谷电价(分/kWh) | 4B | 30 | ✅ 已注册 |
| 8 | PEAK_PARA_ACTIVE_SCHED | 当前编辑的时间表(0~4) | 4B | 0 | ✅ 已注册 |

> 时段表：`PEAK_SCHED_SLOT(s,h) = 100 + s*25 + h`（s=0~4, h=0~23）、`PEAK_SCHED_DATE(s) = 100 + s*25 + 24`，
> 均为宏函数形式，共 5×25 = 125 个 ID（100~224），注册默认值 0 / 全年。

## 3. 配电域 parafatPdu（12 路 × 15 槽 = 180 个 ID）

`PduParaId(u, slot) = 1 + u*15 + slot`（u = 0~11，slot = 0~14）

| 槽 | 内容 | 默认值 |
|---|---|---|
| A | 下电电压(高16) + 下电时间(低16) | 4700 / 120 |
| B | 4×1B：下电类型 / 上电授权 / 单元名称 / 下电使能 | 0x01010101 |
| C | 截止日期：年(高16) + 月(1B) + 日(1B) | 29991231 |
| D | 过流保护阈值(高16) + 恢复电压(低16) | 6300 / 5000 |
| G | 备电电量(高24) + 用途(低8) | (100<<8) |
| T0~T4 | 定时下电 5 段：使能1B + 起始11位 + 时长11位 | 0 |
| F0~F4 | 免责下电 5 段：同上 | 0 |

## 3. 统计

| 项 | 值 |
|---|---|
| 主域宏定义 | 172 |
| 错峰域宏定义 | 8 |
| 注册条目（含配电域循环） | 178 |
| 注册类型 4B / 2B / 1B | 173 / 0 / 5 |
| ⚠️ 定义了未注册 | 2 个：ALARM_EN(40)、SNMP_PW_BASE(147) |
| 是否被读写 | 见同目录 `PARA_ID_INDEX.md`（注意其中数组/算术偏移访问的盲区说明） |

