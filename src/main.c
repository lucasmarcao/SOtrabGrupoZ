#include <linux/err.h>
#include <linux/init.h>
#include <linux/module.h>
#include <linux/device.h>
#include <linux/fs.h>
#include <linux/kernel.h>

#include "temp_sensor_internal.h"

struct temp_sensor_device temp_sensor;

static int __init temp_sensor_init(void)
{
    int ret;

    ret = temp_sensor_core_init(&temp_sensor);
    if (ret) {
        pr_err("temp_sensor: falha ao inicializar o nucleo do sensor (%d)\n", ret);
        return ret;
    }

    ret = alloc_chrdev_region(&temp_sensor.devt, 0, 1,
                              TEMP_SENSOR_DEVICE_NAME);
    if (ret) {
        pr_err("temp_sensor: falha ao alocar numero de dispositivo (%d)\n", ret);
        goto err_core;
    }

    cdev_init(&temp_sensor.cdev, &temp_sensor_fops);
    temp_sensor.cdev.owner = THIS_MODULE;

    ret = cdev_add(&temp_sensor.cdev, temp_sensor.devt, 1);
    if (ret) {
        pr_err("temp_sensor: falha ao registrar cdev (%d)\n", ret);
        goto err_chrdev;
    }

    /* class_create(name) e a API utilizada nos kernels Debian 13 (6.12). */
    temp_sensor.class = class_create(TEMP_SENSOR_CLASS_NAME);
    if (IS_ERR(temp_sensor.class)) {
        ret = PTR_ERR(temp_sensor.class);
        temp_sensor.class = NULL;
        pr_err("temp_sensor: falha ao criar classe de dispositivo (%d)\n", ret);
        goto err_cdev;
    }

    temp_sensor.device = device_create(temp_sensor.class, NULL,
                                       temp_sensor.devt, NULL,
                                       TEMP_SENSOR_DEVICE_NAME);
    if (IS_ERR(temp_sensor.device)) {
        ret = PTR_ERR(temp_sensor.device);
        temp_sensor.device = NULL;
        pr_err("temp_sensor: falha ao criar /dev/%s (%d)\n",
               TEMP_SENSOR_DEVICE_NAME, ret);
        goto err_class;
    }

    ret = temp_sensor_proc_init(&temp_sensor);
    if (ret) {
        pr_err("temp_sensor: falha ao criar /proc/%s (%d)\n",
               TEMP_SENSOR_PROC_NAME, ret);
        goto err_device;
    }

    pr_info("temp_sensor: modulo carregado; dispositivo /dev/%s; major=%u minor=%u\n",
            TEMP_SENSOR_DEVICE_NAME,
            MAJOR(temp_sensor.devt), MINOR(temp_sensor.devt));
    pr_info("temp_sensor: interface /proc/%s criada\n", TEMP_SENSOR_PROC_NAME);
    return 0;

err_device:
    device_destroy(temp_sensor.class, temp_sensor.devt);
    temp_sensor.device = NULL;
err_class:
    class_destroy(temp_sensor.class);
    temp_sensor.class = NULL;
err_cdev:
    cdev_del(&temp_sensor.cdev);
err_chrdev:
    unregister_chrdev_region(temp_sensor.devt, 1);
err_core:
    temp_sensor_core_exit(&temp_sensor);
    return ret;
}

static void __exit temp_sensor_exit(void)
{
    temp_sensor_proc_exit(&temp_sensor);
    temp_sensor_core_exit(&temp_sensor);

    if (temp_sensor.device)
        device_destroy(temp_sensor.class, temp_sensor.devt);
    if (temp_sensor.class)
        class_destroy(temp_sensor.class);

    cdev_del(&temp_sensor.cdev);
    unregister_chrdev_region(temp_sensor.devt, 1);

    pr_info("temp_sensor: modulo removido e recursos liberados\n");
}

module_init(temp_sensor_init);
module_exit(temp_sensor_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Equipe - BCC5002 Sistemas Operacionais");
MODULE_DESCRIPTION("Driver de caractere para sensor virtual de temperatura");
MODULE_VERSION("1.0");
