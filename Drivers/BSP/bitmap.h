#ifndef  __BITMAP_H
#define  __BITMAP_H


#include "gd32f4xx.h"
#include <string.h>
/**
 * @brief 通用位图操作类
 * @note  适配嵌入式场景，支持任意长度的位图操作
 *        线程安全需外部加锁（或内部集成临界区）
 *        类不管理位图缓冲区的内存生命周期，由外部负责分配/释放
 */
class Bitmap
{
public:
    /**
     * @brief 构造函数
     * @param bitmap_ptr 位图缓冲区指针（外部传入）
     * @param bit_length 位图总位数（如128位、256位）
     */
    Bitmap(uint8_t* bitmap_ptr = NULL, uint32_t bit_length = 0);

    /**
     * @brief 析构函数（默认，不释放外部内存）
     */
    ~Bitmap() {};

    // -------------------------- 核心操作函数 --------------------------
    /**
     * @brief 按位检查：判断指定位是否置1
     * @param bit_idx 位序号（从0开始）
     * @return true=置1，false=置0/参数异常
     */
    bool CheckBit(uint32_t bit_idx) const;

    /**
     * @brief 按位清除：将指定位置0
     * @param bit_idx 位序号（从0开始）
     * @return true=操作成功，false=参数异常
     */
    bool ClearBit(uint32_t bit_idx);

    /**
     * @brief 按位置位：将指定位置1
     * @param bit_idx 位序号（从0开始）
     * @return true=操作成功，false=参数异常
     */
    bool SetBit(uint32_t bit_idx);

    /**
     * @brief 全部清除：将位图所有位置0
     * @return true=操作成功，false=位图指针为空/长度为0
     */
    bool ClearAll();

    /**
     * @brief 全部置位：将位图所有位置1
     * @return true=操作成功，false=位图指针为空/长度为0
     */
    bool SetAll();

    /**
     * @brief 设置位图地址和长度（动态更新位图）
     * @param bitmap_ptr 新的位图缓冲区指针
     * @param bit_length 新的位图总位数
     */
    void SetBitmap(uint8_t* bitmap_ptr, uint32_t bit_length);

    // -------------------------- 辅助函数 --------------------------
    /**
     * @brief 获取位图总位数
     * @return 位图总位数
     */
    uint32_t GetBitLength() const;

    /**
     * @brief 获取位图字节长度
     * @return 位图字节长度
     */
    uint32_t GetByteLength() const;

    /**
     * @brief 获取位图指针
     * @return 位图缓冲区指针
     */
    uint8_t* GetBitmapPtr() const;
		
		
		/**
		 * @brief 检查位图中是否存在至少一位为 1
		 *有则返回 true，全 0 则返回 false。
		 */
		bool HasAnyBitSet() const;

private:
    /**
     * @brief 校验位序号是否合法
     * @param bit_idx 位序号
     * @return true=合法，false=非法（指针空/序号越界）
     */
    bool IsValid(uint32_t bit_idx) const;

    // 私有成员
    uint8_t* m_bitmap_ptr;  // 位图缓冲区指针（外部内存）
    uint32_t m_bit_length;  // 位图总位数
    uint32_t m_byte_length; // 位图字节长度（派生：(bit_length + 7) / 8）
};

// 嵌入式临界区宏（需根据实际平台替换，默认空实现）
//#ifndef CRITICAL_ENTER
//#define CRITICAL_ENTER()  do {} while(0)
//#endif

//#ifndef CRITICAL_EXIT
//#define CRITICAL_EXIT()   do {} while(0)
//#endif

#endif // BITMAP_H