/*  Pokemon SV - Link Trade
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_NumberPadReader.h"
#include "NintendoSwitch/Programs/LinkTrade/NintendoSwitch_LinkTradeWords.h"
#include "VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxDetection.h"
#include "VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxShinyDetector.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogDetector.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_GradientArrowDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_OverworldDetector.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_MainMenuDetector.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_PokePortalDetector.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_ConnectToInternet.h"
#include "PokemonSV_LinkTrade.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace std::chrono_literals;

namespace{

using Kind = LinkScreen::Kind;

//  The right side of the main menu: Bag, Boxes, Picnic, Poke Portal.
constexpr int POKE_PORTAL_ROW = 3;

//  Right of the picture of the box, left of the R.
const ImageFloatBox BOX_TITLE(0.345, 0.115, 0.210, 0.050);

//  Where the menu of a Pokemon and the question about the trade can be. Right of
//  the arrows of the main menu, the party and the Poke Portal.
const ImageFloatBox TRADE_MENUS(0.200, 0.120, 0.780, 0.800);

//  Where PromptDialogDetector looks for its arrow.
const ImageFloatBox QUESTION_ANSWERS(0.500, 0.400, 0.400, 0.500);

//  The slot under the cursor, or what is next to the slots.
bool read_cursor(const ImageViewRGB32& screen, LinkScreen& ret){
    BoxDetector boxes;
    const auto [location, place] = boxes.detect_location(screen);
    switch (location){
    case BoxCursorLocation::SLOTS:
        ret.row = place.row;
        ret.col = place.col;
        return place.row < LINK_TRADE_BOX_ROWS && place.col < LINK_TRADE_BOX_COLUMNS;
    case BoxCursorLocation::PARTY:
        ret.row = place.row;
        ret.col = -1;
        return true;
    case BoxCursorLocation::BOX_CHANGE:
        ret.row = -1;
        ret.col = 2;
        return true;
    case BoxCursorLocation::ALL_BOXES:
        ret.row = LINK_TRADE_BOX_ROWS;
        ret.col = 1;
        return true;
    case BoxCursorLocation::SEARCH:
        ret.row = LINK_TRADE_BOX_ROWS;
        ret.col = 4;
        return true;
    case BoxCursorLocation::NONE:
        break;
    }
    return false;
}

}


LinkScreen read_link_screen(const ImageViewRGB32& screen){
    if (!screen){
        return {};
    }
    if (BlackScreenDetector().detect(screen)){
        return {.kind = Kind::BLACK};
    }
    if (const std::optional<NumberPad> pad = read_number_pad(screen)){
        return {.kind = Kind::CODE_PAD, .cursor = pad->cursor, .text = read_number_pad_text(screen)};
    }

    //  The Poke Portal and the main menu have their arrows left of the boxes'.
    if (PokePortalDetector().detect(screen)){
        ImageFloatBox arrow;
        LinkScreen ret{.kind = Kind::PORTAL};
        if (GradientArrowDetector(COLOR_RED, GradientArrowType::RIGHT, {0.025, 0.180, 0.050, 0.630}).detect(arrow, screen)){
            ret.text = plain_words(read_words_after_arrow(screen, arrow, 0.30));
        }
        return ret;
    }
    if (const auto [side, row] = MainMenuDetector().detect_location(screen); side != MenuSide::NONE){
        return {.kind = Kind::MAIN_MENU, .row = row, .col = side == MenuSide::RIGHT ? 1 : 0};
    }

    //  A menu over the boxes comes before the boxes: they stay behind it.
    LinkScreen box{.kind = Kind::BOX};
    const bool boxes = read_cursor(screen, box);
    ImageFloatBox arrow;
    if (GradientArrowDetector(COLOR_RED, GradientArrowType::RIGHT, TRADE_MENUS).detect(arrow, screen)){
        if (is_trade_line(read_words_after_arrow(screen, arrow, 0.20))){
            return {.kind = Kind::TRADE_LINE};
        }
        if (boxes){
            return {};
        }
    }
    if (boxes){
        //  In the first row the name of the Pokemon covers a part of the title.
        if (box.row != 0 || box.col < 0){
            box.box = box_number(read_words(screen, BOX_TITLE));
        }
        const bool on_slot = box.row >= 0 && box.row < LINK_TRADE_BOX_ROWS && box.col >= 0;
        box.filled = on_slot && SomethingInBoxSlotDetector(COLOR_RED, true).detect(screen);
        box.shiny = box.filled && BoxShinyDetector().detect(screen);
        return box;
    }

    //  Everything on it is read, also when a message shows.
    const std::vector<std::string> words = read_all_words(screen, ImageFloatBox(0, 0, 1, 1));
    if (has_words(words, {"linkcode", "searching"})){
        return {.kind = Kind::LINK_MENU, .text = joined(words)};
    }
    if (PromptDialogDetector(COLOR_RED).detect(screen)){
        LinkScreen ret{.kind = Kind::QUESTION_NO, .text = joined(words)};
        if (GradientArrowDetector(COLOR_RED, GradientArrowType::RIGHT, QUESTION_ANSWERS).detect(arrow, screen) &&
            is_yes(read_words_after_arrow(screen, arrow, 0.10))
        ){
            ret.kind = is_free_question(words) ? Kind::QUESTION_FREE : Kind::QUESTION_YES;
        }
        return ret;
    }
    if (AdvanceDialogDetector().detect(screen)){
        return {.kind = Kind::LINE, .text = joined(words)};
    }
    if (OverworldDetector().detect(screen)){
        return {.kind = Kind::OVERWORLD};
    }
    return {};
}


const LinkTradeWay& link_trade_way(){
    static const LinkTradeWay WAY{
        .to_code = [](const LinkTradeConsole& console, const LinkScreen& screen, size_t tries, bool){
            switch (screen.kind){
            case Kind::OVERWORLD:
                console.press(BUTTON_X, 120ms, 1500ms);
                return true;

            case Kind::MAIN_MENU:
                if (screen.col == 0){
                    console.press(BUTTON_RIGHT, 120ms, 400ms);
                }else if (screen.row != POKE_PORTAL_ROW){
                    console.press(screen.row < POKE_PORTAL_ROW ? BUTTON_DOWN : BUTTON_UP, 120ms, 400ms);
                }else{
                    console.press(BUTTON_A, 120ms, 2000ms);
                }
                return true;

            case Kind::PORTAL:
                //  Below Union Circle and Tera Raid Battle. The arrow can cover its
                //  first letter.
                if (screen.text.find("inktrade") != std::string::npos){
                    console.press(BUTTON_A, 120ms, 2000ms);
                }else{
                    console.press(BUTTON_DOWN, 120ms, 400ms);
                }
                return true;

            case Kind::LINK_MENU:
                //  Never A: that could begin a search without a code.
                if (tries >= 2){
                    console.press(BUTTON_X, 120ms, 1000ms);
                }
                console.press(BUTTON_PLUS, 120ms, 2000ms);
                return true;

            case Kind::LINE:
                console.press(BUTTON_B, 120ms, 1000ms);
                return true;

            default:
                return false;
            }
        },
        .start_search = [](const LinkTradeConsole& console){
            console.press(BUTTON_A, 120ms, 2000ms);
        },
        .menus_while_searching = true,
    };
    return WAY;
}


const LinkTradeGame& link_trade_game(){
    static const LinkTradeGame GAME{
        .read = read_link_screen,
        .connect = [](
            const ProgramInfo& info, ConsoleHandle& console, ProControllerContext& context,
            const LinkTradeConsole& trade_console,
            const std::string& code, bool internet, Milliseconds partner_wait
        ){
            //  Without this the Poke Portal looks for players nearby.
            if (internet){
                connect_to_internet_from_menu(info, console, context);
            }
            return connect_with_link_code(trade_console, link_trade_way(), code, partner_wait);
        },
    };
    return GAME;
}



}
}
}
