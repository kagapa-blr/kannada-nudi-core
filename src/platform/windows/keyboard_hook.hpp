// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

// Reads the keyboard of the whole desktop and types Kannada with the shared engine.
namespace nudi::windows
{
    // on_change is called after Win+Space has switched the keyboard on or off.
    bool start_keyboard_hook(void (*on_change)());
    void stop_keyboard_hook();

    bool is_keyboard_enabled();
    void set_keyboard_enabled(bool enabled);
} // namespace nudi::windows
