/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: tests of the RNG programs
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The calculation is held against what 3DSRNGTool answers. The hunts play against
 *  a made-up game: it has the memory, the people who blink, a player who stretches,
 *  a network that is late, and a clock of its own, so an hour takes no time.
 *
 */

#include <algorithm>
#include <cmath>
#include <functional>
#include <random>
#include <tuple>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "AIPlaysAll_UsumGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumRng{


namespace{

class Checks{
public:
    void operator()(bool ok, const std::string& what){
        if (!ok){
            m_failures += what + "\n";
        }
    }
    operator UnitTestResult() const{
        return m_failures.empty() ? UnitTestResult(true) : UnitTestResult(m_failures);
    }
private:
    std::string m_failures;
};


//  ---- Against 3DSRNGTool

//  For 4001 ticks one after the other (TSV 2345, from place 600, everybody's eyes
//  open): a hash of the place and all of the Pokemon, from 3DSRNGTool itself.
struct Row{
    const char* name;
    uint32_t seed;
    int synchronize;
    bool shiny_charm;
    uint64_t hash;
};
const Row ROWS[] = {
    {"Nihilego (met before)", 0xAAA12595, -1, false, 0xAD287A12FCA417AEULL},
    {"Buzzwole (met before)", 0xC72439F0, 3, false, 0xA06B69FB302121ECULL},
    {"Pheromosa", 0x70CB848F, -1, true, 0x717CCF14E5314328ULL},
    {"Xurkitree (met before)", 0xFF8CA8A2, 3, false, 0x09D2A4F1FFC8B0A9ULL},
    {"Celesteela (met before)", 0xB9960F99, -1, false, 0x2B807427AB69FABCULL},
    {"Kartana (met before)", 0xF935B424, 3, true, 0xDDA85425DC3C53A9ULL},
    {"Guzzlord (met before)", 0xE1737133, -1, false, 0x307E852DF6D9C81AULL},
    {"Type: Null", 0xBC6104F6, 3, false, 0x44C60F24EA7DF177ULL},
    {"Poipole", 0xB0F4D798, -1, false, 0xEACB21AD50BF1CF0ULL},
    {"Articuno", 0xD49C7617, 3, true, 0x65A3192B8B7C38BDULL},
    {"Zapdos", 0xE7AD1C8A, -1, false, 0x9BA4727FD93A5CEDULL},
    {"Moltres", 0xC3126261, 3, false, 0x26D926DFA24DD493ULL},
    {"Mewtwo", 0x1309984C, 3, true, 0x86E1DF23D22F79F3ULL},
    {"Raikou", 0xE605F73B, -1, true, 0x736102D6A9AAE321ULL},
    {"Entei", 0x7001035E, 3, false, 0x4891D5184D325AADULL},
    {"Suicune", 0xA8019325, -1, false, 0x2D7AE14D40F42996ULL},
    {"Lugia", 0xC3C12A40, -1, true, 0xDF168EF8ACE2D337ULL},
    {"Ho-Oh", 0x4453989F, 3, false, 0x27DE24BF29849C96ULL},
    {"Regirock", 0xEB040D72, -1, false, 0x5D4159786E07F1BBULL},
    {"Regice", 0x19210E29, 3, true, 0x356D35555EC90661ULL},
    {"Registeel", 0x10C20174, -1, false, 0xF98C377E08C9FF5BULL},
    {"Latias", 0x87313E43, 3, false, 0xFE7C2A376A711A07ULL},
    {"Latios", 0xCD48CEC6, -1, true, 0x46154776046675D2ULL},
    {"Kyogre", 0xDCDA576D, 3, false, 0x46AB6EBD7B6D656FULL},
    {"Groudon", 0xFBFFD1E8, -1, false, 0x243504920550A3C7ULL},
    {"Rayquaza", 0x75B70C27, 3, true, 0x10B9267F93B159F0ULL},
    {"Uxie", 0x55611B5A, 3, true, 0xD9DEFA7C1345B363ULL},
    {"Mesprit", 0xEF0D32F1, -1, false, 0xF0928F42469A5321ULL},
    {"Azelf", 0x9BEF8F9C, 3, false, 0x1885E43DBE698673ULL},
    {"Dialga", 0xA10D664B, -1, true, 0xE8F13B78FFB8AAA5ULL},
    {"Palkia", 0xBE32072E, 3, false, 0x173193278D10C43FULL},
    {"Heatran", 0x8753A4B5, -1, false, 0x63DE7A405DCD41FCULL},
    {"Regigigas", 0x84FB6E90, 3, true, 0xDBAB45C3177FB3ADULL},
    {"Giratina", 0xF750F0AF, -1, false, 0x15BAF75B057FE459ULL},
    {"Cresselia", 0x8C87E642, 3, false, 0x4D102F97784D3C87ULL},
    {"Cobalion", 0x0185F0B9, 3, false, 0xE180840D7C7AC969ULL},
    {"Terrakion", 0x3036E2C4, -1, true, 0xC9A74B40AB48F171ULL},
    {"Virizion", 0xB2B68F53, 3, false, 0x65050961BA24874DULL},
    {"Tornadus", 0x0BEA4C96, -1, false, 0x561283E7C4938393ULL},
    {"Thundurus", 0xAC7E9AFD, 3, true, 0xADFA34AFFDE00D6FULL},
    {"Landorus", 0x9352A038, -1, true, 0x03CC02CA38A365F3ULL},
    {"Reshiram", 0x48EF6637, -1, false, 0x307930ADFBEC3D38ULL},
    {"Zekrom", 0x4EB00E2A, 3, false, 0x707CD082D7762ADCULL},
    {"Kyurem", 0xC31E6781, 3, false, 0x077ABA8241CCC5ABULL},
    {"Xerneas", 0x5DD09AEC, 3, false, 0xC008C3D5B52A8613ULL},
    {"Yveltal", 0x3ECCD95B, -1, true, 0xDFA48123F72F0785ULL},
    {"Rowlet", 0xB21290DF, 3, false, 0x7B008AE6058B178EULL},
    {"Litten", 0xD2E028B2, -1, false, 0xD22EBA20F2DFBEE7ULL},
    {"Popplio", 0x3B69F069, 3, false, 0xC72E2E9AF800BC0FULL},
    {"Pikachu (Surf)", 0x5657D182, -1, false, 0xD2B5719EC8386C74ULL},
    {"Porygon", 0x59043004, -1, false, 0xADB34D9A64D64003ULL},
    {"Aerodactyl (gift)", 0x1D2AFB93, 3, false, 0xF46305AB41908479ULL},
    {"Cranidos", 0x3841113D, 3, true, 0xBE931A57543DBA21ULL},
    {"Shieldon", 0xB3902178, 3, false, 0x25E31952B9E53A8EULL},
    {"Tirtouga", 0x0CCE7677, 3, true, 0x2360B260915ECF45ULL},
    {"Archen", 0xB7BD616A, 3, false, 0xA4DE106B66C17C77ULL},
    {"Omanyte", 0x893721C1, 3, true, 0x4271B92DC9171DC1ULL},
    {"Kabuto", 0x7787902C, 3, false, 0xF7F9440199823E18ULL},
    {"Aerodactyl (fossil)", 0x660ECD9B, 3, false, 0x0E850C9029FA8979ULL},
    {"Lileep", 0x653E263E, -1, true, 0x004F3B9257C458AAULL},
    {"Anorith", 0xDFE19885, -1, false, 0x415B144BDA642B77ULL},
    {"Tyrunt", 0x62A5B020, 3, true, 0x18D8F76E0A45030EULL},
    {"Amaura", 0x7625A4FF, 3, false, 0x6C086B504AF5AA44ULL},
    {"Nihilego (first time)", 0x412AA487, -1, false, 0x9EB30771597FF1CFULL},
    {"Buzzwole (first time)", 0x9A56183A, 3, false, 0xC609325D633988D6ULL},
    {"Xurkitree (first time)", 0x9D8AFF7C, 3, false, 0x4E9E3980E7059B3BULL},
    {"Celesteela (first time)", 0x916554AB, -1, false, 0x1B82C5204DE32D82ULL},
    {"Kartana (first time)", 0x4303620E, 3, true, 0x5F6A2F39BB6920CFULL},
    {"Guzzlord (first time)", 0x900A8215, -1, false, 0x41A5E26919D538F5ULL},
};

uint64_t add_to_hash(uint64_t hash, uint64_t value){
    for (int c = 0; c < 8; c++){
        hash = (hash ^ (value & 0xff)) * 1099511628211ull;
        value >>= 8;
    }
    return hash;
}

class Test_UsumRng_Pokemon : public UnitTest{
public:
    Test_UsumRng_Pokemon()
        : UnitTest("AIPlaysAll::UsumRng - the same Pokemon as 3DSRNGTool, for each of the list")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        for (const Encounter& encounter : encounters()){
            const Row* row = std::find_if(std::begin(ROWS), std::end(ROWS), [&](const Row& r){ return std::string(r.name) == encounter.name; });
            check(row != std::end(ROWS), std::string("no answers for ") + encounter.name);
        }
        for (const Row& row : ROWS){
            const Encounter* encounter = find_encounter(row.name);
            if (encounter == nullptr){
                check(false, std::string("not in the list: ") + row.name);
                continue;
            }
            Trainer trainer;
            trainer.tsv = 2345;
            trainer.trv = 7;
            trainer.shiny_charm = row.shiny_charm;
            trainer.synchronize = row.synchronize;
            Numbers numbers(row.seed);
            size_t advance = 600;
            Models models;
            models.count = encounter->others + 1;
            uint64_t hash = 14695981039346656037ull;
            for (int c = 0; c <= 4000; c++){
                const Pokemon pokemon = pokemon_at(*encounter, trainer, numbers, advance, models);
                hash = add_to_hash(hash, advance);
                hash = add_to_hash(hash, pokemon.ec);
                hash = add_to_hash(hash, pokemon.pid);
                for (const uint8_t iv : pokemon.ivs){
                    hash = add_to_hash(hash, iv);
                }
                hash = add_to_hash(hash, pokemon.ability);
                hash = add_to_hash(hash, pokemon.nature);
                hash = add_to_hash(hash, pokemon.gender);
                hash = add_to_hash(hash, pokemon.shiny ? 1 : 0);
                advance = tick(numbers, advance, models);
            }
            check(hash == row.hash, std::string("other Pokemon: ") + row.name);
        }
        return check;
    }
};

class Test_UsumRng_Ids : public UnitTest{
public:
    Test_UsumRng_Ids()
        : UnitTest("AIPlaysAll::UsumRng - trainer IDs, and the place in the row from the memory")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        Numbers numbers(0x12345678);
        check(numbers.at(1132) == 0xa6c0f3312c1f95bdull && numbers.at(1135) == 0x59a6b137dbfe0f5aull, "the numbers");
        const TrainerId id = trainer_id_of_number(numbers.at(1132));
        check(id.tid == 38333 && id.sid == 11295 && id.tsv == 2970 && id.trv == 2 && id.shown == 267453, "an ID of 3DSRNGTool");
        check(shown_id(trainer_id_of_number(numbers.at(1133)).shown) == "966849", "the next one");
        check(shown_id(42) == "000042", "always six digits");

        check(id_pattern_valid("123456") && id_pattern_valid("7777**") && id_pattern_valid("******"), "patterns");
        check(!id_pattern_valid("12345") && !id_pattern_valid("12345a") && !id_pattern_valid(""), "not patterns");
        check(id_fits("7777**", 777712) && !id_fits("7777**", 777012) && id_fits("0000**", 42), "which IDs fit");

        for (const size_t place : {(size_t)0, (size_t)1, (size_t)311, (size_t)313, (size_t)477, (size_t)5000}){
            const size_t block = place == 0 ? 0 : (place - 1) / Numbers::BLOCK + 1;
            const uint32_t index = place == 0 ? 624 : (uint32_t)(((place - 1) % Numbers::BLOCK + 1) * 2);
            const std::optional<size_t> found = advance_of_state(numbers, numbers.block_end(block), index, 0, 100000);
            check(found && *found == place, "the place " + std::to_string(place));
        }
        Numbers other(0x12345679);
        check(!advance_of_state(numbers, other.block_end(3), 100, 0, 100000), "the state of another seed is not found");
        return check;
    }
};


//  ---- A made-up game

std::vector<uint8_t> scramble(uint16_t species, uint16_t tid, uint16_t sid, const Pokemon& pokemon){
    std::vector<uint8_t> clear(POKEMON_BYTES, 0);
    const auto put = [](std::vector<uint8_t>& to, size_t at, uint32_t value, size_t size){
        for (size_t c = 0; c < size; c++){
            to[at + c] = (uint8_t)(value >> (8 * c));
        }
    };
    put(clear, 0, pokemon.ec, 4);
    put(clear, 0x08, species, 2);
    put(clear, 0x0c, tid, 2);
    put(clear, 0x0e, sid, 2);
    put(clear, 0x18, pokemon.pid, 4);
    put(clear, 0x1c, pokemon.nature, 1);
    const std::array<uint8_t, 6>& iv = pokemon.ivs;
    put(clear, 0x74, iv[0] | (iv[1] << 5) | (iv[2] << 10) | (iv[5] << 15) | (iv[3] << 20) | ((uint32_t)iv[4] << 25), 4);
    uint32_t sum = 0;
    for (size_t c = 8; c < POKEMON_BYTES; c += 2){
        sum += clear[c] | ((uint32_t)clear[c + 1] << 8);
    }
    put(clear, 6, sum & 0xffff, 2);

    //  The parts A, B, C and D are in one of the 24 orders there are: this one, when
    //  the orders are sorted by the alphabet.
    const uint32_t order = ((pokemon.ec >> 13) & 31) % 24;
    std::vector<int> left{0, 1, 2, 3};
    size_t place[4];    //  which part comes first, second...
    constexpr int DIVISOR[4] = {6, 2, 1, 1};
    uint32_t rest = order;
    for (size_t part = 0; part < 4; part++){
        const size_t index = part < 3 ? rest / (uint32_t)DIVISOR[part] : 0;
        rest %= (uint32_t)DIVISOR[part];
        place[part] = (size_t)left[index];
        left.erase(left.begin() + (ptrdiff_t)index);
    }
    std::vector<uint8_t> mixed = clear;
    for (size_t part = 0; part < 4; part++){
        std::copy_n(clear.begin() + (ptrdiff_t)(8 + 56 * place[part]), 56, mixed.begin() + (ptrdiff_t)(8 + 56 * part));
    }
    uint32_t key = pokemon.ec;
    for (size_t c = 8; c < POKEMON_BYTES; c += 2){
        key = key * 0x41c64e6d + 0x6073;
        mixed[c] ^= (uint8_t)(key >> 16);
        mixed[c + 1] ^= (uint8_t)(key >> 24);
    }
    return mixed;
}


//  What the made-up game is like.
struct MadeUp{
    const Encounter* encounter = nullptr;
    uint32_t seed = 0x0badcafe;
    size_t people = 2;
    bool girl = false;
    //  A press of A at the end of so many texts makes the Pokemon come.
    int texts = 0;
    //  How late the 3DS gets a press, and by how much that differs.
    double latency_ms = 25;
    double jitter_ms = 3;
    //  Ticks that the Pokemon takes longer than the list says.
    int correction = 0;
    bool shiny_charm = false;
    //  The save stands at the Pokemon, and the game is there already.
    bool at_the_save = true;
    //  The buttons do not arrive.
    bool deaf = false;
    //  The keyboard for the name of a new game is on the screen.
    bool keyboard = false;
    //  The same new game, but still at the choice of the language.
    bool language = false;
    bool japanese = false;
    //  One reading in this many takes 700 ms.
    int stalls = 0;
    //  What comes has nothing to do with the random numbers.
    bool strange = false;
    //  The save takes so long to load, another time each time.
    double loads_from_ms = 3500;
    double loads_until_ms = 3500;
    //  A Pokemon that comes within so many places after the world began is a shiny.
    size_t shiny_at_once = 0;
    //  The connection is lost for good after the press, or after so many readings.
    bool lost_after_the_press = false;
    int lost_after = 0;
    //  One reading in this many finds the game gone.
    int gone = 0;
    //  Another version of the game: the seed and the state are not where they should be.
    enum class Memory{ AS_EXPECTED, NOT_READ, NO_SEED, OTHER };
    Memory memory = Memory::AS_EXPECTED;
};

class MadeUpGame : public Console{
public:
    static constexpr uint16_t TID = 12345;
    static constexpr uint16_t SID = 54321;

    explicit MadeUpGame(const MadeUp& settings)
        : m(settings)
        , m_random(settings.seed)
        , m_seed(settings.seed)
        , m_numbers(settings.seed)
    {
        if (m.keyboard){
            m_place = m.language ? 478 : 1133;
            m_screen = Screen::KEYBOARD;
        }else if (m.at_the_save){
            m_place = 700;
            enter_the_world();
        }else{
            m_screen = Screen::TITLE;
        }
        m_started = -100000;
    }

    virtual double now() override{ return m_now; }
    virtual void wait(double ms) override{
        run_to(m_now + std::max(ms, 0.0));
    }
    virtual void press(const Press& what, int hold_ms) override{
        m_presses++;
        if (!m.deaf){
            m_waiting.push_back({m_now + m.latency_ms + m.jitter_ms * bell(), what});
        }
        run_to(m_now + hold_ms);
    }
    virtual bool find_game() override{
        wait(20);
        m_attached = m_now - m_started > 1000;
        return m_attached;
    }
    virtual bool read(uint32_t address, size_t size, std::vector<uint8_t>& bytes, double& ms) override{
        m_readings++;
        if ((m.lost_after_the_press && m_screen == Screen::AFTER) || (m.lost_after != 0 && m_readings > m.lost_after)){
            throw ConnectionLost{{"The connection was lost."}};
        }
        if (m.gone != 0 && m_readings % m.gone == 0){
            return false;
        }
        const bool stalls = m.stalls != 0 && m_readings % m.stalls == 0;
        const double there = 3 + 5 * any() + (any() < 0.03 ? 40 : 0) + (stalls ? 700 : 0);
        const double back = 3 + 5 * any();
        const double sent = m_now;
        run_to(m_now + there);
        if (!m_attached || m_now - m_started < 1000 || m.memory == MadeUp::Memory::NOT_READ){
            return false;
        }
        bytes = memory(address, size);
        run_to(m_now + back);
        ms = (sent + m_now) / 2;
        return true;
    }
    virtual void log(const std::string& text, Say) override{
        m_log += "[" + time_text(m_now) + "] " + text + "\n";
    }
    virtual void count(Count what) override{
        if (what == Count::RESET){
            m_resets++;
        }
    }

    const std::string& text() const{ return m_log; }
    int resets() const{ return m_resets; }
    int presses() const{ return m_presses; }
    size_t place() const{ return m_place; }
    bool at_keyboard() const{ return m_screen == Screen::KEYBOARD && !m_letter; }
    //  The user types a name: the game takes the ID from a number.
    void type_the_name(int further){
        m_both = (uint32_t)m_numbers.at((size_t)((int)m_place + further));
    }

private:
    enum class Screen{ TITLE, CONTINUE, LOADING, WORLD, AFTER, KEYBOARD, ASKS, HOME };

    double any(){ return std::uniform_real_distribution<double>(0, 1)(m_random); }
    double bell(){ return std::normal_distribution<double>(0, 1)(m_random); }

    void enter_the_world(){
        m_screen = Screen::WORLD;
        m_models = Models();
        m_models.count = m.people;
        m_models.boy = !m.girl;
        for (size_t c = 0; c < m.people; c++){
            m_models.wait[c] = (int)(any() * 40) - 4;
        }
        m_models.fidget = 30 + (int)(any() * 400);
        m_next_tick = m_now + any() * TICK_MS;
        m_began = m_place;
        m_texts_left = m.texts;
        m_both = TID | ((uint32_t)SID << 16);
    }
    void start_again(){
        m_seed = m_seed * 1103515245 + 12345;
        m_numbers = Numbers(m_seed);
        m_place = 0;
        m_screen = Screen::TITLE;
        m_started = m_now;
        m_attached = false;
        m_both = 0;
        m_wild.clear();
        m_party.clear();
        m_comes = -1;
    }

    void run_to(double ms){
        while (true){
            //  What comes first.
            double next = ms;
            enum class What{ END, TICK, PRESS, SCREEN, POKEMON } what = What::END;
            if ((m_screen == Screen::WORLD || (m_screen == Screen::AFTER && m_ticks_left != 0)) && m_next_tick < next){
                next = m_next_tick;
                what = What::TICK;
            }
            for (const Waiting& waiting : m_waiting){
                if (waiting.ms < next){
                    next = waiting.ms;
                    what = What::PRESS;
                }
            }
            if (m_screen_ms >= 0 && m_screen_ms < next){
                next = m_screen_ms;
                what = What::SCREEN;
            }
            if (m_comes >= 0 && m_comes < next){
                next = m_comes;
                what = What::POKEMON;
            }
            m_now = std::max(m_now, next);
            switch (what){
            case What::END:
                return;
            case What::TICK:
                m_place = tick(m_numbers, m_place, m_models);
                m_next_tick += TICK_MS;
                if (m_screen == Screen::AFTER && m_ticks_left > 0){
                    m_ticks_left--;
                }
                break;
            case What::PRESS:{
                const auto first = std::min_element(m_waiting.begin(), m_waiting.end(), [](const Waiting& a, const Waiting& b){ return a.ms < b.ms; });
                const Press press = first->press;
                m_waiting.erase(first);
                take(press);
                break;
            }
            case What::SCREEN:
                m_screen_ms = -1;
                if (m_screen == Screen::LOADING){
                    m_place += 60;
                    enter_the_world();
                }
                break;
            case What::POKEMON:
                m_comes = -1;
                (m.encounter->gift ? m_party : m_wild) = m_coming;
                break;
            }
        }
    }

    void take(const Press& press){
        const bool a = std::find(press.buttons.begin(), press.buttons.end(), "A") != press.buttons.end();
        const bool b = std::find(press.buttons.begin(), press.buttons.end(), "B") != press.buttons.end();
        if (press.buttons.size() == 4){
            start_again();
            return;
        }
        if (press.buttons == std::vector<std::string>{"HOME"} && (m_screen == Screen::WORLD || m_screen == Screen::HOME)){
            m_screen = m_screen == Screen::HOME ? Screen::WORLD : Screen::HOME;
            m_next_tick = m_now + TICK_MS;
            return;
        }
        switch (m_screen){
        case Screen::TITLE:
            if (a && m_now - m_started > 6000){
                m_screen = Screen::CONTINUE;
                m_place = 478;
            }
            break;
        case Screen::CONTINUE:
            if (a){
                m_screen = Screen::LOADING;
                m_screen_ms = m_now + m.loads_from_ms + (m.loads_until_ms - m.loads_from_ms) * any();
            }
            break;
        case Screen::WORLD:
            if (m_texts_left > 0){
                if (a){
                    m_texts_left--;
                    m_models.fidget = -1;
                }
            }else if (m.encounter->delay_type == 4 ? press.up : a){
                Trainer trainer;
                trainer.tsv = (uint16_t)((TID ^ SID) >> 4);
                trainer.trv = (uint8_t)((TID ^ SID) & 15);
                trainer.shiny_charm = m.shiny_charm;
                Pokemon pokemon = pokemon_at(*m.encounter, trainer, m_numbers, m_place, m_models, m.correction);
                if (m.strange){
                    pokemon.ec = (uint32_t)m_random();
                    pokemon.pid = 0x00010001;
                }
                if (m_place < m_began + m.shiny_at_once){
                    pokemon.pid = ((uint32_t)(TID ^ SID) << 16);
                }
                m_coming = scramble(m.encounter->species, TID, SID, pokemon);
                //  (The numbers run on until the Pokemon is made. After a gift they never stop.)
                m_ticks_left = m.encounter->gift ? -1 : m.encounter->delay / 2 + 2;
                m_comes = m_now + 4000 + m.encounter->delay / 2 * TICK_MS;
                m_screen = Screen::AFTER;
            }
            break;
        case Screen::KEYBOARD:
            if (press.touch_x == 160 && press.touch_y == 120){
                m_letter = true;
            }else if (m_letter && press.touch_x == (m.japanese ? 268 : 249)){
                m_screen = Screen::ASKS;
                m_letter = false;
                m_place++;
            }else if (b){
                m_letter = false;
            }
            break;
        case Screen::ASKS:
            if (b){
                m_screen = Screen::KEYBOARD;
            }
            break;
        case Screen::LOADING:
        case Screen::AFTER:
        case Screen::HOME:
            break;
        }
    }

    std::vector<uint8_t> memory(uint32_t address, size_t size){
        std::vector<uint8_t> ret;
        const auto put = [&](uint32_t value, size_t bytes){
            for (size_t c = 0; c < bytes; c++){
                ret.push_back((uint8_t)(value >> (8 * c)));
            }
        };
        const bool party = m.encounter != nullptr && m.encounter->gift;
        if (m.memory != MadeUp::Memory::AS_EXPECTED){
            put(address != Address::SEED ? 0x00c0ffee : m.memory == MadeUp::Memory::NO_SEED ? 0 : 0x0badf00d, 4);
        }else if (address == Address::SEED){
            put(m_now - m_started < 2000 ? 0 : m_seed, 4);
        }else if (address == Address::STATE_END){
            const size_t block = m_place == 0 ? 0 : (m_place - 1) / Numbers::BLOCK + 1;
            for (const uint32_t word : m_numbers.block_end(block)){
                put(word, 4);
            }
            put(m_place == 0 ? 624 : (uint32_t)(((m_place - 1) % Numbers::BLOCK + 1) * 2), 4);
        }else if (address == Address::TRAINER){
            put(m_both, 4);
            put(m_both == 0 ? 0 : 32, 1);
            put(m.girl ? 1 : 0, 1);
        }else if (address == Address::PARTY && party && m_both != 0){
            Pokemon first;
            first.ec = 0x12345678;
            first.pid = 0x9abcdef0;
            first.ivs.fill(7);
            ret = scramble(25, TID, SID, first);
        }else if (address == Address::PARTY + Address::PARTY_NEXT && party){
            ret = m_party;
        }else if (address == Address::WILD){
            ret = m_wild;
        }
        ret.resize(size, 0);
        return ret;
    }

private:
    struct Waiting{
        double ms;
        Press press;
    };

    const MadeUp m;
    std::mt19937 m_random;
    double m_now = 1000;
    uint32_t m_seed;
    Numbers m_numbers;
    size_t m_place = 0;
    Models m_models;
    double m_next_tick = 0;
    double m_started = 0;
    bool m_attached = false;
    Screen m_screen = Screen::TITLE;
    double m_screen_ms = -1;
    int m_texts_left = 0;
    int m_ticks_left = 0;       //  that the numbers still run after the press, -1: for ever
    size_t m_began = 0;         //  the place where the world began
    bool m_letter = false;
    uint32_t m_both = 0;
    std::vector<Waiting> m_waiting;
    std::vector<uint8_t> m_coming;
    double m_comes = -1;
    std::vector<uint8_t> m_wild;
    std::vector<uint8_t> m_party;
    std::string m_log;
    int m_resets = 0;
    int m_presses = 0;
    int m_readings = 0;
};


class Test_UsumRng_Memory : public UnitTest{
public:
    Test_UsumRng_Memory()
        : UnitTest("AIPlaysAll::UsumRng - a scrambled Pokemon in the memory")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        for (uint32_t c = 0; c < 32; c++){
            Pokemon pokemon;
            pokemon.ec = (c << 13) | 0x345;
            pokemon.pid = 0x89abcdef;
            pokemon.nature = 17;
            pokemon.ivs = {31, 1, 2, 3, 4, 30};
            std::vector<uint8_t> bytes = scramble(793, 111, 222, pokemon);
            const std::optional<SeenPokemon> seen = unscramble(bytes);
            check(
                seen && seen->species == 793 && seen->tid == 111 && seen->sid == 222 && seen->ec == pokemon.ec &&
                seen->pid == pokemon.pid && seen->nature == 17 && seen->ivs == pokemon.ivs,
                "the order " + std::to_string(c)
            );
            bytes[100] ^= 1;
            check(!unscramble(bytes), "one that is not whole");
        }
        check(!unscramble(std::vector<uint8_t>(POKEMON_BYTES, 0)), "an empty place");
        check(is_shiny(0x12345678, (0x1234 ^ 0x5678) >> 4) && !is_shiny(0x12345678, 1), "shiny or not");
        return check;
    }
};


class Test_UsumRng_Follower : public UnitTest{
public:
    Test_UsumRng_Follower()
        : UnitTest("AIPlaysAll::UsumRng - finds out who blinks when, from readings that come late")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        std::mt19937 random(7);
        const auto any = [&]{ return std::uniform_real_distribution<double>(0, 1)(random); };
        for (size_t people = 1; people <= 8; people++){
            int right = 0;
            int wrong = 0;
            constexpr int GAMES = 12;
            for (int game = 0; game < GAMES; game++){
                Numbers truth((uint32_t)random());
                Numbers numbers(truth.seed());
                size_t place = 500 + random() % 2000;
                Models models;
                models.count = people;
                models.boy = game % 2 == 0;
                models.fidget = game % 3 == 0 ? -1 : 20 + (int)(any() * 450);
                Follower follower(numbers, models.boy);
                double next_tick = any() * TICK_MS;
                double now = 0;
                for (int c = 0; c < 900; c++){
                    now += 40 + 30 * any();
                    while (next_tick <= now){
                        place = tick(truth, place, models);
                        next_tick += TICK_MS;
                    }
                    follower.read(now + 8 * (any() - 0.5) + (any() < 0.03 ? 30 : 0), place);
                }
                if (!follower.known()){
                    continue;
                }
                check(follower.models() == people, "another number of people than " + std::to_string(people));
                const int64_t here = follower.tick_at(next_tick - TICK_MS / 2);
                constexpr int AHEAD = 300;
                if (follower.sure_until(here + AHEAD, game % 3 == 0) < here + AHEAD){
                    continue;
                }
                for (int c = 0; c < AHEAD; c++){
                    place = tick(truth, place, models);
                }
                const double off = follower.middle_of(here + AHEAD) - (next_tick - TICK_MS / 2 + AHEAD * TICK_MS);
                (follower.advance_at(here + AHEAD) == place && std::abs(off) < 12 ? right : wrong)++;
            }
            check(
                right >= GAMES * 2 / 3 && wrong == 0,
                std::to_string(people) + " people: right " + std::to_string(right) + ", wrong " + std::to_string(wrong) + " of " + std::to_string(GAMES)
            );
        }
        return check;
    }
};


class Test_UsumRng_Hunt : public UnitTest{
public:
    Test_UsumRng_Hunt()
        : UnitTest("AIPlaysAll::UsumRng - hunts against a made-up game, up to the shiny")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checks check;
        struct Case{
            const char* what;
            const char* name;
            std::function<void(MadeUp&, ShinySettings&)> change;
            int most_resets;
        };
        const Case CASES[] = {
            {"a legendary with a step", "Ho-Oh", [](MadeUp&, ShinySettings&){}, 4},
            {"an Ultra Beast with A, a girl", "Nihilego (met before)", [](MadeUp& game, ShinySettings&){ game.girl = true; }, 4},
            {"a gift, after three texts", "Type: Null", [](MadeUp& game, ShinySettings& hunt){ game.texts = hunt.talk_presses = 3; }, 4},
            {"a slow network", "Mewtwo", [](MadeUp& game, ShinySettings&){ game.latency_ms = 130; }, 5},
            {"one that takes longer than the list says", "Buzzwole (met before)", [](MadeUp& game, ShinySettings&){ game.correction = 2; }, 5},
            {"with the Shiny Charm", "Rayquaza", [](MadeUp& game, ShinySettings& hunt){ game.shiny_charm = hunt.shiny_charm = true; }, 4},
            {"readings that take long now and then", "Ho-Oh", [](MadeUp& game, ShinySettings&){ game.stalls = 23; }, 5},
            {"from the title", "Raikou", [](MadeUp& game, ShinySettings& hunt){ game.at_the_save = false; hunt.reset_first = true; }, 5},
            {"the option says Shiny Charm, and there is none", "Rayquaza", [](MadeUp&, ShinySettings& hunt){ hunt.shiny_charm = true; }, 5},
            {"a Shiny Charm that the option does not know of", "Rayquaza", [](MadeUp& game, ShinySettings&){ game.shiny_charm = true; }, 5},
        };
        uint32_t seed = 0x1234;
        for (const Case& test : CASES){
            const Encounter* encounter = find_encounter(test.name);
            if (encounter == nullptr){
                check(false, std::string("not in the list: ") + test.name);
                continue;
            }
            MadeUp game;
            game.encounter = encounter;
            game.people = encounter->others + 1;
            game.seed = seed;
            seed = seed * 69069 + 1;
            ShinySettings settings;
            settings.encounter = encounter;
            settings.most_resets = 12;
            test.change(game, settings);
            MadeUpGame console(game);
            try{
                ShinyHunt hunt(console, settings);
                const std::optional<SeenPokemon> shiny = hunt.run();
                logger.log(std::string("Hunt: ") + test.what + "\n" + console.text());
                check(shiny.has_value(), std::string("no shiny: ") + test.what);
                check(
                    !shiny || (shiny->species == encounter->species && is_shiny(shiny->pid, (MadeUpGame::TID ^ MadeUpGame::SID) >> 4)),
                    std::string("not a shiny: ") + test.what
                );
                check(console.resets() <= test.most_resets, std::string(test.what) + ": " + std::to_string(console.resets()) + " resets");
            }catch (Trouble& trouble){
                check(false, std::string(test.what) + ": " + trouble.message + "\n" + console.text());
            }
        }

        //  The report of a tester.
        const auto report_of = [](const MadeUp& game) -> std::string{
            MadeUpGame console(game);
            std::string text;
            for (const std::string& line : look_at_the_game(console, true)){
                text += line + "\n";
            }
            return text;
        };
        MadeUp looked_at;
        looked_at.encounter = find_encounter("Ho-Oh");
        std::string report = report_of(looked_at);
        check(
            report.find("Memory: as expected") != std::string::npos && report.find("Ultra Sun, a boy.") != std::string::npos &&
            report.find("the player and 1 more.") != std::string::npos && report.find("so they arrive.") != std::string::npos,
            "the report: " + report
        );
        looked_at.deaf = true;
        report = report_of(looked_at);
        check(report.find("do not seem to arrive") != std::string::npos, "the report without buttons: " + report);
        looked_at.at_the_save = false;
        report = report_of(looked_at);
        check(report.find("no save is loaded") != std::string::npos && report.find("stand still") != std::string::npos, "the report at the title: " + report);

        //  What goes wrong is said.
        const auto trouble_of = [](const MadeUp& game, const ShinySettings& settings) -> std::string{
            MadeUpGame console(game);
            try{
                (void)ShinyHunt(console, settings).run();
            }catch (Trouble& trouble){
                return trouble.message;
            }
            return std::string();
        };
        MadeUp game;
        game.encounter = find_encounter("Ho-Oh");
        ShinySettings settings;
        settings.encounter = game.encounter;
        settings.reset_first = true;
        game.deaf = true;
        check(trouble_of(game, settings).find("the buttons do not arrive") != std::string::npos, "buttons that do not arrive");
        settings.encounter = find_encounter("Lugia");
        settings.reset_first = false;
        check(trouble_of(game, settings).find("is not in Ultra Sun") != std::string::npos, "one of the other game");
        settings.encounter = game.encounter;
        game.deaf = false;
        game.strange = true;
        check(trouble_of(game, settings).find("Three times in a row") != std::string::npos, "Pokemon that do not come from the numbers");
        game.strange = false;
        game.encounter = settings.encounter = find_encounter("Type: Null");
        settings.synchronize = 3;
        settings.nature = 4;
        check(trouble_of(game, settings).find("can never be") != std::string::npos, "a gift with another nature than that of Synchronize");
        settings.synchronize = settings.nature = -1;

        //  Loading that takes another time each time: an A that comes when the world begins
        //  starts the battle. That costs a reset, and not the hunt.
        MadeUp loads;
        loads.at_the_save = false;
        loads.latency_ms = 120;
        ShinySettings one_nature;
        one_nature.reset_first = true;
        one_nature.nature = 5;
        one_nature.longest_wait_s = 60;
        one_nature.most_resets = 150;
        struct Loading{
            const char* name;
            int texts;
            double from_ms;
            double until_ms;
        };
        for (const Loading& loading : {
            Loading{"Nihilego (met before)", 0, 3000, 9000},
            Loading{"Kartana (first time)", 0, 3000, 9000},
            Loading{"Type: Null", 3, 3000, 9000},
            Loading{"Type: Null", 0, 3000, 9000},
            Loading{"Nihilego (met before)", 0, 6200, 6300},
            Loading{"Type: Null", 3, 6200, 6300},
        }){
            const std::string what = std::string(loading.name) + ", which loads in " + time_text(loading.from_ms) + " to " + time_text(loading.until_ms);
            loads.encounter = one_nature.encounter = find_encounter(loading.name);
            loads.people = loads.encounter->others + 1u;
            loads.texts = one_nature.talk_presses = loading.texts;
            loads.loads_from_ms = loading.from_ms;
            loads.loads_until_ms = loading.until_ms;
            int came_too_late = 0;
            for (uint32_t c = 0; c < 3; c++){
                loads.seed = 0x5a5a + 977 * c;
                MadeUpGame console(loads);
                try{
                    const std::optional<SeenPokemon> shiny = ShinyHunt(console, one_nature).run();
                    check(!shiny || is_shiny(shiny->pid, (MadeUpGame::TID ^ MadeUpGame::SID) >> 4), "not a shiny: " + what);
                }catch (Trouble& trouble){
                    check(false, "a hunt for " + what + ": " + trouble.message + "\n" + console.text());
                }
                for (size_t at = 0; (at = console.text().find("came just too late", at)) != std::string::npos; at++){
                    came_too_late++;
                }
            }
            check(came_too_late > 0, "no A came too late, so that was not tested: " + what);
        }
        //  And when that one is a shiny, it is not thrown away.
        for (const char* name : {"Nihilego (met before)", "Kartana (first time)", "Type: Null"}){
            loads.encounter = one_nature.encounter = find_encounter(name);
            loads.people = loads.encounter->others + 1u;
            loads.texts = one_nature.talk_presses = 0;
            loads.loads_from_ms = 6200;
            loads.loads_until_ms = 6300;
            loads.shiny_at_once = 60;
            MadeUpGame console(loads);
            try{
                const std::optional<SeenPokemon> shiny = ShinyHunt(console, one_nature).run();
                check(shiny && shiny->pid == ((uint32_t)(MadeUpGame::TID ^ MadeUpGame::SID) << 16), std::string("the shiny that came by itself: ") + name + "\n" + console.text());
            }catch (Trouble& trouble){
                check(false, std::string("a shiny that came by itself: ") + name + ": " + trouble.message + "\n" + console.text());
            }
        }
        loads.shiny_at_once = 0;
        loads.loads_from_ms = loads.loads_until_ms = 3500;
        loads.encounter = one_nature.encounter = find_encounter("Nihilego (met before)");
        loads.people = 2;

        //  The game is gone now and then, hours apart: not "three times in a row".
        loads.gone = 9000;
        {
            MadeUpGame console(loads);
            try{
                (void)ShinyHunt(console, one_nature).run();
            }catch (Trouble& trouble){
                check(false, "gone now and then: " + trouble.message);
            }
            check(console.text().find("was closed or started again") != std::string::npos, "it was never gone, so that was not tested");
        }

        //  The connection is lost for good.
        loads.gone = 0;
        loads.at_the_save = true;
        loads.lost_after_the_press = true;
        settings = ShinySettings();
        settings.encounter = loads.encounter;
        check(trouble_of(loads, settings).starts_with("Look at the 3DS before you reset"), "lost after the press");
        loads.lost_after_the_press = false;
        loads.lost_after = 200;
        check(trouble_of(loads, settings) == "The connection was lost.", "lost before the press");
        settings = ShinySettings();
        settings.encounter = game.encounter;

        //  Who presses A by hand: the program presses nothing at all.
        settings.press_it = false;
        settings.reset_first = true;
        settings.talk_presses = 2;
        {
            MadeUpGame console(game);
            std::string message;
            try{
                (void)ShinyHunt(console, settings).run();
            }catch (Trouble& trouble){
                message = trouble.message;
            }
            check(message.find("saw no Pokemon come") != std::string::npos && console.presses() == 0, "by hand: " + std::to_string(console.presses()) + " presses. " + message + "\n" + console.text());
        }
        return check;
    }
};


class Test_UsumRng_TrainerId : public UnitTest{
public:
    Test_UsumRng_TrainerId()
        : UnitTest("AIPlaysAll::UsumRng - a trainer ID against a made-up game")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        TrainerIdSettings settings;
        settings.patterns = {"77****", "**7777"};
        for (const bool japanese : {false, true}){
            MadeUp game;
            game.encounter = nullptr;
            game.keyboard = true;
            game.japanese = settings.japanese = japanese;
            MadeUpGame console(game);
            TrainerIdHunt hunt(console, settings);
            const size_t start = console.place();
            const std::optional<TrainerId> id = hunt.run();
            check(id && id_wanted(settings, *id), "an ID that was wanted");
            check(console.at_keyboard() && console.place() > start, "at the keyboard, without a letter");
            if (!id){
                continue;
            }
            console.type_the_name(0);
            const std::optional<TrainerId> came = hunt.look_at_the_id(*id, 5);
            check(came && came->shown == id->shown, "the game gave it");
        }
        {
            MadeUp game;
            game.keyboard = true;
            MadeUpGame console(game);
            settings.japanese = false;
            TrainerIdHunt hunt(console, settings);
            const std::optional<TrainerId> id = hunt.run();
            console.type_the_name(3);
            (void)hunt.look_at_the_id(*id, 5);
            check(console.text().find("put 3 in the option") != std::string::npos, "the correction is told: " + console.text());
        }
        {
            MadeUp game;
            game.keyboard = true;
            game.japanese = true;
            MadeUpGame console(game);
            std::string message;
            try{
                (void)TrainerIdHunt(console, settings).run();
            }catch (Trouble& trouble){
                message = trouble.message;
            }
            check(message.find("stand still") != std::string::npos, "the wrong keyboard");
        }
        //  Not at the keyboard yet: a touch would choose a language there, so nothing is pressed.
        {
            MadeUp game;
            game.keyboard = true;
            game.language = true;
            MadeUpGame console(game);
            std::string message;
            try{
                (void)TrainerIdHunt(console, settings).run();
            }catch (Trouble& trouble){
                message = trouble.message;
            }
            check(
                message.find("not at the keyboard for your name yet: it is at place 478 ") != std::string::npos && console.presses() == 0,
                "the choice of the language, " + std::to_string(console.presses()) + " presses: " + message
            );
        }
        {
            MadeUp game;
            game.keyboard = true;
            game.lost_after = 12;
            MadeUpGame console(game);
            std::string message;
            try{
                (void)TrainerIdHunt(console, settings).run();
            }catch (Trouble& trouble){
                message = trouble.message;
            }
            check(message.find("The keyboard for the name is still on the 3DS") != std::string::npos, "the connection is lost: " + message);
        }
        //  Another version of the game: it says what is wrong, and the log what was there.
        for (const auto& [memory, why, there] : {
            std::tuple<MadeUp::Memory, const char*, const char*>
            {MadeUp::Memory::NOT_READ, "it cannot be read", "(not read) (not read)."},
            {MadeUp::Memory::NO_SEED, "there is no seed", " 00000000 00c0ffee 00000000"},
            {MadeUp::Memory::OTHER, "the seed does not belong", " 0badf00d 00c0ffee 00000000"},
        }){
            MadeUp game;
            game.keyboard = true;
            game.memory = memory;
            MadeUpGame console(game);
            std::string message;
            try{
                (void)TrainerIdHunt(console, settings).run();
            }catch (Trouble& trouble){
                message = trouble.message;
            }
            check(
                message.find(std::string("not as expected: ") + why) != std::string::npos && console.text().find(there) != std::string::npos,
                std::string("another version, ") + why + ": " + message + "\n" + console.text()
            );
        }
        return check;
    }
};

}


void add_tests_UsumGame(UnitTestDatabase& database){
    database.add<Test_UsumRng_Pokemon>();
    database.add<Test_UsumRng_Ids>();
    database.add<Test_UsumRng_Memory>();
    database.add<Test_UsumRng_Follower>();
    database.add<Test_UsumRng_Hunt>();
    database.add<Test_UsumRng_TrainerId>();
}


}
}
}
