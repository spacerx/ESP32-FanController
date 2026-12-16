Updatekonzept – ESP32-Matter-Plattform

1. Zielsetzung

Die Plattform erhält eine eigenständige OTA-Updateverwaltung (Over-the-Air). Firmwareupdates werden direkt vom ESP32 über HTTPS aus öffentlichen GitHub-Releases geladen.

Die Updateverwaltung ist unabhängig von der jeweiligen Anwendungslogik und soll in weiteren ESP32-Projekten wiederverwendbar sein.

2. Grundfunktionen

Folgende Funktionen stehen sowohl in der Beta- als auch in der Stable-Version zur Verfügung:

* Automatische Updateprüfung alle 24 Stunden
* Manuelle Updateprüfung über ioBroker
* Anzeige der aktuell installierten Firmwareversion
* Anzeige einer verfügbaren Firmwareversion
* Manuelles Auslösen der Installation über ioBroker
* Anzeige des Updatefortschritts
* Anzeige von Status und Fehlermeldungen
* Integritätsprüfung mittels SHA-256
* Echtheitsprüfung mittels digitaler Signatur
* Installation über das ESP-IDF-OTA-Verfahren
* Automatische Wiederherstellung durch Rollback bei fehlgeschlagenem Start

3. Beta- und Stable-Version

Die Software wird von Anfang an nach der Architektur der späteren Stable-Version entwickelt.

Die Beta-Version dient ausschließlich zum Testen neuer Funktionen und Firmwarestände.

Stable-Version

* Verwendet ausschließlich den Stable-Updatekanal.
* Bietet keine Umschaltung auf Beta-Firmware.
* Enthält keinen zusätzlichen Beta-Test-Datenpunkt.
* Darf keine Beta-Firmware installieren.

Beta-Version

* Verwendet standardmäßig den Beta-Updatekanal.
* Enthält zusätzliche Funktionen für den Betatest.
* Stellt den Datenpunkt update.betaTest bereit.
* Ermöglicht das Testen neuer Firmwarestände vor der Stable-Freigabe.

4. Build-Konfiguration

Die Beta-Funktionen werden über eine eigene Build-Konfiguration gesteuert:

CONFIG_FIRMWARE_BETA_TEST

* Beta-Build: aktiviert
* Stable-Build: deaktiviert

Die Beta-Funktionen und der zugehörige Datenpunkt werden nur dann in die Firmware eingebunden, wenn diese Konfiguration aktiviert ist.

Die Auswahl des Updatekanals wird zusätzlich firmwareseitig abgesichert. Ein Stable-Build darf keine Beta-Firmware installieren.

5. Vorgesehene ioBroker-Datenpunkte

Datenpunkt	Funktion
update.currentVersion	Installierte Firmwareversion
update.available	Neues Update verfügbar
update.version	Verfügbare Firmwareversion
update.check	Manuelle Updateprüfung
update.install	Installation starten
update.progress	Updatefortschritt in Prozent
update.status	Aktueller Updatezustand
update.betaTest	Zusätzlicher Betatest-Datenpunkt, nur in Beta

6. Sicherheitsmaßnahmen

* Kommunikation ausschließlich über HTTPS
* Prüfung der digitalen Signatur der Updateinformationen
* Prüfung der Firmware mittels SHA-256
* Installation nur bei erfolgreicher Prüfung
* Nutzung der OTA-Partitionen
* Rollback bei fehlgeschlagenem Firmwarestart
* Keine fest eingebauten persönlichen GitHub-Zugangsdaten

7. Geplantes Updateverfahren

1. ESP32 startet und verbindet sich mit WLAN.
2. Automatische Updateprüfung wird durchgeführt.
3. Updateinformationen werden von GitHub geladen.
4. Signatur und Version werden geprüft.
5. Bei verfügbarer neuer Firmware wird ioBroker informiert.
6. Die Installation wird manuell ausgelöst.
7. Firmware wird heruntergeladen und geprüft.
8. Firmware wird in den inaktiven OTA-Slot geschrieben.
9. ESP32 startet mit der neuen Firmware.
10. Nach erfolgreichem Selbsttest wird die Firmware bestätigt.

8. Entwicklungsgrundsatz

Beta und Stable verwenden dieselbe Updatearchitektur.

Unterschiede werden ausschließlich über die Build-Konfiguration und die Freigabepolitik gesteuert.

Ein späterer Wechsel von Beta zu Stable erfordert keinen Umbau der Updateverwaltung.
