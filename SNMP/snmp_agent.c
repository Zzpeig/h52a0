#include "snmp_agent.h"
/* 下移：本文件（工程侧 MIB 业务实现）用到 AcData/ModuleData/gmoduleAC/gRecData/gPvData，
   故自行包含工程头；snmp_agent.h 已不再依赖 GeneralData.h，以保持核心库头级零工程依赖。 */
#include "BSP/GeneralData.h"

/* ---------------------------------------------------------------------------
 * 占位/无此项标志（N5 修复）
 * ---------------------------------------------------------------------------
 * 用于"对象在 MIB 中存在，但本硬件没有这一路测量"的占位点，例如：
 *   - psTemperature3 / psTemperature4：本工程只有 2 路温度采样（tempVal[2]）
 * 取值刻意选为明显超出任何真实量程的值，便于 NMS 建点时识别并跳过：
 *   温度按 0.01℃ 计，-32768 即 -327.68℃，现实中不可能出现。
 * 对比修复前的固定 2500（= 25.00℃）——那会被 NMS 当成一个"正常温度"而误建点。
 * 注意：该值只用于真正的占位点，不得用于任何有真实数据源的对象。
 * ------------------------------------------------------------------------- */
#define SNMP_VALUE_NOT_AVAILABLE   (-32768)


// 说明：原来此处有 5 个 ident_* 静态变量（ident_model / ident_sw_version /
// ident_site_name / ident_snmp_version / ident_rect_total_power），
// 但 IdentGet() 直接返回字面量、从不引用它们，属于遗留死变量
// （编译告警 #177-D "declared but never referenced"），已删除。
// 厂商 Ident 分支实测可用：GET 1.3.6.1.4.1.61739.1.1.1.1 -> "H52A0"


// ----------- 分发数组 -----------
const SnmpGlobalNode g_snmp_node_list[] =
{
    {NODE_SCALAR, SNMP_IDENT,        9},   /* N29：叶子 5 → 9（6~9 = 看门狗/心跳诊断 ? 只读 ?）*/
    /* N9/N10：系统分支 6 → 9 个叶子（纯追加：7/8 = 在线整流/光伏模块数，9 = 设备健康位图） */
    {NODE_SCALAR, SNMP_SYSTEM,       9},
    {NODE_SCALAR, SNMP_BATTERY,     15},
    {NODE_SCALAR, SNMP_INPUT,        3},
    {NODE_SCALAR, SNMP_TEMPERATURE,  5},
    /* N31：SNMP 编码诊断分支（只读）。叶1 = 编码长度自检计数 mib_vb_len_mismatch
       （正常恒 0；>0 表示预计算长度与实际编码长度不一致，见 mib.c）。
       OID: 1.3.6.1.4.1.61739.6.1.1.1 */
    {NODE_SCALAR, SNMP_DIAG,        1},
    /* N8：整流表 / 光伏表 7 → 8 列（纯追加列 8 = 槽位/行号，供 INDEX 引用）。
       已有列 1~7 的 OID 与语义均不变 ? 已建点的 NMS 不受影响。 */
    {NODE_TABLE,  SNMP_RECTIFIER_TABLE, 8, 16},
    {NODE_TABLE,  SNMP_PV_TABLE,        8, 16},
		/* N7：告警历史表由 2 列扩到 9 列、行数 16 → 64（纯追加，列 1/2 语义不变）：
		   1=alarmIndex 2=alarmHistory(文本) 3=alarmTime 4=alarmSeverity 5=alarmMainType
		   6=alarmSecondType 7=alarmIsRecover 8=alarmValue 9=alarmRecordSeq */
		{NODE_TABLE,  SNMP_ALARM_TABLE,     9, 64},
		
};
const int g_snmp_node_cnt = sizeof(g_snmp_node_list)/sizeof(g_snmp_node_list[0]);

/* ? N29：看门狗/心跳诊断的取值入口（定义于 User/freertos_demo.cpp ? extern "C" ?）
   out4[0] = 卡死任务位图（0=健康 ?；单一位=该任务停止推进 ?；0xFFFF=喂狗任务被饿死 ?）
   out4[1] = 喂狗成功次数（约 2 Hz ? 证明喂狗任务在跑 ?）
   out4[2] = 疑似卡死次数（? >0 = 发生过"任务停止推进"? 已触发看门狗复位 ?）
   out4[3] = 喂狗任务自身被饿死次数 ? */
extern void wdg_diag_get(unsigned int *out4);

/* N31：暴露 mib.c 中的 varbind 长度自检计数，使其可被 SNMP 远程读取（诊断分支 6）。
   正常恒为 0；>0 表示"长度预计算 != 实际编码"，即编码路径存在 bug（见 mib.c）。*/
extern unsigned int mib_vb_len_mismatch;

// ================== Ident ==================
RetType IdentGet(int leaf, void **data, int *len)
{    static int num = 0;  // 必须 static，不能是局部变量！
     if(len != NULL)
    {
        *len = 0;
    }
    switch(leaf)
    {
        case 1:
            *data = (char *)"H52A0";
            if(len) *len = sizeof("H52A0") - 1;
            return RET_STRING;
        case 2:
            *data = (char *)"V1.0.0";
            if(len) *len = sizeof("V1.0.0") - 1;
            return RET_STRING;
        case 3:
            *data = (char *)"SiteA";
            if(len) *len = sizeof("SiteA") - 1;
            return RET_STRING;
        case 4:
            /* N18：原返回字符串 "SNMPv3" ?，而 MIB 原声明的 SYNTAX 是 Integer32 ?
               （类型不匹配 ? NMS 侧无法把该点正确映射）。
               现按 MIB 的语义改为**整数枚举**：3 = v3 ?（本机只接受 v3，见 N1 ?）。
               MIB 侧同步为：SYNTAX INTEGER { v1(1), v2c(2), v3(3) } ?
               ? 仍复用上面的 static num（case 5 也用同一变量 ? 与既有写法一致 ?）。 */
            num = 3;                    /* 3 = SNMPv3 */
            *data = &num;
            return RET_INT;
        case 5:
            num = 12000;
            *data = &num;
            return RET_INT;
        /* ? N29：看门狗/心跳诊断（只读 ? 现场用普通 SNMP 工具即可体检、不必接 J-Link ?）
           OID：1.3.6.1.4.1.61739.1.1.1.6 ~ .9 ? */
        case 6:
        case 7:
        case 8:
        case 9:
        {
            unsigned int diag[4];
            wdg_diag_get(diag);              /* 每次读刷新 ? */
            num = (int)diag[leaf - 6];
            *data = &num;
            return RET_INT;
        }
        default:
            num = 0;
            *data = &num;
            return RET_INT;
    }
}

int IdentSet(int leaf, int val)
{
     return -1; 
}




// ================== System ==================
RetType SystemGet(int leaf, void **data, int *len)
{
    	  static int num = 0;  // 必须 static，不能是局部变量！
      switch(leaf)
    {
        /* 系统未恢复告警总数：0 = 无告警（正常），N>0 = 当前有 N 条未恢复告警。
           修复前恒返回 0，NMS 建点后会永久显示"设备正常"，无法反映真实告警。 */
        case 1: num = SnmpGetActiveAlarmCount(); break;
        case 2: num = BattVolt; break;
        case 3: num = GetLoadCurr(); break;
        case 4: num =  GetTotalBattCurr(); break;
        case 5: num =  SnmpGetBattStatus(); break;
			  case 6: num =  snmpGetBattSoc(); break;
        /* N9：在线模块数聚合（避免 NMS 遍历到空值才知道有几台模块在线）。
           口径与 YD/T1363 ydtE1A1() 完全一致（通信正常位图计数）? 两路上报同源。 */
        case 7: num = SnmpGetRectOnlineCount(); break;   /* 在线整流模块数 0..16 */
        case 8: num = SnmpGetPvOnlineCount();   break;   /* 在线光伏模块数 0..16 */
        /* N10：设备健康聚合位图 —— 0 = 健康；非 0 各位表示一类异常（位定义见 MIB
           deviceHealthStatus 的 DESCRIPTION）。NMS 只读这一个点即可决定是否关注，
           不必拉几十个点。 */
        case 9: num = SnmpGetDeviceHealthStatus(); break;
        default: num = 0; break;
    }
		    *data = &num;    // 直接传 int 地址
    return RET_INT;
}

int SystemSet(int leaf, int val)
{
     return -1; 
}


// ================== Battery ==================
RetType BattGet(int leaf, void **data, int *len)
{
	  static int num = 0;  // 必须 static，不能是局部变量！
      switch(leaf)
    {
        case 1: num = showBatt1 + showBatt2; break;//总电池电流
        case 2: num = showBatt1; break;//电池电流1
        case 3: num = showBatt2; break;//电池电流2
        case 4: num = * (uint16_t*) SnmpGetBattPara(SetBattRateCap1); break;//电池容量1
        case 5: num = * (uint16_t*)SnmpGetBattPara(SetBattRateCap2); break;//电池容量2
        case 6:  num = * (uint16_t*)SnmpGetBattPara(SetBattFloatVolt); break;//浮充电压
				case 7:  num = * (uint16_t*)SnmpGetBattPara(SetBattEqualVolt); break;//均充电压
			  case 8:  num = * (uint8_t*)SnmpGetBattPara(SetAutoEqualEn); break;//均充使能
			  case 9:  num = * (uint8_t*)SnmpGetBattPara(SetEqualStartCoef); break;//进入均充电流阀值 
			  case 10:  num = * (uint8_t*)SnmpGetBattPara(SetEqualExitCoef); break;//退出均充电流阀值 
			  case 11:  num = (* (uint32_t*)SnmpGetBattPara(SetEqualExitDuration))/DELAY_SCALE; break;//退出均充延时
			  case 12:  num = (* (uint32_t*)SnmpGetBattPara(SetEqualExitMaxDuration))/DELAY_SCALE; break;//最大均充时间
			  case 13:  num = (* (uint32_t*)SnmpGetBattPara(SetFloatLockDuration))/DELAY_SCALE; break;//浮充锁定时长
			  case 14:  num = * (uint16_t*)SnmpGetBattPara(SetBattTestVolt); break;
			  case 15:  num = (* (uint32_t*)SnmpGetBattPara(SetBattTestDuration))/DELAY_SCALE; break;//测试周期
			
        default: num = 0; break;
    }
		    *data = &num;    // 直接传 int 地址
    return RET_INT;

}

int BattSet(int leaf, int val)
{    
	
      switch(leaf)
    {
        case 4: SnmpSetBattPara(SetBattRateCap1,val); break;//电池容量1
        case 5: SnmpSetBattPara(SetBattRateCap2,val); break;//电池容量2
        case 6: SnmpSetBattPara(SetBattFloatVolt,val); break;//浮充电压
				case 7: SnmpSetBattPara(SetBattEqualVolt,val); break;//均充电压
			  case 8: SnmpSetBattPara(SetAutoEqualEn,val); break;//均充使能
			  case 9:  SnmpSetBattPara(SetEqualStartCoef,val); break;//进入均充电流阀值 
			  case 10: SnmpSetBattPara(SetEqualExitCoef,val); break;//退出均充电流阀值 
			  case 11: SnmpSetBattPara(SetEqualExitDuration,val); break;//退出均充延时
			  case 12: SnmpSetBattPara(SetEqualExitMaxDuration,val); break;//最大均充时间
			  case 13: SnmpSetBattPara(SetFloatLockDuration,val); break;//浮充锁定时长
			  case 14: SnmpSetBattPara(SetBattTestVolt,val); break;
			  case 15: SnmpSetBattPara(SetBattTestDuration,val); break;//测试周期
        default:  return -1; ;
    }
    return 0;

}

// ================== Temp ==================
RetType TempGet(int leaf, void **data, int *len)
{
	  static int num = 0;  // 必须 static，不能是局部变量！
	  switch(leaf)
    {
        /* N6：传感器故障时返回哨兵（与 tempVal 的占位值 2500 区分开），
           否则 NMS 无法分辨"真实的 25.00℃"与"传感器未接/断线/短路"。
           注意 tempVal[] 本身保持 2500 不动 —— LCD / YD-T1363 / 本机告警判据
           都依赖它，只有 SNMP 这一层做故障到哨兵的转换。 */
        case 1:num = (g_tempSensorFault & 0x01) ? SNMP_VALUE_NOT_AVAILABLE : tempVal[0];break; 
        case 2:num = (g_tempSensorFault & 0x02) ? SNMP_VALUE_NOT_AVAILABLE : tempVal[1];break;			  
        case 3:num = SNMP_VALUE_NOT_AVAILABLE;break;   // 占位：本工程仅 2 路温度采样(tempVal[2])            
        case 4:num = SNMP_VALUE_NOT_AVAILABLE;break;   // 占位：同上，第 4 路温度不存在          
        case 5:num = SnmpGetEnvHumidity();break;       // N5：与告警引擎同源（原为硬编码 9000，与 EnvHumidity=9200 不一致）        
        default:break;
		}
		*data = &num;    // 直接传 int 地址
		return RET_INT;
}

int TempSet(int leaf, int val)
{
     return -1; 

}


// ================== Input ==================
RetType InputGet(int leaf, void **data, int *len)
{
      static int num = 0;  // 必须 static，不能是局部变量！
	  switch(leaf)
    {
        case 1:num = gmoduleAC->Vac[0];break; 
        case 2:num = gmoduleAC->Vac[1];break;			  
        case 3:num = gmoduleAC->Vac[2];break;                   
        default:break;
		}
		*data = &num;    // 直接传 int 地址
		return RET_INT;
}

int InputSet(int leaf, int val)
{
    return -1; 
}

// ================== SNMP 诊断（N31） ==================
RetType DiagGet(int leaf, void **data, int *len)
{
      static int num = 0;  // 必须 static，不能是局部变量！
      switch(leaf)
    {
        /* 编码长度自检计数：varbind 编码时"长度预计算"与"实际写出长度"逐点比对，
           二者不等则 mib_vb_len_mismatch++。正常恒为 0；>0 即编码路径存在 bug。
           OID：1.3.6.1.4.1.61739.6.1.1.1 */
        case 1: num = (int)mib_vb_len_mismatch; break;
        default: num = 0; break;
    }
    *data = &num;    // 直接传 int 地址
    return RET_INT;
}

// ===================== 表格业务回调 =====================

int ModuleTableGet(int col, int row, void **val,ModuleData *p)
{
	  static int num = 0; 
 
    switch(col)
    {
        case 1:num=p->_phyaddr;break;
        case 2:num=p->_Va;break;
        case 3:num=p->_Vo;break;
        case 4:num=p->_Io;break;
        case 5:num=p->_inputPower;break;
        case 6:num=p->_Temp;break;
        case 7:num=p->_onoff;break;
        /* N8：列 8 = 槽位/行号(1..16)，与 OID 索引段**同值** —— 供 MIB 的
           INDEX { rectSlot / pvSlot } 引用，使"索引对象"与"实际索引段"一致。
           注意：列 1 的 _phyaddr 是模块**物理地址/相位**(1=A,2=B,3=C)，
           同相位会有多个模块 ? **不能**用作索引（这正是修复前的 N8 冲突）。*/
        case 8:num=row;break;
        default:num=0;
    }
		*val = &num;
    return 0;
}


int ModuleableSet(int col, int row, int val,ModuleData *p)
{
    
	 if(p == NULL) return -1;
	 if(col ==7)
        p->_setonff = (uint8_t)val;
    return 0;
}






RetType ScalarGlobalGet(uint8_t branch_id, uint8_t leaf, void **data_ptr, int *len)
{
    switch(branch_id)
    {
        case SNMP_IDENT: return IdentGet(leaf, data_ptr, len);
        case SNMP_SYSTEM: return SystemGet(leaf, data_ptr, len);
        case SNMP_BATTERY: return BattGet(leaf, data_ptr, len);
        case SNMP_INPUT: return InputGet(leaf, data_ptr, len);
        case SNMP_TEMPERATURE: return TempGet(leaf, data_ptr, len);
        case SNMP_DIAG:        return DiagGet(leaf, data_ptr, len);
        default: return RET_NULL;
    }
}


int ScalarGlobalSet(uint8_t branch_id, uint8_t leaf, int val)
{
    switch(branch_id)
    {
        case SNMP_IDENT: return IdentSet(leaf, val);
        case SNMP_SYSTEM: return SystemSet(leaf, val);
        case SNMP_BATTERY: return BattSet(leaf, val);
        case SNMP_INPUT: return InputSet(leaf, val);
        case SNMP_TEMPERATURE: return TempSet(leaf, val);
        case SNMP_DIAG:        return -1;   /* 只读 */
        default: return -1;
    }
}


// 表格统一全局读取回调
RetType TableGlobalGet(uint8_t branch_id, uint8_t col, uint8_t row, void **val,int *len)
{
    if(val == NULL) return RET_NULL;
    switch(branch_id)
    {
        case SNMP_RECTIFIER_TABLE:
            ModuleTableGet(col, row, val,&gRecData[row-1]);
            return RET_INT;
        case SNMP_PV_TABLE:
					  ModuleTableGet(col, row, val,&gPvData[row-1]);
            //PvTableGet(col, row, val);
            return RET_INT;
				case SNMP_ALARM_TABLE:
					  
				   return TableAlarmHistlGet(col, row, val, len);
						 
        default:
            *val = 0;
            return RET_NULL;
    }
}

// 表格统一全局写入回调
int TableGlobalSet(uint8_t branch_id, uint8_t col, uint8_t row, int val)
{
    switch(branch_id)
    {
        case SNMP_RECTIFIER_TABLE:
           // return RectTableSet(col, row, val);
				     ModuleableSet( col, row, val,&gRecData[row-1]);
             if (col == 7) gRecMange->onoffSrcBitmap &= ~(1u << (row-1));  // 用户主动
             return 0;
        case SNMP_PV_TABLE:
            //return PvTableSet(col, row, val);
				      ModuleableSet( col, row, val,&gPvData[row-1]);
            if (col == 7) gPvMange->onoffSrcBitmap &= ~(1u << (row-1));   // 用户主动
            return 0;
				
        default:
            return -1;
    }
}



RetType TableAlarmHistlGet(uint8_t col, uint8_t row,  void **val,int *len)
{
    *val = NULL;
    *len = 0;
	   static int _row;
  
	switch (col){
		case 1:
			       _row=row;
		         *val = &_row;
		         return RET_INT;
		
    /* N7：列 3~9 为新增的结构化列（纯追加，不动列 1/2）。
       3=时间 4=等级快照 5=主类型 6=子类型 7=恢复状态 8=告警数值 9=记录序号
       —— 全部走整型返回，取值由 C++ 侧的 SnmpAlarmFieldGet() 完成。 */
    case 3: case 4: case 5: case 6: case 7: case 8: case 9:
    {
        static int num;
        *val = &num;
        num = SnmpAlarmFieldGet(col, row);
        return RET_INT;
    }

    case 2 :SnmpAlarmHistGet( col, row, val, len);
	
	       return RET_STRING;
	
		default :
			  *val = 0;
            return RET_NULL;
	}

}



