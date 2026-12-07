/*
 * leveling.h — 云梯平台调平（Seek 寻平 + PI 闭环）
 *
 * 算法与控制参数移植自已实机验证的 StdPeriph 版本（2026-12-03 定稿）。
 * 与原版的区别：寻平过程改成非阻塞状态机，由 Leveling_Step() 每 20 ms 推进一步，
 * 不再用阻塞延时，避免卡住串口收发。
 */
#ifndef LEVELING_H
#define LEVELING_H

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum
{
  LEVELING_OFF = 0,
  LEVELING_SEEK,
  LEVELING_HOLD
} LevelingState_t;

/* 舵机回中位、初始化 MPU6050。返回 false 表示没找到传感器。 */
bool Leveling_Init(void);

/* 开始调平（先寻平再进闭环） */
bool Leveling_Start(void);

/* 停止：只停闭环，舵机保持当前位置 */
void Leveling_Stop(void);

/* 每 20 ms 调用一次 */
void Leveling_Step(void);

LevelingState_t Leveling_GetState(void);

/* 调试用：取走自上次调用以来 Leveling_Step 的实际执行次数 */
uint16_t Leveling_TakeStepCount(void);
float Leveling_GetAngle(void);      /* 当前倾角（度） */
float Leveling_GetServoDeg(void);   /* 当前舵机指令（度） */

#endif
