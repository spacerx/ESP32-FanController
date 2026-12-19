
/**
 * @file wifi_service.h
 * @brief Öffentliche Schnittstelle des WLAN-Dienstes.
 *
 * Stellt Funktionen zur Initialisierung, zum Start und
 * zur Zustandsabfrage der WLAN-Komponente bereit.
 *
 * Zustandsänderungen werden über die ESP-IDF Event Loop
 * veröffentlicht. Andere Komponenten können diese Ereignisse
 * abonnieren und bei Bedarf den aktuellen Zustand abfragen.
 */

#pragma once

#include <cstdint>

#include "esp_err.h"
#include "esp_event.h"
#include "wifi_manager.h"

namespace wifi_service
{
    /**
     * @enum State
     * @brief Beschreibt den aktuellen Zustand der WLAN-Verbindung.
     */
    enum class State : std::uint8_t
    {
        Uninitialized,  ///< WLAN-Dienst wurde noch nicht initialisiert.
        Initialized,    ///< Konfiguration wurde übernommen.
        Connecting,     ///< Verbindungsaufbau läuft.
        Connected,      ///< WLAN-Verbindung besteht und IP wurde zugewiesen.
        Disconnected,   ///< Verbindung wurde getrennt.
        Error           ///< Schwerwiegender Fehler.
    };

    /**
     * @brief Eigener Event-Bereich des WLAN-Dienstes.
     */
    ESP_EVENT_DECLARE_BASE(WIFI_SERVICE_EVENT);

    /**
     * @enum Event
     * @brief Ereignisse des WLAN-Dienstes.
     */
    enum : std::int32_t
    {
        WIFI_EVENT_STATE_CHANGED = 0
    };

    /**
     * @brief Initialisiert den WLAN-Dienst mit den Zugangsdaten.
     *
     * @param config WLAN-Konfiguration.
     * @return ESP_OK bei erfolgreicher Initialisierung.
     */
    esp_err_t init(const wifi_manager::Config& config);

    /**
     * @brief Startet den WLAN-Verbindungsaufbau.
     *
     * @return ESP_OK bei erfolgreichem Start.
     */
    esp_err_t start();

    /**
     * @brief Liefert den aktuellen WLAN-Zustand.
     */
    State get_state();
}
