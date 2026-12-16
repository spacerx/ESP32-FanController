Technical Baseline – ESP32 Matter Platform

Hardware

* Controller: ESP32-C3 Super Mini
* Flash: 4 MB
* Connectivity: Wi-Fi

Software

* Framework: ESP-IDF 6.0.2
* Matter: ESP-Matter 1.6.1
* Language: C

Matter

* Protocol: Matter over Wi-Fi
* Device commissioning via Matter
* Integration target: ioBroker Matter Adapter
* Reusable Matter service architecture

OTA

* Firmware source: Public GitHub Releases
* Update manifest: manifest.json
* Transport: HTTPS
* Integrity check: SHA-256
* Authenticity: Digital signature verification
* Installation: ESP-IDF OTA
* Recovery: Dual OTA partitions and rollback

Design principles

* Matter and OTA independent of application logic
* Reusable components
* Local application functions independent of cloud services
* Minimal flash and RAM consumption
* Versioned firmware releases

Open points

* Verify ESP-IDF and ESP-Matter compatibility by building
* Determine final partition layout
* Measure actual firmware size and RAM consumption
* Validate signature verification and rollback on hardware
