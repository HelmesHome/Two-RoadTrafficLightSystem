#ifndef INC_SCHEDULER_H_
#define INC_SCHEDULER_H_
#include <stdint.h>
#define SCH_MAX_TASKS 10
#define NO_TASK_ID 0
/* Legacy foreground API. Init before TIM2 starts; callbacks may Add/Delete.
 * Delay/Period use 10 ms ticks, max INT32_MAX; zero period means one-shot.
 * IDs belong to the default instance. Only SCH_Update is ISR-safe.
 * Task storage is now private; use the generic API for caller-owned instances.
 */
void SCH_Init(void);
uint32_t SCH_Add_Task(void (*pFunc)(void), uint32_t Delay, uint32_t Period);
uint32_t SCH_Delete_Task(uint32_t taskID);
void SCH_Update(void);
void SCH_Dispatch_Tasks(void);
uint32_t SCH_Get_Overflow_Count(void);
#endif
