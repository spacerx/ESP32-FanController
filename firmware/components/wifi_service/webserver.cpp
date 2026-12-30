
/**
 * @file webserver.cpp
 * @brief HTTP-Webserver für das WLAN-Konfigurationsportal.
 *
 * Der Webserver stellt die eingebettete HTML-Oberfläche einschließlich
 * CSS und JavaScript bereit und verarbeitet deren API-Anfragen.
 *
 * Aufgaben:
 * - Ausliefern der statischen Webdateien.
 * - Durchführen und Bereitstellen von WLAN-Scans.
 * - Entgegennehmen und Prüfen der WLAN-Konfiguration.
 * - Bereitstellen des aktuellen WLAN-Verbindungsstatus.
 *
 * Der Webserver übernimmt weder die dauerhafte Speicherung der Zugangsdaten
 * noch die Verwaltung der eigentlichen WLAN-Verbindung.
 */
#include "webserver.h"

#include <cstring>
#include <new>

#include "cJSON.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_wifi.h"

namespace webserver
{
    namespace
    {
        /** @brief Log-Tag für den HTTP-Webserver. */
        constexpr char TAG[] = "WEBSERVER";

        /** @brief Eingebettete HTML-Startseite. */
        extern const unsigned char index_html_start[] asm("_binary_index_html_start");
        extern const unsigned char index_html_end[] asm("_binary_index_html_end");

        /** @brief Eingebettete CSS-Datei. */
        extern const unsigned char style_css_start[] asm("_binary_style_css_start");
        extern const unsigned char style_css_end[] asm("_binary_style_css_end");

        /** @brief Eingebettete JavaScript-Datei. */
        extern const unsigned char wifi_setup_js_start[] asm("_binary_wifi_setup_js_start");
        extern const unsigned char wifi_setup_js_end[] asm("_binary_wifi_setup_js_end");

        /** @brief Handle des laufenden HTTP-Servers. */
        httpd_handle_t server = nullptr;

        /**
         * @brief Sendet eine JSON-Fehlermeldung an den Browser.
         *
         * Die Fehlermeldung wird einheitlich als JSON übertragen, damit
         * das JavaScript sie unabhängig vom HTTP-Status auswerten kann.
         *
         * @param request Aktuelle HTTP-Anfrage.
         * @param status HTTP-Fehlerstatus.
         * @param message Verständliche Fehlermeldung.
         * @return Ergebnis der HTTP-Antwort.
         */
        esp_err_t send_json_error(httpd_req_t* request, httpd_err_code_t status, const char* message)
        {
            cJSON* root = cJSON_CreateObject();

            if (root == nullptr)
            {
                return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON-Speicherfehler");
            }

            cJSON_AddStringToObject(root, "message", message);

            char* json = cJSON_PrintUnformatted(root);
            cJSON_Delete(root);

            if (json == nullptr)
            {
                return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON-Erzeugung fehlgeschlagen");
            }

            httpd_resp_set_status(request, status == HTTPD_400_BAD_REQUEST ? "400 Bad Request" : "500 Internal Server Error");
            httpd_resp_set_type(request, "application/json");
            esp_err_t result = httpd_resp_sendstr(request, json);

            cJSON_free(json);

            return result;
        }

        /**
         * @brief Liefert die eingebettete HTML-Startseite aus.
         * @param request HTTP-Anfrage des Browsers.
         * @return Ergebnis der HTTP-Antwort.
         */
        esp_err_t index_handler(httpd_req_t* request)
        {
            httpd_resp_set_type(request, "text/html; charset=utf-8");

            return httpd_resp_send(
                request,
                reinterpret_cast<const char*>(index_html_start),
                index_html_end - index_html_start - 1
            );
        }

        /**
         * @brief Liefert die eingebettete CSS-Datei aus.
         * @param request HTTP-Anfrage des Browsers.
         * @return Ergebnis der HTTP-Antwort.
         */
        esp_err_t style_handler(httpd_req_t* request)
        {
            httpd_resp_set_type(request, "text/css; charset=utf-8");

            return httpd_resp_send(
                request,
                reinterpret_cast<const char*>(style_css_start),
                style_css_end - style_css_start - 1
            );
        }

        /**
         * @brief Liefert die eingebettete JavaScript-Datei aus.
         * @param request HTTP-Anfrage des Browsers.
         * @return Ergebnis der HTTP-Antwort.
         */
        esp_err_t js_handler(httpd_req_t* request)
        {
            const size_t file_size = wifi_setup_js_end - wifi_setup_js_start - 1;

            ESP_LOGI(TAG, "JavaScript-Datei wird angefordert (%u Bytes)", static_cast<unsigned int>(file_size));
            httpd_resp_set_type(request, "application/javascript; charset=utf-8");

            return httpd_resp_send(
                request,
                reinterpret_cast<const char*>(wifi_setup_js_start),
                file_size
            );
        }

        /**
         * @brief Führt einen WLAN-Scan aus und liefert die gefundenen Netze.
         *
         * Der Scan wird synchron ausgeführt. Währenddessen wartet der
         * HTTP-Handler auf das Scan-Ergebnis. Die Scan-Funktion wird deshalb
         * nur durch eine konkrete Anfrage der Weboberfläche aufgerufen.
         *
         * @param request HTTP-Anfrage des Browsers.
         * @return Ergebnis der HTTP-Antwort.
         */
        esp_err_t scan_handler(httpd_req_t* request)
        {
            ESP_LOGI(TAG, "HTTP-Anfrage: WLAN-Scan gestartet");
            
            wifi_scan_config_t scan_config{};

            esp_err_t result = esp_wifi_scan_start(&scan_config, true);

            if (result != ESP_OK)
            {
                ESP_LOGE(TAG, "WLAN-Scan fehlgeschlagen: %s", esp_err_to_name(result));
                return send_json_error(request, HTTPD_500_INTERNAL_SERVER_ERROR, "WLAN-Suche fehlgeschlagen");
            }

            uint16_t ap_count = 0;
            result = esp_wifi_scan_get_ap_num(&ap_count);

            if (result != ESP_OK)
            {
                ESP_LOGE(TAG, "Anzahl der WLAN-Netze konnte nicht gelesen werden");
                return send_json_error(request, HTTPD_500_INTERNAL_SERVER_ERROR, "Scan-Ergebnis nicht verfügbar");
            }

            // Speicher nur reservieren, wenn tatsächlich Netze gefunden wurden.
            wifi_ap_record_t* ap_records = nullptr;

            if (ap_count > 0)
            {
                ap_records = new (std::nothrow) wifi_ap_record_t[ap_count];

                if (ap_records == nullptr)
                {
                    return send_json_error(request, HTTPD_500_INTERNAL_SERVER_ERROR, "Speicherfehler");
                }

                result = esp_wifi_scan_get_ap_records(&ap_count, ap_records);

                if (result != ESP_OK)
                {
                    delete[] ap_records;
                    ESP_LOGE(TAG, "Scan-Ergebnisse konnten nicht gelesen werden");
                    return send_json_error(request, HTTPD_500_INTERNAL_SERVER_ERROR, "Scan-Ergebnis nicht lesbar");
                }
            }

            cJSON* root = cJSON_CreateObject();

            if (root == nullptr)
            {
                delete[] ap_records;
                return send_json_error(request, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON-Speicherfehler");
            }

            cJSON* networks = cJSON_AddArrayToObject(root, "networks");

            if (networks == nullptr)
            {
                delete[] ap_records;
                cJSON_Delete(root);
                return send_json_error(request, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON-Speicherfehler");
            }

            // Jedes gefundene WLAN mit SSID und Signalstärke übernehmen.
            for (uint16_t i = 0; i < ap_count; i++)
            {
                cJSON* network = cJSON_CreateObject();

                if (network == nullptr)
                {
                    delete[] ap_records;
                    cJSON_Delete(root);
                    return send_json_error(request, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON-Speicherfehler");
                }

                cJSON_AddStringToObject(network, "ssid", reinterpret_cast<const char*>(ap_records[i].ssid));
                cJSON_AddNumberToObject(network, "rssi", ap_records[i].rssi);
                cJSON_AddItemToArray(networks, network);
            }

            delete[] ap_records;

            char* json = cJSON_PrintUnformatted(root);
            cJSON_Delete(root);

            if (json == nullptr)
            {
                return send_json_error(request, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON-Erzeugung fehlgeschlagen");
            }

            httpd_resp_set_type(request, "application/json");
            result = httpd_resp_sendstr(request, json);
            cJSON_free(json);

            ESP_LOGI(TAG, "WLAN-Scan abgeschlossen: %u Netze gefunden", static_cast<unsigned int>(ap_count));

            return result;
        }

        /**
         * @brief Nimmt WLAN-Zugangsdaten und IP-Einstellungen entgegen.
         *
         * Der Request wird vollständig eingelesen und anschließend als JSON
         * ausgewertet. Die Daten werden auf Vollständigkeit geprüft.
         *
         * Eine dauerhafte Speicherung oder Verbindungsherstellung findet
         * in dieser Funktion ausdrücklich noch nicht statt.
         *
         * @param request HTTP-Anfrage des Browsers.
         * @return Ergebnis der HTTP-Antwort.
         */
        esp_err_t connect_handler(httpd_req_t* request)
        {
            constexpr size_t MAX_REQUEST_SIZE = 1024;

            if (request->content_len <= 0 || request->content_len > MAX_REQUEST_SIZE)
            {
                return send_json_error(request, HTTPD_400_BAD_REQUEST, "Ungültige Datenlänge");
            }

            // Zusätzlichen Platz für das abschließende Nullzeichen reservieren.
            char* buffer = new (std::nothrow) char[request->content_len + 1];

            if (buffer == nullptr)
            {
                return send_json_error(request, HTTPD_500_INTERNAL_SERVER_ERROR, "Speicherfehler");
            }

            // HTTP-Request vollständig einlesen, da TCP-Daten auf mehrere
            // Empfangsvorgänge verteilt sein können.
            size_t total_received = 0;

            while (total_received < static_cast<size_t>(request->content_len))
            {
                int received = httpd_req_recv(
                    request,
                    buffer + total_received,
                    request->content_len - total_received
                );

                if (received <= 0)
                {
                    delete[] buffer;
                    return send_json_error(request, HTTPD_400_BAD_REQUEST, "Daten konnten nicht vollständig gelesen werden");
                }

                total_received += static_cast<size_t>(received);
            }

            buffer[total_received] = '\0';

            cJSON* root = cJSON_Parse(buffer);
            delete[] buffer;

            if (root == nullptr)
            {
                return send_json_error(request, HTTPD_400_BAD_REQUEST, "Ungültiges JSON");
            }

            cJSON* ssid = cJSON_GetObjectItemCaseSensitive(root, "ssid");
            cJSON* password = cJSON_GetObjectItemCaseSensitive(root, "password");
            cJSON* ip_mode = cJSON_GetObjectItemCaseSensitive(root, "ip_mode");

            // Pflichtfelder und deren Datentypen prüfen.
            bool valid = cJSON_IsString(ssid) && cJSON_IsString(password) && cJSON_IsString(ip_mode);

            if (!valid)
            {
                cJSON_Delete(root);
                return send_json_error(request, HTTPD_400_BAD_REQUEST, "Pflichtfelder fehlen oder sind ungültig");
            }

            if (strlen(ssid->valuestring) == 0 || strlen(ssid->valuestring) > 32 || strlen(password->valuestring) > 64)
            {
                cJSON_Delete(root);
                return send_json_error(request, HTTPD_400_BAD_REQUEST, "SSID oder Passwort hat eine ungültige Länge");
            }

            // Nur die beiden vorgesehenen IP-Betriebsarten akzeptieren.
            bool use_dhcp = strcmp(ip_mode->valuestring, "dhcp") == 0;
            bool use_static = strcmp(ip_mode->valuestring, "static") == 0;

            if (!use_dhcp && !use_static)
            {
                cJSON_Delete(root);
                return send_json_error(request, HTTPD_400_BAD_REQUEST, "Ungültiger IP-Modus");
            }

            // Bei statischer IP müssen die erforderlichen Felder vorhanden sein.
            if (use_static)
            {
                cJSON* ip = cJSON_GetObjectItemCaseSensitive(root, "ip");
                cJSON* netmask = cJSON_GetObjectItemCaseSensitive(root, "netmask");
                cJSON* gateway = cJSON_GetObjectItemCaseSensitive(root, "gateway");

                bool static_valid =
                    cJSON_IsString(ip) &&
                    cJSON_IsString(netmask) &&
                    cJSON_IsString(gateway) &&
                    strlen(ip->valuestring) > 0 &&
                    strlen(netmask->valuestring) > 0 &&
                    strlen(gateway->valuestring) > 0;

                if (!static_valid)
                {
                    cJSON_Delete(root);
                    return send_json_error(request, HTTPD_400_BAD_REQUEST, "Angaben für statische IP fehlen");
                }
            }

            ESP_LOGI(TAG, "WLAN-Konfiguration empfangen: SSID=%s, IP-Modus=%s", ssid->valuestring, ip_mode->valuestring);

            cJSON_Delete(root);

            // Die tatsächliche Übernahme und Speicherung erfolgt später
            // durch wifi_service. Hier wird nur der Empfang bestätigt.
            httpd_resp_set_type(request, "application/json");

            return httpd_resp_sendstr(
                request,
                "{\"message\":\"WLAN-Konfiguration wurde empfangen und geprüft.\"}"
            );
        }

        /**
         * @brief Liefert den aktuellen Verbindungsstatus der Station.
         *
         * Im Setup-Modus ist die Station normalerweise noch nicht mit
         * einem Router verbunden. In diesem Fall wird false zurückgegeben.
         *
         * @param request HTTP-Anfrage des Browsers.
         * @return Ergebnis der HTTP-Antwort.
         */
        esp_err_t status_handler(httpd_req_t* request)
        {
            wifi_ap_record_t ap_info{};
            esp_err_t result = esp_wifi_sta_get_ap_info(&ap_info);

            const char* json = result == ESP_OK
                ? "{\"connected\":true}"
                : "{\"connected\":false}";

            httpd_resp_set_type(request, "application/json");

            return httpd_resp_sendstr(request, json);
        }

        /**
         * @brief Registriert einen HTTP-Endpunkt beim Webserver.
         * @param uri Konfiguration des zu registrierenden Endpunkts.
         * @return ESP_OK bei Erfolg, sonst Fehlercode.
         */
        esp_err_t register_uri(httpd_uri_t* uri)
        {
            esp_err_t result = httpd_register_uri_handler(server, uri);

            if (result != ESP_OK)
            {
                ESP_LOGE(TAG, "URI konnte nicht registriert werden: %s", uri->uri);
            }

            return result;
        }
    }

    /**
     * @brief Startet den HTTP-Server und registriert alle Endpunkte.
     *
     * Die Startseite und deren Ressourcen werden über GET-Anfragen
     * ausgeliefert. Die API-Endpunkte stellen WLAN-Scan, Statusabfrage
     * und Entgegennahme der Konfiguration bereit.
     *
     * Bei einem Fehler während der Registrierung wird der bereits
     * gestartete HTTP-Server wieder beendet.
     *
     * @return ESP_OK bei erfolgreichem Start, sonst Fehlercode.
     */
    esp_err_t start()
    {
        // Einen bereits laufenden Server nicht erneut starten.
        if (server != nullptr)
        {
            return ESP_OK;
        }

        httpd_config_t config = HTTPD_DEFAULT_CONFIG();
        config.max_open_sockets = 7;
        config.max_uri_handlers = 8;
        config.lru_purge_enable = true;

        esp_err_t result = httpd_start(&server, &config);

        if (result != ESP_OK)
        {
            ESP_LOGE(TAG, "Webserver konnte nicht gestartet werden: %s", esp_err_to_name(result));
            server = nullptr;
            return result;
        }

        // Root-Adresse auf dieselbe Startseite leiten.
        httpd_uri_t root_uri{};
        root_uri.uri = "/";
        root_uri.method = HTTP_GET;
        root_uri.handler = index_handler;
        root_uri.user_ctx = nullptr;

        result = register_uri(&root_uri);

        if (result != ESP_OK)
        {
            stop();
            return result;
        }

        // Startseite unter /index.html registrieren.
        httpd_uri_t index_uri{};
        index_uri.uri = "/index.html";
        index_uri.method = HTTP_GET;
        index_uri.handler = index_handler;
        index_uri.user_ctx = nullptr;

        result = register_uri(&index_uri);

        if (result != ESP_OK)
        {
            stop();
            return result;
        }

        // Stylesheet registrieren.
        httpd_uri_t style_uri{};
        style_uri.uri = "/style.css";
        style_uri.method = HTTP_GET;
        style_uri.handler = style_handler;
        style_uri.user_ctx = nullptr;

        result = register_uri(&style_uri);

        if (result != ESP_OK)
        {
            stop();
            return result;
        }

        // JavaScript-Datei registrieren.
        httpd_uri_t js_uri{};
        js_uri.uri = "/wifi_setup.js";
        js_uri.method = HTTP_GET;
        js_uri.handler = js_handler;
        js_uri.user_ctx = nullptr;

        result = register_uri(&js_uri);

        if (result != ESP_OK)
        {
            stop();
            return result;
        }

        // WLAN-Scan registrieren.
        httpd_uri_t scan_uri{};
        scan_uri.uri = "/api/scan";
        scan_uri.method = HTTP_GET;
        scan_uri.handler = scan_handler;
        scan_uri.user_ctx = nullptr;

        result = register_uri(&scan_uri);

        if (result != ESP_OK)
        {
            stop();
            return result;
        }

        // Übermittlung der WLAN-Konfiguration registrieren.
        httpd_uri_t connect_uri{};
        connect_uri.uri = "/api/connect";
        connect_uri.method = HTTP_POST;
        connect_uri.handler = connect_handler;
        connect_uri.user_ctx = nullptr;

        result = register_uri(&connect_uri);

        if (result != ESP_OK)
        {
            stop();
            return result;
        }

        // Statusabfrage registrieren.
        httpd_uri_t status_uri{};
        status_uri.uri = "/api/status";
        status_uri.method = HTTP_GET;
        status_uri.handler = status_handler;
        status_uri.user_ctx = nullptr;

        result = register_uri(&status_uri);

        if (result != ESP_OK)
        {
            stop();
            return result;
        }

        ESP_LOGI(TAG, "Webserver gestartet");

        return ESP_OK;
    }

    /**
     * @brief Beendet den HTTP-Server.
     *
     * Der Server wird nur beendet, wenn er zuvor erfolgreich gestartet wurde.
     * Nach dem Beenden wird das Handle zurückgesetzt, damit ein späterer
     * erneuter Start möglich ist.
     */
    void stop()
    {
        if (server != nullptr)
        {
            httpd_stop(server);
            server = nullptr;

            ESP_LOGI(TAG, "Webserver beendet");
        }
    }
}
