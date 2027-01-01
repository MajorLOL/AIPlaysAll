/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What a move does in a battle: may it be made, does it hit, how much damage,
 *  what else happens. And what a trainer chooses.
 *
 */

#include <algorithm>
#include <cstring>
#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


namespace{

//  wPlayerBattleStatus1 and wEnemyBattleStatus1
const uint8_t BIDES = 0x01;
const uint8_t THRASHES = 0x02;
const uint8_t FLINCHED = 0x08;
const uint8_t CHARGES = 0x10;
const uint8_t TRAPS = 0x20;
const uint8_t AWAY = 0x40;
const uint8_t CONFUSED = 0x80;
//  ...2
const uint8_t MIST = 0x02;
const uint8_t PUMPED = 0x04;
const uint8_t SUBSTITUTE = 0x10;
const uint8_t RECHARGES = 0x20;
const uint8_t RAGES = 0x40;
const uint8_t SEEDED = 0x80;
//  ...3
const uint8_t TOXIC = 0x01;
const uint8_t LIGHT_SCREEN = 0x02;
const uint8_t REFLECT = 0x04;
const uint8_t TRANSFORMED = 0x08;

}


//  One side of the battle: where its things are.
struct Fighter{
    int record;             //  Species, HP, status, moves, level, stats
    int move;               //  The move it makes: number, effect, power, type, accuracy
    int selected;
    int status1;
    int status2;
    int status3;
    int stages;
    int unmodified;         //  Attack, defense, speed, special
    int attacks_left;
    int confused;
    int toxic;
    int disabled;
    int bide;
    int substitute;
    int used;
};
#define GEN1_FIGHTER(player) ((player)                                                              \
    ? Fighter{wBattleMon, wPlayerMoveNum, wPlayerSelectedMove, wPlayerBattleStatus1,                \
        wPlayerBattleStatus2, wPlayerBattleStatus3, wPlayerMonStatMods, wPlayerMonUnmodifiedAttack, \
        wPlayerNumAttacksLeft, wPlayerConfusedCounter, wPlayerToxicCounter, wPlayerDisabledMove,    \
        wPlayerBideAccumulatedDamage, wPlayerSubstituteHP, wPlayerUsedMove}                         \
    : Fighter{wEnemyMon, wEnemyMoveNum, wEnemySelectedMove, wEnemyBattleStatus1,                    \
        wEnemyBattleStatus2, wEnemyBattleStatus3, wEnemyMonStatMods, wEnemyMonUnmodifiedAttack,     \
        wEnemyNumAttacksLeft, wEnemyConfusedCounter, wEnemyToxicCounter, wEnemyDisabledMove,        \
        wEnemyBideAccumulatedDamage, wEnemySubstituteHP, wEnemyUsedMove})


// ---------------------------------------------------------------------------
//  The four values as they are now
// ---------------------------------------------------------------------------

void Game::set_stages_stats(bool player_side){
    const Fighter who = GEN1_FIGHTER(player_side);
    const Label ratios = m_source.label("StatModifierRatios");
    const int now = who.record + 17;
    for (int stat = 0; stat < 4; stat++){
        const int stage = std::clamp<int>(ram(who.stages + stat), 1, 13);
        const int above = m_source.rom(ratios, (stage - 1) * 2);
        const int below = std::max<int>(1, m_source.rom(ratios, (stage - 1) * 2 + 1));
        int value = std::clamp(big(who.unmodified + stat * 2) * above / below, 1, 999);
        if (player_side){
            static const int badge[4] = {0, 2, 4, 6};
            if ((ram(wObtainedBadges) >> badge[stat]) & 1){
                value = std::min(999, value + value / 8);
            }
        }
        if (stat == 0 && (ram(who.record + 4) & 0x10)){
            value = std::max(1, value / 2);
        }
        if (stat == 2 && (ram(who.record + 4) & 0x40)){
            value = std::max(1, value / 4);
        }
        set_big(now + stat * 2, value);
    }
}

void Game::change_stage(bool player_side, int stat, int by, bool by_foe){
    const Fighter who = GEN1_FIGHTER(player_side);
    if (by_foe && (ram(who.status2) & (MIST | SUBSTITUTE))){
        print("_ButItFailedText");
        return;
    }
    uint8_t& stage = ram(who.stages + stat);
    if ((by > 0 && stage >= 13) || (by < 0 && stage <= 1)){
        print("_NothingHappenedText");
        return;
    }
    stage = (uint8_t)std::clamp(stage + by, 1, 13);
    if (stat < 4){
        set_stages_stats(player_side);
    }
    static const char* const NAMES[6] = {"ATTACK", "DEFENSE", "SPEED", "SPECIAL", "ACCURACY", "EVADE"};
    set_buffer(wStringBuffer, NAMES[stat]);
    print(by > 0 ? "_MonsStatsRoseText" : "_MonsStatsFellText");
    print_more(by > 1 ? "_GreatlyRoseText" : by > 0 ? "_RoseText" : by < -1 ? "_GreatlyFellText" : "_FellText");
}


// ---------------------------------------------------------------------------
//  Damage
// ---------------------------------------------------------------------------

//  "effectiveness": of 100 (0: it does nothing).
int Game::damage_of(bool player, bool critical, int power, int type, int& effectiveness){
    const Fighter who = GEN1_FIGHTER(player);
    const Fighter foe = GEN1_FIGHTER(!player);
    const bool special = type >= 0x14;
    int level = ram(who.record + 14);
    int attack = big(who.record + (special ? 23 : 17));
    int defense = big(foe.record + (special ? 23 : 19));
    if (critical){
        attack = big(who.unmodified + (special ? 6 : 0));
        defense = big(foe.unmodified + (special ? 6 : 2));
        level *= 2;
    }else if (ram(foe.status3) & (special ? LIGHT_SCREEN : REFLECT)){
        defense *= 2;
    }
    if (attack > 255 || defense > 255){
        attack = std::max(1, (attack / 4) & 0xff);
        defense = std::max(1, (defense / 4) & 0xff);
    }
    if (ram(who.move + 1) == c("EXPLODE_EFFECT")){
        defense = std::max(1, defense / 2);
    }
    int damage = (level * 2 / 5 + 2) * power * attack / std::max(1, defense) / 50;
    damage = std::min(damage, 997) + 2;

    if (type == ram(who.record + 5) || type == ram(who.record + 6)){
        damage += damage / 2;
    }
    effectiveness = 100;
    const Label list = m_source.label("TypeEffects");
    for (int at = 0; m_source.rom(list, at) != 0xff; at += 3){
        const int against = m_source.rom(list, at + 1);
        if (m_source.rom(list, at) == type && (against == ram(foe.record + 5) || against == ram(foe.record + 6))){
            const int factor = m_source.rom(list, at + 2);
            damage = damage * factor / 10;
            effectiveness = effectiveness * factor / 10;
        }
    }
    if (damage > 1){
        int part = random();
        while (part < 217){
            part = random();
        }
        damage = damage * part / 255;
    }
    if (!damage){
        effectiveness = 0;
    }
    return damage;
}

void Game::damage_text(int effectiveness, bool critical){
    if (critical){
        print("_CriticalHitText");
    }
    if (effectiveness > 100){
        print("_SuperEffectiveText");
    }else if (effectiveness < 100){
        print("_NotVeryEffectiveText");
    }
}

//  Or its substitute.
void Game::lose_hp(bool player_side, int amount){
    const Fighter who = GEN1_FIGHTER(player_side);
    if (ram(who.status2) & SUBSTITUTE){
        print("_SubstituteTookDamageText");
        if (amount >= ram(who.substitute)){
            ram(who.substitute) = 0;
            ram(who.status2) &= (uint8_t)~SUBSTITUTE;
            print("_SubstituteBrokeText");
        }else{
            ram(who.substitute) = (uint8_t)(ram(who.substitute) - amount);
        }
        return;
    }
    const int left = std::max(0, big(who.record + 1) - amount);
    delay(std::min(60, 4 + (big(who.record + 1) - left) / 2));
    set_big(who.record + 1, left);
    if (ram(who.status1) & BIDES){
        set_big(who.bide, big(who.bide) + amount);
    }
    draw_hud();
}

bool Game::hits(bool player){
    const Fighter who = GEN1_FIGHTER(player);
    const Fighter foe = GEN1_FIGHTER(!player);
    const int effect = ram(who.move + 1);
    if (effect == c("DREAM_EATER_EFFECT") && !(ram(foe.record + 4) & 7)){
        return false;
    }
    if (effect == c("SWIFT_EFFECT")){
        return true;
    }
    if ((ram(foe.status2) & SUBSTITUTE) && (effect == c("DRAIN_HP_EFFECT") || effect == c("DREAM_EATER_EFFECT"))){
        return false;
    }
    if (ram(foe.status1) & AWAY){
        return false;
    }
    if (ram(who.status2) & 1){
        return true;
    }
    const Label ratios = m_source.label("StatModifierRatios");
    int chance = ram(who.move + 4);
    const int stages[2] = {ram(who.stages + 4), 14 - ram(foe.stages + 5)};
    for (const int stage : stages){
        const int at = (std::clamp(stage, 1, 13) - 1) * 2;
        chance = std::clamp(chance * m_source.rom(ratios, at) / std::max<int>(1, m_source.rom(ratios, at + 1)), 1, 255);
    }
    return random() < chance;
}


// ---------------------------------------------------------------------------
//  What else a move does
// ---------------------------------------------------------------------------

//  "sure": it is what the move is for, else it comes with the damage.
void Game::side_effect(bool player, int effect, bool sure){
    const Fighter who = GEN1_FIGHTER(player);
    const Fighter foe = GEN1_FIGHTER(!player);
    uint8_t& status = ram(foe.record + 4);
    const auto chance = [&](const char* one, int first, const char* two, int second){
        return effect == c(one) ? first : two && effect == c(two) ? second : -1;
    };
    const auto of_type = [&](int type){ return ram(foe.record + 5) == type || ram(foe.record + 6) == type; };
    int part;
    if ((part = chance("POISON_SIDE_EFFECT1", 52, "POISON_SIDE_EFFECT2", 103)) >= 0 || effect == c("POISON_EFFECT") || effect == c("TWINEEDLE_EFFECT")){
        if (effect == c("TWINEEDLE_EFFECT")){
            part = 52;
        }
        const bool failed = status || of_type(c("POISON")) || (ram(foe.status2) & SUBSTITUTE);
        if (failed || (sure ? !hits(player) : random() >= part)){
            if (sure){
                print("_DidntAffectText");
            }
            return;
        }
        status |= 8;
        if (sure && ram(who.move) == c("TOXIC")){
            ram(foe.status3) |= TOXIC;
            ram(foe.toxic) = 0;
            print("_BadlyPoisonedText");
        }else{
            print("_PoisonedText");
        }
        return;
    }
    const struct{ const char* one; const char* two; int bit_of; const char* type; const char* text; } ails[] = {
        {"BURN_SIDE_EFFECT1", "BURN_SIDE_EFFECT2", 0x10, "FIRE", "_BurnedText"},
        {"FREEZE_SIDE_EFFECT1", "FREEZE_SIDE_EFFECT2", 0x20, "ICE", "_FrozenText"},
        {"PARALYZE_SIDE_EFFECT1", "PARALYZE_SIDE_EFFECT2", 0x40, nullptr, "_ParalyzedMayNotAttackText"},
    };
    for (const auto& ail : ails){
        part = chance(ail.one, 26, ail.two, 77);
        if (part < 0){
            continue;
        }
        if (ram(foe.status2) & SUBSTITUTE){
            return;
        }
        if (status){
            //  Fire melts the ice.
            if ((status & 0x20) && ail.bit_of == 0x10){
                status = 0;
                print("_FireDefrostedText");
            }
            return;
        }
        //  A move of the type of its target does not do that.
        if (of_type(ram(who.move + 3)) || random() >= part){
            return;
        }
        status |= (uint8_t)ail.bit_of;
        set_stages_stats(!player);
        print(ail.text);
        return;
    }
    if ((part = chance("FLINCH_SIDE_EFFECT1", 26, "FLINCH_SIDE_EFFECT2", 77)) >= 0){
        if (!(ram(foe.status2) & SUBSTITUTE) && random() < part){
            ram(foe.status1) |= FLINCHED;
            ram(foe.status2) &= (uint8_t)~RECHARGES;
        }
        return;
    }
    static const char* const DOWN[4] = {"ATTACK_DOWN_SIDE_EFFECT", "DEFENSE_DOWN_SIDE_EFFECT", "SPEED_DOWN_SIDE_EFFECT", "SPECIAL_DOWN_SIDE_EFFECT"};
    for (int stat = 0; stat < 4; stat++){
        if (effect == c(DOWN[stat]) && random() < 85 && !(ram(foe.status2) & SUBSTITUTE) && ram(foe.stages + stat) > 1){
            change_stage(!player, stat, -1, true);
        }
    }
    if (effect == c("CONFUSION_SIDE_EFFECT") || effect == c("CONFUSION_EFFECT")){
        const bool failed = (ram(foe.status1) & CONFUSED) || (ram(foe.status2) & SUBSTITUTE);
        if (failed || (sure ? !hits(player) : random() >= 25)){
            if (sure){
                print("_ButItFailedText");
            }
            return;
        }
        ram(foe.status1) |= CONFUSED;
        ram(foe.confused) = (uint8_t)(2 + (random() & 3));
        print("_BecameConfusedText");
    }
}


// ---------------------------------------------------------------------------
//  May it move at all?
// ---------------------------------------------------------------------------

bool Game::may_move(bool player){
    const Fighter who = GEN1_FIGHTER(player);
    const Fighter foe = GEN1_FIGHTER(!player);
    uint8_t& status = ram(who.record + 4);
    const auto stops = [&](const char* text){
        ram(who.status1) &= (uint8_t)~(BIDES | THRASHES | CHARGES | TRAPS);
        if (text){
            print(text);
        }
        return false;
    };
    if (status & 7){
        status--;
        if (status & 7){
            print("_FastAsleepText");
        }else{
            print("_WokeUpText");
        }
        ram(who.used) = 0;
        return false;
    }
    if (status & 0x20){
        print("_IsFrozenText");
        ram(who.used) = 0;
        return false;
    }
    if (ram(foe.status1) & TRAPS){
        print("_CantMoveText");
        return false;
    }
    if (ram(who.status1) & FLINCHED){
        ram(who.status1) &= (uint8_t)~FLINCHED;
        print("_FlinchedText");
        return false;
    }
    if (ram(who.status2) & RECHARGES){
        ram(who.status2) &= (uint8_t)~RECHARGES;
        print("_MustRechargeText");
        return false;
    }
    if (ram(who.disabled)){
        ram(who.disabled)--;
        if (!(ram(who.disabled) & 15)){
            ram(who.disabled) = 0;
            print("_DisabledNoMoreText");
        }
    }
    if (ram(who.status1) & CONFUSED){
        ram(who.confused)--;
        if (!ram(who.confused)){
            ram(who.status1) &= (uint8_t)~CONFUSED;
            print("_ConfusedNoMoreText");
        }else{
            print("_IsConfusedText");
            delay(30);
            if (random() >= 128){
                print("_HurtItselfText");
                //  With 40 against its own defense.
                const int level = ram(who.record + 14);
                int attack = big(who.record + 17);
                int defense = big(who.record + 19);
                if (attack > 255 || defense > 255){
                    attack = std::max(1, attack / 4);
                    defense = std::max(1, defense / 4);
                }
                const int damage = (level * 2 / 5 + 2) * 40 * attack / std::max(1, defense) / 50 + 2;
                ram(who.status1) &= CONFUSED;
                lose_hp(player, damage);
                return false;
            }
        }
    }
    if (ram(who.disabled)){
        const int slot = (ram(who.disabled) >> 4) - 1;
        if (slot >= 0 && ram(who.record + 8 + slot) == ram(who.selected)){
            set_buffer(wNameBuffer, move_name(ram(who.selected)));
            print("_MoveIsDisabledText");
            return false;
        }
    }
    if ((status & 0x40) && random() < 64){
        return stops("_FullyParalyzedText");
    }
    return true;
}


// ---------------------------------------------------------------------------
//  A move
// ---------------------------------------------------------------------------

void Game::do_move(bool player){
    const Fighter who = GEN1_FIGHTER(player);
    const Fighter foe = GEN1_FIGHTER(!player);
    const Label moves = m_source.label("Moves");
    const auto load_move = [&](int number){
        for (int b = 0; b < 6; b++){
            ram(who.move + b) = m_source.rom(moves, (number - 1) * 6 + b);
        }
        ram(who.move) = (uint8_t)number;
    };
    const auto lose_pp = [&](){
        for (int slot = 0; slot < 4; slot++){
            if (ram(who.record + 8 + slot) == ram(who.selected)){
                uint8_t& pp = ram(who.record + 25 + slot);
                if (pp & 0x3f){
                    pp--;
                }
                return;
            }
        }
    };
    const auto says_move = [&](int number){
        set_buffer(wStringBuffer, move_name(number));
        print("_ActorNameText");
        print_more("_UsedMove1Text");
        print_more("_MoveNameText");
        print_more("_EndUsedMove1Text");
        note(std::string(player ? "  Own " : "  Foe's ") + name_in(who.record == wBattleMon ? wBattleMonNick : wEnemyMonNick)
            + ": " + move_name(number));
    };

    //  Bide saves the damage up.
    if (ram(who.status1) & BIDES){
        if (--ram(who.attacks_left)){
            print("_SavingEnergyText");
            return;
        }
        ram(who.status1) &= (uint8_t)~BIDES;
        print("_UnleashedEnergyText");
        const int back = big(who.bide) * 2;
        set_big(who.bide, 0);
        if (!back){
            print("_ButItFailedText");
        }else{
            lose_hp(!player, back);
        }
        return;
    }
    //  Wrap goes on with the same damage.
    if (ram(who.status1) & TRAPS){
        print("_AttackContinuesText");
        delay(30);
        lose_hp(!player, big(wDamage));
        if (!--ram(who.attacks_left)){
            ram(who.status1) &= (uint8_t)~TRAPS;
        }
        return;
    }
    int number = ram(who.selected);
    if (!number || number == 0xff){
        return;
    }
    load_move(number);
    const bool second_half = (ram(who.status1) & CHARGES) != 0;
    if (second_half){
        ram(who.status1) &= (uint8_t)~(CHARGES | AWAY);
    }
    if (ram(who.status1) & THRASHES){
        print("_ThrashingAboutText");
        if (!--ram(who.attacks_left)){
            ram(who.status1) &= (uint8_t)~THRASHES;
            ram(who.status1) |= CONFUSED;
            ram(who.confused) = (uint8_t)(2 + (random() & 3));
        }
    }else{
        says_move(number);
        if (!second_half && !(ram(who.status2) & RAGES)){
            lose_pp();
        }
    }
    int effect = ram(who.move + 1);
    //  Moves that make another one.
    if (effect == c("MIRROR_MOVE_EFFECT") || effect == c("METRONOME_EFFECT")){
        delay(40);
        if (effect == c("MIRROR_MOVE_EFFECT")){
            number = ram(foe.used);
            if (!number || number == c("MIRROR_MOVE")){
                print("_MirrorMoveFailedText");
                return;
            }
        }else{
            do{
                number = random();
            }while (!number || number >= c("STRUGGLE") || number == c("METRONOME"));
        }
        load_move(number);
        says_move(number);
        effect = ram(who.move + 1);
    }
    ram(who.used) = (uint8_t)number;
    delay(20);
    const int power = ram(who.move + 2);
    const int type = ram(who.move + 3);

    if ((effect == c("CHARGE_EFFECT") || effect == c("FLY_EFFECT")) && !second_half){
        ram(who.status1) |= (uint8_t)(CHARGES | (effect == c("FLY_EFFECT") || number == c("DIG") ? AWAY : 0));
        print("_ChargeMoveEffectText");
        print_more(number == c("RAZOR_WIND") ? "_MadeWhirlwindText" : number == c("SOLARBEAM") ? "_TookInSunlightText"
            : number == c("SKULL_BASH") ? "_LoweredItsHeadText" : number == c("SKY_ATTACK") ? "_SkyAttackGlowingText"
            : number == c("FLY") ? "_FlewUpHighText" : "_DugAHoleText");
        return;
    }

    // ------------------------------------------------------------ Without damage
    const auto is = [&](const char* name){ return effect == c(name); };
    for (int stat = 0; stat < 6; stat++){
        for (int by = 1; by <= 2; by++){
            if (effect == c("ATTACK_UP1_EFFECT") + stat + (by - 1) * (c("ATTACK_UP2_EFFECT") - c("ATTACK_UP1_EFFECT"))){
                change_stage(player, stat, by, false);
                return;
            }
            if (effect == c("ATTACK_DOWN1_EFFECT") + stat + (by - 1) * (c("ATTACK_DOWN2_EFFECT") - c("ATTACK_DOWN1_EFFECT"))){
                //  A foe misses a quarter of them more.
                if ((!player && random() < 64) || !hits(player)){
                    print("_AttackMissedText");
                    return;
                }
                change_stage(!player, stat, -by, true);
                return;
            }
        }
    }
    if (is("SLEEP_EFFECT")){
        uint8_t& status = ram(foe.record + 4);
        const bool recharges = (ram(foe.status2) & RECHARGES) != 0;
        ram(foe.status2) &= (uint8_t)~RECHARGES;
        if (!recharges){
            if (status & 7){
                print("_AlreadyAsleepText");
                return;
            }
            if (status || !hits(player)){
                print("_DidntAffectText");
                return;
            }
        }
        int turns;
        do{
            turns = random() & 7;
        }while (!turns);
        status = (uint8_t)turns;
        print("_FellAsleepText");
        return;
    }
    if (is("POISON_EFFECT") || is("CONFUSION_EFFECT")){
        side_effect(player, effect, true);
        return;
    }
    if (is("PARALYZE_EFFECT")){
        uint8_t& status = ram(foe.record + 4);
        const int ground = c("GROUND");
        const bool grounded = type == c("ELECTRIC") && (ram(foe.record + 5) == ground || ram(foe.record + 6) == ground);
        if (status || grounded){
            print(grounded ? "_DoesntAffectMonText" : "_DidntAffectText");
        }else if (!hits(player)){
            print("_DidntAffectText");
        }else{
            status |= 0x40;
            set_stages_stats(!player);
            print("_ParalyzedMayNotAttackText");
        }
        return;
    }
    if (is("CONVERSION_EFFECT")){
        ram(who.record + 5) = ram(foe.record + 5);
        ram(who.record + 6) = ram(foe.record + 6);
        print("_ConvertedTypeText");
        return;
    }
    if (is("HAZE_EFFECT")){
        for (const bool side : {true, false}){
            const Fighter one = GEN1_FIGHTER(side);
            for (int stat = 0; stat < 8; stat++){
                ram(one.stages + stat) = 7;
            }
            ram(one.status1) &= (uint8_t)~CONFUSED;
            ram(one.status2) &= (uint8_t)~(1 | MIST | PUMPED | SEEDED);
            ram(one.status3) &= (uint8_t)~(TOXIC | LIGHT_SCREEN | REFLECT);
            ram(one.disabled) = 0;
        }
        ram(foe.record + 4) = 0;
        set_stages_stats(true);
        set_stages_stats(false);
        print("_StatusChangesEliminatedText");
        return;
    }
    if (is("SWITCH_AND_TELEPORT_EFFECT")){
        const int own_level = ram(who.record + 14);
        const int foe_level = ram(foe.record + 14);
        if (ram(wIsInBattle) == 2){
            print(number == c("TELEPORT") ? "_ButItFailedText" : "_IsUnaffectedText");
            return;
        }
        bool works = own_level >= foe_level;
        if (!works){
            int part = random();
            while (part >= own_level + foe_level + 1){
                part = random();
            }
            works = part >= foe_level / 4;
        }
        if (!works){
            print(number == c("TELEPORT") ? "_ButItFailedText" : "_IsUnaffectedText");
            return;
        }
        m_over = true;
        m_ran = true;
        ram(wEscapedFromBattle) = 1;
        ram(wBattleResult) = 2;
        print(number == c("TELEPORT") ? "_RanFromBattleText" : number == c("ROAR") ? "_RanAwayScaredText" : "_WasBlownAwayText");
        return;
    }
    if (is("MIST_EFFECT")){
        const bool on = (ram(who.status2) & MIST) != 0;
        ram(who.status2) |= MIST;
        print(on ? "_ButItFailedText" : "_ShroudedInMistText");
        return;
    }
    if (is("FOCUS_ENERGY_EFFECT")){
        const bool on = (ram(who.status2) & PUMPED) != 0;
        ram(who.status2) |= PUMPED;
        print(on ? "_ButItFailedText" : "_GettingPumpedText");
        return;
    }
    if (is("LIGHT_SCREEN_EFFECT") || is("REFLECT_EFFECT")){
        const uint8_t mask = is("REFLECT_EFFECT") ? REFLECT : LIGHT_SCREEN;
        const bool on = (ram(who.status3) & mask) != 0;
        ram(who.status3) |= mask;
        print(on ? "_ButItFailedText" : mask == REFLECT ? "_ReflectGainedArmorText" : "_LightScreenProtectedText");
        return;
    }
    if (is("HEAL_EFFECT")){
        const int most = big(who.record + 15);
        const int now = big(who.record + 1);
        if (now == most){
            print("_ButItFailedText");
            return;
        }
        if (number == c("REST")){
            const bool ill = ram(who.record + 4) != 0;
            ram(who.record + 4) = 2;
            set_big(who.record + 1, most);
            print(ill ? "_FellAsleepBecameHealthyText" : "_StartedSleepingEffect");
        }else{
            set_big(who.record + 1, std::min(most, now + most / 2));
        }
        draw_hud();
        print("_RegainedHealthText");
        return;
    }
    if (is("TRANSFORM_EFFECT")){
        if (ram(foe.status1) & AWAY){
            print("_ButItFailedText");
            return;
        }
        ram(who.status3) |= TRANSFORMED;
        ram(who.record) = ram(foe.record);
        for (int b = 5; b < 12; b++){
            ram(who.record + b) = ram(foe.record + b);
        }
        for (int b = 17; b < 25; b++){
            ram(who.record + b) = ram(foe.record + b);
            ram(who.unmodified + b - 17) = ram(foe.unmodified + b - 17);
        }
        for (int slot = 0; slot < 4; slot++){
            ram(who.record + 25 + slot) = ram(who.record + 8 + slot) ? 5 : 0;
        }
        for (int stat = 0; stat < 8; stat++){
            ram(who.stages + stat) = ram(foe.stages + stat);
        }
        set_buffer(wNameBuffer, species_name(ram(foe.record)));
        print("_TransformedText");
        return;
    }
    if (is("SUBSTITUTE_EFFECT")){
        const int cost = big(who.record + 15) / 4;
        if (ram(who.status2) & SUBSTITUTE){
            print("_HasSubstituteText");
        }else if (big(who.record + 1) < cost){
            print("_TooWeakSubstituteText");
        }else{
            set_big(who.record + 1, big(who.record + 1) - cost);
            ram(who.substitute) = (uint8_t)(cost + 1);
            ram(who.status2) |= SUBSTITUTE;
            draw_hud();
            print("_SubstituteText");
        }
        return;
    }
    if (is("MIMIC_EFFECT")){
        std::vector<int> known;
        for (int slot = 0; slot < 4 && ram(foe.record + 8 + slot); slot++){
            known.push_back(ram(foe.record + 8 + slot));
        }
        if (!hits(player) || known.empty()){
            print("_ButItFailedText");
            return;
        }
        const int got = known[(size_t)random() % known.size()];
        for (int slot = 0; slot < 4; slot++){
            if (ram(who.record + 8 + slot) == ram(who.selected)){
                ram(who.record + 8 + slot) = (uint8_t)got;
                break;
            }
        }
        set_buffer(wNameBuffer, move_name(got));
        print("_MimicLearnedMoveText");
        return;
    }
    if (is("LEECH_SEED_EFFECT")){
        const int grass = c("GRASS");
        if (!hits(player) || (ram(foe.status2) & SEEDED) || ram(foe.record + 5) == grass || ram(foe.record + 6) == grass){
            print("_EvadedAttackText");
            return;
        }
        ram(foe.status2) |= SEEDED;
        print("_WasSeededText");
        return;
    }
    if (is("SPLASH_EFFECT")){
        print("_NothingHappenedText");
        return;
    }
    if (is("DISABLE_EFFECT")){
        std::vector<int> slots;
        for (int slot = 0; slot < 4 && ram(foe.record + 8 + slot); slot++){
            if (player || (ram(foe.record + 25 + slot) & 0x3f)){
                slots.push_back(slot);
            }
        }
        if (ram(foe.disabled) || !hits(player) || slots.empty()){
            print("_ButItFailedText");
            return;
        }
        const int slot = slots[(size_t)random() % slots.size()];
        ram(foe.disabled) = (uint8_t)((slot + 1) << 4 | (1 + (random() & 7)));
        set_buffer(wNameBuffer, move_name(ram(foe.record + 8 + slot)));
        print("_MoveWasDisabledText");
        return;
    }
    if (is("BIDE_EFFECT")){
        ram(who.status1) |= BIDES;
        set_big(who.bide, 0);
        ram(who.attacks_left) = (uint8_t)(2 + (random() & 1));
        return;
    }

    // ------------------------------------------------------------ With damage
    if (is("THRASH_PETAL_DANCE_EFFECT") && !(ram(who.status1) & (THRASHES | CONFUSED))){
        ram(who.status1) |= THRASHES;
        ram(who.attacks_left) = (uint8_t)(2 + (random() & 1));
    }
    int effectiveness = 100;
    bool critical = false;
    int damage = 0;
    const int foe_hp = big(foe.record + 1);
    if (is("OHKO_EFFECT")){
        //  Never against a faster one.
        damage = big(who.record + 21) >= big(foe.record + 21) ? 0xffff : 0;
        int dummy = 100;
        (void)damage_of(player, false, 1, type, dummy);
        effectiveness = dummy ? 100 : 0;
    }else if (is("SUPER_FANG_EFFECT")){
        damage = std::max(1, foe_hp / 2);
    }else if (is("SPECIAL_DAMAGE_EFFECT")){
        const int level = ram(who.record + 14);
        damage = number == c("SEISMIC_TOSS") || number == c("NIGHT_SHADE") ? level : number == c("SONICBOOM") ? 20 : number == c("DRAGON_RAGE") ? 40 : 0;
        if (!damage){
            const int most = std::max(2, level * 3 / 2);
            do{
                damage = random();
            }while (!damage || damage >= most);
        }
    }else if (number == c("COUNTER")){
        const int last = ram(foe.selected);
        const int last_type = last && last != 0xff ? m_source.rom(moves, (last - 1) * 6 + 3) : 0xff;
        const int last_power = last && last != 0xff ? m_source.rom(moves, (last - 1) * 6 + 2) : 0;
        damage = last_power && (last_type == c("NORMAL") || last_type == c("FIGHTING")) ? std::min(0xffff, big(wDamage) * 2) : 0;
    }else{
        const Label often = m_source.label("HighCriticalMoves");
        int chance = base(ram(who.record), 4) / 2;
        chance = ram(who.status2) & PUMPED ? chance / 2 : std::min(255, chance * 2);
        bool high = false;
        for (int at = 0; m_source.rom(often, at) != 0xff; at++){
            high |= m_source.rom(often, at) == number;
        }
        chance = high ? std::min(255, chance * 4) : chance / 2;
        critical = power && random() < chance;
        damage = damage_of(player, critical, power, type, effectiveness);
    }
    set_big(wDamage, damage);
    const bool hit = damage && effectiveness && hits(player);
    delay(hit ? 45 : 15);
    if (is("EXPLODE_EFFECT")){
        set_big(who.record + 1, 0);
        ram(who.record + 4) = 0;
        ram(who.status2) &= (uint8_t)~SEEDED;
        draw_hud();
    }
    if (!hit){
        set_big(wDamage, 0);
        if (!effectiveness){
            print("_DoesntAffectMonText");
        }else if (is("OHKO_EFFECT") && !damage){
            print("_UnaffectedText");
        }else{
            print("_AttackMissedText");
            if (is("JUMP_KICK_EFFECT")){
                print("_KeptGoingAndCrashedText");
                lose_hp(player, 1);
            }
        }
        if (is("RAGE_EFFECT")){
            ram(who.status2) |= RAGES;
        }
        return;
    }
    int times = 1;
    if (is("TWO_TO_FIVE_ATTACKS_EFFECT")){
        times = random() & 3;
        times = times < 2 ? times + 2 : (random() & 3) + 2;
    }else if (is("ATTACK_TWICE_EFFECT") || is("TWINEEDLE_EFFECT")){
        times = 2;
    }else if (is("TRAPPING_EFFECT")){
        int more = random() & 3;
        more = more < 2 ? more + 1 : (random() & 3) + 1;
        ram(who.attacks_left) = (uint8_t)more;
        ram(who.status1) |= TRAPS;
        ram(foe.status2) &= (uint8_t)~RECHARGES;
    }
    int made = 0;
    for (int strike = 0; strike < times && big(foe.record + 1); strike++){
        lose_hp(!player, damage);
        made++;
        if (strike == 0){
            if (is("OHKO_EFFECT")){
                print("_OHKOText");
            }else{
                damage_text(effectiveness, critical);
            }
        }
        delay(strike + 1 < times ? 30 : 0);
    }
    if (times > 1){
        ram(wEnemyNumHits) = (uint8_t)made;
        print("_HitXTimesText");
    }
    //  Whoever rages gets stronger with every hit.
    if ((ram(foe.status2) & RAGES) && big(foe.record + 1) && ram(foe.stages) < 13){
        ram(foe.stages)++;
        set_stages_stats(!player);
        print("_BuildingRageText");
    }
    if (is("DRAIN_HP_EFFECT") || is("DREAM_EATER_EFFECT")){
        const int gets = std::max(1, std::min(damage, foe_hp) / 2);
        set_big(who.record + 1, std::min(big(who.record + 15), big(who.record + 1) + gets));
        draw_hud();
        print(is("DREAM_EATER_EFFECT") ? "_DreamWasEatenText" : "_SuckedHealthText");
    }else if (is("RECOIL_EFFECT")){
        print("_HitWithRecoilText");
        const int back = std::max(1, damage / (number == c("STRUGGLE") ? 2 : 4));
        const uint8_t flags = ram(who.status2);
        ram(who.status2) &= (uint8_t)~SUBSTITUTE;
        lose_hp(player, back);
        ram(who.status2) = flags;
    }else if (is("PAY_DAY_EFFECT")){
        int coins = ram(who.record + 14) * 2;
        int whole = 0;
        for (int b = 0; b < 3; b++){
            whole = whole * 100 + (ram(wTotalPayDayMoney + b) >> 4) * 10 + (ram(wTotalPayDayMoney + b) & 15);
        }
        coins += whole;
        for (int b = 2; b >= 0; b--){
            ram(wTotalPayDayMoney + b) = (uint8_t)((coins / 10 % 10) << 4 | coins % 10);
            coins /= 100;
        }
        print("_CoinsScatteredText");
    }else if (is("RAGE_EFFECT")){
        ram(who.status2) |= RAGES;
    }else if (is("HYPER_BEAM_EFFECT") && big(foe.record + 1)){
        ram(who.status2) |= RECHARGES;
    }
    if (big(foe.record + 1)){
        side_effect(player, effect, false);
    }
}

bool Game::one_attack(bool player){
    ram(hWhoseTurn) = player ? 0 : 1;
    if (m_ghost){
        print(player ? "_ScaredText" : "_GetOutText");
        return false;
    }
    if (may_move(player)){
        do_move(player);
    }
    draw_hud();
    return m_over || !big(wBattleMonHP) || !big(wEnemyMonHP);
}

//  Poison, a burn, a seed: after its own move.
bool Game::residual_damage(bool player){
    const Fighter who = GEN1_FIGHTER(player);
    const uint8_t status = ram(who.record + 4);
    const auto part = [&](){
        int amount = std::max(1, big(who.record + 15) / 16);
        if (ram(who.status3) & TOXIC){
            amount *= ++ram(who.toxic);
        }
        const int now = big(who.record + 1);
        set_big(who.record + 1, std::max(0, now - amount));
        delay(20);
        draw_hud();
        return std::min(now, amount);
    };
    if (status & 0x18){
        print(status & 0x10 ? "_HurtByBurnText" : "_HurtByPoisonText");
        part();
    }
    if ((ram(who.status2) & SEEDED) && big(who.record + 1)){
        const Fighter foe = GEN1_FIGHTER(!player);
        const int gone = part();
        set_big(foe.record + 1, std::min(big(foe.record + 15), big(foe.record + 1) + gone));
        draw_hud();
        print("_HurtByLeechSeedText");
    }
    return !big(who.record + 1);
}


// ---------------------------------------------------------------------------
//  The foe
// ---------------------------------------------------------------------------

void Game::enemy_chooses(){
    const uint8_t busy = ram(wEnemyBattleStatus1);
    if ((busy & (BIDES | THRASHES | CHARGES | TRAPS)) || (ram(wEnemyBattleStatus2) & (RECHARGES | RAGES))){
        return;
    }
    if ((ram(wEnemyMonStatus) & 0x27) || (ram(wPlayerBattleStatus1) & TRAPS)){
        ram(wEnemySelectedMove) = 0xff;
        return;
    }
    const int disabled = (ram(wEnemyDisabledMove) >> 4) - 1;
    if (!ram(wEnemyMonMoves + 1) && disabled == 0){
        ram(wEnemySelectedMove) = (uint8_t)c("STRUGGLE");
        return;
    }
    std::array<int, 4> weights = {10, 10, 10, 10};
    const Label moves = m_source.label("Moves");
    const auto of = [&](int slot, int field){ return (int)m_source.rom(moves, (ram(wEnemyMonMoves + slot) - 1) * 6 + field); };
    int count = 0;
    while (count < 4 && ram(wEnemyMonMoves + count)){
        count++;
    }
    if (ram(wIsInBattle) == 2){
        if (disabled >= 0 && disabled < 4){
            weights[(size_t)disabled] = 0x50;
        }
        const Label choices = m_source.label("TrainerClassMoveChoiceModifications");
        int at = 0;
        for (int c1 = 1; c1 < ram(wTrainerClass); at++){
            c1 += m_source.rom(choices, at) ? 0 : 1;
        }
        for (; m_source.rom(choices, at); at++){
            const int kind = m_source.rom(choices, at);
            for (int slot = 0; slot < count; slot++){
                const int effect = of(slot, 1);
                int& weight = weights[(size_t)slot];
                if (kind == 1){
                    const bool ails = effect == 1 || effect == c("SLEEP_EFFECT") || effect == c("POISON_EFFECT") || effect == c("PARALYZE_EFFECT");
                    if (ram(wBattleMonStatus) && !of(slot, 2) && ails){
                        weight += 5;
                    }
                }else if (kind == 2 && ram(wAILayer2Encouragement) == 1){
                    const bool raises = (effect >= c("ATTACK_UP1_EFFECT") && effect < c("BIDE_EFFECT"))
                        || (effect >= c("ATTACK_UP2_EFFECT") && effect < c("POISON_EFFECT"));
                    weight -= raises ? 1 : 0;
                }else if (kind == 3){
                    //  The first entry of the list that fits counts.
                    const Label list = m_source.label("TypeEffects");
                    int factor = 0x10;
                    for (int e = 0; m_source.rom(list, e) != 0xff; e += 3){
                        const int against = m_source.rom(list, e + 1);
                        if (m_source.rom(list, e) == of(slot, 3) && (against == ram(wBattleMonType1) || against == ram(wBattleMonType2))){
                            factor = m_source.rom(list, e + 2);
                            break;
                        }
                    }
                    if (factor == 0x10){
                        continue;
                    }
                    if (factor > 0x10){
                        weight--;
                        continue;
                    }
                    bool better = false;
                    for (int other = 0; other < count; other++){
                        const int his = of(other, 1);
                        better |= his == c("SUPER_FANG_EFFECT") || his == c("SPECIAL_DAMAGE_EFFECT") || his == c("FLY_EFFECT")
                            || (of(other, 3) != of(slot, 3) && of(other, 2));
                    }
                    weight += better ? 1 : 0;
                }
            }
        }
        ram(wAILayer2Encouragement)++;
    }
    int least = 0xff;
    for (int slot = 0; slot < count; slot++){
        least = std::min(least, weights[(size_t)slot]);
    }
    for (;;){
        const int part = random();
        const int slot = part < 64 ? 0 : part < 127 ? 1 : part < 190 ? 2 : 3;
        if (slot >= count || slot == disabled || weights[(size_t)slot] != least){
            if (count && !(count == 1 && disabled == 0)){
                continue;
            }
        }
        ram(wEnemyMoveListIndex) = (uint8_t)slot;
        ram(wEnemySelectedMove) = ram(wEnemyMonMoves + slot);
        return;
    }
}

//  Leaders and others have a few things to use.
void Game::enemy_uses_item(){
    const Label table = m_source.label("TrainerAIPointers");
    const int at = (ram(wTrainerClass) - 1) * 3;
    uint8_t& left = ram(wAICount);
    if (!left){
        return;
    }
    if (left == 0xff){
        left = m_source.rom(table, at);
    }
    const std::string who = m_source.name_at(table.bank, m_source.rom16(table, at + 1));
    const int part = random();
    const int hp = big(wEnemyMonHP);
    const int most = big(wEnemyMonMaxHP);
    const auto below = [&](int fraction){ return hp < most / fraction; };
    const auto says = [&](const char* item){
        set_buffer(wNameBuffer, item_name(c(item)));
        note("  The trainer uses " + item_name(c(item)));
        print("_AIBattleUseItemText");
        left--;
        m_enemy_used_item = true;
    };
    const auto heals = [&](const char* item, int amount){
        set_big(wEnemyMonHP, std::min(most, hp + amount));
        says(item);
        draw_hud();
    };
    const auto raises = [&](const char* item, int stat){
        says(item);
        const uint8_t turn = ram(hWhoseTurn);
        ram(hWhoseTurn) = 1;
        change_stage(false, stat, 1, false);
        ram(hWhoseTurn) = turn;
    };
    const auto cures = [&](){
        ram(wEnemyMonStatus) = 0;
        ram(wEnemyBattleStatus3) &= (uint8_t)~TOXIC;
        set_stages_stats(false);
    };
    const auto changes = [&](){
        int others = 0;
        int next = -1;
        for (int index = 0; index < ram(wEnemyPartyCount); index++){
            if (index != ram(wEnemyMonPartyPos) && big(wEnemyMons + index * 0x2c + 1)){
                others++;
                next = next < 0 ? index : next;
            }
        }
        if (!others){
            return;
        }
        const int from = wEnemyMons + ram(wEnemyMonPartyPos) * 0x2c;
        set_big(from + 1, hp);
        ram(from + 4) = ram(wEnemyMonStatus);
        print("_AIBattleWithdrawText");
        enemy_sends_out(next);
        m_enemy_used_item = true;
    };
    if (who == "JugglerAI"){
        if (part < 65) changes();
    }else if (who == "BlackbeltAI"){
        if (part < 32) raises("X_ATTACK", 0);
    }else if (who == "GiovanniAI"){
        if (part < 65){
            ram(wEnemyBattleStatus2) |= MIST;
            says("GUARD_SPEC");
        }
    }else if (who == "CooltrainerMAI" || who == "KogaAI"){
        if (part < 65) raises("X_ATTACK", 0);
    }else if (who == "CooltrainerFAI"){
        if (part < 65 || !m_source.yellow()){
            if (below(10)){
                heals("HYPER_POTION", 200);
            }else if (below(5)){
                changes();
            }
        }
    }else if (who == "BrockAI"){
        if (ram(wEnemyMonStatus)){
            cures();
            says("FULL_HEAL");
        }
    }else if (who == "MistyAI" || who == "BrunoAI"){
        if (part < 65) raises("X_DEFEND", 1);
    }else if (who == "LtSurgeAI"){
        if (part < 65) raises("X_SPEED", 2);
    }else if (who == "ErikaAI"){
        if (part < 129 && below(10)) heals("SUPER_POTION", 50);
    }else if (who == "BlaineAI"){
        //  (In Red and Blue even with all of its HP.)
        if (part < 65 && (!m_source.yellow() || below(10))) heals("SUPER_POTION", 50);
    }else if (who == "SabrinaAI"){
        if (part < 65 && below(10)) heals("HYPER_POTION", 200);
    }else if (who == "Rival2AI"){
        if (part < 32 && below(5)) heals("POTION", 20);
    }else if (who == "Rival3AI"){
        if (part < 32 && below(5)){
            cures();
            heals("FULL_RESTORE", most);
        }
    }else if (who == "LoreleiAI"){
        if (part < 129 && below(5)) heals("SUPER_POTION", 50);
    }else if (who == "AgathaAI"){
        if (part < 20){
            changes();
        }else if (part < 129 && below(4)){
            heals("SUPER_POTION", 50);
        }
    }else if (who == "LanceAI"){
        if (part < 129 && below(5)) heals("HYPER_POTION", 200);
    }
}


}
}
