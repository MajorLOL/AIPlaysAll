/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A battle from its first text to its last: the menus, who goes out, who has
 *  fainted, balls, running, prize money. What a move does is in
 *  Model_Gen1_Moves.cpp.
 *
 */

#include <algorithm>
#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


namespace{

//  Where things are in the record of one that fights (29 bytes).
const int F_HP = 1;
const int F_STATUS = 4;
const int F_LEVEL = 14;
const int F_MAX_HP = 15;

const uint8_t LEFT_CURSOR = 0xec;
const uint8_t BLANK = 0x7f;

}


// ---------------------------------------------------------------------------
//  The screen
// ---------------------------------------------------------------------------

void Game::draw_hud(){
    clear(0, 0, 11, 3);
    write_name(1, 0, wEnemyMonNick);
    tile(4, 1, 0x6e);
    write_number(5, 1, ram(wEnemyMonLevel), 3, false, true);
    const auto bar = [&](int x, int y, int hp, int most){
        tile(x, y, 0x71);
        tile(x + 1, y, 0x62);
        for (int c = 0; c < 6; c++){
            tile(x + 2 + c, y, (uint8_t)(hp * 6 > c * most ? 0x6b : 0x63));
        }
        tile(x + 8, y, 0x6c);
    };
    bar(2, 2, big(wEnemyMonHP), std::max(1, big(wEnemyMonMaxHP)));
    clear(9, 7, 19, 11);
    if (ram(wBattleType) == 2 || !ram(wBattleMonSpecies)){
        return;
    }
    write_name(10, 7, wBattleMonNick);
    tile(14, 8, 0x6e);
    write_number(15, 8, ram(wBattleMonLevel), 3, false, true);
    bar(10, 9, big(wBattleMonHP), std::max(1, big(wBattleMonMaxHP)));
    write_number(11, 10, big(wBattleMonHP), 3);
    write(14, 10, "/");
    write_number(15, 10, big(wBattleMonMaxHP), 3);
}
void Game::battle_screen(){
    m_own.view_old = 0;
    ram(hWY) = 0;
    clear(0, 0, 19, 17);
    draw_hud();
    frame_box(0, 12, 19, 17);
}
void Game::battle_text(const char* label){ print(label); }


// ---------------------------------------------------------------------------
//  Who fights
// ---------------------------------------------------------------------------

//  From the team into the battle.
void Game::to_battle_struct(int index){
    const int from = member(index);
    for (int c = 0; c < 12; c++){
        ram(wBattleMon + c) = ram(from + c);
    }
    ram(wBattleMonDVs) = ram(from + 0x1b);
    ram(wBattleMonDVs + 1) = ram(from + 0x1c);
    ram(wBattleMonLevel) = ram(from + 0x21);
    for (int c = 0; c < 10; c++){
        ram(wBattleMonMaxHP + c) = ram(from + 0x22 + c);
        if (c >= 2){
            ram(wPlayerMonUnmodifiedAttack + c - 2) = ram(from + 0x22 + c);
        }
    }
    ram(wPlayerMonUnmodifiedLevel) = ram(from + 0x21);
    set_big(wPlayerMonUnmodifiedMaxHP, big(from + 0x22));
    for (int c = 0; c < 4; c++){
        ram(wBattleMonPP + c) = ram(from + 0x1d + c);
    }
    for (int c = 0; c < 11; c++){
        ram(wBattleMonNick + c) = ram(wPartyMonNicks + index * 11 + c);
    }
    for (int c = 0; c < 8; c++){
        ram(wPlayerMonStatMods + c) = 7;
    }
    set_stages_stats(true);
}
//  And back: HP, what ails it, PP.
void Game::from_battle_struct(){
    if (!ram(wBattleMonSpecies)){
        return;
    }
    const int to = member(ram(wPlayerMonNumber));
    set_big(to + 1, big(wBattleMonHP));
    ram(to + 4) = ram(wBattleMonStatus);
    if (!(ram(wPlayerBattleStatus3) & 8)){
        for (int c = 0; c < 4; c++){
            ram(to + 0x1d + c) = ram(wBattleMonPP + c);
        }
    }
}

void Game::load_enemy(int species, int level, int dvs){
    ram(wEnemyMon) = (uint8_t)species;
    ram(wEnemyMonSpecies2) = (uint8_t)species;
    ram(wCurEnemyLevel) = (uint8_t)level;
    ram(wEnemyMonStatus) = 0;
    ram(wEnemyMonType1) = (uint8_t)base(species, 6);
    ram(wEnemyMonType2) = (uint8_t)base(species, 7);
    ram(wEnemyMonCatchRate) = (uint8_t)base(species, 8);
    set_big(wEnemyMonDVs, dvs);
    ram(wEnemyMonLevel) = (uint8_t)level;
    moves_until(species, level, wEnemyMonMoves);
    const int of[5] = {
        (dvs >> 12 & 1) << 3 | (dvs >> 8 & 1) << 2 | (dvs >> 4 & 1) << 1 | (dvs & 1),
        dvs >> 12 & 15, dvs >> 8 & 15, dvs >> 4 & 15, dvs & 15,
    };
    for (int stat = 0; stat < 5; stat++){
        const int value = stat_of(base(species, 1 + stat), of[stat], 0, level, stat == 0);
        set_big(wEnemyMonMaxHP + stat * 2, value);
        ram(wEnemyMonBaseStats + stat) = (uint8_t)base(species, 1 + stat);
        if (stat){
            set_big(wEnemyMonUnmodifiedAttack + (stat - 1) * 2, value);
        }
    }
    ram(wEnemyMonUnmodifiedLevel) = (uint8_t)level;
    set_big(wEnemyMonUnmodifiedMaxHP, big(wEnemyMonMaxHP));
    set_big(wEnemyMonHP, big(wEnemyMonMaxHP));
    for (int slot = 0; slot < 4; slot++){
        const int move = ram(wEnemyMonMoves + slot);
        ram(wEnemyMonPP + slot) = (uint8_t)(move ? max_pp(move, 0) : 0);
    }
    const Label names = m_source.label("MonsterNames");
    for (int l = 0; l < 10; l++){
        ram(wEnemyMonNick + l) = m_source.rom(names, (species - 1) * 10 + l);
    }
    ram(wEnemyMonNick + 10) = 0x50;
    for (int c = 0; c < 8; c++){
        ram(wEnemyMonStatMods + c) = 7;
    }
    ram(wEnemyBattleStatus1) = 0;
    ram(wEnemyBattleStatus2) = 0;
    ram(wEnemyBattleStatus3) = 0;
    ram(wEnemyDisabledMove) = 0;
    ram(wEnemyMoveListIndex) = 0;
    const int number = dex_of(species) - 1;
    ram(wPokedexSeen + number / 8) |= (uint8_t)(1 << (number % 8));
}

//  The team of a trainer.
void Game::set_party_of(int trainer_class, int number){
    const Label pointers = m_source.label("TrainerDataPointers");
    int at = m_source.rom16(pointers, (trainer_class - 1) * 2);
    for (int c = 1; c < number; c++){
        while (m_source.rom(pointers.bank, at)){
            at++;
        }
        at++;
    }
    std::vector<std::pair<int, int>> team;
    if (m_source.rom(pointers.bank, at) == 0xff){
        for (at++; m_source.rom(pointers.bank, at) && team.size() < 6; at += 2){
            team.emplace_back(m_source.rom(pointers.bank, at + 1), m_source.rom(pointers.bank, at));
        }
    }else{
        const int level = m_source.rom(pointers.bank, at++);
        for (; m_source.rom(pointers.bank, at) && team.size() < 6; at++){
            team.emplace_back(m_source.rom(pointers.bank, at), level);
        }
    }
    ram(wEnemyPartyCount) = (uint8_t)team.size();
    for (size_t c = 0; c < team.size(); c++){
        ram(wEnemyPartySpecies + (int)c) = (uint8_t)team[c].first;
        ram(wEnemyPartySpecies + (int)c + 1) = 0xff;
        new_record(wEnemyMons + (int)c * 0x2c, team[c].first, team[c].second, 0x9888, true);
        ram(wCurEnemyLevel) = (uint8_t)team[c].second;
    }
    const auto teach = [&](int index, int slot, int move){ ram(wEnemyMons + index * 0x2c + 8 + slot) = (uint8_t)move; };
    if (m_source.yellow()){
        if (ram(wLoneAttackNo)){
            pikachu_feels("PIKAHAPPY_GYMLEADER");
        }
        const Label special = m_source.label("SpecialTrainerMoves");
        for (int c = 0; m_source.rom(special, c) != 0xff;){
            const bool his = m_source.rom(special, c) == trainer_class && m_source.rom(special, c + 1) == number;
            for (c += 2; m_source.rom(special, c); c += 3){
                if (his){
                    teach(m_source.rom(special, c) - 1, m_source.rom(special, c + 1) - 1, m_source.rom(special, c + 2));
                }
            }
            c++;
        }
    }else if (ram(wLoneAttackNo)){
        const Label lone = m_source.label("LoneMoves");
        const int c2 = (ram(wLoneAttackNo) - 1) * 2;
        teach(m_source.rom(lone, c2), 2, m_source.rom(lone, c2 + 1));
    }else{
        const Label teams = m_source.label("TeamMoves");
        for (int c = 0; m_source.rom(teams, c) != 0xff; c += 2){
            if (m_source.rom(teams, c) == trainer_class){
                teach(4, 2, m_source.rom(teams, c + 1));
            }
        }
        if (trainer_class == c("RIVAL3")){
            teach(0, 2, c("SKY_ATTACK"));
            const int starter = ram(wRivalStarter);
            teach(5, 2, starter == c("STARTER3") ? c("MEGA_DRAIN") : starter == c("STARTER1") ? c("FIRE_BLAST") : c("BLIZZARD"));
        }
    }
    ram(wLoneAttackNo) = 0;
    //  The prize: so much for each level of the last one.
    const Label money_of = m_source.label("TrainerPicAndMoneyPointers");
    int prize = 0;
    for (int b = 0; b < 2; b++){
        const uint8_t two = m_source.rom(money_of, (trainer_class - 1) * 5 + 2 + b);
        prize = prize * 100 + (two >> 4) * 10 + (two & 15);
    }
    prize *= ram(wCurEnemyLevel);
    for (int b = 2; b >= 0; b--){
        ram(wAmountMoneyWon + b) = (uint8_t)((prize / 10 % 10) << 4 | prize % 10);
        prize /= 100;
    }
}

void Game::enemy_sends_out(int index){
    const int from = wEnemyMons + index * 0x2c;
    load_enemy(ram(from), ram(from + 0x21), 0x9888);
    set_big(wEnemyMonHP, big(from + 1));
    ram(wEnemyMonStatus) = ram(from + 4);
    for (int slot = 0; slot < 4; slot++){
        const int move = ram(from + 8 + slot);
        ram(wEnemyMonMoves + slot) = (uint8_t)move;
        ram(wEnemyMonPP + slot) = (uint8_t)(move ? max_pp(move, 0) : 0);
    }
    ram(wEnemyMonPartyPos) = (uint8_t)index;
    set_stages_stats(false);
    ram(wPartyGainExpFlags) = (uint8_t)(1 << ram(wPlayerMonNumber));
    ram(wPartyFoughtCurrentEnemyFlags) = ram(wPartyGainExpFlags);
    note("Against " + species_name(ram(from)) + " " + std::to_string(ram(from + 0x21)));
    battle_text("_TrainerSentOutText");
    draw_hud();
    delay(40);
}
void Game::send_out(int index){
    ram(wPlayerMonNumber) = (uint8_t)index;
    ram(wWhichPokemon) = (uint8_t)index;
    ram(wPlayerBattleStatus1) = 0;
    ram(wPlayerBattleStatus2) = 0;
    ram(wPlayerBattleStatus3) = 0;
    ram(wPlayerDisabledMove) = 0;
    ram(wPlayerMoveListIndex) = 0;
    to_battle_struct(index);
    ram(wPartyGainExpFlags) |= (uint8_t)(1 << index);
    ram(wPartyFoughtCurrentEnemyFlags) |= (uint8_t)(1 << index);
    ram(wEnemyBattleStatus1) &= (uint8_t)~0x20;
    const int left = big(wEnemyMonHP) * 100 / std::max(1, big(wEnemyMonMaxHP));
    print(left >= 70 ? "_GoText" : left >= 40 ? "_DoItText" : left >= 10 ? "_GetmText" : "_EnemysWeakText");
    print_more("_PlayerMon1Text");
    draw_hud();
    delay(40);
}


// ---------------------------------------------------------------------------
//  From the first text to the last
// ---------------------------------------------------------------------------

//  A step in the grass, in a cave or on the water: does something come?
bool Game::wild_encounter(){
    if (ram(wNumberOfNoRandomBattleStepsLeft) && bit(wStatusFlags2, "BIT_WILD_ENCOUNTER_COOLDOWN")){
        return false;
    }
    if (ram(wNPCMovementScriptPointerTableNum) || (ram(wMovementFlags) & ~4) || !ram(wPartyCount)){
        return false;
    }
    const int x = ram(wXCoord);
    const int y = ram(wYCoord);
    if (on_door_or_warp_tile() || x >= ram(wCurrentMapWidth2) || y >= ram(wCurrentMapHeight2)){
        return false;
    }
    uint8_t& repel = ram(wRepelRemainingSteps);
    if (repel == 1){
        repel = 0;
        say("_RepelWoreOffText");
        return false;
    }
    if (repel){
        repel--;
    }
    const int right = tile_in_block(x, y, 1, 1);
    int rate = 0;
    if (right == ram(wGrassTile)){
        rate = ram(wGrassRate);
    }else if (right == 0x14){
        rate = ram(wWaterRate);
    }else if (ram(wCurMap) >= c("FIRST_INDOOR_MAP") && ram(wCurMapTileset) != c("FOREST")){
        rate = ram(wGrassRate);
    }
    if (random() >= rate){
        return false;
    }
    const int chance = ram(hRandomSub);
    const Label slots = m_source.label("WildMonEncounterSlotChances");
    int at = 0;
    while (m_source.rom(slots, at) < chance){
        at += 2;
    }
    const int list = tile_in_map(x, y) == 0x14 ? wWaterMons : wGrassMons;
    const int level = ram(list + m_source.rom(slots, at + 1));
    const int species = ram(list + m_source.rom(slots, at + 1) + 1);
    if (!species || (repel && level < ram(member(0) + 0x21))){
        return false;
    }
    ram(wCurEnemyLevel) = (uint8_t)level;
    ram(wCurPartySpecies) = (uint8_t)species;
    ram(wEnemyMonSpecies2) = (uint8_t)species;
    if (event("EVENT_IN_SAFARI_ZONE")){
        ram(wBattleType) = 2;
    }
    return true;
}

Game::Outcome Game::battle(bool trainer){
    m_battle_kind = trainer ? 2 : 1;
    m_ran = false;
    m_over = false;
    ram(wIsInBattle) = (uint8_t)m_battle_kind;
    ram(wCapturedMonSpecies) = 0;
    ram(wEscapedFromBattle) = 0;
    ram(wNumRunAttempts) = 0;
    ram(wBattleResult) = 0;
    ram(wCanEvolveFlags) = 0;
    ram(wPartyGainExpFlags) = 0;
    ram(wPartyFoughtCurrentEnemyFlags) = 0;
    set_big(wTotalPayDayMoney, 0);
    ram(wTotalPayDayMoney + 2) = 0;
    ram(wBattleMonSpecies) = 0;
    ram(wAILayer2Encouragement) = 0;
    ram(wBattleAndStartSavedMenuItem) = 0;
    ram(wPlayerMoveListIndex) = 0;
    m_text_delay = true;
    const bool safari = ram(wBattleType) == 2 && !trainer;
    //  The screen flashes and closes.
    delay(trainer ? 120 : 90);

    bool ghost = false;
    const int map = ram(wCurMap);
    if (trainer){
        const int trainer_class = ram(wCurOpponent) - c("OPP_ID_OFFSET");
        ram(wTrainerClass) = (uint8_t)trainer_class;
        set_party_of(trainer_class, ram(wTrainerNo));
        //  (The rival has the name that he was given.)
        const bool rival = trainer_class == c("RIVAL1") || trainer_class == c("RIVAL2") || trainer_class == c("RIVAL3");
        if (rival){
            for (int l = 0; l < 11; l++){
                ram(wTrainerName + l) = ram(wRivalName + l);
            }
        }else{
            const Label names = m_source.label("TrainerNames");
            int at = 0;
            for (int c = 1; c < trainer_class; at++){
                c += m_source.rom(names, at) == 0x50 ? 1 : 0;
            }
            for (int l = 0; l < 13; l++){
                ram(wTrainerName + l) = m_source.rom(names, at + l);
            }
        }
        note("Battle with " + trainer_name(trainer_class) + " " + std::to_string(ram(wTrainerNo)));
        ram(wEnemyMon) = ram(wEnemyPartySpecies);
        battle_screen();
        clear(0, 0, 11, 3);
        delay(80);
        battle_text("_TrainerWantsToFightText");
    }else{
        const int species = ram(wEnemyMonSpecies2);
        const int level = ram(wCurEnemyLevel);
        load_enemy(species, level, random() * 256 + random());
        set_stages_stats(false);
        ghost = map >= c("POKEMON_TOWER_1F") && map <= c("POKEMON_TOWER_7F") && !has("SILPH_SCOPE");
        if (ghost){
            copy_name(wEnemyMonNick, m_source.letters("GHOST"), 11);
        }
        note(std::string("Wild ") + species_name(species) + " " + std::to_string(level));
        battle_screen();
        delay(80);
        battle_text(ghost ? "_EnemyAppearedText" : "_WildMonAppearedText");
        if (ghost){
            battle_text("_GhostCantBeIDdText");
        }else if (map == c("POKEMON_TOWER_6F") && species == c("RESTLESS_SOUL")){
            battle_text("_UnveiledGhostText");
        }
    }
    m_ghost = ghost;

    if (safari){
        while (!m_over){
            draw_hud();
            safari_turn(0);
        }
    }else{
        if (trainer){
            enemy_sends_out(0);
        }
        int first = 0;
        while (first < ram(wPartyCount) - 1 && !big(member(first) + 1)){
            first++;
        }
        send_out(first);
        while (!m_over){
            from_battle_struct();
            if (!big(wBattleMonHP) || !big(wEnemyMonHP)){
                if (!faints()){
                    break;
                }
                continue;
            }
            //  Is there anything to choose?
            const uint8_t busy = ram(wPlayerBattleStatus1);
            const bool must = (busy & 0x33) != 0 || (ram(wPlayerBattleStatus2) & 0x60) != 0;
            ram(wActionResultOrTookBattleTurn) = 0;
            ram(wPlayerBattleStatus1) &= (uint8_t)~8;
            ram(wEnemyBattleStatus1) &= (uint8_t)~8;
            if (!must){
                const Turn turn = battle_menu();
                if (turn == Turn::ENDS || m_over){
                    break;
                }
                if (turn == Turn::USED){
                    ram(wPlayerSelectedMove) = 0;
                }else if (ram(wBattleMonStatus) & 0x27){
                    ram(wPlayerSelectedMove) = 0xff;
                }else if (ram(wEnemyBattleStatus1) & 0x20){
                    ram(wPlayerSelectedMove) = 0xff;
                }else if (!choose_move()){
                    continue;
                }
            }
            enemy_chooses();
            const bool moved = ram(wPlayerSelectedMove) != 0;
            const auto rank = [&](int move){ return move == c("QUICK_ATTACK") ? 1 : move == c("COUNTER") ? -1 : 0; };
            const int mine = rank(ram(wPlayerSelectedMove));
            const int his = rank(ram(wEnemySelectedMove));
            const int own_speed = big(wBattleMonSpeed);
            const int foe_speed = big(wEnemyMonSpeed);
            const bool player_first = mine != his ? mine > his : own_speed != foe_speed ? own_speed > foe_speed : random() < 128;
            for (int half = 0; half < 2 && !m_over; half++){
                const bool player = (half == 0) == player_first;
                if (player && !moved){
                    continue;
                }
                ram(hWhoseTurn) = player ? 0 : 1;
                if (!player && trainer){
                    m_enemy_used_item = false;
                    enemy_uses_item();
                    if (m_enemy_used_item){
                        continue;
                    }
                }
                if (one_attack(player)){
                    break;
                }
                if (residual_damage(player)){
                    break;
                }
            }
            draw_hud();
        }
        from_battle_struct();
    }

    const bool lost = ram(wBattleResult) == 1;
    const bool caught = ram(wCapturedMonSpecies) != 0;
    if (!lost && !m_ran && !caught){
        int coins = 0;
        for (int b = 0; b < 3; b++){
            coins = coins * 100 + (ram(wTotalPayDayMoney + b) >> 4) * 10 + (ram(wTotalPayDayMoney + b) & 15);
        }
        if (coins){
            set_money(money() + coins);
            battle_text("_PickUpPayDayMoneyText");
        }
    }
    if (!lost){
        check_evolutions();
    }
    //  A long illness is a plain one again.
    ram(wPlayerBattleStatus1) = 0;
    ram(wPlayerBattleStatus2) = 0;
    ram(wPlayerBattleStatus3) = 0;
    ram(wEnemyBattleStatus1) = 0;
    ram(wEnemyBattleStatus2) = 0;
    ram(wEnemyBattleStatus3) = 0;
    ram(wIsInBattle) = lost ? 0xff : 0;
    ram(wBattleType) = 0;
    ram(wCurOpponent) = 0;
    ram(wListScrollOffset) = 0;
    ram(wPlayerMonNumber) = 0;
    ram(wBattleAndStartSavedMenuItem) = 0;
    ram(wPartyAndBillsPCSavedMenuItem) = 0;
    ram(hWY) = 0x90;
    m_ghost = false;
    set_bit(wStatusFlags2, "BIT_WILD_ENCOUNTER_COOLDOWN");
    ram(wNumberOfNoRandomBattleStepsLeft) = 3;
    m_battle_kind = 0;
    delay(20);
    show_map();
    note(lost ? "The battle is lost" : caught ? "Caught" : m_ran ? "Ran from the battle" : "The battle is won");
    if (!lost){
        ram(wIsInBattle) = 0;
    }
    return lost ? BATTLE_LOST : caught ? BATTLE_CAUGHT : m_ran ? BATTLE_FLED : BATTLE_WON;
}


// ---------------------------------------------------------------------------
//  The menus
// ---------------------------------------------------------------------------

//  FIGHT and ITEM on the left, the team and RUN on the right.
Game::Turn Game::battle_menu(){
    for (;;){
        draw_hud();
        frame_box(0, 12, 19, 17);
        frame_box(8, 12, 19, 17);
        write(10, 14, "FIGHT");
        write(10, 16, "ITEM");
        tile(16, 14, 0xe1);
        tile(17, 14, 0xe2);
        write(16, 16, "RUN");
        const Tiles with_menu = screen_tiles();
        int chosen = ram(wBattleAndStartSavedMenuItem) & 3;
        for (;;){
            const bool right = chosen >= 2;
            tile(9, 14, BLANK);
            tile(9, 16, BLANK);
            tile(15, 14, BLANK);
            tile(15, 16, BLANK);
            menu_at(right ? 15 : 9, 14, 1, chosen & 1, (right ? KEY_LEFT : KEY_RIGHT) | KEY_A);
            const int keys = menu();
            chosen = ram(wCurrentMenuItem) + (right ? 2 : 0);
            if (keys & KEY_A){
                break;
            }
            chosen ^= 2;
        }
        ram(wBattleAndStartSavedMenuItem) = (uint8_t)chosen;
        tile(chosen >= 2 ? 15 : 9, 14 + (chosen & 1) * 2, LEFT_CURSOR);
        ram(wCurrentMenuItem) = (uint8_t)chosen;
        if (chosen == 0){
            return Turn::FIGHTS;
        }
        if (chosen == 3){
            show_tiles(with_menu);
            if (try_run()){
                return Turn::ENDS;
            }
            if (ram(wActionResultOrTookBattleTurn)){
                return Turn::USED;
            }
            continue;
        }
        if (chosen == 1){
            //  The bag
            int scroll = ram(wListScrollOffset);
            int current = ram(wBagSavedMenuItem);
            bool used = false;
            for (;;){
                show_tiles(with_menu);
                const int place = list_menu(wNumBagItems, LIST_ITEMS, false, &scroll, &current);
                ram(wBagSavedMenuItem) = (uint8_t)current;
                if (place < 0){
                    break;
                }
                const int item = ram(wCurListMenuItem);
                set_buffer(wStringBuffer, item_name(item));
                set_buffer(wNameBuffer, item_name(item));
                show_tiles(with_menu);
                from_battle_struct();
                note("Uses " + item_name(item));
                const Used what = use_item(item, place);
                if (what != Used::NO){
                    used = true;
                    break;
                }
            }
            battle_screen();
            if (m_over){
                return Turn::ENDS;
            }
            if (used){
                return Turn::USED;
            }
            continue;
        }
        //  The team
        from_battle_struct();
        bool changed = false;
        ram(wPartyAndBillsPCSavedMenuItem) = 0;
        for (;;){
            const int index = party_menu("_PartyMenuNormalText");
            if (index < 0){
                break;
            }
            const Tiles before = screen_tiles();
            frame_box(11, 11, 19, 17);
            write(13, 12, "SWITCH");
            write(13, 14, "STATS");
            write(13, 16, "CANCEL");
            menu_at(12, 12, 2, 0, KEY_A | KEY_B);
            const int keys = menu();
            const int what = ram(wCurrentMenuItem);
            show_tiles(before);
            if ((keys & KEY_B) || what == 2){
                break;
            }
            if (what == 1){
                status_screen(index);
                continue;
            }
            for (int l = 0; l < 11; l++){
                ram(wNameBuffer + l) = ram(wPartyMonNicks + index * 11 + l);
            }
            if (index == ram(wPlayerMonNumber)){
                battle_text("_AlreadyOutText");
                continue;
            }
            if (!big(member(index) + 1)){
                battle_text("_NoWillText");
                continue;
            }
            battle_screen();
            print("_PlayerMon2Text");
            const int left = 100 - big(wEnemyMonHP) * 100 / std::max(1, big(wEnemyMonMaxHP));
            print_more(left < 30 ? "_EnoughText" : left < 70 ? "_OKExclamationText" : "_GoodText");
            print_more("_ComeBackText");
            delay(50);
            send_out(index);
            changed = true;
            break;
        }
        battle_screen();
        if (changed){
            return Turn::USED;
        }
    }
}

//  False: B, or nothing that could be chosen.
bool Game::choose_move(){
    int count = 0;
    bool any = false;
    for (int slot = 0; slot < 4 && ram(wBattleMonMoves + slot); slot++){
        count++;
        any |= (ram(wBattleMonPP + slot) & 0x3f) != 0 && (ram(wPlayerDisabledMove) >> 4) != slot + 1;
    }
    if (!any){
        battle_text("_NoMovesLeftText");
        delay(60);
        ram(wPlayerSelectedMove) = (uint8_t)c("STRUGGLE");
        return true;
    }
    const Tiles before = screen_tiles();
    frame_box(4, 12, 19, 17);
    for (int slot = 0; slot < 4; slot++){
        const int move = ram(wBattleMonMoves + slot);
        write(6, 13 + slot, move ? move_name(move) : "-");
    }
    ram(hUILayoutFlags) |= 2;
    int item = std::min<int>(ram(wPlayerMoveListIndex), count - 1) + 1;
    const Label types = m_source.label("TypeNames");
    bool sure = false;
    for (;;){
        frame_box(0, 8, 10, 12);
        write(1, 9, "TYPE/");
        const int move = ram(wBattleMonMoves + item - 1);
        const int type = m_source.rom(m_source.label("Moves"), (move - 1) * 6 + 3);
        const int name = m_source.rom16(types, type * 2);
        for (int l = 0; l < 9 && m_source.rom(types.bank, name + l) != 0x50; l++){
            tile(2 + l, 10, m_source.rom(types.bank, name + l));
        }
        const uint8_t pp = ram(wBattleMonPP + item - 1);
        write_number(5, 11, pp & 0x3f, 2);
        write(7, 11, "/");
        write_number(8, 11, max_pp(move, pp >> 6), 2);
        menu_at(5, 12, count, item, KEY_A | KEY_B | KEY_UP | KEY_DOWN);
        const int keys = menu();
        item = ram(wCurrentMenuItem);
        if (keys & (KEY_UP | KEY_DOWN)){
            if (item == 0){
                tile(5, 12, 0x7a);
                item = count;
            }else if ((keys & KEY_DOWN) && item == count && ram(wLastMenuItem) == count){
                item = 1;
            }
            for (int slot = 0; slot < 4; slot++){
                tile(5, 13 + slot, BLANK);
            }
            continue;
        }
        if (keys & KEY_B){
            break;
        }
        if (!(pp & 0x3f)){
            print("_MoveNoPPText");
        }else if ((ram(wPlayerDisabledMove) >> 4) == item){
            print("_MoveDisabledText");
        }else{
            ram(wPlayerMoveListIndex) = (uint8_t)(item - 1);
            ram(wPlayerSelectedMove) = (uint8_t)move;
            sure = true;
            break;
        }
        ram(hUILayoutFlags) &= 0xfd;
        show_tiles(before);
        return false;
    }
    ram(hUILayoutFlags) &= 0xfd;
    show_tiles(before);
    return sure;
}

bool Game::try_run(){
    if (m_ghost){
        m_ran = true;
        m_over = true;
        ram(wBattleResult) = 2;
        battle_text("_GotAwayText");
        return true;
    }
    if (ram(wIsInBattle) == 2){
        battle_text("_NoRunningText");
        ram(wActionResultOrTookBattleTurn) = 0;
        return false;
    }
    ram(wNumRunAttempts)++;
    //  (With the speed that it has just now.)
    const int own = big(wBattleMonSpeed);
    const int foe = big(wEnemyMonSpeed);
    bool gets_away = own >= foe;
    const int quarter = (foe >> 2) & 0xff;
    if (!gets_away){
        const int chance = quarter ? own * 32 / quarter + 30 * (ram(wNumRunAttempts) - 1) : 256;
        gets_away = chance > 255 || random() <= chance;
    }
    if (!gets_away){
        ram(wActionResultOrTookBattleTurn) = 1;
        battle_text("_CantEscapeText");
        return false;
    }
    m_ran = true;
    m_over = true;
    ram(wBattleResult) = 2;
    delay(20);
    battle_text("_GotAwayText");
    return true;
}


// ---------------------------------------------------------------------------
//  Somebody has fainted
// ---------------------------------------------------------------------------

//  Which one is next. False: B.
bool Game::choose_next(bool must){
    for (;;){
        ram(wPartyAndBillsPCSavedMenuItem) = 0;
        const int index = party_menu("_PartyMenuBattleText", 0, !must);
        if (index < 0){
            battle_screen();
            return false;
        }
        for (int l = 0; l < 11; l++){
            ram(wNameBuffer + l) = ram(wPartyMonNicks + index * 11 + l);
        }
        if (!big(member(index) + 1)){
            battle_text("_NoWillText");
            continue;
        }
        if (!must && index == ram(wPlayerMonNumber)){
            battle_text("_AlreadyOutText");
            continue;
        }
        battle_screen();
        clear(9, 7, 19, 11);
        send_out(index);
        return true;
    }
}

//  False: the battle is over.
bool Game::faints(){
    const bool own_fainted = big(wBattleMonHP) == 0;
    const bool foe_fainted = big(wEnemyMonHP) == 0;
    from_battle_struct();
    if (own_fainted){
        const int to = member(ram(wPlayerMonNumber));
        ram(to + 4) = 0;
        ram(wBattleMonStatus) = 0;
        ram(wPartyGainExpFlags) &= (uint8_t)~(1 << ram(wPlayerMonNumber));
        clear(9, 7, 19, 11);
        note(name_in(wBattleMonNick) + " fainted");
        battle_text("_PlayerMonFaintedText");
        pikachu_feels(ram(wEnemyMonLevel) >= ram(wBattleMonLevel) + 30 ? "PIKAHAPPY_CARELESSTRAINER" : "PIKAHAPPY_FAINTED", ram(wPlayerMonNumber));
    }
    if (foe_fainted){
        clear(0, 0, 11, 3);
        delay(40);
        note("Beaten: " + species_name(ram(wEnemyMon)) + " " + std::to_string(ram(wEnemyMonLevel)));
        battle_text("_EnemyMonFaintedText");
        if (ram(wIsInBattle) == 2){
            set_big(wEnemyMons + ram(wEnemyMonPartyPos) * 0x2c + 1, 0);
        }
        gain_experience();
    }
    if (!any_alive()){
        //  All of the player's.
        ram(wBattleResult) = 1;
        m_over = true;
        if (ram(wIsInBattle) == 2 && on_map("OAKS_LAB")){
            print("_Rival1WinText");
        }else{
            print("_PlayerBlackedOutText2");
        }
        return false;
    }
    if (foe_fainted && ram(wIsInBattle) == 1){
        m_over = true;
        return false;
    }
    int next = -1;
    if (foe_fainted){
        for (int c = 0; c < ram(wEnemyPartyCount) && next < 0; c++){
            if (big(wEnemyMons + c * 0x2c + 1)){
                next = c;
            }
        }
        if (next < 0){
            win_money();
            m_over = true;
            return false;
        }
    }
    if (own_fainted){
        if (ram(wIsInBattle) == 1){
            battle_text("_UseNextMonText");
            if (!two_options(13, 9, "YES", "NO", 4, false)){
                //  Then it runs, or tries to.
                const int speed = big(wBattleMonSpeed);
                set_big(wBattleMonSpeed, big(member(ram(wPlayerMonNumber)) + 0x28));
                const bool away = try_run();
                set_big(wBattleMonSpeed, speed);
                if (away){
                    return false;
                }
            }
        }
        choose_next(true);
    }
    if (foe_fainted){
        int alive = 0;
        for (int index = 0; index < ram(wPartyCount); index++){
            alive += big(member(index) + 1) ? 1 : 0;
        }
        const int species = ram(wEnemyMons + next * 0x2c);
        if (!own_fainted && alive > 1 && !(ram(wOptions) & 0x40)){
            set_buffer(wEnemyMonNick, species_name(species));
            battle_text("_TrainerAboutToUseText");
            const bool changes = two_options(0, 7, "YES", "NO", 4, false);
            if (changes){
                choose_next(false);
            }
        }
        enemy_sends_out(next);
        ram(wPartyGainExpFlags) = (uint8_t)(1 << ram(wPlayerMonNumber));
        ram(wPartyFoughtCurrentEnemyFlags) = ram(wPartyGainExpFlags);
    }
    return true;
}

void Game::win_money(){
    battle_text("_TrainerDefeatedText");
    clear(0, 0, 19, 11);
    delay(40);
    if (!m_end_text.empty()){
        //  (Some have a script behind their words.)
        if (m_source.has(m_end_text)){
            print_text(m_source.label(m_end_text));
        }else{
            print(m_end_text.c_str());
        }
    }
    int prize = 0;
    for (int b = 0; b < 3; b++){
        prize = prize * 100 + (ram(wAmountMoneyWon + b) >> 4) * 10 + (ram(wAmountMoneyWon + b) & 15);
    }
    set_money(money() + prize);
    battle_text("_MoneyForWinningText");
}


// ---------------------------------------------------------------------------
//  Balls
// ---------------------------------------------------------------------------

Game::Used Game::use_ball(int item){
    if (!ram(wIsInBattle)){
        print("_ItemUseNotTimeText");
        return Used::NO;
    }
    const bool safari = ram(wBattleType) == 2;
    if (ram(wIsInBattle) == 2){
        print("_ItemUseText001");
        print_more("_ItemUseText002");
        delay(40);
        print("_ThrowBallAtTrainerMonText1");
        print("_ThrowBallAtTrainerMonText2");
        take(item, 1);
        return Used::YES;
    }
    if (ram(wPartyCount) >= 6 && ram(wBoxCount) >= 20){
        print("_BoxFullCannotThrowBallText");
        return Used::NO;
    }
    if (safari){
        ram(wNumSafariBalls)--;
    }else{
        take(item, 1);
    }
    set_buffer(wNameBuffer, item_name(item));
    set_buffer(wStringBuffer, item_name(item));
    print("_ItemUseText001");
    print_more("_ItemUseText002");
    delay(60);
    const int species = ram(wEnemyMon);
    if (m_ghost || (on_map("POKEMON_TOWER_6F") && species == c("RESTLESS_SOUL"))){
        print("_ItemUseBallText00");
        return Used::YES;
    }
    const bool great = item == c("GREAT_BALL");
    const bool poke = item == c("POKE_BALL");
    const int status = ram(wEnemyMonStatus);
    const int hp = std::max(1, big(wEnemyMonHP) / 4);
    const int strength = std::min(255, big(wEnemyMonMaxHP) * 255 / (great ? 8 : 12) / hp);
    const int catch_rate = ram(wEnemyMonCatchRate);
    bool caught = item == c("MASTER_BALL");
    if (!caught){
        int first = random();
        while (first > (poke ? 255 : great ? 200 : 150)){
            first = random();
        }
        const int help = status & 0x27 ? 25 : status ? 12 : 0;
        if (first < help){
            caught = true;
        }else if (first - help <= catch_rate){
            const int whole = big(wEnemyMonMaxHP) * 255 / (great ? 8 : 12) / hp;
            caught = whole > 255 || random() <= strength;
        }
    }
    if (!caught){
        const int rate = catch_rate * 100 / (poke ? 255 : great ? 200 : 150);
        const int shakes_of = rate > 255 ? 255 : strength * rate / 255 + (status & 0x27 ? 10 : status ? 5 : 0);
        const int shakes = shakes_of < 10 ? 0 : shakes_of < 30 ? 1 : shakes_of < 70 ? 2 : 3;
        delay(60 + shakes * 50);
        print(shakes == 0 ? "_ItemUseBallText01" : shakes == 1 ? "_ItemUseBallText02" : shakes == 2 ? "_ItemUseBallText03" : "_ItemUseBallText04");
        return Used::YES;
    }
    delay(220);
    ram(wCapturedMonSpecies) = (uint8_t)species;
    m_over = true;
    const int number = dex_of(species) - 1;
    const bool known = ((ram(wPokedexOwned + number / 8) >> (number % 8)) & 1) != 0;
    print("_ItemUseBallText05");
    if (!known){
        print("_ItemUseBallText06");
        owned(species);
        const Tiles before = screen_tiles();
        clear(0, 0, 19, 17);
        write(9, 2, species_name(species));
        delay(30);
        wait_for_button();
        show_tiles(before);
    }
    const int dvs = big(wEnemyMonDVs);
    const int level = ram(wEnemyMonLevel);
    set_buffer(wNameBuffer, species_name(species));
    int nick = 0;
    if (ram(wPartyCount) < 6){
        const int left = big(wEnemyMonHP);
        add_to_team(species, level, dvs);
        const int record = member(ram(wPartyCount) - 1);
        set_big(record + 1, left);
        ram(record + 4) = (uint8_t)status;
        nick = wPartyMonNicks + (ram(wPartyCount) - 1) * 11;
    }else{
        add_to_box(species, level, dvs);
        nick = wBoxMonNicks;
    }
    clear(0, 0, 12, 5);
    print("_DoYouWantToNicknameText");
    if (yes()){
        name_screen(nick, "NICKNAME?");
    }
    if (nick == wBoxMonNicks){
        print(event("EVENT_MET_BILL") ? "_ItemUseBallText07" : "_ItemUseBallText08");
    }
    return Used::YES;
}


// ---------------------------------------------------------------------------
//  The Safari Zone, and the old man of Viridian City
// ---------------------------------------------------------------------------

void Game::safari_turn(int){
    frame_box(0, 12, 19, 17);
    write(2, 14, "BALL");
    tile(6, 14, 0xf1);
    write_number(7, 14, ram(wNumSafariBalls), 2);
    write(14, 14, "BAIT");
    write(2, 16, "THROW ROCK");
    write(14, 16, "RUN");
    int chosen = ram(wBattleAndStartSavedMenuItem) & 3;
    for (;;){
        const bool right = chosen >= 2;
        for (const int x : {1, 13}){
            tile(x, 14, BLANK);
            tile(x, 16, BLANK);
        }
        menu_at(right ? 13 : 1, 14, 1, chosen & 1, (right ? KEY_LEFT : KEY_RIGHT) | KEY_A);
        const int keys = menu();
        chosen = ram(wCurrentMenuItem) + (right ? 2 : 0);
        if (keys & KEY_A){
            break;
        }
        chosen ^= 2;
    }
    ram(wBattleAndStartSavedMenuItem) = (uint8_t)chosen;
    uint8_t& bait = ram(wSafariBaitFactor);
    uint8_t& anger = ram(wSafariEscapeFactor);
    if (chosen == 3){
        m_ran = true;
        m_over = true;
        ram(wBattleResult) = 2;
        battle_text("_GotAwayText");
        return;
    }
    if (chosen == 0){
        use_ball(c("SAFARI_BALL"));
        if (m_over){
            return;
        }
        if (!ram(wNumSafariBalls)){
            print("_OutOfSafariBallsText");
            m_over = true;
            m_ran = true;
            return;
        }
    }else if (chosen == 2){
        print("_ThrewBaitText");
        delay(50);
        ram(wEnemyMonCatchRate) = (uint8_t)(ram(wEnemyMonCatchRate) / 2);
        anger = 0;
        bait = (uint8_t)std::min(255, bait + 1 + (random() & 4 ? 4 : 1));
    }else{
        print("_ThrewRockText");
        delay(50);
        ram(wEnemyMonCatchRate) = (uint8_t)std::min(255, ram(wEnemyMonCatchRate) * 2);
        bait = 0;
        anger = (uint8_t)std::min(255, anger + 1 + (random() & 4 ? 4 : 1));
    }
    if (bait){
        bait--;
        print("_SafariZoneEatingText");
    }else if (anger){
        anger--;
        print("_SafariZoneAngryText");
        if (!anger){
            ram(wEnemyMonCatchRate) = (uint8_t)base(ram(wEnemyMon), 8);
        }
    }
    int chance = (big(wEnemyMonSpeed) & 0xff) * 2;
    if (chance > 255){
        chance = 256;
    }else if (bait){
        chance /= 4;
    }else if (anger){
        chance = std::min(255, chance * 2);
    }
    if (random() < chance){
        print("_WildRanText");
        m_over = true;
        m_ran = true;
        ram(wBattleResult) = 2;
    }
}

//  He shows how to catch one: everything goes by itself but the texts.
void Game::old_man_battle(const char* species){
    ram(wBattleType) = 1;
    ram(wIsInBattle) = 1;
    ram(wEnemyMonSpecies2) = (uint8_t)c(species);
    delay(90);
    load_enemy(c(species), 5, 0x9888);
    ram(wBattleMonSpecies) = 0;
    battle_screen();
    delay(80);
    battle_text("_WildMonAppearedText");
    frame_box(8, 12, 19, 17);
    write(10, 14, "FIGHT");
    write(10, 16, "ITEM");
    tile(16, 14, 0xe1);
    tile(17, 14, 0xe2);
    write(16, 16, "RUN");
    tile(9, 14, 0xed);
    delay(80);
    tile(9, 14, BLANK);
    tile(9, 16, 0xed);
    delay(50);
    frame_box(4, 2, 19, 12);
    write(6, 4, "POKe BALL");
    tile(14, 5, 0xf1);
    write(15, 5, "50");
    write(6, 6, "CANCEL");
    tile(5, 4, 0xed);
    delay(80);
    battle_screen();
    delay(220);
    print("_ItemUseBallText05");
    ram(wIsInBattle) = 0;
    ram(wBattleType) = 0;
    delay(20);
    ram(hWY) = 0x90;
    show_map();
}
void Game::pikachu_battle(){
    ram(wBattleType) = (uint8_t)c("BATTLE_TYPE_PIKACHU");
    ram(wIsInBattle) = 1;
    ram(wEnemyMonSpecies2) = (uint8_t)c("PIKACHU");
    delay(90);
    load_enemy(c("PIKACHU"), 5, 0x9888);
    ram(wBattleMonSpecies) = 0;
    battle_screen();
    delay(80);
    battle_text("_WildMonAppearedText");
    delay(300);
    print("_ItemUseBallText05");
    ram(wIsInBattle) = 0;
    ram(wBattleType) = 0;
    delay(20);
    ram(hWY) = 0x90;
    show_map();
}


}
}
