/*  Game Boy Story Generator: Gold, Silver, Crystal: moves in battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The game has a small script for every effect of a move (data/moves/effects.asm):
 *  this runs them. The commands are those of engine/battle/effect_commands.asm.
 *
 */

#include <algorithm>
#include "Model_Gen2_Battle.h"
#include "Model_Gen2_Game.h"

namespace GBStoryGen{
namespace Gen2{


//
//  Numbers
//

//  In tenths: 0, 2, 5, 10, 20, 40.
int Game::effectiveness(int type, const int* types, bool identified) const{
    int ret = 10;
    for (int c = 0; c < 2; c++){
        if (c == 1 && types[1] == types[0]){
            break;
        }
        const auto found = m_data->matchups.find({type, types[c]});
        if (found == m_data->matchups.end() || (identified && found->second == 0 && types[c] == number("GHOST"))){
            continue;
        }
        ret = ret * found->second / 10;
    }
    return ret;
}
int Game::effectiveness_on(const Fighter& target, int type) const{
    const int types[2] = {get(target.mon + InBattle::TYPES), get(target.mon + InBattle::TYPES + 1)};
    return effectiveness(type, types, has(target, States::IDENTIFIED));
}
void Game::load_move(Fighter& fighter, int chosen){
    fighter.move = chosen;
    if (chosen <= 0 || (size_t)chosen >= m_data->moves.size()){
        return;
    }
    const Move& one = move(chosen);
    fighter.effect = one.effect;
    fighter.power = one.power;
    fighter.type = one.type;
    fighter.accuracy = one.accuracy;
    fighter.chance = one.chance;
}
//  ParsePlayerAction, ParseEnemyAction: the move, and what does not go on.
void Game::ready_fighter(Fight& fight, int who){
    Fighter& fighter = fight.side[who];
    if (who == 0 && fight.action != Fight::MOVE){
        fighter.fury = 0;
        fighter.protects = 0;
        fighter.rage = 0;
        put(fighter, States::RAGE, false);
        return;
    }
    if (locked_in(fighter)){
        return;
    }
    load_move(fighter, fighter.move);
    if (fighter.effect != number("EFFECT_FURY_CUTTER")){
        fighter.fury = 0;
    }
    if (fighter.effect != number("EFFECT_RAGE")){
        fighter.rage = 0;
        put(fighter, States::RAGE, false);
    }
    if (fighter.effect != number("EFFECT_PROTECT") && fighter.effect != number("EFFECT_ENDURE")){
        fighter.protects = 0;
    }
}
void Game::end_move(Fight& fight){
    fight.at = SIZE_MAX;
}
void Game::skip_to(Fight& fight, const std::vector<std::string>& commands, const char* command){
    while (fight.at < commands.size()){
        if (commands[fight.at++] == command){
            return;
        }
    }
}
bool Game::opponent_went_first(const Fight& fight) const{
    return fight.enemy_first == (fight.turn == 0);
}
bool Game::hidden(const Fighter& fighter) const{
    return has(fighter, States::FLYING) || has(fighter, States::UNDERGROUND);
}
//  The enemy's moves that bring an illness fail more often than the player's.
bool Game::computer_misses(const Fight& fight){
    return fight.turn == 1 && !has(fight.side[0], States::LOCK_ON) && chance(65);
}

//  Attack, defense, power and level for the damage.
void Game::damage_numbers(Fight& fight){
    const Fighter& user = fight.user();
    const Fighter& target = fight.target();
    fight.damage = 0;
    fight.calc_power = user.power;
    fight.level = get(user.mon + InBattle::LEVEL);
    if (user.power == 0){
        return;
    }
    const bool special = user.type >= number("SPECIAL");
    const int own = special ? SPECIAL_ATTACK : ATTACK;
    const int its = special ? SPECIAL_DEFENSE : DEFENSE;
    const int before = special ? 3 : 0;
    const int plain_defense = special ? 4 : 1;
    int attack = big(user.mon + InBattle::STATS + 2 * own, 2);
    int defense = big(target.mon + InBattle::STATS + 2 * its, 2);
    if ((get(target.screens) & (special ? LIGHT_SCREEN : REFLECT)) != 0){
        defense *= 2;
    }
    //  A critical hit takes the plain numbers, unless the raised ones are better for it.
    if (fight.critical != 0 && get(target.levels + its) >= get(user.levels + own)){
        attack = user.plain[before];
        defense = target.plain[plain_defense];
    }
    const int kind = user.own_species;
    const int item = get(user.mon + InBattle::ITEM);
    if (special && kind == number("PIKACHU") && item == number("LIGHT_BALL")){
        attack *= 2;
    }
    if (!special && (kind == number("CUBONE") || kind == number("MAROWAK")) && item == number("THICK_CLUB")){
        attack *= 2;
    }
    while (attack > 255 || defense > 255){
        attack = std::max(1, attack / 4);
        defense = std::max(1, defense / 4);
    }
    if (target.own_species == number("DITTO") && get(target.mon + InBattle::ITEM) == number("METAL_POWDER")){
        defense += defense / 2;
    }
    fight.attack = attack;
    fight.defense = std::max(1, defense);
}
void Game::damage_calculation(Fight& fight){
    const Fighter& user = fight.user();
    int defense = fight.defense;
    if (user.effect == number("EFFECT_SELFDESTRUCT")){
        defense = std::max(1, defense / 2);
    }
    if (fight.calc_power == 0){
        return;
    }
    int damage = (2 * fight.level / 5 + 2) * fight.calc_power * fight.attack / defense / 50;
    const int item = get(user.mon + InBattle::ITEM);
    if (item != 0){
        const std::vector<int64_t>& boosts = table("TypeBoostItems");
        for (size_t c = 0; c + 1 < boosts.size() && boosts[c] != -1; c += 2){
            if (boosts[c] == held_effect(user) && boosts[c + 1] == user.type){
                damage = damage * (100 + held_number(user)) / 100;
                break;
            }
        }
    }
    if (fight.critical != 0){
        damage *= 2;
    }
    fight.damage = std::min(997, fight.damage + damage) + 2;
}
void Game::own_type_and_weakness(Fight& fight){
    Fighter& user = fight.user();
    const Fighter& target = fight.target();
    if (user.move == number("STRUGGLE")){
        fight.modifier = 10;
        return;
    }
    const auto times = [&](int by, int over){
        if (fight.damage > 0){
            fight.damage = std::clamp(fight.damage * by / over, 1, 0xffff);
        }
    };
    if (fight.weather == number("WEATHER_RAIN")){
        times(user.type == number("WATER") ? 15 : user.type == number("FIRE") || user.effect == number("EFFECT_SOLARBEAM") ? 5 : 10, 10);
    }else if (fight.weather == number("WEATHER_SUN")){
        times(user.type == number("FIRE") ? 15 : user.type == number("WATER") ? 5 : 10, 10);
    }
    if (fight.turn == 0){
        const std::vector<int64_t>& types = table("BadgeTypeBoosts");
        const int badges = get(m_at.wJohtoBadges) | get(m_at.wKantoBadges) << 8;
        for (size_t c = 0; c < types.size() && types[c] != -1; c++){
            if (types[c] == user.type && (badges >> c & 1) != 0){
                fight.damage = std::min(0xffff, fight.damage + std::max(fight.damage > 0 ? 1 : 0, fight.damage / 8));
            }
        }
    }
    if (is_type(user, user.type)){
        fight.damage += fight.damage / 2;
    }
    const int types[2] = {get(target.mon + InBattle::TYPES), get(target.mon + InBattle::TYPES + 1)};
    for (int c = 0; c < 2; c++){
        if (c == 1 && types[1] == types[0]){
            break;
        }
        const int one[2] = {types[c], types[c]};
        const int by = effectiveness(user.type, one, has(target, States::IDENTIFIED));
        if (by == 0){
            fight.missed = true;
            fight.damage = 0;
        }else{
            times(by, 10);
        }
    }
    fight.modifier = effectiveness(user.type, types, has(target, States::IDENTIFIED));
}
void Game::vary_damage(Fight& fight){
    if (fight.damage < 2){
        return;
    }
    fight.damage = fight.damage * (217 + random(39)) / 255;
}
void Game::roll_critical(Fight& fight){
    const Fighter& user = fight.user();
    fight.critical = 0;
    if (user.power == 0){
        return;
    }
    const int kind = get(user.mon);
    const int item = get(user.mon + InBattle::ITEM);
    int more = 0;
    if ((kind == number("CHANSEY") && item == number("LUCKY_PUNCH")) || (kind == number("FARFETCH_D") && item == number("STICK"))){
        more = 2;
    }else{
        more += has(user, States::FOCUS_ENERGY) ? 1 : 0;
        more += is_in("CriticalHitMoves", user.move) ? 2 : 0;
        more += held_effect(user) == number("HELD_CRITICAL_UP") ? 1 : 0;
    }
    const std::vector<int64_t>& chances = table("CriticalHitChances");
    fight.critical = random(256) < chances[(size_t)std::min(more, (int)chances.size() - 2)] ? 1 : 0;
}
void Game::raise_stat(Fight& fight, int which, bool by_two){
    Fighter& user = fight.user();
    fight.stat = which;
    fight.stat_by_two = by_two;
    if (fight.missed || fight.effect_failed){
        fight.message = 1;
        return;
    }
    const int place = user.levels + which;
    const bool most = which < 5 && big(user.mon + InBattle::STATS + 2 * which, 2) >= 999;
    if (get(place) >= 13 || most){
        fight.message = 2;
        fight.missed = true;
        return;
    }
    set(place, std::min(13, get(place) + (by_two ? 2 : 1)));
    work_out_stats(user);
    fight.message = 0;
}
//  Of the target, as a move does it.
void Game::lower_stat(Fight& fight, int which, bool by_two){
    Fighter& target = fight.target();
    fight.stat = which;
    fight.stat_by_two = by_two;
    const auto failed = [&](int why){
        fight.message = why;
        fight.missed = true;
    };
    if (has(target, States::MIST)){
        failed(2);
        return;
    }
    const int place = target.levels + which;
    if (get(place) <= 1){
        failed(3);
        return;
    }
    if (fight.user().effect != number("EFFECT_ACCURACY_DOWN_HIT") && computer_misses(fight)){
        failed(1);
        return;
    }
    if (has(target, States::SUBSTITUTE) || fight.missed || fight.effect_failed || hidden(target)){
        failed(1);
        return;
    }
    if (which < 5 && big(target.mon + InBattle::STATS + 2 * which, 2) <= 1){
        failed(3);
        return;
    }
    set(place, std::max(1, get(place) - (by_two ? 2 : 1)));
    work_out_stats(target);
    fight.message = 0;
}


//
//  Texts that several commands need
//

std::string Game::stat_name(int which) const{
    const char* const NAMES[8] = {"ATTACK", "DEFENSE", "SPEED", "SPCL.ATK", "SPCL.DEF", "ACCURACY", "EVASION", "ABILITY"};
    return NAMES[which];
}
Task<void> Game::stat_up_message(Fight& fight){
    if (fight.message != 0){
        co_return;
    }
    m_text_open = true;
    co_await print(filled("<USER>'s\n") + stat_name(fight.stat) + (fight.stat_by_two ? "\vwent way up!" : " went up!") + "\r");
}
Task<void> Game::stat_down_message(Fight& fight){
    if (fight.message != 0){
        co_return;
    }
    m_text_open = true;
    co_await print(filled("<TARGET>'s\n") + stat_name(fight.stat) + (fight.stat_by_two ? "\vsharply fell!" : " fell!") + "\r");
}
Task<void> Game::did_not_work(Fight& fight, std::string label){
    if (has(fight.target(), States::PROTECT)){
        co_await battle_text("ProtectingItselfText");
        co_return;
    }
    co_await battle_text(std::move(label));
}


//
//  May it act at all? (CheckTurn)
//

Task<bool> Game::can_act(Fight& fight){
    Fighter& user = fight.user();
    const int status = user.mon + InBattle::STATUS;
    const auto cannot = [&]{
        put(user, States::ROLLOUT, false);
        for (const State state : {States::BIDE, States::RAMPAGE, States::CHARGED, States::UNDERGROUND, States::FLYING}){
            put(user, state, false);
        }
        user.fury = 0;
        fight.damage = 0;
    };
    if (has(user, States::RECHARGE)){
        put(user, States::RECHARGE, false);
        co_await battle_text("MustRechargeText");
        cannot();
        co_return false;
    }
    if ((get(status) & ASLEEP) != 0){
        set(status, get(status) - 1);
        write_back(user);
        if ((get(status) & ASLEEP) == 0){
            co_await battle_text("WokeUpText");
            cannot();
            put(user, States::NIGHTMARE, false);
        }else{
            co_await battle_text("FastAsleepText");
            if (user.move != number("SNORE") && user.move != number("SLEEP_TALK")){
                cannot();
                co_return false;
            }
        }
    }
    if ((get(status) & FROZEN) != 0 && user.move != number("FLAME_WHEEL") && user.move != number("SACRED_FIRE")){
        co_await battle_text("FrozenSolidText");
        cannot();
        co_return false;
    }
    if (has(user, States::FLINCHED)){
        put(user, States::FLINCHED, false);
        co_await battle_text("FlinchedText");
        cannot();
        co_return false;
    }
    if (get(user.disable) != 0){
        const int now = get(user.disable) - 1;
        set(user.disable, now);
        if ((now & 15) == 0){
            set(user.disable, 0);
            user.disabled_move = 0;
            co_await battle_text("DisabledNoMoreText");
        }
    }
    if (has(user, States::CONFUSED)){
        if (--user.confused <= 0){
            put(user, States::CONFUSED, false);
            co_await battle_text("ConfusedNoMoreText");
        }else{
            co_await battle_text("IsConfusedText");
            if (chance(129)){
                co_await battle_text("HurtItselfText");
                const int kept_power = user.power;
                fight.critical = 0;
                fight.damage = 0;
                fight.attack = big(user.mon + InBattle::STATS, 2);
                fight.defense = big(user.mon + InBattle::STATS + 2, 2) * ((get(user.screens) & REFLECT) != 0 ? 2 : 1);
                while (fight.attack > 255 || fight.defense > 255){
                    fight.attack = std::max(1, fight.attack / 4);
                    fight.defense = std::max(1, fight.defense / 4);
                }
                fight.calc_power = 40;
                fight.level = get(user.mon + InBattle::LEVEL);
                damage_calculation(fight);
                user.power = kept_power;
                co_await hurt(fight, user.enemy, fight.damage);
                cannot();
                co_return false;
            }
        }
    }
    if (has(user, States::IN_LOVE)){
        co_await battle_text("InLoveWithText");
        if (!chance(129)){
            co_await battle_text("InfatuationText");
            cannot();
            co_return false;
        }
    }
    if (user.disabled_move != 0 && user.disabled_move == user.move){
        put(user, States::CHARGED, false);
        set_word(m_at.wStringBuffer1, move(user.move).name, 13);
        co_await battle_text("DisabledMoveText");
        cannot();
        co_return false;
    }
    if ((get(status) & PARALYZED) != 0 && chance(64)){
        co_await battle_text("FullyParalyzedText");
        cannot();
        co_return false;
    }
    co_return true;
}
//  Somebody else's Pokemon that is too strong. True: it does what it was told.
Task<bool> Game::obeys(Fight& fight){
    Fighter& user = fight.user();
    if (fight.turn == 1 || user.charging || fight.disobeyed || get16(mon(get(m_at.wCurBattleMon)) + Mon::ID) == get16(m_at.wPlayerID)){
        co_return true;
    }
    const int allowed = badge("ENGINE_RISINGBADGE") ? 101 : badge("ENGINE_STORMBADGE") ? 70 : badge("ENGINE_FOGBADGE") ? 50 : badge("ENGINE_HIVEBADGE") ? 30 : 10;
    const int level = get(user.mon + InBattle::LEVEL);
    if (allowed >= level || random(std::min(255, allowed + level)) < allowed){
        co_return true;
    }
    const int over = level - allowed;
    const int roll = random(256);
    if (roll < over){
        set(user.mon + InBattle::STATUS, 1 + random(6));
        write_back(user);
        co_await battle_text("BeganToNapText");
    }else if (roll < 2 * over){
        co_await battle_text("WontObeyText");
        co_await battle_text("HurtItselfText");
        fight.critical = 0;
        fight.attack = std::min(255, big(user.mon + InBattle::STATS, 2));
        fight.defense = std::clamp(big(user.mon + InBattle::STATS + 2, 2), 1, 255);
        fight.calc_power = 40;
        fight.level = level;
        fight.damage = 0;
        damage_calculation(fight);
        co_await hurt(fight, false, fight.damage);
    }else{
        const char* const TEXTS[4] = {"LoafingAroundText", "WontObeyText", "TurnedAwayText", "IgnoredOrdersText"};
        co_await battle_text(TEXTS[random(4)]);
    }
    user.last_move = 0;
    user.last_counter = 0;
    put(user, States::ENCORED, false);
    co_return false;
}

Task<void> Game::use_move(Fight& fight){
    if (!co_await can_act(fight)){
        co_return;
    }
    fight.user().charging = false;
    if (!has(fight.user(), States::CHARGED) && !has(fight.user(), States::BIDE)){
        load_move(fight.user(), fight.user().move);
    }
    fight.disobeyed = false;
    co_await do_move(fight, 0);
}
//  "depth": a move that a move calls.
Task<void> Game::do_move(Fight& fight, int depth){
    if (m_move_scripts.empty()){
        for (int line = text().find("MoveEffectsPointers"); line >= 0 && line < text().size(); line++){
            const std::string_view word = text().line(line).word;
            if (word == "dw"){
                std::vector<std::string> commands;
                for (int c = text().find(text().arguments(line)[0]); c < text().size(); c++){
                    const std::string_view command = text().line(c).word;
                    if (command.empty()){
                        continue;
                    }
                    if (command == "endmove"){
                        break;
                    }
                    commands.emplace_back(command);
                }
                m_move_scripts.push_back(std::move(commands));
            }else if (!m_move_scripts.empty() && !word.empty()){
                break;
            }
        }
    }
    Fighter& user = fight.user();
    if (user.move <= 0 || (size_t)user.effect >= m_move_scripts.size()){
        note("a move without an effect: " + std::to_string(user.move));
        co_return;
    }
    fight.missed = false;
    fight.effect_failed = false;
    fight.critical = 0;
    fight.modifier = 10;
    fight.message = 0;
    fight.kicks = 0;
    if (!has(user, States::BIDE)){
        fight.damage = depth == 0 && user.effect != number("EFFECT_COUNTER") && user.effect != number("EFFECT_MIRROR_COAT") ? 0 : fight.damage;
    }
    const std::vector<std::string> commands = m_move_scripts[(size_t)user.effect];
    fight.at = 0;
    while (fight.at < commands.size()){
        const std::string command = commands[fight.at++];
        if (command == "endturn"){
            break;
        }
        if (quick_command(fight, commands, command)){
            continue;
        }
        if (co_await hit_command(fight, commands, command)){
            continue;
        }
        if (co_await status_command(fight, command)){
            continue;
        }
        if (co_await rare_command(fight, commands, command, depth)){
            continue;
        }
        note("a command of a move: " + command);
    }
    m_enemy_turn = fight.turn == 1;
}


//
//  Commands without a text
//

bool Game::quick_command(Fight& fight, const std::vector<std::string>& commands, const std::string& command){
    static const std::set<std::string_view> NOTHING = {
        "lowersub", "raisesub", "lowersubnoanim", "statupanim", "statdownanim", "cleartext",
    };
    Fighter& user = fight.user();
    Fighter& target = fight.target();
    if (NOTHING.count(command) != 0){
        return true;
    }
    const std::pair<const char*, int> STATS[] = {
        {"attack", ATTACK}, {"defense", DEFENSE}, {"speed", SPEED}, {"specialattack", SPECIAL_ATTACK}, {"specialdefense", SPECIAL_DEFENSE},
        {"accuracy", ACCURACY}, {"evasion", EVASION},
    };
    for (const auto& [name, which] : STATS){
        const std::string beginning = name;
        if (command == beginning + "up" || command == beginning + "up2"){
            raise_stat(fight, which, command.back() == '2');
            return true;
        }
        if (command == beginning + "down" || command == beginning + "down2"){
            lower_stat(fight, which, command.back() == '2');
            return true;
        }
    }
    if (command == "critical"){
        roll_critical(fight);
    }else if (command == "damagestats"){
        damage_numbers(fight);
    }else if (command == "damagecalc"){
        damage_calculation(fight);
    }else if (command == "stab"){
        own_type_and_weakness(fight);
    }else if (command == "damagevariation"){
        vary_damage(fight);
    }else if (command == "clearmissdamage"){
        fight.damage = fight.missed ? 0 : fight.damage;
    }else if (command == "effectchance"){
        fight.effect_failed = has(target, States::SUBSTITUTE) || random(256) >= user.chance;
    }else if (command == "resettypematchup"){
        fight.modifier = effectiveness_on(target, user.type) == 0 ? 0 : 10;
        if (fight.modifier == 0){
            fight.damage = 0;
            fight.missed = true;
        }
    }else if (command == "switchturn"){
        hand_turn(fight, 1 - fight.turn);
    }else if (command == "startloop"){
        user.rolls = 0;
    }else if (command == "constantdamage"){
        constant_damage(fight);
    }else if (command == "falseswipe"){
        fight.damage = std::min(fight.damage, std::max(0, hp(target) - 1));
    }else if (command == "ragedamage"){
        fight.damage = std::min(0xffff, fight.damage * (user.rage + 1));
    }else if (command == "rage"){
        put(user, States::RAGE, true);
    }else if (command == "doubleflyingdamage" || command == "doubleundergrounddamage"){
        if (has(target, command == "doubleflyingdamage" ? States::FLYING : States::UNDERGROUND)){
            fight.damage = std::min(0xffff, 2 * fight.damage);
        }
    }else if (command == "doubleminimizedamage"){
        fight.damage = target.minimized ? std::min(0xffff, 2 * fight.damage) : fight.damage;
    }else if (command == "thunderaccuracy"){
        user.accuracy = fight.weather == number("WEATHER_RAIN") ? 255 : fight.weather == number("WEATHER_SUN") ? 128 : user.accuracy;
    }else if (command == "triplekick"){
        fight.damage *= fight.kicks + 1;
    }else if (command == "kickcounter"){
        fight.kicks++;
    }else if (command == "happinesspower"){
        fight.calc_power = std::max(1, get(user.mon + InBattle::HAPPINESS) * 10 / 25);
    }else if (command == "frustrationpower"){
        fight.calc_power = std::max(1, (255 - get(user.mon + InBattle::HAPPINESS)) * 10 / 25);
    }else if (command == "pursuit"){
        fight.damage = fight.turn == 1 && target.switches ? std::min(0xffff, 2 * fight.damage) : fight.damage;
    }else if (command == "furycutter"){
        user.fury = fight.missed ? 0 : std::min(5, user.fury + 1);
        fight.damage = std::min(0xffff, fight.damage << std::max(0, user.fury - 1));
    }else if (command == "checkrollout"){
        if (has(user, States::ROLLOUT)){
            skip_to(fight, commands, "doturn");
        }else{
            user.rolls = 0;
        }
    }else if (command == "rolloutpower"){
        if ((get(user.mon + InBattle::STATUS) & ASLEEP) == 0){
            if (fight.missed){
                put(user, States::ROLLOUT, false);
            }else{
                user.rolls++;
                put(user, States::ROLLOUT, user.rolls < 5);
                const int doubled = user.rolls - 1 + (has(user, States::CURLED) ? 1 : 0);
                fight.damage = std::min(0xffff, fight.damage << doubled);
            }
        }
    }else if (command == "checkrampage"){
        if (has(user, States::RAMPAGE)){
            if (--user.rolls <= 0){
                put(user, States::RAMPAGE, false);
                if ((get(user.screens) & SAFEGUARD) == 0){
                    put(user, States::CONFUSED, true);
                    user.confused = 2 + random(2);
                }
            }
            skip_to(fight, commands, "rampage");
        }
    }else if (command == "rampage"){
        if ((get(user.mon + InBattle::STATUS) & ASLEEP) == 0){
            put(user, States::RAMPAGE, true);
            user.rolls = 1 + random(2);
        }
    }else if (command == "checkcharge"){
        if (has(user, States::CHARGED)){
            for (const State state : {States::CHARGED, States::UNDERGROUND, States::FLYING}){
                put(user, state, false);
            }
            skip_to(fight, commands, "charge");
        }
    }else if (command == "skipsuncharge"){
        if (fight.weather == number("WEATHER_SUN")){
            skip_to(fight, commands, "charge");
        }
    }else if (command == "rechargenextturn"){
        put(user, States::RECHARGE, true);
    }else if (command == "flinchtarget" || command == "kingsrock"){
        const bool rock = command == "kingsrock";
        if (rock && (held_effect(user) != number("HELD_FLINCH") || fight.missed || !chance(held_number(user)))){
            return true;
        }
        if (!rock && fight.effect_failed){
            return true;
        }
        if (!has(target, States::SUBSTITUTE) && (get(target.mon + InBattle::STATUS) & (FROZEN | ASLEEP)) == 0 && !opponent_went_first(fight)){
            put(target, States::FLINCHED, true);
            put(target, States::RECHARGE, false);
        }
    }else if (command == "curl"){
        put(user, States::CURLED, true);
    }else if (command == "hiddenpower"){
        const int dvs = big(user.mon + InBattle::DVS, 2);
        const int attack = dvs >> 12 & 15;
        const int defense = dvs >> 8 & 15;
        const int speed = dvs >> 4 & 15;
        const int special = dvs & 15;
        const int strong = (special >> 3) | (speed >> 3) << 1 | (defense >> 3) << 2 | (attack >> 3) << 3;
        user.power = (strong * 5 + (special & 3)) / 2 + 31;
        //  Without NORMAL, BIRD and the numbers in between.
        int type = (attack & 3) << 2 | (defense & 3);
        type += 1;
        type += type >= number("BIRD") ? 1 : 0;
        if (type >= number("UNUSED_TYPES")){
            type += number("SPECIAL") - number("UNUSED_TYPES");
        }
        user.type = type;
        damage_numbers(fight);
    }else if (command == "checkfuturesight"){
        return true;
    }else{
        return false;
    }
    return true;
}
void Game::constant_damage(Fight& fight){
    Fighter& user = fight.user();
    const Fighter& target = fight.target();
    const int level = get(user.mon + InBattle::LEVEL);
    if (user.effect == number("EFFECT_LEVEL_DAMAGE")){
        fight.damage = level;
    }else if (user.effect == number("EFFECT_PSYWAVE")){
        fight.damage = 1 + random(std::max(1, level * 3 / 2 - 1));
    }else if (user.effect == number("EFFECT_SUPER_FANG")){
        fight.damage = std::max(1, hp(target) / 2);
    }else if (user.effect == number("EFFECT_REVERSAL")){
        //  Stronger the less HP it has.
        const int part = hp(user) * 48 / std::max(1, full_hp(user));
        const std::vector<int64_t>& powers = table("FlailReversalPower");
        size_t c = 0;
        while (c + 3 < powers.size() && powers[c] < part){
            c += 2;
        }
        user.power = (int)powers[c + 1];
        fight.critical = 0;
        damage_numbers(fight);
        damage_calculation(fight);
        user.power = 1;
    }else{
        fight.damage = user.power;
    }
}


//
//  Commands of a hit
//

Task<void> Game::check_hit(Fight& fight){
    const Fighter& user = fight.user();
    Fighter& target = fight.target();
    const int moved = user.move;
    const auto is = [&](std::initializer_list<const char*> names){
        for (const char* const name : names){
            if (moved == number(name)){
                return true;
            }
        }
        return false;
    };
    bool hits = true;
    const bool dreams = user.effect == number("EFFECT_DREAM_EATER");
    if (dreams && (get(target.mon + InBattle::STATUS) & ASLEEP) == 0){
        hits = false;
    }else if (has(target, States::PROTECT)){
        co_await Frames{40};
        co_await battle_text("ProtectingItselfText");
        co_await Frames{40};
        hits = false;
    }else if (has(target, States::SUBSTITUTE) && (dreams || user.effect == number("EFFECT_LEECH_HIT"))){
        hits = false;
    }else{
        const bool locked = has(target, States::LOCK_ON);
        put(target, States::LOCK_ON, false);
        if (locked && !(has(target, States::FLYING) && is({"EARTHQUAKE", "FISSURE", "MAGNITUDE"}))){
            co_return;
        }
        if (has(target, States::FLYING) && !is({"GUST", "WHIRLWIND", "THUNDER", "TWISTER"})){
            hits = false;
        }else if (has(target, States::UNDERGROUND) && !is({"EARTHQUAKE", "FISSURE", "MAGNITUDE"})){
            hits = false;
        }else if (user.effect == number("EFFECT_THUNDER") && fight.weather == number("WEATHER_RAIN")){
            co_return;
        }else if (has(user, States::X_ACCURACY) || user.effect == number("EFFECT_ALWAYS_HIT")){
            co_return;
        }else{
            int accuracy = user.accuracy;
            const int own = std::clamp(get(user.levels + ACCURACY), 1, 13);
            const int its = std::clamp(get(target.levels + EVASION), 1, 13);
            if (its < own || !has(target, States::IDENTIFIED)){
                const std::vector<int64_t>& parts = table("AccuracyLevelMultipliers");
                for (const int level : {own, 14 - its}){
                    accuracy = std::max<int>(1, accuracy * (int)parts[2 * (size_t)level - 2] / (int)parts[2 * (size_t)level - 1]);
                }
                accuracy = std::min(255, accuracy);
            }
            if (held_effect(target) == number("HELD_BRIGHTPOWDER")){
                accuracy = std::max(0, accuracy - held_number(target));
            }
            hits = accuracy == 255 || random(256) < accuracy;
        }
    }
    if (!hits){
        fight.missed = true;
        if (user.effect != number("EFFECT_JUMP_KICK")){
            fight.damage = 0;
        }
    }
}
//  DoEnemyDamage, DoPlayerDamage
Task<void> Game::do_damage(Fight& fight){
    Fighter& target = fight.target();
    if (fight.damage == 0){
        co_return;
    }
    if (has(target, States::SUBSTITUTE)){
        co_await battle_text("SubTookDamageText");
        target.substitute -= fight.damage;
        if (target.substitute <= 0){
            put(target, States::SUBSTITUTE, false);
            co_await battle_text("SubFadedText");
            Fighter& user = fight.user();
            const int effect = user.effect;
            if (effect != number("EFFECT_MULTI_HIT") && effect != number("EFFECT_DOUBLE_HIT") && effect != number("EFFECT_POISON_MULTI_HIT") && effect != number("EFFECT_TRIPLE_KICK") && effect != number("EFFECT_BEAT_UP")){
                user.effect = 0;
            }
        }
        fight.damage = 0;
        co_return;
    }
    fight.damage = std::min(fight.damage, hp(target));
    target.taken = std::min(0xffff, target.taken + fight.damage);
    co_await hurt(fight, target.enemy, fight.damage);
}
Task<bool> Game::hit_command(Fight& fight, const std::vector<std::string>& commands, const std::string& command){
    Fighter& user = fight.user();
    Fighter& target = fight.target();
    if (command == "checkobedience"){
        if (!co_await obeys(fight)){
            end_move(fight);
        }
    }else if (command == "usedmovetext"){
        user.last_move = user.move;
        user.last_counter = user.move;
        m_text_open = true;
        co_await print(filled("<USER>\nused ") + move(user.move).name + "!");
        co_await Frames{4};
    }else if (command == "doturn"){
        if (user.charging){
            co_return true;
        }
        user.turns++;
        if (user.move == number("STRUGGLE") || has(user, States::IN_LOOP) || has(user, States::RAMPAGE) || has(user, States::BIDE)){
            co_return true;
        }
        const int place = user.mon + InBattle::PP + user.slot;
        if ((get(place) & 63) == 0){
            co_await battle_text(has(user, States::ROLLOUT) || user.power == 0 ? "HasNoPPLeftText" : "NoPPLeftText");
            end_move(fight);
            co_return true;
        }
        set(place, get(place) - 1);
        const int member = party_place(user);
        if (member != 0 && !has(user, States::TRANSFORMED) && get(member + Mon::MOVES + user.slot) == get(user.mon + InBattle::MOVES + user.slot)){
            set(member + Mon::PP + user.slot, get(member + Mon::PP + user.slot) - 1);
        }
    }else if (command == "checkhit"){
        co_await check_hit(fight);
    }else if (command == "moveanim" || command == "moveanimnosub"){
        co_await Frames{fight.missed ? 40 : (get(m_at.wOptions) & 0x80) != 0 ? 20 : 70};
    }else if (command == "movedelay"){
        co_await Frames{40};
    }else if (command == "failuretext"){
        if (!fight.missed){
            co_return true;
        }
        const bool kicks = user.effect == number("EFFECT_JUMP_KICK");
        co_await did_not_work(fight, fight.modifier == 0 ? "DoesntAffectText" : user.effect == number("EFFECT_FUTURE_SIGHT") ? "ButItFailedText" : fight.critical == -1 ? "UnaffectedText" : "AttackMissedText");
        if (kicks && fight.modifier != 0 && fight.damage > 0){
            const int damage = std::max(1, fight.damage / 8);
            co_await battle_text("CrashedText");
            co_await hurt(fight, user.enemy, damage);
        }
        put(user, States::UNDERGROUND, false);
        put(user, States::FLYING, false);
        put(user, States::IN_LOOP, false);
        fight.critical = 0;
        end_move(fight);
    }else if (command == "applydamage"){
        const char* text_after = nullptr;
        if (has(target, States::ENDURE)){
            if (fight.damage >= hp(target)){
                fight.damage = std::max(0, hp(target) - 1);
                text_after = "EnduredText";
            }
        }else if (held_effect(target) == number("HELD_FOCUS_BAND") && chance(held_number(target)) && fight.damage >= hp(target)){
            fight.damage = std::max(0, hp(target) - 1);
            set_word(m_at.wStringBuffer1, item_name(get(target.mon + InBattle::ITEM)), 13);
            text_after = "HungOnText";
        }
        co_await do_damage(fight);
        if (text_after != nullptr){
            co_await battle_text(text_after);
        }
    }else if (command == "criticaltext"){
        if (fight.critical > 0){
            co_await battle_text(fight.critical == 1 ? "CriticalHitText" : "OneHitKOText");
            fight.critical = 0;
        }
        co_await Frames{20};
    }else if (command == "supereffectivetext" || (command == "supereffectivelooptext" && !has(user, States::IN_LOOP))){
        if (fight.modifier != 10){
            co_await battle_text(fight.modifier > 10 ? "SuperEffectiveText" : "NotVeryEffectiveText");
        }
    }else if (command == "supereffectivelooptext"){
        co_return true;
    }else if (command == "checkfaint"){
        if (hp(target) > 0){
            co_return true;
        }
        if (has(target, States::DESTINY_BOND)){
            co_await battle_text("TookDownWithItText");
            co_await hurt(fight, user.enemy, hp(user));
        }
        put(user, States::IN_LOOP, false);
        end_move(fight);
    }else if (command == "buildopponentrage"){
        if (!fight.missed && has(target, States::RAGE)){
            target.rage = std::min(255, target.rage + 1);
            hand_turn(fight, 1 - fight.turn);
            co_await battle_text("RageBuildingText");
            hand_turn(fight, 1 - fight.turn);
        }
    }else if (command == "endloop"){
        if (!has(user, States::IN_LOOP)){
            put(user, States::IN_LOOP, true);
            const int effect = user.effect;
            if (effect == number("EFFECT_POISON_MULTI_HIT") || effect == number("EFFECT_DOUBLE_HIT")){
                user.rolls = 1;
            }else if (effect == number("EFFECT_BEAT_UP")){
                const int others = fight.turn == 0 ? team_size() - 1 : fight.trainer ? get(m_at.wOTPartyCount) - 1 : 0;
                if (others <= 0){
                    put(user, States::IN_LOOP, false);
                    co_return true;
                }
                user.rolls = others;
            }else if (effect == number("EFFECT_TRIPLE_KICK")){
                user.rolls = random(3);
                if (user.rolls == 0){
                    put(user, States::IN_LOOP, false);
                    co_return true;
                }
            }else{
                int more = random(4);
                if (more >= 2){
                    more = random(4);
                }
                user.rolls = more + 1;
            }
            user.hits = user.rolls + 1;
        }else if (--user.rolls <= 0){
            put(user, States::IN_LOOP, false);
            if (user.effect != number("EFFECT_BEAT_UP")){
                co_await print("Hit " + std::to_string(user.hits) + " times!\r");
            }
            co_return true;
        }
        //  Once more from the command "critical".
        size_t back = std::min(fight.at, commands.size()) - 1;
        while (back > 0 && commands[back] != "critical"){
            back--;
        }
        fight.at = back;
        fight.missed = false;
    }else if (command == "recoil"){
        co_await hurt(fight, user.enemy, std::max(1, fight.damage / 4));
        co_await battle_text("RecoilText");
    }else if (command == "draintarget" || command == "eatdream"){
        co_await hurt(fight, user.enemy, -std::max(1, fight.damage / 2));
        co_await battle_text(command == "eatdream" ? "DreamEatenText" : "SuckedHealthText");
    }else if (command == "ohko"){
        fight.damage = 0;
        const int over = get(user.mon + InBattle::LEVEL) - get(target.mon + InBattle::LEVEL);
        if (fight.modifier == 0 || over < 0){
            fight.critical = -1;
            fight.missed = true;
            co_return true;
        }
        user.accuracy = std::min(255, user.accuracy + 2 * over);
        co_await check_hit(fight);
        fight.damage = 0xffff;
        fight.critical = 2;
    }else if (command == "selfdestruct"){
        set(user.mon + InBattle::STATUS, 0);
        put(user, States::LEECH_SEED, false);
        co_await hurt(fight, user.enemy, hp(user));
    }else{
        co_return false;
    }
    co_return true;
}


//
//  Commands that change somebody's state
//

//  The illnesses that come with a hit, or alone ("own": the move is only that).
Task<void> Game::give_status(Fight& fight, int status, bool own){
    Fighter& target = fight.target();
    const int place = target.mon + InBattle::STATUS;
    const std::pair<int, const char*> PREVENTS[] = {
        {POISONED, "HELD_PREVENT_POISON"}, {BURNED, "HELD_PREVENT_BURN"}, {FROZEN, "HELD_PREVENT_FREEZE"}, {ASLEEP, "HELD_PREVENT_SLEEP"}, {PARALYZED, "HELD_PREVENT_PARALYZE"},
    };
    bool prevented = false;
    for (const auto& [which, name] : PREVENTS){
        prevented = prevented || (which == status && held_effect(target) == number(name));
    }
    if (!own){
        if (status == BURNED && !has(target, States::SUBSTITUTE) && (get(place) & FROZEN) != 0){
            set(place, 0);
            write_back(target);
            co_await battle_text("DefrostedOpponentText");
            co_return;
        }
        const bool own_type = (status == BURNED || status == FROZEN) && is_type(target, fight.user().type);
        const bool too_warm = status == FROZEN && fight.weather == number("WEATHER_SUN");
        const bool poisonous = status == POISONED && (is_type(target, number("POISON")) || is_type(target, number("STEEL")));
        if (has(target, States::SUBSTITUTE) || get(place) != 0 || fight.modifier == 0 || prevented || fight.effect_failed || own_type || too_warm || poisonous || (get(target.screens) & SAFEGUARD) != 0){
            co_return;
        }
    }else{
        const bool immune = fight.modifier == 0 || (status == POISONED && (is_type(target, number("POISON")) || is_type(target, number("STEEL"))));
        const char* reason = nullptr;
        if (immune && status != ASLEEP){
            reason = "DoesntAffectText";
        }else if (status == ASLEEP && (get(place) & ASLEEP) != 0){
            reason = "AlreadyAsleepText";
        }else if (status == POISONED && (get(place) & POISONED) != 0){
            reason = "AlreadyPoisonedText";
        }else if (status == PARALYZED && (get(place) & PARALYZED) != 0){
            reason = "AlreadyParalyzedText";
        }else if (prevented){
            set_word(m_at.wStringBuffer1, item_name(get(target.mon + InBattle::ITEM)), 13);
            reason = "ProtectedByText";
        }else if (fight.missed || get(place) != 0 || has(target, States::SUBSTITUTE) || computer_misses(fight)){
            reason = "DidntAffect1Text";
        }
        if (reason != nullptr){
            co_await Frames{40};
            co_await did_not_work(fight, reason);
            co_return;
        }
        co_await Frames{70};
    }
    const bool toxic = fight.user().effect == number("EFFECT_TOXIC") && status == POISONED;
    if (status == ASLEEP){
        //  Two to seven turns, the one in which it wakes up with them.
        set(place, 2 + random(6));
    }else{
        set(place, get(place) | status);
    }
    if (toxic){
        put(target, States::TOXIC, true);
        target.toxic = 0;
    }
    if (status == FROZEN && !opponent_went_first(fight)){
        target.just_frozen = true;
    }
    write_back(target);
    work_out_stats(target);
    draw_battle(fight);
    co_await battle_text(status == ASLEEP ? "FellAsleepText" : toxic ? "BadlyPoisonedText" : status == POISONED ? "WasPoisonedText" : status == BURNED ? "WasBurnedText" : status == FROZEN ? "WasFrozenText" : "ParalyzedText");
    const int turn = fight.turn;
    co_await held_berry(fight, 1 - turn);
    hand_turn(fight, turn);
}
Task<void> Game::confuse(Fight& fight, bool own){
    Fighter& target = fight.target();
    if (own){
        const char* reason = nullptr;
        if (held_effect(target) == number("HELD_PREVENT_CONFUSE")){
            set_word(m_at.wStringBuffer1, item_name(get(target.mon + InBattle::ITEM)), 13);
            reason = "ProtectedByText";
        }else if (has(target, States::CONFUSED)){
            reason = "AlreadyConfusedText";
        }else if (has(target, States::SUBSTITUTE) || fight.missed || computer_misses(fight)){
            reason = "DidntAffect1Text";
        }
        if (reason != nullptr){
            co_await Frames{40};
            co_await did_not_work(fight, reason);
            co_return;
        }
        co_await Frames{70};
    }else if (fight.effect_failed || has(target, States::CONFUSED) || has(target, States::SUBSTITUTE) || (get(target.screens) & SAFEGUARD) != 0 || held_effect(target) == number("HELD_PREVENT_CONFUSE")){
        co_return;
    }
    put(target, States::CONFUSED, true);
    target.confused = 2 + random(4);
    co_await battle_text("BecameConfusedText");
    const int turn = fight.turn;
    co_await held_berry(fight, 1 - turn);
    hand_turn(fight, turn);
}
Task<bool> Game::status_command(Fight& fight, const std::string& command){
    Fighter& user = fight.user();
    Fighter& target = fight.target();
    if (command == "statupmessage"){
        co_await stat_up_message(fight);
    }else if (command == "statdownmessage"){
        co_await stat_down_message(fight);
    }else if (command == "statupfailtext" || command == "statdownfailtext"){
        if (fight.message == 0){
            co_return true;
        }
        const bool up = command == "statupfailtext";
        co_await Frames{40};
        set_word(m_at.wStringBuffer2, stat_name(fight.stat), 13);
        co_await did_not_work(fight, fight.message == 1 ? "ButItFailedText" : up ? "WontRiseAnymoreText" : fight.message == 2 ? "ProtectedByMistText" : "WontDropAnymoreText");
    }else if (command == "checksafeguard"){
        if ((get(target.screens) & SAFEGUARD) != 0){
            fight.missed = true;
            co_await battle_text("SafeguardProtectText");
            end_move(fight);
        }
    }else if (command == "sleeptarget"){
        co_await give_status(fight, ASLEEP, true);
    }else if (command == "poison"){
        co_await give_status(fight, POISONED, true);
    }else if (command == "paralyze"){
        co_await give_status(fight, PARALYZED, true);
    }else if (command == "poisontarget"){
        co_await give_status(fight, POISONED, false);
    }else if (command == "burntarget"){
        co_await give_status(fight, BURNED, false);
    }else if (command == "freezetarget"){
        co_await give_status(fight, FROZEN, false);
    }else if (command == "paralyzetarget"){
        co_await give_status(fight, PARALYZED, false);
    }else if (command == "tristatuschance"){
        fight.effect_failed = has(target, States::SUBSTITUTE) || random(256) >= user.chance;
        const int KINDS[3] = {PARALYZED, FROZEN, BURNED};
        co_await give_status(fight, KINDS[random(3)], false);
    }else if (command == "confuse"){
        co_await confuse(fight, true);
    }else if (command == "confusetarget"){
        co_await confuse(fight, false);
    }else if (command == "allstatsup"){
        for (const int which : {ATTACK, DEFENSE, SPEED, SPECIAL_ATTACK, SPECIAL_DEFENSE}){
            fight.missed = false;
            raise_stat(fight, which, false);
            co_await stat_up_message(fight);
        }
    }else if (command == "charge"){
        if ((get(user.mon + InBattle::STATUS) & ASLEEP) != 0){
            co_await battle_text("ButItFailedText");
            end_move(fight);
            co_return true;
        }
        put(user, States::CHARGED, true);
        put(user, States::FLYING, user.move == number("FLY"));
        put(user, States::UNDERGROUND, user.move == number("DIG"));
        user.last_move = user.move;
        user.last_counter = user.move;
        fight.damage = 0;
        co_await Frames{50};
        const std::pair<const char*, const char*> TEXTS[] = {
            {"RAZOR_WIND", "_BattleMadeWhirlwindText"}, {"SOLARBEAM", "_BattleTookSunlightText"}, {"SKULL_BASH", "_BattleLoweredHeadText"},
            {"SKY_ATTACK", "_BattleGlowingText"}, {"FLY", "_BattleFlewText"}, {"DIG", "_BattleDugText"},
        };
        std::string words = filled("<USER>\n");
        for (const auto& [name, label] : TEXTS){
            if (user.move == number(name)){
                words += words_of(label);
            }
        }
        co_await print(words);
        if (user.effect == number("EFFECT_SKULL_BASH")){
            raise_stat(fight, DEFENSE, false);
            co_await stat_up_message(fight);
        }
        end_move(fight);
    }else if (command == "traptarget"){
        if (fight.missed || target.wrap > 0 || has(target, States::SUBSTITUTE)){
            co_return true;
        }
        target.wrap = 3 + random(4);
        target.wrap_move = user.move;
        const bool crystals = crystal();
        co_await battle_text(user.move == number("BIND") ? "UsedBindText" : user.move == number("WRAP") ? "WrappedByText" : user.move == number("CLAMP") ? "ClampedByText" : !crystals ? "WasTrappedText" : user.move == number("FIRE_SPIN") ? "FireSpinTrapText" : "WhirlpoolTrapText");
    }else if (command == "defrost"){
        if ((get(user.mon + InBattle::STATUS) & FROZEN) != 0){
            set(user.mon + InBattle::STATUS, 0);
            write_back(user);
            co_await battle_text("WasDefrostedText");
        }
    }else{
        co_return false;
    }
    co_return true;
}


}
}
