
/**
 * @file wifi_service.cpp
 * @brief Implementierung des WLAN-Dienstes.
 *
 * Verwaltet die WLAN-Verbindung, verarbeitet ESP-IDF-Ereignisse
 * und stellt Zustandsänderungen über die ESP-IDF Event Loop bereit.
 *
 * Die Implementierung ist vollständig von der App und anderen
 * Firmware-Komponenten entkoppelt.
 */

#include "wifi_service.h"

#include <cstring>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"

namespace wifi_service
{
    ESP_EVENT_DEFINE_BASE(WIFI_SERVICE_EVENT);
}

namespace
{
    constexpr char TAG[] = "WIFI_SERVICE";

    /**
     * @class WifiController
     * @brief Interne Steuerung des WLAN-Dienstes.
     *
     * Kapselt die ESP-IDF-WLAN-Initialisierung, Eventverarbeitung
     * und Zustandsverwaltung.
     */
    class WifiController
    {
    public:

        /**
         * @brief Initialisiert die WLAN-Infrastruktur und übernimmt
         *        die Zugangsdaten.
         */
        esp_err_t init(const wifi_service::Config& config)
        {
            if (initialized_)
            {
                return ESP_ERR_INVALID_STATE;
            }

            if (config.ssid == nullptr || config.password == nullptr)
            {
                return ESP_ERR_INVALID_ARG;
            }

            const size_t ssid_length = std::strlen(config.ssid);
            const size_t password_length = std::strlen(config.password);

            if (ssid_length == 0 || ssid_length > 32 || password_length > 64)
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
                return set_error(result);
            }

            result = esp_event_loop_create_default();

            if (result != ESP_OK && result != ESP_ERR_INVALID_STATE)
            {
                return set_error(result);
            }

            netif_ = esp_netif_create_default_wifi_sta();

            if (netif_ == nullptr)
            {
                return set_error(ESP_FAIL);
            }

            wifi_init_config_t wifi_init_config = WIFI_INIT_CONFIG_DEFAULT();

            result = esp_wifi_init(&wifi_init_config);

            if (result != ESP_OK)
            {
                return set_error(result);
            }

            result = esp_event_handler_register(
                WIFI_EVENT,
                ESP_EVENT_ANY_ID,
                event_handler,
                this
            );

            if (result != ESP_OK)
            {
                return set_error(result);
            }

            result = esp_event_handler_register(
                IP_EVENT,
                IP_EVENT_STA_GOT_IP,
                event_handler,
                this
            );

            if (result != ESP_OK)
            {
                return set_error(result);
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
                return set_error(result);
            }

            result = esp_wifi_set_mode(WIFI_MODE_STA);

            if (result != ESP_OK)
            {
                return set_error(result);
            }

            result = esp_wifi_set_config(
                WIFI_IF_STA,
                &wifi_config
            );

            if (result != ESP_OK)
            {
                return set_error(result);
            }

            initialized_ = true;

            set_state(wifi_service::State::Initialized);

            ESP_LOGI(TAG, "WiFi service initialized");

            return ESP_OK;
        }

        /**
         * @brief Startet den WLAN-Verbindungsaufbau.
         */
        esp_err_t start()
        {
            if (!initialized_)
            {
                return ESP_ERR_INVALID_STATE;
            }

            if (get_state() != wifi_service::State::Initialized &&
                get_state() != wifi_service::State::Disconnected)
            {
                return ESP_ERR_INVALID_STATE;
            }

            set_state(wifi_service::State::Connecting);

            const esp_err_t result = esp_wifi_start();

            if (result != ESP_OK)
            {
                set_state(wifi_service::State::Error);
                ESP_LOGE(TAG, "WiFi start failed: %s", esp_err_to_name(result));
                return result;
            }

            ESP_LOGI(TAG, "WiFi started");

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
            auto* controller = static_cast<WifiController*>(argument);

            if (event_base == WIFI_EVENT)
            {
                switch (event_id)
                {
                    case WIFI_EVENT_STA_START:
                    {
                        const esp_err_t result = esp_wifi_connect();

                        if (result != ESP_OK)
                        {
                            ESP_LOGW(TAG, "Initial connection failed: %s",
                                     esp_err_to_name(result));
                        }

                        break;
                    }

                    case WIFI_EVENT_STA_DISCONNECTED:
                    {
                        controller->set_state(
                            wifi_service::State::Disconnected
                        );

                        ESP_LOGW(TAG, "WiFi disconnected");

                        const esp_err_t result = esp_wifi_connect();

                        if (result == ESP_OK)
                        {
                            controller->set_state(
                                wifi_service::State::Connecting
                            );
                        }
                        else
                        {
                            ESP_LOGW(TAG, "Reconnect request failed: %s",
                                     esp_err_to_name(result));
                        }

                        break;
                    }

                    default:
                        break;
                }
            }
            else if (event_base == IP_EVENT &&
                     event_id == IP_EVENT_STA_GOT_IP)
            {
                controller->set_state(
                    wifi_service::State::Connected
                );

                ESP_LOGI(TAG, "WiFi connected and IP address acquired");
            }
        }

        /**
         * @brief Ändert den internen Zustand und veröffentlicht
         *        eine Benachrichtigung bei tatsächlicher Änderung.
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

            if (changed)
            {
                esp_event_post(
                    wifi_service::WIFI_SERVICE_EVENT,
                    wifi_service::WIFI_EVENT_STATE_CHANGED,
                    nullptr,
                    0,
                    portMAX_DELAY
                );

                ESP_LOGI(TAG, "State changed: %d",
                         static_cast<int>(new_state));
            }
        }

        /**
         * @brief Setzt den Fehlerzustand und gibt den Fehler zurück.
         */
        esp_err_t set_error(esp_err_t error)
        {
            ESP_LOGE(TAG, "Initialization failed: %s",
                     esp_err_to_name(error));

            if (mutex_ != nullptr)
            {
                set_state(wifi_service::State::Error);
            }

            return error;
        }

        SemaphoreHandle_t mutex_ = nullptr;
        esp_netif_t* netif_ = nullptr;

        wifi_service::State state_ =
            wifi_service::State::Uninitialized;

        bool initialized_ = false;
    };

    WifiController controller;
}

namespace wifi_service
{
    esp_err_t init(const Config& config)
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
