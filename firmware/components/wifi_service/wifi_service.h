
/**
 * @file wifi_service.h
 * @brief Öffentliche Schnittstelle des WLAN-Dienstes.
 *
 * Der WLAN-Dienst ist die zentrale Komponente für die WLAN-Funktion
 * des Gerätes.
 *
 * Er initialisiert die benötigten ESP-IDF-Netzwerkkomponenten und
 * den WLAN-Treiber.
 *
 * Die Einrichtung über einen Access Point wird an den wifi_manager
 * übergeben.
 */

#pragma once

#include "esp_err.h"

namespace wifi_service
{
    /**
     * @brief Initialisiert die WLAN-Infrastruktur.
     *
     * Initialisiert:
     * - NVS
     * - ESP-NETIF
     * - Default Event Loop
     * - WLAN-Netzwerkschnittstellen
     * - WLAN-Treiber
     *
     * Der WLAN-Treiber wird hier noch nicht gestartet.
     *
     * @return ESP_OK bei erfolgreicher Initialisierung.
     */
    esp_err_t init();

    /**
     * @brief Startet den WLAN-Treiber.
     *
     * Voraussetzung ist eine erfolgreiche Initialisierung
     * durch init().
     *
     * @return ESP_OK bei erfolgreichem Start.
     */
    esp_err_t start();

    /**
     * @brief Startet den Einrichtungsmodus.
     *
     * Der Manager übernimmt die Aktivierung des Access Points
     * und die Überwachung der maximalen Einrichtungszeit.
     *
     * @return ESP_OK bei erfolgreichem Start.
     */
    esp_err_t start_setup();
}
