#ifndef OID_SIGNAL_MIB_H
#define OID_SIGNAL_MIB_H

#include "./core/snmp.h" // 你已有的 SNMP 框架头
#include <string.h>
#include <stdint.h>
#include "snmp_agent.h"


#define SNMP_BRANCH_OID_IDX 7



/* 初始化函数：由 main 或 snmp_agent_init 调用 */
void oid_signal_init(void);


// 通用标量处理宏
#define COMMON_SCALAR(def) \
    return ScalarCommonHandler(data, data_len, oid, req_type, \
                              data_type, data_in, data_in_len, err, def)
		
#define COMMON_TABLE(def) \
    return TableCommonHandler(data, data_len, oid, req_type, \
                              data_type, data_in, data_in_len, err, def)		
		





// 标量分支描述
//typedef struct
//{
//	  uint8_t     branch_id;       // 新增：分支ID，对应oid->val[SNMP_BRANCH_OID_IDX]
//    int         max_leaf;
//    NodeGetFunc get_cb;
//    NodeSetFunc set_cb;
//} ScalarBranchDef;

// 通用标量分支统一处理入口
static int ScalarCommonHandler(void **data, int *data_len, _oid *oid,
                               int req_type, int data_type,
                               void *data_in, int data_in_len, int *err,
                               //const ScalarBranchDef *def);
															 int max_leaf);




// ===================== 表格节点回调 =====================
typedef int (*TableGetFunc)(int col, int row, int *val);
typedef int (*TableSetFunc)(int col, int row, int val);

typedef struct
{
    //const uint32_t *base_oid;
    int            oid_len;
    int            max_col;
    int            max_row;
    TableGetFunc   get_cb;
    TableSetFunc   set_cb;
} TableBranchDef;



// 表格统一处理入口
static int TableCommonHandler(void **data, int *data_len, _oid *oid,
                       int req_type, int data_type,
                       void *data_in, int data_in_len, int *err,
                       //const TableBranchDef *def);
											 int max_col,int max_row);
                      

											 
											 
											 



// 统一处理函数签名
typedef int (*SnmpHandler)(void **data, int *data_len, _oid *oid,
                           int req_type, int data_type,
                           void *data_in, int data_in_len, int *err);




#endif
