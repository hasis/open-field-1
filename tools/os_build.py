#!/usr/bin/env python3
"""Build the loader and the base for another firmware version, from the sources as they are and a map of addresses.

  python -I tools/os_build.py --os 1.7.3 --target <your own 1.7.3 os.ldr> [--check]

The sources name addresses of OS 1.7.0. For another version, this tool:

  1. copies the repository's tools, sources, linker scripts, recipes, profiles and builder into build/os-<os>/;
  2. rewrites the addresses there from profiles/op1f-<os>-map.json (tools/os_retarget.py), and gives that copy's
     profile the target's places, sums and trampolines;
  3. builds the loader and base.pack there, with the same tools the 1.7.0 build uses;
  4. holds every place and table entry against your file (tools/place_sum.py --profile);
  5. writes back into the checkout: profiles/op1f-<os>.json (the target's profile, made, not written by hand),
     builder/loader-<os>-v<N>.bin and its manifest (written by builder/write-manifest.mjs, beside the 1.7.0 ones,
     never the one the page offers by itself), and builder/base-<os>.pack.

With --check it writes nothing back and answers 0 when what it built is what the checkout holds.

With --packs '8 tracks,fx train,lfo,sidechain' it also moves those feature packs, from the pack maps
profiles/op1f-<os>-*-map.json beside the base map (each names its packs under "groups"; all of them are joined, since a
later map reuses the entries of an earlier one): their tables are made from the target's profile and the packs built
with the base's tools. The profile is then written back as profiles/op1f-<os>-features.json (the one without the packs
stays as it is), and the packs go to --packs-out, a folder outside the checkout: none is written into builder/. A pack
no map names does not move. Nothing of the
firmware goes into the checkout: the profile holds addresses and sums, the map addresses only. Standard library only.
"""
import argparse, filecmp, glob, hashlib, json, os, shutil, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
COPY = ('tools', 'module', 'linker', 'packs', 'profiles', 'builder', 'build.json', 'pictures')
LOADER_SOURCES = ['module/build_j_boot.s', 'module/build_j_base.s', 'module/build_m4_loader.cpp', 'module/build_k6_base_disk.s',
                  'module/build_m1_loader_disk.cpp', 'module/build_l1_base_table.s', 'module/build_j5b_base.s',
                  'module/build_l1_base_text_table.s']
TABLES = ['module/build_l1_base_table.s', 'module/build_l1_base_text_table.s', 'module/build_m2_base_table.s']


def run(cmd, cwd):
    print('  ' + ' '.join(cmd))
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)
    if r.returncode:
        sys.stdout.write(r.stdout[-4000:]); sys.stderr.write(r.stderr[-4000:])
        raise SystemExit('os_build: a step failed: ' + cmd[1] if len(cmd) > 1 else cmd[0])
    return r.stdout


def main():
    ap = argparse.ArgumentParser(description='Build the loader and the base for another firmware version.')
    ap.add_argument('--os', required=True, help='the version, as the map names it: 1.7.3')
    ap.add_argument('--target', required=True, help='your own os.ldr of that version')
    ap.add_argument('--loader-version', default='v3', help="the loader's version name (default v3, as the 1.7.0 one)")
    ap.add_argument('--check', action='store_true', help='write nothing back; answer 0 when the checkout holds the same')
    ap.add_argument('--packs', default='', help="feature packs to move too, by name, comma-separated: '8 tracks,fx train'")
    ap.add_argument('--packs-out', help='with --packs: a folder outside the checkout for the built packs')
    a = ap.parse_args()
    mpath = os.path.join(ROOT, 'profiles', 'op1f-%s-map.json' % a.os)
    doc = json.load(open(mpath))
    data = open(a.target, 'rb').read()
    sha = hashlib.sha256(data).hexdigest()
    if sha != doc['to']['stock_sha256']:
        raise SystemExit('os_build: %s is not the OS %s file the map is for (sha256 %s..., wanted %s...)' % (a.target, a.os, sha[:8], doc['to']['stock_sha256'][:8]))

    work = os.path.join(ROOT, 'build', 'os-' + a.os)
    shutil.rmtree(work, ignore_errors=True); os.makedirs(work)
    for name in COPY:
        src = os.path.join(ROOT, name)
        if os.path.isdir(src): shutil.copytree(src, os.path.join(work, name), ignore=shutil.ignore_patterns('__pycache__', '*.bin', '*.pack'))
        else: shutil.copy2(src, os.path.join(work, name))
    for link in ('open-xy',):                                   # the toolchain and formats.py, as the build expects them
        if os.path.exists(os.path.join(ROOT, link)): os.symlink(os.path.realpath(os.path.join(ROOT, link)), os.path.join(work, link))

    py = [sys.executable, '-I']
    print('os_build: OS %s in %s' % (a.os, os.path.relpath(work, ROOT)))
    packs = [p for p in a.packs.split(',') if p]
    maps, groups, tables = ['--map', mpath], 'loader,image,base', list(TABLES)
    if packs:
        held = set()
        for fpath in sorted(glob.glob(os.path.join(ROOT, 'profiles', 'op1f-%s-*-map.json' % a.os))):
            fdoc = json.load(open(fpath))
            if fdoc['to']['stock_sha256'] != sha: raise SystemExit('os_build: %s is for another file' % os.path.relpath(fpath, ROOT))
            maps += ['--map', fpath]; held.update(fdoc['groups'])
        for p in packs:
            if p not in held: raise SystemExit("os_build: no map holds the pack '%s'" % p)
            tables += [s for s in json.load(open(os.path.join(ROOT, 'packs', p + '.json')))['sources'] if s.startswith('module/build_l3_') and s.endswith('_table.s')]
        groups += ',' + ','.join(packs)
    out_lines = run(py + ['tools/os_retarget.py'] + maps + ['--groups', groups, '--target', a.target, '--version', doc['to']['firmware_version']], work).splitlines()
    print('\n'.join(l for l in out_lines if l.startswith(('target', 'copies'))))
    prof = 'profiles/op1f-1.7.0.json'                           # the copy's profile: rewritten for the target, under the name its tools know
    for t in tables: run(py + ['tools/table_build.py', '--profile', prof, '--table', t], work)
    os.makedirs(os.path.join(work, 'build'), exist_ok=True)
    run(py + ['tools/module_build.py', '--name', 'build_m4_loader', '--out', 'build', '--linker', 'linker/op1f-1.7.0-base.ld', '--include', 'module'] + LOADER_SOURCES, work)
    out = os.path.join(work, 'out'); os.makedirs(out)
    run(py + ['tools/pack_build.py', 'build3', '--recipe', 'packs/base.json', '--profile', prof, '--out-dir', 'out'], work)
    if packs:
        recipes = sum((['--recipe', 'packs/%s.json' % p] for p in packs), [])
        print('\n'.join(run(py + ['tools/pack_build.py', 'build3'] + recipes + ['--profile', prof, '--out-dir', 'out/packs'], work).strip().splitlines()))
    print(run(py + ['tools/place_sum.py', '--stock', a.target, '--profile', prof], work).strip().splitlines()[-1])
    blob = 'loader-%s-%s.bin' % (a.os, a.loader_version)
    shutil.copy2(os.path.join(work, 'build', 'build_m4_loader.bin'), os.path.join(out, blob))
    run(['node', 'builder/write-manifest.mjs', '--loader', 'out/' + blob, '--elf', 'build/build_m4_loader.elf', '--version', a.loader_version,
         '--stock', a.target, '--status', 'ran on a unit (2026-11-19)'], work)

    if packs and a.packs_out and not a.check:
        os.makedirs(a.packs_out, exist_ok=True)
        for p in packs:
            shutil.copy2(os.path.join(work, 'out', 'packs', p + '.pack'), os.path.join(a.packs_out, p + '.pack'))
            print('packed     ' + os.path.join(a.packs_out, p + '.pack'))
    made = {os.path.join('profiles', 'op1f-%s%s.json' % (a.os, '-features' if packs else '')): os.path.join(work, prof),
            os.path.join('builder', blob): os.path.join(work, 'builder', blob),
            os.path.join('builder', 'loader-%s-%s.json' % (a.os, a.loader_version)): os.path.join(work, 'builder', 'loader-%s-%s.json' % (a.os, a.loader_version)),
            os.path.join('builder', 'base-%s.pack' % a.os): os.path.join(out, 'base.pack')}
    differ = 0
    for dst, src in made.items():
        full = os.path.join(ROOT, dst)
        same = os.path.exists(full) and filecmp.cmp(full, src, shallow=False)
        if a.check:
            print('%-10s %s' % ('the same' if same else 'DIFFERS', dst)); differ += not same
        elif not same:
            shutil.copy2(src, full); print('written    ' + dst)
        else:
            print('the same   ' + dst)
    return 1 if differ else 0


if __name__ == '__main__':
    sys.exit(main())
