// Compile-time regression checks against the production geometry/control helpers.
// Run with a C++11 compiler and -fsyntax-only; no board or upload is needed.
#include "../firmware/camera_bench/camera_geometry.h"

using camera::Box;

constexpr Box centered(1, 160, 120, 80, 100);
constexpr Box oddWidth(1, 160, 120, 81, 101);
static_assert(camera::left(centered) == 120.0f, "Box left edge must use pixel width");
static_assert(camera::right(centered) == 200.0f, "Box right edge must use pixel width");
static_assert(camera::top(centered) == 70.0f, "Box top edge must use pixel height");
static_assert(camera::bottom(centered) == 170.0f, "Box bottom must use pixel height");
static_assert(camera::left(oddWidth) == 119.5f, "Odd box widths must retain half pixels");
static_assert((camera::left(oddWidth) + camera::right(oddWidth)) * 0.5f == 160.0f,
              "Center must not drift for odd box widths");
static_assert(camera::area(centered) == 8000, "Area is width times height, in square pixels");
static_assert(camera::valid(centered, 6), "Normal learned box must be accepted");
static_assert(!camera::valid(Box(0, 160, 120, 80, 100), 6), "Reject unlearned ID zero");
static_assert(!camera::valid(Box(1, 160, 120, 0, 100), 6), "Reject zero-width data");
static_assert(!camera::valid(Box(1, 160, 120, -1, 100), 6), "Reject negative box sizes");
static_assert(!camera::valid(Box(1, 320, 120, 80, 100), 6), "Reject out-of-image centers");
static_assert(!camera::valid(Box(1, 160, 240, 80, 100), 6), "Reject out-of-image y centers");
static_assert(!camera::valid(Box(1, 160, 120, 5, 100), 6), "Reject tiny noise boxes");
static_assert(camera::fullyVisible(centered), "Centered normal box has usable height");
static_assert(!camera::fullyVisible(Box(1, 20, 120, 40, 100)), "No range from clipped box");
static_assert(!camera::fullyVisible(Box(1, 160, 220, 80, 40)), "No range from bottom clipping");

constexpr Box nearby(1, 175, 120, 80, 100);
constexpr Box largerElsewhere(1, 220, 120, 120, 150);
static_assert(camera::canAssociate(nearby, centered, 80), "Keep a nearby same-ID box");
static_assert(!camera::canAssociate(Box(2, 160, 120, 80, 100), centered, 80),
              "Never associate another learned ID");
static_assert(!camera::canAssociate(Box(1, 250, 120, 80, 100), centered, 80),
              "Reject a sudden distant same-ID candidate");
static_assert(!camera::canAssociate(Box(1, 160, 120, 10, 10), centered, 80),
              "Reject a sudden incompatible size");
static_assert(camera::selectionScore(largerElsewhere, false, centered) <
                  camera::selectionScore(nearby, false, centered),
              "Acquire the largest eligible box");
static_assert(camera::selectionScore(nearby, true, centered) <
                  camera::selectionScore(largerElsewhere, true, centered),
              "An established lock must prefer continuity over a larger distractor");

static_assert(camera::trackingPulse(1500, 80, 15, -1, 3, 1300, 1700) == 1497,
              "Right-side target must use exactly minus 3 us for direction -1");
static_assert(camera::trackingPulse(1500, -80, 15, -1, 3, 1300, 1700) == 1503,
              "Left-side target must use exactly plus 3 us for direction -1");
static_assert(camera::trackingPulse(1500, 1000, 15, -1, 3, 1300, 1700) == 1497,
              "Large pixel errors must not increase the fixed 3 us increment");
static_assert(camera::trackingPulse(1500, 15, 15, -1, 3, 1300, 1700) == 1500,
              "Positive deadband boundary must hold");
static_assert(camera::trackingPulse(1500, -15, 15, -1, 3, 1300, 1700) == 1500,
              "Negative deadband boundary must hold");
static_assert(camera::trackingPulse(1500, 80, 15, 1, 3, 1300, 1700) == 1503,
              "Mounting direction reversal must reverse the command");
static_assert(camera::trackingPulse(1301, 80, 15, -1, 3, 1300, 1700) == 1300,
              "Final step must clamp to the minimum");
static_assert(camera::trackingPulse(1699, -80, 15, -1, 3, 1300, 1700) == 1700,
              "Final step must clamp to the maximum");
static_assert(camera::smooth(100.0f, 200.0f, 0.25f) == 125.0f, "EMA must reduce frame jumps");

static_assert(camera::estimateRange(100, 80, 80) == 100, "Calibration distance must reproduce");
static_assert(camera::estimateRange(100, 80, 40) == 200, "Half the height means twice the range");
static_assert(camera::estimateRange(100, 80, 160) == 50, "Double height means half the range");
static_assert(camera::estimateRange(1, 80, 40) == 2, "Relative range needs no guessed centimeters");
static_assert(camera::estimateRange(0, 80, 40) == 0, "No fake range before calibration");
static_assert(camera::estimateRange(100, 0, 40) == 0, "Reject missing reference height");
static_assert(camera::estimateRange(100, 80, 0) == 0, "Do not divide by zero");
static_assert(camera::estimateRange(-100, 80, 40) == 0, "Reject negative reference distance");

// Settle at +/-15 px, then ignore small center jitter until error exceeds +/-22 px.
static_assert(!camera::shouldCorrect(0, false, 15, 22), "Centered target must remain idle");
static_assert(!camera::shouldCorrect(15, true, 15, 22), "Stop at the positive stop boundary");
static_assert(!camera::shouldCorrect(-15, true, 15, 22), "Stop at the negative stop boundary");
static_assert(camera::shouldCorrect(16, true, 15, 22), "Continue an active correction to the stop band");
static_assert(camera::shouldCorrect(-16, true, 15, 22), "Continue left-side correction to the stop band");
static_assert(!camera::shouldCorrect(16, false, 15, 22), "Do not restart for small positive jitter");
static_assert(!camera::shouldCorrect(-16, false, 15, 22), "Do not restart for small negative jitter");
static_assert(!camera::shouldCorrect(22, false, 15, 22), "Hold at the positive resume boundary");
static_assert(!camera::shouldCorrect(-22, false, 15, 22), "Hold at the negative resume boundary");
static_assert(camera::shouldCorrect(23, false, 15, 22), "Resume for a clear rightward move");
static_assert(camera::shouldCorrect(-23, false, 15, 22), "Resume for a clear leftward move");
