#pragma once

#include "esp_err.h"

namespace webserver
{
    /**
     * @brief Startet den HTTP-Webserver.
     * @return ESP_OK bei Erfolg, sonst Fehlercode.
     */
    esp_err_t start();

    /**
     * @brief Beendet den HTTP-Webserver.
     */
    void stop();
}