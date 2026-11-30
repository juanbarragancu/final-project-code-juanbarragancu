/**
 * @file aesdi2c.c
 * @brief Functions and data related to the AESD BME280 I2C driver
 *
 * @author Juan Barragan
 * @date 2026-11-22
 * 
 */

#include "aesdi2c.h"

MODULE_AUTHOR("Juan Barragan");
MODULE_LICENSE("Dual BSD/GPL");

struct aesd_dev aesd_device;

static const struct i2c_device_id aesd_idtable[] = {
	{"bme280", 0},
	{ }
};

MODULE_DEVICE_TABLE(i2c, aesd_idtable);

static const struct of_device_id of_match_bme[] = {
	{.compatible = "bosch,bme280",},
    { }
};

MODULE_DEVICE_TABLE(of, of_match_bme);

static int aesd_open(struct inode *inode, struct file *filp)
{
    PDEBUG("open");

    /* Get the aesd_dev structure containing the passed inode's i_cdev. */
    struct aesd_dev *dev = container_of(inode->i_cdev, struct aesd_dev, cdev);

	/* Set private_data */
    filp->private_data = dev;

    return 0;
}

static BME280_INTF_RET_TYPE aesd_i2c_read(uint8_t reg_addr, uint8_t *reg_data, uint32_t len, void *intf_ptr)
{
	int8_t retval = 0;
	struct i2c_client *client = intf_ptr; /* I2C device */
	struct i2c_msg msgs[2]; /* Low level respresentation of an I2C transaction segment */

	/** 
	 * i2c_msg.len is only 16 bits, so reject larger data that won't fit
	 */
	if(len > (U16_MAX - 1) || len == 0)
	{
		retval = -1;
		goto out;
	}

	msgs[0].addr = client->addr; /* BME280's I2C address */
	msgs[0].flags = 0; /* Write */
	msgs[0].len = 1; /* Send one byte */
	msgs[0].buf = &reg_addr; /* The register number to read from */

	msgs[1].addr = client->addr;
	msgs[1].flags = I2C_M_RD; /* Read */
	msgs[1].len = len; /* Number of bytes requested */
	msgs[1].buf = reg_data; /* Buffer to store the received bytes */

	int result = i2c_transfer(client->adapter, msgs, ARRAY_SIZE(msgs));
	if(result == ARRAY_SIZE(msgs))
	{
		retval = 0;
		goto out;
	}
	else
	{
		PDEBUG("BME280 read failed: %d\n", result);
		retval = -1;
		goto out;
	}

	out:
        return retval;
}

static BME280_INTF_RET_TYPE aesd_i2c_write(uint8_t reg_addr, const uint8_t *reg_data, uint32_t len, void *intf_ptr)
{
	int8_t retval = 0;
	struct i2c_client *client = intf_ptr; /* I2C device */
	struct i2c_msg msgs[1]; /* Low level respresentation of an I2C transaction segment */

	/** 
	 * i2c_msg.len is only 16 bits, so reject larger data that won't fit
	 */
	if(len > U16_MAX - 1 || len == 0)
	{
		PDEBUG("len in write() is an invalid size\n");
		retval = -1;
		goto out;
	}

	uint8_t *tmp_buf = kmalloc(len + 1, GFP_KERNEL);
	if(!tmp_buf)
	{
		PDEBUG("tmp_buf is NULL\n");
		retval = -1;
		goto out;
	}

	tmp_buf[0] = reg_addr;
	memcpy(&tmp_buf[1], reg_data, len);

	msgs[0].addr = client->addr; /* BME280's I2C address */
	msgs[0].flags = 0; /* No flags needed */
	msgs[0].len = len + 1; /* Number of bytes requested */
	msgs[0].buf = tmp_buf; /* Buffer to store the written bytes */

	int result = i2c_transfer(client->adapter, msgs, ARRAY_SIZE(msgs));
    kfree(tmp_buf);

	if(result == ARRAY_SIZE(msgs))
	{
		retval = 0;
		goto out;
	}
	else
	{
		PDEBUG("BME280 write failed: %d\n", result);
		retval = -1;
		goto out;
	}

	out:
        return retval;
}

static void aesd_i2c_delay(uint32_t period, void *intf_ptr)
{
	msleep(period / USEC_PER_MSEC);
}

static ssize_t aesd_read(struct file *filp, char __user *buf, size_t count, loff_t *f_pos)
{
    ssize_t retval = 0;
    struct aesd_dev *dev = filp->private_data;
	int length;
	char data_output[96]; /* Buffer to hold temp, pressure, and humidity */
	int result = 0;

	if(mutex_lock_interruptible(&dev->lock))
    {
        retval = -ERESTARTSYS;
		goto out;
    }

	/* nothing to return */
    if(count == 0)
    {
        goto out;
    }
	
	/* initiate a reading immediately */
	result = bme280_set_sensor_mode(BME280_POWERMODE_FORCED, &dev->sensor);
	if(result == BME280_OK)
	{
		/* Wait for measurement to complete */
		dev->sensor.delay_us(SAMPLE_DELAY, dev->sensor.intf_ptr);
	}
	else
	{
		retval = -1;
		goto out;
	}
	
/**
 * Reading the raw bytes for pressure 
 * and seeeing what the compensate return value is
 */
#ifdef AESD_DEBUG
	uint8_t raw[3];
	uint32_t adc_p;
	int ret;
	struct bme280_uncomp_data uncomp = {0};
	struct bme280_data comp = {0};

	ret = aesd_i2c_read(0xF7, raw, sizeof(raw), dev->sensor.intf_ptr);
	if(ret!=0)
	{
		PDEBUG("raw read failed: %d\n", ret);
		retval = -1;
		goto out;
	}

	adc_p = ((uint32_t)raw[0] << 12) |
			((uint32_t)raw[1] << 4) |
			((uint32_t)raw[2] >> 4);

	PDEBUG("raw ADC pressure=%u bytes=%02x %02x %02x temp bytes=%02x %02x %02x\n",
		adc_p, raw[0], raw[1], raw[2]);

	uncomp.pressure = adc_p;

	ret = bme280_compensate_data(
		BME280_PRESS,
		&uncomp, &comp, &dev->sensor.calib_data
	);

	PDEBUG("direct compensation: press=%u t_fine=%d\n",
	comp.pressure, dev->sensor.calib_data.t_fine);
#endif

	result = bme280_get_sensor_data(BME280_ALL, &dev->data, &dev->sensor);
	if(result == BME280_OK)
	{
/**  
 * Outputting the converted returned values 
 * and pressure's calibartion coefficients
*/
#ifdef AESD_DEBUG
		PDEBUG("We arrived: %d\n", result);
		
		/* Converted reading from sensor */
		PDEBUG("converted temp=%u; press/100=%u hPA; hum=%u %%RH\n",
		(dev->data.temperature) / TEMP_CONV,
		(dev->data.pressure) / PRESS_CONV,
		(dev->data.humidity) / HUM_CONV);

		/* Pressure Calibration Coefficients */
		PDEBUG("BME280 pressure cal: P1=%u P2=%d P3=%d P4=%d "
		"P5=%d P6=%d P7=%d P8=%d P9=%d\n",
		aesd_device.sensor.calib_data.dig_p1,
		aesd_device.sensor.calib_data.dig_p2,
		aesd_device.sensor.calib_data.dig_p3,
		aesd_device.sensor.calib_data.dig_p4,
		aesd_device.sensor.calib_data.dig_p5,
		aesd_device.sensor.calib_data.dig_p6,
		aesd_device.sensor.calib_data.dig_p7,
		aesd_device.sensor.calib_data.dig_p8,
		aesd_device.sensor.calib_data.dig_p9);
#endif

		/* Data being logged */
		length = scnprintf(data_output, sizeof(data_output), "%u, %u, %u\n",
		(dev->data.temperature) / TEMP_CONV,
		(dev->data.pressure) / PRESS_CONV,
		(dev->data.humidity) / HUM_CONV);
		
		if(count < length)
		{
			/* count is smaller than the length of the output */
			retval = -1;
			goto out;
		}
		if(!copy_to_user(buf, data_output, length))
		{
			retval = length;
			goto out;
		}
		else
		{
			retval = -1;
			goto out;
		}
	}
	else
	{
		retval = -1;
		goto out;
	}

    goto out;

    out:
        mutex_unlock(&dev->lock);
        return retval;
}

struct file_operations aesd_fops = {
    .owner =    THIS_MODULE,
    .read =     aesd_read,
    .open =     aesd_open,
};

static int aesd_setup_cdev(struct aesd_dev *dev)
{
    int err, devno = MKDEV(aesd_major, aesd_minor);

    cdev_init(&dev->cdev, &aesd_fops);
    dev->cdev.owner = THIS_MODULE;
    dev->cdev.ops = &aesd_fops;
    err = cdev_add (&dev->cdev, devno, 1);
    if (err) {
        printk(KERN_ERR "Error %d adding aesd cdev", err);
    }
    return err;
}

static int aesd_init_module(void)
{
    dev_t dev = 0;
    int result;
    result = alloc_chrdev_region(&dev, aesd_minor, 1,
            "aesdi2c");
    aesd_major = MAJOR(dev);
    if (result < 0) {
        printk(KERN_WARNING "Can't get major %d\n", aesd_major);
        return result;
    }

    result = aesd_setup_cdev(&aesd_device);

    if( result ) {
        unregister_chrdev_region(dev, 1);
    }
    return result;

}

static int aesd_probe(struct i2c_client *client, const struct i2c_device_id *id)
{
	PDEBUG("BME280 probed at 0x%x\n", client->addr);
	memset(&aesd_device,0,sizeof(struct aesd_dev));
    mutex_init(&aesd_device.lock);

	/* Setting up the aesd_device struct for operational use */
	aesd_device.client = client;
	aesd_device.sensor.intf = BME280_I2C_INTF; /* Sensor will communicate through I2C */
	aesd_device.sensor.intf_ptr = client;

	/* Sensor function pointers definition */
	aesd_device.sensor.read = aesd_i2c_read;
	aesd_device.sensor.write = aesd_i2c_write;
	aesd_device.sensor.delay_us = aesd_i2c_delay;
	
	i2c_set_clientdata(client, &aesd_device);
	int8_t result = bme280_init(&aesd_device.sensor);

	if(result != BME280_OK)
	{
		PDEBUG("BME280 init failed: %d\n", result);
		i2c_set_clientdata(client, NULL);
		return -1;
	}

	/* Setting up the sensor's sampling rate */
	struct bme280_settings settings = {0};
	settings.osr_t = BME280_OVERSAMPLING_1X;
	settings.osr_p = BME280_OVERSAMPLING_1X;
	settings.osr_h = BME280_OVERSAMPLING_1X;

	result = bme280_set_sensor_settings(
		BME280_SEL_OSR_TEMP | BME280_SEL_OSR_PRESS | BME280_SEL_OSR_HUM,
		&settings, &aesd_device.sensor
	);

	if(result != BME280_OK)
	{
		PDEBUG("BME280 settings failed: %d\n", result);
		return -1;
	}

	if(aesd_init_module())
	{
		dev_t devno = MKDEV(aesd_major, aesd_minor);
    	unregister_chrdev_region(devno, 1);
		i2c_set_clientdata(client, NULL);
		aesd_device.client = NULL;
		return -1;
	}

    return 0;
}

static int aesd_remove(struct i2c_client *client)
{
	dev_t devno = MKDEV(aesd_major, aesd_minor);
    cdev_del(&aesd_device.cdev);
    unregister_chrdev_region(devno, 1);
	i2c_set_clientdata(client, NULL);
	aesd_device.client = NULL;
	PDEBUG("BME280 removed at 0x%x\n", client->addr);

	return 0;
}

struct i2c_driver aesdi2c = {
	.driver = {
		.name = "aesdi2c",
        .of_match_table = of_match_bme,
	},
	
	.id_table = aesd_idtable,
	.probe 	  = aesd_probe,
	.remove   = aesd_remove, 
};

module_i2c_driver(aesdi2c);
