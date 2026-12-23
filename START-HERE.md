[模块速查](release/modules.html) · [调用示例](Examples/UseModules.c) · [硬件选配](docs/HARDWARE.md) · [赛题对照](docs/CONTESTS.md)

当前版本的算法在 Modules，参数在 Hardware/TrackConfig.h，主工程保留原车控制。以下原版说明供接线和原理参考，模块位置、旧备份与旧版本验证信息以当前源码和 release/manifest.json 为准。

# 四轮小车：烧录与上车

开发目录固定为 `<project-root>`。本版沿用原 6-5 小车接线，未要求重新排线。

## 先按这 5 步操作

1. 打开 `Project.uvprojx`，或双击 `open-project.cmd`。左侧应有 Start、Library、System、Hardware、User 分组；目标仍是 `Target 1`。
2. 连接 ST-Link，使用 SWD。SWDIO=PA13，SWCLK=PA14，并连接 GND；板子应正常供电。BOOT0 放在 0。Keil 点击 Rebuild 后点击 Download。本次本机 Keil 5 全量编译已得到 0 错误、0 警告。
3. 若使用其他下载工具，选择 `release/car.hex`。HEX 内含地址，从 `0x08000000` 开始，适合此工程的 STM32F103C8。不要按裸 BIN 方式另加偏移。
4. 下载后复位。上电默认停车，OLED 应显示 `L/R MANUAL`。把车放在白底黑线上，传感器居中时第 4 行的 `S:` 应接近 `0001000`。
5. 长按 K2 约 0.8 秒开始循迹，显示 `L/R TRACK`。K1 短按增加基础占空比，K2 短按降低；同时按 K1、K2 停车。长按 K1 会切换模式并停车，切到其他模式后 K2 不再启动循迹。

第一趟可在启动后短按 K2 两次，将默认 60% 降到 50%。如果重车起步困难，再逐步提高；没有编码器时百分比表示 PWM，不是转速。

## 电机、按键、屏幕接线

| 模块 | 接线 |
| --- | --- |
| A 左前轮 | PWM=PA2，IN1=PA4，IN2=PA5 |
| B 右前轮 | PWM=PA8，IN1=PB3，IN2=PB4 |
| C 左后轮 | PWM=PA3，IN1=PB8，IN2=PB9 |
| D 右后轮 | PWM=PA11，IN1=PB12，IN2=PB13 |
| 两块 TB6612 | STBY 分别为 PA6、PA7；VCC 使用 3.3 V 逻辑供电，VM 使用与电机额定电压匹配的电机电源；与 STM32 共地 |
| K1 | PB5，按下接 3.3 V，高电平有效 |
| K2 | PB10，按下接 GND，低电平有效 |
| OLED | SCL=PB6，SDA=PB7；电源按实际模块标注连接 |

## 七路灰度接线

下面的左右以车头向前时为准，而不是仅看产品照片的正反面。以物理位置核对，不要只凭排针编号猜顺序。

| 物理位置，从车右到车左 | STM32 引脚 |
| --- | --- |
| 最右 | PB11 |
| 右侧第二个 | PC15 |
| 中心右侧 | PC14 |
| 正中 | PC13 |
| 中心左侧 | PA12 |
| 左侧第二个 | PA15 |
| 最左 | PA10 |

用户提供的 HJ-XJ7 资料说明浅色输出 0、深色输出 1，当前代码按此处理。OLED 的 `S:` 反过来按物理从左到右显示，黑线为 1；`E` 正数代表黑线在车左侧。

模块资料标称支持 3.3～5 V 供电，但供电电压不等于 STM32 允许的输入电压。当前接线包含非 5 V 容忍的 PC13、PC14、PC15，接入信号必须符合 3.3 V 逻辑。可按模块支持的 3.3 V 供电方案使用；如使用 5 V 供电，需确认输出不会直接向这些引脚送入 5 V，必要时做电平转换。依据见 [STM32F103 数据手册的引脚说明](https://www.st.com/resource/en/datasheet/stm32f103c8.pdf)。

## 首次验证与常见现象

- 先架空车轮，短按 K1 把手动占空比逐步加到能起转，确认四轮都向车前方转。若某轮方向相反，改 `Hardware/motor.h` 中对应的 `CORRECT_MOTOR_*_DIR` 为 1，重新编译下载；不要通过 PWM 取反修正方向。
- 上电不动属于默认停车状态。先看是否处于 L/R 模式，再长按 K2 启动。电机还需要驱动 VM 电源，不能只给 STM32 和 OLED 供电。
- `LINE LOST` 表示七路未找到黑线；前 80 ms 保持原左右比例通过短断线，随后沿最后偏向找线，总计 800 ms 后停止。停车后把车放回线中央，长按 K2 重新启动。
- 全黑默认按交叉口直行通过；`WIDE: STOPPED` 表示宽黑连续超过 1200 ms 的异常超时。仅启用 TRACK_ALL_BLACK_IS_STOP 后，STOP LINE: HOLD 才表示全黑终点停车。
- `S:` 始终全零、全一或左右相反时，先核对传感器阈值、电平和物理顺序。阈值由模块上的 7 个电位器调节，程序没有假装执行自动校准。
- 车辆摆动时先降低基础占空比；算法参数在 `Hardware/TrackConfig.h`。无编码器时不能通过软件保证四轮实际转速一致，需要根据实车做最后调参。

本版已完成源码核对、完整 ARM 编译、Keil IDE 全量重编译、128 种传感器组合测试及 HEX 校验，尚未连接实车烧录和行驶测试。

备份：`backup-before-car-template.zip` 为本次更改前的 2-1；`backup-before-tracking.zip` 为最初循迹改进前的代码。完整可迁移源码另见 `release/xc-source.zip`，解压时保留整个 xc 文件夹。

