[模块速查](release/modules.html) · [调用示例](Examples/UseModules.c) · [硬件选配](docs/HARDWARE.md) · [赛题对照](docs/CONTESTS.md)

当前版本的算法在 Modules，参数在 Hardware/TrackConfig.h，主工程保留原车控制。以下原版说明供接线和原理参考，模块位置、旧备份与旧版本验证信息以当前源码和 release/manifest.json 为准。

# PID 与路况升级说明

本版本将旧的嵌入式 PD 计算替换为 `System/PID.c`、`System/PID.h` 中的完整 PID。`Hardware/GraySensor.c` 调用该模块计算左右轮差速。

## 初始参数

| 参数 | 默认值 | 含义 |
| --- | --- | --- |
| TRACK_PID_KP | 0.70 | 当前偏差的比例修正 |
| TRACK_PID_KI | 0.15 | 按秒累积误差的积分增益，实际启用，非零 |
| TRACK_PID_KD | 0.002 | 按秒计算偏差变化率的微分增益 |
| TRACK_PID_I_LIMIT | 15 | I 项最多贡献正负 15 个 PWM 百分点 |
| TRACK_PID_I_WINDOW | 50 | 仅在误差绝对值不超过 50 时积分 |
| TRACK_PID_D_FILTER_MS | 20 ms | D 项的一阶滤波时间常数 |
| TRACK_CONTROL_PERIOD_MS | 10 ms | 主程序的标称采样控制周期 |
| TRACK_PID_MAX_INTERVAL_MS | 50 ms | 超期时重置历史，按一个标称周期恢复 |

这些是首次上车的初始值，尚未针对实车整定。旧参数 `TRACK_KP_PERCENT`、`TRACK_KD_PERCENT` 已移除；旧的未被调用的 `TrackingConfig` 也已移除，避免把声明误认为实际控制器。

## 计算与状态

P = Kp × e；I_new = I_old + Ki × e × dt；D_raw = Kd × (e − e_old) / dt。dt 单位为秒。

D 经一阶低通后与 P、I 相加。I 独立限幅；当输出已饱和且误差继续推向饱和方向时，停止该方向积分；反向误差可以解除积分。PID 修正还根据本周期的巡航占空比限幅。

丢线、全黑终点模式下的停车线、交叉口、急弯、手动停车、模式切换、重新启动均重置相关 PID 历史。普通曲线和直线中保留 I，以补偿持续偏差。`GraySensor_GetPIDState()` 可供 Keil Watch 观察 `p_term`、`i_term`、`d_term`、`output`。

## 当前赛道规则

- 鱼骨线、交叉口均沿主干直行。
- 分离侧枝优先选择靠近中心的连续黑色区域；连接到主干的短时侧枝使用 40 ms 确认，持续偏差仍允许转弯。
- 断线前 80 ms 降速保持断线前的左右比例，再按最后偏向寻找；总丢线 800 ms 停车。
- 默认 `TRACK_ALL_BLACK_IS_STOP=0`，全黑按交叉口降速通过，不立即停车；连续宽黑状态超过 1200 ms 才作为异常超时停车。
- 若以后赛道确实用全黑作为终点，改 `TRACK_ALL_BLACK_IS_STOP=1`，重新编译。此选项与“全黑交叉口直行”规则不可同时成立。

七路单排数字读数不能唯一识别所有几何形状。40/80/1200 ms 与实车速度、传感器前伸距离有关，需上车验证；长侧枝、连续无中心线鱼骨、强反光或需要路口转向的赛道不属于已经证明可通过的范围。

## GitHub 参考与区别

通过已连接 GitHub 实际读取了以下源码，用于对照算法结构；本工程 PID 为针对当前标准库 C 工程编写的新实现，没有把其他车型工程直接搬入：

- [Arduino PID_v1.cpp](https://github.com/br3ttb/Arduino-PID-Library/blob/master/PID_v1.cpp)：采样周期、积分和输出限幅的参考，读取时 blob SHA `cb6637cb1d61f909b8a3e74211402bf91099898b`。
- [STM32 Line Follower main.c](https://github.com/sametoguten/STM32-Line-Follower-with-PID/blob/main/LineFollower/Core/Src/main.c)：P/I/D 与左右差速的参考，blob SHA `684905119473abf8c44a59cdbcd1000897e5fe0d`。该示例使用 QTR-8RC、L298N 和两轮，与本车 HJ-XJ7、TB6612、四轮不同，传感器采样和驱动方式没有照搬。

