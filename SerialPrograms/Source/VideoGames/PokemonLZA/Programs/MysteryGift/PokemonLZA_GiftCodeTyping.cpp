/*  PokemonLZA - Type a gift code
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <format>
#include <vector>
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_GiftCodeKeyboard.h"
#include "PokemonLZA_GiftCodeTyping.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;

std::string normalize_gift_code(const std::string& code){
    std::string ret;
    for (const char ch : code){
        if ((unsigned char)ch >= 0x80){
            ret += ch;
            continue;
        }
        const char upper = (char)std::toupper((unsigned char)ch);
        if (upper == '-' || std::isspace((unsigned char)upper)){
            continue;
        }
        ret += upper == 'I' ? '1' : upper == 'O' ? '0' : upper;
    }
    return ret;
}

std::optional<std::string> gift_code_problem(const std::string& normalized){
    if (normalized.empty()){
        return "it is empty";
    }
    //  Not by itself in a message: that is a part of a character.
    if (std::any_of(normalized.begin(), normalized.end(), [](char ch){ return (unsigned char)ch >= 0x80; })){
        return "it has a character that no code has";
    }
    if (normalized.size() > GIFT_CODE_PLACES){
        return std::format("it has {} characters, and a code has at most {}", normalized.size(), GIFT_CODE_PLACES);
    }
    for (const char ch : normalized){
        if (!find_code_key(CodeKeyboard::Layout::QWERTY, ch)){
            return std::format("no code has the character \"{}\"", ch);
        }
    }
    return std::nullopt;
}


namespace{

//  GamePilot's: what a Switch takes without missing one.
constexpr Milliseconds HOLD = 80ms;
constexpr Milliseconds MOVE_RELEASE = 140ms;
constexpr Milliseconds KEY_RELEASE = 250ms;

//  Until the picture shows what a press did.
constexpr Milliseconds LOOK_EVERY = 100ms;
constexpr Milliseconds AFTER_MOVES = 200ms;


class CodeTyper{
public:
    CodeTyper(const GiftConsole& console, const std::string& code)
        : m_console(console)
        , m_code(code)
    {}

    std::optional<std::string> run(){
        //  Enough to do every key four times.
        const size_t most = 20 + 8 * m_code.size();
        for (size_t c = 0; c < most; c++){
            const std::optional<CodeKeyboard> keyboard = look();
            if (!keyboard){
                return "the keyboard for the code went away";
            }
            tell(*keyboard);
            //  What the field shows counts more than the presses.
            if (keyboard->typed){
                if (*keyboard->typed > m_typed){
                    m_console.press(BUTTON_B, HOLD, KEY_RELEASE);
                    m_console.wait(AFTER_MOVES);
                    continue;
                }
                //  Not on the key that it is taken to be on.
                m_missing = *keyboard->typed < m_typed ? m_missing + 1 : 0;
                if (m_missing >= 4){
                    break;
                }
                m_typed = *keyboard->typed;
            }
            if (m_typed == m_code.size()){
                return std::nullopt;
            }
            if (!press_next(*keyboard)){
                return std::format("the keyboard has no key for \"{}\"", m_code[m_typed]);
            }
        }
        return "the keyboard did not take the code";
    }

private:
    //  As it stands still: the same twice.
    std::optional<CodeKeyboard> look(){
        std::optional<CodeKeyboard> last;
        for (size_t c = 0; c < 20; c++){
            const VideoSnapshot frame = m_console.frame();
            const std::optional<CodeKeyboard> now = frame ? read_code_keyboard(*frame.frame) : std::nullopt;
            if (now && now == last){
                return now;
            }
            last = now;
            m_console.wait(LOOK_EVERY);
        }
        return std::nullopt;
    }

    void tell(const CodeKeyboard& keyboard){
        if (m_told){
            return;
        }
        m_told = true;
        static constexpr const char* LAYOUTS[] = {"QWERTY", "QWERTZ", "AZERTY"};
        m_console.log(std::format(
            "Mystery Gift: typing {} on a {} keyboard; the cursor is {}, the field is {}.",
            m_code, LAYOUTS[(size_t)keyboard.layout],
            keyboard.cursor ? "read" : "not read, so taken to be on the 1",
            keyboard.typed ? "read" : "not read"
        ));
    }

    //  One step: the cursor to the next key, or the key itself.
    bool press_next(const CodeKeyboard& keyboard){
        const std::optional<CodeKey> key = find_code_key(keyboard.layout, m_code[m_typed]);
        if (!key){
            return false;
        }
        if (keyboard.cursor){
            m_at = *keyboard.cursor;
        }
        if (m_at == *key){
            m_console.press(BUTTON_A, HOLD, KEY_RELEASE);
            m_typed++;
            wait_for_the_field(keyboard);
            return true;
        }
        const bool on_the_keys = m_at.row < CODE_KEY_ROWS && m_at.col < CODE_KEY_COLS;
        for (const Button step : code_key_path(keyboard.layout, m_at, *key)){
            m_console.press(step, HOLD, MOVE_RELEASE);
        }
        if (on_the_keys){
            m_at = *key;
        }
        m_console.wait(AFTER_MOVES);
        return true;
    }

    //  Not to take a slow picture for a lost press, and type the key twice.
    void wait_for_the_field(const CodeKeyboard& before){
        if (!before.typed){
            m_console.wait(AFTER_MOVES);
            return;
        }
        for (Milliseconds waited = 0ms; waited < 1500ms; waited += LOOK_EVERY){
            m_console.wait(LOOK_EVERY);
            const VideoSnapshot frame = m_console.frame();
            const std::optional<CodeKeyboard> now = frame ? read_code_keyboard(*frame.frame) : std::nullopt;
            if (now && now->typed && *now->typed >= m_typed){
                return;
            }
        }
    }

    const GiftConsole& m_console;
    const std::string& m_code;
    size_t m_typed = 0;
    //  The presses of A in a row that typed nothing.
    size_t m_missing = 0;
    CodeKey m_at;
    bool m_told = false;
};

} // namespace


std::optional<std::string> type_gift_code(const GiftConsole& console, const std::string& normalized){
    return CodeTyper(console, normalized).run();
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
