# 天际救援：3D 打印云梯

本项目面向拓竹杯「3D 打印云梯挑战赛」。装置在收纳状态放入 380×380×280 mm 检具箱，展开后将梯端平台送至背景墙目标高度，并在加载时维持平台水平和整机稳定。机械结构以 3D 打印承力件为主，软件负责运动控制、状态显示、安全停机和测试数据记录。

## 当前项目状态

现阶段已完成赛题需求基线梳理，并建立 STM32F407VET6 HAL 工程骨架。团队已确定 OpenCTR H60、两路 42 步进/TB6600、MG996、HC-05 和梯端 MPU6050；OLED 型号/接口仍待确认。固件目前只初始化外设，不实现动作或应用协议。

## 方案边界与软件职责

- 控制变幅、伸缩及平台调平，具体运动机构和执行器分配待机械/电气选型后确定。
- 提供线控或遥控输入；显示运行/等待状态、目标位置与平台倾角，并用 LED/蜂鸣器提示。
- 监测角度和运行状态，支持急停及故障停机；保存保持、加载阶段需要的测试数据。
- 采用状态机组织初始化、待机、运行、保持、收拢和故障状态；传感器/驱动接口确认后再实现。

## 项目文件

- `Firmware/CloudLadder/`：STM32CubeMX HAL 工程及 MDK-ARM 工程文件。
- `拓竹杯初赛开题(1).pptx`：赛事与项目开题资料。
- `模型文件/`：云梯 CAD/网格模型及打印切片文件。
- `requirements_status.md`：需求基线与实施节点。
- `hardware_interfaces.md`：硬件选型和接线登记。
- `communication_protocols.md`：软件通信协议约定登记。

## 后续开发入口

使用 STM32CubeMX 打开 `Firmware/CloudLadder/CloudLadder.ioc` 修改外设配置；使用 Keil uVision 打开 `Firmware/CloudLadder/MDK-ARM/CloudLadder.uvprojx` 构建。HC-05 UART4 文本接收测试驱动已实现，能解析模式命令并用板载 LED 指示；当前不驱动电机/舵机。手机联调可用支持 SPP 和 LF 行尾的 Android 蓝牙串口终端；自有手机 App 尚未包含在本仓库。K230 UART2 已初始化，视觉帧和运动安全状态机待实现。

本机 STM32CubeMX 安装位置记录为 `D:\stm32cubemx`；该路径不属于仓库，换电脑后需安装 CubeMX 和 STM32Cube FW_F4 V1.28.3。

## GitHub 仓库

项目远程仓库：<https://github.com/LMN-SCUT/2026_TUOZHU>（本地 remote 名称：`origin`，默认分支：`main`）。后续本地提交推送到 `origin/main`。
