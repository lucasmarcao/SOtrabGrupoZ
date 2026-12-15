#include <linux/errno.h>
#include <linux/fs.h>
#include <linux/kernel.h>
#include <linux/uaccess.h>
#include <linux/string.h>

#include "temp_sensor_internal.h"

#define TEMP_SENSOR_TEXT_MAX 128

static int temp_sensor_open(struct inode *inode, struct file *file)
{
    struct temp_sensor_device *sensor =
        container_of(inode->i_cdev, struct temp_sensor_device, cdev);

    file->private_data = sensor;
    temp_sensor_stats_increment(sensor, TEMP_SENSOR_STAT_OPEN);
    return 0;
}

static int temp_sensor_release(struct inode *inode, struct file *file)
{
    struct temp_sensor_device *sensor = file->private_data;

    (void)inode;
    if (sensor)
        temp_sensor_stats_increment(sensor, TEMP_SENSOR_STAT_RELEASE);
    return 0;
}

static ssize_t temp_sensor_read(struct file *file, char __user *user_buffer,
                                size_t count, loff_t *position)
{
    struct temp_sensor_device *sensor = file->private_data;
    char buffer[512];
    int length;
    ssize_t ret;

    if (!sensor)
        return -ENODEV;
    if (!position || *position < 0)
        return -EINVAL;
    if (count == 0)
        return 0;
    if (!user_buffer)
        return -EFAULT;

    length = temp_sensor_core_format_status(sensor, buffer, sizeof(buffer));
    if (length < 0)
        return length;

    ret = simple_read_from_buffer(user_buffer, count, position, buffer, length);
    if (ret > 0)
        temp_sensor_stats_increment(sensor, TEMP_SENSOR_STAT_READ);
    return ret;
}

static ssize_t temp_sensor_write(struct file *file, const char __user *user_buffer,
                                 size_t count, loff_t *position)
{
    struct temp_sensor_device *sensor = file->private_data;
    char command[TEMP_SENSOR_TEXT_MAX];
    int ret;

    (void)position;
    if (!sensor)
        return -ENODEV;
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
    ret = temp_sensor_core_apply_command(sensor, command);
    if (ret)
        return ret;

    temp_sensor_stats_increment(sensor, TEMP_SENSOR_STAT_WRITE);
    return count;
}

const struct file_operations temp_sensor_fops = {
    .owner = THIS_MODULE,
    .open = temp_sensor_open,
    .release = temp_sensor_release,
    .read = temp_sensor_read,
    .write = temp_sensor_write,
    .unlocked_ioctl = temp_sensor_ioctl,
    .llseek = noop_llseek,
};
