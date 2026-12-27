/*  Battle Tower: Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The choices of the program with made-up numbers, and its readers on screens that are drawn here: only the
 *  parts that they look at, with the colors and places of the real ones.
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_BattleHudReader.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_MoveListReader.h"
#include "PokemonBDSP_BattleTowerLogic.h"
#include "PokemonBDSP_BattleTower_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace BattleTowerLogic;

namespace{


//  ---- Choices ----

MoveList make_list(MoveLabel label0, MoveLabel label1, MoveLabel label2, MoveLabel label3){
    MoveList ret;
    const MoveLabel labels[MOVE_SLOTS] = {label0, label1, label2, label3};
    for (size_t c = 0; c < MOVE_SLOTS; c++){
        ret.moves[c].present = true;
        ret.moves[c].label = labels[c];
    }
    return ret;
}

class Test_ChooseMove : public UnitTest{
public:
    Test_ChooseMove() : UnitTest("PokemonBDSP::BattleTower - choosing a move"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using L = MoveLabel;
        const MoveOrder ORDER{2, 0, 1, 3};
        const MoveMemory nothing;
        const auto choose = [&](const MoveList& list, const std::set<size_t>& refused = {}){
            const std::optional<size_t> move = choose_move(list, ORDER, nothing, refused);
            return move ? (int)*move : -1;
        };

        const MoveList plain = make_list(L::NONE, L::NONE, L::NONE, L::NONE);
        if (choose(plain) != 2){
            return "Without labels the order of the user counts.";
        }
        if (choose(plain, {2, 0}) != 1){
            return "A move that was refused was chosen.";
        }
        if (choose(plain, {0, 1, 2, 3}) != -1){
            return "All moves were refused, and one was chosen.";
        }
        if (choose(make_list(L::EFFECTIVE, L::SUPER_EFFECTIVE, L::EFFECTIVE, L::SUPER_EFFECTIVE)) != 1){
            return "Not the first super effective one.";
        }
        if (choose(make_list(L::NOT_VERY_EFFECTIVE, L::NO_EFFECT, L::NO_EFFECT, L::NONE)) != 3){
            return "A move without a label is better than a bad one.";
        }
        if (choose(make_list(L::NOT_VERY_EFFECTIVE, L::NO_EFFECT, L::NO_EFFECT, L::NO_EFFECT)) != 0){
            return "Not very effective is better than no effect.";
        }

        MoveList list = make_list(L::EFFECTIVE, L::SUPER_EFFECTIVE, L::EFFECTIVE, L::NONE);
        list.moves[1].out_of_pp = true;
        list.moves[2].present = false;
        if (choose(list) != 0){
            return "A move without PP, or an empty place, was chosen.";
        }
        if (choose(MoveList()) != -1){
            return "A move was chosen from an empty list.";
        }
        return true;
    }
};

class Test_MoveMemory : public UnitTest{
public:
    Test_MoveMemory() : UnitTest("PokemonBDSP::BattleTower - moves that do nothing"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const MoveList list = make_list(MoveLabel::NONE, MoveLabel::NONE, MoveLabel::NOT_VERY_EFFECTIVE, MoveLabel::NO_EFFECT);
        const MoveOrder ORDER{0, 1, 2, 3};

        //  Two turns without damage.
        MoveMemory memory;
        memory.new_turn(false, 1.0);
        for (int c = 0; c < 2; c++){
            if (choose_move(list, ORDER, memory, {}) != 0){
                return "Once is not enough to give up on a move.";
            }
            memory.used(0);
            memory.new_turn(true, 1.0);
        }
        if (choose_move(list, ORDER, memory, {}) != 1){
            return "A move that did nothing twice was used again.";
        }

        //  Damage.
        memory.used(1);
        memory.new_turn(true, 0.6);
        memory.used(1);
        memory.new_turn(true, 0.3);
        if (memory.is_useless(1) || !memory.is_useless(0)){
            return "Wrong moves are remembered.";
        }

        //  Another opponent.
        memory.new_turn(false, 1.0);
        if (memory.is_useless(0)){
            return "It should start anew with the next opponent.";
        }

        //  A bar that was not seen says nothing.
        for (int c = 0; c < 5; c++){
            memory.used(0);
            memory.new_turn(true, std::nullopt);
        }
        if (memory.is_useless(0)){
            return "HP that were not seen were counted.";
        }
        return true;
    }
};

class Test_MoveLabels : public UnitTest{
public:
    Test_MoveLabels() : UnitTest("PokemonBDSP::BattleTower - labels of the moves"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            Language language;
            const char* text;
            MoveLabel expected;
        };
        const Case CASES[] = {
            {Language::English, "Earthquake\nSuper effective", MoveLabel::SUPER_EFFECTIVE},
            {Language::English, "Earthquake\nEffective", MoveLabel::EFFECTIVE},
            {Language::English, "Dragon Claw Not very effectve", MoveLabel::NOT_VERY_EFFECTIVE},
            {Language::English, "Body Slam\nNo effect", MoveLabel::NO_EFFECT},
            {Language::English, "Swords Dance", MoveLabel::NONE},
            {Language::English, "", MoveLabel::NONE},
            {Language::None, "Super effective", MoveLabel::NONE},
            {Language::German, "Erdbeben\nSehr effektiv", MoveLabel::SUPER_EFFECTIVE},
            {Language::German, "Erdbeben\nNicht sehr effektiv", MoveLabel::NOT_VERY_EFFECTIVE},
            {Language::German, "Erdbeben\nWirkungslos", MoveLabel::NO_EFFECT},
            {Language::French, "S\u00e9isme\nTr\u00e8s efficace", MoveLabel::SUPER_EFFECTIVE},
            {Language::French, "S\u00e9isme\nPeu efficace", MoveLabel::NOT_VERY_EFFECTIVE},
            {Language::Spanish, "Terremoto\nPoco eficaz", MoveLabel::NOT_VERY_EFFECTIVE},
            {Language::Spanish, "Terremoto\nEficaz", MoveLabel::EFFECTIVE},
            {Language::Japanese, "\u3058\u3057\u3093\n\u52b9\u679c\u3070\u3064\u3050\u3093", MoveLabel::SUPER_EFFECTIVE},
            {Language::Japanese, "\u3058\u3057\u3093\n\u52b9\u679c\u3044\u307e\u3072\u3068\u3064", MoveLabel::NOT_VERY_EFFECTIVE},
            {Language::ChineseSimplified, "\u5730\u9707\n\u6ca1\u6709\u6548\u679c", MoveLabel::NO_EFFECT},
            {Language::ChineseSimplified, "\u5730\u9707\n\u6709\u6548\u679c", MoveLabel::EFFECTIVE},
        };
        for (const Case& test : CASES){
            const MoveLabel label = parse_move_label(test.language, test.text);
            if (label != test.expected){
                return std::string("\"") + test.text + "\" was read as \"" + to_string(label) + "\".";
            }
        }
        return true;
    }
};

class Test_Team : public UnitTest{
public:
    Test_Team() : UnitTest("PokemonBDSP::BattleTower - sending in the next one"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::vector<HpNumbers> rows = parse_hp_numbers("One Lv. 50\n0/204\nTwo Lv. 50\n0 / 155\nThree Lv. 50\n72|181\n12/26/2026 300/200 1234/5678");
        if (rows.size() != 4 || rows[2].now != 72 || rows[2].full != 181){
            return "The HP were read wrong.";
        }
        const std::vector<HpNumbers> team{{0, 204}, {0, 155}, {72, 181}};
        if (next_fighter(team, {}) != 2){
            return "Not the one that can fight.";
        }
        if (next_fighter(team, {2}) || next_fighter({{50, 60}}, {}) || next_fighter({}, {})){
            return "Nobody was left.";
        }

        //  The third comes in for the first, then the second (on row 1) for the third.
        TeamOrder order;
        order.sent_in(2);
        if (order.active() != 2){
            return "The third is not the active one.";
        }
        order.sent_in(1);
        order.sent_in(7);
        if (order.active() != 1){
            return "The second is not the active one.";
        }
        return true;
    }
};

class Test_Record : public UnitTest{
public:
    Test_Record() : UnitTest("PokemonBDSP::BattleTower - counting sets"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        if (infer_result(false, true, 2) != BattleResult::WON
            || infer_result(true, true, 1) != BattleResult::WON
            || infer_result(true, true, 2) != BattleResult::UNCLEAR
            || infer_result(true, false, 2) != BattleResult::LOST
            || infer_result(true, false, 0) != BattleResult::UNCLEAR
            || infer_result(false, false, 1) != BattleResult::UNCLEAR
        ){
            return "Wrong result from the HP bars.";
        }

        //  A set, with one battle in it that was unclear.
        TowerRecord record;
        for (int c = 0; c < 7; c++){
            if (record.sets() != 0 || (c == 0 && !record.team_picked())){
                return "Wrong at the start of a battle.";
            }
            record.battle_started();
            record.battle_ended(c == 3 ? BattleResult::UNCLEAR : BattleResult::WON);
        }
        if (record.sets() != 1 || record.wins() != 7 || record.unclear() != 0 || record.won_in_set() != 0 || record.streak() != 7){
            return "Seven wins are a set.";
        }
        if (!record.should_stop(1, false) || record.should_stop(2, true) || record.should_stop(0, true)){
            return "Wrong moment to stop after a set.";
        }

        //  A loss, and one that only shows when the team is picked again.
        record.battle_ended(BattleResult::LOST);
        if (record.streak() != 0 || !record.should_stop(0, true) || record.should_stop(0, false)){
            return "Wrong after a loss.";
        }
        record.battle_ended(BattleResult::WON);
        record.battle_ended(BattleResult::UNCLEAR);
        if (!record.team_picked() || record.losses() != 2 || record.unclear() != 0 || record.battles() != 10){
            return "Wrong after an unclear loss.";
        }

        //  Started halfway through a set.
        TowerRecord later(6);
        later.battle_ended(BattleResult::WON);
        if (later.sets() != 1){
            return "The battles before the start were not counted.";
        }
        TowerRecord cut(3);
        if (cut.team_picked() || cut.won_in_set() != 0){
            return "A set that was cut short was not noticed.";
        }
        return true;
    }
};


//  ---- Readers ----

const Color FIELD(120, 170, 90);
const Color WHITE(255, 255, 255);
const Color DARK(26, 26, 26);
const Color ORANGE(255, 140, 20);

//  In pixels of a 1920 x 1080 screen.
void fill(ImageRGB32& image, size_t x, size_t y, size_t width, size_t height, Color color){
    for (size_t r = y; r < y + height; r++){
        for (size_t c = x; c < x + width; c++){
            image.pixel(c, r) = (uint32_t)color;
        }
    }
}
ImageRGB32 make_field(){
    ImageRGB32 ret(1920, 1080);
    fill(ret, 0, 0, 1920, 1080, FIELD);
    return ret;
}

//  The plates of both, with that part of each bar.
void draw_plates(ImageRGB32& image, double own, double opponent, const Color& own_color){
    fill(image, 0, 870, 520, 150, WHITE);
    fill(image, 60, 948, 422, 23, DARK);
    fill(image, 88, 952, (size_t)(384 * own), 15, own_color);
    fill(image, 1405, 60, 515, 98, WHITE);
    fill(image, 1440, 120, 424, 21, DARK);
    fill(image, 1472, 124, (size_t)(384 * opponent), 15, Color(110, 255, 110));
}

//  Battle, Pokemon, Bag and Run, with the brackets of the cursor around one of them.
void draw_menu(ImageRGB32& image, size_t cursor){
    const Color BUTTONS[4] = {Color(220, 60, 60), Color(60, 200, 40), Color(230, 180, 20), Color(110, 120, 230)};
    for (size_t row = 0; row < 4; row++){
        const size_t top = 620 + 117 * row;
        fill(image, 1540, top, 360, 90, BUTTONS[row]);
        fill(image, 1590, top + 25, 110, 10, WHITE);    //  The text.
        fill(image, 1780, top + 20, 40, 25, WHITE);     //  The picture.
    }
    const size_t top = 620 + 117 * cursor;
    fill(image, 1522, top - 6, 24, 24, ORANGE);
    fill(image, 1888, top - 6, 20, 24, ORANGE);
}

class Test_BattleHudReader : public UnitTest{
public:
    Test_BattleHudReader() : UnitTest("PokemonBDSP::BattleHudReader - drawn"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const Color GREEN(110, 255, 110);
        const Color YELLOW(250, 210, 40);
        const Color RED(240, 60, 50);

        struct Case{
            double own;
            double opponent;
            Color color;
        };
        const Case CASES[] = {
            {1.0, 1.0, GREEN}, {0.4, 0.75, YELLOW}, {0.1, 0.02, RED}, {0.0, 0.5, RED}, {0.6, 0.0, GREEN}
        };
        for (const Case& test : CASES){
            ImageRGB32 image = make_field();
            draw_plates(image, test.own, test.opponent, test.color);
            const BattleHud hud = read_battle_hud(image);
            if (!hud.own || !hud.opponent){
                return "The HP bars were not found.";
            }
            if (std::abs(*hud.own - test.own) > 0.01 || std::abs(*hud.opponent - test.opponent) > 0.01){
                return "Read " + std::to_string(*hud.own) + " and " + std::to_string(*hud.opponent)
                    + ", expected " + std::to_string(test.own) + " and " + std::to_string(test.opponent) + ".";
            }
            if (read_battle_menu_row(image) || is_move_list(image)){
                return "A menu was seen that is not there.";
            }
        }

        //  A white flash is not an empty bar.
        ImageRGB32 white(1920, 1080);
        fill(white, 0, 0, 1920, 1080, WHITE);
        const ImageRGB32 field = make_field();
        for (const ImageViewRGB32 image : {ImageViewRGB32(white), ImageViewRGB32(field)}){
            const BattleHud hud = read_battle_hud(image);
            if (hud.own || hud.opponent || read_battle_menu_row(image) || is_move_list(image)){
                return "Something was seen on a screen with nothing on it.";
            }
        }

        for (size_t row = 0; row < 4; row++){
            ImageRGB32 image = make_field();
            draw_menu(image, row);
            const std::optional<int> read = read_battle_menu_row(image);
            if (!read || *read != (int)row){
                return "The cursor in the menu was not found on row " + std::to_string(row) + ".";
            }
            if (is_move_list(image)){
                return "The menu was taken for the list of moves.";
            }
        }
        return true;
    }
};

class Test_MoveListReader : public UnitTest{
public:
    Test_MoveListReader() : UnitTest("PokemonBDSP::MoveListReader - drawn"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        //  Three moves: the second has no PP left, the third a few. The cursor is on the third.
        ImageRGB32 image = make_field();
        fill(image, 1645, 505, 50, 50, Color(75, 139, 204));
        const Color NUMBERS[3] = {Color(40, 40, 40), Color(220, 40, 40), Color(250, 150, 20)};
        for (size_t slot = 0; slot < 3; slot++){
            const size_t top = 607 + 117 * slot;
            fill(image, 1280, top, 620, 102, Color(90, 120, 170));
            fill(image, 1745, top + 4, 145, 94, Color(236, 240, 242));
            fill(image, 1800, top + 45, 40, 20, NUMBERS[slot]);
        }
        const size_t top = 607 + 117 * 2;
        fill(image, 1884, top + 12, 26, 8, ORANGE);
        fill(image, 1902, top + 12, 8, 26, ORANGE);

        if (!is_move_list(image)){
            return "The list of moves was not found.";
        }
        const MoveList list = read_move_list(logger, Language::None, image);
        for (size_t slot = 0; slot < MOVE_SLOTS; slot++){
            if (list.moves[slot].present != (slot < 3)){
                return "Wrong number of moves: " + list.to_str() + ".";
            }
            if (list.moves[slot].out_of_pp != (slot == 1)){
                return "Wrong PP: " + list.to_str() + ".";
            }
        }
        if (list.cursor != 2){
            return "The cursor was not found.";
        }
        if (read_battle_menu_row(image)){
            return "The list was taken for the menu.";
        }

        //  Fading in.
        fill(image, 1745, 611, 145, 94, Color(150, 170, 150));
        if (is_move_list(image)){
            return "The list was seen before it was all there.";
        }
        return true;
    }
};

class Test_SameName : public UnitTest{
public:
    Test_SameName() : UnitTest("PokemonBDSP::BattleHudReader - the same opponent"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const auto draw = [](const std::vector<size_t>& letters){
            ImageRGB32 ret(284, 46);
            fill(ret, 0, 0, 284, 46, WHITE);
            for (size_t c = 0; c < letters.size(); c++){
                fill(ret, 8 + 26 * c, 10, 5, 26, DARK);
                fill(ret, 8 + 26 * c, 10 + letters[c], 18, 5, DARK);
            }
            return ret;
        };
        const ImageRGB32 name = draw({0, 10, 20, 5, 15});
        if (!is_same_name(name, draw({0, 10, 20, 5, 15}))){
            return "The same name is not the same.";
        }
        if (is_same_name(name, draw({21, 0, 10, 0, 21, 5, 9, 12, 3})) || is_same_name(name, draw({}))){
            return "Another name is the same.";
        }
        return true;
    }
};


}


void add_tests_BattleTower(UnitTestDatabase& database){
    database.add<Test_ChooseMove>();
    database.add<Test_MoveMemory>();
    database.add<Test_MoveLabels>();
    database.add<Test_Team>();
    database.add<Test_Record>();
    database.add<Test_BattleHudReader>();
    database.add<Test_MoveListReader>();
    database.add<Test_SameName>();
}



}
}
}
