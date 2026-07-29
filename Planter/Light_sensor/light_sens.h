#ifndef LIGHT_SENS_H_
#define LIGHT_SENS_H_

#include "tsl25911.h"

extern tsl_handle_t tsl25911;

void LightSens_Init(void);
void LightSens_ReadValues(void);

#endif /* LIGHT_SENS_H_ */
