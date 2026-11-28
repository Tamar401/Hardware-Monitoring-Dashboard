#include "led.h"
#include "app_config.h"

static TIM_HandleTypeDef *s_timer;

void init_led(TIM_HandleTypeDef *pwm_timer)
{
    s_timer = pwm_timer;
    __HAL_TIM_SET_COMPARE(s_timer, LED_PWM_CHANNEL, 0u);
    if (HAL_TIM_PWM_Start(s_timer, LED_PWM_CHANNEL) != HAL_OK) {
        Error_Handler();
    }
}

void led_pwm(uint16_t pulseWidth)
{
    if (pulseWidth > LED_PWM_FULL) {
        pulseWidth = LED_PWM_FULL;
    }
    /* Only the compare register changes - no need to reconfigure/restart the channel
     * (the guide's turn_on_pwm() reconfigured it on every call). */
    __HAL_TIM_SET_COMPARE(s_timer, LED_PWM_CHANNEL, pulseWidth);
}

void led_on(void)
{
    led_pwm(LED_PWM_FULL);
}

void led_off(void)
{
    led_pwm(0u);
}
