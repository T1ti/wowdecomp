"""Floors under WMO liquid (MSUR bit 0x04): which WMO triangles become them.

    set PM4_DATA=...  and  WOW_CLIENT_ROOT=<extracted client>
    python -I wmo_liquid.py

For Stormwind (its moonwell and canals) and the Undead Ziggurat on 49_28, it traces every PM4 polygon to the WMO
triangles it was made from (MSVT vertices are the placed WMO vertices) and prints, for the up-facing triangles under
their own group's liquid, how deep their deepest vertex is, split by the class of the polygon that holds them. The
rule it shows (docs/PM4.md, MSUR bit 0x04): deeper than about 1.5 yd -> bit 0x04 (and kept even when steep), else a
normal floor (walkable filter applies).

Stormwind.wmo has no MODF row in this corpus's _obj0 files; StormwindHarbor.wmo has one at the same place, and its
placement puts Stormwind.wmo's vertices exactly on the PM4 floors (13181 of 15295 polygons on 15_37).
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import collections
import math
import struct
import numpy as np
from pm4lib import *
import models

TILE = 4.1666667  # a WMO liquid tile, yards


def group_liquid(path, index):
    """A WMO group's MLIQ: corner (local x, y), vertex heights (rows x cols), tile flags, visible tiles; None without."""
    b = open('%s_%03d.wmo' % (path[:-4], index), 'rb').read()
    k = b.find(b'QILM')
    if k < 0:
        return None
    xv, yv, xt, yt = struct.unpack_from('<4I', b, k + 8)
    cx, cy, cz = struct.unpack_from('<3f', b, k + 24)
    h = np.frombuffer(b[k + 38:k + 38 + xv * yv * 8], dtype=[('d', '<u4'), ('h', '<f4')])['h'].reshape(yv, xv)
    fl = np.frombuffer(b[k + 38 + xv * yv * 8:k + 38 + xv * yv * 8 + xt * yt], np.uint8).reshape(yt, xt)
    return dict(c=(cx, cy), h=h, fl=fl, vis=(fl & 0x0F) != 0x0F)


def find_modf(tile, name):
    x, y = map(int, tile.split('_'))
    for dx in (0, -1, 1):
        for dy in (0, -1, 1):
            o = objects(x + dx, y + dy)
            for r in (o['modf'] if o else []):
                if name.upper() in r['file'].upper():
                    return r
    return None


def run(label, placement, wmo, tiles_):
    groups = models.wmo_groups(wmo)
    path = models.find_file(wmo)
    placed = [models.place(g['V'], placement) for g in groups]
    liquids = {}
    for g in groups:
        L = group_liquid(path, g['index'])
        if L is not None and L['vis'].any():
            liquids[g['index']] = L
    found = collections.defaultdict(list)
    for tile in tiles_:
        x, y = map(int, tile.split('_'))
        p = Pm4(pm4_path(x, y))
        kind = collections.defaultdict(set)  # placed vertex -> bit 0x04 of the polygons using it
        for i in range(len(p.msur)):
            for v in world(p.polygon(i)):
                kind[tuple(np.round(v, 2))].add(int(p.msur['cls'][i]) & 0x04)
        for k, g in enumerate(groups):
            L = liquids.get(g['index'])
            if L is None:
                continue
            heights = L['h'][L['h'] != 0]
            surface = float(heights.max()) if len(heights) else 0.0
            for tri in g['I'].astype(int):
                lv = g['V'][tri]
                c = lv.mean(0)
                tx = int(math.floor((c[0] - L['c'][0]) / TILE))
                ty = int(math.floor((c[1] - L['c'][1]) / TILE))
                if not (0 <= tx < L['vis'].shape[1] and 0 <= ty < L['vis'].shape[0] and L['vis'][ty, tx]):
                    continue
                n = np.cross(lv[1] - lv[0], lv[2] - lv[0])
                nz = n[2] / max(np.linalg.norm(n), 1e-9)
                if nz <= 0 or surface - lv[:, 2].max() < -0.02:  # facing down, or out of the liquid
                    continue
                cl = set()
                for w in placed[k][tri]:
                    cl |= kind.get(tuple(np.round(w, 2)), set())
                if len(cl) == 1:  # all its vertices on polygons of one kind
                    found['bit 0x04' if 0x04 in cl else 'normal'].append((surface - lv[:, 2].min(), nz))
    print(label)
    for k, v in sorted(found.items()):
        a = np.array(v)
        print('  %-8s %5d triangles: deepest vertex %.2f to %.2f yd under the surface; %d steeper than normal z 0.6'
              % (k, len(a), a[:, 0].min(), a[:, 0].max(), int((a[:, 1] < 0.6).sum())))


if __name__ == '__main__':
    harbor = find_modf('16_37', 'STORMWINDHARBOR.WMO')
    run('Stormwind (moonwell group 224, canal groups 281-284)', harbor, r'World\wmo\Azeroth\Buildings\Stormwind\Stormwind.wmo',
        ['14_37', '15_36', '15_37', '16_37'])
    ziggurat = find_modf('49_28', 'UNDEADZIGGURAT.WMO')
    run('Undead Ziggurat on 49_28 (slime, group 1)', ziggurat, ziggurat['file'], ['49_28'])
