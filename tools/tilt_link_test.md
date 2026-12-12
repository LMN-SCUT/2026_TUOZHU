# 梯端最大倾角：电脑中转接线与测试

## 架构

梯端 MPU6050 → 梯端 F407 标准库调平程序累计峰值 → UART4 → JDY-31B 从机 → 蓝牙 SPP → Windows 蓝牙传出 COM（当前为 COM9）→ 同一个电脑遥控程序 → USB 串口（H60 当前为 COM6）→ 底座 HAL → OLED。

HC-05 不参与当前数据链路。JDY 的蓝牙“从机”角色只表示由电脑发起 SPP 连接，串口透传仍为双向。Windows 设置页只显示“已配对”并不代表未连接；打开传出蓝牙 COM 后已实测双向字节传输。

## 接线

| 梯端 F407 | JDY-31B 底板 | 说明 |
| --- | --- | --- |
| PC10 / UART4_TX | RXD | MCU 发给蓝牙 |
| PC11 / UART4_RX | TXD | 蓝牙发给 MCU，用于 F3 刷新请求 |
| GND | GND | 梯端信号共地 |
| 稳压 5 V | VCC | 用户照片中的底板标注 3.6–6 V；确认实际板型丝印 |

JDY UART 为 9600、8N1、无流控、3.3 V TTL。不要向 RXD 输入 5 V 逻辑。STATE/EN 不接；正常透传不要发 AT。梯端 MPU 使用 PA6/PA7 软件 I²C，舵机 PB8/TIM10，USART1 PA9/PA10 仍可作调试。底座不接蓝牙模块：PB10/PB11 继续接 OLED，USB/CH9102 USART2 PD5/PD6 接电脑。

## 电脑连接与启动

1. JDY-31B 上电并正常广播；不要让手机 SPP 助手同时连接它。
2. 在 Windows“更多蓝牙设置 → COM 端口”确认 `Slave 'Port'` 的**传出**端口（当前截图显示 COM9）。传入 COM10 不用。
3. 关闭所有占用 COM9、底座 USB COM6 的串口助手。只保留遥控程序打开两个端口。
4. 烧录底座 `Firmware/CloudLadder/MDK-ARM/CloudLadder.uvprojx` 的 `CloudLadder.hex`，梯端烧录 `Firmware/LevelingBoard/Project/xproject.uvprojx` 的 `Objects/xproject.hex`。梯端上电会回中并自动寻平，先卸载机构、确认舵机周围无干涉。
5. 启动：

```powershell
py tools/pc_controller/controller.py COM6 --tilt-port COM9
```

将 COM6/COM9 替换为本机实际端口。程序打开蓝牙 COM 时会发起 SPP 连接，并同时保持 H60 USB 线控。串口助手不能再占用这两个端口。底座启动后 OLED 收到有效帧应显示 `MAX: x.x DEG`；无遥测 1.5 s 后显示 `MAX: --.- DEG`。

`--tilt-port` 是可选参数。若 JDY 蓝牙 COM 不存在、打开失败或运行中断线，程序会提示并继续使用底座 USB 端口进行正常键盘遥控；倾角转发和 F3 刷新功能此时不可用。**底座 USB COM 是必需的**：若它报“找不到指定的文件/端口”，请先在设备管理器确认 H60/CH9102 当前 COM 号并替换 COM6；底座端口打不开时没有串口通道可发送电机控制。只做普通遥控可省略 `--tilt-port COM9`。

## 台架验收

1. **先验底座显示路径**（不需蓝牙/梯端）：

```powershell
py tools/serial_monitor/tilt_probe.py COM6 --current 123 --peak 187
```

OLED 应显示 `MAX: 18.7 DEG`，停止注入约 1.5 s 后回到占位符。也可发 `--invalid` 验证立即占位。

2. **验梯端无线遥测**：双端固件烧录，运行遥控程序观察 OLED；保持平台稳定，倾斜后回正，MAX 应保留较大的有效倾角绝对值。梯端现有 `Read_Angle()` 控制轴向和 PID 不作修改，先按实物安装姿态核对零点。
3. **验 F3 刷新**：程序按 F3 会先向底座发送零速度并切 IDLE，再经 COM9 发送带随机 token 的二进制刷新帧；梯端清零后在遥测回显 token。控制台显示确认后，MAX 按刷新后的有效采样重新累计。按 R 恢复 REMOTE；松开所有点动键后才重新使能。若没有 token 回显，显示不假报成功，F3 可重试。
4. **验链路失效**：运行中关闭 JDY 电源/断开 COM9，1.5 s 后 OLED 显示无效。重新连接后恢复梯端当前峰值。梯端复位会清空本轮峰值；底座重启不清除梯端峰值。
5. **保持安全**：蓝牙数据只更新 OLED，不控制电机；实测期间步进驱动断电或机构卸载。动态加速度会影响 MPU 倾角，先用静态姿态和量角器验数值。

## 软件验证

```powershell
gcc -std=c99 -Wall -Wextra -Werror tools/tests/test_tilt_protocol.c -o "$env:TEMP/test_tilt_protocol.exe"
& "$env:TEMP/test_tilt_protocol.exe"
py -m unittest tools/tests/test_tilt_bridge.py
py tools/tests/test_tilt_link.py
py -m py_compile tools/pc_controller/controller.py tools/pc_controller/tilt_bridge.py tools/serial_monitor/tilt_probe.py
```
