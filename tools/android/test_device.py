"""Escolha do aparelho (device.py). Nao usa adb nem aparelho."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import device

TEXT = """* daemon started successfully
List of devices attached
emulator-5554          device product:sdk_gphone64 model:sdk_gphone64_x86_64 device:emu64xa transport_id:1
R58M12ABCDE            unauthorized usb:1-4 transport_id:2
"""


class Device(unittest.TestCase):
    def test_reads_serial_state_and_model(self):
        self.assertEqual(device.parse_devices(TEXT), [("emulator-5554", "device", "sdk gphone64 x86 64"), ("R58M12ABCDE", "unauthorized", "")])

    def test_picks_the_only_ready_one(self):
        self.assertEqual(device.choose(device.parse_devices(TEXT)), "emulator-5554")

    def test_refuses_to_guess_between_two(self):
        two = [("A", "device", ""), ("B", "device", "")]
        with self.assertRaisesRegex(SystemExit, "mais de um"):
            device.choose(two)
        self.assertEqual(device.choose(two, "B"), "B")

    def test_says_what_to_do_when_the_phone_did_not_authorize(self):
        with self.assertRaisesRegex(SystemExit, "aceite o aviso"):
            device.choose(device.parse_devices(TEXT), "R58M12ABCDE")
        with self.assertRaisesRegex(SystemExit, "nenhum aparelho"):
            device.choose([])


if __name__ == "__main__":
    unittest.main()
