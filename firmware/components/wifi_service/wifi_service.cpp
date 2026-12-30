/**
 * @file wifi_service.cpp
 * @brief Zentrale Verwaltung der WLAN-Station-Verbindung.
 *
 * Der Dienst ist allein für den Routerbetrieb zuständig. Er initialisiert den
 * ESP-IDF-WLAN-Treiber, lädt Zugangsdaten aus NVS, startet Verbindungen und
 * versucht nach einem Verbindungsverlust selbstständig die Wiederverbindung.
 *
 * Das Setup-Portal wird nur gestartet, wenn keine Zugangsdaten vorhanden sind
 * oder die Anwendung start_setup() ausdrücklich aufruft. Ein normaler
 * Verbindungsverlust öffnet das Setup-Portal ausdrücklich nicht.
 */

#include "wifi_service.h"
#include "wifi_manager.h"

#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "esp_event.h"

namespace wifi_service
{
    namespace
    {
        constexpr char TAG[] = "WIFI_SERVICE";
    }

    /**
     * @brief Initialisiert den WLAN-Treiber und prüft gespeicherte Zugangsdaten.
     *
     * Sind Zugangsdaten vorhanden, werden sie für die weitere Verwendung
     * übernommen. Andernfalls wird der wifi_manager zur Einrichtung aufgerufen.
     *
     * @return ESP_OK bei erfolgreicher Initialisierung.
     */
    esp_err_t init()
    {
        // Initialisiert den TCP/IP-Netzwerk-Stack.
        ESP_ERROR_CHECK(esp_netif_init());
  
        // Erstellt das Netzwerk-Interface für den WLAN-Station-Betrieb.
        esp_netif_create_default_wifi_sta();
                        
        // Erstellt die Standardkonfiguration für den WLAN-Treiber.
        wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();

        // Initialisiert den WLAN-Treiber mit der Standardkonfiguration.
        esp_err_t result = esp_wifi_init(&config);

        if (result != ESP_OK)
        {
            ESP_LOGE(TAG, "WLAN-Treiber konnte nicht initialisiert werden: %s", esp_err_to_name(result));
            return result;
        }

        // Liest die gespeicherte WLAN-Konfiguration aus dem ESP-IDF-Speicher.
        wifi_config_t wifi_config{};
        result = esp_wifi_get_config(WIFI_IF_STA, &wifi_config);

        if (result != ESP_OK)
        {
            ESP_LOGE(TAG, "WLAN-Konfiguration konnte nicht gelesen werden: %s", esp_err_to_name(result));
            return result;
        }

        // Prüft, ob eine WLAN-SSID gespeichert ist.
        if (wifi_config.sta.ssid[0] == '\0')
        {
            ESP_LOGI(TAG, "Keine WLAN-Zugangsdaten vorhanden");
            
            // keine Zugansdaten vorhanden wifi_manager starten.
            result = wifi_manager::handle_credentials();
            if (result != ESP_OK)
            {
                ESP_LOGE(TAG, "Aushandeln der zugansdaten fehlgeschlagen: %s", esp_err_to_name(result));
                return result;
            }
        }
                
        // Zugansdaten vorhanden, weiter machen.
        // ESP_LOGI(TAG, "Gespeicherte WLAN-Zugangsdaten gefunden");

        return ESP_OK;
    }
}