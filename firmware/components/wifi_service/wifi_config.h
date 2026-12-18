
/**
 * @file wifi_config.h
 * @brief Konfigurationsdaten für den WLAN-Dienst.
 *
 * Enthält ausschließlich die Einstellungen, die für den
 * Betrieb der WLAN-Komponente benötigt werden.
 */

#pragma once

namespace wifi_service
{
    /**
     * @struct Config
     * @brief WLAN-Zugangsdaten.
     *
     * Die Zugangsdaten werden bei der Initialisierung
     * in die interne ESP-IDF-Konfiguration übernommen.
     */
    struct Config
    {
        const char* ssid;
        const char* password;
    };
}
