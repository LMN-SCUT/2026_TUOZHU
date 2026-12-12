"""Ensure failures on the optional JDY port never stop the USB controller."""
from pathlib import Path
import queue
import sys
import threading
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/pc_controller"))
import controller


class OptionalTiltPortTests(unittest.TestCase):
    def test_missing_bluetooth_port_yields_base_port(self):
        base = mock.MagicMock()
        base.__enter__.return_value = base
        with mock.patch.object(controller.serial, "Serial", side_effect=[base, controller.serial.SerialException("missing COM")]):
            with controller.open_controller_ports("COM6", "COM9") as (base_port, tilt_port):
                self.assertIs(base_port, base)
                self.assertIsNone(tilt_port)
                base_port.write(b"CTRL" + bytes([10]))
        base.write.assert_called_once_with(b"CTRL" + bytes([10]))

    def test_bluetooth_read_failure_does_not_set_controller_stop(self):
        class BrokenBluetooth:
            def read(self, size):
                raise controller.serial.SerialException("link lost")

        stop = threading.Event()
        messages = queue.Queue()
        controller.read_tilt_stream(BrokenBluetooth(), stop, messages)
        self.assertFalse(stop.is_set())
        self.assertEqual(messages.get_nowait(), "SERIAL_ERROR,link lost")

    def test_failed_tilt_queue_disables_only_tilt_forwarding(self):
        messages = queue.Queue()
        messages.put("SERIAL_ERROR,link lost")
        base = mock.MagicMock()
        self.assertFalse(controller.forward_tilt_updates(messages, base))
        base.write.assert_not_called()


if __name__ == "__main__":
    unittest.main()
