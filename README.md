# IoT-Based Smart Battery Management System

## Project Overview

The IoT-Based Smart Battery Management System is designed to monitor a single-cell lithium-ion battery in real time using the NodeMCU ESP8266. The system measures battery voltage, current, power consumption and temperature, estimates the State of Charge (SoC), provides State of Health (SoH) estimation, and detects abnormal operating conditions.

The measured parameters are made accessible through a Wi-Fi-based web dashboard, enabling remote battery monitoring.

## Key Features

- Real-time battery voltage monitoring
- Current and power measurement
- State of Charge (SoC) estimation
- State of Health (SoH) estimation
- Battery temperature monitoring
- Fault and abnormal-condition detection
- Wi-Fi-based monitoring dashboard
- OLED display for local parameter visualization

## Hardware Components

| Component | Purpose |
|---|---|
| NodeMCU ESP8266 | Main controller and Wi-Fi connectivity |
| 18650 Li-ion Battery (3.7 V) | Battery under monitoring |
| INA219 Sensor | Voltage, current and power measurement |
| DS18B20 Sensor | Temperature monitoring |
| 0.96-inch OLED Display | Local parameter display |
| LEDs | Status indication |
| Breadboard and Jumper Wires | Circuit connections |

## Software and Tools

- Embedded C / Arduino programming environment
- Arduino IDE
- ESP8266 Wi-Fi libraries
- Adafruit INA219 Library
- Adafruit SSD1306 Library
- OneWire and DallasTemperature Libraries
- HTML and CSS for web dashboard

## System Architecture

The NodeMCU ESP8266 acts as the central controller. The INA219 sensor measures battery voltage and current through the I2C interface. The DS18B20 sensor monitors battery temperature. The controller processes the sensor readings, estimates battery parameters and identifies abnormal conditions.

The information is displayed on the OLED and made available through a Wi-Fi web dashboard.

![BMS Block Diagram](Images/BMS-Block-Diagram.png)

## Battery Parameters

### 1. State of Charge (SoC)

SoC represents the estimated remaining battery capacity as a percentage of its full capacity.

### 2. State of Health (SoH)

SoH indicates the battery's health relative to its rated capacity. Reliable SoH estimation requires battery capacity testing and comparison with the rated capacity.

### 3. Fault Detection

The system monitors battery operating conditions and identifies abnormal voltage, current and temperature conditions based on configured thresholds.

## Hardware Implementation

The prototype is developed using a NodeMCU ESP8266, INA219 sensor, 18650 lithium-ion battery, DS18B20 temperature sensor and OLED display.

![Hardware Setup](Images/BMS-Hardware-Setup.png)

## Web Dashboard

The Wi-Fi dashboard provides remote access to measured battery parameters, including voltage, current, power, SoC, SoH and system status.

![Web Dashboard](Images/BMS-Web-Dashboard.png)

## Expected Learning Outcomes

- Understanding lithium-ion battery characteristics
- Interfacing sensors using I2C and OneWire protocols
- ESP8266 Wi-Fi communication
- Real-time embedded system development
- Battery parameter estimation
- Fault detection techniques
- IoT dashboard development

## Future Improvements

- Improved SoC estimation using coulomb counting and voltage-based methods
- More reliable SoH estimation through controlled capacity testing
- Battery data logging and historical analysis
- Improved fault detection and protection mechanisms
- Multi-cell battery monitoring

## Project Status

Developed as an academic embedded systems and IoT project. Hardware measurements and estimation accuracy are subject to experimental validation.

## Author

**P. Akhila**  
B.Tech – Electronics and Communication Engineering  
Embedded Systems and IoT Enthusiast

GitHub: [PasamAkhila](https://github.com/PasamAkhila)
