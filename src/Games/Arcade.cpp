// Action games: Snake, Pong, Blocks, Breakout, Flap.
#include <Arduino.h>
#include <esp_system.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "Games/GameBase.h"
#include "Games/Games.h"
#include "Sound/Sound.h"
#include "UI/Gfx.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

using Gfx::Font;

namespace {

uint32_t rnd(uint32_t n) { return n ? esp_random() % n : 0; }

// ------------------------------------------ Snake ---------------------------------------------

class Snake : public GameBase {
 public:
  Snake()
      : GameBase(1, "Snake",
                 "Original concept: Gremlin's Blockade (1976). Popularised on Nokia phones by Taneli Armanto (1997).") {}

 protected:
  static constexpr int kCols = 40, kRows = 18, kCell = 8, kTop = 25, kMax = kCols * kRows;

  void resetGame() override {
    len_ = 3;
    dir_ = 1;
    turn_ = 0;
    for (int i = 0; i < len_; i++) {
      sx_[i] = (int8_t)(10 - i);
      sy_[i] = 9;
    }
    stepMs_ = 130;
    acc_ = 0;
    placeApple();
  }

  void placeApple() {
    for (int tries = 0; tries < 400; tries++) {
      const int x = (int)rnd(kCols), y = (int)rnd(kRows);
      bool hit = false;
      for (int i = 0; i < len_ && !hit; i++) hit = sx_[i] == x && sy_[i] == y;
      if (!hit) {
        ax_ = x;
        ay_ = y;
        return;
      }
    }
  }

  void update(uint32_t dt) override {
    acc_ += dt;
    if (acc_ < stepMs_) return;
    acc_ -= stepMs_;
    if (turn_ != 0) {
      dir_ = (dir_ + (turn_ > 0 ? 1 : 3)) & 3;
      turn_ = 0;
    }
    static const int dx[4] = {0, 1, 0, -1}, dy[4] = {-1, 0, 1, 0};
    const int nx = sx_[0] + dx[dir_], ny = sy_[0] + dy[dir_];
    if (nx < 0 || ny < 0 || nx >= kCols || ny >= kRows) return finish("Crashed!");
    const bool eat = nx == ax_ && ny == ay_;
    const int limit = eat ? len_ : len_ - 1;  // the tail cell is free unless we grow
    for (int i = 0; i < limit; i++) {
      if (sx_[i] == nx && sy_[i] == ny) return finish("Bit yourself!");
    }
    if (eat && len_ < kMax - 1) len_++;
    memmove(&sx_[1], &sx_[0], (size_t)(len_ - 1));
    memmove(&sy_[1], &sy_[0], (size_t)(len_ - 1));
    sx_[0] = (int8_t)nx;
    sy_[0] = (int8_t)ny;
    if (eat) {
      score_++;
      stepMs_ = (uint32_t)maxi(60, 130 - score_ * 3);
      Sound::beep(900, 30);
      placeApple();
    }
  }

  void onKey(Key k) override {
    if (k == Key::Next) turn_ = 1;
    else if (k == Key::Prev) turn_ = -1;
  }

  void draw(TFT_eSPI& g) override {
    const Theme::Palette& p = Theme::pal();
    g.drawRect(0, kTop - 1, kCols * kCell, kRows * kCell + 2, p.line);
    for (int i = len_ - 1; i >= 0; i--) {
      g.fillRoundRect(sx_[i] * kCell + 1, kTop + sy_[i] * kCell, kCell - 1, kCell - 1, 2, i == 0 ? p.accent2 : p.accent);
    }
    g.fillCircle(ax_ * kCell + 4, kTop + ay_ * kCell + 3, 3, p.warn);
    drawScore(g);
  }

 private:
  int8_t sx_[kMax], sy_[kMax];
  int len_ = 3, dir_ = 1, turn_ = 0, ax_ = 0, ay_ = 0;
  uint32_t stepMs_ = 130, acc_ = 0;
};

// ------------------------------------------- Pong ---------------------------------------------

class Pong : public GameBase {
 public:
  Pong()
      : GameBase(2, "Pong",
                 "Original game: Allan Alcorn at Atari (1972), from a concept by Nolan Bushnell.") {}

 protected:
  void resetGame() override {
    py_ = 76;
    ay_ = 76;
    pl_ = ai_ = 0;
    serve(1);
  }
  void serve(int dir) {
    bx_ = 160;
    by_ = 96;
    vx_ = 2.3f * (float)dir;
    vy_ = ((int)rnd(5) - 2) * 0.5f;
  }
  void update(uint32_t) override {
    bx_ += vx_;
    by_ += vy_;
    if (by_ < 28 || by_ > 164) {
      vy_ = -vy_;
      by_ = clampf(by_, 28, 164);
    }
    // AI follows the ball, a little slower than a perfect player
    const float sp = 1.6f + 0.15f * (float)pl_;
    if (ay_ + 15 < by_ - 2) ay_ += sp;
    else if (ay_ + 15 > by_ + 2) ay_ -= sp;
    ay_ = clampf(ay_, 26, 136);
    // player paddle (left) and AI paddle (right)
    if (vx_ < 0 && bx_ <= 20 && bx_ >= 12 && by_ >= py_ - 3 && by_ <= py_ + 33) bounce(py_);
    if (vx_ > 0 && bx_ >= 300 && bx_ <= 308 && by_ >= ay_ - 3 && by_ <= ay_ + 33) bounce(ay_);
    if (bx_ < 4) {
      ai_++;
      Sound::beep(200, 60);
      if (ai_ >= 7) { score_ = pl_ * 10; return finish("You lose"); }
      serve(1);
    } else if (bx_ > 316) {
      pl_++;
      score_ = pl_ * 10;
      Sound::beep(1200, 60);
      if (pl_ >= 7) { score_ += 20; return finish("You win!"); }
      serve(-1);
    }
  }
  void bounce(float padY) {
    vx_ = -vx_ * 1.06f;
    vx_ = clampf(vx_, -5.0f, 5.0f);
    vy_ = clampf((by_ - (padY + 15)) * 0.16f, -3.0f, 3.0f);
    Sound::beep(700, 15);
  }
  void onKey(Key k) override {
    if (k == Key::Next) py_ = clampf(py_ + 12, 26, 136);
    else if (k == Key::Prev) py_ = clampf(py_ - 12, 26, 136);
  }
  void draw(TFT_eSPI& g) override {
    const Theme::Palette& p = Theme::pal();
    g.drawRect(6, 25, 308, 144, p.line);
    for (int y = 28; y < 166; y += 10) g.drawFastVLine(160, y, 5, p.line);
    g.fillRect(14, (int)py_, 6, 30, p.accent);
    g.fillRect(300, (int)ay_, 6, 30, p.accent2);
    g.fillCircle((int)bx_, (int)by_, 3, p.text);
    char b[16];
    snprintf(b, sizeof(b), "%d", pl_);
    Gfx::text(g, Font::MediumBold, b, 130, 44, p.textDim, MC_DATUM);
    snprintf(b, sizeof(b), "%d", ai_);
    Gfx::text(g, Font::MediumBold, b, 190, 44, p.textDim, MC_DATUM);
  }

 private:
  float py_ = 76, ay_ = 76, bx_ = 160, by_ = 96, vx_ = 2.3f, vy_ = 0;
  int pl_ = 0, ai_ = 0;
};

// ------------------------------------------ Blocks --------------------------------------------

const uint16_t kShapes[7][4] = {
    {0x0F00, 0x2222, 0x00F0, 0x4444},  // I
    {0x6600, 0x6600, 0x6600, 0x6600},  // O
    {0x4E00, 0x4640, 0x0E40, 0x4C40},  // T
    {0x6C00, 0x4620, 0x06C0, 0x8C40},  // S
    {0xC600, 0x2640, 0x0C60, 0x4C80},  // Z
    {0x8E00, 0x6440, 0x0E20, 0x44C0},  // J
    {0x2E00, 0x4460, 0x0E80, 0xC440},  // L
};

class Blocks : public GameBase {
 public:
  Blocks()
      : GameBase(3, "Blocks",
                 "Original game: Tetris by Alexey Pajitnov (1984). Double-press = drop.") {}

 protected:
  static constexpr int kW = 10, kH = 17, kCell = 8, kX0 = 96, kY0 = 28;

  void resetGame() override {
    memset(board_, 0, sizeof(board_));
    lines_ = 0;
    level_ = 1;
    next_ = (int)rnd(7);
    spawn();
    fall_ = 0;
  }
  bool fits(int pc, int rot, int px, int py) const {
    const uint16_t m = kShapes[pc][rot & 3];
    for (int r = 0; r < 4; r++) {
      for (int c = 0; c < 4; c++) {
        if (!(m & (0x8000 >> (r * 4 + c)))) continue;
        const int x = px + c, y = py + r;
        if (x < 0 || x >= kW || y >= kH) return false;
        if (y >= 0 && board_[y][x]) return false;
      }
    }
    return true;
  }
  void spawn() {
    pc_ = next_;
    next_ = (int)rnd(7);
    rot_ = 0;
    px_ = 3;
    py_ = -1;
    if (!fits(pc_, rot_, px_, py_)) finish("Stack overflow");
  }
  void lock() {
    const uint16_t m = kShapes[pc_][rot_ & 3];
    for (int r = 0; r < 4; r++) {
      for (int c = 0; c < 4; c++) {
        if (!(m & (0x8000 >> (r * 4 + c)))) continue;
        const int x = px_ + c, y = py_ + r;
        if (y >= 0 && y < kH && x >= 0 && x < kW) board_[y][x] = (uint8_t)(pc_ + 1);
      }
    }
    int cleared = 0;
    for (int y = kH - 1; y >= 0; y--) {
      bool full = true;
      for (int x = 0; x < kW && full; x++) full = board_[y][x] != 0;
      if (!full) continue;
      cleared++;
      for (int yy = y; yy > 0; yy--) memcpy(board_[yy], board_[yy - 1], kW);
      memset(board_[0], 0, kW);
      y++;  // re-check the same row index
    }
    if (cleared) {
      static const int pts[5] = {0, 100, 300, 500, 800};
      score_ += pts[cleared] * level_;
      lines_ += cleared;
      level_ = lines_ / 10 + 1;
      Sound::beep(1000 + cleared * 150, 60);
    }
    spawn();
  }
  void update(uint32_t dt) override {
    fall_ += dt;
    const uint32_t ms = (uint32_t)maxi(70, 520 - (level_ - 1) * 45);
    if (fall_ < ms) return;
    fall_ -= ms;
    if (fits(pc_, rot_, px_, py_ + 1)) py_++;
    else lock();
  }
  void onKey(Key k) override {
    if (k == Key::Next && fits(pc_, rot_, px_ + 1, py_)) px_++;
    else if (k == Key::Prev && fits(pc_, rot_, px_ - 1, py_)) px_--;
    else if (k == Key::Select) {
      if (inputDouble_) {
        while (fits(pc_, rot_, px_, py_ + 1)) py_++;
        lock();
        return;
      }
      const int nr = (rot_ + 1) & 3;
      static const int kicks[3] = {0, 1, -1};
      for (int i = 0; i < 3; i++) {
        if (fits(pc_, nr, px_ + kicks[i], py_)) {
          rot_ = nr;
          px_ += kicks[i];
          break;
        }
      }
    }
  }
  void draw(TFT_eSPI& g) override {
    const Theme::Palette& p = Theme::pal();
    const uint16_t cols[8] = {p.panel, p.accent, p.accent2, p.ok, p.warn, p.err,
                              Theme::lerp565(p.accent, p.text, 130), Theme::lerp565(p.accent2, p.text, 130)};
    g.drawRect(kX0 - 1, kY0 - 1, kW * kCell + 2, kH * kCell + 2, p.line);
    for (int y = 0; y < kH; y++) {
      for (int x = 0; x < kW; x++) {
        if (board_[y][x]) g.fillRect(kX0 + x * kCell, kY0 + y * kCell, kCell - 1, kCell - 1, cols[board_[y][x]]);
      }
    }
    const uint16_t m = kShapes[pc_][rot_ & 3];
    for (int r = 0; r < 4; r++) {
      for (int c = 0; c < 4; c++) {
        if (!(m & (0x8000 >> (r * 4 + c)))) continue;
        const int y = py_ + r;
        if (y >= 0) g.fillRect(kX0 + (px_ + c) * kCell, kY0 + y * kCell, kCell - 1, kCell - 1, cols[pc_ + 1]);
      }
    }
    // side panel
    Gfx::text(g, Font::Small, "Next", 220, 38, p.textDim, ML_DATUM);
    const uint16_t nm = kShapes[next_][0];
    for (int r = 0; r < 4; r++) {
      for (int c = 0; c < 4; c++) {
        if (nm & (0x8000 >> (r * 4 + c))) g.fillRect(220 + c * kCell, 50 + r * kCell, kCell - 1, kCell - 1, cols[next_ + 1]);
      }
    }
    char b[24];
    snprintf(b, sizeof(b), "Score %d", score_);
    Gfx::text(g, Font::SmallBold, b, 220, 100, p.text, ML_DATUM);
    snprintf(b, sizeof(b), "Lines %d", lines_);
    Gfx::text(g, Font::Small, b, 220, 120, p.textDim, ML_DATUM);
    snprintf(b, sizeof(b), "Level %d", level_);
    Gfx::text(g, Font::Small, b, 220, 138, p.textDim, ML_DATUM);
  }

 private:
  uint8_t board_[kH][kW];
  int pc_ = 0, next_ = 0, rot_ = 0, px_ = 3, py_ = -1, lines_ = 0, level_ = 1;
  uint32_t fall_ = 0;
};

// ----------------------------------------- Breakout -------------------------------------------

class Breakout : public GameBase {
 public:
  Breakout()
      : GameBase(4, "Breakout",
                 "Original game: Atari (1976), designed by Nolan Bushnell and Steve Bristow; built by Steve Wozniak.") {}

 protected:
  static constexpr int kCols = 10, kRows = 5;

  void resetGame() override {
    lives_ = 3;
    level_ = 1;
    fillBricks();
    resetBall();
    px_ = 138;
  }
  void fillBricks() {
    for (int r = 0; r < kRows; r++)
      for (int c = 0; c < kCols; c++) alive_[r][c] = true;
    left_ = kRows * kCols;
  }
  void resetBall() {
    stuck_ = true;
    bx_ = px_ + 22;
    by_ = 155;
    vx_ = 1.8f;
    vy_ = -2.6f - 0.25f * (float)(level_ - 1);
  }
  void update(uint32_t) override {
    if (stuck_) {
      bx_ = px_ + 22;
      by_ = 155;
      return;
    }
    bx_ += vx_;
    by_ += vy_;
    if (bx_ < 11) { bx_ = 11; vx_ = -vx_; }
    if (bx_ > 309) { bx_ = 309; vx_ = -vx_; }
    if (by_ < 28) { by_ = 28; vy_ = -vy_; }
    if (vy_ > 0 && by_ >= 156 && by_ <= 162 && bx_ >= px_ - 2 && bx_ <= px_ + 46) {  // paddle
      vy_ = -vy_;
      vx_ = clampf((bx_ - (px_ + 22)) * 0.14f, -3.2f, 3.2f);
      Sound::beep(600, 12);
    }
    if (by_ > 170) {
      lives_--;
      Sound::beep(220, 120);
      if (lives_ <= 0) return finish("Out of balls");
      resetBall();
      return;
    }
    // bricks: 29 x 9 cells starting at (11, 34)
    const int c = (int)((bx_ - 11) / 29.0f), r = (int)((by_ - 34) / 10.0f);
    if (c >= 0 && c < kCols && r >= 0 && r < kRows && alive_[r][c]) {
      alive_[r][c] = false;
      left_--;
      score_ += 10 * (kRows - r);
      Sound::beep(900 + r * 80, 15);
      vy_ = -vy_;
      if (left_ == 0) {
        level_++;
        fillBricks();
        resetBall();
      }
    }
  }
  void onKey(Key k) override {
    if (k == Key::Next) px_ = clampf(px_ + 14, 8, 268);
    else if (k == Key::Prev) px_ = clampf(px_ - 14, 8, 268);
    else if (k == Key::Select) stuck_ = false;
  }
  void draw(TFT_eSPI& g) override {
    const Theme::Palette& p = Theme::pal();
    g.drawRect(6, 25, 308, 144, p.line);
    const uint16_t rowCol[kRows] = {p.err, p.warn, p.ok, p.accent2, p.accent};
    for (int r = 0; r < kRows; r++)
      for (int c = 0; c < kCols; c++)
        if (alive_[r][c]) g.fillRect(11 + c * 29, 34 + r * 10, 28, 9, rowCol[r]);
    g.fillRect((int)px_, 160, 44, 5, p.text);
    g.fillCircle((int)bx_, (int)by_, 3, p.text);
    char b[24];
    snprintf(b, sizeof(b), "Lives %d", lives_);
    Gfx::text(g, Font::Small, b, 12, 31, p.textDim, ML_DATUM);
    drawScore(g);
  }

 private:
  bool alive_[kRows][kCols];
  int left_ = 0, lives_ = 3, level_ = 1;
  float px_ = 138, bx_ = 160, by_ = 155, vx_ = 1.8f, vy_ = -2.6f;
  bool stuck_ = true;
};

// ------------------------------------------- Flap ---------------------------------------------

class Flap : public GameBase {
 public:
  Flap()
      : GameBase(5, "Flap",
                 "Original game: Flappy Bird by Dong Nguyen (2013). Press or turn to flap.") {}

 protected:
  void resetGame() override {
    y_ = 90;
    vy_ = 0;
    for (int i = 0; i < 3; i++) newPipe(i, 330 + i * 130);
  }
  void newPipe(int i, float x) {
    px_[i] = x;
    gap_[i] = (float)(54 + rnd(70));
    scored_[i] = false;
  }
  void update(uint32_t) override {
    vy_ += 0.28f;
    y_ += vy_;
    if (y_ > 160 || y_ < 27) return finish("Splat!");
    for (int i = 0; i < 3; i++) {
      px_[i] -= 2.0f;
      if (px_[i] < -30) {
        float farX = 0;
        for (int j = 0; j < 3; j++) farX = px_[j] > farX ? px_[j] : farX;
        newPipe(i, farX + 130);
      }
      const bool overlapX = px_[i] < 79 && px_[i] + 26 > 61;
      if (overlapX && (y_ - 5 < gap_[i] || y_ + 5 > gap_[i] + 50)) return finish("Crashed!");
      if (!scored_[i] && px_[i] + 26 < 70) {
        scored_[i] = true;
        score_++;
        Sound::beep(1100, 25);
      }
    }
  }
  void onKey(Key) override {
    vy_ = -3.3f;
    Sound::beep(500, 10);
  }
  void draw(TFT_eSPI& g) override {
    const Theme::Palette& p = Theme::pal();
    g.drawFastHLine(0, 166, 320, p.line);
    for (int i = 0; i < 3; i++) {
      const int x = (int)px_[i];
      const int gy = (int)gap_[i];
      g.fillRect(x, 25, 26, gy - 25, p.ok);
      g.fillRect(x, gy + 50, 26, 166 - gy - 50, p.ok);
      g.fillRect(x - 2, gy - 6, 30, 6, Theme::lerp565(p.ok, p.text, 70));
      g.fillRect(x - 2, gy + 50, 30, 6, Theme::lerp565(p.ok, p.text, 70));
    }
    g.fillCircle(70, (int)y_, 6, p.warn);
    g.fillCircle(72, (int)y_ - 2, 2, p.bg);
    drawScore(g);
  }

 private:
  float y_ = 90, vy_ = 0;
  float px_[3] = {330, 460, 590}, gap_[3] = {70, 70, 70};
  bool scored_[3] = {false, false, false};
};

}  // namespace

std::unique_ptr<Screen> makeSnake(AppContext&) { return std::unique_ptr<Screen>(new Snake()); }
std::unique_ptr<Screen> makePong(AppContext&) { return std::unique_ptr<Screen>(new Pong()); }
std::unique_ptr<Screen> makeBlocks(AppContext&) { return std::unique_ptr<Screen>(new Blocks()); }
std::unique_ptr<Screen> makeBreakout(AppContext&) { return std::unique_ptr<Screen>(new Breakout()); }
std::unique_ptr<Screen> makeFlap(AppContext&) { return std::unique_ptr<Screen>(new Flap()); }
