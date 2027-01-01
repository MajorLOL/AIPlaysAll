/*  Game Boy Story Generator: plays a story on a model of the game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *      gb_play PRET EDITION [options]
 *
 *  The program's own engine and routines (Source/AIPlaysAll/GameBoyStory/ and
 *  ClaudePlays/GameBoy/) play the generated story on Model.h, much faster than
 *  the game. README.md says how to build it.
 *
 *  Options:
 *      --starter NAME      BULBASAUR, CHARMANDER, ... (the first one of the story)
 *      --from SEGMENT      begins there; from the state of --load, or else from the
 *                          one that --keep has of the segment before it
 *      --to SEGMENT        ends after this one
 *      --seed N            other random numbers, of the game and of the engine
 *      --do "TOOL KEY=VALUE ..."  only calls this routine from the state of --load
 *                          and says what it answers; more than one is allowed
 *      --keep FOLDER       writes the state after each segment there
 *      --load FILE         begins with such a state
 *      --trace FILE        writes everything that the model says there
 *      --hours N           stops after so many hours of the game (80)
 *      --retries N         resets for one segment (3)
 *      --battles N         lost battles in one segment (10)
 *      --extra N           extra levels
 *      --routines          also prints what every routine said
 *      --set WHAT          changes the game before it begins, for trying out one
 *                          part: event=NAME, badge=N, item=NAME:COUNT,
 *                          pokemon=NAME:LEVEL, money=N, at=MAP:X:Y
 *
 *  Exit code: 0: played to its end; 1: it ended before that; 2: it could not
 *  begin.
 *
 */

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include "AIPlaysAll/GameBoyStory/GameBoyStory_Engine.h"
#include "AIPlaysAll/GameBoyStory/GameBoyStory_Side.h"
#include "AIPlaysAll/GameBoyStory/GameBoyStory_RedBlueYellowData.h"
#include "AIPlaysAll/GameBoyStory/GameBoyStory_GoldSilverCrystalData.h"
#include "Model.h"

using namespace PokemonAutomation;
using namespace PokemonAutomation::AIPlaysAll;
using namespace PokemonAutomation::AIPlaysAll::GameBoyStory;

namespace{


struct Title{
    const char* edition;
    const char* checkout;
    int generation;
    const StoryScript* story;
};
const Title TITLES[] = {
    {"Red",     "pokered",      1, &RED_BLUE_STORY},
    {"Blue",    "pokered",      1, &RED_BLUE_STORY},
    {"Yellow",  "pokeyellow",   1, &YELLOW_STORY},
    {"Gold",    "pokegold",     2, &GOLD_SILVER_STORY},
    {"Silver",  "pokegold",     2, &GOLD_SILVER_STORY},
    {"Crystal", "pokecrystal",  2, &CRYSTAL_STORY},
};

struct Wrong{ std::string what; };
struct OutOfTime{};

struct Arguments{
    std::string pret;
    const Title* title = nullptr;
    int starter = 0;
    int from = -1;
    int to = -1;
    uint32_t seed = 1;
    std::string keep;
    std::string load;
    std::string trace;
    double hours = 80;
    int retries = 3;
    int battles = 10;
    int extra = 0;
    bool routines = false;
    std::vector<std::string> set;
    std::vector<std::string> calls;
};

int segment_number(const StoryScript& story, const std::string& id){
    for (size_t c = 0; c < story.segment_count; c++){
        const std::string one = story.segments[c].id;
        if (one == id || one.compare(0, id.size(), id) == 0){
            return (int)c;
        }
    }
    throw Wrong{"There is no segment " + id + "."};
}

Arguments read_arguments(int argc, char** argv){
    Arguments ret;
    if (argc < 3){
        throw Wrong{"gb_play PRET EDITION [--starter NAME] [--from SEGMENT] [--to SEGMENT] [--seed N] [--keep FOLDER] [--load FILE] "
            "[--trace FILE] [--hours N] [--retries N] [--battles N] [--extra N] [--routines] [--set WHAT ...] "
            "[--do \"TOOL KEY=VALUE ...\" ...]"};
    }
    ret.pret = argv[1];
    for (const Title& title : TITLES){
        if (std::string(title.edition) == argv[2]){
            ret.title = &title;
        }
    }
    if (ret.title == nullptr){
        throw Wrong{"The edition is Red, Blue, Yellow, Gold, Silver or Crystal."};
    }
    const StoryScript& story = *ret.title->story;
    for (int c = 3; c < argc; c++){
        const std::string name = argv[c];
        if (name == "--routines"){
            ret.routines = true;
            continue;
        }
        if (c + 1 >= argc){
            throw Wrong{name + " needs a value."};
        }
        const std::string value = argv[++c];
        if (name == "--starter"){
            ret.starter = -1;
            for (size_t s = 0; s < story.starter_count; s++){
                if (value == story.starters[s]){
                    ret.starter = (int)s;
                }
            }
            if (ret.starter < 0){
                throw Wrong{"There is no starter " + value + "."};
            }
        }else if (name == "--from"){
            ret.from = segment_number(story, value);
        }else if (name == "--to"){
            ret.to = segment_number(story, value);
        }else if (name == "--seed"){
            ret.seed = (uint32_t)std::strtoul(value.c_str(), nullptr, 10);
        }else if (name == "--keep"){
            ret.keep = value;
        }else if (name == "--load"){
            ret.load = value;
        }else if (name == "--trace"){
            ret.trace = value;
        }else if (name == "--hours"){
            ret.hours = std::atof(value.c_str());
        }else if (name == "--retries"){
            ret.retries = std::atoi(value.c_str());
        }else if (name == "--battles"){
            ret.battles = std::atoi(value.c_str());
        }else if (name == "--extra"){
            ret.extra = std::atoi(value.c_str());
        }else if (name == "--set"){
            ret.set.push_back(value);
        }else if (name == "--do"){
            ret.calls.push_back(value);
        }else{
            throw Wrong{"What is " + name + "?"};
        }
    }
    return ret;
}


//  The model, until its time is over.
class Clock final : public StoryConsole{
public:
    Clock(StoryConsole& console, double hours)
        : m_console(console)
        , m_end((uint64_t)(hours * 3600 * 59.7275))
    {}
    virtual const ClaudePlays::PadLayout& layout() const override{ return m_console.layout(); }
    virtual void hold(const ClaudePlays::PadInput& input, std::chrono::milliseconds duration) override{
        m_console.hold(input, duration);
        look();
    }
    virtual void mash(const std::string& button, std::chrono::milliseconds duration) override{
        m_console.mash(button, duration);
        look();
    }
    virtual void wait(std::chrono::milliseconds duration) override{
        m_console.wait(duration);
        look();
    }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{ return m_console.screen(use); }
    virtual std::string read_text(const ImageViewRGB32& picture) override{ return m_console.read_text(picture); }
    virtual void reset() override{ m_console.reset(); }
    virtual uint64_t frames() const override{ return m_console.frames(); }

private:
    StoryConsole& m_console;
    uint64_t m_end;
    void look() const{
        if (m_console.frames() > m_end){
            throw OutOfTime();
        }
    }
};


class Printer : public EngineListener{
public:
    Printer(const Arguments& arguments, GBStoryGen::Model& model, GameSide& side)
        : m_arguments(arguments)
        , m_story(*arguments.title->story)
        , m_model(model)
        , m_side(side)
    {}
    const Engine* engine = nullptr;

    int battles = 0;
    int losses = 0;
    int resets = 0;

    virtual void log(const std::string& text, Tone tone) override{
        line(tone == Tone::BAD ? "   ! " : "     ", text);
    }
    virtual void routine(const std::string& text) override{
        if (m_arguments.routines){
            line("       . ", text);
        }
    }
    virtual void segment(size_t index, size_t badges) override{
        line("", "=== " + segment_words(m_story.segments[index]) + ", " + std::to_string(badges) + " badges");
    }
    virtual void segment_done(size_t index, uint64_t frames) override{
        line("", "=== done in " + game_time(frames) + ": " + m_story.segments[index].id);
        if (!m_arguments.keep.empty()){
            const std::string file = state_file(m_arguments, index);
            std::ofstream(file, std::ios::binary) << m_model.keep();
        }
    }
    virtual void step(size_t number, size_t count, const std::string& doing) override{
        line("  ", std::to_string(number) + "/" + std::to_string(count) + " " + doing);
    }
    virtual void badge(size_t badges) override{ line("     ", "Badge number " + std::to_string(badges)); }
    virtual void battle(bool) override{ battles++; }
    virtual void lost(const std::string&, int) override{
        losses++;
    }
    virtual void failed(size_t index, size_t number, const std::string& why) override{
        report(index, number, why);
    }
    virtual void reset(int, bool) override{ resets++; }

    void report(size_t index, size_t number, const std::string& why){
        std::cout << "--------------------------------------------------------------------------------\n";
        std::cout << "FAILED in " << segment_words(m_story.segments[index]) << ", step " << number << "\n" << why << "\n";
        if (number > 0){
            const Step& one = m_story.steps[m_story.segments[index].first_step + number - 1];
            std::cout << "The step: " << step_words(m_side, one) << " [type " << (int)one.type << ", map " << one.map << " ("
                << (one.map == NO_MAP ? std::string() : m_side.map_name(one.map)) << ") " << one.x << ", " << one.y << ", person "
                << (int)one.person << ", a " << one.a << ", b " << one.b << ", \"" << (one.text == nullptr ? "" : one.text) << "\"]\n";
        }
        if (engine != nullptr){
            std::cout << "The last routines:\n";
            for (const std::string& text : engine->last()){
                std::cout << "  " << text << "\n";
            }
        }
        std::cout << m_model.describe() << "\n";
        std::cout << "--------------------------------------------------------------------------------" << std::endl;
    }

    static std::string state_file(const Arguments& arguments, size_t index){
        const StoryScript& story = *arguments.title->story;
        return arguments.keep + "/" + arguments.title->edition + "-" + story.starters[arguments.starter] + "-" + story.segments[index].id + ".state";
    }

private:
    const Arguments& m_arguments;
    const StoryScript& m_story;
    GBStoryGen::Model& m_model;
    GameSide& m_side;

    void line(const std::string& before, const std::string& text){
        std::string team;
        for (const Mate& mate : m_side.team()){
            team += (team.empty() ? "" : " ") + std::to_string(mate.level);
        }
        std::cout << "[" << game_time(m_model.frames()) << " | L" << (team.empty() ? "-" : team) << "] " << before << text << std::endl;
    }
};


void set_up(GBStoryGen::Model& model, const std::string& what){
    const size_t is = what.find('=');
    const std::string name = what.substr(0, is);
    std::vector<std::string> values;
    std::string rest = is == std::string::npos ? "" : what.substr(is + 1);
    while (true){
        const size_t at = rest.find(':');
        values.push_back(rest.substr(0, at));
        if (at == std::string::npos){
            break;
        }
        rest = rest.substr(at + 1);
    }
    values.resize(3);
    const auto number = [&](size_t index){ return std::atoi(values[index].c_str()); };
    bool ok = false;
    if (name == "event"){
        ok = model.set_event(values[0], true);
    }else if (name == "badge"){
        ok = model.set_badge(number(0), true);
    }else if (name == "item"){
        ok = model.give_item(values[0], values[1].empty() ? 1 : number(1));
    }else if (name == "pokemon"){
        ok = model.give_pokemon(values[0], number(1));
    }else if (name == "money"){
        model.give_money(number(0));
        ok = true;
    }else if (name == "at"){
        ok = model.put_player(values[0], number(1), number(2));
    }
    if (!ok){
        throw Wrong{"--set " + what + " did not work."};
    }
}


int run(const Arguments& arguments){
    const Title& title = *arguments.title;
    const std::string checkout = arguments.pret + "/" + title.checkout;
    const std::unique_ptr<GBStoryGen::Model> model = title.generation == 1
        ? GBStoryGen::make_gen1_model(checkout, title.edition, arguments.seed)
        : GBStoryGen::make_gen2_model(checkout, title.edition, arguments.seed);
    if (model == nullptr){
        throw Wrong{"There is no model of this game with " + checkout + "."};
    }
    std::ofstream trace;
    if (!arguments.trace.empty()){
        trace.open(arguments.trace);
        trace << std::unitbuf;
        model->trace(&trace);
    }

    std::string load = arguments.load;
    if (load.empty() && arguments.from > 0 && !arguments.keep.empty()){
        load = Printer::state_file(arguments, (size_t)arguments.from - 1);
    }
    if (!arguments.keep.empty()){
        std::filesystem::create_directories(arguments.keep);
    }
    if (!load.empty()){
        std::ifstream file(load, std::ios::binary);
        const std::string state((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        if (state.empty() || !model->go_on_from(state)){
            throw Wrong{"The state could not be read: " + load};
        }
    }

    Clock console(*model, arguments.hours + (double)model->frames() / 59.7275 / 3600);
    std::string problem;
    const std::unique_ptr<GameSide> side = title.generation == 1
        ? make_red_blue_yellow_side(console, *model, problem)
        : make_gold_silver_crystal_side(console, *model, problem);
    if (side == nullptr){
        throw Wrong{"The program does not know this game: " + problem};
    }

    EngineOptions options;
    options.starter = arguments.starter;
    options.new_game = load.empty() && arguments.set.empty();
    options.start = arguments.from;
    options.end = arguments.to;
    options.retries = arguments.retries;
    options.battle_tries = arguments.battles;
    options.extra_levels = arguments.extra;
    options.seed = arguments.seed;

    //  Only some routines from this state, to see what each of them says.
    if (!arguments.calls.empty()){
        for (const std::string& call : arguments.calls){
            std::istringstream words(call);
            std::string tool;
            std::string word;
            words >> tool;
            Input input;
            while (words >> word){
                const size_t equal = word.find('=');
                std::string value = equal == std::string::npos ? "" : word.substr(equal + 1);
                std::replace(value.begin(), value.end(), '_', ' ');
                input.emplace_back(word.substr(0, equal), value);
            }
            side->look();
            const Did did = side->run(tool, input);
            std::cout << call << ": " << (did.ok ? "" : "(failed) ") << did.text << std::endl;
        }
        std::cout << model->describe() << std::endl;
        return 0;
    }

    Printer printer(arguments, *model, *side);
    const auto begun = std::chrono::steady_clock::now();
    StoryEnd end;
    try{
        if (!arguments.set.empty()){
            if (load.empty()){
                const Did did = side->new_game();
                if (!did.ok){
                    throw Wrong{"The new game did not begin: " + did.text};
                }
            }
            for (const std::string& what : arguments.set){
                set_up(*model, what);
            }
            side->look();
            side->save();
        }
        Engine engine(*title.story, *side, console, options, printer);
        printer.engine = &engine;
        try{
            end = engine.run();
        }catch (const OutOfTime&){
            end.why = "The time is over.";
            printer.report(0, 0, "The time is over (--hours).");
        }
        printer.engine = nullptr;
    }catch (const OutOfTime&){
        throw Wrong{"The time is over before it began."};
    }
    const double seconds = (double)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begun).count() / 1000;

    std::cout << (end.done ? "DONE" : "NOT DONE") << ": " << title.edition << ", " << title.story->starters[arguments.starter] << ", seed "
        << arguments.seed << ": " << game_time(model->frames()) << " of the game, " << printer.battles << " battles, " << printer.losses
        << " lost, " << printer.resets << " resets, " << (int)seconds << " seconds here." << std::endl;
    if (!end.done){
        std::cout << "At " << title.story->segments[end.segment].id << ", step " << end.step << ": " << end.why << std::endl;
        std::cout << model->describe() << std::endl;
    }
    return end.done ? 0 : 1;
}


}


int main(int argc, char** argv){
    try{
        return run(read_arguments(argc, argv));
    }catch (const Wrong& wrong){
        std::cerr << wrong.what << std::endl;
    }catch (const std::exception& error){
        std::cerr << error.what() << std::endl;
    }
    return 2;
}
