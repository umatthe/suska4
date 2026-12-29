cmake_minimum_required(VERSION 3.13)

# Board vor pico_sdk_import.cmake festlegen!
#set(PICO_BOARD pico_w)

include(pico_sdk_import.cmake)

project(pico2w_dhcp C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(uartbridge
    main.c
)

# Suchpfad für lwipopts.h hinzufügen
target_include_directories(uartbridge PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
)

# WLAN + lwIP + DHCP im Hintergrund-Thread verlinken
target_link_libraries(uartbridge
    pico_stdlib
    hardware_uart
    pico_cyw43_arch_lwip_threadsafe_background
)

# USB-Ausgabe für printf aktivieren
pico_enable_stdio_usb(uartbridge 1)
pico_enable_stdio_uart(uartbridge 0)

pico_add_extra_outputs(uartbridge)

