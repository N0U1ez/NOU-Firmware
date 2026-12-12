// Thinking games: 2048, Minesweeper, Life, Tic-Tac-Toe, Connect Four, Memory, Reaction, Lights Out.
#include <Arduino.h>
#include <esp_system.h>
#include <stdio.h>
#include <stdlib.h>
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

// ------------------------------------------- 2048 ---------------------------------------------

class Game2048 : public GameBase {
 public:
  Game2048()
      : GameBase(6, "2048",
                 "Original game: 2048 by Gabriele Cirulli (2014), inspired by 1024 and Threes. Turn to pick a "
                 "direction, press to slide.") {}

 protected:
  void resetGame() override {
    memset(b_, 0, sizeof(b_));
    dir_ = 0;
    addTile();
    addTile();
  }
  void addTile() {
    int empty[16], n = 0;
    for (int i = 0; i < 16; i++)
      if (!b_[i / 4][i % 4]) empty[n++] = i;
    if (!n) return;
    const int pick = empty[rnd((uint32_t)n)];
    b_[pick / 4][pick % 4] = rnd(10) == 0 ? 4 : 2;
  }
  int& cell(int dir, int line, int idx) {
    switch (dir) {
      case 3: return b_[line][idx];        // left: read a row from the left
      case 1: return b_[line][3 - idx];    // right
      case 0: return b_[idx][line];        // up: read a column from the top
      default: return b_[3 - idx][line];   // down
    }
  }
  bool move(int dir) {
    bool moved = false;
    for (int line = 0; line < 4; line++) {
      int tmp[4], n = 0;
      for (int i = 0; i < 4; i++) {
        const int v = cell(dir, line, i);
        if (v) tmp[n++] = v;
      }
      int out[4] = {0, 0, 0, 0}, o = 0;
      for (int i = 0; i < n; i++) {
        if (i + 1 < n && tmp[i] == tmp[i + 1]) {
          out[o++] = tmp[i] * 2;
          score_ += tmp[i] * 2;
          i++;
        } else {
          out[o++] = tmp[i];
        }
      }
      for (int i = 0; i < 4; i++) {
        int& c = cell(dir, line, i);
        if (c != out[i]) moved = true;
        c = out[i];
      }
    }
    return moved;
  }
  bool canMove() {
    for (int r = 0; r < 4; r++)
      for (int c = 0; c < 4; c++) {
        if (!b_[r][c]) return true;
        if (c < 3 && b_[r][c] == b_[r][c + 1]) return true;
        if (r < 3 && b_[r][c] == b_[r + 1][c]) return true;
      }
    return false;
  }
  void update(uint32_t) override {}
  void onKey(Key k) override {
    if (k == Key::Next) dir_ = (dir_ + 1) & 3;
    else if (k == Key::Prev) dir_ = (dir_ + 3) & 3;
    else if (k == Key::Select) {
      if (move(dir_)) {
        addTile();
        Sound::beep(700, 15);
        if (!canMove()) finish("No moves left");
      }
    }
  }
  void draw(TFT_eSPI& g) override {
    const Theme::Palette& p = Theme::pal();
    const int x0 = 24, y0 = 27, t = 32, gap = 4;
    for (int r = 0; r < 4; r++) {
      for (int c = 0; c < 4; c++) {
        const int v = b_[r][c];
        int lvl = 0;
        for (int x = v; x > 1; x >>= 1) lvl++;
        const uint16_t col = v ? Theme::lerp565(p.panelHi, p.accent2, (uint8_t)mini(255, lvl * 24)) : p.panel;
        g.fillRoundRect(x0 + c * (t + gap), y0 + r * (t + gap), t, t, 4, col);
        if (v) {
          char s[12];
          snprintf(s, sizeof(s), "%d", v);
          Gfx::text(g, v >= 1000 ? Font::Small : Font::SmallBold, s, x0 + c * (t + gap) + t / 2,
                    y0 + r * (t + gap) + t / 2, v >= 8 ? p.onAccent : p.text, MC_DATUM);
        }
      }
    }
    // direction selector: four arrows around a centre
    const int cx = 250, cy = 98;
    const int ax[4] = {0, 1, 0, -1}, ay[4] = {-1, 0, 1, 0};
    for (int d = 0; d < 4; d++) {
      const int px = cx + ax[d] * 28, py = cy + ay[d] * 28;
      const uint16_t col = d == dir_ ? p.accent : p.line;
      if (ax[d] == 0) g.fillTriangle(px - 10, py + ay[d] * -6, px + 10, py + ay[d] * -6, px, py + ay[d] * 8, col);
      else g.fillTriangle(px + ax[d] * -6, py - 10, px + ax[d] * -6, py + 10, px + ax[d] * 8, py, col);
    }
    Gfx::text(g, Font::Small, "press = slide", cx, 150, p.textDim, MC_DATUM);
    drawScore(g);
  }

 private:
  int b_[4][4];
  int dir_ = 0;
};

// ---------------------------------------- Minesweeper -----------------------------------------

class Minesweeper : public GameBase {
 public:
  Minesweeper()
      : GameBase(7, "Minesweeper",
                 "Classic puzzle; the Windows version was written by Robert Donner and Curt Johnson (1990). "
                 "Press = reveal, double press = flag.") {}

 protected:
  static constexpr int kCols = 20, kRows = 8, kMines = 22, kCell = 16, kTop = 25, kN = kCols * kRows;

  void resetGame() override {
    memset(mine_, 0, sizeof(mine_));
    memset(shown_, 0, sizeof(shown_));
    memset(flag_, 0, sizeof(flag_));
    memset(adj_, 0, sizeof(adj_));
    cur_ = kN / 2;
    pending_ = false;
    placed_ = false;
    revealed_ = 0;
    flags_ = 0;
  }
  void place(int safe) {
    int n = 0;
    while (n < kMines) {
      const int i = (int)rnd(kN);
      const int dx = abs(i % kCols - safe % kCols), dy = abs(i / kCols - safe / kCols);
      if (mine_[i] || (dx <= 1 && dy <= 1)) continue;
      mine_[i] = 1;
      n++;
    }
    for (int i = 0; i < kN; i++) {
      int c = 0;
      for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
          const int x = i % kCols + dx, y = i / kCols + dy;
          if ((dx || dy) && x >= 0 && x < kCols && y >= 0 && y < kRows) c += mine_[y * kCols + x];
        }
      adj_[i] = (uint8_t)c;
    }
    placed_ = true;
  }
  void reveal(int start) {
    int stack[kN], sp = 0;
    stack[sp++] = start;
    while (sp > 0) {
      const int i = stack[--sp];
      if (shown_[i] || flag_[i]) continue;
      shown_[i] = 1;
      revealed_++;
      if (adj_[i] != 0) continue;
      for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
          const int x = i % kCols + dx, y = i / kCols + dy;
          if ((dx || dy) && x >= 0 && x < kCols && y >= 0 && y < kRows && !shown_[y * kCols + x] && sp < kN - 1) {
            stack[sp++] = y * kCols + x;
          }
        }
    }
  }
  // A single press reveals after a short pause; a second press inside that pause flags instead.
  void update(uint32_t) override {
    if (pending_ && (millis() - pendingAt_) >= 280) {
      pending_ = false;
      doReveal();
    }
  }
  void doReveal() {
    if (flag_[cur_] || shown_[cur_]) return;
    if (!placed_) place(cur_);
    if (mine_[cur_]) {
      for (int i = 0; i < kN; i++)
        if (mine_[i]) shown_[i] = 1;
      score_ = 0;
      return finish("Boom!");
    }
    reveal(cur_);
    Sound::beep(800, 10);
    if (revealed_ == kN - kMines) {
      score_ = maxi(1, 999 - (int)(now_ / 1000));
      finish("Cleared!");
    }
  }
  void onKey(Key k) override {
    if (k == Key::Next) {
      pending_ = false;
      cur_ = (cur_ + 1) % kN;
    } else if (k == Key::Prev) {
      pending_ = false;
      cur_ = (cur_ + kN - 1) % kN;
    } else if (k == Key::Select) {
      if (pending_) {  // second press: flag / unflag
        pending_ = false;
        if (!shown_[cur_]) {
          flag_[cur_] ^= 1;
          flags_ += flag_[cur_] ? 1 : -1;
        }
      } else {
        pending_ = true;
        pendingAt_ = millis();
      }
    }
  }
  void draw(TFT_eSPI& g) override {
    const Theme::Palette& p = Theme::pal();
    static const uint16_t kNum[8] = {0, Theme::rgb(80, 150, 255), Theme::rgb(60, 200, 120), Theme::rgb(255, 90, 90),
                                     Theme::rgb(140, 110, 255), Theme::rgb(255, 150, 60), Theme::rgb(40, 210, 220),
                                     Theme::rgb(220, 220, 220)};
    for (int i = 0; i < kN; i++) {
      const int x = (i % kCols) * kCell, y = kTop + (i / kCols) * kCell;
      if (!shown_[i]) {
        g.fillRect(x + 1, y + 1, kCell - 2, kCell - 2, p.panelHi);
        if (flag_[i]) g.fillTriangle(x + 5, y + 3, x + 5, y + 12, x + 12, y + 7, p.warn);
      } else if (mine_[i]) {
        g.fillRect(x + 1, y + 1, kCell - 2, kCell - 2, p.panel);
        g.fillCircle(x + 8, y + 8, 4, p.err);
      } else {
        g.fillRect(x + 1, y + 1, kCell - 2, kCell - 2, p.panel);
        if (adj_[i]) {
          char s[2] = {(char)('0' + adj_[i]), 0};
          Gfx::text(g, Font::SmallBold, s, x + 8, y + 8, kNum[adj_[i]], MC_DATUM);
        }
      }
    }
    const int cx = (cur_ % kCols) * kCell, cy = kTop + (cur_ / kCols) * kCell;
    g.drawRect(cx, cy, kCell, kCell, p.accent2);
    g.drawRect(cx + 1, cy + 1, kCell - 2, kCell - 2, p.accent2);
    char b[64];
    snprintf(b, sizeof(b), "Mines left %d     Time %lus", kMines - flags_, (unsigned long)(now_ / 1000));
    Gfx::text(g, Font::Small, b, 12, 160, p.textDim, ML_DATUM);
  }

 private:
  uint8_t mine_[kN], shown_[kN], flag_[kN], adj_[kN];
  int cur_ = 0, revealed_ = 0, flags_ = 0;
  bool placed_ = false;
  bool pending_ = false;
  uint32_t pendingAt_ = 0;
};

// ------------------------------------------- Life ---------------------------------------------

class Life : public GameBase {
 public:
  Life()
      : GameBase(8, "Life",
                 "Cellular automaton: Conway's Game of Life by John Horton Conway (1970). Turn = speed, press = "
                 "new random world.") {}

 protected:
  static constexpr int kW = 80, kH = 36;
  void resetGame() override {
    for (int i = 0; i < kW * kH; i++) a_[i] = rnd(4) == 0;
    gen_ = 0;
    acc_ = 0;
    genMs_ = 120;
  }
  void update(uint32_t dt) override {
    acc_ += dt;
    if (acc_ < genMs_) return;
    acc_ -= genMs_;
    for (int y = 0; y < kH; y++) {
      for (int x = 0; x < kW; x++) {
        int n = 0;
        for (int dy = -1; dy <= 1; dy++)
          for (int dx = -1; dx <= 1; dx++)
            if (dx || dy) n += a_[((y + dy + kH) % kH) * kW + (x + dx + kW) % kW];
        const uint8_t me = a_[y * kW + x];
        b_[y * kW + x] = (n == 3 || (me && n == 2)) ? 1 : 0;
      }
    }
    memcpy(a_, b_, sizeof(a_));
    gen_++;
    score_ = (int)gen_;
  }
  void onKey(Key k) override {
    if (k == Key::Next) genMs_ = (uint32_t)maxi(30, (int)genMs_ - 20);
    else if (k == Key::Prev) genMs_ = (uint32_t)mini(800, (int)genMs_ + 40);
    else if (k == Key::Select) {
      for (int i = 0; i < kW * kH; i++) a_[i] = rnd(4) == 0;
      gen_ = 0;
    }
  }
  void draw(TFT_eSPI& g) override {
    const Theme::Palette& p = Theme::pal();
    for (int y = 0; y < kH; y++)
      for (int x = 0; x < kW; x++)
        if (a_[y * kW + x]) g.fillRect(x * 4, 25 + y * 4, 3, 3, p.accent2);
    char b[40];
    snprintf(b, sizeof(b), "gen %lu", (unsigned long)gen_);
    Gfx::text(g, Font::Small, b, 312, 31, p.text, MR_DATUM);
  }

 private:
  uint8_t a_[kW * kH], b_[kW * kH];
  uint32_t gen_ = 0, acc_ = 0, genMs_ = 120;
};

// ---------------------------------------- Tic-Tac-Toe -----------------------------------------

class TicTacToe : public GameBase {
 public:
  TicTacToe()
      : GameBase(9, "Tic-Tac-Toe",
                 "Ancient public-domain game (noughts and crosses). You are X; the computer never loses.") {}

 protected:
  void resetGame() override {
    memset(b_, 0, sizeof(b_));
    cur_ = 4;
    score_ = wins_;
  }
  int winner(const int8_t* b) const {
    static const int L[8][3] = {{0, 1, 2}, {3, 4, 5}, {6, 7, 8}, {0, 3, 6}, {1, 4, 7}, {2, 5, 8}, {0, 4, 8}, {2, 4, 6}};
    for (const auto& l : L)
      if (b[l[0]] && b[l[0]] == b[l[1]] && b[l[1]] == b[l[2]]) return b[l[0]];
    return 0;
  }
  bool full(const int8_t* b) const {
    for (int i = 0; i < 9; i++)
      if (!b[i]) return false;
    return true;
  }
  int minimax(int8_t* b, bool aiTurn) {
    const int w = winner(b);
    if (w == 2) return 1;
    if (w == 1) return -1;
    if (full(b)) return 0;
    int best = aiTurn ? -2 : 2;
    for (int i = 0; i < 9; i++) {
      if (b[i]) continue;
      b[i] = aiTurn ? 2 : 1;
      const int v = minimax(b, !aiTurn);
      b[i] = 0;
      if (aiTurn ? v > best : v < best) best = v;
    }
    return best;
  }
  void aiMove() {
    int bestI = -1, bestV = -2;
    for (int i = 0; i < 9; i++) {
      if (b_[i]) continue;
      b_[i] = 2;
      const int v = minimax(b_, false);
      b_[i] = 0;
      if (v > bestV) {
        bestV = v;
        bestI = i;
      }
    }
    if (bestI >= 0) b_[bestI] = 2;
  }
  void check() {
    const int w = winner(b_);
    if (w == 1) {
      wins_++;
      score_ = wins_;
      finish("You win!");
    } else if (w == 2) {
      finish("Computer wins");
    } else if (full(b_)) {
      finish("Draw");
    }
  }
  void update(uint32_t) override {}
  void onKey(Key k) override {
    if (k == Key::Next) cur_ = (cur_ + 1) % 9;
    else if (k == Key::Prev) cur_ = (cur_ + 8) % 9;
    else if (k == Key::Select && !b_[cur_]) {
      b_[cur_] = 1;
      Sound::beep(900, 20);
      check();
      if (winner(b_) == 0 && !full(b_)) {
        aiMove();
        Sound::beep(600, 20);
        check();
      }
    }
  }
  void draw(TFT_eSPI& g) override {
    const Theme::Palette& p = Theme::pal();
    const int x0 = 100, y0 = 28, s = 44;
    for (int i = 1; i < 3; i++) {
      g.fillRect(x0 + i * s - 1, y0, 2, 3 * s, p.line);
      g.fillRect(x0, y0 + i * s - 1, 3 * s, 2, p.line);
    }
    for (int i = 0; i < 9; i++) {
      const int cx = x0 + (i % 3) * s + s / 2, cy = y0 + (i / 3) * s + s / 2;
      if (i == cur_) g.drawRect(cx - s / 2 + 3, cy - s / 2 + 3, s - 6, s - 6, p.accent);
      if (b_[i] == 1) {
        Gfx::thickLine(g, cx - 12, cy - 12, cx + 12, cy + 12, 4, p.accent);
        Gfx::thickLine(g, cx - 12, cy + 12, cx + 12, cy - 12, 4, p.accent);
      } else if (b_[i] == 2) {
        g.fillCircle(cx, cy, 13, p.accent2);
        g.fillCircle(cx, cy, 8, p.bg);
      }
    }
    char b[24];
    snprintf(b, sizeof(b), "Wins %d", wins_);
    Gfx::text(g, Font::Small, b, 12, 31, p.textDim, ML_DATUM);
  }

 private:
  int8_t b_[9];
  int cur_ = 4;
  static int wins_;
};
int TicTacToe::wins_ = 0;

// ---------------------------------------- Connect Four ----------------------------------------

class ConnectFour : public GameBase {
 public:
  ConnectFour()
      : GameBase(10, "Connect Four",
                 "Original game: Connect Four by Howard Wexler and Ned Strongin (Milton Bradley, 1974). You are "
                 "the cyan discs.") {}

 protected:
  static constexpr int kC = 7, kR = 6;
  void resetGame() override {
    memset(b_, 0, sizeof(b_));
    col_ = 3;
    score_ = wins_;
  }
  int dropRow(const int8_t b[kR][kC], int c) const {
    for (int r = kR - 1; r >= 0; r--)
      if (!b[r][c]) return r;
    return -1;
  }
  bool four(const int8_t b[kR][kC], int who) const {
    static const int d[4][2] = {{0, 1}, {1, 0}, {1, 1}, {1, -1}};
    for (int r = 0; r < kR; r++)
      for (int c = 0; c < kC; c++) {
        if (b[r][c] != who) continue;
        for (const auto& v : d) {
          int k = 1;
          while (k < 4) {
            const int rr = r + v[0] * k, cc = c + v[1] * k;
            if (rr < 0 || rr >= kR || cc < 0 || cc >= kC || b[rr][cc] != who) break;
            k++;
          }
          if (k == 4) return true;
        }
      }
    return false;
  }
  bool boardFull(const int8_t b[kR][kC]) const {
    for (int c = 0; c < kC; c++)
      if (!b[0][c]) return false;
    return true;
  }
  int heuristic(const int8_t b[kR][kC]) const {  // from the AI (2) point of view
    int s = 0;
    for (int r = 0; r < kR; r++) s += (b[r][3] == 2) * 3 - (b[r][3] == 1) * 3;
    static const int d[4][2] = {{0, 1}, {1, 0}, {1, 1}, {1, -1}};
    for (int r = 0; r < kR; r++)
      for (int c = 0; c < kC; c++)
        for (const auto& v : d) {
          int mine = 0, theirs = 0;
          bool ok = true;
          for (int k = 0; k < 4; k++) {
            const int rr = r + v[0] * k, cc = c + v[1] * k;
            if (rr < 0 || rr >= kR || cc < 0 || cc >= kC) { ok = false; break; }
            mine += b[rr][cc] == 2;
            theirs += b[rr][cc] == 1;
          }
          if (!ok || (mine && theirs)) continue;
          if (mine == 3) s += 12; else if (mine == 2) s += 3;
          if (theirs == 3) s -= 14; else if (theirs == 2) s -= 3;
        }
    return s;
  }
  int search(int8_t b[kR][kC], int depth, int alpha, int beta, bool aiTurn) {
    if (four(b, 2)) return 100000 + depth;
    if (four(b, 1)) return -100000 - depth;
    if (depth == 0 || boardFull(b)) return heuristic(b);
    static const int order[kC] = {3, 2, 4, 1, 5, 0, 6};
    int best = aiTurn ? -1000000 : 1000000;
    for (int oi = 0; oi < kC; oi++) {
      const int c = order[oi];
      const int r = dropRow(b, c);
      if (r < 0) continue;
      b[r][c] = aiTurn ? 2 : 1;
      const int v = search(b, depth - 1, alpha, beta, !aiTurn);
      b[r][c] = 0;
      if (aiTurn) {
        if (v > best) best = v;
        if (best > alpha) alpha = best;
      } else {
        if (v < best) best = v;
        if (best < beta) beta = best;
      }
      if (alpha >= beta) break;
    }
    return best;
  }
  void aiMove() {
    int bestC = -1, bestV = -2000000;
    static const int order[kC] = {3, 2, 4, 1, 5, 0, 6};
    for (int oi = 0; oi < kC; oi++) {
      const int c = order[oi];
      const int r = dropRow(b_, c);
      if (r < 0) continue;
      b_[r][c] = 2;
      const int v = search(b_, 4, -1000000, 1000000, false);
      b_[r][c] = 0;
      if (v > bestV) {
        bestV = v;
        bestC = c;
      }
    }
    if (bestC >= 0) b_[dropRow(b_, bestC)][bestC] = 2;
  }
  void update(uint32_t) override {}
  void onKey(Key k) override {
    if (k == Key::Next) col_ = (col_ + 1) % kC;
    else if (k == Key::Prev) col_ = (col_ + kC - 1) % kC;
    else if (k == Key::Select) {
      const int r = dropRow(b_, col_);
      if (r < 0) return;
      b_[r][col_] = 1;
      Sound::beep(900, 20);
      if (four(b_, 1)) { wins_++; score_ = wins_; return finish("You win!"); }
      if (boardFull(b_)) return finish("Draw");
      aiMove();
      Sound::beep(600, 20);
      if (four(b_, 2)) return finish("Computer wins");
      if (boardFull(b_)) finish("Draw");
    }
  }
  void draw(TFT_eSPI& g) override {
    const Theme::Palette& p = Theme::pal();
    const int x0 = 86, y0 = 36, s = 24;
    g.fillRoundRect(x0 - 4, y0 - 4, kC * s + 8, kR * s + 8, 6, p.panel);
    for (int r = 0; r < kR; r++)
      for (int c = 0; c < kC; c++) {
        const int cx = x0 + c * s + s / 2, cy = y0 + r * s + s / 2;
        const uint16_t col = b_[r][c] == 1 ? p.accent2 : (b_[r][c] == 2 ? p.warn : p.bg);
        g.fillCircle(cx, cy, 9, col);
      }
    const int ax = x0 + col_ * s + s / 2;
    g.fillTriangle(ax - 7, 26, ax + 7, 26, ax, 33, p.accent);
    char b[24];
    snprintf(b, sizeof(b), "Wins %d", wins_);
    Gfx::text(g, Font::Small, b, 12, 31, p.textDim, ML_DATUM);
  }

 private:
  int8_t b_[kR][kC];
  int col_ = 3;
  static int wins_;
};
int ConnectFour::wins_ = 0;

// ------------------------------------------ Memory --------------------------------------------

class Memory : public GameBase {
 public:
  Memory()
      : GameBase(11, "Memory",
                 "Original game: Simon by Ralph H. Baer and Howard J. Morrison (Milton Bradley, 1978). Watch, then "
                 "repeat the pattern.") {}

 protected:
  void resetGame() override {
    len_ = 0;
    addStep();
  }
  void addStep() {
    if (len_ < 60) seq_[len_++] = (uint8_t)rnd(4);
    showIdx_ = 0;
    phase_ = 0;
    t_ = 600;
    lit_ = -1;
    inPos_ = 0;
  }
  void update(uint32_t dt) override {
    if (phase_ != 0) {
      if (lit_ >= 0 && t_ > dt) t_ -= dt;
      else if (lit_ >= 0) lit_ = -1;
      return;
    }
    if (t_ > dt) {
      t_ -= dt;
      return;
    }
    if (lit_ >= 0) {  // pad was on: gap before the next one
      lit_ = -1;
      t_ = 160;
      showIdx_++;
    } else if (showIdx_ < len_) {
      lit_ = seq_[showIdx_];
      t_ = (uint32_t)maxi(220, 520 - len_ * 12);
      static const uint16_t f[4] = {440, 554, 659, 880};
      Sound::beep(f[lit_], 120);
    } else {
      phase_ = 1;  // your turn
      lit_ = -1;
      sel_ = 0;
    }
  }
  void onKey(Key k) override {
    if (phase_ != 1) return;
    if (k == Key::Next) sel_ = (sel_ + 1) & 3;
    else if (k == Key::Prev) sel_ = (sel_ + 3) & 3;
    else if (k == Key::Select) {
      lit_ = sel_;
      t_ = 200;
      static const uint16_t f[4] = {440, 554, 659, 880};
      Sound::beep(f[sel_], 100);
      if (seq_[inPos_] != sel_) {
        score_ = len_ - 1;
        return finish("Wrong pad");
      }
      inPos_++;
      if (inPos_ == len_) {
        score_ = len_;
        addStep();
      }
    }
  }
  void draw(TFT_eSPI& g) override {
    const Theme::Palette& p = Theme::pal();
    const uint16_t base[4] = {p.accent, p.accent2, p.ok, p.warn};
    for (int i = 0; i < 4; i++) {
      const int x = 70 + (i % 2) * 94, y = 30 + (i / 2) * 66;
      const bool on = lit_ == i;
      g.fillRoundRect(x, y, 86, 58, 8, on ? base[i] : Theme::lerp565(p.bg, base[i], 70));
      if (phase_ == 1 && sel_ == i) {
        g.drawRoundRect(x - 2, y - 2, 90, 62, 9, p.text);
        g.drawRoundRect(x - 3, y - 3, 92, 64, 10, p.text);
      }
    }
    Gfx::text(g, Font::Small, phase_ == 0 ? "Watch..." : "Your turn", 12, 31, p.textDim, ML_DATUM);
    drawScore(g, "Round");
  }

 private:
  uint8_t seq_[64];
  int len_ = 0, showIdx_ = 0, phase_ = 0, lit_ = -1, sel_ = 0, inPos_ = 0;
  uint32_t t_ = 0;
};

// ------------------------------------------ Reaction ------------------------------------------

class Reaction : public GameBase {
 public:
  Reaction()
      : GameBase(12, "Reaction",
                 "Classic reaction-time test. Press the moment the screen turns green; average of 5 rounds "
                 "(lower is better).") {}

 protected:
  bool lowerIsBetter() const override { return true; }
  void resetGame() override {
    round_ = 0;
    total_ = 0;
    startRound();
  }
  void startRound() {
    phase_ = 0;
    waitMs_ = 1500 + rnd(3000);
    t_ = 0;
    last_ = 0;
  }
  void update(uint32_t dt) override {
    t_ += dt;
    if (phase_ == 0 && t_ >= waitMs_) {
      phase_ = 1;
      goAt_ = millis();
    } else if (phase_ == 2 && t_ >= 1200) {
      startRound();
    }
  }
  void onKey(Key k) override {
    if (k != Key::Select) return;
    if (phase_ == 0) {
      tooSoon_ = true;
      Sound::beep(200, 120);
      startRound();
    } else if (phase_ == 1) {
      last_ = (int)(millis() - goAt_);
      total_ += last_;
      round_++;
      tooSoon_ = false;
      phase_ = 2;
      t_ = 0;
      Sound::beep(1200, 40);
      if (round_ >= 5) {
        score_ = total_ / 5;
        finish("Average time");
      }
    }
  }
  void draw(TFT_eSPI& g) override {
    const Theme::Palette& p = Theme::pal();
    const uint16_t col = phase_ == 1 ? p.ok : (phase_ == 2 ? p.panelHi : p.err);
    g.fillRoundRect(40, 32, 240, 100, 10, col);
    char b[32];
    if (phase_ == 0) Gfx::text(g, Font::MediumBold, tooSoon_ ? "Too soon! Wait..." : "Wait for green...", 160, 82, p.onAccent, MC_DATUM);
    else if (phase_ == 1) Gfx::text(g, Font::Large, "NOW!", 160, 82, p.onAccent, MC_DATUM);
    else {
      snprintf(b, sizeof(b), "%d ms", last_);
      Gfx::text(g, Font::Large, b, 160, 82, p.text, MC_DATUM);
    }
    snprintf(b, sizeof(b), "Round %d / 5", mini(round_ + (phase_ == 2 ? 0 : 1), 5));
    Gfx::text(g, Font::Small, b, 160, 150, p.textDim, MC_DATUM);
  }

 private:
  int round_ = 0, total_ = 0, last_ = 0, phase_ = 0;
  uint32_t waitMs_ = 2000, t_ = 0, goAt_ = 0;
  bool tooSoon_ = false;
};

// ----------------------------------------- Lights Out -----------------------------------------

class LightsOut : public GameBase {
 public:
  LightsOut()
      : GameBase(13, "Lights Out",
                 "Original game: Lights Out by Tiger Electronics (1995). Turn off every light; pressing a cell flips "
                 "it and its neighbours.") {}

 protected:
  void resetGame() override {
    level_ = 1;
    score_ = 0;
    newPuzzle();
  }
  void newPuzzle() {
    memset(b_, 0, sizeof(b_));
    moves_ = 0;
    cur_ = 12;
    const int presses = 2 + level_ * 2;
    for (int i = 0; i < presses; i++) press((int)rnd(25));
    bool any = false;
    for (int i = 0; i < 25; i++) any = any || b_[i];
    if (!any) press(12);
  }
  void press(int i) {
    const int x = i % 5, y = i / 5;
    b_[i] ^= 1;
    if (x > 0) b_[i - 1] ^= 1;
    if (x < 4) b_[i + 1] ^= 1;
    if (y > 0) b_[i - 5] ^= 1;
    if (y < 4) b_[i + 5] ^= 1;
  }
  void update(uint32_t) override {}
  void onKey(Key k) override {
    if (k == Key::Next) cur_ = (cur_ + 1) % 25;
    else if (k == Key::Prev) cur_ = (cur_ + 24) % 25;
    else if (k == Key::Select) {
      press(cur_);
      moves_++;
      Sound::beep(800, 15);
      bool any = false;
      for (int i = 0; i < 25; i++) any = any || b_[i];
      if (!any) {
        score_ += maxi(10, 120 - moves_ * 4);
        Sound::beep(1400, 120);
        if (level_ >= 5) return finish("All puzzles solved!");
        level_++;
        newPuzzle();
      }
    }
  }
  void draw(TFT_eSPI& g) override {
    const Theme::Palette& p = Theme::pal();
    const int x0 = 100, y0 = 28, s = 27;
    for (int i = 0; i < 25; i++) {
      const int x = x0 + (i % 5) * s, y = y0 + (i / 5) * s;
      g.fillRoundRect(x, y, s - 3, s - 3, 4, b_[i] ? p.warn : p.panel);
      if (i == cur_) {
        g.drawRoundRect(x - 1, y - 1, s - 1, s - 1, 5, p.accent2);
        g.drawRoundRect(x - 2, y - 2, s + 1, s + 1, 6, p.accent2);
      }
    }
    char b[32];
    snprintf(b, sizeof(b), "Puzzle %d / 5", level_);
    Gfx::text(g, Font::Small, b, 12, 31, p.textDim, ML_DATUM);
    snprintf(b, sizeof(b), "Moves %d", moves_);
    Gfx::text(g, Font::Small, b, 12, 50, p.textDim, ML_DATUM);
    drawScore(g);
  }

 private:
  uint8_t b_[25];
  int cur_ = 12, moves_ = 0, level_ = 1;
};

}  // namespace

std::unique_ptr<Screen> makeGame2048(AppContext&) { return std::unique_ptr<Screen>(new Game2048()); }
std::unique_ptr<Screen> makeMinesweeper(AppContext&) { return std::unique_ptr<Screen>(new Minesweeper()); }
std::unique_ptr<Screen> makeLife(AppContext&) { return std::unique_ptr<Screen>(new Life()); }
std::unique_ptr<Screen> makeTicTacToe(AppContext&) { return std::unique_ptr<Screen>(new TicTacToe()); }
std::unique_ptr<Screen> makeConnectFour(AppContext&) { return std::unique_ptr<Screen>(new ConnectFour()); }
std::unique_ptr<Screen> makeMemory(AppContext&) { return std::unique_ptr<Screen>(new Memory()); }
std::unique_ptr<Screen> makeReaction(AppContext&) { return std::unique_ptr<Screen>(new Reaction()); }
std::unique_ptr<Screen> makeLightsOut(AppContext&) { return std::unique_ptr<Screen>(new LightsOut()); }
