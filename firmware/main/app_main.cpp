
/**
 * @file app_main.cpp
 * @brief ESP-IDF Programmeinstieg.
 *
 * Initialisiert und startet die zentrale Anwendung.
 */

#include "app.h"

#include "esp_log.h"

namespace
{
    constexpr char TAG[] = "MAIN";
}

/**
 * @brief Einstiegspunkt der ESP-IDF-Anwendung.
 */
extern "C" void app_main(void)
{
    ESP_LOGI(TAG, "System startup");

    // Anwendung initialisieren.
    esp_err_t result = app::init();

    if (result != ESP_OK)
    {
        ESP_LOGE(
            TAG,
            "Application initialization failed: %s",
            esp_err_to_name(result)
        );

        return;
    }

    // Anwendung starten.
    result = app::start();

    if (result != ESP_OK)
    {
        ESP_LOGE(
            TAG,
            "Application startup failed: %s",
            esp_err_to_name(result)
        );

        return;
    }

    ESP_LOGI(TAG, "System startup completed");
}
