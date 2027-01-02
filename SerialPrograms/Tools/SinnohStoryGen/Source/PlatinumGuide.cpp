/*  Sinnoh Story Generator: the guides to the checkpoints of the games on the DS
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "PlatinumGuide.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{

namespace{


//  Written by hand: the page of Platinum up to the list of the checkpoints.
const char* const PLATINUM_HEAD = R"MD(# Platinum Auto Story: the chapters

<!-- Made by sinnoh_storygen chapter-guide (SerialPrograms/Tools/SinnohStoryGen). Do not edit by hand: change PlatinumGuide.cpp or the story there and run it again. -->

*Experimental.* What the Auto Story of Pokémon Platinum (the American version) does in each part of the story, from a new game to the Hall of Fame, and where the player is when that part starts. Use it to find where to go on after a stop.

The story was made and played in a model of the game on a computer, from the maps and scripts that [pret/pokeplatinum](https://github.com/pret/pokeplatinum) describes. What the model does not know stops it, so the way is complete on paper. Nobody has seen all of it in the real game yet.

Each part is a **checkpoint**. It starts from the save at the end of the one before it. Most of them end healed, in front of a Pokémon Center. There is a save before every hard battle; where no nurse is near, the program heals the party from the bag first.

## The party

- **The starter fights.** All three play the same story: they walk the same way, and only the rival's team, the partner in three battles, the levels to train to and some of the machines are not the same.
- **The Bidoof of Route 202** learns Rock Smash and Cut.
- **The Bibarel of Route 208** learns Surf, Strength, Rock Climb and Waterfall.
- Cynthia's Egg comes along. Nothing in the story needs it.

Nobody learns Fly: the story walks, and takes the Bicycle only where the game wants it.

The starter learns moves from these machines, unless the program finds that it has four better ones:

| Machine | From | For |
|---|---|---|
| TM27 Return | Professor Rowan | all three |
| TM88 Pluck | a house in Floaroma Town | Piplup |
| TM86 Grass Knot | Gardenia | all three |
| TM65 Shadow Claw | Fantina | Chimchar |
| TM40 Aerial Ace | the beach of Route 213 | Piplup |
| HM03 Surf | the ruins of Celestic Town | Piplup |
| TM91 Flash Cannon | Byron | Piplup |
| TM13 Ice Beam | Route 216, up a wall of rock | Piplup |
| TM80 Rock Slide | Mt. Coronet, up a wall of rock | Turtwig and Chimchar |

## The levels

Most of the experience comes from trainers. The story goes up to nearly everyone who stands close to the way, and that also pays for the medicine. Where it is not enough, the program trains in the grass or in a cave near a Pokémon Center until the starter has the level for what comes next. On paper that takes about 60 wild battles in the whole story for Turtwig, 25 for Chimchar and 80 for Piplup, most of them before Gardenia, Fantina and Spear Pillar. The other rows of the table are there to be safe.

The numbers come from simulated battles with medicine and X items from the shops. At these levels the starter wins at least nine times out of ten, but for three fights: Gardenia with Piplup, Candice with Turtwig, and Cyrus in the Distortion World with Turtwig. Those it wins about eight times out of ten, and trying again is quicker than more training.

Five Rare Candies lie close to the way. Two are for Candice, one is for Spear Pillar, and two are for the Pokémon League.

)MD";


struct ItemName{
    const char* item;
    const char* name;
};
const ItemName ITEMS[] = {
    {"HM01", "HM01 Cut"}, {"HM03", "HM03 Surf"}, {"HM04", "HM04 Strength"}, {"HM06", "HM06 Rock Smash"},
    {"HM07", "HM07 Waterfall"}, {"HM08", "HM08 Rock Climb"}, {"SECRETPOTION", "SecretPotion"}, {"VS_SEEKER", "Vs. Seeker"},
    {"VS_RECORDER", "Vs. Recorder"}, {"X_SP_DEF", "X Sp. Def"}, {"POKE_BALL", "Poké Ball"}, {"RARE_CANDY", "Rare Candy"},
};
const char* const BADGES[] = {
    "Coal Badge", "Forest Badge", "Cobble Badge", "Fen Badge", "Relic Badge", "Mine Badge", "Icicle Badge", "Beacon Badge",
};
struct Starter{
    int species;
    const char* name;
};
const Starter STARTERS[] = {{387, "Turtwig"}, {390, "Chimchar"}, {393, "Piplup"}};

//  Else it is Diamond or Pearl.
bool is_platinum(const Decomp& decomp){
    return decomp.platinum() != nullptr;
}
int level_for(const Decomp& decomp, const std::string& fight, const Starter& starter){
    return is_platinum(decomp) ? platinum_level(fight, starter.species) : diamond_level(fight, starter.species);
}


void replace_all(std::string& text, const std::string& from, const std::string& to){
    for (size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size()){
        text.replace(at, from.size(), to);
    }
}
//  The source has no accents.
std::string with_accents(std::string text){
    replace_all(text, "Pokemon", "Pokémon");
    replace_all(text, "Pokedex", "Pokédex");
    replace_all(text, "Poketch", "Pokétch");
    return text;
}

//  "MT_CORONET_1F_SOUTH" as "Mt. Coronet 1F South".
std::string words(const std::string& name){
    std::string ret;
    size_t at = 0;
    while (at <= name.size()){
        const size_t end = std::min(name.find('_', at), name.size());
        std::string word = name.substr(at, end - at);
        //  Floors, and a few names that are short for something.
        const bool floor = !word.empty() && word.find_first_of("0123456789") != std::string::npos;
        if (!floor && word != "HQ"){
            for (size_t i = 1; i < word.size(); i++){
                word[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(word[i])));
            }
        }
        if (word == "Mt" || word == "Mr" || word == "Jr"){
            word += '.';
        }
        ret += (ret.empty() ? "" : " ") + word;
        at = end + 1;
    }
    replace_all(ret, "Pokecenter 1F", "Pokémon Center");
    replace_all(ret, " Dp ", " ");      //  Rooms that are others in Platinum
    return with_accents(ret);
}
std::string item_name(std::string item){
    replace_all(item, "__", "_");       //  Diamond's own names have two for a dot
    for (const ItemName& one : ITEMS){
        if (item == one.item){
            return one.name;
        }
    }
    return item.rfind("TM", 0) == 0 ? item : words(item);
}

std::string items_text(int count, const std::string& item){
    const std::string name = item_name(item);
    if (count == 1){
        return name;
    }
    std::string many = name + (item == "HONEY" ? "" : "s");
    if (many.size() > 2 && many.ends_with("ys")){       //  candies
        many.replace(many.size() - 2, 2, "ies");
    }
    return std::to_string(count) + " " + many;
}

std::string joined(const std::vector<std::string>& list, const std::string& between = ", "){
    std::string ret;
    for (const std::string& item : list){
        ret += (ret.empty() ? "" : between) + item;
    }
    return ret;
}


//  Who it is, for those that have a part in the story; "" for the others.
std::string known_trainer(const Trainer& trainer){
    const std::string& kind = trainer.trainer_class;
    if (kind == "RIVAL" || kind == "PKMN_TRAINER_BARRY"){
        return "the rival";
    }
    if (kind == "GALACTIC_BOSS"){
        return "Cyrus";
    }
    if (kind.rfind("COMMANDER_", 0) == 0){
        return "Commander " + trainer.name;
    }
    if (kind.rfind("LEADER_", 0) == 0){
        return "Gym Leader " + trainer.name;
    }
    if (kind.rfind("ELITE_FOUR_", 0) == 0){
        return trainer.name + " of the Elite Four";
    }
    if (kind.rfind("CHAMPION", 0) == 0){
        return "Champion " + trainer.name;
    }
    if (kind.rfind("DP_PLAYER_", 0) == 0 || kind == "PKMN_TRAINER_LUCAS" || kind == "PKMN_TRAINER_DAWN"){
        return "Rowan's other assistant";
    }
    if (kind.rfind("TRAINER_", 0) == 0 || kind.rfind("PKMN_TRAINER_", 0) == 0){
        return trainer.name;
    }
    return "";
}
bool is_grunt(const Trainer& trainer){
    const std::string& kind = trainer.trainer_class;
    return kind.find("GRUNT") != std::string::npos || kind == "GALACTIC" || kind == "GALACTIC_F";
}
int top_level(const Trainer& trainer){
    int ret = 0;
    for (const TrainerMon& mon : trainer.party){
        ret = std::max(ret, mon.level);
    }
    return ret;
}


//  "Turtwig 11, Chimchar and Piplup 9"
std::string levels_text(const Decomp& decomp, const std::string& fight){
    std::vector<std::pair<int, std::vector<std::string>>> levels;
    for (const Starter& starter : STARTERS){
        const int level = level_for(decomp, fight, starter);
        const auto same = std::find_if(levels.begin(), levels.end(), [=](const auto& item){ return item.first == level; });
        if (same == levels.end()){
            levels.emplace_back(level, std::vector<std::string>{starter.name});
        }else{
            same->second.emplace_back(starter.name);
        }
    }
    if (levels.size() == 1){
        return "to level " + std::to_string(levels[0].first);
    }
    std::vector<std::string> parts;
    for (const auto& item : levels){
        parts.emplace_back(joined(item.second, " and ") + " to level " + std::to_string(item.first));
    }
    return joined(parts);
}

//  `beaten`: the ones beside the way, to whom the player goes.
std::string battles_text(const Decomp& decomp, const Journal& journal, const std::set<int>& beaten){
    std::vector<std::string> known;
    int others = 0;
    int others_level = 0;
    for (const Battle& battle : journal.battles){
        if (battle.trainer == 0){
            const std::string& species = decomp.names().species_name(battle.species);
            //  The one thing that is not the same in Diamond and in Pearl.
            const std::string who = !is_platinum(decomp) && (species == "DIALGA" || species == "PALKIA")
                ? "**Dialga** in Diamond, **Palkia** in Pearl" : "**" + words(species) + "**";
            known.emplace_back(who + ", level " + std::to_string(battle.level));
            continue;
        }
        std::vector<int> sides{battle.trainer};
        if (battle.second != 0 && battle.second != battle.trainer){
            sides.emplace_back(battle.second);
        }
        std::vector<std::string> names;
        int level = 0;
        for (int side : sides){
            const Trainer& trainer = decomp.trainers().at(static_cast<size_t>(side));
            level = std::max(level, top_level(trainer));
            const std::string name = known_trainer(trainer);
            if (!name.empty()){
                names.emplace_back(name);
            }
        }
        if (names.empty() && battle.partner == 0 && (!battle.asked || beaten.count(battle.trainer) != 0)){
            others += static_cast<int>(sides.size());
            others_level = std::max(others_level, level);
            continue;
        }
        std::string text = names.empty() ? (sides.size() == 2 ? "two Grunts" : "a Grunt") : joined(names, " and ");
        if (names.empty() && !is_grunt(decomp.trainers().at(static_cast<size_t>(battle.trainer)))){
            text = sides.size() == 2 ? "two trainers" : "a trainer";
        }
        text = "**" + text + "**";
        if (battle.partner != 0){
            text += " together with " + known_trainer(decomp.trainers().at(static_cast<size_t>(battle.partner)));
        }
        known.emplace_back(text + ", up to level " + std::to_string(level));
    }
    std::string ret;
    if (!known.empty()){
        ret = "Battle: " + joined(known, "; then ");
    }
    if (others != 0){
        ret += (ret.empty() ? "" : "<br>") + std::to_string(others) + (others == 1 ? " trainer" : " trainers")
            + " on the way, up to level " + std::to_string(others_level);
    }
    return ret;
}

std::string what_happens(const World& world, const Checkpoint& point){
    const Decomp& decomp = world.decomp();
    std::vector<std::string> parts;
    std::set<int> beaten;
    for (const StoryStep& step : point.steps){
        for (const std::pair<int, int>& trainer : step.beat){
            beaten.insert(trainer.second);
        }
        if (step.kind == "buy"){
            std::vector<std::string> list;
            for (const std::pair<int, int>& item : step.list){
                list.emplace_back(items_text(item.second, decomp.names().item(item.first)));
            }
            parts.emplace_back("Buys " + joined(list));
        }else if (step.kind == "catch"){
            parts.emplace_back("Catches a " + words(step.what) + " in " + words(decomp.map(step.from.map).name));
        }else if (step.kind == "train"){
            parts.emplace_back("Trains in " + words(decomp.map(step.to.map).name) + ": " + levels_text(decomp, step.what));
        }else if (step.kind == "teach"){
            std::vector<std::string> who;
            for (const Starter& starter : STARTERS){
                if (std::find(step.only.begin(), step.only.end(), starter.species) != step.only.end()){
                    who.emplace_back(starter.name);
                }
            }
            const std::string name = !step.fighter ? words(step.what) : who.empty() ? "The starter" : joined(who, " or ");
            parts.emplace_back(name + " learns " + words(decomp.names().moves.at(static_cast<size_t>(step.move))));
        }else if (step.kind == "use_item"){
            parts.emplace_back("Uses " + items_text(step.count, step.what) + " on the starter");
        }else if (step.kind == "options"){
            parts.emplace_back("Fast text, no battle effects, battle style Set");
        }
    }
    const std::string battles = battles_text(decomp, point.journal, beaten);
    if (!battles.empty()){
        parts.emplace_back(battles);
    }
    std::vector<std::string> items;
    for (const ItemGot& got : point.journal.items){
        items.emplace_back(items_text(got.count, decomp.names().item(got.item)));
    }
    for (const Happening& event : std::vector<Happening>(
        world.happenings().begin() + static_cast<std::ptrdiff_t>(point.steps.empty() ? 0 : point.steps.front().first),
        world.happenings().begin() + static_cast<std::ptrdiff_t>(point.steps.empty() ? 0 : point.steps.back().last)
    )){
        if (event.kind == Happening::Badge){
            items.emplace_back(std::string("**") + BADGES[event.value] + "**");
        }else if (event.kind == Happening::Fame){
            parts.emplace_back("**The Hall of Fame**");
        }
    }
    if (!items.empty()){
        parts.emplace_back("Gets " + joined(items));
    }
    if (parts.empty()){
        parts.emplace_back("Walks there");
    }
    return joined(parts, "<br>");
}


}


std::string ds_guide(Story& story){
    const World& world = story.world();
    const Decomp& decomp = world.decomp();
    const std::vector<Checkpoint>& points = story.checkpoints();
    const std::vector<Chapter>& all_chapters = is_platinum(decomp) ? platinum_chapters() : diamond_chapters();

    std::string ret = is_platinum(decomp) ? PLATINUM_HEAD : diamond_guide_head();
    ret += "| Before | Trains in |";
    for (const Starter& starter : STARTERS){
        ret += std::string(" ") + starter.name + " |";
    }
    ret += "\n|---|---|---|---|---|\n";
    for (const Checkpoint& point : points){
        for (const StoryStep& step : point.steps){
            if (step.kind == "train"){
                ret += "| " + with_accents(step.what) + " | " + words(decomp.map(step.to.map).name) + " |";
                for (const Starter& starter : STARTERS){
                    ret += " " + std::to_string(level_for(decomp, step.what, starter)) + " |";
                }
                ret += "\n";
            }
        }
    }
    ret += "\n## Chapters\n\n";
    auto count = [&](const std::string& chapter){
        return std::count_if(points.begin(), points.end(), [&](const Checkpoint& point){ return point.id.rfind(chapter + ".", 0) == 0; });
    };
    for (const Chapter& chapter : all_chapters){
        const std::string id = chapter.id;
        ret += "- [Chapter " + std::to_string(std::stoi(id)) + ": " + with_accents(chapter.title) + "](#chapter-" + std::to_string(std::stoi(id)) + ") ("
            + std::to_string(count(id)) + " checkpoints)\n";
    }
    for (const Chapter& chapter : all_chapters){
        const std::string id = chapter.id;
        const std::string number = std::to_string(std::stoi(id));
        ret += "\n<a id=\"chapter-" + number + "\"></a>\n\n## Chapter " + number + ": " + with_accents(chapter.title) + "\n\n"
            "| Checkpoint | Starts at | What it does |\n|---|---|---|\n";
        for (const Checkpoint& point : points){
            if (point.id.rfind(id + ".", 0) != 0){
                continue;
            }
            const std::string start = point.start.map == 0 || point.steps.front().kind == "new_game"
                ? std::string("The title screen") : words(decomp.map(point.start.map).name) + ", tile (" + std::to_string(point.start.x) + ", "
                + std::to_string(point.start.z) + ")";
            ret += "| `" + point.id + "` " + with_accents(point.title) + " | " + start + " | " + what_happens(world, point) + " |\n";
        }
    }
    return ret;
}


}
}
