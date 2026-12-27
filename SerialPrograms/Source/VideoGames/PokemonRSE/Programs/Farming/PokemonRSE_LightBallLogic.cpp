/*  Light Ball Logic
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <iterator>
#include <random>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "VideoGames/PokemonRSE/PokemonRSE_FieldSteps.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryRuntime.h"
#include "PokemonRSE_LightBallLogic.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


using StoryBattleScreen::Picture;
using StoryBattleScreen::Screen;


namespace{

using PokemonFRLG::LegEnd;
using PokemonFRLG::MapPreview;
using PokemonFRLG::RunKind;

//  From (32, 35) of SafariZone_South, eight tiles to the left and two up:
//  (24, 33).
const PokemonFRLG::StoryRun RUNS[] = {
    {DPAD_LEFT, 8, RunKind::WALK},
    {DPAD_UP, 2, RunKind::WALK},
};
const PokemonFRLG::StoryLeg LEGS[] = {
    {
        "to the grass of the Safari Zone", 0, 2, DPAD_DOWN, DPAD_NONE, DPAD_NONE, LegEnd::STOP,
        false, false, MapPreview::NONE, true, 0, 32, 35
    },
};
const char* const MAPS[] = {"Safari Zone South"};

}

const PokemonFRLG::StoryScript& light_ball_walk(){
    static const PokemonFRLG::StoryScript ret{
        RUNS, std::size(RUNS),
        LEGS, std::size(LEGS),
        nullptr, 0,
        nullptr, 0,
        nullptr, 0,
        MAPS, std::size(MAPS),
    };
    return ret;
}


SafariWild read_safari_wild(const std::string& text){
    //  All that live in the grass of the southern part of the Safari Zone.
    static const std::vector<std::string> NAMES{
        "PIKACHU", "ODDISH", "GIRAFARIG", "NATU", "DODUO", "GLOOM", "WOBBUFFET",
    };
    switch (nearest_name(text, NAMES, false)){
    case -1:    return SafariWild::UNREAD;
    case 0:     return SafariWild::PIKACHU;
    default:    return SafariWild::OTHER;
    }
}

WildItem read_wild_item(const std::string& text){
    static const std::vector<std::string> NAMES{"NONE", "LIGHT BALL", "ORAN BERRY"};
    switch (nearest_name(text, NAMES, true)){
    case -1:    return WildItem::UNREAD;
    case 0:     return WildItem::NOTHING;
    case 1:     return WildItem::LIGHT_BALL;
    default:    return WildItem::OTHER;
    }
}


int summary_page(const ImageViewRGB32& frame){
    //  The four dots at the top, where SummaryDetector has them. In Emerald the
    //  one of the page and those before it are white, the ones after it dark.
    int page = 0;
    for (int c = 0; c < 4; c++){
        const ImageFloatBox dot(0.389 + 0.0667 * c, 0.03764, 0.007979, 0.014674);
        if (!is_white(game_part(frame, dot))){
            continue;
        }
        if (page != c){
            return 0;
        }
        page = c + 1;
    }
    return page;
}


SafariBattle::Action SafariBattle::next(const Picture& picture, WallClock now){
    if (!m_started){
        m_started = true;
        m_start = now;
        m_since = now;
        m_screen = picture.screen;
    }
    if (picture.screen != m_screen){
        m_screen = picture.screen;
        m_since = now;
        m_looked = false;
        if (picture.screen != Screen::ACTION_MENU){
            m_ball_in_menu = false;
        }
    }
    if (now - m_start >= std::chrono::minutes(8)){
        return Action::STUCK;
    }
    const WallDuration shown = now - m_since;

    switch (picture.screen){
    case Screen::ACTION_MENU:
        if (shown < std::chrono::milliseconds(m_ball_in_menu ? 2500 : 250)){
            return Action::NONE;
        }
        if (!m_ball_in_menu){
            if (m_thrown >= m_balls){
                return press(Action::RUN, now);
            }
            m_thrown++;
            m_ball_in_menu = true;
        }
        //  Else the last button was lost: the same ball again.
        return press(Action::THROW, now);

    case Screen::YES_NO:
    case Screen::WHITE_YES_NO:
        m_caught = m_caught || picture.screen == Screen::YES_NO;
        return shown >= std::chrono::milliseconds(300) ? press(Action::CLOSE, now) : Action::NONE;

    case Screen::TEXT:
        if (picture.arrow){
            return shown >= std::chrono::milliseconds(150) ? press(Action::CLOSE, now) : Action::NONE;
        }
        //  A text that is printed, the ball that is thrown.
        return shown >= std::chrono::seconds(6) ? press(Action::CLOSE, now) : Action::NONE;

    case Screen::WHITE_TEXT:
        return shown >= std::chrono::milliseconds(500) ? press(Action::CLOSE, now) : Action::NONE;

    case Screen::BLACK:
        return Action::NONE;

    default:
        //  The field again, the page of the Pokedex, or the POKeBLOCK CASE
        //  after a lost button: B leaves those two and does nothing in the field.
        if (shown < std::chrono::milliseconds(1200)){
            return Action::NONE;
        }
        m_looked = !m_looked;
        return press(m_looked ? Action::LOOK : Action::CLOSE, now);
    }
}



namespace{


//  A battle as the game has it, with buttons that get lost now and then.
class MadeUpBattle{
public:
    enum class Place{ APPEARED, MENU, THROWN, POKEBLOCK, NEARER, RAN, FLED, GOTCHA, POKEDEX, NICKNAME, FADE, FIELD };

    MadeUpBattle(std::mt19937& rng, double lost, bool new_kind)
        : m_rng(rng)
        , m_lost(lost)
        , m_new_kind(new_kind)
    {}

    Place place = Place::APPEARED;
    int balls = 0;
    bool caught = false;
    bool named = false;
    bool ran = false;

    Picture picture() const{
        Picture ret;
        switch (place){
        case Place::APPEARED:
        case Place::RAN:
        case Place::FLED:
        case Place::GOTCHA:     ret.screen = Screen::TEXT; ret.arrow = m_time >= 700; break;
        case Place::THROWN:
        case Place::NEARER:     ret.screen = Screen::TEXT; break;
        case Place::MENU:       ret.screen = Screen::ACTION_MENU; ret.cursor = m_cursor; break;
        case Place::NICKNAME:   ret.screen = Screen::YES_NO; ret.cursor = 0; break;
        case Place::FADE:       ret.screen = Screen::BLACK; break;
        case Place::POKEBLOCK:
        case Place::POKEDEX:
        case Place::FIELD:      break;
        }
        return ret;
    }

    void wait(int ms){
        m_time += ms;
        if (place == Place::THROWN && m_time >= 5000){
            const double luck = chance();
            if (luck < 0.35){
                to(Place::GOTCHA);
                caught = true;
            }else{
                to(luck < 0.45 ? Place::FLED : Place::MENU);
            }
        }else if (place == Place::NEARER && m_time >= 2500){
            to(chance() < 0.15 ? Place::FLED : Place::MENU);
        }else if (place == Place::FADE && m_time >= 600){
            to(Place::FIELD);
        }
    }

    void up(){ m_cursor &= arrives() ? 1 : 3; }
    void left(){ m_cursor &= arrives() ? 2 : 3; }
    void a(){
        if (!arrives()){
            return;
        }
        switch (place){
        case Place::MENU:
            if (m_cursor == 0){
                balls++;
                to(Place::THROWN);
            }else if (m_cursor == 1){
                to(Place::POKEBLOCK);
            }else if (m_cursor == 2){
                to(Place::NEARER);
            }else{
                ran = true;
                to(Place::RAN);
            }
            break;
        case Place::NICKNAME:
            named = true;
            to(Place::FADE);
            break;
        default:
            read_on();
        }
    }
    void b(){
        if (!arrives()){
            return;
        }
        if (place == Place::NICKNAME){
            to(Place::FADE);
        }else if (place == Place::POKEBLOCK){
            to(Place::MENU);
        }else{
            read_on();
        }
    }

private:
    double chance(){ return std::uniform_real_distribution<double>(0, 1)(m_rng); }
    bool arrives(){ return chance() >= m_lost; }
    void to(Place next){
        place = next;
        m_time = 0;
    }
    void read_on(){
        if (m_time < 700){
            return;
        }
        switch (place){
        case Place::APPEARED:   to(Place::MENU); break;
        case Place::RAN:
        case Place::FLED:       to(Place::FADE); break;
        case Place::GOTCHA:     to(m_new_kind ? Place::POKEDEX : Place::NICKNAME); break;
        case Place::POKEDEX:    to(Place::NICKNAME); break;
        default:                break;
        }
    }

    std::mt19937& m_rng;
    const double m_lost;
    const bool m_new_kind;
    int m_time = 0;
    int m_cursor = 0;
};


class Test_LightBallFarmer : public UnitTest{
public:
    Test_LightBallFarmer()
        : UnitTest("PokemonRSE::LightBallFarmer")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        //  The rows 31 to 35 of the map: 'g' is grass, 'N' the people at the gate.
        const std::vector<std::string> rows{
            "####gggggg.....N...ggggg.ggg..##########",
            "####ggg............ggggggggg..##########",
            "####................gggggggg..##W#######",
            "##........####........gggg......N#######",
            "###.......####...................#######",
        };
        const PokemonFRLG::StoryScript& script = light_ball_walk();
        const PokemonFRLG::StoryLeg& leg = script.leg(0);
        size_t tx = (size_t)leg.start_x;
        size_t ty = (size_t)leg.start_y - 31;
        for (uint16_t r = 0; r < leg.run_count; r++){
            const PokemonFRLG::StoryRun& run = script.leg_runs(leg)[r];
            for (uint16_t c = 0; c < run.count; c++){
                tx += (size_t)dpad_x(run.direction);
                ty += (size_t)dpad_y(run.direction);
                if (rows[ty][tx] != '.' && rows[ty][tx] != 'g'){
                    return std::string("The walk to the grass runs into something.");
                }
            }
        }
        if (
            rows[ty][tx] != 'g' || rows[ty][tx - 1] != 'g' || rows[ty][tx + 1] != 'g' ||
            rows[ty - 1][tx] != 'g' || rows[ty + 1][tx] != 'g'
        ){
            return std::string("The walk does not end in the middle of the grass.");
        }

        struct Read{
            const char* text;
            SafariWild wild;
        };
        for (const Read& read : {
            Read{"wild pikachu appeared!", SafariWild::PIKACHU},
            Read{"Wild FIKACHU appeared! >", SafariWild::PIKACHU},
            Read{"wlld plkachu appeared", SafariWild::PIKACHU},
            Read{"wild oddish appeared!", SafariWild::OTHER},
            Read{"wild girafarig appeared!", SafariWild::OTHER},
            Read{"wild natu appeared!", SafariWild::OTHER},
            Read{"wild doduo appeared!", SafariWild::OTHER},
            Read{"wild gloom appeared!", SafariWild::OTHER},
            Read{"wild wobbuffet appeared!", SafariWild::OTHER},
            Read{"wild 0ddish appeared!", SafariWild::OTHER},
            Read{"", SafariWild::UNREAD},
            Read{"what will may throw?", SafariWild::UNREAD},
        }){
            if (read_safari_wild(read.text) != read.wild){
                return std::string("Wrong Pokemon in: ") + read.text;
            }
        }
        struct Item{
            const char* text;
            WildItem item;
        };
        for (const Item& item : {
            Item{"light ball", WildItem::LIGHT_BALL}, Item{"L1GHT BALL ", WildItem::LIGHT_BALL},
            Item{"ught ball", WildItem::LIGHT_BALL}, Item{"oran berry", WildItem::OTHER},
            Item{"dran serry", WildItem::OTHER}, Item{"none", WildItem::NOTHING}, Item{"nome", WildItem::NOTHING},
            Item{"", WildItem::UNREAD}, Item{"hp 60/60", WildItem::UNREAD},
        }){
            if (read_wild_item(item.text) != item.item){
                return std::string("Wrong item in: ") + item.text;
            }
        }

        //  The dots of the summary, in the colors of Emerald.
        for (int page = 0; page <= 4; page++){
            const ImageFloatBox game = GameSettings::instance().GAME_BOX.inner_to_outer({0, 0, 1, 1});
            ImageRGB32 screen(960, 540);
            screen.fill(combine_rgb(222, 230, 246));
            for (int c = 0; c < 4; c++){
                const uint32_t color = c < page ? combine_rgb(255, 255, 255) : combine_rgb(74, 65, 57);
                for (size_t y = 0; y < screen.height(); y++){
                    for (size_t x = 0; x < screen.width(); x++){
                        const double gx = (((double)x + 0.5) / (double)screen.width() - game.x) / game.width * 240;
                        const double gy = (((double)y + 0.5) / (double)screen.height() - game.y) / game.height * 160;
                        if (gx >= 92 + 16 * c && gx < 98 + 16 * c && gy >= 5 && gy < 10){
                            screen.pixel(x, y) = color;
                        }
                    }
                }
            }
            if (summary_page(screen) != page){
                return "The summary is on page " + std::to_string(page) + ", seen: " + std::to_string(summary_page(screen));
            }
        }

        std::mt19937 rng(199);
        int caught = 0;
        int balls = 0;
        for (int round = 0; round < 3000; round++){
            const double lost = round % 3 == 0 ? 0 : 0.03;
            const int most = 1 + round % 29;
            MadeUpBattle battle(rng, lost, round % 5 == 0);
            SafariBattle player(most);
            WallClock now = current_time();
            bool over = false;
            for (int step = 0; step < 20000 && !over; step++){
                switch (player.next(battle.picture(), now)){
                case SafariBattle::Action::NONE:    break;
                case SafariBattle::Action::THROW:   battle.up(); battle.left(); battle.a(); break;
                case SafariBattle::Action::CLOSE:   battle.b(); break;
                case SafariBattle::Action::LOOK:    over = battle.place == MadeUpBattle::Place::FIELD; break;
                case SafariBattle::Action::RUN:
                    if (battle.place != MadeUpBattle::Place::MENU || player.thrown() != most){
                        return std::string("It ran away too early.");
                    }
                    over = true;
                    break;
                case SafariBattle::Action::STUCK:
                    return "Stuck in round " + std::to_string(round);
                }
                battle.wait(100);
                now += std::chrono::milliseconds(100);
            }
            if (!over){
                return "Round " + std::to_string(round) + " does not end.";
            }
            if (player.caught() != battle.caught || battle.named){
                return "Round " + std::to_string(round) + ": the catch was not seen, or the Pokemon was given a name.";
            }
            if (battle.balls > most || (lost == 0 && (battle.balls != player.thrown() || battle.ran))){
                return "Round " + std::to_string(round) + ": " + std::to_string(battle.balls) + " balls, counted " +
                    std::to_string(player.thrown()) + ", allowed " + std::to_string(most);
            }
            caught += battle.caught ? 1 : 0;
            balls += battle.balls;
        }
        logger.log("Caught " + std::to_string(caught) + " of 3000 with " + std::to_string(balls) + " balls.");
        return caught > 1000;
    }
};


}

void add_tests_LightBallFarmer(UnitTestDatabase& database){
    database.add<Test_LightBallFarmer>();
}


}
}
}
