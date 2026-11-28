#ifndef APP_TYPES_H
#define APP_TYPES_H

#include <stdbool.h>
#include <stdint.h>

/* A sensor reading that may be missing (no echo / ADC failure). */
typedef struct {
    bool  valid;
    float value;
} sensor_reading_t;

typedef enum {
    ALARM_IDLE = 0,   /* no object nearby          -> LED off        */
    ALARM_NORMAL,     /* object close, temp normal -> LED steady on  */
    ALARM_HOT,        /* object close, too hot     -> LED fast blink */
    ALARM_COLD        /* object close, too cold    -> LED slow blink */
} alarm_state_t;

/* LED request sent from task_alarm to task_blink_led (guide: "struct for the LED state incl. time"). */
typedef enum {
    LED_STATE_OFF = 0,
    LED_STATE_ON,
    LED_STATE_BLINK
} led_state_t;

typedef struct {
    led_state_t state;
    uint32_t    blink_delay_ms;   /* half period: time on, then the same time off */
} LedCommand_t;

/* Text message for task_print_message, stamped with the time it was created. */
#define MESSAGE_TEXT_LEN 72u
typedef struct {
    uint32_t time_ms;
    char     text[MESSAGE_TEXT_LEN];
} Message_t;

/* Consistent view of the whole system, used for telemetry. */
typedef struct {
    sensor_reading_t distance_cm;
    sensor_reading_t temperature_c;
    alarm_state_t    alarm;
} system_snapshot_t;

/* Events sent to the dashboard (over UART). */
typedef enum {
    APP_EVENT_BOOT = 0,
    APP_EVENT_ALARM_CHANGED
} app_event_type_t;

typedef struct {
    app_event_type_t type;
    alarm_state_t    alarm;   /* new state, for APP_EVENT_ALARM_CHANGED */
} app_event_t;

#endif /* APP_TYPES_H */
