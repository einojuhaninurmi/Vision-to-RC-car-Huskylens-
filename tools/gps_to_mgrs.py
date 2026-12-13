"""Display TGT event telemetry and convert available estimated lat/lon to MGRS."""

import argparse
from datetime import datetime, timedelta, timezone
import math
import re
import time


def parse_position(line):
    """Return (source, time_text, lat, lon), or None for diagnostics/invalid data."""
    fields = [part.strip() for part in line.strip().split(",")]
    source, time_text = "car", ""
    if len(fields) == 6 and fields[0] == "TARGET_GPS":
        try:
            width, distance, bearing = map(float, fields[1:4])
        except ValueError:
            return None
        if not all(map(math.isfinite, (width, distance, bearing))) or not (
            width > 0 and distance > 0 and 0 <= bearing < 360
        ):
            return None
        source, latitude, longitude = "target_estimate", fields[4], fields[5]
    elif len(fields) == 2:
        latitude, longitude = fields
    elif len(fields) == 3:
        if not fields[0] or not fields[0][0].isdigit() or ":" not in fields[0]:
            return None
        time_text, latitude, longitude = fields
    else:
        return None
    try:
        lat, lon = float(latitude), float(longitude)
    except ValueError:
        return None
    if not math.isfinite(lat) or not math.isfinite(lon) or not (-90 <= lat <= 90 and -180 <= lon <= 180):
        return None
    return source, time_text, lat, lon


def parse_target_notification(line):
    """Validate a v1 two-second-confirmed target report before displaying its MGRS position."""
    fields = [part.strip() for part in line.strip().split(",")]
    if len(fields) != 10 or fields[0] != "TARGET_CONFIRMED":
        return None
    try:
        version, sequence, target_id, confirmed_ms = map(int, fields[1:5])
        distance, turn, bearing, lat, lon = map(float, fields[5:])
    except ValueError:
        return None
    if version != 1 or not (0 <= sequence <= 0xffffffff) or target_id <= 0 or confirmed_ms < 2000:
        return None
    if not all(map(math.isfinite, (distance, turn, bearing, lat, lon))) or not (
        distance > 0 and -180 <= turn < 180 and 0 <= bearing < 360 and
        -90 <= lat <= 90 and -180 <= lon <= 180
    ):
        return None
    return {"sequence": sequence, "target_id": target_id, "confirmed_ms": confirmed_ms,
            "distance_m": distance, "turn_deg": turn, "bearing_deg": bearing,
            "latitude": lat, "longitude": lon}


def clock_text(timestamp):
    """Use the measurement's local clock time; never substitute computer receive time."""
    if not timestamp:
        return "-"
    if valid_timestamp(timestamp):
        return datetime.fromisoformat(timestamp.replace("Z", "+00:00")).strftime("%H.%M.%S")
    match = re.fullmatch(r"(?:\d{2}\.\d{2}\.\d{4}\s+)?(\d{2})[:.](\d{2})[:.](\d{2})", timestamp)
    if match and all(int(v) < limit for v, limit in zip(match.groups(), (24, 60, 60))):
        return ".".join(match.groups())
    return "-"


def spaced_mgrs(grid):
    """Format five-digit MGRS easting/northing groups without changing the coordinate."""
    if not grid:
        return "-"
    text = grid.decode("ascii") if isinstance(grid, bytes) else str(grid)
    compact = "".join(text.split())
    match = re.fullmatch(r"(\d{1,2})?([A-Z]{3})(\d{5})(\d{5})", compact)
    return " ".join(part for part in match.groups() if part) if match else text


def format_target_notification(notice, mgrs_grid):
    angle = notice["turn_deg"]
    turn = "straight ahead" if abs(angle) < 0.5 else f"{abs(angle):.1f} deg {'right' if angle > 0 else 'left'}"
    return (f"-, TARGET, CONFIRMED, PEOPLE=1, TURN={turn}, "
            f"RANGE={notice['distance_m']:.2f} m, MGRS={spaced_mgrs(mgrs_grid)}, NAV=EST")


def valid_timestamp(value):
    """Allow missing capture time; require an explicit zone for any supplied ISO timestamp."""
    if not value:
        return True
    if not re.fullmatch(r"\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}(?:Z|[+-]\d{2}:\d{2})", value):
        return False
    try:
        return datetime.fromisoformat(value.replace("Z", "+00:00")).utcoffset() is not None
    except ValueError:
        return False


def parse_vehicle_fields(timestamp, latitude, longitude):
    """Return fresh wire coordinates and capture time, or None for malformed fields."""
    if not valid_timestamp(timestamp) or bool(latitude) != bool(longitude):
        return None
    try:
        lat = float(latitude) if latitude else None
        lon = float(longitude) if longitude else None
    except ValueError:
        return None
    if lat is not None and not valid_lat_lon(lat, lon):
        return None
    return {"timestamp": timestamp, "car_latitude": lat, "car_longitude": lon}


def parse_vehicle_position(line):
    """Parse a no-people vehicle report, with the same remote prefix/RSSI support as TGT."""
    start = line.find("POS,")
    if start < 0:
        return None
    fields = [part.strip() for part in line[start:].split(" | RSSI:", 1)[0].strip().split(",")]
    if len(fields) != 6 or fields[:2] != ["POS", "1"] or fields[5] not in {"FIX", "NO_GPS"}:
        return None
    vehicle = parse_vehicle_fields(*fields[2:5])
    if vehicle is None or (vehicle["car_latitude"] is not None) != (fields[5] == "FIX"):
        return None
    return dict(vehicle, status=fields[5])


def format_vehicle_position(notice, own_mgrs_grid=None):
    return (f"{clock_text(notice['timestamp'])}, POSITION, "
            f"MGRS={spaced_mgrs(own_mgrs_grid)}, GPS={notice['status']}")


def parse_target_event(line):
    """Parse v1/v2 event packets, including USB/remote prefixes and missing positions."""
    start = line.find("TGT,")
    if start < 0:
        return None
    wire = line[start:].split(" | RSSI:", 1)[0].strip()
    fields = [part.strip() for part in wire.split(",")]
    if len(fields) < 2 or fields[0] != "TGT":
        return None
    if not ((fields[1] == "1" and len(fields) == 14) or
            (fields[1] == "2" and len(fields) == 17)):
        return None
    vehicle = parse_vehicle_fields(*fields[14:17]) if fields[1] == "2" else {
        "timestamp": "", "car_latitude": None, "car_longitude": None}
    if vehicle is None:
        return None
    try:
        sequence, target_id, people = int(fields[2]), int(fields[4]), int(fields[5])
        accuracy, flags = int(fields[12]), int(fields[13])
        turn = float(fields[7]) if fields[7] else None
        distance = float(fields[8]) if fields[8] else None
        lat = float(fields[9]) if fields[9] else None
        lon = float(fields[10]) if fields[10] else None
    except ValueError:
        return None
    event, direction, status = fields[3], fields[6], fields[11]
    if not (0 <= sequence <= 0xffffffff and target_id > 0 and people > 0 and
            -1 <= accuracy <= 3 and 0 <= flags <= 31):
        return None
    if event not in {"FIRST", "FIRST_MULTI", "MULTI", "UPDATE"}:
        return None
    if status not in {"EST", "NO_TARGET", "NO_SERVO_MODEL", "NO_RANGE", "NO_GPS",
                      "NO_IMU", "UNCAL", "BAD_GEOMETRY"}:
        return None
    if direction not in {"L", "R", "C", "U"}:
        return None
    for value in (turn, distance, lat, lon):
        if value is not None and not math.isfinite(value):
            return None
    if (turn is None) != (direction == "U"):
        return None
    if turn is not None and not 0 <= turn <= 180:
        return None
    if direction == "C" and turn != 0:
        return None
    if distance is not None and not 0 < distance <= 1000:
        return None
    if (lat is None) != (lon is None):
        return None
    if lat is not None and not (-90 <= lat <= 90 and -180 <= lon <= 180):
        return None
    if status == "EST" and (lat is None or turn is None or distance is None or accuracy < 0):
        return None
    if status != "EST" and lat is not None:
        return None
    if fields[1] == "2" and status == "EST" and vehicle["car_latitude"] is None:
        return None
    return dict(vehicle, sequence=sequence, event=event, target_id=target_id, people=people,
                direction=direction, turn_deg=turn, distance_m=distance, latitude=lat,
                longitude=lon, status=status, imu_accuracy=accuracy, flags=flags)


def format_target_event(notice, mgrs_grid=None):
    if notice["direction"] == "U":
        turn = "unavailable"
    elif notice["direction"] == "C":
        turn = "straight ahead"
    else:
        side = "left" if notice["direction"] == "L" else "right"
        turn = f"{notice['turn_deg']:.1f} deg {side}"
    distance = notice["distance_m"]
    range_text = "-" if distance is None else f"{distance:.2f} m"
    label = "MULTIPLE PEOPLE" if notice["event"] in {"FIRST_MULTI", "MULTI"} else "TARGET"
    return (f"{clock_text(notice.get('timestamp'))}, {label}, {notice['event']}, "
            f"PEOPLE={notice['people']}, TURN={turn}, RANGE={range_text}, "
            f"MGRS={spaced_mgrs(mgrs_grid)}, NAV={notice['status']}")


def grid_for(converter, lat, lon):
    return spaced_mgrs(converter.toMGRS(lat, lon))


def display_target_event(converter, notice):
    target_grid = (grid_for(converter, notice["latitude"], notice["longitude"])
                   if notice["latitude"] is not None else None)
    return format_target_event(notice, target_grid)


def valid_lat_lon(lat, lon):
    return math.isfinite(lat) and math.isfinite(lon) and -90 <= lat <= 90 and -180 <= lon <= 180


def demo_target_packet(step):
    """One fictional person walking northeast from an arbitrary test origin."""
    north_m = 8.0 + 0.8 * step
    east_m = 3.0 + 0.5 * step
    latitude = 60.0 + north_m / 111111.0
    longitude = 25.0 + east_m / (111111.0 * math.cos(math.radians(60.0)))
    distance = math.hypot(north_m, east_m)
    turn = math.degrees(math.atan2(east_m, north_m))
    event = "FIRST" if step == 0 else "UPDATE"
    timestamp = (datetime(2026, 12, 12, 12, 0, tzinfo=timezone(timedelta(hours=2))) +
                 timedelta(seconds=step * 2)).isoformat()
    return (f"TGT,2,{step + 1},{event},1,1,R,{turn:.2f},{distance:.2f},"
            f"{latitude:.6f},{longitude:.6f},EST,3,0,{timestamp},60.000000,25.000000")


def run_demo(converter, steps=10, interval=2.0, emit=print, sleep=time.sleep):
    """Exercise the real packet parser and MGRS converter, without a serial port."""
    emit("DEMO: simulated coordinates for one fictional person; no ESP32 connection.")
    for step in range(steps):
        notice = parse_target_event(demo_target_packet(step))
        if notice is None:
            raise ValueError("Invalid generated demo packet")
        emit("DEMO, " + display_target_event(converter, notice))
        if step + 1 < steps:
            sleep(interval)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_mutually_exclusive_group(required=True)
    modes.add_argument("--port", help="Live ESP32 serial port, e.g. COM10")
    modes.add_argument("--demo", action="store_true", help="Simulate one person; no ESP32 needed")
    modes.add_argument("--position", type=float, nargs=2, metavar=("LAT", "LON"),
                       help="Convert one supplied latitude/longitude pair")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--demo-steps", type=int, default=10)
    parser.add_argument("--demo-interval", type=float, default=2.0)
    options = parser.parse_args()
    if options.demo and not (1 <= options.demo_steps <= 1000 and
                             math.isfinite(options.demo_interval) and options.demo_interval >= 0):
        parser.error("Use --demo-steps 1..1000 and a finite nonnegative --demo-interval.")
    if options.position and not valid_lat_lon(*options.position):
        parser.error("Latitude must be -90..90 and longitude -180..180; values must be finite.")
    try:
        from mgrs import MGRS
    except ImportError as exc:
        parser.exit(2, "Install mgrs: python -m pip install mgrs\n" + str(exc) + "\n")
    converter = MGRS()
    if options.position:
        lat, lon = options.position
        print(f"LAT={lat:.6f}, LON={lon:.6f}, MGRS={grid_for(converter, lat, lon)}")
        return
    if options.demo:
        try:
            run_demo(converter, options.demo_steps, options.demo_interval)
        except KeyboardInterrupt:
            pass
        return
    try:
        import serial
    except ImportError as exc:
        parser.exit(2, "Install pyserial: python -m pip install pyserial\n" + str(exc) + "\n")
    try:
        with serial.Serial(options.port, options.baud, timeout=1) as stream:
            while True:
                line = stream.readline().decode("utf-8", errors="replace")
                vehicle = parse_vehicle_position(line)
                if vehicle is not None:
                    grid = (grid_for(converter, vehicle["car_latitude"], vehicle["car_longitude"])
                            if vehicle["car_latitude"] is not None else None)
                    print(format_vehicle_position(vehicle, grid))
                    continue
                event = parse_target_event(line)
                if event is not None:
                    print(display_target_event(converter, event))
                    continue
                notice = parse_target_notification(line)
                if notice is not None:
                    grid = grid_for(converter, notice["latitude"], notice["longitude"])
                    print(format_target_notification(notice, grid))
                    continue
                position = parse_position(line)
                if position is None:
                    continue
                source, time_text, lat, lon = position
                grid = grid_for(converter, lat, lon)
                if source == "car":
                    print(f"{clock_text(time_text)}, POSITION, MGRS={grid}, GPS=FIX")
                else:
                    print(f"{clock_text(time_text)}, TARGET, MGRS={grid}, NAV=EST")
    except KeyboardInterrupt:
        pass
    except (serial.SerialException, OSError) as exc:
        parser.exit(1, f"Serial connection failed: {exc}\n")


if __name__ == "__main__":
    main()
