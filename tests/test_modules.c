/* 全部 25 个核心模块的独立主机回归测试（不依赖单片机头文件） */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "Buttons.h"
#include "Tracker.h"
#include "Drive.h"
#include "Turn.h"
#include "Marker.h"
#include "Pulse.h"
#include "Stopwatch.h"
#include "Steps.h"
#include "Odom.h"
#include "Travel.h"
#include "WheelPI.h"
#include "Gyro.h"
#include "Heading.h"
#include "GyroCruise.h"
#include "SpeedTrack.h"
#include "RangeGate.h"
#include "Vision.h"
#include "SerialLink.h"
#include "WitImu.h"
#include "CmdTune.h"
#include "Servo.h"
#include "SwitchIn.h"
#include "TaskSelect.h"
#include "SafetyArbiter.h"
#include "BenchDiag.h"
#include "ContestCombos.h"

static void TestIndependentTracking(void)
{
    Line7 a, b;
    Tracker ta, tb;
    int8_t la, ra, lb, rb;
    uint32_t i;
    unsigned pattern, speed;
    Line7_Init(&a);
    Line7_Init(&b);
    Tracker_Init(&ta, 0);
    Tracker_Init(&tb, 0);
    for(i = 0; i < 100; i++)
    {
        Line7_Push(&a, 0x10);
        Line7_Push(&b, 0x04);
        Tracker_Update(&ta, &a, 10*i, 60, &la, &ra);
        Tracker_Update(&tb, &b, 10*i, 60, &lb, &rb);
        assert(la == rb && ra == lb);
    }
    assert(ta.tracking_pid.i_term > 0 && tb.tracking_pid.i_term < 0);
    Tracker_Reset(&ta, 1000);
    assert(ta.stats.total_time == 990 && ta.tracking_pid.i_term == 0 && tb.tracking_pid.i_term < 0);
    for(pattern = 0; pattern < 128; pattern++)
    {
        for(speed = 0; speed <= 255; speed++)
        {
            Line7_Init(&a);
            Tracker_Init(&ta, 0);
            Line7_Push(&a, 8);
            for(i = 0; i < 20; i++) Tracker_Update(&ta, &a, 10*i, 60, &la, &ra);
            for(; i < 30; i++)
            {
                Line7_Push(&a, (uint8_t)pattern);
                Tracker_Update(&ta, &a, 10*i, (uint8_t)speed, &la, &ra);
                assert(la >= 0 && ra >= 0 && la <= 100 && ra <= 100);
                if(!speed || ta.stopped) assert(!la && !ra);
            }
        }
    }
    for(pattern = 0; pattern < 128; pattern++)
    {
        uint8_t p = (uint8_t)pattern, mirror = 0, bit;
        Line7Junction jt, mjt;
        for(bit = 0; bit < 7; bit++) if(p & (1U << bit)) mirror |= (uint8_t)(1U << (6U - bit));
        jt = Line7_JunctionType(p);
        mjt = Line7_JunctionType(mirror);
        if(jt == LINE7_JUNCTION_LEFT) assert(mjt == LINE7_JUNCTION_RIGHT);
        else if(jt == LINE7_JUNCTION_RIGHT) assert(mjt == LINE7_JUNCTION_LEFT);
        else assert(mjt == jt);
    }
    assert(Line7_JunctionType(0x08) == LINE7_JUNCTION_NONE);
    assert(Line7_JunctionType(0x60) == LINE7_JUNCTION_NONE);
    assert(Line7_JunctionType(0x70) == LINE7_JUNCTION_LEFT);
    assert(Line7_JunctionType(0x78) == LINE7_JUNCTION_LEFT);
    assert(Line7_JunctionType(0x7C) == LINE7_JUNCTION_LEFT);
    assert(Line7_JunctionType(0x07) == LINE7_JUNCTION_RIGHT);
    assert(Line7_JunctionType(0x0F) == LINE7_JUNCTION_RIGHT);
    assert(Line7_JunctionType(0x1F) == LINE7_JUNCTION_RIGHT);
    assert(Line7_JunctionType(0x3E) == LINE7_JUNCTION_CROSS_OR_T);
    assert(Line7_JunctionType(0x7F) == LINE7_JUNCTION_CROSS_OR_T);
    puts("PASS: separate line and PID states, 128-pattern junction symmetry and 128 x 256 armed combinations");
}

static void TestEventsAndMenu(void)
{
    Marker m;
    Stopwatch w;
    Pulse p;
    Buttons b;
    SwitchIn sw;
    TaskSelect menu;
    const TaskSelectConfig mcfg = TASK_SELECT_CONFIG_DEFAULT;
    uint32_t z = UINT32_MAX - 100U;
    unsigned i;

    Buttons_Init(&b, 20, 800);
    for(i = 0; i < 1200; i++) assert(Buttons_Update(&b, i, 0, 1) == KEY_NONE);
    assert(Buttons_Update(&b, 1200, 0, 0) == KEY_NONE);
    assert(Buttons_Update(&b, 1210, 0, 1) == KEY_NONE);
    assert(Buttons_Update(&b, 1230, 0, 1) == KEY_NONE);
    assert(Buttons_Update(&b, 2030, 0, 1) == KEY_DOWN_LONG);

    Marker_Init(&m, 10, 30, 100);
    for(i = 0; i < 50; i += 10) assert(!Marker_Update(&m, z+i, 1, 0));
    for(; i <= 80; i += 10) assert(!Marker_Update(&m, z+i, 0, 1));
    assert(m.armed);
    assert(!Marker_Update(&m, z+90, 1, 0));
    assert(!Marker_Update(&m, z+100, 0, 0));
    assert(!Marker_Update(&m, z+110, 1, 0));
    assert(Marker_Update(&m, z+120, 1, 0));
    for(i = 130; i <= 180; i += 10) assert(!Marker_Update(&m, z+i, 0, 1));
    for(; i <= 350; i += 10) assert(!Marker_Update(&m, z+i, 1, 0));
    assert(!m.armed && m.count == 1);
    for(; i <= 390; i += 10) assert(!Marker_Update(&m, z+i, 0, 1));
    assert(!Marker_Update(&m, z+400, 1, 1));
    assert(!Marker_Update(&m, z+410, 1, 0));
    assert(Marker_Update(&m, z+420, 1, 0) && m.count == 2);

    Stopwatch_Start(&w, z);
    assert(Stopwatch_Lap(&w, z+50) == 50);
    Stopwatch_Pause(&w, z+80);
    assert(Stopwatch_Read(&w, z+120) == 80);
    Stopwatch_Resume(&w, z+150);
    assert(Stopwatch_Lap(&w, z+170) == 50 && Stopwatch_Read(&w, z+170) == 100);

    Pulse_Start(&p, z, 40, 60, 3);
    for(i = 0; i < 400; i++) assert(Pulse_Update(&p, z+i) == (i < 300 && i % 100 < 40));
    Pulse_Start(&p, 0, 0, 0, 1);
    assert(!Pulse_Update(&p, 0));

    /* SwitchIn 外部开关量非对称防抖与保持时长 */
    SwitchIn_Init(&sw, 50, 80, 0, z);
    assert(!sw.active);
    assert(SwitchIn_Update(&sw, z+10, 1) == SWITCH_EVT_NONE);
    assert(SwitchIn_Update(&sw, z+40, 0) == SWITCH_EVT_NONE); /* 抖动被滤除 */
    assert(SwitchIn_Update(&sw, z+50, 1) == SWITCH_EVT_NONE);
    assert(SwitchIn_Update(&sw, z+90, 1) == SWITCH_EVT_NONE);
    assert(SwitchIn_Update(&sw, z+100, 1) == SWITCH_EVT_ACTIVATED && sw.active);
    assert(SwitchIn_HoldMs(&sw, z+150) == 50);
    assert(SwitchIn_Update(&sw, z+160, 0) == SWITCH_EVT_NONE);
    assert(SwitchIn_Update(&sw, z+239, 0) == SWITCH_EVT_NONE && sw.active);
    assert(SwitchIn_Update(&sw, z+240, 0) == SWITCH_EVT_RELEASED && !sw.active);

    /* TaskSelect 现场选关、调圈数、延时发车与急停 */
    TaskSelect_Init(&menu, &mcfg);
    assert(menu.task_id == 1 && menu.param == 1 && menu.state == TASK_SEL_IDLE);
    TaskSelect_Update(&menu, z, KEY_UP_SHORT);
    assert(menu.task_id == 2);
    TaskSelect_Update(&menu, z+10, KEY_DOWN_SHORT);
    assert(menu.param == 2);
    assert(TaskSelect_Update(&menu, z+20, KEY_DOWN_LONG) == TASK_SEL_COUNTDOWN);
    assert(TaskSelect_RemainMs(&menu, z+520) == 1000);
    assert(TaskSelect_Update(&menu, z+1520, KEY_NONE) == TASK_SEL_RUNNING && menu.just_started);
    assert(TaskSelect_Update(&menu, z+1530, KEY_NONE) == TASK_SEL_RUNNING && !menu.just_started);
    assert(TaskSelect_Update(&menu, z+1600, KEY_BOTH_SHORT) == TASK_SEL_IDLE && menu.just_stopped);
    puts("PASS: buttons, marker, stopwatch, pulse, switch debounce and field task menu");
}

static void TestActionsAndTurns(void)
{
    const Step plan[] = {{1,50,500,1},{2,0,300,0},{3,-1,500,1}};
    Steps s;
    Turn turn;
    TurnConfig skid90 = {20, 100, 20, 500, 45, -45, 1};
    TurnConfig uturn2 = {0, 100, 20, 800, 50, -50, 2};
    int8_t l, r;
    int i, j;
    Drive d, rev;
    uint32_t z = UINT32_MAX - 42U;

    Steps_Start(&s, plan, 3, z);
    assert(s.entered && Steps_Current(&s)->value == 50);
    assert(Steps_Update(&s, z+100, 1, 0) == STEPS_RUNNING && s.index == 1);
    assert(Steps_Update(&s, z+110, 1, 0) == STEPS_RUNNING && !s.entered && s.index == 1);
    assert(Steps_Update(&s, z+400, 0, 0) == STEPS_RUNNING && s.entered && s.index == 2);
    assert(Steps_Update(&s, z+900, 1, 0) == STEPS_TIMEOUT);
    assert(!Steps_Current(&s) && Steps_Update(&s, z+901, 1, 0) == STEPS_TIMEOUT);

    /* 四轮原地正反转差速 90° 左右镜像对称 */
    for(i = -1; i <= 1; i += 2)
    {
        Turn_Start(&turn, &skid90, (int8_t)i, z);
        assert(Turn_Update(&turn, z, 0, 1, &l, &r) == TURN_ADVANCE && l == 45 && r == 45);
        assert(Turn_Update(&turn, z+20, 0, 1, &l, &r) == TURN_SEEK && l == -i*45 && r == i*45);
        assert(Turn_Update(&turn, z+150, 1, 0, &l, &r) == TURN_SEEK);
        /* 陀螺仪最小角度门控：未到 60° 时即使踩线也不提前结束 */
        assert(Turn_UpdateWithGyro(&turn, z+160, 0, 1, 40.0f, 60.0f, &l, &r) == TURN_SEEK && r == i*45);
        assert(Turn_UpdateWithGyro(&turn, z+180, 0, 1, 75.0f, 60.0f, &l, &r) == TURN_SEEK && !l && !r);
        assert(Turn_UpdateWithGyro(&turn, z+200, 0, 1, 88.0f, 60.0f, &l, &r) == TURN_DONE && !l && !r);
    }

    /* 180° 掉头跨过第 1 条岔线、捕到第 2 条目标线才停 */
    Turn_StartUturn(&turn, &uturn2, 1, z);
    assert(turn.state == TURN_SEEK);
    assert(Turn_Update(&turn, z+110, 1, 0, &l, &r) == TURN_SEEK && l == -50 && r == 50);
    assert(Turn_Update(&turn, z+130, 0, 1, &l, &r) == TURN_SEEK && turn.lines_seen == 1); /* 跨过第1条线不刹车 */
    assert(Turn_Update(&turn, z+160, 1, 0, &l, &r) == TURN_SEEK);
    assert(Turn_Update(&turn, z+200, 0, 1, &l, &r) == TURN_SEEK && !l && !r); /* 捕到第2条线开始刹车确认 */
    assert(Turn_Update(&turn, z+220, 0, 1, &l, &r) == TURN_DONE && !l && !r);

    for(i = -125; i <= 125; i++) for(j = -125; j <= 125; j++)
    {
        d = Drive_Mix((int16_t)i, (int16_t)j, 90, 0);
        rev = Drive_Mix((int16_t)i, (int16_t)-j, 90, 0);
        assert(d.left == rev.right && d.right == rev.left);
        assert(d.left >= 0 && d.left <= 90 && d.right >= 0 && d.right <= 90);
    }
    d = Drive_Mix(0, 60, 100, 1); rev = Drive_Mix(0, -60, 100, 1);
    assert(d.left == -60 && d.right == 60);
    d = Drive_Ramp(d, rev, 5, 8);
    assert(!d.left && !d.right);
    d = Drive_Ramp(d, rev, 5, 8);
    assert(d.left == 5 && d.right == -5);
    puts("PASS: action table, 4WD skid turns, 180 U-turn pass-lines, gyro-gated turn and mixing");
}

static void TestWheelsAndSpeedTrack(void)
{
    Odom o;
    WheelPI p;
    Travel run;
    SpeedTrack st;
    const WheelConfig cfg = {0.1f, 0.05f, 0.2f, 15.0f, 200UL, 100UL, 90U};
    const TravelConfig tc = {1000UL, 200UL, 100UL, 6000UL, 500UL, 500U, 150U};
    const SpeedTrackConfig stc = SPEED_TRACK_CONFIG_DEFAULT;
    int32_t ls, rs;
    uint32_t i, z = UINT32_MAX - 20U;

    /* 单相无符号 + 亚毫米精度保留 */
    assert(Odom_Init(&o, z, z, 1500, 40, 100, 2000));
    assert(Odom_Update(&o, z+10, z+5) == ODOM_WAIT);
    assert(Odom_Update(&o, z+40, z+30) == ODOM_FRESH);
    assert(o.mm == 20 && o.mm_s == 500);
    for(i = 1; i <= 1500; i++) assert(Odom_Update(&o, z+40+40*i, z+30+i) == ODOM_FRESH);
    assert(o.mm == 1020);

    /* 有符号正交编码器正反转测速计程 */
    assert(Odom_InitSigned(&o, 0, 100, 1000, 50, 150, 2000));
    assert(Odom_UpdateSigned(&o, 50, 150) == ODOM_FRESH && o.signed_mm == 50 && o.signed_mm_s == 1000);
    assert(Odom_UpdateSigned(&o, 100, 120) == ODOM_FRESH && o.signed_mm == 20 && o.signed_mm_s == -600);
    Odom_ResetDistance(&o);
    assert(o.mm == 0 && o.signed_mm == 0);

    /* WheelPI 起步前馈、正反转双向闭环与清故障 */
    WheelPI_Init(&p, &cfg);
    assert(WheelPI_Feedforward(&p, 500) == 50 && WheelPI_Feedforward(&p, -500) == -50);
    assert(WheelPI_Update(&p, 500, 500, 40, 1) == 50);
    assert(WheelPI_UpdateSigned(&p, -500, -500, 40, 1) == -50);
    assert(WheelPI_UpdateSigned(&p, -500, -200, 40, 1) < -60);
    for(i = 0; i < 5; i++) WheelPI_Update(&p, 800, 0, 40, 1);
    assert(p.fault);
    WheelPI_ClearFault(&p);
    assert(!p.fault && WheelPI_Update(&p, 500, 500, 40, 1) == 50);

    /* Travel_StartFrom 连续多段定距（从累计 1000 mm 起跑第二段 1000 mm） */
    Travel_StartFrom(&run, &tc, z, 1000, 1000);
    assert(Travel_Update(&run, z+40, 1010, 1012, 1) == 500);
    assert(Travel_Update(&run, z+400, 1900, 1900, 1) == 325);
    assert(Travel_Update(&run, z+440, 2000, 2000, 1) == 0 && run.state == TRAVEL_DONE);

    /* SpeedTrack 闭环定速循迹与定时间配速 */
    SpeedTrack_Init(&st, &stc);
    SpeedTrack_Compute(&st, 0, 500, 10, &ls, &rs);
    assert(ls == 500 && rs == 500);
    SpeedTrack_Compute(&st, 33, 500, 10, &ls, &rs);
    assert(ls < rs && rs > 500);
    SpeedTrack_Reset(&st);
    assert(SpeedTrack_PaceSpeed(2000, 4000, 200, 800) == 500);
    assert(SpeedTrack_PaceSpeed(2000, 1000, 200, 800) == 800);
    puts("PASS: signed/unsigned odom, bidirectional wheel PI, multi-segment travel and speed-track pacing");
}

static void TestGyroCruiseHeadingRange(void)
{
    Gyro g;
    Heading h;
    GyroCruise gc;
    Drive out;
    const HeadingConfig hc = HEADING_CONFIG_DEFAULT;
    const GyroCruiseConfig gcc = {50, 80, 30, 1.5f, 0.1f, 200, 20, 3000, 0};
    const RangeConfig avoid_rc = RANGE_CONFIG_AVOID_DEFAULT;
    const RangeConfig follow_rc = {150, 200, 400, 1000, 120, 2, RANGE_MODE_FOLLOW, 0, 0, 0, 1};
    const RangeConfig strict2_rc = {180, 240, 500, 1500, 250, 2, RANGE_MODE_AVOID, 3, 1, 0, 2};
    RangeGate gate;
    uint32_t i, z = UINT32_MAX - 50U;

    /* Gyro 连续累计角（突破 ±180° 不折返）与清零 */
    Gyro_Init(&g, 5, 3.0f, 50);
    for(i = 0; i < 5; i++) Gyro_Update(&g, z+i*10, 1.0f, 1);
    assert(g.state == GYRO_READY);
    for(; i < 205; i++) Gyro_Update(&g, z+i*10, 101.0f, 1);
    assert(g.total_yaw_deg > 195.0f && g.yaw_deg < -155.0f);

    /* Heading 相对 +180° PD 转弯：无 ±180° 边界左右满舵抽搐，且 D 阻尼抑制过冲 */
    Heading_StartRelative(&h, &hc, g.total_yaw_deg, 180.0f, z);
    assert(Heading_UpdatePD(&h, z+10, g.total_yaw_deg, 0.0f, 1) > 0);
    /* 高角速度接近目标角时 D 阻尼提前减速或刹停 */
    assert(Heading_UpdatePD(&h, z+20, g.total_yaw_deg + 175.0f, 100.0f, 1) == 0);
    assert(Heading_UpdatePD(&h, z+30, g.total_yaw_deg + 179.5f, 0.0f, 1) == 0 && h.state == HEADING_TURN);
    assert(Heading_UpdatePD(&h, z+90, g.total_yaw_deg + 180.5f, 0.0f, 1) == 0 && h.state == HEADING_DONE);

    /* GyroCruise 无轨直行 + 踩线自动切循迹 */
    GyroCruise_Start(&gc, &gcc, 0.0f, 0, z);
    assert(GyroCruise_Update(&gc, z+50, -5.0f, 0.0f, 1, 1, 0, &out) == CRUISE_RUNNING); /* 屏蔽期内踩线忽略，向右偏则左转修正 */
    assert(out.right > out.left);
    assert(GyroCruise_Update(&gc, z+210, 0.0f, 0.0f, 1, 1, 0, &out) == CRUISE_RUNNING);
    assert(GyroCruise_Update(&gc, z+230, 0.0f, 0.0f, 1, 1, 0, &out) == CRUISE_HIT_LINE && !out.left && !out.right);

    /* 测距中值滤波独立测试组 1：干净远距窗口 + “远、近、远”单帧尖刺 -> 绝不误刹 */
    RangeGate_Init(&gate, &avoid_rc);
    RangeGate_SampleOpenAir(&gate, z);
    RangeGate_SampleOpenAir(&gate, z+60);
    RangeGate_SampleOpenAir(&gate, z+120);
    assert(RangeGate_Limit(&gate, z+130, 60) == 60);
    RangeGate_Sample(&gate, z+180, 60, 1);   /* 近距尖刺（60 mm）：窗口 [1500, 1500, 60] 中值 1500 */
    assert(RangeGate_Limit(&gate, z+190, 60) == 60);
    RangeGate_SampleOpenAir(&gate, z+240);   /* 恢复远距：窗口 [1500, 60, 1500] 中值 1500 */
    assert(RangeGate_Limit(&gate, z+250, 60) == 60);
    RangeGate_Sample(&gate, z+300, 0, 0);    /* 单次丢回波容错，不锁车 */
    assert(!gate.fault && RangeGate_Limit(&gate, z+310, 60) == 60);

    /* 测距中值滤波独立测试组 2：全新 Init + 干净远距窗口 + 连续两帧近距 -> 第1帧不刹，第2帧立刻刹！ */
    RangeGate_Init(&gate, &avoid_rc);
    RangeGate_SampleOpenAir(&gate, z);
    RangeGate_SampleOpenAir(&gate, z+60);
    RangeGate_SampleOpenAir(&gate, z+120);
    assert(RangeGate_Limit(&gate, z+130, 60) == 60);
    RangeGate_Sample(&gate, z+180, 150, 1);  /* 第 1 帧近距：窗口 [1500, 1500, 150] 中值 1500 -> 不刹 */
    assert(RangeGate_Limit(&gate, z+190, 60) == 60);
    RangeGate_Sample(&gate, z+240, 140, 1);  /* 第 2 帧近距：窗口 [1500, 150, 140] 中值 150 <= 180 -> 立刻刹！ */
    assert(RangeGate_Limit(&gate, z+250, 60) == 0);
    /* 避障驱动仲裁范围验证：近障时直行、单侧前转、前向差速全刹停；纯原地旋转与倒车允许脱困 */
    {
        int8_t l = 60, r = 60;
        RangeGate_Apply(&gate, z+250, &l, &r); assert(l == 0 && r == 0);
        l = 0; r = 60;
        RangeGate_Apply(&gate, z+250, &l, &r); assert(l == 0 && r == 0);
        l = -10; r = 60;
        RangeGate_Apply(&gate, z+250, &l, &r); assert(l == 0 && r == 0);
        l = -50; r = 50;
        RangeGate_Apply(&gate, z+250, &l, &r); assert(l == -50 && r == 50);
        l = -40; r = -40;
        RangeGate_Apply(&gate, z+250, &l, &r); assert(l == -40 && r == -40);
    }
    RangeGate_SampleOpenAir(&gate, z+300);
    RangeGate_SampleOpenAir(&gate, z+360);
    RangeGate_SampleOpenAir(&gate, z+420);
    assert(RangeGate_Limit(&gate, z+430, 60) == 60); /* 障碍移开自动恢复 */

    /* 测距独立规则测试组 3：严格连续 2 帧近距（median3=0, stop_confirm=2），“近-远-近”不触发 */
    RangeGate_Init(&gate, &strict2_rc);
    RangeGate_SampleOpenAir(&gate, z);
    RangeGate_SampleOpenAir(&gate, z+60);
    assert(RangeGate_Limit(&gate, z+70, 60) == 60);
    RangeGate_Sample(&gate, z+120, 150, 1);  /* 近(1) -> 未满连续2帧，不刹 */
    assert(RangeGate_Limit(&gate, z+130, 60) == 60);
    RangeGate_SampleOpenAir(&gate, z+180);   /* 远 -> 清零近距连续计数 */
    assert(RangeGate_Limit(&gate, z+190, 60) == 60);
    RangeGate_Sample(&gate, z+240, 150, 1);  /* 再次近(1) -> “近-远-近”不触发，仍不刹 */
    assert(RangeGate_Limit(&gate, z+250, 60) == 60);
    RangeGate_Sample(&gate, z+300, 140, 1);  /* 严格连续第 2 帧近 -> 立刻刹停！ */
    assert(RangeGate_Limit(&gate, z+310, 60) == 0);

    /* 中距线性限速下的驱动等比缩放验证（340 mm 处于 180..500 中点 -> 限幅 50%） */
    RangeGate_Init(&gate, &strict2_rc);
    RangeGate_Sample(&gate, z, 340, 1);
    RangeGate_Sample(&gate, z+60, 340, 1);
    {
        int8_t l = 40, r = 80;
        RangeGate_Apply(&gate, z+70, &l, &r);
        assert(l == 25 && r == 50); /* 原比 1:2，限幅 50% 后等比缩放为 25:50 */
    }

    /* RangeGate 严格跟车模式兼容回归 */
    RangeGate_Init(&gate, &follow_rc);
    RangeGate_Sample(&gate, z, 500, 1);
    RangeGate_Sample(&gate, z+50, 400, 1);
    assert(RangeGate_Limit(&gate, z+50, 60) == 60);
    assert(!RangeGate_Limit(&gate, z+170, 60) && gate.fault);
    puts("PASS: continuous gyro, PD relative heading, gyro cruise hit-line and avoid/follow range gate");
}

static void TestCommsAndServo(void)
{
    Vision v;
    SerialLink link;
    Servo sv;
    const ServoConfig scfg = SERVO_CONFIG_180_DEFAULT;
    uint8_t vbuf[8], sbuf[6];
    uint32_t i, z = UINT32_MAX - 20U;

    /* Vision 默认允许固定序号 seq=0 不丢帧 */
    Vision_Init(&v);
    Vision_PackFrame(0, 3, -42, 95, vbuf);
    for(i = 0; i < 8; i++) assert(Vision_Push(&v, z+i, vbuf[i]) == (i == 7));
    assert(v.id == 3 && v.offset == -42 && Vision_Fresh(&v, z+50, 150, 70));
    /* 再发相同序号 seq=0 默认依然接受 */
    for(i = 0; i < 8; i++) assert(Vision_Push(&v, z+60+i, vbuf[i]) == (i == 7));
    /* 开启严格序号去重后则拒绝重复帧 */
    Vision_SetStrictSeq(&v, 1);
    for(i = 0; i < 8; i++) assert(!Vision_Push(&v, z+80+i, vbuf[i]));

    /* SerialLink 双向命令帧打包、断包重同步、负数参数解析 */
    SerialLink_Init(&link);
    SerialLink_Pack(0x12, -320, sbuf);
    assert(!SerialLink_Push(&link, z, 0xAA));
    assert(!SerialLink_Push(&link, z+1, 0x99)); /* 噪声字节后自动重同步 */
    for(i = 0; i < 6; i++) assert(SerialLink_Push(&link, z+10+i, sbuf[i]) == (i == 5));
    assert(link.cmd == 0x12 && link.arg == -320 && SerialLink_Fresh(&link, z+50, 100));

    /* Servo 角度映射、安全软限位与平滑限速 */
    Servo_Init(&sv, &scfg, 90.0f);
    assert(sv.pulse_us == 1500U);
    Servo_SetTarget(&sv, 200.0f); /* 超过 max_deg=170 自动限位 */
    assert(sv.target_deg == 170.0f);
    assert(Servo_Update(&sv, 100UL) > 1500U && sv.current_deg < 170.0f); /* 平滑移动，不瞬移 */
    for(i = 0; i < 10; i++) Servo_Update(&sv, 100UL);
    assert(fabsf(sv.current_deg - 170.0f) < 0.01f);
    /* WitImu 维特串口陀螺仪：角速度帧、欧拉角帧、跨 ±180° 连续展开、校验失败滑窗重同步与新鲜度 */
    {
        WitImu imu;
        uint8_t wbuf[WIT_IMU_FRAME_LEN];
        WitImu_Init(&imu);
        WitImu_PackGyro(0.0f, 0.0f, -125.0f, wbuf);
        assert(WitImu_Push(&imu, z, 0x55) == WIT_EVT_NONE);
        assert(WitImu_Push(&imu, z+1, 0x99) == WIT_EVT_NONE); /* 非法类型自动跳过 */
        for(i = 0; i < WIT_IMU_FRAME_LEN; i++)
            assert(WitImu_Push(&imu, z+10+i, wbuf[i]) == (i == 10 ? WIT_EVT_GYRO : WIT_EVT_NONE));
        assert(fabsf(imu.gz_dps + 125.0f) < 0.2f && imu.has_gyro);

        WitImu_PackAngle(1.5f, -3.0f, 175.0f, wbuf);
        for(i = 0; i < WIT_IMU_FRAME_LEN; i++)
            assert(WitImu_Push(&imu, z+30+i, wbuf[i]) == (i == 10 ? WIT_EVT_ANGLE : WIT_EVT_NONE));
        assert(fabsf(imu.yaw_deg - 175.0f) < 0.1f && fabsf(imu.total_yaw_deg) < 0.01f);
        /* 跨 +180° -> -175° 应展开为连续 +10° 而不是 -350° */
        WitImu_PackAngle(1.5f, -3.0f, -175.0f, wbuf);
        for(i = 0; i < WIT_IMU_FRAME_LEN; i++)
            assert(WitImu_Push(&imu, z+50+i, wbuf[i]) == (i == 10 ? WIT_EVT_ANGLE : WIT_EVT_NONE));
        assert(fabsf(imu.total_yaw_deg - 10.0f) < 0.2f && WitImu_Fresh(&imu, z+100, 150));
        assert(!WitImu_Fresh(&imu, z+220, 150));
        WitImu_ResetYaw(&imu);
        assert(imu.total_yaw_deg == 0.0f);
    }

    /* CmdTune 串口在线调参：大小写/空格容错、安全范围防呆拒绝、远程 GO/STOP/查询 */
    {
        float kp = 0.70f, spd = 50.0f;
        const TuneParam params[] = {
            {"KP", &kp, 0.0f, 5.0f},
            {"SPD", &spd, 0.0f, 100.0f}
        };
        CmdTune ct;
        const char *s;
        CmdTuneEvent ev = CMD_TUNE_NONE;
        CmdTune_Init(&ct, params, 2U);

        for(s = " kp = 1.25 \r\n"; *s; s++)
        {
            CmdTuneEvent r = CmdTune_Push(&ct, (uint8_t)*s);
            if(r != CMD_TUNE_NONE) ev = r;
        }
        assert(ev == CMD_TUNE_PARAM && fabsf(kp - 1.25f) < 0.001f);

        /* 漏敲小数点导致超范围（KP=85 > 5.0）：必须拒绝并保持原值 1.25 不变 */
        ev = CMD_TUNE_NONE;
        for(s = "KP=85\n"; *s; s++) ev = CmdTune_Push(&ct, (uint8_t)*s);
        assert(ev == CMD_TUNE_INVALID && fabsf(kp - 1.25f) < 0.001f);

        ev = CMD_TUNE_NONE;
        for(s = "stop\n"; *s; s++) ev = CmdTune_Push(&ct, (uint8_t)*s);
        assert(ev == CMD_TUNE_STOP);

        ev = CMD_TUNE_NONE;
        for(s = "GO\n"; *s; s++) ev = CmdTune_Push(&ct, (uint8_t)*s);
        assert(ev == CMD_TUNE_GO);

        ev = CMD_TUNE_NONE;
        for(s = "?\n"; *s; s++) ev = CmdTune_Push(&ct, (uint8_t)*s);
        assert(ev == CMD_TUNE_QUERY);
    }

    puts("PASS: vision, serial link, WitImu unwrap, CmdTune online tuning and smooth clamped servo");
}

static void TestSafetyBenchAndCombos(void)
{
    /* 1. SafetyArbiter 外设门禁、故障注入、中途断线与确认后保持停车 */
    {
        SafetyArbiter sa;
        SafetyHealth h = {0, 0, 0, 0, 0};
        RangeGate rg;
        const RangeConfig rc = RANGE_CONFIG_AVOID_DEFAULT;
        int8_t l = 50, r = 50;

        Safety_Init(&sa);
        RangeGate_Init(&rg, &rc);

        /* 基础纯循迹（required = 0）：未接任何扩展传感器也能正常发车输出 */
        assert(Safety_RequestStart(&sa, SAFETY_DEV_NONE, &h));
        assert(Safety_Arbitrate(&sa, &h, 0, 100, &l, &r) == SAFETY_OK && l == 50 && r == 50);
        Safety_StopNormal(&sa);

        /* 必需测距任务，但超声波缺失 -> 拒绝发车并报 MISSING_RANGE */
        assert(!Safety_RequestStart(&sa, SAFETY_DEV_RANGE, &h));
        assert(sa.reason == SAFETY_STOP_RANGE_MISSING && !sa.running);

        /* 必需陀螺仪任务，但陀螺仪仍在校准未就绪 -> 拒绝发车并报 GYRO_UNREADY */
        assert(!Safety_RequestStart(&sa, SAFETY_DEV_GYRO, &h));
        assert(sa.reason == SAFETY_STOP_GYRO_UNREADY && !sa.running);

        /* 陀螺仪+测距均就绪新鲜 -> 允许发车 */
        RangeGate_SampleOpenAir(&rg, 100);
        RangeGate_SampleOpenAir(&rg, 160);
        h.ready_mask = SAFETY_DEV_GYRO | SAFETY_DEV_RANGE;
        h.fresh_mask = SAFETY_DEV_GYRO | SAFETY_DEV_RANGE;
        assert(Safety_RequestStart(&sa, (uint8_t)(SAFETY_DEV_GYRO | SAFETY_DEV_RANGE), &h));
        l = 55; r = 55;
        assert(Safety_Arbitrate(&sa, &h, &rg, 170, &l, &r) == SAFETY_OK && l == 55 && r == 55);

        /* 运行中途传感器断开（测距数据过期 fresh 变 0）-> 立即输出 (0,0) 并锁存故障 */
        h.fresh_mask = SAFETY_DEV_GYRO;
        l = 55; r = 55;
        assert(Safety_Arbitrate(&sa, &h, &rg, 180, &l, &r) == SAFETY_STOP_RANGE_LOST);
        assert(l == 0 && r == 0 && sa.latched_fault && !sa.running);

        /* 即使传感器后来恢复，未人工确认前仍禁止重启且输出保持 0 */
        h.fresh_mask = SAFETY_DEV_GYRO | SAFETY_DEV_RANGE;
        assert(!Safety_RequestStart(&sa, SAFETY_DEV_RANGE, &h));
        l = 55; r = 55;
        assert(Safety_Arbitrate(&sa, &h, &rg, 190, &l, &r) != SAFETY_OK && l == 0 && r == 0);

        /* 人工确认故障后：latched_fault 清零，但严格保持待机停车 (0,0)，不自动发车！ */
        Safety_Acknowledge(&sa);
        assert(!sa.latched_fault && !sa.running && sa.reason == SAFETY_STOP_IDLE);
        l = 55; r = 55;
        assert(Safety_Arbitrate(&sa, &h, &rg, 200, &l, &r) == SAFETY_STOP_IDLE && l == 0 && r == 0);

        /* 再次显式请求启动才恢复正常行驶，随后双键急停立即打断 */
        assert(Safety_RequestStart(&sa, SAFETY_DEV_RANGE, &h));
        h.emergency_stop = 1U;
        l = 55; r = 55;
        assert(Safety_Arbitrate(&sa, &h, &rg, 210, &l, &r) == SAFETY_STOP_EMERGENCY && l == 0 && r == 0);
    }

    /* 2. BenchDiag 架空验车：默认关闭、传感器步零输出、四轮逐个点动与超时停转、急停退出 */
    {
        BenchDiag bd;
        int8_t m[4];
        BenchDiag_Init(&bd, 30U, 500UL);
        assert(BenchDiag_Update(&bd, 0, KEY_NONE, m) == BENCH_OFF && !m[0] && !m[1] && !m[2] && !m[3]);
        BenchDiag_Enter(&bd, 100);
        assert(BenchDiag_Update(&bd, 110, KEY_NONE, m) == BENCH_SENSORS && !m[0] && !m[1] && !m[2] && !m[3]);
        assert(BenchDiag_Update(&bd, 120, KEY_UP_SHORT, m) == BENCH_MOTOR_A && m[0] == 30 && !m[1] && !m[2] && !m[3]);
        assert(BenchDiag_Update(&bd, 630, KEY_NONE, m) == BENCH_MOTOR_A && !m[0]); /* 超过 500ms 自动停转 */
        assert(BenchDiag_Update(&bd, 640, KEY_UP_SHORT, m) == BENCH_MOTOR_B && m[1] == 30 && !m[0]);
        assert(BenchDiag_Update(&bd, 650, KEY_BOTH_SHORT, m) == BENCH_OFF && !m[1]);
    }

    /* 3. RouteRunner 组合 ①：同一路口不重复计数、转向捕线、到站停等、漏标记超时、急停打断 */
    {
        static const Step route[] = {
            { ROUTE_ACT_PASS_MARKS, 2, 4000UL, 1U },
            { ROUTE_ACT_TURN,      +1, 1500UL, 1U },
            { ROUTE_ACT_HOLD_WAIT,  0,  200UL, 0U }
        };
        RouteRunner rr;
        int8_t l, r;
        uint8_t beep;
        uint32_t t = 0;
        int k;

        RouteRunner_Start(&rr, route, 3U, 55U, 0);
        /* 先在窄线上武装（离开起点） */
        for(k = 0; k < 10; k++, t += 10) RouteRunner_Tick(&rr, t, 0x08, 0, &l, &r, &beep);
        assert(rr.marker.armed && l > 0 && r > 0);
        /* 第 1 个宽十字路口连续压线 15 帧（150ms）：绝不能重复计成 2 次！ */
        for(k = 0; k < 15; k++, t += 10) RouteRunner_Tick(&rr, t, 0x3E, 0, &l, &r, &beep);
        assert(rr.marker.count == 1U && rr.steps.index == 0U);
        /* 离开第 1 个路口回到窄线 350ms 解锁，再进第 2 个路口完成第 0 步 */
        for(k = 0; k < 35; k++, t += 10) RouteRunner_Tick(&rr, t, 0x08, 0, &l, &r, &beep);
        for(k = 0; k < 4;  k++, t += 10) RouteRunner_Tick(&rr, t, 0x3E, 0, &l, &r, &beep);
        assert(rr.steps.index == 1U); /* 已切入第 1 步（左转 90°） */
        /* 执行四轮差速左转：前移 80ms -> 离线旋转 200ms -> 捕中心线稳定 -> 进入第 2 步停等 */
        for(k = 0; k < 9;  k++, t += 10) RouteRunner_Tick(&rr, t, 0x3E, 0, &l, &r, &beep);
        for(k = 0; k < 20; k++, t += 10) RouteRunner_Tick(&rr, t, 0x00, 0, &l, &r, &beep);
        assert(l < 0 && r > 0); /* 四轮正反转差速旋转中 */
        for(k = 0; k < 5;  k++, t += 10) RouteRunner_Tick(&rr, t, 0x08, 0, &l, &r, &beep);
        assert(rr.steps.index == 2U); /* 已切入第 2 步（到站停等 200ms） */
        for(k = 0; k < 22; k++, t += 10)
        {
            StepsState st = RouteRunner_Tick(&rr, t, 0x08, 0, &l, &r, &beep);
            assert(l == 0 && r == 0);
            if(st == STEPS_DONE) break;
        }
        assert(rr.steps.state == STEPS_DONE);

        /* 漏标记超时验证：一直在窄线上不出现路口，到 4000ms 必须准时 STEPS_TIMEOUT 停车 */
        RouteRunner_Start(&rr, route, 3U, 55U, 0);
        for(t = 0; t <= 4050; t += 10) RouteRunner_Tick(&rr, t, 0x08, 0, &l, &r, &beep);
        assert(rr.steps.state == STEPS_TIMEOUT && l == 0 && r == 0);

        /* 任意步骤中途急停打断验证 */
        RouteRunner_Start(&rr, route, 3U, 55U, 0);
        for(t = 0; t < 100; t += 10) RouteRunner_Tick(&rr, t, 0x08, 0, &l, &r, &beep);
        assert(l > 0 && r > 0);
        assert(RouteRunner_Tick(&rr, 100, 0x08, 1U, &l, &r, &beep) == STEPS_ABORTED);
        assert(l == 0 && r == 0);
    }

    /* 4. BlindTravelRunner 组合 ②：编码器+陀螺仪定距减速停车 & 无编码器定时锁航向只报时间 */
    {
        BlindTravelRunner bt;
        BlindTravelParams p = BLIND_TRAVEL_PARAMS_DEFAULT;
        int8_t l, r;
        int32_t cnt = 0;
        uint32_t t;

        /* 满配定距 600mm：起步即有前馈、偏右(-4°)自动左修(r > l)、到 600mm 准确停稳归零 */
        p.mode = BLIND_MODE_ODOM_AND_GYRO;
        p.ppm = 1000UL;
        p.target_mm = 600UL;
        p.slow_mm = 200UL;
        BlindTravel_Start(&bt, &p, 0, 0, 0, 0.0f);
        assert(BlindTravel_Tick(&bt, 10, 5, 5, -4.0f, 0.0f, 1U, 0U, &l, &r) == BLIND_RUN);
        assert(l > 0 && r > l); /* 首帧前馈且向右偏时右轮更快向左纠偏 */
        for(t = 20; t <= 2000; t += 10)
        {
            cnt += 5; /* 每 10ms 走 5mm = 500 mm/s */
            if(BlindTravel_Tick(&bt, t, cnt, cnt, 0.0f, 0.0f, 1U, 0U, &l, &r) == BLIND_DONE_TARGET) break;
        }
        assert(bt.state == BLIND_DONE_TARGET && bt.reported_mm >= 600UL && l == 0 && r == 0);

        /* 无编码器定时直行 500ms：只报告真实时间 elapsed_ms，reported_mm 严格保持 0 */
        p.mode = BLIND_MODE_TIME_AND_GYRO;
        p.duration_ms = 500UL;
        p.heading_kp = 1.2f;
        p.heading_kd = 0.08f;
        BlindTravel_Start(&bt, &p, 0, 0, 0, 0.0f);
        for(t = 10; t < 500; t += 10)
        {
            assert(BlindTravel_Tick(&bt, t, 0, 0, 0.0f, 0.0f, 1U, 0U, &l, &r) == BLIND_RUN);
            assert(bt.reported_mm == 0UL && l > 0 && r > 0);
        }
        assert(BlindTravel_Tick(&bt, 500, 0, 0, 0.0f, 0.0f, 1U, 0U, &l, &r) == BLIND_DONE_TARGET);
        assert(bt.elapsed_ms == 500UL && bt.reported_mm == 0UL && l == 0 && r == 0);
    }

    puts("PASS: SafetyArbiter fault injection, BenchDiag single-wheel jog, RouteRunner and BlindTravel combos");
}

int main(void)
{
    TestIndependentTracking();
    TestEventsAndMenu();
    TestActionsAndTurns();
    TestWheelsAndSpeedTrack();
    TestGyroCruiseHeadingRange();
    TestCommsAndServo();
    TestSafetyBenchAndCombos();
    return 0;
}
