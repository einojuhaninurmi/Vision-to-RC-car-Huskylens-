"""Convert legacy car CSV or TARGET_GPS telemetry to MGRS on the computer."""

import argparse
import math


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


def grid_for(converter, lat, lon):
    grid = converter.toMGRS(lat, lon)
    return grid.decode("ascii") if isinstance(grid, bytes) else grid


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="Current ESP32 serial port, e.g. COM10")
    parser.add_argument("--baud", type=int, default=115200)
    options = parser.parse_args()
    try:
        import serial
        from mgrs import MGRS
    except ImportError as exc:
        parser.exit(2, "Install pyserial and mgrs in your Python environment: " + str(exc) + "\n")
    converter = MGRS()
    try:
        with serial.Serial(options.port, options.baud, timeout=1) as stream:
            print("Listening. Confirmed targets use MGRS; target positions remain estimates.")
            while True:
                line = stream.readline().decode("utf-8", errors="replace")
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
