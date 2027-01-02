/*  Slot Machine Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The Slot Machine Farmer's control loop and reel reader, played against a simulated machine: the reels are drawn
 *  from the reader's own signatures, the clock is virtual, and the video and the controller each have a delay.
 *  The machine takes its chances from any random numbers, or (for the RNG mode) from the game's own generator.
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <string>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_SlotReelReader.h"
#include "PokemonFRLG_SlotMachineLogic.h"
#include "PokemonFRLG_SlotMachineSession.h"
#include "PokemonFRLG_SlotMachine_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace SlotMachineData;


namespace{

constexpr int LINES[5][3] = {{0, 3, 6}, {1, 4, 7}, {2, 5, 8}, {0, 4, 8}, {2, 4, 6}};
constexpr int CHERRY = 4;

//  The outcomes the machine can decide on when the reels start.
enum Bias{ NONE, CHERRIES2, CHERRIES3, MAGSHELL, PIKAPSY, ROCKET, SEVEN };

bool fits(int bias, int icon){
    switch (bias){
    case CHERRIES2:
    case CHERRIES3: return icon == CHERRY;
    case MAGSHELL:  return icon == 5 || icon == 6;
    case PIKAPSY:   return icon == 2 || icon == 3;
    case ROCKET:    return icon == 1;
    case SEVEN:     return icon == 0;
    default:        return false;
    }
}

int wrap(int pos){
    return (pos % REEL_LENGTH + REEL_LENGTH) % REEL_LENGTH;
}

//  One color of a cell. FireRed has three icons of its own.
float signature(bool firered, int row, int icon, int third, int column, int channel){
    for (int i = 0; firered && i < 3; i++){
        if (icon == FIRERED_ICONS[i]){
            return FIRERED_SIGNATURES[row][i][third][column][channel];
        }
    }
    return SIGNATURES[row][icon][third][column][channel];
}

//  The reels in GBA pixels, drawn with a color gain and some noise as of a capture card.
void draw_reels(ImageRGB32& image, const std::array<int, 3>& states, std::minstd_rand& rng, bool firered){
    const double gain[3] = {0.94, 1.0, 0.9};
    for (int reel = 0; reel < 3; reel++){
        const int pos = slot_state_pos(states[reel]);
        const int sub = slot_state_sub(states[reel]);
        for (int row = 0; row < CELL_ROWS; row++){
            const int q = 3 + row - sub;
            const int icon = REELS[reel][(pos + q / 3) % REEL_LENGTH];
            for (int column = 0; column < CELL_COLS; column++){
                uint32_t pixel = 0xff;
                for (int channel = 0; channel < 3; channel++){
                    const double noise = (double)(rng() % 7) - 3;
                    const double value = signature(firered, row, icon, q % 3, column, channel) * gain[channel] + noise;
                    pixel = (pixel << 8) | (uint32_t)std::clamp(value, 0., 255.);
                }
                const size_t left = (size_t)(64 + 40 * reel + CELL * column);
                const size_t top = (size_t)(WINDOW_Y + CELL * row);
                for (size_t y = top; y < top + CELL; y++){
                    for (size_t x = left; x < left + CELL; x++){
                        image.pixel(x, y) = pixel;
                    }
                }
            }
        }
    }
}


//  The machine: one step per game frame.
class Machine{
public:
    //  game_rng: draw as the game does, from its generator, which goes on by two steps per frame.
    explicit Machine(uint32_t seed, bool game_rng = false)
        : m_rng(seed)
        , m_game_rng(game_rng)
        , m_state(seed)
    {}

    std::array<int, 3> states() const{
        std::array<int, 3> ret;
        for (int r = 0; r < 3; r++){
            ret[r] = slot_state_wrap(3 * m_pos[r] - m_sub[r]);
        }
        return ret;
    }
    int64_t paid() const{ return m_paid; }
    uint64_t spins() const{ return m_spins; }

    void step(bool a_pressed, bool down_pressed, bool start_pressed){
        if (m_game_rng){
            draw();
            draw();
        }
        if (m_pause > 0){
            m_pause--;
            return;
        }
        if (m_to_pay > 0){
            //  The coins are counted out one by one, or all at once with START. No bet before they are.
            m_to_pay = start_pressed ? 0 : m_to_pay - 1;
            return;
        }
        if (m_reel < 0){
            if (down_pressed && ++m_bet == 3){
                start();
            }
            return;
        }
        if (a_pressed && m_dest[m_reel] < 0){
            m_dest[m_reel] = destination(m_reel);
        }
        for (int r = m_reel; r < 3; r++){
            if (m_sub[r] == 0 && m_pos[r] == m_dest[r]){
                continue;
            }
            if (++m_sub[r] == 3){
                m_sub[r] = 0;
                m_pos[r] = wrap(m_pos[r] - 1);
            }
        }
        if (m_sub[m_reel] == 0 && m_pos[m_reel] == m_dest[m_reel]){
            if (++m_reel == 3){
                finish();
            }
        }
    }

private:
    //  The next random number, 0 to 65535.
    uint32_t draw(){
        if (!m_game_rng){
            return (uint32_t)(m_rng() >> 8) & 0xffff;
        }
        m_state = m_state * 1103515245u + 24691u;
        return m_state >> 16;
    }
    //  After the outcome the game sometimes draws a few times more: a streak of 5 or 60 spins that changes nothing here.
    void draw_streak(int bias){
        if (m_streak == 0 && (draw() & 0x3fff) < 82){
            m_streak = (draw() & 1) ? 5 : 60;
        }
        if (m_streak != 0){
            if (bias == NONE && (draw() & 0x3fff) < 11469){
                m_streak = (draw() & 1) ? 5 : 60;
            }
            m_streak--;
        }
    }
    void start(){
        m_bet = 0;
        m_reel = 0;
        m_dest = {-1, -1, -1};
        m_spins++;
        const int value = (int)(draw() >> 2);
        if (m_bias < ROCKET){
            //  Of 16384 (the first machine).
            const int chances[] = {8097, 11947, 13872, 14835, 15316, 15356};
            m_bias = NONE;
            while (m_bias < SEVEN && value >= chances[m_bias]){
                m_bias++;
            }
            draw_streak(m_bias);
        }
    }
    void finish(){
        m_reel = -1;
        const int stop[3] = {m_pos[0], m_pos[1], m_pos[2]};
        const int coins = SlotMachineLogic::slot_payout(stop);
        m_paid += coins;
        if (coins > 0){
            m_bias = NONE;
        }
        //  The fanfare, during which no button does anything.
        m_pause = coins >= 100 ? 250 : coins > 0 ? 150 : 30;
        m_to_pay = 8 * coins;
    }

    std::array<int, 9> icons(int pos0, int pos1, int pos2) const{
        std::array<int, 9> ret;
        ret.fill(-1);
        const int pos[3] = {pos0, pos1, pos2};
        for (int r = 0; r < 3; r++){
            for (int i = 0; i < 3 && pos[r] >= 0; i++){
                ret[r * 3 + i] = REELS[r][(pos[r] + 1 + i) % REEL_LENGTH];
            }
        }
        return ret;
    }
    static bool cherry_in_first(const std::array<int, 9>& icon){
        return std::count(icon.begin(), icon.begin() + 3, CHERRY) > 0;
    }

    bool second_allowed(int pos) const{
        const std::array<int, 9> icon = icons(m_pos[0], pos, -1);
        bool any_pair = false;
        bool bias_pair = false;
        for (const auto& line : LINES){
            const bool pair = icon[line[0]] == icon[line[1]];
            any_pair |= pair;
            bias_pair |= pair && fits(m_bias, icon[line[0]]);
        }
        switch (m_bias){
        case NONE:      return !cherry_in_first(icon) && any_pair;
        case CHERRIES2: return !any_pair && cherry_in_first(icon);
        default:        return bias_pair;
        }
    }
    bool third_allowed(int pos) const{
        const std::array<int, 9> icon = icons(m_pos[0], m_pos[1], pos);
        bool cherries = false;
        bool any_line = false;
        bool bias_line = false;
        for (const auto& line : LINES){
            const bool pair = icon[line[0]] == icon[line[1]];
            const bool all = pair && icon[line[0]] == icon[line[2]];
            cherries |= pair && icon[line[0]] == CHERRY;
            any_line |= all;
            bias_line |= all && fits(m_bias, icon[line[0]]);
        }
        switch (m_bias){
        case NONE:      return !cherry_in_first(icon) && !any_line;
        case CHERRIES2: return !cherries && cherry_in_first(icon);
        case CHERRIES3: return cherries;
        default:        return bias_line;
        }
    }

    //  Where a reel stops when it is pressed now: up to four positions on, as the outcome asks.
    int destination(int reel){
        const int next = wrap(m_pos[reel] - (m_sub[reel] != 0 ? 1 : 0));
        if (reel > 0){
            for (int i = 0; i < 5; i++){
                const int pos = wrap(next - i);
                if (reel == 1 ? second_allowed(pos) : third_allowed(pos)){
                    return pos;
                }
            }
            return wrap(next - (m_bias >= ROCKET ? 4 : 0));
        }
        std::vector<int> choices;
        for (int i = 0; i < 5; i++){
            const std::array<int, 9> icon = icons(wrap(next - i), -1, -1);
            const bool ok = m_bias == NONE
                ? !cherry_in_first(icon)
                : i == 0
                    ? std::any_of(icon.begin(), icon.begin() + 3, [&](int x){ return fits(m_bias, x); })
                    : fits(m_bias, icon[0]);
            if (ok){
                choices.push_back(i);
            }
        }
        const uint32_t number = draw();
        const int skip = choices.empty() ? (int)(number % 5) : choices[number % choices.size()];
        return wrap(next - skip);
    }

    std::minstd_rand m_rng;
    const bool m_game_rng;
    uint32_t m_state;
    int m_streak = 0;
    std::array<int, 3> m_pos{};
    std::array<int, 3> m_sub{};
    std::array<int, 3> m_dest{-1, -1, -1};
    int m_reel = -1;        //  The reel to stop next. -1: the bet.
    int m_bet = 0;
    int m_bias = NONE;
    int m_pause = 0;
    int m_to_pay = 0;
    int64_t m_paid = 0;
    uint64_t m_spins = 0;
};


class SimulatedIO : public SlotIO{
public:
    static constexpr double GAME_FPS = 60.0059;
    static constexpr double VIDEO_FPS = 59.94;

    SimulatedIO(Logger& logger, double video_delay, double input_delay, bool firered = false, bool game_rng = false)
        : m_logger(logger)
        , m_machine(12345, game_rng)
        , m_noise(1)
        , m_video_delay(video_delay)
        , m_input_delay(input_delay)
        , m_firered(firered)
        , m_image(240, 160)
        , m_view(m_image)
    {
        m_image.fill(0xff000000);
    }
    const Machine& machine() const{ return m_machine; }
    int offset() const{ return m_offset; }

    virtual double now() override{ return m_now; }
    virtual double next_frame() override{
        m_video_frame = std::max(m_video_frame + 1, (int64_t)std::floor(m_now * VIDEO_FPS));
        const double t = (double)m_video_frame / VIDEO_FPS;
        m_now = std::max(m_now, t);
        run_game(t - m_video_delay);
        draw_reels(m_image, m_machine.states(), m_noise, m_firered);
        return t;
    }
    virtual const ImageViewRGB32& game() const override{ return m_view; }
    virtual void save_frame(const std::string&) override{}

    virtual void press(SlotButton button, int hold_ms) override{
        const double start = m_now + m_input_delay;
        m_presses.push_back({button, start, start + hold_ms / 1000.});
        m_now += hold_ms / 1000.;
    }
    virtual void press_at(SlotButton button, double t, int hold_ms) override{
        m_now = std::max(m_now, t);
        press(button, hold_ms);
    }
    virtual void wait(double seconds) override{ m_now += seconds; }

    virtual void log(const std::string& message, SlotLogLevel level) override{
        if (level == SlotLogLevel::WARNING || level == SlotLogLevel::ERROR || level == SlotLogLevel::CALIBRATION){
            m_logger.log(message);
        }
    }
    virtual void stats_changed(const SlotStats&) override{}
    virtual void offset_changed(int offset_ms) override{ m_offset = offset_ms; }
    virtual bool begin_spin(SlotConfig&) override{ return true; }

private:
    struct Press{
        SlotButton button;
        double start;
        double end;
    };

    void run_game(double until){
        while ((double)(m_game_frame + 1) / GAME_FPS <= until){
            m_game_frame++;
            const double t = (double)m_game_frame / GAME_FPS;
            bool a = false;
            bool down = false;
            bool start = false;
            for (const Press& item : m_presses){
                if (item.start <= t && t < item.end){
                    down |= item.button == SlotButton::DOWN;
                    a |= item.button == SlotButton::A || item.button == SlotButton::A_PLUS;
                    start |= item.button == SlotButton::A_PLUS;
                }
            }
            std::erase_if(m_presses, [&](const Press& item){ return item.end <= t; });
            m_machine.step(a && !m_last_a, down && !m_last_down, start && !m_last_start);
            m_last_a = a;
            m_last_down = down;
            m_last_start = start;
        }
    }

    Logger& m_logger;
    Machine m_machine;
    std::minstd_rand m_noise;
    const double m_video_delay;
    const double m_input_delay;
    const bool m_firered;
    ImageRGB32 m_image;
    ImageViewRGB32 m_view;
    std::vector<Press> m_presses;
    double m_now = 1.0;
    int64_t m_video_frame = 0;
    int64_t m_game_frame = 0;
    bool m_last_a = false;
    bool m_last_down = false;
    bool m_last_start = false;
    int m_offset = 0;
};


class Test_SlotReelReader : public UnitTest{
public:
    Test_SlotReelReader(std::string name, bool firered)
        : UnitTest("PokemonFRLG::SlotReelReader - every reel state, " + std::move(name))
        , m_firered(firered)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        SlotReelReader reader;
        ImageRGB32 image(240, 160);
        std::minstd_rand rng(1);
        for (int state = 0; state < NUM_STATES; state++){
            draw_reels(image, {state, state, state}, rng, m_firered);
            for (int reel = 0; reel < 3; reel++){
                const SlotReelReader::Scores scores = reader.scores(image, reel);
                //  Reels 2 and 3 repeat short runs of icons: the state must be among the candidates.
                if (reel == 0
                    ? SlotReelReader::best_of(scores).state != state
                    : !SlotReelReader::is_candidate(scores, state, 1.5)
                ){
                    return "Reel " + std::to_string(reel + 1) + " in state " + std::to_string(state) +
                        " was read as " + std::to_string(SlotReelReader::best_of(scores).state) + ".";
                }
            }
        }
        return true;
    }

private:
    const bool m_firered;
};


class Test_SlotSession : public UnitTest{
public:
    //  Delays in seconds. offset_ms: the press offset to start with (right is minus the two delays).
    Test_SlotSession(std::string name, double video_delay, double input_delay, int offset_ms, bool firered = false)
        : UnitTest("PokemonFRLG::SlotMachineSession - " + std::move(name))
        , m_video_delay(video_delay)
        , m_input_delay(input_delay)
        , m_offset_ms(offset_ms)
        , m_firered(firered)
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        SimulatedIO io(logger, m_video_delay, m_input_delay, m_firered);
        SlotReelReader reader;
        SlotConfig config;
        config.num_spins = 150;
        config.stop_at_coins = 1000000;
        SlotSessionResult result;
        try{
            result = run_slot_session(io, reader, config, m_offset_ms, true);
        }catch (SlotError& e){
            return std::string("The session failed: ") + e.what();
        }
        const SlotStats& stats = result.stats;
        const std::string summary =
            std::to_string(stats.spins) + " spins, " + std::to_string(stats.jackpots) + " jackpots, " +
            std::to_string(stats.coins_won) + " coins won (the machine paid " + std::to_string(io.machine().paid()) +
            "), " + std::to_string(stats.missed) + " missed presses, " + std::to_string(stats.off_target) +
            " off target, offset " + std::to_string(result.offset_ms) + " ms";
        logger.log(summary);
        if (stats.spins != config.num_spins || io.machine().spins() != stats.spins || stats.errors != 0){
            return "Not every spin was played: " + summary;
        }
        if ((int64_t)stats.coins_won != io.machine().paid()){
            return "The coins do not match: " + summary;
        }
        if (result.coins_estimate != io.machine().paid() - 3 * (int64_t)stats.spins){
            return "The estimate of the coins is wrong: " + summary;
        }
        //  With presses at random about 2% of the spins are jackpots, with this policy 47%.
        if (stats.jackpots < stats.spins * 3 / 10){
            return "Too few jackpots: " + summary;
        }
        if (std::abs(result.offset_ms + (m_video_delay + m_input_delay) * 1000) > 35){
            return "The press offset was not found: " + summary;
        }
        return true;
    }

private:
    const double m_video_delay;
    const double m_input_delay;
    const int m_offset_ms;
    const bool m_firered;
};


//  A press offset is kept within one turn of the reels.
class Test_SlotPressOffset : public UnitTest{
public:
    Test_SlotPressOffset()
        : UnitTest("PokemonFRLG::SlotMachineLogic - normalize_offset_ms()")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const double turn = NUM_STATES * 1000. / 60;     //  1050 ms
        for (const double offset : {-899., -500., -100., 0., 149.}){
            for (int turns = -3; turns <= 3; turns++){
                const double got = SlotMachineLogic::normalize_offset_ms(offset + turns * turn, 60);
                if (std::abs(got - offset) > 0.001){
                    return std::to_string(offset + turns * turn) + " ms became " + std::to_string(got) + " ms.";
                }
            }
        }
        return true;
    }
};


//  Starting Coins 0 (unknown): the session still stops at the coin target.
class Test_SlotCoinTarget : public UnitTest{
public:
    Test_SlotCoinTarget()
        : UnitTest("PokemonFRLG::SlotMachineSession - coin target with unknown starting coins")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        SimulatedIO io(logger, 0.070, 0.030);
        SlotReelReader reader;
        SlotConfig config;
        config.num_spins = 500;
        config.stop_at_coins = 1000;
        try{
            const SlotSessionResult result = run_slot_session(io, reader, config, -100, true);
            if (result.coins_estimate < 1000 || result.coins_estimate > 1400){
                return "Stopped at " + std::to_string(result.coins_estimate) + " coins, not at 1000.";
            }
        }catch (SlotError& e){
            return std::string("The session failed: ") + e.what();
        }
        return true;
    }
};

}


void add_tests_SlotMachine(UnitTestDatabase& database){
    database.add<Test_SlotReelReader>("LeafGreen", false);
    database.add<Test_SlotReelReader>("FireRed", true);
    database.add<Test_SlotSession>("150 spins, the default offset right", 0.070, 0.030, -100);
    database.add<Test_SlotSession>("150 spins, FireRed", 0.070, 0.030, -100, true);
    database.add<Test_SlotSession>("150 spins, a slow capture card", 0.150, 0.040, -100);
    database.add<Test_SlotSession>("150 spins, an offset a turn of the reels too high", 0.070, 0.030, 950);
    database.add<Test_SlotPressOffset>();
    database.add<Test_SlotCoinTarget>();
}


}
}
}
