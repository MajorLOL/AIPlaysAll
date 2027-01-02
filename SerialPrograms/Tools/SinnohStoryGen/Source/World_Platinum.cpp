/*  Sinnoh Story Generator: what the games on the DS do in another way than the remakes
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The party that knows the field moves, the money, and the script commands
 *  that do something else there, or that only Platinum has. Written down from
 *  pret/pokeplatinum's source, and compared with pret/pokediamond for Diamond
 *  and Pearl; a command that is not here at all throws.
 *
 */

#include "World.h"
#include "Decomp_Platinum.h"
#include "ScriptTable.h"
#include "Tiles.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


//  The numbers that the engine has from Diamond.
void World::check_platinum_numbers() const{
    struct Number{
        const char* name;
        int value;
    };
    static const Number NUMBERS[] = {
        {"HIDDEN_ITEM_FLAGS_START", HIDDEN_ITEM_FLAGS},
        {"TRAINER_DEFEATED_FLAGS_START", TRAINER_FLAGS},
        {"MAP_LOCAL_FLAGS_START", 1},
        {"MAP_LOCAL_FLAGS_END", 64},
        {"VARS_START", 0x4000},
        {"MAP_LOCAL_VARS_START", 0x4000},
        {"MAP_LOCAL_VARS_END", 0x401F},
        {"SCRIPT_ID_OFFSET_SINGLE_BATTLES", 3000},
        {"SCRIPT_ID_OFFSET_DOUBLE_BATTLES", 5000},
        {"SCRIPT_ID_OFFSET_HIDDEN_ITEMS", 8000},
        {"SCRIPT_ID_OFFSET_SAFARI_GAME", 8800},
        {"SCRIPT_ID_OFFSET_INIT_NEW_GAME", 9600},
        {"SCRIPT_ID_OFFSET_FIELD_MOVES", 10000},
        {"MOVE_CUT", 15}, {"MOVE_SURF", 57}, {"MOVE_STRENGTH", 70}, {"MOVE_WATERFALL", 127}, {"MOVE_FLASH", 148},
        {"MOVE_ROCK_SMASH", 249}, {"MOVE_ROCK_CLIMB", 431}, {"MOVE_DEFOG", 432},
        {"SPECIES_TURTWIG", 387}, {"SPECIES_CHIMCHAR", 390}, {"SPECIES_PIPLUP", 393},
    };
    for (const Number& item : NUMBERS){
        const int real = m_decomp->platinum()->constant(item.name);
        if (real != item.value){
            throw WorldError(std::string(item.name) + " is " + std::to_string(real) + ", not " + std::to_string(item.value));
        }
    }
}


//  The party and the money.

void World::join_party(int species){
    if (m_party.size() >= 6){
        throw WorldError(where() + ": the party is full");
    }
    PartyMon add;
    add.species = species;
    m_party.emplace_back(add);
    m_party_size = static_cast<int>(m_party.size());
    m_species.insert(species);
}
void World::set_species(size_t slot, int species){
    m_party.at(slot).species = species;
    m_species.insert(species);
}
void World::learn_move(size_t slot, int move){
    PartyMon& mon = m_party.at(slot);
    mon.moves.insert(move);
    if (mon.moves.size() > 4){
        throw WorldError(where() + ": a fifth move that cannot be forgotten");
    }
}
int World::knows_move(int move) const{
    for (size_t i = 0; i < m_party.size(); i++){
        if (m_party[i].moves.count(move) != 0){
            return static_cast<int>(i);
        }
    }
    return -1;
}

void World::spend(int money){
    if (money > m_money){
        throw WorldError(where() + ": " + std::to_string(money) + " to pay, but only " + std::to_string(m_money) + " are certain");
    }
    m_money -= money;
}

int World::price(int item) const{
    return m_decomp->facts()->price(item);
}
void World::take_item(int item, int count){
    if (item_count(item) < count){
        throw WorldError(where() + ": not enough of " + m_decomp->names().item(item));
    }
    m_items[item] -= count;
}

//  Who may use it, and where: item_use_functions.c.
void World::bicycle(bool on){
    if (item_count(m_decomp->facts()->constant("ITEM_BICYCLE")) == 0){
        throw WorldError(where() + ": no Bicycle");
    }
    const int tile = behaviour(m_place.x, m_place.z);
    const bool forced = m_forced_bike || flag(m_decomp->facts()->constant("FLAG_FORCE_BIKING_IN_GATE"));
    if (m_bike == on || m_partner || m_place.surf || !map().bike || forced || tile == Tiles::VERY_TALL_GRASS || Tiles::is_mud(tile)){
        throw WorldError(where() + ": cannot get " + (on ? "on" : "off") + " the Bicycle here");
    }
    m_bike = on;
    happened(Happening::Bicycle, 0, on ? 1 : 0);
}

//  Level of the last Pokemon x 4 x a number of the class (battle_script.c).
int World::prize_of(int trainer) const{
    const std::vector<Trainer>& trainers = m_decomp->trainers();
    if (trainer <= 0 || static_cast<size_t>(trainer) >= trainers.size()){
        return 0;
    }
    const Trainer& data = trainers[static_cast<size_t>(trainer)];
    return data.party.empty() ? 0 : data.party.back().level * 4 * m_decomp->facts()->prize_factor(data.trainer_class);
}
void World::earn_prize(const Battle& battle, bool certain){
    if (!certain){
        return;
    }
    const bool twice = battle.partner == 0 && battle.second == battle.trainer;
    m_money += prize_of(battle.trainer) * (twice ? 2 : 1);
    //  Two trainers against one player are one double battle: the game pays
    //  each with its own rule, and here only what is sure.
    if (battle.second != 0 && !twice){
        m_money += prize_of(battle.second);
    }
}


std::vector<std::pair<int, int>> World::beat(int local_id){
    const Object* target = find_object(local_id);
    const int trainer = target == nullptr ? 0 : trainer_of(*target);
    const std::string who = "trainer " + std::to_string(trainer) + ", object " + std::to_string(local_id);
    if (trainer == 0){
        throw WorldError(where() + ": no trainer with number " + std::to_string(local_id));
    }
    if (trainer_beaten(trainer)){
        throw WorldError(where() + ": " + who + " is beaten already");
    }
    const size_t battles = m_battles.size();
    Goal goal;
    goal.text = who;
    goal.object = local_id;
    goal.here = [&](const Place& place){
        const Object* now = find_object(local_id);
        return trainer_beaten(trainer) || (now != nullptr && std::abs(place.x - now->x) + std::abs(place.z - now->z) == 1);
    };
    if (!walk(goal)){
        throw WorldError(where() + ": led away from " + who);
    }
    if (!trainer_beaten(trainer)){
        talk_to(local_id);
    }
    if (!trainer_beaten(trainer)){
        throw WorldError(where() + ": no battle with " + who);
    }
    std::vector<std::pair<int, int>> ret{{local_id, trainer}};
    for (size_t i = battles; i < m_battles.size(); i++){
        const Battle& battle = m_battles[i];
        if (battle.trainer != trainer && battle.second != trainer){
            continue;
        }
        //  Another one saw the player at the same moment.
        const int other = battle.trainer == trainer ? battle.second : battle.trainer;
        for (const Object& object : m_objects){
            if (other != 0 && other != trainer && trainer_of(object) == other){
                ret.emplace_back(object.event.id, other);
                break;
            }
        }
    }
    settle(trainer);
    return ret;
}
void World::settle(int trainer){
    for (std::vector<Battle>* list : {&m_battles, &m_journal.battles}){
        for (size_t i = list->size(); i-- > 0;){
            Battle& battle = (*list)[i];
            if (battle.trainer != trainer && battle.second != trainer){
                continue;
            }
            if (!battle.certain && !battle.settled){
                battle.settled = true;
                if (list == &m_battles){
                    earn_prize(battle, true);
                }
            }
            break;
        }
    }
}


//  The script of a hidden item asks what lies there: the game fills that in.
void World::start_hidden_item(int script){
    const std::map<int, HiddenItem>& items = m_decomp->facts()->hidden_items();
    if (script < 8000 || script >= 8800){
        return;
    }
    auto item = items.find(script - 8000);
    if (item == items.end()){
        throw WorldError(where() + ": no hidden item " + std::to_string(script));
    }
    m_vars[0x8000] = item->second.item;
    m_vars[0x8001] = item->second.count;
    m_vars[0x8002] = HIDDEN_ITEM_FLAGS + item->first;
}


//  A menu of lines: the answer is the number that the chosen line stands for.
void World::show_list(int destination, Happening::Menu kind){
    const std::vector<int> lines = m_menu;
    show_menu(destination);
    Happening& question = m_happenings.back();
    question.menu = kind;
    question.line = -1;
    for (size_t i = 0; i < lines.size(); i++){
        if (lines[i] == question.count && question.line < 0){
            question.line = static_cast<int>(i);
        }
    }
    if (question.line < 0 && question.count != 0xfffe && question.count != -2){
        throw WorldError(where() + ": the menu has no line " + std::to_string(question.count));
    }
}


std::map<std::pair<int, int>, std::pair<Footstep, Footstep>> World::wild_rows(int length) const{
    std::set<std::pair<int, int>> bad;
    auto around = [&](int x, int z, int range_x, int range_z){
        for (int dz = -range_z; dz <= range_z; dz++){
            for (int dx = -range_x; dx <= range_x; dx++){
                bad.emplace(x + dx, z + dz);
            }
        }
    };
    for (const Object& object : m_objects){
        //  Where someone can walk to.
        around(object.x, object.z, std::max(object.event.range_x, 0), std::max(object.event.range_z, 0));
        const int trainer = trainer_of(object);
        if (object.event.trainer_type >= 1 && object.event.trainer_type <= 8 && trainer != 0 && !trainer_beaten(trainer)){
            for (const std::pair<int, int>& tile : sight_of(object)){
                bad.insert(tile);
            }
        }
    }
    for (const CoordEvent& event : m_events.triggers){
        for (int z = event.z; z < event.z + event.length; z++){
            for (int x = event.x; x < event.x + event.width; x++){
                bad.emplace(x, z);
            }
        }
    }
    for (const WarpEvent& warp : m_events.warps){
        bad.emplace(warp.x, warp.z);
    }
    auto good = [&](int x, int z){
        const int tile = behaviour(x, z);
        return
            header_at(x, z) == m_map && !blocked_tile(x, z) && Tiles::has_encounters(tile) && !Tiles::is_surfable(tile) &&
            !Tiles::is_bridge(tile) && bad.count({x, z}) == 0;
    };
    auto level = [&](int x, int z, int other_x, int other_z){
        int32_t a = 0;
        int32_t b = 0;
        return height(x, z, 0, a) && height(other_x, other_z, a, b) && a == b;
    };
    std::map<std::pair<int, int>, std::pair<Footstep, Footstep>> ret;
    const Matrix& matrix = m_decomp->matrix(m_matrix);
    for (int z = 0; z < matrix.height * CELL_TILES; z++){
        for (int x = 0; x < matrix.width * CELL_TILES; x++){
            if (matrix.has_headers && header_at(x, z) != m_map){
                x += CELL_TILES - 1 - x % CELL_TILES;
                continue;
            }
            for (int d = 0; d < 2; d++){
                const int dx = d == 0 ? 1 : 0;
                const int dz = d == 0 ? 0 : 1;
                if (!good(x, z) || (good(x - dx, z - dz) && level(x, z, x - dx, z - dz))){
                    continue;   //  Not the start of a row
                }
                int count = 1;
                while (good(x + dx * count, z + dz * count) && level(x, z, x + dx * count, z + dz * count)){
                    count++;
                }
                if (count < length){
                    continue;
                }
                for (int i = 0; i < count; i++){
                    //  Not farther than a few tiles from where the player starts.
                    const int first = std::max(0, i - length);
                    const int last = std::min(count - 1, first + length);
                    ret.emplace(
                        std::make_pair(x + dx * i, z + dz * i),
                        std::make_pair(
                            Footstep{m_map, x + dx * first, z + dz * first}, Footstep{m_map, x + dx * last, z + dz * last}
                        )
                    );
                }
            }
        }
    }
    return ret;
}


bool World::command_ds(const Instruction& instruction){
    const std::vector<int64_t>& args = instruction.args;
    auto in = [&](size_t index){ return value(args[index]); };
    auto out = [&](size_t index, int result){ set_var(static_cast<int>(args[index]), result); };

    switch (instruction.opcode){
    //  Only shows, plays or counts. (Diamond has no command with such a number.)
    case PtOp::BufferTrainerName: case PtOp::BufferValuePaddingDigits: case PtOp::BufferTypeName: case PtOp::BufferStatName:
    case PtOp::IncrementTrainerScore: case PtOp::SaveTVSegmentPokemonStorageBulletin: case PtOp::SetPlayerVolume:
    case PtOp::AddToGameRecord: case PtOp::AddToGameRecordBigValue: case PtOp::SetMenuXOriginSide: case PtOp::SetMenuYOriginSide:
    case PtOp::BufferItemNameWithArticle: case PtOp::BufferItemNamePlural: case PtOp::BufferUndergroundGoodsNameWithArticle:
    case PtOp::BufferUndergroundTrapNameWithArticle: case PtOp::BufferUndergroundItemNameWithArticle:
    case PtOp::BufferSpeciesNameWithArticle: case PtOp::BufferPlayerCounterpartStarterSpeciesNameWithArticle:
    case PtOp::BufferAccessoryNameWithArticle: case PtOp::BufferTrainerClassNameWithArticle: case PtOp::BufferBallSealNamePlural:
    case PtOp::CapitalizeFirstLetter: case PtOp::BufferFloorNumber: case PtOp::AddCameraOverrideObject: case PtOp::RemoveCameraOverrideObject:
    case Op::SetCyclingBGM: case Op::WaitABPadPress: case PtOp::StartLibraryTV: case PtOp::SetFieldScene: case PtOp::SetScenePlayBGMMusicBox:
    //  People drawn higher for a while, a sound, a film.
    case PtOp::ScrCmd_32D: case PtOp::ScrCmd_32E: case PtOp::ScrCmd_331: case PtOp::ScrCmd_332: case PtOp::ScrCmd_2CD: case PtOp::ScrCmd_2FB:
        return true;

    //  What the player sees of a question, for the runner.
    case Op::ShowMenu: case Op::ShowMenuMultiColumn: show_list(m_menu_var, Happening::Lines); return true;
    case Op::ShowListMenu: show_list(m_menu_var, Happening::List); return true;
    case PtOp::ShowListMenuSetWidth: show_list(m_menu_var, Happening::List); return true;

    //  The player always wins (1 in the scripts).
    case PtOp::GetBattleResult: out(0, 1); return true;

    case Op::PlayBoatCutscene:
        change_map(in(2), in(3), in(4), static_cast<Dir>(in(1) & 3), true);
        return true;

    case Op::PokeMartCommon:
    case Op::PokeMartSpecialties:{
        const GameFacts& facts = *m_decomp->facts();
        const std::vector<int> stock = instruction.opcode == Op::PokeMartCommon ? facts.shop(badges()) : facts.special_shop(in(0));
        for (const std::pair<int, int>& wish : m_wanted){
            if (std::find(stock.begin(), stock.end(), wish.first) == stock.end()){
                not_modelled(instruction, "this shop does not sell " + m_decomp->names().item(wish.first));
            }
            spend(price(wish.first) * wish.second);
            m_items[wish.first] += wish.second;
        }
        m_wanted.clear();
        happened(Happening::Shop);
        return true;
    }

    //  The party.
    case Op::GivePokemon:
        join_party(in(0));
        note(m_decomp->names().species_name(in(0)) + " " + std::to_string(in(1)) + " joins the party");
        out(3, 1);
        return true;
    case Op::GiveEgg:
        join_party(in(0));
        m_party.back().egg = true;
        note("an egg of " + m_decomp->names().species_name(in(0)));
        happened(Happening::Egg, in(0));
        return true;
    case Op::GetPartyMonSpecies:
        out(1, static_cast<size_t>(in(0)) < m_party.size() ? m_party[static_cast<size_t>(in(0))].species : 0);
        return true;
    case Op::FindPartySlotWithMove:{
        const int slot = knows_move(in(1));
        out(0, slot < 0 ? 6 : slot);
        return true;
    }

    case Op::StartChooseStarterScene:
        happened(Happening::Starter, m_starter);
        return true;
    case Op::SaveChosenStarter:
        //  Another command gives it.
        note("the starter: " + m_decomp->names().species_name(m_starter));
        return true;

    case Op::GetGameVersion: out(0, m_decomp->facts()->version()); return true;

    //  The first battle is the rival's in Platinum, with his number alone. The
    //  story goes on when it is lost, so its money is not certain. In Diamond and
    //  Pearl it is a wild Starly, and that one may be lost too.
    case Op::StartFirstBattle:{
        if (!is_platinum()){
            wild_battle("first", in(0), in(1));
            return true;
        }
        const int before = m_money;
        trainer_battle(in(0), 0, 0);
        m_money = before;
        return true;
    }

    //  Not the same each time: some scripts ask until they get another number.
    case Op::GetRandom:
        m_random++;
        out(0, m_random % std::max(in(1), 1));
        return true;

    //  Of an event outside of the story.
    case PtOp::CheckPartyHasFatefulEncounterRegigigas: out(0, 0); return true;

    //  There is no gift from outside.
    case Op::MysteryGiftGive:
        if (args[0] == 1){
            out(1, 0);
        }else if (args[0] != 0 && args[0] != 7){
            not_modelled(instruction, "a gift");
        }
        return true;

    case PtOp::SetSpeciesSeen: m_seen_species.insert(in(0)); return true;
    case PtOp::GetItemQuantity: out(1, item_count(in(0))); return true;

    default:
        return is_platinum() && command_platinum_room(instruction);
    }
}


}
}
