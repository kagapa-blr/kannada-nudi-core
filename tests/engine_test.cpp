// SPDX-License-Identifier: AGPL-3.0-only
// Checks the typing rules against the results of the Windows script
// (tests/data/ahk-reference.tsv) and the behaviour of the composer.

#include "nudi_composer.hpp"

#include <fstream>
#include <iostream>
#include <string>

namespace
{
    int checks = 0;
    int failures = 0;

    void check(const std::string &name, const std::string &actual, const std::string &expected)
    {
        ++checks;
        if (actual == expected)
            return;
        ++failures;
        if (failures <= 30)
            std::cout << "FAIL " << name << "\n  expected: " << expected << "\n  actual:   " << actual << '\n';
    }

    nudi::Key make_key(char character, const std::string &layer)
    {
        nudi::Key key = nudi::key_from_character(character);
        key.caps_lock = layer == "caps";
        key.scroll_lock = layer == "scroll";
        return key;
    }

    // Types the keys and a Space, as a system with a visible unfinished word does.
    std::string type_with_composer(nudi::Composer &composer, const std::string &keys, const std::string &layer = "")
    {
        std::string text;
        for (const char character : keys)
        {
            const nudi::Composer::Result result = composer.press(make_key(character, layer));
            text += result.commit;
            if (!result.handled)
                text += character;
        }
        return text + composer.end_word();
    }

    std::string type(const std::string &keys, const std::string &layer = "")
    {
        nudi::Composer composer;
        return type_with_composer(composer, keys, layer);
    }

    void remove_code_point(std::string &text)
    {
        while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80)
            text.pop_back();
        if (!text.empty())
            text.pop_back();
    }

    // Types the same with the edits themselves, as the Windows keyboard does.
    std::string type_with_edits(const std::string &keys, const std::string &layer)
    {
        nudi::Engine engine;
        std::string text;
        for (const char character : keys)
        {
            const nudi::Edit edit = engine.press(make_key(character, layer));
            for (int i = 0; i < edit.erase; ++i)
                remove_code_point(text);
            text += edit.insert;
            if (!edit.handled)
                text += character;
        }
        return text + engine.end_word().insert;
    }

    void check_reference(const std::string &path)
    {
        std::ifstream file(path);
        std::string line;
        int lines = 0;
        while (std::getline(file, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line.empty() || line[0] == '#')
                continue;

            const std::size_t first = line.find('\t');
            const std::size_t second = line.find('\t', first + 1);
            const std::string layer = line.substr(0, first);
            const std::string keys = line.substr(first + 1, second - first - 1);
            const std::string expected = line.substr(second + 1);
            check(layer + " " + keys, type(keys, layer), expected);
            check(layer + " " + keys + " (edits)", type_with_edits(keys, layer), expected);
            ++lines;
        }
        check("reference data is complete", lines > 7000 ? "yes" : "no", "yes");
    }

    void check_words()
    {
        check("Karnataka", type("krfnAqk"), u8"ಕರ್ನಾಟಕ");
        check("kanaka", type("knk"), u8"ಕನಕ");
        check("mantri", type("mMtfri"), u8"ಮಂತ್ರಿ");
        check("surya", type("sUrfy"), u8"ಸೂರ್ಯ");
        check("full ra", type("ArFy"), u8"ಆರ\u200D\u0CCDಯ");
        check("full ra and ra", type("srFrne"), u8"ಸರ್ರನೆ");
        check("old ra", type("rXA"), u8"ಱಾ");
        check("old la", type("LXi"), u8"ೞಿ");
        check("long vocalic r", type("RX"), u8"ೠ");
        check("long vocalic r sign", type("kRX"), u8"ಕೄ");
        check("avagraha", type("sX"), u8"ಽ");
        check("om", type("oX"), u8"ૐ");
        check("nukta and vowel", type("jXA"), u8"ಜ಼ಾ");
        check("vowel in place of virama", type("kfi"), u8"ಕಿ");
        check("digits", type("2027"), u8"೨೦೨೭");
        check("digits with Scroll Lock", type("2027", "scroll"), "2027");
        check("quotes", type("''"), u8"‘’");
        check("English with Caps Lock", type("Nudi", "caps"), "Nudi");
    }

    // Results of the script that are mistakes and are left out on purpose.
    void check_exceptions()
    {
        // The script leaves Shift "pressed" after Shift+F, so the next plain key was wrong.
        check("no stuck Shift", type("Fe"), u8"ಎ");
        // Shift+F after another letter than r does nothing. In the script, "A" still joined
        // the letter after it and "a" did not.
        check("Shift+F has no effect", type("kFa"), u8"ಕಾ");
        check("Shift+F has no effect", type("kFA"), u8"ಕಾ");
        // The script puts a vowel sign on letters that cannot carry one.
        check("vowel after avagraha", type("sXa"), u8"ಽಅ");
        // The script puts the ZWNJ after the quote, where it has no use.
        check("virama and quote", type("kf'"), u8"ಕ್‘");
        // The script forgets ZWNJ only for this letter.
        check("old la with virama", type("LXf"), u8"ೞ್\u200C");
    }

    void check_composer()
    {
        nudi::Composer composer;
        composer.press(nudi::key_from_character('k'));
        composer.press(nudi::key_from_character('i'));
        check("unfinished word", composer.preedit(), u8"ಕಿ");

        composer.backspace();
        check("Backspace removes one sign", composer.preedit(), u8"ಕ");
        composer.backspace();
        check("Backspace removes the letter", composer.preedit(), "");
        check("Backspace without a word", composer.backspace() ? "handled" : "not handled", "not handled");

        composer.press(nudi::key_from_character('k'));
        composer.press(nudi::key_from_character('f'));
        check("cursor key keeps the word", composer.flush(), u8"ಕ್");
        check("nothing is left", composer.preedit(), "");

        composer.press(nudi::key_from_character('k'));
        const nudi::Composer::Result dot = composer.press(nudi::key_from_character('.'));
        check("full stop goes to the application", dot.handled ? "handled" : "not handled", "not handled");
        check("full stop comes after the word", dot.commit, u8"ಕ");

        nudi::Key alt_key = nudi::key_from_character('A');
        alt_key.alt = true;
        check("Alt belongs to the application", composer.press(alt_key).handled ? "handled" : "not handled", "not handled");
        alt_key.caps_lock = true;
        check("Caps+Alt+Shift+A", composer.press(alt_key).commit, u8"\u0CF1");
    }
} // namespace

int main(int argument_count, char **arguments)
{
    if (argument_count != 2)
    {
        std::cout << "Usage: engine-test <ahk-reference.tsv>\n";
        return 2;
    }

    check_reference(arguments[1]);
    check_words();
    check_exceptions();
    check_composer();

    std::cout << checks << " checks, " << failures << " failed\n";
    return failures == 0 ? 0 : 1;
}
