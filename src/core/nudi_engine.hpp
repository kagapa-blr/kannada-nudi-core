// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <string>

namespace nudi
{
    // One key press, without anything that belongs to one operating system.
    struct Key
    {
        // The character the key gives without Shift on a US keyboard: a-z, 0-9 or a symbol.
        char code = '\0';
        bool shift = false;
        bool caps_lock = false;
        bool scroll_lock = false;
        bool alt = false;
    };

    // The key that types this character on a US keyboard: 'K' is k with Shift, '!' is 1 with Shift.
    Key key_from_character(char character);

    // What a key press changes in the text, directly before the cursor.
    struct Edit
    {
        bool handled = false; // false: the key belongs to the application
        int erase = 0;        // code points to remove before the cursor
        std::string insert;   // UTF-8 text to insert after that
    };

    // The typing rules of the Nudi keyboard, the same on every operating system.
    // docs/win-nudi-keyboard.ahk is the reference for them.
    class Engine
    {
    public:
        // Applies one key press.
        Edit press(const Key &key);

        // Ends the word before Space, Tab or Enter. The key itself belongs to the application.
        Edit end_word();

        // Forgets the last key: after Backspace, a cursor key, a mouse click or a new window.
        void reset();

    private:
        // What was typed last. It decides what the next key does.
        enum class Last
        {
            Other,
            Consonant,
            Ra,
            Sa,
            ShiftLa,
            OldLetter,       // U+0CB1 or U+0CDE, typed with r or L and X
            Nukta,
            Virama,          // consonant + f
            ShiftVirama,     // r + F: the next consonant does not become an arkavattu
            VowelO,
            VowelVocalicR,
            SignVocalicR,
        };

        Edit insert(const std::string &text, Last last);
        Edit replace(const std::string &text, Last last);
        Edit symbol(const std::string &text);

        Edit caps_layer(const Key &key);
        Edit number_or_symbol(char code, bool shift, bool scroll_lock);
        Edit consonant(char code, const char *text);
        Edit vowel(char code, bool shift, const char *letter, const char *sign);
        Edit virama(bool shift);
        Edit vowel_ending(const char *text);
        Edit special_x();

        bool after_consonant() const;
        bool after_virama() const;

        Last last_ = Last::Other;
        bool closing_quote_ = false;
    };
} // namespace nudi
