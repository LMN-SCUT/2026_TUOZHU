#ifndef TILT_LINK_H
#define TILT_LINK_H
#include "main.h"
#include <stdbool.h>
void TiltLink_Init(void);
void TiltLink_Process(void);
bool TiltLink_Reset(uint32_t token);
#endif
