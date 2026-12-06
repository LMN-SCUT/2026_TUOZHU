/*
 * mpu6050.h — MPU6050 驱动（硬件 I2C2：PB10=SCL, PB11=SDA）
 *
 * 与 OLED 共用硬件 I2C2；设备地址由 AD0 引脚决定，默认接地为 0x68。
 *
 * 注意：这块板配的是克隆片，WHO_AM_I 实测可能是 0x74 而不是 0x68。
 * 因此探测时不校验具体 ID，只要 I2C 有应答且读回值不是 0x00/0xFF 就认。
 */
#ifndef MPU6050_H
#define MPU6050_H

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct
{
  uint8_t reg;
  uint8_t hal_status;
  uint32_t hal_error;
} MPU6050_I2cError_t;

/* 探测并初始化。成功返回 true，*whoami 带回 WHO_AM_I 原始值。 */
bool MPU6050_Init(uint8_t *whoami);

/* 读加速度（单位 g）。返回 false 表示 I2C 读失败。 */
bool MPU6050_ReadAccel(float *ax, float *ay, float *az);

/* 最近一次读到的倾角（绕 Y 轴，单位度）。读失败时保持上一次的值。 */
float MPU6050_ReadTilt(void);

/* 连续失败次数，用于故障保护 */
uint16_t MPU6050_FailCount(void);

/* Last failed HAL I2C register transaction; zeroed at MPU6050_Init(). */
void MPU6050_GetLastI2cError(MPU6050_I2cError_t *error);

#endif
