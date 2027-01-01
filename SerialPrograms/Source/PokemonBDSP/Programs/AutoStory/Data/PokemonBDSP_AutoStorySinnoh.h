/*  BDSP AutoStory - Sinnoh
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Where the checkpoints after Floaroma Town (02.01 on) walk: the ground of
 *  each of their steps, out of SinnohIndex/sinnoh.json. The generator
 *  (Tools/SinnohStoryGen, "gen-plans") plays the story in Diamond's maps and
 *  writes down for each walk what the maps alone do not say: who stands
 *  there at that moment, which trees, rocks and boulders are gone, how a
 *  Gym's floor lies, and which edges hold the player.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStorySinnoh_H
#define PokemonAutomation_PokemonBDSP_AutoStorySinnoh_H

#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "Pokemon/Navigation/Grid/Maps/Pokemon_Grid.h"
#include "Pokemon/Navigation/Grid/Maps/Pokemon_MapFeatures.h"
#include "PokemonBDSP_AutoStoryTrainerSight.h"
#include "PokemonBDSP_AutoStoryWorld.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  (name, JSON text) of the files in PokemonBDSP/Programs/AutoStory/SinnohIndex/,
//  built into the program by pa_embed_text_files() (cmake/EmbedTextFiles.cmake).
const std::vector<std::pair<std::string, std::string>>& bdsp_sinnoh_index_json();


enum class SinnohMapKind{
    CITY,
    ROUTE,
    CAVE,
    BUILDING,
};

//  A map of the journey.
struct SinnohMap{
    //  What the save screen, and the banner where there is one, call it.
    std::string place;
    SinnohMapKind kind = SinnohMapKind::BUILDING;
    //  Its tile (0,0) in Diamond's world, where maps that meet in the game meet.
    //  A building's is in a world of its own.
    Pokemon::TilePos origin;

    //  Whether arriving there shows its name.
    bool has_banner() const{
        return kind != SinnohMapKind::BUILDING;
    }
};
//  By the name of its JSON map; nullptr for one the journey does not go to.
const SinnohMap* sinnoh_map(std::string_view map);


//  The things on the ground that a hidden move is for.
enum class SinnohThing{
    TREE,
    ROCK,
    BOULDER,
};

//  The ground of a walk, and of the step after it.
class SinnohGround{
public:
    struct Trainer{
        int id = 0;
        Pokemon::TilePos pos;
        std::vector<Pokemon::Direction> looks;
        int range = 0;
        //  The generator's way goes past him: he is fought there.
        bool expected = false;
        bool doubles = false;
    };

    //  The maps joined, in world tiles.
    const StoryWorld& world() const{
        return m_world;
    }
    //  Whether it has some of this JSON map.
    bool holds(std::string_view map) const;
    //  The names of its JSON maps.
    const std::vector<std::string>& maps() const{
        return m_maps;
    }
    //  Throws InternalProgramError for a map that it does not have.
    Pokemon::TilePos to_world(std::string_view map, const Pokemon::TilePos& local) const;
    //  The JSON map that holds a world tile, and the tile on it.
    std::optional<MapTile> to_local(const Pokemon::TilePos& pos) const;

    //  In world tiles, all of them.
    const std::vector<Trainer>& trainers() const{
        return m_trainers;
    }
    //  Those who walk about, within their box.
    struct Stroller{
        std::string name;
        Pokemon::TilePos pos;
        Pokemon::TileBox box;
    };
    const std::vector<Stroller>& strollers() const{
        return m_strollers;
    }
    //  Every way that a trainer looks, by the name of sinnoh_trainer_name().
    std::vector<TrainerSight> sights() const;
    //  What the trainers see whom the way does not go past.
    std::vector<Pokemon::TilePos> avoid() const;
    //  The tile where a scene starts, when the walk ends in one.
    const std::optional<Pokemon::TilePos>& scene() const{
        return m_scene;
    }
    bool thing_at(SinnohThing thing, const Pokemon::TilePos& pos) const;
    const std::map<SinnohThing, std::vector<Pokemon::TilePos>>& things() const{
        return m_things;
    }
    //  The player is on the water at the end of the walk.
    bool surfing() const{
        return m_surfing;
    }

private:
    friend class SinnohIndex;

    StoryWorld m_world;
    //  World tile (0,0) in Diamond's world.
    Pokemon::TilePos m_corner;
    std::vector<std::string> m_maps;
    std::vector<Trainer> m_trainers;
    std::vector<Stroller> m_strollers;
    std::optional<Pokemon::TilePos> m_scene;
    std::map<SinnohThing, std::vector<Pokemon::TilePos>> m_things;
    bool m_surfing = false;
};

//  The ground of step `step` (from 0) of the row; nullptr for a step without
//  one (a scene, Fly) and for the rows up to 01.11.
const SinnohGround* sinnoh_ground(const std::string& row, size_t step);
//  Whose world() this is, or nullptr.
const SinnohGround* sinnoh_ground_of(const StoryWorld& world);
//  Whether the row's grounds are in the index.
bool sinnoh_row(const std::string& row);


//  What the walks and the plans call a trainer: "trainer:317", and a pair
//  that fights together (a double battle) the same.
std::string sinnoh_trainer_name(int id);
//  Whether this trainer (sinnoh_trainer_name()) fights a double battle.
bool sinnoh_trainer_doubles(const std::string& name);

//  The trainers who can still see the player. The index has them as the
//  generator's way left them; one that our own walk went around is still there
//  on the grounds after it, as long as somebody stands on his tile.
class SinnohTrainers{
public:
    //  Those who look at `ground`, in its world tiles.
    std::vector<TrainerSight> on(const SinnohGround& ground);
    //  The foe of a battle: "trainer:317", or a pair, "trainer:521+527".
    void beaten(const std::string& foe);

private:
    struct Left{
        MapTile at;
        std::vector<Pokemon::Direction> looks;
        int range = 0;
    };
    std::map<int, Left> m_left;
    std::set<int> m_beaten;
};



}
}
}
#endif
