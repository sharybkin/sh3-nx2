import json
from pathlib import Path
import tempfile
import unittest
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import regen_manifest as provenance


class ProvenanceTest(unittest.TestCase):
    def test_rejects_changed_input_and_intermediates(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            exe = root / 'sh3.exe'
            exe.write_bytes(b'original')
            cached = root / 'sh3.xbe'
            cached.write_bytes(b'cached')
            manifest = root / 'cache.json'
            expected = provenance.identity(exe)
            provenance.write_manifest(manifest, expected, 'intermediates', root, [cached])
            provenance.verify_manifest(manifest, expected, 'intermediates', root, [cached])
            cached.write_bytes(b'stale')
            with self.assertRaises(ValueError):
                provenance.verify_manifest(manifest, expected, 'intermediates', root, [cached])
            cached.write_bytes(b'cached')
            exe.write_bytes(b'modified')
            with self.assertRaises(ValueError):
                provenance.verify_manifest(manifest, provenance.identity(exe), 'intermediates', root, [cached])

    def test_rejects_added_intermediate_and_missing_manifest(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            exe = root / 'sh3.exe'
            exe.write_bytes(b'input')
            first = root / 'x'
            first.write_bytes(b'one')
            second = root / 'y'
            second.write_bytes(b'two')
            manifest = root / 'cache.json'
            expected = provenance.identity(exe)
            with self.assertRaises(FileNotFoundError):
                provenance.verify_manifest(manifest, expected, 'intermediates', root, [first])
            provenance.write_manifest(manifest, expected, 'intermediates', root, [first])
            with self.assertRaises(ValueError):
                provenance.verify_manifest(manifest, expected, 'intermediates', root, [first, second])


if __name__ == '__main__':
    unittest.main()
