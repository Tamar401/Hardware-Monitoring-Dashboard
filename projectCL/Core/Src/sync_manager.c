#include "sync_manager.h"
#include "task.h"
#include "app_config.h"
#include <stdarg.h>
#include <stdio.h>

/* Queues */
static QueueHandle_t queueMeasuredDistances;
static QueueHandle_t queueLedCommands;
static QueueHandle_t queueMessages;
static QueueHandle_t queueTelemetryEvents;

/* Mutexes / semaphores */
static SemaphoreHandle_t tempMutex;
static SemaphoreHandle_t distanceMutex;
static SemaphoreHandle_t msgSemaphore;

/* Shared data */
static sensor_reading_t global_temperature;   /* guarded by tempMutex     */
static sensor_reading_t global_distance;      /* guarded by distanceMutex */
static alarm_state_t    global_alarm;         /* guarded by distanceMutex */

static volatile uint32_t s_dropped_messages;

bool init_sync_objects(void)
{
    queueMeasuredDistances = xQueueCreate(DIST_QUEUE_LENGTH, sizeof(sensor_reading_t));
    queueLedCommands       = xQueueCreate(1, sizeof(LedCommand_t));
    queueMessages          = xQueueCreate(MESSAGE_QUEUE_LENGTH, sizeof(Message_t));
    queueTelemetryEvents   = xQueueCreate(EVENT_QUEUE_LENGTH, sizeof(app_event_t));

    tempMutex     = xSemaphoreCreateMutex();
    distanceMutex = xSemaphoreCreateMutex();
    msgSemaphore  = xSemaphoreCreateCounting(MESSAGE_QUEUE_LENGTH, 0);

    global_temperature.valid = false;
    global_distance.valid    = false;
    global_alarm             = ALARM_IDLE;

    return queueMeasuredDistances && queueLedCommands && queueMessages && queueTelemetryEvents
        && tempMutex && distanceMutex && msgSemaphore;
}

/* ---------------- queueMeasuredDistances ---------------- */

bool distance_queue_send(const sensor_reading_t *reading)
{
    return xQueueSend(queueMeasuredDistances, reading, 0) == pdPASS;
}

bool distance_queue_receive(sensor_reading_t *reading, TickType_t timeout)
{
    return xQueueReceive(queueMeasuredDistances, reading, timeout) == pdPASS;
}

/* ---------------- queueLedCommands ---------------- */

void led_command_send(const LedCommand_t *command)
{
    /* Length-1 mailbox: an unread older command is replaced by the newest one. */
    xQueueOverwrite(queueLedCommands, command);
}

bool led_command_receive(LedCommand_t *command, TickType_t timeout)
{
    return xQueueReceive(queueLedCommands, command, timeout) == pdPASS;
}

/* ---------------- queueMessages + msgSemaphore ---------------- */

void message_post(const char *format, ...)
{
    Message_t message;
    message.time_ms = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);

    va_list args;
    va_start(args, format);
    vsnprintf(message.text, sizeof(message.text), format, args);
    va_end(args);

    /* Signal the semaphore only if the message really entered the queue,
     * so the semaphore count always equals the number of queued messages. */
    if (xQueueSend(queueMessages, &message, 0) == pdPASS) {
        xSemaphoreGive(msgSemaphore);
    } else {
        s_dropped_messages++;   /* queue full - reported by task_print_message */
    }
}

bool message_receive(Message_t *message)
{
    if (xSemaphoreTake(msgSemaphore, portMAX_DELAY) != pdTRUE) {
        return false;
    }
    return xQueueReceive(queueMessages, message, 0) == pdPASS;
}

uint32_t message_take_dropped_count(void)
{
    taskENTER_CRITICAL();
    const uint32_t dropped = s_dropped_messages;
    s_dropped_messages = 0;
    taskEXIT_CRITICAL();
    return dropped;
}

/* ---------------- queueTelemetryEvents ---------------- */

void telemetry_event_post(const app_event_t *event)
{
    /* If full, the next periodic sample still carries the current state. */
    (void)xQueueSend(queueTelemetryEvents, event, 0);
}

bool telemetry_event_receive(app_event_t *event, TickType_t timeout)
{
    return xQueueReceive(queueTelemetryEvents, event, timeout) == pdPASS;
}

/* ---------------- tempMutex ---------------- */

void temperature_lock(void)   { xSemaphoreTake(tempMutex, portMAX_DELAY); }
void temperature_unlock(void) { xSemaphoreGive(tempMutex); }

void shared_set_temperature(sensor_reading_t temperature_c)
{
    temperature_lock();
    global_temperature = temperature_c;
    temperature_unlock();
}

sensor_reading_t shared_get_temperature(void)
{
    temperature_lock();
    const sensor_reading_t value = global_temperature;
    temperature_unlock();
    return value;
}

/* ---------------- distanceMutex ---------------- */

static void distance_lock(void)   { xSemaphoreTake(distanceMutex, portMAX_DELAY); }
static void distance_unlock(void) { xSemaphoreGive(distanceMutex); }

void shared_set_distance(sensor_reading_t distance_cm)
{
    distance_lock();
    global_distance = distance_cm;
    distance_unlock();
}

void shared_set_alarm(alarm_state_t state)
{
    distance_lock();
    global_alarm = state;
    distance_unlock();
}

system_snapshot_t shared_get_snapshot(void)
{
    system_snapshot_t snapshot;

    distance_lock();
    snapshot.distance_cm = global_distance;
    snapshot.alarm       = global_alarm;
    distance_unlock();

    snapshot.temperature_c = shared_get_temperature();   /* never holds both mutexes at once */
    return snapshot;
}
