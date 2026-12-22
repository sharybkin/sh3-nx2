"""Record and verify the input and outputs of each successful regeneration stage."""
import hashlib
import json
from pathlib import Path
import sys


def digest(path):
    with path.open('rb') as stream:
        h = hashlib.sha256()
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(chunk)
    return h.hexdigest()


def identity(exe):
    return {'sha256': digest(exe), 'size': exe.stat().st_size}


def file_hashes(directory, files):
    return {path.relative_to(directory).as_posix(): digest(path) for path in sorted(files)}


def write_manifest(manifest, expected, key, directory, files):
    content = {**expected, key: file_hashes(directory, files)}
    temporary = manifest.with_suffix('.tmp')
    temporary.write_text(json.dumps(content, indent=2) + '\n', encoding='utf-8')
    temporary.replace(manifest)


def verify_manifest(manifest, expected, key, directory, files):
    saved = json.loads(manifest.read_text(encoding='utf-8'))
    if saved != {**expected, key: file_hashes(directory, files)}:
        raise ValueError(f'{manifest}: regeneration provenance differs; run full regen.sh')


def main():
    operation, root_arg = sys.argv[1:3]
    root = Path(root_arg)
    exe = root / 'game/sh3.exe'
    current = identity(exe)
    if operation == 'identity':
        print(json.dumps(current))
        return
    expected = json.loads(sys.argv[3])
    if current != expected:
        raise ValueError('sh3.exe changed during regeneration')
    build = root / 'build'
    if operation == 'generated':
        directory = root / 'src/recomp/gen'
        files = [*directory.glob('*.c'), *directory.glob('*.h')]
        if not files:
            raise ValueError('missing generated sources')
        write_manifest(directory / 'sh3-input.json', expected, 'generated', directory, files)
    else:
        files = [build / name for name in ('sh3_ws.exe', 'sh3.xbe', 'imports.json', 'sh3_analysis.json', 'seeds.json')]
        for subdir in ('disasm', 'func_id', 'abi'):
            files.extend(path for path in (build / subdir).rglob('*') if path.is_file())
        manifest = build / 'sh3-intermediates.json'
        if operation == 'verify':
            verify_manifest(manifest, expected, 'intermediates', build, files)
        elif operation == 'cache':
            write_manifest(manifest, expected, 'intermediates', build, files)
        else:
            raise ValueError(f'unknown operation {operation}')


if __name__ == '__main__':
    main()
