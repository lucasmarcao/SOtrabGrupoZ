#ifndef TEMP_SENSOR_IOCTL_H
#define TEMP_SENSOR_IOCTL_H

#include <linux/ioctl.h>
#include "temp_sensor_types.h"

#define TEMP_SENSOR_IOC_MAGIC 'T'

#define TEMP_SENSOR_IOC_GET_CURRENT  _IOR(TEMP_SENSOR_IOC_MAGIC, 0x01, struct temp_sensor_sample)
#define TEMP_SENSOR_IOC_GET_HISTORY  _IOR(TEMP_SENSOR_IOC_MAGIC, 0x02, struct temp_sensor_history)
#define TEMP_SENSOR_IOC_SET_INTERVAL _IOW(TEMP_SENSOR_IOC_MAGIC, 0x03, struct temp_sensor_interval)
#define TEMP_SENSOR_IOC_SET_LIMITS   _IOW(TEMP_SENSOR_IOC_MAGIC, 0x04, struct temp_sensor_limits)
#define TEMP_SENSOR_IOC_GET_LIMITS   _IOR(TEMP_SENSOR_IOC_MAGIC, 0x05, struct temp_sensor_limits)
#define TEMP_SENSOR_IOC_GET_STATS    _IOR(TEMP_SENSOR_IOC_MAGIC, 0x06, struct temp_sensor_stats)
#define TEMP_SENSOR_IOC_CLEAR_HISTORY _IO(TEMP_SENSOR_IOC_MAGIC, 0x07)
#define TEMP_SENSOR_IOC_GET_STATUS   _IOR(TEMP_SENSOR_IOC_MAGIC, 0x08, struct temp_sensor_status)

#endif
