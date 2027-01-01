/*  Sinnoh Story Generator: the guide to the checkpoints
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Guide.h"
#include "Maps.h"
#include "PlanTeam.h"
#include "StoryJson.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{

using FRLGStoryGen::Json;


namespace{


//  The page up to the list of the checkpoints. Written by hand.
const char* const HEAD = R"MD(# Brilliant Diamond and Shining Pearl Auto Story

<!-- Made by sinnoh_storygen chapter-guide (SerialPrograms/Tools/SinnohStoryGen). Do not edit by hand: change Guide.cpp or the story there and run it again. -->

*Experimental.* Plays the story of Pokémon Brilliant Diamond or Shining Pearl, from a new game to the Hall of Fame, in the game's own tile under **Story**.

- **`00.00` to `01.11`** (the new game, the first badge, and on to Floaroma Town) come from [GamePilot](https://github.com/dayfine/GamePilot) by [dayfine](https://github.com/dayfine) (MIT), who played them on a Switch with Chimchar, in English.
- **From `02.01` on** the story was only played in a model of the game on a computer. Nobody has seen it on a console yet: expect it to stop somewhere, and keep an eye on it.

With AIPlaysAll nothing of it has run on a console: [items 2.152 to 2.154 of the test list](HARDWARE-TESTS.md) say what to try.

- [Before you start](#before-you-start)
- [When something goes wrong](#when-something-goes-wrong)
- [The AI rescues when stuck](#the-ai-rescues-when-stuck)
- [How it plays](#how-it-plays)
- [Where the story comes from](#where-the-story-comes-from)
- [The checkpoints](#the-checkpoints)

## Before you start

1. A new game (`00.00`) needs a user of the console **without a save of this game**. The program never deletes a save: a second user on the Switch is the safe way to try it. Start the game with that user first; for `00.00` it has to be running.
2. Set *Game Language*, *Player Look*, *Player Name* and *Starter Pokemon*. Names of places and items are only read in English. In another language the program goes by where things are on the screen, which nobody has tried yet.
3. *Checkpoints* is the part of the story to play. Start with `00.00` for a new game.

The program sets the options of the game itself: fast text, no battle effects, battle style *Set*, no nicknames, and **Autosave off**. The save that it goes back to is then always its own.

The program saves after every checkpoint and sets the start checkpoint to the next one. To go on after a stop, press Start again: it closes the game without saving, loads the save, and looks at the place on the save screen before it plays on.

**Saved by hand somewhere else?** Find the place under [The checkpoints](#the-checkpoints), stand there, save, and choose that checkpoint. The program can only see the name of the place, not which checkpoint a save belongs to.

## When something goes wrong

A checkpoint that fails loads the save before it and is played again, as often as *Attempts per Checkpoint* says. When it stops for good, the program takes a picture of the screen, goes to HOME and says at which checkpoint and step it was.

With *Start again by itself after an error* the programs page then presses Start again after a minute, at most 3 times an hour. When the board came loose from the computer, it waits until the board is back.

## The AI rescues when stuck

*Experimental, off by default, and only tried without a real model.* With *The AI rescues when stuck* on, [AI Plays](FEATURES.md) gets the game when a checkpoint used up its attempts: at the save before that checkpoint, with its steps and what went wrong as the goal. When it says that it is there, the program plays the next checkpoint and saves only when that passes. Each checkpoint is rescued once, and there are limits on the cost, the minutes and the rescues in a run.

## How it plays

- **Walks** go by the tiles of the map. The screen does not say on which tile the player stands, so a walk runs into walls on purpose now and then: there the program knows again where it is.
- **Trainers** who can see the player are fought where they stand; the list below has the ones that the walks pass. Wild battles on the way are run from.
- **Battles** use the best move against the Pokémon of that trainer, Potions when the HP gets low, and in the hard ones X items and Revives. The starter does nearly all of the work.
- **A second Pokémon:** with Turtwig or Piplup the program catches a Ponyta on Route 211 and trains it for Gardenia. From `08.05` on the Dialga or Palkia of the story helps.
- **Training and shopping** come at the start of a checkpoint: battles in the grass until the team has the level that the list names, and medicine from a Poké Mart. The levels come from [a simulation of the battles](../SerialPrograms/Tools/SinnohStoryGen/BattleSim/README.md), and are the highest of the three starters; [the table](../SerialPrograms/Tools/SinnohStoryGen/BattleSim/levels.md) has them for each starter, with the chance to win at a try.
- **Hidden moves** (Cut, Surf, Rock Climb and the others) are in the Pokétch in these games: no Pokémon has to know them, only the badge and the item count.
- **Pokémon Centers** are where most checkpoints end: healed, and saved in front of the door.
- **The end:** after the Champion the program watches the Hall of Fame and the credits. The game saves by itself there.

## Where the story comes from

It is made the way the [FireRed and LeafGreen AutoStory](FRLG-AUTOSTORY.md) is: a [generator](../SerialPrograms/Tools/SinnohStoryGen/README.md) plays the story in a model of the game, and what it did is what the program plays. Three things are different:

- **The maps and scenes are Diamond's.** There is no decompilation of Brilliant Diamond and Shining Pearl, and the maps, people and scripts inside the games are not public in a form that may be used here. The remakes keep the maps of Diamond and Pearl tile for tile, so the generator reads [pret/pokediamond](https://github.com/pret/pokediamond). What the remakes changed is only known where someone looked: up to `01.11`.
- **The teams below are Diamond's too.** Those of the Gym Leaders, Team Galactic and the League were compared with notes of speedruns of the remakes; the levels of the last battle with Barry are the remakes' own. The other trainers were not compared.
- **The player does not walk by tiles in the remakes**, so a walk is timed, where FireRed's counts steps.

## The checkpoints

Each one starts from the save at the end of the one before it. The small plans are drawn from the map: light is floor, gray is blocked, green is tall grass, blue is water, tan is a ledge, orange is a door or a way out; the red arrow is the player.
)MD";


struct ChapterName{
    const char* id;
    const char* name;
};
//  A heading for each part of the story, from its first checkpoint on.
constexpr std::array<ChapterName, 12> PARTS{{
    {"00.00", "Twinleaf Town to Jubilife City"},
    {"01.01", "Oreburgh City, the first badge (Rock)"},
    {"02.01", "Eterna City, the second badge (Grass)"},
    {"03.01", "Veilstone City, the third badge (Fighting)"},
    {"04.01", "Pastoria City, the fourth badge (Water), and Celestic Town"},
    {"05.01", "Hearthome City, the fifth badge (Ghost)"},
    {"06.01", "Canalave City, the sixth badge (Steel)"},
    {"07.01", "The three lakes, and Snowpoint City, the seventh badge (Ice)"},
    {"08.01", "Team Galactic and the Spear Pillar"},
    {"08.05", "Sunyshore City, the eighth badge (Electric)"},
    {"09.01", "Victory Road"},
    {"09.03", "The Pokémon League"},
}};

constexpr std::array<const char*, 8> BADGES{
    "Coal Badge", "Forest Badge", "Cobble Badge", "Fen Badge", "Relic Badge", "Mine Badge", "Icicle Badge", "Beacon Badge",
};


//  "WORKS_KEY" as "Works Key".
std::string words(const std::string& name){
    std::string ret;
    bool start = true;
    for (char ch : name){
        if (ch == '_'){
            start = true;
            ret += ' ';
            continue;
        }
        const unsigned char uch = static_cast<unsigned char>(ch);
        ret += static_cast<char>(start ? std::toupper(uch) : std::tolower(uch));
        start = false;
    }
    return ret;
}

std::string species_name(const std::string& name){
    if (name == "MR_MIME"){
        return "Mr. Mime";
    }
    if (name == "MIME_JR"){
        return "Mime Jr.";
    }
    return words(name);
}

//  The hidden moves have other numbers in the remakes.
const std::map<std::string, std::string>& item_names(){
    static const std::map<std::string, std::string> names{
        {"HM01", "TM93 Cut"},
        {"HM02", "TM94 Fly"},
        {"HM03", "TM95 Surf"},
        {"HM04", "TM96 Strength"},
        {"HM06", "TM98 Rock Smash"},
        {"HM07", "TM99 Waterfall"},
        {"HM08", "TM100 Rock Climb"},
        {"POKE_BALL", "Poké Ball"},
        {"SECRETPOTION", "Secret Medicine"},
        {"VS__SEEKER", "Vs. Seeker"},
        {"COUPON_1", "Coupon 1"},
        {"COUPON_2", "Coupon 2"},
        {"COUPON_3", "Coupon 3"},
        {"JOURNAL", ""},                        //  Not in the remakes
    };
    return names;
}
std::string item_name(const std::string& name){
    auto found = item_names().find(name);
    if (found != item_names().end()){
        return found->second;
    }
    return name.rfind("TM", 0) == 0 ? name : words(name);
}


//  Barry at the League is stronger in the remakes: his levels there.
constexpr std::array<int, 6> BARRY_AT_THE_LEAGUE{49, 49, 51, 49, 52, 55};

const std::string& text_of(const Json& object, const char* key){
    static const std::string NOTHING;
    const Json* found = object.get(key);
    return found == nullptr ? NOTHING : found->as_string();
}


//  Who it is, for the trainers that have a part in the story; "" for the others.
std::string known_trainer(const Json& trainer){
    const std::string& kind = text_of(trainer, "class");
    if (kind == "PKMN_TRAINER_BARRY"){
        return "Barry";
    }
    if (kind == "GALACTIC_BOSS"){
        return "Cyrus";
    }
    if (kind.rfind("COMMANDER_", 0) == 0){
        return "Commander " + text_of(trainer, "name");
    }
    if (kind.rfind("LEADER_", 0) == 0 || kind.rfind("ELITE_FOUR_", 0) == 0 || kind == "CHAMPION"){
        return text_of(trainer, "name");
    }
    return "";
}

//  "Zubat 14, Purugly 16".
std::string team_text(const Json& trainer, bool at_the_league){
    std::string ret;
    const std::vector<Json>& team = trainer.get("team")->items();
    const bool remake = at_the_league && text_of(trainer, "class") == "PKMN_TRAINER_BARRY" && team.size() == BARRY_AT_THE_LEAGUE.size();
    for (size_t i = 0; i < team.size(); i++){
        const int64_t level = remake ? BARRY_AT_THE_LEAGUE[i] : team[i].get("level")->as_int();
        ret += (i == 0 ? "" : ", ") + species_name(text_of(team[i], "species")) + " " + std::to_string(level);
    }
    return ret;
}

int64_t top_level(const Json& trainer){
    int64_t ret = 0;
    for (const Json& mon : trainer.get("team")->items()){
        ret = std::max(ret, mon.get("level")->as_int());
    }
    return ret;
}


//  What happens in a checkpoint, for one cell of the table.
class Happenings{
public:
    Happenings(const Json& maps, bool at_the_league)
        : m_maps(maps)
        , m_at_the_league(at_the_league)
    {}

    void add(const Json& event);
    std::string text() const;

private:
    void battle(const Json& fight);
    void trainers_passed(std::string& out) const;
    static void once(std::vector<std::string>& list, const std::string& text){
        if (!text.empty() && std::find(list.begin(), list.end(), text) == list.end()){
            list.push_back(text);
        }
    }

    const Json& m_maps;
    bool m_at_the_league;
    std::vector<std::string> m_battles;
    std::vector<std::string> m_items;
    std::vector<std::string> m_moves;
    std::vector<std::string> m_flights;
    std::string m_badge;
    int m_others = 0;
    int64_t m_others_level = 0;
};

void Happenings::battle(const Json& fight){
    const std::string& kind = text_of(fight, "kind");
    if (kind == "first" || kind == "legendary"){
        //  "STARLY 2"
        const std::string& who = text_of(fight, "who");
        const size_t space = who.find(' ');
        once(m_battles, (who.rfind("DIALGA", 0) == 0 ? "Dialga (Shining Pearl: Palkia)" : words(who.substr(0, space))) + who.substr(space));
        return;
    }
    const std::vector<Json>& trainers = fight.get("trainers")->items();
    std::string names;
    std::string teams;
    for (const Json& trainer : trainers){
        const std::string name = known_trainer(trainer);
        if (!name.empty() || kind == "tag"){
            names += (names.empty() ? "" : " and ") + (name.empty() ? "a Grunt" : name);
            teams += (teams.empty() ? "" : "; ") + team_text(trainer, m_at_the_league);
        }
    }
    if (names.empty()){
        m_others += static_cast<int>(trainers.size());
        for (const Json& trainer : trainers){
            m_others_level = std::max(m_others_level, top_level(trainer));
        }
        return;
    }
    names = names == "a Grunt and a Grunt" ? "two Grunts" : names;
    if (const Json* partner = fight.get("partner")){
        const std::string known = known_trainer(*partner);
        names += ", together with " + (known.empty() ? text_of(*partner, "name") : known);
    }
    once(m_battles, names + " (" + teams + ")");
}

void Happenings::add(const Json& event){
    if (const Json* fight = event.get("battle")){
        battle(*fight);
    }
    if (const Json* item = event.get("item")){
        const int64_t count = event.get("count")->as_int();
        const std::string name = item_name(item->as_string());
        once(m_items, name.empty() || count == 1 ? name : std::to_string(count) + " " + name + "s");
    }
    if (const Json* badge = event.get("badge")){
        m_badge = BADGES.at(static_cast<size_t>(badge->as_int() - 1));
    }
    if (const Json* to = event.get("fly")){
        once(m_flights, text_of(*m_maps.get(to->as_string()), "place"));
    }
    if (const Json* press = event.get("a")){
        once(m_moves, words(text_of(*press, "move")));
    }
}

std::string joined(const std::vector<std::string>& list, const char* between = ", "){
    std::string ret;
    for (const std::string& item : list){
        ret += (ret.empty() ? "" : between) + item;
    }
    return ret;
}

std::string Happenings::text() const{
    std::vector<std::string> parts;
    if (!m_flights.empty()){
        parts.push_back("Fly to " + joined(m_flights));
    }
    if (!m_moves.empty()){
        parts.push_back("Uses " + joined(m_moves));
    }
    if (m_others != 0){
        parts.push_back(std::to_string(m_others) + (m_others == 1 ? " trainer" : " trainers") + ", up to level "
            + std::to_string(m_others_level));
    }
    if (!m_battles.empty()){
        parts.push_back("**Battle:** " + joined(m_battles, "; then "));
    }
    if (!m_badge.empty()){
        parts.push_back("**" + m_badge + "**");
    }
    if (!m_items.empty()){
        parts.push_back("Gets " + joined(m_items));
    }
    return joined(parts, "<br>");
}


//  "x-sp-atk": "X Sp. Atk".
std::string shop_name(const std::string& slug){
    static const std::map<std::string, std::string> TMS{
        {"tm13", "TM13 Ice Beam"}, {"tm24", "TM24 Thunderbolt"}, {"tm35", "TM35 Flamethrower"},
    };
    if (auto found = TMS.find(slug); found != TMS.end()){
        return found->second;
    }
    std::string ret;
    std::string word;
    for (size_t i = 0; i <= slug.size(); i++){
        if (i < slug.size() && slug[i] != '-'){
            word += word.empty() ? static_cast<char>(std::toupper(static_cast<unsigned char>(slug[i]))) : slug[i];
            continue;
        }
        ret += (ret.empty() ? "" : " ") + (word == "Sp" ? "Sp." : word == "Poke" ? "Pok\u00e9" : word);
        word.clear();
    }
    return ret;
}

//  What the plans add at the start of a checkpoint (PlanTeam.h).
std::string trips_text(const Decomp& decomp, int start_map, const std::string& id){
    std::vector<std::string> parts;
    std::vector<std::string> items;
    for (const PlanShopping& trip : plan_shopping()){
        if (id == trip.checkpoint){
            for (const PlanItem& item : trip.items){
                const std::string name = shop_name(item.item);
                items.push_back(
                    name.rfind("TM", 0) == 0 ? name
                        : std::to_string(item.count) + " " + name + (item.count == 1 ? "" : "s")
                );
            }
        }
    }
    if (!items.empty()){
        parts.push_back("Shops, to have " + joined(items));
    }
    for (const PlanTraining& trip : plan_training()){
        if (id == trip.checkpoint){
            const int map = trip.way.empty() ? start_map : decomp.map(trip.way.back()).id;
            parts.push_back("Trains to level " + std::to_string(trip.level) + ": " + place_name(decomp, map));
        }
    }
    return joined(parts, "<br>");
}


//  "Oreburgh City", and in a building or a cave which one: "Oreburgh City (Oreburgh Gym)".
std::string place_text(const Json& maps, const std::string& map){
    const Json& about = *maps.get(map);
    const std::string& place = text_of(about, "place");
    std::string room;
    for (size_t i = 0; i < map.size(); i++){
        const auto kind = [&](size_t at){ return static_cast<unsigned char>(map[at]); };
        const bool digit = i != 0 && std::isdigit(kind(i)) != 0 && std::isalpha(kind(i - 1)) != 0 && map[i - 1] != 'B';
        const bool capital = i != 0 && std::isupper(kind(i)) != 0 && std::islower(kind(i - 1)) != 0;
        room += (digit || capital ? " " : "") + std::string(1, map[i]);
    }
    return about.get("outdoors")->as_bool() || room == place ? place : place + " (" + room + ")";
}


constexpr int PLAN_TILE = 10;       //  Pixels
constexpr int PLAN_ACROSS = 8;      //  Tiles to each side of the player
constexpr int PLAN_DOWN = 5;

const char* tile_colour(char tile){
    switch (tile){
    case '#': return "#9a9a9a";
    case '~': return "#7cc46a";
    case 'w': return "#6aa9e0";
    case 'D': return "#f09a3a";
    case 'v':
    case '<':
    case '>': return "#d8c9a0";     //  A ledge
    default:  return nullptr;       //  Floor
    }
}

//  The tiles around the player, and an arrow the way the player faces.
std::string plan_svg(const Json& map, int x, int z, Dir facing){
    const std::vector<Json>& rows = map.get("tiles")->items();
    const int width = (2 * PLAN_ACROSS + 1) * PLAN_TILE;
    const int height = (2 * PLAN_DOWN + 1) * PLAN_TILE;
    const std::string size = std::to_string(width) + "\" height=\"" + std::to_string(height);
    std::string ret = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + size + "\">\n"
        "<rect width=\"" + size + "\" fill=\"#f6f1e0\"/>\n";
    for (int dz = -PLAN_DOWN; dz <= PLAN_DOWN; dz++){
        auto tile_at = [&](int dx){
            const int row = z + dz, column = x + dx;
            if (row < 0 || row >= static_cast<int>(rows.size())){
                return '#';
            }
            const std::string& line = rows[static_cast<size_t>(row)].as_string();
            return column < 0 || column >= static_cast<int>(line.size()) ? '#' : line[static_cast<size_t>(column)];
        };
        for (int dx = -PLAN_ACROSS; dx <= PLAN_ACROSS;){
            const char* colour = tile_colour(tile_at(dx));
            int end = dx + 1;
            while (end <= PLAN_ACROSS && tile_colour(tile_at(end)) == colour){
                end++;
            }
            if (colour != nullptr){
                ret += "<rect x=\"" + std::to_string((dx + PLAN_ACROSS) * PLAN_TILE) + "\" y=\"" + std::to_string((dz + PLAN_DOWN) * PLAN_TILE)
                    + "\" width=\"" + std::to_string((end - dx) * PLAN_TILE) + "\" height=\"" + std::to_string(PLAN_TILE)
                    + "\" fill=\"" + colour + "\"/>\n";
            }
            dx = end;
        }
    }
    static const char* const TURNS[] = {"0", "180", "270", "90"};       //  North, south, west, east
    const std::string middle = std::to_string(PLAN_ACROSS * PLAN_TILE + PLAN_TILE / 2) + " " + std::to_string(PLAN_DOWN * PLAN_TILE + PLAN_TILE / 2);
    ret += "<path d=\"M0-8 6 6 0 3-6 6Z\" fill=\"#d8202a\" stroke=\"#fff\" transform=\"translate(" + middle + ") rotate("
        + TURNS[static_cast<int>(facing)] + ")\"/>\n</svg>\n";
    return ret;
}


}


Guide chapter_guide(Story& story, const std::string& plans){
    const Decomp& decomp = story.world().decomp();
    const Json data = story_json(story);
    const Json& maps = *data.get("maps");
    const std::vector<Json>& points = data.get("checkpoints")->items();

    Guide ret;
    ret.text = HEAD;
    //  (Some compilers keep the line ends of this file in HEAD.)
    ret.text.erase(std::remove(ret.text.begin(), ret.text.end(), '\r'), ret.text.end());
    size_t part = 0;
    for (size_t i = 0; i < points.size(); i++){
        const Json& point = points[i];
        const std::string& id = text_of(point, "id");
        if (part < PARTS.size() && id == PARTS[part].id){
            ret.text += "\n### " + std::string(PARTS[part].name) + "\n\n| Checkpoint | Starts in | What happens |\n|---|---|---|\n";
            part++;
        }

        const Stand& start = story.checkpoints()[i].start;
        const Json& from = *point.get("start");
        const std::string& map = text_of(from, "map");
        const std::vector<Json>& tile = from.get("tile")->items();
        const int x = static_cast<int>(tile[0].as_int()), z = static_cast<int>(tile[1].as_int());
        const std::string& facing = text_of(from, "facing");
        const std::string plan = map + "_" + std::to_string(x) + "_" + std::to_string(z) + "_" + facing + ".svg";
        if (ret.plans.find(plan) == ret.plans.end()){
            ret.plans[plan] = plan_svg(runtime_map(decomp, start.map), x, z, start.facing);
        }

        Happenings happenings(maps, id == "09.03");
        for (const Json& step : point.get("steps")->items()){
            if (const Json* path = step.get("path")){
                for (const Json& event : path->items()){
                    happenings.add(event);
                }
            }
        }
        const std::string trips = trips_text(decomp, start.map, id);
        const std::string what = trips + (trips.empty() || happenings.text().empty() ? "" : "<br>") + happenings.text();
        ret.text += "| `" + id + "` | " + place_text(maps, map) + ", facing " + facing + "<br><img src=\"" + plans + "/" + plan
            + "\" width=\"170\" alt=\"Plan of where " + id + " starts\"> | " + text_of(point, "title") + (what.empty() ? "" : "<br>" + what) + " |\n";
    }
    if (part != PARTS.size()){
        throw std::runtime_error("the guide has a part for a checkpoint that is not there: " + std::string(PARTS[part].id));
    }
    return ret;
}


}
}
