#include <linux/errno.h>
#include <linux/fs.h>
#include <linux/uaccess.h>

#include "temp_sensor_internal.h"

long temp_sensor_ioctl(struct file *file, unsigned int command, unsigned long argument)
{
    struct temp_sensor_device *sensor = file->private_data;
    void __user *user_argument = (void __user *)argument;

    if (!sensor)
        return -ENODEV;

    if (_IOC_TYPE(command) != TEMP_SENSOR_IOC_MAGIC)
        return -ENOTTY;

    temp_sensor_stats_increment(sensor, TEMP_SENSOR_STAT_IOCTL);

    switch (command) {
    case TEMP_SENSOR_IOC_GET_CURRENT: {
        struct temp_sensor_sample sample;
        int ret;

        if (!user_argument)
            return -EFAULT;
        ret = temp_sensor_core_get_current(sensor, &sample);
        if (ret)
            return ret;
        if (copy_to_user(user_argument, &sample, sizeof(sample)))
            return -EFAULT;
        return 0;
    }
    case TEMP_SENSOR_IOC_GET_HISTORY: {
        struct temp_sensor_history history;
        int ret;

        if (!user_argument)
            return -EFAULT;
        ret = temp_sensor_core_get_history(sensor, &history);
        if (ret)
            return ret;
        if (copy_to_user(user_argument, &history, sizeof(history)))
            return -EFAULT;
        return 0;
    }
    case TEMP_SENSOR_IOC_SET_INTERVAL: {
        struct temp_sensor_interval interval;

        if (!(file->f_mode & FMODE_WRITE))
            return -EACCES;
        if (!user_argument)
            return -EFAULT;
        if (copy_from_user(&interval, user_argument, sizeof(interval)))
            return -EFAULT;
        return temp_sensor_core_set_interval(sensor, interval.interval_ms);
    }
    case TEMP_SENSOR_IOC_SET_LIMITS: {
        struct temp_sensor_limits limits;

        if (!(file->f_mode & FMODE_WRITE))
            return -EACCES;
        if (!user_argument)
            return -EFAULT;
        if (copy_from_user(&limits, user_argument, sizeof(limits)))
            return -EFAULT;
        return temp_sensor_core_set_limits(sensor, &limits);
    }
    case TEMP_SENSOR_IOC_GET_LIMITS: {
        struct temp_sensor_limits limits;
        int ret;

        if (!user_argument)
            return -EFAULT;
        ret = temp_sensor_core_get_limits(sensor, &limits);
        if (ret)
            return ret;
        if (copy_to_user(user_argument, &limits, sizeof(limits)))
            return -EFAULT;
        return 0;
    }
    case TEMP_SENSOR_IOC_GET_STATS: {
        struct temp_sensor_stats stats;
        int ret;

        if (!user_argument)
            return -EFAULT;
        ret = temp_sensor_stats_get(sensor, &stats);
        if (ret)
            return ret;
        if (copy_to_user(user_argument, &stats, sizeof(stats)))
            return -EFAULT;
        return 0;
    }
    case TEMP_SENSOR_IOC_CLEAR_HISTORY:
        if (!(file->f_mode & FMODE_WRITE))
            return -EACCES;
        return temp_sensor_core_clear_history(sensor);
    case TEMP_SENSOR_IOC_GET_STATUS: {
        struct temp_sensor_status status;
        int ret;

        if (!user_argument)
            return -EFAULT;
        ret = temp_sensor_core_get_status(sensor, &status);
        if (ret)
            return ret;
        if (copy_to_user(user_argument, &status, sizeof(status)))
            return -EFAULT;
        return 0;
    }
    default:
        return -ENOTTY;
    }
}
