/*  Pokemon FRLG AutoStory Words
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The words the AutoStory looks for in what it reads of the game, in the
 *  game's language.
 *
 *  The program decides much by the text on the screen: "X grew to LV. 12!",
 *  "Gotcha! X was caught!", an item's description in the bag, the question
 *  of a YES/NO box. In the code these checks are written with the English
 *  words: story_says(text, "grew to"). This file gives the same check in the
 *  other languages of the game: in a Spanish game "grew to" is looked for as
 *  "subio al" (the game: X subio al nivel 12, with accents).
 *
 *  Where the words come from: the game's own text in each language, line by
 *  line beside the English (the poke-corpus of abcboy101, from the
 *  cartridges; github.com/abcboy101/poke-corpus). Each entry of the table
 *  is checked against it: the words are in the line that has the English
 *  words. The table has the words only, not the game's text.
 *
 *  The text is compared without case and without accents, and the
 *  inverted ! and ? are left out (story_fold()): the text reading may or
 *  may not see an accent, and the table needs only the plain letters.
 *
 *  A language without its own words (French, German, Italian for now) and a
 *  check whose words are not in the table read the English words, as before,
 *  and the log says so once (story_words_missing()).
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStoryWords_H
#define PokemonAutomation_PokemonFRLG_AutoStoryWords_H

#include <stddef.h>
#include <set>
#include <string>
#include <vector>
#include "CommonFramework/Language.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  The game's language for the reading of the AutoStory (and of the story
//  tools AI Plays shares). English until a run sets it; one program runs in
//  a window, so it is one setting for the process.
void story_set_language(Language language);
Language story_language();

//  Whether the AutoStory has the words of this language (English, Spanish).
bool story_language_supported(Language language);

//  Lower case, without accents, without the inverted ! and ?, line breaks as
//  spaces (UTF-8 in, plain letters out).
std::string story_fold(const std::string& text);

//  Whether "text" (as read_story_text() gives it: folded) has the words that
//  are "english" in the English game, in the game's language. The English
//  game: the English words themselves. Another language: one of the
//  alternatives of the table. A full stop or a comma that the text reading
//  saw inside a word does not matter ("u.sable" is "usable").
bool story_says(const std::string& text, const char* english);
bool story_says(const std::string& text, const std::string& english);

//  Whether "text" is the last line of a won trainer battle: "MAJOR got $480 for
//  winning!". Spanish has the same word for the experience of each Pokemon that
//  faints ("IVYSAUR gano 54 puntos de EXP.!"): that is not it.
bool story_says_prize(const std::string& text);

//  Whether "text" says that a battle was lost: "MAJOR is out of usable
//  POKeMON!", "Player lost against ELITE FOUR AGATHA!", "MAJOR paid $9900 as
//  the prize money...", "MAJOR panicked and lost $500...", "MAJOR whited
//  out!", and the nurse's "First, you should restore your POKeMON to full
//  health." right after it. In the English game also with a few letters read
//  wrong, as far as no other text of the game comes near.
bool story_says_lost(const std::string& text);

//  Whether "text" can be the page before "Will PLAYER change POKeMON?" (Battle
//  Style Shift): "ELITE FOUR AGATHA is about to use HAUNTER." In a language
//  without these words: any text that names a Pokemon but does not say that one
//  got experience or grew a level.
bool story_says_next_foe(const std::string& text);

//  Whether "text" says that the move just picked cannot be used now: "IVYSAUR's
//  TACKLE is disabled!" (the foe's DISABLE). Not the text of DISABLE itself
//  ("was disabled!"), nor its end ("IVYSAUR is disabled no more!").
bool story_says_disabled(const std::string& text);

//  Whether "text", of the party menu in a battle, says that the Pokemon that
//  is out cannot leave: "X can't be switched out!" (a move such as MEAN LOOK,
//  FIRE SPIN or WRAP, or its own INGRAIN) or "X's SHADOW TAG prevents
//  switching!" (an ability). The game says so only of a pick that could come
//  in otherwise: it looks at the HP of the one picked first
//  (TrySwitchInPokemon()).
bool story_says_cannot_leave(const std::string& text);

//  Whether "text", of a battle, says why the move that was just picked took
//  none of the foe's HP although nothing is wrong with the move: the player's
//  Pokemon did not move ("IVYSAUR is paralyzed! It can't move!", asleep,
//  frozen, flinched, in love, hurt itself in its confusion) or its attack
//  missed ("Foe GLOOM avoided the attack!" as well). Not the other lines when
//  they are of the foe ("Foe GLOOM is fast asleep.", "Wild PIDGEY ..."),
//  and not "It may be unable to move!", which only says that it is paralyzed
//  now. Also with the end of the line not printed yet ("... It c").
//  By this a move is only left without a verdict for one turn.
bool story_says_no_hit(const std::string& text);

//  Whether "text", a text box that came up while walking, says that a poisoned
//  Pokemon's HP ran out: "FLAREON fainted..." (nothing else of the game is so
//  short and ends so, outside of battles). "name": the letters before it.
bool story_says_fainted_walking(const std::string& text, std::string* name = nullptr);

//  Whether "text" can be the beginning of that, with the rest still to be
//  printed: "FLAREON fai". (Also the first letters of any other text.)
bool story_may_say_fainted_walking(const std::string& text);

//  Whether "name", the letters of a Pokemon's name as read, is the species
//  "slug" ("nidoran-f"), one letter of it read wrong at most.
bool story_same_name(const std::string& name, const std::string& slug);

//  Whether the Pokemon "name" that poison wore out is the one in front.
//  "member": its place in the team of the story (-1: none of it). "seen": the
//  slug last seen in front, "training": of the one that trains in front (empty:
//  not known, or none), "became": what that one was and became on the way. A
//  name that is no species (a nickname, or read badly) counts as the one in
//  front: that is who fights, and who is poisoned then.
bool story_front_wore_out(
    const std::string& name, int member, const std::string& seen,
    const std::string& training, const std::set<std::string>& became
);

//  The X item that "text", a description in the bag, is of: 'A' X ATTACK, 'D'
//  X DEFEND, 'P' X SPEED, 'Y' X ACCURACY, 'S' X SPECIAL; 0: of none of them.
//  By the letters, a few of them read wrong as well: "Aumenta el ATAQUE en
//  combate." is read as "ataoue", "ataole" or "atagle" in about half of all
//  pictures (the Q of the game's font), and a tester's 8 ATAQUE X were never
//  found (28 December 2026).
char story_x_item(const std::string& text);

//  The field move that "text" describes, the line of the party menu under the
//  cursor: "CUT", "FLY", "SURF", "STRENGTH", "FLASH", "ROCK SMASH" or
//  "WATERFALL"; empty: of none of them. By the letters, a few of them read
//  wrong as well: "Va a un lugar conocido." is read as "%a a un lugar
//  sonocido." every time, and a tester's ZAPDOS that knew FLY never flew
//  (30 December 2026).
std::string story_field_move_described(const std::string& text);

//  Where those words are in the text (std::string::npos: not there), and
//  how long the alternative found is.
size_t story_find(const std::string& text, const char* english, size_t* length = nullptr);

//  The words of the English game that were looked for in another language
//  and are not in its table (each once). For the log.
std::vector<std::string> story_words_missing();

//  The game's language by the words of its menus on the screen (the load
//  menu, the start menu), the text as the reading gives it: the language
//  with "needed" of its words or more and more than any other. None: not
//  found.
Language story_language_from_menu(const std::string& text, int needed);

//  The words of a language's table, "english" -> "a|b|c". Empty for English
//  and a language without a table. (For the unit test.)
struct StoryWord{
    const char* english;
    const char* words;
};
const std::vector<StoryWord>& story_word_table(Language language);

//  The checks of this file (the self-test): empty, or what failed, a line
//  each.
std::string story_words_test_failures();



}
}
}
#endif
