/*
 * stepper_serial.h — 三轴步进串口控制（HAL 版）
 *
 * HAL 三轴步进串口参考模块。主线 CloudLadder 控制协议见仓库根目录
 * communication_protocols.md；本模块与主线工程分开构建。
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

/* 协议和脉冲输出上限 ±10000 steps/s：20 kHz tick，每个脉冲占两个 tick。 */
#define STEPPER_RATE_SAFE_MAX   10000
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

/* 初始化引脚、TIM6（20 kHz）和命令缓冲 */
void StepperSerial_Init(void);

/* 20 kHz 定时器中断里调用 */
void StepperSerial_Tick20kHz(void);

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
