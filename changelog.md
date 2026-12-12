# Changelog

## 2026-12-13 / 修复调平参数合入后 JDY 遥测未启动
- Changed: `Firmware/LevelingBoard/Robot/main.c` 恢复 `TiltSender_Init()`、有效/无效 `Read_Angle()` 采样上报与传感器初始化失败时的 UART4 发送处理；保留 `6ea44d7` 的 PID、寻平和轴向调整。
- Decision: 发现调平参数提交改写 `main.c` 时遗漏此前 JDY 遥测接入，导致 UART4 没有初始化且 `TiltSender_Sample()` 从未调用；因此模块虽然已连蓝牙，MCU 实际没有发帧。
- Verification: `tools/tests/test_tilt_link.py` 发送状态测试通过；Keil `xproject.uvprojx` 构建 0 错误、2 个既有未使用函数警告（`Read_Angle_Y`、`Avg_Angle`），成功生成 HEX；HEX/实物 UART4 输出待复测。
- Status/follow-up: 烧录最新 `xproject.hex`，COM9 串口助手切 HEX 后应约 200 ms 收到 16 字节 `A5 5A 11 ...` 帧；优先直接用 USB-TTL RX 监听 PC10/GND 隔离验证 MCU 输出，再接回 JDY 检查 OLED。


## 2026-12-13 / 恢复 H60 蜂鸣器运行提示
- Changed: `Firmware/CloudLadder/Src/status_indicator.c` 恢复遥控运行时 500 ms 响/500 ms 停的蜂鸣器提示；初始化和非运行状态仍将输出置低。此前运行时临时禁音到此结束。
- Decision: 恢复 develop 原有的声光状态反馈，不改红绿 LED、电机控制或调平程序。
- Verification: Keil CloudLadder 构建 0 错误、0 警告；实物声音尚需上板确认。
- Status/follow-up: 本地 develop 提交后推送 develop，并将该提交快进推送到 main。


## 2026-12-13 / 蓝牙遥测故障时保留 USB 键盘遥控
- Changed: `tools/pc_controller/controller.py` 将 JDY 蓝牙端口作为可选链路：启动时 COM 打不开、运行中读错误或 F3 写入失败时，仅禁用倾角转发/F3 刷新，保留底座 USB 线控主循环。接线测试说明注明底座 USB COM 必须有效、蓝牙 COM 可省略。
- Decision: 不让非关键遥测链路的故障停止电机控制程序；底座 USB 链路本身不可用仍无法遥控，需选择实际 H60/CH9102 COM。
- Verification: Python 编译检查通过；5 项 PC 桥/端口故障测试通过；未接硬件做 COM 中断实测。
- Status/follow-up: 需要重新检查底座 USB COM 号；JDY 不可用时可用 `py tools/pc_controller/controller.py <base-com>` 运行普通遥控。


## 2026-12-13 / 暂时禁用 H60 蜂鸣器提示
- Changed: `Firmware/CloudLadder/Src/status_indicator.c` 移除运行状态下蜂鸣器的 500 ms 间歇置位；初始化、运行和待机时均保持蜂鸣器低电平。`hardware_interfaces.md` 标注当前临时禁用。
- Decision: 只停用声音提示，不改变红绿 LED、遥控模式或电机状态逻辑；后续需要恢复时重新启用蜂鸣器驱动调用。
- Verification: Keil 5 构建 0 错误、0 警告；尚未上板验证无声状态。
- Status/follow-up: 本地 develop 修改；需上板确认蜂鸣器保持无声。


## 2026-12-13 / 调平板换大扭矩舵机后的整定（实战验证）
- Changed: `Firmware/LevelingBoard/Robot/main.c` 参数整定为 `CFG_DIR +1 / KP 0.22 / KI 0.25 / KD 0.02 / 滤波 0.40 / 死区 0.5° / 输出限幅 90° / 限速 1.5`，寻平三档由 `3.0/1.5/0.6` 降到 `1.5/0.8/0.3`；串口增加 `CCR` 列（定时器比较值，用于核对脉宽）。
- Decision: 更换大扭矩舵机后原参数（KP 0.35 / KI 0.35 / 限速 2.5 / 寻平 3.0）会出现"起步冲过头 + 到位后小幅晃动"。分别处理：起步过冲来自寻平步长过大 → 降三档步长；尾部小幅晃动来自积分项 → KI 0.35 → 0.25；同时把输出限幅由 80 放到 90，让舵机可用满 0~180° 行程。
- Verification: 实机运行，上电寻平后进入闭环，倾角稳定在死区内、舵机不再来回摆；推歪 10~15° 松手后能平稳回正、不冲过头。调平方向经实测确认为 `CFG_DIR = +1`。
- Status/follow-up: 水平点当前接近舵机行程一端（约 0° 附近），左右修正余量不对称；若后续调整机构，建议把舵机臂挪 2~3 个齿位，让水平点落在 90° 附近。**本次只改动 `Firmware/LevelingBoard/` 与 changelog，未触碰任何蓝牙/JDY 遥测与 H60 主控相关文件。**

## 2026-12-12 / 改用电脑双串口中转 JDY 倾角遥测
- Changed: 移除底座 UART4 `tilt_link` 接收模块，改由 USART2 接收 PC 转发的 `TILT,DATA`，更新 OLED 数据和 1.5 s 有效期；梯端 JDY/UART4 遥测发送与峰值/F3 token 复用原二进制协议。电脑 `controller.py` 新增 `--tilt-port`，并行读取蓝牙二进制 COM 和底座 USB COM，验证 CRC/序号后转发遥测；F3 先让底座进入 IDLE，再经蓝牙下发刷新请求并等 token 回显。更新 README、通信协议、接口/需求/位置记录、两块板 README、接线测试说明；探针工具改为 USB 注入底座文本帧；新增 PC 桥接测试。
- Decision: JDY-31B 是 Windows 可连接的 SPP 从机，底座不接 HC-05。PC 当前端口为 JDY 传出 COM9 与 H60 USB COM6（命令行可替换）；底座不再占 UART4。无蓝牙 COM 时键盘控制仍可运行，但倾角/F3 桥关闭。无效或超时显示占位，不影响步进控制或 PID。
- Verification: 底座 Keil 构建 0 错误/0 警告；梯端 Keil 构建 0 错误/0 警告；C CRC/帧解析、StdPeriph 峰值/刷新测试、Python SPP 字节解析/CRC/重复包/转发测试均通过；遥控器和工具 py_compile 通过；`git diff --check` 通过。
- Status/follow-up: 尚未刷入实物 MCU 验收完整链路。上板命令及安全测试顺序见 `tools/tilt_link_test.md`。保留之前本地两份 Keil IDE 设置和新增模型目录，均不纳入本次提交。


## 2026-12-11 / HC-05 与 JDY-31B 本轮最大倾角显示
- Changed: 新增 `Firmware/Common/tilt_protocol.h`、HAL `tilt_link.c/.h`、标准库 `tilt_sender.c/.h`；主控 main/串口协议/OLED 和梯端 main 接入遥测，两个 Keil 工程登记源码，底座 `.ioc` 登记 UART4。电脑 `controller.py` 新增 F3；新增 `tools/tilt_link_test.md`、`tilt_probe.py`、协议与状态机主机测试；同步 README、硬件接口、通信协议、需求状态和位置索引；忽略梯端构建产物。
- Decision: 底座 HC-05 主机、梯端 JDY-31B 从机，均用 UART4 PC10/PC11、9600/8N1；取消 K230 对该接口的候选占用。峰值为现有 `Read_Angle()` 有效角度绝对值，逐样本累计，保留既有 PID 和轴向。F3 先进入 IDLE，使用随机 token 请求梯端清零，匹配回显才确认；重复 token 幂等，1.5 s 无新帧/传感器故障/刷新未确认显示无效。梯端 UART 异步发送，TIM2 独立时基，不占用已有延时 SysTick。
- Verification: Keil 5 两端目标构建成功并生成 HEX；底座 0 错误/0 警告；梯端首次完整构建 0 错误、2 个既有未用函数警告（Read_Angle_Y、Avg_Angle），新增发送模块单独增量构建 0 警告。主机 GCC -Wall -Wextra -Werror 协议测试通过（CRC 标准向量、128 个单比特错误、帧恢复/越界）；真实发送/接收状态逻辑的 mock 测试通过（峰值、无效值、刷新幂等/重试/确认/超时、计时回绕）。电脑控制与注入脚本 Python 语法检查通过。
- Status/follow-up: 本地 develop 提交，不推送。HC-05 AT 固件、JDY PIN/波特率与实际配对、零点/已知角度、射频重连及有线/无线整机台架按测试说明验证。标准库当前公式与旧轴向注释不一致，本次未更改测量公式；不把峰值显示当作完整双轴安全检测。原有两份 Keil 本地设置及模型文件保留，未混入提交。


## 2026-12-06 / 调平板固件（独立核心板）入库
- Changed: 新增 `Firmware/LevelingBoard/`，把比赛版调平固件完整入库：`Robot/main.c`（舵机 PWM + MPU6050 软件 I2C + 寻平/PID 闭环）、`Driver/ax_*` 板级驱动、`Libraries/` 标准外设库、`Project/xproject.uvprojx`，以及说明接线/编译/烧录/排查的 `README.md`。
- Decision: 调平与步进拆成两块板，各自独立、互不通信。核心板用 USB 供电、USB DFU 烧录；主控 H60 只负责两轴步进与电脑遥控。按队长要求本次直接推送到 main（属于对"后续统一从 develop 开发"规则的一次性例外）。
- Verification: 该工程在本机 Keil 编译 0 Error 2 Warning（Code=8804）；核心板实机运行正常，串口输出 `WHOAMI=0x74`、`SEEK`、`A:/SERVO:` 数据流，比赛当天完成演示。
- Status/follow-up: H60 上读不到 MPU 的问题未根治，但不影响比赛（已改双板）。若将来要合并回单板，需先解决 H60 的 I2C 走线/上拉。

## 2026-12-07 / 初赛验收阶段收尾及步进上限调整
- Changed: 初赛整机验收结果登记到 `README.md`、`requirements_status.md` 和 `hardware_interfaces.md`；`communication_protocols.md` 与 `Firmware/StepperSerial/PROTOCOL.md` 同步为 ±10000 steps/s。CloudLadder 和 StepperSerial 的步进更新定时器改为 20 kHz、控制限幅改为 ±10000；Windows 键盘工具上限同步到 10000，默认值保持 3200 steps/s。
- Decision: 原 3200 steps/s 有实测稳定记录，继续作为启动默认值；10 ksteps/s 是软件配置上限，尚未进行该速度下的负载验证。按当前 168 MHz 时钟树，TIM6 使用 84 MHz 定时器时钟、PSC=83、ARR=49，得到 20 kHz 更新率；脉冲高低各占一个 tick，对应 10 ksteps/s 上限。
- Verification: Keil 5 编译 CloudLadder 与 StepperSerial I²C 诊断工程均为 0 错误、0 警告；`controller.py` 通过 Python 语法检查。未进行 10 ksteps/s 实机负载测试。
- Status/follow-up: 推送 develop 并合入 main 后，烧录 CloudLadder 验证遥控不再因 3200 steps/s 被范围拒绝；高步频从低到高逐级台架复测。

## 2026-12-06 / I²C 诊断加入卡线总线恢复
- Changed: 测试固件在每次 `I2C_SCAN` / `IMU_READ` 前重置 HAL I²C2；若 SDA 被从机拉低，临时切成开漏 GPIO 最多发 9 个时钟并补 STOP，再恢复 I²C2。恢复时报告实际 AF 模式下 PB10/PB11 电平。
- Decision: 扫描测试中 HAL 错误可能让句柄或从机停在 BUSY 状态；独立恢复后再读，避免连续试读只重复同一超时。PB10/PB11 无 MCU 内部上拉，硬件须提供外部上拉。
- Verification: Keil 5 构建 `test.uvprojx`，0 错误、0 警告；未烧录，恢复是否能释放实际传感器仍待上板验证。
- Status/follow-up: 烧录新 `test.hex` 后复测 `IMU_READ`；若 `I2C_RECOVERY` 后线路仍为 `HL`，检查 SDA 被拉低原因；若 AF 模式静态线路不为 `HH`，确认外部上拉和布线。

## 2026-12-06 / 扩展 MPU6050 间歇读取诊断
- Changed: `IMU_READ` 在初始化成功后连续输出 5 组加速度/倾角数据；初始化失败时报告最后失败寄存器、HAL 状态和 I²C 错误码，再对 WHO_AM_I 做 10 次重读并统计有效值、0x00/0xFF 次数及 HAL 错误码。每次试读前重新初始化 MCU 的 I²C2，并报告线路空闲电平。
- Decision: 保持诊断固件不启用调平、舵机或电机动作；在重复读取间清除 HAL 外设状态，以区分外设状态锁定与持续的总线/传感器故障。
- Verification: Keil 5 重建 `test.uvprojx`，0 错误、0 警告；未烧录，尚无重复读取统计。
- Status/follow-up: 烧录新 `test.hex` 后发送 `IMU_READ`，根据 `IMU_RESULT`、`IMU_PROBE`、`IMU_DATA` 返回内容判断读写稳定性。

## 2026-12-06 / 增加 MPU6050 单次数据读取测试命令
- Changed: I²C 诊断固件增加 `IMU_READ`，在主循环中初始化 MPU6050 并读取 WHO_AM_I、三轴加速度和倾角；以整数单位返回数据和失败状态，不启动调平、舵机或电机。
- Decision: 用真实寄存器读取区分“地址 ACK”与“数据可读”，测试仍限定在 I²C 诊断镜像。
- Verification: Keil 5 重建 `test.uvprojx`，0 错误、0 警告；未烧录，尚无板上 `IMU_DATA` 结果。
- Status/follow-up: 烧录新的 `Objects/test.hex` 后发送 `IMU_READ`，根据 WHO_AM_I、轴数据和失败状态确认传感器数据链路。

## 2026-12-06 / MPU6050 与 OLED 改用共用硬件 I²C2
- Changed: `I2C_SCAN` 诊断仅扫描硬件 I²C2（PB10/PB11），检查 0x08–0x77 共 112 个地址；MPU6050 寄存器读写改用 HAL `hi2c2`，与 OLED 共用总线。同步修正硬件接口、协议和位置记录。
- Decision: OLED 预期地址为 0x3C，MPU6050 由 AD0 决定为 0x68/0x69；扫描只报告总线 ACK，不判定数据寄存器或调平状态。
- Verification: 使用 Keil 5 重建 `Firmware/StepperSerial/test.uvprojx`，0 错误、0 警告；正式调平应用与开发板上的 MPU 数据读取尚未验证。
- Status/follow-up: 先烧录 I²C 诊断 `test.hex` 检查 PB10/PB11 的响应地址；确认后再烧录完整调平固件测量角度。

## 2026-12-06 / 补齐并构建 I²C 诊断测试工程
- Changed: 完整配置 `Firmware/StepperSerial/test.uvprojx`，加入 HAL/CMSIS、启动文件、MPU/I²C 扫描、OLED 与串口入口；新增 `test_main.c` 并将旧 OLED 状态读取接口桥接到 StepperSerial。定义 `STEPPER_SERIAL_I2C_SCAN_ONLY`，测试镜像禁用调平与舵机启动并拒绝运动命令；Keil 对象文件和用户工作区状态加入忽略规则。
- Decision: 扫描测试镜像不驱动步进电机或舵机，保留 OLED 初始化和 USART2/I²C2；真实调平功能仍由正常固件使用。
- Verification: 使用 `D:\keil 5\UV4\UV4.exe` 构建 `test.uvprojx`，0 错误、0 警告，生成 `Objects/test.axf` 与 `Objects/test.hex`。未烧录，未取得硬件扫描地址。
- Status/follow-up: 将 `test.hex` 烧录后关闭电脑遥控程序，通过 USART2 发送 `I2C_SCAN`；把串口结果反馈以确认 MPU 和 OLED 实际地址。

## 2026-12-06 / 增加双 I²C 总线在线扫描诊断
- Changed: `Firmware/StepperSerial/stepper_serial.c` 增加串口命令 `I2C_SCAN`；分别扫描 PA6/PA7 软件 I²C 和 PB10/PB11 硬件 I²C2 的 0x08–0x77 地址，报告线路电平、检查数量和 ACK 地址；扫描前停止电机并进入 IDLE。MPU 扫描不先做总线恢复，以保留卡线状态供诊断。
- Decision: 两条总线分开扫描，每条最多探测 112 个标准 7 位地址，共 224 次；仅返回 ACK 地址，不将应答等同为传感器数据有效。
- Verification: 源码通过主机 GCC 语法检查（CMSIS 头文件有主机指针宽度告警）；Keil/ARM 目标构建和板上扫描待执行，未观察到硬件扫描结果。
- Status/follow-up: 烧录后通过串口以 115200 8N1 发送 `I2C_SCAN`；将回传的 `I2C_RESULT` / `I2C_DEVICE` 发回以判断 MPU 与 OLED 是否在线。

## 2026-12-06 / 倾角显示到 OLED
- Changed: `stepper_serial.c` 在每 20 ms 的调平步进后调用 `OledDisplay_SetTiltTenths()`，把 `Leveling_GetAngle()` 换算成 0.1° 单位送到 OLED 的 TILT 行；传感器连续失败（`MPU6050_FailCount() > 3`）时传 `valid=false`。
- Decision: OLED 屏上本来就有 `TILT: x.x DEG` 这一行和对应的 setter，只是从没有人调用它（之前没有 IMU 代码）。直接复用，不新增界面、不改 `oled_display.c` 的任何逻辑。
- Verification: 整链编译 0 Error 0 Warning，Code=18634。未烧录实测（当时 USB 未连接）。
- Status/follow-up: 烧录后 OLED 第四行应实时显示平台倾角；MPU 掉线时该行显示为无效状态。

## 2026-12-06 / 新增串口监视器工具
- Changed: 新增 `tools/serial_monitor/`——`serial_monitor.ps1`、`串口监视.bat`、`命令.txt`。只读打印下位机输出；修改 `命令.txt` 并保存即把其中每一行发出去（自动补 CRLF）。
- Decision: 原脚本自动查找 **CH340** 端口、找不到就退回 COM4，而本板是 **CH9102**，等于必然连不上；且调平/控制数据已从 UART1(COM5) 移到 USART2(**COM6**)。改为**默认 COM6**，可用第一个参数覆盖。另发现原文件是 UTF-8 无 BOM，脚本里的中文文件名 `命令.txt` 会被 PowerShell 5 按 ANSI 误读、发命令功能实际不可用——已补上 **UTF-8 BOM**。
- Verification: 脚本可正常启动并尝试打开 COM6（当时 USB 未连接故报端口不存在，符合预期）。未做实际收发验证。
- Status/follow-up: 接上 USB 后双击 `串口监视.bat` 即可；若串口被遥控程序占用需先退出遥控。

## 2026-12-05 / 补全九节套筒机构方案与理论计算
- Changed: 新增 `天际救援设计报告_结构与计算版.docx`，补齐九节方形嵌套结构、R1—R7独立绳路、无孔外挂件、四角均力悬吊及行程/推力估算；更新目录页码并登记文件位置。
- Decision: 保留原报告文件；报告明确 8 倍为行程/速度放大，推力需求随之增加。钢丝防跳槽为已实测方案，整机承载、机械锁定和断电保持仍待验证；未写入视觉内容。
- Verification: 对照最新渲染逐页检查，11页总长（含封面、摘要、目录，正文8页），目录页码与正文分页一致；检查无视觉/K230及未完成占位字样，表格无截断。计算为理论估算，未进行整机负载实测。
- Status/follow-up: 按报告流程完成低速空载和逐级加载试验，记录断电保持、绳索/卡箍状态及整机下沉量。
## 2026-12-05 / 完成云梯控制系统设计报告
- Changed: 新增 `天际救援设计报告.docx`；按校内赛报告模板撰写系统方案、赛题指标、接口与程序设计、已验证功能及比赛测试流程，并保留“云梯结构设计”空白章节。`hardware_interfaces.md`、`communication_protocols.md`、`requirements_status.md`、`README.md` 注明收线电机经实测无需使用，保留原引脚与协议记录；同步记录仰角0.7 N·m、伸缩0.5 N·m及3200 step/s实测稳定信息，更新IMU软件I²C（PA6/PA7）与OLED独立I²C2（PB10/PB11）接线和LED/蜂鸣器验证状态；`location.md` 登记报告位置。
- Decision: 当前实物控制轴为仰角与伸缩两台步进电机；报告不包含视觉相关内容，目标H/D只用于显示。
- Verification: 对照赛题PDF、项目硬件/通信/需求文档和固件撰写；模板及最终DOCX均完成渲染检查，最终报告10页（含封面、摘要、目录和7页正文），摘要220字；目录页码与最终分页一致，未见模板示例或视觉相关内容。
- Status/follow-up: 伸缩轴扭矩余量与整机加载、保持、下沉、收纳时间按报告中的比赛测试流程继续记录。
## 2026-12-05 / 收线轴停用，确认两台电机的扭矩归属
- Changed: `hardware_interfaces.md` 更新三轴状态——**仰角轴 0.7 N·m、伸缩轴 0.5 N·m（均已确认并实测）**；**收线轴本版不使用**，物理上不接电机与驱动器，固件保留三轴定义。
- Decision: 机构调整后不再需要收线功能。刻意不改固件：保留三轴框架后，未接的轴位置恒为 0、发命令不动作，对另外两轴无影响，改代码反而引入风险。
- Verification: 无代码改动，无需重新编译。
- Status/follow-up: 电源负载相应减轻（保持电流由约 4.5 A 降到约 3 A）。若后续要彻底移除，再改协议与遥控程序。

## 2026-12-05 / 最终采用方案 B（修正上一节的错误结论）
- Changed: `leveling.c` 参数改为方案 B —— **KP 0.35 / KI 0.28 / KD 0.01 / 滤波 0.25 / 死区 0.5°**。
- Decision: 上一节仅凭 `LV` 每秒采样得出的"方案 B 更差"结论是错的。用户以肉眼观察确认方案 B 的实际表现最好——舵机不再持续微动、观感最稳。**1 Hz 的采样只能看到离散点位，无法反映连续运动的主观观感，这类判断应以真人观察为准。**
- Verification: 整链编译 0 Error 0 Warning，Code=18558；实机烧录后用户确认效果好。
- Status/follow-up: **方案 B 定为比赛版**。hex 另存为 `D:\电赛\dian\云梯HAL_调平_方案B.hex`。git tag `leveling-stable-20261205` 仍指向 0d2899d，如需以 B 为基线应另打 tag。

## 2026-12-05 / 两轮调参失败，回退到 0d2899d
- Changed: `leveling.c` 参数整体回退到 `0d2899d`（KP 0.35 / KI 0.35 / KD 0.02 / 滤波 0.40 / 死区 0.5°）。
- Decision: 试了两个方向都被实测否定——① KI 0.20 + KD 0.06：舵机摆幅从 6° 恶化到 19°；② KI 0.28 + KD 0.01 + 滤波 0.25：摆幅 8°，平台典型摆动从 ±2° 恶化到 ±4°。说明在 IMU 噪声未解决的前提下，PID 参数已经处在一个合适区间，继续盲调只会更差。
- Verification: 各版本实测对比——0d2899d：平台 ±2°、尖峰 6°、舵机 6°；KI0.20/KD0.06：±4°、30°、19°；方案B：±4°、16°、8°。已烧回 0d2899d，整链编译 0 Error 0 Warning，Code=18550。
- Status/follow-up: **0d2899d 定为比赛版**（git tag `leveling-stable-20261205`）。剩余的中幅偶发摆动来自 MPU6050 采样噪声与偶发 I2C 失败，属接线问题；待接线可靠后再调参才有意义。

## 2026-12-05 / 死区回到 0.5°，并加入控制频率诊断
- Changed: `CFG_DEAD_BAND` 1.0° → **0.5°**；`LV` 上报增加第 5 个字段——每秒实际执行的控制次数，用于确认控制频率。
- Decision: 实测死区 1.0° 反而更差（平台摆动 ±5°），0.5° 更好（±1°）。原因：死区越大，控制器只在误差已经很大时才动作，一动作就是一次大修正，过冲更大，形成更大振幅的极限环。小死区是"频繁的小修正"，反而更平稳。此前建议放宽死区是判断错误。
- Verification: 实测控制频率稳定在 **50 Hz**（与验证版一致），舵机 PWM 参数与厂商库逐项一致（预分频 167 / 周期 19999 / 脉宽映射 1500±1000µs），PID 参数与算法逐行一致。平台精度 ±1°，稳态无发散。
- Status/follow-up: 剩余舵机微动来自 PID 对 0.5° 级 IMU 噪声的持续修正，属正常闭环行为；降低噪声（改善接线）即可进一步减小。

## 2026-12-05 / 寻平降速、死区保持、死区放宽到 1.0°
- Changed: `leveling.c` 三处调整——① 寻平三档 3.0/1.5/0.6 → **1.2/0.6/0.25**，进入闭环阈值 1.0° → 1.5°，最大循环 600 → 900；② 死区内**保持上一次 PID 输出**（原来是清零）；③ 死区 0.5° → **1.0°**。
- Decision:
  1. 寻平原参数在 HAL 工程里会甩到 ±50°（舵机 3°/周期 = 150°/s，平台惯性跟不上，冲过头再反向），降速后寻平从 47.7° 平稳走到 -7°，不再甩。
  2. **发现原版（含 2026-12-03 验证版）的一个缺陷**：误差进入死区时 `out` 被清零，舵机指令变成中位 90°，把平台重新拉歪，误差变大又被拉回 57°，形成来回追。改为死区内保持上一次输出。
  3. 修完后平台稳定在 ±0.55°，但倾角正好卡在 0.5° 死区边界上，每周期进出一次、舵机每秒被改几次，肉眼看仍在抖。死区放宽到 1.0° 让它在死区内稳定保持。
- Verification: 整链编译 0 Error 0 Warning，Code=18522。实机复测：寻平平稳、平台 ±1°、舵机波动显著减小，但仍受 IMU 偶发跳变影响（单次 2~20° 尖峰）。
- Status/follow-up: 残余抖动主要来自 MPU6050 采样尖峰与偶发 I2C 失败（日志末尾失败计数每秒 +50、倾角冻结），属接线接触问题，**已确认由本人在赛前处理**，软件侧不再针对它做剔除。

## 2026-12-05 / OLED 刷新限流到 200 ms
- Changed: `oled_display.c` 的 `OledDisplay_Process()` 增加 200 ms 限流，未到时间直接返回。
- Decision: 整屏刷新在 100 kHz I2C 下要十几毫秒，会显著拉长主循环周期，直接挤占调平闭环的节拍。限流后显示仍可读（5 次/秒），但控制周期更稳定。
- Verification: 整链编译 0 Error 0 Warning，Code=18518。待实机复测舵机是否还可见摆动。
- Status/follow-up: 若仍不够，可进一步降到 500 ms，或把 OLED 刷新从主循环挪到空闲时做。

## 2026-12-05 / 恢复实测 dt（不含坏点剔除）
- Changed: `leveling.c` 的闭环重新使用实测 dt（`HAL_GetTick` 差值，夹在 5~100 ms），速率限幅按 `dt/0.02` 折算。坏点剔除**不恢复**。
- Decision: 上一轮把"实测 dt"和"坏点剔除"一起回退了，但只有后者是坏的。对比两组实测数据——带实测 dt 时稳态 1.3~4.1（0.13~0.41°）、仅 1 个尖峰；改回固定 dt 后稳态 ±1°、却有 4 个尖峰（34.3/15.2/20.5/-13.6）。原因是主循环还要跑串口解析和 OLED 刷新，实际周期比 20 ms 长，固定 dt 会放大微分项，一个噪声点就把舵机踢一下。
- Verification: 整链编译 0 Error 0 Warning，Code=18514。待实机复测。
- Status/follow-up: 坏点剔除的设计缺陷已记录在上一节——它会在首帧为毛刺时锁死基准，不得直接恢复，若要重做必须带连续丢弃计数自解锁。

## 2026-12-05 / 调平回退到 2026-12-03 验证版逻辑
- Changed: `leveling.c` 整体回退，恢复与 `leveling_FINAL_20261203.c` 一致的实现：固定 20 ms 周期、固定 dt=0.02、不做坏点剔除，滤波 0.40 / 死区 0.5 / 误差限幅 15 / 输出限幅 80 / 积分限幅 400 / 速率限幅 2.5、寻平 3.0-1.5-0.6。保留 168 MHz 主频。
- Decision: 本轮先后加的"实测 dt"和"单周期跳变剔除"都未在实机验证就上线，导致问题。跳变剔除更是引入死锁：进入闭环的第一帧若恰为传感器毛刺（实测 -21.9° 突变为 73.5°），该帧被无条件接受成为基准，之后所有真实读数都因超差被丢弃，控制器对着假误差持续积分，舵机一路顶到底（日志中 LV 倾角恒为 735、舵机 793→268）。比赛在即，先回到已验证的稳定版本。
- Verification: 整链编译 0 Error 0 Warning，Code=18398。待实机复测。
- Status/follow-up: 已知残留问题——由于 HAL 主循环里还有 OLED 刷新，20 ms 节拍不严格，闭环可能有轻微摆动。接受该折中，优先保证不失控。

## 2026-12-05 / 调平闭环加单周期跳变剔除
- Changed: `leveling.c` 的闭环阶段增加坏点判断——相邻两次采样差值超过 5° 时按坏点丢弃，沿用上一次的值；寻平阶段不做这个判断。
- Decision: 实测日志里出现 `4.1° -> 13.7° -> -1.8°` 这样的单次尖峰，而滤波系数 0.40 会把这一次异常放大成约 4° 的误差跳变，推着舵机猛动、平台过冲，再反向修正，形成约 10 秒周期的来回摆动（舵机角度在 54~71° 之间摆）。保持阶段平台不可能 20 ms 内真转 5°，所以可以安全剔除。寻平阶段平台确实在快速移动，不能套用（历史上因此踩过坑）。
- Verification: `leveling.c` 编译 0 warning；整链编译 0 Error 0 Warning，Code=18558。待实机复测舵机是否停止摆动。
- Status/follow-up: 若仍有小幅高频抖动，下一步调大死区（当前 0.5°）或降低滤波系数。

## 2026-12-05 / HAL 工程主频由 16 MHz 提到 168 MHz
- Changed: `main.c` 的 `SystemClock_Config` 打开 PLL（HSI 16 MHz → PLLM 16 / PLLN 336 / PLLP 2 = 168 MHz），APB1 4 分频、APB2 2 分频，Flash 等待 5 周期。同步调整：TIM10 预分频 15→167（维持 50 Hz / 1 µs 分辨率），TIM6 预分频 15→83（维持 10 kHz 步进节拍），软件 I2C 延时 20→120 圈（维持约 100 kHz）。`mpu6050.c` 另加 I2C 总线恢复（9 个时钟 + STOP），解决从机拉死 SDA 后无法再通信的问题。
- Decision: 调平参数是在标准库工程 168 MHz 下标定的；HAL 工程原先直接用 HSI 16 MHz，主循环慢 10 倍、控制周期抖动被放大，导致迁移后调平在 ±3° 游走。提速到 168 MHz 是为了让运行条件与标定时一致，而不是改算法。
- Verification: 4 个模块单独编译 0 warning；整链编译 0 Error 0 Warning，Code=18514。待烧录实测调平稳态精度与步进速度是否仍为设定值。
- Status/follow-up: 主频改动影响全局，需复验 ① 步进速度是否为设定值（TIM6 已按新主频重算）② 串口 115200 是否正常 ③ OLED 是否仍正常。若 CubeMX 工程后续重新生成，需注意 `.ioc` 里仍是 16 MHz，会覆盖此改动。

## 2026-12-05 / 调平 PID 改用实测周期
- Changed: `leveling.c` 的闭环每步使用实测 dt（`HAL_GetTick` 差值，夹在 5~100 ms），替代原先写死的 0.02 s；速率限幅按 `dt/0.02` 折算，保证不同周期下实际转速一致。
- Decision: 改到 PA6/PA7 独立总线后，调平已能收敛，但稳态在 ±3° 左右慢速游走（对比验证版的 ±0.5°）。日志里出现 1 秒内倾角跳变 7° 的现象，说明采样时刻与舵机动作未对齐；主循环还要跑 OLED 刷新，周期在 20~50 ms 波动，而 PID 仍按固定 20 ms 计算，导致积分偏慢、微分抖动。
- Verification: `leveling.c` 单独编译 0 warning；整链编译 0 Error 0 Warning，Code=18418。待烧录复测稳态精度。
- Status/follow-up: 若仍不够稳，下一步把控制节拍搬到固定定时器里，彻底消除周期抖动。

## 2026-12-05 / MPU6050 改到 PA6/PB7 软件 I2C（解决调平振荡）
- Changed: `mpu6050.c` 从 HAL 硬件 I2C2（PB10/PB11）改为**软件 I2C（SCL=PA6，SDA=PA7）**，GPIO 开漏+上拉、直接写 BSRR/IDR，延时 20 圈（16 MHz 下约 80 kHz）。`hardware_interfaces.md` 同步更新引脚与共用总线说明。
- Decision: 实机调平时出现"能调平但振荡、收敛慢"。根因是 MPU6050 与 OLED 共用 I2C2，OLED 刷屏（100 kHz 下数毫秒）会打断姿态采样，使控制周期在 20–50 ms 间抖动，而 PID 的 dt 按 20 ms 固定计算，积分变慢、微分抖动。改到独立总线的 PA6/PA7，与 2026-12-03 验证通过的调平版本硬件路径完全一致；同时不占用 I2C2，OLED 独占。
- Verification: `mpu6050.c` 单独编译 0 error 0 warning。待烧录实测振荡是否消除。
- Status/follow-up: 若仍有振荡，下一步把 PID 的 dt 改为实测时间，并把控制节拍放到定时器里。

## 2026-12-05 / 调平功能移植到 HAL（全自动）
- Changed: 新增 `Firmware/StepperSerial/servo.c/.h`（S5 舵机 PB8/TIM10_CH1，50 Hz、500–2500 µs、0–180°）、`mpu6050.c/.h`（HAL 硬件 I2C2 PB10/PB11，与 OLED 共用总线，探测 0x68/0x69 且不校验 WHO_AM_I，兼容克隆片）、`leveling.c/.h`（Seek 寻平 + PI 闭环）。`stepper_serial.c` 在初始化时自动启动调平，并在主循环里每 20 ms 推进一次。
- Decision: **调平全自动运行，不设启动命令**：上电舵机回中位 → 初始化 MPU6050 → 寻平 → 直接进入闭环保持。控制参数沿用 2026-12-03 实机验证值（KP 0.35 / KI 0.35 / KD 0.02 / 误差限幅 15 / 输出限幅 80 / 积分限幅 400 / 死区 0.5 / 滤波 0.40 / 速率限幅 2.5 / 周期 20 ms，寻平 3.0-1.5-0.6 三档）。原版的阻塞式寻平改成非阻塞状态机，避免卡住串口收发。
- Verification: 4 个模块单独编译 0 error 0 warning；整链编译 0 Error 0 Warning，Code=19118。控制逻辑与原版逐行对应。**尚未上电实测**，MPU6050 与舵机硬件就位情况待确认。
- Status/follow-up: 需实机确认 ① 舵机是否接在 S5、② MPU6050 是否已接到 PB10/PB11、③ 上线后方向（CFG_DIR）与倾角符号是否正确。每秒上报一行 `LV,<倾角×10>,<舵机角×10>,<状态>,<I2C失败数>` 便于调参。

## 2026-12-05 / 步进转速提升到 3 转/秒
- Changed: `Firmware/StepperSerial/stepper_serial.h` 速度上限 300 → **5000 步/秒**，加速度 1500 → **20000 步/秒²**；`stepper_serial.c` 的 `CTRL` 范围检查同步放宽到 ±5000，TIM6 中断内的 GPIO 操作由 `HAL_GPIO_WritePin` 改为直接写 `BSRR`（减少中断开销）。`hardware_interfaces.md` 新增「步进电机绕组接法」章节，记录 0.5 N·m 与 0.7 N·m 两种电机/线材的实测相通关系与接线表。
- Decision: 5000 步/秒是当前脉冲生成方式（1 脉冲占 2 个 tick @10 kHz）的物理上限；8 细分下 5000 步/秒 ≈ 187 转/分，3 转/秒 = 4800 步/秒正好落在范围内，因此本轮不改细分、不改定时器频率。若后续仍需提速，再考虑降低细分或提高 TIM6 频率。
- Verification: `stepper_serial.c` 用工程同款 ARMCC 5 单独编译 0 error 0 warning；待烧录实测 3 转/秒能稳定运行。
- Status/follow-up: 高转速下 12 V 供电扭矩衰减明显，需实机逐步加档确认不丢步的速度上限。

## 2026-12-04 / 线控分支合并进 main（PR #3）
- Changed: 通过 PR #3 把 `feature/wired-manual-serial-control`（19 个提交）与 `stepper-serial-control`（协议文档 + HAL 版步进移植）合并进 main，合并提交 `fa64289`。main 自此包含 HAL 三轴线控、OLED 显示、状态指示、Python 键盘遥控、TB6600 资料、三轴步进串口协议与 HAL 版参考实现。
- Decision: 线控分支才是当前主线，main 此前落后 19 个提交；本次一次性对齐，避免后续在过期基线上开发。**后续统一从 `develop` 分支开发，不再直接向 main 提交。**
- Verification: 合并后工程整链编译通过（临时工程副本，0 Error 0 Warning，Code=14978）；HAL 版步进模块尚未硬件联调。
- Status/follow-up: 新建 `develop` 作为后续开发分支。

## 2026-12-04 / 三轴步进 HAL 版参考实现
- Changed: 新增 `Firmware/StepperSerial/stepper_serial.c` 和 `stepper_serial.h`，把已在 StdPeriph 实机验证通过的步进固件移植为 HAL 版。功能与 `PROTOCOL.md` 一致：`MODE`/`CTRL`/`TEST`/`STOP`/`STAT`/`TARGET`、单轴互锁、500 ms 遥控看门狗、1500 步/秒² 速度斜坡、300 步/秒执行削顶、心跳上报。
- Decision: 作为独立模块放在 `Firmware/StepperSerial/`，不改动 `CloudLadder` 工程现有 `stepper_control.c` / `serial_control.c`，避免影响队友主线开发；需要时整段替换即可。
- Verification: 逻辑与已实机验证的 StdPeriph 版本逐行对应（三轴点动、速度控制、单轴互锁、看门狗、点动不被打断均已实测）。已用工程同款 ARMCC 5（Cortex-M4、USE_HAL_DRIVER/STM32F407xx、工程 IncludePath）单独编译通过，0 error 0 warning；`--strict` 下本文件仍为 0 warning（仅 CMSIS 头文件内联汇编告警）。尚未加入 Keil 工程整链编译，也未做硬件联调。
- Status/follow-up: 若要并入主线，需在 `CloudLadder.uvprojx` 添加源文件，并删掉原 `stepper_control.c`/`serial_control.c` 中的重复 `HAL_TIM_PeriodElapsedCallback`。

## 2026-12-04 / 协议对齐团队：轴序修正 + TARGET 命令
- Changed: `Firmware/StepperSerial/PROTOCOL.md` 中 `CTRL` 的轴序改为与 `communication_protocols.md` 一致（v1=仰角 PC4/PC5，v2=伸缩 PC2/PC3，v3=收线 PA2/PA3）；新增 `TARGET,<H_mm>,<D_mm>` 命令说明。固件同步对调了轴 1/轴 2 的引脚定义并实现 `TARGET`。
- Decision: 以团队已有协议为准，避免上位机程序改动；`TARGET` 仅更新 OLED 显示目标，不参与电机控制。
- Verification: 固件编译通过（0 error 0 warning）；尚未接电机实测，轴序一致性待台架确认。
- Status/follow-up: 待接入 TB6600 与电机后验证三轴实际对应关系。

## 2026-12-03 / 三轴步进串口协议
- Changed: 新增 `Firmware/StepperSerial/PROTOCOL.md`，完整定义三轴步进的串口协议；`location.md` 登记该文件。
- Decision: 协议在团队原 `MODE`/`CTRL` 基础上只做增补（`TEST`/`STOP`/`STAT`/心跳），保持向后兼容，原有上位机程序无需改动。实际执行速度上限设为 300 步/秒，并加入单轴互锁、500ms 看门狗、速度削顶三重保护。
- Verification: 已在 StdPeriph 实机上验证 `MODE`/`CTRL`/`TEST`/`STAT` 的收发与错误码；单轴互锁与看门狗已实测触发。步进电机与 TB6600 尚未接入，脉冲输出未验证。
- Status/follow-up: 待接入驱动器后标定细分、方向、速度上限与软限位；通信口 USART2(PD5/PD6) 尚未启用。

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
- Status/follow-up: 之后由本分支改用电脑 USB 串口三轴遥控；本分支方案如下。

## 2026-12-02 / 电脑串口三轴手动遥控分支
- Changed: 从 `main` 新建 `feature/wired-manual-serial-control`。将 HC-05 源码移入 `Firmware/CloudLadder/Archive/Bluetooth/`；电脑串口改走板载 CH9102/USART2 PD5-PD6；PA2/PA3 分配第三步进轴收线。新增 `serial_control.c`、`stepper_control.c` 和 MODE/CTRL 三模式、三步频协议。
- Decision: 三个步频单位 steps/s，初始限幅 ±1000；遥控数据 500 ms 超时后归零并回待机。正负方向需实物低速校准；VISION 暂不驱动。TB6600 光耦输入需 8–15 mA 驱动级，ENA 悬空时保持锁定；急停须硬件断电。
- Verification: Keil uVision 全量重建通过，0 errors、0 warnings；静态检查确认电脑串口和三轴引脚映射。尚未进行实机串口或步进电机测试。
- Verification: Keil uVision 全量构建通过，0 errors、0 warnings；静态核对 USART2/PD5-PD6 和三轴 STEP/DIR 映射；已依据 TB6600 手册登记光耦输入电流要求。尚未实机串口/电机测试。
- Status/follow-up: `feature/wired-manual-serial-control` 已推送至 `origin`。接线/电机点动前完成三路缓冲驱动级、方向/步频校准、限位与急停回路。

## 2026-12-02 / 实现 HC-05 手机 SPP 测试驱动
- Changed: 新建 `Firmware/CloudLadder/Inc/bluetooth.h` 和 `Firmware/CloudLadder/Src/bluetooth.c`；加入 UART4 中断接收、LF/CRLF 帧解析、命令白名单、序号范围/目标校验、重复序号应答缓存、ACK/NACK 回传和板载 LED 模式指示。将 UART4 IRQ 配置写入 CubeMX NVIC 配置；更新通信、硬件、需求、README 和位置索引。
- Decision: 测试阶段只验证手机命令收发，不调用 TB6600/MG996 驱动；FIXED/MANUAL/RETRACT 以不同 LED 组合指示，VISION 闪烁后返回 NOT_READY。手机端先用 Android SPP 串口终端，自有 Android App 暂不在本仓库范围。
- Verification: Keil uVision 5.14 全量重建通过，0 errors、0 warnings，HEX 已生成；核对 UART4 115200/8N1、中断重接收、帧长度、CRLF、参数范围、重复序号和错误回包。未在 HC-05/OpenCTR 实物上联调。
- Status/follow-up: 用支持 LF/CRLF 行尾的 Android SPP 终端按协议示例验证 ACK/NACK 与 LED；确认手机端应用行尾设置和 HC-05 配对；后续再实现实际动作状态机和 K230 视觉帧。

## 2026-12-02 / 线控分支构建验证
- Verification: Keil uVision 全量重建成功，0 errors、0 warnings，生成 HEX。静态检查确认 UART2 PD5/PD6、三轴 STEP/DIR（PC2/3、PC4/5、PA2/3）、模式及控制帧实现。
- Status/follow-up: 功能分支已推送至 `origin/feature/wired-manual-serial-control`；实机接线前必须完成 TB6600 8–15 mA 光耦缓冲驱动、方向/步频低速校准和独立急停回路验证。

## 2026-12-03 / 全面弃用蓝牙，统一线控协议
- Changed: 将活动通信文档统一为电脑 USB 虚拟 COM/USART2 的 MODE/CTRL 三轴协议；从当前硬件状态和需求清单移除 HC-05；在 communication_protocols.md 明确旧手机蓝牙命令不再有效。移除活动固件中未使用的 UART4 初始化/MSP/IRQ，并从 CubeMX .ioc 去掉旧 UART4/PC10-PC11 配置。更新需求 R-10 为电脑 USB 线控已确定。
- Decision: 蓝牙（含 HC-05/SPP）彻底弃用。K230 UART4/PC10-PC11 仅作为未来接口候选，目前不配置、不视为已接入。归档驱动和历史变更记录保留作追溯。
- Verification: 静态搜索活动文档/固件配置确认不再将 HC-05/蓝牙描述为当前链路；检查 UART4 已从 .ioc、main.c、MSP 和 IRQ 路径移除，电脑串口协议与 USART2 保留；Keil 工程文件和模型资产的既有未提交改动保留未纳入本次提交。未执行 Keil 构建或实机测试。
- Status/follow-up: 请以电脑 USB 串口 115200/8N1 发送 MODE/CTRL 帧；K230 UART4 待后续重新配置。

## 2026-12-03 / 舵机 PWM 通道按实测改为 S5（TIM10）
- Changed: `hardware_interfaces.md` 舵机行由 PC6/TIM8_CH1 改为 S5/PB8/TIM10_CH1，并补充实测过程与供电要求；「关键待确认项」新增第 8 条（TIM8 需示波器复核）和第 9 条（步进定时器与 10 kHz 中断频率的实测依据）。
- Decision: 采用逐通道扫描的实机结果——TIM8 CH1~CH4 无输出、S5 正常，因此舵机走 S5；PC6 保留为待复核项，未删除，避免掩盖可能的驱动配置问题。步进中断频率锁定 10 kHz，不再上调。
- Verification: 舵机在 S5 上完成调平闭环，稳态倾角波动约 ±0.5°，寻平后长时间保持不动；S1~S4 在同程序下完全无动作。步进电机与 TB6600 尚未接入，脉冲输出未验证。
- Status/follow-up: 待用示波器确认 PC6 是否有 50 Hz 脉冲以定性 TIM8 问题；本分支仅改文档，未涉及梯端 IMU（I²C2）与电脑线控（USART2 PD5/PD6）两行的调整，留待原作者处理。

## 2026-12-03 / 集成舵机 S5 接线 PR
- Changed: 合入 PR #2 的实测硬件记录；将 `CloudLadder.ioc`、`main.c` 与 HAL MSP 舵机映射从 PC6/TIM8_CH1 切至 PB8/TIM10_CH1，并更新 `hardware_interfaces.md`、`location.md`、`requirements_status.md`。
- Decision: 采用队友 StdPeriph 固件逐通道扫描结果：S5 可驱动舵机并完成调平，S1–S4 在该测试下未输出。主线只配置 50 Hz/1500 µs 中位参数，不调用 PWM Start；舵机控制状态机尚未实现时，上电不得自动驱动机构。步进仍由 TIM6 10 kHz 中断负责。
- Verification: 静态核对 CubeMX、HAL 初始化、GPIO AF3/PB8 与 TIM10_CH1 映射一致；本机未找到 Keil UV4/ARMCC，未能构建；主线舵机 PWM 和 PB8 电气波形尚未实测。
- Status/follow-up: PR 变更已并入当前分支。主线接线后需用示波器确认 PB8 的 50 Hz 波形，再接舵机验证；确认独立 5–6 V 供电、共地及上电安全状态。
## 2026-12-03 / 明确三台步进电机与控制量
- Changed: 接线表记录仰角（0.7 N·m，PC4/PC5）、收线（0.5 N·m，PA2/PA3）、伸缩（暂定 0.5 N·m，PC2/PC3）；仰角与伸缩丝杆导程为 2 mm。串口控制量改为仰角、伸缩、收线，并同步固件 GPIO 标签与映射。
- Verification: 静态核对协议字段、GPIO 标签和轴映射；未进行 Keil 构建或实机扭矩/方向验证。
## 2026-12-03 / 明确电脑 UART2 线控接线
- Changed: 当前通信文档统一为电脑 USB→板载 CH9102→USART2，并列出 PD5/PD6 交叉收发关系；移除当前文档中的旧手机协议说明。
- Verification: 静态核对文档、CubeMX 引脚和 USART2 115200 配置一致。

## 2026-12-03 / 板载验证电脑线控协议
- Changed: 记录 OpenCTR H60 上 `MODE`/`CTRL` 连续收发及约 500 ms 超时退回 `IDLE` 的板测结果。
- Verification: ACK、CTRL 应答及超时状态均收到；未验证步进电机实际运动。

## 2026-12-03 / Windows 键盘点动与 OLED 目标输入
- Changed: 新增 `tools/pc_controller/controller.py` 和依赖清单；增加 `TARGET` H/D 保存命令及 OLED 读取接口；更新通信协议、README、位置索引和需求状态。
- Decision: 方向键/WASD 按住点动，100 ms 发送三轴心跳；松键清零，空格锁止，Esc 回 `IDLE`。F2 可重复修改 H/D，输入期间先停机并切 `IDLE`，完成后恢复 `REMOTE`。目标位置只供显示，不控制运动。
- Verification: Python 语法、键位映射、停机锁存、CTRL/TARGET 帧和参数范围静态检查通过；未连接开发板或验证电机/OLED。

## 2026-12-03 / 修正键盘遥控模式同步
- Changed: 遥控器在启动、F2 目标设置和超时恢复时等待 STM32 模式 ACK 后才发送控制帧；失焦提示移除，失焦仍发送零速。
- Verification: Python 语法和模式 ACK/滞留 `NOT_REMOTE` 队列静态测试通过；未重新连接开发板验证。

## 2026-12-04 / 分配 I²C OLED 引脚
- Changed: 按 OLED 四针 GND/VCC/SCL/SDA 照片，将 OLED 分配到梯端 MPU6050 所用 I²C2（PB10/PB11）；精简硬件表中的旧 SPI 候选并登记待核电气项。
- Decision: OLED 与 MPU6050 共用 I²C 总线，不新增 MCU 引脚；模块供电/逻辑电平、地址和上拉待实物核对。
- Verification: 对照照片接口丝印及 OpenCTR H60 手册的 I²C2 引脚分配完成静态核对；未接线或扫描设备地址。

## 2026-12-04 / 增加上电 I²C 地址扫描
- Changed: `main.c` 在初始化 I²C2 和 USART2 后扫描 0x08–0x77 的 7 位地址，并将所有应答地址打印到串口。
- Decision: 扫描完成后继续启动现有键盘遥控固件；该调试扫描不识别设备类型，也不驱动 OLED。
- Verification: 板载扫描发现 `0x3C`；用户随后拔掉 OLED 后该地址消失，确认地址属于 OLED。
- Follow-up: 地址确认后将 OLED 接入已分配总线，继续实现屏幕显示。

## 2026-12-04 / 实现 OLED 状态页面
- Changed: 新增 `oled_display.c/.h`，使用硬件 I²C2、地址 `0x3C` 显示控制模式、目标 H/D 和倾角占位；加入 Keil 工程并在主循环刷新变化行。
- Decision: OLED 与 MPU6050 共用 PB10/PB11；ANGLE 使用 0.1° 接口由队友后续接入，当前显示 `--.- DEG`。屏幕初始化按常见 SSD1306 128×64 配置。
- Verification: 用户已完成 OLED 实物显示测试；静态核对 I²C2 句柄/引脚、Keil 源文件引用及显示缓存逻辑。倾角接口待接入队友数据。

## 2026-12-04 / 板载状态 LED 与蜂鸣器提示
- Changed: 新增 `status_indicator.c/.h`；PB0 红灯、PB1 绿灯、PE0 蜂鸣器按 IDLE/遥控运动状态更新，蜂鸣器使用 500 ms 响/500 ms 停；更新 CubeMX、Keil 工程和硬件/状态文档。
- Decision: 仅在 REMOTE 且任一轴速度非零时进入运行提示；IDLE 仅亮绿灯，不改变步进状态。PB0/PB1 低有效，PE0 经 S8050 高有效驱动蜂鸣器。
- Verification: 对照 H60 原理图/手册静态核对引脚和有效电平，检查模式/电机运行条件及启动默认关闭状态；未编译或实测 LED/蜂鸣器。
- Status/follow-up: 烧录后确认红绿灯颜色和蜂鸣节奏；OLED 已由用户上板测试通过。

## 2026-12-04 / 修正线控器待机恢复与目标输入
- Changed: `controller.py` 中 Esc 改为停机并保持程序运行，R 恢复遥控；F2 遇到目标 NACK/超时可显示原因并重输，命令等待忽略无关 CTRL NACK；更新 README 与协议操作说明。
- Decision: 待机期间不发送控制心跳；恢复遥控后需释放 R 和点动键才重新使能键盘控制。Ctrl+C 才退出程序。
- Verification: Python 语法编译和应答匹配静态检查通过；未连接开发板复测串口交互。
- Status/follow-up: 烧录当前固件后测试 Esc→R 循环及 F2 多次改设。


## 2026-12-04 / 修复 F2 串口命令竞争与待机按键反馈
- Changed: `controller.py` 在发送 `MODE` 前等待当前零速 `CTRL` 应答，并对模式应答做有限重试；模式切换失败时保持控制器运行。待机时忽略点动并只提示一次。
- Decision: `MODE,IDLE` 自身负责清零电机；离开程序时直接发送该模式帧。待机输入不会改变本地或 MCU 速度。
- Verification: Python 语法和串口 ACK/NACK 匹配检查通过；未连接开发板验证命令时序。
- Status/follow-up: 复测 F2 设置、Esc/R 切换及待机按住方向键时无重复速度输出。
