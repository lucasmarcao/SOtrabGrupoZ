#include <linux/errno.h>
#include <linux/jiffies.h>
#include <linux/kernel.h>
#include <linux/random.h>
#include <linux/string.h>
#include <linux/timekeeping.h>

#include "temp_sensor_internal.h"

static void temp_sensor_record_sample_locked(struct temp_sensor_device *sensor)
{
    __u32 range = TEMP_SENSOR_SIM_MAX_MC - TEMP_SENSOR_SIM_MIN_MC + 1U;
    __s32 temperature = TEMP_SENSOR_SIM_MIN_MC + (get_random_u32() % range);
    struct temp_sensor_sample sample;

    sample.timestamp_ns = ktime_get_ns();
    sample.temperature_mc = temperature;
    sample.sequence = ++sensor->sequence;

    sensor->current_sample = sample;
    sensor->history[sensor->history_head] = sample;
    sensor->history_head = (sensor->history_head + 1U) % TEMP_SENSOR_HISTORY_SIZE;

    if (sensor->history_count < TEMP_SENSOR_HISTORY_SIZE)
        sensor->history_count++;

    sensor->stats.samples++;

    sensor->alert_active = (temperature < sensor->min_mc ||
                             temperature > sensor->max_mc);
    if (sensor->alert_active) {
        sensor->stats.alerts++;
        pr_warn_ratelimited("temp_sensor: ALERTA - temperatura %d mC fora dos limites [%d, %d] mC\n",
                            temperature, sensor->min_mc, sensor->max_mc);
    }
}

static void temp_sensor_sample_work(struct work_struct *work)
{
    struct temp_sensor_device *sensor =
        container_of(to_delayed_work(work), struct temp_sensor_device, sample_work);
    __u32 next_interval;
    bool should_reschedule;

    mutex_lock(&sensor->lock);
    should_reschedule = sensor->running;
    if (should_reschedule)
        temp_sensor_record_sample_locked(sensor);
    next_interval = sensor->interval_ms;
    mutex_unlock(&sensor->lock);

    if (should_reschedule)
        schedule_delayed_work(&sensor->sample_work,
                              msecs_to_jiffies(next_interval));
}

int temp_sensor_core_init(struct temp_sensor_device *sensor)
{
    if (!sensor)
        return -EINVAL;

    memset(sensor, 0, sizeof(*sensor));
    mutex_init(&sensor->lock);
    INIT_DELAYED_WORK(&sensor->sample_work, temp_sensor_sample_work);

    sensor->interval_ms = TEMP_SENSOR_DEFAULT_INTERVAL;
    sensor->min_mc = TEMP_SENSOR_DEFAULT_MIN_MC;
    sensor->max_mc = TEMP_SENSOR_DEFAULT_MAX_MC;
    sensor->running = true;

    /* Gera uma primeira leitura para que GET_CURRENT funcione imediatamente. */
    mutex_lock(&sensor->lock);
    temp_sensor_record_sample_locked(sensor);
    mutex_unlock(&sensor->lock);

    schedule_delayed_work(&sensor->sample_work,
                          msecs_to_jiffies(sensor->interval_ms));
    return 0;
}

void temp_sensor_core_exit(struct temp_sensor_device *sensor)
{
    if (!sensor)
        return;

    mutex_lock(&sensor->lock);
    sensor->running = false;
    mutex_unlock(&sensor->lock);

    cancel_delayed_work_sync(&sensor->sample_work);
}

int temp_sensor_core_set_interval(struct temp_sensor_device *sensor, __u32 interval_ms)
{
    if (!sensor)
        return -EINVAL;
    if (interval_ms < TEMP_SENSOR_INTERVAL_MIN_MS ||
        interval_ms > TEMP_SENSOR_INTERVAL_MAX_MS)
        return -EINVAL;

    if (mutex_lock_interruptible(&sensor->lock))
        return -ERESTARTSYS;
    if (!sensor->running) {
        mutex_unlock(&sensor->lock);
        return -ENODEV;
    }
    sensor->interval_ms = interval_ms;
    mod_delayed_work(system_wq, &sensor->sample_work,
                     msecs_to_jiffies(interval_ms));
    mutex_unlock(&sensor->lock);
    return 0;
}

int temp_sensor_core_set_limits(struct temp_sensor_device *sensor,
                                const struct temp_sensor_limits *limits)
{
    if (!sensor || !limits ||
        limits->min_mc < TEMP_SENSOR_VALID_MIN_MC ||
        limits->max_mc > TEMP_SENSOR_VALID_MAX_MC ||
        limits->min_mc >= limits->max_mc)
        return -EINVAL;

    if (mutex_lock_interruptible(&sensor->lock))
        return -ERESTARTSYS;
    if (!sensor->running) {
        mutex_unlock(&sensor->lock);
        return -ENODEV;
    }
    sensor->min_mc = limits->min_mc;
    sensor->max_mc = limits->max_mc;
    sensor->alert_active = (sensor->current_sample.temperature_mc < sensor->min_mc ||
                            sensor->current_sample.temperature_mc > sensor->max_mc);
    mutex_unlock(&sensor->lock);
    return 0;
}

int temp_sensor_core_get_current(struct temp_sensor_device *sensor,
                                 struct temp_sensor_sample *sample)
{
    if (!sensor || !sample)
        return -EINVAL;

    if (mutex_lock_interruptible(&sensor->lock))
        return -ERESTARTSYS;
    *sample = sensor->current_sample;
    mutex_unlock(&sensor->lock);
    return 0;
}

int temp_sensor_core_get_history(struct temp_sensor_device *sensor,
                                 struct temp_sensor_history *history)
{
    __u32 i;
    __u32 oldest;

    if (!sensor || !history)
        return -EINVAL;

    memset(history, 0, sizeof(*history));
    if (mutex_lock_interruptible(&sensor->lock))
        return -ERESTARTSYS;
    history->count = sensor->history_count;
    oldest = (sensor->history_head + TEMP_SENSOR_HISTORY_SIZE -
              sensor->history_count) % TEMP_SENSOR_HISTORY_SIZE;

    for (i = 0; i < sensor->history_count; i++) {
        __u32 index = (oldest + i) % TEMP_SENSOR_HISTORY_SIZE;
        history->samples[i] = sensor->history[index];
    }
    mutex_unlock(&sensor->lock);
    return 0;
}

int temp_sensor_core_get_limits(struct temp_sensor_device *sensor,
                                struct temp_sensor_limits *limits)
{
    if (!sensor || !limits)
        return -EINVAL;

    if (mutex_lock_interruptible(&sensor->lock))
        return -ERESTARTSYS;
    limits->min_mc = sensor->min_mc;
    limits->max_mc = sensor->max_mc;
    mutex_unlock(&sensor->lock);
    return 0;
}

int temp_sensor_core_get_status(struct temp_sensor_device *sensor,
                                struct temp_sensor_status *status)
{
    if (!sensor || !status)
        return -EINVAL;

    memset(status, 0, sizeof(*status));
    if (mutex_lock_interruptible(&sensor->lock))
        return -ERESTARTSYS;
    status->current_sample = sensor->current_sample;
    status->limits.min_mc = sensor->min_mc;
    status->limits.max_mc = sensor->max_mc;
    status->interval_ms = sensor->interval_ms;
    status->history_count = sensor->history_count;
    status->alert_active = sensor->alert_active ? 1U : 0U;
    status->running = sensor->running ? 1U : 0U;
    mutex_unlock(&sensor->lock);
    return 0;
}

int temp_sensor_core_clear_history(struct temp_sensor_device *sensor)
{
    if (!sensor)
        return -EINVAL;

    if (mutex_lock_interruptible(&sensor->lock))
        return -ERESTARTSYS;
    if (!sensor->running) {
        mutex_unlock(&sensor->lock);
        return -ENODEV;
    }
    memset(sensor->history, 0, sizeof(sensor->history));
    sensor->history_head = 0;
    sensor->history_count = 0;
    mutex_unlock(&sensor->lock);
    return 0;
}

static int temp_sensor_set_single_limit(struct temp_sensor_device *sensor,
                                        bool set_minimum, __s32 value)
{
    if (!sensor)
        return -EINVAL;
    if (value < TEMP_SENSOR_VALID_MIN_MC || value > TEMP_SENSOR_VALID_MAX_MC)
        return -EINVAL;

    if (mutex_lock_interruptible(&sensor->lock))
        return -ERESTARTSYS;
    if (!sensor->running) {
        mutex_unlock(&sensor->lock);
        return -ENODEV;
    }
    if ((set_minimum && value >= sensor->max_mc) ||
        (!set_minimum && value <= sensor->min_mc)) {
        mutex_unlock(&sensor->lock);
        return -EINVAL;
    }

    if (set_minimum)
        sensor->min_mc = value;
    else
        sensor->max_mc = value;

    sensor->alert_active = (sensor->current_sample.temperature_mc < sensor->min_mc ||
                            sensor->current_sample.temperature_mc > sensor->max_mc);
    mutex_unlock(&sensor->lock);
    return 0;
}

int temp_sensor_core_apply_command(struct temp_sensor_device *sensor, char *command)
{
    char *value;
    int ret;

    if (!sensor || !command)
        return -EINVAL;

    command = strim(command);
    if (!*command)
        return -EINVAL;

    if (str_has_prefix(command, "interval_ms=")) {
        __u32 interval;

        value = strim(command + sizeof("interval_ms=") - 1);
        if (!*value)
            return -EINVAL;
        ret = kstrtou32(value, 10, &interval);
        if (ret)
            return ret;
        return temp_sensor_core_set_interval(sensor, interval);
    }

    if (str_has_prefix(command, "limits=")) {
        struct temp_sensor_limits limits;
        char *minimum;
        char *maximum;

        value = command + sizeof("limits=") - 1;
        minimum = strsep(&value, ",");
        if (!minimum || !value)
            return -EINVAL;
        maximum = strim(value);
        minimum = strim(minimum);
        if (!*minimum || !*maximum)
            return -EINVAL;

        ret = kstrtoint(minimum, 10, &limits.min_mc);
        if (ret)
            return ret;
        ret = kstrtoint(maximum, 10, &limits.max_mc);
        if (ret)
            return ret;
        return temp_sensor_core_set_limits(sensor, &limits);
    }

    if (str_has_prefix(command, "min_mc=")) {
        __s32 minimum;

        value = strim(command + sizeof("min_mc=") - 1);
        if (!*value)
            return -EINVAL;
        ret = kstrtoint(value, 10, &minimum);
        if (ret)
            return ret;
        return temp_sensor_set_single_limit(sensor, true, minimum);
    }

    if (str_has_prefix(command, "max_mc=")) {
        __s32 maximum;

        value = strim(command + sizeof("max_mc=") - 1);
        if (!*value)
            return -EINVAL;
        ret = kstrtoint(value, 10, &maximum);
        if (ret)
            return ret;
        return temp_sensor_set_single_limit(sensor, false, maximum);
    }

    return -EINVAL;
}

int temp_sensor_core_format_status(struct temp_sensor_device *sensor,
                                   char *buffer, size_t capacity)
{
    struct temp_sensor_status status;
    struct temp_sensor_stats stats;
    int written;
    int ret;

    if (!sensor || !buffer || capacity == 0)
        return -EINVAL;

    ret = temp_sensor_core_get_status(sensor, &status);
    if (ret)
        return ret;
    ret = temp_sensor_stats_get(sensor, &stats);
    if (ret)
        return ret;

    written = snprintf(buffer, capacity,
                       "current_mc=%d\n"
                       "sequence=%u\n"
                       "interval_ms=%u\n"
                       "min_mc=%d\n"
                       "max_mc=%d\n"
                       "alert_active=%u\n"
                       "running=%u\n"
                       "history_count=%u\n"
                       "stats.opens=%llu\n"
                       "stats.releases=%llu\n"
                       "stats.reads=%llu\n"
                       "stats.writes=%llu\n"
                       "stats.ioctls=%llu\n"
                       "stats.samples=%llu\n"
                       "stats.alerts=%llu\n",
                       status.current_sample.temperature_mc,
                       status.current_sample.sequence,
                       status.interval_ms,
                       status.limits.min_mc,
                       status.limits.max_mc,
                       status.alert_active,
                       status.running,
                       status.history_count,
                       (unsigned long long)stats.opens,
                       (unsigned long long)stats.releases,
                       (unsigned long long)stats.reads,
                       (unsigned long long)stats.writes,
                       (unsigned long long)stats.ioctls,
                       (unsigned long long)stats.samples,
                       (unsigned long long)stats.alerts);
    if (written < 0 || (size_t)written >= capacity)
        return -ENOSPC;
    return written;
}
