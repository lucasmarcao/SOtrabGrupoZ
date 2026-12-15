#include <linux/errno.h>
#include <linux/fs.h>
#include <linux/kernel.h>
#include <linux/uaccess.h>
#include <linux/string.h>

#include "temp_sensor_internal.h"

#define TEMP_SENSOR_PROC_TEXT_MAX 128

static ssize_t temp_sensor_proc_read(struct file *file, char __user *user_buffer,
                                     size_t count, loff_t *position)
{
    char buffer[512];
    int length;
    ssize_t ret;

    (void)file;
    if (!position || *position < 0)
        return -EINVAL;
    if (count == 0)
        return 0;
    if (!user_buffer)
        return -EFAULT;

    length = temp_sensor_core_format_status(&temp_sensor, buffer, sizeof(buffer));
    if (length < 0)
        return length;

    ret = simple_read_from_buffer(user_buffer, count, position, buffer, length);
    if (ret > 0)
        temp_sensor_stats_increment(&temp_sensor, TEMP_SENSOR_STAT_READ);
    return ret;
}

static ssize_t temp_sensor_proc_write(struct file *file, const char __user *user_buffer,
                                      size_t count, loff_t *position)
{
    char command[TEMP_SENSOR_PROC_TEXT_MAX];
    int ret;

    (void)file;
    (void)position;
    if (count == 0)
        return 0;
    if (!user_buffer)
        return -EFAULT;
    if (count >= sizeof(command))
        return -E2BIG;
    if (copy_from_user(command, user_buffer, count))
        return -EFAULT;
    if (memchr(command, '\0', count) != NULL)
        return -EINVAL;

    command[count] = '\0';
    ret = temp_sensor_core_apply_command(&temp_sensor, command);
    if (ret)
        return ret;

    temp_sensor_stats_increment(&temp_sensor, TEMP_SENSOR_STAT_WRITE);
    return count;
}

static const struct proc_ops temp_sensor_proc_ops = {
    .proc_read = temp_sensor_proc_read,
    .proc_write = temp_sensor_proc_write,
    .proc_lseek = default_llseek,
};

int temp_sensor_proc_init(struct temp_sensor_device *sensor)
{
    sensor->proc_entry = proc_create(TEMP_SENSOR_PROC_NAME, 0644, NULL,
                                     &temp_sensor_proc_ops);
    if (!sensor->proc_entry)
        return -ENOMEM;
    return 0;
}

void temp_sensor_proc_exit(struct temp_sensor_device *sensor)
{
    if (sensor->proc_entry) {
        proc_remove(sensor->proc_entry);
        sensor->proc_entry = NULL;
    }
}
