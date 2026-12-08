#!/bin/bash
# check_gbk.sh — 检查项目中所有 GBK 源文件是否被破坏
# 用法: bash check_gbk.sh
# 退出码: 0=正常, 1=发现损坏文件

DIR="${1:-.}"
BROKEN=0

echo "=== 检查 GBK 编码完整性 ==="

while IFS= read -r -d '' f; do
    # 跳过 .git 目录和二进制文件
    [[ "$f" == *".git"* ]] && continue

    # 检查是否是 GBK 文件（用 file 排除 UTF-8 和 ASCII）
    enc=$(file --mime-encoding "$f" 2>/dev/null)
    if echo "$enc" | grep -q 'utf-8\|us-ascii'; then
        continue
    fi

    # iso-8859-1 = 可能是 GBK，进一步检查
    if echo "$enc" | grep -q 'iso-8859-1'; then
        # 检查是否包含 U+FFFD 替换字节 (ef bf bd)
        if xxd "$f" 2>/dev/null | grep -q 'efbf bd'; then
            echo "✗ 损坏: $f (含 U+FFFD 替换字符)"
            BROKEN=1
            continue
        fi

        # 尝试用 GBK 解码，检查是否能完整解码
        if iconv -f gbk -t utf-8 "$f" > /dev/null 2>&1; then
            # 再转回去验证无损
            if ! iconv -f gbk -t utf-8 "$f" 2>/dev/null | iconv -f utf-8 -t gbk 2>/dev/null | diff -q "$f" - > /dev/null 2>&1; then
                echo "✗ 损坏: $f (GBK→UTF-8→GBK 转换不一致)"
                BROKEN=1
            fi
        else
            echo "✗ 损坏: $f (无法按 GBK 解码)"
            BROKEN=1
        fi
    fi
done < <(find "$DIR" -type f \( -name '*.c' -o -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \) -print0)

if [ "$BROKEN" -eq 0 ]; then
    echo "✓ 所有 GBK 文件编码正常"
fi

exit $BROKEN
