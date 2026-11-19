#!/usr/bin/env python3
"""Move the loader and the base to another firmware version, from a map of addresses, in a tree of its own.

  python -I tools/os_retarget.py --map profiles/op1f-1.7.3-map.json --target <your 1.7.3 os.ldr> --version 1.7.3+0

It changes the tree it lies in, in place: tools/os_build.py runs it in a copy of the repository made for one version
(build/os-<version>/), never in the checkout. The map (profiles/op1f-<version>-map.json, its "map": {"0x<old>":
"0x<new>"}) is what os_port.py and a person settled (docs/methods.md, "Moving the work to another firmware version").
This tool:

  - writes every mapped address anew in module/, linker/, tools/pack_build.py (the room), the recipes' marks and the
    profile, including an address an assembly source loads as two halves;
  - keeps of the profile's places and tables only the groups named, gives each place its sum from the target file, and
    checks each trampoline's count of bytes against the target's instructions;
  - gives the profile the target's SHA-256, size, count of records and version, and the loader its OS_ID.

An address of the sources that the map does not name is listed at the end and left as it is: the parts that use it
do not move with this run. It prints sums and counts, never the firmware's bytes.
"""
import argparse, hashlib, json, os, re, struct, sys, zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
from os_port import ADDRESS, Image          # noqa: E402
ADDRESS = re.compile(ADDRESS.pattern, re.IGNORECASE)   # also an address written in capitals (os_port's pattern is small letters)
from place_sum import instruction_bytes, by_distance   # noqa: E402

PROFILE = os.path.join(ROOT, 'profiles', 'op1f-1.7.0.json')


def rewrite_text(text, amap, missed, name):
    def sub(m):
        raw = m.group(1); old = int(raw, 16)
        if old not in amap:
            missed.setdefault(old, set()).add(name); return m.group(0)
        new = amap[old]
        digits = ('%0' + str(len(raw)) + 'x') % new
        if raw.isupper(): digits = digits.upper()
        return m.group(0).replace(raw, digits)
    return ADDRESS.sub(sub, text)


def rewrite_halves(text, amap):
    """Assembly loads an address as two halves (`R0.H = 0x8c0b;` then `R0.L = 0x23a4;`): no whole address in the text,
    so rewrite_text does not see it. Pair each .H with the same register's .L within three lines."""
    lines = text.split('\n')
    for i, line in enumerate(lines):
        h = re.search(r'\b(\w+)\.H\s*=\s*0x([0-9a-fA-F]{1,4})\b', line)
        if not h: continue
        for j in range(i + 1, min(i + 4, len(lines))):
            l = re.search(r'\b' + re.escape(h.group(1)) + r'\.L\s*=\s*0x([0-9a-fA-F]{1,4})\b', lines[j])
            if not l: continue
            old = int(h.group(2), 16) << 16 | int(l.group(1), 16)
            if old in amap:
                new = amap[old]
                lines[i] = line[:h.start(2)] + '%04x' % (new >> 16) + line[h.end(2):]
                lines[j] = lines[j][:l.start(1)] + '%04x' % (new & 0xffff) + lines[j][l.end(1):]
            break
    return '\n'.join(lines)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--map', required=True, action='append', help='repeatable: the maps are joined (the base map, then a pack map)')
    ap.add_argument('--target', required=True)
    ap.add_argument('--version', required=True)
    ap.add_argument('--groups', default='loader,image,base')
    a = ap.parse_args()
    amap = {}
    for path in a.map:
        doc = json.load(open(path))
        part = {int(k, 16): int(v, 16) for k, v in (doc['map'] if 'map' in doc else doc).items()}
        clash = [k for k in part if k in amap and amap[k] != part[k]]
        if clash: raise SystemExit('the maps disagree on %s' % ', '.join('%#x' % k for k in clash))
        amap.update(part)
    groups = set(a.groups.split(','))
    tgt = Image(a.target)
    data = tgt.data
    sha = hashlib.sha256(data).hexdigest()

    def read(addr, n):
        o = tgt.offset(addr, n)
        if o is None: raise SystemExit('the target stores no bytes at %#x' % addr)
        return data[o:o + n]

    missed = {}
    # 1. sources and linker scripts
    for d in ('module', 'linker'):
        for f in sorted(os.listdir(os.path.join(ROOT, d))):
            p = os.path.join(ROOT, d, f)
            if not f.endswith(('.s', '.cpp', '.h', '.ld')): continue
            t = open(p).read(); n = rewrite_text(t, amap, missed, f)
            if f.endswith('.s'): n = rewrite_halves(n, amap)
            if f == 'build_m4_loader.cpp':
                n = re.sub(r'(static const u32 OS_ID = )0x[0-9a-f]+u;', r'\g<1>0x%08xu;' % struct.unpack('<I', bytes.fromhex(sha)[:4])[0], n)
            if n != t: open(p, 'w').write(n)

    for f in sorted(os.listdir(os.path.join(ROOT, 'packs'))):   # a recipe's marks name places of its table
        p = os.path.join(ROOT, 'packs', f)
        if not f.endswith('.json'): continue
        t = open(p).read()
        n = re.sub(r'("site":\s*")(0x[0-9a-fA-F]+)"', lambda m: m.group(1) + ('0x%08x' % amap[int(m.group(2), 16)] if int(m.group(2), 16) in amap else m.group(2)) + '"', t)
        if n != t: open(p, 'w').write(n)

    p = os.path.join(ROOT, 'tools', 'pack_build.py')          # the room a pack is linked for
    t = open(p).read(); n = rewrite_text(t, amap, {}, 'pack_build.py')
    if n != t: open(p, 'w').write(n)

    # 2. the profile
    prof = json.load(open(PROFILE))
    mv = lambda s: '0x%08x' % amap[int(s, 16)]
    prof['patches'] = [p for p in prof['patches'] if p['group'] in groups]
    for p in prof['patches']:
        p['address'] = mv(p['address'])
        p['sum'] = '0x%08x' % zlib.crc32(read(int(p['address'], 16), p['length']))
    tabs = []
    for t in prof['tables']:
        if t['part'] not in groups: continue
        for e in t['entries']:
            e['address'] = mv(e['address'])
            if e['form'] in ('call', 'jump') and e.get('room'):
                at = int(e['address'], 16); end = 0
                while end < 8:
                    first = struct.unpack('<H', read(at + end, 2))[0]
                    if by_distance(first): raise SystemExit('%s: an instruction by distance under the change' % e['address'])
                    end += instruction_bytes(first)
                if end != e.get('copies', 8):
                    print('copies of %s: %s -> %d' % (e['address'], e.get('copies'), end))
                e['copies'] = end
                if end > 8: e['sum'] = '0x%08x' % zlib.crc32(read(at, end))
                else: e.pop('sum', None)
        tabs.append(t)
    prof['tables'] = tabs
    for im in prof['image']: im['address'] = mv(im['address'])
    for k in ('module_base', 'heap_fill_base'): prof[k] = mv(prof[k])
    prof.update(stock_sha256=sha, stock_bytes=len(data), stock_records=len(tgt.records), firmware_version=a.version,
                id='op1f-' + a.version.split('+')[0])
    text = json.dumps(prof, indent=1, ensure_ascii=False) + '\n'
    open(PROFILE, 'w').write(rewrite_text(text, amap, {}, 'profile'))

    print('target %s, %d places, %d tables' % (sha[:8], len(prof['patches']), len(tabs)))
    if missed:
        print('%d addresses of the sources are not in the map (left as they are):' % len(missed))
        for k in sorted(missed): print('  %#010x  %s' % (k, ', '.join(sorted(missed[k]))))


if __name__ == '__main__':
    main()
