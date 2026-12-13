#ifndef PLANTER_TESTS_STUBS_CMSIS_OS_H_
#define PLANTER_TESTS_STUBS_CMSIS_OS_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int32_t osStatus_t;
#define osOK ((osStatus_t)0)

osStatus_t osDelay(uint32_t ticks);

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_TESTS_STUBS_CMSIS_OS_H_ */
