/*  Leave Battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_BattleDialogs.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_PartyMenuDetector.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryBattle.h"
#include "PokemonRSE_Settings.h"
#include "PokemonRSE_LeaveBattle.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


BattleScreen read_battle_screen(const ImageViewRGB32& screen){
    const ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
    auto white = [&](const ImageFloatBox& box){
        return is_white(extract_box_reference(game, box));
    };
    //  The color of the detectors. White is near enough to it to pass: a white
    //  screen would be the menu too.
    auto teal = [&](const ImageFloatBox& box){
        return !white(box) && is_solid(extract_box_reference(game, box), {0.176, 0.357, 0.467}, 0.25, 20);
    };

    //  The middle, as BlackScreenWatcher has it.
    if (is_black(extract_box_reference(game, ImageFloatBox(0.231692, 0.0616538, 0.551385, 0.9045)))){
        return BattleScreen::BLACK;
    }
    if (BattleMenuDetector(COLOR_RED).detect(screen) && !white({0.0690, 0.7413, 0.4190, 0.0060})){
        return BattleScreen::MENU;
    }
    //  Before the text: the background of the party in Ruby and Sapphire is not
    //  far from the color of the text box.
    if (PartyMenuDetector(COLOR_RED).detect(screen)){
        return BattleScreen::PARTY;
    }
    if (AdvanceBattleDialogDetector(COLOR_RED).detect(screen)){
        return BattleScreen::ARROW;
    }
    //  The top and the right edge of the text box, as in
    //  AdvanceBattleDialogDetector: all languages but Japanese, and Japanese.
    if ((teal({0.049224, 0.738530, 0.901359, 0.008023}) && teal({0.943471, 0.746553, 0.007111, 0.212602})) ||
        (teal({0.068780, 0.738530, 0.856913, 0.012034}) && teal({0.918582, 0.747890, 0.007111, 0.208590}))
    ){
        //  YES and NO are in a white window of (200,72) to (231,103) in the
        //  240 x 160 of the game, partly over the box with the player's HP.
        //  Free of letters, cursor and frame in all three games: the right
        //  end of the first row, and the strip under the second one.
        //  In Ruby and Sapphire an outline goes round the answer that is chosen,
        //  and a picture that is not sharp has other colors there.
        using namespace StoryBattleScreen;
        return (white({0.9440, 0.4700, 0.0100, 0.0550}) && white({0.8420, 0.6380, 0.1120, 0.0090})) ||
            read_picture(screen, StoryGame::RUBY_SAPPHIRE).screen == Screen::YES_NO ||
            read_picture(screen, StoryGame::EMERALD).screen == Screen::YES_NO
            ? BattleScreen::YES_NO
            : BattleScreen::TEXT;
    }
    return BattleScreen::OTHER;
}


LeaveBattle::Action LeaveBattle::next(BattleScreen screen, WallClock now){
    //  Without a fight, only a lead that is slower comes back to the menu this
    //  often, and each try makes its chance better.
    const int MAX_RUNS = m_fight ? 5 : 10;
    const int MAX_TURNS = 30;

    if (!m_started){
        m_started = true;
        m_start = now;
        m_since = now;
        m_last_battle = now;
        m_screen = screen;
        m_answered = true;
    }
    const bool entered = screen != m_screen;
    if (entered || m_pressed){
        m_since = now;
    }
    m_screen = screen;
    m_pressed = false;
    const WallDuration shown = now - m_since;

    //  After RUN alone, black is the end, whatever comes after it. But for the
    //  menu: then it was the capture card that lost the picture for a moment.
    if (m_black && m_text && !m_more_than_run && screen != BattleScreen::BLACK && screen != BattleScreen::MENU){
        return Action::LEFT;
    }
    if (now - m_start >= std::chrono::minutes(10)){
        return Action::STUCK;
    }

    switch (screen){
    case BattleScreen::MENU:
        m_last_battle = now;
        m_black = false;
        m_questions = 0;
        m_sent_out = 0;
        m_text = false;
        m_asked = false;
        m_closed = 0;
        if (shown < std::chrono::milliseconds(200)){
            return Action::NONE;
        }
        if (m_runs < MAX_RUNS){
            m_runs++;
            return press(Action::RUN);
        }
        if (!m_fight){
            return Action::REFUSED;
        }
        if (m_turns >= MAX_TURNS){
            return Action::STUCK;
        }
        m_turns++;
        m_more_than_run = true;
        return press(Action::FIGHT);

    case BattleScreen::ARROW:
        m_last_battle = now;
        m_black = false;
        m_text = true;
        m_questions = 0;
        return press(Action::CLOSE);

    case BattleScreen::YES_NO:
        m_last_battle = now;
        m_black = false;
        m_asked = true;
        m_more_than_run = true;
        if (entered){
            m_questions++;
            m_answered = false;
        }
        //  Again after a while: that button was lost.
        if (shown < std::chrono::milliseconds(m_answered ? 2000 : 300)){
            return Action::NONE;
        }
        m_answered = true;
        return press(m_questions == 2 ? Action::YES : Action::CLOSE);

    case BattleScreen::PARTY:
        m_last_battle = now;
        m_black = false;
        m_questions = 0;
        m_more_than_run = true;
        if (shown < std::chrono::milliseconds(800)){
            return Action::NONE;
        }
        //  Opened by a lost button. When the next one has to be sent out, B does
        //  nothing.
        if (!m_asked && m_closed < 3){
            m_closed++;
            return press(Action::CLOSE);
        }
        //  Those that fainted cannot be sent out. Seven: all of them and CANCEL.
        if (m_sent_out >= 7){
            return Action::STUCK;
        }
        m_sent_out++;
        m_runs = 0;
        return press(Action::NEXT_POKEMON);

    case BattleScreen::BLACK:
        m_last_battle = now;
        m_last_black = now;
        m_black = true;
        return Action::NONE;

    case BattleScreen::TEXT:
        m_last_battle = now;
        //  After the bag, the battle comes back with its text box before the
        //  menu: that is no text that came before the black.
        if (!m_black){
            m_text = true;
        }
        //  The sea can look like the text box (someone who fishes): nothing
        //  else came after the black, not even the end of an evolution.
        if (m_black && now - m_last_black >= std::chrono::seconds(20)){
            return Action::LEFT;
        }
        //  An evolution, or an arrow that was not seen.
        return shown >= std::chrono::seconds(2) ? press(Action::CLOSE) : Action::NONE;

    case BattleScreen::OTHER:
        if (m_black && m_text && shown >= std::chrono::seconds(1)){
            return Action::LEFT;
        }
        //  The black was missed.
        if (now - m_last_battle >= std::chrono::seconds(8)){
            return Action::LEFT;
        }
        //  The numbers of a new level, the moves without PP, or the bag.
        return shown >= std::chrono::milliseconds(1500) ? press(Action::CLOSE) : Action::NONE;
    }
    return Action::NONE;
}


}
}
}
