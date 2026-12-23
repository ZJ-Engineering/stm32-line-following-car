# XC 工程入口与恢复

唯一开发目录：<project-root>
Keil 5 入口：Project.uvprojx
目标名称：Target 1

## 路径提示与左侧工程空白

先从本目录打开 Project.uvprojx，或运行 open-project.cmd，避免启动 Keil 时继续加载已移动的旧工程。Project.uvoptx 和 Project.uvguix.<user> 是 IDE 状态文件，不是主工程入口。

移动工程时必须复制整个 xc 文件夹。Project.uvprojx 只保存引用，主程序和库代码分别存放在 User、Hardware、System、Start、Library 文件夹中。仅复制工程文件会产生找不到文件的错误。

本次已逐项核对全部 71 条工程文件引用，均为本目录内的相对路径。主程序为 User/main.c，系统启动和核心头文件在 Start，标准外设库在 Library。

## 本次恢复范围

- 迁入先前改进的四轮循迹代码、按键、OLED、PWM、电机、灰度传感器及测试。
- 保留此模板的 Target 1、STM32F103C8 和原下载/调试配置；保留现有工程入口和调试设置。
- 原 Timer.c 和 CountSensor.c 示例仍留在磁盘中，但不参与本工程编译，避免 TIM2 和按键接口冲突。
- 仅调整必需的工程源码引用、STM32F10X_MD 宏和 HEX 输出选项。
- 原模板完整备份为 backup-before-car-template.zip。

## 编译与测试

在本目录运行 build.ps1，输出 Build/Project.hex 和 Build/Project.axf。
运行 tests/run.ps1，检查实际 C 源码的传感器组合、转向、按键和停车行为。
在 Keil 中 Rebuild，输出 Objects/Project.hex 和 Objects/Project.axf。

验证结果见 VALIDATION.txt。源码迁入核对记录见 recovered-source-hashes.json。
未连接硬件烧录或实车调试。
