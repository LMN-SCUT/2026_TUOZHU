#include "stm32f4xx.h"
#include <stdio.h>
#include <math.h>

#include "ax_sys.h"
#include "ax_delay.h"
#include "ax_led.h"
#include "ax_uart1.h"
#include "ax_key.h"
#include "ax_servo.h"
#include "ax_eeprom.h"

/* ================================================================
 *  OpenCTR H60 —— 平台 PID 调平（零点存 EEPROM）
 *
 *  接线：
 *      MPU6050  VCC→3V3  GND→GND  SCL→PA6  SDA→PA7
 *      舵机     → S5 接口（S1~S4 通道有问题，用 S5）
 *      串口     → USB 调试口，115200
 *
 *  按键 KEY：
 *      短按（<1.5s）→ 切换 PID 参数档位
 *      长按（>1.5s）→ 重新标定零点并保存到 EEPROM
 *
 *  上电：优先读 EEPROM 里存的零点；没有则自动标定并存进去
 * ================================================================ */

#define MPU_SCL_PORT    GPIOA
#define MPU_SCL_PIN     GPIO_Pin_6
#define MPU_SDA_PORT    GPIOA
#define MPU_SDA_PIN     GPIO_Pin_7

#define SCL_H()     GPIO_SetBits(MPU_SCL_PORT, MPU_SCL_PIN)
#define SCL_L()     GPIO_ResetBits(MPU_SCL_PORT, MPU_SCL_PIN)
#define SDA_H()     GPIO_SetBits(MPU_SDA_PORT, MPU_SDA_PIN)
#define SDA_L()     GPIO_ResetBits(MPU_SDA_PORT, MPU_SDA_PIN)
#define SDA_READ()  GPIO_ReadInputDataBit(MPU_SDA_PORT, MPU_SDA_PIN)

#define MPU_SMPLRT_DIV      0x19
#define MPU_CONFIG          0x1A
#define MPU_GYRO_CONFIG     0x1B
#define MPU_ACCEL_CONFIG    0x1C
#define MPU_ACCEL_XOUT_H    0x3B
#define MPU_PWR_MGMT_1      0x6B
#define MPU_WHO_AM_I        0x75

#define KEY_DOWN()  (GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_1) == 0)

static u8 g_addr = 0x68;

/* ---------------- 参数档位 ---------------- */
typedef struct { float kp, ki, kd; } PID_Param_t;

static const PID_Param_t PARAM_TABLE[] =
{
    { 0.4f, 0.00f, 0.00f },
    { 0.6f, 0.00f, 0.00f },
    { 0.8f, 0.00f, 0.00f },
    { 0.8f, 0.00f, 0.15f },
    { 0.9f, 0.00f, 0.20f },
    { 0.9f, 0.05f, 0.20f },
    { 0.9f, 0.10f, 0.30f },
};
#define PARAM_NUM   (sizeof(PARAM_TABLE) / sizeof(PARAM_TABLE[0]))

#define SERVO_CENTER_DEG   90.0f
#define SERVO_DEG_MIN      50.0f
#define SERVO_DEG_MAX      130.0f
#define SERVO_DIR          -1.0f

#define OUT_MAX_DEG        40.0f
#define INTEG_MAX          20.0f
#define DEAD_BAND          0.5f
#define FILTER_ALPHA       0.25f
#define LOOP_MS            20

/* ---------------- 状态 ---------------- */
static float s_zero = 0.0f, s_filtered = 0.0f, s_out = 0.0f;
static float s_integ = 0.0f, s_prev_err = 0.0f;
static u8    s_idx = 1;
static float s_last_angle = 0.0f;

/* ================================================================
 *  EEPROM 存零点
 * ================================================================ */
static void Save_Zero(float z)
{
    u8 buf[5];
    union { float f; u8 b[4]; } u;

    u.f = z;
    buf[0] = 0x5A;
    buf[1] = u.b[0];
    buf[2] = u.b[1];
    buf[3] = u.b[2];
    buf[4] = u.b[3];

    AX_EEPROM_Write(0, buf, 5);
}

static u8 Load_Zero(float *z)
{
    u8 buf[5];
    union { float f; u8 b[4]; } u;

    AX_EEPROM_Read(0, buf, 5);
    if (buf[0] != 0x5A) return 0;

    u.b[0] = buf[1];
    u.b[1] = buf[2];
    u.b[2] = buf[3];
    u.b[3] = buf[4];

    if (u.f < -90.0f || u.f > 90.0f) return 0;

    *z = u.f;
    return 1;
}

/* ================================================================
 *  软件 I2C
 * ================================================================ */
static void I2C_Delay(void)
{
    volatile u16 i = 120;
    while (i--);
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

static u8 I2C_WaitAck(void)
{
    u8 t = 0;

    SDA_H(); I2C_Delay();
    SCL_H(); I2C_Delay();
    while (SDA_READ())
    {
        if (++t > 250) { SCL_L(); I2C_Delay(); return 1; }
    }
    SCL_L(); I2C_Delay();
    return 0;
}

static void I2C_SendByte(u8 byte)
{
    u8 i;
    for (i = 0; i < 8; i++)
    {
        if (byte & 0x80) SDA_H(); else SDA_L();
        byte <<= 1;
        I2C_Delay();
        SCL_H(); I2C_Delay();
        SCL_L(); I2C_Delay();
    }
}

static u8 I2C_ReadByte(u8 ack)
{
    u8 i, data = 0;

    SDA_H();
    for (i = 0; i < 8; i++)
    {
        data <<= 1;
        I2C_Delay();
        SCL_H(); I2C_Delay();
        if (SDA_READ()) data |= 0x01;
        SCL_L(); I2C_Delay();
    }
    if (ack) SDA_L(); else SDA_H();
    I2C_Delay();
    SCL_H(); I2C_Delay();
    SCL_L(); I2C_Delay();
    SDA_H();
    return data;
}

static u8 MPU_WriteReg(u8 reg, u8 data)
{
    I2C_Start();
    I2C_SendByte(g_addr << 1);
    if (I2C_WaitAck()) { I2C_Stop(); return 1; }
    I2C_SendByte(reg);
    if (I2C_WaitAck()) { I2C_Stop(); return 1; }
    I2C_SendByte(data);
    if (I2C_WaitAck()) { I2C_Stop(); return 1; }
    I2C_Stop();
    return 0;
}

static u8 MPU_ReadRegs(u8 reg, u8 *buf, u8 len)
{
    u8 i;

    I2C_Start();
    I2C_SendByte(g_addr << 1);
    if (I2C_WaitAck()) { I2C_Stop(); return 1; }
    I2C_SendByte(reg);
    if (I2C_WaitAck()) { I2C_Stop(); return 1; }

    I2C_Start();
    I2C_SendByte((g_addr << 1) | 0x01);
    if (I2C_WaitAck()) { I2C_Stop(); return 1; }

    for (i = 0; i < len; i++)
        buf[i] = I2C_ReadByte((i == (u8)(len - 1)) ? 0 : 1);

    I2C_Stop();
    return 0;
}

static void MPU_GPIO_Init(void)
{
    GPIO_InitTypeDef g;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);

    g.GPIO_Pin   = MPU_SCL_PIN | MPU_SDA_PIN;
    g.GPIO_Mode  = GPIO_Mode_OUT;
    g.GPIO_OType = GPIO_OType_OD;
    g.GPIO_Speed = GPIO_Speed_100MHz;
    g.GPIO_PuPd  = GPIO_PuPd_UP;
    GPIO_Init(GPIOA, &g);

    SCL_H();
    SDA_H();
}

static u8 MPU_Probe(u8 addr)
{
    u8 id = 0;

    g_addr = addr;
    if (MPU_ReadRegs(MPU_WHO_AM_I, &id, 1)) return 0;
    return id;
}

static u8 MPU_Init(void)
{
    u8 id;

    MPU_GPIO_Init();
    AX_Delayms(50);

    id = MPU_Probe(0x68);
    if (id == 0 || id == 0xFF) id = MPU_Probe(0x69);
    if (id == 0 || id == 0xFF) return 1;

    printf("WHOAMI=0x%02X addr=0x%02X\r\n", id, g_addr);

    MPU_WriteReg(MPU_PWR_MGMT_1,   0x00);
    MPU_WriteReg(MPU_SMPLRT_DIV,   0x09);
    MPU_WriteReg(MPU_CONFIG,       0x03);
    MPU_WriteReg(MPU_ACCEL_CONFIG, 0x00);
    MPU_WriteReg(MPU_GYRO_CONFIG,  0x00);
    AX_Delayms(10);
    return 0;
}

static u8 MPU_ReadAccel(float *ax, float *ay, float *az)
{
    u8  buf[6];
    s16 rx, ry, rz;

    if (MPU_ReadRegs(MPU_ACCEL_XOUT_H, buf, 6)) return 1;

    rx = (s16)(((u16)buf[0] << 8) | buf[1]);
    ry = (s16)(((u16)buf[2] << 8) | buf[3]);
    rz = (s16)(((u16)buf[4] << 8) | buf[5]);

    *ax = (float)rx / 16384.0f;
    *ay = (float)ry / 16384.0f;
    *az = (float)rz / 16384.0f;
    return 0;
}

/* ================================================================
 *  工具
 * ================================================================ */
static void Print1(float v)
{
    int t;

    if (v >= 0.0f) t = (int)(v * 10.0f + 0.5f);
    else           t = (int)(v * 10.0f - 0.5f);

    if (t < 0) { printf("-"); t = -t; }
    printf("%d.%d", t / 10, t % 10);
}

static float Clampf(float v, float lo, float hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static float Read_Angle(void)
{
    float ax, ay, az, mag;

    if (MPU_ReadAccel(&ax, &ay, &az)) return s_last_angle;

    mag = sqrtf(ax * ax + ay * ay + az * az);
    if (mag < 0.5f || mag > 1.5f) return s_last_angle;

    s_last_angle = atan2f(-ax, sqrtf(ay * ay + az * az)) * 57.2957795f;
    return s_last_angle;
}

static void Servo_SetDeg(float deg)
{
    float d = Clampf(deg, SERVO_DEG_MIN, SERVO_DEG_MAX);

    AX_SERVO_S5_SetAngle((int16_t)((d - SERVO_CENTER_DEG) * 10.0f));
}

static void Print_Param(void)
{
    printf(">> CH%d  Kp=", (int)s_idx + 1);
    Print1(PARAM_TABLE[s_idx].kp);
    printf(" Ki=");
    Print1(PARAM_TABLE[s_idx].ki);
    printf(" Kd=");
    Print1(PARAM_TABLE[s_idx].kd);
    printf("\r\n");
}

/* 标定：舵机回中，静止采样取平均，存 EEPROM */
static void Do_Calibrate(void)
{
    float sum = 0.0f;
    int   i;

    Servo_SetDeg(SERVO_CENTER_DEG);
    AX_Delayms(600);

    for (i = 0; i < 30; i++)
    {
        sum += Read_Angle();
        AX_Delayms(20);
    }

    s_zero     = sum / 30.0f;
    s_filtered = 0.0f;
    s_out      = 0.0f;
    s_integ    = 0.0f;
    s_prev_err = 0.0f;

    Save_Zero(s_zero);

    printf("ZERO calibrated and saved: ");
    Print1(s_zero);
    printf("\r\n");
}

/* ================================================================ */
int main(void)
{
    float raw, angle, err, dt = LOOP_MS / 1000.0f;
    u32   tick = 0, last_print = 0;
    u16   key_hold = 0;
    u8    key_last = 0;

    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    AX_DELAY_Init();
    AX_LED_Init();
    AX_UART1_Init(115200);

    printf("\r\n===== OpenCTR PID Level (EEPROM zero) =====\r\n");

    AX_SERVO_S5_Init();
    AX_KEY_Init();
    AX_EEPROM_Init();

    Servo_SetDeg(SERVO_CENTER_DEG);
    AX_Delayms(300);

    if (MPU_Init() != 0)
    {
        printf("MPU6050 NO ACK\r\n");
        while (1) { AX_LED_Red_Toggle(); AX_Delayms(150); }
    }

    /* 零点固定为 0：芯片贴平，直接用重力方向作为水平基准 */
    s_zero = 0.0f;
    printf("ZERO = 0 (gravity reference)\r\n");
    Print_Param();
    printf("KEY: short=switch CH, hold 1.5s=re-calibrate\r\n");

    AX_LED_Green_On();

    while (1)
    {
        /* ---------- 按键：短按换档，长按重标定 ---------- */
        if (KEY_DOWN())
        {
            if (key_hold < 2000) key_hold++;
            key_last = 1;
        }
        else if (key_last)
        {
            key_last = 0;
            if (key_hold >= 75)          /* 75 x 20ms = 1.5s */
            {
                Do_Calibrate();
            }
            else if (key_hold > 2)
            {
                s_idx = (u8)((s_idx + 1) % PARAM_NUM);
                s_integ = 0.0f;
                s_prev_err = 0.0f;
                Print_Param();
            }
            key_hold = 0;
        }
        else
        {
            key_hold = 0;
        }

        /* ---------- 调平 ---------- */
        raw   = Read_Angle();
        angle = raw - s_zero;
        s_filtered = FILTER_ALPHA * angle + (1.0f - FILTER_ALPHA) * s_filtered;

        err = 0.0f - s_filtered;

        if (s_filtered > DEAD_BAND || s_filtered < -DEAD_BAND)
        {
            float kp = PARAM_TABLE[s_idx].kp;
            float ki = PARAM_TABLE[s_idx].ki;
            float kd = PARAM_TABLE[s_idx].kd;

            s_integ = Clampf(s_integ + err * dt, -INTEG_MAX, INTEG_MAX);
            s_out = Clampf(kp * err + ki * s_integ + kd * (err - s_prev_err) / dt,
                           -OUT_MAX_DEG, OUT_MAX_DEG);
            s_prev_err = err;
        }

        Servo_SetDeg(SERVO_CENTER_DEG + s_out * SERVO_DIR);

        if (s_filtered > 18.0f || s_filtered < -18.0f)
        {
            AX_LED_Red_On();  AX_LED_Green_Off();
        }
        else
        {
            AX_LED_Red_Off(); AX_LED_Green_On();
        }

        tick += LOOP_MS;
        if (tick - last_print >= 500)
        {
            last_print = tick;
            printf("A:");
            Print1(s_filtered);
            printf(" ERR:");
            Print1(err);
            printf(" SERVO:");
            Print1(SERVO_CENTER_DEG + s_out * SERVO_DIR);
            printf("\r\n");
        }

        AX_Delayms(LOOP_MS);
    }
}
