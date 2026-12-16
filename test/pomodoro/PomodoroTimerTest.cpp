#include <gtest/gtest.h>

#include "activities/settings/PomodoroTimer.h"

using State = PomodoroTimer::State;

TEST(PomodoroTimer, RunsBothPhasesWithoutLosingLateTicks) {
  PomodoroTimer timer;
  EXPECT_EQ(timer.view().state, State::Ready);
  timer.toggle(123);
  timer.advance(123 + 1499999);
  EXPECT_FALSE(timer.view().onBreak);
  EXPECT_EQ(timer.view().seconds, 1u);
  timer.advance(123 + 1500000);
  EXPECT_TRUE(timer.view().onBreak);
  EXPECT_EQ(timer.view().seconds, 300u);
  timer.advance(123 + 1800000);
  EXPECT_EQ(timer.view().state, State::Done);
  EXPECT_EQ(timer.view().seconds, 0u);
  timer.toggle(2000000);
  EXPECT_TRUE(timer.running());
  timer.advance(2000000 + 1513250);
  EXPECT_TRUE(timer.view().onBreak);
  EXPECT_EQ(timer.view().seconds, 287u);
}

TEST(PomodoroTimer, PauseFreezesSubsecondTimeAndResetClearsBreak) {
  PomodoroTimer timer;
  timer.toggle(0);
  timer.toggle(1499750);
  timer.advance(2400000);
  EXPECT_EQ(timer.view().state, State::Paused);
  EXPECT_EQ(timer.view().seconds, 1u);
  timer.toggle(2500000);
  timer.advance(2500250);
  EXPECT_TRUE(timer.view().onBreak);
  timer.toggle(2510250);
  EXPECT_EQ(timer.view().seconds, 290u);
  timer.reset();
  EXPECT_EQ(timer.view().state, State::Ready);
  EXPECT_FALSE(timer.view().onBreak);
  EXPECT_EQ(timer.view().seconds, 1500u);
}

TEST(PomodoroTimer, MillisWrapAndLatePauseDoNotRestart) {
  PomodoroTimer timer;
  timer.toggle(UINT32_MAX - 499);
  timer.advance(500);
  EXPECT_EQ(timer.view().seconds, 1499u);
  timer.toggle(1800050);
  EXPECT_EQ(timer.view().state, State::Done);
  EXPECT_FALSE(timer.running());
}
