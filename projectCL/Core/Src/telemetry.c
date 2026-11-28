#include "telemetry.h"
#include "app_config.h"
#include "alarm.h"
#include <stdio.h>

static UART_HandleTypeDef *s_uart;

void init_telemetry(UART_HandleTypeDef *uart)
{
    s_uart = uart;   /* the UART itself is configured by MX_USART2_UART_Init() */
}

bool telemetry_send(const char *line, size_t length)
{
    if (length == 0u) {
        return false;
    }

    const HAL_StatusTypeDef status =
        HAL_UART_Transmit(s_uart, (const uint8_t *)line, (uint16_t)length, UART_TX_TIMEOUT_MS);
    if (status == HAL_OK) {
        return true;
    }

    /* Error handling: abort the stuck transfer, re-init the peripheral on a hard error, retry once. */
    HAL_UART_AbortTransmit(s_uart);
    if (status == HAL_ERROR) {
        HAL_UART_DeInit(s_uart);
        HAL_UART_Init(s_uart);
    }
    return HAL_UART_Transmit(s_uart, (const uint8_t *)line, (uint16_t)length, UART_TX_TIMEOUT_MS) == HAL_OK;
}

void format_reading(char *buf, size_t size, sensor_reading_t reading)
{
    if (!reading.valid) {
        snprintf(buf, size, "NA");
        return;
    }

    const float scaled = reading.value * 10.0f;
    long tenths = (long)(scaled >= 0.0f ? scaled + 0.5f : scaled - 0.5f);
    const char *sign = "";
    if (tenths < 0) {
        sign = "-";
        tenths = -tenths;
    }
    snprintf(buf, size, "%s%ld.%ld", sign, tenths / 10, tenths % 10);
}

static size_t checked_length(int written, size_t size)
{
    return (written > 0 && (size_t)written < size) ? (size_t)written : 0u;
}

size_t telemetry_format_sample(char *buf, size_t size, const system_snapshot_t *snapshot)
{
    char dist[16];
    char temp[16];
    format_reading(dist, sizeof(dist), snapshot->distance_cm);
    format_reading(temp, sizeof(temp), snapshot->temperature_c);

    const int n = snprintf(buf, size, "DIST:%s,TEMP:%s,STATE:%s\r\n",
                           dist, temp, alarm_state_name(snapshot->alarm));
    return checked_length(n, size);
}

size_t telemetry_format_event(char *buf, size_t size, const app_event_t *event)
{
    int n;
    switch (event->type) {
    case APP_EVENT_BOOT:
        n = snprintf(buf, size, "EVT:BOOT\r\n");
        break;
    case APP_EVENT_ALARM_CHANGED:
        n = snprintf(buf, size, "EVT:STATE:%s\r\n", alarm_state_name(event->alarm));
        break;
    default:
        n = 0;
        break;
    }
    return checked_length(n, size);
}
