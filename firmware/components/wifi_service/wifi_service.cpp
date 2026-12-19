
/**
 * @file wifi_service.cpp
 * @brief Implementierung des WLAN-Dienstes.
 *
 * Verantwortlichkeiten:
 * - Initialisierung des WLAN-Treibers und der Netzwerk-Schnittstellen.
 * - Laden der WLAN-Konfiguration über wifi_manager.
 * - Aufbau und Überwachung der STA-Verbindung.
 * - DHCP- und statische IPv4-Konfiguration.
 * - Verwaltung des Setup-Access-Points.
 * - Automatische Wiederverbindung.
 * - Übernahme und Prüfung neuer WLAN-Konfigurationen.
 *
 * Die dauerhafte Konfigurationsverwaltung liegt ausschließlich
 * bei wifi_manager.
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
#include "nvs.h"
#include "nvs_flash.h"

//#include "lwip/inet.h"

namespace wifi_service
{
    enum class State : std::uint8_t;
    ESP_EVENT_DEFINE_BASE(WIFI_SERVICE_EVENT);
}

namespace
{
    constexpr char TAG[] = "WIFI_SERVICE";

    constexpr std::uint32_t RECONNECT_INITIAL_MS = 1000;
    constexpr std::uint32_t RECONNECT_MAX_MS = 30000;

    constexpr std::uint32_t CONFIG_TIMEOUT_MS = 30000;

    class WifiController
    {
    public:

        /**
         * @brief Initialisiert WLAN-Dienst und WLAN-Manager.
         *
         * Die Konfiguration wird nicht von außen übergeben,
         * sondern direkt über wifi_manager geladen.
         */
        esp_err_t init()
        {
            if (initialized_)
            {
                return ESP_ERR_INVALID_STATE;
            }

            esp_err_t result = wifi_manager::init();

            if (result != ESP_OK)
            {
                return result;
            }

            mutex_ = xSemaphoreCreateMutex();

            if (mutex_ == nullptr)
            {
                return ESP_ERR_NO_MEM;
            }

            result = esp_netif_init();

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

            sta_netif_ = esp_netif_create_default_wifi_sta();

            if (sta_netif_ == nullptr)
            {
                return fail(ESP_FAIL);
            }

            wifi_init_config_t wifi_init_config =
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
                ESP_EVENT_ANY_ID,
                event_handler,
                this,
                &ip_event_instance_
            );

            if (result != ESP_OK)
            {
                return fail(result);
            }

            result = esp_wifi_set_storage(WIFI_STORAGE_RAM);

            if (result != ESP_OK)
            {
                return fail(result);
            }

            initialized_ = true;

            wifi_manager::Config config{};

            result = wifi_manager::get_config(config);

            if (result == ESP_OK)
            {
                result = configure_station(config);

                if (result != ESP_OK)
                {
                    return fail(result);
                }

                config_available_ = true;
            }
            else if (result == ESP_ERR_NVS_NOT_FOUND)
            {
                ESP_LOGI(TAG, "No WLAN configuration found");
                config_available_ = false;
            }
            else
            {
                return fail(result);
            }

            const esp_timer_create_args_t reconnect_timer_config =
            {
                .callback = reconnect_timer_callback,
                .arg = this,
                .dispatch_method = ESP_TIMER_TASK,
                .name = "wifi_reconnect",
                .skip_unhandled_events = true
            };

            result = esp_timer_create(
                &reconnect_timer_config,
                &reconnect_timer_
            );

            if (result != ESP_OK)
            {
                return fail(result);
            }

            const esp_timer_create_args_t config_timer_config =
            {
                .callback = config_timeout_callback,
                .arg = this,
                .dispatch_method = ESP_TIMER_TASK,
                .name = "wifi_config_timeout",
                .skip_unhandled_events = true
            };

            result = esp_timer_create(
                &config_timer_config,
                &config_timer_
            );

            if (result != ESP_OK)
            {
                return fail(result);
            }

            set_state(wifi_service::State::Initialized);

            ESP_LOGI(TAG, "WiFi service initialized");

            return ESP_OK;
        }

        /**
         * @brief Startet den WLAN-Betrieb.
         *
         * Ohne gespeicherte Konfiguration wird zunächst der
         * Setup-Access-Point aktiviert.
         */
        esp_err_t start()
        {
            if (!initialized_ || started_)
            {
                return ESP_ERR_INVALID_STATE;
            }

            esp_err_t result;

            if (config_available_)
            {
                result = esp_wifi_set_mode(WIFI_MODE_STA);
            }
            else
            {
                result = start_setup_ap();
            }

            if (result != ESP_OK)
            {
                return result;
            }

            if (!started_)
            {
                result = esp_wifi_start();

                if (result != ESP_OK)
                {
                    return result;
                }

                started_ = true;
            }

            if (config_available_)
            {
                set_state(wifi_service::State::Connecting);
            }
            else
            {
                set_state(wifi_service::State::PortalActive);
            }

            return ESP_OK;
        }

        /**
         * @brief Startet den Setup-Access-Point.
         *
         * Der Access-Point wird hier technisch bereitgestellt.
         * Die Weboberfläche und der HTTP-Server gehören zum Manager.
         */
        esp_err_t start_setup_ap()
        {
            if (!initialized_)
            {
                return ESP_ERR_INVALID_STATE;
            }

            wifi_config_t ap_config{};

            const char ap_ssid[] = "ESP32-Setup";

            std::memcpy(
                ap_config.ap.ssid,
                ap_ssid,
                sizeof(ap_ssid) - 1
            );

            ap_config.ap.ssid_len = sizeof(ap_ssid) - 1;
            ap_config.ap.channel = 1;
            ap_config.ap.max_connection = 2;
            ap_config.ap.authmode = WIFI_AUTH_OPEN;

            esp_err_t result = esp_wifi_set_mode(
                config_available_ ? WIFI_MODE_APSTA : WIFI_MODE_AP
            );

            if (result != ESP_OK)
            {
                return result;
            }

            result = esp_wifi_set_config(
                WIFI_IF_AP,
                &ap_config
            );

            if (result != ESP_OK)
            {
                return result;
            }

            ap_active_ = true;

            ESP_LOGI(TAG, "Setup access point configured");

            return ESP_OK;
        }

        /**
         * @brief Beendet den Setup-Access-Point.
         */
        esp_err_t stop_setup_ap()
        {
            if (!initialized_ || !ap_active_)
            {
                return ESP_OK;
            }

            esp_err_t result = esp_wifi_set_mode(
                WIFI_MODE_STA
            );

            if (result == ESP_OK)
            {
                ap_active_ = false;
                ESP_LOGI(TAG, "Setup access point stopped");
            }

            return result;
        }

        /**
         * @brief Übernimmt eine neue Konfiguration.
         *
         * Die bisherige Konfiguration bleibt erhalten.
         * Erst nach erfolgreichem Verbindungsaufbau wird die
         * neue Konfiguration dauerhaft gespeichert.
         */
        esp_err_t apply_config(const wifi_manager::Config& config)
        {
            if (!initialized_ || !started_)
            {
                return ESP_ERR_INVALID_STATE;
            }

            if (!is_valid_config(config))
            {
                return ESP_ERR_INVALID_ARG;
            }

            esp_err_t result = wifi_manager::apply_config(config);

            if (result != ESP_OK)
            {
                return result;
            }

            candidate_config_ = config;
            candidate_available_ = true;
            config_attempt_active_ = true;

            result = configure_station(candidate_config_);

            if (result != ESP_OK)
            {
                restore_previous_config();
                return result;
            }

            result = esp_wifi_set_mode(
                ap_active_ ? WIFI_MODE_APSTA : WIFI_MODE_STA
            );

            if (result != ESP_OK)
            {
                restore_previous_config();
                return result;
            }

            result = esp_wifi_set_config(
                WIFI_IF_STA,
                &station_config_
            );

            if (result != ESP_OK)
            {
                restore_previous_config();
                return result;
            }

            result = esp_timer_start_once(
                config_timer_,
                static_cast<std::uint64_t>(CONFIG_TIMEOUT_MS) * 1000
            );

            if (result != ESP_OK)
            {
                restore_previous_config();
                return result;
            }

            set_state(wifi_service::State::Connecting);

            result = esp_wifi_disconnect();

            if (result != ESP_OK &&
                result != ESP_ERR_WIFI_NOT_STARTED &&
                result != ESP_ERR_WIFI_NOT_CONNECT)
            {
                ESP_LOGW(TAG, "Disconnect before reconfiguration: %s",
                         esp_err_to_name(result));
            }

            result = esp_wifi_connect();

            if (result != ESP_OK)
            {
                restore_previous_config();
                return result;
            }

            ESP_LOGI(TAG, "Testing new WLAN configuration");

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

        /**
         * @brief Prüft den Verbindungszustand.
         */
        bool is_connected()
        {
            return get_state() == wifi_service::State::Connected;
        }

        /**
         * @brief Liefert die aktuelle IPv4-Adresse.
         */
        esp_err_t get_ip_address(char* buffer, std::size_t buffer_size)
        {
            if (buffer == nullptr || buffer_size == 0)
            {
                return ESP_ERR_INVALID_ARG;
            }

            if (!is_connected() || sta_netif_ == nullptr)
            {
                return ESP_ERR_INVALID_STATE;
            }

            esp_netif_ip_info_t ip_info{};

            const esp_err_t result = esp_netif_get_ip_info(
                sta_netif_,
                &ip_info
            );

            if (result != ESP_OK)
            {
                return result;
            }

            char address_buffer[16]{};

            const char* address = esp_ip4addr_ntoa(
                reinterpret_cast<const esp_ip4_addr_t*>(&ip_info.ip),
                address_buffer,
                sizeof(address_buffer)
            );

            if (address == nullptr)
            {
                return ESP_FAIL;
            }

            if (std::strlen(address) + 1 > buffer_size)
            {
                return ESP_ERR_INVALID_SIZE;
            }

            std::strncpy(buffer, address, buffer_size);

            return ESP_OK;
        }

    private:

        /**
         * @brief Prüft die grundlegende Gültigkeit der Konfiguration.
         */
        bool is_valid_config(const wifi_manager::Config& config)
        {
            if (std::memchr(config.ssid, '\0', sizeof(config.ssid)) == nullptr ||
                std::memchr(config.password, '\0', sizeof(config.password)) == nullptr)
            {
                return false;
            }

            if (config.ssid[0] == '\0')
            {
                return false;
            }

            return true;
        }

        /**
         * @brief Überträgt die Konfiguration auf die STA-Schnittstelle.
         */
        esp_err_t configure_station(const wifi_manager::Config& config)
        {
            if (!is_valid_config(config))
            {
                return ESP_ERR_INVALID_ARG;
            }

            station_config_ = {};

            std::memcpy(
                station_config_.sta.ssid,
                config.ssid,
                std::strlen(config.ssid)
            );

            std::memcpy(
                station_config_.sta.password,
                config.password,
                std::strlen(config.password)
            );

            esp_err_t result = esp_wifi_set_mode(
                ap_active_ ? WIFI_MODE_APSTA : WIFI_MODE_STA
            );

            if (result != ESP_OK)
            {
                return result;
            }

            result = esp_wifi_set_config(
                WIFI_IF_STA,
                &station_config_
            );

            if (result != ESP_OK)
            {
                return result;
            }

            if (config.ip_mode == wifi_manager::IpMode::Static)
            {
                esp_netif_ip_info_t ip_info{};

                if (!esp_netif_str_to_ip4(config.ip_address, &ip_info.ip) ||
                    !esp_netif_str_to_ip4(config.subnet_mask, &ip_info.netmask) ||
                    !esp_netif_str_to_ip4(config.gateway, &ip_info.gw))
                {
                    return ESP_ERR_INVALID_ARG;
                }

                result = esp_netif_dhcpc_stop(sta_netif_);

                if (result != ESP_OK &&
                    result != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED)
                {
                    return result;
                }

                result = esp_netif_set_ip_info(sta_netif_, &ip_info);

                if (result != ESP_OK)
                {
                    return result;
                }
            }
            else
            {
                result = esp_netif_dhcpc_start(sta_netif_);

                if (result != ESP_OK &&
                    result != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STARTED)
                {
                    return result;
                }
            }

            return ESP_OK;
        }

        /**
         * @brief Verarbeitet WLAN- und IP-Ereignisse.
         */
        static void event_handler(
            void* argument,
            esp_event_base_t event_base,
            std::int32_t event_id,
            void* event_data)
        {
            auto* self = static_cast<WifiController*>(argument);

            if (event_base == WIFI_EVENT)
            {
                switch (event_id)
                {
                    case WIFI_EVENT_STA_START:
                        if (self->config_available_ ||
                            self->candidate_available_)
                        {
                            self->connect();
                        }
                        break;

                    case WIFI_EVENT_STA_DISCONNECTED:
                        self->handle_disconnect();
                        break;

                    default:
                        break;
                }
            }
            else if (event_base == IP_EVENT &&
                     event_id == IP_EVENT_STA_GOT_IP)
            {
                self->handle_got_ip();
            }
        }

        /**
         * @brief Startet einen Verbindungsversuch.
         */
        void connect()
        {
            const esp_err_t result = esp_wifi_connect();

            if (result != ESP_OK)
            {
                ESP_LOGW(TAG, "Connection request failed: %s",
                         esp_err_to_name(result));

                schedule_reconnect();
            }
            else
            {
                set_state(wifi_service::State::Connecting);
            }
        }

        /**
         * @brief Behandelt den Verbindungsverlust.
         */
        void handle_disconnect()
        {
            if (config_attempt_active_)
            {
                set_state(wifi_service::State::Disconnected);
                return;
            }

            if (!config_available_)
            {
                return;
            }

            set_state(wifi_service::State::Disconnected);
            schedule_reconnect();
        }

        /**
         * @brief Behandelt eine erfolgreich zugewiesene IP-Adresse.
         */
        void handle_got_ip()
        {
            reconnect_attempt_ = 0;

            if (reconnect_timer_ != nullptr)
            {
                esp_timer_stop(reconnect_timer_);
            }

            if (config_attempt_active_ && candidate_available_)
            {
                esp_timer_stop(config_timer_);

                const esp_err_t result =
                    wifi_manager::save_config(candidate_config_);

                if (result != ESP_OK)
                {
                    ESP_LOGE(TAG, "Could not save new WLAN configuration: %s",
                             esp_err_to_name(result));

                    restore_previous_config();
                    return;
                }

                config_available_ = true;
                candidate_available_ = false;
                config_attempt_active_ = false;

                ESP_LOGI(TAG, "New WLAN configuration saved");
            }

            set_state(wifi_service::State::Connected);

            if (ap_active_)
            {
                stop_setup_ap();
            }
        }

        /**
         * @brief Plant einen erneuten Verbindungsversuch.
         */
        void schedule_reconnect()
        {
            if (reconnect_timer_ == nullptr || !started_)
            {
                return;
            }

            const std::uint32_t exponent =
                std::min<std::uint32_t>(reconnect_attempt_, 5U);

            const std::uint32_t delay_ms = std::min<std::uint32_t>(
                RECONNECT_INITIAL_MS << exponent,
                RECONNECT_MAX_MS
            );

            if (reconnect_attempt_ < 5)
            {
                ++reconnect_attempt_;
            }

            const esp_err_t stop_result =
                esp_timer_stop(reconnect_timer_);

            if (stop_result != ESP_OK &&
                stop_result != ESP_ERR_INVALID_STATE)
            {
                ESP_LOGE(TAG, "Reconnect timer stop failed: %s",
                         esp_err_to_name(stop_result));
                return;
            }

            const esp_err_t result = esp_timer_start_once(
                reconnect_timer_,
                static_cast<std::uint64_t>(delay_ms) * 1000
            );

            if (result != ESP_OK)
            {
                ESP_LOGE(TAG, "Reconnect timer start failed: %s",
                         esp_err_to_name(result));
            }
        }

        /**
         * @brief Callback des Wiederverbindungstimers.
         */
        static void reconnect_timer_callback(void* argument)
        {
            auto* self = static_cast<WifiController*>(argument);
            self->connect();
        }

        /**
         * @brief Zeitüberschreitung beim Test einer neuen Konfiguration.
         */
        static void config_timeout_callback(void* argument)
        {
            auto* self = static_cast<WifiController*>(argument);

            if (self->config_attempt_active_)
            {
                ESP_LOGW(TAG, "New WLAN configuration timed out");
                self->restore_previous_config();
            }
        }

        /**
         * @brief Stellt die vorherige Konfiguration wieder her.
         */
        void restore_previous_config()
        {
            esp_timer_stop(config_timer_);

            config_attempt_active_ = false;
            candidate_available_ = false;

            wifi_manager::discard_config();

            if (config_available_)
            {
                wifi_manager::Config old_config{};

                if (wifi_manager::get_config(old_config) == ESP_OK)
                {
                    configure_station(old_config);

                    esp_wifi_set_mode(
                        ap_active_ ? WIFI_MODE_APSTA : WIFI_MODE_STA
                    );

                    esp_wifi_set_config(
                        WIFI_IF_STA,
                        &station_config_
                    );

                    esp_wifi_connect();
                }
            }
            else
            {
                start_setup_ap();
                set_state(wifi_service::State::PortalActive);
            }
        }

        /**
         * @brief Ändert den Zustand und veröffentlicht ein Ereignis.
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

            if (!changed || !event_loop_ready_)
            {
                return;
            }

            const esp_err_t result = esp_event_post(
                wifi_service::WIFI_SERVICE_EVENT,
                wifi_service::WIFI_EVENT_STATE_CHANGED,
                nullptr,
                0,
                0
            );

            if (result != ESP_OK)
            {
                ESP_LOGW(TAG, "State event post failed: %s",
                         esp_err_to_name(result));
            }
        }

        /**
         * @brief Behandelt Initialisierungsfehler.
         */
        esp_err_t fail(esp_err_t error)
        {
            ESP_LOGE(TAG, "Initialization failed: %s",
                     esp_err_to_name(error));

            cleanup();
            set_state(wifi_service::State::Error);

            return error;
        }

        /**
         * @brief Gibt die vom Dienst angelegten Ressourcen frei.
         */
        void cleanup()
        {
            if (reconnect_timer_ != nullptr)
            {
                esp_timer_stop(reconnect_timer_);
                esp_timer_delete(reconnect_timer_);
                reconnect_timer_ = nullptr;
            }

            if (config_timer_ != nullptr)
            {
                esp_timer_stop(config_timer_);
                esp_timer_delete(config_timer_);
                config_timer_ = nullptr;
            }

            if (ip_event_instance_ != nullptr)
            {
                esp_event_handler_instance_unregister(
                    IP_EVENT,
                    ESP_EVENT_ANY_ID,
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

            if (sta_netif_ != nullptr)
            {
                esp_netif_destroy_default_wifi(sta_netif_);
                sta_netif_ = nullptr;
            }

            initialized_ = false;
        }

        SemaphoreHandle_t mutex_ = nullptr;

        esp_netif_t* sta_netif_ = nullptr;

        esp_event_handler_instance_t wifi_event_instance_ = nullptr;
        esp_event_handler_instance_t ip_event_instance_ = nullptr;

        esp_timer_handle_t reconnect_timer_ = nullptr;
        esp_timer_handle_t config_timer_ = nullptr;

        wifi_config_t station_config_{};
        
        wifi_manager::Config candidate_config_{};

        wifi_service::State state_ = wifi_service::State::Uninitialized;

        std::uint32_t reconnect_attempt_ = 0;

        bool event_loop_ready_ = false;
        bool wifi_initialized_ = false;
        bool initialized_ = false;
        bool started_ = false;
        bool config_available_ = false;
        bool candidate_available_ = false;
        bool config_attempt_active_ = false;
        bool ap_active_ = false;
    };

    WifiController controller;
}

namespace wifi_service
{
    esp_err_t init() { return controller.init(); }

    esp_err_t start() { return controller.start(); }

    esp_err_t start_setup_ap() { return controller.start_setup_ap(); }
    
    esp_err_t stop_setup_ap() { return controller.stop_setup_ap(); }

    esp_err_t apply_config(const wifi_manager::Config& config)
    {
        return controller.apply_config(config);
    }

    wifi_service::State get_state() { return controller.get_state(); }

    bool is_connected() { return controller.is_connected();}

    esp_err_t get_ip_address(char* buffer, std::size_t buffer_size)
    {
        return controller.get_ip_address(buffer, buffer_size);
    }
}
