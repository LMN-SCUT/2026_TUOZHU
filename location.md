# 文件位置索引

| 路径 | 用途 |
| --- | --- |
| `README.md` | 项目目的、需求边界、现状与后续开发入口 |
| `.gitignore` | 忽略 Keil 构建产物和 CubeMX 临时生成文件 |
| `requirements_status.md` | 从开题资料提取的需求及实施节点状态 |
| `天际救援设计报告.docx` | 按校内赛设计报告模板编写的云梯控制系统设计报告 |
| `天际救援设计报告_结构与计算版.docx` | 补全九节方形套筒机构方案、R1—R7绳路及行程/推力计算的设计报告 |
| `hardware_interfaces.md` | 硬件器件和接线信息登记 |
| `communication_protocols.md` | 固件通信接口约定登记 |
| `changelog.md` | 变更与 AI 交接记录 |
| `instruction.md` | 项目文档与 Git 工作规范 |
| `Firmware/CloudLadder/CloudLadder.ioc` | STM32CubeMX 配置：STM32F407VET6、GPIO、I²C2、USART2 电脑线控、TIM10/PB8 舵机 PWM；K230 UART4 尚未配置 |
| `Firmware/CloudLadder/Inc/` | HAL 工程头文件和 MCU 配置 |
| `Firmware/CloudLadder/Src/` | HAL 主程序、时钟、外设/MSP 和中断初始化 |
| `Firmware/CloudLadder/Inc/serial_control.h` | 电脑 USART2 线控协议处理接口 |
| `Firmware/CloudLadder/Src/serial_control.c` | 线控模式切换、三轴速度帧解析、超时归零及应答 |
| `Firmware/CloudLadder/Inc/stepper_control.h` | 三步进轴控制接口 |
| `Firmware/CloudLadder/Src/stepper_control.c` | TIM6 定时步进脉冲与方向控制 |
| `Firmware/CloudLadder/Inc/oled_display.h` | OLED I²C 显示接口及平台倾角更新接口 |
| `Firmware/CloudLadder/Src/oled_display.c` | SSD1306 风格 128×64 OLED 初始化、文本绘制和模式/H/D/倾角页 |
| `Firmware/CloudLadder/Inc/status_indicator.h` | 板载 LED 与蜂鸣器状态提示接口 |
| `Firmware/CloudLadder/Src/status_indicator.c` | 按待机/遥控运动状态驱动红绿 LED 和间歇蜂鸣 |
| `tools/pc_controller/controller.py` | Windows 命令行键盘点动工具，通过 USART2 周期发送三轴控制帧 |
| `tools/pc_controller/requirements.txt` | 电脑端键盘控制工具的 Python 依赖 |
| `tools/serial_monitor/serial_monitor.ps1` | 串口监视器：只读打印下位机输出，改 `命令.txt` 后保存即发送；默认 COM6，可用第一个参数覆盖 |
| `tools/serial_monitor/串口监视.bat` | 双击启动串口监视器 |
| `tools/serial_monitor/命令.txt` | 要发送的命令，一行一条，保存即发出 |
| `原始硬件资料/42/TB6600升级版驱动器说明.pdf` | TB6600 光耦输入电流、ENA 与步进设置说明 |
| `Firmware/CloudLadder/Drivers/` | STM32CubeF4 HAL 与 CMSIS 驱动源文件（CubeMX 生成拷贝） |
| `Firmware/CloudLadder/MDK-ARM/CloudLadder.uvprojx` | Keil uVision 工程入口 |
| `Firmware/LevelingBoard/` | **调平板固件（独立 F407 核心板，StdPeriph）**：舵机 PB8/TIM10 + MPU6050 软件 I2C（PA6/PA7）+ 寻平/PID，全自动运行 |
| `Firmware/LevelingBoard/README.md` | 调平板的接线、编译、USB DFU 烧录方法与三条排查记录 |
| `Firmware/LevelingBoard/Robot/main.c` | 调平主程序：软件 I2C、MPU6050 读取、寻平状态机、PID 闭环、串口输出 |
| `Firmware/LevelingBoard/Project/xproject.uvprojx` | 调平板 Keil 工程入口 |
| `Firmware/StepperSerial/PROTOCOL.md` | 三轴步进串口控制协议：命令、响应、安全机制与速率换算 |
| `Firmware/StepperSerial/stepper_serial.h` | 三轴步进串口控制（HAL 版）接口，可整段替换 CloudLadder 的 stepper_control + serial_control |
| `Firmware/StepperSerial/stepper_serial.c` | 三轴串口控制（HAL 版）：TIM6、速度斜坡、点动、看门狗及 `I2C_SCAN` 命令 |
| `Firmware/StepperSerial/test.uvprojx` | Keil I²C 诊断测试工程；禁用电机/舵机动作，只用于扫描 MPU 与 OLED 总线 |
| `Firmware/StepperSerial/test_main.c` | 诊断固件入口：初始化 USART2/I²C2，接收 `I2C_SCAN` 并运行控制处理循环 |
| `Firmware/StepperSerial/servo.h` / `servo.c` | S5 舵机（PB8/TIM10_CH1）HAL 驱动：50 Hz、500–2500 µs、0–180° |
| `Firmware/StepperSerial/mpu6050.h` / `mpu6050.c` | MPU6050 HAL 硬件 I²C2（PB10/PB11）驱动、加速度读取与倾角计算 |
| `Firmware/StepperSerial/leveling.h` / `leveling.c` | 平台调平：Seek 寻平 + PI 闭环，全自动运行 |
| `D:\stm32cubemx` | 本机 STM32CubeMX 安装位置（不在仓库中） |
| `https://github.com/LMN-SCUT/2026_TUOZHU` | GitHub 项目仓库（本地 remote：`origin`，默认分支：`main`） |
| `原始硬件资料/开发板资料/04_开发板硬件原理图.pdf` | OpenCTR H60 原理图，核对板载硬件连接 |
| `原始硬件资料/开发板资料/05_开发板补充资料.pdf` | OpenCTR H60 开发手册，核对资源、EXP 引脚与电气信息 |
| `拓竹杯初赛开题(1).pptx` | 赛事及开题需求来源 |
| `模型文件/` | CAD/网格模型、切片文件和打印材料 |


## 最大倾角电脑中转

| 路径 | 用途 |
| --- | --- |
| `Firmware/Common/tilt_protocol.h` | 梯端 StdPeriph 与 PC 共用的 16 字节 CRC 遥测帧定义/解析 |
| `Firmware/LevelingBoard/Robot/tilt_sender.c/.h` | 梯端 JDY UART4 遥测、峰值统计和刷新 token 幂等处理 |
| `Firmware/CloudLadder/Src/serial_control.c` | 接收电脑转发的 `TILT,DATA` 并设置 OLED 数据有效期 |
| `tools/pc_controller/tilt_bridge.py` | JDY 蓝牙字节流解析、CRC 校验和底座文本帧生成 |
| `tools/pc_controller/controller.py` | 同时打开底座 USB COM 和 JDY 蓝牙 COM；F3 经蓝牙刷新、转发遥测 |
| `tools/tilt_link_test.md` | 双 COM 接线、启动命令、F3 与台架验证步骤 |
| `tools/serial_monitor/tilt_probe.py` | USB 注入 `TILT,DATA`，单独验证底座 OLED 与失效超时 |
| `tools/tests/test_tilt_protocol.c` | C 协议 CRC、帧恢复、损坏与范围测试 |
| `tools/tests/test_tilt_bridge.py` | PC 二进制帧解析、重同步、去重、刷新帧及 ASCII 转发测试 |
| `tools/tests/test_tilt_link.py` | 真实梯端发送状态逻辑的主机测试，不触及调平 PID |
