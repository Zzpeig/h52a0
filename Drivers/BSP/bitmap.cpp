#include "bitmap.h"

/**
 * @brief 构造函数实现
 */
Bitmap::Bitmap(uint8_t* bitmap_ptr, uint32_t bit_length)
    : m_bitmap_ptr(bitmap_ptr), m_bit_length(bit_length)
{
    // 计算位图所需字节数（向上取整）
    m_byte_length = (bit_length + 7) / 8;
}

/**
 * @brief 按位检查实现
 */
bool Bitmap::CheckBit(uint32_t bit_idx) const
{
    if (!IsValid(bit_idx))
    {
        return false;
    }

    uint32_t byte_idx = bit_idx / 8;
    uint8_t bit_offset = bit_idx % 8;
    return (m_bitmap_ptr[byte_idx] & (1U << bit_offset)) != 0;
}

/**
 * @brief 按位清除实现
 */
bool Bitmap::ClearBit(uint32_t bit_idx)
{
    if (!IsValid(bit_idx))
    {
        return false;
    }

//    CRITICAL_ENTER(); // 嵌入式临界区保护
    uint32_t byte_idx = bit_idx / 8;
    uint8_t bit_offset = bit_idx % 8;
    m_bitmap_ptr[byte_idx] &= ~(1U << bit_offset);
//    CRITICAL_EXIT();

    return true;
}

/**
 * @brief 按位置位实现
 */
bool Bitmap::SetBit(uint32_t bit_idx)
{
    if (!IsValid(bit_idx))
    {
        return false;
    }

   // CRITICAL_ENTER(); // 嵌入式临界区保护
    uint32_t byte_idx = bit_idx / 8;
    uint8_t bit_offset = bit_idx % 8;
    m_bitmap_ptr[byte_idx] |= (1U << bit_offset);
 //   CRITICAL_EXIT();

    return true;
}

/**
 * @brief 全部清除实现
 */
bool Bitmap::ClearAll()
{
    if (m_bitmap_ptr == NULL || m_byte_length == 0)
    {
        return false;
    }

 //   CRITICAL_ENTER();
    memset(m_bitmap_ptr, 0x00, m_byte_length); // 批量置0
 //   CRITICAL_EXIT();

    return true;
}

/**
 * @brief 全部置位实现
 */
bool Bitmap::SetAll()
{
    if (m_bitmap_ptr == NULL || m_byte_length == 0)
    {
        return false;
    }

 //   CRITICAL_ENTER();
    memset(m_bitmap_ptr, 0xFF, m_byte_length); // 批量置1

    // 修正最后一个字节的多余位（若总位数不是8的整数倍）
    if (m_bit_length % 8 != 0)
    {
        uint8_t last_byte_mask = (1U << (m_bit_length % 8)) - 1;
        m_bitmap_ptr[m_byte_length - 1] &= last_byte_mask;
    }
//    CRITICAL_EXIT();

    return true;
}

/**
 * @brief 设置位图地址和长度实现
 */
void Bitmap::SetBitmap(uint8_t* bitmap_ptr, uint32_t bit_length)
{
    m_bitmap_ptr = bitmap_ptr;
    m_bit_length = bit_length;
    m_byte_length = (bit_length + 7) / 8; // 重新计算字节数
}

/**
 * @brief 获取位图总位数实现
 */
uint32_t Bitmap::GetBitLength() const
{
    return m_bit_length;
}

/**
 * @brief 获取位图字节长度实现
 */
uint32_t Bitmap::GetByteLength() const
{
    return m_byte_length;
}

/**
 * @brief 获取位图指针实现
 */
uint8_t* Bitmap::GetBitmapPtr() const
{
    return m_bitmap_ptr;
}

/**
 * @brief 检查位图中是否存在至少一位为 1
 *有则返回 true，全 0 则返回 false。
 */
bool Bitmap::HasAnyBitSet() const
{
    // 空指针或长度为0，直接返回false
    if (m_bitmap_ptr == NULL || m_bit_length == 0) {
        return false;
    }

    // 遍历所有字节，只要有一个字节非0，说明存在位为1
    for (uint32_t i = 0; i < m_byte_length; ++i) {
        if (m_bitmap_ptr[i] != 0) {
            return true;
        }
    }

    // 所有字节都是0，返回false
    return false;
}





/**
 * @brief 私有校验函数实现
 */
bool Bitmap::IsValid(uint32_t bit_idx) const
{
    return (m_bitmap_ptr != NULL) && (bit_idx < m_bit_length);
}