// SNMP v3 报文解码实现
// 实现 v3 版本的报文解码逻辑，支持 USM 安全模型（认证/加密）

#include <string.h>
#include <stdlib.h>
#include "./core/snmp_crypto.h"
#include "./core/snmp_encode.h"
#include "./core/snmp_decode.h"
#include "./mib/mib.h"
#include "./asn1/asn.1.h"
#include "./core/snmp.h"
#include "./core/snmp_vacm.h"

// 外部全局变量声明
extern _snmp_params *snmp_params;
extern snmp_stats_t *snmp_stats;
extern uint32_t gtimeCount1s;
extern unsigned char snmp_varbindings[];
extern _varbinding_data vb_data;
extern _cb_struct cb_struct;
extern const unsigned int rpt_err_oid[11];
extern unsigned int snmp_v3_oid_errors[RPT_ERR_LAST_ONE];   /* USM 错误计数器（snmp.c） */
/* C++ 侧（SnmpTask.cpp）提供：认证失败 -> 入队 authenticationFailure trap */
extern void snmp_notify_auth_failure(void);
extern unsigned int auth_len[];      /* snmp_encode.c: {0,12,12} —— MD5/SHA 摘要长度 */

/* ============ 接收侧报文认证（HMAC）校验 —— 补上原本缺失的一步 ============
   背景：原实现只在"发送响应"时计算 HMAC（snmp_encode.c:301），
         接收方向把 msg_authentication_parameters 拷贝进结构体后再未使用，
         导致 v3 认证形同虚设（只要用户名 + engineID + boots + 时间窗对就能通过）。
   本实现按 RFC 3414 §3.2 第 6 步补上校验：对"整条报文"做 HMAC（认证参数字段先置 0），
   与报文携带的摘要比对；不符则返回 RPT_ERR_AUTH_FAIL(=5)，
   由调用方回 usmStatsWrongDigests 报告（1.3.6.1.6.3.15.1.1.5）。
   ⚠ 密钥与范围必须与发送侧 snmp_encode.c:298-302 完全一致：
       localize_key(auth_type, auth_key, lkey, 报文里的 engineID, engineID_len)
       calculate_hmac(auth_type, lkey, packet_in, in_length, out12)
     且必须在"解密之前"执行（发送侧是先加密、后算摘要，摘要覆盖的是密文）。
   SNMP_V3_VERIFY_HMAC 取值：
     0 = 关闭（行为与改动前完全一致）
     2 = 试运行（默认）：照常计算并统计，但摘要不符时**不拒绝**，只累加 g_v3AuthCnt[2]
         —— 用于先拿真实 NMS 流量验证本实现，确认 [2] 始终为 0 后再切 1
     1 = 强制：摘要不符即回 usmStatsWrongDigests 报告并丢弃该请求 */
#define SNMP_V3_VERIFY_HMAC 1

/* 认证参数在本帧报文中的原始位置（指向收到的报文缓冲区内部） */
static unsigned char *v3_auth_param_ptr = NULL;

/* 诊断计数（可用 J-Link 读取；全 0 说明还没收到过带认证的 v3 报文）：
   [0]=校验次数 [1]=通过 [2]=失败 [3]=最近一次用户索引 */
volatile unsigned int  g_v3AuthCnt[4]  = {0, 0, 0, 0};
volatile unsigned char g_v3AuthRx[12]  = {0};   /* 报文携带的摘要 */
volatile unsigned char g_v3AuthCalc[12]= {0};   /* 本地计算的摘要 */

// ==================== 工具函数实现 ====================

// 安全内存拷贝：带目的缓冲区长度检查，并保证以 '\0' 结尾
static void safe_memcpy(void *dest, const void *src, size_t dest_size, size_t copy_len) {
    if (!dest || !src || dest_size == 0) return;
    
    size_t actual_len = (copy_len < dest_size) ? copy_len : dest_size - 1;
    memcpy(dest, src, actual_len);
    
    // 若未占满目的缓冲区，则补 '\0' 终止符
    if (actual_len < dest_size) {
        ((char*)dest)[actual_len] = '\0';
    }
}

// 校验用户索引有效性（是否在合法范围内且参数已初始化）
static int is_valid_user_index(unsigned int user_index) {
    return (snmp_params && user_index < MAX_SNMPV3_USERS);
}

// 校验输入参数（指针非空、长度合法）
static int validate_input_params(const unsigned char *packet_in, unsigned int length_in, const unsigned char *packet_out) {
    if (!packet_in || !packet_out || length_in == 0 || length_in > MAX_PACKET_LENGTH) {
        return SNMP_ERROR_INVALID_PARAM;
    }
    return SNMP_SUCCESS;
}

// ==================== V3 解码辅助函数 ====================

// 解码 V3 全局头（最外层 SEQUENCE）
static int decode_v3_global_header(unsigned char **packet_ptr, unsigned int *remaining_len) {
    unsigned char *p1 = *packet_ptr;
    unsigned int len;
    int bytes_used;

    // 解码最外层序列头
    if ((bytes_used = asn_decode_sequence(p1, &len)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;

    if (len != *remaining_len - bytes_used) {
        return SNMP_ERROR_ASN_PARSE;
    }

    *packet_ptr = p1;
    *remaining_len = len;
    return SNMP_SUCCESS;
}

// 解码 V3 消息头（版本/msgID/标志/安全模型）
static int decode_v3_message_header(unsigned char **packet_ptr, unsigned int *remaining_len) {
    unsigned char *p1 = *packet_ptr;
    unsigned int len;
    int bytes_used;

    // 解码版本号
    if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v3.msg_version)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }

    if (in_data.v3.msg_version != SNMP_V3_VERSION) {
        if (snmp_stats) snmp_stats->badVersions++;
        return SNMP_ERROR_VERSION;
    }
    p1 += bytes_used;
    *remaining_len -= bytes_used;

    // 解码消息头序列
    if ((bytes_used = asn_decode_sequence(p1, &len)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;

    // 解码消息 ID
    if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v3.msg_id)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;

    // 解码最大消息尺寸
    if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v3.msg_max_size)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;

    // 解码消息标志（1 字节）
    if ((bytes_used = asn_decode_octet_string(p1, &len)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;

    if (len != 1) {
        return SNMP_ERROR_ASN_PARSE;
    }
    in_data.v3.msg_flags = *p1++;

    // 校验安全模型（仅支持 USM）
    if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v3.msg_security_model)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;

    if (in_data.v3.msg_security_model != SECURITY_MODEL_USM) {
        return SNMP_ERROR_SECURITY;
    }

    *packet_ptr = p1;
    *remaining_len -= (p1 - *packet_ptr);
    return SNMP_SUCCESS;
}

// 解码 V3 安全参数（USM），并匹配用户
static int process_v3_security_parameters(unsigned char **packet_ptr, unsigned int *remaining_len, unsigned int *user_index) {
    unsigned char *p1 = *packet_ptr;
    unsigned int len;
    int bytes_used;

    // 解码安全参数外层字符串
    if ((bytes_used = asn_decode_octet_string(p1, &len)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;

    // 解码安全参数序列
    if ((bytes_used = asn_decode_sequence(p1, &len)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;

    // 解码权威引擎 ID
    if ((bytes_used = asn_decode_octet_string(p1, &in_data.v3.msg_authoritative_engine_id_len)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    if (in_data.v3.msg_authoritative_engine_id_len > MAX_ENGINE_ID) {
        return SNMP_ERROR_BUFFER;
    }
    safe_memcpy(in_data.v3.msg_authoritative_engine_id, p1 + bytes_used, 
               MAX_ENGINE_ID, in_data.v3.msg_authoritative_engine_id_len);
    p1 += bytes_used + in_data.v3.msg_authoritative_engine_id_len;

    // 解码引擎 boots（重启计数）
    if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v3.msg_authoritative_engine_boots)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;

    // 解码引擎 time（时间戳）
    if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v3.msg_authoritative_engine_time)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;

    // 解码用户名
    if ((bytes_used = asn_decode_octet_string(p1, &len)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;

    if (len >= MAX_USERNAME_LEN) {
        return SNMP_ERROR_BUFFER;
    }
    safe_memcpy(in_data.v3.msg_username, p1, MAX_USERNAME_LEN, len);
    p1 += len;

    // 匹配用户名对应的用户索引
    // 注意：找不到时不能用 0 —— 0 是合法索引（账号重构后 users[0] 就是 admin）。
    // 原来的 *user_index = 0 让"未找到"与"第 0 个用户"无法区分，再配合下面
    // `if (user_index == 0) -> RPT_ERR_SEC_NAME` 就会把 index 0 的用户永久判为未知用户。
    // 现在改用越界哨兵 MAX_SNMPV3_USERS 表示"未找到"。
    *user_index = MAX_SNMPV3_USERS;
    if (len > 0 && snmp_params) {
        for (unsigned int i = 0; i < MAX_SNMPV3_USERS; i++) {
            /* 账户使能（参数 SNMP_USER_EN1..4 持久化）：禁用账户视同该用户名不存在，
               匹配会失败 -> user_index 保持哨兵值 -> 认证不通过并被丢弃。
               同时在 SnmpNetLoadFromParam() 中把 users[i].enabled 同步给
               trap_targets[i].enabled，使该账户也不再上报 trap。 */
            if (snmp_params->users[i].enabled == 0) {
                continue;
            }
            // 长度必须完全相等，否则前缀（如 "adm"）会误配到 "admin"
            if ((strlen((const char *)snmp_params->users[i].username) == len) &&
                (memcmp(snmp_params->users[i].username, in_data.v3.msg_username, len) == 0)) {
                *user_index = i;
                break;
            }
        }
    }

    if (snmp_params) {
        // 未找到时钳到 0（admin / 读写），避免 current_user_index 越界被 MIB 层索引
        snmp_params->current_user_index = (*user_index < MAX_SNMPV3_USERS) ? (unsigned char)*user_index : 0;
    }

    // 解码认证参数
    if ((bytes_used = asn_decode_octet_string(p1, &len)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;
    safe_memcpy(in_data.v3.msg_authentication_parameters, p1, MAX_MSG_AUTH_PARAM, len);
    v3_auth_param_ptr = p1;      /* 记录原始位置：接收侧 HMAC 校验需原位清零再复原 */
    p1 += len;

    // 解码隐私参数
    if ((bytes_used = asn_decode_octet_string(p1, &len)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;
    safe_memcpy(in_data.v3.msg_privacy_parameters, p1, MAX_MSG_PRIV_PARAM, len);
    p1 += len;

    *packet_ptr = p1;
    *remaining_len -= (p1 - *packet_ptr);
    return SNMP_SUCCESS;
}

// 校验 V3 用户安全标志（认证/隐私）与 msg_flags 是否匹配
static int validate_v3_user_security(unsigned int user_index) {
    // 用户不存在：按 RFC 3414 §3.2 第 4 步应回 usmStatsUnknownUserNames(...1.1.3.0)，
    // 而不是 RPT_ERR_AUTH_FAIL(=5 -> usmStatsWrongDigests)，
    // 否则"用户名错"会被报成"摘要错"，客户/NMS 会误判为密码问题。
    if (!is_valid_user_index(user_index)) {
        return RPT_ERR_SEC_NAME;
    }

    // 校验认证标志匹配：需要认证却未带、或不需要却带了，均拒绝
    if (((snmp_params->users[user_index].auth_type != AUTH_NONE) && 
         ((in_data.v3.msg_flags & MSG_SEC_AUTH) == 0)) ||
        ((snmp_params->users[user_index].auth_type == AUTH_NONE) && 
         ((in_data.v3.msg_flags & MSG_SEC_AUTH) != 0))) {
        // 报文声明的安全等级与该用户的配置不符
        // -> RFC 3414 §3.2 第 3 步(b): usmStatsUnsupportedSecLevels(...1.1.1.0)
        // 原来返回 RPT_ERR_AUTH_FAIL(=5)，会把它误报成"摘要错"(usmStatsWrongDigests)。
        return RPT_ERR_SEC_LVL;
    }

    // 校验隐私标志匹配
    if (((snmp_params->users[user_index].priv_type != PRIV_NONE) && 
         ((in_data.v3.msg_flags & MSG_SEC_PRIV) == 0)) ||
        ((snmp_params->users[user_index].priv_type == PRIV_NONE) && 
         ((in_data.v3.msg_flags & MSG_SEC_PRIV) != 0))) {
        // 同上：安全等级不匹配 -> usmStatsUnsupportedSecLevels
        return RPT_ERR_SEC_LVL;
    }

    return RPT_ERR_NONE;
}

// 校验 msgAuthoritativeEngineID（RFC 3414 §3.2 第 2 步 / §4 引擎发现）
// ⚠ 必须最先执行：空 engineID 或未知 engineID 的"引擎发现"请求，
//    按 RFC 3414 §4 要回 usmStatsUnknownEngineIDs(...1.1.4.0)；
//    若排在用户名/安全等级校验之后，发现请求会被误报成 usmStatsUnknownUserNames，
//    而 1.1.4.0 永远是 0（与 RFC 不一致）。
static int validate_v3_engine_id(void) {
    if (!snmp_params) {
        return RPT_ERR_ENG_ID;
    }

    if ((in_data.v3.msg_authoritative_engine_id_len != snmp_params->engine_id_len) ||
        (memcmp(in_data.v3.msg_authoritative_engine_id, snmp_params->engine_id,
                snmp_params->engine_id_len) != 0)) {
        return RPT_ERR_ENG_ID;
    }

    return RPT_ERR_NONE;
}

// 校验时间窗口（150 秒）与 boots 是否一致
static int validate_v3_time_window(void) {
    if (!snmp_params) {
        return RPT_ERR_TIME_WIN;
    }

    if ((abs((int)(gtimeCount1s - in_data.v3.msg_authoritative_engine_time)) >= 150) ||
        (in_data.v3.msg_authoritative_engine_boots != snmp_params->boots)) {
        return RPT_ERR_TIME_WIN;
    }

    return RPT_ERR_NONE;
}

// 接收侧 HMAC 校验（RFC 3414 §3.2 第 6 步）：详见文件头部的说明
static int verify_v3_message_auth(unsigned char *packet_in, unsigned int in_length, unsigned int user_index)
{
#if SNMP_V3_VERIFY_HMAC
    unsigned char saved[MAX_MSG_AUTH_PARAM];
    unsigned char computed[12];
    unsigned char lkey[20];
    unsigned int  digest_len;
    unsigned int  i;
    unsigned char diff = 0;

    /* 报文未携带认证字段：是否允许由 validate_v3_user_security() 负责判断 */
    if ((in_data.v3.msg_flags & MSG_SEC_AUTH) == 0) {
        return RPT_ERR_NONE;
    }

    if (!packet_in || !v3_auth_param_ptr || !is_valid_user_index(user_index)) {
        return RPT_ERR_AUTH_FAIL;
    }

    /* 声明要认证，却没给该用户配置认证算法 */
    if (snmp_params->users[user_index].auth_type == AUTH_NONE) {
        return RPT_ERR_AUTH_FAIL;
    }

    digest_len = auth_len[snmp_params->users[user_index].auth_type];   /* MD5/SHA 均为 12 */
    if ((digest_len == 0) || (digest_len > 12) || (digest_len > MAX_MSG_AUTH_PARAM) ||
        ((unsigned int)(v3_auth_param_ptr - packet_in) + digest_len > in_length)) {
        return RPT_ERR_AUTH_FAIL;    /* 长度/位置异常：按认证失败处理 */
    }

    /* 1) 暂存报文里的摘要，并把该字段原位清零（与发送侧 memset 后计算的做法一致） */
    for (i = 0; i < digest_len; i++) {
        saved[i] = v3_auth_param_ptr[i];
        v3_auth_param_ptr[i] = 0;
    }

    /* 2) 用与发送侧完全一致的密钥、范围计算摘要 */
    localize_key(snmp_params->users[user_index].auth_type,
                 snmp_params->users[user_index].auth_key,
                 lkey,
                 in_data.v3.msg_authoritative_engine_id,
                 in_data.v3.msg_authoritative_engine_id_len);
    calculate_hmac(snmp_params->users[user_index].auth_type, lkey,
                   packet_in, in_length, computed);

    /* 3) 立即恢复报文原状（后续解密必须用原始字节） */
    for (i = 0; i < digest_len; i++) {
        v3_auth_param_ptr[i] = saved[i];
    }

    /* 4) 诊断记录（可用 J-Link 读 g_v3AuthCnt / g_v3AuthRx / g_v3AuthCalc 核对） */
    for (i = 0; i < 12; i++) {
        g_v3AuthRx[i]   = (i < digest_len) ? saved[i] : 0;
        g_v3AuthCalc[i] = computed[i];
    }
    g_v3AuthCnt[0]++;
    g_v3AuthCnt[3] = user_index;

    /* 5) 等时比较，避免逐字节提前返回带来的时序差异 */
    for (i = 0; i < digest_len; i++) {
        diff |= (unsigned char)(saved[i] ^ computed[i]);
    }

    if (diff != 0) {
        g_v3AuthCnt[2]++;
#if (SNMP_V3_VERIFY_HMAC == 2)
        return RPT_ERR_NONE;         /* 试运行：只记录不拒绝，避免误伤真实 NMS */
#else
        return RPT_ERR_AUTH_FAIL;    /* = 5 -> usmStatsWrongDigests */
#endif
    }

    g_v3AuthCnt[1]++;
    return RPT_ERR_NONE;
#else
    (void)packet_in; (void)in_length; (void)user_index;
    return RPT_ERR_NONE;             /* 校验已关闭：行为与改动前一致 */
#endif
}
// 检查 V3 用户权限（按请求类型校验读/写权限）
static int check_v3_user_permissions(unsigned int user_index, int request_type) {
    if (!is_valid_user_index(user_index)) {
        return RPT_ERR_AUTH_FAIL;
    }

    switch (request_type) {
        // GET 家族：共用"读权限"校验（原来靠 case 穿透实现）。
        // 但穿透会把 3 个计数器各自 +1（一个 GET 同时计入 getResponses/getRequests/
        // getNexts），使 11.15/11.16/11.18 无法单独判读。这里改成各计一次。
        // 注意：细粒度的读写/视图控制已下放到 process_varbindings 的逐 OID VACM 判定，
        //       此处只做统计计数，不再以 user_level 直接拒绝（避免与 VACM 双重控制）。
        case GET_RESPONSE_PDU:
            if (snmp_stats) snmp_stats->in.getResponses++;
            break;
        case GET_REQUEST_PDU:
            if (snmp_stats) snmp_stats->in.getRequests++;
            break;
        case GET_NEXT_REQUEST_PDU:
            if (snmp_stats) snmp_stats->in.getNexts++;
            break;

        case GET_BULK_PDU:
            // GETBULK 属于"遍历读"，与 GET_NEXT 同级：同样必须过读权限检查。
            if (snmp_stats) snmp_stats->in.getNexts++;
            break;

        case SET_REQUEST_PDU:
            if (snmp_stats) snmp_stats->in.setRequests++;
            break;

        default:
            break;
    }

    return RPT_ERR_NONE;
}

// 解密 V3 加密 PDU（若未加密则直接返回）
static int process_v3_encrypted_pdu(unsigned char **packet_ptr, unsigned int user_index) {
    unsigned char *p1 = *packet_ptr;
    unsigned int len;
    int bytes_used;

    if (!(in_data.v3.msg_flags & MSG_SEC_PRIV)) {
        return SNMP_SUCCESS; // 未加密，直接返回
    }

    if ((bytes_used = asn_decode_octet_string(p1, &len)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;

    // 解密 PDU
    if (is_valid_user_index(user_index)) {
        localize_key(snmp_params->users[user_index].auth_type, 
                    snmp_params->users[user_index].priv_key, 
                    in_data.v3.lkey, 
                    in_data.v3.msg_authoritative_engine_id, 
                    in_data.v3.msg_authoritative_engine_id_len);
        decrypt_pdu(snmp_params->users[user_index].priv_type, 
                   in_data.v3.lkey, p1, len, 
                   in_data.v3.msg_privacy_parameters, 
                   in_data.v3.msg_authoritative_engine_boots, 
                   in_data.v3.msg_authoritative_engine_time);
    }

    *packet_ptr = p1;
    return SNMP_SUCCESS;
}

// 解码 V3 PDU 头（contextEngineID/contextName/请求类型/请求ID）
static int decode_v3_pdu_header(unsigned char **packet_ptr) {
    unsigned char *p1 = *packet_ptr;
    unsigned int len;
    int bytes_used;

    // 解码 PDU 序列
    if ((bytes_used = asn_decode_sequence(p1, &len)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;

    // 解码 contextEngineID 与 contextName
    if ((bytes_used = asn_decode_octet_string(p1, &len)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used + len;

    if ((bytes_used = asn_decode_octet_string(p1, &len)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    // 保存 contextName（本机仅支持默认空 ""；非空不匹配的由 VACM 在访问判定时拒绝）
    if (len >= MAX_CONTEXT_NAME) len = MAX_CONTEXT_NAME - 1;
    memcpy(in_data.v3.msg_context_name, p1 + bytes_used, len);
    in_data.v3.msg_context_name[len] = '\0';
    in_data.v3.msg_context_name_len = len;
    p1 += bytes_used + len;

    // 解码 PDU 请求类型
    if ((bytes_used = asn_decode_request_type(p1, &in_data.v3.request_type, &len)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;

    // 解码请求 ID
    if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v3.request_id)) == 0) {
        return SNMP_ERROR_ASN_PARSE;
    }
    p1 += bytes_used;

    // 根据 PDU 类型解析不同字段（GetBulk 与其它）
    if (in_data.v3.request_type == GET_BULK_PDU) {
        if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v3.non_repeaters)) == 0) {
            return SNMP_ERROR_ASN_PARSE;
        }
        p1 += bytes_used;

        if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v3.max_repetitions)) == 0) {
            return SNMP_ERROR_ASN_PARSE;
        }
        p1 += bytes_used;

        in_data.v3.error_index = 0;
        in_data.v3.error_status = 0;
    } else {
        if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v3.error_status)) == 0) {
            return SNMP_ERROR_ASN_PARSE;
        }
        p1 += bytes_used;

        if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v3.error_index)) == 0) {
            return SNMP_ERROR_ASN_PARSE;
        }
        p1 += bytes_used;

        in_data.v3.non_repeaters = 0;
        in_data.v3.max_repetitions = 0;
    }

    *packet_ptr = p1;
    return SNMP_SUCCESS;
}


// varbindings between v1, v2c and v3 are the same so we can process them all in the same function
// 变量绑定表处理（v1/v2c/v3 共用）
int process_varbindings(unsigned char *in_varbindings, int in_varbindings_len, unsigned char *out_varbindings, int msg_version, int request_type, int non_repeaters, int max_repetitions, int *error_status, int *error_index)
{
    unsigned char *p1;
    unsigned int bytes_used;
    unsigned int len;
    int i;
    int temp;
    int set_type;
    void *set_value;
    int out_varbindings_len = 0;
    int viewType;               // VACM 视图类型：读/写/通知；<0 表示本帧无需 VACM 判定

    // 参数有效性检查
    if (!in_varbindings || !out_varbindings || !error_status || !error_index || in_varbindings_len <= 0) {
        return 0;
    }

    p1 = in_varbindings;
    *error_status = 0;
    *error_index = 0;
    viewType = vacm_view_type_for_request(request_type);

    // varbindings are encapsulated in a sequence, remove it first
    if ((bytes_used = asn_decode_sequence(p1, &len)) == 0)
        return 0;
    p1 += bytes_used;

    // now we process each var-binding
    while ((in_varbindings_len - (p1 - in_varbindings)) > 0)
    {
        // each var-binding is encapsulated in a sequence
        // and are comprised of an OID and a value
        if ((bytes_used = asn_decode_sequence(p1, &len)) == 0)
            break;
        p1 += bytes_used;

        // get oid
        if ((bytes_used = asn_decode_oid(p1, &vb_data.oid)) == 0)
            break;
        p1 += bytes_used;

        // get value
        if ((bytes_used = asn_decode_null(p1)) != 0)
        {
            set_type = ASN_NULL;
            set_value = NULL;
            p1 += bytes_used;
        }
        else if ((bytes_used = asn_decode_octet_string(p1, &len)) != 0)
        {
            set_type = ASN_OCTET_STRING;
            // 限制字符串长度，防止缓冲区溢出
            if (len >= OCTET_STRING_VB_LEN) {
                len = OCTET_STRING_VB_LEN - 1;
            }
            memcpy(vb_data.val.octet_string, p1 + bytes_used, len);
            vb_data.val.octet_string[len] = '\0';
            set_value = vb_data.val.octet_string;
            p1 += bytes_used + len;
        }
        else if ((bytes_used = asn_decode_int_type(p1, (unsigned int *)&set_type, &len)) != 0)
        {
            memcpy(&vb_data.val.intv, &len, sizeof(len));
            set_value = &vb_data.val.intv;
            p1 += bytes_used;
        }
        else if ((bytes_used = asn_decode_oid(p1, &vb_data.val.oid)) != 0)
        {
            set_value = &vb_data.val.oid;
            set_type = ASN_OID;
            p1 += bytes_used;
        }
        else
        {
            // debug_printf("snmp: Can't decode var binding type 0x%x\n", *p1);
            return 0;
        }

        // ===== VACM 逐 OID 访问控制（RFC 3415 三元模型）=====
        // 在真正访问 MIB 之前，按当前请求的安全上下文判定该 OID 是否允许访问。
        // 命中视图外 / 未授权视图 -> 该 varbind 回 NULL，PDU 级 error-status = noAccess(6)。
        if ((viewType > 0) &&
            !vacm_is_access_allowed(g_vacm_ctx.securityModel, g_vacm_ctx.securityName,
                                    g_vacm_ctx.contextName, g_vacm_ctx.securityLevel,
                                    viewType, &vb_data.oid))
        {
            if (*error_status == snmp_NO_ERROR) {
                *error_status = snmp_NO_ACCESS;     // = 6
                (*error_index)++;                   // 指向被拒的 varbind（1-based）
            }
            if ((temp = mib_add_null_oid(out_varbindings + out_varbindings_len, &vb_data.oid)) == 0)
                return 0;
            out_varbindings_len += temp;
            continue;                               // 跳过本 varbind 的 MIB 处理
        }

        // v2c/v3：每个 varbind 独立处理 —— 某个 varbind 失败不中断后面的，
        //         异常只体现在该 varbind 的值里（noSuchObject/noSuchInstance），
        //         PDU 的 error-status 必须保持 0。
        // v1   ：保持原有语义（任一失败即置 error-status，后续 varbind 补 NULL）。
        if ((*error_status == snmp_NO_ERROR) || (msg_version != 0))
        {
            if (((msg_version == 1) || (msg_version == 3)) && (request_type == GET_BULK_PDU))
            {
                if (non_repeaters > 0)
                {
                    /* prevent buffer overflow: stop if varbindings near limit */
                    if (out_varbindings_len + 64U >= SNMP_VARBIND_MAX) {
                        break;
                    }
                    if ((temp = mib_process_oid(out_varbindings + out_varbindings_len, &vb_data.oid, GET_NEXT_REQUEST_PDU, set_type, set_value, len, error_status)) == 0)
                        return 0;
                    out_varbindings_len += temp;
                    (*error_index)++;
                    non_repeaters--;
                }
                else
                {
                    for (i = 0; (i < max_repetitions) && (*error_status == snmp_NO_ERROR); i++)
                    {
                        /* prevent buffer overflow: stop if varbindings near limit */
                        if (out_varbindings_len + 64U >= SNMP_VARBIND_MAX) {
                            break;
                        }
                        if ((temp = mib_process_oid(out_varbindings + out_varbindings_len, &vb_data.oid, GET_NEXT_REQUEST_PDU, set_type, set_value, len, error_status)) == 0)
                            return 0;
                        out_varbindings_len += temp;
                        (*error_index)++;
                        non_repeaters--;
                    }
                }
            }
            else if (request_type == GET_RESPONSE_PDU)
            {
                // call call back function
                if ((cb_struct.wait_reply) && (cb_struct.request_cb != NULL))
                {
                    if ((in_data.msg_version == 0) || (in_data.msg_version == 1))
                    {
                        // check community
                        if (strcmp((const char *)cb_struct.community, (const char *)in_data.v1.community) != 0)
                        {
                            snmp_stats->badCommunityNames++;
                            return 0;
                        }
                    }
                    cb_struct.request_cb(&vb_data.oid, set_type, set_value, len);
                }
                return 0; // no reply to a GET_REQUEST_PDU
            }
            else
            {
                if (out_varbindings_len + 64U < SNMP_VARBIND_MAX) {
                    if ((temp = mib_process_oid(out_varbindings + out_varbindings_len, &vb_data.oid, request_type, set_type, set_value, len, error_status)) == 0)
                        return 0;
                    out_varbindings_len += temp;
                    (*error_index)++;
                }
            }
            // v2c/v3：清掉 varbind 内部产生的错误码，保证 PDU 的 error-status = 0；
            //         但 VACM 的 noAccess(6) 必须保留（访问拒绝是 PDU 级错误）。
            if ((msg_version != 0) && (*error_status != snmp_NO_ACCESS)) *error_status = snmp_NO_ERROR;
        }
        else // v1: had an error, just add NULL's for each additional var-binding
        {
            // debug_printf("Error: SNMP.c process_varbindings, one varbinding had a null value.\r\n");
            if ((temp = mib_add_null_oid(out_varbindings + out_varbindings_len, &vb_data.oid)) == 0)
                return 0;
            out_varbindings_len += temp;
        }
    }
    return out_varbindings_len;
}


// 处理 V3 报告请求

static int handle_v3_report_request(unsigned char *packet_out) {
    if (!cb_struct.wait_report) {
        return 0;
    }

    // 构造响应头
    out_data.v3.msg_version = SNMP_V3_VERSION;
    out_data.v3.msg_id = in_data.v3.msg_id;
    out_data.v3.msg_max_size = SNMP_MAX_LEN;
    out_data.v3.msg_flags = MSG_SEC_REP;
    
    if (is_valid_user_index(cb_struct.user_index)) {
        if (snmp_params->users[cb_struct.user_index].auth_type != AUTH_NONE)
            out_data.v3.msg_flags |= MSG_SEC_AUTH;
        if (snmp_params->users[cb_struct.user_index].priv_type != PRIV_NONE)
            out_data.v3.msg_flags |= MSG_SEC_PRIV;
    }
    
    out_data.v3.msg_security_model = SECURITY_MODEL_USM;
    safe_memcpy(out_data.v3.msg_authoritative_engine_id, 
               in_data.v3.msg_authoritative_engine_id, 
               MAX_ENGINE_ID, in_data.v3.msg_authoritative_engine_id_len);
    out_data.v3.msg_authoritative_engine_id_len = in_data.v3.msg_authoritative_engine_id_len;
    out_data.v3.msg_authoritative_engine_boots = in_data.v3.msg_authoritative_engine_boots;
    out_data.v3.msg_authoritative_engine_time = in_data.v3.msg_authoritative_engine_time;
    
    if (is_valid_user_index(cb_struct.user_index)) {
        safe_memcpy(out_data.v3.msg_username, 
                   snmp_params->users[cb_struct.user_index].username, 
                   MAX_USERNAME_LEN, MAX_USERNAME_LEN - 1);
    }
    
    out_data.v3.request_type = GET_REQUEST_PDU;
    out_data.v3.request_id = in_data.v3.request_id;
    out_data.v3.error_status = 0;
    out_data.v3.error_index = 0;
    
    if (is_valid_user_index(cb_struct.user_index)) {
        out_data.v3.user = &snmp_params->users[cb_struct.user_index];
    }
    
    out_data.v3.var_bindings = snmp_varbindings;
    out_data.v3.non_repeaters = 0;
    out_data.v3.max_repetitions = 0;

    // 添加 NULL 变量绑定
    out_data.v3.var_bindings_len = mib_add_var_binding(snmp_varbindings, 0, &cb_struct.oid, 0, ASN_NULL);

    cb_struct.wait_report = 0;
    cb_struct.wait_reply = 1;

    return build_snmp_v3(packet_out, &out_data);
}

// 处理 V3 普通请求
static int handle_v3_normal_request(unsigned char **packet_ptr, unsigned int remaining_len, 
                                   unsigned int user_index, unsigned char *packet_out) {
    unsigned char *p1 = *packet_ptr;
    
    // 处理变量绑定
    out_data.v3.var_bindings_len = process_varbindings(p1, remaining_len, 
                                                     snmp_varbindings, in_data.v3.msg_version, 
                                                     in_data.v3.request_type, in_data.v3.non_repeaters, 
                                                     in_data.v3.max_repetitions, 
                                                     (int *)&out_data.v3.error_status, 
                                                     (int *)&out_data.v3.error_index);

    if (out_data.v3.var_bindings_len <= 0) {
        return 0;
    }

    // 构造响应
    out_data.v3.msg_version = SNMP_V3_VERSION;
    out_data.v3.msg_id = in_data.v3.msg_id;
    out_data.v3.msg_max_size = SNMP_MAX_LEN;
    out_data.v3.msg_flags = 0;
    
    if (is_valid_user_index(user_index)) {
        if (snmp_params->users[user_index].auth_type != AUTH_NONE)
            out_data.v3.msg_flags |= MSG_SEC_AUTH;
        if (snmp_params->users[user_index].priv_type != PRIV_NONE)
            out_data.v3.msg_flags |= MSG_SEC_PRIV;
    }
    
    out_data.v3.msg_security_model = SECURITY_MODEL_USM;
    
    if (snmp_params) {
        safe_memcpy(out_data.v3.msg_authoritative_engine_id, snmp_params->engine_id, 
                   MAX_ENGINE_ID, snmp_params->engine_id_len);
        out_data.v3.msg_authoritative_engine_id_len = snmp_params->engine_id_len;
    }
    
    out_data.v3.msg_authoritative_engine_boots = in_data.v3.msg_authoritative_engine_boots;
    out_data.v3.msg_authoritative_engine_time = in_data.v3.msg_authoritative_engine_time;
    
    if (is_valid_user_index(user_index)) {
        safe_memcpy(out_data.v3.msg_username, snmp_params->users[user_index].username, 
                   MAX_USERNAME_LEN, MAX_USERNAME_LEN - 1);
    }
    
    out_data.v3.request_type = GET_RESPONSE_PDU;
    out_data.v3.request_id = in_data.v3.request_id;
    // 回显收到的 contextName（本机仅支持空 ""）
    out_data.v3.msg_context_name_len = in_data.v3.msg_context_name_len;
    memcpy(out_data.v3.msg_context_name, in_data.v3.msg_context_name, in_data.v3.msg_context_name_len);
    out_data.v3.user = is_valid_user_index(user_index) ? &snmp_params->users[user_index] : NULL;
    out_data.v3.var_bindings = snmp_varbindings;
    out_data.v3.non_repeaters = in_data.v3.non_repeaters;
    out_data.v3.max_repetitions = in_data.v3.max_repetitions;

    {
        int len = build_snmp_v3(packet_out, &out_data);

        // 11.28 snmpOutGetResponses：只统计"GET 家族的应答"。
        // SET 的应答、REPORT、权限拒绝的 noAccess 应答都不是 GetResponse（RFC 1213）。
        if ((len > 0) && (snmp_stats) &&
            ((in_data.v3.request_type == GET_REQUEST_PDU) ||
             (in_data.v3.request_type == GET_NEXT_REQUEST_PDU) ||
             (in_data.v3.request_type == GET_BULK_PDU))) {
            snmp_stats->out.getResponses++;
        }

        return len;
    }
}

// 权限不足的应答：按 RFC 3416 回 GetResponse，error-status = noAccess(6)、error-index = 1，
// 变量绑定表为空（error-status 非 0 且非 tooBig 时，varbind 必须为空）。
// 严禁用 v3 REPORT 表达"权限不足"：USM 的 6 个计数器（1.3.6.1.6.3.15.1.1.1~6）没有权限项，
// 硬套 RPT_ERR_AUTH_FAIL 会被客户/NMS 误读成"认证失败/密码错误"。
static int build_v3_access_denied(unsigned char *packet_out, unsigned int user_index) {
    out_data.v3.msg_version = SNMP_V3_VERSION;
    out_data.v3.msg_id = in_data.v3.msg_id;
    out_data.v3.msg_max_size = SNMP_MAX_LEN;
    out_data.v3.msg_flags = 0;

    if (is_valid_user_index(user_index)) {
        if (snmp_params->users[user_index].auth_type != AUTH_NONE)
            out_data.v3.msg_flags |= MSG_SEC_AUTH;
        if (snmp_params->users[user_index].priv_type != PRIV_NONE)
            out_data.v3.msg_flags |= MSG_SEC_PRIV;
    }

    out_data.v3.msg_security_model = SECURITY_MODEL_USM;

    if (snmp_params) {
        safe_memcpy(out_data.v3.msg_authoritative_engine_id, snmp_params->engine_id,
                   MAX_ENGINE_ID, snmp_params->engine_id_len);
        out_data.v3.msg_authoritative_engine_id_len = snmp_params->engine_id_len;
    }

    out_data.v3.msg_authoritative_engine_boots = in_data.v3.msg_authoritative_engine_boots;
    out_data.v3.msg_authoritative_engine_time = in_data.v3.msg_authoritative_engine_time;

    if (is_valid_user_index(user_index)) {
        safe_memcpy(out_data.v3.msg_username, snmp_params->users[user_index].username,
                   MAX_USERNAME_LEN, MAX_USERNAME_LEN - 1);
    }

    out_data.v3.request_type = GET_RESPONSE_PDU;
    out_data.v3.request_id = in_data.v3.request_id;
    // 回显收到的 contextName（本机仅支持空 ""）
    out_data.v3.msg_context_name_len = in_data.v3.msg_context_name_len;
    memcpy(out_data.v3.msg_context_name, in_data.v3.msg_context_name, in_data.v3.msg_context_name_len);
    out_data.v3.user = is_valid_user_index(user_index) ? &snmp_params->users[user_index] : NULL;
    out_data.v3.var_bindings = snmp_varbindings;
    out_data.v3.var_bindings_len = 0;
    out_data.v3.non_repeaters = 0;
    out_data.v3.max_repetitions = 0;
    out_data.v3.error_status = snmp_NO_ACCESS;   /* = 6 */
    out_data.v3.error_index = 1;

    return build_snmp_v3(packet_out, &out_data);
}

/* 认证失败 trap（authenticationFailure, 1.3.6.1.6.3.1.1.5.5）的限流状态。
   一串错误密码就会产生成百上千个 REPORT；若每个都发 trap，设备会变成 trap 放大器
   （RFC 3414 亦建议对认证失败上报做限流）。这里限制最小间隔 AUTH_FAIL_TRAP_MIN_GAP 秒。*/
#define AUTH_FAIL_TRAP_MIN_GAP 10
static unsigned char s_authFailTrapArmed = 0;
static unsigned int  s_authFailTrapLast  = 0;

// 构造 V3 错误报告
static int build_v3_error_report(unsigned char *packet_out, unsigned int report_error) {
    // 构造响应头
    out_data.v3.msg_version = SNMP_V3_VERSION;
    out_data.v3.msg_id = in_data.v3.msg_id;
    out_data.v3.msg_max_size = SNMP_MAX_LEN;
    out_data.v3.msg_flags = 0;
    out_data.v3.msg_security_model = SECURITY_MODEL_USM;
    
    if (snmp_params) {
        safe_memcpy(out_data.v3.msg_authoritative_engine_id, snmp_params->engine_id,
                   MAX_ENGINE_ID, snmp_params->engine_id_len);
        out_data.v3.msg_authoritative_engine_id_len = snmp_params->engine_id_len;
        out_data.v3.msg_authoritative_engine_boots = snmp_params->boots;
        out_data.v3.user = &snmp_params->users[0];
    }
    
    out_data.v3.msg_authoritative_engine_time = gtimeCount1s;
    out_data.v3.msg_username[0] = '\0';
    out_data.v3.request_type = REPORT_PDU;
    out_data.v3.request_id = in_data.v3.request_id;
    // 回显收到的 contextName（REPORT 也需回显，保持与请求一致）
    out_data.v3.msg_context_name_len = in_data.v3.msg_context_name_len;
    memcpy(out_data.v3.msg_context_name, in_data.v3.msg_context_name, in_data.v3.msg_context_name_len);
    out_data.v3.error_status = 0;
    out_data.v3.error_index = 0;

    // 真正发生一次 v3 错误，才累加对应的 USM 计数器（读计数器时绝不自增）。
    // 必须放在下面 mib_process_oid() 之前：REPORT 里携带的值要包含"本次"这次错误。
    if ((report_error > RPT_ERR_NONE) && (report_error < RPT_ERR_LAST_ONE)) {
        snmp_v3_oid_errors[report_error]++;
    }

    // 认证失败上报 authenticationFailure trap（RFC 3414 §5 / RFC 3418）：
    // 只对"认证类"错误发 —— 安全等级不符(1)/用户不存在(3)/摘要错(5)/解密错(6)。
    // 明确排除：
    //   RPT_ERR_ENG_ID(4)  —— 引擎发现（空 engineID）是正常流程，逐个发 trap 会刷屏；
    //   RPT_ERR_TIME_WIN(2)—— RFC 3414 §3.2 只要求回 REPORT 供时间重同步，不算认证失败。
    if ((report_error == RPT_ERR_SEC_LVL) || (report_error == RPT_ERR_SEC_NAME) ||
        (report_error == RPT_ERR_AUTH_FAIL) || (report_error == RPT_ERR_DEC_ERR)) {
        unsigned int now = (unsigned int)gtimeCount1s;
        if (snmp_params && snmp_params->authen_traps_enabled &&
            ((s_authFailTrapArmed == 0) ||
             ((now - s_authFailTrapLast) >= AUTH_FAIL_TRAP_MIN_GAP))) {
            s_authFailTrapArmed = 1;
            s_authFailTrapLast  = now;
            snmp_notify_auth_failure();
        }
    }

    // 设置错误 OID
    memcpy(vb_data.oid.val, rpt_err_oid, sizeof(rpt_err_oid));
    vb_data.oid.len = sizeof(rpt_err_oid) / sizeof(unsigned int);
    vb_data.oid.val[RPT_ERR_INDEX] = report_error;

    // 添加错误变量绑定
    out_data.v3.var_bindings = snmp_varbindings;
    out_data.v3.var_bindings_len = mib_process_oid(out_data.v3.var_bindings, &vb_data.oid, 
                                                 REPORT_PDU, 0, 0, 0, 
                                                 (int *)&out_data.v3.error_status);
    if (out_data.v3.var_bindings_len == 0) {
        return 0;
    }

    return build_snmp_v3(packet_out, &out_data);
}

// ==================== 主处理流程 ====================

// 解析并处理 V3 消息的主函数
static int snmp_process_v3(unsigned char *packet_in, unsigned int in_length, unsigned char *packet_out) {
    unsigned char *p1;
    unsigned int remaining_len;
    unsigned int user_index;
    unsigned int report_error;
    int result;

    // 1. 输入参数校验
    if ((result = validate_input_params(packet_in, in_length, packet_out)) != SNMP_SUCCESS) {
        return 0;
    }

    p1 = packet_in;
    remaining_len = in_length;

    // 2. 解码全局头
    if ((result = decode_v3_global_header(&p1, &remaining_len)) != SNMP_SUCCESS) {
        return 0;
    }

    // 3. 解码消息头
    if ((result = decode_v3_message_header(&p1, &remaining_len)) != SNMP_SUCCESS) {
        return 0;
    }

    // 4. 解码安全参数
    if ((result = process_v3_security_parameters(&p1, &remaining_len, &user_index)) != SNMP_SUCCESS) {
        return 0;
    }

    // 5. 引擎 ID 校验（RFC 3414 §3.2 第 2 步 / §4 引擎发现）—— 必须排在用户名之前。
    //    空 engineID / 未知 engineID 的"引擎发现"请求要回 usmStatsUnknownEngineIDs(...1.1.4.0)。
    report_error = validate_v3_engine_id();
    if (report_error != RPT_ERR_NONE) {
        return build_v3_error_report(packet_out, report_error);
    }

    // 6. 用户安全标志验证（认证/隐私等级）
    report_error = validate_v3_user_security(user_index);
    if (report_error != RPT_ERR_NONE) {
        return build_v3_error_report(packet_out, report_error);
    }

    // 7. 时间窗口 / boots 校验（150 秒）
    report_error = validate_v3_time_window();
    if (report_error != RPT_ERR_NONE) {
        return build_v3_error_report(packet_out, report_error);
    }

    // 8. 用户名验证：MAX_SNMPV3_USERS 才是"未找到"的哨兵（0 是合法索引，不能再用 0 判断）
    if (user_index >= MAX_SNMPV3_USERS) {
        return build_v3_error_report(packet_out, RPT_ERR_SEC_NAME);
    }

    // 7.5 报文认证（HMAC）校验 —— 新增。
    //     必须在本步之前完成"引擎参数校验"，且必须在第 8 步"解密"之前执行：
    //     发送侧是先加密、后对整条报文算摘要，摘要覆盖的是密文。
    report_error = verify_v3_message_auth(packet_in, in_length, user_index);
    if (report_error != RPT_ERR_NONE) {
        return build_v3_error_report(packet_out, report_error);
    }

    // 8. 解密加密 PDU
    if ((result = process_v3_encrypted_pdu(&p1, user_index)) != SNMP_SUCCESS) {
        return 0;
    }

    // 9. 解码 PDU 头
    if ((result = decode_v3_pdu_header(&p1)) != SNMP_SUCCESS) {
        return 0;
    }

    // 9.5 contextName 校验：本机仅支持默认空上下文 ""。
    //     非空且不匹配的 contextName（RFC 3415 无对应 vacmAccess 项）-> noAccess。
    if (in_data.v3.msg_context_name_len != 0) {
        return build_v3_access_denied(packet_out, user_index);
    }

    // 9.6 设置 VACM 安全上下文：v3 以 username 作为 securityName，安全级别由 msg_flags 推导，
    //     contextName 取本帧解码所得（已在上一步校验）。后续 process_varbindings 逐 OID 判定。
    g_vacm_ctx.securityModel = SECURITY_MODEL_USM;
    strncpy(g_vacm_ctx.securityName, (const char *)in_data.v3.msg_username, sizeof(g_vacm_ctx.securityName) - 1);
    g_vacm_ctx.securityName[sizeof(g_vacm_ctx.securityName) - 1] = '\0';
    g_vacm_ctx.securityLevel = SEC_LEVEL_NOAUTHNOPRIV;
    if (in_data.v3.msg_flags & MSG_SEC_PRIV)      g_vacm_ctx.securityLevel = SEC_LEVEL_AUTHPRIV;
    else if (in_data.v3.msg_flags & MSG_SEC_AUTH) g_vacm_ctx.securityLevel = SEC_LEVEL_AUTHNOPRIV;
    strncpy(g_vacm_ctx.contextName, (const char *)in_data.v3.msg_context_name, sizeof(g_vacm_ctx.contextName) - 1);
    g_vacm_ctx.contextName[sizeof(g_vacm_ctx.contextName) - 1] = '\0';

    // 10. 用户权限验证
    if ((in_data.v3.request_type != REPORT_PDU) && (in_data.v3.request_type != GET_RESPONSE_PDU)) {
        // 检查用户权限
        report_error = check_v3_user_permissions(user_index, in_data.v3.request_type);
        if (report_error != RPT_ERR_NONE) {
            // 权限不足不是 USM 错误：USM 的 6 个计数器里没有"权限"这一项。
            // 原来回 REPORT + RPT_ERR_AUTH_FAIL 会被客户/NMS 误读成"密码错误"，
            // 还会污染 usmStatsWrongDigests。这里改为回 GetResponse + noAccess(6)，
            // 与 rfc_1066.c 里 MIB 层自带的 *error = snmp_NO_ACCESS 语义一致。
            return build_v3_access_denied(packet_out, user_index);
        }

        // 校验错误状态字段
        if (in_data.v3.error_status != 0 || in_data.v3.error_index != 0) {
            return 0;
        }
    }

    // 11. 按请求类型分发处理
    if (in_data.v3.request_type == REPORT_PDU) {
        return handle_v3_report_request(packet_out);
    } else {
        return handle_v3_normal_request(&p1, remaining_len - (p1 - packet_in), user_index, packet_out);
    }
}



// process a v1/v2c message
static int snmp_process_v1(unsigned char *packet_in, unsigned int in_length, unsigned char *packet_out)
{
    /* v1/v2c 已按设计要求关闭（见 snmp_process 的 v2c 分支），本实现保留备用。
       这句自引用只为消除编译告警 #177-D "declared but never referenced"。 */
    (void)snmp_process_v1;

    unsigned char *p1;
    unsigned int len;
    int bytes_used;

    // Check input parameters
    if (!packet_in || !packet_out || in_length == 0) {
        return 0;
    }

    // The header consists of an ASN.1 sequence containing:
    // INTEGER: Version
    // OCTET STRING: Community
    // ANY: Data

    p1 = packet_in;

    if ((bytes_used = asn_decode_sequence(p1, &len)) == 0)
        return 0;
    p1 += bytes_used;

    if (len != in_length - bytes_used)
    {
        // debug_printf("snmp: length not equal to packet length\n");
        snmp_stats->asnParseErrs++;
        return 0;
    }

    // the next 2 bytes should be a type2 with a length of 1 and a value of 0
    // to indicate a primitive integer of length 1 and value 0 for the SNMP
    // version.  Anything else is wrong
    if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v1.msg_version)) == 0)
    {
        snmp_stats->asnParseErrs++;
        return 0;
    }

    if ((in_data.v1.msg_version != 0) && (in_data.v1.msg_version != 1))
    {
        // debug_printf("snmp: bad version number: %d\n", in_data.v1.msg_version);
        snmp_stats->badVersions++;
        return 0;
    }
    p1 += bytes_used;

    // the next value should be a type 0x04 for the OCTET STRING
    // followed by our community name
    if ((bytes_used = asn_decode_octet_string(p1, &len)) == 0)
    {
        snmp_stats->asnParseErrs++;
        return 0;
    }
    p1 += bytes_used;

    // set community name
    if (len >= MAX_COMMUNITY_NAME) {
        len = MAX_COMMUNITY_NAME - 1;
    }
    memcpy(in_data.v1.community, p1, len);
    in_data.v1.community[len] = '\0';
    p1 += len; // take up slack from community name

    // 设置 VACM 安全上下文（N16：团体字可配置后，真实团体名 → 组表内部规范名映射）：
    //   匹配 read_community  -> "public"  （roGroup，只读视图）
    //   匹配 write_community -> "private" （rwGroup，读写视图）
    //   都不匹配             -> ""        （VACM 默认拒绝；前置校验已计 badCommunityNames/Uses）
    // 组表（snmp_vacm.c）仍锚定规范名 public/private —— 团体字改名无需动 VACM 三元模型。
    // 安全级别恒为 noAuthNoPriv（团体字无认证/加密概念），contextName 恒为空 ""
    // （v1/v2c PDU 无 contextName 字段，按 RFC 视为空）。后续 process_varbindings 逐 OID 判定。
    g_vacm_ctx.securityModel = (in_data.v1.msg_version == 0) ? SECURITY_MODEL_V1 : SECURITY_MODEL_V2C;
    if (strcmp((const char *)in_data.v1.community, (const char *)snmp_params->read_community) == 0) {
        strcpy(g_vacm_ctx.securityName, "public");
    }
    else if (strcmp((const char *)in_data.v1.community, (const char *)snmp_params->write_community) == 0) {
        strcpy(g_vacm_ctx.securityName, "private");
    }
    else {
        g_vacm_ctx.securityName[0] = '\0';
    }
    g_vacm_ctx.securityLevel = SEC_LEVEL_NOAUTHNOPRIV;
    g_vacm_ctx.contextName[0] = '\0';

    // get PDU packet type
    if ((bytes_used = asn_decode_request_type(p1, &in_data.v1.request_type, &len)) == 0)
    {
        snmp_stats->asnParseErrs++;
        return 0;
    }
    p1 += bytes_used;

    if ((in_data.v1.request_type != GET_RESPONSE_PDU) && (in_data.v1.request_type != GET_REQUEST_PDU) && (in_data.v1.request_type != SET_REQUEST_PDU) && (in_data.v1.request_type != GET_NEXT_REQUEST_PDU))
    {
        if ((in_data.v1.msg_version == 1) && (in_data.v1.request_type != GET_BULK_PDU))
        {
            // debug_printf("snmp: Unsupported or unknown RequestPDU %x\n", in_data.v1.request_type);
            return 0;
        }
    }

    // Verify Community
    switch (in_data.v1.request_type)
    {
    // GET 家族：共用"读团体字"校验（原来靠 case 穿透实现）。
    // 但穿透会把 3 个计数器各自 +1（一个 GET 同时计入 getResponses/getRequests/
    // getNexts），使 11.15/11.16/11.18 无法单独判读 —— 而现场正是靠它们判断
    // 对方 NMS 用的是 GET 还是 GETNEXT。这里改成各计一次。
    case GET_RESPONSE_PDU:
        snmp_stats->in.getResponses++;
        if (strcmp((char *)in_data.v1.community, (char *)snmp_params->read_community) != 0)
        {
            // debug_printf("snmp: Invalid Read Community: Got '%s' need '%s'\r\n", in_data.v1.community, snmp_params->read_community);
            snmp_stats->badCommunityNames++;
            return 0;
        }
        break;
    case GET_REQUEST_PDU:
        snmp_stats->in.getRequests++;
        if (strcmp((char *)in_data.v1.community, (char *)snmp_params->read_community) != 0)
        {
            // debug_printf("snmp: Invalid Read Community: Got '%s' need '%s'\r\n", in_data.v1.community, snmp_params->read_community);
            snmp_stats->badCommunityNames++;
            return 0;
        }
        break;
    case GET_NEXT_REQUEST_PDU:
    case GET_BULK_PDU:  // v2c 的 GETBULK 也属于"遍历"，计入 getNexts
        snmp_stats->in.getNexts++;
        if (strcmp((char *)in_data.v1.community, (char *)snmp_params->read_community) != 0)
        {
            // debug_printf("snmp: Invalid Read Community: Got '%s' need '%s'\r\n", in_data.v1.community, snmp_params->read_community);
            snmp_stats->badCommunityNames++;
            return 0;
        }
        break;

    case SET_REQUEST_PDU:
        snmp_stats->in.setRequests++;
        if (strcmp((char *)in_data.v1.community, (char *)snmp_params->write_community) != 0)
        {
            // debug_printf("snmp: Invalid Write Community: Got '%s' need '%s'\r\n", in_data.v1.community, snmp_params->write_community);
            // 写团体字不对。按 RFC 3418 分两档计入，便于现场区分"密码错"还是"越权"：
            //   11.4 snmpInBadCommunityNames：community 名字根本不认识（完全错的团体字）
            //   11.5 snmpInBadCommunityUses ：名字认识（如只读的 read_community）但该操作不被允许
            if (strcmp((char *)in_data.v1.community, (char *)snmp_params->read_community) == 0)
            {
                snmp_stats->badCommunityUses++;
            }
            else
            {
                snmp_stats->badCommunityNames++;
            }
            return 0; // 行为不变：仍然是静默丢弃、不回包
        }
        break;

    default:
        // debug_printf("snmp: Unchecked request type %d\r\n", in_data.v1.request_type);
        break;
    }

    // check the PDU length against the bytes left in the packet
    if ((in_length - (p1 - packet_in)) != len)
    {
        // debug_printf("snmp: invalid byte count, bytes_left=%d, pdu_bytes=%d\n", (in_length-(p1-packet_in)), len);
        snmp_stats->asnParseErrs++;
        return 0;
    }

    // get request id
    if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v1.request_id)) == 0)
    {
        snmp_stats->asnParseErrs++;
        return 0;
    }
    p1 += bytes_used;

    if ((in_data.v1.msg_version == 1) && (in_data.v1.request_type == GET_BULK_PDU)) // get other vals
    {
        // get non-repeaters
        if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v1.non_repeaters)) == 0)
        {
            snmp_stats->asnParseErrs++;
            return 0;
        }
        p1 += bytes_used;

        // get max-repetitions
        if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v1.max_repetitions)) == 0)
        {
            snmp_stats->asnParseErrs++;
            return 0;
        }
        p1 += bytes_used;
    }
    else // error number and index not in version 2c getBulkPDU
    {
        // get error number
        if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v1.error_status)) == 0)
        {
            snmp_stats->asnParseErrs++;
            return 0;
        }
        p1 += bytes_used;

        // get error index
        if ((bytes_used = asn_decode_int(p1, ASN_INT, &in_data.v1.error_index)) == 0)
        {
            snmp_stats->asnParseErrs++;
            return 0;
        }
        p1 += bytes_used;
    }

    out_data.v1.var_bindings = snmp_varbindings;
    out_data.v1.var_bindings_len = process_varbindings(p1, in_length - (p1 - packet_in), out_data.v1.var_bindings, in_data.v1.msg_version, in_data.v1.request_type, in_data.v1.non_repeaters, in_data.v1.max_repetitions, (int *)&out_data.v1.error_status, (int *)&out_data.v1.error_index);
    // we've process all the varbindings, now to build the reply packet and send it
    if (out_data.v1.var_bindings_len > 0)
    {
        // build reply packet
        out_data.v1.msg_version = in_data.v1.msg_version;
        strncpy((char *)out_data.v1.community, (const char *)in_data.v1.community, MAX_COMMUNITY_NAME - 1);
        out_data.v1.community[MAX_COMMUNITY_NAME - 1] = '\0';
        out_data.v1.request_type = GET_RESPONSE_PDU;
        out_data.v1.request_id = in_data.v1.request_id;
        out_data.v1.non_repeaters = 0;
        out_data.v1.max_repetitions = 0;

        return build_snmp_v2c(packet_out, &out_data);
    }

    return 0;
}

int snmp_process(unsigned char *packet_in, unsigned int length_in, unsigned char *packet_out)
{
    int bytes_used;
    unsigned int len;
    unsigned int version_number;
    unsigned char *p1;

    // Check input parameters
    if (!packet_in || !packet_out || length_in == 0) {
        snmp_stats->asnParseErrs++;
        return 0;
    }

    // snmpInPkts (1.3.6.1.2.1.11.1.0)：收到的 SNMP 报文总数。
    // 原来从不累加、恒为 0，NMS 会误判设备没有收包。
    if (snmp_stats) snmp_stats->in.packets++;

    // The header consists of an ASN.1 sequence containing:
    // INTEGER: Version
    // OCTET STRING: Community
    // ANY: Data

    p1 = packet_in;

    if ((bytes_used = asn_decode_sequence(p1, &len)) == 0)
    {
        snmp_stats->asnParseErrs++;
        return 0;
    }
    p1 += bytes_used;

    if (len != length_in - bytes_used)
    {
        // debug_printf("snmp: length not equal to packet length\n");
        snmp_stats->asnParseErrs++;
        return 0;
    }

    // the next 2 bytes should be a type2 with a length of 1 and a value of 0
    // to indicate a primitive integer of length 1 and value 0 for the SNMP
    // version.  Anything else is wrong
    if ((bytes_used = asn_decode_int(p1, ASN_INT, &version_number)) == 0)
    {
        snmp_stats->asnParseErrs++;
        return 0;
    }

    if ((version_number == 0) || (version_number == 1))
    {
        // 放开 v1/v2c：SNMPv1 / SNMPv2c 走 community + VACM（由 snmp_process_v1 处理）。
        // 受 enable_v1v2c 开关控制：关闭后保持"仅 v3"的安全姿态（静默丢弃 + 计数）。
        if (snmp_params->enable_v1v2c)
        {
            return snmp_process_v1(packet_in, length_in, packet_out);
        }
        if (snmp_stats)
        {
            snmp_stats->badVersions++;
            snmp_stats->silentDrops++;
        }
        return 0;
    }
    else if (version_number == 3)
    {
        if (snmp_params->use_v3)
        {
            return snmp_process_v3(packet_in, length_in, packet_out);
        }
        else
        {
            // debug_printf("Received V3 SNMP, but V3 is disabled\r\n");
            return 0;
        }
    }
    else
    {
        snmp_stats->badVersions++;
        return 0;
    }
    
    return 0;
}
