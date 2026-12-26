# STM32 四驱循迹小车 v0.3 载板 PCB | Carrier Board PCB (`v0.4.0`)

> **状态声明 / Verification Status**：本目录提供已完成 **DRC / 网表 / Gerber 几何与钻孔独立复核** 的双层载板制造包（`STM32_LineCar_v03_Carrier`）。**实物 PCB 打样、焊接、上电与整车运行尚未执行（Not Verified）**。

![PCB 顶层与底层合成图](images/PCB-Combined-HD.png)

---

## 一、文件清单

| 文件 | 用途 |
| --- | --- |
| [`Gerber-STM32_LineCar_v03_Carrier.zip`](Gerber-STM32_LineCar_v03_Carrier.zip) | 嘉立创/板厂可直接下单的双层 Gerber 与 Excellon 钻孔包（SHA-256 见下） |
| [`Schematic-STM32_LineCar_v03_Carrier.pdf`](Schematic-STM32_LineCar_v03_Carrier.pdf) | 完整原理图 PDF（A4 单页） |
| [`Drill-Test-1to1-A4.pdf`](Drill-Test-1to1-A4.pdf) | **1:1 A4 孔位试装图**（含横纵 `50.00 mm` 校准标尺，下单前务必 100% 打印试摆） |
| [`PickAndPlace-CPL.csv`](PickAndPlace-CPL.csv) | 坐标参考文件（供 SMT/查位参考） |
| [`images/Schematic-Preview.png`](images/Schematic-Preview.png) | 原理图预览图 |
| [`images/PCB-Top-HD.png`](images/PCB-Top-HD.png) / [`PCB-Bottom-HD.png`](images/PCB-Bottom-HD.png) | 顶层 / 底层高清走线与丝印图 |
| [`images/Wiring-Diagram.png`](images/Wiring-Diagram.png) | 模块插装朝向与整机接线示意图 |

- **Gerber SHA-256**：`572b000e85c39d33db66490a237455217f3b7bf438024a304f2a5a6d199e9639`

---

## 二、板卡规格与独立复核结果

| 检查项 | 实际结果 |
| --- | --- |
| 外形尺寸与层数 | `94.996 × 84.9884 mm`，双层 FR-4（建议板厚 `1.6 mm`，常规 1 oz 铜厚） |
| 器件与焊盘 | `30` 个器件、`141` 个电气焊盘，与原理图网表逐一匹配 |
| 钻孔统计 | `188` 个孔（`125` 器件 PTH + `59` 过孔 + `4× 3.2004 mm` NPTH M3 安装孔） |
| 安装孔间距 | `85.852 × 75.8444 mm`（使用 M3 尼龙柱与尼龙垫片） |
| Gerber 铜箔检查 | `0` 短路、`0` 开路、`0` 孤立铜片；顶/底层最小异网间距 `7.0017 / 7.0042 mil` |
| 阻焊与丝印 | 丝印与阻焊开窗无重叠；`SW1`/`SW2` 的 1/2 脚接触点、3/4 脚空接 |
| 原理图 ERC / PCB DRC | ERC `0` 错误 / `2` 条说明性警告（预留单脚 `NRST`、占位编号）；DRC `0` 错误 |
| 配套默认固件 | 对应提交 `66499ee`（`v0.3.0`，程序数据 `30,008 B`） |

---

## 三、模块插装朝向与关键接口核对

![模块朝向与整机接线图](images/Wiring-Diagram.png)

- **STM32F103C8T6 BluePill**：`600 mil`（`15.24 mm`）排距，`USB-C` 朝 **左**、`SWD` 朝 **右**；插在载板上时严禁同时插 `USB-C`。
- **两块 TB6612FNG 红板**：均为 `700 mil`（`17.78 mm`）排距，`177` 芯片朝 **上**、黄色钽电容朝 **左**；核实 `STBY` 未焊死到 `3.3 V`。
- **默认跳线与接口**：
  - `JP_S7` 短路帽默认插 **1–2 脚**（第 7 路灰度路由至 `PB1`，释放 `PA10` 给 `USART1_RX`）；兼容旧接线时改插 2–3 并编译 `-DXC_LEGACY_PA10_GRAY7=1`。
  - `J_OLED`：插装前务必核对实物模块线序为 **`GND–3V3–SCL–SDA`**（切勿反接）。
  - `J_GRAY`：仅接 **`3.3 V`** 兼容的 `HJ-XJ7` 实物版本；**禁止直插成品 9P 排线**，必须对照 [`../cad/diagrams/01-HJXJ7-9Pin-Crossover-Diagram.png`](../cad/diagrams/01-HJXJ7-9Pin-Crossover-Diagram.png) 做防反接换序并逐芯测通。
  - `J_UART`：`3.3 V` TTL（`GND–TX–RX`，**禁接 5 V**）。
  - `J_BAT` / `R3` / `R4` / `C4`（可选 2S 电池 ADC `PB0`）与 `J_ENC`（5/6 脚与 `PB0`/`PB1` 共用）默认留空。

---

## 四、采购、供电与首次上电安全要点

1. **TB6612 电流边界**：东芝官方手册将 `1.2 A` 列为绝对最大额定值，`VM ≥ 4.5 V` 工作范围表每路限 `1.0 A`。选型电机时务必确认 6 V 堵转电流留有余量（例如 `≤ 0.9 A`，典型推荐 `0.4 A` 级 N20）。
2. **双路独立供电**：`2S 7.4 V` 带保护锂电池 → `5 A` 保险 → `KCD1-101` 总开关 → `WAGO 221-413` 端子 → **6 V 电机稳压**（`J_VM6V`）+ **5 V 逻辑稳压**（`J_5V`）；**禁止将 2S 满电 `8.4 V` 直连 6 V 电机，禁止用 `MB102` 给电机供电**。采用纯降压 UBEC 时，配合 BB 响设置 `3.6 V/节`（总压 `7.2 V`）停跑充电，避开低电量压差掉压区。
3. **SWD 烧录防倒灌**：断开 `6 V` 电机电源，仅由 `J_5V` 给载板供电；若 ST-Link 的 `3.3 V` 脚为输出，务必悬空该输出（仅接 `SWDIO/SWCLK/GND`，或接 `VTref` 输入参考脚）。
4. **下单前试装**：以 **100%** 打印 [`Drill-Test-1to1-A4.pdf`](Drill-Test-1to1-A4.pdf)，量横纵两条 `50.00 mm` 标尺，实摆蓝板、两块红板与排母确认排距与插拔空间后再打样。
5. **收货后上电顺序**：断电查短路 → 仅逻辑上电测 `3.3 V` 与 LDO 温升 → SWD 烧录 → 测七路灰度黑白电平 → 接入 6 V 后架空四轮 `BENCH ON` / `A+..D+ 20` 点动 → 低速 `SPD=30` 试跑。

---

## 五、许可

本目录全部原创设计文件与文档采用仓库根目录 [MIT License](../../LICENSE) 开源（Copyright © 2026 zj）。
