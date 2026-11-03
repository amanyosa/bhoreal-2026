// Tic-tac-toe (3 en ratlla), for two players or against the machine.
//
// On entering, pick the mode: tap the left half of the grid (red and green
// icon) for two players, or the right half (red and blue icon) to play red
// against the machine, which plays blue.
//
// Grid layout: the whole 8x8 is the board. Each of the 9 cells is a 2x2
// block (rows and cols 0-1, 3-4, 6-7); rows 2 and 5 and cols 2 and 5 are
// the white lines between them. Tap any LED of a free cell to claim it.
//
// The three winning cells flash; a full board with no winner is a draw
// and every cell blinks. Then tap anywhere for a new game, which the
// other player starts. To change mode, go back to the menu.
//
// The machine takes a winning cell if it has one and usually blocks yours,
// then prefers the centre and the corners; it can be beaten, which is the
// point for small children.

#include "Apps.h"
#include "BhorealHw.h"

namespace tictactoe {

const uint16_t RESTART_GUARD_MS = 1000;  // ignore taps right after the end
const uint16_t MACHINE_THINK_MS = 700;
const uint8_t MISS_BLOCK_CHANCE = 4;     // 1 in 4 times the machine forgets to block

enum Cell : uint8_t { EMPTY, RED, GREEN };  // in machine mode GREEN is the machine
const uint8_t color[3][3] = {{0, 0, 0}, {200, 0, 0}, {40, 200, 0}};
const uint8_t MACHINE_COLOR[3] = {0, 60, 200};

enum Mode : uint8_t { CHOOSING, TWO_PLAYERS, VS_MACHINE };
enum State : uint8_t { PLAYING, WON, DRAW };

const uint8_t lines[8][3] = {
    {0, 1, 2}, {3, 4, 5}, {6, 7, 8},  // rows
    {0, 3, 6}, {1, 4, 7}, {2, 5, 8},  // columns
    {0, 4, 8}, {2, 4, 6},             // diagonals
};

Mode mode = CHOOSING;
State state = PLAYING;
uint8_t board[9];
Cell player = RED;
Cell starter = RED;
int8_t winLine = -1;
uint32_t endedAt;
uint32_t machineAt;
bool dirty = true;

bool machineTurn() { return mode == VS_MACHINE && state == PLAYING && player == GREEN; }

const uint8_t* colorOf(uint8_t who) {
  return who == GREEN && mode == VS_MACHINE ? MACHINE_COLOR : color[who];
}

void newGame() {
  memset(board, EMPTY, sizeof(board));
  player = starter;
  state = PLAYING;
  winLine = -1;
  machineAt = millis() + MACHINE_THINK_MS;
  dirty = true;
}

void checkEnd() {
  for (uint8_t i = 0; i < 8; i++) {
    const uint8_t* l = lines[i];
    if (board[l[0]] != EMPTY && board[l[0]] == board[l[1]] && board[l[1]] == board[l[2]]) {
      winLine = i;
      state = WON;
    }
  }
  if (state == PLAYING) {
    for (uint8_t i = 0; i < 9; i++)
      if (board[i] == EMPTY) return;
    state = DRAW;
  }
  endedAt = millis();
}

void place(uint8_t cell) {
  board[cell] = player;
  dirty = true;
  checkEnd();
  if (state != PLAYING) return;
  player = player == RED ? GREEN : RED;
  machineAt = millis() + MACHINE_THINK_MS;
}

// The free cell that would complete a line of `who`, or -1.
int8_t completing(uint8_t who) {
  for (const auto& l : lines) {
    uint8_t mine = 0;
    int8_t free = -1;
    for (uint8_t k = 0; k < 3; k++) {
      if (board[l[k]] == who) mine++;
      else if (board[l[k]] == EMPTY) free = l[k];
    }
    if (mine == 2 && free >= 0) return free;
  }
  return -1;
}

// A random free cell among `cells`, or -1.
int8_t randomFree(const uint8_t* cells, uint8_t n) {
  uint8_t options[9], count = 0;
  for (uint8_t i = 0; i < n; i++)
    if (board[cells[i]] == EMPTY) options[count++] = cells[i];
  return count ? options[random(count)] : -1;
}

void machineMove() {
  static const uint8_t corners[4] = {0, 2, 6, 8};
  static const uint8_t all[9] = {0, 1, 2, 3, 4, 5, 6, 7, 8};
  int8_t cell = completing(GREEN);
  if (cell < 0 && random(MISS_BLOCK_CHANCE) != 0) cell = completing(RED);
  if (cell < 0 && board[4] == EMPTY) cell = 4;
  if (cell < 0) cell = randomFree(corners, 4);
  if (cell < 0) cell = randomFree(all, 9);
  if (cell >= 0) place(cell);
}

// Board cell under a button, or -1 for the lines between cells.
int8_t cellAt(uint8_t row, uint8_t col) {
  if (row % 3 == 2 || col % 3 == 2) return -1;
  return (row / 3) * 3 + col / 3;
}

void press(uint8_t row, uint8_t col) {
  if (mode == CHOOSING) {
    mode = col < 4 ? TWO_PLAYERS : VS_MACHINE;
    randomSeed(micros() ^ analogRead(A1));
    starter = RED;
    newGame();
    return;
  }
  if (state != PLAYING) {
    if (millis() - endedAt < RESTART_GUARD_MS) return;
    starter = starter == RED ? GREEN : RED;
    newGame();
    return;
  }
  if (machineTurn()) return;
  int8_t cell = cellAt(row, col);
  if (cell < 0 || board[cell] != EMPTY) return;
  place(cell);
}

bool inWinLine(uint8_t cell) {
  if (winLine < 0) return false;
  const uint8_t* l = lines[winLine];
  return l[0] == cell || l[1] == cell || l[2] == cell;
}

void drawIcon(uint8_t col, const uint8_t* a, const uint8_t* b) {
  bhoreal::setPixel(3, col, a[0], a[1], a[2]);
  bhoreal::setPixel(3, col + 1, b[0], b[1], b[2]);
  bhoreal::setPixel(4, col, b[0], b[1], b[2]);
  bhoreal::setPixel(4, col + 1, a[0], a[1], a[2]);
}

void render() {
  bhoreal::clear();
  if (mode == CHOOSING) {
    drawIcon(1, color[RED], color[GREEN]);
    drawIcon(5, color[RED], MACHINE_COLOR);
    bhoreal::show();
    return;
  }

  bool over = state != PLAYING;
  bool blinkOff = over && (millis() / 250) % 2;

  // White lines between the cells (never below ~30: these LEDs flicker
  // below that).
  if (!over) {
    for (uint8_t i = 0; i < 8; i++) {
      for (uint8_t k = 2; k < 8; k += 3) {
        bhoreal::setPixel(k, i, 60, 60, 60);
        bhoreal::setPixel(i, k, 60, 60, 60);
      }
    }
  }

  for (uint8_t cell = 0; cell < 9; cell++) {
    uint8_t who = board[cell];
    if (who == EMPTY) continue;
    if (blinkOff && (state == DRAW || inWinLine(cell))) continue;
    const uint8_t* c = colorOf(who);
    uint8_t r0 = (cell / 3) * 3, c0 = (cell % 3) * 3;
    for (uint8_t k = 0; k < 4; k++) bhoreal::setPixel(r0 + k / 2, c0 + k % 2, c[0], c[1], c[2]);
  }
  bhoreal::show();
}

void enter() {
  mode = CHOOSING;
  dirty = true;
}

void loop() {
  if (machineTurn() && (int32_t)(millis() - machineAt) >= 0) machineMove();
  if (mode != CHOOSING && state != PLAYING) dirty = true;  // flashing
  if (dirty) {
    render();
    dirty = false;
  }
}

void exit() {}

}  // namespace tictactoe

const App tictactoe::app = {tictactoe::enter, tictactoe::loop, tictactoe::press, tictactoe::exit};
