/*  AIPlaysAll AI Plays: the same round again and again
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <utility>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "ClaudePlays_Rounds.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace{

//  The part of the picture that may look different where the player walked:
//  water, flowers, people who walk around. (Half a screen further it is all
//  different.)
const double ALIKE = 0.12;

//  The actions that are named to the AI.
const size_t MAX_NAMED = 8;

bool same_place(const ScreenSight& first, const ScreenSight& second){
    return first.valid() && second.valid() && !thumb_is_black(first.thumb) &&
        thumb_difference(first.thumb, second.thumb) <= ALIKE;
}

std::string times_words(int times){
    return times == 1 ? std::string() : " (" + std::to_string(times) + " times)";
}

//  "A" is in "pressed A, B" and not in "pressed START".
bool holds_words(const std::string& text, const std::string& words){
    const auto is_letter = [&](size_t index){
        return index < text.size() && std::isalnum((unsigned char)text[index]) != 0;
    };
    for (size_t at = text.find(words); at != std::string::npos; at = text.find(words, at + 1)){
        if ((at == 0 || !is_letter(at - 1)) && !is_letter(at + words.size())){
            return true;
        }
    }
    return false;
}

}



Rounds::Rounds(std::vector<Option> options)
    : m_options(std::move(options))
{}

bool Rounds::same_action(const Action& first, const Action& second){
    if (first.words != second.words || first.walked != second.walked){
        return false;
    }
    //  (Without a walk also the screen it was done on: from five different
    //  pages A leads to the same black screen.)
    return first.walked
        ? same_place(first.after, second.after)
        : same_sight(first.before, second.before) && same_sight(first.after, second.after);
}

int Rounds::times_done(size_t length) const{
    const size_t size = m_actions.size() - m_old;
    if (size < length * 2){
        return 0;
    }
    //  How far back each action is the one of a round earlier.
    size_t same = 0;
    while (same + length < size &&
        same_action(m_actions[m_actions.size() - 1 - same], m_actions[m_actions.size() - 1 - same - length])
    ){
        same++;
    }
    //  A round in which nothing changes is for Tries.
    bool changes = false;
    for (size_t back = 0; back < length; back++){
        const Action& action = m_actions[m_actions.size() - 1 - back];
        changes |= action.before.valid() && action.after.valid() && !same_sight(action.before, action.after);
    }
    return changes ? (int)(same / length) + 1 : 0;
}

int Rounds::times_here(size_t& since) const{
    const Action& last = m_actions.back();
    if (!last.walked){
        return 0;
    }
    int times = 0;
    for (size_t index = m_old; index < m_actions.size(); index++){
        const Action& action = m_actions[index];
        if (action.walked && same_place(action.after, last.after)){
            since = times == 0 ? m_actions.size() - index : since;
            times++;
        }
    }
    return times;
}

std::string Rounds::from_here() const{
    const ScreenSight& here = m_actions.back().after;
    if (!here.valid() || thumb_is_black(here.thumb)){
        return "";
    }
    struct Done{
        std::string words;
        int times = 0;
    };
    //  The last one first.
    std::vector<Done> done;
    for (size_t back = 0; back < m_actions.size(); back++){
        const Action& action = m_actions[m_actions.size() - 1 - back];
        if (!same_place(action.before, here)){
            continue;
        }
        const auto known = std::find_if(done.begin(), done.end(), [&](const Done& item){
            return item.words == action.words;
        });
        if (known != done.end()){
            known->times++;
        }else{
            done.push_back(Done{action.words, 1});
        }
    }
    std::string text;
    if (!done.empty()){
        text += " From here you did: ";
        for (size_t index = 0; index < std::min(done.size(), MAX_NAMED); index++){
            text += (index == 0 ? "" : ", ") + one_line(done[index].words, 80) + times_words(done[index].times);
        }
        text += done.size() > MAX_NAMED ? ", and more." : ".";
    }
    std::string left;
    for (const Option& option : m_options){
        const bool was_done = std::any_of(done.begin(), done.end(), [&](const Done& item){
            return std::any_of(option.in_words.begin(), option.in_words.end(), [&](const std::string& words){
                return holds_words(item.words, words);
            });
        });
        if (!was_done){
            left += (left.empty() ? "" : ", ") + option.name;
        }
    }
    if (!left.empty()){
        text += " Not yet from here: " + left + ".";
    }
    return text;
}

std::string Rounds::acted(
    const std::string& words, bool walked,
    const ScreenSight& before, const ScreenSight& after
){
    if (!before.valid() || !after.valid()){
        //  Nobody knows what came of it.
        forget();
        return "";
    }
    m_actions.push_back(Action{words, walked, before, after});
    if (m_actions.size() > REMEMBERED){
        m_actions.pop_front();
        m_old -= m_old == 0 ? 0 : 1;
    }
    m_quiet -= m_quiet == 0 ? 0 : 1;
    if (walked && same_place(before, after)){
        //  The sea, or a cave without a mark: a screen like this one does not
        //  tell where the player is. (The town at its end does.)
        for (Action& action : m_actions){
            if (same_place(action.before, after)){
                action.before = ScreenSight();
            }
            if (same_place(action.after, after)){
                action.after = ScreenSight();
            }
        }
        return "";
    }

    std::string told;
    //  The actions that this is about.
    size_t about = 0;
    for (size_t length = 2; length <= LONGEST_ROUND; length++){
        const int times = times_done(length);
        if (times < TOLD_AT){
            continue;
        }
        about = (size_t)times * length;
        told = "the last " + std::to_string(about) + " actions were the same round " + std::to_string(times) +
            " times: ";
        for (size_t index = m_actions.size() - length; index < m_actions.size(); index++){
            told += (index == m_actions.size() - length ? "" : ", ") + one_line(m_actions[index].words, 80);
        }
        told += ".";
        //  (A round of four of the same is a round of two as well: once.)
        break;
    }
    if (told.empty()){
        const int times = times_here(about);
        if (times < TOLD_AT){
            return "";
        }
        told = "you walked up to this place " + std::to_string(times) + " times, and nothing new came of it in "
            "between.";
    }
    if (m_quiet > 0){
        return "";
    }
    m_quiet = about;
    return "\nThe program: " + told + from_here() + " If you do this on purpose, go on. If not: look at the whole "
        "screen, pick an exit, a person or a thing that you have not been to yet, and go there.";
}

void Rounds::news(){
    m_old = m_actions.size();
    m_quiet = 0;
}
void Rounds::forget(){
    m_actions.clear();
    m_old = 0;
    m_quiet = 0;
}



namespace{

class Test_Rounds : public UnitTest{
public:
    Test_Rounds()
        : UnitTest("ClaudePlays::Rounds - the same actions round and round")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool good, const std::string& what){
            if (!good){
                failures += what + ". ";
            }
        };

        //  A screen of its own per number, with a flower that moves.
        auto draw = [](uint32_t number, uint32_t flower = 0){
            const size_t WIDTH = 640;
            const size_t HEIGHT = 360;
            std::vector<uint32_t> pixels(WIDTH * HEIGHT);
            for (size_t y = 0; y < HEIGHT; y++){
                for (size_t x = 0; x < WIDTH; x++){
                    const uint32_t tile = (uint32_t)(x / 40 * 7 + y / 40 * 13 + number * 5) % 4;
                    pixels[y * WIDTH + x] = 0xff000000 | (40 + tile * 50) * 0x010101;
                }
            }
            const size_t left = 100 + (flower / 2 % 12) * 20;
            for (size_t y = 100; y < 120; y++){
                for (size_t x = left; x < left + 20; x++){
                    pixels[y * WIDTH + x] = 0xff000000 | (flower % 2 == 0 ? 0xff0000 : 0x0000ff);
                }
            }
            return screen_sight(ImageViewRGB32(pixels.data(), WIDTH * sizeof(uint32_t), WIDTH, HEIGHT));
        };
        const ScreenSight street = draw(0);
        const ScreenSight house = draw(1);
        const ScreenSight field = draw(2);
        check(
            !same_place(street, house) && !same_place(street, field) && !same_place(house, field) &&
            same_place(street, draw(0, 1)) && !same_sight(street, draw(0, 1)),
            "the screens of the test"
        );
        const std::vector<Rounds::Option> WAYS{
            {"walk up", {"walk up", "UP"}}, {"walk down", {"walk down", "DOWN"}},
            {"walk left", {"walk left", "LEFT"}}, {"walk right", {"walk right", "RIGHT"}},
        };

        {
            //  In and out of a door, with a flower next to it.
            Rounds rounds(WAYS);
            std::vector<std::string> told;
            for (uint32_t time = 0; time < 6; time++){
                told.push_back(rounds.acted("walk up", true, draw(0, time), house));
                told.push_back(rounds.acted("walk down", true, house, draw(0, time + 1)));
            }
            std::string at;
            for (size_t index = 0; index < told.size(); index++){
                at += told[index].empty() ? "" : std::to_string(index + 1) + " ";
            }
            //  The third time in the house, and after as many actions again.
            check(at == "5 10 ", "a door: told at " + at);
            check(
                told[4].rfind("\nThe program: you walked up to this place 3 times, ", 0) == 0,
                "the place: \"" + told[4] + "\""
            );
            check(
                told[4].find(" From here you did: walk down (2 times). Not yet from here: walk up, walk left, walk right.") !=
                    std::string::npos,
                "what is left to do: \"" + told[4] + "\""
            );
        }
        {
            //  The open sea: it looks the same everywhere.
            Rounds rounds(WAYS);
            for (uint32_t time = 0; time < 20; time++){
                check(rounds.acted("walk left", true, draw(0, time), draw(0, time + 1)).empty(), "told on the sea");
            }
        }
        {
            //  A town at the end of the sea: the third time there.
            Rounds rounds(WAYS);
            std::string told;
            for (int time = 0; time < 3; time++){
                check(told.empty(), "a town: told too early");
                told = rounds.acted("walk left", true, field, street);
                told += rounds.acted("walk left", true, street, street);
                told += rounds.acted("walk right", true, street, street);
                told += rounds.acted("walk right", true, street, field);
            }
            check(told.find("you walked up to this place 3 times") != std::string::npos, "a town: \"" + told + "\"");
            check(told.find("From here you did: walk left (3 times).") != std::string::npos, "from the town: \"" + told + "\"");
        }
        {
            //  Up and down in the grass, with a battle now and then.
            Rounds rounds(WAYS);
            for (int time = 0; time < 20; time++){
                check(rounds.acted("walk left", true, street, field).empty(), "told in the grass");
                if (time % 2 == 1){
                    rounds.news();
                }
                check(rounds.acted("walk right", true, field, street).empty(), "told in the grass, on the way back");
            }
        }
        {
            //  Three ways to the same crossing.
            Rounds rounds(WAYS);
            rounds.acted("walk up", true, street, field);
            rounds.acted("walk left", true, field, house);
            check(rounds.acted("walk right", true, house, field).empty(), "the second time at the crossing");
            rounds.acted("walk down", true, field, street);
            const std::string told = rounds.acted("walk up", true, street, field);
            check(
                told.find("From here you did: walk down, walk left. Not yet from here: walk up, walk right.") !=
                    std::string::npos,
                "the crossing: \"" + told + "\""
            );
        }
        {
            //  A menu opened and closed, without a walk: the screens have to be
            //  the same ones.
            const std::vector<Rounds::Option> BUTTONS{{"A", {"A"}}, {"B", {"B"}}, {"UP", {"UP"}}, {"TART", {"TART"}}};
            Rounds rounds(BUTTONS);
            std::string told;
            for (int time = 0; time < 3; time++){
                check(told.empty(), "a menu: told too early");
                rounds.acted("pressed START, A", false, street, house);
                told = rounds.acted("pressed B", false, house, street);
            }
            check(told.find("Not yet from here: B, UP, TART.") != std::string::npos, "a menu: \"" + told + "\"");
            Rounds others(BUTTONS);
            for (uint32_t time = 0; time < 12; time++){
                check(
                    others.acted("pressed A", false, draw(0, time / 2), draw(0, time / 2 + 1)).empty(),
                    "a menu with something else on it each time"
                );
            }
            //  Page after page, with a fade between them.
            std::vector<uint32_t> nothing(640 * 360, 0xff000000);
            const ScreenSight black = screen_sight(ImageViewRGB32(nothing.data(), 640 * sizeof(uint32_t), 640, 360));
            Rounds pages(BUTTONS);
            for (uint32_t time = 0; time < 12; time++){
                check(pages.acted("pressed A", false, draw(0, time), black).empty(), "a fade after each page");
            }
        }
        {
            //  Nothing changes: that is for Tries. And a round of three.
            Rounds rounds(WAYS);
            for (int time = 0; time < 20; time++){
                check(rounds.acted("press A", false, street, street).empty(), "nothing changes");
            }
            rounds.forget();
            std::string told;
            for (int time = 0; time < 3; time++){
                rounds.acted("press A", false, street, house);
                rounds.acted("press B", false, house, field);
                told = rounds.acted("press B", false, field, street);
            }
            check(told.find("the last 9 actions were the same round 3 times: press A, press B, press B.") != std::string::npos,
                "a round of three: \"" + told + "\"");
            //  No picture in between: nobody knows.
            rounds.acted("press A", false, street, ScreenSight());
            for (int time = 0; time < 2; time++){
                rounds.acted("press A", false, street, house);
                rounds.acted("press B", false, house, field);
                check(rounds.acted("press B", false, field, street).empty(), "without a picture it starts anew");
            }
        }
        {
            //  A long session: told now and then to its end, however long the
            //  round is.
            const std::vector<ScreenSight> screens{street, house, field};
            for (size_t length = 2; length <= Rounds::LONGEST_ROUND; length++){
                for (const bool walked : {false, true}){
                    Rounds rounds(WAYS);
                    int told = 0;
                    int last = 0;
                    int longest = 0;
                    for (int action = 1; action <= 1000; action++){
                        const size_t index = (size_t)action % length;
                        const size_t next = (index + 1) % length;
                        const bool says = !rounds.acted(
                            "walk " + std::to_string(index), walked,
                            screens[index == length - 1 && index % 3 == 0 ? 1 : index % 3],
                            screens[next == length - 1 && next % 3 == 0 ? 1 : next % 3]
                        ).empty();
                        if (says){
                            told++;
                            longest = std::max(longest, action - last);
                            last = action;
                        }
                    }
                    longest = std::max(longest, 1000 - last);
                    check(
                        told >= 12 && told <= 24 && longest <= 80,
                        "a long session with a round of " + std::to_string(length) + ": told " + std::to_string(told) +
                            " times, " + std::to_string(longest) + " actions apart"
                    );
                }
            }
        }
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

}

void add_tests_Rounds(UnitTestDatabase& database){
    database.add<Test_Rounds>();
}


}
}
}
