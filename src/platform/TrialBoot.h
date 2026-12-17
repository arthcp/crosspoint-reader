#pragma once

#if FREEINK_DEVICE_X3
namespace trial_boot {
enum class State { Normal, Pending, Unavailable };
State state();
bool confirm();
[[noreturn]] void restart();
}  // namespace trial_boot
#endif
