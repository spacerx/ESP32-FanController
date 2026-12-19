
idf_component_register(
    SRCS
        "wifi_service.cpp"
        "wifi_manager.cpp"
    INCLUDE_DIRS
        "."
    REQUIRES
        nvs_flash
        log
        esp_wifi
        esp_netif
        esp_event
        esp_timer
        esp_http_server
)
