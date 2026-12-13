from contextlib import redirect_stdout
import importlib.util
import io
from pathlib import Path
import unittest
from unittest import mock
from types import SimpleNamespace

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
        self.assertIn("MGRS=35 VLG 12345 67890", text)
        self.assertIn("TURN=25.0 deg right", text)
        self.assertIn("RANGE=3.00 m", text)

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
        self.assertIn("MGRS=35 VLG 12345 67890", text)
        self.assertIn("NAV=EST", text)

    def test_no_fix_event_preserves_turn_and_empty_coordinates(self):
        notice = module.parse_target_event(
            "UART TX: TGT,1,1,FIRST,1,1,R,40.00,2.50,,,NO_GPS,0,23")
        self.assertIsNotNone(notice)
        self.assertIsNone(notice["latitude"])
        self.assertIn("MGRS=-", module.format_target_event(notice))
        self.assertIn("TURN=40.0 deg right", module.format_target_event(notice))

    def test_first_multi_is_one_operator_alert(self):
        notice = module.parse_target_event(
            "TGT,1,2,FIRST_MULTI,1,3,C,0.00,2.50,60,25,EST,2,7")
        self.assertIsNotNone(notice)
        self.assertIn("MULTIPLE PEOPLE", module.format_target_event(notice))
        notice["event"] = "UPDATE"
        self.assertIn(", TARGET, UPDATE", module.format_target_event(notice))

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
        self.assertTrue(all("MGRS=TESTGRID" in line for line in output[1:]))
        self.assertIn("PEOPLE=1", output[1])
        self.assertIn("12.00.00", output[1])

    def test_manual_position_range_checks(self):
        self.assertTrue(module.valid_lat_lon(60, 25))
        for lat, lon in ((91, 25), (60, 181), (float("nan"), 25), (60, float("inf"))):
            self.assertFalse(module.valid_lat_lon(lat, lon))

    def test_last_supported_demo_step_is_valid(self):
        notice = module.parse_target_event(module.demo_target_packet(999))
        self.assertIsNotNone(notice)
        self.assertLess(notice["distance_m"], 1000)


    def test_v2_time_and_two_positions(self):
        notice = module.parse_target_event(module.demo_target_packet(0))
        self.assertEqual(notice["timestamp"], "2026-12-12T12:00:00+02:00")
        self.assertEqual((notice["car_latitude"], notice["car_longitude"]), (60.0, 25.0))

        class Converter:
            def toMGRS(self, lat, lon):
                return b"OWN" if (lat, lon) == (60.0, 25.0) else b"TARGET"

        text = module.display_target_event(Converter(), notice)
        self.assertTrue(text.startswith(
            "12.00.00, TARGET, FIRST, PEOPLE=1,"))
        self.assertIn("NAV=EST", text)
        for hidden in ("SEQ=", "FLAGS=", "IMU=", "|"):
            self.assertNotIn(hidden, text)

    def test_v2_missing_target_keeps_own_position(self):
        notice = module.parse_target_event(
            "TGT,2,8,UPDATE,1,1,R,40.00,2.50,,,NO_IMU,-1,23,"
            "2026-12-12T12:00:00+02:00,60,25")
        self.assertIsNotNone(notice)
        text = module.format_target_event(notice)
        self.assertIn("MGRS=-", text)
        self.assertEqual(notice["car_latitude"], 60.0)
        self.assertIn("NAV=NO_IMU", text)

    def test_v2_invalid_timestamps_and_fixes(self):
        base = module.demo_target_packet(0)
        for wire in (
            base.replace("2026-12-12T12:00:00+02:00", "2026-12-12T12:00:00"),
            base.replace("2026-12-12T12:00:00+02:00", "2026-02-30T12:00:00+02:00"),
            base.replace("+02:00", "+24:00"),
            base.rsplit(",", 2)[0] + ",91,25",
            base.rsplit(",", 2)[0] + ",nan,25",
            base.rsplit(",", 2)[0] + ",,25",
            base.rsplit(",", 2)[0] + ",,",
            base.replace("TGT,2,", "TGT,3,", 1),
            base.rsplit(",", 1)[0],
        ):
            with self.subTest(wire=wire):
                self.assertIsNone(module.parse_target_event(wire))

    def test_v1_does_not_invent_capture_time_or_own_fix(self):
        notice = module.parse_target_event("TGT,1,7,FIRST,1,1,L,25,3,60,25,EST,0,23")
        self.assertIsNotNone(notice)
        self.assertEqual(notice["timestamp"], "")
        self.assertIsNone(notice["car_latitude"])
        self.assertTrue(module.format_target_event(notice, "TARGET").startswith(
            "-, TARGET, FIRST,"))

    def test_position_fix_and_receiver_prefix(self):
        notice = module.parse_vehicle_position(
            "Vastaanotettu autolta: POS,1,2026-12-12T12:00:00+02:00,60,25,FIX | RSSI: -65")
        self.assertIsNotNone(notice)
        self.assertEqual((notice["car_latitude"], notice["car_longitude"]), (60, 25))
        self.assertEqual(module.format_vehicle_position(notice, "OWN"),
                         "12.00.00, POSITION, MGRS=OWN, GPS=FIX")

    def test_position_nofix_and_missing_time(self):
        notice = module.parse_vehicle_position("UART TX: POS,1,,,,NO_GPS")
        self.assertIsNotNone(notice)
        self.assertIsNone(notice["car_latitude"])
        self.assertEqual(module.format_vehicle_position(notice),
                         "-, POSITION, MGRS=-, GPS=NO_GPS")

    def test_position_corrupt_wire_is_rejected(self):
        for wire in ("POS,2,,60,25,FIX", "POS,1,,60,25,FIX,extra",
                     "POS,1,,nan,25,FIX", "POS,1,,60,,FIX", "POS,1,,60,25,NO_GPS",
                     "POS,1,,,,FIX", "POS,1,12:00:00,60,25,FIX", "not a position"):
            with self.subTest(wire=wire):
                self.assertIsNone(module.parse_vehicle_position(wire))

    def test_live_parser_handles_pos_and_tgt_v2(self):
        lines = iter(["POS,1,2026-12-12T12:00:00+02:00,60,25,FIX\n",
                      module.demo_target_packet(0) + "\n"])
        opened = []

        class Stream:
            def __init__(self, *args, **kwargs):
                opened.append((args, kwargs))

            def __enter__(self):
                return self

            def __exit__(self, *args):
                return False

            def readline(self):
                try:
                    return next(lines).encode("utf-8")
                except StopIteration:
                    raise KeyboardInterrupt

        class Converter:
            def toMGRS(self, lat, lon):
                return b"OWN" if (lat, lon) == (60.0, 25.0) else b"TARGET"

        output = io.StringIO()
        with mock.patch.dict("sys.modules", {
                "mgrs": SimpleNamespace(MGRS=Converter),
                "serial": SimpleNamespace(Serial=Stream, SerialException=OSError)}):
            with mock.patch("sys.argv", ["gps_to_mgrs.py", "--port", "COM6"]):
                with redirect_stdout(output):
                    module.main()
        self.assertEqual(opened, [(("COM6", 115200), {"timeout": 1})])
        text = output.getvalue()
        self.assertIn("12.00.00, POSITION, MGRS=OWN, GPS=FIX", text)
        self.assertIn("12.00.00, TARGET, FIRST, PEOPLE=1", text)


    def test_requested_public_output_format(self):
        notice = module.parse_target_event(
            "TGT,2,9,UPDATE,1,1,L,23.80,1.49,60.000001,25.000002,EST,0,23,"
            "2026-01-01T14:19:13+02:00,60,25")
        self.assertEqual(
            module.format_target_event(notice, "35VLG8845553098"),
            "14.19.13, TARGET, UPDATE, PEOPLE=1, TURN=23.8 deg left, "
            "RANGE=1.49 m, MGRS=35 VLG 88455 53098, NAV=EST")

    def test_clock_and_mgrs_formatting(self):
        self.assertEqual(module.clock_text("2026-01-01T14:12:43+02:00"), "14.12.43")
        self.assertEqual(module.clock_text("2026-01-01T12:12:43Z"), "12.12.43")
        self.assertEqual(module.clock_text("14:12:43"), "14.12.43")
        for value in ("", "25:00:00", "bad"):
            self.assertEqual(module.clock_text(value), "-")
        self.assertEqual(module.spaced_mgrs(b"35VLG8845553098"), "35 VLG 88455 53098")
        self.assertEqual(module.spaced_mgrs("35 VLG 88455 53098"), "35 VLG 88455 53098")
        self.assertEqual(module.spaced_mgrs(None), "-")


if __name__ == "__main__":
    unittest.main()
