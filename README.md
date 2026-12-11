# 天际救援：3D 打印云梯

本项目面向拓竹杯「3D 打印云梯挑战赛」。装置在收纳状态放入 380×380×280 mm 检具箱，展开后将梯端平台送至背景墙目标高度，并在加载时维持平台水平和整机稳定。机械结构以 3D 打印承力件为主，软件负责运动控制、状态显示、安全停机和测试数据记录。

## 当前项目状态

初赛整机已完成验收。底座控制器通过板载 CH9102/USART2 虚拟 COM 口接收电脑线控；当前机构使用仰角和伸缩两台步进电机，不需要收线电机，历史第三轴映射保留兼容。固件在 500 ms 无有效控制帧后清零步频并回待机。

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

Windows 键盘点动工具位于 `tools/pc_controller/controller.py`。安装依赖后用 `py tools/pc_controller/controller.py COM7` 启动；方向键控制仰角，W/S 控制伸缩，D/A 为保留的收线通道，空格停止，F2 可在运行中设置或修改 OLED 显示用目标 H/D，Esc 停止并留在待机，R 恢复遥控，Ctrl+C 退出。待机时点动键无效并只提示一次；修改目标前程序会先停止电机。默认速度为 3200 steps/s，按 `+/-` 每次改变 500 steps/s，运行时调整范围 100–10000 steps/s；启动参数可设置 1–10000 steps/s。10000 是软件上限，高步频负载表现仍需实机复测。

初赛验收版本已验证电脑线控、OLED 的模式/H/D 显示、LED/蜂鸣器状态提示和平台调平。系统采用底座主控与梯端传感器控制器两块 STM32；梯端控制器就近读取 MPU6050，板间数据接口按实物集成方案配置。OLED 接底座主控 I²C2（PB10/PB11），地址 `0x3C`。步进脉冲更新频率为 20 kHz，对应配置上限 10000 steps/s；电脑遥控默认 3200 steps/s。高于已验证工作速度的负载表现仍需台架确认。

```powershell
py -m pip install -r tools/pc_controller/requirements.txt
py tools/pc_controller/controller.py COM7
```

启动前关闭串口调试助手以释放 COM 口。程序每 100 ms 发送最新三轴控制帧；松开按键会停止对应轴，空格锁止全部轴直到松开点动键。终端失去焦点时速度清零，恢复焦点后需先松开控制键再点动。物理正负方向和安全速度仍需在硬件台架上确认。

本机 STM32CubeMX 安装位置记录为 `D:\stm32cubemx`；该路径不属于仓库，换电脑后需安装 CubeMX 和 STM32Cube FW_F4 V1.28.3。

## GitHub 仓库

项目远程仓库：<https://github.com/LMN-SCUT/2026_TUOZHU>（本地 remote 名称：`origin`，主开发分支：`main`）。本次线控实现位于 `feature/wired-manual-serial-control`。


## 梯端最大倾角无线显示

`Firmware/LevelingBoard`（标准库）在有效调平采样中累计倾角绝对值峰值，经 UART4 PC10/PC11、JDY-31B 从机→HC-05 主机发到底座 `CloudLadder`（HAL）。正常透传为 9600/8N1；底座 OLED 第四行显示本轮 `MAX`，超时或传感器故障显示无效。遥控程序 F3 停车并清零本轮统计，等待梯端确认；R 恢复点动。不会自动清零、修改 PID 或控制步进安全策略。

协议见 `communication_protocols.md`，完整接线、HC-05 配对及有线/无线台架步骤见 [倾角链路测试说明](tools/tilt_link_test.md)。原 K230 UART4 候选已让位给蓝牙。无线配对及倾角安装零点仍需实机验证。
