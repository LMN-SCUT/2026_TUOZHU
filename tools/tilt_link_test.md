# 梯端最大倾角：接线与测试

## 接线

| 位置 | 本地 STM32 | 模块 |
| --- | --- | --- |
| 底座 H60 | PC10 / UART4_TX | HC-05 RXD |
| 底座 H60 | PC11 / UART4_RX | HC-05 TXD |
| 梯端 F407 核心板 | PC10 / UART4_TX | JDY-31B RXD |
| 梯端 F407 核心板 | PC11 / UART4_RX | JDY-31B TXD |
| 每端 | GND | 所在模块 GND |

UART=9600、8N1、无流控、3.3 V TTL。JDY 照片底板标 Power 3.6–6 V，接稳压 5 V；HC-05 底板按其丝印/手册供电，裸模块不直接接 5 V。模块 RX/TX 不接 5 V 逻辑。JDY STATE、EN 不接；HC-05 KEY 只在 AT 配置时使用。两端分别供电，不需要跨无线链路接地线。

PC10/PC11 已分配蓝牙，不能同时连接 K230；保留 USART2/PD5-PD6 电脑口、PB10/PB11 OLED、梯端 PA6/PA7 MPU 与 PB8 舵机。梯端新增 TIM2 作遥测时基，不占用 AX_Delay 使用的 SysTick。

## 配对：先确认模块自身连通

JDY-31B 是从机；本方案用 HC-05 主机主动连接。以下 HC-05 命令针对常见完整 AT 固件，克隆固件回复不同须按对应手册处理，不能以 `ERROR` 当成功。JDY-31B 不使用 HC-05 的 ROLE/BIND 命令。

1. 断开 MCU，使用 3.3 V TTL USB-UART 分别配置模块，TX/RX 交叉接线、共地；不要向 MCU 和 USB-UART 两个 TX 同时连接同一 RX。
2. JDY-31B 未连接状态下，用其当前串口波特率查询 `AT+VERSION`、`AT+BAUD`、`AT+PIN`、`AT+LADDR`（行尾通常 CRLF，具体以固件说明为准）。记录地址、PIN 和实际波特率；目标 UART=9600。若响应/设置语法不同，先核对卖家手册，不试写未知命令。不要把 HC-05 的 38400 AT 波特率当作 JDY 默认值。
3. HC-05 常见完整 AT 模式：KEY 拉高后上电，以 38400、8N1、CRLF 查询 `AT`、`AT+VERSION?`。确认 `OK` 后依次设置 `AT+ROLE=1`、`AT+CMODE=0`、`AT+UART=9600,0,0`、`AT+PSWD=<JDY实际PIN>`。用 `AT+ADDR?` 查询的是 HC-05 自己的地址，不是 JDY 地址。
4. 常见 HC-05 用 `AT+INIT` 初始化 SPP，`AT+INQM=0,5,9` 后 `AT+INQ` 搜索。由 JDY 名称/地址确认目标，再 `AT+PAIR=<目标地址>,20`、`AT+BIND=<目标地址>`、`AT+LINK=<目标地址>`；地址通常为 `NAP,UAP,LAP`，按本机搜索返回格式填写，不照抄其他设备。某些固件 INIT 已初始化会报错误，应结合版本手册判断。记录逐条回复。
5. 退出 AT 模式、KEY 恢复正常、重启两模块；正常数据模式用 9600。通过两个 USB-UART 双向传输任意文本，确认原字节双向到达，然后才接 MCU。若无法自动重连，先解决模块配对配置，固件不通过 KEY 自动执行配对。

HC-05 与 JDY-31B 的实际配对、PIN、AT 固件及射频重连尚需实机确认。

## 固件与操作

- 底座：Keil 打开 `Firmware/CloudLadder/MDK-ARM/CloudLadder.uvprojx`，生成 `CloudLadder/CloudLadder.hex`。
- 梯端：打开 `Firmware/LevelingBoard/Project/xproject.uvprojx`，生成 `Objects/xproject.hex`。不是 StepperSerial 的诊断镜像。
- 电脑：`py tools/pc_controller/controller.py COM7`，按实际板载 COM 修改。
- **F3**：立即停止点动并进入 IDLE，发送一次新的随机刷新 token；最多等待 6 s，梯端确认后提示本轮峰值已刷新。保持 IDLE，**R** 恢复点动；须松开所有点动键才重新使能。刷新失败时仍停车，OLED 不显示假零值，F3 可重试。
- OLED 第四行 `MAX: 12.3 DEG`，表示梯端本次上电/最近一次成功刷新后的最大有效倾角绝对值；负角同样计入峰值。初始/断连/传感器无效/清零等待显示 `MAX: --.- DEG`。
- 角度沿用现有调平 `Read_Angle()`，不是舵机角度也不是双轴总倾角。当前实际公式使用 -az 与 sqrt(ax²+ay²)，与旧注释存在差异；按当前安装姿态做水平零点和已知倾角复核，不能仅凭注释旋转传感器。

## 台架验收顺序

首次烧录/上电前将机构卸载并确认舵机运动空间；该梯端程序上电会回中并自动寻平。先不接步进负载测试通信。

1. **有线隔离验证**：模块暂时断开，两 MCU 的 PC10→对端 PC11 交叉，另接 GND；各自电源独立且共地。底座应在梯端开始采样后显示数值，目标 H/D、模式和电脑点动协议正常。通过后换回无线模块。
2. **峰值**：手动改变平台姿态，用可靠角度参照验证 0°、约 +10°、约 -15°（保持传感器安装关系）；倾角回落后 MAX 仍保留较大绝对值。不会因为 OLED 的 200 ms 刷新漏掉梯端采样到的短时峰值。动态加速度可能污染加速度计倾角，评估时以静态为主。
3. **清零**：按 F3，电脑先停车；看到 `ACK,TILT,PENDING,<token>` 不能视作成功，必须收到 `ACK,TILT,RESET,<token>`。平台平稳后开始下一次运动，MAX 从刷新后的新样本累计。持续按住 F3 不能重复清零。IDLE 下也可 F3。
4. **断连**：关 HC-05 或 JDY 电源，最后一条新遥测超过 1.5 s 后失效（加 OLED 刷新余量约 0.2 s）。断连期间改变梯端角度，恢复通信后应显示梯端保存的峰值。
5. **清零重试**：断连后 F3，5 s 底座超时、6 s 内 PC 提示失败，OLED 保持无效；恢复通信后再按 F3。相同 token 重发不重复清零，避免链路延迟擦除新峰值。失败后若迟到的匹配回显到达，可恢复显示并输出确认。
6. **传感器故障**：平台静止且舵机负载安全时断开 MPU 的信号，下一次失败采样上报 valid=0，OLED 失效；重接恢复有效采样后显示保留的峰值。沿用原调平故障行为，此任务没有改变电机安全策略。
7. **重启**：梯端复位会清空本轮峰值；底座复位不自动清零梯端。跨断电记录不在本协议范围内。

## 可重复的软件与注入测试

```powershell
gcc -std=c99 -Wall -Wextra -Werror tools/tests/test_tilt_protocol.c -o "$env:TEMP/test_tilt_protocol.exe"
& "$env:TEMP/test_tilt_protocol.exe"
py tools/tests/test_tilt_link.py
py -m py_compile tools/pc_controller/controller.py tools/serial_monitor/tilt_probe.py
```

USB-UART TX→底座 PC11、GND→底座 GND，断开模块 TX；`tilt_probe.py` 使用现有 pyserial 依赖：

```powershell
py tools/serial_monitor/tilt_probe.py COM8 --current 123 --peak 187
py tools/serial_monitor/tilt_probe.py COM8 --bad-crc
py tools/serial_monitor/tilt_probe.py COM8 --invalid
py tools/serial_monitor/tilt_probe.py COM8 --duplicate
```

第一项预期 MAX=18.7°；坏 CRC 不更新也不延长有效期；invalid 令其无效；重复 seq/token 仅首包接受，随后超时。对手工 `TILT,RESET,123` 可注入 `--token 123` 模拟回显，验证底座确认逻辑；真实梯端的 token 幂等还需两板测试。PC USART2 与此注入 UART 是两个独立端口。

底座 `.ioc` 登记 UART4，但 `TiltLink_Init` 和 IRQ 由用户模块管理；CubeMX 再生成时要保留这些 user-code 调用，并避免另生成 UART4 IRQ/HAL 初始化与自定义实现冲突。该项目已有时钟树与 .ioc 不一致的历史状态，本次构建以 C 源码为准。
