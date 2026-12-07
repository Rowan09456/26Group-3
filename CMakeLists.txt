# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico2_w CACHE STRING "Pico board")
include(pico_sdk_import.cmake)

project(group3 C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

pico_sdk_init()

add_executable(group3
 Main/main.cpp
 )

target_sources(group3 PRIVATE 
    Drivers/Display/display_adapter.c
    Drivers/Ambient/bme280_shared_adapter.c
    Drivers/Ultrasonic/timer.c
    Drivers/Ultrasonic/ultrasonic.c
    Drivers/Servo/servo.c
    Drivers/Keypad/keypad.c
    Drivers/drivers.c
    Drivers/Reporting/reporting.c


)

target_include_directories(group3 PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"    
    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shared/Drivers"
)

target_link_libraries(group3 PRIVATE 
    pico_stdlib 
    hardware_i2c 
    hardware_spi
    pico_cyw43_arch_lwip_threadsafe_background
    pico_lwip_http
    pico_mbedtls
    pico_lwip_mbedtls
    hardware_pwm
    hardware_clocks
    pico_rand
)


pico_add_extra_outputs(group3)
pico_enable_stdio_usb(group3 1)
pico_enable_stdio_uart(group3 0)




