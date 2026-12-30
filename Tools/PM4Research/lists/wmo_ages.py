"""Writes wmo_ages.txt: when the 3.3.5 client's WMOs were last exported. "2.0": every group file is the same in the 2.0 beta client (build
5991); "2.4": the same in the 2.4 client, and one came after that beta; "patch": one
stands in none of the 3.0 archives as it is now, so it came with patch.MPQ, patch-2.MPQ or patch-3.MPQ. The others, exported for 3.0, are not
listed. The own cut of their navmeshes ran in one of four arithmetics, by age (docs/PM4.md, "A model's own cut").
Reads the group files of the three clients and the archives' CRC lists, `(attributes)`.
python -I wmo_ages.py <extracted 2.0 beta client> <extracted 2.4 client> <3.3.5 client>/Data"""
import glob
import os
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import models
import release_wmos

ARCHIVES = ('common.MPQ', 'common-2.MPQ', 'expansion.MPQ', 'lichking.MPQ')     # 3.0


def crc(path):
    with open(path, 'rb') as f:
        return zlib.crc32(f.read())


def age(path, old, archives):
    """The age of the newest group file of a root WMO, None without groups. old: the 2.0 beta client and the 2.4 client."""
    ages = []
    for f in glob.glob(glob.escape(path[:-4]) + '_[0-9][0-9][0-9].wmo'):
        name, c = os.path.relpath(f, models.ROOT), crc(f)
        same = [i for i, client in enumerate(old) if os.path.exists(os.path.join(client, name)) and crc(os.path.join(client, name)) == c]
        if same:
            ages.append(same[0])
        else:
            blocks = [(a, a.block(name.replace('/', '\\'))) for a in archives]
            ages.append(2 if any(b is not None and a.crc[b] == c for a, b in blocks) else 3)
    return ('2.0', '2.4', '3.0', 'patch')[max(ages)] if ages else None


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    archives, lines = [release_wmos.Archive(os.path.join(sys.argv[3], n)) for n in ARCHIVES], []
    for d, _, files in os.walk(os.path.join(models.ROOT, 'World', 'wmo')):
        for f in files:
            if f.lower().endswith('.wmo') and not (f[-7:-4].isdigit() and f[-8] == '_'):
                a = age(os.path.join(d, f), sys.argv[1:3], archives)
                if a in ('2.0', '2.4', 'patch'):
                    lines.append(a + ' ' + os.path.relpath(os.path.join(d, f), models.ROOT).replace('/', '\\').lower())
    with open(os.path.join(HERE, 'wmo_ages.txt'), 'w', newline='\n') as out:
        out.write('\n'.join(sorted(lines)) + '\n')
    print(', '.join('%d %s' % (sum(q.startswith(a + ' ') for q in lines), a) for a in ('2.0', '2.4', 'patch')))


if __name__ == '__main__':
    main()
