"use strict";

/**
 * @file wifi_setup.js
 * @brief Bedienlogik für das WLAN-Konfigurationsportal.
 *
 * Die Datei steuert die Oberfläche und kommuniziert über die HTTP-API
 * mit dem ESP32. Die IP-Betriebsart wird über einen DHCP-Schalter gewählt.
 */

document.addEventListener("DOMContentLoaded", () => {
    const connectionStatus = document.getElementById("connection-status");
    const networkList = document.getElementById("network-list");
    const refreshButton = document.getElementById("refresh-button");
    const ssidInput = document.getElementById("wifi-ssid");
    const passwordInput = document.getElementById("wifi-password");
    const dhcpToggle = document.getElementById("ip-dhcp");
    const staticSettings = document.getElementById("static-ip-settings");
    const ipInput = document.getElementById("wifi-ip");
    const netmaskInput = document.getElementById("wifi-netmask");
    const gatewayInput = document.getElementById("wifi-gateway");
    const dnsInput = document.getElementById("wifi-dns");
    const connectButton = document.getElementById("connect-button");
    const message = document.getElementById("message");

    /** @brief Alle Elemente, die für die Bedienung zwingend benötigt werden. */
    const requiredElements = [
        connectionStatus,
        networkList,
        refreshButton,
        ssidInput,
        passwordInput,
        dhcpToggle,
        staticSettings,
        ipInput,
        netmaskInput,
        gatewayInput,
        dnsInput,
        connectButton,
        message
    ];

    if (requiredElements.some((element) => element === null)) {
        console.error("WLAN-Setup: Mindestens ein benötigtes HTML-Element fehlt.");
        return;
    }

    let requestInProgress = false;
    let scanInProgress = false;

    /**
     * @brief Zeigt eine Rückmeldung im Nachrichtenbereich an.
     * @param text Anzuzeigender Nachrichtentext.
     */
    function showMessage(text) {
        message.textContent = text;
    }

    /**
     * @brief Prüft die Schreibweise einer IPv4-Adresse.
     * @param value Zu prüfende Adresse.
     * @return true bei vier gültigen IPv4-Oktetten.
     */
    function isValidIPv4(value) {
        const parts = value.trim().split(".");

        if (parts.length !== 4) {
            return false;
        }

        return parts.every((part) => {
            if (!/^\d{1,3}$/.test(part)) {
                return false;
            }

            const number = Number(part);
            return number >= 0 && number <= 255;
        });
    }

    /**
     * @brief Liest eine HTTP-Antwort und wertet die JSON-Daten aus.
     * @param response HTTP-Antwort des ESP32.
     * @return Ausgewertete JSON-Daten.
     */
    async function readResponse(response) {
        const responseText = await response.text();
        let data = {};

        if (responseText.length > 0) {
            try {
                data = JSON.parse(responseText);
            } catch (error) {
                throw new Error("Ungültige Serverantwort.");
            }
        }

        if (!response.ok) {
            throw new Error(data.message || `HTTP-Fehler ${response.status}`);
        }

        return data;
    }

    /**
     * @brief Prüft die Eingaben und aktualisiert den Verbindungsbutton.
     *
     * Bei ausgeschaltetem DHCP müssen IP-Adresse, Netzmaske und Gateway
     * angegeben werden. Der DNS-Server ist optional.
     */
    function updateConnectButton() {
        const credentialsValid =
            ssidInput.value.trim().length > 0 &&
            passwordInput.value.length > 0;

        let staticConfigurationValid = true;

        if (!dhcpToggle.checked) {
            staticConfigurationValid =
                isValidIPv4(ipInput.value) &&
                isValidIPv4(netmaskInput.value) &&
                isValidIPv4(gatewayInput.value) &&
                (dnsInput.value.trim() === "" || isValidIPv4(dnsInput.value));
        }

        connectButton.disabled =
            requestInProgress ||
            !credentialsValid ||
            !staticConfigurationValid;
    }

    /**
     * @brief Zeigt oder verbirgt die Felder für eine statische IP-Adresse.
     *
     * Ist DHCP eingeschaltet, werden die statischen IP-Felder ausgeblendet.
     * Ist DHCP ausgeschaltet, werden die statischen IP-Felder eingeblendet.
     */
    function updateIpMode() {
        staticSettings.hidden = dhcpToggle.checked;
        updateConnectButton();
    }

    /**
     * @brief Führt einen WLAN-Scan aus und zeigt die gefundenen Netze an.
     *
     * Die Aktualisieren-Schaltfläche bleibt während des Scans gesperrt.
     * Ein automatischer Scan erfolgt nur beim Öffnen der Seite.
     */
    async function scanNetworks() {
        if (scanInProgress) {
            return;
        }

        scanInProgress = true;
        refreshButton.disabled = true;
        networkList.textContent = "WLAN-Netze werden gesucht ...";
        showMessage("");

        try {
            const response = await fetch("/api/scan", {
                method: "GET",
                cache: "no-store"
            });
            const data = await readResponse(response);

            networkList.replaceChildren();

            if (!Array.isArray(data.networks) || data.networks.length === 0) {
                networkList.textContent = "Keine WLAN-Netze gefunden.";
                return;
            }

            data.networks.forEach((network) => {
                if (typeof network.ssid !== "string" || network.ssid.length === 0) {
                    return;
                }

                const item = document.createElement("button");
                item.type = "button";
                item.className = "network-item";
                item.textContent = `${network.ssid} (${network.rssi} dBm)`;

                item.addEventListener("click", () => {
                    ssidInput.value = network.ssid;
                    updateConnectButton();
                    showMessage(`WLAN "${network.ssid}" ausgewählt.`);
                });

                networkList.appendChild(item);
            });

            if (networkList.children.length === 0) {
                networkList.textContent = "Keine sichtbaren WLAN-Namen gefunden.";
            }
        } catch (error) {
            console.error("WLAN-Scan:", error);
            networkList.textContent = error.message;
        } finally {
            scanInProgress = false;
            refreshButton.disabled = false;
        }
    }

    /**
     * @brief Übermittelt WLAN-Zugangsdaten und die gewählte IP-Konfiguration.
     *
     * Die API bleibt kompatibel zum Webserver: ip_mode enthält weiterhin
     * "dhcp" oder "static". Die Checkbox ändert nur die Bedienoberfläche.
     */
    async function connectToNetwork() {
        if (requestInProgress) {
            return;
        }

        const configuration = {
            ssid: ssidInput.value.trim(),
            password: passwordInput.value,
            ip_mode: dhcpToggle.checked ? "dhcp" : "static"
        };

        if (!dhcpToggle.checked) {
            configuration.ip = ipInput.value.trim();
            configuration.netmask = netmaskInput.value.trim();
            configuration.gateway = gatewayInput.value.trim();
            configuration.dns = dnsInput.value.trim();
        }

        requestInProgress = true;
        updateConnectButton();
        showMessage("WLAN-Konfiguration wird übertragen ...");

        try {
            const response = await fetch("/api/connect", {
                method: "POST",
                headers: {
                    "Content-Type": "application/json"
                },
                body: JSON.stringify(configuration)
            });
            const data = await readResponse(response);

            showMessage(data.message || "WLAN-Konfiguration wurde übertragen.");
        } catch (error) {
            console.error("WLAN-Konfiguration:", error);
            showMessage(error.message);
        } finally {
            requestInProgress = false;
            updateConnectButton();
        }
    }

    /**
     * @brief Fragt den aktuellen Verbindungsstatus beim ESP32 ab.
     */
    async function updateConnectionStatus() {
        try {
            const response = await fetch("/api/status", {
                method: "GET",
                cache: "no-store"
            });
            const data = await readResponse(response);

            connectionStatus.textContent = data.connected
                ? "Verbunden"
                : "Nicht verbunden";
            connectionStatus.classList.toggle("is-connected", Boolean(data.connected));
            connectionStatus.classList.toggle("is-disconnected", !data.connected);
        } catch (error) {
            console.error("Verbindungsstatus:", error);
            connectionStatus.textContent = "Status nicht verfügbar";
            connectionStatus.classList.remove("is-connected", "is-disconnected");
        }
    }

    // Ereignisse der Bedienoberfläche registrieren.
    refreshButton.addEventListener("click", scanNetworks);
    connectButton.addEventListener("click", connectToNetwork);
    dhcpToggle.addEventListener("change", updateIpMode);

    ssidInput.addEventListener("input", updateConnectButton);
    passwordInput.addEventListener("input", updateConnectButton);
    ipInput.addEventListener("input", updateConnectButton);
    netmaskInput.addEventListener("input", updateConnectButton);
    gatewayInput.addEventListener("input", updateConnectButton);
    dnsInput.addEventListener("input", updateConnectButton);

    // Anfangszustand der Oberfläche herstellen.
    updateIpMode();
    updateConnectButton();

    // Beim Öffnen einmalig WLAN-Netze und Verbindungsstatus abfragen.
    scanNetworks();
    updateConnectionStatus();
});
