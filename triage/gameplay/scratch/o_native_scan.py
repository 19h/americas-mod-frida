#!/usr/bin/env python3
"""O-workstream scratch: look for known native-handler hashes in script programs.

Reads extracted script programs (read-only) and prints matches to stdout.
Tests the raw value and all 64 rotations against every aligned u64 in the
+0xA8 array (count at +0xB8), and also scans whole files for raw/rotated values.
Usage: python3 -I o_native_scan.py <ysc.bin>...
"""
import struct
import sys

HASHES = {
    'veh_store_temp': 0x22f74e670a7452d6,
    'veh_store_full_unsaved': 0x7c4a420de0927e91,
    'veh_store_saved': 0xb06b500dcd937238,
    'veh_restore_into': 0x2d38d84fa78de555,
    'veh_apply_B': 0x0c9944b00bbaaa5b,
    'veh_apply_A': 0x0bd67fb8d7739376,
    'veh_set_persistent': 0xbedbdbfd91a69e2e,
    'veh_enumerate': 0xfdd11d31045e5532,
    'veh_getkey': 0xecab6cd21d966cc2,
    'veh_getkey2': 0x07f708582ffba237,
}
M = (1 << 64) - 1


def rotl(v, r):
    r &= 63
    return ((v << r) | (v >> (64 - r))) & M if r else v


ROT = {}
for name, h in HASHES.items():
    for r in range(64):
        ROT[rotl(h, r)] = (name, r)


def main():
    stats = {}
    for path in sys.argv[1:]:
        d = open(path, 'rb').read()
        if len(d) < 0x100:
            continue
        base = struct.unpack_from('<Q', d, 0xA8)[0]
        cnt = struct.unpack_from('<I', d, 0xB8)[0]
        off = base - 0x50000000 if base >= 0x50000000 else base
        if 0 <= off < len(d) and cnt < 100000 and off + 8 * cnt <= len(d):
            for i in range(cnt):
                v = struct.unpack_from('<Q', d, off + 8 * i)[0]
                if v in ROT:
                    name, r = ROT[v]
                    stats.setdefault(name, []).append((path.rsplit('/', 1)[-1], i, r, cnt))
        else:
            stats.setdefault('_bad_table', []).append(path.rsplit('/', 1)[-1])
    for k, v in stats.items():
        print(k, len(v), v[:8])


if __name__ == '__main__':
    main()
