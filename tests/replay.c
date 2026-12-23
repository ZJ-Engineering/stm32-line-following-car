/* Included by test_control.c: runs real sensor filter and controller.
 * Supports two CSV input schemas:
 *   1. Basic:    time_ms,pattern
 *   2. Extended: time_ms,pattern,action,left_mm_s,right_mm_s,yaw_x10,dist_mm,vbat_mv
 * Comments starting with '#' are allowed before or between rows. */
static int ReplayCourse(const char *input_path, const char *output_path)
{
    FILE *input = fopen(input_path, "r"), *output;
    char line[256], extra;
    unsigned long tick, dist_mm;
    unsigned int pattern, action, vbat_mv, line_number = 0;
    int left_mms, right_mms, yaw_x10;
    int extended_mode = -1;
    uint32_t previous = 0;
    int have_previous = 0;

    if(!input) { fprintf(stderr, "Cannot open replay input\n"); return 2; }
    output = fopen(output_path, "w");
    if(!output) { fclose(input); fprintf(stderr, "Cannot open replay output\n"); return 2; }

    while(fgets(line, sizeof(line), input))
    {
        line_number++;
        if(line[0] == '#' || line[0] == '\r' || line[0] == '\n') continue;
        if(strcmp(line, "time_ms,pattern\n") == 0 || strcmp(line, "time_ms,pattern\r\n") == 0)
        {
            extended_mode = 0;
            break;
        }
        if(strcmp(line, "time_ms,pattern,action,left_mm_s,right_mm_s,yaw_x10,dist_mm,vbat_mv\n") == 0 ||
           strcmp(line, "time_ms,pattern,action,left_mm_s,right_mm_s,yaw_x10,dist_mm,vbat_mv\r\n") == 0)
        {
            extended_mode = 1;
            break;
        }
        fprintf(stderr, "Unexpected CSV header at line %u\n", line_number);
        fclose(input); fclose(output); return 2;
    }
    if(extended_mode < 0)
    {
        fprintf(stderr, "Empty replay input\n");
        fclose(input); fclose(output); return 2;
    }

    RawPattern(0); fake_tick = 0; GraySensor_Init(); Trace_Reset();
    if(!extended_mode)
    {
        fprintf(output, "time_ms,raw_hex,filtered_hex,phase,confidence,error,left_pwm,right_pwm,stop,p,i,d\n");
    }
    else
    {
        fprintf(output, "time_ms,action,raw_hex,filtered_hex,phase,confidence,error,left_pwm,right_pwm,stop,p,i,d,left_mm_s,right_mm_s,yaw_x10,dist_mm,vbat_mv\n");
    }

    while(fgets(line, sizeof(line), input))
    {
        int8_t left, right;
        TrackingDiagnostics diagnostics;
        PID_Controller pid;
        unsigned int sample_rows;
        line_number++;
        if(line[0] == '#' || line[0] == '\r' || line[0] == '\n') continue;

        action = 0; left_mms = 0; right_mms = 0; yaw_x10 = 0; dist_mm = 0; vbat_mv = 0;
        if(!extended_mode)
        {
            if(sscanf(line, "%lu,%x %c", &tick, &pattern, &extra) != 2)
            {
                fprintf(stderr, "Invalid basic replay row %u\n", line_number);
                fclose(input); fclose(output); return 2;
            }
        }
        else
        {
            if(sscanf(line, "%lu,%x,%u,%d,%d,%d,%lu,%u %c",
                      &tick, &pattern, &action, &left_mms, &right_mms, &yaw_x10, &dist_mm, &vbat_mv, &extra) != 8)
            {
                fprintf(stderr, "Invalid extended replay row %u\n", line_number);
                fclose(input); fclose(output); return 2;
            }
        }
        if(pattern > 0x7FU || (have_previous && ((uint32_t)(tick - previous) == 0 || (uint32_t)(tick - previous) > 50)))
        {
            fprintf(stderr, "Invalid replay timing/pattern at row %u\n", line_number);
            fclose(input); fclose(output); return 2;
        }
        have_previous = 1; previous = (uint32_t)tick; fake_tick = (uint32_t)tick;
        RawPattern((uint8_t)pattern); GraySensor_UpdateAll();
        GraySensor_CalculateTrackingSpeeds(60, &left, &right);
        Trace_RecordEx(fake_tick, (uint8_t)action, left, right, 0U,
                       (int16_t)left_mms, (int16_t)right_mms, (int16_t)yaw_x10,
                       (uint32_t)dist_mm, (uint16_t)vbat_mv);
        diagnostics = GraySensor_GetDiagnostics(); pid = GraySensor_GetPIDState();
        if(!extended_mode)
        {
            fprintf(output, "%lu,%02X,%02X,%u,%u,%d,%d,%d,%u,%.3f,%.3f,%.3f\n",
                    tick, diagnostics.raw_pattern, diagnostics.filtered_pattern,
                    (unsigned int)diagnostics.phase, diagnostics.confidence,
                    GraySensor_CalculateError(), left, right,
                    (unsigned int)GraySensor_GetStopReason(), pid.p_term, pid.i_term, pid.d_term);
        }
        else
        {
            fprintf(output, "%lu,%u,%02X,%02X,%u,%u,%d,%d,%d,%u,%.3f,%.3f,%.3f,%d,%d,%d,%lu,%u\n",
                    tick, action, diagnostics.raw_pattern, diagnostics.filtered_pattern,
                    (unsigned int)diagnostics.phase, diagnostics.confidence,
                    GraySensor_CalculateError(), left, right,
                    (unsigned int)GraySensor_GetStopReason(), pid.p_term, pid.i_term, pid.d_term,
                    left_mms, right_mms, yaw_x10, dist_mm, vbat_mv);
        }
        (void)sample_rows;
    }
    fclose(input); fclose(output);
    if(!have_previous) { fprintf(stderr, "Replay has no samples\n"); return 2; }
    printf("Replay completed (%s): -> %s\n", extended_mode ? "extended" : "basic", output_path);
    return 0;
}
