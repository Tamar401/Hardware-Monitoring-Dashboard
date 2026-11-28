#ifndef TELEMETRY_H
#define TELEMETRY_H

#include <stdbool.h>
#include <stddef.h>
#include "main.h"
#include "app_types.h"

/*
 * Link to the PC (USART2 -> ST-LINK virtual COM port -> AdhServer -> dashboard).
 *
 * Protocol (one ASCII line per message, terminated by "\r\n"):
 *   Sample (10 Hz):  DIST:<cm>,TEMP:<celsius>,STATE:<IDLE|NORMAL|HOT|COLD>
 *   Event:           EVT:BOOT
 *                    EVT:STATE:<IDLE|NORMAL|HOT|COLD>
 * Numbers have one decimal place (e.g. "DIST:12.3"); a missing reading is "NA".
 */

void init_telemetry(UART_HandleTypeDef *uart);

/* Sends one line. On failure re-initializes the UART and retries once (error handling). */
bool telemetry_send(const char *line, size_t length);

/* Pure formatting helpers. Return the line length (0 if the buffer is too small). */
size_t telemetry_format_sample(char *buf, size_t size, const system_snapshot_t *snapshot);
size_t telemetry_format_event(char *buf, size_t size, const app_event_t *event);

/* "12.3" / "-4.0" / "NA" - avoids "%f", which newlib-nano's printf does not support. */
void format_reading(char *buf, size_t size, sensor_reading_t reading);

#endif /* TELEMETRY_H */
