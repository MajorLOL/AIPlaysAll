/*  AIPlaysAll: shiny hunting in Pokemon Gold, Silver and Crystal (mGBA only)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonFramework/VideoPipeline/VideoSession.h"
#include "CommonFramework/VideoPipeline/VideoSourceDescriptor.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll_MgbaBuiltIn.h"
#include "AIPlaysAll_ShinyClip.h"
#include "AIPlaysAll_Gen2Shiny.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;
using namespace Gen2Memory;



//
//  The hunt
//

namespace{

//  How long one try may take, and how many tries in a row may come to nothing.
struct Patience{
    uint32_t frames;
    uint32_t tries;
};
Patience patience(Gen2Method method){
    switch (method){
    case Gen2Method::PRESS_A:
    case Gen2Method::WALK_UP:
    case Gen2Method::DAY_CARE:
        //  Two minutes of the game: longer than any talk before a gift.
        return {7200, 3};
    case Gen2Method::TURN:
    case Gen2Method::FISH:
        //  Five minutes: some hundreds of turns.
        return {18000, 2};
    case Gen2Method::HEADBUTT:
        //  Not every tree gives something each time.
        return {1800, 25};
    }
    return {7200, 3};
}

//  From the title to the player who can walk, with A.
const uint32_t LOAD_FRAMES = 5400;

//  The same Pokemon with the same DVs so many times in a row is no chance.
const uint32_t MOST_SAME = 5;
const char* const ALWAYS_THE_SAME =
    "Every try gives the same Pokemon: from where you pressed Start the game goes on by itself, so the presses change "
    "nothing. Begin where the game waits for you, before the talk or the steps that lead to it.";

bool passes_on(const Dvs& parent, const Dvs& wanted){
    return parent.defense == wanted.defense && (parent.special & 7) == (wanted.special & 7);
}

const Dvs ALL_15{15, 15, 15, 15};

const uint8_t NIDORAN_FEMALE = 29;
const uint8_t NIDORAN_MALE = 32;

std::string mon_name(uint8_t species){
    const std::string name = species_name(species);
    return name.empty() ? "Pokemon #" + std::to_string(species) : name;
}

}

bool gen2_egg_can_have(
    uint8_t species_1, const Dvs& parent_1,
    uint8_t species_2, const Dvs& parent_2,
    uint8_t egg,
    const Dvs& wanted
){
    if (species_1 == DITTO){
        return passes_on(parent_1, wanted);
    }
    if (species_2 == DITTO){
        return passes_on(parent_2, wanted);
    }
    const Gender gender = gender_of(egg, wanted);
    if (gender == Gender::NONE){
        //  Nothing is passed on then. (Only a Ditto has such eggs.)
        return true;
    }
    const bool first_is_mother = gender_of(species_1, parent_1) == Gender::FEMALE;
    const bool from_first = (gender == Gender::MALE) == first_is_mother;
    return passes_on(from_first ? parent_1 : parent_2, wanted);
}

namespace{

//  How many of the eight shinies an egg of these two can be. Each of those comes
//  in 1 of 512 eggs: the Attack, the Speed and the upper part of the Special are
//  left to chance.
uint32_t shiny_eggs(
    uint8_t species_1, const Dvs& parent_1,
    uint8_t species_2, const Dvs& parent_2,
    uint8_t egg
){
    uint32_t count = 0;
    for (uint8_t attack = 0; attack < 16; attack++){
        const Dvs dvs{attack, 10, 10, 10};
        if (dvs.is_shiny() && gen2_egg_can_have(species_1, parent_1, species_2, parent_2, egg, dvs)){
            count++;
        }
    }
    return count;
}

}


Gen2Hunt::Gen2Hunt(Gen2Console& console, const Gen2HuntOptions& options)
    : m_console(console)
    , m_options(options)
    , m_where(addresses(options.version))
    , m_read([&console](uint32_t address, size_t bytes){ return console.read(address, bytes); })
    , m_random(options.seed)
{}

uint32_t Gen2Hunt::random(uint32_t least, uint32_t most){
    //  (The standard's distributions differ from compiler to compiler.)
    return least + (uint32_t)(m_random() % (most - least + 1));
}
void Gen2Hunt::run(uint16_t keys, uint32_t frames){
    m_console.run(keys, frames);
    m_frames += frames;
}
void Gen2Hunt::tap(uint16_t key){
    run(key, random(3, 5));
    run(0, random(4, 8));
}
uint8_t Gen2Hunt::byte(uint32_t address){
    const std::vector<uint8_t> data = m_console.read(address, 1);
    return data.empty() ? (uint8_t)0 : data[0];
}
bool Gen2Hunt::is_wanted(const Gen2Found& found) const{
    return found.dvs.is_shiny() || (m_options.perfect && found.dvs.is_perfect());
}

bool Gen2Hunt::wait_for_clock(uint16_t key, uint32_t frames){
    const uint64_t end = m_frames + frames;
    uint64_t last = read_play_time(m_read, m_where);
    uint64_t at = m_frames;
    uint32_t goes_on = 0;
    uint32_t full = 0;
    while (m_frames < end){
        if (key != 0){
            tap(key);
        }else{
            run(0, 8);
        }
        const uint64_t now = read_play_time(m_read, m_where);
        const uint64_t ran = m_frames - at;
        at = m_frames;
        //  When a save is loaded the time jumps; in the game it goes on with
        //  the frames.
        goes_on = now > last && now - last <= ran + 2 ? goes_on + 1 : 0;
        full = now >= MOST_PLAY_TIME ? full + 1 : 0;
        last = now;
        if (goes_on >= 2 || full >= 20){
            return true;
        }
    }
    return false;
}

std::string Gen2Hunt::begin(){
    m_start = m_console.state();
    if (m_start.empty()){
        return "The built-in mGBA cannot keep the state of the game.";
    }
    if (m_options.again == Gen2Again::SAVE){
        m_console.reset();
        m_base = m_console.state();
        return "";
    }

    m_base = m_start;
    if (!wait_for_clock(0, 240)){
        back_to_start();
        return
            "The game is not being played yet: its play time stands still. Load your save and stand where the hunt "
            "has to begin, or let the program begin from your save.";
    }
    std::string problem;
    const uint8_t mode = byte(m_where.battle_mode);
    const std::optional<std::vector<PartyMon>> party = read_party(m_read, m_where);
    if (mode == 1 || mode == 2){
        problem = "The game is in a battle. Finish it first, and begin where the next Pokemon can come.";
    }else if (!party){
        problem = "The party could not be read from the game. Is it the original English game?";
    }else if (m_options.method == Gen2Method::PRESS_A && party->size() >= PARTY_SIZE){
        problem = "Your party is full. Put one Pokemon in the PC first: a gift has to have a place in the party.";
    }else if (m_options.method != Gen2Method::PRESS_A && party->empty()){
        problem = "You have no Pokemon yet.";
    }
    m_party = party ? (uint8_t)party->size() : (uint8_t)0;
    if (!problem.empty() || m_options.again == Gen2Again::MOMENT){
        back_to_start();
    }
    return problem;
}

bool Gen2Hunt::back_to_start(){
    return !m_start.empty() && m_console.set_state(m_start);
}


bool Gen2Hunt::in_battle(std::optional<Gen2Found>& found){
    const uint8_t mode = byte(m_where.battle_mode);
    if (mode == 2){
        m_why = "A trainer's battle began.";
        return true;
    }
    if (mode != 1){
        return false;
    }
    //  The game says that a battle begins before it makes the Pokemon.
    std::optional<Gen2Found> last;
    uint32_t same = 0;
    for (uint32_t c = 0; c < 300; c++){
        run(0, 2);
        if (byte(m_where.battle_mode) != 1){
            return false;
        }
        std::optional<Gen2Found> now;
        if (const std::optional<BattleMon> mon = decode_battle_mon(m_console.read(m_where.enemy_mon, BATTLE_MON_BYTES))){
            now = Gen2Found{Gen2Found::Where::BATTLE, mon->species, false, mon->level, mon->dvs};
        }
        same = now && now == last ? same + 1 : 0;
        last = now;
        if (same >= 4){
            found = last;
            return true;
        }
    }
    cannot_read("A battle began, but its Pokemon");
    return true;
}

void Gen2Hunt::cannot_read(std::string what){
    m_why = std::move(what) +
        " could not be read from the game. The program stopped right there: look for yourself whether it is shiny.";
    m_stop = true;
    m_keep = true;
}

std::optional<Gen2Found> Gen2Hunt::wait_for_gift(uint8_t party_before){
    //  The game counts the new Pokemon first and fills it in after that.
    std::optional<Gen2Found> last;
    uint32_t same = 0;
    for (uint32_t c = 0; c < 80; c++){
        run(0, 3);
        std::optional<Gen2Found> now;
        const std::optional<std::vector<PartyMon>> party = read_party(m_read, m_where);
        if (party && party->size() == (size_t)party_before + 1){
            const PartyMon& mon = party->back();
            now = Gen2Found{Gen2Found::Where::PARTY, mon.species, mon.egg, mon.level, mon.dvs};
        }
        same = now && now == last ? same + 1 : 0;
        last = now;
        if (same >= 5){
            return last;
        }
    }
    cannot_read("Something joined the party, but it");
    return std::nullopt;
}

std::optional<Gen2Found> Gen2Hunt::press_a(uint32_t frames){
    const bool gifts = m_options.method == Gen2Method::PRESS_A;
    const uint64_t end = m_frames + frames;
    if (m_options.method == Gen2Method::WALK_UP){
        run(Gen2Console::KEY_UP, random(45, 75));
    }
    const uint8_t before = byte(m_where.party_count);
    std::optional<Gen2Found> found;
    while (m_frames < end){
        tap(Gen2Console::KEY_A);
        if (in_battle(found)){
            return found;
        }
        const uint8_t party = gifts ? byte(m_where.party_count) : before;
        if (party > before && party <= PARTY_SIZE){
            return wait_for_gift(before);
        }
    }
    m_why =
        m_options.method == Gen2Method::WALK_UP
        ? "No battle began. Stand one step below the door, and try it once by hand."
        : gifts
        ? "No Pokemon came with A. Stand in front of the Pokemon or the person, so that pressing A is all it takes, "
          "and try it once by hand: maybe the story does not give it yet, or it was taken already."
        : "No Pokemon came out of the tree. Stand in front of a tree that can be headbutted, with a Pokemon in your "
          "party that knows Headbutt.";
    return std::nullopt;
}

std::optional<Gen2Found> Gen2Hunt::turn(uint32_t frames){
    //  In the order of the game's own directions.
    const uint16_t KEYS[4] = {
        Gen2Console::KEY_DOWN, Gen2Console::KEY_UP, Gen2Console::KEY_LEFT, Gen2Console::KEY_RIGHT,
    };
    const uint64_t end = m_frames + frames;
    std::optional<Gen2Found> found;
    while (m_frames < end){
        const uint8_t facing = (uint8_t)((byte(m_where.player_direction) >> 2) & 3);
        const uint8_t to = (uint8_t)((facing + random(1, 3)) & 3);
        //  Let go as soon as the player turns: longer is a step.
        bool turned = false;
        for (uint32_t c = 0; c < 24 && !turned; c++){
            run(KEYS[to], 1);
            turned = ((byte(m_where.player_direction) >> 2) & 3) == to;
        }
        run(0, random(10, 18));
        if (in_battle(found)){
            return found;
        }
        if (!turned){
            //  A text (someone calls), or a battle that is about to begin.
            tap(Gen2Console::KEY_B);
            if (in_battle(found)){
                return found;
            }
        }
    }
    m_why =
        "No wild Pokemon came. Stand in tall grass, in a cave or on the water, with room to turn, and without a "
        "Repel.";
    return std::nullopt;
}

std::optional<Gen2Found> Gen2Hunt::fish(uint32_t frames){
    const uint64_t end = m_frames + frames;
    std::optional<Gen2Found> found;
    while (m_frames < end){
        tap(Gen2Console::KEY_SELECT);
        run(0, random(20, 30));
        for (uint32_t c = 0; c < 10; c++){
            //  B goes on with a text, and does nothing when there is none.
            tap(Gen2Console::KEY_B);
            if (in_battle(found)){
                return found;
            }
        }
    }
    m_why =
        "Nothing was hooked. Stand in front of the water, with a rod registered for SELECT (in the PACK: the rod, "
        "SEL).";
    return std::nullopt;
}

std::optional<Gen2Found> Gen2Hunt::read_egg(){
    //  The mark is there before the egg, and the level is the last of it.
    if ((byte(m_where.day_care_man) & DAY_CARE_COMPATIBLE) == 0){
        return std::nullopt;
    }
    const std::vector<uint8_t> data = m_console.read(m_where.egg_mon, BOX_MON_BYTES);
    if (data.size() < BOX_MON_BYTES || data[0] == 0 || data[0] > LAST_SPECIES || data[31] != EGG_LEVEL){
        return std::nullopt;
    }
    return Gen2Found{Gen2Found::Where::DAY_CARE, data[0], true, data[31], decode_dvs(data[21], data[22])};
}

std::optional<Gen2Found> Gen2Hunt::day_care(uint32_t frames){
    //  Maybe the egg that is already to come is the one.
    if (const std::optional<Gen2Found> egg = read_egg(); egg && is_wanted(*egg)){
        return egg;
    }
    const std::vector<uint8_t> before = m_console.read(m_where.egg_mon, BOX_MON_BYTES);
    //  The one that is to be handed over: the first of the party. But the cursor
    //  in the party begins on the Pokemon that was picked last (wPartyMenuCursor:
    //  InitPartyMenuWithCancel in pret/pokecrystal's party_menu.asm).
    const std::vector<uint8_t> meant = m_console.read(m_where.party_mons, BOX_MON_BYTES);
    const struct{ uint16_t has_it; uint16_t mon; } PLACES[2] = {
        {m_where.day_care_man, m_where.breed_mon_1},
        {m_where.day_care_lady, m_where.breed_mon_2},
    };
    bool taken[2] = {};
    for (size_t c = 0; c < 2; c++){
        taken[c] = (byte(PLACES[c].has_it) & DAY_CARE_HAS_MON) != 0;
    }
    m_other_parent.clear();

    const uint64_t end = m_frames + frames;
    while (m_frames < end){
        tap(Gen2Console::KEY_A);
        for (size_t c = 0; c < 2; c++){
            if (taken[c] || (byte(PLACES[c].has_it) & DAY_CARE_HAS_MON) == 0){
                continue;
            }
            taken[c] = true;
            const std::vector<uint8_t> got = m_console.read(PLACES[c].mon, BOX_MON_BYTES);
            //  Up to the DVs: the owner and the experience tell two of a kind
            //  apart as well.
            if (
                got.size() == BOX_MON_BYTES && meant.size() == BOX_MON_BYTES &&
                !std::equal(got.begin(), got.begin() + 23, meant.begin())
            ){
                m_other_parent = std::format(
                    "The Day Care got {} ({}) instead of the first of your party, {} ({}): the game offers the Pokemon "
                    "on which the cursor was last. Open the party, put the cursor on the first one, close it with B "
                    "and start again.",
                    mon_name(got[0]), decode_dvs(got[21], got[22]).words(),
                    mon_name(meant[0]), decode_dvs(meant[21], meant[22]).words()
                );
            }
        }
        if (m_console.read(m_where.egg_mon, BOX_MON_BYTES) == before){
            if (!m_other_parent.empty()){
                //  The game makes the egg only after another text.
                m_why = m_other_parent;
                m_stop = true;
                return std::nullopt;
            }
            continue;
        }
        std::optional<Gen2Found> last;
        uint32_t same = 0;
        for (uint32_t c = 0; c < 80; c++){
            run(0, 2);
            const std::optional<Gen2Found> now = read_egg();
            same = now && now == last ? same + 1 : 0;
            last = now;
            if (same >= 4){
                return last;
            }
        }
        cannot_read("A new egg is to come, but it");
        return std::nullopt;
    }
    m_why =
        "The Day Care got no new egg to come. Stand in front of the man or the lady of the Day Care while the first "
        "parent is there, with the second one first in your party and the cursor of the party on it, or in front of "
        "the man when he has an egg for you. The two have to be able to have an egg.";
    return std::nullopt;
}

std::string Gen2Hunt::look_at_parents(uint8_t egg){
    if (!m_other_parent.empty()){
        return m_other_parent;
    }
    const std::vector<uint8_t> one = m_console.read(m_where.breed_mon_1, BOX_MON_BYTES);
    const std::vector<uint8_t> two = m_console.read(m_where.breed_mon_2, BOX_MON_BYTES);
    if (one.size() < BOX_MON_BYTES || two.size() < BOX_MON_BYTES){
        return "";
    }
    const Dvs dvs_1 = decode_dvs(one[21], one[22]);
    const Dvs dvs_2 = decode_dvs(two[21], two[22]);
    const auto can = [&](uint8_t species){
        return
            shiny_eggs(one[0], dvs_1, two[0], dvs_2, species) > 0 ||
            (m_options.perfect && gen2_egg_can_have(one[0], dvs_1, two[0], dvs_2, species, ALL_15));
    };
    //  The eggs of a female Nidoran are of both kinds: the next one can be of
    //  the other.
    const bool nidoran = egg == NIDORAN_FEMALE || egg == NIDORAN_MALE;
    if (can(egg) || (nidoran && (can(NIDORAN_FEMALE) || can(NIDORAN_MALE)))){
        return "";
    }

    std::string why = std::format(
        "An egg of these two can never be shiny. It gets its Defense and a part of its Special from one parent: with a "
        "Ditto from the Ditto, otherwise a son from his mother and a daughter from her father. That one needs Defense "
        "10 and Special 2 or 10. Yours: {} ({}) and {} ({}).",
        mon_name(one[0]), dvs_1.words(), mon_name(two[0]), dvs_2.words()
    );
    if (one[0] != DITTO && two[0] != DITTO){
        const Dvs shiny{10, 10, 10, 10};
        const bool first = passes_on(dvs_1, shiny);
        if (first || passes_on(dvs_2, shiny)){
            //  The father is no use where females have a low Attack, the mother
            //  where there are only females.
            why += gender_of(first ? one[0] : two[0], first ? dvs_1 : dvs_2) == Gender::MALE
                ? " The father has them, but a female " + mon_name(egg) + " is never shiny."
                : " The mother has them, but " + mon_name(egg) + " has no sons.";
        }
    }
    return why + " The surest way is a Ditto that has them. (A shiny Ditto always does.)";
}

std::string Gen2Hunt::run_away(){
    const uint64_t end = m_frames + 10800;
    while (byte(m_where.battle_mode) != 0){
        if (m_frames >= end){
            return "The player cannot get away from this battle. It is still going on.";
        }
        const std::optional<BattleMon> own = decode_battle_mon(m_console.read(m_where.battle_mon, BATTLE_MON_BYTES));
        if (own && own->hp * 4 < own->max_hp){
            return
                "Your Pokemon has little HP left, so the program stopped. The battle is still going on. (Going back to "
                "where you pressed Start instead of running away costs no HP.)";
        }
        //  B goes on with a text and does nothing in the menu, whose RUN is at
        //  the bottom right. A only when the cursor is there.
        tap(Gen2Console::KEY_B);
        if (byte(m_where.menu_cursor_y) != 2){
            tap(Gen2Console::KEY_DOWN);
        }
        if (byte(m_where.menu_cursor_y + 1u) != 2){
            tap(Gen2Console::KEY_RIGHT);
        }
        if (byte(m_where.menu_cursor_y) == 2 && byte(m_where.menu_cursor_y + 1u) == 2){
            tap(Gen2Console::KEY_A);
        }
    }
    run(0, random(20, 40));
    return "";
}

Gen2Try Gen2Hunt::next(){
    Gen2Try ret;
    const auto stop = [&](std::string why){
        ret.outcome = Gen2Try::Outcome::STOP;
        ret.why = std::move(why);
        return ret;
    };

    m_tries++;
    if (m_options.again == Gen2Again::RUN_AWAY){
        const std::string problem = run_away();
        if (!problem.empty()){
            return stop(problem);
        }
    }else{
        if (!m_console.set_state(m_base)){
            return stop("The game could not be put back to where the try begins.");
        }
        //  Each try begins later than the one before it: by more when there are
        //  more presses, which can make up for the difference.
        run(0, m_options.again == Gen2Again::SAVE ? random(10, 30) : random(4, 14));
        if (
            m_options.again == Gen2Again::MOMENT &&
            (byte(m_where.battle_mode) != 0 || byte(m_where.party_count) != m_party)
        ){
            return stop(ALWAYS_THE_SAME);
        }
        m_base = m_console.state();
    }
    if (m_options.again == Gen2Again::SAVE){
        if (!wait_for_clock(Gen2Console::KEY_A, m_options.frames != 0 ? m_options.frames : LOAD_FRAMES)){
            return stop("The game did not go on from a save. Save the game where the hunt has to begin first.");
        }
        if (m_options.method == Gen2Method::PRESS_A && byte(m_where.party_count) >= PARTY_SIZE){
            return stop(
                "The party in your save is full. Put one Pokemon in the PC first and save: a gift has to have a place "
                "in the party."
            );
        }
    }

    m_why.clear();
    m_stop = false;
    m_keep = false;
    Patience most = patience(m_options.method);
    if (m_options.frames != 0){
        most.frames = m_options.frames;
    }
    switch (m_options.method){
    case Gen2Method::PRESS_A:
    case Gen2Method::WALK_UP:
    case Gen2Method::HEADBUTT:
        ret.found = press_a(most.frames);
        break;
    case Gen2Method::TURN:
        ret.found = turn(most.frames);
        break;
    case Gen2Method::FISH:
        ret.found = fish(most.frames);
        break;
    case Gen2Method::DAY_CARE:
        ret.found = day_care(most.frames);
        break;
    }

    if (!ret.found){
        m_nothing++;
        ret.why = m_why;
        ret.keep = m_keep;
        //  Out of a trainer's battle there is no running.
        const bool stuck = m_options.again == Gen2Again::RUN_AWAY && byte(m_where.battle_mode) != 0;
        ret.outcome =
            m_stop || m_nothing >= most.tries || stuck
            ? Gen2Try::Outcome::STOP : Gen2Try::Outcome::NOTHING;
        return ret;
    }
    m_nothing = 0;
    if (is_wanted(*ret.found)){
        ret.outcome = Gen2Try::Outcome::WANTED;
        return ret;
    }
    ret.outcome = Gen2Try::Outcome::MET;
    if (m_options.method == Gen2Method::DAY_CARE){
        const std::string problem = look_at_parents(ret.found->species);
        if (!problem.empty()){
            return stop(problem);
        }
    }
    m_same = m_last == ret.found ? m_same + 1 : 0;
    m_last = ret.found;
    if (m_same >= MOST_SAME){
        return stop(ALWAYS_THE_SAME);
    }
    return ret;
}



//
//  The programs
//

namespace{

//  The game in the built-in mGBA, played by a program: for the hunt.
class DrivenGame final : public Gen2Console{
public:
    //  "speed": how many times as fast as the console; 0: as fast as it goes.
    //  "check" is called now and then, and throws to end the hunt.
    DrivenGame(
        std::unique_ptr<MgbaBuiltIn::Drive> drive, CancellableScope& scope,
        double speed, std::function<void()> check
    )
        : m_drive(std::move(drive))
        , m_scope(scope)
        , m_frames_per_second(speed * FRAMES_PER_SECOND)
        , m_check(std::move(check))
        , m_paced_from(current_time())
        , m_checked(m_paced_from)
    {
        if (speed <= 0){
            //  A thousand frames a second and more: some hundreds are enough to
            //  show 60 of them.
            m_drive->skip_pictures(7);
        }
    }

    virtual void run(uint16_t keys, uint32_t frames) override{
        const uint32_t most = m_frames_per_second > 0 ? 1 : 8;
        while (frames > 0){
            m_scope.throw_if_cancelled();
            const uint32_t some = std::min(frames, most);
            m_drive->run(keys, some);
            frames -= some;
            const WallClock now = current_time();
            if (now < m_checked || now - m_checked >= std::chrono::milliseconds(500)){
                m_checked = now;
                if (m_check){
                    m_check();
                }
            }
            if (m_frames_per_second <= 0){
                continue;
            }
            m_paced += some;
            const WallClock due = m_paced_from + std::chrono::microseconds(
                (int64_t)((double)m_paced * 1000000 / m_frames_per_second)
            );
            if (due > now + std::chrono::seconds(1) || due < now - std::chrono::milliseconds(200)){
                //  The clock of the computer was set, or it could not keep up.
                m_paced_from = now;
                m_paced = 0;
            }else if (due > now){
                m_scope.wait_until(due);
            }
        }
    }
    virtual std::vector<uint8_t> read(uint32_t address, size_t bytes) override{
        return m_drive->read(address, bytes, address >= 0xD000 && address < 0xE000 ? 1 : -1);
    }
    virtual void reset() override{
        m_drive->reset();
    }
    virtual std::vector<uint8_t> state() override{
        return m_drive->state();
    }
    virtual bool set_state(const std::vector<uint8_t>& state) override{
        return m_drive->set_state(state);
    }

private:
    static constexpr double FRAMES_PER_SECOND = 59.7275;

    std::unique_ptr<MgbaBuiltIn::Drive> m_drive;
    CancellableScope& m_scope;
    const double m_frames_per_second;
    const std::function<void()> m_check;
    WallClock m_paced_from;
    uint64_t m_paced = 0;
    WallClock m_checked;
};

//  Puts the user's game back, unless it ended with a find.
class GoBack{
public:
    explicit GoBack(Gen2Hunt& hunt)
        : m_hunt(hunt)
    {}
    ~GoBack(){
        try{
            if (m_armed){
                m_hunt.back_to_start();
            }
        }catch (...){}
    }
    GoBack(const GoBack&) = delete;
    void operator=(const GoBack&) = delete;

    void leave_it(){ m_armed = false; }

private:
    Gen2Hunt& m_hunt;
    bool m_armed = true;
};

std::string found_name(const Gen2Found& found){
    return mon_name(found.species) + (found.egg ? " (egg)" : "");
}
std::string found_words(const Gen2Found& found){
    return std::format("{} Lv {}: {}", found_name(found), found.level, found.dvs.words());
}
const char* what_now(Gen2Found::Where where){
    switch (where){
    case Gen2Found::Where::BATTLE:
        return "The battle waits for you: catch it yourself. No ball was thrown.";
    case Gen2Found::Where::PARTY:
        return "It is in your party: go on with the text yourself, and save.";
    case Gen2Found::Where::DAY_CARE:
        return
            "It is still to come: leave both parents at the Day Care, walk until the man outside has the egg, take it "
            "and hatch it.";
    }
    return "";
}

const char* const NEEDS_MGBA =
    "This program needs the built-in mGBA with your own English Pokemon Gold, Silver or Crystal: it reads from the game "
    "whether a Pokemon is shiny.\n\n"
    "Under Video Input, pick \"Built-in mGBA (experimental)\" and choose the file of your game (.gbc); as the "
    "controller, \"TCP: mGBA Link\" with its default address.";

double speed_of(Gen2Speed speed){
    switch (speed){
    case Gen2Speed::FASTEST:    return 0;
    case Gen2Speed::FOUR_TIMES: return 4;
    case Gen2Speed::CONSOLE:    return 1;
    }
    return 0;
}

}


struct Gen2ShinyDescriptor::Stats : public StatsTracker{
    Stats()
        : tries(m_stats["Tries"])
        , shinies(m_stats["Shinies"])
        , nothing(m_stats["Nothing Came"])
    {
        m_display_order.emplace_back("Tries");
        m_display_order.emplace_back("Shinies");
        m_display_order.emplace_back("Nothing Came", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& tries;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& nothing;
};
std::unique_ptr<StatsTracker> Gen2ShinyDescriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}

Gen2ShinyDescriptor::Gen2ShinyDescriptor(std::string identifier, std::string name, std::string description)
    : SingleSwitchProgramDescriptor(
        std::move(identifier),
        Pokemon::STRING_POKEMON + " GSC", std::move(name),
        "",
        std::move(description),
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}


Gen2ShinyProgram::Gen2ShinyProgram(std::string how_to)
    : HOW_TO(std::move(how_to))
    , SETUP(
        "<b>What it needs:</b> no console, capture card or board, but your own English Pokemon Gold, Silver or Crystal "
        "in the built-in mGBA. Under Video Input, pick <i>Built-in mGBA (experimental)</i> and choose the file of your "
        "game (.gbc); as the controller, <i>TCP: mGBA Link</i> with its default address.<br><br>"
        "Whether a Pokemon is shiny is read from the memory of the game: nothing is changed there. The program throws "
        "no ball and does not save. When you stop it, your game goes back to where it was when you pressed Start, "
        "unless it ran from battles.<br><br>"
        "Experimental: tested with a small game made for it, not with the real games yet. A shiny is normally 1 in 8192: "
        "let it run for hours."
    )
    , PERFECT(
        "<b>Also stop for perfect DVs:</b><br>Attack, Defense, Speed and Special 15. (Such a Pokemon is never shiny.)",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , SPEED(
        "<b>Speed:</b><br>How fast the game runs during the hunt. As fast as it goes takes one core of the processor.",
        {
            {Gen2Speed::FASTEST,    "fastest",  "As fast as the computer can"},
            {Gen2Speed::FOUR_TIMES, "4x",       "4x"},
            {Gen2Speed::CONSOLE,    "1x",       "1x (the console's own)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Gen2Speed::FASTEST
    )
    , NOTIFICATION_SHINY(
        "Shiny Found",
        true, true, ImageAttachmentMode::JPG,
        {"Notifs", "Showcase"}
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_SHINY,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_STATIC(SETUP);
}
void Gen2ShinyProgram::add_last_options(){
    PA_ADD_OPTION(PERFECT);
    PA_ADD_OPTION(SPEED);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void Gen2ShinyProgram::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    Gen2ShinyDescriptor::Stats& stats = env.current_stats<Gen2ShinyDescriptor::Stats>();

    const std::shared_ptr<MgbaBuiltIn> emulator = running_builtin_mgba();
    const auto shows_it = [&env, &emulator]{
        const VideoSession* const video = dynamic_cast<const VideoSession*>(&env.console.video());
        return
            emulator && emulator->ok() && running_builtin_mgba() == emulator &&
            (video == nullptr || video->descriptor()->type == VideoSourceType::MgbaBuiltIn);
    };
    if (!shows_it()){
        throw UserSetupError(env.console, NEEDS_MGBA);
    }
    std::unique_ptr<MgbaBuiltIn::Drive> drive = emulator->drive();
    if (!drive){
        throw UserSetupError(env.console, "Another program already plays the game in the built-in mGBA. Stop that one first.");
    }

    const Cartridge cartridge = read_cartridge(drive->read(HEADER_ADDRESS, HEADER_BYTES));
    if (!cartridge.version){
        throw UserSetupError(env.console, cartridge.problem + "\n\n" + NEEDS_MGBA);
    }
    env.log(
        std::format(
            "The game: Pokemon {} ({}, revision {}, checksum {:04X}). Experimental.",
            version_name(*cartridge.version), cartridge.code, cartridge.revision, cartridge.checksum
        ),
        COLOR_BLUE
    );

    Gen2HuntOptions options;
    options.version = *cartridge.version;
    options.method = method();
    options.again = again();
    options.perfect = PERFECT;
    options.seed = std::random_device()();

    const ShinyClipScope clip(env.console);
    std::optional<Gen2Found> found;
    uint64_t tries = 0;
    {
        DrivenGame game(std::move(drive), scope, speed_of(SPEED), [&]{
            if (!shows_it()){
                throw UserSetupError(
                    env.console,
                    "The Video Input was changed while this program ran, so it stopped. Leave it on the built-in mGBA "
                    "until the program is done."
                );
            }
        });
        Gen2Hunt hunt(game, options);
        const std::string problem = hunt.begin();
        if (!problem.empty()){
            throw UserSetupError(env.console, problem);
        }
        GoBack go_back(hunt);
        if (options.again == Gen2Again::RUN_AWAY){
            go_back.leave_it();
        }

        const WallClock start = current_time();
        WallClock logged = start;
        WallClock counted = start;
        WallClock shown = start;
        WallClock reported = start;
        while (!found){
            const Gen2Try now = hunt.next();
            if (now.outcome == Gen2Try::Outcome::WANTED || now.keep){
                //  First of all: whatever goes wrong from here on, or a Stop, the
                //  old state must not come over a find.
                go_back.leave_it();
            }
            tries = hunt.tries();
            const WallClock time = current_time();
            switch (now.outcome){
            case Gen2Try::Outcome::MET:
                stats.tries++;
                break;
            case Gen2Try::Outcome::WANTED:
                stats.tries++;
                if (now.found->dvs.is_shiny()){
                    stats.shinies++;
                }
                found = now.found;
                break;
            case Gen2Try::Outcome::NOTHING:
                stats.nothing++;
                env.log("Try " + std::to_string(tries) + ": " + now.why, COLOR_ORANGE);
                break;
            case Gen2Try::Outcome::STOP:{
                (now.found ? stats.tries : stats.nothing)++;
                env.update_stats();
                //  The picture of what it hangs on, before the game goes back.
                const VideoSnapshot snapshot = env.console.video().snapshot();
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT, now.why, env.console, snapshot.frame
                );
            }
            }

            //  There can be many of them in a second. (The counters go in the log
            //  every time.)
            if (tries == 1 || time < counted || time - counted >= std::chrono::seconds(10) || found){
                counted = time;
                env.update_stats();
            }
            if (time < shown || time - shown >= std::chrono::seconds(1) || found){
                shown = time;
                if (now.found){
                    env.console.overlay().add_log(
                        "#" + std::to_string(tries) + ": " + found_name(*now.found) + " Lv " +
                        std::to_string(now.found->level),
                        found ? COLOR_GREEN : COLOR_WHITE
                    );
                }
            }
            if (now.found && (tries <= 3 || time < logged || time - logged >= std::chrono::seconds(30))){
                const double minutes = std::chrono::duration<double>(time - start).count() / 60;
                env.log(
                    std::format("Try {}: {}{}", tries, found_words(*now.found),
                        tries > 3 && minutes > 0
                            ? std::format(" ({:.0f} tries a minute)", (double)tries / minutes)
                            : std::string()
                    )
                );
                logged = time;
            }
            //  (Every call writes a line in the log, also when it is too soon for
            //  another message.)
            if (!found && (time < reported || time - reported >= std::chrono::minutes(5))){
                reported = time;
                send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
            }
        }
    }

    //  From here on the game goes on at its own speed, with no key held.
    const bool shiny = found->dvs.is_shiny();
    const std::string what = shiny ? "Shiny" : "Perfect";
    env.log(
        std::format("{} after {} tries! {}. {}", what, tries, found_words(*found), what_now(found->where)),
        COLOR_BLUE
    );
    try{
        const std::string folder = USER_FILE_PATH() + "PokemonGSC-ShinyHunt/";
        Filesystem::create_directories(Filesystem::Path(folder));
        const std::string path = folder + what + "-" + now_to_filestring() + ".ss0";
        const std::string reply = emulator->command("SAVE " + path);
        if (reply.compare(0, 2, "OK") == 0){
            env.log("A save state of this moment (mGBA can load it): " + path);
        }else{
            env.log("No save state was made: " + reply, COLOR_ORANGE);
        }
    }catch (std::exception& e){
        env.log(std::string("No save state was made: ") + e.what(), COLOR_ORANGE);
    }catch (Exception& e){
        env.log("No save state was made: " + e.message(), COLOR_ORANGE);
    }

    //  Until it is on the screen, for the picture and the clip.
    scope.wait_for(std::chrono::seconds(7));
    if (shiny){
        send_shiny_found(
            env, env.console, NOTIFICATION_SHINY, "GSC-ShinyHunt", found_name(*found),
            {
                {"Level:", std::to_string(found->level)},
                {"DVs:", found->dvs.words()},
                {"Tries:", std::to_string(tries)},
                {"What now:", what_now(found->where)},
            }
        );
    }
    const VideoSnapshot snapshot = env.console.video().snapshot();
    send_program_finished_notification(
        env, NOTIFICATION_PROGRAM_FINISH,
        std::format("{} found: {}. {}", what, found_words(*found), what_now(found->where)),
        snapshot
    );
}


Gen2ShinyReset_Descriptor::Gen2ShinyReset_Descriptor()
    : Gen2ShinyDescriptor(
        "PokemonGSC:ShinyReset", "Shiny Hunt - Starters, Gifts, Legendaries",
        "Get a starter, a gift or a legendary again and again until it is shiny, in the built-in mGBA."
    )
{}
std::unique_ptr<GameConsole::ConsoleProgramInstance> Gen2ShinyReset_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<Gen2ShinyReset>();
}

Gen2ShinyReset::Gen2ShinyReset()
    : Gen2ShinyProgram(
        "<b>Before you start:</b> stand in front of the Pokemon, the ball on the table or the person, so that pressing A "
        "is all it takes to get the Pokemon or to begin the battle. Keep one place in your party free. The program "
        "presses A until the Pokemon is there, looks whether it is shiny, and goes back for the next try if not.<br><br>"
        "<b>For example:</b> the starters, Eevee, Shuckle, Dratini, the Odd Egg, the egg of Professor Elm's aide, a "
        "prize of the Game Corner (with the cursor on it), Sudowoodo, Snorlax, Lapras, Ho-Oh, Lugia, and in Crystal "
        "Celebi with the GS Ball at the shrine. For Suicune in the Tin Tower of Crystal, stand one step below the door "
        "and pick <i>Walk up first</i>. The red Gyarados is always shiny. A shiny in an egg counts too."
    )
    , WAY(
        "<b>What to press:</b>",
        {
            {Gen2Method::PRESS_A,   "a",        "Press A"},
            {Gen2Method::WALK_UP,   "walk-up",  "Walk up first, then press A"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Gen2Method::PRESS_A
    )
    , BEGIN(
        "<b>Begin each try:</b><br>From where the game is when you press Start: much faster, and it also works in the "
        "middle of a talk. Or from your save in the game, with a reset: what you did after saving is then lost when a "
        "shiny is found.",
        {
            {Gen2Again::MOMENT, "moment",   "Where the game is now (fastest)"},
            {Gen2Again::SAVE,   "save",     "From my save: reset the game"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Gen2Again::MOMENT
    )
{
    PA_ADD_OPTION(WAY);
    PA_ADD_OPTION(BEGIN);
    add_last_options();
}


Gen2ShinyWild_Descriptor::Gen2ShinyWild_Descriptor()
    : Gen2ShinyDescriptor(
        "PokemonGSC:ShinyWild", "Shiny Hunt - Wild Pokemon",
        "Meet wild Pokemon in the grass, a cave, the water or a tree until one is shiny, in the built-in mGBA."
    )
{}
std::unique_ptr<GameConsole::ConsoleProgramInstance> Gen2ShinyWild_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<Gen2ShinyWild>();
}

Gen2ShinyWild::Gen2ShinyWild()
    : Gen2ShinyProgram(
        "<b>Before you start:</b> stand where the Pokemon live, with no Repel in use. <b>Turn on the spot:</b> in tall "
        "grass, in a cave or on the water; the player turns without taking a step. <b>Fish:</b> in front of the water, "
        "with a rod registered for SELECT. <b>Headbutt:</b> in front of a tree, with a Pokemon that knows Headbutt. "
        "The same presses also break a rock with Rock Smash, but only when each try goes back.<br><br>"
        "The program stops at the first shiny, whichever Pokemon it is, and leaves the battle to you: have balls with "
        "you."
    )
    , WAY(
        "<b>How to meet them:</b>",
        {
            {Gen2Method::TURN,      "turn",     "Turn on the spot"},
            {Gen2Method::FISH,      "fish",     "Fish with the registered rod"},
            {Gen2Method::HEADBUTT,  "headbutt", "Headbutt a tree"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Gen2Method::TURN
    )
    , AFTER(
        "<b>When it is not shiny:</b><br>Go back to where the game was when you pressed Start: faster, and your Pokemon "
        "loses no HP. Or run away and play on, as on a console: then the program stops when your Pokemon has less than a "
        "quarter of its HP.",
        {
            {Gen2Again::MOMENT,     "moment",   "Go back to where I pressed Start (fastest)"},
            {Gen2Again::RUN_AWAY,   "run",      "Run away"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Gen2Again::MOMENT
    )
{
    PA_ADD_OPTION(WAY);
    PA_ADD_OPTION(AFTER);
    add_last_options();
}


Gen2ShinyEgg_Descriptor::Gen2ShinyEgg_Descriptor()
    : Gen2ShinyDescriptor(
        "PokemonGSC:ShinyEgg", "Shiny Hunt - Day Care Egg",
        "Hand over the second parent again and again until the egg that comes is shiny, in the built-in mGBA."
    )
{}
std::unique_ptr<GameConsole::ConsoleProgramInstance> Gen2ShinyEgg_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<Gen2ShinyEgg>();
}

Gen2ShinyEgg::Gen2ShinyEgg()
    : Gen2ShinyProgram(
        "<b>Before you start:</b> leave the first parent at the Day Care and put the second one first in your party, "
        "with another Pokemon after it. Then open the party once more, put the cursor on that first one and close it "
        "with B: the game offers the Pokemon on which the cursor was last. (When the Day Care gets another one, the "
        "program stops.) Stand in front of the man or the lady inside, whoever has none yet. The game makes the egg at "
        "the moment you hand over the second parent, long before it is there: the program tries that moment again and "
        "again, and hatches nothing. After that you walk until the man outside has the egg.<br><br>"
        "Or stand in front of the man outside when he has an egg for you, with a place free in your party: taking it "
        "makes the next egg.<br><br>"
        "<b>The parents:</b> an egg gets its Defense and a part of its Special from one parent, and that one needs "
        "Defense 10 and Special 2 or 10, as every shiny has. <b>Best is a Ditto</b> that has them, a shiny one for "
        "example: with a Ditto only the Ditto counts, and an egg of any kind is shiny in 1 of 64 tries. <b>Without a "
        "Ditto</b> a son gets them from his mother and a daughter from her father. The red Gyarados is a male, so only "
        "his daughters can be shiny: with a female Dratini or Horsea in 1 of 128 tries. But a female starter, Eevee, "
        "Togepi, Snorlax or fossil Pokemon is never shiny: for those the mother has to have them. Two shinies together "
        "have no egg: they are too much alike. When no shiny can come of your two, the program says so and stops."
    )
    , BEGIN(
        "<b>Begin each try:</b><br>From where the game is when you press Start: much faster, and it also works in the "
        "middle of a talk. Or from your save in the game, with a reset: what you did after saving is then lost when a "
        "shiny is found.",
        {
            {Gen2Again::MOMENT, "moment",   "Where the game is now (fastest)"},
            {Gen2Again::SAVE,   "save",     "From my save: reset the game"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Gen2Again::MOMENT
    )
{
    PA_ADD_OPTION(BEGIN);
    add_last_options();
}


void add_gen2_shiny_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- Shiny Hunting ----");
    list.emplace_back(std::make_unique<Gen2ShinyReset_Descriptor>());
    list.emplace_back(std::make_unique<Gen2ShinyWild_Descriptor>());
    list.emplace_back(std::make_unique<Gen2ShinyEgg_Descriptor>());
}



//
//  Tests: a small game of our own in the real emulator
//

namespace{

//  A Game Boy Color game that does, at the addresses of the real ones, what the
//  hunt looks at: a title, a save to go on from, the play time, a player who
//  turns and walks, a talk that gives a Pokemon, wild battles with a menu, a rod
//  and a Day Care. It makes its random numbers the way those games do: from the
//  counter of the hardware, in every frame and at every use. It draws nothing.
//  The machine code is written here, by hand.
struct MadeUpGame{
    enum class A{ GIFT, STATIC, TREE, DAY_CARE, TRAINER, NOBODY };

    Version version = Version::CRYSTAL;
    //  What A does.
    A a = A::NOBODY;
    bool grass = false;
    bool door = false;
    bool has_save = true;
    uint8_t party = 2;
    uint16_t own_hp = 20;
    //  The first parent, at the Day Care already, and the second: the first of
    //  the party.
    uint8_t first = DITTO;
    Dvs parent{10, 10, 10, 10};
    uint8_t second = 147;
    Dvs parent_2{1, 2, 3, 4};
    bool first_is_mother = false;
    //  Whom of the party the Day Care gets: 0 is the first.
    uint8_t cursor = 0;
    //  What comes out of the egg, and below which Attack it is a daughter.
    uint8_t egg = 147;
    uint8_t daughters = 8;
    //  What comes makes no sense.
    bool unreadable = false;
    //  Every DV as likely as the other: a shiny in 8192. Off: in about 16.
    bool true_odds = false;
    //  What there is more of then: the Defense, and the second byte.
    uint8_t often_1 = 0x0A;
    uint8_t often_2 = 0xAA;

    //  How often: battles, attacks (or anything else but RUN), steps.
    static constexpr uint16_t BATTLES = 0xC000;
    static constexpr uint16_t MISTAKES = 0xC001;
    static constexpr uint16_t STEPS = 0xC002;

    static constexpr uint8_t GIFT_SPECIES = 155;
    static constexpr uint8_t WILD_SPECIES = 16;

    std::vector<uint8_t> build();

private:
    //  The high memory.
    static constexpr uint8_t HELD = 0x80;
    static constexpr uint8_t PRESSED = 0x81;
    static constexpr uint8_t RANDOM_ADD = 0x82;
    static constexpr uint8_t RANDOM_SUB = 0x83;
    static constexpr uint8_t CLOCK_ON = 0x84;
    static constexpr uint8_t WAIT = 0x85;

    void put(std::initializer_list<uint8_t> bytes){ m_code.insert(m_code.end(), bytes); }
    void put_word(uint8_t opcode, uint16_t word){ put({opcode, (uint8_t)word, (uint8_t)(word >> 8)}); }
    void label(const std::string& name){ m_labels[name] = (uint16_t)(0x150 + m_code.size()); }
    void go(uint8_t opcode, const std::string& name){
        m_jumps.emplace_back(m_code.size() + 1, name);
        put_word(opcode, 0);
    }
    void jump(const std::string& name){ go(0xC3, name); }
    void jump_if_zero(const std::string& name){ go(0xCA, name); }
    void jump_if_not_zero(const std::string& name){ go(0xC2, name); }
    void jump_if_less(const std::string& name){ go(0xDA, name); }
    void call(const std::string& name){ go(0xCD, name); }

    void poke(uint16_t address, uint8_t value){
        put({0x3E, value});                         //  ld a, value
        put_word(0xEA, address);                    //  ld (address), a
    }
    void add_one(uint16_t address){
        put_word(0x21, address);                    //  ld hl, address
        put({0x34});                                //  inc (hl)
    }
    void clear(uint16_t address, uint16_t bytes){
        const std::string loop = "clear" + std::to_string(m_code.size());
        put_word(0x21, address);                    //  ld hl, address
        put_word(0x01, bytes);                      //  ld bc, bytes
        label(loop);
        put({0xAF, 0x22, 0x0B, 0x78, 0xB1});        //  xor a;  ld (hl+), a;  dec bc;  ld a, b;  or c
        jump_if_not_zero(loop);
    }
    void wait(uint8_t frames){
        put({0x3E, frames});
        call("wait");
    }
    void text(){ call("text"); }

    void copy(uint16_t from, uint16_t to, uint8_t bytes){
        const std::string loop = "copy" + std::to_string(m_code.size());
        put_word(0x21, from);                       //  ld hl, from
        put_word(0x11, to);                         //  ld de, to
        put({0x06, bytes});                         //  ld b, bytes
        label(loop);
        put({0x2A, 0x12, 0x13, 0x05});              //  ld a, (hl+);  ld (de), a;  inc de;  dec b
        jump_if_not_zero(loop);
    }
    void or_into(uint16_t address, uint8_t value){
        put_word(0x21, address);                    //  ld hl, address
        put({0x7E, 0xF6, value, 0x77});             //  ld a, (hl);  or value;  ld (hl), a
    }

    void write_dvs(uint16_t address);
    void write_egg_dvs(uint16_t address);
    void write_basics();
    void write_start(const Addresses& where);
    void write_world(const Addresses& where);
    void write_battle(const Addresses& where);
    void write_talk(const Addresses& where);

private:
    std::vector<uint8_t> m_code;
    std::map<std::string, uint16_t> m_labels;
    std::vector<std::pair<size_t, std::string>> m_jumps;
};

void MadeUpGame::write_basics(){
    //  A random number in A.
    label("random");
    put({
        0xF0, 0x04, 0x47,                           //  ldh a, (DIV);  ld b, a
        0xF0, RANDOM_ADD, 0x88, 0xE0, RANDOM_ADD,   //  ldh a, (add);  adc a, b;  ldh (add), a
        0xF0, RANDOM_SUB, 0x98, 0xE0, RANDOM_SUB,   //  ldh a, (sub);  sbc a, b;  ldh (sub), a
        0xC9,                                       //  ret
    });

    //  To the next frame: a random number, the buttons and the play time.
    label("frame");
    put({0xF0, 0x44, 0xFE, 144});                   //  ldh a, (LY);  cp 144
    jump_if_zero("frame");
    label("frame2");
    put({0xF0, 0x44, 0xFE, 144});
    jump_if_not_zero("frame2");
    call("random");
    put({
        0x3E, 0x10, 0xE0, 0x00,                     //  the buttons: bits 0 to 3
        0xF0, 0x00, 0xF0, 0x00, 0xF0, 0x00,
        0x2F, 0xE6, 0x0F, 0x4F,                     //  cpl;  and 15;  ld c, a
        0x3E, 0x20, 0xE0, 0x00,                     //  the d-pad: bits 4 to 7
        0xF0, 0x00, 0xF0, 0x00, 0xF0, 0x00,
        0x2F, 0xE6, 0x0F, 0xCB, 0x37, 0xB1, 0x4F,   //  cpl;  and 15;  swap a;  or c;  ld c, a
        0x3E, 0x30, 0xE0, 0x00,
        0xF0, HELD, 0x2F, 0xA1, 0xE0, PRESSED,      //  pressed = held now and not before
        0x79, 0xE0, HELD,
        0xF0, CLOCK_ON, 0xA7, 0xC8,                 //  ldh a, (clock on);  and a;  ret z
    });
    //  Frames, seconds, minutes.
    put_word(0x21, (uint16_t)(addresses(version).game_time_hours + 4));
    for (int c = 0; c < 2; c++){
        put({0x34, 0x7E, 0xFE, 60, 0xC0, 0xAF, 0x77, 0x2B});    //  inc (hl);  ld a, (hl);  cp 60;  ret nz;  xor a;  ld (hl), a;  dec hl
    }
    put({0x34, 0xC9});

    //  So many frames as A says.
    label("wait");
    put({0xE0, WAIT});
    label("wait2");
    call("frame");
    put({0xF0, WAIT, 0x3D, 0xE0, WAIT});            //  dec a
    jump_if_not_zero("wait2");
    put({0xC9});

    //  A text that A or B ends.
    label("text");
    wait(12);
    label("text2");
    call("frame");
    put({0xF0, PRESSED, 0xE6, 0x03});
    jump_if_zero("text2");
    put({0xC9});
}

void MadeUpGame::write_dvs(uint16_t address){
    const std::string skip = "dvs" + std::to_string(m_code.size());
    call("random");
    if (!true_odds){
        put({0xE6, 0xF0, 0xF6, often_1});           //  and $F0;  or often_1
    }
    put_word(0xEA, address);
    call("random");
    if (!true_odds){
        put({0x4F, 0xF0, RANDOM_ADD, 0xE6, 0x07, 0x79});    //  ld c, a;  ldh a, (add);  and 7;  ld a, c
        jump_if_not_zero(skip);
        put({0x3E, often_2});
    }
    label(skip);
    put_word(0xEA, (uint16_t)(address + 1));
}

//  As the real games do it: random first, and then what a parent passes on. Who
//  that is follows from the Attack of the egg, unless there is a Ditto.
void MadeUpGame::write_egg_dvs(uint16_t address){
    const auto pass_on = [&](const Dvs& from){
        or_into(address, from.defense);
        or_into((uint16_t)(address + 1), (uint8_t)(from.special & 7));
    };
    call("random");
    put({0xE6, 0xF0});                              //  and $F0
    put_word(0xEA, address);
    call("random");
    put({0xE6, 0xF8});                              //  and $F8
    if (!true_odds){
        put({0x4F, 0xF0, RANDOM_ADD, 0xE6, 0x07, 0x79});
        jump_if_not_zero("egg dvs");
        put({0x3E, 0xA8});                          //  Speed 10, Special 8 or more
        label("egg dvs");
    }
    put_word(0xEA, (uint16_t)(address + 1));
    if (first == DITTO || second == DITTO){
        pass_on(first == DITTO ? parent : parent_2);
        return;
    }
    put_word(0xFA, address);
    put({0xFE, (uint8_t)(daughters << 4)});         //  cp
    jump_if_less("daughter");
    pass_on(first_is_mother ? parent : parent_2);
    jump("egg done");
    label("daughter");
    pass_on(first_is_mother ? parent_2 : parent);
    label("egg done");
}

void MadeUpGame::write_start(const Addresses& where){
    label("start");
    put({0xF3, 0x31, 0xFE, 0xFF});                  //  di;  ld sp, $FFFE
    clear(0xC000, 0x2000);
    put({0xAF, 0xE0, HELD, 0xE0, PRESSED, 0xE0, RANDOM_ADD, 0xE0, RANDOM_SUB, 0xE0, CLOCK_ON});
    wait(40);
    label("title");
    call("frame");
    put({0xF0, PRESSED, 0xE6, 0x09});               //  A or START
    jump_if_zero("title");
    if (!has_save){
        //  NEW GAME: here it is only a talk without an end.
        label("new");
        text();
        jump("new");
    }
    wait(20);
    label("continue");
    call("frame");
    put({0xF0, PRESSED, 0xE6, 0x01});
    jump_if_zero("continue");
    //  The save is read: party, play time.
    poke(where.party_count, party);
    for (uint8_t c = 0; c < PARTY_SIZE; c++){
        const uint16_t mon = (uint16_t)(where.party_mons + c * PARTY_MON_BYTES);
        if (c < party){
            const uint8_t species = a == A::DAY_CARE && c == 0 ? second : (uint8_t)19;
            poke((uint16_t)(where.party_count + 1 + c), species);
            poke(mon, species);
            if (c == 0){
                poke((uint16_t)(mon + 21), (uint8_t)((parent_2.attack << 4) | parent_2.defense));
                poke((uint16_t)(mon + 22), (uint8_t)((parent_2.speed << 4) | parent_2.special));
            }
        }else{
            //  Left over from one that is gone: shiny.
            poke(mon, GIFT_SPECIES);
            poke((uint16_t)(mon + 21), 0xAA);
            poke((uint16_t)(mon + 22), 0xAA);
        }
        poke((uint16_t)(mon + 31), 9);
        poke((uint16_t)(mon + 35), 20);
        poke((uint16_t)(mon + 37), 20);
    }
    poke((uint16_t)(where.party_count + 1 + party), 0xFF);
    poke((uint16_t)(where.game_time_hours + 1), 12);
    poke((uint16_t)(where.game_time_hours + 2), 34);
    //  The first parent, and an egg of another time.
    poke(where.day_care_man, DAY_CARE_HAS_MON);
    poke(where.breed_mon_1, first);
    poke((uint16_t)(where.breed_mon_1 + 21), (uint8_t)((parent.attack << 4) | parent.defense));
    poke((uint16_t)(where.breed_mon_1 + 22), (uint8_t)((parent.speed << 4) | parent.special));
    poke((uint16_t)(where.breed_mon_1 + 31), 20);
    poke(where.egg_mon, 1);
    poke((uint16_t)(where.egg_mon + 21), 0xAA);
    poke((uint16_t)(where.egg_mon + 22), 0xAA);
    poke((uint16_t)(where.egg_mon + 31), EGG_LEVEL);
    text();
    put({0x3E, 0x01, 0xE0, CLOCK_ON});
}

void MadeUpGame::write_world(const Addresses& where){
    label("world");
    call("frame");
    put({0xF0, HELD, 0xE6, 0xF0});
    jump_if_not_zero("walk");
    put({0xF0, PRESSED, 0xE6, 0x04});
    jump_if_not_zero("rod");
    put({0xF0, PRESSED, 0xE6, 0x01});
    jump_if_not_zero("talk");
    jump("world");

    label("walk");
    const struct{ uint8_t bit; uint8_t direction; } DIRECTIONS[] = {{0x10, 12}, {0x20, 8}, {0x40, 4}, {0x80, 0}};
    for (const auto& to : DIRECTIONS){
        put({0x0E, to.direction, 0xF0, HELD, 0xE6, to.bit});    //  ld c, direction;  ldh a, (held);  and bit
        jump_if_not_zero("go");
    }
    label("go");
    put_word(0xFA, where.player_direction);
    put({0xB9});                                    //  cp c
    jump_if_zero("step");
    put({0x79});
    put_word(0xEA, where.player_direction);
    wait(8);
    jump("met");
    label("step");
    add_one(STEPS);
    wait(16);
    if (door){
        //  Inside, everything goes by itself.
        wait(60);
        jump("battle");
    }
    label("met");
    if (grass){
        call("random");
        put({0xFE, 26});
        jump_if_less("battle");
    }
    jump("world");

    label("rod");
    wait(40);
    call("random");
    put({0xE6, 0x01});
    jump_if_zero("no bite");
    text();
    jump("battle");
    label("no bite");
    text();
    jump("world");
}

void MadeUpGame::write_battle(const Addresses& where){
    label("battle");
    add_one(BATTLES);
    clear(where.battle_mon, 32);
    //  The mark is there first; one of the battle before is still there.
    poke(where.battle_mode, a == A::TRAINER ? 2 : 1);
    call("frame");
    clear(where.enemy_mon, 32);
    poke(where.enemy_mon, unreadable ? (uint8_t)0xFF : WILD_SPECIES);
    write_dvs((uint16_t)(where.enemy_mon + 6));
    call("frame");
    poke((uint16_t)(where.enemy_mon + 13), 7);
    poke((uint16_t)(where.enemy_mon + 17), 22);
    poke((uint16_t)(where.enemy_mon + 19), 22);
    wait(60);
    text();
    poke(where.battle_mon, 19);
    poke((uint16_t)(where.battle_mon + 13), 9);
    poke((uint16_t)(where.battle_mon + 16), (uint8_t)(own_hp >> 8));
    poke((uint16_t)(where.battle_mon + 17), (uint8_t)own_hp);
    poke((uint16_t)(where.battle_mon + 19), 20);

    label("menu");
    poke(where.menu_cursor_y, 1);
    poke((uint16_t)(where.menu_cursor_y + 1), 1);
    wait(20);
    label("menu2");
    call("frame");
    const struct{ uint8_t bit; uint16_t offset; uint8_t value; } MOVES[] = {
        {0x80, 0, 2}, {0x40, 0, 1}, {0x10, 1, 2}, {0x20, 1, 1},
    };
    for (size_t c = 0; c < 4; c++){
        const std::string skip = "move" + std::to_string(c);
        put({0xF0, PRESSED, 0xE6, MOVES[c].bit});
        jump_if_zero(skip);
        poke((uint16_t)(where.menu_cursor_y + MOVES[c].offset), MOVES[c].value);
        label(skip);
    }
    put({0xF0, PRESSED, 0xE6, 0x01});
    jump_if_zero("menu2");
    for (uint16_t c = 0; c < 2; c++){
        put_word(0xFA, (uint16_t)(where.menu_cursor_y + c));
        put({0xFE, 2});
        jump_if_not_zero("mistake");
    }
    //  RUN: not always at once.
    call("random");
    put({0xFE, 60});
    jump_if_less("cannot escape");
    text();
    poke(where.battle_mode, 0);
    wait(30);
    jump("world");
    label("mistake");
    add_one(MISTAKES);
    label("cannot escape");
    text();
    jump("menu");
}

void MadeUpGame::write_talk(const Addresses& where){
    label("talk");
    switch (a){
    case A::NOBODY:
        break;
    case A::GIFT:{
        const uint16_t mon = (uint16_t)(where.party_mons + party * PARTY_MON_BYTES);
        text();
        text();
        //  It is counted first, and filled in after that.
        add_one(where.party_count);
        call("frame");
        poke((uint16_t)(where.party_count + 1 + party), GIFT_SPECIES);
        poke((uint16_t)(where.party_count + 2 + party), 0xFF);
        clear(mon, PARTY_MON_BYTES);
        poke(mon, unreadable ? (uint8_t)0xFF : GIFT_SPECIES);
        write_dvs((uint16_t)(mon + 21));
        call("frame");
        poke((uint16_t)(mon + 31), 5);
        poke((uint16_t)(mon + 35), 20);
        poke((uint16_t)(mon + 37), 20);
        text();
        break;
    }
    case A::STATIC:
    case A::TRAINER:
        text();
        text();
        jump("battle");
        break;
    case A::TREE:
        text();
        text();
        call("random");
        put({0xFE, 128});
        jump_if_less("battle");
        text();
        break;
    case A::DAY_CARE:
        text();
        text();
        copy((uint16_t)(where.party_mons + cursor * PARTY_MON_BYTES), where.breed_mon_2, BOX_MON_BYTES);
        poke(where.day_care_lady, DAY_CARE_HAS_MON);
        //  "Come back for it later": the egg is made after that.
        text();
        poke(where.day_care_man, DAY_CARE_HAS_MON | DAY_CARE_COMPATIBLE);
        clear(where.egg_mon, BOX_MON_BYTES);
        poke(where.egg_mon, egg);
        write_egg_dvs((uint16_t)(where.egg_mon + 21));
        call("frame");
        poke((uint16_t)(where.egg_mon + 31), unreadable ? (uint8_t)0 : EGG_LEVEL);
        text();
        break;
    }
    jump("world");
}

std::vector<uint8_t> MadeUpGame::build(){
    const Addresses& where = addresses(version);
    m_code.clear();
    m_labels.clear();
    m_jumps.clear();
    jump("start");
    write_basics();
    write_start(where);
    write_world(where);
    write_battle(where);
    write_talk(where);
    for (const auto& [at, name] : m_jumps){
        const uint16_t to = m_labels.at(name);
        m_code[at] = (uint8_t)to;
        m_code[at + 1] = (uint8_t)(to >> 8);
    }

    std::vector<uint8_t> rom(0x8000, 0);
    //  nop;  jp $0150, and the four bytes by which libmgba knows a game.
    const uint8_t entry[] = {0x00, 0xC3, 0x50, 0x01, 0xCE, 0xED, 0x66, 0x66};
    std::copy(std::begin(entry), std::end(entry), rom.begin() + 0x100);
    const std::string title =
        version == Version::GOLD ? "POKEMON_GLDAAUE" :
        version == Version::SILVER ? "POKEMON_SLVAAXE" :
        std::string("PM_CRYSTAL\0BYTE", 15);
    std::copy(title.begin(), title.end(), rom.begin() + HEADER_ADDRESS);
    rom[0x143] = version == Version::CRYSTAL ? 0xC0 : 0x80;
    rom[0x147] = 0x10;
    rom[0x149] = 0x03;
    uint8_t sum = 0;
    for (size_t c = HEADER_ADDRESS; c < 0x14D; c++){
        sum = (uint8_t)(sum - rom[c] - 1);
    }
    rom[0x14D] = sum;
    std::copy(m_code.begin(), m_code.end(), rom.begin() + 0x150);
    return rom;
}


class Test_Gen2Shiny_Eggs : public UnitTest{
public:
    Test_Gen2Shiny_Eggs()
        : UnitTest("AIPlaysAll::Gen2Shiny - which parents can have a shiny egg")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  The red Gyarados, and what else can have Defense 10 and Special 2 or 10:
        //  a female and a male of nearly every species.
        const Dvs red{14, 10, 10, 10};
        const Dvs female{1, 10, 5, 2};
        const Dvs male{15, 10, 5, 2};
        //  They have nothing of it.
        const Dvs other_female{1, 8, 8, 8};
        const Dvs other_male{15, 8, 8, 8};

        const uint8_t CHARMANDER = 4, CHARIZARD = 6, CLEFABLE = 36, CLEFAIRY = 35, GROWLITHE = 58, ARCANINE = 59;
        const uint8_t VOLTORB = 100, CHANSEY = 113, MAGIKARP = 129, GYARADOS = 130, EEVEE = 133, FLAREON = 136;
        const uint8_t DRATINI = 147, MILTANK = 241;

        std::string failures;
        //  Of the eight shinies: 8 is 1 of 64 eggs, 4 is 1 of 128. In both orders:
        //  who came first makes no difference.
        const auto check = [&](
            uint32_t expected, const char* what,
            uint8_t one, const Dvs& dvs_1, uint8_t two, const Dvs& dvs_2, uint8_t egg
        ){
            const uint32_t count = shiny_eggs(one, dvs_1, two, dvs_2, egg);
            const uint32_t turned = shiny_eggs(two, dvs_2, one, dvs_1, egg);
            if (count != expected || turned != expected){
                failures += std::format("{}: {} shinies expected, got {} and {}\n", what, expected, count, turned);
            }
        };
        check(8, "a shiny Ditto",                       DITTO, red, DRATINI, other_female, DRATINI);
        check(8, "a Ditto with Defense 10, Special 2",  DITTO, female, DRATINI, other_male, DRATINI);
        check(8, "a Ditto for a Charmander",            DITTO, red, CHARIZARD, other_male, CHARMANDER);
        check(8, "a Ditto for one without a gender",    DITTO, red, VOLTORB, other_male, VOLTORB);
        check(8, "a Ditto for a Chansey",               DITTO, red, CHANSEY, other_male, CHANSEY);
        check(0, "a Ditto and the red Gyarados",        DITTO, other_male, GYARADOS, red, MAGIKARP);

        check(4, "the red Gyarados and a Dratini",      GYARADOS, red, DRATINI, other_female, DRATINI);
        check(4, "a Dratini that is the mother",        GYARADOS, other_male, DRATINI, female, DRATINI);
        check(0, "neither has it",                      GYARADOS, other_male, DRATINI, other_female, DRATINI);

        //  1 female in 8: she is never shiny.
        check(0, "the red Gyarados and a Charizard",    GYARADOS, red, CHARIZARD, other_female, CHARMANDER);
        check(8, "a Charizard that is the mother",      GYARADOS, other_male, CHARIZARD, female, CHARMANDER);
        check(0, "a Flareon that is the father",        FLAREON, male, EEVEE, other_female, EEVEE);
        //  1 in 4, and 3 in 4.
        check(2, "a Growlithe that is the father",      GROWLITHE, male, ARCANINE, other_female, GROWLITHE);
        check(6, "a Growlithe that is the mother",      GROWLITHE, female, ARCANINE, other_male, GROWLITHE);
        check(6, "a Clefairy that is the father",       CLEFAIRY, male, CLEFABLE, other_female, CLEFAIRY);
        check(2, "a Clefairy that is the mother",       CLEFAIRY, female, CLEFABLE, other_male, CLEFAIRY);
        //  Always female, and always male.
        check(8, "a father for a Miltank",              FLAREON, male, MILTANK, other_female, MILTANK);
        check(0, "a Miltank that is the mother",        FLAREON, other_male, MILTANK, female, MILTANK);
        check(8, "a father for a female Nidoran",       FLAREON, male, NIDORAN_FEMALE, other_female, NIDORAN_FEMALE);
        check(0, "a father for a male Nidoran",         FLAREON, male, NIDORAN_FEMALE, other_female, NIDORAN_MALE);
        check(8, "a mother for a male Nidoran",         FLAREON, other_male, NIDORAN_FEMALE, female, NIDORAN_MALE);

        //  All 15: a male, but for the species that has none.
        const Dvs perfect{1, 15, 2, 7};
        const auto check_perfect = [&](bool expected, const char* what, uint8_t one, const Dvs& dvs_1, uint8_t two, const Dvs& dvs_2, uint8_t egg){
            if (gen2_egg_can_have(one, dvs_1, two, dvs_2, egg, ALL_15) != expected){
                failures += std::string(what) + "\n";
            }
        };
        check_perfect(true, "a perfect egg of a Ditto",             DITTO, perfect, DRATINI, other_male, DRATINI);
        check_perfect(false, "no perfect egg of a shiny Ditto",     DITTO, red, DRATINI, other_male, DRATINI);
        check_perfect(true, "a perfect egg of the mother",          DRATINI, perfect, GYARADOS, other_male, DRATINI);
        check_perfect(false, "no perfect egg of the father",        DRATINI, other_female, GYARADOS, Dvs{15, 15, 2, 7}, DRATINI);
        check_perfect(true, "a perfect Miltank of the father",      MILTANK, other_female, FLAREON, Dvs{15, 15, 2, 7}, MILTANK);
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};


//  The whole hunt, in libmgba.
class Test_Gen2Shiny_Hunt : public UnitTest{
public:
    Test_Gen2Shiny_Hunt()
        : UnitTest("AIPlaysAll::Gen2Shiny - hunts in a made-up Gold, Silver and Crystal until a shiny comes")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override;

private:
    struct Hunt{
        std::string name;
        MadeUpGame game;
        Gen2Method method;
        Gen2Again again;
        //  Empty: it ends with a shiny. Else: a part of what it says.
        std::string says = "";
        //  Press A in the game before the hunt: into a battle.
        bool in_battle = false;
        //  Leave the game at its title.
        bool at_title = false;
        //  Also stop for perfect DVs.
        bool perfect = false;
        //  Begin on the way in, where nothing waits for a press.
        bool on_the_way = false;
        //  It stops at the first try, and the game has to stay there.
        bool keep = false;
    };
    static std::vector<Hunt> hunts();
    static std::string play(Logger& logger, CancellableScope& scope, Hunt hunt);
};

std::vector<Test_Gen2Shiny_Hunt::Hunt> Test_Gen2Shiny_Hunt::hunts(){
    using A = MadeUpGame::A;
    const auto game = [](Version version, A a){
        MadeUpGame ret;
        ret.version = version;
        ret.a = a;
        return ret;
    };
    const auto grass = [](Version version){
        MadeUpGame ret;
        ret.version = version;
        ret.grass = true;
        return ret;
    };
    MadeUpGame first = game(Version::CRYSTAL, A::GIFT);
    first.party = 0;
    MadeUpGame door = game(Version::CRYSTAL, A::NOBODY);
    door.door = true;
    MadeUpGame full = game(Version::GOLD, A::GIFT);
    full.party = 6;
    MadeUpGame no_save = game(Version::SILVER, A::GIFT);
    no_save.has_save = false;
    MadeUpGame weak = grass(Version::CRYSTAL);
    weak.own_hp = 4;
    MadeUpGame hopeless = game(Version::CRYSTAL, A::DAY_CARE);
    hopeless.parent = Dvs{10, 9, 10, 10};
    MadeUpGame trainer = grass(Version::GOLD);
    trainer.a = A::TRAINER;
    MadeUpGame perfect = game(Version::GOLD, A::GIFT);
    perfect.often_1 = 0xFF;
    perfect.often_2 = 0xFF;
    MadeUpGame on_the_way = door;
    on_the_way.true_odds = true;

    //  The red Gyarados and a female: only the daughters are his.
    MadeUpGame red = game(Version::GOLD, A::DAY_CARE);
    red.first = 130;
    red.parent = Dvs{14, 10, 10, 10};
    MadeUpGame red_charizard = red;
    red_charizard.second = 6;
    red_charizard.egg = 4;
    red_charizard.daughters = 2;
    //  A mother for a Charmander.
    MadeUpGame mother = red_charizard;
    mother.version = Version::CRYSTAL;
    mother.first = 6;
    mother.parent = Dvs{1, 10, 5, 2};
    mother.first_is_mother = true;
    mother.second = 130;
    mother.parent_2 = Dvs{15, 8, 8, 8};
    MadeUpGame other_parent = game(Version::CRYSTAL, A::DAY_CARE);
    other_parent.cursor = 1;
    MadeUpGame odd_battle = game(Version::GOLD, A::STATIC);
    odd_battle.unreadable = true;
    MadeUpGame odd_grass = grass(Version::CRYSTAL);
    odd_grass.unreadable = true;
    MadeUpGame odd_gift = game(Version::CRYSTAL, A::GIFT);
    odd_gift.unreadable = true;
    MadeUpGame odd_egg = game(Version::SILVER, A::DAY_CARE);
    odd_egg.unreadable = true;

    const Gen2Again MOMENT = Gen2Again::MOMENT;
    const Gen2Again SAVE = Gen2Again::SAVE;
    const Gen2Again RUN = Gen2Again::RUN_AWAY;
    return {
        {"a starter in Crystal, from the moment",   first, Gen2Method::PRESS_A, MOMENT},
        {"a starter in Crystal, from the save",     first, Gen2Method::PRESS_A, SAVE},
        {"a gift in Gold, from the moment",         game(Version::GOLD, A::GIFT), Gen2Method::PRESS_A, MOMENT},
        {"a gift in Silver, from the save",         game(Version::SILVER, A::GIFT), Gen2Method::PRESS_A, SAVE},
        {"a legendary in Gold, from the moment",    game(Version::GOLD, A::STATIC), Gen2Method::PRESS_A, MOMENT},
        {"a legendary in Crystal, from the save",   game(Version::CRYSTAL, A::STATIC), Gen2Method::PRESS_A, SAVE},
        {"through a door in Crystal",               door, Gen2Method::WALK_UP, MOMENT},
        {"grass in Silver, from the moment",        grass(Version::SILVER), Gen2Method::TURN, MOMENT},
        {"grass in Crystal, running away",          grass(Version::CRYSTAL), Gen2Method::TURN, RUN},
        {"the rod in Gold, from the moment",        game(Version::GOLD, A::NOBODY), Gen2Method::FISH, MOMENT},
        {"the rod in Crystal, running away",        game(Version::CRYSTAL, A::NOBODY), Gen2Method::FISH, RUN},
        {"a tree in Crystal, from the moment",      game(Version::CRYSTAL, A::TREE), Gen2Method::HEADBUTT, MOMENT},
        {"a tree in Gold, running away",            game(Version::GOLD, A::TREE), Gen2Method::HEADBUTT, RUN},
        {"an egg in Gold, from the moment",         game(Version::GOLD, A::DAY_CARE), Gen2Method::DAY_CARE, MOMENT},
        {"an egg in Crystal, from the save",        game(Version::CRYSTAL, A::DAY_CARE), Gen2Method::DAY_CARE, SAVE},
        {"the red Gyarados and a Dratini",          red, Gen2Method::DAY_CARE, MOMENT},
        {"a mother for a Charmander",               mother, Gen2Method::DAY_CARE, SAVE},

        {"a full party",                full, Gen2Method::PRESS_A, MOMENT, "party is full"},
        {"a full party in the save",    full, Gen2Method::PRESS_A, SAVE, "party in your save is full"},
        {"no save",                     no_save, Gen2Method::PRESS_A, SAVE, "did not go on from a save", false, true},
        {"at the title",                first, Gen2Method::PRESS_A, MOMENT, "not being played yet", false, true},
        {"in a battle",                 game(Version::GOLD, A::STATIC), Gen2Method::TURN, MOMENT, "in a battle", true},
        {"nobody there",                game(Version::GOLD, A::NOBODY), Gen2Method::PRESS_A, MOMENT, "No Pokemon came with A"},
        {"no grass",                    game(Version::CRYSTAL, A::NOBODY), Gen2Method::TURN, MOMENT, "No wild Pokemon came"},
        {"no Day Care",                 game(Version::CRYSTAL, A::NOBODY), Gen2Method::DAY_CARE, MOMENT, "no new egg"},
        {"a trainer",                   trainer, Gen2Method::PRESS_A, MOMENT, "trainer's battle"},
        {"a trainer, no running",       trainer, Gen2Method::TURN, RUN, "trainer's battle"},
        {"by itself",                   on_the_way, Gen2Method::PRESS_A, MOMENT, "Every try gives the same", false, false, false, true},
        {"little HP",                   weak, Gen2Method::TURN, RUN, "little HP left"},
        {"parents that cannot",         hopeless, Gen2Method::DAY_CARE, MOMENT, "can never be shiny"},
        {"parents that cannot, perfect", hopeless, Gen2Method::DAY_CARE, SAVE, "can never be shiny", false, false, true},
        {"a perfect gift",              perfect, Gen2Method::PRESS_A, MOMENT, "", false, false, true},
        {"the red Gyarados and a Charizard", red_charizard, Gen2Method::DAY_CARE, MOMENT, "The father has them, but a female"},
        {"another one is handed over",  other_parent, Gen2Method::DAY_CARE, MOMENT, "instead of the first of your party"},
        {"an odd battle",               odd_battle, Gen2Method::PRESS_A, MOMENT, "could not be read", false, false, false, false, true},
        {"an odd battle, running away", odd_grass, Gen2Method::TURN, RUN, "could not be read", false, false, false, false, true},
        {"an odd gift, from the save",  odd_gift, Gen2Method::PRESS_A, SAVE, "could not be read", false, false, false, false, true},
        {"an odd egg",                  odd_egg, Gen2Method::DAY_CARE, MOMENT, "could not be read", false, false, false, false, true},
    };
}

std::string Test_Gen2Shiny_Hunt::play(Logger& logger, CancellableScope& scope, Hunt hunt){
    const Addresses& where = addresses(hunt.game.version);
    MgbaBuiltIn::Options options;
    options.rom_bytes = hunt.game.build();
    options.listen = false;
    MgbaBuiltIn emulator(logger, GlobalThreadPools::unlimited_normal(), options);
    if (!emulator.ok()){
        return "the game does not start: " + emulator.error();
    }
    std::unique_ptr<MgbaBuiltIn::Drive> drive = emulator.drive();
    if (!drive){
        return "the game cannot be driven";
    }
    DrivenGame game(std::move(drive), scope, 0, nullptr);
    const Cartridge cartridge = read_cartridge(game.read(HEADER_ADDRESS, HEADER_BYTES));
    if (cartridge.version != hunt.game.version){
        return "the cartridge is not known: " + cartridge.problem;
    }

    //  Into the game, always the same way.
    game.reset();
    game.run(0, 60);
    const auto in_game = [&]{ return game.read(where.game_time_hours + 3u, 1)[0] != 0; };
    for (int c = 0; !hunt.at_title && !in_game(); c++){
        if (c > 100){
            return "the made-up game does not begin";
        }
        game.run(Gen2Console::KEY_A, 4);
        game.run(0, 20);
    }
    if (hunt.in_battle){
        for (int c = 0; c < 5; c++){
            game.run(Gen2Console::KEY_A, 4);
            game.run(0, 20);
        }
    }
    if (hunt.on_the_way){
        game.run(Gen2Console::KEY_UP, 20);
    }
    const std::vector<uint8_t> time = game.read(where.game_time_hours, 5);

    Gen2HuntOptions hunting;
    hunting.version = hunt.game.version;
    hunting.method = hunt.method;
    hunting.again = hunt.again;
    hunting.perfect = hunt.perfect;
    hunting.seed = 7;
    hunting.frames = 1500;
    Gen2Hunt hunter(game, hunting);
    std::string said = hunter.begin();
    std::optional<Gen2Found> found;
    std::set<std::pair<uint8_t, uint8_t>> seen;
    uint64_t met = 0;
    bool keep = false;
    while (said.empty() && !found){
        const Gen2Try now = hunter.next();
        if (now.found){
            met++;
            seen.emplace(
                (uint8_t)((now.found->dvs.attack << 4) | now.found->dvs.defense),
                (uint8_t)((now.found->dvs.speed << 4) | now.found->dvs.special)
            );
        }
        if (now.outcome == Gen2Try::Outcome::WANTED){
            found = now.found;
        }
        if (now.outcome == Gen2Try::Outcome::STOP){
            said = now.why.empty() ? "?" : now.why;
            keep = now.keep;
        }
        if (hunter.tries() > 1500){
            return "no shiny in " + std::to_string(hunter.tries()) + " tries";
        }
    }
    logger.log(std::format(
        "{}: {} tries, {} frames, {} met, {} different: {}",
        hunt.name, hunter.tries(), hunter.frames(), met, seen.size(), found ? found->dvs.words() : said
    ));

    if (game.read(MadeUpGame::MISTAKES, 1)[0] != 0){
        return "something else than RUN was picked in a battle";
    }
    if (!hunt.game.door && game.read(MadeUpGame::STEPS, 1)[0] != 0){
        return "the player took a step";
    }
    if (!hunt.says.empty()){
        if (said.find(hunt.says) == std::string::npos){
            return "it says: " + (said.empty() ? std::string("(a shiny)") : said);
        }
        if (keep != hunt.keep || (keep && hunter.tries() != 1)){
            return "it stopped after " + std::to_string(hunter.tries()) + " tries, the game " + (keep ? "stays" : "goes back");
        }
        if (hunt.again != Gen2Again::RUN_AWAY){
            //  And the player's game is where it was.
            if (!hunter.back_to_start() || game.read(where.game_time_hours, 5) != time){
                return "the game is not where it was";
            }
        }
        return "";
    }
    if (!found){
        return "it stopped: " + said;
    }

    //  What the hunt says is what the game has.
    uint32_t at = where.enemy_mon + 6u;
    uint8_t species = MadeUpGame::WILD_SPECIES;
    Gen2Found::Where place = Gen2Found::Where::BATTLE;
    if (hunt.method == Gen2Method::DAY_CARE){
        at = where.egg_mon + 21u;
        species = hunt.game.egg;
        place = Gen2Found::Where::DAY_CARE;
    }else if (hunt.game.a == MadeUpGame::A::GIFT){
        at = where.party_mons + (uint32_t)(hunt.game.party * PARTY_MON_BYTES) + 21u;
        species = MadeUpGame::GIFT_SPECIES;
        place = Gen2Found::Where::PARTY;
    }
    const std::vector<uint8_t> dvs = game.read(at, 2);
    if (
        !(hunt.perfect ? found->dvs.is_perfect() : found->dvs.is_shiny()) ||
        found->dvs != decode_dvs(dvs[0], dvs[1])
    ){
        return "not the one of the game: " + found->dvs.words();
    }
    if (found->species != species || found->where != place){
        return "another Pokemon than the one of the game";
    }
    //  The one after a find is still there: nothing was pressed on.
    if (place == Gen2Found::Where::BATTLE && game.read(where.battle_mode, 1)[0] != 1){
        return "the battle is over";
    }
    //  Another try is another Pokemon. (One in eight has the same second byte
    //  here, and of an egg only 512 are possible.)
    if (met >= 10 && seen.size() * 10 < met * 8){
        return "the same ones again and again: " + std::to_string(seen.size()) + " of " + std::to_string(met);
    }
    return "";
}

UnitTestResult Test_Gen2Shiny_Hunt::run(Logger& logger, CancellableScope& scope) const{
    std::string failures;
    for (Hunt& hunt : hunts()){
        const std::string name = hunt.name;
        const std::string wrong = play(logger, scope, std::move(hunt));
        if (!wrong.empty()){
            failures += name + ": " + wrong + "\n";
        }
    }
    return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
}

}


void add_tests_Gen2Shiny(UnitTestDatabase& database){
    database.add<Test_Gen2Shiny_Eggs>();
    database.add<Test_Gen2Shiny_Hunt>();
}


}
}
