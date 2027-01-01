/*  BDSP AutoStory - Teams Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <format>
#include <functional>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryTeamCases.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryTeamTables.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryTeams.h"
#include "PokemonBDSP/Programs/AutoStory/PokemonBDSP_AutoStoryTable.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryLanguage.h"
#include "PokemonBDSP_AutoStoryBagItemReader.h"
#include "PokemonBDSP_AutoStoryBattleMoves.h"
#include "PokemonBDSP_AutoStoryBattler.h"
#include "PokemonBDSP_AutoStoryLearning.h"
#include "PokemonBDSP_AutoStoryTeams_Tests.h"
#include "PokemonBDSP_AutoStoryTraining.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace AutoStoryTables;


namespace{

using Check = std::function<std::string(Logger&)>;      //  What is wrong, or "".

class Test_Teams : public UnitTest{
public:
    Test_Teams(const std::string& name, Check check)
        : UnitTest("PokemonBDSP::AutoStory - Teams: " + name)
        , m_check(std::move(check))
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const std::string wrong = m_check(logger);
        if (!wrong.empty()){
            return wrong;
        }
        return true;
    }

private:
    Check m_check;
};

constexpr StarterChoice STARTERS[] = {StarterChoice::TURTWIG, StarterChoice::CHIMCHAR, StarterChoice::PIPLUP};

StoryBattler battler_at(std::string checkpoint, StarterChoice starter, std::vector<std::string> moves = {}){
    StoryBattler ret;
    ret.checkpoint = std::move(checkpoint);
    ret.starter = starter;
    ret.moves = std::move(moves);
    return ret;
}

//  The form of ours with this slug; nullptr for "".
const OwnForm* form_named(std::string_view slug){
    const auto found = std::find_if(std::begin(OWN), std::end(OWN), [&](const Own& form){ return form.slug == slug; });
    return found == std::end(OWN) ? nullptr : &*found;
}

bool known_type(std::string_view type){
    return std::find(std::begin(TYPES), std::end(TYPES), type) != std::end(TYPES);
}


//
//  The tables
//

std::string check_trainers(Logger&){
    for (const Trainer& trainer : TRAINERS){
        for (StarterChoice starter : STARTERS){
            const std::optional<StoryTrainer> found = story_trainer(trainer.id, starter);
            if (!found || found->team.empty() || found->team.size() > 6){
                return std::format("trainer {}: no team", trainer.id);
            }
            if (found->source != "BDSP" && found->source != "Diamond" && found->source != "BDSP, partly"){
                return std::format("trainer {}: from \"{}\"", trainer.id, found->source);
            }
            for (const FoeMember& foe : found->team){
                if (foe.species.empty() || !known_type(foe.type1) || (!foe.type2.empty() && !known_type(foe.type2))){
                    return std::format("trainer {}: a Pokemon without its types", trainer.id);
                }
                if (foe.level < 2 || foe.level > 100){
                    return std::format("trainer {}: {} at level {}", trainer.id, foe.species, foe.level);
                }
            }
        }
    }
    if (story_trainer(99999, StarterChoice::PIPLUP)){
        return "a trainer that is not in the story";
    }
    return "";
}

std::string check_rival(Logger&){
    //  One of his Pokemon is the starter that is strong against ours.
    constexpr std::string_view GRASS[] = {"turtwig", "grotle", "torterra"};
    constexpr std::string_view FIRE[] = {"chimchar", "monferno", "infernape"};
    constexpr std::string_view WATER[] = {"piplup", "prinplup", "empoleon"};
    const auto has_one = [](const StoryTrainer& trainer, const std::string_view (&line)[3]){
        return std::any_of(trainer.team.begin(), trainer.team.end(), [&](const FoeMember& foe){
            return std::find(std::begin(line), std::end(line), foe.species) != std::end(line);
        });
    };
    for (const Rival& rival : RIVALS){
        for (StarterChoice starter : STARTERS){
            const std::optional<StoryTrainer> by_ours = story_trainer(rival.chimchar, starter);
            const std::optional<StoryTrainer> by_other = story_trainer(rival.piplup, starter);
            if (!by_ours || !by_other || !by_ours->boss || by_ours->team.empty() || by_ours->team.size() != by_other->team.size()){
                return std::format("rival {}: no team", rival.chimchar);
            }
            if (by_ours->team.back().species != by_other->team.back().species){
                return std::format("rival {}: his team depends on the number asked for", rival.chimchar);
            }
            if (has_one(*by_ours, GRASS) != (starter == StarterChoice::PIPLUP) ||
                has_one(*by_ours, FIRE) != (starter == StarterChoice::TURTWIG) ||
                has_one(*by_ours, WATER) != (starter == StarterChoice::CHIMCHAR)){
                return std::format("rival {}: another starter against {}", rival.chimchar, starter_line(starter));
            }
        }
    }
    return "";
}

std::string check_foe_names(Logger&){
    const int first = std::begin(TRAINERS)->id;
    const int second = std::next(std::begin(TRAINERS))->id;
    const std::optional<FoeTeam> one = known_foe_team(std::format("trainer:{}", first));
    const std::optional<FoeTeam> other = known_foe_team(std::format("trainer:{}", second));
    const std::optional<FoeTeam> both = known_foe_team(std::format("trainer:{}+{}", first, second));
    if (!one || !other || !both || both->pokemon.size() != one->pokemon.size() + other->pokemon.size()){
        return "one trainer, or two at once";
    }
    for (const char* name : {"trainer:", "trainer:x", "trainer:99999", "trainer:+", "nobody"}){
        if (known_foe_team(name)){
            return std::string("a team for \"") + name + "\"";
        }
    }
    if (known_foe_team(std::format("trainer:{}+", first)) || known_foe_team(std::format("trainer:{}+99999", first))){
        return "half a team";
    }
    const std::optional<FoeTeam> legendary = known_foe_team("legendary");
    if (!legendary || !legendary->legendary || !legendary->boss || legendary->pokemon.size() != 2){
        return "the legendary Pokemon";
    }
    const std::optional<FoeTeam> early = known_foe_team("roark");
    if (!early || early->members.empty() || !early->pokemon.empty()){
        return "a team of the start of the story";
    }
    return "";
}

std::string check_type_factor(Logger&){
    const auto factor = [](std::string_view attack, std::string_view species){
        return type_factor(attack, foe_species(species).value_or(FoeMember{}));
    };
    const FoeMember levitates{.species = "bronzong", .type1 = "steel", .type2 = "psychic", .immune = "ground"};
    if (factor("ground", "garchomp") != 1 || factor("ice", "garchomp") != 4 || factor("electric", "garchomp") != 0){
        return "Garchomp";
    }
    if (factor("grass", "gastrodon") != 4 || factor("fire", "roserade") != 2 || factor("water", "empoleon") != 0.5){
        return "Gastrodon, Roserade or Empoleon";
    }
    if (type_factor("ground", levitates) != 0 || type_factor("fire", levitates) != 2){
        return "an ability that makes nothing of a type";
    }
    return "";
}

std::string check_own_forms(Logger&){
    const OwnForm* form = own_form("chimchar", 13);
    if (form == nullptr || form->slug != "chimchar"){
        return "Chimchar at level 13";
    }
    form = own_form("chimchar", 14);
    if (form == nullptr || form->slug != "monferno"){
        return "Monferno at level 14";
    }
    form = own_form("piplup", 0);
    if (form == nullptr || form->slug != "piplup"){
        return "a level that is not known yet";
    }
    if (own_form("bidoof", 10) != nullptr){
        return "a line that we do not have";
    }
    //  A Chimchar of level 50 has about 144 with 76 as Infernape.
    const int hp = usual_hp(*own_form("chimchar", 50), 50);
    return hp >= 135 && hp <= 150 ? "" : std::format("Infernape has {} HP at level 50", hp);
}


//
//  Moves
//

std::string check_choose_move(Logger&){
    size_t number = 0;
    for (const ChooseCase& c : CHOOSE_CASES){
        number++;
        const std::optional<StoryTrainer> trainer = story_trainer(c.trainer, StarterChoice::CHIMCHAR);
        if (!trainer){
            return std::format("case {}: no trainer {}", number, c.trainer);
        }
        std::vector<FoeMember> foes;
        for (size_t i = 0; i < trainer->team.size(); i++){
            if ((c.out >> i) & 1){
                foes.push_back(trainer->team[i]);
            }
        }
        std::vector<StoryMoveSlot> slots;
        for (size_t i = 0; i < 4; i++){
            slots.push_back({.slug = std::string(c.moves[i]), .pp = c.pp[i]});
        }
        const size_t best = choose_move(slots, form_named(c.own), foes, static_cast<BattleWeight>(c.weight));
        if (best != static_cast<size_t>(c.best)){
            return std::format("case {} ({} against {}): move {}, not {}", number, c.own, trainer->name, best, c.best);
        }
    }
    return "";
}

std::string check_bad_moves(Logger&){
    const OwnForm* infernape = own_form("chimchar", 50);
    const std::vector<FoeMember> foes{foe_species("bibarel").value_or(FoeMember{})};
    //  Never one that does nothing, that takes two turns or that costs us our Pokemon.
    for (const char* bad : {"leer", "taunt", "slack-off", "stealth-rock", "solar-beam", "giga-impact", "dig", "fling"}){
        const StoryMove* move = story_move(bad);
        if (move == nullptr){
            return std::string(bad) + " is not in the table";
        }
        const std::vector<StoryMoveSlot> slots{{bad, 30}, {"scratch", 1}, {bad, 30}, {bad, 30}};
        if (move->worth >= story_move("scratch")->worth && choose_move(slots, infernape, foes, BattleWeight::BOSS) != 2){
            return std::string(bad) + " instead of an attack";
        }
    }
    const std::vector<StoryMoveSlot> status{{"leer", 30}, {"taunt", 20}, {"slack-off", 10}, {"scratch", 1}};
    if (choose_move(status, infernape, foes, BattleWeight::ALONE) != 4){
        return "a move that does no damage";
    }
    //  One whose name was not read comes after the attacks, but before those without PP.
    if (choose_move({{"", 10}, {"scratch", 5}}, infernape, foes, BattleWeight::ALONE) != 2){
        return "an unread name before an attack";
    }
    if (choose_move({{"scratch", 0}, {"", 5}}, infernape, foes, BattleWeight::ALONE) != 2){
        return "a move without PP";
    }
    if (attack_uses({{"leer", 30}, {"scratch", 5}, {"flamethrower", 3}}) != 8 || attack_uses({{"", 30}, {"scratch", 5}}) != -1){
        return "how often we can still attack";
    }
    return "";
}

std::string check_forget(Logger&){
    size_t number = 0;
    for (const ForgetCase& c : FORGET_CASES){
        number++;
        const std::optional<size_t> forgets = move_to_forget(c.line, {std::begin(c.moves), std::end(c.moves)}, c.next);
        if ((forgets ? static_cast<int>(*forgets) + 1 : 0) != c.forgets){
            return std::format("case {} ({}, {}): {}, not {}", number, c.line, c.next, forgets ? *forgets + 1 : 0, c.forgets);
        }
    }
    return "";
}

std::string check_learning(Logger&){
    StoryBattler battler = battler_at("04.01", StarterChoice::CHIMCHAR, {"mach-punch", "flame-wheel", "taunt", "acrobatics"});
    const std::set<std::string> infernape{"infernape"};
    if (learning_choice(battler, infernape, "flamethrower") != std::optional<size_t>(2)){
        return "Flamethrower over Taunt";
    }
    //  Another Pokemon asks, the name or our moves did not read, or it knows the move.
    if (learning_choice(battler, {"bibarel"}, "flamethrower") || learning_choice(battler, {}, "flamethrower")){
        return "someone else's question";
    }
    if (learning_choice(battler, infernape, "") || learning_choice(battler, infernape, "mach-punch")){
        return "a move that was not read, or that it has";
    }
    battler.learned.insert("flamethrower");
    if (learning_choice(battler, infernape, "flamethrower")){
        return "the same question twice";
    }
    battler.learned.clear();
    battler.moves.clear();
    if (learning_choice(battler, infernape, "flamethrower")){
        return "without our four moves read";
    }
    //  Once Dialga leads, the starter keeps its moves.
    battler = battler_at("08.06", StarterChoice::CHIMCHAR, {"dragon-claw", "slash", "ancient-power", "metal-claw"});
    if (learning_choice(battler, infernape, "flamethrower")){
        return "the starter's question with a legendary lead";
    }
    battler.leader = "dialga";
    if (!learning_choice(battler, {"dialga"}, "flash-cannon")){
        return "Dialga's Flash Cannon";
    }
    //  The starter goes on learning behind the one that was caught for Gardenia.
    battler = battler_at("02.04", StarterChoice::TURTWIG, {"growl", "tackle", "tail-whip", "ember"});
    battler.recruit_leads = true;
    battler.starter_moves = {"tackle", "withdraw", "leafage", "razor-leaf"};
    if (battler.line() != "ponyta" || learning_choice(battler, {"grotle"}, "bite") != std::optional<size_t>(1)){
        return "Grotle's Bite behind Ponyta";
    }
    if (!learning_choice(battler, {"ponyta"}, "flame-wheel") || learning_choice(battler, {"bibarel"}, "bite")){
        return "Ponyta's Flame Wheel";
    }
    battler.starter_moves.clear();
    if (learning_choice(battler, {"grotle"}, "bite")){
        return "without the starter's four moves read";
    }
    return "";
}

//  Who is where after the changes, with our party as letters.
std::string rearranged(std::string party, const std::vector<PartySwap>& swaps){
    for (const PartySwap& swap : swaps){
        std::swap(party.at(swap.place - 1), party.at(swap.with - 1));
    }
    return party;
}
std::string check_party(Logger&){
    //  Starter, Bibarel, Ponyta; and with the legendary Pokemon.
    if (rearranged("SBP", last_goes_first(3)) != "PSB" || rearranged("PSB", order_after("02.04", StarterChoice::PIPLUP)) != "SPB"){
        return "Ponyta for Gardenia and back";
    }
    if (rearranged("SPBL", order_after("08.04", StarterChoice::TURTWIG)) != "LSPB"){
        return "the legendary Pokemon before four";
    }
    if (rearranged("SBL", order_after("08.04", StarterChoice::CHIMCHAR)) != "LSB"){
        return "the legendary Pokemon before three";
    }
    if (!order_after("02.04", StarterChoice::CHIMCHAR).empty() || !order_after("03.01", StarterChoice::TURTWIG).empty()){
        return "a change that is not needed";
    }
    if (!recruit_at("02.04", StarterChoice::CHIMCHAR).empty() || recruit_at("02.04", StarterChoice::TURTWIG) != "ponyta"){
        return "who needs Ponyta";
    }
    for (const Recruit& recruit : RECRUITS){
        for (StarterChoice starter : STARTERS){
            const std::string_view line = recruit_at(recruit.checkpoint, starter);
            if (!line.empty() && (own_form(line, 1) == nullptr || !foe_species(line) || !train_level(recruit.checkpoint, starter))){
                return std::string(recruit.checkpoint) + ": no form, or no training";
            }
        }
    }

    //  A new try has the team of the save, and nothing of what the lost one learned.
    StoryBattler saved = battler_at("02.04", StarterChoice::TURTWIG, {"ember", "tackle", "growl", "tail-whip"});
    saved.recruit_leads = true;
    saved.starter_moves = {"tackle", "withdraw", "leafage", "razor-leaf"};
    saved.level = 19;
    saved.learned.insert("bite");
    const StoryBattler again = battler_from_save(saved, StarterChoice::TURTWIG, "02.04");
    if (!again.recruit_leads || again.moves != saved.moves || again.starter_moves != saved.starter_moves){
        return "a new try without the team";
    }
    return again.level == 0 && again.learned.empty() ? "" : "a new try with the level of the lost one";
}

std::string check_boosts(Logger&){
    for (const Boosts& boosts : BOOSTS){
        for (StarterChoice starter : STARTERS){
            //  Each of them was bought at the last visit to the store.
            std::string_view store;
            for (const ItemNeed& need : ITEM_NEEDS){
                store = need.checkpoint <= boosts.checkpoint && need.item != "poke-ball" ? std::max(store, need.checkpoint) : store;
            }
            for (std::string_view item : battle_boosts(boosts.checkpoint, starter)){
                if (item_need(store, item, starter).value_or(0) <= 0){
                    return std::format("{}: nobody buys {} at {}", boosts.checkpoint, item, store);
                }
            }
        }
    }
    const std::vector<std::string_view> league = battler_at("09.04", StarterChoice::TURTWIG).boosts();
    if (league.empty() || std::find(league.begin(), league.end(), "x-attack") != league.end()){
        return "the legendary Pokemon attacks from its special side";
    }
    return battle_boosts("02.02", StarterChoice::PIPLUP).empty() ? "" : "battle items before there is a store";
}

std::string check_teaching(Logger&){
    const std::vector<std::string> early{"power-up-punch", "flame-wheel", "taunt", "mach-punch"};
    if (plan_teaching(battler_at("01.11", StarterChoice::CHIMCHAR, early), {})){
        return "before Floaroma Town";
    }
    if (plan_teaching(battler_at("04.01", StarterChoice::CHIMCHAR), {})){
        return "without our four moves read";
    }
    std::optional<TeachPlan> plan = plan_teaching(battler_at("04.01", StarterChoice::CHIMCHAR, early), {"grass-knot"});
    if (!plan || plan->item != "tm35" || plan->move != "flamethrower" || plan->forget != 2){
        return "Flamethrower for Infernape";
    }
    plan = plan_teaching(battler_at("04.01", StarterChoice::PIPLUP, {"peck", "growl", "charm", "bubble-beam"}), {"grass-knot"});
    if (plan){
        return "Flamethrower for Prinplup";
    }
    if (plan_teaching(battler_at("08.06", StarterChoice::PIPLUP, {"slash", "ancient-power", "dragon-claw", "metal-claw"}), {})){
        return "a legendary Pokemon that we do not know";
    }
    //  Dialga gets what it can use, one at a time, and then nothing more.
    StoryBattler dialga = battler_at("08.06", StarterChoice::PIPLUP, {"slash", "ancient-power", "dragon-claw", "metal-claw"});
    dialga.leader = "dialga";
    std::set<std::string> tried;
    while (const std::optional<TeachPlan> next = plan_teaching(dialga, tried)){
        if (tried.size() > 4){
            return "no end of the teaching";
        }
        tried.insert(std::string(next->move));
        dialga.moves[next->forget] = std::string(next->move);
    }
    if (tried != std::set<std::string>{"ice-beam", "thunderbolt"}){
        return std::format("Dialga learned {} moves", tried.size());
    }
    return "";
}


//
//  Medicine, levels and training
//

std::string check_care(Logger&){
    size_t number = 0;
    for (const CareCase& c : CARE_CASES){
        number++;
        BattleCare care;
        std::string does;
        for (size_t turn = 1; turn <= std::size(c.hp); turn++){
            const double part = c.hp[turn - 1] / 100.;
            if (care.wants_medicine(part, turn)){
                care.healed(part, turn);
                does += 'h';
            }else{
                does += care.wants_boost(part) ? 'b' : '.';
            }
        }
        if (does != c.does){
            return std::format("case {}: {}, not {}", number, does, c.does);
        }
    }
    const auto first = [](int missing){ return medicine_for(missing).front(); };
    if (first(15) != "potion" || first(55) != "super-potion" || first(110) != "hyper-potion" || first(170) != "max-potion"){
        return "the medicine for what is missing";
    }
    if (medicine_for(140)[1] != "full-restore" || medicine_for(140)[2] != "hyper-potion" || medicine_for(140).size() != 5){
        return "what comes after it";
    }
    return "";
}

std::string check_levels(Logger&){
    StoryBattler battler;
    for (const auto& [read, level] : std::vector<std::pair<int, int>>{
        {0, 0}, {23, 23}, {24, 24}, {27, 27},       //  Three levels at once at most.
        {77, 27}, {2, 27}, {28, 28},                //  Misread.
        {101, 28}, {-1, 28},
        {41, 28}, {41, 28}, {42, 42},               //  It was us who had it wrong.
        {35, 42}, {60, 42}, {35, 42}, {35, 42}, {35, 35},
    }){
        battler.saw_level(read);
        if (battler.level != level){
            return std::format("after reading {}: level {}, not {}", read, battler.level, level);
        }
    }
    battler.saw_moves({"scratch", "", "ember", "taunt"});
    if (!battler.moves.empty()){
        return "moves with one unread";
    }
    battler.saw_moves({"scratch", "leer", "ember", "taunt"});
    return battler.moves.size() == 4 ? "" : "the four moves";
}

std::string check_training(Logger&){
    StoryBattler battler;
    TrainWatch watch(20);
    if (watch.next(battler) != TrainNext::BATTLE){
        return "the first battle";
    }
    //  Healthy, then hurt, then out of attacks.
    battler.level = 18;
    battler.hp = 0.9;
    battler.attacks_left = 40;
    watch.fought(false);
    if (watch.next(battler) != TrainNext::BATTLE){
        return "a healthy lead";
    }
    battler.hp = 0.3;
    if (watch.next(battler) != TrainNext::HEAL){
        return "a hurt lead";
    }
    watch.healed();
    if (watch.next(battler) != TrainNext::BATTLE){
        return "straight from the nurse";
    }
    battler.hp = 1;
    battler.attacks_left = 5;
    watch.fought(false);
    if (watch.next(battler) != TrainNext::HEAL){
        return "a lead without attacks";
    }
    watch.healed();
    battler.level = 20;
    if (watch.next(battler) != TrainNext::DONE){
        return "the level reached";
    }

    //  Fainting: to the nurse, and not for ever.
    battler.level = 18;
    battler.attacks_left = 40;
    TrainWatch weak(20);
    size_t trips = 0;
    for (TrainNext next = weak.next(battler); next != TrainNext::GIVE_UP; next = weak.next(battler)){
        if (next == TrainNext::HEAL){
            weak.healed();
            trips++;
        }else{
            weak.fought(true);
        }
        if (trips > 100){
            return "no end of the fainting";
        }
    }
    if (trips < 2){
        return "gave up at the first faint";
    }

    //  A level that never reads, and one that does not go up.
    const auto battles_until = [](const StoryBattler& lead){
        TrainWatch other(20);
        size_t battles = 0;
        for (TrainNext next = other.next(lead); next != TrainNext::GIVE_UP && battles < 1000; next = other.next(lead)){
            if (next == TrainNext::HEAL){
                other.healed();
            }else{
                other.fought(false);
                battles++;
            }
        }
        return battles;
    };
    if (const size_t battles = battles_until(StoryBattler{}); battles > 20){
        return std::format("{} battles without a level", battles);
    }
    if (const size_t battles = battles_until(battler); battles < 60 || battles > 200){
        return std::format("{} battles at the same level", battles);
    }
    return "";
}

std::string check_plan_levels(Logger&){
    for (const TrainLevel& train : TRAIN_LEVELS){
        for (StarterChoice starter : STARTERS){
            const std::optional<int> level = train_level(train.checkpoint, starter);
            if (!level || *level < 0 || *level > 100){
                return std::string(train.checkpoint) + ": no level";
            }
        }
    }
    if (train_level("00.01", StarterChoice::PIPLUP)){
        return "a level before the journey";
    }
    //  The plans train to the highest level of the three starters.
    for (const StoryCheckpoint& row : story_checkpoints()){
        for (const BdspStep& step : row.steps){
            const TrainStepArgs* args = std::get_if<TrainStepArgs>(&step.args);
            if (args == nullptr || args->level == 0){
                continue;
            }
            int highest = 0;
            for (StarterChoice starter : STARTERS){
                highest = std::max(highest, train_level(row.id, starter).value_or(0));
            }
            if (args->level != highest){
                return std::format("{}: the plan trains to level {}, the table to {}", row.id, args->level, highest);
            }
        }
    }
    return "";
}

std::string check_shopping(Logger&){
    const std::vector<Pokemon::StoryItem> list{{"poke-ball", 6}, {"super-potion", 5}, {"x-speed", 9}, {"x-defense", 9}, {"tm35", 1}};
    const auto bought = [&](std::string checkpoint, StarterChoice starter){
        std::string ret;
        for (const Pokemon::StoryItem& item : shopping_for(battler_at(std::move(checkpoint), starter), list)){
            ret += std::format("{} {}, ", item.quantity, item.item);
        }
        return ret;
    };
    //  The Balls are for who catches one, and what the table does not name is for everyone.
    for (const auto& [checkpoint, starter, wanted] : std::vector<std::tuple<std::string, StarterChoice, std::string>>{
        {"02.04", StarterChoice::PIPLUP, "6 poke-ball, 5 super-potion, 9 x-speed, 9 x-defense, "},
        {"02.04", StarterChoice::CHIMCHAR, "5 super-potion, 9 x-speed, 9 x-defense, 1 tm35, "},
        {"03.06", StarterChoice::TURTWIG, "6 poke-ball, 5 super-potion, "},
        {"03.06", StarterChoice::CHIMCHAR, "6 poke-ball, 5 super-potion, 2 x-defense, 1 tm35, "},
        {"03.06", StarterChoice::PIPLUP, "6 poke-ball, 5 super-potion, 1 x-speed, "},
    }){
        if (const std::string got = bought(checkpoint, starter); got != wanted){
            return std::format("{} at {} buys {}", starter_line(starter), checkpoint, got);
        }
    }
    for (const auto& [text, slug] : std::vector<std::pair<std::string, std::string>>{
        {"TM35 Flamethrower", "tm35"}, {"CT35", "tm35"}, {"TM035", "tm35"}, {"TM100", "tm100"}, {"\xE3\x82\x8F\xE3\x81\x96\xE3\x83\x9E\xE3\x82\xB7\xE3\x83\xB3""13", "tm13"},
        {"35", ""}, {"TM3", ""}, {"Potion", ""},
    }){
        if (tm_slug(text) != slug){
            return text + " is \"" + tm_slug(text) + "\"";
        }
    }
    return "";
}


//
//  The plate of our own Pokemon
//

//  A picture that is in the test resources already.
class Test_OwnPlate : public UnitTest{
public:
    Test_OwnPlate()
        : UnitTest("PokemonBDSP::AutoStory - Teams: our own plate in a battle")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const std::string path = UNIT_TEST_RESOURCE_PATH() + "PokemonBDSP/MenuDetector/NotMenu_Battle.png";
        if (!Filesystem::is_regular_file(path)){
            return UnitTestResult(UnitTestResult::SKIPPED, "Screenshot not found: " + path);
        }
        if (!OCR::tesseract_language_available(Language::English)){
            return UnitTestResult(UnitTestResult::SKIPPED, "The English data of Tesseract is not there.");
        }
        const ImageRGB32 screen(path);
        const StoryLanguageOnThisThread english(Language::English);
        const OwnPlate plate = read_own_plate(logger, screen);
        if (plate.species != "infernape" || plate.level != 100){
            return std::format("read \"{}\" at level {}", plate.species, plate.level);
        }
        const StoryBattler battler = battler_at("06.01", StarterChoice::CHIMCHAR);
        const OwnForm* form = form_in_battle(battler, plate);
        if (form == nullptr || form->slug != "infernape"){
            return std::string("the plate's Pokemon is not ours");
        }
        if (form_in_battle(battler, {.species = "bibarel", .level = 30}) != nullptr){
            return std::string("Bibarel taken for one of the lead's line");
        }
        form = form_in_battle(battler, {.species = "", .level = 30});
        if (form == nullptr || form->slug != "monferno"){
            return std::string("a plate without a name");
        }
        return true;
    }
};

}


void add_tests_AutoStory_Teams(UnitTestDatabase& database){
    database.add<Test_Teams>("every trainer's team", check_trainers);
    database.add<Test_Teams>("Barry's team by our starter", check_rival);
    database.add<Test_Teams>("the names of the foes in the plans", check_foe_names);
    database.add<Test_Teams>("what a type does", check_type_factor);
    database.add<Test_Teams>("our own Pokemon by level", check_own_forms);
    database.add<Test_Teams>("the move, as in the simulation", check_choose_move);
    database.add<Test_Teams>("moves that are no attack", check_bad_moves);
    database.add<Test_Teams>("the move to forget, as in the simulation", check_forget);
    database.add<Test_Teams>("whether to learn a move", check_learning);
    database.add<Test_Teams>("the order of the party", check_party);
    database.add<Test_Teams>("the battle items and where they are bought", check_boosts);
    database.add<Test_Teams>("which TM to teach", check_teaching);
    database.add<Test_Teams>("medicine and battle items, as in the simulation", check_care);
    database.add<Test_Teams>("the lead's level as it is read", check_levels);
    database.add<Test_Teams>("when training ends", check_training);
    database.add<Test_Teams>("the plans' training levels", check_plan_levels);
    database.add<Test_Teams>("what our starter needs from a store", check_shopping);
    database.add<Test_OwnPlate>();
}



}
}
}
