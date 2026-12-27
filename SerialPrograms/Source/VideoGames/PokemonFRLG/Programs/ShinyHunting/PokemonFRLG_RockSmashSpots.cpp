/*  Rock Smash Spots
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <random>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.h"
#include "PokemonFRLG_RockSmashSpots.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

namespace{

//  Nothing gets better for this many looks in a row: the player is stuck.
constexpr int MAX_STUCK = 8;
//  Tries of a rock that gives no question.
constexpr int ROCK_TRIES = 2;
//  Far more than any round needs, battles included.
constexpr int MAX_LOOKS = 300;


}


const std::vector<RockPlace>& rock_places(){
    //  Tiles, rocks and warps: pret's pokefirered, data/maps and data/layouts.
    //  "rate" is the encounter_rate of rock_smash_mons (src/data/
    //  wild_encounters.json): the chance is that times 16 of 1600, and no
    //  ability of the lead changes it (src/wild_encounter.c).
    static const std::vector<RockPlace> PLACES{
        {
            "ruby-path-b3f", "Mt. Ember, Ruby Path B3F", "mt_ember_ruby_path_b3f", 50,
            //  The room at the top left: the ladder up is at its left.
            {
                "Mt Ember Ruby Path B3F", 1, 2,
                {
                    "####o.o##",
                    "###o...##",
                    "E.....###",
                    "...o.....",
                    "#####oo.#",
                },
                DPAD_NONE,
            },
            {
                "Mt Ember Ruby Path B2F", 13, 7,
                {
                    "..",
                    "..",
                    "E.",
                },
                DPAD_NONE,
            },
        },
        {
            "summit-path-2f", "Mt. Ember, Summit Path 2F", "mt_ember_summit_path_2f", 50,
            //  The three rocks at the way in from 1F.
            {
                "Mt Ember Summit Path 2F", 7, 34,
                {
                    "o..",
                    "..o",
                    "...",
                    "...",
                    "o..",
                    ".E.",
                },
                DPAD_DOWN,
            },
            {
                "Mt Ember Summit Path 1F", 10, 1,
                {
                    "#E#",
                    "...",
                    "...",
                },
                DPAD_NONE,
            },
        },
    };
    return PLACES;
}
const RockPlace& rock_place(const std::string& slug){
    for (const RockPlace& place : rock_places()){
        if (place.slug == slug){
            return place;
        }
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Unknown place: " + slug);
}

std::vector<HuntSpecies> rock_species(const RockPlace& place){
    return hunt_species(false, "rocksmash", place.encounters);
}
std::vector<HuntSpecies> cave_species(const RockPlace& place){
    return hunt_species(false, "grass", place.encounters);
}


RockMove next_rock_move(
    const HuntMap& map, HuntTile at,
    const std::set<HuntTile>& rocks, const std::set<HuntTile>& skipped
){
    static const DpadPosition SIDES[] = {DPAD_UP, DPAD_DOWN, DPAD_LEFT, DPAD_RIGHT};
    const HuntTile way_out = map.exit();

    auto rock_side = [&](HuntTile tile){
        for (DpadPosition side : SIDES){
            if (rocks.contains(tile.next(side))){
                return side;
            }
        }
        return DPAD_NONE;
    };

    //  The rock with the shortest way, not over a ladder.
    std::set<HuntTile> all_rocks = rocks;
    all_rocks.insert(skipped.begin(), skipped.end());
    std::set<HuntTile> blocked = all_rocks;
    if (map.push == DPAD_NONE && !(at == way_out)){
        blocked.insert(way_out);
    }
    std::optional<std::vector<DpadPosition>> path = hunt_path(map, at, blocked, [&](HuntTile tile){
        return rock_side(tile) != DPAD_NONE;
    });
    if (path){
        return path->empty()
            ? RockMove{RockMove::Kind::SMASH, rock_side(at)}
            : RockMove{RockMove::Kind::WALK, path->front()};
    }

    //  None left (or none in reach): out.
    if (at == way_out){
        if (map.push != DPAD_NONE){
            return {RockMove::Kind::LEAVE, map.push};
        }
        //  A step off the ladder, and back onto it.
        for (DpadPosition side : SIDES){
            const HuntTile tile = at.next(side);
            if (map.at(tile) != '#' && !all_rocks.contains(tile)){
                return {RockMove::Kind::WALK, side};
            }
        }
        return {};
    }
    path = hunt_path(map, at, all_rocks, [&](HuntTile tile){ return tile == way_out; });
    if (!path){
        return {};
    }
    if (path->size() == 1 && map.push == DPAD_NONE){
        return {RockMove::Kind::LEAVE, path->front()};
    }
    return {RockMove::Kind::WALK, path->front()};
}


RockRounds::RockRounds(RockGame& game, const RockPlace& place)
    : m_game(game)
    , m_place(place)
{}

void RockRounds::find_start(){
    for (int c = 0; c < 2; c++){
        const HuntMap& map = c == 0 ? m_place.here : m_place.there;
        const std::optional<HuntTile> at = m_game.look(map, map.middle(), 8);
        if (at && map.at(*at) != '#'){
            m_here = c == 0;
            m_at = *at;
            m_game.log("The player stands on " + at->words() + " of " + map.map + ".");
            return;
        }
    }
    m_game.fail_setup(
        "The player does not stand at " + m_place.name +
        ". Go in there, stand still right after the way in, and start again. "
        "(If you are there: is the game box in the settings of FireRed and LeafGreen right?)"
    );
}

bool RockRounds::play_side(const HuntMap& map, const HuntMap& other){
    std::set<HuntTile> rocks = map.rocks();
    std::set<HuntTile> skipped;
    std::map<HuntTile, int> no_question;
    int stuck = 0;
    int unclear = 0;
    for (int looks = 0;; looks++){
        if (looks >= MAX_LOOKS){
            m_game.fail("A round at " + m_place.name + " does not come to its end.");
        }
        std::optional<HuntTile> at = m_game.look(map, m_at, 4);
        if (!at){
            //  Out already?
            at = m_game.look(other, other.exit(), 4);
            if (at){
                m_at = *at;
                return false;
            }
        }
        if (!at){
            const RockEvent event = m_game.unclear();
            if (event == RockEvent::SHINY){
                return true;
            }
            unclear = event == RockEvent::BATTLE ? 0 : unclear + 1;
            if (unclear >= 4){
                m_game.fail("The picture does not tell where the player is on " + map.map + ".");
            }
            continue;
        }
        unclear = 0;
        stuck = *at == m_at ? stuck + 1 : 0;
        if (stuck >= MAX_STUCK){
            m_game.fail("The player does not get away from " + at->words() + " of " + map.map + ".");
        }
        m_at = *at;
        if (map.at(m_at) == '#'){
            m_game.fail("The player stands on " + m_at.words() + " of " + map.map + ", which is not on the way of the round.");
        }
        //  Standing on it: that rock is gone.
        rocks.erase(m_at);
        skipped.erase(m_at);

        const RockMove move = next_rock_move(map, m_at, rocks, skipped);
        switch (move.kind){
        case RockMove::Kind::WALK:
            if (m_game.step(move.direction) == RockEvent::SHINY){
                return true;
            }
            break;
        case RockMove::Kind::SMASH:{
            switch (m_game.turn(move.direction)){
            case RockEvent::SHINY:
                return true;
            case RockEvent::BATTLE:
                //  Turning is enough for a battle. The rock is still there.
                stuck = 0;
                continue;
            default:
                break;
            }
            const HuntTile rock = m_at.next(move.direction);
            const RockEvent event = m_game.smash();
            if (event == RockEvent::NOTHING){
                if (++no_question[rock] >= ROCK_TRIES){
                    m_game.log("No question at the rock at " + rock.words() + ". Left out in this round.");
                    rocks.erase(rock);
                    skipped.insert(rock);
                    m_missing++;
                    stuck = 0;
                }
                break;
            }
            rocks.erase(rock);
            m_smashed++;
            stuck = 0;
            if (event == RockEvent::SHINY){
                return true;
            }
            break;
        }
        case RockMove::Kind::LEAVE:
            switch (m_game.leave(move.direction, map.push != DPAD_NONE)){
            case RockEvent::SHINY:
                return true;
            case RockEvent::DONE:{
                const std::optional<HuntTile> there = m_game.look(other, other.exit(), 4);
                if (there){
                    m_at = *there;
                    return false;
                }
                break;
            }
            default:
                break;
            }
            break;
        case RockMove::Kind::NONE:
            m_game.fail("No way on from " + m_at.words() + " of " + map.map + ".");
        }
    }
}

void RockRounds::run(){
    find_start();
    int empty_rounds = 0;
    uint64_t before = 0;
    while (true){
        if (play_side(m_here ? m_place.here : m_place.there, m_here ? m_place.there : m_place.here)){
            return;
        }
        m_here = !m_here;
        if (!m_here){
            continue;
        }
        //  Back at the rocks.
        empty_rounds = m_smashed == before ? empty_rounds + 1 : 0;
        before = m_smashed;
        if (empty_rounds >= 3){
            m_game.fail(
                "No rock could be smashed for " + std::to_string(empty_rounds) + " rounds at " + m_place.name + "."
            );
        }
        m_game.round_over();
    }
}



namespace{

//  A pretend game: the two maps of a place, with presses that get lost, steps
//  too many, battles, and pictures that do not tell.
class PretendRocks : public RockGame{
public:
    struct Failed{ std::string text; };
    struct Enough{};

    PretendRocks(const RockPlace& place, unsigned seed, int trouble, int shiny_after)
        : m_place(place)
        , m_random(seed)
        , m_trouble(trouble)
        , m_shiny_after(shiny_after)
        , m_rocks(place.here.rocks())
        , m_at(place.here.exit())
    {}

    void start_at(bool here, HuntTile at){
        m_here = here;
        m_at = at;
    }

    virtual std::optional<HuntTile> look(const HuntMap& map, HuntTile expected, int reach) override{
        const bool this_map = map.map == (m_here ? m_place.here : m_place.there).map;
        if (!this_map || chance(m_trouble) ||
            std::abs(expected.x - m_at.x) > reach || std::abs(expected.y - m_at.y) > reach
        ){
            return std::nullopt;
        }
        return m_at;
    }
    virtual RockEvent unclear() override{
        return RockEvent::DONE;
    }
    virtual RockEvent step(DpadPosition direction) override{
        if (chance(m_trouble)){
            return RockEvent::NOTHING;
        }
        move(direction);
        return wild(10);
    }
    virtual RockEvent turn(DpadPosition direction) override{
        m_facing = direction;
        //  (Turning to a rock that is there is never a step.)
        if (!m_rocks.contains(m_at.next(direction)) && m_here){
            throw Failed{"A turn without a rock at " + m_at.next(direction).words()};
        }
        return wild(3);
    }
    virtual RockEvent smash() override{
        if (!m_here || !m_rocks.contains(m_at.next(m_facing))){
            throw Failed{"A pressed without a rock in front"};
        }
        if (chance(m_trouble)){
            return RockEvent::NOTHING;
        }
        m_rocks.erase(m_at.next(m_facing));
        rocks_smashed++;
        return wild(50);
    }
    virtual RockEvent leave(DpadPosition direction, bool held) override{
        const HuntMap& map = m_here ? m_place.here : m_place.there;
        if (held != (map.push != DPAD_NONE)){
            throw Failed{"The wrong way to take the exit"};
        }
        if (chance(m_trouble)){
            return RockEvent::NOTHING;
        }
        if (held){
            if (!(m_at == map.exit()) || direction != map.push){
                throw Failed{"Not on the exit"};
            }
            warp();
            return RockEvent::DONE;
        }
        const bool before = m_here;
        move(direction);
        if (m_here == before){
            throw Failed{"The step did not lead onto the exit"};
        }
        return RockEvent::DONE;
    }
    virtual void log(const std::string&) override{}
    virtual void round_over() override{
        rocks_in_round.push_back(rocks_smashed);
        rocks_smashed = 0;
        if (rocks_in_round.size() >= 40){
            throw Enough();
        }
    }
    [[noreturn]] virtual void fail(const std::string& text) override{
        throw Failed{text};
    }
    [[noreturn]] virtual void fail_setup(const std::string& text) override{
        throw Failed{"Setup: " + text};
    }

    std::vector<int> rocks_in_round;
    int rocks_smashed = 0;
    int battles = 0;
    int moves = 0;

private:
    bool chance(int percent){
        return (int)(m_random() % 100) < percent;
    }
    RockEvent wild(int percent){
        if (!chance(percent)){
            return RockEvent::DONE;
        }
        battles++;
        return battles == m_shiny_after ? RockEvent::SHINY : RockEvent::BATTLE;
    }
    void move(DpadPosition direction){
        const HuntMap& map = m_here ? m_place.here : m_place.there;
        const HuntTile next = m_at.next(direction);
        moves++;
        if (!map.free(next) && !(map.at(next) == 'o' && !m_rocks.contains(next))){
            throw Failed{"A step into " + next.words() + " of " + map.map};
        }
        m_at = next;
        if (map.push == DPAD_NONE && m_at == map.exit()){
            warp();
        }
    }
    void warp(){
        m_here = !m_here;
        m_rocks = m_place.here.rocks();
        //  Out of a cave's door the player is walked a tile on.
        const HuntMap& map = m_here ? m_place.here : m_place.there;
        m_at = map.exit();
        if (map.map == "Mt Ember Summit Path 1F"){
            m_at = m_at.next(DPAD_DOWN);
        }
    }

private:
    const RockPlace& m_place;
    std::minstd_rand m_random;
    const int m_trouble;        //  Percent.
    const int m_shiny_after;    //  Battles. 0: never.
    bool m_here = true;
    std::set<HuntTile> m_rocks;
    HuntTile m_at;
    DpadPosition m_facing = DPAD_NONE;
};


class Test_RockSmashSpots : public UnitTest{
public:
    Test_RockSmashSpots()
        : UnitTest("PokemonFRLG::RockSmashSpots")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        for (const RockPlace& place : rock_places()){
            scope.throw_if_cancelled();
            const std::string error = test_place(logger, place);
            if (!error.empty()){
                return place.name + ": " + error;
            }
        }
        return true;
    }

private:
    static std::string test_place(Logger& logger, const RockPlace& place){
        //  The pieces of the maps have one exit, and rows of one length.
        for (const HuntMap* map : {&place.here, &place.there}){
            int exits = 0;
            for (const std::string& row : map->rows){
                if (row.size() != map->rows[0].size()){
                    return "the rows of " + map->map + " differ in length";
                }
                exits += (int)std::count(row.begin(), row.end(), 'E');
            }
            if (exits != 1 || !map->free(map->exit())){
                return map->map + " has " + std::to_string(exits) + " exits";
            }
        }
        if (!place.there.rocks().empty()){
            return "rocks on the other side";
        }

        //  The odds: all of it, and the same in both games.
        for (const char* type : {"rocksmash", "grass"}){
            const std::vector<HuntSpecies> firered = hunt_species(false, type, place.encounters);
            const std::vector<HuntSpecies> leafgreen = hunt_species(true, type, place.encounters);
            double sum = 0;
            for (size_t c = 0; c < firered.size(); c++){
                sum += firered[c].chance;
                if (c >= leafgreen.size() || firered[c].species != leafgreen[c].species ||
                    std::abs(firered[c].chance - leafgreen[c].chance) > 1e-9
                ){
                    return std::string("FireRed and LeafGreen differ: ") + type;
                }
            }
            if (std::abs(sum - 1) > 1e-9){
                return "the odds add up to " + std::to_string(sum);
            }
        }
        const std::vector<HuntSpecies> rocks = rock_species(place);
        const std::string first = place.slug == "ruby-path-b3f" ? "slugma" : "geodude";
        const double chance = place.slug == "ruby-path-b3f" ? 0.90 : 0.95;
        if (rocks.size() != 2 || rocks[0].species != first || std::abs(rocks[0].chance - chance) > 1e-9){
            return "the rocks have " + rocks[0].species + " with " + std::to_string(rocks[0].chance);
        }

        //  The picture tells each tile of the way apart, and one map from the
        //  other.
        for (const HuntMap* map : {&place.here, &place.there}){
            const HuntMap& other = map == &place.here ? place.there : place.here;
            for (int y = map->top; y < map->top + (int)map->rows.size(); y++){
                for (int x = map->left; x < map->left + (int)map->rows[0].size(); x++){
                    const HuntTile tile{x, y};
                    if (map->at(tile) == '#'){
                        continue;
                    }
                    AutoStoryScroll::Screen screen;
                    if (!draw(screen, *map, tile)){
                        return "no map data of " + map->map;
                    }
                    const HuntTile middle = map->middle();
                    AutoStoryPlace::Place found = AutoStoryPlace::find_place(screen, map->map, middle.x, middle.y, 8);
                    if (!found.clear || middle.x + found.x != x || middle.y + found.y != y){
                        return tile.words() + " of " + map->map + " is not found: " + found.summary();
                    }
                    found = AutoStoryPlace::find_place(screen, other.map, other.exit().x, other.exit().y, 4);
                    if (found.clear){
                        return tile.words() + " of " + map->map + " is also found on " + other.map;
                    }
                }
            }
        }

        //  The rounds: every rock, whatever goes wrong.
        const int rocks_a_round = (int)place.here.rocks().size();
        for (const int trouble : {0, 5, 15}){
            for (unsigned seed = 1; seed <= 60; seed++){
                PretendRocks game(place, seed, trouble, 0);
                if (seed % 3 == 1){
                    game.start_at(false, place.there.exit().next(DPAD_DOWN).y < place.there.top + (int)place.there.rows.size()
                        ? place.there.exit().next(DPAD_DOWN) : place.there.exit().next(DPAD_UP));
                }
                RockRounds rounds(game, place);
                try{
                    rounds.run();
                    return "the rounds ended without a shiny";
                }catch (const PretendRocks::Enough&){
                }catch (const PretendRocks::Failed& failed){
                    //  (The first picture may not tell. And so many in a row that
                    //  it stops takes a lot of trouble.)
                    if (trouble == 0 || (trouble < 15 && failed.text.rfind("Setup: ", 0) != 0)){
                        return "trouble " + std::to_string(trouble) + ", seed " + std::to_string(seed) + ": " + failed.text;
                    }
                    continue;
                }
                for (size_t c = seed % 3 == 1 ? 1 : 0; c < game.rocks_in_round.size(); c++){
                    //  (A rock that twice gave no question is left out.)
                    const int smashed = game.rocks_in_round[c];
                    if (smashed > rocks_a_round || (trouble == 0 && smashed != rocks_a_round)){
                        return std::to_string(smashed) + " rocks in a round";
                    }
                }
                if (seed == 2 && trouble == 0){
                    logger.log(
                        place.name + ": " + std::to_string(rocks_a_round) + " rocks, " +
                        std::to_string(game.moves / 40) + " steps and " +
                        std::to_string(game.battles / 40.) + " battles a round."
                    );
                }
            }
        }

        //  A shiny ends it at once, whatever it came from.
        for (int battle = 1; battle <= 30; battle++){
            PretendRocks game(place, 7, 0, battle);
            RockRounds rounds(game, place);
            try{
                rounds.run();
            }catch (const PretendRocks::Failed& failed){
                return "with a shiny: " + failed.text;
            }catch (const PretendRocks::Enough&){
                return "the shiny did not end the hunt";
            }
            if (game.battles != battle){
                return "the hunt went on after the shiny";
            }
        }

        //  A picture that never tells, and a start somewhere else.
        {
            PretendRocks game(place, 1, 100, 0);
            RockRounds rounds(game, place);
            try{
                rounds.run();
                return "it plays without a picture";
            }catch (const PretendRocks::Failed& failed){
                if (failed.text.rfind("Setup: ", 0) != 0){
                    return "without a picture: " + failed.text;
                }
            }catch (const PretendRocks::Enough&){
                return "it plays without a picture";
            }
        }
        return "";
    }

    //  The screen as the map data has it, with something else where the rocks are.
    static bool draw(AutoStoryScroll::Screen& screen, const HuntMap& map, HuntTile player){
        int16_t cells[AutoStoryPlace::CELLS_X * AutoStoryPlace::CELLS_Y];
        if (!AutoStoryPlace::view_from(cells, map.map, player.x, player.y)){
            return false;
        }
        for (int y = 0; y < AutoStoryScroll::SCREEN_HEIGHT; y++){
            for (int x = 0; x < AutoStoryScroll::SCREEN_WIDTH; x++){
                const int16_t cell = cells[
                    y / AutoStoryPlace::CELL_PIXELS * AutoStoryPlace::CELLS_X + x / AutoStoryPlace::CELL_PIXELS
                ];
                int shade = std::max<int>(0, cell);
                //  The player's tile starts at (112, 72).
                const HuntTile tile{player.x + (x + 160 - 112) / 16 - 10, player.y + (y + 160 - 72) / 16 - 10};
                if (map.at(tile) == 'o'){
                    shade = (x / 3 + y / 3) % 2 == 0 ? 90 : 170;
                }
                screen.pixels[y * AutoStoryScroll::SCREEN_WIDTH + x] = (uint8_t)shade;
            }
        }
        return true;
    }
};

}

void add_tests_RockSmashSpots(UnitTestDatabase& database){
    database.add<Test_RockSmashSpots>();
}



}
}
}
