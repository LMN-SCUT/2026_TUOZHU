# Changelog

## 2026-12-03 / 调平代码与文档更新为实机最终版
- Changed: `Firmware/Leveling_StdPeriph/Robot/main.c` 整体替换为实机验证通过的最终版（上电寻平 + PI + 误差限幅 + 传感器故障保护）；`Firmware/Leveling_StdPeriph/README.md` 同步重写，补入最终参数表、调参建议、与团队硬件文档的两处差异以及安全机制说明；`location.md` 更新该文件的用途描述。
- Decision: 参数定为 KP 0.35 / KI 0.35 / KD 0.02 / ERR_CLAMP 15 / OUT_MAX 80 / DEAD_BAND 0.5 / FILTER 0.40 / SLEW 2.5。控制器采用"上电寻平 + PI 维持"两段式，去掉了原先的方向自检（方向由 CFG_DIR 固定）；双轴取大者、单周期跳变保护两项因实机问题已废弃，理由写入 README。
- Verification: 实机跑通，稳态倾角在 0 度附近波动约 ±0.5 度，寻平后长时间保持不动；传感器拔线时能冻结输出并亮红灯，不会继续推舵机。步进电机尚未接入。
- Status/follow-up: 待迁移到 HAL 主线（舵机改 S5、IMU 改 I2C2）；本工程仍使用 PA6/PA7 软件 I2C，与 OLED SPI1 的冲突在迁移后消除。

## 2026-12-02 / 舵机调平实机验证（StdPeriph 独立工程）
- Changed: 新增 `Firmware/Leveling_StdPeriph/`，含调平主程序、厂商驱动、STM32F4xx 标准外设库与 Keil 工程，以及该目录的 `README.md`；更新 `location.md`；`hardware_interfaces.md` 的舵机与梯端 IMU 两行补充实测结论。
- Decision: 调平算法先在 StdPeriph 独立工程上实机调通，再移植进 HAL 主线，避免同时调试外设层和算法层。舵机改用 S5(PB8/TIM10)——实测 TIM8 通道无脉冲输出；IMU 暂用 PA6/PA7 软件 I²C 验证算法，迁移时改走 I²C2。
- Verification: 实机跑通，稳态倾角在 0° 附近波动约 ±1°，舵机指令变化 0.1~0.3 刻度；开机方向自检能识别正反装；断电重启后能自动就位。未做长时间连续运行和振动工况验证。
- Status/follow-up: 待迁移到 `Firmware/CloudLadder` HAL 工程；PA6/PA7 与 OLED SPI1 候选脚冲突，OLED 定型后需重新分配；单舵机只能修正一个轴的倾斜。

## 2026-11-30 / 项目启动与赛题需求基线
- Changed: 新建 `README.md`、`requirements_status.md`、`hardware_interfaces.md`、`communication_protocols.md`、`location.md`，记录项目目的、PPT 中的尺寸/质量/动作/评分约束、实施节点和文件索引。
- Decision: 以开题 PPT 为需求来源；当前目录无固件源码、无 Git 仓库、无板卡和外设选型，因此本次先建立可复用的项目基线，不虚构引脚、协议或控制参数。
- Verification: 使用 python-pptx 读取 28 页 PPT 文本并核对核心赛题数字；文档路径与现存模型目录对应。未进行固件编译或实物测试（当前没有源码和明确硬件接口）。
- Status/follow-up: C-01 完成；需团队确认控制板、执行器/驱动器、IMU、显示与操作/急停方案及最终机械模型，再登记接口并开始固件骨架。当前目录不是 Git 仓库，未创建提交。

## 2026-11-30 / 初始化项目 Git 仓库
- Changed: 初始化本地 Git 仓库；将项目基线文档、赛事资料、模型与打印文件纳入版本管理。
- Decision: 不配置远程或推送；硬件选型与总体思路已由团队确定，待整理的器件/接线资料将作为引脚分配依据。
- Verification: 检查 Git 状态与待提交文件；尚未创建提交。
- Status/follow-up: 首次提交待完成；收到硬件清单后更新接口表并进行引脚分配。

## 2026-11-30 / OpenCTR H60 候选引脚分配
- Changed: 更新 `hardware_interfaces.md`、`communication_protocols.md`、`requirements_status.md` 和 `location.md`；根据 OpenCTR H60 手册登记 HC-05 UART4、SPI1 OLED 条件映射、两路 STEP/DIR/EN 候选脚、MG996 舵机接口、板载 IMU/LED/蜂鸣器及限位/急停输入候选。
- Decision: 避开板载 QMI8658A 与 USB 调试 UART1；复用板载舵机、LED、蜂鸣器接口。急停必须有硬件切断路径。OLED/步进驱动器接口未有确切型号，映射明确标为候选，不作为可直接接线的最终表。
- Verification: 用 pdftotext 与渲染图核对 OpenCTR H60 手册 EXP J5 脚位和复用资源；核对 HC-05 数据手册 I/O 供电范围为 1.8–3.6 V。没有固件工程，未编译或上板验证。
- Status/follow-up: C-02 部分完成、C-03 候选映射已登记。需提供步进驱动器、OLED、外置梯端 IMU、限位/急停型号与手机 APP 协议后，才能最终核线和实现固件。

## 2026-11-30 / 登记 TB6600 与梯端 MPU6050 引脚
- Changed: `hardware_interfaces.md` 和 `communication_protocols.md` 更新为 TB6600 两路 STEP/DIR/EN 映射及 MPU6050 I²C2 PB10/PB11；限位改为 PA11/PA12，驱动使能改为 PA2/PA3；状态表记录 OLED 未确认。
- Decision: 保留板载 QMI8658A 作可选本体参考，梯端测角单独使用 MPU6050；避开 PB10/PB11 作为 TB6600 EN，释放给 I²C2。TB6600 光耦输入需按模块版本选驱动级，EN 极性不猜定。
- Verification: 对照 OpenCTR H60 EXP J5 引脚图核对 PB10/PB11、PA2/PA3、PA11/PA12、PD2 的引出和复用；静态审查引脚无重复分配。未接线、编译或上板验证。
- Status/follow-up: 等待 OLED 型号/接口、TB6600 模块版本和输入电气参数、MPU6050 模块供电/上拉细节、限位与急停回路确认后冻结接线表。

## 2026-11-30 / 确认有线 MPU6050 与 HC-05 UART 参数
- Changed: 更新 `hardware_interfaces.md`、`communication_protocols.md`、`requirements_status.md`，将梯端 MPU6050 确认为有线 I²C2，HC-05 带底板模块的 MCU UART 目标设为 115200、8N1，记录电池/降压模块由团队确认容量充足；登记步进电机 0.5/0.7 扭矩值但保留单位与型号待核。
- Decision: 手机 SPP 是透明无线串口链路，115200 配置针对 HC-05 与 STM32 的 UART 两端；步进扭矩不能唯一推导绕组电流，因此 TB6600 电流档不按扭矩猜测。
- Verification: 检查接口表中的线缆、电源、UART 和步进驱动安全说明；未做电气测量、编译或实物通信测试。
- Status/follow-up: 仍需记录步进电机型号/单位/相电流与线序、TB6600 模块版本、电源额定参数、MPU6050 模块 I²C 上拉/地址、限位/急停器件及 OLED 型号。

## 2026-11-30 / 划分通信协议范围
- Changed: 重整 `communication_protocols.md`，将协议分为手机—HC-05—主控 MCU 与 MCU—步进/舵机两类；登记已确认的 UART4、115200/8N1、SPP 透明传输和待确认的手机应用层协议。
- Decision: 本轮不臆造手机命令帧；MCU 到 TB6600/MG996 的控制接口待驱动实现后再按实际代码登记。MPU6050 I²C 作为板级外设链路单独说明。
- Verification: 文档检查通过，核对手机 SPP 透明字节链路与 MCU UART 配置边界；未进行模块 AT 配置或蓝牙收发实测。
- Status/follow-up: 等待手机 APP 命令/控件协议或确认自研 APP 后，再冻结应用层帧格式、命令集及失联处理。

## 2026-11-30 / 创建 STM32F407 HAL 工程骨架
- Changed: 新建 `Firmware/CloudLadder/` CubeMX/MDK-ARM HAL 工程；配置 TB6600 STEP/DIR GPIO、保持输入态的 EN 候选脚、限位/急停输入、MPU6050 I²C2、HC-05 UART4、MG996 的 TIM8 CH1 PWM、板载 LED/蜂鸣器；更新 README、硬件接口表、需求状态、location 和 `.gitignore`。
- Decision: 使用 STM32Cube FW_F4 V1.28.3 和 HSI 16 MHz，避免依赖未核实的板载外部晶振参数。步进 EN 保持 MCU 输入态；舵机 PWM 按 50 Hz/1500 µs 配置但不启动；蜂鸣器因有效极性未知而保持输入态；OLED 未确认，SPI1 不启用。工程只建外设初始化，不增加动作或通信应用逻辑。
- Verification: STM32CubeMX 生成成功；Keil uVision 5.14 / ARM Compiler 5.05u1 构建成功，0 errors、0 warnings，生成 AXF/HEX。核对 .ioc 与生成代码中的引脚映射。未在 OpenCTR H60 上下载、接线或进行电气/传感器测试。
- Status/follow-up: C-04 完成。待确认 TB6600 光耦驱动接口/EN 极性、电机铭牌相电流、MPU6050 模块上拉与 I²C 地址、限位与急停硬接线、OLED 型号后，再实现实际控制和通信逻辑。

## 2026-11-30 / 配置 GitHub 远程仓库
- Changed: `README.md` 和 `location.md` 登记项目仓库地址 `https://github.com/LMN-SCUT/2026_TUOZHU`、本地 remote 名称 `origin` 及默认分支 `main`。
- Decision: 远程仓库为空且 GitHub 默认分支为 `main`；将本地默认工作分支对齐到 `main`，后续推送目标为 `origin/main`。
- Verification: GitHub API 确认仓库公开且默认分支为 `main`；首次推送成功，新建 `origin/main` 并设置本地 `main` 跟踪该分支。
- Status/follow-up: 项目远程已就绪；后续提交推送至 `origin/main`。
## 2026-12-02 / 定义手机云梯命令并接入 K230 UART
- Changed: 更新 `communication_protocols.md`，定义 `FIXED`、`MANUAL`、`RETRACT`、`VISION` 四类手机模式命令及 LF 文本帧、ACK/NACK/STATE 响应草案；登记 K230 IO32/IO33 与主控 UART2 交叉接线。更新 `hardware_interfaces.md`、`requirements_status.md`、`README.md`、`location.md`；CubeMX 工程启用 USART2 异步 UART，PA2=TX、PA3=RX。
- Decision: 手机命令只选择四种高层模式，不直接发送电机动作；手动 D/H 单位为 mm，按赛题和实测行程限幅。UART2 占用原 TB6600 EN 候选脚，TB6600 ENA 不接 MCU，安全切断依赖独立硬件急停/断电回路。K230 应用数据协议留待视觉输出约定后定义。
- Verification: 由 CubeMX 生成 USART2 HAL 初始化，核对 PA2/PA3 复用及 115200、8N1；Keil MDK 构建通过（0 errors、0 warnings），协议命令和赛题目标范围静态检查通过。未做手机 APP、K230 或实物 UART 联调。
- Status/follow-up: 确认 APP 是否支持 LF 文本帧；确定固定模式 D/H 常量；确认 K230 实际板卡 IO32/IO33 电气与复用；定义视觉目标/就绪/失联帧并核验 TB6600 硬件急停链路。
- Verification: Keil MDK 构建通过，0 errors、0 warnings；协议解析静态审查覆盖 CRLF/LF、字段数、序号、手动范围、重复序号和缓冲溢出。未与手机 SPP 或实物 HC-05 联调。

## 2026-12-02 / 实现 HC-05 手机 SPP 测试驱动
- Changed: 新建 `Firmware/CloudLadder/Inc/bluetooth.h` 和 `Firmware/CloudLadder/Src/bluetooth.c`；加入 UART4 中断接收、LF/CRLF 帧解析、命令白名单、序号范围/目标校验、重复序号应答缓存、ACK/NACK 回传和板载 LED 模式指示。将 UART4 IRQ 配置写入 CubeMX NVIC 配置；更新通信、硬件、需求、README 和位置索引。
- Decision: 测试阶段只验证手机命令收发，不调用 TB6600/MG996 驱动；FIXED/MANUAL/RETRACT 以不同 LED 组合指示，VISION 闪烁后返回 NOT_READY。手机端先用 Android SPP 串口终端，自有 Android App 暂不在本仓库范围。
- Verification: Keil uVision 5.14 全量重建通过，0 errors、0 warnings，HEX 已生成；核对 UART4 115200/8N1、中断重接收、帧长度、CRLF、参数范围、重复序号和错误回包。未在 HC-05/OpenCTR 实物上联调。
- Status/follow-up: 用支持 LF/CRLF 行尾的 Android SPP 终端按协议示例验证 ACK/NACK 与 LED；确认手机端应用行尾设置和 HC-05 配对；后续再实现实际动作状态机和 K230 视觉帧。
