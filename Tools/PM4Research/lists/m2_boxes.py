"""Writes m2_boxes.txt: the header boxes that a later client has for M2s with particles (docs/PM4.md, "later-boxes").

A header box holds what the model's particles reach. That was computed anew after 3.3.5 and before the navmeshes were made; the 7.3.5 client has
those boxes. Taken for every model with a particle emitter whose collision mesh is still the one of the 3.3.5 client (WOW_CLIENT_ROOT). A model
with another mesh, the trees above all, or without particles was remade later, and keeps 3.3.5's box.
Reads the models that the development map's _obj0 files name, and no PM4 file. A line: model, low corner, high corner.
python -I m2_boxes.py <extracted 7.3.5 client>"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import models
import pm4lib


def header(path):
    """(header box as 6 floats, the collision mesh's triangles and vertices as bytes, particle emitters) of an M2 file, None without one."""
    if not path:
        return None
    with open(path, 'rb') as f:
        b = f.read()
    b = b[8:] if b[:4] == b'MD21' else b
    if b[:4] != b'MD20':
        return None
    nt, ot, nv, ov = struct.unpack_from('<4I', b, 0xD8)
    return struct.unpack_from('<6f', b, 0xA0), (b[ot:ot + nt * 2], b[ov:ov + nv * 12]), struct.unpack_from('<I', b, 0x128)[0]


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    names = set()
    for f in os.listdir(pm4lib.DATA):
        m = re.match(r'%s_(\d+)_(\d+)_obj0\.adt$' % pm4lib.MAP, f)
        names |= {q['file'].replace('/', '\\').lower() for q in (pm4lib.objects(int(m[1]), int(m[2]), raw=True)['mddf'] if m else ())}
    out = []
    for name in sorted(names):
        old, new = header(models.find_file(name)), header(models.find_file(name, sys.argv[1]))
        if old and new and old[2] and old[0] != new[0] and old[1] == new[1]:
            out.append('\t'.join([name, *('%.9g' % v for v in new[0])]))
    with open(os.path.join(HERE, 'm2_boxes.txt'), 'w', newline='\n') as f:
        f.write('\n'.join(out) + '\n')
    print(len(out), 'of', len(names), 'models')


if __name__ == '__main__':
    main()
