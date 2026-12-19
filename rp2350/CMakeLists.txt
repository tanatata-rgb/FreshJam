cmake_minimum_required(VERSION 3.13)

# FreshJam RP2350B (WeAct RP2350B Core Board, Headless)
# Build:
#   cmake -S . -B build -DPICO_SDK_PATH=<pico-sdk> \
#         -DCMAKE_C_COMPILER=<arm-none-eabi-gcc> \
#         -DCMAKE_CXX_COMPILER=<arm-none-eabi-g++>
#   cmake --build build
set(PICO_BOARD weact_studio_rp2350b_core CACHE STRING "Board type")
set(PICO_PLATFORM rp2350-arm-s CACHE STRING "Platform")

include(pico_sdk_import.cmake)

project(FreshJam_rp2350 C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(FreshJam-rp2350
    IchigoJam_BASIC/main.c
    src/usb_descriptors.c
)

target_include_directories(FreshJam-rp2350 PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/src
    ${CMAKE_CURRENT_LIST_DIR}/IchigoJam_BASIC
)

target_compile_options(FreshJam-rp2350 PRIVATE -O2 -Wall)

target_link_libraries(FreshJam-rp2350
    pico_stdlib
    hardware_gpio
    hardware_uart
    hardware_i2c
    hardware_adc
    hardware_pwm
    hardware_pio
    hardware_dma
    hardware_flash
    hardware_sync
    hardware_watchdog
    hardware_clocks
    hardware_timer
    tinyusb_device
    pico_unique_id
)

# Console is handled directly (USB CDC + UART0 mirror); no stdio routing.
pico_enable_stdio_usb(FreshJam-rp2350 0)
pico_enable_stdio_uart(FreshJam-rp2350 0)

pico_add_extra_outputs(FreshJam-rp2350)
