/*  AIPlaysAll AI Plays: Trials
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Several AIs play the same short task, each from the same beginning, and
 *  what came of it is put side by side: which one plays best, and which one
 *  does it for the least money. This file has the results, the ranking and the
 *  report; the program of a game has the tasks, plays them and says how each
 *  try ended (PokemonFRLG_AiComparison.h).
 *
 *  No Qt in this header: programs of the games include it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Trials_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Trials_H

#include <stdint.h>
#include <optional>
#include <string>
#include <vector>
#include "AIPlaysAll/Assistant/Assistant_Play.h"

namespace PokemonAutomation{
class UnitTestDatabase;
namespace AIPlaysAll{
namespace ClaudePlays{


//  How one try of one AI ended.
enum class TryEnd{
    SOLVED,
    LOST,           //  It cannot be solved any more (a battle was lost).
    WRONG_DONE,     //  The AI said that it was done, and it was not.
    GAVE_UP,        //  The AI said that it cannot be done, or stopped playing.
    ACTIONS,        //  The most actions were used up.
    COST,           //  The most that a try may cost.
    TIME,           //  The most minutes.
    NOT_PLAYED,     //  The AI could not be reached, or refused: that says
                    //  nothing about how it plays, so it does not count.
};
const char* try_end_slug(TryEnd end);
//  A few words for the user, in their language.
std::string try_end_words(TryEnd end);

//  How far a try may go. 0: no limit.
struct TrialLimits{
    uint64_t actions = 0;
    double cost_usd = 0;
    double minutes = 0;
};

struct TrialTry{
    Assistant::PlayAi ai;
    //  For the user: "Claude Haiku 5.5".
    std::string ai_name;

    //  The task: an id that stays the same, and what it is called.
    std::string trial;
    std::string trial_name;
    //  Of the beginning: only tries from the same one can be compared.
    std::string beginning;

    TryEnd end = TryEnd::NOT_PLAYED;
    //  The program saw how it ended (in the game's memory). Otherwise it is
    //  what the AI says.
    bool checked = true;

    uint64_t actions = 0;
    uint64_t requests = 0;
    uint64_t tokens = 0;
    double cost_usd = 0;
    Assistant::PlayAiFacts::Price price = Assistant::PlayAiFacts::Price::UNKNOWN;
    //  Real time, all together; and of that, waiting for the AI.
    double seconds = 0;
    double thinking_seconds = 0;
    uint64_t turns = 0;
    //  What the AI said at the end, or what went wrong.
    std::string note;
    //  "2026-12-26 15:04"
    std::string when;
    //  What it was allowed, and the build of the program that it was played
    //  with ("" in a file that does not say it).
    TrialLimits limits;
    std::string build;

    bool solved() const{ return end == TryEnd::SOLVED; }
    bool counts() const{ return end != TryEnd::NOT_PLAYED; }
};


//  Whether a try of an earlier comparison would have ended the same way with
//  these limits: only then does it count along.
bool fits_limits(const TrialTry& earlier, const TrialLimits& now);

//  What an AI turned out to cost in a try, whatever was known before it.
Assistant::PlayAiFacts::Price settle_price(const Assistant::PlayAiFacts& facts, const Assistant::PlayUsage& usage);


//  All the tries of one AI together.
struct AiStanding{
    Assistant::PlayAi ai;
    std::string name;
    Assistant::PlayAiFacts::Price price = Assistant::PlayAiFacts::Price::UNKNOWN;

    size_t tried = 0;
    size_t solved = 0;
    //  Tries that do not count (TryEnd::NOT_PLAYED).
    size_t not_played = 0;
    //  The last one was like that: it was not reached any more.
    bool dropped_out = false;
    uint64_t actions = 0;
    uint64_t tokens = 0;
    double cost_usd = 0;
    double seconds = 0;
    double thinking_seconds = 0;
    uint64_t turns = 0;

    //  What a solved task cost, with the tries that failed. Only when a price
    //  is known (free: 0) and something was solved.
    std::optional<double> usd_per_solved() const;

    //  It is compared with the others: it played, and did not drop out on the
    //  way. That goes by the tasks that all of those played
    //  (TrialTable::common): the hard one that it missed is no merit.
    bool compared = false;
    size_t common_tried = 0;
    size_t common_solved = 0;
    double common_usd = 0;
    //  The part that it solved, on average over those tasks.
    double common_rate = 0;
    std::optional<double> common_usd_per_solved() const;

    //  For each task (in the order of TrialTable::trials): how many tries
    //  counted, how many were solved, and the actions of those together.
    struct Cell{
        size_t tried = 0;
        size_t solved = 0;
        size_t not_played = 0;
        uint64_t actions_solved = 0;
        double cost_usd = 0;

        double mean_actions() const{ return solved == 0 ? 0 : (double)actions_solved / (double)solved; }
    };
    std::vector<Cell> cells;
};

struct TrialTable{
    struct Trial{
        std::string id;
        std::string name;
    };
    //  In the order in which they were first played.
    std::vector<Trial> trials;
    //  The best first: the one that solved the largest part of its tries, and
    //  of those that solved as large a part, the one that took the fewest
    //  actions for the tasks that all of them solved, and then the cheapest.
    //  The ones that are not compared come last.
    std::vector<AiStanding> standings;
    //  How many of them are compared.
    size_t compared = 0;
    //  The tasks that all of those played, as indices of "trials".
    std::vector<size_t> common;

    //  Whether the first one is ahead of the second by what it did, not only
    //  by its price.
    bool clear_winner = false;
    //  The AI with the lowest price for a solved task: an index of
    //  "standings". None: nothing was solved, or no price is known.
    std::optional<size_t> cheapest;
    //  Every AI that is compared had those tasks as many times each.
    bool even = true;
    //  The fewest tries that one of them had of one of those tasks.
    size_t least_tries = 0;
    //  One ran out of money in a task with less than another one was allowed,
    //  and used, for it.
    bool uneven_money = false;
};
TrialTable make_trial_table(const std::vector<TrialTry>& tries);


//  "Best: Claude Sonnet 5.6, 4 of 4 solved ...", "Cheapest: ...", and what to
//  keep in mind (one try each says little). For the user, in their language,
//  one line each.
std::vector<std::string> trial_verdict(const TrialTable& table);
//  The table as HTML, simple enough for a label of the program.
std::string trial_table_html(const TrialTable& table);

//  Why a comparison ended before every try was played.
struct TrialStop{
    enum class Kind{
        NOT,            //  It did not.
        NO_BEGINNING,   //  No AI solved a task ("task"), so the next one
                        //  ("next_task") has no beginning.
        TOTAL_COST,     //  The most that everything together may cost.
        NOBODY,         //  None of the AIs can be reached.
    };
    Kind kind = Kind::NOT;
    std::string task;
    std::string next_task;
    //  TOTAL_COST: the limit, what was spent, and what is set aside for AIs
    //  whose price is not known.
    double total_usd = 0;
    double spent_usd = 0;
    double reserved_usd = 0;
    //  NOBODY: what went wrong the last time.
    std::string note;

    explicit operator bool() const{ return kind != Kind::NOT; }
};
//  For the user, in their language. Empty: it did not stop.
std::string trial_stop_words(const TrialStop& stop);


//  Shares the most that everything together may cost over the tries. A round
//  is one try of every AI that still plays: it only begins when there is money
//  for all of them, and where an AI stands in the table makes no difference.
class TrialBudget{
public:
    struct Payer{
        Assistant::PlayAiFacts facts;
        //  Its dearest try so far, and the most that one went over what it was
        //  allowed (the last request of a try can do that).
        double dearest_usd = 0;
        double over_usd = 0;

        //  It can cost money.
        bool pays() const;
        //  What it uses is counted, if only roughly.
        bool counted() const;
    };

    //  In US dollars, 0: no limit. "tries": how many tries of AIs that can
    //  cost money are planned.
    TrialBudget(double total_usd, double try_usd, size_t tries);

    //  For the AIs that still play. False: the round could go over the total.
    bool begin_round(const std::vector<Payer>& payers);
    //  What a try of this AI may cost (0: no limit). "after": the AIs that play
    //  after it in this round. Nothing: no money is left for it.
    std::optional<double> allow(const Payer& payer, const std::vector<Payer>& after) const;
    //  After a try that was allowed so much. Settles the price of the AI.
    void count(Payer& payer, const Assistant::PlayUsage& usage, TryEnd end, double allowed_usd);

    double spent_usd() const{ return m_spent; }
    //  Set aside for tries of which nobody can say what they cost.
    double reserved_usd() const{ return m_reserved; }
    TrialStop stop() const;

private:
    double left() const{ return m_total - m_spent - m_reserved; }
    //  What an AI may use for a try of this round, when each of them may use
    //  "scale" times its dearest try so far (one that has not played yet: times
    //  the limit of a try).
    double most_for(const Payer& payer, double scale) const;
    //  What is kept for it: that, and what it can go over it.
    double kept_for(const Payer& payer, double scale) const;

    double m_total;
    double m_try;
    //  What a try of an AI without a known price counts for.
    double m_share;
    //  The least that a try is worth beginning for.
    double m_least;
    //  Of this round: as much as there is money for.
    double m_scale = 0;
    double m_spent = 0;
    double m_reserved = 0;
};

//  The verdict, the table and a link to the page below ("report_path"), for the
//  label of the program.
std::string trial_results_html(
    const std::vector<TrialTry>& tries, const std::string& report_path, const TrialStop& stop = TrialStop()
);

//  "$0.0123", "free", "on your plan", "not known".
std::string trial_cost_words(double usd, Assistant::PlayAiFacts::Price price);

//  A page of its own, with every try: "earlier" are the ones of the runs
//  before, from the same beginnings.
std::string trial_report_html(
    const std::string& game, const std::vector<TrialTry>& tries, const std::vector<TrialTry>& earlier
);


//  The tries that are kept across runs, in a JSON file ("path", UTF-8). A
//  file that is not there: none. One that is damaged is renamed, so that
//  nothing writes over it, and "damaged" gets its new name. Throws a
//  FileException if that cannot be done. A try in it that cannot be read is
//  skipped.
std::vector<TrialTry> load_tries(const std::string& path, std::string* damaged = nullptr);
//  The old file stays whole until the new one is there. Throws a FileException.
void save_tries(const std::string& path, const std::vector<TrialTry>& tries);


void add_tests_ClaudePlaysTrials(UnitTestDatabase& database);


}
}
}
#endif
