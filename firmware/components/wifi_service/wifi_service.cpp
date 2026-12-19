
/**
 * @file wifi_service.cpp
 * @brief Implementierung des WLAN-Dienstes.
 *
 * Verwaltet die WLAN-Station, verarbeitet WLAN- und IP-Ereignisse
 * und veröffentlicht Zustandsänderungen über die ESP-IDF Event Loop.
 *
 * Die WLAN-Komponente verwaltet ihre Ressourcen und ihren Zustand
 * eigenständig. Andere Firmware-Komponenten erhalten ausschließlich
 * Statusereignisse und können den aktuellen Zustand bei Bedarf abfragen.
 */

#include "wifi_service.h"

#include <algorithm>
#include <cstring>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_timer.h"

namespace wifi_service
{
    ESP_EVENT_DEFINE_BASE(WIFI_SERVICE_EVENT);
}

namespace
{
    constexpr char TAG[] = "WIFI_SERVICE";

    constexpr std::uint32_t RECONNECT_INITIAL_MS = 1000;
    constexpr std::uint32_t RECONNECT_MAX_MS = 30000;

    /**
     * @class WifiController
     * @brief Interne Steuerung des WLAN-Dienstes.
     *
     * Kapselt Treiberinitialisierung, Eventverarbeitung,
     * Wiederverbindung und Zustandsverwaltung.
     */
    class WifiController
    {
    public:

        /**
         * @brief Initialisiert die WLAN-Infrastruktur und übernimmt
         *        die Zugangsdaten aus der WLAN-Konfiguration.
         */
        esp_err_t init(const wifi_manager::Config& config)
        {
            if (initialized_)
            {
                return ESP_ERR_INVALID_STATE;
            }

            // Sicherstellen, dass SSID und Passwort terminiert sind.
            if (std::memchr(config.ssid, '\0', sizeof(config.ssid)) == nullptr ||
                std::memchr(config.password, '\0', sizeof(config.password)) == nullptr)
            {
                return ESP_ERR_INVALID_ARG;
            }

            const size_t ssid_length = std::strlen(config.ssid);
            const size_t password_length = std::strlen(config.password);

            if (ssid_length == 0 || ssid_length > 32 ||
                password_length > 64)
            {
                return ESP_ERR_INVALID_ARG;
            }

            mutex_ = xSemaphoreCreateMutex();

            if (mutex_ == nullptr)
            {
                return ESP_ERR_NO_MEM;
            }

            esp_err_t result = esp_netif_init();

            if (result != ESP_OK && result != ESP_ERR_INVALID_STATE)
            {
                return fail(result);
            }

            result = esp_event_loop_create_default();

            if (result != ESP_OK && result != ESP_ERR_INVALID_STATE)
            {
                return fail(result);
            }

            event_loop_ready_ = true;

            netif_ = esp_netif_create_default_wifi_sta();

            if (netif_ == nullptr)
            {
                return fail(ESP_FAIL);
            }

            const wifi_init_config_t wifi_init_config =
                WIFI_INIT_CONFIG_DEFAULT();

            result = esp_wifi_init(&wifi_init_config);

            if (result != ESP_OK)
            {
                return fail(result);
            }

            wifi_initialized_ = true;

            result = esp_event_handler_instance_register(
                WIFI_EVENT,
                ESP_EVENT_ANY_ID,
                event_handler,
                this,
                &wifi_event_instance_
            );

            if (result != ESP_OK)
            {
                return fail(result);
            }

            result = esp_event_handler_instance_register(
                IP_EVENT,
                IP_EVENT_STA_GOT_IP,
                event_handler,
                this,
                &ip_event_instance_
            );

            if (result != ESP_OK)
            {
                return fail(result);
            }

            wifi_config_t wifi_config{};

            std::memcpy(
                wifi_config.sta.ssid,
                config.ssid,
                ssid_length
            );

            std::memcpy(
                wifi_config.sta.password,
                config.password,
                password_length
            );

            result = esp_wifi_set_storage(WIFI_STORAGE_RAM);

            if (result != ESP_OK)
            {
                return fail(result);
            }

            result = esp_wifi_set_mode(WIFI_MODE_STA);

            if (result != ESP_OK)
            {
                return fail(result);
            }

            result = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);

            if (result != ESP_OK)
            {
                return fail(result);
            }

            const esp_timer_create_args_t timer_config =
            {
                .callback = reconnect_timer_callback,
                .arg = this,
                .dispatch_method = ESP_TIMER_TASK,
                .name = "wifi_reconnect",
                .skip_unhandled_events = true
            };

            result = esp_timer_create(&timer_config, &reconnect_timer_);

            if (result != ESP_OK)
            {
                return fail(result);
            }

            initialized_ = true;

            set_state(wifi_service::State::Initialized);

            ESP_LOGI(TAG, "WiFi service initialized");

            return ESP_OK;
        }

        /**
         * @brief Startet den WLAN-Treiber.
         *
         * Der eigentliche Verbindungsaufbau erfolgt anschließend
         * ereignisgesteuert über WIFI_EVENT_STA_START.
         */
        esp_err_t start()
        {
            if (!initialized_ || started_)
            {
                return ESP_ERR_INVALID_STATE;
            }

            set_state(wifi_service::State::Connecting);

            const esp_err_t result = esp_wifi_start();

            if (result != ESP_OK)
            {
                set_state(wifi_service::State::Error);

                ESP_LOGE(
                    TAG,
                    "WiFi start failed: %s",
                    esp_err_to_name(result)
                );

                return result;
            }

            started_ = true;

            ESP_LOGI(TAG, "WiFi driver started");

            return ESP_OK;
        }

        /**
         * @brief Liefert den aktuellen WLAN-Zustand.
         */
        wifi_service::State get_state()
        {
            if (mutex_ == nullptr)
            {
                return wifi_service::State::Uninitialized;
            }

            xSemaphoreTake(mutex_, portMAX_DELAY);

            const wifi_service::State current_state = state_;

            xSemaphoreGive(mutex_);

            return current_state;
        }

    private:

        /**
         * @brief Verarbeitet WLAN- und IP-Ereignisse von ESP-IDF.
         */
        static void event_handler(
            void* argument,
            esp_event_base_t event_base,
            std::int32_t event_id,
            void* event_data)
        {
            auto* controller =
                static_cast<WifiController*>(argument);

            if (event_base == WIFI_EVENT)
            {
                switch (event_id)
                {
                    case WIFI_EVENT_STA_START:
                    {
                        controller->connect();
                        break;
                    }

                    case WIFI_EVENT_STA_DISCONNECTED:
                    {
                        if (event_data != nullptr)
                        {
                            const auto* disconnect =
                                static_cast<wifi_event_sta_disconnected_t*>(
                                    event_data
                                );

                            ESP_LOGW(
                                TAG,
                                "WiFi disconnected. Reason: %u",
                                disconnect->reason
                            );
                        }

                        controller->set_state(
                            wifi_service::State::Disconnected
                        );

                        controller->schedule_reconnect();

                        break;
                    }

                    default:
                        break;
                }
            }
            else if (event_base == IP_EVENT &&
                     event_id == IP_EVENT_STA_GOT_IP)
            {
                controller->reconnect_attempt_ = 0;

                if (controller->reconnect_timer_ != nullptr)
                {
                    esp_timer_stop(controller->reconnect_timer_);
                }

                controller->set_state(
                    wifi_service::State::Connected
                );

                ESP_LOGI(TAG, "WiFi connected and IP address acquired");
            }
        }

        /**
         * @brief Fordert eine WLAN-Verbindung an.
         */
        void connect()
        {
            const esp_err_t result = esp_wifi_connect();

            if (result == ESP_OK)
            {
                set_state(wifi_service::State::Connecting);
            }
            else
            {
                ESP_LOGW(
                    TAG,
                    "Connection request failed: %s",
                    esp_err_to_name(result)
                );

                set_state(wifi_service::State::Disconnected);

                schedule_reconnect();
            }
        }

        /**
         * @brief Plant einen erneuten Verbindungsversuch.
         *
         * Der zeitliche Abstand wächst exponentiell bis zum
         * festgelegten Maximalwert.
         */
        void schedule_reconnect()
        {
            if (reconnect_timer_ == nullptr)
            {
                return;
            }

            const std::uint32_t delay_ms = std::min(
                RECONNECT_INITIAL_MS << std::min<std::uint32_t>(reconnect_attempt_, 5U),
                RECONNECT_MAX_MS
            );

            if (reconnect_attempt_ < 5)
            {
                ++reconnect_attempt_;
            }

            const esp_err_t result = esp_timer_start_once(
                reconnect_timer_,
                static_cast<std::uint64_t>(delay_ms) * 1000
            );

            if (result != ESP_OK && result != ESP_ERR_INVALID_STATE)
            {
                ESP_LOGE(
                    TAG,
                    "Reconnect timer failed: %s",
                    esp_err_to_name(result)
                );
            }
        }

        /**
         * @brief Callback des Wiederverbindungstimers.
         */
        static void reconnect_timer_callback(void* argument)
        {
            auto* controller =
                static_cast<WifiController*>(argument);

            controller->connect();
        }

        /**
         * @brief Ändert den internen Zustand und veröffentlicht
         *        bei einer tatsächlichen Änderung ein Statusereignis.
         */
        void set_state(wifi_service::State new_state)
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
                const esp_err_t result = esp_event_post(
                    wifi_service::WIFI_SERVICE_EVENT,
                    wifi_service::WIFI_EVENT_STATE_CHANGED,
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
         * @brief Behandelt Initialisierungsfehler und gibt bereits
         *        angelegte Ressourcen frei.
         */
        esp_err_t fail(esp_err_t error)
        {
            ESP_LOGE(
                TAG,
                "Initialization failed: %s",
                esp_err_to_name(error)
            );

            cleanup();

            set_state(wifi_service::State::Error);

            return error;
        }

        /**
         * @brief Gibt ausschließlich die vom WLAN-Dienst selbst
         *        angelegten Ressourcen frei.
         *
         * esp_netif und die Default Event Loop sind gemeinsam
         * genutzte Systemressourcen und bleiben bestehen.
         */
        void cleanup()
        {
            if (reconnect_timer_ != nullptr)
            {
                esp_timer_stop(reconnect_timer_);
                esp_timer_delete(reconnect_timer_);
                reconnect_timer_ = nullptr;
            }

            if (ip_event_instance_ != nullptr)
            {
                esp_event_handler_instance_unregister(
                    IP_EVENT,
                    IP_EVENT_STA_GOT_IP,
                    ip_event_instance_
                );

                ip_event_instance_ = nullptr;
            }

            if (wifi_event_instance_ != nullptr)
            {
                esp_event_handler_instance_unregister(
                    WIFI_EVENT,
                    ESP_EVENT_ANY_ID,
                    wifi_event_instance_
                );

                wifi_event_instance_ = nullptr;
            }

            if (started_)
            {
                esp_wifi_stop();
                started_ = false;
            }

            if (wifi_initialized_)
            {
                esp_wifi_deinit();
                wifi_initialized_ = false;
            }

            if (netif_ != nullptr)
            {
                esp_netif_destroy_default_wifi(netif_);
                netif_ = nullptr;
            }

            initialized_ = false;
        }

        SemaphoreHandle_t mutex_ = nullptr;

        esp_netif_t* netif_ = nullptr;

        esp_event_handler_instance_t wifi_event_instance_ = nullptr;
        esp_event_handler_instance_t ip_event_instance_ = nullptr;

        esp_timer_handle_t reconnect_timer_ = nullptr;

        wifi_service::State state_ =
            wifi_service::State::Uninitialized;

        std::uint32_t reconnect_attempt_ = 0;

        bool event_loop_ready_ = false;
        bool wifi_initialized_ = false;
        bool initialized_ = false;
        bool started_ = false;
    };

    WifiController controller;
}

namespace wifi_service
{
    esp_err_t init(const wifi_manager::Config& config)
    {
        return controller.init(config);
    }

    esp_err_t start()
    {
        return controller.start();
    }

    State get_state()
    {
        return controller.get_state();
    }
}
