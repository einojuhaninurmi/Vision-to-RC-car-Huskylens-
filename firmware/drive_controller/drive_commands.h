#ifndef ROBOT_DRIVE_COMMANDS_H
#define ROBOT_DRIVE_COMMANDS_H
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>

struct DriveCommand {
  int direction = 0;
  int leftSpeed = 0;
  int rightSpeed = 0;
  int steeringAngle = 75;
};

inline bool parseDriveCommand(const char* text, DriveCommand& command) {
  const long minimum[] = {-1, 0, 0, 0};
  const long maximum[] = {1, 255, 255, 180};
  long values[4];
  for (int i = 0; i < 4; ++i) {
    while (isspace(static_cast<unsigned char>(*text))) ++text;
    if (*text == '\0') return false;
    char* end = nullptr;
    errno = 0;
    values[i] = strtol(text, &end, 10);
    if (end == text || errno == ERANGE || values[i] < minimum[i] || values[i] > maximum[i]) {
      return false;
    }
    text = end;
    while (isspace(static_cast<unsigned char>(*text))) ++text;
    if (i < 3) {
      if (*text++ != ',') return false;
    } else if (*text != '\0') {
      return false;
    }
  }
  command.direction = static_cast<int>(values[0]);
  command.leftSpeed = static_cast<int>(values[1]);
  command.rightSpeed = static_cast<int>(values[2]);
  command.steeringAngle = static_cast<int>(values[3]);
  return true;
}
#endif
