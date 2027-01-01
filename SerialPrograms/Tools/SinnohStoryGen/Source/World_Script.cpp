/*  Sinnoh Story Generator: the scripts, carried out
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  What every command does is written down from pret/pokeplatinum's source.
 *  The ones that only show or play something are listed as such; one that is
 *  not here at all throws.
 *
 */

#include "World.h"
#include "Decomp_Platinum.h"
#include "ScriptTable.h"
#include "Tiles.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace PokemonAutomation{
namespace SinnohStoryGen{


enum : int{
    VAR_FIRST = 0x4000,
    VAR_LOCAL = 0x8000,
    VAR_LAST_TALKED = 0x800D,
    MOVEMENT_END = 254,
    FIRST_PLATE = 298,
    LAST_PLATE = 313,
    FIRST_TM = 328,
    LAST_HM = 427,
};


int World::value(int64_t arg) const{
    int number = static_cast<int>(arg);
    return number >= VAR_FIRST ? var(number) : number;
}

int World::next_answer(int fallback){
    int ret = fallback;
    if (!m_answers.empty()){
        ret = m_answers.front();
        m_answers.pop_front();
    }
    happened(Happening::Question, m_message, ret, m_bank).line = ret;
    return ret;
}

std::string World::message_text(const Context& context, int index) const{
    const std::vector<std::string>& bank = m_decomp->messages(context.messages);
    if (index < 0 || static_cast<size_t>(index) >= bank.size()){
        return "?";
    }
    std::string ret;
    const std::string& text = bank[static_cast<size_t>(index)];
    for (size_t i = 0; i < text.size(); i++){
        if (text[i] == '\\' && i + 1 < text.size()){
            i++;
            ret += ' ';
            continue;
        }
        ret += text[i];
    }
    return ret;
}

void World::not_modelled(const Instruction& instruction, const std::string& why) const{
    std::string args;
    for (int64_t arg : instruction.args){
        args += " " + std::to_string(arg);
    }
    throw WorldError(
        where() + ": the command " + instruction.name() + args + " (at " + std::to_string(instruction.at) +
        ") is not modelled" + (why.empty() ? "" : ": " + why)
    );
}


void World::run_script(int script, int talked){
    if (m_map < 0){
        throw WorldError("no map to run a script on");
    }
    const MapHeader& header = map();
    ScriptPlace place = script_place(header, script);
    const Bytes& file = m_decomp->script_file(place.file);
    std::vector<size_t> entries = script_entries(file);
    if (static_cast<size_t>(place.index) >= entries.size()){
        throw WorldError(where() + ": there is no script " + std::to_string(script));
    }
    if (m_trace != nullptr){
        *m_trace << "  script " << script << " (file " << place.file << " #" << place.index << ") at " << where() << "\n";
    }
    m_scripts_run.insert(m_map * 0x10000 + script);

    //  A script that starts while another one waits (a map change) has its
    //  own local variables.
    std::map<int, int> locals;
    for (int i = VAR_LOCAL; i <= VAR_LAST_TALKED; i++){
        locals[i] = var(i);
        m_vars.erase(i);
    }
    const int old_script = m_script;
    const int old_talked = m_talked;
    m_script = script;
    m_talked = talked;
    if (talked >= 0){
        m_vars[VAR_LAST_TALKED] = talked;
    }
    if (is_platinum()){
        start_hidden_item(script);
    }
    Context context;
    context.file = &file;
    context.messages = place.messages;
    context.at = entries[static_cast<size_t>(place.index)];
    if (m_running > 10){
        throw WorldError(where() + ": scripts in scripts without an end");
    }
    m_running++;
    execute(context);
    m_running--;
    m_script = old_script;
    if (m_running == 0 && m_border_after_script){
        m_border_after_script = false;
        int here = header_at(m_place.x, m_place.z);
        if (here >= 0 && here != m_map){
            cross_border(here);
        }
    }
    m_talked = old_talked;
    for (const auto& item : locals){
        m_vars[item.first] = item.second;
    }
}

//  CallCommonScript: a script of another file, with the same variables.
void World::run_common(int script, int depth){
    ScriptPlace place = script_place(map(), script);
    const Bytes& file = m_decomp->script_file(place.file);
    std::vector<size_t> entries = script_entries(file);
    if (static_cast<size_t>(place.index) >= entries.size()){
        throw WorldError(where() + ": there is no common script " + std::to_string(script));
    }
    Context context;
    context.file = &file;
    context.messages = place.messages;
    context.at = entries[static_cast<size_t>(place.index)];
    context.depth = depth + 1;
    execute(context);
}


void World::execute(Context& context){
    static const bool CONDITIONS[6][3] = {
        //  <     ==     >
        {true, false, false},   //  <
        {false, true, false},   //  ==
        {false, false, true},   //  >
        {true, true, false},    //  <=
        {false, true, true},    //  >=
        {true, false, true},    //  !=
    };
    auto compare = [&](int a, int b){
        context.compare = a < b ? 0 : a == b ? 1 : 2;
    };
    for (int steps = 0; ; steps++){
        if (steps > 100000){
            throw WorldError(where() + ": a script without an end");
        }
        Instruction instruction = read_instruction(*context.file, context.at);
        context.at = instruction.next;
        const std::vector<int64_t>& args = instruction.args;
        if (m_trace != nullptr && m_trace_commands){
            *m_trace << std::string(static_cast<size_t>(4 + context.depth * 2), ' ') << instruction.at << " " << instruction.name();
            for (int64_t arg : args){
                *m_trace << " " << arg;
                if (arg >= VAR_FIRST && arg < VAR_LOCAL + 16){
                    *m_trace << "=" << value(arg);
                }
            }
            *m_trace << "\n";
        }
        switch (instruction.opcode){
        case Op::End:
        case Op::ReturnCommonScript:
            return;
        case Op::GoTo:
            context.at = static_cast<size_t>(args[0]);
            break;
        case Op::Call:
            context.calls.emplace_back(context.at);
            context.at = static_cast<size_t>(args[0]);
            break;
        case Op::Return:
            if (context.calls.empty()){
                throw WorldError(where() + ": a return without a call");
            }
            context.at = context.calls.back();
            context.calls.pop_back();
            break;
        case Op::GoToIf:
        case Op::CallIf:
            if (args[0] >= 6){
                not_modelled(instruction, "a condition of its own");
            }
            if (CONDITIONS[args[0]][context.compare]){
                if (instruction.opcode == Op::CallIf){
                    context.calls.emplace_back(context.at);
                }
                context.at = static_cast<size_t>(args[1]);
            }
            break;
        case Op::CompareVarToValue:
            compare(var(static_cast<int>(args[0])), static_cast<int>(args[1]));
            break;
        case Op::CompareVarToVar:
            compare(var(static_cast<int>(args[0])), var(static_cast<int>(args[1])));
            break;
        case Op::CheckFlag:
            context.compare = flag(static_cast<int>(args[0])) ? 1 : 0;
            break;
        case Op::CheckTrainerFlag:
            context.compare = trainer_beaten(value(args[0])) ? 1 : 0;
            break;
        case Op::CallCommonScript:
            run_common(static_cast<int>(args[0]), context.depth);
            break;
        default:
            command(context, instruction);
            if (m_hall_of_fame){
                return;     //  The credits; the player goes on at home.
            }
        }
    }
}


void World::show_menu(int destination){
    int fallback = m_menu.empty() ? 0 : m_menu.front();
    int choice = next_answer(fallback);
    if (m_trace != nullptr){
        *m_trace << "    menu -> " << choice << "\n";
    }
    set_var(destination, choice);
    m_menu.clear();
}


void World::add_item(int item, int count){
    m_items[item] += count;
    ItemGot got;
    got.item = item;
    got.count = count;
    got.map = m_map;
    m_journal.items.emplace_back(got);
    happened(Happening::Item, item, count);
    if (m_trace != nullptr){
        *m_trace << "    item " << m_decomp->names().item(item) << " x" << count << "\n";
    }
}

void World::trainer_battle(int trainer, int second, int partner){
    if (is_platinum() && partner == 0 && m_partner && second != 0 && second != trainer){
        partner = var(m_decomp->platinum()->constant("VAR_PARTNER_TRAINER_ID"));
    }
    Battle battle;
    battle.trainer = trainer;
    battle.second = second;
    battle.partner = partner;
    battle.kind = partner != 0 ? "tag" : second != 0 && second != trainer ? "double" : "trainer";
    battle.who = name_of(trainer);
    battle.team = team_of(trainer);
    if (second != 0 && second != trainer){
        battle.who += " & " + name_of(second);
        battle.team += " + " + team_of(second);
    }
    if (partner != 0){
        battle.who += " (with " + name_of(partner) + ")";
    }
    battle.map = m_map;
    battle.x = m_place.x;
    battle.z = m_place.z;
    battle.asked = m_approaching[0] < 0;
    if (is_platinum() && second != 0 && second == trainer){
        battle.kind = "double";     //  Two Pokemon at a time
    }
    m_journal.battles.emplace_back(battle);
    happened(Happening::Fight, 0, 0, static_cast<int>(m_battles.size()));
    m_battles.emplace_back(battle);
    if (m_trace != nullptr){
        *m_trace << "    battle " << battle.who << ": " << battle.team << "\n";
    }
    if (is_platinum()){
        //  One who always looks the same way sees every player who passes.
        bool certain = true;
        for (int who : m_approaching){
            certain = certain && (who < 0 || !(m_objects[static_cast<size_t>(who)].looked_around || looks(m_objects[static_cast<size_t>(who)]).size() != 1));
        }
        m_battles.back().certain = certain;
        m_journal.battles.back().certain = certain;
        earn_prize(battle, certain);
    }
    refresh_after_battle();
}

void World::wild_battle(const std::string& kind, int species, int level){
    Battle battle;
    battle.kind = kind;
    battle.who = m_decomp->names().species_name(species) + " " + std::to_string(level);
    battle.map = m_map;
    battle.x = m_place.x;
    battle.z = m_place.z;
    battle.asked = true;
    battle.species = species;
    battle.level = level;
    m_journal.battles.emplace_back(battle);
    happened(Happening::Fight, 0, 0, static_cast<int>(m_battles.size()));
    m_battles.emplace_back(battle);
    if (m_trace != nullptr){
        *m_trace << "    " << kind << " battle " << battle.who << "\n";
    }
    refresh_after_battle();
}


//  What a movement does with the place and the look of who makes it.
struct Motion{
    bool known = false;
    int tiles = 0;
    bool turns = false;
    Dir dir = Dir::South;
};
Motion motion_of(int action){
    Motion ret;
    ret.known = true;
    auto go = [&](int first, int tiles){
        ret.tiles = tiles;
        ret.turns = true;
        ret.dir = static_cast<Dir>((action - first) & 3);
    };
    if (action <= 3){
        go(0, 0);
    }else if (action <= 23){
        go(4, 1);
    }else if (action <= 51){
        go(24, 0);              //  On the spot
    }else if (action <= 55){
        go(52, 1);              //  Jump near
    }else if (action <= 59){
        go(56, 2);              //  Jump far
    }else if (action <= 75){
        ret.turns = false;      //  Waits, signs, visible or not
    }else if (action <= 91){
        go(76, 1);
    }else if (action <= 93){
        ret.tiles = 1;
        ret.turns = true;
        ret.dir = action == 92 ? Dir::West : Dir::East;
    }else if (action <= 95){
        ret.tiles = 3;
        ret.turns = true;
        ret.dir = action == 94 ? Dir::West : Dir::East;
    }else if (action <= 99){
        go(96, 1);
    }else if (action <= 116){
        ret.turns = false;
    }else if (action <= 120){
        go(117, 3);             //  Platinum, in the Distortion World
    }else if (action == 153){
        ret.turns = false;      //  Platinum: a sign over the head
    }else{
        ret.known = false;
    }
    return ret;
}

void World::apply_movement(int target, const std::vector<MovementStep>& steps){
    if (target == LOCAL_CAMERA){
        return;
    }
    Object* who = nullptr;
    if (target != LOCAL_PLAYER){
        who = object(target);
        if (who == nullptr){
            note("a movement for " + std::to_string(target) + ", who is not there");
            return;
        }
    }
    bool locked = false;
    for (const MovementStep& step : steps){
        if (is_platinum() && distortion_movement(who, step)){
            continue;
        }
        Motion motion = motion_of(step.action);
        if (!motion.known){
            throw WorldError(where() + ": movement " + std::to_string(step.action) + " is not modelled");
        }
        if (step.action == 71 || step.action == 72){
            locked = step.action == 71;
            continue;
        }
        if (who != nullptr && (step.action == 69 || step.action == 70)){
            who->invisible = step.action == 69;
            continue;
        }
        if (!motion.turns){
            continue;
        }
        int tiles = motion.tiles * std::max(step.count, 1);
        int dx = DIR_DX[static_cast<int>(motion.dir)];
        int dz = DIR_DZ[static_cast<int>(motion.dir)];
        if (who != nullptr){
            if (!locked){
                who->facing = motion.dir;
            }
            for (int i = 0; i < tiles; i++){
                set_object_place(*who, who->x + dx, who->z + dz, who->y);
            }
        }else{
            if (!locked){
                m_facing = motion.dir;
            }
            if (tiles > 0){
                Happening& moved = happened(Happening::Carried, 0, tiles);
                moved.dir = motion.dir;
                moved.x += dx * tiles;
                moved.z += dz * tiles;
            }
            for (int i = 0; i < tiles; i++){
                m_place.x += dx;
                m_place.z += dz;
                height(m_place.x, m_place.z, m_place.y, m_place.y);
                int tile = behaviour(m_place.x, m_place.z);
                if (tile == Tiles::BRIDGE_START){
                    m_place.elevated = true;
                }else if (!Tiles::is_bridge(tile)){
                    m_place.elevated = false;
                }
                m_journal.tiles++;
                m_footsteps.emplace_back(Footstep{m_map, m_place.x, m_place.z});
            }
        }
    }
    //  The scene took the player over a border.
    if (who == nullptr){
        int header = header_at(m_place.x, m_place.z);
        if (header >= 0 && header != m_map && m_running == 1){
            m_border_after_script = true;
        }
    }
}


//  Rides on water and rocks: straight on, as long as the tiles last.
void World::ride(FieldMove move){
    if (m_puzzle == Puzzle::Distortion && m_place.parts != 0){
        distortion_surf();
        return;
    }
    int dx = DIR_DX[static_cast<int>(m_facing)];
    int dz = DIR_DZ[static_cast<int>(m_facing)];
    const int from_x = m_place.x;
    const int from_z = m_place.z;
    auto on = [&](){
        m_place.x += dx;
        m_place.z += dz;
        height(m_place.x, m_place.z, m_place.y, m_place.y);
        m_journal.tiles++;
        m_footsteps.emplace_back(Footstep{m_map, m_place.x, m_place.z});
    };
    on();
    if (move == FieldMove::Surf){
        m_place.surf = true;
    }else if (move == FieldMove::Waterfall){
        while (behaviour(m_place.x, m_place.z) == Tiles::WATERFALL){
            on();
        }
    }else{
        while (Tiles::is_rock_climb(behaviour(m_place.x, m_place.z), m_facing)){
            on();
        }
    }
    happened(Happening::Carried, 0, std::abs(m_place.x - from_x) + std::abs(m_place.z - from_z));
    int header = header_at(m_place.x, m_place.z);
    if (header >= 0 && header != m_map){
        m_border_after_script = true;
    }
}


void World::command(Context& context, const Instruction& instruction){
    const std::vector<int64_t>& args = instruction.args;
    auto id = [&](size_t index){ return static_cast<int>(args[index]); };
    auto in = [&](size_t index){ return value(args[index]); };
    auto out = [&](size_t index, int result){ set_var(static_cast<int>(args[index]), result); };
    auto need = [&](size_t index) -> Object&{
        Object* found = object(in(index));
        if (found == nullptr){
            not_modelled(instruction, "object " + std::to_string(in(index)) + " is not there");
        }
        return *found;
    };

    if (is_platinum() && command_platinum(context, instruction)){
        return;
    }
    if (instruction.opcode >= PLATINUM_COMMANDS){
        not_modelled(instruction);
    }
    switch (instruction.opcode){
    //  Only shows, plays or waits.
    case Op::Noop: case Op::Dummy: case Op::WaitTime: case Op::WaitABPress: case Op::WaitButton: case Op::OpenMessage:
    case Op::CloseMessage: case Op::CloseMessageWithoutErasing: case Op::DrawSignpostInstantMessage:
    case Op::DrawSignpostTextBox: case Op::SetSignpostCommand: case Op::WaitForSignpostDone:
    case Op::DrawSignpostScrollingMessage: case Op::PlaySE: case Op::StopSE: case Op::WaitSE: case Op::PlayCry:
    case Op::WaitCry: case Op::PlayFanfare: case Op::WaitFanfare: case Op::PlayMusic: case Op::StopMusic:
    case Op::PlayDefaultMusic: case Op::FadeOutBGM: case Op::FadeInBGM: case Op::SetBGM: case Op::SetBGMFixed:
    case Op::SetSubScene63: case Op::WaitMovement: case Op::LockAll: case Op::ReleaseAll: case Op::LockObject:
    case Op::ReleaseObject: case Op::AddFreeCamera: case Op::RestoreCamera: case Op::ShowMoney: case Op::HideMoney:
    case Op::UpdateMoneyDisplay: case Op::ShowCoins: case Op::HideCoins: case Op::UpdateCoinDisplay:
    case Op::FadeScreen: case Op::WaitFadeScreen: case Op::ReturnToField: case Op::PlayHMCutIn:
    case Op::BufferPlayerName: case Op::BufferRivalName: case Op::BufferCounterpartName: case Op::BufferPartyMonSpecies:
    case Op::BufferItemName: case Op::BufferPocketName: case Op::BufferTMHMMoveName: case Op::BufferMoveName:
    case Op::BufferNumber: case Op::BufferPartyMonNickname: case Op::BufferPoketchAppName:
    case Op::BufferTrainerClassFromAppearance: case Op::BufferSpeciesNameFromVar: case Op::BufferPlayerStarterSpeciesName:
    case Op::BufferRivalStarterSpeciesName: case Op::BufferUndergroundGoodsName: case Op::BufferUndergroundTrapName:
    case Op::BufferUndergroundItemName: case Op::BufferMapName: case Op::BufferNatureName: case Op::BufferAccessoryName:
    case Op::BufferVarPaddingDigits: case Op::BufferItemNameWithArticle: case Op::BufferItemNamePlural:
    case Op::BufferDecorationNameWithArticle: case Op::BufferSpeciesNameWithArticle: case Op::BufferFashionNameWithArticle:
    case Op::BufferSealNamePlural: case Op::CapitalizeFirstLetter: case Op::MenuTextColour: case Op::ScrCmd_2CC:
    case Op::ScrCmd_2CA: case Op::BufferContestBackdropName: case Op::BufferRibbonName:
    case Op::PlayTrainerEncounterBGM: case Op::PrintTrainerDialogue: case Op::LoadDoorAnimation: case Op::WaitForAnimation:
    case Op::UnloadAnimation: case Op::PlayDoorOpenAnimation: case Op::PlayDoorCloseAnimation: case Op::ShowSavingIcon:
    case Op::HideSavingIcon: case Op::StoreSaveResult: case Op::WaitABPressTime: case Op::CreateJournalEvent:
    case Op::IncrementGameRecord: case Op::IncrementTrainerScore2: case Op::PlayPokecenterHealingAnimation:
    case Op::PlayElevatorAnimation: case Op::LoadPCAnimation: case Op::PlayPCBootUpAnimation: case Op::PlayPCShutDownAnimation:
    case Op::OpenSaveInfo: case Op::CloseSaveInfo: case Op::DrawPokemonPreview: case Op::RemovePokemonPreview:
    case Op::ShakeObject: case Op::FlickerObject: case Op::WaitForTransition: case Op::PlayHallOfFameHealingAnimation:
    case Op::ShowCurrentFloor: case Op::ScrCmd_0C3: case Op::ScrCmd_0C4: case Op::ScopeMode: case Op::SetInitialVolumeForSequence:
    case Op::SetClearInCatchingShowFlag: case Op::LoadTrainerAppearances: case Op::SetStepFlag: case Op::ScrCmd_1B3:
    case Op::InitSizeContestRecord: case Op::InitDailyRandomLevel: case Op::RandomizeJubilifeLottery:
    case Op::InitLakeGuardianContainmentUnits: case Op::DeactivateLakeGuardianContainmentUnits: case Op::Dummy1F9:
    case Op::TurnOnPokedexFormDetection: case Op::PlayBoatCutscene: case Op::ScrCmd_29F:
    case Op::TrySetUnusedCollectedOrbFlag: case Op::SaveTVSegmentHiddenItem: case Op::OpenRegionMap: case Op::OpenPokemonStorage:
    case Op::ScrCmd_258: case Op::ScrCmd_259: case Op::ShowPoketch: case Op::HidePoketch:
        return;

    case Op::Message: case Op::MessageInstant: case Op::MessageVar:
        m_bank = context.messages;
        m_message = in(0);
        happened(Happening::Message, m_message, 0, m_bank);
        if (m_trace != nullptr){
            *m_trace << "    \"" << message_text(context, in(0)) << "\"\n";
        }
        return;

    //  Flags and variables.
    case Op::SetFlag: set_flag(id(0), true); return;
    case Op::ClearFlag: set_flag(id(0), false); return;
    case Op::SetFlagFromVar: set_flag(in(0), true); return;
    case Op::SetTrainerFlag: set_flag(TRAINER_FLAGS + in(0), true); return;
    case Op::ClearTrainerFlag: set_flag(TRAINER_FLAGS + in(0), false); return;
    case Op::AddVar: out(0, var(id(0)) + in(1)); return;
    case Op::SubVar: out(0, var(id(0)) - in(1)); return;
    case Op::SetVarFromValue: out(0, id(1)); return;
    case Op::SetVarFromVar: out(0, in(1)); return;

    //  Questions.
    case Op::GetSignpostInput: out(0, 0); return;
    case Op::ShowYesNoMenu: out(0, next_answer(0)); return;
    case Op::InitGlobalTextMenu: case Op::InitLocalTextMenu: case Op::InitGlobalTextListMenu:
        m_menu.clear();
        m_menu_var = id(4);
        return;
    case Op::AddMenuEntryImm: m_menu.emplace_back(id(1)); return;
    case Op::AddMenuEntry: m_menu.emplace_back(in(1)); return;
    case Op::AddListMenuEntry: m_menu.emplace_back(in(2)); return;
    case Op::ShowMenu: case Op::ShowListMenu: case Op::ShowMenuMultiColumn: show_menu(m_menu_var); return;

    //  People and things.
    case Op::ApplyMovement:
        apply_movement(in(0), read_movement(*context.file, static_cast<size_t>(args[1])));
        return;
    case Op::FacePlayer:
        if (m_talked >= 0){
            Object* who = object(m_talked);
            if (who != nullptr){
                who->facing = opposite(m_facing);
            }
        }
        return;
    case Op::AddObject:
        if (add_object(in(0)) == nullptr){
            not_modelled(instruction, "there is no such object");
        }
        return;
    case Op::RemoveObject:{
        int local = in(0);
        for (auto iter = m_objects.begin(); iter != m_objects.end(); ++iter){
            if (&*iter == find_object(local)){
                if (iter->event.flag != 0){
                    set_flag(iter->event.flag, true);
                }
                m_objects.erase(iter);
                return;
            }
        }
        note("object " + std::to_string(local) + " to remove is not there");
        return;
    }
    case Op::ShowObject: case Op::HideObject:
        if (in(0) != 255){  //  255: the player, as in the film at Spear Pillar.
            need(0).invisible = instruction.opcode == Op::HideObject;
        }
        return;
    case Op::ScrCmd_2B6: return;
    case Op::SetObjectFlagIsPersistent: need(0).persistent = id(1) != 0; return;
    //  The one who follows gets a number that stays the same on every map.
    case Op::ScrCmd_Unused_06E:
        for (Object& object : m_objects){
            if (object.follows()){
                object.event.id = 254;
                return;
            }
        }
        not_modelled(instruction, "nobody follows");
    case Op::SetMovementType: need(0).movement = id(1); return;
    case Op::GetMovementType:{
        const Object* who = find_object(in(1));
        out(0, who == nullptr ? 0 : who->movement);
        return;
    }
    case Op::ScrCmd_18C:
        if (in(0) == LOCAL_PLAYER){
            m_facing = static_cast<Dir>(in(1) & 3);
        }else{
            need(0).facing = static_cast<Dir>(in(1) & 3);
        }
        return;
    case Op::SetPosition:
        if (in(0) == LOCAL_PLAYER){
            m_place.x = in(1);
            m_place.z = in(3);
            height(m_place.x, m_place.z, in(2) * 8 * 4096, m_place.y);
            m_facing = static_cast<Dir>(in(4) & 3);
        }else{
            Object& who = need(0);
            who.facing = static_cast<Dir>(in(4) & 3);
            set_object_place(who, in(1), in(3), in(2) * 8 * 4096);
        }
        return;
    case Op::SetObjectEventPos: case Op::SetObjectEventMovementType: case Op::SetObjectEventDir:
        for (ObjectEvent& event : m_events.objects){
            if (event.id != in(0)){
                continue;
            }
            if (instruction.opcode == Op::SetObjectEventPos){
                event.x = in(1);
                event.z = in(2);
            }else if (instruction.opcode == Op::SetObjectEventDir){
                event.facing = in(1);
            }else{
                event.movement = in(1);
            }
            return;
        }
        not_modelled(instruction, "there is no such object");
    case Op::SetWarpEventPos:
        if (static_cast<size_t>(in(0)) >= m_events.warps.size()){
            not_modelled(instruction, "there is no such warp");
        }
        m_events.warps[static_cast<size_t>(in(0))].x = in(1);
        m_events.warps[static_cast<size_t>(in(0))].z = in(2);
        return;
    case Op::SetBgEventPos:
        if (static_cast<size_t>(in(0)) >= m_events.signs.size()){
            not_modelled(instruction, "there is no such sign");
        }
        m_events.signs[static_cast<size_t>(in(0))].x = in(1);
        m_events.signs[static_cast<size_t>(in(0))].z = in(2);
        return;

    //  The player.
    case Op::GetPlayerMapPos: out(0, m_place.x); out(1, m_place.z); return;
    case Op::GetPlayerDir: out(0, static_cast<int>(m_facing)); return;
    case Op::GetPlayerGender: out(0, m_girl ? 1 : 0); return;
    case Op::GetCurrentMapID: out(0, m_map); return;
    case Op::GetPreviousMapID: out(0, m_previous_map); return;
    case Op::Warp: change_map(in(0), in(2), in(3), static_cast<Dir>(in(4) & 3), true); return;
    case Op::SetSpecialLocation:
        m_special.map = in(0);
        m_special.warp = in(1) == 0xffff ? -1 : in(1);
        m_special.x = in(2);
        m_special.z = in(3);
        m_special.dir = static_cast<Dir>(in(4) & 3);
        return;
    case Op::SetBlackOutWarpId: return;
    case Op::CheckPlayerOnBike: out(0, m_bike ? 1 : 0); return;
    case Op::SetPlayerBike: m_bike = id(0) != 0; return;
    case Op::ForceBicycling: m_forced_bike = id(0) != 0; return;
    case Op::SetPlayerState: case Op::ChangePlayerState: return;
    case Op::GiveRunningShoes: m_running_shoes = true; return;
    case Op::HealParty: m_journal.heals++; happened(Happening::Heal); return;
    case Op::ScrCmd_20D: out(1, 1); return;  //  The film at Spear Pillar: its question "is it over" is yes.

    //  Items, money, badges.
    case Op::AddItem: add_item(in(0), in(1)); out(2, 1); return;
    case Op::RemoveItem:
        if (item_count(in(0)) < in(1)){
            not_modelled(instruction, "there is no " + m_decomp->names().item(in(0)) + " to give");
        }
        m_items[in(0)] -= in(1);
        out(2, 1);
        return;
    case Op::CanFitItem: out(2, 1); return;
    case Op::CheckItem: out(2, item_count(in(0)) >= in(1) ? 1 : 0); return;
    case Op::IsItemTMHM: out(1, in(0) >= FIRST_TM && in(0) <= LAST_HM ? 1 : 0); return;
    case Op::CheckItemIsPlate: out(1, in(0) >= FIRST_PLATE && in(0) <= LAST_PLATE ? 1 : 0); return;
    case Op::GetItemPocket: out(1, in(0) >= FIRST_TM && in(0) <= LAST_HM ? 3 : 0); return;
    case Op::CheckMoney: out(0, m_money >= static_cast<int>(args[1]) ? 1 : 0); return;
    case Op::RemoveMoney: m_money -= static_cast<int>(args[0]); return;
    case Op::GiveBadge:
        m_badges.insert(in(0));
        happened(Happening::Badge, in(0));
        note("badge " + std::to_string(in(0) + 1));
        return;
    case Op::CheckBadgeAcquired: out(1, badge(in(0)) ? 1 : 0); return;
    case Op::CountBadgesAcquired: out(0, badges()); return;
    case Op::PokeMartCommon: case Op::PokeMartSpecialties: case Op::PokeMartDecor: case Op::PokeMartSeal:
        note("a shop");
        return;
    case Op::MysteryGiftGive:
        //  The Poke Marts look for a gift: there is none.
        if (args.size() > 1){
            out(1, 0);
        }
        return;
    case Op::AddAccessory: case Op::AddContestBackdrop: return;
    case Op::CanFitAccessory: out(2, 1); return;
    case Op::CheckBackdrop: out(1, 0); return;

    //  The Pokedex, the Poketch, the journal.
    case Op::GivePokedex: m_pokedex = true; note("the Pokedex"); return;
    case Op::GiveJournal: note("the Journal"); return;
    case Op::EnablePoketch: m_poketch = true; note("the Poketch"); return;
    case Op::CheckPoketchEnabled: out(0, m_poketch ? 1 : 0); return;
    case Op::RegisterPoketchApp: m_poketch_apps.insert(in(0)); return;
    case Op::CheckPoketchAppRegistered: out(1, m_poketch_apps.count(in(0)) != 0 ? 1 : 0); return;
    case Op::GetSetNationalDexEnabled:
        if (id(0) == 1){
            m_national_dex = true;
        }
        out(1, id(0) == 2 && m_national_dex ? 1 : 0);
        return;
    case Op::CheckLocalDexCompleted: case Op::CheckNationalDexCompleted: case Op::CheckGameCompleted: out(0, 0); return;

    //  Battles: always won.
    case Op::StartTrainerBattle: trainer_battle(in(0), in(1), 0); return;
    case Op::StartTagBattle: trainer_battle(in(1), in(2), in(0)); return;
    case Op::StartWildBattle: wild_battle("wild", in(0), in(1)); return;
    case Op::StartFirstBattle: wild_battle("first", in(0), in(1)); return;
    case Op::StartLegendaryBattle: wild_battle("legendary", in(0), in(1)); return;
    case Op::StartCatchingTutorial: note("the catching tutorial"); refresh_after_battle(); return;
    case Op::CheckWonBattle: out(0, 1); return;
    case Op::CheckLostBattle: out(0, 0); return;
    case Op::CheckDidNotCapture: out(0, next_answer(1)); return;
    case Op::CheckHasTwoAliveMons: out(0, m_party_size >= 2 ? 1 : 0); return;
    case Op::GetTrainerID: out(0, trainer_of_script(m_script)); return;
    case Op::CheckIsTrainerDoubleBattle: out(0, is_double(trainer_of_script(m_script)) ? 1 : 0); return;
    case Op::GetTrainerMessageTypes: out(0, 0); out(1, 0); out(2, 0); return;
    case Op::GetTrainerRematchMessageTypes: out(0, 0); out(1, 0); out(2, 0); return;
    case Op::GetRematchTrainerID: out(1, 0); return;
    case Op::GetApproachingTrainerType:{
        int type = 0;
        if (m_approaching[1] >= 0){
            type = approaching_trainer(0) == approaching_trainer(1) ? 1 : 2;
        }
        out(0, type);
        return;
    }
    case Op::GetApproachingTrainerID: out(1, approaching_trainer(in(0))); return;
    case Op::StartApproachingTrainerTask: approach(in(0)); return;
    case Op::CheckIsApproachingTrainerTaskDone: out(1, 1); return;
    case Op::SetMoveCodeForFacingDirection: case Op::MessageFromTrainerType: return;

    //  The party. Field moves need no Pokemon in the remakes.
    case Op::GivePokemon:
        m_party_size++;
        m_species.insert(in(0));
        note(m_decomp->names().species_name(in(0)) + " " + std::to_string(in(1)) + " joins the party");
        out(3, 1);
        return;
    case Op::GiveEgg:
        m_party_size++;
        note("an egg of " + m_decomp->names().species_name(in(0)));
        return;
    case Op::GetPartyCount: case Op::CountPartyNonEggs: out(0, m_party_size); return;
    case Op::CountAliveMonsExcept: out(0, m_party_size - 1); return;
    case Op::GetFirstNonEggInParty: out(0, 0); return;
    case Op::CheckPartyHasSpecies: case Op::CheckPartyHasSpecies2:
        out(0, m_species.count(in(1)) != 0 ? 1 : 0);
        return;
    //  The first is the starter; what else is in the party is the player's own.
    case Op::GetPartyMonSpecies: out(1, in(0) == 0 ? m_starter : 0); return;
    case Op::GetPartyMonFriendship: out(0, 100); return;
    case Op::FindPartySlotWithMove: out(0, has_move(in(1)) ? 0 : 6); return;
    case Op::CheckPartyMonHasMove: out(0, has_move(in(1)) ? 1 : 0); return;
    case Op::CheckPartyPokerus: out(0, 0); return;
    case Op::GetPartyMonNature: out(0, 0); return;
    case Op::SurvivePoison: out(0, 0); return;
    case Op::StartChooseStarterScene: return;
    case Op::SaveChosenStarter:
        m_party_size = 1;
        m_species.insert(m_starter);
        note("the starter: " + m_decomp->names().species_name(m_starter));
        return;
    case Op::GetPlayerStarterSpecies: out(0, m_starter); return;
    case Op::SetHasPartner: m_partner = true; note("a partner comes along"); return;
    case Op::ClearHasPartner: m_partner = false; note("the partner leaves"); return;
    case Op::CheckHasPartner: out(0, m_partner ? 1 : 0); return;

    //  Field moves.
    case Op::DoStrengthFunc: active_move(instruction, m_strength); return;
    case Op::DoFlashFunc: active_move(instruction, m_flash); return;
    case Op::DoDefogFunc: active_move(instruction, m_defog); return;
    case Op::UseSurf: ride(FieldMove::Surf); return;
    case Op::UseWaterfall: ride(FieldMove::Waterfall); return;
    case Op::UseRockClimb: ride(FieldMove::RockClimb); return;
    case Op::StartDestroyObstacleAnimation: out(1, 1); return;

    //  The clock and chance: noon, on a Monday, and the first of the choices.
    case Op::GetTimeOfDay: out(0, m_clock.time); return;
    case Op::GetHour: out(0, m_clock.hour); return;
    case Op::GetDayOfWeek: out(0, m_clock.day); return;
    case Op::GetRandom: case Op::GetRandom2: out(0, 0); return;
    case Op::GetGameVersion: out(0, 10); return;
    case Op::GetFloorsAbove: out(0, floors_above()); return;
    case Op::CheckStepFlag: out(0, 1); return;
    case Op::GetLeagueVictories: out(0, 0); return;
    case Op::GetLocalDexSeenCount: case Op::GetNationalDexSeenCount: out(0, 0); return;

    case Op::CheckDistributionEvent: out(1, 0); return;
    case Op::CheckIsTodayPlayerBirthday: case Op::GetTrainerCardLevel: out(0, 0); return;
    case Op::CheckSaveType: out(0, 0); return;
    case Op::TrySaveGame: out(0, 1); return;
    case Op::CheckTVInterviewEligible: out(1, 0); return;
    case Op::CheckDaycareHasEgg: case Op::GetUnownFormsSeenCount: out(0, 0); return;
    case Op::SetHiddenLocation: return;
    case Op::ActivateRoamingPokemon: note("a Pokemon roams"); return;
    case Op::ClearGame:
        m_hall_of_fame = true;
        happened(Happening::Fame);
        note("the Hall of Fame");
        return;
    case Op::ScrCmd_2B5:
        m_entrance.map = in(0);
        m_entrance.warp = -1;
        m_entrance.x = in(1);
        m_entrance.z = in(2);
        m_entrance.dir = Dir::South;
        return;

    default:
        if (!command_gym(instruction)){
            not_modelled(instruction);
        }
    }
}


//  Strength, Flash and Defog: 0 = off, 1 = on, 2 = is it on?
void World::active_move(const Instruction& instruction, bool& state){
    switch (instruction.args[0]){
    case 0: state = false; return;
    case 1: state = true; return;
    default: set_var(static_cast<int>(instruction.args[1]), state ? 1 : 0);
    }
}

bool World::has_move(int move) const{
    if (is_platinum()){
        return knows_move(move) >= 0;
    }
    switch (move){
    case 15:  return item_count(420) > 0;       //  Cut
    case 19:  return item_count(421) > 0;       //  Fly
    case 57:  return item_count(422) > 0;       //  Surf
    case 70:  return item_count(423) > 0;       //  Strength
    case 432: return item_count(424) > 0;       //  Defog
    case 249: return item_count(425) > 0;       //  Rock Smash
    case 127: return item_count(426) > 0;       //  Waterfall
    case 431: return item_count(427) > 0;       //  Rock Climb
    default:  return false;
    }
}

int World::trainer_of_script(int script) const{
    return script < 5000 ? script - 3000 + 1 : script - 5000 + 1;
}
bool World::is_double(int trainer) const{
    const std::vector<Trainer>& trainers = m_decomp->trainers();
    return trainer > 0 && static_cast<size_t>(trainer) < trainers.size() && trainers[static_cast<size_t>(trainer)].double_battle;
}
int World::approaching_trainer(int index) const{
    int object = index >= 0 && index < 2 ? m_approaching[index] : -1;
    return object < 0 ? 0 : trainer_of(m_objects[static_cast<size_t>(object)]);
}

//  The trainer walks up to the player; both look at each other.
void World::approach(int index){
    int which = index >= 0 && index < 2 ? m_approaching[index] : -1;
    if (which < 0){
        return;
    }
    Object& trainer = m_objects[static_cast<size_t>(which)];
    int dx = m_place.x - trainer.x;
    int dz = m_place.z - trainer.z;
    if (dx != 0 && dz != 0){
        return;     //  The other one of a pair stays where it is.
    }
    trainer.facing = dx > 0 ? Dir::East : dx < 0 ? Dir::West : dz > 0 ? Dir::South : Dir::North;
    int d = static_cast<int>(trainer.facing);
    set_object_place(trainer, m_place.x - DIR_DX[d], m_place.z - DIR_DZ[d], trainer.y);
    //  It waits there for the rest of the visit.
    trainer.looked_around = trainer.looked_around || looks(trainer).size() != 1;
    trainer.movement = 0;
    if (index == 0){
        m_facing = opposite(trainer.facing);
    }
}


}
}
