# Technische Grundlage – ESP32-Matter-Plattform

Hardware

* Controller: ESP32-C3 Super Mini
* Flash-Speicher: 4 MB
* Verbindung: WLAN

Software

* Entwicklungsumgebung: ESP-IDF 6.0.2
* Matter-Framework: ESP-Matter 1.6.1
* Programmiersprache: C++ (C weiterhin dort, wo technisch sinnvoll)
* Build-System: CMake

Matter

* Kommunikationsstandard: Matter über WLAN
* Inbetriebnahme und Einbindung über Matter
* Integrationsziel: ioBroker Matter-Adapter
* Wiederverwendbare Matter-Dienstkomponente
* Matter-Komponente verwaltet ihre internen Zustände eigenständig
* Matter-spezifische Ereignisse werden nur bei Auswirkungen auf den Gesamtbetrieb an die App gemeldet

Firmware-Updates (OTA)

* Firmwarequelle: öffentliche GitHub-Releases
* Update-Informationen: manifest.json
* Übertragung: HTTPS
* Integritätsprüfung: SHA-256
* Echtheitsprüfung: digitale Signatur
* Installation: ESP-IDF OTA-Verfahren
* Wiederherstellung: zwei OTA-Firmwarepartitionen mit automatischem Rollback
* OTA-Komponente arbeitet unabhängig von Matter und der eigentlichen Anwendungslogik
* Updatezustände und Updatefortschritt werden innerhalb der OTA-Komponente verwaltet

Architekturprinzipien und Modularität

* Die Firmware wird aus möglichst unabhängigen und wiederverwendbaren Komponenten aufgebaut.
* Jede Komponente besitzt eine klar definierte Aufgabe und verwaltet ihre internen Funktionen und Zustände selbst.
* Abhängigkeiten zwischen Komponenten werden auf das technisch notwendige Minimum reduziert.
* Die Kommunikation zwischen Komponenten erfolgt über klar definierte öffentliche Schnittstellen und Ereignisse.
* Interne Implementierungsdetails bleiben gegenüber anderen Komponenten verborgen.
* Komponenten sollen möglichst einfach in anderen ESP32-Projekten wiederverwendet werden können.
* Komponenten wie Matter, OTA und Diagnose sollen optional eingebunden werden können.
* Keine Komponente darf unnötige Annahmen über die konkrete Anwendung oder angeschlossene Hardware treffen.

App-Steuerung

* Die App bildet die zentrale Steuerung der Firmware.
* Sie verwaltet den Gesamtzustand der Anwendung und koordiniert den Systemstart.
* Die einzelnen Komponenten verwalten ihre eigenen Betriebszustände.
* Nur Ereignisse, die den Gesamtbetrieb beeinflussen, werden an die App weitergegeben.
* Normale Ereignisse wie eine vorübergehend unterbrochene WLAN- oder Matter-Verbindung führen nicht automatisch zu einem Fehlerzustand der gesamten Firmware.
* Kritische Fehler, die den Gesamtbetrieb gefährden, werden an die App gemeldet.
* Die App soll keine unnötigen Abhängigkeiten zu einzelnen Komponenten aufbauen.

Entwicklungsgrundsätze

* Matter und OTA unabhängig von der eigentlichen Anwendungslogik
* Wiederverwendbare Softwarekomponenten
* Lokale Gerätefunktionen unabhängig von Cloud-Diensten
* Möglichst geringer Flash- und RAM-Verbrauch
* Versionsverwaltung für Firmware-Releases
* Klare Trennung zwischen öffentlichen Schnittstellen und interner Implementierung
* Fehlerbehandlung möglichst innerhalb der verursachenden Komponente
* Keine automatischen Wiederholungsversuche ohne definierte Wiederherstellungsstrategie

Noch zu klärende Punkte

* Kompatibilität von ESP-IDF und ESP-Matter durch einen erfolgreichen Build bestätigen
* Endgültige Partitionsaufteilung festlegen
* Tatsächliche Firmwaregröße und RAM-Verbrauch messen
* Signaturprüfung und Rollback auf echter Hardware testen
* Synchronisierung und Lebenszyklus der FreeRTOS-Tasks und Ressourcen abschließend prüfen
* Schnittstellen und Ereignisverwaltung zwischen den Komponenten festlegen
* Optionale Einbindung einzelner Komponenten im Build-System umsetzen
