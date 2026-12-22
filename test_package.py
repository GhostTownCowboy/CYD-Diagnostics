from package_image import merge
import unittest

class TestImage(unittest.TestCase):
    def test_offsets(self):
        b=merge([(0x1000,b'BOOT'),(0x8000,b'PART'),(0xe000,b'OTA'),(0x10000,b'APP')])
        self.assertEqual(b[:4096],b'\xff'*4096)
        self.assertEqual(b[4096:4100],b'BOOT')
        self.assertEqual(b[32768:32772],b'PART')
        self.assertEqual(b[57344:57347],b'OTA')
        self.assertEqual(b[65536:],b'APP')
    def test_invalid(self):
        for parts in [[(1,b'')],[(0,b'123'),(2,b'4')],[(0x150000,b'x')]]:
            with self.assertRaises(ValueError):
                merge(parts)
