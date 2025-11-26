#ifndef ZEPHYR_DRIVERS_EEPROM24M02_H_
#define ZEPHYR_DRIVERS_EEPROM24M02_H_

#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/regulator.h>

struct m24m02_config {
    struct i2c_dt_spec i2c;
    size_t size;
    size_t pagesize;
    struct gpio_dt_spec wp_gpio;
    struct gpio_dt_spec ce_gpio;
    const struct device *vin_supply;
};
struct m24m02_data {
    struct k_mutex lock;
};
#endif /* ZEPHYR_DRIVERS_EEPROM24M02_H_ */