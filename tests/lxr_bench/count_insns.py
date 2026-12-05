"""Counts guest instructions executed, from a qemu `-d in_asm,exec,nochain` log (qemu's built-in tracing).

in_asm logs each translated block once; without a disassembler qemu prints its bytes as `OBJD-A:` (ARM, 4 bytes
per instruction) or `OBJD-T:` (Thumb: 2 bytes, or 4 when the first halfword starts 0b11101/0b11110/0b11111).
exec logs every execution of a block by its guest PC. Instructions executed = sum over executions of the number of
instructions in the block at that PC."""

import re
import sys


def thumb_count(data):
    n = i = 0
    while i + 1 < len(data):
        hw = data[i] | (data[i + 1] << 8)
        i += 4 if (hw >> 11) in (0b11101, 0b11110, 0b11111) else 2
        n += 1
    return n


if __name__ == "__main__":
    block_insns = {}
    current = None
    executed = 0
    pc_re = re.compile(r"^0x([0-9a-f]+):")
    trace_re = re.compile(r"^Trace \d+: 0x[0-9a-f]+ \[[0-9a-f]+/([0-9a-f]+)/")
    with open(sys.argv[1], errors="replace") as f:
        for line in f:
            if line.startswith("IN:"):
                current = "pending"
                continue
            m = pc_re.match(line)
            if m and current == "pending":
                current = int(m.group(1), 16)
                block_insns[current] = 0
                continue
            if line.startswith("OBJD-") and isinstance(current, int):
                data = bytes.fromhex(line.split(":", 1)[1].strip())
                block_insns[current] += (
                    len(data) // 4 if line.startswith("OBJD-A") else thumb_count(data)
                )
                continue
            t = trace_re.match(line)
            if t:
                executed += block_insns.get(int(t.group(1), 16), 0)
    print(executed)
