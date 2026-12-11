/*
 * app_data.h
 *
 *  Created on: Nov 29, 2026
 *      Author: Le Thanh Nhan
 */

#ifndef INC_APP_DATA_H_
#define INC_APP_DATA_H_

#include <stdint.h>

typedef struct {
    /* Sensor readings from Yolo:Bit */
    float temp;
    float hum;
    int light;
    uint8_t pir;             /* 1: motion detected, 0: no motion */

    /* Actuator states */
    uint8_t fan_on;          /* 0: OFF, 1: ON */
    uint8_t led_on;          /* 0: OFF, 1: ON */
    uint8_t door_open;       /* 0: CLOSED, 1: OPEN */

    /* Local edge automation & security states */
    uint8_t auto_fan_mode;   /* 1: auto fan enabled, 0: manual override */
    float temp_threshold;    /* Temperature threshold to trigger fan (deg C) */
    uint8_t alarm_mode;      /* 1: security armed, 0: disarmed */
    uint8_t alarm_triggered; /* 1: intrusion alert active, 0: normal */

    /* Synchronization flags */
    uint8_t need_lcd_update;
    uint8_t need_esp_sync;
} SmartHome_State_t;

extern SmartHome_State_t g_home;

#endif /* INC_APP_DATA_H_ */
