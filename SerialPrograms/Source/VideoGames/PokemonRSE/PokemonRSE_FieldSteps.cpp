/*  Field Steps
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_PartyMenuDetector.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryRuntime.h"
#include "PokemonRSE_FieldSteps.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


bool start_menu_seen(const ImageViewRGB32& frame, StartMenuState state){
    if (!StartMenuDetector(COLOR_RED, state).detect(frame)){
        return false;
    }
    //  The first line: 16 pixels high from y = 16 (Ruby and Sapphire) or 17.
    const double dark = dark_part(frame, gba_box(184, 17, 42, 13));
    return dark >= 0.05 && dark <= 0.7;
}


namespace{

bool wait_for_menu(ConsoleHandle& console, ProControllerContext& context, StartMenuState state, bool open, Milliseconds longest){
    const WallClock deadline = current_time() + longest;
    while (true){
        context.wait_for_all_requests();
        const VideoSnapshot frame = console.video().snapshot();
        if (frame && start_menu_seen(*frame.frame, state) == open){
            return true;
        }
        if (current_time() >= deadline){
            return false;
        }
        context.wait_for(50ms);
    }
}

bool close_menu(ConsoleHandle& console, ProControllerContext& context, StartMenuState state){
    for (int tries = 0; tries < 5; tries++){
        pbf_press_button(context, BUTTON_B, 100ms, 200ms);
        if (wait_for_menu(console, context, state, false, 300ms)){
            return true;
        }
    }
    return false;
}

}


bool start_menu_opens(ConsoleHandle& console, ProControllerContext& context, StartMenuState state){
    context.wait_for_all_requests();
    const VideoSnapshot before = console.video().snapshot();
    if (before && start_menu_seen(*before.frame, state)){
        //  Open already.
        return close_menu(console, context, state);
    }
    pbf_press_button(context, BUTTON_PLUS, 100ms, 150ms);
    return wait_for_menu(console, context, state, true, 700ms) && close_menu(console, context, state);
}

bool wait_until_free(ConsoleHandle& console, ProControllerContext& context, StartMenuState state, Milliseconds longest){
    const WallClock deadline = current_time() + longest;
    while (true){
        if (start_menu_opens(console, context, state)){
            return true;
        }
        if (current_time() >= deadline){
            return false;
        }
        pbf_wait(context, 400ms);
        context.wait_for_all_requests();
    }
}


bool open_start_menu(ConsoleHandle& console, ProControllerContext& context, StartMenuState state, StartMenuSlot slot){
    pbf_press_button(context, BUTTON_PLUS, 100ms, 300ms);
    if (!wait_for_menu(console, context, state, true, 2000ms)){
        console.log("The start menu did not open.", COLOR_ORANGE);
        pbf_press_button(context, BUTTON_B, 100ms, 800ms);
        context.wait_for_all_requests();
        return false;
    }
    StartMenuSlotDetector cursor(COLOR_RED, slot, state);
    //  Down and around: eight entries at most.
    for (int k = 0; k < 10; k++){
        context.wait_for_all_requests();
        const VideoSnapshot frame = console.video().snapshot();
        if (frame && cursor.detect(*frame.frame)){
            return true;
        }
        pbf_press_dpad(context, DPAD_DOWN, 80ms, 300ms);
    }
    context.wait_for_all_requests();
    console.log("The cursor of the start menu was not found.", COLOR_ORANGE);
    close_menu(console, context, state);
    return false;
}

bool open_party(ConsoleHandle& console, ProControllerContext& context, StartMenuState state){
    if (!open_start_menu(console, context, state, StartMenuSlot::POKEMON)){
        return false;
    }
    PartyMenuWatcher party(COLOR_RED);
    pbf_press_button(context, BUTTON_A, 100ms, 0ms);
    if (wait_until(console, context, 6000ms, {party}) < 0){
        console.log("The party did not open.", COLOR_ORANGE);
        pbf_mash_button(context, BUTTON_B, 3000ms);
        context.wait_for_all_requests();
        return false;
    }
    pbf_wait(context, 500ms);
    context.wait_for_all_requests();
    return true;
}


namespace{

//  Small letters only: the text recognition adds spaces and marks, and takes
//  some letters for digits.
std::string letters_only(const std::string& text){
    std::string ret;
    for (char c : text){
        if (c >= 'a' && c <= 'z'){
            ret += c;
        }else if (c >= 'A' && c <= 'Z'){
            ret += (char)(c - 'A' + 'a');
        }else if (c == '0'){
            ret += 'o';
        }else if (c == '1' || c == '|'){
            ret += 'l';
        }else if (c == '5'){
            ret += 's';
        }
    }
    return ret;
}

//  How many letters are wrong, missing or too many. Not "whole": at the place
//  in the text where that is the least.
size_t wrong_letters(const std::string& text, const std::string& name, bool whole){
    std::vector<size_t> row(text.size() + 1, 0);
    if (whole){
        for (size_t j = 0; j < row.size(); j++){
            row[j] = j;
        }
    }
    for (size_t i = 1; i <= name.size(); i++){
        std::vector<size_t> next(row.size(), i);
        for (size_t j = 1; j < row.size(); j++){
            next[j] = std::min({
                row[j - 1] + (name[i - 1] == text[j - 1] ? 0 : 1),
                row[j] + 1,
                next[j - 1] + 1,
            });
        }
        row = std::move(next);
    }
    return whole ? row.back() : *std::min_element(row.begin(), row.end());
}

}

int nearest_name(const std::string& text, const std::vector<std::string>& names, bool whole){
    const std::string read = letters_only(text);
    int best = -1;
    double least = 1;
    for (size_t c = 0; c < names.size(); c++){
        const std::string name = letters_only(names[c]);
        const size_t wrong = wrong_letters(read, name, whole);
        if (name.empty() || wrong * 3 > name.size()){
            continue;
        }
        const double part = (double)wrong / (double)name.size();
        if (part < least){
            least = part;
            best = (int)c;
        }
    }
    return best;
}


}
}
}
