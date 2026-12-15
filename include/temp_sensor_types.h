#ifndef TEMP_SENSOR_TYPES_H
#define TEMP_SENSOR_TYPES_H

#include <linux/types.h>
#include "temp_sensor_commands.h"

/* Todos os valores de temperatura sao expressos em miligraus Celsius. */
struct temp_sensor_sample {
    __u64 timestamp_ns;
    __s32 temperature_mc;
    __u32 sequence;
};

struct temp_sensor_interval {
    __u32 interval_ms;
};

struct temp_sensor_limits {
    __s32 min_mc;
    __s32 max_mc;
};

struct temp_sensor_history {
    __u32 count;
    struct temp_sensor_sample samples[TEMP_SENSOR_HISTORY_SIZE];
};

struct temp_sensor_stats {
    __u64 opens;
    __u64 releases;
    __u64 reads;
    __u64 writes;
    __u64 ioctls;
    __u64 samples;
    __u64 alerts;
};

struct temp_sensor_status {
    struct temp_sensor_sample current_sample;
    struct temp_sensor_limits limits;
    __u32 interval_ms;
    __u32 history_count;
    __u32 alert_active;
    __u32 running;
};

#endif
