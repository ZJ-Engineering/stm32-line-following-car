#ifndef RUNTIME_H
#define RUNTIME_H

#include "stm32f10x.h"

#define RUNTIME_CONTROL_DEADLINE_MS 50UL
#define RUNTIME_WATCHDOG_RELOAD 312U

typedef enum {
    RUNTIME_RESET_UNKNOWN = 0,
    RUNTIME_RESET_POWER,
    RUNTIME_RESET_PIN,
    RUNTIME_RESET_SOFTWARE,
    RUNTIME_RESET_IWDG,
    RUNTIME_RESET_WWDG,
    RUNTIME_RESET_LOW_POWER
} RuntimeResetReason;

typedef enum {
    RUNTIME_FAULT_NONE = 0,
    RUNTIME_FAULT_DEADLINE,
    RUNTIME_FAULT_WATCHDOG_RESET,
    RUNTIME_FAULT_WATCHDOG_INIT
} RuntimeFault;

/* Volatile so both the debugger and the 1 ms interrupt see current state. */
typedef struct {
    RuntimeResetReason reset_reason;
    RuntimeFault fault;
    uint32_t last_completed_ms;
    uint32_t maximum_interval_ms;
    uint32_t deadline_faults;
    uint32_t completed_cycles;
    uint32_t watchdog_feeds;
} RuntimeDiagnostics;

extern volatile RuntimeDiagnostics runtime_diagnostics;

void Runtime_Init(uint32_t now);
void Runtime_Tick(uint32_t now);
void Runtime_ControlComplete(uint32_t now);
RuntimeFault Runtime_GetFault(void);
RuntimeResetReason Runtime_GetResetReason(void);
const char *Runtime_ResetText(void);
uint8_t Runtime_AcknowledgeFault(uint32_t now);
/* Bounded fault path: no display, allocation, delay, or interrupt dependency. */
void Runtime_DisableDrive(void);

#endif
