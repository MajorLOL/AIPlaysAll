/*  Trainer ID Timing
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  When to press OK on the screen for the player's name, to get a chosen
 *  Trainer ID. Trainer ID Finder starts new games; this learns from the ID
 *  that each of them got.
 *
 *  The game takes the Trainer ID from a timer of 16 bits that runs from the
 *  opening of that screen to its closing, one tick per clock of the processor
 *  (pret/pokefirered, naming_screen.c: StartTimer1(), SeedRngAndSetTrainerId()).
 *  So one frame more on that screen is 280,896 ticks more: the ID plus 18,752,
 *  modulo 65,536. What is added to that is not known beforehand: a part that
 *  depends on the frame on which the screen opens and closes, and a scatter of
 *  a few ticks to a few hundred, since the processor is not at the same point
 *  of its work each time (measured by others on a Switch: dokudenpa's articles
 *  "FRLG ID", https://dokudenpa.hatenablog.jp/entry/FRLGID).
 *
 *  So the program has two waits to choose, both in frames: one before the
 *  screen opens (it moves the unknown part, and costs next to no time) and one
 *  on the screen. For each pair, this estimates the chance that the next try
 *  gives one of the wanted IDs:
 *    - from the IDs that this same pair gave: how many of them were close to a
 *      wanted one, where "close" is what the pairs that were tried more than
 *      once scatter;
 *    - from the IDs of all other pairs, moved by 18,752 for each frame of
 *      difference. A pair counts more when it opened the screen at the same
 *      frame, or closed it a multiple of 8 frames earlier or later (the arrow
 *      of that screen moves every 8 frames).
 *  A pair that should have hit by now but did not loses its chance again. The
 *  pair with the best chance per second is next.
 *
 *  Nothing here needs a console, so all of it is tested off it.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_TrainerIdTiming_H
#define PokemonAutomation_PokemonFRLG_TrainerIdTiming_H

#include <stdint.h>
#include <stddef.h>
#include <memory>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  The IDs a person asks for: five digits each, with commas or spaces between
//  them. A "?" is any digit: "?7777", "123??". False, with the reason in
//  "error", when the text cannot be read like that or no ID fits.
bool parse_trainer_ids(const std::string& text, std::vector<uint16_t>& ids, std::string& error);

//  Five digits, as the Trainer Card shows it.
std::string trainer_id_text(uint16_t tid);

//  How far one ID is from another (the numbers go round: 65,535 is next to 0).
int trainer_id_distance(uint16_t a, uint16_t b);


class TrainerIdTiming{
public:
    //  The waits to choose from: 0 to OPENINGS - 1 frames before the naming
    //  screen opens, 0 to WAITS - 1 on it. 1,024 frames on the screen give
    //  1,024 IDs that are 64 apart.
    static const int OPENINGS = 64;
    static const int WAITS = 1024;

    //  What one frame more on the naming screen adds to the ID.
    static const int TICKS_PER_FRAME = 18752;

    struct Moment{
        int opening = 0;
        int wait = 0;
    };
    struct Try{
        Moment moment;
        uint16_t tid = 0;
    };

    //  "seconds": how long a try takes without the two waits.
    TrainerIdTiming(const std::vector<uint16_t>& targets, double seconds);

    //  What a try gave.
    void add(const Try& result);

    const std::vector<Try>& tries() const{ return m_tries; }

    //  The waits for the next try, and the estimated chance that it hits.
    struct Choice{
        Moment moment;
        double chance = 0;
    };
    Choice next();

    //  The wanted ID that is closest to this one.
    uint16_t closest_target(uint16_t tid) const;
    bool is_target(uint16_t tid) const;

    //  Whether the tries so far explain this one: one pair in ten, moved to
    //  these waits (or to a frame earlier or later), gives an ID near it. False
    //  for most tries when the earlier ones came from another game or console.
    bool explains(const Try& result) const;

private:
    using Table = std::vector<float>;

    //  One pair of waits that was tried.
    struct Arm{
        Moment moment;
        std::vector<uint16_t> tids;
        //  How far each of them is from all the others together.
        std::vector<int64_t> distances;
        //  The one of them that is closest to all the others: a try in which
        //  a press came a frame late is not taken for what the pair gives.
        uint16_t middle = 0;
        //  The hits that were to be expected of its tries.
        double expected = 0;
    };

    void add_to_others(const Arm& arm, double weight);
    size_t pick_width() const;
    void update_width();
    void update_scatter();
    double chance(int opening, int wait) const;

private:
    const double m_seconds;
    std::vector<uint16_t> m_targets;
    double m_anywhere;                  //  The chance of a hit without any timing.

    //  For an ID that a pair gave: the chance per try that the same pair, or
    //  another one, gives a wanted ID, for each width of the scatter.
    std::vector<Table> m_near;
    std::vector<Table> m_far;

    std::vector<Try> m_tries;
    std::vector<Arm> m_arms;
    std::vector<int> m_arm_at;          //  Which arm the pair is, -1: not tried.

    //  How often two IDs of the same pair were 0, 1, 2... apart.
    static const int GAPS = 150;
    std::vector<int64_t> m_gaps;
    double m_scatter;

    //  The sums over all pairs that were tried, for each wait: all of them,
    //  those that close at the same frame modulo 8, and those that open at
    //  the same frame.
    int m_width;                        //  The width they were made for, -1: none.
    std::vector<double> m_sum;
    std::vector<double> m_sum_closing;
    std::vector<double> m_sum_opening;
    double m_weight;
    std::vector<double> m_weight_closing;
    std::vector<double> m_weight_opening;
};


//  A search that starts with the tries of an earlier run. Those can be of
//  another version, console or controller. Then most of the first new tries
//  are not where the old ones say, and it starts over with only the new ones.
class TrainerIdSearch{
public:
    TrainerIdSearch(std::vector<uint16_t> targets, double seconds, const std::vector<TrainerIdTiming::Try>& learned);

    const TrainerIdTiming& timing() const{ return *m_timing; }
    TrainerIdTiming::Choice next(){ return m_timing->next(); }

    //  What a try gave. False: with it, the old tries turned out to be of
    //  another game, and they are gone.
    bool add(const TrainerIdTiming::Try& result);

private:
    void start(const std::vector<TrainerIdTiming::Try>& tries);

private:
    static const size_t CHECKED = 4;

    const std::vector<uint16_t> m_targets;
    const double m_seconds;
    std::unique_ptr<TrainerIdTiming> m_timing;

    //  Only the old tries judge the new ones: together with those they would
    //  explain the rest of any game. Null when there is nothing to judge.
    std::unique_ptr<TrainerIdTiming> m_before;
    std::vector<TrainerIdTiming::Try> m_new;
    size_t m_strange = 0;
};



}
}
}
#endif
