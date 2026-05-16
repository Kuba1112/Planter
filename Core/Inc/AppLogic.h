/*
 * AppLogic.h
 *
 *  Created on: May 16, 2026
 *      Author: kubal
 */

#ifndef INC_APPLOGIC_H_
#define INC_APPLOGIC_H_

//	Device modes
typedef enum{
	STATE_NORMAL_RUN,
	STATE_SLEEP,
	STATE_WATERING,
	STATE_SETTINGS_MENU
} SystemState_t;


void AppLogic_Init(void);
void AppLogic_RunStateMachine(void);
void AppLogic_UpdateActivityTime(void);

#endif /* INC_APPLOGIC_H_ */
