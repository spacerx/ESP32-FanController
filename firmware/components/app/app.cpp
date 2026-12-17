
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

    class AppController
    {
    public:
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

        app::State get_state() const
        {
            return state_.load();
        }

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
        static void task_entry(void* argument)
        {
            auto* controller =
                static_cast<AppController*>(argument);

            controller->task();
        }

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

        std::atomic<app::State> state_{
            app::State::Uninitialized
        };

        EventGroupHandle_t events_ = nullptr;
    };

    AppController controller;
}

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
