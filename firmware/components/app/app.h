
#pragma once

#include <cstdint>

namespace app
{
    enum class State : std::uint8_t
    {
        Uninitialized,
        Initialized,
        Running,
        RestartRequested,
        Error
    };

    esp_err_t init();
    esp_err_t start();

    State get_state();
    esp_err_t request_restart();
}
