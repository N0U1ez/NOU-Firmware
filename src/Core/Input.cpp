#include "Core/Input.h"

#include <Arduino.h>
#include "driver/gpio.h"

#include "Core/Board.h"

namespace {

constexpr uint32_t kDebounceMs = 20;
constexpr uint32_t kLongPressMs = 600;
constexpr uint32_t kPowerHoldMs = 1500;

portMUX_TYPE gMux = portMUX_INITIALIZER_UNLOCKED;
volatile int32_t gCount = 0;
volatile uint8_t gState = 0;

// Quadrature transition table, index = (previous << 2) | current, state = (A << 1) | B.
// Valid transitions give +/-1, invalid (bounce / skipped) ones give 0. Kept in DRAM (not
// flash) because the ISR may run while the flash cache is disabled, e.g. during an NVS write.
int8_t kQuad[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};  // non-const: lives in DRAM

void IRAM_ATTR onEncoderEdge() {
  const uint8_t a = (uint8_t)gpio_get_level((gpio_num_t)Board::kEncoderA);
  const uint8_t b = (uint8_t)gpio_get_level((gpio_num_t)Board::kEncoderB);
  portENTER_CRITICAL_ISR(&gMux);
  gState = (uint8_t)(((gState << 2) | (a << 1) | b) & 0x0F);
  gCount += kQuad[gState];
  portEXIT_CRITICAL_ISR(&gMux);
}

}  // namespace

void Input::begin() {
  pinMode(Board::kEncoderA, INPUT_PULLUP);
  pinMode(Board::kEncoderB, INPUT_PULLUP);
  pinMode(Board::kEncoderKey, INPUT_PULLUP);
  pinMode(Board::kSideKey, INPUT_PULLUP);

  gState = (uint8_t)((digitalRead(Board::kEncoderA) << 1) | digitalRead(Board::kEncoderB));
  gCount = 0;
  attachInterrupt(digitalPinToInterrupt(Board::kEncoderA), onEncoderEdge, CHANGE);
  attachInterrupt(digitalPinToInterrupt(Board::kEncoderB), onEncoderEdge, CHANGE);

  Button* all[2] = {&enc_, &side_};
  const int pins[2] = {Board::kEncoderKey, Board::kSideKey};
  for (int i = 0; i < 2; i++) {
    all[i]->pin = pins[i];
    all[i]->raw = (digitalRead(pins[i]) == LOW);  // both keys are active LOW
    all[i]->stable = all[i]->raw;
    all[i]->armed = !all[i]->stable;  // a key held at power-up is ignored until released
  }
  lastActivity_ = millis();
}

int32_t Input::takeEncoderSteps() {
  int32_t steps;
  portENTER_CRITICAL(&gMux);
  steps = gCount / Board::kEncoderCountsPerDetent;
  gCount -= steps * Board::kEncoderCountsPerDetent;
  portEXIT_CRITICAL(&gMux);
  return Board::kEncoderReverse ? -steps : steps;
}

void Input::push(Key k) {
  const uint8_t next = (uint8_t)((qHead_ + 1) & 7);
  if (next == qTail_) return;  // queue full: drop the newest event
  queue_[qHead_] = k;
  qHead_ = next;
}

bool Input::updateButton(Button& b, uint32_t nowMs, bool& pressedEdge, bool& releasedEdge) {
  pressedEdge = releasedEdge = false;
  const bool level = (digitalRead(b.pin) == LOW);
  if (level != b.raw) {
    b.raw = level;
    b.rawSince = nowMs;
  }
  if (b.raw != b.stable && (nowMs - b.rawSince) >= kDebounceMs) {
    b.stable = b.raw;
    if (b.stable) {
      pressedEdge = true;
      b.pressedAt = nowMs;
      b.longFired = false;
    } else {
      releasedEdge = true;
    }
  }
  if (!b.stable) b.armed = true;
  return b.stable;
}

Key Input::poll(uint32_t nowMs) {
  bool pressed, released;

  // Encoder push button: short press = Select, long press = Back (fires while held).
  updateButton(enc_, nowMs, pressed, released);
  if (enc_.armed) {
    if (released && !enc_.longFired) push(Key::Select);
    if (enc_.stable && !enc_.longFired && (nowMs - enc_.pressedAt) >= kLongPressMs) {
      enc_.longFired = true;
      push(Key::Back);
    }
  }

  // Side key: short press = Back (on release), hold = Power menu.
  updateButton(side_, nowMs, pressed, released);
  if (side_.armed) {
    if (side_.stable && !side_.longFired && (nowMs - side_.pressedAt) >= kPowerHoldMs) {
      side_.longFired = true;
      push(Key::Power);
    }
    if (released && !side_.longFired) push(Key::Back);
  }

  pendingSteps_ += takeEncoderSteps();

  Key out = Key::None;
  if (qTail_ != qHead_) {
    out = queue_[qTail_];
    qTail_ = (uint8_t)((qTail_ + 1) & 7);
  } else if (pendingSteps_ > 0) {
    pendingSteps_--;
    out = Key::Next;
  } else if (pendingSteps_ < 0) {
    pendingSteps_++;
    out = Key::Prev;
  }
  if (out != Key::None) lastActivity_ = nowMs;
  return out;
}
