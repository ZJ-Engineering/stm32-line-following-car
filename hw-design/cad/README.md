# STM32 四驱循迹小车整车 3D 机械与线束 | Full-Car 3D Mechanical CAD (`v0.4.0`)

> **状态声明 / Verification Status**：本目录提供按实购通用模块尺寸参数化建模并完成 **SolidWorks 静态零干涉复验（146 个组件引用，0 干涉）** 与 **11/11 单实体流形 STL 校验** 的整车机械开源包。**3D 打印试装、实物卡尺公差复核与实车跑轨尚未执行（Not Verified）**。
> 完整整车与各零件的可编辑 **`.STEP` 交换模型包**（`LineCar-v0.4.0-Full-STEP-Release-Asset.zip`）因体积原因作为 GitHub Release 附件提供，未提交至 Git 主历史。

![整车等轴测多芯彩线与扎带视图](views/LineCar_RealWire_isometric.png)

---

## 一、整车结构与预览视图

- **外包络尺寸**：`158.6 × 221.0 × 167.5 mm`（满配阶段 6 含顶层视觉云台；阶段 1 精简循迹车移除顶层塔架后高度显著降低）。
- **轮系与底盘离地**：`43 × 19 mm` 3 mm D 孔橡胶轮（`12GA-N20 DC6V 50:1` 编码器电机），`HJ-XJ7` 探头理论离地 `21.6 mm`（处于 `15–30 mm` 推荐区间）。
- **分阶段扩展设计**：
  - **阶段 1（核心循迹车，必装）**：主底盘（51 环 / 最小筋宽 `2.850 mm`）、前叉（9 环 / 最小筋宽 `2.450 mm`）、4× N20 下抱箍、`KCD1-101` 船型开关卡框、`Mini` 保险盒 U 型卡座、双层 `WAGO 221-413` 端子座、载板与双路好盈 `3A UBEC`（`6 V` + `5 V`）。
  - **阶段 2–6（预留孔位，前期留空）**：`MPU6050` IMU、`URM09` 前向 I2C 超声波、`HC-05` 蓝牙垫高座、4 柱顶层视觉桥架、紧凑黑色尼龙 `SG90/MG90S` 双自由度云台（含 `30 × 26 mm` 标准孔及后侧 `(0, 42)` 随动走线槽）、`OpenMV4/K210` 视觉模块与独立第 3 路 `5 V` `3A UBEC`。

| 整车前视 | 整车右视（含云台三束随动彩线落点） |
| --- | --- |
| ![整车前视](views/LineCar_RealWire_front.png) | ![整车右视](views/LineCar_RealWire_right.png) |

| 紧凑双自由度云台特写 | KCD1-101 开关与双路 UBEC 电源区 |
| --- | --- |
| ![云台特写](views/Gimbal_V2_isometric.png) | ![开关电源区](views/Switch_V2_front.png) |

---

## 二、目录结构与加工文件

- [`3d-print-stl/`](3d-print-stl/README.md)：**11 件** 单实体流形 3D 打印 STL（单位 `mm`，无需缩放，共 `1.59 MB`）。
- `fabrication/`：
  - [`01_Deck_3mm_rev2.dxf`](fabrication/01_Deck_3mm_rev2.dxf)：`3 mm` 主底盘加工 DXF（51 环，最小筋宽 `2.850 mm`，可激光切割 FR-4/亚克力或 3D 打印）。
  - [`02_HJXJ7_Fork_3mm_rev2.dxf`](fabrication/02_HJXJ7_Fork_3mm_rev2.dxf)：`3 mm` 前叉加工 DXF（9 环，最小筋宽 `2.450 mm`）。
  - [`Deck-and-Fork-1to1-A4.pdf`](fabrication/Deck-and-Fork-1to1-A4.pdf)：**1:1 A4 孔位试装图**（含 `50.00 mm` 标尺，加工前务必 100% 打印核验）。
- `diagrams/`：
  - [`01-HJXJ7-9Pin-Crossover-Diagram.png`](diagrams/01-HJXJ7-9Pin-Crossover-Diagram.png)：**九芯防反接换序接线图**（必看！）。
  - [`02-Power-Harness-Diagram.png`](diagrams/02-Power-Harness-Diagram.png)：**2S 电池 → 保险 → 开关 → 分线 → 三路稳压电源拓扑图**。

---

## 三、关键接线与防呆警告

### 1. HJ-XJ7 九芯换序线束（禁止直插！）

![HJ-XJ7 九芯换序接线图](diagrams/01-HJXJ7-9Pin-Crossover-Diagram.png)

> `HJ-XJ7` 传感器端与载板 `J_GRAY` 9P 排针的电源和信号顺序**既不是直连，也不是简单翻转**；直接插装成品直连 9P 排线会导致 `3.3 V` 与 `GND` 反接。请按上图用挑针法制作换序线束，并用万用表逐芯测通、确认相邻两脚无短路。

### 2. 电源拓扑与第三路独立稳压

![电源拓扑图](diagrams/02-Power-Harness-Diagram.png)

- 基础车首购 2 路好盈 `3A UBEC`（`6 V` 供电机、`5 V` 供主控及小电流传感器）。
- 后期加装双舵机云台与视觉模块时，**必须单独增加第 3 路 `5 V` `3A UBEC`**（顶板后方已预留位置），避免舵机启动尖峰拉重启单片机。
- 所有支路 `GND` 必须可靠共地；`BluePill` 板载 `3.3 V` LDO 持续能力约 `200–300 mA`，上电后请实测温升。

---

## 四、全车尼龙扎带捆扎点位表（`2.5 × 100 mm`）

| 编号 | 捆扎位置 | 所束线材 | 注意事项 |
| --- | --- | --- | --- |
| **T1–T2** | 左/右 UBEC 前侧腰槽（`X = ±22, Y = -43`） | 固定两块好盈 `3A UBEC` | 尽量贴紧腰槽前侧绑，为后置编码器 N20 尾板留净空 |
| **T3–T4** | 左/右 UBEC 后侧腰槽（`X = ±22, Y = -69`） | 固定两块好盈 `3A UBEC` | 勿压住 3P 电压选择跳线帽 |
| **T5–T6** | 左右电机穿线孔处（`X = ±43, Y = ±27`，共 4 处） | 4 组电机红/黑双芯线 | 保留松弛弧，避免拉拽 PH2.0 端子 |
| **T7** | 前端彩排线中段 | `HJ-XJ7` 7 色彩虹排线 | 轻微拢平，避开右前 OLED 隔离柱 |
| **T8** | 前叉 9P 插头入线口前（`X = 0, Y = +84.5`） | `HJ-XJ7` 7 色彩虹排线 | 防震动松脱 |
| **T9** *(阶段 6)* | 顶层云台走线槽下方（`X = 0, Y = +42`） | `Tilt 3P` + `OpenMV 4P` | 槽上方务必保留 U 形松弛弧，转动不扯线 |
| **T10** *(阶段 1)* | 4 颗电机尾部空置编码器线 | 未启用 A/B/VCC/GND 细线 | 盘圈绝缘固定，严禁碰触金属螺丝 |

---

## 五、静态 CAD 校验摘要

- **整车装配校验**：`rebuild=True`、`total=146`、`top=7`、`unique=69`、`missing=0`、`errors=0`、**`interferences=0`**、`STEP ok=True (e=0, w=0)`。
- **DXF 与 PCB 孔位核对**：底盘 51 环（最小筋宽 `2.850 mm`）、前叉 9 环（最小筋宽 `2.450 mm`）、载板 188 处钻孔与 Gerber 偏差 `0.0 mm`。
- **3D 打印 STL 校验**：全部 **11/11** 件 `solids=1`、`manifold=True`、`non_manifold_edges=0`。

---

## 六、许可

本目录全部原创结构件、图纸与文档采用仓库根目录 [MIT License](../../LICENSE) 开源（Copyright © 2026 zj）。
