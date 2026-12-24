
/**
 * @file wifi_service.cpp
 * @brief Implementierung des zentralen WLAN-Dienstes.
 *
 * Der WLAN-Dienst ist für die grundlegende Initialisierung und
 * Bereitstellung des WLAN-Treibers verantwortlich.
 *
 * Er erstellt die benötigten Netzwerkinterfaces und initialisiert
 * den ESP-IDF-WLAN-Treiber.
 *
 * Die Verwaltung des Einrichtungs-Access-Points wird an den
 * wifi_manager delegiert.
 *
 * Der WLAN-Treiber wird vom Service verwaltet und bleibt auch dann
 * aktiv, wenn der Einrichtungs-Access-Point abgeschaltet wird.
 */

#include "wifi_service.h"
#include "wifi_manager.h"

#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "nvs_flash.h"

namespace
{
    constexpr char TAG[] = "WIFI_SERVICE";

    /**
     * @brief Netzwerkinterface für den normalen Routerbetrieb.
     *
     * Über dieses Interface wird später die Verbindung zum Router
     * hergestellt.
     */
    esp_netif_t* sta_netif = nullptr;

    /**
     * @brief Netzwerkinterface für den Einrichtungs-Access-Point.
     *
     * Dieses Interface stellt unter anderem die IP-Adresse und den
     * DHCP-Server des Einrichtungsnetzes bereit.
     */
    esp_netif_t* ap_netif = nullptr;

    /**
     * @brief Kennzeichnet eine erfolgreiche Initialisierung.
     */
    bool initialized = false;

    /**
     * @brief Kennzeichnet einen gestarteten WLAN-Treiber.
     */
    bool started = false;
}

namespace wifi_service
{
    /**
     * @brief Initialisiert die WLAN-Infrastruktur.
     *
     * Die Initialisierung erfolgt in dieser Reihenfolge:
     *
     * 1. NVS initialisieren.
     * 2. ESP-NETIF initialisieren.
     * 3. Default Event Loop erstellen.
     * 4. Station- und AP-Netzwerkinterfaces erstellen.
     * 5. WLAN-Treiber initialisieren.
     * 6. WLAN-Modus auf Station setzen.
     *
     * Der WLAN-Treiber wird erst durch start() gestartet.
     */
    esp_err_t init()
    {
        // Eine bereits erfolgte Initialisierung nicht wiederholen.
        if (initialized)
        {
            return ESP_OK;
        }

        // NVS wird unter anderem für die spätere Speicherung
        // der WLAN-Konfiguration benötigt.
        esp_err_t result = nvs_flash_init();

        if (result != ESP_OK)
        {
            ESP_LOGE(
                TAG,
                "NVS initialization failed: %s",
                esp_err_to_name(result)
            );

            return result;
        }

        // ESP-NETIF initialisieren.
        result = esp_netif_init();

        if (result != ESP_OK && result != ESP_ERR_INVALID_STATE)
        {
            ESP_LOGE(
                TAG,
                "ESP-NETIF initialization failed: %s",
                esp_err_to_name(result)
            );

            return result;
        }

        // Default Event Loop für ESP-IDF-Ereignisse erstellen.
        result = esp_event_loop_create_default();

        if (result != ESP_OK && result != ESP_ERR_INVALID_STATE)
        {
            ESP_LOGE(
                TAG,
                "Event loop creation failed: %s",
                esp_err_to_name(result)
            );

            return result;
        }

        // Netzwerkinterface für den normalen Station-Betrieb erstellen.
        sta_netif = esp_netif_create_default_wifi_sta();

        if (sta_netif == nullptr)
        {
            ESP_LOGE(TAG, "Failed to create STA network interface");
            return ESP_FAIL;
        }

        // Netzwerkinterface für den Einrichtungs-Access-Point erstellen.
        //
        // Dadurch werden auch die benötigten AP-Netzwerkfunktionen
        // einschließlich des DHCP-Servers bereitgestellt.
        ap_netif = esp_netif_create_default_wifi_ap();

        if (ap_netif == nullptr)
        {
            ESP_LOGE(TAG, "Failed to create AP network interface");
            return ESP_FAIL;
        }

        // Standardkonfiguration des ESP-IDF-WLAN-Treibers verwenden.
        wifi_init_config_t wifi_config = WIFI_INIT_CONFIG_DEFAULT();

        // WLAN-Treiber initialisieren.
        result = esp_wifi_init(&wifi_config);

        if (result != ESP_OK)
        {
            ESP_LOGE(
                TAG,
                "WiFi driver initialization failed: %s",
                esp_err_to_name(result)
            );

            return result;
        }

        // Zunächst den normalen Station-Modus einstellen.
        result = esp_wifi_set_mode(WIFI_MODE_STA);

        if (result != ESP_OK)
        {
            ESP_LOGE(
                TAG,
                "Failed to set initial WiFi mode: %s",
                esp_err_to_name(result)
            );

            return result;
        }

        initialized = true;

        ESP_LOGI(TAG, "WiFi service initialized");

        return ESP_OK;
    }

    /**
     * @brief Startet den zuvor initialisierten WLAN-Treiber.
     *
     * Der Treiber wird nur einmal gestartet. Der WLAN-Modus ist
     * zunächst auf Station eingestellt.
     *
     * @return ESP_OK bei erfolgreichem Start.
     */
    esp_err_t start()
    {
        // Ohne Initialisierung darf der Treiber nicht gestartet werden.
        if (!initialized)
        {
            return ESP_ERR_INVALID_STATE;
        }

        // Einen bereits gestarteten Treiber nicht erneut starten.
        if (started)
        {
            return ESP_OK;
        }

        const esp_err_t result = esp_wifi_start();

        if (result != ESP_OK)
        {
            ESP_LOGE(
                TAG,
                "WiFi driver start failed: %s",
                esp_err_to_name(result)
            );

            return result;
        }

        started = true;

        ESP_LOGI(TAG, "WiFi driver started");

        return ESP_OK;
    }

    /**
     * @brief Aktiviert den Einrichtungsmodus.
     *
     * Der Service übergibt die Steuerung des Einrichtungs-APs
     * an den wifi_manager.
     *
     * In dieser ersten Entwicklungsstufe wird davon ausgegangen,
     * dass noch keine Station-Verbindung besteht.
     *
     * Sobald die normale Routerverbindung implementiert ist,
     * wird hier der tatsächliche Verbindungsstatus übergeben.
     */
    esp_err_t start_setup()
    {
        // Der Manager kann nur mit einem gestarteten WLAN-Treiber arbeiten.
        if (!started)
        {
            ESP_LOGE(TAG, "Cannot start setup: WiFi driver is not running");
            return ESP_ERR_INVALID_STATE;
        }

        return wifi_manager::start_portal(false);
    }
}
