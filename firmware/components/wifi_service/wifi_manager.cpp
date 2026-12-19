
/**
 * @file wifi_manager.cpp
 * @brief Implementierung der internen WLAN-Verwaltung.
 *
 * Verantwortlich für:
 * - Initialisierung des NVS-Zugriffs.
 * - Laden und Speichern der WLAN-Konfiguration.
 * - Prüfung der Konfigurationsdaten.
 * - Verwaltung temporärer Konfigurationsänderungen.
 *
 * HTTP-Server, Access-Point und WLAN-Scan werden
 * in den nächsten Implementierungsschritten ergänzt.
 */

#include "wifi_manager.h"

#include <cstring>

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

namespace
{
    constexpr char TAG[] = "WIFI_MANAGER";

    constexpr char NVS_NAMESPACE[] = "wifi_config";
    constexpr char NVS_KEY[] = "config";

    constexpr std::uint8_t CONFIG_VERSION = 1;

    wifi_manager::Config current_config{};
    wifi_manager::Config pending_config{};

    bool config_available = false;
    bool pending_available = false;
    bool initialized = false;

    /**
     * @brief Prüft, ob ein Zeichenfeld nullterminiert ist.
     */
    bool is_terminated(const char* value, std::size_t size)
    {
        return std::memchr(value, '\0', size) != nullptr;
    }

    /**
     * @brief Prüft die grundlegende Gültigkeit einer Konfiguration.
     */
    bool is_valid(const wifi_manager::Config& config)
    {
        if (config.version != CONFIG_VERSION)
            return false;

        if (config.ip_mode != wifi_manager::IpMode::Dhcp &&
            config.ip_mode != wifi_manager::IpMode::Static)
            return false;

        if (!is_terminated(config.ssid, sizeof(config.ssid)) ||
            !is_terminated(config.password, sizeof(config.password)) ||
            !is_terminated(config.ip_address, sizeof(config.ip_address)) ||
            !is_terminated(config.subnet_mask, sizeof(config.subnet_mask)) ||
            !is_terminated(config.gateway, sizeof(config.gateway)) ||
            !is_terminated(config.dns1, sizeof(config.dns1)) ||
            !is_terminated(config.dns2, sizeof(config.dns2)))
        {
            return false;
        }

        if (config.ssid[0] == '\0')
            return false;

        if (config.ip_mode == wifi_manager::IpMode::Static)
        {
            if (config.ip_address[0] == '\0' ||
                config.subnet_mask[0] == '\0' ||
                config.gateway[0] == '\0')
            {
                return false;
            }
        }

        return true;
    }

    /**
     * @brief Lädt die WLAN-Konfiguration aus NVS.
     */
    esp_err_t load_config(wifi_manager::Config& config)
    {
        nvs_handle_t handle;

        esp_err_t err = nvs_open(
            NVS_NAMESPACE,
            NVS_READONLY,
            &handle
        );

        if (err != ESP_OK)
            return err;

        std::size_t size = sizeof(config);

        err = nvs_get_blob(
            handle,
            NVS_KEY,
            &config,
            &size
        );

        nvs_close(handle);

        if (err != ESP_OK)
            return err;

        if (size != sizeof(config))
            return ESP_ERR_INVALID_SIZE;

        if (!is_valid(config))
            return ESP_ERR_INVALID_ARG;

        return ESP_OK;
    }

    /**
     * @brief Schreibt eine WLAN-Konfiguration in NVS.
     */
    esp_err_t store_config(const wifi_manager::Config& config)
    {
        if (!is_valid(config))
            return ESP_ERR_INVALID_ARG;

        nvs_handle_t handle;

        esp_err_t err = nvs_open(
            NVS_NAMESPACE,
            NVS_READWRITE,
            &handle
        );

        if (err != ESP_OK)
            return err;

        err = nvs_set_blob(
            handle,
            NVS_KEY,
            &config,
            sizeof(config)
        );

        if (err == ESP_OK)
            err = nvs_commit(handle);

        nvs_close(handle);

        return err;
    }
}

namespace wifi_manager
{
    esp_err_t init()
    {
        if (initialized)
            return ESP_OK;

        /**
         * NVS wird nicht automatisch gelöscht oder formatiert.
         * Fehler bei der Initialisierung werden an den Aufrufer
         * weitergegeben.
         */
        esp_err_t err = nvs_flash_init();

        if (err != ESP_OK)
        {
            ESP_LOGE(TAG, "NVS initialization failed: %s",
                     esp_err_to_name(err));

            return err;
        }

        Config loaded_config{};

        err = load_config(loaded_config);

        if (err == ESP_OK)
        {
            current_config = loaded_config;
            config_available = true;

            ESP_LOGI(TAG, "WLAN configuration loaded");
        }
        else if (err == ESP_ERR_NVS_NOT_FOUND)
        {
            config_available = false;

            ESP_LOGI(TAG, "No WLAN configuration available");
        }
        else
        {
            ESP_LOGE(TAG, "WLAN configuration could not be loaded: %s",
                     esp_err_to_name(err));

            return err;
        }

        initialized = true;

        return ESP_OK;
    }

    bool has_config()
    {
        return config_available;
    }

    esp_err_t get_config(Config& config)
    {
        if (!initialized)
            return ESP_ERR_INVALID_STATE;

        if (!config_available)
            return ESP_ERR_NVS_NOT_FOUND;

        config = current_config;

        return ESP_OK;
    }

    esp_err_t apply_config(const Config& config)
    {
        if (!initialized)
            return ESP_ERR_INVALID_STATE;

        if (!is_valid(config))
            return ESP_ERR_INVALID_ARG;

        pending_config = config;
        pending_available = true;

        ESP_LOGI(TAG, "New WLAN configuration received");

        return ESP_OK;
    }

    esp_err_t save_config(const Config& config)
    {
        if (!initialized)
            return ESP_ERR_INVALID_STATE;

        if (!is_valid(config))
            return ESP_ERR_INVALID_ARG;

        esp_err_t err = store_config(config);

        if (err != ESP_OK)
        {
            ESP_LOGE(TAG, "Saving WLAN configuration failed: %s",
                     esp_err_to_name(err));

            return err;
        }

        current_config = config;
        config_available = true;

        pending_config = {};
        pending_available = false;

        ESP_LOGI(TAG, "WLAN configuration saved");

        return ESP_OK;
    }

    esp_err_t discard_config()
    {
        if (!initialized)
            return ESP_ERR_INVALID_STATE;

        pending_config = {};
        pending_available = false;

        ESP_LOGI(TAG, "Pending WLAN configuration discarded");

        return ESP_OK;
    }

    esp_err_t clear_config()
    {
        if (!initialized)
            return ESP_ERR_INVALID_STATE;

        nvs_handle_t handle;

        esp_err_t err = nvs_open(
            NVS_NAMESPACE,
            NVS_READWRITE,
            &handle
        );

        if (err != ESP_OK)
            return err;

        err = nvs_erase_key(handle, NVS_KEY);

        if (err == ESP_OK)
            err = nvs_commit(handle);

        nvs_close(handle);

        if (err == ESP_OK)
        {
            current_config = {};
            pending_config = {};

            config_available = false;
            pending_available = false;

            ESP_LOGI(TAG, "WLAN configuration cleared");
        }

        return err;
    }

    /*
     * Die folgenden Funktionen werden im nächsten Schritt
     * mit HTTP-Server, WLAN-Scan und WLAN-Steuerung umgesetzt.
     */
}
