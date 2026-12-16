#include "PomodoroActivity.h"

#if FREEINK_DEVICE_X3
#include <Arduino.h>
#include <I18n.h>

#include <algorithm>

#include "components/UITheme.h"
#include "fontIds.h"

namespace fui = freeink::ui;

namespace {
using State = PomodoroTimer::State;

// Segments clockwise from the top, then the middle. No extra font or bitmap.
void drawDigit(const GfxRenderer& renderer, int x, int y, int unit, unsigned digit) {
  constexpr uint8_t MASKS[] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
  const uint8_t mask = MASKS[digit];
  const auto bar = [&](int bit, int dx, int dy, int w, int h) {
    if (mask & (1 << bit)) renderer.fillRect(x + dx * unit, y + dy * unit, w * unit, h * unit);
  };
  bar(0, 0, 0, 6, 1);
  bar(1, 5, 0, 1, 6);
  bar(2, 5, 5, 1, 6);
  bar(3, 0, 10, 6, 1);
  bar(4, 0, 5, 1, 6);
  bar(5, 0, 0, 1, 6);
  bar(6, 0, 5, 6, 1);
}
}  // namespace

void PomodoroActivity::onEnter() {
  Activity::onEnter();
  resetUi();
  app.setScreen([](UiScreen& screen, void* user) { static_cast<PomodoroActivity*>(user)->drawCountdown(screen); },
                this);
  requestUpdate();
}

void PomodoroActivity::loop() {
  using Button = MappedInputManager::Button;
  if (mappedInput.wasReleased(Button::Back)) {
    finish();
    return;
  }

  const uint32_t now = millis();
  if (mappedInput.wasReleased(Button::Confirm)) {
    timer.toggle(now);
  } else if (timer.view().state == State::Paused && mappedInput.wasReleased(Button::NavPrevious)) {
    timer.reset();
  } else {
    timer.advance(now);
  }

  const auto view = timer.view();
  if (view == shown) return;
  // Limit panel refreshes without rounding the elapsed time or pause position.
  if (view.state == State::Running && shown.state == State::Running && view.onBreak == shown.onBreak &&
      view.seconds > 10 && (view.seconds + 9) / 10 == (shown.seconds + 9) / 10)
    return;
  {
    RenderLock lock;
    shown = view;
  }
  requestUpdate();
}

void PomodoroActivity::drawCountdown(UiScreen& screen) {
  auto& theme = UITheme::getInstance();
  const auto& m = theme.getMetrics();
  const auto safe = theme.getScreenSafeArea(renderer, true, false);
  const int top = safe.y + m.topPadding + m.headerHeight;
  const int height = safe.y + safe.height - top;
  const int width = safe.width - 2 * m.contentSidePadding;
  const int line = renderer.getLineHeight(UI_12_FONT_ID);
  const int unit = std::min(width / 31, (height - 3 * line) / 11);
  if (unit < 1) return;
  const int cx = safe.x + safe.width / 2;
  const int x = cx - 31 * unit / 2;
  const int y = top + (height - 11 * unit) / 2;
  const bool done = shown.state == State::Done;
  const char* phase = done ? tr(STR_DONE) : (shown.onBreak ? tr(STR_POMO_BREAK) : tr(STR_POMO_FOCUS));
  const auto heading = shown.state == State::Paused ? tr(STR_POMO_PAUSED) : phase;
  const int labelWidth = renderer.getTextWidth(UI_12_FONT_ID, heading, EpdFontFamily::BOLD);
  renderer.drawText(UI_12_FONT_ID, cx - labelWidth / 2, y - line - line / 2, heading, true, EpdFontFamily::BOLD);

  const unsigned minutes = shown.seconds / 60;
  const unsigned seconds = shown.seconds % 60;
  drawDigit(renderer, x, y, unit, minutes / 10);
  drawDigit(renderer, x + 7 * unit, y, unit, minutes % 10);
  renderer.fillRect(x + 15 * unit, y + 3 * unit, unit, unit);
  renderer.fillRect(x + 15 * unit, y + 7 * unit, unit, unit);
  drawDigit(renderer, x + 18 * unit, y, unit, seconds / 10);
  drawDigit(renderer, x + 25 * unit, y, unit, seconds % 10);

  fui::ProgressBarProps progress;
  progress.max = shown.onBreak ? PomodoroTimer::BREAK_SECONDS : PomodoroTimer::FOCUS_SECONDS;
  progress.value = progress.max - static_cast<int>(shown.seconds);
  progress.border = fui::Paint::solid(fui::Color::Black);
  progress.borderWidth = 2;
  fui::progressBar(screen.frame(),
                   fui::Rect{static_cast<int16_t>(x), static_cast<int16_t>(y + 11 * unit + line / 2),
                             static_cast<int16_t>(31 * unit), static_cast<int16_t>(line / 2)},
                   progress);
}

void PomodoroActivity::render(RenderLock&&) {
  renderer.clearScreen();
  GUI.drawHeader(renderer, UITheme::getInstance().getHeaderRect(renderer, true, false), tr(STR_POMODORO));
  renderUi();
  const char* confirm = tr(STR_POMO_START);
  const char* reset = "";
  switch (shown.state) {
    case State::Running:
      confirm = tr(STR_POMO_PAUSE);
      break;
    case State::Paused:
      confirm = tr(STR_RESUME);
      reset = tr(STR_POMO_RESET);
      break;
    case State::Ready:
    case State::Done:
      break;
  }
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), confirm, reset, "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
#endif
