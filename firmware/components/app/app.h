
/**
 * @file app.h
 * @brief Öffentliche Schnittstelle der zentralen App-Komponente.
 *
 * Stellt Funktionen zur Initialisierung, zum Start und zur
 * Zustandsabfrage der Firmware-Anwendung bereit.
 *
 * Die interne Implementierung und die verwendeten
 * FreeRTOS-Ressourcen bleiben verborgen.
 */

#pragma once

#include <cstdint>
#include "esp_err.h"

namespace app
{
    /**
     * @enum State
     * @brief Definiert die übergeordneten Betriebszustände der Firmware.
     */
    enum class State : std::uint8_t
    {
        Uninitialized,    ///< App wurde noch nicht initialisiert.
        Initialized,      ///< Initialisierung erfolgreich abgeschlossen.
        Running,          ///< App wurde erfolgreich gestartet.
        RestartRequested, ///< Neustart wurde angefordert.
        Error             ///< Schwerwiegender Systemfehler.
    };

    /**
     * @brief Initialisiert die zentrale App-Komponente.
     * @return ESP_OK bei erfolgreicher Initialisierung.
     */
    esp_err_t init();

    /**
     * @brief Startet die zentrale App-Verarbeitung.
     * @return ESP_OK bei erfolgreichem Start.
     */
    esp_err_t start();

    /**
     * @brief Liefert den aktuellen Gesamtzustand der App.
     */
    State get_state();

    /**
     * @brief Fordert einen kontrollierten Neustart des ESP32 an.
     */
    esp_err_t request_restart();
}
