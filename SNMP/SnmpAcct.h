#ifndef __SNMP_ACCT_H
#define __SNMP_ACCT_H

#include <stdint.h>

/* ── P2（2026-09-29）：SNMP 账户/团体字配置接口正式头 ──
   全部定义于 SNMP/SnmpTask.cpp。原 MenuActive.cpp 的裸 extern "C" 收敛至此。
   注意链接约定：SnmpNetLoadFromParam 为 C++ 链接（与既有调用一致），其余为 C 链接。 */

#ifdef __cplusplus
extern "C" {
#endif
void SnmpGetAcctConfig(unsigned char idx, unsigned char *ip4, unsigned char *en);
void SnmpSetAcctConfig(unsigned char idx, const unsigned char *ip4, unsigned char en);
uint8_t SnmpGetAcctPwd(uint8_t acct, uint8_t isPriv, uint8_t *out13);
int     SnmpSetAcctPwd(uint8_t acct, const uint8_t *auth12, const uint8_t *priv12);
uint8_t SnmpGetAcctPwdChanged(uint8_t acct);
#ifdef __cplusplus
}
#endif

void SnmpNetLoadFromParam(void);   /* SNMP 运行时结构重载（C++ 链接） */

#endif /* __SNMP_ACCT_H */
