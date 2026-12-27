/*  BDSP SID Search
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <cmath>
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "PokemonBDSP_SidSearch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;


std::vector<SidMatch> search_sids(
    const Xorshift128State& state,
    const std::set<uint32_t>& shown_ids,
    uint64_t max_distance
){
    std::vector<SidMatch> matches;
    auto check = [&](uint32_t output, int64_t advances){
        const BdspTrainerId id{bdsp_gen_transform(output)};
        //  The game takes the next number when it gets a zero.
        if (id.full != 0 && shown_ids.find(id.shown()) != shown_ids.end()){
            matches.push_back({id, advances});
        }
    };

    Xorshift128 after(state);
    Xorshift128 before(state);
    for (uint64_t c = 0; c <= max_distance; c++){
        check(after.next(), (int64_t)c);
        if (c < max_distance){
            //  The last word of a state is the number that the RNG gave to get there.
            check(before.state().s3, -(int64_t)c - 1);
            before.prev();
        }
    }
    return matches;
}

double sid_coincidence_chance(int64_t advances, size_t shown_ids){
    const double tried = 2. * std::abs((double)advances) + 1;
    return 1 - std::pow(1 - (double)shown_ids / 1000000, tried);
}


static bool is_digit(char ch){
    return '0' <= ch && ch <= '9';
}

std::set<uint32_t> six_digit_numbers(const std::string& text){
    std::set<uint32_t> ret;
    size_t c = 0;
    while (c < text.size()){
        size_t end = c;
        while (end < text.size() && is_digit(text[end])){
            end++;
        }
        if (end - c == 6){
            ret.insert((uint32_t)std::stoul(text.substr(c, 6)));
        }
        c = end + 1;
    }
    return ret;
}

std::string shown_id_to_string(uint32_t shown_id){
    return tostr_padded(6, shown_id);
}


//  Every hex number in the text, without its "0x".
static std::vector<std::string> hex_numbers(const std::string& text){
    std::vector<std::string> ret;
    std::string word;
    auto end_word = [&]{
        if (word.size() > 2 && word[0] == '0' && (word[1] == 'x' || word[1] == 'X')){
            word.erase(0, 2);
        }
        if (!word.empty() && word.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos){
            ret.emplace_back(word);
        }
        word.clear();
    };
    for (char ch : text){
        if (is_digit(ch) || ('a' <= ch && ch <= 'z') || ('A' <= ch && ch <= 'Z')){
            word += ch;
        }else{
            end_word();
        }
    }
    end_word();
    return ret;
}

std::optional<Xorshift128State> parse_rng_state(const std::string& text){
    const std::vector<std::string> numbers = hex_numbers(text);

    //  Both forms are written with all their zeros here, so their length tells them apart from
    //  the time and the other numbers on a line of the log.
    std::vector<uint64_t> seeds;
    std::vector<uint64_t> words;
    for (const std::string& number : numbers){
        if (number.size() == 16){
            seeds.emplace_back(std::stoull(number, nullptr, 16));
        }else if (number.size() == 8){
            words.emplace_back(std::stoull(number, nullptr, 16));
        }
    }
    //  Other tools may leave out the zeros in front.
    if (seeds.size() != 2 && words.size() != 4){
        seeds.clear();
        words.clear();
        for (const std::string& number : numbers){
            if (number.size() > 16 || (numbers.size() == 4 && number.size() > 8)){
                return std::nullopt;
            }
            (numbers.size() == 4 ? words : seeds).emplace_back(std::stoull(number, nullptr, 16));
        }
    }

    Xorshift128State state;
    if (seeds.size() == 2){
        state = xorshift128_state_from_seed_pair(seeds[0], seeds[1]);
    }else if (words.size() == 4){
        state = Xorshift128State(
            (uint32_t)words[0], (uint32_t)words[1], (uint32_t)words[2], (uint32_t)words[3]
        );
    }
    //  This RNG never leaves zero, so it is not a state of the game.
    if (state == Xorshift128State()){
        return std::nullopt;
    }
    return state;
}


std::string intro_state_file(){
    return SETTINGS_PATH() + "PokemonBDSP-IntroSeed.json";
}

void save_intro_state(const std::string& file, const SavedIntroState& saved){
    uint64_t seed0 = 0;
    uint64_t seed1 = 0;
    xorshift128_state_to_seed_pair(saved.state, seed0, seed1);
    JsonObject json;
    json["PokeFinderSeeds"] = tostr_hex_padded(16, seed0) + " " + tostr_hex_padded(16, seed1);
    json["FoundAt"] = saved.found_at;
    JsonValue(std::move(json)).dump(file);
}

std::optional<SavedIntroState> load_intro_state(const std::string& file){
    std::string text;
    if (!file_to_string(file, text)){
        return std::nullopt;
    }
    const JsonValue json = parse_json(text);
    const JsonObject* object = json.to_object();
    const std::string* seeds = object == nullptr ? nullptr : object->get_string("PokeFinderSeeds");
    if (seeds == nullptr){
        return std::nullopt;
    }
    const std::optional<Xorshift128State> state = parse_rng_state(*seeds);
    if (!state){
        return std::nullopt;
    }
    return SavedIntroState{*state, object->get_string_default("FoundAt")};
}


}
}
}
