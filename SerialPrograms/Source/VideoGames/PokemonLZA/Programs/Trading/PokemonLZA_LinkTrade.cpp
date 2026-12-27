/*  Pokemon LZA - Link Trade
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
#include "VideoGames/PokemonLZA/Inference/Boxes/PokemonLZA_BoxDetection.h"
#include "VideoGames/PokemonLZA/Inference/Boxes/PokemonLZA_BoxInfoDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_DialogDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_MysteryGiftScreens.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_OverworldPartySelectionDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_SelectionArrowDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_TutorialCardDetector.h"
#include "PokemonLZA_LinkTrade.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;

namespace{

using Kind = LinkScreen::Kind;

//  Between the L and the R above the slots.
const ImageFloatBox BOX_TITLE(0.205, 0.306, 0.055, 0.042);

//  Where Self Box Trade looks for the arrow of the menu of a Pokemon, and of the
//  question about the trade.
const ImageFloatBox OFFER_MENU(0.052894, 0.315615, 0.246422, 0.522702);
const ImageFloatBox TRADE_QUESTION(0.586808, 0.568106, 0.401369, 0.231451);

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

    //  A menu over the boxes comes before the boxes: they stay behind it.
    bool other_menu = false;
    for (const ImageFloatBox& menu : {OFFER_MENU, TRADE_QUESTION}){
        SelectionArrowDetector arrow(COLOR_RED, nullptr, SelectionArrowType::RIGHT, menu);
        if (arrow.detect(screen)){
            if (is_trade_line(read_words_after_arrow(screen, arrow.last_detected(), 0.16))){
                return {.kind = Kind::TRADE_LINE};
            }
            other_menu = true;
        }
    }

    BoxDetector boxes;
    if (boxes.detect(screen)){
        if (other_menu){
            return {};
        }
        const BoxCursorCoordinates place = boxes.detected_location();
        //  Its row 0 is the party.
        LinkScreen ret{.kind = Kind::BOX, .row = (int)place.row - 1, .col = place.col};
        //  In the first row the name of the Pokemon covers a part of the title.
        if (ret.row != 0){
            ret.box = box_number(read_words(screen, BOX_TITLE));
        }
        ret.filled = ret.row >= 0 && SomethingInBoxCellDetector(COLOR_RED).detect(screen);
        ret.shiny = ret.filled && BoxShinyDetector().detect(screen);
        return ret;
    }

    const GiftScreen menu = read_gift_screen(screen);
    if (menu.kind == GiftScreen::Kind::MAIN_MENU){
        return {.kind = Kind::MAIN_MENU, .row = (int)menu.row};
    }
    switch (menu.text){
    case GiftScreen::Text::YES:{
        const std::vector<std::string> question = read_all_words(screen, ImageFloatBox(0, 0, 1, 1));
        return {.kind = is_free_question(question) ? Kind::QUESTION_FREE : Kind::QUESTION_YES, .text = joined(question)};
    }
    case GiftScreen::Text::NO:
        return {.kind = Kind::QUESTION_NO};
    default:
        break;
    }

    const std::vector<std::string> words = read_all_words(screen, ImageFloatBox(0, 0, 1, 1));
    if (has_words(words, {"nearbyplayers", "farawayplayers"})){
        return {.kind = Kind::LINK_MENU, .text = joined(words)};
    }
    if (menu.text == GiftScreen::Text::LINE || BlueDialogDetector().detect(screen) || tutorial_card_shows(screen)){
        return {.kind = Kind::LINE, .text = joined(words)};
    }
    if (OverworldPartySelectionDetector().detect(screen)){
        return {.kind = Kind::OVERWORLD};
    }
    return {};
}


namespace{

//  The options of Link Play are pressed without a look, as in Claim the Free
//  Vivillon. Link Trade is the one at the top right, and Left goes from the
//  first option around to it. What comes after it is looked at.
void open_link_trade(const LinkTradeConsole& console){
    console.press(BUTTON_A, 120ms, 2500ms);
    //  The game may explain Link Play the first time.
    for (size_t cards = 0; cards < 5; cards++){
        console.wait(500ms);
        if (console.look().kind != Kind::LINE){
            break;
        }
        console.press(BUTTON_A, 120ms, 1500ms);
    }
    //  No press when the A did not arrive, or something else opened.
    if (console.look().kind != Kind::UNKNOWN){
        return;
    }
    console.press(BUTTON_LEFT, 120ms, 400ms);
    console.press(BUTTON_A, 120ms, 2000ms);
}

LinkTradeWay make_way(bool internet){
    return LinkTradeWay{
        .to_code = [internet](const LinkTradeConsole& console, const LinkScreen& screen, size_t tries, bool after_search){
            switch (screen.kind){
            case Kind::OVERWORLD:
                console.press(BUTTON_X, 120ms, 1500ms);
                return true;

            case Kind::MAIN_MENU:
                //  Link Play is the last line. Down goes from the last line to the
                //  first, so without Link Play the program goes round.
                if (screen.row < (int)LINK_PLAY_ROW){
                    console.press(BUTTON_DOWN, 120ms, 400ms);
                }else{
                    open_link_trade(console);
                }
                return true;

            case Kind::LINK_MENU:
                if (after_search){
                    //  Its cursor can be on either one now. Back to the main menu.
                    console.press(BUTTON_B, 120ms, 1500ms);
                    console.press(BUTTON_B, 120ms, 1500ms);
                    return true;
                }
                //  It opens on Nearby Players.
                if (internet && tries == 0){
                    console.press(BUTTON_RIGHT, 120ms, 400ms);
                }
                console.press(BUTTON_A, 120ms, 2000ms);
                return true;

            case Kind::LINE:
            case Kind::QUESTION_YES:
            case Kind::QUESTION_FREE:
                //  The game connects, and may ask for it and save.
                console.press(BUTTON_A, 120ms, 1500ms);
                return true;

            default:
                return false;
            }
        },
        .search_lasts = 65s,
    };
}

}

const LinkTradeWay& link_trade_way(bool internet){
    static const LinkTradeWay FARAWAY = make_way(true);
    static const LinkTradeWay NEARBY = make_way(false);
    return internet ? FARAWAY : NEARBY;
}

const LinkTradeGame& link_trade_game(){
    static const LinkTradeGame GAME{
        .read = read_link_screen,
        .connect = [](
            const ProgramInfo&, ConsoleHandle&, ProControllerContext&,
            const LinkTradeConsole& trade_console,
            const std::string& code, bool internet, Milliseconds partner_wait
        ){
            return connect_with_link_code(trade_console, link_trade_way(internet), code, partner_wait);
        },
    };
    return GAME;
}



}
}
}
