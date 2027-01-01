/*  PokemonSwSh Battles: what is on the screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <initializer_list>
#include <utility>
#include <vector>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "CommonTools/OCR/OCR_TextMatcher.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_SelectionArrowFinder.h"
#include "VideoGames/PokemonSwSh/MaxLair/Inference/PokemonSwSh_MaxLair_Detect_HPPP.h"
#include "VideoGames/PokemonSwSh/Programs/AutoStory/PokemonSwSh_AutoStoryImage.h"
#include "VideoGames/PokemonSwSh/Programs/AutoStory/PokemonSwSh_AutoStoryScreens.h"
#include "PokemonSwSh_BattleScreens.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace StoryImage;


namespace{


//
//  The battle menu
//

//  The color of an icon of the battle menu, without its black, white and gray.
std::optional<FloatPixel> icon_color(const ImageViewRGB32& frame, size_t place){
    const ImageViewRGB32 icon = part(frame, {1772, 622 + 116 * (int)place, 96, 86});
    FloatPixel sum;
    size_t count = 0;
    for (size_t y = 0; y < icon.height(); y++){
        for (size_t x = 0; x < icon.width(); x++){
            const Color pixel(icon.pixel(x, y));
            const int high = std::max({(int)pixel.red(), (int)pixel.green(), (int)pixel.blue()});
            const int low = std::min({(int)pixel.red(), (int)pixel.green(), (int)pixel.blue()});
            if (high - low > 70){
                sum += FloatPixel(pixel);
                count++;
            }
        }
    }
    if (count * 12 < icon.width() * icon.height()){
        return std::nullopt;
    }
    return sum / (double)count;
}

bool icons_of_menu(const ImageViewRGB32& frame, size_t first){
    const std::optional<FloatPixel> fight = icon_color(frame, first);
    if (!fight || fight->r < fight->g + 60 || fight->r < fight->b + 60){
        return false;
    }
    const std::optional<FloatPixel> pokemon = icon_color(frame, first + 1);
    if (!pokemon || pokemon->g < pokemon->r + 45 || pokemon->g < pokemon->b + 45){
        return false;
    }
    const std::optional<FloatPixel> run = icon_color(frame, 3);
    return run && run->r > run->g + 40 && run->b > run->g + 40;
}

//  The highlighted row is black and the others are white. A battle without items
//  has no Bag: the menu starts one place lower then.
bool read_menu(const ImageViewRGB32& frame, BattleView& view){
    constexpr size_t PLACES = 4;
    for (size_t first = 0; first < 2; first++){
        std::optional<size_t> selected;
        bool ok = true;
        for (size_t c = first; ok && c < PLACES; c++){
            const ImageStats pill = stats(frame, {1620, 620 + 115 * (int)c, 120, 10});
            if (pill.stddev.sum() > 20){
                ok = false;
            }else if (all_at_most(pill.average, 35)){
                ok = !selected;
                selected = c;
            }else{
                ok = all_at_least(pill.average, 205);
            }
        }
        if (ok && selected && icons_of_menu(frame, first)){
            view.scene = BattleScene::MENU;
            view.row = *selected - first;
            view.rows = PLACES - first;
            return true;
        }
    }
    return false;
}


//
//  HP bars
//

//  The filled part of a bar, or a negative number when it is no bar: green,
//  yellow or red on the left, dark gray on the right.
double read_bar(const ImageViewRGB32& frame, const Box& box){
    const ImageViewRGB32 bar = part(frame, box);
    if (bar.width() == 0 || bar.height() == 0){
        return -1;
    }
    size_t filled = 0;
    size_t gray = 0;
    for (size_t y = 0; y < bar.height(); y++){
        for (size_t x = 0; x < bar.width(); x++){
            const Color pixel(bar.pixel(x, y));
            const int high = std::max({(int)pixel.red(), (int)pixel.green(), (int)pixel.blue()});
            const int low = std::min({(int)pixel.red(), (int)pixel.green(), (int)pixel.blue()});
            if (high >= 110 && high - low >= 90 && pixel.blue() < 110){
                filled++;
            }else if (high <= 150 && high - low <= 40){
                gray++;
            }
        }
    }
    const double area = (double)(bar.width() * bar.height());
    if ((double)(filled + gray) < 0.9 * area){
        return -1;
    }
    const double ret = (double)filled / area;
    return ret < 0.005 ? 0 : ret;
}

bool white_strip(const ImageViewRGB32& frame, const Box& box){
    const ImageStats strip = stats(frame, box);
    return all_at_least(strip.average, 200) && strip.stddev.sum() <= 40;
}

//  On the other side of the bar, where some capture cards mix in its color.
bool light_strip(const ImageViewRGB32& frame, const Box& box){
    return all_at_least(stats(frame, box).average, 180);
}

void read_hp_bars(const ImageViewRGB32& frame, BattleView& view){
    if (white_strip(frame, {30, 975, 300, 3}) && light_strip(frame, {30, 996, 300, 2})){
        view.own_hp = read_bar(frame, {30, 985, 385, 8});
    }
    if (white_strip(frame, {1476, 113, 380, 6}) && light_strip(frame, {1476, 89, 380, 2})){
        view.opponent_hp = read_bar(frame, {1476, 98, 385, 8});
    }
}


//
//  Lists
//

struct Arrow{
    double x;
    double y;
};

std::optional<Arrow> find_arrow(VideoOverlay& overlay, const ImageViewRGB32& frame, const ImageFloatBox& box){
    SelectionArrowDetector detector(overlay, box);
    if (!detector.detect(frame)){
        return std::nullopt;
    }
    const ImageFloatBox& arrow = detector.last_detection().front();
    return Arrow{arrow.x + arrow.width / 2, arrow.y + arrow.height / 2};
}

const ImageFloatBox PARTY_ARROW(0.020, 0.140, 0.065, 0.850);
//  Between the picture of the player and the right border: the answers of a
//  question, and the list that opens on a Pokemon.
const ImageFloatBox ANSWER_ARROW(0.300, 0.080, 0.560, 0.750);

constexpr int PARTY_ROW_HEIGHT = 144;

bool read_party(VideoOverlay& overlay, const ImageViewRGB32& frame, BattleView& view){
    const std::optional<Arrow> arrow = find_arrow(overlay, frame, PARTY_ARROW);
    if (!arrow){
        return false;
    }
    const double row = (arrow->y * FRAME_HEIGHT - 233) / PARTY_ROW_HEIGHT;
    if (row < -0.4 || row > BATTLE_PARTY - 0.6){
        return false;
    }
    view.scene = BattleScene::PARTY;
    view.row = (size_t)(row + 0.5);
    for (size_t c = 0; c < BATTLE_PARTY; c++){
        //  White or black below the bar. Where there is no Pokemon the red
        //  background shows, which looks like a full bar at low HP.
        const ImageStats row_color = stats(frame, {222, 245 + PARTY_ROW_HEIGHT * (int)c, 318, 3});
        const FloatPixel& color = row_color.average;
        if (row_color.stddev.sum() > 40 || std::max({color.r, color.g, color.b}) - std::min({color.r, color.g, color.b}) > 40){
            continue;
        }
        view.party_hp[c] = read_bar(frame, {222, 234 + PARTY_ROW_HEIGHT * (int)c, 318, 5});
    }
    return true;
}


//
//  Text
//

//  The text in black on white. The game has black text on white, and white text
//  on black.
std::string read_words(const ImageViewRGB32& image, OCR::PageSegMode mode, bool white_text){
    size_t text_pixels = 0;
    const ImageRGB32 processed = to_blackwhite_rgb32_range(
        text_pixels, image,
        true,
        white_text ? 0xff909090 : 0xff000000,
        white_text ? 0xffffffff : 0xff606060
    );
    //  Nothing written, or another background.
    const double part_of_text = (double)text_pixels / (double)(image.width() * image.height());
    if (part_of_text < 0.01 || part_of_text > 0.60){
        return "";
    }
    return OCR::ocr_read(Language::English, processed, mode);
}

//  One letter in six can be read wrong.
bool is_in(const std::u32string& words, const std::u32string& read){
    return read.size() + 1 >= words.size() &&
        OCR::levenshtein_distance_substring(words, read) <= words.size() / 6;
}


}   //  namespace


BattleView read_battle_view(VideoOverlay& overlay, const ImageViewRGB32& frame){
    BattleView ret;
    const StoryScreen screen = read_story_screen(frame);
    if (screen.fade != StoryFade::NONE){
        ret.scene = BattleScene::FADE;
        return ret;
    }
    read_hp_bars(frame, ret);
    if (read_menu(frame, ret)){
        return ret;
    }
    if (screen.dialog != StoryDialog::NONE){
        ret.talk = screen.dialog == StoryDialog::WHITE;
        ret.scene = find_arrow(overlay, frame, ANSWER_ARROW)
            ? BattleScene::QUESTION
            : BattleScene::TEXT;
        return ret;
    }
    if (screen.y_comm){
        ret.scene = BattleScene::LOBBY;
        return ret;
    }
    BattleMoveArrowFinder moves(overlay);
    const int8_t move = moves.detect(frame);
    if (move >= 0 && move < (int8_t)BATTLE_MOVES){
        ret.scene = BattleScene::MOVES;
        ret.row = (size_t)move;
        ret.rows = BATTLE_MOVES;
        return ret;
    }
    if (read_party(overlay, frame, ret)){
        return ret;
    }
    if (find_arrow(overlay, frame, ANSWER_ARROW)){
        ret.scene = BattleScene::CHOICE;
    }
    return ret;
}


bool shows_double_battle(const ImageViewRGB32& frame){
    //  Shorter than a bar, so that one of them fits in it wherever the bar starts.
    constexpr int WIDTH = 240;
    constexpr int STEP = 60;
    for (int x = 700; x + WIDTH <= 1440; x += STEP){
        if (white_strip(frame, {x, 113, WIDTH, 6}) && light_strip(frame, {x, 89, WIDTH, 2}) &&
            read_bar(frame, {x, 98, WIDTH, 8}) >= 0
        ){
            return true;
        }
    }
    for (int x = 480; x + WIDTH <= 1240; x += STEP){
        if (white_strip(frame, {x, 975, WIDTH, 3}) && light_strip(frame, {x, 996, WIDTH, 2}) &&
            read_bar(frame, {x, 985, WIDTH, 8}) >= 0
        ){
            return true;
        }
    }
    return false;
}


BattleMoves read_battle_moves(Logger& logger, const ImageViewRGB32& frame, bool words){
    BattleMoves ret;
    for (size_t c = 0; c < BATTLE_MOVES; c++){
        ret[c].pp = MaxLairInternal::read_pp_text(
            logger,
            extract_box_reference(frame, ImageFloatBox(0.902, 0.613 + 0.097 * (double)c, 0.070, 0.063))
        );
        if (!words){
            continue;
        }
        const ImageViewRGB32 row = part(frame, {1350, 654 + 104 * (int)c, 375, 90});
        std::string log = "Move " + std::to_string(c + 1) + ":";
        for (bool white_text : {false, true}){
            const std::string text = read_words(row, OCR::PageSegMode::SINGLE_BLOCK, white_text);
            for (char ch : text){
                log += ch == '\r' || ch == '\n' ? ' ' : ch;
            }
            ret[c].effect = parse_move_effect(text);
            if (ret[c].effect != MoveEffect::UNKNOWN){
                break;
            }
        }
        logger.log(log, ret[c].effect == MoveEffect::UNKNOWN ? COLOR_ORANGE : COLOR_BLUE);
    }
    return ret;
}

std::string read_battle_text(const ImageViewRGB32& frame){
    const StoryDialog dialog = read_story_screen(frame).dialog;
    if (dialog == StoryDialog::NONE){
        return "";
    }
    return read_words(
        part(frame, {405, 885, 1020, 145}),
        OCR::PageSegMode::SINGLE_BLOCK,
        dialog == StoryDialog::BLACK
    );
}


MoveEffect parse_move_effect(const std::string& text){
    const std::u32string read = OCR::normalize_utf32(text);
    //  The longer ones first: "effective" is in them.
    static const std::vector<std::pair<std::u32string, MoveEffect>> WORDS{
        {OCR::normalize_utf32("Not very effective"), MoveEffect::NOT_VERY},
        {OCR::normalize_utf32("Super effective"), MoveEffect::SUPER},
        {OCR::normalize_utf32("Effective"), MoveEffect::EFFECTIVE},
        {OCR::normalize_utf32("No effect"), MoveEffect::NO_EFFECT},
    };
    for (const auto& item : WORDS){
        if (is_in(item.first, read)){
            return item.second;
        }
    }
    return MoveEffect::UNKNOWN;
}

bool says_battle_lost(const std::string& text){
    const std::u32string read = OCR::normalize_utf32(text);
    //  https://bulbapedia.bulbagarden.net/wiki/Black_out
    static const std::vector<std::u32string> WORDS{
        OCR::normalize_utf32("to the winner"),
        OCR::normalize_utf32("You have no more"),
        OCR::normalize_utf32("overwhelmed by your defeat"),
    };
    return std::any_of(WORDS.begin(), WORDS.end(), [&](const std::u32string& words){ return is_in(words, read); });
}

bool says_experience(const std::string& text){
    static const std::u32string WORDS = OCR::normalize_utf32("Exp. Points");
    //  While the text still comes in, only its first part shows: "Tauros gained 2,103".
    static const std::u32string FIRST = OCR::normalize_utf32("gained");
    const std::u32string read = OCR::normalize_utf32(text);
    return is_in(WORDS, read) || (is_in(FIRST, read) && parse_battle_money(text));
}

std::optional<uint32_t> parse_battle_money(const std::string& text){
    constexpr uint32_t MOST = 9999999;
    std::optional<uint32_t> ret;
    std::string digits;
    //  Digits since the last mark between the thousands. Negative: no mark yet.
    int group = -1;
    auto finish = [&]{
        //  "9,60" is a number that was not read whole.
        if (digits.size() >= 3 && digits.size() <= 7 && digits[0] != '0' && (group < 0 || group == 3)){
            const uint32_t value = (uint32_t)std::stoul(digits);
            if (value <= MOST && value > ret.value_or(0)){
                ret = value;
            }
        }
        digits.clear();
        group = -1;
    };
    for (size_t c = 0; c < text.size(); c++){
        const char ch = text[c];
        if ('0' <= ch && ch <= '9'){
            digits += ch;
            if (group >= 0){
                group++;
            }
            continue;
        }
        const bool mark = ch == ',' || ch == '.' || ch == ' ';
        const bool digit_next = c + 1 < text.size() && '0' <= text[c + 1] && text[c + 1] <= '9';
        if (mark && digit_next && !digits.empty() && (group < 0 ? digits.size() <= 3 : group == 3)){
            group = 0;
            continue;
        }
        finish();
    }
    finish();
    return ret;
}

bool has_price_in_bp(const std::string& text){
    for (const char* unit : {"BP", "GP", "PCo", "PB", "PL"}){
        for (size_t found = text.find(unit); found != std::string::npos; found = text.find(unit, found + 1)){
            size_t end = found;
            while (end > 0 && text[end - 1] == ' '){
                end--;
            }
            if (end > 0 && '0' <= text[end - 1] && text[end - 1] <= '9'){
                return true;
            }
        }
    }
    return false;
}



}
}
}
