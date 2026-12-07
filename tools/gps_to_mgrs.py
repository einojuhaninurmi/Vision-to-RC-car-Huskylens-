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
            print("Listening. TARGET_GPS positions are estimates, not measured person coordinates.")
            while True:
                position = parse_position(stream.readline().decode("utf-8", errors="replace"))
                if position is None:
                    continue
                source, time_text, lat, lon = position
                grid = converter.toMGRS(lat, lon)
                if isinstance(grid, bytes):
                    grid = grid.decode("ascii")
                print(f"source={source} time={time_text or '-'} lat={lat:.6f} lon={lon:.6f} MGRS={grid}")
    except KeyboardInterrupt:
        pass
    except (serial.SerialException, OSError) as exc:
        parser.exit(1, f"Serial connection failed: {exc}\n")


if __name__ == "__main__":
    main()
