#ifndef STEPPER_CONTROL_H
#define STEPPER_CONTROL_H

#include "main.h"

void StepperControl_Init(void);
void StepperControl_SetSpeeds(int16_t axis1_steps_s,
                              int16_t axis2_steps_s,
                              int16_t axis3_steps_s);
void StepperControl_Stop(void);
void StepperControl_Tick(void);

#endif
