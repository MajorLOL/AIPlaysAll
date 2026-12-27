/*  AIPlaysAll Pokemon games of the DS: the Pokemon that you want, by the clock
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <math.h>
#include <algorithm>
#include <array>
#include <memory>
#include <random>
#include <thread>
#include <QByteArray>
#include <QDate>
#include <QFile>
#include <QImage>
#include <QRegularExpression>
#include <QSoundEffect>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QUrl>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/Time.h"
#include "Common/Qt/Redispatch.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "AIPlaysAll_3DSLink.h"
#include "ClaudePlays/ClaudePlays_GameCard.h"
#include "AIPlaysAll_PokemonDS.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonDS{

using namespace std::chrono_literals;


const char* const LIST_NAME = "Pokémon DS games";


//
//  The calculation
//

std::string ClockTime::to_str() const{
    return QString("%1-%2-%3 %4:%5:%6")
        .arg(year).arg(month, 2, 10, QChar('0')).arg(day, 2, 10, QChar('0'))
        .arg(hour, 2, 10, QChar('0')).arg(minute, 2, 10, QChar('0')).arg(second, 2, 10, QChar('0'))
        .toStdString();
}
std::optional<ClockTime> ClockTime::parse(const std::string& text){
    static const QRegularExpression FORM("^\\s*(20\\d\\d)-(\\d\\d?)-(\\d\\d?)\\s+(\\d\\d?):(\\d\\d):(\\d\\d)\\s*$");
    const QRegularExpressionMatch match = FORM.match(QString::fromStdString(text));
    if (!match.hasMatch()){
        return std::nullopt;
    }
    ClockTime ret;
    ret.year = match.captured(1).toInt();
    ret.month = match.captured(2).toInt();
    ret.day = match.captured(3).toInt();
    ret.hour = match.captured(4).toInt();
    ret.minute = match.captured(5).toInt();
    ret.second = match.captured(6).toInt();
    if (!QDate::isValid(ret.year, ret.month, ret.day) || ret.hour > 23 || ret.minute > 59 || ret.second > 59){
        return std::nullopt;
    }
    return ret;
}
std::optional<ClockTime> ClockTime::later(int seconds) const{
    const int all = hour * 3600 + minute * 60 + second + seconds;
    if (all < 0 || all >= 24 * 3600){
        return std::nullopt;
    }
    ClockTime ret = *this;
    ret.hour = all / 3600;
    ret.minute = all / 60 % 60;
    ret.second = all % 60;
    return ret;
}

uint32_t seed_at(const ClockTime& time, uint32_t delay){
    const uint32_t top = (uint32_t)(time.month * time.day + time.minute + time.second);
    return (top << 24) + ((uint32_t)time.hour << 16) + (uint32_t)(time.year - 2000) + delay;
}
uint32_t next_state(uint32_t state){
    return state * 0x41C64E6D + 0x6073;
}

namespace{

DsPokemon make_pokemon(uint32_t low, uint32_t high, uint32_t first, uint32_t second){
    DsPokemon ret;
    ret.pid = high << 16 | low;
    ret.nature = (int)(ret.pid % 25);
    ret.ivs = {
        (int)(first & 31), (int)(first >> 5 & 31), (int)(first >> 10 & 31),
        (int)(second >> 5 & 31), (int)(second >> 10 & 31), (int)(second & 31)
    };
    return ret;
}

}

DsPokemon pokemon_at(uint32_t seed, uint32_t advances){
    uint32_t state = seed;
    for (uint32_t c = 0; c < advances; c++){
        state = next_state(state);
    }
    std::array<uint32_t, 4> numbers;
    for (uint32_t& number : numbers){
        state = next_state(state);
        number = state >> 16;
    }
    return make_pokemon(numbers[0], numbers[1], numbers[2], numbers[3]);
}
bool is_shiny(uint32_t pid, uint16_t tid, uint16_t sid){
    return ((uint32_t)tid ^ sid ^ (pid >> 16) ^ (pid & 0xffff)) < 8;
}


namespace{

//  A date and a time with this hour and this top byte of the seed. Not in the
//  first seconds of a minute: the game has to be started before.
ClockTime time_for(uint32_t top, int year, int hour){
    ClockTime ret;
    ret.year = year;
    ret.hour = hour;
    ret.minute = 30;
    for (int second = 40; second < 56; second++) for (int month = 1; month <= 12; month++) for (int day = 1; day <= 28; day++){
        if (((uint32_t)(month * day + ret.minute + second) & 0xff) == top){
            ret.month = month;
            ret.day = day;
            ret.second = second;
            return ret;
        }
    }
    //  (Not reached: 1 to 60 and more are all a month times a day.)
    return ret;
}

}

std::vector<Found> find_seeds(const Wish& wish, size_t count){
    struct Place{
        uint32_t advances;
        uint32_t seed;
        uint32_t delay;
    };
    const auto better = [](const Place& a, const Place& b){
        return a.advances != b.advances ? a.advances < b.advances : a.delay != b.delay ? a.delay < b.delay : a.seed < b.seed;
    };
    //  The best so far, the worst of them on top.
    std::vector<Place> places;
    uint32_t most_advances = wish.most_advances;

    for (uint32_t delay = wish.least_delay; delay <= wish.most_delay && count > 0; delay++){
        for (uint32_t top = 0; top < 256; top++) for (uint32_t hour = 0; hour < 24; hour++){
            const uint32_t seed = (top << 24) + (hour << 16) + (uint32_t)(wish.year - 2000) + delay;
            uint32_t state = next_state(seed);
            uint32_t low = state >> 16;
            state = next_state(state);
            uint32_t high = state >> 16;
            state = next_state(state);
            uint32_t first = state >> 16;
            for (uint32_t advances = 0; advances <= most_advances; advances++){
                state = next_state(state);
                const uint32_t second = state >> 16;
                const uint32_t pid = high << 16 | low;
                if ((int)(first & 31) >= wish.least_ivs[0]
                    && (int)(first >> 5 & 31) >= wish.least_ivs[1]
                    && (int)(first >> 10 & 31) >= wish.least_ivs[2]
                    && (int)(second >> 5 & 31) >= wish.least_ivs[3]
                    && (int)(second >> 10 & 31) >= wish.least_ivs[4]
                    && (int)(second & 31) >= wish.least_ivs[5]
                    && (!wish.shiny || is_shiny(pid, wish.shiny->first, wish.shiny->second))
                    && (wish.nature < 0 || (int)(pid % 25) == wish.nature)
                ){
                    const Place place{advances, seed, delay};
                    if (places.size() == count){
                        if (!better(place, places.front())){
                            break;
                        }
                        std::pop_heap(places.begin(), places.end(), better);
                        places.pop_back();
                    }
                    places.emplace_back(place);
                    std::push_heap(places.begin(), places.end(), better);
                    if (places.size() == count){
                        most_advances = std::min(most_advances, places.front().advances);
                    }
                    //  The next one of this seed takes more advances.
                    break;
                }
                low = high;
                high = first;
                first = second;
            }
        }
    }
    std::sort(places.begin(), places.end(), better);

    std::vector<Found> ret;
    for (const Place& place : places){
        Found found;
        found.seed = place.seed;
        found.delay = place.delay;
        found.advances = place.advances;
        const uint32_t rest = place.seed - place.delay - (uint32_t)(wish.year - 2000);
        found.time = time_for(rest >> 24, wish.year, (int)(rest >> 16 & 0xff));
        found.pokemon = pokemon_at(place.seed, place.advances);
        ret.emplace_back(found);
    }
    return ret;
}


std::string coin_tosses(uint32_t seed, size_t count){
    //  The games' other generator is an ordinary Mersenne Twister, with the same
    //  seed.
    std::mt19937 numbers(seed);
    std::string ret;
    for (size_t c = 0; c < count; c++){
        ret += numbers() & 1 ? 'H' : 'T';
    }
    return ret;
}
std::string elm_calls(uint32_t seed, size_t skip, size_t count, bool pokerus){
    uint32_t state = seed;
    std::string ret;
    for (size_t c = 0; c < skip + count; c++){
        state = next_state(state);
        if (c >= skip){
            ret += "EKP"[(state >> 16) % (pokerus ? 3 : 2)];
        }
    }
    return ret;
}

std::vector<Hit> find_hits(
    const ClockTime& time, uint32_t delay, int seconds_around, int delay_around, const std::string& seen, bool pokerus
){
    std::string coins;
    std::string calls;
    for (char ch : seen){
        const char letter = ch >= 'a' && ch <= 'z' ? (char)(ch - 'a' + 'A') : ch;
        if (letter == 'H' || letter == 'T'){
            coins += letter;
        }else if (letter == 'E' || letter == 'K' || letter == 'P'){
            calls += letter;
        }
    }
    std::vector<Hit> ret;
    if (coins.empty() && calls.empty()){
        return ret;
    }
    //  Pokemon that roam use a few numbers when the game begins.
    constexpr size_t MOST_SKIPPED = 10;
    for (int seconds = -seconds_around; seconds <= seconds_around; seconds++){
        const std::optional<ClockTime> moment = time.later(seconds);
        if (!moment){
            continue;
        }
        for (int off = -delay_around; off <= delay_around; off++){
            if ((int64_t)delay + off < 0){
                continue;
            }
            const uint32_t seed = seed_at(*moment, (uint32_t)((int64_t)delay + off));
            if (!coins.empty() && coin_tosses(seed, coins.size()) != coins){
                continue;
            }
            size_t skipped = 0;
            if (!calls.empty()){
                const std::string said = elm_calls(seed, 0, MOST_SKIPPED + calls.size(), pokerus);
                skipped = said.find(calls);
                if (skipped == std::string::npos){
                    continue;
                }
            }
            ret.push_back({seconds, off, seed, skipped});
        }
    }
    std::stable_sort(ret.begin(), ret.end(), [](const Hit& a, const Hit& b){
        const auto cost = [](const Hit& hit){
            return 40 * std::abs(hit.seconds_off) + std::abs(hit.delay_off) + 5 * (int)hit.skipped;
        };
        return cost(a) < cost(b);
    });
    return ret;
}


Plan make_plan(int second, uint32_t delay, double correction_ms, double least_seconds){
    //  Half a second after the clock moved on: as far as possible from the seconds
    //  around it.
    Plan ret;
    const double end = second + 0.5;
    const double length = delay == 0 ? 0 : delay / DS_RATE - correction_ms / 1000;
    double start = end - length - (delay == 0 ? correction_ms / 1000 : 0);
    while (start < least_seconds){
        ret.minutes_before++;
        start += 60;
    }
    ret.start = start;
    ret.press = delay == 0 ? 0 : start + length;
    return ret;
}

std::optional<std::vector<TimedButton>> parse_buttons(const std::string& text){
    static const QStringList NAMES{
        "A", "B", "X", "Y", "L", "R", "START", "SELECT", "UP", "DOWN", "LEFT", "RIGHT"
    };
    static const QRegularExpression SPACES("\\s+");
    std::vector<TimedButton> ret;
    for (const QString& part : QString::fromStdString(text).split(',', Qt::SkipEmptyParts)){
        const QStringList words = part.split(SPACES, Qt::SkipEmptyParts);
        if (words.empty()){
            continue;
        }
        bool number = false;
        const double at = words[0].toDouble(&number);
        if (words.size() != 2 || !number || at < 0 || !NAMES.contains(words[1].toUpper())){
            return std::nullopt;
        }
        ret.push_back({at, words[1].toUpper().toStdString()});
    }
    std::stable_sort(ret.begin(), ret.end(), [](const TimedButton& a, const TimedButton& b){ return a.at < b.at; });
    return ret;
}



namespace{


//
//  What the programs share
//

const char* const CATEGORY = LIST_NAME;

IntegerEnumDropdownDatabase make_nature_database(){
    IntegerEnumDropdownDatabase ret;
    ret.add(0, "any", "Any");
    for (size_t c = 0; c < xd_nature_names().size(); c++){
        std::string slug = xd_nature_names()[c];
        slug[0] = (char)(slug[0] - 'A' + 'a');
        ret.add(c + 1, slug, xd_nature_names()[c]);
    }
    return ret;
}
const IntegerEnumDropdownDatabase& natures(){
    static const IntegerEnumDropdownDatabase database = make_nature_database();
    return database;
}

std::string iv_text(const XdStats& ivs){
    std::string ret;
    for (size_t c = 0; c < ivs.size(); c++){
        ret += (c == 0 ? "" : "/") + std::to_string(ivs[c]);
    }
    return ret;
}
std::string hex(uint32_t value){
    return QString("%1").arg(value, 8, 16, QChar('0')).toUpper().toStdString();
}

ClockTime read_time(Logger& logger, const std::string& text){
    const std::optional<ClockTime> ret = ClockTime::parse(text);
    if (!ret){
        throw UserSetupError(logger, "The date and time must be typed like 2009-06-20 14:35:41.");
    }
    return *ret;
}


//
//  Seed Finder
//

class SeedFinder_Descriptor : public ComputerProgramDescriptor{
public:
    SeedFinder_Descriptor()
        : ComputerProgramDescriptor(
            "PokemonDS:SeedFinder",
            CATEGORY, "Seed Finder",
            "",
            "Diamond, Pearl, Platinum, HeartGold and SoulSilver: the date and time for a shiny or strong gift. No DS connected.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};

class SeedFinder : public ComputerProgramInstance{
public:
    SeedFinder()
        : HOW_TO(
            "Which Pokemon you are given in Diamond, Pearl, Platinum, HeartGold and SoulSilver depends on the date and the time of "
            "the DS when you choose Continue, and on how long the game was on by then (the \"delay\"). This program finds a date, a "
            "time and a delay for the one that you want. After that, \"Timed Start\" helps you to press on the right "
            "moment.<br><br>"
            "<b>What you need:</b> any DS or 3DS and the game. Nothing has to be built in: you can press the buttons yourself. For "
            "a shiny you also need to know your secret ID number.<br><br>"
            "<b>For which Pokemon:</b> the ones that you are given: the first one (Diamond, Pearl, Platinum), gifts and fossils. "
            "Not for wild ones and legendary ones: those are made in another way.<br><br>"
            "\"Advances\" are random numbers that the game must use before you take the Pokemon. Turning a page of the journal uses 2, "
            "a Chatter of Chatot and a call to Professor Elm use 1 each. People who walk around use them too, so save in a room where "
            "nobody walks.<br><br>"
            "Experimental: not tried on a DS."
        )
        , SHINY(
            "<b>Shiny:</b><br>With your trainer ID and secret ID below.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , TID(
            "<b>Trainer ID:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 65535
        )
        , SID(
            "<b>Secret ID:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 65535
        )
        , NATURE(
            "<b>Nature:</b>",
            natures(),
            LockMode::LOCK_WHILE_RUNNING,
            0
        )
        , LEAST_IVS(
            false,
            "<b>IVs at least:</b><br>HP, Attack, Defense, Sp. Atk, Sp. Def, Speed.",
            LockMode::LOCK_WHILE_RUNNING,
            "0, 0, 0, 0, 0, 0", "20, 0, 20, 25, 20, 25"
        )
        , YEAR(
            "<b>Year on the DS:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            2009, 2000, 2099
        )
        , LEAST_DELAY(
            "<b>Delay, from:</b><br>In pictures: 60 is one second. The game cannot be at Continue faster than this. Try it out: 600 is "
            "ten seconds after the start.",
            LockMode::LOCK_WHILE_RUNNING,
            650, 1, 60000
        )
        , MOST_DELAY(
            "<b>Delay, up to:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            1000, 1, 60000
        )
        , MOST_ADVANCES(
            "<b>Advances at most:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            40, 0, 10000
        )
    {
        PA_ADD_STATIC(HOW_TO);
        PA_ADD_OPTION(SHINY);
        PA_ADD_OPTION(TID);
        PA_ADD_OPTION(SID);
        PA_ADD_OPTION(NATURE);
        PA_ADD_OPTION(LEAST_IVS);
        PA_ADD_OPTION(YEAR);
        PA_ADD_OPTION(LEAST_DELAY);
        PA_ADD_OPTION(MOST_DELAY);
        PA_ADD_OPTION(MOST_ADVANCES);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Seed Finder, experimental)", COLOR_BLUE);

        Wish wish;
        if (SHINY){
            wish.shiny = std::pair<uint16_t, uint16_t>((uint16_t)(uint32_t)TID, (uint16_t)(uint32_t)SID);
        }
        wish.nature = (int)NATURE.current_value() - 1;
        static const QRegularExpression BETWEEN("[^0-9]+");
        const QStringList ivs = QString::fromStdString(LEAST_IVS).split(BETWEEN, Qt::SkipEmptyParts);
        if ((size_t)ivs.size() != wish.least_ivs.size()){
            throw UserSetupError(env.logger(), "The IVs that you want must be six numbers, such as 20, 0, 20, 25, 20, 25.");
        }
        for (size_t c = 0; c < wish.least_ivs.size(); c++){
            wish.least_ivs[c] = ivs[(qsizetype)c].toInt();
        }
        wish.year = (int)(uint32_t)YEAR;
        wish.most_advances = MOST_ADVANCES;
        const uint32_t least = LEAST_DELAY;
        const uint32_t most = MOST_DELAY;
        if (most < least){
            throw UserSetupError(env.logger(), "The highest delay must not be below the lowest.");
        }

        //  In pieces, so that it can be stopped.
        constexpr size_t COUNT = 12;
        std::vector<Found> all;
        for (uint32_t from = least; from <= most; from += 20){
            scope.throw_if_cancelled();
            wish.least_delay = from;
            wish.most_delay = std::min(most, from + 19);
            for (Found& found : find_seeds(wish, COUNT)){
                all.emplace_back(std::move(found));
            }
            std::stable_sort(all.begin(), all.end(), [](const Found& a, const Found& b){ return a.advances < b.advances; });
            if (all.size() >= COUNT){
                all.resize(COUNT);
                wish.most_advances = all.back().advances;
            }
        }
        if (all.empty()){
            env.log("Nothing fits. Allow more advances or delays, lower IVs, or any nature.", COLOR_ORANGE);
            return;
        }
        env.log("The ones with the fewest advances:", COLOR_GREEN);
        for (const Found& found : all){
            env.log(
                found.time.to_str() + ", delay " + std::to_string(found.delay) + ", " + std::to_string(found.advances) + " advances: "
                + xd_nature_names()[(size_t)found.pokemon.nature] + ", IVs " + iv_text(found.pokemon.ivs) + ". Seed " + hex(found.seed) + "."
            );
        }
        env.log(
            "Most games on one console can only reach even delays, or only odd ones: \"Which Seed Was It\" shows which. Type the time and "
            "the delay in \"Timed Start\".",
            COLOR_BLUE
        );
    }

private:
    StaticTextOption HOW_TO;
    BooleanCheckBoxOption SHINY;
    SimpleIntegerOption<uint32_t> TID;
    SimpleIntegerOption<uint32_t> SID;
    IntegerEnumDropdownOption NATURE;
    StringOption LEAST_IVS;
    SimpleIntegerOption<uint32_t> YEAR;
    SimpleIntegerOption<uint32_t> LEAST_DELAY;
    SimpleIntegerOption<uint32_t> MOST_DELAY;
    SimpleIntegerOption<uint32_t> MOST_ADVANCES;
};
std::unique_ptr<ComputerProgramInstance> SeedFinder_Descriptor::make_instance() const{
    return std::make_unique<SeedFinder>();
}


//
//  Timed Start
//

//  A short tone, as a .wav file.
QByteArray tone(double hertz, int msec){
    constexpr int RATE = 44100;
    const int samples = RATE * msec / 1000;
    QByteArray data;
    const auto number = [&](uint32_t value, int bytes){
        for (int c = 0; c < bytes; c++){
            data.append((char)(value >> (8 * c) & 0xff));
        }
    };
    data.append("RIFF");
    number((uint32_t)(36 + 2 * samples), 4);
    data.append("WAVEfmt ");
    number(16, 4);
    number(1, 2);               //  PCM, one channel, 16 bits.
    number(1, 2);
    number(RATE, 4);
    number(RATE * 2, 4);
    number(2, 2);
    number(16, 2);
    data.append("data");
    number((uint32_t)(2 * samples), 4);
    for (int c = 0; c < samples; c++){
        //  The end fades, or it clicks. The beginning is what counts: at once.
        const double fade = std::min(1., (samples - c) / (0.01 * RATE));
        const double value = 0.5 * fade * sin(2 * 3.14159265358979 * hertz * c / RATE);
        number((uint32_t)(uint16_t)(int16_t)lround(value * 32767), 2);
    }
    return data;
}

//  Beeps, through the speakers of the computer. The sounds live on the main
//  thread.
class Beeper{
    struct Sounds{
        QTemporaryDir folder;
        std::unique_ptr<QSoundEffect> ready;
        std::unique_ptr<QSoundEffect> now;
    };

public:
    Beeper()
        : m_sounds(std::make_shared<Sounds>())
    {
        queue_on_main_thread([sounds = m_sounds]{
            const auto load = [&](const char* name, double hertz, int msec){
                const QString path = sounds->folder.filePath(name);
                QFile file(path);
                if (file.open(QIODevice::WriteOnly)){
                    file.write(tone(hertz, msec));
                    file.close();
                }
                auto sound = std::make_unique<QSoundEffect>();
                sound->setSource(QUrl::fromLocalFile(path));
                return sound;
            };
            sounds->ready = load("ready.wav", 660, 70);
            sounds->now = load("now.wav", 1320, 180);
        });
    }
    ~Beeper(){
        //  Not on this thread.
        queue_on_main_thread([sounds = std::move(m_sounds)]{
            sounds->ready.reset();
            sounds->now.reset();
        });
    }

    void beep(bool now){
        queue_on_main_thread([sounds = m_sounds, now]{
            QSoundEffect* const sound = now ? sounds->now.get() : sounds->ready.get();
            if (sound != nullptr){
                sound->play();
            }
        });
    }

private:
    std::shared_ptr<Sounds> m_sounds;
};

enum class TimedGame{
    GEN4,
    GEN5,
    GBA_ON_DS,
    GBA,
};
enum class Presser{
    PLAYER,
    BOARD,
};

class TimedStart_Descriptor : public ComputerProgramDescriptor{
public:
    TimedStart_Descriptor()
        : ComputerProgramDescriptor(
            "PokemonDS:TimedStart",
            CATEGORY, "Timed Start",
            "",
            "Start a game and choose Continue on the right moment, to beeps or by a control board that is built in.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};

class TimedStart : public ComputerProgramInstance, public ConfigOption::Listener{
public:
    ~TimedStart(){
        GAME.remove_listener(*this);
        PRESSER.remove_listener(*this);
    }
    TimedStart()
        : HOW_TO(
            "Beeps five times before each moment: press on the last, high beep. The first moment is setting the clock of the DS, the "
            "second starting the game, the third choosing Continue.<br><br>"
            "<b>What you need:</b> any DS, 3DS or Game Boy Advance and the game. Pressing yourself is enough. Only if the program "
            "has to press, the console needs a control board (see below).<br><br>"
            "<b>How:</b> open the clock settings of the DS, type the date and the time that the program says in the log, and leave the "
            "cursor so that one press of A confirms it. Press that A on the first high beep. Then go to the menu of the DS with "
            "the game chosen, and start it on the second one. Go to Continue, and press A there on the third one.<br><br>"
            "The first tries miss by a little: \"Which Seed Was It\" says by how much and what to type at \"Correction\".<br><br>"
            "Experimental: not tried on a DS."
        )
        , GAME(
            "<b>Game:</b>",
            {
                {TimedGame::GEN4,       "gen4",         "Diamond, Pearl, Platinum, HeartGold, SoulSilver"},
                {TimedGame::GEN5,       "gen5",         "Black, White, Black 2, White 2 (only the start)"},
                {TimedGame::GBA_ON_DS,  "gba-on-ds",    "A Game Boy Advance game in a DS"},
                {TimedGame::GBA,        "gba",          "A Game Boy Advance game in a Game Boy Advance"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            TimedGame::GEN4
        )
        , TIME(
            false,
            "<b>Date and time:</b><br>From \"Seed Finder\", or for Black and White from a program that knows them, such as PokeFinder.",
            LockMode::LOCK_WHILE_RUNNING,
            "2009-06-20 14:30:41", "2009-06-20 14:30:41"
        )
        , DELAY(
            "<b>Delay:</b><br>In pictures.",
            LockMode::LOCK_WHILE_RUNNING,
            650, 1, 60000
        )
        , FRAME(
            "<b>Picture on which A must be pressed:</b><br>Counted from turning the game on. A program such as PokeFinder "
            "calls it \"advance\" or \"frame\".",
            LockMode::LOCK_WHILE_RUNNING,
            3600, 60, 5000000
        )
        , CORRECTION(
            "<b>Correction (ms):</b><br>What \"Which Seed Was It\" says. More when it was pressed too late.",
            LockMode::LOCK_WHILE_RUNNING,
            0, -60000, 60000
        )
        , PRESSER(
            "<b>Who presses the buttons:</b>",
            {
                {Presser::PLAYER,   "player",   "I do, to the beeps"},
                {Presser::BOARD,    "board",    "The program, with a control board in the console"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Presser::PLAYER
        )
        , BOARD_NEEDS(ThreeDS::BOARD_NEEDS)
        , LINK(true)
        , BUTTONS(
            false,
            "<b>Buttons between the start and the last A:</b><br>Seconds after the start of the game, and the button, to get to "
            "Continue. Try them out for your game. The program does not press anything between setting the clock and starting the "
            "game: go to the game yourself.",
            LockMode::LOCK_WHILE_RUNNING,
            "6 START, 8 START", "6 START, 8 START"
        )
    {
        PA_ADD_STATIC(HOW_TO);
        PA_ADD_OPTION(GAME);
        PA_ADD_OPTION(TIME);
        PA_ADD_OPTION(DELAY);
        PA_ADD_OPTION(FRAME);
        PA_ADD_OPTION(CORRECTION);
        PA_ADD_OPTION(PRESSER);
        PA_ADD_STATIC(BOARD_NEEDS);
        PA_ADD_OPTION(LINK);
        PA_ADD_OPTION(BUTTONS);
        //  Only the buttons: nothing is read from the picture.
        LINK.WINDOW.set_visibility(ConfigOptionState::HIDDEN);
        LINK.LAYOUT.set_visibility(ConfigOptionState::HIDDEN);
        GAME.add_listener(*this);
        PRESSER.add_listener(*this);
        TimedStart::on_config_value_changed(this);
    }

    virtual void on_config_value_changed(void*) override{
        const bool ds = GAME == TimedGame::GEN4 || GAME == TimedGame::GEN5;
        const auto show = [](ConfigOption& option, bool shown){
            option.set_visibility(shown ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
        };
        show(TIME, ds);
        show(DELAY, GAME == TimedGame::GEN4);
        show(FRAME, !ds);
        const bool board = PRESSER == Presser::BOARD;
        show(BOARD_NEEDS, board);
        show(LINK, board);
        show(BUTTONS, board && GAME != TimedGame::GEN5);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Timed Start, experimental)", COLOR_BLUE);
        const TimedGame game = GAME;
        const double correction = (int32_t)CORRECTION;

        std::vector<TimedButton> buttons;
        std::unique_ptr<ThreeDS::Pad> pad;
        if (PRESSER == Presser::BOARD){
            if (game != TimedGame::GEN5){
                const std::optional<std::vector<TimedButton>> parsed = parse_buttons(BUTTONS);
                if (!parsed){
                    throw UserSetupError(env.logger(), "The buttons after the start must be typed like 6 START, 8 A.");
                }
                buttons = *parsed;
            }
            pad = LINK.open_pad(env.logger(), scope);
        }

        //  When, in seconds since the first moment.
        constexpr double FIRST = 6;
        struct Moment{
            double at;
            std::string what;
        };
        std::vector<Moment> moments;
        double start = 0;
        if (game == TimedGame::GEN4 || game == TimedGame::GEN5){
            const ClockTime time = read_time(env.logger(), TIME);
            //  Time to leave the settings, and to go to the game.
            const Plan plan = make_plan(time.second, game == TimedGame::GEN4 ? (uint32_t)DELAY : 0, correction, 20);
            const std::optional<ClockTime> clock = time.later(-time.second - 60 * plan.minutes_before);
            if (!clock){
                throw UserSetupError(env.logger(), "Choose a time that is not in the first minutes of the day.");
            }
            if (game == TimedGame::GEN4 && plan.press - plan.start < 3){
                throw UserSetupError(env.logger(), "This delay is too short, or the correction too large.");
            }
            env.log(
                "Set the clock of the DS to " + clock->to_str().substr(0, 16) + ", and confirm it with A on the first high beep.",
                COLOR_BLUE
            );
            start = plan.start;
            moments.push_back({0, "Confirm the clock with A."});
            moments.push_back({plan.start, "Start the game with A."});
            if (game == TimedGame::GEN4){
                moments.push_back({plan.press, "Choose Continue with A."});
            }
        }else{
            const double rate = game == TimedGame::GBA ? GBA_RATE : GBA_ON_DS_RATE;
            const double press = (uint32_t)FRAME / rate - correction / 1000;
            if (press < 1){
                throw UserSetupError(env.logger(), "The correction is larger than the time to the picture.");
            }
            moments.push_back({0, game == TimedGame::GBA ? "Turn the Game Boy Advance on." : "Start the game with A."});
            moments.push_back({press, "Press A."});
        }
        if (!buttons.empty() && start + buttons.back().at > moments.back().at - 1){
            throw UserSetupError(env.logger(), "The buttons after the start must be at least a second before the last A.");
        }

        //  Everything that happens, in order.
        struct Event{
            double at;
            int kind;               //  0: a low beep, 1: a high one, 2: only a button.
            std::string text;
        };
        std::vector<Event> events;
        double last = -FIRST;
        for (const Moment& moment : moments){
            for (int before = 4; before > 0; before--){
                if (moment.at - before > last + 0.9){
                    events.push_back({moment.at - before, 0, ""});
                }
            }
            events.push_back({moment.at, 1, moment.what});
            last = moment.at;
        }
        for (const TimedButton& button : buttons){
            events.push_back({start + button.at, 2, button.button});
        }
        std::stable_sort(events.begin(), events.end(), [](const Event& a, const Event& b){ return a.at < b.at; });

        Beeper beeper;
        const WallClock zero = current_time() + std::chrono::milliseconds((int64_t)(1000 * FIRST));
        for (const Event& event : events){
            const WallClock when = zero + std::chrono::duration_cast<WallDuration>(std::chrono::duration<double>(event.at));
            if (when - current_time() > 20s){
                env.log("Next in " + std::to_string((int)event.at - (int)seconds_since(zero)) + " seconds.");
            }
            wait_exactly(scope, when);
            if (event.kind == 2){
                pad->hold(scope, state_of(event.text), 100ms);
                env.log("Pressed " + event.text + ".");
                continue;
            }
            beeper.beep(event.kind == 1);
            if (event.kind == 1){
                if (pad){
                    pad->hold(scope, state_of("A"), 100ms);
                }
                env.log(event.text, COLOR_PURPLE);
            }
        }
        //  The last beep must be heard.
        scope.wait_for(500ms);
        env.log(
            game == TimedGame::GEN4
            ? "Done. Look what came with \"Which Seed Was It\": toss the coin of the Poketch, or call Professor Elm, before you do anything else."
            : "Done.",
            COLOR_GREEN
        );
    }

private:
    static double seconds_since(WallClock zero){
        return std::chrono::duration<double>(current_time() - zero).count();
    }
    static ThreeDS::PadState state_of(const std::string& button){
        ThreeDS::PadState ret;
        ret.buttons = {button};
        return ret;
    }
    //  A wait can end some milliseconds late, and a picture is only 16: the last
    //  ones without sleeping.
    static void wait_exactly(CancellableScope& scope, WallClock when){
        scope.wait_until(when - 25ms);
        while (current_time() < when){
            std::this_thread::yield();
        }
        scope.throw_if_cancelled();
    }

private:
    StaticTextOption HOW_TO;
    EnumDropdownOption<TimedGame> GAME;
    StringOption TIME;
    SimpleIntegerOption<uint32_t> DELAY;
    SimpleIntegerOption<uint32_t> FRAME;
    SimpleIntegerOption<int32_t> CORRECTION;
    EnumDropdownOption<Presser> PRESSER;
    StaticTextOption BOARD_NEEDS;
    ThreeDS::LinkOption LINK;
    StringOption BUTTONS;
};
std::unique_ptr<ComputerProgramInstance> TimedStart_Descriptor::make_instance() const{
    return std::make_unique<TimedStart>();
}


//
//  Which Seed Was It
//

class WhichSeed_Descriptor : public ComputerProgramDescriptor{
public:
    WhichSeed_Descriptor()
        : ComputerProgramDescriptor(
            "PokemonDS:WhichSeed",
            CATEGORY, "Which Seed Was It",
            "",
            "Find out from the Coin Toss or from Professor Elm how far the start was off. No DS connected.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};

class WhichSeed : public ComputerProgramInstance{
public:
    WhichSeed()
        : HOW_TO(
            "After \"Timed Start\", before you do anything else in the game:<br><br>"
            "<b>Diamond, Pearl, Platinum:</b> open the Coin Toss of the Poketch, toss it 12 times or more, and type H for heads and T "
            "for tails. This does not use up advances.<br>"
            "<b>HeartGold, SoulSilver:</b> call Professor Elm about 12 times, and type E when he talks about how Pokemon evolve, K "
            "about the Kanto region and P about Pokerus. Each call uses one advance. This works after all eight badges of Johto, the "
            "S.S. Ticket and the Everstone.<br><br>"
            "The program looks which seeds near the one that you wanted give the same, and says what to type at \"Correction\" of "
            "\"Timed Start\".<br><br>"
            "Experimental: not tried on a DS."
        )
        , TIME(
            false,
            "<b>Date and time that you wanted:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            "2009-06-20 14:30:41", "2009-06-20 14:30:41"
        )
        , DELAY(
            "<b>Delay that you wanted:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            650, 1, 60000
        )
        , CORRECTION(
            "<b>Correction that you used (ms):</b>",
            LockMode::LOCK_WHILE_RUNNING,
            0, -60000, 60000
        )
        , SEEN(
            false,
            "<b>What you saw:</b><br>In the order in which it came.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "H T T H H H T H T T H T"
        )
        , POKERUS(
            "<b>Professor Elm also talks about Pokerus:</b><br>Only after he told you about it once.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , SECONDS_AROUND(
            "<b>Look this many seconds around it:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            2, 0, 60
        )
        , DELAY_AROUND(
            "<b>Look this many delays around it:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            200, 0, 20000
        )
    {
        PA_ADD_STATIC(HOW_TO);
        PA_ADD_OPTION(TIME);
        PA_ADD_OPTION(DELAY);
        PA_ADD_OPTION(CORRECTION);
        PA_ADD_OPTION(SEEN);
        PA_ADD_OPTION(POKERUS);
        PA_ADD_OPTION(SECONDS_AROUND);
        PA_ADD_OPTION(DELAY_AROUND);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope&) override{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Which Seed Was It, experimental)", COLOR_BLUE);
        const ClockTime time = read_time(env.logger(), TIME);
        const uint32_t delay = DELAY;
        const std::vector<Hit> hits = find_hits(
            time, delay, (int)(uint32_t)SECONDS_AROUND, (int)(uint32_t)DELAY_AROUND, SEEN, POKERUS
        );
        if (hits.empty()){
            env.log(
                "No seed near it fits. Look at what you typed (H and T, or E, K and P), and at the date and the time, or look further around "
                "it.",
                COLOR_ORANGE
            );
            return;
        }
        env.log(
            hits.size() == 1 ? "One seed fits." : std::to_string(hits.size()) + " seeds fit, the closest first. With more tosses or calls "
            "fewer are left.",
            COLOR_GREEN
        );
        for (size_t c = 0; c < std::min<size_t>(hits.size(), 5); c++){
            const Hit& hit = hits[c];
            std::string text = "Seed " + hex(hit.seed) + ", delay " + std::to_string((int64_t)delay + hit.delay_off);
            if (hit.delay_off == 0 && hit.seconds_off == 0){
                text += ": the one that you wanted.";
            }else{
                if (hit.delay_off != 0){
                    text += ", " + std::to_string(std::abs(hit.delay_off)) + (hit.delay_off > 0 ? " too many" : " too few");
                }
                if (hit.seconds_off != 0){
                    text += ", " + std::to_string(std::abs(hit.seconds_off)) + (hit.seconds_off > 0 ? " seconds late" : " seconds early");
                }
                text += ". Correction for next time: "
                    + std::to_string((int64_t)(int32_t)CORRECTION + (int64_t)llround(hit.delay_off * 1000 / DS_RATE)) + " ms.";
            }
            if (hit.skipped != 0){
                text += " The game used " + std::to_string(hit.skipped) + " advances before the first call.";
            }
            env.log(text, c == 0 ? COLOR_PURPLE : COLOR_BLACK);
        }
        if (hits[0].seconds_off != 0){
            env.log("When the seconds are wrong, confirm the clock of the DS closer to the first high beep.");
        }
        if (hits[0].delay_off % 2 != 0){
            env.log(
                "The delay is odd where you wanted an even one, or the other way around. If that keeps happening, choose a seed with the "
                "other kind of delay.",
                COLOR_ORANGE
            );
        }
    }

private:
    StaticTextOption HOW_TO;
    StringOption TIME;
    SimpleIntegerOption<uint32_t> DELAY;
    SimpleIntegerOption<int32_t> CORRECTION;
    StringOption SEEN;
    BooleanCheckBoxOption POKERUS;
    SimpleIntegerOption<uint32_t> SECONDS_AROUND;
    SimpleIntegerOption<uint32_t> DELAY_AROUND;
};
std::unique_ptr<ComputerProgramInstance> WhichSeed_Descriptor::make_instance() const{
    return std::make_unique<WhichSeed>();
}


}   //  namespace



PokemonDSList::PokemonDSList()
    : PanelListDescriptor(LIST_NAME)
{
    m_icon = QImage_to_ImageRGB32(ClaudePlays::make_game_card(LIST_NAME, qRgb(0x3c, 0x5a, 0xa8)));
}
std::vector<PanelEntry> PokemonDSList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- On a DS or a 3DS (experimental) ----");
    ret.emplace_back(std::make_unique<SeedFinder_Descriptor>());
    ret.emplace_back(std::make_unique<TimedStart_Descriptor>());
    ret.emplace_back(std::make_unique<WhichSeed_Descriptor>());
    return ret;
}
size_t program_count(){
    return 3;
}



//
//  Tests
//

namespace{

class Test_PokemonDS_Seeds : public UnitTest{
public:
    Test_PokemonDS_Seeds()
        : UnitTest("AIPlaysAll::PokemonDS - seeds")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  The two generators, by numbers that are known of them.
        uint32_t state = 0;
        std::vector<uint32_t> numbers;
        for (int c = 0; c < 4; c++){
            state = next_state(state);
            numbers.emplace_back(state >> 16);
        }
        check(numbers == std::vector<uint32_t>{0x0000, 0xE97E, 0x5271, 0x31B0}, "the generator");
        std::mt19937 twister;
        twister.discard(9999);
        check(twister() == 4123659995u, "the twister");

        //  The seed: month times day and minutes and seconds, hour, year and delay.
        const ClockTime time{2009, 6, 20, 14, 35, 41};
        check(seed_at(time, 650) == 0xC40E0293, "a seed: " + hex(seed_at(time, 650)));
        check(seed_at(ClockTime{2010, 12, 31, 23, 59, 59}, 700) == 0xEA1702C6, "a seed over 256");
        check(time.to_str() == "2009-06-20 14:35:41", "the text of a time");
        const std::optional<ClockTime> parsed = ClockTime::parse(" 2009-6-20 14:35:41 ");
        check(parsed && parsed->to_str() == time.to_str(), "reading a time");
        check(!ClockTime::parse("2009-02-30 14:35:41") && !ClockTime::parse("14:35") && !ClockTime::parse("2009-06-20 24:00:00"), "wrong times");
        check(time.later(20) && time.later(20)->to_str() == "2009-06-20 14:36:01", "a later time");
        check(!ClockTime{2009, 6, 20, 0, 0, 10}.later(-11), "not the day before");

        //  What is found gives what was asked, on the date and time that is said.
        Wish wish;
        wish.shiny = std::pair<uint16_t, uint16_t>((uint16_t)12345, (uint16_t)54321);
        wish.nature = 15;
        wish.least_delay = 600;
        wish.most_delay = 700;
        wish.most_advances = 60;
        const std::vector<Found> found = find_seeds(wish, 5);
        check(found.size() == 5, "shiny ones: " + std::to_string(found.size()));
        uint32_t last = 0;
        for (const Found& one : found){
            const DsPokemon pokemon = pokemon_at(seed_at(one.time, one.delay), one.advances);
            check(seed_at(one.time, one.delay) == one.seed, "the time belongs to the seed");
            check(is_shiny(pokemon.pid, 12345, 54321) && pokemon.nature == 15, "a shiny Modest one");
            check(one.advances >= last && one.advances <= 60 && one.delay >= 600 && one.delay <= 700, "in order, and within what was asked");
            check(ClockTime::parse(one.time.to_str()).has_value(), "a date that exists");
            last = one.advances;
        }
        wish.shiny.reset();
        wish.nature = -1;
        wish.least_ivs = {28, 28, 28, 28, 28, 28};
        for (const Found& one : find_seeds(wish, 3)){
            const XdStats ivs = pokemon_at(one.seed, one.advances).ivs;
            check(*std::min_element(ivs.begin(), ivs.end()) >= 28, "strong ones");
        }
        //  Every seed has a time.
        for (uint32_t top = 0; top < 256; top++){
            check(seed_at(time_for(top, 2009, 5), 0) >> 24 == top, "a time for each seed");
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

class Test_PokemonDS_Timing : public UnitTest{
public:
    Test_PokemonDS_Timing()
        : UnitTest("AIPlaysAll::PokemonDS - the moments")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        check(fabs(DS_RATE - 59.8261) < 0.0001 && fabs(GBA_ON_DS_RATE - 59.6555) < 0.0001 && fabs(GBA_RATE - 59.7275) < 0.0001, "the rates");

        //  A player whose DS takes "lost" ms before it counts, and the correction.
        for (const int second : {0, 5, 41, 59}) for (const uint32_t delay : {400u, 650u, 5000u}) for (const double lost : {0., 90., -250.}){
            double correction = 0;
            for (int tries = 0; tries < 2; tries++){
                const Plan plan = make_plan(second, delay, correction, 20);
                check(plan.start >= 20 && plan.press > plan.start, "in order");
                const double clock = plan.press - 60 * plan.minutes_before;
                check((int)floor(clock) == second, "the second is right");
                const int came = (int)floor((plan.press - plan.start + lost / 1000) * DS_RATE + 0.5);
                if (tries == 1){
                    check(std::abs(came - (int)delay) <= 1, "after the correction: " + std::to_string(came) + " for " + std::to_string(delay));
                }
                correction += (came - (int)delay) * 1000 / DS_RATE;
            }
        }
        const Plan start_only = make_plan(41, 0, 0, 20);
        check(start_only.press == 0 && fabs(start_only.start - 41.5) < 1e-6, "only the start");

        //  What was seen says which one it was.
        const ClockTime time{2009, 6, 20, 14, 30, 41};
        const uint32_t came = seed_at(*time.later(1), 650 + 37);
        const auto found = [&](const std::string& seen, size_t skipped){
            const std::vector<Hit> hits = find_hits(time, 650, 2, 200, seen, true);
            return std::any_of(hits.begin(), hits.end(), [&](const Hit& hit){
                return hit.seed == came && hit.seconds_off == 1 && hit.delay_off == 37 && hit.skipped <= skipped;
            }) && hits.size() <= 3;
        };
        check(found(coin_tosses(came, 16), 0), "from the coin");
        check(found(elm_calls(came, 0, 14, true), 0), "from the calls");
        check(found(elm_calls(came, 3, 14, true), 3), "from the calls, with some that roam");
        check(find_hits(time, 650, 2, 200, "nothing", true).empty() == false, "letters in a word count");
        check(find_hits(time, 650, 2, 200, "", true).empty(), "nothing seen");
        check(elm_calls(came, 0, 50, false).find('P') == std::string::npos, "no Pokerus");

        const std::optional<std::vector<TimedButton>> buttons = parse_buttons("8.5 a, 6 START");
        check(buttons && buttons->size() == 2 && (*buttons)[0].button == "START" && (*buttons)[1].at == 8.5 && (*buttons)[1].button == "A", "buttons");
        check(parse_buttons("") && parse_buttons("")->empty() && !parse_buttons("START 6") && !parse_buttons("6 JUMP"), "wrong buttons");

        const QByteArray sound = tone(660, 70);
        check(sound.startsWith("RIFF") && sound.size() == 44 + 2 * 3087, "a tone");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_PokemonDS(UnitTestDatabase& database){
    database.add<Test_PokemonDS_Seeds>();
    database.add<Test_PokemonDS_Timing>();
}



}
}
}
