/*  AIPlaysAll Azur Lane: how the program plays it
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <QRegularExpression>
#include "AIPlaysAll_AzurLanePlay.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace AzurLane{

using namespace PhoneGame;


const char* const PACKAGE = "com.YoStarEN.AzurLane";


namespace{


//  ---- Where things are

const Area TITLE{0, 0, 0.35, 0.1};              //  a page's name, right of the back arrow
const Area BOTTOM_BAR{0, 0.88, 1, 1};           //  of the home screen
const Area SIDE_PANEL{0.15, 0.2, 0.5, 0.75};    //  its buttons
const Area STAGE_BUTTON{0.55, 0.6, 1, 0.9};     //  the start buttons of a stage's windows
const Area QUESTION_BUTTONS{0.2, 0.5, 0.8, 0.9};

//  A place that hangs on the left or on the right edge, in parts of the height.
QPoint from_left(const Screen& screen, double x, double y){
    return QPoint(
        std::clamp((int)std::lround(x * screen.height()), 0, std::max(0, screen.width() - 1)),
        std::clamp((int)std::lround(y * screen.height()), 0, std::max(0, screen.height() - 1))
    );
}
QPoint from_right(const Screen& screen, double x, double y){
    return QPoint(
        std::clamp((int)std::lround(screen.width() - x * screen.height()), 0, std::max(0, screen.width() - 1)),
        std::clamp((int)std::lround(y * screen.height()), 0, std::max(0, screen.height() - 1))
    );
}


//  ---- The windows

const QStringList YES{"Confirm", "OK", "Yes"};
const QStringList NO{"Cancel", "No"};

std::vector<Window> windows(bool download){
    std::vector<Window> ret{
        //  What only the player can do.
        {{"server", "maintenance", "Confirm"}, Answer::STOP, "The game's server is closed for maintenance. Try again later."},
        {{"new version", "store", "Confirm"}, Answer::STOP, "There is a new version of the game. Update it in the Play Store, and press Start again."},
        {{"game is out of date"}, Answer::STOP, "The game is out of date. Start it again on the phone (or update it in the Play Store), and press Start again."},
        {{"account", "suspended"}, Answer::STOP, "The game says that this account is suspended."},
        {{"Morale", "Cancel", "Confirm"}, Answer::STOP, "The ships are tired. Give them rest in the Dorm, or choose another fleet, and press Start again."},
        //  (The end of an Auto-Search says why it ended in words that look alike: that is read where it is shown.)
        {{"don't have enough", "Oil"}, Answer::STOP, "The Oil is used up."},

        //  A sortie gives no Coins when there is no room for more: that is no reason not to go.
        {{"unable to receive Coins as rewards"}, Answer::YES, "There is no room for more Coins: the sortie goes on without them."},

        //  Its data. (Over the phone's own connection that can cost money.)
        {{"not on a Wi-Fi network"}, Answer::STOP, "The phone is not on Wi-Fi, and the game wants to download data. Connect it, and press Start again."},
        {{"game will now close"}, Answer::STOP, "The game has to close and get its data again. Let it do that on the phone, and press Start again."},
        {{"Downloading necessary assets"}, Answer::WAIT, "The game downloads its new data: waiting."},

        //  The network.
        {{"logged in on another device"}, Answer::STOP, "The account is in use on another device."},
        {{"Network connection failed", "Reconnect"}, Answer::YES, "The game lost its connection: trying again."},
        {{"Connection to server lost"}, Answer::YES, "The game lost its connection."},
        {{"Connection lost"}, Answer::YES, "The game lost its connection."},

        //  (A new ship that is locked cannot be retired by accident; it can be unlocked again.)
        {{"want to lock this ship"}, Answer::YES, "A new ship is locked."},

        //  What the game gives.
        {{"Item Found"}, Answer::TAP, "The game shows what was found."},
        {{"Items Found"}, Answer::TAP, "The game shows what was found."},
        {{"Ship Found"}, Answer::TAP, "A new ship."},
        {{"Touch to continue"}, Answer::TAP, "The game waits for a touch."},
        {{"Tap to continue"}, Answer::TAP, "The game waits for a touch."},
        {{"Tap to close"}, Answer::TAP, "The game waits for a touch."},
    };
    for (const char* question : {"Would you like to download", "Proceed with download", "Could not download assets"}){
        ret.push_back(download
            ? Window{{question}, Answer::YES, "The game downloads its new data."}
            : Window{{question}, Answer::STOP, "The game wants to download its new data. Let it do that on the phone, or allow it in the options."}
        );
    }
    return ret;
}

//  The words of the bar at the bottom of the home screen.
const QStringList HOME_WORDS{"SHOP", "DOCK", "DEPOT", "HQ", "LAB", "MISSIONS", "BUILD", "GUILD"};

int how_many(const Screen& screen, const QStringList& words, const Area& area){
    return (int)std::count_if(words.begin(), words.end(), [&](const QString& word){ return screen.has(word, area); });
}

//  "01:35 AM" over the weekday: the clock that comes over a home screen that nobody touches.
bool is_idle_clock(const Screen& screen){
    static const QRegularExpression clock("^\\W*[0-9]{1,2}\\s*:\\s*[0-9]{2}(\\s*[AP]M)?\\W*$", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression day("(MON|TUES|WEDNES|THURS|FRI|SATUR|SUN)DAY", QRegularExpression::CaseInsensitiveOption);
    const auto& lines = screen.lines();
    const Area corner{0.4, 0.6, 1, 1};
    return std::any_of(lines.begin(), lines.end(), [&](const TextLine& line){ return clock.match(line.text).hasMatch(); })
        && day.match(screen.text_in(corner)).hasMatch();
}

//  The page after a battle, with its button at the bottom right. (The pages on which ships are retired have a Confirm there too.)
bool is_battle_result(const Screen& screen){
    return !screen.has("Cancel") && screen.find_any({"Victory", "Defeat", "MVP", "EXP"}, Area(), Match::PART).has_value();
}

//  How different two pictures are, 0 to 1 (a grid of points).
double difference(const QImage& a, const QImage& b){
    if (a.isNull() || a.size() != b.size()){
        return 1;
    }
    double sum = 0;
    int points = 0;
    for (int y = a.height() / 40; y < a.height(); y += std::max(1, a.height() / 20)){
        for (int x = a.width() / 80; x < a.width(); x += std::max(1, a.width() / 40)){
            sum += std::abs(qGray(a.pixel(x, y)) - qGray(b.pixel(x, y))) / 255.;
            points++;
        }
    }
    return points == 0 ? 1 : sum / points;
}


}   //  namespace


const char* place_name(Place place){
    switch (place){
    case Place::UNKNOWN:        return "a screen that the program does not know";
    case Place::LOADING:        return "a loading screen";
    case Place::TITLE:          return "the title screen";
    case Place::IDLE:           return "the clock over the home screen";
    case Place::HOME:           return "the home screen";
    case Place::SORTIES:        return "the choice of sorties";
    case Place::CHAPTER:        return "a chapter";
    case Place::STAGE:          return "the window of a stage";
    case Place::FLEET:          return "the choice of fleets";
    case Place::MAP:            return "the map of a sortie";
    case Place::FORMATION:      return "a formation";
    case Place::SORTIE_DONE:    return "the end of an Auto-Search";
    case Place::DOCK_FULL:      return "a full dock";
    case Place::DOCK:           return "the dock";
    case Place::COMMISSIONS:    return "the commissions";
    case Place::MISSIONS:       return "the missions";
    }
    return "";
}

Place place_of(const Screen& screen){
    if (how_many(screen, {"Sort", "Expand", "Enhance", "Retire"}, QUESTION_BUTTONS) >= 2){
        return Place::DOCK_FULL;
    }
    if (screen.says("Quick Retire") || screen.has("Dock", TITLE) || screen.has("Retire", TITLE)){
        return Place::DOCK;
    }
    if (screen.has("Exit", Area{0, 0.7, 1, 1}) && screen.has("Continue", Area{0, 0.7, 1, 1})){
        return Place::SORTIE_DONE;
    }
    //  (While the ships move or fight, only the switch of Auto-Search stays.)
    if ((screen.has("Retreat", BOTTOM_BAR) && screen.has("Switch", BOTTOM_BAR, Match::PART))
        || (screen.has("Auto-Search", Area{0.85, 0.6, 1, 0.9}) && (screen.says("Airspace", Area{0, 0, 1, 0.25}) || screen.says("Time Limit", Area{0, 0, 0.4, 0.1})))
    ){
        return Place::MAP;
    }
    if (screen.has("GO", STAGE_BUTTON) && how_many(screen, {"Choose", "CLEAR", "ADVICE", "Recommend", "FLEET 1", "FLEET 2"}, Area()) >= 2){
        return Place::FLEET;
    }
    if (screen.find_any({"PROCEED", "IMMEDIATE START", "GO"}, STAGE_BUTTON)
        && (screen.says("Auto-Search") || screen.says("Clearing Mode") || screen.says("Threat") || screen.says("Clear Meter"))
    ){
        return Place::STAGE;
    }
    if (how_many(screen, HOME_WORDS, BOTTOM_BAR) >= 4){
        return Place::HOME;
    }
    if (screen.has("Formation", TITLE)){
        return Place::FORMATION;
    }
    if (screen.has("Commission", TITLE) || screen.has("Commissions", TITLE)){
        return Place::COMMISSIONS;
    }
    if (screen.has("Missions", TITLE)){
        return Place::MISSIONS;
    }
    if ((int)screen.says("DAILY RAIDS") + (int)screen.says("EXERCISES") + (int)screen.says("WAR ARCHIVES") + (int)screen.says("MAIN CAMPAIGN") >= 2){
        return Place::SORTIES;
    }
    if (screen.has("Attack", TITLE)){
        return Place::CHAPTER;
    }
    if (is_idle_clock(screen)){
        return Place::IDLE;
    }
    //  (The title too, while it is busy: a touch does nothing then.)
    if (screen.has("Loading", Area(), Match::PART) || screen.says("Downloading") || screen.says("Connecting") || screen.says("Checking for updates")){
        return Place::LOADING;
    }
    if (screen.has("Log Out", Area{0, 0.2, 0.2, 0.8}) || screen.says("CRIWARE", Area{0.5, 0.8, 1, 1})){
        return Place::TITLE;
    }
    return Place::UNKNOWN;
}


//  ---- The player

AzurLanePlayer::AzurLanePlayer(Host& host, PlayOptions options)
    : Player(host, windows(options.download), YES, NO)
    , m_options(std::move(options))
{}

void AzurLanePlayer::happened(Event event){
    if (m_options.happened){
        m_options.happened(event);
    }
}

bool AzurLanePlayer::costs_money(const Screen& screen) const{
    const Area window{0.1, 0.1, 0.9, 0.95};
    static const std::vector<const char*> PAYS{"Purchase", "Trade License", "Google Play", "top-up"};
    if (std::any_of(PAYS.begin(), PAYS.end(), [&](const char* words){ return screen.says(words, window); })){
        return true;
    }
    return screen.has("Gem", window, Match::PART) || screen.has("Gems", window, Match::PART);
}

bool AzurLanePlayer::answer_own(const Screen& screen){
    //  A message with one button.
    if (press(screen, {"Got it"}, QUESTION_BUTTONS)){
        return true;
    }
    //  A question: Cancel and Confirm next to each other. One that costs something, and one that the program does not
    //  know, is answered with no. (What the program asks for itself it answers where it asks.)
    const std::optional<Found> no = screen.find("Cancel", QUESTION_BUTTONS);
    const std::optional<Found> yes = screen.find("Confirm", QUESTION_BUTTONS);
    if (!no || !yes || std::abs(no->middle().y() - yes->middle().y()) > screen.height() / 20){
        return false;
    }
    const bool costs = costs_money(screen);
    if (!costs){
        for (const Window& window : windows(m_options.download)){
            //  ("Are you sure you want to continue?" is not "Tap to continue".)
            if (window.answer != Answer::TAP && std::all_of(window.words.begin(), window.words.end(), [&](const char* words){ return screen.says(words); })){
                return false;       //  (one of the list, which has its answer)
            }
        }
    }
    const QString question = screen.text_in(Area{0.15, 0.15, 0.85, 0.75});
    if (question != m_unknown_question || m_host.now() - m_unknown_at > 900){
        m_unknown_question = question;
        m_unknown_times = 0;
        say(QString(costs
            ? "The game asks to spend something: the answer is no. It said: %1"
            : "A question that the program does not know: the answer is no. It said: %1"
        ).arg(question), COLOR_ORANGE);
        m_host.keep_picture(screen.picture(), "a question");
    }
    if (++m_unknown_times > 5){
        throw GameStopped{QString("The game keeps asking the same question. Answer it on the phone, and press Start again. It says: %1").arg(question)};
    }
    m_unknown_at = m_host.now();
    m_host.tap(*no);
    m_host.wait(1500);
    if (costs && screen.says("Gems to buy") && screen.has("Oil", Area(), Match::PART)){
        throw PartFailed{"The Oil is used up."};
    }
    return true;
}

void AzurLanePlayer::start(){
    say("Starting Azur Lane.");
    m_host.start_app(PACKAGE);
    m_host.wait(3000);
    m_starting = true;
    go_home(900);
    m_starting = false;
}

void AzurLanePlayer::go_home(double seconds){
    //  (Without the time that a download takes, up to an hour.)
    double end = m_host.now() - waited() + seconds;
    double downloading = 0;
    int unknown = 0;
    int touched = 0;
    int titles = 0;
    int known = 0;
    while (m_host.now() - waited() < end){
        const double from = m_host.now();
        const Screen screen = look();
        const Place place = place_of(screen);
        if (m_starting && (place == Place::UNKNOWN || place == Place::TITLE) && screen.has("Log In")){
            m_host.keep_picture(screen.picture(), "log in");
            throw GameStopped{"The game wants you to sign in. Do that on the phone, and press Start again."};
        }
        switch (place){
        case Place::HOME:
            return;
        case Place::TITLE:
            if (++titles > 25){
                m_host.keep_picture(screen.picture(), "the title stays");
                throw GameStopped{"The game stays on its title screen: its server may be full, or closed for maintenance. Try again later."};
            }
            //  A touch, away from the line with the server and from the buttons at the sides.
            m_host.tap(screen.at(0.5, 0.5));
            m_host.wait(1000);
            //  (A line that is gone after a moment.)
            if (m_host.look().says("Server is under maintenance")){
                throw GameStopped{"The game's server is closed for maintenance. Try again later."};
            }
            m_host.wait(3000);
            break;
        case Place::IDLE:
            m_host.tap(screen.at(0.5, 0.5));
            m_host.wait(2000);
            break;
        case Place::MAP:
            throw GameStopped{"The game is in the middle of a sortie. Finish or leave it on the phone, and press Start again."};
        case Place::DOCK_FULL:
            throw GameStopped{"The dock is full. Make room for new ships, and press Start again."};
        case Place::LOADING:
            m_host.wait(3000);
            if (screen.says("Downloading") && downloading < 3600){
                downloading += m_host.now() - from;
                end += m_host.now() - from;
            }
            break;
        case Place::SORTIE_DONE:
            press(screen, {"Exit"}, Area{0, 0.7, 1, 1}, Match::WHOLE, 3000);
            break;
        case Place::SORTIES:
        case Place::CHAPTER:
        case Place::STAGE:
        case Place::FLEET:
        case Place::FORMATION:
        case Place::DOCK:
        case Place::COMMISSIONS:
        case Place::MISSIONS:
            //  Back, and when that does nothing the house at the top right.
            if (++known % 4 == 0){
                m_host.tap(from_right(screen, 0.09, 0.05));
            }else{
                m_host.back();
            }
            m_host.wait(2000);
            break;
        case Place::UNKNOWN:
            //  What has no words that the program knows (the news, films) passes by itself or goes away with BACK. It may be
            //  a title whose words were not read: a few touches, not more, since it may be another app too.
            unknown++;
            if (m_starting && unknown % 4 == 2 && touched < 6){
                touched++;
                m_host.tap(screen.at(0.5, 0.5));
            }else if (unknown % 4 == 0){
                m_host.back();
            }
            m_host.wait(2500);
            break;
        }
    }
    m_host.keep_picture(m_host.picture(), "no home screen");
    throw GameStopped{"The program did not reach the game's home screen. Open the home screen on the phone yourself, and press Start again."};
}


//  ---- The sorties

int AzurLanePlayer::repeat_stage(int times){
    int done = 0;
    //  How often something was started since a sortie was last seen to go on.
    int starts = 0;
    int nudges = 0;
    //  A sortie was started; and one was seen to go on since the last count.
    bool fighting = false;
    bool sailed = false;
    double started_at = 0;
    //  The picture when it last changed: a map on which nothing moves has no Auto-Search.
    QImage last_picture;
    double moved_at = m_host.now();
    double known_since = m_host.now();
    double touched_at = 0;
    std::optional<double> ended_since;

    const auto begin = [&]{
        fighting = true;
        nudges = 0;
        started_at = m_host.now();
        moved_at = started_at;
    };
    const auto too_often = [&](const Screen& screen){
        //  (A sortie takes two of them, or one at the end of the one before.)
        if (++starts > 6){
            m_host.keep_picture(screen.picture(), "the sortie does not start");
            throw GameStopped{QString(
                "The sortie does not start (%1 were done). Look at the phone, and press Start again. (During an Operational Handover the game starts no other sortie.)"
            ).arg(done)};
        }
    };
    const auto count = [&]{
        if (sailed){
            sailed = false;
            done++;
            m_unknown_times = 0;
            happened(Event::SORTIE);
        }
    };
    for (;;){
        const Screen screen = look();
        const Place place = place_of(screen);
        if (place != Place::UNKNOWN && place != Place::LOADING){
            known_since = m_host.now();
        }
        if (place != Place::CHAPTER && place != Place::HOME){
            ended_since.reset();
        }
        if (difference(last_picture, screen.picture()) > 0.01){
            last_picture = screen.picture();
            moved_at = m_host.now();
            if (fighting){
                happened(Event::STILL_BUSY);
            }
        }
        switch (place){
        case Place::STAGE:
            if (times > 0 && done >= times){
                return done;
            }
            if (!screen.says("Auto-Search")){
                m_host.keep_picture(screen.picture(), "no Auto-Search");
                throw GameStopped{"This stage has no Auto-Search yet: it comes with Clearing Mode, once the stage is safe. Choose another one, and press Start again."};
            }
            too_often(screen);
            press(screen, {"PROCEED", "IMMEDIATE START", "GO"}, STAGE_BUTTON, Match::WHOLE, 2500);
            break;
        case Place::FLEET:
            too_often(screen);
            say(QString("Sortie %1.").arg(done + 1));
            press(screen, {"GO"}, STAGE_BUTTON, Match::WHOLE, 4000);
            begin();
            break;
        case Place::MAP:
            if (!fighting){
                begin();
            }
            sailed = true;
            starts = 0;
            if (m_host.now() - moved_at > 45){
                //  Nothing moves: Auto-Search is off. Its button is at the right edge.
                if (++nudges > 2 || !press(screen, {"Auto-Search"}, Area{0.8, 0.5, 1, 1}, Match::PART, 3000)){
                    m_host.keep_picture(screen.picture(), "nothing moves");
                    throw GameStopped{"Nothing moves on the map. Turn Auto-Search on for this stage, and press Start again."};
                }
                say("Nothing moved on the map: Auto-Search is turned on.");
                moved_at = m_host.now();
            }
            m_host.wait(6000);
            break;
        case Place::SORTIE_DONE:{
            //  Why it ended, when it was not by itself: "Due to insufficient Dock space, Auto-Repeat has been stopped."
            QString why;
            if (screen.says("defeated during battle")){
                sailed = false;
                why = "A battle was lost";
            }else if (screen.says("insufficient Dock space")){
                why = "The dock is full: make room for new ships";
            }else if (screen.says("Due to insufficient Oil") && screen.has("Oil", Area(), Match::PART)){
                why = "The Oil is used up";
            }else if (screen.says("low morale")){
                why = "The ships are tired: give them rest in the Dorm, or choose another fleet";
            }
            count();
            const bool enough = times > 0 && done >= times;
            if (enough || !why.isEmpty()){
                press(screen, {"Exit"}, Area{0, 0.7, 1, 1}, Match::WHOLE, 3000);
            }
            if (enough){
                say(QString("Done: %1 times.").arg(done), COLOR_BLUE);
                return done;
            }
            if (!why.isEmpty()){
                throw GameStopped{why + QString(". %1 sorties were done.").arg(done)};
            }
            too_often(screen);
            say(QString("Sortie %1.").arg(done + 1));
            press(screen, {"Continue"}, Area{0, 0.7, 1, 1}, Match::WHOLE, 4000);
            begin();
            break;
        }
        case Place::DOCK_FULL:
            m_host.back();
            m_host.wait(1500);
            throw GameStopped{QString("The dock is full after %1 sorties. Make room for new ships, and press Start again.").arg(done)};
        case Place::CHAPTER:
        case Place::HOME:
            if (!fighting){
                throw GameStopped{place == Place::CHAPTER
                    ? QString("Touch the stage to repeat, so that its window with the start button is open, and press Start again.")
                    : QString("The game shows %1. Open the window of the stage to repeat, and press Start again.").arg(place_name(place))};
            }
            //  The game passes the chapter on the way to a sortie and to the window at its end: only one that stays is the end.
            if (!ended_since){
                ended_since = m_host.now();
            }
            if (m_host.now() - *ended_since > 20){
                m_host.keep_picture(screen.picture(), "back on the chapter");
                throw GameStopped{QString("The sortie ended before its Auto-Search was done (a lost battle, or it was left). %1 were done.").arg(done)};
            }
            m_host.wait(3000);
            break;
        case Place::TITLE:
        case Place::IDLE:
        case Place::SORTIES:
        case Place::FORMATION:
        case Place::DOCK:
        case Place::COMMISSIONS:
        case Place::MISSIONS:
            throw GameStopped{QString("The game shows %1 (%2 sorties were done). Open the window of the stage to repeat, and press Start again.").arg(place_name(place)).arg(done)};
        case Place::LOADING:
        case Place::UNKNOWN:
            //  A battle has no words, and the game makes its screen dark to save power: a sortie may stay like that.
            if (fighting ? m_host.now() - moved_at > 1800 || m_host.now() - known_since > 3600 : m_host.now() - known_since > (place == Place::LOADING ? 300 : 60)){
                m_host.keep_picture(screen.picture(), "unknown screen");
                throw GameStopped{fighting
                    ? QString("The sortie does not go on. Look at the phone, and press Start again.")
                    : QString("The program does not see the window of a stage. Open the one to repeat, and press Start again.")};
            }
            if (fighting && place == Place::UNKNOWN){
                //  (Longer than the game takes to refuse a start.)
                if (m_host.now() - started_at > 45){
                    sailed = true;
                    starts = 0;
                }
                if (is_battle_result(screen) && !costs_money(screen)){
                    press(screen, YES, Area{0.6, 0.75, 1, 1}, Match::WHOLE, 1500);
                }else if (m_host.now() - std::max(std::max(known_since, touched_at), started_at) > 90){
                    //  A page that waits for a touch, and has no words that the program knows: that of a new ship. (Under a
                    //  battle, which is over before this, there is nothing in that place.)
                    touched_at = m_host.now();
                    m_host.tap(beside(screen));
                }
            }
            m_host.wait(fighting ? 6000 : 2000);
            break;
        }
    }
}


//  ---- The daily round

int AzurLanePlayer::start_commissions(){
    //  Each row has the time it takes. A touch opens it: it goes to the top, with the places of its ships under it, and the other
    //  rows fade. One that can be started then has Recommend.
    static const QRegularExpression takes("[0-9]{1,2}\\s*:\\s*[0-9]{2}\\s*:\\s*[0-9]{2}");
    const auto rows_of = [](const Screen& screen){
        std::vector<QPoint> ret;
        for (const TextLine& line : screen.lines_in(Area{0.1, 0.1, 0.75, 0.95})){
            if (takes.match(line.text).hasMatch()){
                ret.push_back(line.box.center());
            }
        }
        std::sort(ret.begin(), ret.end(), [](const QPoint& one, const QPoint& other){ return one.y() < other.y(); });
        return ret;
    };
    //  The row that is open is closed by a touch on it, where it is now.
    const auto close = [&]{
        const Screen open = look();
        const std::vector<QPoint> rows = rows_of(open);
        if (place_of(open) == Place::COMMISSIONS && !rows.empty()){
            m_host.tap(rows.front());
            m_host.wait(1200);
        }
    };
    int started = 0;
    int row = 0;
    int refused = 0;
    int astray = 0;
    for (int turn = 0; turn < 30; turn++){
        const Screen list = look();
        if (place_of(list) != Place::COMMISSIONS){
            //  The choice of ships, which a touch beside a row opens.
            if (place_of(list) == Place::DOCK && ++astray <= 3){
                m_host.back();
                m_host.wait(1500);
                continue;
            }
            break;
        }
        if (list.has("Recommend")){
            if (++astray > 3){
                break;
            }
            close();
            continue;
        }
        const std::vector<QPoint> rows = rows_of(list);
        if (row >= (int)rows.size()){
            break;
        }
        astray = 0;
        const auto stays_open = [&](const Screen& screen){ return rows.size() > 1 && rows_of(screen).size() <= 1; };
        m_host.tap(rows[(size_t)row]);
        m_host.wait(1500);
        const Screen opened = look();
        if (!press(opened, {"Recommend"}, Area(), Match::WHOLE, 1800)){
            //  One that goes on already.
            if (stays_open(opened)){
                close();
            }
            row++;
            continue;
        }
        if (!press(look(), {"Start"}, Area{0.5, 0.1, 1, 0.95}, Match::WHOLE, 1800)){
            row++;
            continue;
        }
        //  Some take Oil, and the game asks about that.
        const Screen after = m_host.look();
        if (after.has("Cancel", QUESTION_BUTTONS) && after.has("Confirm", QUESTION_BUTTONS)){
            if (!costs_money(after) && after.says("oil")){
                press(after, {"Confirm"}, QUESTION_BUTTONS, Match::WHOLE, 1800);
            }else{
                decline(after);
            }
        }
        const std::optional<Screen> gone = look_for(6, [](const Screen& screen){
            return place_of(screen) == Place::COMMISSIONS && !screen.has("Recommend");
        });
        if (gone){
            started++;
            refused = 0;
            happened(Event::COMMISSION);
            if (stays_open(*gone)){
                close();
            }
        }else{
            //  Not with these ships, or every fleet is away: after the third time it is the last. (The next turn closes the row.)
            row++;
            if (++refused >= 3){
                close();
                break;
            }
        }
    }
    return started;
}

void AzurLanePlayer::do_commissions(){
    go_home();
    //  The small tab at the left edge opens a panel with the commissions at the top.
    std::optional<Screen> panel;
    for (int i = 0; i < 3 && !panel; i++){
        const Screen home = look();
        m_host.tap(from_left(home, 0.032, 0.327));
        m_host.wait(1500);
        panel = look_for(4, [](const Screen& screen){ return screen.find_any({"Complete", "Confirm", "Go"}, SIDE_PANEL).has_value(); });
    }
    if (!panel){
        throw PartFailed{"The panel at the left of the home screen did not open."};
    }
    //  What is done is collected first: a page or two for each, which the player's list of windows touches away.
    bool collected = false;
    bool pressed = false;
    int in_vain = 0;
    int before = gifts();
    for (int i = 0; i < 16; i++){
        const Screen screen = look();
        if (place_of(screen) == Place::COMMISSIONS){
            collected |= pressed && gifts() > before;
            break;
        }
        //  The commissions have the first of the panel's buttons: "Complete", or one that opens their list.
        std::optional<Found> first;
        bool complete = false;
        for (const char* word : {"Complete", "Confirm", "Go"}){
            for (const Found& found : screen.find_all(word, SIDE_PANEL)){
                if (!first || found.middle().y() < first->middle().y()){
                    first = found;
                    complete = QString(word) == "Complete";
                }
            }
        }
        if (pressed){
            //  Did it give something, or go away?
            if (gifts() > before || (first && !complete)){
                collected = true;
                in_vain = 0;
            }else if (first && ++in_vain >= 3){
                throw PartFailed{"The commissions that are done could not be collected: the storage may be full. Look at the phone."};
            }
        }
        pressed = first && complete;
        before = gifts();
        if (first){
            m_host.tap(*first);
            m_host.wait(3000);
        }else{
            m_host.tap(beside(screen));
            m_host.wait(1500);
        }
    }
    if (collected){
        say("Commissions that were done are collected.");
        happened(Event::COLLECTED);
    }
    if (!look_for(10, [](const Screen& screen){ return place_of(screen) == Place::COMMISSIONS; })){
        throw PartFailed{"The list of the commissions did not open."};
    }
    int started = 0;
    for (const char* tab : {"URGENT", "DAILY"}){
        if (press(look(), {tab}, Area{0, 0.1, 0.15, 0.6}, Match::PART, 1800)){
            started += start_commissions();
        }
    }
    say(QString("Commissions: %1 started.").arg(started), COLOR_BLUE);
}

void AzurLanePlayer::collect_missions(){
    go_home();
    press(look(), {"MISSIONS"}, BOTTOM_BAR, Match::WHOLE, 2500);
    if (!look_for(15, [](const Screen& screen){ return place_of(screen) == Place::MISSIONS; })){
        throw PartFailed{"The missions did not open."};
    }
    int collected = 0;
    bool pressed = false;
    int in_vain = 0;
    int away = 0;
    int before = gifts();
    for (int i = 0; i < 40; i++){
        const std::optional<Screen> list = look_for(8, [](const Screen& screen){ return place_of(screen) == Place::MISSIONS; });
        if (!list){
            //  A page that came with what was given, and has no words that the program knows: that of a new ship.
            const Screen page = look();
            if (++away > 4 || place_of(page) != Place::UNKNOWN){
                if (collected > 0 || (pressed && gifts() > before)){
                    happened(Event::COLLECTED);
                }
                throw PartFailed{"The list of the missions did not come back after collecting, so some may be left."};
            }
            m_host.tap(beside(page));
            m_host.wait(1500);
            continue;
        }
        away = 0;
        std::optional<Found> button = list->find("Collect All", Area{0.6, 0, 1, 0.2});
        if (!button){
            button = list->find("CLAIM", Area{0.6, 0.1, 1, 1});
        }
        if (pressed){
            //  Did it give something, or go away?
            if (gifts() > before || !button){
                collected++;
                in_vain = 0;
            }else if (++in_vain >= 3){
                throw PartFailed{"The missions could not be collected: the storage may be full. Look at the phone."};
            }
        }
        if (!button){
            break;
        }
        before = gifts();
        pressed = true;
        m_host.tap(*button);
        m_host.wait(2500);
    }
    if (collected > 0){
        say("Missions: collected.");
        happened(Event::COLLECTED);
    }else{
        say("Missions: nothing to collect.");
    }
}

void AzurLanePlayer::daily_round(const RoundOptions& options, QStringList& missed){
    const auto one = [&](bool wanted, const QString& name, const std::function<void()>& what){
        if (wanted && !part(name, what)){
            missed << name;
        }
    };
    one(options.commissions, "Commissions", [&]{ do_commissions(); });
    one(options.missions, "Missions", [&]{ collect_missions(); });
    part("Back to the home screen", [&]{ go_home(); });
}


}
}
}
