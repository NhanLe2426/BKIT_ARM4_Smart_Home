/*
 * fsm_smart_home.h
 *
 *  Created on: Nov 29, 2026
 *      Author: Le Thanh Nhan
 */

#ifndef INC_FSM_SMART_HOME_H_
#define INC_FSM_SMART_HOME_H_

typedef enum {
    SYS_INIT = 0,
    SYS_NORMAL,
    SYS_ALARM
} SystemState_t;

typedef enum {
    DOOR_IDLE = 0,
    DOOR_INPUT_PIN,
	DOOR_OPENED,
    DOOR_WRONG_PIN
} DoorState_t;

void fsm_system_run(void);
void fsm_door_run(void);
void fsm_comm_display_run(void);

#endif /* INC_FSM_SMART_HOME_H_ */
