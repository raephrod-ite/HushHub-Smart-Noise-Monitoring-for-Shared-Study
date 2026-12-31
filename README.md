# HushHub: Smart Noise Monitoring for Shared Study Spaces
 
NET 3054 IoT Networking and Security, Group 01 (Practical 11)
 
An Arduino Uno measures a relative noise level and motion, alerts locally with an LED and buzzer, and publishes readings over MQTT to a Raspberry Pi 5, which stores them in SQLite and shows them on a Flask dashboard.
 
The noise value is on a relative scale of 30 to 100. It is **not** calibrated decibels. No audio is recorded.
 
## Files
 
| Path | Purpose |
|---|---|
| `HushHub_MQTT/HushHub_MQTT.ino` | Arduino firmware |
| `HushHub_Dashboard` | MQTT subscriber, SQLite storage and web dashboard |
| `Hushhub_Networking/` | Gateway setup notes and local MQTT test capture |
 
## Wiring
 
| Part | Arduino pin |
|---|---|
| Sound sensor | A0 |
| Cytron ESP8266 Wi-Fi shield (serial) | D2, D3 |
| Buzzer | D4 |
| TM1637 display CLK, DIO | D5, D6 |
| White LED | D7 |
| PIR sensor | D8 |
 
## Setup
 
### Raspberry Pi
 
1. Install the broker: `sudo apt install mosquitto mosquitto-clients`
2. Configure TLS on port 8883, user accounts and topic permissions.
3. Install the Python packages: `pip install flask paho-mqtt` (inside a virtual environment).
4. Set the broker password, CA certificate path and database path in the dashboard script.
5. Run `python3 HushHub_Dashboard`, then open `http://<pi-address>:8080`.
 
### Arduino
 
1. Install the CytronWiFiShield, TM1637Display and MQTT (by Joel Gaehwiler) libraries.
2. Enter your Wi-Fi name, passwords and the Pi's address in the sketch. 
3. Upload, then open the Serial Monitor at 9600 baud.
 
## Settings
 
- MQTT topic: `hushhub/studyroom01/node01/telemetry`
- Publish interval: 5 seconds
- Alert threshold: 65
- Offline buffer: 72 readings (6 minutes)
 
## Known limitations
 
- The firmware does not verify the broker's certificate.
- The dashboard has no login.
- Buffered readings are lost if the Arduino loses power.
 
## Team
 
| Member | Role |
|---|---|
| Sri Samyuktha Varma Robert | Project manager and integrator & Security |
| Jaspreet Kaur | Networking and wireless |
| Cheong Yen Xiang | Data and cloud |
| Wong Yao Hui | Hardware and devices |
 
