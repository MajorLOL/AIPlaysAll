/*  Typewriter Japanese - Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  What the Typewriter presses for Japanese text, and a small copy of how a PC reads
 *  those keys (a Japanese keyboard and the romaji of an input method) that has to give
 *  the text back. The copy has its own tables, written apart from those of the program.
 *  It is not the input method of a console: nothing here says what a console does.
 */

#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Strings/Unicode.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "NintendoSwitch_Typewriter_Tests.h"
#include "NintendoSwitch_TypewriterJapanese.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace Typewriter{

namespace{

using Chords = std::vector<std::vector<KeyboardKey>>;


std::string chords_to_string(const Chords& chords){
    std::string ret;
    for (const std::vector<KeyboardKey>& chord : chords){
        ret += ret.empty() ? "" : " ";
        for (size_t c = 0; c < chord.size(); c++){
            char code[8];
            std::snprintf(code, sizeof(code), "%s%02x", c == 0 ? "" : "+", (unsigned)chord[c]);
            ret += code;
        }
    }
    return ret;
}



//
//  A Japanese keyboard: the HID code of a key, and what it types without and with Shift.
//  0x5c is the backslash, 0x01 stands for the yen sign.
//
struct JisKey{
    int hid;
    char plain;
    char shifted;
};
constexpr char YEN = 0x01;
const JisKey JIS_KEYS[] = {
    //  1234567890-^ and the yen key
    {0x1e, '1', '!'}, {0x1f, '2', '"'}, {0x20, '3', '#'}, {0x21, '4', '$'}, {0x22, '5', '%'},
    {0x23, '6', '&'}, {0x24, '7', '\''}, {0x25, '8', '('}, {0x26, '9', ')'}, {0x27, '0', 0},
    {0x2d, '-', '='}, {0x2e, '^', '~'}, {0x89, YEN, '|'},
    //  qwertyuiop@[
    {0x14, 'q', 'Q'}, {0x1a, 'w', 'W'}, {0x08, 'e', 'E'}, {0x15, 'r', 'R'}, {0x17, 't', 'T'},
    {0x1c, 'y', 'Y'}, {0x18, 'u', 'U'}, {0x0c, 'i', 'I'}, {0x12, 'o', 'O'}, {0x13, 'p', 'P'},
    {0x2f, '@', '`'}, {0x30, '[', '{'},
    //  asdfghjkl;:]
    {0x04, 'a', 'A'}, {0x16, 's', 'S'}, {0x07, 'd', 'D'}, {0x09, 'f', 'F'}, {0x0a, 'g', 'G'},
    {0x0b, 'h', 'H'}, {0x0d, 'j', 'J'}, {0x0e, 'k', 'K'}, {0x0f, 'l', 'L'},
    {0x33, ';', '+'}, {0x34, ':', '*'}, {0x32, ']', '}'},
    //  zxcvbnm,./ and the backslash key
    {0x1d, 'z', 'Z'}, {0x1b, 'x', 'X'}, {0x06, 'c', 'C'}, {0x19, 'v', 'V'}, {0x05, 'b', 'B'},
    {0x11, 'n', 'N'}, {0x10, 'm', 'M'},
    {0x36, ',', '<'}, {0x37, '.', '>'}, {0x38, '/', '?'}, {0x87, '\\', '_'},
};

//  0 if the chord is not one character.
char typed_character(const std::vector<KeyboardKey>& chord){
    const bool shift = chord.size() == 2 && chord[0] == KeyboardKey::KEY_LEFT_SHIFT;
    if (chord.empty() || (chord.size() > 1 && !shift)){
        return 0;
    }
    for (const JisKey& key : JIS_KEYS){
        if (key.hid == (int)chord.back()){
            return shift ? key.shifted : key.plain;
        }
    }
    return 0;
}



//
//  An input method: romaji to hiragana.
//
const std::map<std::string, std::string>& ROMAJI_TO_KANA(){
    static const std::map<std::string, std::string> table{
        {"a", "あ"}, {"i", "い"}, {"u", "う"}, {"e", "え"}, {"o", "お"},
        {"ka", "か"}, {"ki", "き"}, {"ku", "く"}, {"ke", "け"}, {"ko", "こ"},
        {"ga", "が"}, {"gi", "ぎ"}, {"gu", "ぐ"}, {"ge", "げ"}, {"go", "ご"},
        {"sa", "さ"}, {"si", "し"}, {"su", "す"}, {"se", "せ"}, {"so", "そ"}, {"shi", "し"},
        {"za", "ざ"}, {"zi", "じ"}, {"zu", "ず"}, {"ze", "ぜ"}, {"zo", "ぞ"}, {"ji", "じ"},
        {"ta", "た"}, {"ti", "ち"}, {"tu", "つ"}, {"te", "て"}, {"to", "と"}, {"chi", "ち"}, {"tsu", "つ"},
        {"da", "だ"}, {"di", "ぢ"}, {"du", "づ"}, {"de", "で"}, {"do", "ど"},
        {"na", "な"}, {"ni", "に"}, {"nu", "ぬ"}, {"ne", "ね"}, {"no", "の"},
        {"ha", "は"}, {"hi", "ひ"}, {"hu", "ふ"}, {"he", "へ"}, {"ho", "ほ"}, {"fu", "ふ"},
        {"ba", "ば"}, {"bi", "び"}, {"bu", "ぶ"}, {"be", "べ"}, {"bo", "ぼ"},
        {"pa", "ぱ"}, {"pi", "ぴ"}, {"pu", "ぷ"}, {"pe", "ぺ"}, {"po", "ぽ"},
        {"ma", "ま"}, {"mi", "み"}, {"mu", "む"}, {"me", "め"}, {"mo", "も"},
        {"ya", "や"}, {"yu", "ゆ"}, {"yo", "よ"},
        {"ra", "ら"}, {"ri", "り"}, {"ru", "る"}, {"re", "れ"}, {"ro", "ろ"},
        {"wa", "わ"}, {"wi", "うぃ"}, {"we", "うぇ"}, {"wo", "を"},
        {"nn", "ん"}, {"xn", "ん"},
        {"vu", "ゔ"}, {"va", "ゔぁ"}, {"vi", "ゔぃ"}, {"ve", "ゔぇ"}, {"vo", "ゔぉ"},
        {"fa", "ふぁ"}, {"fi", "ふぃ"}, {"fe", "ふぇ"}, {"fo", "ふぉ"},
        {"kya", "きゃ"}, {"kyu", "きゅ"}, {"kyo", "きょ"}, {"gya", "ぎゃ"}, {"gyu", "ぎゅ"}, {"gyo", "ぎょ"},
        {"sya", "しゃ"}, {"syu", "しゅ"}, {"sye", "しぇ"}, {"syo", "しょ"},
        {"zya", "じゃ"}, {"zyu", "じゅ"}, {"zye", "じぇ"}, {"zyo", "じょ"},
        {"tya", "ちゃ"}, {"tyu", "ちゅ"}, {"tye", "ちぇ"}, {"tyo", "ちょ"},
        {"dya", "ぢゃ"}, {"dyu", "ぢゅ"}, {"dyo", "ぢょ"}, {"nya", "にゃ"}, {"nyu", "にゅ"}, {"nyo", "にょ"},
        {"hya", "ひゃ"}, {"hyu", "ひゅ"}, {"hyo", "ひょ"}, {"bya", "びゃ"}, {"byu", "びゅ"}, {"byo", "びょ"},
        {"pya", "ぴゃ"}, {"pyu", "ぴゅ"}, {"pyo", "ぴょ"}, {"mya", "みゃ"}, {"myu", "みゅ"}, {"myo", "みょ"},
        {"rya", "りゃ"}, {"ryu", "りゅ"}, {"ryo", "りょ"},
        {"xa", "ぁ"}, {"xi", "ぃ"}, {"xu", "ぅ"}, {"xe", "ぇ"}, {"xo", "ぉ"},
        {"xya", "ゃ"}, {"xyu", "ゅ"}, {"xyo", "ょ"}, {"xwa", "ゎ"}, {"xtu", "っ"},
        {"-", "ー"}, {",", "、"}, {".", "。"}, {"/", "・"}, {"[", "「"}, {"]", "」"}, {"~", "〜"},
    };
    return table;
}

std::u32string to_katakana(std::u32string text){
    for (char32_t& ch : text){
        if (0x3041 <= ch && ch <= 0x3096){
            ch += 0x60;
        }
    }
    return text;
}


//  Reads key presses as a text field with this input method would. Anything that would
//  go wrong there (a letter that stays behind, a Space that converts) ends up in error().
class InputMethod{
public:
    //  With "converts" off, kana go into the field at once.
    InputMethod(bool converts)
        : m_converts(converts)
    {}

    void press(const std::vector<KeyboardKey>& chord){
        const KeyboardKey key = chord.back();
        switch (key){
        case KeyboardKey::KEY_ENTER:
            flush();
            m_field += m_piece.empty() ? U"\n" : m_piece;
            m_piece.clear();
            return;
        case KeyboardKey::KEY_SPACE:
        case KeyboardKey::KEY_TAB:
            flush();
            if (!m_piece.empty()){
                m_error += "Space or Tab before the kana were confirmed. ";
            }
            m_field += key == KeyboardKey::KEY_SPACE ? U' ' : U'\t';
            return;
        case KeyboardKey::KEY_F7:
            flush();
            if (m_piece.empty()){
                m_error += "F7 without kana to change. ";
            }
            m_piece = to_katakana(m_piece);
            return;
        case KeyboardKey::KEY_GRAVE:
        case KeyboardKey::KEY_INTERNATIONAL2:
            flush();
            if (!m_piece.empty()){
                m_error += "Another mode before the kana were confirmed. ";
            }
            if (key == KeyboardKey::KEY_GRAVE){
                m_latin = !m_latin;
            }else{
                m_katakana = chord.size() == 2;
            }
            return;
        default:
            break;
        }

        const char ch = typed_character(chord);
        if (ch == 0){
            m_error += "A key that types nothing: " + chords_to_string({chord}) + ". ";
        }else if (m_latin){
            m_field += ch == YEN ? U'\u00a5' : (char32_t)ch;
        }else{
            type(ch);
        }
    }

    //  The text in the field.
    std::u32string finish(){
        flush();
        if (!m_piece.empty()){
            m_error += "The last kana were not confirmed. ";
        }
        if (m_latin || m_katakana){
            m_error += "Not back in hiragana mode. ";
        }
        return m_field;
    }
    const std::string& error() const{
        return m_error;
    }

private:
    static bool is_consonant(char ch){
        return 'a' <= ch && ch <= 'z' && std::string("aiueo").find(ch) == std::string::npos;
    }

    void add(const std::string& kana){
        std::u32string text = utf8_to_utf32(kana);
        text = m_katakana ? to_katakana(text) : text;
        (m_converts ? m_piece : m_field) += text;
    }

    void type(char ch){
        m_romaji += ch;
        while (!m_romaji.empty()){
            const auto& table = ROMAJI_TO_KANA();
            const auto iter = table.lower_bound(m_romaji);
            if (iter != table.end() && iter->first == m_romaji){
                add(iter->second);
                m_romaji.clear();
                return;
            }
            if (iter != table.end() && iter->first.starts_with(m_romaji)){
                return;     //  More to come.
            }
            if (m_romaji.size() >= 2 && m_romaji[0] == 'n' && is_consonant(m_romaji[1])){
                add("ん");
            }else if (m_romaji.size() >= 2 && m_romaji[0] == m_romaji[1] && is_consonant(m_romaji[0])){
                add("っ");
            }else if (m_romaji.size() == 1 && !is_consonant(ch) && (ch < 'A' || ch > 'Z')){
                add(ch == YEN ? "\u00a5" : std::string(1, ch));
            }else{
                m_error += "A letter that is no romaji: " + m_romaji + ". ";
            }
            m_romaji.erase(m_romaji.begin());
        }
    }

    //  At the end of a word. A single n would do in some input methods, but not in all.
    void flush(){
        if (!m_romaji.empty()){
            m_error += "Romaji without an end: " + m_romaji + ". ";
            m_romaji.clear();
        }
    }

private:
    const bool m_converts;
    bool m_latin = false;
    bool m_katakana = false;
    std::string m_romaji;
    std::u32string m_piece;
    std::u32string m_field;
    std::string m_error;
};



//  Empty if the keys for "text" give "expected" in a text field.
std::string check_round_trip(
    const std::string& text, const std::string& expected,
    const JapaneseTypingOptions& options
){
    Chords chords;
    try{
        chords = japanese_kana_to_key_chords(text, options);
    }catch (OperationFailedException& e){
        return "Refused: " + text + ": " + e.message();
    }
    InputMethod field(options.confirm || options.katakana == JapaneseKatakana::F7);
    for (const std::vector<KeyboardKey>& chord : chords){
        field.press(chord);
    }
    const std::string screen = utf32_to_str(field.finish());
    if (!field.error().empty() || screen != expected){
        return text + " became " + screen + " with the keys " + chords_to_string(chords) + ". " + field.error();
    }
    return "";
}


JapaneseTypingOptions with(
    JapaneseKatakana katakana, JapaneseLatin latin = JapaneseLatin::STOP, bool confirm = true
){
    JapaneseTypingOptions options;
    options.katakana = katakana;
    options.latin = latin;
    options.confirm = confirm;
    return options;
}



class Test_TypewriterJapanese : public UnitTest{
public:
    Test_TypewriterJapanese(const std::string& name)
        : UnitTest("NintendoSwitch::Typewriter::Japanese - " + name)
    {}
};


//  The romaji: written as the characters of the keys, with \n for Enter.
class Test_Romaji : public Test_TypewriterJapanese{
public:
    Test_Romaji(std::string text, std::string keys)
        : Test_TypewriterJapanese("Romaji of " + text)
        , m_text(std::move(text))
        , m_keys(std::move(keys))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string keys;
        for (const std::vector<KeyboardKey>& chord : japanese_kana_to_key_chords(m_text, with(JapaneseKatakana::SAME_KEYS))){
            const char ch = typed_character(chord);
            keys += ch != 0 ? ch : chord.back() == KeyboardKey::KEY_ENTER ? '\n' : chord.back() == KeyboardKey::KEY_SPACE ? ' ' : '?';
        }
        return keys == m_keys ? UnitTestResult(true) : UnitTestResult("The keys are: " + keys);
    }
private:
    std::string m_text;
    std::string m_keys;
};


class Test_Chords : public Test_TypewriterJapanese{
public:
    Test_Chords(std::string name, std::string text, JapaneseTypingOptions options, Chords expected)
        : Test_TypewriterJapanese("Keys: " + name)
        , m_text(std::move(text))
        , m_options(options)
        , m_expected(std::move(expected))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const Chords chords = japanese_kana_to_key_chords(m_text, m_options);
        return chords == m_expected
            ? UnitTestResult(true)
            : UnitTestResult("The keys are: " + chords_to_string(chords));
    }
private:
    std::string m_text;
    JapaneseTypingOptions m_options;
    Chords m_expected;
};


class Test_RoundTrip : public Test_TypewriterJapanese{
public:
    Test_RoundTrip(std::string text, std::string expected, JapaneseTypingOptions options)
        : Test_TypewriterJapanese("Read back: " + text + way_of(options))
        , m_text(std::move(text))
        , m_expected(std::move(expected))
        , m_options(options)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::string error = check_round_trip(m_text, m_expected, m_options);
        return error.empty() ? UnitTestResult(true) : UnitTestResult(error);
    }
private:
    static std::string way_of(const JapaneseTypingOptions& options){
        switch (options.katakana){
        case JapaneseKatakana::F7:          return " (F7)";
        case JapaneseKatakana::KANA_KEY:    return " (Katakana key)";
        default:                            return "";
        }
    }

private:
    std::string m_text;
    std::string m_expected;
    JapaneseTypingOptions m_options;
};


//  The message has to have every one of these pieces.
class Test_Refused : public Test_TypewriterJapanese{
public:
    Test_Refused(std::string name, std::string text, bool kana, JapaneseTypingOptions options, std::vector<std::string> pieces)
        : Test_TypewriterJapanese("Refused: " + name)
        , m_text(std::move(text))
        , m_kana(kana)
        , m_options(options)
        , m_pieces(std::move(pieces))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        try{
            m_kana ? japanese_kana_to_key_chords(m_text, m_options) : japanese_latin_to_key_chords(m_text);
        }catch (OperationFailedException& e){
            for (const std::string& piece : m_pieces){
                if (e.message().find(piece) == std::string::npos){
                    return UnitTestResult("\"" + piece + "\" is not in the message: " + e.message());
                }
            }
            return UnitTestResult(true);
        }
        return UnitTestResult("Expected an error, but the text converted fine.");
    }
private:
    std::string m_text;
    bool m_kana;
    JapaneseTypingOptions m_options;
    std::vector<std::string> m_pieces;
};


//  Every character of both blocks is typed right or named as impossible, and the
//  impossible ones are those of this list and no others.
class Test_AllKana : public Test_TypewriterJapanese{
public:
    Test_AllKana()
        : Test_TypewriterJapanese("Every kana")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::u32string refused_kana =
            U"\u3040\u3097\u3098\u3099\u309a"           //  Not assigned, loose voiced marks
            U"\u3090\u3091\u3095\u3096"                 //  Old wi and we, small ka and ke
            U"\u309b\u309c\u309d\u309e\u309f"           //  Voiced marks, repetition marks, yori
            U"\u30a0\u30f0\u30f1\u30f5\u30f6"           //  Double hyphen, and the same as above
            U"\u30f7\u30f8\u30f9\u30fa"                 //  Voiced wa, wi, we, wo
            U"\u30fd\u30fe\u30ff";                      //  Repetition marks, koto
        size_t typed = 0;
        for (char32_t ch = 0x3040; ch <= 0x30ff; ch++){
            const std::string text = utf32_to_str(std::u32string(1, ch));
            const bool refused = refused_kana.find(ch) != std::u32string::npos;
            try{
                japanese_kana_to_key_chords(text, with(JapaneseKatakana::F7));
                if (refused){
                    return UnitTestResult("Typed, but it has no key: " + text);
                }
            }catch (OperationFailedException& e){
                char code[16];
                std::snprintf(code, sizeof(code), "U+%04X", (unsigned)ch);
                if (!refused || e.message().find(code) == std::string::npos){
                    return UnitTestResult("Refused: " + text + ": " + e.message());
                }
                continue;
            }
            typed++;
            const std::string error = check_round_trip(text, text, with(JapaneseKatakana::F7));
            if (!error.empty()){
                return UnitTestResult(error);
            }
        }
        return typed == 192 - refused_kana.size()
            ? UnitTestResult(true)
            : UnitTestResult("Typed " + std::to_string(typed) + " characters.");
    }
};


//  Romaji is only ambiguous between neighbors: every pair of hiragana, and every pair
//  with n, a small tsu, both or a long mark between them.
class Test_AllPairs : public Test_TypewriterJapanese{
public:
    Test_AllPairs()
        : Test_TypewriterJapanese("Every pair of kana")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::vector<std::string> kana;
        for (char32_t ch = 0x3041; ch <= 0x3094; ch++){
            if (ch != 0x3090 && ch != 0x3091){
                kana.emplace_back(utf32_to_str(std::u32string(1, ch)));
            }
        }
        for (const std::string between : {"", "ん", "っ", "んっ", "っん", "ー"}){
            for (const std::string& first : kana){
                for (const std::string& second : kana){
                    const std::string text = first + between + second;
                    const std::string error = check_round_trip(text, text, JapaneseTypingOptions());
                    if (!error.empty()){
                        return UnitTestResult(error);
                    }
                }
            }
        }
        return UnitTestResult(true);
    }
};


//  All of ASCII on the Japanese keyboard, the full-width forms and the yen sign.
class Test_JisKeys : public Test_TypewriterJapanese{
public:
    Test_JisKeys()
        : Test_TypewriterJapanese("Letters and signs of the JIS keyboard")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (char32_t ch = 0x21; ch <= 0x7e; ch++){
            for (const char32_t form : {ch, (char32_t)(ch - 0x21 + 0xff01)}){
                if (form == 0xff5e){
                    continue;   //  The wave dash of Japanese text.
                }
                const std::string text = utf32_to_str(std::u32string(1, form));
                const Chords chords = japanese_latin_to_key_chords(text);
                if (chords.size() != 1 || typed_character(chords[0]) != (char)ch){
                    return UnitTestResult("Wrong key for " + text + ": " + chords_to_string(chords));
                }
            }
        }
        const Chords expected{
            {KeyboardKey::KEY_LEFT_SHIFT, KeyboardKey::KEY_R},
            {KeyboardKey::KEY_LEFT_BRACE},
            {KeyboardKey::KEY_TAB},
            {KeyboardKey::KEY_INTERNATIONAL3},
            {KeyboardKey::KEY_5},
            {KeyboardKey::KEY_SPACE},
            {KeyboardKey::KEY_ENTER},
            {KeyboardKey::KEY_LEFT_SHIFT, KeyboardKey::KEY_INTERNATIONAL1},
        };
        const Chords chords = japanese_latin_to_key_chords("R@\t\u00a55 \r\n_");
        return chords == expected
            ? UnitTestResult(true)
            : UnitTestResult("The keys are: " + chords_to_string(chords));
    }
};


//  What has to be pressed alone.
class Test_Commands : public Test_TypewriterJapanese{
public:
    Test_Commands()
        : Test_TypewriterJapanese("Keys that are pressed alone")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string commands;
        for (const std::vector<KeyboardKey>& chord : japanese_kana_to_key_chords(
            "あア aい\t`", with(JapaneseKatakana::KANA_KEY, JapaneseLatin::ZENKAKU_HANKAKU)
        )){
            commands += is_japanese_command(chord) ? '1' : '0';
        }
        //  a, Enter, Shift + Katakana, a, Enter, Katakana, Space, Zenkaku, a, Zenkaku, i, Enter, Tab, `, Enter
        return commands == "011011110101101" ? UnitTestResult(true) : UnitTestResult("They are: " + commands);
    }
};



}



void add_tests_TypewriterJapanese(UnitTestDatabase& database){
    using K = KeyboardKey;
    const JapaneseTypingOptions defaults;

    //
    //  The spelling, with Enter (\n) after each piece.
    //
    database.add<Test_Romaji>("あいうえお", "aiueo\n");
    database.add<Test_Romaji>("さしすせそ", "sasisuseso\n");
    database.add<Test_Romaji>("たちつてと", "tatituteto\n");
    database.add<Test_Romaji>("がざだばぱ", "gazadabapa\n");
    database.add<Test_Romaji>("じぢずづ", "zidizudu\n");
    database.add<Test_Romaji>("らーめん", "ra-menn\n");
    database.add<Test_Romaji>("きゃしゅちょ", "kyasyutyo\n");
    database.add<Test_Romaji>("きって", "kitte\n");
    database.add<Test_Romaji>("まっちゃ", "mattya\n");
    database.add<Test_Romaji>("あっ", "axtu\n");
    database.add<Test_Romaji>("あっあ", "axtua\n");
    database.add<Test_Romaji>("っな", "xtuna\n");
    database.add<Test_Romaji>("っっか", "xtukka\n");
    database.add<Test_Romaji>("こんばんは", "konbanha\n");
    database.add<Test_Romaji>("んか", "nka\n");
    database.add<Test_Romaji>("んあ", "nna\n");
    database.add<Test_Romaji>("んな", "nnna\n");
    database.add<Test_Romaji>("んや", "nnya\n");
    database.add<Test_Romaji>("んん", "nnnn\n");
    database.add<Test_Romaji>("んっか", "nkka\n");
    database.add<Test_Romaji>("にゃ", "nya\n");
    database.add<Test_Romaji>("ティ", "texi\n");
    database.add<Test_Romaji>("ディ", "dexi\n");
    database.add<Test_Romaji>("ファフィフフェフォ", "fafihufefo\n");
    database.add<Test_Romaji>("ヴァヴィヴヴェヴォ", "vavivuvevo\n");
    database.add<Test_Romaji>("ウィウェ", "uxiuxe\n");
    database.add<Test_Romaji>("シェジェチェ", "syezyetye\n");
    database.add<Test_Romaji>("ッフィ", "ffi\n");
    database.add<Test_Romaji>("キュウコン", "kyuukonn\n");
    database.add<Test_Romaji>("「はい。いいえ、」・", "[hai.iie,]/\n");
    database.add<Test_Romaji>("これ〜！？", "kore~!?\n");
    database.add<Test_Romaji>("あ い　う", "a\n i\n u\n");
    database.add<Test_Romaji>("あ\r\nい", "a\n\ni\n");
    database.add<Test_Romaji>("あかイロあお", "aka\niro\nao\n");
    database.add<Test_Romaji>("１２３ばん", "123bann\n");

    //
    //  The keys around the kana.
    //
    database.add<Test_Chords>(
        "hiragana", "かっ", defaults,
        Chords{{K::KEY_K}, {K::KEY_A}, {K::KEY_X}, {K::KEY_T}, {K::KEY_U}, {K::KEY_ENTER}}
    );
    database.add<Test_Chords>(
        "no Enter in a field without conversion", "か！",
        with(JapaneseKatakana::STOP, JapaneseLatin::STOP, false),
        Chords{{K::KEY_K}, {K::KEY_A}, {K::KEY_LEFT_SHIFT, K::KEY_1}}
    );
    database.add<Test_Chords>(
        "F7", "アあ", with(JapaneseKatakana::F7),
        Chords{{K::KEY_A}, {K::KEY_F7}, {K::KEY_ENTER}, {K::KEY_A}, {K::KEY_ENTER}}
    );
    database.add<Test_Chords>(
        "the Katakana key", "アあ", with(JapaneseKatakana::KANA_KEY),
        Chords{
            {K::KEY_LEFT_SHIFT, K::KEY_INTERNATIONAL2}, {K::KEY_A}, {K::KEY_ENTER}, {K::KEY_INTERNATIONAL2},
            {K::KEY_A}, {K::KEY_ENTER}
        }
    );
    database.add<Test_Chords>(
        "the Zenkaku key", "あa1い",
        with(JapaneseKatakana::STOP, JapaneseLatin::ZENKAKU_HANKAKU),
        Chords{
            {K::KEY_A}, {K::KEY_ENTER}, {K::KEY_GRAVE}, {K::KEY_A}, {K::KEY_1}, {K::KEY_GRAVE},
            {K::KEY_I}, {K::KEY_ENTER}
        }
    );
    database.add<Test_Chords>(
        "the signs of the Japanese keyboard", "「」〜＠：；￥", defaults,
        Chords{
            {K::KEY_RIGHT_BRACE}, {K::KEY_HASHTILDE}, {K::KEY_LEFT_SHIFT, K::KEY_EQUAL},
            {K::KEY_LEFT_BRACE}, {K::KEY_APOSTROPHE}, {K::KEY_SEMICOLON}, {K::KEY_INTERNATIONAL3},
            {K::KEY_ENTER}
        }
    );
    database.add<Test_Chords>("nothing", "", defaults, Chords{});

    //
    //  Read back by an input method.
    //
    database.add<Test_AllKana>();
    database.add<Test_AllPairs>();
    for (const JapaneseKatakana katakana : {JapaneseKatakana::F7, JapaneseKatakana::KANA_KEY}){
        for (const std::string text : {
            "ピカチュウ", "ニャオハ", "ホゲータ", "クワッス", "フォッコ", "ヴィヴィヨン", "ポリゴン2",
            "ウッウ", "ミュウツー", "ジガルデ", "ディアルガ", "ヌオー", "キャタピー", "ガブリアス",
            "カプ・コケコ", "ンジャメナ", "ッ", "ピカチュウとイーブイ!", "「ゲット」した。",
        }){
            database.add<Test_RoundTrip>(text, text, with(katakana));
        }
        database.add<Test_RoundTrip>(
            "Lv.5のピカチュウ (A-B) です\nOK？", "Lv.5のピカチュウ (A-B) です\nOK?",
            with(katakana, JapaneseLatin::ZENKAKU_HANKAKU)
        );
    }
    database.add<Test_RoundTrip>(
        "いえのピカチュウ a", "いえのピカチュウ a",
        with(JapaneseKatakana::KANA_KEY, JapaneseLatin::ZENKAKU_HANKAKU, false)
    );

    //  Loose voiced marks (NFD) and half-width katakana.
    database.add<Test_RoundTrip>("か\u3099き\u3099は\u309aう\u3099", "がぎぱゔ", defaults);
    database.add<Test_RoundTrip>("ハ\u3099ウ\u3099ツ\u3099ホ\u309a", "バヴヅポ", with(JapaneseKatakana::F7));
    database.add<Test_RoundTrip>("ﾋﾟｶﾁｭｳ｡ｶﾞｰ･ｦ", "ピカチュウ。ガー・ヲ", with(JapaneseKatakana::F7));

    database.add<Test_JisKeys>();
    database.add<Test_Commands>();

    //
    //  Refused, before anything is typed.
    //
    database.add<Test_Refused>(
        "kanji", "あ漢字々", true, defaults,
        std::vector<std::string>{"nothing was typed", "Kanji", "\"漢\" (U+6F22)", "\"字\" (U+5B57)", "\"々\" (U+3005)"}
    );
    database.add<Test_Refused>(
        "an emoji", "あ\U0001f600", true, defaults,
        std::vector<std::string>{"No key for: \"\U0001f600\" (U+1F600)"}
    );
    database.add<Test_Refused>(
        "a kana that the tables do not agree on", "ヶゐ", true, with(JapaneseKatakana::F7),
        std::vector<std::string>{"\"ヶ\" (U+30F6)", "\"ゐ\" (U+3090)"}
    );
    database.add<Test_Refused>(
        "a loose voiced mark", "あ\u3099", true, defaults,
        std::vector<std::string>{"No key for: U+3099"}
    );
    database.add<Test_Refused>(
        "broken UTF-8", "あ\xe3\x81", true, defaults,
        std::vector<std::string>{"No key for: U+FFFD"}
    );
    database.add<Test_Refused>(
        "katakana without a choice", "あピカ", true, defaults,
        std::vector<std::string>{"\"ピ\" (U+30D4)", "the option \"Katakana\""}
    );
    database.add<Test_Refused>(
        "letters without a choice", "あA-1", true, defaults,
        std::vector<std::string>{"\"A\" (U+0041), \"-\" (U+002D). ", "the option \"Letters between kana\""}
    );
    database.add<Test_Refused>(
        "more than a few", "一二三四五六七八九十", true, defaults,
        std::vector<std::string>{"\"八\" (U+516B) and 2 more."}
    );
    database.add<Test_Refused>(
        "a lone carriage return", "あ\rい", true, defaults,
        std::vector<std::string>{"must be CRLF"}
    );
    database.add<Test_Refused>(
        "kana on the layout for letters", "aかー", false, defaults,
        std::vector<std::string>{"\"か\" (U+304B), \"ー\" (U+30FC)", "layout for kana"}
    );
    database.add<Test_Refused>(
        "kanji on the layout for letters", "a漢\u00e9", false, defaults,
        std::vector<std::string>{"\"漢\" (U+6F22)", "No key for: \"\u00e9\" (U+00E9)"}
    );
}




}
}
}
