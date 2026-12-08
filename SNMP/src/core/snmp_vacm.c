// SNMP VACM —— 基于 RFC 3415 的 View-Based Access Control Model
//
// 设计取舍（已与需求确认）：四张表为编译期静态只读配置，NMS 只能读不能改，
// 以最小 RAM/Flash 代价满足绝大多数合规场景。
//
// 三元模型：
//   securityName (团体字 / 用户名)  --SecurityToGroup-->  groupName
//   (groupName, contextPrefix, securityModel, securityLevel) --Access-->  viewName
//   (viewName, subtree)             --ViewTreeFamily-->  included / excluded
//
// 默认拒绝（closed model）：任何查不到的 (group/access/view) 或落在视图之外的 OID 一律 noAccess。

#include <string.h>
#include "./core/snmp_vacm.h"

/* ============ 1. vacmSecurityToGroupTable ============ */
typedef struct
{
    int         securityModel;   // SECURITY_MODEL_V1 / _V2C / USM；0 = 任意
    const char *securityName;
    const char *groupName;
} vacm_group_t;

static const vacm_group_t vacm_groups[] =
{
    /* v3 用户：admin 读写，USER1~3 只读 */
    { SECURITY_MODEL_USM, "admin",  "adminGroup" },
    { SECURITY_MODEL_USM, "USER1",  "roGroup" },
    { SECURITY_MODEL_USM, "USER2",  "roGroup" },
    { SECURITY_MODEL_USM, "USER3",  "roGroup" },
    /* v1/v2c 团体字：public 只读，private 读写 */
    { SECURITY_MODEL_V1,  "public",  "roGroup" },
    { SECURITY_MODEL_V1,  "private", "rwGroup" },
    { SECURITY_MODEL_V2C, "public",  "roGroup" },
    { SECURITY_MODEL_V2C, "private", "rwGroup" },
};

/* ============ 2. vacmAccessTable ============ */
typedef struct
{
    const char *groupName;
    const char *contextPrefix;   // 本机仅支持默认空上下文 ""
    int         securityModel;   // 0 = 任意
    int         securityLevel;   // 0 = 任意（语义：<= 请求级别即匹配）
    const char *readView;
    const char *writeView;
    const char *notifyView;
} vacm_access_t;

static const vacm_access_t vacm_access[] =
{
    /* adminGroup：读/写/通知 均为 fullView（全树） */
    { "adminGroup", "", 0, 0, "fullView", "fullView", "fullView" },
    /* roGroup：只读 roView，无写权限，通知用 roView */
    { "roGroup",    "", 0, 0, "roView",    "",         "roView" },
    /* rwGroup：读/写 均为 fullView（团体字 private 可读写） */
    { "rwGroup",    "", 0, 0, "fullView", "fullView", "fullView" },
};

/* ============ 3. vacmViewTreeFamilyTable ============ */
#define VACM_VIEW_INCLUDED 1
#define VACM_VIEW_EXCLUDED 2

typedef struct
{
    const char *viewName;
    unsigned int subtree[12];    // OID 前缀
    unsigned int subtree_len;
    unsigned char type;          // VACM_VIEW_INCLUDED / VACM_VIEW_EXCLUDED
} vacm_view_t;

static const vacm_view_t vacm_views[] =
{
    /* fullView：整个 internet 子树（1.3.6.1） */
    { "fullView", {1,3,6,1},                4, VACM_VIEW_INCLUDED },
    /* roView：mib-2(1.3.6.1.2.1) + 本企业树(1.3.6.1.4.1.61739) + SNMP(1.3.6.1.6.3) */
    { "roView",   {1,3,6,1,2,1},            6, VACM_VIEW_INCLUDED },
    { "roView",   {1,3,6,1,4,1,61739},      7, VACM_VIEW_INCLUDED },
    { "roView",   {1,3,6,1,6,3},            6, VACM_VIEW_INCLUDED },
};

/* ============ 全局上下文 ============ */
vacm_ctx_t g_vacm_ctx =
{
    SECURITY_MODEL_USM,
    "",
    SEC_LEVEL_NOAUTHNOPRIV,
    ""
};

/* OID 前缀匹配：oid 是否以 subtree（长度 subtree_len）为前缀 */
static int oid_prefix_match(const _oid *oid, const unsigned int *subtree, unsigned int subtree_len)
{
    unsigned int i;
    if (oid == NULL || subtree == NULL) return 0;
    if (oid->len < subtree_len) return 0;
    for (i = 0; i < subtree_len; i++)
    {
        if (oid->val[i] != subtree[i]) return 0;
    }
    return 1;
}

int vacm_view_type_for_request(int request_type)
{
    switch (request_type)
    {
        case GET_REQUEST_PDU:
        case GET_NEXT_REQUEST_PDU:
        case GET_BULK_PDU:
            return VACM_VIEW_READ;
        case SET_REQUEST_PDU:
            return VACM_VIEW_WRITE;
        default:
            return -1;   // GET-RESPONSE / REPORT / TRAP 等不做 VACM 判定
    }
}

int vacm_is_access_allowed(int securityModel, const char *securityName,
                           const char *contextName, int securityLevel,
                           int viewType, const _oid *oid)
{
    unsigned int i;
    const char *groupName = NULL;
    const char *viewName = NULL;
    int best_level = -1;

    if (securityName == NULL) securityName = "";
    if (contextName == NULL)  contextName  = "";

    /* ---- 1) securityName -> groupName (vacmSecurityToGroupTable) ---- */
    for (i = 0; i < (unsigned int)(sizeof(vacm_groups) / sizeof(vacm_groups[0])); i++)
    {
        if ((vacm_groups[i].securityModel == securityModel) &&
            (strcmp(vacm_groups[i].securityName, securityName) == 0))
        {
            groupName = vacm_groups[i].groupName;
            break;
        }
    }
    if (groupName == NULL)
    {
        return 0;   // 未知安全名 -> 拒绝
    }

    /* ---- 2) (group, context, model, level) -> viewName (vacmAccessTable) ---- */
    /* 选取 securityLevel 最高且 <= 请求级别 的匹配项（RFC 3415 §3.2 步骤 4）。 */
    for (i = 0; i < (unsigned int)(sizeof(vacm_access) / sizeof(vacm_access[0])); i++)
    {
        const vacm_access_t *a = &vacm_access[i];
        if (strcmp(a->groupName, groupName) != 0) continue;
        if (strcmp(a->contextPrefix, contextName) != 0) continue;       // 仅匹配同名上下文（只支持 ""）
        if ((a->securityModel != 0) && (a->securityModel != securityModel)) continue;
        if ((a->securityLevel != 0) && (a->securityLevel > securityLevel)) continue;

        if (a->securityLevel > best_level)
        {
            best_level = a->securityLevel;
            if (viewType == VACM_VIEW_READ)        viewName = a->readView;
            else if (viewType == VACM_VIEW_WRITE)  viewName = a->writeView;
            else if (viewType == VACM_VIEW_NOTIFY) viewName = a->notifyView;
            else                                   viewName = NULL;
        }
    }
    if ((viewName == NULL) || (viewName[0] == '\0'))
    {
        return 0;   // 无对应视图 -> 拒绝（含只读账户发起 SET）
    }

    /* ---- 3) viewName + oid -> 视图内/外 (vacmViewTreeFamilyTable) ---- */
    /* 命中 excluded 子树 -> 拒绝；否则命中 included 子树 -> 允许；都没命中 -> 拒绝。 */
    for (i = 0; i < (unsigned int)(sizeof(vacm_views) / sizeof(vacm_views[0])); i++)
    {
        const vacm_view_t *v = &vacm_views[i];
        if (strcmp(v->viewName, viewName) != 0) continue;
        if (!oid_prefix_match(oid, v->subtree, v->subtree_len)) continue;

        if (v->type == VACM_VIEW_EXCLUDED)
            return 0;
        if (v->type == VACM_VIEW_INCLUDED)
            return 1;
    }
    return 0;   // closed model：默认拒绝
}
