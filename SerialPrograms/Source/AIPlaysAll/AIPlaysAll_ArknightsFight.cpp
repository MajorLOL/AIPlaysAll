/*  AIPlaysAll Arknights: stages that are played by a script
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Around the battle of AIPlaysAll_ArknightsBattle.h: finds the stage on the map
 *  that is open, starts it without Auto Deploy, and closes its results.
 *
 *  Experimental: not tried on a phone yet.
 *
 */

#include <algorithm>
#include <QRegularExpression>
#include "AIPlaysAll_ArknightsBattle.h"
#include "AIPlaysAll_ArknightsPlay.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace PhoneGame;


namespace{


//  The page of a stage lies over the right part of the map.
const Area PANEL{0.60, 0, 1, 0.60};
const Area START_BUTTON{0.78, 0.86, 1, 1};
const Area AUTO_DEPLOY{0.55, 0.70, 1, 0.92};
const Area MISSION_START{0.68, 0.42, 1, 0.88};
const Area SKIP{0.75, 0, 1, 0.16};

//  A line that is the name of a stage ("S3-1", "AD-EX-4"), with what is read for each other made the same. Empty: it is none.
QString stage_code(const QString& text){
    static const QRegularExpression CODE("^[A-Z0-9|]{1,5}(-[A-Z0-9|]{1,3}){1,3}$");
    QString code = text.simplified().toUpper();
    code.remove(' ');
    code.replace(QChar(0x2013), "-").replace(QChar(0x2014), "-").replace(QChar(0x2212), "-");
    if (!CODE.match(code).hasMatch()){
        return QString();
    }
    return code.replace('O', '0').replace('I', '1').replace('L', '1').replace('|', '1');
}

struct CodeOnScreen{
    QString code;
    TextLine line;
};
std::vector<CodeOnScreen> codes_in(const Screen& screen, const Area& area = Area()){
    std::vector<CodeOnScreen> ret;
    for (const TextLine& line : screen.lines_in(area)){
        const QString code = stage_code(line.text);
        if (!code.isEmpty()){
            ret.push_back(CodeOnScreen{code, line});
        }
    }
    return ret;
}
QStringList names_of(const std::vector<CodeOnScreen>& codes){
    QStringList ret;
    for (const CodeOnScreen& one : codes){
        ret << one.code;
    }
    ret.sort();
    return ret;
}


}   //  namespace



void ArknightsPlayer::open_stage(const QString& stage){
    const QString wanted = stage_code(stage);
    if (wanted.isEmpty()){
        throw GameStopped{QString("\"%1\" is no name of a stage, such as 1-7.").arg(stage)};
    }
    //  Is its page open? Nothing: another page is.
    const auto is_open = [&](const Screen& screen){
        if (place_of(screen) != Place::STAGE){
            return false;
        }
        const std::vector<CodeOnScreen> codes = codes_in(screen, PANEL);
        return std::any_of(codes.begin(), codes.end(), [&](const CodeOnScreen& one){ return one.code == wanted; });
    };
    Screen screen = look();
    for (int turn = 0; place_of(screen) == Place::STAGE; turn++){
        if (is_open(screen)){
            return;
        }
        if (turn >= 3){
            m_host.keep_picture(screen.picture(), "another stage");
            throw GameStopped{QString("Another stage is open than %1. Open the map with %1 on it, and press Start again.").arg(stage)};
        }
        m_host.back();
        m_host.wait(1500);
        screen = look();
    }
    const Place place = place_of(screen);
    if (place != Place::UNKNOWN && place != Place::LOADING){
        throw GameStopped{QString("The game shows %1. Open the map of the chapter or the event with stage %2 on it, and press Start again.").arg(place_name(place)).arg(stage)};
    }

    say("Looking for stage " + stage + " on the map.");
    //  First on to later stages, then all the way back.
    for (const bool later : {true, false}){
        QStringList before;
        for (int turn = 0; turn < (later ? 15 : 30); turn++){
            screen = look();
            const std::vector<CodeOnScreen> codes = codes_in(screen);
            const auto found = std::find_if(codes.begin(), codes.end(), [&](const CodeOnScreen& one){ return one.code == wanted; });
            if (found != codes.end()){
                m_host.tap(found->line.box.center());
                if (look_for(8, is_open)){
                    return;
                }
                if (place_of(look()) == Place::STAGE){
                    //  (Its name is not read there: what was touched is what was looked for.)
                    if (codes_in(look(), PANEL).empty()){
                        return;
                    }
                    m_host.back();
                    m_host.wait(1500);
                }
                continue;
            }
            const QStringList names = names_of(codes);
            if (turn > 0 && names == before){
                break;
            }
            before = names;
            const int y = screen.height() / 2;
            const int left = screen.width() * 3 / 10;
            const int right = screen.width() * 7 / 10;
            m_host.swipe(later ? right : left, y, later ? left : right, y, 500);
            m_host.wait(1200);
        }
    }
    m_host.keep_picture(m_host.picture(), "stage not found");
    throw GameStopped{QString("Stage %1 was not found. Open the map of its chapter or event on the phone, and press Start again.").arg(stage)};
}


int ArknightsPlayer::run_script(const StageScript& script, const FightOptions& options){
    BattleRules rules;
    rules.refuse = options.refuse;
    rules.alive = [this]{ happened(Event::STILL_BUSY); };
    Battle battle(m_host, script.map, std::move(rules));
    int missed = 0;
    //  (A battle that the player paused. Nothing can be deployed then.)
    if (battle.there_is_one()){
        battle.pause(false);
    }
    for (const Order& order : script.orders){
        say(QString("Line %1: %2").arg(order.line).arg(order.text()));
        const Battle::Done done = battle.run(order);
        if (done.ok){
            continue;
        }
        missed++;
        say(QString("Line %1 did not work out: %2.").arg(order.line).arg(done.why), COLOR_ORANGE);
        if (!done.over){
            m_host.keep_picture(m_host.picture(), QString("line %1").arg(order.line));
        }
    }
    if (!script.map && battle.map()){
        say("For the script, so that it need not be worked out each time: " + battle.map()->text(), COLOR_BLUE);
    }
    if (battle.there_is_one(5) && !battle.wait_for_end(options.seconds_a_battle)){
        m_host.keep_picture(m_host.picture(), "the battle does not end");
        throw GameStopped{"The battle does not end. Look at the phone, and press Start again."};
    }
    return missed;
}


FightResult ArknightsPlayer::fight(const StageScript& script, const FightOptions& options){
    FightResult ret;
    int starts = 0;
    bool auto_on = false;
    int turned_off = 0;
    //  A battle was played, and its result has not been counted yet.
    bool fighting = false;
    double fighting_since = 0;
    bool closing = false;
    int closed = 0;
    double known_since = m_host.now();
    for (;;){
        const Screen screen = look();
        const Place place = place_of(screen);
        if (place != Place::UNKNOWN && place != Place::LOADING){
            known_since = m_host.now();
        }
        switch (place){
        case Place::STAGE:{
            if (fighting){
                say("The battle is over, but its result was not seen.", COLOR_ORANGE);
                ret.unknown++;
            }
            fighting = false;
            closing = false;
            closed = 0;
            if (ret.won + ret.unknown >= options.times || ret.lost >= options.most_lost){
                return ret;
            }
            const std::optional<int> left = sanity_left(screen);
            const std::optional<int> cost = sanity_cost(screen);
            if (left && cost && *left < *cost){
                m_host.wait(1500);
                const Screen again = look();
                if (sanity_left(again) == left && sanity_cost(again) == cost){
                    say(QString("The Sanity is used up (%1 left, the stage takes %2).").arg(*left).arg(*cost), COLOR_BLUE);
                    return ret;
                }
            }
            if (auto_on){
                if (++turned_off > 2 || !press(screen, {"Auto Deploy"}, AUTO_DEPLOY, Match::PART, 1500)){
                    m_host.keep_picture(screen.picture(), "Auto Deploy is on");
                    throw GameStopped{"Auto Deploy does not turn off for this stage. Turn it off on the stage's page, and press Start again."};
                }
                say("Auto Deploy is turned off: the script plays.");
                auto_on = false;
                break;
            }
            if (++starts > 6){
                m_host.keep_picture(screen.picture(), "the battle does not start");
                throw GameStopped{"The stage does not start. Look at the phone, and press Start again."};
            }
            press(look(), {"Start"}, START_BUTTON, Match::WHOLE, 3000);
            break;
        }
        case Place::CONFIRM_SQUAD:
        case Place::SQUAD:{
            //  With Auto Deploy the squad's page says that it cannot be changed.
            if (screen.says("cannot be changed") || wait_for(m_host, 2, [](const Screen& again){ return again.says("cannot be changed"); })){
                auto_on = true;
                m_host.back();
                m_host.wait(2500);
                break;
            }
            turned_off = 0;
            if (++starts > 6){
                m_host.keep_picture(screen.picture(), "the battle does not start");
                throw GameStopped{"The battle does not start. Look at the phone, and press Start again."};
            }
            //  Who is not in the squad has no card in the battle. (Only said: a name can be read wrong, and a device is not on this page.)
            std::vector<QString> names;
            for (const Order& order : script.orders){
                if (order.kind == Order::Kind::DEPLOY && !operator_name(order.who).isEmpty() && std::find(names.begin(), names.end(), order.who) == names.end()){
                    names.push_back(order.who);
                }
            }
            for (const NameOnScreen& name : names_on_screen(screen, names)){
                names[name.index].clear();
            }
            const QStringList absent = QStringList(names.begin(), names.end()).filter(QRegularExpression("."));
            if (place == Place::SQUAD && !absent.isEmpty()){
                say("Not seen in the squad: " + absent.join(", ") + ".", COLOR_ORANGE);
            }
            if (place == Place::CONFIRM_SQUAD){
                press(screen, {"Confirm"}, START_BUTTON, Match::WHOLE, 4000);
            }else{
                press(screen, {"START", "MISSION START"}, MISSION_START, Match::WHOLE, 5000);
            }
            break;
        }
        case Place::BATTLE:
            if (fighting){
                //  The orders are done, and it goes on.
                if (m_host.now() - fighting_since > options.seconds_a_battle){
                    m_host.keep_picture(screen.picture(), "the battle does not end");
                    throw GameStopped{"The battle does not end. Look at the phone, and press Start again."};
                }
                happened(Event::STILL_BUSY);
                m_host.wait(4000);
                break;
            }
            starts = 0;
            fighting = true;
            say(QString("Battle %1.").arg(ret.won + ret.lost + ret.unknown + 1), COLOR_BLUE);
            ret.missed += run_script(script, options);
            fighting_since = m_host.now();
            known_since = m_host.now();
            break;
        case Place::RESULTS:
        case Place::FAILED:
            if (!closing){
                closing = true;
                fighting = false;
                if (place == Place::RESULTS){
                    ret.won++;
                    happened(Event::BATTLE_WON);
                }else{
                    ret.lost++;
                    happened(Event::BATTLE_LOST);
                    m_host.keep_picture(screen.picture(), "lost battle");
                    say("The battle was lost.", COLOR_ORANGE);
                }
                m_host.wait(3000);
            }else if (++closed > 20){
                m_host.keep_picture(screen.picture(), "the results stay");
                throw GameStopped{"The results of the battle do not go away. Look at the phone, and press Start again."};
            }
            if (place == Place::RESULTS){
                m_host.back();
            }else{
                m_host.tap(screen.at(0.5, 0.5));
            }
            wait_for(m_host, 5, [place](const Screen& after){ return place_of(after) != place; });
            m_host.wait(1000);
            break;
        case Place::SANITY:
            m_host.back();
            m_host.wait(1500);
            say("The Sanity is used up.", COLOR_BLUE);
            return ret;
        case Place::LOADING:
        case Place::UNKNOWN:
            //  A story before or after the battle: the game then asks whether to skip it.
            if (press(screen, {"SKIP"}, SKIP, Match::WHOLE, 2000)){
                known_since = m_host.now();
                break;
            }
            if (m_host.now() - known_since > (place == Place::LOADING ? 300 : 90)){
                m_host.keep_picture(screen.picture(), "unknown screen");
                throw GameStopped{
                    fighting || closing
                        ? "The program does not see the end of the battle. Look at the phone, and press Start again."
                        : "The program does not see the page of a stage. Open it (the one with the blue Start button), and press Start again."
                };
            }
            m_host.wait(1500);
            break;
        case Place::AUTO_ERROR:
            throw GameStopped{"Auto Deploy is playing this battle. Finish it on the phone, turn Auto Deploy off, and press Start again."};
        case Place::START:
        case Place::HOME:
        case Place::QUICK_MENU:
        case Place::RECRUIT:
        case Place::TAGS:
            m_host.keep_picture(screen.picture(), "not a stage");
            throw GameStopped{QString("The game shows %1. Open the page of the stage (the one with the blue Start button), and press Start again.").arg(place_name(place))};
        }
    }
}


}
}
}
