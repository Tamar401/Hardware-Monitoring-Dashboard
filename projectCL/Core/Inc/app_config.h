#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/*
 * Central configuration for the application layer.
 * Every tunable number lives here - nothing is hard-coded in the modules.
 */

/* ---------------- Ultrasonic distance sensor (HC-SR04) ---------------- */
#define DIST_TRIG_PORT              GPIOA
#define DIST_TRIG_PIN               GPIO_PIN_8
#define DIST_ECHO_PORT              GPIOA
#define DIST_ECHO_PIN               GPIO_PIN_9

/* The echo timer (TIM2) ticks at 1 MHz: 32 MHz / (Prescaler 31 + 1) -> 1 tick = 1 us. */
#define DIST_TRIGGER_PULSE_US       10u      /* TIMER_GAP in the guide */
#define DIST_ECHO_START_TIMEOUT_US  5000u    /* echo must rise within 5 ms of the trigger */
#define DIST_ECHO_MAX_WIDTH_US      25000u   /* ~4.3 m, beyond the sensor's range */
#define DIST_SPEED_OF_SOUND         0.0343f  /* cm per us (guide: SPEED_OF_SOUND) */
/* The echo time is the round trip (to the object and back), so the one-way
 * distance is half of (T2 - T1) * 0.0343. Set to 1.0f to use the guide's formula as-is. */
#define DIST_ROUND_TRIP_DIVISOR     2.0f
#define DIST_STUCK_LIMIT            5u       /* ECHO stuck high this many times -> re-init sensor */

/* ---------------- Temperature sensor (LM35 on ADC_IN0 / PA0) ---------------- */
#define TEMP_ADC_CHANNEL            ADC_CHANNEL_0
#define TEMP_ADC_SAMPLING_TIME      ADC_SAMPLETIME_384CYCLES
#define TEMP_VOLTAGE_SUPPLY_MV      3300.0f  /* guide: Voltage Supply */
#define TEMP_ANALOG_RANGE           4096.0f  /* guide: 2^12 */
#define TEMP_MV_PER_DEGREE          10.0f    /* LM35: 10 mV per degree */
#define TEMP_ADC_TIMEOUT_MS         10u
#define TEMP_READ_RETRIES           3u       /* error handling: retry before giving up */

/* ---------------- LED (TIM3 CH1 PWM on PA6) ---------------- */
#define LED_PWM_CHANNEL             TIM_CHANNEL_1
#define LED_PWM_FULL                2000u    /* = TIM3 Counter Period (guide) -> 100% duty */
#define LED_BLINK_FAST_MS           100u     /* hot  */
#define LED_BLINK_SLOW_MS           1000u    /* cold */

/* ---------------- Alarm rules ---------------- */
#define ALARM_DISTANCE_TRIGGER_CM   20.0f    /* object closer than this -> alarm active */
#define ALARM_DISTANCE_RELEASE_CM   22.0f    /* hysteresis: must move past this to clear */
#define ALARM_TEMP_HOT_C            35.0f
#define ALARM_TEMP_COLD_C           10.0f
#define ALARM_TEMP_HYSTERESIS_C     0.5f

/* ---------------- Timing ---------------- */
#define DIST_PERIOD_MS              100u     /* HC-SR04 needs >= 60 ms between pings */
#define TEMP_PERIOD_MS              1000u
#define TELEMETRY_PERIOD_MS         100u     /* 10 Hz to the dashboard */
#define UART_TX_TIMEOUT_MS          50u

/* ---------------- Queues / semaphores ---------------- */
#define DIST_QUEUE_LENGTH           4u
#define MESSAGE_QUEUE_LENGTH        10u
#define EVENT_QUEUE_LENGTH          8u
#define TELEMETRY_LINE_MAX          64u

/* ---------------- Tasks: priority (higher = more urgent) / stack (words) ----------------
 * task_measure_distance busy-waits on the echo pulse, so it must outrank the UART/print
 * tasks: being preempted mid-measurement would corrupt the reading.
 * Alarm/LED outrank it but only run for microseconds. */
#define PRIO_BLINK_LED              (tskIDLE_PRIORITY + 4)
#define PRIO_ALARM                  (tskIDLE_PRIORITY + 4)
#define PRIO_MEASURE_DISTANCE       (tskIDLE_PRIORITY + 3)
#define PRIO_MEASURE_TEMPERATURE    (tskIDLE_PRIORITY + 2)
#define PRIO_TELEMETRY              (tskIDLE_PRIORITY + 1)
#define PRIO_PRINT_MESSAGE          (tskIDLE_PRIORITY + 1)

#define STACK_BLINK_LED             128u
#define STACK_ALARM                 256u     /* formats messages */
#define STACK_MEASURE_DISTANCE      256u
#define STACK_MEASURE_TEMPERATURE   256u
#define STACK_TELEMETRY             384u     /* snprintf */
#define STACK_PRINT_MESSAGE         384u     /* printf */

#endif /* APP_CONFIG_H */
