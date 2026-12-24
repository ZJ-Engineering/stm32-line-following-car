/* Compile real firmware sources against GPIO/timer mocks, not an algorithm copy. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "stm32f10x.h"
#include "Delay.h"
#include "OLED.h"
GPIO_TypeDef test_ports[3];
TIM_TypeDef test_timers[2];
static uint32_t fake_tick;
uint32_t Delay_GetTick(void) { return fake_tick; }
void Delay_Init(void) {}
void Delay_us(uint32_t us) { (void)us; }
void Delay_ms(uint32_t ms) { fake_tick += ms; }
void OLED_Init(void) {}
void OLED_Clear(void) {}
void OLED_ShowChar(uint8_t l, uint8_t c, char v) { assert(l >= 1 && l <= 4 && c >= 1 && c <= 16); (void)v; }
void OLED_ShowString(uint8_t l, uint8_t c, const char *s) { (void)l; (void)c; (void)s; }
void OLED_ShowNum(uint8_t l, uint8_t c, uint32_t n, uint8_t len) { (void)l; (void)c; (void)n; (void)len; }
void OLED_ShowSignedNum(uint8_t l, uint8_t c, int32_t n, uint8_t len) { (void)l; (void)c; (void)n; (void)len; }
#include "../System/PID.c"
#include "../Modules/Line7.c"
#include "../Modules/Tracker.c"
#include "../Modules/Buttons.c"
#include "../Modules/BenchDiag.c"
#include "../Modules/CmdTune.c"
#include "../hardware/GraySensor.c"
#include "../hardware/key.c"
#include "../hardware/PWM.c"
#include "../hardware/motor.c"
#include "../System/Runtime.c"
#include "../System/Trace.c"
#include "../Ports/F103/BatteryAdc.c"

#if XC_ENABLE_SERIAL_CONSOLE
#include "SerialIO.h"
static uint8_t  mock_rx_buf[256];
static uint16_t mock_rx_head, mock_rx_tail;
static char     mock_tx_buf[16384];
static uint16_t mock_tx_len;
static uint8_t  mock_serial_tx_stall;

static void MockSerial_Reset(void)
{
    mock_rx_head = mock_rx_tail = 0U;
    mock_tx_len = 0U;
    mock_tx_buf[0] = '\0';
    mock_serial_tx_stall = 0U;
}

static void MockSerial_Feed(const char *text)
{
    while(text && *text)
    {
        uint16_t next = (uint16_t)((mock_rx_head + 1U) & 255U);
        if(next == mock_rx_tail) break;
        mock_rx_buf[mock_rx_head] = (uint8_t)*text++;
        mock_rx_head = next;
    }
}

void SerialIO_Init(void) { MockSerial_Reset(); }
uint8_t SerialIO_Pop(uint8_t *byte, uint32_t *tick)
{
    if(mock_rx_tail == mock_rx_head || !byte || !tick) return 0U;
    *byte = mock_rx_buf[mock_rx_tail];
    *tick = fake_tick;
    mock_rx_tail = (uint16_t)((mock_rx_tail + 1U) & 255U);
    return 1U;
}
uint8_t SerialIO_TrySendByte(uint8_t byte)
{
    if(mock_serial_tx_stall) return 0U;
    if(mock_tx_len + 1U < (uint16_t)sizeof(mock_tx_buf))
    {
        mock_tx_buf[mock_tx_len++] = (char)byte;
        mock_tx_buf[mock_tx_len] = '\0';
    }
    return 1U;
}
uint8_t SerialIO_SendBytes(const uint8_t *data, uint16_t len)
{
    uint16_t i;
    if(!data || !len) return 0U;
    for(i = 0U; i < len; i++) if(!SerialIO_TrySendByte(data[i])) return 0U;
    return 1U;
}
uint8_t SerialIO_SendText(const char *text)
{
    if(!text) return 0U;
    return SerialIO_SendBytes((const uint8_t *)text, (uint16_t)strlen(text));
}
uint32_t SerialIO_Errors(void) { return 0UL; }
#endif

#define current_mode app_current_mode
#define main firmware_main
#include "../user/main.c"
#undef main
#undef current_mode

static void RawPattern(uint8_t pattern)
{
    GPIO_TypeDef *ports[] = {
        GRAY_SENSOR_1_PORT, GRAY_SENSOR_2_PORT, GRAY_SENSOR_3_PORT,
        GRAY_SENSOR_4_PORT, GRAY_SENSOR_5_PORT, GRAY_SENSOR_6_PORT,
        GRAY_SENSOR_7_PORT
    };
    const uint16_t pins[] = {
        GRAY_SENSOR_1_PIN, GRAY_SENSOR_2_PIN, GRAY_SENSOR_3_PIN,
        GRAY_SENSOR_4_PIN, GRAY_SENSOR_5_PIN, GRAY_SENSOR_6_PIN,
        GRAY_SENSOR_7_PIN
    };
    int i;
    for(i = 0; i < 7; i++)
    {
        if(pattern & (1 << i)) ports[i]->IDR |= pins[i];
        else ports[i]->IDR &= (uint16_t)~pins[i];
    }
}

static void Pattern(uint8_t pattern)
{
    int i;
    RawPattern(pattern);
    for(i = 0; i < GRAY_FILTER_SAMPLES; i++) GraySensor_UpdateAll();
    assert(GraySensor_GetPattern() == pattern);
}

static uint8_t Mirror(uint8_t pattern)
{
    uint8_t result = 0;
    int i;
    for(i = 0; i < 7; i++) if(pattern & (1 << i)) result |= (uint8_t)(1 << (6 - i));
    return result;
}

static void Run(uint8_t pattern, int steps, int8_t *l, int8_t *r)
{
    int i;
    Pattern(pattern);
    for(i = 0; i < steps; i++)
    {
        fake_tick += TRACK_CONTROL_PERIOD_MS;
        GraySensor_CalculateTrackingSpeeds(60, l, r);
        assert(*l >= 0 && *l <= 100 && *r >= 0 && *r <= 100);
    }
}

static void TestTracking(void)
{
    int pattern, speed;
    int8_t l, r, ml, mr, error;
    RawPattern(0x08);
    GraySensor_Init();
    assert(GraySensor_GetPattern() == 0x08); /* Correct from the very first sample. */
    RawPattern(0);
    GraySensor_UpdateAll();
    assert(GraySensor_GetPattern() == 0x08); /* Reject one noisy frame. */
    Pattern(0x08);
    for(pattern = 0; pattern < 128; pattern++)
    {
        Pattern((uint8_t)pattern);
        error = GraySensor_CalculateError();
        Pattern(Mirror((uint8_t)pattern));
        assert(GraySensor_CalculateError() == -error);
        GraySensor_ResetTracking();
        Run((uint8_t)pattern, 20, &l, &r);
        GraySensor_ResetTracking();
        Run(Mirror((uint8_t)pattern), 20, &ml, &mr);
        assert(l == mr && r == ml);
    }
    GraySensor_ResetTracking();
    Run(0x08, 20, &l, &r);
    assert(l == 60 && r == 60);
    Run(0x10, 20, &l, &r);
    assert(l < r && l > 0); /* Small left correction. */
    Run(0x40, 20, &l, &r);
    assert(l == 0 && r == 60); /* Tight left correction retains a stopped inner wheel. */
    Pattern(0x70);
    assert(GraySensor_GetTrackingStatus() == TRACKING_LEFT_90);
    Pattern(0x07);
    assert(GraySensor_GetTrackingStatus() == TRACKING_RIGHT_90);
    Pattern(0x3E);
    assert(GraySensor_IsCrossRoad());
    Pattern(0x7F);
    assert(GraySensor_IsCrossRoad() == !TRACK_ALL_BLACK_IS_STOP);

    GraySensor_ResetTracking();
    Run(0x10, 20, &l, &r);
    Run(0, 1, &l, &r);
    assert(l > 0 && r > l && !GraySensor_TrackingStopped()); /* Bridge a short gap. */
    fake_tick += TRACK_GAP_BRIDGE_MS;
    GraySensor_CalculateTrackingSpeeds(60, &l, &r);
    assert(l == 0 && r > 0); /* Search only after the bridge interval. */
    fake_tick += TRACK_LOST_TIMEOUT_MS;
    GraySensor_CalculateTrackingSpeeds(60, &l, &r);
    assert(l == 0 && r == 0 && GraySensor_TrackingStopped());
    Run(0x08, 20, &l, &r);
    assert(l == 0 && r == 0); /* Reacquisition cannot restart a latched stop. */
    GraySensor_ResetTracking();
    Run(0x08, 20, &l, &r);
    Run(0x7F, 1, &l, &r);
#if TRACK_ALL_BLACK_IS_STOP
    assert(l == 0 && r == 0 && !GraySensor_TrackingStopped());
    Run(0x7F, 3, &l, &r);
    assert(GraySensor_TrackingStopped());
    Run(0x08, 20, &l, &r);
    assert(l == 0 && r == 0);
#else
    assert(l > 0 && l == r && !GraySensor_TrackingStopped());
    Run(0x7F, 3, &l, &r);
    assert(!GraySensor_TrackingStopped());
    Run(0x08, 20, &l, &r);
    assert(l == 60 && r == 60);
#endif

    GraySensor_ResetTracking();
    fake_tick = UINT32_MAX - 100;
    Run(0x01, 20, &l, &r);
    Run(0, 1, &l, &r);
    fake_tick += 900;
    GraySensor_CalculateTrackingSpeeds(60, &l, &r);
    assert(GraySensor_TrackingStopped()); /* Millisecond rollover. */
    for(speed = 0; speed <= 255; speed++)
    {
        GraySensor_ResetTracking();
        Pattern(0x10);
        GraySensor_CalculateTrackingSpeeds((uint8_t)speed, &l, &r);
        assert(l >= 0 && l <= 100 && r >= 0 && r <= 100);
    }
    puts("PASS: all 128 patterns, symmetry, filtering, turn strength, bounded speed, lost/stop latches, clock rollover");
}

static float AbsFloat(float value) { return value < 0.0f ? -value : value; }

static void TestPID(void)
{
    PID_Controller pid, other;
    PID_Config config = {0.7f, 0.0f, 0.0f, 10.0f, 50.0f, 0, 10, 50};
    int i;
    float output, integral, previous;
    PID_Init(&pid, &config);
    assert(AbsFloat(PID_Compute(&pid, 20.0f, 10, 100.0f) - 14.0f) < 0.001f);

    config.kp = 0.0f; config.ki = 1.0f;
    PID_Init(&pid, &config);
    for(i = 0; i < 100; i++) output = PID_Compute(&pid, 20.0f, 10, 100.0f);
    assert(AbsFloat(output - 10.0f) < 0.001f && pid.i_term <= 10.0f);
    for(i = 0; i < 25; i++) PID_Compute(&pid, -20.0f, 10, 100.0f);
    assert(AbsFloat(pid.i_term - 5.0f) < 0.001f); /* Reverse error unwinds I. */
    PID_Compute(&pid, -1.0f, 10, 3.0f);
    assert(pid.i_term < 3.0f && pid.i_term > 2.9f);
    PID_Compute(&pid, 60.0f, 10, 100.0f);
    assert(pid.i_term == 0.0f); /* Integration separation. */

    config.kp = 1.0f;
    PID_Init(&pid, &config);
    for(i = 0; i < 1000; i++) assert(PID_Compute(&pid, 40.0f, 10, 10.0f) == 10.0f);
    assert(pid.i_term == 0.0f); /* P saturation must not wind up the integral. */

    config.kp = 0.0f; config.integral_limit = 100.0f;
    PID_Init(&pid, &config); PID_Init(&other, &config);
    for(i = 0; i < 100; i++) PID_Compute(&pid, 10.0f, 10, 100.0f);
    for(i = 0; i < 50; i++) PID_Compute(&other, 10.0f, 20, 100.0f);
    assert(AbsFloat(pid.i_term - 10.0f) < 0.001f);
    assert(AbsFloat(pid.i_term - other.i_term) < 0.001f); /* dt in seconds. */
    integral = pid.i_term;
    previous = pid.previous_error;
    PID_Compute(&pid, -40.0f, 0, 100.0f);
    assert(pid.i_term == integral && pid.previous_error == previous);
    PID_Compute(&pid, 30.0f, 1000, 100.0f);
    assert(AbsFloat(pid.i_term - 0.3f) < 0.001f && pid.d_term == 0.0f);

    config.ki = 0.0f; config.kd = 0.002f; config.derivative_filter_ms = 20;
    PID_Init(&pid, &config);
    PID_Compute(&pid, 0.0f, 10, 100.0f);
    output = PID_Compute(&pid, 30.0f, 10, 100.0f);
    assert(AbsFloat(output - 2.0f) < 0.001f); /* Raw D=6, filtered D=2. */
    assert(PID_Compute(&pid, 30.0f, 10, 100.0f) < output);
    PID_Reset(&pid);
    PID_Compute(&pid, 30.0f, 10, 100.0f);
    assert(pid.d_term == 0.0f);
    assert(PID_Compute(&pid, 30.0f, 10, 0.0f) == 0.0f && pid.i_term == 0.0f);
    puts("PASS: PID P/I/D terms, dt scaling, integral limits, anti-windup, D filter, zero dt and long-gap reset");
}

static void TestPIDNonFinite(void)
{
    PID_Controller pid;
    PID_Config config = {0.7f, 0.0f, 0.0f, 10.0f, 50.0f, 0, 10, 50};
    PID_Config bad;
    const float inf = INFINITY, nan = NAN;
    PID_Init(&pid, &config);
    PID_Compute(&pid, 20.0f, 10, 100.0f);
    assert(PID_Compute(&pid, nan, 10, 100.0f) == 0.0f && pid.output == 0.0f && pid.derivative_ready == 0);
    assert(PID_Compute(&pid, inf, 10, 100.0f) == 0.0f);
    assert(AbsFloat(PID_Compute(&pid, 20.0f, 10, 100.0f) - 14.0f) < 0.001f);
    assert(PID_Compute(&pid, 20.0f, 10, nan) == 0.0f && pid.p_term == 0.0f);
    assert(PID_Compute(&pid, 20.0f, 10, inf) == 0.0f);
    assert(AbsFloat(PID_Compute(&pid, 20.0f, 10, 100.0f) - 14.0f) < 0.001f);
    bad = config; bad.kp = nan; PID_Init(&pid, &bad);
    assert(PID_Compute(&pid, 20.0f, 10, 100.0f) == 0.0f);
    bad = config; bad.kd = 3.0e38f; PID_Init(&pid, &bad);
    PID_Compute(&pid, 0.0f, 10, 100.0f);
    assert(PID_Compute(&pid, 1000.0f, 10, 100.0f) == 0.0f && pid.derivative_ready == 0);
    bad = config; bad.kp = 3.0e38f; PID_Init(&pid, &bad);
    assert(PID_Compute(&pid, 1000.0f, 10, 100.0f) == 0.0f && pid.p_term == 0.0f);
    bad = config; bad.ki = 3.0e38f; PID_Init(&pid, &bad);
    assert(PID_Compute(&pid, 20.0f, 10, 100.0f) == 0.0f && pid.i_term == 0.0f);
    PID_Init(&pid, &config);
    assert(AbsFloat(PID_Compute(&pid, 20.0f, 10, 100.0f) - 14.0f) < 0.001f);
    puts("PASS: PID rejects nonfinite inputs, configuration and term overflow, then recovers");
}

static void TestCourseAndPIDReset(void)
{
    int i;
    int8_t l, r;
    PID_Controller state;
    const uint8_t reset_patterns[] = {0, 0x7F, 0x3E, 0x40, 0x01};
    for(i = 0; i < 5; i++)
    {
        GraySensor_ResetTracking();
        Run(0x10, 100, &l, &r);
        state = GraySensor_GetPIDState();
        assert(state.i_term > 1.0f && state.i_term <= TRACK_PID_I_LIMIT);
        Run(reset_patterns[i], 1, &l, &r);
        state = GraySensor_GetPIDState();
        assert(state.i_term == 0.0f && state.d_term == 0.0f && !state.derivative_ready);
    }
    GraySensor_ResetTracking();
    Run(0x08, 20, &l, &r);
    for(i = 0; i < 20; i++)
    {
        Run(0x38, 3, &l, &r); /* Short connected left fishbone branch. */
        assert(l == r && l > 0);
        Run(0x08, 3, &l, &r);
        Run(0x0E, 3, &l, &r); /* Mirror right branch. */
        assert(l == r && l > 0);
        Run(0x08, 3, &l, &r);
    }
    Run(0x49, 20, &l, &r); /* Centre trunk plus disconnected outer branches. */
    assert(GraySensor_CalculateError() == 0 && l == r);
    Run(0x08, 10, &l, &r);
    Run(0x38, 12, &l, &r); /* A persistent real bend must still turn. */
    assert(l < r);
    Run(0x70, 10, &l, &r);
    assert(l == 0 && r > 0); /* Outer-only 90-degree bend is not branch-filtered. */
    GraySensor_ResetTracking();
    Run(0x08, 20, &l, &r);
    Run(0, 4, &l, &r);
    assert(l == r && l > 0 && !GraySensor_TrackingStopped());
    Run(0x08, 20, &l, &r);
    assert(l == 60 && r == 60);
#if !TRACK_ALL_BLACK_IS_STOP
    Run(0x7F, 10, &l, &r);
    assert(l == r && l > 0 && !GraySensor_TrackingStopped());
    Run(0x08, 20, &l, &r);
    assert(l == 60 && r == 60);
    Run(0x7F, (int)(TRACK_WIDE_TIMEOUT_MS / TRACK_CONTROL_PERIOD_MS + 2), &l, &r);
    assert(l == 0 && r == 0 && GraySensor_GetStopReason() == TRACK_STOP_WIDE_TIMEOUT);
#endif
    GraySensor_ResetTracking();
    Run(0x10, 100, &l, &r);
    StopCar();
    state = GraySensor_GetPIDState();
    assert(state.i_term == 0.0f && state.d_term == 0.0f);
    puts("PASS: integral reset on lost/cross/sharp/stop, fishbone branches, persistent bend, 90-degree turn, short gap, cross pass and wide timeout");
}

static unsigned events[6];
static void Keys(uint8_t up, uint8_t down)
{
    if(up) GPIOB->IDR |= KEY_UP_PIN; else GPIOB->IDR &= (uint16_t)~KEY_UP_PIN;
    if(down) GPIOB->IDR &= (uint16_t)~KEY_DOWN_PIN; else GPIOB->IDR |= KEY_DOWN_PIN;
}
static void PollKeys(unsigned ms)
{
    unsigned i;
    for(i = 0; i < ms; i++) { fake_tick++; events[Key_GetEvent()]++; }
}
static void TestKeys(void)
{
    Keys(0, 0); Key_Init(); memset(events, 0, sizeof(events));
    Keys(1, 0); PollKeys(10); Keys(0, 0); PollKeys(30);
    assert(events[KEY_UP_SHORT] == 0);
    Keys(1, 0); PollKeys(100); Keys(0, 0); PollKeys(30);
    assert(events[KEY_UP_SHORT] == 1 && events[KEY_UP_LONG] == 0);
    Keys(0, 1); PollKeys(1000); Keys(0, 0); PollKeys(30);
    assert(events[KEY_DOWN_LONG] == 1 && events[KEY_DOWN_SHORT] == 0);
    Keys(1, 0); PollKeys(50); Keys(1, 1); PollKeys(1000);
    assert(events[KEY_BOTH_SHORT] == 1 && events[KEY_UP_LONG] == 0);
    Keys(0, 1); PollKeys(40); Keys(0, 0); PollKeys(40);
    assert(events[KEY_UP_SHORT] == 1 && events[KEY_DOWN_SHORT] == 0 && events[KEY_DOWN_LONG] == 1);
    puts("PASS: debounce, real-time long press, combination priority and release suppression");
}

static void TestMotorAndUI(void)
{
    int speed, i;
    Motor_Init();
    for(speed = 0; speed <= 100; speed++)
    {
        Motor_SetAllSpeed((int8_t)speed);
        assert(TIM2->ccr[2] == speed && TIM2->ccr[3] == speed);
        assert(TIM1->ccr[0] == speed && TIM1->ccr[3] == speed);
    }
    Motor_SetSpeed(MOTOR_A, -60);
    assert((GPIOA->ODR & (GPIO_Pin_4 | GPIO_Pin_5)) == GPIO_Pin_5);
    Motor_BrakeAll();
    assert((GPIOB->ODR & (GPIO_Pin_3 | GPIO_Pin_4)) == (GPIO_Pin_3 | GPIO_Pin_4));
    app_current_mode = MODE_LEFT_RIGHT;
    StopCar();
    HandleKey(KEY_DOWN_SHORT);
    assert(manual_speed == 0);
    for(i = 0; i < 30; i++) HandleKey(KEY_UP_SHORT);
    assert(manual_speed == TRACK_MAX_ALLOWED_SPEED);
    HandleKey(KEY_BOTH_SHORT);
    assert(manual_speed == 0 && !track_enabled);
    HandleKey(KEY_DOWN_LONG);
    assert(track_enabled);
    for(i = 0; i < 30; i++) HandleKey(KEY_UP_SHORT);
    assert(track_base_speed == TRACK_MAX_ALLOWED_SPEED);
    for(i = 0; i < 30; i++) HandleKey(KEY_DOWN_SHORT);
    assert(track_base_speed == 30);
    BuildDisplay();
    assert(strlen(display_target[3]) == 16);
    for(i = 0; i < 70; i++) FlushDisplayCharacter();
    HandleKey(KEY_UP_LONG);
    assert(!track_enabled && left_speed == 0 && right_speed == 0);
    puts("PASS: four equal PWM duties, reverse direction, braking, speed limits, mode stop and display bounds");
}

#include "test_tracking_sequences.c"
#include "test_runtime.c"
#include "test_trace.c"
#include "test_v03_integration.c"
#include "replay.c"

int main(int argc, char *argv[])
{
    if(argc == 3) return ReplayCourse(argv[1], argv[2]);
    TestPID();
    TestPIDNonFinite();
    TestTracking();
    TestCourseAndPIDReset();
    TestKeys();
    TestMotorAndUI();
    TestTrackingSequences();
    TestRuntime();
    TestTrace();
    TestV03Integration();
    puts("All firmware host tests passed.");
    return 0;
}

