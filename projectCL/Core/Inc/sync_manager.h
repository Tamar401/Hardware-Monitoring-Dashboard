#ifndef SYNC_MANAGER_H
#define SYNC_MANAGER_H

#include <stdbool.h>
#include "FreeRTOS.h"
#include "queue.h"
#include "semphr.h"
#include "app_types.h"

/*
 * Module for the synchronization objects and queues (guide: "מודול לניהול אמצעי הסינכרון והתורים").
 *
 * Queues
 *   queueMeasuredDistances : task_measure_distance -> task_alarm        (sensor_reading_t)
 *   queueLedCommands       : task_alarm            -> task_blink_led    (LedCommand_t, length 1, newest wins)
 *   queueMessages          : any task              -> task_print_message (Message_t, with timestamp)
 *   queueTelemetryEvents   : any task              -> task_telemetry    (app_event_t)
 *
 * Mutex / semaphores
 *   tempMutex     : protects the shared temperature
 *   distanceMutex : protects the shared distance + alarm state
 *   msgSemaphore  : counting semaphore - "a new message is waiting in queueMessages"
 *
 * The objects are private; tasks use the functions below (lock/unlock, send/receive).
 */

bool init_sync_objects(void);

/* ---- queueMeasuredDistances ---- */
bool distance_queue_send(const sensor_reading_t *reading);                    /* never blocks */
bool distance_queue_receive(sensor_reading_t *reading, TickType_t timeout);

/* ---- queueLedCommands ---- */
void led_command_send(const LedCommand_t *command);                          /* overwrites  */
bool led_command_receive(LedCommand_t *command, TickType_t timeout);

/* ---- queueMessages + msgSemaphore ---- */
void message_post(const char *format, ...) __attribute__((format(printf, 1, 2)));
bool message_receive(Message_t *message);                                    /* blocks      */
uint32_t message_take_dropped_count(void);                                   /* "queue full" events */

/* ---- queueTelemetryEvents ---- */
void telemetry_event_post(const app_event_t *event);                         /* never blocks */
bool telemetry_event_receive(app_event_t *event, TickType_t timeout);

/* ---- tempMutex: shared temperature ---- */
void temperature_lock(void);
void temperature_unlock(void);
void shared_set_temperature(sensor_reading_t temperature_c);
sensor_reading_t shared_get_temperature(void);

/* ---- distanceMutex: shared distance + alarm state ---- */
void shared_set_distance(sensor_reading_t distance_cm);
void shared_set_alarm(alarm_state_t state);

/* All shared data at once (for telemetry). */
system_snapshot_t shared_get_snapshot(void);

#endif /* SYNC_MANAGER_H */
