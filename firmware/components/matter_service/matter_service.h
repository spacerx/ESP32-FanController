
/**
 * @file matter_service.h
 * @brief Öffentliche Schnittstelle des Matter-Dienstes.
 *
 * Verwaltet den Matter-Stack und stellt einen Matter-Node
 * für das gerätespezifische Datenmodell bereit.
 */

#pragma once

#include <cstdint>

#include "esp_err.h"
#include "esp_event.h"
#include "esp_matter.h"

#include "matter_config.h"

namespace matter_service
{
    /**
     * @enum State
     * @brief Beschreibt den Betriebszustand des Matter-Dienstes.
     */
    enum class State : std::uint8_t
    {
        Uninitialized,  ///< Dienst wurde noch nicht initialisiert.
        Initialized,    ///< Matter-Node wurde erstellt.
        Starting,       ///< Matter-Stack startet.
        Started,        ///< Matter-Stack läuft.
        Commissioning,  ///< Commissioning-Vorgang läuft.
        Commissioned,   ///< Commissioning wurde abgeschlossen.
        Error           ///< Schwerwiegender Fehler.
    };

    /**
     * @brief Eigener Event-Bereich des Matter-Dienstes.
     */
    ESP_EVENT_DECLARE_BASE(MATTER_SERVICE_EVENT);

    /**
     * @enum Event
     * @brief Ereignisse des Matter-Dienstes.
     */
    enum : std::int32_t
    {
        MATTER_EVENT_STATE_CHANGED = 0
    };

    /**
     * @brief Callback zum Erstellen des anwendungsspezifischen Datenmodells.
     *
     * Wird nach der Erstellung des Matter-Nodes und vor dem Start
     * des Matter-Stacks aufgerufen.
     */
    using DataModelBuilder = esp_err_t (*)(esp_matter::node_t* node);

    /**
     * @brief Initialisiert den Matter-Dienst und erstellt den Node.
     */
    esp_err_t init(
        const Config& config,
        DataModelBuilder data_model_builder
    );

    /**
     * @brief Startet den Matter-Stack.
     */
    esp_err_t start();

    /**
     * @brief Liefert den aktuellen Betriebszustand.
     */
    State get_state();
}
