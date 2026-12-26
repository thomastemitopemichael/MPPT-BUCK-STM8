// Serial commands (9600 baud, end each line with Enter) and the periodic telemetry line.
#ifndef COMMANDS_H
#define COMMANDS_H

void commands_task(void);
void telemetry_task(void);

#endif
