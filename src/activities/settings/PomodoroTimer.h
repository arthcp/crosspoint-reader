#pragma once

#include <cstdint>

class PomodoroTimer {
 public:
  enum class State : uint8_t { Ready, Running, Paused, Done };
  static constexpr uint32_t FOCUS_SECONDS = 25 * 60;
  static constexpr uint32_t BREAK_SECONDS = 5 * 60;

  struct View {
    State state;
    bool onBreak;
    uint32_t seconds;
    bool operator==(const View&) const = default;
  };

  bool running() const { return state == State::Running; }

  void advance(uint32_t now) {
    if (!running()) return;
    // Unsigned subtraction also covers a millis() rollover during a session.
    const uint32_t delta = now - lastTick;
    lastTick = now;
    if (delta >= remaining) {
      remaining = 0;
      state = State::Done;
    } else {
      remaining -= delta;
    }
  }

  void toggle(uint32_t now) {
    if (running()) {
      advance(now);
      if (running()) state = State::Paused;
      return;
    }
    if (state == State::Done) reset();
    lastTick = now;
    state = State::Running;
  }

  void reset() { *this = PomodoroTimer{}; }

  View view() const {
    const bool onBreak = remaining <= BREAK_SECONDS * 1000 && remaining != 0;
    const uint32_t seconds = (remaining + 999) / 1000;
    return {state, onBreak, onBreak || !remaining ? seconds : seconds - BREAK_SECONDS};
  }

 private:
  State state = State::Ready;
  uint32_t remaining = (FOCUS_SECONDS + BREAK_SECONDS) * 1000;
  uint32_t lastTick = 0;
};
