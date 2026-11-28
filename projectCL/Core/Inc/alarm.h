#ifndef ALARM_H
#define ALARM_H

#include "main.h"
#include "app_types.h"

/* Initializes the alarm system (= the LED). */
void init_alarm(TIM_HandleTypeDef *led_pwm_timer);

/*
 * Decides the alarm state. Pure logic - no RTOS / HAL calls.
 *   no valid reading, or object farther than the trigger distance -> IDLE
 *   object close and temperature > HOT                            -> HOT
 *   object close and temperature < COLD                           -> COLD
 *   object close otherwise (or temperature unknown)               -> NORMAL
 * Both thresholds use hysteresis so the state doesn't flicker on the boundary.
 */
alarm_state_t alarm_evaluate(alarm_state_t previous,
                             sensor_reading_t distance_cm,
                             sensor_reading_t temperature_c);

/* The LED request matching a state (pure). */
LedCommand_t alarm_led_command(alarm_state_t state);

/* Activates the alarm for a state: sends the LED request to task_blink_led. */
void alarm_temperature(alarm_state_t state);

const char *alarm_state_name(alarm_state_t state);

#endif /* ALARM_H */
