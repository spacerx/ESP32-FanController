# Release-Prozess – ESP32-Matter-Plattform

## 1. Zielsetzung

Dieser Prozess beschreibt die Versionsverwaltung, Erstellung und Veröffentlichung von Firmware-Releases.

Die Veröffentlichung erfolgt ausschließlich manuell. Dadurch wird verhindert, dass unfertige Entwicklungsstände versehentlich als Update bereitgestellt werden.

## 2. Versionsschema

Es wird Semantic Versioning verwendet.

Format: MAJOR.MINOR.PATCH

* MAJOR: Grundlegende oder inkompatible Änderungen.
* MINOR: Neue Funktionen und Erweiterungen.
* PATCH: Fehlerkorrekturen ohne neue Funktionen.

Während der Entwicklung wird die Versionsnummer 0.x.x verwendet.

Die erste stabile Veröffentlichung erhält die Versionsnummer 1.0.0.

Beispiele

* v0.1.0-beta.1
* v0.1.0-beta.2
* v0.2.0-beta.1
* v1.0.0
* v1.0.1
* v1.1.0

Einmal veröffentlichte Versionsnummern dürfen nicht erneut verwendet werden.

## 3. Release-Kanäle

Es gibt zwei getrennte Updatekanäle.

Beta

* Dient der Entwicklung und Erprobung neuer Funktionen.
* Enthält noch nicht endgültig freigegebene Firmware.
* Versionsnummern erhalten den Zusatz -beta.N.
* Neue Beta-Releases werden ausschließlich manuell veröffentlicht.
* Beta-Funktionen können über eine Build-Konfiguration aktiviert werden.

Stable

* Enthält ausschließlich geprüfte und freigegebene Firmware.
* Verwendet Versionsnummern ohne Beta-Zusatz.
* Darf keine Beta-Firmware installieren.
* Ist für den regulären Betrieb vorgesehen.

## 4. Git-Branch-Verwendung

| Branch     | Verwendung |
|------------|------------|
| main       | Stabile und freigegebene Entwicklungsstände |
| dev        | Entwicklung des Lüftercontrollers |
| dev_matter | Entwicklung der wiederverwendbaren Matter- und OTA-Plattform |

Ein Git-Branch ist nicht automatisch ein Release. Ein Release wird erst durch den ausdrücklich gestarteten Release-Prozess erstellt.

## 5. Manueller Release-Ablauf

Ein Firmware-Release wird ausschließlich durch eine bewusste manuelle Aktion gestartet.

Der geplante Ablauf:

    1. Entwicklung und Änderungen abschließen.
    2. Quellcode auf den vorgesehenen Stand bringen.
    3. Firmware mit ESP-IDF kompilieren.
    4. Build-Ergebnis und Firmwaregröße prüfen.
    5. Firmware auf geeigneter Hardware testen.
    6. Release-Workflow in GitHub manuell starten.
    7. Gewünschten Release-Kanal und Versionsnummer festlegen.
    8. Firmwaredatei erzeugen beziehungsweise übernehmen.
    9. manifest.json automatisch erstellen.
    10. SHA-256-Prüfsumme berechnen.
    11. Manifest mit dem privaten Signaturschlüssel signieren.
    12. Firmware, Manifest und Signatur als GitHub-Release veröffentlichen.

## 6. Release-Dateien

Jedes Release enthält mindestens:

* firmware.bin – ausführbare Firmware
* manifest.json – Updateinformationen
* manifest.sig – digitale Signatur des Manifests

Die Dateien werden automatisch durch den Release-Prozess erzeugt beziehungsweise bereitgestellt.

## 7. Sicherheit

* Firmware wird ausschließlich über HTTPS übertragen.
* Manifest und Signatur werden vor der Installation geprüft.
* Firmware wird anhand ihrer SHA-256-Prüfsumme kontrolliert.
* Der private Signaturschlüssel wird niemals veröffentlicht.
* Der öffentliche Prüfschlüssel ist in der Firmware hinterlegt.
* Ein Stable-Gerät akzeptiert ausschließlich Stable-Releases.
* Ein Update wird erst nach erfolgreicher Prüfung installiert.

## 8. Fehlerbehandlung

Wenn eine Prüfung fehlschlägt:

* wird die Installation abgebrochen;
* bleibt die bisherige Firmware aktiv;
* wird ein entsprechender Fehlerstatus gemeldet.

Nach einem erfolgreichen Download wird die neue Firmware in den inaktiven OTA-Slot geschrieben.

Nach dem Neustart erfolgt ein Selbsttest. Bei einem fehlgeschlagenen Start wird das Rollback-Verfahren verwendet.

## 9. Automatisierung

Die Release-Erstellung soll über GitHub Actions erfolgen.

Der Workflow wird ausschließlich manuell gestartet.

Er übernimmt folgende Aufgaben:

* Firmware-Build
* Prüfung des Build-Ergebnisses
* Ermittlung der Dateigröße
* Berechnung der SHA-256-Prüfsumme
* Erstellung des Manifests
* Digitale Signatur
* Veröffentlichung des GitHub-Releases

Der private Signaturschlüssel wird geschützt verwaltet und nicht in das Repository eingecheckt.

## 10. Grundsatz

Entwicklungsstände werden nicht automatisch veröffentlicht.

Jede Veröffentlichung muss bewusst ausgelöst und geprüft werden.

Beta und Stable verwenden dieselbe Updatearchitektur. Unterschiede werden über Build-Konfiguration und Freigaberegeln gesteuert.
