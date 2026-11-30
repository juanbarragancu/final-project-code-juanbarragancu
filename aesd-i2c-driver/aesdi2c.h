/*
 * aesdi2c.h
 *
 *  @author Juan Barragan
 *  @date 2026-11-22
 */

#ifndef AESD_I2C_DRIVER_AESDI2C_H_
#define AESD_I2C_DRIVER_AESDI2C_H_

#define AESD_DEBUG 1  //Remove comment on this line to enable debug

#undef PDEBUG             /* undef it, just in case */
#ifdef AESD_DEBUG
#  ifdef __KERNEL__
     /* This one if debugging is on, and kernel space */
#    define PDEBUG(fmt, args...) printk( KERN_DEBUG "aesdchar: " fmt, ## args)
#  else
     /* This one for user space */
#    define PDEBUG(fmt, args...) fprintf(stderr, fmt, ## args)
#  endif
#else
#  define PDEBUG(fmt, args...) /* not debugging: nothing */
#endif

#include <linux/module.h>
#include <linux/init.h>
#include <linux/printk.h>
#include <linux/types.h>
#include <linux/i2c.h>
#include <linux/kernel.h>
#include <linux/string.h>
#include <linux/cdev.h>
#include <linux/fs.h>
#include <linux/delay.h>
#include <linux/time.h>
#include "bme280.h"
#include "bme280_defs.h"

#define TEMP_CONV 100
#define PRESS_CONV 10000
#define HUM_CONV 1024
#define SAMPLE_DELAY 100000

struct aesd_dev {
     struct i2c_client *client;
     struct bme280_dev sensor;
     struct bme280_data data;
     struct mutex lock;
     struct cdev cdev;     /* Char device structure      */
};

int aesd_major =   0; // use dynamic major
int aesd_minor =   0;

#endif /* AESD_I2C_DRIVER_AESDI2C_H_ */
