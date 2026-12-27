/*  AIPlaysAll Fate/Grand Order: where everything is on the screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The places of the game's buttons and marks, as Fate/Grand Automata has them
 *  (FGA, MIT, see CREDITS.md; scripts/.../locations), in its units: see Layout.
 *  When an update of the game moves something, look there first. What says
 *  "FGA-Modified" is from another version of FGA (MIT, see CREDITS.md too), and
 *  what says "measured" was measured on example pictures of the two.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_FateGrandOrder_Places_H
#define PokemonAutomation_AIPlaysAll_FateGrandOrder_Places_H

#include <cmath>
#include "FateGrandOrder_Command.h"
#include "FateGrandOrder_Vision.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace FateGrandOrder{


//  The fruits that restore AP (with their names in the English game). Saint Quartz does it too: it
//  is at the top of that window, and has no place here, so that no program ever takes it.
enum class Fruit{
    BRONZE,
    COBALT,
    SILVER,
    GOLDEN,
};

//  The filters of the list of supports, from left to right.
enum class SupportClass{
    AS_IT_IS,
    ALL,
    SABER,
    ARCHER,
    LANCER,
    RIDER,
    CASTER,
    ASSASSIN,
    BERSERKER,
    EXTRA,
    MIX,
};


class Places{
public:
    Places() = default;
    Places(const Layout& layout, Server server)
        : m_layout(layout)
        , m_server(server)
    {}

    //  ---- A battle

    Area battle_mark() const{       //  the button Attack
        return m_layout.bottom(m_layout.right(wide() ? Area{-660, -210, 400, 175} : Area{-455, -181, 336, 116}));
    }
    Place attack() const{ return m_layout.bottom(m_layout.right(wide() ? Place{-460, -230} : Place{-260, -240})); }
    Place skill(int which) const{   //  0 to 8
        static const int X[9] = {148, 324, 500, 784, 960, 1136, 1418, 1594, 1770};
        return Place{X[which] + (wide() ? 108 : 0), wide() ? 1117 : 1158};
    }
    //  A corner of the icon of a skill: it goes dark while the skill cannot be used.
    Area skill_icon(int which) const{
        const Place at = skill(which);
        return Area{at.x + 22, at.y + 28, 30, 30};
    }
    //  The whole icon: its edge is white, also while the skill cannot be used.
    Area skill_frame(int which) const{
        const Place at = skill(which);
        return Area{at.x - 70, at.y - 70, 140, 140};
    }
    Area servant_mark(int slot) const{      //  0 to 2
        const Place at = skill(slot * 3 + 2);
        return Area{at.x + 35, at.y + 67, 120, 120};
    }
    //  The mark of a Servant is the right end of the bar with its HP: this is the bar beside it, below its digits
    //  (measured, on 16:9 as well as on wide phones).
    Area health_bar(const Area& servant) const{ return Area{servant.x - 270, servant.y + 16, 264, 8}; }
    //  A part of the Servant that is another one with another Servant.
    Area servant_look(int slot) const{ return Area{skill(slot * 3 + 1).x + 20, 865, 40, 80}; }
    Area target_mark(int enemy) const{      //  0 to 2
        static const int X[3] = {0, 485, 967};
        static const int WIDTH[3] = {485, 482, 476};
        return Area{X[enemy] + (wide() ? 150 : 0), 0, WIDTH[enemy], 220};
    }
    Place enemy(int which) const{
        static const int X[3] = {90, 570, 1050};
        return Place{X[which] + (wide() ? 183 : 0), 80};
    }
    Place skill_ok() const{ return m_layout.middle(Place{400, 850}); }
    Area skill_question() const{ return m_layout.middle(Area{-210, 320, 420, 85}); }
    //  Beside every window of a battle: closes the one that says a skill is not ready, and is safe otherwise.
    Place beside() const{ return m_layout.right(Place{-300, 940}); }
    Place target(Target target) const{
        int x = 0;
        switch (target){
        case Target::FIRST:     x = -580; break;
        case Target::SECOND:    x = 0; break;
        case Target::THIRD:     x = 660; break;
        case Target::LEFT:      x = -290; break;
        case Target::RIGHT:     x = 330; break;
        case Target::OPTION_1:
        case Target::TWO_A:     x = 0; break;
        case Target::OPTION_2:
        case Target::TWO_B:     x = 470; break;
        case Target::THREE_A:   x = -200; break;
        case Target::THREE_B:   x = 300; break;
        case Target::THREE_C:   x = 670; break;
        case Target::TRANSFORM: break;
        }
        return m_layout.middle(Place{x, 880});
    }
    //  The window that asks for a target: two parts of it where nothing is but its dark ground, and its cross.
    Area target_window_left() const{ return m_layout.middle(Area{-880, 330, 320, 130}); }
    Area target_window_right() const{ return m_layout.middle(Area{300, 450, 500, 60}); }
    Area target_window_cross() const{ return m_layout.middle(Area{876, 264, 80, 80}); }

    //  The Master's skills, the wave and the button of the skills stand under each other with the
    //  button MENU of the battle: "master" is the middle of that one.
    Area battle_menu() const{ return m_layout.right(Area{-400, 360, 400, 80}); }
    int master_usual() const{ return m_layout.right(Place{-298, 0}).x; }
    Place master_skill(int which, int master) const{
        static const int X[3] = {-562, -382, -222};
        return Place{X[which] + master, 620};
    }
    Place master_skills(int master) const{ return Place{master, 640}; }
    Area wave(int master) const{ return Area{(wide() ? -571 : -638) + master, 23, 33, 53}; }
    Area command_spell() const{ return m_layout.right(wide() ? Area{-590, 180, 190, 120} : Area{-520, 210, 190, 120}); }
    Area command_spell_cancel() const{ return m_layout.middle(Area{-202, 764, 95, 174}); }
    Place command_spell_np() const{ return m_layout.middle(Place{0, 700}); }
    //  The window with what a Command Spell can do, and the question after it, above its buttons. Large enough for
    //  wherever the words are: no example picture has them.
    Area command_spell_text() const{ return m_layout.middle(Area{-1000, 250, 2000, 930}); }
    Area command_spell_question() const{ return m_layout.middle(Area{-700, 300, 1400, 450}); }
    Place order_change_field(int which) const{ return m_layout.middle(Place{-1000 + 400 * which, 700}); }
    Place order_change_bench(int which) const{ return m_layout.middle(Place{200 + 400 * which, 700}); }
    Place order_change_ok() const{ return m_layout.middle(Place{0, 1260}); }
    Place battle_ground() const{ return m_layout.middle(Place{0, 550}); }
    Area battle_middle() const{ return m_layout.middle(Area{-400, 500, 800, 400}); }

    //  ---- The cards

    Place card(int which) const{            //  0 to 4
        static const int X[5] = {-980, -530, 20, 520, 1070};
        return m_layout.middle(Place{X[which], 1000});
    }
    Place phantasm(int which) const{        //  0 to 2
        static const Place AT[3] = {{-280, 220}, {20, 400}, {460, 400}};
        return m_layout.middle(AT[which]);
    }
    Area card_type(int which) const{ return m_layout.middle(Area{-1280 + 512 * which, 1060 + lower(), 512, 200}); }
    Area card_affinity(int which) const{
        static const int X[5] = {-985, -470, 41, 554, 1068};
        return m_layout.middle(Area{X[which], 590 + lower(), 250, 260});
    }
    Area card_stun(int which) const{ return m_layout.middle(Area{-1280 + 512 * which, 930, 248, 188}); }
    Place cards_back() const{ return m_layout.right(wide() ? Place{-325, 1310} : Place{-160, 1370}); }
    //  Closes the message that a Noble Phantasm is not ready.
    Place beside_cards() const{ return m_layout.right(Place{-300, 540}); }

    //  ---- The list of supports

    Area support_mark() const{ return Area{header(), 0, 200, 400}; }
    //  Not to be seen while a window is over the list.
    Area support_extra() const{ return Area{1200 + header(), 200, 130, 130}; }
    //  "eleven": the game can have one more at the left, with the supports that it recommends. They are smaller and
    //  closer together then (measured on a picture of FGA-Modified).
    Place support_class(SupportClass which, bool eleven = false) const{
        static const int X[] = {0, 184, 320, 454, 568, 724, 858, 994, 1130, 1264, 1402};
        static const int CLOSER[] = {0, 300, 421, 543, 664, 786, 907, 1029, 1150, 1272, 1394};
        return Place{(eleven ? CLOSER : X)[(size_t)which] + header(), 256};
    }
    Area support_refresh_mark() const{ return Area{1770 + header(), 195, 175, 165}; }
    Place support_refresh() const{ return Place{1865 + header(), 260}; }
    Place support_refresh_yes() const{ return m_layout.middle(Place{200, 1110}); }
    Place support_top() const{ return m_layout.right(Place{wide() ? -218 : -80, 360}); }
    Place support_first() const{ return m_layout.middle(Place{0, 500}); }
    Area support_none() const{ return m_layout.middle(Area{-180, 810, 360, 166}); }
    Area support_setup() const{ return Area{2006 + list(), 0, 370, 1440}; }     //  the button Confirm Support Setup
    //  One support, by the top of its button Confirm Support Setup.
    Area support(int setup_y) const{ return Area{-18 + list(), setup_y - 70, 2356, 428}; }
    Area support_pictures() const{ return Area{-24 + list(), 332, 378, 1091}; }
    Area support_friend() const{ return Area{2140 + list(), 332, 120, 1091}; }
    Area support_limit_break(int essence_y) const{ return Area{270 + list(), essence_y, 40, 90}; }
    //  The skills of a support, at the right of its name: the list shows the three skills, or the five append skills
    //  after a tap on the button Skill Display. The levels stand below them, and the icon at the left has a yellow edge
    //  for the one and a light blue edge for the other (FGA-Modified).
    Place support_skill_display() const{ return Place{1695 + header(), 260}; }
    Area support_skill_label(int setup_y) const{
        const Area one = support(setup_y);
        return Area{one.x + 1590, one.y + 255, 60, 50};
    }
    Area support_skill_level(int setup_y, int which, bool append) const{
        const Area one = support(setup_y);
        return Area{one.x + 1610 + (append ? 75 : 90) * which, one.y + 325, 60, 50};
    }
    //  The line with the Noble Phantasm, which has "Lv.5" at its end (FGA-Modified). For phantasm_line().
    Area support_phantasm(int setup_y) const{
        const Area one = support(setup_y);
        return Area{one.x + 648, one.y + 260, 888, 104};
    }
    Area support_bar_top() const{ return wide() ? m_layout.right(Area{-255, 325, 140, 55}) : m_layout.middle(Area{1195, 325, 100, 55}); }
    Area support_bar_bottom() const{ return wide() ? m_layout.right(Area{-255, 1390, 140, 55}) : m_layout.middle(Area{1195, 1390, 100, 55}); }
    //  Not further: the finger leaves the screen while it moves, and the list glides on after that.
    Place support_swipe_from() const{ return Place{-59 + list(), 1190}; }
    Place support_swipe_to() const{ return Place{-89 + list(), 660}; }
    //  The pictures of a support that FGA's own maker of support pictures cuts out, by the same button.
    Area support_servant_picture(const Area& setup) const{ return Area{setup.x - 2072, setup.y + 66, 250, 88}; }
    Area support_essence_picture(const Area& setup) const{ return Area{setup.x - 2072, setup.y + 226, 284, 50}; }
    //  A Grand Servant has three Craft Essences, beside its picture and not in it. The one in the middle
    //  comes with the Servant, so "which" is 0 or 1. "setup_y" is the top of the same button.
    Area support_grand_mark(int setup_y) const{ return Area{335 + list(), setup_y - 32, 60, 60}; }
    Area support_grand_essence(int setup_y, int which) const{ return Area{346 + list(), setup_y + 30 + 184 * which, 320, 94}; }
    Area support_grand_limit_break(int essence_y) const{ return Area{611 + list(), essence_y, 40, 90}; }
    Area support_grand_essence_picture(int setup_y, int which) const{ return Area{354 + list(), setup_y + 32 + 184 * which, 284, 50}; }

    //  ---- Around a battle

    Area menu() const{ return m_layout.right(wide() ? Area{-600, 1200, 600, 240} : Area{-460, 1200, 460, 240}); }
    Place first_quest() const{ return m_layout.right(wide() ? Place{-460, 440} : Place{-270, 440}); }
    //  Its name (measured).
    Area first_quest_name() const{ return m_layout.right(wide() ? Area{-1200, 236, 700, 76} : Area{-1030, 236, 700, 76}); }
    Place start_quest() const{ return m_layout.bottom(m_layout.right(wide() ? Place{-350, -160} : Place{-160, -90})); }
    Area repeat() const{ return m_layout.middle(Area{120, 1000, 800, 300}); }
    Place repeat_no() const{ return m_layout.middle(Place{-396, 1166}); }           //  its button Close (measured)
    Area retry() const{ return m_layout.middle(Area{20, 1000, 700, 300}); }
    Area inventory_full() const{ return m_layout.middle(Area{-280, 860, 560, 190}); }
    Area pod_question() const{ return m_layout.middle(Area{190, 1096, 420, 62}); }
    Area pods_gone() const{ return m_layout.middle(Area{-112, 1088, 219, 72}); }
    Place pods_gone_close() const{ return m_layout.middle(Place{-2, 1124}); }
    Area interlude_end() const{ return m_layout.middle(Area{-515, 1080, 230, 90}); }
    Place interlude_close() const{ return m_layout.middle(Place{-399, 1125}); }
    Area skip_mark() const{ return m_layout.middle(Area{960, 20, 300, 120}); }
    Place skip() const{ return m_layout.middle(Place{1080, 80}); }
    Place skip_yes() const{ return m_layout.middle(Place{320, 1100}); }
    Area withdraw() const{ return m_layout.middle(Area{-880, 540, 1800, 333}); }
    Place withdraw_yes() const{ return m_layout.middle(Place{485, 720}); }
    Place withdraw_close() const{ return m_layout.middle(Place{-10, 1140}); }
    Area party_mark() const{ return m_layout.middle(Area{-370, 62, 740, 72}); }
    Place party(int which) const{ return m_layout.middle(Place{(which - 7) * 50, 100}); }      //  0 to 14

    Area ap_mark() const{ return m_layout.middle(Area{-680, 200, 300, 300}); }
    //  The words at the top of the window: they stay while it is scrolled.
    Area ap_title() const{ return m_layout.middle(Area{-420, 50, 840, 140}); }
    //  The bar at the side: down for the last fruit, up for the others.
    Place ap_scroll(Fruit fruit) const{ return m_layout.middle(Place{750, fruit == Fruit::BRONZE ? 1040 : 300}); }
    Place ap_fruit(Fruit fruit) const{
        int y = 0;
        switch (fruit){
        case Fruit::BRONZE: y = 980; break;
        case Fruit::COBALT: y = 1140; break;
        case Fruit::SILVER: y = 922; break;
        case Fruit::GOLDEN: y = 634; break;
        }
        return m_layout.middle(Place{-530, y});
    }
    Place ap_ok() const{ return m_layout.middle(Place{370, 1120}); }
    Place ap_close() const{ return m_layout.middle(Place{0, 1240}); }
    //  The button Close, much darker while the window with OK is over it.
    Area ap_close_look() const{ return m_layout.middle(Area{-100, 1205, 200, 70}); }

    //  ---- After a battle

    Area result() const{ return m_layout.middle(Area{-1180, 300, 700, 200}); }
    Area master_level() const{ return m_layout.middle(Area{710, 160, 250, 270}); }
    Area master_exp() const{ return m_layout.middle(Area{0, 350, 400, 110}); }
    Area bond() const{ return m_layout.middle(Area{720, 600, 120, 400}); }
    Area bond_10() const{ return m_layout.middle(Area{-230, 1216, 33, 28}); }
    Area essence_details() const{ return Area{wide() ? 193 : 0, 512, 135, 115}; }
    Place essence_details_close() const{ return Place{wide() ? 265 : 80, 60}; }
    Area drops() const{ return m_layout.middle(Area{800, 1220, 280, 130}); }
    Area quest_reward() const{ return m_layout.middle(Area{350, 140, 370, 250}); }
    Area friend_request() const{ return m_layout.middle(Area{600, 150, 100, 94}); }
    Place friend_request_no() const{ return m_layout.middle(Place{-680, 1200}); }
    Area rank_up() const{ return m_layout.middle(Area{270, 730, 220, 340}); }
    Place result_next() const{ return m_layout.middle(Place{320, 1350}); }
    Place screen_middle() const{ return m_layout.middle(Place{0, 720}); }

    //  ---- Friend Point summons

    Area summon_ten() const{ return m_layout.middle(Area{250, 1121, 100, 143}); }
    Place summon_ten_button() const{ return m_layout.middle(Place{400, 1062}); }
    Area summon_free() const{ return m_layout.middle(Area{-305, 1121, 240, 183}); }
    Place summon_free_button() const{ return m_layout.middle(Place{2, 977}); }
    Place summon_free_ok() const{ return m_layout.middle(Place{401, 1175}); }
    Area summon_again() const{ return m_layout.middle(Area{-36, 1264, 580, 170}); }
    Place summon_again_button() const{ return m_layout.middle(Place{320, 1325}); }
    Place summon_ok() const{ return m_layout.middle(Place{320, 1120}); }
    Place summon_skip() const{ return m_layout.middle(Place{1240, 1400}); }
    //  At the top of a page with summons: the one of the two that it costs is lit.
    Area summon_points() const{ return m_layout.middle(Area{250, 50, 90, 70}); }
    Area summon_quartz() const{ return m_layout.middle(Area{-650, 50, 90, 70}); }

    //  ---- The lottery of an event

    Place lottery_spin() const{ return m_layout.middle(Place{-646, 860}); }
    Area lottery_done() const{ return m_layout.middle(Area{-510, 700, 60, 90}); }
    Area lottery_change() const{ return m_layout.middle(Area{1180, 30, 65, 70}); }
    Area presents_full() const{ return m_layout.middle(Area{20, 860, 1000, 500}); }

private:
    bool wide() const{ return m_layout.wide(); }
    int header() const{ return wide() ? 171 : 0; }
    //  The cards stand a little higher in the Chinese version.
    int lower() const{ return m_server == Server::CN && wide() ? -42 : 0; }
    //  On a wide phone the list of supports is in the middle between the buttons beside it.
    int list() const{
        return wide() ? 305 + (int)std::lround((m_layout.width() - 305 - 270 - (2560 - 94 - 145)) / 2.0) : 94;
    }

    Layout m_layout;
    Server m_server = Server::EN;
};


}
}
}
#endif
