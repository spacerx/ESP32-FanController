
/**
 * @file wifi_manager.h
 * @brief Interne Verwaltung des WLAN-Setup- und Konfigurationssystems.
 *
 * Verantwortlich für:
 * - Verwaltung und Speicherung der WLAN-Konfiguration.
 * - NVS-Zugriff.
 * - Einrichtung und Verwaltung des Setup-Portals.
 * - HTTP-Server und Bereitstellung der Weboberfläche.
 * - Suche nach verfügbaren WLAN-Netzwerken.
 * - Verarbeitung und Validierung neuer Konfigurationen.
 *
 * Die öffentliche Schnittstelle des WLAN-Dienstes wird
 * ausschließlich über wifi_service bereitgestellt.
 */

#pragma once

#include <cstddef>
#include <cstdint>

#include "esp_err.h"

namespace wifi_manager
{
    /**
     * @brief IP-Konfigurationsmodus.
     */
    enum class IpMode : std::uint8_t
    {
        Dhcp = 0,
        Static = 1
    };

    /**
     * @brief WLAN-Konfiguration.
     *
     * Enthält sämtliche Einstellungen für die WLAN-Verbindung.
     */
    struct Config
    {
        std::uint8_t version;
        IpMode ip_mode;

        char ssid[33];
        char password[65];

        char ip_address[16];
        char subnet_mask[16];
        char gateway[16];
        char dns1[16];
        char dns2[16];
    };

    /**
     * @brief Informationen über ein gefundenes WLAN-Netzwerk.
     */
    struct Network
    {
        char ssid[33];
        std::int8_t rssi;
        std::uint8_t channel;
        bool encrypted;
    };

    /**
     * @brief Initialisiert den WLAN-Manager.
     *
     * Initialisiert NVS und lädt eine vorhandene Konfiguration.
     *
     * @return ESP_OK bei erfolgreicher Initialisierung.
     */
    esp_err_t init();

    /**
     * @brief Prüft, ob eine gültige Konfiguration vorhanden ist.
     */
    bool has_config();

    /**
     * @brief Liefert die aktuell gespeicherte Konfiguration.
     */
    esp_err_t get_config(Config& config);

    /**
     * @brief Startet das Setup-Portal.
     *
     * Der WLAN-Access-Point wird durch den WLAN-Dienst bereitgestellt.
     */
    esp_err_t start_portal();

    /**
     * @brief Beendet HTTP-Server und Setup-Portal.
     */
    esp_err_t stop_portal();

    /**
     * @brief Startet eine Suche nach verfügbaren WLAN-Netzwerken.
     */
    esp_err_t start_scan();

    /**
     * @brief Liefert die Ergebnisse der letzten Netzwerksuche.
     *
     * @param networks Zielpuffer für die Netzwerkergebnisse.
     * @param capacity Maximale Anzahl der Einträge.
     * @param count Anzahl der tatsächlich gelieferten Einträge.
     */
    esp_err_t get_scan_results(
        Network* networks,
        std::size_t capacity,
        std::size_t& count
    );

    /**
     * @brief Übernimmt eine neue Konfiguration aus dem Webportal.
     *
     * Die neue Konfiguration wird zunächst geprüft und an
     * den WLAN-Dienst zur Verbindungsprüfung übergeben.
     * Die bisherige NVS-Konfiguration bleibt erhalten.
     */
    esp_err_t apply_config(const Config& config);

    /**
     * @brief Speichert eine erfolgreich geprüfte Konfiguration.
     */
    esp_err_t save_config(const Config& config);

    /**
     * @brief Verwirft eine noch nicht bestätigte Konfiguration.
     */
    esp_err_t discard_config();

    /**
     * @brief Löscht die dauerhaft gespeicherte Konfiguration.
     */
    esp_err_t clear_config();
}
