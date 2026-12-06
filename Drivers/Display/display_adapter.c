/* Compile this file instead of Shared/Drivers/ssd1306_i2c.c.
 * Reuses the unchanged shared driver, routing its writes to wired I2C0.
 */
#include <stdint.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "pico/cyw43_arch.h"

static int group3_oled_write(i2c_inst_t *port, uint8_t address, const uint8_t *data, size_t length, bool nostop)
{
    (void)port;
    return i2c_write_blocking(i2c0, address, data, length, nostop);
}

#define i2c_write_blocking group3_oled_write
#include "Shared/Drivers/ssd1306_i2c.c"
#undef i2c_write_blocking
