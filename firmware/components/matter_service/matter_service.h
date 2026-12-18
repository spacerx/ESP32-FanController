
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
        Uninitialized,
        Initialized,
        Starting,
        Started,
        Commissioning,
        Commissioned,
        Error
    };

    ESP_EVENT_DECLARE_BASE(MATTER_SERVICE_EVENT);

    /**
     * @brief Ereignisse des Matter-Dienstes.
     */
    enum : std::int32_t
    {
        MATTER_EVENT_STATE_CHANGED = 0
    };

    /**
     * @brief Callback für Änderungen von Matter-Attributen.
     *
     * Die Anwendung verarbeitet hier beispielsweise Änderungen
     * an Lüftergeschwindigkeit oder Betriebsmodus.
     */
    using AttributeUpdateCallback = esp_err_t (*)(
        esp_matter::attribute::callback_type_t type,
        std::uint16_t endpoint_id,
        std::uint32_t cluster_id,
        std::uint32_t attribute_id,
        esp_matter_attr_val_t* value,
        void* private_data
    );

    /**
     * @brief Callback zum Erstellen des anwendungsspezifischen Datenmodells.
     *
     * Wird nach der Erstellung des Nodes und vor dem Start
     * des Matter-Stacks aufgerufen.
     */
    using DataModelBuilder = esp_err_t (*)(
        esp_matter::node_t* node
    );

    /**
     * @brief Initialisiert den Matter-Dienst und erstellt den Node.
     */
    esp_err_t init(
        const Config& config,
        AttributeUpdateCallback attribute_callback,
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
