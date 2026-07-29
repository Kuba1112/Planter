#ifndef AIR_SENS_H_
#define AIR_SENS_H_

#include "sht4x.h"

extern sht_handle_t sht4x;

void AirSens_Init(void);
void AirSens_ReadValues(void);

#endif /* AIR_SENS_H_ */
