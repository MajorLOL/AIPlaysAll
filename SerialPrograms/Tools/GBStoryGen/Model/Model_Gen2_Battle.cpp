/*  Game Boy Story Generator: Gold, Silver, Crystal: battles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  After engine/battle/core.asm: who comes, the menus, the order of a turn,
 *  what happens after it, fainting, experience, money, balls.
 *
 */

#include <algorithm>
#include <stdexcept>
#include "Model_Gen2_Battle.h"
#include "Model_Gen2_Game.h"

namespace GBStoryGen{
namespace Gen2{


//
//  Small things
//

const std::vector<int64_t>& Game::table(const char* label) const{
    std::vector<int64_t>& kept = m_tables[label];
    if (kept.empty()){
        kept = text().numbers(text().find(label));
        if (kept.empty()){
            throw std::runtime_error(std::string("a table that the model does not find: ") + label);
        }
        kept.push_back(-1);
    }
    return kept;
}
bool Game::is_in(const char* label, int wanted) const{
    for (const int64_t one : table(label)){
        if (one == -1 || (one & 0xff) == 0xff){
            break;
        }
        if (one == wanted){
            return true;
        }
    }
    return false;
}
bool Game::has(const Fighter& fighter, State state) const{
    return (get(fighter.states[state.byte]) >> state.bit & 1) != 0;
}
void Game::put(Fighter& fighter, State state, bool on){
    const int now = get(fighter.states[state.byte]);
    set(fighter.states[state.byte], on ? now | 1 << state.bit : now & ~(1 << state.bit));
}
int Game::held_effect(const Fighter& fighter) const{
    const int item = get(fighter.mon + InBattle::ITEM);
    return item == 0 || (size_t)item >= m_data->items.size() ? 0 : m_data->items[(size_t)item].held;
}
int Game::held_number(const Fighter& fighter) const{
    const int item = get(fighter.mon + InBattle::ITEM);
    return item == 0 || (size_t)item >= m_data->items.size() ? 0 : m_data->items[(size_t)item].parameter;
}
bool Game::is_type(const Fighter& fighter, int type) const{
    return get(fighter.mon + InBattle::TYPES) == type || get(fighter.mon + InBattle::TYPES + 1) == type;
}
int Game::hp(const Fighter& fighter) const{
    return big(fighter.mon + InBattle::HP, 2);
}
int Game::full_hp(const Fighter& fighter) const{
    return big(fighter.mon + InBattle::MAX_HP, 2);
}
int Game::part_of_hp(const Fighter& fighter, int part) const{
    return std::max(1, full_hp(fighter) / part);
}
int Game::party_place(const Fighter& fighter) const{
    if (!fighter.enemy){
        return mon(get(m_at.wCurBattleMon));
    }
    return get(m_at.wBattleMode) == 2 ? m_at.wOTPartyMons + get(m_at.wCurOTMon) * Mon::LENGTH : 0;
}
//  UpdateBattleMonInParty, UpdateEnemyMonInParty
void Game::write_back(const Fighter& fighter){
    const int place = party_place(fighter);
    if (place == 0 || !fighter.shown){
        return;
    }
    set(place + Mon::LEVEL, get(fighter.mon + InBattle::LEVEL));
    set(place + Mon::STATUS, get(fighter.mon + InBattle::STATUS));
    set_big(place + Mon::HP, 2, hp(fighter));
}
//  Levels, illnesses and badges on the plain stats.
void Game::work_out_stats(Fighter& fighter){
    const std::vector<int64_t>& parts = table("StatLevelMultipliers");
    for (int c = 0; c < 5; c++){
        const size_t level = (size_t)std::clamp(get(fighter.levels + c), 1, 13) - 1;
        const int64_t raised = fighter.plain[c] * parts[2 * level] / std::max<int64_t>(1, parts[2 * level + 1]);
        set_big(fighter.mon + InBattle::STATS + 2 * c, 2, std::clamp<int64_t>(raised, 1, 999));
    }
    const auto lower = [&](int which, int part){
        const int place = fighter.mon + InBattle::STATS + 2 * which;
        set_big(place, 2, std::max(1, big(place, 2) / part));
    };
    const int status = get(fighter.mon + InBattle::STATUS);
    if ((status & PARALYZED) != 0){
        lower(SPEED, 4);
    }
    if ((status & BURNED) != 0){
        lower(ATTACK, 2);
    }
    if (fighter.enemy){
        return;
    }
    const auto raise = [&](const char* flag, int which){
        if (badge(flag)){
            const int place = fighter.mon + InBattle::STATS + 2 * which;
            set_big(place, 2, std::min(999, big(place, 2) + big(place, 2) / 8));
        }
    };
    raise("ENGINE_ZEPHYRBADGE", ATTACK);
    raise("ENGINE_PLAINBADGE", SPEED);
    raise("ENGINE_MINERALBADGE", DEFENSE);
    raise("ENGINE_GLACIERBADGE", SPECIAL_ATTACK);
    raise("ENGINE_GLACIERBADGE", SPECIAL_DEFENSE);
}
void Game::new_states(Fight& fight, Fighter& fighter){
    for (int c = 1; c <= 5; c++){
        set(fighter.states[c], 0);
    }
    set(fighter.disable, 0);
    for (int c = 0; c < 8; c++){
        set(fighter.levels + c, 7);
    }
    Fighter fresh;
    fresh.enemy = fighter.enemy;
    fresh.mon = fighter.mon;
    fresh.levels = fighter.levels;
    std::copy(std::begin(fighter.states), std::end(fighter.states), std::begin(fresh.states));
    fresh.screens = fighter.screens;
    fresh.disable = fighter.disable;
    fresh.light_screen = fighter.light_screen;
    fresh.reflect = fighter.reflect;
    fresh.safeguard = fighter.safeguard;
    fresh.future = fighter.future;
    fresh.future_damage = fighter.future_damage;
    fighter = fresh;
    //  BreakAttraction, and what held the other one.
    Fighter& other = fight.side[fighter.enemy ? 0 : 1];
    put(other, States::IN_LOVE, false);
    put(other, States::CANT_RUN, false);
    other.wrap = 0;
    other.last_counter = 0;
    fighter.last_counter = 0;
}
void Game::hand_turn(Fight& fight, int to){
    fight.turn = to;
    m_enemy_turn = to == 1;
    set(text().address("hBattleTurn"), to);
}

void Game::draw_battle(const Fight& fight){
    clear_area(0, 0, 20, 12);
    const auto bar = [&](const Fighter& fighter, int x, int y){
        put(x, y, 0x60);
        put(x + 1, y, 0x61);
        const int filled = full_hp(fighter) == 0 ? 0 : hp(fighter) * 48 / full_hp(fighter);
        const int shown_part = hp(fighter) > 0 ? std::max(1, filled) : 0;
        for (int c = 0; c < 6; c++){
            put(x + 2 + c, y, 0x62 + std::clamp(shown_part - 8 * c, 0, 8));
        }
        put(x + 8, y, 0x6b);
    };
    const Fighter& foe = fight.side[1];
    if (foe.shown){
        write(1, 0, word(m_at.wEnemyMonNickname, 11));
        put(6, 1, 0x6e);
        write_number(7, 1, get(foe.mon + InBattle::LEVEL), 1);
        bar(foe, 2, 2);
    }
    const Fighter& own = fight.side[0];
    if (own.shown){
        write(10, 7, word(m_at.wBattleMonNickname, 11));
        put(14, 8, 0x6e);
        write_number(15, 8, get(own.mon + InBattle::LEVEL), 1);
        bar(own, 10, 9);
        write_number(11, 10, hp(own), 3);
        put(14, 10, 0xf3);
        write_number(15, 10, full_hp(own), 3);
    }
}
Task<void> Game::hurt(Fight& fight, bool enemy, int damage){
    Fighter& fighter = fight.side[enemy ? 1 : 0];
    const int before = hp(fighter);
    set_big(fighter.mon + InBattle::HP, 2, std::clamp(before - damage, 0, full_hp(fighter)));
    write_back(fighter);
    if (m_trace != nullptr){
        tell((enemy ? "the enemy's " : "") + species(fighter.own_species).name + ": " + std::to_string(before) + " -> " + std::to_string(hp(fighter)) + " HP");
    }
    const int moved = std::abs(before - hp(fighter)) * 48 / std::max(1, full_hp(fighter));
    draw_battle(fight);
    co_await Frames{2 * moved + 6};
}
Task<void> Game::battle_text(std::string label){
    m_text_open = true;
    window_on();
    co_await print_label(std::move(label));
}


//
//  Who comes
//

void Game::load_battle_mon(Fight& fight, bool enemy, int place, const std::string& name){
    Fighter& fighter = fight.side[enemy ? 1 : 0];
    const int kind = get(place);
    set(fighter.mon + InBattle::SPECIES, kind);
    set(fighter.mon + InBattle::ITEM, get(place + Mon::ITEM));
    for (int c = 0; c < 4; c++){
        set(fighter.mon + InBattle::MOVES + c, get(place + Mon::MOVES + c));
        set(fighter.mon + InBattle::PP + c, get(place + Mon::PP + c));
    }
    set(fighter.mon + InBattle::DVS, get(place + Mon::DVS));
    set(fighter.mon + InBattle::DVS + 1, get(place + Mon::DVS + 1));
    set(fighter.mon + InBattle::HAPPINESS, get(place + Mon::HAPPINESS));
    set(fighter.mon + InBattle::LEVEL, get(place + Mon::LEVEL));
    set(fighter.mon + InBattle::STATUS, get(place + Mon::STATUS));
    set(fighter.mon + InBattle::STATUS + 1, 0);
    for (int c = 0; c < 14; c++){
        set(fighter.mon + InBattle::HP + c, get(place + Mon::HP + c));
    }
    set(fighter.mon + InBattle::TYPES, species(kind).types[0]);
    set(fighter.mon + InBattle::TYPES + 1, species(kind).types[1]);
    for (int c = 0; c < 5; c++){
        fighter.plain[c] = big(place + Mon::STATS + 2 * c, 2);
    }
    fighter.dvs = big(place + Mon::DVS, 2);
    fighter.own_species = kind;
    if (enemy){
        //  Its base stats, the catch rate and the experience.
        for (int c = 0; c < 5; c++){
            set(fighter.mon + 0x20 + c, species(kind).base[c]);
        }
        set(fighter.mon + 0x25, species(kind).catch_rate);
        set(fighter.mon + 0x26, species(kind).experience);
    }
    set_word(enemy ? m_at.wEnemyMonNickname : m_at.wBattleMonNickname, name, 11);
    work_out_stats(fighter);
}
Task<void> Game::spikes(Fight& fight, bool enemy){
    Fighter& fighter = fight.side[enemy ? 1 : 0];
    if ((get(fighter.screens) & SPIKES) == 0 || is_type(fighter, number("FLYING"))){
        co_return;
    }
    hand_turn(fight, enemy ? 1 : 0);
    co_await battle_text("BattleText_UserHurtBySpikes");
    co_await hurt(fight, enemy, part_of_hp(fighter, 8));
}
Task<void> Game::send_out(Fight& fight, int member){
    Fighter& own = fight.side[0];
    set(m_at.wCurBattleMon, member);
    fight.participants |= 1 << member;
    new_states(fight, own);
    load_battle_mon(fight, false, mon(member), nickname(member));
    if (held_effect(own) == number("HELD_AMULET_COIN")){
        fight.amulet = true;
    }
    const Fighter& foe = fight.side[1];
    const int left = !foe.shown || hp(foe) == 0 ? 100 : hp(foe) * 25 / std::max(1, full_hp(foe) / 4);
    set_word(m_at.wStringBuffer1, nickname(member), 11);
    co_await print((left >= 70 ? "Go! " : left >= 40 ? "Do it! " : left >= 10 ? "Go for it,\n" : "Your foe's weak!\vGet'm, ") + nickname(member) + "!");
    co_await Frames{40};
    own.shown = true;
    draw_battle(fight);
    co_await Frames{20};
    text_box();
    co_await spikes(fight, false);
}
Task<void> Game::send_out_enemy(Fight& fight, int entry){
    Fighter& foe = fight.side[1];
    set(m_at.wCurOTMon, entry);
    new_states(fight, foe);
    const int place = m_at.wOTPartyMons + entry * Mon::LENGTH;
    load_battle_mon(fight, true, place, species(get(place)).name);
    set(m_at.wCurPartyLevel, get(place + Mon::LEVEL));
    see(get(place), false);
    fight.participants = fight.side[0].shown && hp(fight.side[0]) > 0 ? 1 << get(m_at.wCurBattleMon) : 0;
    tell("the enemy sends " + species(get(place)).name + " L" + std::to_string(get(place + Mon::LEVEL)));
    co_await battle_text("BattleText_EnemySentOut");
    co_await Frames{40};
    foe.shown = true;
    draw_battle(fight);
    co_await Frames{20};
    co_await spikes(fight, true);
}
int Game::next_enemy() const{
    for (int c = 0; c < get(m_at.wOTPartyCount); c++){
        if (big(m_at.wOTPartyMons + c * Mon::LENGTH + Mon::HP, 2) > 0){
            return c;
        }
    }
    return -1;
}
int Game::pick_enemy(const Fight& fight) const{
    //  FindMonInOTPartyToSwitchIntoBattle: one with a move that does much, then
    //  one that is not hurt much, else the next.
    int best = -1;
    int best_score = -100;
    const int own_types[2] = {get(fight.side[0].mon + InBattle::TYPES), get(fight.side[0].mon + InBattle::TYPES + 1)};
    for (int c = 0; c < get(m_at.wOTPartyCount); c++){
        const int place = m_at.wOTPartyMons + c * Mon::LENGTH;
        if (big(place + Mon::HP, 2) == 0 || c == get(m_at.wCurOTMon)){
            continue;
        }
        int score = 0;
        for (int k = 0; k < 4; k++){
            const int known = get(place + Mon::MOVES + k);
            if (known != 0 && move(known).power > 0 && effectiveness(move(known).type, own_types, false) > 10){
                score = 10;
            }
        }
        for (const int type : own_types){
            if (effectiveness(type, species(get(place)).types, false) > 10){
                score -= 5;
            }
        }
        if (score > best_score){
            best_score = score;
            best = c;
        }
    }
    return best >= 0 ? best : next_enemy();
}

void Game::make_enemy_team(Fight& fight){
    const TrainerClass& kind = m_data->trainers[(size_t)fight.trainer_class];
    const int entry = std::clamp(get(m_at.wOtherTrainerID) - 1, 0, std::max(0, (int)kind.trainers.size() - 1));
    if (kind.trainers.empty()){
        note("a trainer class without trainers: " + kind.name);
        return;
    }
    const Trainer& trainer = kind.trainers[(size_t)entry];
    const bool rival = fight.trainer_class == number("RIVAL1") || fight.trainer_class == number("RIVAL2");
    m_foe_name = rival ? word(m_at.wRivalName, 8) : kind.name + " " + trainer.name;
    fight.trainer_items[0] = kind.items[0];
    fight.trainer_items[1] = kind.items[1];
    fight.cleverness = kind.cleverness;
    fight.item_use = kind.item_use;
    const int dvs = kind.dvs[0] << 12 | kind.dvs[1] << 8 | kind.dvs[2] << 4 | kind.dvs[3];
    int count = 0;
    for (const TrainerMon& one : trainer.team){
        const int place = m_at.wOTPartyMons + count * Mon::LENGTH;
        make_mon(place, one.species, one.level, dvs, one.item);
        if (one.own_moves){
            for (int c = 0; c < 4; c++){
                set(place + Mon::MOVES + c, one.moves[c]);
                set(place + Mon::PP + c, one.moves[c] == 0 ? 0 : move(one.moves[c]).pp);
            }
        }
        set(m_at.wOTPartySpecies + count, one.species);
        count++;
        if (count == 6){
            break;
        }
    }
    set(m_at.wOTPartySpecies + count, 0xff);
    set(m_at.wOTPartyCount, count);
    //  By the level of the last one.
    fight.reward = kind.reward * (trainer.team.empty() ? 0 : trainer.team.back().level);
    if (fight.trainer_class == number("RIVAL1")){
        set(m_at.wOTPartyMons + Mon::ITEM, 0);
    }
}
void Game::make_wild(Fight& fight){
    Fighter& foe = fight.side[1];
    const int kind = get(m_at.wTempWildMonSpecies);
    const int level = get(m_at.wCurPartyLevel);
    int item = 0;
    if (fight.kind == number("BATTLETYPE_FORCEITEM")){
        item = species(kind).items[0];
    }else if (!chance(192)){
        item = species(kind).items[chance(20) ? 1 : 0];
    }
    int dvs = random(0x10000);
    if (fight.kind == number("BATTLETYPE_FORCESHINY")){
        dvs = 0xeaaa;
    }
    int roamer = -1;
    if (fight.kind == number("BATTLETYPE_ROAMING")){
        for (int c = 0; c < 3; c++){
            if (get(m_at.wRoamMon1 + 7 * c) == kind){
                roamer = m_at.wRoamMon1 + 7 * c;
            }
        }
        if (roamer >= 0 && get(roamer + 4) != 0){
            dvs = big(roamer + 5, 2);
        }else if (roamer >= 0){
            set_big(roamer + 5, 2, dvs);
        }
    }
    //  (It lies where a trainer's first Pokemon would.)
    const int place = m_at.wOTPartyMons;
    make_mon(place, kind, level, dvs, item);
    if (fight.kind == number("BATTLETYPE_TREE")){
        const int now = time_of_day();
        const bool birds = now == 2 ? kind == number("PIDGEY") || kind == number("SPEAROW") : kind == number("HOOTHOOT") || kind == number("NOCTOWL");
        if (crystal() ? is_in(now == 0 ? "AsleepTreeMonsMorn" : now == 1 ? "AsleepTreeMonsDay" : "AsleepTreeMonsNite", kind) : birds){
            set(place + Mon::STATUS, number("TREEMON_SLEEP_TURNS"));
        }
    }
    if (roamer >= 0){
        if (get(roamer + 4) != 0){
            set_big(place + Mon::HP, 2, get(roamer + 4));
        }else{
            set(roamer + 4, big(place + Mon::HP, 2));
        }
    }
    new_states(fight, foe);
    load_battle_mon(fight, true, place, species(kind).name);
    foe.shown = true;
    see(kind, false);
}


//
//  The player's menus
//

bool Game::locked_in(const Fighter& fighter) const{
    return has(fighter, States::RECHARGE) || has(fighter, States::CHARGED) || has(fighter, States::RAMPAGE) || has(fighter, States::ROLLOUT) || has(fighter, States::BIDE);
}
//  1 FIGHT, 2 PKMN, 3 PACK, 4 RUN
Task<int> Game::battle_menu(Fight& fight){
    draw_battle(fight);
    text_box();
    window_on();
    m_text_open = true;
    const Cells below = m_cells;
    box(8, 12, 19, 17);
    write(10, 14, "FIGHT");
    write(16, 14, "<PK><MN>");
    write(10, 16, "PACK");
    write(16, 16, "RUN");
    Cursor cursor;
    cursor.x = 9;
    cursor.y = 14;
    cursor.rows = 2;
    cursor.cols = 2;
    cursor.across = 6;
    cursor.filter = A;
    const int remembered = std::clamp(get(text().address("wBattleMenuCursorPosition")), 1, 4) - 1;
    cursor.row = remembered / 2 + 1;
    cursor.col = remembered % 2 + 1;
    (void)co_await choose(cursor);
    const int chosen = (cursor.row - 1) * 2 + cursor.col;
    set(text().address("wBattleMenuCursorPosition"), chosen);
    m_cells = below;
    m_dirty = true;
    co_return chosen;
}
//  The slot; -1: B
Task<int> Game::move_menu(Fight& fight){
    Fighter& own = fight.side[0];
    int first = std::clamp(own.slot, 0, 3);
    while (true){
        const Cells below = m_cells;
        int count = 0;
        box(4, 12, 19, 17);
        for (; count < 4 && get(own.mon + InBattle::MOVES + count) != 0; count++){
            write(6, 13 + count, move(get(own.mon + InBattle::MOVES + count)).name);
        }
        for (int c = count; c < 4; c++){
            write(6, 13 + c, "-");
        }
        box(0, 8, 10, 12);
        Cursor cursor;
        cursor.x = 5;
        cursor.y = 13;
        cursor.rows = count;
        cursor.down = 1;
        cursor.flags = 0x2c;
        cursor.filter = A | B | SELECT;
        cursor.row = first < count ? first + 1 : 1;
        const int button = co_await choose(cursor);
        first = cursor.row - 1;
        if (button == SELECT){
            m_cells = below;
            m_dirty = true;
            continue;
        }
        m_cells = below;
        m_dirty = true;
        if (button != A){
            co_return -1;
        }
        if ((get(own.mon + InBattle::PP + first) & 63) == 0){
            co_await battle_text("BattleText_TheresNoPPLeftForThisMove");
            continue;
        }
        if (get(own.disable) >> 4 == first + 1){
            co_await battle_text("BattleText_TheMoveIsDisabled");
            continue;
        }
        co_return first;
    }
}
//  Somebody else of the team; -1: B
Task<int> Game::pick_member(Fight& fight, bool must){
    while (true){
        const Cells below = m_cells;
        const int member = co_await team_menu("Which <PKMN>?");
        int chosen = 1;
        if (member >= 0 && !must){
            //  BattleMonMenu
            chosen = co_await column(11, 11, 19, 17, {"SWITCH", "STATS", "CANCEL"});
            if (chosen == 2){
                co_await stats_screen(member);
            }
        }
        m_cells = below;
        m_dirty = true;
        m_text_open = true;
        if (member < 0){
            if (must){
                continue;
            }
            draw_battle(fight);
            co_return -1;
        }
        if (chosen != 1){
            continue;
        }
        if (member == get(m_at.wCurBattleMon) && fight.side[0].shown){
            co_await battle_text("BattleText_MonIsAlreadyOut");
            continue;
        }
        if (!must && (fight.side[0].wrap > 0 || has(fight.side[1], States::CANT_RUN))){
            co_await battle_text("BattleText_MonCantBeRecalled");
            continue;
        }
        if (is_egg(member)){
            co_await battle_text("BattleText_AnEGGCantBattle");
            continue;
        }
        if (hp_of(member) == 0){
            co_await battle_text("BattleText_TheresNoWillToBattle");
            continue;
        }
        draw_battle(fight);
        text_box();
        co_return member;
    }
}
//  True: away.
Task<bool> Game::run_away(Fight& fight, int own_speed){
    const auto fixed = [&]{
        for (const char* const one : {"BATTLETYPE_TRAP", "BATTLETYPE_CELEBI", "BATTLETYPE_FORCESHINY", "BATTLETYPE_SUICUNE"}){
            if (number(one) != 0 && fight.kind == number(one)){
                return true;
            }
        }
        return false;
    };
    if (fight.trainer){
        co_await battle_text("BattleText_TheresNoEscapeFromTrainerBattle");
        co_return false;
    }
    if (fixed() || has(fight.side[1], States::CANT_RUN) || fight.side[0].wrap > 0){
        co_await battle_text("BattleText_CantEscape");
        co_return false;
    }
    bool away = false;
    if (held_effect(fight.side[0]) == number("HELD_ESCAPE")){
        hand_turn(fight, 0);
        set_word(m_at.wStringBuffer1, item_name(get(fight.side[0].mon + InBattle::ITEM)), 13);
        co_await battle_text("BattleText_UserFledUsingAStringBuffer1");
        away = true;
    }else{
        fight.attempts++;
        const int its_speed = big(fight.side[1].mon + InBattle::STATS + 2 * SPEED, 2);
        const int part = (its_speed / 4) & 0xff;
        const int odds = part == 0 ? 256 : (own_speed * 32 / part) + 30 * (fight.attempts - 1);
        away = own_speed >= its_speed || odds > 255 || random(256) <= odds;
    }
    if (!away){
        fight.action = Fight::ITEM;
        co_await battle_text("BattleText_CantEscape2");
        co_return false;
    }
    fight.result = 2;
    fight.over = true;
    co_await battle_text("BattleText_GotAwaySafely");
    co_return true;
}

//  An item that the battle itself does. False: it had no effect.
Task<bool> Game::battle_item(Fight& fight, int item){
    Fighter& own = fight.side[0];
    const auto is = [&](const char* name){ return item == number(name); };
    set_word(m_at.wStringBuffer2, item_name(item), 13);
    hand_turn(fight, 0);
    if (m_data->items[(size_t)item].pocket == number("BALL")){
        co_return co_await throw_ball(fight, item);
    }
    if (is("POKE_DOLL")){
        if (fight.trainer){
            co_await print_label("_OakThisIsntTheTimeText");
            co_return false;
        }
        (void)take_item(item, 1);
        co_await print_label("_ItemUsedText");
        co_await wait_button(false);
        fight.result = 2;
        fight.over = true;
        co_return true;
    }
    const State state = is("X_ACCURACY") ? States::X_ACCURACY : is("GUARD_SPEC") ? States::MIST : States::FOCUS_ENERGY;
    if (is("X_ACCURACY") || is("GUARD_SPEC") || is("DIRE_HIT")){
        if (has(own, state)){
            co_await print_label("_ItemWontHaveEffectText");
            co_return false;
        }
        put(own, state, true);
        (void)take_item(item, 1);
        co_await print_label("_ItemUsedText");
        co_await wait_button(false);
        co_return true;
    }
    const std::pair<const char*, int> STATS[] = {{"X_ATTACK", ATTACK}, {"X_DEFEND", DEFENSE}, {"X_SPEED", SPEED}, {"X_SPECIAL", SPECIAL_ATTACK}};
    for (const auto& [name, which] : STATS){
        if (is(name)){
            (void)take_item(item, 1);
            co_await print_label("_ItemUsedText");
            co_await wait_button(false);
            fight.missed = false;
            fight.effect_failed = false;
            raise_stat(fight, which, false);
            co_await stat_up_message(fight);
            add_happiness(get(m_at.wCurBattleMon), number("HAPPINESS_USEDXITEM"));
            co_return true;
        }
    }
    if (is("POKE_FLUTE")){
        bool woke = false;
        for (int c = 0; c < team_size(); c++){
            woke = woke || (get(mon(c) + Mon::STATUS) & ASLEEP) != 0;
            set(mon(c) + Mon::STATUS, get(mon(c) + Mon::STATUS) & ~ASLEEP);
        }
        for (Fighter& one : fight.side){
            woke = woke || (get(one.mon + InBattle::STATUS) & ASLEEP) != 0;
            set(one.mon + InBattle::STATUS, get(one.mon + InBattle::STATUS) & ~ASLEEP);
        }
        co_await print_label(woke ? "_AllSleepingMonWokeUpText" : "_PlayedFluteText");
        co_return true;
    }
    note("an item in battle: " + item_name(item));
    co_await print_label("_OakThisIsntTheTimeText");
    co_return false;
}

Task<bool> Game::throw_ball(Fight& fight, int ball){
    Fighter& foe = fight.side[1];
    const auto is = [&](const char* name){ return ball == number(name); };
    if (fight.trainer){
        co_await print_label("_BallBlockedText");
        co_await print_label("_BallDontBeAThiefText");
        (void)take_item(ball, 1);
        co_return true;
    }
    if (team_size() == 6 && sram(m_at.sBoxCount) >= 20){
        co_await print_label("_BallBoxFullText");
        co_return false;
    }
    co_await print_label("_ItemUsedText");
    int rate = get(foe.mon + 0x25);
    const int kind = foe.own_species;
    const int own_level = get(fight.side[0].mon + InBattle::LEVEL);
    const int its_level = get(foe.mon + InBattle::LEVEL);
    const auto times = [&](int by, int over){ rate = std::min(255, rate * by / over); };
    if (is("ULTRA_BALL")){
        times(2, 1);
    }else if (is("GREAT_BALL") || is("PARK_BALL") || is("SAFARI_BALL")){
        times(3, 2);
    }else if (is("LURE_BALL")){
        times(fight.kind == number("BATTLETYPE_FISH") ? 3 : 1, 1);
    }else if (is("FAST_BALL")){
        //  (Only the first one of each of the three lists counts.)
        for (const char* const list : {"SometimesFleeMons", "OftenFleeMons", "AlwaysFleeMons"}){
            if (table(list)[0] == kind){
                times(4, 1);
                break;
            }
        }
    }else if (is("LEVEL_BALL")){
        times(own_level / 4 > its_level ? 8 : own_level / 2 > its_level ? 4 : own_level > its_level ? 2 : 1, 1);
    }else if (is("LOVE_BALL")){
        const int own_gender = gender_of(get(fight.side[0].mon), fight.side[0].dvs);
        times(get(fight.side[0].mon) == kind && own_gender != 2 && own_gender == gender_of(kind, foe.dvs) ? 8 : 1, 1);
    }else if (is("HEAVY_BALL")){
        note("the HEAVY BALL's weight: as if it were a light one");
        rate = std::max(1, rate - 20);
    }
    if (!is("LEVEL_BALL")){
        int most = 3 * full_hp(foe);
        int now = 2 * hp(foe);
        if (most > 255){
            most = most / 4 & 0xff;
            now = std::max(1, now / 4 & 0xff);
        }
        rate = std::max(1, rate * (most - now) / std::max(1, most));
        const int status = get(foe.mon + InBattle::STATUS);
        rate = std::min(255, rate + ((status & (FROZEN | ASLEEP)) != 0 ? 10 : 0));
    }
    const bool caught_it = is("MASTER_BALL") || random(256) <= rate;
    co_await Frames{20};
    int wobbles = 0;
    if (!caught_it){
        const std::vector<int64_t>& odds = table("WobbleProbabilities");
        size_t row = 0;
        while (row + 3 < odds.size() && odds[row] < rate){
            row += 2;
        }
        while (wobbles < 3 && random(256) < odds[row + 1]){
            wobbles++;
        }
    }
    co_await Frames{80 + 40 * (caught_it ? 3 : wobbles)};
    if (!caught_it){
        (void)take_item(ball, 1);
        tell("the ball did not catch " + species(kind).name);
        const char* const TEXTS[4] = {"_BallBrokeFreeText", "_BallAppearedCaughtText", "_BallAlmostHadItText", "_BallSoCloseText"};
        co_await print_label(TEXTS[wobbles]);
        co_return true;
    }
    co_await print("Gotcha! " + word(m_at.wEnemyMonNickname, 11) + "\nwas caught!");
    co_await Frames{90};
    co_await wait_button(true);
    (void)take_item(ball, 1);
    tell("caught " + species(kind).name + " L" + std::to_string(its_level));
    fight.caught = kind;
    const bool known = caught(kind);
    see(kind, true);
    if (!known && engine_flag(number("ENGINE_POKEDEX"))){
        co_await print_label("_NewDexDataText");
        //  The page of the Pokedex.
        clear_screen();
        write(9, 3, species(kind).name);
        co_await wait_button(false);
        clear_screen();
        co_await Frames{10};
        co_await wait_button(false);
    }
    //  As it was met, with the HP that it has now.
    const int place = m_at.wOTPartyMons;
    set(place, kind);
    set(place + Mon::STATUS, get(foe.mon + InBattle::STATUS));
    set_big(place + Mon::HP, 2, hp(foe));
    if (team_size() < 6){
        const int member = team_size();
        for (int c = 0; c < Mon::LENGTH; c++){
            set(mon(member) + c, get(place + c));
        }
        set(mon(member) + Mon::ID, get(m_at.wPlayerID));
        set(mon(member) + Mon::ID + 1, get(m_at.wPlayerID + 1));
        if (is("FRIEND_BALL")){
            set(mon(member) + Mon::HAPPINESS, 200);
        }
        set(m_at.wPartySpecies + member, kind);
        set(m_at.wPartySpecies + member + 1, 0xff);
        set(m_at.wPartyCount, member + 1);
        set_word(m_at.wPartyMonNicknames + 11 * member, species(kind).name, 11);
        set_word(m_at.wPartyMonOTs + 11 * member, player_name(), 11);
        if (co_await wants_a_name(species(kind).name)){
            co_await name_new(m_at.wPartyMonNicknames + 11 * member, species(kind).name);
        }
    }else{
        set(place + Mon::ID, get(m_at.wPlayerID));
        set(place + Mon::ID + 1, get(m_at.wPlayerID + 1));
        (void)send_to_box(place, species(kind).name);
        if (co_await wants_a_name(species(kind).name)){
            co_await name_new(text().address("wMonOrItemNameBuffer"), species(kind).name);
        }
        co_await print_label("_BallSentToPCText");
    }
    fight.result = 0;
    fight.over = true;
    co_return true;
}

//  What the player does in this turn. (An item or another Pokemon: done here.)
Task<void> Game::choose_action(Fight& fight){
    Fighter& own = fight.side[0];
    fight.action = Fight::MOVE;
    if (locked_in(own)){
        co_return;
    }
    while (!fight.over){
        own.switches = false;
        const int chosen = co_await battle_menu(fight);
        if (chosen == 1){
            fight.attempts = 0;
            if (has(own, States::ENCORED)){
                own.move = own.last_move;
                co_return;
            }
            bool any = false;
            for (int c = 0; c < 4; c++){
                any = any || (get(own.mon + InBattle::MOVES + c) != 0 && (get(own.mon + InBattle::PP + c) & 63) != 0 && get(own.disable) >> 4 != c + 1);
            }
            if (!any){
                co_await battle_text("BattleText_MonHasNoMovesLeft");
                co_await Frames{60};
                own.move = number("STRUGGLE");
                co_return;
            }
            const int slot = co_await move_menu(fight);
            if (slot >= 0){
                own.slot = slot;
                own.move = get(own.mon + InBattle::MOVES + slot);
                co_return;
            }
        }else if (chosen == 2){
            const Cells below = m_cells;
            const int member = co_await pick_member(fight, false);
            m_cells = below;
            m_dirty = true;
            if (member < 0){
                continue;
            }
            fight.action = Fight::SWITCH;
            own.switches = true;
            write_back(own);
            co_await print(word(m_at.wBattleMonNickname, 11) + ",\nthat's enough!\vCome back!");
            co_await Frames{30};
            own.shown = false;
            draw_battle(fight);
            co_await send_out(fight, member);
            co_return;
        }else if (chosen == 3){
            const Cells below = m_cells;
            const int item = co_await bag(true);
            m_cells = below;
            m_dirty = true;
            m_text_open = true;
            window_on();
            //  An item can have changed the one who fights.
            work_out_stats(own);
            draw_battle(fight);
            if (item == 0){
                continue;
            }
            if (item > 0){
                text_box();
                const bool done = co_await battle_item(fight, item);
                if (!done){
                    continue;
                }
            }
            fight.action = Fight::ITEM;
            co_return;
        }else if (chosen == 4){
            const bool away = co_await run_away(fight, big(own.mon + InBattle::STATS + 2 * SPEED, 2));
            if (away || fight.action != Fight::MOVE){
                co_return;
            }
        }
    }
}


//
//  A turn
//

bool Game::player_goes_first(Fight& fight){
    if (fight.action != Fight::MOVE){
        return true;
    }
    const auto priority = [&](const Fighter& fighter){
        const std::vector<int64_t>& list = table("MoveEffectPriorities");
        if (fighter.move == number("VITAL_THROW")){
            return 0;
        }
        for (size_t c = 0; c + 1 < list.size() && list[c] != -1; c += 2){
            if (list[c] == move(fighter.move).effect){
                return (int)list[c + 1];
            }
        }
        return 1;
    };
    const Fighter& own = fight.side[0];
    const Fighter& foe = fight.side[1];
    const int mine = priority(own);
    const int its = priority(foe);
    if (mine != its){
        return mine > its;
    }
    const int claw = number("HELD_QUICK_CLAW");
    if (held_effect(foe) == claw && chance(held_number(foe))){
        return false;
    }
    if (held_effect(own) == claw && chance(held_number(own))){
        return true;
    }
    const int own_speed = big(own.mon + InBattle::STATS + 2 * SPEED, 2);
    const int its_speed = big(foe.mon + InBattle::STATS + 2 * SPEED, 2);
    return own_speed == its_speed ? chance(128) : own_speed > its_speed;
}
Task<void> Game::take_turn(Fight& fight, int who){
    hand_turn(fight, who);
    put(fight.user(), States::DESTINY_BOND, false);
    if (who == 1 || fight.action == Fight::MOVE){
        co_await use_move(fight);
    }
    hand_turn(fight, who);
    put(fight.target(), States::PROTECT, false);
    put(fight.target(), States::ENDURE, false);
    put(fight.target(), States::DESTINY_BOND, false);
}
//  ResidualDamage: what hurts the one who had the turn.
Task<void> Game::after_turn(Fight& fight, int who){
    hand_turn(fight, who);
    Fighter& fighter = fight.user();
    const bool enemy = who == 1;
    if (hp(fighter) == 0){
        co_return;
    }
    const int status = get(fighter.mon + InBattle::STATUS);
    if ((status & (POISONED | BURNED)) != 0){
        co_await battle_text((status & BURNED) != 0 ? "HurtByBurnText" : "HurtByPoisonText");
        int damage = part_of_hp(fighter, 8);
        if (has(fighter, States::TOXIC)){
            damage = part_of_hp(fighter, 16) * ++fighter.toxic;
        }
        co_await hurt(fight, enemy, damage);
    }
    if (hp(fighter) > 0 && has(fighter, States::LEECH_SEED)){
        const int damage = std::min(hp(fighter), part_of_hp(fighter, 8));
        co_await hurt(fight, enemy, damage);
        co_await hurt(fight, !enemy, -damage);
        co_await battle_text("LeechSeedSapsText");
    }
    if (hp(fighter) > 0 && has(fighter, States::NIGHTMARE)){
        co_await hurt(fight, enemy, part_of_hp(fighter, 4));
        co_await battle_text("HasANightmareText");
    }
    if (hp(fighter) > 0 && has(fighter, States::CURSE)){
        co_await hurt(fight, enemy, part_of_hp(fighter, 4));
        co_await battle_text("HurtByCurseText");
    }
}

//  Somebody has no HP left. True: this turn is over.
Task<bool> Game::check_faints(Fight& fight){
    Fighter& own = fight.side[0];
    Fighter& foe = fight.side[1];
    if (fight.over || fight.forced){
        co_return true;
    }
    const bool foe_fell = foe.shown && hp(foe) == 0;
    const bool own_fell = own.shown && hp(own) == 0;
    if (!foe_fell && !own_fell){
        co_return false;
    }
    write_back(own);
    write_back(foe);
    if (own_fell){
        const int member = get(m_at.wCurBattleMon);
        fight.participants &= ~(1 << member);
        own.shown = false;
        draw_battle(fight);
        tell(nickname(member) + " faints");
        co_await battle_text("BattleText_MonFainted");
        add_happiness(member, get(foe.mon + InBattle::LEVEL) >= get(mon(member) + Mon::LEVEL) + 30 ? number("HAPPINESS_BEATENBYSTRONGFOE") : number("HAPPINESS_FAINTED"));
        fight.result = 1;
    }
    if (foe_fell){
        foe.shown = false;
        draw_battle(fight);
        tell("the enemy's " + species(foe.own_species).name + " faints");
        co_await battle_text("BattleText_EnemyMonFainted");
        if (able_members() > 0){
            fight.result = 0;
            co_await gain_experience(fight);
        }
        put(own, States::CANT_RUN, false);
        own.wrap = 0;
        put(own, States::IN_LOVE, false);
    }
    if (able_members() == 0){
        fight.result = 1;
        fight.over = true;
        if (fight.kind == number("BATTLETYPE_CANLOSE") && m_loss_text >= 0){
            clear_area(0, 0, 20, 12);
            co_await Frames{40};
            co_await print(words_of(m_loss_text));
            co_await wait_button(false);
        }
        co_return true;
    }
    if (foe_fell && !fight.trainer){
        fight.over = true;
        co_return true;
    }
    if (foe_fell && next_enemy() < 0){
        co_await win_trainer(fight);
        fight.over = true;
        co_return true;
    }
    int member = -1;
    if (own_fell){
        if (!fight.trainer){
            co_await battle_text("BattleText_UseNextMon");
            const bool next = co_await yes_no(1, 7);
            if (!next){
                //  With the speed of the first one of the team.
                if (co_await run_away(fight, big(mon(0) + Mon::STATS + 2 * SPEED, 2))){
                    co_return true;
                }
            }
        }
        text_box();
        member = co_await pick_member(fight, true);
        co_await send_out(fight, member);
    }
    if (foe_fell){
        const int next = pick_enemy(fight);
        const bool may_shift = (get(m_at.wOptions) & 0x40) == 0 && !own_fell && able_members() > 1;
        if (may_shift){
            set_word(m_at.wEnemyMonNickname, species(get(m_at.wOTPartyMons + next * Mon::LENGTH)).name, 11);
            co_await battle_text("BattleText_EnemyIsAboutToUseWillPlayerChangeMon");
            if (co_await yes_no(1, 7)){
                const int chosen = co_await pick_member(fight, false);
                if (chosen >= 0){
                    write_back(own);
                    own.shown = false;
                    co_await send_out_enemy(fight, next);
                    co_await send_out(fight, chosen);
                    co_return true;
                }
            }
        }
        co_await send_out_enemy(fight, next);
        if (member >= 0){
            fight.participants = 1 << member;
        }
    }
    co_return true;
}

//  HandleBetweenTurnEffects. True: over, or somebody fell.
Task<bool> Game::round_end(Fight& fight){
    for (int who = 0; who < 2; who++){
        Fighter& fighter = fight.side[who];
        if (fighter.future > 0 && --fighter.future == 1){
            fighter.future = 0;
            hand_turn(fight, who);
            co_await battle_text("BattleText_TargetWasHitByFutureSight");
            co_await hurt(fight, who == 0, fighter.future_damage);
        }
    }
    if (co_await check_faints(fight)){
        co_return true;
    }
    if (fight.weather != 0){
        const char* const GOES_ON[] = {"BattleText_RainContinuesToFall", "BattleText_TheSunlightIsStrong", "BattleText_TheSandstormRages"};
        const char* const ENDS[] = {"BattleText_TheRainStopped", "BattleText_TheSunlightFaded", "BattleText_TheSandstormSubsided"};
        const bool ends = --fight.weather_turns == 0;
        co_await battle_text((ends ? ENDS : GOES_ON)[fight.weather - 1]);
        if (ends){
            fight.weather = 0;
            set(m_at.wBattleWeather, 0);
        }else if (fight.weather == number("WEATHER_SANDSTORM")){
            for (int who = 0; who < 2; who++){
                const Fighter& fighter = fight.side[who];
                if (has(fighter, States::UNDERGROUND) || is_type(fighter, number("ROCK")) || is_type(fighter, number("GROUND")) || is_type(fighter, number("STEEL"))){
                    continue;
                }
                hand_turn(fight, who);
                co_await hurt(fight, who == 1, part_of_hp(fighter, 8));
                co_await battle_text("SandstormHitsText");
            }
        }
    }
    if (co_await check_faints(fight)){
        co_return true;
    }
    for (int who = 0; who < 2; who++){
        Fighter& fighter = fight.side[who];
        if (fighter.wrap == 0 || has(fighter, States::SUBSTITUTE)){
            continue;
        }
        hand_turn(fight, who);
        set_word(m_at.wStringBuffer1, move(fighter.wrap_move).name, 13);
        if (--fighter.wrap == 0){
            co_await battle_text("BattleText_UserWasReleasedFromStringBuffer1");
        }else{
            co_await hurt(fight, who == 1, part_of_hp(fighter, 16));
            co_await battle_text("BattleText_UsersHurtByStringBuffer1");
        }
    }
    if (co_await check_faints(fight)){
        co_return true;
    }
    for (int who = 0; who < 2; who++){
        Fighter& fighter = fight.side[who];
        if (has(fighter, States::PERISH)){
            hand_turn(fight, who);
            set(text().address("wTextDecimalByte"), --fighter.perish);
            co_await battle_text("PerishCountText");
            if (fighter.perish == 0){
                put(fighter, States::PERISH, false);
                co_await hurt(fight, who == 1, hp(fighter));
            }
        }
    }
    if (co_await check_faints(fight)){
        co_return true;
    }
    for (int who = 0; who < 2; who++){
        Fighter& fighter = fight.side[who];
        if (held_effect(fighter) == number("HELD_LEFTOVERS") && hp(fighter) < full_hp(fighter)){
            co_await hurt(fight, who == 1, -part_of_hp(fighter, 16));
            hand_turn(fight, 1 - who);
            set_word(m_at.wStringBuffer1, item_name(get(fighter.mon + InBattle::ITEM)), 13);
            co_await battle_text("BattleText_TargetRecoveredWithItem");
        }
    }
    for (int who = 0; who < 2; who++){
        Fighter& fighter = fight.side[who];
        if ((get(fighter.mon + InBattle::STATUS) & FROZEN) != 0 && !fighter.just_frozen && chance(25)){
            set(fighter.mon + InBattle::STATUS, 0);
            write_back(fighter);
            hand_turn(fight, 1 - who);
            co_await battle_text("DefrostedOpponentText");
        }
        fighter.just_frozen = false;
    }
    for (int who = 0; who < 2; who++){
        Fighter& fighter = fight.side[who];
        const int screens = get(fighter.screens);
        hand_turn(fight, who);
        set_word(m_at.wStringBuffer1, who == 0 ? "Your" : "Enemy", 11);
        if ((screens & SAFEGUARD) != 0 && --fighter.safeguard == 0){
            set(fighter.screens, get(fighter.screens) & ~SAFEGUARD);
            co_await battle_text("BattleText_SafeguardFaded");
        }
        if ((screens & LIGHT_SCREEN) != 0 && --fighter.light_screen == 0){
            set(fighter.screens, get(fighter.screens) & ~LIGHT_SCREEN);
            co_await battle_text("BattleText_MonsLightScreenFell");
        }
        if ((screens & REFLECT) != 0 && --fighter.reflect == 0){
            set(fighter.screens, get(fighter.screens) & ~REFLECT);
            co_await battle_text("BattleText_MonsReflectFaded");
        }
    }
    for (int who = 0; who < 2; who++){
        co_await held_berry(fight, who);
    }
    for (int who = 0; who < 2; who++){
        Fighter& fighter = fight.side[who];
        if (has(fighter, States::ENCORED) && (--fighter.encore <= 0 || (get(fighter.mon + InBattle::PP + fighter.slot) & 63) == 0)){
            put(fighter, States::ENCORED, false);
            hand_turn(fight, 1 - who);
            co_await battle_text("BattleText_TargetsEncoreEnded");
        }
    }
    write_back(fight.side[0]);
    write_back(fight.side[1]);
    co_return false;
}
//  The berries that a Pokemon eats by itself.
Task<void> Game::held_berry(Fight& fight, int who){
    Fighter& fighter = fight.side[who];
    const int item = get(fighter.mon + InBattle::ITEM);
    if (item == 0 || hp(fighter) == 0){
        co_return;
    }
    const int effect = held_effect(fighter);
    const auto eat = [&]{
        set(fighter.mon + InBattle::ITEM, 0);
        const int place = party_place(fighter);
        if (place != 0){
            set(place + Mon::ITEM, 0);
        }
        set_word(m_at.wStringBuffer1, item_name(item), 13);
    };
    if (effect == number("HELD_BERRY") && hp(fighter) * 2 < full_hp(fighter)){
        const int more = held_number(fighter);
        eat();
        co_await hurt(fight, who == 1, -more);
        hand_turn(fight, 1 - who);
        co_await battle_text("RecoveredUsingText");
        co_return;
    }
    const int status = get(fighter.mon + InBattle::STATUS);
    const std::pair<const char*, int> CURES[] = {
        {"HELD_HEAL_POISON", POISONED}, {"HELD_HEAL_FREEZE", FROZEN}, {"HELD_HEAL_BURN", BURNED}, {"HELD_HEAL_SLEEP", ASLEEP}, {"HELD_HEAL_PARALYZE", PARALYZED},
        {"HELD_HEAL_STATUS", 0x7f},
    };
    for (const auto& [name, cures] : CURES){
        if (effect == number(name) && (status & cures) != 0){
            eat();
            set(fighter.mon + InBattle::STATUS, 0);
            put(fighter, States::TOXIC, false);
            put(fighter, States::NIGHTMARE, false);
            write_back(fighter);
            work_out_stats(fighter);
            hand_turn(fight, 1 - who);
            co_await battle_text("RecoveredUsingText");
            co_return;
        }
    }
    if ((effect == number("HELD_HEAL_STATUS") || effect == number("HELD_HEAL_CONFUSION")) && has(fighter, States::CONFUSED)){
        eat();
        put(fighter, States::CONFUSED, false);
        hand_turn(fight, 1 - who);
        co_await battle_text("BattleText_ItemHealedConfusion");
    }
}


//
//  Winning
//

Task<void> Game::gain_experience(Fight& fight){
    const Fighter& foe = fight.side[1];
    const int kind = foe.own_species;
    int holders = 0;
    for (int c = 0; c < team_size(); c++){
        if (able(c) && get(mon(c) + Mon::ITEM) == number("EXP_SHARE")){
            holders |= 1 << c;
        }
    }
    int own_part[6];
    for (int c = 0; c < 5; c++){
        own_part[c] = species(kind).base[c];
    }
    own_part[5] = species(kind).experience;
    if (holders != 0){
        for (int& one : own_part){
            one /= 2;
        }
    }
    for (int turn = 0; turn < (holders != 0 ? 2 : 1); turn++){
        const int who = turn == 0 ? fight.participants : holders;
        int sharing = 0;
        for (int c = 0; c < 6; c++){
            sharing += who >> c & 1;
        }
        int part[6];
        for (int c = 0; c < 6; c++){
            part[c] = own_part[c] / std::max(1, sharing);
        }
        for (int member = 0; member < team_size(); member++){
            if ((who >> member & 1) == 0 || !able(member)){
                continue;
            }
            const int place = mon(member);
            for (int c = 0; c < 5; c++){
                const int at = place + Mon::STAT_EXP + 2 * c;
                set_big(at, 2, std::min(0xffff, big(at, 2) + part[c] * (get(place + Mon::POKERUS) != 0 ? 2 : 1)));
            }
            int gained = part[5] * get(foe.mon + InBattle::LEVEL) / 7;
            const auto boost = [&]{ gained += gained / 2; };
            const bool traded = get16(place + Mon::ID) != get16(m_at.wPlayerID);
            if (traded){
                boost();
            }
            if (fight.trainer){
                boost();
            }
            if (get(place + Mon::ITEM) == number("LUCKY_EGG")){
                boost();
            }
            gained &= 0xffff;
            text_box();
            co_await print(nickname(member) + " gained\n" + (traded ? "a boosted\v" : "") + std::to_string(gained) + " EXP. Points!\r");
            const int own_kind = get(place);
            const int most = experience_for(own_kind, 100);
            const int now = std::min(most, big(place + Mon::EXP, 3) + gained);
            set_big(place + Mon::EXP, 3, now);
            const int before = get(place + Mon::LEVEL);
            const int after = level_for(own_kind, now);
            const bool fights = member == get(m_at.wCurBattleMon) && fight.side[0].shown;
            co_await Frames{fights ? 40 : 8};
            if (before >= 100 || after <= before){
                continue;
            }
            set(place + Mon::LEVEL, after);
            write_stats(place, true);
            tell(nickname(member) + " grows to level " + std::to_string(after));
            if (fights){
                Fighter& own = fight.side[0];
                set(own.mon + InBattle::LEVEL, after);
                set_big(own.mon + InBattle::HP, 2, hp_of(member));
                set_big(own.mon + InBattle::MAX_HP, 2, big(place + Mon::MAX_HP, 2));
                if (!has(own, States::TRANSFORMED)){
                    for (int c = 0; c < 5; c++){
                        own.plain[c] = big(place + Mon::STATS + 2 * c, 2);
                    }
                }
                work_out_stats(own);
                draw_battle(fight);
            }
            add_happiness(member, number("HAPPINESS_GAINLEVEL"));
            set_word(m_at.wStringBuffer1, nickname(member), 11);
            set(m_at.wCurPartyLevel, after);
            co_await print(nickname(member) + " grew to\nlevel " + std::to_string(after) + "!\r");
            const Cells below = m_cells;
            box(9, 0, 19, 11);
            const char* const NAMES[5] = {"ATTACK", "DEFENSE", "SPEED", "SPCL.ATK", "SPCL.DEF"};
            for (int c = 0; c < 5; c++){
                const int row = c == 2 ? 4 : c < 2 ? c : c - 1;
                write(11, 1 + 2 * row, NAMES[c]);
                write_number(15, 2 + 2 * row, big(place + Mon::STATS + 2 * c, 2), 3);
            }
            co_await Frames{30};
            co_await wait_button(true);
            m_cells = below;
            m_dirty = true;
            for (int level = before + 1; level <= after; level++){
                co_await learn_by_level(member, own_kind, level);
            }
            if (fights && !has(fight.side[0], States::TRANSFORMED)){
                for (int c = 0; c < 4; c++){
                    set(fight.side[0].mon + InBattle::MOVES + c, get(place + Mon::MOVES + c));
                    set(fight.side[0].mon + InBattle::PP + c, get(place + Mon::PP + c));
                }
            }
            fight.leveled |= 1 << member;
        }
    }
    fight.participants = fight.side[0].shown && hp(fight.side[0]) > 0 ? 1 << get(m_at.wCurBattleMon) : 0;
}
Task<void> Game::win_trainer(Fight& fight){
    tell("defeated " + m_foe_name);
    co_await battle_text("BattleText_EnemyWasDefeated");
    clear_area(0, 0, 20, 12);
    co_await Frames{40};
    if (fight.kind == number("BATTLETYPE_CANLOSE")){
        restore_all();
    }
    if (m_win_text >= 0){
        co_await print(words_of(m_win_text));
        co_await wait_button(false);
    }
    const int reward = fight.reward * (fight.amulet ? 2 : 1);
    const int moms = big(m_at.wMomsMoney, 3);
    const int saves = moms >= 999999 ? 0 : get(m_at.wMomSavingMoney) & 3;
    const int part = saves == 3 ? 4 : saves;
    set_big(m_at.wMomsMoney, 3, std::min(999999, moms + part * reward));
    set_money(money() + (4 - part) * reward);
    set_big(text().address("wBattleReward"), 3, 4 * reward);
    co_await battle_text(part == 0 ? "GotMoneyForWinningText" : part == 1 ? "SentSomeToMomText" : part == 2 ? "SentHalfToMomText" : "SentAllToMomText");
}


//
//  From the beginning to the end
//

Task<void> Game::battle(){
    Fight fight;
    Fighter& own = fight.side[0];
    Fighter& foe = fight.side[1];
    foe.enemy = true;
    own.mon = m_at.wBattleMon;
    foe.mon = m_at.wEnemyMon;
    own.levels = m_at.wPlayerStatLevels;
    foe.levels = m_at.wEnemyStatLevels;
    const int own_states[5] = {m_at.wPlayerSubStatus1, m_at.wPlayerSubStatus2, m_at.wPlayerSubStatus3, m_at.wPlayerSubStatus4, m_at.wPlayerSubStatus5};
    const int its_states[5] = {m_at.wEnemySubStatus1, m_at.wEnemySubStatus2, m_at.wEnemySubStatus3, m_at.wEnemySubStatus4, m_at.wEnemySubStatus5};
    for (int c = 0; c < 5; c++){
        own.states[c + 1] = own_states[c];
        foe.states[c + 1] = its_states[c];
    }
    own.screens = m_at.wPlayerScreens;
    foe.screens = m_at.wEnemyScreens;
    own.disable = m_at.wPlayerDisableCount;
    foe.disable = m_at.wEnemyDisableCount;
    set(own.screens, 0);
    set(foe.screens, 0);
    set(m_at.wBattleWeather, 0);
    fight.kind = get(m_at.wBattleType);
    fight.trainer = m_trainer_battle && get(m_at.wOtherTrainerClass) != 0;
    fight.trainer_class = fight.trainer ? get(m_at.wOtherTrainerClass) : 0;
    set(m_at.wBattleResult, 0);
    if (able_members() == 0){
        note("a battle without anybody who can fight");
        set(m_at.wBattleResult, 1);
        co_return;
    }

    //  The screen closes over the map.
    close_text();
    co_await Frames{70};
    m_text_open = true;
    window_on();
    clear_area(0, 0, 20, 18);
    if (fight.trainer){
        make_enemy_team(fight);
        set(m_at.wBattleMode, 2);
        tell("battle with " + m_foe_name);
        if (is_in("GymLeaders", fight.trainer_class)){
            for (int c = 0; c < team_size(); c++){
                if (able(c)){
                    add_happiness(c, number("HAPPINESS_GYMBATTLE"));
                }
            }
        }
    }else{
        make_wild(fight);
        set(m_at.wBattleMode, 1);
        tell("wild " + species(foe.own_species).name + " L" + std::to_string(get(foe.mon + InBattle::LEVEL)));
        m_foe_name = "Enemy";
    }
    draw_battle(fight);
    co_await Frames{100};
    co_await battle_text(
        fight.trainer ? "WantsToBattleText" :
        fight.kind == number("BATTLETYPE_FISH") ? "HookedPokemonAttackedText" :
        fight.kind == number("BATTLETYPE_TREE") ? "PokemonFellFromTreeText" : "WildPokemonAppearedText"
    );
    if (fight.trainer){
        co_await send_out_enemy(fight, 0);
    }
    co_await Frames{40};
    int first = 0;
    while (first < team_size() - 1 && !able(first)){
        first++;
    }
    co_await send_out(fight, first);

    int rounds = 0;
    while (!fight.over && !fight.forced){
        if (++rounds > 2000){
            note("a battle without an end");
            break;
        }
        fight.damage = 0;
        choose_enemy_move(fight);
        set(m_at.wPlayerRolloutCount, own.rolls);
        set(m_at.wEnemyRolloutCount, foe.rolls);
        set(m_at.wPlayerFuryCutterCount, own.fury);
        set(m_at.wEnemyFuryCutterCount, foe.fury);
        co_await choose_action(fight);
        if (fight.over){
            break;
        }
        ready_fighter(fight, 0);
        ready_fighter(fight, 1);
        const bool player_first = player_goes_first(fight);
        fight.enemy_first = !player_first;
        bool broken = false;
        for (int half = 0; half < 2 && !broken; half++){
            const int who = (half == 0) == player_first ? 0 : 1;
            if (who == 1){
                if (!fight.trainer && flees(fight)){
                    fight.result = 2;
                    fight.over = true;
                    co_await battle_text("BattleText_WildFled");
                    break;
                }
                if (co_await enemy_uses_item(fight)){
                    co_await after_turn(fight, 1);
                    broken = co_await check_faints(fight);
                    continue;
                }
            }
            co_await take_turn(fight, who);
            broken = co_await check_faints(fight);
            if (!broken){
                co_await after_turn(fight, who);
                broken = co_await check_faints(fight);
            }
        }
        if (!broken && !fight.over && !fight.forced){
            (void)co_await round_end(fight);
        }
    }
    write_back(own);

    //  BattleEnd_HandleRoamMons
    if (fight.kind == number("BATTLETYPE_ROAMING")){
        for (int c = 0; c < 3; c++){
            const int place = m_at.wRoamMon1 + 7 * c;
            if (get(place) == foe.own_species){
                set(place + 4, fight.result == 0 ? 0 : hp(foe));
                if (fight.result == 0){
                    set(place, 0);
                    set(place + 2, 0xff);
                    set(place + 3, 0xff);
                }
            }
        }
        move_roamers(false);
    }else if (random(16) == 0){
        move_roamers(false);
    }
    if (fight.result == 0 && fight.coins > 0){
        set_money(money() + fight.coins * (fight.amulet ? 2 : 1));
        set_big(text().address("wPayDayMoney"), 3, fight.coins * (fight.amulet ? 2 : 1));
        co_await battle_text("BattleText_PlayerPickedUpPayDayMoney");
    }
    set(m_at.wBattleMode, 0);
    clear_screen();
    if (fight.result == 0){
        for (int c = 0; c < team_size(); c++){
            if ((fight.leveled >> c & 1) != 0){
                (void)co_await evolve(c, 0);
            }
        }
    }
    for (int c = 1; c <= 5; c++){
        set(own.states[c], 0);
        set(foe.states[c], 0);
    }
    set(text().address("wPartyMenuCursor"), 0);
    set(text().address("wBattleMenuCursorPosition"), 0);
    set(m_at.wBattleType, 0);
    set(m_at.wBattleResult, fight.result);
    tell(fight.result == 0 ? (fight.caught != 0 ? "the battle ends: caught" : "the battle ends: won") : fight.result == 1 ? "the battle ends: lost" : "the battle ends: neither won");
    close_text();
    co_await Frames{30};
}


}
}
