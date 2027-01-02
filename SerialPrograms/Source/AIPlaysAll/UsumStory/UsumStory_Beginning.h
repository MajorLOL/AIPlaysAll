/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: plays the beginning of a new game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  From wherever the game is now (the language, the photo, the name, the film, the
 *  bedroom, the house, Route 1, the choice) to the first Pokemon, and then it saves.
 *
 *  It looks at the game and does what fits what it sees: no step counts time, so it can
 *  begin in the middle and gets over a surprise. Which zone is which room, and where the
 *  doors are, nobody has published: the walker looks for them, and what changes in the
 *  memory (the zone, the counters and the flags of the story, the party) says whether it
 *  got on. All of that goes in the file of the run, which makes the next version exact.
 *
 *  Experimental: not tried on a 3DS yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UsumStory_Beginning_H
#define PokemonAutomation_AIPlaysAll_UsumStory_Beginning_H

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "UsumStory_FieldMenus.h"
#include "UsumStory_FirstScreens.h"
#include "UsumStory_Walker.h"
#include "UsumStory_World.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


struct BeginningSettings{
    Language language = Language::ENGLISH;
    //  0 to 7, in the order of the screen.
    int photo = 0;
    std::string name;
    GameOptions options;
    //  0 Rowlet, 1 Litten, 2 Popplio.
    int starter = 0;
    bool save = true;
    //  Where the program finds no way, the player walks a piece. False: then it stops.
    bool may_ask = true;
    //  What an earlier run learned about the way (Beginning::learned()).
    std::string map;
};

//  Where the program tells how it goes.
struct BeginningTold{
    //  A line of JSON for the file of the run, without the end of the line. There is no
    //  name, no trainer ID and no address of the 3DS in it.
    std::function<void(const std::string& line)> line;
    //  What is known of the way now, to keep.
    std::function<void(const std::string& json)> map;
    //  The player has to do something at the 3DS.
    std::function<void(const std::string& what)> ask;
};


//  What the beginning needs of the other parts. (The tests have their own.)
class BeginningParts{
public:
    virtual ~BeginningParts() = default;

    virtual FirstScreens::Screen screen() = 0;
    virtual bool choose_language(Language language) = 0;
    virtual bool choose_photo(int photo) = 0;
    virtual bool type_name(const std::string& name) = 0;

    virtual std::optional<FieldMenus::Question> question() = 0;
    virtual bool answer(int which) = 0;
    virtual bool starter_choice_is_up() = 0;
    virtual bool choose_starter(int which) = 0;
    virtual std::optional<GameOptions> options() = 0;
    virtual bool set_options(const GameOptions& options) = 0;
    virtual bool save() = 0;

    virtual Walker::End go_to(const Place& target, double within, double most_ms) = 0;
    virtual Walker::End explore(double direction, double most_ms) = 0;
    virtual void avoid(const Place& place, double radius) = 0;
    virtual void forget_avoided() = 0;
    //  The door from one zone into another, when one was found; and through it.
    virtual std::optional<Place> door(int from, int to) const = 0;
    virtual Walker::End through(const Place& door, double most_ms) = 0;
    virtual std::string learned() const = 0;
    virtual bool learn(const std::string& json) = 0;
};
using MakeParts = std::function<std::unique_ptr<BeginningParts>(UsumRng::Console& console, World& world)>;
//  The real ones.
std::unique_ptr<BeginningParts> make_beginning_parts(UsumRng::Console& console, World& world);


class Beginning{
public:
    Beginning(
        UsumRng::Console& console, const BeginningSettings& settings, BeginningTold told,
        MakeParts parts = make_beginning_parts
    );
    ~Beginning();

    struct End{
        //  The first Pokemon: 0 Rowlet, 1 Litten, 2 Popplio.
        int starter = 0;
        bool saved = false;
        double took_ms = 0;
    };
    //  Until the player has the first Pokemon. Throws UsumRng::Trouble, for the user, when
    //  it cannot go on. The game is then where it was: the next run goes on from there.
    End run();

    //  What is known of the way now: the ground and the doors, and where the bag and the first
    //  Pokemon were. JSON, in one line.
    std::string learned() const;

private:
    struct Play;
    std::unique_ptr<Play> m_play;
};

const char* starter_name(int starter);
//  The keyboards of these languages have keys that the program does not know. Then the name
//  in the settings is not used.
bool name_is_typed_by_hand(Language language);


void add_tests_Beginning(UnitTestDatabase& database);


}
}
}
#endif
