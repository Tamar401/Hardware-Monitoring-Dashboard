#include "distance_sensor.h"
#include "app_config.h"

static TIM_HandleTypeDef *s_timer;

static inline uint16_t timer_now(void)
{
    return (uint16_t)__HAL_TIM_GET_COUNTER(s_timer);
}

/* uint16_t subtraction handles counter wrap-around (period 0xFFFF). */
static inline uint16_t elapsed_us(uint16_t since)
{
    return (uint16_t)(timer_now() - since);
}

static inline int echo_high(void)
{
    return HAL_GPIO_ReadPin(DIST_ECHO_PORT, DIST_ECHO_PIN) == GPIO_PIN_SET;
}

void init_distance_sensor(TIM_HandleTypeDef *sensor_timer)
{
    s_timer = sensor_timer;
    HAL_TIM_Base_Start(s_timer);                                        /* timer init */
    HAL_GPIO_WritePin(DIST_TRIG_PORT, DIST_TRIG_PIN, GPIO_PIN_RESET);   /* TRIG low   */
}

void distance_sensor_recover(void)
{
    HAL_GPIO_WritePin(DIST_TRIG_PORT, DIST_TRIG_PIN, GPIO_PIN_RESET);
    HAL_TIM_Base_Stop(s_timer);
    __HAL_TIM_SET_COUNTER(s_timer, 0);
    HAL_TIM_Base_Start(s_timer);
}

distance_status_t read_distance(float *out_cm)
{
    /* A previous echo still in progress would corrupt this measurement. */
    if (echo_high()) {
        return DISTANCE_ECHO_STUCK;
    }

    /* 1. TRIG high for 10 us */
    HAL_GPIO_WritePin(DIST_TRIG_PORT, DIST_TRIG_PIN, GPIO_PIN_SET);
    uint16_t t = timer_now();
    while (elapsed_us(t) < DIST_TRIGGER_PULSE_US) { }
    HAL_GPIO_WritePin(DIST_TRIG_PORT, DIST_TRIG_PIN, GPIO_PIN_RESET);

    /* 2. Wait for ECHO to go high (the wave was sent) - with timeout */
    t = timer_now();
    while (!echo_high()) {
        if (elapsed_us(t) > DIST_ECHO_START_TIMEOUT_US) {
            return DISTANCE_NO_ECHO;
        }
    }

    /* 3. T1 = start of the echo pulse */
    const uint16_t time_start = timer_now();

    /* 4. Wait for ECHO to go low (the echo returned) - with timeout */
    while (echo_high()) {
        if (elapsed_us(time_start) > DIST_ECHO_MAX_WIDTH_US) {
            return DISTANCE_NO_ECHO;   /* out of range */
        }
    }

    /* 5. T2 - T1 in microseconds -> distance */
    const uint16_t time_us = elapsed_us(time_start);
    *out_cm = (float)time_us * DIST_SPEED_OF_SOUND / DIST_ROUND_TRIP_DIVISOR;
    return DISTANCE_OK;
}
