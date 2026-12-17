
/**
 * @file wifi_config.h
 * @brief Konfigurationsdaten für den WLAN-Dienst.
 *
 * Enthält ausschließlich Einstellungen, die für den
 * Betrieb der WLAN-Komponente benötigt werden.
 */

#pragma once

namespace wifi_service
{
    /**
     * @struct Config
     * @brief WLAN-Zugangsdaten.
     */
    struct Config
    {
        const char* ssid;
        const char* password;
    };
}
