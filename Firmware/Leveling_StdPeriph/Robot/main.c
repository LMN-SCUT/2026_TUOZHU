#include "stm32f4xx.h"
#include <stdio.h>
#include <math.h>

#include "ax_sys.h"
#include "ax_delay.h"
#include "ax_led.h"
#include "ax_uart1.h"
#include "ax_servo.h"

/* ================================================================
 *  OpenCTR H60 —— 平台调平（极简版）
 *
 *  设计前提：机械装配时把平台调到「舵机 90° = 平台水平」
 *
 *  接线：
 *      MPU6050  VCC→3V3  GND→GND  SCL→PA6  SDA→PA7
 *      舵机     → S5
 *      串口     → USB，115200
 *
 *  上电：舵机直接到 90°，之后只做小幅修正
 *        没有扫描、没有寻平、没有大动作
 *
 *  串口输出：A:-1.2 SERVO:91.5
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

/* ---------------- 调平参数 ---------------- */
#define SERVO_CENTER_DEG   90.0f    /* 舵机中位：平台应当水平 */
#define SERVO_DEG_MIN      0.0f
#define SERVO_DEG_MAX      180.0f
#define SERVO_DIR          -1.0f    /* 实测：舵机角度增大 -> 平台倾角减小 */

#define KP                 0.5f
#define KI                 0.35f   /* 积分够强，才能把舵机"走"到水平点 */
#define KD                 0.0f

/* 输出限幅必须覆盖整个舵机行程，否则够不着水平点 */
#define OUT_MAX_DEG        80.0f
#define INTEG_MAX          400.0f   /* 积分最多贡献 0.35 x 400 = 140 刻度 */
#define DEAD_BAND          0.5f     /* 误差小于 0.5° 不动 */
#define FILTER_ALPHA       0.4f     /* 一阶滤波 */
#define SLEW_MAX           2.5f     /* 每 20ms 最多变 2.5 刻度，平滑输出 */
#define LOOP_MS            20

static u8    g_addr = 0x68;
static float s_last_angle = 0.0f;
static float s_cmd = SERVO_CENTER_DEG;
static float s_sign = 1.0f;     /* 控制方向，上电自检决定 */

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

static float Avg_Angle(u8 n)
{
    float sum = 0.0f;
    u8 i;

    for (i = 0; i < n; i++)
    {
        sum += Read_Angle();
        AX_Delayms(25);
    }
    return sum / (float)n;
}

/* ================================================================
 *  上电方向自检
 *  舵机从 90 移到 100，看倾角怎么变：
 *      倾角变大 -> 说明"增大舵机角"会让平台更歪，控制方向要取反
 *      倾角变小 -> 正常
 *  这样不管机构怎么装，符号都不用人工改
 * ================================================================ */
static void Dir_Test(void)
{
    float a0, a1, k;
    float d = 4.0f;          /* 先试小幅度：动作轻，看不清的只有 4 度 */

    for (;;)
    {
        Servo_SetDeg(SERVO_CENTER_DEG);
        AX_Delayms(500);
        a0 = Avg_Angle(5);

        Servo_SetDeg(SERVO_CENTER_DEG + d);
        AX_Delayms(700);
        a1 = Avg_Angle(5);

        k = (a1 - a0) / d;

        /* 信号够清楚就收工；测不准且还没加大过，再试一次大的 */
        if (fabsf(k) >= 0.12f || d > 6.0f) break;
        d = 12.0f;
    }

    s_sign = (k >= 0.0f) ? 1.0f : -1.0f;

    printf("DIRTEST  d:");
    Print1(d);
    printf("  A:");
    Print1(a0);
    printf("->");
    Print1(a1);
    printf("  k:");
    Print1(k);
    printf("\r\n");

    Servo_SetDeg(SERVO_CENTER_DEG);
    AX_Delayms(400);
}

/* ================================================================ */
int main(void)
{
    float raw, filt = 0.0f, err, out = 0.0f;
    float integ = 0.0f, prev_err = 0.0f;
    float dt = LOOP_MS / 1000.0f;
    u32   tick = 0, last_print = 0;
    int   i;

    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    AX_DELAY_Init();
    AX_LED_Init();
    AX_UART1_Init(115200);

    printf("\r\n===== OpenCTR Level (simple) =====\r\n");

    AX_SERVO_S5_Init();

    /* 上电直接把舵机放到中位 */
    Servo_SetDeg(SERVO_CENTER_DEG);
    AX_Delayms(400);

    if (MPU_Init() != 0)
    {
        printf("MPU6050 NO ACK\r\n");
        while (1) { AX_LED_Red_Toggle(); AX_Delayms(150); }
    }

    for (i = 0; i < 10; i++) { Read_Angle(); AX_Delayms(20); }

    Dir_Test();

    printf("CENTER=90  KP=0.5 KI=0.35  sign:");
    printf("%d", (int)s_sign);
    printf("\r\n");

    AX_LED_Green_On();

    while (1)
    {
        /* ---------- 读角度 + 滤波 ---------- */
        raw  = Read_Angle();
        filt = FILTER_ALPHA * raw + (1.0f - FILTER_ALPHA) * filt;

        err = 0.0f - filt;

        /* ---------- PID ----------
         * 只有误差超过死区才累积积分；
         * 已经水平了就冻结积分，让舵机停在原地不动 */
        if (filt > DEAD_BAND || filt < -DEAD_BAND)
        {
            integ = Clampf(integ + err * dt, -INTEG_MAX, INTEG_MAX);
            prev_err = err;
        }

        out = Clampf(KP * err + KI * integ + KD * (err - prev_err) / dt,
                     -OUT_MAX_DEG, OUT_MAX_DEG);

        /* ---------- 舵机 = 中位 + 修正 ---------- */
        {
            float want = SERVO_CENTER_DEG + s_sign * out;

            want  = Clampf(want, s_cmd - SLEW_MAX, s_cmd + SLEW_MAX);
            s_cmd = want;
            Servo_SetDeg(s_cmd);
        }

        /* ---------- 指示灯 ---------- */
        if (filt > 15.0f || filt < -15.0f) { AX_LED_Red_On();  AX_LED_Green_Off(); }
        else                               { AX_LED_Red_Off(); AX_LED_Green_On();  }

        /* ---------- 每 500ms 打印 ---------- */
        tick += LOOP_MS;
        if (tick - last_print >= 500)
        {
            last_print = tick;
            printf("A:");
            Print1(filt);
            printf(" SERVO:");
            Print1(s_cmd);
            printf("\r\n");
        }

        AX_Delayms(LOOP_MS);
    }
}
