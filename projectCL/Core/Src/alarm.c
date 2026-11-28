#include "alarm.h"
#include "app_config.h"
#include "led.h"
#include "sync_manager.h"

void init_alarm(TIM_HandleTypeDef *led_pwm_timer)
{
    init_led(led_pwm_timer);
}

static bool is_object_close(alarm_state_t previous, sensor_reading_t distance_cm)
{
    if (!distance_cm.valid || distance_cm.value <= 0.0f) {
        return false;
    }

    /* Once active, stay active until the object moves past the release distance. */
    const float limit = (previous != ALARM_IDLE) ? ALARM_DISTANCE_RELEASE_CM
                                                 : ALARM_DISTANCE_TRIGGER_CM;
    return distance_cm.value < limit;
}

alarm_state_t alarm_evaluate(alarm_state_t previous,
                             sensor_reading_t distance_cm,
                             sensor_reading_t temperature_c)
{
    if (!is_object_close(previous, distance_cm)) {
        return ALARM_IDLE;
    }

    if (!temperature_c.valid) {
        return ALARM_NORMAL;
    }

    const float hot_limit = (previous == ALARM_HOT)
                          ? ALARM_TEMP_HOT_C - ALARM_TEMP_HYSTERESIS_C
                          : ALARM_TEMP_HOT_C;
    const float cold_limit = (previous == ALARM_COLD)
                           ? ALARM_TEMP_COLD_C + ALARM_TEMP_HYSTERESIS_C
                           : ALARM_TEMP_COLD_C;

    if (temperature_c.value > hot_limit) {
        return ALARM_HOT;
    }
    if (temperature_c.value < cold_limit) {
        return ALARM_COLD;
    }
    return ALARM_NORMAL;
}

LedCommand_t alarm_led_command(alarm_state_t state)
{
    LedCommand_t command = { LED_STATE_OFF, 0u };

    switch (state) {
    case ALARM_NORMAL:                       /* OK  - steady on */
        command.state = LED_STATE_ON;
        break;
    case ALARM_HOT:                          /* hot - fast blink */
        command.state = LED_STATE_BLINK;
        command.blink_delay_ms = LED_BLINK_FAST_MS;
        break;
    case ALARM_COLD:                         /* cold - slow blink */
        command.state = LED_STATE_BLINK;
        command.blink_delay_ms = LED_BLINK_SLOW_MS;
        break;
    case ALARM_IDLE:
    default:
        break;
    }
    return command;
}

void alarm_temperature(alarm_state_t state)
{
    const LedCommand_t command = alarm_led_command(state);
    led_command_send(&command);
}

const char *alarm_state_name(alarm_state_t state)
{
    switch (state) {
    case ALARM_IDLE:   return "IDLE";
    case ALARM_NORMAL: return "NORMAL";
    case ALARM_HOT:    return "HOT";
    case ALARM_COLD:   return "COLD";
    default:           return "UNKNOWN";
    }
}
