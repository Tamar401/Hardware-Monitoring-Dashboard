#ifndef DISTANCE_SENSOR_H
#define DISTANCE_SENSOR_H

#include "main.h"

typedef enum {
    DISTANCE_OK = 0,
    DISTANCE_NO_ECHO,      /* nothing in range - normal when no object is near */
    DISTANCE_ECHO_STUCK    /* ECHO line was already high - wiring/sensor problem */
} distance_status_t;

/* sensor_timer: free-running 16-bit timer ticking at 1 MHz (TIM2). */
void init_distance_sensor(TIM_HandleTypeDef *sensor_timer);

/* One HC-SR04 measurement (blocks up to ~30 ms). Writes *out_cm only on DISTANCE_OK. */
distance_status_t read_distance(float *out_cm);

/* Error handling: restarts the timer and drives TRIG low. */
void distance_sensor_recover(void);

#endif /* DISTANCE_SENSOR_H */
