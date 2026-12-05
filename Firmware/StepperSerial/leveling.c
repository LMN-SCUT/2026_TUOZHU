#include "leveling.h"
#include "mpu6050.h"
#include "servo.h"

#include <math.h>

/* ---- 舵机 ---- */
#define CFG_CENTER          90.0f
#define CFG_SERVO_MIN       0.0f
#define CFG_SERVO_MAX       180.0f
#define CFG_DIR             1.0f    /* 越调越歪就改 -1 */

/* ---- PID（2026-12-03 实机验证值） ---- */
#define CFG_KP              0.35f
#define CFG_KI              0.35f
#define CFG_KD              0.02f
#define CFG_ERR_CLAMP       15.0f
#define CFG_OUT_MAX         80.0f
#define CFG_INTEG_MAX       400.0f
#define CFG_DEAD_BAND       0.5f
#define CFG_FILTER_ALPHA    0.40f
#define CFG_SLEW_MAX        2.5f
#define CFG_DT              0.020f
/* 闭环阶段单周期最大合理跳变（度）。超过就按坏点丢弃。
 * 平台在保持阶段不可能 20ms 内真转 5°，而一次坏采样会被滤波放大，
 * 推着舵机猛动，形成来回摆动。寻平阶段不做这个判断——那时平台是真在快动。 */
#define CFG_JUMP_MAX        5.0f

/* ---- 寻平 ---- */
#define CFG_SEEK_NEAR       1.0f
#define CFG_SEEK_STEP_FAST  3.0f
#define CFG_SEEK_STEP_MID   1.5f
#define CFG_SEEK_STEP_SLOW  0.6f
#define CFG_SEEK_MAX_CYCLE  600

static LevelingState_t s_state = LEVELING_OFF;
static float s_cmd = CFG_CENTER;
static float s_filt = 0.0f;
static float s_integ = 0.0f;
static float s_prev_err = 0.0f;
static float s_angle = 0.0f;
static uint16_t s_seek_n = 0;
static float s_seek_a = 0.0f;
static uint32_t s_last_ms = 0U;
static float    s_prev_raw = 0.0f;
static uint8_t  s_raw_valid = 0U;

static float Clampf(float v, float lo, float hi)
{
  if (v < lo)
  {
    return lo;
  }
  if (v > hi)
  {
    return hi;
  }
  return v;
}

bool Leveling_Init(void)
{
  uint8_t whoami = 0U;
  uint8_t i;

  s_state = LEVELING_OFF;
  s_cmd = CFG_CENTER;
  s_filt = 0.0f;
  s_integ = 0.0f;
  s_prev_err = 0.0f;
  s_angle = 0.0f;
  s_seek_n = 0U;
  s_seek_a = 0.0f;

  if (!Servo_Init())
  {
    return false;
  }

  Servo_SetDeg(CFG_CENTER);
  HAL_Delay(400U);

  if (!MPU6050_Init(&whoami))
  {
    return false;
  }

  /* 预热采样 */
  for (i = 0U; i < 10U; i++)
  {
    s_angle = MPU6050_ReadTilt();
    HAL_Delay(20U);
  }
  s_angle = MPU6050_ReadTilt();
  return true;
}

bool Leveling_Start(void)
{
  if (MPU6050_FailCount() > 3U)
  {
    return false;
  }
  s_seek_n = 0U;
  s_seek_a = 0.0f;
  s_integ = 0.0f;
  s_prev_err = 0.0f;
  s_last_ms = 0U;
  s_raw_valid = 0U;
  s_filt = MPU6050_ReadTilt();
  s_state = LEVELING_SEEK;
  return true;
}

void Leveling_Stop(void)
{
  s_state = LEVELING_OFF;
}

LevelingState_t Leveling_GetState(void)
{
  return s_state;
}

float Leveling_GetAngle(void)
{
  return s_angle;
}

float Leveling_GetServoDeg(void)
{
  return s_cmd;
}

/* 寻平一步：朝让 |倾角| 减小的方向走，越近越慢 */
static void SeekStep(void)
{
  float a;
  float step;

  a = 0.7f * s_seek_a + 0.3f * MPU6050_ReadTilt();
  s_seek_a = a;
  s_angle = a;

  if (s_seek_n > 8U && fabsf(a) < CFG_SEEK_NEAR)
  {
    /* 切闭环：积分承接当前位置，否则会被拉回中位 */
    float out0 = CFG_DIR * (s_cmd - CFG_CENTER);

    s_integ = Clampf(out0 / CFG_KI, -CFG_INTEG_MAX, CFG_INTEG_MAX);
    s_filt = a;
    s_prev_err = 0.0f;
    s_state = LEVELING_HOLD;
    return;
  }

  if (s_seek_n >= CFG_SEEK_MAX_CYCLE)
  {
    s_state = LEVELING_HOLD;
    s_integ = Clampf(CFG_DIR * (s_cmd - CFG_CENTER) / CFG_KI,
                     -CFG_INTEG_MAX, CFG_INTEG_MAX);
    s_filt = a;
    return;
  }

  if (fabsf(a) > 10.0f)
  {
    step = CFG_SEEK_STEP_FAST;
  }
  else if (fabsf(a) > 3.0f)
  {
    step = CFG_SEEK_STEP_MID;
  }
  else
  {
    step = CFG_SEEK_STEP_SLOW;
  }

  s_cmd = Clampf(s_cmd - CFG_DIR * ((a > 0.0f) ? 1.0f : -1.0f) * step,
                 CFG_SERVO_MIN, CFG_SERVO_MAX);
  Servo_SetDeg(s_cmd);
  s_seek_n++;
}

/* 闭环一步。dt 用实测时间，不再假设固定 20 ms：
 * 主循环里还有 OLED 刷新，实际周期会在 20~50 ms 之间波动，
 * 写死 dt 会让积分变慢、微分抖动，表现为慢速振荡。 */
static void HoldStep(float dt)
{
  float raw;
  float err;
  float e;
  float out = 0.0f;

  raw = MPU6050_ReadTilt();

  if (MPU6050_FailCount() > 3U)
  {
    /* 传感器失效：冻结输出，保持当前位置，避免拿过期数据一直积分 */
    return;
  }

  /* 单周期跳变过大按坏点丢弃，沿用上一次的值。
   * 否则一次坏采样会被滤波放大，推着舵机猛动，形成来回摆动。 */
  if (s_raw_valid != 0U && fabsf(raw - s_prev_raw) > CFG_JUMP_MAX)
  {
    raw = s_prev_raw;
  }
  else
  {
    s_prev_raw = raw;
    s_raw_valid = 1U;
  }

  s_angle = raw;

  s_filt = CFG_FILTER_ALPHA * raw + (1.0f - CFG_FILTER_ALPHA) * s_filt;
  err = 0.0f - s_filt;
  e = Clampf(err, -CFG_ERR_CLAMP, CFG_ERR_CLAMP);

  if (s_filt > CFG_DEAD_BAND || s_filt < -CFG_DEAD_BAND)
  {
    s_integ = Clampf(s_integ + e * dt, -CFG_INTEG_MAX, CFG_INTEG_MAX);
    out = Clampf(CFG_KP * e + CFG_KI * s_integ +
                 CFG_KD * (e - s_prev_err) / dt,
                 -CFG_OUT_MAX, CFG_OUT_MAX);
    s_prev_err = e;
  }

  {
    /* 速率限幅按原 20 ms 周期折算，保证不同周期下的实际速度一致 */
    float max_step = CFG_SLEW_MAX * (dt / CFG_DT);
    float want = CFG_CENTER + CFG_DIR * out;

    if (max_step < 0.5f)
    {
      max_step = 0.5f;
    }
    want = Clampf(want, s_cmd - max_step, s_cmd + max_step);
    s_cmd = want;
    Servo_SetDeg(s_cmd);
  }
}

void Leveling_Step(void)
{
  uint32_t now = HAL_GetTick();
  float dt;

  if (s_last_ms == 0U)
  {
    s_last_ms = now;
    return;
  }

  dt = (float)(now - s_last_ms) / 1000.0f;
  s_last_ms = now;

  /* 实测周期夹在 5~100 ms，避免异常值把 PID 算飞 */
  if (dt < 0.005f)
  {
    dt = 0.005f;
  }
  if (dt > 0.10f)
  {
    dt = 0.10f;
  }

  switch (s_state)
  {
    case LEVELING_SEEK:
      SeekStep();
      break;
    case LEVELING_HOLD:
      HoldStep(dt);
      break;
    case LEVELING_OFF:
    default:
      s_angle = MPU6050_ReadTilt();
      break;
  }
}
