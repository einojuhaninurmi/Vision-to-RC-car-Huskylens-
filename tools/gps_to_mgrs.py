"""Display TGT event telemetry and convert available estimated lat/lon to MGRS."""

import argparse
import math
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


def format_target_notification(notice, mgrs_grid):
    """Format operator advice only; this does not issue a drive command."""
    angle = notice["turn_deg"]
    turn = "straight ahead" if abs(angle) < 0.5 else f"{abs(angle):.1f} deg {'right' if angle > 0 else 'left'}"
    return (f"TARGET CONFIRMED | MGRS={mgrs_grid} | TURN={turn} | "
            f"BEARING={notice['bearing_deg']:.1f} deg | RANGE_EST={notice['distance_m']:.1f} m | "
            f"ID={notice['target_id']} | SEQ={notice['sequence']}")


def parse_target_event(line):
    """Parse v1 event packets, including USB/remote prefixes and missing positions."""
    start = line.find("TGT,")
    if start < 0:
        return None
    wire = line[start:].split(" | RSSI:", 1)[0].strip()
    fields = [part.strip() for part in wire.split(",")]
    if len(fields) != 14 or fields[:2] != ["TGT", "1"]:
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
    return {"sequence": sequence, "event": event, "target_id": target_id, "people": people,
            "direction": direction, "turn_deg": turn, "distance_m": distance,
            "latitude": lat, "longitude": lon, "status": status,
            "imu_accuracy": accuracy, "flags": flags}


def format_target_event(notice, mgrs_grid=None):
    """Operator information; target telemetry never issues motor commands."""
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
    return (f"{label} | EVENT={notice['event']} | PEOPLE={notice['people']} | "
            f"TURN={turn} | RANGE_EST={range_text} | MGRS_EST={mgrs_grid or '-'} | "
            f"NAV={notice['status']} IMU={notice['imu_accuracy']}/3 FLAGS={notice['flags']} | "
            f"SEQ={notice['sequence']}")


def grid_for(converter, lat, lon):
    grid = converter.toMGRS(lat, lon)
    return grid.decode("ascii") if isinstance(grid, bytes) else grid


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
    return (f"TGT,1,{step + 1},{event},1,1,R,{turn:.2f},{distance:.2f},"
            f"{latitude:.6f},{longitude:.6f},EST,3,0")


def run_demo(converter, steps=10, interval=2.0, emit=print, sleep=time.sleep):
    """Exercise the real packet parser and MGRS converter, without a serial port."""
    emit("DEMO: simulated coordinates for one fictional person; no ESP32 connection.")
    for step in range(steps):
        notice = parse_target_event(demo_target_packet(step))
        if notice is None:
            raise ValueError("Invalid generated demo packet")
        grid = grid_for(converter, notice["latitude"], notice["longitude"])
        emit(f"DEMO | LAT={notice['latitude']:.6f} LON={notice['longitude']:.6f} | " +
             format_target_event(notice, grid))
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
        print(f"LAT={lat:.6f} LON={lon:.6f} MGRS={grid_for(converter, lat, lon)}")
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
            print("Listening for target events. Target positions remain estimates.")
            while True:
                line = stream.readline().decode("utf-8", errors="replace")
                event = parse_target_event(line)
                if event is not None:
                    grid = (grid_for(converter, event["latitude"], event["longitude"])
                            if event["latitude"] is not None else None)
                    print(format_target_event(event, grid))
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
                print(f"source={source} time={time_text or '-'} lat={lat:.6f} lon={lon:.6f} MGRS={grid}")
    except KeyboardInterrupt:
        pass
    except (serial.SerialException, OSError) as exc:
        parser.exit(1, f"Serial connection failed: {exc}\n")


if __name__ == "__main__":
    main()
