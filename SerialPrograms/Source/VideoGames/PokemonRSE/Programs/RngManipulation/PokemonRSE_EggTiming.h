/*  RSE Egg Timing
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Learns when to take the step that makes an egg in Emerald. Two things are
 *  not known beforehand:
 *   -  the offset: the advance minus the picture in which the step was pressed;
 *   -  the calibration: the random numbers on top of one per picture. It
 *      decides the high half of the PID (PokemonRSE_EggCore.h).
 *
 *  Whether there is an egg depends on the advance alone, and the Day-Care Man
 *  tells that within a minute after a reset. So a dozen short tries give the
 *  offset. What hatches from one or two eggs gives the calibration.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_EggTiming_H
#define PokemonAutomation_PokemonRSE_EggTiming_H

#include <stddef.h>
#include <stdint.h>
#include <functional>
#include <vector>
#include "Pokemon/Pokemon_AdvRng.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonRSE{


//  What came of a step.
struct EggLook{
    bool egg = false;
    //  Any: it was not hatched, so nothing more is known.
    Pokemon::AdvNature nature = Pokemon::AdvNature::Any;
    Pokemon::AdvGender gender = Pokemon::AdvGender::Any;
};


class EggStepModel{
public:
    struct Settings{
        Pokemon::AdvEggCompatibility compatibility = Pokemon::AdvEggCompatibility::medium;
        int16_t gender_threshold = 0;
        //  Where to start, and how sure that is (standard deviation).
        double offset = 30;
        double offset_uncertainty = 20;
        double calibration = 30;
        double calibration_uncertainty = 15;
        //  The offset minus the calibration depends on the time alone.
        double difference_uncertainty = 8;
        //  How well a press lands (standard deviation), in pictures.
        double jitter = 0.45;
    };
    explicit EggStepModel(const Settings& settings);

    //  A step pressed at "picture" (pictures since the reset, with a fraction) gave this.
    void add(double picture, const EggLook& look);

    double offset() const;
    //  The chance that it is right to a picture.
    double offset_confidence() const;
    int calibration() const;
    double calibration_confidence() const;

    //  The chance of an egg.
    double egg_chance(double picture) const;
    //  The chance that a step at "picture" gives this advance.
    double chance(double picture, uint32_t advance) const;
    //  The best picture for this advance.
    double press_for(uint32_t advance) const;

    //  The picture from "first" to "last" at which "an egg or not" tells most about the offset.
    double best_question(double first, double last) const;
    //  The next one for the short tries: that, and once the offset seems known, moments that should surely give an egg and
    //  moments that surely should not, by turns.
    double next_question(double first, double last) const;
    //  Whether the short tries are over: the offset is known, or the step that was pressed is not the one on which the game
    //  rolls for an egg (what came does not depend on the moment).
    bool step_known() const;
    bool step_is_wrong() const;
    //  The one at which an egg comes that tells most about the calibration.
    double best_egg(double first, double last) const;

    //  Knowing what was seen, the chance that the egg has a PID that "good" likes.
    double share(double picture, const EggLook& look, const std::function<bool(uint32_t pid)>& good) const;

    //  How much better "the moment does not matter" explains what was seen: above 1 it does.
    double odds_of_no_influence() const;

private:
    //  Offsets in halves of a picture.
    static constexpr int PARTS = 2;

    size_t cell(int offset, int calibration) const{
        return static_cast<size_t>(offset) * static_cast<size_t>(m_calibrations) + static_cast<size_t>(calibration);
    }
    //  The chances of the offsets alone.
    std::vector<double> offsets() const;
    //  The chances of the advances from first_advance() on. They are the same for every second offset.
    std::vector<double> weights(double picture, int offset_index) const;
    int64_t first_advance(double picture, int offset_index) const;
    void blur(double pictures);

private:
    const Settings m_settings;
    int m_first_offset;
    int m_offsets;          //  In halves.
    int m_calibrations;
    std::vector<double> m_chances;
    double m_last_picture = -1;
    double m_log_influence = 0;
    int m_tries = 0;
    int m_eggs = 0;
};


void add_tests_EggTiming(UnitTestDatabase& database);


}
}
}
#endif
