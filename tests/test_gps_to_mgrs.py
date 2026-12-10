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

    def test_new_target_event_with_remote_prefix(self):
        notice = module.parse_target_event(
            "Vastaanotettu autolta: TGT,1,7,FIRST,1,1,L,25.00,3.00,"
            "60.000001,25.000002,EST,0,23 | RSSI: -65")
        self.assertIsNotNone(notice)
        text = module.format_target_event(notice, "35VLG1234567890")
        self.assertIn("TURN=25.0 deg left", text)
        self.assertIn("MGRS_EST=35VLG1234567890", text)
        self.assertIn("IMU=0/3", text)

    def test_no_fix_event_preserves_turn_and_empty_coordinates(self):
        notice = module.parse_target_event(
            "UART TX: TGT,1,1,FIRST,1,1,R,40.00,2.50,,,NO_GPS,0,23")
        self.assertIsNotNone(notice)
        self.assertIsNone(notice["latitude"])
        self.assertIn("MGRS_EST=-", module.format_target_event(notice))
        self.assertIn("TURN=40.0 deg right", module.format_target_event(notice))

    def test_first_multi_is_one_operator_alert(self):
        notice = module.parse_target_event(
            "TGT,1,2,FIRST_MULTI,1,3,C,0.00,2.50,60,25,EST,2,7")
        self.assertIsNotNone(notice)
        self.assertIn("MULTIPLE PEOPLE", module.format_target_event(notice))
        notice["event"] = "UPDATE"
        self.assertTrue(module.format_target_event(notice).startswith("TARGET |"))

    def test_corrupt_new_target_events_are_rejected(self):
        base = "TGT,1,2,FIRST,1,1,L,25.00,3.00,60,25,EST,0,23"
        for wire in (base.replace("TGT,1", "TGT,2", 1),
                     base.replace(",60,25,", ",nan,25,"),
                     base.replace(",L,25.00,", ",L,181,"),
                     base.replace(",EST,", ",NO_GPS,"),
                     base.replace(",0,23", ",-1,23"),
                     base.rsplit(",", 1)[0]):
            with self.subTest(wire=wire):
                self.assertIsNone(module.parse_target_event(wire))


    def test_demo_packets_follow_one_person(self):
        notices = [module.parse_target_event(module.demo_target_packet(i)) for i in range(4)]
        self.assertTrue(all(notices))
        self.assertEqual([n["event"] for n in notices], ["FIRST", "UPDATE", "UPDATE", "UPDATE"])
        self.assertTrue(all(n["people"] == 1 and n["target_id"] == 1 for n in notices))
        self.assertEqual([n["sequence"] for n in notices], [1, 2, 3, 4])
        self.assertTrue(all(a["latitude"] < b["latitude"] and a["longitude"] < b["longitude"]
                            for a, b in zip(notices, notices[1:])))

    def test_demo_uses_production_parser_converter_and_labels(self):
        class Converter:
            def __init__(self):
                self.positions = []

            def toMGRS(self, lat, lon):
                self.positions.append((lat, lon))
                return b"TESTGRID"

        converter = Converter()
        output, waits = [], []
        module.run_demo(converter, steps=3, interval=2.0, emit=output.append, sleep=waits.append)
        self.assertEqual(len(converter.positions), 3)
        self.assertEqual(waits, [2.0, 2.0])
        self.assertTrue(all(line.startswith("DEMO") for line in output))
        self.assertTrue(all("MGRS_EST=TESTGRID" in line for line in output[1:]))
        self.assertIn("PEOPLE=1", output[1])
        self.assertIn("LAT=", output[1])

    def test_manual_position_range_checks(self):
        self.assertTrue(module.valid_lat_lon(60, 25))
        for lat, lon in ((91, 25), (60, 181), (float("nan"), 25), (60, float("inf"))):
            self.assertFalse(module.valid_lat_lon(lat, lon))

    def test_last_supported_demo_step_is_valid(self):
        notice = module.parse_target_event(module.demo_target_packet(999))
        self.assertIsNotNone(notice)
        self.assertLess(notice["distance_m"], 1000)


if __name__ == "__main__":
    unittest.main()
