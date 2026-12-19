
/**
 * @file app.cpp
 * @brief Zentrale Steuerung der Firmware-Anwendung.
 *
 * Verwaltet den Lebenszyklus der App, den Betriebszustand
 * und die zentrale Ereignisverarbeitung.
 *
 * Die Implementierung ist intern gekapselt. Andere Komponenten
 * greifen ausschließlich über app.h auf die App zu.
 */

#include "app.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"

#include "wifi_service.h"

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
     * Verwaltet Initialisierung, Task-Start, Zustände
     * und die Verarbeitung interner Ereignisse.
     */
    class AppController
    {
    public:

        /**
         * @brief Initialisiert die App und ihre Ressourcen.
         *
         * Erstellt den Mutex zur Synchronisierung sowie die
         * Event-Group für die Ereignisverarbeitung.
         */
        esp_err_t init()
        {
            // Der erste Aufruf erfolgt während des Systemstarts.
            if (mutex_ == nullptr)
            {
                mutex_ = xSemaphoreCreateMutex();

                if (mutex_ == nullptr)
                {
                    return ESP_ERR_NO_MEM;
                }
            }
                        
            // Initialisiert den WLAN-Dienst und lädt die gespeicherte Konfiguration.
            const esp_err_t wifi_result = wifi_service::init();

            if (wifi_result != ESP_OK)
            {
                state_ = app::State::Error;
                xSemaphoreGive(mutex_);

                ESP_LOGE(TAG, "Wi-Fi service initialization failed: %s",
                        esp_err_to_name(wifi_result));

                return wifi_result;
            }

            xSemaphoreTake(mutex_, portMAX_DELAY);

            if (state_ != app::State::Uninitialized)
            {
                xSemaphoreGive(mutex_);
                return ESP_ERR_INVALID_STATE;
            }

            events_ = xEventGroupCreate();

            if (events_ == nullptr)
            {
                state_ = app::State::Error;
                xSemaphoreGive(mutex_);
                return ESP_ERR_NO_MEM;
            }

            state_ = app::State::Initialized;

            xSemaphoreGive(mutex_);

            ESP_LOGI(TAG, "Application initialized");

            return ESP_OK;
        }

        /**
         * @brief Startet die zentrale App-Task.
         *
         * Der Mutex verhindert, dass mehrere Aufrufer gleichzeitig
         * versuchen, die App-Task zu erzeugen.
         */
        esp_err_t start()
        {
            xSemaphoreTake(mutex_, portMAX_DELAY);

            if (state_ == app::State::Running)
            {
                xSemaphoreGive(mutex_);
                return ESP_OK;
            }

            if (state_ != app::State::Initialized)
            {
                xSemaphoreGive(mutex_);
                return ESP_ERR_INVALID_STATE;
            }

            // Startet den WLAN-Betrieb.
            const esp_err_t wifi_result = wifi_service::start();

            if (wifi_result != ESP_OK)
            {
                xSemaphoreGive(mutex_);

                ESP_LOGE(TAG, "Wi-Fi service start failed: %s",
                        esp_err_to_name(wifi_result));

                return wifi_result;
            }

            // Zustand vor dem Task-Start setzen, da FreeRTOS
            // die neue Task unmittelbar ausführen kann.
            state_ = app::State::Running;

            const BaseType_t result = xTaskCreate(
                task_entry,
                "app_task",
                APP_TASK_STACK_SIZE,
                this,
                APP_TASK_PRIORITY,
                &task_handle_
            );

            if (result != pdPASS)
            {
                task_handle_ = nullptr;

                // Kein automatischer Wiederholungsversuch.
                // Ein erneuter Start muss ausdrücklich angefordert werden.
                state_ = app::State::Initialized;

                xSemaphoreGive(mutex_);

                ESP_LOGE(TAG, "App task creation failed. Error: %d", result);

                return ESP_ERR_NO_MEM;
            }

            xSemaphoreGive(mutex_);

            ESP_LOGI(TAG, "Application started");

            return ESP_OK;
        }

        /**
         * @brief Liefert den aktuellen App-Zustand.
         *
         * Der Mutex schützt den Lesezugriff vor gleichzeitigen
         * Änderungen durch andere Tasks.
         */
        app::State get_state() const
        {
            if (mutex_ == nullptr)
            {
                return app::State::Uninitialized;
            }

            xSemaphoreTake(mutex_, portMAX_DELAY);

            const app::State current_state = state_;

            xSemaphoreGive(mutex_);

            return current_state;
        }

        /**
         * @brief Fordert einen Neustart des ESP32 an.
         *
         * Der Zustandswechsel wird unter Schutz des Mutex
         * durchgeführt. Die eigentliche Ausführung übernimmt
         * anschließend die App-Task.
         */
        esp_err_t request_restart()
        {
            xSemaphoreTake(mutex_, portMAX_DELAY);

            if (state_ == app::State::RestartRequested)
            {
                xSemaphoreGive(mutex_);
                return ESP_OK;
            }

            if (state_ != app::State::Running)
            {
                xSemaphoreGive(mutex_);
                return ESP_ERR_INVALID_STATE;
            }

            state_ = app::State::RestartRequested;

            xSemaphoreGive(mutex_);

            xEventGroupSetBits(events_, EVENT_RESTART);

            ESP_LOGW(TAG, "Restart requested");

            return ESP_OK;
        }

    private:

        /**
         * @brief Einstiegspunkt für die FreeRTOS-Task.
         *
         * FreeRTOS verwendet eine C-kompatible Task-Signatur.
         * Über den void-Pointer wird die zugehörige C++-Instanz
         * an die eigentliche Task-Methode weitergereicht.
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
         * Wartet blockierend auf Ereignisse. Dadurch wird keine
         * CPU-Zeit durch unnötiges Polling verbraucht.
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

        // Synchronisierung des gemeinsamen App-Zustands.
        SemaphoreHandle_t mutex_ = nullptr;

        // Ereignisverwaltung der App-Task.
        EventGroupHandle_t events_ = nullptr;

        // Handle zur späteren Verwaltung der App-Task.
        TaskHandle_t task_handle_ = nullptr;

        // Aktueller Zustand der App.
        app::State state_ = app::State::Uninitialized;
    };

    // Einzige Instanz der zentralen App-Steuerung.
    AppController controller;
}

/**
 * @namespace app
 * @brief Öffentliche Schnittstelle der App-Komponente.
 *
 * Leitet Funktionsaufrufe an die interne Controller-Instanz weiter.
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
