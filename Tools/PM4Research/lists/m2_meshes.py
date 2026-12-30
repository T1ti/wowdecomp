"""Writes m2_meshes.txt: the collision meshes that a later client has for M2s that 3.3.5 has off their place (docs/PM4.md, "later-meshes").

A model whose origin moved in the 3.3.5 client and moved back later stood wrong wherever a map had placed it. The navmeshes were made after the
repair, with the mesh the 7.3.5 client has. Taken for a model whose collision mesh is more than MOVED yd off the one of the 2.4 client in 3.3.5
(WOW_CLIENT_ROOT) and at most BACK yd in 7.3.5, by the corners of the boxes around the meshes.
Reads the models that the development map's _obj0 files name, and no PM4 file. A line: model, header box, box of the mesh, vertices, triangles.
python -I m2_meshes.py <extracted 2.4 client> <extracted 7.3.5 client>"""
import os
import re
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import models
import pm4lib

MOVED = 1.0
BACK = 0.1


def mesh(path):
    """(header box and box of the collision mesh as 12 floats, vertices, triangles) of an M2 file, None without a mesh."""
    if not path:
        return None
    with open(path, 'rb') as f:
        b = f.read()
    if b[:4] != b'MD20':
        return None
    at = 0xD8 if struct.unpack_from('<I', b, 4)[0] >= 264 else 0xEC      # before 3.0 the header is 20 bytes longer
    nt, ot, nv, ov = struct.unpack_from('<4I', b, at)
    if not nv:
        return None
    boxes = struct.unpack_from('<6f', b, at - 0x38) + struct.unpack_from('<6f', b, at - 0x1C)
    return boxes, np.frombuffer(b, '<f4', nv * 3, ov).reshape(-1, 3), np.frombuffer(b, '<u2', nt, ot)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    names = set()
    for f in os.listdir(pm4lib.DATA):
        m = re.match(r'%s_(\d+)_(\d+)_obj0\.adt$' % pm4lib.MAP, f)
        names |= {q['file'].replace('/', '\\').lower() for q in (pm4lib.objects(int(m[1]), int(m[2]), raw=True)['mddf'] if m else ())}
    out = []
    apart = lambda a, b: max(np.abs(a.min(0) - b.min(0)).max(), np.abs(a.max(0) - b.max(0)).max())
    for name in sorted(names):
        now, before, later = mesh(models.find_file(name)), mesh(models.find_file(name, sys.argv[1])), mesh(models.find_file(name, sys.argv[2]))
        if now and before and later and apart(now[1], before[1]) > MOVED and apart(later[1], before[1]) <= BACK:
            boxes, vertices, triangles = later
            out.append('\t'.join([name, *(' '.join('%.9g' % v for v in q) for q in (boxes[:6], boxes[6:], vertices.ravel())), ' '.join(map(str, triangles))]))
    with open(os.path.join(HERE, 'm2_meshes.txt'), 'w', newline='\n') as f:
        f.write('\n'.join(out) + '\n')
    print(len(out), 'of', len(names), 'models:', *(q.split('\t')[0] for q in out))


if __name__ == '__main__':
    main()
