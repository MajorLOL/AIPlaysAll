/*  AIPlaysAll AI Plays: The Legend of Zelda: Link's Awakening in an emulator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <deque>
#include <map>
#include <utility>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "../ClaudePlays_AnyGame.h"
#include "../ClaudePlays_TilePath.h"
#include "ClaudePlays_ExactPad.h"
#include "ClaudePlays_LinksAwakening.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace LinksAwakening{

std::string room_name(int room){
    static const char* const DIGITS = "0123456789ABCDEF";
    return std::string(1, DIGITS[(room >> 4) & 15]) + DIGITS[room & 15];
}
int room_number(const std::string& text){
    std::string digits;
    for (const char ch : text){
        if (std::isxdigit((unsigned char)ch)){
            digits += ch;
        }else if (ch != ' ' && ch != '$' && ch != 'x'){
            return -1;
        }
    }
    if (digits.size() == 3 && digits[0] == '0'){
        digits = digits.substr(1);
    }
    return digits.size() == 2 ? (int)std::strtol(digits.c_str(), nullptr, 16) : -1;
}

namespace{

//  The 36 tiles of a border: top, right, bottom, left.
struct BorderTile{
    int x;
    int y;
    int next_room_dx;
    int next_room_dy;
};
BorderTile border_tile(int index){
    if (index < 10){
        return {index, 0, 0, -1};
    }
    if (index < 18){
        return {9, index - 10, 1, 0};
    }
    if (index < 28){
        return {index - 18, 7, 0, 1};
    }
    return {0, index - 28, -1, 0};
}
//  The tile on the other side of the border.
int opposite(int index){
    if (index < 10){
        return index + 18;
    }
    if (index < 18){
        return index + 18;
    }
    if (index < 28){
        return index - 18;
    }
    return index - 18;
}
const char* side_name(int index){
    return index < 10 ? "UP" : index < 18 ? "RIGHT" : index < 28 ? "DOWN" : "LEFT";
}

}

std::vector<RoomStep> room_way(int from, char ground, int to, char wanted, bool sword){
    const char* const* borders = BORDERS[sword ? 1 : 0];
    using Place = std::pair<int, char>;
    std::map<Place, std::pair<Place, std::string>> came;
    std::deque<Place> open;
    const Place start{from, ground};
    came[start] = {start, ""};
    open.push_back(start);
    while (!open.empty()){
        const Place at = open.front();
        open.pop_front();
        if (at.first == to && (wanted == 0 || at.second == wanted)){
            std::vector<RoomStep> ret;
            Place place = at;
            std::string way;
            while (true){
                RoomStep step;
                step.room = place.first;
                step.ground = place.second;
                step.way = way;
                ret.insert(ret.begin(), step);
                const auto& before = came[place];
                if (before.first == place){
                    break;
                }
                way = before.second;
                place = before.first;
            }
            return ret;
        }
        const auto go = [&](int room, char letter, const std::string& way){
            const Place next{room, letter};
            if (came.find(next) == came.end()){
                came[next] = {at, way};
                open.push_back(next);
            }
        };
        const char* const here = borders[at.first & 255];
        for (int index = 0; index < 36; index++){
            if (here[index] != at.second){
                continue;
            }
            const BorderTile tile = border_tile(index);
            const int column = (at.first & 15) + tile.next_room_dx;
            const int row = (at.first >> 4) + tile.next_room_dy;
            if (column < 0 || column > 15 || row < 0 || row > 15){
                continue;
            }
            const int next = row * 16 + column;
            const char letter = borders[next][opposite(index)];
            if (letter != '.'){
                go(next, letter, side_name(index));
            }
        }
        for (size_t number = 0; number < HOP_COUNT; number++){
            const Hop& hop = HOPS[number];
            if (hop.sword == sword && hop.room == at.first && hop.ground == at.second){
                go(hop.to, hop.lands, "HOP");
            }
        }
    }
    return {};
}

}


using namespace LinksAwakening;

namespace{

const int COLUMNS = 10;
const int ROWS = 8;

const uint8_t OBJECT_BUSH = 0x5c;
const uint8_t OBJECT_BUSH_WITH_STAIRS = 0xd3;

const char* const ITEMS[] = {
    "nothing", "sword", "bombs", "Power Bracelet", "shield", "bow", "Hookshot", "Magic Rod", "Pegasus Boots", "Ocarina",
    "Roc's Feather", "shovel", "magic powder", "boomerang"
};
const int ITEM_COUNT = 14;
enum Item{
    ITEM_SWORD = 1, ITEM_BRACELET = 3, ITEM_SHIELD = 4, ITEM_BOW = 5, ITEM_HOOKSHOT = 6, ITEM_BOOTS = 8, ITEM_OCARINA = 9,
    ITEM_FEATHER = 10, ITEM_SHOVEL = 11, ITEM_POWDER = 12
};

const char* map_name(int map){
    static const char* const NAMES[] = {
        "Tail Cave (level 1)", "Bottle Grotto (level 2)", "Key Cavern (level 3)", "Angler's Tunnel (level 4)",
        "Catfish's Maw (level 5)", "Face Shrine (level 6)", "Eagle's Tower (level 7)", "Turtle Rock (level 8)",
        "the Wind Fish's Egg", "a cave", "a cave", "a cave", "Eagle's Tower (level 7)", "a cave", "a shop or hut",
        "a game's house", "a house", "a cave", "the dog house", "the Dream Shrine", "Kanalet Castle", "the Moblins' cave",
        "the Southern Face Shrine", "a cave", "a cave", "a cave", "a cave", "a cave", "a cave", "the library",
        "the House by the Bay", "a cave"
    };
    if (map == 0xff){
        return "the Color Dungeon";
    }
    return map >= 0 && map < 0x20 ? NAMES[map] : "a place inside";
}
bool is_dungeon(int map){
    return (map >= 0 && map <= 7) || map == 0xff;
}

//  What the parts of the overworld are called.
const char* area_name(int room){
    const int row = room >> 4;
    const int column = room & 15;
    switch (room){
    case 0x06: return "Mt. Tamaranch, before the Wind Fish's Egg";
    case 0x0e: return "before Eagle's Tower";
    case 0x10: return "before Turtle Rock";
    case 0x24: return "Goponga Swamp, before Bottle Grotto";
    case 0x2b: return "before Angler's Tunnel";
    case 0x35: return "before the Moblins' cave";
    case 0x64: return "the graveyard, the lonely grave";
    case 0x65: return "before the witch's hut";
    case 0x8a: return "before the Seashell Mansion";
    case 0x8c: return "before Face Shrine";
    case 0x93: return "Mabe Village, before the shop";
    case 0xa2: return "Mabe Village, before Marin's and Tarin's house";
    case 0xac: return "before the Southern Face Shrine";
    case 0xb5: return "before Key Cavern";
    case 0xd3: return "before Tail Cave";
    case 0xd6: return "before Richard's villa";
    case 0xd9: return "Martha's Bay, before Catfish's Maw";
    case 0xe3: return "Toronbo Shores, before the bananas man's house";
    case 0xf2: return "Toronbo Shores, where the sword lies";
    case 0xf6: return "before the House by the Bay";
    default: break;
    }
    if (row <= 1){
        return "Tal Tal Mountain Range";
    }
    if (row <= 3){
        return column <= 5 ? "Goponga Swamp" : column <= 7 ? "south of Mt. Tamaranch" : "Tal Tal Heights";
    }
    if (row <= 7){
        if (column <= 3){
            return "Mysterious Forest";
        }
        if (column <= 7){
            return row <= 5 ? "Koholint Prairie" : "the graveyard";
        }
        return column <= 11 ? "Kanalet Castle" : "the rapids";
    }
    if (row <= 11 && column <= 3){
        return "Mabe Village";
    }
    if (row <= 11){
        return column <= 11 ? "Ukuku Prairie" : "around Face Shrine";
    }
    if (column >= 14){
        return "Yarna Desert";
    }
    if (column >= 12){
        return row <= 13 ? "Animal Village" : "the coast by Animal Village";
    }
    if (row >= 14){
        return column <= 7 ? "Toronbo Shores" : "Martha's Bay";
    }
    return column <= 3 ? "south of Mabe Village" : column <= 5 ? "the maze of signposts" : column <= 7 ? "Pothole Field" : "Martha's Bay";
}


enum class Ground{
    FREE,
    DOOR,       //  A door, stairs or a hole that leads elsewhere.
    BUSH,       //  The sword cuts it.
    DROP,       //  A ledge: down, up, left or right only.
    WATER,
    PIT,
    HARM,       //  Spikes, lava.
    LOCK,       //  A door that is shut, a keyhole.
    LIFT,       //  A pot or a rock: the Power Bracelet lifts it.
    WALL
};
struct Kind{
    Ground ground = Ground::WALL;
    Step drop = Step::DOWN;
};
Kind ground_of(uint8_t object, bool inside, bool from_the_side){
    const uint8_t physics = GROUND[inside ? (from_the_side ? 2 : 1) : 0][object];
    Kind ret;
    switch (physics){
    case 0x00: case 0x05: case 0x06: case 0x09: case 0x0a:
    case 0xb0: case 0xb1:
        ret.ground = Ground::FREE;
        return ret;
    case 0x02: case 0x03: case 0x51:
        ret.ground = Ground::DOOR;
        return ret;
    case 0x07:
        ret.ground = Ground::WATER;
        return ret;
    case 0x0b: case 0xe0:
        ret.ground = Ground::HARM;
        return ret;
    case 0x10:
        ret.ground = Ground::DROP;
        return ret;
    case 0x30:
        ret.ground = !inside && (object == OBJECT_BUSH || object == OBJECT_BUSH_WITH_STAIRS) ? Ground::BUSH :
            object == 0x20 || object == 0x8e ? Ground::LIFT : Ground::WALL;
        return ret;
    case 0x50:
        ret.ground = Ground::PIT;
        return ret;
    case 0xc0:
        ret.ground = Ground::LOCK;
        return ret;
    default:
        break;
    }
    if (physics >= 0xd0 && physics <= 0xd3){
        static const Step WAYS[4] = {Step::RIGHT, Step::LEFT, Step::UP, Step::DOWN};
        ret.ground = Ground::DROP;
        ret.drop = WAYS[physics & 3];
    }else if (physics >= 0x70 && physics <= 0x7f){
        ret.ground = Ground::FREE;      //  An open door inside a dungeon.
    }else if (physics >= 0x90 && physics <= 0x9f){
        ret.ground = Ground::LOCK;
    }else if (physics >= 0xf0 && physics <= 0xf7){
        ret.ground = Ground::FREE;      //  A conveyor belt.
    }
    return ret;
}


struct Creature{
    int kind = 0;
    int x = 0;          //  In pixels, as Link's.
    int y = 0;
    int health = 0;
    bool harmful = false;
    int column() const{ return std::clamp(x / 16, -1, COLUMNS); }
    int row() const{ return std::clamp((y - 4) / 16, -1, ROWS); }
};
const char* thing_name(int kind){
    for (size_t at = 0; at < THING_COUNT; at++){
        if (THINGS[at].kind == kind){
            return THINGS[at].name;
        }
    }
    return nullptr;
}

struct Warp{
    int category = 0;
    int map = 0;
    int room = 0;
    int x = -1;
    int y = -1;
};

//  Everything that is read at once.
struct Seen{
    bool sensible = false;
    int mode = 0;
    int part = 0;
    bool inside = false;
    bool from_the_side = false;
    int map = 0;
    int room = 0;
    int dungeon_place = 0;
    int x = 0;
    int y = 0;
    int height = 0;
    int direction = 0;
    int motion = 0;
    int transition = 0;
    uint8_t objects[COLUMNS * ROWS] = {};
    std::vector<Creature> creatures;
    std::vector<Warp> warps;
    int talk = 0;
    int text = 0;
    int answer = 0;
    int health = 0;
    int hearts = 0;
    int rupees = 0;
    uint8_t items[12] = {};
    uint8_t numbers[0xe0] = {};
    int room_status = 0;
    bool carries = false;

    bool plays() const{ return sensible && mode == 0x0b && part == 7; }
    bool talking() const{ return talk != 0; }
    //  The next press of A or B does what it always does.
    bool free() const{ return plays() && !talking() && transition == 0 && motion <= 1; }
    int column() const{ return std::clamp(x / 16, 0, COLUMNS - 1); }
    int row() const{ return std::clamp((y - 4) / 16, 0, ROWS - 1); }
    int number(int address) const{ return numbers[address - 0xdb00]; }
    bool has(int item) const{
        for (const uint8_t one : items){
            if (one == item){
                return true;
            }
        }
        return false;
    }
    bool has_sword() const{ return number(0xdb4e) > 0 && has(ITEM_SWORD); }
    //  "A" or "B"; empty: it is not on a button.
    std::string button_of(int item) const{
        return items[1] == item ? "A" : items[0] == item ? "B" : "";
    }
    bool instrument(int number_of) const{ return (number(0xdb64 + number_of) & 2) != 0; }
    uint8_t object(int column, int row) const{ return objects[row * COLUMNS + column]; }
    Kind ground(int column, int row) const{ return ground_of(object(column, row), inside, from_the_side); }
};

//  The room as a map for find_way().
class RoomMap : public TileMap{
public:
    //  "target": a door there is good to step on.
    RoomMap(const Seen& seen, Tile target) : m_seen(seen), m_target(target){}
    virtual int width() const override{ return COLUMNS; }
    virtual int height() const override{ return ROWS; }
    bool good(Tile tile) const{
        if (tile.x < 0 || tile.x >= COLUMNS || tile.y < 0 || tile.y >= ROWS){
            return false;
        }
        switch (m_seen.ground(tile.x, tile.y).ground){
        case Ground::FREE:
            return true;
        case Ground::DOOR:
            return tile == m_target || (tile.x == m_seen.column() && tile.y == m_seen.row());
        case Ground::BUSH:
            return m_seen.has_sword();
        case Ground::WATER:
            return m_seen.number(0xdb0c) != 0;
        default:
            return false;
        }
    }
    virtual bool can_step(Tile from, Step step, Tile& to) const override{
        to = next_tile(from, step);
        if (good(to)){
            return true;
        }
        if (to.x < 0 || to.x >= COLUMNS || to.y < 0 || to.y >= ROWS){
            return false;
        }
        const Kind kind = m_seen.ground(to.x, to.y);
        if (kind.ground != Ground::DROP || kind.drop != step){
            return false;
        }
        //  Over the ledge and what is below it.
        for (int more = 0; more < 5; more++){
            to = next_tile(to, step);
            if (to.x < 0 || to.x >= COLUMNS || to.y < 0 || to.y >= ROWS){
                return false;
            }
            if (good(to)){
                return true;
            }
        }
        return false;
    }
    virtual double cost(Tile to) const override{
        double ret = 1;
        if (m_seen.ground(to.x, to.y).ground == Ground::BUSH){
            ret += 3;
        }
        for (const Creature& creature : m_seen.creatures){
            if (!creature.harmful){
                continue;
            }
            const int away = std::max(std::abs(creature.column() - to.x), std::abs(creature.row() - to.y));
            ret += away == 0 ? 10 : away == 1 ? 3 : 0;
        }
        return ret;
    }

private:
    const Seen& m_seen;
    Tile m_target;
};

std::string tile_words(int column, int row){
    return "(" + std::to_string(column) + "," + std::to_string(row) + ")";
}
std::string half_hearts(int health){
    const int halves = (health + 3) / 4;
    return std::to_string(halves / 2) + (halves % 2 != 0 ? ".5" : "");
}


//  Where the story goes on. The first line whose condition holds counts.
struct StoryStep{
    bool (*now)(const Seen&);
    //  A room of the overworld, or -1.
    int room;
    const char* text;
};
const StoryStep STORY[] = {
    {[](const Seen& s){ return s.number(0xdb44) == 0; }, 0xa2,
        "talk to Tarin in the house Link wakes up in (stand before him, press A): he gives the shield. The way out is the opening at the bottom."},
    {[](const Seen& s){ return s.number(0xdb4e) == 0; }, 0xf2,
        "get the sword: it lies on the beach at the south end, straight south of Mabe Village. Hold the shield up against the "
        "monsters on the way (or walk around them) and push the Sea Urchins aside with it. An owl talks first; then walk onto the sword."},
    {[](const Seen& s){ return s.number(0xdb11) == 0 && s.number(0xdb48) == 0 && s.number(0xdb4c) == 0 && s.number(0xdb4b) == 0; }, 0x50,
        "get the Sleepy Toadstool in the Mysterious Forest, north of the village: it lies in room 50, which is reached only through the "
        "cave whose mouth is in room 62 at (7,3)."},
    {[](const Seen& s){ return s.number(0xdb11) == 0 && s.number(0xdb48) == 0 && s.number(0xdb4b) != 0; }, 0x65,
        "take the Toadstool to the witch: her hut is in room 65, east of the forest. Put the Toadstool on a button and use it before "
        "her: she makes magic powder of it."},
    {[](const Seen& s){ return s.number(0xdb11) == 0 && s.number(0xdb48) == 0; }, 0x51,
        "a raccoon in the north of the Mysterious Forest (room 51) makes everybody lose the way: put the magic powder on a button and "
        "sprinkle it on him from right before him."},
    {[](const Seen& s){ return s.number(0xdb11) == 0; }, 0x41,
        "open the chest with the Tail Key in the north of the Mysterious Forest (room 41, north of where the raccoon was)."},
    {[](const Seen& s){ return !s.instrument(1); }, 0xd3,
        "through Tail Cave (level 1): its entrance is in room D3; stand before the keyhole there and push against it with the Tail Key. "
        "Inside: small keys open doors, the chest with Roc's Feather lets Link jump, the Nightmare Key opens the last door; the boss "
        "Moldorm is hit on the tail. Take the Heart Container and the instrument behind it."},
    {[](const Seen& s){ return !s.instrument(2) && s.number(0xdb56) == 0x80; }, 0x35,
        "BowWow was taken away by the Moblins: free him in their cave in room 35, on the way to Goponga Swamp."},
    {[](const Seen& s){ return !s.instrument(2) && s.number(0xdb56) == 0; }, 0xa1,
        "go back to Mabe Village: something happened to Madam MeowMeow's dog BowWow (room A1)."},
    {[](const Seen& s){ return !s.instrument(2); }, 0x24,
        "through Bottle Grotto (level 2) in Goponga Swamp, room 24: BowWow eats the big flowers before the entrance. In it is the "
        "Power Bracelet, which lifts pots and rocks. Magic powder lights torches."},
    {[](const Seen& s){ return s.number(0xdb56) == 1; }, 0xa1,
        "bring BowWow back to Madam MeowMeow in Mabe Village (room A1)."},
    {[](const Seen& s){ return !s.instrument(3) && !s.has(ITEM_SHOVEL); }, 0x93,
        "buy the shovel in the shop of Mabe Village (room 93) for 200 rupees: carry it to the shopkeeper and press A."},
    {[](const Seen& s){ return !s.instrument(3) && s.number(0xdb15) == 0 && s.number(0xdb0e) < 5; }, 0x7b,
        "get into Kanalet Castle: Kiki the monkey east of it (room 7B) builds a bridge for bananas (see the trades)."},
    {[](const Seen& s){ return !s.instrument(3) && s.number(0xdb15) < 5; }, 0x69,
        "find the five Golden Leaves in and around Kanalet Castle: enemies there drop them, one is a crow in a tree, one behind a wall for a bomb."},
    {[](const Seen& s){ return !s.instrument(3) && s.number(0xdb15) == 5; }, 0xd6,
        "bring the five Golden Leaves to Richard in his villa (room D6), then dig up the Slime Key in Pothole Field (room C6) with the shovel."},
    {[](const Seen& s){ return !s.instrument(3); }, 0xb5,
        "through Key Cavern (level 3) in Ukuku Prairie, room B5; use the Slime Key at the keyhole. In it are the Pegasus Boots."},
    {[](const Seen& s){ return !s.instrument(4) && s.number(0xdb12) == 0 && s.number(0xdb73) == 0 && s.number(0xdb74) == 0; }, 0xf5,
        "a walrus sleeps on the way to Yarna Desert: ask Marin to come along (she stands at the beach near room F5) and lead her to it (room FD)."},
    {[](const Seen& s){ return !s.instrument(4) && s.number(0xdb12) == 0 && s.number(0xdb73) != 0; }, 0xfd,
        "lead Marin to the walrus south of Animal Village (room FD): she sings it awake."},
    {[](const Seen& s){ return !s.instrument(4) && s.number(0xdb12) == 0; }, 0xce,
        "beat the Lanmola in Yarna Desert (room CE): it drops the Angler Key."},
    {[](const Seen& s){ return !s.instrument(4); }, 0x2b,
        "through Angler's Tunnel (level 4): use the Angler Key at the keyhole by the waterfall in Tal Tal Heights (room 2B). In it are the flippers."},
    {[](const Seen& s){ return !s.instrument(5) && s.number(0xdb79) != 0 && s.number(0xdb7a) == 0; }, 0xf6,
        "a ghost follows Link: take him to the House by the Bay (room F6)."},
    {[](const Seen& s){ return !s.instrument(5) && s.number(0xdb79) != 0; }, 0x64,
        "take the ghost to his grave in the graveyard (room 64)."},
    {[](const Seen& s){ return !s.instrument(5); }, 0xd9,
        "through Catfish's Maw (level 5) in Martha's Bay (room D9): swim there with the flippers. In it is the Hookshot, which Master Stalfos stole."},
    {[](const Seen& s){ return !s.instrument(6) && s.number(0xdb13) == 0; }, 0xac,
        "get the Face Key in the Southern Face Shrine (room AC): beat the Armos Knight in it (bow or sword with the boots)."},
    {[](const Seen& s){ return !s.instrument(6); }, 0x8c,
        "through Face Shrine (level 6), room 8C. In it is the stronger Power Bracelet."},
    {[](const Seen& s){ return !s.instrument(7) && !s.has(ITEM_OCARINA); }, 0x83,
        "get the Ocarina: sleep in the bed of the Dream Shrine in Mabe Village (room 83)."},
    {[](const Seen& s){ return !s.instrument(7) && s.number(0xdb14) == 0 && (s.number(0xdb49) & 1) == 0; }, 0xd4,
        "learn the Frog's Song of Soul from Mamu, in the cave of the maze of signposts (room D4), for 300 rupees."},
    {[](const Seen& s){ return !s.instrument(7) && s.number(0xdb14) == 0 && s.number(0xdb7b) == 0; }, 0x92,
        "wake the rooster in Mabe Village (room 92): push the weather vane aside with the stronger bracelet and play the Frog's Song below."},
    {[](const Seen& s){ return !s.instrument(7) && s.number(0xdb14) == 0; }, 0x0a,
        "fly with the rooster (hold him up) in the cave of the Tal Tal Mountain Range (room 0A) to the Bird Key."},
    {[](const Seen& s){ return !s.instrument(7); }, 0x0e,
        "through Eagle's Tower (level 7), room 0E. In it is the Mirror Shield; the ball has to break four pillars."},
    {[](const Seen& s){ return !s.instrument(8); }, 0x10,
        "through Turtle Rock (level 8), room 10: play the Frog's Song before its head and beat it. In it is the Magic Rod."},
    {[](const Seen& s){ return s.number(0xdb0e) < 0x0e; }, 0xce,
        "finish the trades up to the Magnifying Lens: with it the small book in the library (room B0) tells the way through the Egg."},
    {[](const Seen&){ return true; }, 0x06,
        "all eight instruments are there: play the Ballad of the Wind Fish before the Egg on Mt. Tamaranch (room 06), go through its maze "
        "as the book in the library says, and beat the Nightmares."},
};

//  What the things of the trade are good for, by the number in the memory.
struct Trade{
    int room;
    const char* text;
};
const Trade TRADES[] = {
    {0xb3, "win the Yoshi doll with the crane in Mabe Village (room B3, 10 rupees)"},
    {0x82, "give the Yoshi doll to the mother in the double house of Mabe Village (room 82)"},
    {0xa1, "give the ribbon to the small dog in Madam MeowMeow's second house (room A1)"},
    {0xe3, "give the dog food to the bananas man on Toronbo Shores (room E3)"},
    {0x7b, "give the bananas to Kiki the monkey by Kanalet Castle (room 7B)"},
    {0x42, "give the stick to Tarin, who is after honey (near room 42)"},
    {0xcd, "give the honeycomb to the bear cook in Animal Village (room CD)"},
    {-1, "give the pineapple to Papahl, who is lost in the Tal Tal Mountain Range"},
    {0xcd, "give the hibiscus to the goat in Animal Village (rooms CC and CD)"},
    {0x30, "take the goat's letter to Mr. Write (room 30)"},
    {0xb1, "give the broom to Grandma Ulrira in Mabe Village (later by the houses of Animal Village)"},
    {0xd9, "give the fishing hook to the fisherman under the bridge in Martha's Bay (dive under it)"},
    {0xc9, "give the necklace to the mermaid in Martha's Bay (room C9)"},
    {0xe9, "put the scale onto the mermaid statue (room E9): behind it is the Magnifying Lens"},
};


class LinksAwakeningExpert : public GameExpert{
public:
    LinksAwakeningExpert(GameBus& bus, bool color, bool english)
        : m_bus(bus)
        , m_color(color)
        , m_english(english)
    {}

    virtual std::string name() const override{
        return m_color ? "Link's Awakening DX (from its memory)" : "Link's Awakening (from its memory)";
    }
    virtual std::string instructions() const override;
    virtual std::vector<PlayTool> tools() const override;
    virtual std::string sees() override;
    virtual std::string advice() override;
    virtual PlayResult run(const PlayCall& call, PlayConsole& console) override;
    virtual void player_played() override{ m_said_room = -1; }

private:
    GameBus& m_bus;
    bool m_color;
    bool m_english;
    //  What was said last, not to say it again and again.
    int m_said_room = -1;
    const StoryStep* m_said_step = nullptr;

    Seen look();
    std::string dialog_text(const Seen& seen);
    const StoryStep& story(const Seen& seen) const;
    std::string next_goal(const Seen& seen);
    std::string place(const Seen& seen) const;
    std::string creatures(const Seen& seen, size_t most) const;
    std::string exits(const Seen& seen) const;
    char ground_letter(const Seen& seen) const;

    //  Why a walk ended.
    enum class End{ THERE, OTHER_ROOM, TEXT, HURT, BLOCKED, OTHER, TIME };
    std::string end_words(End end, const Seen& before);
    End step_to(ExactPad& pad, Seen& seen, Tile target, int tiles, int most_frames);
    End walk(ExactPad& pad, Seen& seen, Tile target, bool next_to, int most_frames);
    End leave(ExactPad& pad, Seen& seen, Step side, char into, int most_frames);
    void face(ExactPad& pad, Seen& seen, Step step);
    End settle_room(ExactPad& pad, Seen& seen);

    PlayResult room_map();
    PlayResult walk_to(const PlayCall& call, PlayConsole& console);
    PlayResult leave_room(const PlayCall& call, PlayConsole& console);
    PlayResult go_to_room(const PlayCall& call, PlayConsole& console);
    PlayResult attack(const PlayCall& call, PlayConsole& console);
    PlayResult equip(const PlayCall& call, PlayConsole& console);
    PlayResult read_dialog(const PlayCall& call, PlayConsole& console);
};


Seen LinksAwakeningExpert::look(){
    Seen seen;
    const std::vector<uint8_t> high = m_bus.read(0xff80, 0x7f);
    const std::vector<uint8_t> low = m_bus.read(0xc100, 0x100);
    const std::vector<uint8_t> creatures = m_bus.read(0xc200, 0x200);
    const std::vector<uint8_t> room = m_bus.read(0xd700, 0x100);
    const std::vector<uint8_t> warps = m_bus.read(0xd401, 0x19);
    const std::vector<uint8_t> numbers = m_bus.read(0xdb00, 0xe0);
    if (high.size() < 0x7f || low.size() < 0x100 || creatures.size() < 0x200 || room.size() < 0x100 || warps.size() < 0x19 ||
        numbers.size() < 0xe0
    ){
        return seen;
    }
    std::copy(numbers.begin(), numbers.end(), seen.numbers);
    std::copy(numbers.begin(), numbers.begin() + 12, seen.items);
    seen.mode = numbers[0x95];
    seen.part = numbers[0x96];
    seen.inside = numbers[0xa5] != 0;
    seen.from_the_side = high[0x79] != 0;
    seen.map = high[0x77];
    seen.room = high[0x76];
    seen.dungeon_place = numbers[0xae];
    seen.x = high[0x18];
    seen.y = high[0x19];
    seen.direction = high[0x1e] & 3;
    seen.height = high[0x22];
    seen.motion = low[0x1c];
    seen.transition = low[0x24];
    seen.talk = low[0x9f];
    seen.text = low[0x73] + 256 * low[0x12];
    seen.answer = low[0x77];
    seen.carries = low[0x5c] != 0;
    seen.health = numbers[0x5a];
    seen.hearts = numbers[0x5b];
    seen.rupees = from_bcd(numbers[0x5d]) * 100 + from_bcd(numbers[0x5e]);
    for (int row = 0; row < ROWS; row++){
        for (int column = 0; column < COLUMNS; column++){
            seen.objects[row * COLUMNS + column] = room[(size_t)(0x11 + row * 16 + column)];
        }
    }

    //  Numbers that belong together have to fit: the frame around the room's
    //  objects, the hearts, the items.
    int frame = 0;
    for (int at = 0; at < 0x10; at++){
        frame += room[(size_t)at] == 0xff ? 1 : 0;
    }
    bool good = frame >= 14 && seen.hearts >= 1 && seen.hearts <= 14 && seen.health <= seen.hearts * 8;
    for (const uint8_t item : seen.items){
        good = good && item < ITEM_COUNT;
    }
    seen.sensible = good && seen.x <= 0xb0 && seen.y <= 0xa0;

    for (int number = 0; number < 16; number++){
        const auto of = [&](int table){ return (int)creatures[(size_t)(table - 0xc200 + number)]; };
        const int status = of(0xc280);
        if (status < 5 || status > 8 || of(0xc220) != 0 || of(0xc230) != 0){
            continue;
        }
        Creature creature;
        creature.kind = of(0xc3a0);
        creature.x = of(0xc200);
        creature.y = of(0xc210);
        creature.health = of(0xc360);
        creature.harmful = (of(0xc340) & 0x80) == 0 && status == 5;
        if (creature.x > 0xa8 || creature.y > 0x90 || (thing_name(creature.kind) == nullptr && !creature.harmful)){
            continue;
        }
        seen.creatures.push_back(creature);
    }
    for (int number = 0; number < 4; number++){
        const uint8_t* const one = &warps[(size_t)number * 5];
        const uint8_t at = warps[(size_t)(0x15 + number)];
        if (at == 0 || (at & 15) >= COLUMNS || (at >> 4) >= ROWS || (one[2] == 0 && one[1] == 0 && one[3] == 0)){
            continue;
        }
        Warp warp;
        warp.category = one[0];
        warp.map = one[1];
        warp.room = one[2];
        warp.x = at & 15;
        warp.y = at >> 4;
        const Ground ground = seen.ground(warp.x, warp.y).ground;
        if (ground == Ground::DOOR || ground == Ground::LOCK){
            seen.warps.push_back(warp);
        }
    }
    if (m_color ? false : seen.plays() && !seen.inside){
        //  The room Link stands in is always marked as visited. (A check for
        //  the edition whose addresses are not all documented.)
        seen.sensible = (m_bus.read8(0xd800 + (uint32_t)seen.room) & 0x80) != 0 || seen.transition != 0;
    }
    return seen;
}

//  The text of the box that is open, as the cartridge has it. Empty: not known.
std::string LinksAwakeningExpert::dialog_text(const Seen& seen){
    if (!m_color || !m_english || seen.text > 0x2ff){
        return "";
    }
    const std::vector<uint8_t> pointer = m_bus.read_bank(0x1c, (uint16_t)(0x4001 + seen.text * 2), 2);
    const std::vector<uint8_t> bank = m_bus.read_bank(0x1c, (uint16_t)(0x4741 + seen.text), 1);
    if (pointer.size() < 2 || bank.empty()){
        return "";
    }
    const int address = pointer[0] + 256 * pointer[1];
    if (address < 0x4000 || address > 0x7ff0){
        return "";
    }
    const std::vector<uint8_t> bytes = m_bus.read_bank(
        bank[0] & 0x3f, (uint16_t)address, (size_t)std::min(0x200, 0x8000 - address)
    );
    std::string ret;
    size_t length = 0;
    for (const uint8_t byte : bytes){
        if (byte == 0xff || byte == 0xfe){
            if (byte == 0xfe){
                //  The last line has the two answers.
                ret += " (choose)";
            }
            return ret.size() > 1 ? ret : "";
        }
        //  Lines of 16 letters, filled up with spaces.
        char letter = byte == 0x5e ? '\'' : byte >= 0x20 && byte < 0x7f ? (char)byte : '~';
        if (byte == 0x23){
            letter = '#';
        }
        if (length % 16 == 0 && !ret.empty() && ret.back() != ' ' && ret.back() != '-'){
            ret += ' ';
        }
        length++;
        if (letter == ' ' && (ret.empty() || ret.back() == ' ')){
            continue;
        }
        if (letter == '#'){
            if (ret.size() >= 4 && ret.compare(ret.size() - 4, 4, "Link") == 0){
                continue;
            }
            ret += "Link";
            continue;
        }
        ret += letter;
    }
    return "";
}

const StoryStep& LinksAwakeningExpert::story(const Seen& seen) const{
    const size_t count = sizeof(STORY) / sizeof(STORY[0]);
    for (size_t at = 0; at < count; at++){
        if (STORY[at].now(seen)){
            return STORY[at];
        }
    }
    return STORY[count - 1];
}

//  The letter of the ground Link stands on, as in BORDERS. 0: not known.
char LinksAwakeningExpert::ground_letter(const Seen& seen) const{
    if (seen.inside){
        return 0;
    }
    const RoomMap map(seen, Tile{-1, -1});
    const std::vector<bool> can = reachable(map, Tile{seen.column(), seen.row()});
    const char* const border = BORDERS[seen.has_sword() ? 1 : 0][seen.room];
    for (int index = 0; index < 36; index++){
        const BorderTile tile = border_tile(index);
        if (border[index] != '.' && can[(size_t)(tile.y * COLUMNS + tile.x)]){
            return border[index];
        }
    }
    for (size_t number = 0; number < DOOR_COUNT; number++){
        const Door& door = DOORS[number];
        const char letter = seen.has_sword() ? door.sword : door.bare;
        if (door.room == seen.room && letter != '.' && door.y + 1 < ROWS && can[(size_t)((door.y + 1) * COLUMNS + door.x)]){
            return letter;
        }
    }
    return 0;
}

std::string LinksAwakeningExpert::next_goal(const Seen& seen){
    const StoryStep& step = story(seen);
    std::string ret = std::string("Next: ") + step.text;
    if (step.room >= 0 && !seen.inside && seen.room != step.room){
        const char letter = ground_letter(seen);
        const std::vector<RoomStep> way = letter == 0 ? std::vector<RoomStep>() :
            room_way(seen.room, letter, step.room, 0, seen.has_sword());
        if (way.size() > 1){
            ret += " Room " + room_name(step.room) + " is " + count_words((int)way.size() - 1, "room", "rooms") +
                " away on foot: go_to_room goes there, first ";
            ret += way[0].way == "HOP" ? "down a ledge" : way[0].way;
            ret += ".";
        }else{
            const int rows = (step.room >> 4) - (seen.room >> 4);
            const int columns = (step.room & 15) - (seen.room & 15);
            ret += " Room " + room_name(step.room) + " is " + count_words(std::abs(rows), "room", "rooms") + (rows >= 0 ? " down" : " up") +
                " and " + std::to_string(std::abs(columns)) + (columns >= 0 ? " to the right" : " to the left") +
                "; the program knows no way there on foot from here (a cave, water, a rock or a bush is in between).";
        }
    }else if (step.room >= 0 && seen.inside && !is_dungeon(seen.map)){
        ret += " (Room " + room_name(step.room) + " of the overworld.)";
    }
    const int trade = seen.number(0xdb0e);
    if (seen.instrument(1) && trade < 14 && !seen.inside){
        ret += std::string(" The trades: ") + TRADES[trade].text + ".";
    }
    return ret;
}

std::string LinksAwakeningExpert::place(const Seen& seen) const{
    if (!seen.inside){
        return "Overworld, room " + room_name(seen.room) + " (row " + std::to_string(seen.room >> 4) + ", column " +
            std::to_string(seen.room & 15) + " of 16 by 16: " + area_name(seen.room) + ")";
    }
    std::string ret = std::string("Inside ") + map_name(seen.map) + ", room " + room_name(seen.room);
    if (is_dungeon(seen.map)){
        ret += " (row " + std::to_string(seen.dungeon_place >> 3) + ", column " + std::to_string(seen.dungeon_place & 7) + " of its map); " +
            count_words(seen.number(0xdbd0), "small key", "small keys");
        ret += seen.number(0xdbcc) != 0 ? ", map" : "";
        ret += seen.number(0xdbcd) != 0 ? ", compass" : "";
        ret += seen.number(0xdbcf) != 0 ? ", Nightmare Key" : "";
    }
    if (seen.from_the_side){
        ret += ", seen from the side (Link falls down; UP and DOWN climb ladders)";
    }
    return ret;
}

std::string LinksAwakeningExpert::creatures(const Seen& seen, size_t most) const{
    std::vector<Creature> list = seen.creatures;
    std::sort(list.begin(), list.end(), [&](const Creature& one, const Creature& two){
        return std::abs(one.x - seen.x) + std::abs(one.y - seen.y) < std::abs(two.x - seen.x) + std::abs(two.y - seen.y);
    });
    std::string ret;
    for (size_t at = 0; at < list.size() && at < most; at++){
        const char* const known = thing_name(list[at].kind);
        ret += ret.empty() ? "" : "; ";
        ret += known == nullptr ? std::string("something") : std::string(known);
        ret += " " + tile_words(list[at].column(), list[at].row());
        ret += list[at].harmful ? " hurts" : "";
    }
    if (list.size() > most){
        ret += "; and " + std::to_string(list.size() - most) + " more";
    }
    return ret;
}

std::string LinksAwakeningExpert::exits(const Seen& seen) const{
    const RoomMap map(seen, Tile{-1, -1});
    const std::vector<bool> can = reachable(map, Tile{seen.column(), seen.row()});
    const char* const border = seen.inside ? nullptr : BORDERS[seen.has_sword() ? 1 : 0][seen.room];
    std::string ret;
    std::string last;
    for (int index = 0; index < 36; index++){
        const BorderTile tile = border_tile(index);
        if (!can[(size_t)(tile.y * COLUMNS + tile.x)] || (border != nullptr && border[index] == '.')){
            continue;
        }
        const std::string side = side_name(index);
        if (side != last){
            ret += (ret.empty() ? "" : ", ") + side;
            last = side;
        }
    }
    ret = "Ways out on foot: " + (ret.empty() ? std::string("none seen") : ret) + ".";
    std::string doors;
    for (int row = 0; row < ROWS; row++){
        for (int column = 0; column < COLUMNS; column++){
            if (seen.ground(column, row).ground != Ground::DOOR){
                continue;
            }
            doors += (doors.empty() ? "" : ", ") + tile_words(column, row);
            for (const Warp& warp : seen.warps){
                if (warp.x == column && warp.y == row){
                    doors += warp.category == 0 ? " to overworld room " + room_name(warp.room) :
                        std::string(" to ") + map_name(warp.map);
                }
            }
        }
    }
    if (!doors.empty()){
        ret += " Doors or stairs: " + doors + ".";
    }
    return ret;
}

std::string LinksAwakeningExpert::sees(){
    const Seen seen = look();
    if (seen.mode == 0x0c && seen.hearts > 0){
        return "The inventory is open (equip does this by itself; START closes it).";
    }
    if (seen.mode == 0x07){
        return "The map of the island is open (B closes it).";
    }
    if (seen.mode == 0x06){
        return "The menu to save is open.";
    }
    if (seen.mode == 0x02 || seen.mode == 0x03){
        return "The menu of the saved games.";
    }
    if (!seen.plays()){
        return "";
    }
    static const char* const DIRECTIONS[4] = {"right", "left", "up", "down"};
    std::string ret = place(seen) + ". Link: tile " + tile_words(seen.column(), seen.row()) + ", faces " + DIRECTIONS[seen.direction];
    ret += seen.motion == 1 ? ", swims" : seen.motion == 6 ? ", falls" : "";
    ret += seen.carries ? ", carries something" : "";
    ret += "; " + half_hearts(seen.health) + " of " + std::to_string(seen.hearts) + " hearts, " + std::to_string(seen.rupees) + " rupees; A: " +
        ITEMS[seen.items[1]] + ", B: " + ITEMS[seen.items[0]] + ".";
    if (seen.health * 4 <= seen.hearts * 8 && seen.hearts > 0){
        ret += " Few hearts: look for hearts in grass and pots before a fight.";
    }
    const std::string near_him = creatures(seen, 6);
    if (!near_him.empty()){
        ret += "\nIn the room: " + near_him + ".";
    }
    if (seen.talking()){
        const std::string text = dialog_text(seen);
        ret += std::string("\nA text box is open") + (text.empty() ? "." : ": \"" + text + "\"") + " read_dialog goes to its end.";
        return ret;
    }
    ret += "\n" + exits(seen);
    const StoryStep& step = story(seen);
    if (m_said_step != &step || (m_said_room != seen.room && !seen.inside)){
        ret += "\n" + next_goal(seen);
        m_said_step = &step;
        m_said_room = seen.room;
    }
    return ret;
}

std::string LinksAwakeningExpert::advice(){
    const Seen seen = look();
    return seen.plays() ? next_goal(seen) : "";
}

std::string LinksAwakeningExpert::instructions() const{
    std::string ret =
        "The program reads this game's memory: after each action it says in which room Link is and where, his hearts, what moves in "
        "the room and where the story goes on. A room is 10 tiles wide (columns 0 to 9 from the left) and 8 high (rows 0 to 7 from the "
        "top); a tile is written (column,row). The overworld has 16 by 16 rooms, named by row and column: room F2 is row 15 from the "
        "top, column 2 from the left. A picture is only needed where the words do not say enough.\n"
        "Goal: eight instruments from eight dungeons, then the Wind Fish's Egg. The line \"Next\" says the next step.\n"
        "Buttons: A and B use the item that is on them (A also talks, reads, opens chests and closes a text); START opens the inventory, "
        "SELECT the map. Holding the shield's button blocks shots. A sword held until it glows and let go is a spin attack. Walk "
        "against a block or a locked door to push or open it. With the Power Bracelet on a button, hold the button and pull away "
        "from a pot or rock to lift it.\n"
        "Tools: go_to_room walks through the overworld; leave_room to the room next to this one; walk_to to a tile of the room or "
        "through a door; attack fights the nearest monster; equip puts an item on a button; read_dialog reads a text to its end; "
        "room_map draws the room. They stop when Link is hurt, a text opens or something is in the way: look what it is, do not just "
        "repeat them. Save now and then: A, B, START and SELECT pressed together open the menu to save.";
    if (!m_color){
        ret +=
            "\nThis is the first edition of the game: what the program reads was only worked out for the edition in color. If the words do "
            "not fit the picture, trust the picture.";
    }
    return ret;
}

std::vector<PlayTool> LinksAwakeningExpert::tools() const{
    const std::string nothing = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}";
    std::vector<PlayTool> ret;
    ret.push_back(PlayTool{
        "walk_to",
        "Link's Awakening: walks to a tile of this room by the shortest way around walls, holes and monsters; cuts bushes on the way "
        "when the sword is on a button. A door or stairs as the tile: goes through it. next_to: stop beside it (a person to talk to, a "
        "chest) and turn toward it.",
        "{\"type\":\"object\",\"properties\":{\"column\":{\"type\":\"integer\",\"description\":\"0 (left) to 9.\"},"
        "\"row\":{\"type\":\"integer\",\"description\":\"0 (top) to 7.\"},\"next_to\":{\"type\":\"boolean\"}},"
        "\"required\":[\"column\",\"row\"],\"additionalProperties\":false}",
        false
    });
    ret.push_back(PlayTool{
        "leave_room",
        "Link's Awakening: walks out of this room at one of its sides, into the room next to it.",
        "{\"type\":\"object\",\"properties\":{\"side\":{\"type\":\"string\",\"enum\":[\"up\",\"down\",\"left\",\"right\"]}},"
        "\"required\":[\"side\"],\"additionalProperties\":false}",
        false
    });
    ret.push_back(PlayTool{
        "go_to_room",
        "Link's Awakening: walks through the rooms of the overworld to another one, by its number (F2: row 15, column 2). Only on foot: "
        "not through caves, water or over rocks. Stops after a while: call it again to go on.",
        "{\"type\":\"object\",\"properties\":{\"room\":{\"type\":\"string\",\"description\":\"Two hexadecimal digits, for example D3.\"}},"
        "\"required\":[\"room\"],\"additionalProperties\":false}",
        false
    });
    ret.push_back(PlayTool{
        "attack",
        "Link's Awakening: goes to a monster in this room and strikes it with the sword until it is beaten, Link is badly hurt or some "
        "seconds have passed. Without a tile: the nearest one. The sword has to be on A or B.",
        "{\"type\":\"object\",\"properties\":{\"column\":{\"type\":\"integer\"},\"row\":{\"type\":\"integer\"}},"
        "\"additionalProperties\":false}",
        false
    });
    ret.push_back(PlayTool{
        "equip",
        "Link's Awakening: puts an item on A or B through the inventory.",
        "{\"type\":\"object\",\"properties\":{\"item\":{\"type\":\"string\",\"description\":\"For example sword, shield, bombs, magic "
        "powder, Roc's Feather, shovel.\"},\"button\":{\"type\":\"string\",\"enum\":[\"A\",\"B\"]}},"
        "\"required\":[\"item\",\"button\"],\"additionalProperties\":false}",
        false
    });
    ret.push_back(PlayTool{
        "read_dialog",
        "Link's Awakening: reads the text box that is open to its end and says what it said. When it asks something, it stops there; "
        "answer: 1 for the left answer, 2 for the right one.",
        "{\"type\":\"object\",\"properties\":{\"answer\":{\"type\":\"integer\",\"description\":\"1 or 2, for a question.\"}},"
        "\"additionalProperties\":false}",
        false
    });
    ret.push_back(PlayTool{
        "room_map",
        "Link's Awakening: draws the tiles of this room as letters, with what is in it.",
        nothing, true
    });
    return ret;
}


std::string LinksAwakeningExpert::end_words(End end, const Seen& before){
    const Seen seen = look();
    const std::string at = tile_words(seen.column(), seen.row());
    switch (end){
    case End::THERE:
        return "Link is there: tile " + at + ".";
    case End::OTHER_ROOM:
        return "Link is in another room now: " + place(seen) + ", tile " + at + ".";
    case End::TEXT:
        return "Stopped at tile " + at + ": a text box opened.";
    case End::HURT:
        return "Stopped at tile " + at + ": Link was hurt (" + half_hearts(before.health) + " to " + half_hearts(seen.health) + " hearts).";
    case End::BLOCKED:{
        std::string ret = "Something stops Link at tile " + at + ".";
        const Tile ahead = next_tile(Tile{seen.column(), seen.row()}, seen.direction == 0 ? Step::RIGHT : seen.direction == 1 ? Step::LEFT :
            seen.direction == 2 ? Step::UP : Step::DOWN);
        for (const Creature& creature : seen.creatures){
            if (std::abs(creature.column() - ahead.x) + std::abs(creature.row() - ahead.y) <= 1){
                const char* const known = thing_name(creature.kind);
                ret += std::string(" Close by: ") + (known == nullptr ? "something" : known) + ".";
                break;
            }
        }
        return ret;
    }
    case End::OTHER:
        return "Stopped: Link cannot walk now (he falls, a scene plays or a menu is open).";
    case End::TIME:
        break;
    }
    return "Stopped after a while at tile " + at + ": call it again to go on.";
}

namespace{

const char* button_for(Step step){
    return step_button(step);
}
int direction_of(Step step){
    return step == Step::RIGHT ? 0 : step == Step::LEFT ? 1 : step == Step::UP ? 2 : 3;
}

}

//  Turns to a side without going far.
void LinksAwakeningExpert::face(ExactPad& pad, Seen& seen, Step step){
    if (seen.direction != direction_of(step)){
        pad.hold({button_for(step)}, 2);
        seen = look();
    }
}

//  Until the new room is there and Link can walk.
LinksAwakeningExpert::End LinksAwakeningExpert::settle_room(ExactPad& pad, Seen& seen){
    const int from = pad.frames();
    while (pad.frames() - from < 400){
        seen = look();
        if (seen.free() && seen.height == 0){
            return End::OTHER_ROOM;
        }
        if (seen.plays() && seen.talking() && seen.transition == 0){
            return End::TEXT;
        }
        pad.wait(8);
    }
    return End::OTHER;
}

//  Along one line to a tile, "tiles" away.
LinksAwakeningExpert::End LinksAwakeningExpert::step_to(ExactPad& pad, Seen& seen, Tile target, int tiles, int most_frames){
    const int goal_x = target.x * 16 + 8;
    const int goal_y = target.y * 16 + 16;
    const int from = pad.frames();
    const Seen first = seen;
    int stuck = 0;
    while (true){
        const int right = goal_x - seen.x;
        const int down = goal_y - seen.y;
        if (std::abs(right) <= 1 && std::abs(down) <= 1){
            return End::THERE;
        }
        if (pad.frames() - from > tiles * 48 + 80 || pad.frames() > most_frames){
            return pad.frames() > most_frames ? End::TIME : End::BLOCKED;
        }
        //  First to the middle of the line, then along it.
        const bool along_x = target.y == first.row() ? std::abs(down) <= 2 && std::abs(right) > 1 : std::abs(right) > 2 || std::abs(down) <= 1;
        const int distance = along_x ? right : down;
        const Step step = along_x ? (right > 0 ? Step::RIGHT : Step::LEFT) : (down > 0 ? Step::DOWN : Step::UP);
        bool danger = false;
        for (const Creature& creature : seen.creatures){
            danger = danger || (creature.harmful && std::abs(creature.x - seen.x) < 48 && std::abs(creature.y - seen.y) < 48);
        }
        const int frames = std::clamp(std::abs(distance), 1, danger ? 10 : 48);
        const int old_x = seen.x;
        const int old_y = seen.y;
        pad.hold({button_for(step)}, frames);
        seen = look();
        if (!seen.plays()){
            return End::OTHER;
        }
        if (seen.room != first.room || seen.map != first.map || seen.inside != first.inside || seen.transition != 0){
            return settle_room(pad, seen);
        }
        if (seen.talking()){
            return End::TEXT;
        }
        if (seen.health < first.health){
            return End::HURT;
        }
        if (seen.motion > 1 || seen.height != 0){
            //  Falls, or hops down a ledge.
            const int wait_from = pad.frames();
            while (pad.frames() - wait_from < 200 && (!seen.free() || seen.height != 0)){
                pad.wait(6);
                seen = look();
            }
            return seen.room != first.room || seen.map != first.map ? End::OTHER_ROOM : seen.health < first.health ? End::HURT : End::THERE;
        }
        stuck = old_x == seen.x && old_y == seen.y ? stuck + 1 : 0;
        if (stuck >= 3){
            return End::BLOCKED;
        }
    }
}

LinksAwakeningExpert::End LinksAwakeningExpert::walk(ExactPad& pad, Seen& seen, Tile target, bool next_to, int most_frames){
    int blocked = 0;
    while (true){
        const Tile here{seen.column(), seen.row()};
        if (!seen.free()){
            return seen.talking() ? End::TEXT : End::OTHER;
        }
        if (pad.frames() > most_frames){
            return End::TIME;
        }
        const RoomMap map(seen, target);
        const TileWay way = find_way(map, here, target, next_to);
        if (!way.found){
            return End::BLOCKED;
        }
        if (way.steps.empty()){
            const End end = step_to(pad, seen, here, 1, most_frames);
            return end;
        }
        const Step step = way.steps[0];
        Tile next = here;
        int tiles = 0;
        for (const Step one : way.steps){
            if (one != step){
                break;
            }
            Tile to;
            const Tile straight = next_tile(next, step);
            if (!map.can_step(next, step, to)){
                break;
            }
            if (!(to == straight)){
                //  A ledge: up to its edge, then against it.
                if (tiles == 0){
                    next = to;
                    tiles = 1;
                }
                break;
            }
            if (seen.ground(to.x, to.y).ground == Ground::BUSH){
                if (tiles == 0){
                    //  Before the bush: cut it.
                    End end = step_to(pad, seen, here, 1, most_frames);
                    if (end != End::THERE){
                        return end;
                    }
                    const std::string sword = seen.button_of(ITEM_SWORD);
                    if (sword.empty()){
                        return End::BLOCKED;
                    }
                    face(pad, seen, step);
                    pad.press(sword, 4, 20);
                    seen = look();
                    if (seen.ground(to.x, to.y).ground == Ground::BUSH && ++blocked > 3){
                        return End::BLOCKED;
                    }
                }
                break;
            }
            next = to;
            tiles++;
        }
        if (tiles == 0){
            continue;
        }
        const End end = step_to(pad, seen, next, tiles, most_frames);
        if (end == End::BLOCKED && ++blocked < 3){
            //  A monster or a person that moves: another try.
            pad.wait(20);
            seen = look();
            continue;
        }
        if (end != End::THERE){
            return end;
        }
    }
}

//  Out of the room at a side. "into": the ground of the next room has to have
//  this letter (0: any).
LinksAwakeningExpert::End LinksAwakeningExpert::leave(ExactPad& pad, Seen& seen, Step side, char into, int most_frames){
    const Seen first = seen;
    const char* const name = step_button(side);
    Tile best{-1, -1};
    size_t shortest = 1000;
    for (const bool sure : {true, false}){
        if (shortest < 1000 || (!sure && into != 0)){
            break;
        }
        for (int index = 0; index < 36; index++){
            if (std::string(side_name(index)) != name){
                continue;
            }
            const BorderTile tile = border_tile(index);
            if (!seen.inside && sure){
                const int next = seen.room + tile.next_room_dy * 16 + tile.next_room_dx;
                if (next < 0 || next > 0xff){
                    continue;
                }
                const char* const* borders = BORDERS[seen.has_sword() ? 1 : 0];
                if (borders[seen.room][index] == '.' || (into != 0 && borders[next][opposite(index)] != into)){
                    continue;
                }
            }
            const RoomMap map(seen, Tile{-1, -1});
            const TileWay way = find_way(map, Tile{seen.column(), seen.row()}, Tile{tile.x, tile.y}, false);
            if (way.found && way.steps.size() < shortest){
                shortest = way.steps.size();
                best = Tile{tile.x, tile.y};
            }
        }
    }
    if (best.x < 0){
        return End::BLOCKED;
    }
    const End end = walk(pad, seen, best, false, most_frames);
    if (end != End::THERE){
        return end;
    }
    const int from = pad.frames();
    while (pad.frames() - from < 90){
        pad.hold({name}, 8);
        seen = look();
        if (seen.room != first.room || seen.map != first.map || seen.inside != first.inside || seen.transition != 0 || !seen.plays()){
            return settle_room(pad, seen);
        }
        if (seen.talking()){
            return End::TEXT;
        }
        if (seen.health < first.health){
            return End::HURT;
        }
    }
    return End::BLOCKED;
}


PlayResult LinksAwakeningExpert::run(const PlayCall& call, PlayConsole& console){
    const Seen seen = look();
    if (call.name == "read_dialog"){
        return read_dialog(call, console);
    }
    if (call.name == "equip"){
        return equip(call, console);
    }
    if (!seen.plays()){
        return tool_error("Link cannot be moved now: the title, a menu or a scene is on the screen. Look at the picture.");
    }
    if (call.name == "room_map"){
        return room_map();
    }
    if (seen.talking()){
        return tool_error("A text box is open: read_dialog reads it to its end first.");
    }
    if (call.name == "walk_to"){
        return walk_to(call, console);
    }
    if (call.name == "leave_room"){
        return leave_room(call, console);
    }
    if (call.name == "go_to_room"){
        return go_to_room(call, console);
    }
    if (call.name == "attack"){
        return attack(call, console);
    }
    return tool_error("There is no tool of this name.");
}

PlayResult LinksAwakeningExpert::room_map(){
    const Seen seen = look();
    std::string ret = place(seen) + "\n    0123456789\n";
    for (int row = 0; row < ROWS; row++){
        ret += "  " + std::to_string(row) + " ";
        for (int column = 0; column < COLUMNS; column++){
            char letter = '#';
            switch (seen.ground(column, row).ground){
            case Ground::FREE: letter = '.'; break;
            case Ground::DOOR: letter = 'D'; break;
            case Ground::BUSH: letter = 'b'; break;
            case Ground::DROP: letter = 'v'; break;
            case Ground::WATER: letter = '~'; break;
            case Ground::PIT: letter = 'O'; break;
            case Ground::HARM: letter = 'x'; break;
            case Ground::LOCK: letter = 'K'; break;
            case Ground::LIFT: letter = 'r'; break;
            case Ground::WALL: letter = '#'; break;
            }
            for (const Creature& creature : seen.creatures){
                if (creature.column() == column && creature.row() == row){
                    letter = creature.harmful ? 'M' : 'P';
                }
            }
            if (seen.column() == column && seen.row() == row){
                letter = 'L';
            }
            ret += letter;
        }
        ret += "\n";
    }
    ret +=
        "L Link, . free, # wall, D door or stairs, b bush (the sword cuts it), r pot or rock (needs the bracelet), v ledge to hop down, "
        "~ deep water, O hole, x hurts, K locked door or keyhole, M monster, P person or thing.\n";
    const std::string all = creatures(seen, 16);
    if (!all.empty()){
        ret += "In it: " + all + ".\n";
    }
    ret += exits(seen);
    return tool_result(ret);
}

PlayResult LinksAwakeningExpert::walk_to(const PlayCall& call, PlayConsole& console){
    const ToolInput input(call);
    if (!input.has("column") || !input.has("row")){
        return tool_error("walk_to needs a column (0 to 9) and a row (0 to 7).");
    }
    const Tile target{input.integer("column", 0, 0, COLUMNS - 1), input.integer("row", 0, 0, ROWS - 1)};
    const bool next_to = input.yes("next_to", false);
    Seen seen = look();
    const Seen before = seen;
    const RoomMap map(seen, target);
    const TileWay way = find_way(map, Tile{seen.column(), seen.row()}, target, next_to);
    if (!way.found){
        return tool_error(
            "No way on foot to " + tile_words(target.x, target.y) + " from " + tile_words(seen.column(), seen.row()) +
            ". The closest tile Link gets to is " + tile_words(way.end.x, way.end.y) + (next_to ? "." : "; with next_to he stops beside a "
            "person, a chest or a wall.")
        );
    }
    ExactPad pad(console);
    const bool was_door = seen.ground(target.x, target.y).ground == Ground::DOOR;
    const End end = walk(pad, seen, target, next_to, 2400);
    if (end == End::THERE && next_to && seen.free()){
        const int right = target.x - seen.column();
        const int down = target.y - seen.row();
        if (std::abs(right) + std::abs(down) == 1){
            face(pad, seen, right > 0 ? Step::RIGHT : right < 0 ? Step::LEFT : down > 0 ? Step::DOWN : Step::UP);
        }
    }
    if (end == End::THERE && was_door && !next_to){
        //  Some doors open only when Link walks on into them.
        const Step into = target.y == 0 || before.row() > target.y ? Step::UP : Step::DOWN;
        for (int more = 0; more < 6 && seen.room == before.room && seen.free(); more++){
            pad.hold({step_button(into)}, 8);
            seen = look();
        }
        if (seen.room != before.room || seen.map != before.map || !seen.free()){
            return tool_result(end_words(settle_room(pad, seen), before));
        }
        return tool_result(end_words(End::THERE, before) + " The door did not open.");
    }
    return tool_result(end_words(end, before));
}

PlayResult LinksAwakeningExpert::leave_room(const PlayCall& call, PlayConsole& console){
    const std::string word = ToolInput(call).word("side");
    const Step side = word == "up" ? Step::UP : word == "down" ? Step::DOWN : word == "left" ? Step::LEFT : Step::RIGHT;
    if (word != "up" && word != "down" && word != "left" && word != "right"){
        return tool_error("leave_room needs a side: up, down, left or right.");
    }
    Seen seen = look();
    const Seen before = seen;
    ExactPad pad(console);
    const End end = leave(pad, seen, side, 0, 2400);
    if (end == End::BLOCKED && pad.frames() == 0){
        return tool_error("There is no way on foot out of this room at that side from where Link is. " + exits(seen));
    }
    return tool_result(end_words(end, before));
}

PlayResult LinksAwakeningExpert::go_to_room(const PlayCall& call, PlayConsole& console){
    const std::string word = ToolInput(call).text("room");
    const int target = room_number(word);
    if (target < 0){
        return tool_error("go_to_room needs the number of a room of the overworld: two digits like F2 (row F, column 2).");
    }
    Seen seen = look();
    if (seen.inside){
        return tool_error("Link is inside: go out first (leave_room, or walk_to a door). " + exits(seen));
    }
    const Seen before = seen;
    ExactPad pad(console);
    int rooms = 0;
    int same = 0;
    std::map<int, int> visits;
    while (seen.room != target){
        const char letter = ground_letter(seen);
        const std::vector<RoomStep> way = letter == 0 ? std::vector<RoomStep>() :
            room_way(seen.room, letter, target, 0, seen.has_sword());
        if (way.size() < 2){
            const std::string so_far = rooms == 0 ? "" : "Went " + count_words(rooms, "room", "rooms") + " and is in room " + room_name(seen.room) + ". ";
            return tool_error(
                so_far + "The program knows no way on foot from here to room " + room_name(target) +
                ": a cave, water, a rock" + (seen.has_sword() ? "" : ", bushes (they need the sword)") + " or a gate is in between."
            );
        }
        if (pad.frames() > 2700){
            return tool_result(
                "Went " + count_words(rooms, "room", "rooms") + ", now in room " + room_name(seen.room) + "; still " +
                count_words((int)way.size() - 1, "room", "rooms") + " to go: call it again."
            );
        }
        const int old_room = seen.room;
        End end = End::BLOCKED;
        if (way[0].way == "HOP"){
            for (size_t number = 0; number < HOP_COUNT; number++){
                const Hop& hop = HOPS[number];
                if (hop.sword == seen.has_sword() && hop.room == seen.room && hop.ground == way[0].ground && hop.to == way[1].room &&
                    hop.lands == way[1].ground
                ){
                    end = walk(pad, seen, Tile{hop.x, hop.y}, false, 3300);
                    for (int more = 0; more < 8 && end == End::THERE && seen.free() && seen.room == old_room && seen.row() <= hop.y; more++){
                        pad.hold({"DOWN"}, 12);
                        seen = look();
                    }
                    if (end == End::THERE){
                        end = settle_room(pad, seen);
                    }
                    break;
                }
            }
        }else{
            const std::string& side = way[0].way;
            end = leave(
                pad, seen, side == "UP" ? Step::UP : side == "DOWN" ? Step::DOWN : side == "LEFT" ? Step::LEFT : Step::RIGHT,
                way[1].ground, 3300
            );
        }
        if (seen.room != old_room){
            rooms++;
            same = 0;
            if (++visits[seen.room] > 3){
                return tool_result(
                    "Went in circles between rooms and stopped in room " + room_name(seen.room) + ": the ground is different from what the program " +
                    "knows. Look at the picture and room_map, and walk the next rooms with leave_room."
                );
            }
        }else if (++same > 2){
            return tool_result(end_words(End::BLOCKED, before) + " (On the way " + way[0].way + " out of room " + room_name(old_room) + ".)");
        }
        if (end != End::OTHER_ROOM && end != End::THERE){
            return tool_result(
                end_words(end, before) + " Room " + room_name(seen.room) + (seen.room == target ? " is where it should go." : ", on the way to " +
                room_name(target) + ".")
            );
        }
    }
    return tool_result("Link is in room " + room_name(target) + " (" + area_name(target) + ").");
}

PlayResult LinksAwakeningExpert::attack(const PlayCall& call, PlayConsole& console){
    const ToolInput input(call);
    Seen seen = look();
    const Seen before = seen;
    const std::string sword = seen.button_of(ITEM_SWORD);
    if (sword.empty()){
        return tool_error(seen.has(ITEM_SWORD) ? "The sword is not on a button: equip it first." : "Link has no sword yet.");
    }
    const bool given = input.has("column") && input.has("row");
    int aim_x = given ? input.integer("column", 0, 0, 9) * 16 + 8 : seen.x;
    int aim_y = given ? input.integer("row", 0, 0, 7) * 16 + 16 : seen.y;
    const auto find = [&](const Seen& now) -> const Creature*{
        const Creature* ret = nullptr;
        int nearest = given ? 56 : 1000;
        for (const Creature& creature : now.creatures){
            const int away = std::abs(creature.x - aim_x) + std::abs(creature.y - aim_y);
            if (creature.harmful && away < nearest){
                nearest = away;
                ret = &creature;
            }
        }
        return ret;
    };
    const Creature* target = find(seen);
    if (target == nullptr){
        return tool_error("There is no monster" + std::string(given ? " there." : " in this room that the program sees."));
    }
    const int kind = target->kind;
    const char* const known = thing_name(kind);
    const std::string monster = known == nullptr ? "the monster" : known;
    const int count = (int)std::count_if(seen.creatures.begin(), seen.creatures.end(), [&](const Creature& one){ return one.kind == kind; });

    ExactPad pad(console);
    int strikes = 0;
    int gone = 0;
    while (pad.frames() < 1200){
        if (!seen.free()){
            return tool_result(end_words(seen.talking() ? End::TEXT : seen.room != before.room ? End::OTHER_ROOM : End::OTHER, before));
        }
        if (seen.health < before.health && seen.health <= 8){
            return tool_result("Stopped: only " + half_hearts(seen.health) + " hearts are left after " + count_words(strikes, "strike", "strikes") + ". Get away or heal.");
        }
        target = find(seen);
        const int left = (int)std::count_if(seen.creatures.begin(), seen.creatures.end(), [&](const Creature& one){ return one.kind == kind; });
        if (target == nullptr || (strikes > 0 && left < count)){
            //  It may only be hidden for a moment.
            if (++gone > 4){
                return tool_result(
                    monster + (strikes > 0 ? " is gone: beaten after " + count_words(strikes, "strike", "strikes") : " is gone") + ". " +
                    half_hearts(seen.health) + " of " + std::to_string(seen.hearts) + " hearts."
                );
            }
            pad.wait(8);
            seen = look();
            continue;
        }
        gone = 0;
        if (given){
            aim_x = target->x;
            aim_y = target->y;
        }else{
            aim_x = seen.x;
            aim_y = seen.y;
        }
        const int right = target->x - seen.x;
        const int down = target->y - seen.y;
        const bool sideways = std::abs(right) >= std::abs(down);
        const int ahead = sideways ? std::abs(right) : std::abs(down);
        const int beside = sideways ? std::abs(down) : std::abs(right);
        const Step toward = sideways ? (right > 0 ? Step::RIGHT : Step::LEFT) : (down > 0 ? Step::DOWN : Step::UP);
        if (ahead <= 27 && beside <= 9){
            face(pad, seen, toward);
            pad.press(sword, 4, 14);
            strikes++;
            seen = look();
            continue;
        }
        //  Into a line with it, then closer.
        Step step = toward;
        int distance = ahead - 22;
        if (beside > 7){
            step = sideways ? (down > 0 ? Step::DOWN : Step::UP) : (right > 0 ? Step::RIGHT : Step::LEFT);
            distance = beside;
        }
        const RoomMap map(seen, Tile{-1, -1});
        const Tile here{seen.column(), seen.row()};
        const int old_x = seen.x;
        const int old_y = seen.y;
        pad.hold({step_button(step)}, std::clamp(distance, 2, 10));
        seen = look();
        if (seen.x == old_x && seen.y == old_y){
            //  A wall: around it.
            const TileWay way = find_way(map, here, Tile{std::clamp(target->column(), 0, COLUMNS - 1), std::clamp(target->row(), 0, ROWS - 1)}, true);
            if (!way.found || way.steps.empty()){
                return tool_result("Link cannot get to " + monster + " from here (" + count_words(strikes, "strike", "strikes") + " so far).");
            }
            Tile next;
            if (map.can_step(here, way.steps[0], next)){
                step_to(pad, seen, next, 1, 1200);
            }
        }
    }
    return tool_result(
        "After " + count_words(strikes, "strike", "strikes") + " " + monster + " still stands: the sword may not be what beats it, or it "
        "keeps away. " + half_hearts(seen.health) + " of " + std::to_string(seen.hearts) + " hearts."
    );
}

PlayResult LinksAwakeningExpert::equip(const PlayCall& call, PlayConsole& console){
    const ToolInput input(call);
    std::string wanted;
    for (const char ch : input.word("item")){
        if (std::isalpha((unsigned char)ch)){
            wanted += ch;
        }
    }
    int item = 0;
    for (int one = 1; one < ITEM_COUNT && item == 0 && !wanted.empty(); one++){
        std::string name;
        for (const char* ch = ITEMS[one]; *ch != 0; ch++){
            if (std::isalpha((unsigned char)*ch)){
                name += (char)std::tolower((unsigned char)*ch);
            }
        }
        if (name.find(wanted) != std::string::npos || wanted.find(name) != std::string::npos){
            item = one;
        }
    }
    const std::string word = input.word("button");
    if (item == 0 || (word != "a" && word != "b")){
        return tool_error("equip needs an item (sword, shield, bombs, magic powder, Roc's Feather, ...) and a button: A or B.");
    }
    const int slot = word == "a" ? 1 : 0;
    const std::string button = word == "a" ? "A" : "B";
    Seen seen = look();
    if (!seen.has(item) && !(item == ITEM_POWDER && seen.number(0xdb4b) != 0)){
        return tool_error(std::string("Link does not have this: ") + ITEMS[item] + ".");
    }
    if (seen.items[slot] == item){
        return tool_result(std::string("It is there already: ") + ITEMS[item] + " on " + button + ".");
    }
    if (seen.mode != 0x0c && !seen.free()){
        return tool_error("The inventory does not open now: a text or a scene is on the screen.");
    }

    ExactPad pad(console);
    const auto wait_until = [&](const auto& good, int most){
        const int from = pad.frames();
        while (!good(seen) && pad.frames() - from < most){
            pad.wait(6);
            seen = look();
        }
        return good(seen);
    };
    const auto open = [](const Seen& now){ return now.mode == 0x0c && now.part == 8; };
    if (seen.mode != 0x0c){
        pad.press("START", 5, 10);
        seen = look();
    }
    if (!wait_until(open, 240)){
        return tool_error("The inventory did not open.");
    }
    for (int round = 0; round < 4 && seen.items[slot] != item; round++){
        int place = -1;
        for (int at = 2; at < 12; at++){
            if (seen.items[at] == item){
                place = at - 2;
            }
        }
        //  It is on the other button: first off it, into the first place.
        const bool off = place < 0;
        place = off ? 0 : place;
        for (int move = 0; move < 14 && seen.number(0xdba3) != place; move++){
            const int away = place - seen.number(0xdba3);
            pad.press(away >= 2 ? "DOWN" : away <= -2 ? "UP" : away > 0 ? "RIGHT" : "LEFT", 4, 8);
            seen = look();
            //  The list of songs opens beside the Ocarina and shuts again.
            if (seen.number(0xdba3) != place){
                pad.wait(4);
            }
        }
        pad.wait(20);
        pad.press(off ? (slot == 1 ? "B" : "A") : button.c_str(), 4, 14);
        seen = look();
    }
    const bool good = seen.items[slot] == item;
    pad.wait(20);
    for (int tries = 0; tries < 3 && seen.mode == 0x0c; tries++){
        pad.press("START", 5, 10);
        seen = look();
        wait_until([](const Seen& now){ return now.plays(); }, 120);
    }
    if (!good){
        return tool_error("That did not work: A has " + std::string(ITEMS[seen.items[1]]) + ", B has " + ITEMS[seen.items[0]] + ".");
    }
    return tool_result("A: " + std::string(ITEMS[seen.items[1]]) + ", B: " + ITEMS[seen.items[0]] + ".");
}

PlayResult LinksAwakeningExpert::read_dialog(const PlayCall& call, PlayConsole& console){
    int answer = ToolInput(call).integer("answer", 0, 0, 2);
    Seen seen = look();
    if (!seen.talking()){
        return tool_error("No text box is open.");
    }
    ExactPad pad(console);
    std::string said;
    int last_text = -1;
    int closed = 0;
    while (pad.frames() < 3300){
        if (!seen.talking()){
            //  Another box may follow.
            if (++closed > 5){
                return tool_result(said.empty() ? "The text box is closed." : "It said: " + said);
            }
            pad.wait(6);
            seen = look();
            continue;
        }
        closed = 0;
        const int state = seen.talk & 0x7f;
        const bool stops = state == 0x09 || state == 0x0c || state == 0x0d;
        const std::string whole = seen.text != last_text ? dialog_text(seen) : "";
        if (seen.text != last_text && !whole.empty()){
            said += "\"" + whole + "\" ";
            last_text = seen.text;
        }else if (stops && seen.text != last_text){
            //  From the picture: the box is at the top or at the bottom.
            console.screen([&](const ImageViewRGB32& picture){
                const size_t height = picture.height();
                const size_t top = (seen.talk & 0x80) != 0 ? height * 9 / 16 : 0;
                if (height >= 16 && picture.width() >= 16){
                    said += console.read_text(picture.sub_image(0, top, picture.width(), height * 5 / 16)) + " ";
                }
            });
        }
        if (!stops){
            pad.wait(8);
            seen = look();
            continue;
        }
        if (state == 0x0d){
            if (answer == 0){
                return tool_result(
                    "It said: " + said + "It asks: the left answer is 1, the right one 2. Call read_dialog again with the answer. "
                    "(Now chosen: " + std::to_string(seen.answer + 1) + ".)"
                );
            }
            for (int tries = 0; tries < 4 && seen.answer != answer - 1; tries++){
                pad.press(answer == 1 ? "LEFT" : "RIGHT", 4, 8);
                seen = look();
            }
            answer = 0;
        }
        pad.press("A", 5, 10);
        seen = look();
    }
    return tool_result("Stopped after a while, the text goes on: " + said);
}

}


std::unique_ptr<GameExpert> make_links_awakening_expert(GameBus& bus, const CartridgeHeader& header){
    if (!header.game_boy || header.title != "ZELDA" || header.version > 2){
        return nullptr;
    }
    //  A game for the Game Boy Color says so in its header.
    const bool color = (bus.read8(0x0143) & 0x80) != 0;
    const bool english = header.destination != 0 && (header.code.empty() || header.code == "AZLE");
    return std::make_unique<LinksAwakeningExpert>(bus, color, english);
}


}
}
}
