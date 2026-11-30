# Changelog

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
