# 天际救援：3D 打印云梯

本项目面向拓竹杯「3D 打印云梯挑战赛」。装置在收纳状态放入 380×380×280 mm 检具箱，展开后将梯端平台送至背景墙目标高度，并在加载时维持平台水平和整机稳定。机械结构以 3D 打印承力件为主，软件负责运动控制、状态显示、安全停机和测试数据记录。

## 当前项目状态

当前 `develop` 分支使用电脑通过板载 CH9102/USART2 虚拟 COM 口进行线控。根据实测，当前机构使用仰角和伸缩两台步进电机，不需要收线电机；固件与协议中的第三轴映射作为历史兼容记录保留。串口控制超时会将步频清零并回待机。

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

电脑 USB 连接 OpenCTR H60 板载通信口；CH9102 与 USART2 的内部接线为 TXD→PD6/RX、PD5/TX→RXD。协议和步进映射见 `communication_protocols.md`、`hardware_interfaces.md`。使用 Keil uVision 打开 `Firmware/CloudLadder/MDK-ARM/CloudLadder.uvprojx` 构建。K230 的 UART4 接口和自动视觉协议尚未配置、定义。

Windows 键盘点动工具位于 `tools/pc_controller/controller.py`。安装依赖后用 `py tools/pc_controller/controller.py COM7` 启动；方向键控制仰角，W/S 控制伸缩，D/A 为保留的收线通道，空格停止，F2 可在运行中设置或修改 OLED 显示用目标 H/D，Esc 停止并留在待机，R 恢复遥控，Ctrl+C 退出。待机时点动键无效并只提示一次；修改目标前程序会先停止电机。默认速度为 3200 steps/s，可用 `--elevation-rate`、`--extension-rate`、`--reel-rate` 分别设置。

当前固件在上电时初始化地址为 `0x3C` 的 OLED；屏幕显示模式、目标 H/D 和倾角占位值。OLED 独占 I²C2（PB10/PB11），梯端 MPU6050 使用 PA6/PA7 软件 I²C，已完成 OLED 显示测试。待机亮绿灯；遥控模式下电机有速度指令时亮红灯并以 500 ms 响/500 ms 停提示，电机停止时蜂鸣器关闭。LED、蜂鸣器和 OLED 均已上板验证，倾角数据接口待接入。

```powershell
py -m pip install -r tools/pc_controller/requirements.txt
py tools/pc_controller/controller.py COM7
```

启动前关闭串口调试助手以释放 COM 口。程序每 100 ms 发送最新三轴控制帧；松开按键会停止对应轴，空格锁止全部轴直到松开点动键。终端失去焦点时速度清零，恢复焦点后需先松开控制键再点动。物理正负方向和安全速度仍需在硬件台架上确认。

本机 STM32CubeMX 安装位置记录为 `D:\stm32cubemx`；该路径不属于仓库，换电脑后需安装 CubeMX 和 STM32Cube FW_F4 V1.28.3。

## GitHub 仓库

项目远程仓库：<https://github.com/LMN-SCUT/2026_TUOZHU>（本地 remote 名称：`origin`，主开发分支：`main`）。本次线控实现位于 `feature/wired-manual-serial-control`。
