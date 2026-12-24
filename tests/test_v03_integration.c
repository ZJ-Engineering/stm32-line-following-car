static void TestBatteryAdcMath(void)
{
    BatteryAdcFilter f;
    uint16_t mv;
    assert(BatteryAdc_RawToMillivolts(0U) == 0U);
    assert(BatteryAdc_RawToMillivolts(4095U) == 9900U);
    /* 2S full 8.40 V -> 2.80 V at ADC node -> raw = 2.80 / 3.30 * 4095 ~= 3475 */
    mv = BatteryAdc_RawToMillivolts(3475U);
    assert(mv >= 8395U && mv <= 8405U);
    /* 2S nominal 7.40 V -> 2.467 V at ADC node -> raw ~= 3061 */
    mv = BatteryAdc_RawToMillivolts(3061U);
    assert(mv >= 7395U && mv <= 7405U);
    /* Default undervoltage threshold is disabled (0) so it never assumes a fake cutoff. */
    assert(BatteryAdc_IsUndervoltage(6000U) == 0U);
    assert(BatteryAdc_IsUndervoltage(0U) == 0U);

    BatteryAdcFilter_Init(&f);
    assert(BatteryAdcFilter_Push(&f, 8000U) == 8000U);
    /* Single spike is attenuated by 1/8 IIR filter */
    mv = BatteryAdcFilter_Push(&f, 7200U);
    assert(mv == 7900U);
    assert(BatteryAdc_GetMillivolts() == 0U);
    puts("PASS: BatteryAdc 2S divider math, filtering, disabled default undervoltage and zero-cost stub");
}

static void TestStartupAndButtonBenchSafety(void)
{
    RuntimeTestInit(2000);
    App_InitDebugModules(fake_tick);
    /* Power-up state: STBY strictly LOW, no tracking, no manual drive, bench OFF */
    assert(!Motor_IsStandbyEnabled());
    assert(!track_enabled && manual_speed == 0 && bench_diag.step == BENCH_OFF);
    AppFrames(10);
    assert(!Motor_IsStandbyEnabled() && left_speed == 0 && right_speed == 0);

    /* Explicit button BenchDiag flow: switch mode -> sensor monitor -> K1 enter -> K1 jog A -> timeout -> exit */
    HandleKey(KEY_UP_LONG); /* MODE_FRONT_BACK */
    HandleKey(KEY_DOWN_LONG); /* sensor_monitor = 1 */
    assert(sensor_monitor == 1 && !Motor_IsStandbyEnabled());
    HandleKey(KEY_UP_SHORT); /* enter BENCH_SENSORS (all motors 0, STBY LOW) */
    assert(bench_diag.step == BENCH_SENSORS && !Motor_IsStandbyEnabled());
    HandleKey(KEY_UP_SHORT); /* jog MOTOR_A forward at XC_BENCH_TEST_DUTY */
    assert(bench_diag.step == BENCH_MOTOR_A && bench_diag.motor_on && Motor_IsStandbyEnabled());
    assert(TIM2->ccr[2] == XC_BENCH_TEST_DUTY && TIM1->ccr[0] == 0);
    /* Pulse expiry must stop motor and pull STBY LOW (advance in 10 ms frames to satisfy 50 ms deadline) */
    AppFrames((XC_BENCH_PULSE_MS / 10UL) + 2UL);
    assert(!bench_diag.motor_on && !Motor_IsStandbyEnabled() && TIM2->ccr[2] == 0);
    /* Emergency dual-key exits bench mode cleanly */
    HandleKey(KEY_UP_SHORT); /* jog MOTOR_B */
    assert(bench_diag.step == BENCH_MOTOR_B && Motor_IsStandbyEnabled());
    HandleKey(KEY_BOTH_SHORT);
    assert(bench_diag.step == BENCH_OFF && !Motor_IsStandbyEnabled() && TIM1->ccr[0] == 0);
    puts("PASS: power-up STBY low, no auto-start, button BenchDiag pulse cap and e-stop");
}

#if XC_ENABLE_SERIAL_CONSOLE
static void PumpSerial(unsigned steps, uint32_t dt_ms)
{
    unsigned i;
    for(i = 0; i < steps; i++)
    {
        fake_tick += dt_ms;
        App_SerialStep(fake_tick);
        App_ControlStep(fake_tick);
    }
}

static void TestSerialTuneBenchAndTrace(void)
{
    float kp, ki, kd;
    PID_Controller pid_state;
    int8_t l, r;
    FILE *fp;
    unsigned i;

    RuntimeTestInit(5000);
    App_InitDebugModules(fake_tick);
    assert(!Motor_IsStandbyEnabled());

    /* 1. CmdTune online tuning while stopped + PID state reset */
    GraySensor_ResetTracking();
    Run(0x10, 80, &l, &r);
    pid_state = GraySensor_GetPIDState();
    assert(pid_state.i_term > 0.5f);
    app_last_control = fake_tick;
    Runtime_Init(fake_tick);
    MockSerial_Reset();
    MockSerial_Feed("KP=1.25\nKI=0.20\nKD=0.015\nSPD=40\n");
    PumpSerial(4, 10);
    GraySensor_GetPIDGains(&kp, &ki, &kd);
    assert(AbsFloat(kp - 1.25f) < 0.001f && AbsFloat(ki - 0.20f) < 0.001f && AbsFloat(kd - 0.015f) < 0.001f);
    assert(track_base_speed == 40U);
    pid_state = GraySensor_GetPIDState();
    assert(pid_state.i_term == 0.0f && pid_state.d_term == 0.0f && !pid_state.derivative_ready);

    /* 2. Reject NaN, Inf, out-of-range, malformed and overflowing commands */
    MockSerial_Reset();
    MockSerial_Feed("KP=NaN\nKP=inf\nKI=-inf\nKP=-0.5\nKP=9.9\nKD=2.0\nSPD=10\nSPD=120\nNOPE=1\nKP=1.2x\n");
    MockSerial_Feed("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\n");
    PumpSerial(6, 10);
    GraySensor_GetPIDGains(&kp, &ki, &kd);
    assert(AbsFloat(kp - 1.25f) < 0.001f && AbsFloat(ki - 0.20f) < 0.001f && AbsFloat(kd - 0.015f) < 0.001f);
    assert(track_base_speed == 40U);
    assert(strstr(mock_tx_buf, "ERR INVALID") != 0);

    /* 3. Query & Reset defaults */
    MockSerial_Reset();
    MockSerial_Feed("?\n");
    PumpSerial(2, 10);
    assert(strstr(mock_tx_buf, "KP=1.2500") != 0 && strstr(mock_tx_buf, "SPD=40") != 0);
    MockSerial_Reset();
    MockSerial_Feed("RESET\n");
    PumpSerial(2, 10);
    GraySensor_GetPIDGains(&kp, &ki, &kd);
    assert(AbsFloat(kp - TRACK_PID_KP) < 0.001f && AbsFloat(ki - TRACK_PID_KI) < 0.001f &&
           AbsFloat(kd - TRACK_PID_KD) < 0.001f && track_base_speed == TRACK_DEFAULT_SPEED);

    /* 4. Serial BenchDiag: must enter explicitly, supports L/R forward & reverse, duty cap, comm timeout */
    MockSerial_Reset();
    MockSerial_Feed("BENCH L+\n"); /* Rejected because BENCH is OFF */
    PumpSerial(2, 10);
    assert(strstr(mock_tx_buf, "ERR BENCH OFF") != 0 && !Motor_IsStandbyEnabled());

    MockSerial_Reset();
    MockSerial_Feed("BENCH ON\n");
    PumpSerial(2, 10);
    assert(bench_diag.step == BENCH_SENSORS && !Motor_IsStandbyEnabled());

    /* Over-duty rejected */
    MockSerial_Reset();
    MockSerial_Feed("BENCH L+ 80\n");
    PumpSerial(2, 10);
    assert(strstr(mock_tx_buf, "ERR BENCH DUTY") != 0 && !Motor_IsStandbyEnabled());

    /* Left forward 20% */
    MockSerial_Reset();
    MockSerial_Feed("BENCH L+ 20\n");
    PumpSerial(2, 10);
    assert(Motor_IsStandbyEnabled() && TIM2->ccr[2] == 20 && TIM2->ccr[3] == 20 &&
           TIM1->ccr[0] == 0 && TIM1->ccr[3] == 0);
    /* Right reverse 20% */
    MockSerial_Reset();
    MockSerial_Feed("BENCH R- 20\n");
    PumpSerial(2, 10);
    assert(Motor_IsStandbyEnabled() && TIM1->ccr[0] == 20 && TIM1->ccr[3] == 20 &&
           TIM2->ccr[2] == 0 && TIM2->ccr[3] == 0);
    assert((GPIOB->ODR & (GPIO_Pin_3 | GPIO_Pin_4)) == GPIO_Pin_4); /* Motor B reverse */

    /* Pulse cap stops motor and pulls STBY LOW */
    for(i = 0; i < (XC_BENCH_PULSE_MS / 10UL) + 2UL; i++) PumpSerial(1, 10);
    assert(!bench_diag.motor_on && !Motor_IsStandbyEnabled() && TIM1->ccr[0] == 0);

    /* Shorter comm timeout stops motor even before pulse_ms expires */
    BenchDiag_SetCommTimeout(&bench_diag, 200UL);
    MockSerial_Reset();
    MockSerial_Feed("BENCH A+ 20\n");
    PumpSerial(2, 10);
    assert(bench_diag.motor_on && Motor_IsStandbyEnabled());
    for(i = 0; i < 22U; i++) PumpSerial(1, 10);
    assert(!bench_diag.motor_on && !Motor_IsStandbyEnabled() && TIM2->ccr[2] == 0);
    BenchDiag_SetCommTimeout(&bench_diag, XC_BENCH_COMM_TIMEOUT_MS);

    MockSerial_Feed("BENCH OFF\n");
    PumpSerial(2, 10);
    assert(bench_diag.step == BENCH_OFF && !Motor_IsStandbyEnabled());

    /* 5. Tracking run: tuning & TRACE locked while running, STOP always works, post-stop CSV monotonic */
    RawPattern(0x08);
    MockSerial_Reset();
    MockSerial_Feed("GO\n");
    PumpSerial(20, 10);
    assert(track_enabled && Motor_IsStandbyEnabled() && left_speed == TRACK_DEFAULT_SPEED);

    /* Attempt tuning and TRACE while running -> must be rejected cleanly */
    MockSerial_Reset();
    MockSerial_Feed("KP=2.5\nRESET\nTRACE\n");
    PumpSerial(3, 10);
    GraySensor_GetPIDGains(&kp, &ki, &kd);
    assert(AbsFloat(kp - TRACK_PID_KP) < 0.001f);
    assert(strstr(mock_tx_buf, "ERR LOCKED") != 0 && strstr(mock_tx_buf, "ERR RUNNING") != 0);

    /* Slight deviation then line-lost stop (tests same-ms StopCar Trace dedup!) */
    RawPattern(0x10);
    PumpSerial(8, 10);
    RawPattern(0x00);
    PumpSerial((TRACK_LOST_TIMEOUT_MS / 10UL) + 5UL, 10);
    assert(!track_enabled && !Motor_IsStandbyEnabled() && trace_buffer.frozen);
    assert(trace_buffer.count > 10U);

    /* Verify strictly monotonic timestamps in frozen Trace */
    {
        TraceSample prev_s, cur_s;
        assert(Trace_Read(0U, &prev_s));
        for(i = 1U; i < trace_buffer.count; i++)
        {
            assert(Trace_Read((uint16_t)i, &cur_s));
            assert((uint32_t)(cur_s.tick_ms - prev_s.tick_ms) > 0UL);
            prev_s = cur_s;
        }
    }

    /* 6. Stalled TX during TRACE export aborts cleanly without fault or corrupting frozen Trace */
    MockSerial_Reset();
    mock_serial_tx_stall = 1U;
    MockSerial_Feed("TRACE\n");
    PumpSerial(30, 10); /* 300 ms > 200 ms stall threshold */
    assert(serial_tx_abort_count >= 1UL);
    assert(trace_export_state == TRACE_EXP_IDLE);
    assert(Runtime_GetFault() == RUNTIME_FAULT_NONE);
    assert(!Motor_IsStandbyEnabled() && trace_buffer.frozen);

    /* 7. Full non-blocking CSV export after TX recovers */
    MockSerial_Reset();
    MockSerial_Feed("TRACE\n");
    PumpSerial(200, 10);
    assert(trace_export_state == TRACE_EXP_IDLE && !serial_tx_active);
    assert(Runtime_GetFault() == RUNTIME_FAULT_NONE);
    assert(strncmp(mock_tx_buf,
                   "tick_ms,action,raw_hex,filt_hex,phase,err,l_pwm,r_pwm,stop,fault,rst,l_mms,r_mms,yaw_x10,dist_mm,vbat_mv\r\n",
                   105U) == 0);

    /* Write real firmware-exported Trace CSV for Node diagnostics.test.cjs verification */
    fp = fopen("Build/v03-firmware-trace.csv", "wb");
    assert(fp != 0);
    fwrite(mock_tx_buf, 1U, mock_tx_len, fp);
    fclose(fp);

    /* 8. Remote GO cannot bypass latched watchdog reset fault */
    mock_reset_flags = RCC_FLAG_IWDGRST;
    Runtime_Init(fake_tick);
    assert(Runtime_GetFault() == RUNTIME_FAULT_WATCHDOG_RESET && !Motor_IsStandbyEnabled());
    MockSerial_Reset();
    MockSerial_Feed("GO\nBENCH ON\n");
    PumpSerial(3, 10);
    assert(!track_enabled && bench_diag.step == BENCH_OFF && !Motor_IsStandbyEnabled());
    assert(strstr(mock_tx_buf, "ERR FAULT") != 0);

    puts("PASS: serial CmdTune validation/locking, BenchDiag L/R/reverse/timeout, non-blocking Trace CSV export & stall safety");
}
#endif

static void TestV03Integration(void)
{
    TestBatteryAdcMath();
    TestStartupAndButtonBenchSafety();
#if XC_ENABLE_SERIAL_CONSOLE
    TestSerialTuneBenchAndTrace();
#endif
}
