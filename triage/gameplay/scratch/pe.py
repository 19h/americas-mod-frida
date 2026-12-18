"""Minimal read-only PE VA reader for game_scarlett_master.exe (scratch helper, agent W)."""
import struct, sys

EXE = '/media/null/ares/gta6/game/game_scarlett_master.exe'


class PE:
    def __init__(self, path=EXE):
        self.f = open(path, 'rb')
        d = self.f.read(0x1000)
        pe = struct.unpack_from('<I', d, 0x3C)[0]
        nsec = struct.unpack_from('<H', d, pe + 6)[0]
        optsz = struct.unpack_from('<H', d, pe + 20)[0]
        self.base = struct.unpack_from('<Q', d, pe + 24 + 24)[0]
        self.secs = []
        so = pe + 24 + optsz
        for i in range(nsec):
            name, vsz, va, rsz, raw = struct.unpack_from('<8sIIII', d, so + 40 * i)
            self.secs.append((self.base + va, vsz, rsz, raw))

    def read(self, va, n):
        for sva, vsz, rsz, raw in self.secs:
            if sva <= va < sva + max(vsz, rsz):
                off = va - sva
                if off >= rsz:
                    return b'\0' * n
                self.f.seek(raw + off)
                return self.f.read(n)
        return None

    def u32(self, va):
        return struct.unpack('<I', self.read(va, 4))[0]

    def u64(self, va):
        return struct.unpack('<Q', self.read(va, 8))[0]

    def f32(self, va):
        return struct.unpack('<f', self.read(va, 4))[0]


if __name__ == '__main__':
    p = PE()
    va = int(sys.argv[1], 16)
    n = int(sys.argv[2]) if len(sys.argv) > 2 else 64
    print(p.read(va, n).hex(' '))
