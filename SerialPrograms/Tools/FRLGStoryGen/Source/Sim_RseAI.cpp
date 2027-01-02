/*  FRLG Story Generator: the AI of the trainers of Pokemon Emerald, Ruby and Sapphire
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  See Sim_RseAI.h. Each trainer has flags (AI_SCRIPT_CHECK_BAD_MOVE...); the
 *  script of each flag adds to or takes from the score of each move, which
 *  starts at 100, and one of the best is used (BattleAI_DoAIProcessing(),
 *  ChooseMoveOrAction_Singles()).
 *
 */

#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include "Json.h"
#include "Sim_RseAI.h"
#include "Sim_RseBattle.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Sim{
namespace Rse{


enum class AiCmd{
    END, GOTO, SCORE, RANDOM_LESS,
    HP_LESS, HP_MORE, HP_EQUAL, HP_NOT_EQUAL,
    STATUS, NOT_STATUS, STATUS2, NOT_STATUS2, SIDE,
    LESS, MORE, EQUAL, NOT_EQUAL, MOVE,
    IN_LIST, NOT_IN_LIST, NO_ATTACKS,
    TURN_COUNT, GET_TYPE, POWERFUL, LAST_MOVE, GOES, PARTY_COUNT, MOVE_EFFECT, GET_ABILITY,
    EFFECTIVENESS, WEATHER, EFFECT, NOT_EFFECT,
    STAGE_LESS, STAGE_MORE, STAGE_EQUAL, CAN_FAINT,
    HAS_MOVE, HAS_EFFECT, HAS_NOT_EFFECT, ENCORED, HOLD_EFFECT, GENDER, FIRST_TURN, ZERO,
    RESULT_TYPE, RESULT_POWER, RESULT_EFFECT, PROTECT_COUNT, LEVEL,
    ABILITY, NO_ABILITY, TYPE, NO_TYPE, FLASH_FIRED,
    NEVER, ALWAYS,
};

namespace{

struct CommandInfo{
    const char* name;
    AiCmd cmd;
    int fixed;                      //  an argument the macro gives itself, or -1
    bool label;                     //  the last argument is where to go
};
const CommandInfo COMMANDS[] = {
    {"end", AiCmd::END, -1, false}, {"goto", AiCmd::GOTO, -1, true}, {"score", AiCmd::SCORE, -1, false},
    {"if_random_less_than", AiCmd::RANDOM_LESS, -1, true},
    {"if_hp_less_than", AiCmd::HP_LESS, -1, true}, {"if_hp_more_than", AiCmd::HP_MORE, -1, true},
    {"if_hp_equal", AiCmd::HP_EQUAL, -1, true}, {"if_hp_not_equal", AiCmd::HP_NOT_EQUAL, -1, true},
    {"if_status", AiCmd::STATUS, -1, true}, {"if_not_status", AiCmd::NOT_STATUS, -1, true},
    {"if_status2", AiCmd::STATUS2, -1, true}, {"if_not_status2", AiCmd::NOT_STATUS2, -1, true},
    {"if_status3", AiCmd::STATUS2, -1, true}, {"if_not_status3", AiCmd::NOT_STATUS2, -1, true},
    {"if_side_affecting", AiCmd::SIDE, -1, true},
    {"if_less_than", AiCmd::LESS, -1, true}, {"if_more_than", AiCmd::MORE, -1, true},
    {"if_equal", AiCmd::EQUAL, -1, true}, {"if_not_equal", AiCmd::NOT_EQUAL, -1, true},
    {"if_equal_", AiCmd::EQUAL, -1, true}, {"if_move", AiCmd::MOVE, -1, true},
    {"if_in_bytes", AiCmd::IN_LIST, -1, true}, {"if_not_in_bytes", AiCmd::NOT_IN_LIST, -1, true},
    {"if_in_hwords", AiCmd::IN_LIST, -1, true}, {"if_not_in_hwords", AiCmd::NOT_IN_LIST, -1, true},
    {"if_user_has_no_attacking_moves", AiCmd::NO_ATTACKS, -1, true},
    {"get_turn_count", AiCmd::TURN_COUNT, -1, false},
    {"get_user_type1", AiCmd::GET_TYPE, 0, false}, {"get_user_type2", AiCmd::GET_TYPE, 1, false},
    {"get_target_type1", AiCmd::GET_TYPE, 2, false}, {"get_target_type2", AiCmd::GET_TYPE, 3, false},
    {"get_curr_move_type", AiCmd::GET_TYPE, 4, false},
    {"get_how_powerful_move_is", AiCmd::POWERFUL, -1, false},
    {"get_last_used_bank_move", AiCmd::LAST_MOVE, -1, false},
    {"if_target_faster", AiCmd::GOES, 1, true}, {"if_user_faster", AiCmd::GOES, 0, true},
    {"count_usable_party_mons", AiCmd::PARTY_COUNT, -1, false},
    {"get_considered_move_effect", AiCmd::MOVE_EFFECT, -1, false},
    {"get_ability", AiCmd::GET_ABILITY, -1, false},
    {"if_type_effectiveness", AiCmd::EFFECTIVENESS, -1, true},
    {"get_weather", AiCmd::WEATHER, -1, false},
    {"if_effect", AiCmd::EFFECT, -1, true}, {"if_not_effect", AiCmd::NOT_EFFECT, -1, true},
    {"if_stat_level_less_than", AiCmd::STAGE_LESS, -1, true}, {"if_stat_level_more_than", AiCmd::STAGE_MORE, -1, true},
    {"if_stat_level_equal", AiCmd::STAGE_EQUAL, -1, true},
    {"if_can_faint", AiCmd::CAN_FAINT, -1, true},
    {"if_has_move", AiCmd::HAS_MOVE, -1, true}, {"if_has_move_with_effect", AiCmd::HAS_EFFECT, -1, true},
    {"if_doesnt_have_move_with_effect", AiCmd::HAS_NOT_EFFECT, -1, true},
    {"if_any_move_encored", AiCmd::ENCORED, -1, true},
    {"get_hold_effect", AiCmd::HOLD_EFFECT, -1, false}, {"get_gender", AiCmd::GENDER, -1, false},
    {"is_first_turn_for", AiCmd::FIRST_TURN, -1, false},
    {"get_stockpile_count", AiCmd::ZERO, -1, false}, {"get_used_held_item", AiCmd::ZERO, -1, false},
    {"is_double_battle", AiCmd::ZERO, -1, false},
    {"get_move_type_from_result", AiCmd::RESULT_TYPE, -1, false},
    {"get_move_power_from_result", AiCmd::RESULT_POWER, -1, false},
    {"get_move_effect_from_result", AiCmd::RESULT_EFFECT, -1, false},
    {"get_protect_count", AiCmd::PROTECT_COUNT, -1, false},
    {"if_level_cond", AiCmd::LEVEL, -1, true},
    {"if_ability", AiCmd::ABILITY, -1, true}, {"if_no_ability", AiCmd::NO_ABILITY, -1, true},
    {"if_type", AiCmd::TYPE, -1, true}, {"if_no_type", AiCmd::NO_TYPE, -1, true},
    {"if_flash_fired", AiCmd::FLASH_FIRED, -1, true},
    //  Single battles against one Pokemon of the player without an item, and
    //  no DISABLE or TAUNT in it: always the same answer.
    {"if_target_is_ally", AiCmd::NEVER, -1, true}, {"if_any_move_disabled", AiCmd::NEVER, -1, true},
    {"if_status_in_party", AiCmd::NEVER, -1, true}, {"if_holds_item", AiCmd::NEVER, -1, true},
    {"if_target_not_taunted", AiCmd::ALWAYS, -1, true}, {"if_not_double_battle", AiCmd::ALWAYS, -1, true},
    //  The Safari Zone.
    {"if_random_safari_flee", AiCmd::NEVER, -1, true}, {"flee", AiCmd::END, -1, false}, {"watch", AiCmd::END, -1, false},
};

enum{ M_SLP = 1, M_PSN = 2, M_BRN = 4, M_FRZ = 8, M_PAR = 16, M_TOX = 32, M_ANY = 63 };
int mask(Status s){
    switch (s){
    case Status::NONE: return 0;
    case Status::PSN: return M_PSN;
    case Status::TOX: return M_TOX;
    case Status::BRN: return M_BRN;
    case Status::FRZ: return M_FRZ;
    case Status::PAR: return M_PAR;
    case Status::SLP: return M_SLP;
    }
    return 0;
}

int value_of(const std::string& text){
    static const std::map<std::string, int> fixed = {
        {"AI_TARGET", 0}, {"AI_USER", 1}, {"AI_TARGET_PARTNER", 2}, {"AI_USER_PARTNER", 3},
        {"AI_EFFECTIVENESS_x4", 160}, {"AI_EFFECTIVENESS_x2", 80}, {"AI_EFFECTIVENESS_x1", 40},
        {"AI_EFFECTIVENESS_x0_5", 20}, {"AI_EFFECTIVENESS_x0_25", 10}, {"AI_EFFECTIVENESS_x0", 0},
        {"STAT_ATK", S_ATK}, {"STAT_DEF", S_DF}, {"STAT_SPEED", S_SPE}, {"STAT_SPATK", S_SPA}, {"STAT_SPDEF", S_SPD},
        {"STAT_ACC", S_ACC}, {"STAT_EVASION", S_EVA},
        {"MAX_STAT_STAGE", 12}, {"DEFAULT_STAT_STAGE", 6}, {"MIN_STAT_STAGE", 0},
        {"TRUE", 1}, {"FALSE", 0}, {"MON_MALE", 0}, {"MON_FEMALE", 1}, {"ITEM_NONE", 0},
        {"STATUS1_SLEEP", M_SLP}, {"STATUS1_POISON", M_PSN}, {"STATUS1_BURN", M_BRN}, {"STATUS1_FREEZE", M_FRZ},
        {"STATUS1_PARALYSIS", M_PAR}, {"STATUS1_TOXIC_POISON", M_TOX}, {"STATUS1_ANY", M_ANY},
    };
    if (text.find('|') != std::string::npos){
        int out = 0;
        for (size_t p = 0; p < text.size();){
            size_t e = std::min(text.find('|', p), text.size());
            std::string part = text.substr(p, e - p);
            part.erase(std::remove(part.begin(), part.end(), ' '), part.end());
            out |= value_of(part);
            p = e + 1;
        }
        return out;
    }
    auto it = fixed.find(text);
    if (it != fixed.end()) return it->second;
    if (!text.empty() && (text[0] == '-' || text[0] == '+' || (text[0] >= '0' && text[0] <= '9'))) return std::atoi(text.c_str());
    return sym(text);
}

}


AiScripts::AiScripts(const std::string& root){
    const std::string text = read_decomp(root, "data/battle_ai_scripts.s");
    struct Open{ size_t op; std::string label; bool is_list; };
    std::map<std::string, int> labels;
    std::vector<Open> open;
    std::vector<std::string> pending;           //  labels before the next line of code or data
    std::map<std::string, int> list_of;
    std::vector<std::pair<std::string, std::string>> table;     //  AI_CheckBadMove, AI_SCRIPT_CHECK_BAD_MOVE
    int off = 0;                                //  inside #ifdef BUGFIX, which the game was not built with
    int current_list = -1;
    for (size_t p = 0; p < text.size();){
        size_t e = std::min(text.find('\n', p), text.size());
        std::string line = text.substr(p, e - p);
        p = e + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string comment;
        if (size_t at = line.find('@'); at != std::string::npos){
            comment = line.substr(at + 1);
            line.resize(at);
        }
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t')) line.pop_back();
        if (line.empty()) continue;
        if (line[0] == '#'){
            if (line.compare(0, 6, "#ifdef") == 0) off = 1;
            else if (line.compare(0, 5, "#else") == 0) off = !off;
            else if (line.compare(0, 6, "#endif") == 0) off = 0;
            continue;
        }
        if (off) continue;
        if (line[0] != ' ' && line[0] != '\t'){
            while (!line.empty() && line.back() == ':') line.pop_back();
            pending.push_back(line);
            current_list = -1;
            continue;
        }
        size_t a = line.find_first_not_of(" \t"), b = line.find_first_of(" \t", a);
        const std::string word = line.substr(a, b == std::string::npos ? b : b - a);
        std::vector<std::string> args;
        if (b != std::string::npos){
            for (size_t q = b; q < line.size();){
                size_t z = std::min(line.find(',', q), line.size());
                size_t s = line.find_first_not_of(" \t", q), t = line.find_last_not_of(" \t", z - 1);
                args.push_back(line.substr(s, t - s + 1));
                q = z + 1;
            }
        }
        if (word == ".4byte"){
            //  gBattleAI_ScriptsTable
            size_t s = comment.find("AI_SCRIPT_");
            if (s != std::string::npos) table.emplace_back(args.at(0), comment.substr(s));
            pending.clear();
            continue;
        }
        if (word == ".byte" || word == ".2byte"){
            if (current_list < 0){
                current_list = (int)lists.size();
                lists.emplace_back();
                for (const std::string& l : pending) list_of[l] = current_list;
                pending.clear();
            }
            if (args.at(0) != "-1") lists[(size_t)current_list].push_back(value_of(args[0]));
            continue;
        }
        if (word[0] == '.') continue;
        for (const std::string& l : pending) labels[l] = (int)ops.size();
        pending.clear();
        const CommandInfo* info = nullptr;
        for (const CommandInfo& c : COMMANDS) if (word == c.name) info = &c;
        if (info == nullptr) throw std::runtime_error("battle_ai_scripts.s: unknown command " + word);
        Op op;
        op.cmd = info->cmd;
        size_t n = 0;
        if (info->fixed >= 0) op.args[n++] = info->fixed;
        if (info->label){
            open.push_back({ops.size(), args.back(), false});
            args.pop_back();
        }
        for (const std::string& x : args){
            if (op.cmd == AiCmd::IN_LIST || op.cmd == AiCmd::NOT_IN_LIST) open.push_back({ops.size(), x, true});
            else op.args.at(n++) = value_of(x);
        }
        ops.push_back(op);
    }
    for (const Open& o : open){
        const std::map<std::string, int>& from = o.is_list ? list_of : labels;
        auto it = from.find(o.label);
        if (it == from.end()) throw std::runtime_error("battle_ai_scripts.s: unknown label " + o.label);
        (o.is_list ? ops[o.op].list : ops[o.op].jump) = it->second;
    }
    for (const auto& t : table) entry[sym(t.second)] = labels.at(t.first);
}


namespace{

//  sIgnoredPowerfulMoveEffects
bool ignored(int effect){
    static const std::set<int> list = {
        sym("EFFECT_EXPLOSION"), sym("EFFECT_DREAM_EATER"), sym("EFFECT_RAZOR_WIND"), sym("EFFECT_SKY_ATTACK"),
        sym("EFFECT_RECHARGE"), sym("EFFECT_SKULL_BASH"), sym("EFFECT_SOLAR_BEAM"), sym("EFFECT_SPIT_UP"),
        sym("EFFECT_FOCUS_PUNCH"), sym("EFFECT_SUPERPOWER"), sym("EFFECT_ERUPTION"), sym("EFFECT_OVERHEAT"),
    };
    return list.count(effect) != 0;
}
const int POWER_OTHER = sym("MOVE_POWER_OTHER");
const int NOT_MOST_POWERFUL = sym("MOVE_NOT_MOST_POWERFUL");
const int MOST_POWERFUL = sym("MOVE_MOST_POWERFUL");
const int HOLD_RESTORE_HP = sym("HOLD_EFFECT_RESTORE_HP");
const int HOLD_RESTORE_STATS = sym("HOLD_EFFECT_RESTORE_STATS");
const int BERRY_ORAN = sym("ITEM_ORAN_BERRY");
const int BERRY_SITRUS = sym("ITEM_SITRUS_BERRY");
const int HERB = sym("ITEM_WHITE_HERB");
const int HIT = sym("EFFECT_HIT");
const int STRUGGLE = sym("MOVE_STRUGGLE");
const int TYPE_IDS[18] = {
    sym("TYPE_NORMAL"), sym("TYPE_FIGHTING"), sym("TYPE_FLYING"), sym("TYPE_POISON"), sym("TYPE_GROUND"), sym("TYPE_ROCK"),
    sym("TYPE_BUG"), sym("TYPE_GHOST"), sym("TYPE_STEEL"), sym("TYPE_MYSTERY"), sym("TYPE_FIRE"), sym("TYPE_WATER"),
    sym("TYPE_GRASS"), sym("TYPE_ELECTRIC"), sym("TYPE_PSYCHIC"), sym("TYPE_ICE"), sym("TYPE_DRAGON"), sym("TYPE_DARK"),
};
const int S2_INFATUATED = sym("STATUS2_INFATUATION");
const int S2_CONFUSED = sym("STATUS2_CONFUSION");
const int S2_WRAPPED = sym("STATUS2_WRAPPED");
const int S2_FOCUS = sym("STATUS2_FOCUS_ENERGY");
const int S2_FORESIGHT = sym("STATUS2_FORESIGHT");
const int S3_SEEDED = sym("STATUS3_LEECHSEED");
const int S3_YAWN = sym("STATUS3_YAWN");
const int S3_WATER = sym("STATUS3_WATERSPORT");
const int S3_MUD = sym("STATUS3_MUDSPORT");
const int SIDE_REFLECT = sym("SIDE_STATUS_REFLECT");
const int SIDE_SCREEN = sym("SIDE_STATUS_LIGHTSCREEN");
const int SIDE_SAFEGUARD = sym("SIDE_STATUS_SAFEGUARD");
const int SIDE_MIST = sym("SIDE_STATUS_MIST");

//  STATUS2 and STATUS3 bits. The others (SUBSTITUTE, CURSED, ROOTED...) come
//  from moves nobody has up to Norman.
bool has_status2(const Mon& m, int what){
    if (what == S2_INFATUATED) return m.v.infatuated;
    if (what == S2_CONFUSED) return m.v.confused != 0;
    if (what == S2_WRAPPED) return m.v.trapped != 0;
    if (what == S2_FOCUS) return m.v.focus_energy;
    if (what == S2_FORESIGHT) return m.v.foresight;
    if (what == S3_SEEDED) return m.v.seeded;
    if (what == S3_YAWN) return m.v.yawn != 0;
    if (what == S3_WATER) return m.v.water_sport;
    if (what == S3_MUD) return m.v.mud_sport;
    return false;
}

}

const MoveData* ai_move(Battle& b){
    const AiScripts& ai = b.world.ai();
    const Mon& user = b.foe();
    const Mon& target = b.lead;
    int score[4] = {}, sim_rng[4] = {};
    for (size_t i = 0; i < 4; i++){
        sim_rng[i] = 100 - b.rng.randrange(16);
        score[i] = user.moves[i] != nullptr && user.pp[i] > 0 ? 100 : 0;
    }
    auto damage_of = [&](size_t i){
        const MoveData& m = *user.moves[i];
        int d = b.type_calc(b.base_damage(user, target, m, m.power, m.type, false), m.type, user, target, m.power != 0);
        return std::max(1, d * sim_rng[i] / 100);
    };
    std::vector<int> starts;
    if (b.trainer != nullptr){
        for (int flag : b.trainer->ai){
            auto it = ai.entry.find(flag);
            if (it != ai.entry.end()) starts.push_back(it->second);
        }
    }
    std::sort(starts.begin(), starts.end());        //  the scripts stand in the order of the flags
    int result = 0;                                 //  AI_THINKING_STRUCT->funcResult
    for (int start : starts){
        for (size_t i = 0; i < 4; i++){
            if (user.moves[i] == nullptr || user.pp[i] <= 0) continue;
            const MoveData& move = *user.moves[i];
            for (int at = start, steps = 0; steps < 2000; steps++){
                const AiScripts::Op& op = ai.ops[(size_t)at];
                const int x = op.args[0], y = op.args[1], z = op.args[2];
                const Mon& who = x == 1 ? user : target;
                const int percent = who.hp * 100 / who.max_hp();
                bool jump = false, end = false;
                switch (op.cmd){
                case AiCmd::END: end = true; break;
                case AiCmd::GOTO: jump = true; break;
                case AiCmd::SCORE: score[i] = std::max(0, score[i] + x); break;
                case AiCmd::RANDOM_LESS: jump = b.rng.randrange(256) < x; break;
                case AiCmd::HP_LESS: jump = percent < y; break;
                case AiCmd::HP_MORE: jump = percent > y; break;
                case AiCmd::HP_EQUAL: jump = percent == y; break;
                case AiCmd::HP_NOT_EQUAL: jump = percent != y; break;
                case AiCmd::STATUS: jump = (mask(who.status) & y) != 0; break;
                case AiCmd::NOT_STATUS: jump = (mask(who.status) & y) == 0; break;
                case AiCmd::STATUS2: jump = has_status2(who, y); break;
                case AiCmd::NOT_STATUS2: jump = !has_status2(who, y); break;
                case AiCmd::SIDE:{
                    const Side& s = b.side[x == 1 ? 1 : 0];
                    jump = (y == SIDE_REFLECT && s.reflect) || (y == SIDE_SCREEN && s.light_screen)
                        || (y == SIDE_SAFEGUARD && s.safeguard) || (y == SIDE_MIST && s.mist);
                    break;
                }
                case AiCmd::LESS: jump = result < x; break;
                case AiCmd::MORE: jump = result > x; break;
                case AiCmd::EQUAL: jump = result == x; break;
                case AiCmd::NOT_EQUAL: jump = result != x; break;
                case AiCmd::MOVE: jump = move.id == x; break;
                case AiCmd::IN_LIST: case AiCmd::NOT_IN_LIST:{
                    const std::vector<int>& list = ai.lists[(size_t)op.list];
                    const bool in = std::find(list.begin(), list.end(), result) != list.end();
                    jump = in == (op.cmd == AiCmd::IN_LIST);
                    break;
                }
                case AiCmd::NO_ATTACKS:
                    jump = std::none_of(user.moves.begin(), user.moves.end(),
                        [](const MoveData* m){ return m != nullptr && m->power != 0; });
                    break;
                case AiCmd::TURN_COUNT: result = b.turn; break;
                case AiCmd::GET_TYPE:
                    result = TYPE_IDS[(size_t)(x == 4 ? move.type : (x < 2 ? user : target).species->type[x & 1])];
                    break;
                case AiCmd::POWERFUL:
                    if (move.power <= 1 || ignored(move.effect)){
                        result = POWER_OTHER;
                    }else{
                        const int mine = damage_of(i);
                        result = MOST_POWERFUL;
                        for (size_t j = 0; j < 4; j++){
                            const MoveData* m = user.moves[j];
                            if (m != nullptr && m->power > 1 && !ignored(m->effect) && damage_of(j) > mine) result = NOT_MOST_POWERFUL;
                        }
                    }
                    break;
                case AiCmd::LAST_MOVE: result = who.v.last_move == nullptr ? 0 : who.v.last_move->id; break;
                case AiCmd::GOES: jump = b.who_first_for_foe() == x; break;
                case AiCmd::PARTY_COUNT: result = x == 1 ? b.usable_foes() : 0; break;
                case AiCmd::MOVE_EFFECT: result = move.effect; break;
                case AiCmd::GET_ABILITY: result = who.ability; break;       //  a starter's is no secret: it has one
                case AiCmd::EFFECTIVENESS:{
                    int flags = 0;
                    int d = b.type_calc(40, move.type, user, target, move.power != 0, &flags);
                    d = d == 120 ? 80 : d == 240 ? 160 : d == 30 ? 20 : d == 15 ? 10 : d;
                    if (flags & Battle::NO_EFFECT) d = 0;
                    jump = d == x;
                    break;
                }
                case AiCmd::WEATHER: if (b.weather) result = b.weather; break;
                case AiCmd::EFFECT: jump = move.effect == x; break;
                case AiCmd::NOT_EFFECT: jump = move.effect != x; break;
                case AiCmd::STAGE_LESS: jump = who.v.stage[(size_t)y] < z; break;
                case AiCmd::STAGE_MORE: jump = who.v.stage[(size_t)y] > z; break;
                case AiCmd::STAGE_EQUAL: jump = who.v.stage[(size_t)y] == z; break;
                case AiCmd::CAN_FAINT: jump = move.power >= 2 && damage_of(i) >= target.hp; break;
                case AiCmd::HAS_MOVE: case AiCmd::HAS_EFFECT: case AiCmd::HAS_NOT_EFFECT:{
                    bool has = false;
                    auto check = [&](const MoveData* m){
                        if (m != nullptr && (op.cmd == AiCmd::HAS_MOVE ? m->id : m->effect) == y) has = true;
                    };
                    if (x == 1) for (const MoveData* m : user.moves) check(m);
                    if (x == 0) for (const MoveData* m : b.lead_used) check(m);
                    jump = has == (op.cmd != AiCmd::HAS_NOT_EFFECT);
                    break;
                }
                case AiCmd::ENCORED: jump = who.v.encored != nullptr; break;
                case AiCmd::HOLD_EFFECT:
                    result = x != 1 ? 0 : user.item == BERRY_ORAN || user.item == BERRY_SITRUS ? HOLD_RESTORE_HP
                           : user.item == HERB ? HOLD_RESTORE_STATS : 0;
                    break;
                case AiCmd::GENDER: result = who.gender; break;
                case AiCmd::FIRST_TURN: result = who.v.first_turn ? 1 : 0; break;
                case AiCmd::ZERO: result = 0; break;
                case AiCmd::RESULT_TYPE: case AiCmd::RESULT_POWER: case AiCmd::RESULT_EFFECT:{
                    const MoveData* m = b.world.move_of(result);
                    if (op.cmd == AiCmd::RESULT_TYPE) result = TYPE_IDS[(size_t)(m == nullptr ? 0 : m->type)];
                    else if (op.cmd == AiCmd::RESULT_POWER) result = m == nullptr ? 0 : m->power;
                    else result = m == nullptr ? HIT : m->effect;
                    break;
                }
                case AiCmd::PROTECT_COUNT: result = who.v.protect_uses; break;
                case AiCmd::LEVEL:
                    jump = x == 0 ? user.level > target.level : x == 1 ? user.level < target.level : user.level == target.level;
                    break;
                case AiCmd::ABILITY: jump = x < 2 && who.ability == y; break;
                case AiCmd::NO_ABILITY: jump = x < 2 && who.ability != y; break;
                case AiCmd::TYPE: jump = x < 2 && (TYPE_IDS[who.species->type[0]] == y || TYPE_IDS[who.species->type[1]] == y); break;
                case AiCmd::NO_TYPE: jump = x < 2 && TYPE_IDS[who.species->type[0]] != y && TYPE_IDS[who.species->type[1]] != y; break;
                case AiCmd::FLASH_FIRED: jump = x < 2 && who.v.flash_fire; break;
                case AiCmd::NEVER: break;
                case AiCmd::ALWAYS: jump = true; break;
                }
                if (end) break;
                at = jump ? op.jump : at + 1;
            }
        }
    }
    std::vector<size_t> best{0};
    int top = score[0];
    for (size_t i = 1; i < 4; i++){
        if (user.moves[i] == nullptr) continue;
        if (score[i] > top){
            top = score[i];
            best.assign(1, i);
            //  BattleAI_GetAIActionToUse() of Ruby and Sapphire asks for
            //  "equal" after this, not before: a move that beats the ones
            //  before it stands in the list twice.
            if (b.world.ruby) best.push_back(i);
        }else if (score[i] == top){
            best.push_back(i);
        }
    }
    const size_t pick = best[(size_t)b.rng.randrange((int)best.size())];
    if (user.moves[pick] != nullptr && user.pp[pick] > 0) return user.moves[pick];
    return b.world.move_of(STRUGGLE);
}


}
}
}
}
