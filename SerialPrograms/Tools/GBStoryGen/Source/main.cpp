/*  Game Boy Story Generator: the command line
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *      gb_storygen --pret FOLDER [--game GAME ...] check
 *      gb_storygen --pret FOLDER [--game GAME ...] write REPOSITORY
 *      gb_storygen --pret FOLDER [--game GAME ...] compare REPOSITORY
 *      gb_storygen --pret FOLDER list GAME
 *      gb_storygen --pret FOLDER map GAME MAP
 *      gb_storygen --pret FOLDER who GAME NAME
 *
 *  README.md says what each of them does.
 *
 */

#include <algorithm>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "Asm.h"
#include "Check.h"
#include "Game.h"
#include "Spec.h"
#include "Write.h"

using namespace GBStoryGen;

namespace{

struct Title{
    const char* name;           //  For --game
    const char* checkout;
    int generation;
    Story (*story)();           //  Null: not written yet
};
const Title TITLES[] = {
#ifdef GBSTORY_HAS_RED_BLUE
    {"red_blue", "pokered", 1, red_blue_story},
#else
    {"red_blue", "pokered", 1, nullptr},
#endif
#ifdef GBSTORY_HAS_YELLOW
    {"yellow", "pokeyellow", 1, yellow_story},
#else
    {"yellow", "pokeyellow", 1, nullptr},
#endif
#ifdef GBSTORY_HAS_GOLD_SILVER
    {"gold_silver", "pokegold", 2, gold_silver_story},
#else
    {"gold_silver", "pokegold", 2, nullptr},
#endif
#ifdef GBSTORY_HAS_CRYSTAL
    {"crystal", "pokecrystal", 2, crystal_story},
#else
    {"crystal", "pokecrystal", 2, nullptr},
#endif
};

//  What is written, and of which generation.
struct Output{
    int generation;
    const char* header;
    const char* guide;
    const char* title;
};
const Output OUTPUTS[] = {
    {1, "GameBoyStory_RedBlueYellowData.h", "RBY-AUTOSTORY.md", "Red, Blue and Yellow"},
    {2, "GameBoyStory_GoldSilverCrystalData.h", "GSC-AUTOSTORY.md", "Gold, Silver and Crystal"},
};

class Games{
public:
    explicit Games(std::string pret) : m_pret(std::move(pret)){}

    const Game& game(const Title& title){
        std::unique_ptr<Game>& one = m_games[title.name];
        if (one == nullptr){
            const std::string checkout = m_pret + "/" + title.checkout;
            if (!file_exists(checkout + "/main.asm")){
                throw std::runtime_error("no checkout of pret/" + std::string(title.checkout) + " in " + m_pret);
            }
            one = title.generation == 1 ? read_gen1(checkout) : read_gen2(checkout);
        }
        return *one;
    }
    const Story& story(const Title& title){
        const std::map<std::string, Story>::const_iterator found = m_stories.find(title.name);
        if (found != m_stories.end()){
            return found->second;
        }
        if (title.story == nullptr){
            throw std::runtime_error("there is no story of " + std::string(title.name) + " yet");
        }
        Story story = title.story();
        finish_story(story);
        return m_stories.emplace(title.name, std::move(story)).first->second;
    }

private:
    const std::string m_pret;
    std::map<std::string, std::unique_ptr<Game>> m_games;
    std::map<std::string, Story> m_stories;
};

const Title& find_title(const std::string& name){
    for (const Title& title : TITLES){
        if (name == title.name){
            return title;
        }
    }
    throw std::runtime_error("no such game: " + name + " (red_blue, yellow, gold_silver, crystal)");
}

//  True: nothing is wrong.
bool check(Games& games, const std::vector<const Title*>& titles){
    size_t wrong = 0;
    for (const Title* const title : titles){
        const Story& story = games.story(*title);
        size_t steps = 0;
        for (const Segment& segment : story.segments){
            steps += segment.steps.size();
        }
        const std::vector<std::string> complaints = check_story(games.game(*title), story);
        for (const std::string& complaint : complaints){
            std::cout << title->name << ": " << complaint << "\n";
        }
        wrong += complaints.size();
        std::cout << title->name << ": " << story.chapters.size() << " chapters, " << story.segments.size() << " segments, " << steps
            << " steps; " << (complaints.empty() ? "nothing to complain about" : std::to_string(complaints.size()) + " complaints") << "\n";
    }
    return wrong == 0;
}

std::string with_crlf(const std::string& text){
    std::string ret;
    for (const char c : text){
        if (c == '\n'){
            ret += '\r';
        }
        ret += c;
    }
    return ret;
}
//  Of each file that belongs to the games: where it goes, and what is in it.
std::vector<std::pair<std::string, std::string>> outputs(Games& games, const std::vector<const Title*>& titles){
    std::vector<std::pair<std::string, std::string>> ret;
    for (const Output& output : OUTPUTS){
        if (std::none_of(titles.begin(), titles.end(), [&](const Title* title){ return title->generation == output.generation; })){
            continue;
        }
        //  Both stories of a family are in its file, also when only one was asked for.
        std::vector<Told> told;
        for (const Title& title : TITLES){
            if (title.generation == output.generation && title.story != nullptr){
                told.push_back(Told{&games.game(title), &games.story(title)});
            }
        }
        ret.emplace_back(
            std::string("SerialPrograms/Source/AIPlaysAll/GameBoyStory/") + output.header, with_crlf(data_header(output.header, told))
        );
        ret.emplace_back(std::string("docs/") + output.guide, with_crlf(guide(output.title, told)));
    }
    return ret;
}
int write(Games& games, const std::vector<const Title*>& titles, const std::string& root){
    if (!check(games, titles)){
        std::cout << "Nothing was written.\n";
        return 1;
    }
    for (const std::pair<std::string, std::string>& one : outputs(games, titles)){
        std::ofstream file(std::filesystem::path(root + "/" + one.first), std::ios::binary);
        file.write(one.second.data(), (std::streamsize)one.second.size());
        if (!file){
            throw std::runtime_error("cannot write " + root + "/" + one.first);
        }
        std::cout << "written: " << one.first << " (" << one.second.size() << " bytes)\n";
    }
    return 0;
}
int compare(Games& games, const std::vector<const Title*>& titles, const std::string& root){
    int ret = 0;
    for (const std::pair<std::string, std::string>& one : outputs(games, titles)){
        const bool same = file_exists(root + "/" + one.first) && read_file(root + "/" + one.first) == one.second;
        std::cout << one.first << (same ? ": as it is written" : ": DIFFERENT from what gb_storygen writes") << "\n";
        ret = same ? ret : 1;
    }
    return ret;
}

void list(Games& games, const Title& title){
    const Story& story = games.story(title);
    int chapter = -1;
    for (const Segment& segment : story.segments){
        if (segment.chapter != chapter){
            chapter = segment.chapter;
            const bool there = (size_t)chapter < story.chapters.size();
            std::cout << "\nChapter " << chapter << ": " << (there ? story.chapters[(size_t)chapter] : "?") << "\n";
        }
        std::cout << "\n  " << segment.id << ": " << segment.title << "\n";
        std::cout << "      done: " << condition_words(segment.condition) << "\n";
        std::cout << "      trains in " << segment.train_map << " (" << segment.train_x << ", " << segment.train_y << ")\n";
        size_t number = 0;
        for (const Step& step : segment.steps){
            const std::string who = for_whom(story, step);
            const std::string done = condition_words(step.condition);
            std::cout << "    " << ++number << ". " << step_words(step) << " [" << step.say << "]" << (who.empty() ? "" : " only " + who)
                << (done.empty() ? "" : " -> " + done) << "\n";
        }
    }
}

void draw(const Game& game, const std::string& name){
    const Map& map = game.map(name);
    std::cout << map.name << " (number " << map.number << "), " << map.width << " x " << map.height << "\n";
    std::vector<std::string> rows;
    for (int y = 0; y < map.height; y++){
        std::string row;
        for (int x = 0; x < map.width; x++){
            const Game::Floor floor = game.floor(name, x, y);
            row +=
                game.tree(name, x, y) ? 'T' : game.counter(name, x, y) ? '=' : floor == Game::Floor::LAND ? '.' :
                floor == Game::Floor::WILD ? '"' : floor == Game::Floor::WATER ? '~' : game.thing(name, x, y) ? '?' : '#';
        }
        rows.push_back(row);
    }
    const auto mark = [&](int x, int y, char sign){
        if (y >= 0 && y < (int)rows.size() && x >= 0 && x < (int)rows[(size_t)y].size()){
            rows[(size_t)y][(size_t)x] = sign;
        }
    };
    for (size_t c = 0; c < map.warps.size(); c++){
        mark(map.warps[c].x, map.warps[c].y, '>');
    }
    for (const Object& object : map.objects){
        mark(object.x, object.y, object.number < 10 ? (char)('0' + object.number) : (char)('a' + object.number - 10));
    }
    std::string tens = "     ";
    std::string ones = "     ";
    for (int x = 0; x < map.width; x++){
        tens += x % 10 == 0 ? (char)('0' + x / 10 % 10) : ' ';
        ones += (char)('0' + x % 10);
    }
    std::cout << tens << "\n" << ones << "\n";
    for (size_t y = 0; y < rows.size(); y++){
        const std::string number = std::to_string(y);
        std::cout << std::string(4 - std::min<size_t>(4, number.size()), ' ') << number << " " << rows[y] << "\n";
    }
    std::cout << "  . floor  \" wild Pokemon  ~ water  # wall  = counter  T small tree  ? sign or machine  > way out  1-9, a-z people and things\n";
    for (const Object& object : map.objects){
        std::cout << "  " << (object.number < 10 ? std::to_string(object.number) : std::string(1, (char)('a' + object.number - 10))) << " (" << object.number
            << ") at (" << object.x << ", " << object.y << ") " << object.name << ", " << object.script << (object.trainer ? ", trainer" : "")
            << (object.item.empty() ? "" : ", item " + object.item) << (object.flag.empty() ? "" : ", flag " + object.flag) << "\n";
    }
    for (const Warp& warp : map.warps){
        std::cout << "  > (" << warp.x << ", " << warp.y << ") to ";
        if (warp.to.empty()){
            std::cout << "where one came from\n";
        }else{
            std::cout << warp.to << " (" << warp.to_x << ", " << warp.to_y << ")\n";
        }
    }
    for (const std::string& next : map.neighbours){
        std::cout << "  beside it: " << next << "\n";
    }
    for (const std::string& next : game.leads_to(name)){
        std::cout << "  named by its scripts: " << next << "\n";
    }
    for (const std::string& hidden : game.hidden(name)){
        std::cout << "  hidden or a machine: " << hidden << "\n";
    }
    for (const std::string& edition : game.editions()){
        std::cout << "  wild (" << edition << "):";
        for (const Game::Wild& one : game.wild(name, edition)){
            std::cout << " " << one.species << " " << one.lowest << "-" << one.highest << " " << one.percent << "%,";
        }
        std::cout << "\n";
    }
}

void who(const Game& game, const std::string& name){
    //  An event, an item, a toggle, a badge, a species, a town: whatever has that name.
    const std::pair<const char*, Cond> kinds[] = {
        {"event", event(name)}, {"event, cleared", !event(name)}, {"gone", gone(name)}, {"there again", !gone(name)}, {"item", item(name)},
        {"badge", badge(name)}, {"species", species(name)}, {"town", town(name)},
    };
    bool known = false;
    for (const std::pair<const char*, Cond>& kind : kinds){
        int number = 0;
        try{
            number = condition_numbers(game, kind.second).a;
        }catch (const std::runtime_error&){
            continue;
        }
        if (game.generation() == 2 && kind.second.what == What::GONE){
            continue;
        }
        known = true;
        std::cout << kind.first << " " << name << " (number " << number << ")\n";
        for (const std::string& map : game.map_names()){
            if (kind.second.what == What::SPECIES){
                for (const std::string& edition : game.editions()){
                    for (const Game::Wild& one : game.wild(map, edition)){
                        if (one.species == name){
                            std::cout << "  " << map << " (" << edition << "): wild, level " << one.lowest << " to " << one.highest << ", " << one.percent << "%\n";
                        }
                    }
                }
                if (game.gives_pokemon(map, name)){
                    std::cout << "  " << map << ": in its scripts\n";
                }
                continue;
            }
            if (kind.second.is_not && !game.can_set(map, kind.second)){
                continue;
            }
            for (const std::string& where : game.where_set(map, kind.second)){
                if (where[0] != '('){
                    std::cout << "  " << map << ": " << where << "\n";
                }
            }
            if (kind.second.what == What::ITEM){
                for (const Object& object : game.map(map).objects){
                    if (game.clerk_sells(map, object, name)){
                        std::cout << "  " << map << ": sold by " << object.name << "\n";
                    }
                }
            }
        }
    }
    if (!known){
        throw std::runtime_error("nothing is called " + name);
    }
}

int usage(){
    std::cerr
        << "gb_storygen --pret FOLDER [--game red_blue|yellow|gold_silver|crystal ...] COMMAND\n"
        << "  check                 looks every step of the stories up in the games\n"
        << "  write REPOSITORY      writes the tables of the program and the guides\n"
        << "  compare REPOSITORY    exit code 1 when a file is not what would be written\n"
        << "  list GAME             the story in words\n"
        << "  map GAME MAP          a drawing of a map, with everything that is on it\n"
        << "  who GAME NAME         which maps set an event, give an item, have a species\n";
    return 2;
}

int run(int argc, char** argv){
    std::string pret;
    std::vector<const Title*> titles;
    std::vector<std::string> words;
    for (int c = 1; c < argc; c++){
        const std::string arg = argv[c];
        if (arg == "--pret" && c + 1 < argc){
            pret = argv[++c];
        }else if (arg == "--game" && c + 1 < argc){
            titles.push_back(&find_title(argv[++c]));
        }else{
            words.push_back(arg);
        }
    }
    if (pret.empty() || words.empty()){
        return usage();
    }
    if (titles.empty()){
        for (const Title& title : TITLES){
            if (title.story != nullptr){
                titles.push_back(&title);
            }
        }
    }
    Games games(pret);
    const std::string& command = words[0];
    if (command == "check" && words.size() == 1){
        return check(games, titles) ? 0 : 1;
    }
    if (command == "write" && words.size() == 2){
        return write(games, titles, words[1]);
    }
    if (command == "compare" && words.size() == 2){
        return compare(games, titles, words[1]);
    }
    if (command == "list" && words.size() == 2){
        list(games, find_title(words[1]));
        return 0;
    }
    if (command == "map" && words.size() >= 3){
        for (size_t c = 2; c < words.size(); c++){
            draw(games.game(find_title(words[1])), words[c]);
        }
        return 0;
    }
    if (command == "who" && words.size() >= 3){
        for (size_t c = 2; c < words.size(); c++){
            who(games.game(find_title(words[1])), words[c]);
        }
        return 0;
    }
    return usage();
}

}


int main(int argc, char** argv){
    try{
        return run(argc, argv);
    }catch (const std::exception& error){
        std::cerr << "gb_storygen: " << error.what() << "\n";
        return 1;
    }
}
