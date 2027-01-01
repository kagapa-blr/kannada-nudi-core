// SPDX-License-Identifier: AGPL-3.0-only
#include "nudi_composer.hpp"

#include <utility>

namespace nudi
{
    namespace
    {
        void remove_last_code_point(std::string &text)
        {
            while (!text.empty())
            {
                const unsigned char byte = static_cast<unsigned char>(text.back());
                text.pop_back();
                if ((byte & 0xC0) != 0x80) // not a continuation byte of UTF-8
                    return;
            }
        }
    } // namespace

    Composer::Result Composer::press(const Key &key)
    {
        const Edit edit = engine_.press(key);
        if (!edit.handled)
            return {false, flush()};

        for (int i = 0; i < edit.erase; ++i)
            remove_last_code_point(text_);
        text_ += edit.insert;

        // Digits, quotes and English letters are finished at once.
        const bool is_kannada_letter =
            !key.caps_lock && key.code >= 'a' && key.code <= 'z';
        return {true, is_kannada_letter ? std::string() : flush()};
    }

    std::string Composer::end_word()
    {
        text_ += engine_.end_word().insert;
        return flush();
    }

    std::string Composer::flush()
    {
        engine_.reset();
        return std::exchange(text_, {});
    }

    bool Composer::backspace()
    {
        engine_.reset();
        if (text_.empty())
            return false;
        remove_last_code_point(text_);
        return true;
    }

    void Composer::reset()
    {
        engine_.reset();
        text_.clear();
    }
} // namespace nudi
