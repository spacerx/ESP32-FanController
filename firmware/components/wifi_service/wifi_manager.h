/**
 * @file wifi_manager.h
 * @brief Öffentliche Schnittstelle für den temporären WLAN-Einrichtungszugang.
 *
 * Der WLAN-Manager stellt ausschließlich den Access Point und das Webportal
 * bereit. Die Verwaltung der Router-Verbindung und der Zugangsdaten bleibt
 * Aufgabe des wifi_service.
 */

#pragma once

#include "esp_err.h"

namespace wifi_manager
{
    /**
     * @brief Feste Einstellungen des temporären Einrichtungs-Access-Points.
     */
    namespace settings
    {
        constexpr char AP_SSID[] = "FanController-Setup";
        constexpr unsigned char AP_CHANNEL = 1;
        constexpr unsigned char AP_MAX_CONNECTIONS = 2;

        constexpr char AP_IP_ADDRESS[] = "192.168.4.1";
        constexpr char AP_GATEWAY[] = "192.168.4.1";
        constexpr char AP_NETMASK[] = "255.255.255.0";

        constexpr unsigned int PORTAL_TIMEOUT_SECONDS = 800;
    }

    esp_err_t handle_credentials();
}
