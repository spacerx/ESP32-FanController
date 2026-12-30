# WLAN-Service und WLAN-Manager
#
# Beide Implementierungen gehören zum gleichen ESP-IDF-Component.
# Der Manager wird direkt vom Service aufgerufen.

idf_component_register(
    SRCS
        "wifi_service.cpp"
        "wifi_manager.cpp"
        "webserver.cpp"

    INCLUDE_DIRS
        "."

    EMBED_TXTFILES
        "index.html"
        "style.css"
        "wifi_setup.js"

    REQUIRES
        nvs_flash
        esp_wifi
        esp_netif
        esp_event
        esp_http_server
        esp_timer
        cjson
        log
)
