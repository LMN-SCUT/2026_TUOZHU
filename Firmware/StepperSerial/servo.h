/*
 * servo.h — S5 舵机（PB8 / TIM10_CH1）驱动
 *
 * TIM10 由 CubeMX 的 MX_TIM10_Init() 配成 50 Hz、1 µs 分辨率，
 * 本模块只负责启动 PWM 并修改比较值（= 脉宽微秒数）。
 *
 * 角度约定：0~180°，中位 90° ↔ 1500 µs，与标准舵机一致。
 */
#ifndef SERVO_H
#define SERVO_H

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

#define SERVO_DEG_MIN     0.0f
#define SERVO_DEG_MAX     180.0f
#define SERVO_DEG_CENTER  90.0f

#define SERVO_PULSE_MIN   500U
#define SERVO_PULSE_MAX   2500U
#define SERVO_PULSE_CENTER 1500U

/* 启动 PWM（TIM10 必须已经被 MX_TIM10_Init 初始化过） */
bool Servo_Init(void);

/* 设置角度，自动削顶到 0~180。返回实际生效的角度。 */
float Servo_SetDeg(float deg);

/* 直接设脉宽（微秒），调试用 */
void Servo_SetPulse(uint16_t us);

float Servo_GetDeg(void);

#endif
