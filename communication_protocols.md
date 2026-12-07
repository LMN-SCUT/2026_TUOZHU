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

未来 K230 视觉接口计划使用 UART4（PC10/PC11），但当前 CubeMX 与固件尚未配置或初始化该接口。未来 `VISION` 模式下由 K230 提供自主伸缩目标；就绪、目标值、更新率、有效期、失联和错误帧须另行定义。当前 `VISION` 模式保持所有电机停止，不代表视觉自动动作已实现。

## MCU ↔ TB6600

三路 TB6600 的 STEP/DIR 由固件输出，当前速度由电脑遥控帧控制。驱动板 PUL/DIR 是光耦输入，需要 8–15 mA 驱动电流；STM32 3.3 V GPIO 不得直接驱动，接线时应使用经核算的晶体管/缓冲驱动电路。ENA 可悬空以保持驱动锁定；急停必须由独立硬件回路切断驱动器电源。参见 `原始硬件资料/42/TB6600升级版驱动器说明.pdf`。
