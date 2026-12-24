# WLAN-Service und WLAN-Manager
#
# Beide Implementierungen gehören zum gleichen ESP-IDF-Component.
# Der Manager wird direkt vom Service aufgerufen.

idf_component_register(
    SRCS
        "wifi_service.cpp"
        "wifi_manager.cpp"

    INCLUDE_DIRS
        "."

    REQUIRES
        nvs_flash
        esp_wifi
        esp_netif
        esp_event
        freertos
        log
)
