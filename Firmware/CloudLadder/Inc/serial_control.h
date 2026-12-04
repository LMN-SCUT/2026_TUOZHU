#ifndef SERIAL_CONTROL_H
#define SERIAL_CONTROL_H

#include "main.h"
#include <stdbool.h>

void SerialControl_Init(void);
void SerialControl_Process(void);
bool SerialControl_GetTargetPosition(uint16_t *height_mm, uint16_t *span_mm);
const char *SerialControl_GetModeName(void);
bool SerialControl_IsIdle(void);
bool SerialControl_IsRemote(void);

#endif
