/* ============================================================================
 * 通用模块组合调用示例（Examples/UseModules.c）
 * ----------------------------------------------------------------------------
 * 共 10 段完全独立的积木示例：按题目需要挑出对应段落，复制它的 #include、
 * 状态变量、初始化和周期函数即可使用，全部使用具名/默认配置宏，方便现场改参数。
 * 约定：控制循环建议 10 ms 一次；now 为 uint32_t 毫秒时钟，禁止调用阻塞 Delay_ms。
 * ============================================================================ */

#include "Tracker.h"
#include "Marker.h"
#include "Pulse.h"
#include "Stopwatch.h"
#include "Turn.h"
#include "Steps.h"
#include "Odom.h"
#include "WheelPI.h"
#include "Travel.h"
#include "Drive.h"
#include "Gyro.h"
#include "Heading.h"
#include "GyroCruise.h"
#include "SpeedTrack.h"
#include "RangeGate.h"
#include "Vision.h"
#include "SerialLink.h"
#include "Servo.h"
#include "SwitchIn.h"
#include "Buttons.h"
#include "TaskSelect.h"

/* ============================================================================
 * 示例 1：七路数字灰度循迹（Line7 + Tracker）
 * 若只需要偏差自己写控制，只用 Line7_Push() 和 Line7_Error() 即可。
 * ============================================================================ */
static Line7   ex_row;
static Tracker ex_car;

void Follow_Start(uint32_t now)
{
    Line7_Init(&ex_row);
    Tracker_Init(&ex_car, now);
}

void Follow_Tick(uint32_t now, uint8_t bits, int8_t *left, int8_t *right)
{
    Line7_Push(&ex_row, bits);
    Tracker_Update(&ex_car, &ex_row, now, 50U, left, right);
    /* STM32 原工程直接把 *left, *right 传给 Motor_SetLeftRight(*left, *right)。
     * ex_car.stopped == 1 时自动保持 0，需人工确认后重新 Follow_Start。 */
}

/* ============================================================================
 * 示例 2：横线/路口计数、分段计时与非阻塞声光提示（Marker + Stopwatch + Pulse）
 * ============================================================================ */
static Marker    ex_mark;
static Pulse     ex_beep;
static Stopwatch ex_watch;

void Event_Start(uint32_t now)
{
    /* 参数：命中确认 10 ms、离开确认 40 ms、两次计数最小间隔 300 ms */
    Marker_Init(&ex_mark, 10UL, 40UL, 300UL);
    Stopwatch_Start(&ex_watch, now);
    Pulse_Start(&ex_beep, now, 0U, 0U, 0U);
}

uint8_t Event_Tick(uint32_t now, uint8_t bits)
{
    /* 0x3E 表示中间 5 路全黑（横线/十字），0x08 表示回到中心窄线 */
    if(Marker_Update(&ex_mark, now, (uint8_t)((bits & 0x3EU) == 0x3EU), (uint8_t)(bits == 0x08U)))
    {
        /* 鸣叫 2 声：响 80 ms、停 80 ms */
        Pulse_Start(&ex_beep, now, 80U, 80U, 2U);
        (void)Stopwatch_Lap(&ex_watch, now);
    }
    return Pulse_Update(&ex_beep, now); /* 输出 0/1 给 SignalIO_Set(on, on) */
}

/* ============================================================================
 * 示例 3：四轮差速路口 90° 左/右转 & 180° 原地掉头（Turn）
 * 推荐使用内侧轮反转（TURN_CONFIG_90_SKID），克服四轮橡胶胎横向摩擦！
 * ============================================================================ */
static Turn ex_corner;

void Corner_Begin90(uint32_t now, int8_t direction)
{
    const TurnConfig cfg = TURN_CONFIG_90_SKID; /* 改参数可直接替换大括号里的字段 */
    Turn_Start(&ex_corner, &cfg, direction, now); /* direction: +1 左转，-1 右转 */
}

void Corner_BeginUturn(uint32_t now, int8_t direction)
{
    const TurnConfig cfg = TURN_CONFIG_180_UTURN;
    Turn_StartUturn(&ex_corner, &cfg, direction, now);
}

TurnState Corner_Tick(uint32_t now, uint8_t bits, int8_t *left, int8_t *right)
{
    uint8_t departed = (uint8_t)((bits & 0x08U) == 0U);
    uint8_t centered = (uint8_t)(bits == 0x08U || bits == 0x0CU || bits == 0x18U);
    return Turn_Update(&ex_corner, now, departed, centered, left, right);
}

/* ============================================================================
 * 示例 4：超声波避障限速（RangeGate + Urm09Status）
 * 避障模式下前方空旷（无回波/超量程）全速通行，不会误报故障锁车！
 * ============================================================================ */
static RangeGate ex_front;

void Front_Init(void)
{
    const RangeConfig cfg = RANGE_CONFIG_AVOID_DEFAULT; /* 改跟车模式换 RANGE_CONFIG_FOLLOW_DEFAULT */
    RangeGate_Init(&ex_front, &cfg);
}

uint8_t Front_Tick(uint32_t now, uint8_t fresh, uint8_t open_air, uint8_t valid, uint16_t mm)
{
    if(fresh)
    {
        if(open_air) RangeGate_SampleOpenAir(&ex_front, now);
        else RangeGate_Sample(&ex_front, now, mm, valid);
    }
    return RangeGate_Limit(&ex_front, now, 60U); /* 返回 0 时整车立即刹车 */
}

/* ============================================================================
 * 示例 5：AB 双相编码器测速 + 轮速闭环 + 连续多段定距停车（Odom + WheelPI + Travel）
 * 特点：起步首帧立即输出前馈占空比不干等；支持多段连续定距（Travel_StartFrom）。
 * ============================================================================ */
static Odom    ex_enc[2];
static WheelPI ex_pi[2];
static Travel  ex_trip;
static Drive   ex_last_drive;
static uint8_t ex_pi_primed;

void Distance_InitEncoders(uint32_t now, int32_t left_cnt, int32_t right_cnt)
{
    const WheelConfig pi_cfg = WHEEL_CONFIG_DEFAULT;
    /* 1500 必须替换成实车推 1.00 米读到的真实脉冲数 ppm！ */
    Odom_InitSigned(&ex_enc[0], now, left_cnt,  1500UL, 30UL, 120UL, 2500UL);
    Odom_InitSigned(&ex_enc[1], now, right_cnt, 1500UL, 30UL, 120UL, 2500UL);
    WheelPI_Init(&ex_pi[0], &pi_cfg);
    WheelPI_Init(&ex_pi[1], &pi_cfg);
}

void Distance_StartSegment(uint32_t now, uint32_t target_mm)
{
    TravelConfig trip_cfg = TRAVEL_CONFIG_DEFAULT;
    trip_cfg.target_mm = target_mm;
    WheelPI_ClearFault(&ex_pi[0]);
    WheelPI_ClearFault(&ex_pi[1]);
    /* 自动锁存当前累计里程作为本段起点，连续跑第 2 段、第 3 段不会误判完成 */
    Travel_StartFrom(&ex_trip, &trip_cfg, now, ex_enc[0].mm, ex_enc[1].mm);
    ex_last_drive.left = ex_last_drive.right = 0;
    ex_pi_primed = 0U;
}

Drive Distance_Tick(uint32_t now, int32_t left_cnt, int32_t right_cnt)
{
    uint32_t dt = now - ex_enc[0].tick;
    OdomResult l = Odom_UpdateSigned(&ex_enc[0], now, left_cnt);
    OdomResult r = Odom_UpdateSigned(&ex_enc[1], now, right_cnt);
    uint16_t target = Travel_Update(&ex_trip, now, ex_enc[0].mm, ex_enc[1].mm,
                                    (uint8_t)(l != ODOM_ERROR && r != ODOM_ERROR));
    if(target > 0U && !ex_pi_primed)
    {
        /* 首帧立即用前馈起步，不等 30 ms 测速窗 */
        ex_last_drive.left  = WheelPI_Feedforward(&ex_pi[0], (int32_t)target);
        ex_last_drive.right = WheelPI_Feedforward(&ex_pi[1], (int32_t)target);
        ex_pi_primed = 1U;
    }
    if(target > 0U && l == ODOM_FRESH && r == ODOM_FRESH)
    {
        ex_last_drive.left  = WheelPI_UpdateSigned(&ex_pi[0], (int32_t)target, ex_enc[0].signed_mm_s, dt, 1U);
        ex_last_drive.right = WheelPI_UpdateSigned(&ex_pi[1], (int32_t)target, ex_enc[1].signed_mm_s, dt, 1U);
    }
    if(ex_pi[0].fault || ex_pi[1].fault) ex_trip.state = TRAVEL_FAULT;
    if(!target || ex_trip.state != TRAVEL_RUN) ex_last_drive.left = ex_last_drive.right = 0;
    return ex_last_drive;
}

/* ============================================================================
 * 示例 6：无轨陀螺仪锁航向直行（踩线切循迹）+ PD 相对定角转弯（Gyro + GyroCruise + Heading）
 * ============================================================================ */
static Gyro       ex_gyro;
static GyroCruise ex_cruise;
static Heading    ex_turn_deg;

void Nav_BeginStraightFindLine(uint32_t now)
{
    const GyroCruiseConfig cfg = GYRO_CRUISE_CONFIG_DEFAULT;
    /* 锁定当前航向直行，连续 20 ms 踩到黑线即返回 CRUISE_HIT_LINE */
    GyroCruise_Start(&ex_cruise, &cfg, ex_gyro.total_yaw_deg, 0UL, now);
}

GyroCruiseState Nav_TickStraight(uint32_t now, uint8_t bits, Drive *out)
{
    return GyroCruise_Update(&ex_cruise, now,
                             ex_gyro.total_yaw_deg, ex_gyro.last_dps,
                             (uint8_t)(ex_gyro.state == GYRO_READY),
                             (uint8_t)(bits != 0U), 0UL, out);
}

void Nav_BeginTurnDelta(uint32_t now, float delta_deg)
{
    const HeadingConfig cfg = HEADING_CONFIG_DEFAULT;
    /* delta_deg 传 +90.0f 左转、-90.0f 右转、+180.0f 掉头，彻底无 ±180° 跳变 */
    Heading_StartRelative(&ex_turn_deg, &cfg, ex_gyro.total_yaw_deg, delta_deg, now);
}

Drive Nav_TickTurnDelta(uint32_t now)
{
    int8_t steer = Heading_UpdatePD(&ex_turn_deg, now,
                                    ex_gyro.total_yaw_deg, ex_gyro.last_dps,
                                    (uint8_t)(ex_gyro.state == GYRO_READY));
    return Drive_Mix(0, steer, 65U, 1U); /* signed_drive=1 允许左右轮正反转原地旋转 */
}

/* ============================================================================
 * 示例 7：编码器闭环定速循迹 + 指定秒数自动配速（SpeedTrack + WheelPI）
 * ============================================================================ */
static SpeedTrack ex_speed_track;

void SpeedFollow_Init(void)
{
    const SpeedTrackConfig cfg = SPEED_TRACK_CONFIG_DEFAULT;
    SpeedTrack_Init(&ex_speed_track, &cfg);
}

void SpeedFollow_Targets(int8_t line_error, uint32_t remain_mm, uint32_t remain_ms,
                         int32_t *left_mm_s, int32_t *right_mm_s)
{
    /* 若只需固定速度（如 500 mm/s），直接把 target 设为 500 即可；
     * 若要求规定时间到达，调用 SpeedTrack_PaceSpeed 自动配速： */
    uint16_t target = SpeedTrack_PaceSpeed(remain_mm, remain_ms, 250U, 800U);
    SpeedTrack_Compute(&ex_speed_track, line_error, target, 10UL, left_mm_s, right_mm_s);
}

/* ============================================================================
 * 示例 8：双向串口命令收发 + 视觉解帧（SerialLink + Vision）
 * ============================================================================ */
static SerialLink ex_link;
static Vision     ex_vision;

void Comm_Init(void)
{
    SerialLink_Init(&ex_link);
    Vision_Init(&ex_vision); /* 默认允许固定帧序号 seq=0，不挑视觉脚本写法 */
}

void Comm_BuildCmd(uint8_t cmd, int16_t arg, uint8_t frame_out[SERIALLINK_FRAME_LEN])
{
    SerialLink_Pack(cmd, arg, frame_out); /* 再传给 SerialIO_SendBytes(frame_out, 6) 发出 */
}

/* ============================================================================
 * 示例 9：舵机平滑角度控制 + 外部光电/微动开关防抖（Servo + SwitchIn）
 * ============================================================================ */
static Servo    ex_pan_servo;
static SwitchIn ex_load_switch;

void Aux_Init(uint32_t now, uint8_t raw_sw)
{
    const ServoConfig scfg = SERVO_CONFIG_180_DEFAULT;
    Servo_Init(&ex_pan_servo, &scfg, 90.0f);         /* 初始居中 90° */
    SwitchIn_Init(&ex_load_switch, 150UL, 150UL, raw_sw, now); /* 装/取物均防抖 150 ms */
}

uint16_t Aux_Tick(uint32_t now, uint8_t raw_sw, float target_deg, SwitchEvent *evt_out)
{
    if(evt_out) *evt_out = SwitchIn_Update(&ex_load_switch, now, raw_sw);
    Servo_SetTarget(&ex_pan_servo, target_deg);
    return Servo_Update(&ex_pan_servo, 10UL); /* 返回 500..2500 us 交给 ServoIO_SetPulseUs */
}

/* ============================================================================
 * 示例 10：比赛现场按键选模式/调参数 + 通用动作顺序表（TaskSelect + Steps）
 * ============================================================================ */
static TaskSelect ex_menu;
static Steps      ex_flow;

void Menu_Init(void)
{
    const TaskSelectConfig mcfg = TASK_SELECT_CONFIG_DEFAULT; /* 4 模式、1..5 圈、1.5 秒延时发车 */
    TaskSelect_Init(&ex_menu, &mcfg);
}

const Step *Menu_FlowTick(uint32_t now, KeyEvent key_evt, uint8_t step_done, uint8_t emergency)
{
    /* 动作表：每行 {动作编号, 参数, 超时上限ms, 是否等待事件完成} */
    static const Step list[] = {
        { /* action */ 1U, /* value */ 45, /* duration_ms */ 5000UL, /* wait_event */ 1U },
        { /* action */ 2U, /* value */  0, /* duration_ms */  500UL, /* wait_event */ 0U },
        { /* action */ 3U, /* value */  1, /* duration_ms */ 1200UL, /* wait_event */ 1U }
    };
    TaskSelectState st = TaskSelect_Update(&ex_menu, now, key_evt);
    if(ex_menu.just_started) Steps_Start(&ex_flow, list, 3U, now);
    if(st != TASK_SEL_RUNNING) return 0; /* 待机或倒计时中一律返回空指针 -> 停车 */
    Steps_Update(&ex_flow, now, step_done, emergency);
    return Steps_Current(&ex_flow); /* 空指针立即停车；ex_flow.entered==1 时初始化新步骤 */
}
