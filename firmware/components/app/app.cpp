
/**
 * @file app.cpp
 * @brief Initialisierung und Start der Anwendung.
 */

#include "app.h"

#include "esp_log.h"
#include "esp_err.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "wifi_service.h"

namespace app
{
    namespace
    {
        constexpr char TAG[] = "APP";
    }

    esp_err_t init()
    {
        ESP_LOGI(TAG, "Anwendung initialisieren");

        // Erstellt den zentralen ESP-IDF-Event-Loop.
        esp_err_t result = esp_event_loop_create_default();
        if (result != ESP_OK && result != ESP_ERR_INVALID_STATE)
        {
            ESP_LOGE(TAG, "Event-Loop konnte nicht erstellt werden: %s", esp_err_to_name(result));
            return result;
        }

		// Initialisiert den nichtflüchtigen Speicher (NVS) für die Speicherung von Konfigurationen.
        result = nvs_flash_init();
        if (result != ESP_OK) 
        {
            ESP_LOGE(TAG, "NVS-Initialisierung fehlgeschlagen: %s", esp_err_to_name(result));
            return result;
        }

        return wifi_service::init();
    }

    esp_err_t start()
    {
        ESP_LOGI(TAG, "Anwendung gestartet");

        return ESP_OK;
    }
}