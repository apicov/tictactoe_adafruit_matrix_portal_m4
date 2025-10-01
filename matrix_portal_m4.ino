#include <Adafruit_Protomatter.h>
#include <WiFiNINA.h>
#include <ArduinoJson.h>
#include "wifi_credentials.h"

uint8_t rgbPins[]  = {7, 8, 9, 10, 11, 12};
uint8_t addrPins[] = {17, 18, 19, 20, 21};
uint8_t clockPin   = 14;
uint8_t latchPin   = 15;
uint8_t oePin      = 16;

Adafruit_Protomatter matrix(
  64, 4, 1, rgbPins, 4, addrPins, clockPin, latchPin, oePin, false);

WiFiServer server(80);

const char* ssid = WIFI_SSID;
const char* password = WIFI_PASSWORD;

enum AnimationType {
  ANIM_NONE,
  ANIM_STARTUP,
  ANIM_WIN,
  ANIM_DRAW,
  ANIM_GOODBYE
};

struct GameState {
  char board[9] = {' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' '};
  String player1Name = "Player1";
  String player2Name = "Player2";
  char player1Symbol = 'X';
  char player2Symbol = 'O';
  int currentPlayer = 1;
  bool gameActive = false;
  char winner = ' ';
  bool isDraw = false;
  int player1Wins = 0;
  int player2Wins = 0;
  unsigned long lastMoveTime = 0;
  bool showingAnimation = false;
  bool matrixOn = false;
  bool gameStarted = false;
  bool pendingWinAnimation = false;
  bool pendingDrawAnimation = false;
  unsigned long animationStartTime = 0;
  unsigned long lastActivityTime = 0;
  String pendingWinnerName = "";
  char pendingWinnerSymbol = ' ';
  unsigned long lastWiFiCheck = 0;
  unsigned long wifiReconnectAttempt = 0;
  bool wifiConnected = false;

  // Non-blocking animation state
  AnimationType currentAnimation = ANIM_NONE;
  int animationStep = 0;
  unsigned long lastAnimationUpdate = 0;
  String animationWinnerName = "";
  char animationWinnerSymbol = ' ';
  void (*animationCallback)() = nullptr;
} game;

uint16_t colors[4] = {
  matrix.color565(0, 0, 0),       // Black (empty)
  matrix.color565(255, 0, 0),     // Red (Player 1)
  matrix.color565(0, 100, 255),   // Blue (Player 2)
  matrix.color565(0, 255, 0)      // Green (grid/UI)
};

void turnMatrixOn() {
  if (!game.matrixOn) {
    game.matrixOn = true;
    matrix.fillScreen(colors[0]);
    matrix.show();
  }
  game.lastActivityTime = millis(); // Update activity time
}

void turnMatrixOff() {
  if (game.matrixOn) {
    matrix.fillScreen(colors[0]);
    matrix.show();
    game.matrixOn = false;
  }
}

// Helper function to start a non-blocking animation
void startAnimation(AnimationType type, void (*callback)() = nullptr) {
  game.currentAnimation = type;
  game.animationStep = 0;
  game.lastAnimationUpdate = millis();
  game.showingAnimation = true;
  game.animationCallback = callback;
}

// Helper function to end current animation
void endAnimation() {
  game.currentAnimation = ANIM_NONE;
  game.animationStep = 0;
  game.showingAnimation = false;
  if (game.animationCallback != nullptr) {
    game.animationCallback();
    game.animationCallback = nullptr;
  }
}

// Non-blocking animation update - called from loop()
void updateAnimation() {
  if (game.currentAnimation == ANIM_NONE) return;

  unsigned long currentTime = millis();

  switch (game.currentAnimation) {
    case ANIM_STARTUP:
      updateStartupAnimation(currentTime);
      break;
    case ANIM_WIN:
      updateWinAnimation(currentTime);
      break;
    case ANIM_DRAW:
      updateDrawAnimation(currentTime);
      break;
    case ANIM_GOODBYE:
      updateGoodbyeAnimation(currentTime);
      break;
    default:
      break;
  }
}

// Non-blocking startup screen animation
void updateStartupAnimation(unsigned long currentTime) {
  if (game.animationStep == 0) {
    // Initial setup
    turnMatrixOn();
    matrix.fillScreen(colors[0]);

    // Player 1 name
    String p1Name = game.player1Name;
    if (p1Name.length() > 9) p1Name = p1Name.substring(0, 9);
    int p1Width = p1Name.length() * 6;
    matrix.setCursor((64 - p1Width) / 2, 1);
    matrix.setTextColor(colors[1]);
    matrix.print(p1Name);

    // "VS" text
    matrix.setCursor(26, 8);
    matrix.setTextColor(matrix.color565(255, 255, 255));
    matrix.print("VS");

    // Player 2 name
    String p2Name = game.player2Name;
    if (p2Name.length() > 9) p2Name = p2Name.substring(0, 9);
    int p2Width = p2Name.length() * 6;
    matrix.setCursor((64 - p2Width) / 2, 15);
    matrix.setTextColor(colors[2]);
    matrix.print(p2Name);

    // "READY!" text
    matrix.setCursor(14, 24);
    matrix.setTextColor(colors[3]);
    matrix.print("READY!");

    matrix.show();
    game.lastAnimationUpdate = currentTime;
    game.animationStep = 1;
  }
  else if (game.animationStep == 1) {
    // Wait 2500ms
    if (currentTime - game.lastAnimationUpdate >= 2500) {
      endAnimation();
    }
  }
}

// Non-blocking win animation
void updateWinAnimation(unsigned long currentTime) {
  // Step 0-5: Flash effect (6 flashes, 300ms each) - COMMENTED OUT to reduce LED brightness
  /*
  if (game.animationStep < 6) {
    if (currentTime - game.lastAnimationUpdate >= 300) {
      if (game.animationStep % 2 == 0) {
        matrix.fillScreen((game.animationWinnerSymbol == 'X') ? colors[1] : colors[2]);
      } else {
        matrix.fillScreen(colors[0]);
      }
      matrix.show();
      game.lastAnimationUpdate = currentTime;
      game.animationStep++;
    }
  }
  */
  // Skip to step 6 immediately
  if (game.animationStep < 6) {
    game.animationStep = 6;
    game.lastAnimationUpdate = currentTime;
  }
  // Step 6: Show winner name
  else if (game.animationStep == 6) {
    matrix.fillScreen(colors[0]);
    matrix.setTextSize(1);
    matrix.setTextColor((game.animationWinnerSymbol == 'X') ? colors[1] : colors[2]);

    String winnerName = game.animationWinnerName;
    if (winnerName.length() > 10) {
      winnerName = winnerName.substring(0, 10);
    }

    // Center winner name
    int nameWidth = winnerName.length() * 6;
    matrix.setCursor((64 - nameWidth) / 2, 8);
    matrix.print(winnerName);

    // Center "WINS!" (5 chars * 6px = 30px, (64-30)/2 = 17)
    matrix.setCursor(17, 18);
    matrix.print("WINS!");
    matrix.show();
    game.lastAnimationUpdate = currentTime;
    game.animationStep = 7;
  }
  // Step 7: Wait 1500ms
  else if (game.animationStep == 7) {
    if (currentTime - game.lastAnimationUpdate >= 1500) {
      game.lastAnimationUpdate = currentTime;
      game.animationStep = 8;
    }
  }
  // Steps 8-87: Confetti animation (80 frames, 100ms each = 8 seconds) with winner text
  else if (game.animationStep < 88) {
    if (currentTime - game.lastAnimationUpdate >= 100) {
      matrix.fillScreen(colors[0]);

      // Redraw winner text
      matrix.setTextSize(1);
      matrix.setTextColor((game.animationWinnerSymbol == 'X') ? colors[1] : colors[2]);
      String winnerName = game.animationWinnerName;
      if (winnerName.length() > 10) {
        winnerName = winnerName.substring(0, 10);
      }
      int nameWidth = winnerName.length() * 6;
      matrix.setCursor((64 - nameWidth) / 2, 8);
      matrix.print(winnerName);
      matrix.setCursor(17, 18);
      matrix.print("WINS!");

      // Draw random confetti pixels
      for (int i = 0; i < 30; i++) {
        int x = random(64);
        int y = random(32);
        uint16_t confettiColor;
        int colorChoice = random(4);
        if (colorChoice == 0) confettiColor = colors[1]; // Red
        else if (colorChoice == 1) confettiColor = colors[2]; // Blue
        else if (colorChoice == 2) confettiColor = colors[3]; // Green
        else confettiColor = matrix.color565(255, 255, 0); // Yellow
        matrix.drawPixel(x, y, confettiColor);
      }

      matrix.show();
      game.lastAnimationUpdate = currentTime;
      game.animationStep++;
    }
  }
  // Step 88: End animation
  else if (game.animationStep == 88) {
    endAnimation();
  }
}

// Non-blocking draw animation
void updateDrawAnimation(unsigned long currentTime) {
  // Steps 0-35: Rainbow effect (3 cycles, 12 steps per cycle, 50ms each) - COMMENTED OUT to reduce LED brightness
  /*
  if (game.animationStep < 36) {
    if (currentTime - game.lastAnimationUpdate >= 50) {
      int hue = (game.animationStep % 12) * 30;
      uint16_t rainbowColor = matrix.colorHSV(hue * 65536 / 360, 255, 100);
      matrix.fillScreen(rainbowColor);
      matrix.show();
      game.lastAnimationUpdate = currentTime;
      game.animationStep++;
    }
  }
  */
  // Skip to step 36 immediately
  if (game.animationStep < 36) {
    game.animationStep = 36;
    game.lastAnimationUpdate = currentTime;
  }
  // Step 36: Show player names (VS screen)
  else if (game.animationStep == 36) {
    showPlayerVs();
    game.lastAnimationUpdate = currentTime;
    game.animationStep = 37;
  }
  // Step 37: Wait 1500ms then show DRAW
  else if (game.animationStep == 37) {
    if (currentTime - game.lastAnimationUpdate >= 1500) {
      matrix.fillScreen(colors[0]);
      matrix.setCursor(20, 12);  // Centered for 5 chars "DRAW!"
      matrix.setTextColor(colors[3]);
      matrix.print("DRAW!");
      matrix.show();
      game.lastAnimationUpdate = currentTime;
      game.animationStep = 38;
    }
  }
  // Step 38: Wait 1500ms
  else if (game.animationStep == 38) {
    if (currentTime - game.lastAnimationUpdate >= 1500) {
      game.animationStep = 39;
      game.lastAnimationUpdate = currentTime;
    }
  }
  // Steps 39-118: Bouncing dots effect (80 frames, 100ms each = 8 seconds) with DRAW text - minimal light
  else if (game.animationStep < 119) {
    if (currentTime - game.lastAnimationUpdate >= 100) {
      matrix.fillScreen(colors[0]);

      // Redraw DRAW! text
      matrix.setTextSize(1);
      matrix.setTextColor(colors[3]);
      matrix.setCursor(20, 12);
      matrix.print("DRAW!");

      // Create bouncing dots animation with minimal light (only 6-8 pixels)
      int frame = game.animationStep - 39;

      // Dot 1: Red dot moving in a circle around the text
      int angle1 = (frame * 12) % 360;
      int x1 = 32 + (int)(20 * cos(angle1 * 3.14159 / 180));
      int y1 = 16 + (int)(10 * sin(angle1 * 3.14159 / 180));
      if (!(y1 >= 11 && y1 <= 19 && x1 >= 19 && x1 <= 51)) {
        matrix.drawPixel(x1, y1, colors[1]);
      }

      // Dot 2: Blue dot moving opposite direction
      int angle2 = (360 - frame * 12) % 360;
      int x2 = 32 + (int)(20 * cos(angle2 * 3.14159 / 180));
      int y2 = 16 + (int)(10 * sin(angle2 * 3.14159 / 180));
      if (!(y2 >= 11 && y2 <= 19 && x2 >= 19 && x2 <= 51)) {
        matrix.drawPixel(x2, y2, colors[2]);
      }

      // Dot 3: Green dot bouncing vertically
      int y3 = 3 + abs((frame % 20) - 10);
      if (!(y3 >= 11 && y3 <= 19)) {
        matrix.drawPixel(10, y3, colors[3]);
      }

      // Dot 4: Yellow dot bouncing on right side
      int y4 = 3 + abs(((frame + 10) % 20) - 10);
      if (!(y4 >= 11 && y4 <= 19)) {
        matrix.drawPixel(53, y4, matrix.color565(255, 255, 0));
      }

      matrix.show();
      game.lastAnimationUpdate = currentTime;
      game.animationStep++;
    }
  }
  // Step 119: Wait 1000ms then turn off
  else if (game.animationStep == 119) {
    if (currentTime - game.lastAnimationUpdate >= 1000) {
      turnMatrixOff();
      endAnimation();
    }
  }
}


// Non-blocking goodbye animation
void updateGoodbyeAnimation(unsigned long currentTime) {
  if (game.animationStep == 0) {
    turnMatrixOn();
    matrix.fillScreen(colors[0]);
    matrix.setCursor(8, 12);
    matrix.setTextColor(colors[3]);
    matrix.print("GOODBYE!");
    matrix.show();
    game.lastAnimationUpdate = currentTime;
    game.animationStep = 1;
  }
  else if (game.animationStep == 1) {
    if (currentTime - game.lastAnimationUpdate >= 2000) {
      turnMatrixOff();
      endAnimation();
    }
  }
}

void showStartupScreen() {
  startAnimation(ANIM_STARTUP);
}

void showStartupScreenBlocking() {
  turnMatrixOn();

  matrix.fillScreen(colors[0]);

  // Player 1 name - centered horizontally, moved higher
  String p1Name = game.player1Name;
  if (p1Name.length() > 9) p1Name = p1Name.substring(0, 9);
  int p1Width = p1Name.length() * 6; // 6 pixels per character
  matrix.setCursor((64 - p1Width) / 2, 1);
  matrix.setTextColor(colors[1]);
  matrix.print(p1Name);

  // "VS" text - centered, moved higher
  matrix.setCursor(26, 8);
  matrix.setTextColor(matrix.color565(255, 255, 255));
  matrix.print("VS");

  // Player 2 name - centered horizontally, moved higher
  String p2Name = game.player2Name;
  if (p2Name.length() > 9) p2Name = p2Name.substring(0, 9);
  int p2Width = p2Name.length() * 6; // 6 pixels per character
  matrix.setCursor((64 - p2Width) / 2, 15);
  matrix.setTextColor(colors[2]);
  matrix.print(p2Name);

  // "READY!" text - centered with more space from names
  matrix.setCursor(14, 24);
  matrix.setTextColor(colors[3]);
  matrix.print("READY!");

  matrix.show();
  delay(2500);
}

void showWelcomeScreen() {
  turnMatrixOn();

  matrix.fillScreen(colors[0]);

  // Title text
  matrix.setCursor(8, 4);
  matrix.setTextColor(colors[3]);
  matrix.print("TIC-TAC");

  matrix.setCursor(20, 12);
  matrix.setTextColor(colors[1]);
  matrix.print("TOE");

  // Welcome message
  matrix.setCursor(8, 22);
  matrix.setTextColor(matrix.color565(255, 255, 255));
  matrix.print("WELCOME!");

  matrix.show();
}

void showPlayerVs() {
  turnMatrixOn();

  matrix.fillScreen(colors[0]);

  // Player 1 name - centered horizontally and vertically positioned
  String p1Name = game.player1Name;
  if (p1Name.length() > 9) p1Name = p1Name.substring(0, 9);
  int p1Width = p1Name.length() * 6; // 6 pixels per character
  matrix.setCursor((64 - p1Width) / 2, 2);  // Move up to y=2
  matrix.setTextColor(colors[1]);
  matrix.print(p1Name);

  // "VS" text - centered horizontally and vertically
  matrix.setCursor(26, 12);  // Move up to y=12 (closer to true center)
  matrix.setTextColor(matrix.color565(255, 255, 255));
  matrix.print("VS");

  // Player 2 name - centered horizontally and vertically positioned
  String p2Name = game.player2Name;
  if (p2Name.length() > 9) p2Name = p2Name.substring(0, 9);
  int p2Width = p2Name.length() * 6; // 6 pixels per character
  matrix.setCursor((64 - p2Width) / 2, 22);  // Move up to y=22
  matrix.setTextColor(colors[2]);
  matrix.print(p2Name);

  matrix.show();
}

void drawTicTacToeGrid() {
  if (!game.matrixOn) return;

  matrix.fillScreen(colors[0]);

  // Grid layout: Move grid down to leave space for player name at top
  // Grid area: 60x24 pixels, starting at y=8
  uint16_t gridColor = colors[3];

  // Vertical lines at x=20, x=40
  for (int y = 8; y < 32; y++) {
    matrix.drawPixel(20, y, gridColor);
    matrix.drawPixel(40, y, gridColor);
  }

  // Horizontal lines at y=16, y=24
  for (int x = 2; x < 62; x++) {
    matrix.drawPixel(x, 16, gridColor);
    matrix.drawPixel(x, 24, gridColor);
  }

  // Draw pieces or cell numbers
  for (int i = 0; i < 9; i++) {
    if (game.board[i] != ' ') {
      drawPiece(i, game.board[i]);
    } else {
      drawCellNumber(i);
    }
  }

  // Show current player indicator
  if (game.gameActive && !game.showingAnimation) {
    showCurrentPlayer();
  }

  matrix.show();
}

void drawPiece(int position, char symbol) {
  int row = position / 3;
  int col = position % 3;

  // Cell centers: grid starts at y=8, each cell is 20x8 pixels
  int centerX = 11 + col * 20;  // Centers at x=11, 31, 51
  int centerY = 12 + row * 8;   // Centers at y=12, 20, 28

  uint16_t color = (symbol == game.player1Symbol) ? colors[1] : colors[2];

  if (symbol == 'X') {
    // Draw X - 6x6 pixel size to fit in cells
    for (int i = -3; i <= 3; i++) {
      // Main diagonal lines with thickness
      matrix.drawPixel(centerX + i, centerY + i, color);
      matrix.drawPixel(centerX + i, centerY - i, color);
      // Add thickness
      if (i != 0) {
        matrix.drawPixel(centerX + i - 1, centerY + i, color);
        matrix.drawPixel(centerX + i + 1, centerY + i, color);
        matrix.drawPixel(centerX + i - 1, centerY - i, color);
        matrix.drawPixel(centerX + i + 1, centerY - i, color);
      }
    }
  } else if (symbol == 'O') {
    // Draw O - 6x6 pixel circle to match X size
    matrix.drawCircle(centerX, centerY, 3, color);
    matrix.drawCircle(centerX, centerY, 2, color);
  }
}

void drawCellNumber(int position) {
  int row = position / 3;
  int col = position % 3;

  // Cell centers: grid starts at y=8, each cell is 20x8 pixels

  // Cell centers: grid starts at y=8, each cell is 20x8 pixels
  int centerX = 11 + col * 20;  // Centers at x=11, 31, 51
  int centerY = 12 + row * 8;   // Centers at y=12, 20, 28

  // Position number display (1-9, not 0-8)
  int displayNumber = position + 1;

  // Draw number in white with small font
  matrix.setCursor(centerX - 2, centerY - 3);
  matrix.setTextSize(1);
  matrix.setTextColor(matrix.color565(255, 255, 255));
  matrix.print(displayNumber);
}

void showCurrentPlayer() {
  uint16_t playerColor = (game.currentPlayer == 1) ? colors[1] : colors[2];
  String currentName = (game.currentPlayer == 1) ? game.player1Name : game.player2Name;

  // Draw square bracket-style border around game area

  // Top corners
  for (int i = 0; i < 3; i++) {
    matrix.drawPixel(1 + i, 7, playerColor);      // Top-left corner
    matrix.drawPixel(61 - i, 7, playerColor);     // Top-right corner
  }

  // Bottom corners
  for (int i = 0; i < 3; i++) {
    matrix.drawPixel(1 + i, 31, playerColor);     // Bottom-left corner
    matrix.drawPixel(61 - i, 31, playerColor);    // Bottom-right corner
  }

  // Vertical lines connecting corners (like bracket sides)
  for (int y = 8; y < 31; y++) {
    matrix.drawPixel(1, y, playerColor);          // Left bracket line
    matrix.drawPixel(62, y, playerColor);         // Right bracket line
  }

  // Show current player name at top (clear area)
  matrix.setCursor(2, 0);
  matrix.setTextSize(1);
  matrix.setTextColor(playerColor);

  // Truncate name if too long
  String displayName = currentName;
  if (displayName.length() > 9) {
    displayName = displayName.substring(0, 9);
  }

  matrix.print(displayName);
}


bool checkWin() {
  // Check rows
  for (int i = 0; i < 9; i += 3) {
    if (game.board[i] != ' ' && game.board[i] == game.board[i+1] && game.board[i] == game.board[i+2]) {
      game.winner = game.board[i];
      return true;
    }
  }

  // Check columns
  for (int i = 0; i < 3; i++) {
    if (game.board[i] != ' ' && game.board[i] == game.board[i+3] && game.board[i] == game.board[i+6]) {
      game.winner = game.board[i];
      return true;
    }
  }

  // Check diagonals
  if (game.board[0] != ' ' && game.board[0] == game.board[4] && game.board[0] == game.board[8]) {
    game.winner = game.board[0];
    return true;
  }
  if (game.board[2] != ' ' && game.board[2] == game.board[4] && game.board[2] == game.board[6]) {
    game.winner = game.board[2];
    return true;
  }

  return false;
}

bool isBoardFull() {
  for (int i = 0; i < 9; i++) {
    if (game.board[i] == ' ') return false;
  }
  return true;
}

void winAnimation() {
  winAnimationWithParams(game.pendingWinnerName, game.pendingWinnerSymbol);
}

void winAnimationWithParams(String winnerName, char winnerSymbol) {
  turnMatrixOn();
  game.animationWinnerName = winnerName;
  game.animationWinnerSymbol = winnerSymbol;
  // After win animation, trigger goodbye animation
  startAnimation(ANIM_WIN, []() { startAnimation(ANIM_GOODBYE); });
}

void drawAnimation() {
  // After draw animation, trigger goodbye animation
  startAnimation(ANIM_DRAW, []() { startAnimation(ANIM_GOODBYE); });
}


void handleHTTPRequest() {
  WiFiClient client = server.available();
  if (!client) return;

  // Update activity time on any HTTP request
  game.lastActivityTime = millis();

  String request = "";
  int contentLength = 0;
  while (client.connected() && client.available()) {
    String line = client.readStringUntil('\n');
    if (line.startsWith("Content-Length:")) {
      contentLength = line.substring(15).toInt();
    }
    if (line == "\r") break;
    if (request == "") request = line;
  }

  String response = "";
  String httpResponse = "";

  if (request.indexOf("GET /game/status") >= 0) {
    response = getGameStatus();
    httpResponse = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n\r\n" + response;
  }
  else if (request.indexOf("POST /game/new") >= 0) {
    String body = "";
    unsigned long t0 = millis();
    while ((int)body.length() < contentLength && (millis() - t0) < 250) {
      while (client.available() && (int)body.length() < contentLength) {
        body += (char)client.read();
      }
      delay(1);
    }
    response = startNewGame(body);
    httpResponse = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n\r\n" + response;
  }
  else if (request.indexOf("POST /game/move") >= 0) {
    String body = "";
    unsigned long t0 = millis();
    while ((int)body.length() < contentLength && (millis() - t0) < 250) {
      while (client.available() && (int)body.length() < contentLength) {
        body += (char)client.read();
      }
      delay(1);
    }
    response = makeMove(body);
    httpResponse = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n\r\n" + response;
  }
  else if (request.indexOf("POST /game/reset") >= 0) {
    response = resetGame();
    httpResponse = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n\r\n" + response;
  }
  else if (request.indexOf("POST /game/fullreset") >= 0) {
    response = fullResetGame();
    httpResponse = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n\r\n" + response;
  }
  else if (request.indexOf("POST /game/end") >= 0) {
    response = endGame();
    httpResponse = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n\r\n" + response;
  }
  else if (request.indexOf("POST /game/welcome") >= 0) {
    response = showWelcome();
    httpResponse = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n\r\n" + response;
  }
  else if (request.indexOf("POST /game/playervs") >= 0) {
    response = showVersus();
    httpResponse = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n\r\n" + response;
  }
  else if (request.indexOf("POST /game/start") >= 0) {
    response = startGame();
    httpResponse = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n\r\n" + response;
  }
  else if (request.indexOf("POST /game/winanim") >= 0) {
    String body = "";
    unsigned long t0 = millis();
    while ((int)body.length() < contentLength && (millis() - t0) < 250) {
      while (client.available() && (int)body.length() < contentLength) {
        body += (char)client.read();
      }
      delay(1);
    }
    response = playWinAnimation(body);
    httpResponse = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n\r\n" + response;
  }
  else if (request.indexOf("POST /game/drawanim") >= 0) {
    response = playDrawAnimation();
    httpResponse = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n\r\n" + response;
  }
  else if (request.indexOf("POST /game/setup") >= 0) {
    String body = "";
    unsigned long t0 = millis();
    while ((int)body.length() < contentLength && (millis() - t0) < 250) {
      while (client.available() && (int)body.length() < contentLength) {
        body += (char)client.read();
      }
      delay(1);
    }
    response = startGameClear(body);
    httpResponse = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n\r\n" + response;
  }
  else {
    httpResponse = "HTTP/1.1 404 Not Found\r\n\r\n";
  }

  client.print(httpResponse);
  client.stop();
}

String getGameStatus() {
  JsonDocument doc;

  // Determine game status
  String gameStatus;
  if (!game.gameStarted) {
    gameStatus = "not_configured";
  } else if (!game.gameActive) {
    if (game.isDraw) {
      gameStatus = "ended_draw";
    } else if (game.winner != ' ') {
      gameStatus = "ended_winner";
    } else {
      gameStatus = "ended";
    }
  } else {
    gameStatus = "playing";
  }

  doc["game_status"] = gameStatus;
  doc["current_player"] = (game.currentPlayer == 1) ? game.player1Name : game.player2Name;
  doc["winner"] = String(game.winner);
  doc["is_draw"] = game.isDraw;
  // Busy removed: firmware endpoints are blocking again for simplicity
  doc["player1_name"] = game.player1Name;
  doc["player2_name"] = game.player2Name;
  doc["player1_symbol"] = String(game.player1Symbol);
  doc["player2_symbol"] = String(game.player2Symbol);

  JsonArray board = doc["board"].to<JsonArray>();
  for (int i = 0; i < 9; i++) {
    board.add(String(game.board[i]));
  }

  String response;
  serializeJson(doc, response);
  return response;
}

String startNewGame(String body) {
  JsonDocument doc;
  deserializeJson(doc, body);

  if (doc["player1Name"].is<String>()) game.player1Name = doc["player1Name"].as<String>();
  if (doc["player2Name"].is<String>()) game.player2Name = doc["player2Name"].as<String>();

  // Handle symbol choice - if user_symbol is specified, assign it to the user
  if (doc["user_symbol"].is<String>()) {
    char userChoice = doc["user_symbol"].as<String>()[0];
    String userName = doc["user_name"].is<String>() ? doc["user_name"].as<String>() : "User";
    String aiName = doc["ai_name"].is<String>() ? doc["ai_name"].as<String>() : "AI";

    if (userChoice == 'X' || userChoice == 'x') {
      game.player1Name = userName;
      game.player2Name = aiName;
      game.player1Symbol = 'X';
      game.player2Symbol = 'O';
    } else {
      game.player1Name = aiName;
      game.player2Name = userName;
      game.player1Symbol = 'X';
      game.player2Symbol = 'O';
    }
  } else {
    // Fallback to manual symbol assignment
    if (doc["player1Symbol"].is<String>()) game.player1Symbol = doc["player1Symbol"].as<String>()[0];
    if (doc["player2Symbol"].is<String>()) game.player2Symbol = doc["player2Symbol"].as<String>()[0];
  }

  if (doc["firstPlayer"].is<int>()) game.currentPlayer = doc["firstPlayer"];

  // Reset board
  for (int i = 0; i < 9; i++) {
    game.board[i] = ' ';
  }

  game.gameActive = true;
  game.winner = ' ';
  game.isDraw = false;
  game.showingAnimation = false;
  game.gameStarted = true;

  showStartupScreen();
  drawTicTacToeGrid();

  return "{\"status\":\"Game started\"}";
}

String makeMove(String body) {
  if (!game.gameActive) {
    return "{\"error\":\"Game not active\"}";
  }

  // Prevent moves before initialization
  if (!game.gameStarted) {
    return "{\"error\":\"Game not initialized. Start with coin flip.\"}";
  }

  JsonDocument doc;
  deserializeJson(doc, body);

  // Optional turn validation: accept player number or name and enforce turn order
  if (doc["player"].is<int>() || doc["player_name"].is<String>()) {
    int intendedPlayer = 0;
    if (doc["player"].is<int>()) {
      intendedPlayer = doc["player"].as<int>();
    } else {
      String pn = doc["player_name"].as<String>();
      if (pn == game.player1Name) intendedPlayer = 1;
      else if (pn == game.player2Name) intendedPlayer = 2;
      else return "{\"error\":\"Unknown player\"}";
    }
    if (intendedPlayer != game.currentPlayer) {
      return "{\"error\":\"Not your turn\"}";
    }
  }

  int position = doc["position"];
  if (position < 1 || position > 9) {
    return "{\"error\":\"Invalid position\"}";
  }

  position--; // Convert to 0-based index

  if (game.board[position] != ' ') {
    return "{\"error\":\"Position already taken\"}";
  }

  // Make move
  char symbol = (game.currentPlayer == 1) ? game.player1Symbol : game.player2Symbol;
  game.board[position] = symbol;
  game.lastMoveTime = millis();

  // First draw: show grid with current player name and their new piece
  drawTicTacToeGrid();

  // Check for win
  if (checkWin()) {
    game.gameActive = false;
    if (game.winner == game.player1Symbol) {
      game.player1Wins++;
    } else {
      game.player2Wins++;
    }
    return "{\"status\":\"Move made\",\"game_ended\":true,\"winner\":\"" + String(game.winner) + "\"}";
  }
  // Check for draw
  else if (isBoardFull()) {
    game.gameActive = false;
    game.isDraw = true;
    return "{\"status\":\"Move made\",\"game_ended\":true,\"draw\":true}";
  }
  // Continue game
  else {
    // Wait 1 second before switching to next player
    delay(1000);

    // Switch to next player
    game.currentPlayer = (game.currentPlayer == 1) ? 2 : 1;

    // Second draw: show grid with next player's name
    drawTicTacToeGrid();
  }

  return "{\"status\":\"Move made\"}";
}

String resetGame() {
  for (int i = 0; i < 9; i++) {
    game.board[i] = ' ';
  }

  game.gameActive = true;
  game.winner = ' ';
  game.isDraw = false;
  game.currentPlayer = 1;
  game.showingAnimation = false;

  drawTicTacToeGrid();

  return "{\"status\":\"Game reset\"}";
}

String fullResetGame() {
  // Reset all game state to defaults
  for (int i = 0; i < 9; i++) {
    game.board[i] = ' ';
  }

  game.player1Name = "Player1";
  game.player2Name = "Player2";
  game.player1Symbol = 'X';
  game.player2Symbol = 'O';
  game.currentPlayer = 1;
  game.gameActive = false;
  game.winner = ' ';
  game.isDraw = false;
  game.player1Wins = 0;
  game.player2Wins = 0;
  game.lastMoveTime = 0;
  game.showingAnimation = false;
  game.gameStarted = false;
  game.pendingWinAnimation = false;
  game.pendingDrawAnimation = false;
  game.animationStartTime = 0;
  game.pendingWinnerName = "";
  game.pendingWinnerSymbol = ' ';

  // Turn off matrix and reset activity timer
  turnMatrixOff();
  game.lastActivityTime = millis();

  return "{\"status\":\"Full reset completed - ready for new players\"}";
}


String showWelcome() {
  showWelcomeScreen();
  return "{\"status\":\"Welcome screen displayed\"}";
}

String showVersus() {
  showPlayerVs();
  return "{\"status\":\"Player vs screen displayed\"}";
}

String startGame() {
  if (!game.gameStarted) {
    return "{\"error\":\"Game not configured. Use setup first.\"}";
  }

  showStartupScreenBlocking();
  drawTicTacToeGrid();
  return "{\"status\":\"Game started, grid displayed\"}";
}

String startGameClear(String body) {
  JsonDocument doc;
  deserializeJson(doc, body);

  // Clear parameter structure:
  // user_name, bot_name - player names
  // user_symbol - X or O for user
  // starting_player - name of who goes first

  String userName = doc["user_name"].is<String>() ? doc["user_name"].as<String>() : "User";
  String botName = doc["bot_name"].is<String>() ? doc["bot_name"].as<String>() : "Bot";
  char userSymbol = doc["user_symbol"].is<String>() ? doc["user_symbol"].as<String>()[0] : 'X';
  String startingPlayer = doc["starting_player"].is<String>() ? doc["starting_player"].as<String>() : userName;

  // Assign based on symbol choice
  if (userSymbol == 'X' || userSymbol == 'x') {
    game.player1Name = userName;   // User gets X (Player 1)
    game.player2Name = botName;    // Bot gets O (Player 2)
    game.player1Symbol = 'X';
    game.player2Symbol = 'O';
  } else {
    game.player1Name = botName;    // Bot gets X (Player 1)
    game.player2Name = userName;   // User gets O (Player 2)
    game.player1Symbol = 'X';
    game.player2Symbol = 'O';
  }

  // Set who starts based on name
  if (startingPlayer == game.player1Name) {
    game.currentPlayer = 1;
  } else if (startingPlayer == game.player2Name) {
    game.currentPlayer = 2;
  } else {
    // Default to user starting if name doesn't match
    game.currentPlayer = (game.player1Name == userName) ? 1 : 2;
  }

  // Reset board
  for (int i = 0; i < 9; i++) {
    game.board[i] = ' ';
  }

  game.gameActive = true;
  game.winner = ' ';
  game.isDraw = false;
  game.showingAnimation = false;
  game.gameStarted = true;

  // Clear response showing final assignments
  JsonDocument response;
  response["status"] = "Game setup complete";
  response["user"]["name"] = userName;
  response["user"]["symbol"] = (game.player1Name == userName) ? "X" : "O";
  response["user"]["player_number"] = (game.player1Name == userName) ? 1 : 2;
  response["bot"]["name"] = botName;
  response["bot"]["symbol"] = (game.player1Name == botName) ? "X" : "O";
  response["bot"]["player_number"] = (game.player1Name == botName) ? 1 : 2;
  response["starting_player"] = (game.currentPlayer == 1) ? game.player1Name : game.player2Name;
  response["current_player"] = (game.currentPlayer == 1) ? game.player1Name : game.player2Name;

  String responseStr;
  serializeJson(response, responseStr);
  return responseStr;
}

String playWinAnimation(String body) {
  JsonDocument doc;
  deserializeJson(doc, body);

  String winnerName = doc["winner_name"].is<String>() ? doc["winner_name"].as<String>() : "Winner";
  char winnerSymbol = doc["winner_symbol"].is<String>() ? doc["winner_symbol"].as<String>()[0] : 'X';

  game.pendingWinnerName = winnerName;
  game.pendingWinnerSymbol = winnerSymbol;
  game.pendingWinAnimation = true;
  game.animationStartTime = millis() + 500; // Start after 500ms delay

  return "{\"status\":\"Win animation started\",\"winner\":\"" + winnerName + "\"}";
}

String playDrawAnimation() {
  game.pendingDrawAnimation = true;
  game.animationStartTime = millis() + 500; // Start after 500ms delay
  return "{\"status\":\"Draw animation started\"}";
}

String endGame() {
  game.gameActive = false;
  game.gameStarted = false;
  game.winner = ' ';
  game.isDraw = false;

  // Show goodbye animation (non-blocking)
  startAnimation(ANIM_GOODBYE);

  return "{\"status\":\"Game ending, goodbye animation started\"}";
}

void setup(void) {
  Serial.begin(9600);

  // Initialize matrix
  ProtomatterStatus status = matrix.begin();
  Serial.print("Protomatter begin() status: ");
  Serial.println((int)status);
  if(status != PROTOMATTER_OK) {
    for(;;);
  }

  // Setup WiFi
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Connecting to WiFi...");
  }

  Serial.println("WiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());

  server.begin();
  Serial.println("Server started");

  // Initialize display
  matrix.setTextWrap(false);

  // Start with matrix off to save energy
  game.matrixOn = false;
  matrix.fillScreen(colors[0]);
  matrix.show();

  // Initialize activity timer and WiFi status
  game.lastActivityTime = millis();
  game.lastWiFiCheck = millis();
  game.wifiConnected = true;

  Serial.println("Matrix Portal M4 Tic-Tac-Toe Server Ready!");
}

void checkWiFiConnection() {
  // Check WiFi status every 5 seconds
  if (millis() - game.lastWiFiCheck > 5000) {
    game.lastWiFiCheck = millis();

    if (WiFi.status() != WL_CONNECTED) {
      if (game.wifiConnected) {
        Serial.println("WiFi connection lost! Attempting reconnection...");
        game.wifiConnected = false;
        game.wifiReconnectAttempt = 0;
      }

      // Exponential backoff: 1s, 2s, 4s, 8s, then 15s max
      unsigned long backoffDelay = min(15000UL, 1000UL << game.wifiReconnectAttempt);

      if (millis() - game.lastWiFiCheck >= backoffDelay) {
        Serial.print("Reconnection attempt ");
        Serial.print(game.wifiReconnectAttempt + 1);
        Serial.print(" (delay: ");
        Serial.print(backoffDelay);
        Serial.println("ms)");

        WiFi.begin(ssid, password);
        game.wifiReconnectAttempt++;
        game.lastWiFiCheck = millis();
      }
    } else {
      if (!game.wifiConnected) {
        Serial.println("WiFi reconnected!");
        Serial.print("IP address: ");
        Serial.println(WiFi.localIP());
        game.wifiConnected = true;
        game.wifiReconnectAttempt = 0;
      }
    }
  }
}

void loop(void) {
  // Update non-blocking animations
  updateAnimation();

  // Check WiFi connection status
  checkWiFiConnection();

  // Only handle HTTP requests if WiFi is connected
  if (game.wifiConnected) {
    handleHTTPRequest();
  }

  // Handle pending animations (legacy compatibility for delayed starts)
  if (game.pendingWinAnimation && millis() >= game.animationStartTime) {
    game.pendingWinAnimation = false;
    winAnimation();
  }
  else if (game.pendingDrawAnimation && millis() >= game.animationStartTime) {
    game.pendingDrawAnimation = false;
    drawAnimation();
  }

  // Auto-shutoff after 2 minutes (120000ms) of inactivity
  if (game.matrixOn && game.lastActivityTime > 0 &&
      (millis() - game.lastActivityTime) > 120000) {
    fullResetGame();
    Serial.println("Full reset after 2 minutes of inactivity - ready for new players");
  }

  delay(10);
}
