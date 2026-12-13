#include <assert.h>
#include "../firmware/drive_controller/drive_commands.h"

int main() {
  DriveCommand command;
  assert(parseDriveCommand("1,200,120,75", command));
  assert(command.direction == 1 && command.leftSpeed == 200 &&
         command.rightSpeed == 120 && command.steeringAngle == 75);
  assert(parseDriveCommand("-1,255,255,180", command));
  assert(parseDriveCommand("0,0,0,75\r\n", command));
  const char* invalid[] = {
    "", "TGT,2,1,FIRST,1,1", "POS,1,,,,NO_GPS", "1,200,120", "1,200,120,75,1",
    "2,200,120,75", "1,-1,120,75", "1,256,120,75", "1,200,120,181",
    "1,200,120,75 trailing", "1,200,120,75.5", "1,200,,75",
    "9999999999999999999999999999999999999,0,0,75"
  };
  for (const char* text : invalid) assert(!parseDriveCommand(text, command));
  return 0;
}
