/*  Pokemon LGPE AutoStory: a made-up Let's Go for the tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <utility>
#include "Common/Cpp/Color.h"
#include "PokemonLGPE_AutoStoryData.h"
#include "PokemonLGPE_AutoStoryPlan.h"
#include "PokemonLGPE_AutoStory_MadeUpGame.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{

namespace{

constexpr size_t SCREEN_WIDTH = 320;
constexpr size_t SCREEN_HEIGHT = 180;

//  Where the map offers to fly to: from Pallet Town, Viridian City and Pewter City
//  to Cinnabar Island.
bool is_town(StoryMapSquare square){
    static constexpr StoryMapSquare TOWNS[] = {
        {4, 12}, {4, 9}, {4, 4}, {12, 3}, {12, 10}, {16, 6}, {9, 6}, {12, 6}, {10, 14}, {4, 16},
    };
    return std::find(std::begin(TOWNS), std::end(TOWNS), square) != std::end(TOWNS);
}
//  A longer list of a lift or a teacher moves below its cursor.
constexpr size_t ROWS_OF_LIST = 10;
size_t row_on_screen(size_t cursor, size_t rows){
    constexpr size_t MIDDLE = ROWS_OF_LIST / 2;
    if (rows <= ROWS_OF_LIST || cursor <= MIDDLE){
        return cursor;
    }
    return cursor - std::min(cursor - MIDDLE, rows - ROWS_OF_LIST);
}

//  What a Poke Mart asks for the things on its list. It is longer than the screen,
//  too.
constexpr int PRICES[] = {
    100, 300, 500, 200, 700, 1500, 2500, 3000, 200, 300, 100, 100, 300, 400, 2000, 300, 400, 700, 900,
};
constexpr size_t FULL_RESTORE = 7;
constexpr size_t SHOP_ROWS = 9;

constexpr Color PAPER(238, 246, 244);
constexpr Color INK(60, 60, 70);
constexpr Color TEAL(50, 222, 165);

void paint(ImageRGB32& image, double x, double y, double width, double height, Color color){
    const size_t left = (size_t)std::lround(std::clamp(x, 0., 1.) * SCREEN_WIDTH);
    const size_t right = (size_t)std::lround(std::clamp(x + width, 0., 1.) * SCREEN_WIDTH);
    const size_t top = (size_t)std::lround(std::clamp(y, 0., 1.) * SCREEN_HEIGHT);
    const size_t bottom = (size_t)std::lround(std::clamp(y + height, 0., 1.) * SCREEN_HEIGHT);
    for (size_t r = top; r < bottom; r++){
        for (size_t c = left; c < right; c++){
            image.pixel(c, r) = (uint32_t)color;
        }
    }
}
//  Something like a line of text.
void paint_words(ImageRGB32& image, double x, double y, double width, Color color = INK){
    for (double at = x; at < x + width; at += 0.022){
        paint(image, at, y, 0.004, 0.030, color);
        paint(image, at + 0.008, y + 0.010, 0.004, 0.020, color);
    }
}

Color gray(double value, double red, double green, double blue){
    auto part = [&](double k){ return (uint8_t)(std::clamp(value * k, 0., 255.) + 0.5); };
    return Color(part(red), part(green), part(blue));
}

//  The colors of gray() for every eighth of a shade: the whole screen is made of
//  them, many times a second.
class Grays{
public:
    Grays(double red, double green, double blue){
        for (size_t c = 0; c < m_colors.size(); c++){
            m_colors[c] = (uint32_t)gray(((double)c + 0.5) / PARTS, red, green, blue);
        }
    }
    uint32_t operator()(double value) const{
        return m_colors[(size_t)std::clamp((int)(value * PARTS), 0, (int)m_colors.size() - 1)];
    }

private:
    static constexpr int PARTS = 8;
    //  Brighter than 255 too: the 0.6 of a blue needs it.
    std::array<uint32_t, 512 * PARTS> m_colors;
};

//  std::floor(), which is slow without the newest instructions.
int floor_of(double value){
    constexpr int UP = 1 << 20;
    return (int)(value + UP) - UP;
}

//  The waves of the sea: they look different each half second.
double waves(const GroundPoint& p, uint32_t now){
    uint32_t mix = (uint32_t)floor_of(p.x / 0.4) * 73856093u ^ (uint32_t)floor_of(p.y / 0.4) * 19349663u ^ now * 83492791u;
    mix ^= mix >> 13;
    mix *= 1274126177u;
    mix ^= mix >> 16;
    return 1.2 * ((double)(mix % 2001) / 1000 - 1);
}

bool trains(const StepData& step){
    return step.type == StepType::TRAIN || step.type == StepType::KINDS;
}

}   //  namespace


MadeUpLetsGo::MadeUpLetsGo(CancellableScope& scope, Settings settings)
    : m_scope(scope)
    , m_settings(settings)
    , m_random(settings.seed)
    , m_steps(all_steps())
    , m_medicines(settings.medicines, 2)
    , m_options(8, 0)
{}
double MadeUpLetsGo::chance(){
    return (double)(m_random() % 10000) / 10000;
}

std::vector<const StepData*> MadeUpLetsGo::all_steps(){
    std::vector<const StepData*> ret;
    for (const SegmentData& segment : AutoStoryData::SEGMENTS){
        for (size_t c = 0; c < segment.count; c++){
            ret.emplace_back(&segment.steps[c]);
        }
    }
    return ret;
}
std::string MadeUpLetsGo::checkpoint() const{
    size_t step = 0;
    for (const SegmentData& segment : AutoStoryData::SEGMENTS){
        step += segment.count;
        if (m_step < step){
            return segment.id;
        }
    }
    return "";
}


//
//  The world
//

inline float MadeUpLetsGo::Ground::at(double x, double y) const{
    const int column = floor_of(x / GroundView::CELL) - left;
    const int row = floor_of(y / GroundView::CELL) - bottom;
    if (column < 0 || column >= width || row < 0 || row >= height){
        return 0;
    }
    return cells[(size_t)(row * width + column)];
}
const WalkData* MadeUpLetsGo::walk_now() const{
    size_t step = std::min(m_step, m_steps.size() - 1);
    if (m_steps[step]->type == StepType::FLY && step > 0){
        //  It starts where the step before it ended.
        step--;
    }
    if (block_of_scene()){
        return m_steps[step - 1]->walk;
    }
    //  The walk after the training begins with that one, and goes on.
    const size_t after = after_training(step);
    return after < m_steps.size() && m_steps[after]->type != StepType::FLY ? m_steps[after]->walk : m_steps[step]->walk;
}
size_t MadeUpLetsGo::after_training(size_t step) const{
    while (step < m_steps.size() && trains(*m_steps[step])){
        step++;
    }
    return step;
}
const MadeUpLetsGo::Ground& MadeUpLetsGo::ground() const{
    const WalkData* walk = walk_now();
    constexpr double PART = 1;
    const int part = (int)(std::min(m_along, route_of(*walk).length()) / PART);
    std::unique_ptr<Ground>& ret = m_grounds[{walk, part}];
    if (ret){
        return *ret;
    }
    if (m_grounds.size() > 200){
        m_grounds.clear();
        return ground();
    }
    ret = std::make_unique<Ground>();
    //  What stands up from the ground looks different a few tiles further: the
    //  places near the player count the most.
    std::vector<RoutePlace> places;
    std::vector<float> counts;
    for (size_t i = 0; i < route_of(*walk).places().size(); i++){
        const double away = std::abs(route_of(*walk).along(i) - PART * (part + 0.5));
        if (away <= 8){
            places.emplace_back(route_of(*walk).places()[i]);
            counts.emplace_back((float)std::exp(-away / 0.6));
        }
    }
    int right = -100000;
    int top = -100000;
    ret->left = 100000;
    ret->bottom = 100000;
    for (const RoutePlace& place : places){
        ret->left = std::min(ret->left, (int)std::floor(place.at.x * 4) - 20);
        ret->bottom = std::min(ret->bottom, (int)std::floor(place.at.y * 4) - 12);
        right = std::max(right, (int)std::floor(place.at.x * 4) + 20);
        top = std::max(top, (int)std::floor(place.at.y * 4) + 22);
    }
    ret->width = right - ret->left;
    ret->height = top - ret->bottom;
    ret->cells.assign((size_t)(ret->width * ret->height), 0);
    std::vector<float> weights(ret->cells.size(), 0);
    for (size_t k = 0; k < places.size(); k++){
        const RoutePlace& place = places[k];
        for (size_t r = 0; r < GroundView::HEIGHT; r++){
            for (size_t c = 0; c < GroundView::WIDTH; c++){
                const size_t i = r * GroundView::WIDTH + c;
                if (!GroundView::cells_seen()[i]){
                    continue;
                }
                const GroundPoint p = place.at + GroundView::middle_of(c, r);
                const int column = (int)std::floor(p.x * 4) - ret->left;
                const int row = (int)std::floor(p.y * 4) - ret->bottom;
                if (column < 0 || column >= ret->width || row < 0 || row >= ret->height){
                    continue;
                }
                ret->cells[(size_t)(row * ret->width + column)] += counts[k] * place.view.cell(i);
                weights[(size_t)(row * ret->width + column)] += counts[k];
            }
        }
    }
    for (size_t i = 0; i < weights.size(); i++){
        if (weights[i] > 0){
            ret->cells[i] /= weights[i];
        }
    }
    return *ret;
}

const Route& MadeUpLetsGo::route() const{
    return route_of(*walk_now());
}
void MadeUpLetsGo::place_player(const GroundPoint& at){
    m_at = at;
    m_along = route().nearest(at, 0, route().length());
}

void MadeUpLetsGo::carry_player(double along){
    m_meets.clear();
    place_player(route().at(along));
}

void MadeUpLetsGo::next_step(bool keep_place){
    m_step++;
    enter_step(keep_place);
}
void MadeUpLetsGo::enter_step(bool keep_place){
    m_meets.clear();
    m_slide = std::nullopt;
    m_next_slide = 0;
    if (m_step >= m_steps.size()){
        //  Free to walk where the story ends.
        place_player({});
        return;
    }
    const StepData& step = *m_steps[m_step];
    const std::string label = step.label;
    if (step.walk != nullptr && !keep_place){
        place_player({});
    }
    switch (step.type){
    case StepType::NEW_GAME:{
        show(pause(StoryShows::WHITE, 1500));
        show(Card{.rows = 1});                              //  Which controller?
        show(pause(StoryShows::OTHER, 4000));               //  A film.
        if (m_settings.has_save){
            show(Card{.rows = 1});
            Card black = pause(StoryShows::BLACK, 800);
            black.then = [this]{ m_step = 2; enter_step(false); };
            show(black);
            break;
        }
        show(Card{
            .shows = StoryShows::LANGUAGES, .rows = 9,
            .a = [this](size_t row){ m_lines.emplace_back("language " + std::to_string(row)); return true; },
        });
        show(Card{.rows = 1});                              //  Begin?
        for (size_t c = 0; c < 5; c++){
            show(Card{.rows = 1});
        }
        for (size_t c = 0; c < 2; c++){
            show(text());
            show(Card{.shows = StoryShows::KEYBOARD, .a = [](size_t){ return false; }});
            show(question([](bool){}));
            show(Card{.rows = 1});
        }
        Card black = pause(StoryShows::BLACK, 1500);
        black.then = [this]{ next_step(); };
        show(black);
        break;
    }
    case StepType::OPTIONS:
        next_step();
        break;
    case StepType::WALK:{
        if (keep_place){
            place_player(m_at);
        }else{
            place_player({(chance() - 0.5) * 0.5, (chance() - 0.5) * 0.5});
        }
        const double length = route().length();
        for (double along = 5; along < length - 6; along++){
            if (length > 25 && chance() < m_settings.meets / 100){
                m_meets.push_back({along, chance() < 0.5 ? Who::TRAINER : Who::WILD});
                along += 6;
            }
        }
        if (m_guarded){
            m_meets.push_back({0.4, Who::GUARD});
        }
        if (label.find("circle") != std::string::npos){
            m_meets.push_back({length / 2, Who::CIRCLE});
            std::sort(m_meets.begin(), m_meets.end(), [](const Meet& a, const Meet& b){ return a.along < b.along; });
        }
        break;
    }
    case StepType::SCENE:{
        if (std::string(step.text) == "kinds" && m_kinds.size() < kinds_wanted()){
            //  Nobody comes, or the player is sent out again.
            if (label.find("entrance") != std::string::npos){
                show(text());
                show(text());
                show(pause(StoryShows::BLACK, 1500));
            }
            show(pause(StoryShows::OTHER, 1e9));
            break;
        }
        const size_t talks = 3 + m_random() % 5;
        for (size_t c = 0; c < talks; c++){
            show(text());
            if (chance() < 0.4){
                show(pause(StoryShows::OTHER, 300 + 2500 * chance()));
            }
        }
        if (label.find("Takes") != std::string::npos){
            show(question([](bool){}));
            show(text());
        }
        const bool sea = label.find("Sea Skim") != std::string::npos || label.find("the sea") != std::string::npos;
        if (label.find("heals the party") != std::string::npos){
            show(question([this](bool yes){
                if (yes){
                    m_party.fill(1);
                    m_healed++;
                }
            }));
            show(text());
        }
        if (label.find("Strong Push") != std::string::npos){
            show(question([this](bool yes){ m_block_asked = yes; m_wrong_answers += yes ? 0 : 1; }));
            show(text());
        }
        if (sea || label.find("switch") != std::string::npos){
            //  Use it?
            show(question([this](bool yes){ m_wrong_answers += yes ? 0 : 1; }));
            if (sea){
                show(pause(StoryShows::OTHER, 1800));
            }else{
                show(text());
            }
        }
        if (std::string(step.text) == "quiz"){
            //  Magmar, eight, not very effective, false, and any.
            static constexpr size_t ROWS[] = {2, 2, 2, 3, 6};
            static constexpr size_t RIGHT[] = {0, 1, 1, 1, 6};
            for (size_t c = 0; c < std::size(ROWS); c++){
                show(text());
                show(text());
                show(quiz_question(ROWS[c], RIGHT[c]));
                show(pause(StoryShows::OTHER, 500));
                show(text());
                show(pause(StoryShows::OTHER, 2500));
            }
        }
        if (std::string(step.text) == "show"){
            ask_for_pokemon();
        }
        if (std::string(step.text) == "level"){
            ask_for_pokemon();
            m_guarded = m_times_too_weak < m_settings.too_weak;
            m_times_too_weak += m_guarded ? 1 : 0;
        }
        if (label.find("double battle") != std::string::npos){
            m_battles++;
            m_battles_of_two++;
            m_fight = Fight{.opponents = 2};
            show(pause(StoryShows::WHITE, 300));
            show(pause(StoryShows::OTHER, 900));
            Card starts = text(true);
            starts.then = [this]{
                show_first({pause(StoryShows::OTHER, 1200), two_menu(false)});
            };
            show(starts);
            show(text());
        }else if (label.find("battle") != std::string::npos){
            const bool brock = label.find("Brock") != std::string::npos;
            const bool two = label.find("Miguel") != std::string::npos || label.find("Misty") != std::string::npos;
            const bool surge = label.find("Surge") != std::string::npos;
            const bool erika = label.find("Erika") != std::string::npos;
            const bool blaine = label.find("Blaine") != std::string::npos;
            const bool league = m_steps[m_step + 1]->type == StepType::ITEMS;
            for (Card& card : battle_cards(league ? 5 : surge || erika || blaine ? 3 : brock || two ? 2 : 1, brock)){
                show(std::move(card));
            }
            m_fight.grass = erika;
            show(text());
            if (label.find("Snorlax") != std::string::npos){
                //  Beaten, it can be caught.
                m_wild = "snorlax";
                show(text());
                show(catch_menu(false));
            }
            if (m_steps[m_step + 1]->type == StepType::ITEMS && !league_battle()){
                break;
            }
            if (surge && m_times_lost < m_settings.loses){
                Card black = pause(StoryShows::BLACK, 2000);
                black.then = [this]{ lose(); };
                show(black);
                break;
            }
        }
        if (label.find("partner") != std::string::npos){
            show(question([](bool){}));
            show(text());
        }
        if (label.find("Clothes") != std::string::npos){
            //  It wants to play, until a B.
            show(pause(StoryShows::BLACK, 700));
            show(Card{.shows = StoryShows::PAGE, .rows = 1, .a = [](size_t){ return false; }, .b = []{ return true; }, .partner = true});
            show(pause(StoryShows::BLACK, 700));
            show(text());
        }
        Card black = pause(StoryShows::BLACK, 900);
        black.then = [this]{ next_step(); };
        show(black);
        break;
    }
    case StepType::SCENE_CATCH:
        show(text());
        show(text());
        show(pause(StoryShows::OTHER, 1500));
        show(text());
        meet_wild(true);
        break;
    case StepType::FLY:
        //  Before a Pokemon Center.
        place_player({});
        break;
    case StepType::THE_END:
        show(text());
        show(text());
        for (Card& card : battle_cards(6, false)){
            show(std::move(card));
        }
        show(text());
        if (!league_battle()){
            break;
        }
        for (size_t c = 0; c < 12; c++){
            show(text());
            if (c % 3 == 2){
                show(pause(c == 5 ? StoryShows::BLACK : StoryShows::OTHER, 1500 + 6000 * chance()));
            }
        }
        {
            //  The team in the Hall of Fame, and the credits. Now and then those
            //  look like a text.
            Card film = pause(StoryShows::WHITE, 2000);
            film.then = [this]{ m_ended = true; };
            show(film);
            for (size_t c = 0; c < 11; c++){
                Card names = pause(StoryShows::OTHER, 17000);
                names.credits = true;
                show(names);
                Card like_text = pause(StoryShows::TEXT, 1200);
                like_text.battle = c % 3 == 1;
                show(like_text);
            }
        }
        //  At home, and free to walk.
        show(text());
        show(text());
        break;
    case StepType::HEAL:
        //  Just inside the door.
        m_at = {(chance() - 0.5) * 0.4, 0.2};
        break;
    case StepType::LIFT:
        //  Before its doors.
        m_at = {(chance() - 0.5) * 0.3, 0};
        m_along = 0;
        break;
    case StepType::PUSH:
        //  With the last push the player stays behind, a tile from the block.
        m_at = way_of(step.degrees) * (1. - step.count);
        m_along = 0;
        m_block = m_at + way_of(step.degrees);
        m_pushes = 0;
        m_leans_ms = 0;
        break;
    case StepType::LESSON:
    case StepType::SHOP:
    case StepType::ITEMS:
        place_player(keep_place ? m_at : GroundPoint{(chance() - 0.5) * 0.3, (chance() - 0.5) * 0.3});
        break;
    case StepType::CATCH:
    case StepType::TRAIN:
    case StepType::KINDS:
        //  How many kinds are enough is for the player to know.
        m_to_catch = step.type == StepType::KINDS ? 1000 : step.count;
        m_walked = 0;
        place_player(keep_place ? m_at : GroundPoint());
        break;
    }
}

void MadeUpLetsGo::start_new_game(){
    m_cards.clear();
    m_step = 0;
    enter_step(false);
}
void MadeUpLetsGo::start_at(const std::string& checkpoint_id){
    m_cards.clear();
    m_step = 0;
    while (checkpoint() != checkpoint_id && !checkpoint().empty()){
        m_step++;
    }
    m_at = {};
    while (m_kinds.size() < m_settings.kinds){
        m_kinds.insert("kind " + std::to_string(m_kinds.size() + 1));
    }
    enter_step(true);
    m_save = {m_step, m_at, m_kinds};
}
void MadeUpLetsGo::start_at_step(const std::string& checkpoint_id, StepType type, size_t skip){
    start_at(checkpoint_id);
    while (!checkpoint().empty() && (m_steps[m_step]->type != type || skip > 0)){
        skip -= m_steps[m_step]->type == type ? 1 : 0;
        m_step++;
    }
    m_cards.clear();
    enter_step(false);
}
bool MadeUpLetsGo::load_save(){
    if (!m_save){
        return false;
    }
    m_cards.clear();
    m_lost = false;
    m_tilt = 0;
    m_step = m_save->step;
    m_at = m_save->at;
    m_kinds = m_save->kinds;
    m_party.fill(1);
    m_bought.clear();
    m_medicines.assign(m_settings.medicines, 2);
    m_ms += 30000;
    enter_step(true);
    return true;
}


void MadeUpLetsGo::advance(double ms){
    m_scope.throw_if_cancelled();
    while (ms > 0){
        const double part = std::min(ms, 25.);
        ms -= part;
        m_ms += part;
        if (m_cards.empty()){
            move(part);
            continue;
        }
        m_card_ms += part;
        const Card& card = m_cards.front();
        if (card.ms > 0 && m_card_ms >= card.ms){
            close_card();
        }
    }
}
bool MadeUpLetsGo::slide(double ms){
    if (m_step >= m_steps.size() || m_steps[m_step]->type != StepType::WALK){
        return false;
    }
    const std::vector<RouteSlide>& slides = route().slides();
    if (slides.empty()){
        return false;
    }
    //  Somebody who stands next to an arrow has to step onto it.
    if (!m_slide && m_tilt > 0){
        for (size_t c = m_next_slide; c < slides.size(); c++){
            const GroundPoint from = m_at - route().at(slides[c].from);
            if (std::abs(from.x) < 0.5 && std::abs(from.y) < 0.5 && std::abs(m_along - slides[c].from) < 1){
                m_slide = c;
                m_along = slides[c].from;
                m_at = route().at(m_along);
                break;
            }
        }
    }
    if (m_slide){
        constexpr double SPEED = 2.4;
        m_along = std::min(m_along + SPEED * ms / 1000, slides[*m_slide].to);
        m_at = route().at(m_along);
        if (m_along >= slides[*m_slide].to){
            m_next_slide = *m_slide + 1;
            m_slide = std::nullopt;
            m_slide_ends = m_ms;
        }
        return true;
    }
    //  The player turns around once more.
    return m_ms - m_slide_ends < 100;
}
void MadeUpLetsGo::move(double ms){
    if (slide(ms)){
        return;
    }
    if (m_tilt <= 0 || m_ms < m_frozen_until || m_step >= m_steps.size()){
        return;
    }
    const GroundPoint way = way_of(m_degrees) * (m_settings.speed * m_tilt * ms / 1000);
    if (inside()){
        move_inside(way);
        return;
    }
    if (at_block()){
        move_at_block(way, ms);
        return;
    }
    const Route& walk = route();
    //  Around the arrows the walk goes to a tile and back beside itself.
    auto nearest = [&](const GroundPoint& at){
        const double along = walk.nearest(at, m_along - 1.5, m_along + 2);
        if (walk.slides().empty() || (walk.at(along) - at).length() < 0.5){
            return along;
        }
        const double later = walk.nearest(at, m_along, m_along + 8);
        return (walk.at(later) - at).length() < 0.5 ? later : along;
    };
    auto free = [&](const GroundPoint& at){
        return (walk.at(nearest(at)) - at).length() < m_settings.corridor;
    };
    const GroundPoint before = m_at;
    for (const GroundPoint& part : {way, GroundPoint{way.x, 0}, GroundPoint{0, way.y}}){
        if (free(m_at + part)){
            m_at = m_at + part;
            break;
        }
    }
    m_along = nearest(m_at);
    m_walked += (m_at - before).length();
    if (!walk.slides().empty() && (walk.at(m_along) - m_at).length() > 0.5){
        //  The next tile begins half a tile from the middle of this one.
        m_wrong_tiles++;
    }
    check_place();
}
bool MadeUpLetsGo::inside() const{
    return m_lost || (m_step < m_steps.size() && m_steps[m_step]->type == StepType::HEAL);
}
void MadeUpLetsGo::lose(){
    m_lost = true;
    m_times_lost++;
    m_at = {0, 2};
}
bool MadeUpLetsGo::league_battle(){
    //  Who starts it with less has no chance.
    const bool wins = m_party[0] >= 0.45 && m_times_lost >= m_settings.loses;
    Card black = pause(StoryShows::BLACK, 1500);
    black.then = [this, wins]{
        if (!wins){
            lose();
            return;
        }
        m_party[0] = std::max(0.05, m_party[0] - 0.35 - 0.25 * chance());
        m_party[1] = chance() < 0.5 ? 0 : m_party[1];
        m_party[2] = std::max(0.02, m_party[2] - 0.5 * chance());
        if (m_steps[m_step]->type == StepType::SCENE){
            next_step();
        }
    };
    show(black);
    return wins;
}
void MadeUpLetsGo::move_inside(const GroundPoint& way){
    //  The counter is 2.2 tiles ahead, and the door is in the wall behind.
    m_at.x = std::clamp(m_at.x + way.x, -3.5, 3.5);
    m_at.y = std::clamp(m_at.y + way.y, 0., 2.2);
    if (!m_lost && m_at.y <= 0 && way.y < 0 && std::abs(m_at.x) < 0.6){
        Card black = pause(StoryShows::BLACK, 900);
        black.then = [this]{ next_step(); };
        show(black);
    }
}
bool MadeUpLetsGo::at_block() const{
    return m_step < m_steps.size() && m_steps[m_step]->type == StepType::PUSH;
}
bool MadeUpLetsGo::block_of_scene() const{
    return at_block() && m_pushes == 0 && m_step > 0 && m_steps[m_step - 1]->type == StepType::SCENE;
}
void MadeUpLetsGo::move_at_block(const GroundPoint& way, double ms){
    const StepData& step = *m_steps[m_step];
    const GroundPoint ahead = way_of(step.degrees);
    auto against = [&](const GroundPoint& at){
        const GroundPoint block = m_block - at;
        return std::max(std::abs(block.x), std::abs(block.y)) < 0.9;
    };
    if (!against(m_at + way)){
        m_at = m_at + way;
        m_leans_ms = 0;
        return;
    }
    const GroundPoint block = m_block - m_at;
    const double aside = std::abs(block.x * ahead.y - block.y * ahead.x);
    if (aside > 0.6 || way.x * ahead.x + way.y * ahead.y < 0.95 * way.length() || (m_settings.block_asks && !m_block_asked)){
        m_leans_ms = 0;
        return;
    }
    if (m_leans_ms <= 0 && chance() < m_settings.wild_at_block){
        m_leans_ms = ms;
        meet_wild(false);
        return;
    }
    m_leans_ms += ms;
    if (m_leans_ms < 750){
        return;
    }
    m_leans_ms = 0;
    m_block = m_block + ahead;
    m_frozen_until = m_ms + 650;
    m_pushes++;
    if (m_pushes > step.count){
        m_wrong_pushes++;
    }
    if (m_pushes == step.count && std::string(step.text) == "switch"){
        show(pause(StoryShows::OTHER, 600));
        show(text());
        //  The camera goes to a wall that comes down, and back.
        show(pause(StoryShows::OTHER, 3500));
        Card last = text();
        last.then = [this]{ next_step(); };
        show(last);
    }
}
void MadeUpLetsGo::ask_nurse(){
    if (m_at.y < 1.9 || std::abs(m_at.x - m_settings.nurse) > 0.5){
        return;
    }
    show(text());
    show(question([this](bool yes){
        if (!yes){
            return;
        }
        std::vector<Card> cards;
        cards.emplace_back(text());
        Card heals = pause(StoryShows::OTHER, 3800);
        heals.then = [this]{ m_healed++; };
        cards.emplace_back(heals);
        cards.emplace_back(text());
        show_first(std::move(cards));
    }));
    show(text());
}
void MadeUpLetsGo::ask_for_pokemon(){
    show(Card{
        .shows = StoryShows::PAGE, .rows = 6,
        .a = [](size_t){ return true; },
        .b = [this]{
            m_showed_nothing++;
            show_first({text(), Card{.shows = StoryShows::PAGE, .rows = 6, .a = [](size_t){ return true; }}});
            return true;
        },
    });
    show(text());
    Card black = pause(StoryShows::BLACK, 1500);
    show(black);
    show(text());
}
void MadeUpLetsGo::ask_teacher(){
    if (m_at.length() > 1.2 || m_settings.no_lesson){
        return;
    }
    const Color WATER(70, 140, 220);
    const Color ELECTRIC(240, 220, 90);
    const Color FIRE(253, 172, 90);
    const Color PSYCHIC(252, 158, 145);
    const Color FLYING(125, 153, 203);
    const Color DARK(95, 90, 105);
    const bool second = std::string(m_steps[m_step]->text) == "grass";
    std::vector<Color> moves = m_settings.eevee ? std::vector<Color>{WATER, ELECTRIC, FIRE} : std::vector<Color>{ELECTRIC};
    size_t right = m_settings.eevee ? 1 : 0;
    if (second){
        //  After those of the first teacher.
        right = moves.size();
        moves.emplace_back(m_settings.eevee ? PSYCHIC : FLYING);
        if (m_settings.eevee){
            moves.emplace_back(DARK);
        }
    }
    show(text());
    show(question([this, moves, right, second](bool yes){
        if (!yes){
            return;
        }
        show_first({Card{
            .shows = StoryShows::LESSON, .rows = moves.size(),
            .a = [this, moves, right, second](size_t row){
                std::vector<Card> cards;
                cards.emplace_back(text(true));
                cards.emplace_back(question([this, type = moves[row], learns = row == right, second](bool forget){
                    if (!forget){
                        return;
                    }
                    show_first({Card{
                        .shows = StoryShows::LEARN, .rows = 5,
                        .a = [this, learns, second](size_t old){
                            if (old == 4){
                                return false;
                            }
                            if (second){
                                m_against_grass = learns && old == 3;
                            }else{
                                m_lesson = learns && old == 1;
                            }
                            show_first({text(true), text(true)});
                            return true;
                        },
                        .b = [this]{
                            show_first({question([](bool){}, true)});
                            return true;
                        },
                        .type = type,
                    }});
                }));
                show_first(std::move(cards));
                return true;
            },
            .b = []{ return true; },
        }});
    }));
    show(text());
}
void MadeUpLetsGo::ask_clerk(){
    if (m_at.length() > 1.2 || m_settings.no_shop){
        return;
    }
    show(text());
    show(clerk_asks());
}
MadeUpLetsGo::Card MadeUpLetsGo::clerk_asks(){
    return question([this](bool buys){
        if (buys){
            show_first({pause(StoryShows::OTHER, 400), shop_list()});
        }else{
            show_first({text()});
        }
    });
}
MadeUpLetsGo::Card MadeUpLetsGo::shop_list(){
    return Card{
        .shows = StoryShows::SHOP, .rows = std::size(PRICES),
        .a = [this](size_t row){
            m_amount = 1;
            show_first({pause(StoryShows::OTHER, 300), shop_amount(row)});
            return false;
        },
        .b = [this]{
            show_first({clerk_asks()});
            return true;
        },
    };
}
MadeUpLetsGo::Card MadeUpLetsGo::shop_amount(size_t row){
    //  Who loses a battle pays.
    int money = m_settings.money + 500 * (int)m_battles;
    for (const auto& [thing, count] : m_bought){
        money -= PRICES[thing] * count;
    }
    const int most = money / PRICES[row];
    if (most < 1){
        return text();
    }
    return Card{
        .shows = StoryShows::AMOUNT, .rows = 1,
        .a = [this, row](size_t){
            //  The list shows for a moment.
            show_first({pause(StoryShows::SHOP, 300), question([this, row](bool pays){
                if (pays){
                    m_bought[row] += m_amount;
                    if (row == FULL_RESTORE){
                        m_medicines.resize(std::max(m_medicines.size(), m_settings.medicines + 1), 0);
                        m_medicines.back() += m_amount;
                    }
                    show_first({text(), text()});
                }
            })});
            return true;
        },
        .b = []{ return true; },
        .flick = [this, most](size_t, double degrees){
            m_amount = std::min(m_amount + (degrees == 90 ? 10 : degrees == 0 ? 1 : 0), most);
            return true;
        },
    };
}
MadeUpLetsGo::Card MadeUpLetsGo::bag(){
    return Card{
        .shows = StoryShows::BAG, .rows = 16,
        .a = [this](size_t row){
            if (row == 1 && !m_medicines.empty()){
                m_medicine = 0;
                m_first_row = 0;
                show_first({pause(StoryShows::BAG, 200), pocket()});
            }else if (row != 1){
                show_first({Card{.shows = StoryShows::PAGE, .rows = 1, .b = []{ return true; }}});
            }
            return false;
        },
        .b = []{ return true; },
        .flick = [this](size_t cursor, double degrees){
            size_t& now = m_cards.front().cursor;
            now = degrees == 90 && cursor % 4 < 3 ? cursor + 1 : degrees == 270 && cursor % 4 > 0 ? cursor - 1
                : degrees == 180 && cursor < 12 ? cursor + 4 : degrees == 0 && cursor >= 4 ? cursor - 4 : cursor;
            return true;
        },
    };
}
MadeUpLetsGo::Card MadeUpLetsGo::pocket(){
    return Card{
        .shows = StoryShows::POCKET, .rows = m_medicines.size(), .cursor = m_medicine,
        .a = [this](size_t row){
            m_medicine = row;
            show_first({pause(StoryShows::OTHER, 150), item()});
            return true;
        },
        .b = []{ return true; },
        .flick = [this](size_t cursor, double degrees){
            const size_t count = m_medicines.size();
            const size_t rows = (count + 3) / 4;
            size_t column = cursor % 4;
            size_t row = cursor / 4;
            if (degrees == 90 || degrees == 270){
                column = std::min<size_t>(column + (degrees == 90 ? 1 : 0), 3) - (degrees == 270 && column > 0 ? 1 : 0);
            }else if (degrees == 180){
                row = row + 1 < rows ? row + 1 : m_settings.pocket_goes_round ? 0 : row;
            }else{
                row = row > 0 ? row - 1 : m_settings.pocket_goes_round ? rows - 1 : row;
            }
            m_medicine = m_cards.front().cursor = std::min(row * 4 + column, count - 1);
            row = m_medicine / 4;
            m_first_row = std::clamp(m_first_row, row > 0 ? row - 1 : 0, row);
            return true;
        },
    };
}
MadeUpLetsGo::Card MadeUpLetsGo::item(){
    return Card{
        .shows = StoryShows::ITEM, .rows = 3,
        .a = [this](size_t row){
            show_first({pause(StoryShows::OTHER, 150), row == 0 ? patient() : pocket()});
            return true;
        },
        .b = [this]{ show_first({pocket()}); return true; },
    };
}
MadeUpLetsGo::Card MadeUpLetsGo::patient(){
    return Card{
        .shows = StoryShows::POCKET, .rows = 6,
        .a = [this](size_t pokemon){ use_item(pokemon); return true; },
        .b = [this]{ show_first({pocket()}); return true; },
        .flick = [this](size_t cursor, double degrees){
            m_cards.front().cursor = degrees == 90 ? (cursor + 1) % 6 : degrees == 270 ? (cursor + 5) % 6 : cursor;
            return true;
        },
        .chooses = true,
    };
}
void MadeUpLetsGo::use_item(size_t pokemon){
    const bool full = m_medicine >= m_settings.medicines;
    const double hp = m_party[pokemon];
    //  The first one is a Potion.
    const double after = hp <= 0 || hp >= 1 ? hp : full ? 1 : m_medicine == 0 ? std::min(1., hp + 0.08) : hp;
    if (after == hp){
        m_medicine_wasted++;
        show_first({text(), patient()});
        return;
    }
    m_medicine_used++;
    Card rising{.shows = StoryShows::POCKET, .ms = 1100, .rises = std::pair(pokemon, after)};
    rising.then = [this, pokemon, after]{ m_party[pokemon] = after; };
    const bool more = --m_medicines[m_medicine] > 0;
    if (!more){
        m_medicines.erase(m_medicines.begin() + (ptrdiff_t)m_medicine);
        m_medicine = m_medicine > 0 ? m_medicine - 1 : 0;
    }
    show_first({std::move(rising), text(), more ? patient() : pocket()});
}

void MadeUpLetsGo::enter_lift(){
    const StepData& step = *m_steps[m_step];
    show(pause(StoryShows::OTHER, 1600));
    //  Silph Co. has eleven rows, and ten of them are on the screen.
    const bool is_long = std::string(step.text) == "end";
    show(Card{
        .shows = StoryShows::LESSON, .rows = is_long ? 11u : 3u,
        .a = [this, right = is_long ? 10u - step.count : (size_t)step.count](size_t row){
            if (row != right){
                //  Another floor, and back.
                m_wrong_floors++;
                show_first({pause(StoryShows::BLACK, 1500)});
                return true;
            }
            Card black = pause(StoryShows::BLACK, 1500);
            black.then = [this]{ next_step(); };
            show_first({pause(StoryShows::OTHER, 900), black, pause(StoryShows::OTHER, 1500)});
            return true;
        },
        .b = []{ return true; },
    });
}
void MadeUpLetsGo::check_place(){
    const StepData& step = *m_steps[m_step];
    if (step.type == StepType::FLY){
        return;
    }
    if (step.type == StepType::LIFT){
        const double ahead = m_at.x * way_of(step.degrees).x + m_at.y * way_of(step.degrees).y;
        if (!m_settings.lift_wants_a && ahead > 0.5){
            enter_lift();
        }
        return;
    }
    if (step.type == StepType::LESSON || step.type == StepType::SHOP || step.type == StepType::ITEMS){
        if (m_at.length() > 1.5){
            next_step(true);
        }
        return;
    }
    if (trains(step)){
        //  On to what comes after it: with fewer than planned, too.
        const double here = route_of(*step.walk).length();
        if (m_along > here + std::min(1.5, 0.6 * (route().length() - here)) && route().length() > here + 0.5){
            m_step = after_training(m_step);
            enter_step(true);
        }else if (m_walked > 9){
            m_walked = 9 * chance() - 5;
            meet_wild(false);
        }
        return;
    }
    if (step.type == StepType::CATCH){
        if (m_walked > 14){
            m_walked = 14 * chance() - 6;
            meet_wild(false);
        }
        return;
    }
    for (size_t i = 0; i < m_meets.size(); i++){
        if (m_along < m_meets[i].along){
            continue;
        }
        const Who who = m_meets[i].who;
        if (who == Who::GUARD){
            show(text());
            m_at = {};
            m_along = 0;
            return;
        }
        m_meets.erase(m_meets.begin() + (ptrdiff_t)i);
        if (who == Who::CIRCLE){
            show(pause(StoryShows::WHITE, 1100));
            show(pause(StoryShows::OTHER, 400));
            show(text());
        }else if (who == Who::TRAINER){
            show(text());
            for (Card& card : battle_cards(1 + m_random() % 2, false)){
                show(std::move(card));
            }
            show(text());
            show(pause(StoryShows::BLACK, 500));
        }else{
            meet_wild(false);
        }
        return;
    }
    const double left = route().length() - m_along;
    if (step.end == WalkEnd::DOOR && left < 0.3 && (route().end() - m_at).length() < 0.8){
        //  The warp panels of this gym: a flash, and a flight to the next one.
        const bool flies = std::string(step.walk->name).find("SaffronGym_") == 0 && step.degrees < 0;
        Card black = flies ? pause(StoryShows::OTHER, 4500) : pause(StoryShows::BLACK, 700);
        black.then = [this]{ next_step(); };
        show(black);
    }
    //  The table waits for an A.
    if (step.end == WalkEnd::SCENE && left < 0.8 && std::string(step.label).find("table") == std::string::npos){
        next_step();
    }
}


//
//  What is on the screen instead
//

void MadeUpLetsGo::show(Card card){
    if (m_cards.empty()){
        m_card_ms = 0;
        m_tilt = 0;
    }
    m_cards.emplace_back(std::move(card));
}
void MadeUpLetsGo::show_first(std::vector<Card> cards){
    m_card_ms = 0;
    m_cards.insert(
        m_cards.begin(),
        std::make_move_iterator(cards.begin()), std::make_move_iterator(cards.end())
    );
}
void MadeUpLetsGo::close_card(){
    const std::function<void()> then = std::move(m_cards.front().then);
    m_cards.pop_front();
    m_card_ms = 0;
    if (then){
        then();
    }
}
MadeUpLetsGo::Card MadeUpLetsGo::text(bool battle){
    return Card{.shows = StoryShows::TEXT, .battle = battle, .rows = 1};
}
MadeUpLetsGo::Card MadeUpLetsGo::pause(StoryShows shows, double ms){
    return Card{.shows = shows, .ms = ms};
}
MadeUpLetsGo::Card MadeUpLetsGo::quiz_question(size_t rows, size_t right){
    return Card{
        .shows = StoryShows::CHOICE, .rows = rows,
        .a = [this, right](size_t row){
            m_quiz_questions++;
            if (right < 6 && row != right){
                //  A battle with somebody of the gym.
                m_wrong_answers++;
                show_first(battle_cards(1, false));
            }
            return true;
        },
        .b = []{ return false; },
    };
}
MadeUpLetsGo::Card MadeUpLetsGo::question(std::function<void(bool yes)> answer, bool battle){
    return Card{
        .shows = StoryShows::CHOICE, .battle = battle,
        .a = [answer](size_t){ answer(true); return true; },
        .b = [answer]{ answer(false); return true; },
    };
}

void MadeUpLetsGo::button(Button button){
    if (m_cards.empty()){
        if (m_step >= m_steps.size()){
            if (button == BUTTON_X){
                open_menu();
            }
            return;
        }
        const StepData& step = *m_steps[m_step];
        if (button == BUTTON_X){
            open_menu();
        }else if (button == BUTTON_A && inside()){
            ask_nurse();
        }else if (button == BUTTON_A && step.type == StepType::LESSON){
            ask_teacher();
        }else if (button == BUTTON_A && step.type == StepType::SHOP){
            ask_clerk();
        }else if (button == BUTTON_A && step.type == StepType::LIFT){
            enter_lift();
        }else if (button == BUTTON_A && at_block()){
            if (m_settings.block_asks && !m_block_asked && (m_block - m_at).length() < 1.4){
                show(question([this](bool yes){ m_block_asked = yes; }));
                show(text());
            }
        }else if (button == BUTTON_A && step.type == StepType::WALK
            && (step.end == WalkEnd::SCENE || step.end == WalkEnd::TALK)
            && (route().end() - m_at).length() < 1.4
        ){
            next_step();
        }
        return;
    }
    Card& card = m_cards.front();
    //  The game takes nothing in the first moment.
    if (m_card_ms < 100 || card.ms > 0){
        return;
    }
    if (button == BUTTON_Y && card.shows == StoryShows::MAIN_MENU){
        open_options();
        return;
    }
    if (button == BUTTON_A){
        const std::function<bool(size_t)> a = card.a;
        const size_t cursor = card.cursor;
        const size_t before = m_cards.size();
        if (!a){
            if (card.shows != StoryShows::PAGE && card.shows != StoryShows::KEYBOARD){
                close_card();
            }
        }else if (a(cursor)){
            //  What it put before itself stays.
            const size_t added = m_cards.size() > before ? m_cards.size() - before : 0;
            const std::function<void()> then = std::move(m_cards[added].then);
            m_cards.erase(m_cards.begin() + (ptrdiff_t)added);
            m_card_ms = 0;
            if (then){
                then();
            }
        }
    }else if (button == BUTTON_B){
        const std::function<bool()> b = card.b;
        if (b){
            const size_t before = m_cards.size();
            if (b()){
                const size_t added = m_cards.size() > before ? m_cards.size() - before : 0;
                m_cards.erase(m_cards.begin() + (ptrdiff_t)added);
                m_card_ms = 0;
            }
        }else if (card.shows == StoryShows::TEXT){
            close_card();
        }
    }
}
void MadeUpLetsGo::flick(double degrees){
    Card& card = m_cards.front();
    if (card.ms > 0 || m_card_ms < 60){
        return;
    }
    if (card.flick && card.flick(card.cursor, degrees)){
        return;
    }
    const bool sideways = card.shows == StoryShows::MAIN_MENU || card.shows == StoryShows::TARGETS
        || (card.shows == StoryShows::BATTLE_MENU && card.second);
    const int way = sideways
        ? (degrees == 90 ? 1 : degrees == 270 ? -1 : 0)
        : (degrees == 180 ? 1 : degrees == 0 ? -1 : 0);
    if (card.rows > 1 && way != 0){
        card.cursor = (card.cursor + card.rows + (size_t)(way + (int)card.rows)) % card.rows;
    }
}


//
//  Battles
//

MadeUpLetsGo::Card MadeUpLetsGo::battle_menu(){
    return Card{
        .shows = StoryShows::BATTLE_MENU, .battle = true, .rows = 1,
        .a = [this](size_t){
            Card moves{
                .shows = StoryShows::MOVES, .battle = true, .rows = 4, .cursor = m_fight.cursor,
                .a = [this](size_t slot){
                    m_fight.cursor = slot;
                    use_move(slot);
                    return true;
                },
                .hp = m_fight.hp,
            };
            show_first({std::move(moves)});
            return true;
        },
        .hp = m_fight.hp,
    };
}
std::vector<MadeUpLetsGo::Card> MadeUpLetsGo::battle_cards(size_t opponents, bool rock){
    m_battles++;
    m_fight = Fight{.opponents = opponents, .rock = rock};
    std::vector<Card> ret;
    ret.emplace_back(pause(StoryShows::WHITE, 300));
    ret.emplace_back(pause(StoryShows::OTHER, 900));
    Card starts = text(true);
    starts.then = [this]{
        std::vector<Card> cards;
        cards.emplace_back(pause(StoryShows::OTHER, 1200));
        cards.emplace_back(battle_menu());
        show_first(std::move(cards));
    };
    ret.emplace_back(std::move(starts));
    //  (The menu puts what comes next before the cards after it.)
    return ret;
}
void MadeUpLetsGo::use_move(size_t slot){
    //  Thunder Shock or Tackle, Growl, Tail Whip or Double Kick, Quick Attack.
    double took = 0;
    if (slot == 0){
        took = m_fight.rock ? 0 : m_settings.eevee ? 0.3 : m_fight.grass ? 0.15 : 0.4;
    }else if (slot == 1){
        took = m_lesson && !m_fight.rock ? (m_fight.grass ? 0.15 : 0.6) : 0;
    }else if (slot == 2){
        took = m_double_kick ? (m_fight.rock ? 0.6 : m_fight.grass ? 0.15 : 0.3) : 0;
    }else if (slot == 3){
        took = m_fight.rock ? 0.08 : m_against_grass ? 0.5 : 0.3;
    }
    took *= 0.8 + 0.4 * chance();
    m_fight.hp = std::max(0., m_fight.hp - took);
    m_fight.turns++;

    std::vector<Card> cards;
    Card says = pause(StoryShows::TEXT, 700);
    says.battle = true;
    cards.emplace_back(says);
    cards.emplace_back(pause(StoryShows::OTHER, 900));
    if (m_fight.hp <= 0.005){
        cards.emplace_back(says);
        m_fight.hp = 1;
        m_fight.opponents--;
        if (m_fight.opponents > 0){
            cards.emplace_back(says);
            cards.emplace_back(pause(StoryShows::OTHER, 1200));
            cards.emplace_back(battle_menu());
        }else{
            cards.emplace_back(text(true));
            if (!m_learnt_asked && m_battles >= 3){
                m_learnt_asked = true;
                for (Card& card : learn_cards()){
                    cards.emplace_back(std::move(card));
                }
            }
            cards.emplace_back(text(true));
        }
    }else if (m_fight.turns == 3 && !m_fight.fainted){
        //  The Pokemon faints, and another has to go.
        m_fight.fainted = true;
        cards.emplace_back(text(true));
        cards.emplace_back(Card{
            .shows = StoryShows::PAGE, .battle = true, .rows = 6,
            .a = [this](size_t row){
                if (row == 0){
                    return false;
                }
                std::vector<Card> next;
                next.emplace_back(Card{.shows = StoryShows::PAGE, .battle = true, .rows = 1, .a = [](size_t){ return true; }});
                next.emplace_back(pause(StoryShows::OTHER, 1000));
                next.emplace_back(battle_menu());
                show_first(std::move(next));
                return true;
            },
            .b = []{ return false; },
            .flick = [this](size_t row, double degrees){
                m_cards.front().cursor = degrees == 90 ? (row + 1) % 6 : row;
                return true;
            },
        });
    }else{
        cards.emplace_back(says);
        cards.emplace_back(pause(StoryShows::OTHER, 700));
        cards.emplace_back(battle_menu());
    }
    show_first(std::move(cards));
}
Color MadeUpLetsGo::type_of(size_t slot) const{
    return slot == 2 && m_double_kick ? Color(222, 95, 135)
        : (slot == 0 && !m_settings.eevee) || (slot == 1 && m_lesson) ? Color(240, 220, 90)
        : slot == 3 && m_against_grass ? (m_settings.eevee ? Color(252, 158, 145) : Color(143, 168, 221))
        : Color(180, 185, 182);
}
MadeUpLetsGo::Card MadeUpLetsGo::two_menu(bool second){
    constexpr size_t BACK = 3;
    return Card{
        .shows = StoryShows::BATTLE_MENU, .battle = true,
        .rows = second ? 4u : 3u, .cursor = second && m_settings.starts_on_back ? BACK : 0,
        .a = [this, second](size_t row){
            if (row != 0 && row != BACK){
                return false;
            }
            show_first({row == BACK ? two_menu(false) : two_moves(second)});
            return true;
        },
        .second = second,
    };
}
MadeUpLetsGo::Card MadeUpLetsGo::two_moves(bool second){
    return Card{
        .shows = StoryShows::MOVES, .battle = true, .rows = 4,
        .a = [this, second](size_t slot){
            m_fight.plans[second ? 1 : 0].slot = slot;
            show_first({pause(StoryShows::OTHER, 400), two_targets(second)});
            return true;
        },
        .second = second,
    };
}
MadeUpLetsGo::Card MadeUpLetsGo::two_targets(bool second){
    return Card{
        .shows = StoryShows::TARGETS, .battle = true, .rows = 2,
        .a = [this, second](size_t row){
            m_fight.plans[second ? 1 : 0].target = row;
            if (second){
                use_two();
            }else{
                show_first({pause(StoryShows::OTHER, 500), two_menu(true)});
            }
            return true;
        },
    };
}
void MadeUpLetsGo::use_two(){
    std::vector<Card> cards;
    Card says = pause(StoryShows::TEXT, 700);
    says.battle = true;
    for (size_t mine = 0; mine < 2; mine++){
        const Fight::Plan& plan = m_fight.plans[mine];
        const bool electric = mine == 0 && ((plan.slot == 0 && !m_settings.eevee) || (plan.slot == 1 && m_lesson));
        const double took = (electric ? 0.45 : plan.slot == 0 || plan.slot == 3 ? 0.25 : 0) * (0.8 + 0.4 * chance());
        //  One that is gone already: it hits the other.
        double& hp = m_fight.both[m_fight.both[plan.target] > 0 ? plan.target : 1 - plan.target];
        hp = hp - took < 0.01 ? 0 : hp - took;
        cards.emplace_back(says);
        cards.emplace_back(pause(StoryShows::OTHER, 900));
    }
    if (m_fight.both[0] <= 0 && m_fight.both[1] <= 0){
        cards.emplace_back(text(true));
        cards.emplace_back(text(true));
    }else{
        cards.emplace_back(two_menu(false));
    }
    show_first(std::move(cards));
}
std::vector<MadeUpLetsGo::Card> MadeUpLetsGo::learn_cards(){
    std::vector<Card> ret;
    ret.emplace_back(text(true));
    ret.emplace_back(question([this](bool yes){
        if (!yes){
            return;
        }
        std::vector<Card> cards;
        cards.emplace_back(Card{
            .shows = StoryShows::LEARN, .rows = 5,
            .a = [this](size_t row){
                if (row == 4){
                    return false;
                }
                m_double_kick = row == 2;
                return true;
            },
            .b = [this]{
                show_first({question([](bool){}, true)});
                return true;
            },
        });
        cards.emplace_back(text(true));
        show_first(std::move(cards));
    }, true));
    return ret;
}


//
//  Wild Pokemon
//

size_t MadeUpLetsGo::kinds_wanted() const{
    for (size_t c = m_step; c > 0; c--){
        if (m_steps[c - 1]->type == StepType::KINDS){
            return m_steps[c - 1]->count;
        }
    }
    return 0;
}

std::string MadeUpLetsGo::wild_here(){
    static const char* const WILD[] = {
        "rattata", "pidgey", "oddish", "zubat", "geodude", "psyduck", "jigglypuff", "abra", "growlithe", "ekans", "spearow",
        //  Nine for each of the places where it catches for a while.
        "gastly", "haunter", "cubone", "golbat", "marowak", "vulpix", "raticate", "koffing", "drowzee",
        "caterpie", "metapod", "butterfree", "weedle", "kakuna", "beedrill", "pidgeotto", "bulbasaur", "bellsprout",
        "diglett", "dugtrio", "machop", "onix", "sandshrew", "clefairy", "paras", "parasect", "meowth",
        "graveler", "machoke", "rhyhorn", "kangaskhan", "chansey", "magnemite", "voltorb", "nidoran-f", "nidoran-m",
        "tentacool", "tentacruel", "magikarp", "gyarados", "horsea", "seadra", "staryu", "goldeen", "krabby",
        "grimer", "muk", "weezing", "ponyta", "rapidash", "magmar", "electabuzz", "ninetales", "arcanine",
    };
    constexpr size_t EVERYWHERE = 11;
    constexpr size_t HERE = 9;
    static_assert(std::size(WILD) == EVERYWHERE + 6 * HERE);
    const StepData& step = *m_steps[m_step];
    if (step.type != StepType::KINDS || std::string(step.text) != "a while" || chance() < 0.25){
        return WILD[m_random() % EVERYWHERE];
    }
    size_t places = 0;
    for (size_t c = 0; c < m_step; c++){
        places += m_steps[c]->type == StepType::KINDS && std::string(m_steps[c]->text) == "a while";
    }
    //  The last of them are rare.
    const size_t which = (size_t)((double)HERE * chance() * std::sqrt(chance()));
    return WILD[EVERYWHERE + places % 6 * HERE + which];
}

void MadeUpLetsGo::meet_wild(bool scripted){
    m_wild_met++;
    const StepData& step = *m_steps[m_step];
    m_wild = scripted ? "pikachu" : wild_here();
    if (step.type == StepType::CATCH && step.text[0] != 0 && chance() < 0.3){
        m_wild = std::string(step.text).substr(0, std::string(step.text).find('|'));
    }
    show(pause(StoryShows::WHITE, 500));
    show(pause(StoryShows::OTHER, 1200));
    Card says = text();
    says.then = [this, scripted]{
        std::vector<Card> cards;
        cards.emplace_back(pause(StoryShows::OTHER, 800));
        cards.emplace_back(catch_menu(scripted));
        show_first(std::move(cards));
    };
    show(says);
}
MadeUpLetsGo::Card MadeUpLetsGo::catch_menu(bool scripted){
    return Card{
        .shows = StoryShows::CATCH_MENU, .rows = 4,
        .a = [this, scripted](size_t row){
            if (row == 0){
                std::vector<Card> cards;
                if (scripted && !m_told_to_throw){
                    //  How to throw.
                    m_told_to_throw = true;
                    cards.emplace_back(pause(StoryShows::OTHER, 500));
                    cards.emplace_back(text());
                    cards.emplace_back(text());
                }
                cards.emplace_back(pause(StoryShows::OTHER, 700));
                cards.emplace_back(ball_in_hand(scripted));
                show_first(std::move(cards));
                return true;
            }
            if (row != 3 || scripted){
                return false;
            }
            show_first({question([this, scripted](bool yes){
                if (yes){
                    show_first({pause(StoryShows::BLACK, 600)});
                }else{
                    show_first({catch_menu(scripted)});
                }
            })});
            return true;
        },
        .first = scripted,
    };
}
MadeUpLetsGo::Card MadeUpLetsGo::ball_in_hand(bool scripted){
    return Card{
        .shows = StoryShows::BALL, .rows = 1,
        .a = [](size_t){ return false; },
        .b = [this, scripted]{
            show_first({catch_menu(scripted)});
            return true;
        },
    };
}
void MadeUpLetsGo::ball_hits(bool scripted){
    std::vector<Card> cards;
    if (chance() < m_settings.miss_chance){
        cards.emplace_back(pause(StoryShows::OTHER, 1600));
        cards.emplace_back(catch_menu(scripted));
        show_first(std::move(cards));
        return;
    }
    cards.emplace_back(pause(StoryShows::OTHER, 9200));
    if (chance() >= m_settings.catch_chance){
        cards.emplace_back(text());
        cards.emplace_back(catch_menu(scripted));
        show_first(std::move(cards));
        return;
    }
    m_caught++;
    const bool is_new = m_kinds.insert(m_wild).second;
    cards.emplace_back(text());
    Card bonus = text();
    bonus.experience = true;
    bonus.bonus = true;
    cards.emplace_back(bonus);
    cards.emplace_back(pause(StoryShows::OTHER, 1200));
    Card experience = text();
    experience.experience = true;
    cards.emplace_back(experience);
    if (is_new){
        cards.emplace_back(pause(StoryShows::BLACK, 1400));
        cards.emplace_back(pause(StoryShows::OTHER, 1500));
        cards.emplace_back(text());
        //  The Pokedex.
        cards.emplace_back(Card{
            .shows = StoryShows::PAGE, .rows = 1, .a = [](size_t){ return true; }, .b = []{ return false; },
        });
        cards.emplace_back(pause(StoryShows::OTHER, 600));
    }
    cards.emplace_back(text());
    Card black = pause(StoryShows::BLACK, 600);
    black.then = [this, scripted]{
        if (scripted){
            for (size_t c = 0; c < 3; c++){
                show(text());
            }
            Card more = pause(StoryShows::BLACK, 900);
            more.then = [this]{ next_step(); };
            show(more);
            return;
        }
        const StepData& step = *m_steps[m_step];
        if (step.type != StepType::CATCH && !trains(step)){
            return;
        }
        if (step.text[0] == 0 || std::string(step.text).find(m_wild) != std::string::npos){
            m_to_catch--;
        }
        if (m_to_catch == 0){
            next_step(true);
        }
    };
    cards.emplace_back(black);
    show_first(std::move(cards));
}
void MadeUpLetsGo::swing(size_t way){
    m_tilt = 0;
    advance(500);
    if (m_cards.empty() || m_cards.front().shows != StoryShows::BALL || way != m_settings.throw_way){
        return;
    }
    const bool scripted = m_steps[m_step]->type == StepType::SCENE_CATCH;
    m_cards.pop_front();
    m_card_ms = 0;
    ball_hits(scripted);
}
std::string MadeUpLetsGo::wild_name(){
    advance(200);
    return m_wild;
}
StoryResult MadeUpLetsGo::type_name(const std::string& name){
    advance(1500);
    if (m_cards.empty() || m_cards.front().shows != StoryShows::KEYBOARD){
        return Pokemon::StoryFailure{.code = "no_keyboard", .detail = ""};
    }
    m_names.emplace_back(name);
    close_card();
    return std::nullopt;
}


//
//  The menu
//

void MadeUpLetsGo::visit_partner(){
    show_first({pause(StoryShows::BLACK, 700), pause(StoryShows::OTHER, 2300), text(), partner_page()});
}
MadeUpLetsGo::Card MadeUpLetsGo::partner_page(){
    return Card{
        .shows = StoryShows::PARTNER, .rows = 2,
        .a = [this](size_t row){
            if (row == 1){
                show_first({pause(StoryShows::PAGE, 300), techniques()});
                return true;
            }
            //  To play with it.
            show_first({
                Card{.shows = StoryShows::PAGE, .rows = 1, .a = [](size_t){ return false; }, .b = []{ return true; }, .partner = true},
                partner_page(),
            });
            return true;
        },
        .b = []{ return true; },
    };
}
MadeUpLetsGo::Card MadeUpLetsGo::techniques(){
    return Card{
        .shows = StoryShows::PARTNER, .rows = 5, .cursor = m_settings.technique,
        .a = [this](size_t row){
            if (row == 1){
                show_first({pause(StoryShows::BLACK, 1800), map()});
                return true;
            }
            if (row == 2 || row == 3){
                return false;
            }
            //  Nothing to light up or to chop down here.
            show_first({text(), techniques()});
            return true;
        },
        .b = [this]{
            show_first({partner_page()});
            return true;
        },
    };
}
MadeUpLetsGo::Card MadeUpLetsGo::map(){
    return Card{
        .shows = StoryShows::MAP, .rows = 1,
        .a = [this](size_t){
            const StoryMapSquare at = m_cards.front().square;
            if (m_step + 1 < m_steps.size() && m_steps[m_step + 1]->type == StepType::FLY
                && m_steps[m_step]->type == StepType::WALK && m_steps[m_step]->end == WalkEnd::STAND
                && (route().end() - m_at).length() < 4
            ){
                //  Not quite at the end of the walk: the partner flies from anywhere.
                next_step();
            }
            const bool flies = m_step < m_steps.size() && m_steps[m_step]->type == StepType::FLY;
            if (!is_town(at)){
                return false;
            }
            show_first({Card{
                .shows = StoryShows::FLIGHT, .rows = 2,
                .a = [this, at, flies](size_t answer){
                    if (answer != 0){
                        show_first({map()});
                        return true;
                    }
                    m_flights++;
                    const bool right = flies && at == square_of_town(m_steps[m_step]->text);
                    m_wrong_flights += right ? 0 : 1;
                    Card lands = pause(StoryShows::BLACK, 1500);
                    lands.then = [this, right]{
                        if (right){
                            next_step();
                        }
                    };
                    show_first({pause(StoryShows::OTHER, 4000), lands});
                    return true;
                },
                .b = [this]{
                    show_first({map()});
                    return true;
                },
            }});
            return true;
        },
        .b = []{ return true; },
        .flick = [this](size_t, double degrees){
            StoryMapSquare& at = m_cards.front().square;
            at.column = std::clamp(at.column + (degrees == 90 ? 1 : degrees == 270 ? -1 : 0), 1, 17);
            at.row = std::clamp(at.row + (degrees == 180 ? 1 : degrees == 0 ? -1 : 0), 1, 16);
            return true;
        },
        .square = {.column = 9, .row = 6},
    };
}
void MadeUpLetsGo::open_menu(){
    show(Card{
        .shows = StoryShows::MAIN_MENU, .rows = 5, .cursor = m_menu_cursor,
        .a = [this](size_t row){
            m_menu_cursor = row;
            if (row == StoryScreen::THE_PARTNER){
                visit_partner();
                return true;
            }
            if (row == 1){
                show_first({pause(StoryShows::OTHER, 600), bag()});
                return false;
            }
            if (row != 4){
                show_first({Card{.shows = StoryShows::PAGE, .rows = 1, .b = []{ return true; }}});
                return false;
            }
            std::vector<Card> cards;
            //  (As the game does it. The texts are over its page.)
            cards.emplace_back(pause(StoryShows::OTHER, 900));
            cards.emplace_back(Card{.shows = StoryShows::SAVE_PAGE, .rows = 2, .a = [this](size_t answer){
                if (answer != 0){
                    return true;
                }
                std::vector<Card> saves;
                saves.emplace_back(pause(StoryShows::OTHER, 300));
                Card saving = pause(StoryShows::TEXT, 1500);
                saving.then = [this]{
                    m_saves++;
                    m_save = {m_step, m_at, m_kinds};
                };
                saves.emplace_back(saving);
                saves.emplace_back(text());
                show_first(std::move(saves));
                return true;
            }, .b = []{ return true; }});
            show_first(std::move(cards));
            return true;
        },
        .b = []{ return true; },
        .flick = [this](size_t row, double degrees){
            size_t& cursor = m_cards.front().cursor;
            if (row == StoryScreen::THE_PARTNER){
                cursor = degrees == 180 ? m_menu_icon : row;
                return true;
            }
            if (degrees == 0){
                m_menu_icon = row;
                cursor = StoryScreen::THE_PARTNER;
                return true;
            }
            return false;
        },
    });
}
void MadeUpLetsGo::open_options(){
    show_first({Card{
        .shows = StoryShows::OPTIONS, .rows = 8,
        .b = [this]{
            show_first({question([this](bool yes){
                if (!yes){
                    m_options.assign(8, 0);
                }
            })});
            return true;
        },
        .flick = [this](size_t row, double degrees){
            if (degrees == 90){
                m_options[row] = 1 - m_options[row];
                return true;
            }
            return false;
        },
    }});
}


//
//  The program's side
//

void MadeUpLetsGo::steer(double degrees, double tilt){
    m_degrees = degrees;
    m_tilt = m_cards.empty() ? tilt : 0;
}
void MadeUpLetsGo::let_go(){
    m_tilt = 0;
    if (!m_cards.empty() || m_step >= m_steps.size()){
        return;
    }
    const StepData& step = *m_steps[m_step];
    if (step.type == StepType::WALK && step.end == WalkEnd::STAND && (route().end() - m_at).length() < 0.9){
        const GroundPoint beside = m_at - route().end();
        next_step();
        if (at_block()){
            //  Just as far beside the block.
            const GroundPoint ahead = way_of(m_steps[m_step]->degrees);
            m_at = m_settings.beside_block
                ? m_at + GroundPoint{ahead.y, ahead.x} * *m_settings.beside_block - ahead * 0.1
                : m_at + beside - ahead * std::max(0., 0.1 + beside.x * ahead.x + beside.y * ahead.y);
        }
    }else if (at_block() && m_pushes >= step.count){
        //  Away from it.
        const GroundPoint at = m_at;
        next_step();
        place_player(at);
    }
}
void MadeUpLetsGo::press(Button pressed, Milliseconds hold, Milliseconds release){
    m_tilt = 0;
    advance(60);
    button(pressed);
    advance((double)(hold + release).count() - 60);
}
void MadeUpLetsGo::stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace){
    if (m_cards.empty()){
        m_degrees = degrees;
        m_tilt = 1;
        advance((double)duration.count());
        m_tilt = 0;
    }else{
        flick(degrees);
        advance((double)duration.count());
    }
    advance((double)release.count());
}
void MadeUpLetsGo::wait(Milliseconds duration){
    advance((double)duration.count());
}
ScreenObservation MadeUpLetsGo::observe(){
    return ScreenObservation();
}
void MadeUpLetsGo::log(std::string_view line){
    m_lines.emplace_back(line);
}
CancellableScope& MadeUpLetsGo::scope(){
    return m_scope;
}
StoryLook MadeUpLetsGo::look(){
    advance(m_settings.picture_ms);
    const ImageRGB32 image = draw();
    StoryLook ret;
    ret.at_ms = m_ms;
    ret.screen = read_story_screen(image);
    ret.opponent_hp = read_opponent_hp(image);
    if (ret.screen.shows == StoryShows::OTHER){
        ret.ground = GroundView(make_ground_picture(image));
    }
    return ret;
}


ImageRGB32 MadeUpLetsGo::draw() const{
    ImageRGB32 ret(SCREEN_WIDTH, SCREEN_HEIGHT);
    const Card* card = m_cards.empty() ? nullptr : &m_cards.front();
    if (card != nullptr && (card->shows == StoryShows::BLACK || card->shows == StoryShows::WHITE)){
        ret.fill(card->shows == StoryShows::BLACK ? 0xff050505 : 0xfffafafa);
        return ret;
    }

    //  Behind it: the world, or somewhere else.
    if (card != nullptr && card->credits){
        for (size_t r = 0; r < SCREEN_HEIGHT; r++){
            for (size_t c = 0; c < SCREEN_WIDTH; c++){
                //  Squares of ten pixels, in three shades.
                const int blue = (int)((r / 10) % 2 + (c / 10) % 2);
                ret.pixel(c, r) = (uint32_t)Color((uint8_t)(252 - 24 * blue), (uint8_t)(253 - 9 * blue), 254);
            }
        }
        for (size_t c = 0; c < 9; c++){
            paint_words(ret, 0.05, 0.05 + 0.1 * (double)c, 0.16, Color(40, 50, 70));
        }
        paint(ret, 0.45, 0.60, 0.55, 0.40, Color(110, 170, 80));
        if (card->shows == StoryShows::OTHER){
            return ret;
        }
    }else if (card == nullptr || (card->shows == StoryShows::TEXT && !card->battle && !card->experience && m_step < m_steps.size())){
        static const std::vector<GroundPoint> PLACES = []{
            std::vector<GroundPoint> places;
            for (size_t r = 0; r < SCREEN_HEIGHT; r++){
                for (size_t c = 0; c < SCREEN_WIDTH; c++){
                    using namespace GroundCamera;
                    const double x = ((double)c + 0.5 - SCREEN_WIDTH / 2.) / SCREEN_HEIGHT;
                    const double y = ((double)r + 0.5) / SCREEN_HEIGHT - 0.5;
                    const double ahead = -y * DISTANCE / (FOCAL * SIN_PITCH + y * COS_PITCH);
                    places.push_back({x * (DISTANCE + ahead * COS_PITCH) / FOCAL, ahead - FEET_Y});
                }
            }
            return places;
        }();
        static const Grays GRAYS(0.9, 1.05, 0.6);
        //  The sines of a floor, from those of where the player is and of each place.
        struct Sine{
            float sine;
            float cosine;
        };
        auto sines = [](double times){
            std::vector<Sine> values;
            for (const GroundPoint& place : PLACES){
                values.push_back({(float)std::sin(times * place.x), (float)std::cos(times * place.x)});
            }
            return values;
        };
        static const std::vector<Sine> INDOORS = sines(1.7);
        static const std::vector<Sine> OUTDOORS = sines(1.2);
        const bool there = m_steps[std::min(m_step, m_steps.size() - 1)]->walk != nullptr;
        const Ground* here = there ? &ground() : nullptr;
        //  Out of a door: no walk starts there.
        const bool outdoors = m_step > 0 && m_step < m_steps.size() && m_steps[m_step]->type == StepType::FLY
            && m_steps[m_step - 1]->type == StepType::WALK && m_steps[m_step - 1]->end == WalkEnd::DOOR;
        const bool sea = there && walk_now()->water;
        const bool indoors = inside();
        const bool pushes = at_block() && !block_of_scene();
        //  The walk that comes next has the block where it ends up.
        const GroundPoint pushed = pushes ? way_of(m_steps[m_step]->degrees) * 2 : GroundPoint();
        //  Who pushes it down looks over it: its foot seems to be nearer. Beside
        //  the player it seems to stand a bit to the back.
        const int degrees = pushes ? m_steps[m_step]->degrees : 0;
        const double foot = degrees == 180 ? 0 : degrees == 0 ? -0.5 : 0.1;
        auto is_block = [foot](const GroundPoint& at, const GroundPoint& middle, double more){
            //  It stands up from the ground.
            return std::abs(at.x - middle.x) < 0.5 + more
                && at.y - middle.y > foot - more && at.y - middle.y < std::max(foot, 0.) * 6 + 2.2 + more;
        };
        const uint32_t now = (uint32_t)(m_ms / 500);
        const std::vector<Sine>& floor = indoors ? INDOORS : OUTDOORS;
        const double turn = indoors ? 1.7 * m_at.x : 1.2 * m_at.x + 0.4;
        const float floor_sine = (float)std::sin(turn);
        const float floor_cosine = (float)std::cos(turn);
        for (size_t r = 0; r < SCREEN_HEIGHT; r++){
            const size_t first = r * SCREEN_WIDTH;
            const GroundPoint* places = &PLACES[first];
            uint32_t* pixels = &ret.pixel(0, r);
            //  All of a row is as far from the player.
            const double y = m_at.y + places[0].y;
            if (indoors || outdoors){
                const float row = (float)(indoors ? 2 * std::sin(1.1 * y + 0.6) : 2 * std::sin(1.9 * y));
                for (size_t c = 0; c < SCREEN_WIDTH; c++){
                    const Sine& place = floor[first + c];
                    pixels[c] = GRAYS(115 + 26 * row * (floor_sine * place.cosine + floor_cosine * place.sine));
                }
            }else if (here && sea){
                for (size_t c = 0; c < SCREEN_WIDTH; c++){
                    const GroundPoint p{m_at.x + places[c].x, y};
                    pixels[c] = GRAYS(115 + 26 * (here->at(p.x, p.y) + waves(p, now)));
                }
            }else if (here){
                for (size_t c = 0; c < SCREEN_WIDTH; c++){
                    pixels[c] = GRAYS(115 + 26 * here->at(m_at.x + places[c].x, y));
                }
            }else{
                std::fill_n(pixels, SCREEN_WIDTH, GRAYS(115));
            }
            for (size_t c = 0; pushes && c < SCREEN_WIDTH; c++){
                const GroundPoint p{m_at.x + places[c].x, y};
                if (is_block(p, m_block, 0)){
                    pixels[c] = GRAYS(115 + 26 * 4);
                }else if (is_block(p, pushed, 0.4)){
                    pixels[c] = GRAYS(115);
                }
            }
        }
        //  The player.
        paint(ret, 0.475, 0.42, 0.05, 0.20, Color(170, 60, 50));
    }else{
        const bool battle = card->battle;
        const bool light = m_settings.light_partner && (card->shows == StoryShows::PARTNER || card->shows == StoryShows::MAIN_MENU);
        //  One wave stands still, and the other goes from side to side.
        static const std::vector<double> STILL = []{
            std::vector<double> waves;
            for (size_t r = 0; r < SCREEN_HEIGHT; r++){
                for (size_t c = 0; c < SCREEN_WIDTH; c++){
                    waves.push_back(std::sin((double)r / 11 + (double)c / 41));
                }
            }
            return waves;
        }();
        static const Grays LIGHT(1, 1, 1);
        static const Grays BATTLE(0.9, 1.05, 0.6);
        static const Grays OTHER(0.3, 0.9, 1.0);
        const Grays& grays = light ? LIGHT : battle ? BATTLE : OTHER;
        const double middle = light ? 225 : battle ? 110 : 100;
        const double height = light ? 4 : battle ? 18 : 14;
        std::array<double, SCREEN_WIDTH> moving;
        for (size_t c = 0; c < SCREEN_WIDTH; c++){
            moving[c] = std::sin((double)c / 23 + m_ms / 900);
        }
        for (size_t r = 0; r < SCREEN_HEIGHT; r++){
            uint32_t* pixels = &ret.pixel(0, r);
            const double* still = &STILL[r * SCREEN_WIDTH];
            for (size_t c = 0; c < SCREEN_WIDTH; c++){
                pixels[c] = grays(middle + height * (moving[c] + still[c]));
            }
        }
    }
    if (card == nullptr){
        return ret;
    }

    if (card->hp){
        paint(ret, 0.800, 0.030, 0.200, 0.080, TEAL);
        paint(ret, 0.8135, 0.084, 0.1725, 0.0155, Color(20, 70, 60));
        paint(ret, 0.8135, 0.084, 0.1725 * *card->hp, 0.0155, Color(120, 235, 60));
    }
    switch (card->shows){
    case StoryShows::OTHER:
        //  The dark bar of a film.
        paint(ret, 0, 0.80, 1, 0.20, Color(20, 30, 50));
        paint_words(ret, 0.30, 0.86, 0.35, Color(225, 225, 225));
        break;
    case StoryShows::TEXT:
    case StoryShows::CHOICE:
        if (card->bonus){
            paint(ret, 0.255, 0.300, 0.490, 0.400, Color(60, 215, 180));
            paint(ret, 0.290, 0.400, 0.420, 0.250, Color(150, 235, 210));
            break;
        }
        if (card->experience){
            paint(ret, 0, 0.300, 1, 0.410, Color(215, 235, 225));
            paint(ret, 0.05, 0.360, 0.10, 0.250, Color(120, 160, 220));
        }
        if (card->battle){
            paint(ret, 0, 0.820, 0.730, 0.180, PAPER);
            paint_words(ret, 0.01, 0.86, 0.35);
        }else{
            paint(ret, 0.190, 0.795, 0.620, 0.175, PAPER);
            paint_words(ret, 0.215, 0.83, 0.40);
        }
        if (card->shows == StoryShows::CHOICE && card->rows > 0){
            constexpr double PITCH = 0.0605;
            const double top = 0.732 - PITCH * (double)(card->rows - 1) - 0.035;
            paint(ret, 0.810, top - 0.010, 0.145, 0.782 - top, Color(250, 235, 90));
            paint(ret, 0.815, top, 0.135, 0.762 - top, PAPER);
            paint(ret, 0.815, top + 0.005 + PITCH * (double)card->cursor, 0.135, 0.060, Color(255, 248, 130));
            for (size_t c = 0; c < card->rows; c++){
                paint_words(ret, 0.835, top + 0.020 + PITCH * (double)c, 0.060);
            }
        }else if (card->shows == StoryShows::CHOICE){
            paint(ret, 0.840, 0.600, 0.110, 0.195, PAPER);
            paint(ret, 0.845, 0.625, 0.100, 0.060, Color(255, 245, 130));
        }
        break;
    case StoryShows::BATTLE_MENU:
        if (card->second){
            paint(ret, 0.590, 0.830, 0.090, 0.135, Color(230, 70, 130));
            paint(ret, 0.690, 0.830, 0.090, 0.135, Color(40, 220, 90));
            paint(ret, 0.790, 0.830, 0.090, 0.135, Color(230, 220, 50));
            paint(ret, 0.889, 0.830, 0.090, 0.135, Color(190, 50, 220));
            break;
        }
        paint(ret, 0.690, 0.830, 0.090, 0.135, Color(230, 70, 130));
        paint(ret, 0.796, 0.830, 0.090, 0.135, Color(40, 220, 90));
        paint(ret, 0.902, 0.830, 0.090, 0.135, Color(230, 220, 50));
        break;
    case StoryShows::MOVES:
        for (size_t c = 0; c < card->rows; c++){
            const double y = 0.743 + 0.0705 * (double)c;
            const Color type = card->second ? Color(180, 185, 182) : type_of(c);
            paint(ret, 0.715, y - 0.030, 0.205, 0.060, type);
            paint(ret, 0.920, y - 0.030, 0.070, 0.060, Color(90, 95, 92));
            paint_words(ret, 0.930, y - 0.015, 0.040, Color(240, 240, 240));
            if (c == card->cursor){
                paint(ret, 0.697, y - 0.020, 0.016, 0.040, Color(250, 250, 250));
            }
        }
        break;
    case StoryShows::TARGETS:
        for (size_t c = 0; c < 2; c++){
            const double x = c == 0 ? 0.826 : 0.939;
            paint(ret, x - 0.050, 0.740, 0.100, 0.115, Color(244, 155, 113));
            paint(ret, x - 0.015, 0.765, 0.030, 0.050, Color(90, 60, 110));
            if (c == card->cursor){
                paint(ret, x - 0.066, 0.780, 0.014, 0.035, Color(250, 250, 250));
            }
        }
        break;
    case StoryShows::LESSON:
        paint(ret, 0, 0.955, 1, 0.045, Color(252, 252, 252));
        for (size_t c = 0; c < std::min<size_t>(card->rows, ROWS_OF_LIST); c++){
            const double y = 0.098 + 0.083 * (double)c;
            const bool chosen = c == row_on_screen(card->cursor, card->rows);
            paint(ret, 0.637, y - 0.025, 0.308, 0.050, chosen ? Color(246, 246, 124) : PAPER);
            if (chosen){
                paint(ret, 0.604, y - 0.020, 0.018, 0.040, Color(235, 238, 232));
            }
        }
        break;
    case StoryShows::SHOP:
    case StoryShows::AMOUNT:
        paint(ret, 0, 0.955, 1, 0.045, Color(252, 252, 252));
        //  The card with the money.
        paint(ret, 0, 0.010, 0.255, 0.210, Color(254, 252, 225));
        paint(ret, 0.022, 0.040, 0.030, 0.055, Color(27, 66, 145));
        if (card->shows == StoryShows::AMOUNT){
            paint(ret, 0, 0.350, 1, 0.290, Color(205, 222, 250));
            paint_words(ret, 0.015, 0.430, 0.40);
            break;
        }
        for (size_t c = 0; c < SHOP_ROWS; c++){
            const double y = 0.075 + 0.1033 * (double)c;
            //  In its middle the cursor stays where it is.
            const bool chosen = card->rows > 0 && c == std::min(card->cursor, SHOP_ROWS / 2);
            paint(ret, 0.578, y - 0.036, 0.390, 0.072, !chosen ? PAPER : c < 3 ? Color(232, 63, 82) : Color(70, 200, 120));
        }
        break;
    case StoryShows::BAG:
    case StoryShows::POCKET:{
        const bool pocket = card->shows == StoryShows::POCKET;
        constexpr double COLUMNS[] = {0.1998, 0.3880, 0.5773, 0.7655};
        constexpr double ROWS[] = {0.1944, 0.3869, 0.5794, 0.7720};
        paint(ret, 0, 0, 0.500, 1, Color(70, 140, 220));
        paint(ret, 0.500, 0, 0.500, 1, Color(235, 234, 90));
        paint(ret, 0, 0.600, 1, 0.400, Color(227, 142, 36));
        paint(ret, 0.065, 0.030, 0.865, 0.900, Color(248, 248, 236));
        paint(ret, 0, 0.955, 1, 0.045, Color(252, 252, 252));
        if (pocket){
            paint(ret, 0, 0.540, 1, 0.055, Color(229, 245, 241));
            paint(ret, 0, 0.595, 1, 0.360, Color(196, 232, 240));
        }
        const size_t from = pocket ? 4 * m_first_row : 0;
        const size_t count = pocket ? m_medicines.size() : 16;
        for (size_t c = from; c < std::min(count, from + (pocket ? 8 : 16)); c++){
            const double x = COLUMNS[c % 4];
            const double y = ROWS[(c - from) / 4];
            //  Pale where somebody has to be chosen for the one that stays.
            const bool pale = pocket && (card->chooses || card->ms > 0) && c != m_medicine;
            paint(ret, x - 0.012, y - 0.026, 0.024, 0.052, pale ? Color(225, 225, 215) : Color(90, 110, 150));
            if (c == card->cursor && !card->chooses && card->ms <= 0){
                paint(ret, x - 0.041, y - 0.022, 0.013, 0.044, Color(150, 150, 150));
            }
        }
        for (size_t c = 0; pocket && c < m_party.size(); c++){
            const double x = 0.1170 + 0.1538 * (double)c;
            const bool chosen = card->chooses && c == card->cursor;
            double hp = m_party[c];
            if (card->rises && card->rises->first == c){
                hp += (card->rises->second - hp) * std::min(1., m_card_ms / card->ms);
            }
            paint(ret, x - 0.065, 0.605, 0.130, 0.325, chosen ? Color(250, 245, 118) : Color(232, 240, 250));
            paint(ret, x - 0.040, 0.845, 0.080, 0.045, Color(66, 160, 220));
            paint(ret, x - 0.0365, 0.856, 0.073, 0.022, Color(37, 64, 105));
            paint(ret, x - 0.0365, 0.856, 0.073 * hp, 0.022, hp > 0.5 ? Color(90, 250, 50) : hp > 0.2 ? Color(240, 225, 40) : Color(240, 80, 50));
        }
        break;
    }
    case StoryShows::ITEM:
        paint(ret, 0, 0.155, 1, 0.690, Color(200, 215, 250));
        for (size_t c = 0; c < 3; c++){
            paint(ret, 0.233, 0.583 + 0.0843 * (double)c, 0.532, 0.049, c == card->cursor ? Color(252, 242, 122) : Color(250, 253, 250));
        }
        break;
    case StoryShows::CATCH_MENU:
        if (m_card_ms > 400){
            //  The panel with the name.
            paint(ret, 0.790, 0.060, 0.205, 0.095, Color(50, 175, 150));
            if (m_kinds.count(m_wild) > 0){
                paint(ret, 0.792, 0.066, 0.023, 0.054, Color(40, 110, 220));
                paint(ret, 0.797, 0.080, 0.013, 0.027, Color(250, 250, 250));
            }
        }
        if (card->first){
            paint(ret, 0, 0.660, 0.500, 0.340, Color(140, 205, 90));
        }
        for (size_t c = 0; c < 4; c++){
            const double y = std::vector<double>{0.697, 0.780, 0.864, 0.947}[c];
            paint(ret, 0.025, y - 0.030, 0.170, 0.060,
                c == card->cursor ? Color(245, 175, 70) : card->first ? Color(125, 145, 120) : Color(225, 230, 220)
            );
        }
        break;
    case StoryShows::BALL:
        paint(ret, 0, 0.913, 0.078, 0.063, Color(50, 100, 230));
        paint(ret, 0.012, 0.936, 0.011, 0.018, Color(205, 230, 255));
        break;
    case StoryShows::LEARN:
        for (double y : {0.092, 0.189, 0.286, 0.383, 0.539}){
            paint(ret, 0.040, y - 0.035, 0.310, 0.070, y > 0.5 ? card->type : Color(180, 185, 182));
            paint(ret, 0.345, y - 0.035, 0.080, 0.070, Color(90, 95, 92));
            paint_words(ret, 0.357, y - 0.015, 0.050, Color(240, 240, 240));
        }
        break;
    case StoryShows::MAIN_MENU:
        paint(ret, 0, 0.955, 1, 0.045, Color(252, 252, 252));
        for (size_t c = 0; c < 5; c++){
            //  The icon of the cursor is a dark drawing on a light tile.
            const double x = std::vector<double>{0.170, 0.334, 0.497, 0.661, 0.825}[c];
            const Color color = std::vector<Color>{
                Color(240, 70, 60), Color(245, 170, 50), Color(60, 180, 80), Color(50, 150, 230), Color(130, 70, 220)
            }[c];
            const Color light = std::vector<Color>{
                Color(245, 215, 205), Color(250, 240, 170), Color(205, 240, 160), Color(190, 235, 250), Color(210, 195, 255)
            }[c];
            paint(ret, x - 0.045, 0.590, 0.090, 0.140, c == card->cursor ? light : color);
            if (c != 3){
                paint(ret, x - 0.026, 0.660, 0.014, 0.045, c == card->cursor ? color : Color(250, 250, 250));
            }
            paint(ret, x + 0.006, 0.680, 0.034, 0.035, c == card->cursor ? color : Color(250, 250, 250));
        }
        paint(ret, 0.440, 0.280, 0.120, 0.180, Color(252, 220, 60));
        if (card->cursor == StoryScreen::THE_PARTNER){
            paint(ret, 0.409, 0.380, 0.018, 0.040, Color(240, 240, 240));
        }
        break;
    case StoryShows::PARTNER:{
        //  The partner, and the icons on the right.
        paint(ret, 0.330, 0.150, 0.300, 0.700, Color(250, 205, 70));
        paint(ret, 0, 0.955, 1, 0.045, Color(252, 252, 252));
        const std::vector<double> rows = card->rows == 2
            ? std::vector<double>{0.2856, 0.651} : std::vector<double>{0.1105, 0.293, 0.475, 0.660, 0.835};
        if (card->rows == 2){
            paint(ret, 0.955, 0.035, 0.026, 0.045, Color(238, 240, 236));
            paint(ret, 0.905, 0.245, 0.050, 0.085, Color(30, 108, 242));
            paint(ret, 0.935, 0.580, 0.026, 0.060, Color(246, 110, 140));
        }else{
            paint(ret, 0.905, 0.080, 0.065, 0.060, Color(143, 186, 158));
            paint(ret, 0.905, 0.255, 0.065, 0.075, Color(124, 210, 230));
            paint(ret, 0.908, 0.440, 0.058, 0.080, Color(210, 240, 198));
            paint(ret, 0.908, 0.625, 0.058, 0.080, Color(210, 240, 198));
            paint(ret, 0.905, 0.800, 0.065, 0.075, Color(238, 214, 120));
        }
        paint(ret, 0.868, rows[card->cursor] - 0.020, 0.017, 0.040, Color(225, 225, 222));
        break;
    }
    case StoryShows::MAP:{
        paint(ret, 0, 0, 1, 1, Color(0, 158, 222));
        paint(ret, 0.020, 0.030, 0.600, 0.900, Color(44, 154, 234));
        paint(ret, 0.080, 0.100, 0.460, 0.800, Color(46, 164, 76));
        paint(ret, 0.220, 0.400, 0.110, 0.260, Color(66, 172, 246));
        paint(ret, 0, 0.955, 1, 0.045, Color(252, 252, 252));
        const double x = 0.0141 + 0.03125 * card->square.column;
        const double y = 0.05556 * card->square.row;
        for (double side : {-1., 1.}){
            for (double end : {-1., 1.}){
                //  A corner around the square.
                paint(ret, x + side * 0.0155 - 0.0045, y + end * 0.0270 - 0.0110, 0.009, 0.022, Color(230, 130, 35));
            }
        }
        if (is_town(card->square)){
            paint(ret, 0.818, 0.962, 0.016, 0.026, Color(220, 105, 135));
        }
        break;
    }
    case StoryShows::FLIGHT:
        paint(ret, 0, 0.305, 1, 0.380, Color(192, 225, 240));
        for (size_t c = 0; c < 2; c++){
            paint(ret, 0.225, c == 0 ? 0.507 : 0.590, 0.550, 0.054, c == card->cursor ? Color(252, 242, 122) : Color(250, 253, 250));
        }
        break;
    case StoryShows::OPTIONS:
        paint(ret, 0, 0, 1, 1, Color(200, 232, 80));
        paint(ret, 0.190, 0.030, 0.620, 0.175, Color(222, 250, 215));
        paint(ret, 0.650, 0.100, 0.160, 0.105, Color(219, 221, 251));
        for (size_t c = 0; c < 8; c++){
            paint(ret, 0.195, 0.246 + 0.0833 * (double)c, 0.610, 0.060, c == card->cursor ? Color(248, 250, 120) : Color(254, 254, 252));
        }
        break;
    case StoryShows::SAVE_PAGE:
        paint(ret, 0, 0.955, 1, 0.045, Color(252, 252, 252));
        paint(ret, 0.285, 0.025, 0.700, 0.670, Color(253, 253, 250));
        for (size_t c = 0; c < 2; c++){
            paint(ret, 0.225, c == 0 ? 0.755 : 0.837, 0.550, 0.052, c == card->cursor ? Color(249, 242, 121) : PAPER);
        }
        break;
    case StoryShows::PAGE:
        if (card->partner){
            paint(ret, 0.900, 0.820, 0.090, 0.130, Color(240, 245, 240));
            paint(ret, 0.928, 0.860, 0.026, 0.055, Color(235, 85, 120));
            break;
        }
        paint(ret, 0, 0.955, 1, 0.045, Color(252, 252, 252));
        break;
    case StoryShows::KEYBOARD:
        paint(ret, 0, 0.480, 1, 0.520, Color(60, 62, 66));
        paint(ret, 0.845, 0.735, 0.090, 0.130, Color(30, 170, 215));
        break;
    case StoryShows::LANGUAGES:
        for (size_t c = 0; c < 9; c++){
            const double y = 0.1435 + 0.0945 * (double)c;
            paint(ret, 0.600, y - 0.035, 0.330, 0.070, c == card->cursor ? Color(225, 60, 70) : PAPER);
        }
        break;
    default:
        break;
    }
    return ret;
}



}
}
}
