# Matrix Portal M4 Tic-Tac-Toe

A Tic-Tac-Toe game for the Adafruit Matrix Portal M4 with a 64x32 RGB LED matrix display. The game features smooth non-blocking animations and is available in two versions:

- **WiFi Version**: Standalone Matrix Portal with built-in HTTP REST API server
- **Serial Version**: Matrix Portal controlled via serial communication with a Raspberry Pi Flask server (includes camera control)

## Hardware Requirements

### WiFi Version
- **Adafruit Matrix Portal M4**
- **64x32 RGB LED Matrix** (HUB75 interface)
- WiFi network connection

### Serial Version
- **Adafruit Matrix Portal M4**
- **64x32 RGB LED Matrix** (HUB75 interface)
- **Raspberry Pi** (for Flask server and camera control)
- USB cable for serial connection between Pi and Matrix Portal
- **Raspberry Pi Camera** (optional, for camera control features)

## Features

### Common Features (Both Versions)
- **Full Tic-Tac-Toe game logic** with win detection and draw handling
- **Animated displays**:
  - Welcome screen
  - Player vs. screen
  - Startup animation with player names
  - Win animation with confetti effect (8 seconds)
  - Draw animation with bouncing dots (8 seconds)
  - Goodbye animation
- **Player customization** - configurable names and symbols (X/O)
- **Power saving** - automatic matrix shutoff after 2 minutes of inactivity
- **Non-blocking animations** - game remains responsive during animations
- **Camera-friendly** - animations optimized to minimize LED brightness interference

### WiFi Version
- **HTTP REST API** for remote game control
- **WiFi reconnection** - automatic reconnection with exponential backoff
- Standalone operation

### Serial Version
- **Serial communication protocol** - JSON-based command/response
- **Flask REST API server** - bridges HTTP requests to serial commands
- **Camera control** - integrated Raspberry Pi camera management via systemd service
- **System monitoring** - camera process statistics and health checks

## Pin Configuration

The firmware uses the following GPIO pins on the Matrix Portal M4:

- **RGB data pins**: 7, 8, 9, 10, 11, 12
- **Address pins**: 17, 18, 19, 20, 21
- **Clock pin**: 14
- **Latch pin**: 15
- **Output Enable pin**: 16

## Setup Instructions

### WiFi Version Setup

#### 1. Install Required Libraries

Install the following libraries via the Arduino Library Manager:

- **Adafruit Protomatter** - for LED matrix control
- **WiFiNINA** - for WiFi connectivity
- **ArduinoJson** - for JSON parsing

#### 2. Configure WiFi

Create a file named `wifi_credentials.h` in the same directory as `matrix_portal_m4.ino` with your WiFi credentials:

```cpp
// WiFi credentials

#ifndef WIFI_CREDENTIALS_H
#define WIFI_CREDENTIALS_H

const char* WIFI_SSID = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

#endif
```

**Note:** This file is excluded from version control via `.gitignore` to keep your credentials private.

#### 3. Upload to Matrix Portal M4

1. Connect the Matrix Portal M4 to your computer via USB
2. Select **Tools > Board > Adafruit Matrix Portal M4** in Arduino IDE
3. Select the correct port under **Tools > Port**
4. Click **Upload**

#### 4. Find the IP Address

After uploading, open the Serial Monitor (115200 baud) to see the assigned IP address:

```
WiFi connected!
IP address: 192.168.1.XXX
Matrix Portal M4 Tic-Tac-Toe Server Ready!
```

### Serial Version Setup

#### 1. Install Required Libraries

Install the following libraries via the Arduino Library Manager:

- **Adafruit Protomatter** - for LED matrix control
- **ArduinoJson** - for JSON parsing

**Note:** WiFiNINA is not required for the serial version.

#### 2. Upload Serial Firmware to Matrix Portal M4

1. Open `serial_version/matrix_portal_m4_serial/matrix_portal_m4_serial.ino` in Arduino IDE
2. Connect the Matrix Portal M4 to your computer via USB
3. Select **Tools > Board > Adafruit Matrix Portal M4** in Arduino IDE
4. Select the correct port under **Tools > Port**
5. Click **Upload**

#### 3. Setup Raspberry Pi Flask Server

**Install Python Dependencies:**

```bash
pip3 install flask flask-cors pyserial
```

**Configure Serial Port:**

Edit the serial port in `serial_version/camera-control.py` if needed (default is `/dev/ttyACM0`):

```python
SERIAL_PORT = '/dev/ttyACM0'  # Adjust if needed
SERIAL_BAUD = 115200
```

**Add User to Dialout Group** (for serial port access):

```bash
sudo usermod -a -G dialout $USER
```

Log out and back in for group changes to take effect.

#### 4. Run the Flask Server

```bash
cd serial_version
python3 camera-control.py
```

The server will start on `http://0.0.0.0:5000` and display available endpoints.

#### 5. Test Serial Communication

Use the test script to verify serial communication:

```bash
cd serial_version
python3 test_serial.py
```

#### 6. (Optional) Setup Camera Service

If using Raspberry Pi camera features, ensure the `camera-janus` systemd service is installed and configured on your Pi.

## HTTP API Reference

All endpoints accept and return JSON data with CORS enabled.

**Note:** The WiFi version API is accessed directly via the Matrix Portal's IP address. The Serial version API is accessed via the Raspberry Pi Flask server (default port 5000). Both versions use the same endpoint structure.

### Game Setup

#### `POST /game/setup`
Setup a new game with player information.

**Request Body:**
```json
{
  "user_name": "Alice",
  "bot_name": "Bot",
  "user_symbol": "X",
  "starting_player": "Alice"
}
```

**Response:**
```json
{
  "status": "Game setup complete",
  "user": {
    "name": "Alice",
    "symbol": "X",
    "player_number": 1
  },
  "bot": {
    "name": "Bot",
    "symbol": "O",
    "player_number": 2
  },
  "starting_player": "Alice",
  "current_player": "Alice"
}
```

### Game Control

#### `POST /game/start`
Display startup animation and grid.

#### `POST /game/move`
Make a move at a position (1-9).

**Request Body:**
```json
{
  "position": 5
}
```

**Response:**
```json
{
  "status": "Move made",
  "game_ended": false
}
```

Or if game ends:
```json
{
  "status": "Move made",
  "game_ended": true,
  "winner": "X"
}
```

#### `GET /game/status`
Get current game state.

**Response:**
```json
{
  "game_status": "playing",
  "current_player": "Alice",
  "winner": " ",
  "is_draw": false,
  "player1_name": "Alice",
  "player2_name": "Bot",
  "player1_symbol": "X",
  "player2_symbol": "O",
  "board": [" ", " ", " ", " ", "X", " ", " ", " ", " "]
}
```

#### `POST /game/reset`
Reset the board but keep player names.

#### `POST /game/fullreset`
Complete reset - clears all game state and turns off matrix.

#### `POST /game/end`
End the game and show goodbye animation.

### Display Screens

#### `POST /game/welcome`
Show welcome screen with "TIC-TAC-TOE WELCOME" message.

#### `POST /game/playervs`
Show player names in VS format.

### Animations

#### `POST /game/winanim`
Play win animation with confetti effect.

**Request Body:**
```json
{
  "winner_name": "Alice",
  "winner_symbol": "X"
}
```

#### `POST /game/drawanim`
Play draw animation with bouncing dots effect.

## Game Board Layout

The board uses positions 1-9:

```
1 | 2 | 3
---------
4 | 5 | 6
---------
7 | 8 | 9
```

## Color Scheme

- **Red**: Player 1 (default X)
- **Blue**: Player 2 (default O)
- **Green**: Grid lines and UI elements
- **White**: Text and cell numbers
- **Yellow**: Additional animation effects

## Power Management

The matrix automatically turns off after 2 minutes of inactivity to save power and extend LED lifespan. Any HTTP request or game activity resets the timer.

---

## Serial Version Additional Features

### Camera Control API

The Serial version includes additional endpoints for Raspberry Pi camera control:

#### `POST /camera/start`
Start the camera stream via systemd service.

**Response:**
```json
{
  "status": "started",
  "message": "Camera stream started successfully",
  "timestamp": 1234567890.123
}
```

#### `POST /camera/stop`
Stop the camera stream.

**Response:**
```json
{
  "status": "stopped",
  "message": "Camera stream stopped successfully",
  "timestamp": 1234567890.123
}
```

#### `POST /camera/restart`
Restart the camera stream.

#### `GET /camera/status`
Get current camera status and statistics.

**Response:**
```json
{
  "running": true,
  "status": "active",
  "stats": {
    "cpu_usage": "5.2%",
    "memory_usage": "1.8%",
    "runtime": "00:15:23"
  },
  "timestamp": 1234567890.123
}
```

#### `GET /health`
System health check for all services.

**Response:**
```json
{
  "status": "healthy",
  "services": {
    "janus": true,
    "camera": true,
    "api": true
  },
  "timestamp": 1234567890.123
}
```

### Serial Communication Protocol

The Matrix Portal communicates via serial at **115200 baud** using a simple command protocol:

**Command Format:**
```
COMMAND_NAME\n
COMMAND_NAME:{"json":"data"}\n
```

**Response Format:**
```json
{"status": "response", "data": "..."}
```

**Available Serial Commands:**
- `STATUS` - Get game status
- `NEW` - Start new game with JSON data
- `MOVE` - Make a move with JSON data
- `RESET` - Reset game
- `FULLRESET` - Full reset
- `END` - End game
- `WELCOME` - Show welcome screen
- `PLAYERVS` - Show player vs screen
- `START` - Start game
- `WINANIM` - Play win animation with JSON data
- `DRAWANIM` - Play draw animation
- `SETUP` - Setup game with JSON data

---

## Choosing a Version

**Use WiFi Version if:**
- You want standalone operation
- You don't need camera integration
- You have a reliable WiFi network
- You want simpler hardware setup

**Use Serial Version if:**
- You need camera control integration
- You're using a Raspberry Pi for additional processing
- You want centralized control via Flask API
- You need to integrate with other Pi services
- You want to avoid WiFi network dependencies

---

## File Structure

```
.
├── matrix_portal_m4.ino           # WiFi version firmware
├── wifi_credentials.h             # WiFi credentials (gitignored)
├── serial_version/
│   ├── camera-control.py          # Flask server with game + camera API
│   ├── test_serial.py             # Serial communication test script
│   └── matrix_portal_m4_serial/
│       └── matrix_portal_m4_serial.ino  # Serial version firmware
├── .gitignore
└── README.md
```