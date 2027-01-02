/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: the tests of the beginning
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Against a made-up beginning: the screens, a film, a bed, two rooms, a street, Route 1
 *  and the choice. The rooms have the doors where players say that they are, but every
 *  number is made up.
 *
 */

#include <algorithm>
#include <cmath>
#include <deque>
#include <functional>
#include <limits>
#include <set>
#include <utility>
#include <vector>
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "UsumStory_Beginning.h"
#include "UsumStory_PretendGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


namespace{


constexpr double PI = 3.14159265358979;


//  Where the game is when the program begins.
enum class From{
    LANGUAGE,
    PHOTO,
    NAME,
    FILM,
    BED,
    BEDROOM,
    LIVING_ROOM,
    STREET,
    ROUTE,
    CHOICE,
    NICKNAME,
    SAVING,
};
constexpr From ALL_FROM[] = {
    From::LANGUAGE, From::PHOTO, From::NAME, From::FILM, From::BED, From::BEDROOM, From::LIVING_ROOM, From::STREET, From::ROUTE,
    From::CHOICE, From::NICKNAME, From::SAVING,
};
const char* from_name(From from){
    static constexpr const char* NAMES[] = {
        "the language", "the photo", "the name", "the film", "the bed", "the bedroom", "the living room", "the street", "Route 1", "the choice",
        "the nickname", "the save",
    };
    return NAMES[(size_t)from];
}


class MadeUpBeginning : public MadeUpWorld{
public:
    static constexpr uint32_t BEDROOM = 36;
    static constexpr uint32_t LIVING_ROOM = 35;
    static constexpr uint32_t STREET = 0;
    static constexpr uint32_t ROUTE = 3;

    enum class Page{
        TEXT,
        QUESTION,
        THREE,
        STARTER,
        NICKNAME,
        KEYBOARD,
    };

    explicit MadeUpBeginning(From from){
        for (uint32_t c = 0; c < 400; c++){
            word(SAVE + 0x15dc + 4 * c, 0);
        }
        goal(false, 0, 0);
        person(0, 0, 0);
        person(1, 0, 0);
        word(0x33f90000 + 0xbc, 0);
        word(0x33f91000 + 0xbc, 0);
        can_stand = [this](double x, double z){ return stands(x, z); };
        walked = [this](double x, double z){ comes_to(x, z); };
        pressed_now = [this](const UsumRng::Press& press, int){ pressed(press); };
        begin(from);
    }

    void begin(From from){
        switch (from){
        case From::LANGUAGE:    screen("LangSelect"); break;
        case From::PHOTO:       screen("HeroSelect"); break;
        case From::NAME:        call(); break;
        case From::FILM:        film(); break;
        case From::BED:         bed(); break;
        case From::BEDROOM:     enter(BEDROOM, 420, 200, 0); break;
        case From::LIVING_ROOM: mom_said_it = true; enter(LIVING_ROOM, 300, 300, 0); break;
        case From::STREET:      has_bag = true; enter(STREET, 5000, 5020, 0); break;
        case From::ROUTE:       has_bag = true; enter(ROUTE, 3550, 2950, 180); break;
        case From::CHOICE:      enter(ROUTE, 3550, 2550, 180); run_to(m_now + 1000); kukui({Page::STARTER, Page::TEXT, Page::NICKNAME, Page::TEXT}); break;
        case From::NICKNAME:    enter(ROUTE, 3550, 2550, 180); run_to(m_now + 1000); gets(2); kukui({Page::TEXT, Page::NICKNAME}); break;
        case From::SAVING:      gets(2); enter(ROUTE, 3550, 2550, 180); break;
        }
        run_to(m_now + 1000);
    }

    //  ---- The screens

    void screen(const std::string& name){
        m_screen = name;
        modules({{FIELD_RO, name}});
        word(SCENES, 0x30700000);
        word(SCENES + 4, 0);
        word(0x30700000, FIELD_RO + 0x1000);
        word(NOW + 0x18, 0);
        event(0);
        m_texts = 0;
    }
    //  A conversation before the game, or a film: so many texts.
    void call(){
        screen("AppDemo");
        m_texts = 5;
        m_after_texts = [this]{ m_keyboard = true; };
    }
    void film(){
        screen("MovieLib");
        m_texts = 1;
        m_after_texts = [this]{ at(m_now + 20000, [this]{ bed(); }); };
    }
    void bed(){
        enter(BEDROOM, 420, 200, 0);
        at(m_now + 900, [this]{
            m_in_bed = true;
            state(0x11);
            event(0x64be80);
        });
    }
    void enter(uint32_t zone, double x, double z, double yaw){
        loading();
        m_loading = true;
        at(m_now + 600, [=, this]{
            m_loading = false;
            //  (The circle pad does nothing yet.)
            m_deaf_until = m_now + deaf_ms;
            m_screen = "FieldRo";
            word(NOW + 0x18, PLAYER);
            m_yaw = yaw * PI / 180;
            field(zone, x, z);
            //  (For some readings after a door it is 0.)
            word(NOW + 0x1c, 0);
            zones.insert(zone);
        });
        at(m_now + 720, [=, this]{ word(NOW + 0x1c, zone); });
        if (zone == LIVING_ROOM && !mom_said_it){
            at(m_now + 900, [this]{
                mom_said_it = true;
                talk({Page::TEXT, Page::TEXT, Page::QUESTION, Page::TEXT}, [this]{ flag(100, true); });
            });
        }
    }

    //  ---- The world

    void talk(std::deque<Page> pages, std::function<void()> after){
        m_pages = std::move(pages);
        m_after = std::move(after);
        m_page_ms = m_now;
        state(0x11);
        event(0x64be80);
    }
    void next_page(){
        m_page_ms = m_now;
        m_pages.pop_front();
        if (m_pages.empty()){
            state(0);
            event(0);
            const std::function<void()> after = std::move(m_after);
            m_after = nullptr;
            if (after){
                after();
            }
        }
    }
    void kukui(std::deque<Page> pages){
        talk(std::move(pages), [this]{
            //  A wild one comes, and then some more talk.
            at(m_now + 300, [this]{
                battle(722, 5, 734, 3);
                m_screen = "Battle";
                m_turns = 4;
            });
        });
    }
    void gets(int starter){
        work(148, (uint32_t)starter);
        pokemon(0, 722 + 3 * starter);
    }
    void pokemon(uint32_t place, int species){
        std::vector<uint8_t> bytes(UsumRng::POKEMON_BYTES);
        bytes[6] = bytes[8] = (uint8_t)species;
        bytes[7] = bytes[9] = (uint8_t)(species >> 8);
        uint32_t key = 0;
        for (size_t c = 8; c < bytes.size(); c += 2){
            key = key * 0x41c64e6d + 0x6073;
            bytes[c] ^= (uint8_t)(key >> 16);
            bytes[c + 1] ^= (uint8_t)(key >> 24);
        }
        for (size_t c = 0; c < bytes.size(); c += 4){
            word(
                UsumRng::Address::PARTY + UsumRng::Address::PARTY_NEXT * place + (uint32_t)c,
                (uint32_t)bytes[c] | (uint32_t)bytes[c + 1] << 8 | (uint32_t)bytes[c + 2] << 16 | (uint32_t)bytes[c + 3] << 24
            );
        }
    }

    bool free_to_walk() const{ return !m_loading && !m_in_bed && m_now >= m_deaf_until && m_pages.empty() && m_screen == "FieldRo"; }
    bool stands(double x, double z) const{
        return free_to_walk() && open(m_zone, x, z);
    }
    //  Floor: with a little more behind each door.
    bool open(uint32_t zone, double x, double z) const{
        const auto in = [&](double x0, double z0, double x1, double z1){ return x >= x0 && x <= x1 && z >= z0 && z <= z1; };
        switch (zone){
        case BEDROOM:
            return (in(0, 0, 600, 500) && !in(200, 420, 300, 500) && !in(450, 60, 600, 180) && !in(330, 300, 380, 350)) || in(40, 500, 140, 540);
        case LIVING_ROOM:
            return (in(0, 0, 800, 600) && !in(200, 200, 260, 400)) || in(660, -40, 760, 0) || in(350, 600, 450, 640);
        case STREET:
            return !walled_up && (in(4900, 5000, 5100, 5300) || in(3400, 5200, 5100, 5400) || in(3400, 3000, 3700, 5400));
        case ROUTE:
            return in(3400, 2000, 3700, 3040);
        }
        return false;
    }
    void comes_to(double x, double z){
        if (!free_to_walk()){
            return;
        }
        if (m_zone == BEDROOM && z > 520){
            enter(LIVING_ROOM, 710, 20, 0);
        }else if (m_zone == LIVING_ROOM && z < -20){
            enter(BEDROOM, 90, 470, 180);
        }else if (m_zone == LIVING_ROOM && z > 620){
            if (has_bag){
                enter(STREET, 5000, 5020, 0);
            }else{
                sent_back++;
                m_x = 400;
                m_z = 450;
                show_the_player();
                talk({Page::TEXT, Page::TEXT}, nullptr);
            }
        }else if (m_zone == STREET && z < 3020){
            //  (One street: the numbers go on.)
            enter(ROUTE, m_x, 2960, 180);
        }else if (m_zone == ROUTE && z > 3020){
            enter(STREET, m_x, 3060, 0);
        }else if (m_zone == ROUTE && z < 2500 && !met_kukui && word(UsumRng::Address::PARTY + 4) == 0){
            met_kukui = true;
            std::deque<Page> pages{Page::TEXT, Page::QUESTION, Page::TEXT, Page::TEXT, Page::STARTER, Page::TEXT, Page::NICKNAME, Page::TEXT};
            if (list_of_three){
                pages[4] = Page::THREE;
            }
            kukui(std::move(pages));
        }
    }

    void pressed(const UsumRng::Press& press){
        const auto has = [&](const char* name){ return std::find(press.buttons.begin(), press.buttons.end(), name) != press.buttons.end(); };
        const bool a = has("A");
        const bool b = has("B");
        if (m_in_bed && (press.pad_x != 0 || press.pad_y != 0)){
            m_in_bed = false;
            at(m_now + 800, [this]{ state(0); event(0); });
            return;
        }
        if (m_turns > 0 && a && --m_turns == 0){
            at(m_now + 500, [this]{
                field(ROUTE, 3550, 2450);
                m_screen = "FieldRo";
                talk({Page::TEXT, Page::TEXT}, [this]{ work(68, 50); });
            });
            return;
        }
        if (m_texts > 0 && a && m_now - m_page_ms > 400){
            m_page_ms = m_now;
            if (--m_texts == 0){
                m_after_texts();
            }
            return;
        }
        if (m_keyboard && a){
            wrong_presses++;
        }
        //  Is this your name? B says No, and a question that is not seen looks as a text.
        if (m_texts > 0 && !a){
            wrong_presses++;
        }
        if (!m_pages.empty()){
            page(a, b, press);
            return;
        }
        if (a && free_to_walk() && m_zone == BEDROOM){
            const double x = m_x + 45 * std::sin(m_yaw);
            const double z = m_z + 45 * std::cos(m_yaw);
            if (x > 200 && x < 300 && z > 420 && mom_said_it && !has_bag && !no_bag){
                talk({Page::TEXT, Page::QUESTION, Page::TEXT}, [this]{ has_bag = true; flag(101, true); work(68, 20); });
            }else if (x > 330 && x < 380 && z > 300 && z < 350){
                talked_to_meowth++;
                talk({Page::TEXT}, nullptr);
            }
        }
    }
    void page(bool a, bool b, const UsumRng::Press& press){
        if (m_now - m_page_ms < 250){
            return;
        }
        switch (m_pages.front()){
        case Page::TEXT:
            if (a || b){
                next_page();
            }
            break;
        case Page::QUESTION:
            if (a || b){
                answered(a ? 0 : 1);
            }
            break;
        case Page::NICKNAME:
            if (a || b){
                answered(a ? 0 : 1);
            }
            break;
        case Page::STARTER:
        case Page::THREE:
            //  The program must not press at this: it would take the first one.
            wrong_presses += a;
            break;
        case Page::KEYBOARD:
            if (press.touch_x > 230 && press.touch_x < 289 && press.touch_y > 95 && press.touch_y < 123){
                next_page();
            }
            break;
        }
    }
    void answered(int which){
        const Page page = m_pages.front();
        answers.push_back({page, which});
        if (page == Page::QUESTION && stubborn > 0){
            //  Asks it again until it gets the second answer.
            stubborn -= which == 1 ? stubborn : 1;
            m_page_ms = m_now;
            return;
        }
        if (page == Page::NICKNAME && which == 0){
            m_pages.insert(m_pages.begin() + 1, Page::KEYBOARD);
        }
        next_page();
    }
    void choose(int which){
        gets(which);
        next_page();
    }
    bool is_up(Page page) const{ return !m_pages.empty() && m_pages.front() == page; }

    double now_x() const{ return m_x; }
    double now_z() const{ return m_z; }
    uint32_t now_zone() const{ return m_zone; }
    const std::string& screen_name() const{ return m_screen; }
    bool keyboard_is_up() const{ return m_keyboard || is_up(Page::KEYBOARD); }
    void name_typed(){
        m_keyboard = false;
        film();
    }

    //  What a test wants to know, and to change.
    std::set<uint32_t> zones;
    std::vector<std::pair<Page, int>> answers;
    bool mom_said_it = false;
    bool has_bag = false;
    double deaf_ms = 4000;
    bool no_bag = false;
    bool met_kukui = false;
    bool list_of_three = false;
    bool walled_up = false;
    int sent_back = 0;
    int talked_to_meowth = 0;
    int wrong_presses = 0;
    int stubborn = 0;
    bool saved = false;
    GameOptions options;

private:
    std::string m_screen;
    bool m_loading = false;
    double m_deaf_until = 0;
    bool m_in_bed = false;
    bool m_keyboard = false;
    int m_texts = 0;
    int m_turns = 0;
    std::function<void()> m_after_texts;
    std::deque<Page> m_pages;
    std::function<void()> m_after;
    double m_page_ms = 0;
};


//  The parts, as good as they can be: they know the made-up game from the inside. The tests
//  of the real ones are their own.
class MadeUpParts : public BeginningParts{
public:
    MadeUpParts(MadeUpBeginning& game, World& world)
        : m_game(game)
        , m_world(world)
    {}

    virtual FirstScreens::Screen screen() override{
        m_game.wait(20);
        using Screen = FirstScreens::Screen;
        return
            m_game.keyboard_is_up() ? Screen::KEYBOARD : m_game.screen_name() == "LangSelect" ? Screen::LANGUAGE :
            m_game.screen_name() == "HeroSelect" ? Screen::PHOTO : m_game.screen_name() == "TitleMenu" ? Screen::TITLE_MENU : Screen::NONE;
    }
    virtual bool choose_language(Language which) override{
        m_game.wait(800);
        if (language_fails){
            if (language_is_over){
                m_game.screen("HeroSelect");
            }
            return false;
        }
        language = which;
        m_game.screen("HeroSelect");
        return true;
    }
    virtual bool choose_photo(int which) override{
        m_game.wait(800);
        photo = which;
        m_game.call();
        return true;
    }
    virtual bool type_name(const std::string& text) override{
        m_game.wait(2000);
        //  (The first time it does not work.)
        if (++name_tries == 1){
            return false;
        }
        name = text;
        m_game.name_typed();
        return true;
    }

    virtual std::optional<FieldMenus::Question> question() override{
        m_game.wait(20);
        using Page = MadeUpBeginning::Page;
        if (blind){
            return std::nullopt;
        }
        if (uncounted && (m_game.is_up(Page::QUESTION) || m_game.is_up(Page::NICKNAME))){
            return FieldMenus::Question{0, -1};
        }
        return
            m_game.is_up(Page::QUESTION) || m_game.is_up(Page::NICKNAME) ? std::optional<FieldMenus::Question>({2, 0}) :
            m_game.is_up(Page::THREE) ? std::optional<FieldMenus::Question>({3, 0}) : std::nullopt;
    }
    virtual bool answer(int which) override{
        m_game.wait(500);
        m_game.answered(which);
        return true;
    }
    virtual bool starter_choice_is_up() override{
        m_game.wait(20);
        return m_game.is_up(MadeUpBeginning::Page::STARTER);
    }
    virtual bool choose_starter(int which) override{
        m_game.wait(1500);
        if (no_choice){
            return false;
        }
        m_game.choose(wrong_starter >= 0 ? wrong_starter : which);
        return true;
    }
    virtual std::optional<GameOptions> options() override{ return m_game.options; }
    virtual bool set_options(const GameOptions& options) override{
        if (m_world.look().doing != Doing::WALKING){
            return false;
        }
        m_game.wait(3000);
        m_game.options = options;
        return true;
    }
    virtual bool save() override{
        if (m_world.look().doing != Doing::WALKING){
            return false;
        }
        m_game.wait(4000);
        m_game.saved = ++save_tries > 1;
        return m_game.saved;
    }

    virtual Walker::End go_to(const Place& target, double within, double most_ms) override{
        if (walker){
            return walker->go_to(target, within, most_ms);
        }
        return walk([&](double x, double z){ return -std::hypot(x - target.x, z - target.z); }, within, most_ms, false);
    }
    virtual Walker::End explore(double direction, double most_ms) override{
        explored++;
        if (walker){
            return walker->explore(direction, most_ms);
        }
        if (wrong_walls){
            m_game.wait(200);
            return Walker::End::NO_WAY;
        }
        const double east = std::sin(direction * PI / 180);
        const double south = std::cos(direction * PI / 180);
        return walk([&](double x, double z){ return x * east + z * south; }, 30, most_ms, true);
    }
    virtual void avoid(const Place& place, double radius) override{
        m_avoided.push_back({place, radius});
        if (walker){
            walker->avoid(place, radius);
        }
    }
    virtual void forget_avoided() override{
        m_avoided.clear();
        if (walker){
            walker->forget_avoided();
        }
    }
    virtual std::optional<Place> door(int from, int to) const override{ return walker ? walker->door(from, to) : std::nullopt; }
    virtual Walker::End through(const Place& door, double most_ms) override{
        if (walker){
            return walker->through(door, most_ms);
        }
        const Walker::End end = go_to(door, 20, most_ms);
        if (end != Walker::End::THERE){
            return end;
        }
        Place behind = door;
        behind.x += (float)(160 * std::sin(door.yaw * PI / 180));
        behind.z += (float)(160 * std::cos(door.yaw * PI / 180));
        return go_to(behind, 15, 6000);
    }
    virtual std::string learned() const override{
        return walker ? walker->learned() : wrong_walls ? "{\"zones\":{\"3\":{\"doors\":[2],\"ground\":[1]}}}" : "{}";
    }
    virtual bool learn(const std::string& json) override{
        if (wrong_walls && json == "{\"zones\":{\"3\":{\"doors\":[2],\"ground\":[]}}}"){
            wrong_walls = false;
            return true;
        }
        return walker ? walker->learn(json) : json == "{}";
    }

    //  The real one, which has to find the walls itself.
    std::unique_ptr<Walker> walker;
    int explored = 0;

    Language language = Language::JAPANESE;
    bool language_fails = false;
    bool language_is_over = false;
    int name_tries = 0;
    int photo = -1;
    std::string name;
    bool blind = false;
    bool uncounted = false;
    bool no_choice = false;
    //  It takes the whole zone for a wall, until it forgets that.
    bool wrong_walls = false;
    int wrong_starter = -1;
    int save_tries = 0;

private:
    //  To the free place that is the best, and when it explores on to the next best one,
    //  until everything was seen. It knows all walls.
    Walker::End walk(const std::function<double(double, double)>& worth, double within, double most_ms, bool all){
        constexpr double SIZE = 20;
        const double until = m_game.now() + most_ms;
        const uint32_t zone = m_game.now_zone();
        using Cell = std::pair<long, long>;
        std::set<Cell> done;
        while (true){
            const Cell from{std::lround(m_game.now_x() / SIZE), std::lround(m_game.now_z() / SIZE)};
            std::map<Cell, Cell> came{{from, from}};
            std::deque<Cell> next{from};
            while (!next.empty()){
                const Cell cell = next.front();
                next.pop_front();
                for (const Cell& side : {Cell{1, 0}, Cell{-1, 0}, Cell{0, 1}, Cell{0, -1}}){
                    const Cell to{cell.first + side.first, cell.second + side.second};
                    const double x = SIZE * (double)to.first;
                    const double z = SIZE * (double)to.second;
                    const bool avoided = all && std::any_of(m_avoided.begin(), m_avoided.end(), [&](const auto& one){
                        return std::hypot(one.first.x - x, one.first.z - z) < one.second;
                    });
                    if (!avoided && m_game.open(zone, x, z) && came.insert({to, cell}).second){
                        next.push_back(to);
                    }
                }
            }
            const Cell* best = nullptr;
            double best_worth = -std::numeric_limits<double>::infinity();
            for (const auto& [cell, before] : came){
                const double value = worth(SIZE * (double)cell.first, SIZE * (double)cell.second);
                if (done.count(cell) == 0 && value > best_worth){
                    best = &cell;
                    best_worth = value;
                }
            }
            if (best == nullptr){
                return Walker::End::NO_WAY;
            }
            std::vector<Cell> way{*best};
            while (way.back() != from){
                way.push_back(came.at(way.back()));
            }
            std::reverse(way.begin(), way.end());
            for (const Cell& cell : way){
                const double to_x = SIZE * (double)cell.first;
                const double to_z = SIZE * (double)cell.second;
                for (int c = 0; c < 20 && std::hypot(to_x - m_game.now_x(), to_z - m_game.now_z()) > 8; c++){
                    if (m_game.now() > until){
                        return Walker::End::NO_WAY;
                    }
                    const double yaw = std::atan2(to_x - m_game.now_x(), to_z - m_game.now_z()) + 30 * PI / 180;
                    UsumRng::Press press;
                    press.pad_x = std::sin(yaw);
                    press.pad_y = -std::cos(yaw);
                    const double before_x = m_game.now_x();
                    const double before_z = m_game.now_z();
                    m_game.press(press, 32);
                    if (std::hypot(before_x - m_game.now_x(), before_z - m_game.now_z()) < 1){
                        const Moment now = m_world.look();
                        if (now.doing == Doing::EVENT || now.doing == Doing::BATTLE){
                            return Walker::End::EVENT;
                        }
                    }
                }
                if (m_game.now_zone() != zone || !m_game.free_to_walk()){
                    break;
                }
            }
            const Moment now = m_world.look();
            if (now.doing == Doing::EVENT || now.doing == Doing::BATTLE){
                return Walker::End::EVENT;
            }
            if (now.doing == Doing::LOADING || m_game.now_zone() != zone){
                return Walker::End::OTHER_ZONE;
            }
            if (!all){
                return -best_worth <= within + SIZE ? Walker::End::THERE : Walker::End::NO_WAY;
            }
            for (const auto& [cell, before] : came){
                if (std::hypot(SIZE * (double)cell.first - m_game.now_x(), SIZE * (double)cell.second - m_game.now_z()) < 90){
                    done.insert(cell);
                }
            }
        }
    }

private:
    MadeUpBeginning& m_game;
    World& m_world;
    std::vector<std::pair<Place, double>> m_avoided;
};


//  One run of the program in such a game.
struct Run{
    explicit Run(From from) : game(from){
        settings.name = "Secretname";
        settings.starter = 2;
        settings.photo = 5;
        settings.language = Language::GERMAN;
        settings.options = {2, false, true, true};
    }

    void play(){
        BeginningTold told;
        told.line = [&](const std::string& line){
            try{
                (void)parse_json(line).to_object_throw();
            }catch (...){
                bad_lines += line + "\n";
            }
            lines += line + "\n";
        };
        told.map = [&](const std::string&){ maps++; };
        told.ask = [&](const std::string& what){
            asked.push_back(what);
            if (on_ask){
                on_ask();
            }
        };
        Beginning beginning(game, settings, std::move(told), [&](UsumRng::Console& console, World& world){
            auto made = std::make_unique<MadeUpParts>(game, world);
            if (real_walker){
                made->walker = std::make_unique<Walker>(console, world);
            }
            parts = made.get();
            if (with_parts){
                with_parts(*parts);
            }
            made_parts++;
            return made;
        });
        const double began = game.now();
        try{
            end = beginning.run();
        }catch (UsumRng::Trouble& caught){
            trouble = caught.message;
        }catch (World::Gone&){
            trouble = "World::Gone came out";
        }
        minutes = (game.now() - began) / 60000;
        //  (The parts are gone with the beginning.)
        typed = parts == nullptr ? "" : parts->name;
        language = parts == nullptr ? Language::JAPANESE : parts->language;
        photo = parts == nullptr ? -1 : parts->photo;
        explored = parts == nullptr ? 0 : parts->explored;
        learned = beginning.learned();
        parts = nullptr;
    }
    std::string all() const{
        const std::string text = "trouble: " + trouble + "\nminutes: " + std::to_string(minutes) + "\n" + game.said;
        return text.size() < 4000 ? text : text.substr(0, 1500) + "\n...\n" + text.substr(text.size() - 2500);
    }
    bool wrote(const char* text) const{ return lines.find(text) != std::string::npos; }

    MadeUpBeginning game;
    BeginningSettings settings;
    std::function<void(MadeUpParts&)> with_parts;
    std::function<void()> on_ask;

    MadeUpParts* parts = nullptr;
    int made_parts = 0;
    std::optional<Beginning::End> end;
    std::string trouble;
    std::string lines;
    std::string bad_lines;
    std::vector<std::string> asked;
    int maps = 0;
    double minutes = 0;
    std::string typed;
    Language language = Language::JAPANESE;
    int photo = -1;
    bool real_walker = false;
    int explored = 0;
    std::string learned;
};


class Test_Whole : public UnitTest{
public:
    Test_Whole()
        : UnitTest("AIPlaysAll::UsumStory - the beginning, from each of its parts to the save")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        for (const From from : ALL_FROM){
            Run run(from);
            run.play();
            const std::string where = std::string("from ") + from_name(from) + ": ";
            const size_t before = check.failures.size();
            check(run.end && run.end->saved && run.end->starter == 2 && run.game.saved, where + "the end");
            check(run.game.wrong_presses == 0, where + "A at a question of another part");
            check(run.asked.empty(), where + "asked the player");
            check(run.minutes < 25, where + "how long it took");
            check(run.bad_lines.empty(), where + "a line that is no JSON: " + run.bad_lines);
            check(run.lines.find("Secretname") == std::string::npos, where + "the name is in the file");
            if (from < From::SAVING){
                const std::vector<std::pair<MadeUpBeginning::Page, int>>& answers = run.game.answers;
                check(!answers.empty() && answers.back().first == MadeUpBeginning::Page::NICKNAME && answers.back().second == 1, where + "no nickname");
                check(answers.size() < 2 || answers.front().second == 0, where + "the other questions");
                const GameOptions& options = run.game.options;
                check(from > From::ROUTE || (options.battle_style_set && options.l_is_a), where + "the options");
            }
            if (from == From::LANGUAGE){
                check(run.typed == "Secretname" && run.language == Language::GERMAN && run.photo == 5, where + "what was chosen");
                check(run.game.zones.size() == 4, where + "the places");
                check(run.game.sent_back == 0, where + "the hat and the bag first");
                for (const char* text : {
                    "\"screen\":\"language\"", "\"scene\":\"LangSelect\",\"modules\":\"LangSelect\"", "\"did\":\"language\",\"ok\":true", "\"did\":\"name\",\"ok\":false", "\"did\":\"name\",\"ok\":true",
                    "\"counter\":0,\"story\":{", "\"from\":36,\"to\":35", "\"on\":[100]", "\"works\":{\"68\":[0,20]},\"on\":[101]", "\"from\":35,\"to\":0",
                    "\"from\":0,\"to\":3", "\"question\":2", "\"zone\":3,\"walk\":[", "\"did\":\"save\",\"ok\":true", "\"over\":true,\"starter\":2,\"saved\":true",
                }){
                    check(run.wrote(text), where + "not in the file: " + text);
                }
                check(run.maps >= 4, where + "the map is kept");
            }
            if (check.failures.size() != before){
                check.failures += run.all() + "\n";
            }
        }

        for (int starter = 0; starter < 3; starter++){
            Run run(From::ROUTE);
            run.settings.starter = starter;
            run.game.list_of_three = starter == 1;
            run.play();
            check(run.end && run.end->starter == starter && run.game.saved, std::string("the starter ") + starter_name(starter) + "\n" + run.all());
        }
        Run run(From::ROUTE);
        run.settings.save = false;
        run.play();
        check(run.end && !run.end->saved && !run.game.saved, "without a save\n" + run.all());
        return check.result();
    }
};


//  With the real walker, which knows nothing of the rooms; and then again with what it learned.
class Test_Again : public UnitTest{
public:
    Test_Again()
        : UnitTest("AIPlaysAll::UsumStory - the beginning, with the real walker, and faster the next time")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        for (const bool real : {false, true}){
            const std::string where = real ? "the real walker: " : "the made-up one: ";
            Run first(From::BED);
            first.real_walker = real;
            first.play();
            check(first.end && first.end->saved && first.asked.empty() && first.minutes < 30, where + "the first time\n" + first.all());
            check(first.learned.find("\"bag\":[36,") != std::string::npos && first.learned.find("\"first\":[3,") != std::string::npos, where + "the places: " + first.learned.substr(0, 400));

            Run second(From::BED);
            second.real_walker = real;
            second.settings.map = first.learned;
            second.play();
            check(second.end && second.end->saved && second.asked.empty(), where + "the second time\n" + second.all());
            check(second.wrote("\"map\":\"read\"") && second.minutes < 1.5 * first.minutes, where + "how long: " + std::to_string(first.minutes) + " and then " + std::to_string(second.minutes) + "\n" + second.all());
            check(!real || second.explored < first.explored, where + "explored: " + std::to_string(first.explored) + " and then " + std::to_string(second.explored));
        }
        //  From each place where the player walks, with a circle pad that works at once after a
        //  door or very late.
        for (const From from : {From::BED, From::BEDROOM, From::LIVING_ROOM, From::STREET, From::ROUTE}){
            for (const double deaf_ms : {0., 2000., 6000.}){
                Run run(from);
                run.real_walker = true;
                run.game.deaf_ms = deaf_ms;
                run.play();
                check(
                    run.end && run.end->saved && run.asked.empty() && run.minutes < 30,
                    std::string("the real walker from ") + from_name(from) + ", after " + std::to_string(deaf_ms) + " ms\n" + run.all()
                );
            }
        }
        for (const char* map : {"{", "[]", "{\"format\":\"aiplaysall-usum-map/1\"}", "{\"format\":\"aiplaysall-usum-map/1\",\"ground\":{},\"bag\":[1,\"a\",2,3,4]}"}){
            Run run(From::ROUTE);
            run.settings.map = map;
            run.play();
            check(run.end && run.end->saved && run.wrote("\"map\":\"not read\""), std::string("a broken map: ") + map + "\n" + run.all());
        }
        return check.result();
    }
};


class Test_Surprises : public UnitTest{
public:
    Test_Surprises()
        : UnitTest("AIPlaysAll::UsumStory - the beginning, with questions, walls and a game that goes away")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;

        //  A question that wants the other answer, and one that the program does not see.
        {
            Run run(From::BED);
            run.game.stubborn = 20;
            run.play();
            check(run.end && run.end->saved, "a stubborn question\n" + run.all());
        }
        {
            Run run(From::ROUTE);
            run.with_parts = [](MadeUpParts& parts){ parts.blind = true; };
            run.play();
            check(run.end && run.end->saved && run.game.answers.size() == 2 && run.game.answers[1].second == 1, "questions that are not seen\n" + run.all());
        }

        //  One of which it is not known how many answers it has.
        {
            Run run(From::ROUTE);
            run.with_parts = [](MadeUpParts& parts){ parts.uncounted = true; };
            run.play();
            check(
                run.end && run.end->saved && run.game.answers.size() == 2 && run.game.answers[0].second == 0 && run.game.answers[1].second == 1,
                "questions with answers that are not counted\n" + run.all()
            );
        }

        //  The language cannot be chosen: the player does it, at once.
        {
            Run run(From::LANGUAGE);
            run.with_parts = [](MadeUpParts& parts){ parts.language_fails = true; };
            run.on_ask = [&]{ run.game.at(run.game.now() + 9000, [&]{ run.game.screen("HeroSelect"); }); };
            run.play();
            check(run.end && run.end->saved && run.asked.size() == 1 && run.photo == 5, "the player chooses the language\n" + run.all());
        }
        //  It was chosen, but the game says that it is another one.
        {
            Run run(From::LANGUAGE);
            run.with_parts = [](MadeUpParts& parts){ parts.language_fails = parts.language_is_over = true; };
            run.play();
            check(!run.end && run.asked.empty() && run.trouble.find("close the game without saving") != std::string::npos, "another language\n" + run.all());
        }

        //  Walls that are not there: it learns them again, and asks nobody.
        {
            Run run(From::ROUTE);
            run.with_parts = [](MadeUpParts& parts){ parts.wrong_walls = true; };
            run.play();
            check(run.end && run.end->saved && run.asked.empty() && run.wrote("\"forgets\":3"), "walls that are not there\n" + run.all());
        }
        //  No way: the player walks.
        {
            Run run(From::STREET);
            run.game.walled_up = true;
            run.on_ask = [&]{
                run.game.at(run.game.now() + 30000, [&]{ run.game.walled_up = false; run.game.enter(MadeUpBeginning::ROUTE, 3550, 2950, 180); });
            };
            run.play();
            check(run.asked.size() == 1 && run.asked[0].find("west along the path") != std::string::npos, "asks for help: " + std::to_string(run.asked.size()));
            check(run.end && run.end->saved && run.wrote("\"asks\":") && run.wrote("\"went_on\":true"), "goes on after the help\n" + run.all());
        }
        {
            Run run(From::STREET);
            run.game.walled_up = true;
            run.settings.may_ask = false;
            run.play();
            check(!run.end && run.trouble.find("start the program again") != std::string::npos, "may not ask\n" + run.all());
        }
        {
            Run run(From::STREET);
            run.game.walled_up = true;
            run.play();
            check(!run.end && run.trouble.find("Nobody helped") == 0 && run.minutes < 60, "nobody helps\n" + run.all());
        }
        {
            Run run(From::CHOICE);
            run.with_parts = [](MadeUpParts& parts){ parts.no_choice = true; };
            run.on_ask = [&]{ run.game.at(run.game.now() + 9000, [&]{ run.game.choose(2); }); };
            run.play();
            check(run.end && run.end->saved && run.game.wrong_presses == 0, "the player chooses\n" + run.all());
        }

        //  Back and forth through the same door, and nothing comes of it.
        {
            Run run(From::BED);
            run.settings.may_ask = false;
            run.game.no_bag = true;
            run.play();
            check(!run.end && run.minutes < 90 && run.trouble.find("the hat and the bag") != std::string::npos, "no bag to be found\n" + run.all());
        }

        //  The wrong one: not saved.
        {
            Run run(From::CHOICE);
            run.with_parts = [](MadeUpParts& parts){ parts.wrong_starter = 0; };
            run.play();
            check(!run.end && !run.game.saved && run.trouble.find("is Rowlet, and not Popplio") != std::string::npos, "the wrong one\n" + run.all());
        }

        //  A save.
        {
            Run run(From::LANGUAGE);
            run.game.screen("TitleMenu");
            run.play();
            check(!run.end && run.trouble.find("never begins a new game over a save") != std::string::npos, "the title with a save\n" + run.all());
        }
        for (const bool six : {true, false}){
            Run run(From::ROUTE);
            if (six){
                run.game.pokemon(0, 727);
                run.game.pokemon(1, 25);
            }else{
                run.game.work(68, 560);
            }
            bool pressed = false;
            run.game.pressed_now = [&](const UsumRng::Press&, int){ pressed = true; };
            run.play();
            check(!run.end && run.trouble.find("past the beginning") != std::string::npos && !pressed, "a save that is further\n" + run.all());
        }

        //  The game goes away, and comes back at its start.
        {
            Run run(From::BEDROOM);
            const double from = run.game.now();
            run.game.at(from + 40000, [&]{ run.game.gone = true; });
            run.game.at(from + 90000, [&]{ run.game.gone = false; run.game.begin(From::LANGUAGE); });
            run.play();
            check(run.end && run.end->saved && run.made_parts == 2 && run.typed == "Secretname" && run.wrote("\"gone\":true"), "the game comes back\n" + run.all());
        }
        {
            Run run(From::BEDROOM);
            run.game.at(run.game.now() + 20000, [&]{ run.game.gone = true; });
            run.play();
            check(!run.end && run.trouble.find("did not come back") != std::string::npos, "the game stays away\n" + run.all());
        }
        return check.result();
    }
};


}   //  namespace



void add_tests_Beginning(UnitTestDatabase& database){
    database.add<Test_Whole>();
    database.add<Test_Surprises>();
    database.add<Test_Again>();
}


}
}
}
