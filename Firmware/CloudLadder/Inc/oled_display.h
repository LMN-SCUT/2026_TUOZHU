#ifndef OLED_DISPLAY_H
#define OLED_DISPLAY_H

#include "main.h"
#include <stdbool.h>

bool OledDisplay_Init(void);
void OledDisplay_Process(void);
/* Angle is in 0.1-degree units; pass valid=false until sensor data is connected. */
void OledDisplay_SetTiltTenths(int16_t tilt_tenths_deg, bool valid);
bool OledDisplay_IsReady(void);

#endif
