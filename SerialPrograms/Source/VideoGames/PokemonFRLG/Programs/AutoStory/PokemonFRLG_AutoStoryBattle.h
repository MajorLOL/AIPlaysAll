/*  Pokemon FRLG Autostory Battles
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Battles for the Autostory: pick the move that does the most damage
 *  against the opponent (move names and the opponent are read with OCR,
 *  types and power come from the decomp data), decide which moves to learn,
 *  send in the next Pokemon when the lead faints, run, catch.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStoryBattle_H
#define PokemonAutomation_PokemonFRLG_AutoStoryBattle_H

#include <stdint.h>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "AIPlaysAll/AIPlaysAll_FightRecap.h"
#include "PokemonFRLG_AutoStoryDex.h"
#include "PokemonFRLG_AutoStoryRefusedMove.h"

namespace PokemonAutomation{

template <typename Type> class ControllerContext;
class ImageViewRGB32;

namespace NintendoSwitch{

class ConsoleHandle;
class ProController;
using ProControllerContext = ControllerContext<ProController>;

namespace PokemonFRLG{


enum class StoryBattleKind{
    TRAINER,        //  Fight until it ends.
    WILD,           //  Wild battle: fight or run, as the settings say.
    WILD_FIGHT,     //  Wild battle that has to be won (the Marowak ghost).
    WILD_RUN,       //  Run away (Snorlax).
    CATCH,          //  Catch one of the wanted species, run from the others.
};

enum class StoryBattleResult{
    WON,            //  The battle ended and we did not run.
    RAN,
    CAUGHT,
    LEAD_FAINTED,   //  The lead fainted (the battle may have gone on with the next one).
    NO_BATTLE,      //  No battle showed up.
    LOST,           //  The whole party fainted ("... whited out!").
    OUT_OF_BALLS,   //  A legendary Pokemon and no ball left in the bag: the battle is
                    //  still on (the caller loads the save in front of it).
};

//  Listens for the shiny sound the whole time the program runs (an audio
//  inference session of its own). The battle code starts looking only once
//  the battle is noticed, and that can be after the intro: the transition,
//  the wild Pokemon sliding in and its sparkles (in a cave in the dark only
//  the battle text shows a battle).
class StoryShinyWatch{
public:
    StoryShinyWatch(ConsoleHandle& console, ProControllerContext& context);
    ~StoryShinyWatch();

    //  The shiny sound was heard between "from" and "to", and after the last
    //  consume().
    bool heard(WallClock from, WallClock to) const;
    //  What was heard so far belongs to a battle that is over.
    void consume();
    //  Sound came in at all: the capture card's audio input is set.
    bool has_sound() const;
    //  When it started listening, and since when with the same detector.
    WallClock started() const{ return m_started; }
    WallClock detector_started() const{ return m_detector_started; }
    //  Start over with a new detector: while nothing comes close to the
    //  sound, the detector keeps a history of its scores.
    void restart();

private:
    struct Data;
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    WallClock m_started;
    WallClock m_detector_started;
    bool m_had_sound = false;
    mutable std::mutex m_lock;
    std::vector<WallClock> m_heard;     //  the last few times
    WallClock m_consumed = WallClock::min();
    std::unique_ptr<Data> m_data;
};


//  The game must be in English: move names, the opponent and the battle text
//  are read with English OCR.
//  A member of the team (party slot order outside of battle). For trainer
//  battles where the team plays together (the Elite Four).
struct StoryTeamMember{
    std::set<std::string> line;     //  slugs of its evolution line
    AutoStoryDex::Type type1;       //  its types (the final evolution's)
    AutoStoryDex::Type type2;
    std::vector<AutoStoryDex::Type> attacks;    //  types its moves hit with
    double strength = 1.0;          //  higher level than the others: more
    bool fights = true;             //  false: only carried along (Cut helper)
};

struct StoryBattleSettings{
    bool wild_run = false;
    //  The legendary Pokemon of a legendary step (its slug): the scene says
    //  which it is, whatever the name reads as ("MEHTHO": MEOWTH as likely
    //  as MEWTWO).
    std::string legendary_species;

    //  Types of the lead (same-type attack bonus).
    AutoStoryDex::Type lead_type1 = AutoStoryDex::Type::NORMAL;
    AutoStoryDex::Type lead_type2 = AutoStoryDex::Type::NORMAL;

    //  For StoryBattleKind::CATCH: Pokemon Automation slugs. Also caught
    //  when met in a StoryBattleKind::WILD battle.
    std::set<std::string> catch_species;
    uint16_t catch_balls = 5;

    //  Not empty: trainer battles are fought by the whole team. The best
    //  answer to each opponent comes in (free when the game asks "Will
    //  PLAYER change POKeMON?", and when one faints).
    std::vector<StoryTeamMember> team;

    //  Training a weak team member in front (StoryBattleKind::WILD_FIGHT):
    //  it is sent out first, so it gets half the experience, then the
    //  Pokemon at this battle position (1-5) comes in and fights. 0: no.
    int share_position = 0;
    //  The member fights alone, but against a foe it needs many turns for
    //  (Electrode against Onix in Victory Road: SPARK does nothing, SWIFT a
    //  twentieth of its HP), the Pokemon at this battle position still
    //  comes in. 0: never.
    int slow_share_position = 0;
    //  The types of the one that comes in, and the member's evolution line
    //  (slugs: to know when the member is the one learning a move).
    AutoStoryDex::Type share_type1 = AutoStoryDex::Type::NORMAL;
    AutoStoryDex::Type share_type2 = AutoStoryDex::Type::NORMAL;
    std::set<std::string> share_members;
    //  The species and level of the one that comes in, if they were read.
    const AutoStoryDex::SpeciesInfo* share_species = nullptr;
    int share_level = 0;
    //  A Pokemon in training for its evolution (StepType::RAISE) learns no new
    //  move: NO to every "make it forget a move?" (its moves are not known to
    //  the program, and no move is worth less than the evolution).
    bool never_learn = false;
    //  The option "Keep Sweet Scent": SWEET SCENT is learned when it is
    //  offered and never forgotten, as an HM (for Shiny Hunt - Sweet Scent
    //  after the story).
    bool keep_sweet_scent = false;
    //  The option "Short story", Venusaur: RETURN is kept as an HM. Its power
    //  (102 for a Pokemon that likes the player) is not known to the program,
    //  which counts it as 50 and would give it up for SOLARBEAM.
    bool keep_return = false;

    //  The species and level of the one that fights, if known (training):
    //  the moves are then valued by the damage they do with its stats
    //  against the foe's (a Voltorb's TACKLE does less than SONICBOOM),
    //  the foe taken to be about as strong. Not known: by power and type.
    const AutoStoryDex::SpeciesInfo* lead_species = nullptr;
    int lead_level = 0;
    //  The highest level of the wild Pokemon where a training is: the foe is
    //  taken to be of that level. 0: not known, about as strong.
    int foe_level = 0;

    //  The option "X items instead of training" (a big trainer fight): the
    //  X items to use, in order, one letter each (S X SPECIAL, A X ATTACK,
    //  P X SPEED, D X DEFEND, Y X ACCURACY), against the trainer's Pokemon
    //  "x_species" (slug), while the lead is out. Empty: none.
    std::string x_items;
    std::string x_species;

    //  Not null: a wild Pokemon whose shiny sound played in the intro, or
    //  that has its species' shiny colors (PokemonFRLG_ShinyColorReader.h), is
    //  caught with the best ball in the bag (the Safari Zone: SAFARI BALLs),
    //  until it is caught, gets away or the balls run out. "shiny_catch"
    //  false: only noticed (no room for it in the party yet).
    const StoryShinyWatch* shiny_watch = nullptr;
    bool shiny_catch = true;
    //  Not empty: asked when a shiny is heard, with what it is ("a shiny
    //  Pidgey"), before it is caught. False: it is not caught. (The shiny
    //  alarm of a Twitch stream: the chat votes !go or !ignore.)
    std::function<bool(const std::string& what)> shiny_ask;
    //  Not empty: told when a shiny is heard, before shiny_ask, while the
    //  shiny is on the screen: its species (a slug, empty when not read) and
    //  what is done with it, in a line. (AIPlaysAll: the message with its
    //  picture, story_shiny_messages().)
    std::function<void(const std::string& species, const std::string& plan)> shiny_seen;
    //  A shiny that is not caught (no ball left, or none of them caught it)
    //  is never attacked. True: the battle is left as it is, for the user to
    //  go on by hand, and run_story_battle() throws StoryShinyLeft (the Level
    //  Trainer). False: it is run from (the AutoStory, days without anyone
    //  there: it would stand still at the first shiny without a ball).
    bool shiny_stop = false;
    //  A legendary Pokemon: caught with the best ball in the bag until the
    //  balls run out. The Master Ball only with "legendary_master" (a shiny
    //  never gets it): it is kept for the roaming legendary, which flees at
    //  once.
    bool catch_legendary = false;
    bool legendary_master = false;

    //  A scene follows the battle without the overworld coming back (the
    //  Champion: Oak, the Hall of Fame, the credits): the battle is over
    //  once overworld text shows after it. The next step goes through it.
    bool scene_after = false;
    //  No Master Ball for it: its HP is brought down first with the weakest
    //  move, as long as one more hit surely leaves it some (watched on its
    //  HP bar). Catch rate 3: at full HP an ULTRA BALL catches it about 0.8%
    //  of the time, at a fifth of its HP about 2%.
    bool weaken_legendary = false;
    //  The party (party slot order) while a legendary Pokemon is weakened.
    //  Once the weakest move of the one out could make it faint, a member
    //  with SONICBOOM or DRAGON RAGE (damage that never varies) comes in
    //  and takes it lower. Empty: not done.
    std::vector<StoryTeamMember> weaken_party;
    //  Not 0: ZAPDOS leads into the battle with this legendary Pokemon, for its
    //  THUNDER WAVE. Once the foe is paralyzed (every ball catches it half as
    //  often again, and it loses one turn in four), the team's own lead, which
    //  waits at this battle position (1-5), comes in for the weakening.
    int paralyzer_back = 0;

    //  For the POKeDEX: a wild Pokemon of these species (slugs; not caught
    //  yet) is caught with the cheapest ball in the bag (POKe BALL first,
    //  then GREAT, then ULTRA; never the Master Ball), up to
    //  "dex_max_throws" balls a battle, at full HP (the team would knock it
    //  out). In the Safari Zone: bait, rocks and SAFARI BALLs as Pokemon
    //  Automation's table of Safari actions has them (safari_balls_left),
    //  until it is caught or flees. The others are run from
    //  (StoryBattleKind::CATCH).
    std::set<std::string> dex_species;
    int dex_max_throws = 20;
    //  One hit with the weakest move of the lead before the first ball at one
    //  of dex_species (not at a shiny, not in the Safari Zone). For a lead that
    //  is about as weak as they are (the Professor Oak Challenge: the caller
    //  works out that a hit leaves them some HP): at half its HP a Pokemon is
    //  caught twice as often as at full HP.
    bool dex_hit_first = false;
    //  All species of the DEX step, caught or not as the program knows: the
    //  game's ball mark decides for those met (StoryBattleMemory::foe_mark).
    std::set<std::string> dex_all;
    //  Of dex_species: more than one wanted (the others to evolve): caught
    //  even when the game shows the ball mark (one is caught already).
    std::set<std::string> dex_extra;
    //  Only shiny ones of dex_species (the collection's "Shiny only"): the
    //  others are run from, the ball mark does not matter.
    bool dex_shiny_only = false;
    //  In a Safari Game: the SAFARI BALLs left of its 30. Pokemon
    //  Automation's table of Safari actions goes by them: for a species
    //  that is wanted it says what to do turn by turn (bait first for the
    //  ones that are hard to catch and quick to flee, a rock before the
    //  last ball). See PokemonFRLG_AutoStorySafari.h.
    int safari_balls_left = 30;

    //  The roaming legendary (StepType::ROAM): met, it gets the MASTER BALL
    //  at once (it flees on its first turn; a ball goes before any move).
    std::set<std::string> roamer_species;

    //  Trainer battles: below a third of its HP, the Pokemon that is out
    //  gets the best healing item of the bag (Full Restore, Max Potion,
    //  Hyper/Super Potion...). In the League, played as one gauntlet (the PP
    //  do not come back between the rooms), the Champion is beaten far more
    //  often (team_sim --gauntlet). Off in the League again (chapters 13
    //  and 15), but for its last battle: it has fewer of them, worth more
    //  between the rooms (league-again-sim).
    bool heal_in_battle = true;

    //  Set by run_story_battle(): a trainer battle. LEECH SEED is worth its
    //  turn there where it brings the foe down sooner (a wild battle is over
    //  soon, or run from).
    bool trainer_battle = false;

    //  Experimental (the option "Faster battles"): the end of a battle is
    //  looked for when the screen fades to black, not only after 6 seconds
    //  without anything of a battle on it. The game fades out at the end of
    //  every battle (battle_main.c: HandleEndTurn_FinishBattle); once the
    //  picture is back and nothing of a battle shows, one press of + tells:
    //  the start menu opens only where the player is free to move. Whatever
    //  else it finds there (an evolution, text, a whiteout) is left to the
    //  loop as before. Not while catching, and not once the party fainted.
    bool fast_end = false;
};

//  What the battle logic remembers between battles.
struct StoryBattleMemory{
    //  The lead's moves in menu order, as indexes into AutoStoryDex::moves().
    //  -1 = not known (or empty). Read from the FIGHT menu every turn.
    int moves[4] = {-1, -1, -1, -1};
    //  What each move name looked like when it was last read, and what it
    //  read as (read_fight_menu()): the same picture again is the same
    //  move, without reading it again. Reading the four names took 1.2 to
    //  1.6 seconds every turn (the log of 12 December 2026, Victory Road
    //  training: 21:22:39.1 to 21:22:40.7 for one turn of one battle).
    std::vector<uint8_t> move_name_look[4];
    int move_name_read[4] = {-1, -1, -1, -1};
    uint64_t move_names_reused = 0;
    uint64_t battles = 0;
    uint64_t lead_faints = 0;
    //  What was seen of the last battle, for the overview of it on the stream
    //  (AIPlaysAll_FightRecap.h).
    AIPlaysAll::FightRecap::FightNotes fight;
    //  Set when "... grew to LV. X!" was seen. The grinding clears it after
    //  reading the lead's level.
    bool level_up_seen = false;
    //  How many times that text was seen (of any Pokemon of the party).
    uint64_t level_ups = 0;
    //  Moves found to be out of PP (bit per slot): picking them just brings
    //  the move list back ("There's no PP left for this move!"). Cleared
    //  when the party is healed.
    uint8_t no_pp = 0;
    //  How often each slot's move was picked since the party was last healed
    //  (a pick that did not happen counts too: rather too few PP than too
    //  many). With the move's PP it tells how many attacks are left before
    //  the FIGHT menu shows a move in red. Cleared with no_pp.
    uint8_t pp_used[4] = {0, 0, 0, 0};
    //  Moves the game refused although they have PP: the foe's DISABLE. Left
    //  out for a moment, then tried again.
    StoryRefusedMoves refused;
    //  "X has no moves left!": no PP for any move of the one that is out. The
    //  game takes STRUGGLE by itself when FIGHT is picked, no move list comes.
    bool no_moves_left = false;
    int no_list_in_row = 0;         //  FIGHT picked, no move list: turns in a row
    //  Team play: the members it was read of since the party was last healed.
    std::set<int> team_no_moves;
    //  The party was healed (or the save reloaded): all PP back.
    void pp_restored(){
        forget_pp();
        team_no_moves.clear();
    }
    void forget_pp(){
        no_pp = 0;
        no_moves_left = false;
        no_list_in_row = 0;
        refused.reset();
        for (uint8_t& used : pp_used){
            used = 0;
        }
    }
    //  Moves that do nothing to the foe (bit per slot): an ability absorbs
    //  them (WATER ABSORB, FLASH FIRE; also on a DITTO that took the form of
    //  the player's Pokemon) or the foe is immune. Left out until the foe
    //  changes. A turn without damage alone does not tell: the player's
    //  Pokemon may not have moved (asleep, paralyzed, confused) or missed.
    //  So after such a turn the same move is used again, for two turns in a
    //  row. Where an ability of the species may take the move
    //  (story_foe_may_swallow()), or from the third turn on, another move is
    //  tried once ("probe"); only if that one (or any other) did damage and
    //  the first one again did not, the first one does nothing.
    uint8_t useless = 0;
    uint8_t probe = 0;              //  left out for the next pick only
    uint8_t no_damage[4] = {0, 0, 0, 0};
    //  The move of "slot" missed, or it was not used: the ones that took none
    //  before it, which it was tried instead of, stay out for one more pick.
    void suspects_left_out(int slot){
        for (int i = 0; i < 4; i++){
            if (i != slot && no_damage[slot] == 0 && no_damage[i] > 0){
                probe |= (uint8_t)(1 << i);
            }
        }
    }
    int damage_turns = 0;           //  turns in which the foe lost HP
    int damage_turns_at[4] = {0, 0, 0, 0};  //  ... when a slot first did nothing
    double foe_hp = -1;             //  the foe's HP bar when the last move was picked
    //  The battle's text said since then why the move could not take any HP:
    //  the player's Pokemon did not move, or it missed (story_says_no_hit()).
    bool no_hit_read = false;
    //  Turns in a row in which the move took none of the foe's HP (a heal
    //  of the foe not counted). Many in a row while every move does damage
    //  by its type: the active one cannot hit (confused, asleep, the foe's
    //  evasion up): in a trainer battle another team member comes in.
    int dry_turns = 0;
    const AutoStoryDex::SpeciesInfo* foe_for_hp = nullptr;
    //  LEECH SEED on this foe: how often it was picked, and whether the foe
    //  lost HP after it.
    int seed_picks = 0;
    bool foe_seeded = false;

    void reset_foe(){
        useless = 0;
        probe = 0;
        damage_turns = 0;
        dry_turns = 0;
        for (int i = 0; i < 4; i++){
            no_damage[i] = 0;
            damage_turns_at[i] = 0;
        }
        foe_hp = -1;
        foe_for_hp = nullptr;
        seed_picks = 0;
        foe_seeded = false;
    }
    //  Another Pokemon of the player's came in: its moves are not known
    //  yet, and what the slots of the one before did to this foe says
    //  nothing about them. (The Champion's BLASTOISE: VAPOREON's HYDRO PUMP
    //  in slot 4, out of PP, "took none of the foe's HP" twice. Slot 4 stayed
    //  left out for everyone who came in after it: CHARIZARD's WING ATTACK,
    //  LAPRAS's STRENGTH, and ZAPDOS and ARTICUNO, whose only attacks are in
    //  slot 4, used THUNDER WAVE six times and MIST fifteen times.)
    void reset_active(){
        forget_pp();
        fight.own_changed();
        last_slot = -1;
        list_back = 0;
        for (int& m : moves){
            m = -1;
        }
        reset_foe();
    }
    //  The slot picked last, -1 if none in this battle.
    int last_slot = -1;
    WallClock last_picked = WallClock::min();   //  when (for "fight")
    //  How many times in a row the move list came back after picking
    //  "last_slot" (a press the game missed brings it back once).
    int list_back = 0;
    //  The species caught in the last battle ("" if none). A shiny counts
    //  only if it was one of the wanted species.
    std::string caught;
    //  The last battle was against a shiny (its species, "" if not read),
    //  it was caught, and it went to the PC (the party was full).
    bool shiny = false;
    std::string shiny_species;
    bool shiny_caught = false;
    bool shiny_to_pc = false;
    //  The last battle: a ball caught a species new to the POKeDEX (its
    //  page came up), the Safari Game ended in it (the last SAFARI BALL
    //  missed: "You're out of SAFARI BALLS! Game over!"), no ball was left
    //  in the bag for a species wanted for the POKeDEX.
    bool dex_registered = false;
    bool safari_over = false;
    bool no_balls = false;
    //  The last battle, a legendary Pokemon (StoryBattleSettings::
    //  catch_legendary): the balls thrown at it, what they are worth in
    //  POKe BALLs (a GREAT BALL catches 1.5 times as often, an ULTRA BALL
    //  twice), and whether the bag ran out of them.
    int legendary_balls = 0;
    double legendary_ball_worth = 0;
    bool legendary_no_balls = false;
    //  ULTRA BALLs thrown at it. With ten or more a try ends when they are
    //  gone (legendary_no_balls too): see throw_best_ball().
    static constexpr int LEGENDARY_ULTRA_TRY = 10;
    //  The one that led for THUNDER WAVE (StoryBattleSettings::paralyzer_back)
    //  does not have that move (any more).
    bool no_thunder_wave = false;
    int legendary_ultra_balls = 0;
    //  The ball mark of the foe's box in the last (wild) battle: the game
    //  shows it for a species caught before. 1: there, 0: not there, -1:
    //  not seen (a trainer battle, the box not found). A species the
    //  program wanted that had the mark (not caught again), and one it had
    //  as caught that had none (caught for the POKeDEX).
    int foe_mark = -1;
    std::string owned_by_mark;
    std::string dex_by_mark;
    //  The foe of the last (wild) battle was one of the two NIDORANs, and
    //  the mark at the end of its name told which (the mark itself, or what
    //  the text reading made of it). Not told, they read alike: the female
    //  one.
    bool nidoran_told = false;
    //  SAFARI BALLs thrown in the last battle.
    int safari_balls = 0;
    //  Shared experience: the moves of the member that stayed out, and the
    //  last "X is trying to learn Y." text (who learns).
    int member_moves[4] = {-1, -1, -1, -1};
    std::string learner;
    //  "member_moves" are read and still right: they change only with a
    //  level-up (a move learned on its own, an evolution) or a move learned
    //  in its place (then they are kept up to date).
    bool member_moves_known = false;
    //  The HP bar of the player's Pokemon (the one out) the last time it was
    //  seen in the last battle: 0 to 1. -1 if not seen.
    double player_hp = -1;
    //  Team play: the members (team indexes) that fought in the last
    //  battle, and those that fainted in it.
    std::set<int> team_used;
    std::set<int> team_fainted;
    //  ... and the HP bar of each the last time it was out (0 to 1, -1 not
    //  known). Kept from battle to battle (set to 1 when healed).
    double team_hp[6] = {-1, -1, -1, -1, -1, -1};
    //  The members that are down: fainted in a battle and not revived since
    //  (no REVIVE, no Pokemon Center). Kept from battle to battle: such a
    //  member cannot come in ("X has no energy left to battle!"), and with
    //  the first of the team down the game starts the battle with the next
    //  one. (The League without REVIVEs: ELECTRODE, down since Lorelei, was
    //  the pick against Lance's GYARADOS. The menu stayed open, the program
    //  took that for a faint, and from there on its order of the party was
    //  not the game's: ZAPDOS came in for LAPRAS, CHARIZARD counted as down.)
    //  Also the ones a pick found out about. Not known after the program
    //  was started again: found out then.
    std::set<int> team_down;
    //  Of the last team battle: the members that fight (not the ones only
    //  carried along), and how many of them were down already when it began.
    int team_fighters = 0;
    int team_down_at_start = 0;
    //  No healing item was found in the bag: not looked for again until
    //  items are bought.
    bool no_heal_items = false;
    //  FULL RESTOREs and MAX POTIONs used in the last battle.
    int restores_used = 0;
    //  The last battle: its battle menu came up; its win was read (the EXP
    //  of a wild battle, "PLAYER defeated ...!", the money); its last texts,
    //  as read. A battle that ends without a win read may have been lost:
    //  story_battle() then looks where the player stands.
    bool menu_seen = false;
    bool win_read = false;
    std::vector<std::string> last_texts;
    //  "Faster battles" (StoryBattleSettings::fast_end): battles whose end
    //  was found by the fade to black, fades after which the player was not
    //  free to move (the loop went on as before), and the time from the
    //  fade to the end of those found, in milliseconds.
    uint64_t fast_ends = 0;
    uint64_t fast_end_misses = 0;
    uint64_t fast_end_ms = 0;
    //  Also "Faster battles": battles whose end was found right after their
    //  last text (the EXP of a wild battle, the money of a trainer battle;
    //  a short look, then the start menu), looks after which
    //  the start menu did not open, and the time from the last A to the
    //  end of those found, in milliseconds.
    uint64_t exp_ends = 0;
    uint64_t exp_end_misses = 0;
    uint64_t exp_end_ms = 0;
};


//  Thrown by run_story_battle() with StoryBattleSettings::shiny_stop: a shiny
//  was not caught, and the battle is still on, at its battle menu. "species":
//  its slug, empty when not read. "why": a sentence for the message.
struct StoryShinyLeft{
    std::string species;
    std::string why;
};

//  Run a battle from its start (intro text included) until the player is
//  back in the overworld. Throws OperationFailedException if the screen is
//  not understood for a long time.
StoryBattleResult run_story_battle(
    ConsoleHandle& console, ProControllerContext& context,
    StoryBattleKind kind,
    const StoryBattleSettings& settings,
    StoryBattleMemory& memory
);

//  Weakening a legendary Pokemon with damage that never varies (SONICBOOM:
//  20 HP, DRAGON RAGE: 40). Its level where the game has it at one fixed
//  level (0: not known), the share of its HP one such hit takes at the
//  least HP it can have at that level (-1: not known), whether one more hit
//  surely leaves it some HP (its bar "foe_hp", 0 to 1; a margin of two of
//  the bar's 48 columns for reading), and whether a member of this line can
//  have such a move (VOLTORB, MAGNEMITE: SONICBOOM; DRATINI, GYARADOS:
//  DRAGON RAGE).
int story_legendary_level(const std::string& slug);
double fixed_damage_share(const std::string& slug, int damage);
bool fixed_damage_hit_safe(double foe_hp, double share);
//  The same with a move whose damage varies: "drop" is the most one hit of
//  the one that is out took so far (0 to 1; -1: none yet). Without one, a hit
//  only at the start of the battle ("first"), or at a foe with most of its HP.
bool story_weaken_hit_safe(double foe_hp, double drop, bool first);
//  Whether a legendary Pokemon still has to lose HP before the balls: the game
//  counts its HP for a ball in steps for them, and the last one is a quarter.
bool story_weaken_more(double foe_hp);
//  Whether it knows RECOVER at the level the game gives it.
bool story_legendary_heals(const std::string& slug);
//  Whether hits that took at most "drop" (-1: not known) are worth their
//  turns against it.
bool story_weaken_worth(const std::string& slug, double drop);
//  The slot of the move to weaken a Pokemon with: the one whose hit does the
//  least damage, without "excluded" (bit mask) and without a hit of more than
//  "strongest" (-1: any). Below 0: none that takes some of its HP, only one
//  that is too strong, or no move was read. A hit's points (0: does nothing),
//  and the most of them that surely leaves the foe some HP ("drop_per_score":
//  the most a hit took so far for each point; -1: not known).
constexpr int STORY_WEAKEN_NONE = -1;
constexpr int STORY_WEAKEN_TOO_STRONG = -2;
constexpr int STORY_WEAKEN_NOT_READ = -3;
int story_weaken_move(
    const int moves[4], const StoryBattleSettings& settings, const std::string& foe,
    uint8_t excluded, double strongest
);
double story_hit_score(int move, const StoryBattleSettings& settings, const std::string& foe);
double story_weaken_strongest(double foe_hp, double drop_per_score);
bool fixed_damage_line(const std::set<std::string>& line);

//  Few attacks left: the PP of the moves that do damage, counted from what
//  was used since the last heal, is down to a third. Wild battles then only
//  cost what the trainers ahead need. False while the moves are not known.
bool low_on_damage_pp(const StoryBattleMemory& memory, int* left = nullptr, int* total = nullptr);

//  A move that is never forgotten: an HM, and SWEET SCENT with the option
//  "Keep Sweet Scent".
bool story_keeps_move(int move, const StoryBattleSettings& settings);

//  Decide whether to learn "new_move" instead of one of "moves".
//  Returns the slot (0-3) to forget, or -1 to skip the new move.
//  HM moves are never forgotten.
int choose_move_to_forget(
    const int moves[4], int new_move,
    const StoryBattleSettings& settings
);

//  The slot (0-3) of the move that a turn against this foe gets (its slug;
//  empty: not known), of moves[] (-1: not read), and the turns the best of
//  them takes to win, as estimated (-1: not known).
int story_best_move(const int moves[4], const StoryBattleSettings& settings, const std::string& foe);
//  The same as the battle goes: without the moves that are out of PP, refused
//  or do nothing to this foe, and LEECH SEED where it is worth its turn
//  ("foe_hp": 0 to 1).
int story_pick_move(
    Logger& logger, StoryBattleMemory& memory, const StoryBattleSettings& settings,
    const std::string& foe, double foe_hp
);
int story_turns_to_win(const int moves[4], const StoryBattleSettings& settings, const std::string& foe);

//  Can a hit of this type ("fire") do nothing to this foe (its slug) although
//  its own types say it does damage: an ability takes it (WATER ABSORB), or the
//  foe's type changes in the battle (DITTO). Yes for a foe that was not read.
bool story_foe_may_swallow(const std::string& foe, const std::string& type);

//  The value of a move without knowing the opponent (power, accuracy,
//  same-type bonus). Used to decide what to learn.
double move_value(int move, const StoryBattleSettings& settings);

//  Read the text in a box of the game screen with OCR (lower case, lines
//  joined by spaces). "bright": white text on a dark background (battle
//  text), otherwise dark text on a light background. Accents and "¡" "¿"
//  are left out (story_fold()). "language": None for the game's
//  (story_language()); AI Plays gives its own.
std::string read_story_text(
    ConsoleHandle& console, const ImageFloatBox& box, bool bright,
    Language language = Language::None
);

//  The same from a picture that is made black and white already, the letters
//  black: one of the game's text boxes, cut into its lines where that can be
//  done (PokemonFRLG_AutoStoryTextLines.h). "game_pixel": how many pixels of
//  the picture one pixel of the game is high.
std::string read_story_letters(Language language, const ImageViewRGB32& black_white, double game_pixel);

//  The description of the item under the cursor in the bag ("frame": a whole
//  capture frame), both text colors tried.
std::string read_story_bag_text(const ImageViewRGB32& frame);

//  The same for what people say, which read_story_text() does not see: a
//  man's words are blue, a woman's red (dark text is read as well). For the
//  log: nothing is decided by it yet.
std::string read_people_text(ConsoleHandle& console, const ImageFloatBox& box);


//  The picture readers of the battle loop. They read a whole capture frame
//  (the game screen is cut out of it like everywhere in FRLG) and are
//  declared here so the unit tests can run them on the pictures of the test
//  repository (PokemonFRLG_AutoStoryReaders_Tests.cpp).
//
//  An HP bar of a single battle: the filled part (0 to 1) of the 48 pixel
//  bar that starts at "left" (GBA pixels) in rows "top" to "bottom", or -1:
//  no such bar shows there.
double read_hp_bar(const ImageViewRGB32& frame, double left, double top, double bottom);
//  The player's Pokemon (its box at the bottom right) and the foe's (top
//  left). 1 is a full bar, -1: no bar to be read.
double read_player_hp(const ImageViewRGB32& frame);
double read_foe_hp(const ImageViewRGB32& frame);
//  Both HP boxes are on the screen, and the player's Pokemon has HP left. (A
//  bar alone is not enough: the dark background of an evolution goes brighter
//  and darker, and reads as two bars now and then.)
bool both_hp_boxes(const ImageViewRGB32& frame);
//  The ball mark in the foe's box (the species is caught already): 1 the mark,
//  0 the box without it, -1 no box to be read.
int read_caught_mark(const ImageViewRGB32& frame);
//  The foe is paralyzed (the yellow "PAR" in its box): 1 yes, 0 no, -1 its HP
//  bar was not read. For a battle menu, where the box stands: a backdrop of sand
//  without it is as yellow.
int read_foe_paralyzed(const ImageViewRGB32& frame);
//  The move name in the FIGHT menu's slot "slot" (0 top left, 1 top right,
//  2 bottom left, 3 bottom right), as the battle loop reads it; empty if
//  none is read. (The tester pictures pin it: GROWL read as FLAIL, #259.)
std::string read_fight_menu_move(Logger& logger, const ImageViewRGB32& frame, size_t slot);
//  Whether that slot holds no move: the game draws a "-" there.
bool fight_menu_slot_empty(const ImageViewRGB32& frame, size_t slot);


}
}
}
#endif
