/*  Typewriter
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <string>
#include "Common/Cpp/Exceptions.h"
#include "NintendoSwitch_Typewriter.h"
#include "NintendoSwitch_TypewriterTextMapping.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace Typewriter{


//  Before and after a key that converts, confirms or changes the mode. A guess: how long
//  a console needs for it was not measured.
constexpr Milliseconds JAPANESE_COMMAND_PAUSE = Milliseconds(100);




Typewriter_Descriptor::Typewriter_Descriptor()
    : SingleSwitchProgramDescriptor(
        "NintendoSwitch:Typewriter",
        "Nintendo Switch", "Typewriter",
        "Programs/NintendoSwitch/Typewriter.html",
        "Enter text into the Switch using the HID keyboard controller. Also Japanese kana (experimental).",
        PanelQualityStanding::OFFICIAL_BETA,
        ProgramControllerClass::SpecializedController,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}




Typewriter::Typewriter()
    : TEXT(
        "<b>Text to Type:</b><br>"
        "Plain ASCII text, and kana with the Japanese layout for kana. Kanji cannot be typed. "
        "Tab presses Tab and newlines press Enter. "
        "Windows (CRLF) line endings are accepted.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "Text to type into the Switch"
    )
    , KEYBOARD_LAYOUT(
        "<b>Keyboard Layout:</b><br>"
        "The layout the Switch's physical keyboard is configured for "
        "(i.e. the Switch's language). "
        "Switch: System Settings, System, USB Keyboard. "
        "Switch 2: System Settings, Controllers & Accessories.<br>"
        "The Japanese layouts are experimental: nobody has tried them on a console yet. "
        "They need the setting on Japanese. For kana, open the text field with the "
        "on-screen keyboard on hiragana: the program types romaji.",
        {
            {TypewriterKeyboard::QWERTY,            "qwerty",           "QWERTY"},
            {TypewriterKeyboard::AZERTY,            "azerty",           "AZERTY"},
            {TypewriterKeyboard::JAPANESE_LATIN,    "japanese-latin",   "Japanese: letters and signs (experimental)"},
            {TypewriterKeyboard::JAPANESE_KANA,     "japanese-kana",    "Japanese: kana, typed as romaji (experimental)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        TypewriterKeyboard::QWERTY
    )
    , CONFIRM_KANA(
        "<b>Press Enter after kana:</b><br>"
        "On for a text field that can turn kana into kanji: Enter keeps the kana. "
        "Off for a text field that cannot, where Enter would end the typing.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , KATAKANA(
        "<b>Katakana:</b><br>"
        "How to type katakana. It is not known which key the console has for it. "
        "F7 and the Katakana/Hiragana key are what a PC uses: try them with one word first.",
        {
            {JapaneseKatakana::STOP,        "stop",         "Do not type it: stop with a message"},
            {JapaneseKatakana::SAME_KEYS,   "same-keys",    "The same keys as hiragana"},
            {JapaneseKatakana::F7,          "f7",           "F7 and Enter after it"},
            {JapaneseKatakana::KANA_KEY,    "kana-key",     "Shift + Katakana/Hiragana before it, Katakana/Hiragana after it"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        JapaneseKatakana::STOP
    )
    , LATIN(
        "<b>Letters between kana:</b><br>"
        "How to type Latin letters and - , . / [ ] ~ between kana. It is not known which key "
        "the console has for it. The Zenkaku/Hankaku key is what a PC uses: try it with one word first.",
        {
            {JapaneseLatin::STOP,               "stop",             "Do not type them: stop with a message"},
            {JapaneseLatin::ZENKAKU_HANKAKU,    "zenkaku-hankaku",  "Zenkaku/Hankaku before and after them"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        JapaneseLatin::STOP
    )
    , DELAY(
        "<b>Delay:</b><br>Delay between key presses.",
        LockMode::UNLOCK_WHILE_RUNNING,
        "24 ms"
    )
    , HOLD(
        "<b>Hold:</b><br>Duration to hold each key press down.",
        LockMode::UNLOCK_WHILE_RUNNING,
        "40 ms"
    )
    , COOLDOWN(
        "<b>Cooldown:</b><br>Do not reuse a key until this long after it is released.",
        LockMode::UNLOCK_WHILE_RUNNING,
        "24 ms"
    )
{
    PA_ADD_OPTION(TEXT);
    PA_ADD_OPTION(KEYBOARD_LAYOUT);
    PA_ADD_OPTION(CONFIRM_KANA);
    PA_ADD_OPTION(KATAKANA);
    PA_ADD_OPTION(LATIN);
    PA_ADD_OPTION(DELAY);
    PA_ADD_OPTION(HOLD);
    PA_ADD_OPTION(COOLDOWN);

    Typewriter::on_config_value_changed(this);

    KEYBOARD_LAYOUT.add_listener(*this);
}
Typewriter::~Typewriter(){
    KEYBOARD_LAYOUT.remove_listener(*this);
}
void Typewriter::on_config_value_changed(void* object){
    ConfigOptionState state = KEYBOARD_LAYOUT == TypewriterKeyboard::JAPANESE_KANA
        ? ConfigOptionState::ENABLED
        : ConfigOptionState::HIDDEN;
    CONFIRM_KANA.set_visibility(state);
    KATAKANA.set_visibility(state);
    LATIN.set_visibility(state);
}




std::vector<std::vector<KeyboardKey>> Typewriter::to_key_chords(const std::string& text) const{
    switch (KEYBOARD_LAYOUT){
    case TypewriterKeyboard::QWERTY:
        return text_to_key_chords(KeyboardLayout::QWERTY, text);
    case TypewriterKeyboard::AZERTY:
        return text_to_key_chords(KeyboardLayout::AZERTY, text);
    case TypewriterKeyboard::JAPANESE_LATIN:
        return japanese_latin_to_key_chords(text);
    case TypewriterKeyboard::JAPANESE_KANA:{
        JapaneseTypingOptions options;
        options.katakana = KATAKANA;
        options.latin = LATIN;
        options.confirm = CONFIRM_KANA;
        return japanese_kana_to_key_chords(text, options);
    }
    default:
        throw InternalProgramError(
            nullptr, PA_CURRENT_FUNCTION,
            "Invalid Keyboard Type: " + std::to_string(KEYBOARD_LAYOUT.current_value())
        );
    }
}

void Typewriter::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    using namespace std::chrono_literals;

    StandardHid::KeyboardContext context(scope, env.console.controller<StandardHid::Keyboard>());

    std::string text = TEXT;
    if (text.empty()){
        throw UserSetupError(
            context->logger(),
            "No text to type. Please enter some text in the \"Text to Type\" option."
        );
    }

    //  Converts the whole text up front, so we don't type half the text and
    //  then fail on an unsupported character.
    std::vector<std::vector<KeyboardKey>> chords = to_key_chords(text);
    const bool kana = KEYBOARD_LAYOUT == TypewriterKeyboard::JAPANESE_KANA;

    Milliseconds delay = DELAY;
    Milliseconds hold = HOLD;
    Milliseconds cool = COOLDOWN;

    for (const std::vector<KeyboardKey>& keys : chords){
        const bool command = kana && is_japanese_command(keys);
        if (command){
            //  It works on what was typed before it, so the console must have all of that.
            context->issue_barrier(&context);
            context->issue_nop(&context, JAPANESE_COMMAND_PAUSE);
        }
        if (keys.size() == 1){
            context->issue_key(&context, delay, hold, cool, keys[0]);
        }else{
            context->issue_keys(&context, delay, hold, cool, keys);
        }
        if (keys.size() > 1){
            context->issue_barrier(&context);
        }
        if (command){
            context->issue_barrier(&context);
            context->issue_nop(&context, JAPANESE_COMMAND_PAUSE);
        }
    }

    context.wait_for_all_requests();
}




}
}
}
