/*
 * stepper_serial.h — 三轴步进串口控制（HAL 版）
 *
 * 由已验证的 StdPeriph 版本（stepper_ctrl.c）移植而来，
 * 逻辑与 PROTOCOL.md 完全一致，可直接替换 CloudLadder 工程里的
 * stepper_control.c + serial_control.c。
 *
 * 依赖：main.h 中的 STEP_/DIR_ 引脚定义，以及一个已初始化的 huart2。
 */
#ifndef STEPPER_SERIAL_H
#define STEPPER_SERIAL_H

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

#define STEPPER_AXIS_COUNT      3U
#define STEPPER_AXIS_ELEVATION  1U
#define STEPPER_AXIS_EXTENSION  2U
#define STEPPER_AXIS_REEL       3U

/* 协议接受 ±5000，实际执行削到这个值。
 * 上限由脉冲生成方式决定：一个脉冲占 2 个 tick，10 kHz -> 5000 步/秒。
 * 8 细分下 5000 步/秒 ≈ 187 转/分；3 转/秒 = 4800 步/秒，正好在范围内。 */
#define STEPPER_RATE_SAFE_MAX   5000
/* 点动自检速度（步/秒） */
#define STEPPER_JOG_RATE        100
/* 加速度（步/秒²）：0->4800 约需 0.24 秒 */
#define STEPPER_ACCEL           20000
/* REMOTE 模式下多久收不到 CTRL 就自动停车（毫秒） */
#define STEPPER_TIMEOUT_MS      500U
/* 单帧最大长度 */
#define STEPPER_LINE_MAX        80U

typedef enum
{
  STEPPER_MODE_IDLE = 0,
  STEPPER_MODE_REMOTE,
  STEPPER_MODE_VISION
} StepperMode_t;

/* 初始化引脚、TIM6（10 kHz）和命令缓冲 */
void StepperSerial_Init(void);

/* 10 kHz 定时器中断里调用 */
void StepperSerial_Tick10kHz(void);

/* 串口每收到一个字节调用一次（中断或轮询均可） */
void StepperSerial_FeedByte(uint8_t byte);

/* 主循环里反复调用：解析命令、处理遥控超时、周期上报心跳 */
void StepperSerial_Process(void);

/* 查询 */
StepperMode_t StepperSerial_GetMode(void);
const char *StepperSerial_GetModeName(void);
int32_t StepperSerial_GetPosition(uint8_t axis);
bool StepperSerial_IsJogging(void);
bool StepperSerial_IsMoving(void);

/* TARGET 命令设置过的显示目标；未设置过返回 false */
bool StepperSerial_GetTarget(int32_t *height_mm, int32_t *span_mm);

/* 外部控制接口（不经过串口时可直接调用） */
bool StepperSerial_SetSpeeds(int16_t elevation_steps_s,
                             int16_t extension_steps_s,
                             int16_t reel_steps_s);
bool StepperSerial_Jog(uint8_t axis, int32_t steps);
void StepperSerial_Stop(void);

#endif
