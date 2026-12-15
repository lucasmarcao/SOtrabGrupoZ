#ifndef TEMP_SENSOR_COMMANDS_H
#define TEMP_SENSOR_COMMANDS_H

#define TEMP_SENSOR_DEVICE_NAME       "temp_sensor"
#define TEMP_SENSOR_CLASS_NAME        "temp_sensor_class"
#define TEMP_SENSOR_PROC_NAME         "temp_sensor"
#define TEMP_SENSOR_DEVICE_PATH       "/dev/temp_sensor"

#define TEMP_SENSOR_HISTORY_SIZE      32U

#define TEMP_SENSOR_INTERVAL_MIN_MS   100U
#define TEMP_SENSOR_INTERVAL_MAX_MS   60000U
#define TEMP_SENSOR_DEFAULT_INTERVAL  1000U

/* Faixa aceita para limites configurados pelo usuario (em miligraus Celsius). */
#define TEMP_SENSOR_VALID_MIN_MC      (-40000)
#define TEMP_SENSOR_VALID_MAX_MC      125000

/* Faixa usada pelo gerador do sensor virtual: 15,000 C ate 40,000 C. */
#define TEMP_SENSOR_SIM_MIN_MC        15000
#define TEMP_SENSOR_SIM_MAX_MC        40000

#define TEMP_SENSOR_DEFAULT_MIN_MC    18000
#define TEMP_SENSOR_DEFAULT_MAX_MC    35000

#endif
