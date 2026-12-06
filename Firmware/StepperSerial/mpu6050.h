/*
 * mpu6050.h — MPU6050 驱动（软件 I2C：PA6=SCL, PA7=SDA）
 *
 * 与已实机验证的调平版本一致：软件 I2C、独立于 OLED 的 PA6/PA7 总线，
 * 避免刷屏时打断姿态采样。
 *
 * 注意：这块板配的是克隆片，WHO_AM_I 实测可能是 0x74 而不是 0x68。
 * 因此探测时不校验具体 ID，只要 I2C 有应答且读回值不是 0x00/0xFF 就认。
 */
#ifndef MPU6050_H
#define MPU6050_H

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

#define MPU6050_I2C_SCAN_ADDRESS_COUNT 112U

typedef struct
{
  uint16_t checked;
  uint8_t count;
  uint8_t addresses[MPU6050_I2C_SCAN_ADDRESS_COUNT];
  bool scl_high;
  bool sda_high;
} MPU6050_I2CScanResult_t;

/* 探测并初始化。成功返回 true，*whoami 带回 WHO_AM_I 原始值。 */
bool MPU6050_Init(uint8_t *whoami);

/* 读加速度（单位 g）。返回 false 表示 I2C 读失败。 */
bool MPU6050_ReadAccel(float *ax, float *ay, float *az);

/* 最近一次读到的倾角（绕 Y 轴，单位度）。读失败时保持上一次的值。 */
float MPU6050_ReadTilt(void);

/* 连续失败次数，用于故障保护 */
uint16_t MPU6050_FailCount(void);

/* Scan PA6/PA7 without bus recovery so a stuck line remains observable. */
void MPU6050_ScanBus(MPU6050_I2CScanResult_t *result);

#endif
