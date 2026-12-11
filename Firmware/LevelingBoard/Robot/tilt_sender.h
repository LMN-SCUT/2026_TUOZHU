#ifndef TILT_SENDER_H
#define TILT_SENDER_H
void TiltSender_Init(void);
void TiltSender_Sample(float angle, int valid);
void TiltSender_Process(void);
#endif
