/*  Game Boy Story Generator: a battle of Gold, Silver, Crystal
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The two who fight stand in the game's memory (wBattleMon, wEnemyMon, their
 *  stat levels and states); here is only what nobody reads from outside.
 *
 */

#ifndef GBStoryGen_Model_Gen2_Battle_H
#define GBStoryGen_Model_Gen2_Battle_H

#include <string>
#include <vector>

namespace GBStoryGen{
namespace Gen2{


//  Fields of wBattleMon and wEnemyMon.
namespace InBattle{
enum Field{
    SPECIES = 0, ITEM = 1, MOVES = 2, DVS = 6, PP = 8, HAPPINESS = 12, LEVEL = 13, STATUS = 14, HP = 16, MAX_HP = 18, STATS = 20, TYPES = 30,
    LENGTH = 32,
};
}
//  A bit of one of the five bytes of states.
struct State{ int byte = 1; int bit = 0; };
namespace States{
constexpr State
    NIGHTMARE{1, 0}, CURSE{1, 1}, PROTECT{1, 2}, IDENTIFIED{1, 3}, PERISH{1, 4}, ENDURE{1, 5}, ROLLOUT{1, 6}, IN_LOVE{1, 7}, CURLED{2, 0}, BIDE{3, 0}, RAMPAGE{3, 1},
    IN_LOOP{3, 2}, FLINCHED{3, 3}, CHARGED{3, 4}, UNDERGROUND{3, 5}, FLYING{3, 6}, CONFUSED{3, 7}, X_ACCURACY{4, 0}, MIST{4, 1}, FOCUS_ENERGY{4, 2},
    SUBSTITUTE{4, 4}, RECHARGE{4, 5}, RAGE{4, 6}, LEECH_SEED{4, 7}, TOXIC{5, 0}, TRANSFORMED{5, 3}, ENCORED{5, 4}, LOCK_ON{5, 5}, DESTINY_BOND{5, 6}, CANT_RUN{5, 7};
}
enum Status{ ASLEEP = 7, POISONED = 8, BURNED = 16, FROZEN = 32, PARALYZED = 64 };
enum StatLevel{ ATTACK = 0, DEFENSE = 1, SPEED = 2, SPECIAL_ATTACK = 3, SPECIAL_DEFENSE = 4, ACCURACY = 5, EVASION = 6, ABILITY = 7 };
enum Screen{ SPIKES = 1, SAFEGUARD = 4, LIGHT_SCREEN = 8, REFLECT = 16 };

struct Fighter{
    bool enemy = false;
    int mon = 0;                    //  Address of its fields
    int levels = 0;
    int states[6] = {};
    int screens = 0;
    int disable = 0;                //  Slot << 4 | turns
    int plain[5] = {};              //  Stats without levels, badges, illnesses
    bool shown = false;

    int slot = 0;                   //  Of the move that it uses
    int move = 0;
    int effect = 0;
    int power = 0;
    int type = 0;
    int accuracy = 0;
    int chance = 0;

    int toxic = 0;
    int confused = 0;
    int rolls = 0;                  //  Turns or hits that go on
    int rage = 0;
    int fury = 0;
    int encore = 0;
    int perish = 0;
    int wrap = 0;
    int wrap_move = 0;
    int substitute = 0;
    int protects = 0;
    int future = 0;
    int future_damage = 0;
    int light_screen = 0;
    int reflect = 0;
    int safeguard = 0;
    int taken = 0;                  //  Damage while it stores energy
    int last_move = 0;
    int last_counter = 0;
    int disabled_move = 0;
    int turns = 0;
    int hits = 0;
    int dvs = 0;                    //  Its own, before it transformed
    int own_species = 0;
    bool minimized = false;
    bool charging = false;
    bool just_frozen = false;
    bool switches = false;
};
struct Fight{
    Fighter side[2];
    int turn = 0;                   //  Who acts: 0 the player, 1 the enemy
    Fighter& user(){ return side[turn]; }
    Fighter& target(){ return side[1 - turn]; }

    bool trainer = false;
    int kind = 0;                   //  wBattleType
    int trainer_class = 0;
    int trainer_items[2] = {};
    int reward = 0;
    int cleverness = 0;             //  AI_...
    int item_use = 0;

    bool over = false;
    bool forced = false;            //  Somebody was blown away or left
    int result = 0;                 //  0 won, 1 lost, 2 neither
    int caught = 0;
    enum Action{ MOVE, ITEM, SWITCH } action = MOVE;
    bool enemy_first = false;
    int attempts = 0;
    int participants = 0;
    int leveled = 0;
    int weather = 0;
    int weather_turns = 0;
    int coins = 0;
    bool amulet = false;

    //  While a move is worked out.
    int damage = 0;
    int critical = 0;               //  1: yes, 2: one hit does it
    bool missed = false;
    bool effect_failed = false;
    bool turn_ended = false;
    int message = 0;                //  Why a stat did not change
    int stat = 0;
    bool stat_by_two = false;
    int modifier = 10;              //  Of the types, in tenths
    bool disobeyed = false;
    size_t at = 0;                  //  The next command of the move's script
    int attack = 0;
    int defense = 0;
    int calc_power = 0;
    int level = 0;
    int kicks = 0;
};


}
}
#endif
