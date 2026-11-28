#include "temp_sensor.h"
#include "app_config.h"

static ADC_HandleTypeDef *s_adc;

void init_temperature_sensor(ADC_HandleTypeDef *adc)
{
    s_adc = adc;   /* the ADC itself is configured by MX_ADC_Init() */
}

static bool read_once(float *out_celsius)
{
    if (HAL_ADC_Start(s_adc) != HAL_OK) {
        return false;
    }

    const bool ok = (HAL_ADC_PollForConversion(s_adc, TEMP_ADC_TIMEOUT_MS) == HAL_OK);
    const uint32_t adc_value = ok ? HAL_ADC_GetValue(s_adc) : 0u;
    HAL_ADC_Stop(s_adc);

    if (!ok) {
        return false;
    }

    /* Guide: Temperature = ADC Value * (Voltage Supply / Analog Range) / mV per degree */
    *out_celsius = (float)adc_value * (TEMP_VOLTAGE_SUPPLY_MV / TEMP_ANALOG_RANGE) / TEMP_MV_PER_DEGREE;
    return true;
}

bool get_temperature(float *out_celsius)
{
    for (uint32_t attempt = 0; attempt < TEMP_READ_RETRIES; ++attempt) {
        if (read_once(out_celsius)) {
            return true;
        }
    }
    return false;
}

bool temperature_sensor_recover(void)
{
    HAL_ADC_Stop(s_adc);
    if (HAL_ADC_DeInit(s_adc) != HAL_OK || HAL_ADC_Init(s_adc) != HAL_OK) {
        return false;
    }

    ADC_ChannelConfTypeDef channel = {0};
    channel.Channel      = TEMP_ADC_CHANNEL;
    channel.Rank         = ADC_REGULAR_RANK_1;
    channel.SamplingTime = TEMP_ADC_SAMPLING_TIME;
    return HAL_ADC_ConfigChannel(s_adc, &channel) == HAL_OK;
}
