# 梯端平台自动调平（独立验证工程）

用舵机 + MPU6050 把梯端平台调平的最小实现。**这是一个可独立编译烧录的 StdPeriph 工程**，
来源为塔克创新 OpenCTR H60 的厂商例程，用于在实机上验证调平算法。

与 `Firmware/CloudLadder/`（CubeMX + HAL 主线工程）是并行关系，**尚未合并**。
算法本身与 HAL 无关，迁移时把 `Robot/main.c` 里的自动寻平与 PI 逻辑搬到 HAL 工程即可。

## ⚠ 实测接线与 `hardware_interfaces.md` 的差异

| 项目 | 文档中的计划 | **实测可用** | 说明 |
| --- | --- | --- | --- |
| 舵机 PWM | PC6 / TIM8_CH1 | **S5 / PB8 / TIM10** | S1~S4（TIM8）在本板实测无脉冲输出，舵机不动。已用独立扫描程序确认 S5 正常 |
| 梯端 MPU6050 | I²C2：PB10 / PB11 | **PA6 / PA7 软件 I2C** | 当前工程用软件 I2C 验证算法；HAL 工程已有 I²C2 配置，迁移时改走硬件 I²C2 |

PIN 冲突提示：PA6/PA7 在 `hardware_interfaces.md` 中同时是 OLED SPI1 的 MISO/MOSI 候选。
OLED 选型确定前不冲突，确定后需重新分配。

## 硬件

| 项目 | 型号/接口 |
| --- | --- |
| 主控 | OpenCTR H60（STM32F407VET6） |
| 姿态传感器 | 外接 MPU6050 模块（比赛要求 IMU 可拆卸供裁判检查，故不用板载 QMI8658A） |
| 执行器 | 20 kg 数字舵机，接 S5 |
| 调试 | USB 转串口，115200 |

```
MPU6050            舵机
 VCC → 3V3         信号 → S5
 GND → GND         VCC  → 舵机电源（独立供电，与主控共地）
 SCL → PA6
 SDA → PA7
```

MPU6050 是克隆片，`WHO_AM_I` 不一定是 0x68（实测 0x74），代码按
「ID 非 0 非 0xFF + 加速度模长在 0.8~1.2 g」判定芯片有效。

## 工作原理

```
上电
 ├─ 舵机回中位 90°（1500 µs）
 ├─ 方向自检：舵机试走 4°，测倾角变化方向，自动决定控制符号
 │    （机构正反装都能用，不需人工改代码；信号太弱自动加大到 12° 重试）
 └─ 主循环 20 ms
     读倾角 → 一阶滤波 → PI → 限速 → 驱动舵机
```

```
err      = 0 - 倾角
out      = KP * err + KI * 积分
舵机角度 = 90 + 符号 * out
```

积分承担两个职责：消除静差，以及**把舵机平缓地送到平台真正水平的位置并停住**。
因此不需要开机扫描，也不会有关机大摆动。

倾角计算：

```
X 轴 = atan2(-ax, √(ay² + az²)) × 180/π
Y 轴 = atan2( ay, √(ax² + az²)) × 180/π
```

## 参数（`Robot/main.c` 开头）

| 宏 | 值 | 说明 |
| --- | --- | --- |
| `KP` | 0.50 | 比例增益，实测调定，不要随意放大 |
| `KI` | 0.35 | 积分增益 |
| `KD` | 0.00 | 微分 |
| `OUT_MAX_DEG` | 80 | 输出限幅。**必须足够大**，否则够不着水平点时平台会停在半路 |
| `INTEG_MAX` | 400 | 积分限幅 |
| `DEAD_BAND` | 0.5 | 死区（度） |
| `FILTER_ALPHA` | 0.4 | 一阶滤波系数 |
| `SLEW_MAX` | 2.5 | 每 20 ms 舵机最大变化量（刻度），约 125 °/s，抑制抖动 |
| `LOOP_MS` | 20 | 控制周期，与舵机 50 Hz PWM 对齐 |

## 编译与烧录

```
UV4.exe -b Project\xproject.uvprojx -j0 -o build.log
```

烧录走 ISP 串口：

```
1. 按住 BOOT0 → 点 RESET → 松开 BOOT0
2. STM32_Programmer_CLI.exe -c port=COM5 br=115200 -w xproject.hex -v
```

`STM32_Programmer_CLI` 不认中文路径，hex 需先复制到纯英文路径。

## 串口输出

```
===== OpenCTR Level (simple) =====
WHOAMI=0x74 addr=0x68
DIRTEST  d:4.0  A:5.4->10.1  k:0.5
CENTER=90  KP:0.5 KI:0.35  sign:1
A:0.6 SERVO:89.3
```

`A` 为滤波后倾角（度），`SERVO` 为当前舵机指令（90 = 中位）。

## 目录

```
Robot/main.c                  主程序
Robot/main_STABLE_v1.c        已验证稳定的备份版本
Robot/main_vendor_original.c  厂商原始例程，留作参考
Driver/                       厂商驱动（ax_servo / ax_imu / ax_key / ax_eeprom 等）
Libraries/                    STM32F4xx 标准外设库 + CMSIS
Project/xproject.uvprojx      Keil 工程文件
```

## 已知问题

1. 机构存在静摩擦与回差，水平点每次上电会漂移几度到几十度。当前靠积分自动适应，
   代价是每次开机需要几秒就位。
2. 若某次开机平台停在明显歪的位置不动，多为机构卡滞，断电后手动活动平台再上电。
3. 只有一个舵机，**只能修正一个方向的倾斜**，另一轴不参与控制。
4. 迁移到 HAL 工程时，需要把 TIM8(CH1/PC6) 的舵机配置换成 TIM10(PB8/S5)，IMU 改走 I²C2。
