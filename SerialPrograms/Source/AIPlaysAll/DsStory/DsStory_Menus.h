/*  AIPlaysAll Auto Story of the DS games: the menus outside battles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Starts a game, saves, sets the options, uses, gives and buys things, and
 *  reads on through what people say. Every press is decided by what the game's
 *  memory shows (DsStory_Memory.h), is held until the game has seen it, and is
 *  looked at afterwards: a press that got lost is done again, and one that
 *  worked never is.
 *
 *  When something can't be done, each of these throws a MenuError that says
 *  what was tried and what the game showed. What DsConsole::frame() throws (the
 *  player stops the program) goes through. Qt-free.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_Menus_H
#define PokemonAutomation_AIPlaysAll_DsStory_Menus_H

#include <stddef.h>
#include <stdint.h>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>
#include "DsStory_Console.h"
#include "DsStory_Memory.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace DsStory{


struct MenuFacts;


//
//  What the game shows
//

//  All that a decision is made of, read in one go. Only the part that belongs
//  to the scene is there.
struct MenuScreen{
    SceneInfo scene;
    //  Of UiFrame, what matters for the next press.
    bool printing = false;          //  letters appear
    bool waits = false;             //  the arrow: a text waits for A or B
    bool fade = false;

    std::optional<FieldState> field;
    std::optional<ScriptState> script;
    std::optional<StartMenuState> start_menu;
    std::optional<ShopState> shop;
    std::optional<BagMenuState> bag;
    std::optional<PartyMenuState> party;
    std::optional<SummaryState> summary;
    std::optional<OptionsState> options;
    std::optional<NamingState> naming;
    std::optional<StarterState> starter;
    std::optional<MainMenuState> main_menu;
    std::optional<RowanIntroState> rowan;
    std::optional<EvolutionState> evolution;
    std::optional<MoveTutorState> tutor;
    std::optional<TownMapState> town_map;

    bool operator==(const MenuScreen&) const = default;
};
MenuScreen look_at_screen(const GameMemory& memory);
//  In one line, for the log and for a tester's report.
std::string describe(const MenuScreen& screen);


class MenuError : public std::runtime_error{
public:
    //  "state" is what the game showed (describe()); it is part of what().
    MenuError(const std::string& problem, std::string state);
    const std::string& state() const{ return m_state; }

private:
    std::string m_state;
};


//
//  Questions
//

//  What the player answers to a question of a script.
struct ScriptAnswer{
    //  Which question. What isn't given fits all of them, so an answer without
    //  any of these is for the next question that comes.
    std::optional<uint16_t> bank;       //  the file of the text that asks
    std::optional<uint16_t> message;    //  the number of the text in it
    std::optional<uint16_t> script;

    //  What the script finds in its result variable: 0 yes, 1 no, or the value
    //  of the row in a menu (MenuState::CANCEL or 0xFFFE: leave it).
    int32_t value = 0;
    //  "value" is the number of the row instead, the first one is 0.
    bool by_row = false;
    //  Not used up by its first question.
    bool every_time = false;
};
struct ScriptAnswers{
    enum class Menu : uint8_t{
        GIVEN,      //  only a given answer will do: a MenuError
        CANCEL,     //  leaves it; the last row when there is no way out
        FIRST,
        LAST,
    };

    std::vector<ScriptAnswer> answers;
    //  For questions that none of them fits. Nothing: a MenuError.
    std::optional<bool> yes_no;
    Menu menu = Menu::GIVEN;
};
//  Says no to everything and leaves every menu.
ScriptAnswers refuse_everything();

struct AskedQuestion{
    uint16_t script = 0;
    uint32_t position = 0;              //  in the file of the script
    uint16_t bank = 0;
    int message = -1;                   //  -1: not known
    bool yes_no = false;
    int32_t value = 0;                  //  the answer, as in ScriptAnswer
    int row = 0;
    bool by_default = false;            //  no answer was given for it

    bool operator==(const AskedQuestion&) const = default;
};

struct TextEnd{
    enum class Why : uint8_t{
        FREE,       //  the player can walk
        BATTLE,
        SHOP,       //  buy() and sell() go on from here
        SCREEN,     //  another screen, see "scene"
    };
    Why why = Why::FREE;
    Scene scene = Scene::FIELD;
    std::vector<AskedQuestion> questions;
};


//
//  The driver
//

struct NewGame{
    bool girl = false;
    //  Up to 7 letters of the game's keyboard. Empty: the game takes a name.
    std::string name;
    //  Empty: the first one that the game offers.
    std::string rival;
    //  The game refuses to save a new game over another save. So with one in
    //  the cartridge this is an error, unless the caller wants it anyway.
    bool with_another_save = false;
};

//  Nothing: stays as the player had it.
struct StoryOptions{
    std::optional<uint8_t> text_speed = (uint8_t)2;     //  fast
    std::optional<uint8_t> scene_off = (uint8_t)1;      //  no animations of moves
    std::optional<uint8_t> battle_style = (uint8_t)1;   //  set: no "will you switch?"
};

//  Which of its four moves (0 to 3) a Pokemon forgets for a new one. 4: it
//  doesn't learn the new one.
using ForgetChoice = std::function<int(const Pokemon& pokemon, uint16_t new_move)>;
ForgetChoice forget_nothing();
ForgetChoice forget_slot(int slot);
//  Doesn't learn the new one when it knows none of these. The first one that it
//  knows goes.
ForgetChoice forget_moves(std::vector<uint16_t> moves);

enum class TeachResult : uint8_t{
    LEARNED,
    KNEW_IT,
    CANNOT_LEARN,       //  not this kind of Pokemon
    DID_NOT_LEARN,      //  ForgetChoice said so
};


class FieldMenus{
public:
    using Log = std::function<void(const std::string&)>;

    explicit FieldMenus(DsConsole& console, Log log = nullptr);

    const GameMemory& memory() const{ return m_memory; }

    //  How long nothing may happen, in pictures, until it is a MenuError. People
    //  that walk through a long scene count as nothing.
    void set_patience(uint32_t menus, uint32_t texts);

public:
    //  From a DS that was just turned on.

    //  Whether the cartridge holds a save. Waits until the game has looked.
    bool has_save();
    //  Until the player can walk in the bedroom.
    void start_new_game(const NewGame& settings = NewGame());
    //  Until the player can walk where the game was saved. Reads the journal
    //  and other messages away.
    void continue_game();

public:
    //  From walking or any menu that can be closed, and back to walking.

    void open_start_menu();
    //  Back to walking from any menu or text. Says no to what is asked.
    void close_all();

    //  True: something had to be changed.
    bool set_options(const StoryOptions& options = StoryOptions());
    //  Only returns when the save is in the cartridge.
    void save();

    //  Healing, Rare Candy, stones, vitamins. False: it had no effect, and the
    //  item is still there. "forget": for the moves that a new level brings.
    //  "move": which move gets the PP of an Ether.
    bool use_item_on(uint16_t item, int slot, const ForgetChoice& forget = forget_nothing(), int move = 0);
    //  False: an older one still works.
    bool use_repel(uint16_t item);
    //  A TM or HM.
    TeachResult teach(uint16_t item, int slot, const ForgetChoice& forget);

    //  On the button Y. False: it was there already.
    bool register_item(uint16_t item);
    //  Presses Y. False: the game says that it can't be used here. When it opens
    //  a screen, that is still open.
    bool use_registered();

    //  What the Pokemon held goes into the bag. False: it can't hold this.
    bool give_item(uint16_t item, int slot);
    //  False: it held nothing, or the bag is full.
    bool take_item(int slot);

    void swap_party(int first, int second);
    void lead(int slot){ swap_party(0, slot); }

    //  Through the party screen. True: it is at work, or the map to fly with is
    //  open. False: it can't be used here.
    bool field_move(int slot, uint16_t move);

public:
    //  In a shop, from the clerk's Buy / Sell / See ya or the list. Back to
    //  walking.

    //  As much of each as there is money and room for. Returns what was bought,
    //  with the Premier Balls that came with it.
    std::vector<ItemStack> buy(const std::vector<ItemStack>& wanted);
    //  Returns what was sold.
    std::vector<ItemStack> sell(const std::vector<ItemStack>& offered);

public:
    //  Scripts.

    //  Reads on until the player can walk or something else comes up. Answers
    //  that were used are taken out of "answers". Only presses B, except to
    //  choose, so it never talks to somebody again.
    TextEnd advance_text(ScriptAnswers& answers);
    TextEnd advance_text(ScriptAnswers&& answers){ return advance_text(answers); }

    //  Reads on to the next yes/no and answers it. False: none came. After a
    //  "yes" to a nickname comes type_name().
    bool answer_yes_no(bool yes);
    bool answer_nickname(bool yes){ return answer_yes_no(yes); }

    //  The keyboard, until it is closed. Empty: leaves it to the game.
    void type_name(const std::string& name);
    //  The briefcase, until it is closed.
    void choose_starter(uint16_t species);
    //  "Which move should be forgotten?", until it is closed. 0 to 3, 4: none.
    void choose_move_to_forget(int row);
    //  A page of the Pokedex, until it is closed.
    void close_pokedex_page();
    //  An evolution in the field, until it is over.
    void watch_evolution(const ForgetChoice& forget);

private:
    struct Action{
        enum class Kind : uint8_t{
            WAIT,
            PRESS,      //  once; again when nothing has come of it after a while
            HOLD,       //  as long as this is the answer
            READ,       //  a text: holds the button, which makes it faster, and presses again at each arrow
            GO_ON,      //  something that surely waits for a button now
            TAP,
            DONE,
        };
        Kind kind = Kind::WAIT;
        uint16_t buttons = 0;
        Touch touch{};

        bool same_as(const Action& other) const;
    };
    using Decide = std::function<Action(const MenuScreen&)>;

    //  What came of something from the bag.
    struct ItemUse{
        bool tried = false;             //  it was used, with or without an effect
        bool refused = false;           //  the bag said no
        bool asked_about_move = false;
        uint16_t move = 0;              //  that a machine holds
    };

    static Action wait(){ return Action(); }
    static Action done(){ return Action{Action::Kind::DONE, 0, {}}; }
    static Action press(uint16_t buttons){ return Action{Action::Kind::PRESS, buttons, {}}; }
    static Action hold(uint16_t buttons){ return Action{Action::Kind::HOLD, buttons, {}}; }
    static Action tap(Touch where){ return Action{Action::Kind::TAP, 0, where}; }

    //  Looks, decides and acts until "decide" says DONE.
    void drive(const std::string& task, uint32_t patience, const Decide& decide);
    [[noreturn]] void fail(const std::string& problem) const;
    void log(const std::string& text) const;

    void picture(uint16_t buttons, std::optional<Touch> touch = std::nullopt);
    //  Until the game has seen that nothing is held.
    void let_go();
    void do_press(uint16_t buttons, std::optional<Touch> touch);
    void read_text(uint16_t button, bool waits, uint32_t position);

    //  The next step towards something.
    static Action message(const MenuScreen& screen, uint16_t button);
    static Action choose_row(const MenuState& menu, int row);
    static Action choose_yes_no(const std::optional<MenuState>& menu, bool yes);
    static Action choose_in_line(int now, int wanted, int count, bool wraps);
    static Action set_count(int count, int wanted, int max);
    Action close_menus(const MenuScreen& screen);
    Action to_start_menu(const MenuScreen& screen);
    Action to_entry(const MenuScreen& screen, StartMenuEntry entry);
    Action to_bag_item(const BagMenuState& bag, uint16_t item);
    Action to_bag_action(const BagMenuState& bag, BagAction wanted, bool& missing) const;
    Action to_party_slot(const PartyMenuState& party, int slot);
    Action to_party_action(const PartyMenuState& party, PartyAction wanted, bool& missing) const;
    Action type(const NamingState& naming, const std::string& name);
    std::optional<Action> to_party_screen(const MenuScreen& screen);
    Action before_the_field(const MenuScreen& screen, const NewGame* new_game);
    Action introduction(const MenuScreen& screen, const NewGame& settings);
    //  The questions about a new move, wherever they come up. Nothing: this
    //  isn't one of them.
    std::optional<Action> learn_move(const MenuScreen& screen, const ForgetChoice& forget, int slot);
    Action script_step(const MenuScreen& screen, ScriptAnswers& answers);
    Action answer(const ScriptState& script, ScriptAnswers& answers);
    void question_is_over(ScriptAnswers& answers);

    ItemUse use_from_bag(uint16_t item, BagAction what, int slot, const ForgetChoice& forget, int move);

    bool walks(const MenuScreen& screen) const;
    bool rolls(const MenuScreen& screen) const;

    const std::vector<Pokemon>& party_now();
    const Bag& bag_now();
    void check_slot(int slot);
    void need_item(uint16_t item);
    bool is_hidden_move(uint16_t move) const;
    const MenuFacts& facts() const;

private:
    DsConsole& m_console;
    GameMemory m_memory;
    Log m_log;
    uint32_t m_menu_patience;
    uint32_t m_text_patience;

    //  While drive() runs.
    std::string m_task;
    uint64_t m_same_since = 0;          //  the picture since which nothing changed
    std::optional<uint64_t> m_free_since;   //  since which the player can walk
    std::optional<uint64_t> m_quiet_since;  //  since which nothing goes on, though he may move

    //  A text that is read.
    uint64_t m_text_at = 0;             //  the picture after the last one of it
    uint32_t m_text_position = 0;
    uint16_t m_pressing = 0;
    uint32_t m_unseen = 0;              //  pictures that it is down without the game seeing it
    bool m_text_let_go = false;         //  the button must be seen up first

    //  The question that is open, and the text before it.
    std::optional<AskedQuestion> m_question;
    size_t m_answer = 0;                //  which of the answers
    std::vector<AskedQuestion> m_asked;
    uint16_t m_last_bank = 0;
    int m_last_message = -1;

    //  The new move that was decided on.
    std::optional<uint16_t> m_new_move;
    int m_forget = 4;

    //  The keyboard: the pages that don't have the next letter.
    std::string m_typed;
    uint32_t m_pages_without = 0;

    //  The move reminder was asked to close.
    bool m_leaves_tutor = false;

    std::vector<Pokemon> m_party;
    Bag m_bag;
};


void add_tests_DsStoryMenus(UnitTestDatabase& database);


}
}
}
#endif
