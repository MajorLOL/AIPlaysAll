/*  AIPlaysAll Arknights: the Workshop of the Base
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include "CommonTools/Options/StringSelectOption.h"
#include "AIPlaysAll_ArknightsPlay.h"
#include "AIPlaysAll_ArknightsWorkshop.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace PhoneGame;


const std::vector<WorkshopFormula>& workshop_formulas(){
    static const std::vector<WorkshopFormula> formulas{
        {"Skill Summary - 2",              WorkshopTab::SKILL, 1, 0},
        {"Skill Summary - 3",              WorkshopTab::SKILL, 1, 0},
        {"Device",                         WorkshopTab::UPGRADE, 1, 100},
        {"Polyketon",                      WorkshopTab::UPGRADE, 1, 100},
        {"Oriron",                         WorkshopTab::UPGRADE, 1, 100},
        {"Polyester",                      WorkshopTab::UPGRADE, 1, 100},
        {"Sugar",                          WorkshopTab::UPGRADE, 1, 100},
        {"Orirock Cube",                   WorkshopTab::UPGRADE, 1, 100},
        {"Integrated Device",              WorkshopTab::UPGRADE, 1, 200},
        {"Aketon",                         WorkshopTab::UPGRADE, 1, 200},
        {"Oriron Cluster",                 WorkshopTab::UPGRADE, 1, 200},
        {"Polyester Pack",                 WorkshopTab::UPGRADE, 1, 200},
        {"Sugar Pack",                     WorkshopTab::UPGRADE, 1, 200},
        {"Orirock Cluster",                WorkshopTab::UPGRADE, 1, 200},
        {"Energy Accumulation Motor Unit", WorkshopTab::UPGRADE, 1, 300},
        {"Liquefied Ether Adsorbent",      WorkshopTab::UPGRADE, 1, 300},
        {"Chiral Refractor",               WorkshopTab::UPGRADE, 1, 300},
        {"Cyclicene Prefab",               WorkshopTab::UPGRADE, 1, 300},
        {"Solidified Fiber Board",         WorkshopTab::UPGRADE, 1, 300},
        {"Transmuted Salt Agglomerate",    WorkshopTab::UPGRADE, 1, 300},
        {"Refined Solvent",                WorkshopTab::UPGRADE, 1, 300},
        {"Cutting Fluid Solution",         WorkshopTab::UPGRADE, 1, 300},
        {"Crystalline Circuit",            WorkshopTab::UPGRADE, 1, 300},
        {"Incandescent Alloy Block",       WorkshopTab::UPGRADE, 1, 300},
        {"Polymerized Gel",                WorkshopTab::UPGRADE, 1, 300},
        {"RMA70-24",                       WorkshopTab::UPGRADE, 1, 300},
        {"Grindstone Pentahydrate",        WorkshopTab::UPGRADE, 1, 300},
        {"Manganese Trihydrate",           WorkshopTab::UPGRADE, 1, 300},
        {"White Horse Kohl",               WorkshopTab::UPGRADE, 1, 300},
        {"Optimized Device",               WorkshopTab::UPGRADE, 1, 300},
        {"Keton Colloid",                  WorkshopTab::UPGRADE, 1, 300},
        {"Oriron Block",                   WorkshopTab::UPGRADE, 1, 300},
        {"Polyester Lump",                 WorkshopTab::UPGRADE, 1, 300},
        {"Sugar Lump",                     WorkshopTab::UPGRADE, 1, 300},
        {"Orirock Concentration",          WorkshopTab::UPGRADE, 1, 300},
        {"Rephasic Enantiomer",            WorkshopTab::UPGRADE, 1, 400},
        {"Nucleic Crystal Sinter",         WorkshopTab::UPGRADE, 1, 400},
        {"Crystalline Electronic Unit",    WorkshopTab::UPGRADE, 1, 400},
        {"D32 Steel",                      WorkshopTab::UPGRADE, 1, 400},
        {"Bipolar Nanoflake",              WorkshopTab::UPGRADE, 1, 400},
        {"Polymerization Preparation",     WorkshopTab::UPGRADE, 1, 400},
        {"Defender Chip",                  WorkshopTab::CHIP, 2, 0},
        {"Medic Chip",                     WorkshopTab::CHIP, 2, 0},
        {"Sniper Chip",                    WorkshopTab::CHIP, 2, 0},
        {"Caster Chip",                    WorkshopTab::CHIP, 2, 0},
        {"Vanguard Chip",                  WorkshopTab::CHIP, 2, 0},
        {"Supporter Chip",                 WorkshopTab::CHIP, 2, 0},
        {"Guard Chip",                     WorkshopTab::CHIP, 2, 0},
        {"Specialist Chip",                WorkshopTab::CHIP, 2, 0},
        {"Defender Chip Pack",             WorkshopTab::CHIP, 2, 0},
        {"Medic Chip Pack",                WorkshopTab::CHIP, 2, 0},
        {"Sniper Chip Pack",               WorkshopTab::CHIP, 2, 0},
        {"Caster Chip Pack",               WorkshopTab::CHIP, 2, 0},
        {"Vanguard Chip Pack",             WorkshopTab::CHIP, 2, 0},
        {"Supporter Chip Pack",            WorkshopTab::CHIP, 2, 0},
        {"Guard Chip Pack",                WorkshopTab::CHIP, 2, 0},
        {"Specialist Chip Pack",           WorkshopTab::CHIP, 2, 0},
        {"Light Building Material",        WorkshopTab::BUILDING, 1, 800},
        {"Concrete Building Material",     WorkshopTab::BUILDING, 1, 2400},
        {"Reinforced Building Material",   WorkshopTab::BUILDING, 1, 7200},
        {"Carbon Brick",                   WorkshopTab::BUILDING, 1, 0},
        {"Carbon Pack",                    WorkshopTab::BUILDING, 1, 0},
    };
    return formulas;
}

const WorkshopFormula* workshop_formula(const std::string& name){
    for (const WorkshopFormula& one : workshop_formulas()){
        if (name == one.name){
            return &one;
        }
    }
    return nullptr;
}

std::shared_ptr<const StringSelectDatabase> workshop_database(){
    static const std::shared_ptr<const StringSelectDatabase> database = []{
        std::vector<std::string> names;
        for (const WorkshopFormula& one : workshop_formulas()){
            names.emplace_back(one.name);
        }
        return std::make_shared<const StringSelectDatabase>(create_string_select_database(names));
    }();
    return database;
}

QString workshop_tab_words(WorkshopTab tab){
    switch (tab){
    case WorkshopTab::UPGRADE:      return "Upgrade Materials";
    case WorkshopTab::SKILL:        return "Skill Summary";
    case WorkshopTab::CHIP:         return "Chip";
    case WorkshopTab::BUILDING:     return "Building Materials";
    }
    return "";
}


namespace{


const std::vector<QString>& formula_names(){
    static const std::vector<QString> names = []{
        std::vector<QString> ret;
        for (const WorkshopFormula& one : workshop_formulas()){
            ret.emplace_back(one.name);
        }
        return ret;
    }();
    return names;
}

//  The tab itself, not a material whose name is nearly the same ("Skill Summary - 2").
std::optional<Found> tab_on(const Screen& screen, WorkshopTab tab){
    std::optional<Found> best;
    for (const Found& one : screen.find_all(workshop_tab_words(tab))){
        const bool number = std::any_of(one.text.begin(), one.text.end(), [](QChar c){ return c.isDigit(); });
        if (!number && !closest_name(one.text, formula_names()) && (!best || one.mistakes < best->mistakes)){
            best = one;
        }
    }
    return best;
}

//  The room itself, from the inside.
bool room_is_open(const Screen& screen){
    return screen.has("Tap to process", Area(), Match::PART) || screen.has("Facility Info", Area(), Match::PART);
}

//  The materials on the screen, to see whether a swipe moved the list.
QString materials_on(const Screen& screen){
    QStringList ret;
    for (const NameOnScreen& one : names_on_screen(screen, formula_names())){
        ret << formula_names()[one.index];
    }
    return ret.join(", ");
}

//  The window that says so; not the "Byproduct Rate" of the page itself, two letters away from it.
bool byproduct_made(const Screen& screen){
    const std::optional<Found> found = screen.find("Byproduct made", Area(), Match::PART);
    return found && found->mistakes <= 1;
}

const char* why_text(WorkshopEnd end){
    switch (end){
    case WorkshopEnd::NOTHING:      return "Start did nothing, most likely for want of materials";
    case WorkshopEnd::MATERIALS:    return "not enough materials";
    case WorkshopEnd::LMD:          return "not enough LMD";
    case WorkshopEnd::MORALE:       return "the operator in the Workshop has no Morale left";
    }
    return "";
}


}   //  namespace


std::optional<QPoint> workshop_room(const Screen& screen){
    if (const std::optional<Found> found = screen.find("Workshop")){
        return found->middle();
    }
    //  At the right of the Base are, from top to bottom and as far apart: the Reception Room, the Workshop, the Office and the
    //  Training Room, each with its name at the top left of the room. (The Reception Room is wider: its name is more to the left.)
    const std::optional<Found> above = screen.find("Reception Room");
    const std::optional<Found> office = screen.find("Office");
    const std::optional<Found> training = screen.find("Training Room");
    std::optional<QPoint> ret;
    if (office && training && training->box.top() > office->box.top()){
        ret = QPoint(office->middle().x(), 2 * office->middle().y() - training->middle().y());
    }else if (office && above && office->box.top() > above->box.top()){
        ret = QPoint(office->middle().x(), (office->middle().y() + above->middle().y()) / 2);
    }
    if (ret && (ret->y() < 0 || ret->y() >= screen.height())){
        return std::nullopt;
    }
    return ret;
}

bool workshop_list_is_open(const Screen& screen){
    int tabs = 0;
    for (const WorkshopTab tab : {WorkshopTab::UPGRADE, WorkshopTab::SKILL, WorkshopTab::CHIP, WorkshopTab::BUILDING}){
        tabs += tab_on(screen, tab) ? 1 : 0;
    }
    return tabs >= 2;
}

std::optional<Found> workshop_name_on(const Screen& screen, const std::string& name){
    for (const NameOnScreen& one : names_on_screen(screen, formula_names())){
        if (one.sure && formula_names()[one.index].toStdString() == name){
            Found found;
            found.text = formula_names()[one.index];
            found.box = one.first;
            return found;
        }
    }
    return std::nullopt;
}

WorkshopEnd workshop_end(const Screen& screen){
    //  (The materials first: the words about the LMD are found in those too, with their letters that may be wrong.)
    if (screen.says("Insufficient materials")){
        return WorkshopEnd::MATERIALS;
    }
    if (screen.says("Insufficient LMD")){
        return WorkshopEnd::LMD;
    }
    if (screen.says("Operators are now overworked") || screen.has("Fatigued")){
        return WorkshopEnd::MORALE;
    }
    return WorkshopEnd::NOTHING;
}


//  ---- The way in

void ArknightsPlayer::open_workshop(){
    const auto on_page = [](const Screen& screen){
        return workshop_list_is_open(screen) || (screen.has("Start") && (screen.has("Min") || screen.says("Byproduct")));
    };
    (void)open_base();
    int swiped = 0;
    for (int i = 0; i < 12; i++){
        const Screen screen = look();
        if (on_page(screen)){
            return;
        }
        if (press(screen, {"Tap to process"}, Area(), Match::PART, 2500)){
            if (look_for(10, on_page)){
                return;
            }
            continue;
        }
        if (room_is_open(screen)){
            m_host.wait(2000);
            continue;
        }
        if (const std::optional<QPoint> room = workshop_room(screen)){
            //  (The first touch can go to a note about what was collected.)
            m_host.tap(*room);
            m_host.wait(3000);
            continue;
        }
        //  The rooms at the right of the Base are out of the picture on a narrow screen.
        if (base_is_open(screen) && swiped < 2){
            swiped++;
            const QPoint from = screen.at(0.70, 0.60);
            const QPoint to = screen.at(0.35, 0.60);
            m_host.swipe(from.x(), from.y(), to.x(), to.y(), 600);
        }
        m_host.wait(1500);
    }
    m_host.keep_picture(m_host.picture(), "no Workshop");
    throw PartFailed{"The Workshop did not open. Is it built?"};
}

bool ArknightsPlayer::choose_in_workshop(const WorkshopWish& wish){
    const WorkshopFormula* formula = workshop_formula(wish.item);
    if (formula == nullptr){
        say(QString("The Workshop does not make %1.").arg(QString::fromStdString(wish.item)), COLOR_ORANGE);
        return false;
    }
    //  The place for the material is in the middle of the page: a touch there opens the list with the tabs.
    for (int i = 0; !workshop_list_is_open(look()); i++){
        if (i >= 3){
            m_host.keep_picture(m_host.picture(), "no list in the Workshop");
            throw PartFailed{"The list of the Workshop did not open."};
        }
        m_host.tap(look().at(0.5, 0.5));
        m_host.wait(2000);
    }
    if (const std::optional<Found> tab = tab_on(look(), formula->tab)){
        m_host.tap(*tab);
        m_host.wait(1500);
    }

    //  Down the list, and up again: it may stand where it was left. When it does not move that way, sideways.
    std::optional<Found> found;
    bool moves = false;
    bool any = false;
    for (int way = 0; way < 4 && !found && !(way == 2 && moves); way++){
        QString before;
        for (int i = 0; i < 20; i++){
            const Screen list = look();
            found = workshop_name_on(list, wish.item);
            if (found){
                break;
            }
            const QString now = materials_on(list);
            any = any || !now.isEmpty();
            if (i > 0 && now == before){
                break;
            }
            moves = moves || i > 0;
            before = now;
            const std::vector<NameOnScreen> names = names_on_screen(list, formula_names());
            const QPoint middle = names.empty() ? list.at(0.5, 0.5) : names[names.size() / 2].box.center();
            const double from = way % 2 == 0 ? 0.75 : 0.40;
            const double to = way % 2 == 0 ? 0.40 : 0.75;
            const QPoint start = way < 2 ? QPoint(middle.x(), list.at(0, from).y()) : QPoint(list.at(from, 0).x(), middle.y());
            const QPoint end = way < 2 ? QPoint(middle.x(), list.at(0, to).y()) : QPoint(list.at(to, 0).x(), middle.y());
            m_host.swipe(start.x(), start.y(), end.x(), end.y(), 700);
            m_host.wait(1200);
        }
    }
    const QString name = QString::fromStdString(wish.item);
    if (!found){
        m_host.keep_picture(m_host.picture(), "not in the Workshop");
        say(
            any
                ? QString("Workshop: %1 is not in the list. Its formula may not be unlocked yet, or the list only shows what can be made now.").arg(name)
                : QString("Workshop: the names in the list could not be read."),
            COLOR_ORANGE
        );
        return false;
    }
    //  A touch that did not arrive leaves the screen as it was: once more. (Or it was chosen already.)
    const auto chosen = [&](const Screen& screen){ return screen.has("Start") && workshop_name_on(screen, wish.item).has_value(); };
    const QString before = look().text_in();
    m_host.tap(*found);
    m_host.wait(1500);
    if (look().text_in() == before){
        m_host.tap(*found);
        m_host.wait(1500);
    }
    if (look_for(4, chosen)){
        return true;
    }
    //  (Or the list wants the choice confirmed.)
    const Screen still = look();
    if (workshop_list_is_open(still) && !costs_money(still) && press(still, {"Confirm"}, Area(), Match::WHOLE, 1500) && look_for(6, chosen)){
        return true;
    }
    m_host.keep_picture(m_host.picture(), "not in the Workshop");
    say(QString("Workshop: %1 can not be made now.").arg(name), COLOR_ORANGE);
    return false;
}

int ArknightsPlayer::run_workshop(const std::vector<WorkshopWish>& wishes){
    open_workshop();
    int all = 0;
    QStringList failed;
    for (const WorkshopWish& wish : wishes){
        const QString name = QString::fromStdString(wish.item);
        if (wish.times <= 0){
            continue;
        }
        if (!choose_in_workshop(wish)){
            failed << name;
            continue;
        }
        const int lmd = workshop_formula(wish.item)->lmd;
        say(QString("Workshop: %1, at most %2 times%3.").arg(name).arg(wish.times).arg(lmd > 0 ? QString(" (%1 LMD each)").arg(lmd) : QString()));
        int made = 0;
        int silent = 0;
        bool ended = false;
        WorkshopEnd end = WorkshopEnd::NOTHING;
        while (made < wish.times && !ended){
            //  One at a time: what the game says about the materials then always goes for the next one. Without the button that
            //  sets the amount to the least there is no telling how many it would make.
            const std::optional<Screen> page = look_for(10, [&](const Screen& screen){
                return screen.has("Start") && screen.has("Min") && workshop_name_on(screen, wish.item);
            });
            if (!page){
                m_host.keep_picture(m_host.picture(), "Workshop");
                throw PartFailed{QString("The page of the Workshop could not be read any more, at %1.").arg(name)};
            }
            end = workshop_end(*page);
            if (end != WorkshopEnd::NOTHING){
                break;
            }
            press(*page, {"Min"}, Area(), Match::WHOLE, 700);
            const int before = gifts();
            press(*page, {"Start"}, Area(), Match::WHOLE, 500);
            bool done = false;
            for (const double until = m_host.now() + 15; !done && !ended && m_host.now() < until;){
                //  (What was made comes in a window of the game, which look() touches away.)
                const Screen after = look();
                done = gifts() > before;
                if (!done && byproduct_made(after)){
                    m_host.tap(beside(after));
                    m_host.wait(1200);
                    done = true;
                }
                if (!done){
                    end = workshop_end(after);
                    ended = end != WorkshopEnd::NOTHING;
                    if (ended && question_buttons(after.picture())){
                        (void)decline(after);
                    }
                    m_host.wait(500);
                }
            }
            if (done){
                made++;
                all++;
                silent = 0;
                happened(Event::CRAFTED);
            }else if (!ended && ++silent >= 2){
                ended = true;
            }
        }
        if (made >= wish.times){
            say(QString("Workshop: %1, made %2 times.").arg(name).arg(made), COLOR_BLUE);
            continue;
        }
        say(QString("Workshop: %1, made %2 of %3 times: %4.").arg(name).arg(made).arg(wish.times).arg(why_text(end)), COLOR_ORANGE);
        if (end == WorkshopEnd::MORALE){
            break;
        }
    }
    //  Out of the page and of the room.
    for (int i = 0; i < 3 && !base_is_open(look()); i++){
        m_host.back();
        m_host.wait(1500);
    }
    if (!failed.isEmpty()){
        throw PartFailed{QString("Not made: %1.").arg(failed.join(", "))};
    }
    return all;
}


}
}
}
