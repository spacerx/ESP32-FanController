
/**
 * @file wifi_manager.h
 * @brief Verwaltung des WLAN-Einrichtungszugangs.
 *
 * Der WLAN-Manager ist für den temporären Access Point zuständig,
 * über den das Gerät erstmals oder erneut eingerichtet werden kann.
 *
 * Der WLAN-Treiber wird zuvor vom wifi_service initialisiert.
 * Der Manager verwendet den bereits gestarteten Treiber und übernimmt
 * ausschließlich die Steuerung des Einrichtungs-Access-Points.
 *
 * Funktionen:
 * - Access Point aktivieren
 * - Access Point deaktivieren
 * - Maximale Einrichtungszeit überwachen
 *
 * Das Webportal und die Konfigurationsverwaltung werden später ergänzt.
 */

#pragma once

#include "esp_err.h"
#include <cstdint>

namespace wifi_manager
{
    /**
     * @brief Maximale Laufzeit des Einrichtungs-Access-Points.
     *
     * Nach Ablauf dieser Zeit wird der Access Point automatisch
     * abgeschaltet.
     */
    constexpr std::uint32_t PORTAL_TIMEOUT_SECONDS = 180;

    /**
     * @brief Startet den Einrichtungs-Access-Point.
     *
     * Der bereits initialisierte und gestartete WLAN-Treiber wird
     * verwendet. Besteht bereits eine Verbindung zum Router, wird
     * der kombinierte APSTA-Modus aktiviert.
     *
     * @param station_connected
     *        true, wenn bereits eine Verbindung zum Router besteht.
     *        false, wenn das Gerät noch nicht verbunden ist.
     *
     * @return ESP_OK bei erfolgreichem Start,
     *         andernfalls ein ESP-IDF-Fehlercode.
     */
    esp_err_t start_portal(bool station_connected);

    /**
     * @brief Beendet den Einrichtungs-Access-Point.
     *
     * Der WLAN-Betrieb wird anschließend wieder auf den
     * Station-Modus zurückgestellt.
     *
     * @return ESP_OK bei erfolgreicher Abschaltung,
     *         andernfalls ein ESP-IDF-Fehlercode.
     */
    esp_err_t stop_portal();

    /**
     * @brief Prüft, ob der Einrichtungs-Access-Point aktiv ist.
     *
     * @return true, wenn der Einrichtungs-AP aktiv ist.
     */
    bool is_portal_active();
}
