/**
 * @file wifi_manager.cpp
 * @brief Verwaltung des temporären WLAN-Setup-Access-Points.
 *
 * Der WiFi Manager stellt einen zeitlich begrenzten Access Point für die
 * erstmalige WLAN-Konfiguration bereit.
 *
 * Aufgaben:
 * - Erstellen und Konfigurieren des AP-Netzwerkinterfaces.
 * - Starten und Beenden des WLAN-Access-Points.
 * - Starten und Beenden des Konfigurations-Webservers.
 * - Überwachung der maximalen Laufzeit über einen FreeRTOS-Timer.
 *
 * Die HTTP-Kommunikation und die Verarbeitung der Webanfragen sind vollständig
 * in webserver.cpp ausgelagert.
 *
 * Die dauerhafte WLAN-Verbindung und deren Wiederherstellung gehören
 * ausschließlich zur Zuständigkeit von wifi_service.
 */

#include "wifi_manager.h"
#include "webserver.h"

#include <cstdio>

#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"

#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"

namespace wifi_manager
{
    namespace
    {
        constexpr char TAG[] = "WIFI_MANAGER";

        /**
         * @brief Handle des Netzwerkinterfaces für den Setup-Access-Point.
         *
         * Das Interface wird beim ersten Start erstellt und bis zum Beenden
         * des Setup-Access-Points verwaltet.
         */
        esp_netif_t* ap_netif = nullptr;

        /**
         * @brief FreeRTOS-Timer zur Begrenzung der Setup-AP-Laufzeit.
         *
         * Der Timer läuft einmalig ab. Nach Ablauf wird der Access Point
         * einschließlich Webserver beendet.
         */
        TimerHandle_t timer = nullptr;

        /**
         * @brief Startet und konfiguriert den temporären Access Point.
         *
         * Das AP-Netzwerkinterface wird nur erstellt, wenn noch keines
         * vorhanden ist. Dadurch werden doppelte Interfaces bei einem
         * erneuten Aufruf vermieden.
         *
         * Der WLAN-Modus APSTA ermöglicht den gleichzeitigen Betrieb des
         * Access Points und WLAN-Scans über die Station-Schnittstelle.
         *
         * @return ESP_OK bei erfolgreichem Start, sonst Fehlercode.
         */
        esp_err_t start_ap()
        {
            // Netzwerkinterface nur bei Bedarf erstellen.
            if (ap_netif == nullptr)
            {
                ap_netif = esp_netif_create_default_wifi_ap();
                if (ap_netif == nullptr)
                {
                    ESP_LOGE(TAG, "AP-Netzwerkinterface konnte nicht erstellt werden");
                    return ESP_FAIL;
                }
            }

            // Konfiguration für den Access Point vorbereiten.
            wifi_config_t ap_config{};

            // SSID des Access Points übernehmen.
            snprintf(reinterpret_cast<char*>(ap_config.ap.ssid), sizeof(ap_config.ap.ssid), "%s", settings::AP_SSID);
            ap_config.ap.ssid_len = sizeof(settings::AP_SSID) - 1;

            // Kanal und maximale Anzahl gleichzeitiger Clients festlegen.
            ap_config.ap.channel = settings::AP_CHANNEL;
            ap_config.ap.max_connection = settings::AP_MAX_CONNECTIONS;

            // Der temporäre Setup-Access-Point wird ohne Passwort betrieben.
            ap_config.ap.authmode = WIFI_AUTH_OPEN;

            // APSTA erlaubt Access-Point-Betrieb und WLAN-Scans gleichzeitig.
            esp_err_t result = esp_wifi_set_mode(WIFI_MODE_APSTA);
            if (result != ESP_OK)
            {
                ESP_LOGE(TAG, "WLAN-Modus konnte nicht gesetzt werden: %s", esp_err_to_name(result));
                esp_netif_destroy_default_wifi(ap_netif);
                ap_netif = nullptr;
                return result;
            }

            // Access-Point-Konfiguration an den WLAN-Treiber übergeben.
            result = esp_wifi_set_config(WIFI_IF_AP, &ap_config);
            if (result != ESP_OK)
            {
                ESP_LOGE(TAG, "AP-Konfiguration fehlgeschlagen: %s", esp_err_to_name(result));
                esp_netif_destroy_default_wifi(ap_netif);
                ap_netif = nullptr;
                return result;
            }

            // WLAN-Treiber und Access Point starten.
            result = esp_wifi_start();
            if (result != ESP_OK)
            {
                ESP_LOGE(TAG, "Access Point konnte nicht gestartet werden: %s", esp_err_to_name(result));
                esp_netif_destroy_default_wifi(ap_netif);
                ap_netif = nullptr;
                return result;
            }

            // IP-Adresse des gestarteten Access Points auslesen.
            esp_netif_ip_info_t ip_info{};
            result = esp_netif_get_ip_info(ap_netif, &ip_info);
            if (result != ESP_OK)
            {
                ESP_LOGE(TAG, "AP-IP-Adresse konnte nicht gelesen werden: %s", esp_err_to_name(result));
                esp_wifi_stop();
                esp_netif_destroy_default_wifi(ap_netif);
                ap_netif = nullptr;
                return result;
            }
            ESP_LOGI(TAG, "Access Point gestartet");
            ESP_LOGI(TAG, "AP-IP: " IPSTR, IP2STR(&ip_info.ip));

            return ESP_OK;
        }

        /**
         * @brief Beendet den Setup-Access-Point und gibt Ressourcen frei.
         *
         * Diese Funktion kann sowohl durch den Timeout-Timer als auch
         * durch einen manuellen Aufruf ausgelöst werden.
         *
         * Die Reihenfolge ist wichtig:
         * 1. Timer stoppen und löschen.
         * 2. Webserver beenden.
         * 3. WLAN-Treiber stoppen.
         * 4. AP-Netzwerkinterface freigeben.
         */
        void stop_ap()
        {
            // Timer stoppen und freigeben, sofern er noch existiert.
            if (timer != nullptr)
            {
                xTimerStop(timer, 0);
                xTimerDelete(timer, 0);
                timer = nullptr;
            }

            // Webserver vor dem Abschalten des WLANs beenden.
            webserver::stop();

            // WLAN-Treiber stoppen, damit der Access Point beendet wird.
            esp_err_t result = esp_wifi_stop();
            if (result != ESP_OK && result != ESP_ERR_WIFI_NOT_STARTED)
            {
                ESP_LOGW(TAG, "WLAN-Treiber konnte nicht gestoppt werden: %s", esp_err_to_name(result));
            }

            // Das vom AP verwendete Netzwerkinterface freigeben.
            if (ap_netif != nullptr)
            {
                esp_netif_destroy_default_wifi(ap_netif);
                ap_netif = nullptr;
            }

            ESP_LOGI(TAG, "Setup-Access-Point beendet");
        }

        /**
         * @brief Timeout-Callback des Setup-Access-Points.
         *
         * Wird vom FreeRTOS-Timer-Service aufgerufen, wenn die konfigurierte
         * maximale Laufzeit des Setup-Portals abgelaufen ist.
         *
         * @param timer_handle Handle des abgelaufenen Timers.
         */
        void timer_callback(TimerHandle_t timer_handle)
        {
            // Der Timer-Handle wird hier nicht benötigt.
            (void)timer_handle;
            ESP_LOGW(TAG, "Zeitlimit des Setup-Portals erreicht");

            // Access Point und Webserver gemeinsam beenden.
            stop_ap();
        }
    }

    /**
     * @brief Startet den Setup-Access-Point und das Konfigurationsportal.
     *
     * Zuerst wird der Access Point gestartet. Anschließend wird der
     * Webserver aktiviert und der Timeout-Timer gestartet.
     *
     * Bei einem Fehler während der Initialisierung werden bereits gestartete
     * Komponenten wieder beendet.
     *
     * @return ESP_OK bei erfolgreicher Initialisierung, sonst Fehlercode.
     */
    esp_err_t handle_credentials()
    {
        // Access Point starten.
        esp_err_t result = start_ap();
        if (result != ESP_OK) {ESP_LOGE(TAG, "Access Point konnte nicht gestartet werden"); return result;}

        // Webserver für das Konfigurationsportal starten.
        result = webserver::start();
        if (result != ESP_OK)
        {
            ESP_LOGE(TAG, "Webserver konnte nicht gestartet werden");
            stop_ap();
            return result;
        }

        // Einmaligen Timer für die maximale Portal-Laufzeit erstellen.
        timer = xTimerCreate("AP_TIMEOUT", pdMS_TO_TICKS(settings::PORTAL_TIMEOUT_SECONDS * 1000), pdFALSE, nullptr, timer_callback);
        if (timer == nullptr)
        {
            ESP_LOGE(TAG, "Timeout-Timer konnte nicht erstellt werden");
            stop_ap();
            return ESP_ERR_NO_MEM;
        }

        // Timeout-Timer aktivieren.
        if (xTimerStart(timer, 0) != pdPASS)
        {
            ESP_LOGE(TAG, "Timeout-Timer konnte nicht gestartet werden");
            stop_ap();
            return ESP_FAIL;
        }

        ESP_LOGI(TAG, "Setup-Portal gestartet, Zeitlimit: %u Sekunden", static_cast<unsigned int>(settings::PORTAL_TIMEOUT_SECONDS));

        return ESP_OK;
    }
}