/*  Typewriter Japanese
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  What the Typewriter presses on a Japanese USB keyboard (JIS, 109 keys):
 *  the signs of ASCII, and kana, which are typed as romaji.
 *
 *  Nothing of this was tried on a console. What is known, and from where:
 *
 *  - The Switch has a setting for the layout of a USB keyboard (System
 *    Settings, System, USB Keyboard; since 6.0.0), and the Switch 2 one for
 *    its language (System Settings, Controllers & Accessories). Japanese is one
 *    of the layouts, and the console knows the keys that only a Japanese
 *    keyboard has (libnx: SetKeyboardLayout, HidKeyboardKey).
 *  - On a Switch 2, romaji on a USB keyboard gives Japanese in a text screen;
 *    Space converts it and Enter confirms it (kamigame.jp, USB keyboards for
 *    the Switch 2). So Enter without Space keeps the kana.
 *
 *  Not known: which key gives katakana or Latin letters. The two ways in
 *  JapaneseKatakana and the one in JapaneseLatin are how a PC does it. They are
 *  a choice of the player, and the default is to stop with a message.
 *
 *  The romaji here are only spellings that two published tables (Mozc and
 *  OpenWnn) read the same way. A kana without such a spelling is refused.
 */

#ifndef PokemonAutomation_NintendoSwitch_TypewriterJapanese_H
#define PokemonAutomation_NintendoSwitch_TypewriterJapanese_H

#include <map>
#include <string>
#include <vector>
#include "ControllerInput/Keyboard/KeyboardHidButtons.h"
#include "NintendoSwitch_TypewriterTextMapping.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace Typewriter{


//  The choices of the Typewriter. Not in KeyboardLayout: that one is also for the
//  codes and the on-screen keyboard, which have no Japanese layout.
enum class TypewriterKeyboard{
    QWERTY,
    AZERTY,
    JAPANESE_LATIN,     //  JIS keys, the on-screen keyboard on letters.
    JAPANESE_KANA,      //  JIS keys, the on-screen keyboard on kana: romaji.
};

//  How to type katakana.
enum class JapaneseKatakana{
    STOP,               //  Not: say so before anything is typed.
    SAME_KEYS,          //  The keys of the hiragana, nothing else.
    F7,                 //  F7 turns what was typed into katakana, Enter confirms it.
    KANA_KEY,           //  Shift + Katakana/Hiragana before it, Katakana/Hiragana after it.
};

//  How to type Latin letters and the signs that become Japanese ones in kana mode.
enum class JapaneseLatin{
    STOP,               //  Not: say so before anything is typed.
    ZENKAKU_HANKAKU,    //  The Zenkaku/Hankaku key before and after them.
};

struct JapaneseTypingOptions{
    JapaneseKatakana katakana = JapaneseKatakana::STOP;
    JapaneseLatin latin = JapaneseLatin::STOP;

    //  Enter after each piece of kana. A text field without conversion has nothing
    //  to confirm: there Enter would be the Enter of the field.
    bool confirm = true;
};


//  A Japanese (JIS) USB keyboard: all printable ASCII, tab and newline.
const std::map<char, TextKeyMapping>& TEXT_TO_HID_KEY_JIS();


//  Both return the key chords in the form of text_to_key_chords(), for UTF-8 text.
//  Both throw OperationFailedException (NO_ERROR_REPORT) that names what cannot be
//  typed, so nothing is typed yet.
//
//  Full-width letters, digits and signs are typed with the keys of the ordinary
//  ones, half-width katakana as ordinary katakana, and loose voiced marks (NFD) are
//  joined with their kana first.
std::vector<std::vector<KeyboardKey>> japanese_latin_to_key_chords(const std::string& text);
std::vector<std::vector<KeyboardKey>> japanese_kana_to_key_chords(
    const std::string& text,
    const JapaneseTypingOptions& options
);


//  The keys that make the console do something with what was typed before (convert,
//  confirm, another mode, a space). They are pressed on their own: not while another
//  key is still down.
bool is_japanese_command(const std::vector<KeyboardKey>& chord);



}
}
}
#endif
