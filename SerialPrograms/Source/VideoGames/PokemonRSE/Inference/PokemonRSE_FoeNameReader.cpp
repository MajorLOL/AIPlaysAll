/*  Foe Name Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "AIPlaysAll/AIPlaysAll_FrlgMemory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWords.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryBattle.h"
#include "PokemonRSE_FoeNameReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


namespace{

//  Lower case letters and digits only, without accents.
std::string fold_name(const std::string& text){
    std::string ret;
    for (char c : PokemonFRLG::story_fold(text)){
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')){
            ret += c;
        }
    }
    return ret;
}

//  What the text recognition made of the letters of this font in the names of
//  all 386, drawn as the games draw them: first what was read, then the letter.
//  Those that came out wrong four times or more.
const int WRONG = 5;
const int ALIKE = 2;
int letter_distance(char read, char letter){
    static const char* const PAIRS[] = {
        "hm", "hw", "vy", "0o", "nm", "fp", "eb", "hx", "uv", "fr", "ra", "ha", "uw", "nx", "iy", "do", "ek",
        "gc", "ty", "ar", "wv", "mn", "od", "kx", "ez", "iz", "wy", "rm", "er", "hk",
    };
    if (read == letter){
        return 0;
    }
    for (const char* pair : PAIRS){
        if (pair[0] == read && pair[1] == letter){
            return ALIKE;
        }
    }
    return WRONG;
}

int name_distance(const std::string& read, const std::string& name){
    std::vector<int> row(name.size() + 1);
    for (size_t c = 0; c <= name.size(); c++){
        row[c] = (int)c * WRONG;
    }
    for (size_t r = 1; r <= read.size(); r++){
        int diagonal = row[0];
        row[0] = (int)r * WRONG;
        for (size_t c = 1; c <= name.size(); c++){
            const int changed = diagonal + letter_distance(read[r - 1], name[c - 1]);
            diagonal = row[c];
            row[c] = std::min({changed, row[c] + WRONG, row[c - 1] + WRONG});
        }
    }
    return row[name.size()];
}

struct FoeName{
    std::string slug;
    std::string folded;
};
const std::vector<FoeName>& foe_names(Language language){
    static const std::map<Language, std::vector<FoeName>> NAMES = []{
        std::map<Language, std::vector<FoeName>> ret;
        for (Language known : {Language::English, Language::Spanish, Language::French, Language::German, Language::Italian}){
            std::vector<FoeName>& names = ret[known];
            for (uint16_t national = 1; national <= 386; national++){
                const std::string slug = AIPlaysAll::FrlgMemory::species_slug(national);
                names.emplace_back(FoeName{slug, fold_name(Pokemon::get_pokemon_name(slug).display_name(known))});
            }
        }
        return ret;
    }();
    const auto iter = NAMES.find(language);
    if (iter == NAMES.end()){
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "This language has no names here.");
    }
    return iter->second;
}

//  Each pixel the mean of those that it stands for.
ImageRGB32 made_smaller(const ImageViewRGB32& image, size_t width, size_t height){
    ImageRGB32 ret(width, height);
    for (size_t y = 0; y < height; y++){
        const size_t y0 = y * image.height() / height;
        const size_t y1 = std::max(y0 + 1, (y + 1) * image.height() / height);
        for (size_t x = 0; x < width; x++){
            const size_t x0 = x * image.width() / width;
            const size_t x1 = std::max(x0 + 1, (x + 1) * image.width() / width);
            size_t sum = 0;
            for (size_t py = y0; py < y1; py++){
                for (size_t px = x0; px < x1; px++){
                    sum += image.pixel(px, py) & 0xff;
                }
            }
            const uint8_t grey = (uint8_t)(sum / ((y1 - y0) * (x1 - x0)));
            ret.pixel(x, y) = combine_rgb(grey, grey, grey);
        }
    }
    return ret;
}

//  Black letters on white, softer and with little around them, in the size that
//  is read best. Nothing if there are no letters.
ImageRGB32 soft_letters(const ImageViewRGB32& letters, double game_pixel){
    size_t left = letters.width();
    size_t top = letters.height();
    size_t right = 0;
    size_t bottom = 0;
    for (size_t y = 0; y < letters.height(); y++){
        for (size_t x = 0; x < letters.width(); x++){
            if ((letters.pixel(x, y) & 0xff) < 128){
                left = std::min(left, x);
                top = std::min(top, y);
                right = std::max(right, x + 1);
                bottom = std::max(bottom, y + 1);
            }
        }
    }
    if (left >= right){
        return ImageRGB32();
    }
    const size_t edge = (size_t)(2 * game_pixel);
    ImageRGB32 name(right - left + 2 * edge, bottom - top + 2 * edge);
    name.fill(0xffffffff);
    for (size_t y = top; y < bottom; y++){
        for (size_t x = left; x < right; x++){
            name.pixel(x - left + edge, y - top + edge) = letters.pixel(x, y);
        }
    }
    //  1.5 pixels for one of the game's, and then 5.
    const double width = (double)name.width() / game_pixel;
    const double height = (double)name.height() / game_pixel;
    return made_smaller(
        name, std::min(name.width(), (size_t)std::lround(1.5 * width)), std::min(name.height(), (size_t)std::lround(1.5 * height))
    ).scale_to((size_t)std::lround(5 * width), (size_t)std::lround(5 * height));
}

}


const LanguageSet& foe_name_languages(){
    static const LanguageSet LANGUAGES{
        Language::English,
        Language::Spanish,
        Language::French,
        Language::German,
        Language::Italian,
    };
    return LANGUAGES;
}

std::string closest_foe_species(Language language, const std::string& read){
    const std::string folded = fold_name(read);
    if (folded.size() < 2){
        return std::string();
    }
    const FoeName* best = nullptr;
    double nearest = 0;
    double second = 0;
    for (const FoeName& name : foe_names(language)){
        const double distance = (double)name_distance(folded, name.folded) / (double)(WRONG * name.folded.size());
        if (best == nullptr || distance < nearest){
            second = best == nullptr ? 1000 : nearest;
            nearest = distance;
            best = &name;
        }else{
            second = std::min(second, distance);
        }
    }
    return nearest <= 0.45 && second - nearest >= 0.05 ? best->slug : std::string();
}

std::string read_foe_species(Language language, const ImageViewRGB32& screen){
    //  (The name is at the same place in all three games.)
    const ImageRGB32 letters = StoryBattleScreen::letters_picture(screen, StoryBattleScreen::Letters::FOE_NAME, StoryGame::EMERALD);
    if (!letters){
        return std::string();
    }
    //  The picture has the 57 pixels of the name and 3 on each side.
    const ImageRGB32 name = soft_letters(letters, (double)letters.width() / 63);
    return name ? closest_foe_species(language, OCR::ocr_read(language, name)) : std::string();
}



namespace{

class Test_FoeNameReader : public UnitTest{
public:
    Test_FoeNameReader()
        : UnitTest("PokemonRSE::FoeNameReader")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Every name is nearest to itself, but for the two that differ in a
        //  sign that is not read.
        for (Language language : foe_name_languages()){
            for (uint16_t national = 1; national <= 386; national++){
                const std::string slug = AIPlaysAll::FrlgMemory::species_slug(national);
                const std::string found = closest_foe_species(
                    language, Pokemon::get_pokemon_name(slug).display_name(language)
                );
                const bool nidoran = slug == "nidoran-f" || slug == "nidoran-m";
                if (found != (nidoran ? "" : slug)){
                    return slug + " in " + language_data(language).name + " is \"" + found + "\".";
                }
            }
        }
        //  As they were read on drawn battles.
        const std::pair<const char*, const char*> READ[] = {
            {"HUDEIF", "mudkip"},       {"HEUHARILL", "azumarill"},     {"HWNAUT", "wynaut"},
            {"SHEARGLE", "smeargle"},   {"HIGGLYTUFF", "wigglytuff"},   {"WULPIH", "vulpix"},
            {"GRHUELER", "graveler"},   {"HOPFIF", "hoppip"},           {"NUHEL", "numel"},
            {"netapod", "metapod"},     {"SQUIRTLE&", "squirtle"},      {"PORVGON2", "porygon2"},
        };
        for (const auto& item : READ){
            const std::string found = closest_foe_species(Language::English, item.first);
            if (found != item.second){
                return std::string(item.first) + " is \"" + found + "\", not " + item.second + ".";
            }
        }
        for (const char* nothing : {"", "A", "FIGHT BAG RUN", "What will"}){
            const std::string found = closest_foe_species(Language::English, nothing);
            if (!found.empty()){
                return std::string("\"") + nothing + "\" is " + found + ".";
            }
        }
        return true;
    }
};

}

void add_tests_FoeNameReader(UnitTestDatabase& database){
    database.add<Test_FoeNameReader>();
}


}
}
}
