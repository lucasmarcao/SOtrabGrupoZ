#include <linux/errno.h>
#include <linux/string.h>

#include "temp_sensor_internal.h"

void temp_sensor_stats_increment(struct temp_sensor_device *sensor,
                                 enum temp_sensor_stat_counter counter)
{
    if (!sensor)
        return;

    mutex_lock(&sensor->lock);
    switch (counter) {
    case TEMP_SENSOR_STAT_OPEN:
        sensor->stats.opens++;
        break;
    case TEMP_SENSOR_STAT_RELEASE:
        sensor->stats.releases++;
        break;
    case TEMP_SENSOR_STAT_READ:
        sensor->stats.reads++;
        break;
    case TEMP_SENSOR_STAT_WRITE:
        sensor->stats.writes++;
        break;
    case TEMP_SENSOR_STAT_IOCTL:
        sensor->stats.ioctls++;
        break;
    }
    mutex_unlock(&sensor->lock);
}

int temp_sensor_stats_get(struct temp_sensor_device *sensor,
                          struct temp_sensor_stats *stats)
{
    if (!sensor || !stats)
        return -EINVAL;

    if (mutex_lock_interruptible(&sensor->lock))
        return -ERESTARTSYS;
    *stats = sensor->stats;
    mutex_unlock(&sensor->lock);
    return 0;
}
