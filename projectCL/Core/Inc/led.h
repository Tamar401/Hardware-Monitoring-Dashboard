#ifndef LED_H
#define LED_H

#include "main.h"

/* Starts PWM on TIM3 CH1 with the LED off. */
void init_led(TIM_HandleTypeDef *pwm_timer);

void led_on(void);                     /* 100% duty */
void led_off(void);                    /* 0% duty   */
void led_pwm(uint16_t pulseWidth);     /* 0..LED_PWM_FULL */

/* Blinking (led_blink in the guide) is done by task_blink_led: it alternates
 * led_on()/led_off() every LedCommand_t.blink_delay_ms while waiting on its queue,
 * so a new command takes effect immediately instead of after a full blink. */

#endif /* LED_H */
