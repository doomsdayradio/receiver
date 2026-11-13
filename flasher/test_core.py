"""Parser und Portwahl, ohne angeschlossenes Board."""

import unittest

from flasher.core import choose_port, parse_device_list

SAMPLE = """
COM5
----
Hardware ID: USB VID:PID=303A:1001 SER=80:B5:4E:E2:0D:30
Description: Serielles USB-Gerät (COM5)

COM6
----
Hardware ID: USB VID:PID=1A86:55D3 SER=5B21008724 LOCATION=1-4.4.2:x.0
Description: USB-Enhanced-SERIAL CH343 (COM6)
"""

LINUX = """
/dev/ttyACM0
------------
Hardware ID: USB VID:PID=303a:1001 SER=aa:bb:cc:dd:ee:ff
Description: USB JTAG/serial debug unit

/dev/ttyUSB0
------------
Hardware ID: USB VID:PID=1A86:55D3
Description: USB Serial
"""


class ParseTests(unittest.TestCase):
    def test_windows_list(self):
        devices = parse_device_list(SAMPLE)
        self.assertEqual([d["port"] for d in devices], ["COM5", "COM6"])
        self.assertEqual(devices[0]["vid"], "303A")
        self.assertEqual(devices[0]["serial"], "80:B5:4E:E2:0D:30")
        self.assertIn("CH343", devices[1]["description"])

    def test_linux_list(self):
        devices = parse_device_list(LINUX)
        self.assertEqual(devices[0]["port"], "/dev/ttyACM0")
        self.assertEqual(devices[0]["vid"], "303A")

    def test_choose_espressif_only(self):
        devices = parse_device_list(SAMPLE)
        self.assertEqual(choose_port(devices), "COM5")

    def test_choose_requested(self):
        devices = parse_device_list(SAMPLE)
        self.assertEqual(choose_port(devices, "com6"), "COM6")

    def test_missing_board(self):
        devices = [d for d in parse_device_list(SAMPLE) if d["vid"] != "303A"]
        with self.assertRaises(RuntimeError):
            choose_port(devices)

    def test_ambiguous(self):
        devices = parse_device_list(SAMPLE)
        devices.append(dict(devices[0], port="COM7"))
        with self.assertRaises(RuntimeError):
            choose_port(devices)


if __name__ == "__main__":
    unittest.main()
