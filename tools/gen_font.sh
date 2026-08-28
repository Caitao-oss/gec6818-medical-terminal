#!/bin/bash
#
# gen_font.sh - 重新生成中文界面字体（tools/ 流程，产物被 .gitignore 排除）
#
# 注意：DroidSansFallbackFull.ttf 是纯 CJK 回退字体，不含拉丁字形！
# 所以 ASCII 0x20-0x7E 和 ℃○● 符号要用 DejaVuSans.ttf，汉字用 Droid fallback，
# lv_font_conv 支持多个 --font 参数自动合成一个字体。
# 新增界面文案出现缺字（显示为空白/方框）时：
#   1. 先跑 tools/gen_chars.sh 收集新字符，追加进下面 SYMBOLS 列表
#   2. 重跑本脚本，然后 cmake --build build
#
# 产物: my_project/myinclude/ui_chinese_font.c（字体名必须保持 ui_chinese_font）
set -e

OUT=my_project/myinclude/ui_chinese_font.c

#界面全部中文字符（gen_chars.sh 收集）
SYMBOLS="一上下不今件体保信修健入出删别刷前加务医压发取口叫名呼器回图在地大失姓存完定宣密小已年库康开张弹当录心志态急性总息患慧成户按据接提收改教数文断新无日时智服未本材查案档氧测消添温焦片物状率理用电疗登监盘码确端管系素紧终绑络统网置者聚药藏血视解认记设话询请败起跳输返连送配醒重量键间除隐频龄，："

npx --yes lv_font_conv@1.5.3 \
    --font /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf \
        --range 0x20-0x7E,0x2103,0x25CB,0x25CF \
    --font /usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf \
        --symbols "$SYMBOLS" \
    --size 16 --bpp 4 --format lvgl \
    --no-compress \
    --lv-font-name ui_chinese_font \
    -o "$OUT"

echo "generated: $OUT ($(wc -c < $OUT) bytes)"
