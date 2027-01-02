/*  FRLG Story Generator: the overworld of the Hoenn games, its scripts
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The commands of src/scrcmd.c, run from the bytes EmeraldScript makes, and
 *  the time they take. The C functions the scripts call are in
 *  EmeraldWorld_Specials.cpp. Ruby and Sapphire have fewer commands, with the
 *  same operands and the same effect; EmeraldScript gives them Emerald's names.
 *
 */

#include <algorithm>
#include <stdexcept>
#include "EmeraldWorld.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


namespace{

constexpr int IMPASSABLE = 0xC00;           //  MAPGRID_IMPASSABLE
constexpr int MANY_COMMANDS = 200000;
constexpr int PARTY = 6;                    //  PARTY_SIZE

enum class Command{
#define EMERALD_COMMANDS(X) \
    X(NOP) X(NOP1) X(END) X(RETURN) X(CALL) X(GOTO) X(GOTO_IF) X(CALL_IF) X(GOTO_STD) X(CALL_STD) X(GOTO_STD_IF) X(CALL_STD_IF) \
    X(LOAD_WORD) X(LOAD_BYTE) X(COPYLOCAL) X(SETVAR) X(ADDVAR) X(SUBVAR) X(COPYVAR) X(SETORCOPYVAR) X(COMPARE_VAR_TO_VALUE) \
    X(COMPARE_VAR_TO_VAR) X(SPECIAL) X(SPECIALVAR) X(WAITSTATE) X(SETFLAG) X(CLEARFLAG) X(CHECKFLAG) X(GETTIME) X(WARP) \
    X(WARPSILENT) X(WARPDOOR) X(WARPHOLE) X(WARPTELEPORT) X(SETWARP) X(SETDYNAMICWARP) X(SETDIVEWARP) X(SETHOLEWARP) \
    X(GETPLAYERXY) X(GETPARTYSIZE) X(ADDITEM) X(REMOVEITEM) X(CHECKITEMSPACE) X(CHECKITEM) X(CHECKITEMTYPE) X(ADDPCITEM) \
    X(CHECKPCITEM) X(ADDDECORATION) X(REMOVEDECORATION) X(CHECKDECOR) X(CHECKDECORSPACE) X(APPLYMOVEMENT) X(APPLYMOVEMENTAT) \
    X(WAITMOVEMENT) X(WAITMOVEMENTAT) X(REMOVEOBJECT) X(REMOVEOBJECTAT) X(ADDOBJECT) X(ADDOBJECTAT) X(SETOBJECTXY) \
    X(SHOWOBJECTAT) X(HIDEOBJECTAT) X(FACEPLAYER) X(TURNOBJECT) X(TRAINERBATTLE) X(DOTRAINERBATTLE) X(GOTOPOSTBATTLESCRIPT) \
    X(GOTOBEATENSCRIPT) X(CHECKTRAINERFLAG) X(SETTRAINERFLAG) X(CLEARTRAINERFLAG) X(SETOBJECTXYPERM) X(COPYOBJECTXYTOPERM) \
    X(SETOBJECTMOVEMENTTYPE) X(WAITMESSAGE) X(MESSAGE) X(WAITBUTTONPRESS) X(YESNOBOX) X(MULTICHOICE) X(MULTICHOICEDEFAULT) \
    X(MULTICHOICEGRID) X(BRAILLEMESSAGE) X(GIVEMON) X(GIVEEGG) X(SETMONMOVE) X(CHECKPARTYMOVE) X(POKEMART) \
    X(POKEMARTDECORATION) X(POKEMARTDECORATION2) X(PLAYSLOTMACHINE) X(CHOOSECONTESTMON) X(STARTCONTEST) X(SHOWCONTESTRESULTS) \
    X(CONTESTLINKTRANSFER) X(RANDOM) X(CHECKMONEY) X(GETPOKENEWSACTIVE) X(MESSAGEAUTOSCROLL) X(DOFIELDEFFECT) \
    X(SETFIELDEFFECTARGUMENT) X(SETRESPAWN) X(CHECKPLAYERGENDER) X(SETMETATILE) X(SETSTEPCALLBACK) X(SETMAPLAYOUTINDEX) \
    X(SHOWELEVMENU) X(CHECKCOINS) X(ADDCOINS) X(REMOVECOINS) X(SETWILDBATTLE) X(DOWILDBATTLE) X(SETESCAPEWARP) \
    X(WARPSPINENTER) X(WARPMOSSDEEPGYM) X(SELECTAPPROACHINGTRAINER) X(MESSAGEINSTANT) X(POKENAVCALL) X(WARPWHITEFADE) \
    X(DELAY) X(FADESCREEN) X(FADESCREENSPEED) X(FADESCREENSWAPBUFFERS) X(WAITSE) X(WAITFANFARE) X(WAITMONCRY) X(WAITDOORANIM) \
    X(CLOSEMESSAGE) X(RELEASE) X(RELEASEALL) X(SETFLASHLEVEL)
#define X(name) name,
    EMERALD_COMMANDS(X)
#undef X
    NO_EFFECT,          //  pictures, sound, buffers of text
    NOT_PLAYED,         //  has an effect, but none that is played here
};

const std::vector<Command>& command_table(const EmeraldScript& code){
    static const std::unordered_map<std::string, Command> NAMES = {
#define X(name) {#name, Command::name},
        EMERALD_COMMANDS(X)
#undef X
    };
    static const std::set<std::string> NOT_PLAYED = {
        "RETURNRAM", "ENDRAM", "SETMYSTERYEVENTSTATUS", "SETPTR", "LOADBYTEFROMPTR", "SETPTRBYTE", "COPYBYTE",
        "COMPARE_LOCAL_TO_LOCAL", "COMPARE_LOCAL_TO_VALUE", "COMPARE_LOCAL_TO_PTR", "COMPARE_PTR_TO_LOCAL", "COMPARE_PTR_TO_VALUE",
        "COMPARE_PTR_TO_PTR", "CALLNATIVE", "GOTONATIVE", "SETVADDRESS", "VGOTO", "VCALL", "VGOTO_IF", "VCALL_IF", "VMESSAGE",
        "VBUFFERMESSAGE", "VBUFFERSTRING", "MOVEROTATINGTILEOBJECTS", "TURNROTATINGTILEOBJECTS", "INITROTATINGTILEPUZZLE",
        "FREEROTATINGTILEPUZZLE", "TRYWONDERCARDSCRIPT",
    };
    static std::map<HoennGame, std::vector<Command>> tables;
    std::vector<Command>& table = tables[code.game()];
    if (table.empty()){
        for (const std::string& name : code.commands()){
            auto it = NAMES.find(name);
            table.push_back(it != NAMES.end() ? it->second : NOT_PLAYED.count(name) != 0 ? Command::NOT_PLAYED : Command::NO_EFFECT);
        }
    }
    return table;
}
#undef EMERALD_COMMANDS

//  What the player has to press in a text: \p and \l wait for A or B
//  (src/text.c RenderText).
int presses_in(const std::string& text){
    int out = 0;
    for (size_t i = 0; i + 1 < text.size(); i++){
        if (text[i] == '\\' && (text[i + 1] == 'p' || text[i + 1] == 'l')){
            out++;
        }
    }
    return out;
}

}


//  Reading

int EmeraldWorld::read_byte(Context& ctx) const{
    return m_code.read8(ctx.at++);
}
int EmeraldWorld::read_half(Context& ctx) const{
    int x = m_code.read16(ctx.at);
    ctx.at += 2;
    return x;
}
uint32_t EmeraldWorld::read_word(Context& ctx) const{
    uint32_t x = m_code.read32(ctx.at);
    ctx.at += 4;
    return x;
}

std::string EmeraldWorld::script_label() const{
    return m_script.active ? m_code.label_at(m_script.start) : std::string();
}
std::string EmeraldWorld::battle_name() const{
    switch (m_battle.kind){
    case Battle::Kind::TRAINER:
        return m_code.name_of("TRAINER_", m_battle.trainer_a) +
            (m_battle.trainer_b != 0 ? " and " + m_code.name_of("TRAINER_", m_battle.trainer_b) : std::string());
    case Battle::Kind::WILD:
        return "wild " + m_code.name_of("SPECIES_", m_battle.species) + " Lv" + std::to_string(m_battle.level);
    case Battle::Kind::FIRST:
        return "the first battle";
    case Battle::Kind::TUTORIAL:
        break;
    }
    return "Wally's tutorial";
}


//  Map scripts (src/script.c): a list of type and address, 0 at the end.

uint32_t EmeraldWorld::map_script(int type){
    for (uint32_t at = map(m_map).scripts; m_code.read8(at) != 0; at += 5){
        if (m_code.read8(at) == type){
            return m_code.read32(at + 1);
        }
    }
    return 0;
}
//  MapHeaderCheckScriptTable: the first line whose variable has its value.
uint32_t EmeraldWorld::map_script_table(int type){
    uint32_t at = map_script(type);
    if (at == 0){
        return 0;
    }
    for (; m_code.read16(at) != 0; at += 8){
        if (var(m_code.read16(at)) == var(m_code.read16(at + 2))){
            return m_code.read32(at + 4);
        }
    }
    return 0;
}
void EmeraldWorld::run_map_script(int type){
    uint32_t script = map_script(type);
    if (script != 0){
        run_at_once(script);
    }
}


//  Time. Nothing here waits; the frames are added up. `moves`: something on
//  the screen moves all the while.

void EmeraldWorld::pass(int frames, bool moves){
    int moving = 0;
    if (moves || m_text_box || m_faded){
        moving = frames;
    }else{
        for (const auto& [who, until] : m_moving){
            moving = std::max(moving, std::min(frames, static_cast<int>(until - m_clock)));
        }
    }
    m_clock += frames;
    m_frames += frames;
    if (moving > 0){
        m_still = 0;
    }
    if (frames > moving){
        if (m_still == 0 || m_stills.empty()){
            m_stills.push_back({m_frames - (frames - moving), 0});
        }
        m_stills.back().frames += frames - moving;
    }
    m_still += frames - moving;
    m_longest_still = std::max(m_longest_still, m_still);
}
//  The modes of include/constants/field_weather.h.
void EmeraldWorld::fade(int mode){
    m_faded = mode == number("FADE_TO_BLACK") || mode == number("FADE_TO_WHITE");
}
int EmeraldWorld::take_frames(){
    int out = m_frames;
    m_frames = 0;
    m_still = 0;
    m_longest_still = 0;
    m_stills.clear();
    return out;
}


//  Running

void EmeraldWorld::start_script(uint32_t address){
    m_script = Context();
    m_script.active = true;
    m_script.at = address;
    m_script.start = address;
    m_wait = Wait::NONE;
    m_text.clear();
    m_text_page = 0;
    m_text_presses = 0;
    m_sliding = false;
    m_moving.clear();
    m_last_moved = 0;
}

//  RunScriptImmediately
void EmeraldWorld::run_at_once(uint32_t address){
    Context ctx;
    ctx.active = true;
    ctx.at = address;
    ctx.start = address;
    for (int i = 0; ctx.active; i++){
        if (i > MANY_COMMANDS || !step(ctx, true)){
            event(Event::Kind::PROBLEM, "a script of the map does not end at once", m_code.label_at(address));
            return;
        }
    }
}

void EmeraldWorld::run(){
    for (int i = 0; m_script.active && m_wait == Wait::NONE; i++){
        if (i > MANY_COMMANDS){
            event(Event::Kind::PROBLEM, "a script that never ends");
            m_script.active = false;
            return;
        }
        if (!step(m_script, false)){
            return;
        }
    }
}

//  ScrCmd_message and the box it fills; the presses come with waitmessage.
void EmeraldWorld::message(uint32_t text, int more_presses){
    m_text = EmeraldScript::is_external(text) ? "{" + m_code.external_name(text) + "}" : m_code.text(text);
    m_text_page = 0;
    m_text_presses = presses_in(m_text) + more_presses;
    m_text_box = true;
}

bool EmeraldWorld::step(Context& ctx, bool at_once){
    const std::vector<Command>& table = command_table(m_code);
    uint32_t here = ctx.at;
    int opcode = read_byte(ctx);
    if (static_cast<size_t>(opcode) >= table.size()){
        event(Event::Kind::PROBLEM, "no command " + std::to_string(opcode) + " at " + m_code.label_at(here));
        ctx.active = false;
        return true;
    }
    Command command = table[static_cast<size_t>(opcode)];
    const int RESULT = number("VAR_RESULT");

    auto conditional = [&](){
        //  sScriptConditionTable
        static const bool TABLE[6][3] = {
            {true, false, false}, {false, true, false}, {false, false, true}, {true, true, false}, {false, true, true}, {true, false, true},
        };
        int condition = read_byte(ctx);
        return condition < 6 && TABLE[condition][ctx.comparison];
    };
    auto compare = [&](int a, int b){
        ctx.comparison = a < b ? 0 : a == b ? 1 : 2;
    };
    auto standard = [&](int index){
        return m_code.read32(m_code.address("gStdScripts") + 4 * static_cast<uint32_t>(index));
    };
    //  The operands: a halfword is mostly a variable or the number itself.
    auto value = [&](){
        return var(read_half(ctx));
    };
    auto read_map = [&](){
        int group = read_byte(ctx);
        return (group << 8) | read_byte(ctx);
    };
    auto read_warp = [&](){
        WarpTo to;
        to.map = read_map();
        to.warp = static_cast<int8_t>(read_byte(ctx));
        to.x = static_cast<int16_t>(value());
        to.y = static_cast<int16_t>(value());
        return to;
    };
    auto script_warp = [&](Exit exit){
        m_next_warp = read_warp();
        m_next_exit = exit;
        m_warping = true;
        m_facing = SOUTH;           //  ResetInitialPlayerAvatarState
    };
    auto wait_for = [&](Wait what){
        if (at_once){
            event(Event::Kind::PROBLEM, "a script of the map waits for the player at " + m_code.label_at(here));
            ctx.active = false;
            return;
        }
        m_wait = what;
    };
    auto screen = [&](const std::string& name){
        m_screen = name;
        wait_for(Wait::SCREEN);
    };

    switch (command){
    case Command::NOP:
    case Command::NOP1:
        return true;
    case Command::END:
        ctx.active = false;
        return true;
    case Command::RETURN:
        if (ctx.stack.empty()){
            ctx.active = false;
            return true;
        }
        ctx.at = ctx.stack.back();
        ctx.stack.pop_back();
        return true;
    case Command::CALL:{
        uint32_t to = read_word(ctx);
        ctx.stack.push_back(ctx.at);
        ctx.at = to;
        return true;
    }
    case Command::GOTO:
        ctx.at = read_word(ctx);
        return true;
    case Command::GOTO_IF:{
        bool yes = conditional();
        uint32_t to = read_word(ctx);
        ctx.at = yes ? to : ctx.at;
        return true;
    }
    case Command::CALL_IF:{
        bool yes = conditional();
        uint32_t to = read_word(ctx);
        if (yes){
            ctx.stack.push_back(ctx.at);
            ctx.at = to;
        }
        return true;
    }
    case Command::GOTO_STD:
        ctx.at = standard(read_byte(ctx));
        return true;
    case Command::CALL_STD:{
        int index = read_byte(ctx);
        ctx.stack.push_back(ctx.at);
        ctx.at = standard(index);
        return true;
    }
    case Command::GOTO_STD_IF:{
        bool yes = conditional();
        int index = read_byte(ctx);
        ctx.at = yes ? standard(index) : ctx.at;
        return true;
    }
    case Command::CALL_STD_IF:{
        bool yes = conditional();
        int index = read_byte(ctx);
        if (yes){
            ctx.stack.push_back(ctx.at);
            ctx.at = standard(index);
        }
        return true;
    }
    case Command::LOAD_WORD:{
        int index = read_byte(ctx);
        ctx.data[index & 3] = read_word(ctx);
        return true;
    }
    case Command::LOAD_BYTE:{
        int index = read_byte(ctx);
        ctx.data[index & 3] = static_cast<uint32_t>(read_byte(ctx));
        return true;
    }
    case Command::COPYLOCAL:{
        int to = read_byte(ctx);
        ctx.data[to & 3] = ctx.data[read_byte(ctx) & 3];
        return true;
    }
    case Command::SETVAR:{
        int to = read_half(ctx);
        set_var(to, read_half(ctx));
        return true;
    }
    case Command::ADDVAR:{
        //  ScrCmd_addvar adds the halfword itself, not a variable.
        int to = read_half(ctx);
        set_var(to, var(to) + read_half(ctx));
        return true;
    }
    case Command::SUBVAR:{
        int to = read_half(ctx);
        set_var(to, var(to) - value());
        return true;
    }
    case Command::COPYVAR:
    case Command::SETORCOPYVAR:{
        int to = read_half(ctx);
        set_var(to, value());
        return true;
    }
    case Command::COMPARE_VAR_TO_VALUE:{
        int a = value();
        compare(a, read_half(ctx));
        return true;
    }
    case Command::COMPARE_VAR_TO_VAR:{
        int a = value();
        compare(a, value());
        return true;
    }
    case Command::SPECIAL:
    case Command::SPECIALVAR:{
        int to = command == Command::SPECIALVAR ? read_half(ctx) : 0;
        int index = read_half(ctx);
        std::string name = static_cast<size_t>(index) < m_code.specials().size() ? m_code.specials()[static_cast<size_t>(index)] : "?";
        int result = special(name);
        if (to != 0){
            set_var(to, result);
        }
        if (at_once && m_wait != Wait::NONE){
            m_wait = Wait::NONE;
            event(Event::Kind::PROBLEM, name + " in a script of the map", m_code.label_at(ctx.start));
        }
        return true;
    }
    case Command::WAITSTATE:
        if (m_warping && !at_once){
            ctx.active = false;     //  the map is loaded and forgets the script
            return false;
        }
        return true;
    case Command::SETFLAG:
        set_flag(read_half(ctx), true);
        return true;
    case Command::CLEARFLAG:
        set_flag(read_half(ctx), false);
        return true;
    case Command::CHECKFLAG:
        ctx.comparison = flag(read_half(ctx)) ? 1 : 0;
        return true;
    case Command::GETTIME:
        //  Ten in the morning.
        set_var(number("VAR_0x8000"), 10);
        set_var(number("VAR_0x8001"), 0);
        set_var(number("VAR_0x8002"), 0);
        return true;

    case Command::DELAY:
        pass(read_half(ctx), false);
        return true;
    case Command::FADESCREEN:
    case Command::FADESCREENSWAPBUFFERS:
        fade(read_byte(ctx));
        pass(FADE_FRAMES, true);
        return true;
    case Command::FADESCREENSPEED:
        //  FadeScreen(mode, delay): each of its 8 steps waits `delay` more.
        fade(read_byte(ctx));
        pass(FADE_FRAMES + 8 * read_byte(ctx), true);
        return true;
    case Command::WAITSE:
        pass(SOUND_FRAMES, false);
        return true;
    case Command::WAITFANFARE:
        pass(FANFARE_FRAMES, false);
        return true;
    case Command::WAITMONCRY:
        pass(CRY_FRAMES, false);
        return true;
    case Command::WAITDOORANIM:
        pass(DOOR_FRAMES, true);
        return true;
    case Command::WAITMOVEMENT:
    case Command::WAITMOVEMENTAT:{
        //  0 = the one of the last applymovement (sMovingNpcId).
        int local_id = value();
        if (command == Command::WAITMOVEMENTAT){
            read_map();
        }
        auto it = m_moving.find(local_id == 0 ? m_last_moved : local_id);
        if (it != m_moving.end() && it->second > m_clock){
            pass(static_cast<int>(it->second - m_clock), true);
        }
        return true;
    }

    case Command::WARP:
    case Command::WARPSILENT:
    case Command::WARPDOOR:
    case Command::WARPWHITEFADE:
        script_warp(Exit::DEFAULT);
        return true;
    case Command::WARPTELEPORT:
    case Command::WARPSPINENTER:
    case Command::WARPMOSSDEEPGYM:
        script_warp(Exit::STAY);
        return true;
    case Command::WARPHOLE:{
        int to = read_map();
        if (to != number("MAP_UNDEFINED")){
            m_next_warp = {to, -1, m_x, m_y};
        }else if (m_hole_warp.map < 0){
            m_next_warp = m_last_warp;      //  SetWarpDestinationToFixedHoleWarp
        }else{
            m_next_warp = {m_hole_warp.map, -1, m_x, m_y};
        }
        m_next_exit = Exit::STAY;
        m_warping = true;
        m_facing = SOUTH;
        pass(FALL_FRAMES, true);
        return true;
    }
    case Command::SETWARP:
        m_next_warp = read_warp();
        return true;
    case Command::SETDYNAMICWARP:
        m_dynamic_warp = read_warp();
        return true;
    case Command::SETHOLEWARP:
        m_hole_warp = read_warp();
        return true;
    case Command::SETESCAPEWARP:
    case Command::SETDIVEWARP:
        read_warp();                //  Dig, Escape Rope and Dive are not played
        return true;
    case Command::GETPLAYERXY:
        set_var(read_half(ctx), m_x);
        set_var(read_half(ctx), m_y);
        return true;
    case Command::GETPARTYSIZE:
        set_var(RESULT, static_cast<int>(m_party.size()));
        return true;

    case Command::ADDITEM:{
        int item = value();
        int count = value();
        add_item(item, count);
        set_var(RESULT, 1);
        event(Event::Kind::ITEM, m_code.name_of("ITEM_", item) + " x" + std::to_string(count));
        return true;
    }
    case Command::REMOVEITEM:{
        int item = value();
        int count = value();
        bool there = item_count(item) >= count;
        if (there){
            add_item(item, -count);
        }else{
            event(Event::Kind::PROBLEM, "takes " + m_code.name_of("ITEM_", item) + ", which the player does not have");
        }
        set_var(RESULT, there ? 1 : 0);
        return true;
    }
    case Command::CHECKITEMSPACE:
        value();
        value();
        set_var(RESULT, 1);
        return true;
    case Command::CHECKDECORSPACE:
    case Command::ADDDECORATION:
        value();
        set_var(RESULT, 1);
        return true;
    case Command::REMOVEDECORATION:
    case Command::CHECKDECOR:
        value();
        set_var(RESULT, 0);
        return true;
    case Command::CHECKITEM:{
        int item = value();
        set_var(RESULT, item_count(item) >= value() ? 1 : 0);
        return true;
    }
    case Command::CHECKITEMTYPE:{
        //  GetPocketByItemId: which text comes, nothing else.
        std::string name = m_code.name_of("ITEM_", value());
        auto ends = [&](const std::string& end){
            return name.size() >= end.size() && name.compare(name.size() - end.size(), end.size(), end) == 0;
        };
        set_var(RESULT, number(name.compare(0, 7, "ITEM_TM") == 0 || name.compare(0, 7, "ITEM_HM") == 0 ? "POCKET_TM_HM" :
            ends("_BERRY") ? "POCKET_BERRIES" : ends("_BALL") ? "POCKET_POKE_BALLS" : "POCKET_ITEMS"));
        return true;
    }
    case Command::ADDPCITEM:{
        int item = value();
        m_pc_items[item] += value();
        set_var(RESULT, 1);
        return true;
    }
    case Command::CHECKPCITEM:{
        int item = value();
        set_var(RESULT, m_pc_items[item] >= value() ? 1 : 0);
        return true;
    }

    case Command::APPLYMOVEMENT:{
        int local_id = value();
        apply_movement(local_id, read_word(ctx), m_map);
        return true;
    }
    case Command::APPLYMOVEMENTAT:{
        int local_id = value();
        uint32_t movement = read_word(ctx);
        apply_movement(local_id, movement, read_map());
        return true;
    }
    case Command::REMOVEOBJECT:
        remove_object(value(), m_map);
        return true;
    case Command::REMOVEOBJECTAT:{
        int local_id = value();
        remove_object(local_id, read_map());
        return true;
    }
    case Command::ADDOBJECT:
        add_object(value());
        return true;
    case Command::ADDOBJECTAT:{
        int local_id = value();
        if (read_map() == m_map){
            add_object(local_id);
        }
        return true;
    }
    case Command::SETOBJECTXY:{
        Object* found = object(value());
        int x = value();
        int y = value();
        if (found != nullptr){
            found->x = x;
            found->y = y;
        }
        return true;
    }
    case Command::SETOBJECTXYPERM:{
        int local_id = value();
        int x = value();
        int y = value();
        for (Template& t : m_templates){
            if (t.local_id == local_id){
                t.x = x;
                t.y = y;
            }
        }
        return true;
    }
    case Command::COPYOBJECTXYTOPERM:{
        int local_id = value();
        const Object* found = object(local_id);
        for (Template& t : m_templates){
            if (found != nullptr && t.local_id == local_id){
                t.x = found->x;
                t.y = found->y;
            }
        }
        return true;
    }
    case Command::SETOBJECTMOVEMENTTYPE:{
        int local_id = value();
        int type = read_byte(ctx);
        for (Template& t : m_templates){
            if (t.local_id == local_id){
                t.movement_type = type;
            }
        }
        return true;
    }
    case Command::SHOWOBJECTAT:
    case Command::HIDEOBJECTAT:{
        int local_id = value();
        Object* found = object(local_id, read_map());
        if (found != nullptr){
            found->invisible = command == Command::HIDEOBJECTAT;
        }
        return true;
    }
    case Command::FACEPLAYER:{
        Object* found = m_selected_object < 0 ? nullptr : object(m_selected_object);
        if (found != nullptr && !found->facing_locked){
            found->facing = opposite(m_facing);
        }
        return true;
    }
    case Command::TURNOBJECT:{
        int local_id = value();
        int direction = read_byte(ctx);
        if (local_id == number("LOCALID_PLAYER")){
            m_facing = direction;
        }else if (Object* found = object(local_id)){
            found->facing = found->facing_locked ? found->facing : static_cast<Direction>(direction);
        }
        return true;
    }

    case Command::TRAINERBATTLE:{
        uint32_t to = configure_trainer_battle(ctx);
        if (to != 0){
            ctx.at = to;
        }
        return true;
    }
    case Command::DOTRAINERBATTLE:
        //  BattleSetup_StartTrainerBattle
        m_battle = Battle();
        m_battle.trainer_a = m_trainer_a;
        m_battle.two_trainers = m_approaching.size() == 2;
        m_battle.trainer_b = m_battle.two_trainers ? m_trainer_b : 0;
        m_battle.two_pokemon = m_battle.two_trainers || m_cannot_battle != 0;
        m_possible_scripts = static_cast<int>(m_approaching.size());
        m_approaching.clear();
        m_check_script_b = false;
        event(Event::Kind::BATTLE, battle_name());
        wait_for(Wait::BATTLE);
        return true;
    case Command::GOTOPOSTBATTLESCRIPT:
        ctx.at = m_after_battle != 0 ? m_after_battle : m_code.address(ruby() ? "gUnknown_081C6C02" : "EventScript_TestSignpostMsg");
        return true;
    case Command::GOTOBEATENSCRIPT:{
        //  BattleSetup_GetTrainerPostBattleScript
        uint32_t to = m_check_script_b ? m_script_b : m_script_a;
        m_check_script_b = false;
        ctx.at = to != 0 ? to : m_code.address(ruby() ? "gUnknown_081C6C02" : "EventScript_TryGetTrainerScript");
        return true;
    }
    case Command::CHECKTRAINERFLAG:
        ctx.comparison = trainer_defeated(value()) ? 1 : 0;
        return true;
    case Command::SETTRAINERFLAG:
        set_flag(number("TRAINER_FLAGS_START") + value(), true);
        return true;
    case Command::CLEARTRAINERFLAG:
        set_flag(number("TRAINER_FLAGS_START") + value(), false);
        return true;
    case Command::SELECTAPPROACHINGTRAINER:
        if (static_cast<size_t>(m_approaching_now) < m_approaching.size()){
            m_selected_object = m_approaching[static_cast<size_t>(m_approaching_now)].local_id;
        }
        return true;

    case Command::MESSAGE:
    case Command::BRAILLEMESSAGE:
    case Command::MESSAGEINSTANT:
    case Command::MESSAGEAUTOSCROLL:
    case Command::POKENAVCALL:{
        uint32_t text = read_word(ctx);
        //  A call hangs up with one more press (InitMatchCallFromScript).
        message(text != 0 ? text : ctx.data[0], command == Command::POKENAVCALL ? 1 : 0);
        if (command != Command::MESSAGE && command != Command::POKENAVCALL){
            m_text_presses = 0;
        }
        return true;
    }
    case Command::SETFLASHLEVEL:
        m_flash_level = value();
        return true;

    case Command::CLOSEMESSAGE:
    case Command::RELEASE:
    case Command::RELEASEALL:
        m_text_box = false;         //  HideFieldMessageBox
        return true;
    case Command::WAITMESSAGE:
        if (m_text_presses > 0){
            wait_for(Wait::TEXT);
        }
        return true;
    case Command::WAITBUTTONPRESS:
        m_text_presses = 1;
        wait_for(Wait::TEXT);
        return true;
    case Command::YESNOBOX:
        read_half(ctx);             //  left, top
        wait_for(Wait::QUESTION);
        return true;
    case Command::MULTICHOICE:
    case Command::MULTICHOICEDEFAULT:
    case Command::MULTICHOICEGRID:
        read_half(ctx);             //  left, top
        {
            int id = read_byte(ctx);
            //  The place of the cursor, or of a grid the number of columns.
            int second = command == Command::MULTICHOICE ? 0 : read_byte(ctx);
            list(id, command == Command::MULTICHOICEDEFAULT ? second : 0, read_byte(ctx) != 0);
        }
        wait_for(Wait::CHOICE);
        return true;
    case Command::SHOWELEVMENU:
        list(-1, 0, false);
        wait_for(Wait::CHOICE);
        return true;

    case Command::GIVEMON:
    case Command::GIVEEGG:{
        Pokemon pokemon;
        pokemon.species = value();
        pokemon.egg = command == Command::GIVEEGG;
        pokemon.level = 5;
        if (!pokemon.egg){
            pokemon.level = read_byte(ctx);
            value();
            read_word(ctx);
            read_word(ctx);
            read_byte(ctx);
        }
        bool room = m_party.size() < PARTY;
        event(Event::Kind::POKEMON, (pokemon.egg ? "an egg of " : "") + m_code.name_of("SPECIES_", pokemon.species) +
            " Lv" + std::to_string(pokemon.level) + (room ? "" : " (to the PC)"));
        if (room){
            m_party.push_back(std::move(pokemon));
        }
        set_var(RESULT, room ? number("MON_GIVEN_TO_PARTY") : number("MON_GIVEN_TO_PC"));
        return true;
    }
    case Command::SETMONMOVE:{
        size_t slot = static_cast<size_t>(read_byte(ctx));
        read_byte(ctx);
        int move = read_half(ctx);
        if (slot < m_party.size()){
            m_party[slot].moves.push_back(move);
        }
        return true;
    }
    case Command::CHECKPARTYMOVE:{
        int move = read_half(ctx);
        set_var(RESULT, PARTY);
        for (size_t i = 0; i < m_party.size(); i++){
            const Pokemon& pokemon = m_party[i];
            if (!pokemon.egg && std::count(pokemon.moves.begin(), pokemon.moves.end(), move) != 0){
                set_var(RESULT, static_cast<int>(i));
                set_var(number("VAR_0x8004"), pokemon.species);
                break;
            }
        }
        return true;
    }
    case Command::POKEMART:
    case Command::POKEMARTDECORATION:
    case Command::POKEMARTDECORATION2:
        read_word(ctx);
        screen("SHOP");
        return true;
    case Command::PLAYSLOTMACHINE:
        value();
        screen("SLOT_MACHINE");
        return true;
    case Command::CHOOSECONTESTMON:
    case Command::STARTCONTEST:
    case Command::SHOWCONTESTRESULTS:
    case Command::CONTESTLINKTRANSFER:
        event(Event::Kind::NOT_MODELLED, "contests");
        screen("CONTEST");
        return true;
    case Command::RANDOM:{
        int limit = value();
        set_var(RESULT, 0);
        event(Event::Kind::RANDOM, "one of " + std::to_string(limit) + ", taken as 0");
        return true;
    }
    case Command::CHECKMONEY:{
        uint32_t amount = read_word(ctx);
        read_byte(ctx);
        set_var(RESULT, 1);
        event(Event::Kind::RANDOM, "whether the player has " + std::to_string(amount) + " money, taken as yes");
        return true;
    }
    case Command::GETPOKENEWSACTIVE:
        value();
        set_var(RESULT, 0);
        return true;
    case Command::CHECKCOINS:
        set_var(read_half(ctx), 0);
        return true;
    case Command::ADDCOINS:
    case Command::REMOVECOINS:
        value();
        set_var(RESULT, 0);
        return true;

    case Command::SETFIELDEFFECTARGUMENT:
        read_byte(ctx);
        value();
        return true;
    case Command::DOFIELDEFFECT:{
        int effect = value();
        pass(FIELD_MOVE_FRAMES, true);
        if (effect == number("FLDEFF_USE_SURF")){
            //  SurfFieldEffect_JumpOnSurfBlob
            m_surfing = true;
            move_player(m_facing, dx(m_facing), dy(m_facing));
        }else if (effect == number("FLDEFF_USE_WATERFALL")){
            for (int i = 0; i < 100; i++){
                move_player(NORTH, 0, -1);
                if (behavior_at(m_x, m_y) != number("MB_WATERFALL")){
                    break;
                }
            }
        }else if (effect == number("FLDEFF_USE_DIVE")){
            event(Event::Kind::NOT_MODELLED, "diving");
        }
        return true;
    }
    case Command::SETRESPAWN:
        m_heal_warp = m_heal_places.at(static_cast<size_t>(value()));
        return true;
    case Command::CHECKPLAYERGENDER:
        set_var(RESULT, m_female ? 1 : 0);
        return true;
    case Command::SETMETATILE:{
        int x = value();
        int y = value();
        int tile = value();
        set_metatile(x, y, value() != 0 ? tile | IMPASSABLE : tile);
        return true;
    }
    case Command::SETSTEPCALLBACK:
        m_step_callback = read_byte(ctx);
        if (m_step_callback != number("STEP_CB_DUMMY") && m_step_callback != number("STEP_CB_CRACKED_FLOOR") &&
            m_step_callback != number("STEP_CB_ASH") && m_step_callback != number("STEP_CB_TRUCK")
        ){
            event(Event::Kind::NOT_MODELLED, "a floor that changes with each step");
        }
        return true;
    case Command::SETMAPLAYOUTINDEX:
        m_layout = value();
        layout(m_layout);
        return true;
    case Command::SETWILDBATTLE:
        m_wild_species = read_half(ctx);
        m_wild_level = read_byte(ctx);
        read_half(ctx);
        return true;
    case Command::DOWILDBATTLE:
        m_battle = Battle();
        m_battle.kind = Battle::Kind::WILD;
        m_battle.species = m_wild_species;
        m_battle.level = m_wild_level;
        event(Event::Kind::BATTLE, battle_name());
        wait_for(Wait::BATTLE);
        return true;

    case Command::NOT_PLAYED:
        event(Event::Kind::NOT_MODELLED, "the command " + m_code.commands()[static_cast<size_t>(opcode)]);
        break;
    case Command::NO_EFFECT:
        break;
    }
    for (const char* p = EmeraldScript::operands(m_code.commands()[static_cast<size_t>(opcode)]); *p != '\0'; p++){
        ctx.at += *p == 'b' ? 1 : *p == 'h' ? 2 : 4;
    }
    return true;
}


//  The player's answers

void EmeraldWorld::advance(){
    if (m_wait != Wait::TEXT){
        return;
    }
    m_text_presses--;
    m_text_page++;
    if (m_text_presses <= 0){
        m_wait = Wait::NONE;
        settle();
    }
}
void EmeraldWorld::answer(bool yes){
    if (m_wait != Wait::QUESTION){
        return;
    }
    m_wait = Wait::NONE;
    event(Event::Kind::QUESTION, m_text + (yes ? " -> YES" : " -> NO"));
    set_var(number("VAR_RESULT"), yes ? 1 : 0);
    settle();
}
void EmeraldWorld::list(int id, int cursor, bool no_b){
    m_choice_list = id;
    m_choice_cursor = cursor;
    m_choice_no_b = no_b;
    m_choice_count = id >= 0 && static_cast<size_t>(id) < m_list_sizes.size() ? m_list_sizes[static_cast<size_t>(id)] : 0;
}
//  Menu_MoveCursor, Menu_MoveCursorNoWrapAround: InitMultichoiceCheckWrap goes
//  round in lists of more than 3 lines, InitMultichoiceNoWrap never does.
void EmeraldWorld::move_cursor(int direction){
    if (m_wait != Wait::CHOICE || m_choice_count == 0 || dy(direction) == 0){
        return;
    }
    int to = m_choice_cursor + dy(direction);
    bool round = m_choice_count > 3 && (ruby() || m_choice_list != number("MULTI_FORCED_START_MENU"));
    if (to < 0 || to >= m_choice_count){
        to = !round ? m_choice_cursor : to < 0 ? m_choice_count - 1 : 0;
    }
    m_choice_cursor = to;
}
bool EmeraldWorld::choose(int index){
    if (m_wait != Wait::CHOICE || (index < 0 && m_choice_no_b)){
        return false;
    }
    m_wait = Wait::NONE;
    event(Event::Kind::QUESTION, m_text + " -> " + (index < 0 ? std::string("B") : "number " + std::to_string(index + 1)));
    set_var(number("VAR_RESULT"), index < 0 ? number("MULTI_B_PRESSED") : index);
    settle();
    return true;
}

//  CB2_ReturnToFieldContinueScript: the map script ON_RESUME runs again, then
//  the scene goes on.
void EmeraldWorld::back_to_field(){
    m_faded = false;
    run_map_script(number("MAP_SCRIPT_ON_RESUME"));
    if (!ruby()){
        run_map_script(number("MAP_SCRIPT_ON_RETURN_TO_FIELD"));
    }
    pass(FADE_FRAMES, true);
}

void EmeraldWorld::battle_result(bool won){
    if (m_wait != Wait::BATTLE){
        return;
    }
    m_wait = Wait::NONE;
    m_battle_outcome = number(won ? "B_OUTCOME_WON" : "B_OUTCOME_LOST");
    event(Event::Kind::BATTLE_OVER, battle_name() + (won ? ": won" : ": lost"));
    bool counts = m_battle.kind == Battle::Kind::TRAINER || m_battle.kind == Battle::Kind::WILD;
    if (!won && counts){
        white_out();
        settle();
        return;
    }
    if (m_battle.kind == Battle::Kind::TRAINER){
        //  SetBattledTrainersFlags
        set_flag(number("TRAINER_FLAGS_START") + m_battle.trainer_a, true);
        if (m_battle.trainer_b != 0){
            set_flag(number("TRAINER_FLAGS_START") + m_battle.trainer_b, true);
        }
    }
    back_to_field();
    settle();
}

//  CB2_WhiteOut, DoWhiteOut
void EmeraldWorld::white_out(){
    event(Event::Kind::HEAL, "after a lost battle");
    m_facing = SOUTH;
    if (ruby()){
        //  sub_8080B60: out of the door, when the place is one.
        run_at_once(m_code.address("EventScript_WhiteOut"));
        for (const char* name : {"FLAG_SYS_CYCLING_ROAD", "FLAG_SYS_CRUISE_MODE", "FLAG_SYS_SAFARI_MODE"}){
            set_flag(number(name), false);
        }
        warp_to(m_heal_warp, Exit::DEFAULT);
        return;
    }
    WarpTo to = m_heal_warp;
    warp_to(to, Exit::STAY);
}

void EmeraldWorld::close_screen(int result){
    if (m_wait != Wait::SCREEN){
        return;
    }
    m_wait = Wait::NONE;
    std::string name = m_screen;
    m_screen.clear();
    if (name == "STARTER"){
        //  CB2_GiveStarter, CB2_StartFirstBattle; GetStarterPokemon: sStarterMon
        static const char* const STARTERS[] = {"SPECIES_TREECKO", "SPECIES_TORCHIC", "SPECIES_MUDKIP"};
        int which = std::clamp(result, 0, 2);
        set_var(number("VAR_RESULT"), which);
        set_var(number("VAR_STARTER_MON"), which);
        Pokemon starter;
        starter.species = number(STARTERS[which]);
        starter.level = 5;
        event(Event::Kind::POKEMON, m_code.name_of("SPECIES_", starter.species) + " Lv5");
        m_party.push_back(std::move(starter));
        m_battle = Battle();
        m_battle.kind = Battle::Kind::FIRST;
        event(Event::Kind::BATTLE, battle_name());
        m_wait = Wait::BATTLE;
        return;
    }
    if (name == "PARTY"){
        set_var(number("VAR_0x8004"), result < 0 ? number("PARTY_NOTHING_CHOSEN") : result);    //  0xFF in both games
    }
    back_to_field();
    settle();
}


//  Movements (gMovementActionFuncs_*). Nothing stops them.

void EmeraldWorld::apply_movement(int local_id, uint32_t movement, int on_map){
    const int player = number("LOCALID_PLAYER");
    const int end = number("MOVEMENT_ACTION_STEP_END");
    if (local_id == number("LOCALID_CAMERA")){
        return;
    }
    bool is_player = local_id == player;
    if (!is_player && object(local_id, on_map) == nullptr){
        event(Event::Kind::NOT_MODELLED, "a movement of somebody who is not there (" + std::to_string(local_id) + "), " + m_code.label_at(movement));
        return;
    }
    const int face_player = number("MOVEMENT_ACTION_FACE_PLAYER");
    const int face_away = number("MOVEMENT_ACTION_FACE_AWAY_PLAYER");
    const int lock = number("MOVEMENT_ACTION_LOCK_FACING_DIRECTION");
    const int unlock = number("MOVEMENT_ACTION_UNLOCK_FACING_DIRECTION");
    const int original = number("MOVEMENT_ACTION_FACE_ORIGINAL_DIRECTION");
    const int hide = number("MOVEMENT_ACTION_SET_INVISIBLE");
    const int show = number("MOVEMENT_ACTION_SET_VISIBLE");
    int64_t& until = m_moving[local_id];
    until = m_clock;
    m_last_moved = local_id;
    for (uint32_t at = movement; ; at++){
        int id = m_code.read8(at);
        if (id == end){
            return;
        }
        const Action& action = m_actions[static_cast<size_t>(id)];
        until += action.frames;
        if (is_player){
            m_facing_locked = id == lock ? true : id == unlock ? false : m_facing_locked;
            if (action.turn != 0 && !m_facing_locked){
                m_facing = action.turn;
            }
            for (int i = 0; i < action.tiles; i++){
                move_player(action.turn, action.x, action.y);
            }
            continue;
        }
        Object* moved = object(local_id, on_map);
        if (moved == nullptr){
            return;
        }
        moved->facing_locked = id == lock ? true : id == unlock ? false : moved->facing_locked;
        moved->invisible = id == hide ? true : id == show ? false : moved->invisible;
        int turn = action.turn;
        if (id == face_player || id == face_away){
            //  GetDirectionToFace
            turn = moved->x > m_x ? WEST : moved->x < m_x ? EAST : moved->y > m_y ? NORTH : SOUTH;
            turn = id == face_away ? opposite(turn) : turn;
        }else if (id == original){
            turn = m_first_facing.at(static_cast<size_t>(moved->movement_type));
        }
        if (turn != 0 && !moved->facing_locked){
            moved->facing = static_cast<Direction>(turn);
        }
        for (int i = 0; i < action.tiles; i++){
            moved->x += action.x;
            moved->y += action.y;
            int elevation = elevation_at(moved->x, moved->y);
            if (elevation != 15){
                moved->elevation = elevation;
            }
        }
    }
}



}
}
