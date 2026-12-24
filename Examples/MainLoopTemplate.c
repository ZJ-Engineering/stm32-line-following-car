/* ============================================================================
 * 多模块 10 ms 主循环拼装蓝图（Examples/MainLoopTemplate.c）
 * ----------------------------------------------------------------------------
 * 本模板实际启用并经 armlink 完整链接验证的“编码器 + 全双工串口调参 全能共存配置”
 * （全局编译宏：-DXC_USART1_FULL_DUPLEX=1 -DXC_COEXIST_ENCODER_UART=1）：
 *   - 四轮双 TB6612 电机 + PA6/PA7 STBY 硬件故障关断（完整保留）
 *   - 左右轮编码器 EncoderIO：PA0(左A, EXTI0) + PA1(右A, EXTI1) -> Odom 测速与里程
 *   - 全双工串口 SerialIO：PA9(TX) + PA10(RX) -> CmdTune 蓝牙在线调参 & Trace CSV 导出
 *   - 七路数字灰度：探头 1..6 原脚不变，最左探头 7 改接 PB1
 *   - 声光同步提示 SignalIO：PB0 单脚共驱有源蜂鸣器与并联限流指示灯（SIGNAL_USE_LED_PIN=0）
 *   - 软件 I2C SoftBus：PB14(SCL) + PB15(SDA) 并联 MPU6050(0x68) 与 URM09(0x11)
 * ============================================================================ */

#define XC_COEXIST_ENCODER_UART    1
#define XC_USE_USART1_FULL_DUPLEX  1
#define XC_USE_ENCODER_SINGLE      1
#define XC_USE_SIGNAL_IO           1
#define XC_USE_SOFTBUS_I2C         1

#include "stm32f10x.h"
#include "BoardPins.h"
#include "Delay.h"
#include "Motor.h"
#include "Key.h"
#include "GraySensor.h"
#include "OLED.h"
#include "Runtime.h"
#include "Trace.h"

/* 核心算法与安全诊断模块（Modules/） */
#include "Tracker.h"
#include "Marker.h"
#include "Turn.h"
#include "Odom.h"
#include "Gyro.h"
#include "GyroCruise.h"
#include "RangeGate.h"
#include "SafetyArbiter.h"
#include "BenchDiag.h"
#include "Pulse.h"
#include "Steps.h"
#include "TaskSelect.h"
#include "CmdTune.h"

/* STM32F103 硬件接口（Ports/F103/） */
#include "EncoderIO.h"
#include "SoftBus.h"
#include "Mpu6050.h"
#include "Urm09.h"
#include "SignalIO.h"
#include "SerialIO.h"

enum {
    ACT_STOP = 0,
    ACT_TRACK_TO_JUNCTION,
    ACT_TURN_LEFT_90,
    ACT_GYRO_STRAIGHT_LINE
};

/* 任务 1：基础纯循迹计数过 2 个路口即停（无需接入陀螺仪或超声波也能跑！） */
static const Step demo_task_basic[] = {
    { ACT_TRACK_TO_JUNCTION, 50, 10000UL, 1U },
    { ACT_STOP,               0,   500UL, 0U }
};

/* 任务 2：循迹见路口 -> 左转 90° -> 无轨盲走找线 + 超声避障（必需陀螺仪与超声波！） */
static const Step demo_task_nav[] = {
    { ACT_TRACK_TO_JUNCTION,  50, 8000UL, 1U },
    { ACT_TURN_LEFT_90,        0, 1500UL, 1U },
    { ACT_GYRO_STRAIGHT_LINE, 45, 5000UL, 1U },
    { ACT_STOP,                0,  500UL, 0U }
};

static TaskSelect    tpl_menu;
static SafetyArbiter tpl_safety;
static BenchDiag     tpl_bench;
static Steps         tpl_steps;
static Marker        tpl_marker;
static Turn          tpl_turn;
static Odom          tpl_odom[2];
static Gyro          tpl_gyro;
static GyroCruise    tpl_cruise;
static RangeGate     tpl_range;
static Pulse         tpl_beep;
static CmdTune       tpl_tune;

static float   tpl_base_pwm = 50.0f;
static int8_t  tpl_prev_l, tpl_prev_r;
static uint8_t tpl_mpu_ok, tpl_urm_ok, tpl_odom_ok, tpl_remote_stop, tpl_dump_csv;

static const TuneParam tpl_tune_table[] = {
    { "SPD", &tpl_base_pwm, 30.0f, 85.0f }
};

/* 根据当前选中的题号返回该任务声明必需的外设掩码 */
static uint8_t Template_TaskRequiredDevs(uint8_t task_id)
{
    if(task_id == 1U) return SAFETY_DEV_NONE; /* 任务 1 纯循迹，无扩展外设也可跑 */
    return (uint8_t)(SAFETY_DEV_GYRO | SAFETY_DEV_RANGE);
}

/* 采集当前周期外设健康快照，交给 SafetyArbiter 统一裁决 */
static SafetyHealth Template_BuildHealth(uint8_t emergency)
{
    SafetyHealth h;
    h.runtime_fault  = (uint8_t)(Runtime_GetFault() != RUNTIME_FAULT_NONE);
    h.emergency_stop = emergency;
    h.ready_mask     = 0U;
    h.fresh_mask     = 0U;
    h.fault_mask     = 0U;

    if(tpl_mpu_ok)
    {
        if(tpl_gyro.state == GYRO_READY)
        {
            h.ready_mask |= SAFETY_DEV_GYRO;
            h.fresh_mask |= SAFETY_DEV_GYRO;
        }
        else if(tpl_gyro.state == GYRO_FAULT)
        {
            h.fault_mask |= SAFETY_DEV_GYRO;
        }
    }
    if(tpl_urm_ok)
    {
        h.ready_mask |= SAFETY_DEV_RANGE;
        if(tpl_range.seen && !tpl_range.fault) h.fresh_mask |= SAFETY_DEV_RANGE;
        if(tpl_range.fault) h.fault_mask |= SAFETY_DEV_RANGE;
    }
    if(tpl_odom_ok)
    {
        if(tpl_odom[0].valid && tpl_odom[1].valid)
        {
            h.ready_mask |= SAFETY_DEV_ODOM;
            h.fresh_mask |= SAFETY_DEV_ODOM;
        }
        else
        {
            h.fault_mask |= SAFETY_DEV_ODOM;
        }
    }
    return h;
}

/* 停车后通过串口导出最近 128 帧 Trace CSV（仅在待机停车时执行，且边导出边喂狗） */
static void Template_ExportTraceCSV(void)
{
    char line[160];
    TraceSample sample;
    uint16_t i = 0U;
    Motor_BrakeAll();
    if(Trace_FormatCSVHeader(line, sizeof(line)) > 0U) (void)SerialIO_SendText(line);
    while(Trace_Read(i, &sample))
    {
        if(Trace_FormatCSVRow(&sample, line, sizeof(line)) > 0U) (void)SerialIO_SendText(line);
        Runtime_ControlComplete(Delay_GetTick());
        i++;
    }
}

static void Template_EnterStep(const Step *step, uint32_t now)
{
    const TurnConfig turn_cfg = TURN_CONFIG_90_SKID;
    const GyroCruiseConfig cruise_cfg = GYRO_CRUISE_CONFIG_DEFAULT;

    Motor_BrakeAll();
    switch(step->action)
    {
        case ACT_TRACK_TO_JUNCTION:
            GraySensor_ResetTracking();
            Marker_Init(&tpl_marker, 10UL, 40UL, 300UL);
            break;
        case ACT_TURN_LEFT_90:
            Turn_Start(&tpl_turn, &turn_cfg, +1, now);
            break;
        case ACT_GYRO_STRAIGHT_LINE:
            GyroCruise_Start(&tpl_cruise, &cruise_cfg, tpl_gyro.total_yaw_deg, 0UL, now);
            break;
        default:
            break;
    }
}

#if defined(XC_TEMPLATE_AS_MAIN) && XC_TEMPLATE_AS_MAIN
int main(void)
#else
void Demo_MainLoop_Run(void)
#endif
{
    const TaskSelectConfig menu_cfg = { 2U, 1, 5, 1, 1500UL };
    const RangeConfig range_cfg = RANGE_CONFIG_AVOID_DEFAULT;
    uint32_t last_10ms, last_60ms, last_100ms;

    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    Delay_Init();
    Motor_Init();
    Key_Init();
    GraySensor_Init();
    OLED_Init();

    SignalIO_Init();
    SerialIO_Init();
    EncoderIO_Init();
    {
        uint32_t init_tick = Delay_GetTick(), cnt_l = 0UL, cnt_r = 0UL;
        EncoderIO_Read(&cnt_l, &cnt_r);
        /* 1500 为起调每米脉冲数 ppm，实车按标定卡推 1 米实测值替换 */
        tpl_odom_ok = (uint8_t)(Odom_Init(&tpl_odom[0], init_tick, cnt_l, 1500UL, 30UL, 120UL, 2500UL) &&
                                Odom_Init(&tpl_odom[1], init_tick, cnt_r, 1500UL, 30UL, 120UL, 2500UL));
    }
    if(SoftBus_Init())
    {
        tpl_mpu_ok = Mpu6050_Init(&SoftBus, MPU6050_ADDR_AD0_LOW);
        tpl_urm_ok = Urm09_Init(&SoftBus, URM09_DEFAULT_ADDR);
    }

    TaskSelect_Init(&tpl_menu, &menu_cfg);
    Safety_Init(&tpl_safety);
    BenchDiag_Init(&tpl_bench, 25U, 1500UL);
    RangeGate_Init(&tpl_range, &range_cfg);
    Gyro_Init(&tpl_gyro, 100U, 3.0f, 50UL);
    CmdTune_Init(&tpl_tune, tpl_tune_table, 1U);
    Pulse_Start(&tpl_beep, Delay_GetTick(), 0U, 0U, 0U);
    Trace_Reset();
    Trace_Freeze();

    last_10ms = last_60ms = last_100ms = Delay_GetTick();
    Runtime_Init(last_10ms);

    while(1)
    {
        uint32_t now = Delay_GetTick();
        uint8_t  rx_byte, emergency;
        uint32_t rx_tick;
        KeyEvent key_evt;

        Runtime_Tick(now);
        while(SerialIO_Pop(&rx_byte, &rx_tick))
        {
            CmdTuneEvent tev = CmdTune_Push(&tpl_tune, rx_byte);
            if(tev == CMD_TUNE_STOP) tpl_remote_stop = 1U;
            else if(tev == CMD_TUNE_QUERY && !tpl_safety.running) tpl_dump_csv = 1U;
            else if(tev == CMD_TUNE_PARAM) Pulse_Start(&tpl_beep, now, 40U, 40U, 1U);
        }

        key_evt = Key_GetEvent();
        emergency = (uint8_t)(key_evt == KEY_BOTH_SHORT || tpl_remote_stop);
        tpl_remote_stop = 0U;

        /* 1. 双键或远程急停：最高优先级打断一切任务和诊断 */
        if(emergency)
        {
            int8_t zl = 0, zr = 0;
            SafetyHealth h = Template_BuildHealth(1U);
            BenchDiag_Exit(&tpl_bench);
            TaskSelect_Finish(&tpl_menu);
            (void)Safety_Arbitrate(&tpl_safety, &h, 0, now, &zl, &zr);
            Motor_BrakeAll();
            Trace_Freeze();
            Pulse_Start(&tpl_beep, now, 60U, 60U, 2U);
        }
        /* 2. Runtime 或外设锁存故障态：仅单独长按 K2 确认清故障，保持待机不自动发车 */
        else if(Runtime_GetFault() != RUNTIME_FAULT_NONE || tpl_safety.latched_fault)
        {
            Motor_BrakeAll();
            TaskSelect_Finish(&tpl_menu);
            if(key_evt == KEY_DOWN_LONG)
            {
                if(Runtime_GetFault() == RUNTIME_FAULT_NONE || Runtime_AcknowledgeFault(now))
                {
                    Safety_Acknowledge(&tpl_safety);
                    Pulse_Start(&tpl_beep, now, 120U, 0U, 1U);
                }
            }
        }
        /* 3. 架空验车诊断态（待机时长按 K1 进入） */
        else if(tpl_bench.step != BENCH_OFF)
        {
            int8_t m[4];
            if(BenchDiag_Update(&tpl_bench, now, key_evt, m) == BENCH_OFF)
            {
                Motor_BrakeAll();
            }
            else
            {
                Motor_SetSpeed(MOTOR_A, m[0]);
                Motor_SetSpeed(MOTOR_B, m[1]);
                Motor_SetSpeed(MOTOR_C, m[2]);
                Motor_SetSpeed(MOTOR_D, m[3]);
            }
        }
        /* 4. 正常选关与发车流程 */
        else if(tpl_menu.state == TASK_SEL_IDLE && key_evt == KEY_UP_LONG)
        {
            Motor_BrakeAll();
            BenchDiag_Enter(&tpl_bench, now);
            Pulse_Start(&tpl_beep, now, 50U, 50U, 2U);
        }
        else
        {
            TaskSelectState mst = TaskSelect_Update(&tpl_menu, now, key_evt);
            if(tpl_menu.just_started)
            {
                SafetyHealth h = Template_BuildHealth(0U);
                uint8_t req = Template_TaskRequiredDevs(tpl_menu.task_id);
                /* 按当前任务声明的必需外设做起步门禁检查 */
                if(!Safety_RequestStart(&tpl_safety, req, &h))
                {
                    TaskSelect_Finish(&tpl_menu);
                    Pulse_Start(&tpl_beep, now, 50U, 50U, 3U);
                }
                else
                {
                    const Step *tbl = (tpl_menu.task_id == 1U) ? demo_task_basic : demo_task_nav;
                    uint16_t cnt = (tpl_menu.task_id == 1U) ? 2U : 4U;
                    Gyro_ResetYaw(&tpl_gyro);
                    Trace_Reset();
                    Steps_Start(&tpl_steps, tbl, cnt, now);
                    Pulse_Start(&tpl_beep, now, 100U, 0U, 1U);
                }
            }
            else if(tpl_menu.just_stopped || mst != TASK_SEL_RUNNING)
            {
                Safety_StopNormal(&tpl_safety);
                Trace_Freeze();
                Motor_BrakeAll();
            }
        }

        /* 待机停车时如果收到串口 '?' 查询指令，一次性导出黑匣子 CSV */
        if(tpl_dump_csv && !tpl_safety.running && tpl_bench.step == BENCH_OFF)
        {
            tpl_dump_csv = 0U;
            Template_ExportTraceCSV();
        }

        /* 60 ms 慢速节拍：读超声波 */
        if(tpl_urm_ok && (uint32_t)(now - last_60ms) >= 60UL)
        {
            uint16_t mm = 0U;
            Urm09Status ust;
            last_60ms = now;
            ust = Urm09_ReadStatus(&SoftBus, URM09_DEFAULT_ADDR, &mm);
            if(ust == URM09_OUT_OF_RANGE) RangeGate_SampleOpenAir(&tpl_range, now);
            else RangeGate_Sample(&tpl_range, now, mm, (uint8_t)(ust == URM09_OK));
        }

        /* 10 ms 主控制节拍 */
        if((uint32_t)(now - last_10ms) >= TRACK_CONTROL_PERIOD_MS)
        {
            int8_t  out_l = 0, out_r = 0;
            uint8_t bits, beep_on, cur_act = 0U;
            last_10ms = now;

            GraySensor_UpdateAll();
            bits = GraySensor_GetPattern();
            if(tpl_odom_ok)
            {
                uint32_t cnt_l = 0UL, cnt_r = 0UL;
                EncoderIO_Read(&cnt_l, &cnt_r);
                (void)Odom_UpdateWithDir(&tpl_odom[0], now, cnt_l, (int8_t)(tpl_prev_l < 0 ? -1 : 1));
                (void)Odom_UpdateWithDir(&tpl_odom[1], now, cnt_r, (int8_t)(tpl_prev_r < 0 ? -1 : 1));
            }
            if(tpl_mpu_ok)
            {
                float dps = 0.0f;
                uint8_t ok = Mpu6050_ReadZ(&SoftBus, MPU6050_ADDR_AD0_LOW, &dps);
                (void)Gyro_Update(&tpl_gyro, now, dps, ok);
            }

            if(tpl_bench.step == BENCH_OFF)
            {
                SafetyHealth h = Template_BuildHealth(0U);
                if(tpl_safety.running)
                {
                    const Step *cur = Steps_Current(&tpl_steps);
                    uint8_t done = 0U, abort_run = 0U;
                    if(cur && tpl_steps.entered) Template_EnterStep(cur, now);
                    if(cur)
                    {
                        cur_act = cur->action;
                        switch(cur->action)
                        {
                            case ACT_TRACK_TO_JUNCTION:
                            {
                                uint8_t spd = (uint8_t)(tpl_base_pwm + 0.5f);
                                uint8_t hit = (uint8_t)(Line7_JunctionType(bits) != LINE7_JUNCTION_NONE);
                                GraySensor_CalculateTrackingSpeeds(spd, &out_l, &out_r);
                                if(Marker_Update(&tpl_marker, now, hit, (uint8_t)(bits == 0x08U)))
                                {
                                    Pulse_Start(&tpl_beep, now, 60U, 60U, 1U);
                                    if(tpl_marker.count >= (uint32_t)tpl_menu.param) done = 1U;
                                }
                                if(GraySensor_TrackingStopped()) abort_run = 1U;
                                break;
                            }
                            case ACT_TURN_LEFT_90:
                            {
                                TurnState tst = Turn_Update(
                                    &tpl_turn, now, (uint8_t)((bits & 0x08U) == 0U),
                                    (uint8_t)(bits == 0x08U || bits == 0x0CU || bits == 0x18U),
                                    &out_l, &out_r);
                                if(tst == TURN_DONE) done = 1U;
                                else if(tst == TURN_FAILED) abort_run = 1U;
                                break;
                            }
                            case ACT_GYRO_STRAIGHT_LINE:
                            {
                                Drive d;
                                GyroCruiseState gst = GyroCruise_Update(
                                    &tpl_cruise, now, tpl_gyro.total_yaw_deg, tpl_gyro.last_dps,
                                    (uint8_t)(tpl_gyro.state == GYRO_READY),
                                    (uint8_t)(bits != 0U), 0UL, &d);
                                out_l = d.left;
                                out_r = d.right;
                                if(gst == CRUISE_HIT_LINE)
                                {
                                    Pulse_Start(&tpl_beep, now, 80U, 80U, 2U);
                                    done = 1U;
                                }
                                else if(gst == CRUISE_TIMEOUT || gst == CRUISE_FAULT) abort_run = 1U;
                                break;
                            }
                            default:
                                out_l = out_r = 0;
                                break;
                        }
                        if(Steps_Update(&tpl_steps, now, done, abort_run) != STEPS_RUNNING)
                        {
                            out_l = out_r = 0;
                            Safety_StopNormal(&tpl_safety);
                            TaskSelect_Finish(&tpl_menu);
                            Trace_Freeze();
                        }
                    }
                }

                /* 唯一安全仲裁与电机输出点（若必需传感器中途断线立即清零锁停！） */
                if(Safety_Arbitrate(&tpl_safety, &h, &tpl_range, now, &out_l, &out_r) != SAFETY_OK)
                {
                    tpl_prev_l = tpl_prev_r = 0;
                    if(tpl_menu.state == TASK_SEL_RUNNING)
                    {
                        uint32_t avg_mm = (tpl_odom[0].mm + tpl_odom[1].mm) / 2UL;
                        TaskSelect_Finish(&tpl_menu);
                        Trace_RecordEx(now, cur_act, 0, 0, (uint8_t)tpl_safety.reason,
                                       (int16_t)tpl_odom[0].signed_mm_s, (int16_t)tpl_odom[1].signed_mm_s,
                                       (int16_t)(tpl_gyro.total_yaw_deg * 10.0f), avg_mm, 0U);
                        Trace_Freeze();
                    }
                    Motor_BrakeAll();
                    Motor_DisableStandby();
                }
                else
                {
                    uint32_t avg_mm = (tpl_odom[0].mm + tpl_odom[1].mm) / 2UL;
                    tpl_prev_l = out_l;
                    tpl_prev_r = out_r;
                    if(out_l == 0 && out_r == 0)
                    {
                        Motor_BrakeAll();
                        Motor_DisableStandby();
                    }
                    else
                    {
                        Motor_EnableStandby();
                        Motor_SetLeftRight(out_l, out_r);
                    }
                    Trace_RecordEx(now, cur_act, out_l, out_r, 0U,
                                   (int16_t)tpl_odom[0].signed_mm_s, (int16_t)tpl_odom[1].signed_mm_s,
                                   (int16_t)(tpl_gyro.total_yaw_deg * 10.0f), avg_mm, 0U);
                }
            }

            beep_on = Pulse_Update(&tpl_beep, now);
            SignalIO_Set(beep_on, beep_on);
            Runtime_ControlComplete(Delay_GetTick());
        }

        if((uint32_t)(now - last_100ms) >= 100UL)
        {
            last_100ms = now;
            OLED_ShowString(1, 1, tpl_bench.step != BENCH_OFF ?
                            BenchDiag_StepText(tpl_bench.step) :
                            Safety_ReasonText(tpl_safety.reason));
            OLED_ShowNum(2, 1, tpl_menu.task_id, 1);
            OLED_ShowNum(2, 3, (uint32_t)tpl_menu.param, 2);
        }
    }
}
