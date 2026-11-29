/*
 * hmi.h
 *
 *  Created on: Nov 29, 2026
 *      Author: Le Thanh Nhan
 */

#ifndef INC_HMI_H_
#define INC_HMI_H_

#include <stdint.h>

/* Initialization */
void hmi_init(void);

/* LCD rendering */
void hmi_lcd_render(void);

/* PIN keypad helper functions for Door FSM */
uint8_t hmi_check_pin_digit_pressed(void);
uint8_t hmi_pin_verify(void);
void hmi_pin_clear(const char *msg);

#endif /* INC_HMI_H_ */
