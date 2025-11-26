/* drivers/eeprom/m24m02.c */
#define DT_DRV_COMPAT st_m24m02

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/eeprom.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/drivers/regulator.h>
#include <zephyr/pm/device.h>
#include <zephyr/pm/device_runtime.h>
#include "st_m24m02.h"

LOG_MODULE_REGISTER(eeprom_m24m02, CONFIG_ST_M24M02_LOG_LEVEL);

static int st_m24m02_init(const struct device *dev)
{
	int ret;
	const struct m24m02_config *config = dev->config;
	struct m24m02_data *data = dev->data;

	k_mutex_init(&data->lock);
	
	if (config->vin_supply != NULL) {
		if (!device_is_ready(config->vin_supply)) {
			LOG_ERR("Regulator device is not ready");
			return -ENODEV;
		}

    }else{
		LOG_WRN("No regulator device assigned in Device Tree");
	}

	if (!i2c_is_ready_dt(&config->i2c)) {
		LOG_ERR("I2C bus device is not ready");
		return -ENODEV;
	}
	
	if (config->wp_gpio.port) {
		if (!device_is_ready(config->wp_gpio.port)) {
			LOG_ERR("Write Protect (WP) GPIO device is not ready");
			return -ENODEV;
		}
		ret = gpio_pin_configure_dt(&config->wp_gpio, GPIO_OUTPUT_INACTIVE);
		if (ret) {
			LOG_ERR("Failed to configure WP GPIO (err: %d)", ret);
			return ret;
		}
	}
	
	if (config->ce_gpio.port) {
		if (!device_is_ready(config->ce_gpio.port)) {
			LOG_ERR("Chip Enable (CE) GPIO device is not ready");
			return -ENODEV;
		}
		ret = gpio_pin_configure_dt(&config->ce_gpio, GPIO_OUTPUT_ACTIVE);
		if (ret) {
			LOG_ERR("Failed to configure CE GPIO (err: %d)", ret);
			return ret;
		}
	}
	
	LOG_INF("M24M02 initialized. Size: %u bytes, Page size: %u",
        config->size, config->pagesize);

    pm_device_init_suspended(dev);
    ret = pm_device_runtime_enable(dev);
    if ((ret < 0) && (ret != -ENOSYS)) {
        LOG_ERR("Failed to enable Runtime PM (err: %d)", ret);
        return ret;
    }
	return 0;
}
static int st_m24m02_read(const struct device *dev, off_t offset,
                       void *data, size_t len)
{
    const struct m24m02_config *config = dev->config;
    struct m24m02_data *drv_data = dev->data;
    uint8_t *p_data = data;
    int ret = 0;
    /* Boyut kontrolü */
    if (offset + len > config->size) {
        LOG_ERR("Attempt to read past device size boundary");
        return -EINVAL;
    }

    ret = pm_device_runtime_get(dev);
    if (ret < 0){
        LOG_ERR("Failed to resume device via Runtime PM (err: %d)", ret);
        return ret;
    }
    k_mutex_lock(&drv_data->lock, K_FOREVER);
    uint8_t slave_addr = config->i2c.addr | ((offset >> 16) & 0x03);

    /* 16-bit bellek adresi */
    uint8_t addr_buf[2];
    addr_buf[0] = (offset >> 8) & 0xFF;   // A15..A8
    addr_buf[1] = offset & 0xFF;          // A7..A0

    struct i2c_msg msgs[2] = {
        {
            .buf = addr_buf,
            .len = 2,
            .flags = I2C_MSG_WRITE,
        },
        {
            .buf = p_data,
            .len = len,
            .flags = I2C_MSG_READ | I2C_MSG_RESTART | I2C_MSG_STOP,
        }
    };

    ret = i2c_transfer(config->i2c.bus, msgs, 2, slave_addr);

    if (ret < 0) {
        LOG_ERR("Read failed at offset 0x%04x (err=%d)", (uint32_t)offset, ret);
    }
    k_mutex_unlock(&drv_data->lock);
    (void)pm_device_runtime_put(dev);
    return ret;
}


static int st_m24m02_write(const struct device *dev, off_t offset,
                        const void *data, size_t len)
{
    const struct m24m02_config *config = dev->config;
    struct m24m02_data *drv_data = dev->data;
    const uint8_t *p_data = data;
    int ret = 0;

    if (offset + len > config->size) {
        LOG_ERR("Attempt to write past device size boundary");
        return -EINVAL;
    }
    ret = pm_device_runtime_get(dev);
    if (ret < 0){
        LOG_ERR("Failed to resume device via Runtime PM (err: %d)", ret);
        return ret;
    }

    k_mutex_lock(&drv_data->lock, K_FOREVER);

    while (len > 0) {

        uint8_t slave_addr = config->i2c.addr | ((offset >> 16) & 0x03);
        size_t page_offset = offset % config->pagesize;
        size_t chunk_len = config->pagesize - page_offset;

        if (chunk_len > len)
            chunk_len = len;
        uint8_t addr_buf[2];
        addr_buf[0] = (offset >> 8) & 0xFF;
        addr_buf[1] = offset & 0xFF;
        struct i2c_msg msgs[2] = {
            {
                .buf = addr_buf,
                .len = 2,
                .flags = I2C_MSG_WRITE,
            },
            {
                .buf = (uint8_t *)p_data,
                .len = chunk_len,
                .flags = I2C_MSG_WRITE  | I2C_MSG_STOP,
            }
        };

        ret = i2c_transfer(config->i2c.bus, msgs, 2, slave_addr);

        if (ret < 0) {
            LOG_ERR("Write failed at offset 0x%04x (err=%d)", (uint32_t)offset, ret);
            break;
        }
        k_sleep(K_MSEC(10));
        offset += chunk_len;
        p_data += chunk_len;
        len -= chunk_len;
    }
	
    k_mutex_unlock(&drv_data->lock);
    (void)pm_device_runtime_put(dev);
    return ret;
}
static size_t st_m24m02_size(const struct device *dev)
{
	const struct m24m02_config *config = dev->config;
	return config->size;
}

static const struct eeprom_driver_api st_m24m02_driver_api = {
	.read = st_m24m02_read,
	.write = st_m24m02_write,
	.size = st_m24m02_size,
};

static int st_m24m02_pm_action(const struct device *dev,
                                enum pm_device_action action)
{
    const struct m24m02_config *config = dev->config;
    int ret = 0;
    switch (action) {
    case PM_DEVICE_ACTION_RESUME:  
        LOG_DBG("PM Action: RESUME");
        if (config->vin_supply) {
            if (regulator_is_enabled(config->vin_supply)) {
                LOG_DBG("WARNING: Regulator is already enabled. Startup delay will be skipped.");
            } 
            else {
                LOG_DBG("INFO: Regulator is disabled. Waiting for startup-delay-us ");
                ret = regulator_enable(config->vin_supply);
                if(ret < 0){
                    LOG_ERR("Failed to enable Regulator (err: %d)", ret);
                }else{
                    LOG_DBG("Regulator enabled successfully.");
                }
            }
        }else{
            LOG_ERR("vin_supply dts NULL");
        }
    break;
    case PM_DEVICE_ACTION_TURN_ON:  /*Deep Sleep e girdi reg flan kapat bu case de  */
        break;
    case PM_DEVICE_ACTION_SUSPEND:  /* Uyku kısa sürecek herşeyi kapatma . Context korunmalı varsa */
        LOG_DBG("PM Action: SUSPEND");
        if (config->vin_supply) {
            if (regulator_is_enabled(config->vin_supply)) {
                ret = regulator_disable(config->vin_supply);
                if(ret < 0){
                    LOG_ERR("Failed to enable Regulator (err: %d)", ret);
                }else{
                    LOG_DBG("Regulator disabled successfully.");
                }
            } 
            else {
                LOG_DBG("Regulator already  disabled .");
            }
        }else{
            LOG_ERR("vin_supply dts NULL");
        }
    break;
    case PM_DEVICE_ACTION_TURN_OFF: /* Uyku uzun sürecek herşeyi kapat. Context korunmalı varsa */
        break;
    default:
        break;
    }

    return ret;
}

PM_DEVICE_DT_INST_DEFINE(0, st_m24m02_pm_action);

#define ST_M24M02_DEFINE(inst)							\
	static const struct m24m02_config m24m02_config_##inst = {		\
		.i2c = I2C_DT_SPEC_INST_GET(inst),				\
		.size = DT_INST_PROP(inst, size),				\
		.pagesize = DT_INST_PROP(inst, pagesize),			\
		.wp_gpio = GPIO_DT_SPEC_INST_GET_OR(inst, wp_gpios, 0),	\
		.ce_gpio = GPIO_DT_SPEC_INST_GET_OR(inst, ce_gpios, 0),	\
		.vin_supply = DEVICE_DT_GET(DT_INST_PHANDLE(inst, vin_supply)), \
	};									\
										\
	static struct m24m02_data m24m02_data_##inst;				\
										\
	DEVICE_DT_INST_DEFINE(inst,						\
			      st_m24m02_init,					\
			      PM_DEVICE_DT_INST_GET(inst),						\
			      &m24m02_data_##inst,				\
			      &m24m02_config_##inst,				\
			      POST_KERNEL,					\
			      CONFIG_ST_M24M02_INIT_PRIORITY,			\
			      &st_m24m02_driver_api);

DT_INST_FOREACH_STATUS_OKAY(ST_M24M02_DEFINE)
