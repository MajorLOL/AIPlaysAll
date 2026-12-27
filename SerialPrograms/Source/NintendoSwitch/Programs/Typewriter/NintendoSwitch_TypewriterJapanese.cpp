/*  Typewriter Japanese
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <cstdio>
#include <iterator>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Strings/Unicode.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "NintendoSwitch_TypewriterJapanese.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace Typewriter{

namespace{

using Chord = std::vector<KeyboardKey>;


//
//  The kana
//

constexpr char32_t HIRAGANA_FIRST       = 0x3041;   //  Small a
constexpr char32_t HIRAGANA_LAST        = 0x3096;   //  Small ke
constexpr char32_t KATAKANA_FIRST       = 0x30a1;
constexpr char32_t KATAKANA_LAST        = 0x30f6;
constexpr char32_t KATAKANA_OFFSET      = KATAKANA_FIRST - HIRAGANA_FIRST;

constexpr char32_t HIRAGANA_SMALL_TSU   = 0x3063;
constexpr char32_t HIRAGANA_HU          = 0x3075;
constexpr char32_t HIRAGANA_N           = 0x3093;
constexpr char32_t HIRAGANA_VU          = 0x3094;

constexpr char32_t COMBINING_DAKUTEN    = 0x3099;
constexpr char32_t COMBINING_HANDAKUTEN = 0x309a;

constexpr char32_t HALF_WIDTH_FIRST     = 0xff61;
constexpr char32_t HALF_WIDTH_LAST      = 0xff9f;

constexpr char32_t IDEOGRAPHIC_SPACE    = 0x3000;
constexpr char32_t IDEOGRAPHIC_COMMA    = 0x3001;
constexpr char32_t IDEOGRAPHIC_STOP     = 0x3002;
constexpr char32_t LEFT_CORNER_BRACKET  = 0x300c;
constexpr char32_t RIGHT_CORNER_BRACKET = 0x300d;
constexpr char32_t WAVE_DASH            = 0x301c;
constexpr char32_t MIDDLE_DOT           = 0x30fb;
constexpr char32_t LONG_MARK            = 0x30fc;
constexpr char32_t YEN_SIGN             = 0x00a5;
constexpr char32_t REPLACEMENT          = 0xfffd;


//  U+3041 to U+3096, in the order of Unicode. The katakana are the same, 0x60 further.
//  "-" = refused: Mozc writes the old wi and we as "wyi" and "wye" and the small ka
//  and ke as "xka" and "xke", but OpenWnn knows none of the four.
const char* const ROMAJI[] = {
    "xa", "a", "xi", "i", "xu", "u", "xe", "e", "xo", "o",
    "ka", "ga", "ki", "gi", "ku", "gu", "ke", "ge", "ko", "go",
    "sa", "za", "si", "zi", "su", "zu", "se", "ze", "so", "zo",
    "ta", "da", "ti", "di", "xtu", "tu", "du", "te", "de", "to", "do",
    "na", "ni", "nu", "ne", "no",
    "ha", "ba", "pa", "hi", "bi", "pi", "hu", "bu", "pu", "he", "be", "pe", "ho", "bo", "po",
    "ma", "mi", "mu", "me", "mo",
    "xya", "ya", "xyu", "yu", "xyo", "yo",
    "ra", "ri", "ru", "re", "ro",
    "xwa", "wa", "-", "-", "wo", "nn",
    "vu", "-", "-",
};
static_assert(std::size(ROMAJI) == HIRAGANA_LAST - HIRAGANA_FIRST + 1);

bool is_hiragana(char32_t ch){
    return HIRAGANA_FIRST <= ch && ch <= HIRAGANA_LAST;
}
bool is_katakana(char32_t ch){
    return KATAKANA_FIRST <= ch && ch <= KATAKANA_LAST;
}
char32_t to_hiragana(char32_t ch){
    return is_katakana(ch) ? ch - KATAKANA_OFFSET : ch;
}
std::string romaji_of(char32_t hiragana){
    return ROMAJI[hiragana - HIRAGANA_FIRST];
}
bool has_romaji(char32_t kana){
    return (is_hiragana(kana) || is_katakana(kana)) && romaji_of(to_hiragana(kana)) != "-";
}

//  The romaji of a kana with the small kana after it, "" if they are typed one by one.
//  Only the common ones: the others (te + small i) are typed as the kana and then the
//  small kana ("te", "xi"), which every table reads.
std::string romaji_of_pair(char32_t hiragana, char32_t small_kana){
    const std::string first = romaji_of(hiragana);
    const std::string second = romaji_of(small_kana);

    //  kya, syu, tyo...
    const bool i_row = first.size() == 2 && first[1] == 'i' && first[0] != 'x';
    if (i_row && second.size() == 3 && second[0] == 'x' && second[1] == 'y'){
        return first.substr(0, 1) + second.substr(1);
    }
    if (second.size() != 2 || second[0] != 'x'){
        return "";
    }

    //  sye, zye, tye
    if (second == "xe" && (first == "si" || first == "zi" || first == "ti")){
        return first.substr(0, 1) + "ye";
    }

    //  fa, fi, fe, fo and va, vi, ve, vo
    if (second != "xu" && hiragana == HIRAGANA_HU){
        return "f" + second.substr(1);
    }
    if (second != "xu" && hiragana == HIRAGANA_VU){
        return "v" + second.substr(1);
    }
    return "";
}

//  The key for a Japanese sign in kana mode, 0 if it has none.
char kana_sign_key(char32_t ch){
    switch (ch){
    case LONG_MARK:             return '-';
    case IDEOGRAPHIC_COMMA:     return ',';
    case IDEOGRAPHIC_STOP:      return '.';
    case MIDDLE_DOT:            return '/';
    case LEFT_CORNER_BRACKET:   return '[';
    case RIGHT_CORNER_BRACKET:  return ']';
    case WAVE_DASH:             return '~';
    default:                    return 0;
    }
}

//  The consonants that are doubled for a small tsu, and after which a single n before
//  them is the n without a vowel. Not n and the vowels: "nna" and "na" are other kana.
//  Not y: "nya" is another kana.
bool is_safe_consonant(char32_t ch){
    return std::u32string(U"kgsztdhbpfvmrw").find(ch) != std::u32string::npos;
}

//  What to type for a piece of text in kana mode: kana, their signs, digits and other
//  signs. From the back to the front, because n and the small tsu depend on what follows.
std::u32string to_romaji(const std::u32string& text){
    std::u32string ret;
    auto prepend = [&ret](const std::string& romaji){
        ret.insert(ret.begin(), romaji.begin(), romaji.end());
    };

    size_t c = text.size();
    while (c > 0){
        c--;
        const char32_t ch = to_hiragana(text[c]);
        if (!is_hiragana(ch)){
            const char key = kana_sign_key(ch);
            ret.insert(ret.begin(), key != 0 ? (char32_t)key : ch);
            continue;
        }

        const bool before_consonant = !ret.empty() && is_safe_consonant(ret[0]);
        if (ch == HIRAGANA_SMALL_TSU){
            //  Two in a row: only the last one is a doubled consonant ("www" is no kana).
            const bool another = c + 1 < text.size() && to_hiragana(text[c + 1]) == HIRAGANA_SMALL_TSU;
            prepend(before_consonant && !another ? std::string(1, (char)ret[0]) : romaji_of(ch));
            continue;
        }
        if (ch == HIRAGANA_N){
            prepend(before_consonant ? "n" : "nn");
            continue;
        }

        if (c > 0){
            const char32_t previous = to_hiragana(text[c - 1]);
            const std::string pair = is_hiragana(previous) ? romaji_of_pair(previous, ch) : "";
            if (!pair.empty()){
                prepend(pair);
                c--;
                continue;
            }
        }
        prepend(romaji_of(ch));
    }
    return ret;
}



//
//  The text
//

//  U+FF61 to U+FF9F, the half-width forms, as ordinary characters.
const char32_t HALF_WIDTH[] = {
    0x3002, 0x300c, 0x300d, 0x3001, 0x30fb, 0x30f2, 0x30a1,                         //  Signs, wo, small a
    0x30a3, 0x30a5, 0x30a7, 0x30a9, 0x30e3, 0x30e5, 0x30e7, 0x30c3, 0x30fc,         //  Small ones, long mark
    0x30a2, 0x30a4, 0x30a6, 0x30a8, 0x30aa, 0x30ab, 0x30ad, 0x30af, 0x30b1, 0x30b3, //  a, ka
    0x30b5, 0x30b7, 0x30b9, 0x30bb, 0x30bd, 0x30bf, 0x30c1, 0x30c4, 0x30c6, 0x30c8, //  sa, ta
    0x30ca, 0x30cb, 0x30cc, 0x30cd, 0x30ce, 0x30cf, 0x30d2, 0x30d5, 0x30d8, 0x30db, //  na, ha
    0x30de, 0x30df, 0x30e0, 0x30e1, 0x30e2, 0x30e4, 0x30e6, 0x30e8,                 //  ma, ya
    0x30e9, 0x30ea, 0x30eb, 0x30ec, 0x30ed, 0x30ef, 0x30f3,                         //  ra, wa, n
    COMBINING_DAKUTEN, COMBINING_HANDAKUTEN,
};
static_assert(std::size(HALF_WIDTH) == HALF_WIDTH_LAST - HALF_WIDTH_FIRST + 1);

//  The kana with a voiced mark, 0 if there is no such kana.
char32_t voiced(char32_t kana, char32_t mark){
    const char32_t offset = is_katakana(kana) ? KATAKANA_OFFSET : 0;
    const char32_t ch = kana - offset;
    if (!is_hiragana(ch)){
        return 0;
    }
    const std::string romaji = romaji_of(ch);
    if (romaji.size() != 2){
        return mark == COMBINING_DAKUTEN && romaji == "u" ? HIRAGANA_VU + offset : 0;
    }
    //  In Unicode ka is followed by ga, and ha by ba and pa.
    if (romaji[0] == 'h'){
        return kana + (mark == COMBINING_DAKUTEN ? 1 : 2);
    }
    const bool has_voice = romaji[0] == 'k' || romaji[0] == 's' || romaji[0] == 't';
    return mark == COMBINING_DAKUTEN && has_voice ? kana + 1 : 0;
}

//  One way to write each character: see the header.
std::u32string normalize(const std::string& text){
    std::u32string ret;
    for (char32_t ch : utf8_to_utf32(text)){
        if (HALF_WIDTH_FIRST <= ch && ch <= HALF_WIDTH_LAST){
            ch = HALF_WIDTH[ch - HALF_WIDTH_FIRST];
        }else if (ch == 0xff5e){
            ch = WAVE_DASH;
        }else if (0xff01 <= ch && ch < 0xff5e){
            ch = ch - 0xff01 + '!';
        }else if (ch == 0xffe5){
            ch = YEN_SIGN;
        }else if (ch == IDEOGRAPHIC_SPACE){
            ch = ' ';
        }

        if ((ch == COMBINING_DAKUTEN || ch == COMBINING_HANDAKUTEN) && !ret.empty()){
            const char32_t joined = voiced(ret.back(), ch);
            if (joined != 0){
                ret.back() = joined;
                continue;
            }
        }
        ret += ch;
    }
    return ret;
}

bool is_ascii(char32_t ch){
    return 0x20 <= ch && ch <= 0x7e;
}
bool is_letter(char32_t ch){
    return ('a' <= ch && ch <= 'z') || ('A' <= ch && ch <= 'Z');
}
//  ASCII that comes out as something else in kana mode.
bool needs_latin_mode(char32_t ch){
    return is_letter(ch) || std::u32string(U"-,./[]~").find(ch) != std::u32string::npos;
}
bool is_kanji(char32_t ch){
    return (0x3005 <= ch && ch <= 0x3007)
        || (0x3400 <= ch && ch <= 0x4dbf)
        || (0x4e00 <= ch && ch <= 0x9fff)
        || (0xf900 <= ch && ch <= 0xfaff)
        || (0x20000 <= ch && ch <= 0x3ffff);
}



//
//  What cannot be typed
//

//  Names the characters of a message once each, in the order of the text.
class CharacterList{
public:
    void add(char32_t ch){
        if (m_seen.find(ch) != std::u32string::npos){
            return;
        }
        m_seen += ch;
        if (m_seen.size() > MAX_NAMED){
            return;
        }
        if (!m_names.empty()){
            m_names += ", ";
        }
        char code[16];
        std::snprintf(code, sizeof(code), "U+%04X", (unsigned)ch);
        if (ch < 0x20 || ch == 0x7f || ch == COMBINING_DAKUTEN || ch == COMBINING_HANDAKUTEN || ch == REPLACEMENT){
            m_names += code;
        }else{
            m_names += "\"" + utf32_to_str(std::u32string(1, ch)) + "\" (" + code + ")";
        }
    }
    bool empty() const{
        return m_seen.empty();
    }
    std::string str() const{
        return m_seen.size() > MAX_NAMED
            ? m_names + " and " + std::to_string(m_seen.size() - MAX_NAMED) + " more"
            : m_names;
    }

private:
    static constexpr size_t MAX_NAMED = 8;
    std::u32string m_seen;
    std::string m_names;
};

struct Problems{
    CharacterList kanji;
    CharacterList no_key;
    CharacterList kana;
    CharacterList katakana;
    CharacterList latin;
    bool lone_carriage_return = false;

    void throw_if_any() const{
        std::string reasons;
        if (!kanji.empty()){
            reasons += " Kanji: " + kanji.str() + ". "
                "The console lets you pick kanji from a list, which this program cannot do. Please write them in kana.";
        }
        if (!no_key.empty()){
            reasons += " No key for: " + no_key.str() + ".";
        }
        if (!kana.empty()){
            reasons += " Kana: " + kana.str() + ". Please choose the keyboard layout for kana.";
        }
        if (!katakana.empty()){
            reasons += " Katakana: " + katakana.str() + ". "
                "Please choose how to type it in the option \"Katakana\".";
        }
        if (!latin.empty()){
            reasons += " A keyboard in kana mode turns these into something else: " + latin.str() + ". "
                "Please choose how to type them in the option \"Letters between kana\".";
        }
        if (lone_carriage_return){
            reasons += " A standalone carriage return is not supported; line endings must be CRLF.";
        }
        if (!reasons.empty()){
            throw OperationFailedException(
                ErrorReportMode::NO_ERROR_REPORT,
                "The Japanese keyboard cannot type this text, so nothing was typed." + reasons
            );
        }
    }
};

//  Takes the carriage returns of CRLF out, and notes the others.
std::u32string without_carriage_returns(const std::u32string& text, Problems& problems){
    std::u32string ret;
    for (size_t c = 0; c < text.size(); c++){
        if (text[c] != '\r'){
            ret += text[c];
        }else if (c + 1 == text.size() || text[c + 1] != '\n'){
            problems.lone_carriage_return = true;
        }
    }
    return ret;
}



//
//  The keys
//

Chord chord_of(const TextKeyMapping& mapping){
    Chord keys;
    control_flags_to_keys(mapping.control_flags, keys);
    keys.push_back(mapping.key);
    return keys;
}
//  ASCII, tab, newline or the yen sign.
Chord chord_of(char32_t ch){
    if (ch == YEN_SIGN){
        return {KeyboardKey::KEY_INTERNATIONAL3};
    }
    return chord_of(TEXT_TO_HID_KEY_JIS().at((char)ch));
}



class KanaTyper{
public:
    KanaTyper(const JapaneseTypingOptions& options)
        : m_options(options)
    {}

    void type(char32_t ch){
        if (ch == ' ' || ch == '\t' || ch == '\n'){
            //  Space would convert what is not confirmed yet.
            finish_piece();
            m_chords.emplace_back(chord_of(ch));
            return;
        }
        if (is_ascii(ch) || ch == YEN_SIGN){
            if (needs_latin_mode(ch)){
                set_latin_mode(true);
            }
            //  Digits and the other signs go along with what is around them.
            if (m_latin_mode){
                m_chords.emplace_back(chord_of(ch));
            }else{
                m_piece += ch;
            }
            return;
        }

        set_latin_mode(false);
        if (is_hiragana(ch) || is_katakana(ch)){
            const Script script = is_katakana(ch) ? Script::KATAKANA : Script::HIRAGANA;
            if (m_script != Script::NONE && m_script != script){
                finish_piece();
            }
            m_script = script;
        }
        m_piece += ch;
    }

    std::vector<Chord> finish(){
        //  Back to kana mode: that is how the next run expects it.
        set_latin_mode(false);
        finish_piece();
        return std::move(m_chords);
    }

private:
    enum class Script{
        NONE,           //  Only signs so far.
        HIRAGANA,
        KATAKANA,
    };

    void set_latin_mode(bool latin){
        if (m_latin_mode != latin){
            finish_piece();
            //  This key has the place, and the HID code, of the ` key of other layouts.
            m_chords.push_back({KeyboardKey::KEY_GRAVE});
            m_latin_mode = latin;
        }
    }

    //  Types the kana since the last confirmation, and confirms them.
    void finish_piece(){
        if (m_piece.empty()){
            return;
        }
        const JapaneseKatakana katakana = m_script == Script::KATAKANA
            ? m_options.katakana
            : JapaneseKatakana::SAME_KEYS;

        if (katakana == JapaneseKatakana::KANA_KEY){
            m_chords.push_back({KeyboardKey::KEY_LEFT_SHIFT, KeyboardKey::KEY_INTERNATIONAL2});
        }
        for (char32_t ch : to_romaji(m_piece)){
            m_chords.emplace_back(chord_of(ch));
        }
        if (katakana == JapaneseKatakana::F7){
            m_chords.push_back({KeyboardKey::KEY_F7});
        }
        if (m_options.confirm || katakana == JapaneseKatakana::F7){
            m_chords.push_back({KeyboardKey::KEY_ENTER});
        }
        if (katakana == JapaneseKatakana::KANA_KEY){
            m_chords.push_back({KeyboardKey::KEY_INTERNATIONAL2});
        }
        m_piece.clear();
        m_script = Script::NONE;
    }

private:
    const JapaneseTypingOptions& m_options;
    std::vector<Chord> m_chords;
    std::u32string m_piece;
    Script m_script = Script::NONE;
    bool m_latin_mode = false;
};



}



std::vector<std::vector<KeyboardKey>> japanese_latin_to_key_chords(const std::string& text){
    Problems problems;
    const std::u32string characters = without_carriage_returns(normalize(text), problems);
    for (char32_t ch : characters){
        if (is_ascii(ch) || ch == YEN_SIGN || ch == '\t' || ch == '\n'){
            continue;
        }
        if (is_kanji(ch)){
            problems.kanji.add(ch);
        }else if (has_romaji(ch) || kana_sign_key(ch) != 0){
            problems.kana.add(ch);
        }else{
            problems.no_key.add(ch);
        }
    }
    problems.throw_if_any();

    std::vector<Chord> chords;
    chords.reserve(characters.size());
    for (char32_t ch : characters){
        chords.emplace_back(chord_of(ch));
    }
    return chords;
}

std::vector<std::vector<KeyboardKey>> japanese_kana_to_key_chords(
    const std::string& text,
    const JapaneseTypingOptions& options
){
    Problems problems;
    const std::u32string characters = without_carriage_returns(normalize(text), problems);
    for (char32_t ch : characters){
        if (ch == '\t' || ch == '\n' || ch == YEN_SIGN || kana_sign_key(ch) != 0){
            continue;
        }
        if (is_ascii(ch)){
            if (needs_latin_mode(ch) && options.latin == JapaneseLatin::STOP){
                problems.latin.add(ch);
            }
        }else if (is_kanji(ch)){
            problems.kanji.add(ch);
        }else if (!has_romaji(ch)){
            problems.no_key.add(ch);
        }else if (is_katakana(ch) && options.katakana == JapaneseKatakana::STOP){
            problems.katakana.add(ch);
        }
    }
    problems.throw_if_any();

    KanaTyper typer(options);
    for (char32_t ch : characters){
        typer.type(ch);
    }
    return typer.finish();
}

bool is_japanese_command(const std::vector<KeyboardKey>& chord){
    if (chord.empty()){
        return false;
    }
    switch (chord.back()){
    case KeyboardKey::KEY_ENTER:
    case KeyboardKey::KEY_SPACE:
    case KeyboardKey::KEY_TAB:
    case KeyboardKey::KEY_F7:
    case KeyboardKey::KEY_GRAVE:
    case KeyboardKey::KEY_INTERNATIONAL2:
        return true;
    default:
        return false;
    }
}



//  Japanese (JIS) keyboard.
//
//  The HID key codes are those of the physical positions, as in the other two maps.
//  The keys to the right of the letters are where it differs from a US keyboard, and
//  the keys for the yen sign and the backslash exist only here.
const std::map<char, TextKeyMapping>& TEXT_TO_HID_KEY_JIS(){
    static const std::map<char, TextKeyMapping> map = []{
        std::map<char, TextKeyMapping> ret{
            {'0',  {KeyboardKey::KEY_0}},

            //  The row of the digits
            {'!',  {KeyboardKey::KEY_1, CONTROL_LEFT_SHIFT}},
            {'"',  {KeyboardKey::KEY_2, CONTROL_LEFT_SHIFT}},
            {'#',  {KeyboardKey::KEY_3, CONTROL_LEFT_SHIFT}},
            {'$',  {KeyboardKey::KEY_4, CONTROL_LEFT_SHIFT}},
            {'%',  {KeyboardKey::KEY_5, CONTROL_LEFT_SHIFT}},
            {'&',  {KeyboardKey::KEY_6, CONTROL_LEFT_SHIFT}},
            {'\'', {KeyboardKey::KEY_7, CONTROL_LEFT_SHIFT}},
            {'(',  {KeyboardKey::KEY_8, CONTROL_LEFT_SHIFT}},
            {')',  {KeyboardKey::KEY_9, CONTROL_LEFT_SHIFT}},
            {'-',  {KeyboardKey::KEY_MINUS}},
            {'=',  {KeyboardKey::KEY_MINUS, CONTROL_LEFT_SHIFT}},
            {'^',  {KeyboardKey::KEY_EQUAL}},
            {'~',  {KeyboardKey::KEY_EQUAL, CONTROL_LEFT_SHIFT}},
            {'|',  {KeyboardKey::KEY_INTERNATIONAL3, CONTROL_LEFT_SHIFT}},

            //  To the right of P, L and M
            {'@',  {KeyboardKey::KEY_LEFT_BRACE}},
            {'`',  {KeyboardKey::KEY_LEFT_BRACE, CONTROL_LEFT_SHIFT}},
            {'[',  {KeyboardKey::KEY_RIGHT_BRACE}},
            {'{',  {KeyboardKey::KEY_RIGHT_BRACE, CONTROL_LEFT_SHIFT}},
            {';',  {KeyboardKey::KEY_SEMICOLON}},
            {'+',  {KeyboardKey::KEY_SEMICOLON, CONTROL_LEFT_SHIFT}},
            {':',  {KeyboardKey::KEY_APOSTROPHE}},
            {'*',  {KeyboardKey::KEY_APOSTROPHE, CONTROL_LEFT_SHIFT}},
            {']',  {KeyboardKey::KEY_HASHTILDE}},
            {'}',  {KeyboardKey::KEY_HASHTILDE, CONTROL_LEFT_SHIFT}},
            {',',  {KeyboardKey::KEY_COMMA}},
            {'<',  {KeyboardKey::KEY_COMMA, CONTROL_LEFT_SHIFT}},
            {'.',  {KeyboardKey::KEY_DOT}},
            {'>',  {KeyboardKey::KEY_DOT, CONTROL_LEFT_SHIFT}},
            {'/',  {KeyboardKey::KEY_SLASH}},
            {'?',  {KeyboardKey::KEY_SLASH, CONTROL_LEFT_SHIFT}},
            {'\\', {KeyboardKey::KEY_INTERNATIONAL1}},
            {'_',  {KeyboardKey::KEY_INTERNATIONAL1, CONTROL_LEFT_SHIFT}},

            {' ',  {KeyboardKey::KEY_SPACE}},
            {'\t', {KeyboardKey::KEY_TAB}},
            {'\n', {KeyboardKey::KEY_ENTER}},
        };
        //  Letters and digits are where they are on a US keyboard.
        for (const auto& item : TEXT_TO_HID_KEY_QWERTY()){
            const char32_t ch = (unsigned char)item.first;
            if (is_letter(ch) || ('1' <= ch && ch <= '9')){
                ret.emplace(item);
            }
        }
        return ret;
    }();
    return map;
}



}
}
}
