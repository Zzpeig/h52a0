# 参数 ID 读写代码位置索引

> 本文件由同目录 `gen_para_index.ps1` **自动生成**，请勿手工编辑。
> 生成方式：全仓扫描 `setPara` / `getPara` / `paraOpLog_Write` 调用点（已排除未编译的 `*_m.*` 备份文件）；每项最多列 4 处，超出以 `...(+N)` 省略。
> 行号为生成时刻快照，源码改动后请重新运行脚本刷新。
> 配套文档：`PARA_ID_LIST.md`（参数 ID 清单，同目录）
>
> 刷新命令（工程根目录执行）：
>
> ```powershell
> powershell -ExecutionPolicy Bypass -File docs\gen_para_list.ps1    # 刷新数据表
> powershell -ExecutionPolicy Bypass -File docs\gen_para_index.ps1   # 刷新读写索引
> ```

## 8.1 主参数域 parafat（ID 1~138）

> 特别注意 ID 3/4/7/8/13/14/17/18/19/20 —— 它们**有读写调用（`FunCallBacK.cpp`）但未注册**，
> 实际 `getPara` 恒失败、`setPara` 永不执行（静默失效），详见 `PARA_ID_LIST.md` 第 5 节问题 #1。
>
> ⚠️ **本表只反映「宏名直接出现在调用点」的情形**。以下参数通过**数组或 ID 算术偏移**间接访问，本表会显示为 `-`，不代表无读写：
> - 下电参数 `DO_DOWN_CH*_PARA1~7`：经 `ChannelParamTable[通道][0~6]` 表 + `DoConfig.cpp` 的 `p[pIdx]` 访问
> - 干接点规则 `DRY_CONTACT_RULE0~15`：`DRY_CONTACT_RULE0 + rule`（`MenuActive.cpp`）
> - 干接点电平 `DRY_CONTACT_LVL0~4`：`DRY_CONTACT_LVL0 + ch`（`MenuActive.cpp`）
> - 厂家名称 `SYS_FACTORY_NAME0~4`：`SYS_FACTORY_NAME0 + g`（`InitAllFunAndPara.cpp`）
> - 错峰电价 `PEAK_PARA_PRICE_*`：`PEAK_PARA_PRICE_PEAK + i`（`PeakShavingManager.cpp`）

| ID | 宏 | 写入 `setPara` | 读取 `getPara` | 手写日志 `paraOpLog_Write` |
|---|---|---|---|---|
| 1 | K_I1_A | FunCallBacK.cpp:145, InitAllFunAndPara.cpp:1052 | FunCallBacK.cpp:143, InitAllFunAndPara.cpp:1003 | - |
| 2 | K_I1_NA | FunCallBacK.cpp:154, InitAllFunAndPara.cpp:1053 | FunCallBacK.cpp:152, InitAllFunAndPara.cpp:1004 | - |
| 3 | K_I1_B | FunCallBacK.cpp:164 | FunCallBacK.cpp:162, InitAllFunAndPara.cpp:1014 | - |
| 4 | K_I1_NB | FunCallBacK.cpp:172 | FunCallBacK.cpp:170, InitAllFunAndPara.cpp:1016 | - |
| 5 | ZERO_I1_A | FunCallBacK.cpp:149 | FunCallBacK.cpp:147, InitAllFunAndPara.cpp:1006 | - |
| 6 | ZERO_I1_NA | FunCallBacK.cpp:158 | FunCallBacK.cpp:156, InitAllFunAndPara.cpp:1007 | - |
| 7 | ZERO_I1_B | FunCallBacK.cpp:168 | FunCallBacK.cpp:166, InitAllFunAndPara.cpp:1015 | - |
| 8 | ZERO_I1_NB | FunCallBacK.cpp:176 | FunCallBacK.cpp:174, InitAllFunAndPara.cpp:1017 | - |
| 9 | K_U1 | FunCallBacK.cpp:186, InitAllFunAndPara.cpp:1054 | FunCallBacK.cpp:184, InitAllFunAndPara.cpp:1005 | - |
| 10 | ZERO_U1 | FunCallBacK.cpp:190 | FunCallBacK.cpp:188, InitAllFunAndPara.cpp:1008 | - |
| 11 | K_I2_A | FunCallBacK.cpp:223, InitAllFunAndPara.cpp:1062 | FunCallBacK.cpp:221, InitAllFunAndPara.cpp:1009 | - |
| 12 | K_I2_NA | FunCallBacK.cpp:231, InitAllFunAndPara.cpp:1063 | FunCallBacK.cpp:229, InitAllFunAndPara.cpp:1010 | - |
| 13 | K_I2_B | FunCallBacK.cpp:240 | FunCallBacK.cpp:238, InitAllFunAndPara.cpp:1018 | - |
| 14 | K_I2_NB | FunCallBacK.cpp:248 | FunCallBacK.cpp:246, InitAllFunAndPara.cpp:1020 | - |
| 15 | ZERO_I2_A | FunCallBacK.cpp:227 | FunCallBacK.cpp:225, InitAllFunAndPara.cpp:1011 | - |
| 16 | ZERO_I2_NA | FunCallBacK.cpp:235 | FunCallBacK.cpp:233, InitAllFunAndPara.cpp:1012 | - |
| 17 | ZERO_I2_B | FunCallBacK.cpp:244 | FunCallBacK.cpp:242, InitAllFunAndPara.cpp:1019 | - |
| 18 | ZERO_I2_NB | FunCallBacK.cpp:252 | FunCallBacK.cpp:250, InitAllFunAndPara.cpp:1021 | - |
| 19 | K_U2 | FunCallBacK.cpp:258 | FunCallBacK.cpp:256, InitAllFunAndPara.cpp:1022 | - |
| 20 | ZERO_U2 | FunCallBacK.cpp:262 | FunCallBacK.cpp:260, InitAllFunAndPara.cpp:1023 | - |
| 21 | PB_EN_PARA | PbBatteryManager.cpp:1925, PbBatteryManager.cpp:1933, PbBatteryManager.cpp:1941, PbBatteryManager.cpp:1948 | PbBatteryManager.cpp:1689 | - |
| 22 | PB_SET_THD | PbBatteryManager.cpp:1736, PbBatteryManager.cpp:1981, PbBatteryManager.cpp:1990 | PbBatteryManager.cpp:1721 | - |
| 23 | PB_SET_DELAY | PbBatteryManager.cpp:1999, PbBatteryManager.cpp:2008, PbBatteryManager.cpp:2015, PbBatteryManager.cpp:2022 | PbBatteryManager.cpp:1743 | - |
| 24 | PB_RATE_CAP | PbBatteryManager.cpp:2038, PbBatteryManager.cpp:2052, PbBatteryManager.cpp:2066, PbBatteryManager.cpp:2080 | PbBatteryManager.cpp:1670 | - |
| 25 | PB_CUR_EN | PbBatteryManager.cpp:2089, PbBatteryManager.cpp:2096, PbBatteryManager.cpp:2103, PbBatteryManager.cpp:2110 | PbBatteryManager.cpp:1643 | - |
| 26 | PB_CUR_RANGE | PbBatteryManager.cpp:2119, PbBatteryManager.cpp:2126, PbBatteryManager.cpp:2133, PbBatteryManager.cpp:2140 | PbBatteryManager.cpp:1660 | - |
| 27 | PB_FLOAT_EQUAL | PbBatteryManager.cpp:2151, PbBatteryManager.cpp:2160 | PbBatteryManager.cpp:1620 | - |
| 28 | PB_TEST_LOW | PbBatteryManager.cpp:2169, PbBatteryManager.cpp:2176 | PbBatteryManager.cpp:1630 | - |
| 29 | ALARM_PRIO_DEV_AC | - | - | - |
| 30 | ALARM_PRIO_DEV_DC | - | - | - |
| 31 | ALARM_PRIO_DEV_BATTERY | - | - | - |
| 32 | ALARM_PRIO_DEV_MODULE | - | - | - |
| 33 | ALARM_PRIO_DEV_MONITOR | - | - | - |
| 34 | ALARM_PRIO_DEV_SWITCH | - | - | - |
| 35 | AC_VOLT_THD | AlarmConfig.cpp:896, AlarmConfig.cpp:897 | AlarmConfig.cpp:273, AlarmConfig.cpp:978, AlarmConfig.cpp:985 | - |
| 36 | AC_FRQ_THD | AlarmConfig.cpp:899, AlarmConfig.cpp:900 | AlarmConfig.cpp:279, AlarmConfig.cpp:993, AlarmConfig.cpp:1000 | - |
| 37 | TEMP_THD | AlarmConfig.cpp:902, AlarmConfig.cpp:903 | AlarmConfig.cpp:285, AlarmConfig.cpp:1008, AlarmConfig.cpp:1015 | - |
| 38 | HUMI_THD | AlarmConfig.cpp:905, AlarmConfig.cpp:906 | AlarmConfig.cpp:292, AlarmConfig.cpp:1022, AlarmConfig.cpp:1029 | - |
| 39 | DC_VOLT_THD | AlarmConfig.cpp:908, AlarmConfig.cpp:909 | AlarmConfig.cpp:298, AlarmConfig.cpp:1038, AlarmConfig.cpp:1045 | - |
| 40 | ALARM_EN | AlarmConfig.cpp:914 | AlarmConfig.cpp:1054 | - |
| 41 | DI_MODE_CONFIG | AlarmConfig.cpp:924 | AlarmConfig.cpp:305, AlarmConfig.cpp:920, AlarmConfig.cpp:1065 | - |
| 42 | DI_ALARM_TYPE1 | - | AlarmConfig.cpp:312, AlarmConfig.cpp:1078 | - |
| 43 | DI_ALARM_TYPE2 | - | AlarmConfig.cpp:317, AlarmConfig.cpp:1084 | - |
| 44 | DI_ALARM_TYPE3 | - | AlarmConfig.cpp:322, AlarmConfig.cpp:1090 | - |
| 45 | DO_DOWN_CH1_PARA1 | - | - | - |
| 46 | DO_DOWN_CH1_PARA2 | - | - | - |
| 47 | DO_DOWN_CH1_PARA3 | - | - | - |
| 48 | DO_DOWN_CH1_PARA4 | - | - | - |
| 49 | DO_DOWN_CH1_PARA5 | - | - | - |
| 50 | DO_DOWN_CH1_PARA6 | - | - | - |
| 51 | DO_DOWN_CH1_PARA7 | - | - | - |
| 52 | DO_DOWN_CH2_PARA1 | - | - | - |
| 53 | DO_DOWN_CH2_PARA2 | - | - | - |
| 54 | DO_DOWN_CH2_PARA3 | - | - | - |
| 55 | DO_DOWN_CH2_PARA4 | - | - | - |
| 56 | DO_DOWN_CH2_PARA5 | - | - | - |
| 57 | DO_DOWN_CH2_PARA6 | - | - | - |
| 58 | DO_DOWN_CH2_PARA7 | - | - | - |
| 59 | PASS_WORD_FLASH | MenuActive.cpp:153 | InitAllFunAndPara.cpp:925 | - |
| 60 | PARA_RUNMON_EN | RunMon.cpp:373 | RunMon.cpp:351 | - |
| 61 | PARA_EVENTMON_EN | RunMon.cpp:381 | RunMon.cpp:355 | - |
| 62 | PARA_RUNMON_INTERVAL_S | RunMon.cpp:423, MenuActive.cpp:1624 | RunMon.cpp:362 | - |
| 63 | DO_BATT_DOWN_CH | DoConfig.cpp:240 | DoConfig.cpp:226 | - |
| 64 | NET_TCP_ENABLE | MenuActive.cpp:2636 | InitAllFunAndPara.cpp:933 | - |
| 65 | NET_TCP_IP | MenuActive.cpp:2651 | InitAllFunAndPara.cpp:934 | - |
| 66 | NET_TCP_PORT | MenuActive.cpp:2642 | InitAllFunAndPara.cpp:935 | - |
| 67 | SLEEP_RATIO | MenuActive.cpp:3223, MenuActive.cpp:3230 | canruleln.cpp:1232, MenuItem.cpp:800, MenuActive.cpp:3256 | - |
| 68 | SLEEP_TIME | MenuActive.cpp:3235, MenuActive.cpp:3240, Ydt1363Version22.cpp:653, Ydt1363Version30.cpp:857 | canruleln.cpp:1238, MenuItem.cpp:805, MenuActive.cpp:3261, Ydt1363Version22.cpp:587 ...(+1) | - |
| 69 | SLEEP_EN_MIN | MenuActive.cpp:3211, MenuActive.cpp:3216, Ydt1363Version22.cpp:637, Ydt1363Version22.cpp:645 ...(+2) | canruleln.cpp:1226, MenuItem.cpp:795, MenuActive.cpp:3251, Ydt1363Version22.cpp:576 ...(+4) | - |
| 70 | MODULE_POWER_AB | MenuActive.cpp:3304, MenuActive.cpp:3315 | canruleln.cpp:1121, MenuItem.cpp:839, MenuActive.cpp:3343 | - |
| 71 | MODULE_C_FAC_EFF | MenuActive.cpp:3280, MenuActive.cpp:3293, MenuActive.cpp:3326 | canruleln.cpp:1095, canruleln.cpp:1125, MenuItem.cpp:833, MenuActive.cpp:3337 | - |
| 79 | DO_DOWN_CH3_PARA1 | - | - | - |
| 80 | DO_DOWN_CH3_PARA2 | - | - | - |
| 81 | DO_DOWN_CH3_PARA3 | - | - | - |
| 82 | DO_DOWN_CH3_PARA4 | - | - | - |
| 83 | DO_DOWN_CH3_PARA5 | - | - | - |
| 84 | DO_DOWN_CH3_PARA6 | - | - | - |
| 85 | DO_DOWN_CH3_PARA7 | - | - | - |
| 86 | DO_DOWN_CH4_PARA1 | - | - | - |
| 87 | DO_DOWN_CH4_PARA2 | - | - | - |
| 88 | DO_DOWN_CH4_PARA3 | - | - | - |
| 89 | DO_DOWN_CH4_PARA4 | - | - | - |
| 90 | DO_DOWN_CH4_PARA5 | - | - | - |
| 91 | DO_DOWN_CH4_PARA6 | - | - | - |
| 92 | DO_DOWN_CH4_PARA7 | - | - | - |
| 93 | DO_DOWN_CH5_PARA1 | - | - | - |
| 94 | DO_DOWN_CH5_PARA2 | - | - | - |
| 95 | DO_DOWN_CH5_PARA3 | - | - | - |
| 96 | DO_DOWN_CH5_PARA4 | - | - | - |
| 97 | DO_DOWN_CH5_PARA5 | - | - | - |
| 98 | DO_DOWN_CH5_PARA6 | - | - | - |
| 99 | DO_DOWN_CH5_PARA7 | - | - | - |
| 100 | DRY_CONTACT_RULE0 | - | - | - |
| 101 | DRY_CONTACT_RULE1 | - | - | - |
| 102 | DRY_CONTACT_RULE2 | - | - | - |
| 103 | DRY_CONTACT_RULE3 | - | - | - |
| 104 | DRY_CONTACT_RULE4 | - | - | - |
| 105 | DRY_CONTACT_RULE5 | - | - | - |
| 106 | DRY_CONTACT_RULE6 | - | - | - |
| 107 | DRY_CONTACT_RULE7 | - | - | - |
| 108 | DRY_CONTACT_RULE8 | - | - | - |
| 109 | DRY_CONTACT_RULE9 | - | - | - |
| 110 | DRY_CONTACT_RULE10 | - | - | - |
| 111 | DRY_CONTACT_RULE11 | - | - | - |
| 112 | DRY_CONTACT_RULE12 | - | - | - |
| 113 | DRY_CONTACT_RULE13 | - | - | - |
| 114 | DRY_CONTACT_RULE14 | - | - | - |
| 115 | DRY_CONTACT_RULE15 | - | - | - |
| 116 | DRY_CONTACT_LVL0 | - | - | - |
| 117 | DRY_CONTACT_LVL1 | - | - | - |
| 118 | DRY_CONTACT_LVL2 | - | - | - |
| 119 | DRY_CONTACT_LVL3 | - | - | - |
| 120 | DRY_CONTACT_LVL4 | - | - | - |
| 121 | DC_OFFSET_1_A | FunCallBacK.cpp:195 | FunCallBacK.cpp:193, InitAllFunAndPara.cpp:1026 | - |
| 122 | DC_OFFSET_1_B | FunCallBacK.cpp:199 | FunCallBacK.cpp:197, InitAllFunAndPara.cpp:1027 | - |
| 123 | DC_OFFSET_1_U | FunCallBacK.cpp:203 | FunCallBacK.cpp:201, InitAllFunAndPara.cpp:1028 | - |
| 124 | DC_OFFSET_2_A | FunCallBacK.cpp:267 | FunCallBacK.cpp:265, InitAllFunAndPara.cpp:1029 | - |
| 125 | DC_OFFSET_2_B | FunCallBacK.cpp:271 | FunCallBacK.cpp:269, InitAllFunAndPara.cpp:1030 | - |
| 126 | DC_OFFSET_2_U | FunCallBacK.cpp:275 | FunCallBacK.cpp:273, InitAllFunAndPara.cpp:1031 | - |
| 127 | RMSOS_I1_A | FunCallBacK.cpp:207 | FunCallBacK.cpp:206, InitAllFunAndPara.cpp:1035 | - |
| 128 | RMSOS_I1_B | FunCallBacK.cpp:210 | FunCallBacK.cpp:209, InitAllFunAndPara.cpp:1036 | - |
| 129 | RMSOS_I2_A | FunCallBacK.cpp:279 | FunCallBacK.cpp:278, InitAllFunAndPara.cpp:1037 | - |
| 130 | RMSOS_I2_B | FunCallBacK.cpp:282 | FunCallBacK.cpp:281, InitAllFunAndPara.cpp:1038 | - |
| 131 | PB_SET_EQUAL_PERIOD | PbBatteryManager.cpp:1967, Ydt1363Version22.cpp:672, Ydt1363Version30.cpp:904 | PbBatteryManager.cpp:1705, Ydt1363Version22.cpp:602, Ydt1363Version30.cpp:794 | - |
| 132 | PB_SET_AUTO_EQUAL_EN | PbBatteryManager.cpp:1955 | PbBatteryManager.cpp:1698 | - |
| 134 | SYS_FACTORY_NAME0 | - | - | - |
| 135 | SYS_FACTORY_NAME1 | - | - | - |
| 136 | SYS_FACTORY_NAME2 | - | - | - |
| 137 | SYS_FACTORY_NAME3 | - | - | - |
| 138 | SYS_FACTORY_NAME4 | - | - | - |
| 139 | NET_LOCAL_IP | MenuActive.cpp:2678 | InitAllFunAndPara.cpp:945 | - |
| 140 | NET_LOCAL_MASK | MenuActive.cpp:2684 | InitAllFunAndPara.cpp:946 | - |
| 141 | NET_LOCAL_GW | MenuActive.cpp:2690 | InitAllFunAndPara.cpp:947 | - |
| 142 | SNMP_TRAP_IP1 | - | - | - |
| 143 | SNMP_TRAP_IP2 | - | - | - |
| 144 | SNMP_TRAP_IP3 | - | - | - |
| 145 | SNMP_TRAP_IP4 | - | - | - |
| 146 | SNMP_USER_EN | SnmpTask.cpp:394, allpara.h:208 | SnmpTask.cpp:247 | - |
| 147 | SNMP_PW_ADM_A0 | - | - | - |
| 147 | SNMP_PW_BASE | - | - | - |
| 148 | SNMP_PW_ADM_A1 | - | - | - |
| 149 | SNMP_PW_ADM_A2 | - | - | - |
| 150 | SNMP_PW_ADM_P0 | - | - | - |
| 151 | SNMP_PW_ADM_P1 | - | - | - |
| 152 | SNMP_PW_ADM_P2 | - | - | - |
| 153 | SNMP_PW_U1_A0 | - | - | - |
| 154 | SNMP_PW_U1_A1 | - | - | - |
| 155 | SNMP_PW_U1_A2 | - | - | - |
| 156 | SNMP_PW_U1_P0 | - | - | - |
| 157 | SNMP_PW_U1_P1 | - | - | - |
| 158 | SNMP_PW_U1_P2 | - | - | - |
| 159 | SNMP_PW_U2_A0 | - | - | - |
| 160 | SNMP_PW_U2_A1 | - | - | - |
| 161 | SNMP_PW_U2_A2 | - | - | - |
| 162 | SNMP_PW_U2_P0 | - | - | - |
| 163 | SNMP_PW_U2_P1 | - | - | - |
| 164 | SNMP_PW_U2_P2 | - | - | - |
| 165 | SNMP_PW_U3_A0 | - | - | - |
| 166 | SNMP_PW_U3_A1 | - | - | - |
| 167 | SNMP_PW_U3_A2 | - | - | - |
| 168 | SNMP_PW_U3_P0 | - | - | - |
| 169 | SNMP_PW_U3_P1 | - | - | - |
| 170 | SNMP_PW_U3_P2 | - | - | - |
| 171 | SNMP_PW_CHANGED | SnmpTask.cpp:454 | SnmpTask.cpp:417, SnmpTask.cpp:452 | - |
| 172 | SNMP_V1V2C_EN | SnmpTask.cpp:558 | SnmpTask.cpp:350 | MenuActive.cpp:3190 |
| 173 | SNMP_COMM_RO0 | - | - | - |
| 174 | SNMP_COMM_RO1 | - | - | - |
| 175 | SNMP_COMM_RO2 | - | - | - |
| 176 | SNMP_COMM_RW0 | - | - | - |
| 177 | SNMP_COMM_RW1 | - | - | - |
| 178 | SNMP_COMM_RW2 | - | - | - |
| 179 | SNMP_COMM_CHANGED | SnmpTask.cpp:536 | SnmpTask.cpp:492, SnmpTask.cpp:534 | - |

## 8.2 错峰域 parafatPeak

> 注：`PEAK_PARA_PRICE_PEAK`~`VALLEY`（ID 4~7）与时段表采用 **ID 算术偏移**访问，本表按宏名精确匹配无法捕获，实际读写见 `User/PeakShavingManager.cpp`：
> - 读电价：`:23` `uint16_t id = PEAK_PARA_PRICE_PEAK + i;`
> - 写电价：`:211` `parafatPeak.setPara(PEAK_PARA_PRICE_PEAK + idx, v, 0, 4);`
> - 时段表：`PEAK_SCHED_SLOT(s,h)` / `PEAK_SCHED_DATE(s)` 亦为宏函数形式（100 + s*25 + …）

| ID | 宏 | 写入 `setPara` | 读取 `getPara` |
|---|---|---|---|
| 1 | PEAK_PARA_ENABLE | PeakShavingManager.cpp:191 | PeakShavingManager.cpp:13 |
| 2 | PEAK_PARA_SAFE_SOC | PeakShavingManager.cpp:200 | PeakShavingManager.cpp:16 |
| 3 | PEAK_PARA_SAFE_VOLT | PeakShavingManager.cpp:205 | PeakShavingManager.cpp:19 |
| 4 | PEAK_PARA_PRICE_PEAK | - | - |
| 5 | PEAK_PARA_PRICE_HIGH | - | - |
| 6 | PEAK_PARA_PRICE_FLAT | - | - |
| 7 | PEAK_PARA_PRICE_VALLEY | - | - |
| 8 | PEAK_PARA_ACTIVE_SCHED | PeakShavingManager.cpp:217 | PeakShavingManager.cpp:28 |

## 8.3 配电域 parafatPdu（12 路 × 15 槽，ID 由 `PduParaId(u, slot) = 1 + u*15 + slot` 运行时计算）

- `User/PowerDistribution/PowerDistributionUnit.cpp`：字段级读写 flushByte / flushHalf / flushSlotQuiet / pduOpLog
- `User/PowerDistribution/PduParamDef.h`：15 个槽位与 ID 映射定义
- `User/InitAllFunAndPara.cpp`：12 路 × 15 槽注册

