/* Each row advances time and takes exactly ONE real filtered sensor frame. */
static void SequenceFrame(uint8_t pattern, uint32_t elapsed, int8_t *left, int8_t *right)
{
    fake_tick += elapsed;
    RawPattern(pattern);
    GraySensor_UpdateAll();
    GraySensor_CalculateTrackingSpeeds(60, left, right);
    assert(*left >= 0 && *left <= 100 && *right >= 0 && *right <= 100);
}
static void SequenceRun(uint8_t pattern, unsigned count, int8_t *left, int8_t *right)
{
    unsigned i;
    for(i = 0; i < count; i++) SequenceFrame(pattern, 10, left, right);
}
static void SequenceInit(uint8_t pattern, uint32_t time)
{
    fake_tick = time; RawPattern(pattern); GraySensor_Init();
}
static void TestTrackingSequences(void)
{
    int8_t l, r, ml, mr;
    unsigned i;
    TrackingStats stats;
    SequenceInit(0x7F, 0);
    SequenceRun(0x7F, 110, &l, &r);
    assert(l == 0 && r == 0 && GraySensor_GetStopReason() == TRACK_STOP_START_TIMEOUT);
    SequenceInit(0, 0);
    SequenceRun(0, 110, &l, &r);
    assert(l == 0 && r == 0 && GraySensor_GetStopReason() == TRACK_STOP_START_TIMEOUT);
    SequenceInit(0x08, 0);
    SequenceRun(0x08, 3, &l, &r);
    assert(l == 0 && r == 0);
    SequenceRun(0x08, 27, &l, &r);
    assert(l == 60 && r == 60);
    SequenceFrame(0, 10, &l, &r);
    assert(GraySensor_GetPattern() == 0x08); /* One noisy frame rejected. */
    SequenceRun(0x08, 5, &l, &r);
    SequenceRun(0x22, 10, &l, &r);
    assert(GraySensor_GetTrackingStatus() == TRACKING_AMBIGUOUS);
    assert(l == r && l <= 60 * TRACK_AMBIGUOUS_PERCENT / 100);
    SequenceRun(0x22, 50, &l, &r);
    assert(GraySensor_GetStopReason() == TRACK_STOP_UNCERTAIN && l == 0 && r == 0);
    stats = GraySensor_GetStats();
    SequenceRun(0x08, 20, &l, &r);
    assert(l == 0 && r == 0 && GraySensor_GetStats().total_time == stats.total_time);

    SequenceInit(0x10, 0);
    SequenceRun(0x10, 30, &l, &r);
    SequenceRun(0, 60, &l, &r);
    /* Two raw narrow frames create only a fleeting filtered line; not a recovery. */
    SequenceRun(0x08, 2, &l, &r);
    SequenceRun(0, 30, &l, &r);
    assert(GraySensor_GetStopReason() == TRACK_STOP_LOST && l == 0 && r == 0);
    assert(GraySensor_GetStats().recovery_count == 0);

    SequenceInit(0x08, 0);
    SequenceRun(0x08, 30, &l, &r);
    SequenceRun(0, 5, &l, &r);
    assert(l == r && l > 0);
    SequenceRun(0x08, 5, &l, &r);
    assert(!GraySensor_TrackingStopped() && GraySensor_GetStats().recovery_count == 1);
    assert(l == r && l <= 60 * TRACK_RECOVERY_PERCENT / 100);
    SequenceRun(0x08, 25, &l, &r);
    assert(l == 60 && r == 60);

#if !TRACK_ALL_BLACK_IS_STOP
    SequenceRun(0x7F, 110, &l, &r);
    SequenceRun(0x08, 2, &l, &r);
    SequenceRun(0x7F, 20, &l, &r);
    assert(GraySensor_GetStopReason() == TRACK_STOP_WIDE_TIMEOUT);
#else
    SequenceRun(0x7F, 6, &l, &r);
    assert(GraySensor_GetStopReason() == TRACK_STOP_LINE);
#endif
    /* True frame-by-frame mirror equivalence through curves, gap and recovery. */
    {
        const uint8_t course[] = {0x08,0x10,0x30,0x70,0x40,0,0x10,0x08,0x38,0x08,0x49,0x08};
        int8_t saved_l[12], saved_r[12];
        SequenceInit(0x08, 0);
        SequenceRun(0x08, 30, &l, &r);
        for(i = 0; i < 12; i++) { SequenceRun(course[i], 6, &l, &r); saved_l[i] = l; saved_r[i] = r; }
        SequenceInit(0x08, 0);
        SequenceRun(0x08, 30, &ml, &mr);
        for(i = 0; i < 12; i++) {
            SequenceRun(Mirror(course[i]), 6, &ml, &mr);
            assert(saved_l[i] == mr && saved_r[i] == ml);
        }
    }
    SequenceInit(0x08, UINT32_MAX - 200U);
    SequenceRun(0x08, 30, &l, &r);
    stats = GraySensor_GetStats();
    SequenceFrame(0x08, 25, &l, &r);
    assert(GraySensor_GetStats().total_time == stats.total_time + 25U);
    assert(GraySensor_GetStats().max_control_interval_ms == 25U);
    SequenceRun(0, 85, &l, &r);
    assert(GraySensor_GetStopReason() == TRACK_STOP_LOST);
    puts("PASS: temporal sampling, invalid start, ambiguous split, false/confirmed recovery, wide timeout, mirror course, real elapsed stats and rollover");
}
