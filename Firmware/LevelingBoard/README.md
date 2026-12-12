# 调平板固件（独立核心板）

比赛版采用**双板架构**：主控 H60 只跑步进与遥控，调平拆到这块独立的 F407VET6 核心板上。
调平全自动；JDY-31B 从机通过 UART4 向电脑蓝牙 SPP 上报本轮最大倾角，电脑遥控程序再经 H60 USB 串口转发给底座 OLED。F3 刷新请求由电脑经 JDY 双向链路转达。

## 硬件

| 项目 | 连接 |
| --- | --- |
| 主控 | STM32F407VET6 核心板，**USB 供电**（无需 12 V） |
| 舵机信号 | **PB8**（TIM10_CH1，50 Hz，500–2500 µs，90° = 1500 µs） |
| 舵机电源 | **外部 5 V**，不要用板载 3.3 V；地必须与核心板共地 |
| MPU6050 SCL | **PA6**（软件 I2C） |
| MPU6050 SDA | **PA7**（软件 I2C） |
| MPU6050 AD0 | **GND**（锁定地址 0x68） |
| 串口输出 | **PA9(TX) / PA10(RX)**，115200 8N1 |

实测模块为克隆片，`WHO_AM_I = 0x74`，驱动不校验该值，只要 I2C 有应答即认。

## 上电行为

1. 舵机回中位 90°
2. 初始化 MPU6050（失败则红灯闪，不进入调平）
3. 打印 `WHOAMI=0x74 addr=0x68`、PID 参数
4. `SEEK...` 寻平，随后进入 PID 闭环
5. 串口每 500 ms 打印 `A:倾角 SERVO:舵机指令`

## 编译

Keil MDK 打开 `Project/xproject.uvprojx`，直接 Build。
库为标准外设库（StdPeriph），随工程一起提交在 `Libraries/`。

时钟：HSE 8 MHz → PLL 168 MHz（`PLL_M=8 / PLL_N=336 / PLL_P=2`）。

## 烧录

**方式一：USB DFU（推荐，无需转接线）**

```
BOOT0 接高 → 复位 → 板子枚举为 STM32 Bootloader
STM32_Programmer_CLI -c port=USB1 -w Project/Objects/xproject.hex -v
BOOT0 接低 → 复位
```

**方式二：串口 ISP**

CH340 接 PA9/PA10 + GND，BOOT0 接高后复位，再用 115200 烧录。

## 参数

见 `Robot/main.c` 头部：

```
CFG_KP 0.22 / CFG_KI 0.25 / CFG_KD 0.02
CFG_FILTER_ALPHA 0.40 / CFG_DEAD_BAND 0.5 / CFG_OUT_MAX 90
CFG_SLEW_MAX 1.5 / CFG_SEEK_NEAR 1.0 / CFG_DIR +1
寻平三档 1.5 / 0.8 / 0.3（每 20 ms 的舵机步长）
```

方向反了（越调越歪）就把 `CFG_DIR` 改成 `-1.0`。

## 排查记录（重要）

1. **I2C 线不能长**：杜邦线超过 20–30 cm 会边沿塌陷，现象是"完全没有应答"。
   本次比赛的真实故障就是它，缩短线后立即恢复。备用手段：上拉改 2.2 kΩ、软件 I2C 延时 120 → 400 圈。
2. **倾角轴向要匹配安装姿势**：固件用 X 轴分量算倾角；若模块被转了 90°，静止水平时读到 ±90°，
   表现为"寻平越调越大、一路顶到舵机行程尽头"。
3. 共地要单独确认——模块 LED 亮不代表共地正常（可由 SCL/SDA 上拉倒灌点亮）。


## 蓝牙遥测

UART4 PC10→JDY RXD、PC11←JDY TXD，9600/8N1，模块与本板共地；照片底板 VCC 用 5 V。`Robot/tilt_sender.c` 使用 TIM2 0.1 ms 时基、UART4 TXE 中断异步发包；工程用它替代旧 `ax_uart4.c`，避免重复中断入口。峰值沿用 `Read_Angle` 的有效角度绝对值；相同刷新 token 不重复清零。电脑蓝牙 SPP 连接 JDY 从机；完整桥接协议及测试见根目录 `communication_protocols.md` 和 `tools/tilt_link_test.md`。
