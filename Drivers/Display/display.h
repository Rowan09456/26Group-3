#ifndef GROUP3_DISPLAY_H
#define GROUP3_DISPLAY_H
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#ifdef __cplusplus
extern "C" {
#endif
#include "Shared/Drivers/ssd1306_i2c.h"
#ifdef __cplusplus
}
#endif
/* Local configuration; Shared files remain unchanged. */
#undef I2C_PORT
#undef I2C_SDA_PIN
#undef I2C_SCL_PIN
#define I2C_PORT i2c0
#define I2C_SDA_PIN 4
#define I2C_SCL_PIN 5
#endif
