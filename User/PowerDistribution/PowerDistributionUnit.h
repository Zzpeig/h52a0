#ifndef POWER_DISTRIBUTION_UNIT_H
#define POWER_DISTRIBUTION_UNIT_H

#include "PowerDownManager.h"
#include "BSP/PARAFAT/Cparafat.h"
#include "PduParamDef.h"

/* P2: parafatPdu 实例定义于 BSP/PARAFAT/parafat.cpp（2026-09-29 迁入，原 InitAllFunAndPara.cpp） */
extern ParaFat parafatPdu;

// 配电单元：组合一个 PowerDownManager 下电引擎 + 铁塔智能空开元数据。
// 12 个实例由 InitAllFunAndPara.cpp 的 gPdu[12] 持有，参数持久化在独立 parafatPdu 实例。
class PowerDistributionUnit {
public:
    PowerDistributionUnit();

    // 接入独立 parafat 实例并加载本路参数（在 FlashParaInit 中每路调用一次）
    void Init(uint8_t unitIdx, ParaFat* pdu);

    // 注入实时数据指针（电压/电量/容量等），执行下电前需设置；不设置则 execute 为空操作
    void SetRuntimeConfig(PowerDownConfig* cfg);

    // 运行下电判定（委托 PowerDownManager）
    void execute() { pdu_.executePowerDown(); }

    // 访问底层下电引擎
    PowerDownManager& ctrl() { return pdu_; }
    uint8_t unitIdx() const { return unitIdx_; }

    // 铁塔协议接口：按 COMMAND_TYPE 写入/读取。val 为协议层 4 字节浮点，
    // 此处按语义转译到内部位域槽并触发相应 PowerDownManager 配置。
    // SetParamByCmd / GetParamByCmd  —— 对应旧版 PduCmd（0x80~0xA5 名称类字段）
    // SetParamByCmd2 / GetParamByCmd2 —— 对应铁塔 A11-35 扩展参数 PduCmd2（0xA0~0xB6 电量/定时/免责）
    int  SetParamByCmd(uint8_t cmdType, float val);
    int  GetParamByCmd(uint8_t cmdType, float* val);
    int  SetParamByCmd2(uint8_t cmdType, float val);
    int  GetParamByCmd2(uint8_t cmdType, float* val);

    // 单段使能读写（定时/免责每段独立 en 位，协议仅标准化总使能，此处供菜单逐段编辑）
    int  SetScheduleEn(bool isDisclaimer, uint8_t idx, uint8_t en);
    int  GetScheduleEn(bool isDisclaimer, uint8_t idx, uint8_t* en);

    // 过流保护阈值（京硅协议 3005H，单位 0.01A）：供编排层同步到空开"影子数据"用
    // （本类不引用京硅模块，解耦设计见 freertos_demo.cpp 的 SyncJinGuiShadowFromPdu）
    uint16_t ocProtectThreshold() const { return ocThd_; }

    // 过流阈值已修改的"待同步"请求：由编排层取走（读后清零）并转交京硅模块，
    // 避免本类直接调用京硅模块的函数（原 JinGuiTriggerOcSet 的调用已移出本模块）
    bool takeOcSyncReq(void) { bool r = ocSyncReq_; ocSyncReq_ = false; return r; }

    // 参数区被整页改写（如 U 盘 pdu.bin 导入）后调用：置"待同步"请求，
    // 由编排层在 1s 拍子里取走并转交京硅，让 12 路空开的 3005H 重新与设定值对齐。
    void requestOcSync(void) { ocSyncReq_ = true; }

    // 阈值同步失败改为记录到"监控事件"（RunMon::recordOcSyncFailEvent），本模块不再承担日志写入。
private:
    void loadFromFlash();
    void applySchedules();
    static uint8_t mapDownType(uint8_t t);          // 铁塔下电类型 → POWER_DOWN_* 枚举

    // ---- 槽位写入：按字段落操作日志（position/val_type 精确到字节/半字） ----
    // 落日志的 position 语义（与 ParaLog 显示端掩码规则一致）：
    //   val_type=1（1字节）：0=bit31-24, 1=bit23-16, 2=bit15-8, 3=bit7-0
    //   val_type=2（2字节）：0=高16位，1=低16位
    void flushByte(uint8_t slot, uint8_t pos, uint32_t val);   // 1字节字段写入
    void flushHalf(uint8_t slot, uint8_t pos, uint32_t val);   // 2字节字段写入
    void flushSlotQuiet(uint8_t slot, uint32_t val);           // 整槽写入且不留自动日志（配合 pduOpLog 手工记录）
    void flushSchedule(uint8_t slot, uint32_t oldWord, uint32_t newWord);  // 定时/免责某段按字段落日志
    void pduOpLog(uint8_t slot, uint32_t oldVal, uint32_t newVal, uint8_t pos, uint8_t type); // 手工语义记录

    PowerDownManager pdu_;
    uint8_t  unitIdx_;
    ParaFat* parafatPdu_;

    // 铁塔元数据（持久化/显示，部分驱动 PowerDownManager）
    uint8_t  enable_;       // B 一次下电使能（暂不用）
    uint8_t  name_;         // B 配电单元名称
    uint8_t  auth_;         // B 上电授权
    uint8_t  downType_;     // B 下电类型
    uint32_t cutoffDate_;   // C 供电截止日期
    uint8_t  usage_;        // G 用途
    uint32_t battKwh_;      // G 一次下电备电电量(KWH)
    uint16_t ocThd_;        // D 过流保护阈值(0.01A)，对应京硅协议 3005H（菜单显示 %F.2A）
    bool     ocSyncReq_;    // 1=过流阈值已改，待编排层触发空开阈值同步

    // 原始槽缓存（便于回写）
    uint32_t slotA_, slotB_, slotC_, slotD_, slotG_;
    uint32_t slotTiming_[5];
    uint32_t slotDisclaimer_[5];
};

extern PowerDistributionUnit gPdu[PDU_UNIT_COUNT];

#endif // POWER_DISTRIBUTION_UNIT_H
