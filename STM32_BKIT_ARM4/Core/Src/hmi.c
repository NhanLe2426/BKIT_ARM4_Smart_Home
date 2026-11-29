/*
 * hmi.c
 *
 *  Created on: Nov 29, 2026
 *      Author: Le Thanh Nhan
 */

#include "hmi.h"
#include "app_data.h"
#include "lcd.h"
#include "button.h"
#include "buzzer.h"
#include <stdio.h>
#include <string.h>

/* Private constants */
#define PIN_MAX_LEN 4
static const char CORRECT_PIN[PIN_MAX_LEN + 1] = "1234";

/* Mapping of digits 0-9 to button_count[] indices on BKIT ARM4 4x4 keypad */
static const uint8_t NUM_KEY_IDX[10] = {13, 0, 1, 2, 4, 5, 6, 8, 9, 10};

/* Private variables */
static char pin_buf[PIN_MAX_LEN + 1] = "";
static uint8_t pin_len = 0;
static char status_msg[24] = "READY";

/**
 * @brief  Initialize LCD, keypad matrix, and buzzer peripherals
 */
void hmi_init(void) {
    lcd_init();
    button_init();
    buzzer_init();

    lcd_clear(BLACK);
    lcd_fill(0, 0, 240, 30, DARKBLUE);
    lcd_show_string_center(0, 7, "SMART HOME", WHITE, DARKBLUE, 16, 1);
}

/**
 * @brief  Check if any numeric key (0-9) is pressed and append to PIN buffer
 * @retval 1 if a digit key was pressed, 0 otherwise
 */
uint8_t hmi_check_pin_digit_pressed(void) {
    for (uint8_t digit = 0; digit < 10; digit++) {
        if (button_count[NUM_KEY_IDX[digit]] == 1) {
            if (pin_len < PIN_MAX_LEN) {
                pin_buf[pin_len++] = (char)('0' + digit);
                pin_buf[pin_len] = '\0';
                g_home.need_lcd_update = 1;
            }
            return 1;
        }
    }
    return 0;
}

/**
 * @brief  Compare the entered PIN buffer against the stored password
 * @retval 1 if PIN matches, 0 otherwise
 */
uint8_t hmi_pin_verify(void) {
    return (strcmp(pin_buf, CORRECT_PIN) == 0) ? 1 : 0;
}

/**
 * @brief  Clear the PIN buffer and update the status message on LCD
 * @param  msg Status message string (ASCII only, no accents)
 */
void hmi_pin_clear(const char *msg) {
    pin_len = 0;
    pin_buf[0] = '\0';

    if (msg != NULL) {
        strncpy(status_msg, msg, sizeof(status_msg) - 1);
        status_msg[sizeof(status_msg) - 1] = '\0';
    }
    g_home.need_lcd_update = 1;
}

/**
 * @brief  Render sensor readings, actuator states, security status, and PIN on LCD
 */
void hmi_lcd_render(void) {
    char line[32];

    /* Sensor readings section */
    snprintf(line, sizeof(line), "Temp : %5.1f C    ", g_home.temp);
    lcd_show_string(10, 45, line, YELLOW, BLACK, 16, 0);

    snprintf(line, sizeof(line), "Hum  : %5.1f %%    ", g_home.hum);
    lcd_show_string(10, 68, line, CYAN, BLACK, 16, 0);

    snprintf(line, sizeof(line), "Light: %4d %%     ", g_home.light);
    lcd_show_string(10, 91, line, WHITE, BLACK, 16, 0);

    /* Actuator states section */
    snprintf(line, sizeof(line), "Fan  : %-3s (%s) ",
             g_home.fan_on ? "ON" : "OFF",
             g_home.auto_fan_mode ? "AUTO" : "MAN");
    lcd_show_string(10, 125, line, g_home.fan_on ? GREEN : GRAY, BLACK, 16, 0);

    snprintf(line, sizeof(line), "LED  : %-3s        ", g_home.led_on ? "ON" : "OFF");
    lcd_show_string(10, 148, line, g_home.led_on ? GREEN : GRAY, BLACK, 16, 0);

    snprintf(line, sizeof(line), "Door : %-5s      ", g_home.door_open ? "OPEN" : "CLOSE");
    lcd_show_string(10, 171, line, g_home.door_open ? GREEN : GRAY, BLACK, 16, 0);

    /* Security alert banner */
    if (g_home.alarm_triggered) {
        lcd_fill(0, 200, 240, 232, RED);
        lcd_show_string_center(0, 208, "INTRUDER ALERT!", WHITE, RED, 16, 1);
    } else {
        lcd_fill(0, 200, 240, 232, BLACK);
        snprintf(line, sizeof(line), "Alarm: %-5s      ", g_home.alarm_mode ? "ARMED" : "OFF");
        lcd_show_string(10, 208, line, g_home.alarm_mode ? YELLOW : GRAY, BLACK, 16, 0);
    }

    /* Masked PIN display */
    char masked_pin[PIN_MAX_LEN + 1] = "----";
    for (uint8_t i = 0; i < pin_len; i++) {
        masked_pin[i] = '*';
    }
    snprintf(line, sizeof(line), "PIN  : %s       ", masked_pin);
    lcd_show_string(10, 250, line, WHITE, BLACK, 16, 0);

    /* System status message */
    snprintf(line, sizeof(line), "Msg  : %-16s", status_msg);
    lcd_show_string(10, 280, line, LIGHTBLUE, BLACK, 16, 0);
}
