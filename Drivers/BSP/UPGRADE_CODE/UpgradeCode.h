#ifndef __UPGRADE_FLASH_H
#define __UPGRADE_FLASH_H

#include "./SYSTEM/sys/sys.h"




#define TIMEOUT 60 //30s

#define FONT_DATA_BASE 0x080A0000

/* 字库"备份模式"暂存区：串口 / 4G / U盘 三条升级路径共用（0x08180000~0x081FFFFF，512KB）。
   字库包一律先写到本区，校验(CRC16 / SHA256)通过后再由 FontStageMoveToRun() 整包搬到
   运行区 FONT_DATA_BASE —— 校验通过前运行字库一个字节都不动（掉线/断电不会损坏字库），
   且暂存区在 bank1（与运行代码不同 bank），擦写时不会 stall 取指。
   ！注意：本地址与串口升级的"网页空间(HTML, 0x8180000)"重叠，两者互斥使用。 */
#define FONT_STAGE_BASE     0x08180000
#define FONT_STAGE_MAX_SIZE (512u * 1024u)

/* 字库：暂存区 -> 运行区 整包搬运 + 回读比对；返回 1=成功 0=失败 */
uint8_t FontStageMoveToRun(uint32_t len);
/* 字库：刷新运行字模指针（display.cpp 取模用），搬运成功后调用 */
void    FontRunPtrRefresh(void);

#ifndef FLASH_BACKUP_START
#define FLASH_BACKUP_START 0x8100000   // 程序备份空间(bank1)，与 4gNetWork.h 同值
#endif

extern uint16_t FONT_LEN;//读取汉字长度

extern uint32_t ASC2_1206;//ASCII字模起始位置 固定为偏地址后8个字节
extern uint32_t FONT_1206;//汉字模起始位置 //总共95个ascii码，每个占9个字节 再加上8字节信息码
extern uint32_t FONT_TXT;//起始位置第4个字节，指定了汉字内码的偏移地址
extern uint32_t FONT_TXT2;//


typedef struct
{
	uint8_t     NC;
	uint8_t     upcmd;
	uint16_t     tLen;
	uint16_t  tpcount;
	uint16_t _tpcount;
	uint16_t  cpcount;
	uint16_t _cpcount;
} UpDateInfo;

enum{
	UPDATE_NON=0,
	UPDATE_INIT,
	UPDATE_START,
	UPDATE_DOING,
	UPDATE_STOP,
	UPDATE_ERR
};



class UpgradeCode{
	
public:		
	
	uint8_t UpdateFlag;
	
	UpgradeCode(void);
 ~UpgradeCode(void);

  // void InitUpgrade(uartInfo * _uartInfo);
   void ErrEscUpData(void);
   uint8_t * UpDateFlash(uint8_t *pdat,uint16_t * _plen,uint8_t ch);
   uint8_t * handle_received_data(uint16_t * lenth);
   
   void CheckUpgradeTimeOut(void);
	 bool InitUpgrade(uint8_t * send ,uint8_t *recv);
   bool IsInUpgrade(void);
   void SetUpgrade(uint8_t *recvbuf);
private:	
	

  
	uint16_t PackNum;
	uint16_t packlen;
	uint8_t upDataErrCount;

	uint8_t isUpDataTimeOut;

	uint8_t *strDatatype;
	uint8_t *strVer;
	uint8_t *strCmd;


	uint32_t updataflashaddr;
	uint32_t upgrade_flag[3];
   void SaveDataToFlash(uint16_t num,uint8_t *pdata);
  int8_t getInfodata(uint8_t *str);

uint8_t * ReplyUpData(uint8_t cmd, uint8_t* asw,uint16_t * _plen);
	
	uint8_t *pTX_BUF;
  uint8_t *pRX_BUF;
	
};

int8_t CheckCrc16(uint8_t *addr,uint32_t num,uint8_t *pcrc);


extern UpgradeCode comUpgrade;

/* 软复位（定义于 UpgradeCode.cpp）；原声明曾散落在 InitAllFunAndPara.h，P2 归位至此 */
void SoftReset(void);

#endif



