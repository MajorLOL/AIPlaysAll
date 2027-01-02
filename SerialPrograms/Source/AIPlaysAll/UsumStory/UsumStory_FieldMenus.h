/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: questions and menus while the player is in the world
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Questions with answers, the first Pokemon, the options and saving.
 *
 *  What kind of window a question is, is known (the names of the classes: Solstice). Where
 *  it keeps the number of the chosen answer is not. The program finds that out by itself:
 *  it presses down a few times, and up, and looks which number in the window goes along.
 *  That is done once for each kind of window, and the log says what it found.
 *
 *  Experimental: not tried on a 3DS yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UsumStory_FieldMenus_H
#define PokemonAutomation_AIPlaysAll_UsumStory_FieldMenus_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <compare>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "UsumStory_World.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


//  As the game keeps them.
struct GameOptions{
    int text_speed = 2;         //  0 slow, 1 normal, 2 fast
    bool battle_effects = false;
    bool battle_style_set = false;
    bool l_is_a = false;
};

class FieldMenus{
public:
    FieldMenus(UsumRng::Console& console, World& world);

    //  A question with answers that is up now.
    struct Question{
        //  0: it cannot be seen.
        int answers = 0;
        //  The answer that the cursor is on. -1: not known.
        int cursor = -1;
    };
    //  During an event. std::nullopt: none is up, or it cannot be seen. To see how many
    //  answers there are it goes down and up the first times, which chooses nothing.
    std::optional<Question> question();
    //  True: the answer (from 0) was chosen, and the question is gone.
    bool answer(int which);

    //  The choice between the three first Pokemon: 0 Rowlet, 1 Litten, 2 Popplio.
    //  (While the player has no Pokemon and a question is up whose number of answers is not
    //  known, it presses down and up, which chooses nothing.)
    bool starter_choice_is_up();
    //  True: this one was chosen, and the question about it was answered with Yes. False
    //  when it does not see which one it is: it never says Yes to another one.
    bool choose_starter(int which);
    //  As the memory says: the Pokemon that the player has, or the counter of the story.
    //  (That counter is 0 for Rowlet, and also before the choice: then std::nullopt.)
    std::optional<int> starter_chosen();

    //  The options as they are in the memory of the game. std::nullopt: cannot be read.
    std::optional<GameOptions> options();
    //  Both begin and end with the player walking. True: it was done, and the memory says so.
    bool set_options(const GameOptions& options);
    bool save();

private:
    //  Something that waits for an answer.
    struct Window{
        uint32_t address = 0;
        uint32_t vtable = 0;
        //  From going up and down in it. 0: not counted.
        int answers = 0;
    };
    //  A byte of a window, or of something that the window points to.
    struct Spot{
        //  Where in the window the pointer is. -1: the window itself.
        int pointer = -1;
        int offset = 0;
        auto operator<=>(const Spot&) const = default;
    };
    //  What was learned of a kind of window.
    struct Layout{
        std::vector<Spot> cursor;
        std::vector<Spot> answers;
        //  How many different numbers of answers that was seen with.
        std::set<int> seen;
        bool sideways = false;
        //  Going up and down showed nothing.
        int failed = 0;
    };
    struct Part{
        int pointer = -1;
        std::vector<uint8_t> bytes;
    };
    using Snapshot = std::vector<Part>;
    //  The question whether to save.
    struct Report{
        int answer = 0;
        int state = 0;
    };
    //  A way to look for a window that takes long.
    struct LongWay{
        double ms = -1e9;
        double took_ms = 0;
        bool said = false;
    };

    void say(const std::string& text, UsumRng::Console::Say how = UsumRng::Console::Say::PLAIN);
    void say_once(const std::string& text);
    void press(const char* button, double wait_ms, int hold_ms = 0);
    void touch(int x, int y, double wait_ms);
    bool wait_until(double ms, const std::function<bool()>& done, double pause_ms = 60);

    std::optional<std::vector<uint8_t>> read_all(uint32_t address, size_t size);
    uint32_t word(uint32_t address);
    //  A part of the data that is saved. 0: it is not where it should be.
    uint32_t saved_part(uint32_t offset, uint32_t vtable);
    std::vector<uint32_t> stack();
    std::string class_text(uint32_t vtable);
    std::string stack_text();
    std::string window_text(const Window& window);

    //  ---- Windows with answers
    bool is_up(const Window& window);
    bool take(uint32_t address, const char* how);
    //  (Without the last two: in the whole memory.)
    std::vector<uint32_t> search_all(uint32_t vtable, size_t most, uint32_t start = 0, uint32_t end = 0);
    //  Runs one of the ways, and says once how long it takes.
    void timed(LongWay& way, const char* what, const std::function<void()>& run);
    //  The one that is up now, in m_window. How much time that may take: on a real 2DS the
    //  whole memory takes 15 seconds. NOW_AND_THEN: most of the time it does not look that far.
    //  OFTEN: a third of the time. ALWAYS: it does not miss one.
    enum class Effort{ NOW_AND_THEN, OFTEN, ALWAYS };
    bool find_window(Effort effort = Effort::NOW_AND_THEN);
    //  The same as find_window(), for when the 3DS searches its memory itself.
    bool search_window(Effort effort);
    bool find_unknown_window();
    void remember_usual();
    Snapshot look_at(const Window& window, bool deep);
    //  -1: it cannot be read, or they do not agree.
    int value_at(const Window& window, const Spot& spot);
    int value_at(const Window& window, const std::vector<Spot>& spots);
    int cursor_of(const Window& window);
    int answers_of(const Window& window);
    //  It goes down and up when the number is not known yet.
    int count_answers(Window& window);
    //  Goes down and up to see what changes. True: the cursor can be seen from now on.
    bool learn(Window& window, bool sideways, bool deep, double settle_ms);
    bool learn(Window& window, bool also_sideways = true);
    bool move_to(const Window& window, int which);
    //  Without seeing the cursor: from the first one.
    bool count_to(const Window& window, int which);
    bool choose(Window window, int which);

    //  ---- The first Pokemon
    //  The names in the texts that an object uses, in the order of the object: 0, 1, 2.
    std::vector<int> starters_named(uint32_t address, int steps, int& texts);
    int starter_in_the_text();
    bool has_a_pokemon();
    int starter_counter();
    int answers_of_choice();

    //  ---- Menus
    bool start_from_the_field();
    bool leave_menus();
    bool open_menu();
    bool open_entry(int entry, const char* scene);
    std::optional<uint32_t> options_word();
    void change_options(uint32_t now, uint32_t wanted, int pad_ms);
    bool find_report();
    std::optional<Report> report();

private:
    UsumRng::Console& m_console;
    World& m_world;

    std::optional<Window> m_window;
    std::map<uint32_t, Layout> m_layouts;
    std::set<std::string> m_said;
    //  Where windows were before: often they come back at the same place.
    std::vector<uint32_t> m_places;
    //  Which way found one: the stack of the scenes, or what the scenes point to. (That one only
    //  when the 3DS cannot search its memory.)
    bool m_stack_works = false;
    bool m_walk_works = false;
    int m_calls = 0;
    LongWay m_walk_way;
    LongWay m_search_way;
    //  The part of the memory where the last one was: a search of only that is fast.
    LongWay m_near_way;
    uint32_t m_near_by = 0;
    //  What is on the stack of the scenes while the player walks.
    std::set<uint32_t> m_usual;
    std::set<uint32_t> m_not_a_question;
    //  Questions on Route 1 that could be the one about the first Pokemon.
    int m_unclear = 0;
    uint32_t m_report = 0;
};


void add_tests_FieldMenus(UnitTestDatabase& database);


}
}
}
#endif
