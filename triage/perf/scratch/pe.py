#!/usr/bin/env python3
"""Read-only PE helpers for game_scarlett_master.exe (image base 0x140000000).

usage:
  pe.py ptr VA            # find 8-byte absolute pointers to VA and rip-relative refs (disp32) to VA in code
  pe.py read VA N         # hex dump N bytes at VA
  pe.py f32 VA [N]        # read N floats
  pe.py u32 VA [N]        # read N u32
  pe.py imm32 VALUE       # count/locate 4-byte immediates equal to VALUE in .prime code (raw, unaligned)
"""
import struct, sys

PE = "/media/null/ares/gta6/game/game_scarlett_master.exe"
BASE = 0x140000000
data = open(PE, "rb").read()
e = struct.unpack_from("<I", data, 0x3C)[0]
nsec = struct.unpack_from("<H", data, e + 6)[0]
opt = struct.unpack_from("<H", data, e + 20)[0]
secs = []
for i in range(nsec):
    o = e + 24 + opt + 40 * i
    name = data[o:o + 8].rstrip(b"\0").decode(errors="replace")
    vsz, va, rsz, raw = struct.unpack_from("<IIII", data, o + 8)
    secs.append((name, va, vsz, raw, rsz))

def va2off(va):
    rva = va - BASE
    for n, sva, vsz, raw, rsz in secs:
        if sva <= rva < sva + max(vsz, rsz):
            if rva - sva < rsz:
                return raw + rva - sva
    return None

def off2va(off):
    for n, sva, vsz, raw, rsz in secs:
        if raw <= off < raw + rsz:
            return BASE + sva + off - raw
    return None

def code_secs():
    return [s for s in secs if s[0] in (".prime", ".text")]

def main():
    cmd = sys.argv[1]
    if cmd == "secs":
        for s in secs:
            print(s[0], hex(BASE + s[1]), hex(s[2]), hex(s[3]), hex(s[4]))
    elif cmd == "read":
        va = int(sys.argv[2], 16); n = int(sys.argv[3])
        o = va2off(va); print(data[o:o + n].hex())
    elif cmd in ("f32", "u32"):
        va = int(sys.argv[2], 16); n = int(sys.argv[3]) if len(sys.argv) > 3 else 1
        o = va2off(va)
        fmt = "<%d%s" % (n, "f" if cmd == "f32" else "I")
        print(struct.unpack_from(fmt, data, o))
    elif cmd == "ptr":
        va = int(sys.argv[2], 16)
        pat = struct.pack("<Q", va)
        i = data.find(pat)
        while i >= 0:
            print("abs ptr at", hex(off2va(i)))
            i = data.find(pat, i + 1)
        for n, sva, vsz, raw, rsz in code_secs():
            for k in range(raw, raw + rsz - 4):
                pass
        # rip-relative: disp32 at off p, next ip = va(p)+4+extra; scan with extra 0..5
        for n, sva, vsz, raw, rsz in code_secs():
            blob = data[raw:raw + rsz]
            base_va = BASE + sva
            # vectorised scan via struct iteration is slow; use simple loop over candidate low bytes
            for extra in range(0, 6):
                for p in range(0, len(blob) - 4):
                    pass
                break
            break
        print("(rip-relative scan: use IDA xrefs)")
    elif cmd == "imm32":
        val = int(sys.argv[2], 0)
        pat = struct.pack("<I", val & 0xFFFFFFFF)
        for n, sva, vsz, raw, rsz in code_secs():
            i = data.find(pat, raw, raw + rsz)
            c = 0
            while i >= 0:
                c += 1
                if c <= 400:
                    print(hex(off2va(i)))
                i = data.find(pat, i + 1, raw + rsz)
            print("#", n, "count", c)

if __name__ == "__main__":
    main()
