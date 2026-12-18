/**
 * @file matter_service.cpp
 * @brief Implementierung des Matter-Dienstes.
 *
 * Verwaltet die Erstellung des Matter-Nodes, den Start des
 * Matter-Stacks und die Verarbeitung von Matter-Ereignissen.
 *
 * Das gerätespezifische Datenmodell wird über einen Callback
 * von der jeweiligen Anwendung bereitgestellt.
 *
 * Der interne Zustand wird ausschließlich durch den Matter-Dienst
 * verwaltet. Zustandsänderungen werden über die ESP-IDF Event Loop
 * veröffentlicht.
 */

#include "matter_service.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "esp_log.h"

#include <app/server/Server.h>
#include <platform/CHIPDeviceEvent.h>

namespace matter_service
{
    ESP_EVENT_DEFINE_BASE(MATTER_SERVICE_EVENT);
}

namespace
{
    constexpr char TAG[] = "MATTER_SERVICE";

    /**
     * @class MatterController
     * @brief Interne Steuerung des Matter-Dienstes.
     *
     * Kapselt Node-Erstellung, Stack-Start, Matter-Ereignisse
     * und die interne Zustandsverwaltung.
     */
    class MatterController
    {
    public:

        /**
         * @brief Initialisiert den Matter-Dienst und erstellt den Node.
         *
         * Die Anwendung ergänzt den Node über den DataModelBuilder
         * um ihre gerätespezifischen Endpoints und Cluster.
         *
         * Der Matter-Stack wird zu diesem Zeitpunkt noch nicht gestartet.
         */
        esp_err_t init(
            const matter_service::Config& config,
            matter_service::AttributeUpdateCallback attribute_callback,
            matter_service::DataModelBuilder data_model_builder)
        {
            (void)config;

            if (initialized_ || mutex_ != nullptr)
            {
                return ESP_ERR_INVALID_STATE;
            }

            if (attribute_callback == nullptr ||
                data_model_builder == nullptr)
            {
                return ESP_ERR_INVALID_ARG;
            }

            mutex_ = xSemaphoreCreateMutex();

            if (mutex_ == nullptr)
            {
                return ESP_ERR_NO_MEM;
            }

            /*
             * Die Default Event Loop wird gemeinsam von mehreren
             * ESP-IDF-Komponenten verwendet.
             *
             * Sie wird hier benötigt, damit auch bereits während
             * der Initialisierung Statusereignisse veröffentlicht
             * werden können.
             */
            esp_err_t result = esp_event_loop_create_default();

            if (result != ESP_OK &&
                result != ESP_ERR_INVALID_STATE)
            {
                return set_error(result);
            }

            event_loop_ready_ = true;

            /*
             * Die Matter-Konfiguration wird derzeit nicht benötigt.
             * Die Struktur bleibt als Erweiterungspunkt bestehen.
             */

            /*
             * Matter-Node erstellen.
             *
             * Die Anwendung stellt den Attribut-Callback bereit.
             * Ein eigener Identify-Callback wird derzeit nicht benötigt.
             */
            esp_matter::node::config_t node_config{};

            node_ = esp_matter::node::create(
                &node_config,
                attribute_callback,
                nullptr,
                nullptr
            );

            if (node_ == nullptr)
            {
                return set_error(ESP_FAIL);
            }

            /*
             * Die Anwendung ergänzt den Matter-Node um ihr
             * gerätespezifisches Datenmodell.
             *
             * Dieser Schritt muss vor esp_matter::start() erfolgen.
             */
            result = data_model_builder(node_);

            if (result != ESP_OK)
            {
                return set_error(result);
            }

            initialized_ = true;

            set_state(matter_service::State::Initialized);

            ESP_LOGI(TAG, "Matter service initialized");

            return ESP_OK;
        }

        /**
         * @brief Startet den Matter-Stack.
         *
         * Die Matter-Ereignisverarbeitung wird über den internen
         * Event-Callback registriert.
         */
        esp_err_t start()
        {
            if (!initialized_ || started_)
            {
                return ESP_ERR_INVALID_STATE;
            }

            set_state(matter_service::State::Starting);

            const esp_err_t result = esp_matter::start(
                event_callback,
                reinterpret_cast<intptr_t>(this)
            );

            if (result != ESP_OK)
            {
                return set_error(result);
            }

            started_ = true;

            /*
             * Nach dem Start prüfen, ob bereits ein Fabric vorhanden ist.
             *
             * Dadurch wird ein Gerät nach einem Neustart nicht fälschlich
             * als noch nicht eingebunden gemeldet.
             */
            if (chip::Server::GetInstance()
                    .GetFabricTable()
                    .FabricCount() > 0)
            {
                set_state(matter_service::State::Commissioned);
            }
            else
            {
                set_state(matter_service::State::Started);
            }

            ESP_LOGI(TAG, "Matter stack started");

            return ESP_OK;
        }

        /**
         * @brief Liefert den aktuellen Matter-Zustand.
         */
        matter_service::State get_state()
        {
            if (mutex_ == nullptr)
            {
                return matter_service::State::Uninitialized;
            }

            xSemaphoreTake(mutex_, portMAX_DELAY);

            const matter_service::State current_state = state_;

            xSemaphoreGive(mutex_);

            return current_state;
        }

    private:

        /**
         * @brief Verarbeitet Ereignisse des Matter-Stacks.
         *
         * Der Callback läuft im Kontext der Matter-Ereignisverarbeitung.
         * Er übersetzt relevante Ereignisse in Zustandsänderungen
         * des Matter-Dienstes.
         */
        static void event_callback(
            const chip::DeviceLayer::ChipDeviceEvent* event,
            intptr_t argument)
        {
            auto* controller =
                reinterpret_cast<MatterController*>(argument);

            if (controller == nullptr || event == nullptr)
            {
                return;
            }

            switch (event->Type)
            {
                case chip::DeviceLayer::DeviceEventType::
                    kCommissioningSessionStarted:
                {
                    controller->set_state(
                        matter_service::State::Commissioning
                    );

                    ESP_LOGI(TAG, "Commissioning session started");

                    break;
                }

                case chip::DeviceLayer::DeviceEventType::
                    kCommissioningSessionStopped:
                {
                    /*
                     * Eine beendete Commissioning-Sitzung bedeutet
                     * nicht automatisch, dass das Gerät eingebunden ist.
                     *
                     * Deshalb wird der Fabric-Status erneut geprüft.
                     */
                    controller->update_commissioning_state();

                    ESP_LOGI(TAG, "Commissioning session stopped");

                    break;
                }

                case chip::DeviceLayer::DeviceEventType::kFabricCommitted:
                {
                    controller->set_state(
                        matter_service::State::Commissioned
                    );

                    ESP_LOGI(TAG, "Matter fabric committed");

                    break;
                }

                case chip::DeviceLayer::DeviceEventType::kFabricRemoved:
                {
                    controller->update_commissioning_state();

                    ESP_LOGI(TAG, "Matter fabric removed");

                    break;
                }

                default:
                    break;
            }
        }

        /**
         * @brief Ermittelt den aktuellen Einbindungsstatus anhand
         *        der vorhandenen Matter-Fabrics.
         */
        void update_commissioning_state()
        {
            const bool commissioned =
                chip::Server::GetInstance()
                    .GetFabricTable()
                    .FabricCount() > 0;

            if (commissioned)
            {
                set_state(matter_service::State::Commissioned);
            }
            else
            {
                set_state(matter_service::State::Started);
            }
        }

        /**
         * @brief Ändert den internen Zustand und veröffentlicht
         *        bei einer tatsächlichen Änderung ein Statusereignis.
         *
         * Das Event enthält bewusst keine Zustandsdaten.
         * Empfänger können den aktuellen Zustand bei Bedarf
         * über get_state() abfragen.
         */
        void set_state(matter_service::State new_state)
        {
            if (mutex_ == nullptr)
            {
                return;
            }

            xSemaphoreTake(mutex_, portMAX_DELAY);

            const bool changed = (state_ != new_state);

            state_ = new_state;

            xSemaphoreGive(mutex_);

            if (!changed)
            {
                return;
            }

            ESP_LOGI(
                TAG,
                "State changed: %d",
                static_cast<int>(new_state)
            );

            if (event_loop_ready_)
            {
                /*
                 * Nicht blockierend veröffentlichen.
                 * Der aktuelle Zustand bleibt auch dann erhalten,
                 * wenn das Event nicht zugestellt werden kann.
                 */
                const esp_err_t result = esp_event_post(
                    matter_service::MATTER_SERVICE_EVENT,
                    matter_service::MATTER_EVENT_STATE_CHANGED,
                    nullptr,
                    0,
                    0
                );

                if (result != ESP_OK)
                {
                    ESP_LOGW(
                        TAG,
                        "State event could not be posted: %s",
                        esp_err_to_name(result)
                    );
                }
            }
        }

        /**
         * @brief Setzt den Fehlerzustand und gibt den Fehler zurück.
         */
        esp_err_t set_error(esp_err_t error)
        {
            ESP_LOGE(
                TAG,
                "Matter service error: %s",
                esp_err_to_name(error)
            );

            set_state(matter_service::State::Error);

            return error;
        }

        SemaphoreHandle_t mutex_ = nullptr;

        esp_matter::node_t* node_ = nullptr;

        matter_service::State state_ =
            matter_service::State::Uninitialized;

        bool event_loop_ready_ = false;
        bool initialized_ = false;
        bool started_ = false;
    };

    MatterController controller;
}

namespace matter_service
{
    /**
     * @brief Öffentliche Initialisierung des Matter-Dienstes.
     */
    esp_err_t init(
        const Config& config,
        AttributeUpdateCallback attribute_callback,
        DataModelBuilder data_model_builder)
    {
        return controller.init(
            config,
            attribute_callback,
            data_model_builder
        );
    }

    /**
     * @brief Öffentlicher Start des Matter-Stacks.
     */
    esp_err_t start()
    {
        return controller.start();
    }

    /**
     * @brief Öffentliche Abfrage des Matter-Zustands.
     */
    State get_state()
    {
        return controller.get_state();
    }
}
