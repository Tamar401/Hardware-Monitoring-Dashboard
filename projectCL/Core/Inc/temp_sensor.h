#ifndef TEMP_SENSOR_H
#define TEMP_SENSOR_H

#include "main.h"
#include <stdbool.h>

void init_temperature_sensor(ADC_HandleTypeDef *adc);

/* Reads the LM35 (retries TEMP_READ_RETRIES times). Returns false if every attempt failed. */
bool get_temperature(float *out_celsius);

/* Error handling: de-initializes and re-initializes the ADC. Returns true on success. */
bool temperature_sensor_recover(void);

#endif /* TEMP_SENSOR_H */
