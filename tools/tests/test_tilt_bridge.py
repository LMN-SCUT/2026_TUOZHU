"""Unit tests for JDY Bluetooth PC relay framing and USB ASCII output."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/pc_controller"))
from tilt_bridge import DATA, RESET, TiltStreamParser, base_line, crc16, encode


def telemetry(seq, current=123, peak=187, valid=1, token=0):
    import struct
    body = struct.pack("<2sBHHHBI", b"\xA5\x5A", DATA, seq, current, peak, valid, token)
    return body + struct.pack("<H", crc16(body))


class BridgeTests(unittest.TestCase):
    def test_uart_frame_and_f3_reset(self):
        parser = TiltStreamParser()
        frames = parser.feed(telemetry(7, token=0x12345678))
        self.assertEqual(len(frames), 1)
        self.assertEqual(base_line(frames[0]), "TILT,DATA,123,187,1,305419896")
        reset = encode(RESET, 0x12345678)
        self.assertEqual(reset[:3], b"\xA5\x5A\x12")
        self.assertEqual(crc16(reset[:14]), int.from_bytes(reset[14:], "little"))

    def test_fragmentation_noise_crc_and_duplicate(self):
        parser = TiltStreamParser()
        good = telemetry(9)
        self.assertEqual(parser.feed(b"noise" + good[:6]), [])
        frames = parser.feed(good[6:])
        self.assertEqual(len(frames), 1)
        self.assertEqual(frames[0].peak, 187)
        self.assertEqual(parser.feed(good), [])
        bad = bytearray(telemetry(10)); bad[14] ^= 1
        self.assertEqual(parser.feed(bytes(bad)), [])
        self.assertEqual(parser.feed(telemetry(11, peak=50)), [])
        self.assertEqual(parser.feed(telemetry(12, valid=2)), [])
        recovered = parser.feed(telemetry(13, valid=0))
        self.assertEqual(len(recovered), 1)
        self.assertFalse(recovered[0].valid)


if __name__ == "__main__":
    unittest.main()
