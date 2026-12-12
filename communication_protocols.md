# 通信协议

## 当前控制模式

系统有三个模式：

| 模式 | 标识 | 行为 |
| --- | --- | --- |
| 待机 | `IDLE` | 三个步进轴速度清零，不接受遥控速度帧 |
| 手动遥控 | `REMOTE` | 电脑串口连续发送三个轴的有符号步频，主控输出 STEP/DIR |
| 视觉预留 | `VISION` | 当前保留模式切换接口；K230 视觉控制帧尚未定义，进入该模式时三个轴停止 |

## 电脑 ↔ OpenCTR H60

电脑通过 USB 线连接 OpenCTR H60 的 USB 通信口，板载 CH9102 将 USB 虚拟 COM 转为 STM32F407 的 USART2（异步 UART）。板内串口接线为：CH9102 TXD→PD6（USART2_RX），PD5（USART2_TX）→CH9102 RXD，共地。使用板载 USB 口时无需另接 USB-UART 转换器或跳线。

| 参数 | 值 |
| --- | --- |
| 波特率 | 115200 bit/s |
| 数据格式 | 8 数据位、无校验、1 停止位（8N1） |
| 流控 | 无 |
| 编码/分帧 | ASCII，每帧 LF (`\n`) 结束；兼容 CRLF (`\r\n`) |
| 单帧上限 | 80 字节 |

板载验证：`MODE`、连续 `CTRL` 命令的收发与应答正常；停止刷新后约 500 ms 收到超时状态并退回 `IDLE`。本次未验证步进电机实际运动。

### OLED 显示目标位置

```text
TARGET,<H_mm>,<D_mm>\n
```

H 范围为 0–1600 mm，D 范围为 400–1400 mm。该帧只更新主控保存的显示目标，不参与电机控制；有效值可由 `SerialControl_GetTargetPosition` 供 OLED 模块读取，MCU 复位后需重新设置。成功响应 `ACK,TARGET,<H_mm>,<D_mm>\r\n`；格式错误或超范围响应 `NACK,TARGET,BAD_FORMAT\r\n` 或 `NACK,TARGET,RANGE\r\n`。遥控程序可在运行中多次改设；改设时先停车并进入 `IDLE`，设置完成后再恢复 `REMOTE`。

电脑控制程序按 Esc 停止并切到 `IDLE` 后保持运行；待机时点动键被忽略并提示一次。按 R 切回 `REMOTE`，释放 R 和所有点动键后重新允许控制。Ctrl+C 才会关闭程序并将主控置于 `IDLE`。

### 模式命令

```text
MODE,IDLE\n
MODE,REMOTE\n
MODE,VISION\n
```

任何模式切换都会立即清零三个轴的速度。模式响应为 `ACK,MODE,<mode>\r\n`；格式错误或模式名未知时返回 `NACK,MODE,<reason>\r\n`。

### 三轴控制帧

```text
CTRL,<seq>,<elevation_steps_s>,<extension_steps_s>,<reel_steps_s>\n
```

| 控制量 | 机构 | STEP | DIR |
| --- | --- | --- | --- |
| `elevation_steps_s` | 仰角轴（0.7 N·m，2 mm 导程） | PC4 | PC5 |
| `extension_steps_s` | 伸缩轴（0.5 N·m，2 mm 导程，已确认） | PC2 | PC3 |
| `reel_steps_s` | 收/放线（0.5 N·m） | PA2 | PA3 |

实测确认当前机构无需收线电机，实际装置使用仰角与伸缩两个步进轴；第三路字段和 PA2/PA3 引脚映射为历史/兼容接口保留，当前装置控制时该字段保持为 0。

控制量是十进制有符号整数，单位为 steps/s，固件合法范围为 -10000 至 +10000；越界整帧拒绝并返回 `RANGE`，0 表示停止。电脑键盘控制器启动参数可设 1–10000 steps/s，默认仍为 3200 steps/s；运行时 `+/-` 在 100–10000 steps/s 间每次调整 500 steps/s。20 kHz 定时步进更新对应 10000 steps/s 软件上限；初赛验收通过，但 10 ksteps/s 高速负载表现尚未完成台架验证。正负方向与实际机构动作的对应关系须低速点动确认。`seq` 是 0–65535 的十进制序号；相同序号的控制帧只重发上一次响应，不重复执行新控制量。

仅 `REMOTE` 接受 `CTRL`。电脑应持续发送最新控制量，建议至少每 100 ms 一帧。500 ms 未收到有效控制帧，主控自动清零三轴并退回 `IDLE`。因此停止遥控时应发送全零帧或 `MODE,IDLE`，不能只停止刷新后继续离开。

响应格式：

```text
ACK,<seq>,REMOTE\r\n
NACK,<seq>,<reason>\r\n
STATE,IDLE,TIMEOUT\r\n
```

错误码包括 `BAD_FORMAT`、`RANGE`、`NOT_REMOTE`、`UNKNOWN_MODE`。未知命令返回 `NACK,FRAME,UNKNOWN_CMD`。超长或含非 ASCII 可打印字符的帧会丢弃并返回帧错误。

示例：

```text
MODE,REMOTE\n
CTRL,1,120,120,0\n
CTRL,2,250,250,-80\n
CTRL,3,0,0,0\n
MODE,IDLE\n
```

## I²C 在线扫描诊断

在 `Firmware/StepperSerial/test.uvprojx` 诊断测试工程中，通过 USART2（115200、8N1）发送 `I2C_SCAN\n`。此测试镜像禁用上电调平与舵机启动，并拒绝 `REMOTE`、`CTRL`、`VISION` 和 `TEST`，仅用于总线扫描；扫描前仍会进入 `IDLE`。固件扫描 MPU6050 与 OLED 共用的硬件 I²C2（PB10/PB11），测试标准 7 位地址 `0x08–0x77`，共 112 个地址。结果中的 `TESTED` 为实际探测数，`COUNT` 为 ACK 设备数，`LINES=HH` 表示 SCL/SDA 均为空闲高电平；逐个命中的地址以 `I2C_DEVICE` 行列出。扫描在主循环执行以保持定时中断运行。扫描结束保持 `IDLE`。

预期梯端 MPU 地址为 `0x68`（AD0 接地；也扫描 `0x69`），OLED 地址为 `0x3C`。地址 ACK 只确认设备在总线上响应，不等同于 MPU 数据寄存器和角度读取正常。

地址扫描发现 MPU 后，可发送 `IMU_READ\n` 做寄存器初始化及连续数据读取。命令会先重置并重新初始化 MCU 的 I²C2 外设，尝试 9 个时钟的 SDA 总线恢复，并返回 PB10/PB11 空闲电平；初始化成功时连续返回 5 行 `IMU_DATA`（WHO_AM_I、三轴 mg 和倾角），采样失败时返回 `IMU_SAMPLE_FAIL` 并附 I²C 错误码。初始化失败时返回 `IMU_RESULT,INIT_FAIL`，包含最后失败寄存器、HAL 状态和 I²C 错误码；随后每次试读前恢复并重置 I²C2，重复读取 `0x68` 的 WHO_AM_I 寄存器 10 次，汇报 `HAL_OK` 次数及读到的 ID 分布，便于定位间歇性读取故障。需要留意 MCU 的 I²C2 引脚无内部上拉，传感器单独连接时仍需确认总线上有合适的外部上拉。此测试命令只读传感器，不启动调平执行器。

## K230 视觉接口（后续）

UART4（PC10/PC11）现已分配给蓝牙倾角遥测；未来 K230 视觉接口须重新分配串口。未来 `VISION` 模式下由 K230 提供自主伸缩目标；就绪、目标值、更新率、有效期、失联和错误帧须另行定义。当前 `VISION` 模式保持所有电机停止，不代表视觉自动动作已实现。

## MCU ↔ TB6600

三路 TB6600 的 STEP/DIR 由固件输出，当前速度由电脑遥控帧控制。驱动板 PUL/DIR 是光耦输入，需要 8–15 mA 驱动电流；STM32 3.3 V GPIO 不得直接驱动，接线时应使用经核算的晶体管/缓冲驱动电路。ENA 可悬空以保持驱动锁定；急停必须由独立硬件回路切断驱动器电源。参见 `原始硬件资料/42/TB6600升级版驱动器说明.pdf`。


## JDY-31B → 电脑蓝牙中转 → 底座 USB：最大倾角 v2

HC-05 不用于当前链路。JDY-31B 作 SPP 从机，电脑遥控程序作为 SPP 主机；同一个程序并行打开 JDY Windows **传出**虚拟 COM（当前 COM9，9600/8N1）和底座 H60 USB/CH9102 USART2（当前 COM6，115200/8N1）。Windows 配对状态可能仍显示“已配对”，打开传出 COM 后才建立数据连接。蓝牙 COM 和 USB COM 不能再被串口助手占用。

梯端 F407 独立运行调平与峰值累计，经 UART4 PC10/TX→JDY RXD、PC11/RX←JDY TXD 双向透传。JDY 正常 UART 为 9600、8N1、无流控、3.3 V TTL。用户所示 JDY 底板标注 VCC 3.6–6 V，应按实物板供电范围接稳压 5 V；不把 5 V 逻辑送到 UART。模块与梯端共地。底座不装蓝牙模块，保留 PB10/PB11 OLED、PD5/PD6 USB USART2 与电脑遥控。梯端 PA6/PA7 MPU6050、PB8 舵机、PA9/PA10 调试接口保持原分配。

梯端通过 UART4 每 200 ms 发送固定 16 字节二进制帧；PC 使用相同 CRC 编解码验证。帧无结构体直接传输，多字节字段小端：

| 字节 | 内容 |
| --- | --- |
| 0–1 | `A5 5A` 帧头 |
| 2 | `0x11` 遥测、`0x12` 刷新请求 |
| 3–4 | 遥测 16 位序号（刷新帧填 0） |
| 5–6 | 当前倾角绝对值，0.1°（刷新帧填 0） |
| 7–8 | 本轮最大有效倾角绝对值，0.1°（刷新帧填 0） |
| 9 | 传感器有效标志 0/1（刷新帧填 0） |
| 10–13 | 32 位刷新 token，小端；无刷新为 0，刷新请求非零 |
| 14–15 | 前 14 字节 CRC-16/CCITT-FALSE，小端 |

数据为梯端现有 `Read_Angle()` 对应控制平面的有效倾角绝对值，单位 0.1°、范围 0–900；不是双轴合成角。保留已验收轴向与 PID，不更改调平反馈。无效传感器采样令 `valid=0`；停止新采样时 PC 的重复/超时检查不会伪造有效数据。

电脑遥控程序将合法遥测转成底座 USART2 文本帧 `TILT,DATA,<current>,<peak>,<valid>,<token>\n`。底座校验范围和 `peak>=current` 后仅更新 OLED，不回 ACK，不参与电机控制；1.5 s 未收到新帧或传感器无效时显示 `MAX: --.- DEG`。电脑重启蓝牙链路不会清除梯端峰值；梯端复位会清零本轮峰值。

按 F3 时电脑先发零速度和 `MODE,IDLE` 到底座，然后用 JDY 双向 UART 发 `0x12` 刷新帧（随机非零 token），每 300 ms 重发、最长等待 6 s。梯端首次收到新 token 时清除峰值并在下一有效采样起新一轮，在后续遥测帧回显 token；相同 token 幂等，不重复清零。PC 收到匹配 token 才显示刷新成功，且继续把数据帧转发给底座。按 R 恢复遥控，并释放所有点动键后才重新使能。蓝牙未配置或未连接时 F3 报错，不虚报刷新成功。

测试底座 OLED 可通过 USB 手动/脚本注入 `TILT,DATA,123,187,1,0\n`（应显示 18.7°）；完整运行命令为 `py tools/pc_controller/controller.py COM6 --tilt-port COM9`，实际端口按设备管理器映射替换。详细接线和台架流程见 `tools/tilt_link_test.md`。
