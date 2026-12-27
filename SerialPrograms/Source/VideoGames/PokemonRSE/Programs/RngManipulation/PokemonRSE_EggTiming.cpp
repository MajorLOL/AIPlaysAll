/*  RSE Egg Timing
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <random>
#include <string>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonRSE_EggCore.h"
#include "PokemonRSE_EggTiming.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;


namespace{

const int OFFSET_RANGE = 80;
const int MOST_CALIBRATION = 120;
//  How many pictures a press can be off, to each side.
const int REACH = 5;
const double STRAY_PRESSES = 0.06;
const double STRAY_JITTER = 2.0;
//  Seen wrong, or a person on the map took a random number more than in the other tries.
const double SURPRISE = 0.08;
const double KNOWN = 0.9;
//  The clocks of the board and the console differ by this part.
const double CLOCK_DRIFT = 4e-5;

double egg_share(AdvEggCompatibility compatibility){
    switch (compatibility){
    case AdvEggCompatibility::low:
        return 0.2;
    case AdvEggCompatibility::medium:
        return 0.5;
    case AdvEggCompatibility::high:
        return 0.7;
    }
    return 0.5;
}
double below(double x, double deviation){
    return 0.5 * std::erfc(-x / (deviation * std::sqrt(2.0)));
}
double doubt(double chance){
    return chance <= 0 || chance >= 1 ? 0 : -chance * std::log2(chance) - (1 - chance) * std::log2(1 - chance);
}
double bell(double distance, double deviation){
    const double x = distance / deviation;
    //  Flat far away: a guess that is far off is still learned.
    return std::exp(-0.5 * x * x) + 0.01;
}

//  What the game rolls at each of these advances.
class Rolls{
public:
    Rolls(AdvEggCompatibility compatibility, int64_t first, int64_t last)
        : m_first(first)
    {
        for (int64_t advance = first; advance <= last; advance++){
            const std::optional<uint32_t> pid = advance > 0
                ? emerald_egg_pid(static_cast<uint32_t>(advance), 0, compatibility)
                : std::nullopt;
            m_low.emplace_back(pid ? static_cast<int32_t>(*pid & 0xffff) : -1);
        }
    }
    bool egg(int64_t advance) const{
        return m_low[static_cast<size_t>(advance - m_first)] >= 0;
    }
    //  Only where there is an egg.
    uint32_t pid(int64_t advance, int calibration) const{
        return (static_cast<uint32_t>(emerald_egg_high(static_cast<uint32_t>(advance), calibration)) << 16)
            | static_cast<uint32_t>(m_low[static_cast<size_t>(advance - m_first)]);
    }

private:
    int64_t m_first;
    std::vector<int32_t> m_low;
};

bool fits(const Rolls& rolls, int64_t advance, int calibration, const EggLook& look, int16_t gender_threshold){
    if (rolls.egg(advance) != look.egg){
        return false;
    }
    if (!look.egg || look.nature == AdvNature::Any){
        return true;
    }
    const uint32_t pid = rolls.pid(advance, calibration);
    if (static_cast<AdvNature>(pid % 25) != look.nature){
        return false;
    }
    const AdvGender gender = gender_from_gender_value(static_cast<uint8_t>(pid & 0xff), gender_threshold);
    return look.gender == AdvGender::Any || gender == AdvGender::Any || gender == look.gender;
}

}   //  namespace


EggStepModel::EggStepModel(const Settings& settings)
    : m_settings(settings)
    , m_first_offset(static_cast<int>(std::floor(settings.offset)) - OFFSET_RANGE)
    , m_offsets((2 * OFFSET_RANGE + 1) * PARTS)
    , m_calibrations(MOST_CALIBRATION + 1)
{
    m_chances.resize(static_cast<size_t>(m_offsets) * static_cast<size_t>(m_calibrations));
    double sum = 0;
    for (int o = 0; o < m_offsets; o++){
        const double offset = m_first_offset + static_cast<double>(o) / PARTS;
        for (int c = 0; c < m_calibrations; c++){
            const double difference = (offset - settings.offset) - (c - settings.calibration);
            const double chance = bell(offset - settings.offset, settings.offset_uncertainty)
                * bell(c - settings.calibration, settings.calibration_uncertainty)
                * bell(difference, settings.difference_uncertainty);
            m_chances[cell(o, c)] = chance;
            sum += chance;
        }
    }
    for (double& chance : m_chances){
        chance /= sum;
    }
}

int64_t EggStepModel::first_advance(double picture, int offset_index) const{
    return static_cast<int64_t>(std::floor(picture + static_cast<double>(offset_index) / PARTS)) + m_first_offset - REACH;
}
std::vector<double> EggStepModel::weights(double picture, int offset_index) const{
    const double moment = picture + static_cast<double>(offset_index) / PARTS;
    const double part = moment - std::floor(moment);
    std::vector<double> ret(2 * REACH + 1);
    for (int c = -REACH; c <= REACH; c++){
        const double from = c - part;
        ret[static_cast<size_t>(c + REACH)] =
            (1 - STRAY_PRESSES) * (below(from + 1, m_settings.jitter) - below(from, m_settings.jitter)) +
            STRAY_PRESSES * (below(from + 1, STRAY_JITTER) - below(from, STRAY_JITTER));
    }
    return ret;
}
void EggStepModel::blur(double pictures){
    if (pictures < 0.1){
        return;
    }
    const int reach = static_cast<int>(std::ceil(3 * pictures * PARTS));
    std::vector<double> kernel(static_cast<size_t>(2 * reach + 1));
    for (int c = -reach; c <= reach; c++){
        const double x = c / (pictures * PARTS);
        kernel[static_cast<size_t>(c + reach)] = std::exp(-0.5 * x * x);
    }
    std::vector<double> blurred(m_chances.size(), 0);
    double sum = 0;
    for (int o = 0; o < m_offsets; o++){
        for (int d = -reach; d <= reach; d++){
            const int to = o + d;
            if (to < 0 || to >= m_offsets){
                continue;
            }
            const double weight = kernel[static_cast<size_t>(d + reach)];
            for (int c = 0; c < m_calibrations; c++){
                blurred[cell(to, c)] += weight * m_chances[cell(o, c)];
            }
        }
    }
    for (double chance : blurred){
        sum += chance;
    }
    for (double& chance : blurred){
        chance /= sum;
    }
    m_chances = std::move(blurred);
}

void EggStepModel::add(double picture, const EggLook& look){
    if (m_last_picture >= 0){
        blur(std::abs(picture - m_last_picture) * CLOCK_DRIFT);
    }
    m_last_picture = picture;

    const double eggs = egg_share(m_settings.compatibility);
    const bool hatched = look.egg && look.nature != AdvNature::Any;
    const double anything = (look.egg ? eggs : 1 - eggs) * (hatched ? 1. / 50 : 1.);
    const Rolls rolls(m_settings.compatibility, first_advance(picture, 0), first_advance(picture, m_offsets - 1) + 2 * REACH);
    const std::vector<double> lands[PARTS] = {weights(picture, 0), weights(picture, 1)};
    double sum = 0;
    for (int o = 0; o < m_offsets; o++){
        const std::vector<double>& chances = lands[o % PARTS];
        const int64_t first = first_advance(picture, o);
        double fit = 0;
        for (int c = 0; c < m_calibrations; c++){
            if (c == 0 || hatched){
                fit = 0;
                for (size_t p = 0; p < chances.size(); p++){
                    if (fits(rolls, first + static_cast<int64_t>(p), c, look, m_settings.gender_threshold)){
                        fit += chances[p];
                    }
                }
                fit = (1 - SURPRISE) * fit + SURPRISE * anything;
            }
            double& chance = m_chances[cell(o, c)];
            chance *= fit;
            sum += chance;
        }
    }
    for (double& chance : m_chances){
        chance /= sum;
    }
    m_log_influence += std::log(sum * (hatched ? 50 : 1));
    m_tries++;
    m_eggs += look.egg ? 1 : 0;
}

double EggStepModel::odds_of_no_influence() const{
    //  The other explanation: each try gives an egg with the same chance, whatever the press. Nobody knows that chance, but
    //  it is mostly close to 0 or 1: the step that counts is always taken at the same moment then.
    const double EDGE = 0.3;
    const double none =
        std::lgamma(m_eggs + EDGE) + std::lgamma(m_tries - m_eggs + EDGE) - std::lgamma(m_tries + 2 * EDGE) -
        2 * std::lgamma(EDGE) + std::lgamma(2 * EDGE);
    return std::exp(std::min(none - m_log_influence, 50.0));
}


std::vector<double> EggStepModel::offsets() const{
    std::vector<double> ret(static_cast<size_t>(m_offsets), 0);
    for (int o = 0; o < m_offsets; o++){
        for (int c = 0; c < m_calibrations; c++){
            ret[static_cast<size_t>(o)] += m_chances[cell(o, c)];
        }
    }
    return ret;
}
double EggStepModel::offset() const{
    const std::vector<double> chances = offsets();
    double best = -1;
    double ret = m_settings.offset;
    for (int o = PARTS; o + PARTS < m_offsets; o++){
        double sum = 0;
        double mean = 0;
        for (int c = o - PARTS; c <= o + PARTS; c++){
            sum += chances[static_cast<size_t>(c)];
            mean += chances[static_cast<size_t>(c)] * c;
        }
        if (sum > best){
            best = sum;
            ret = m_first_offset + mean / sum / PARTS;
        }
    }
    return ret;
}
double EggStepModel::offset_confidence() const{
    const std::vector<double> chances = offsets();
    double best = 0;
    for (int o = PARTS; o + PARTS < m_offsets; o++){
        double sum = 0;
        for (int c = o - PARTS; c <= o + PARTS; c++){
            sum += chances[static_cast<size_t>(c)];
        }
        best = std::max(best, sum);
    }
    return best;
}
int EggStepModel::calibration() const{
    int ret = 0;
    double best = -1;
    for (int c = 0; c < m_calibrations; c++){
        double sum = 0;
        for (int o = 0; o < m_offsets; o++){
            sum += m_chances[cell(o, c)];
        }
        if (sum > best){
            best = sum;
            ret = c;
        }
    }
    return ret;
}
double EggStepModel::calibration_confidence() const{
    const int best = calibration();
    double ret = 0;
    for (int o = 0; o < m_offsets; o++){
        ret += m_chances[cell(o, best)];
    }
    return ret;
}


double EggStepModel::egg_chance(double picture) const{
    const std::vector<double> chances = offsets();
    const Rolls rolls(m_settings.compatibility, first_advance(picture, 0), first_advance(picture, m_offsets - 1) + 2 * REACH);
    const std::vector<double> lands[PARTS] = {weights(picture, 0), weights(picture, 1)};
    double ret = 0;
    for (int o = 0; o < m_offsets; o++){
        const int64_t first = first_advance(picture, o);
        for (size_t p = 0; p < lands[o % PARTS].size(); p++){
            if (rolls.egg(first + static_cast<int64_t>(p))){
                ret += chances[static_cast<size_t>(o)] * lands[o % PARTS][p];
            }
        }
    }
    return ret;
}
double EggStepModel::chance(double picture, uint32_t advance) const{
    const std::vector<double> chances = offsets();
    double ret = 0;
    for (int o = 0; o < m_offsets; o++){
        const int64_t place = static_cast<int64_t>(advance) - first_advance(picture, o);
        if (place >= 0 && place <= 2 * REACH && chances[static_cast<size_t>(o)] > 1e-9){
            ret += chances[static_cast<size_t>(o)] * weights(picture, o)[static_cast<size_t>(place)];
        }
    }
    return ret;
}
double EggStepModel::press_for(uint32_t advance) const{
    const double middle = std::floor(static_cast<double>(advance) - offset());
    double ret = middle;
    double best = -1;
    for (int c = -2 * PARTS; c <= 3 * PARTS; c++){
        const double picture = middle + static_cast<double>(c) / PARTS;
        const double now = chance(picture, advance);
        if (now > best + 1e-9){
            best = now;
            ret = picture;
        }
    }
    return ret;
}

double EggStepModel::best_question(double first, double last) const{
    const std::vector<double> chances = offsets();
    //  Once: whether there is an egg at each advance that can come.
    const int64_t from = first_advance(first, 0);
    const int64_t to = first_advance(last, m_offsets - 1) + 2 * REACH;
    const Rolls rolls(m_settings.compatibility, from, to);
    double ret = first;
    double best = -1;
    for (double picture = std::ceil(first * PARTS) / PARTS; picture <= last; picture += 1. / PARTS){
        const std::vector<double> lands[PARTS] = {weights(picture, 0), weights(picture, 1)};
        double mean = 0;
        double left = 0;
        for (int o = 0; o < m_offsets; o++){
            const double weight = chances[static_cast<size_t>(o)];
            if (weight < 1e-5){
                continue;
            }
            const int64_t start = first_advance(picture, o);
            double egg = 0;
            for (size_t p = 0; p < lands[o % PARTS].size(); p++){
                egg += rolls.egg(start + static_cast<int64_t>(p)) ? lands[o % PARTS][p] : 0;
            }
            mean += weight * egg;
            left += weight * doubt(egg);
        }
        const double told = doubt(mean) - left;
        if (told > best){
            best = told;
            ret = picture;
        }
    }
    return ret;
}

double EggStepModel::next_question(double first, double last) const{
    if (offset_confidence() < KNOWN){
        return best_question(first, last);
    }
    double ret = first;
    double best = -1;
    for (double picture = std::ceil(first * PARTS) / PARTS; picture <= last; picture += 1. / PARTS){
        const double egg = egg_chance(picture);
        const double sure = m_tries % 2 == 0 ? egg : 1 - egg;
        if (sure > best + 1e-9){
            best = sure;
            ret = picture;
        }
    }
    return ret;
}
bool EggStepModel::step_known() const{
    return offset_confidence() >= KNOWN && odds_of_no_influence() < 0.05;
}
bool EggStepModel::step_is_wrong() const{
    return m_tries >= 8 && odds_of_no_influence() > 20;
}

double EggStepModel::best_egg(double first, double last) const{
    //  With the offset as it is now.
    const int at = std::clamp(static_cast<int>(std::lround((offset() - m_first_offset) * PARTS)), 0, m_offsets - 1);
    std::vector<double> calibrations(static_cast<size_t>(m_calibrations), 0);
    for (int c = 0; c < m_calibrations; c++){
        for (int o = 0; o < m_offsets; o++){
            calibrations[static_cast<size_t>(c)] += m_chances[cell(o, c)];
        }
    }
    const Rolls rolls(m_settings.compatibility, first_advance(first, at), first_advance(last, at) + 2 * REACH);
    double ret = first;
    double best = -1;
    for (double picture = std::ceil(first * PARTS) / PARTS; picture <= last; picture += 1. / PARTS){
        const std::vector<double> lands = weights(picture, at);
        const int64_t start = first_advance(picture, at);
        std::array<double, 50> all{};
        double left = 0;
        double eggs = 0;
        for (int c = 0; c < m_calibrations; c++){
            const double weight = calibrations[static_cast<size_t>(c)];
            if (weight < 1e-5){
                continue;
            }
            std::array<double, 50> looks{};
            for (size_t p = 0; p < lands.size(); p++){
                const int64_t advance = start + static_cast<int64_t>(p);
                if (lands[p] < 1e-4 || !rolls.egg(advance)){
                    continue;
                }
                const uint32_t pid = rolls.pid(advance, c);
                const bool female = gender_from_gender_value(
                    static_cast<uint8_t>(pid & 0xff), m_settings.gender_threshold
                ) == AdvGender::Female;
                looks[pid % 25 * 2 + (female ? 1 : 0)] += lands[p];
            }
            for (size_t p = 0; p < looks.size(); p++){
                all[p] += weight * looks[p];
                eggs += weight * looks[p];
                left += looks[p] > 0 ? -weight * looks[p] * std::log2(looks[p]) : 0;
            }
        }
        double mixed = 0;
        for (double x : all){
            mixed += x > 0 ? -x * std::log2(x) : 0;
        }
        //  A try without an egg is short, but it teaches nothing here.
        const double told = (mixed - left) * eggs;
        if (told > best){
            best = told;
            ret = picture;
        }
    }
    return ret;
}

double EggStepModel::share(double picture, const EggLook& look, const std::function<bool(uint32_t pid)>& good) const{
    if (!look.egg){
        return 0;
    }
    const Rolls rolls(m_settings.compatibility, first_advance(picture, 0), first_advance(picture, m_offsets - 1) + 2 * REACH);
    double all = 0;
    double sum = 0;
    for (int o = 0; o < m_offsets; o++){
        const std::vector<double> lands = weights(picture, o);
        const int64_t start = first_advance(picture, o);
        for (int c = 0; c < m_calibrations; c++){
            const double weight = m_chances[cell(o, c)];
            if (weight < 1e-7){
                continue;
            }
            for (size_t p = 0; p < lands.size(); p++){
                const int64_t advance = start + static_cast<int64_t>(p);
                if (!fits(rolls, advance, c, look, m_settings.gender_threshold)){
                    continue;
                }
                const double chance = weight * lands[p];
                all += chance;
                if (good(rolls.pid(advance, c))){
                    sum += chance;
                }
            }
        }
    }
    return all > 0 ? sum / all : 0;
}



////////////////////////////////////////////////////////////////////////////////
//  Tests

namespace{

//  A console with numbers that the model does not know.
struct MadeUpConsole{
    double offset;
    int calibration;
    double jitter;
    AdvEggCompatibility compatibility;
    int16_t gender_threshold;
    std::mt19937 random;

    uint32_t advance(double picture){
        std::normal_distribution<double> press(0, jitter);
        const double stray = random() % 20 == 0 ? static_cast<double>(random() % 5) - 2 : 0;
        return static_cast<uint32_t>(std::floor(picture + offset + press(random) + stray));
    }
    std::optional<uint32_t> egg(double picture){
        //  Now and then a person on the map looks around once more.
        const int more = random() % 25 == 0 ? 2 : 0;
        return emerald_egg_pid(advance(picture) + static_cast<uint32_t>(more), calibration + more, compatibility);
    }
    EggLook look(std::optional<uint32_t> pid, bool hatched) const{
        EggLook ret{pid.has_value()};
        if (pid && hatched){
            ret.nature = static_cast<AdvNature>(*pid % 25);
            ret.gender = gender_from_gender_value(static_cast<uint8_t>(*pid & 0xff), gender_threshold);
        }
        return ret;
    }
};

class Test_EggTiming : public UnitTest{
public:
    Test_EggTiming()
        : UnitTest("PokemonRSE::Rng - Egg timing")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const AdvEggCompatibility COMPATIBILITIES[] = {
            AdvEggCompatibility::low, AdvEggCompatibility::medium, AdvEggCompatibility::high
        };
        const int RUNS = 12;
        int right = 0;
        int questions = 0;
        int eggs = 0;
        int hits = 0;
        int presses = 0;
        for (int run = 0; run < RUNS; run++){
            std::mt19937 random(static_cast<uint32_t>(run + 1));
            MadeUpConsole console{
                15 + 0.1 * static_cast<double>(random() % 300), 18 + static_cast<int>(random() % 25), 0.35,
                COMPATIBILITIES[run % 3], 127, random
            };
            EggStepModel::Settings settings;
            settings.compatibility = console.compatibility;
            settings.gender_threshold = console.gender_threshold;
            settings.difference_uncertainty = 15;
            EggStepModel model(settings);
            int tries = 0;
            while (!model.step_known() && !model.step_is_wrong() && tries < 60){
                const double picture = model.next_question(1100, 1400);
                model.add(picture, console.look(console.egg(picture), false));
                tries++;
            }
            questions += tries;
            for (tries = 0; model.calibration_confidence() < 0.9 && tries < 60; tries++){
                const double picture = model.best_egg(1100, 1340);
                const std::optional<uint32_t> pid = console.egg(picture);
                eggs += pid ? 1 : 0;
                model.add(picture, console.look(pid, true));
            }
            const bool good = model.calibration() == console.calibration && std::abs(model.offset() - console.offset) < 1;
            right += good ? 1 : 0;
            if (!good){
                logger.log(
                    "Run " + std::to_string(run) + ": offset " + std::to_string(model.offset()) + " for " + std::to_string(console.offset) +
                    ", calibration " + std::to_string(model.calibration()) + " for " + std::to_string(console.calibration)
                );
                continue;
            }
            for (uint32_t c = 0; c < 20; c++){
                const uint32_t target = 5000 + 37 * c;
                hits += console.advance(model.press_for(target)) == target ? 1 : 0;
                presses++;
            }
        }
        const std::string found = std::to_string(right) + " of " + std::to_string(RUNS) + " right, " +
            std::to_string(questions / RUNS) + " short tries and " + std::to_string(0.1 * (10 * eggs / RUNS)) + " eggs on average, " +
            std::to_string(hits) + " of " + std::to_string(presses) + " presses on the target.";
        logger.log(found);
        if (right < RUNS - 1 || questions > 25 * RUNS || eggs > 5 * RUNS || hits * 2 < presses){
            return "Too bad: " + found;
        }

        //  Half of them with a step that is not the one on which the game rolls: that one is taken at the same moment each time.
        int decisions = 0;
        int tries = 0;
        for (int run = 0; run < 2 * RUNS; run++){
            const bool rolls = run % 2 == 0;
            MadeUpConsole console{
                20.3 + 0.37 * run, 30, 0.35, COMPATIBILITIES[run / 2 % 3], 127, std::mt19937(static_cast<uint32_t>(run + 100))
            };
            EggStepModel::Settings settings;
            settings.compatibility = console.compatibility;
            EggStepModel model(settings);
            for (int c = 0; c < 60 && !model.step_known() && !model.step_is_wrong(); c++){
                const double picture = model.next_question(1100, 1400);
                model.add(picture, console.look(console.egg(rolls ? picture : 900 + 1.3 * run), false));
                tries++;
            }
            const bool good = rolls
                ? model.step_known() && std::abs(model.offset() - console.offset) < 1
                : model.step_is_wrong();
            decisions += good ? 1 : 0;
            if (!good){
                logger.log("Run " + std::to_string(run) + ": wrong about the step, odds " + std::to_string(model.odds_of_no_influence()));
            }
        }
        logger.log(
            "Whether the step matters: right " + std::to_string(decisions) + " of " + std::to_string(2 * RUNS) + " times, in " +
            std::to_string(tries / (2 * RUNS)) + " tries on average."
        );
        if (decisions < 2 * RUNS - 3){
            return "Sees only " + std::to_string(decisions) + " of " + std::to_string(2 * RUNS) + " times whether the step matters.";
        }
        return true;
    }
};

}   //  namespace

void add_tests_EggTiming(UnitTestDatabase& database){
    database.add<Test_EggTiming>();
}



}
}
}
