# Matrix Portal M4 Tic-Tac-Toe

A WiFi-enabled Tic-Tac-Toe game for the Adafruit Matrix Portal M4 with a 64x32 RGB LED matrix display. The game is controlled via HTTP REST API and features smooth non-blocking animations.

## Hardware Requirements

- **Adafruit Matrix Portal M4**
- **64x32 RGB LED Matrix** (HUB75 interface)
- WiFi network connection

## Features

- **Full Tic-Tac-Toe game logic** with win detection and draw handling
- **HTTP REST API** for remote game control
- **Animated displays**:
  - Welcome screen
  - Player vs. screen
  - Startup animation with player names
  - Win animation with confetti effect (8 seconds)
  - Draw animation with bouncing dots (8 seconds)
  - Goodbye animation
- **Player customization** - configurable names and symbols (X/O)
- **Power saving** - automatic matrix shutoff after 2 minutes of inactivity
- **WiFi reconnection** - automatic reconnection with exponential backoff
- **Non-blocking animations** - game remains responsive during animations
- **Camera-friendly** - animations optimized to minimize LED brightness interference

## Pin Configuration

The firmware uses the following GPIO pins on the Matrix Portal M4:

- **RGB data pins**: 7, 8, 9, 10, 11, 12
- **Address pins**: 17, 18, 19, 20, 21
- **Clock pin**: 14
- **Latch pin**: 15
- **Output Enable pin**: 16

## Setup Instructions

### 1. Install Required Libraries

Install the following libraries via the Arduino Library Manager:

- **Adafruit Protomatter** - for LED matrix control
- **WiFiNINA** - for WiFi connectivity
- **ArduinoJson** - for JSON parsing

### 2. Configure WiFi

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

### 3. Upload to Matrix Portal M4

1. Connect the Matrix Portal M4 to your computer via USB
2. Select **Tools > Board > Adafruit Matrix Portal M4** in Arduino IDE
3. Select the correct port under **Tools > Port**
4. Click **Upload**

### 4. Find the IP Address

After uploading, open the Serial Monitor (115200 baud) to see the assigned IP address:

```
WiFi connected!
IP address: 192.168.1.XXX
Matrix Portal M4 Tic-Tac-Toe Server Ready!
```

## HTTP API Reference

All endpoints accept and return JSON data with CORS enabled.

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