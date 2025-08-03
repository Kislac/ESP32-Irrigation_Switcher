# ESP32 Irrigation Switcher

A project to control irrigation systems using an ESP32 microcontroller. This application allows automated or manual switching of irrigation valves, enabling efficient water management for gardens, farms, or greenhouses.

## Features

- Control multiple irrigation zones
- Manual and scheduled switching
- Wi-Fi connectivity for remote management
- Simple web interface for monitoring and control
- Easy integration with sensors (soil moisture, rain detection, etc.)

## Hardware Requirements

- ESP32 development board
- Relay modules or MOSFETs for valve control
- Power supply (suitable for ESP32 and relays)
- Optional: Soil moisture sensors, rain sensors

## Software Requirements

- Arduino IDE or PlatformIO
- ESP32 board support package
- Required libraries (WiFi, WebServer, etc.)

## Getting Started

1. Clone this repository:
    ```bash
    git clone https://github.com/yourusername/ESP32-Irrigation_Switcher.git
    ```
2. Open the project in your preferred IDE.
3. Install required libraries.
4. Configure Wi-Fi credentials and irrigation zones in the code.
5. Upload the firmware to your ESP32.
6. Connect hardware components as per the wiring diagram.

## Usage

- Access the web interface via your ESP32's IP address.
- Switch irrigation zones manually or set schedules.
- Monitor sensor data (if connected).

## Contributing

Contributions are welcome! Please open issues or submit pull requests for improvements.

## License

This project is licensed under the MIT License.