
/**
 * @file app_main.cpp
 * @brief Einstiegspunkt der ESP32-Firmware.
 *
 * ESP-IDF ruft app_main() nach der Systeminitialisierung auf.
 *
 * Die Funktion übergibt die Kontrolle an unsere zentrale
 * App-Komponente. Die eigentliche Anwendungslogik befindet
 * sich in der App-Komponente.
 */

#include "app.h"

#include "esp_log.h"

namespace
{
    constexpr char TAG[] = "MAIN";
}

/**
 * @brief ESP-IDF Programmeinstieg.
 *
 * Initialisiert und startet die zentrale App-Steuerung.
 *
 * Bei einem Fehler wird die Firmware über ESP_ERROR_CHECK()
 * angehalten, statt mit einer unvollständigen Initialisierung
 * weiterzulaufen.
 */
extern "C" void app_main(void)
{
    ESP_LOGI(TAG, "ESP32 Matter Platform starting");

    ESP_ERROR_CHECK(app::init());
    ESP_ERROR_CHECK(app::start());

    ESP_LOGI(TAG, "Application startup completed");
}
