#ifndef INC_GLOBAL_H_
#define INC_GLOBAL_H_
#include "main.h"
#include <stdbool.h>

extern int red_duration, amber_duration, green_duration;
typedef enum {
    MODE_STARTUP = 0, MODE_ADVANCE, MODE_TUNE_EDIT,
    MODE_TUNE_ROLLBACK, MODE_TUNE_CORRECTED, MODE_REENTER
} ModeChange;
/* The descriptor is authoritative. Legacy mode reads are a read-only projection;
 * numeric mode assignment is intentionally no longer an application operation. */
uint8_t fsm_global_mode(void);
#define system_mode (fsm_global_mode())
/* Init once after peripheral/timer/button init, before scheduler starts. */
void fsm_global_init(void);
/* Serialized foreground; allowed from the active mode update. Invalid requests
 * or lifecycle failure select all-red and call the application Error_Handler.
 * ADVANCE follows 1->2->3->4->5->6->1. Retry/rollback target Red and preserve
 * already-prepared drafts; CORRECTED resumes Saved in current tuning mode;
 * REENTER explicitly restarts current tuning step without a fresh session.
 */
bool fsm_global_transition(uint8_t destination, ModeChange reason);
void fsm_global_run(void);
#endif
