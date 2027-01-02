/*  PokemonSwSh AutoStory: the names of places
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <sstream>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/OCR/OCR_TextMatcher.h"
#include "PokemonSwSh_AutoStoryImage.h"
#include "PokemonSwSh_AutoStoryPlaceNames.h"
#include "PokemonSwSh_AutoStoryScreens.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace StoryImage;


namespace{


struct Place{
    const char* name;
    //  The place that it is a part of. "": none.
    const char* part_of = "";
};
constexpr Place PLACES[] = {
    {"Postwick"},
    {"Slumbering Weald"},
    {"Route 1"},
    {"Wedgehurst"},
    {"Wedgehurst Station"},
    {"Route 2"},
    {"Motostoke"},
    {"Motostoke Station"},
    {"Motostoke Stadium"},
    {"Motostoke Outskirts"},
    {"Route 3"},
    {"Galar Mine"},
    {"Route 4"},
    {"Turffield"},
    {"Turffield Stadium"},
    {"Route 5"},
    {"Hulbury"},
    {"Hulbury Station"},
    {"Hulbury Stadium"},
    {"Galar Mine No. 2"},
    {"Hammerlocke"},
    {"Hammerlocke Station"},
    {"Hammerlocke Stadium"},
    {"Energy Plant"},
    {"Tower Summit"},
    {"Route 6"},
    {"Stow-on-Side"},
    {"Stow-on-Side Stadium"},
    {"Glimwood Tangle"},
    {"Ballonlea"},
    {"Ballonlea Stadium"},
    {"Route 7"},
    {"Route 8"},
    {"Steamdrift Way", "Route 8"},
    {"Route 9"},
    {"Circhester Bay", "Route 9"},
    {"Outer Spikemuth", "Route 9"},
    {"Route 9 Tunnel"},
    {"Circhester"},
    {"Circhester Stadium"},
    {"Spikemuth"},
    {"Route 10"},
    {"White Hill Station"},
    {"Wyndon"},
    {"Wyndon Station"},
    {"Wyndon Stadium"},
    {"Pokemon League HQ", "Wyndon Stadium"},
    {"Locker Room", "Wyndon Stadium"},
    {"Battle Tower"},
    {"Rose Tower"},
    {"Pokemon Den"},

    {"Wild Area"},
    {"Wild Area Station"},
    {"Meetup Spot", "Wild Area"},
    {"Rolling Fields", "Wild Area"},
    {"Dappled Grove", "Wild Area"},
    {"Watchtower Ruins", "Wild Area"},
    {"East Lake Axewell", "Wild Area"},
    {"West Lake Axewell", "Wild Area"},
    {"Axew's Eye", "Wild Area"},
    {"South Lake Miloch", "Wild Area"},
    {"North Lake Miloch", "Wild Area"},
    {"Giant's Seat", "Wild Area"},
    {"Motostoke Riverbank", "Wild Area"},
    {"Bridge Field", "Wild Area"},
    {"Stony Wilderness", "Wild Area"},
    {"Dusty Bowl", "Wild Area"},
    {"Giant's Mirror", "Wild Area"},
    {"Hammerlocke Hills", "Wild Area"},
    {"Giant's Cap", "Wild Area"},
    {"Lake of Outrage", "Wild Area"},

    {"Crown Tundra"},
    {"Crown Tundra Station"},
    {"Slippery Slope", "Crown Tundra"},
    {"Max Lair"},
};

const Place* place_named(const std::string& name){
    const Place* const ret = std::find_if(std::begin(PLACES), std::end(PLACES), [&](const Place& place){
        return name == place.name;
    });
    return ret == std::end(PLACES) ? nullptr : ret;
}


//  The letters of a text in lower case, and its digits.
struct Words{
    std::u32string letters;
    std::string digits;
};
bool is_digit(char ch){
    return '0' <= ch && ch <= '9';
}
Words words_of(const std::string& text){
    Words ret;
    for (size_t c = 0; c < text.size(); c++){
        const char ch = text[c];
        const bool next_to_digit =
            (c > 0 && is_digit(text[c - 1])) || (c + 1 < text.size() && is_digit(text[c + 1]));
        if (is_digit(ch)){
            ret.digits += ch;
        }else if (next_to_digit && (ch == 'O' || ch == 'o')){
            ret.digits += '0';
        }else if (next_to_digit && (ch == 'I' || ch == 'l' || ch == '|')){
            ret.digits += '1';
        }else if ('a' <= ch && ch <= 'z'){
            ret.letters += (char32_t)ch;
        }else if ('A' <= ch && ch <= 'Z'){
            ret.letters += (char32_t)(ch - 'A' + 'a');
        }
    }
    return ret;
}

size_t wrong_letters(const Words& a, const Words& b){
    return OCR::levenshtein_distance(a.letters, b.letters);
}
size_t allowed_wrong_letters(const Words& words){
    return words.letters.size() < 8 ? 1 : 2;
}

//  One line, without spaces around it.
std::string on_one_line(const std::string& text){
    std::string ret;
    for (const char ch : text){
        const char next = ch == '\r' || ch == '\n' || ch == '\t' ? ' ' : ch;
        if (next != ' ' || (!ret.empty() && ret.back() != ' ')){
            ret += next;
        }
    }
    while (!ret.empty() && ret.back() == ' '){
        ret.pop_back();
    }
    return ret;
}


//  Where the name stands: black on turquoise.
constexpr Box SAVE_PLACE{1385, 438, 520, 66};
constexpr uint32_t DARKEST = 0xff000000;
constexpr uint32_t LIGHTEST_LETTER = 0xff808080;

//  The Town Map without the line with the goal, which names places too.
constexpr Box MAP_BELOW_GOAL{0, 176, 1920, 904};
constexpr Box MAP_BESIDE_GOAL{1000, 0, 920, 176};


}   //  namespace


bool is_story_place(const std::string& name){
    return place_named(name) != nullptr;
}

std::string story_place_in(const std::string& text){
    const Words read = words_of(text);
    const Place* best = nullptr;
    size_t fewest = (size_t)-1;
    bool tie = false;
    auto compare = [&](const Place& place, const std::string& name){
        const Words words = words_of(name);
        if (words.digits != read.digits){
            return;
        }
        const size_t wrong = wrong_letters(words, read);
        if (wrong > allowed_wrong_letters(words) || wrong > fewest){
            return;
        }
        tie = wrong == fewest && best != &place;
        best = &place;
        fewest = wrong;
    };
    for (const Place& place : PLACES){
        compare(place, place.name);
        if (place.part_of[0] != '\0'){
            compare(place, std::string(place.part_of) + place.name);
        }
    }
    return best == nullptr || tie ? std::string() : std::string(best->name);
}

StoryPlaceMatch match_story_place(const std::string& text, const std::string& place){
    const std::string name = story_place_in(text);
    if (!name.empty()){
        const Place* const read = place_named(name);
        const Place* const wanted = place_named(place);
        const bool same =
            name == place || place == read->part_of || (wanted != nullptr && name == wanted->part_of);
        return same ? StoryPlaceMatch::SAME : StoryPlaceMatch::OTHER;
    }
    const Words words = words_of(text);
    constexpr size_t LETTERS_OF_A_NAME = 4;
    if (words.letters.size() < LETTERS_OF_A_NAME){
        return StoryPlaceMatch::UNCLEAR;
    }
    const Words wanted = words_of(place);
    return 2 * wrong_letters(words, wanted) > std::max(words.letters.size(), wanted.letters.size())
        ? StoryPlaceMatch::OTHER
        : StoryPlaceMatch::UNCLEAR;
}


std::string read_story_save_place(const ImageViewRGB32& frame){
    if (!frame || read_story_screen(frame).save != StorySaveScreen::PROMPT){
        return "";
    }
    size_t letters = 0;
    const ImageRGB32 processed = to_blackwhite_rgb32_range(
        letters, part(frame, SAVE_PLACE), true, DARKEST, LIGHTEST_LETTER
    );
    if (letters == 0){
        return "";
    }
    const std::string text = on_one_line(OCR::ocr_read(Language::English, processed));
    const std::string name = story_place_in(text);
    return name.empty() ? text : name;
}

std::vector<std::string> read_story_map_places(const ImageViewRGB32& frame){
    std::vector<std::string> ret;
    if (!frame){
        return ret;
    }
    for (const Box& box : {MAP_BELOW_GOAL, MAP_BESIDE_GOAL}){
        std::istringstream lines(OCR::ocr_read(
            Language::English, part(frame, box), OCR::PageSegMode::SINGLE_BLOCK
        ));
        std::string line;
        while (std::getline(lines, line)){
            std::string name = story_place_in(line);
            if (!name.empty() && std::find(ret.begin(), ret.end(), name) == ret.end()){
                ret.emplace_back(std::move(name));
            }
        }
    }
    return ret;
}



}
}
}
