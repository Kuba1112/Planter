#ifndef PLANTER_TESTS_STUBS_CMSIS_OS_H_
#define PLANTER_TESTS_STUBS_CMSIS_OS_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int32_t osStatus_t;
typedef void* osThreadId_t;
#define osOK            ((osStatus_t)0)
#define osFlagsWaitAny  0x00000000u

osStatus_t   osDelay(uint32_t ticks);
osThreadId_t osThreadGetId(void);
uint32_t     osThreadFlagsSet(osThreadId_t thread_id, uint32_t flags);
uint32_t     osThreadFlagsClear(uint32_t flags);
uint32_t     osThreadFlagsWait(uint32_t flags, uint32_t options, uint32_t timeout);

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_TESTS_STUBS_CMSIS_OS_H_ */
