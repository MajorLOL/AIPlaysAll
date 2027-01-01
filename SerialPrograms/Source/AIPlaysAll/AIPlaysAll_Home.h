/*  AIPlaysAll Home
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the screens of the window show of the games: the games as the list
 *  of programs has them (the cartridges) and the programs of each, the name
 *  of a game as it is shown, and the colors of its cartridge label. (The
 *  screens themselves are in AIPlaysAll_Setup.h.)
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Home_H
#define PokemonAutomation_AIPlaysAll_Home_H

#include <vector>
#include <QColor>
#include <QPixmap>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{


struct HomeGame{
    QString name;           //  As in the list of games.
    QPixmap icon;           //  May be empty.
    int programs = 0;
    bool enabled = true;
    //  The consoles it is for, by the codes of the setup ("switch", "switch2", "gamecube", "ps3", ...:
    //  CONSOLES in AIPlaysAll_Setup.cpp). Empty: every console. The page with the games shows only the
    //  games of the console that is in use.
    QStringList consoles;
};

struct HomeProgram{
    int game = 0;           //  Index into the games.
    QString section;        //  The title of its section in the game's list. May be empty.
    QString name;
    QString description;
    QString tag;            //  "beta", "rough", ...; empty for a regular program.
    QString tag_meaning;
    bool runs = true;       //  false: settings ("Game Settings"), nothing to start.
    QString id;             //  What its star is kept by (AIPlaysAll_Favorites.h): it stays when the name changes.
    //  The consoles it is for, when those are not all consoles of its game. Empty: the same as its game.
    QStringList consoles;
};


//  The name of a game without the series in front of it:
//  "Pokemon FireRed and LeafGreen" becomes "FireRed and LeafGreen".
QString short_game_name(const QString& name);

//  The consoles that a game (by the name of its list) is for: "Pokémon GO" is a
//  game of the phone, "PlayStation 3 games" and "Original Xbox games" (Claude
//  Plays) of those consoles, the others are games of the Nintendo Switch and
//  the Switch 2.
QStringList consoles_of_game(const QString& name);

//  The consoles that a program (HomeProgram::id) is for, when its game is on more consoles than the
//  program: Shiny Jirachi plays Ruby and Sapphire on a GameCube, the rest of that list on a Switch.
//  Empty: the same as its game.
QStringList consoles_of_program(const QString& id);

//  The game is for this console. An empty console (not known yet) shows
//  every game.
bool game_is_for_console(const HomeGame& game, const QString& console_code);
//  The same for a program of that game.
bool program_is_for_console(const HomeProgram& program, const HomeGame& game, const QString& console_code);
//  How many programs the game (the index "game") has on this console.
int programs_on_console(
    const std::vector<HomeGame>& games, const std::vector<HomeProgram>& programs, int game, const QString& console_code
);

//  The five consoles of a BlueRetro adapter ("ps1", "ps2", "gamecube", "n64", "dreamcast"): a wireless
//  board, and the same steps for each.
bool is_retro_console(const QString& console_code);
//  They were one console, "retro", until 1 January 2027: which of them it is now, by the name of the
//  game that was open last. Not a game of one of them: the GameCube, which has most programs.
QString console_of_old_retro(const QString& game);

//  The two colors of a game's cartridge label. Games that come as a pair of
//  versions get the colors of both; the others the same color twice.
void game_label_colors(const QString& name, QColor& first, QColor& second);



}
}
#endif
