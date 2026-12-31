#!/usr/bin/env python3
"""docs/guide.txt -> core/guide_data.h: the words of the guide on the screen (core/guide.c), packed.

A byte under 128 is a character: 1 ends a line, 2 a head (its line goes on), 3 starts a screen of knobs, 4 one of
heads, 5 ends a topic. From 128 up a byte stands for two others (GUIDE_PAIR), which may be such bytes too: the
commonest pair in what is left is replaced over and over, until that no longer saves anything."""
import collections
import pathlib

root = pathlib.Path(__file__).resolve().parent.parent
out, names = [], []
for line in (root / "docs/guide.txt").read_text().splitlines():
    line = line.strip()
    if not line or line[0] == "#":
        continue
    if line[0] == "=":
        if names:
            out.append(5)
        names.append(line[1:].strip())
    elif line[0] in "~-" and line[1:2] == " ":
        out += [3 if line[0] == "~" else 4, *line[2:].encode(), 1]
    else:
        out += [*line.replace(" | ", "\2").encode(), 1]
out.append(5)
raw, pairs = len(out), []
while len(pairs) < 128:
    seen, last = collections.Counter(), None
    for i, p in enumerate(zip(out, out[1:])):
        if last == (i - 1, p):                   # (aaa is one pair, not two)
            last = None
            continue
        if 5 not in p:                           # (a topic's end is looked for byte by byte)
            seen[p] += 1
        last = (i, p)
    p, n = min(seen.items(), key=lambda s: (-s[1], s[0]))
    if n < 4:
        break
    new, i = [], 0
    while i < len(out):
        if tuple(out[i:i + 2]) == p:
            new.append(128 + len(pairs))
            i += 2
        else:
            new.append(out[i])
            i += 1
    out = new
    pairs.append(p)


def table(v):
    return "\n".join("    " + ", ".join(map(str, v[i:i + 24])) + "," for i in range(0, len(v), 24))


(root / "core/guide_data.h").write_text(
    "/* made by tools/guide.py from docs/guide.txt: edit that */\n"
    f"#define GUIDE_TOPICS {len(names)}\n"
    f"static const uint8_t GUIDE_PAIR[{2 * len(pairs)}] = {{\n{table([b for p in pairs for b in p])}\n}};\n"
    f"static const uint8_t GUIDE[{len(out)}] = {{\n{table(out)}\n}};\n")
print(f"{len(names)} topics, {raw} characters in {len(out) + 2 * len(pairs)} bytes")
