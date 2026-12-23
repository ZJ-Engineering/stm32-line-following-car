# 从历年题目选择可复用模块

以[历届题目索引](https://nuedc.org/problems/)及各题原文为依据。只提炼底盘可复用的能力，表内未承诺整题实现。全国赛与偶数年的联赛、赛区赛分列，具体主控和器材限制应看当届原题。

| 全国赛 | 任务要点 | 可复用的部分和缺口 |
| --- | --- | --- |
| [2001 C](https://nuedc.org/problems/2001_C%E9%A2%98_%E8%87%AA%E5%8A%A8%E5%BE%80%E8%BF%94%E7%94%B5%E5%8A%A8%E5%B0%8F%E6%B1%BD%E8%BD%A6.pdf) | 往返、限速区、停留 | 地标、计时、轮速和定距，倒车方向需另配 |
| [2003 E](https://nuedc.org/problems/2003_E%E9%A2%98_%E7%AE%80%E6%98%93%E6%99%BA%E8%83%BD%E7%94%B5%E5%8A%A8%E8%BD%A6.pdf) | 引导线、铁片、绕障和入库 | 循迹、事件、转向，铁片需另加检测 |
| [2007 F](https://nuedc.org/problems/2007_F%E9%A2%98_%E7%94%B5%E5%8A%A8%E8%BD%A6%E8%B7%B7%E8%B7%B7%E6%9D%BF.pdf)、[J](https://nuedc.org/problems/2007_J%E9%A2%98_%E7%94%B5%E5%8A%A8%E8%BD%A6%E8%B7%B7%E8%B7%B7%E6%9D%BF.pdf) | 跷跷板定位、平衡 | 反馈与计时，倾角估计需另做 |
| [2009 B](https://nuedc.org/problems/2009_B%E9%A2%98_%E5%A3%B0%E9%9F%B3%E5%AF%BC%E5%BC%95%E7%B3%BB%E7%BB%9F.pdf) | 声源引导 | 误差控制，声学定位需另做 |
| [2011 C](https://nuedc.org/problems/2011_C%E9%A2%98_%E6%99%BA%E8%83%BD%E5%B0%8F%E8%BD%A6.pdf) | 两车交替超车 | 计圈、调速、时序，双车协调另做 |
| [2017 L](https://nuedc.org/problems/2017_L%E9%A2%98_%E8%87%AA%E5%8A%A8%E6%B3%8A%E8%BD%A6%E7%B3%BB%E7%BB%9F.pdf) | 指定车位、停车驶离 | 转角、里程、步骤，车位识别和路径另做 |
| [2019 A](https://nuedc.org/problems/2019_A%E9%A2%98_%E7%94%B5%E5%8A%A8%E5%B0%8F%E8%BD%A6%E5%8A%A8%E6%80%81%E6%97%A0%E7%BA%BF%E5%85%85%E7%94%B5%E7%B3%BB%E7%BB%9F.pdf) | 环形引导线、动态无线充电 | 循迹和地标，充电电路另做。该年 B 是飞行器 |
| [2021 F](https://nuedc.org/problems/2021_F%E9%A2%98_%E6%99%BA%E8%83%BD%E9%80%81%E8%8D%AF%E5%B0%8F%E8%BD%A6.pdf)、[I](https://nuedc.org/problems/2021_I%E9%A2%98_%E5%85%B7%E6%9C%89%E5%8F%91%E7%94%B5%E5%8A%9F%E8%83%BD%E7%9A%84%E5%82%A8%E8%83%BD%E5%B0%8F%E8%BD%A6.pdf) | 病房识别、送返，或储能行驶 | 识别结果接收、路口动作和里程。红线反差、药物检测、供电另验 |
| [2023 G](https://nuedc.org/problems/2023_G%E9%A2%98_%E7%A9%BA%E5%9C%B0%E5%8D%8F%E5%90%8C%E6%99%BA%E8%83%BD%E6%B6%88%E9%98%B2%E7%B3%BB%E7%BB%9F.pdf) | 空地协同、消防车到位 | 行驶、定位输入与动作切换，通信和定位另做 |
| [2025 E](https://nuedc.org/problems/2025_E%E9%A2%98_%E7%AE%80%E6%98%93%E8%87%AA%E8%A1%8C%E7%9E%84%E5%87%86%E8%A3%85%E7%BD%AE.pdf)、[K](https://nuedc.org/problems/2025_K%E9%A2%98_%E8%87%AA%E5%8A%A8%E9%81%BF%E9%9A%9C%E5%B0%8F%E8%BD%A6.pdf) | 方形循迹设圈，或识别不同圆柱绕行 | 转角、计数、视觉结果和限速。E 题循迹与电机要求 TI MSPM0，STM32 固件不能直接参赛。K 题需独立规划 |

| 联赛或赛区赛 | 可借鉴的模块 |
| --- | --- |
| [2016 C](https://www.eetree.cn/activity/103)、[2018 C](https://fjuedc.fzu.edu.cn/info/1016/1050.htm)、[2020 C](https://www.eetree.cn/activity/105) | 电感循迹、无线充电、坡道行驶分别考验传感、供电和速度控制 |
| [2022 TI 杯 7 月 C、10 月 A/B](https://www.ti.com.cn/cn/lit/ug/zhcn005/zhcn005.pdf) | 跟车、等停、内外环、无线充电循迹和泊车，可用测距门限、计时和动作表 |
| [2024 H](https://res.nuedc-training.com.cn/topic/2024/topic_116.html) | 无引导线段航向保持、弧线循迹、过点声光。指定 MSPM0 |
| [2026 赛区 D](https://nuedc-sh.sjtu.edu.cn/storage/seiee/project/nuedc/article/2026/07/a39ece93641aa8983717fd509735a0a0.pdf)、[H](https://nuedc-sh.sjtu.edu.cn/storage/seiee/project/nuedc/article/2026/07/f493ffecb6efda69a3bd3fafbc8a88c2.pdf) | 环线出发、计时和返回横线停车。无人机协同、滚球平衡与图传属于独立任务 |

标记是否代表终点由场地决定。不能把每个宽黑都当成一圈，也不能用 PWM 乘时间当作实测距离。
