Matter-Diagnosekonzept – ESP32-Matter-Plattform

1. Zielsetzung

Die Plattform soll neben den normalen Matter-Funktionen möglichst viele standardisierte Diagnoseinformationen bereitstellen.

Ziel ist eine bessere Fehleranalyse und Zustandsüberwachung über ioBroker und andere Matter-Controller.

Die Diagnosefunktionen müssen modular aufgebaut sein und dürfen die eigentliche Gerätefunktion nicht beeinträchtigen.

2. Standardisierte Matter-Diagnose

Folgende Matter-Cluster sollen berücksichtigt werden:

Cluster	Aufgabe
Basic Information	Hersteller, Modell, Seriennummer und Firmwareversion
General Diagnostics	Betriebsdauer, Neustartgrund und allgemeine Diagnoseinformationen
Software Diagnostics	Speicherverbrauch und Softwarezustand
Wi-Fi Network Diagnostics	WLAN-Verbindungsqualität und Netzwerkdiagnose
Diagnostic Logs	Bereitstellung von Diagnoseprotokollen

Die tatsächliche Implementierung und Verfügbarkeit wird anhand der verwendeten ESP-Matter-Version geprüft.

3. Geräteinformationen

Folgende Informationen sollen bereitgestellt werden:

* Hersteller
* Modell
* Seriennummer
* Hardwareversion
* Firmwareversion
* Softwareversion
* Gerätekennung

Die Werte werden aus einer zentralen Geräteverwaltung bereitgestellt.

4. Lokal gespeicherte Diagnoseinformationen

Wichtige Informationen sollen Neustarts überstehen.

Vorgesehene Informationen:

* Letzter Neustartgrund
* Letzter schwerwiegender Fehler
* Letzter Updateversuch
* Ergebnis des letzten Updates
* Zeitpunkt des letzten Fehlers

Die Speicherung erfolgt bevorzugt über NVS (Non-Volatile Storage).

5. Ereignisprotokoll

Zusätzlich soll ein begrenzter Ereignisspeicher vorgesehen werden.

Geplante Eigenschaften:

* Begrenzter Ringpuffer
* Speicherung der letzten 20 Ereignisse als Ausgangswert
* Automatisches Überschreiben der ältesten Einträge
* Ereignisse mit Zeitstempel, sofern eine zuverlässige Zeitquelle verfügbar ist
* Kennzeichnung nach Ereignistyp und Schweregrad

Mögliche Ereignisse:

* WLAN-Verbindung hergestellt
* WLAN-Verbindung verloren
* Matter-Verbindung hergestellt
* Matter-Inbetriebnahme abgeschlossen
* Firmwareupdate gestartet
* Firmwareupdate erfolgreich
* Firmwareupdate fehlgeschlagen
* Unerwarteter Neustart
* Schwerwiegender Gerätefehler

6. Speicherverwaltung

Die Diagnosefunktion muss sparsam mit Flash und RAM umgehen.

Grundsätze:

* Dauerhafte Speicherung nur wichtiger Ereignisse
* Keine unnötigen Schreibvorgänge
* Begrenzter Ereignisspeicher
* Laufzeitdiagnose bevorzugt im RAM
* Keine Beeinträchtigung der Gerätefunktion bei vollem Speicher

Die endgültige Speichergröße wird nach dem ersten erfolgreichen Build festgelegt.

7. Diagnose und ioBroker

Standardisierte Matter-Diagnoseinformationen werden über Matter bereitgestellt.

Zusätzliche interne Informationen können über eine ergänzende ioBroker-Schnittstelle übertragen werden.

Dazu gehören beispielsweise:

* Detaillierte OTA-Fehler
* Updatefortschritt
* Letzter Updateversuch
* Interne Fehlercodes
* Beta-Test-Informationen

8. Fehlerbehandlung

Die Diagnosefunktion darf niemals die eigentliche Gerätefunktion blockieren.

Bei Speicherproblemen oder Fehlern in der Protokollierung:

* wird die Protokollierung eingeschränkt oder beendet;
* bleibt die Gerätefunktion aktiv;
* werden schwerwiegende Fehler möglichst weiterhin im RAM erfasst.

9. Entwicklungsreihenfolge

1. Neustartgrund erfassen
2. Geräteinformationen bereitstellen
3. WLAN-Diagnose integrieren
4. Allgemeine Matter-Diagnose integrieren
5. NVS-Speicherung implementieren
6. Begrenzten Ereignisspeicher implementieren
7. Diagnoseinformationen in ioBroker testen
8. Speicherverbrauch messen und optimieren

10. Entwicklungsgrundsatz

Diagnoseinformationen werden gespeichert, soweit die verfügbaren Ressourcen es zulassen.

Die Stabilität und Funktion des Gerätes haben immer Vorrang vor der Protokollierung.
