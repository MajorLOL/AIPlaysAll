/*  Pokemon FRLG Autostory Battles
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <set>
#include <cctype>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "Common/Cpp/CancellableScope.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/Async/InferenceSession.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/OCR/OCR_SmallDictionaryMatcher.h"
#include "CommonTools/OCR/OCR_StringMatchResult.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "AIPlaysAll/AIPlaysAll_Commentary.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_BagDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_PartyMenuDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_StartMenuDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Sounds/PokemonFRLG_ShinySoundDetector.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_PokedexRegisteredDetector.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleSelectionArrowDetector.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_OcrPreprocessing.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_ShinyColorReader.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_WildEncounterReader.h"
#include "VideoGames/PokemonFRLG/Programs/PokemonFRLG_BattleMenuNavigation.h"
#include "VideoGames/PokemonFRLG/Programs/PokemonFRLG_SafariOptimalAction.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "PokemonFRLG_AutoStoryMemory.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_GameNames.h"
#include "PokemonFRLG_AutoStoryWords.h"
#include "PokemonFRLG_AutoStoryNameMark.h"
#include "PokemonFRLG_AutoStoryQuestion.h"
#include "PokemonFRLG_AutoStorySafari.h"
#include "PokemonFRLG_AutoStoryTextLines.h"
#include "PokemonFRLG_AutoStoryBattle.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace std::chrono_literals;
using AutoStoryDex::MoveClass;
using AutoStoryDex::MoveInfo;
using AutoStoryDex::SpeciesInfo;
using AutoStoryDex::Type;


namespace{


//  Where the move names are in the FIGHT menu (game screen coordinates).
//  The names start right of the selection arrows
//  (BattleSelectionArrowDetector::box_for_option(BattleMoveOption)).
const ImageFloatBox MOVE_NAME_BOXES[4] = {
    {0.066, 0.770, 0.255, 0.070},
    {0.366, 0.770, 0.255, 0.070},
    {0.066, 0.870, 0.255, 0.070},
    {0.366, 0.870, 0.255, 0.070},
};

//  The first entry of the battle menu: "FIGHT", or "BALL" in the Safari Zone.
const ImageFloatBox MENU_FIRST_OPTION_BOX(0.560, 0.770, 0.190, 0.070);

//  The text of the battle dialog box (white text on teal).
const ImageFloatBox BATTLE_TEXT_BOX(0.045, 0.770, 0.890, 0.170);
//  The text of the white box when someone talks, outside of a battle.
const ImageFloatBox PEOPLE_TEXT_BOX(0.040, 0.745, 0.910, 0.205);

//  The name in the foe's HP box (the box WildEncounterReader reads it from):
//  from two game pixels before the name to where the level starts.
const ImageFloatBox FOE_NAME_BOX(0.075, 0.120, 0.260, 0.063);


ImageViewRGB32 game_box(const ImageViewRGB32& frame, const ImageFloatBox& box){
    ImageViewRGB32 game_screen = extract_box_reference(frame, GameSettings::instance().GAME_BOX);
    return extract_box_reference(game_screen, box);
}

//  How many pixels of the frame one pixel of the game is high.
double pixels_per_game_pixel(const ImageViewRGB32& frame){
    return (double)extract_box_reference(frame, GameSettings::instance().GAME_BOX).height() / 160.0;
}

}   //  namespace (readers below are declared in the header: tests read pictures with them)


std::string read_story_letters(Language language, const ImageViewRGB32& black_white, double game_pixel){
    //  Tesseract, the other text reading of the settings, finds the lines itself.
    std::string text;
    AutoStoryTextLines::Lines found;
    if (GlobalSettings::instance().OCR_LIBRARY == OcrLibrary::PADDLE_OCR){
        found = AutoStoryTextLines::find_lines(
            black_white.data(), black_white.width(), black_white.height(), black_white.bytes_per_row(), game_pixel
        );
    }
    if (found.is_text){
        for (const AutoStoryTextLines::Line& line : found.lines){
            text += (text.empty() ? "" : " ") + OCR::ocr_read(
                language,
                black_white.sub_image(line.min_x, line.min_y, line.max_x - line.min_x, line.max_y - line.min_y),
                OCR::PageSegMode::SINGLE_LINE
            );
        }
    }else{
        text = OCR::ocr_read(language, black_white, OCR::PageSegMode::SINGLE_BLOCK);
    }
    //  Lower case, the accents of the other languages gone (story_says()).
    return story_fold(text);
}


//  An HP bar in a single battle: 48 GBA pixels from x = "left", rows "top"
//  to "bottom". Each column is filled (green, yellow or red) or empty (dark
//  grey-green), filled ones first. Returns the filled part, or -1 if no
//  such bar shows there (the box sliding in, the level-up window over it,
//  not a battle). The player's Pokemon: its box at the bottom right, from
//  x = 174, rows 91 to 93.
double read_hp_bar(const ImageViewRGB32& frame, double left, double top, double bottom){
    ImageViewRGB32 game = extract_box_reference(frame, GameSettings::instance().GAME_BOX);
    const size_t width = game.width();
    const size_t height = game.height();
    if (width < 240 || height < 160){
        return -1;
    }
    const double sx = (double)width / 240.0;
    const double sy = (double)height / 160.0;
    const size_t y0 = (size_t)(top * sy);
    const size_t y1 = std::max(y0 + 1, (size_t)(bottom * sy));
    int filled = 0;
    int empty = 0;
    int unknown = 0;
    int out_of_order = 0;
    for (int c = 0; c < 48; c++){
        const size_t x0 = (size_t)((left + c + 0.25) * sx);
        const size_t x1 = std::max(x0 + 1, (size_t)((left + c + 0.75) * sx));
        uint64_t sum[3] = {0, 0, 0};
        uint64_t count = 0;
        for (size_t y = y0; y < y1 && y < height; y++){
            for (size_t x = x0; x < x1 && x < width; x++){
                const uint32_t pixel = game.pixel(x, y);
                sum[0] += (pixel >> 16) & 0xff;
                sum[1] += (pixel >> 8) & 0xff;
                sum[2] += pixel & 0xff;
                count++;
            }
        }
        if (count == 0){
            return -1;
        }
        const int r = (int)(sum[0] / count);
        const int g = (int)(sum[1] / count);
        const int b = (int)(sum[2] / count);
        const int high = std::max({r, g, b});
        const int low = std::min({r, g, b});
        if (high - low > 50 && high > 150){
            filled++;
            if (empty > 0){
                out_of_order++;
            }
        }else if (high < 140 && high - low < 50 && g >= r && g + 10 >= b){
            empty++;
        }else{
            unknown++;
        }
    }
    if (unknown > 3 || out_of_order > 1 || filled + empty == 0){
        return -1;
    }
    return (double)filled / (double)(filled + empty);
}
double read_player_hp(const ImageViewRGB32& frame){
    return read_hp_bar(frame, 174, 91.3, 93.7);
}
//  The same while the list of moves is open, for the commentator of the stream.
//  The box goes up and down by a pixel there: two of the bar's three rows are in
//  the same place either way.
double read_player_hp_in_list(const ImageViewRGB32& frame){
    const double hp = read_player_hp(frame);
    return hp >= 0 ? hp : read_hp_bar(frame, 174, 92.2, 93.8);
}
//  The foe's, in its box at the top left: 48 pixels from x = 52, rows 34
//  to 36.
double read_foe_hp(const ImageViewRGB32& frame){
    return read_hp_bar(frame, 52, 33.8, 36.2);
}

bool both_hp_boxes(const ImageViewRGB32& frame){
    ImageViewRGB32 game = extract_box_reference(frame, GameSettings::instance().GAME_BOX);
    const size_t width = game.width();
    const size_t height = game.height();
    if (width < 240 || height < 160){
        return false;
    }
    //  The cream of the box, in the margin left of the bar: nothing is ever
    //  drawn there.
    auto cream = [&](int left, int top, int right, int bottom){
        int found = 0;
        int total = 0;
        for (int y = top; y <= bottom; y++){
            for (int x = left; x <= right; x++){
                const size_t px = std::min(width - 1, (size_t)((x + 0.5) * (double)width / 240.0));
                const size_t py = std::min(height - 1, (size_t)((y + 0.5) * (double)height / 160.0));
                const uint32_t p = game.pixel(px, py);
                found += ((p >> 16) & 0xff) > 200 && ((p >> 8) & 0xff) > 200 && (p & 0xff) > 150 ? 1 : 0;
                total++;
            }
        }
        return found * 10 >= total * 9;
    };
    return cream(15, 31, 18, 37) && cream(148, 89, 154, 94) &&
        read_foe_hp(frame) >= 0 && read_player_hp(frame) > 0;
}

//  The ball mark in the foe's box (wild battles): the game draws it when the
//  species is caught already (TryAddPokeballIconToHealthbox: tile 8 of the
//  HP bar sprite, an 8x8 subsprite 32 pixels left of the bar sprite's
//  center, so x = 20 to 27, rows 30 to 37; the bar is at x = 52 to 99 of
//  the same rows). The box is cream there, the ball has a dark outline and
//  a red top. Returns 1 (the mark), 0 (the box without it), -1 (no box
//  there). Only at the start of a battle: a status (PSN...) clears it.
int read_caught_mark(const ImageViewRGB32& frame){
    ImageViewRGB32 game = extract_box_reference(frame, GameSettings::instance().GAME_BOX);
    const size_t width = game.width();
    const size_t height = game.height();
    if (width < 240 || height < 160){
        return -1;
    }
    const double sx = (double)width / 240.0;
    const double sy = (double)height / 160.0;
    auto cream = [&](int x, int y){
        const size_t px = std::min(width - 1, (size_t)((x + 0.5) * sx));
        const size_t py = std::min(height - 1, (size_t)((y + 0.5) * sy));
        const uint32_t p = game.pixel(px, py);
        return ((p >> 16) & 0xff) > 200 && ((p >> 8) & 0xff) > 200 && (p & 0xff) > 150;
    };
    //  The box around it: cream left and right of the mark.
    int box = 0;
    int box_total = 0;
    for (int y = 31; y <= 37; y++){
        for (int x = 15; x <= 34; x++){
            if (x >= 20 && x <= 27){
                continue;
            }
            box_total++;
            box += cream(x, y) ? 1 : 0;
        }
    }
    if (box * 10 < box_total * 9){
        return -1;
    }
    //  The mark: 7 x 7 pixels, about 25 of them not cream.
    int marked = 0;
    for (int y = 31; y <= 37; y++){
        for (int x = 20; x <= 26; x++){
            marked += cream(x, y) ? 0 : 1;
        }
    }
    if (marked >= 15){
        return 1;
    }
    if (marked <= 2){
        return 0;
    }
    return -1;
}

//  A status takes the place of the ball mark: an icon of 20 x 8 pixels from
//  (20, 30), white letters on a color of its own. Paralyzed: a dark yellow (red
//  and green alike, next to no blue). The box itself is cream (some blue less),
//  the others are purple, gray, blue and red.
int read_foe_paralyzed(const ImageViewRGB32& frame){
    ImageViewRGB32 game = extract_box_reference(frame, GameSettings::instance().GAME_BOX);
    const size_t width = game.width();
    const size_t height = game.height();
    if (width < 240 || height < 160){
        return -1;
    }
    const double sx = (double)width / 240.0;
    const double sy = (double)height / 160.0;
    int yellow = 0;
    int total = 0;
    for (int y = 31; y <= 36; y++){
        for (int x = 21; x <= 38; x++){
            const size_t px = std::min(width - 1, (size_t)((x + 0.5) * sx));
            const size_t py = std::min(height - 1, (size_t)((y + 0.5) * sy));
            const uint32_t p = game.pixel(px, py);
            const int r = (int)((p >> 16) & 0xff);
            const int g = (int)((p >> 8) & 0xff);
            const int b = (int)(p & 0xff);
            total++;
            yellow += std::min(r, g) > 90 && std::abs(r - g) < 60 && b * 2 < std::min(r, g) ? 1 : 0;
        }
    }
    if (yellow * 4 >= total){
        return 1;
    }
    return read_foe_hp(frame) < 0 ? -1 : 0;
}


namespace{


//  Dictionary of all move names (English). Tokens are "m<index>".
const OCR::SmallDictionaryMatcher& move_matcher(){
    static const OCR::SmallDictionaryMatcher matcher = [](){
        JsonObject english;
        const std::vector<MoveInfo>& moves = AutoStoryDex::moves();
        for (size_t i = 0; i < moves.size(); i++){
            JsonArray names;
            names.push_back(JsonValue(std::string(moves[i].name)));
            english["m" + std::to_string(i)] = JsonValue(std::move(names));
        }
        JsonObject root;
        root["eng"] = JsonValue(std::move(english));
        //  The same moves by their names in the other languages of the game.
        game_names_add_languages(root, GameNameKind::MOVE);
        return OCR::SmallDictionaryMatcher(root);
    }();
    return matcher;
}

int token_to_move(const std::string& token){
    if (token.size() < 2 || token[0] != 'm'){
        return -1;
    }
    int index = std::atoi(token.c_str() + 1);
    if (index < 0 || (size_t)index >= AutoStoryDex::moves().size()){
        return -1;
    }
    return index;
}

int read_move_name(Logger& logger, const ImageViewRGB32& image, const std::vector<OCR::TextColorRange>& filters){
    ImageRGB32 ready = preprocess_for_ocr(image);
    OCR::StringMatchResult result = move_matcher().match_substring_from_image_multifiltered(
        &logger, story_language(), ready, filters, -1.0, 0.5, 0.01, 0.50
    );
    if (result.results.empty()){
        return -1;
    }
    if (result.results.size() == 1){
        return token_to_move(result.results.begin()->second.token);
    }
    //  Several moves about as likely: the one whose name is closest to the
    //  letters read (then the most likely). The matcher's score gave GROWL
    //  ("GROHL") and FLAIL ("IFILL", from another color filter) the same
    //  value, and the first was taken: FLAIL, which Bulbasaur does not have,
    //  over and over against a PIDGEY (build 0.2.0.137, four times fainted).
    auto letters = [](const std::string& text){
        std::string out;
        for (char c : text){
            if (std::isalpha((unsigned char)c)){
                out += (char)std::toupper((unsigned char)c);
            }
        }
        return out;
    };
    auto distance = [](const std::string& a, const std::string& b){
        std::vector<size_t> row(b.size() + 1);
        for (size_t j = 0; j <= b.size(); j++){
            row[j] = j;
        }
        for (size_t i = 1; i <= a.size(); i++){
            size_t diagonal = row[0];
            row[0] = i;
            for (size_t j = 1; j <= b.size(); j++){
                const size_t above = row[j];
                row[j] = std::min({row[j] + 1, row[j - 1] + 1, diagonal + (a[i - 1] == b[j - 1] ? 0 : 1)});
                diagonal = above;
            }
        }
        return row[b.size()];
    };
    int best = -1;
    double best_distance = 0;
    for (const auto& item : result.results){     //  (most likely first)
        const int move = token_to_move(item.second.token);
        if (move < 0){
            continue;
        }
        const std::string name = letters(AutoStoryDex::moves()[(size_t)move].name);
        const std::string read = letters(item.second.original_text);
        const double d = (double)distance(read, name) / (double)std::max<size_t>(1, std::max(read.size(), name.size()));
        if (best < 0 || d < best_distance){
            best = move;
            best_distance = d;
        }
    }
    return best;
}

//  A slot of the FIGHT menu without a move: the game draws a "-" there, 5 by 1
//  of its pixels in a box of 61 by 11. (A letter is 5 or more high.) The text
//  reading makes nothing of it, and wrote "no matches" in red at every turn of
//  a Pokemon with fewer than four moves: a tester took it for the reason of the
//  lost battles, and it stood in the report as the first error of the run
//  (26 December 2026).
bool move_slot_empty(const ImageViewRGB32& box){
    const size_t width = box.width(), height = box.height();
    auto brightness = [&](size_t x, size_t y) -> uint32_t{
        const uint32_t p = box.pixel(x, y);
        return ((p >> 16) & 0xff) + ((p >> 8) & 0xff) + (p & 0xff);
    };
    uint32_t brightest = 0;
    for (size_t y = 0; y < height; y++){
        for (size_t x = 0; x < width; x++){
            brightest = std::max(brightest, brightness(x, y));
        }
    }
    size_t left = width, right = 0, top = height, bottom = 0;
    for (size_t y = 0; y < height; y++){
        for (size_t x = 0; x < width; x++){
            if (brightness(x, y) * 10 >= brightest * 6){
                continue;
            }
            left = std::min(left, x);
            right = std::max(right, x);
            top = std::min(top, y);
            bottom = std::max(bottom, y);
        }
    }
    if (left > right || top > bottom){
        return false;       //  Nothing drawn (yet).
    }
    return (right - left + 1) * 100 <= width * 15 && (bottom - top + 1) * 100 <= height * 30;
}

//  Whether at least one move name of the FIGHT menu can be read: the move
//  list is really open. (Its arrow detector also fires on some overworld
//  scenes, Route 9: the D-pad presses that pick a move would walk then.)
bool move_names_readable(ConsoleHandle& console){
    VideoSnapshot screen = console.video().snapshot();
    for (int i = 0; i < 4; i++){
        ImageViewRGB32 box = game_box(screen, MOVE_NAME_BOXES[i]);
        if (!move_slot_empty(box) && read_move_name(console.logger(), box, DARK_TEXT_FILTERS()) >= 0){
            return true;
        }
    }
    return false;
}

//  A move name's box as 64 by 8 cells of mean brightness: enough to tell
//  one name from another (a letter covers some 1.5 cells across), coarse
//  enough that the video's noise averages out.
std::vector<uint8_t> move_name_look(const ImageViewRGB32& box){
    const size_t W = 64, H = 8;
    std::vector<uint8_t> out;
    const size_t width = box.width(), height = box.height();
    if (width < W || height < H){
        return out;
    }
    out.resize(W * H);
    for (size_t cy = 0; cy < H; cy++){
        const size_t y0 = cy * height / H, y1 = (cy + 1) * height / H;
        for (size_t cx = 0; cx < W; cx++){
            const size_t x0 = cx * width / W, x1 = (cx + 1) * width / W;
            uint64_t sum = 0, n = 0;
            for (size_t y = y0; y < y1; y++){
                for (size_t x = x0; x < x1; x++){
                    const uint32_t p = box.pixel(x, y);
                    sum += ((p >> 16) & 0xff) + ((p >> 8) & 0xff) + (p & 0xff);
                    n += 3;
                }
            }
            out[cy * W + cx] = (uint8_t)(n == 0 ? 0 : sum / n);
        }
    }
    return out;
}
//  The same name as before: every cell within the video's noise. Another
//  name differs by whole letters (a cell of a letter's stroke against the
//  background: 100 and more).
bool same_move_name_look(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b){
    if (a.empty() || a.size() != b.size()){
        return false;
    }
    uint64_t total = 0;
    for (size_t i = 0; i < a.size(); i++){
        const int d = std::abs((int)a[i] - (int)b[i]);
        if (d > 40){
            return false;
        }
        total += (uint64_t)d;
    }
    return total <= 4 * a.size();
}

//  Read the four move names of the FIGHT menu. A name that looks as it did
//  when it was last read is that move again: not read again.
void read_fight_menu(ConsoleHandle& console, StoryBattleMemory& memory){
    StoryMemoryScope memory_scope("reading moves");
    VideoSnapshot screen = console.video().snapshot();
    std::string log = "Moves:";
    int reused = 0;
    for (int i = 0; i < 4; i++){
        ImageViewRGB32 box = game_box(screen, MOVE_NAME_BOXES[i]);
        std::vector<uint8_t> look = move_name_look(box);
        int move;
        if (memory.move_name_read[i] >= 0 && same_move_name_look(look, memory.move_name_look[i])){
            move = memory.move_name_read[i];
            reused++;
        }else{
            move = move_slot_empty(box) ? -1 : read_move_name(console.logger(), box, DARK_TEXT_FILTERS());
            memory.move_name_look[i] = std::move(look);
            memory.move_name_read[i] = move;
        }
        memory.moves[i] = move;
        log += " [";
        log += move < 0 ? std::string("-") : std::string(AutoStoryDex::moves()[(size_t)move].name);
        log += "]";
    }
    if (reused > 0){
        memory.move_names_reused += (uint64_t)reused;
        log += " (" + std::to_string(reused) + " of 4 as last read: the same picture)";
    }
    console.log(log);
}

const SpeciesInfo* find_species(const std::string& slug){
    for (const SpeciesInfo& info : AutoStoryDex::species()){
        if (slug == info.slug){
            return &info;
        }
    }
    return nullptr;
}

}   //  namespace (declared in the header: the tests use them)
int story_legendary_level(const std::string& slug){
    //  The levels of the game's own encounters (FireRed/LeafGreen).
    static const std::map<std::string, int> LEVELS{
        {"articuno", 50}, {"zapdos", 50}, {"moltres", 50},
        {"raikou", 50}, {"entei", 50}, {"suicune", 50},
        {"mewtwo", 70}, {"lugia", 70}, {"ho-oh", 70},
        {"deoxys", 30},
    };
    auto it = LEVELS.find(slug);
    return it == LEVELS.end() ? 0 : it->second;
}
double fixed_damage_share(const std::string& slug, int damage){
    const int level = story_legendary_level(slug);
    const SpeciesInfo* info = find_species(slug);
    if (level <= 0 || info == nullptr || info->hp == 0 || damage <= 0){
        return -1;
    }
    //  The least HP at this level: no IVs, no EVs.
    const int least_hp = 2 * info->hp * level / 100 + level + 10;
    return (double)damage / least_hp;
}
bool fixed_damage_hit_safe(double foe_hp, double share){
    return foe_hp >= 0 && share > 0 && foe_hp - share >= 2.0 / 48;
}
bool story_weaken_hit_safe(double foe_hp, double drop, bool first){
    //  A quarter more for the random factor, and 6% left.
    return drop >= 0 ? foe_hp - drop * 1.25 > 0.06 : first || foe_hp >= 0.6;
}
bool story_weaken_more(double foe_hp){
    //  catch rate 3 * 2 (ULTRA BALL) * (3 * max - 2 * HP) / (3 * max), in
    //  whole numbers: 2, with at most 75% of its HP 3, 50% 4 and 25% 5, which
    //  is 0.8, 1.2, 1.6 and 2.1% a ball. Under a quarter nothing more is won.
    //  (The HP bar has 48 pixels, and 12 of them are 25 to 27%.)
    return foe_hp > 0.24;
}
bool story_legendary_heals(const std::string& slug){
    return slug == "mewtwo" || slug == "ho-oh" || slug == "lugia";
}
bool story_weaken_worth(const std::string& slug, double drop){
    //  RECOVER, a quarter of MEWTWO's turns, gives half its HP back. LAPRAS
    //  took 2 to 6% a hit with ROCK SMASH, for five turns, and fainted from
    //  it (30 December 2026). Simulated with that team: 7% less time until it
    //  is caught without hits like those.
    return drop < 0 || drop >= 0.15 || !story_legendary_heals(slug);
}
bool fixed_damage_line(const std::set<std::string>& line){
    for (const char* slug : {"voltorb", "electrode", "magnemite", "magneton", "dratini", "dragonair", "dragonite", "gyarados"}){
        if (line.count(slug) != 0){
            return true;
        }
    }
    return false;
}

namespace{


const std::set<std::string>& all_species_slugs(){
    static const std::set<std::string> slugs = [](){
        std::set<std::string> ret;
        for (const SpeciesInfo& info : AutoStoryDex::species()){
            ret.insert(info.slug);
        }
        return ret;
    }();
    return slugs;
}

//  Made once: making a name reader for some of the species loads the name
//  lists of every language.
const Pokemon::PokemonNameReader& species_name_reader(){
    static const Pokemon::PokemonNameReader reader(all_species_slugs());
    return reader;
}

//  The mark at the end of the name in the foe's HP box: the male or the
//  female one of the two NIDORANs. "seen": the name's last glyph, for the
//  log. (The box has the game's small font, five by seven pixels a mark.
//  Pokemon Automation's read_nidoran_symbol() is for the larger font of the
//  summary and of the PC box.)
AutoStoryNameMark::Mark read_name_mark(const ImageViewRGB32& frame, std::string& seen){
    seen.clear();
    ImageViewRGB32 game = extract_box_reference(frame, GameSettings::instance().GAME_BOX);
    if (!game || game.width() < 240){
        return AutoStoryNameMark::Mark::NOT_TOLD;
    }
    ImageViewRGB32 name = extract_box_reference(game, FOE_NAME_BOX);
    if (!name){
        return AutoStoryNameMark::Mark::NOT_TOLD;
    }
    return AutoStoryNameMark::read_mark(
        name.data(), name.width(), name.height(), name.bytes_per_row(),
        (double)game.width() / 240.0, &seen
    );
}

//  What the text reading makes of the name in the foe's HP box, as it
//  stands: in upper case, without spaces. (The reading of
//  WildEncounterReader, which keeps the species only.)
std::string read_name_text(ConsoleHandle& console, const ImageViewRGB32& frame){
    ImageViewRGB32 game = extract_box_reference(frame, GameSettings::instance().GAME_BOX);
    if (!game){
        return std::string();
    }
    ImageViewRGB32 name = extract_box_reference(game, FOE_NAME_BOX);
    if (!name){
        return std::string();
    }
    ImageRGB32 ready = preprocess_for_ocr(name);
    OCR::StringMatchResult result = species_name_reader().read_substring(
        console.logger(), story_language(), ready,
        DARK_TEXT_FILTERS(),
        0.01, 0.50, WildEncounterReader::MAX_LOG10P
    );
    std::string text;
    if (!result.results.empty()){
        for (char c : result.results.begin()->second.original_text){
            if (!std::isspace((unsigned char)c)){
                text += (char)std::toupper((unsigned char)c);
            }
        }
    }
    return text;
}

namespace{
//  The names in the foe's HP box read before, by how they looked: a name
//  that looks the same is the same species, not read again (the reading
//  takes some 0.6 s, at the start of every battle; on a route the same few
//  species come again and again). Only names that were read as a species,
//  and never one of the two NIDORANs (the same name but for its mark).
//  A name with another gender mark, or one taken mid-slide, looks other:
//  it is read as before.
struct FoeNameSeen{
    std::vector<uint8_t> look;
    std::string slug;
};
std::mutex foe_names_lock;
std::vector<FoeNameSeen> foe_names_seen;
const size_t FOE_NAMES_KEPT = 24;

std::vector<uint8_t> foe_name_look(const ImageViewRGB32& frame){
    ImageViewRGB32 game = extract_box_reference(frame, GameSettings::instance().GAME_BOX);
    if (!game){
        return {};
    }
    ImageViewRGB32 name = extract_box_reference(game, FOE_NAME_BOX);
    if (!name){
        return {};
    }
    return move_name_look(name);
}
std::string foe_name_known(const std::vector<uint8_t>& look){
    if (look.empty()){
        return std::string();
    }
    std::lock_guard<std::mutex> lg(foe_names_lock);
    for (const FoeNameSeen& seen : foe_names_seen){
        if (same_move_name_look(look, seen.look)){
            return seen.slug;
        }
    }
    return std::string();
}
void foe_name_remember(std::vector<uint8_t> look, const std::string& slug){
    if (look.empty() || slug.empty() || slug == "nidoran-f" || slug == "nidoran-m"){
        return;
    }
    std::lock_guard<std::mutex> lg(foe_names_lock);
    if (foe_names_seen.size() >= FOE_NAMES_KEPT){
        foe_names_seen.erase(foe_names_seen.begin());
    }
    foe_names_seen.push_back(FoeNameSeen{std::move(look), slug});
}
}

//  Read the opponent's species from its HP box (top left). "mark_told": it
//  is one of the two NIDORANs, and the mark at the end of its name told
//  which (the mark itself, or what the text reading made of it).
const SpeciesInfo* read_opponent(
    ConsoleHandle& console, std::string& slug, const std::string& known = std::string(),
    bool* mark_told = nullptr
){
    StoryMemoryScope memory_scope("reading species");
    if (mark_told != nullptr){
        *mark_told = false;
    }
    VideoSnapshot screen = console.video().snapshot();
    std::vector<uint8_t> look = screen ? foe_name_look(screen) : std::vector<uint8_t>();
    const std::string seen_before = known.empty() ? foe_name_known(look) : std::string();
    if (!seen_before.empty()){
        const SpeciesInfo* info = find_species(seen_before);
        if (info != nullptr){
            slug = seen_before;
            console.log(std::string("Opponent: ") + info->name + " (as last read: the same picture).");
            return info;
        }
    }
    WildEncounterReader reader(COLOR_RED);
    PokemonFRLG_WildEncounter encounter = reader.read_encounter_with_reader(
        console.logger(), story_language(), screen, species_name_reader()
    );
    slug = encounter.name;
    if (!known.empty() && slug != known){
        //  A legendary step: the scene says which Pokemon it is. The name
        //  can read as another one (Mewtwo: "MEHTHO", MEOWTH as likely).
        const SpeciesInfo* legendary = find_species(known);
        if (legendary != nullptr){
            console.log(
                std::string("Opponent: ") + legendary->name + " (the legendary Pokemon of this step; the name read as \"" +
                slug + "\")."
            );
            slug = known;
            return legendary;
        }
    }
    if (slug == "nidoran-f" || slug == "nidoran-m"){
        //  The two NIDORANs have the same name but for its last sign, the
        //  male or the female mark, and the text reading gives the same
        //  species for both (the first of the two: the female one). The
        //  mark itself tells them apart.
        using AutoStoryNameMark::Mark;
        std::string seen;
        const Mark mark = screen ? read_name_mark(screen, seen) : Mark::NOT_TOLD;
        if (seen.empty()){
            seen = "nothing";
        }
        //  The text reading only has a say where the mark was not made out
        //  (which_nidoran()).
        const std::string text = screen ? read_name_text(console, screen) : std::string();
        const std::string text_seen = "the text reading: \"" + text + "\"";
        const Mark which = AutoStoryNameMark::which_nidoran(mark, text);
        if (which == Mark::NOT_TOLD){
            console.log(
                "Opponent: NIDORAN, the male or the female one: the mark at the end of its name was not read "
                "(seen: " + seen + "; " + text_seen + ").",
                COLOR_ORANGE
            );
            return find_species(slug);
        }
        const bool male = which == Mark::MALE;
        if (mark == Mark::NOT_TOLD){
            console.log(
                std::string("Opponent: NIDORAN, the ") + (male ? "male" : "female") + " one (" + text_seen +
                "; the mark itself was not made out, seen: " + seen + ").",
                COLOR_ORANGE
            );
        }else{
            console.log(
                std::string("Opponent: NIDORAN, the ") + (male ? "male" : "female") +
                " one (the mark at the end of its name: " + seen + "; " + text_seen + ")."
            );
        }
        slug = male ? "nidoran-m" : "nidoran-f";
        if (mark_told != nullptr){
            *mark_told = true;
        }
        return find_species(slug);
    }
    const SpeciesInfo* info = find_species(slug);
    if (info != nullptr){
        console.log(std::string("Opponent: ") + info->name);
        if (known.empty()){
            foe_name_remember(std::move(look), slug);
        }
    }else{
        console.log("Opponent: not read.", COLOR_ORANGE);
    }
    return info;
}

//  The same, of a picture taken before (the text may be gone from the
//  screen by now).
std::string read_text(const ImageViewRGB32& frame, const ImageFloatBox& box, bool bright, Language language = Language::None){
    if (language == Language::None){
        language = story_language();
    }
    if (frame.width() == 0 || frame.height() == 0){
        return "";
    }
    StoryMemoryScope memory_scope("reading text");
    ImageViewRGB32 image = game_box(frame, box);
    //  The OCR wants dark text on a light background: the text pixels
    //  become black, everything else white.
    ImageRGB32 bw = bright
        ? to_blackwhite_rgb32_range(image, true, combine_rgb(180, 180, 180), combine_rgb(255, 255, 255))
        : to_blackwhite_rgb32_range(image, true, combine_rgb(0, 0, 0), combine_rgb(128, 128, 128));
    return read_story_letters(language, bw, pixels_per_game_pixel(frame));
}

std::string read_text(ConsoleHandle& console, const ImageFloatBox& box, bool bright, Language language = Language::None){
    VideoSnapshot screen = console.video().snapshot();
    return screen ? read_text(screen, box, bright, language) : "";
}

bool menu_is_safari(ConsoleHandle& console){
    std::string text = read_text(console, MENU_FIRST_OPTION_BOX, false);
    return story_says(text, "ball");
}


//  LEVITATE is the only ability of these species: GROUND moves never hit them.
//  (Agatha's GENGARs and HAUNTER are POISON types, and by the types alone
//  EARTHQUAKE is the best move against them.)
bool levitates(const char* slug){
    static const std::set<std::string> species{
        "gastly", "haunter", "gengar", "koffing", "weezing", "misdreavus", "unown", "baltoy", "claydol", "vibrava",
        "flygon", "lunatone", "solrock", "duskull", "latias", "latios", "chimecho",
    };
    return species.count(slug) != 0;
}

double effectiveness(Type move_type, const SpeciesInfo* opponent){
    if (opponent == nullptr){
        return 1.0;
    }
    if (move_type == Type::GROUND && levitates(opponent->slug)){
        return 0;
    }
    double m = AutoStoryDex::type_multiplier_x10(move_type, opponent->type1) / 10.0;
    if (opponent->type2 != opponent->type1){
        m *= AutoStoryDex::type_multiplier_x10(move_type, opponent->type2) / 10.0;
    }
    return m;
}

double type_effect(Type move_type, Type type1, Type type2){
    double m = AutoStoryDex::type_multiplier_x10(move_type, type1) / 10.0;
    if (type2 != type1){
        m *= AutoStoryDex::type_multiplier_x10(move_type, type2) / 10.0;
    }
    return m;
}

//  The types the moves of the Elite Four's and the Champion's Pokemon hit
//  with (src/data/trainer_parties.h, all three Champion teams). Others: the
//  types of the species.
const std::vector<Type>* league_attacks(const std::string& slug){
    static const std::map<std::string, std::vector<Type>> table{
        {"aerodactyl", {Type::FLYING, Type::NORMAL, Type::ROCK}},
        {"alakazam", {Type::PSYCHIC}},
        {"arbok", {Type::DARK, Type::POISON, Type::STEEL}},
        {"arcanine", {Type::DARK, Type::FIRE, Type::NORMAL}},
        {"blastoise", {Type::DARK, Type::NORMAL, Type::WATER}},
        {"charizard", {Type::FIRE, Type::FLYING, Type::NORMAL}},
        {"cloyster", {Type::WATER}},
        {"dewgong", {Type::ICE, Type::WATER}},
        {"dragonair", {Type::DRAGON, Type::NORMAL}},
        {"dragonite", {Type::DRAGON, Type::FLYING, Type::NORMAL}},
        {"exeggutor", {Type::GRASS, Type::NORMAL}},
        {"gengar", {Type::GHOST, Type::POISON}},
        {"golbat", {Type::DARK, Type::FLYING, Type::POISON}},
        {"gyarados", {Type::DARK, Type::DRAGON, Type::NORMAL, Type::WATER}},
        {"hitmonchan", {Type::FIGHTING, Type::ROCK}},
        {"hitmonlee", {Type::FIGHTING, Type::NORMAL}},
        {"jynx", {Type::ICE, Type::NORMAL}},
        {"lapras", {Type::ICE, Type::NORMAL, Type::WATER}},
        {"machamp", {Type::FIGHTING, Type::ROCK}},
        {"onix", {Type::GROUND, Type::NORMAL, Type::ROCK, Type::STEEL}},
        {"pidgeot", {Type::FLYING}},
        {"rhydon", {Type::GROUND, Type::NORMAL, Type::ROCK}},
        {"slowbro", {Type::ICE, Type::WATER}},
        {"venusaur", {Type::GRASS}},
    };
    auto iter = table.find(slug);
    return iter == table.end() ? nullptr : &iter->second;
}

//  How well a team member does against "foe": its best hit on the foe
//  over the foe's best hit on it (by types, same-type bonus included).
double team_score(const StoryTeamMember& member, const SpeciesInfo* foe){
    if (foe == nullptr){
        return member.strength;
    }
    double offense = 0.25;
    for (Type t : member.attacks){
        double e = effectiveness(t, foe);
        if (t == member.type1 || t == member.type2){
            e *= 1.5;
        }
        offense = std::max(offense, e);
    }
    std::vector<Type> foe_attacks{foe->type1, foe->type2};
    const std::vector<Type>* known = league_attacks(foe->slug);
    if (known != nullptr){
        foe_attacks = *known;
    }
    double defense = 0.25;
    for (Type t : foe_attacks){
        double e = type_effect(t, member.type1, member.type2);
        if (t == foe->type1 || t == foe->type2){
            e *= 1.5;
        }
        defense = std::max(defense, e);
    }
    return member.strength * offense / defense;
}

//  The species named in a text ("LORELEI is about to use DEWGONG."):
//  the longest name found in it.
const SpeciesInfo* species_in_text(const std::string& text){
    const SpeciesInfo* best = nullptr;
    size_t best_length = 0;
    for (const SpeciesInfo& info : AutoStoryDex::species()){
        std::string name;
        for (const char* c = info.name; *c; c++){
            name += (char)std::tolower((unsigned char)*c);
        }
        if (name.size() >= 3 && name.size() > best_length && text.find(name) != std::string::npos){
            best = &info;
            best_length = name.size();
        }
    }
    return best;
}

double base_damage(const MoveInfo& move){
    switch (move.move_class){
    case MoveClass::DAMAGE:         return move.power;
    case MoveClass::STATUS:         return 0;
    case MoveClass::LEVEL_DAMAGE:   return 70;
    case MoveClass::FIXED_40:       return 45;
    case MoveClass::FIXED_20:       return 25;
    case MoveClass::AVOID:          return 0;
    case MoveClass::WEAK:           return move.power * 0.5;
    case MoveClass::HALF:           return move.power * 0.5;
    case MoveClass::TIMES_2:        return move.power * 2.0;
    case MoveClass::TIMES_3:        return move.power * 3.0;
    case MoveClass::RECOIL:         return move.power * 0.85;
    case MoveClass::VARIABLE:       return 50;
    }
    return 0;
}

bool type_ignores_matchups(MoveClass c){
    return c == MoveClass::LEVEL_DAMAGE || c == MoveClass::FIXED_40 || c == MoveClass::FIXED_20;
}

//  Stats at a level (IVs 15, no EVs).
int stat_at(int base, int level){
    return (2 * base + 15) * level / 100 + 5;
}
int hp_at(int base, int level){
    return (2 * base + 15) * level / 100 + level + 10;
}
bool physical_type(Type t){
    switch (t){
    case Type::NORMAL: case Type::FIGHTING: case Type::FLYING: case Type::POISON: case Type::GROUND:
    case Type::ROCK: case Type::BUG: case Type::GHOST: case Type::STEEL:
        return true;
    default:
        return false;
    }
}

//  Damage of a move by the Gen 3 formula (without the random factor and
//  crits), times its accuracy: the attacker's species and level from
//  "settings", against a foe with the given level, base defenses and type
//  multiplier. Fixed-damage moves do what they do.
double damage_estimate(
    int move, const StoryBattleSettings& settings,
    int foe_level, int foe_defense, int foe_sp_defense, double effect
){
    const MoveInfo& info = AutoStoryDex::moves()[(size_t)move];
    const SpeciesInfo& me = *settings.lead_species;
    const int level = settings.lead_level;
    double damage = 0;
    switch (info.move_class){
    case MoveClass::STATUS:
    case MoveClass::AVOID:
        return 0;
    case MoveClass::FIXED_20:
        damage = effect == 0 ? 0 : 20;
        break;
    case MoveClass::FIXED_40:
        damage = effect == 0 ? 0 : 40;
        break;
    case MoveClass::LEVEL_DAMAGE:
        damage = effect == 0 ? 0 : level;
        break;
    default:{
        const bool physical = physical_type(info.type);
        const double attack = stat_at(physical ? me.attack : me.sp_attack, level);
        const double defense = stat_at(physical ? foe_defense : foe_sp_defense, foe_level);
        damage = ((2.0 * level / 5 + 2) * base_damage(info) * attack / defense) / 50 + 2;
        if (info.type == settings.lead_type1 || info.type == settings.lead_type2){
            damage *= 1.5;
        }
        damage *= effect;
    }
    }
    if (info.accuracy > 0){
        damage *= info.accuracy / 100.0;
    }
    return damage;
}
bool can_estimate(const StoryBattleSettings& settings){
    return settings.lead_species != nullptr && settings.lead_species->attack > 0 && settings.lead_level > 0;
}
int estimated_foe_level(const StoryBattleSettings& settings){
    return settings.foe_level > 0 ? settings.foe_level : settings.lead_level;
}

//  A move that charges for a turn, in which the foe hits, and hits in the next
//  one. (Not FLY and DIG, out of reach in that turn, nor HYPER BEAM, which
//  hits first and rests after it.)
bool charges_first(int move){
    static const std::set<std::string> MOVES{"RAZOR WIND", "SKY ATTACK", "SKULL BASH", "SOLARBEAM"};
    return move >= 0 && MOVES.count(AutoStoryDex::moves()[(size_t)move].name) != 0;
}

bool is_leech_seed(int move){
    return move >= 0 && AutoStoryDex::moves()[(size_t)move].name == std::string("LEECH SEED");
}

bool is_thunder_wave(int move){
    return move >= 0 && AutoStoryDex::moves()[(size_t)move].name == std::string("THUNDER WAVE");
}

//  Turns this move takes to bring the foe down, as estimated, its misses
//  included. "least": by the least a hit does, 85 percent of what the formula
//  gives (fixed damage excepted). 99: it does nothing to it. -1: not known.
double move_turns(int move, const StoryBattleSettings& settings, const SpeciesInfo* foe, bool least){
    if (move < 0 || !can_estimate(settings) || foe == nullptr || foe->hp == 0){
        return -1;
    }
    const MoveInfo& info = AutoStoryDex::moves()[(size_t)move];
    const int foe_level = estimated_foe_level(settings);
    const double damage = damage_estimate(
        move, settings, foe_level, foe->defense, foe->sp_defense, effectiveness(info.type, foe)
    );
    if (damage <= 0){
        return 99;
    }
    const double accuracy = info.accuracy > 0 ? info.accuracy / 100.0 : 1;
    //  (HALF: two turns for one hit, and the damage is that of a turn.)
    const int turns_a_hit = info.move_class == MoveClass::HALF ? 2 : 1;
    double hit = damage / accuracy * turns_a_hit;
    if (least && !type_ignores_matchups(info.move_class)){
        hit *= 0.85;
    }
    const double turns = std::ceil(hp_at(foe->hp, foe_level) / hit) * turns_a_hit;
    //  (One miss in twenty is no reason to take a weaker move.)
    return std::min(accuracy < 0.95 ? turns / accuracy : turns, 99.0);
}

//  Turns the best of "moves" takes to bring the foe down, as estimated.
//  -1: not known.
int turns_to_win(const int moves[4], const StoryBattleSettings& settings, const SpeciesInfo* foe){
    double best = -1;
    for (int i = 0; i < 4; i++){
        const double turns = move_turns(moves[i], settings, foe, false);
        if (turns >= 0 && (best < 0 || turns < best)){
            best = turns;
        }
    }
    return (int)std::lround(best);
}

double move_score(int move, const StoryBattleSettings& settings, const SpeciesInfo* opponent){
    if (move < 0){
        return -1;
    }
    if (opponent != nullptr && opponent->defense > 0 && can_estimate(settings)){
        const MoveInfo& info = AutoStoryDex::moves()[(size_t)move];
        return damage_estimate(
            move, settings, estimated_foe_level(settings),
            opponent->defense, opponent->sp_defense, effectiveness(info.type, opponent)
        );
    }
    const MoveInfo& info = AutoStoryDex::moves()[(size_t)move];
    double score = base_damage(info);
    if (info.move_class == MoveClass::FIXED_20 || info.move_class == MoveClass::FIXED_40){
        //  SONICBOOM (20 HP) and DRAGON RAGE (40): the power that does as much
        //  between two Pokemon with the same stats, at the level of the one
        //  that fights. Not known (whoever came in for one that fainted): 50,
        //  so that a strong move goes before them. VOLTORB (level 14 to 17)
        //  used TACKLE, 5 or 6 HP a turn, ten times in Rock Tunnel and lost
        //  (debug report, 28 December 2026).
        const int level = settings.lead_level > 0 ? settings.lead_level : 50;
        const int damage = info.move_class == MoveClass::FIXED_20 ? 20 : 40;
        score = (damage - 2) * 50 / (2.0 * level / 5 + 2);
    }
    if (score <= 0){
        return 0;
    }
    if (!type_ignores_matchups(info.move_class)){
        if (info.type == settings.lead_type1 || info.type == settings.lead_type2){
            score *= 1.5;
        }
        score *= effectiveness(info.type, opponent);
    }else if (effectiveness(info.type, opponent) == 0){
        score = 0;  //  e.g. Seismic Toss against a ghost
    }
    if (info.accuracy > 0){
        score *= info.accuracy / 100.0;
    }
    return score;
}

//  Best slot in the FIGHT menu, skipping "excluded" (bit mask): the move that
//  wins in the fewest turns, where that can be estimated, and of those that
//  take as many the strongest.
int best_move_slot(const int moves[4], const StoryBattleSettings& settings,
                   const SpeciesInfo* opponent, uint8_t excluded){
    int best = -1;
    double best_score = -1;
    double best_turns = -1;
    for (int i = 0; i < 4; i++){
        if (excluded & (1 << i)){
            continue;
        }
        double score = move_score(moves[i], settings, opponent);
        double turns = move_turns(moves[i], settings, opponent, true);
        if (moves[i] < 0 && i == 0){
            score = 0.1;    //  Not read: the first move is better than nothing.
        }
        if (charges_first(moves[i])){
            //  Only where it saves a turn: the foe hits while it charges, and
            //  a foe with little HP is down sooner by a weaker move. (VENUSAUR
            //  of level 100 used SOLARBEAM on wild Pokemon of level 48 that
            //  one RAZOR LEAF brings down: 27 December 2026, 7 seconds and
            //  twice the HP in each battle.)
            score *= 0.8;
            turns += turns >= 0 ? 0.5 : 0;
        }
        const bool by_turns = turns >= 0 && best_turns >= 0 && std::abs(turns - best_turns) > 0.01;
        if (by_turns ? turns < best_turns : score > best_score){
            best_score = score;
            best_turns = turns;
            best = i;
        }
    }
    return best < 0 ? 0 : best;
}

//  What one hit of the move does, in the points of move_score(): those are for
//  a turn, so half for FLY (two turns for one hit), and less for a move that
//  often misses.
double hit_score(int move, const StoryBattleSettings& settings, const SpeciesInfo* opponent){
    const double score = move_score(move, settings, opponent);
    if (score <= 0){
        return score;
    }
    const MoveInfo& info = AutoStoryDex::moves()[(size_t)move];
    return score * (info.move_class == MoveClass::HALF ? 2 : 1) / (info.accuracy > 0 ? info.accuracy / 100.0 : 1);
}

//  The slot of the move whose hit does the least damage, skipping "excluded"
//  (bit mask): to bring a Pokemon's HP down without making it faint.
//  "strongest": no hit of more than this hit_score() (-1: any).
int weaken_slot(const int moves[4], const StoryBattleSettings& settings,
                const SpeciesInfo* opponent, uint8_t excluded, double strongest){
    int best = -1;
    double best_score = 0;
    bool any_read = false;
    for (int i = 0; i < 4; i++){
        any_read |= moves[i] >= 0;
        if ((excluded & (1 << i)) || moves[i] < 0){
            continue;
        }
        const double score = hit_score(moves[i], settings, opponent);
        if (score > 0 && (best < 0 || score < best_score)){
            best_score = score;
            best = i;
        }
    }
    if (best < 0){
        return any_read ? STORY_WEAKEN_NONE : STORY_WEAKEN_NOT_READ;
    }
    return strongest >= 0 && best_score > strongest ? STORY_WEAKEN_TOO_STRONG : best;
}

//  The slot of LEECH SEED where it is worth its turn against this foe, with
//  "foe_hp" (0 to 1) left; -1 otherwise. (It misses a GRASS Pokemon, and hurts
//  the player's own where LIQUID OOZE is the foe's ability.)
int leech_seed_slot(const StoryBattleMemory& memory, const StoryBattleSettings& settings,
                    const SpeciesInfo* foe, double foe_hp, uint8_t excluded){
    if (!settings.trainer_battle || memory.foe_seeded || memory.seed_picks >= 2 ||
        foe == nullptr || foe->hp == 0 || foe->defense == 0 || foe_hp <= 0 || !can_estimate(settings) ||
        foe->type1 == Type::GRASS || foe->type2 == Type::GRASS
    ){
        return -1;
    }
    const std::string name = foe->slug;
    if (name == "tentacool" || name == "tentacruel"){
        return -1;
    }
    int slot = -1;
    double hit = 0;
    for (int i = 0; i < 4; i++){
        if ((excluded & (1 << i)) || memory.moves[i] < 0){
            continue;
        }
        if (is_leech_seed(memory.moves[i])){
            slot = i;
        }
        hit = std::max(hit, move_score(memory.moves[i], settings, foe));
    }
    return slot >= 0 && leech_seed_saves_a_turn(foe_hp, hit / hp_at(foe->hp, estimated_foe_level(settings))) ? slot : -1;
}

BattleMoveOption slot_option(int slot){
    switch (slot){
    case 0: return BattleMoveOption::MOVE_1;
    case 1: return BattleMoveOption::MOVE_2;
    case 2: return BattleMoveOption::MOVE_3;
    default: return BattleMoveOption::MOVE_4;
    }
}


//  The slots to leave out of the next pick (bit mask), by what the battle
//  showed so far.
uint8_t moves_left_out(
    Logger& logger, StoryBattleMemory& memory,
    const StoryBattleSettings& settings, const SpeciesInfo* opponent
){
    if (((memory.no_pp | memory.refused.refused_now()) & 0x0f) == 0x0f){
        memory.no_pp = 0;   //  Then something was wrong. Try them all again.
    }

    //  The ones that cannot be used now. The ones refused a turn ago (the
    //  foe's DISABLE) are left out a while longer, as long as another one does
    //  damage.
    const uint8_t unusable = (uint8_t)(memory.no_pp | memory.refused.refused_now());
    const uint8_t skipped = (uint8_t)(memory.no_pp | memory.refused.left_out());
    uint8_t excluded = (uint8_t)(skipped | memory.useless | memory.probe);
    if ((excluded & 0x0f) == 0x0f){
        excluded = (uint8_t)(skipped | memory.useless);
    }
    if ((excluded & 0x0f) == 0x0f){
        excluded = unusable;
    }
    //  Nothing left that does damage once the "useless" moves are left
    //  out, but one of them does damage and has PP: its "took none" was a
    //  turn without moving (paralyzed, asleep, confused) or a miss, not a
    //  move that does nothing to the foe. Mt. Moon, 5 December 2026: TACKLE
    //  "took none" of a PARAS (STUN SPORE) twice and was left out, VINE WHIP
    //  ran out of PP, and GROWL was used 16 turns in a row until the party
    //  fainted.
    {
        auto does_damage = [&](uint8_t left_out){
            for (int i = 0; i < 4; i++){
                if ((left_out & (1 << i)) == 0 && move_score(memory.moves[i], settings, opponent) > 0){
                    return true;
                }
            }
            return false;
        };
        if (!does_damage(excluded) && does_damage(unusable)){
            logger.log(
                "Only moves without damage are left: trying the moves that \"took none\" or were refused again.",
                COLOR_ORANGE
            );
            memory.useless = 0;
            excluded = unusable;
        }
    }
    memory.probe = 0;
    return excluded;
}

//  For the commentator of the stream, who talks through the fight
//  (AIPlaysAll_FightTalk.h).
void tell_stream(AIPlaysAll::FightTalk::Kind kind, bool wild, const StoryBattleMemory& memory){
    AIPlaysAll::FightTalk::Moment moment;
    moment.kind = kind;
    moment.wild = wild;
    moment.foe = memory.fight.foe_out();
    if (kind == AIPlaysAll::FightTalk::Kind::TURN){
        moment.turn = memory.fight.turn();
    }
    AIPlaysAll::Commentary::fight_talk(std::move(moment));
}
//  The same: this one ("oddish") is to be caught.
void tell_catching(const std::string& slug, StoryBattleMemory& memory){
    if (const SpeciesInfo* info = find_species(slug)){
        memory.fight.foe(info->name);
    }
    tell_stream(AIPlaysAll::FightTalk::Kind::CATCHING, true, memory);
}

}   //  namespace

bool story_foe_may_swallow(const std::string& foe, const std::string& type){
    //  src/data/pokemon/species_info.h, .abilities.
    static const std::map<std::string, std::set<std::string>> table{
        {"fire", {      //  FLASH FIRE
            "vulpix", "ninetales", "growlithe", "arcanine", "ponyta", "rapidash", "flareon", "houndour", "houndoom",
        }},
        {"water", {     //  WATER ABSORB
            "poliwag", "poliwhirl", "poliwrath", "lapras", "vaporeon", "politoed", "wooper", "quagsire", "mantine",
        }},
        {"electric", {  //  VOLT ABSORB
            "jolteon", "chinchou", "lanturn",
        }},
        {"normal", {    //  SOUNDPROOF (HYPER VOICE, UPROAR, SNORE)
            "voltorb", "electrode", "mr-mime", "whismur", "loudred", "exploud",
        }},
    };
    //  Another type in the battle (TRANSFORM, SKETCH, COLOR CHANGE, FORECAST,
    //  CONVERSION), WONDER GUARD, and a foe that was not read.
    static const std::set<std::string> any{
        "", "ditto", "mew", "smeargle", "kecleon", "castform", "porygon", "porygon2", "shedinja",
    };
    if (any.count(foe) != 0 || (type == "ground" && levitates(foe.c_str()))){
        return true;
    }
    const auto iter = table.find(type);
    return iter != table.end() && iter->second.count(foe) != 0;
}

namespace{

//  The same by the program's own types.
bool may_swallow(const SpeciesInfo* foe, Type type){
    const char* name =
        type == Type::FIRE ? "fire" :
        type == Type::WATER ? "water" :
        type == Type::ELECTRIC ? "electric" :
        type == Type::GROUND ? "ground" :
        type == Type::NORMAL ? "normal" : "";
    return foe == nullptr || story_foe_may_swallow(foe->slug, name);
}

//  The move list is open: pick the best move and use it. "weakest": the
//  weakest move that does damage instead (to weaken a Pokemon to catch).
//  "strongest": with "weakest", no move with more than this hit_score() (-1:
//  any). False: no such move, none was used, and the battle menu is there.
bool use_best_move(
    ConsoleHandle& console, ProControllerContext& context,
    const StoryBattleSettings& settings, StoryBattleMemory& memory,
    const SpeciesInfo* opponent, bool weakest = false, double strongest = -1
){
    //  Did the move picked last turn take any of the foe's HP? (The move
    //  list leaves both HP bars in view.)
    double foe_hp = -1;
    {
        VideoSnapshot screen = console.video().snapshot();
        if (screen){
            foe_hp = read_foe_hp(screen);
            memory.fight.own_hp(read_player_hp_in_list(screen), true);
        }
    }
    if (opponent != nullptr){
        memory.fight.foe(opponent->name);
    }
    memory.fight.foe_hp(foe_hp);
    if (memory.last_slot >= 0 && memory.list_back == 0){
        memory.refused.turn(memory.last_slot);
    }
    if (opponent != nullptr && opponent != memory.foe_for_hp){
        //  Another foe: start over.
        memory.reset_foe();
        memory.foe_for_hp = opponent;
    }else if (memory.list_back > 0){
        //  The move list came back after the last pick: that move did not
        //  happen ("There's no PP left for this move!", or a press the game
        //  missed), and the foe's HP says nothing about it. The same move
        //  again: a second time back, it has no PP (the loop marks it).
        //  (Judged by the HP, it "took none" and another move was tried
        //  once: it never came back twice in a row, was taken for a move
        //  that does nothing to this foe, and was tried again on the next.)
    }else if (memory.last_slot >= 0 && memory.last_slot < 4 && memory.foe_hp >= 0 && foe_hp >= 0){
        const int slot = memory.last_slot;
        const int move = memory.moves[slot];
        if (is_leech_seed(move) && !memory.foe_seeded){
            //  An eighth of its HP at the end of the turn.
            memory.foe_seeded = foe_hp < memory.foe_hp - 0.05;
            if (!memory.foe_seeded){
                console.log("LEECH SEED took none of the foe's HP (a miss, or a turn without moving).", COLOR_ORANGE);
            }
        }
        if (move >= 0 && base_damage(AutoStoryDex::moves()[(size_t)move]) > 0){
            const std::string name = AutoStoryDex::moves()[(size_t)move].name;
            if (foe_hp < memory.foe_hp - 0.01){
                memory.damage_turns++;
                memory.dry_turns = 0;
                memory.no_damage[slot] = 0;
            }else if (foe_hp > memory.foe_hp + 0.05){
                //  Its HP went up: it healed itself after the hit (Mewtwo:
                //  RECOVER). Nothing to tell about the move from that.
                console.log("The foe's HP went up (it healed): " + name + " not judged by it.");
            }else if (weakest && foe_hp >= 0.95 && memory.foe_hp >= 0.9){
                //  Weakening a Pokemon to catch it, and it is at full HP
                //  again: a hit and a RECOVER (half its HP back, a wild
                //  Pokemon picks its moves at random: one turn in four)
                //  look like a miss. HO-OH, 23 November 2026: CUT hit for a
                //  quarter and was healed in the same turn, "took none"
                //  three times, the next weakest moves were tried, FLY at
                //  full HP (a critical hit takes all of it) made it faint.
                //  Nothing to tell about the move from this.
                console.log("The foe is at full HP again (a hit and a heal look like a miss): " + name + " not judged by it.");
            }else if (memory.no_hit_read){
                //  A paralyzed VENUSAUR did not move one turn in four: CUT
                //  "took none" twice, and the weaker TACKLE was used from
                //  then on (a tester's fights with Erika, 28 December 2026).
                memory.dry_turns++;
                memory.suspects_left_out(slot);
                console.log(name + " took none of the foe's HP: it did not move, or it missed. The move is not judged by it.");
            }else if (!weakest && memory.dry_turns < 2 && move_score(move, settings, opponent) > 0 &&
                !may_swallow(opponent, AutoStoryDex::moves()[(size_t)move].type)
            ){
                //  No ability of this species swallows the move, and by its
                //  types it does damage (best_move_slot()): a miss, or a turn
                //  without moving. The same move again, for two turns in a
                //  row: a weaker one was a turn for nothing. (The Elite Four
                //  with Bulbasaur, the game itself, 30 December 2026: one
                //  turn in eight went to CUT, TACKLE or DOUBLE KICK that way,
                //  mostly after a THUNDER that missed.)
                memory.dry_turns++;
                memory.suspects_left_out(slot);
                console.log(name + " took none of the foe's HP (a miss, or a turn without moving): the same move again.");
            }else if (memory.no_damage[slot] > 0 && memory.damage_turns > memory.damage_turns_at[slot]){
                //  Again nothing, and since the first time another move did
                //  damage: the player's Pokemon can attack, this move does
                //  nothing to this foe.
                memory.useless |= (uint8_t)(1 << slot);
                memory.dry_turns++;
                console.log(name + " again took none of the foe's HP, another move did: not using it against this foe.", COLOR_ORANGE);
            }else if (weakest && memory.no_damage[slot] < 2){
                //  Weakening a Pokemon to catch it: the next weakest move
                //  can take far more (Articuno at 67% after one CUT, the
                //  second CUT missed, FLY then made it faint: two of nine
                //  tries). A miss or a turn without moving is far more
                //  likely than a move that does nothing to it: the same
                //  move again, another one only after three turns in a row
                //  without damage.
                memory.no_damage[slot]++;
                memory.damage_turns_at[slot] = memory.damage_turns;
                memory.dry_turns++;
                console.log(
                    name + " took none of the foe's HP (a miss, or a turn without moving). "
                    "Weakening it: the same move again.",
                    COLOR_ORANGE
                );
            }else{
                //  Nothing, but maybe the player's Pokemon did not move
                //  (asleep, paralyzed, confused) or missed: try another move
                //  once, then this one again.
                memory.no_damage[slot]++;
                memory.damage_turns_at[slot] = memory.damage_turns;
                memory.dry_turns++;
                memory.probe |= (uint8_t)(1 << slot);
                //  It did move, and it hit: maybe the foe takes nothing from
                //  this type (Lorelei's LAPRAS: WATER ABSORB, against a
                //  BLASTOISE with HYDRO PUMP, SURF and WATER PULSE). The other
                //  move is one of another type then, when there is one.
                uint8_t same_type = 0;
                bool other_type = false;
                for (int i = 0; i < 4; i++){
                    if (i == slot || memory.moves[i] < 0 || (memory.no_pp & (1 << i))){
                        continue;
                    }
                    const MoveInfo& other = AutoStoryDex::moves()[(size_t)memory.moves[i]];
                    if (base_damage(other) <= 0){
                        continue;
                    }
                    if (other.type == AutoStoryDex::moves()[(size_t)move].type){
                        same_type |= (uint8_t)(1 << i);
                    }else if (move_score(memory.moves[i], settings, opponent) > 0){
                        other_type = true;
                    }
                }
                if (other_type){
                    memory.probe |= same_type;
                }
                console.log(name + " took none of the foe's HP. Trying another move once.", COLOR_ORANGE);
            }
        }
    }

    int before[4] = {memory.moves[0], memory.moves[1], memory.moves[2], memory.moves[3]};
    read_fight_menu(console, memory);
    for (int i = 0; i < 4; i++){
        if (memory.moves[i] != before[i]){
            //  A new move in this slot: its PP is full.
            memory.no_pp &= (uint8_t)~(1 << i);
            memory.pp_used[i] = 0;
            memory.refused.new_move(i);
        }
    }
    uint8_t excluded = moves_left_out(console, memory, settings, opponent);
    const int seed_slot = weakest ? -1 : leech_seed_slot(memory, settings, opponent, foe_hp, excluded);
    int cursor_slot = 0;
    for (int attempt = 0; attempt < 4; attempt++){
        int slot = attempt == 0 ? seed_slot : -1;
        if (weakest){
            slot = weaken_slot(memory.moves, settings, opponent, excluded, strongest);
            if (slot == STORY_WEAKEN_NONE || slot == STORY_WEAKEN_TOO_STRONG){
                //  (None: MEWTWO, 30 December 2026. ARTICUNO's ICE BEAM had no
                //  PP left, and it used MIST 13 times until it fainted.)
                console.log(
                    slot == STORY_WEAKEN_NONE
                        ? "No move left that takes some of its HP."
                        : "The weakest move left could make it faint: not used.",
                    COLOR_BLUE
                );
                memory.last_slot = -1;
                pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                context.wait_for_all_requests();
                return false;
            }
        }
        if (slot < 0){
            slot = best_move_slot(memory.moves, settings, opponent, excluded);
        }
        cursor_slot = slot;
        if (memory.moves[slot] >= 0){
            console.log(std::string("Using ") + AutoStoryDex::moves()[(size_t)memory.moves[slot]].name);
        }else{
            console.log("Using move " + std::to_string(slot + 1));
        }
        if (!move_cursor_to_option(console, context, slot_option(slot))){
            //  The arrow not seen: the cursor would stay on the move used
            //  last (20 minutes of FLAMETHROWER against a GROWLITHE with
            //  FLASH FIRE, the moves not read). The move list does not wrap
            //  (HandleInputChooseMove()): up and left reach move 1 from
            //  anywhere, then on to the move.
            console.log("Moving to move " + std::to_string(slot + 1) + " without seeing the cursor.", COLOR_ORANGE);
            pbf_press_dpad(context, DPAD_UP, 160ms, 240ms);
            pbf_press_dpad(context, DPAD_LEFT, 160ms, 240ms);
            if (slot % 2 == 1){
                pbf_press_dpad(context, DPAD_RIGHT, 160ms, 240ms);
            }
            if (slot / 2 == 1){
                pbf_press_dpad(context, DPAD_DOWN, 160ms, 240ms);
            }
        }
        context.wait_for_all_requests();

        //  A move without PP shows its PP in red.
        //  (Shown the moment the cursor is on it: with "Faster battles" a
        //  look of 0.5 s, not 0.4 s times the wait factor. Not less: the
        //  watcher answers only after 250 ms of red PP, which 0.3 s hardly
        //  left room for.)
        BattleOutOfPpWatcher no_pp(COLOR_RED);
        const int pp_seen = settings.fast_end
            ? wait_until(console, context, current_time() + 500ms, { no_pp })
            : wait_until(console, context, 400ms, { no_pp });
        if (pp_seen == 0){
            console.log("That move is out of PP.", COLOR_ORANGE);
            //  Not again in this battle (until another Pokemon comes in):
            //  picking it just brings the list back, and the turn would
            //  count as the move doing nothing to the foe.
            memory.no_pp |= (uint8_t)(1 << slot);
            excluded |= (uint8_t)(1 << slot);
            if (memory.moves[slot] >= 0){
                memory.pp_used[slot] = AutoStoryDex::moves()[(size_t)memory.moves[slot]].pp;
            }
            if (excluded == 0x0f){
                break;      //  Struggle: any move.
            }
            continue;
        }
        break;
    }
    memory.last_slot = cursor_slot;
    memory.foe_hp = foe_hp;
    memory.no_hit_read = false;
    if (cursor_slot >= 0 && cursor_slot < 4 && memory.pp_used[cursor_slot] < 255){
        memory.pp_used[cursor_slot]++;
    }
    memory.seed_picks += is_leech_seed(memory.moves[cursor_slot]) ? 1 : 0;
    memory.fight.move(
        memory.moves[cursor_slot] >= 0 ? AutoStoryDex::moves()[(size_t)memory.moves[cursor_slot]].name : ""
    );
    memory.last_picked = current_time();
    tell_stream(AIPlaysAll::FightTalk::Kind::TURN, !settings.trainer_battle, memory);
    pbf_press_button(context, BUTTON_A, 160ms, 840ms);
    context.wait_for_all_requests();
    return true;
}

//  At the battle menu: FIGHT, pick the best move.
void fight_one_turn(
    ConsoleHandle& console, ProControllerContext& context,
    const StoryBattleSettings& settings, StoryBattleMemory& memory
){
    std::string slug;
    const SpeciesInfo* opponent = read_opponent(console, slug, settings.legendary_species);

    if (!move_cursor_to_option(console, context, BattleMenuOption::FIGHT)){
        console.log("FIGHT not selected. Pressing A anyway.", COLOR_ORANGE);
    }
    pbf_press_button(context, BUTTON_A, 160ms, 640ms);
    context.wait_for_all_requests();

    BattleSelectionArrowWatcher move_list(COLOR_RED, &console.overlay(), BATTLE_MOVE_ARROW_BOX);
    AdvanceBattleDialogWatcher text(COLOR_RED);
    if (wait_until(console, context, 3000ms, { move_list, text }) != 0){
        //  (The old man's catching demo: the player has no say. Or "X has no
        //  moves left!", which is read as any other line of the battle.)
        console.log("The move list did not open.", COLOR_ORANGE);
        if (++memory.no_list_in_row >= 2 && settings.trainer_battle && !memory.no_moves_left){
            //  (Not read, or a language whose words for it are not known.)
            console.log("Twice in a row: no PP left for any move, most likely.", COLOR_ORANGE);
            memory.no_moves_left = true;
        }
        return;
    }
    memory.no_list_in_row = 0;
    memory.no_moves_left = false;
    use_best_move(console, context, settings, memory, opponent);
}

//  What Pokemon Automation's table of Safari actions has for a species and
//  the SAFARI BALLs left: the actions turn by turn, balls after them. Empty:
//  the species is not in the table, or the table was not read (then balls
//  only, as up to build 30).
std::vector<SafariBattleMenuOption> safari_table_actions(
    ConsoleHandle& console, const std::string& slug, int balls_left
){
    const std::string name = AutoStorySafari::table_name(slug);
    if (SAFARI_ZONE_POKEMON_SUBSET.count(name) == 0){
        return {};
    }
    std::string problem;
    try{
        //  Read once (23 small files). If that fails it is tried again at
        //  the next battle. (One table for every language but Japanese,
        //  which the AutoStory does not read.)
        static const SafariOptimalAction table(Language::English);
        const auto actions = table.get_optimal_actions(
            console, name, std::max(1, std::min(AutoStorySafari::BALLS_A_GAME, balls_left))
        );
        if (actions.has_value()){
            std::vector<SafariBattleMenuOption> list = actions->get();
            //  A wanted Pokemon is not run from, whatever the table says.
            for (SafariBattleMenuOption& action : list){
                if (action == SafariBattleMenuOption::RUN){
                    action = SafariBattleMenuOption::BALL;
                }
            }
            return list;
        }
        problem = "nothing in it for " + name;
    }catch (const FileException& e){
        problem = e.to_str();
    }catch (const ParseException& e){
        problem = e.to_str();
    }
    console.log(
        "Pokemon Automation's table of Safari actions was not read (" + problem + "): SAFARI BALLs only.",
        COLOR_ORANGE
    );
    return {};
}

void run_from_battle(ConsoleHandle& console, ProControllerContext& context, bool safari){
    if (safari){
        move_cursor_to_option(console, context, SafariBattleMenuOption::RUN);
    }else{
        move_cursor_to_option(console, context, BattleMenuOption::RUN);
    }
    pbf_press_button(context, BUTTON_A, 160ms, 840ms);
    context.wait_for_all_requests();
}


//  Message box of the party menu (window 6 of sSinglePartyMenuWindowTemplate:
//  tiles (1,15) 28x4), with the small "Choose a POKeMON." box in it.
const ImageFloatBox PARTY_MESSAGE_BOX(0.040, 0.755, 0.920, 0.190);

//  What the party menu shows during a battle.
enum class PartyScreen{
    GONE,       //  not the party menu (any more): the battle
    LIST,       //  its list of Pokemon, "Choose a POKeMON." below it
    MESSAGE,    //  a text in its large box that waits for a press
    OTHER,      //  the small menu of one Pokemon
};

//  The party menu's background, and the line below the top edge of the box at
//  the bottom of the screen (see party_screen()).
struct PartyLook{
    bool background = false;
    bool even = false;
    double brightness = 0;
    double spread = 0;

    PartyLook(const ImageViewRGB32& screen)
        : background(is_solid(
            game_box(screen, ImageFloatBox(0.028, 0.500, 0.010, 0.180)),
            { 0.020, 0.424, 0.412 }, 0.25, 20
        ))
    {
        const ImageStats top = image_stats(
            game_box(screen, ImageFloatBox(0.0372308, 0.750154, 0.925538, 0.00934615))
        );
        brightness = top.average.sum();
        spread = top.stddev.sum();
        even = spread <= 40;
    }
    //  A text in the party menu's large box.
    bool message() const{
        return background && even && brightness >= 550;
    }
};

//  The party menu after a pick in it: gone (the Pokemon came in), on its
//  list, or showing "X has no energy left to battle!" in its large text
//  box. PartyMenuDetector sees only the list: it wants the teal background
//  left of the list down to where the small text box begins, and the large
//  box begins higher. What is looked at here:
//  - the list: PartyMenuDetector;
//  - the party menu's background, the upper part of the detector's box
//    (the large box's frame begins at 0.70 of the height). The color test
//    goes by the ratio of red, green and blue: a bluish battle background
//    passes it too, so this alone does not tell;
//  - the line below the top edge of the box at the bottom: all white is
//    the party menu's large text box, all dark the battle's text box (its
//    blue, 40 81 106); mixed is neither (the party menu's list and small
//    menu have the last slots and the background there);
//  - the battle's menu: BattleMenuDetector (which leaves white out).
//  None of it: the screen is changing (the menu fades out, the battle
//  comes back): looked at again for a second and a half.
PartyScreen party_screen(ConsoleHandle& console, ProControllerContext& context){
    std::string seen = "no picture";
    for (int look = 0; look < 6; look++){
        VideoSnapshot screen = console.video().snapshot();
        if (screen){
            PartyMenuDetector list(COLOR_RED);
            if (list.detect(screen)){
                console.log("After the pick: the party menu's list.");
                return PartyScreen::LIST;
            }
            const PartyLook look_now(screen);
            const bool background = look_now.background;
            const double brightness = look_now.brightness;
            const bool even = look_now.even;
            //  (The numbers: for a log that shows a pick going wrong.)
            seen = std::string(background ? "" : "not ") + "the party menu's background; the box's top line " +
                std::to_string((int)brightness) + " of 765, spread " + std::to_string((int)look_now.spread);
            if (look_now.message()){
                console.log("After the pick: a text in the party menu's large box (" + seen + ").");
                return PartyScreen::MESSAGE;
            }
            BattleMenuDetector battle_menu(COLOR_RED);
            const bool menu = battle_menu.detect(screen);
            if (menu || (even && brightness > 60 && brightness < 450)){
                console.log(
                    std::string("After the pick: the battle's ") + (menu ? "menu" : "text box") + " (" + seen + ")."
                );
                return PartyScreen::GONE;
            }
            if (background){
                console.log("After the pick: the party menu, not on its list (" + seen + ").");
                return PartyScreen::OTHER;
            }
        }
        pbf_wait(context, 300ms);
        context.wait_for_all_requests();
    }
    console.log("After the pick: neither the party menu nor the battle's box (" + seen + "). Taken for the battle.");
    return PartyScreen::GONE;
}

//  After an item on a Pokemon: B on the text in the party menu's large box,
//  until the party menu is gone.
void close_party_message(ConsoleHandle& console, ProControllerContext& context, Milliseconds longest){
    const WallClock deadline = current_time() + longest;
    while (current_time() < deadline){
        VideoSnapshot screen = console.video().snapshot();
        if (!screen){
            return;
        }
        const PartyLook look(screen);
        BattleDialogDetector battle_text(COLOR_RED);
        if (!look.background || battle_text.detect(screen)){
            return;
        }
        if (look.message()){
            pbf_press_button(context, BUTTON_B, 160ms, 340ms);
        }else{
            pbf_wait(context, 200ms);
        }
        context.wait_for_all_requests();
    }
}

//  The party menu during a battle: send in the one at battle position
//  "pos" (0: the one that is out, on top; the others below it).
//  Returns 1: it came in (the menu closed). 0: it cannot ("X has no energy
//  left to battle!"); the menu is back on its list. 2: nobody can, the one
//  that is out cannot leave ("X can't be switched out!"); the menu is back on
//  its list. -1: the menu is still open (on its list) for another reason.
//
//  The cursor is on the first one when the menu opens (InitPartyMenu(),
//  keepCursorPos FALSE). "stayed": maybe not, after a pick before this one.
//  LEFT goes to the first one from any other and does nothing there or on
//  CANCEL; DOWN goes from CANCEL to the first one, from the first to the
//  second (UpdatePartySelectionSingleLayout()). So LEFT, DOWN, LEFT ends on
//  the first one from anywhere.
//  A opens the small menu (SHIFT or SEND OUT, SUMMARY, CANCEL), A on its
//  first entry sends the Pokemon in (CursorCB_SendMon()). For one that has
//  fainted the game says so instead and waits for a press
//  (gText_PkmnHasNoEnergy ends with PAUSE_UNTIL_PRESS): until then nothing
//  else is taken. (With build 10 the presses meant for the next pick went
//  into that text and into the small menu of the same Pokemon: with four of
//  six down it took a minute and a half until one came in, and it was not
//  the one the program had picked.)
int pick_party_slot(ConsoleHandle& console, ProControllerContext& context, int pos, bool stayed){
    for (int attempt = 0; attempt < 2; attempt++){
        if (stayed || attempt > 0){
            pbf_press_dpad(context, DPAD_LEFT, 160ms, 340ms);
            pbf_press_dpad(context, DPAD_DOWN, 160ms, 340ms);
            pbf_press_dpad(context, DPAD_LEFT, 160ms, 340ms);
        }
        for (int i = 0; i < pos; i++){
            pbf_press_dpad(context, DPAD_DOWN, 160ms, 340ms);
        }
        pbf_press_button(context, BUTTON_A, 160ms, 840ms);
        pbf_press_button(context, BUTTON_A, 160ms, 1840ms);
        context.wait_for_all_requests();
        bool again = false;
        for (int look = 0; look < 3 && !again; look++){
            const PartyScreen shown = party_screen(console, context);
            if (shown == PartyScreen::GONE){
                return 1;
            }
            if (shown == PartyScreen::LIST){
                //  The presses were not taken: once more.
                again = true;
                break;
            }
            const std::string text = read_text(console, PARTY_MESSAGE_BOX, false);
            auto has = [&](const char* words){
                return story_says(text, words);
            };
            const bool no_energy = has("energy") || has("left to") || has("has no");
            if (story_says_cannot_leave(text)){
                //  B: the text goes, the list is back.
                console.log("The party menu: " + text, COLOR_ORANGE);
                pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                context.wait_for_all_requests();
                return 2;
            }
            if (has("already")){
                //  "X is already in battle!": the one on top. The presses
                //  down were not taken. B: the text goes; once more.
                console.log("The party menu: " + text, COLOR_ORANGE);
                pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                context.wait_for_all_requests();
                again = true;
            }else if (no_energy || shown == PartyScreen::MESSAGE){
                //  "X has no energy left to battle!" B: the text goes, the
                //  list is back (the cursor on that one).
                console.log("The party menu: " + text, COLOR_ORANGE);
                pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                context.wait_for_all_requests();
                return 0;
            }else if (has("do what")){
                //  The small menu is open (one press was not taken): A on
                //  its first entry.
                pbf_press_button(context, BUTTON_A, 160ms, 1840ms);
                context.wait_for_all_requests();
            }else{
                //  The small menu, not read. B closes it, the list is back;
                //  once more.
                console.log("The party menu, not read: " + text, COLOR_ORANGE);
                pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                context.wait_for_all_requests();
                again = true;
            }
        }
    }
    console.log("The party menu is still open after the pick.", COLOR_ORANGE);
    return -1;
}

//  Party menu during a battle (the one that was out fainted): send in the
//  next one of the party that can fight, slot after slot.
void send_next_pokemon(ConsoleHandle& console, ProControllerContext& context, int& next_slot){
    for (int tries = 0; tries < 6; tries++){
        console.log("Sending in party slot " + std::to_string(next_slot + 1) + ".");
        const int went = pick_party_slot(console, context, next_slot, true);
        next_slot++;
        if (next_slot > 5){
            next_slot = 1;
        }
        if (went != 0){
            //  It came in, or the menu is not what it was: the loop looks.
            return;
        }
    }
}


//  A YES/NO box in battle. Read the question to know what it is.
enum class Question{
    DELETE_MOVE,
    STOP_LEARNING,
    USE_NEXT,
    SWITCH,
    NICKNAME,
    UNKNOWN,
};

Question read_question(ConsoleHandle& console, std::string& text){
    text = read_text(console, BATTLE_TEXT_BOX, true);
    console.log("Question: " + text);
    if (story_says(text, "stop")){
        return Question::STOP_LEARNING;
    }
    if (story_says(text, "delete") || story_says(text, "room") ||
        story_says(text, "forget")){
        return Question::DELETE_MOVE;
    }
    if (story_says(text, "next")){
        return Question::USE_NEXT;
    }
    if (story_says(text, "change") || story_says(text, "switch")){
        return Question::SWITCH;
    }
    if (story_says(text, "nickname")){
        return Question::NICKNAME;
    }
    return Question::UNKNOWN;
}


void answer(ProControllerContext& context, bool yes){
    pbf_wait(context, 300ms);
    if (yes){
        pbf_press_button(context, BUTTON_A, 160ms, 840ms);
    }else{
        pbf_press_button(context, BUTTON_B, 160ms, 840ms);
    }
    context.wait_for_all_requests();
}


//  "Delete a move to make room for X?" The new move is in the question.
void handle_move_learning(
    ConsoleHandle& console, ProControllerContext& context,
    const StoryBattleSettings& settings, StoryBattleMemory& memory,
    const std::string& question
){
    if (settings.never_learn){
        console.log("Not learning a new move (the training for an evolution).");
        answer(context, false);     //  NO -> "Stop learning X?"
        return;
    }
    //  Find the longest move name contained in the question.
    int new_move = -1;
    size_t best_len = 0;
    const std::vector<MoveInfo>& moves = AutoStoryDex::moves();
    for (size_t i = 0; i < moves.size(); i++){
        std::string name;
        for (const char* p = moves[i].name; *p; p++){
            name += (char)std::tolower((unsigned char)*p);
        }
        //  The game's name in its language (folded as the question is).
        if (story_language() != Language::English){
            const std::string local = story_fold(game_move_name(story_language(), i));
            if (!local.empty()){
                name = local;
            }
        }
        if (name.size() > best_len && question.find(name) != std::string::npos){
            best_len = name.size();
            new_move = (int)i;
        }
    }
    int forget = new_move < 0 ? -1 : choose_move_to_forget(memory.moves, new_move, settings);
    if (forget < 0){
        console.log("Not learning the new move.");
        answer(context, false);     //  NO -> "Stop learning X?"
        return;
    }
    console.log(
        std::string("Learning ") + AutoStoryDex::moves()[(size_t)new_move].name +
        " instead of " + AutoStoryDex::moves()[(size_t)memory.moves[forget]].name + "."
    );
    answer(context, true);
    //  YES fades to the summary screen with the move list (cursor on move 1).
    pbf_wait(context, 3000ms);
    for (int i = 0; i < forget; i++){
        pbf_press_dpad(context, DPAD_DOWN, 160ms, 440ms);
    }
    pbf_press_button(context, BUTTON_A, 160ms, 1840ms);
    context.wait_for_all_requests();
    memory.moves[forget] = new_move;
}


//  Item description in the bag. Window 1 of sDefaultBagWindowsStd:
//  tiles (5,14) 25x6.
const ImageFloatBox BAG_DESCRIPTION_BOX(0.170, 0.705, 0.810, 0.280);

std::string read_bag_text(ConsoleHandle& console){
    VideoSnapshot screen = console.video().snapshot();
    return screen ? read_story_bag_text(screen) : "";
}

//  How good a ball is, by its description in the bag (items.json). 0: not
//  a ball to throw (the SAFARI BALL works only in the Safari Zone).
int ball_rank(const std::string& text){
    auto has = [&](const char* word){
        return story_says(text, word);
    };
    if (has("safari") || has("camouflage")){
        return 0;
    }
    if (has("ultimate") || has("without fail")){
        return 4;       //  MASTER BALL
    }
    if (has("high-grade") || has("high grade") || has("very high")){
        return 3;       //  ULTRA BALL
    }
    if (has("quality") || has("than a standard")){
        return 2;       //  GREAT BALL
    }
    if (has("capsule") || has("somewhat different") || has("comfortable") || has("commemorate")){
        return 1;       //  POKe BALL, and the others that catch about as well
    }
    return 0;
}
const char* ball_name(int rank){
    switch (rank){
    case 4: return "MASTER BALL";
    case 3: return "ULTRA BALL";
    case 2: return "GREAT BALL";
    default: return "POKe BALL";
    }
}

enum class BagUse{
    USED,
    NONE,       //  no such item in the bag: back at the battle menu
    FAILED,     //  a menu did not come or the item did nothing: back at the battle menu
};

//  At the battle menu: BAG, then the item of "pocket" (0 ITEMS, 1 KEY ITEMS,
//  2 POKe BALLS) that "rank" values most (by its description; 0 = not one
//  to use). Leaves the bag open with the cursor on it, or (NONE, FAILED)
//  closes the bag again. "expected": the rank found last time in this
//  battle; the bag opens on the pocket and the item used last, so when that
//  one is still under the cursor it is taken without going through the
//  whole pocket again (some 20 s for each ball at a legendary Pokemon).
BagUse pick_in_battle_bag(
    ConsoleHandle& console, ProControllerContext& context, int pocket,
    const std::function<int(const std::string&)>& rank, const std::string& what, int& best_rank,
    int expected = 0
){
    if (!move_cursor_to_option(console, context, BattleMenuOption::BAG)){
        console.log("BAG not selected.", COLOR_ORANGE);
        return BagUse::FAILED;
    }
    pbf_press_button(context, BUTTON_A, 160ms, 1340ms);
    context.wait_for_all_requests();
    BagWatcher bag(COLOR_RED);
    if (wait_until(console, context, 4000ms, { bag }) != 0){
        console.log("The bag did not open.", COLOR_ORANGE);
        pbf_mash_button(context, BUTTON_B, 1500ms);
        context.wait_for_all_requests();
        return BagUse::FAILED;
    }
    if (expected > 0){
        pbf_wait(context, 400ms);
        context.wait_for_all_requests();
        if (rank(read_bag_text(console)) == expected){
            best_rank = expected;
            return BagUse::USED;
        }
    }
    //  The pockets do not wrap around: LEFT x3 is ITEMS, then KEY ITEMS,
    //  POKe BALLS. The list does not wrap either: UP to the top.
    for (int i = 0; i < 3; i++){
        pbf_press_dpad(context, DPAD_LEFT, 160ms, 500ms);
    }
    for (int i = 0; i < pocket; i++){
        pbf_press_dpad(context, DPAD_RIGHT, 160ms, 500ms);
    }
    for (int i = 0; i < 25; i++){
        pbf_press_dpad(context, DPAD_UP, 80ms, 80ms);
    }
    pbf_wait(context, 500ms);
    context.wait_for_all_requests();

    int best = -1;
    best_rank = 0;
    std::string last;
    std::string seen;       //  what was read, for the log
    int same = 0;
    for (int row = 0; row < 24; row++){
        std::string text = read_bag_text(console);
        if (text == last){
            if (++same >= 2){
                break;      //  The end of the list.
            }
        }else{
            same = 0;
            seen += (seen.empty() ? "" : " | ") + text.substr(0, 40);
            const int r = rank(text);
            if (r > best_rank){
                best_rank = r;
                best = row;
            }
        }
        last = text;
        pbf_press_dpad(context, DPAD_DOWN, 160ms, 340ms);
        context.wait_for_all_requests();
    }
    if (best < 0){
        console.log("No " + what + " in the bag. Read there: " + seen, COLOR_ORANGE);
        pbf_mash_button(context, BUTTON_B, 2000ms);
        context.wait_for_all_requests();
        return BagUse::NONE;
    }
    for (int i = 0; i < 25; i++){
        pbf_press_dpad(context, DPAD_UP, 80ms, 80ms);
    }
    for (int i = 0; i < best; i++){
        pbf_press_dpad(context, DPAD_DOWN, 160ms, 340ms);
    }
    pbf_wait(context, 300ms);
    context.wait_for_all_requests();
    std::string text = read_bag_text(console);
    if (rank(text) != best_rank){
        console.log("Not on the " + what + " to use: " + text, COLOR_ORANGE);
        pbf_mash_button(context, BUTTON_B, 2000ms);
        context.wait_for_all_requests();
        return BagUse::FAILED;
    }
    return BagUse::USED;
}

//  At the battle menu: the best ball, thrown. Without "master", not the
//  MASTER BALL (kept for a legendary Pokemon). "cheapest": the cheapest
//  ball instead (POKe BALL, GREAT BALL, ULTRA BALL; for the POKeDEX, where
//  a POKe BALL catches the most for the money).
//  "last_rank": the ball thrown last in this battle (0: none yet).
//  "ultra_only": no GREAT BALL or POKe BALL (NONE when there is no better
//  one). For a legendary Pokemon at which the ULTRA BALLs ran out: loading the
//  save in front of it brings them all back, and a try with ten or more of them
//  catches it sooner than going on with the others. A tester's 83 balls at
//  ZAPDOS had 48 of those, and ARTICUNO and MOLTRES got one ULTRA BALL each (30
//  December 2026).
BagUse throw_best_ball(
    ConsoleHandle& console, ProControllerContext& context, bool master, int& last_rank,
    bool cheapest = false, bool ultra_only = false
){
    int rank = 0;
    auto value = [master, cheapest, ultra_only](const std::string& text){
        const int r = ball_rank(text);
        if (ultra_only && r < 3){
            return 0;
        }
        if (r == 4){
            return master && !cheapest ? 4 : 0;
        }
        return cheapest && r > 0 ? 4 - r : r;
    };
    BagUse ret = pick_in_battle_bag(console, context, 2, value, "POKe BALL", rank, last_rank);
    if (ret != BagUse::USED){
        last_rank = 0;
        return ret;
    }
    last_rank = rank;
    console.log(std::string("Throwing a ") + ball_name(cheapest && rank > 0 && rank < 4 ? 4 - rank : rank) + ".", COLOR_BLUE);
    //  A: USE / CANCEL (on USE). A: the bag closes and the ball flies.
    pbf_press_button(context, BUTTON_A, 160ms, 840ms);
    pbf_press_button(context, BUTTON_A, 160ms, 1840ms);
    context.wait_for_all_requests();
    return BagUse::USED;
}

//  How much a healing item of the ITEMS pocket heals, by its description
//  (items.json): HP points, more for the ones that heal it all. 0: not
//  one (Revive, Ether, status medicine).
int heal_rank(const std::string& text){
    auto has = [&](const char* word){
        return story_says(text, word);
    };
    if (has("faint") || has("revive") || has(" pp") || has("level")){
        return 0;
    }
    if (has("fully restores the hp and") || has("heals any status")){
        return 1000;    //  FULL RESTORE
    }
    if (has("fully restores the hp") || has("fully restores hp")){
        return 999;     //  MAX POTION
    }
    //  "It restores the HP of one POKeMON by 200 points." (and the drinks;
    //  Spanish: "... restaura 200 PS de un POKeMON.")
    size_t by_length = 0;
    const size_t by = story_find(text, " by ", &by_length);
    if (by == std::string::npos || !has("point")){
        return 0;
    }
    int value = 0;
    const size_t from = by + by_length;
    for (size_t i = from; i < text.size() && i < from + 5; i++){
        const char c = text[i];
        if (c >= '0' && c <= '9'){
            value = value * 10 + (c - '0');
        }else if (c == 'o' || c == 'O'){
            value = value * 10;     //  OCR: "2OO"
        }else if (value > 0){
            break;
        }
    }
    return value >= 10 && value <= 300 ? value : 0;
}
const char* heal_name(int rank){
    if (rank >= 1000) return "FULL RESTORE";
    if (rank >= 999) return "MAX POTION";
    if (rank >= 200) return "HYPER POTION";
    if (rank >= 50) return "SUPER POTION";
    return "POTION";
}

//  At the battle menu: the best healing item on the Pokemon that is out
//  (the first one in the party menu, which shows the battle order).
//  "restore": it was one that restores all HP (FULL RESTORE, MAX POTION).
//  "last_rank": what was used last in this battle (0: nothing yet). The bag
//  opens on it, and it was the best one there: going through the whole pocket
//  again took some 25 seconds for each item.
BagUse heal_in_battle(ConsoleHandle& console, ProControllerContext& context, bool& restore, int& last_rank){
    int rank = 0;
    restore = false;
    BagUse ret = pick_in_battle_bag(console, context, 0, heal_rank, "healing item", rank, last_rank);
    last_rank = 0;
    if (ret != BagUse::USED){
        return ret;
    }
    console.log(std::string("Using a ") + heal_name(rank) + " on the Pokemon that is out.", COLOR_BLUE);
    //  A: USE / CANCEL (on USE). A: the party menu ("Use on which POKeMON?"),
    //  the cursor on the first one.
    pbf_press_button(context, BUTTON_A, 160ms, 840ms);
    pbf_press_button(context, BUTTON_A, 160ms, 1840ms);
    context.wait_for_all_requests();
    PartyMenuWatcher party(COLOR_RED);
    if (wait_until(console, context, 3000ms, { party }) != 0){
        console.log("The party menu did not open.", COLOR_ORANGE);
        pbf_mash_button(context, BUTTON_B, 2000ms);
        context.wait_for_all_requests();
        return BagUse::FAILED;
    }
    pbf_press_button(context, BUTTON_A, 160ms, 2840ms);
    context.wait_for_all_requests();
    //  "It won't have any effect." goes back to the bag.
    BagWatcher bag(COLOR_RED);
    if (wait_until(console, context, 1000ms, { bag }) == 0){
        console.log("The item had no effect.", COLOR_ORANGE);
        pbf_mash_button(context, BUTTON_B, 2000ms);
        context.wait_for_all_requests();
        return BagUse::FAILED;
    }
    //  "X's HP was restored by N points." Then the turn goes on. The bar fills
    //  first, a point a frame: with 200 of them the text comes only after
    //  this press. So until the party menu is gone.
    pbf_press_button(context, BUTTON_A, 160ms, 840ms);
    context.wait_for_all_requests();
    close_party_message(console, context, 6000ms);
    restore = rank >= 999;
    last_rank = rank;
    return BagUse::USED;
}


//  The X items (the AutoStory option "X items instead of training"): the
//  letters of StoryBattleSettings::x_items. By the words of their
//  description in the bag (items.json: "Raises the SP. ATK stat of POKeMON
//  in battle. Wears off if the POKeMON is withdrawn."); not the vitamins
//  ("base ATTACK stat"), DIRE HIT or GUARD SPEC.
bool x_item_matches(char letter, const std::string& text){
    const char item = story_x_item(text);
    if (item != 0){
        return item == letter;
    }
    auto has = [&](const char* word){
        return story_says(text, word);
    };
    if (has("base") || has("critical") || has("reduction") || !(has("in battle") || has("wears off") || has("withdrawn"))){
        return false;
    }
    switch (letter){
    case 'S': return has("sp. atk") || has("sp.atk") || has("sp atk") || has("sp, atk");
    case 'A': return has("attack");
    case 'P': return has("speed stat") || has("speed");
    case 'D': return has("defense stat") || has("defense");
    case 'Y': return has("accuracy");
    default:  return false;
    }
}
const char* x_item_name(char letter){
    switch (letter){
    case 'S': return "X SPECIAL";
    case 'A': return "X ATTACK";
    case 'P': return "X SPEED";
    case 'D': return "X DEFEND";
    case 'Y': return "X ACCURACY";
    default:  return "X item";
    }
}

//  At the battle menu: the X item "letter" on the Pokemon that is out. It
//  needs no party menu (BattleUseFunc_StatBooster): USE, the message "...
//  rose!" in the bag, A, and the bag closes; the turn goes on. "It won't
//  have any effect." (the stat at its highest) leaves the bag open.
BagUse x_item_in_battle(ConsoleHandle& console, ProControllerContext& context, char letter){
    int rank = 0;
    auto value = [letter](const std::string& text){
        return x_item_matches(letter, text) ? 1 : 0;
    };
    BagUse ret = pick_in_battle_bag(console, context, 0, value, x_item_name(letter), rank);
    if (ret != BagUse::USED){
        return ret;
    }
    console.log(std::string("Using an ") + x_item_name(letter) + " (option \"X items instead of training\").", COLOR_BLUE);
    //  A: USE / CANCEL (on USE). A: used, the message comes.
    pbf_press_button(context, BUTTON_A, 160ms, 840ms);
    pbf_press_button(context, BUTTON_A, 160ms, 1840ms);
    //  A: the message closes, and with it the bag.
    pbf_press_button(context, BUTTON_A, 160ms, 1840ms);
    context.wait_for_all_requests();
    BagWatcher bag(COLOR_RED);
    if (wait_until(console, context, 1000ms, { bag }) == 0){
        console.log(std::string("The ") + x_item_name(letter) + " had no effect.", COLOR_ORANGE);
        pbf_mash_button(context, BUTTON_B, 2000ms);
        context.wait_for_all_requests();
        return BagUse::FAILED;
    }
    return BagUse::USED;
}


}   //  namespace


bool low_on_damage_pp(const StoryBattleMemory& memory, int* left, int* total){
    int sum_left = 0;
    int sum_total = 0;
    for (int i = 0; i < 4; i++){
        const int move = memory.moves[i];
        if (move < 0){
            continue;
        }
        const MoveInfo& info = AutoStoryDex::moves()[(size_t)move];
        if (base_damage(info) <= 0){
            continue;
        }
        sum_total += info.pp;
        if ((memory.no_pp & (1 << i)) == 0){
            sum_left += std::max(0, (int)info.pp - (int)memory.pp_used[i]);
        }
    }
    if (left != nullptr){
        *left = sum_left;
    }
    if (total != nullptr){
        *total = sum_total;
    }
    return sum_total > 0 && sum_left * 3 <= sum_total;
}


std::string read_fight_menu_move(Logger& logger, const ImageViewRGB32& frame, size_t slot){
    if (slot >= 4){
        return std::string();
    }
    const int move = read_move_name(logger, game_box(frame, MOVE_NAME_BOXES[slot]), DARK_TEXT_FILTERS());
    return move < 0 ? std::string() : std::string(AutoStoryDex::moves()[(size_t)move].name);
}
bool fight_menu_slot_empty(const ImageViewRGB32& frame, size_t slot){
    return slot < 4 && move_slot_empty(game_box(frame, MOVE_NAME_BOXES[slot]));
}



struct StoryShinyWatch::Data{
    class Detector : public ShinySoundDetector{
    public:
        using ShinySoundDetector::ShinySoundDetector;
        uint64_t spectrums() const{
            return m_spectrums_processed;
        }
    };

    Data(ConsoleHandle& console, ProControllerContext& context, StoryShinyWatch& watch)
        : scope(static_cast<CancellableScope&>(context))
        , detector(console.logger(), [&watch](float){
            //  From the audio inference thread. Never stops anything.
            std::lock_guard<std::mutex> lg(watch.m_lock);
            watch.m_heard.push_back(current_time());
            if (watch.m_heard.size() > 8){
                watch.m_heard.erase(watch.m_heard.begin());
            }
            return false;
        })
        , session(scope, console, { detector })
    {}

    CancellableHolder<CancellableScope> scope;
    Detector detector;
    InferenceSession session;
};

StoryShinyWatch::StoryShinyWatch(ConsoleHandle& console, ProControllerContext& context)
    : m_console(console)
    , m_context(context)
    , m_started(current_time())
    , m_detector_started(m_started)
    , m_data(new Data(console, context, *this))
{}
StoryShinyWatch::~StoryShinyWatch() = default;

bool StoryShinyWatch::heard(WallClock from, WallClock to) const{
    std::lock_guard<std::mutex> lg(m_lock);
    for (WallClock time : m_heard){
        if (time > m_consumed && time >= from && time <= to){
            return true;
        }
    }
    return false;
}
void StoryShinyWatch::consume(){
    std::lock_guard<std::mutex> lg(m_lock);
    m_consumed = current_time();
}
bool StoryShinyWatch::has_sound() const{
    return m_had_sound || (m_data != nullptr && m_data->detector.spectrums() > 0);
}
void StoryShinyWatch::restart(){
    m_had_sound = has_sound();
    m_data.reset();
    m_detector_started = current_time();
    m_data.reset(new Data(m_console, m_context, *this));
}



std::string read_story_text(
    ConsoleHandle& console, const ImageFloatBox& box, bool bright, Language language
){
    return read_text(console, box, bright, language);
}

std::string read_story_bag_text(const ImageViewRGB32& frame){
    std::string text = read_text(frame, BAG_DESCRIPTION_BOX, true);
    if (text.size() < 8){
        text += " " + read_text(frame, BAG_DESCRIPTION_BOX, false);
    }
    return text;
}

std::string read_people_text(ConsoleHandle& console, const ImageFloatBox& box){
    StoryMemoryScope memory_scope("reading text");
    VideoSnapshot screen = console.video().snapshot();
    ImageViewRGB32 image = game_box(screen, box);
    //  The text box is white. A man's words are blue with a light blue
    //  shadow, a woman's red with a light red one, anything else dark grey
    //  with a light grey one: the letters have little red and green (blue,
    //  dark), or little green and blue (red, dark), their shadows and the
    //  box a lot of all three. (On a picture of the sailor's first page at
    //  the pier of Vermilion City: 188 pixels as dark as read_text() wants
    //  them, 8752 for the first of these.)
    std::string best;
    int most = -1;
    for (int kind = 0; kind < 2 && most < 8; kind++){
        ImageRGB32 bw = kind == 0
            ? to_blackwhite_rgb32_range(image, true, combine_rgb(0, 0, 0), combine_rgb(140, 170, 255))
            : to_blackwhite_rgb32_range(image, true, combine_rgb(0, 0, 0), combine_rgb(255, 128, 128));
        const std::string lower = read_story_letters(story_language(), bw, pixels_per_game_pixel(screen));
        int letters = 0;
        for (char c : lower){
            letters += std::isalpha((unsigned char)c) ? 1 : 0;
        }
        if (letters > most){
            most = letters;
            best = lower;
        }
    }
    while (!best.empty() && best.back() == ' '){
        best.pop_back();
    }
    return best;
}

double move_value(int move, const StoryBattleSettings& settings){
    if (move < 0){
        return 0;
    }
    if (can_estimate(settings)){
        //  Against a middling foe (base defenses 70, no type matchup).
        return damage_estimate(move, settings, settings.lead_level, 70, 70, 1.0);
    }
    const MoveInfo& info = AutoStoryDex::moves()[(size_t)move];
    double score = base_damage(info);
    if (!type_ignores_matchups(info.move_class) &&
        (info.type == settings.lead_type1 || info.type == settings.lead_type2)
    ){
        score *= 1.5;
    }
    if (info.accuracy > 0){
        score *= info.accuracy / 100.0;
    }
    return score;
}

int story_weaken_move(
    const int moves[4], const StoryBattleSettings& settings, const std::string& foe,
    uint8_t excluded, double strongest
){
    return weaken_slot(moves, settings, find_species(foe), excluded, strongest);
}
double story_hit_score(int move, const StoryBattleSettings& settings, const std::string& foe){
    return hit_score(move, settings, find_species(foe));
}
double story_weaken_strongest(double foe_hp, double drop_per_score){
    return drop_per_score > 0 ? std::max(0.0, foe_hp - 0.06) / 1.25 / drop_per_score : -1;
}
int story_best_move(const int moves[4], const StoryBattleSettings& settings, const std::string& foe){
    return best_move_slot(moves, settings, find_species(foe), 0);
}
int story_pick_move(
    Logger& logger, StoryBattleMemory& memory, const StoryBattleSettings& settings,
    const std::string& foe, double foe_hp
){
    const SpeciesInfo* opponent = find_species(foe);
    const uint8_t excluded = moves_left_out(logger, memory, settings, opponent);
    const int seed_slot = leech_seed_slot(memory, settings, opponent, foe_hp, excluded);
    return seed_slot >= 0 ? seed_slot : best_move_slot(memory.moves, settings, opponent, excluded);
}
int story_turns_to_win(const int moves[4], const StoryBattleSettings& settings, const std::string& foe){
    return turns_to_win(moves, settings, find_species(foe));
}

bool story_keeps_move(int move, const StoryBattleSettings& settings){
    if (move < 0){
        return false;
    }
    const MoveInfo& info = AutoStoryDex::moves()[(size_t)move];
    return info.hm ||
        (settings.keep_sweet_scent && std::string(info.name) == "SWEET SCENT") ||
        (settings.keep_return && std::string(info.name) == "RETURN");
}

int choose_move_to_forget(const int moves[4], int new_move, const StoryBattleSettings& settings){
    if (new_move < 0){
        return -1;
    }
    for (int i = 0; i < 4; i++){
        if (moves[i] < 0){
            return -1;      //  Moves not known: keep what we have.
        }
    }
    //  Keep one move of each of the lead's own types if possible: only
    //  compare values. The weakest move that is not an HM goes.
    int worst = -1;
    double worst_value = 1e9;
    for (int i = 0; i < 4; i++){
        if (story_keeps_move(moves[i], settings)){
            continue;
        }
        double value = move_value(moves[i], settings);
        if (value < worst_value){
            worst_value = value;
            worst = i;
        }
    }
    if (worst < 0){
        return -1;
    }
    //  "Keep Sweet Scent": learned in place of the weakest move, whatever
    //  it is worth in battle.
    if (settings.keep_sweet_scent && story_keeps_move(new_move, settings) && !AutoStoryDex::moves()[(size_t)new_move].hm){
        return worst;
    }
    double new_value = move_value(new_move, settings);
    //  Learn when clearly better (10%), so equal moves are not swapped back and forth.
    if (new_value > worst_value * 1.1 + 1){
        return worst;
    }
    return -1;
}



StoryBattleResult run_story_battle(
    ConsoleHandle& console, ProControllerContext& context,
    StoryBattleKind kind,
    const StoryBattleSettings& base_settings,
    StoryBattleMemory& memory
){
    StoryMemoryScope memory_scope("battle");
    memory.battles++;
    memory.fight.start();
    memory.last_slot = -1;
    memory.list_back = 0;
    memory.refused.battle_over();
    memory.caught.clear();
    memory.shiny = false;
    memory.shiny_species.clear();
    memory.shiny_caught = false;
    memory.shiny_to_pc = false;
    memory.dex_registered = false;
    memory.safari_over = false;
    memory.no_balls = false;
    memory.legendary_balls = 0;
    memory.legendary_ultra_balls = 0;
    memory.legendary_ball_worth = 0;
    memory.legendary_no_balls = false;
    memory.no_thunder_wave = false;
    memory.safari_balls = 0;
    memory.restores_used = 0;
    memory.foe_mark = -1;
    memory.owned_by_mark.clear();
    memory.dex_by_mark.clear();
    memory.nidoran_told = false;

    //  The active Pokemon's types count for the moves (same-type bonus).
    StoryBattleSettings settings = base_settings;
    settings.trainer_battle = kind == StoryBattleKind::TRAINER;

    //  Team play (trainer battles): the battle order of the team (team
    //  indexes, the active first; the in-battle party menu shows this
    //  order), who is down, and the foe the active was chosen against.
    const bool team = !settings.team.empty() && kind == StoryBattleKind::TRAINER;
    std::vector<int> order;
    std::vector<bool> down(settings.team.size(), false);
    const SpeciesInfo* foe = nullptr;
    std::string evaluated;
    memory.team_used.clear();
    memory.team_fainted.clear();
    //  The one that is out is not of the team (the team is down: whoever
    //  else is in the party came in).
    bool other_active = false;
    bool all_down_at_start = false;
    //  A party menu opened to switch was closed again with B (nobody better
    //  could come in): seen right after that, it is still that menu, not
    //  the one after a faint.
    WallClock menu_closed_at = WallClock::min();
    int menu_not_closed = 0;
    int menu_not_understood = 0;
    if (team){
        for (size_t i = 0; i < settings.team.size(); i++){
            order.push_back((int)i);
        }
        //  Down since a battle before this one (no REVIVE, no Pokemon Center
        //  since).
        memory.team_fighters = 0;
        memory.team_down_at_start = 0;
        for (size_t i = 0; i < settings.team.size(); i++){
            down[i] = memory.team_down.count((int)i) != 0;
            if (settings.team[i].fights){
                memory.team_fighters++;
                memory.team_down_at_start += down[i] ? 1 : 0;
            }
        }
        //  The game starts the battle with the first of the party that can
        //  fight, and its party menu has the others below it in party order
        //  (BufferBattlePartyOrder()).
        size_t first = 0;
        while (first < down.size() && down[first]){
            first++;
        }
        if (first >= down.size()){
            all_down_at_start = true;
            other_active = true;
            console.log(
                "The whole team is down since the battles before: whoever else is in the party fights.",
                COLOR_ORANGE
            );
        }else if (first > 0){
            order.erase(order.begin() + (std::ptrdiff_t)first);
            order.insert(order.begin(), (int)first);
            const StoryTeamMember& member = settings.team[first];
            settings.lead_type1 = member.type1;
            settings.lead_type2 = member.type2;
            console.log(
                "Team member " + std::to_string(first + 1) + " starts this battle: the ones before it are down "
                "since the battles before.",
                COLOR_ORANGE
            );
        }
        if (!all_down_at_start){
            memory.team_used.insert(order[0]);
        }
    }
    //  The member at battle position "pos" came in.
    auto set_active = [&](int pos){
        std::swap(order[0], order[(size_t)pos]);
        const StoryTeamMember& member = settings.team[(size_t)order[0]];
        settings.lead_type1 = member.type1;
        settings.lead_type2 = member.type2;
        memory.team_used.insert(order[0]);
        memory.reset_active();
        other_active = false;
    };
    //  One without PP for any move (only STRUGGLE) comes last.
    auto member_score = [&](int index, const SpeciesInfo* against){
        const double score = team_score(settings.team[(size_t)index], against);
        return memory.team_no_moves.count(index) != 0 ? score * 0.01 : score;
    };
    auto has_moves = [&](int pos){
        return memory.team_no_moves.count(order[(size_t)pos]) == 0;
    };
    //  The battle position of the best member against "against" (-1: none).
    auto best_position = [&](const SpeciesInfo* against, bool with_active){
        int best = -1;
        double best_score = -1;
        for (size_t p = with_active ? 0 : 1; p < order.size(); p++){
            int index = order[p];
            if (down[(size_t)index] || !settings.team[(size_t)index].fights){
                continue;
            }
            double score = member_score(index, against);
            if (score > best_score){
                best_score = score;
                best = (int)p;
            }
        }
        return best;
    };
    auto score_at = [&](int pos, const SpeciesInfo* against){
        if (pos == 0 && other_active){
            return 0.0;
        }
        int index = order[(size_t)pos];
        return down[(size_t)index] ? 0.0 : member_score(index, against);
    };
    //  The game refused the last switch, because the one that is out cannot
    //  leave (MEAN LOOK, FIRE SPIN...): no other try before it has attacked.
    bool cannot_leave = false;
    //  In the party menu: send in the member at battle position "pos". One
    //  that cannot come in ("X has no energy left to battle!") is down since
    //  a battle before this one (those of this battle are known): the next
    //  best one then, as long as "good_enough" holds for its position.
    //  "fresh": the menu has just opened (the cursor is on the first one).
    //  1: one came in. 0: nobody can, the menu is still open. -1: the menu
    //  is still open and what it says was not understood.
    auto send_member = [&](int pos, bool fresh, const std::function<bool(int)>& good_enough){
        while (pos > 0){
            const int index = order[(size_t)pos];
            const int went = pick_party_slot(console, context, pos, !fresh);
            fresh = false;
            if (went == 1){
                set_active(pos);
                return 1;
            }
            if (went < 0){
                return -1;
            }
            if (went == 2){
                //  Says nothing about the member picked: it is not down.
                console.log("The one that is out cannot leave now: it attacks.", COLOR_ORANGE);
                cannot_leave = true;
                return 0;
            }
            console.log(
                "Team member " + std::to_string(index + 1) + " cannot come in: it is down since a battle before "
                "this one.",
                COLOR_ORANGE
            );
            if (!down[(size_t)index]){
                down[(size_t)index] = true;
                memory.team_down.insert(index);
                if (settings.team[(size_t)index].fights){
                    memory.team_down_at_start++;
                }
            }
            pos = best_position(foe, false);
            if (pos > 0 && !good_enough(pos)){
                pos = -1;
            }
            if (pos > 0){
                console.log("Team member " + std::to_string(order[(size_t)pos] + 1) + " instead.");
            }
        }
        return 0;
    };
    //  A party menu opened to switch, and nobody came in: B closes it (the
    //  one that is out stays, the battle goes on).
    auto close_switch_menu = [&](){
        if (!cannot_leave){
            console.log("Nobody better can come in: the one that is out stays.", COLOR_ORANGE);
        }
        pbf_press_button(context, BUTTON_B, 160ms, 1840ms);
        context.wait_for_all_requests();
        menu_closed_at = current_time();
    };

    StoryBattleResult result = StoryBattleResult::WON;
    bool seen_battle = false;
    bool shared = false;        //  the member came out and the other one went in
    memory.learner.clear();
    memory.player_hp = -1;
    memory.reset_foe();
    //  (Of the one that was out at the end of the last battle. Who has no PP
    //  left is in team_no_moves.)
    memory.no_moves_left = false;
    memory.no_list_in_row = 0;
    memory.menu_seen = false;
    memory.win_read = false;
    memory.last_texts.clear();
    bool decided = false;       //  wild: fight/run/catch decided
    bool run = false;
    bool safari = false;
    int run_attempts = 0;
    bool lost = false;
    //  The trainer is beaten ("PLAYER defeated LEADER BLAINE!", "PLAYER got
    //  $X for winning!"): no Pokemon of the player is sent in after that.
    //  (Build 0.3.0.32, Cinnabar Gym, 7 December 2026: after "You have
    //  earned the VOLCANOBADGE" the overworld with Blaine's text was taken
    //  for the party menu three times. The D-pad presses of the picks walked
    //  the player from (5, 5) to (4, 7), the save after the badge was made
    //  there, and every reset to it failed the walk out of the gym.)
    bool foe_beaten = false;
    auto note_win = [&](const std::string& text){
        if (story_says(text, "defeated") || story_says_prize(text)){
            if (!foe_beaten){
                console.log("The trainer is beaten: " + text);
            }
            foe_beaten = true;
            memory.win_read = true;
            //  "PLAYER defeated LASS JANICE!", "Derrotaste a CHICA MIRNA!".
            memory.fight.beaten(text, "defeated");
            memory.fight.beaten(text, "derrotaste a ");
        }
    };
    //  The battle is lost: "PLAYER is out of usable POKeMON!" and the lines
    //  after it, up to the nurse's words.
    auto note_loss = [&](const std::string& text){
        if (!lost && story_says_lost(text)){
            console.log("The party fainted: " + text, COLOR_RED);
            lost = true;
        }
    };
    //  Why the move of this turn took none of the foe's HP.
    auto note_no_hit = [&](const std::string& text){
        memory.no_hit_read |= story_says_no_hit(text);
    };
    //  The foe that comes next, from the page before "Will PLAYER change
    //  POKeMON?": the question itself does not name it.
    const SpeciesInfo* coming = nullptr;
    WallClock change_answered = WallClock::min();
    //  The one of a YES that the game missed: the question comes again.
    const SpeciesInfo* change_missed = nullptr;
    //  The last texts of the battle, for the log of one whose end was not
    //  read.
    auto keep_text = [&](const std::string& text){
        if (story_says_next_foe(text)){
            const SpeciesInfo* next = species_in_text(text);
            coming = next != nullptr ? next : coming;
        }
        if (text.empty() || (!memory.last_texts.empty() && memory.last_texts.back() == text)){
            return;
        }
        if (memory.last_texts.size() >= 4){
            memory.last_texts.erase(memory.last_texts.begin());
        }
        memory.last_texts.push_back(text);
    };
    int party_after_win = 0;
    //  The same before the battle: no Pokemon fainted yet, so no party menu
    //  can be open. (Build 0.3.0.32, Viridian Gym, 9 December 2026: the
    //  overworld with Giovanni's text was taken for the party menu twice
    //  before the battle began, and after the win four times; there the
    //  picks walked the player away from (2, 3) and the save was made
    //  there.) B goes on with the text and does nothing in the party menu
    //  of a fainted Pokemon (it cannot be closed).
    int party_before_battle = 0;
    int next_slot = 1;
    bool others_started = false;    //  team play: one that is not of the team was sent in
    if (all_down_at_start){
        //  One of the others is out, the team below it in the party menu:
        //  the next of the others comes after the team.
        others_started = true;
        next_slot = (int)settings.team.size() + 1;
        if (next_slot > 5){
            next_slot = 1;
        }
    }
    int unknown_in_row = 0;     //  turns of the loop with nothing recognized
    int list_only_in_row = 0;   //  of those, how many showed the move list
    //  "Move lists" in a row with no move name read: then not taken for the
    //  move list (Route 7, three times in a night: 20 minutes each of
    //  "Moves: [-] [-] [-] [-]", A, + and B changing nothing).
    int unreadable_lists_in_row = 0;
    //  The last press was a blind one ("Nothing recognized"): a move list
    //  open now may be its doing (A on FIGHT), not a pick that did not go
    //  through.
    bool pressed_blind = false;
    //  The last press was an A on a text box without the arrow, or a blind
    //  one: the battle menu may have come up under it, on FIGHT.
    bool list_may_open = false;
    //  A battle for sure: its menu, a move list, a level-up window, a
    //  question or the party menu was seen. (The text detectors read places
    //  of the overworld as a text box: the white one the floor of the S.S.
    //  Anne, and the battle's own did until 1 January 2027.)
    bool battle_confirmed = false;
    int text_only_in_row = 0;   //  turns with only a text box (no arrow) seen
    int party_texts = 0;        //  texts in the party menu's box, closed by the loop
    //  A wild battle before its first battle menu was looked at: what is
    //  done with the foe (caught, run from, fought) is decided at that menu.
    //  Times a text box without the arrow was waited out there instead of
    //  an A, and times the move list, open before the menu was looked at,
    //  was closed again with B. (17 November: the INTIMIDATE of a wild
    //  GYARADOS takes its text past the six seconds waited for the menu. The
    //  A for "only a text box" came as the menu did, on FIGHT, and each of
    //  the 32 GYARADOS of that day was hit with the best move instead of
    //  caught or run from. The first one wanted fainted.)
    int early_text_waits = 0;
    int early_list_backs = 0;
    int own_list_backs = 0;
    //  "IVYSAUR's TACKLE is disabled!" since the last battle menu: the move
    //  list comes back by itself, and the same move is refused again.
    bool disabled_read = false;
    //  Turns with only a white text box seen, one after the other.
    int white_in_row = 0;
    bool white_last = false;
    //  The POKeDEX page seen again and again after it was closed.
    int dex_page_in_row = 0;
    WallClock deadline = current_time() + 20min;
    //  Team play, and another foe is out: the battle goes on. (The Champion's
    //  six, with healing items: 14 to 16 minutes in the emulator, and a console
    //  is slower.)
    auto another_foe = [&](){
        deadline = std::max(deadline, current_time() + 10min);
    };
    WallClock last_activity = current_time();

    //  A shiny: its sound played in the intro of a wild battle. Looked at on
    //  the first battle menu: heard from a little before the battle was
    //  noticed (in the dark only its text shows it) until shortly after the
    //  first thing seen in it ("Wild X appeared!"). The sparkles come before
    //  that text, those of the player's own Pokemon after it.
    const WallClock entered = current_time();
    WallClock intro_seen = WallClock::max();
    const bool wild = kind != StoryBattleKind::TRAINER;
    bool shiny_checked = false;
    bool mark_checked = false;
    bool shiny_catching = false;
    bool shiny_safari = false;
    bool shiny_wanted = false;
    bool shiny_caught = false;
    bool legendary = false;
    bool dex_catch = false;     //  a species wanted for the POKeDEX
    bool dex_hit = false;       //  settings.dex_hit_first: done, or not possible
    bool roamer = false;        //  the roaming legendary: the MASTER BALL
    //  The last thing done in the battle was a ball (no battle menu since).
    bool ball_last = false;
    int last_ball_rank = 0;
    //  Weakening a legendary Pokemon (settings.weaken_legendary): its HP
    //  before the last hit, the most one hit took, the hits so far.
    bool weakened = false;
    double weaken_hp_before = -1;
    double weaken_max_drop = -1;
    int weaken_turns = 0;
    //  ... of the one that is out (lead_faints: another one came in), and the
    //  most a hit took for each point of its move's hit_score(). "Too strong":
    //  what it has left could make the foe faint.
    uint64_t weaken_faints = memory.lead_faints;
    bool weaken_too_strong = false;
    double weaken_score = -1;
    double weaken_per_score = -1;
    bool weaken_first = true;
    //  ... and with damage that never varies (settings.weaken_party): the
    //  member with it was sent in (once a battle), it is out (until it
    //  faints: then lead_faints has gone up), its hits.
    bool fixed_tried = false;
    bool fixed_out = false;
    uint64_t fixed_faints = 0;
    double fixed_share = -1;
    int fixed_turns = 0;
    double balls_from_hp = -1;      //  its HP when the balls began
    //  ZAPDOS is out for its THUNDER WAVE (settings.paralyzer_back): how often
    //  it was used, and the balls thrown when it is used again. (SAFEGUARD
    //  keeps the foe from it for five turns: MEWTWO, HO-OH, LUGIA.)
    bool paralyzer_out = settings.paralyzer_back > 0;
    int paralyzer_waves = 0;
    int paralyzer_again = 0;
    int paralyzer_missed = 0;       //  THUNDER WAVE was picked, the press missed
    int paralyzer_switches = 0;     //  the lead could not come in (FIRE SPIN)
    int paralyzer_switch_at = 0;    //  the balls thrown when it is tried again
    if (paralyzer_out){
        //  The moves without PP are those of the one that led until now.
        memory.forget_pp();
    }
    constexpr int PARALYZER_WAVES = 3;
    constexpr int PARALYZER_BALLS = 4;
    int balls_thrown = 0;
    int throw_failures = 0;
    //  "X was transferred to BILL's PC." (the party is full). Right after the
    //  nickname question it can still look like a question. (27 December 2026:
    //  a shiny MAROWAK in box 5 was counted as one of the party.)
    auto note_pc = [&](const std::string& text){
        if (balls_thrown > 0 && (story_says(text, "transferred") || story_says(text, "pc was full"))){
            memory.shiny_to_pc = true;
        }
    };
    //  A shiny is never attacked by choice. No (more) balls for it: the
    //  battle stops there (settings.shiny_stop), or it is run from. Attacked
    //  only when it does not let the player go.
    auto spare_shiny = [&](){
        return memory.shiny && !shiny_caught && (settings.shiny_stop || run_attempts < 6);
    };
    //  In the Safari Zone: what Pokemon Automation's table of Safari
    //  actions has for this species (read at the first turn), and the turns
    //  of it that are done.
    std::vector<SafariBattleMenuOption> safari_actions;
    bool safari_actions_read = false;
    size_t safari_turn = 0;
    int heals_used = 0;
    int dry_switches = 0;       //  switches after turns in a row without damage
    int struggle_switches = 0;  //  ... because the one that was out had no PP left
    int heal_failures = 0;
    int heal_last_rank = 0;     //  the healing item used last
    //  "X items instead of training": items of settings.x_items used, tries
    //  that failed; the lead's faints at the start (it is out only until one).
    size_t x_used = 0;
    int x_failures = 0;
    //  (Not counted: the one that led for THUNDER WAVE. The lead comes after it.)
    uint64_t x_lead_faints = memory.lead_faints;
    //  "Faster battles" (settings.fast_end): fades to black in this battle
    //  after which the start menu was tried for nothing, and all the fades
    //  looked at. A few of the first or many of the second, and the fade is
    //  no longer looked at in this battle (a place where the screen stays
    //  dark, or something that keeps fading).
    int fade_misses = 0;
    int fades_seen = 0;
    //  Also "Faster battles": a wild battle (not a catch) whose EXP text
    //  was read has nothing left but a level up, a new move and the end;
    //  a trainer battle whose money text was read, the end.
    //  Each of those shows within a moment of the A before it; nothing
    //  for 1.5 seconds then is the end: the start menu is tried at once
    //  (+ opens it only where the player is free to move; in a battle, an
    //  evolution or a scene it does nothing, and no B is pressed before
    //  it is seen: B stops an evolution). Before, the loop waited the
    //  whole 6 seconds (times the wait factor: 9 in the log of 12 December
    //  2026) for nothing of a battle, then looked: some 10 seconds a
    //  battle, and the fade to black above was seen in 1 battle of 7.
    bool exp_read = false;
    int exp_looks = 0;
    WallClock exp_last_a = WallClock::min();
    //  The battle is over: what it was.
    auto over = [&](){
        if (!shiny_caught && legendary && weaken_turns > 0 && !weakened && balls_thrown == 0){
            //  Build 60: DEOXYS (level 30, some 74 HP) fainted from the first hit of the lead
            //  (level 100) in 26 tries in a row, and the log said only "Battle over."
            console.log(
                "The battle ended while it was being weakened, before a ball was thrown: a hit "
                "of this team most likely took all its HP.",
                COLOR_ORANGE
            );
        }
        if (!shiny_caught && ball_last && legendary && !roamer && !shiny_safari && !lost){
            //  Not a catch: that is seen ("Gotcha!", the POKeDEX page, the
            //  nickname question). It got away, by a NO to "Use next
            //  POKeMON?" (PokemonFRLG_AutoStoryQuestion.h), or it fainted.
            //  From 21 to 23 December 2026 this counted as a catch: HO-OH
            //  stood in the POKeDEX table, and was still on Navel Rock. The
            //  save in front of it is loaded for another try.
            console.log(
                "The battle ended right after a ball, and no catch was seen: it got away, or it fainted.",
                COLOR_ORANGE
            );
        }
        if (!shiny_caught){
            return result;
        }
        memory.shiny_caught = true;
        if (shiny_wanted){
            memory.caught = memory.shiny_species;
            return StoryBattleResult::CAUGHT;
        }
        return result == StoryBattleResult::LEAD_FAINTED ? result : StoryBattleResult::WON;
    };

    //  A line of the battle's text, whichever way it was seen: what it tells.
    auto note_line = [&](const std::string& text){
        keep_text(text);
        note_win(text);
        note_loss(text);
        note_no_hit(text);
        note_pc(text);
        disabled_read |= story_says_disabled(text);
        //  "X has no moves left!": the foe's Pokemon cannot say it.
        if (battle_confirmed && story_says(text, "moves left")){
            console.log("No PP left for any move: " + text, COLOR_ORANGE);
            memory.no_moves_left = true;
            if (team && !other_active){
                memory.team_no_moves.insert(order[0]);
            }
        }
        //  "Got away safely!": a wild battle is over, as after the EXP below.
        //  (Some 1,500 of them in a run through the POKeDEX collection, each
        //  with 6 seconds of waiting for nothing at its end.)
        if (wild && battle_confirmed && result == StoryBattleResult::RAN && story_says(text, "away safely")){
            exp_read = true;
        }
        if (story_says(text, "grew to")){
            memory.level_up_seen = true;
            memory.level_ups++;
            memory.member_moves_known = false;
        }
        //  "X gained 123 EXP. Points!" ("puntos de EXP." in Spanish):
        //  the foe fainted; in a wild battle the end is near.
        //  (Not EXPLOSION: the foe's move, and the battle goes on.)
        if (wild && battle_confirmed && story_says(text, "exp") && !story_says(text, "explosion")){
            exp_read = true;
            memory.win_read = true;
        }
        if (battle_confirmed && story_says(text, "exp") && !story_says(text, "explosion") && !story_says_prize(text)){
            //  ... and who took part in it ("" with a nickname).
            const SpeciesInfo* winner = species_in_text(text);
            if (memory.fight.foe_down() && !wild){
                tell_stream(AIPlaysAll::FightTalk::Kind::FOE_DOWN, wild, memory);
            }
            memory.fight.own(winner == nullptr ? "" : winner->name);
        }
        //  "PLAYER got $480 for winning!": the last line of a trainer
        //  battle. (Not where a scene follows: the Champion. A gym
        //  leader's words after the battle cost the two presses of +
        //  for nothing, 3 seconds, then the loop goes on as before.)
        if (!wild && battle_confirmed && !settings.scene_after && story_says_prize(text)){
            exp_read = true;
        }
        if (story_says(text, "trying to learn")){
            memory.learner = text;
        }
        //  "Congratulations! Your X evolved into Y!": a line on the
        //  stream (AIPlaysAll_Commentary.h; the same line read
        //  twice is said once).
        if (story_says(text, "evolved into")){
            console.log("Evolution: " + text, COLOR_BLUE);
            AIPlaysAll::Commentary::comment_on(
                AIPlaysAll::Commentary::Event::EVOLUTION,
                AIPlaysAll::Commentary::evolution_for_viewers(text)
            );
        }
        if (balls_thrown > 0){
            //  "Gotcha! X was caught!" ("It appeared to be caught!"
            //  is one that broke free.)
            if (story_says(text, "gotcha") || story_says(text, "was caught")){
                if (!shiny_caught){
                    console.log(legendary || (dex_catch && !memory.shiny) ? "Caught it!" : "Caught the shiny Pokemon!", COLOR_BLUE);
                    //  Whatever the time: the POKeDEX page and the
                    //  nickname question still have to go by.
                    deadline = std::max(deadline, current_time() + 5min);
                }
                shiny_caught = true;
                shiny_catching = false;
            }
            //  The ghost: "It dodged the thrown BALL! This POKeMON can't be caught!"
            if (story_says(text, "dodged")){
                shiny_catching = false;
            }
        }
        //  "ANNOUNCER: You're out of SAFARI BALLS! Game over!": the
        //  battle ends, then the game takes the player out to the
        //  gate.
        if (story_says(text, "game over") ||
            (story_says(text, "out of") && story_says(text, "safari"))
        ){
            console.log("The Safari Game is over: no SAFARI BALLs left.", COLOR_BLUE);
            memory.safari_over = true;
        }
    };

    while (current_time() < deadline){
        BattleMenuWatcher battle_menu(COLOR_RED);
        StoryQuestionWatcher question(COLOR_RED);
        PartyMenuWatcher party_menu(COLOR_RED);
        AdvanceBattleDialogWatcher advance(COLOR_RED);
        //  After a ball: the POKeDEX page of a species caught the first time.
        PokedexRegisteredWatcher dex_page(COLOR_RED, &console.overlay());
        std::vector<PeriodicInferenceCallback> callbacks{ battle_menu, question, party_menu, advance };
        if (balls_thrown > 0){
            callbacks.emplace_back(dex_page);
        }
        //  Experimental ("Faster battles"): the fade to black at the end of
        //  the battle. Only in a battle that is one for sure and still goes
        //  on as a plain fight or run: not while catching (the POKeDEX page,
        //  the nickname question), not once the party fainted (the screen
        //  then stays black for the game's text).
        BlackScreenWatcher fade(COLOR_RED);
        int fade_index = -1;
        if (settings.fast_end && battle_confirmed && seen_battle && !lost &&
            balls_thrown == 0 && !shiny_catching && !shiny_caught &&
            fade_misses < 3 && fades_seen < 20
        ){
            fade_index = (int)callbacks.size();
            callbacks.emplace_back(fade);
        }
        //  The level-up window (stat gains, then the new stats) hides the
        //  advance arrow, so none of the above sees it: without this the
        //  wait ran out first, some 15 seconds for each of its two pages
        //  (MajorLOL's build 158 log, 4 December 2026: 30 seconds a level).
        BattleLevelUpWatcher level_up_window(COLOR_RED, BattleLevelUpDialog::either, story_language());
        const int level_up_index = (int)callbacks.size();
        callbacks.emplace_back(level_up_window);
        //  While catching: the bag, open when it should not be. An A meant
        //  for a text box without the arrow came as the battle menu did, on
        //  BAG (the cursor stays there after a ball). None of the above sees
        //  the bag, and "Nothing recognized" went round: + and B closed it,
        //  the blind A opened it again, twice, until the third blind press
        //  (B). ZAPDOS, 13 December 2026 (build 0.3.9.4): 15 of 40 balls
        //  took some 55 seconds more each that way.
        BagWatcher stray_bag(COLOR_RED);
        int bag_index = -1;
        if (balls_thrown > 0 && shiny_catching && !shiny_caught){
            bag_index = (int)callbacks.size();
            callbacks.emplace_back(stray_bag);
        }
        //  The same with the move list, which such an A opens when the menu
        //  comes up on FIGHT. None of the above sees it either, and the wait
        //  ran out first, six seconds each time. Only right after such an A.
        BattleSelectionArrowWatcher stray_list(COLOR_RED, &console.overlay(), BATTLE_MOVE_ARROW_BOX);
        int list_index = -1;
        if (list_may_open && battle_confirmed && !lost){
            list_index = (int)callbacks.size();
            callbacks.emplace_back(stray_list);
        }
        list_may_open = false;
        bool own_list = false;
        //  The trainer's words before and after the battle, in the white text
        //  box: a page with its arrow. None of the above sees it, and the wait
        //  ran out first, page after page: a minute of AGATHA's words before the
        //  battle, 45 seconds after it (a Switch, 30 December 2026). The last
        //  page has no arrow: that one is still waited out.
        AdvanceWhiteDialogWatcher white_page(COLOR_RED);
        int white_index = -1;
        if (lost || foe_beaten || (kind == StoryBattleKind::TRAINER && !battle_confirmed)){
            white_index = (int)callbacks.size();
            callbacks.emplace_back(white_page);
        }
        bool white_arrow = false;
        context.wait_for_all_requests();
        const bool exp_look = settings.fast_end && exp_read && exp_looks < 2 && !lost &&
            balls_thrown == 0 && !shiny_catching && !shiny_caught && !legendary;
        int ret = exp_look
            ? wait_until(console, context, current_time() + 1500ms, callbacks)
            : wait_until(console, context, 6000ms, callbacks);
        if (ret < 0 && exp_look){
            exp_looks++;
            StartMenuWatcher start_menu(COLOR_RED);
            const int opened = run_until<ProControllerContext>(
                console, context,
                [](ProControllerContext& ctx){
                    pbf_press_button(ctx, BUTTON_PLUS, 200ms, 1300ms);
                    pbf_press_button(ctx, BUTTON_PLUS, 200ms, 1300ms);
                },
                { start_menu }
            );
            if (opened == 0){
                pbf_mash_button(context, BUTTON_B, 500ms);
                context.wait_for_all_requests();
                const uint64_t took = (uint64_t)std::chrono::duration_cast<Milliseconds>(
                    current_time() - exp_last_a
                ).count();
                memory.exp_ends++;
                memory.exp_end_ms += took;
                console.log(
                    "Battle over: nothing after the last text, and the player is free to move " +
                    std::to_string(took) + " ms after the last A (\"Faster battles\", experimental)."
                );
                return over();
            }
            context.wait_for_all_requests();
            memory.exp_end_misses++;
            console.log(
                "Nothing after the last text for a moment, but the start menu does not open: not over yet. "
                "Going on as before.",
                COLOR_ORANGE
            );
            continue;
        }
        if (white_index >= 0 && ret == white_index){
            //  As when the wait ran out: the white text box is looked at there.
            white_arrow = true;
            ret = -1;
        }
        if (list_index >= 0 && ret == list_index){
            if (!move_names_readable(console)){
                //  Only the look of it: the whole wait again, without it.
                continue;
            }
            //  As when the wait ran out: the move list is looked for there.
            //  (This A opened it: the last pick did go through.)
            own_list = true;
            pressed_blind = true;
            ret = -1;
        }
        if (ret == level_up_index){
            seen_battle = true;
            battle_confirmed = true;
            memory.level_up_seen = true;
            memory.member_moves_known = false;
            last_activity = current_time();
            unknown_in_row = 0;
            console.log("Level-up window.");
            //  A line on the stream now and then (AIPlaysAll_Commentary.h).
            AIPlaysAll::Commentary::comment_on(AIPlaysAll::Commentary::Event::LEVEL_UP, "");
            pbf_press_button(context, BUTTON_A, 160ms, 840ms);
            context.wait_for_all_requests();
            continue;
        }
        if (bag_index >= 0 && ret == bag_index){
            //  B closes it; the battle menu comes back, where the next ball
            //  is thrown the usual way (BAG, the POKe BALLS pocket).
            seen_battle = true;
            battle_confirmed = true;
            last_activity = current_time();
            unknown_in_row = 0;
            pressed_blind = false;
            console.log("The bag is open while catching: B, back to the battle menu.", COLOR_ORANGE);
            pbf_press_button(context, BUTTON_B, 160ms, 840ms);
            context.wait_for_all_requests();
            continue;
        }
        if (fade_index >= 0 && ret == fade_index){
            //  Black. What comes after it, once the picture is back: the
            //  overworld (the battle is over), more of the battle (back from
            //  the party menu or the bag), an evolution, or the overworld
            //  with someone talking.
            const WallClock fade_seen = current_time();
            fades_seen++;
            {
                //  The same part of the game's picture as the watcher above
                //  (PokemonFRLG_DialogDetector.h), now for "no longer black".
                PokemonAutomation::BlackScreenWatcher picture_back(
                    COLOR_RED,
                    GameSettings::instance().GAME_BOX.inner_to_outer({0.231692, 0.0616538, 0.551385, 0.9045}),
                    100, 10,
                    PokemonAutomation::BlackScreenWatcher::FinderType::GONE, 100ms
                );
                //  Still black after 3 seconds: looked at all the same.
                wait_until(console, context, 3000ms, { picture_back });
            }
            bool battle_goes_on = false;
            {
                //  The fade-in takes about a third of a second, and the
                //  game takes no input before it is over. Anything of a
                //  battle in that time: it goes on.
                BattleMenuWatcher menu_again(COLOR_RED);
                StoryQuestionWatcher question_again(COLOR_RED);
                PartyMenuWatcher party_again(COLOR_RED);
                AdvanceBattleDialogWatcher advance_again(COLOR_RED);
                battle_goes_on = wait_until(
                    console, context, 600ms,
                    { menu_again, question_again, party_again, advance_again }
                ) >= 0;
            }
            if (!battle_goes_on){
                //  A text box of the battle (also an evolution: never B
                //  there), a level-up window or overworld text: not free to
                //  move. Left to the loop, which knows what to do with each.
                VideoSnapshot screen = console.video().snapshot();
                BattleLevelUpDetector level_up(COLOR_RED, BattleLevelUpDialog::either, story_language());
                BattleDialogDetector battle_text(COLOR_RED);
                WhiteDialogDetector white_dialog(COLOR_RED);
                battle_goes_on = !screen ||
                    level_up.detect(screen) || battle_text.detect(screen) || white_dialog.detect(screen);
            }
            if (battle_goes_on){
                console.log("The screen faded to black and came back with the battle (or text): it goes on.");
            }else{
                //  Nothing of a battle on the screen. + opens the start menu
                //  only where the player is free to move. (In a battle, an
                //  evolution or a scene, + does nothing.) No B before the
                //  menu is seen: B stops an evolution.
                StartMenuWatcher start_menu(COLOR_RED);
                const int opened = run_until<ProControllerContext>(
                    console, context,
                    [](ProControllerContext& ctx){
                        pbf_press_button(ctx, BUTTON_PLUS, 200ms, 1300ms);
                        pbf_press_button(ctx, BUTTON_PLUS, 200ms, 1300ms);
                    },
                    { start_menu }
                );
                if (opened == 0){
                    pbf_mash_button(context, BUTTON_B, 500ms);
                    context.wait_for_all_requests();
                    const uint64_t took = (uint64_t)std::chrono::duration_cast<Milliseconds>(
                        current_time() - fade_seen
                    ).count();
                    memory.fast_ends++;
                    memory.fast_end_ms += took;
                    console.log(
                        "Battle over: the screen faded to black, and the player is free to move " +
                        std::to_string(took) + " ms later (\"Faster battles\", experimental)."
                    );
                    return over();
                }
                context.wait_for_all_requests();
                //  Two presses of + for nothing (3 seconds): after a few of
                //  those in one battle the fade is no longer looked at.
                fade_misses++;
                memory.fast_end_misses++;
                console.log(
                    "The screen faded to black, nothing of a battle shows, but the start menu does not open: "
                    "the player is not free to move. Going on as before.",
                    COLOR_ORANGE
                );
            }
            continue;
        }
        if (ret >= 0 && intro_seen == WallClock::max()){
            intro_seen = current_time();
        }
        if (ret >= 0){
            unknown_in_row = 0;
            list_only_in_row = 0;
            unreadable_lists_in_row = 0;
            text_only_in_row = 0;
            pressed_blind = false;
        }
        const bool white_before = white_last;
        white_last = false;
        if (ret != 4){
            dex_page_in_row = 0;
        }
        const bool confirmed_before = battle_confirmed;
        if (ret == 0 || ret == 1 || ret == 2){
            battle_confirmed = true;
        }
        if (ret == 0 || ret == 2){
            //  The battle menu or the party menu: the battle goes on.
            exp_read = false;
            memory.win_read = foe_beaten;
            ball_last = false;
        }
        if (ret == 0 || ret == 3){
            //  The battle menu or battle text: the player's HP bar shows.
            VideoSnapshot screen = console.video().snapshot();
            if (screen){
                double hp = read_player_hp(screen);
                if (hp >= 0){
                    memory.player_hp = hp;
                    memory.fight.own_hp(hp, ret == 0);
                    if (team && !other_active && !order.empty() && order[0] >= 0 && order[0] < 6){
                        memory.team_hp[order[0]] = hp;
                    }
                }
            }
        }
        switch (ret){
        case 0:{
            seen_battle = true;
            memory.menu_seen = true;
            last_activity = current_time();
            memory.list_back = 0;   //  The last pick went through.
            own_list_backs = 0;
            disabled_read = false;
            if (wild && !mark_checked){
                //  The game's own word on the species: the ball mark of the
                //  foe's box (at the first menu: a status would clear it).
                mark_checked = true;
                VideoSnapshot screen = console.video().snapshot();
                if (screen){
                    memory.foe_mark = read_caught_mark(screen);
                    console.log(
                        memory.foe_mark == 1 ? "The foe's box has the ball mark: its species is caught already." :
                        memory.foe_mark == 0 ? "The foe's box has no ball mark: its species is not caught yet." :
                        "The ball mark of the foe's box was not read."
                    );
                }
            }
            if (!shiny_checked && wild && settings.catch_legendary){
                shiny_checked = true;
                std::string slug;
                read_opponent(console, slug, settings.legendary_species);
                memory.shiny_species = slug;
                legendary = true;
                shiny_wanted = true;
                shiny_catching = true;
                shiny_safari = false;
                console.log("Catching " + (slug.empty() ? std::string("the legendary Pokemon") : slug) + ".", COLOR_BLUE);
                tell_catching(slug, memory);
            }
            if (!shiny_checked && wild && !settings.roamer_species.empty()){
                std::string slug;
                read_opponent(console, slug, settings.legendary_species);
                if (!slug.empty() && settings.roamer_species.count(slug) != 0){
                    shiny_checked = true;
                    roamer = true;
                    legendary = true;
                    shiny_wanted = true;
                    shiny_catching = true;
                    shiny_safari = false;
                    memory.shiny_species = slug;
                    console.log("The roaming " + slug + "! The MASTER BALL, before it runs.", COLOR_BLUE);
                }
            }
            if (!shiny_checked){
                shiny_checked = true;
                bool is_shiny = false;
                if (wild && settings.shiny_watch != nullptr){
                    is_shiny = settings.shiny_watch->heard(entered - 6s, intro_seen + 3s);
                    if (!is_shiny && look_at_shiny_colors(console, context, 2).answer == ShinyColors::Answer::SHINY){
                        console.log("The shiny sound was not heard, but the colors are those of a shiny.", COLOR_BLUE);
                        is_shiny = true;
                    }
                }
                if (is_shiny){
                    memory.shiny = true;
                    shiny_safari = menu_is_safari(console);
                    std::string slug;
                    read_opponent(console, slug, settings.legendary_species, &memory.nidoran_told);
                    memory.shiny_species = slug;
                    shiny_wanted = !slug.empty() &&
                        (settings.catch_species.count(slug) != 0 || settings.dex_species.count(slug) != 0);
                    console.log("A shiny Pokemon: " + (slug.empty() ? std::string("(not read)") : slug) + "!", COLOR_BLUE);
                    if (settings.shiny_seen){
                        settings.shiny_seen(
                            slug,
                            !(settings.shiny_catch || shiny_wanted)
                                ? std::string("Not caught, run from: \"Catch shiny Pokemon\" is off, or the party has no room for it yet.")
                            : settings.shiny_ask
                                ? std::string("The chat of the stream votes: !go to catch it, !ignore to leave it.")
                            : shiny_safari
                                ? std::string("Catching it with SAFARI BALLs.")
                                : std::string("Catching it with the best ball in the bag.")
                        );
                    }
                    bool go = true;
                    if (settings.shiny_ask && (settings.shiny_catch || shiny_wanted)){
                        go = settings.shiny_ask(slug.empty() ? std::string("a shiny Pokemon") : "a shiny " + slug);
                    }
                    if ((settings.shiny_catch || shiny_wanted) && !go){
                        console.log("Not caught: the chat voted to ignore it.", COLOR_ORANGE);
                    }else if (settings.shiny_catch || shiny_wanted){
                        shiny_catching = true;
                    }else{
                        console.log(
                            "Not caught: \"Catch shiny Pokemon\" is off, or the party slot is still needed for "
                            "the team.",
                            COLOR_ORANGE
                        );
                    }
                }
                //  For the POKeDEX: a species not caught yet. (The two
                //  NIDORANs are told apart by the mark at the end of the
                //  name. If that was not read, they read alike: either,
                //  while one is wanted.) The game's ball mark decides over
                //  the program's list: with it, not caught again; without
                //  it, caught even if the list has it.
                if (!shiny_catching && wild && !settings.dex_shiny_only &&
                    (!settings.dex_species.empty() || !settings.dex_all.empty())
                ){
                    std::string slug;
                    read_opponent(console, slug, settings.legendary_species, &memory.nidoran_told);
                    const bool nidoran = !memory.nidoran_told && slug.rfind("nidoran", 0) == 0 &&
                        (settings.dex_species.count("nidoran-f") != 0 || settings.dex_species.count("nidoran-m") != 0);
                    bool wanted = !slug.empty() && (nidoran || settings.dex_species.count(slug) != 0);
                    if (wanted && memory.foe_mark == 1 && !nidoran && settings.dex_extra.count(slug) != 0){
                        console.log(
                            "The game shows " + slug + " as caught (the ball mark): another one, to evolve.",
                            COLOR_BLUE
                        );
                    }else if (wanted && memory.foe_mark == 1){
                        console.log("The game shows " + slug + " as caught (the ball mark): not caught again.", COLOR_BLUE);
                        wanted = false;
                        if (!nidoran){
                            memory.owned_by_mark = slug;
                        }
                    }else if (!wanted && memory.foe_mark == 0 && !slug.empty() && settings.dex_all.count(slug) != 0){
                        console.log(
                            "The game shows " + slug + " as not caught (no ball mark), though the program's list has it: "
                            "caught for the POKeDEX.",
                            COLOR_BLUE
                        );
                        wanted = true;
                        memory.dex_by_mark = slug;
                    }
                    if (wanted){
                        dex_catch = true;
                        shiny_catching = true;
                        shiny_wanted = true;
                        shiny_safari = menu_is_safari(console);
                        memory.shiny_species = slug;
                        console.log("Catching " + slug + " for the POKeDEX.", COLOR_BLUE);
                        tell_catching(slug, memory);
                    }
                }
            }
            if (shiny_catching && legendary && paralyzer_out && throw_failures < 4 && [&](){
                //  ZAPDOS leads: THUNDER WAVE first, then the lead comes in.
                //  (In the emulator MEWTWO got away 12 times in a row: the six
                //  of the party fainted after some 25 balls. Paralyzed it is
                //  caught half as often again with each ball, and hits less.)
                int paralyzed = -1;
                {
                    VideoSnapshot screen = console.video().snapshot();
                    if (screen){
                        paralyzed = read_foe_paralyzed(screen);
                    }
                }
                //  (Not read, and THUNDER WAVE was used: taken as done.)
                const bool done = paralyzed == 1 || (paralyzed < 0 && paralyzer_waves > 0);
                if (!done && paralyzer_waves < PARALYZER_WAVES){
                    if (balls_thrown < paralyzer_again){
                        return false;       //  SAFEGUARD, most likely: a ball.
                    }
                    if (!move_cursor_to_option(console, context, BattleMenuOption::FIGHT)){
                        return false;
                    }
                    pbf_press_button(context, BUTTON_A, 160ms, 640ms);
                    context.wait_for_all_requests();
                    BattleSelectionArrowWatcher move_list(COLOR_RED, &console.overlay(), BATTLE_MOVE_ARROW_BOX);
                    int slot = -1;
                    bool all_read = false;
                    if (wait_until(console, context, 3000ms, { move_list }) == 0){
                        read_fight_menu(console, memory);
                        all_read = true;
                        for (int i = 0; i < 4; i++){
                            all_read &= memory.moves[i] >= 0;
                            if (slot < 0 && is_thunder_wave(memory.moves[i]) && (memory.no_pp & (1 << i)) == 0){
                                slot = i;
                            }
                        }
                    }
                    if (slot >= 0){
                        if (paralyzer_waves > 0){
                            console.log("It is not paralyzed: THUNDER WAVE once more.", COLOR_BLUE);
                        }else{
                            console.log("THUNDER WAVE first: paralyzed it is caught half as often again.", COLOR_BLUE);
                        }
                        if (!move_cursor_to_option(console, context, slot_option(slot))){
                            pbf_press_dpad(context, DPAD_UP, 160ms, 240ms);
                            pbf_press_dpad(context, DPAD_LEFT, 160ms, 240ms);
                            if (slot % 2 == 1){
                                pbf_press_dpad(context, DPAD_RIGHT, 160ms, 240ms);
                            }
                            if (slot / 2 == 1){
                                pbf_press_dpad(context, DPAD_DOWN, 160ms, 240ms);
                            }
                        }
                        memory.last_slot = slot;
                        pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                        context.wait_for_all_requests();
                        paralyzer_waves++;
                        paralyzer_again = balls_thrown + PARALYZER_BALLS;
                        return true;
                    }
                    pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                    context.wait_for_all_requests();
                    paralyzer_waves = PARALYZER_WAVES;
                    if (all_read){
                        console.log("The one that leads has no THUNDER WAVE.", COLOR_ORANGE);
                        memory.no_thunder_wave = true;
                    }
                }
                if (balls_thrown < paralyzer_switch_at){
                    return false;       //  It could not come in just now: a ball.
                }
                //  The lead of the team, for the weakening.
                console.log(
                    std::string(done ? "It is paralyzed." : "It is not paralyzed: on without it.") +
                    " The team's lead comes in, from party slot " + std::to_string(settings.paralyzer_back + 1) + ".",
                    done ? COLOR_BLUE : COLOR_ORANGE
                );
                int came = -1;
                if (move_cursor_to_option(console, context, BattleMenuOption::POKEMON)){
                    pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                    context.wait_for_all_requests();
                    PartyMenuWatcher party(COLOR_RED);
                    if (wait_until(console, context, 3000ms, { party }) == 0){
                        came = pick_party_slot(console, context, settings.paralyzer_back, true);
                    }
                }
                //  MOLTRES' FIRE SPIN holds ZAPDOS for two to five turns: a ball
                //  in each of them, and the lead is tried again.
                const bool settled = came == 1 || ++paralyzer_switches >= 6;
                if (settled){
                    paralyzer_out = false;
                    memory.reset_active();
                    memory.player_hp = -1;      //  That was ZAPDOS'.
                }
                if (came == 1){
                    return true;
                }
                paralyzer_switch_at = balls_thrown + 1;
                console.log(
                    settled ? "The lead did not come in: on with the one that is out."
                        : "The lead could not come in yet: a ball first.",
                    COLOR_ORANGE
                );
                pbf_mash_button(context, BUTTON_B, 1000ms);
                context.wait_for_all_requests();
                return true;
            }()){
                break;
            }
            if (shiny_catching && legendary && settings.weaken_legendary && weakened && weaken_turns < 40){
                //  It healed itself while the balls came (Mewtwo: RECOVER,
                //  half its HP a time): at full HP a ball catches it half as
                //  often as in the red. Its HP down again first.
                double foe_hp = -1;
                {
                    VideoSnapshot screen = console.video().snapshot();
                    if (screen){
                        foe_hp = read_foe_hp(screen);
                    }
                }
                if (foe_hp >= 0.5 && foe_hp > balls_from_hp + 0.1 &&
                    (memory.lead_faints != weaken_faints || story_weaken_worth(settings.legendary_species, weaken_max_drop))
                ){
                    console.log(
                        "Its HP is up again (" + std::to_string((int)(foe_hp * 100 + 0.5)) + "%): weakening it again.",
                        COLOR_BLUE
                    );
                    weakened = false;
                    //  Its HP since the last hit: its healing, not a hit.
                    weaken_hp_before = -1;
                }
            }
            //  A legendary Pokemon wears the party down (HO-OH: SWIFT, FIRE
            //  BLAST, one try, 14 balls, the six of the party fainted, four
            //  tries in a row on 23 November 2026). A healing item (the
            //  League's FULL RESTOREs) gives the one that is out some eight
            //  turns more, so more balls a try. Before the next ball.
            //  (Not for ZAPDOS, out for its THUNDER WAVE: it makes way anyway.)
            if (shiny_catching && legendary && settings.heal_in_battle && !memory.no_heal_items && !paralyzer_out &&
                memory.player_hp >= 0 && memory.player_hp < 1.0 / 3 && heals_used < 15 && heal_failures < 2
            ){
                console.log(
                    "HP " + std::to_string((int)(memory.player_hp * 100 + 0.5)) + "%: healing with an item before the next ball.",
                    COLOR_BLUE
                );
                bool restore = false;
                switch (heal_in_battle(console, context, restore, heal_last_rank)){
                case BagUse::USED:
                    heals_used++;
                    memory.fight.heal();
                    tell_stream(AIPlaysAll::FightTalk::Kind::HEAL, wild, memory);
                    memory.restores_used += restore ? 1 : 0;
                    memory.player_hp = -1;      //  Seen again on the next turn.
                    break;
                case BagUse::NONE:
                    memory.no_heal_items = true;
                    break;
                case BagUse::FAILED:
                    heal_failures++;
                    break;
                }
                break;
            }
            if (shiny_catching){
                //  The Safari Zone: 20 of the 30 SAFARI BALLs at most (the
                //  game ends when they run out, and the way goes on there).
                //  For the POKeDEX: all of them there (the game ends when
                //  they run out), elsewhere up to dex_max_throws.
                const int max_throws = shiny_safari ? (dex_catch ? 30 : 20)
                    : (legendary ? 99 : (dex_catch ? std::max(1, settings.dex_max_throws) : 60));
                if (balls_thrown >= max_throws || throw_failures >= 4){
                    console.log(
                        dex_catch ? "No more balls thrown at it: running."
                            : legendary ? "No more balls thrown at it." : "No more balls thrown at the shiny.",
                        COLOR_ORANGE
                    );
                    shiny_catching = false;
                }else if (legendary && settings.weaken_legendary && !weakened && !paralyzer_out && [&](){
                    //  Its HP down first: the weakest move, as long as one
                    //  more hit (the most one took so far, a quarter more for
                    //  the random factor) still leaves it 6%. A critical hit
                    //  can still make it faint: then the save before it.
                    double foe_hp = -1;
                    {
                        VideoSnapshot screen = console.video().snapshot();
                        if (screen){
                            foe_hp = read_foe_hp(screen);
                        }
                    }
                    if (memory.lead_faints != weaken_faints){
                        //  Another one is out: what a hit of the one before
                        //  it took says nothing about its hits. (MEWTWO, 30
                        //  December 2026: 5% with LAPRAS' ROCK SMASH, then
                        //  40% with ZAPDOS' DRILL PECK.)
                        weaken_faints = memory.lead_faints;
                        weaken_too_strong = false;
                        weaken_first = false;
                        weaken_max_drop = -1;
                        weaken_hp_before = -1;
                        weaken_per_score = -1;
                    }
                    if (foe_hp >= 0 && weaken_hp_before >= 0 && weaken_hp_before - foe_hp > 0.005){
                        weaken_max_drop = std::max(weaken_max_drop, weaken_hp_before - foe_hp);
                        if (weaken_score > 0){
                            weaken_per_score = std::max(weaken_per_score, (weaken_hp_before - foe_hp) / weaken_score);
                        }
                    }
                    const bool more = story_weaken_more(foe_hp);
                    const bool safe = !weaken_too_strong && story_weaken_hit_safe(foe_hp, weaken_max_drop, weaken_first);
                    //  The member with SONICBOOM or DRAGON RAGE is out: those
                    //  hits, as long as one more surely leaves it some HP.
                    //  (They never vary and are never critical.)
                    if (fixed_out && memory.lead_faints != fixed_faints){
                        console.log("The member sent in for the weakening fainted.", COLOR_ORANGE);
                        fixed_out = false;
                    }
                    if (fixed_out){
                        if (!more || !fixed_damage_hit_safe(foe_hp, fixed_share) || fixed_turns >= 6){
                            fixed_out = false;
                        }else if (move_cursor_to_option(console, context, BattleMenuOption::FIGHT)){
                            pbf_press_button(context, BUTTON_A, 160ms, 640ms);
                            context.wait_for_all_requests();
                            BattleSelectionArrowWatcher move_list(COLOR_RED, &console.overlay(), BATTLE_MOVE_ARROW_BOX);
                            int slot = -1;
                            if (wait_until(console, context, 3000ms, { move_list }) == 0){
                                read_fight_menu(console, memory);
                                for (int i = 0; i < 4 && slot < 0; i++){
                                    const int move = memory.moves[i];
                                    if (move >= 0 && (memory.no_pp & (1 << i)) == 0){
                                        const MoveClass c = AutoStoryDex::moves()[(size_t)move].move_class;
                                        slot = c == MoveClass::FIXED_20 || c == MoveClass::FIXED_40 ? i : -1;
                                    }
                                }
                            }
                            if (slot >= 0){
                                console.log(
                                    "Its HP: " + std::to_string((int)(foe_hp * 100 + 0.5)) + "%. " +
                                    AutoStoryDex::moves()[(size_t)memory.moves[slot]].name + " (at most " +
                                    std::to_string((int)(fixed_share * 100 + 0.5)) + "% of its HP).",
                                    COLOR_BLUE
                                );
                                if (!move_cursor_to_option(console, context, slot_option(slot))){
                                    pbf_press_dpad(context, DPAD_UP, 160ms, 240ms);
                                    pbf_press_dpad(context, DPAD_LEFT, 160ms, 240ms);
                                    if (slot % 2 == 1){
                                        pbf_press_dpad(context, DPAD_RIGHT, 160ms, 240ms);
                                    }
                                    if (slot / 2 == 1){
                                        pbf_press_dpad(context, DPAD_DOWN, 160ms, 240ms);
                                    }
                                }
                                memory.last_slot = slot;
                                pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                                context.wait_for_all_requests();
                                fixed_turns++;
                                weaken_turns++;
                                return true;
                            }
                            console.log("No SONICBOOM or DRAGON RAGE in its move list: the balls now.", COLOR_ORANGE);
                            pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                            context.wait_for_all_requests();
                            fixed_out = false;
                        }else{
                            fixed_out = false;
                        }
                    }else if (!fixed_tried && more && !safe && !settings.weaken_party.empty() &&
                        !story_legendary_heals(settings.legendary_species) &&
                        memory.lead_faints == x_lead_faints && weaken_turns > 0 && weaken_turns < 40
                    ){
                        //  The weakest move of the lead could make it faint
                        //  now: a member with damage that never varies comes
                        //  in. The party menu of the battle is the party's
                        //  order while the lead has not left. ZAPDOS, 13
                        //  December 2026: VINE WHIP took it to 27%, then 58
                        //  balls (some 1.6% each) did not catch it; SONICBOOM
                        //  takes it to some 14% (2% each). (Not for one
                        //  that heals itself: it has its HP back before the
                        //  switch and those small hits have paid off.)
                        fixed_tried = true;
                        int pos = -1;
                        for (size_t i = 1; i < settings.weaken_party.size() && i < 6 && pos < 0; i++){
                            //  (Not one that is only carried along: it would
                            //  not live through a hit.)
                            if (settings.weaken_party[i].fights && fixed_damage_line(settings.weaken_party[i].line) &&
                                memory.team_down.count((int)i) == 0
                            ){
                                pos = (int)i;
                            }
                        }
                        if (pos > 0){
                            const std::set<std::string>& line = settings.weaken_party[(size_t)pos].line;
                            const bool dragon = line.count("dratini") != 0 || line.count("gyarados") != 0;
                            fixed_share = fixed_damage_share(settings.legendary_species, dragon ? 40 : 20);
                        }
                        if (pos > 0 && fixed_damage_hit_safe(foe_hp, fixed_share) &&
                            move_cursor_to_option(console, context, BattleMenuOption::POKEMON)
                        ){
                            console.log(
                                "Its HP: " + std::to_string((int)(foe_hp * 100 + 0.5)) + "%: one more hit of the lead could make it faint. "
                                "Party slot " + std::to_string(pos + 1) + " comes in for SONICBOOM or DRAGON RAGE, damage that never "
                                "varies (at most " + std::to_string((int)(fixed_share * 100 + 0.5)) + "% of its HP a hit).",
                                COLOR_BLUE
                            );
                            pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                            PartyMenuWatcher party(COLOR_RED);
                            context.wait_for_all_requests();
                            if (wait_until(console, context, 3000ms, { party }) == 0 &&
                                pick_party_slot(console, context, pos, true) == 1
                            ){
                                fixed_out = true;
                                fixed_faints = memory.lead_faints;
                                weaken_first = false;
                                weaken_max_drop = -1;
                                weaken_hp_before = -1;
                                weaken_per_score = -1;
                                memory.reset_active();
                                memory.reset_foe();
                                return true;
                            }
                            console.log("The member did not come in: the balls now.", COLOR_ORANGE);
                            pbf_mash_button(context, BUTTON_B, 1000ms);
                            context.wait_for_all_requests();
                        }
                    }
                    if (more && safe && weaken_turns < 40 &&
                        story_weaken_worth(settings.legendary_species, weaken_max_drop)
                    ){
                        std::string slug;
                        const SpeciesInfo* opponent = read_opponent(console, slug, settings.legendary_species);
                        if (move_cursor_to_option(console, context, BattleMenuOption::FIGHT)){
                            pbf_press_button(context, BUTTON_A, 160ms, 640ms);
                            context.wait_for_all_requests();
                            BattleSelectionArrowWatcher move_list(COLOR_RED, &console.overlay(), BATTLE_MOVE_ARROW_BOX);
                            if (wait_until(console, context, 3000ms, { move_list }) == 0){
                                console.log(
                                    "Its HP: " + std::to_string((int)(foe_hp * 100 + 0.5)) + "%. Weakening it.",
                                    COLOR_BLUE
                                );
                                //  Its weaker move out of PP, the next one
                                //  can take far more: only as far as the hits
                                //  so far say that it leaves it some HP.
                                const double strongest = story_weaken_strongest(foe_hp, weaken_per_score);
                                if (use_best_move(console, context, settings, memory, opponent, true, strongest)){
                                    weaken_turns++;
                                    weaken_hp_before = foe_hp;
                                    const int used = memory.last_slot >= 0 && memory.last_slot < 4 ? memory.moves[memory.last_slot] : -1;
                                    weaken_score = used >= 0 ? hit_score(used, settings, opponent) : -1;
                                    return true;
                                }
                                if (!fixed_tried && !settings.weaken_party.empty() &&
                                    !story_legendary_heals(settings.legendary_species) &&
                                    memory.lead_faints == x_lead_faints && weaken_turns > 0
                                ){
                                    //  Once more from the battle menu: the
                                    //  member with SONICBOOM first (above).
                                    weaken_too_strong = true;
                                    return true;
                                }
                            }else{
                                pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                                context.wait_for_all_requests();
                            }
                        }
                    }
                    weakened = true;
                    weaken_too_strong = false;
                    balls_from_hp = foe_hp;
                    console.log(
                        foe_hp < 0
                            ? std::string("Its HP not read: the balls now.")
                            : "Its HP: " + std::to_string((int)(foe_hp * 100 + 0.5)) + "%. The balls now.",
                        COLOR_BLUE
                    );
                    return false;
                }()){
                    break;
                }else if (dex_catch && settings.dex_hit_first && !dex_hit && !memory.shiny && !shiny_safari &&
                    balls_thrown == 0 && memory.lead_faints == x_lead_faints && [&](){
                        //  (Once, whatever comes of it: a miss costs a turn, a
                        //  second hit could make it faint.)
                        dex_hit = true;
                        std::string slug;
                        const SpeciesInfo* opponent = read_opponent(console, slug, settings.legendary_species);
                        if (!move_cursor_to_option(console, context, BattleMenuOption::FIGHT)){
                            return false;
                        }
                        pbf_press_button(context, BUTTON_A, 160ms, 640ms);
                        context.wait_for_all_requests();
                        BattleSelectionArrowWatcher move_list(COLOR_RED, &console.overlay(), BATTLE_MOVE_ARROW_BOX);
                        if (wait_until(console, context, 3000ms, { move_list }) != 0){
                            pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                            context.wait_for_all_requests();
                            return false;
                        }
                        console.log("One hit with the weakest move, then the balls.", COLOR_BLUE);
                        use_best_move(console, context, settings, memory, opponent, true);
                        return true;
                    }()
                ){
                    break;
                }else if (shiny_safari){
                    //  Bait, a rock or a ball: as Pokemon Automation's table
                    //  of Safari actions has it for this species and the
                    //  balls left. (Balls alone catch a CHANSEY 10 times in
                    //  100, the table 19 times: two Safari Games on 16
                    //  November 2026, six CHANSEY, each gone after one to
                    //  four balls. PokemonFRLG_AutoStorySafari.h.)
                    if (!safari_actions_read){
                        safari_actions_read = true;
                        safari_actions = safari_table_actions(console, memory.shiny_species, settings.safari_balls_left);
                        size_t others = 0;
                        std::string first;
                        for (size_t i = 0; i < safari_actions.size(); i++){
                            const SafariBattleMenuOption action = safari_actions[i];
                            others += action == SafariBattleMenuOption::BALL ? 0 : 1;
                            if (i < 12){
                                first += std::string(i == 0 ? "" : ", ") + (
                                    action == SafariBattleMenuOption::BAIT ? "bait" :
                                    action == SafariBattleMenuOption::ROCK ? "rock" : "ball"
                                );
                            }
                        }
                        if (others > 0){
                            console.log(
                                "The Safari table for " + AutoStorySafari::table_name(memory.shiny_species) + " with " +
                                std::to_string(std::max(1, std::min(AutoStorySafari::BALLS_A_GAME, settings.safari_balls_left))) +
                                " SAFARI BALLs left: " + first + (safari_actions.size() > 12 ? ", ..." : "") + " (" +
                                std::to_string(safari_actions.size()) + " turns, balls after them).",
                                COLOR_BLUE
                            );
                        }
                    }
                    const SafariBattleMenuOption action = safari_turn < safari_actions.size()
                        ? safari_actions[safari_turn] : SafariBattleMenuOption::BALL;
                    if (move_cursor_to_option(console, context, action)){
                        safari_turn++;
                        if (action == SafariBattleMenuOption::BALL){
                            balls_thrown++;
                            tell_stream(AIPlaysAll::FightTalk::Kind::BALL, wild, memory);
                            memory.safari_balls++;
                            console.log("SAFARI BALL " + std::to_string(balls_thrown) + (dex_catch ? "." : " at the shiny."), COLOR_BLUE);
                        }else{
                            console.log(
                                std::string(action == SafariBattleMenuOption::BAIT ? "BAIT" : "A ROCK") +
                                " (turn " + std::to_string(safari_turn) + " of the Safari table).",
                                COLOR_BLUE
                            );
                        }
                        pbf_press_button(context, BUTTON_A, 160ms, 1840ms);
                        context.wait_for_all_requests();
                    }else{
                        throw_failures++;
                    }
                    break;
                }else{
                    if ((legendary || memory.shiny) && deadline < current_time() + 150min){
                        //  Up to 99 balls at half a minute each (60 at a
                        //  shiny).
                        deadline = current_time() + 150min;
                    }
                    const bool ultra_only =
                        legendary && settings.catch_legendary && !roamer && !settings.legendary_master &&
                        memory.legendary_ultra_balls >= StoryBattleMemory::LEGENDARY_ULTRA_TRY;
                    switch (throw_best_ball(
                        console, context, legendary && (settings.legendary_master || roamer), last_ball_rank, dex_catch, ultra_only
                    )){
                    case BagUse::USED:
                        balls_thrown++;
                        tell_stream(AIPlaysAll::FightTalk::Kind::BALL, wild, memory);
                        ball_last = true;
                        throw_failures = 0;
                        if (legendary){
                            memory.legendary_balls++;
                            memory.legendary_ultra_balls += last_ball_rank == 3 ? 1 : 0;
                            memory.legendary_ball_worth +=
                                last_ball_rank >= 4 ? 100.0 : (last_ball_rank == 3 ? 2.0 : (last_ball_rank == 2 ? 1.5 : 1.0));
                        }
                        console.log("Ball " + std::to_string(balls_thrown) + (legendary || dex_catch ? "." : " at the shiny."), COLOR_BLUE);
                        break;
                    case BagUse::NONE:
                        if (legendary && settings.catch_legendary && !roamer){
                            //  A legendary Pokemon of the story and no ball
                            //  left: fighting on would only make it faint
                            //  (a minute a try). The battle is left as it
                            //  is: the step fails, and the save in front of
                            //  the Pokemon is loaded.
                            memory.legendary_no_balls = true;
                            console.log(
                                std::string(ultra_only ? "No ULTRA BALLs left (" : "No balls left (") +
                                std::to_string(balls_thrown) + " thrown). The battle is left as it is: "
                                "the save in front of it comes next" +
                                (ultra_only ? ", and with it the ULTRA BALLs." : "."),
                                COLOR_ORANGE
                            );
                            return StoryBattleResult::OUT_OF_BALLS;
                        }
                        console.log(
                            dex_catch ? "No balls left: running." : "No balls left for the shiny.",
                            COLOR_ORANGE
                        );
                        shiny_catching = false;
                        if (dex_catch){
                            memory.no_balls = true;
                        }
                        break;
                    case BagUse::FAILED:
                        throw_failures++;
                        break;
                    }
                    break;
                }
            }
            if (!shiny_catching && spare_shiny()){
                if (settings.shiny_stop){
                    console.log("The shiny is not attacked: the battle is left as it is.", COLOR_BLUE);
                    throw StoryShinyLeft{
                        memory.shiny_species,
                        balls_thrown == 0
                            ? std::string("No ball could be thrown at it.")
                            : std::to_string(balls_thrown) + (balls_thrown == 1 ? " ball" : " balls") +
                                " did not catch it, and no more are thrown."
                    };
                }
                if (!run){
                    console.log("The shiny is not attacked: running.", COLOR_ORANGE);
                    run = true;
                }
            }
            //  "X items instead of training": the items of the plan for this
            //  fight, one a turn, against the trainer's Pokemon the plan names
            //  (x-items-sim: the one that hurts the lead least), while the
            //  lead is out and its HP above half. A turn on an item is a free
            //  hit for the foe: against the others they cost more than they
            //  bring.
            if (kind == StoryBattleKind::TRAINER && x_used < settings.x_items.size() && x_failures < 2 &&
                !other_active && (!team || (!order.empty() && order[0] == 0)) &&
                memory.lead_faints == x_lead_faints && (memory.player_hp < 0 || memory.player_hp > 0.5)
            ){
                std::string slug;
                read_opponent(console, slug, settings.legendary_species);
                if (slug == settings.x_species){
                    switch (x_item_in_battle(console, context, settings.x_items[x_used])){
                    case BagUse::USED:
                        x_used++;
                        memory.fight.x_item();
                        tell_stream(AIPlaysAll::FightTalk::Kind::X_ITEM, wild, memory);
                        break;
                    case BagUse::NONE:
                        //  None (left) in the bag: the next letter.
                        x_used++;
                        break;
                    case BagUse::FAILED:
                        x_failures++;
                        break;
                    }
                    break;
                }
            }
            //  No PP left for any move: STRUGGLE does next to nothing, and each
            //  healing item only buys more of it. Another team member comes in.
            //  (The Champion of the second League on a Switch, build 0.3.26.8, 30
            //  December 2026: BLASTOISE used up its last PP on the fifth of six,
            //  then 26 turns of STRUGGLE and all ten healing items, until the
            //  battle's 20 minutes were over. LAPRAS, hardly used so far, was
            //  never sent in. In the emulator: 18 turns of it in the first
            //  League, and the member after it won in a minute and a half.)
            if (team && !other_active && memory.no_moves_left){
                memory.team_no_moves.insert(order[0]);
                const int pos = best_position(foe, false);
                if (pos > 0 && has_moves(pos) && struggle_switches < 5 && !cannot_leave &&
                    move_cursor_to_option(console, context, BattleMenuOption::POKEMON)
                ){
                    struggle_switches++;
                    console.log(
                        "The one that is out has no PP left: team member " +
                        std::to_string(order[(size_t)pos] + 1) + " comes in.",
                        COLOR_ORANGE
                    );
                    pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                    PartyMenuWatcher party(COLOR_RED);
                    context.wait_for_all_requests();
                    if (wait_until(console, context, 3000ms, { party }) == 0){
                        if (send_member(pos, true, has_moves) != 1){
                            close_switch_menu();
                            if (cannot_leave){
                                //  Not a switch: tried again on the next turn
                                //  (FIRE SPIN and SAND TOMB end).
                                struggle_switches--;
                            }
                        }
                    }else{
                        console.log("The party menu did not open.", COLOR_ORANGE);
                        pbf_mash_button(context, BUTTON_B, 1000ms);
                    }
                    break;
                }
            }
            //  Four turns in a row without damage to this foe: the active one
            //  cannot hit it (confused, asleep, or the foe's evasion up), and
            //  a healing item only buys more such turns. Another team member
            //  that does well against it comes in (switching out also ends
            //  the confusion). Build 0.3.0.104, Agatha, 12 December 2026:
            //  VENUSAUR against GENGAR (CONFUSE RAY, DOUBLE TEAM): RAZOR LEAF
            //  and VINE WHIP "took none" 14 of 17 turns, three FULL RESTOREs
            //  went to it and the bag had no healing item left.
            if (team && !other_active && foe != nullptr && memory.dry_turns >= 4 && dry_switches < 2 && !cannot_leave){
                const int pos = best_position(foe, false);
                const double here = score_at(0, foe);
                auto good_enough = [&](int p){ return score_at(p, foe) >= here * 0.75 && score_at(p, foe) > 0; };
                if (pos > 0 && good_enough(pos) && move_cursor_to_option(console, context, BattleMenuOption::POKEMON)){
                    dry_switches++;
                    console.log(
                        std::to_string(memory.dry_turns) + " turns in a row without damage to " + foe->name +
                        " (a miss, confusion, sleep or its evasion): team member " +
                        std::to_string(order[(size_t)pos] + 1) + " comes in.",
                        COLOR_ORANGE
                    );
                    memory.dry_turns = 0;
                    pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                    PartyMenuWatcher party(COLOR_RED);
                    context.wait_for_all_requests();
                    if (wait_until(console, context, 3000ms, { party }) == 0){
                        if (send_member(pos, true, good_enough) != 1){
                            close_switch_menu();
                            if (cannot_leave){
                                //  Not a switch: tried again after four more
                                //  such turns (FIRE SPIN and WRAP end).
                                dry_switches--;
                            }
                        }
                    }else{
                        console.log("The party menu did not open.", COLOR_ORANGE);
                        pbf_mash_button(context, BUTTON_B, 1000ms);
                    }
                    break;
                }
            }
            //  Low on HP in a trainer battle: a healing item instead of a move.
            //  (In a team battle only for one of the team that fights: whoever
            //  else is out, because nobody of them is left, is not worth it.)
            if (kind == StoryBattleKind::TRAINER && settings.heal_in_battle && !memory.no_heal_items &&
                (!team || (!other_active && settings.team[(size_t)order[0]].fights)) &&
                memory.player_hp >= 0 && memory.player_hp < 1.0 / 3 && heals_used < 10 && heal_failures < 2
            ){
                console.log(
                    "HP " + std::to_string((int)(memory.player_hp * 100 + 0.5)) + "%: healing with an item.",
                    COLOR_BLUE
                );
                bool restore = false;
                switch (heal_in_battle(console, context, restore, heal_last_rank)){
                case BagUse::USED:
                    heals_used++;
                    memory.fight.heal();
                    tell_stream(AIPlaysAll::FightTalk::Kind::HEAL, wild, memory);
                    memory.restores_used += restore ? 1 : 0;
                    memory.player_hp = -1;      //  Seen again on the next turn.
                    break;
                case BagUse::NONE:
                    memory.no_heal_items = true;
                    break;
                case BagUse::FAILED:
                    heal_failures++;
                    break;
                }
                break;
            }
            if ((settings.share_position > 0 || settings.slow_share_position > 0) &&
                !shared && !run && kind == StoryBattleKind::WILD_FIGHT
            ){
                shared = true;
                //  The member was sent out: it gets half the experience. Its
                //  moves first (it may learn one while the other fights),
                //  then the other one comes in. They stay the same until a
                //  level-up: no need to read them every battle.
                if (memory.member_moves_known){
                    //  The member is the active one.
                    for (int i = 0; i < 4; i++){
                        memory.moves[i] = memory.member_moves[i];
                    }
                }else if (move_cursor_to_option(console, context, BattleMenuOption::FIGHT)){
                    pbf_press_button(context, BUTTON_A, 160ms, 640ms);
                    context.wait_for_all_requests();
                    BattleSelectionArrowWatcher move_list(COLOR_RED, &console.overlay(), BATTLE_MOVE_ARROW_BOX);
                    if (wait_until(console, context, 3000ms, { move_list }) == 0){
                        read_fight_menu(console, memory);
                        for (int i = 0; i < 4; i++){
                            memory.member_moves[i] = memory.moves[i];
                            if (memory.moves[i] >= 0){
                                memory.member_moves_known = true;
                            }
                        }
                    }
                    pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                    context.wait_for_all_requests();
                }
                int position = settings.share_position;
                bool switch_in = true;
                if (position <= 0){
                    //  The member fights alone, unless this foe takes it long.
                    std::string slug;
                    const SpeciesInfo* seen = read_opponent(console, slug, settings.legendary_species);
                    const int turns = turns_to_win(memory.moves, settings, seen);
                    if (turns >= 4){
                        console.log(
                            "The member needs about " + std::to_string(turns) + " turns against " +
                            (seen == nullptr ? std::string("this foe") : std::string(seen->name)) +
                            ": the other one comes in, the experience is shared.",
                            COLOR_BLUE
                        );
                        position = settings.slow_share_position;
                    }else{
                        switch_in = false;
                    }
                }
                if (switch_in){
                    if (move_cursor_to_option(console, context, BattleMenuOption::POKEMON)){
                        console.log("Shared experience: battle position " + std::to_string(position + 1) + " comes in.");
                        pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                        PartyMenuWatcher party(COLOR_RED);
                        context.wait_for_all_requests();
                        if (wait_until(console, context, 3000ms, { party }) == 0){
                            if (pick_party_slot(console, context, position, false) != 1){
                                //  It cannot come in (it has fainted): the
                                //  member fights on.
                                console.log("The other one did not come in: the member fights.", COLOR_ORANGE);
                                pbf_mash_button(context, BUTTON_B, 1000ms);
                                context.wait_for_all_requests();
                                break;
                            }
                            memory.player_hp = -1;  //  That was the member's.
                            settings.lead_type1 = settings.share_type1;
                            settings.lead_type2 = settings.share_type2;
                            settings.lead_species = settings.share_species;
                            settings.lead_level = settings.share_level;
                            memory.reset_active();
                        }else{
                            console.log("The party menu did not open.", COLOR_ORANGE);
                            pbf_mash_button(context, BUTTON_B, 1000ms);
                        }
                    }else{
                        console.log("POKeMON not selected: the member fights.", COLOR_ORANGE);
                    }
                    break;
                }
                //  The member fights: on to its move, in this same menu.
            }
            if (team){
                //  A new foe: the best answer comes in, if much better than
                //  the active (the switch costs the turn).
                std::string slug;
                const SpeciesInfo* seen = read_opponent(console, slug, settings.legendary_species);
                if (seen != nullptr){
                    foe = seen;
                }
                if (seen != nullptr && slug != evaluated){
                    evaluated = slug;
                    another_foe();
                    int pos = best_position(foe, false);
                    if (pos > 0 && !cannot_leave && score_at(pos, foe) >= score_at(0, foe) * 1.5 + 0.5 &&
                        move_cursor_to_option(console, context, BattleMenuOption::POKEMON)
                    ){
                        console.log("Switching to team member " + std::to_string(order[(size_t)pos] + 1) + " against " + seen->name + ".");
                        pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                        PartyMenuWatcher party(COLOR_RED);
                        context.wait_for_all_requests();
                        if (wait_until(console, context, 3000ms, { party }) == 0){
                            if (send_member(pos, true, [&](int p){ return score_at(p, foe) >= score_at(0, foe) * 1.5 + 0.5; }) != 1){
                                close_switch_menu();
                            }
                        }else{
                            console.log("The party menu did not open.", COLOR_ORANGE);
                            pbf_mash_button(context, BUTTON_B, 1000ms);
                        }
                        break;
                    }
                }
            }
            if (!decided){
                decided = true;
                safari = menu_is_safari(console);
                //  A wanted species: in a catch step, and also when met on
                //  the way in a wild battle.
                //  (Not a shiny that is run from: no balls for it, or the
                //  chat said no. auto_catch() takes the first ball of the
                //  bag, and that can be the MASTER BALL.)
                bool catching = !safari && !run && (kind == StoryBattleKind::CATCH ||
                    (kind == StoryBattleKind::WILD && !settings.catch_species.empty()));
                bool wanted = false;
                if (catching){
                    std::string slug;
                    read_opponent(console, slug, settings.legendary_species);
                    wanted = settings.catch_species.count(slug) != 0;
                    if (wanted){
                        console.log("Catching " + slug + ".");
                        tell_catching(slug, memory);
                        //  (Its HP bar is not followed in there.)
                        memory.fight.own_changed();
                        int thrown = auto_catch(console, context, settings.catch_balls);
                        if (thrown > 0){
                            console.log("Caught " + slug + ".", COLOR_BLUE);
                            memory.caught = slug;
                            return StoryBattleResult::CAUGHT;
                        }
                        //  Not caught (out of balls?) or the battle went on.
                        if (in_overworld(console, context)){
                            return StoryBattleResult::RAN;
                        }
                    }
                }
                if (safari){
                    console.log("Safari Zone battle: running.");
                    run = true;
                }else if (kind == StoryBattleKind::WILD_RUN || (kind == StoryBattleKind::WILD && settings.wild_run)){
                    run = true;
                }else if (kind == StoryBattleKind::CATCH || wanted){
                    run = true;
                }
            }
            //  A wild battle on the way that can only cost the team: low on
            //  HP, or few attacks left. Running keeps what is left for the
            //  trainers ahead. (Mt. Moon, 5 December 2026: a BULBASAUR
            //  without PP for VINE WHIP fought every ZUBAT and PARAS on the
            //  way and fainted; 6 December: TACKLE and VINE WHIP both ran out
            //  of PP on the way, and SUPER NERD MIGUEL's VOLTORB got GROWL.)
            if (!run && kind == StoryBattleKind::WILD){
                const bool low = memory.player_hp >= 0 && memory.player_hp < 0.25;
                int left = 0;
                int total = 0;
                if (low || low_on_damage_pp(memory, &left, &total)){
                    console.log(
                        low ? "Low on HP in a wild battle: running."
                            : "Few attacks left (" + std::to_string(left) + " of " + std::to_string(total) +
                              " PP): running from the wild battle.",
                        COLOR_ORANGE
                    );
                    run = true;
                }
            }
            if (run && run_attempts < 6){
                run_attempts++;
                result = StoryBattleResult::RAN;
                run_from_battle(console, context, safari);
            }else{
                if (run){
                    console.log("Could not run away. Fighting.", COLOR_ORANGE);
                    result = StoryBattleResult::WON;
                }
                fight_one_turn(console, context, settings, memory);
                cannot_leave = false;
                if (team && !other_active && memory.no_list_in_row == 0){
                    //  Its move list opened: it has PP.
                    memory.team_no_moves.erase(order[0]);
                }
            }
            break;
        }
        case 1:{
            last_activity = current_time();
            std::string text;
            Question q = read_question(console, text);
            note_win(text);
            note_pc(text);
            switch (q){
            case Question::DELETE_MOVE:{
                bool member_learns = false;
                if (shared){
                    //  The member that stayed out learns, unless the text
                    //  named another Pokemon.
                    member_learns = memory.learner.empty();
                    for (const std::string& slug : settings.share_members){
                        if (memory.learner.find(slug) != std::string::npos){
                            member_learns = true;
                        }
                    }
                }
                if (member_learns){
                    //  Its moves and its types (the settings it came in with).
                    int active[4];
                    for (int i = 0; i < 4; i++){
                        active[i] = memory.moves[i];
                        memory.moves[i] = memory.member_moves[i];
                    }
                    handle_move_learning(console, context, base_settings, memory, text);
                    for (int i = 0; i < 4; i++){
                        memory.member_moves[i] = memory.moves[i];
                        memory.moves[i] = active[i];
                    }
                }else{
                    handle_move_learning(console, context, settings, memory, text);
                }
                memory.learner.clear();
                break;
            }
            case Question::STOP_LEARNING:
                answer(context, true);
                break;
            case Question::USE_NEXT:
                //  YES: the party menu comes, and counts the faint. (NO
                //  runs from the battle.)
                ball_last = false;
                answer(context, true);
                break;
            case Question::SWITCH:
                if (team){
                    //  "FOE is about to use X." and, on the next page, "Will
                    //  PLAYER change POKeMON?": a free switch to the best
                    //  answer.
                    const WallClock now = current_time();
                    const bool again = change_answered != WallClock::min() && now - change_answered < 6s;
                    const bool missed = again && coming == nullptr && change_missed != nullptr;
                    const SpeciesInfo* next = coming != nullptr ? coming : missed ? change_missed : species_in_text(text);
                    coming = nullptr;
                    change_missed = nullptr;
                    change_answered = now;
                    if (next == nullptr){
                        //  (The question stays on screen for a moment after
                        //  its answer, and is answered once more.)
                        if (!again){
                            console.log("The foe that comes next was not read: no change.", COLOR_ORANGE);
                        }
                    }else{
                        foe = next;
                        evaluated = next->slug;
                        another_foe();
                        int pos = best_position(next, false);
                        //  (No PP left for the one that is out: anyone who has some.)
                        const bool spent = !other_active && !has_moves(0);
                        auto better = [&](int p){
                            return spent ? has_moves(p) : score_at(p, next) >= score_at(0, next) * 1.25 + 0.25;
                        };
                        if (pos > 0 && better(pos)){
                            console.log("Switching to team member " + std::to_string(order[(size_t)pos] + 1) + " against " + next->name + ".");
                            answer(context, true);
                            PartyMenuWatcher party(COLOR_RED);
                            if (wait_until(console, context, 3000ms, { party }) == 0){
                                if (send_member(pos, true, better) != 1){
                                    close_switch_menu();
                                }
                            }else{
                                //  The game missed the A: YES once more when
                                //  the question is read again, and if it is
                                //  not, the battle menu may still switch.
                                console.log("The party menu did not open.", COLOR_ORANGE);
                                evaluated = "";
                                change_missed = missed ? nullptr : next;
                                change_answered = current_time();
                            }
                            break;
                        }
                        console.log(std::string(next->name) + " comes next: no change.");
                    }
                }
                answer(context, false);
                break;
            case Question::NICKNAME:
                //  Asked only for a Pokemon just caught.
                if (balls_thrown > 0 && !shiny_caught){
                    console.log("Caught it! (the nickname question)", COLOR_BLUE);
                    shiny_caught = true;
                    shiny_catching = false;
                    deadline = std::max(deadline, current_time() + 5min);
                }
                answer(context, false);
                break;
            case Question::UNKNOWN:
                if (text.empty() && !confirmed_before){
                    //  Nothing in the box, before the battle is one for sure:
                    //  the question's detector on the start of a battle (a
                    //  capture of December 2026: 49 battles of 49, each then
                    //  1.3 s more). B moves its text on, without the waits
                    //  of an answer.
                    pbf_press_button(context, BUTTON_B, 160ms, 340ms);
                    context.wait_for_all_requests();
                    break;
                }
                //  No question: a line of the battle, on a screen that looked
                //  like one. In a gym the light floor at the right passes for
                //  the YES/NO box at nearly every line, and what they said was
                //  lost: "PLAYER is out of usable POKeMON!" too, so that A was
                //  pressed "blind" all the way to the nurse (a tester's fights
                //  with Erika, 28 December 2026).
                if (!lost){
                    note_line(text);
                }
                answer(context, false);
                exp_last_a = current_time();
                break;
            }
            break;
        }
        case 2:
            last_activity = current_time();
            if (team && menu_closed_at != WallClock::min() && current_time() - menu_closed_at < 5s &&
                ++menu_not_closed <= 3
            ){
                //  Still the menu that was opened to switch.
                console.log("The party menu is still open: B.", COLOR_ORANGE);
                pbf_press_button(context, BUTTON_B, 160ms, 1840ms);
                context.wait_for_all_requests();
                menu_closed_at = current_time();
                break;
            }
            if (foe_beaten){
                //  After the win nobody is sent in: what looks like the
                //  party menu is the overworld with someone's text (white
                //  box at the bottom, dark at the left). D-pad presses
                //  there walk the player off the route. If + opens the
                //  start menu, the battle is over; else A goes on with the
                //  text (B alone could stop an evolution).
                console.log("Looks like the party menu after the trainer was beaten: no pick, the overworld is looked for.", COLOR_ORANGE);
                if (in_overworld(console, context)){
                    console.log("Battle over (the overworld).");
                    return over();
                }
                if (++party_after_win > 5){
                    OperationFailedExceptionWithScreenshot::fire(
                        ErrorReportMode::SEND_ERROR_REPORT,
                        "run_story_battle(): The party menu seen again and again after the trainer was beaten.",
                        console
                    );
                }
                pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                context.wait_for_all_requests();
                break;
            }
            if (!seen_battle && !all_down_at_start && ++party_before_battle <= 5){
                console.log("Looks like the party menu before the battle was seen: no pick, B for the text.", COLOR_ORANGE);
                pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                context.wait_for_all_requests();
                break;
            }
            if (seen_battle){
                memory.lead_faints++;
                result = StoryBattleResult::LEAD_FAINTED;
            }
            if (team){
                //  The one that was out fainted: the best one left against
                //  the foe.
                if (!other_active){
                    down[(size_t)order[0]] = true;
                    memory.team_fainted.insert(order[0]);
                    memory.team_down.insert(order[0]);
                }
                int pos = best_position(foe, false);
                if (pos > 0){
                    console.log("Sending in team member " + std::to_string(order[(size_t)pos] + 1) + ".");
                    const int sent = send_member(pos, menu_not_understood == 0, [](int){ return true; });
                    if (sent == 1 || (sent < 0 && ++menu_not_understood <= 2)){
                        //  (Not understood: the loop looks at it again.)
                        break;
                    }
                }
                //  The team is down: whoever else is in the party (the
                //  legendary birds). They are below the team in this menu
                //  (the battle order: only the one that fights changes
                //  places with the first). The first time; after that the
                //  slots go round as they do.
                if (!others_started){
                    others_started = true;
                    next_slot = std::max(next_slot, (int)settings.team.size());
                    if (next_slot > 5){
                        next_slot = 1;
                    }
                }
                other_active = true;
            }
            if (paralyzer_out){
                //  ZAPDOS fainted: the team's lead comes in from its place, and
                //  from here on it is as if it had led.
                paralyzer_out = false;
                next_slot = settings.paralyzer_back;
                send_next_pokemon(console, context, next_slot);
                const bool lead_came = next_slot == (settings.paralyzer_back >= 5 ? 1 : settings.paralyzer_back + 1);
                next_slot = 1;
                if (lead_came){
                    x_lead_faints = memory.lead_faints;
                    memory.reset_active();
                    break;
                }
            }else{
                send_next_pokemon(console, context, next_slot);
            }
            //  Whoever came in: not the Pokemon the moves were valued for
            //  (its species and types are not known: by power and type
            //  alone, no same-type bonus).
            settings.lead_species = nullptr;
            settings.lead_level = 0;
            settings.lead_type1 = AutoStoryDex::Type::MYSTERY;
            settings.lead_type2 = AutoStoryDex::Type::MYSTERY;
            memory.reset_active();
            break;
        case 3:{
            last_activity = current_time();
            seen_battle = true;
            //  The picture of the text, then the A that advances it at once
            //  (B would cancel an evolution): the text is read while the A
            //  goes and the next line prints. Whatever the text says, it
            //  gets the A. (Read first, the A came 1.5 to 2 seconds after
            //  the arrow, three or four times a battle: the log of 12
            //  December 2026, Victory Road training.)
            VideoSnapshot text_screen = console.video().snapshot();
            pbf_press_button(context, BUTTON_A, 160ms, 340ms);
            exp_last_a = current_time();
            if (!lost){
                std::string text = read_text(text_screen, BATTLE_TEXT_BOX, true);
                note_line(text);
            }
            break;
        }
        case 4:
            //  The POKeDEX page of the caught species: B closes it.
            last_activity = current_time();
            if (memory.dex_registered && ++dex_page_in_row >= 3 && in_overworld(console, context)){
                //  Pokemon Tower 7F after a HAUNTER went to the PC: the
                //  floor looked like the POKeDEX page, and B went on for
                //  19 minutes until the 20-minute limit.
                if (lost){
                    return StoryBattleResult::LOST;
                }
                if (!seen_battle){
                    return StoryBattleResult::NO_BATTLE;
                }
                console.log("Battle over: the POKeDEX page was only the look of the place.");
                return over();
            }
            if (!memory.dex_registered){
                console.log("A new species in the POKeDEX.", COLOR_BLUE);
            }
            memory.dex_registered = true;
            pbf_press_button(context, BUTTON_B, 160ms, 840ms);
            context.wait_for_all_requests();
            break;
        default:{
            if (current_time() - last_activity > 3min){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "run_story_battle(): Nothing recognized for 3 minutes.",
                    console
                );
            }
            //  The battle text box without the advance arrow: FRLG shows no
            //  arrow on some last lines (a trainer's words when defeated), and
            //  an evolution shows the box while it runs. A goes on in both
            //  cases. Never B here: B stops an evolution.
            VideoSnapshot screen = console.video().snapshot();

            //  The level-up window over the right of the screen (the stat
            //  gains, then the new stats). It hides the advance arrow. A
            //  goes on.
            BattleLevelUpDetector level_up(COLOR_RED, BattleLevelUpDialog::either, story_language());
            if (!white_arrow && level_up.detect(screen)){
                seen_battle = true;
                battle_confirmed = true;
                memory.level_up_seen = true;
                memory.member_moves_known = false;
                last_activity = current_time();
                unknown_in_row = 0;
                console.log("Level-up window.");
                //  A line on the stream now and then (AIPlaysAll_Commentary.h).
                AIPlaysAll::Commentary::comment_on(AIPlaysAll::Commentary::Event::LEVEL_UP, "");
                pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                context.wait_for_all_requests();
                break;
            }

            //  The move list is open (a pick that did not go through): pick
            //  a move. Pressing A or B blindly here would go round in
            //  circles with the battle menu.
            {
                BattleSelectionArrowWatcher move_list(COLOR_RED, &console.overlay(), BATTLE_MOVE_ARROW_BOX);
                bool list_open = !white_arrow && wait_until(console, context, 500ms, { move_list }) == 0;
                if (list_open && !move_names_readable(console)){
                    console.log("Looked like the move list, but no move name is there.", COLOR_ORANGE);
                    list_open = false;
                }
                if (list_open){
                    //  move_names_readable() can match a name by chance in
                    //  what is no move list. Not one of the four read, again:
                    //  not the move list. Then nothing here counts as the
                    //  battle going on, and after 3 minutes the program
                    //  stops with a report (picture and video) instead of
                    //  picking moves blindly for 20 minutes.
                    StoryBattleMemory names;
                    read_fight_menu(console, names);
                    bool any = false;
                    for (int i = 0; i < 4; i++){
                        any |= names.moves[i] >= 0;
                    }
                    unreadable_lists_in_row = any ? 0 : unreadable_lists_in_row + 1;
                    if (unreadable_lists_in_row >= 2){
                        console.log(
                            "Looked like the move list " + std::to_string(unreadable_lists_in_row) +
                            " times in a row, but no move name was read: not the move list.",
                            COLOR_ORANGE
                        );
                        list_open = false;
                    }
                    if (unreadable_lists_in_row >= 12){
                        //  A couple of minutes of it, nothing else seen:
                        //  stuck. The report's picture and video show what
                        //  this screen is.
                        OperationFailedExceptionWithScreenshot::fire(
                            ErrorReportMode::SEND_ERROR_REPORT,
                            "run_story_battle(): A screen like the move list without move names, " +
                            std::to_string(unreadable_lists_in_row) + " times in a row.",
                            console
                        );
                    }
                }
                if (list_open){
                    //  The overworld can look like the move list (Cerulean
                    //  Cave 1F after running away: "BOUNCE" and "SNATCH"
                    //  read from the floor, and moves picked there for 20
                    //  minutes). Without the foe's box at the top left, or
                    //  twice in a row with nothing else between: look
                    //  whether the player is free to move.
                    list_only_in_row++;
                    //  The foe's box: where the ball mark goes, or its HP
                    //  bar. (The mark's place alone is no box once the foe
                    //  has a status: PAR, BRN... cover it. Route 7: every
                    //  paralyzed Meowth and Growlithe was "no box".)
                    const bool foe_box = screen && (read_caught_mark(screen) >= 0 || read_foe_hp(screen) >= 0);
                    const bool check_overworld = !foe_box || list_only_in_row >= 2;
                    if (check_overworld && in_overworld(console, context)){
                        if (lost){
                            return StoryBattleResult::LOST;
                        }
                        if (!seen_battle){
                            return StoryBattleResult::NO_BATTLE;
                        }
                        console.log("Battle over: the move list was only the look of the place.");
                        return over();
                    }
                    if (check_overworld){
                        //  in_overworld() pressed B: that closed the move
                        //  list, the battle menu is back. The next turn of
                        //  the loop sees it and picks the move from there.
                        //  (Picking here pressed on the battle menu, opened
                        //  the list again, and round it went: 20 minutes of
                        //  "Moves: [-] [-] [-] [-]", three times a night.)
                        console.log("Not the overworld: B closed the move list, back to the battle menu.", COLOR_ORANGE);
                        seen_battle = true;
                        battle_confirmed = true;
                        last_activity = current_time();
                        unknown_in_row = 0;
                        pressed_blind = false;
                        break;
                    }
                    seen_battle = true;
                    battle_confirmed = true;
                    last_activity = current_time();
                    unknown_in_row = 0;
                    if (wild && !shiny_checked && early_list_backs < 3){
                        //  The battle menu of this wild battle was not
                        //  looked at yet (an A that came as the menu did):
                        //  back to it, where the foe is looked at first. A
                        //  few times at most: a battle menu that is never
                        //  recognized goes on as before, with a move.
                        early_list_backs++;
                        console.log(
                            "The move list is open before the battle menu was looked at: back to the battle menu.",
                            COLOR_ORANGE
                        );
                        pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                        context.wait_for_all_requests();
                        pressed_blind = false;
                        break;
                    }
                    if (shiny_catching || spare_shiny()){
                        //  Catching: back to the battle menu, where the
                        //  weakening or the next ball is picked. The best
                        //  move here made Moltres faint (FLAMETHROWER after
                        //  an A pressed on a screen not recognized).
                        console.log("The move list is open while catching (or at a shiny): back to the battle menu.", COLOR_ORANGE);
                        if (paralyzer_out && paralyzer_waves > 0 && paralyzer_missed < 2){
                            //  The A on THUNDER WAVE was missed, so it is not
                            //  SAFEGUARD: picked again at once.
                            paralyzer_missed++;
                            paralyzer_waves--;
                            paralyzer_again = balls_thrown;
                        }
                        pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                        context.wait_for_all_requests();
                        pressed_blind = false;
                        break;
                    }
                    if (own_list && !disabled_read && own_list_backs < 3){
                        //  An A of the program opened it, as the battle menu
                        //  came up: back to that menu, where healing, another
                        //  team member and running away are looked at first.
                        //  (A few times at most, as above.)
                        own_list_backs++;
                        console.log("The program's own A opened the move list: back to the battle menu.", COLOR_ORANGE);
                        pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                        context.wait_for_all_requests();
                        pressed_blind = false;
                        break;
                    }
                    console.log("The move list is open. Picking a move.", COLOR_ORANGE);
                    if ((disabled_read || (!pressed_blind && current_time() < memory.last_picked + 8s)) && memory.last_slot >= 0){
                        //  (Later than that, the turn did happen: the A that
                        //  ended its text opened the list. In the real game
                        //  that was 12 seconds or more after the pick.)
                        memory.fight.no_move();
                    }
                    if (pressed_blind && !disabled_read){
                        memory.list_back = 0;
                    }else if (memory.last_slot >= 0 && (++memory.list_back >= 2 || disabled_read)){
                        //  The move picked last did not happen, twice (once is
                        //  also a press the game missed), or the game said
                        //  why: the foe's DISABLE, or no PP left.
                        const int slot = memory.last_slot;
                        const int move = memory.moves[slot];
                        const std::string name = move >= 0
                            ? std::string(AutoStoryDex::moves()[(size_t)move].name)
                            : "Move " + std::to_string(slot + 1);
                        //  (Those picks took no PP.)
                        memory.pp_used[slot] = (uint8_t)std::max(0, (int)memory.pp_used[slot] - memory.list_back);
                        if (is_leech_seed(move)){
                            memory.seed_picks = std::max(0, memory.seed_picks - memory.list_back);
                        }
                        if (memory.refused.refuse(
                            slot, disabled_read, memory.pp_used[slot],
                            move >= 0 ? (int)AutoStoryDex::moves()[(size_t)move].pp : 0
                        )){
                            console.log(name + " seems to be out of PP.", COLOR_ORANGE);
                            memory.no_pp |= (uint8_t)(1 << slot);
                        }else{
                            console.log(
                                name + (disabled_read ? " is disabled" : " was refused (disabled, maybe)") +
                                ": another move for " + std::to_string(StoryRefusedMoves::TURNS) + " turns, then it again." +
                                (memory.last_texts.empty() ? std::string() : " The last text: \"" + memory.last_texts.back() + "\""),
                                COLOR_ORANGE
                            );
                        }
                        memory.last_slot = -1;
                        memory.list_back = 0;
                    }
                    disabled_read = false;
                    std::string slug;
                    const SpeciesInfo* opponent = read_opponent(console, slug, settings.legendary_species);
                    use_best_move(console, context, settings, memory, opponent);
                    pressed_blind = false;
                    break;
                }
            }

            if (battle_confirmed && !lost && !foe_beaten && PartyLook(screen).message()){
                //  "X's HP was restored by 200 points.", still up: the party
                //  menu's box is as white as that of someone talking, and is
                //  not the scene after the battle. (Only in the middle of a
                //  battle: with grass or water at the left edge, the words of
                //  a trainer before and after it look the same.)
                //  (Again and again: a place that only looks like it.)
                if (++party_texts % 4 == 0 && in_overworld(console, context)){
                    if (lost){
                        return StoryBattleResult::LOST;
                    }
                    if (!seen_battle){
                        return StoryBattleResult::NO_BATTLE;
                    }
                    console.log("Battle over: only the look of the party menu's text was left.");
                    return over();
                }
                console.log("A text in the party menu: closing it with B.");
                last_activity = current_time();
                pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                context.wait_for_all_requests();
                break;
            }

            BattleDialogDetector battle_text(COLOR_RED);
            if (!white_arrow && battle_text.detect(screen)){
                //  Two lines of a battle that is lost have no arrow either
                //  ("Player lost against ...!", "PLAYER whited out!").
                const bool while_catching = balls_thrown > 0 && shiny_catching && !shiny_caught;
                std::string text;
                if (while_catching || (battle_confirmed && !lost)){
                    text = read_text(screen, BATTLE_TEXT_BOX, true);
                    keep_text(text);
                    note_win(text);
                    note_loss(text);
                    note_no_hit(text);
                    note_pc(text);
                    disabled_read |= story_says_disabled(text);
                }
                //  Only a text box: before the battle is certain, maybe no
                //  battle at all (then A would talk to whoever stands
                //  there). Again and again: maybe the battle is over. Look.
                if (!battle_confirmed || ++text_only_in_row >= 3){
                    text_only_in_row = 0;
                    if (in_overworld(console, context)){
                        if (lost){
                            return StoryBattleResult::LOST;
                        }
                        if (!battle_confirmed){
                            console.log("No battle after all: the screen only looked like battle text.", COLOR_ORANGE);
                            return StoryBattleResult::NO_BATTLE;
                        }
                        console.log("Battle over.");
                        return over();
                    }
                }
                seen_battle = true;
                last_activity = current_time();
                if (wild && !shiny_checked && early_text_waits < 2){
                    //  Before the first battle menu of a wild battle no text
                    //  without the arrow needs an A ("Go! CHARIZARD!", the
                    //  foe's INTIMIDATE, the weather): the menu comes by
                    //  itself, and an A now would be one on FIGHT. Waited for
                    //  twice; after that A as before.
                    early_text_waits++;
                    console.log("Only a text box before the first battle menu: waiting for the menu, no A.");
                    break;
                }
                //  While catching: B. It goes through the text as A does, but
                //  when the battle menu comes with it, it does not open the
                //  bag (the cursor is on BAG after a ball). No evolution can
                //  be stopped by it here, and on the nickname question it is
                //  the "NO" wanted. Not on "Use next POKeMON?", should its
                //  YES/NO box not have been seen: "NO" runs from the battle.
                if (while_catching){
                    const bool use_next = story_says(text, "next");
                    console.log(
                        "While catching, a text box without the arrow (\"" + text + "\"): " + (use_next ? "A." : "B.")
                    );
                    pbf_press_button(context, use_next ? BUTTON_A : BUTTON_B, 160ms, 840ms);
                    context.wait_for_all_requests();
                    break;
                }
                //  B in the middle of a turn as well, with both HP boxes on the
                //  screen: these texts go on by themselves ("It's super
                //  effective!"), and the menu often comes up just then. An A was
                //  one on FIGHT, some 200 times in 16 hours of story: the move
                //  list was not seen for six seconds, and a move was picked
                //  without a look at the HP (FireRed in the built-in mGBA, 29
                //  December 2026). B does nothing in the battle menu. The
                //  question above, a move to learn and an evolution all come when
                //  one of the two has fainted, and its box is gone. (The bars
                //  alone were not enough: an evolution was stopped with B, an
                //  ABRA stayed one up to level 19, 1 January 2027.)
                const bool both_boxes = battle_confirmed && !lost &&
                    both_hp_boxes(screen) && !story_says(text, "next");
                pbf_press_button(context, both_boxes ? BUTTON_B : BUTTON_A, 160ms, 840ms);
                context.wait_for_all_requests();
                list_may_open = !both_boxes;
                break;
            }
            //  Overworld text (the trainer's words before or after the battle).
            //  B advances it, and unlike A it never starts a new conversation
            //  with whoever the player faces once the text is over.
            WhiteDialogDetector white_dialog(COLOR_RED);
            if (white_arrow || white_dialog.detect(screen)){
                //  A scene follows the battle that was won. After one that
                //  was lost there is none: the player whited out to the
                //  last Pokemon Center, and this text is the nurse's ("First,
                //  you should restore your POKeMON to full health."). Through
                //  it like through any text, until the player is free to
                //  move, as after every other battle that is lost. (The
                //  Champion, 14 November: the loss was reported at her first
                //  line. Saving there, for the loss to stand, never got the
                //  start menu, the worn save was loaded again, and the
                //  Champion was lost to fifteen times in a row.)
                if (settings.scene_after && battle_confirmed && !lost && !foe_beaten){
                    //  Neither the win nor the loss was read: whose words
                    //  these are tells.
                    note_loss(read_people_text(console, PEOPLE_TEXT_BOX));
                }
                if (settings.scene_after && battle_confirmed && !lost){
                    console.log("Battle over: the scene after it has begun.");
                    return over();
                }
                //  Again and again: some places look like a text box all the
                //  time (Pokemon Tower 7F after a HAUNTER was caught: B for
                //  14 minutes). Look whether the player is free to move. (A page
                //  with its arrow is text for sure: not looked at so soon there,
                //  it takes seven seconds.)
                white_last = true;
                white_in_row = white_before ? white_in_row + 1 : 1;
                if (white_in_row % (white_arrow ? 12 : 4) == 0 && in_overworld(console, context)){
                    if (lost){
                        return StoryBattleResult::LOST;
                    }
                    if (!seen_battle){
                        return StoryBattleResult::NO_BATTLE;
                    }
                    console.log("Battle over: only the look of a text box was left.");
                    return over();
                }
                //  The text goes on: that is something happening.
                last_activity = current_time();
                pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                context.wait_for_all_requests();
                break;
            }
            if (in_overworld(console, context)){
                if (lost){
                    return StoryBattleResult::LOST;
                }
                if (!seen_battle){
                    return StoryBattleResult::NO_BATTLE;
                }
                console.log("Battle over.");
                return over();
            }
            //  Something else. Mostly A, now and then B (which backs out of
            //  menus and also advances text).
            unknown_in_row++;
            if (lost){
                //  The way to the last Pokemon Center: a dark screen with the
                //  game's text, then the nurse's. Nothing is wrong there.
                console.log("After the loss: " + std::string(unknown_in_row % 3 == 0 ? "B" : "A") + " until the player is free to move.");
                pbf_press_button(context, unknown_in_row % 3 == 0 ? BUTTON_B : BUTTON_A, 160ms, 840ms);
            }else if (unknown_in_row % 3 == 0){
                console.log("Nothing recognized. Pressing B.", COLOR_ORANGE);
                pbf_press_button(context, BUTTON_B, 160ms, 840ms);
            }else{
                console.log("Nothing recognized. Pressing A.", COLOR_ORANGE);
                pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                list_may_open = true;
            }
            context.wait_for_all_requests();
            pressed_blind = true;
        }
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "run_story_battle(): The battle took longer than 20 minutes.",
        console
    );
}



}
}
}
