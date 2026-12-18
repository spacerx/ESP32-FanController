
/**
 * @file wifi_service.h
 * @brief Öffentliche Schnittstelle des WLAN-Dienstes.
 *
 * Kapselt die WLAN-Verbindung und stellt deren Betriebszustand
 * sowie Zustandsänderungen für andere Firmware-Komponenten bereit.
 */

#pragma once

#include <cstdint>

#include "esp_err.h"
#include "esp_event.h"
#include "wifi_config.h"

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
        Connected,      ///< WLAN-Verbindung besteht.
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
     */
    esp_err_t init(const Config& config);

    /**
     * @brief Startet den WLAN-Verbindungsaufbau.
     */
    esp_err_t start();

    /**
     * @brief Liefert den aktuellen WLAN-Zustand.
     */
    State get_state();
}
