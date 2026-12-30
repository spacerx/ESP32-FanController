/**
 * @file app.h
 * @brief Öffentliche Schnittstelle der Anwendung.
 */

#pragma once

#include "esp_err.h"

namespace app
{
    esp_err_t init();
    
    esp_err_t start();
}
