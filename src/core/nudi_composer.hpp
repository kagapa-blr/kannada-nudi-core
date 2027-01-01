// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "nudi_engine.hpp"

#include <string>

namespace nudi
{
    // Keeps the word being typed, for systems that show it in the text
    // until it is finished (IBus on Linux, input methods on macOS).
    class Composer
    {
    public:
        // Result of one key press.
        struct Result
        {
            bool handled = false; // false: the key belongs to the application
            std::string commit;   // finished text for the application
        };

        Result press(const Key &key);

        // Ends the word and returns it, for Space, Tab and Enter.
        std::string end_word();

        // Returns the word as it is, for cursor keys and shortcuts.
        std::string flush();

        // Removes the last code point. Returns false when no word is being typed.
        bool backspace();

        // Forgets the word.
        void reset();

        const std::string &preedit() const { return text_; }
        bool empty() const { return text_.empty(); }

    private:
        Engine engine_;
        std::string text_;
    };
} // namespace nudi
