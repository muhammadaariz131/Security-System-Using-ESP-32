# Security-System-Using-ESP-32
Sensor-free Wi-Fi security and intrusion detection system powered by dual ESP32 microcontrollers. Monitors wireless signal (RSSI) disturbances to detect physical movement without cameras or PIR sensors, featuring an offline Soft-AP architecture and a live HTML5 radar monitoring dashboard.
How It Works: A dual-ESP32 setup that detects human presence and movement by analyzing disruptions in ambient 2.4 GHz Wi-Fi signal strength (RSSI) between two nodes—eliminating the need for traditional cameras, ultrasonic, or PIR motion sensors.

System Architecture:

Transmitter Node (ESP32 #1): Operates in offline Soft-AP mode, broadcasting a dedicated local wireless signal.

Receiver & Dashboard Node (ESP32 #2): Continuously measures signal fluctuations against a calibrated baseline, triggers intrusion alerts when disturbances exceed the sensitivity threshold, and serves the web interface locally over its IP address.

Live HTML5 Radar Dashboard: Features a sweeping radar interface with real-time telemetry, red target blips upon motion detection, an intrusion alert counter, and manual baseline recalibration controls.


Find the uploaded codes for the Both ESP,s 

