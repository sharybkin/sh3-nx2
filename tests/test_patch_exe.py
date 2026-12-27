from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import patch_exe


class DisplaySettingsPatchTest(unittest.TestCase):
    def test_skip_startup_truncation_and_keep_initialization_tail(self):
        at, old, new, _ = next(p for p in patch_exe.PATCHES if p[0] == 0x5F0A3E)
        self.assertEqual(old, bytes.fromhex('6818886900'))
        self.assertEqual(len(new), len(old))
        self.assertEqual(new[0], 0xE9)
        self.assertEqual(at + len(new) + struct.unpack('<i', new[1:])[0], 0x5F0A68)


if __name__ == '__main__':
    unittest.main()
