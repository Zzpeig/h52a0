#include "./mib/oid_signal_mib.h"
//#include <string.h>
//#include <stdio.h>
#include <stdlib.h>
#include "./asn1/asn.1.h"
#include "./mib/mib.h"



#define MAX_RECTIFIERS 16
#define ENTERPRISE_MIB_OID 61739
#define ENTERPRISE_PREFIX 1, 3, 6, 1, 4, 1, ENTERPRISE_MIB_OID // 企业 OID 前缀
#define ENTERPRISE_PREFIX_LEN 7


// ----------- SNMP请求处理函数实现 -----------
// 标量统一处理框架
static int ScalarCommonHandler(void **data, int *data_len, _oid *oid,
                               int req_type, int data_type,
                               void *data_in, int data_in_len, int *err,
                              // const ScalarBranchDef *def)
															 int max_leaf)
{
    *err = snmp_NO_ERROR;
    *data = NULL;
    *data_len = 0;
	  uint8_t branch_id = oid->val[SNMP_BRANCH_OID_IDX];
	
	
	  if (branch_id == 0)
    {
        *err = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }
		

    // 分支根或中间节点进入：补齐成完整 11 段，叶子位置置 0。
    // GETNEXT 之后统一做 leaf+1，这里必须是 0，否则会跳过叶子 1。
    // 原来只补 len<=8，导致 len=9/10 时 val[10] 未初始化（读到残留值）。
    if (oid->len < 11)
    {
        oid->val[8]  = 1;
        oid->val[9]  = 1;
        oid->val[10] = 0;
        oid->len = 11;
    }

    int leaf = oid->val[10];
		

    switch (req_type)
    {
        case GET_REQUEST_PDU:
        {
            if (leaf < 1 || leaf > max_leaf)// || !def->get_cb)
            {
                *err = snmp_NO_SUCH_NAME;
                return ASN_NULL;
            }
             // 统一调用回调
							int len = 0;
						  void *data_ptr = NULL;
		
						   RetType type = ScalarGlobalGet(branch_id,leaf, &data_ptr, &len);

							if (type == RET_INT) {
									*data =(int *)data_ptr;
									return ASN_INT;
							} else {
									*data = data_ptr;
								  *data_len = len;
									return ASN_OCTET_STRING;
							}
        }

        case GET_NEXT_REQUEST_PDU:
        {
					   oid->val[10] = leaf + 1;
            if (leaf < max_leaf)
            {
                oid->len = 11;
                return ScalarCommonHandler(data, data_len, oid, GET_REQUEST_PDU,
                                          data_type, data_in, data_in_len, err, max_leaf);
            }
					
					

            // 当前分支遍历完毕，交由分发器切分支
            *err = snmp_NO_SUCH_NAME;
            return ASN_NULL;
        }

        case SET_REQUEST_PDU:
        {

            if (!data_in || data_type != ASN_INT)
            {
                *err = snmp_WRONG_TYPE;
                return ASN_NULL;
            }
            if (leaf < 1 || leaf > max_leaf)
            {
                *err = snmp_BAD_VALUE;
                return ASN_NULL;
            }
           
					
						int ret = ScalarGlobalSet(branch_id,leaf, *(int *)data_in);
						if(ret == -1)
					 *err = snmp_NOT_WRITABLE;
            return ASN_NULL;
        }

        default:
            *err = snmp_NO_SUCH_NAME;
            return ASN_NULL;
    }
}



// 表格统一处理框架
int TableCommonHandler(void **data, int *data_len, _oid *oid,
                       int req_type, int data_type,
                       void *data_in, int data_in_len, int *err,
											 int max_col,int max_row)
                      
{
   // static int tbl_buf = 0;
    *err = snmp_NO_ERROR;
    *data = NULL;
    *data_len = 0;
    const int tbl_base_len = 10;
    uint8_t branch_id = oid->val[SNMP_BRANCH_OID_IDX] ;
	
	
	  if (branch_id == 0)
    {
        *err = snmp_NO_SUCH_NAME;
        return ASN_NULL;
    }
		
		
		if(oid->len > 12) oid->len = 12;
	   // 1. 必须能取到 branch_id（OID至少8位）
	
     if (oid->len <= 8)
    {
        oid->val[8]  = 1;
        oid->val[9]  = 1;
        oid->val[10] = 0;
        oid->len = 11;
    }
    
	

    // SET写入
    if (req_type == SET_REQUEST_PDU)
    {
        if (oid->len != tbl_base_len + 2)
        {
            *err = snmp_NOT_WRITABLE;
            return ASN_NULL;
        }
        int col = oid->val[tbl_base_len];
        int row = oid->val[tbl_base_len + 1];
        if (col < 1 || col > max_col || row < 1 || row > max_row)
        {
            *err = snmp_BAD_VALUE;
            return ASN_NULL;
        }
        if (!data_in || data_type != ASN_INT)
        {
            *err = snmp_WRONG_TYPE;
            return ASN_NULL;
        }
        
			
				int ret = TableGlobalSet(branch_id, col, row, *(int *)data_in);
				  if(ret == -1)
					{
							*err = snmp_NOT_WRITABLE;
					}
				
        return ASN_NULL;
    }

    // GETNEXT推进OID
    if (req_type == GET_NEXT_REQUEST_PDU)
    {
        int col = 1, row = 1;
        if (oid->len <= tbl_base_len)
        {
            col = 1; row = 1;
        }
        else if (oid->len == tbl_base_len + 1)
        {
            col = oid->val[tbl_base_len];
            row = 1;
            if (col < 1 || col > max_col) col = 1;
        }
        else if (oid->len == tbl_base_len + 2)
        {
            col = oid->val[tbl_base_len];
            row = oid->val[tbl_base_len + 1];
            if (col == max_col && row == max_row)
            {
                *err = snmp_NO_SUCH_NAME;
                return ASN_NULL;
            }
            row++;
            if (row > max_row)
            {
                col++;
                row = 1;
                if (col > max_col)
                {
                    *err = snmp_NO_SUCH_NAME;
                    return ASN_NULL;
                }
            }
        }
        oid->val[tbl_base_len] = col;
        oid->val[tbl_base_len + 1] = row;
        oid->len = tbl_base_len + 2;
        return TableCommonHandler(data, data_len, oid, GET_REQUEST_PDU,
                                  data_type, data_in, data_in_len, err, max_col,max_row);
                                 
    }

    // GET读取
    if (req_type == GET_REQUEST_PDU)
    {
        if (oid->len != tbl_base_len + 2)
        {
            *err = snmp_NO_SUCH_NAME;
            return ASN_NULL;
        }
        int col = oid->val[tbl_base_len];
        int row = oid->val[tbl_base_len + 1];
        if (col < 1 || col > max_col || row < 1 || row > max_row)
        {
            *err = snmp_NO_SUCH_NAME;
            return ASN_NULL;
        }
        
			
//				TableGlobalGet(branch_id, col, row, &tbl_buf);
//        *data = &tbl_buf;
//        return ASN_INT;
				  void *tbl_buf = NULL;
				  int len=0;
				  RetType type = TableGlobalGet(branch_id, col, row, &tbl_buf,&len);//ScalarGlobalGet(branch_id,leaf, &data_ptr, &len);

							if (type == RET_INT) {
									*data =(int *)tbl_buf;
									return ASN_INT;
							} else {
									*data = tbl_buf;
								  *data_len = len;
									return ASN_OCTET_STRING;
							}
				
				
				
    }

    *err = snmp_NO_SUCH_NAME;
    return ASN_NULL;
}






int oid_signal_dispatch(void **data, int *data_len, _oid *oid, int request_type,
                        int data_type, void *data_in, int data_in_len, int *error)
{
    int ret = NO_SUCH_OBJECT;
    int cur_branch = -1;
    *error = snmp_NO_ERROR;

    // 依据val[7]分支ID匹配节点
    for(int i=0; i<g_snmp_node_cnt; i++)
    {
        if(oid->len >=8 && oid->val[SNMP_BRANCH_OID_IDX] == g_snmp_node_list[i].branch_id)
        {
            cur_branch = i;
            break;
        }
    }

    // GETNEXT跨分支遍历
    if(request_type == GET_NEXT_REQUEST_PDU)
    {
        if(cur_branch < 0)
        {
            cur_branch = 0;
            oid->val[SNMP_BRANCH_OID_IDX] = g_snmp_node_list[0].branch_id;
            // 叶子置 0：下面 ScalarCommonHandler 的 GETNEXT 会做 leaf+1，
            // 预置成 1 会变成 2，从而漏掉第一个叶子（Ident.model = H52A0）。
            oid->val[8]=1;oid->val[9]=1;oid->val[10]=0;
            oid->len = 11;
        }
        do
        {
        
					
					       if ( g_snmp_node_list[cur_branch].type == NODE_SCALAR){
									       ret = ScalarCommonHandler(data,data_len,oid,request_type,
                                                      data_type,data_in,data_in_len,error, g_snmp_node_list[cur_branch].branch_leaf_max);
								 }else if(g_snmp_node_list[cur_branch].type == NODE_TABLE){
									       ret = TableCommonHandler(data,data_len,oid,request_type,
                                                      data_type,data_in,data_in_len,error,
									                                    g_snmp_node_list[cur_branch].branch_leaf_max,
									                                    g_snmp_node_list[cur_branch].sub_brach_leaf_max);
									 
								 }
					
					
					
					
            if(*error != snmp_NO_SUCH_NAME) break;
            cur_branch++;
            if(cur_branch < g_snmp_node_cnt)
            {
                oid->val[SNMP_BRANCH_OID_IDX] = g_snmp_node_list[cur_branch].branch_id;
                oid->val[8]=1;oid->val[9]=1;oid->val[10]=0;
                oid->len = 11;
                *error = snmp_NO_ERROR;
            }
            else break;
        }while(cur_branch < g_snmp_node_cnt);
        return ret;
    }

    // 常规请求调用对应分支
    if(cur_branch >=0)
    {

					       if ( g_snmp_node_list[cur_branch].type == NODE_SCALAR){
									       ret = ScalarCommonHandler(data,data_len,oid,request_type,
                                                      data_type,data_in,data_in_len,error,g_snmp_node_list[cur_branch].branch_leaf_max);
								 }else if(g_snmp_node_list[cur_branch].type == NODE_TABLE){
									        ret = TableCommonHandler(data,data_len,oid,request_type,
                                                      data_type,data_in,data_in_len,error,
									                                    g_snmp_node_list[cur_branch].branch_leaf_max,
									                                    g_snmp_node_list[cur_branch].sub_brach_leaf_max);
								 }
			
			
			
    }
    // 直接 GET：把企业树的 v1 风格 "noSuchName + NULL" 转成 v2 风格的 noSuchObject，
    // 避免抛 error-status —— 那会让同一请求里后面的 varbind 全部变成 noSuchName。
    // 注意：GETNEXT 走上面的循环分支并在那里直接 return，不会走到这里，
    //      所以此转换不影响分支切换与 endOfMibView 语义。
    if ((request_type == GET_REQUEST_PDU) && (*error == snmp_NO_SUCH_NAME))
    {
        // 仅对 v2c/v3 做这个转换：v1 没有 noSuchObject/noSuchInstance 这类异常值，
        // 必须保持 noSuchName + error-status，否则 v1 客户端会解析不了。
        if (in_data.msg_version != 0) // 0=v1, 1=v2c, 3=v3
        {
            *error = snmp_NO_ERROR;
            ret = NO_SUCH_OBJECT;
        }
    }

    return ret;
}








// 节点注册表
// ----------- 注册到 MIB 中 -----------
static _mib_handler oid_signal_mib = {
	  oid_signal_dispatch,
    ENTERPRISE_PREFIX_LEN,
    {ENTERPRISE_PREFIX}};

void oid_signal_init(void)
{
    mib_register(&oid_signal_mib);
}
