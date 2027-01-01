/*  BDSP AutoStory - Battle moves
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Adapted from PokemonAutomation/Arduino-Source#1717 by Developer-Butters.
 *
 */

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <optional>
#include <utility>
#include <string_view>
#include <vector>
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonTools/OCR/OCR_RawTesseractOCR.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/OCR/OCR_SmallDictionaryMatcher.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryLocation.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryLanguage.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryTeamTables.h"
#include "PokemonBDSP_AutoStoryBattleMoves.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{

//  How close a read must come to a move's name, as the other move readers.
constexpr double MOVE_NAME_MAX_LOG10P = -1.30;
constexpr double MOVE_NAME_LOG10P_SPREAD = 0.50;

//  Early moves the starters and their foes have, by the slug of the move
//  name dictionary, as type, power and most PP. A status move has power 0.
struct KnownMove{
    std::string slug;
    std::string type;
    int power;
    int pp;
};
const KnownMove KNOWN_MOVES[] = {
    {"pound", "normal", 40, 35}, {"tackle", "normal", 40, 35}, {"scratch", "normal", 40, 35},
    {"quick-attack", "normal", 40, 30}, {"headbutt", "normal", 70, 15},
    {"water-gun", "water", 40, 25}, {"bubble", "water", 40, 30}, {"bubble-beam", "water", 65, 20},
    {"ember", "fire", 40, 25}, {"flame-wheel", "fire", 60, 25}, {"mach-punch", "fighting", 40, 30},
    {"absorb", "grass", 20, 25}, {"leafage", "grass", 40, 40}, {"razor-leaf", "grass", 55, 25}, {"bite", "dark", 60, 25},
    {"thunder-shock", "electric", 40, 30}, {"spark", "electric", 65, 20},
    {"peck", "flying", 35, 35}, {"pluck", "flying", 60, 20}, {"wing-attack", "flying", 60, 35},
    {"metal-claw", "steel", 50, 35},
    {"growl", "normal", 0, 40}, {"leer", "normal", 0, 30}, {"tail-whip", "normal", 0, 30},
    {"withdraw", "water", 0, 40}, {"taunt", "dark", 0, 20}, {"charm", "fairy", 0, 20},
    {"charge", "electric", 0, 20}, {"baby-doll-eyes", "fairy", 0, 30},
    {"curse", "ghost", 0, 10},
};

const KnownMove* known_move(std::string_view slug){
    for (const KnownMove& move : KNOWN_MOVES){
        if (slug == move.slug){
            return &move;
        }
    }
    return nullptr;
}

//  What each starter has in each slot as BDSP teaches it, learnt in this
//  order up to level 13: slot 1 is a Normal attack, slot 2 a status move,
//  slot 3 the starter's own-type attack, slot 4 either. BDSP Turtwig learns
//  Leafage, not Absorb, in slot 3 (lab-B 2026-11-23).
const std::vector<std::vector<std::string_view>> STARTER_SLOTS = {
    {"tackle", "scratch", "pound"},
    {"withdraw", "leer", "growl"},
    {"leafage", "absorb", "ember", "water-gun"},
    {"razor-leaf", "taunt", "charm"},
};

//  A slot whose name was not read, from its PP, which rules out any move
//  with less most PP, among what the starters have in that slot (any known
//  move if none of those is left): a known move when every move left is an
//  attack (the weakest) or every one a status move.
const KnownMove* guess_unread_move(size_t slot, int pp){
    std::vector<const KnownMove*> left;
    if (slot < STARTER_SLOTS.size()){
        for (std::string_view slug : STARTER_SLOTS[slot]){
            left.push_back(known_move(slug));
        }
    }
    auto pp_rules_out = [&](const KnownMove* move){ return pp > move->pp; };
    std::erase_if(left, pp_rules_out);
    if (left.empty()){
        for (const KnownMove& move : KNOWN_MOVES){
            left.push_back(&move);
        }
        std::erase_if(left, pp_rules_out);
    }
    if (left.empty()){
        return nullptr;
    }
    const KnownMove* weakest = left[0];
    for (const KnownMove* move : left){
        if ((move->power > 0) != (weakest->power > 0)){
            return nullptr;
        }
        if (move->power < weakest->power){
            weakest = move;
        }
    }
    return weakest;
}

//  How the known attacks' types fare against each type, as BDSP (Gen 8)
//  has it: the types they hit for double, for half and not at all. Every
//  other pair is 1.
struct AttackMatchups{
    std::string_view attack;
    std::vector<std::string_view> doubled;
    std::vector<std::string_view> halved;
    std::vector<std::string_view> immune;
};
const AttackMatchups TYPE_CHART[] = {
    {"normal", {}, {"rock", "steel"}, {"ghost"}},
    {"fire", {"grass", "ice", "bug", "steel"}, {"fire", "water", "rock", "dragon"}, {}},
    {"water", {"fire", "ground", "rock"}, {"water", "grass", "dragon"}, {}},
    {"grass", {"water", "ground", "rock"}, {"fire", "grass", "poison", "flying", "bug", "dragon", "steel"}, {}},
    {"electric", {"water", "flying"}, {"electric", "grass", "dragon"}, {"ground"}},
    {"fighting", {"normal", "ice", "rock", "dark", "steel"}, {"poison", "flying", "psychic", "bug", "fairy"}, {"ghost"}},
    {"flying", {"grass", "fighting", "bug"}, {"electric", "rock", "steel"}, {}},
    {"dark", {"psychic", "ghost"}, {"fighting", "dark", "fairy"}, {}},
    {"steel", {"ice", "rock", "fairy"}, {"fire", "water", "electric", "steel"}, {}},
};

double type_factor(std::string_view attack, std::string_view defend){
    for (const AttackMatchups& row : TYPE_CHART){
        if (row.attack != attack){
            continue;
        }
        auto has = [&](const std::vector<std::string_view>& types){
            return std::find(types.begin(), types.end(), defend) != types.end();
        };
        if (has(row.immune)){
            return 0;
        }
        if (has(row.doubled)){
            return 2;
        }
        if (has(row.halved)){
            return 0.5;
        }
        return 1;
    }
    return 1;
}

//  Each starter's own type, and the type of the rival's starter, the one
//  strong against it.
const std::pair<std::string_view, std::string_view> RIVAL_STARTER_TYPES[] = {
    {"grass", "fire"}, {"fire", "water"}, {"water", "grass"},
};

//  The foe teams the story's battles name. Barry on Route 203 has Starly
//  and his starter; Roark Geodude, Onix and Cranidos; the trainers in
//  Roark's gym Geodude and Onix.
const std::pair<std::string_view, FoeTeam> FOE_TEAMS[] = {
    {"barry-route-203", {.members = {{"normal", "flying"}}, .rival_starter = true}},
    {"roark", {.members = {{"rock", "ground"}, {"rock", "ground"}, {"rock"}}}},
    {"oreburgh-gym-trainer", {.members = {{"rock", "ground"}}}},
};

//  The foe's Pokemon by their types, the rival's starter told from our
//  starter's own-type attack among `moves`; left out if we have none.
std::vector<std::vector<std::string_view>> foe_members(const FoeTeam& foe, const std::vector<const KnownMove*>& moves){
    std::vector<std::vector<std::string_view>> members = foe.members;
    if (!foe.rival_starter){
        return members;
    }
    for (const KnownMove* move : moves){
        if (!move || move->power == 0){
            continue;
        }
        for (const auto& [ours, rivals] : RIVAL_STARTER_TYPES){
            if (move->type == ours){
                members.push_back({rivals});
                return members;
            }
        }
    }
    return members;
}

//  How `attack` fares against the one of `members` that takes it worst; 1
//  with none.
double worst_factor(std::string_view attack, const std::vector<std::vector<std::string_view>>& members){
    double worst = 1;
    for (size_t i = 0; i < members.size(); i++){
        double factor = 1;
        for (std::string_view type : members[i]){
            factor *= type_factor(attack, type);
        }
        worst = i == 0 ? factor : std::min(worst, factor);
    }
    return worst;
}

//  Every language's names of the moves `slugs`, from the move name dictionary.
JsonObject move_names(const std::vector<std::string>& slugs){
    const JsonValue all = load_json_file(RESOURCE_PATH() + "PokemonSV/PokemonMovesOCR.json");
    JsonObject known;
    for (const auto& [language, names] : all.to_object_throw()){
        JsonObject names_known;
        for (const std::string& slug : slugs){
            const JsonValue* name = names.to_object_throw().get_value(slug);
            if (name){
                names_known[slug] = name->clone();
            }
        }
        known[language] = std::move(names_known);
    }
    return known;
}

std::vector<std::string> known_move_slugs(){
    std::vector<std::string> ret;
    for (const KnownMove& move : KNOWN_MOVES){
        ret.push_back(move.slug);
    }
    return ret;
}

//  AIPlaysAll: after Floaroma Town, every move that ours can have; before it
//  the early ones only, as it was tried.
const OCR::SmallDictionaryMatcher& move_name_matcher(){
    if (story_battler().journey()){
        static const OCR::SmallDictionaryMatcher all(move_names(story_move_slugs()));
        return all;
    }
    static const OCR::SmallDictionaryMatcher matcher(move_names(known_move_slugs()));
    return matcher;
}

//  The box's text, whatever differs from its median colour by more than
//  120, as black on white with an 8-pixel margin.
ImageRGB32 pp_text_image(const ImageViewRGB32& box){
    std::vector<uint32_t> pixels;
    for (size_t y = 0; y < box.height(); y++){
        for (size_t x = 0; x < box.width(); x++){
            pixels.push_back(box.pixel(x, y));
        }
    }
    auto brightness = [](uint32_t p){ return ((p >> 16) & 255) + ((p >> 8) & 255) + (p & 255); };
    std::nth_element(pixels.begin(), pixels.begin() + pixels.size() / 2, pixels.end(),
        [&](uint32_t a, uint32_t b){ return brightness(a) < brightness(b); });
    const uint32_t background = pixels[pixels.size() / 2];
    const size_t pad = 8;
    ImageRGB32 text(box.width() + 2 * pad, box.height() + 2 * pad);
    text.fill(0xffffffff);
    for (size_t y = 0; y < box.height(); y++){
        for (size_t x = 0; x < box.width(); x++){
            const uint32_t p = box.pixel(x, y);
            int distance = 0;
            for (int shift : {16, 8, 0}){
                distance += std::abs((int)((p >> shift) & 255) - (int)((background >> shift) & 255));
            }
            if (distance > 120){
                text.pixel(x + pad, y + pad) = 0xff000000;
            }
        }
    }
    return text;
}

// A move button's PP left, "8/25" at its right end; -1 if it cannot be
// read. The text is dark, or yellow to red as PP runs low, so text is
// whatever differs from the button's own color. `max_pp` helps when
// the OCR reads the slash as a digit.
int read_move_pp(const ImageViewRGB32& screen, const ImageFloatBox& button, int max_pp){
    const ImageViewRGB32 box = extract_box_reference(screen, ImageFloatBox{
        button.x + button.width * 0.75, button.y + button.height * 0.10,
        button.width * 0.21, button.height * 0.80});
    if (box.width() == 0 || box.height() == 0){
        return -1;
    }
    const std::string read = OCR::tesseract_ocr_read(Language::English, pp_text_image(box));
    const size_t slash = read.find('/');
    std::string digits;
    for (size_t i = 0; i < read.size() && i < slash; i++){
        if (std::isdigit((unsigned char)read[i])){
            digits.push_back(read[i]);
        }
    }
    if (slash == std::string::npos && max_pp > 0){
        // "29135" for 29/35: drop the most PP and the misread slash.
        const std::string max = std::to_string(max_pp);
        if (digits.size() <= max.size() + 1 || digits.compare(digits.size() - max.size(), max.size(), max) != 0){
            return -1;
        }
        digits.resize(digits.size() - max.size() - 1);
    }
    if (digits.empty() || digits.size() > 2){
        return -1;
    }
    return std::stoi(digits);
}

//  A box's gray levels, row by row, and the cut between text and background:
//  halfway between the background and the darkest pixel (a fixed cut thins
//  the strokes on the blue button).
struct GrayBox{
    std::vector<int> gray;
    size_t width = 0;
    size_t height = 0;
    int threshold = 0;
    bool text_in_row(size_t row) const{
        for (size_t x = 0; x < width; x++){
            if (gray[row * width + x] < threshold){
                return true;
            }
        }
        return false;
    }
};
GrayBox gray_box(const ImageViewRGB32& box){
    GrayBox ret{std::vector<int>(box.width() * box.height()), box.width(), box.height(), 0};
    for (size_t y = 0; y < box.height(); y++){
        for (size_t x = 0; x < box.width(); x++){
            const uint32_t pixel = box.pixel(x, y);
            ret.gray[y * box.width() + x] = (int)(((pixel >> 16) & 0xff) + ((pixel >> 8) & 0xff) + (pixel & 0xff)) / 3;
        }
    }
    if (ret.gray.empty()){
        // Nothing to read: a box outside the frame, or an empty image.
        return ret;
    }
    std::vector<int> sorted = ret.gray;
    std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
    const int background = sorted[sorted.size() / 2];
    const int darkest = *std::min_element(ret.gray.begin(), ret.gray.end());
    ret.threshold = (background + darkest) / 2;
    return ret;
}

//  The tallest band of text rows, [top, bottom): the name; "Effective" is smaller.
std::pair<size_t, size_t> tallest_text_band(const GrayBox& box){
    size_t band_top = 0, band_bottom = 0;
    for (size_t y = 0; y < box.height;){
        if (!box.text_in_row(y)){
            y++;
            continue;
        }
        size_t end = y;
        while (end < box.height && box.text_in_row(end)){
            end++;
        }
        if (end - y > band_bottom - band_top){
            band_top = y;
            band_bottom = end;
        }
        y = end;
    }
    return {band_top, band_bottom};
}

//  The name is dark text on a light button (grey, or light blue under the
//  cursor). Take the box right of the type icon and left of the PP, tall
//  enough for a status move's name, which sits lower: it has no "Effective"
//  line under it. Returns the slug of the known move it reads as, in the
//  story's language; "" if none.
std::string read_move_name(const ImageViewRGB32& screen, const ImageFloatBox& button){
    const ImageFloatBox name_box{button.x + button.width * 0.17, button.y + button.height * 0.08,
        button.width * 0.53, button.height * 0.80};
    const GrayBox box = gray_box(extract_box_reference(screen, name_box));
    if (box.gray.empty()){
        return "";
    }
    const auto [band_top, band_bottom] = tallest_text_band(box);
    // Black text on white, with a margin, for the OCR.
    const size_t pad = 6;
    const size_t top = band_top >= 4 ? band_top - 4 : 0;
    const size_t bottom = std::min(box.height, band_bottom + 4);
    ImageRGB32 text(box.width + 2 * pad, bottom - top + 2 * pad);
    text.fill(0xffffffff);
    for (size_t y = top; y < bottom; y++){
        for (size_t x = 0; x < box.width; x++){
            if (box.gray[y * box.width + x] < box.threshold){
                text.pixel(x + pad, y - top + pad) = 0xff000000;
            }
        }
    }
    const OCR::StringMatchResult read = move_name_matcher().match_substring_from_image(
        nullptr, story_language(), text, MOVE_NAME_MAX_LOG10P, MOVE_NAME_LOG10P_SPREAD);
    if (read.results.size() != 1){
        return "";
    }
    return read.results.begin()->second.token;
}

std::array<std::string, 4>& remembered_move_cache(){
    static std::array<std::string, 4> last_read;
    return last_read;
}

} // namespace


void apply_remembered_moves(std::vector<StoryMoveSlot>& slots, std::array<std::string, 4>& cache){
    bool switched = false;
    for (size_t i = 0; i < slots.size() && i < cache.size(); i++){
        if (!slots[i].slug.empty() && !cache[i].empty() && slots[i].slug != cache[i]){
            switched = true;
            break;
        }
    }
    if (switched){
        cache.fill("");
    }
    for (size_t i = 0; i < slots.size() && i < cache.size(); i++){
        if (slots[i].slug.empty()){
            slots[i].slug = cache[i];
        }else{
            cache[i] = slots[i].slug;
        }
    }
}

void clear_remembered_moves(){
    remembered_move_cache().fill("");
}

std::array<std::string, 4> remembered_moves(){
    return remembered_move_cache();
}

bool remembered_move_includes(std::string_view slug){
    for (const std::string& cached : remembered_move_cache()){
        if (cached == slug){
            return true;
        }
    }
    return false;
}


std::string StoryMoveSlot::describe(size_t slot) const{
    const KnownMove* known = known_move(slug);
    const KnownMove* guess = known ? nullptr : guess_unread_move(slot, pp);
    const std::string what = known || story_move(slug)
        ? slug + (known ? " (" + known->type + ", " + std::to_string(known->power) + ")" : "")
        : guess
            ? std::string("unread, ") + (guess->power > 0 ? "an attack" : "a status move") + " by slot and PP"
            : "unread";
    return what + ", PP left " + (pp < 0 ? std::string("unread") : std::to_string(pp));
}

std::optional<FoeTeam> known_foe_team(std::string_view name){
    for (const auto& [team_name, team] : FOE_TEAMS){
        if (name == team_name){
            return team;
        }
    }
    if (name == "legendary"){
        return FoeTeam{
            .pokemon = {foe_species("dialga").value_or(FoeMember{}), foe_species("palkia").value_or(FoeMember{})},
            .boss = true,
            .legendary = true,
        };
    }
    constexpr std::string_view TRAINER = "trainer:";
    if (!name.starts_with(TRAINER)){
        return std::nullopt;
    }
    name.remove_prefix(TRAINER.size());
    FoeTeam ret;
    while (!name.empty()){
        int id = 0;
        const auto [end, error] = std::from_chars(name.data(), name.data() + name.size(), id);
        const std::optional<StoryTrainer> trainer = error == std::errc() ? story_trainer(id, story_battler().starter) : std::nullopt;
        name.remove_prefix(static_cast<size_t>(end - name.data()));
        if (!trainer || (!name.empty() && (name.front() != '+' || name.size() == 1))){
            return std::nullopt;
        }
        ret.pokemon.insert(ret.pokemon.end(), trainer->team.begin(), trainer->team.end());
        ret.boss = ret.boss || trainer->boss;
        if (!name.empty()){
            name.remove_prefix(1);
        }
    }
    return ret.pokemon.empty() ? std::nullopt : std::make_optional(std::move(ret));
}

size_t choose_move(const std::vector<StoryMoveSlot>& slots, const FoeTeam& foe){
    std::vector<const KnownMove*> moves;
    for (size_t i = 0; i < slots.size(); i++){
        const KnownMove* known = known_move(slots[i].slug);
        moves.push_back(known ? known : guess_unread_move(i, slots[i].pp));
    }
    const std::vector<std::vector<std::string_view>> members = foe_members(foe, moves);
    size_t best = 0;
    double best_score = -1;
    for (size_t i = 0; i < slots.size(); i++){
        // A move with no PP left cannot be chosen; the game says so and
        // keeps the menu up.
        if (slots[i].pp == 0){
            continue;
        }
        const KnownMove* known = moves[i];
        // A move that might be either counts below any attack known for
        // sure, and an earlier one first: slot 1 is an attack for every
        // starter. Prefer starter STAB over tied Normal, keep Electric tied
        // with Normal so Shinx uses Tackle instead of Thunder Shock into
        // Ground-type Oreburgh foes, and prefer Fighting (Mach Punch) over
        // Fire (Ember).
        const std::string_view type = known ? std::string_view(known->type) : std::string_view{};
        const double score = known
            ? known->power * worst_factor(type, members) * 2
                + (type != "normal" && type != "electric" ? 1 : 0)
                + (type == "fighting" ? 1 : 0)
            : 1;
        if (score > best_score){
            best_score = score;
            best = i;
        }
    }
    return best + 1;
}

//  The rules of policy.js, which its cases hold these to (PokemonBDSP_AutoStoryTeamCases.h).
size_t choose_move(
    const std::vector<StoryMoveSlot>& slots, const OwnForm* own,
    const std::vector<FoeMember>& foes, BattleWeight weight
){
    size_t best = 0;
    double best_score = -1;
    for (size_t i = 0; i < slots.size(); i++){
        if (slots[i].pp == 0){
            continue;
        }
        const StoryMove* move = story_move(slots[i].slug);
        double score = 0.01;
        if (move){
            score = move->worth;
            if (own){
                score *= move->type == own->type1 || move->type == own->type2 ? 1.5 : 1;
                score *= static_cast<double>(move->physical ? own->attack : own->special_attack) / std::max(own->attack, own->special_attack);
            }
            double against = 0;
            for (const FoeMember& foe : foes){
                double factor = type_factor(move->type, foe) * 100 / (move->physical ? foe.defense : foe.special_defense);
                if (move->weight_base > 0){
                    factor *= static_cast<double>(foe.weight_power) / move->weight_base;
                }
                against += factor;
            }
            score *= foes.empty() ? 1 : against / static_cast<double>(foes.size());
            //  Few uses: for the battles that count.
            if (weight == BattleWeight::BOSS_NEXT && move->pp <= 10){
                score *= 0.5;
            }else if (weight != BattleWeight::BOSS && move->pp <= 5){
                score *= 0.7;
            }
        }
        if (score > best_score + 1e-9){
            best_score = score;
            best = i;
        }
    }
    return best + 1;
}

int attack_uses(const std::vector<StoryMoveSlot>& slots){
    int uses = 0;
    for (const StoryMoveSlot& slot : slots){
        const StoryMove* move = story_move(slot.slug);
        if (move == nullptr || slot.pp < 0){
            return -1;
        }
        uses += move->worth > 0 ? slot.pp : 0;
    }
    return slots.empty() ? -1 : uses;
}

std::vector<StoryMoveSlot> read_move_menu(const ImageViewRGB32& screen, const BattleMoveMenuState& moves){
    std::vector<StoryMoveSlot> slots;
    for (size_t i = 0; i < moves.move_count; i++){
        StoryMoveSlot slot;
        slot.slug = read_move_name(screen, moves.buttons[i]);
        const KnownMove* known = known_move(slot.slug);
        const StoryMove* move = story_move(slot.slug);
        slot.pp = read_move_pp(screen, moves.buttons[i], known ? known->pp : move ? move->pp : 0);
        slots.push_back(std::move(slot));
    }
    return slots;
}

size_t pick_best_move(
    VideoStream& stream, const ImageViewRGB32& screen, const BattleMoveMenuState& moves,
    const FoeTeam& foe, const std::string& label, const OwnForm* own
){
    // Keep the menu as it looked, to check the reads against.
    const std::string folder = SCREENSHOTS_PATH() + "AutoStory/moves/";
    Filesystem::create_directories(Filesystem::Path(folder));
    screen.save(folder + now_to_filestring() + "-" + label + ".png");
    std::vector<StoryMoveSlot> slots = read_move_menu(screen, moves);
    apply_remembered_moves(slots, remembered_move_cache());
    for (size_t i = 0; i < slots.size(); i++){
        stream.log("[" + label + "] Move " + std::to_string(i + 1) + ": " + slots[i].describe(i) + ".");
    }
    StoryBattler& battler = story_battler();
    battler.attacks_left = attack_uses(slots);
    const size_t best = battler.journey() && foe.members.empty()
        ? choose_move(slots, own, foe.pokemon,
            foe.boss ? BattleWeight::BOSS : battler.boss_next ? BattleWeight::BOSS_NEXT : BattleWeight::ALONE)
        : choose_move(slots, foe);
    stream.log("[" + label + "] Best move: " + std::to_string(best) + ".");
    return best;
}

std::string read_move_in_text(Logger& logger, const ImageViewRGB32& image, const std::vector<std::string>& slugs){
    const OCR::SmallDictionaryMatcher matcher(move_names(slugs));
    const OCR::StringMatchResult read = matcher.match_substring_from_image_multifiltered(
        &logger, story_language(), image, OCR::BLACK_TEXT_FILTERS(),
        MOVE_NAME_MAX_LOG10P, MOVE_NAME_LOG10P_SPREAD, 0.01, 0.50);
    return read.results.size() == 1 ? read.results.begin()->second.token : "";
}


} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation
