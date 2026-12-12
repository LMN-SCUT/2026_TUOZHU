#include "stm32f4xx.h"
#include <stdio.h>
#include <math.h>

#include "ax_sys.h"
#include "ax_delay.h"
#include "ax_led.h"
#include "ax_uart1.h"
#include "ax_servo.h"
#include "tilt_sender.h"

/* ================================================================
 *  梯端平台调平 v2
 *
 *  结构：单舵机 + MPU6050，舵机转动带动平台，二者成固定传动比。
 *
 *  接线：
 *      MPU6050   VCC→3V3  GND→GND  SCL→PA6  SDA→PA7
 *      舵机      → S5（PB8/TIM10）  ⚠ S1~S4 硬件故障，不能用
 *      串口      → USB，115200
 *
 *  工作流程：
 *      上电 → 舵机到 CFG_CENTER → [可选] 快速寻平 → PI 闭环
 *
 *  串口每 500ms 打印一行： A:倾角  SERVO:舵机指令
 * ================================================================ */

/* ================================================================
 *  ★★★  参数区 —— 需要调的全在这里  ★★★
 * ================================================================ */

/* ---- 舵机 ---- */
#define CFG_CENTER          90.0f    /* 舵机中位（90 ↔ 1500us），硬件刻度 */
#define CFG_SERVO_MIN       0.0f     /* 舵机允许的最小刻度 */
#define CFG_SERVO_MAX       180.0f   /* 舵机允许的最大刻度 */
#define CFG_DIR             1.0f      /* 控制方向：+1 或 -1。越调越歪就改符号 */

/* ---- PID ---- */
/* 环增益 = KP × 传动比。传动比是"舵机转 1° 平台转几度"。
 * 经验：让 KP × 传动比 ≈ 0.3 ~ 0.5
 *   传动比 0.3 → KP 约 1.0 ~ 1.6
 *   传动比 0.6 → KP 约 0.5 ~ 0.8
 *   传动比 1.0 → KP 约 0.3 ~ 0.5
 *   传动比 2.0 → KP 约 0.15~ 0.25
 * 先从小往大加，出现来回抖就往回收 20%。 */
#define CFG_KP              0.22f
#define CFG_KI              0.25f    /* 消静差；加大会过冲，减小会慢 */
#define CFG_KD              0.02f    /* 抑制过冲和晃动，0.01~0.05；有噪声就减 */

/* 误差限幅：大角度时把误差按这个值封顶，
 * 否则输出会爆掉，舵机冲到行程尽头再被甩回来，表现为剧烈晃动 */
#define CFG_ERR_CLAMP       15.0f

#define CFG_OUT_MAX         90.0f    /* 输出限幅：必须够得着水平点，否则卡半路 */
#define CFG_INTEG_MAX       400.0f   /* 积分限幅 */
#define CFG_DEAD_BAND       0.5f     /* 死区（度）：误差小于它不动作 */
#define CFG_FILTER_ALPHA    0.40f    /* 滤波：越小越平滑但越慢 */
#define CFG_SLEW_MAX        1.5f     /* 每周期舵机最大变化量；越大越快也越抖 */
#define CFG_LOOP_MS         20       /* 控制周期，与舵机 50Hz PWM 对齐 */

/* ---- 启动寻平 ---- */
#define CFG_SEEK_ENABLE     1        /* 1 = 上电先快速走到水平附近；0 = 直接进 PID */
#define CFG_SEEK_NEAR       1.0f     /* 寻平结束判据（度） */
#define CFG_SEEK_STEP_FAST  1.5f     /* |A|>10° 时每周期走多少刻度 */
#define CFG_SEEK_STEP_MID   0.8f     /* 3°<|A|<10° */
#define CFG_SEEK_STEP_SLOW  0.3f     /* |A|<3° */
#define CFG_SEEK_MAX_CYCLE  600      /* 最多循环次数（600×20ms = 12 秒） */

/* ---- 指示灯 ---- */
#define CFG_LED_ALARM_DEG   15.0f    /* 倾角超过这个值亮红灯 */

/* ================================================================
 *  以下为实现，一般不用改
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

static u8    g_addr = 0x68;
static float s_last_angle = 0.0f;
static float s_cmd = CFG_CENTER;
static u16   s_i2c_fail = 0;     /* 连续坏点次数，用于故障保护 */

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

/* 平台倾角（度）
 *
 * 传感器水平贴装：平台水平时 ax=0, ay=0, az=1g。
 * 平台倾斜时重力会分到 ax 或 ay 上：
 *     绕 Y 轴倒（左右）→ ax 变化
 *     绕 X 轴倒（前后）→ ay 变化
 * 两个都算，取变化大的那个，机构往哪边倒都能测到。
 */
static float Read_Angle(void)
{
    float ax, ay, az, mag, ang;

    if (MPU_ReadAccel(&ax, &ay, &az))
    {
        s_i2c_fail++;
        TiltSender_Sample(0.0f, 0);
        return s_last_angle;
    }

    mag = sqrtf(ax * ax + ay * ay + az * az);
    if (mag < 0.5f || mag > 1.5f)          /* 模长异常，按坏点计 */
    {
        s_i2c_fail++;
        TiltSender_Sample(0.0f, 0);
        return s_last_angle;
    }

    /* 固定用 X 分量算倾角（绕 Y 轴）。
     * 不要做成"两轴取大者"——两轴数值接近时会来回切换，输出跳变会把控制打乱 */
    ang = atan2f(-ax, sqrtf(ay * ay + az * az)) * 57.2957795f;

    TiltSender_Sample(ang, 1);
    s_last_angle = ang;
    s_i2c_fail   = 0;                      /* 连续读到有效数据，清零 */
    return s_last_angle;
}

/* 平台倾角（度）：绕 X 轴。需要换轴时用这个 */
static float Read_Angle_Y(void)
{
    float ax, ay, az, mag;

    if (MPU_ReadAccel(&ax, &ay, &az)) return 0.0f;

    mag = sqrtf(ax * ax + ay * ay + az * az);
    if (mag < 0.5f || mag > 1.5f) return 0.0f;

    return atan2f(ay, sqrtf(ax * ax + az * az)) * 57.2957795f;
}

/* 舵机：度 → PWM。90 对应 1500us */
static void Servo_SetDeg(float deg)
{
    float d = Clampf(deg, CFG_SERVO_MIN, CFG_SERVO_MAX);

    AX_SERVO_S5_SetAngle((int16_t)((d - CFG_CENTER) * 10.0f));
}

/* 等稳后取平均，滤掉单次噪声 */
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
 *  启动寻平：朝让 |A| 减小的方向匀速走，越近越慢
 *  不依赖传动比，也不需要事先知道水平点在哪
 * ================================================================ */
static void Seek_Level(void)
{
    float a = 0.0f, step;
    u16   n;

    printf("SEEK...\r\n");

    for (n = 0; n < CFG_SEEK_MAX_CYCLE; n++)
    {
        a = 0.7f * a + 0.3f * Read_Angle();     /* 轻滤波 */

        if (n > 8 && fabsf(a) < CFG_SEEK_NEAR) break;

        if      (fabsf(a) > 10.0f) step = CFG_SEEK_STEP_FAST;
        else if (fabsf(a) > 3.0f)  step = CFG_SEEK_STEP_MID;
        else                       step = CFG_SEEK_STEP_SLOW;

        s_cmd = Clampf(s_cmd - CFG_DIR * ((a > 0.0f) ? 1.0f : -1.0f) * step,
                       CFG_SERVO_MIN, CFG_SERVO_MAX);
        Servo_SetDeg(s_cmd);

        AX_Delayms(20);
    }

    printf("SEEK  S:");
    Print1(s_cmd);
    printf("  A:");
    Print1(a);
    printf("\r\n");
}

/* ================================================================
 *  主程序
 * ================================================================ */
int main(void)
{
    float raw, filt = 0.0f, err, e, out = 0.0f;
    float integ = 0.0f, prev_err = 0.0f;
    u8    sensor_bad = 0;
    float dt = CFG_LOOP_MS / 1000.0f;
    u32   tick = 0, last_print = 0;
    int   i;

    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    AX_DELAY_Init();
    AX_LED_Init();
    AX_UART1_Init(115200);
    TiltSender_Init();

    printf("\r\n===== Leveling v2 =====\r\n");

    AX_SERVO_S5_Init();
    Servo_SetDeg(CFG_CENTER);
    AX_Delayms(400);

    if (MPU_Init() != 0)
    {
        printf("MPU6050 NO ACK\r\n");
        while (1) { TiltSender_Process(); AX_LED_Red_Toggle(); AX_Delayms(150); }
    }

    /* 预热采样 */
    for (i = 0; i < 10; i++) { Read_Angle(); AX_Delayms(20); }

#if CFG_SEEK_ENABLE
    Seek_Level();

    /* 积分承接寻平结束时的位置，否则切入 PID 会被拉回中位 */
    {
        float out0 = CFG_DIR * (s_cmd - CFG_CENTER);

        integ = Clampf(out0 / CFG_KI, -CFG_INTEG_MAX, CFG_INTEG_MAX);
        filt  = Read_Angle();
    }
#endif

    printf("KP:");
    Print1(CFG_KP);
    printf(" KI:");
    Print1(CFG_KI);
    printf(" DIR:");
    Print1(CFG_DIR);
    printf("\r\n");

    AX_LED_Green_On();

    while (1)
    {
        /* ---------- 读角度 ---------- */
        raw = Read_Angle();

        /* 传感器健康检查：
         * 连续读不到有效数据时，冻结输出原地保持。
         * 否则会拿着过期角度一直积分，把舵机推到行程尽头。 */
        if (s_i2c_fail > 3)
        {
            sensor_bad = 1;
        }
        else
        {
            sensor_bad = 0;

            filt = CFG_FILTER_ALPHA * raw + (1.0f - CFG_FILTER_ALPHA) * filt;
            err  = 0.0f - filt;      /* 目标就是水平，误差 = 0 - 倾角 */

            /* 误差限幅：大角度时输出封顶，变成匀速推，不会爆冲 */
            e = Clampf(err, -CFG_ERR_CLAMP, CFG_ERR_CLAMP);

            /* ---------- PID ---------- */
            if (filt > CFG_DEAD_BAND || filt < -CFG_DEAD_BAND)
            {
                integ = Clampf(integ + e * dt, -CFG_INTEG_MAX, CFG_INTEG_MAX);

                out = Clampf(CFG_KP * e + CFG_KI * integ +
                             CFG_KD * (e - prev_err) / dt,
                             -CFG_OUT_MAX, CFG_OUT_MAX);

                prev_err = e;
            }
        }

        /* ---------- 舵机 = 中位 + 修正，并限速 ---------- */
        {
            float want = CFG_CENTER + CFG_DIR * out;

            want  = Clampf(want, s_cmd - CFG_SLEW_MAX, s_cmd + CFG_SLEW_MAX);
            s_cmd = want;
            Servo_SetDeg(s_cmd);
        }

        /* ---------- 指示灯：传感器故障或倾角超限都亮红灯 ---------- */
        if (sensor_bad || filt > CFG_LED_ALARM_DEG || filt < -CFG_LED_ALARM_DEG)
        {
            AX_LED_Red_On();  AX_LED_Green_Off();
        }
        else
        {
            AX_LED_Red_Off(); AX_LED_Green_On();
        }

        /* ---------- 每 500ms 打印 ---------- */
        tick += CFG_LOOP_MS;
        if (tick - last_print >= 500)
        {
            last_print = tick;
            printf("A:");
            Print1(filt);
            printf(" CCR:"); printf("%d", (int)TIM10->CCR1);
            printf(" SERVO:");
            Print1(s_cmd);
            if (sensor_bad) printf("  SENSOR-ERR");
            printf("\r\n");
        }

        AX_Delayms(CFG_LOOP_MS);
    }
}
