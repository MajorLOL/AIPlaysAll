/*  AIPlaysAll Arknights: a run of Integrated Strategies that begins with 2 Plans
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include "CommonTools/Options/StringSelectOption.h"
#include "AIPlaysAll_ArknightsPlay.h"
#include "AIPlaysAll_ArknightsStrategies.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace PhoneGame;


namespace{


//  The title of a page before the first floor, and the floor during a run.
const Area TITLE{0.28, 0, 0.75, 0.15};
//  Explore or Continue at the bottom right of the theme's page, and Abandon above it.
const Area GO{0.72, 0.68, 1, 1};
const Area GIVE_UP{0.6, 0.3, 1, 0.8};
//  The cards of the squads and of the rewards.
const Area CARDS{0, 0.15, 1, 1};

const std::vector<QString> FLOORS{
    "Furnace Origin", "Wrought Ironroots", "Ashforged Ruins", "Probable Divergence",
    "Border of Truth", "Radiant Zenith", "Temple of Shattered Shackles", "Endless Rest",
};

//  The names of the seven support rewards.
const QString READY_YOUR_MIND = "Ready your mind";
const std::vector<QString> REWARDS{
    READY_YOUR_MIND, "More supplies", "Give a speech before departing", "Reserve fund support",
    "Purchase a Collectible", "Reclaim loot", "Just grab something random",
};

//  The first floor whose name is in the area.
std::optional<int> floor_in(const Screen& screen, const Area& area){
    for (size_t i = 0; i < FLOORS.size(); i++){
        if (screen.has(FLOORS[i], area, Match::PART)){
            return (int)i + 1;
        }
    }
    return std::nullopt;
}


}   //  namespace


const std::vector<QString>& strategy_squads(){
    static const std::vector<QString> squads{
        "Leader Squad", "Gathering Squad", "Support Squad", "Spearhead Squad", "Tactical Assault Squad",
        "Tactical Fortification Squad", "Tactical Ranged Squad", "Tactical Destruction Squad", "First-Class Squad",
        "Improvisation Squad", "Soul Escort Squad", "Erudite Squad", "Blueprint Squad", "Ingots Squad",
        "Collection Squad", "Mimic Squad", "Top Gun Squad",
    };
    return squads;
}

std::shared_ptr<const StringSelectDatabase> strategy_squad_database(){
    static const std::shared_ptr<const StringSelectDatabase> database = []{
        std::vector<std::string> names;
        for (const QString& name : strategy_squads()){
            names.push_back(name.toStdString());
        }
        return std::make_shared<const StringSelectDatabase>(create_string_select_database(names));
    }();
    return database;
}

QString strategy_floor_name(int floor){
    return floor >= 1 && floor <= (int)FLOORS.size() ? FLOORS[(size_t)(floor - 1)] : QString();
}

std::optional<int> strategy_floor(const Screen& screen){
    return floor_in(screen, TITLE);
}

std::optional<StrategyTheme> strategy_theme(const Screen& screen){
    //  "Explore" is on the page of the squad before a battle too, and the results of a run name the theme and its difficulty.
    //  (The words of a name stand under each other, with those of other names in between.)
    const auto both = [&](const char* first, const char* second){
        return screen.has(first, Area(), Match::PART) && screen.has(second, Area(), Match::PART);
    };
    const int words =
        (both("Furnaceside", "Fables") ? 1 : 0) + (both("Witchcraft", "Archives") ? 1 : 0) + (both("Hypotheses", "Compilation") ? 1 : 0)
        + (both("Impression", "Restoration") ? 1 : 0) + (both("Historical", "Reconstruction") ? 1 : 0)
        + (screen.has("In story we go", GO, Match::PART) ? 1 : 0) + (screen.has("Facing Souls", Area(), Match::PART) ? 1 : 0);
    if (words < 2){
        return std::nullopt;
    }
    StrategyTheme ret;
    if (const std::optional<Found> on = screen.find("Continue", GO, Match::PART)){
        ret.under_way = true;
        ret.go = *on;
        ret.floor = floor_in(screen, Area{0.5, 0.3, 1, 0.9});
        return ret;
    }
    //  (A Continue that was not read is no reason to begin another run.)
    const std::optional<Found> explore = screen.find("Explore", GO, Match::PART);
    if (!explore || screen.has("Abandon", GIVE_UP, Match::PART) || screen.says("Ends at", GIVE_UP)){
        return std::nullopt;
    }
    ret.go = *explore;
    return ret;
}

std::optional<StrategyTheme> strategy_theme(Host& host, const Screen& screen){
    std::optional<StrategyTheme> ret = strategy_theme(screen);
    if (ret && ret->under_way && !ret->floor){
        const QImage part = screen.picture().copy(QRect(screen.at(0.72, 0.4), screen.at(1, 0.75)));
        ret->floor = floor_in(Screen(part, host.read(part)), Area());
    }
    return ret;
}

StrategyRewards strategy_rewards(const Screen& screen){
    StrategyRewards ret;
    for (const NameOnScreen& one : names_on_screen(screen, REWARDS, CARDS)){
        const QString& name = REWARDS[one.index];
        if (ret.names.contains(name)){
            continue;
        }
        ret.names << name;
        if (name == READY_YOUR_MIND){
            Found place;
            place.text = name;
            place.box = one.first;
            ret.plans = place;
        }
    }
    if (!ret.plans){
        ret.plans = screen.find("Gain 2 Plans", CARDS, Match::PART);
    }
    return ret;
}

StrategyStart strategy_start(const Screen& screen){
    if (screen.has("Selected Recruitment Set", TITLE, Match::PART)){
        return StrategyStart::RECRUITS;
    }
    if (screen.has("Select Support Reward", TITLE, Match::PART) || strategy_rewards(screen).names.size() >= 2){
        return StrategyStart::REWARD;
    }
    if (screen.has("Select Squad", TITLE, Match::PART) || names_on_screen(screen, strategy_squads(), CARDS).size() >= 3){
        return StrategyStart::SQUAD;
    }
    return StrategyStart::NONE;
}

std::optional<QPoint> strategy_exit(const QImage& picture){
    const int height = picture.height();
    const int right = std::min(picture.width(), height * 35 / 100);
    const int step = std::max(1, height / 360);
    int64_t sum_x = 0;
    int64_t sum_y = 0;
    int64_t count = 0;
    for (int y = 0; y < height / 10; y += step){
        for (int x = 0; x < right; x += step){
            const QRgb pixel = picture.pixel(x, y);
            if (qRed(pixel) >= 85 && qGreen(pixel) < 60 && qBlue(pixel) < 70 && qRed(pixel) > 2 * qGreen(pixel)){
                sum_x += x;
                sum_y += y;
                count++;
            }
        }
    }
    //  (Its side is about 7 hundredths of the height, and part of it is dark or the white arrow.)
    if (count * step * step < (int64_t)height * height / 4000){
        return std::nullopt;
    }
    return QPoint((int)(sum_x / count), (int)(sum_y / count));
}


//  ---- The player

void ArknightsPlayer::choose_in_strategy(const QPoint& card, StrategyStart page, const QString& name){
    const auto left = [&](const Screen& screen){ return strategy_start(screen) != page; };
    for (int i = 0; i < 3; i++){
        m_host.tap(card);
        m_host.wait(1200);
        //  The card that was touched asks "Are you sure?".
        const std::optional<Screen> asked = look_for(6, [&](const Screen& screen){
            return left(screen) || screen.has("Are you sure", CARDS, Match::PART);
        });
        if (!asked){
            continue;
        }
        if (!left(*asked)){
            press(*asked, {"Are you sure"}, CARDS, Match::PART, 2500);
        }
        //  (Twice: a page that moves has no words for a moment.)
        if (look_for(8, left)){
            m_host.wait(1500);
            if (left(look())){
                return;
            }
        }
    }
    m_host.keep_picture(m_host.picture(), "not chosen");
    throw PartFailed{QString("\"%1\" could not be chosen.").arg(name)};
}

void ArknightsPlayer::choose_strategy_squad(const std::string& squad){
    const QString wanted = QString::fromStdString(squad);
    std::vector<size_t> before;
    for (int i = 0; i < 12; i++){
        const std::optional<Screen> page = look_for(10, [](const Screen& screen){ return !names_on_screen(screen, strategy_squads(), CARDS).empty(); });
        if (!page){
            break;
        }
        std::vector<size_t> now;
        for (const NameOnScreen& one : names_on_screen(*page, strategy_squads(), CARDS)){
            if (strategy_squads()[one.index] == wanted && one.sure){
                say("Squad: " + wanted + ".");
                choose_in_strategy(one.first.center(), StrategyStart::SQUAD, wanted);
                return;
            }
            now.push_back(one.index);
        }
        std::sort(now.begin(), now.end());
        if (now == before){
            break;
        }
        before = now;
        const QPoint from = page->at(0.78, 0.5);
        const QPoint to = page->at(0.28, 0.5);
        m_host.swipe(from.x(), from.y(), to.x(), to.y(), 700);
        m_host.wait(1500);
    }
    m_host.keep_picture(m_host.picture(), "squad not found");
    throw PartFailed{wanted + " is not among the squads. Choose one that you unlocked."};
}

void ArknightsPlayer::give_up_strategy(){
    const auto over = [](const Screen& screen){
        const std::optional<StrategyTheme> theme = strategy_theme(screen);
        return theme && !theme->under_way;
    };
    const auto question = [](const Screen& screen){
        return screen.says("abandon this adventure") || screen.says("rewards for abandoning");
    };
    for (int i = 0; i < 3; i++){
        const Screen page = look();
        const std::optional<StrategyTheme> theme = strategy_theme(m_host, page);
        //  (Never one that is not past the second floor: that would throw away what was played for.)
        if (!theme || !theme->under_way || !theme->floor || *theme->floor <= 2){
            break;
        }
        if (!press(page, {"Abandon"}, GIVE_UP, Match::PART, 1500)){
            m_host.wait(1500);
            continue;
        }
        const std::optional<Screen> asked = look_for(10, question);
        if (!asked || !agree(*asked)){
            continue;
        }
        //  Its results: a few pages that each go away with a touch.
        bool closed = false;
        for (int touch = 0; touch < 40; touch++){
            const Screen result = look();
            if (over(result)){
                say("The run is given up.");
                return;
            }
            const std::optional<StrategyTheme> still = strategy_theme(result);
            if (still || (question(result) && !closed)){
                if (touch < 4){
                    m_host.wait(2000);
                    continue;
                }
                break;      //  (The answer did not arrive.)
            }
            closed = true;
            if (const std::optional<Found> on = result.find("to continue", Area(), Match::PART)){
                m_host.tap(*on);
            }else{
                m_host.tap(beside(result));
            }
            m_host.wait(2000);
        }
        if (closed){
            break;
        }
    }
    m_host.keep_picture(m_host.picture(), "the run is not given up");
    throw PartFailed{"The run could not be given up."};
}

void ArknightsPlayer::leave_strategy(){
    for (int i = 0; i < 4; i++){
        const Screen screen = look();
        const std::optional<QPoint> button = strategy_exit(screen.picture());
        if (button && i % 2 == 0){
            m_host.tap(*button);
        }else{
            m_host.back();
        }
        if (look_for(10, [](const Screen& after){ return strategy_theme(after).has_value(); })){
            return;
        }
    }
    m_host.keep_picture(m_host.picture(), "the run stays open");
    throw PartFailed{"The program did not get from the run to the page of the theme."};
}

void ArknightsPlayer::watch_strategy(){
    //  Somebody else plays: nothing is touched here, also no window of the game (so not with look()).
    int seen = 0;
    while (seen < 2){
        const Screen screen = m_host.look();
        happened(Event::STILL_BUSY);
        const std::optional<StrategyTheme> theme = strategy_theme(m_host, screen);
        const int floor = theme ? theme->floor.value_or(0) : strategy_floor(screen).value_or(0);
        seen = floor > 2 || (theme && !theme->under_way) ? seen + 1 : 0;
        m_host.wait(seen > 0 ? 1500 : 5000);
    }
}

PlansResult ArknightsPlayer::look_for_plans(const PlansOptions& options){
    PlansResult ret;
    double known_since = m_host.now() - waited();
    bool paused = true;             //  (the first start is made right away)
    int touched = 0;                //  touches on Explore in a row that brought nothing
    int unread = 0;
    bool results_kept = false;
    const auto two_floors = [&](const QString& why){
        const QString what = why + " " + QString("Now this run has to reach floor 3 (%1).").arg(strategy_floor_name(3));
        say(what, COLOR_BLUE);
        if (options.play_two_floors){
            options.play_two_floors();
        }else{
            say("Your turn: play it. The program only watches, and takes over at floor 3 or when the run is over.", COLOR_PURPLE);
            if (options.your_turn){
                options.your_turn(what);
            }
            watch_strategy();
        }
        paused = false;
        known_since = m_host.now() - waited();
    };
    for (;;){
        const Screen screen = look();
        const std::optional<StrategyTheme> theme = strategy_theme(m_host, screen);
        const StrategyStart start = theme ? StrategyStart::NONE : strategy_start(screen);
        const int floor = theme || start != StrategyStart::NONE ? 0 : strategy_floor(screen).value_or(0);
        if (theme || floor > 0 || start != StrategyStart::NONE){
            known_since = m_host.now() - waited();
        }
        if (start != StrategyStart::NONE){
            touched = 0;
            ret.runs = std::max(ret.runs, 1);       //  (one that was begun by hand)
        }

        if (theme && theme->under_way){
            if (!theme->floor){
                if (++unread >= 5){
                    m_host.keep_picture(screen.picture(), "floor not read");
                    throw PartFailed{"The program can not read which floor the run under way is on."};
                }
                m_host.wait(1500);
                continue;
            }
            unread = 0;
            if (*theme->floor > 2){
                say(QString("The run is on floor %1: two floors are passed.").arg(*theme->floor));
                give_up_strategy();
                paused = false;
            }else{
                two_floors(QString("A run is under way, on floor %1.").arg(*theme->floor));
            }
        }else if (theme){
            if (options.most_runs > 0 && ret.runs >= options.most_runs && touched == 0){
                say(QString("No 2 Plans in %1 runs.").arg(ret.runs), COLOR_ORANGE);
                return ret;
            }
            if (!paused){
                paused = true;
                if (options.pause_seconds > 0){
                    say(QString("The next run begins in %1 seconds. The difficulty can be changed until then.").arg(options.pause_seconds));
                    m_host.wait(options.pause_seconds * 1000);
                    continue;
                }
            }
            if (++touched > 6){
                m_host.keep_picture(screen.picture(), "the run does not start");
                throw PartFailed{"The run does not start. Is one under way in another theme?"};
            }
            if (touched == 1){
                ret.runs++;
                say(QString("Run %1.").arg(ret.runs), COLOR_BLUE);
            }
            m_host.tap(theme->go);
            //  (Right after a run that was given up the game can want a minute.)
            const std::optional<Screen> begun = look_for(touched > 1 ? 25 : 12, [](const Screen& after){ return !strategy_theme(after); });
            if (begun){
                look_for(20, [](const Screen& after){ return strategy_start(after) != StrategyStart::NONE; });
            }
        }else if (start == StrategyStart::SQUAD){
            choose_strategy_squad(options.squad);
            //  What comes after it appears bit by bit.
            look_for(20, [](const Screen& after){ return strategy_start(after) != StrategyStart::NONE; });
        }else if (start == StrategyStart::REWARD){
            const std::optional<Screen> page = look_for(15, [](const Screen& after){ return strategy_rewards(after).sure(); });
            if (!page){
                m_host.keep_picture(m_host.picture(), "rewards not read");
                throw PartFailed{QString("The three rewards could not be read. \"%1\" is the one with the 2 Plans.").arg(READY_YOUR_MIND)};
            }
            const StrategyRewards rewards = strategy_rewards(*page);
            ret.looked++;
            happened(Event::START_SEEN);
            m_host.keep_picture(page->picture(), "rewards");
            if (rewards.plans){
                ret.found = true;
                say(QString("Found in run %1: \"%2\", 2 Plans.").arg(ret.runs).arg(READY_YOUR_MIND), COLOR_GREEN);
                try{
                    choose_in_strategy(rewards.plans->middle(), StrategyStart::REWARD, READY_YOUR_MIND);
                    ret.chosen = true;
                }catch (const PartFailed& failed){
                    say(failed.why + " Choose it on the screen yourself.", COLOR_ORANGE);
                }
                return ret;
            }
            two_floors(QString("The rewards: %1. No 2 Plans.").arg(rewards.names.join(", ")));
        }else if (start == StrategyStart::RECRUITS){
            two_floors("No rewards to choose from: the run before this one did not clear two floors.");
        }else if (floor > 2){
            say(QString("Floor %1: two floors are passed.").arg(floor));
            leave_strategy();
        }else if (floor > 0){
            two_floors(QString("A run is under way, on floor %1.").arg(floor));
        }else{
            if (m_host.now() - waited() - known_since > 120){
                m_host.keep_picture(screen.picture(), "unknown screen");
                throw PartFailed{"The program does not see the page of Sarkaz's Furnaceside Fables."};
            }
            //  The results of a run that is over go away with a touch.
            const bool results = screen.says("Floors cleared") || screen.says("Total score");
            if (results && !results_kept){
                results_kept = true;
                m_host.keep_picture(screen.picture(), "results");   //  (nobody has one yet)
            }
            if (!press(screen, {"to continue"}, Area(), Match::PART, 0) && results){
                m_host.tap(beside(screen));
            }
            m_host.wait(2000);
        }
    }
}


}
}
}
