/*  Menu Option Path
 *
 *  AIPlaysAll's own.
 *
 */

#include <stdlib.h>
#include <algorithm>
#include <string>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonSV_MenuOptionPath.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


namespace{

const size_t STEPS_TO_BE_CERTAIN = 2;

bool is_camera_setting(MenuOptionItemEnum item){
    switch (item){
    case MenuOptionItemEnum::CAMERA_SUPPORT:
    case MenuOptionItemEnum::CAMERA_INTERPOLATION:
    case MenuOptionItemEnum::CAMERA_DISTANCE:
        return true;
    default:
        return false;
    }
}

//  How many items further down "to" is than "from".
int distance(MenuOptionItemEnum from, MenuOptionItemEnum to, bool has_camera_settings){
    const int first = menu_option_item_lookup_by_enum(from).index;
    const int last = menu_option_item_lookup_by_enum(to).index;
    if (has_camera_settings){
        return last - first;
    }
    const int above_camera = menu_option_item_lookup_by_enum(MenuOptionItemEnum::HORIZONTAL_CAMERA_CONTROLS).index;
    const int below_camera = menu_option_item_lookup_by_enum(MenuOptionItemEnum::AUTOSAVE).index;
    const int missing = below_camera - above_camera - 1;
    if (first <= above_camera && last >= below_camera){
        return last - first - missing;
    }
    if (first >= below_camera && last <= above_camera){
        return last - first + missing;
    }
    return last - first;
}

}


bool MenuOptionPath::has_item(MenuOptionItemEnum item) const{
    return m_steps_over_camera < STEPS_TO_BE_CERTAIN || !is_camera_setting(item);
}

int MenuOptionPath::next_presses(MenuOptionItemEnum current, MenuOptionItemEnum target){
    if (m_last_presses != 0 &&
        m_last_presses != distance(m_last_item, current, true) &&
        m_last_presses == distance(m_last_item, current, false)
    ){
        m_steps_over_camera++;
    }
    m_last_item = current;
    m_last_presses = has_item(target)
        ? distance(current, target, has_item(MenuOptionItemEnum::CAMERA_SUPPORT))
        : 0;
    return m_last_presses;
}



//
//  Tests: the way through a menu that is made up.
//

namespace{

using Items = std::vector<MenuOptionItemEnum>;

const Items& menu_of_2_0_1(){
    static const Items items{
        MenuOptionItemEnum::TEXT_SPEED,
        MenuOptionItemEnum::SKIP_MOVE_LEARNING,
        MenuOptionItemEnum::SEND_TO_BOXES,
        MenuOptionItemEnum::GIVE_NICKNAMES,
        MenuOptionItemEnum::VERTICAL_CAMERA_CONTROLS,
        MenuOptionItemEnum::HORIZONTAL_CAMERA_CONTROLS,
        MenuOptionItemEnum::CAMERA_SUPPORT,
        MenuOptionItemEnum::CAMERA_INTERPOLATION,
        MenuOptionItemEnum::CAMERA_DISTANCE,
        MenuOptionItemEnum::AUTOSAVE,
        MenuOptionItemEnum::SHOW_NICKNAMES,
        MenuOptionItemEnum::SKIP_CUTSCENES,
        MenuOptionItemEnum::BACKGROUN_MUSIC,
        MenuOptionItemEnum::SOUND_EFFECTS,
        MenuOptionItemEnum::POKEMON_CRIES,
        MenuOptionItemEnum::CONTROLLER_RUMBLE,
        MenuOptionItemEnum::HELPING_FUNCTIONS,
        MenuOptionItemEnum::CONTROLS_WHILE_FLYING,
    };
    return items;
}
Items menu_before_2_0_1(){
    Items items = menu_of_2_0_1();
    std::erase_if(items, is_camera_setting);
    items.pop_back();   //  Controls While Flying came later still.
    return items;
}

//  What change_settings() of the Auto Story sets, and what the egg program sets.
const Items AUTO_STORY_ITEMS{
    MenuOptionItemEnum::TEXT_SPEED,
    MenuOptionItemEnum::SKIP_MOVE_LEARNING,
    MenuOptionItemEnum::SEND_TO_BOXES,
    MenuOptionItemEnum::GIVE_NICKNAMES,
    MenuOptionItemEnum::VERTICAL_CAMERA_CONTROLS,
    MenuOptionItemEnum::HORIZONTAL_CAMERA_CONTROLS,
    MenuOptionItemEnum::CAMERA_SUPPORT,
    MenuOptionItemEnum::CAMERA_INTERPOLATION,
    MenuOptionItemEnum::CAMERA_DISTANCE,
    MenuOptionItemEnum::AUTOSAVE,
    MenuOptionItemEnum::SHOW_NICKNAMES,
    MenuOptionItemEnum::SKIP_CUTSCENES,
    MenuOptionItemEnum::CONTROLLER_RUMBLE,
    MenuOptionItemEnum::HELPING_FUNCTIONS,
};
const Items EGG_ITEMS{
    MenuOptionItemEnum::TEXT_SPEED,
    MenuOptionItemEnum::SKIP_MOVE_LEARNING,
    MenuOptionItemEnum::GIVE_NICKNAMES,
    MenuOptionItemEnum::CAMERA_SUPPORT,
    MenuOptionItemEnum::AUTOSAVE,
};


//  A menu with a cursor. Like MenuOption::set_options() it goes to one item
//  after the other, and it writes down each time it presses.
struct MenuWalk{
    const Items& menu;
    int cursor = 0;
    std::vector<int> presses = {};
    Items reached = {};
    size_t most_reads = 0;      //  For one item.
    size_t bad_move = 0;        //  This move (1 = the first) goes "bad_steps" too far.
    int bad_steps = 0;

    bool run(const Items& wanted){
        MenuOptionPath path;
        for (MenuOptionItemEnum target : wanted){
            size_t reads = 0;
            while (path.has_item(target)){
                if (++reads > 10){
                    return false;
                }
                const MenuOptionItemEnum current = menu[(size_t)cursor];
                const int next = path.next_presses(current, target);
                if (current == target){
                    reached.emplace_back(target);
                    break;
                }
                if (next == 0){
                    continue;
                }
                presses.emplace_back(next);
                const int extra = presses.size() == bad_move ? bad_steps : 0;
                cursor = std::clamp(cursor + next + extra, 0, (int)menu.size() - 1);
            }
            most_reads = std::max(most_reads, reads);
        }
        return true;
    }
};

}


class Test_MenuOptionPath : public UnitTest{
public:
    Test_MenuOptionPath()
        : UnitTest("PokemonSV::MenuOptionPath")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const Items& new_game = menu_of_2_0_1();
        const Items old_game = menu_before_2_0_1();
        for (size_t c = 0; c < new_game.size(); c++){
            if (menu_option_item_lookup_by_enum(new_game[c]).index != (int)c){
                return "the menu of the test is not the one of the database";
            }
        }

        //  A game with everything: straight from item to item, as before.
        {
            MenuWalk walk{new_game};
            if (!walk.run(AUTO_STORY_ITEMS) || walk.reached != AUTO_STORY_ITEMS){
                return "Auto Story, 2.0.1: not every item reached";
            }
            if (walk.presses != std::vector<int>{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 4, 1}){
                return "Auto Story, 2.0.1: other presses than needed";
            }
        }
        {
            MenuWalk walk{new_game};
            if (!walk.run(EGG_ITEMS) || walk.reached != EGG_ITEMS || walk.presses != std::vector<int>{1, 2, 3, 3}){
                return "eggs, 2.0.1: other presses than needed";
            }
        }

        //  A game without the settings of the camera: the log of 27 December
        //  2026 starts like this (1 down to Autosave, 3 up to Give Nicknames),
        //  and then went up and down for 18 minutes.
        {
            MenuWalk walk{old_game};
            Items expected = AUTO_STORY_ITEMS;
            std::erase_if(expected, is_camera_setting);
            if (!walk.run(AUTO_STORY_ITEMS) || walk.reached != expected){
                return "Auto Story, 1.3.2: not every item that it has";
            }
            if (walk.presses != std::vector<int>{1, 1, 1, 1, 1, 1, -3, 3, 1, 1, 4, 1}){
                return "Auto Story, 1.3.2: other presses than needed";
            }
        }
        {
            MenuWalk walk{old_game};
            Items expected = EGG_ITEMS;
            std::erase_if(expected, is_camera_setting);
            if (!walk.run(EGG_ITEMS) || walk.reached != expected || walk.presses != std::vector<int>{1, 2, 3, -3, 3}){
                return "eggs, 1.3.2: other presses than needed";
            }
        }

        //  From everywhere to everywhere, also when a move goes wrong: presses
        //  that get lost, or that the game takes for more. A game that has the
        //  item always gets there; a game that does not, says so.
        for (const Items* menu : {&new_game, &old_game}){
            for (MenuOptionItemEnum target : new_game){
                const bool in_menu = std::find(menu->begin(), menu->end(), target) != menu->end();
                if (!in_menu && !is_camera_setting(target)){
                    continue;
                }
                for (int start = 0; start < (int)menu->size(); start++){
                    for (size_t bad_move = 0; bad_move <= 3; bad_move++){
                        for (int bad_steps = -3; bad_steps <= 3; bad_steps++){
                            MenuWalk walk{*menu, start};
                            walk.bad_move = bad_move;
                            walk.bad_steps = bad_steps;
                            const std::string name =
                                std::string(menu == &new_game ? "2.0.1" : "1.3.2") +
                                ", from " + std::to_string(start) +
                                " to " + menu_option_item_lookup_by_enum(target).slug +
                                ", move " + std::to_string(bad_move) +
                                " wrong by " + std::to_string(bad_steps);
                            if (!walk.run({target})){
                                return name + ": more than 10 reads";
                            }
                            if (walk.reached.empty() == in_menu){
                                return name + (in_menu ? ": taken for missing" : ": not missing");
                            }
                            if (walk.most_reads > 6){
                                return name + ": " + std::to_string(walk.most_reads) + " reads";
                            }
                        }
                    }
                }
            }
        }

        //  An item that is missing and is no setting of the camera is not
        //  skipped: the limit of MenuOption::move_to_option() ends it.
        {
            Items menu = new_game;
            std::erase(menu, MenuOptionItemEnum::AUTOSAVE);
            MenuWalk walk{menu};
            if (walk.run({MenuOptionItemEnum::AUTOSAVE})){
                return "a menu without Autosave: neither found nor skipped";
            }
        }
        return true;
    }
};


void add_tests_MenuOptionPath(UnitTestDatabase& database){
    database.add<Test_MenuOptionPath>();
}


}
}
}
