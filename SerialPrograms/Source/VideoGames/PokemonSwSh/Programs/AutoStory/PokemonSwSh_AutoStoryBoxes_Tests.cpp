/*  PokemonSwSh AutoStory: tests: party and boxes
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <format>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonSwSh_AutoStoryBoxes.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryTests;


namespace{


using Party = std::vector<std::string>;
//  By column and row.
using Box = std::map<std::pair<size_t, size_t>, std::string>;

std::string list_of(const Party& party, const Box& box){
    std::string ret = "party:";
    for (const std::string& pokemon : party){
        ret += " " + pokemon;
    }
    ret += ", box:";
    for (const auto& [slot, pokemon] : box){
        ret += std::format(" {} ({}, {})", pokemon, slot.first, slot.second);
    }
    return ret;
}


//  The party and Box 1 behind the second tile of the X menu.
class MadeUpBoxes : public MadeUpGame{
public:
    using MadeUpGame::MadeUpGame;

    Party party;
    Box box;
    //  The presses while the box shows, without the B that closes it.
    std::string presses;
    //  The first thing that should not have been pressed.
    std::string mistake;

    size_t b_presses = 0;
    //  So many B on the party do nothing.
    size_t lost_b = 0;
    //  B does not close the X menu.
    bool menu_stays = false;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        b_presses += button == BUTTON_B;
        if (too_soon(std::format("button {}", (uint64_t)button))){
            wait(hold + release);
            return;
        }
        switch (m_page){
        case Page::NONE:
            if (menu_stays && showing == Showing::X_MENU && button == BUTTON_B){
                break;
            }
            if (showing == Showing::X_MENU && button == BUTTON_A && tile == 1){
                m_page = Page::PARTY;
                busy_for(1700ms);
            }
            MadeUpGame::press(button, hold, release);
            return;
        case Page::PARTY:
            if (button == BUTTON_R){
                m_page = Page::BOX;
                m_column = 1;
                m_row = 0;
                busy_for(2400ms);
            }else if (button == BUTTON_B){
                if (lost_b > 0){
                    lost_b--;
                    break;
                }
                m_page = Page::NONE;
                MadeUpGame::press(button, hold, release);
                return;
            }else{
                wrong("something else than R or B on the party");
            }
            break;
        case Page::BOX:
            on_box(button);
            break;
        }
        wait(hold + release);
    }
    virtual void dpad(DpadPosition direction, Milliseconds hold, Milliseconds release) override{
        if (too_soon("the D-pad")){
            wait(hold + release);
            return;
        }
        if (m_page == Page::BOX){
            move_cursor(direction);
        }else if (m_page == Page::PARTY){
            wrong("the D-pad on the party");
        }
        MadeUpGame::dpad(direction, hold, release);
    }

    //  Back where the player walks.
    std::string problem() const{
        if (!mistake.empty()){
            return mistake;
        }
        if (showing != Showing::WORLD || m_page != Page::NONE){
            return "the player cannot walk";
        }
        return "";
    }

private:
    enum class Page{ NONE, PARTY, BOX };

    void wrong(std::string what){
        if (mistake.empty()){
            mistake = std::format("{} (after: {})", what, presses);
        }
    }
    void busy_for(Milliseconds duration){
        m_busy_until = time() + duration;
    }
    //  The game does not take it then.
    bool too_soon(const std::string& what){
        if (time() >= m_busy_until){
            return false;
        }
        wrong(what + " came too soon");
        return true;
    }
    void add(const char* name){
        presses += presses.empty() ? "" : " ";
        presses += name;
    }

    void move_cursor(DpadPosition direction){
        busy_for(300ms);
        add(direction == DPAD_LEFT ? "Left" : direction == DPAD_RIGHT ? "Right" : direction == DPAD_UP ? "Up" : "Down");
        if (m_pokemon_menu){
            wrong("the cursor left \"Move\"");
            return;
        }
        const size_t rows = m_column == 0 ? 6 : 5;
        if ((direction == DPAD_LEFT && m_column == 0) || (direction == DPAD_RIGHT && m_column == 6) ||
            (direction == DPAD_UP && m_row == 0) || (direction == DPAD_DOWN && m_row + 1 == rows)
        ){
            wrong("the cursor went over the edge");
            return;
        }
        m_column += direction == DPAD_RIGHT;
        m_column -= direction == DPAD_LEFT;
        m_row += direction == DPAD_DOWN;
        m_row -= direction == DPAD_UP;
        //  The party has a row more than the box.
        if (m_column > 0){
            m_row = std::min<size_t>(m_row, 4);
        }
    }

    void on_box(Button button){
        if (button == BUTTON_B){
            if (m_pokemon_menu || !m_held.empty()){
                wrong("B with a Pokemon in the hand or its menu open");
                return;
            }
            m_page = Page::PARTY;
            busy_for(1900ms);
            return;
        }
        if (button != BUTTON_A){
            wrong("something else than A or B on the box");
            return;
        }
        add("A");
        if (!m_held.empty()){
            drop();
            busy_for(700ms);
        }else if (m_pokemon_menu){
            m_pokemon_menu = false;
            pick_up();
            busy_for(500ms);
        }else if (m_column == 0 ? m_row < party.size() : box.contains({m_column - 1, m_row})){
            m_pokemon_menu = true;
            busy_for(700ms);
        }else{
            wrong("A on nothing");
        }
    }
    void pick_up(){
        if (m_column == 0){
            m_held = party[m_row];
            party.erase(party.begin() + (std::ptrdiff_t)m_row);
        }else{
            const auto found = box.find({m_column - 1, m_row});
            m_held = found->second;
            box.erase(found);
        }
    }
    void drop(){
        if (m_column > 0 && party.empty()){
            wrong("the last one of the party went into the box");
        }else if (m_column > 0 && box.contains({m_column - 1, m_row})){
            wrong("dropped on another one in the box");
        }else if (m_column > 0){
            box[{m_column - 1, m_row}] = m_held;
        }else if (m_row != party.size()){
            wrong("dropped somewhere else than after the party");
        }else{
            party.emplace_back(m_held);
        }
        m_held.clear();
    }

    Page m_page = Page::NONE;
    Milliseconds m_busy_until = 0ms;
    //  Column 0 is the party.
    size_t m_column = 1;
    size_t m_row = 0;
    bool m_pokemon_menu = false;
    std::string m_held;
};

//  Everybody is where they should be.
std::string compare(const MadeUpBoxes& game, const Party& party, const Box& box){
    if (const std::string problem = game.problem(); !problem.empty()){
        return problem;
    }
    if (game.party != party || game.box != box){
        return std::format("got {} instead of {}", list_of(game.party, game.box), list_of(party, box));
    }
    return "";
}


//  03.01, 03.02, 03.04 and 03.08 of the story, one after the other.
UnitTestResult check_story(CancellableScope& scope){
    MadeUpBoxes game(scope);
    game.party = {"Starmie", "Slowpoke", "Magneton", "Sobble", "Combusken"};
    //  Where the options left it.
    game.tile = 9;

    const StoryDeposit team{.party_rows = {0, 2, 4}};
    const std::vector<StoryBoxSlot> team_slots = box_slots_of(team);
    if (team_slots != std::vector<StoryBoxSlot>{{0, 0}, {1, 1}, {2, 2}}){
        return "03.01: box_slots_of() is wrong";
    }
    struct Step{
        const char* name;
        std::function<StoryResult()> play;
        Party party;
        Box box;
    };
    const std::vector<Step> steps{
        {
            "03.01", [&]{ return deposit_story_party(game, team); },
            {"Slowpoke", "Sobble"},
            {{{0, 0}, "Starmie"}, {{1, 1}, "Magneton"}, {{2, 2}, "Combusken"}},
        },
        {
            "03.02", [&]{ return deposit_story_party(game, StoryDeposit{.party_rows = {1}, .first_column = 3}); },
            {"Slowpoke"},
            {{{0, 0}, "Starmie"}, {{1, 1}, "Magneton"}, {{2, 2}, "Combusken"}, {{3, 1}, "Sobble"}},
        },
        {
            "03.04", [&]{ return withdraw_story_party(game, StoryWithdrawal{.slots = team_slots, .party_size = 1}); },
            {"Slowpoke", "Starmie", "Magneton", "Combusken"},
            {{{3, 1}, "Sobble"}},
        },
        {
            "03.08", [&]{ return deposit_story_party(game, StoryDeposit{.party_rows = {0}}); },
            {"Starmie", "Magneton", "Combusken"},
            {{{0, 0}, "Slowpoke"}, {{3, 1}, "Sobble"}},
        },
    };
    for (const Step& step : steps){
        if (const StoryResult result = step.play()){
            return std::format("{}: {}", step.name, *result);
        }
        if (const std::string problem = compare(game, step.party, step.box); !problem.empty()){
            return std::format("{}: {}", step.name, problem);
        }
    }
    return game.lines.size() == steps.size();
}


//  The presses on the box, as they were tried on a Switch.
UnitTestResult check_presses(CancellableScope& scope){
    struct DepositCase{
        StoryDeposit deposit;
        const char* presses;
    };
    for (const DepositCase& test : {
        DepositCase{{.party_rows = {0}}, "Left A A Right A"},
        DepositCase{
            {.party_rows = {0, 2, 4}},
            "Left A A Right A Left Down A A Right Right A Left Left Down A A Right Right Right A"
        },
        //  The next one closed up to the same row.
        DepositCase{{.party_rows = {1, 2}}, "Left Down A A Right A Left A A Right Right A"},
        DepositCase{{.party_rows = {1}, .first_column = 3}, "Left Down A A Right Right Right Right A"},
    }){
        MadeUpBoxes game(scope);
        game.party = {"A", "B", "C", "D", "E"};
        const StoryResult result = deposit_story_party(game, test.deposit);
        if (result || !game.problem().empty() || game.presses != test.presses){
            return std::format("expected \"{}\", got \"{}\" ({}{})", test.presses, game.presses, text_of(result), game.problem());
        }
    }

    struct WithdrawalCase{
        StoryWithdrawal withdrawal;
        const char* presses;
    };
    for (const WithdrawalCase& test : {
        WithdrawalCase{
            {.slots = {{0, 0}, {1, 1}, {2, 2}}, .party_size = 1},
            "A A Left Down A Right Right A A Left Left Down A Right Right Right A A Left Left Left Down A"
        },
        //  The second one is a row above the end of the party.
        WithdrawalCase{
            {.slots = {{0, 1}, {1, 0}}, .party_size = 1},
            "Down A A Left A Right Right Up A A Left Left Down Down A"
        },
    }){
        MadeUpBoxes game(scope);
        game.party = {"A"};
        for (const StoryBoxSlot& slot : test.withdrawal.slots){
            game.box[{slot.column, slot.row}] = std::format("from {} {}", slot.column, slot.row);
        }
        const StoryResult result = withdraw_story_party(game, test.withdrawal);
        if (result || !game.problem().empty() || game.presses != test.presses){
            return std::format("expected \"{}\", got \"{}\" ({}{})", test.presses, game.presses, text_of(result), game.problem());
        }
    }
    return true;
}


//  Each set of rows into each column that it fits in, and out again.
UnitTestResult check_all(CancellableScope& scope){
    const Party everybody{"A", "B", "C", "D", "E", "F"};
    for (size_t set = 1; set < 32; set++){
        StoryDeposit deposit;
        Party boxed;
        Party left;
        for (size_t row = 0; row < everybody.size(); row++){
            if ((set >> row) & 1){
                deposit.party_rows.emplace_back(row);
                boxed.emplace_back(everybody[row]);
            }else{
                left.emplace_back(everybody[row]);
            }
        }
        for (; deposit.first_column + boxed.size() <= 6; deposit.first_column++){
            const std::string name = std::format("set {} from column {}", set, deposit.first_column);
            const std::vector<StoryBoxSlot> slots = box_slots_of(deposit);
            if (slots.size() != boxed.size()){
                return name + ": box_slots_of() is wrong";
            }
            Box box;
            for (size_t c = 0; c < slots.size(); c++){
                box[{slots[c].column, slots[c].row}] = boxed[c];
            }

            MadeUpBoxes game(scope);
            game.party = everybody;
            if (const StoryResult result = deposit_story_party(game, deposit)){
                return std::format("{}, in: {}", name, *result);
            }
            if (const std::string problem = compare(game, left, box); !problem.empty()){
                return std::format("{}, in: {}", name, problem);
            }

            //  The last one comes out first.
            StoryWithdrawal withdrawal{.slots = slots, .party_size = left.size()};
            std::reverse(withdrawal.slots.begin(), withdrawal.slots.end());
            Party again = left;
            again.insert(again.end(), boxed.rbegin(), boxed.rend());
            if (const StoryResult result = withdraw_story_party(game, withdrawal)){
                return std::format("{}, out: {}", name, *result);
            }
            if (const std::string problem = compare(game, again, {}); !problem.empty()){
                return std::format("{}, out: {}", name, problem);
            }
        }
    }
    return true;
}


UnitTestResult check_bad_args(CancellableScope& scope){
    MadeUpBoxes game(scope);
    const WallClock start = game.now();
    auto refused = [&](const StoryResult& result){
        return code_of(result) == "bad_args" && result->repeats && game.now() == start;
    };
    for (const StoryDeposit& deposit : {
        StoryDeposit{},
        StoryDeposit{.party_rows = {5}},
        StoryDeposit{.party_rows = {0, 5}},
        StoryDeposit{.party_rows = {2, 1}},
        StoryDeposit{.party_rows = {1, 1}},
        StoryDeposit{.party_rows = {0, 1, 2}, .first_column = 4},
        StoryDeposit{.party_rows = {0}, .first_column = 6},
    }){
        if (!refused(deposit_story_party(game, deposit)) || !box_slots_of(deposit).empty()){
            return std::format("a deposit of {} from column {} was taken", deposit.party_rows.size(), deposit.first_column);
        }
    }
    for (const StoryWithdrawal& withdrawal : {
        StoryWithdrawal{.slots = {}, .party_size = 1},
        StoryWithdrawal{.slots = {{6, 0}}, .party_size = 1},
        StoryWithdrawal{.slots = {{0, 5}}, .party_size = 1},
        StoryWithdrawal{.slots = {{0, 0}, {1, 0}}, .party_size = 5},
        StoryWithdrawal{.slots = {{0, 0}}, .party_size = 0},
        StoryWithdrawal{.slots = {{0, 0}, {1, 0}, {0, 0}}, .party_size = 1},
    }){
        if (!refused(withdraw_story_party(game, withdrawal))){
            return std::format("a withdrawal of {} for a party of {} was taken", withdrawal.slots.size(), withdrawal.party_size);
        }
    }
    return true;
}


UnitTestResult check_failures(CancellableScope& scope){
    const StoryDeposit first{.party_rows = {0}};
    {
        MadeUpBoxes game(scope);
        game.party = {"A", "B"};
        game.showing = Showing::UNKNOWN;
        const StoryResult result = deposit_story_party(game, first);
        if (code_of(result) != "menu_not_open" || !game.presses.empty() || game.party.size() != 2){
            return "X does not open the menu: " + text_of(result);
        }
    }
    {
        //  The last B still counts.
        MadeUpBoxes game(scope);
        game.party = {"A", "B"};
        game.lost_b = 2;
        const StoryResult result = deposit_story_party(game, first);
        if (result || !game.problem().empty()){
            return std::format("two B get lost: {}, {}", text_of(result), game.problem());
        }
    }
    {
        MadeUpBoxes game(scope);
        game.party = {"A", "B"};
        game.lost_b = 100;
        const StoryResult result = deposit_story_party(game, first);
        if (code_of(result) != "box_not_closed" || game.b_presses != 4 || !game.mistake.empty() || !game.lines.empty()){
            return std::format("B does nothing: {}, {} B, {}", text_of(result), game.b_presses, game.mistake);
        }
    }
    {
        MadeUpBoxes game(scope);
        game.party = {"A"};
        game.box[{2, 3}] = "B";
        game.menu_stays = true;
        const StoryResult result = withdraw_story_party(game, StoryWithdrawal{.slots = {{2, 3}}, .party_size = 1});
        if (code_of(result) != "menu_not_closed" || !game.mistake.empty() || game.party != Party{"A", "B"}){
            return std::format("the menu stays: {}, {}", text_of(result), game.mistake);
        }
    }
    return true;
}

//  A walk after it does not see the menu fade out.
UnitTestResult check_menu_fades_out(CancellableScope& scope){
    class Fading : public MadeUpBoxes{
    public:
        using MadeUpBoxes::MadeUpBoxes;
        Milliseconds closed_at = 0ms;
        Milliseconds since_closed() const{
            return time() - closed_at;
        }
        virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
            const bool in_menu = showing == Showing::X_MENU;
            MadeUpBoxes::press(button, hold, release);
            if (in_menu && showing == Showing::WORLD){
                closed_at = time();
            }
        }
    };
    Fading game(scope);
    game.party = {"A", "B"};
    const StoryResult result = deposit_story_party(game, StoryDeposit{.party_rows = {1}});
    if (result || game.since_closed() < 1500ms){
        return std::format("{}, {} ms after the menu closed", text_of(result), game.since_closed().count());
    }
    return true;
}


}   //  namespace


void add_tests_AutoStoryBoxes(UnitTestDatabase& database){
    database.add<Test>("boxes: the story", check_story);
    database.add<Test>("boxes: presses", check_presses);
    database.add<Test>("boxes: all rows and columns", check_all);
    database.add<Test>("boxes: bad args", check_bad_args);
    database.add<Test>("boxes: failures", check_failures);
    database.add<Test>("boxes: the menu fades out", check_menu_fades_out);
}



}
}
}
