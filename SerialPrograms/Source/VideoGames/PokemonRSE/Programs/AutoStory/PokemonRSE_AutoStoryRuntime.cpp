/*  Pokemon RSE AutoStory Runtime
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_BattleDialogs.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_DialogDetector.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_AutoStoryRuntime.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{



void Story::log(const std::string& text, Color color) const{
    console.log(text, color);
}
void Story::fail(const std::string& text) const{
    OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::NO_ERROR_REPORT, text, console);
}
VideoSnapshot Story::snapshot() const{
    context.wait_for_all_requests();
    return console.video().snapshot();
}
void Story::wait(Milliseconds ms) const{
    pbf_wait(context, ms);
    context.wait_for_all_requests();
}
void Story::press(Button button, Milliseconds hold, Milliseconds release){
    just_seen = false;
    pbf_press_button(context, button, hold, release);
    context.wait_for_all_requests();
}
void Story::dpad(DpadPosition d, Milliseconds hold, Milliseconds release){
    just_seen = false;
    pbf_press_dpad(context, d, hold, release);
    context.wait_for_all_requests();
}
void Story::set_level(int new_level){
    if (new_level == level || new_level < 1 || new_level > 100){
        return;
    }
    if (new_level > level){
        log("The starter is now level " + std::to_string(new_level) + ".", COLOR_BLUE);
    }else{
        log("The starter is level " + std::to_string(new_level) + ", not " + std::to_string(level) + ".", COLOR_ORANGE);
    }
    level = new_level;
}
void Story::place_unknown(){
    at = StoryTile();
    just_seen = false;
    seen_clearly = false;
    facing = DPAD_NONE;
}
std::string Story::tile_name(const StoryTile& tile) const{
    if (!tile.known()){
        return "(not known)";
    }
    const std::string map = (size_t)tile.map < script.map_name_count ? script.map_names[tile.map] : "?";
    return map + " (" + std::to_string(tile.x) + ", " + std::to_string(tile.y) + ")";
}



const char* lead_family(AutoStory::Starter starter){
    switch (starter){
    case AutoStory::Starter::TREECKO:   return "TREECKO";
    case AutoStory::Starter::TORCHIC:   return "TORCHIC";
    case AutoStory::Starter::MUDKIP:    return "MUDKIP";
    }
    return "TREECKO";
}

Milliseconds frames_to_ms(double frames){
    return Milliseconds((int64_t)(frames * 16.7427 + 0.5));
}

const char* dpad_name(DpadPosition d){
    switch (d){
    case DPAD_UP:       return "up";
    case DPAD_DOWN:     return "down";
    case DPAD_LEFT:     return "left";
    case DPAD_RIGHT:    return "right";
    default:            return "none";
    }
}
DpadPosition opposite(DpadPosition d){
    switch (d){
    case DPAD_UP:       return DPAD_DOWN;
    case DPAD_DOWN:     return DPAD_UP;
    case DPAD_LEFT:     return DPAD_RIGHT;
    case DPAD_RIGHT:    return DPAD_LEFT;
    default:            return DPAD_NONE;
    }
}
int dpad_x(DpadPosition d){
    return d == DPAD_RIGHT ? 1 : (d == DPAD_LEFT ? -1 : 0);
}
int dpad_y(DpadPosition d){
    return d == DPAD_DOWN ? 1 : (d == DPAD_UP ? -1 : 0);
}

bool has(const std::string& text, const char* word){
    return text.find(word) != std::string::npos;
}
std::string lower_case(const std::string& text){
    std::string ret;
    for (char c : text){
        ret += (char)std::tolower((unsigned char)c);
    }
    return ret;
}
std::string only_letters(const std::string& text){
    std::string ret;
    for (char c : text){
        if (c >= 'a' && c <= 'z'){
            ret += c;
        }else if (c >= 'A' && c <= 'Z'){
            ret += (char)(c - 'A' + 'a');
        }
    }
    return ret;
}
bool reads_as(const std::string& text, const std::string& name){
    const std::string have = only_letters(text);
    const std::string want = only_letters(name);
    if (want.empty() || have.size() + 1 < want.size()){
        return false;
    }
    const size_t allowed = want.size() / 5;
    //  The best place of "want" in "have" (edit distance, any start and end).
    std::vector<size_t> row(have.size() + 1, 0);
    for (size_t i = 1; i <= want.size(); i++){
        std::vector<size_t> next(have.size() + 1, i);
        for (size_t j = 1; j <= have.size(); j++){
            next[j] = std::min({
                row[j - 1] + (want[i - 1] == have[j - 1] ? 0 : 1),
                row[j] + 1,
                next[j - 1] + 1,
            });
        }
        row = std::move(next);
    }
    return *std::min_element(row.begin(), row.end()) <= allowed;
}


ImageFloatBox gba_box(double x, double y, double width, double height){
    return ImageFloatBox(x / 240.0, y / 160.0, width / 240.0, height / 160.0);
}
ImageViewRGB32 game_part(const ImageViewRGB32& frame, const ImageFloatBox& box){
    const ImageFloatBox outer = GameSettings::instance().GAME_BOX.inner_to_outer(box);
    return extract_box_reference(frame, outer);
}
AutoStoryScroll::Screen sample_game(const ImageViewRGB32& frame){
    AutoStoryScroll::Screen screen;
    ImageViewRGB32 game = extract_box_reference(frame, GameSettings::instance().GAME_BOX);
    AutoStoryScroll::sample_screen(screen, game.data(), game.bytes_per_row(), game.width(), game.height());
    return screen;
}
bool faded(const AutoStoryScroll::Screen& screen){
    return AutoStoryScroll::screen_spread(screen) < 1.5;
}

std::string read_text_box(const ImageViewRGB32& frame, bool bright){
    ImageViewRGB32 image = game_part(frame, ImageFloatBox(0.06, 0.755, 0.86, 0.20));
    ImageRGB32 bw = bright
        ? to_blackwhite_rgb32_range(image, true, combine_rgb(180, 180, 180), combine_rgb(255, 255, 255))
        : to_blackwhite_rgb32_range(image, true, combine_rgb(0, 0, 0), combine_rgb(128, 128, 128));
    std::string text = OCR::ocr_read(Language::English, bw, OCR::PageSegMode::SINGLE_BLOCK);
    for (char& c : text){
        c = c == '\n' ? ' ' : c;
    }
    return lower_case(text);
}

std::string read_dark_text(const ImageViewRGB32& frame, const ImageFloatBox& box, bool one_line){
    ImageRGB32 bw = to_blackwhite_rgb32_range(
        game_part(frame, box), true, combine_rgb(0, 0, 0), combine_rgb(128, 128, 128)
    );
    std::string text = OCR::ocr_read(
        Language::English, bw, one_line ? OCR::PageSegMode::SINGLE_LINE : OCR::PageSegMode::SINGLE_BLOCK
    );
    for (char& c : text){
        c = c == '\n' ? ' ' : c;
    }
    return lower_case(text);
}
namespace{
//  How many pixels of a box have all three colors in this range.
double part_in_range(const ImageViewRGB32& frame, const ImageFloatBox& box, uint32_t low, uint32_t high){
    ImageViewRGB32 image = game_part(frame, box);
    size_t count = 0;
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            const uint32_t p = image.pixel(x, y);
            const uint32_t r = (p >> 16) & 0xff;
            const uint32_t g = (p >> 8) & 0xff;
            const uint32_t b = p & 0xff;
            count += std::min({r, g, b}) >= low && std::max({r, g, b}) <= high ? 1 : 0;
        }
    }
    return (double)count / (double)std::max<size_t>(1, image.width() * image.height());
}
}
double dark_part(const ImageViewRGB32& frame, const ImageFloatBox& box){
    return part_in_range(frame, box, 0, 109);
}

//  The detectors of the battle and of the text boxes compare the share of
//  each color only, widely: a picture that is all black or white (a fade)
//  passes for them. So here also the colors themselves.
namespace{
//  The text box of a battle, (106, 164, 164).
bool battle_teal(const ImageViewRGB32& frame, const ImageFloatBox& box){
    const ImageStats stats = image_stats(game_part(frame, box));
    const FloatPixel& c = stats.average;
    return stats.stddev.sum() <= 25 && c.sum() >= 250 &&
        c.g - c.r >= 25 && c.b - c.r >= 25 && std::abs(c.g - c.b) <= 45;
}
//  The green lines around the text box of the field, (0, 255, 156), and of a
//  call, (107, 235, 180).
bool frame_green(const ImageViewRGB32& frame, const ImageFloatBox& box){
    const FloatPixel c = image_stats(game_part(frame, box)).average;
    return c.g >= 120 && c.g - c.r >= 45 && c.g - c.b >= 15;
}
//  The blue ones of Ruby and Sapphire, (123, 189, 230) and (156, 205, 255).
bool frame_blue(const ImageViewRGB32& frame, const ImageFloatBox& box){
    const FloatPixel c = image_stats(game_part(frame, box)).average;
    return c.b >= 160 && c.b - c.r >= 55 && c.b - c.g >= 15 && c.g - c.r >= 20;
}
}
bool battle_shown(const ImageViewRGB32& frame, StoryGame game){
    if (game == StoryGame::RUBY_SAPPHIRE){
        using StoryBattleScreen::Screen;
        const Screen screen = StoryBattleScreen::read_picture(frame, game).screen;
        return screen == Screen::TEXT || screen == Screen::ACTION_MENU || screen == Screen::YES_NO || screen == Screen::STATS;
    }
    //  Its text box: the top edge and the right edge.
    if (battle_teal(frame, {0.049224, 0.738530, 0.901359, 0.008023}) &&
        battle_teal(frame, {0.943471, 0.746553, 0.007111, 0.212602})
    ){
        return true;
    }
    //  "What will ... do?" beside the menu.
    BattleMenuDetector menu(COLOR_RED);
    return battle_teal(frame, {0.046557, 0.741204, 0.422679, 0.008023}) && menu.detect(frame);
}
bool words_shown(const ImageViewRGB32& frame, StoryGame game){
    DialogDetector box(COLOR_RED);
    if (game == StoryGame::RUBY_SAPPHIRE){
        return frame_blue(frame, gba_box(31, 115.4, 168, 1.2)) && box.detect(frame);
    }
    if (frame_green(frame, gba_box(31, 115.4, 168, 1.2)) && box.detect(frame)){
        return true;
    }
    PokenavDialogDetector call(COLOR_RED);
    return frame_green(frame, {0.04, 0.717, 0.926425, 0.002033}) && call.detect(frame);
}
bool question_shown(const ImageViewRGB32& frame, StoryGame game){
    SelectionDialogDetector yes_no(COLOR_RED);
    return words_shown(frame, game) && yes_no.detect(frame);
}
bool start_menu_shown(const ImageViewRGB32& frame, StoryGame game){
    //  start_menu.c: a window of 7 tiles wide from tile (22, 1), a line of 16
    //  pixels each, five at least. White above, right of and under the first
    //  line, whose letters are dark: 0.06 of it for BAG in a soft picture, the
    //  shortest line, which is the first one before the first Pokemon.
    const double dark = dark_part(frame, gba_box(184, 18, 42, 12));
    const double LEAST = 0.04;
    if (game == StoryGame::RUBY_SAPPHIRE){
        //  From tile (22, 0) to (29, ...) with the player's frame in the outer
        //  tiles. The red outline of the cursor goes through the right part.
        return dark >= LEAST && dark <= 0.6 &&
            part_in_range(frame, gba_box(185, 9, 46, 5), 215, 255) >= 0.95 &&
            part_in_range(frame, gba_box(228, 9, 3, 74), 215, 255) >= 0.85;
    }
    return dark >= LEAST && dark <= 0.6 &&
        part_in_range(frame, gba_box(177, 9, 53, 5), 215, 255) >= 0.95 &&
        part_in_range(frame, gba_box(228, 9, 3, 74), 215, 255) >= 0.95;
}
bool words_wait(Story& story){
    using StoryBattleScreen::Letters;
    //  Longer than the longest text takes to print: a picture that never
    //  stands still (noise) is read on all the same.
    const WallClock deadline = current_time() + 5000ms;
    std::vector<uint8_t> before;
    while (true){
        VideoSnapshot frame = story.snapshot();
        if (frame){
            const ImageViewRGB32 image = *frame.frame;
            if (!words_shown(image, story.game) || question_shown(image, story.game)){
                return false;
            }
            std::vector<uint8_t> letters = StoryBattleScreen::letters_look(image, Letters::WHITE_BOX_TEXT, story.game);
            size_t changed = letters.size();
            if (letters.size() == before.size()){
                changed = 0;
                for (size_t c = 0; c < letters.size(); c++){
                    changed += letters[c] != before[c] ? 1 : 0;
                }
            }
            //  (A letter has 8 dark pixels or more.)
            if ((changed < 8 && !before.empty()) || current_time() >= deadline){
                return true;
            }
            before = std::move(letters);
        }else if (current_time() >= deadline){
            return false;
        }
        story.wait(150ms);
    }
}
bool player_is_free(Story& story){
    if (VideoSnapshot frame = story.snapshot()){
        if (start_menu_shown(*frame.frame, story.game)){
            return false;
        }
    }
    story.press(BUTTON_PLUS, 100ms, 150ms);
    const WallClock deadline = current_time() + 700ms;
    while (true){
        VideoSnapshot frame = story.snapshot();
        if (frame && start_menu_shown(*frame.frame, story.game)){
            break;
        }
        if (current_time() >= deadline){
            return false;
        }
        story.wait(50ms);
    }
    for (int attempt = 0; attempt < 5; attempt++){
        story.press(BUTTON_B, 100ms, 250ms);
        VideoSnapshot frame = story.snapshot();
        if (frame && !start_menu_shown(*frame.frame, story.game)){
            break;
        }
    }
    return true;
}
void answer_question(Story& story, bool yes){
    //  The window takes no buttons in its first five frames (menu.c,
    //  Task_HandleYesNoInput), and one that comes then is lost.
    story.wait(150ms);
    for (int attempt = 0; attempt < 5; attempt++){
        if (yes){
            //  The first save of a new game over another one begins on NO
            //  (start_menu.c, SaveConfirmOverwriteDefaultNoCallback).
            story.dpad(DPAD_UP, 80ms, 100ms);
        }
        story.press(yes ? BUTTON_A : BUTTON_B, 100ms, 150ms);
        const WallClock deadline = current_time() + 800ms;
        while (current_time() < deadline){
            VideoSnapshot frame = story.snapshot();
            if (frame && !question_shown(*frame.frame, story.game)){
                return;
            }
            story.wait(50ms);
        }
        story.log("The question is still there, answering again.", COLOR_ORANGE);
    }
}


bool StillPicture::add(AutoStoryScroll::Screen screen, WallClock time){
    //  Only the map scrolling, a fade or a window that opens changes more.
    constexpr double STILL = 2.5;
    if (m_first || !AutoStoryScroll::stands_still(m_screen, screen, STILL)){
        m_since = time;
    }
    m_first = false;
    m_screen = std::move(screen);
    return time - m_since >= 100ms;
}
bool still_picture(Story& story, AutoStoryScroll::Screen& screen, Milliseconds longest){
    story.context.wait_for_all_requests();
    const WallClock deadline = current_time() + longest;
    WallClock last = WallClock::min();
    StillPicture picture;
    while (true){
        VideoSnapshot frame = story.console.video().snapshot();
        bool still = false;
        if (frame && frame.timestamp != last){
            last = frame.timestamp;
            still = picture.add(sample_game(*frame.frame), frame.timestamp);
        }
        if (still || current_time() >= deadline){
            screen = picture.screen();
            return still;
        }
        story.context.wait_for(30ms);
    }
}


}
}
}
