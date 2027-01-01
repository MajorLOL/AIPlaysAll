/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The records of the Pokemon: their values by level, experience, new moves,
 *  evolutions, and a place in the team or the box.
 *
 */

#include <algorithm>
#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


namespace{

//  Where things are in a record of the team (44 bytes).
const int RECORD = 0x2c;
const int R_HP = 1;
const int R_BOX_LEVEL = 3;
const int R_STATUS = 4;
const int R_TYPES = 5;
const int R_CATCH = 7;
const int R_MOVES = 8;
const int R_ID = 0x0c;
const int R_EXPERIENCE = 0x0e;
const int R_STAT_EXPERIENCE = 0x11;
const int R_DVS = 0x1b;
const int R_PP = 0x1d;
const int R_LEVEL = 0x21;
const int R_STATS = 0x22;

//  And in the table of the species (28 bytes).
const int B_STATS = 1;
const int B_TYPES = 6;
const int B_CATCH = 8;
const int B_EXPERIENCE = 9;
const int B_MOVES = 15;
const int B_GROWTH = 19;
const int B_MACHINES = 20;

}


int Game::member(int index) const{ return wPartyMons + index * RECORD; }

int Game::base(int species, int field) const{
    const int dex = dex_of(species);
    if (dex == 151 && m_source.has("MewBaseStats")){
        return m_source.rom(m_source.label("MewBaseStats"), field);
    }
    return m_source.rom(m_source.label("BaseStats"), (dex - 1) * 28 + field);
}

int Game::stat_of(int base_value, int dv, int stat_exp, int level, bool hp) const{
    int root = 0;
    while (root < 255 && root * root < stat_exp){
        root++;
    }
    const int value = ((base_value + dv) * 2 + root / 4) * level / 100;
    return std::min(999, value + (hp ? level + 10 : 5));
}
//  HP, attack, defense, speed, special of a record. "keep_damage": the HP grow
//  by what the highest HP grow.
void Game::reckon_stats(int record, bool keep_damage){
    const int species = ram(record);
    const int level = ram(record + R_LEVEL);
    const int dvs[2] = {ram(record + R_DVS), ram(record + R_DVS + 1)};
    const int of[5] = {
        (dvs[0] >> 4 & 1) << 3 | (dvs[0] & 1) << 2 | (dvs[1] >> 4 & 1) << 1 | (dvs[1] & 1),
        dvs[0] >> 4, dvs[0] & 15, dvs[1] >> 4, dvs[1] & 15,
    };
    const int before = big(record + R_STATS);
    for (int stat = 0; stat < 5; stat++){
        const int value = stat_of(
            base(species, B_STATS + stat), of[stat], big(record + R_STAT_EXPERIENCE + stat * 2), level, stat == 0
        );
        set_big(record + R_STATS + stat * 2, value);
    }
    if (keep_damage && big(record + R_HP)){
        set_big(record + R_HP, std::max(1, big(record + R_HP) + big(record + R_STATS) - before));
    }
}

int Game::experience_for(int species, int level) const{
    const Label rates = m_source.label("GrowthRateTable");
    const int at = base(species, B_GROWTH) * 4;
    const int first = m_source.rom(rates, at);
    const int second = m_source.rom(rates, at + 1);
    const int square = second & 0x80 ? -(second & 0x7f) : second;
    const int cube = level * level * level * (first >> 4) / (first & 15);
    return std::max(0, cube + square * level * level + m_source.rom(rates, at + 2) * level - m_source.rom(rates, at + 3));
}
int Game::level_for(int species, int experience) const{
    int level = 1;
    while (level < 100 && experience_for(species, level + 1) <= experience){
        level++;
    }
    return level;
}
int Game::max_pp(int move, int ups) const{
    const int pp = m_source.rom(m_source.label("Moves"), (move - 1) * 6 + 5);
    return std::min(63, pp + ups * std::min(7, pp / 5));
}

//  Its last four moves up to that level.
void Game::moves_until(int species, int level, int moves){
    for (int slot = 0; slot < 4; slot++){
        ram(moves + slot) = (uint8_t)base(species, B_MOVES + slot);
    }
    const Label pointers = m_source.label("EvosMovesPointerTable");
    int at = m_source.rom16(pointers, (species - 1) * 2);
    while (m_source.rom(pointers.bank, at)){
        at += m_source.rom(pointers.bank, at) == 2 ? 4 : 3;
    }
    for (at++; m_source.rom(pointers.bank, at) && m_source.rom(pointers.bank, at) <= level; at += 2){
        const int move = m_source.rom(pointers.bank, at + 1);
        int slot = 0;
        bool known = false;
        for (int s = 0; s < 4; s++){
            known |= ram(moves + s) == move;
        }
        if (known){
            continue;
        }
        while (slot < 4 && ram(moves + slot)){
            slot++;
        }
        if (slot == 4){
            for (int s = 0; s < 3; s++){
                ram(moves + s) = ram(moves + s + 1);
            }
            slot = 3;
        }
        ram(moves + slot) = (uint8_t)move;
    }
}
int Game::move_at_level(int species, int level) const{
    const Label pointers = m_source.label("EvosMovesPointerTable");
    int at = m_source.rom16(pointers, (species - 1) * 2);
    while (m_source.rom(pointers.bank, at)){
        at += m_source.rom(pointers.bank, at) == 2 ? 4 : 3;
    }
    for (at++; m_source.rom(pointers.bank, at); at += 2){
        if (m_source.rom(pointers.bank, at) == level){
            return m_source.rom(pointers.bank, at + 1);
        }
    }
    return 0;
}

void Game::new_record(int record, int species, int level, int dvs, bool in_team){
    const int length = in_team ? RECORD : 0x21;
    for (int c = 0; c < length; c++){
        ram(record + c) = 0;
    }
    ram(record) = (uint8_t)species;
    ram(record + R_BOX_LEVEL) = (uint8_t)level;
    ram(record + R_TYPES) = (uint8_t)base(species, B_TYPES);
    ram(record + R_TYPES + 1) = (uint8_t)base(species, B_TYPES + 1);
    ram(record + R_CATCH) = (uint8_t)base(species, B_CATCH);
    ram(record + R_ID) = ram(wPlayerID);
    ram(record + R_ID + 1) = ram(wPlayerID + 1);
    const int experience = experience_for(species, level);
    ram(record + R_EXPERIENCE) = (uint8_t)(experience >> 16);
    set_big(record + R_EXPERIENCE + 1, experience & 0xffff);
    set_big(record + R_DVS, dvs);
    moves_until(species, level, record + R_MOVES);
    for (int slot = 0; slot < 4; slot++){
        const int move = ram(record + R_MOVES + slot);
        ram(record + R_PP + slot) = (uint8_t)(move ? max_pp(move, 0) : 0);
    }
    if (in_team){
        ram(record + R_LEVEL) = (uint8_t)level;
        reckon_stats(record, false);
        set_big(record + R_HP, big(record + R_STATS));
    }
}

void Game::owned(int species){
    const int number = dex_of(species) - 1;
    ram(wPokedexOwned + number / 8) |= (uint8_t)(1 << (number % 8));
    ram(wPokedexSeen + number / 8) |= (uint8_t)(1 << (number % 8));
}
bool Game::add_to_team(int species, int level, int dvs){
    const int index = ram(wPartyCount);
    if (index >= 6){
        return false;
    }
    ram(wPartySpecies + index) = (uint8_t)species;
    ram(wPartySpecies + index + 1) = 0xff;
    ram(wPartyCount) = (uint8_t)(index + 1);
    new_record(member(index), species, level, dvs, true);
    copy_name(wPartyMonNicks + index * 11, m_source.letters(species_name(species)), 11);
    //  (Its name in the game's own letters: also of the two with a sign in it.)
    const Label names = m_source.label("MonsterNames");
    for (int l = 0; l < 10; l++){
        ram(wPartyMonNicks + index * 11 + l) = m_source.rom(names, (species - 1) * 10 + l);
    }
    ram(wPartyMonNicks + index * 11 + 10) = 0x50;
    for (int l = 0; l < 11; l++){
        ram(wPartyMonOT + index * 11 + l) = ram(wPlayerName + l);
    }
    owned(species);
    note("Pokemon: " + species_name(species) + " " + std::to_string(level));
    return true;
}
bool Game::add_to_box(int species, int level, int dvs){
    const int count = ram(wBoxCount);
    if (count >= 20){
        return false;
    }
    //  The new one comes first.
    for (int c = count; c >= 0; c--){
        ram(wBoxSpecies + c + 1) = ram(wBoxSpecies + c);
    }
    ram(wBoxSpecies) = (uint8_t)species;
    ram(wBoxCount) = (uint8_t)(count + 1);
    for (int c = count * 0x21 - 1; c >= 0; c--){
        ram(wBoxMons + c + 0x21) = ram(wBoxMons + c);
    }
    for (int c = count * 11 - 1; c >= 0; c--){
        ram(wBoxMonOT + c + 11) = ram(wBoxMonOT + c);
        ram(wBoxMonNicks + c + 11) = ram(wBoxMonNicks + c);
    }
    new_record(wBoxMons, species, level, dvs, false);
    const Label names = m_source.label("MonsterNames");
    for (int l = 0; l < 11; l++){
        ram(wBoxMonOT + l) = ram(wPlayerName + l);
        ram(wBoxMonNicks + l) = l < 10 ? m_source.rom(names, (species - 1) * 10 + l) : (uint8_t)0x50;
    }
    owned(species);
    note("Into the box: " + species_name(species) + " " + std::to_string(level));
    return true;
}
bool Game::any_alive() const{
    for (int index = 0; index < ram(wPartyCount); index++){
        if (big(member(index) + R_HP)){
            return true;
        }
    }
    return false;
}
bool Game::learns_machine(int species, int item) const{
    const int first_tm = c("TM01");
    const int number = item >= first_tm ? item - first_tm : 50 + item - c("HM01");
    return ((base(species, B_MACHINES + number / 8) >> (number % 8)) & 1) != 0;
}


// ---------------------------------------------------------------------------
//  Evolutions
// ---------------------------------------------------------------------------

//  All that rose to a level and may change now.
void Game::check_evolutions(){
    const Label pointers = m_source.label("EvosMovesPointerTable");
    for (int index = 0; index < ram(wPartyCount); index++){
        if (!((ram(wCanEvolveFlags) >> index) & 1)){
            continue;
        }
        const int record = member(index);
        for (int at = m_source.rom16(pointers, (ram(record) - 1) * 2); m_source.rom(pointers.bank, at);
            at += m_source.rom(pointers.bank, at) == 2 ? 4 : 3
        ){
            if (m_source.rom(pointers.bank, at) == 1 && ram(record + R_LEVEL) >= m_source.rom(pointers.bank, at + 1)){
                evolve(index, m_source.rom(pointers.bank, at + 2), true);
                break;
            }
        }
    }
    ram(wCanEvolveFlags) = 0;
}

//  False: stopped with B.
bool Game::evolve(int index, int into, bool may_stop){
    const int record = member(index);
    const int species = ram(record);
    const int nick = wPartyMonNicks + index * 11;
    for (int l = 0; l < 11; l++){
        ram(wStringBuffer + l) = ram(nick + l);
        ram(wNameBuffer + l) = ram(nick + l);
    }
    print("_IsEvolvingText");
    delay(50);
    clear(0, 0, 19, 11);
    delay(80);
    for (int c = 0; c < 200; c++){
        frame();
        joypad_slowly();
        if (may_stop && (ram(hJoy5) & KEY_B)){
            print("_StoppedEvolvingText");
            note(name_in(nick) + " did not evolve");
            return false;
        }
    }
    print("_EvolvedText");
    set_buffer(wNameBuffer, species_name(into));
    print_more("_IntoText");
    delay(40);
    //  A name that is only its kind changes with it.
    const Label names = m_source.label("MonsterNames");
    bool plain = true;
    for (int l = 0; l < 10; l++){
        const uint8_t letter = m_source.rom(names, (species - 1) * 10 + l);
        plain &= letter == ram(nick + l);
        if (letter == 0x50){
            break;
        }
    }
    if (plain){
        for (int l = 0; l < 10; l++){
            ram(nick + l) = m_source.rom(names, (into - 1) * 10 + l);
        }
        ram(nick + 10) = 0x50;
    }
    ram(record) = (uint8_t)into;
    ram(wPartySpecies + index) = (uint8_t)into;
    ram(record + R_TYPES) = (uint8_t)base(into, B_TYPES);
    ram(record + R_TYPES + 1) = (uint8_t)base(into, B_TYPES + 1);
    ram(record + R_CATCH) = (uint8_t)base(into, B_CATCH);
    reckon_stats(record, true);
    owned(into);
    note(species_name(species) + " evolved into " + species_name(into));
    const int move = move_at_level(into, ram(record + R_LEVEL));
    if (move){
        learn_move(index, move);
    }
    return true;
}

//  "index" of -1 and less: only asks, for the team's place -1 - index.
bool Game::stone_evolves(int item, int index){
    const bool asks = index < 0;
    const int place = asks ? -1 - index : index;
    const Label pointers = m_source.label("EvosMovesPointerTable");
    for (int at = m_source.rom16(pointers, (ram(member(place)) - 1) * 2); m_source.rom(pointers.bank, at);
        at += m_source.rom(pointers.bank, at) == 2 ? 4 : 3
    ){
        if (m_source.rom(pointers.bank, at) == 2 && m_source.rom(pointers.bank, at + 1) == item){
            if (asks){
                return true;
            }
            if (m_source.yellow() && ram(member(place)) == c("PIKACHU") &&
                ram(member(place) + R_ID) == ram(wPlayerID) && ram(member(place) + R_ID + 1) == ram(wPlayerID + 1)
            ){
                print("_RefusingText");     //  The one from Oak stays as it is.
                return false;
            }
            return evolve(place, m_source.rom(pointers.bank, at + 3), false);
        }
    }
    return false;
}


//  Yellow: how much Oak's PIKACHU likes the player.
void Game::pikachu_feels(const char* what, int index){
    if (!m_source.yellow()){
        return;
    }
    bool is = false;
    for (int place = 0; place < ram(wPartyCount); place++){
        const int at = member(place);
        is |= (index < 0 ? big(at + 1) != 0 : place == index) && ram(at) == c("PIKACHU") &&
            ram(at + R_ID) == ram(wPlayerID) && ram(at + R_ID + 1) == ram(wPlayerID + 1);
    }
    if (!is){
        return;
    }
    const int before = ram(wPikachuHappiness);
    const int row = c(what) - 1;
    const int more = m_source.rom(m_source.label("HappinessChangeTable"), row * 3 + before / 100);
    ram(wPikachuHappiness) = (uint8_t)std::clamp(before + (more < 100 ? more : more - 256), 0, 255);
}


// ---------------------------------------------------------------------------
//  Experience
// ---------------------------------------------------------------------------

//  For all who fought and still stand; with EXP.ALL half of it for everybody.
void Game::gain_experience(){
    const int species = ram(wEnemyMonSpecies);
    const int level = ram(wEnemyMonLevel);
    const bool for_all = has("EXP_ALL");
    const auto share = [&](int who, bool all_text){
        int count = 0;
        for (int index = 0; index < 6; index++){
            count += (who >> index) & 1;
        }
        if (!count){
            return;
        }
        const int divide = count * (for_all ? 2 : 1);
        for (int index = 0; index < ram(wPartyCount); index++){
            const int record = member(index);
            if (!((who >> index) & 1) || !big(record + R_HP)){
                continue;
            }
            for (int stat = 0; stat < 5; stat++){
                const int at = record + R_STAT_EXPERIENCE + stat * 2;
                set_big(at, std::min(0xffff, big(at) + base(species, B_STATS + stat) / divide));
            }
            int gained = std::max(1, base(species, B_EXPERIENCE) / divide * level / 7);
            if (ram(wIsInBattle) == 2){
                gained += gained / 2;
            }
            const int kind = ram(record);
            const int before = ram(record + R_EXPERIENCE) * 65536 + big(record + R_EXPERIENCE + 1);
            const int now = std::min(before + gained, experience_for(kind, 100));
            ram(record + R_EXPERIENCE) = (uint8_t)(now >> 16);
            set_big(record + R_EXPERIENCE + 1, now & 0xffff);
            for (int l = 0; l < 11; l++){
                ram(wNameBuffer + l) = ram(wPartyMonNicks + index * 11 + l);
            }
            set_big(wExpAmountGained, gained);
            print("_GainedText");
            if (all_text){
                print_more("_WithExpAllText");
            }
            print_more("_ExpPointsText");
            const int old_level = ram(record + R_LEVEL);
            const int new_level = level_for(kind, now);
            if (new_level <= old_level){
                continue;
            }
            ram(record + R_LEVEL) = (uint8_t)new_level;
            ram(wCurEnemyLevel) = (uint8_t)new_level;
            const int old_hp = big(record + R_HP);
            reckon_stats(record, true);
            if (ram(wIsInBattle) && ram(wPlayerMonNumber) == index){
                //  The one that fights is stronger at once.
                set_big(wBattleMonHP, big(wBattleMonHP) + big(record + R_HP) - old_hp);
                ram(wBattleMonLevel) = (uint8_t)new_level;
                for (int stat = 0; stat < 5; stat++){
                    set_big(wBattleMonMaxHP + stat * 2, big(record + R_STATS + stat * 2));
                    if (stat){
                        set_big(wPlayerMonUnmodifiedAttack + (stat - 1) * 2, big(record + R_STATS + stat * 2));
                    }
                }
                ram(wPlayerMonUnmodifiedLevel) = (uint8_t)new_level;
                set_stages_stats(true);
                draw_hud();
            }
            note(name_in(wPartyMonNicks + index * 11) + " is level " + std::to_string(new_level));
            pikachu_feels("PIKAHAPPY_LEVELUP", index);
            print("_GrewLevelText");
            delay(40);
            const Tiles before_box = screen_tiles();
            frame_box(9, 2, 19, 11);
            const char* const words[4] = {"ATTACK", "DEFENSE", "SPEED", "SPECIAL"};
            for (int stat = 0; stat < 4; stat++){
                write(10, 3 + stat * 2, words[stat]);
                write_number(15, 4 + stat * 2, big(record + R_STATS + 2 + stat * 2), 3);
            }
            wait_for_button();
            show_tiles(before_box);
            //  The move of the level that was reached (levels in between are passed over).
            const int move = move_at_level(kind, new_level);
            if (move){
                learn_move(index, move);
            }
            ram(wCanEvolveFlags) |= (uint8_t)(1 << index);
        }
    };
    share(ram(wPartyGainExpFlags), false);
    if (for_all){
        share((1 << ram(wPartyCount)) - 1, true);
    }
    //  From now on whoever is out there.
    ram(wPartyGainExpFlags) = (uint8_t)(1 << ram(wPlayerMonNumber));
    ram(wPartyFoughtCurrentEnemyFlags) = ram(wPartyGainExpFlags);
}


}
}
