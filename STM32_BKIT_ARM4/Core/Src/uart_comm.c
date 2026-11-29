/*
 * uart_comm.c
 *
 *  Created on: Nov 29, 2026
 *      Author: Le Thanh Nhan
 */

#include "uart_comm.h"
#include "app_data.h"
#include "usart.h"
#include <stdio.h>
#include <string.h>

/* Global smart home state instance */
SmartHome_State_t g_home = {
    .auto_fan_mode = 1,
    .temp_threshold = 32.0f,
    .need_lcd_update = 1
};

/* USART6 receive buffer (Yolo:Bit via Port P11: PC6/PC7) */
static uint8_t rx6_byte;
static char rx6_buf[64];
static uint8_t rx6_idx = 0;
static volatile uint8_t rx6_ready = 0;

/* USART2 receive buffer (Onboard ESP8266: PA2/PA3) */
static uint8_t rx2_byte;
static char rx2_buf[64];
static uint8_t rx2_idx = 0;
static volatile uint8_t rx2_ready = 0;

/**
 * @brief  Enable UART receive interrupts for USART6 and USART2
 */
void uart_comm_init(void) {
    HAL_UART_Receive_IT(&huart6, &rx6_byte, 1);
    HAL_UART_Receive_IT(&huart2, &rx2_byte, 1);
}

/**
 * @brief  HAL UART receive complete callback (framing: '!' start, '#' end)
 * @param  huart Pointer to UART handle
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART6) {
        if (rx6_byte == '!') {
            rx6_idx = 0;
        } else if (rx6_byte == '#') {
            rx6_buf[rx6_idx] = '\0';
            rx6_ready = 1;
        } else if (rx6_idx < sizeof(rx6_buf) - 1) {
            rx6_buf[rx6_idx++] = (char)rx6_byte;
        }
        HAL_UART_Receive_IT(&huart6, &rx6_byte, 1);
    } else if (huart->Instance == USART2) {
        if (rx2_byte == '!') {
            rx2_idx = 0;
        } else if (rx2_byte == '#') {
            rx2_buf[rx2_idx] = '\0';
            rx2_ready = 1;
        } else if (rx2_idx < sizeof(rx2_buf) - 1) {
            rx2_buf[rx2_idx++] = (char)rx2_byte;
        }
        HAL_UART_Receive_IT(&huart2, &rx2_byte, 1);
    }
}

/**
 * @brief  Send actuator control command to Yolo:Bit over USART6
 * @param  dev   Device identifier ("FAN", "LED", "DOOR")
 * @param  state Target state (1: ON/OPEN, 0: OFF/CLOSE)
 */
void yolobit_send_cmd(const char *dev, uint8_t state) {
    char msg[32];
    int len = snprintf(msg, sizeof(msg), "!%s:%d#\r\n", dev, state ? 1 : 0);
    HAL_UART_Transmit(&huart6, (uint8_t*)msg, len, 100);
}

/**
 * @brief  Serialize system state as JSON and send to ESP8266 over USART2
 */
void esp8266_send_telemetry(void) {
    char json[160];
    /* Note: Enable "Use float with printf from newlib-nano" in MCU Settings */
    int len = snprintf(json, sizeof(json),
        "{\"temp\":%.1f,\"hum\":%.1f,\"light\":%d,\"pir\":%d,\"fan\":%d,\"led\":%d,\"door\":%d,\"alarm\":%d}\n",
        g_home.temp, g_home.hum, g_home.light, g_home.pir,
        g_home.fan_on, g_home.led_on, g_home.door_open, g_home.alarm_triggered);
    HAL_UART_Transmit(&huart2, (uint8_t*)json, len, 200);
}

/**
 * @brief  Parse incoming UART packets from Yolo:Bit and ESP8266
 */
void uart_comm_process(void) {
    /* Parse sensor packet from Yolo:Bit: "T:30.5,H:70.0,L:80,P:1" */
    if (rx6_ready) {
        rx6_ready = 0;
        float t, h;
        int l, p;
        if (sscanf(rx6_buf, "T:%f,H:%f,L:%d,P:%d", &t, &h, &l, &p) == 4) {
            g_home.temp = t;
            g_home.hum = h;
            g_home.light = l;
            g_home.pir = (uint8_t)p;
            g_home.need_lcd_update = 1;
        }
    }

    /* Parse RPC command from ESP8266: "CMD:FAN:1", "CMD:LED:0", "CMD:DOOR:1", "CMD:ALARM:1" */
    if (rx2_ready) {
        rx2_ready = 0;
        int val = 0;
        if (sscanf(rx2_buf, "CMD:FAN:%d", &val) == 1) {
            g_home.auto_fan_mode = 0; /* Switch to manual mode on remote override */
            g_home.fan_on = (uint8_t)val;
            yolobit_send_cmd("FAN", g_home.fan_on);
        } else if (sscanf(rx2_buf, "CMD:LED:%d", &val) == 1) {
            g_home.led_on = (uint8_t)val;
            yolobit_send_cmd("LED", g_home.led_on);
        } else if (sscanf(rx2_buf, "CMD:DOOR:%d", &val) == 1) {
            g_home.door_open = (uint8_t)val;
            yolobit_send_cmd("DOOR", g_home.door_open);
        } else if (sscanf(rx2_buf, "CMD:ALARM:%d", &val) == 1) {
            g_home.alarm_mode = (uint8_t)val;
            if (!g_home.alarm_mode) {
                g_home.alarm_triggered = 0;
            }
        }
        g_home.need_lcd_update = 1;
        g_home.need_esp_sync = 1;
    }
}

/**
 * @brief  Execute local edge automation rules (works offline without Wi-Fi)
 */
void edge_auto_logic_update(void) {
    /* Automatic fan control with 1.0 deg C hysteresis to prevent rapid switching */
    if (g_home.auto_fan_mode) {
        if (g_home.temp >= g_home.temp_threshold && !g_home.fan_on) {
            g_home.fan_on = 1;
            yolobit_send_cmd("FAN", 1);
            g_home.need_lcd_update = 1;
        } else if (g_home.temp <= (g_home.temp_threshold - 1.0f) && g_home.fan_on) {
            g_home.fan_on = 0;
            yolobit_send_cmd("FAN", 0);
            g_home.need_lcd_update = 1;
        }
    }

    /* Local anti-theft trigger when PIR detects motion while armed */
    if (g_home.alarm_mode && g_home.pir == 1 && !g_home.alarm_triggered) {
        g_home.alarm_triggered = 1;
        g_home.need_lcd_update = 1;
        g_home.need_esp_sync = 1;
    }
}
