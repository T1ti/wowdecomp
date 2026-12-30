"""Writes release_wmos.txt: the root WMOs whose group files are the same in the release archive (Data/wmo.MPQ of a 1.x client) and in
the 3.3.5 client (WOW_CLIENT_ROOT). Their navmeshes were baked with the older tool (docs/PM4.md, "Two tool versions").
Reads the archive's own CRC list, `(attributes)`, and extracts nothing. python -I release_wmos.py <1.x client>/Data/wmo.MPQ"""
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import models

M32 = 0xFFFFFFFF
FILE_COMPRESSED, FILE_ENCRYPTED, FILE_FIX_KEY, FILE_SINGLE_UNIT = 0x200, 0x10000, 0x20000, 0x1000000


def _crypt_table():
    table, seed = [0] * 0x500, 0x100001
    for i in range(256):
        for j in range(i, 0x500, 256):
            seed = (seed * 125 + 3) % 0x2AAAAB
            hi = (seed & 0xFFFF) << 16
            seed = (seed * 125 + 3) % 0x2AAAAB
            table[j] = hi | (seed & 0xFFFF)
    return table


TABLE = _crypt_table()


def hash_name(name, kind):
    """kind 0: hash table position, 1 and 2: name check, 3: key"""
    a, b = 0x7FED7FED, 0xEEEEEEEE
    for c in name.upper().replace('/', '\\').encode('latin1'):
        a = TABLE[(kind << 8) + c] ^ ((a + b) & M32)
        b = (c + a + b + (b << 5) + 3) & M32
    return a


def decrypt(data, key):
    words, b = list(struct.unpack_from('<%dI' % (len(data) // 4), data)), 0xEEEEEEEE
    for i, w in enumerate(words):
        b = (b + TABLE[0x400 + (key & 0xFF)]) & M32
        w ^= (key + b) & M32
        key = (((~key << 21) + 0x11111111) | (key >> 11)) & M32
        b = (w + b + (b << 5) + 3) & M32
        words[i] = w
    return struct.pack('<%dI' % len(words), *words) + data[len(words) * 4:]


class Archive:
    """The names' hash table and the CRC32 of every file of an MPQ (format 1 or 2)."""

    def __init__(self, path):
        self.f = open(path, 'rb')
        magic, _, _, version, shift, hash_at, block_at, self.nhash, self.nblock = struct.unpack('<4sIIHHIIII', self.f.read(32))
        assert magic == b'MPQ\x1a', path
        if version:
            high, hash_high, block_high = struct.unpack('<QHH', self.f.read(12))
            assert not high, 'files past 4 GB'
            hash_at, block_at = hash_at + (hash_high << 32), block_at + (block_high << 32)
        self.sector = 512 << shift
        self.hashes = decrypt(self._at(hash_at, self.nhash * 16), hash_name('(hash table)', 3))
        self.blocks = decrypt(self._at(block_at, self.nblock * 16), hash_name('(block table)', 3))
        a = self.read('(attributes)')
        assert struct.unpack_from('<I', a, 4)[0] & 1, 'no CRC list'
        self.crc = struct.unpack_from('<%dI' % self.nblock, a, 8)

    def _at(self, offset, size):
        self.f.seek(offset)
        return self.f.read(size)

    def block(self, name):
        i, a, b = hash_name(name, 0) & (self.nhash - 1), hash_name(name, 1), hash_name(name, 2)
        for _ in range(self.nhash):
            x, y, _, block = struct.unpack_from('<IIII', self.hashes, i * 16)
            if block == M32:
                return None
            if (x, y) == (a, b) and block < self.nblock:
                return block
            i = (i + 1) % self.nhash

    def read(self, name):
        """one file, stored or zlib-compressed"""
        offset, packed, size, flags = struct.unpack_from('<IIII', self.blocks, self.block(name) * 16)
        key = 0
        if flags & FILE_ENCRYPTED:
            key = hash_name(name.split('\\')[-1], 3)
            if flags & FILE_FIX_KEY:
                key = ((key + offset) & M32) ^ size
        data = self._at(offset, packed)

        def part(d, want, k):
            if flags & FILE_ENCRYPTED:
                d = decrypt(d, (key + k) & M32)
            if len(d) < want:
                assert d[0] == 2, 'compression %#x' % d[0]
                return zlib.decompress(d[1:])
            return d
        if flags & FILE_SINGLE_UNIT:
            return part(data, size, 0)
        n = (size + self.sector - 1) // self.sector
        if flags & FILE_COMPRESSED:
            at = data[:(n + 1) * 4]
            at = struct.unpack('<%dI' % (n + 1), decrypt(at, (key - 1) & M32) if flags & FILE_ENCRYPTED else at)
        else:
            at = [i * self.sector for i in range(n)] + [size]
        return b''.join(part(data[at[i]:at[i + 1]], min(self.sector, size - i * self.sector), i) for i in range(n))


def unchanged(archive, path, name):
    """all group files are in the archive with the same content, and the archive has no further one"""
    i = 0
    while os.path.exists(path[:-4] + '_%03d.wmo' % i):
        block = archive.block(name[:-4] + '_%03d.wmo' % i)
        if block is None or archive.crc[block] != zlib.crc32(open(path[:-4] + '_%03d.wmo' % i, 'rb').read()):
            return False
        i += 1
    return i > 0 and archive.block(name[:-4] + '_%03d.wmo' % i) is None


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    archive, names = Archive(sys.argv[1]), []
    for d, _, files in os.walk(os.path.join(models.ROOT, 'World', 'wmo')):
        for f in files:
            path = os.path.join(d, f)
            name = os.path.relpath(path, models.ROOT).replace('/', '\\').lower()
            if f.lower().endswith('.wmo') and not (f[-7:-4].isdigit() and f[-8] == '_') and unchanged(archive, path, name):
                names.append(name)
    with open(os.path.join(HERE, 'release_wmos.txt'), 'w', newline='\n') as out:
        out.write('\n'.join(sorted(names)) + '\n')
    print(len(names), 'WMOs unchanged since the release archive')


if __name__ == '__main__':
    main()
