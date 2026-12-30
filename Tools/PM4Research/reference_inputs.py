"""Files that make the C++ tool (WoW/Tools/MakePathing) bake the development map as the recorded tiles were baked, not as 3.3.5 bakes it
today: a folder laid out like the client's archives, for the tool's -d. They serve to check the tool against the recorded files alone;
no other map has any of this.

    python -I reference_inputs.py OUTDIR [X_Y ...]         (default: every tile; needs PM4_DATA, WOW_CLIENT_ROOT, PM4_WMO_ROOT)
    MakePathing development -o PROJECT -d OUTDIR -d PM4_WMO_ROOT -d WOW_CLIENT_ROOT -a lists/wmo_versions.txt

    World\\Maps\\development\\*.adt, *.wdt   the recorded tiles' maps, their MDDF scales as they were before Cataclysm (pm4lib.source_scale)
    *.m2                                   only header and collision, where the bake had another box or mesh (models.later_box, later_mesh)
"""
import concurrent.futures
import os
import re
import struct
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
import models
import pm4lib

WORKERS = 6
HEADER = 0xF0           # of an M2, up to the collision's normals
BOX, COLLISION_BOX, COLLISION = 0xA0, 0xBC, 0xD8


def save(folder, name, data):
    path = os.path.join(folder, *name.replace('/', '\\').split('\\'))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(data)


def write_map_file(folder, file):
    """Copies a file of the map; an _obj0 with its source scales. Returns how many differ and the names of its M2s."""
    with open(os.path.join(pm4lib.DATA, file), 'rb') as f:
        data = bytearray(f.read())
    tile, scales, names = re.search(r'_(\d+)_(\d+)_obj0\.adt$', file), 0, set()
    if tile and data:
        x, y = int(tile[1]), int(tile[2])
        stored, baked = pm4lib.objects(x, y, raw=True), pm4lib.objects(x, y)
        names = {m['file'].replace('/', '\\').lower() for m in baked['mddf']}
        rows = data.find(b'FDDM') + 8
        for i, (a, b) in enumerate(zip(stored['mddf'], baked['mddf'])):
            if a['scale'] != b['scale']:
                assert struct.unpack_from('<H', data, rows + i * 36 + 32)[0] == a['scale']
                struct.pack_into('<H', data, rows + i * 36 + 32, b['scale'])
                scales += 1
    save(folder, 'World\\Maps\\%s\\%s' % (pm4lib.MAP, file), data)
    return scales, names


def write_m2(folder, name):
    """1 when the bake's M2 is not the client's."""
    path = models.find_file(name)
    if path is None or (models.later_mesh(name) is None and models.later_box(name) is None):
        return 0
    with open(path, 'rb') as f:
        header = bytearray(f.read(HEADER))
    vertices, triangles = models.m2_collision(name)
    header[BOX:BOX + 24] = np.asarray(models.m2_box(name), '<f4').tobytes()
    header[COLLISION_BOX:COLLISION_BOX + 24] = np.asarray(models.m2_box(name, True), '<f4').tobytes()
    vertices, triangles = np.asarray(vertices, '<f4').reshape(-1, 3), np.asarray(triangles, '<u2').reshape(-1, 3)
    struct.pack_into('<4I', header, COLLISION, triangles.size, HEADER, len(vertices), HEADER + triangles.nbytes)
    save(folder, re.sub(r'\.md[xl]$', '.m2', name), bytes(header) + triangles.tobytes() + vertices.tobytes())
    return 1


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    folder, tiles = sys.argv[1], set(sys.argv[2:])
    files = [f for f in os.listdir(pm4lib.DATA) if f.lower().endswith(('.adt', '.wdt'))]
    if tiles:
        files = [f for f in files if f.lower().endswith('.wdt') or re.search(r'_(\d+_\d+)(_\w+)?\.adt$', f)[1] in tiles]
    scales, m2s = 0, set()
    with concurrent.futures.ProcessPoolExecutor(WORKERS) as pool:
        for n, names in pool.map(write_map_file, [folder] * len(files), files, chunksize=8):
            scales, m2s = scales + n, m2s | names
        boxes = sum(pool.map(write_m2, [folder] * len(m2s), sorted(m2s), chunksize=16))
    print('%d files of the map, %d scales changed; %d .m2' % (len(files), scales, boxes))


if __name__ == '__main__':
    main()
