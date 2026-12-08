import importlib.util
from pathlib import Path
import unittest

module_path = Path(__file__).resolve().parents[1] / "tools" / "gps_to_mgrs.py"
spec = importlib.util.spec_from_file_location("gps_to_mgrs", module_path)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class TelemetryParsingTests(unittest.TestCase):
    def test_confirmed_target_becomes_mgrs_operator_notice(self):
        notice = module.parse_target_notification(
            "TARGET_CONFIRMED,1,7,1,2000,3.0,25.0,110.0,60.000001,25.000002")
        self.assertIsNotNone(notice)
        self.assertEqual(notice["target_id"], 1)
        text = module.format_target_notification(notice, "35VLG1234567890")
        self.assertIn("MGRS=35VLG1234567890", text)
        self.assertIn("TURN=25.0 deg right", text)
        self.assertIn("BEARING=110.0 deg", text)

    def test_report_before_two_seconds_is_rejected(self):
        self.assertIsNone(module.parse_target_notification(
            "TARGET_CONFIRMED,1,7,1,1999,3.0,25.0,110.0,60,25"))

    def test_unsupported_or_corrupt_confirmed_reports_are_rejected(self):
        for line in ("TARGET_CONFIRMED,2,7,1,2000,3,25,110,60,25",
                     "TARGET_CONFIRMED,1,7,1,2000,3,25,110,nan,25",
                     "TARGET_CONFIRMED,1,7,1,2000,3,25,360,60,25",
                     "TARGET_CONFIRMED,1,7,1,2000,3,181,110,60,25",
                     "TARGET_CONFIRMED,1,7,1,2000,0,25,110,60,25"):
            with self.subTest(line=line):
                self.assertIsNone(module.parse_target_notification(line))

    def test_turn_directions_are_relative_to_the_car(self):
        notice = module.parse_target_notification(
            "TARGET_CONFIRMED,1,7,1,2000,3,-25,110,60,25")
        self.assertIn("TURN=25.0 deg left", module.format_target_notification(notice, "GRID"))
        notice["turn_deg"] = 0
        self.assertIn("TURN=straight ahead", module.format_target_notification(notice, "GRID"))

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
