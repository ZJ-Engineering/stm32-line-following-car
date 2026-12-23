static void TestTrace(void)
{
    unsigned int i;
    TraceSample sample;
    Trace_Reset();
    for(i = 0; i < TRACE_CAPACITY + 7; i++) Trace_Record(i * 10U, 20, 30);
    assert(trace_buffer.count == TRACE_CAPACITY);
    assert(Trace_Read(0, &sample) && sample.tick_ms == 70);
    assert(sample.left_pwm == 20 && sample.right_pwm == 30);
    assert(Trace_Read(TRACE_CAPACITY - 1U, &sample));
    assert(sample.tick_ms == (TRACE_CAPACITY + 6U) * 10U);
    assert(!Trace_Read(TRACE_CAPACITY, &sample) && !Trace_Read(0, 0));
    Trace_Freeze();
    Trace_Record(99999, 99, 99);
    assert(Trace_Read(TRACE_CAPACITY - 1U, &sample));
    assert(sample.tick_ms != 99999);
    Trace_Reset();
    assert(!trace_buffer.frozen && trace_buffer.count == 0);
    {
        char hdr[160], row[160];
        Trace_RecordEx(120U, 3U, 45, 55, 2U, 410, 480, -125, 950UL, 7850U);
        assert(Trace_Read(0, &sample));
        assert(sample.action_id == 3U && sample.stop_reason == 2U);
        assert(sample.left_mm_s == 410 && sample.right_mm_s == 480);
        assert(sample.yaw_x10 == -125 && sample.dist_mm == 950UL && sample.vbat_mv == 7850U);
        assert(Trace_FormatCSVHeader(hdr, sizeof(hdr)) > 20U);
        assert(Trace_FormatCSVRow(&sample, row, sizeof(row)) > 15U);
    }
    puts("PASS: real trace ring wrap, extended telemetry fields, CSV export formatting and stop freeze");
}
