/*  Game Boy Story Generator: tries the model of Gold, Silver, Crystal
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *      gen2_check PRET [Gold|Silver|Crystal] [options]
 *
 *  Every part of the model is played by the program's own routines, read by its
 *  own memory readers. A line for each check; exit code 1 when one failed.
 *
 *  Options:
 *      --unknown       lists the commands, specials and machine code in the
 *                      scripts that the model does not know
 *      --only WORD     only the checks with this word in their name
 *      --seed N        other random numbers
 *      --trace         prints what the model says of every step
 *      --people        speaks to everybody and everything on every map and
 *                      lists where that does not come to an end
 *      --by-hand       reads orders from the input instead, a line each
 *                      (Model_Gen2_CheckParts.h has the list of them)
 *
 */

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <functional>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#include "../../../Source/AIPlaysAll/GameBoyStory/GameBoyStory_Side.h"
#include "Model_Gen2_CheckParts.h"
#include "Model_Gen2_Game.h"

using namespace PokemonAutomation::AIPlaysAll::GameBoyStory;
namespace ClaudePlays = PokemonAutomation::AIPlaysAll::ClaudePlays;
using GBStoryGen::Model;
using GBStoryGen::Gen2::Game;

namespace{


struct Arguments{
    std::string root;
    std::vector<std::string> editions;
    std::string only;
    uint32_t seed = 1;
    bool unknown = false;
    bool trace = false;
    bool by_hand = false;
    bool people = false;
};

std::string checkout_of(const std::string& root, const std::string& edition){
    return root + (edition == "Crystal" ? "/pokecrystal" : "/pokegold");
}


//  A model and the program's side of it.
struct Session{
    std::unique_ptr<Model> model;
    std::unique_ptr<GameSide> side;
    std::string said;
    bool strong = false;            //  The team is healed before every walk

    Session(const Arguments& arguments, const std::string& edition){
        model = GBStoryGen::make_gen2_model(checkout_of(arguments.root, edition), edition, arguments.seed);
        std::string problem;
        side = make_gold_silver_crystal_side(*model, *model, problem);
        if (!side){
            throw std::runtime_error("the program does not know this cartridge: " + problem);
        }
        if (arguments.trace){
            model->trace(&std::cout);
        }
    }
    void press(const std::string& button, int times = 1){
        for (int c = 0; c < times; c++){
            model->mash(button, std::chrono::milliseconds(100));
            model->wait(std::chrono::milliseconds(200));
        }
    }
    bool run(const std::string& tool, const Input& input = {}){
        const Did did = side->run(tool, input);
        said = did.text;
        return did.ok;
    }
    int number_of(const std::string& map) const{
        const auto* game = dynamic_cast<const GBStoryGen::Gen2::Game*>(model.get());
        return game == nullptr ? -1 : game->map_number(map);
    }
    int scene_of(const std::string& map) const{
        const auto* game = dynamic_cast<const GBStoryGen::Gen2::Game*>(model.get());
        return game == nullptr ? -1 : game->scene_at(map);
    }
    //  Fights until the battle is over. False: lost, or it did not end.
    bool win(const std::string& what = "win", const std::string& name = ""){
        for (int c = 0; c < 60; c++){
            side->look();
            if (side->battle() == 0){
                return true;
            }
            if (side->question() && !side->question().party && side->question().find("NO") >= 0){
                (void)side->choose({"NO"});
                side->look();
                if (side->question().find("YES") >= 0){
                    (void)side->choose({"YES"});
                }
                continue;
            }
            Input input{{"what", what}, {"stop_below", "0"}};
            if (!name.empty()){
                input.emplace_back("name", name);
            }
            const Did did = side->run("battle", input);
            said = did.text;
            if (!did.ok){
                return false;
            }
        }
        return false;
    }
    //  Reads what is on the screen to its end. False: a question or a battle waits.
    bool read(){
        for (int c = 0; c < 60; c++){
            side->look();
            if (side->battle() != 0){
                return false;
            }
            if (side->question()){
                //  (An egg that hatched on the way.)
                if (side->question().asked.find("nickname") == std::string::npos || !side->choose({"NO"}).ok){
                    return false;
                }
                continue;
            }
            if (side->free_to_walk()){
                return true;
            }
            const Did did = side->run("talk", {});
            said += "\n" + did.text;
            if (did.text.find("Something still runs") != std::string::npos && !side->in_game()){
                //  The Hall of Fame, and then the title screen.
                return true;
            }
        }
        return false;
    }
    //  To a map, or a place on it; fights on the way. False: did not come there.
    //  (into_scene: a scene that begins there may take the player on.)
    bool go(const std::string& map, int x = -1, int y = -1, bool into_scene = false){
        const int number = number_of(map);
        if (number < 0){
            said = "no such map: " + map;
            return false;
        }
        Input input{{"map_number", std::to_string(number)}, {"wild", "fight"}};
        if (x >= 0){
            input.emplace_back("x", std::to_string(x));
            input.emplace_back("y", std::to_string(y));
        }
        const int scene = scene_of(map);
        for (int c = 0; c < 40; c++){
            if (strong && side->battle() == 0){
                model->heal_team();
            }
            if (!run("walk_to", input)){
                //  (A battle of a scene can be about to begin.)
                side->look();
                if (!side->free_to_walk() && (read() || (side->battle() != 0 && win()))){
                    if (!side->in_game()){
                        return into_scene;
                    }
                    continue;
                }
                return false;
            }
            const std::string words = said;
            side->look();
            if (side->battle() != 0 && !win()){
                return false;
            }
            side->look();
            const Place place = side->place();
            if (place.map == number && (x < 0 || (place.x == x && place.y == y))){
                //  (A scene can begin right there.)
                (void)read();
                return side->battle() == 0 || win();
            }
            if (side->question() && !read()){
                said = words;
                return false;
            }
            if (into_scene && scene_of(map) != scene){
                (void)read();
                return side->battle() == 0 || win();
            }
        }
        return false;
    }
    //  A boulder, pushed one place after the other.
    bool push(const std::string& map, int x, int y, const std::string& way, int times){
        const int dx = way == "left" ? -1 : way == "right" ? 1 : 0;
        const int dy = way == "up" ? -1 : way == "down" ? 1 : 0;
        for (int c = 0; c < times; c++){
            if (!go(map, x + (c - 1) * dx, y + (c - 1) * dy) || !run("field_move", {{"move", "Strength"}, {"direction", way}})){
                return false;
            }
            side->look();
            if (side->battle() != 0){
                //  A wild Pokemon came first: once more.
                if (!win() || !read()){
                    return false;
                }
                c--;
            }
        }
        return true;
    }
    //  Speaks to who or what is there, and reads and fights on. False: a question
    //  waits, or nothing answered.
    bool talk(int x, int y, const std::vector<std::string>& answers = {}){
        side->look();
        const std::string map = std::to_string(side->place().map);
        return after({{"map_number", map}, {"x", std::to_string(x)}, {"y", std::to_string(y)}, {"wild", "fight"}}, answers);
    }
    bool talk_to(int person, const std::vector<std::string>& answers = {}){
        side->look();
        const std::string map = std::to_string(side->place().map);
        return after({{"map_number", map}, {"person_number", std::to_string(person)}, {"wild", "fight"}}, answers);
    }
    bool after(const Input& input, const std::vector<std::string>& answers){
        bool spoke = false;
        bool fought = false;
        std::string all;
        for (int c = 0; c < 80 && !spoke; c++){
            const Did did = side->run("talk", input);
            all += did.text + "\n";
            said = all;
            if (!did.ok){
                //  (Who lost may have gone away.)
                return fought && answers.empty();
            }
            //  (A battle that came before the first step of the way.)
            spoke =
                did.text.find("Stopped at") == std::string::npos && did.text.find("Call it again") == std::string::npos &&
                did.text.compare(0, 18, "A battle has begun") != 0;
            side->look();
            while (side->battle() != 0){
                fought = true;
                if (!win()){
                    return false;
                }
                if (!spoke){
                    //  What is said after it belongs to the one who came in between.
                    (void)read();
                }
                side->look();
            }
        }
        size_t next = 0;
        for (int c = 0; c < 40; c++){
            said.clear();
            const bool done = read();
            all += said;
            said = all;
            side->look();
            if (side->battle() != 0){
                if (!win()){
                    return false;
                }
                all += said;
            }else if (done){
                return next == answers.size();
            }else if (next < answers.size()){
                const Did did = side->choose({answers[next++]});
                all += did.text + "\n";
                if (!did.ok){
                    said = all;
                    return false;
                }
            }else{
                return false;
            }
        }
        return false;
    }
};


//  One order in words (Model_Gen2_CheckParts.h has the list).
class Orders{
public:
    Orders(Session& session): m_session(session){}

    //  "result": what came of it. False: it did not go as it should.
    bool carry_out(const std::string& line, std::string& result);

private:
    bool go_or_talk(const std::string& order, std::istringstream& words, std::string& result);
    bool set_up(const std::string& order, std::istringstream& words, std::string& result);
    bool look_at(const std::string& order, const std::string& rest, std::string& result);
    bool walk_in_grass(const std::string& map, int x, int y, int rounds, std::string& result);
    Game& game(){ return dynamic_cast<Game&>(*m_session.model); }
    static std::string spaces(std::string word){
        std::replace(word.begin(), word.end(), '_', ' ');
        return word;
    }

private:
    Session& m_session;
};

//  To and fro until a wild Pokemon comes.
bool Orders::walk_in_grass(const std::string& map, int x, int y, int rounds, std::string& result){
    GameSide& side = *m_session.side;
    if (!m_session.go(map, x, y)){
        result = m_session.said;
        return false;
    }
    int other_x = 0, other_y = 0;
    const int number = m_session.number_of(map);
    if (!side.beside((uint16_t)number, x, y, other_x, other_y)){
        result = "no place beside it where wild Pokemon come";
        return false;
    }
    for (int c = 0; c < rounds; c++){
        for (const bool there : {true, false}){
            const Did did = side.run("walk_to", {
                {"map_number", std::to_string(number)}, {"x", std::to_string(there ? other_x : x)}, {"y", std::to_string(there ? other_y : y)}, {"wild", "stop"},
            });
            side.look();
            if (side.battle() != 0){
                result = "a battle after " + std::to_string(c + 1) + " rounds";
                return true;
            }
            if (!did.ok){
                result = did.text;
                return false;
            }
        }
    }
    result = "no battle";
    return false;
}

bool Orders::go_or_talk(const std::string& order, std::istringstream& words, std::string& result){
    std::string name;
    int x = -1, y = -1;
    bool good = false;
    if (order == "go" || order == "scene"){
        words >> name >> x >> y;
        good = m_session.go(name, x, x < 0 ? -1 : y, order == "scene");
    }else if (order == "push"){
        std::string way;
        int times = 1;
        words >> name >> x >> y >> way >> times;
        good = m_session.push(name, x, y, way, times);
    }else if (order == "wild" || order == "quiet"){
        words >> name >> x >> y;
        const bool met = walk_in_grass(name, x, y, order == "wild" ? 200 : 25, result);
        return met == (order == "wild");
    }else{
        words >> x;
        if (order == "talk"){
            words >> y;
        }
        std::vector<std::string> answers;
        while (words >> name){
            answers.push_back(spaces(name));
        }
        good = order == "talk" ? m_session.talk(x, y, answers) : m_session.talk_to(x, answers);
    }
    result = m_session.said;
    return good;
}

bool Orders::set_up(const std::string& order, std::istringstream& words, std::string& result){
    Model& model = *m_session.model;
    std::string name;
    int x = 0, y = 0;
    if (order == "put"){
        words >> name >> x >> y;
        const bool good = model.put_player(name, x, y);
        result = good ? "" : "no such map";
        model.wait(std::chrono::milliseconds(1500));
        m_session.side->look();
        return good;
    }
    if (order == "event" || order == "noevent"){
        words >> name;
        const bool good = model.set_event(name, order == "event");
        result = good ? "" : "no such event";
        return good;
    }
    if (order == "item" || order == "mon"){
        words >> name >> x;
        const bool good = order == "item" ? model.give_item(name, x) : model.give_pokemon(name, x);
        result = good ? "" : "no such name, or no room";
        return good;
    }
    words >> x;
    if (order == "badge"){
        return model.set_badge(x, true);
    }
    if (order == "money"){
        model.give_money(x);
    }else{
        game().turn_clock(x);
    }
    return true;
}

bool Orders::look_at(const std::string& order, const std::string& rest, std::string& result){
    if (order == "is" || order == "isnot"){
        const int now = game().event_at(rest);
        result = now < 0 ? "no such event" : now == 1 ? "it is" : "it is not";
        return now == (order == "is" ? 1 : 0);
    }
    if (order == "said"){
        result = m_session.said;
        return m_session.said.find(rest) != std::string::npos;
    }
    result = m_session.model->describe();
    return (result.find(rest) != std::string::npos) == (order == "shows");
}

bool Orders::carry_out(const std::string& line, std::string& result){
    result.clear();
    Session& session = m_session;
    std::istringstream words(line);
    std::string order;
    words >> order;
    const std::string rest = line.substr(std::min(line.size(), order.size() + 1));
    const auto did = [&](const Did& one){
        session.said = one.text;
        result = one.text;
        return one.ok;
    };
    if (order.empty() || order[0] == '#'){
        return true;
    }
    if (order == "fails"){
        const bool good = carry_out(rest, result);
        session.side->look();
        return !good;
    }
    if (order == "meets"){
        //  Up to the battle, that waits then.
        std::istringstream more(rest);
        std::string what;
        int x = 0, y = 0;
        more >> what >> x >> y;
        Input input{{"map_number", std::to_string(session.side->place().map)}, {"wild", "run"}};
        if (what == "person"){
            input.emplace_back("person_number", std::to_string(x));
        }else{
            input.emplace_back("x", std::to_string(x));
            input.emplace_back("y", std::to_string(y));
        }
        (void)did(session.side->run("talk", input));
        (void)session.read();
        return session.side->battle() != 0;
    }
    if (order == "asks"){
        //  Something on the way asks: the order may stop at the question.
        std::string words_of_it;
        (void)carry_out(rest, words_of_it);
        result = words_of_it;
        session.side->look();
        return (bool)session.side->question();
    }
    if (order == "go" || order == "scene" || order == "push" || order == "wild" || order == "quiet" || order == "talk" || order == "person"){
        return go_or_talk(order, words, result);
    }
    if (order == "put" || order == "event" || order == "noevent" || order == "item" || order == "mon" || order == "badge" || order == "money" || order == "clock"){
        return set_up(order, words, result);
    }
    if (order == "is" || order == "isnot" || order == "said" || order == "shows" || order == "lacks"){
        return look_at(order, rest, result);
    }
    if (order == "new"){
        return did(session.side->new_game());
    }
    if (order == "options"){
        return did(session.side->set_options());
    }
    if (order == "save"){
        return did(session.side->save());
    }
    if (order == "load"){
        return did(session.side->load_save());
    }
    if (order == "reset"){
        session.model->reset();
        return true;
    }
    if (order == "press"){
        std::string button;
        int times = 1;
        words >> button >> times;
        session.press(button, std::max(1, times));
        return true;
    }
    if (order == "hold"){
        std::string button;
        int milliseconds = 100;
        words >> button >> milliseconds;
        ClaudePlays::PadInput input;
        input.buttons.push_back(button);
        session.model->hold(input, std::chrono::milliseconds(milliseconds));
        return true;
    }
    if (order == "wait"){
        int seconds = 0;
        words >> seconds;
        session.model->wait(std::chrono::seconds(seconds));
        return true;
    }
    if (order == "trace"){
        session.model->trace(&std::cout);
        return true;
    }
    if (order == "plan"){
        result = game().plan();
        return true;
    }
    if (order == "show"){
        result = session.model->describe();
        return true;
    }
    if (order == "strong"){
        session.strong = rest != "no";
        return true;
    }
    if (order == "read"){
        const bool done = session.read();
        result = session.said;
        return done;
    }
    if (order == "win" || order == "lose" || order == "catch" || order == "flee"){
        const bool over = session.win(order == "catch" ? "catch" : order == "flee" ? "run" : "win", order == "catch" ? spaces(rest) : "");
        result = session.said;
        return over && session.read();
    }
    if (order == "heal"){
        for (int c = 0; c < 40; c++){
            const bool good = did(session.side->run("heal", {{"wild", "fight"}}));
            session.side->look();
            if (session.side->battle() != 0){
                if (!session.win() || !session.read()){
                    return false;
                }
            }else if (!good || (result.find("Stopped at") == std::string::npos && result.find("Call it again") == std::string::npos)){
                return good;
            }
        }
        return false;
    }
    if (order == "choose"){
        std::vector<std::string> list(1);
        for (const char letter : rest){
            if (letter == '|'){
                list.emplace_back();
            }else{
                list.back() += letter;
            }
        }
        if (!did(session.side->choose(list))){
            return false;
        }
        const bool read_to_the_end = session.read();
        session.side->look();
        return read_to_the_end || session.side->battle() != 0 || (bool)session.side->question();
    }
    if (order == "run"){
        std::string name, one;
        words >> name;
        Input input;
        while (words >> one){
            const size_t sign = one.find('=');
            input.emplace_back(one.substr(0, sign), sign == std::string::npos ? "" : spaces(one.substr(sign + 1)));
        }
        return did(session.side->run(name, input));
    }
    result = "no such order";
    return false;
}


void by_hand(Session& session){
    Orders orders(session);
    std::string line;
    bool strict = false;
    while (std::getline(std::cin, line)){
        if (line.empty() || line[0] == '#'){
            continue;
        }
        if (line == "strict"){
            strict = true;
            continue;
        }
        const uint64_t before = session.model->frames();
        const auto start = std::chrono::steady_clock::now();
        std::string result;
        const bool good = orders.carry_out(line, result);
        const uint64_t frames = session.model->frames() - before;
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::cout << "> " << line << "\n" << (good ? "ok: " : "FAILED: ") << result << "\n(" << frames << " frames, " << (int)(1000 * seconds) << " ms)\n";
        if (strict && !good){
            std::cout << session.model->describe() << "\n";
            return;
        }
    }
}


//  One part: every order has to go well. The first one that does not is said.
bool carry_out_all(Session& session, const std::string& name, const std::string& list){
    Orders orders(session);
    std::istringstream lines(list);
    std::string line;
    const uint64_t before = session.model->frames();
    while (std::getline(lines, line, ';')){
        line.erase(0, line.find_first_not_of(' '));
        std::string result;
        if (!orders.carry_out(line, result)){
            std::cout << "FAILED  " << name << ": \"" << line << "\": " << result << "\n" << session.model->describe() << std::endl;
            return false;
        }
    }
    std::cout << "ok      " << name << " (" << session.model->frames() - before << " frames)" << std::endl;
    return true;
}

//  Every map of the game: the player is put on it, and the program has to say the
//  same map and place as the model.
bool enter_all_maps(Session& session, const GBStoryGen::Gen2::Data& data, const std::string& name){
    int maps = 0;
    std::string wrong;
    const std::string first = session.model->keep();
    for (const GBStoryGen::Gen2::Map& map : data.maps){
        if (map.warps.empty()){
            continue;
        }
        (void)session.model->go_on_from(first);
        const int x = map.warps[0].x;
        const int y = map.warps[0].y;
        if (!session.model->put_player(map.constant, x, y)){
            wrong += " " + map.constant;
            continue;
        }
        session.side->look();
        const Place place = session.side->place();
        if (place.map != (map.group << 8 | map.number) || place.x != x || place.y != y){
            wrong += " " + map.constant + " (" + place.words + ")";
        }
        maps++;
        session.model->wait(std::chrono::milliseconds(1500));
        session.side->look();
        if (!session.side->in_game() || session.model->describe().empty()){
            wrong += " " + map.constant + " (after it)";
        }
    }
    std::cout << (wrong.empty() ? "ok      " : "FAILED  ") << name << (wrong.empty() ? " (" + std::to_string(maps) + " maps)" : ":" + wrong) << std::endl;
    return wrong.empty();
}

//  Speaks to everybody and everything on every map, says NO to every question,
//  and lists where it did not come to an end. (A look for faults, not a check:
//  some of these scripts wait for something of the story.)
void speak_to_all(Session& session, const GBStoryGen::Gen2::Data& data){
    Orders orders(session);
    std::string result;
    for (const char* const order : {"new", "options", "mon MEW 100", "mon MEW 100", "put ROUTE_31 14 8", "asks go ROUTE_31 20 8", "choose NO"}){
        if (!orders.carry_out(order, result)){
            std::cout << "FAILED  the beginning: " << result << std::endl;
            return;
        }
    }
    const std::string first = session.model->keep();
    int spoken = 0, away = 0;
    for (const GBStoryGen::Gen2::Map& map : data.maps){
        std::vector<std::pair<int, int>> things;
        for (const GBStoryGen::Gen2::ObjectEvent& one : map.objects){
            things.emplace_back(one.x, one.y);
        }
        for (const GBStoryGen::Gen2::BgEvent& one : map.signs){
            things.emplace_back(one.x, one.y);
        }
        for (const std::pair<int, int>& thing : things){
            bool done = false;
            for (const std::pair<int, int>& from : {std::pair<int, int>{0, 1}, {1, 0}, {-1, 0}, {0, -1}, {0, 2}}){
                (void)session.model->go_on_from(first);
                if (!session.model->put_player(map.constant, thing.first + from.first, thing.second + from.second)){
                    continue;
                }
                session.model->wait(std::chrono::milliseconds(700));
                (void)session.read();
                session.side->look();
                const std::string number = std::to_string(session.number_of(map.constant));
                const Did did = session.side->run("talk", {{"map_number", number}, {"x", std::to_string(thing.first)}, {"y", std::to_string(thing.second)}, {"wild", "run"}});
                if (!did.ok){
                    continue;
                }
                done = true;
                spoken++;
                bool over = false;
                for (int c = 0; c < 30 && !over; c++){
                    session.said.clear();
                    over = session.read();
                    session.side->look();
                    if (session.side->battle() != 0){
                        over = !session.win() && session.side->battle() == 0;
                    }else if (session.side->question()){
                        if (!session.side->choose({"NO", "CANCEL", "QUIT"}).ok){
                            session.press("B");
                        }
                    }
                }
                if (!over){
                    std::cout << "does not end: " << map.constant << " (" << thing.first << ", " << thing.second << "): " << did.text.substr(0, 200) << "\n"
                        << session.model->describe() << std::endl;
                }
                break;
            }
            away += done ? 0 : 1;
        }
    }
    std::cout << spoken << " spoken to, " << away << " not reached or without an answer" << std::endl;
}

//  All parts of one edition. The number of those that failed.
int check(const Arguments& arguments, const std::string& edition){
    int failed = 0;
    const auto wanted = [&](const std::string& name){ return arguments.only.empty() || name.find(arguments.only) != std::string::npos; };
    const auto start = std::chrono::steady_clock::now();
    uint64_t frames = 0;

    //  Single places, each from the same first minute of a game.
    {
        Session session(arguments, edition);
        bool begun = false;
        std::string first;
        for (const GBStoryGen::Gen2::Part& part : GBStoryGen::Gen2::places()){
            const std::string name = edition + ": " + part.name;
            if (!part.is_of(edition) || (begun && !wanted(name))){
                continue;
            }
            if (begun){
                (void)session.model->go_on_from(first);
                session.side->look();
                session.strong = false;
            }
            const bool good = carry_out_all(session, name, part.orders);
            failed += good ? 0 : 1;
            if (!begun){
                if (!good){
                    return failed;
                }
                begun = true;
                first = session.model->keep();
            }
        }
        if (wanted(edition + ": every map")){
            (void)session.model->go_on_from(first);
            const GBStoryGen::Gen2::Data data(checkout_of(arguments.root, edition), edition);
            failed += enter_all_maps(session, data, edition + ": every map can be entered") ? 0 : 1;
        }
        frames += session.model->frames();
    }

    //  The whole game in one go. A part that fails ends it: the next ones need it.
    if (wanted(edition + ": whole game")){
        Session session(arguments, edition);
        int left = 0;
        for (const GBStoryGen::Gen2::Part& part : GBStoryGen::Gen2::whole_game()){
            if (!part.is_of(edition)){
                continue;
            }
            const std::string name = edition + ": whole game: " + part.name;
            if (left > 0){
                std::cout << "FAILED  " << name << ": not tried, a part before it failed" << std::endl;
                left++;
            }else if (!carry_out_all(session, name, part.orders)){
                left++;
            }
        }
        failed += left;
        frames += session.model->frames();
    }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::cout << edition << ": " << failed << " failed; " << frames << " frames in " << (int)(1000 * seconds) << " ms" << std::endl;
    return failed;
}


}


int main(int count, char** words){
    Arguments arguments;
    for (int c = 1; c < count; c++){
        const std::string word = words[c];
        const auto next = [&]{ return c + 1 < count ? std::string(words[++c]) : std::string(); };
        if (word == "--unknown"){
            arguments.unknown = true;
        }else if (word == "--only"){
            arguments.only = next();
        }else if (word == "--seed"){
            arguments.seed = (uint32_t)std::strtoul(next().c_str(), nullptr, 10);
        }else if (word == "--trace"){
            arguments.trace = true;
        }else if (word == "--people"){
            arguments.people = true;
        }else if (word == "--by-hand"){
            arguments.by_hand = true;
        }else if (arguments.root.empty()){
            arguments.root = word;
        }else{
            arguments.editions.push_back(word);
        }
    }
    if (arguments.root.empty()){
        std::cout << "gen2_check PRET [Gold|Silver|Crystal] [--unknown] [--only WORD] [--seed N] [--trace] [--by-hand] [--people]\n";
        return 2;
    }
    if (arguments.editions.empty()){
        arguments.editions = {"Crystal", "Gold", "Silver"};
    }
    int failed = 0;
    try{
        for (const std::string& edition : arguments.editions){
            if (arguments.unknown){
                const GBStoryGen::Gen2::Data data(checkout_of(arguments.root, edition), edition);
                std::cout << edition << ": not known to the model\n";
                for (const std::string& line : GBStoryGen::Gen2::Game::unknown(data)){
                    std::cout << "    " << line << "\n";
                }
                continue;
            }
            if (arguments.by_hand){
                Session session(arguments, edition);
                by_hand(session);
                continue;
            }
            if (arguments.people){
                Session session(arguments, edition);
                speak_to_all(session, GBStoryGen::Gen2::Data(checkout_of(arguments.root, edition), edition));
                continue;
            }
            failed += check(arguments, edition);
        }
    }catch (const std::exception& error){
        std::cout << "FAILED: " << error.what() << "\n";
        return 1;
    }
    return failed == 0 ? 0 : 1;
}
