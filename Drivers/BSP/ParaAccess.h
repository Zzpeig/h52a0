#ifndef __PARA_ACCESS_H
#define __PARA_ACCESS_H

#include <stdint.h>

/* ── P2 参数访问注入（2026-09-29）──
   BSP 服务层经此函数指针读写参数，不依赖具体参数系统（PARAFAT 实例）。
   实现桥（User 层，内部走 parafat.getPara/setPara）在初始化时注册。
   约定：get 返回 true = 读到（4 字节写入 *val）；set 无返回。
   目标工程只需实现这两个函数即可移植本层服务模块。 */
typedef bool (*PfnParaGet)(uint16_t id, uint32_t *val);
typedef void (*PfnParaSet)(uint16_t id, uint32_t val);

#endif /* __PARA_ACCESS_H */
