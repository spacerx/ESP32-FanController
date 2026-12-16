Technische Grundlage – ESP32-Matter-Plattform

Hardware

* Controller: ESP32-C3 Super Mini
* Flash-Speicher: 4 MB
* Verbindung: WLAN

Software

* Entwicklungsumgebung: ESP-IDF 6.0.2
* Matter-Framework: ESP-Matter 1.6.1
* Programmiersprache: C

Matter

* Kommunikationsstandard: Matter über WLAN
* Inbetriebnahme und Einbindung über Matter
* Integrationsziel: ioBroker Matter-Adapter
* Wiederverwendbare Matter-Dienstkomponente

Firmware-Updates (OTA)

* Firmwarequelle: öffentliche GitHub-Releases
* Update-Informationen: manifest.json
* Übertragung: HTTPS
* Integritätsprüfung: SHA-256
* Echtheitsprüfung: digitale Signatur
* Installation: ESP-IDF OTA-Verfahren
* Wiederherstellung: zwei OTA-Firmwarepartitionen mit automatischem Rollback

Entwicklungsgrundsätze

* Matter und OTA unabhängig von der eigentlichen Anwendungslogik
* Wiederverwendbare Softwarekomponenten
* Lokale Gerätefunktionen unabhängig von Cloud-Diensten
* Möglichst geringer Flash- und RAM-Verbrauch
* Versionsverwaltung für Firmware-Releases

Noch zu klärende Punkte

* Kompatibilität von ESP-IDF und ESP-Matter durch einen erfolgreichen Build bestätigen
* Endgültige Partitionsaufteilung festlegen
* Tatsächliche Firmwaregröße und RAM-Verbrauch messen
* Signaturprüfung und Rollback auf echter Hardware testen
