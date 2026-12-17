#pragma once

#include <BoardConfig.h>

#if FREEINK_DEVICE_X3
#include "PomodoroTimer.h"
#include "activities/Activity.h"
#include "components/UiAppHost.h"

class PomodoroActivity final : public Activity, private UiAppHost {
 public:
  PomodoroActivity(GfxRenderer& renderer, MappedInputManager& input)
      : Activity("Pomodoro", renderer, input), UiAppHost(renderer) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return timer.running(); }

 private:
  void drawCountdown(UiScreen& screen);
  PomodoroTimer timer;
  PomodoroTimer::View shown = timer.view();
};
#endif
