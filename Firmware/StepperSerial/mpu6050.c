#include "mpu6050.h"

#include <math.h>

/* ------------------------------------------------------------------ */
/* 软件 I2C：PA6 = SCL, PA7 = SDA（开漏 + 上拉）                       */
/* 直接写 BSRR/IDR，比 HAL 函数快，16 MHz 主频下也能跑到 ~80 kHz         */
/* ------------------------------------------------------------------ */
#define MPU_SCL_PIN   GPIO_PIN_6
#define MPU_SDA_PIN   GPIO_PIN_7
#define MPU_GPIO      GPIOA

/* 半步延时；168 MHz 下 120 圈约 4 us，SCL 约 100 kHz。
 * 这个值和已实机验证的调平版本一致——主频改到 168 MHz 后必须用这个数。 */
#define I2C_DELAY_LOOPS   120U

#define SCL_H()   (MPU_GPIO->BSRR = (uint32_t)MPU_SCL_PIN)
#define SCL_L()   (MPU_GPIO->BSRR = (uint32_t)MPU_SCL_PIN << 16U)
#define SDA_H()   (MPU_GPIO->BSRR = (uint32_t)MPU_SDA_PIN)
#define SDA_L()   (MPU_GPIO->BSRR = (uint32_t)MPU_SDA_PIN << 16U)
#define SDA_READ() (((MPU_GPIO->IDR & MPU_SDA_PIN) != 0U) ? 1U : 0U)
#define SCL_READ() (((MPU_GPIO->IDR & MPU_SCL_PIN) != 0U) ? 1U : 0U)

#define MPU_ADDR_LOW   0x68U
#define MPU_ADDR_HIGH  0x69U

#define MPU_SMPLRT_DIV    0x19U
#define MPU_CONFIG        0x1AU
#define MPU_GYRO_CONFIG   0x1BU
#define MPU_ACCEL_CONFIG  0x1CU
#define MPU_ACCEL_XOUT_H  0x3BU
#define MPU_PWR_MGMT_1    0x6BU
#define MPU_WHO_AM_I      0x75U

static uint8_t  s_addr = MPU_ADDR_LOW;
static float    s_tilt = 0.0f;
static uint16_t s_fail = 0;
static bool     s_ready = false;

static void I2C_Delay(void)
{
  volatile uint32_t i = I2C_DELAY_LOOPS;
  while (i-- != 0U)
  {
  }
}

static void I2C_Start(void)
{
  SDA_H(); I2C_Delay();
  SCL_H(); I2C_Delay();
  SDA_L(); I2C_Delay();
  SCL_L(); I2C_Delay();
}

static void I2C_Stop(void)
{
  SDA_L(); I2C_Delay();
  SCL_H(); I2C_Delay();
  SDA_H(); I2C_Delay();
}

static uint8_t I2C_WaitAck(void)
{
  uint8_t t = 0U;

  SDA_H(); I2C_Delay();
  SCL_H(); I2C_Delay();
  while (SDA_READ())
  {
    if (++t > 250U)
    {
      SCL_L(); I2C_Delay();
      return 1U;
    }
  }
  SCL_L(); I2C_Delay();
  return 0U;
}

static void I2C_SendByte(uint8_t byte)
{
  uint8_t i;

  for (i = 0U; i < 8U; i++)
  {
    if ((byte & 0x80U) != 0U)
    {
      SDA_H();
    }
    else
    {
      SDA_L();
    }
    byte = (uint8_t)(byte << 1U);
    I2C_Delay();
    SCL_H(); I2C_Delay();
    SCL_L(); I2C_Delay();
  }
}

static uint8_t I2C_ReadByte(uint8_t ack)
{
  uint8_t i;
  uint8_t data = 0U;

  SDA_H();
  for (i = 0U; i < 8U; i++)
  {
    data = (uint8_t)(data << 1U);
    I2C_Delay();
    SCL_H(); I2C_Delay();
    if (SDA_READ())
    {
      data |= 0x01U;
    }
    SCL_L(); I2C_Delay();
  }

  if (ack != 0U)
  {
    SDA_L();
  }
  else
  {
    SDA_H();
  }
  I2C_Delay();
  SCL_H(); I2C_Delay();
  SCL_L(); I2C_Delay();
  SDA_H();
  return data;
}

/* 总线恢复：从机若在上一次传输中途被复位，会一直把 SDA 拉低，
 * 之后所有通信都失败。发 9 个时钟再补一个 STOP，把它放出来。 */
static void I2C_BusRecover(void)
{
  uint8_t i;

  SDA_H();
  for (i = 0U; i < 9U; i++)
  {
    SCL_L(); I2C_Delay();
    SCL_H(); I2C_Delay();
  }
  SDA_L(); I2C_Delay();
  SCL_H(); I2C_Delay();
  SDA_H(); I2C_Delay();
}

static void I2C_GpioConfigure(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();

  gpio.Pin = MPU_SCL_PIN | MPU_SDA_PIN;
  gpio.Mode = GPIO_MODE_OUTPUT_OD;
  gpio.Pull = GPIO_PULLUP;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(MPU_GPIO, &gpio);

  SCL_H();
  SDA_H();
}

static void I2C_GpioInit(void)
{
  I2C_GpioConfigure();
  I2C_BusRecover();
}

static bool WriteReg(uint8_t reg, uint8_t value)
{
  I2C_Start();
  I2C_SendByte((uint8_t)(s_addr << 1U));
  if (I2C_WaitAck()) { I2C_Stop(); return false; }
  I2C_SendByte(reg);
  if (I2C_WaitAck()) { I2C_Stop(); return false; }
  I2C_SendByte(value);
  if (I2C_WaitAck()) { I2C_Stop(); return false; }
  I2C_Stop();
  return true;
}

static bool ReadRegs(uint8_t reg, uint8_t *buf, uint8_t len)
{
  uint8_t i;

  I2C_Start();
  I2C_SendByte((uint8_t)(s_addr << 1U));
  if (I2C_WaitAck()) { I2C_Stop(); return false; }
  I2C_SendByte(reg);
  if (I2C_WaitAck()) { I2C_Stop(); return false; }

  I2C_Start();
  I2C_SendByte((uint8_t)((s_addr << 1U) | 0x01U));
  if (I2C_WaitAck()) { I2C_Stop(); return false; }

  for (i = 0U; i < len; i++)
  {
    buf[i] = I2C_ReadByte((i == (uint8_t)(len - 1U)) ? 0U : 1U);
  }

  I2C_Stop();
  return true;
}

void MPU6050_ScanBus(MPU6050_I2CScanResult_t *result)
{
  uint16_t address;

  if (result == NULL)
  {
    return;
  }

  result->checked = 0U;
  result->count = 0U;
  result->scl_high = false;
  result->sda_high = false;

  I2C_GpioConfigure();
  I2C_Delay();
  SCL_H();
  SDA_H();
  I2C_Delay();
  result->scl_high = (SCL_READ() != 0U);
  result->sda_high = (SDA_READ() != 0U);
  if (!result->scl_high || !result->sda_high)
  {
    return;
  }

  for (address = 0x08U; address <= 0x77U; address++)
  {
    uint8_t acknowledged;
    result->checked++;
    I2C_Start();
    I2C_SendByte((uint8_t)(address << 1U));
    acknowledged = (uint8_t)(I2C_WaitAck() == 0U);
    I2C_Stop();
    if (acknowledged != 0U)
    {
      result->addresses[result->count++] = (uint8_t)address;
    }
  }
}

static bool ProbeAt(uint8_t addr, uint8_t *id)
{
  uint8_t value = 0U;

  s_addr = addr;
  if (!ReadRegs(MPU_WHO_AM_I, &value, 1U))
  {
    return false;
  }
  /* 克隆片可能是 0x68/0x69/0x70/0x74；只排除明显无效的值 */
  if (value == 0x00U || value == 0xFFU)
  {
    return false;
  }

  *id = value;
  return true;
}

bool MPU6050_Init(uint8_t *whoami)
{
  uint8_t id = 0U;

  s_ready = false;
  s_fail = 0U;
  s_tilt = 0.0f;

  I2C_GpioInit();
  HAL_Delay(50U);

  if (!ProbeAt(MPU_ADDR_LOW, &id) && !ProbeAt(MPU_ADDR_HIGH, &id))
  {
    return false;
  }

  if (whoami != NULL)
  {
    *whoami = id;
  }

  if (!WriteReg(MPU_PWR_MGMT_1, 0x00U) ||
      !WriteReg(MPU_SMPLRT_DIV, 0x09U) ||
      !WriteReg(MPU_CONFIG, 0x03U) ||
      !WriteReg(MPU_ACCEL_CONFIG, 0x00U) ||
      !WriteReg(MPU_GYRO_CONFIG, 0x00U))
  {
    return false;
  }

  HAL_Delay(10U);
  s_ready = true;
  return true;
}

bool MPU6050_ReadAccel(float *ax, float *ay, float *az)
{
  uint8_t buf[6];
  int16_t rx;
  int16_t ry;
  int16_t rz;

  if (!s_ready || !ReadRegs(MPU_ACCEL_XOUT_H, buf, 6U))
  {
    return false;
  }

  rx = (int16_t)(((uint16_t)buf[0] << 8U) | (uint16_t)buf[1]);
  ry = (int16_t)(((uint16_t)buf[2] << 8U) | (uint16_t)buf[3]);
  rz = (int16_t)(((uint16_t)buf[4] << 8U) | (uint16_t)buf[5]);

  *ax = (float)rx / 16384.0f;
  *ay = (float)ry / 16384.0f;
  *az = (float)rz / 16384.0f;
  return true;
}

/*
 * 倾角（绕 Y 轴）：平台水平时 ax=0、az=1g。
 * 固定只用 X 分量——不要做"两轴取大者"，两轴数值接近时会来回切换导致输出跳变。
 */
float MPU6050_ReadTilt(void)
{
  float ax;
  float ay;
  float az;
  float mag;
  float ang;

  if (!MPU6050_ReadAccel(&ax, &ay, &az))
  {
    s_fail++;
    return s_tilt;
  }

  mag = sqrtf(ax * ax + ay * ay + az * az);
  if (mag < 0.5f || mag > 1.5f)
  {
    s_fail++;
    return s_tilt;
  }

  ang = atan2f(-ax, sqrtf(ay * ay + az * az)) * 57.2957795f;
  s_tilt = ang;
  s_fail = 0U;
  return s_tilt;
}

uint16_t MPU6050_FailCount(void)
{
  return s_fail;
}
