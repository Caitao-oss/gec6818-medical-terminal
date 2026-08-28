#!/bin/bash
#
# gen_chars.sh - 从 UI 源码的字符串字面量里收集全部用到的中文字符
# 输出的字符列表粘到 tools/gen_font.sh 的 SYMBOLS 里再重新生成字体
python3 -c "
import glob, re
chars = set()
for f in glob.glob('my_project/mysrc/ui/*.c'):
    text = open(f, encoding='utf-8').read()
    for s in re.findall(r'\"([^\"]*)\"', text):
        for ch in s:
            if ord(ch) > 0x7F:
                chars.add(ch)
print(''.join(sorted(chars)))
"
