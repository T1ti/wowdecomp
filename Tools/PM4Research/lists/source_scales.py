"""Writes source_scales.txt and usual_scales.txt: the M2 scales that the Cataclysm _obj0 of the development map stores one too small or that
guess_scale() has wrong, as older clients have them (docs/PM4.md, "source-scales" and "usual-scales").

Much of the map was pasted from the continents. The clients up to 2.4 and most maps of the 3.0.1 alpha hold the scales before they were
rounded to 1/576; an M2 there with the same model and the same turn (but for quarter turns), whose scale is stored as the _obj0 has it,
is the one that was pasted. Reads no PM4 file. A line: model, the turns about x and z and the one about the up axis within 90 degrees, scale.
usual_scales.txt: of two scales that are stored as the same number the one that the older clients have USUAL times as often, where it is not
bake_scale()'s, for a placement without a source; a number a line.
python -I source_scales.py <World/Maps folder or .MPQ> ..."""
import collections
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import pm4lib
import release_wmos

USUAL = 2      # times as often; 5 placements at least


def map_files(source):
    """(name, bytes up to the first MCNK) of a source's ADTs."""
    if source.lower().endswith('.mpq'):
        archive = release_wmos.Archive(source)
        for name in sorted({n.strip() for n in archive.read('(listfile)').decode('latin1').splitlines()}):
            if name.lower().endswith('.adt') and archive.block(name) is not None:
                yield name, archive.read(name)
        return
    for folder, _, names in os.walk(source):
        for name in sorted(names):
            if name.lower().endswith('.adt'):
                with open(os.path.join(folder, name), 'rb') as f:
                    data = b''
                    while True:
                        head = f.read(8)
                        if len(head) < 8 or head[:4] == b'KNCM':
                            break
                        data += head + f.read(struct.unpack_from('<I', head, 4)[0])
                yield name, data


def placements(data):
    """[(model, turn, scale)] of an ADT's MDDF."""
    c, at = {}, 0
    while at + 8 <= len(data) and data[at:at + 4] != b'KNCM':
        size = struct.unpack_from('<I', data, at + 4)[0]
        c[data[at:at + 4]] = data[at + 8:at + 8 + size]
        at += 8 + size
    if not c.get(b'FDDM'):
        return []
    names, ids = c[b'XDMM'], struct.unpack('<%dI' % (len(c[b'DIMM']) // 4), c[b'DIMM'])
    rows = [struct.unpack_from('<2I3f3f2H', c[b'FDDM'], i) for i in range(0, len(c[b'FDDM']), 36)]
    return [(names[ids[r[0]]:names.index(b'\0', ids[r[0]])].decode('latin1'), r[5:8], r[8]) for r in rows]


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    found = collections.defaultdict(set)         # the scales the sources have for a key
    different = set()                            # (key, scale) of the maps that were not rounded
    for source in sys.argv[1:]:
        for _, data in map_files(source):
            P = placements(data)
            scaled = [pm4lib.stored_scale(s) != s for _, _, s in P if s != 1024]
            unrounded = len(scaled) >= 5 and sum(scaled) > 0.15 * len(scaled)       # else its scales may be rounded ones, too
            for model, turn, s in P:
                if unrounded or pm4lib.stored_scale(s) != s:
                    found[pm4lib.scale_key(model, turn, pm4lib.stored_scale(s))].add(s)
                if unrounded:
                    different.add((pm4lib.scale_key(model, turn, pm4lib.stored_scale(s)), s))
    often = collections.Counter(s for _, s in different)
    usual = []
    for s in range(1, max(often)):
        if pm4lib.stored_scale(s) == s == pm4lib.stored_scale(s + 1):
            more, less = sorted((s, s + 1), key=lambda q: -often[q])
            if often[more] >= 5 and often[more] > USUAL * often[less] and more != pm4lib.bake_scale(s):
                usual.append(more)
    with open(os.path.join(HERE, 'usual_scales.txt'), 'w', newline='\n') as f:
        f.write('\n'.join(map(str, usual)) + '\n')
    out = set()
    for f in os.listdir(pm4lib.DATA):
        m = re.match(r'%s_(\d+)_(\d+)_obj0\.adt$' % pm4lib.MAP, f)
        for q in (pm4lib.objects(int(m[1]), int(m[2]), raw=True)['mddf'] if m else ()):
            key = pm4lib.scale_key(q['file'], q['rot'], q['scale'])
            if len(found.get(key, ())) == 1 and pm4lib.guess_scale(key) not in found[key]:
                out.add('%s\t%.2f\t%.2f\t%.2f\t%d' % (*key[:4], *found[key]))
    with open(os.path.join(HERE, 'source_scales.txt'), 'w', newline='\n') as f:
        f.write('\n'.join(sorted(out)) + '\n')
    print(len(out), 'lines,', len(usual), 'usual scales')


if __name__ == '__main__':
    main()
