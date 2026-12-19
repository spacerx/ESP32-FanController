
/**
 * @file wifi_service.h
 * @brief Öffentliche Schnittstelle des WLAN-Dienstes.
 */

#pragma once

#include <cstddef>
#include <cstdint>

#include "esp_err.h"
#include "esp_event.h"
#include "wifi_manager.h"

namespace wifi_service
{
    enum class State : std::uint8_t
    {
        Uninitialized,
        Initialized,
        Connecting,
        Connected,
        Disconnected,
        PortalActive,
        Error
    };

    ESP_EVENT_DECLARE_BASE(WIFI_SERVICE_EVENT);

    enum : std::int32_t
    {
        WIFI_EVENT_STATE_CHANGED = 0
    };

    /**
     * @brief Initialisiert WLAN-Dienst und WLAN-Manager.
     *
     * Lädt die gespeicherte Konfiguration über wifi_manager.
     * Bei fehlender Konfiguration wird der Einrichtungsmodus gestartet.
     */
    esp_err_t init();

    /**
     * @brief Startet den WLAN-Betrieb.
     */
    esp_err_t start();

    /**
     * @brief Startet den Access-Point für die Einrichtung.
     *
     * Wird intern vom wifi_manager benötigt.
     */
    esp_err_t start_setup_ap();

    /**
     * @brief Beendet den Einrichtungs-Access-Point.
     */
    esp_err_t stop_setup_ap();

    /**
     * @brief Übernimmt eine neue WLAN-Konfiguration und prüft
     *        die Verbindung, bevor sie dauerhaft gespeichert wird.
     */
    esp_err_t apply_config(const wifi_manager::Config& config);

    /**
     * @brief Liefert den aktuellen WLAN-Zustand.
     */
    State get_state();

    /**
     * @brief Prüft, ob eine WLAN-Verbindung besteht.
     */
    bool is_connected();

    /**
     * @brief Liefert die aktuelle IPv4-Adresse.
     */
    esp_err_t get_ip_address(char* buffer, std::size_t buffer_size);
}
