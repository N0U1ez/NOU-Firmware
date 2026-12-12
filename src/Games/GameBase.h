// Shared frame for all games: intro with credits, fixed time step, pause menu, game-over panel
// and persistent high scores. A game only implements the four virtual functions.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

#include "Core/Screen.h"
#include "Core/Util.h"

class GameBase : public Screen {
 public:
  GameBase(uint8_t id, const char* name, const char* credits);
  const char* title() const override { return name_; }
  bool keepAwake() const override { return state_ == State::Playing; }
  void onEnter(AppContext& ctx) override;
  void onInput(AppContext& ctx, Key key) override;
  bool onTick(AppContext& ctx, uint32_t nowMs) override;
  void onDraw(AppContext& ctx) override;

 protected:
  virtual void resetGame() = 0;               // new game
  virtual void update(uint32_t dtMs) = 0;     // fixed 33 ms steps while playing
  virtual void onKey(Key key) = 0;            // Next / Prev / Select while playing
  virtual void draw(TFT_eSPI& g) = 0;         // play field (content area is already cleared)
  virtual bool lowerIsBetter() const { return false; }   // e.g. reaction time

  void finish(const char* message);           // ends the game, records the high score
  void drawScore(TFT_eSPI& g, const char* label = "Score");

  int score_ = 0;
  uint32_t now_ = 0;                          // play time in ms
  bool inputDouble_ = false;                  // this Select came < 280 ms after the previous one

 private:
  enum class State : uint8_t { Intro, Playing, Paused, Over };
  void startGame();
  uint32_t best() const;
  const char* name_;
  const char* credits_;
  uint8_t id_;
  State state_ = State::Intro;
  AppContext* ctx_ = nullptr;
  uint32_t last_ = 0, acc_ = 0, lastSelect_ = 0;
  int pauseSel_ = 0;
  char over_[28] = "";
  bool newBest_ = false;
};
