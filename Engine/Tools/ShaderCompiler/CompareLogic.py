#!/usr/bin/env python
"""Checks that rebuilt shaders compute what the client's do, even where the instructions differ.

    python CompareLogic.py <blsutil> <client's Shaders> <built Shaders> [-v]

Runs both versions of every permutation that is not byte identical on the same random inputs, constants and textures,
in an interpreter of the disassembly, and compares what they output. Needs numpy."""
import os
import re
import subprocess
import sys
import zlib
from concurrent.futures import ProcessPoolExecutor

try:
    import numpy as np
except ImportError:
    sys.exit('CompareLogic.py needs numpy: python -m pip install numpy')

LANES = 4096           # inputs per permutation
TOLERANCE = 1e-5
C = 'xyzw'


def dump(blsutil, path):
    text = subprocess.run([blsutil, 'dump', path], capture_output=True, text=True).stdout
    permutations = []
    for part in re.split(r'(?m)^permute \d+:', text)[1:]:
        lines = [re.sub(r'//.*', '', l).strip() for l in part.splitlines()[1:]]
        permutations.append([l for l in lines if l and not re.match(r'[vp]s_\d', l)])
    return permutations


def rng(seed, key):
    return np.random.default_rng(zlib.crc32(f'{seed} {key}'.encode()))


# Every lane has its own scale, so that some are close and some far away, inside and outside of the shadow maps.
SCALES = np.array([0.2, 0.7, 1.05, 3.0, 14.0])
# Where the shaders change what they do: a shadow map's fades and border, and the distance from which it has less taps.
LIMITS = np.array([0.7, 0.9, 0.985, 0.99, 1.0, 10.0])


def random_input(seed, semantic):
    r = rng(seed, semantic)
    if 'blendindices' in semantic:
        return r.integers(0, 8, (LANES, 4)).astype(float)
    if 'color' in semantic or semantic in ('v0', 'v1'):
        return r.uniform(0, 1, (LANES, 4))
    value = r.uniform(-1, 1, (LANES, 4)) * r.choice(SCALES, (LANES, 1))
    # w is often the x or y of something else.
    value[:, 3] = r.uniform(-1, 1, LANES) * r.choice(SCALES, LANES)
    # In half of the lanes some components are near a limit.
    near = (r.random((LANES, 4)) < 0.4) & (r.random((LANES, 1)) < 0.5)
    limits = (r.choice(LIMITS, (LANES, 4)) + r.uniform(-0.02, 0.02, (LANES, 4))) * r.choice([-1, 1, 1], (LANES, 4))
    return np.where(near, limits, value)


def random_constants(seed):
    r = rng(seed, 'constants')
    value = r.uniform(-1, 1, (LANES, 256, 4))
    value[r.random(value.shape) < 0.15] = 0
    # Positive half the time: exponents and distances are.
    return np.where(r.random((LANES, 256, 1)) < 0.5, np.abs(value), value)


def sample(sampler, uv, cube):
    k = int(sampler[1:]) + 1
    if cube:
        uv = uv / np.maximum(np.abs(uv[:, :3]).max(1), 1e-30)[:, None]
    s = uv[:, 0] * (1.3 + k) + uv[:, 1] * (2.1 - 0.3 * k) + uv[:, 2] * 0.7
    return np.stack([0.5 + 0.5 * np.sin(s * (i + 1) + i + k) for i in range(4)], 1)


class Shader:
    def __init__(self, code, seed, constants):
        self.r = {}
        self.inputs = {}
        self.outputs = {}
        self.cubes = set()
        self.ints = {}
        self.constants = constants
        self.killed = np.zeros(LANES, bool)
        self.mask = np.ones(LANES, bool)
        self.seed = seed
        self.branches = []
        self.run(code)

    def source(self, a):
        negative = a.startswith('-')
        a = a.lstrip('-')
        absolute = '_abs' in a
        a = a.replace('_abs', '')
        m = re.match(r'c(\d*)\[(.*?)\](?:\.(\w+))?$', a)
        if m:
            index = np.full(LANES, int(m[1] or 0))
            for term in re.split(r'\s*\+\s*', m[2]):
                index = index + (int(term) if term.isdigit() else self.loop if term == 'aL' else self.r['a0'][:, C.index(term[3])].astype(int))
            value = self.constants[np.arange(LANES), np.clip(index, 0, 255)]
            swizzle = m[3]
        else:
            name, _, swizzle = a.partition('.')
            if name[0] == 'c' and name not in self.r:
                value = self.constants[:, int(name[1:])]
            elif name[0] in 'vt' and name not in self.r:
                value = np.zeros((LANES, 4))
                for semantic, mask in self.inputs.get(name, [(name, C)]):
                    data = random_input(self.seed, semantic)
                    for c in mask:
                        value[:, C.index(c)] = data[:, C.index(c)]
                self.r[name] = value
            else:
                value = self.r[name]
        swizzle = swizzle or C
        swizzle += swizzle[-1] * (4 - len(swizzle))
        value = value[:, [C.index(c) for c in swizzle]]
        if absolute:
            value = np.abs(value)
        return -value if negative else value

    def write(self, target, value, saturate):
        name, _, mask = target.partition('.')
        if saturate:
            value = np.clip(value, 0, 1)
        if value.ndim == 1:
            value = np.repeat(value[:, None], 4, 1)
        old = self.r.get(name)
        new = np.zeros((LANES, 4)) if old is None else old.copy()
        for c in mask or C:
            k = C.index(c)
            new[:, k] = np.where(self.mask, value[:, k], new[:, k])
        self.r[name] = new

    def run(self, code):
        stack = []
        loops = []
        pc = 0
        while pc < len(code):
            op, _, rest = code[pc].partition(' ')
            pc += 1
            args = [a.strip() for a in re.split(r',(?![^\[]*\])', rest)] if rest else []
            if op.startswith('dcl'):
                name, _, mask = args[0].partition('.')
                if name[0] == 's':
                    if 'cube' in op:
                        self.cubes.add(name)
                else:
                    kind = {'v': self.inputs, 't': self.inputs, 'o': self.outputs}[name[0]]
                    semantic = {'dcl_texcoord': 'dcl_texcoord0', 'dcl_color': 'dcl_color0'}.get(op, op) if op != 'dcl' else name
                    kind.setdefault(name, []).append((semantic, mask or C))
                continue
            if op == 'def':
                self.r[args[0]] = np.tile([float(x) for x in args[1:]], (LANES, 1))
                continue
            if op == 'defi':
                self.ints[args[0]] = [int(x) for x in args[1:]]
                continue
            if op.startswith('if_'):
                a, b = self.source(args[0])[:, 0], self.source(args[1])[:, 0]
                test = {'lt': a < b, 'gt': a > b, 'le': a <= b, 'ge': a >= b, 'eq': a == b, 'ne': a != b}[op[3:]]
                self.branches.append(((self.mask & test).any(), (self.mask & ~test).any()))
                stack.append((self.mask, test))
                self.mask = self.mask & test
                continue
            if op == 'else':
                self.mask = stack[-1][0] & ~stack[-1][1]
                continue
            if op == 'endif':
                self.mask = stack.pop()[0]
                continue
            if op == 'loop':
                count, start, step, _ = self.ints[args[1]]
                self.loop = start
                loops.append([pc, count - 1, step])
                continue
            if op == 'endloop':
                if loops[-1][1]:
                    loops[-1][1] -= 1
                    self.loop += loops[-1][2]
                    pc = loops[-1][0]
                else:
                    loops.pop()
                continue
            if op == 'texkill':
                name, _, mask = args[0].partition('.')
                self.killed |= self.mask & (self.r[name][:, [C.index(c) for c in mask or C]] < 0).any(1)
                continue
            saturate = '_sat' in op
            op = op.replace('_sat', '').replace('_pp', '')
            if op in ('texld', 'texldl'):
                self.write(args[0], sample(args[2], self.source(args[1]), args[2] in self.cubes), saturate)
                continue
            s = [self.source(a) for a in args[1:]]
            x = s[0]
            dot = lambda n: (s[0][:, :n] * s[1][:, :n]).sum(1)
            sincos = lambda: np.stack([np.cos(x[:, 0]), np.sin(x[:, 0]), x[:, 0] * 0, x[:, 0] * 0], 1)
            value = {
                'mov': lambda: x, 'mova': lambda: np.round(x), 'abs': lambda: np.abs(x), 'frc': lambda: x - np.floor(x),
                'add': lambda: x + s[1], 'mul': lambda: x * s[1], 'mad': lambda: x * s[1] + s[2],
                'max': lambda: np.maximum(x, s[1]), 'min': lambda: np.minimum(x, s[1]),
                'dp3': lambda: dot(3), 'dp4': lambda: dot(4), 'dp2add': lambda: dot(2) + s[2][:, 0],
                'rcp': lambda: np.where(x[:, 0] == 0, 1e38, 1 / x[:, 0]),
                'rsq': lambda: np.where(x[:, 0] == 0, 1e38, 1 / np.sqrt(np.abs(x[:, 0]))),
                'exp': lambda: 2 ** np.minimum(x[:, 0], 127), 'log': lambda: np.log2(np.abs(x[:, 0])),
                'pow': lambda: np.abs(x[:, 0]) ** s[1][:, 0],
                'nrm': lambda: x * np.where((x[:, :3] == 0).all(1), 1e38, 1 / np.sqrt((x[:, :3] ** 2).sum(1)))[:, None],
                'crs': lambda: np.concatenate([np.cross(x[:, :3], s[1][:, :3]), x[:, :1] * 0], 1),
                'cmp': lambda: np.where(x >= 0, s[1], s[2]), 'lrp': lambda: x * (s[1] - s[2]) + s[2],
                'slt': lambda: (x < s[1]).astype(float), 'sge': lambda: (x >= s[1]).astype(float), 'sincos': sincos,
            }[op]()
            self.write(args[0], value, saturate)

    def results(self):
        """name and component -> values"""
        out = {}
        for name, value in self.r.items():
            if name[0] == 'o':
                for semantic, mask in self.outputs.get(name, [(name, C)]):
                    for c in mask:
                        out[semantic, c] = value[:, C.index(c)]
        return out


def compare_file(job):
    np.seterr(all='ignore')
    blsutil, original, built = job
    seed = os.path.basename(original)
    a, b = dump(blsutil, original), dump(blsutil, built)
    same, different, sizes = 0, [], [0, 0]
    constants = random_constants(seed)
    if len(a) != len(b):
        return original, 0, [f'{len(b)} permutations instead of {len(a)}'], sizes, []
    missed = []
    for i, (x, y) in enumerate(zip(a, b)):
        sizes[0] += sum(1 for l in x if not l.startswith(('def', 'dcl')))
        sizes[1] += sum(1 for l in y if not l.startswith(('def', 'dcl')))
        if x == y:
            same += 1
            continue
        x, y = Shader(x, seed, constants), Shader(y, seed, constants)
        missed += [i for t, f in x.branches if not (t and f)]
        r, q = x.results(), y.results()
        bad = (x.killed != y.killed).sum()
        alive = ~x.killed & ~y.killed
        problems = [f'texkill differs in {bad} inputs'] if bad else []
        for key, u in r.items():
            if key not in q:
                problems.append(f'{key[0]}.{key[1]} is not written')
                continue
            v = q[key]
            wrong = alive & ~(np.isclose(u, v, rtol=TOLERANCE, atol=TOLERANCE, equal_nan=True))
            if wrong.any():
                k = int(np.argmax(wrong))
                problems.append(f'{key[0]}.{key[1]} differs in {wrong.sum()} of {alive.sum()} inputs, e.g. {u[k]:.6g} and {v[k]:.6g}')
        if problems:
            different.append(f'permute {i}: ' + '; '.join(problems[:3]))
    return original, same, different, sizes, sorted(set(missed))


def main():
    arguments = [a for a in sys.argv[1:] if a != '-v']
    if len(arguments) != 3:
        sys.exit(__doc__)
    blsutil, original, built = arguments
    jobs = []
    for d in ('Vertex/vs_3_0', 'Pixel/ps_3_0', 'Vertex/vs_2_0', 'Pixel/ps_2_0'):
        for f in sorted(os.listdir(os.path.join(built, d))) if os.path.isdir(os.path.join(built, d)) else []:
            jobs.append((os.path.abspath(blsutil), os.path.join(original, d, f), os.path.join(built, d, f)))
    failed = identical = 0
    with ProcessPoolExecutor(max(1, (os.cpu_count() or 2) // 2)) as pool:
        for path, same, different, sizes, missed in pool.map(compare_file, jobs):
            identical += same
            failed += len(different)
            name = '/'.join(path.replace('\\', '/').split('/')[-2:])
            if '-v' in sys.argv:
                print(f'{name}: {sizes[0]} -> {sizes[1]} instructions, {same} identical' + (f', untested branches in {missed}' if missed else ''))
            for d in different[:4]:
                print(f'{name} {d}')
    print(f'{len(jobs)} shaders, {identical} permutations with the same instructions, {failed} with other results')
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
