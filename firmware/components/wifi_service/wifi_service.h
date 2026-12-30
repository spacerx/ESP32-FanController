/**
 * @file wifi_service.h
 * @brief Öffentliche Schnittstelle des zentralen WLAN-Dienstes.
 *
 * Der WLAN-Dienst verwaltet den vollständigen Lebenszyklus der Station-Verbindung.
 * Er lädt und speichert die Zugangsdaten, startet die Verbindung und führt
 * Wiederverbindungsversuche selbstständig aus.
 *
 * Andere Anwendungskomponenten greifen ausschließlich über diese Schnittstelle
 * auf den WLAN-Dienst zu. Der WLAN-Manager wird intern vom Dienst verwendet.
 */

#pragma once

#include "esp_err.h"

namespace wifi_service
{
    /**
     * @brief Initialisiert die WLAN-Schnittstelle.
     * @return ESP_OK bei erfolgreicher Initialisierung.
     */
    esp_err_t init();
}