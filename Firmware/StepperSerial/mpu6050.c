#include "mpu6050.h"

#include <math.h>

/* MPU6050 and OLED share the hardware I2C2 bus on PB10/PB11. */
extern I2C_HandleTypeDef hi2c2;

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
static MPU6050_I2cError_t s_i2c_error;

static void RecordI2cError(uint8_t reg, HAL_StatusTypeDef status)
{
  if (status != HAL_OK)
  {
    s_i2c_error.reg = reg;
    s_i2c_error.hal_status = (uint8_t)status;
    s_i2c_error.hal_error = hi2c2.ErrorCode;
  }
}

static bool WriteReg(uint8_t reg, uint8_t value)
{
  HAL_StatusTypeDef status = HAL_I2C_Mem_Write(&hi2c2,
                                               (uint16_t)(s_addr << 1U),
                                               reg,
                                               I2C_MEMADD_SIZE_8BIT,
                                               &value,
                                               1U,
                                               50U);
  RecordI2cError(reg, status);
  return status == HAL_OK;
}

static bool ReadRegs(uint8_t reg, uint8_t *buf, uint8_t len)
{
  if (buf == NULL || len == 0U)
  {
    return false;
  }

  HAL_StatusTypeDef status = HAL_I2C_Mem_Read(&hi2c2,
                                              (uint16_t)(s_addr << 1U),
                                              reg,
                                              I2C_MEMADD_SIZE_8BIT,
                                              buf,
                                              len,
                                              50U);
  RecordI2cError(reg, status);
  return status == HAL_OK;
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
  s_i2c_error.reg = 0U;
  s_i2c_error.hal_status = (uint8_t)HAL_OK;
  s_i2c_error.hal_error = HAL_I2C_ERROR_NONE;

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

void MPU6050_GetLastI2cError(MPU6050_I2cError_t *error)
{
  if (error != NULL)
  {
    *error = s_i2c_error;
  }
}
