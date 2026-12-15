#ifndef TEMP_SENSOR_INTERNAL_H
#define TEMP_SENSOR_INTERNAL_H

#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/fs.h>
#include <linux/mutex.h>
#include <linux/proc_fs.h>
#include <linux/types.h>
#include <linux/workqueue.h>

#include "temp_sensor_commands.h"
#include "temp_sensor_ioctl.h"
#include "temp_sensor_types.h"

struct temp_sensor_device {
    dev_t devt;
    struct cdev cdev;
    struct class *class;
    struct device *device;
    struct proc_dir_entry *proc_entry;

    struct mutex lock;
    struct delayed_work sample_work;
    bool running;

    __u32 interval_ms;
    __s32 min_mc;
    __s32 max_mc;
    bool alert_active;

    struct temp_sensor_sample current_sample;
    struct temp_sensor_sample history[TEMP_SENSOR_HISTORY_SIZE];
    __u32 history_head;
    __u32 history_count;
    __u32 sequence;

    struct temp_sensor_stats stats;
};

extern struct temp_sensor_device temp_sensor;

/* Ciclo de vida e estado do sensor. */
int temp_sensor_core_init(struct temp_sensor_device *sensor);
void temp_sensor_core_exit(struct temp_sensor_device *sensor);
int temp_sensor_core_set_interval(struct temp_sensor_device *sensor, __u32 interval_ms);
int temp_sensor_core_set_limits(struct temp_sensor_device *sensor,
                                const struct temp_sensor_limits *limits);
int temp_sensor_core_get_current(struct temp_sensor_device *sensor,
                                 struct temp_sensor_sample *sample);
int temp_sensor_core_get_history(struct temp_sensor_device *sensor,
                                 struct temp_sensor_history *history);
int temp_sensor_core_get_limits(struct temp_sensor_device *sensor,
                                struct temp_sensor_limits *limits);
int temp_sensor_core_get_status(struct temp_sensor_device *sensor,
                                struct temp_sensor_status *status);
int temp_sensor_core_clear_history(struct temp_sensor_device *sensor);
int temp_sensor_core_apply_command(struct temp_sensor_device *sensor, char *command);
int temp_sensor_core_format_status(struct temp_sensor_device *sensor,
                                   char *buffer, size_t capacity);

/* Estatisticas: os incrementos e as leituras sao protegidos pelo mutex do estado. */
enum temp_sensor_stat_counter {
    TEMP_SENSOR_STAT_OPEN,
    TEMP_SENSOR_STAT_RELEASE,
    TEMP_SENSOR_STAT_READ,
    TEMP_SENSOR_STAT_WRITE,
    TEMP_SENSOR_STAT_IOCTL,
};

void temp_sensor_stats_increment(struct temp_sensor_device *sensor,
                                 enum temp_sensor_stat_counter counter);
void temp_sensor_stats_get(struct temp_sensor_device *sensor,
                           struct temp_sensor_stats *stats);

/* Interfaces de usuario. */
extern const struct file_operations temp_sensor_fops;
long temp_sensor_ioctl(struct file *file, unsigned int command, unsigned long argument);
int temp_sensor_proc_init(struct temp_sensor_device *sensor);
void temp_sensor_proc_exit(struct temp_sensor_device *sensor);

#endif
