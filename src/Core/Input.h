// Rotary encoder + push button + side key -> logical navigation events.
//
//   turn clockwise ........ Key::Next        turn counter-clockwise .. Key::Prev
//   short press (encoder) . Key::Select      hold encoder >= 600 ms ... Key::Back
//   side key short press .. Key::Back       side key hold 1.5 s ...... Key::Power (power menu)
#pragma once
#include <stdint.h>

enum class Key : uint8_t { None = 0, Prev, Next, Select, Back, Power };

class Input {
 public:
  void begin();
  // Call every loop iteration; returns at most one event per call (Key::None if idle).
  Key poll(uint32_t nowMs);
  uint32_t lastActivityMs() const { return lastActivity_; }

 private:
  struct Button {
    int pin = -1;
    bool raw = false;        // last sampled level (true = pressed)
    bool stable = false;     // debounced level
    bool armed = false;      // becomes true once the key was seen released (ignores a stuck key)
    bool longFired = false;
    uint32_t rawSince = 0;
    uint32_t pressedAt = 0;
  };

  void push(Key k);
  bool updateButton(Button& b, uint32_t nowMs, bool& pressedEdge, bool& releasedEdge);
  int32_t takeEncoderSteps();

  Button enc_;
  Button side_;
  Key queue_[8] = {};
  uint8_t qHead_ = 0, qTail_ = 0;
  int32_t pendingSteps_ = 0;
  uint32_t lastActivity_ = 0;
};
