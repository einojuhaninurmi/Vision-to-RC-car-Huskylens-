# Two-second target confirmation and MGRS operator messages

## Implemented now

The camera sketch now has a non-blocking confirmation gate and a **USB serial report preview**. A receiver-side Python formatter converts each confirmed target's latitude/longitude estimate to an MGRS operator message. No LoRa driver, inter-board UART transport or remote-controller firmware is initialized by this change; the hardware topology remains to be selected.

FPV remains on its independent video link. Camera images do not belong in this telemetry protocol.

## Confirmation policy

1. Follow the selected learned ID and spatially associated box as before.
2. Require at least **2000 ms of continuous valid observations**, with no observation gap above 250 ms.
3. Restart the pending confirmation timer on a missing box or I2C failure. An explicit new track/learned ID also starts over.
4. Once confirmed, wait for the **current frame's valid calibrated target-position estimate**. Missing GPS, heading, calibration or servo-settle conditions never produce fabricated coordinates.
5. Create **one** report for that tracked acquisition. Keep tracking and centering afterwards without repeating the report every frame.
6. Brief detection gaps do not repeat an already created report. A newly acquired track after the existing five-second spatial-lock expiry, a board reset or an explicit `s` command rearms reporting and requires another full confirmation interval.

The detector's learned ID and box association are a continuity heuristic, not proof of a person's identity. Identical/crossing detections can remain ambiguous.

Timing uses `millis()` comparisons; there is no two-second blocking delay. The confirmation wait does not require exclusive radio use. An eventual LoRa transmitter still needs a measured send/receive schedule: airtime depends on payload and radio configuration, so a fixed fraction-of-a-second interruption is not guaranteed. See the [Grove radio interface documentation](https://wiki.seeedstudio.com/Grove_LoRa_Radio/).

## Report schema

The current USB preview is one CSV record:

```text
TARGET_CONFIRMED,version,sequence,id,confirmed_ms,distance_m,turn_deg,bearing_deg,target_lat,target_lon
```

| Field | Meaning |
| --- | --- |
| `version` | `1` for this schema |
| `sequence` | Report sequence for this boot |
| `id` | Learned target ID; the current sketch requests ID 1 |
| `confirmed_ms` | Duration of the uninterrupted observation window, at least 2000 ms |
| `distance_m` | Estimated target distance |
| `turn_deg` | Signed direction relative to **car forward**, positive/right and negative/left |
| `bearing_deg` | Estimated true-north azimuth, normalized to 0-360 degrees |
| `target_lat`, `target_lon` | Estimated **target**, not car, coordinates |

`turn_deg` combines calibrated camera yaw and pixel offset. A centered image can still point far to one side of the chassis, so image error alone is not steering advice. The existing navigation calibration/freshness checks apply to every generated report.

The default AprilTag-only build can show `confirmed_ms` and `report=WAITING_FOR_VALID_POSITION`, but does not generate position reports. Enable and calibrate person navigation only after completing [navigation wiring](navigation-wiring.md).

## MGRS display

The compact transport representation uses numeric coordinates. `tools/gps_to_mgrs.py` converts the received target coordinates using the existing MGRS library and displays:

```text
TARGET CONFIRMED | MGRS=<computed target grid> | TURN=25.0 deg right | BEARING=110.0 deg | RANGE_EST=12.0 m | ID=1 | SEQ=7
```

The numbers above illustrate the format and are not measurements. This satisfies the operator-facing MGRS requirement without duplicating a geographic grid conversion on the ESP32. The computer-side formatter runs on Windows; a future standalone handheld display needs its own receiver/display integration.

Original `lat,lon` and `time,lat,lon` car records and older `TARGET_GPS` logs remain readable for compatibility. The new firmware no longer emits periodic `TARGET_GPS` records that could bypass the confirmation gate.

Confirmed means the detector track met the observation-time rule. Its projected position remains an estimate affected by GPS error, heading calibration and the target-width model. MGRS text precision does not establish physical accuracy.

## Future radio integration

- With the proposed two-radio arrangement, vision sends this event by local UART to the drive ESP32, which relays it over LoRa to the remote ESP32/operator.
- With a third radio, vision can instead send an addressed event through its own LoRa endpoint. The two-second gate does not reduce the number of required radio endpoints.
- Keep drive commands and operator telemetry as separate message types. A target report is operator information, not an automatic motor command.
- Schedule telemetry around control traffic; the receiver can reply with the next acknowledgement/control exchange. Keep Bluetooth connected rather than intentionally disconnecting it for telemetry.
- Implement acknowledgement, duplicate suppression, event age/TTL and bounded retry in the eventual transport. `report=CREATED` currently means the serial preview was created, **not** that a remote LoRa receiver acknowledged it.
- The drive ESP32 retains responsibility for stopping on stale operator commands, regardless of vision processing or telemetry.

## Validation

Eight C++14 compile-time tests exercise the production gate through exact timing boundaries, missing observations, sparse data, changed IDs, one-report latching/rearming, delayed fix readiness, stale data and `millis()` rollover. The same header supports older C++11 builds without compile-time evaluation. Eight Python tests cover legacy records, validated confirmed reports, rejected early/invalid messages and MGRS operator formatting. Both default and enabled-navigation sketch branches passed ESP32 4.0.0 source syntax checks. No radio delivery, hardware timing or target-position accuracy result is claimed.
