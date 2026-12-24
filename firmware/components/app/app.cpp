
/**
 * @file app.cpp
 * @brief Implementierung der zentralen Anwendung.
 *
 * Die App koordiniert die einzelnen Dienste des FanControllers.
 *
 * Die WLAN-Funktionen werden ausschließlich über den
 * wifi_service angesprochen.
 *
 * Die App kennt weder die interne WLAN-Treiberverwaltung
 * noch die Implementierung des Einrichtungsportals.
 */

#include "app.h"
#include "wifi_service.h"

#include "esp_log.h"

namespace
{
    constexpr char TAG[] = "APP";

    /**
     * @brief Kennzeichnet eine erfolgreich initialisierte Anwendung.
     */
    bool initialized = false;

    /**
     * @brief Kennzeichnet eine bereits gestartete Anwendung.
     */
    bool started = false;
}

namespace app
{
    /**
     * @brief Initialisiert die Anwendung.
     *
     * Der WLAN-Service wird als erste benötigte Komponente
     * initialisiert.
     *
     * Weitere Dienste können später an dieser Stelle ergänzt werden.
     */
    esp_err_t init()
    {
        if (initialized)
        {
            return ESP_OK;
        }

        ESP_LOGI(TAG, "Initializing application");

        // WLAN-Service initialisieren.
        const esp_err_t result = wifi_service::init();

        if (result != ESP_OK)
        {
            ESP_LOGE(
                TAG,
                "WiFi service initialization failed: %s",
                esp_err_to_name(result)
            );

            return result;
        }

        initialized = true;

        ESP_LOGI(TAG, "Application initialized");

        return ESP_OK;
    }

    /**
     * @brief Startet die Anwendung.
     *
     * Zunächst wird der WLAN-Treiber gestartet.
     * Anschließend wird der Einrichtungsmodus aktiviert.
     *
     * Der automatische Start des Einrichtungsmodus ist vorerst
     * nur für die Entwicklungsphase vorgesehen. Sobald die
     * Konfigurationsspeicherung vorhanden ist, entscheidet der
     * WLAN-Service anhand der gespeicherten Daten über den Start.
     */
    esp_err_t start()
    {
        if (!initialized)
        {
            ESP_LOGE(TAG, "Application is not initialized");
            return ESP_ERR_INVALID_STATE;
        }

        if (started)
        {
            return ESP_OK;
        }

        ESP_LOGI(TAG, "Starting application");

        // WLAN-Treiber starten.
        esp_err_t result = wifi_service::start();

        if (result != ESP_OK)
        {
            ESP_LOGE(
                TAG,
                "WiFi service start failed: %s",
                esp_err_to_name(result)
            );

            return result;
        }

        // Einrichtungs-Access-Point für die erste Inbetriebnahme starten.
        result = wifi_service::start_setup();

        if (result != ESP_OK)
        {
            ESP_LOGE(
                TAG,
                "WiFi setup start failed: %s",
                esp_err_to_name(result)
            );

            return result;
        }

        started = true;

        ESP_LOGI(TAG, "Application started");

        return ESP_OK;
    }
}
