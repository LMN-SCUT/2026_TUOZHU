# 梯端平台自动调平（StdPeriph 独立验证工程）

用舵机 + MPU6050 把梯端平台调平的实现。**可独立编译烧录**，来源为塔克创新 OpenCTR H60 的厂商例程，
用于在实机上验证调平算法后再迁移进 HAL 主线。

**状态：实机跑通。** 稳态倾角在 0° 附近波动约 ±0.5°，寻平后长时间保持不动。
调平算法与 HAL 无关，迁移时把 `Robot/main.c` 的寻平 + PI 逻辑搬过去即可。

---

## 1. 接线

本工程实测使用的接线：

| 器件 | 接法 |
| --- | --- |
| MPU6050 VCC | 3V3 |
| MPU6050 GND | GND |
| MPU6050 SCL | PA6 |
| MPU6050 SDA | PA7 |
| 舵机信号 | **S5**（PB8 / TIM10_CH1） |
| 舵机电源 | 独立 5–6 V，与主控共地 |
| 串口 | 板载 USB 调试口，115200 |

MPU6050 用**软件 I2C** 驱动（PA6/PA7 开漏输出）。

### 与团队文档的差异

| 项目 | 团队文档计划 | 本工程实测 | 说明 |
| --- | --- | --- | --- |
| 舵机 PWM | PC6 / TIM8_CH1 | **S5 / PB8 / TIM10_CH1** | S1~S4（TIM8 CH1~CH4）实测完全无输出，S5 正常 |
| 梯端 IMU | I2C2 PB10 / PB11 | PA6 / PA7 软件 I2C | 当前为验证算法图快；迁移时改走 I2C2 |

> PA6/PA7 在团队文档中同时是 OLED SPI1 的 MISO/MOSI 候选。
> **迁移到 I2C2 之后该冲突自然消失**，OLED 定型前不受影响。

---

## 2. 工作原理

```
上电
 ├─ 舵机回中位 90°（1500 us）
 ├─ MPU6050 初始化 + 预热采样
 ├─ Seek_Level()   快速走到水平附近（三档速率，|A|<1 度停）
 └─ 主循环 20 ms   PI 闭环维持
```

控制律：

```
err      = 0 - 倾角
out      = KP*err + KI*积分 + KD*微分
舵机角度 = 90 + CFG_DIR * out
```

### 倾角计算

```c
s_last_angle = atan2f(-ax, sqrtf(ay*ay + az*az)) * 57.2957795f;
```

传感器水平贴装：平台水平时 `ax=0, ay=0, az=1g`。绕 Y 轴倾斜 theta 时 `ax=-sin(theta)`、
`sqrt(ay^2+az^2)=cos(theta)`，于是 `atan2(sin, cos) = theta`。

**固定只用一个轴，不要做成"两轴取大者"** —— 两轴数值接近时会每周期跳变，输出跟着跳变，控制会被打乱。

---

## 3. 参数

全部集中在 `Robot/main.c` 顶部的「参数区」：

| 宏 | 值 | 说明 |
| --- | --- | --- |
| `CFG_CENTER` | 90.0 | 舵机中位（90 对应 1500 us），硬件刻度 |
| `CFG_SERVO_MIN/MAX` | 0 / 180 | 舵机行程 |
| `CFG_DIR` | +1.0 | 控制方向；越调越歪就改成 -1.0 |
| `CFG_KP` | 0.35 | 比例增益 |
| `CFG_KI` | 0.35 | 积分增益，消除静差 |
| `CFG_KD` | 0.02 | 微分，抑制过冲与小幅晃动 |
| `CFG_ERR_CLAMP` | 15.0 | **误差限幅**：大角度时按 15 度封顶，防止输出爆冲 |
| `CFG_OUT_MAX` | 80.0 | 输出限幅，**必须够大**，否则够不着水平点 |
| `CFG_INTEG_MAX` | 400.0 | 积分限幅 |
| `CFG_DEAD_BAND` | 0.5 | 死区（度） |
| `CFG_FILTER_ALPHA` | 0.40 | 一阶滤波 |
| `CFG_SLEW_MAX` | 2.5 | 每 20 ms 舵机最大变化量（约 125 度/秒） |
| `CFG_LOOP_MS` | 20 | 控制周期，与 50 Hz PWM 对齐 |

寻平参数：`SEEK_NEAR 1.0`、三档步长 `3.0 / 1.5 / 0.6`、`SEEK_MAX_CYCLE 600`（最多 12 秒）。

### 调参建议

- 环增益约等于 `KP x 传动比`，目标 0.3~0.5
- 小幅来回摇：先降 `CFG_KP`，再加 `CFG_KD`
- 停不到位：加 `CFG_KI`
- 大角度爆冲：减小 `CFG_ERR_CLAMP`
- 够不着水平点：确认 `CFG_OUT_MAX` 足够大

---

## 4. 安全机制

**传感器故障保护**

```c
if (s_i2c_fail > 3) sensor_bad = 1;   /* 连续 4 次读不到有效数据 */
```

触发后**冻结输出**、红灯亮，不再拿着过期角度继续积分。

这一条是实机教训：MPU 杜邦线松动时，PID 会按最后的旧角度一路把舵机推到行程尽头（实测推到 154 度）。

**输出限速**：每 20 ms 舵机最多变化 `CFG_SLEW_MAX`，抑制抖动。

---

## 5. 编译与烧录

```
UV4.exe -b Project\xproject.uvprojx -j0 -o build.log
```

烧录走 ISP 串口：

```
1. 按住 BOOT0 -> 点 RESET -> 松开 BOOT0
2. STM32_Programmer_CLI.exe -c port=COM5 br=115200 -w xproject.hex -v
```

`STM32_Programmer_CLI` 不认中文路径，hex 需先复制到纯英文路径。

**注意**：合并版（调平 + 步进）里 TIM3 以 **10 kHz 纯整数运算**产生步进脉冲。
曾用 50 kHz 加浮点运算，CPU 占用过高导致软件 I2C 时序错乱、姿态读数异常、舵机失控；
降到 10 kHz 纯整数后恢复正常。此频率不要再往上调。

---

## 6. 串口输出

```
===== Leveling v2 =====
WHOAMI=0x74 addr=0x68          <- 克隆片返回 0x74，不是 0x68
SEEK...
SEEK  S:61.3  A:0.6            <- 寻平结果
KP:0.4 KI:0.4 DIR:1.0
A:0.3 SERVO:52.0               <- 每 500 ms 一行
```

`A` 为滤波后倾角（度），`SERVO` 为当前舵机指令（90 = 中位）。

---

## 7. 目录

```
Robot/main.c                  主程序（当前最终版）
Robot/main_STABLE_v1.c        旧机构下的稳定版，仅作历史参考
Robot/main_pid_backup.c       早期 PID 版本，历史参考
Robot/main_vendor_original.c  厂商原始例程
Driver/                       厂商 StdPeriph 驱动
Libraries/                    STM32F4xx 标准外设库 + CMSIS
Project/xproject.uvprojx      Keil 工程文件
```

---

## 8. 已知问题

1. 机构存在静摩擦与回差，水平点每次上电会漂移几度到几十度，当前靠寻平 + 积分自动适应。
2. 只有一个舵机，**只能修正一个方向的倾斜**。
3. 若某次开机平台停在明显歪的位置不动，先查 MPU 接线，再查机构是否卡滞。
