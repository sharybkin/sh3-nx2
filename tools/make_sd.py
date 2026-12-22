#!/usr/bin/env python3
"""Lays out the SD card folder: <out>/switch/sh3-nx/ with the NRO, the exe and data/.

Usage: make_sd.py <out dir> [--game <PC game folder>] [--target switch1|switch2]
Game data files already present and the same size are not copied again.
Switch 2 also installs the independent diagnostic NROs.
"""
import argparse, hashlib, json, os, shutil

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')


def sha256(path):
    digest = hashlib.sha256()
    with open(path, 'rb') as f:
        for data in iter(lambda: f.read(1024 * 1024), b''):
            digest.update(data)
    return digest.hexdigest()


def copy(src, dst, exact=False):
    if os.path.exists(dst) and os.path.getsize(dst) == os.path.getsize(src) and (not exact or sha256(src) == sha256(dst)):
        return 0
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    shutil.copyfile(src, dst)  # no copystat: MTP (DBI) refuses file times
    return 1


def copy_tree(src, dst):
    n = 0
    for dp, _, fs in os.walk(src):
        for f in fs:
            n += copy(os.path.join(dp, f), os.path.join(dst, os.path.relpath(os.path.join(dp, f), src)))
    return n


def verify_artifact(path):
    with open(os.path.join(os.path.dirname(path), 'SHA256SUMS'), encoding='utf-8') as f:
        hashes = dict(line.strip().split(maxsplit=1)[::-1] for line in f if line.strip())
    return hashes.get(os.path.basename(path)) == sha256(path)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('--game', default=os.path.join(ROOT, 'game'))
    ap.add_argument('--target', choices=('switch1', 'switch2'), default='switch1')
    a = ap.parse_args()
    dst = os.path.join(a.out, 'switch', 'sh3-nx')
    exe = os.path.join(a.game, 'sh3.exe')
    data = os.path.join(a.game, 'data')
    if not os.path.isfile(exe) or not os.path.isdir(data):
        ap.error(f'{a.game} must contain sh3.exe and data/')
    if a.target == 'switch2':
        manifest = os.path.join(ROOT, 'build', 'switch2-game', 'sh3-input.json')
        try:
            if not verify_artifact(manifest):
                ap.error('build input manifest checksum does not match; rebuild Switch 2 game')
            with open(manifest, encoding='utf-8') as f:
                identity = json.load(f)
            if os.path.getsize(exe) != identity['size'] or sha256(exe) != identity['sha256']:
                ap.error('sh3.exe differs from the executable used to generate the game; rebuild for this input')
        except (OSError, ValueError, KeyError) as e:
            ap.error(f'cannot validate AOT input manifest: {e}')
        nro = os.path.join(ROOT, 'build', 'switch2-game', 'sh3-nx2.nro')
        probes = [os.path.join(ROOT, 'build', 'switch2-probes', name + '.nro') for name in ('sh3-memory', 'sh3-gl')]
    else:
        nro = os.path.join(ROOT, 'build', 'switch', 'sh3-nx.nro')
        probes = []
    for path in [nro, *probes]:
        if not os.path.isfile(path):
            ap.error(f'missing build artifact: {path}')
        if a.target == 'switch2':
            try:
                if not verify_artifact(path):
                    ap.error(f'build checksum does not match: {path}')
            except (OSError, ValueError) as e:
                ap.error(f'cannot validate build artifact: {e}')
    n = copy(nro, os.path.join(dst, os.path.basename(nro)), exact=True)
    n += copy(exe, os.path.join(dst, 'sh3.exe'), exact=True)
    for probe in probes:
        name = os.path.basename(probe)
        n += copy(probe, os.path.join(a.out, 'switch', os.path.splitext(name)[0], name), exact=True)
    n += copy_tree(os.path.join(a.game, 'data'), os.path.join(dst, 'data'))
    os.makedirs(os.path.join(dst, 'savedata'), exist_ok=True)
    print(f'{n} files copied to {dst}')


if __name__ == '__main__':
    main()
