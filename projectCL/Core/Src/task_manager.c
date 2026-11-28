#include "task_manager.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>
#include "app_config.h"
#include "sync_manager.h"
#include "distance_sensor.h"
#include "temp_sensor.h"
#include "led.h"
#include "alarm.h"
#include "telemetry.h"

/*
 * Data flow:
 *
 *  task_measure_distance --queueMeasuredDistances--> task_alarm --queueLedCommands--> task_blink_led
 *          |                                              |   \
 *          v                                              |    \--queueMessages(+msgSemaphore)--> task_print_message --> printf (SWV/ITM)
 *     shared distance          shared temperature <-------+
 *     (distanceMutex)          (tempMutex) <--- task_measure_temperature
 *          |                         |
 *          +------> task_telemetry <-+ <--queueTelemetryEvents-- task_alarm
 *                        |
 *                        v
 *                  UART -> AdhServer -> Dashboard
 */

static TaskHandle_t h_task_distance;
static TaskHandle_t h_task_temperature;
static TaskHandle_t h_task_alarm;
static TaskHandle_t h_task_led;
static TaskHandle_t h_task_print;
static TaskHandle_t h_task_telemetry;

/* ======================== Tasks ======================== */

/* Periodically reads the HC-SR04, updates the shared distance and feeds task_alarm. */
void task_measure_distance(void *args)
{
    (void)args;
    TickType_t last_wake = xTaskGetTickCount();
    uint32_t stuck_count = 0;

    for (;;) {
        sensor_reading_t reading = { false, 0.0f };
        const distance_status_t status = read_distance(&reading.value);
        reading.valid = (status == DISTANCE_OK);

        /* Error handling: ECHO stuck high repeatedly -> report and re-init the sensor */
        if (status == DISTANCE_ECHO_STUCK) {
            if (++stuck_count == DIST_STUCK_LIMIT) {
                message_post("ERROR distance sensor: ECHO stuck high - re-initializing");
                distance_sensor_recover();
                stuck_count = 0;
            }
        } else {
            stuck_count = 0;
        }

        shared_set_distance(reading);
        (void)distance_queue_send(&reading);

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(DIST_PERIOD_MS));
    }
}

/* Periodically reads the LM35 and updates the shared temperature (under tempMutex). */
void task_measure_temperature(void *args)
{
    (void)args;
    TickType_t last_wake = xTaskGetTickCount();
    bool sensor_failed = false;

    for (;;) {
        sensor_reading_t reading = { false, 0.0f };
        reading.valid = get_temperature(&reading.value);   /* retries internally */

        /* Error handling: report once, re-init the ADC, report recovery */
        if (!reading.valid && !sensor_failed) {
            sensor_failed = true;
            message_post("ERROR temperature sensor: ADC read failed - re-initializing");
            if (!temperature_sensor_recover()) {
                message_post("ERROR temperature sensor: ADC re-init failed");
            }
        } else if (reading.valid && sensor_failed) {
            sensor_failed = false;
            message_post("Temperature sensor recovered");
        }

        shared_set_temperature(reading);
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(TEMP_PERIOD_MS));
    }
}

/* Waits for each distance, reads the shared temperature, decides the alarm state
 * and - only when it changes - activates the LED, prints a message and notifies the PC. */
void task_alarm(void *args)
{
    (void)args;
    alarm_state_t state = ALARM_IDLE;

    for (;;) {
        sensor_reading_t distance;
        if (!distance_queue_receive(&distance, portMAX_DELAY)) {
            continue;
        }

        const sensor_reading_t temperature = shared_get_temperature();
        const alarm_state_t next = alarm_evaluate(state, distance, temperature);
        if (next == state) {
            continue;
        }

        state = next;
        shared_set_alarm(state);
        alarm_temperature(state);   /* -> queueLedCommands -> task_blink_led */

        char dist_text[16];
        char temp_text[16];
        format_reading(dist_text, sizeof(dist_text), distance);
        format_reading(temp_text, sizeof(temp_text), temperature);
        message_post("Alarm %s - Dist: %s cm, Temp: %s C", alarm_state_name(state), dist_text, temp_text);

        const app_event_t event = { APP_EVENT_ALARM_CHANGED, state };
        telemetry_event_post(&event);
    }
}

/* Executes LedCommand_t requests from task_alarm: off / on / blink every blink_delay_ms.
 * Waiting on the queue with the blink delay as timeout means a new request is applied
 * immediately, even in the middle of a slow (1 s) blink. */
void task_blink_led(void *args)
{
    (void)args;
    LedCommand_t command = { LED_STATE_OFF, 0u };
    bool is_on = false;
    led_off();

    for (;;) {
        const bool blinking = (command.state == LED_STATE_BLINK && command.blink_delay_ms > 0u);
        const TickType_t wait = blinking ? pdMS_TO_TICKS(command.blink_delay_ms) : portMAX_DELAY;

        LedCommand_t new_command;
        if (led_command_receive(&new_command, wait)) {
            command = new_command;
            is_on = (command.state != LED_STATE_OFF);
        } else {
            is_on = !is_on;   /* timeout -> next half of the blink */
        }

        if (is_on) {
            led_on();
        } else {
            led_off();
        }
    }
}

/* Prints queued messages with their timestamp. printf goes to the SWV/ITM console
 * (see _write() in main.c), so it never mixes with the dashboard's UART stream. */
void task_print_message(void *args)
{
    (void)args;
    Message_t message;

    for (;;) {
        if (!message_receive(&message)) {   /* waits on msgSemaphore */
            continue;
        }

        const uint32_t dropped = message_take_dropped_count();
        if (dropped > 0u) {
            printf("[%7lu ms] WARNING message queue was full - %lu message(s) lost\n",
                   (unsigned long)message.time_ms, (unsigned long)dropped);
        }
        printf("[%7lu ms] %s\n", (unsigned long)message.time_ms, message.text);
    }
}

/* Sends a telemetry sample to the PC every TELEMETRY_PERIOD_MS, and events as soon as they occur.
 * The only task that writes to the UART, so lines are never interleaved. */
void task_telemetry(void *args)
{
    (void)args;
    char line[TELEMETRY_LINE_MAX];
    const TickType_t period = pdMS_TO_TICKS(TELEMETRY_PERIOD_MS);
    TickType_t next_sample = xTaskGetTickCount() + period;
    bool link_failed = false;

    for (;;) {
        const TickType_t now = xTaskGetTickCount();
        const int32_t remaining = (int32_t)(next_sample - now);
        size_t length = 0;

        if (remaining <= 0) {
            const system_snapshot_t snapshot = shared_get_snapshot();
            length = telemetry_format_sample(line, sizeof(line), &snapshot);

            next_sample += period;
            if ((int32_t)(next_sample - now) <= 0) {
                next_sample = now + period;   /* fell behind - resync instead of bursting */
            }
        } else {
            app_event_t event;
            if (!telemetry_event_receive(&event, (TickType_t)remaining)) {
                continue;   /* timeout -> time for the next sample */
            }
            length = telemetry_format_event(line, sizeof(line), &event);
        }

        /* Error handling: telemetry_send() already re-initialized the UART and retried. */
        const bool sent = telemetry_send(line, length);
        if (!sent && !link_failed) {
            link_failed = true;
            message_post("ERROR UART: send failed - link re-initialized");
        } else if (sent && link_failed) {
            link_failed = false;
            message_post("UART link recovered");
        }
    }
}

/* ======================== Creation ======================== */

static bool create_task(TaskFunction_t function, const char *name, uint16_t stack_words,
                        UBaseType_t priority, TaskHandle_t *handle)
{
    return xTaskCreate(function, name, stack_words, NULL, priority, handle) == pdPASS;
}

bool create_measure_distance_task(void)
{
    return create_task(task_measure_distance, "Distance", STACK_MEASURE_DISTANCE,
                       PRIO_MEASURE_DISTANCE, &h_task_distance);
}

bool create_measure_temperature_task(void)
{
    return create_task(task_measure_temperature, "Temperature", STACK_MEASURE_TEMPERATURE,
                       PRIO_MEASURE_TEMPERATURE, &h_task_temperature);
}

bool create_alarm_task(void)
{
    return create_task(task_alarm, "Alarm", STACK_ALARM, PRIO_ALARM, &h_task_alarm);
}

bool create_blink_led_task(void)
{
    return create_task(task_blink_led, "Led", STACK_BLINK_LED, PRIO_BLINK_LED, &h_task_led);
}

bool create_print_message_task(void)
{
    return create_task(task_print_message, "Print", STACK_PRINT_MESSAGE,
                       PRIO_PRINT_MESSAGE, &h_task_print);
}

bool create_telemetry_task(void)
{
    return create_task(task_telemetry, "Telemetry", STACK_TELEMETRY,
                       PRIO_TELEMETRY, &h_task_telemetry);
}

bool create_tasks(void)
{
    const bool ok = create_blink_led_task()
                 && create_alarm_task()
                 && create_measure_distance_task()
                 && create_measure_temperature_task()
                 && create_print_message_task()
                 && create_telemetry_task();

    if (ok) {
        message_post("System started - all tasks created");
        const app_event_t boot = { APP_EVENT_BOOT, ALARM_IDLE };
        telemetry_event_post(&boot);
    }
    return ok;
}
