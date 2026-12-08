#ifndef MENUITEMCORE_H
#define MENUITEMCORE_H

#include "./BSP/MENUITEMCTRL/menuItemCtrl.h"
#include "gd32f4xx.h"

// ============================================================================
// MenuItemCore.h 鈥?B绫诲唴瀹瑰０鏄庯紙涓嶅惈涓枃瀛楃涓诧級
// 瀵瑰簲 MenuItemCore.cpp 涓畾涔夌殑鍏ㄥ眬鍙橀噺/鏁扮粍/鍑芥暟
// 琚?MenuItem.cpp锛堝紑鍙戯級鍜?MenuItem_m.cpp锛堢紪璇戯級寮曠敤
// ============================================================================

// === Item 鎸囬拡锛堝師 L10-81锛?===
extern Item *pPASSWORD;
extern Item *pChangePwdMenu;
extern Item *pDcdcMenu;
extern Item *pMainMenu;
extern Item *pCalibrationMenu;
extern Item *pNewCalibMenu;
extern Item *pSmrMenu;
extern Item *pPVMenu;
extern Item *pACMenu;
extern Item *pJinGuiMenu;
// === 閰嶇數鍗曞厓璁剧疆鑿滃崟 ===
extern Item *pPduSetMenu;        // 閰嶇數鍗曞厓璁剧疆锛堥€夎矾 + 鍗曞厓鍙傛暟锛屽凡鍚堝苟锛?
extern Item *pPduTimingMenu;     // 瀹氭椂鏃舵璁剧疆
extern Item *pPduDisclaimerMenu; // 鍏嶈矗鏃舵璁剧疆
extern Item *pUserPduMenu;       // 鐢ㄦ埛閰嶇數锛堟寜杩愯惀鍟嗗綊绫荤疮鍔狅級
extern uint8_t gPduMenuUnit;     // 褰撳墠閫変腑鐨勯厤鐢靛崟鍏冪储寮?0~PDU_UNIT_COUNT-1)
extern uint8_t gPduSlotIdx;      // 褰撳墠閫変腑鐨勫畾鏃?鍏嶈矗鏃舵绱㈠紩(0~4)
extern uint8_t gUserPduIdx;      // 褰撳墠閫変腑鐨勭敤鎴风被鍨嬬储寮?0~6)
extern Item *pTestMenu;
extern Item *pRtAlarmMenu;
extern Item *pHistoryMenu;
extern Item *p4GModeMenu;
extern Item *p4GParamSetMenu;
extern Item *pSleepSetMenu;
extern Item *pModuleLimitMenu;
extern Item *pParaOpLogMenu;
extern Item *pUsbExportMenu;
extern Item *pSetTimeMenu;
extern Item *pPeakShavingMenu;
extern Item *pPeakSlotMenu;
extern Item *pPeakStatsMenu;
extern Item *pPeakDateMenu;
extern Item *pPeakImportMenu;
extern Item *pParafatImportMenu;
extern Item *pPduImportMenu;      // 閰嶇數鍗曞厓鍙傛暟U鐩樺鍏ュ瓙鑿滃崟
extern Item *pRestoreDefaultMenu; // 鎭㈠榛樿鍊艰彍鍗曪紙鎿﹂櫎鎵€鏈夊弬鏁板煙锛?
extern Item *pNetSetMenu;         // 鏈満缃戠粶璁剧疆椤碉紙IP/鎺╃爜/缃戝叧锛?
extern Item *pSnmpAcctMenu;       // SNMP 璐︽埛璁剧疆椤碉紙璐︽埛/trap鐩爣IP/浣胯兘锛?
extern Item *pSnmpPwdMenu;        // SNMP 璐︽埛瀵嗙爜椤碉紙N15锛?2 瀛楃杈撳叆 + 涓ら亶纭 + 鏄?鍚︾‘璁わ級
extern Item *pSnmpCommMenu;       // SNMP 鍥綋瀛?鍏卞瓨璁剧疆椤碉紙N16锛氳/鍐欏洟浣撳瓧 + v1/v2c 寮€鍏筹級

/* ==================== N15锛氬瘑鐮佸瓧绗﹂泦锛堣彍鍗曞眰涓庣姸鎬佹満鍏辩敤锛?===================
   86 涓?ASCII 鍙瀛楃锛岄『搴?鐢卞父鐢ㄥ埌鐢熷兓"锛堥粯璁ゅ瘑鐮佸惈 @ 鈬?绱ц窡瀛楁瘝鏁板瓧涔嬪悗 鉁擄級銆?
   猸?鍙敹 ASCII 鍙瀛楃锛氶潪 ASCII锛堝叏瑙?涓枃锛夊湪 NMS 渚ф寜鍗婅閰嶇疆蹇呯劧瀵逛笉涓?鉁?
   猸?闀垮害鍥哄畾 12锛堜笌"鏈綅 Enter = 纭"鐨勮緭鍏ヨ鍒欓厤濂?鉁擄級锛汼NMP_PW_LEN 涓?
      SnmpTask.cpp 鐨?SNMP_PWD_LEN 蹇呴』涓€鑷达紙鍚屼负 12 鉁擄級銆?*/
#define SNMP_PW_LEN        12U
/* 猸?瀛楃闆嗭紙**椤哄簭 = 鈫?閿殑椤哄簭** 鉁擄級锛氱储寮?0 = "*" 鏄?*绌轰綅/灞忚斀绗?*
   鈥斺€?瀹冧笉浼氳鍐欏叆瀵嗙爜锛堟彁浜ゅ墠浼氳鎷︽埅 鉁擄級锛屽彧鐢ㄤ簬"鏈紪杈戠殑浣嶆樉绀?*" 鉁撱€?
   鍏朵綑 63 涓細0-9 a-z A-Z @锛堝叏閮ㄨ惤鍦?SnmpPwdIsValid 鍏佽鐨?0x21~0x7E 鍐?鉁擄級銆?
   鈿狅笍 澧炲垹瀛楃蹇呴』鍚屾 SNMP_PWD_NCHARS 鉁?*/
#define SNMP_PWD_CHARSET   "*0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ@"
#define SNMP_PWD_NCHARS    64U      /* strlen(SNMP_PWD_CHARSET) == 64 鉁?*/
#define SNMP_PWD_BLANK     0U       /* "*" 鐨勪笅鏍?= 绌轰綅锛堜笉鍙彁浜?鉁擄級 */

/* 瀛楃 鈫?鍒楄〃绱㈠紩锛?..NCHARS-1锛涗笉鍦ㄥ瓧绗﹂泦鍐呰繑鍥?0 鉁擄級鈥斺€斿畾涔変簬 MenuActive.cpp 鉁?
   鈿狅笍 闈?static锛氳彍鍗曞眰瑕佺敤瀹冩妸"璇ヤ綅褰撳墠瀛楃"棰勭疆鎴愬垪琛ㄩ€変腑椤?鉁?*/
uint8_t snmpPwdCharIdx(uint8_t c);

/* ==================== N15锛氬瘑鐮侀〉"瑙嗗浘"鏁版嵁锛堝畾涔変簬 MenuActive.cpp锛?===================
   猸?瀹屽叏鐓у畼鏂?瀵嗙爜杈撳叆椤?鐨勫仛娉曪紙MenuItemCore.cpp 鐨?PassWordList / PassList 鉁擄級锛?
      **涓€寮犲瓧绗﹁〃 + 姣忎綅涓€涓储寮?* 鈥斺€?绱㈠紩鎸囧悜 "*"锛? SNMP_PWD_BLANK锛夊氨鏄剧ず *锛?
      鎸囧悜鏁板瓧/瀛楁瘝灏?*鏄剧ず璇ュ瓧绗︽湰韬?* 鈬?缂栬緫褰撳墠浣嶆椂澶╃劧鐪嬪緱瑙佸唴瀹?鉁撱€?
   鈿狅笍 鍙嶉潰鏁欒锛氭浘璁?褰撳墠浣嶇敤闀胯〃銆佸叾瀹冧綅鐢ㄥ彧鍚?* 鐨勭煭琛? 鉁?鈥斺€?妗嗘灦鏄寜绱㈠紩鍙栬〃椤?
      锛坔andleFormatList:650 `pListOptions[targetIndex]`锛夛紝鐭〃閲屾牴鏈病鏈夌湡瀹炲瓧绗?
      鈬?璇ヤ綅鍙兘鏄剧ず "*" 鉁楋紙= "缂栬緫鏃剁湅涓嶅埌鏀逛簡浠€涔? 鉁擄級銆?
   鈿狅笍 鍙︿竴涓暀璁細`itemXxxMenu()` **鍙湪杩涘叆椤甸潰鏃惰皟鐢ㄤ竴娆?*锛堟鏋舵儻渚?鉁擄級锛?
      鎵€浠?姣忓抚鍚屾"蹇呴』鏀惧湪 `SetXxxActive()` 閲?鉁撱€?*/
extern uint8_t g_snmp_pwd_sel[SNMP_PW_LEN];   /* 12 浣嶇储寮曪紙= Item 鐨?st_pListPara 鉁擄級*/
extern char    g_snmp_pwd_hint[26];           /* 椤甸潰绗?2 琛屾彁绀猴紙**姣忓抚鍒锋柊鍐呭** 鉁擄級*/
void   *snmpPwdGroupsGet(void);               /* 12 涓?缁?锛堝叏鎸囧悜鍚屼竴寮犲瓧绗﹁〃 鉁擄級*/
void    snmpPwdViewInit(void);                /* 骞傜瓑鍒濆鍖栵紙涓や釜鍏ュ彛璋佸厛璺戦兘瀹夊叏 鉁擄級*/

/* 绗?2 琛屾彁绀烘枃瀛楋紙瀹氫箟浜?MenuItem.cpp = GBK 鏂囦欢 鈬?涓枃涓插畨鍏?鉁擄級
   鈿狅笍 涓嶈兘鍦?UTF-8 鏂囦欢閲屽啓涓枃瀛楅潰閲忥細ARMCC 浼氭寜 GBK 璇 鈬?"missing closing quote" 鉁?*/
const char *snmpPwdHintText(uint8_t stage, uint8_t mismatch, uint8_t blankErr);

/* ==================== N16锛氬洟浣撳瓧/鍏卞瓨璁剧疆椤?瑙嗗浘"鏁版嵁锛堝畾涔変簬 MenuActive.cpp锛?===================
   缁撴瀯涓?N15 瀹屽叏涓€鑷达紙涓€寮犲瓧绗﹁〃 + 姣忎綅涓€涓储寮?+ 鎻愮ず琛屾瘡甯у埛鏂帮級銆?
   鎻愮ず琛屽涓変釜閿欒鎬侊細sameErr锛堣鍐欏洟浣撳瓧鐩稿悓锛? defErr锛堥粯璁ゅ洟浣撳瓧绂佸紑鍏卞瓨锛? failErr锛堣惤鐩樺け璐ワ級銆?*/
extern uint8_t g_snmp_comm_sel[SNMP_PW_LEN];   /* 12 浣嶇储寮曪紙= Item 鐨?st_pListPara锛?/
extern char    g_snmp_comm_hint[26];           /* 椤甸潰鎻愮ず锛堟瘡甯у埛鏂板唴瀹癸級*/
extern uint8_t g_snmp_comm_kind;               /* 褰撳墠缂栬緫鐨勫洟浣撳瓧绫诲瀷锛?=璇?1=鍐欙紙瀹氫箟浜?MenuItem.cpp锛?/
void   *snmpCommGroupsGet(void);               /* 12 涓?缁?锛堝叏鎸囧悜鍚屼竴寮犲瓧绗﹁〃锛?/
void    snmpCommViewInit(void);                /* 骞傜瓑鍒濆鍖?*/
const char *snmpCommHintText(uint8_t stage, uint8_t mismatch, uint8_t blankErr,
                             uint8_t sameErr, uint8_t defErr, uint8_t failErr);
extern Item *pSysCfgMenu;         // 绯荤粺閰嶇疆涓昏彍鍗曪紙涓?鍙傛暟璁剧疆"鍚岀骇锛?
extern Item *pLogMenu;            // 鍘嗗彶璁板綍涓昏彍鍗曪紙涓?鍙傛暟璁剧疆"鍚岀骇锛?

// 鏂板璁剧疆椤电殑娓叉煋鍑芥暟锛堝畾涔変簬 MenuItem.cpp锛?
uint8_t itemNetSetMenu(Display *_display);
uint8_t itemSnmpAcctMenu(Display *_display);
uint8_t itemSnmpPwdMenu(Display *_display);   // SNMP 璐︽埛瀵嗙爜椤碉紙N15锛?
uint8_t itemSnmpCommMenu(Display *_display);  // SNMP 鍥綋瀛?鍏卞瓨璁剧疆椤碉紙N16锛?
uint8_t itemSysCfgMenu(Display *_display);   // 绯荤粺閰嶇疆涓昏彍鍗?
uint8_t itemLogMenu(Display *_display);      // 鍘嗗彶璁板綍涓昏彍鍗?

// SNMP 璐︽埛閰嶇疆璇诲啓鎺ュ彛锛堝畾涔変簬 SNMP/SnmpTask.cpp锛孋 閾炬帴锛?
// 鑿滃崟灞備笉鐩存帴寮曠敤 _snmp_params 缁撴瀯锛岀粺涓€璧拌繖涓や釜鍑芥暟銆?
#ifdef __cplusplus
extern "C" {
#endif
extern void SnmpGetAcctConfig(unsigned char idx, unsigned char *ip4, unsigned char *en);
extern void SnmpSetAcctConfig(unsigned char idx, const unsigned char *ip4, unsigned char en);
/* N16锛歷1/v2c 鍏卞瓨寮€鍏?+ 鍥綋瀛楋紙瀹氫箟浜?SNMP/SnmpTask.cpp锛?
   鍥綋瀛?12 瀛楄妭瀹氶暱缂撳啿锛?~12 瀛楃锛?\0' 濉厖锛夛紝瀛楃闆嗗悓 N15锛堜笉鍚?'*'锛夈€?*/
extern void    SnmpGetCommConfig(char *ro13, char *rw13, unsigned char *en);
extern unsigned char SnmpGetCommChanged(void);                       /* bit0=璇诲凡鏀?bit1=鍐欏凡鏀?*/
extern int     SnmpSetCommField(unsigned char isWrite, const char *comm12);
extern int     SnmpSetV1v2c(unsigned char en);
#ifdef __cplusplus
}
#endif
extern Item *pUsbUpgradeMenu;
extern Item *pUsbOpMenu;
extern Item *pUsbImportUpgradeMenu;
extern Item *pPrio1AlarmMenu;
extern Item *pPrio2AlarmMenu;
extern Item *pPrio3AlarmMenu;
extern Item *pSetPrioAlarmMenu;
extern Item *pSetAlarmThdMenu;
extern Item *pSetDiAlarmMenu;
extern Item *pDryContactMenu;
extern Item *pDryContactTypeMenu;
extern Item *pDryContactRuleMenu;
extern Item *pSetPrioACAlarmMenu;
extern Item *pSetPrioDCAlarmMenu;
extern Item *pSetPrioBatAlarmMenu;
extern Item *pSetPrioModuleAlarmMenu;
extern Item *pSetPrioMonitorAlarmMenu;
extern Item *pSetPrioSwitchAlarmMenu;
extern Item *pSetPbManagerMenu;
extern Item *pSetPbEqualParaMenu;
extern Item *pSetPbLimitParaMenu;
extern Item *pSetBattParaMenu;
extern Item *pSetTestParaMenu;
extern Item *pParamSetMenu;
extern Item *pAlarmSetMenu;
extern Item *pPbBatterySetMenu;
extern Item *pSetSocSohMenu;
extern Item *pDownElectricParaMenu;
extern Item *pBaseDownElectricParaMenu;
extern Item *pExternDownElectricParaMenu;
extern Item *pBattDownChMenu;     // 鐢垫睜涓嬬數瀵瑰簲DO璺€夋嫨灞?
extern uint8_t gBattDownChIdx;    // 鐢垫睜涓嬬數鑿滃崟閫変腑绱㈠紩(0~4锛岄粯璁?=绗?璺?
extern Item *pRunLogMenu;
extern Item *pEventLogMenu;
extern Item *pSysInfoMenu;
extern Item *pBatTestLogMenu;
extern Item *pRunMonSetMenu;
extern Item *pMonVarSelMenu;
extern Item *pEventVarSelMenu;
extern Item *pFirstBaseDownElectricParaMenu;
extern Item *pSecondBaseDownElectricParaMenu;
extern Item *pThirdBaseDownElectricParaMenu;
extern Item *pFourthBaseDownElectricParaMenu;
extern Item *pFifthBaseDownElectricParaMenu;
extern Item *pFirstExternDownElectricParaMenu;
extern Item *pSecondExternDownElectricParaMenu;
extern Item *pThirdExternDownElectricParaMenu;
extern Item *pFourthExternDownElectricParaMenu;
extern Item *pFifthExternDownElectricParaMenu;

// 璁板綍娓呴櫎鑿滃崟锛堢鐞嗗憳鏉冮檺锛岀敱 KeyEnterGateCb 鎷︽埅杩涘叆锛?
extern Item *pRecordClearMenu;                 // 璁板綍娓呴櫎鍒楄〃椤?
extern Item *pRecordClearWarnMenu;             // 鍛婅璁板綍娓呴櫎纭椤?
extern Item *pRecordClearRunMenu;              // 杩愯璁板綍娓呴櫎纭椤?
extern Item *pRecordClearEventMenu;            // 浜嬩欢璁板綍娓呴櫎纭椤?
extern Item *pRecordClearParaOpMenu;           // 鎿嶄綔鏃ュ織娓呴櫎纭椤?

// === Display 鍏ㄥ眬瀵硅薄 ===
extern Display display;

// === 闈炰腑鏂囧瓧绗︿覆鏁扮粍 ===
extern const uint8_t *workModList3[];
extern const uint8_t *workModList4[];
extern const uint8_t *peakQuarterList[];
extern const uint8_t *ordlist[];
extern const uint8_t *languagelist[];
extern const uint8_t *numberList[];
extern const uint8_t *recordUnvail1[];
extern const uint8_t *recordUnvail2[];
extern const uint8_t *alarmStatuList[];
extern const u8 *PassWordList[];
extern const uint8_t *diAlarmList[];
extern const uint8_t *setChList[];
extern u8 *imeilist[];

// === void* 鍖呰鏁扮粍 ===
extern void *Worklis[];
extern void *Workstatuslist[];
extern void *SwitchModule[];
extern void *PhaseListWrapper[];
extern void *OnOfflist[];
extern void *PeakQuarterList[];
extern void *IMEICode[];
extern void *CalibList[];
extern void *NewCalibList[];
extern void *CalibZeroStateList[];
extern void *OrdList[];
extern void *BattTypelist[];
extern void *Languagelist[];
extern void *AlarmDisplayList[];
extern void *DiAlarmList[];
extern void *PassList[];

// === 澶栭儴鍙橀噺澹版槑 ===
extern u8 TCPNetstatus;
extern u8 MQTTNetstatus;
extern u8 HTTPNetstatus;
extern u8 RSSI;
extern u8 CheckRSSIFlag;

// === 閿欏嘲鐢ㄧ數鑿滃崟 void* 鍖呰锛堜笉鍚腑鏂囷紝鎸囬拡鏁扮粍锛?===
extern void *PeakSchedList[];
extern void *PeakSlotStateList[];
extern void *PeakActionList[];
extern void *PeakImportStateList[];
extern void *PeakImportActList[];
extern void *ParafatImportActList[];
extern void *ConnetStatusList[];
extern void *ChangeModeList[];
extern void *LimitCurModeList[];
extern void *DownModeList[];
extern void *PrioAlarmList[];
extern void *DiTriggerList[];
extern void *ModuleAlarmList[];
extern void *MonitorAlarmList[];
extern void *OnoffRunMonList[];
extern void *changePwdList[];
extern void *authStatusList[];
extern void *SetChList[];
extern void *OnOffDnArrayList[];

// === B绫诲嚱鏁板０鏄?===
uint8_t itemTestMenu(Display *_display);
uint8_t wrapper_SetPrioACPrioAlarmMenu(Display *_display);
uint8_t wrapper_SetPrioDCPrioAlarmMenu(Display *_display);
uint8_t wrapper_SetPrioBatPrioAlarmMenu(Display *_display);
uint8_t wrapper_SetPrioModulePrioAlarmMenu(Display *_display);
uint8_t wrapper_SetPrioMonitorPrioAlarmMenu(Display *_display);
uint8_t wrapper_SetPrioSwitchPrioAlarmMenu(Display *_display);
uint8_t itemShowRTAlarm(Display *_display, Item **p);
uint8_t wrapper_Prio1ShowAlarm(Display *_display);
uint8_t wrapper_Prio2ShowAlarm(Display *_display);
uint8_t wrapper_Prio3ShowAlarm(Display *_display);
uint8_t itemHistoryMenu(Display *_display);

// 鎿嶄綔鏃ュ織娉ㄥ唽
const uint8_t* MainOpLog_GetName(uint8_t id, uint8_t pos);
const uint8_t* PeakOpLog_GetName(uint8_t id, uint8_t pos);
const uint8_t* PduOpLog_GetName(uint8_t id, uint8_t pos);   // 閰嶇數鍗曞厓锛堝畾涔変簬 MenuItem.cpp锛?
const uint8_t* SysOpLog_GetName(uint8_t id, uint8_t pos);   // 绯荤粺绾т簨浠讹紙瀹氫箟浜?MenuItem.cpp锛?
void ParaOpLog_RegisterDefaultTables(void);

uint8_t itemParaOpLogMenu(Display *_display);

// 绯荤粺淇℃伅鑿滃崟锛堝惈涓枃锛屽畾涔変簬 MenuItem.cpp锛?
uint8_t itemSysInfoMenu(Display *_display);

// 涓嬬數鑿滃崟 wrapper
uint8_t wrapper_FistDownParaMenu(Display *_display);
uint8_t wrapper_SecondDownParaMenu(Display *_display);
uint8_t wrapper_ThirdDownParaMenu(Display *_display);
uint8_t wrapper_FourthDownParaMenu(Display *_display);
uint8_t wrapper_FifthDownParaMenu(Display *_display);
uint8_t wrapper_FistExternDownParaMenu(Display *_display);
uint8_t wrapper_SecondExternDownParaMenu(Display *_display);
uint8_t wrapper_ThirdExternDownParaMenu(Display *_display);
uint8_t wrapper_FourthExternDownParaMenu(Display *_display);
uint8_t wrapper_FifthExternDownParaMenu(Display *_display);

uint8_t itemFistExternDownElectricParaMenu(Display *_display);
uint8_t itemSecondExternDownElectricParaMenu(Display *_display);
uint8_t itemThirdExternDownElectricParaMenu(Display *_display);
uint8_t itemFourthExternDownElectricParaMenu(Display *_display);
uint8_t itemFifthExternDownElectricParaMenu(Display *_display);

// 鐢垫睜涓嬬數瀵瑰簲DO璺€夋嫨灞忥紙鍒楄〃瀵艰埅锛?
uint8_t itemBattDownChMenu(Display *_display);
uint8_t BattDownChActiv(Display *_display);

// 杩愯/浜嬩欢璁板綍
uint8_t itemRunLogMenu(Display *_display);
uint8_t itemEventLogMenu(Display *_display);
uint8_t itemBatTestLogMenu(Display *_display);

// 璁板綍娓呴櫎鑿滃崟
uint8_t itemRecordClearMenu(Display *_display);
uint8_t itemRecordClearWarnMenu(Display *_display);
uint8_t itemRecordClearRunMenu(Display *_display);
uint8_t itemRecordClearEventMenu(Display *_display);
uint8_t itemRecordClearParaOpMenu(Display *_display);

// 椤甸潰鍒ゆ柇
bool isParamSettingPage(Item **curScreen);
bool isUserSettingPage(Item **curScreen);

// === A 绫讳腑鏂囨暟缁勫墠鍚戝０鏄庯紙MenuItemCore.cpp 寮曠敤锛?===
extern const uint8_t *workModList[];
extern const uint8_t *workModList2[];
extern const uint8_t *Work_AC_Mode_Cur_List[];
extern const uint8_t *swlist[];
extern const uint8_t *limtCurlist[];
extern const uint8_t *phaseList[];
extern const uint8_t *onofflist[];
extern const uint8_t *caliblist[];
extern const uint8_t *newCalibList[];
extern const uint8_t *calibZeroStateList[];
extern const uint8_t *batttypelist[];
extern const uint8_t *peakSlotStateList[];
extern const uint8_t *peakActionList[];
extern const uint8_t *peakSchedList[];
extern const uint8_t *peakImportStateList[];
extern const uint8_t *peakImportActList[];
extern const uint8_t *parafatImportActList[];
extern const uint8_t *connetStatusList[];
extern const uint8_t *prioAlarmList[];
extern const uint8_t *acAlarmList[];
extern const uint8_t *moduleAlarmList[];
extern const uint8_t *monitorAlarmList[];
extern const uint8_t *alarmBehaviorList[];
extern const uint8_t *diTriggerList[];
extern const uint8_t *changeModeList[];
extern const uint8_t *limitCurModeList[];
extern const uint8_t *downModeList[];
extern const uint8_t *onoffList_mon[];
extern const uint8_t *authStatusTexts[];
extern const uint8_t *ChangePwdList[];
extern const uint8_t *onOffDnList[];
extern const uint8_t *paraSubNameTable[][4];
extern const uint8_t *peakOpLogNameTable[][4];

// A绫诲嚱鏁板０鏄庯紙MenuItemCore.cpp 鐨?screenMessageArray 寮曠敤锛?
uint8_t itemDcdcMenu(Display *_display);
uint8_t itemMainMenu(Display *_display);
uint8_t itemParamSetMenu(Display *_display);
uint8_t itemUsbExportMenu(Display *_display);
uint8_t itemAlarmSetMenu(Display *_display);
uint8_t itemPbBatterySetMenu(Display *_display);
uint8_t itemSmrMenu(Display *_display);
uint8_t itemJinGuiMenu(Display *_display);
uint8_t itemPVMenu(Display *_display);
uint8_t item4GMenu(Display *_display);
uint8_t item4GParamSetMenu(Display *_display);
uint8_t itemSleepSetMenu(Display *_display);
uint8_t itemModuleLimitMenu(Display *_display);
uint8_t itemPeakShavingMenu(Display *_display);
uint8_t itemPeakSlotMenu(Display *_display);
uint8_t itemPeakStatsMenu(Display *_display);
uint8_t itemPeakDateMenu(Display *_display);
uint8_t itemPeakImportMenu(Display *_display);
uint8_t itemParafatImportMenu(Display *_display);
uint8_t itemPduImportMenu(Display *_display);      // 閰嶇數鍗曞厓鍙傛暟U鐩樺鍏?
uint8_t itemRestoreDefaultMenu(Display *_display); // 鎭㈠榛樿鍊硷紙鎿﹂櫎鎵€鏈夊弬鏁板煙锛?
// 骞叉帴鐐瑰憡璀﹁仈鍔?
uint8_t itemDryContactMenu(Display *_display);
uint8_t itemDryContactTypeMenu(Display *_display);
uint8_t itemDryContactRuleMenu(Display *_display);
extern void FillRuleIndexList(uint8_t node);
uint8_t itemCalibrationMenu(Display *_display);
uint8_t itemNewCalibMenu(Display *_display);
uint8_t itemRtAlarmMenu(Display *_display);
uint8_t itemSetPrioAlarmMenu(Display *_display);
uint8_t itemOnSetPrioAlarmMenu(Display *_display, Item **p);
uint8_t itemPasswordMenu(Display *_display);
uint8_t itemSetTimeMenu(Display *_display);
uint8_t itemChangePwdMenu(Display *_display);
uint8_t itemSetSocSohMenu(Display *_display);
uint8_t itemAlarmThdMenu(Display *_display);
uint8_t itemDiAlarmSetMenu(Display *_display);
uint8_t itemShowPbManagerMenu(Display *_display);
uint8_t itemShowBattParaMenu(Display *_display);
uint8_t itemShowEqualParaMenu(Display *_display);
uint8_t itemShowLimitParaMenu(Display *_display);
uint8_t itemDownElectricParaMenu(Display *_display);
uint8_t itemBaseDownElectricParaMenu(Display *_display);
uint8_t itemFirstDownElectricParaMenu(Display *_display, Item **p);
uint8_t itemExternDownElectricParaMenu(Display *_display);
uint8_t itemExternDownElectricParaMenu_common(Display *_display, Item **p);
uint8_t itemRunMonSetMenu(Display *_display);
uint8_t itemMonVarSelMenu(Display *_display);
uint8_t itemEventVarSelMenu(Display *_display);
uint8_t itemACMenu(Display *_display);
uint8_t JinGuiMenuActiv(Display *_display);

// 閰嶇數鍗曞厓璁剧疆鑿滃崟
uint8_t itemPduSetMenu(Display *_display);
uint8_t itemPduTimingMenu(Display *_display);
uint8_t itemPduDisclaimerMenu(Display *_display);
uint8_t PduTimingActiv(Display *_display);
uint8_t PduSetActiv(Display *_display);

// 鐢ㄦ埛閰嶇數鑿滃崟锛堟寜閰嶇數鍚嶇О鍏抽敭瀛楀綊绫伙紝绱姞鍚勫垎璺數娴?鐢甸噺锛?
uint8_t itemUserPduMenu(Display *_display);
uint8_t UserPduActiv(Display *_display);
uint8_t UserPduClassify(uint8_t unit);            // 瀹炵幇鍦?MenuItem.cpp锛圙BK锛岀洿鎺ョ敤涓枃鍏抽敭瀛楋級
extern void *gUserRouteList[];                     // 鐢ㄦ埛绫诲瀷瀵艰埅鍒楄〃

// 閰嶇數鍗曞厓璁剧疆鍒楄〃锛坴oid* 鍖呰锛屼緵 %l 浣跨敤锛?
extern void *PduUnitList[];      // 12 璺?
extern void *PduNameList[];      // 52 椤瑰悕绉?
extern void *PduUsageList[];     // 7 椤圭敤閫?
extern void *PduDownTypeList[];  // 4 椤逛笅鐢电被鍨?
extern void *PduYesNoList[];     // 2 椤?鍚?鏄?
extern void *PduSlotList[];      // 5 鏃舵

// U鐩樻搷浣滆彍鍗?
uint8_t itemUsbUpgradeMenu(Display *_display);
uint8_t itemUsbOpMenu(Display *_display);
uint8_t itemUsbImportUpgradeMenu(Display *_display);


#endif // MENUITEMCORE_H
