static void RuntimeTestInit(uint32_t tick)
{
    fake_tick = tick;
    mock_reset_flags = RCC_FLAG_PORRST;
    mock_watchdog_feeds = mock_watchdog_busy = 0;
    Motor_Init();
    RawPattern(0x08); GraySensor_Init();
    app_current_mode = MODE_LEFT_RIGHT; track_base_speed = 60;
    StopCar();
    app_last_control = app_last_display = tick;
    Runtime_Init(tick);
}
static void AppFrames(unsigned count)
{
    unsigned i;
    for(i = 0; i < count; i++)
    { fake_tick += 10; App_ControlStep(fake_tick); }
}
static void TestRuntime(void)
{
    unsigned int feeds, updates;
    TraceSample sample;
    RuntimeTestInit(1000);
    assert(Runtime_GetResetReason() == RUNTIME_RESET_POWER);
    assert(mock_watchdog_enabled && mock_watchdog_reload == 312 && mock_watchdog_prescaler == 32);
    feeds = mock_watchdog_feeds;
    Runtime_Tick(fake_tick + 20);
    assert(mock_watchdog_feeds == feeds); /* ISR must never feed the watchdog. */
    HandleKey(KEY_DOWN_LONG);
    AppFrames(30);
    assert(track_enabled && left_speed == 60 && right_speed == 60);
    assert(runtime_diagnostics.completed_cycles == 30);
    assert(mock_watchdog_feeds == feeds + 30);
    fake_tick += 51;
    Runtime_Tick(fake_tick);
    assert(Runtime_GetFault() == RUNTIME_FAULT_DEADLINE);
    assert((GPIOA->ODR & (GPIO_Pin_6 | GPIO_Pin_7)) == 0);
    assert(!TIM1->enabled && !TIM2->enabled && !TIM1->moe);
    /* Even a preempted foreground motor write cannot raise STBY. */
    Motor_SetAllSpeed(70);
    assert((GPIOA->ODR & (GPIO_Pin_6 | GPIO_Pin_7)) == 0);
    App_ControlStep(fake_tick);
    assert(!track_enabled && manual_speed == 0 && left_speed == 0 && right_speed == 0);
    assert(trace_buffer.frozen && Trace_Read(trace_buffer.count - 1U, &sample));
    assert(sample.runtime_fault == RUNTIME_FAULT_DEADLINE && sample.left_pwm == 0);
    HandleKey(KEY_UP_SHORT);
    assert(manual_speed == 0 && Runtime_GetFault() == RUNTIME_FAULT_DEADLINE);
    AppFrames(5);
    assert(Runtime_GetFault() == RUNTIME_FAULT_DEADLINE);
    updates = TIM1->updates + TIM2->updates;
    HandleKey(KEY_DOWN_LONG);
    assert(track_enabled && Runtime_GetFault() == RUNTIME_FAULT_NONE);
    assert(TIM1->updates + TIM2->updates == updates + 2);
    assert(TIM1->ccr[0] == 0 && TIM2->ccr[2] == 0 && mock_primask == 0);
    AppFrames(30);
    assert(left_speed == 60 && right_speed == 60);
    /* No catch-up burst: a delayed but valid loop samples only once. */
    feeds = runtime_diagnostics.completed_cycles;
    fake_tick += 25; App_ControlStep(fake_tick);
    assert(runtime_diagnostics.completed_cycles == feeds + 1);
    App_ControlStep(fake_tick);
    assert(runtime_diagnostics.completed_cycles == feeds + 1);
    assert(runtime_diagnostics.maximum_interval_ms >= 51);

    RuntimeTestInit(UINT32_MAX - 15U);
    HandleKey(KEY_DOWN_LONG);
    AppFrames(30);
    assert(Runtime_GetFault() == RUNTIME_FAULT_NONE && left_speed == 60);
    mock_reset_flags = RCC_FLAG_IWDGRST | RCC_FLAG_PINRST;
    Runtime_Init(fake_tick);
    assert(Runtime_GetResetReason() == RUNTIME_RESET_IWDG);
    assert(Runtime_GetFault() == RUNTIME_FAULT_WATCHDOG_RESET);
    App_ControlStep(fake_tick);
    HandleKey(KEY_UP_SHORT);
    assert(!track_enabled && manual_speed == 0);
    HandleKey(KEY_DOWN_LONG);
    assert(Runtime_GetFault() == RUNTIME_FAULT_NONE && track_enabled);
    mock_watchdog_busy = 1;
    Runtime_Init(fake_tick);
    assert(Runtime_GetFault() == RUNTIME_FAULT_WATCHDOG_INIT);
    assert(!Runtime_AcknowledgeFault(fake_tick));
    feeds = mock_watchdog_feeds;
    Runtime_ControlComplete(fake_tick + 10);
    assert(mock_watchdog_feeds == feeds);
    mock_watchdog_busy = 0;
    RuntimeTestInit(0);
    puts("PASS: real scheduler, deadline shutdown, latched restart, watchdog feeds/reset/init failure, preload update and rollover");
}
