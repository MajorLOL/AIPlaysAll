/*  Pokemon Legends: Arceus - AutoStory, which move
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stdint.h>
#include <algorithm>
#include <cctype>
#include <memory>
#include <utility>
#include "AIPlaysAll/Showdown/Showdown_Dex.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "PokemonLA_AutoStoryBattle.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{

namespace{

using AIPlaysAll::Showdown::Dex;

//  The first move, and how far each next one is from the one above it.
const ImageFloatBox MOVE_NAME(0.677, 0.620, 0.142, 0.038);
const ImageFloatBox MOVE_PP(0.828, 0.622, 0.050, 0.034);
constexpr double NEXT_X = -0.021;
constexpr double NEXT_Y = 0.0655;

//  The names stand above the wild Pokemon, wherever that is.
//  (In parts: in a larger picture the text finder misses them.)
const ImageFloatBox FOES[] = {
    {0.400, 0.300, 0.400, 0.280},
    {0.150, 0.300, 0.400, 0.280},
    {0.400, 0.080, 0.400, 0.280},
    {0.150, 0.080, 0.400, 0.280},
};
const ImageFloatBox OWN(0.015, 0.850, 0.200, 0.100);

ImageFloatBox row_of(const ImageFloatBox& box, size_t row){
    return ImageFloatBox(box.x + (double)row * NEXT_X, box.y + (double)row * NEXT_Y, box.width, box.height);
}

std::shared_ptr<const Dex> dex(){
    //  (The ninth generation has every move and form of Hisui.)
    return Dex::get(9);
}

std::string letters_only(const std::string& text){
    std::string ret;
    for (const char c : text){
        if (std::isalpha((unsigned char)c) || c == '\'' || c == '-'){
            ret += c;
        }
    }
    return ret;
}

//  "28/30". -1: it does not say.
int first_number(const std::string& text){
    int number = -1;
    for (const char c : text){
        if (c >= '0' && c <= '9'){
            number = std::max(number, 0) * 10 + (c - '0');
            if (number > 999){
                return -1;
            }
        }else if (number >= 0){
            break;
        }
    }
    return number;
}

}


std::string pokemon_in_text(const std::string& text){
    const std::shared_ptr<const Dex> data = dex();
    std::string word;
    std::string last;
    for (size_t c = 0; c <= text.size(); c++){
        const char x = c < text.size() ? text[c] : ' ';
        if (std::isalpha((unsigned char)x) || x == '\'' || x == '-' || x == '.'){
            word += x;
            continue;
        }
        const std::string name = letters_only(word);
        word.clear();
        //  "Mr. Mime", "Mime Jr."
        for (const std::string& tried : {last + name, name}){
            if (tried.size() < 3 || data->find_species(tried) == 0){
                continue;
            }
            const uint16_t here = data->find_species(tried + "-Hisui");
            return data->species(here != 0 ? here : data->find_species(tried)).name;
        }
        last = name;
    }
    return "";
}

BattleSight read_battle(const ImageViewRGB32& screen, Language language){
    BattleSight ret;
    for (size_t row = 0; row < 4; row++){
        BattleMoveRow move;
        const std::string name = OCR::ocr_read(language, extract_box_reference(screen, row_of(MOVE_NAME, row)));
        const std::string pp = OCR::ocr_read(language, extract_box_reference(screen, row_of(MOVE_PP, row)));
        for (const char c : name){
            if (c != '\n' && c != '\r'){
                move.name += c;
            }
        }
        if (letters_only(move.name).size() < 3){
            move.name.clear();
        }
        move.pp = pp.find('/') == std::string::npos ? -1 : first_number(pp);
        ret.moves.push_back(std::move(move));
    }
    for (const ImageFloatBox& box : FOES){
        ret.foe = pokemon_in_text(OCR::ocr_read(language, extract_box_reference(screen, box), OCR::PageSegMode::AUTO));
        if (!ret.foe.empty()){
            break;
        }
    }
    const std::string own = OCR::ocr_read(language, extract_box_reference(screen, OWN), OCR::PageSegMode::AUTO);
    ret.own = pokemon_in_text(own);
    const int level = first_number(own);
    ret.own_level = level >= 1 && level <= 100 ? level : 0;
    return ret;
}


double move_value(const std::string& move, const std::string& own, const std::string& foe){
    const std::shared_ptr<const Dex> data = dex();
    const AIPlaysAll::Showdown::Move& what = data->move(data->find_move(move));
    if (!what.exists){
        //  A move that was not read right: as good as a weak one.
        return 40;
    }
    if (what.status() || what.power <= 0){
        return 0;
    }
    double value = what.power * (what.accuracy == 0 ? 1. : what.accuracy / 100.);
    value *= (what.hits_least + what.hits_most) / 2.;
    if (what.self_destruct != 0){
        value *= 0.2;
    }
    const bool physical = what.category == AIPlaysAll::Showdown::Category::PHYSICAL;
    const uint16_t user = data->find_species(own);
    if (user != 0){
        const AIPlaysAll::Showdown::Species& it = data->species(user);
        if (it.types[0] == what.type || it.types[1] == what.type){
            value *= 1.5;
        }
        value *= it.stats[physical ? AIPlaysAll::Showdown::ATK : AIPlaysAll::Showdown::SPA] / 80.;
    }
    const uint16_t target = data->find_species(foe);
    if (target != 0){
        const AIPlaysAll::Showdown::Species& it = data->species(target);
        for (const AIPlaysAll::Showdown::Type type : it.types){
            if (type != AIPlaysAll::Showdown::Type::NONE){
                value *= data->effectiveness(what.type, type) / 2.;
            }
        }
        value *= 80. / std::max<int>(it.stats[physical ? AIPlaysAll::Showdown::DEF : AIPlaysAll::Showdown::SPD], 20);
    }
    return value;
}

size_t best_move(const BattleSight& sight){
    size_t best = 0;
    double most = -1;
    for (size_t c = 0; c < sight.moves.size() && c < 4; c++){
        const BattleMoveRow& move = sight.moves[c];
        if (move.name.empty() || move.pp == 0){
            continue;
        }
        const double value = move_value(move.name, sight.own, sight.foe);
        if (value > most){
            most = value;
            best = c;
        }
    }
    return best;
}



}
}
}
