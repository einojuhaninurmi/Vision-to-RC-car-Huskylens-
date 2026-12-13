# Tests

Run the Python parser and display tests:

```sh
python -B -m unittest discover -s tests -p "test_*.py" -v
```

With a C++ compiler, check the camera math, rolling count and report timing:

```sh
g++ -std=c++14 -Wall -Wextra -Werror -pedantic -fsyntax-only tests/*_checks.cpp
g++ -std=c++14 -Wall -Wextra -Werror -pedantic tests/drive_commands_tests.cpp -o drive_commands_tests
./drive_commands_tests
```

The Python suite covers valid and malformed telemetry, missing GPS/time, legacy
packet compatibility, grouped detections, serial dispatch and the public output
format. C++ checks cover pixel geometry, centering, range/bearing projection,
calendars, peak expiry, first/update/multi events and the idle-position timer.
Drive-command tests reject malformed, extra, overflowing and out-of-range values.

These tests do not measure sensor calibration, servo clearance or radio reception.
