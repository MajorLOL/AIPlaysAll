/*  Lottery
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonRSE_Lottery.h"
#include "PokemonRSE_LotteryCore.h"
#include "PokemonRSE_RngCore.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


Lottery_Descriptor::Lottery_Descriptor()
    : ComputerProgramDescriptor(
        "PokemonRSE:Lottery",
        Pokemon::STRING_POKEMON + " RSE", "Lottery",
        "",
        "Calculate what the lottery in Lilycove gives for your Trainer IDs, and in Emerald when to load your save for a Master Ball. No game needed. (experimental)",
        PanelQualityStanding::EXPERIMENTAL
    )
{}

Lottery::~Lottery(){
    GAME.remove_listener(*this);
}
Lottery::Lottery()
    : HOW_TO(
        "This only calculates: no console, no capture card. The lottery is on the ground floor of Lilycove's Department "
        "Store, once a day. The game compares the number of the day with the Trainer IDs of all your Pokémon, in the party "
        "and in the boxes, but not of eggs. The last two digits the same: a PP Up. Three: an Exp. Share. Four: a Max "
        "Revive. All five: a Master Ball. So keep Pokémon from as many different trainers as you can."
        "<br><b>There is no list of days.</b> The game draws a new number at the moment it sees that a day has passed. "
        "Nothing in your save says what it will be, so nobody can tell you which day to come."
        "<br><b>What does work:</b> save near the lottery, and load that save on a later day of the game's clock. The number "
        "is drawn while it loads. No prize? Reset without saving and load again: you get another number, as often as you "
        "like. Once you save, the number of that day stays."
        "<br><b>Emerald</b> begins in the same place after every reset, so there this program can say how long after the "
        "reset to press A on CONTINUE. Ruby and Sapphire begin where their clock says: there you can only try."
        "<br>Experimental: checked against the code of the game, not tried on a console yet."
    )
    , GAME(
        "<b>Game:</b>",
        {
            {Game::EMERALD,         "emerald",          "Emerald"},
            {Game::RUBY_SAPPHIRE,   "ruby-sapphire",    "Ruby or Sapphire"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Game::EMERALD
    )
    , TRAINER_IDS(
        false,
        "<b>Trainer IDs:</b><br>Of your own Pokémon and of those you got in trades, with commas between them. The number is "
        "on the first page of a Pokémon's summary.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "12345, 00042"
    )
    , NUMBER(
        false,
        "<b>Number of today:</b><br>What the lottery clerk told you. Empty: you do not have one yet.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "12345"
    )
    , SECRET_ID(
        false,
        "<b>Secret ID:</b><br>Only to calculate the first number of a save, with the first Trainer ID above as your own. That "
        "number stays until the first new day, and for ever when the clock never ran. Empty: not known.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "54321"
    )
    , PRIZE(
        "<b>Prize:</b><br>This one or a better one.",
        {
            {5, "master-ball",  "Master Ball"},
            {4, "max-revive",   "Max Revive"},
            {3, "exp-share",    "Exp. Share"},
            {2, "pp-up",        "PP Up"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        5
    )
    , DAYS(
        "<b>Days since you saved:</b><br>How often it was midnight on the game's clock between your save and now. Another "
        "number of days gives other numbers.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 10000
    )
    , FIRST_SECONDS(
        "<b>Earliest moment (seconds):</b><br>What you need from the reset until you can press A on CONTINUE.",
        LockMode::LOCK_WHILE_RUNNING,
        20, 5, 3600
    )
    , LAST_MINUTES(
        "<b>Longest wait (minutes):</b><br>How far to look.",
        LockMode::LOCK_WHILE_RUNNING,
        20, 1, 600
    )
    , PRESSED_AT(
        "<b>When you pressed A (seconds):</b><br>For the number of today: how long after the reset you pressed A on CONTINUE. "
        "With this the program learns the correction below. 0: you did not measure it.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 36000
    )
    , CORRECTION(
        "<b>Correction (pictures):</b><br>The difference between your stopwatch and the game, in 1/60 of a second. The "
        "program fills it in.",
        LockMode::LOCK_WHILE_RUNNING,
        0, -600, 600
    )
    , RESULT(
        "<b>The result:</b>",
        LockMode::READ_ONLY,
        "", "", true
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(GAME);
    PA_ADD_OPTION(TRAINER_IDS);
    PA_ADD_OPTION(NUMBER);
    PA_ADD_OPTION(SECRET_ID);
    PA_ADD_OPTION(PRIZE);
    PA_ADD_OPTION(DAYS);
    PA_ADD_OPTION(FIRST_SECONDS);
    PA_ADD_OPTION(LAST_MINUTES);
    PA_ADD_OPTION(PRESSED_AT);
    PA_ADD_OPTION(CORRECTION);
    PA_ADD_OPTION(RESULT);

    Lottery::on_config_value_changed(this);
    GAME.add_listener(*this);
}
void Lottery::on_config_value_changed(void*){
    const ConfigOptionState state = GAME == Game::EMERALD ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN;
    PRIZE.set_visibility(state);
    DAYS.set_visibility(state);
    FIRST_SECONDS.set_visibility(state);
    LAST_MINUTES.set_visibility(state);
    PRESSED_AT.set_visibility(state);
    CORRECTION.set_visibility(state);
}


namespace{

//  "3:24.55"
std::string time_text(double pictures){
    const long long hundredths = std::llround(std::max(pictures, 0.) * 100 / PICTURES_PER_SECOND);
    char text[64];
    snprintf(
        text, sizeof(text), "%lld:%02lld.%02lld",
        hundredths / 6000, hundredths / 100 % 60, hundredths % 100
    );
    return text;
}
std::string ticket_text(const LotteryTicket& ticket){
    return ticket.digits < 2
        ? std::string("no prize")
        : lottery_prize(ticket.digits) + " with Trainer ID " + lottery_text(ticket.trainer_id)
            + " (" + std::to_string(ticket.digits) + " digits the same)";
}
uint16_t read_number(Logger& logger, const std::string& name, const std::string& text){
    std::vector<uint16_t> numbers;
    std::string error;
    if (!parse_lottery_ids(text, numbers, error) || numbers.size() != 1){
        throw UserSetupError(logger, name + ": write one number from 00000 to 65535, or nothing.");
    }
    return numbers[0];
}
bool is_empty(const std::string& text){
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

}   //  namespace


void Lottery::program(ProgramEnvironment& env, CancellableScope&){
    RESULT.set("");
    std::vector<uint16_t> ids;
    std::string error;
    if (!parse_lottery_ids(TRAINER_IDS, ids, error)){
        throw UserSetupError(env.logger(), "Trainer IDs: " + error);
    }
    const bool emerald = GAME == Game::EMERALD;
    const std::string number_text = NUMBER;
    const std::string sid_text = SECRET_ID;

    std::string result;
    const auto line = [&](const std::string& text, Color color = COLOR_BLACK){
        env.log(text, color);
        result += text + "\n";
        RESULT.set(result);
    };

    //  Today.
    if (!is_empty(number_text)){
        const uint16_t number = read_number(env.logger(), "Number of today", number_text);
        const LotteryTicket ticket = best_ticket(number, ids);
        line("Today, number " + lottery_text(number) + ": " + ticket_text(ticket) + ".", ticket.digits >= 2 ? COLOR_BLUE : COLOR_BLACK);

        if (emerald && PRESSED_AT > 0){
            //  Five seconds to both sides.
            const int32_t REACH = 300;
            const int32_t pressed = static_cast<int32_t>(std::lround(PRESSED_AT * PICTURES_PER_SECOND));
            std::vector<int32_t> fits;
            for (const uint32_t advance : lottery_advances(
                number, DAYS, static_cast<uint32_t>(std::max(pressed - REACH, 0)), static_cast<uint32_t>(pressed + REACH)
            )){
                fits.emplace_back(static_cast<int32_t>(advance) - pressed);
            }
            //  What an earlier number said too, give or take a quarter of a second.
            if (m_corrections.size() > 1 && fits.size() > 1){
                std::vector<int32_t> both;
                for (const int32_t fit : fits){
                    if (std::any_of(m_corrections.begin(), m_corrections.end(), [&](int32_t x){ return std::abs(x - fit) <= 15; })){
                        both.emplace_back(fit);
                    }
                }
                if (!both.empty()){
                    fits = std::move(both);
                }
            }
            if (fits.empty()){
                line(
                    "That number does not fit the moment you pressed A, not within five seconds. Is it Emerald, are the days "
                    "since you saved right, and was the day new when you loaded?", COLOR_RED
                );
            }else if (fits.size() > 1){
                m_corrections = fits;
                line(
                    "That number fits " + std::to_string(fits.size()) + " moments near the one you pressed A at. Reset, load "
                    "again, and fill in the next number and its moment too.", COLOR_ORANGE
                );
            }else{
                line(
                    "That number was drawn " + time_text(pressed + fits[0]) + " after the reset. You pressed A at "
                    + time_text(pressed) + ", so the correction is " + std::to_string(fits[0]) + " pictures.", COLOR_BLUE
                );
                CORRECTION.set(std::clamp(fits[0], -600, 600));
                m_corrections.clear();
            }
        }
    }

    //  The first number of a save.
    if (!is_empty(sid_text)){
        const uint16_t sid = read_number(env.logger(), "Secret ID", sid_text);
        const std::vector<FirstLotteryNumbers> all = first_lottery_numbers(emerald, ids[0], sid);
        std::set<uint16_t> different;
        for (const FirstLotteryNumbers& numbers : all){
            different.insert(numbers.begin(), numbers.end());
        }
        if (different.empty()){
            line(
                "No save of this game gets Trainer ID " + lottery_text(ids[0]) + " together with Secret ID " + lottery_text(sid) + ".",
                COLOR_RED
            );
        }else{
            line("The first number of this save, before its first new day, is one of these:");
        }
        for (const uint16_t number : different){
            line("- " + lottery_text(number) + ": " + ticket_text(best_ticket(number, ids)));
        }
    }

    //  Any day.
    line("Any other number, with your Trainer IDs:");
    for (int digits = 5; digits >= 2; digits--){
        const size_t chance = lottery_chance(ids, digits);
        line(
            "- " + lottery_prize(digits) + (digits < 5 ? " or better" : "") + ": 1 in "
            + std::to_string(std::llround(65536. / static_cast<double>(std::max<size_t>(chance, 1))))
        );
    }
    if (!emerald){
        line("Ruby and Sapphire: load your save on a new day until it is a good number.");
        return;
    }

    //  When to load.
    const double first = FIRST_SECONDS * PICTURES_PER_SECOND + CORRECTION;
    const double last = LAST_MINUTES * 60 * PICTURES_PER_SECOND + CORRECTION;
    if (last <= first){
        throw UserSetupError(env.logger(), "Longest wait (minutes) has to be longer than Earliest moment (seconds).");
    }
    const std::vector<LotteryMoment> moments = find_lottery_moments(
        ids, DAYS, PRIZE.get(),
        static_cast<uint32_t>(std::max(first, 0.)), static_cast<uint32_t>(std::max(last, 0.)), 12
    );
    if (moments.empty()){
        line(
            "There is no moment for this prize within the longest wait. Allow a longer wait, wait another day, or trade for "
            "Pokémon with other Trainer IDs.", COLOR_RED
        );
        return;
    }
    line(
        "Emerald, " + std::to_string(DAYS) + (DAYS == 1 ? " day" : " days") + " after you saved: press A on CONTINUE this long "
        "after the reset (minutes:seconds)", COLOR_BLUE
    );
    for (const LotteryMoment& moment : moments){
        line(
            "- " + time_text(moment.advance - static_cast<double>(CORRECTION)) + " (advance " + std::to_string(moment.advance) + "): number "
            + lottery_text(moment.number) + ", " + ticket_text(moment.ticket)
        );
    }
    line(
        "Each of these moments is 1/60 of a second long, so by hand it takes some tries. Another number? Fill it in with the "
        "moment you pressed A, and start this again: then you see how far off it was."
    );
}



}
}
}
