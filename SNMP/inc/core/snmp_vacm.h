#ifndef SNMP_VACM_H
#define SNMP_VACM_H

#include "snmp.h"
#include "../asn1/asn.1.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 当前请求的安全上下文：由解码层在每帧处理前填充。
   本 agent 在 SNMP 任务内同步处理单帧，故用全局即可。 */
typedef struct
{
    int  securityModel;                 // SECURITY_MODEL_V1 / _V2C / USM
    char securityName[32];              // v3=用户名；v1/v2c=规范名 "public"/"private"（团体字可配置，见 N16 映射）
    int  securityLevel;                 // SEC_LEVEL_NOAUTHNOPRIV / _AUTHNOPRIV / _AUTHPRIV
    char contextName[MAX_CONTEXT_NAME]; // 本机仅支持空 ""
} vacm_ctx_t;

extern vacm_ctx_t g_vacm_ctx;

/* 由请求类型推导 VACM viewType：GET 家族 -> 读视图；SET -> 写视图；
   其余（GET-RESPONSE / REPORT / TRAP）返回 -1，表示不做 VACM 判定。 */
int vacm_view_type_for_request(int request_type);

/* 核心判定：在 (securityModel, securityName, contextName, securityLevel) 下，
   是否允许以 viewType 视图访问 oid。
   返回 1=允许，0=拒绝（默认拒绝 / closed model，符合 RFC 3415）。 */
int vacm_is_access_allowed(int securityModel, const char *securityName,
                           const char *contextName, int securityLevel,
                           int viewType, const _oid *oid);

#ifdef __cplusplus
}
#endif

#endif /* SNMP_VACM_H */
