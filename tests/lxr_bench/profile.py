"""Per-function instruction counts from a qemu in_asm/exec trace and the ELF's symbol table (arm-none-eabi-nm)."""

import bisect
import re
import subprocess
import sys

sys.path.insert(0, ".")
log, elf, nm = sys.argv[1], sys.argv[2], sys.argv[3]
syms = []
for l in subprocess.run(
    [nm, "-C", "--defined-only", "-n", elf], capture_output=True, text=True, check=True
).stdout.splitlines():
    p = l.split(" ", 2)
    if len(p) == 3 and p[1] in "tTwW":
        syms.append((int(p[0], 16), p[2]))
addrs = [a for a, _ in syms]


def name(pc):
    i = bisect.bisect_right(addrs, pc) - 1
    return syms[i][1] if i >= 0 else "?"


from count_insns import thumb_count

blocks, cur, per = {}, None, {}
pc_re = re.compile(r"^0x([0-9a-f]+):")
tr = re.compile(r"^Trace \d+: 0x[0-9a-f]+ \[[0-9a-f]+/([0-9a-f]+)/")
with open(log, errors="replace") as log_file:
    for line in log_file:
        if line.startswith("IN:"):
            cur = "p"
            continue
        m = pc_re.match(line)
        if m and cur == "p":
            cur = int(m.group(1), 16)
            blocks[cur] = 0
            continue
        if line.startswith("OBJD-") and isinstance(cur, int):
            d = bytes.fromhex(line.split(":", 1)[1].strip())
            blocks[cur] += len(d) // 4 if line.startswith("OBJD-A") else thumb_count(d)
            continue
        t = tr.match(line)
        if t:
            pc = int(t.group(1), 16)
            n = name(pc)
            per[n] = per.get(n, 0) + blocks.get(pc, 0)
tot = sum(per.values())
for n, c in sorted(per.items(), key=lambda x: -x[1])[:14]:
    print(f"{100 * c / tot:5.1f}%  {c:9d}  {n[:90]}")
