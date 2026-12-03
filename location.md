# 文件位置索引

| 路径 | 用途 |
| --- | --- |
| `README.md` | 项目目的、需求边界、现状与后续开发入口 |
| `.gitignore` | 忽略 Keil 构建产物和 CubeMX 临时生成文件 |
| `requirements_status.md` | 从开题资料提取的需求及实施节点状态 |
| `hardware_interfaces.md` | 硬件器件和接线信息登记 |
| `communication_protocols.md` | 固件通信接口约定登记 |
| `changelog.md` | 变更与 AI 交接记录 |
| `instruction.md` | 项目文档与 Git 工作规范 |
| `Firmware/CloudLadder/CloudLadder.ioc` | STM32CubeMX 配置：STM32F407VET6、GPIO、I²C2、UART4/USART2、TIM8 PWM |
| `Firmware/CloudLadder/Inc/` | HAL 工程头文件和 MCU 配置 |
| `Firmware/CloudLadder/Src/` | HAL 主程序、时钟、外设/MSP 和中断初始化 |
| `Firmware/CloudLadder/Inc/bluetooth.h` | HC-05 测试驱动的初始化和主循环处理接口 |
| `Firmware/CloudLadder/Src/bluetooth.c` | UART4 中断接收、命令解析、ACK/NACK 回包和 LED 测试指示 |
| `Firmware/CloudLadder/Drivers/` | STM32CubeF4 HAL 与 CMSIS 驱动源文件（CubeMX 生成拷贝） |
| `Firmware/CloudLadder/MDK-ARM/CloudLadder.uvprojx` | Keil uVision 工程入口 |
| `Firmware/Leveling_StdPeriph/README.md` | 调平独立工程的说明：实测接线、控制原理与参数 |
| `Firmware/Leveling_StdPeriph/Robot/main.c` | 调平主程序：上电寻平 + PI + 误差限幅 + 传感器故障保护 |
| `Firmware/Leveling_StdPeriph/Robot/main_STABLE_v1.c` | 已验证稳定的备份版本 |
| `Firmware/Leveling_StdPeriph/Driver/` | 厂商 StdPeriph 驱动（舵机、按键、EEPROM、板载 IMU 等） |
| `Firmware/Leveling_StdPeriph/Libraries/` | STM32F4xx 标准外设库与 CMSIS |
| `Firmware/Leveling_StdPeriph/Project/xproject.uvprojx` | 调平独立工程的 Keil 入口 |
| `D:\stm32cubemx` | 本机 STM32CubeMX 安装位置（不在仓库中） |
| `https://github.com/LMN-SCUT/2026_TUOZHU` | GitHub 项目仓库（本地 remote：`origin`，默认分支：`main`） |
| `原始硬件资料/开发板资料/04_开发板硬件原理图.pdf` | OpenCTR H60 原理图，核对板载硬件连接 |
| `原始硬件资料/开发板资料/05_开发板补充资料.pdf` | OpenCTR H60 开发手册，核对资源、EXP 引脚与电气信息 |
| `原始硬件资料/HC-05/HC-05_Datasheet.pdf` | HC-05 串口蓝牙模块资料与 I/O 电气范围 |
| `拓竹杯初赛开题(1).pptx` | 赛事及开题需求来源 |
| `模型文件/` | CAD/网格模型、切片文件和打印材料 |
