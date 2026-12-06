#include <stdint.h>
#include <stdio.h>

#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/spi.h"
#include "Display/display.h"
#include "Ambient/bme280_shared.h"
#include "Ambient/ambient.h"
#include "Ultrasonic/ultrasonic.h"
#include "Keypad/keypad.h"

#include "pico/cyw43_arch.h"
#include "Servo/servo.h"

#include "hardware/gpio.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"
#include <string.h>



void screen_params_update(bool door_status, bool ambient_ok, bool password_status) 
{
    ClearDisplay();
    if (ambient_ok) 
    {
        WriteString(10, 0, (uint8_t *)"Ambient: OK");
    } else 
    {
        WriteString(10, 0, (uint8_t *)"Ambient: NOK");
    }

    if (door_status) 
    {
        WriteString(10, 20, (uint8_t *)"Door: Open");
    } else 
    {
        WriteString(10, 20, (uint8_t *)"Door: Closed");
    }

    if (password_status) 
    {
        WriteString(10, 40, (uint8_t *)"Password: OK");
    } else 
    {
        WriteString(10, 40, (uint8_t *)"Password: NOK");
    }
    UpdateDisplay();
}

void oled_power(bool on)
{
    uint8_t command[] = {0x00, on ? 0xAF : 0xAE};
    i2c_write_blocking(i2c0, 0x3C, command, sizeof command, false);
}

