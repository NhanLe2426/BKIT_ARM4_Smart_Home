/*
 * uart_comm.h
 *
 *  Created on: Nov 29, 2026
 *      Author: Le Thanh Nhan
 */

#ifndef INC_UART_COMM_H_
#define INC_UART_COMM_H_

#include <stdint.h>

void uart_comm_init(void);
void uart_comm_process(void);
void yolobit_send_cmd(const char *dev, uint8_t state);
void esp8266_send_telemetry(void);
void edge_auto_logic_update(void);

#endif /* INC_UART_COMM_H_ */
