#ifndef __BACKUP_SRAM_H
#define __BACKUP_SRAM_H

#include "./SYSTEM/sys/sys.h"

#ifdef __cplusplus
 extern "C" {
#endif 

void backup_sram_init(void);
void write_to_backup_sram(uint32_t addr,uint32_t *data, uint32_t length);
void read_from_backup_sram(uint32_t addr,uint32_t *data, uint32_t length);

#ifdef __cplusplus
}
#endif	 


#endif