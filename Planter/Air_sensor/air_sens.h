#ifndef AIR_SENS_H_
#define AIR_SENS_H_

#include "bme280.h"

extern bme_handle_t bme280;

void AirSens_Init(void);
void AirSens_ReadValues(void);

#endif /* AIR_SENS_H_ */
