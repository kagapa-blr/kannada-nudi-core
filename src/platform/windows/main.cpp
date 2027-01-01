// SPDX-License-Identifier: AGPL-3.0-only
// The Nudi keyboard for Windows: an icon in the notification area and a small window
// that shows the key chart. "--show" opens the window at the start.

#include "keyboard_hook.hpp"
#include "nudi_engine.hpp"
#include "resource.h"

#include <windows.h>
#include <windowsx.h>

#include <shellapi.h>

#include <algorithm>
#include <cwchar>
#include <string>
#include <vector>

namespace
{
    constexpr const wchar_t *window_class = L"NudiKeyboardWindow";
    constexpr const wchar_t *settings_key = L"Software\\Nudi Keyboard";

    constexpr UINT message_tray = WM_APP + 1;
    constexpr UINT message_show = WM_APP + 2;
    constexpr UINT message_changed = WM_APP + 3;

    constexpr UINT_PTR caps_timer = 1;

    enum Command
    {
        command_toggle = 100,
        command_show,
        command_language,
        command_exit,
    };

    // Sizes for 96 dpi
    constexpr int window_width = 664;
    constexpr int window_height = 336;
    constexpr int margin = 16;
    constexpr int key_size = 46;
    constexpr int key_gap = 2;
    constexpr int chart_top = 76;

    constexpr COLORREF color_background = RGB(248, 250, 252);
    constexpr COLORREF color_key = RGB(255, 255, 255);
    constexpr COLORREF color_border = RGB(203, 213, 225);
    constexpr COLORREF color_text = RGB(15, 23, 42);
    constexpr COLORREF color_muted = RGB(71, 85, 105);
    constexpr COLORREF color_shift = RGB(185, 28, 28);
    constexpr COLORREF color_accent = RGB(29, 78, 216);

    HWND main_window = nullptr;
    HWND toggle_button = nullptr;
    HWND language_button = nullptr;
    HICON icon_on = nullptr;
    HICON icon_off = nullptr;
    UINT taskbar_created = 0;
    bool is_kannada = true;
    bool caps_shown = false;

    const wchar_t *text(const wchar_t *kannada, const wchar_t *english)
    {
        return is_kannada ? kannada : english;
    }

    int scaled(int value)
    {
        return MulDiv(value, static_cast<int>(GetDpiForWindow(main_window)), 96);
    }

    std::wstring widen(const std::string &value)
    {
        const int size = static_cast<int>(value.size());
        std::wstring result(MultiByteToWideChar(CP_UTF8, 0, value.data(), size, nullptr, 0), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, value.data(), size, result.data(), static_cast<int>(result.size()));
        return result;
    }

    // ------------------------------------------------------------------
    // Settings
    // ------------------------------------------------------------------

    void load_language()
    {
        DWORD english = 0;
        DWORD size = sizeof(english);
        RegGetValueW(HKEY_CURRENT_USER, settings_key, L"English", RRF_RT_REG_DWORD, nullptr, &english, &size);
        is_kannada = english == 0;
    }

    void save_language()
    {
        const DWORD english = is_kannada ? 0 : 1;
        RegSetKeyValueW(HKEY_CURRENT_USER, settings_key, L"English", REG_DWORD, &english, sizeof(english));
    }

    // ------------------------------------------------------------------
    // Icon in the notification area
    // ------------------------------------------------------------------

    // A grey copy of the icon shows that the keyboard is off.
    HICON grey_copy(HICON icon)
    {
        ICONINFO info{};
        if (!GetIconInfo(icon, &info))
            return nullptr;

        BITMAP bitmap{};
        GetObjectW(info.hbmColor, sizeof(bitmap), &bitmap);
        BITMAPINFO format{};
        format.bmiHeader.biSize = sizeof(format.bmiHeader);
        format.bmiHeader.biWidth = bitmap.bmWidth;
        format.bmiHeader.biHeight = -bitmap.bmHeight;
        format.bmiHeader.biPlanes = 1;
        format.bmiHeader.biBitCount = 32;

        const HDC screen = GetDC(nullptr);
        std::vector<RGBQUAD> pixels(static_cast<size_t>(bitmap.bmWidth) * bitmap.bmHeight);
        GetDIBits(screen, info.hbmColor, 0, bitmap.bmHeight, pixels.data(), &format, DIB_RGB_COLORS);
        for (RGBQUAD &pixel : pixels)
        {
            const int grey = (pixel.rgbRed * 30 + pixel.rgbGreen * 59 + pixel.rgbBlue * 11) / 100;
            pixel.rgbRed = pixel.rgbGreen = pixel.rgbBlue = static_cast<BYTE>(grey);
        }
        SetDIBits(screen, info.hbmColor, 0, bitmap.bmHeight, pixels.data(), &format, DIB_RGB_COLORS);
        ReleaseDC(nullptr, screen);

        const HICON result = CreateIconIndirect(&info);
        DeleteObject(info.hbmColor);
        DeleteObject(info.hbmMask);
        return result;
    }

    void update_tray(DWORD action)
    {
        const bool enabled = nudi::windows::is_keyboard_enabled();
        NOTIFYICONDATAW data{};
        data.cbSize = sizeof(data);
        data.hWnd = main_window;
        data.uID = 1;
        data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        data.uCallbackMessage = message_tray;
        data.hIcon = enabled || icon_off == nullptr ? icon_on : icon_off;
        wcscpy_s(data.szTip, enabled ? text(L"ನುಡಿ ಕೀಬೋರ್ಡ್: ಕನ್ನಡ (Win+Space)", L"Nudi keyboard: Kannada (Win+Space)")
                                     : text(L"ನುಡಿ ಕೀಬೋರ್ಡ್: ಇಂಗ್ಲಿಷ್ (Win+Space)", L"Nudi keyboard: English (Win+Space)"));
        Shell_NotifyIconW(action, &data);
    }

    void show_menu()
    {
        const HMENU menu = CreatePopupMenu();
        AppendMenuW(menu, nudi::windows::is_keyboard_enabled() ? MF_CHECKED : MF_UNCHECKED, command_toggle,
                    text(L"ಕನ್ನಡದಲ್ಲಿ ಟೈಪ್ ಮಾಡಿ\tWin+Space", L"Type in Kannada\tWin+Space"));
        AppendMenuW(menu, MF_STRING, command_show, text(L"ಕೀಲಿಗಳ ಪಟ್ಟಿ", L"Key chart"));
        AppendMenuW(menu, MF_STRING, command_language, text(L"English", L"ಕನ್ನಡ"));
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, command_exit, text(L"ನಿರ್ಗಮಿಸಿ", L"Exit"));

        POINT position;
        GetCursorPos(&position);
        SetForegroundWindow(main_window); // otherwise the menu stays open after a click elsewhere
        TrackPopupMenu(menu, TPM_RIGHTBUTTON, position.x, position.y, 0, main_window, nullptr);
        DestroyMenu(menu);
    }

    // ------------------------------------------------------------------
    // Window
    // ------------------------------------------------------------------

    HFONT make_font(int size, int weight)
    {
        return CreateFontW(-scaled(size), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                           L"Nirmala UI");
    }

    void layout_window()
    {
        static HFONT font = nullptr;
        const HFONT old_font = font;
        font = make_font(14, FW_SEMIBOLD);
        SendMessageW(toggle_button, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        SendMessageW(language_button, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        if (old_font != nullptr)
            DeleteObject(old_font);

        const int height = scaled(34);
        const int top = scaled(margin);
        const int language_left = scaled(window_width - margin - 88);
        MoveWindow(language_button, language_left, top, scaled(88), height, TRUE);
        MoveWindow(toggle_button, language_left - scaled(8 + 176), top, scaled(176), height, TRUE);
    }

    void update_window()
    {
        const bool enabled = nudi::windows::is_keyboard_enabled();
        SetWindowTextW(main_window, text(L"ನುಡಿ ಕೀಬೋರ್ಡ್", L"Nudi Keyboard"));
        SetWindowTextW(toggle_button, enabled ? text(L"ಇಂಗ್ಲಿಷ್‌ಗೆ ಬದಲಿಸಿ", L"Switch to English")
                                              : text(L"ಕನ್ನಡಕ್ಕೆ ಬದಲಿಸಿ", L"Switch to Kannada"));
        SetWindowTextW(language_button, text(L"English", L"ಕನ್ನಡ"));
        InvalidateRect(main_window, nullptr, FALSE);
        update_tray(NIM_MODIFY);
    }

    // What a key types, asked from the engine itself. Marks get a dotted circle to stand on.
    std::wstring key_label(char code, bool shift)
    {
        nudi::Engine engine;
        nudi::Key key;
        key.code = code;
        key.shift = shift;
        key.caps_lock = caps_shown;

        if (code == 'f' && !caps_shown)
            return shift ? L"" : L"\u25CC\u0CCD";

        const std::wstring label = widen(engine.press(key).insert);
        if (label.size() != 1)
            return label;
        const wchar_t letter = label[0];
        const bool is_mark = (letter >= 0x0300 && letter <= 0x036F) ||
                             (letter >= 0x0C81 && letter <= 0x0C83) || letter == 0x0CBC ||
                             (letter >= 0xA8E0 && letter <= 0xA8F1);
        return is_mark ? L"\u25CC" + label : label;
    }

    void draw_text(HDC device, const std::wstring &value, RECT area, HFONT font, COLORREF color, UINT format)
    {
        SelectObject(device, font);
        SetTextColor(device, color);
        DrawTextW(device, value.c_str(), static_cast<int>(value.size()), &area,
                  format | DT_SINGLELINE | DT_NOPREFIX);
    }

    void draw_chart(HDC device)
    {
        struct Row
        {
            const char *keys;
            int left;
        };
        constexpr Row rows[] = {{"`1234567890-", 0}, {"qwertyuiop[]", 24}, {"asdfghjkl'", 36}, {"zxcvbnm,.", 60}};

        const HFONT latin = make_font(11, FW_NORMAL);
        const HFONT large = make_font(18, FW_SEMIBOLD);
        const HFONT small_font = make_font(14, FW_SEMIBOLD);
        const HPEN pen = CreatePen(PS_SOLID, 1, color_border);
        const HBRUSH brush = CreateSolidBrush(color_key);
        SelectObject(device, pen);
        SelectObject(device, brush);

        int top = chart_top;
        for (const Row &row : rows)
        {
            int left = margin + row.left;
            for (const char *key = row.keys; *key != '\0'; ++key)
            {
                const RECT box{scaled(left), scaled(top), scaled(left + key_size), scaled(top + key_size)};
                RoundRect(device, box.left, box.top, box.right, box.bottom, scaled(8), scaled(8));

                RECT inner = box;
                InflateRect(&inner, -scaled(5), -scaled(2));
                const wchar_t name = static_cast<wchar_t>(*key >= 'a' && *key <= 'z' ? *key - 'a' + 'A' : *key);
                draw_text(device, std::wstring(1, name), inner, latin, color_muted, DT_LEFT | DT_TOP);
                draw_text(device, key_label(*key, true), inner, small_font, color_shift, DT_RIGHT | DT_TOP);
                draw_text(device, key_label(*key, false), inner, large, color_text, DT_LEFT | DT_BOTTOM);
                left += key_size + key_gap;
            }
            top += key_size + key_gap;
        }

        DeleteObject(SelectObject(device, GetStockObject(NULL_PEN)));
        DeleteObject(SelectObject(device, GetStockObject(NULL_BRUSH)));
        SelectObject(device, GetStockObject(SYSTEM_FONT));
        DeleteObject(latin);
        DeleteObject(large);
        DeleteObject(small_font);
    }

    void paint(HDC device, const RECT &client)
    {
        const HBRUSH background = CreateSolidBrush(color_background);
        FillRect(device, &client, background);
        DeleteObject(background);
        SetBkMode(device, TRANSPARENT);

        const HFONT title = make_font(20, FW_BOLD);
        const HFONT body = make_font(14, FW_NORMAL);
        const bool enabled = nudi::windows::is_keyboard_enabled();
        const int right = scaled(window_width - margin);

        draw_text(device, enabled ? text(L"ಕನ್ನಡದಲ್ಲಿ ಟೈಪ್ ಆಗುತ್ತಿದೆ", L"Typing in Kannada")
                                  : text(L"ಇಂಗ್ಲಿಷ್‌ನಲ್ಲಿ ಟೈಪ್ ಆಗುತ್ತಿದೆ", L"Typing in English"),
                  {scaled(margin), scaled(12), right, scaled(42)}, title, enabled ? color_accent : color_muted,
                  DT_LEFT | DT_VCENTER);
        draw_text(device, text(L"ಬದಲಿಸಲು Win+Space ಒತ್ತಿ", L"Press Win+Space to switch"),
                  {scaled(margin), scaled(42), right, scaled(64)}, body, color_muted, DT_LEFT | DT_VCENTER);

        draw_chart(device);

        draw_text(device,
                  caps_shown ? text(L"Caps Lock ಆನ್ ಇದೆ: ಇಂಗ್ಲಿಷ್ ಅಕ್ಷರಗಳು ಮತ್ತು ವಿಶೇಷ ಚಿಹ್ನೆಗಳು",
                                    L"Caps Lock is on: English letters and special signs")
                             : text(L"ಕಪ್ಪು: ಕೀಲಿ ಮಾತ್ರ.  ಕೆಂಪು: Shift ಜೊತೆ.  ಒತ್ತಕ್ಷರ: k f k = ಕ್ಕ",
                                    L"Black: the key alone.  Red: with Shift.  Ottakshara: k f k = ಕ್ಕ"),
                  {scaled(margin), scaled(chart_top + 4 * (key_size + key_gap) + 8), right, scaled(window_height - 12)},
                  body, color_muted, DT_LEFT | DT_VCENTER);

        SelectObject(device, GetStockObject(SYSTEM_FONT));
        DeleteObject(title);
        DeleteObject(body);
    }

    void on_paint(HWND window)
    {
        PAINTSTRUCT data;
        const HDC screen = BeginPaint(window, &data);
        RECT client;
        GetClientRect(window, &client);

        // Drawn in memory first, against flicker
        const HDC memory = CreateCompatibleDC(screen);
        const HBITMAP bitmap = CreateCompatibleBitmap(screen, client.right, client.bottom);
        const HGDIOBJ old_bitmap = SelectObject(memory, bitmap);
        paint(memory, client);
        BitBlt(screen, 0, 0, client.right, client.bottom, memory, 0, 0, SRCCOPY);
        SelectObject(memory, old_bitmap);
        DeleteObject(bitmap);
        DeleteDC(memory);
        EndPaint(window, &data);
    }

    SIZE outer_size(UINT dpi)
    {
        RECT area{0, 0, MulDiv(window_width, dpi, 96), MulDiv(window_height, dpi, 96)};
        AdjustWindowRectExForDpi(&area, static_cast<DWORD>(GetWindowLongPtrW(main_window, GWL_STYLE)), FALSE,
                                 static_cast<DWORD>(GetWindowLongPtrW(main_window, GWL_EXSTYLE)), dpi);
        return {area.right - area.left, area.bottom - area.top};
    }

    void show_window()
    {
        if (!IsWindowVisible(main_window))
        {
            // In the lower right corner, close to the icon
            const SIZE size = outer_size(GetDpiForWindow(main_window));
            RECT desktop;
            SystemParametersInfoW(SPI_GETWORKAREA, 0, &desktop, 0);
            SetWindowPos(main_window, HWND_TOPMOST,
                         std::max(desktop.left, desktop.right - size.cx - scaled(12)),
                         std::max(desktop.top, desktop.bottom - size.cy - scaled(12)),
                         size.cx, size.cy, SWP_NOACTIVATE);
            layout_window();
        }
        ShowWindow(main_window, SW_SHOWNORMAL);
        SetForegroundWindow(main_window);
    }

    void run_command(int command)
    {
        switch (command)
        {
        case command_toggle:
            nudi::windows::set_keyboard_enabled(!nudi::windows::is_keyboard_enabled());
            update_window();
            break;
        case command_show:
            show_window();
            break;
        case command_language:
            is_kannada = !is_kannada;
            save_language();
            update_window();
            break;
        case command_exit:
            DestroyWindow(main_window);
            break;
        default:
            break;
        }
    }

    LRESULT CALLBACK window_procedure(HWND window, UINT message, WPARAM first, LPARAM second)
    {
        if (message == taskbar_created && taskbar_created != 0) // Explorer was started again
        {
            update_tray(NIM_ADD);
            return 0;
        }

        switch (message)
        {
        case message_tray:
            if (LOWORD(second) == WM_LBUTTONUP)
                show_window();
            else if (LOWORD(second) == WM_RBUTTONUP)
                show_menu();
            return 0;
        case message_show:
            show_window();
            return 0;
        case message_changed:
            update_window();
            return 0;
        case WM_COMMAND:
            run_command(LOWORD(first));
            return 0;
        case WM_SYSCOMMAND:
            // The close button only hides the window. WM_CLOSE itself, which the office suite
            // sends when it ends, closes the program.
            if ((first & 0xFFF0) == SC_CLOSE)
            {
                ShowWindow(window, SW_HIDE);
                return 0;
            }
            break;
        case WM_SHOWWINDOW:
            if (first)
                SetTimer(window, caps_timer, 200, nullptr);
            else
                KillTimer(window, caps_timer);
            break;
        case WM_TIMER:
            if (caps_shown != ((GetKeyState(VK_CAPITAL) & 1) != 0))
            {
                caps_shown = !caps_shown;
                InvalidateRect(window, nullptr, FALSE);
            }
            return 0;
        case WM_DPICHANGED:
        {
            const RECT &area = *reinterpret_cast<const RECT *>(second);
            SetWindowPos(window, nullptr, area.left, area.top, area.right - area.left, area.bottom - area.top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            layout_window();
            InvalidateRect(window, nullptr, FALSE);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            on_paint(window);
            return 0;
        case WM_DESTROY:
            update_tray(NIM_DELETE);
            PostQuitMessage(0);
            return 0;
        default:
            break;
        }
        return DefWindowProcW(window, message, first, second);
    }

    bool create_window(HINSTANCE instance)
    {
        icon_on = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(IDI_NUDI), IMAGE_ICON,
                                                GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
                                                LR_DEFAULTCOLOR));
        icon_off = grey_copy(icon_on);

        WNDCLASSEXW definition{};
        definition.cbSize = sizeof(definition);
        definition.lpfnWndProc = window_procedure;
        definition.hInstance = instance;
        definition.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_NUDI));
        definition.hIconSm = icon_on;
        definition.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        definition.lpszClassName = window_class;
        RegisterClassExW(&definition);

        main_window = CreateWindowExW(WS_EX_TOPMOST, window_class, L"", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                                      0, 0, 100, 100, nullptr, nullptr, instance, nullptr);
        if (main_window == nullptr)
            return false;

        const auto add_button = [instance](int command) {
            return CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 0, 0, 0, 0,
                                   main_window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(command)), instance,
                                   nullptr);
        };
        toggle_button = add_button(command_toggle);
        language_button = add_button(command_language);

        taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
        update_tray(NIM_ADD);
        update_window();
        return true;
    }
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR arguments, int)
{
    const bool show = std::wcsstr(arguments, L"--show") != nullptr;

    // Two keyboards at once would type every letter twice.
    const HANDLE single_instance = CreateMutexW(nullptr, FALSE, L"Local\\NudiKeyboard");
    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        const HWND running = FindWindowW(window_class, nullptr);
        if (show && running != nullptr)
        {
            AllowSetForegroundWindow(ASFW_ANY);
            PostMessageW(running, message_show, 0, 0);
        }
        return 0;
    }

    load_language();
    if (!create_window(instance))
        return 1;
    if (!nudi::windows::start_keyboard_hook([]() { PostMessageW(main_window, message_changed, 0, 0); }))
    {
        MessageBoxW(nullptr, text(L"ಕೀಬೋರ್ಡ್ ಪ್ರಾರಂಭಿಸಲು ಆಗಲಿಲ್ಲ.", L"The keyboard could not be started."),
                    text(L"ನುಡಿ ಕೀಬೋರ್ಡ್", L"Nudi Keyboard"), MB_ICONERROR);
        return 1;
    }
    if (show)
        show_window();

    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        if (!IsDialogMessageW(main_window, &message))
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }

    nudi::windows::stop_keyboard_hook();
    CloseHandle(single_instance);
    return 0;
}
