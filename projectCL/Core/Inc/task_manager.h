#ifndef TASK_MANAGER_H
#define TASK_MANAGER_H

#include <stdbool.h>

/* Task-management module (guide: "מודול לניהול המשימות").
 * Prerequisite: init_sync_objects() and the init_* functions of the sensors/alarm/telemetry.
 * Each create_* returns false if the task could not be created (FreeRTOS heap too small). */

bool create_tasks(void);   /* creates all tasks below */

bool create_measure_distance_task(void);
bool create_measure_temperature_task(void);
bool create_alarm_task(void);
bool create_blink_led_task(void);
bool create_print_message_task(void);
bool create_telemetry_task(void);

/* Task functions */
void task_measure_distance(void *args);
void task_measure_temperature(void *args);
void task_alarm(void *args);
void task_blink_led(void *args);
void task_print_message(void *args);
void task_telemetry(void *args);

#endif /* TASK_MANAGER_H */
