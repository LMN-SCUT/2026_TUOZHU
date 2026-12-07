/*
 * stepper_serial.c — 三轴步进串口控制（HAL 版）
 *
 * 移植自已实机验证的 StdPeriph 版本 stepper_ctrl.c：
 *   - TIM6 20 kHz 中断，整数累加器发脉冲（无浮点）
 *   - 1500 步/秒² 速度斜坡
 *   - 单轴互锁（命令层拒绝 + 中断层二次拦截）
 *   - 点动自检（TEST），点动期间遥控超时不会打断
 *   - 500 ms 遥控看门狗
 */
#include "stepper_serial.h"
#if !defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
#include "leveling.h"
#include "oled_display.h"
#endif
#include "mpu6050.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* APB1 timer clock 84 MHz; /84 = 1 MHz counter, Period 49 -> 20 kHz. */
#define STEP_TIMER_TICK_HZ  20000
#define STEP_PULSE_TICKS    1U

#define HEARTBEAT_ENABLE    1
/* 调平状态每秒上报一行（调试用，正式比赛可关） */
#define LEVEL_REPORT_ENABLE 1
#define I2C_SCAN_ADDRESS_COUNT 112U

typedef struct
{
  uint16_t checked;
  uint8_t count;
  uint8_t addresses[I2C_SCAN_ADDRESS_COUNT];
  bool scl_high;
  bool sda_high;
} I2cScanResult_t;

/* 20 kHz 中断里调用极频繁，直接写 BSRR，省掉 HAL 函数开销 */
static inline void PinSet(GPIO_TypeDef *port, uint16_t pin)
{
  port->BSRR = (uint32_t)pin;
}

static inline void PinReset(GPIO_TypeDef *port, uint16_t pin)
{
  port->BSRR = (uint32_t)pin << 16U;
}

typedef struct
{
  GPIO_TypeDef *step_port;
  uint16_t step_pin;
  GPIO_TypeDef *dir_port;
  uint16_t dir_pin;
  int16_t  cmd_vel;
  int16_t  cur_vel;
  int32_t  vfrac;
  int32_t  frac;
  volatile int32_t pos;
  volatile int32_t jog_left;
  uint8_t  pulse_ticks_remaining;
} StepperAxis_t;

extern UART_HandleTypeDef huart2;
extern I2C_HandleTypeDef hi2c2;

TIM_HandleTypeDef htim6;

static StepperAxis_t axes[STEPPER_AXIS_COUNT] = {
    {GPIOC, STEP_ELEVATION_Pin, GPIOC, DIR_ELEVATION_Pin, 0, 0, 0, 0, 0, 0, 0U},
    {GPIOC, STEP_EXTENSION_Pin, GPIOC, DIR_EXTENSION_Pin, 0, 0, 0, 0, 0, 0, 0U},
    {GPIOA, STEP_REEL_Pin, GPIOA, DIR_REEL_Pin, 0, 0, 0, 0, 0, 0, 0U}};

static volatile StepperMode_t stepper_mode = STEPPER_MODE_IDLE;
static volatile uint32_t last_ctrl_ms;
#if !defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
static volatile uint16_t last_seq;
static volatile bool seq_valid;
static char last_reply[32];
#endif

static char line_buf[STEPPER_LINE_MAX];
static uint8_t line_len;

static int32_t target_h_mm;
static int32_t target_d_mm;
static bool target_valid;
static volatile bool i2c_scan_requested;
static volatile bool i2c_scan_active;
#if defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
static volatile bool imu_read_requested;
extern void I2C_Diagnostic_ReinitBus(void);
#endif

/* ------------------------------------------------------------------ */
/* UART 发送                                                          */
/* ------------------------------------------------------------------ */
static void SendText(const char *text)
{
  uint16_t len = (uint16_t)strlen(text);
  if (len > 0U)
  {
    (void)HAL_UART_Transmit(&huart2, (uint8_t *)text, len, 50U);
  }
}

/* ------------------------------------------------------------------ */
/* 初始化                                                             */
/* ------------------------------------------------------------------ */
static void StepPinsInit(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;

  gpio.Pin = STEP_ELEVATION_Pin | DIR_ELEVATION_Pin |
             STEP_EXTENSION_Pin | DIR_EXTENSION_Pin;
  HAL_GPIO_Init(GPIOC, &gpio);

  gpio.Pin = STEP_REEL_Pin | DIR_REEL_Pin;
  HAL_GPIO_Init(GPIOA, &gpio);

  HAL_GPIO_WritePin(GPIOC, STEP_ELEVATION_Pin | STEP_EXTENSION_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOA, STEP_REEL_Pin, GPIO_PIN_RESET);
}

void StepperSerial_Init(void)
{
  uint8_t i;

  i2c_scan_requested = false;
  i2c_scan_active = false;
#if defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
  imu_read_requested = false;
#endif

  for (i = 0U; i < STEPPER_AXIS_COUNT; i++)
  {
    axes[i].cmd_vel = 0;
    axes[i].cur_vel = 0;
    axes[i].vfrac = 0;
    axes[i].frac = 0;
    axes[i].pos = 0;
    axes[i].jog_left = 0;
    axes[i].pulse_ticks_remaining = 0U;
  }

  StepPinsInit();

  __HAL_RCC_TIM6_CLK_ENABLE();
  htim6.Instance = TIM6;
  /* APB1=42 MHz -> TIM6 时钟 84 MHz；/84=1 MHz，Period 49 -> 20 kHz */
  htim6.Init.Prescaler = 83U;
  htim6.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim6.Init.Period = 49U;
  htim6.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim6) != HAL_OK)
  {
    Error_Handler();
  }

  HAL_NVIC_SetPriority(TIM6_DAC_IRQn, 6U, 0U);
  HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn);
  if (HAL_TIM_Base_Start_IT(&htim6) != HAL_OK)
  {
    Error_Handler();
  }

  line_len = 0U;
  stepper_mode = STEPPER_MODE_IDLE;
  last_ctrl_ms = HAL_GetTick();
#if !defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
  last_seq = 0U;
  seq_valid = false;
  last_reply[0] = '\0';
#endif
  target_h_mm = 0;
  target_d_mm = 0;
  target_valid = false;

  /* Diagnostic test builds keep the actuator inactive while scanning the buses. */
#if defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
  SendText("LEVEL,DISABLED\r\n");
#else
  /* 调平全自动：上电回中位 -> 初始化 MPU -> 直接开始寻平+闭环 */
  if (Leveling_Init())
  {
    (void)Leveling_Start();
    SendText("LEVEL,READY\r\n");
  }
  else
  {
    SendText("LEVEL,NO_IMU\r\n");
  }
#endif
}

/* ------------------------------------------------------------------ */
/* 运动控制                                                           */
/* ------------------------------------------------------------------ */
static int16_t ClampRate(int16_t rate)
{
  if (rate > STEPPER_RATE_SAFE_MAX)
  {
    return (int16_t)STEPPER_RATE_SAFE_MAX;
  }
  if (rate < -STEPPER_RATE_SAFE_MAX)
  {
    return (int16_t)-STEPPER_RATE_SAFE_MAX;
  }
  return rate;
}

bool StepperSerial_SetSpeeds(int16_t elevation_steps_s,
                             int16_t extension_steps_s,
                             int16_t reel_steps_s)
{
  int16_t speeds[STEPPER_AXIS_COUNT];
  uint8_t nonzero = 0U;
  uint8_t i;

  speeds[0] = ClampRate(elevation_steps_s);
  speeds[1] = ClampRate(extension_steps_s);
  speeds[2] = ClampRate(reel_steps_s);

  for (i = 0U; i < STEPPER_AXIS_COUNT; i++)
  {
    if (speeds[i] != 0)
    {
      nonzero++;
    }
  }

  /* 安全：同一时刻只允许一个轴动作 */
  if (nonzero > 1U)
  {
    StepperSerial_Stop();
    return false;
  }

  for (i = 0U; i < STEPPER_AXIS_COUNT; i++)
  {
    axes[i].cmd_vel = speeds[i];
    if (speeds[i] != 0)
    {
      axes[i].jog_left = 0; /* 速度控制接管，取消未完成的点动 */
    }
  }
  return true;
}

void StepperSerial_Stop(void)
{
  uint8_t i;

  for (i = 0U; i < STEPPER_AXIS_COUNT; i++)
  {
    axes[i].cmd_vel = 0;
    axes[i].jog_left = 0;
  }
}

bool StepperSerial_Jog(uint8_t axis, int32_t steps)
{
  StepperAxis_t *target;

  if (axis < 1U || axis > STEPPER_AXIS_COUNT || steps == 0)
  {
    return false;
  }

  StepperSerial_Stop();

  target = &axes[axis - 1U];
  target->jog_left = steps;
  target->cmd_vel = (steps > 0) ? (int16_t)STEPPER_JOG_RATE : (int16_t)-STEPPER_JOG_RATE;
  return true;
}

StepperMode_t StepperSerial_GetMode(void)
{
  return stepper_mode;
}

const char *StepperSerial_GetModeName(void)
{
  switch (stepper_mode)
  {
    case STEPPER_MODE_REMOTE:
      return "REMOTE";
    case STEPPER_MODE_VISION:
      return "VISION";
    case STEPPER_MODE_IDLE:
    default:
      return "IDLE";
  }
}

bool StepperSerial_GetTarget(int32_t *height_mm, int32_t *span_mm)
{
  if (!target_valid)
  {
    return false;
  }
  if (height_mm != NULL)
  {
    *height_mm = target_h_mm;
  }
  if (span_mm != NULL)
  {
    *span_mm = target_d_mm;
  }
  return true;
}

bool StepperSerial_IsMoving(void)
{
  uint8_t i;

  for (i = 0U; i < STEPPER_AXIS_COUNT; i++)
  {
    if (axes[i].cmd_vel != 0 || axes[i].cur_vel != 0)
    {
      return true;
    }
  }
  return false;
}

int32_t StepperSerial_GetPosition(uint8_t axis)
{
  if (axis < 1U || axis > STEPPER_AXIS_COUNT)
  {
    return 0;
  }
  return axes[axis - 1U].pos;
}

bool StepperSerial_IsJogging(void)
{
  uint8_t i;

  for (i = 0U; i < STEPPER_AXIS_COUNT; i++)
  {
    if (axes[i].jog_left != 0)
    {
      return true;
    }
  }
  return false;
}

/* ------------------------------------------------------------------ */
/* 20 kHz 中断                                                        */
/* ------------------------------------------------------------------ */
void StepperSerial_Tick20kHz(void)
{
  uint8_t i;

  /* 中断层二次拦截：多轴同时非零就全停 */
  {
    uint8_t nonzero = 0U;
    for (i = 0U; i < STEPPER_AXIS_COUNT; i++)
    {
      if (axes[i].cmd_vel != 0)
      {
        nonzero++;
      }
    }
    if (nonzero > 1U)
    {
      for (i = 0U; i < STEPPER_AXIS_COUNT; i++)
      {
        axes[i].cmd_vel = 0;
        axes[i].jog_left = 0;
      }
    }
  }

  for (i = 0U; i < STEPPER_AXIS_COUNT; i++)
  {
    StepperAxis_t *axis = &axes[i];
    int32_t speed;
    int32_t magnitude;

    /* 结束上一步的脉冲 */
    if (axis->pulse_ticks_remaining > 0U)
    {
      axis->pulse_ticks_remaining--;
      if (axis->pulse_ticks_remaining == 0U)
      {
        PinReset(axis->step_port, axis->step_pin);
      }
    }

    /* 速度斜坡 */
    if (axis->cur_vel != axis->cmd_vel)
    {
      axis->vfrac += STEPPER_ACCEL;
      if (axis->vfrac >= STEP_TIMER_TICK_HZ)
      {
        axis->vfrac -= STEP_TIMER_TICK_HZ;
        if (axis->cur_vel < axis->cmd_vel)
        {
          axis->cur_vel++;
        }
        else
        {
          axis->cur_vel--;
        }
      }
    }
    else
    {
      axis->vfrac = 0;
    }

    speed = axis->cur_vel;
    if (speed == 0)
    {
      axis->frac = 0;
      continue;
    }

    if (speed > 0)
    {
      PinSet(axis->dir_port, axis->dir_pin);
    }
    else
    {
      PinReset(axis->dir_port, axis->dir_pin);
    }

    magnitude = (speed > 0) ? speed : -speed;
    axis->frac += magnitude;

    if (axis->frac >= STEP_TIMER_TICK_HZ)
    {
      axis->frac -= STEP_TIMER_TICK_HZ;

      axis->pos += (speed > 0) ? 1 : -1;

      PinSet(axis->step_port, axis->step_pin);
      axis->pulse_ticks_remaining = STEP_PULSE_TICKS;

      if (axis->jog_left != 0)
      {
        if (axis->jog_left > 0)
        {
          axis->jog_left--;
        }
        else
        {
          axis->jog_left++;
        }

        if (axis->jog_left == 0)
        {
          axis->cmd_vel = 0;
        }
      }
    }
  }
}

/* 让 TIM6 中断回到本模块 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6)
  {
    StepperSerial_Tick20kHz();
  }
}

/* ------------------------------------------------------------------ */
/* 命令解析                                                           */
/* ------------------------------------------------------------------ */
static uint8_t Split(char *s, char **fields, uint8_t max_fields)
{
  uint8_t n = 0U;
  char *p = s;

  if (*p == '\0')
  {
    return 0U;
  }

  fields[n++] = p;
  while (*p != '\0' && n < max_fields)
  {
    if (*p == ',')
    {
      *p = '\0';
      fields[n++] = p + 1;
    }
    p++;
  }
  return n;
}

static bool ParseLong(const char *s, long *out)
{
  char *end = NULL;
  long v;

  if (s == NULL || *s == '\0')
  {
    return false;
  }

  v = strtol(s, &end, 10);
  if (end == s || *end != '\0')
  {
    return false;
  }

  *out = v;
  return true;
}

static void SetMode(StepperMode_t mode)
{
  stepper_mode = mode;
  StepperSerial_Stop();
}

static void HandleMode(char **f, uint8_t n)
{
  if (n != 2U)
  {
    SendText("NACK,MODE,BAD_FORMAT\r\n");
    return;
  }
#if defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
  if (strcmp(f[1], "REMOTE") == 0 || strcmp(f[1], "VISION") == 0)
  {
    SendText("NACK,MODE,I2C_SCAN_ONLY\r\n");
    return;
  }
#endif
  if (i2c_scan_active && strcmp(f[1], "IDLE") != 0)
  {
    SendText("NACK,MODE,I2C_SCAN_BUSY\r\n");
    return;
  }

  if (strcmp(f[1], "IDLE") == 0)
  {
    SetMode(STEPPER_MODE_IDLE);
    SendText("ACK,MODE,IDLE\r\n");
  }
  else if (strcmp(f[1], "REMOTE") == 0)
  {
    SetMode(STEPPER_MODE_REMOTE);
    last_ctrl_ms = HAL_GetTick();
    SendText("ACK,MODE,REMOTE\r\n");
  }
  else if (strcmp(f[1], "VISION") == 0)
  {
    SetMode(STEPPER_MODE_VISION);
    SendText("ACK,MODE,VISION\r\n");
  }
  else
  {
    SendText("NACK,MODE,UNKNOWN_MODE\r\n");
  }
}

static void HandleCtrl(char **f, uint8_t n)
{
#if defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
  (void)f;
  (void)n;
  SendText("NACK,CTRL,I2C_SCAN_ONLY\r\n");
#else
  long seq;
  long v1, v2, v3;
  char reply[32];

  if (n != 5U)
  {
    SendText("NACK,CTRL,BAD_FORMAT\r\n");
    return;
  }
  if (i2c_scan_active)
  {
    SendText("NACK,CTRL,I2C_SCAN_BUSY\r\n");
    return;
  }
  if (!ParseLong(f[1], &seq))
  {
    SendText("NACK,CTRL,BAD_FORMAT\r\n");
    return;
  }

  /* 序号去重：重复帧不重复执行，把上次的响应再发一遍 */
  if (seq_valid && (uint16_t)seq == last_seq && last_reply[0] != '\0')
  {
    SendText(last_reply);
    return;
  }

  if (stepper_mode != STEPPER_MODE_REMOTE)
  {
    (void)snprintf(reply, sizeof(reply), "NACK,%ld,NOT_REMOTE\r\n", seq);
    SendText(reply);
    return;
  }

  if (!ParseLong(f[2], &v1) || !ParseLong(f[3], &v2) || !ParseLong(f[4], &v3))
  {
    (void)snprintf(reply, sizeof(reply), "NACK,%ld,BAD_FORMAT\r\n", seq);
    SendText(reply);
    return;
  }

  if (v1 > STEPPER_RATE_SAFE_MAX || v1 < -STEPPER_RATE_SAFE_MAX ||
      v2 > STEPPER_RATE_SAFE_MAX || v2 < -STEPPER_RATE_SAFE_MAX ||
      v3 > STEPPER_RATE_SAFE_MAX || v3 < -STEPPER_RATE_SAFE_MAX)
  {
    (void)snprintf(reply, sizeof(reply), "NACK,%ld,RANGE\r\n", seq);
    SendText(reply);
    return;
  }

  if (!StepperSerial_SetSpeeds((int16_t)v1, (int16_t)v2, (int16_t)v3))
  {
    (void)snprintf(reply, sizeof(reply), "NACK,%ld,MULTI_AXIS\r\n", seq);
    SendText(reply);
    last_ctrl_ms = HAL_GetTick();
    return;
  }

  last_ctrl_ms = HAL_GetTick();
  last_seq = (uint16_t)seq;
  seq_valid = true;

  (void)snprintf(reply, sizeof(reply), "ACK,%ld,REMOTE\r\n", seq);
  (void)snprintf(last_reply, sizeof(last_reply), "%s", reply);
  SendText(reply);
#endif
}

static void HandleTest(char **f, uint8_t n)
{
#if defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
  (void)f;
  (void)n;
  SendText("NACK,TEST,I2C_SCAN_ONLY\r\n");
#else
  long seq, axis, steps;
  char reply[32];

  if (i2c_scan_active)
  {
    SendText("NACK,TEST,I2C_SCAN_BUSY\r\n");
    return;
  }

  if (n != 4U ||
      !ParseLong(f[1], &seq) ||
      !ParseLong(f[2], &axis) ||
      !ParseLong(f[3], &steps))
  {
    SendText("NACK,0,BAD_FORMAT\r\n");
    return;
  }

  if (axis < 1 || axis > 3 || steps == 0 || steps > 200000L)
  {
    (void)snprintf(reply, sizeof(reply), "NACK,%ld,RANGE\r\n", seq);
    SendText(reply);
    return;
  }

  (void)StepperSerial_Jog((uint8_t)axis, (int32_t)steps);

  (void)snprintf(reply, sizeof(reply), "ACK,%ld,JOG\r\n", seq);
  SendText(reply);
#endif
}

static void HandleStop(char **f, uint8_t n)
{
  long seq = 0;
  char reply[32];

  if (n >= 2U)
  {
    (void)ParseLong(f[1], &seq);
  }

  StepperSerial_Stop();
  stepper_mode = STEPPER_MODE_IDLE;

  (void)snprintf(reply, sizeof(reply), "ACK,%ld,STOPPED\r\n", seq);
  SendText(reply);
}

static void HandleStat(char **f, uint8_t n)
{
  long seq = 0;
  char reply[48];

  if (n >= 2U)
  {
    (void)ParseLong(f[1], &seq);
  }

  (void)snprintf(reply, sizeof(reply), "POS,%ld,%ld,%ld,%ld\r\n",
                 seq,
                 (long)axes[0].pos,
                 (long)axes[1].pos,
                 (long)axes[2].pos);
  SendText(reply);
}

static void HandleTarget(char **f, uint8_t n)
{
  long h, d;
  char reply[48];

  if (n != 3U || !ParseLong(f[1], &h) || !ParseLong(f[2], &d))
  {
    SendText("NACK,TARGET,BAD_FORMAT\r\n");
    return;
  }

  if (h < 0 || h > 1600 || d < 400 || d > 1400)
  {
    SendText("NACK,TARGET,RANGE\r\n");
    return;
  }

  target_h_mm = h;
  target_d_mm = d;
  target_valid = true;

  (void)snprintf(reply, sizeof(reply), "ACK,TARGET,%ld,%ld\r\n", h, d);
  SendText(reply);
}

static void HandleI2cScan(uint8_t n)
{
  if (n != 1U)
  {
    SendText("NACK,I2C_SCAN,BAD_FORMAT\r\n");
    return;
  }
  if (i2c_scan_requested || i2c_scan_active
#if defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
      || imu_read_requested
#endif
     )
  {
    SendText("NACK,I2C_SCAN,BUSY\r\n");
    return;
  }

  SetMode(STEPPER_MODE_IDLE);
  i2c_scan_requested = true;
  i2c_scan_active = true;
  SendText("ACK,I2C_SCAN,IDLE\r\n");
}

static void SendI2cScanResult(const char *bus_name,
                              const I2cScanResult_t *result)
{
  char response[96];
  uint8_t index;

  (void)snprintf(response, sizeof(response),
                 "I2C_RESULT,%s,TESTED=%u,COUNT=%u,LINES=%c%c\r\n",
                 bus_name,
                 (unsigned int)result->checked,
                 (unsigned int)result->count,
                 result->scl_high ? 'H' : 'L',
                 result->sda_high ? 'H' : 'L');
  SendText(response);

  for (index = 0U; index < result->count; index++)
  {
    (void)snprintf(response, sizeof(response), "I2C_DEVICE,%s,0x%02X\r\n",
                   bus_name, (unsigned int)result->addresses[index]);
    SendText(response);
  }
}

static void RunI2cScan(void)
{
  I2cScanResult_t result = {0};
  uint16_t address;

  i2c_scan_requested = false;
#if defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
  I2C_Diagnostic_ReinitBus();
#endif

  result.scl_high = (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_10) == GPIO_PIN_SET);
  result.sda_high = (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_11) == GPIO_PIN_SET);
  for (address = 0x08U; address <= 0x77U; address++)
  {
    result.checked++;
    if (HAL_I2C_IsDeviceReady(&hi2c2, (uint16_t)(address << 1U), 1U, 2U) == HAL_OK)
    {
      result.addresses[result.count++] = (uint8_t)address;
    }
  }
  SendI2cScanResult("I2C2_PB10_PB11", &result);
  SendText("I2C_SCAN,DONE\r\n");
  i2c_scan_active = false;
}

#if defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
static void HandleImuRead(uint8_t n)
{
  if (n != 1U)
  {
    SendText("NACK,IMU_READ,BAD_FORMAT\r\n");
    return;
  }
  if (i2c_scan_requested || i2c_scan_active || imu_read_requested)
  {
    SendText("NACK,IMU_READ,BUSY\r\n");
    return;
  }

  SetMode(STEPPER_MODE_IDLE);
  imu_read_requested = true;
  SendText("ACK,IMU_READ,IDLE\r\n");
}

static void ReportWhoAmIReadStability(void)
{
  uint8_t sample;
  uint8_t value;
  uint8_t ok_count = 0U;
  uint8_t id_74_count = 0U;
  uint8_t id_68_count = 0U;
  uint8_t id_00_count = 0U;
  uint8_t id_ff_count = 0U;
  uint8_t other_count = 0U;
  uint32_t error_or = 0U;
  char response[144];

  for (sample = 0U; sample < 10U; sample++)
  {
    I2C_Diagnostic_ReinitBus();
    value = 0xFFU;
    if (HAL_I2C_Mem_Read(&hi2c2,
                         (uint16_t)(0x68U << 1U),
                         0x75U,
                         I2C_MEMADD_SIZE_8BIT,
                         &value,
                         1U,
                         20U) == HAL_OK)
    {
      ok_count++;
      if (value == 0x74U)
      {
        id_74_count++;
      }
      else if (value == 0x68U)
      {
        id_68_count++;
      }
      else if (value == 0x00U)
      {
        id_00_count++;
      }
      else if (value == 0xFFU)
      {
        id_ff_count++;
      }
      else
      {
        other_count++;
      }
    }
    error_or |= hi2c2.ErrorCode;
    HAL_Delay(10U);
  }

  (void)snprintf(response, sizeof(response),
                 "IMU_PROBE,ADDR=0x68,HAL_OK=%u/10,ID_74=%u,ID_68=%u,ID_00=%u,ID_FF=%u,OTHER=%u,ERR_OR=0x%08lX\r\n",
                 (unsigned int)ok_count,
                 (unsigned int)id_74_count,
                 (unsigned int)id_68_count,
                 (unsigned int)id_00_count,
                 (unsigned int)id_ff_count,
                 (unsigned int)other_count,
                 (unsigned long)error_or);
  SendText(response);
}

static void RunImuRead(void)
{
  uint8_t whoami = 0U;
  uint8_t sample;
  MPU6050_I2cError_t i2c_error = {0};
  float ax, ay, az, tilt;
  char response[128];

  imu_read_requested = false;
  I2C_Diagnostic_ReinitBus();
  (void)snprintf(response, sizeof(response), "IMU_BUS,LINES=%c%c\r\n",
                 HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_10) == GPIO_PIN_SET ? 'H' : 'L',
                 HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_11) == GPIO_PIN_SET ? 'H' : 'L');
  SendText(response);
  if (!MPU6050_Init(&whoami))
  {
    MPU6050_GetLastI2cError(&i2c_error);
    (void)snprintf(response, sizeof(response),
                   "IMU_RESULT,INIT_FAIL,WHO_AM_I=0x%02X,REG=0x%02X,HAL=%u,ERR=0x%08lX\r\n",
                   (unsigned int)whoami,
                   (unsigned int)i2c_error.reg,
                   (unsigned int)i2c_error.hal_status,
                   (unsigned long)i2c_error.hal_error);
    SendText(response);
    ReportWhoAmIReadStability();
    return;
  }

  for (sample = 0U; sample < 5U; sample++)
  {
    if (!MPU6050_ReadAccel(&ax, &ay, &az))
    {
      (void)snprintf(response, sizeof(response),
                     "IMU_SAMPLE_FAIL,%u,ACCEL,I2C_ERROR=0x%08lX\r\n",
                     (unsigned int)(sample + 1U),
                     (unsigned long)hi2c2.ErrorCode);
      SendText(response);
      continue;
    }

    tilt = MPU6050_ReadTilt();
    if (MPU6050_FailCount() != 0U)
    {
      (void)snprintf(response, sizeof(response),
                     "IMU_SAMPLE_FAIL,%u,TILT,FAIL=%u,I2C_ERROR=0x%08lX\r\n",
                     (unsigned int)(sample + 1U),
                     (unsigned int)MPU6050_FailCount(),
                     (unsigned long)hi2c2.ErrorCode);
      SendText(response);
      continue;
    }

    (void)snprintf(response, sizeof(response),
                   "IMU_DATA,%u,WHO_AM_I=0x%02X,AX_MG=%ld,AY_MG=%ld,AZ_MG=%ld,TILT_X10=%ld,FAIL=0\r\n",
                   (unsigned int)(sample + 1U),
                   (unsigned int)whoami,
                   (long)(ax * 1000.0f),
                   (long)(ay * 1000.0f),
                   (long)(az * 1000.0f),
                   (long)(tilt * 10.0f));
    SendText(response);
    HAL_Delay(100U);
  }
  SendText("IMU_RESULT,SAMPLES_DONE\r\n");
}
#endif

static void DispatchLine(char *line)
{
  char *fields[6];
  uint8_t n = Split(line, fields, (uint8_t)(sizeof(fields) / sizeof(fields[0])));

  if (n == 0U)
  {
    SendText("NACK,FRAME,BAD_FORMAT\r\n");
    return;
  }

  if (strcmp(fields[0], "MODE") == 0)
  {
    HandleMode(fields, n);
  }
  else if (strcmp(fields[0], "CTRL") == 0)
  {
    HandleCtrl(fields, n);
  }
  else if (strcmp(fields[0], "TEST") == 0)
  {
    HandleTest(fields, n);
  }
  else if (strcmp(fields[0], "STOP") == 0)
  {
    HandleStop(fields, n);
  }
  else if (strcmp(fields[0], "STAT") == 0)
  {
    HandleStat(fields, n);
  }
  else if (strcmp(fields[0], "TARGET") == 0)
  {
    HandleTarget(fields, n);
  }
  else if (strcmp(fields[0], "I2C_SCAN") == 0)
  {
    HandleI2cScan(n);
  }
#if defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
  else if (strcmp(fields[0], "IMU_READ") == 0)
  {
    HandleImuRead(n);
  }
#endif
  else
  {
    SendText("NACK,FRAME,UNKNOWN_CMD\r\n");
  }
}

void StepperSerial_FeedByte(uint8_t byte)
{
  if (byte == '\r')
  {
    return;
  }

  if (byte == '\n')
  {
    if (line_len > 0U)
    {
      line_buf[line_len] = '\0';
      DispatchLine(line_buf);
    }
    line_len = 0U;
    return;
  }

  if (line_len < (STEPPER_LINE_MAX - 1U))
  {
    line_buf[line_len++] = (char)byte;
  }
  else
  {
    /* 超长帧丢弃 */
    line_len = 0U;
    SendText("NACK,FRAME,TOO_LONG\r\n");
  }
}

void StepperSerial_Process(void)
{
  uint32_t now = HAL_GetTick();
  static uint32_t last_hb_ms;
#if !defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
  static uint32_t last_level_ms;
  static uint32_t last_lv_ms;
#endif

  if (i2c_scan_requested)
  {
    RunI2cScan();
  }
#if defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
  if (imu_read_requested)
  {
    RunImuRead();
  }
#endif

#if !defined(STEPPER_SERIAL_I2C_SCAN_ONLY)
  /* 调平闭环：20 ms 一步，与舵机 50 Hz PWM 对齐，全自动运行 */
  if ((now - last_level_ms) >= 20U)
  {
    last_level_ms = now;
    Leveling_Step();

    /* 把倾角送到 OLED 的 TILT 行（单位 0.1°）。传感器连续失败时置无效。 */
    OledDisplay_SetTiltTenths((int16_t)(Leveling_GetAngle() * 10.0f),
                              (MPU6050_FailCount() <= 3U));
  }

#if LEVEL_REPORT_ENABLE
  if ((now - last_lv_ms) >= 1000U)
  {
    char lv[64];
    last_lv_ms = now;
    (void)snprintf(lv, sizeof(lv), "LV,%d,%d,%d,%d,%d\r\n",
                   (int)(Leveling_GetAngle() * 10.0f),
                   (int)(Leveling_GetServoDeg() * 10.0f),
                   (int)Leveling_GetState(),
                   (int)MPU6050_FailCount(),
                   (int)Leveling_TakeStepCount());
    SendText(lv);
  }
#endif
#endif

  /* 遥控看门狗：点动进行中不打断 */
  if (stepper_mode == STEPPER_MODE_REMOTE &&
      (now - last_ctrl_ms) > STEPPER_TIMEOUT_MS)
  {
    if (StepperSerial_IsJogging())
    {
      last_ctrl_ms = now;   /* 点动自带步数，给它续命 */
    }
    else
    {
      StepperSerial_Stop();
      stepper_mode = STEPPER_MODE_IDLE;
      SendText("STATE,IDLE,TIMEOUT\r\n");
    }
  }

#if HEARTBEAT_ENABLE
  if ((now - last_hb_ms) >= 1000U)
  {
    char hb[80];
    last_hb_ms = now;
    (void)snprintf(hb, sizeof(hb), "HB,%d,%d,%d,%ld,%ld,%ld,m%d,T%ld,%ld\r\n",
                   (int)axes[0].cur_vel, (int)axes[1].cur_vel, (int)axes[2].cur_vel,
                   (long)axes[0].pos, (long)axes[1].pos, (long)axes[2].pos,
                   (int)stepper_mode, (long)target_h_mm, (long)target_d_mm);
    SendText(hb);
  }
#endif
}
