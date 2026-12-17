
/**
 * @file app.cpp
 * @brief Zentrale Steuerung der Firmware-Anwendung.
 *
 * Implementiert den AppController als zentrale Instanz zur Verwaltung
 * des Anwendungszustands und der übergeordneten App-Task.
 *
 * Die öffentliche Schnittstelle wird über app.h bereitgestellt.
 * Die interne Implementierung bleibt innerhalb dieser Quelldatei.
 */

#include "app.h"

#include <atomic>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "esp_log.h"
#include "esp_system.h"

namespace
{
    constexpr char TAG[] = "APP";

    constexpr uint32_t APP_TASK_STACK_SIZE = 4096;
    constexpr UBaseType_t APP_TASK_PRIORITY = 5;

    constexpr EventBits_t EVENT_RESTART = BIT0;

    /**
     * @class AppController
     * @brief Interne Steuerung der zentralen App.
     *
     * Verwaltet den Lebenszyklus der Anwendung, ihren aktuellen
     * Zustand und die Kommunikation mit der App-Task.
     *
     * Die Klasse ist bewusst nicht Bestandteil der öffentlichen API.
     */

    class AppController
    {
    public:

        /**
         * @brief Initialisiert die App-Steuerung.
         *
         * Erstellt die Event-Group für die interne Ereignisverarbeitung
         * und setzt den Zustand nach erfolgreicher Initialisierung
         * auf Initialized.
         *
         * @return ESP_OK bei Erfolg.
         * @return ESP_ERR_NO_MEM wenn keine Event-Group erstellt
         * werden konnte.
         * @return ESP_ERR_INVALID_STATE wenn bereits initialisiert.
         */
        esp_err_t init()
        {
            if (state_.load() != app::State::Uninitialized)
            {
                return ESP_ERR_INVALID_STATE;
            }

            events_ = xEventGroupCreate();

            if (events_ == nullptr)
            {
                state_.store(app::State::Error);
                ESP_LOGE(TAG, "Failed to create event group");
                return ESP_ERR_NO_MEM;
            }

            state_.store(app::State::Initialized);

            ESP_LOGI(TAG, "App initialized");

            return ESP_OK;
        }

        /**
         * @brief Startet die zentrale App-Task.
         *
         * Die Task übernimmt die Verarbeitung interner App-Ereignisse.
         * Ein Start ist nur nach erfolgreicher Initialisierung möglich.
         *
         * @return ESP_OK wenn die Task gestartet wurde oder bereits läuft.
         * @return ESP_ERR_INVALID_STATE bei ungültigem App-Zustand.
         * @return ESP_ERR_NO_MEM wenn die Task nicht erstellt werden konnte.
         */
        esp_err_t start()
        {
            if (state_.load() == app::State::Running)
            {
                return ESP_OK;
            }

            if (state_.load() != app::State::Initialized)
            {
                return ESP_ERR_INVALID_STATE;
            }

            const BaseType_t result = xTaskCreate(
                task_entry,
                "app_task",
                APP_TASK_STACK_SIZE,
                this,
                APP_TASK_PRIORITY,
                nullptr
            );

            if (result != pdPASS)
            {
                ESP_LOGE(TAG, "Failed to create App task");
                return ESP_ERR_NO_MEM;
            }

            state_.store(app::State::Running);

            ESP_LOGI(TAG, "App started");

            return ESP_OK;
        }

        /**
         * @brief Liefert den aktuellen Zustand der App.
         *
         * Der Zustand wird atomar gelesen und kann daher auch
         * von anderen Tasks abgefragt werden.
         *
         * @return Aktueller App-Zustand.
         */
        app::State get_state() const
        {
            return state_.load();
        }

        /**
         * @brief Fordert einen Neustart des ESP32 an.
         *
         * Der Zustandswechsel erfolgt atomar und ist nur aus dem
         * Zustand Running zulässig. Die App-Task übernimmt anschließend
         * die Ausführung des Neustarts.
         *
         * @return ESP_OK wenn der Neustart angefordert wurde.
         * @return ESP_ERR_INVALID_STATE bei ungültigem App-Zustand.
         */
        esp_err_t request_restart()
        {
            app::State expected = app::State::Running;

            if (!state_.compare_exchange_strong(
                    expected,
                    app::State::RestartRequested))
            {
                if (expected == app::State::RestartRequested)
                {
                    return ESP_OK;
                }

                return ESP_ERR_INVALID_STATE;
            }

            xEventGroupSetBits(events_, EVENT_RESTART);

            ESP_LOGW(TAG, "Restart requested");

            return ESP_OK;
        }

    private:

        /**
         * @brief Statische Einstiegsmethode für FreeRTOS.
         *
         * FreeRTOS erwartet eine Funktion mit einem void-Pointer
         * als Parameter. Dieser Pointer enthält die Instanz des
         * AppController.
         */
        static void task_entry(void* argument)
        {
            auto* controller =
                static_cast<AppController*>(argument);

            controller->task();
        }

        /**
         * @brief Zentrale Ereignisschleife der App.
         *
         * Wartet blockierend auf interne Ereignisse.
         * Bei einer Neustartanforderung wird der ESP32 neu gestartet.
         *
         * Weitere Ereignisse wie Systemabschaltung oder
         * Komponentenfehler können später ergänzt werden.
         */
        void task()
        {
            while (true)
            {
                const EventBits_t events = xEventGroupWaitBits(
                    events_,
                    EVENT_RESTART,
                    pdTRUE,
                    pdFALSE,
                    portMAX_DELAY
                );

                if ((events & EVENT_RESTART) != 0)
                {
                    ESP_LOGW(TAG, "Restarting device");
                    esp_restart();
                }
            }
        }

        /**
         * @brief Atomarer Betriebszustand der App.
         *
         * Ermöglicht einen thread-sicheren Zugriff auf den Zustand
         * durch mehrere FreeRTOS-Tasks.
         */
        std::atomic<app::State> state_{
            app::State::Uninitialized
        };

        /**
         * @brief Event-Group zur Kommunikation mit der App-Task.
         */
        EventGroupHandle_t events_ = nullptr;
    };

    /**
     * @brief Globale interne Instanz des AppController.
     *
     * Die Instanz besitzt die gesamte zentrale App-Steuerung
     * und ist nur innerhalb dieser Quelldatei erreichbar.
     */
    AppController controller;
}

/**
 * @namespace app
 * @brief Öffentliche Schnittstelle der App-Komponente.
 *
 * Diese Funktionen leiten Aufrufe an die interne Controller-Instanz
 * weiter. Andere Komponenten müssen die interne Klasse nicht kennen.
 */
namespace app
{
    esp_err_t init()
    {
        return controller.init();
    }

    esp_err_t start()
    {
        return controller.start();
    }

    State get_state()
    {
        return controller.get_state();
    }

    esp_err_t request_restart()
    {
        return controller.request_restart();
    }
}
