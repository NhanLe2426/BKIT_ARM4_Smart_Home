/*
 * fsm_smart_home.c
 *
 *  Created on: Nov 29, 2026
 *      Author: Le Thanh Nhan
 */

#include "fsm_smart_home.h"
#include "app_data.h"
#include "uart_comm.h"
#include "hmi.h"
#include "button.h"
#include "buzzer.h"
#include "main.h"

#define DOOR_AUTO_CLOSE_TICKS 100 /* 5000ms / 50ms = 100 ticks */

/* FSM state variables */
static SystemState_t sys_state  = SYS_INIT;
static DoorState_t   door_state = DOOR_IDLE;

/* Software tick counters (based on 50ms main cycle) */
static uint16_t door_open_ticks = 0;
static uint16_t tick_logic      = 0;
static uint16_t tick_esp        = 0;
static uint8_t  wrong_pin_ticks = 0;

/**
 * @brief  Main system FSM handling manual shortcuts, auto logic, and security alarm
 */
void fsm_system_run(void) {
    /* Local manual control shortcuts on 4x4 keypad */
    if (button_count[7] == 1) { /* Down arrow: toggle fan */
        g_home.auto_fan_mode = 0;
        g_home.fan_on = !g_home.fan_on;
        yolobit_send_cmd("FAN", g_home.fan_on);
        g_home.need_lcd_update = 1;
        g_home.need_esp_sync = 1;
    }
    if (button_count[11] == 1) { /* Right arrow: toggle LED */
        g_home.led_on = !g_home.led_on;
        yolobit_send_cmd("LED", g_home.led_on);
        g_home.need_lcd_update = 1;
        g_home.need_esp_sync = 1;
    }
    if (button_count[3] == 1) { /* Up arrow: arm/disarm security alarm */
        g_home.alarm_mode = !g_home.alarm_mode;
        if (!g_home.alarm_mode) {
            g_home.alarm_triggered = 0;
        }
        g_home.need_lcd_update = 1;
        g_home.need_esp_sync = 1;
    }

    switch (sys_state) {
        case SYS_INIT:
            g_home.auto_fan_mode = 1;
            g_home.temp_threshold = 32.0f;
            g_home.need_lcd_update = 1;
            sys_state = SYS_NORMAL;
            break;

        case SYS_NORMAL:
            /* Run edge automation logic every 500ms (10 * 50ms) */
            if (++tick_logic >= 10) {
                tick_logic = 0;
                edge_auto_logic_update();
                HAL_GPIO_TogglePin(DEBUG_LED_GPIO_Port, DEBUG_LED_Pin);
            }

            /* Transition to ALARM state on intrusion */
            if (g_home.alarm_mode && g_home.pir == 1) {
                g_home.alarm_triggered = 1;
                g_home.need_lcd_update = 1;
                g_home.need_esp_sync = 1;
                sys_state = SYS_ALARM;
            }
            break;

        case SYS_ALARM:
            /* Sound continuous buzzer and fast-blink debug LED */
            buzzer_set_volume(50);
            HAL_GPIO_TogglePin(DEBUG_LED_GPIO_Port, DEBUG_LED_Pin);

            /* Return to NORMAL state once alarm is disarmed locally or via Core IoT */
            if (!g_home.alarm_mode) {
                g_home.alarm_triggered = 0;
                buzzer_set_volume(0);
                g_home.need_lcd_update = 1;
                g_home.need_esp_sync = 1;
                sys_state = SYS_NORMAL;
            }
            break;

        default:
            sys_state = SYS_INIT;
            break;
    }
}

/**
 * @brief  Door access FSM handling PIN entry, verification, and error beep
 */
void fsm_door_run(void) {
    switch (door_state) {
        case DOOR_IDLE:
        	/* Sync state if door was opened remotely via Core IoT */
        	if (g_home.door_open) {
        	    door_open_ticks = DOOR_AUTO_CLOSE_TICKS;
        	    door_state = DOOR_OPENED;
        	    break;
        	}

        	/* Wait for first numeric key press */
        	if (hmi_check_pin_digit_pressed()) {
        	    door_state = DOOR_INPUT_PIN;
        	}
            break;

        case DOOR_INPUT_PIN:
        	/* Continue capturing remaining PIN digits */
        	hmi_check_pin_digit_pressed();

        	if (button_count[14] == 1) { /* 'B' key: clear PIN */
        	    hmi_pin_clear("PIN CLEARED");
        	    door_state = DOOR_IDLE;
        	} else if (button_count[12] == 1) { /* 'E' key: verify PIN to open door */
        	    if (hmi_pin_verify()) {
        	        g_home.door_open = 1;
        	        yolobit_send_cmd("DOOR", 1);
        	        hmi_pin_clear("DOOR OPENED");
        	        g_home.need_esp_sync = 1;

        	        door_open_ticks = DOOR_AUTO_CLOSE_TICKS;
        	        door_state = DOOR_OPENED;
        	    } else {
        	        hmi_pin_clear("WRONG PIN!");
        	        wrong_pin_ticks = 6; /* 300ms warning beep */
        	        door_state = DOOR_WRONG_PIN;
        	    }
        	}
            break;

        case DOOR_OPENED:
            /* Close immediately on Left arrow key (index 15), remote close, or timeout */
            if (button_count[15] == 1 || !g_home.door_open || door_open_ticks == 0) {
                g_home.door_open = 0;
                yolobit_send_cmd("DOOR", 0);
                hmi_pin_clear(door_open_ticks == 0 ? "AUTO CLOSED" : "DOOR CLOSED");
                g_home.need_esp_sync = 1;
                door_state = DOOR_IDLE;
            } else {
                door_open_ticks--;
            }
            break;

        case DOOR_WRONG_PIN:
        	if (wrong_pin_ticks > 0) {
        	    wrong_pin_ticks--;
        	    if (!g_home.alarm_triggered) {
        	        buzzer_set_volume(50);
        	    }
        	} else {
        	    if (!g_home.alarm_triggered) {
        	        buzzer_set_volume(0);
        	    }
        	    door_state = DOOR_IDLE;
        	}
            break;

        default:
            door_state = DOOR_IDLE;
            break;
    }
}

/**
 * @brief  Synchronize telemetry with ESP8266 and refresh LCD when needed
 */
void fsm_comm_display_run(void) {
    /* Publish telemetry JSON every 2000ms (40 * 50ms) or immediately on state change */
    if (++tick_esp >= 40 || g_home.need_esp_sync) {
        tick_esp = 0;
        g_home.need_esp_sync = 0;
        esp8266_send_telemetry();
    }

    /* Redraw LCD only when display data is dirty */
    if (g_home.need_lcd_update) {
        g_home.need_lcd_update = 0;
        hmi_lcd_render();
    }
}
