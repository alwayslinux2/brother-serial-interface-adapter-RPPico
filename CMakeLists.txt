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

# Set board target: pico2 or pico2_w
if(NOT DEFINED PICO_BOARD)
    set(PICO_BOARD pico2)
endif()

include(pico_sdk_import.cmake)

project(brother_serial_interface_adapter C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

pico_sdk_init()

add_executable(brother_serial_interface_adapter
    src/main.c
    src/hardware_pico.c
    src/transfer_pico.c
    src/protocol.c
    src/online.c
    src/escape.c
    src/translate.c
    src/utf8.c
    src/sibuffer.c
    src/sobuffer.c
    src/debug.c
)

# Generate PIO header from brother_bus.pio
pico_generate_pio_header(brother_serial_interface_adapter
    ${CMAKE_CURRENT_LIST_DIR}/pio/brother_bus.pio
)

# Include path for private headers
include_directories(src)

# Link SDK libraries
 target_link_libraries(brother_serial_interface_adapter
    pico_stdlib
    hardware_pio
    hardware_uart
    hardware_irq
    hardware_sync
)

# Enable USB stdio. Used for debug logging, and optionally for the serial bridge
# when USE_USB_CDC_BRIDGE is set to 1 in src/config.h.
pico_enable_stdio_usb(brother_serial_interface_adapter 1)
pico_enable_stdio_uart(brother_serial_interface_adapter 0)

pico_add_extra_outputs(brother_serial_interface_adapter)
