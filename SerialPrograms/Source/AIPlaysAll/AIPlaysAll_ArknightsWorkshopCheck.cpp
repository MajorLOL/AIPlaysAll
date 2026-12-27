/*  AIPlaysAll Arknights: the tests of the Workshop, with a made-up game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <map>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_ArknightsPlay.h"
#include "AIPlaysAll_ArknightsWorkshop.h"
#include "AIPlaysAll_PhoneGamePretend.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace PhoneGame;

namespace{


//  The home screen, the Base and its Workshop, as far as the program knows them.
class PretendWorkshop : public PretendGame{
public:
    enum class At{ HOME, BASE, LEAVE, OFFICE, ROOM, PAGE, LIST };

    PretendWorkshop()
        : PretendGame(1600, 720)
    {}

    At at = At::HOME;
    bool beside = false;            //  the list stands beside the page, instead of over it
    bool name_of_room = true;       //  the word Workshop can be read in the overview
    bool scrolled = false;          //  the right half of the Base is on the screen
    bool narrow = false;
    int notes_over_base = 0;        //  touches that go to a note about what was collected
    int deaf = 0;                   //  touches on a material that do not arrive
    bool no_min = false;
    bool silent = false;            //  Start does nothing
    bool byproduct_window = false;

    WorkshopTab tab = WorkshopTab::UPGRADE;
    int row = 0;                    //  the first one of the list that is shown
    std::string chosen = "Device";
    int amount = 7;                 //  (whatever the page opens with)
    std::map<std::string, int> materials;       //  for how many of each there are materials
    int lmd = 100000;
    int morale = 100;
    std::map<std::string, int> made;
    int prime_spent = 0;
    int furniture = 0;
    bool reward = false;
    bool with_byproduct = false;
    QString toast;
    double toast_until = 0;

    void say(const QString& text){
        toast = text;
        toast_until = clock + 2.5;
    }
    void start(){
        const WorkshopFormula& formula = *workshop_formula(chosen);
        if (silent){
            return;
        }
        if (materials[chosen] < amount){
            say("Insufficient materials. Unable to process.");
        }else if (lmd < formula.lmd * amount){
            say("Insufficient LMD.");
        }else{
            materials[chosen] -= amount;
            lmd -= formula.lmd * amount;
            morale--;
            made[chosen] += amount;
            (byproduct_window ? with_byproduct : reward) = true;
        }
    }
    std::vector<std::string> shown_materials() const{
        std::vector<std::string> ret;
        for (const WorkshopFormula& one : workshop_formulas()){
            if (one.tab == tab){
                ret.emplace_back(one.name);
            }
        }
        return ret;
    }

    void page(std::vector<Item>& ret){
        ret.push_back(item("Byproduct", 0.85, 0.30));
        ret.push_back(item("Rate", 0.85, 0.35));
        ret.push_back(item(QString::fromStdString(chosen), 0.60, 0.20));
        ret.push_back(item("Amount", 0.75, 0.60));
        ret.push_back(item(QString::number(amount), 0.80, 0.70));
        if (!no_min){
            ret.push_back(item("Min", 0.70, 0.70, [this]{ amount = 1; }));
        }
        ret.push_back(item("Max", 0.90, 0.70, [this]{ amount = 99; }));
        if (morale <= 0){
            ret.push_back(item("Fatigued", 0.10, 0.80));
        }
        ret.push_back(item("Start", 0.85, 0.93, [this]{ start(); }));
    }
    void list(std::vector<Item>& ret){
        const std::pair<WorkshopTab, double> TABS[] = {
            {WorkshopTab::UPGRADE, 0.15}, {WorkshopTab::SKILL, 0.27}, {WorkshopTab::CHIP, 0.39}, {WorkshopTab::BUILDING, 0.51},
        };
        for (const auto& [which, y] : TABS){
            ret.push_back(item(workshop_tab_words(which), 0.08, y, [this, which = which]{
                tab = which;
                row = 0;
            }));
        }
        ret.push_back(item("Furniture", 0.08, 0.63, [this]{ furniture++; }));
        const std::vector<std::string> all = shown_materials();
        for (int i = 0; i < 5 && row + i < (int)all.size(); i++){
            const std::string& name = all[(size_t)(row + i)];
            const auto choose = [this, name]{
                if (deaf > 0){
                    deaf--;
                    return;
                }
                chosen = name;
                at = At::PAGE;
            };
            const QString text = QString::fromStdString(name);
            //  A long name runs on over two lines.
            const qsizetype space = text.indexOf(' ');
            const double y = 0.2 + 0.15 * i;
            if (space > 0 && !text.startsWith("Skill") && !text.contains("70")){
                Item first = item(text.left(space), 0.35, y, choose);
                Item second = item(text.mid(space + 1), 0.35, y + 0.053, choose);
                ret.push_back(first);
                ret.push_back(second);
            }else{
                ret.push_back(item(text, 0.35, y, choose));
            }
        }
    }

    virtual std::vector<Item> shows() override{
        std::vector<Item> ret;
        if (reward){
            ret.push_back(item("Resource Gained", 0.5, 0.25));
            return ret;
        }
        if (with_byproduct){
            ret.push_back(item("Byproduct made!", 0.5, 0.25));
            return ret;
        }
        if (clock < toast_until){
            ret.push_back(item(toast, 0.5, 0.1));
        }
        const auto room = [&](const QString& name, double x, double y, At where){
            ret.push_back(item(name, x, y, [this, where]{
                if (notes_over_base > 0){
                    notes_over_base--;
                    return;
                }
                at = where;
            }));
        };
        switch (at){
        case At::HOME:
            for (const char* word : {"Terminal", "Squads", "Operator", "Store", "Recruit", "Missions", "Friends"}){
                ret.push_back(item(word, 0.1 + 0.1 * (double)ret.size(), 0.45));
            }
            ret.push_back(item("Base", 0.76, 0.85, [this]{ at = At::BASE; }));
            break;
        case At::BASE:
            ret.push_back(item("Overview", 0.1, 0.15));
            ret.push_back(item("NOTIFICATION", 0.93, 0.125));
            room("Factory", 0.2, 0.40, At::OFFICE);
            if (narrow && !scrolled){
                break;
            }
            room("Reception Room", 0.82, 0.28, At::OFFICE);
            if (name_of_room){
                room("Workshop", 0.88, 0.45, At::ROOM);
            }else{
                room("", 0.88, 0.45, At::ROOM);
            }
            room("Office", 0.88, 0.62, At::OFFICE);
            room("Training Room", 0.88, 0.79, At::OFFICE);
            break;
        case At::LEAVE:
            ret.push_back(item("Leave the Base?", 0.5, 0.45));
            ret.push_back(item("Cancel", 0.35, 0.68, [this]{ at = At::BASE; }));
            ret.push_back(item("Confirm", 0.65, 0.68, [this]{ at = At::HOME; }));
            break;
        case At::OFFICE:
            ret.push_back(item("Facility Info", 0.06, 0.26));
            ret.push_back(item("Operator", 0.06, 0.36));
            break;
        case At::ROOM:
            ret.push_back(item("Workshop", 0.06, 0.16));
            ret.push_back(item("Facility Info", 0.06, 0.26));
            ret.push_back(item("Tap to process", 0.12, 0.90, [this]{ at = At::PAGE; }));
            break;
        case At::PAGE:
            page(ret);
            if (beside){
                list(ret);
            }else{
                ret.push_back(Item{"", QRect(760, 320, 80, 80), [this]{
                    at = At::LIST;
                    row = 0;
                }});
            }
            break;
        case At::LIST:
            list(ret);
            break;
        }
        return ret;
    }

    virtual void swipe(int x1, int y1, int x2, int y2, int) override{
        if (at == At::BASE && x2 < x1){
            scrolled = true;
        }
        if ((at == At::LIST || (at == At::PAGE && beside)) && std::abs(y2 - y1) > std::abs(x2 - x1)){
            const int most = std::max(0, (int)shown_materials().size() - 5);
            row = std::clamp(row + (y2 < y1 ? 3 : -3), 0, most);
        }
    }
    virtual void touched_nothing() override{
        reward = false;
        with_byproduct = false;
    }
    virtual void went_back() override{
        if (reward || with_byproduct){
            touched_nothing();
            return;
        }
        switch (at){
        case At::LIST:      at = At::PAGE;  break;
        case At::PAGE:      at = At::ROOM;  break;
        case At::ROOM:
        case At::OFFICE:    at = At::BASE;  break;
        case At::BASE:      at = At::LEAVE; break;
        case At::LEAVE:
        case At::HOME:                      break;
        }
    }
};


class Test_ArknightsWorkshop : public UnitTest{
public:
    Test_ArknightsWorkshop()
        : UnitTest("AIPlaysAll::Arknights - the Workshop on a made-up phone")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const PretendWorkshop* shown = nullptr;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
                if (shown != nullptr){
                    failures += "  touched: " + shown->touches.mid(std::max<qsizetype>(0, shown->touches.size() - 14)).join(", ").toStdString() + "\n";
                    failures += "  noted: " + shown->notes.mid(std::max<qsizetype>(0, shown->notes.size() - 5)).join(" / ").toStdString() + "\n";
                }
            }
        };
        int crafted = 0;
        PlayOptions options;
        options.happened = [&](Event event){ crafted += event == Event::CRAFTED ? 1 : 0; };
        //  A round with nothing but the Workshop. What was missed.
        const auto round = [&](PretendWorkshop& game, std::vector<WorkshopWish> wishes){
            shown = &game;
            crafted = 0;
            ArknightsPlayer player(game, options);
            RoundOptions parts;
            parts.base = parts.friends = parts.credits = parts.recruit = parts.missions = false;
            parts.workshop = std::move(wishes);
            QStringList missed;
            try{
                player.daily_round(parts, missed);
            }catch (const GameStopped& stopped){
                missed << stopped.why;
            }
            check(game.prime_spent == 0 && game.furniture == 0, "no furniture is taken apart, and nothing is spent");
            check(game.at == PretendWorkshop::At::HOME, "and back on the home screen");
            return missed.join(", ");
        };
        const auto noted = [](const PretendWorkshop& game, const char* words){ return game.notes.join(" / ").contains(words); };

        check(workshop_formulas().size() == 62 && workshop_formula("Skill Summary - 3") != nullptr, "what the Workshop makes");
        check(workshop_formula("Furniture Part") == nullptr && workshop_formula("Originite Prime") == nullptr, "and what it is not used for");

        for (const bool beside : {false, true}){
            PretendWorkshop game;
            game.beside = beside;
            game.materials = {{"Skill Summary - 3", 9}, {"Polyester Pack", 2}, {"Device", 9}, {"Defender Chip Pack", 3}};
            const QString missed = round(game, {{"Skill Summary - 3", 2}, {"Polyester Pack", 5}, {"Defender Chip Pack", 1}});
            check(missed.isEmpty(), "nothing is missed: " + missed.toStdString());
            check(game.made == std::map<std::string, int>{{"Skill Summary - 3", 2}, {"Polyester Pack", 2}, {"Defender Chip Pack", 1}}, "what was asked for is made, as far as the materials go");
            check(crafted == 5 && noted(game, "Polyester Pack, made 2 of 5 times: not enough materials"), "and it says what stopped it");
        }
        {   //  A material whose name is a part of others, far down the list, with touches that do not arrive.
            PretendWorkshop game;
            game.materials = {{"Device", 9}, {"Integrated Device", 9}, {"Optimized Device", 9}, {"D32 Steel", 1}};
            game.deaf = 1;
            game.notes_over_base = 1;
            game.chosen = "Sugar";
            const QString missed = round(game, {{"Integrated Device", 1}, {"D32 Steel", 1}, {"Device", 1}});
            check(missed.isEmpty() && game.made == std::map<std::string, int>{{"Device", 1}, {"D32 Steel", 1}, {"Integrated Device", 1}}, "the right ones are made: " + missed.toStdString());
        }
        {   //  The room without a word that can be read, and out of the picture at first.
            PretendWorkshop game;
            game.materials = {{"Sugar", 9}};
            game.name_of_room = false;
            game.narrow = true;
            game.byproduct_window = true;
            const QString missed = round(game, {{"Sugar", 1}});
            check(missed.isEmpty() && game.made["Sugar"] == 1 && crafted == 1, "found from the rooms around it: " + missed.toStdString());
        }
        {   //  No LMD, but what costs none is still made.
            PretendWorkshop game;
            game.materials = {{"Sugar", 9}, {"Skill Summary - 2", 9}};
            game.lmd = 50;
            const QString missed = round(game, {{"Sugar", 3}, {"Skill Summary - 2", 1}});
            check(missed.isEmpty() && game.made["Sugar"] == 0 && game.made["Skill Summary - 2"] == 1 && noted(game, "not enough LMD"), "no LMD: " + missed.toStdString());
        }
        {   //  The operator tires.
            PretendWorkshop game;
            game.materials = {{"Sugar", 9}, {"Skill Summary - 2", 9}};
            game.morale = 2;
            const QString missed = round(game, {{"Sugar", 9}, {"Skill Summary - 2", 1}});
            check(missed.isEmpty() && game.made["Sugar"] == 2 && game.made["Skill Summary - 2"] == 0 && noted(game, "no Morale left"), "no Morale: " + missed.toStdString());
        }
        {   //  What it can not do.
            PretendWorkshop game;
            game.materials = {{"Sugar", 9}};
            game.no_min = true;
            check(round(game, {{"Sugar", 1}}) == "Workshop" && game.made.empty(), "how many it would make is not known: nothing is made");
            PretendWorkshop quiet;
            quiet.materials = {{"Sugar", 9}};
            quiet.silent = true;
            check(round(quiet, {{"Sugar", 3}}).isEmpty() && crafted == 0 && noted(quiet, "made 0 of 3 times: Start did nothing"), "a Start that does nothing is not counted");
            PretendWorkshop wrong;
            wrong.materials = {{"Sugar", 9}};
            check(round(wrong, {{"Suger", 1}, {"Sugar", 1}}) == "Workshop" && wrong.made["Sugar"] == 1 && noted(wrong, "Not made: Suger"), "a name that the game does not have");
        }

        //  The words where they are misleading.
        shown = nullptr;
        const auto line = [](const QString& text, int x, int y){
            TextLine ret;
            ret.text = text;
            ret.box = QRect(x, y, (int)text.size() * 14, 30);
            return ret;
        };
        const auto screen = [&](std::vector<TextLine> lines){ return Screen(QImage(1600, 720, QImage::Format_RGB32), std::move(lines)); };
        const Screen two_lines = screen({line("Integrated", 100, 100), line("Device", 120, 134), line("Device", 700, 134)});
        const std::optional<Found> device = workshop_name_on(two_lines, "Device");
        check(device && device->middle().x() > 600 && workshop_name_on(two_lines, "Integrated Device"), "Integrated over Device is not a Device");
        check(!workshop_name_on(screen({line("lnfcgrxtcd", 100, 100), line("Device", 120, 134)}), "Device"), "also when that word was read badly");
        check(workshop_name_on(screen({line("Skill Summary - 2", 100, 100)}), "Skill Summary - 2") && !workshop_name_on(screen({line("Skill Summary - 1", 100, 100)}), "Skill Summary - 2"), "a number is that number");
        check(workshop_end(screen({line("Insufficient materials.", 600, 90)})) == WorkshopEnd::MATERIALS && workshop_end(screen({line("Insufficient LMD.", 600, 90)})) == WorkshopEnd::LMD, "materials and LMD");
        check(!workshop_list_is_open(screen({line("Skill Summary - 2", 100, 100), line("Chip", 100, 200)})), "a material is not a tab");
        check(!workshop_room(screen({line("Office", 1400, 400)})), "one room does not say where another is");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


}   //  namespace


void add_tests_ArknightsWorkshop(UnitTestDatabase& database){
    database.add<Test_ArknightsWorkshop>();
}


}
}
}
