// SPDX-License-Identifier: AGPL-3.0-only
#include "keyboard_hook.hpp"

#include "nudi_engine.hpp"

#include <windows.h>

#include <array>
#include <string>
#include <vector>

namespace nudi::windows
{
    namespace
    {
        constexpr ULONG_PTR own_input = 0x4E554449; // marks the keys sent by this program
        constexpr WORD unused_key = 0xE8;           // has no meaning in Windows

        HHOOK hook = nullptr;
        void (*change_callback)() = nullptr;
        bool enabled = true;
        HWND last_window = nullptr;
        std::array<bool, 256> swallowed{}; // keys whose release must be hidden too
        Engine engine;

        bool is_down(int key)
        {
            return (GetAsyncKeyState(key) & 0x8000) != 0;
        }

        // ----------------------------------------------------------
        // Sending text
        // ----------------------------------------------------------

        void add_key(std::vector<INPUT> &inputs, WORD key, bool up)
        {
            INPUT input{};
            input.type = INPUT_KEYBOARD;
            input.ki.wVk = key;
            input.ki.wScan = static_cast<WORD>(MapVirtualKeyW(key, MAPVK_VK_TO_VSC));
            input.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
            input.ki.dwExtraInfo = own_input;
            inputs.push_back(input);
        }

        void add_tap(std::vector<INPUT> &inputs, WORD key)
        {
            add_key(inputs, key, false);
            add_key(inputs, key, true);
        }

        void add_text(std::vector<INPUT> &inputs, const std::string &text)
        {
            wchar_t wide[16];
            const int length = MultiByteToWideChar(
                CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide, 16);
            for (int i = 0; i < length; ++i)
            {
                INPUT input{};
                input.type = INPUT_KEYBOARD;
                input.ki.wScan = wide[i];
                input.ki.dwFlags = KEYEVENTF_UNICODE;
                input.ki.dwExtraInfo = own_input;
                inputs.push_back(input);
                input.ki.dwFlags |= KEYEVENTF_KEYUP;
                inputs.push_back(input);
            }
        }

        void send(std::vector<INPUT> &inputs)
        {
            if (!inputs.empty())
                SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
        }

        // Shift and Alt are let go for a moment when they would change the meaning of Backspace
        // or of the text. The unused key keeps Alt from opening the menu of the application.
        void send_edit(const Edit &edit)
        {
            std::vector<WORD> held;
            const bool alt = is_down(VK_MENU);
            if (alt || edit.erase > 0)
            {
                for (const int key : {VK_LSHIFT, VK_RSHIFT, VK_LMENU, VK_RMENU})
                {
                    if (is_down(key))
                        held.push_back(static_cast<WORD>(key));
                }
            }

            std::vector<INPUT> inputs;
            if (alt)
                add_tap(inputs, unused_key);
            for (const WORD key : held)
                add_key(inputs, key, true);
            for (int i = 0; i < edit.erase; ++i)
                add_tap(inputs, VK_BACK);
            add_text(inputs, edit.insert);
            for (const WORD key : held)
                add_key(inputs, key, false);
            if (alt)
                add_tap(inputs, unused_key);
            send(inputs);
        }

        // ----------------------------------------------------------
        // Reading keys
        // ----------------------------------------------------------

        // The plain character of a key, or 0 for a key the engine does not use.
        char key_code(DWORD key)
        {
            if (key >= 'A' && key <= 'Z')
                return static_cast<char>(key - 'A' + 'a');
            if (key >= '0' && key <= '9')
                return static_cast<char>(key);

            switch (key)
            {
            case VK_OEM_3:
                return '`';
            case VK_OEM_7:
                return '\'';
            case VK_OEM_COMMA:
                return ',';
            case VK_OEM_PERIOD:
                return '.';
            case VK_OEM_MINUS:
                return '-';
            case VK_OEM_4:
                return '[';
            case VK_OEM_6:
                return ']';
            default:
                return '\0';
            }
        }

        bool is_modifier_or_lock(DWORD key)
        {
            switch (key)
            {
            case VK_SHIFT:
            case VK_LSHIFT:
            case VK_RSHIFT:
            case VK_CONTROL:
            case VK_LCONTROL:
            case VK_RCONTROL:
            case VK_MENU:
            case VK_LMENU:
            case VK_RMENU:
            case VK_LWIN:
            case VK_RWIN:
            case VK_CAPITAL:
            case VK_NUMLOCK:
            case VK_SCROLL:
                return true;
            default:
                return false;
            }
        }

        // The cursor may be somewhere else after a click or in another window.
        void forget_word_after_move()
        {
            const HWND window = GetForegroundWindow();
            const bool clicked = ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 1) != 0;
            if (clicked || window != last_window)
                engine.reset();
            last_window = window;
        }

        // Returns true when the application must not see the key.
        bool key_pressed(DWORD key)
        {
            const bool control = is_down(VK_CONTROL);
            const bool windows_key = is_down(VK_LWIN) || is_down(VK_RWIN);
            const bool alt = is_down(VK_MENU);

            if (key == VK_SPACE && windows_key && !control && !alt && !is_down(VK_SHIFT))
            {
                if (!swallowed[VK_SPACE]) // not for a key that is held down
                {
                    std::vector<INPUT> inputs;
                    add_tap(inputs, unused_key); // otherwise the Start menu opens
                    send(inputs);
                    set_keyboard_enabled(!enabled);
                    if (change_callback != nullptr)
                        change_callback();
                }
                return true;
            }

            if (!enabled || key == VK_PACKET || is_modifier_or_lock(key))
                return false;

            forget_word_after_move();

            if (control || windows_key)
            {
                engine.reset();
                return false;
            }

            if ((key == VK_SPACE || key == VK_TAB || key == VK_RETURN) && !alt)
            {
                const Edit edit = engine.end_word();
                if (edit.insert.empty())
                    return false;

                // The key is sent again, so that it comes after the text.
                std::vector<INPUT> inputs;
                add_text(inputs, edit.insert);
                add_tap(inputs, static_cast<WORD>(key));
                send(inputs);
                return true;
            }

            Key pressed;
            pressed.code = key_code(key);
            if (pressed.code == '\0')
            {
                engine.reset();
                return false;
            }
            pressed.shift = is_down(VK_SHIFT);
            pressed.alt = alt;
            pressed.caps_lock = (GetKeyState(VK_CAPITAL) & 1) != 0;
            pressed.scroll_lock = (GetKeyState(VK_SCROLL) & 1) != 0;

            const Edit edit = engine.press(pressed);
            if (!edit.handled)
                return false;
            if (edit.erase > 0 || !edit.insert.empty())
                send_edit(edit);
            return true;
        }

        LRESULT CALLBACK hook_procedure(int code, WPARAM message, LPARAM data)
        {
            if (code == HC_ACTION)
            {
                const auto &event = *reinterpret_cast<const KBDLLHOOKSTRUCT *>(data);
                if (event.dwExtraInfo != own_input && event.vkCode < swallowed.size())
                {
                    bool &is_swallowed = swallowed[event.vkCode];
                    if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN)
                    {
                        is_swallowed = key_pressed(event.vkCode);
                        if (is_swallowed)
                            return 1;
                    }
                    else if (is_swallowed)
                    {
                        is_swallowed = false;
                        return 1;
                    }
                }
            }
            return CallNextHookEx(nullptr, code, message, data);
        }
    } // namespace

    bool start_keyboard_hook(void (*on_change)())
    {
        change_callback = on_change;
        hook = SetWindowsHookExW(WH_KEYBOARD_LL, hook_procedure, GetModuleHandleW(nullptr), 0);
        return hook != nullptr;
    }

    void stop_keyboard_hook()
    {
        if (hook != nullptr)
            UnhookWindowsHookEx(hook);
        hook = nullptr;
    }

    bool is_keyboard_enabled()
    {
        return enabled;
    }

    void set_keyboard_enabled(bool value)
    {
        enabled = value;
        engine.reset();
    }
} // namespace nudi::windows
