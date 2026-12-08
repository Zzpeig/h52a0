#ifndef  __MARCRO_CTR_DEF_H
#define  __MARCRO_CTR_DEF_H


#define   VALU8(x)   *(uint8_t *)&(x)
#define  VALU16(x)  *(uint16_t *)&(x)
#define  VALU32(x)  *(uint32_t *)&(x)
#define  VOID_VALU(x)  *(void **)&(x) //指定内存（数组）位置,来接收 void *的指什



#define   ADDR8(x)   (uint8_t *)&(x)
#define  ADDR16(x)  (uint16_t *)&(x)
#define  ADDR32(x)  (uint32_t *)&(x)
#define    ADDR(x)      (void *)&(x)

#define MCR_DATA_ADDR  (uint8_t *)gRecData
#define PHO_DATA_ADDR  (uint8_t *)gPvData

#endif
