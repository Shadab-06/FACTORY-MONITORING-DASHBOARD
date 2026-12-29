# 🏭 Smart Factory Monitoring & Robotic Arm Control System

An ESP32-based industrial automation prototype featuring real-time machine monitoring, robotic arm control and an interactive SCADA-style dashboard.

## 🚀 Project Overview

The Smart Factory Monitoring System integrates embedded hardware with a web-based monitoring and control interface.

The system monitors machine temperature and vibration while allowing operators to control a four-axis robotic arm through physical joysticks and dashboard-based controls.

## ✨ Key Features

- Real-time temperature monitoring using DS18B20.
- Vibration monitoring using MPU6050.
- ESP32-based robotic arm control.
- Four-servo robotic arm.
- Physical joystick control.
- Virtual joystick control through the dashboard.
- Real-time virtual robotic arm visualization.
- Industrial SCADA-style monitoring dashboard.
- Emergency Stop functionality.
- Machine status and alert monitoring.

## 🛠️ Technologies Used

### Hardware
- ESP32 DevKit V1
- 4 × Servo Motors
- DS18B20 Temperature Sensor
- MPU6050 Accelerometer and Gyroscope
- 2 × Analog Joysticks
- 5V 5A Power Supply

### Software
- React.js
- Vite
- JavaScript
- Arduino IDE
- ESP32Servo
- Web Serial API
- Framer Motion
- Recharts
- Lucide React

## ⚙️ System Architecture

The system consists of three major components:

1. **Hardware Layer:** ESP32, sensors, joysticks and robotic arm.
2. **Communication Layer:** Serial communication between ESP32 and the web dashboard.
3. **Application Layer:** React-based SCADA dashboard for monitoring and control.

## 🎮 Control Modes

- Dashboard Control
- Virtual Control
- Physical Joystick Control

## 📊 Monitoring

| Parameter | Sensor |
|---|---|
| Temperature | DS18B20 |
| Vibration | MPU6050 |
| Robotic Arm Position | Servo Motors |

## 💻 Installation

Clone the repository:

```bash
git clone https://github.com/Shadab-06/FACTORY-MONITORING-DASHBOARD.git
```

Navigate to the project directory:

```bash
cd FACTORY-MONITORING-DASHBOARD
```

Install dependencies:

```bash
npm install
```

Start the development server:

```bash
npm run dev
```

For ESP32 hardware operation, upload the provided `.ino` firmware using Arduino IDE.

**Note:** Hardware communication requires a compatible Chromium-based browser with Web Serial API support and appropriate serial port permissions.

## 📸 Project Screenshots

Screenshots and project demonstration videos will be added here.

## 🎥 Project Demonstration

Working robotic arm and dashboard demonstration:

Coming soon.

## 👨‍💻 Developer

**Shadab**

GitHub: https://github.com/Shadab-06

## 📌 Project Category

Industrial Automation | Embedded Systems | IoT | Robotics | Real-Time Monitoring
