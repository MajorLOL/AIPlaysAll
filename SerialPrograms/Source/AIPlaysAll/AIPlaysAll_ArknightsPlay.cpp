/*  AIPlaysAll Arknights: how the program plays it
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <set>
#include <QRegularExpression>
#include "AIPlaysAll_ArknightsRecruit.h"
#include "AIPlaysAll_ArknightsPlay.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace PhoneGame;


const char* const PACKAGE = "com.YoStarEN.Arknights";


QPoint from_middle(const Screen& screen, double x, double y){
    return QPoint(
        std::clamp((int)std::lround(screen.width() / 2. + x * screen.height()), 0, std::max(0, screen.width() - 1)),
        std::clamp((int)std::lround(y * screen.height()), 0, std::max(0, screen.height() - 1))
    );
}
QPoint from_right(const Screen& screen, double x, double y){
    return QPoint(
        std::clamp((int)std::lround(screen.width() - x * screen.height()), 0, std::max(0, screen.width() - 1)),
        std::clamp((int)std::lround(y * screen.height()), 0, std::max(0, screen.height() - 1))
    );
}


namespace{


//  ---- Where things are

//  The buttons at the bottom right of a stage's page, and Auto Deploy above them.
const Area START_BUTTON{0.78, 0.86, 1, 1};
const Area AUTO_DEPLOY{0.55, 0.70, 1, 0.92};
//  The tall MISSION START at the right of the squad.
const Area MISSION_START{0.68, 0.42, 1, 0.88};
//  Sanity at the top right, its cost under the Start button.
const Area SANITY_LEFT{0.72, 0, 1, 0.14};
const Area SANITY_COST{0.84, 0.93, 1, 1};
//  How many battles one start plays, left of Auto Deploy.
const Area IN_A_ROW{0.76, 0.79, 0.88, 0.89};
//  OPERATION COMPLETE at the left, at the top or at the bottom.
const Area RESULT{0, 0.05, 0.55, 1};
const Area TOP_BAR{0, 0, 1, 0.13};
const Area TAGS_AREA{0.15, 0.46, 0.70, 0.72};
const Area HOURS_AREA{0.22, 0.24, 0.72, 0.41};
const Area PERMITS{0.15, 0.86, 0.60, 1};
const Area UNIT_LIMIT{0.8, 0.6, 1, 0.9};
const Area NOTIFICATIONS{0, 0.80, 1, 1};

//  ---- The windows

const QStringList YES{"Confirm", "OK", "Yes"};
const QStringList NO{"Cancel", "No"};

std::vector<Window> windows(bool download){
    std::vector<Window> ret{
        //  What only the player can do.
        {{"This account is banned"}, Answer::STOP, "The game says that this account is banned."},
        {{"enter your login information"}, Answer::STOP, "The game wants you to sign in again. Do that on the phone, and press Start again."},
        {{"New client version detected"}, Answer::STOP, "There is a new version of the game. Update it in the Play Store, and press Start again."},
        {{"client version is out of date"}, Answer::STOP, "The game is out of date. Update it in the Play Store, and press Start again."},
        {{"server has not yet opened"}, Answer::STOP, "The game's server is closed for maintenance. Try again later."},
        {{"not enough storage"}, Answer::STOP, "The phone has no room for the game's data. Make room, and press Start again."},
        {{"Download the complete resource package"}, Answer::STOP, "The game asks which of its data to download. Choose it on the phone, and press Start again."},

        //  Its data.
        download
            ? Window{{"New resource pack detected"}, Answer::YES, "The game downloads its new data."}
            : Window{{"New resource pack detected"}, Answer::STOP, "The game wants to download its new data. Let it do that on the phone, or allow it in the options."},
        {{"download missing assets"}, Answer::NO, "The game asks to download missing files: not now.", "Not Now"},
        {{"Please restart the game"}, Answer::YES, "The game has new data and starts again."},

        //  The network.
        {{"Unstable signal"}, Answer::YES, "The game lost its connection: trying again."},
        {{"Network request expired"}, Answer::YES, "The game lost its connection: trying again."},
        {{"Network request failed"}, Answer::YES, "The game lost its connection: trying again."},
        {{"Data transmission to neural network"}, Answer::YES, "The game lost its connection: trying again."},
        {{"record cannot be synchronized"}, Answer::YES, "The result of the battle did not reach the game's server: trying again."},
        {{"Battle record submission failed"}, Answer::YES, "The result of the battle did not reach the game's server."},
        {{"Connection to neural network lost"}, Answer::YES, "The game lost its connection: signing in again."},
        {{"Disconnected from neural network"}, Answer::YES, "The game lost its connection: signing in again."},
        {{"login data has expired"}, Answer::YES, "The game signs in again."},
        {{"Verification expired"}, Answer::YES, "The game signs in again."},
        {{"Unknown error", "log in again"}, Answer::YES, "The game signs in again."},
        {{"Data synchronization failed"}, Answer::YES, "The game signs in again."},
        {{"Data update failed"}, Answer::YES, "The game signs in again."},
        {{"Returning to the login interface"}, Answer::YES, "The game goes back to its login screen."},
        {{"The date has changed"}, Answer::YES, "A new day in the game."},
        {{"Unable to synchronize record"}, Answer::YES, "The result of the battle did not reach the game's server."},
        {{"Unable to download update"}, Answer::YES, "The download of the new data broke off: trying again."},
        {{"Update downloading failed"}, Answer::YES, "The download of the new data broke off: trying again."},
        {{"Update failed after multiple"}, Answer::YES, "The download of the new data broke off: trying again."},
        {{"check your network and try again"}, Answer::YES, "The game lost its connection: trying again."},
        {{"Please log in again"}, Answer::YES, "The game signs in again."},

        //  (After the network: a window over the page of a download can leave the words of that page readable.)
        {{"Downloading update"}, Answer::WAIT, "The game downloads its new data: waiting."},
        {{"Decompressing files"}, Answer::WAIT, "The game unpacks its new data: waiting."},
        {{"Checking resource integrity"}, Answer::WAIT, "The game checks its data: waiting."},

        //  Questions on the way.
        {{"Are you sure you want to exit"}, Answer::NO, "The game asks whether to close it: no."},
        {{"take over the battle"}, Answer::NO, "The game asks whether to take over the battle: no."},
        {{"you want to take control"}, Answer::NO, "The game asks whether to take over the battle: no."},
        {{"Stopping recruitment now"}, Answer::NO, "The game asks whether to stop a recruitment: no."},
        {{"enough Sanity for the operation"}, Answer::NO, "Not enough Sanity."},
        {{"skip the story"}, Answer::YES, "A story is skipped."},
        {{"Leave the Base"}, Answer::YES, "Leaving the Base."},
        {{"Return to your Base"}, Answer::YES, "Leaving a friend's Base."},
        {{"Return to the friend interface"}, Answer::YES, "Leaving a friend's Base."},

        //  What the game gives.
        {{"Resource Gained"}, Answer::TAP, "The game shows what was collected."},
        {{"Maximum Sanity increased"}, Answer::TAP, "Level up."},
        {{"Daily Supply"}, Answer::BACK, "The daily sign-in."},
        {{"Cumulative Sign-In"}, Answer::BACK, "The sign-in of an event."},
    };
    return ret;
}

//  The home screen's own words, and those of the strip under the house (which has nearly the same).
const QStringList HOME_WORDS{"Terminal", "Squads", "Operator", "Store", "Recruit", "Headhunt", "Missions", "Base", "Depot", "Friends"};

int how_many(const Screen& screen, const QStringList& words){
    return (int)std::count_if(words.begin(), words.end(), [&](const QString& word){ return screen.has(word); });
}

bool is_recruit(const Screen& screen){
    return screen.find_any({"Recruit Now", "Recruit Immediately", "Expedite", "Hire"}).has_value();
}


}   //  namespace


const char* place_name(Place place){
    switch (place){
    case Place::UNKNOWN:        return "a screen that the program does not know";
    case Place::LOADING:        return "a loading screen";
    case Place::START:          return "the start screen";
    case Place::HOME:           return "the home screen";
    case Place::QUICK_MENU:     return "the menu at the top";
    case Place::STAGE:          return "the page of a stage";
    case Place::CONFIRM_SQUAD:  return "the squad of an Annihilation";
    case Place::SQUAD:          return "the squad";
    case Place::BATTLE:         return "a battle";
    case Place::AUTO_ERROR:     return "an error of Auto Deploy";
    case Place::RESULTS:        return "the results of a battle";
    case Place::FAILED:         return "a lost battle";
    case Place::SANITY:         return "the window to restore Sanity";
    case Place::RECRUIT:        return "Recruit";
    case Place::TAGS:           return "the tags of a recruitment";
    }
    return "";
}

Place place_of(const Screen& screen){
    if (screen.says("Restore with potions") || screen.says("Restore with Originite")){
        return Place::SANITY;
    }
    if (screen.says("Requesting manual takeover") || screen.says("Auto Deploy has made a mistake") || screen.says("Auto Deploy error")){
        return Place::AUTO_ERROR;
    }
    if (screen.says("Job Tags") || screen.has("Recruitment Time")){
        return Place::TAGS;
    }
    if (screen.says("MISSION FAILED", RESULT)){
        return Place::FAILED;
    }
    if (screen.says("OPERATION COMPLETE", RESULT) || screen.says("MISSION RESULTS", RESULT) || screen.says("MISSION ACCOMPLISHED", RESULT)
        || (screen.says("Enemies Defeated") && screen.says("Orundum Earned"))
    ){
        return Place::RESULTS;
    }
    if (screen.says("transferring command authorization") || screen.says("Unit Limit", UNIT_LIMIT)
        || screen.says("times in progress") || screen.says("Auto Operation in progress")
    ){
        return Place::BATTLE;
    }
    if (screen.find_any({"START", "MISSION START"}, MISSION_START)){
        return Place::SQUAD;
    }
    if (screen.has("Start", START_BUTTON) && !screen.has("Start", Area{0.35, 0.6, 0.65, 1})){
        return Place::STAGE;
    }
    if (screen.has("Confirm", START_BUTTON) && screen.says("Squad")){
        return Place::CONFIRM_SQUAD;
    }
    if (is_recruit(screen)){
        return Place::RECRUIT;
    }
    if (how_many(screen, HOME_WORDS) >= 4){
        return screen.has("Home") && screen.has("Archives") ? Place::QUICK_MENU : Place::HOME;
    }
    if (screen.has("START", Area{0.35, 0.6, 0.65, 1})){
        return Place::START;
    }
    static const std::vector<const char*> LOADING{
        "Connecting to the neural network", "Releasing neurotransmitter", "Acquiring update", "Loading network configuration",
        "Currently organizing", "Starting synchronization", "Loading",
    };
    if (std::any_of(LOADING.begin(), LOADING.end(), [&](const char* words){ return screen.says(words); })){
        return Place::LOADING;
    }
    return Place::UNKNOWN;
}


bool potions_are_open(const Screen& screen){
    //  "Do you want to consume these potions for a total of 60 Sanity?", and its tick does that at once. The other half says "Spend
    //  1 Originite Prime to recover 135 Sanity? (... times remaining today)" in the same place, with the same tick.
    return screen.says("consume these potions")
        && !screen.says("Spend") && !screen.says("to recover") && !screen.says("times remaining");
}

bool base_is_open(const Screen& screen){
    return screen.find_any({"NOTIFICATION", "Backlog", "Building Mode"}, Area{0, 0, 1, 0.35}, Match::PART).has_value()
        || (screen.has("Overview", Area{0, 0, 0.5, 0.35}) && place_of(screen) == Place::UNKNOWN);
}

std::optional<int> question_buttons(const QImage& picture){
    const int width = picture.width();
    const int height = picture.height();
    if (width < 100 || height < 100){
        return std::nullopt;
    }
    //  At both ends of the band there is no text and no button: light there, and then dark or red.
    const auto light = [&](int y){
        return lightness(picture, QRect(width / 50, y, width / 12, 1)) >= 0.6
            && lightness(picture, QRect(width - width / 50 - width / 12, y, width / 12, 1)) >= 0.6;
    };
    const auto dark = [&](int y){
        return lightness(picture, QRect(width / 50, y, width / 12, 1)) < 0.5
            && lightness(picture, QRect(width - width / 50 - width / 12, y, width / 12, 1)) < 0.5;
    };
    int band = 0;
    for (int y = height / 10; y < height * 9 / 10; y++){
        if (light(y)){
            band++;
            continue;
        }
        if (band >= height / 6 && dark(y + height / 100) && dark(y + height / 20)){
            return y + (int)std::lround(0.054 * height);
        }
        band = 0;
    }
    return std::nullopt;
}

std::vector<TagOnScreen> tags_on_screen(const Screen& screen){
    std::vector<TagOnScreen> ret;
    std::set<std::string> known;
    for (const TextLine& line : screen.lines_in(TAGS_AREA)){
        const std::optional<std::string> tag = recruit_tag_of(line.text);
        if (tag && known.insert(*tag).second){
            Found place;
            place.text = line.text;
            place.box = line.box;
            ret.push_back(TagOnScreen{*tag, place});
        }
    }
    return ret;
}

std::optional<int> recruit_hours(const Screen& screen){
    //  "09 : 00 : 00" in one line or in three; the leftmost two digits are the hours.
    std::vector<TextLine> lines = screen.lines_in(HOURS_AREA);
    std::stable_sort(lines.begin(), lines.end(), [](const TextLine& a, const TextLine& b){ return a.box.left() < b.box.left(); });
    static const QRegularExpression digits("^\\D*([0-9OoIl]{2})(\\D|$)");
    for (const TextLine& line : lines){
        const QRegularExpressionMatch m = digits.match(line.text);
        if (!m.hasMatch()){
            continue;
        }
        QString number = m.captured(1);
        number.replace(QRegularExpression("[Oo]"), "0").replace(QRegularExpression("[Il]"), "1");
        const int hours = number.toInt();
        if (hours >= 1 && hours <= 9){
            return hours;
        }
    }
    return std::nullopt;
}

std::optional<int> recruit_permits(const Screen& screen){
    //  Under the picture at the lower left: "316/1", what there is and what one recruitment takes.
    for (const TextLine& line : screen.lines_in(PERMITS)){
        const std::optional<std::pair<int, int>> fraction = read_fraction(line.text);
        if (fraction && fraction->second == 1){
            return fraction->first;
        }
    }
    return std::nullopt;
}

std::optional<int> sanity_left(const Screen& screen){
    const std::optional<std::pair<int, int>> fraction = screen.fraction_in(SANITY_LEFT);
    //  (More than the maximum is possible, after a potion or a level.)
    if (!fraction || fraction->second < 80 || fraction->second > 999 || fraction->first > 9999){
        return std::nullopt;
    }
    return fraction->first;
}

std::optional<int> sanity_cost(const Screen& screen){
    static const QRegularExpression cost("^\\W*([0-9]{1,3})$");
    //  (The one farthest to the right: on a wide phone the -1 under Practice is in the area too.)
    std::optional<int> ret;
    int right = -1;
    for (const TextLine& line : screen.lines_in(SANITY_COST)){
        const QRegularExpressionMatch m = cost.match(line.text.trimmed());
        if (m.hasMatch() && m.captured(1).toInt() > 0 && line.box.center().x() > right){
            right = line.box.center().x();
            ret = m.captured(1).toInt();
        }
    }
    return ret;
}

int battles_a_start(const Screen& screen){
    //  (Not every number: the map beside it has stages with names like EG-4.)
    static const QRegularExpression times("^[\\sxX\\x{00D7}]{0,3}([0-9]{1,2})$");
    if (!screen.has("Auto Deploy", AUTO_DEPLOY, Match::PART)){
        return 1;
    }
    for (const TextLine& line : screen.lines_in(IN_A_ROW)){
        const QRegularExpressionMatch m = times.match(line.text.trimmed());
        if (m.hasMatch() && m.captured(1).toInt() > 1){
            return m.captured(1).toInt();
        }
    }
    return 1;
}


//  ---- The player

ArknightsPlayer::ArknightsPlayer(Host& host, PlayOptions options)
    : Player(host, windows(options.download), YES, NO)
    , m_options(std::move(options))
{}

void ArknightsPlayer::happened(Event event){
    if (m_options.happened){
        m_options.happened(event);
    }
}

bool ArknightsPlayer::costs_money(const Screen& screen) const{
    static const std::vector<const char*> PAYS{
        "Pay with", "Confirm purchase", "want to purchase", "Google Play", "Buy the Outfit", "Exchange Originium",
    };
    if (std::any_of(PAYS.begin(), PAYS.end(), [&](const char* words){ return screen.says(words); })){
        return true;
    }
    return screen.says("Spend") && (screen.says("Originite") || screen.says("Orundum") || screen.says("Originium"));
}

bool ArknightsPlayer::agree(const Screen& screen){
    if (Player::agree(screen)){
        return true;
    }
    const std::optional<int> row = question_buttons(screen.picture());
    if (!row){
        return false;
    }
    m_host.tap(QPoint(screen.width() * 2 / 3, *row));
    m_host.wait(1200);
    return true;
}

bool ArknightsPlayer::answer_own(const Screen& screen){
    //  A question that costs something, wherever it comes from: no. (The window to restore Sanity is a place of its own.)
    if (!costs_money(screen) || place_of(screen) == Place::SANITY || (!screen.find_any(NO) && !question_buttons(screen.picture()))){
        return false;
    }
    say("The game asks to spend something: the answer is no.", COLOR_ORANGE);
    return decline(screen);
}

void ArknightsPlayer::start(){
    say("Starting Arknights.");
    m_host.start_app(PACKAGE);
    m_host.wait(3000);
    go_home(900);
}

void ArknightsPlayer::go_home(double seconds){
    //  (Without the time that a download takes.)
    const double end = m_host.now() - waited() + seconds;
    int backs = 0;
    bool leaving = false;
    while (m_host.now() - waited() < end){
        const Screen screen = look();
        const Place place = place_of(screen);
        if (leaving && place != Place::AUTO_ERROR && screen.says("Abandon operation")){
            agree(screen);
            m_host.wait(3000);
            continue;
        }
        switch (place){
        case Place::HOME:
            return;
        case Place::START:
            press(screen, {"START"}, Area{0.35, 0.6, 0.65, 1}, Match::WHOLE, 4000);
            break;
        case Place::QUICK_MENU:
            press(screen, {"Home"}, Area(), Match::WHOLE, 4000);
            break;
        case Place::AUTO_ERROR:
            //  Auto Deploy went wrong, and the game asks what now: out of the battle, which gives the Sanity back.
            if (press(screen, {"Retreat"}, Area(), Match::WHOLE, 4000)){
                leaving = true;
                break;
            }
            [[fallthrough]];
        case Place::BATTLE:
            throw GameStopped{"The game is in the middle of a battle. Finish or leave it on the phone, and press Start again."};
        case Place::LOADING:
            m_host.wait(3000);
            break;
        case Place::FAILED:
            m_host.tap(screen.at(0.5, 0.5));
            m_host.wait(3000);
            break;
        case Place::SQUAD:
        case Place::STAGE:
        case Place::CONFIRM_SQUAD:
        case Place::RESULTS:
        case Place::SANITY:
        case Place::RECRUIT:
        case Place::TAGS:
            m_host.back();
            m_host.wait(2500);
            break;
        case Place::UNKNOWN:
            //  The start of the game has pictures without words and films: those pass by themselves. Then BACK, which
            //  also closes the news and the sign-in of an event.
            if (++backs % 3 == 0){
                m_host.back();
            }
            m_host.wait(2500);
            break;
        }
    }
    m_host.keep_picture(m_host.picture(), "no home screen");
    throw GameStopped{"The program did not reach the game's home screen. Open the home screen on the phone yourself, and press Start again."};
}

Screen ArknightsPlayer::open(const QString& word, double seconds, const std::function<bool(const Screen&)>& seen, const QString& what){
    go_home();
    for (int i = 0; i < 3; i++){
        const Screen home = look();
        if (place_of(home) != Place::HOME){
            go_home();
            continue;
        }
        if (!press(home, {word}, Area(), Match::WHOLE, 2500)){
            continue;
        }
        if (std::optional<Screen> there = look_for(seconds / 3, seen)){
            return *there;
        }
    }
    throw PartFailed{what + " did not open."};
}


//  ---- The battles

bool ArknightsPlayer::take_potion(const Screen& screen){
    //  The round tick has no words. Only when the window is gone was a potion taken.
    m_host.tap(from_middle(screen, 0.62, 0.80));
    m_host.wait(3000);
    return look_for(15, [](const Screen& after){ return place_of(after) != Place::SANITY; }).has_value();
}

int ArknightsPlayer::repeat_stage(const StageOptions& options){
    int won = 0;
    int potions = 0;
    int potion_tries = 0;
    //  Battles in a row whose result was not seen, and looks in a row at a question that the program does not know.
    int unseen = 0;
    int unknown_questions = 0;
    //  How often something was started since the last battle that was seen.
    int starts = 0;
    //  Auto Deploy was off on the last look at the squad, and how often it was turned on.
    bool auto_off = false;
    int turned_on = 0;
    //  What the last start left of the Sanity: it only grows until the next one.
    int at_least = 0;
    //  Why there is Sanity left when it is not enough for a start.
    QString left_over;
    //  A battle that was started and has no result yet, and one whose result is counted while its page is still there.
    bool fighting = false;
    bool counted = false;
    double battle_since = 0;
    //  Auto Deploy that went wrong: how often, whether this time is counted, and whether the program itself leaves the battle.
    int mistakes = 0;
    bool noted = false;
    bool leaving = false;
    int closed = 0;
    //  When there was last a screen that belongs here, and how many looks in a row showed another part of the game.
    double known_since = m_host.now();
    bool loading = false;
    int elsewhere = 0;

    const auto why_left = [](const Screen& page) -> QString{
        const std::optional<int> left = sanity_left(page);
        const std::optional<int> cost = sanity_cost(page);
        const int row = battles_a_start(page);
        if (!left || !cost || row <= 1 || *left >= *cost || *left < *cost / row){
            return QString();
        }
        return QString("The game is set to %1 battles a start. Set it to 1 on the stage's page to use the rest of the Sanity too.").arg(row);
    };
    const auto begin = [&]{
        fighting = true;
        counted = false;
        noted = false;
        leaving = false;
        battle_since = m_host.now();
    };
    const auto too_often = [&](const Screen& screen, const char* why){
        //  (One battle takes two of them, two more when Auto Deploy has to be turned on, and one for a potion.)
        if (++starts > 8){
            m_host.keep_picture(screen.picture(), "the battle does not start");
            throw GameStopped{why};
        }
    };
    for (;;){
        const Screen screen = look();
        const Place place = place_of(screen);
        const double now = m_host.now();
        if (leaving && place != Place::AUTO_ERROR && screen.says("Abandon operation")){
            agree(screen);
            m_host.wait(3000);
            continue;
        }
        switch (place){
        case Place::STAGE:
        case Place::CONFIRM_SQUAD:
        case Place::SQUAD:
        case Place::BATTLE:
        case Place::RESULTS:
        case Place::FAILED:
        case Place::AUTO_ERROR:
        case Place::SANITY:
            known_since = now;
            loading = false;
            elsewhere = 0;
            unknown_questions = 0;
            break;
        case Place::LOADING:
            loading = true;
            break;
        default:
            break;
        }
        //  (Also while it is recognised: a battle can stand still, on its pause or because the picture does.)
        if ((fighting || leaving) && !counted && place != Place::STAGE && place != Place::RESULTS && now - battle_since > options.seconds_a_battle){
            m_host.keep_picture(screen.picture(), "the battle does not end");
            throw GameStopped{"The battle does not end. Look at the phone, and press Start again."};
        }
        switch (place){
        case Place::STAGE:{
            //  The page with the results stays until it is touched. Without it the battle did not count: its record did not reach
            //  the game's server, for one. (One that is back within half a minute was refused by the game.)
            if (fighting && !counted && now - battle_since > 30){
                say("The battle ended without a result: it is not counted.", COLOR_ORANGE);
                if (++unseen > 2){
                    m_host.keep_picture(screen.picture(), "no result");
                    throw GameStopped{QString("Three battles in a row ended without a result (%1 were won). Look at the phone, and press Start again.").arg(won)};
                }
            }
            if (mistakes > 2){
                throw GameStopped{"Auto Deploy went wrong three times on this stage. Record a better run for it, and press Start again."};
            }
            fighting = false;
            leaving = false;
            counted = false;
            closed = 0;
            if (options.times > 0 && won >= options.times){
                say(QString("Done: %1 battles.").arg(won), COLOR_BLUE);
                return won;
            }
            Screen page = screen;
            std::optional<int> left = sanity_left(page);
            std::optional<int> cost = sanity_cost(page);
            //  A digit that is not read (71/210 for 171/210) would end it here. So the number is held to what the last start left
            //  and to a second look. When it does not fit, Start is touched, and the game itself says whether there is enough.
            if (left && cost && *left < *cost && *left >= at_least && potions >= options.potions){
                m_host.wait(1500);
                page = look();
                if (place_of(page) != Place::STAGE){
                    break;
                }
                const std::optional<int> left_again = sanity_left(page);
                const std::optional<int> cost_again = sanity_cost(page);
                const bool same = left_again == left && cost_again == cost;
                left = left_again;
                cost = cost_again;
                if (same){
                    say(QString("The Sanity is used up (%1 left, the stage takes %2).").arg(*left).arg(*cost), COLOR_BLUE);
                    const QString why = why_left(page);
                    if (!why.isEmpty()){
                        say(why, COLOR_ORANGE);
                    }
                    return won;
                }
            }
            left_over = why_left(page);
            if (!page.has("Auto Deploy", AUTO_DEPLOY, Match::PART) && !page.says("Annihilation")){
                m_host.keep_picture(page.picture(), "no Auto Deploy");
                throw GameStopped{"This stage has no Auto Deploy. Clear it once with 3 stars and without a support unit, and press Start again."};
            }
            if (auto_off){
                if (++turned_on > 2 || !press(page, {"Auto Deploy"}, AUTO_DEPLOY, Match::PART, 1500)){
                    m_host.keep_picture(page.picture(), "Auto Deploy is off");
                    throw GameStopped{"Auto Deploy does not turn on for this stage. Clear it once with 3 stars and without a support unit, and press Start again."};
                }
                say("Auto Deploy is turned on.");
                auto_off = false;
                //  (Look again: with it a start can play several battles, and takes the Sanity of all of them.)
                at_least = 0;
                break;
            }
            too_often(page, "The stage does not start. Look at the phone, and press Start again.");
            if (left && cost){
                say(QString("Battle %1: %2 Sanity left, the stage takes %3.").arg(won + 1).arg(std::max(*left, at_least)).arg(*cost));
            }else{
                say(QString("Battle %1.").arg(won + 1));
            }
            at_least = cost ? std::max(0, std::max(left.value_or(0), at_least) - *cost) : 0;
            press(look(), {"Start"}, START_BUTTON, Match::WHOLE, 3000);
            break;
        }
        case Place::CONFIRM_SQUAD:
        case Place::SQUAD:
            //  With Auto Deploy the squad's page says that it cannot be changed. Without it the battle would go on by itself, and be lost.
            if (!screen.says("cannot be changed") && !wait_for(m_host, 3, [](const Screen& again){ return again.says("cannot be changed"); })){
                auto_off = true;
                m_host.back();
                m_host.wait(2500);
                break;
            }
            turned_on = 0;
            too_often(screen, "The battle does not start. Look at the phone, and press Start again.");
            if (place == Place::CONFIRM_SQUAD){
                press(screen, {"Confirm"}, START_BUTTON, Match::WHOLE, 4000);
            }else{
                press(screen, {"START", "MISSION START"}, MISSION_START, Match::WHOLE, 5000);
            }
            begin();
            break;
        case Place::BATTLE:
            //  Nothing is touched during a battle: a touch would take it over.
            if (!fighting && !leaving){
                begin();
            }
            starts = 0;
            happened(Event::STILL_BUSY);
            m_host.wait(8000);
            break;
        case Place::RESULTS:
            if (!counted){
                fighting = true;
                counted = true;
                leaving = false;
                won++;
                starts = 0;
                unseen = 0;
                happened(Event::BATTLE_WON);
                //  What was found still flies in.
                m_host.wait(3000);
            }else if (++closed > 20){
                m_host.keep_picture(screen.picture(), "the results stay");
                throw GameStopped{"The results of the battle do not go away. Look at the phone, and press Start again."};
            }
            m_host.back();
            //  (Not a second time while they fade: that would leave the stage too.)
            wait_for(m_host, 5, [](const Screen& after){ return place_of(after) != Place::RESULTS; });
            m_host.wait(1000);
            break;
        case Place::FAILED:
            m_host.tap(screen.at(0.5, 0.5));
            m_host.wait(3000);
            if (!leaving){
                happened(Event::BATTLE_LOST);
                m_host.keep_picture(screen.picture(), "lost battle");
                throw GameStopped{"The battle was lost: Auto Deploy does not get through this stage. Record a better run for it, and press Start again."};
            }
            //  The battle that the program left itself ends like this too.
            if (++closed > 20){
                m_host.keep_picture(screen.picture(), "the results stay");
                throw GameStopped{"The results of the battle do not go away. Look at the phone, and press Start again."};
            }
            break;
        case Place::AUTO_ERROR:
            if (!fighting && !leaving){
                begin();
            }
            starts = 0;
            //  (Yes would settle for two stars. Without a button it is a line in a battle that goes on, and has its own end.)
            if (!press(screen, {"Retreat"}, Area(), Match::WHOLE, 4000)){
                m_host.wait(3000);
                break;
            }
            if (!noted){
                noted = true;
                mistakes++;
                happened(Event::BATTLE_LOST);
                m_host.keep_picture(screen.picture(), "Auto Deploy error");
                say("Auto Deploy went wrong: leaving the battle, which gives the Sanity back.", COLOR_ORANGE);
            }
            fighting = false;
            leaving = true;
            break;
        case Place::SANITY:
            if (potions < options.potions && potions_are_open(screen) && potion_tries < 2){
                potion_tries++;
                if (take_potion(screen)){
                    potion_tries = 0;
                    potions++;
                    starts = 0;
                    say(QString("Took a Sanity potion (%1 of at most %2).").arg(potions).arg(options.potions));
                    happened(Event::POTION);
                }
                break;
            }
            m_host.back();
            m_host.wait(1500);
            say(options.potions > 0 ? "The Sanity is used up, and the potions that may be used too." : "The Sanity is used up.", COLOR_BLUE);
            if (!left_over.isEmpty()){
                say(left_over, COLOR_ORANGE);
            }
            return won;
        case Place::LOADING:
        case Place::UNKNOWN:
            //  A battle has long parts without a word: its own time limit is above. Else a page of the game that does not
            //  come is given up on.
            if ((!fighting || counted) && now - known_since > (loading ? 300 : 60)){
                m_host.keep_picture(screen.picture(), "unknown screen");
                throw GameStopped{"The program does not see the page of a stage. Open the one to repeat (with the blue Start button), and press Start again."};
            }
            //  A question that is not in the list would wait for the end of a battle that is not there any more.
            if (fighting && !counted && (question_buttons(screen.picture()) || (screen.find_any(YES) && screen.find_any(NO)))){
                if (++unknown_questions >= 5){
                    m_host.keep_picture(screen.picture(), "a question");
                    throw GameStopped{QString("The game asks something that the program does not know. Answer it on the phone, and press Start again. It says: %1").arg(screen.text_in(Area{0.05, 0.2, 0.95, 0.75}))};
                }
            }else{
                unknown_questions = 0;
            }
            m_host.wait(fighting && !counted && place == Place::UNKNOWN ? 8000 : 2000);
            break;
        case Place::START:
        case Place::HOME:
        case Place::QUICK_MENU:
        case Place::RECRUIT:
        case Place::TAGS:
            if (!fighting && !leaving){
                throw GameStopped{QString("The game shows %1. Open the page of the stage to repeat (the one with the blue Start button), and press Start again.").arg(place_name(place))};
            }
            //  A lost connection or a new day takes the game out of a battle.
            if (++elsewhere >= 3){
                m_host.keep_picture(screen.picture(), "the battle is gone");
                throw GameStopped{QString("The game left the battle, and shows %1. %2 battles were won. Open the page of the stage again, and press Start.").arg(place_name(place)).arg(won)};
            }
            m_host.wait(3000);
            break;
        }
    }
}


//  ---- Recruit

bool ArknightsPlayer::hire(){
    //  A bag that opens, the operator and what they say: SKIP, then taps until the four slots are back.
    bool opened = false;
    for (int i = 0; i < 20; i++){
        const Screen screen = look();
        if (place_of(screen) == Place::RECRUIT){
            if (opened){
                happened(Event::HIRED);
                return true;
            }
            if (i >= 4){
                return false;       //  (the touch did nothing)
            }
            m_host.wait(1500);
            continue;
        }
        opened = true;
        if (!press(screen, {"SKIP"}, Area(), Match::WHOLE, 2500)){
            m_host.tap(screen.at(0.5, 0.5));
            m_host.wait(2000);
        }
    }
    throw PartFailed{"The program did not come back from the new operator."};
}

std::optional<int> ArknightsPlayer::hours_on(const Screen& page){
    const std::optional<int> hours = recruit_hours(page);
    if (hours){
        return hours;
    }
    const QRect part(page.at(HOURS_AREA.left, HOURS_AREA.top), page.at(HOURS_AREA.right, HOURS_AREA.bottom));
    std::vector<TextLine> lines = m_host.read(page.picture().copy(part));
    for (TextLine& line : lines){
        line.box.translate(part.topLeft());
    }
    return recruit_hours(Screen(page.picture(), std::move(lines)));
}

ArknightsPlayer::Slot ArknightsPlayer::fill_slot(const RecruitOptions& options){
    const auto names_on = [](const Screen& screen){
        std::vector<std::string> names;
        if (place_of(screen) == Place::TAGS){
            for (const TagOnScreen& one : tags_on_screen(screen)){
                names.push_back(one.tag);
            }
        }
        //  (Two tags in a row may be read a pixel higher or lower the next time.)
        std::sort(names.begin(), names.end());
        return names;
    };
    const auto leave = [&]{
        m_host.back();
        m_host.wait(2000);
    };
    bool refresh = options.refresh;
    int refreshed = 0;
    for (;;){
        //  All five tags, or not at all: one that was missed could be the rare one.
        std::optional<Screen> page = look_for(12, [&](const Screen& screen){ return names_on(screen).size() == 5; });
        if (!page){
            throw PartFailed{"The five tags of the recruitment could not be read."};
        }
        const std::vector<TagOnScreen> tags = tags_on_screen(*page);
        const std::vector<std::string> names = names_on(*page);
        QStringList shown;
        for (const TagOnScreen& one : tags){
            shown << QString::fromStdString(one.tag);
        }
        const bool top = shown.contains("Top Operator");
        const bool senior = shown.contains("Senior Operator");
        if ((top && options.leave_top) || (senior && options.leave_senior)){
            say(QString("Tags: %1. A rare tag: this one is left for you.").arg(shown.join(", ")), COLOR_PURPLE);
            m_host.keep_picture(page->picture(), "a rare tag");
            leave();
            return Slot::LEFT;
        }
        const RecruitChoice choice = best_recruit_choice(names);
        say(QString("Tags: %1. The choice: %2.").arg(shown.join(", "), QString::fromStdString(recruit_choice_text(choice))));
        if (choice.stars <= 3 && refresh && press(*page, {"Tap to Refresh"}, Area(), Match::PART)){
            const std::optional<Screen> question = wait_for(m_host, 6, [](const Screen& screen){ return screen.says("refresh attempt"); });
            if (question && !costs_money(*question) && agree(*question)
                && look_for(20, [&](const Screen& screen){
                    const std::vector<std::string> now = names_on(screen);
                    return now.size() == 5 && now != names;
                })
            ){
                say("New tags.");
                refresh = ++refreshed < 3;
            }else{
                refresh = false;
            }
            //  From the start, with the tags that are there now.
            continue;
        }

        //  Nine hours: one step down from one hour.
        for (int i = 0; hours_on(*page) != 9; i++){
            if (i >= 10 || place_of(*page) != Place::TAGS){
                leave();
                throw PartFailed{"The time of the recruitment did not go to nine hours."};
            }
            m_host.tap(from_middle(*page, -0.261, 0.412));
            m_host.wait(900);
            page = look();
        }
        for (const TagOnScreen& one : tags){
            if (std::find(choice.tags.begin(), choice.tags.end(), one.tag) != choice.tags.end()){
                m_host.tap(one.place);
                m_host.wait(700);
            }
        }
        //  A chosen tag turns blue: are these still the same tags, and were the right ones taken?
        const std::optional<Screen> chosen = look_for(6, [&](const Screen& screen){ return names_on(screen) == names; });
        if (!chosen){
            m_host.keep_picture(m_host.picture(), "tags");
            leave();
            throw PartFailed{"The tags of the recruitment changed, or could not be read again."};
        }
        for (const TagOnScreen& one : tags_on_screen(*chosen)){
            const bool wanted = std::find(choice.tags.begin(), choice.tags.end(), one.tag) != choice.tags.end();
            const bool blue = blueness(chosen->picture(), one.place.box) > 0.25;
            if (wanted != blue){
                m_host.keep_picture(chosen->picture(), "tags");
                leave();
                throw PartFailed{QString("The tag %1 is not as it was asked for.").arg(QString::fromStdString(one.tag))};
            }
        }
        if (recruit_permits(*chosen) == 0){
            say("No Recruitment Permits left.", COLOR_BLUE);
            leave();
            return Slot::NO_PERMIT;
        }
        m_host.tap(from_middle(*chosen, 0.469, 0.808));
        m_host.wait(2500);
        //  (With the answers to a lost connection in between. Tags that stay were not taken.)
        const double confirmed = m_host.now();
        const std::optional<Screen> back = look_for(60, [&](const Screen& screen){
            const Place place = place_of(screen);
            return place == Place::RECRUIT || screen.says("rare tag") || screen.says("Are you sure")
                || (place == Place::TAGS && m_host.now() - confirmed > 15);
        });
        if (!back || place_of(*back) != Place::RECRUIT){
            if (back && place_of(*back) != Place::TAGS){
                decline(*back);
            }
            leave();
            throw PartFailed{"The recruitment did not start."};
        }
        happened(Event::RECRUITED);
        return Slot::STARTED;
    }
}

void ArknightsPlayer::open_recruit(){
    const auto in_recruit = [](const Screen& screen){ return place_of(screen) == Place::RECRUIT; };
    if (!in_recruit(look())){
        open("Recruit", 30, in_recruit, "Recruit");
    }
}

int ArknightsPlayer::recruit(const RecruitOptions& options){
    int started = 0;
    //  Slots that were opened and left as they are, by their place.
    std::vector<QPoint> left_alone;
    int not_hired = 0;
    if (!look_for(20, [](const Screen& screen){ return place_of(screen) == Place::RECRUIT; })){
        throw PartFailed{"Recruit is not open, or none of its slots can be used."};
    }
    for (int turn = 0; turn < 16; turn++){
        const Screen screen = look();
        if (place_of(screen) != Place::RECRUIT){
            m_host.wait(1500);
            continue;
        }
        if (press(screen, {"Hire"}, Area(), Match::WHOLE, 3000)){
            if (hire()){
                say("A recruitment is done.");
                not_hired = 0;
            }else if (++not_hired >= 3){
                throw PartFailed{"A recruitment is done, but Hire does nothing. Look at the phone."};
            }
            continue;
        }
        if (started >= options.most){
            break;
        }
        std::vector<Found> empty = screen.find_all("Recruit Now");
        for (const Found& one : screen.find_all("Recruit Immediately")){
            empty.push_back(one);
        }
        const auto next = std::find_if(empty.begin(), empty.end(), [&](const Found& one){
            return std::none_of(left_alone.begin(), left_alone.end(), [&](const QPoint& point){
                const QPoint away = one.middle() - point;
                return std::abs(away.x()) + std::abs(away.y()) < screen.height() / 10;
            });
        });
        if (next == empty.end()){
            break;
        }
        const QPoint slot = next->middle();
        m_host.tap(*next);
        m_host.wait(2000);
        const Slot filled = fill_slot(options);
        if (filled == Slot::STARTED){
            started++;
        }else if (filled == Slot::LEFT){
            left_alone.push_back(slot);
        }else{
            break;
        }
    }
    say(QString("Recruit: %1 started.").arg(started), COLOR_BLUE);
    return started;
}


//  ---- The daily round

Screen ArknightsPlayer::open_base(){
    open("Base", 90, base_is_open, "The Base");
    m_host.wait(2000);
    return look();
}

void ArknightsPlayer::collect_base(){
    const Screen base = open_base();
    if (!press(base, {"NOTIFICATION", "Backlog"}, Area{0.6, 0, 1, 0.35}, Match::PART, 2000)){
        //  The blue tab with the bell, which has its word painted on.
        m_host.tap(from_right(base, 0.07, 0.125));
        m_host.wait(2000);
    }
    int collected = 0;
    for (int i = 0; i < 9; i++){
        const Screen list = look();
        if (press(list, {"Collect All", "Exchange All"}, Area{0, 0.55, 1, 1}, Match::WHOLE, 2500)){
            collected++;
            continue;
        }
        if (!press(list, {"Collectable", "Orders Acquired", "Trust"}, NOTIFICATIONS, Match::PART, 2000)){
            break;
        }
        collected++;
    }
    say(collected > 0 ? "The Base: collected what was ready." : "The Base: nothing was ready.");
    if (collected > 0){
        happened(Event::COLLECTED);
    }
}

void ArknightsPlayer::visit_friends(){
    const auto next_button = [](const Screen& screen){ return screen.has("Visit Next", Area{0.5, 0.6, 1, 1}, Match::PART); };
    //  The Base of the first friend in the list: a word, or the small house at the right of the row. The game moved that house to
    //  the right when friends got a star; where it is now was the card of the friend. (Farther to the right is what removes one.)
    bool visiting = false;
    for (const double house : {0.48, 0.62}){
        const Screen page = open("Friends", 30, [](const Screen& screen){
            return place_of(screen) != Place::HOME && screen.has("Friends") && (screen.says("Friend Requests") || screen.has("Profile"));
        }, "Friends");
        press(page, {"Friends"}, Area{0, 0.13, 0.3, 0.75}, Match::WHOLE, 2500);
        const Screen list = look();
        if (!press(list, {"Visit"}, Area{0.4, 0.1, 1, 0.5}, Match::WHOLE, 4000)){
            m_host.tap(from_middle(list, house, house < 0.5 ? 0.225 : 0.24));
            m_host.wait(4000);
        }
        const double touched = m_host.now();
        const std::optional<Screen> there = look_for(60, [&](const Screen& screen){
            return next_button(screen) || (m_host.now() - touched > 20 && place_of(screen) != Place::LOADING);
        });
        if (there && next_button(*there)){
            visiting = true;
            break;
        }
    }
    if (!visiting){
        throw PartFailed{"The Base of a friend did not open."};
    }
    int visits = 1;
    while (visits < 10){
        const std::optional<Screen> there = look_for(25, next_button);
        if (!there || there->says("credit limit reached") || there->says("10 times per day")){
            break;
        }
        press(*there, {"Visit Next"}, Area{0.5, 0.6, 1, 1}, Match::PART, 4000);
        visits++;
    }
    say(QString("Visited %1 friends.").arg(visits));
    happened(Event::COLLECTED);
}

void ArknightsPlayer::claim_credits(){
    //  The Store opens on what costs money: only the tab of the credits is touched, and there only the button that claims them.
    const Screen store = open("Store", 30, [](const Screen& screen){
        return place_of(screen) != Place::HOME && screen.has("Credit Store", Area(), Match::PART);
    }, "The Store");
    press(store, {"Credit Store"}, Area(), Match::PART, 2500);
    const std::optional<Screen> credits = look_for(15, [](const Screen& screen){
        return screen.says("Credit Limit") || screen.says("Credit Rules") || screen.says("Rollover Credit") || screen.has("Collected") || screen.has("Claim");
    });
    if (!credits){
        throw PartFailed{"The Credit Store did not open."};
    }
    if (press(*credits, {"Claim"}, Area{0.3, 0, 1, 0.35}, Match::WHOLE, 2500)){
        say("Claimed the credits of today.");
        happened(Event::COLLECTED);
    }else{
        say("The credits of today are already claimed.");
    }
}

void ArknightsPlayer::collect_missions(){
    const auto in_missions = [](const Screen& screen){
        return place_of(screen) != Place::HOME && screen.has("Daily", TOP_BAR, Match::PART) && screen.has("Weekly", TOP_BAR, Match::PART);
    };
    open("Missions", 30, in_missions, "Missions");
    for (const char* tab : {"Daily", "Weekly"}){
        if (!press(look(), {tab}, TOP_BAR, Match::PART, 2000)){
            throw PartFailed{QString("The missions have no tab %1.").arg(tab)};
        }
        int collected = 0;
        while (collected < 4 && press(look(), {"Collect All"}, Area{0.4, 0.1, 1, 0.5}, Match::WHOLE, 2500)){
            collected++;
        }
        if (collected > 0){
            say(QString("%1 missions: collected.").arg(tab));
            happened(Event::COLLECTED);
        }else{
            say(QString("%1 missions: nothing to collect.").arg(tab));
        }
    }
}

void ArknightsPlayer::open_recent_stage(){
    const Screen terminal = open("Terminal", 30, [](const Screen& screen){
        return place_of(screen) != Place::HOME && screen.says("most recent stage");
    }, "The Terminal, or its button \"To the most recent stage\",");
    press(terminal, {"most recent stage"}, Area(), Match::PART, 3000);
    if (!look_for(25, [](const Screen& screen){ return place_of(screen) == Place::STAGE; })){
        throw PartFailed{"The most recent stage did not open."};
    }
}

void ArknightsPlayer::daily_round(const RoundOptions& options, QStringList& missed){
    const auto one = [&](bool wanted, const QString& name, const std::function<void()>& what){
        if (wanted && !part(name, what)){
            missed << name;
        }
    };
    one(options.base, "Base", [&]{ collect_base(); });
    one(options.friends, "Friends", [&]{ visit_friends(); });
    one(options.credits, "Credit Store", [&]{ claim_credits(); });
    one(options.recruit, "Recruit", [&]{
        open_recruit();
        recruit(options.recruitment);
    });
    one(!options.workshop.empty(), "Workshop", [&]{ run_workshop(options.workshop); });
    one(options.stage, "The most recent stage", [&]{
        open_recent_stage();
        try{
            repeat_stage(options.stages);
        }catch (const GameStopped& stopped){
            //  Something with this stage: the rest of the round can still be done.
            throw PartFailed{stopped.why};
        }
    });
    one(options.missions, "Missions", [&]{ collect_missions(); });
    part("Back to the home screen", [&]{ go_home(); });
}


}
}
}
