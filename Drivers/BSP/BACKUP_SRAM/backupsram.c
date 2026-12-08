#include "./BSP/BACKUP_SRAM/backupsram.h"


//初始化
void backup_sram_init(void)
{
    // 使能电源管理外设时钟
    rcu_periph_clock_enable(RCU_PMU);

    // 使能备份 SRAM 时钟
    rcu_periph_clock_enable(RCU_BKPSRAM);

    // 使能备份域访问
    pmu_backup_write_enable();
}


void write_to_backup_sram(uint32_t addr,uint32_t *data, uint32_t length)
{
    uint32_t i;
    for (i = 0; i < length; i++) {
        // 依次将数据写入备份 SRAM
        *(uint32_t *)(BKPSRAM_BASE + addr* sizeof(uint32_t)+i * sizeof(uint32_t)) = data[i];
    }
}


void read_from_backup_sram(uint32_t addr,uint32_t *data, uint32_t length)
{
    uint32_t i;
    for (i = 0; i < length; i++) {
        // 依次从备份 SRAM 读取数据
        data[i] = *(uint32_t *)(BKPSRAM_BASE +addr* sizeof(uint32_t)+ i * sizeof(uint32_t));
    }
}
