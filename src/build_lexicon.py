from pathlib import Path
import math, sys
root = Path(__file__).resolve().parents[1]
deps = root.parent / "ai-pinyin-build-tools" / "lexicon"
sys.path.insert(0, str(deps))
from pypinyin import lazy_pinyin
best = {}
for line in (deps/"jieba"/"dict.txt").read_text(encoding="utf8").splitlines():
    word, freq, _ = line.split()
    freq = int(freq)
    if freq < 20 or len(word) > 8 or not all('\u4e00' <= c <= '\u9fff' for c in word): continue
    key = ''.join(lazy_pinyin(word))
    if not key.isascii() or not key.isalpha(): continue
    if key not in best or freq > best[key][0]: best[key] = (freq,word)
# Conversational particles/pronouns often differ from news-corpus frequencies.
for key,word in zip("wo you yige wojuede juede jintian youdian kunle women mingtian zaijixu jixu taolunba taolun bangwo kanxia weishenme ni hao nihao shurufa zhege keyi ma le ba".split(),
                    "我 有 一个 我觉得 觉得 今天 有点 困了 我们 明天 再继续 继续 讨论吧 讨论 帮我 看下 为什么 你 好 你好 输入法 这个 可以 吗 了 吧".split()):
    best[key]=(500000,word)
# Keep ambiguous readings local to a collocation; do not change standalone zhengduan.
contexts={''.join(lazy_pinyin(phrase)):phrase for phrase in
          ("我想输入","比如说","更多的","整段词语","整段文字","整段拼音","整段代码","整段话","国际争端","领土争端","解决争端")}
for key,phrase in contexts.items(): best[key]=(60000,phrase)
lines=[]
for key,(freq,word) in sorted(best.items()):
    flag="\tcontext" if key in contexts else ""
    lines.append(f"{key}\t{word}\t{round(100*math.log(60000000/freq))}{flag}\n")
(root/"dist"/"lexicon.tsv").write_bytes("".join(lines).encode("utf8"))
print(len(best), "entries")
