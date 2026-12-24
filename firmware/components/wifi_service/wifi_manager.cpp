
/**
 * @file wifi_manager.cpp
 * @brief Implementierung der WLAN-Einrichtungsverwaltung.
 *
 * Der Manager übernimmt die Steuerung des temporären Access Points.
 * Der WLAN-Treiber muss bereits durch den wifi_service initialisiert
 * und gestartet worden sein.
 *
 * Die maximale Laufzeit des Einrichtungs-Access-Points beträgt
 * 180 Sekunden. Nach Ablauf wird automatisch in den Station-Modus
 * zurückgeschaltet.
 *
 * Die Überwachung erfolgt über einen FreeRTOS-Task. Dadurch werden
 * WLAN-Funktionen nicht direkt aus einem Timer-Callback aufgerufen.
 */

#include "wifi_manager.h"

#include <atomic>
#include <cstdio>

#include "esp_log.h"
#include "esp_wifi.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace
{
    constexpr char TAG[] = "WIFI_MANAGER";

    /**
     * @brief Name des Einrichtungs-WLANs.
     *
     * Dieser Name wird später bei Bedarf über die Projektkonfiguration
     * oder die Weboberfläche anpassbar gemacht.
     */
    constexpr char AP_SSID[] = "FanController-Setup";

    /**
     * @brief Status des Einrichtungs-Access-Points.
     *
     * Der atomare Datentyp ermöglicht den Zugriff sowohl aus dem
     * aufrufenden Task als auch aus dem Timeout-Task.
     */
    std::atomic_bool portal_active{ false };

    /**
     * @brief Handle des Timeout-Tasks.
     *
     * Der Task wird beim ersten Start des Portals erstellt und danach
     * für weitere Einrichtungsvorgänge wiederverwendet.
     */
    TaskHandle_t timeout_task_handle = nullptr;

    /**
     * @brief Überwacht die Laufzeit des Einrichtungs-Access-Points.
     *
     * Der Task wartet zunächst auf eine Benachrichtigung durch
     * start_portal(). Anschließend beginnt die Überwachung der
     * maximalen Einrichtungszeit.
     *
     * Wird der Task vor Ablauf der Zeit erneut benachrichtigt,
     * prüft er den aktuellen Portalstatus und wartet gegebenenfalls
     * erneut.
     *
     * Läuft die Zeit vollständig ab, wird der AP abgeschaltet.
     *
     * Der Task beendet sich nicht selbst, sondern bleibt für weitere
     * Einrichtungsvorgänge verfügbar.
     */
    void portal_timeout_task(void*)
    {
        while (true)
        {
            // Auf den Start eines Einrichtungsvorgangs warten.
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

            // Nur bei aktivem Portal beginnt die Zeitüberwachung.
            while (portal_active.load())
            {
                const TickType_t timeout_ticks =
                    pdMS_TO_TICKS(
                        wifi_manager::PORTAL_TIMEOUT_SECONDS * 1000
                    );

                // Auf vorzeitiges Beenden oder Zeitablauf warten.
                const std::uint32_t notification =
                    ulTaskNotifyTake(pdTRUE, timeout_ticks);

                // Eine Benachrichtigung bedeutet, dass der Status
                // erneut geprüft werden muss.
                if (notification > 0)
                {
                    continue;
                }

                // Keine Benachrichtigung: Die Einrichtungszeit ist
                // abgelaufen. Das Portal wird beendet.
                if (portal_active.exchange(false))
                {
                    ESP_LOGI(TAG, "Setup time expired");

                    const esp_err_t result =
                        esp_wifi_set_mode(WIFI_MODE_STA);

                    if (result != ESP_OK)
                    {
                        ESP_LOGE(
                            TAG,
                            "Failed to stop setup AP: %s",
                            esp_err_to_name(result)
                        );
                    }
                    else
                    {
                        ESP_LOGI(TAG, "Setup AP stopped");
                    }
                }

                break;
            }
        }
    }
}

namespace wifi_manager
{
    /**
     * @brief Startet den Einrichtungs-Access-Point.
     *
     * Vor dem Start wird der AP-Modus entsprechend dem aktuellen
     * Verbindungszustand ausgewählt:
     *
     * - WIFI_MODE_AP: Nur Einrichtungs-Access-Point.
     * - WIFI_MODE_APSTA: Access Point und Routerverbindung gleichzeitig.
     *
     * Anschließend wird die AP-Konfiguration gesetzt und der
     * Timeout-Task aktiviert.
     */
    esp_err_t start_portal(bool station_connected)
    {
        // Ein bereits aktives Portal muss nicht erneut gestartet werden.
        if (portal_active.load())
        {
            ESP_LOGW(TAG, "Setup AP is already active");
            return ESP_OK;
        }

        // Konfiguration des Einrichtungs-Access-Points.
        wifi_config_t ap_config{};

        // SSID des Access Points setzen.
        std::snprintf(
            reinterpret_cast<char*>(ap_config.ap.ssid),
            sizeof(ap_config.ap.ssid),
            "%s",
            AP_SSID
        );

        ap_config.ap.ssid_len = sizeof(AP_SSID) - 1;

        // WLAN-Kanal und maximale Anzahl gleichzeitiger Clients.
        ap_config.ap.channel = 1;
        ap_config.ap.max_connection = 2;

        // Für die erste Entwicklungsstufe wird ein offener AP verwendet.
        // Später sollte der Zugang mit einem Passwort geschützt werden.
        ap_config.ap.authmode = WIFI_AUTH_OPEN;

        // Den passenden Betriebsmodus auswählen.
        const wifi_mode_t mode = station_connected
            ? WIFI_MODE_APSTA
            : WIFI_MODE_AP;

        // WLAN-Betriebsmodus setzen.
        esp_err_t result = esp_wifi_set_mode(mode);

        if (result != ESP_OK)
        {
            ESP_LOGE(
                TAG,
                "Failed to set WiFi mode: %s",
                esp_err_to_name(result)
            );

            return result;
        }

        // Konfiguration des Access Points an den WLAN-Treiber übergeben.
        result = esp_wifi_set_config(WIFI_IF_AP, &ap_config);

        if (result != ESP_OK)
        {
            ESP_LOGE(
                TAG,
                "Failed to configure setup AP: %s",
                esp_err_to_name(result)
            );

            return result;
        }

        // Timeout-Task bei Bedarf einmalig erstellen.
        if (timeout_task_handle == nullptr)
        {
            if (xTaskCreate(
                portal_timeout_task,
                "wifi_ap_timeout",
                3072,
                nullptr,
                5,
                &timeout_task_handle
            ) != pdPASS)
            {
                timeout_task_handle = nullptr;

                // Der AP darf ohne funktionierende Zeitüberwachung
                // nicht eingeschaltet bleiben.
                esp_wifi_set_mode(WIFI_MODE_STA);

                return ESP_ERR_NO_MEM;
            }
        }

        // Portal als aktiv markieren und die Zeitüberwachung starten.
        portal_active.store(true);
        xTaskNotifyGive(timeout_task_handle);

        ESP_LOGI(TAG, "Setup AP started: %s", AP_SSID);

        return ESP_OK;
    }

    /**
     * @brief Schaltet den Einrichtungs-Access-Point ab.
     *
     * Der Timeout-Task wird benachrichtigt, damit er seine aktuelle
     * Wartephase beendet und auf den nächsten Einrichtungsvorgang
     * warten kann.
     *
     * Der WLAN-Treiber selbst bleibt aktiv.
     */
    esp_err_t stop_portal()
    {
        // Wenn kein Portal aktiv ist, gibt es nichts zu beenden.
        if (!portal_active.exchange(false))
        {
            return ESP_OK;
        }

        // Timeout-Task über die vorzeitige Beendigung informieren.
        if (timeout_task_handle != nullptr)
        {
            xTaskNotifyGive(timeout_task_handle);
        }

        // Zurück in den normalen Station-Modus wechseln.
        const esp_err_t result =
            esp_wifi_set_mode(WIFI_MODE_STA);

        if (result != ESP_OK)
        {
            ESP_LOGE(
                TAG,
                "Failed to stop setup AP: %s",
                esp_err_to_name(result)
            );

            return result;
        }

        ESP_LOGI(TAG, "Setup AP stopped");

        return ESP_OK;
    }

    /**
     * @brief Liefert den aktuellen Status des Einrichtungs-APs.
     */
    bool is_portal_active()
    {
        return portal_active.load();
    }
}
