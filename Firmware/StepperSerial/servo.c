#include "servo.h"

extern TIM_HandleTypeDef htim10;

static float s_deg = SERVO_DEG_CENTER;

bool Servo_Init(void)
{
  if (htim10.Instance == NULL)
  {
    return false;
  }

  if (HAL_TIM_PWM_Start(&htim10, TIM_CHANNEL_1) != HAL_OK)
  {
    return false;
  }

  Servo_SetPulse(SERVO_PULSE_CENTER);
  s_deg = SERVO_DEG_CENTER;
  return true;
}

void Servo_SetPulse(uint16_t us)
{
  if (us < SERVO_PULSE_MIN)
  {
    us = SERVO_PULSE_MIN;
  }
  if (us > SERVO_PULSE_MAX)
  {
    us = SERVO_PULSE_MAX;
  }

  __HAL_TIM_SET_COMPARE(&htim10, TIM_CHANNEL_1, (uint32_t)us);
}

float Servo_SetDeg(float deg)
{
  float span;

  if (deg < SERVO_DEG_MIN)
  {
    deg = SERVO_DEG_MIN;
  }
  if (deg > SERVO_DEG_MAX)
  {
    deg = SERVO_DEG_MAX;
  }

  span = (float)(SERVO_PULSE_MAX - SERVO_PULSE_MIN);
  Servo_SetPulse((uint16_t)((float)SERVO_PULSE_MIN +
                            deg * span / SERVO_DEG_MAX));

  s_deg = deg;
  return s_deg;
}

float Servo_GetDeg(void)
{
  return s_deg;
}
