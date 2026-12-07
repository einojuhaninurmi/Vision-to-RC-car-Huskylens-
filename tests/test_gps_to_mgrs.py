import importlib.util
from pathlib import Path
import unittest

module_path = Path(__file__).resolve().parents[1] / "tools" / "gps_to_mgrs.py"
spec = importlib.util.spec_from_file_location("gps_to_mgrs", module_path)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class TelemetryParsingTests(unittest.TestCase):
    def test_existing_two_column_gps_sketch(self):
        self.assertEqual(module.parse_position("60.000000,25.000000\r\n"), ("car", "", 60.0, 25.0))

    def test_clock_and_gps_sketch(self):
        self.assertEqual(module.parse_position("12:34:56,60,25"), ("car", "12:34:56", 60.0, 25.0))

    def test_target_estimate_is_not_labelled_as_car_fix(self):
        self.assertEqual(module.parse_position("TARGET_GPS,38,3.0,90,60.000001,25.000002"),
                         ("target_estimate", "", 60.000001, 25.000002))

    def test_diagnostics_and_corrupt_positions_are_ignored(self):
        for line in ("", "state=HOLD servo=1500 us", "nan,25", "60,inf", "91,25", "60,181", "bad,data",
                     "status,60,25", "TARGET_GPS,38,nan,90,60,25", "TARGET_GPS,38,3,400,60,25"):
            with self.subTest(line=line):
                self.assertIsNone(module.parse_position(line))


if __name__ == "__main__":
    unittest.main()
