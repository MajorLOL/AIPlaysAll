/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: what the RNG programs do
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "AIPlaysAll_UsumGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumRng{

using Say = Console::Say;


const char* const PROCESS_NAME = "momiji";


//  ---- The memory of the game

namespace{

uint32_t u16_at(const std::vector<uint8_t>& bytes, size_t at){
    return bytes[at] | ((uint32_t)bytes[at + 1] << 8);
}
uint32_t u32_at(const std::vector<uint8_t>& bytes, size_t at){
    return u16_at(bytes, at) | (u16_at(bytes, at + 2) << 16);
}

//  Where the four parts of a Pokemon are, by its encryption constant.
constexpr uint8_t PART_ORDER[24][4] = {
    {0, 1, 2, 3}, {0, 1, 3, 2}, {0, 2, 1, 3}, {0, 3, 1, 2}, {0, 2, 3, 1}, {0, 3, 2, 1},
    {1, 0, 2, 3}, {1, 0, 3, 2}, {2, 0, 1, 3}, {3, 0, 1, 2}, {2, 0, 3, 1}, {3, 0, 2, 1},
    {1, 2, 0, 3}, {1, 3, 0, 2}, {2, 1, 0, 3}, {3, 1, 0, 2}, {2, 3, 0, 1}, {3, 2, 0, 1},
    {1, 2, 3, 0}, {1, 3, 2, 0}, {2, 1, 3, 0}, {3, 1, 2, 0}, {2, 3, 1, 0}, {3, 2, 1, 0},
};
constexpr size_t HEAD_BYTES = 8;
constexpr size_t PART_BYTES = 56;

}

std::optional<SeenPokemon> unscramble(const std::vector<uint8_t>& bytes){
    if (bytes.size() < POKEMON_BYTES){
        return std::nullopt;
    }
    const uint32_t ec = u32_at(bytes, 0);
    std::vector<uint8_t> clear(bytes.begin(), bytes.begin() + (ptrdiff_t)POKEMON_BYTES);
    uint32_t key = ec;
    uint32_t sum = 0;
    for (size_t c = HEAD_BYTES; c < POKEMON_BYTES; c += 2){
        key = key * 0x41c64e6d + 0x6073;
        clear[c] ^= (uint8_t)(key >> 16);
        clear[c + 1] ^= (uint8_t)(key >> 24);
        sum += u16_at(clear, c);
    }
    if ((sum & 0xffff) != u16_at(clear, 6)){
        return std::nullopt;
    }
    const uint8_t* order = PART_ORDER[((ec >> 13) & 31) % 24];
    std::vector<uint8_t> sorted(clear.begin(), clear.begin() + (ptrdiff_t)HEAD_BYTES);
    for (size_t part = 0; part < 4; part++){
        const auto from = clear.begin() + (ptrdiff_t)(HEAD_BYTES + PART_BYTES * order[part]);
        sorted.insert(sorted.end(), from, from + (ptrdiff_t)PART_BYTES);
    }

    SeenPokemon ret;
    ret.species = (uint16_t)u16_at(sorted, 0x08);
    if (ret.species == 0 || ret.species > 807){
        return std::nullopt;
    }
    ret.ec = ec;
    ret.tid = (uint16_t)u16_at(sorted, 0x0c);
    ret.sid = (uint16_t)u16_at(sorted, 0x0e);
    ret.pid = u32_at(sorted, 0x18);
    ret.nature = sorted[0x1c];
    //  There Speed comes before the two specials.
    const uint32_t ivs = u32_at(sorted, 0x74);
    constexpr size_t PLACE[6] = {0, 1, 2, 5, 3, 4};
    for (size_t c = 0; c < 6; c++){
        ret.ivs[PLACE[c]] = (uint8_t)((ivs >> (5 * c)) & 31);
    }
    return ret;
}

bool is_shiny(uint32_t pid, uint16_t tsv){
    return (((pid >> 16) ^ (pid & 0xffff)) >> 4) == tsv;
}


namespace{

//  The seed and the end of the generator's state as they are now, for a log.
std::string seed_and_state(Console& console){
    std::string text;
    std::vector<uint8_t> bytes;
    double ms = 0;
    for (const auto& [address, size] : {std::pair<uint32_t, size_t>{Address::SEED, 4}, {Address::STATE_END, 20}}){
        if (!console.read(address, size, bytes, ms) || bytes.size() != size){
            text += " (not read)";
            continue;
        }
        for (size_t c = 0; c + 4 <= bytes.size(); c += 4){
            char word[12];
            snprintf(word, sizeof(word), " %08x", (unsigned)u32_at(bytes, c));
            text += word;
        }
    }
    return text;
}

}


//  Two people on the screen take about 58 numbers a second: this is two days.
constexpr size_t MOST_PLACES = 10000000;

RunningGame::RunningGame(Console& console)
    : m_console(console)
{}

std::vector<uint8_t> RunningGame::get(uint32_t address, size_t size, double& ms){
    std::vector<uint8_t> bytes;
    if (!m_console.read(address, size, bytes, ms) || bytes.size() != size){
        throw Gone();
    }
    return bytes;
}

std::optional<size_t> RunningGame::try_place(Numbers& numbers, size_t from, size_t most, double& ms){
    const std::vector<uint8_t> bytes = get(Address::STATE_END, 20, ms);
    const Numbers::BlockEnd end{u32_at(bytes, 0), u32_at(bytes, 4), u32_at(bytes, 8), u32_at(bytes, 12)};
    return advance_of_state(numbers, end, u32_at(bytes, 16), from, most);
}

void RunningGame::open(int msec){
    const double until = m_console.now() + msec;
    bool found = false;
    bool readable = false;
    bool seeded = false;
    do{
        try{
            if (m_console.find_game()){
                found = true;
                double ms = 0;
                const uint32_t seed = u32_at(get(Address::SEED, 4, ms), 0);
                readable = true;
                seeded = seed != 0;
                if (seeded){
                    std::unique_ptr<Numbers> numbers = std::make_unique<Numbers>(seed);
                    if (const std::optional<size_t> place = try_place(*numbers, 0, MOST_PLACES, ms)){
                        m_numbers = std::move(numbers);
                        m_place = *place;
                        return;
                    }
                }
            }
        }catch (Gone&){}
        m_console.wait(1000);
    }while (m_console.now() < until);
    if (!found){
        throw Trouble{
            "Ultra Sun or Ultra Moon does not run on the 3DS. Open the game, and start the program again."
        };
    }
    //  (For us: what was there instead.)
    m_console.log("Seed and state in the memory of the game:" + seed_and_state(m_console) + ".", Console::Say::BAD);
    throw Trouble{
        "The memory of the game is not as expected: " + std::string(
            !readable ? "it cannot be read" :
            !seeded ? "there is no seed" :
            "the seed does not belong to the random numbers"
        ) + ". The program knows "
        "version 1.2 of Ultra Sun and Ultra Moon only (the update from the Nintendo eShop; the title screen shows the version). If yours "
        "is 1.2: go on to the title screen or further, and start the program again. A game that has been open for days has to be closed "
        "and opened again. Else tell us, with this log: the game may be from another region."
    };
}

size_t RunningGame::place(double& ms){
    for (int tries = 0; tries < 4; tries++){
        if (const std::optional<size_t> place = try_place(*m_numbers, m_place, m_place + 100000, ms)){
            m_place = *place;
            return m_place;
        }
        //  (Read just while the game made new numbers.)
        m_console.wait(5);
    }
    //  Another seed, or none: the game was started again.
    throw Gone();
}

Version RunningGame::Player::version() const{
    return game == 32 ? Version::ULTRA_SUN : game == 33 ? Version::ULTRA_MOON : Version::BOTH;
}
RunningGame::Player RunningGame::player(){
    double ms = 0;
    const std::vector<uint8_t> bytes = get(Address::TRAINER, 6, ms);
    Player ret;
    ret.tid = (uint16_t)u16_at(bytes, 0);
    ret.sid = (uint16_t)u16_at(bytes, 2);
    ret.game = bytes[4];
    ret.girl = bytes[5] == 1;
    return ret;
}
std::optional<SeenPokemon> RunningGame::pokemon(uint32_t address){
    double ms = 0;
    return unscramble(get(address, POKEMON_BYTES, ms));
}

//  Somebody who blinks takes no numbers for more than a second, so "no" says little:
//  ask again. While the game loads it can take many at once.
bool RunningGame::numbers_run(){
    double ms = 0;
    size_t last = place(ms);
    for (int c = 0; c < 2; c++){
        m_console.wait(400);
        const size_t next = place(ms);
        if (next - last < 8 || next - last > 200){
            return false;
        }
        last = next;
    }
    return true;
}


//  ---- For a report

std::vector<std::string> look_at_the_game(Console& console, bool press_home){
    std::vector<std::string> ret;
    if (!console.find_game()){
        ret.emplace_back("Game: Ultra Sun or Ultra Moon does not run.");
        return ret;
    }
    ret.emplace_back("Game: found.");

    std::vector<double> took;
    std::vector<uint8_t> bytes;
    double ms = 0;
    for (int c = 0; c < 26; c++){
        const double before = console.real_ms();
        if (!console.read(Address::SEED, 4, bytes, ms)){
            ret.emplace_back("Memory: it cannot be read.");
            return ret;
        }
        //  (The first one finds out how to read, and can take two tries.)
        if (c > 0){
            took.push_back(console.real_ms() - before);
        }
        console.wait(20);
    }
    std::sort(took.begin(), took.end());
    ret.emplace_back(
        "A reading takes " + std::to_string(std::lround(took[took.size() / 2])) + " ms, the slowest of " +
        std::to_string(took.size()) + " took " + std::to_string(std::lround(took.back())) + " ms."
    );

    try{
        RunningGame game(console);
        try{
            game.open(4000);
        }catch (Trouble&){
            ret.emplace_back("Memory: not as expected (is the game version 1.2?). Seed and state:" + seed_and_state(console) + ".");
            return ret;
        }
        ret.emplace_back("Memory: as expected, the seed belongs to the random numbers (place " + std::to_string(game.place(ms)) + ").");
        const RunningGame::Player player = game.player();
        ret.emplace_back(
            player.both() == 0
                ? std::string("Player: no save is loaded.")
                : std::string("Player: ") + (player.version() == Version::ULTRA_SUN ? "Ultra Sun" :
                    player.version() == Version::ULTRA_MOON ? "Ultra Moon" : "game " + std::to_string(player.game)) +
                    (player.girl ? ", a girl." : ", a boy.")
        );
        const auto in_the_world = [&]{
            for (int tries = 0; tries < 10; tries++){
                if (game.numbers_run()){
                    return true;
                }
            }
            return false;
        };
        if (!in_the_world()){
            ret.emplace_back("The random numbers stand still: the player does not stand in the world.");
            return ret;
        }

        Follower follower(game.numbers(), !player.girl);
        const double started = console.now();
        size_t readings = 0;
        while (!follower.known() && console.now() - started < 45000){
            const size_t place = game.place(ms);
            follower.read(ms, place);
            readings++;
            console.wait(40);
        }
        const std::string after = std::to_string(std::lround((console.now() - started) / 1000)) + " seconds (" + std::to_string(readings) + " readings)";
        ret.emplace_back(
            follower.known()
                ? "Who blinks when was clear after " + after + ": the player and " + std::to_string(follower.models() - 1) + " more."
                : "Who blinks when was not clear after " + after + "."
        );

        if (press_home){
            console.press({{"HOME"}}, 200);
            console.wait(3000);
            const size_t before = game.place(ms);
            console.wait(1500);
            const bool stopped = game.place(ms) == before;
            console.press({{"HOME"}}, 200);
            console.wait(4000);
            const bool runs = in_the_world();
            ret.emplace_back(
                stopped && runs ? "Buttons: HOME stopped the game and HOME let it go on, so they arrive." :
                stopped ? "Buttons: HOME stopped the game, and a second HOME did not let it go on." :
                "Buttons: HOME did not stop the game, so they do not seem to arrive."
            );
        }
    }catch (RunningGame::Gone&){
        ret.emplace_back("The game was closed or started again meanwhile, or the connection was lost.");
    }
    return ret;
}


//  ---- The hunt for a shiny

namespace{

constexpr double READ_EVERY_MS = 40;
//  A moment has to be so far away to plan a press for it.
constexpr int64_t SOON_TICKS = 45;
//  So much is looked at between two readings.
constexpr int64_t TICKS_AT_ONCE = 600;
constexpr double WHO_BLINKS_MS = 90000;
constexpr double POKEMON_COMES_MS = 60000;
//  How often the program looks whether one came by itself, and how long before the
//  press it stops doing that.
constexpr double LOOK_EVERY_MS = 2000;
constexpr double NO_LOOK_MS = 1500;

double median(std::vector<double> values){
    std::sort(values.begin(), values.end());
    const size_t middle = values.size() / 2;
    return values.size() % 2 == 1 ? values[middle] : (values[middle - 1] + values[middle]) / 2;
}
std::string counted(int64_t count, const char* one, const char* more){
    return std::to_string(count) + " " + (count == 1 ? one : more);
}

}

std::string ivs_text(const std::array<uint8_t, 6>& ivs){
    std::string ret;
    for (const uint8_t iv : ivs){
        ret += (ret.empty() ? "" : "/") + std::to_string(iv);
    }
    return ret;
}
std::string time_text(double ms){
    const int64_t seconds = std::max<int64_t>(std::llround(ms / 1000), 0);
    char text[40];
    if (seconds >= 3600){
        snprintf(text, sizeof(text), "%d:%02d:%02d", (int)(seconds / 3600), (int)(seconds / 60 % 60), (int)(seconds % 60));
    }else{
        snprintf(text, sizeof(text), "%d:%02d", (int)(seconds / 60), (int)(seconds % 60));
    }
    return text;
}

std::optional<Why> why_this_one(
    const Encounter& encounter, Trainer trainer, Numbers& numbers,
    Follower& follower, int64_t planned, const SeenPokemon& seen
){
    constexpr int MOST_LATE = 60;
    constexpr int MOST_CORRECTION = 12;
    std::optional<Why> best;
    int best_cost = 0;
    for (int late = -MOST_LATE; late <= MOST_LATE; late++){
        const size_t advance = follower.advance_at(planned + late);
        const Models models = follower.models_at(planned + late);
        for (int correction = -MOST_CORRECTION; correction <= MOST_CORRECTION; correction++){
            //  What is simple is likely.
            const int cost = std::abs(late) + 3 * std::abs(correction);
            if (best && cost >= best_cost){
                continue;
            }
            for (int other = 0; other < 2; other++){
                Trainer with = trainer;
                with.shiny_charm = trainer.shiny_charm != (other == 1);
                const Pokemon pokemon = pokemon_at(encounter, with, numbers, advance, models, correction);
                if (pokemon.ec == seen.ec && pokemon.pid == seen.pid){
                    best = Why{late, correction, other == 1};
                    best_cost = cost;
                    break;
                }
                if (pokemon.ec != seen.ec){
                    break;
                }
            }
        }
    }
    return best;
}


ShinyHunt::ShinyHunt(Console& console, const ShinySettings& settings)
    : m_console(console)
    , m_settings(settings)
    , m_game(console)
    , m_step(settings.encounter->delay_type == 4)
    , m_shiny_charm(settings.shiny_charm)
    , m_lead_ms(settings.lead_ms)
{}

//  Resets the game, and gets into its memory again: it starts anew.
void ShinyHunt::reset(){
    for (int tries = 0;; tries++){
        m_console.press({{"L", "R", "START", "SELECT"}}, 600);
        m_console.wait(3000);
        try{
            double ms = 0;
            (void)m_game.place(ms);
        }catch (RunningGame::Gone&){
            break;
        }
        if (tries >= 2){
            throw Trouble{
                "The game was not reset by L + R + START + SELECT: the buttons do not arrive at the 3DS. Turn InputRedirection "
                "off and on again in the Rosalina menu (L, DOWN and SELECT, then Miscellaneous options), and start again."
            };
        }
    }
    m_console.wait(std::max(m_settings.title_ms - 3000, 0));
    m_game.open(60000);
}

//  From the title to the world. The random numbers begin to run there, and from
//  then on nothing may be pressed any more: that A would be one at the Pokemon. So A
//  is only pressed when they have stood still for a while. (One that is on its way
//  when the world begins can still do it, and the numbers can run on for half a minute
//  then: came_by_itself() sees it. Loading can take as long each time, so after that A
//  comes at another moment.)
std::optional<ShinyHunt::Outcome> ShinyHunt::walk_in(SeenPokemon& seen){
    const double again_ms = 3000 + 450 * (m_came_early % 4);
    double ms = 0;
    size_t last = m_game.place(ms);
    for (int presses = 0; presses < 20; presses++){
        if (!m_settings.encounter->gift){
            if (const std::optional<Outcome> came = came_by_itself(seen)){
                return came;
            }
        }
        m_console.press({{"A"}}, 100);
        const double pressed = m_console.now();
        double moved = pressed;
        while (m_console.now() - pressed < again_ms || (m_console.now() - moved < 2000 && m_console.now() - pressed < 20000)){
            m_console.wait(100);
            const size_t place = m_game.place(ms);
            if (place != last){
                last = place;
                moved = m_console.now();
                if (m_game.numbers_run()){
                    return std::nullopt;
                }
            }
        }
    }
    return Outcome::NOT_IN;
}

std::vector<uint32_t> ShinyHunt::pokemon_now(){
    std::vector<uint32_t> ret;
    const size_t places = m_settings.encounter->gift ? 6 : 1;
    for (size_t c = 0; c < places; c++){
        const uint32_t address = m_settings.encounter->gift
            ? Address::PARTY + (uint32_t)c * Address::PARTY_NEXT
            : Address::WILD;
        const std::optional<SeenPokemon> seen = m_game.pokemon(address);
        ret.push_back(seen ? seen->ec : 0);
    }
    return ret;
}

std::optional<SeenPokemon> ShinyHunt::new_pokemon(const std::vector<uint32_t>& before){
    for (size_t c = 0; c < before.size(); c++){
        const uint32_t address = m_settings.encounter->gift
            ? Address::PARTY + (uint32_t)c * Address::PARTY_NEXT
            : Address::WILD;
        const std::optional<SeenPokemon> seen = m_game.pokemon(address);
        if (seen && seen->species == m_settings.encounter->species && seen->ec != before[c]){
            return seen;
        }
    }
    return std::nullopt;
}

std::optional<ShinyHunt::Outcome> ShinyHunt::came_by_itself(SeenPokemon& seen){
    const std::optional<SeenPokemon> came = new_pokemon(m_at_start);
    if (!came){
        return std::nullopt;
    }
    seen = *came;
    return is_shiny(seen.pid, trainer_id(m_game.player().both()).tsv) ? Outcome::SHINY : Outcome::TOO_EARLY;
}

std::optional<SeenPokemon> ShinyHunt::wait_for_pokemon(const std::vector<uint32_t>& before){
    const double started = m_console.now();
    double pressed = started + 1500;
    while (m_console.now() - started < POKEMON_COMES_MS){
        if (const std::optional<SeenPokemon> seen = new_pokemon(before)){
            return seen;
        }
        m_console.wait(250);
        //  Through the texts of a gift. (B says no to a nickname.)
        if (m_settings.encounter->gift && m_settings.press_it && m_console.now() - pressed > 1500){
            pressed = m_console.now();
            m_console.press({{"B"}}, 100);
        }
    }
    return std::nullopt;
}

std::optional<ShinyHunt::Outcome> ShinyHunt::wait_and_press(
    Follower& follower, const Trainer& trainer, Moment& moment, SeenPokemon& seen
){
    const Encounter& encounter = *m_settings.encounter;
    const bool still = m_settings.talk_presses > 0 || !encounter.can_walk;
    const double give_up = m_console.now() + m_settings.longest_wait_s * 1000.0;
    double unknown_since = m_console.now();
    bool searching = false;
    int64_t searched = 0;
    uint64_t changes = 0;
    std::vector<Moment> found;
    std::optional<Moment> target;
    uint32_t said = 0;          //  the PID of the shiny that was told
    int64_t countdown = 1000;   //  seconds
    double looked = m_console.now();
    //  (The middle of all its ticks.)
    const auto time_of = [&](const Moment& next){
        return follower.middle_of(next.tick) + next.more_ticks * TICK_MS / 2;
    };

    for (;;){
        if (
            m_console.now() - looked >= LOOK_EVERY_MS &&
            (!target || time_of(*target) - m_lead_ms - m_console.now() > NO_LOOK_MS)
        ){
            if (const std::optional<Outcome> came = came_by_itself(seen)){
                return came;
            }
            looked = m_console.now();
        }
        double ms = 0;
        const size_t advance = m_game.place(ms);
        follower.read(ms, advance);
        const double now = m_console.now();
        if (!follower.known()){
            searching = false;
            target.reset();
            if (now - unknown_since > WHO_BLINKS_MS){
                return Outcome::UNCLEAR;
            }
            m_console.wait(READ_EVERY_MS);
            continue;
        }
        unknown_since = now;
        if (!m_said_people){
            m_said_people = true;
            const size_t others = follower.models() - 1;
            say(
                "It is clear who blinks when: the player and " + counted((int64_t)others, "other", "others") + " on the screen" +
                (others == encounter.others
                    ? "."
                    : ", and the list says " + std::to_string(encounter.others) + ". (Not wrong by itself, but tell us.)"),
                others == encounter.others ? Say::STEP : Say::BAD
            );
        }

        const int64_t tick_now = follower.tick_at(now);
        const int64_t last = tick_now + (int64_t)((give_up - now) / TICK_MS);
        if (!searching || changes != follower.changes()){
            searching = true;
            changes = follower.changes();
            searched = tick_now + SOON_TICKS;
            found.clear();
            target.reset();
        }
        const size_t before = found.size();
        const int64_t from = std::max(searched, tick_now + SOON_TICKS);
        const int64_t to = std::min(from + TICKS_AT_ONCE, follower.sure_until(last, still));
        if (to > from){
            for (Moment& next : find_shinies(
                encounter, trainer, m_game.numbers(), follower.advance_at(from), follower.models_at(from),
                0, to - from - 1, 20, m_settings.nature
            )){
                next.tick += from;
                found.emplace_back(next);
            }
            searched = to;
        }
        std::erase_if(found, [&](const Moment& next){
            return next.tick <= tick_now + 2 && !(target && target->tick == next.tick);
        });
        if (found.size() != before || !target){
            const int best = best_moment(found, tick_now);
            if (best >= 0){
                target = found[(size_t)best];
            }
        }
        if (!target && (searched >= last || last <= tick_now)){
            return Outcome::NO_SHINY_NEAR;
        }

        if (target){
            const double moment_ms = time_of(*target);
            if (said != target->pokemon.pid){
                said = target->pokemon.pid;
                countdown = 1000;
                say(
                    "A shiny " + std::string(nature_name(target->pokemon.nature)) + " " + encounter.name + " (IVs " +
                    ivs_text(target->pokemon.ivs) + ") comes " +
                    (m_step ? "with a step onto it" : "when A is pressed") + " in " + time_text(moment_ms - now) + ".",
                    Say::STEP
                );
            }
            if (m_settings.press_it){
                const double press_at = moment_ms - m_lead_ms;
                if (press_at < m_console.now() - TICK_MS / 2){
                    //  (A reading took so long. A press now would only teach us a wrong delay.)
                    say("The connection was too slow just then, and the moment is over: on to the next one.", Say::BAD);
                    m_skipped = true;
                    const int64_t over = target->tick;
                    std::erase_if(found, [&](const Moment& next){ return next.tick <= over; });
                    target.reset();
                    said = 0;
                    continue;
                }
                if (press_at - now < 200){
                    m_console.wait_exactly(std::max(press_at - m_console.now(), 0.0));
                    if (m_step){
                        m_console.press({{}, true}, 400);
                    }else{
                        m_console.press({{"A"}}, 100);
                    }
                    moment = *target;
                    return std::nullopt;
                }
            }else{
                const int64_t left = (int64_t)std::ceil((moment_ms - now) / 1000);
                for (const int64_t at : {1, 2, 3, 4, 5, 10, 30, 60}){
                    if (left > at){
                        continue;
                    }
                    if (countdown > at && left > 0){
                        countdown = at;
                        say(std::to_string(left) + "...");
                    }
                    break;
                }
                if (now >= moment_ms){
                    say(m_step ? "NOW: take the step." : "NOW: press A.", Say::STEP);
                    moment = *target;
                    return std::nullopt;
                }
            }
        }
        m_console.wait(READ_EVERY_MS);
    }
}

void ShinyHunt::learn(double late){
    m_leads.push_back(m_lead_ms + late * TICK_MS);
    if (m_leads.size() > 9){
        m_leads.erase(m_leads.begin());
    }
    m_lead_ms = std::clamp(median(m_leads), -200.0, 600.0);
}

ShinyHunt::Outcome ShinyHunt::one_round(SeenPokemon& seen){
    const Encounter& encounter = *m_settings.encounter;
    const RunningGame::Player player = m_game.player();
    if (player.both() == 0){
        throw Trouble{
            "No player is loaded yet. Load the save, stand in front of the Pokemon and start again, or turn on \"Reset the game first\"."
        };
    }
    if (encounter.version != Version::BOTH && player.version() != Version::BOTH && encounter.version != player.version()){
        throw Trouble{
            std::string(encounter.name) + " is not in " +
            (player.version() == Version::ULTRA_SUN ? "Ultra Sun" : "Ultra Moon") + "."
        };
    }
    const TrainerId id = trainer_id(player.both());
    Trainer trainer;
    trainer.tsv = id.tsv;
    trainer.trv = id.trv;
    trainer.shiny_charm = m_shiny_charm;
    trainer.synchronize = m_settings.synchronize;

    //  (Who presses the last one also presses these.)
    for (int c = 0; m_settings.press_it && c < m_settings.talk_presses; c++){
        m_console.press({{"A"}}, 100);
        m_console.wait(m_settings.talk_ms);
    }
    const std::vector<uint32_t> before = pokemon_now();
    if (encounter.gift && std::count(before.begin(), before.end(), 0u) == 0){
        throw Trouble{"The party is full. Put one Pokemon in a box and save: the program looks for the new one in the party."};
    }

    Follower follower(m_game.numbers(), !player.girl);
    Moment moment;
    m_skipped = false;
    if (const std::optional<Outcome> not_pressed = wait_and_press(follower, trainer, moment, seen)){
        return *not_pressed;
    }
    std::optional<SeenPokemon> came;
    try{
        came = wait_for_pokemon(before);
    }catch (RunningGame::Gone&){
        //  (Not "the game is gone, so reset it": the shiny can be on the screen.)
        return Outcome::NOTHING_CAME;
    }catch (ConnectionLost& lost){
        throw ConnectionLost{{"Look at the 3DS before you reset the game: the Pokemon can be there, and it can be the shiny. " + lost.message}};
    }
    if (!came){
        return Outcome::NOTHING_CAME;
    }
    seen = *came;
    if (is_shiny(seen.pid, trainer.tsv)){
        return Outcome::SHINY;
    }

    const std::string what =
        "Not shiny: " + std::string(nature_name(seen.nature)) + ", IVs " + ivs_text(seen.ivs) + ". ";
    const std::optional<Why> why = why_this_one(encounter, trainer, m_game.numbers(), follower, moment.tick, seen);
    if (!why){
        say(
            what + "It is not one that can come out of these numbers, so something else took some: tell us, with this log (seed " +
            std::to_string(m_game.numbers().seed()) + ", place " + std::to_string(moment.advance) + ", EC " + std::to_string(seen.ec) +
            ", PID " + std::to_string(seen.pid) + ").",
            Say::BAD
        );
        return Outcome::STRANGE;
    }
    //  (After the last tick that gives it, or before the first. In between it was right, and
    //  which of them it was cannot always be seen.)
    const int64_t late = why->late > 0 ? std::max<int64_t>(why->late - moment.more_ticks, 0) : why->late;
    if (m_settings.press_it){
        learn(late == 0 ? 0.0 : (double)why->late - moment.more_ticks / 2.0);
    }
    std::string text = what;
    text += late == 0
        ? "It came from the right moment"
        : "It came from " + counted(std::abs(late), "tick", "ticks") + (late < 0 ? " too early" : " too late");
    if (why->correction != 0){
        text += ", and took " + counted(std::abs(why->correction), "tick", "ticks") + (why->correction < 0 ? " less" : " more") + " than the list says (tell us)";
    }
    if (why->other_charm){
        text += std::string(", and the option about the Shiny Charm is wrong: you ") + (m_shiny_charm ? "do not have it" : "have it") +
            (m_settings.press_it ? ". The program goes on with that, but change the option too" : ". Change the option");
        m_shiny_charm = !m_shiny_charm;
    }
    text += ".";
    if (m_settings.press_it && late != 0){
        text += " From now on A is sent " + std::to_string((int)std::lround(m_lead_ms)) + " ms before the moment.";
    }
    say(text, Say::BAD);
    return Outcome::OTHER;
}

std::optional<SeenPokemon> ShinyHunt::run(){
    if (m_settings.encounter->gift && m_settings.synchronize >= 0 && m_settings.nature >= 0 && m_settings.synchronize != m_settings.nature){
        throw Trouble{
            "A gift always gets the nature of the Pokemon with Synchronize at the front of the party, so " +
            std::string(m_settings.encounter->name) + " can never be " + nature_name(m_settings.nature) +
            ". Put another Pokemon at the front, or change \"Wanted nature\"."
        };
    }
    //  (Who presses also resets.)
    bool from_here = !m_settings.reset_first || !m_settings.press_it;
    if (!from_here){
        //  (To see that the reset arrives.)
        m_game.open(15000);
    }
    int nothing = 0;
    int strange = 0;
    int not_in = 0;
    int too_early = 0;
    int unclear = 0;
    for (int resets = 0;;){
        Outcome outcome = Outcome::GONE;
        SeenPokemon seen;
        try{
            std::optional<Outcome> not_there;
            if (from_here){
                m_game.open(15000);
                m_at_start = pokemon_now();
            }else{
                resets++;
                m_console.count(Console::Count::RESET);
                reset();
                m_at_start = pokemon_now();
                not_there = walk_in(seen);
                if (!not_there && m_settings.encounter->gift){
                    //  (The party comes with the save.)
                    m_at_start = pokemon_now();
                }
            }
            if (!not_there){
                say("The seed of this start of the game is " + std::to_string(m_game.numbers().seed()) + ".");
            }
            outcome = not_there ? *not_there : one_round(seen);
        }catch (RunningGame::Gone&){}
        if (outcome == Outcome::OTHER || outcome == Outcome::STRANGE || outcome == Outcome::NO_SHINY_NEAR){
            not_in = 0;
            too_early = 0;
            unclear = 0;
        }

        switch (outcome){
        case Outcome::SHINY:
            m_console.count(Console::Count::SHINY);
            return seen;
        case Outcome::OTHER:
            m_console.count(Console::Count::OTHER);
            nothing = 0;
            strange = 0;
            break;
        case Outcome::STRANGE:
            m_console.count(Console::Count::OTHER);
            nothing = 0;
            strange++;
            if (strange >= 3){
                throw Trouble{
                    "Three times in a row a Pokemon came that cannot come out of the random numbers of the moment, so the program stopped. "
                    "Is the number of presses of A before the last one right, and is nobody else pressing buttons? If so, tell us, with "
                    "this log."
                };
            }
            break;
        case Outcome::NO_SHINY_NEAR:
            nothing = 0;
            say(
                std::string(m_skipped ? "No other shiny" : "No shiny") + " in the next " + time_text(m_settings.longest_wait_s * 1000.0) +
                " with this seed: on to another one."
            );
            break;
        case Outcome::NOT_IN:
            nothing = 0;
            not_in++;
            if (not_in >= 3){
                throw Trouble{
                    "The player did not get into the world, three times in a row: after 20 presses of A the random numbers still stand "
                    "still. Is there a save, and does the 3DS take the buttons?"
                };
            }
            say("The player did not get into the world: the game is reset again.", Say::BAD);
            break;
        case Outcome::TOO_EARLY:
            m_console.count(Console::Count::OTHER);
            nothing = 0;
            too_early++;
            m_came_early++;
            say(
                "Not shiny: " + std::string(nature_name(seen.nature)) + ", IVs " + ivs_text(seen.ivs) + ". It came before the moment" +
                (from_here
                    ? "."
                    : ": a press of A on the way into the world came just too late, and was one at the Pokemon."),
                Say::BAD
            );
            if (too_early >= 5){
                throw Trouble{
                    "Five times in a row the Pokemon came before the moment that the program waited for. Is the number of presses of A "
                    "before the last one right, and is nobody else pressing buttons? If so, tell us, with this log."
                };
            }
            break;
        case Outcome::UNCLEAR:
            nothing = 0;
            unclear++;
            //  (After a reset by the program itself another try can help: something else can have been pressed.)
            if (from_here || unclear >= 3){
                throw Trouble{
                    "The program could not find out who blinks on the screen in " +
                    std::to_string((int)(WHO_BLINKS_MS / 1000)) + " seconds. Is a menu open, or is somebody walking about? The "
                    "player has to stand in front of the Pokemon."
                };
            }
            say("It is not clear who blinks on the screen: the game is reset again.", Say::BAD);
            break;
        case Outcome::NOTHING_CAME:
            //  (No reset: it can be there, shiny, without being seen.)
            m_console.count(Console::Count::NOTHING_CAME);
            throw Trouble{
                "The program saw no Pokemon come within a minute of the moment, so it stopped. Look at the 3DS before you reset: if the "
                "Pokemon is there, it can be the shiny. If it is not: is InputRedirection still on, does the save stand right in front of "
                "the Pokemon, and is the number of presses of A until the last screen right?"
            };
        case Outcome::GONE:
            nothing++;
            m_console.count(Console::Count::NOTHING_CAME);
            say("The game was closed or started again while the program was reading it.", Say::BAD);
            if (nothing >= 3){
                throw Trouble{"Three times in a row the game was closed or started again while the program was reading it."};
            }
            break;
        }
        if (!m_settings.press_it){
            say("Reset the game and start the program again for another try.");
            return std::nullopt;
        }
        if (m_settings.most_resets > 0 && resets >= m_settings.most_resets){
            return std::nullopt;
        }
        from_here = false;
    }
}


//  ---- The trainer ID

bool id_wanted(const TrainerIdSettings& settings, const TrainerId& id){
    if (settings.tsv >= 0 && id.tsv != settings.tsv){
        return false;
    }
    return settings.patterns.empty() || std::any_of(
        settings.patterns.begin(), settings.patterns.end(),
        [&](const std::string& pattern){ return id_fits(pattern, id.shown); }
    );
}

namespace{

//  A letter, the key for "done", and B: that brings the keyboard back, and has taken
//  one number. The waits are those of the ID bot of 3DSRNGTool.
constexpr int HOLD_MS = 200;
constexpr int LETTER_MS = 500;
constexpr int DONE_MS = 3800;
constexpr int BACK_MS = 2100;

//  The place at which the keyboard for the name comes, as 3DSRNGTool has it (its first
//  place for an ID in these games). Before that the game is at the title, or at the
//  choice of the language, where a touch would choose one. Some room, as no other 3DS
//  was asked yet.
constexpr size_t KEYBOARD_PLACE = 1132;
constexpr size_t KEYBOARD_ROOM = 32;

}

double round_ms(const TrainerIdSettings& settings){
    return LETTER_MS + DONE_MS + BACK_MS + 3.0 * settings.slower_ms;
}

TrainerIdHunt::TrainerIdHunt(Console& console, const TrainerIdSettings& settings)
    : m_console(console)
    , m_settings(settings)
    , m_game(console)
{}

std::optional<TrainerId> TrainerIdHunt::run(){
    m_game.open(15000);
    try{
        double ms = 0;
        size_t place = m_game.place(ms);
        m_before = m_game.player().both();
        m_console.log(
            "The game is at place " + std::to_string(place) + " of its random numbers" +
            (m_before == 0 ? "." : ", and there is a player in its memory already."),
            Say::PLAIN
        );
        if (place + KEYBOARD_ROOM < KEYBOARD_PLACE){
            throw Trouble{
                "The game is not at the keyboard for your name yet: it is at place " + std::to_string(place) + " of its random numbers, and "
                "that keyboard comes at " + std::to_string(KEYBOARD_PLACE) + ". Nothing was pressed. Begin a new game, choose the language and "
                "go on until you can type your name. Leave the name empty, close the Rosalina menu with B, and start the program again. Is "
                "that keyboard on the screen already? Then tell us, with this log."
            };
        }
        const double each = round_ms(m_settings);
        const size_t most = (size_t)(m_settings.longest_minutes * 60000.0 / each);
        const size_t last = place + most;
        const auto id_from = [&](size_t from){
            return trainer_id_of_number(m_game.numbers().at((size_t)std::max<int64_t>((int64_t)from + m_settings.correction, 0)));
        };
        const auto find = [&]() -> bool{
            for (m_target = place; m_target <= last; m_target++){
                if (id_wanted(m_settings, id_from(m_target))){
                    return true;
                }
            }
            return false;
        };
        const auto tell = [&]{
            const TrainerId id = id_from(m_target);
            m_console.log(
                "ID No. " + shown_id(id.shown) + " (TSV " + std::to_string(id.tsv) + ") is " +
                counted((int64_t)(m_target - place), "place", "places") + " further: about " +
                time_text((double)(m_target - place) * each) + ".",
                Say::STEP
            );
        };
        if (!find()){
            m_console.log(
                "With this seed no such ID comes in the next " + time_text(m_settings.longest_minutes * 60000.0) +
                ". Close the game and begin the new game again: it takes another seed then.",
                Say::BAD
            );
            return std::nullopt;
        }
        tell();

        int stuck = 0;
        size_t told = place;
        while (place != m_target){
            if (place > m_target){
                m_console.log("The game went past it.", Say::BAD);
                if (!find()){
                    return std::nullopt;
                }
                tell();
                continue;
            }
            const int slower = m_settings.slower_ms;
            m_console.press({{}, false, 160, 120}, HOLD_MS);
            m_console.wait(LETTER_MS - HOLD_MS + slower);
            if (m_settings.japanese){
                m_console.press({{}, false, 268, 213}, HOLD_MS);
            }else{
                m_console.press({{}, false, 249, 105}, HOLD_MS);
            }
            m_console.wait(DONE_MS - HOLD_MS + slower);
            m_console.press({{"B"}}, HOLD_MS);
            m_console.wait(BACK_MS - HOLD_MS + slower);

            const size_t next = m_game.place(ms);
            stuck = next == place ? stuck + 1 : 0;
            place = next;
            if (stuck >= 3){
                throw Trouble{
                    "The random numbers stand still: three rounds of a letter, the key for \"done\" and B changed nothing. Is the "
                    "Rosalina menu closed (B)? The game stands still while it is open. Is the keyboard for the name on the screen, is it the "
                    "one that is chosen in the options, and is InputRedirection on? If a round goes too fast for the game, give it more time "
                    "in the options."
                };
            }
            if (place < m_target && place >= told + 50){
                told = place;
                tell();
            }
        }
        return id_from(m_target);
    }catch (RunningGame::Gone&){
        throw Trouble{"The game was closed or started again while the program was reading it."};
    }catch (ConnectionLost& lost){
        throw ConnectionLost{{
            lost.message + " The keyboard for the name is still on the 3DS: do not close the game. When the connection is back, make the "
            "name empty and start the program again: it goes on from there."
        }};
    }
}

std::optional<TrainerId> TrainerIdHunt::look_at_the_id(const TrainerId& wanted, int minutes){
    const double until = m_console.now() + minutes * 60000.0;
    try{
        while (m_console.now() < until){
            const uint32_t both = m_game.player().both();
            if (both == 0 || both == m_before){
                m_console.wait(2000);
                continue;
            }
            const TrainerId id = trainer_id(both);
            if (id.shown == wanted.shown && id.tsv == wanted.tsv){
                m_console.log("The game gave ID No. " + shown_id(id.shown) + ", as wanted.", Say::GOOD);
                return id;
            }
            std::string text = "The game gave ID No. " + shown_id(id.shown) + " instead of ID No. " + shown_id(wanted.shown) + ". ";
            const int64_t expected = (int64_t)m_target + m_settings.correction;
            for (int64_t off = 0; off <= 60; off++){
                for (const int64_t at : {expected + off, expected - off}){
                    if (at >= 0 && trainer_id_of_number(m_game.numbers().at((size_t)at)).shown == id.shown){
                        text += "It came from " + counted(off, "place", "places") + (at > expected ? " further" : " back") +
                            ": put " + std::to_string(m_settings.correction + (at - expected)) + " in the option \"Correction\", close the game without saving and begin again. "
                            "Tell us too, so that it is right from the start.";
                        m_console.log(text, Say::BAD);
                        return id;
                    }
                }
            }
            m_console.log(text + "It is not near the place that was wanted: tell us, with this log.", Say::BAD);
            return id;
        }
    }catch (RunningGame::Gone&){
        m_console.log("The game was closed, so the ID could not be checked.", Say::BAD);
        return std::nullopt;
    }catch (ConnectionLost& lost){
        m_console.log(lost.message + " So the ID could not be checked: look at it in the Trainer Passport of the game.", Say::BAD);
        return std::nullopt;
    }
    m_console.log("No ID came in " + std::to_string(minutes) + " minutes, so it was not checked.", Say::BAD);
    return std::nullopt;
}


}
}
}
