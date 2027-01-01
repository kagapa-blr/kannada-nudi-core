// SPDX-License-Identifier: AGPL-3.0-only
#include "nudi_engine.hpp"

#include <cstring>

namespace nudi
{
    namespace
    {
        constexpr const char *sign_virama = u8"\u0CCD";
        constexpr const char *sign_nukta = u8"\u0CBC";
        constexpr const char *zwnj = u8"\u200C";

        // --------------------------------------------------------------
        // Key tables
        // --------------------------------------------------------------

        struct LetterKey
        {
            char code;
            const char *plain;
            const char *shifted;
        };

        constexpr LetterKey consonants[] = {
            {'k', u8"ಕ", u8"ಖ"},
            {'g', u8"ಗ", u8"ಘ"},
            {'c', u8"ಚ", u8"ಛ"},
            {'j', u8"ಜ", u8"ಝ"},
            {'z', u8"ಞ", u8"ಙ"},
            {'q', u8"ಟ", u8"ಠ"},
            {'w', u8"ಡ", u8"ಢ"},
            {'t', u8"ತ", u8"ಥ"},
            {'d', u8"ದ", u8"ಧ"},
            {'n', u8"ನ", u8"ಣ"},
            {'p', u8"ಪ", u8"ಫ"},
            {'b', u8"ಬ", u8"ಭ"},
            {'m', u8"ಮ", nullptr},
            {'y', u8"ಯ", nullptr},
            {'r', u8"ರ", nullptr},
            {'l', u8"ಲ", u8"ಳ"},
            {'v', u8"ವ", nullptr},
            {'s', u8"ಸ", u8"ಶ"},
            {'x', u8"ಷ", nullptr},
            {'h', u8"ಹ", nullptr},
        };

        struct VowelKey
        {
            char code;
            bool shift;
            const char *letter;
            const char *sign;
        };

        constexpr VowelKey vowels[] = {
            {'a', false, u8"ಅ", u8"\u0CBE"},
            {'a', true, u8"ಆ", u8"\u0CBE"},
            {'i', false, u8"ಇ", u8"\u0CBF"},
            {'i', true, u8"ಈ", u8"\u0CC0"},
            {'u', false, u8"ಉ", u8"\u0CC1"},
            {'u', true, u8"ಊ", u8"\u0CC2"},
            {'r', true, u8"ಋ", u8"\u0CC3"},
            {'e', false, u8"ಎ", u8"\u0CC6"},
            {'e', true, u8"ಏ", u8"\u0CC7"},
            {'y', true, u8"ಐ", u8"\u0CC8"},
            {'o', false, u8"ಒ", u8"\u0CCA"},
            {'o', true, u8"ಓ", u8"\u0CCB"},
            {'v', true, u8"ಔ", u8"\u0CCC"},
        };

        constexpr const char *kannada_digits[] = {
            u8"೦", u8"೧", u8"೨", u8"೩", u8"೪", u8"೫", u8"೬", u8"೭", u8"೮", u8"೯"};

        struct SymbolKey
        {
            char code;
            bool shift;
            const char *text;
        };

        // Caps Lock: marks for prosody, Vedic text and music
        constexpr SymbolKey caps_symbols[] = {
            {'0', false, u8"\u0C81"},
            {'1', false, u8"\u0306"},
            {'2', false, u8"\u0304"},
            {'3', false, u8"\u0347"},
            {'4', false, u8"\u20B9"},
            {'5', false, u8"\u030D"},
            {'6', false, u8"\u030E"},
            {'7', false, u8"\u0323"},
            {'8', false, u8"\u0307"},
            {'9', false, u8"\u0308"},
            {',', false, u8"\u0327"},
            {'-', false, u8"\u0332"},
            {'.', false, u8"\u0324"},
            {'\'', false, u8"\u0341"},
            {'0', true, u8"\uA8E0"},
            {'1', true, u8"\uA8E1"},
            {'2', true, u8"\uA8E2"},
            {'3', true, u8"\uA8E3"},
            {'4', true, u8"\uA8E4"},
            {'5', true, u8"\uA8E5"},
            {'6', true, u8"\uA8E6"},
            {'7', true, u8"\uA8E7"},
            {'8', true, u8"\uA8E8"},
            {'9', true, u8"\uA8E9"},
            {'[', true, u8"\u0C8C"},
            {']', true, u8"\u0CE1"},
        };

        bool is_digit(char code)
        {
            return code >= '0' && code <= '9';
        }

        bool is_letter(char code)
        {
            return code >= 'a' && code <= 'z';
        }
    } // namespace

    Key key_from_character(char character)
    {
        constexpr const char *shifted = ")!@#$%^&*(~\"<>_{}";
        constexpr const char *plain = "0123456789`',.-[]";

        Key key;
        key.code = character;
        if (character >= 'A' && character <= 'Z')
        {
            key.code = static_cast<char>(character - 'A' + 'a');
            key.shift = true;
        }
        else if (const char *found = character != '\0' ? std::strchr(shifted, character) : nullptr)
        {
            key.code = plain[found - shifted];
            key.shift = true;
        }
        return key;
    }

    // ------------------------------------------------------------------
    // Helpers
    // ------------------------------------------------------------------

    void Engine::reset()
    {
        last_ = Last::Other;
    }

    bool Engine::after_consonant() const
    {
        return last_ == Last::Consonant || last_ == Last::Ra || last_ == Last::Sa ||
               last_ == Last::ShiftLa || last_ == Last::OldLetter;
    }

    bool Engine::after_virama() const
    {
        return last_ == Last::Virama || last_ == Last::ShiftVirama;
    }

    Edit Engine::insert(const std::string &text, Last last)
    {
        last_ = last;
        return {true, 0, text};
    }

    Edit Engine::replace(const std::string &text, Last last)
    {
        last_ = last;
        return {true, 1, text};
    }

    // A symbol ends the word. ZWNJ keeps an open virama visible.
    Edit Engine::symbol(const std::string &text)
    {
        return insert(after_virama() ? zwnj + text : text, Last::Other);
    }

    // ------------------------------------------------------------------
    // Keys
    // ------------------------------------------------------------------

    Edit Engine::press(const Key &key)
    {
        if (key.alt && !(key.caps_lock && key.shift))
        {
            reset();
            return {};
        }

        if (key.caps_lock)
            return caps_layer(key);

        if (!is_letter(key.code))
            return number_or_symbol(key.code, key.shift, key.scroll_lock);

        if (key.code == 'f')
            return virama(key.shift);

        for (const LetterKey &entry : consonants)
        {
            const char *text = key.shift ? entry.shifted : entry.plain;
            if (entry.code == key.code && text != nullptr)
                return consonant(key.shift ? static_cast<char>(key.code - 'a' + 'A') : key.code, text);
        }

        for (const VowelKey &entry : vowels)
        {
            if (entry.code == key.code && entry.shift == key.shift)
                return vowel(key.code, key.shift, entry.letter, entry.sign);
        }

        switch (key.code) // only with Shift
        {
        case 'm':
            return vowel_ending(u8"\u0C82");
        case 'h':
            return vowel_ending(u8"\u0C83");
        default:
            return special_x();
        }
    }

    Edit Engine::end_word()
    {
        const bool needs_zwnj = after_virama();
        reset();
        return {false, 0, needs_zwnj ? zwnj : ""};
    }

    // Caps Lock types English letters and the marks of the table.
    Edit Engine::caps_layer(const Key &key)
    {
        if (key.alt)
        {
            if (key.code == 'a')
                return insert(u8"\u0CF1", Last::Other);
            if (key.code == 'z')
                return insert(u8"\u0CF2", Last::Other);
            reset();
            return {};
        }

        if (is_letter(key.code))
            return symbol(std::string(1, key.shift ? static_cast<char>(key.code - 'a' + 'A') : key.code));

        for (const SymbolKey &entry : caps_symbols)
        {
            if (entry.code == key.code && entry.shift == key.shift)
                return entry.shift ? insert(entry.text, Last::Other) : symbol(entry.text);
        }

        return number_or_symbol(key.code, key.shift, key.scroll_lock);
    }

    Edit Engine::number_or_symbol(char code, bool shift, bool scroll_lock)
    {
        if (is_digit(code) && !shift)
        {
            if (scroll_lock)
                return insert(std::string(1, code), Last::Other);
            return symbol(kannada_digits[code - '0']);
        }

        if (code == '`')
            return symbol(shift ? "~" : u8"\u02BB");

        if (code == ',' && !shift)
            return symbol(",");

        if (code == '\'' && !shift)
        {
            const char *quote = closing_quote_ ? u8"\u2019" : u8"\u2018";
            closing_quote_ = !closing_quote_;
            return insert(quote, Last::Other);
        }

        reset();
        return {};
    }

    Edit Engine::consonant(char code, const char *text)
    {
        // rF + consonant: ZWJ before the virama keeps the full ra. rFr needs none.
        const bool keeps_full_ra = last_ == Last::ShiftVirama && code != 'r';

        last_ = code == 'r' ? Last::Ra
                : code == 's' ? Last::Sa
                : code == 'L' ? Last::ShiftLa
                              : Last::Consonant;

        if (keeps_full_ra)
            return {true, 1, std::string(u8"\u200D\u0CCD") + text};
        return {true, 0, text};
    }

    Edit Engine::vowel(char code, bool shift, const char *letter, const char *sign)
    {
        const bool is_vocalic_r = code == 'r';
        const Last last_sign = is_vocalic_r ? Last::SignVocalicR : Last::Other;

        if (after_virama()) // kfi: the vowel takes the place of the virama
            return replace(sign, last_sign);
        if (after_consonant() || last_ == Last::Nukta)
            return insert(sign, last_sign);

        return insert(letter, is_vocalic_r                 ? Last::VowelVocalicR
                              : code == 'o' && !shift ? Last::VowelO
                                                           : Last::Other);
    }

    Edit Engine::virama(bool shift)
    {
        if (shift)
        {
            if (last_ == Last::Ra)
                return insert(sign_virama, Last::ShiftVirama);
            return {true, 0, {}}; // Shift+F has a meaning only after r
        }

        if (after_consonant())
            return insert(sign_virama, Last::Virama);
        if (last_ == Last::Virama) // kff: the virama stays visible
            return insert(zwnj, Last::Other);

        reset();
        return {true, 0, {}};
    }

    // Anusvara and visarga
    Edit Engine::vowel_ending(const char *text)
    {
        if (after_virama()) // kfM only takes the virama away
            return replace({}, Last::Other);
        return insert(text, Last::Other);
    }

    // Shift+X changes the letter before it, otherwise it is the nukta.
    Edit Engine::special_x()
    {
        switch (last_)
        {
        case Last::Ra:
            return replace(u8"\u0CB1", Last::OldLetter);
        case Last::ShiftLa:
            return replace(u8"\u0CDE", Last::OldLetter);
        case Last::Sa:
            return replace(u8"\u0CBD", Last::Other);
        case Last::VowelO:
            return replace(u8"\u0AD0", Last::Other);
        case Last::VowelVocalicR:
            return replace(u8"\u0CE0", Last::Other);
        case Last::SignVocalicR:
            return replace(u8"\u0CC4", Last::Other);
        default:
            return insert(sign_nukta, Last::Nukta);
        }
    }
} // namespace nudi
