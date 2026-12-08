#ifndef SNMP_H
#define SNMP_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "snmp_types.h"
#include "../asn1/asn.1.h"
#include "../crypto/md5/md5.h"
#include "../crypto/des/des.h"
#include "../crypto/aes/snmp_aes.h"
#include "../crypto/des/snmp_des.h"
#include "../crypto/sha1/snmp_sha1.h"
#include "../crypto/sha1/sha256.h"
#include "../crypto/hmac/hmac_md5.h"
#define SHA_1

#define SNMP_PORT 161
#define SNMP_MAX_LEN 768
#define SNMP_VARBIND_MAX (SNMP_MAX_LEN - 128)  /* leave headroom for SNMP header */
#define SNMP_TRAP_PORT 162

#define SNMPV3_BUF_MAX 768
    typedef struct
    {
        _oid oid;
        unsigned int data_length;
        void *data;
        int type;
			} _trap_varbinding;

    typedef int (*snmp_cb)(_oid *oid, int type, void *val, int val_len);

    /******* SNMP CONFIGURATION **************/

#define AUTH_NONE 0
#define AUTH_MD5 1
#define AUTH_SHA 2

#define PRIV_NONE 0
#define PRIV_DES 1
#define PRIV_AES 2

#define NUM_SNMP_BUFFERS 5

#define MAX_COMMUNITY_NAME 20
#define MAX_ENGINE_ID 20
/* P1: user table is fixed at 4 accounts -- admin(READ_WRITE) + USER1..3(READ).
   All of them use AUTH_SHA + PRIV_AES. Keep this in sync with snmp_parameters.users[]. */
#define MAX_SNMPV3_USERS 4
#define MAX_USERNAME_LEN 20
#define MAX_PASSWORD_LEN 20

#define USER_LEVEL_NONE 0
#define USER_LEVEL_READ 1
#define USER_LEVEL_READ_WRITE 2

#define SNMP_LAN_ENABLED 0x01
#define SNMP_WAN_ENABLED 0x02

// SNMP v3 Security defines
#define MSG_SEC_AUTH 0x01
#define MSG_SEC_PRIV 0x02
#define MSG_SEC_REP 0x04

// 安全模型（securityModel）：v1=1, v2c=2, USM=3
#define SECURITY_MODEL_V1  1
#define SECURITY_MODEL_V2C 2
#define SECURITY_MODEL_USM 3

// 安全级别（securityLevel，RFC 3414 §5）：noAuthNoPriv/authNoPriv/authPriv
#define SEC_LEVEL_NOAUTHNOPRIV 1
#define SEC_LEVEL_AUTHNOPRIV   2
#define SEC_LEVEL_AUTHPRIV     3

// VACM 视图类型（viewType，RFC 3415）
#define VACM_VIEW_READ   1
#define VACM_VIEW_WRITE  2
#define VACM_VIEW_NOTIFY 3

// contextName 最大长度（本机仅支持默认空上下文 ""）
#define MAX_CONTEXT_NAME 32

// v3 error OID stuff
// ERROR OID values for snmp v3
#define RPT_ERR_NONE 0
#define RPT_ERR_SEC_LVL 1
#define RPT_ERR_TIME_WIN 2
#define RPT_ERR_SEC_NAME 3
#define RPT_ERR_ENG_ID 4
#define RPT_ERR_AUTH_FAIL 5
#define RPT_ERR_DEC_ERR 6
#define RPT_ERR_LAST_ONE 7

#define RPT_ERR_INDEX 9

    // niver niver niver, oose de 1st ooser
    typedef struct
    {
        char username[MAX_PASSWORD_LEN];
        char auth_pass[MAX_PASSWORD_LEN];
        char priv_pass[MAX_PASSWORD_LEN];
        unsigned char auth_type;
        unsigned char priv_type;
        unsigned char auth_key[20];
        unsigned char priv_key[20];
        unsigned char user_level;
        unsigned char enabled;      // 账户使能：1=启用（可认证 + 上报 trap）0=禁用
                                    // 由参数 SNMP_USER_EN1..4 持久化，见 SnmpNetLoadFromParam()
    } _snmpv3_user;

#define MAX_TRAP_TARGETS 5

    typedef struct
    {
        unsigned char target_ip[4]; // Ŀ��IP��ַ
        unsigned short target_port; // Ŀ��˿� (Ĭ��162)
        unsigned char enabled;      // �Ƿ�����
        unsigned int user_index;    // ʹ�õ��û�����
    } _trap_target;

    typedef struct
    {
        unsigned char enabled;     // SNMP�ܿ��أ�1=���� 0=�ر�
        unsigned char OLD1;        // �ɰ汾�����ֶΣ���ʵ�����ã�
        unsigned char use_v3;      // 1=ʹ��SNMPv3  0=ʹ��v2c
        unsigned char enable_v1v2c;// 1=ͬʱ����SNMPv1/v2c  0=�رգ�����v3
        char read_community[MAX_COMMUNITY_NAME];    // v2cֻ��������
        char write_community[MAX_COMMUNITY_NAME];   // v2c��д������
        unsigned char engine_id[MAX_ENGINE_ID];     // SNMPv3����ID���豸Ψһ��ʶ��
        unsigned int engine_id_len;                 // ����ID���ȣ��̶�12�ֽڣ�
        unsigned int boots;                         // �豸����������v3��ȫ�ã�
        unsigned char traps_enabled;                // Trap�ܿ��أ�1=�������͸澯
        // ɾ����һ��trap_ip�ֶ�
        // unsigned char trap_ip[4];
        unsigned char authen_traps_enabled;         // 11.30 snmpEnableAuthenTraps: 1=enabled, 0=disabled.
                                                    // Gates ONLY the authenticationFailure trap (RFC 3418);
                                                    // unrelated to alarm traps (those are per-target enabled).
        unsigned char current_user_index;

        // ����TrapĿ���б�
        _trap_target trap_targets[MAX_TRAP_TARGETS];
        _snmpv3_user users[MAX_SNMPV3_USERS];
    } _snmp_params;

#define MAX_MSG_AUTH_PARAM 20
#define MAX_MSG_PRIV_PARAM 20
#define OCTET_STRING_VB_LEN 100

    typedef union
    {
        struct
        {
            // AUTH data structures
            // Hmac hmac;
            unsigned char password_buf[72];
            union
            {
                md5_ctx md5;
#ifdef SHA_1
                SHA1_CTX sha;
#else
            SHA256_CTX sha256;
#endif
            } t;

            unsigned char digest[20];
        } auth;

        struct
        {
            // PRIV data structures
            union
            {
                // Des des;
                AES_CTX aes;
                // struct AES_ctx aes;
            } t;
            unsigned char key[16];
            unsigned char iv[16];
        } priv;
    } _auth_priv_str;

    typedef struct
    {
        unsigned int msg_version;
        unsigned char community[MAX_COMMUNITY_NAME];
        _oid enterprise;
        unsigned int generic_trap;
        unsigned int specific_trap;
        unsigned int request_type;
        unsigned int request_id;
        unsigned int error_status;
        unsigned int error_index;
        unsigned int non_repeaters;
        unsigned int max_repetitions;
        unsigned char *var_bindings;
        unsigned int var_bindings_len;
    } _v1_struct;

    typedef struct
    {
        unsigned int msg_version;
        unsigned int msg_id;
        unsigned int msg_max_size;
        unsigned int msg_flags;
        unsigned int msg_security_model;
        unsigned char msg_authoritative_engine_id[MAX_ENGINE_ID];
        unsigned int msg_authoritative_engine_id_len;
        unsigned int msg_authoritative_engine_boots;
        unsigned int msg_authoritative_engine_time;
        unsigned char msg_username[MAX_USERNAME_LEN];
        unsigned char msg_authentication_parameters[MAX_MSG_AUTH_PARAM];
        unsigned char msg_privacy_parameters[MAX_MSG_PRIV_PARAM];
        unsigned int request_type;
        unsigned int request_id;
        unsigned int error_status;
        unsigned int error_index;
        unsigned int non_repeaters;
        unsigned int max_repetitions;
        unsigned char *var_bindings;
        unsigned int var_bindings_len;
        unsigned char lkey[20];
        _snmpv3_user *user;
        unsigned char msg_context_name[MAX_CONTEXT_NAME];   // 收到的 contextName（本机仅支持空 ""）
        unsigned int  msg_context_name_len;
    } _v3_struct;

    typedef union
    {
        unsigned int msg_version;
        _v1_struct v1;
        _v3_struct v3;
    } _snmp_data;

    typedef struct
    {
        int wait_report;
        int wait_reply;
        int user_index;
        snmp_cb request_cb;
        char community[MAX_COMMUNITY_NAME];
        _oid oid;
    } _cb_struct;

    typedef union
    {
        _oid oid;
        char octet_string[OCTET_STRING_VB_LEN];
        unsigned int intv;
    } _varbinding_val;

    typedef struct
    {
        _oid oid;
        _varbinding_val val;
    } _varbinding_data;

    typedef struct
    {
        _snmp_data in_data;
        _snmp_data out_data;
        _cb_struct cb_struct;
        _varbinding_data vb_data;
        _auth_priv_str ap;
        unsigned char snmp_buffer[SNMP_MAX_LEN];
        unsigned char snmp_varbindings[SNMP_MAX_LEN];

    } _snmp_buffer;

    // SNMPͳ�ƽṹ�嶨��
    typedef struct
    {
        struct
        {
            int packets;       // ���յ����ݰ���
            int tooBigs;       // ���ݰ�������
            int noSuchNames;   // �޴����Ƶ�������
            int badValues;     // ����ֵ��������
            int readOnlys;     // ֻ��������
            int generalErrors; // һ�������
            int getRequests;   // GET������
            int setRequests;   // SET������
            int getNexts;      // GET NEXT������
            int getResponses;  // GET RESPONSE������
            int traps;         // TRAP������
        } in;
        struct
        {
            int packets;       // ���͵����ݰ���
            int noSuchNames;   // �޴����Ƶ�������
            int tooBigs;       // ���ݰ�������
            int badValues;     // ����ֵ��������
            int generalErrors; // һ�������
            int getRequests;   // GET������
            int setRequests;   // SET������
            int getNexts;      // GET NEXT������
            int getResponses;  // GET RESPONSE������
            int traps;         // TRAP������
        } out;
        int badVersions;       // ����汾��
        int asnParseErrs;      // ASN.1����������
        int badCommunityNames; // ��������������
        int badCommunityUses;  // ��������ʹ����
        int silentDrops;       // ��Ĭ������
        int proxyDrops;        // ����������
        unsigned int trapQueueDrops;   // trap queue full -> messages dropped (no MIB node; J-Link readable)
    } snmp_stats_t;

    // ����ȫ�ֱ���extern����
    extern _snmp_params *snmp_params;
    extern snmp_stats_t *snmp_stats; // SNMPͳ��ָ��

    extern uint32_t gtimeCount1s;
    extern _snmp_data in_data; 
    extern _snmp_data out_data;
    extern _varbinding_data vb_data;
    extern _cb_struct cb_struct;
    extern const unsigned int rpt_err_oid[11];
    extern unsigned char snmp_buffer[SNMP_MAX_LEN];     
    extern unsigned char snmp_varbindings[SNMP_MAX_LEN];

    // static function
    // function prototypes
    int snmp_v3_error_oid_handler(void **data, int *data_len, _oid *oid, int request_type, int data_type, void *data_in, int data_in_len, int *error);

    // ONLY Call snmp_init OR snmp_setup since snmp_init calls snmp_setup
    // snmp_init  -- initializes UDP handler
    // snmp_setup -- sets up internal system

    void snmp_init(_snmp_params *snmp_params);
    void snmp_setup(_snmp_params *snmp_params);
    int  snmp_send_trap(int version, _trap_varbinding *var_bindings, unsigned int num_bindings, void *auth);
    // int snmp_send_trap(int version, ip_addr_t *ipaddr, u16_t port, void *auth, _trap_varbinding *var_bindings, unsigned int num_bindings);
//    int snmp_send_trap(int version, unsigned char *ip_addr, unsigned short port, void *auth, _trap_varbinding *var_bindings, unsigned int num_bindings);
// for version 1 and 2c, void *auth points to the community name
// for version 2, void *auth points to an integer representing the user_index
// int snmp_start_request(ip_addr_t *ipaddr, u16_t port, _oid *oid, int version, snmp_cb cb, void *auth);
#ifdef __cplusplus
}
#endif

#endif
/***   End Of File   ***/
