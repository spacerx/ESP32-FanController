
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(ESP32_dev-wifi)

# --------------------------------------------------
# ESP32-C3: Flash und Serial Monitor
# --------------------------------------------------

set(ESP32_SERIAL_PORT "COM3" CACHE STRING
    "Serieller Port des ESP32-C3")

# Firmware flashen, ohne vorher erneut zu bauen
add_custom_target(esp32_flash
    COMMAND idf.py
        -C "${CMAKE_SOURCE_DIR}"
        -B "${CMAKE_BINARY_DIR}"
        -p "${ESP32_SERIAL_PORT}"
        flash
        --no-build
    USES_TERMINAL
    COMMENT "Flashe ESP32-C3"
)

# Firmware bauen und anschließend flashen
add_custom_target(esp32_build_flash
    COMMAND idf.py
        -C "${CMAKE_SOURCE_DIR}"
        -B "${CMAKE_BINARY_DIR}"
        -p "${ESP32_SERIAL_PORT}"
        flash
    USES_TERMINAL
    COMMENT "Build und Flash ESP32-C3"
)

# Serielle Konsole starten
add_custom_target(esp32_monitor
    COMMAND idf.py
        -C "${CMAKE_SOURCE_DIR}"
        -B "${CMAKE_BINARY_DIR}"
        -p "${ESP32_SERIAL_PORT}"
        monitor
    USES_TERMINAL
    COMMENT "Starte ESP32-C3 Serial Monitor"
)

add_custom_target(esp32_flash_monitor
    COMMAND idf.py
        -C "${CMAKE_SOURCE_DIR}"
        -B "${CMAKE_BINARY_DIR}"
        -p "${ESP32_SERIAL_PORT}"
        flash
        monitor
    USES_TERMINAL
    COMMENT "Build, Flash und starte Serial Monitor"
)