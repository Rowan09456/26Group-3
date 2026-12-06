#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/spi.h"
#include "Ambient/ssd1306_i2c.h"
#include "Ambient/bme280_spi.h"
#include "Ambient/ambient.h"
#include "Ultrasonic/ultrasonic.h"
#include "Keypad/keypad.h"
#include "RTC/rtc.h"
#include "Reporting/reporting.h"

#include "pico/cyw43_arch.h"
#include "Servo/servo.h"

#include "hardware/gpio.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"
#include "drivers.h"
#include "pico/rand.h"
#include "secrets.h"

// Generates a random 6-character password consisting of uppercase letters, digits, and special characters.
const char *generate_password(void)
{
    static char password[7];
    static const char characters[] = "ABCD0123456789*#";

    for (unsigned int i = 0; i < 6; i++) {
        password[i] = characters[get_rand_32() & 0x0F];
    }

    password[6] = '\0';
    return password;
}


/* HTTPS reporting helpers. */
static void wait_for_report(void)
{
    while (!https_request_done()) {
        sleep_ms(2);
    }
}

// Logs event to web HMI with timestamp from RTC. If RTC fails, logs event without timestamp.
static void log_event(
    const char *event,
    bool door_status,
    bool ambient_ok,
    bool password_status,
    bool user_pres)
{
    ds3231_dateTime now;
    char timestamp[20];

    if (!ds3231_read_time(&now)) {
        printf("RTC read failed; could not log %s\r\n", event);
        return;
    }

    snprintf(
        timestamp,
        sizeof timestamp,
        "20%02u-%02u-%02uT%02u:%02u:%02u",
        (unsigned)now.year,
        (unsigned)now.month,
        (unsigned)now.date,
        (unsigned)now.hour,
        (unsigned)now.min,
        (unsigned)now.sec
    );

    wait_for_report();

    if (report_event(
            event,
            door_status,
            ambient_ok,
            password_status,
            user_pres,
            timestamp))
    {
        wait_for_report();
    } else {
        printf("Could not start HTTPS report: %s\r\n", event);
    }
}

// Function that reports password to web HMI
static void report_password(const char *password)
{
    wait_for_report();

    if (report_new_password(password)) {
        wait_for_report();
    } else {
        printf("Could not send password to HMI\r\n");
    }
}


int main(void)
{
    stdio_init_all();
    sleep_ms(2000);

    // OLED initialization: I2C0 on GP4 and GP5.
    i2c_init(i2c0, 100000);
    gpio_set_function(4, GPIO_FUNC_I2C);
    gpio_set_function(5, GPIO_FUNC_I2C);
    gpio_pull_up(4);
    gpio_pull_up(5);
    sleep_ms(100);

    // BME280 Initialization.
    gpio_init(mySPI_CSN);
    SSD1306_initialise();
    gpio_put(mySPI_CSN, 1);
    gpio_set_dir(mySPI_CSN, GPIO_OUT);
    printf("SPI initialized for BME280 sensor.\n");

    // SPI Initialization
    spi_init(mySPI, 500000);
    gpio_set_function(mySPI_SCK, GPIO_FUNC_SPI);
    gpio_set_function(mySPI_TX, GPIO_FUNC_SPI);
    gpio_set_function(mySPI_RX, GPIO_FUNC_SPI);
    sleep_ms(10);

    uint8_t chip_id = 0;
    read_registers(0xD0, &chip_id, 1);

    while (chip_id != 0x60) {
        ClearDisplay();
        WriteString(10, 0, (uint8_t *)"BME280 ERROR");
        UpdateDisplay();
        sleep_ms(1000);
        read_registers(0xD0, &chip_id, 1);
    }

    write_register(0xF4, 0x00);
    read_compensation_parameters();
    write_register(0xF2, 0x01);
    write_register(0xF4, 0x27);
    sleep_ms(100);

    // Ultrasonic sensor initialization.
    static uint32_t us_distance;
    static uint32_t timer1, timer2;
    const uint32_t us_period = 30;

    stdio_init_all();
    us_init();
    us_distance = 0;
    timer1 = timer_read();

    bool user_pres = false;

    // Servo initialization.
    servo_init();
    bool door_status = false;

    // Keypad initialization.
    keypad_init();

    // Sets inital password to "123456" and initializes password usage counter.
    unsigned char previous_key = KEYPAD_NO_KEY;
    char password_entered[7] = {0};
    char password_correct[7] = "123456";

    unsigned int password_uses = 0;
    bool password_status = false;
    unsigned char key = '0';

    // RTC initialization.
    ds3231_init(i2c0);
    bool ambient_ok = true;

    oled_power(false);

    // Wi-Fi initialization---------------------------------------
    bool wifi_connected = false;

    if (cyw43_arch_init()) {
        printf("CYW43 init failed\n");
        printf("Must restart program.\n");
        return 1;
    }

    int in = getchar_timeout_us(0);

    while (in != 'c') {
        printf("Press 'c' to start HTTP client...\n");
        in = getchar_timeout_us(0);
        sleep_ms(1000);

        cyw43_arch_gpio_put(
            CYW43_WL_GPIO_LED_PIN,
            !cyw43_arch_gpio_get(CYW43_WL_GPIO_LED_PIN)
        );
    }

    cyw43_arch_enable_sta_mode();
    printf("Connecting to Wi-Fi...\n");

    printf("Connecting to [%s]...\r\n", WIFI_SSID);

    int wifi_result = cyw43_arch_wifi_connect_timeout_ms(
        WIFI_SSID,
        WIFI_PASSWORD,
        CYW43_AUTH_WPA2_AES_PSK,
        30000
    );

    printf("Wi-Fi result: %d\r\n", wifi_result);

    if (wifi_result != 0) {
        return 1;
    }

    wifi_connected = true;
    printf("Wi-Fi connected\r\n");

    if (cyw43_arch_wifi_connect_timeout_ms(
            WIFI_SSID,
            WIFI_PASSWORD,
            CYW43_AUTH_WPA2_AES_PSK,
            30000))
    {
        printf("Wi-Fi connection failed\n");
        printf("Please restart program.\n");
        return 1;
    }

    wifi_connected = true;
    printf("Connected! Initializing HTTPS reporting...\n");

    // Show the initial password on the web HMI.
    report_password(password_correct);
    //------------------------------------------------------------------------

    // Variables for reporting
    bool first_report = true;
    bool last_door_status = false;
    bool last_ambient_ok = false;
    bool last_password_status = false;
    bool last_user_pres = false;

    // Main loop
    while (wifi_connected) {
        user_pres = false;

        timer2 = timer_read();

        if (timer_elapsed_ms(timer1, timer2) >= us_period) {
            us_tick(&us_distance);
            timer1 = timer2;
        }

        // Check for user presence and ambient conditions.
        user_pres = user_present(us_distance);
        sleep_ms(50);

        ambient_ok = ambient_passes();

        if (user_pres) {
            oled_power(true);
        } else {
            oled_power(false);
        }

        // Update the OLED display with current status.
        screen_params_update(door_status, ambient_ok, password_status);

        // Report current presence, ambient, door and password status.
        if (first_report || door_status != last_door_status || ambient_ok != last_ambient_ok || password_status != last_password_status || user_pres != last_user_pres)
        {
            log_event(
                "status",
                door_status,
                ambient_ok,
                password_status,
                user_pres
            );

            last_door_status = door_status;
            last_ambient_ok = ambient_ok;
            last_password_status = password_status;
            last_user_pres = user_pres;
            first_report = false;
        }

        key = get_keypad_pressedKey(1);

        // If a user is present and ambient conditions are acceptable, prompt for password entry.
        if (ambient_ok && user_pres) {
            int i = 0;
            previous_key = KEYPAD_NO_KEY;

            printf("Password: ");
            fflush(stdout);

            while (i < 6) {
                key = get_keypad_pressedKey(1);

                if (key != KEYPAD_NO_KEY &&
                    previous_key == KEYPAD_NO_KEY)
                {
                    password_entered[i++] = (char)key;

                    printf("%c", (int)key);
                    fflush(stdout);
                }

                previous_key = key;
                sleep_ms(10);

                uint32_t distance = us_getdistance();

                if (distance != NO_CAPTURE_READY) {
                    us_distance = distance;
                }

               // If ambient conditions or user presence change during password entry, update the display and break out of the loop.
                if(ambient_passes() != ambient_ok || user_present(us_distance) != user_pres) 
                {
                    ambient_ok = ambient_passes();
                    user_pres = user_present(us_distance);
                    screen_params_update(door_status, ambient_ok, password_status);
                }
                

                if (!ambient_ok || !user_pres) {
                    // Report the conditions that cancelled entry.
                    log_event(
                        "status",
                        door_status,
                        ambient_ok,
                        false,
                        user_pres
                    );
                    break;
                }
            }

            // Null-terminate the entered password and print a newline.
            password_entered[i] = '\0';
            printf("\r\n");

            if (i != 6 || !ambient_ok || !user_pres) {
                password_status = false;
                continue;
            }

            password_status = strcmp(password_entered, password_correct) == 0;

            // Log each completed password attempt.
            log_event(
                password_status
                    ? "password_correct"
                    : "password_incorrect",
                door_status,
                ambient_ok,
                password_status,
                user_pres
            );

            // If the password is correct, open the door, hold it open for a specified duration, then close it and reset the password status.
            if (password_status) {
                printf("Password correct\r\n");

                servo_open();
                door_status = true;
                password_uses++;

                log_event(
                    "door_open",
                    door_status,
                    ambient_ok,
                    password_status,
                    user_pres
                );

                // Update the display to reflect the door being open.
                screen_params_update(door_status, ambient_ok, password_status);

                sleep_ms(DOOR_HOLD_MS);

                servo_close();
                door_status = false;
                password_status = false;

                log_event(
                    "door_closed",
                    door_status,
                    ambient_ok,
                    password_status,
                    user_pres
                );

                screen_params_update(door_status, ambient_ok, password_status);
            } 
            else 
            {
                printf("Incorrect password entered.\r\n");
            }
        }

        previous_key = key;

        // If the password has been used 5 times, generate a new password, reset the usage counter, and log the change.
        if (password_uses >= 5) {
            log_event(
                "password_reset_required",
                door_status,
                ambient_ok,
                password_status,
                user_pres
            );

            strcpy(password_correct, generate_password());
            password_uses = 0;

            printf("Password: %s\r\n", password_correct);

            report_password(password_correct);

            log_event(
                "password_changed",
                door_status,
                ambient_ok,
                password_status,
                user_pres
            );
        }

        sleep_ms(1000);
    }
    // Deinitialize the CYW43 Wi-Fi module before exiting.
    cyw43_arch_deinit();
    return 0;
}