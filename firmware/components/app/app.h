
/**
 * @file app.h
 * @brief Zentrale Anwendung des FanControllers.
 *
 * Die App koordiniert die benötigten Dienste des Gerätes.
 *
 * Die eigentliche WLAN-Verwaltung erfolgt ausschließlich
 * über den wifi_service.
 *
 * Die App greift nicht direkt auf den ESP-IDF-WLAN-Treiber zu.
 */

#pragma once

#include "esp_err.h"

namespace app
{
    /**
     * @brief Initialisiert die Anwendung und ihre benötigten Dienste.
     *
     * In dieser Funktion werden die benötigten Komponenten
     * initialisiert. Die WLAN-Verbindung selbst wird anschließend
     * über start() gestartet.
     *
     * @return ESP_OK bei erfolgreicher Initialisierung,
     *         andernfalls ein ESP-IDF-Fehlercode.
     */
    esp_err_t init();

    /**
     * @brief Startet die Anwendung.
     *
     * Startet den WLAN-Service und aktiviert vorerst den
     * Einrichtungsmodus.
     *
     * Der Einrichtungsmodus wird später nur dann gestartet,
     * wenn keine gültige WLAN-Konfiguration vorhanden ist.
     *
     * @return ESP_OK bei erfolgreichem Start,
     *         andernfalls ein ESP-IDF-Fehlercode.
     */
    esp_err_t start();
}
