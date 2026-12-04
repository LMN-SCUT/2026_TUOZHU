#ifndef STEPPER_CONTROL_H
#define STEPPER_CONTROL_H

#include "main.h"
#include <stdbool.h>

void StepperControl_Init(void);
void StepperControl_SetSpeeds(int16_t elevation_steps_s,
                              int16_t extension_steps_s,
                              int16_t reel_steps_s);
void StepperControl_Stop(void);
void StepperControl_Tick(void);
bool StepperControl_IsMoving(void);

#endif
