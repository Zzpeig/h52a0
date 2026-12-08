/*
 * snmp_agent.h —— MIB 业务回调接口（纯声明，零业务依赖）
 * ----------------------------------------------------------------------------
 * 本头文件属【协议栈接口层】，可随协议栈带走；其实现 snmp_agent.c 属【工程侧业务】，
 * 依赖工程实时数据（电池 / 温度 / 整流 / 光伏 / 告警等），移植时按新工程业务重写。
 * 协议栈核心（oid_signal_mib.c）只通过本头引用的契约符号分发 OID：
 *   g_snmp_node_list[] / g_snmp_node_cnt /
 *   ScalarGlobalGet / ScalarGlobalSet / TableGlobalGet / TableGlobalSet
 * 详见 PORTING.md §2(6)。
 * ----------------------------------------------------------------------------
 */
#ifndef __SNMP_AGENT_H__
#define __SNMP_AGENT_H__

#include <stdint.h>



// 节点类型：标量 / 表格
typedef enum
{
    NODE_SCALAR,
    NODE_TABLE
} SnmpNodeType;



// 统一分支注册结构体
typedef struct
{
    SnmpNodeType type;
    uint32_t     branch_id;     // oid->val[SNMP_BRANCH_OID_IDX] 分支标识
	  int branch_leaf_max;
	  int sub_brach_leaf_max;
} SnmpGlobalNode;		




typedef enum {
    RET_INT,
    RET_STRING,
	  RET_NULL
} RetType;



enum {
    SNMP_IDENT        = 1,
    SNMP_SYSTEM       = 2,
    SNMP_BATTERY      = 3,
    SNMP_INPUT        = 4,
    SNMP_TEMPERATURE  = 5,
    SNMP_DIAG         = 6,
    SNMP_RECTIFIER_TABLE = 8,
    SNMP_PV_TABLE     = 9,
	  SNMP_ALARM_TABLE     = 10
};





typedef RetType (*NodeGetFunc)(int leaf, void *data, int *len);
typedef int (*NodeSetFunc)(int leaf, int val);

// ===================== 函数声明 =====================

// 各分支 Get / Set 回调
//RetType SystemGet(int leaf, void **data, int *len);
//int SystemSet(int leaf, int val);

//RetType IdentGet(int leaf, void **data, int *len);
//int IdentSet(int leaf, int val);

//RetType BattGet(int leaf, void **data, int *len);
//int BattSet(int leaf, int val);

//RetType TempGet(int leaf, void **data, int *len);
//int TempSet(int leaf, int val);

//RetType InputGet(int leaf, void **data, int *len);
//int InputSet(int leaf, int val);
//RetType DiagGet(int leaf, void **data, int *len);   /* N31: SNMP 编码诊断分支 6 */

	



// 标量读
RetType ScalarGlobalGet(uint8_t branch_id, uint8_t leaf, void **data_ptr, int *len);
// 标量写
int ScalarGlobalSet(uint8_t branch_id, uint8_t leaf, int val);

// 表格读
RetType TableGlobalGet(uint8_t branch_id, uint8_t col, uint8_t row, void **val,int *len);
// 表格写


RetType TableAlarmHistlGet(uint8_t col, uint8_t row,  void **val,int *len);
int TableGlobalSet(uint8_t branch_id, uint8_t col, uint8_t row, int val);




// ===================== 全局数组声明 =====================
extern const SnmpGlobalNode g_snmp_node_list[];
extern const int g_snmp_node_cnt;

#endif