/*  AIPlaysAll Pokémon on the Nintendo 3DS: the tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Both hunts are played on a pretended 3DS: it takes the buttons, has a clock
 *  of its own (no test waits), and draws simple screens that move like the ones
 *  of the game: a title, a road, conversations, the menu, the party and the
 *  summary with a model, numbers, a nature and a star. Each picture goes
 *  through JPEG, like the ones of NTR. It is made up: it says that the hunts do
 *  what they should, not that the real game looks like this.
 *
 */

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <QBuffer>
#include <QByteArray>
#include <QImage>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "AIPlaysAll_3DS.h"
#include "AIPlaysAll_3DSPokemon.h"
#include "AIPlaysAll_3DSPokemonHunt.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{

using namespace Hunts;

namespace{


//
//  Drawing (without fonts: a test has none)
//

struct Dice{
    uint32_t state;
    explicit Dice(uint32_t seed) : state(seed) {}
    uint32_t next(){
        state += 0x9e3779b9u;
        uint32_t mixed = state;
        mixed = (mixed ^ (mixed >> 16)) * 0x85ebca6bu;
        mixed = (mixed ^ (mixed >> 13)) * 0xc2b2ae35u;
        return mixed ^ (mixed >> 16);
    }
    int below(int count){
        return (int)(next() % (uint32_t)count);
    }
};

void box(QImage& image, int x, int y, int width, int height, QRgb colour){
    for (int r = std::max(0, y); r < std::min(image.height(), y + height); r++){
        QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(r));
        for (int c = std::max(0, x); c < std::min(image.width(), x + width); c++){
            line[c] = colour;
        }
    }
}

void ball(QImage& image, double cx, double cy, double rx, double ry, QRgb colour){
    for (int r = std::max(0, (int)(cy - ry)); r < std::min(image.height(), (int)(cy + ry) + 1); r++){
        QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(r));
        for (int c = std::max(0, (int)(cx - rx)); c < std::min(image.width(), (int)(cx + rx) + 1); c++){
            const double dx = (c - cx) / rx;
            const double dy = (r - cy) / ry;
            const double d = dx * dx + dy * dy;
            if (d <= 1){
                //  Lighter at the top left, like a model.
                const double light = 1.08 - 0.35 * std::max(0.0, 0.5 * (dx + dy) + 0.3);
                line[c] = qRgb(
                    std::min(255, (int)(qRed(colour) * light)),
                    std::min(255, (int)(qGreen(colour) * light)),
                    std::min(255, (int)(qBlue(colour) * light))
                );
            }
        }
    }
}

//  A word: every letter has its own little pattern of 5 x 7 points.
void word(QImage& image, int x, int y, const std::string& text, QRgb colour, int size = 1){
    for (char c : text){
        if (c != ' '){
            Dice dice((uint32_t)(unsigned char)c);
            const uint32_t one = dice.next();
            const uint32_t two = dice.next();
            for (int r = 0; r < 7; r++){
                for (int k = 0; k < 5; k++){
                    const int bit = r * 5 + k;
                    const bool on = bit < 20 ? (one >> bit) & 1 : (two >> (bit - 20)) & 1;
                    if (on || k == 0){
                        box(image, x + k * size, y + r * size, size, size, colour);
                    }
                }
            }
        }
        x += 6 * size + 1;
    }
}

//  The sign of the sex, 11 pixels wide.
void sex_sign(QImage& image, int x, int y, bool female){
    static const char* const MALE[12] = {
        "......XXXXX", "........XXX", ".......XX.X", "..XXXXXX..X", ".XX..XXX...", "XX....XX...",
        "XX....XX...", "XX....XX...", ".XX..XX....", "..XXXX.....", "...........", "...........",
    };
    static const char* const FEMALE[12] = {
        "...XXXXX...", "..XX...XX..", ".XX.....XX.", ".XX.....XX.", ".XX.....XX.", "..XX...XX..",
        "...XXXXX...", ".....X.....", "...XXXXX...", "...XXXXX...", ".....X.....", ".....X.....",
    };
    for (int r = 0; r < 12; r++){
        for (int c = 0; c < 11; c++){
            if ((female ? FEMALE : MALE)[r][c] == 'X'){
                box(image, x + c, y + r, 1, 1, female ? qRgb(236, 84, 110) : qRgb(60, 110, 232));
            }
        }
    }
}

void star(QImage& image, int cx, int cy, int radius, QRgb colour){
    for (int r = -radius; r <= radius; r++){
        for (int c = -radius; c <= radius; c++){
            const double angle = std::atan2((double)c, (double)-r);
            const double length = std::sqrt((double)(r * r + c * c));
            const double turn = std::fabs(std::fmod(angle + 6.2831853, 1.2566371) - 0.62831853) / 0.62831853;
            if (length <= radius * (0.42 + 0.58 * turn)){
                box(image, cx + c, cy + r, 1, 1, colour);
            }
        }
    }
}

QImage through_jpeg(const QImage& image, int quality){
    QByteArray bytes;
    QBuffer buffer(&bytes);
    (void)buffer.open(QIODevice::WriteOnly);
    if (!image.save(&buffer, "JPEG", quality)){
        return image;
    }
    const QImage back = QImage::fromData(bytes, "JPEG");
    return back.isNull() ? image : back.convertToFormat(QImage::Format_RGB32);
}


//  One Pokémon.
struct Mon{
    int kind = 0;               //  0: the partner, 1: the gift, or from an egg
    bool egg = false;
    int steps = 0;              //  until the egg hatches
    bool star = false;          //  how its shininess can be seen
    bool colours = false;
    int nature = 0;             //  0 to 24
    bool female = false;
    int number[6] = {0, 0, 0, 0, 0, 0};
    int odd = 0;                //  1: a blue mark that means nothing we know

    bool shiny() const{ return star || colours; }
};

Mon random_mon(Dice& dice, bool always_the_same){
    Mon mon;
    mon.kind = 1;
    mon.female = dice.below(2) == 1;
    if (always_the_same){
        const int fixed[6] = {111, 71, 69, 68, 72, 52};
        std::copy(fixed, fixed + 6, mon.number);
        return mon;
    }
    mon.nature = dice.below(25);
    for (int& number : mon.number){
        number = 8 + dice.below(120);
    }
    return mon;
}

//  Where the star is, and what the shiny colours are.
struct Look{
    int star_x = 168;
    int star_y = 18;
    bool star_below = false;
    QRgb normal = qRgb(112, 92, 190);
    QRgb shiny = qRgb(228, 214, 150);
    int quality = 60;
};

const char* const NATURES[25] = {
    "Hardy", "Lonely", "Brave", "Adamant", "Naughty", "Bold", "Docile", "Relaxed", "Impish", "Lax", "Timid", "Hasty",
    "Serious", "Jolly", "Naive", "Modest", "Mild", "Quiet", "Bashful", "Rash", "Calm", "Gentle", "Sassy", "Careful", "Quirky",
};

QImage draw_summary_top(const Mon& mon, const Look& look, int64_t ms){
    QImage image(TOP_WIDTH, TOP_HEIGHT, QImage::Format_RGB32);
    for (int r = 0; r < TOP_HEIGHT; r++){
        box(image, 0, r, TOP_WIDTH, 1, qRgb(214 - r / 6, 230 - r / 8, 240 - r / 12));
    }
    //  The model breathes and turns a little.
    const double t = (double)ms / 1000.0;
    const double sway = 7 * std::sin(t * 1.9);
    const double lift = 5 * std::sin(t * 3.1);
    if (mon.egg){
        ball(image, 96 + sway / 3, 140, 34, 44, qRgb(238, 232, 214));
        ball(image, 86 + sway / 3, 130, 8, 9, qRgb(120, 176, 120));
        ball(image, 108 + sway / 3, 152, 10, 9, qRgb(120, 176, 120));
        word(image, 14, 10, "Egg", qRgb(40, 44, 52), 2);
        word(image, 214, 40, "The Egg Watch", qRgb(40, 44, 52));
        //  Other words when it comes closer to hatching.
        static const char* const WATCH[4][3] = {
            {"Sounds come from", "inside of it", ""},
            {"It moves at times", "so it may be close", "to hatching"},
            {"Not close to", "hatching yet", ""},
            {"It looks as though", "this Egg will take", "a long time yet"},
        };
        const int part = mon.steps > 600 ? 3 : mon.steps > 250 ? 2 : mon.steps > 80 ? 1 : 0;
        for (int c = 0; c < 3; c++){
            word(image, 214 + 8 * (part % 2), 60 + 16 * c + 5 * part, WATCH[part][c], qRgb(40, 44, 52));
        }
        return image;
    }
    QRgb body = mon.kind == 0 ? qRgb(214, 96, 44) : mon.colours ? look.shiny : look.normal;
    const QRgb dark = qRgb(qRed(body) * 6 / 10, qGreen(body) * 6 / 10, qBlue(body) * 6 / 10);
    ball(image, 96 + sway, 166, 44, 40, body);
    ball(image, 96 + 1.6 * sway, 108 + lift, 34, 30, body);
    ball(image, 60 + 1.2 * sway, 160 + lift, 12, 24, dark);
    ball(image, 134 + sway, 160 - lift, 12, 24, dark);
    ball(image, 86 + 1.8 * sway, 104 + lift, 5, 7, qRgb(250, 250, 250));
    ball(image, 106 + 1.8 * sway, 104 + lift, 5, 7, qRgb(250, 250, 250));
    ball(image, 87 + 1.8 * sway, 105 + lift, 3, 4, qRgb(196, 40, 60));
    ball(image, 107 + 1.8 * sway, 105 + lift, 3, 4, qRgb(196, 40, 60));

    const QRgb plain = qRgb(40, 44, 52);
    ball(image, 14, 18, 7, 7, qRgb(220, 60, 60));
    word(image, 28, 10, mon.kind == 0 ? "Partner" : "Newcome", plain, 2);
    sex_sign(image, 140, 11, mon.female);
    word(image, 14, 34, "Lv 40", plain, 1);
    if (mon.odd){
        ball(image, 176, 60, 5, 5, qRgb(50, 90, 230));
    }
    static const char* const STATS[6] = {"HP", "Attack", "Defense", "Sp Atk", "Sp Def", "Speed"};
    const int up = mon.nature / 5;
    const int down = mon.nature % 5;
    for (int c = 0; c < 6; c++){
        QRgb colour = plain;
        if (c > 0 && up != down){
            colour = c - 1 == up ? qRgb(224, 60, 70) : c - 1 == down ? qRgb(50, 90, 220) : plain;
        }
        box(image, 208, 34 + 24 * c, 180, 20, qRgb(244, 246, 248));
        word(image, 216, 41 + 24 * c, STATS[c], colour, 1);
        word(image, 330, 38 + 24 * c, std::to_string(mon.number[c]), plain, 2);
    }
    if (mon.star && !look.star_below){
        star(image, look.star_x, look.star_y, 6, qRgb(228, 40, 44));
    }
    return image;
}

QImage draw_summary_bottom(const Mon& mon, const Look& look){
    QImage image(BOTTOM_WIDTH, BOTTOM_HEIGHT, QImage::Format_RGB32);
    image.fill(qRgb(236, 238, 242));
    box(image, 0, 0, BOTTOM_WIDTH, 26, qRgb(66, 128, 196));
    word(image, 10, 6, "Summary", qRgb(255, 255, 255), 2);
    const QRgb plain = qRgb(40, 44, 52);
    static const char* const ROWS[6] = {"No", "Type", "OT", "ID No", "Nature", "Ability"};
    for (int c = 0; c < 6; c++){
        box(image, 8, 34 + 28 * c, 304, 24, qRgb(250, 250, 252));
        word(image, 16, 42 + 28 * c, ROWS[c], plain, 1);
    }
    if (mon.egg){
        word(image, 120, 40, "None", plain, 2);
        return image;
    }
    word(image, 120, 40, mon.kind == 0 ? "006" : "803", plain, 2);
    box(image, 120, 66, 60, 16, qRgb(160, 80, 170));
    word(image, 120, 96, "Player", plain, 2);
    word(image, 120, 124, "31415", plain, 2);
    word(image, 120, 152, NATURES[mon.nature], plain, 2);
    word(image, 120, 180, mon.number[0] % 2 == 0 ? "Boost" : "Guard", plain, 2);
    if (mon.star && look.star_below){
        star(image, 292, 46, 6, qRgb(228, 40, 44));
    }
    return image;
}

SummaryPictures pictures_of(const Mon& mon, const Look& look, int64_t start_ms, int count){
    SummaryPictures out;
    for (int c = 0; c < count; c++){
        out.top.push_back(through_jpeg(draw_summary_top(mon, look, start_ms + 500 * c), look.quality));
        out.bottom.push_back(through_jpeg(draw_summary_bottom(mon, look), look.quality));
    }
    return out;
}

//  The road, "x" tiles from the man of the Day Care.
constexpr double TILE = 24;
QImage draw_road(double x, int64_t ms){
    QImage image(TOP_WIDTH, TOP_HEIGHT, QImage::Format_RGB32);
    image.fill(qRgb(120, 184, 96));
    box(image, 0, 116, TOP_WIDTH, 60, qRgb(214, 196, 150));
    const double left = x * TILE - TOP_WIDTH / 2.0;
    for (int c = (int)std::floor(left / 20) - 2; c * 20 < left + TOP_WIDTH + 20; c++){
        Dice dice((uint32_t)(c + 5000));
        const int at = (int)std::lround(c * 20 - left);
        const int high = 24 + dice.below(60);
        const int tone = dice.below(80);
        box(image, at + dice.below(8), 104 - high, 10 + dice.below(8), high, qRgb(50 + tone, 110 + tone / 2, 50));
        box(image, at + dice.below(12), 184 + dice.below(40), 8, 6, qRgb(230, 220 - tone, 90 + tone));
    }
    //  The man, above the road, and somebody who walks around.
    const int man = (int)std::lround(-left);
    box(image, man - 7, 92, 14, 24, qRgb(90, 60, 40));
    ball(image, man, 88, 8, 8, qRgb(240, 200, 170));
    const int walker = (int)std::lround(6 * TILE + 30 * std::sin((double)ms / 700.0) - left);
    box(image, walker - 6, 150, 12, 22, qRgb(200, 60, 60));
    //  The player.
    box(image, TOP_WIDTH / 2 - 7, 122, 14, 24, qRgb(30, 60, 160));
    ball(image, TOP_WIDTH / 2.0, 118, 8, 8, qRgb(240, 200, 170));
    return image;
}


//
//  The pretended 3DS
//

struct World{
    bool eggs = false;              //  the road with the Day Care; else the gift
    bool party_full = false;
    bool always_the_same = false;
    //  Which one is shiny, counted from 1 over all resets; 0: never.
    int shiny_at = 0;
    //  ... and which one has a mark that nobody knows.
    int odd_at = 0;
    bool star = true;
    bool colours = true;
    int egg_steps = 700;
    int lay_steps = 60;             //  a try for an egg every so many steps (0: never)
    Look look;

    //  What goes wrong.
    int64_t picture_stops_at = -1;
    int64_t picture_back_at = -1;
    int64_t buttons_dead_at = -1;
    int resets_ignored = 0;
    int menus_ignored = 0;          //  how many times X does nothing
    int menus_ignored_after = 0;    //  from which reset on
    int64_t battle_at = -1;         //  a battle on the road
    int talk_lines = 3;             //  before the question
};

class Pretended3DS : public Handheld{
public:
    enum class Screen{
        BLACK, TITLE, CONTINUE, LOADING, WORLD, TALK, QUESTION, RECEIVED, NICKNAME, KEYBOARD,
        MENU, PARTY, CHOICE, SUMMARY, OH, HATCHING, HATCHED, BATTLE,
    };

    explicit Pretended3DS(const World& world, uint32_t seed)
        : m_world(world)
        , m_dice(seed)
    {
        load();
        go(Screen::WORLD);
        m_clock = 100000;
        m_changed = m_clock - 5000;
    }

    virtual void keep(const PadState& state, int ms) override{
        std::vector<std::string> fresh;
        for (const std::string& button : state.buttons){
            if (std::find(m_held.begin(), m_held.end(), button) == m_held.end()){
                fresh.push_back(button);
            }
        }
        m_held = state.buttons;
        presses += (int)fresh.size();
        last_press_ms = fresh.empty() ? last_press_ms : m_clock;
        if (!dead()){
            const bool combo = has("L") && has("R") && has("START") && has("SELECT");
            if (combo && !fresh.empty()){
                reset();
            }else if (!combo){
                for (const std::string& button : fresh){
                    pressed(button);
                }
            }
        }
        pass(ms);
    }
    virtual void release() override{
        m_held.clear();
        if (m_screen == Screen::WORLD){
            m_x = std::round(m_x);
        }
    }
    virtual void wait(int ms) override{
        m_held.clear();
        pass(ms);
    }
    virtual int64_t now_ms() const override{
        return m_clock;
    }
    virtual Shot latest() override{
        const bool stopped = m_world.picture_stops_at >= 0 && m_clock >= m_world.picture_stops_at &&
            (m_world.picture_back_at < 0 || m_clock < m_world.picture_back_at);
        if (!stopped && m_clock >= m_changed + 60){
            const int64_t since = m_changed + 60;
            const bool top_moves = m_screen == Screen::WORLD || m_screen == Screen::SUMMARY || m_screen == Screen::HATCHING || m_screen == Screen::BATTLE;
            const bool bottom_moves = m_screen == Screen::PARTY;
            const int64_t top_ms = since + (m_clock - since) / (top_moves ? 100 : 1000) * (top_moves ? 100 : 1000);
            const int64_t bottom_ms = since + (m_clock - since) / (bottom_moves ? 100 : 1000) * (bottom_moves ? 100 : 1000);
            if (top_ms != m_shot.top_ms){
                //  (JPEG takes most of the time of these tests, and only
                //  matters where the colours are compared.)
                m_shot.top = m_screen == Screen::SUMMARY ? through_jpeg(draw_top(), m_world.look.quality) : draw_top();
                m_shot.top_ms = top_ms;
            }
            if (bottom_ms != m_shot.bottom_ms){
                m_shot.bottom = m_screen == Screen::SUMMARY || m_screen == Screen::PARTY
                    ? through_jpeg(draw_bottom(), m_world.look.quality)
                    : draw_bottom();
                m_shot.bottom_ms = bottom_ms;
            }
        }
        return m_shot;
    }
    virtual std::string trouble() const override{
        return "made up";
    }

    //  What the tests look at.
    bool has_shiny() const{
        for (const Mon& mon : m_party){
            if (!mon.egg && mon.shiny()){
                return true;
            }
        }
        return false;
    }
    size_t party_size() const{ return m_party.size(); }
    Screen screen() const{ return m_screen; }
    void set_party(std::vector<Mon> party){
        m_party = std::move(party);
    }
    void show_summary(int slot){
        m_slot = slot;
        go(Screen::SUMMARY);
    }
    World& world(){ return m_world; }

    int resets = 0;
    int shinies_lost = 0;           //  a reset with a shiny in the party
    int received = 0;
    int hatched = 0;
    int presses = 0;
    int64_t last_press_ms = 0;
    double furthest = 0;            //  from the man, in tiles

private:
    bool has(const char* button) const{
        return std::find(m_held.begin(), m_held.end(), button) != m_held.end();
    }
    bool dead() const{
        return m_world.buttons_dead_at >= 0 && m_clock >= m_world.buttons_dead_at;
    }
    void go(Screen screen){
        m_screen = screen;
        m_changed = m_clock;
    }
    //  What the game has saved.
    void load(){
        m_party.assign(1, Mon());
        if (m_world.party_full){
            Mon other;
            other.kind = 1;
            other.number[0] = 77;
            m_party.assign(6, other);
        }
        m_x = 0;
        m_steps = 0;
        m_egg_waits = false;
        m_facing_man = true;
    }
    void reset(){
        if (m_world.resets_ignored > 0){
            m_world.resets_ignored--;
            return;
        }
        resets++;
        shinies_lost += has_shiny() ? 1 : 0;
        load();
        go(Screen::BLACK);
    }

    Mon next_mon(){
        received++;
        Mon mon = random_mon(m_dice, m_world.always_the_same);
        if (received == m_world.shiny_at){
            mon.star = m_world.star;
            mon.colours = m_world.colours;
        }
        mon.odd = received == m_world.odd_at ? 1 : 0;
        return mon;
    }

    void pressed(const std::string& button){
        //  A new screen takes a moment.
        if (m_clock - m_changed < 250){
            return;
        }
        const bool a = button == "A";
        const bool b = button == "B";
        switch (m_screen){
        case Screen::TITLE:
            if (a || button == "START"){
                go(Screen::CONTINUE);
            }
            break;
        case Screen::CONTINUE:
            if (a){
                go(Screen::LOADING);
            }
            break;
        case Screen::WORLD:
            if (a && (!m_world.eggs || (m_facing_man && std::fabs(m_x) < 0.5))){
                m_line = 0;
                m_after_gift = m_world.eggs ? false : m_party.size() > 1 && !m_world.party_full;
                go(Screen::TALK);
            }else if (button == "X"){
                if (m_world.menus_ignored > 0 && resets >= m_world.menus_ignored_after){
                    m_world.menus_ignored--;
                    break;
                }
                go(Screen::MENU);
            }else if (button == "UP" || button == "DOWN" || button == "LEFT" || button == "RIGHT"){
                m_facing_man = button == "UP";
            }
            break;
        case Screen::TALK:
            if (a || b){
                m_line++;
                const int lines = m_world.eggs ? 1 : m_world.talk_lines;
                if (m_line < lines){
                    go(Screen::TALK);
                }else{
                    const bool asks = m_world.eggs ? m_egg_waits && m_party.size() < 6 : !m_after_gift;
                    go(asks ? Screen::QUESTION : Screen::WORLD);
                }
            }
            break;
        case Screen::QUESTION:
            if (a){
                Mon mon = next_mon();
                if (m_world.eggs){
                    mon.egg = true;
                    mon.steps = m_world.egg_steps + 40 * (int)m_party.size();
                    m_egg_waits = false;
                }
                if (m_party.size() < 6){
                    m_party.push_back(mon);
                }
                go(Screen::RECEIVED);
            }else if (b){
                go(Screen::WORLD);
            }
            break;
        case Screen::RECEIVED:
            if (a || b){
                go(m_world.eggs ? Screen::WORLD : Screen::NICKNAME);
            }
            break;
        case Screen::NICKNAME:
        case Screen::HATCHED:
            if (b){
                go(Screen::WORLD);
            }else if (a){
                go(Screen::KEYBOARD);
            }
            break;
        case Screen::MENU:
            if (a){
                m_cursor = 0;
                go(Screen::PARTY);
            }else if (b || button == "X"){
                go(Screen::WORLD);
            }
            break;
        case Screen::PARTY:
            if (a){
                go(Screen::CHOICE);
            }else if (b){
                go(Screen::MENU);
            }else{
                const int to = m_cursor + (button == "DOWN" ? 2 : button == "UP" ? -2 : button == "RIGHT" ? 1 : button == "LEFT" ? -1 : 0);
                if (to >= 0 && to < (int)m_party.size()){
                    m_cursor = to;
                }
                m_changed = m_clock;
            }
            break;
        case Screen::CHOICE:
            if (a){
                m_slot = m_cursor;
                go(Screen::SUMMARY);
            }else if (b){
                go(Screen::PARTY);
            }
            break;
        case Screen::SUMMARY:
            if (b){
                go(Screen::PARTY);
            }
            break;
        case Screen::OH:
            if (a || b){
                go(Screen::HATCHING);
            }
            break;
        default:
            break;
        }
    }

    void pass(int ms){
        while (ms > 0){
            const int part = std::min(ms, 20);
            ms -= part;
            m_clock += part;
            const int64_t here = m_clock - m_changed;
            if (m_screen == Screen::BLACK && here >= 7000){
                go(Screen::TITLE);
            }else if (m_screen == Screen::LOADING && here >= 2500){
                go(Screen::WORLD);
            }else if (m_screen == Screen::HATCHING && here >= 8000){
                for (Mon& mon : m_party){
                    if (mon.egg && mon.steps <= 0){
                        mon.egg = false;
                        hatched++;
                        break;
                    }
                }
                go(Screen::HATCHED);
            }else if (m_screen == Screen::WORLD && m_world.eggs && !dead() && (has("LEFT") || has("RIGHT"))){
                ride(part);
            }
        }
    }
    void ride(int ms){
        if (m_world.battle_at >= 0 && m_clock >= m_world.battle_at){
            go(Screen::BATTLE);
            return;
        }
        const double before = m_x;
        //  Not exactly as fast each time.
        const double way = 0.008 * ms * (0.94 + 0.01 * m_dice.below(13));
        m_x = std::clamp(m_x + (has("LEFT") ? -way : way), -60.0, 60.0);
        furthest = std::max(furthest, std::fabs(m_x));
        m_way += std::fabs(m_x - before);
        while (m_way >= 1){
            m_way -= 1;
            m_steps++;
            if (m_world.lay_steps > 0 && m_steps % m_world.lay_steps == 0 && m_dice.below(3) > 0){
                m_egg_waits = true;
            }
            for (Mon& mon : m_party){
                if (mon.egg && --mon.steps <= 0){
                    go(Screen::OH);
                    return;
                }
            }
        }
    }

    QImage draw_top() const{
        QImage image(TOP_WIDTH, TOP_HEIGHT, QImage::Format_RGB32);
        const QRgb plain = qRgb(40, 44, 52);
        switch (m_screen){
        case Screen::BLACK:
        case Screen::LOADING:
            image.fill(qRgb(0, 0, 0));
            return image;
        case Screen::TITLE:
            image.fill(qRgb(30, 60, 140));
            word(image, 60, 80, "The Game", qRgb(255, 255, 255), 4);
            return image;
        case Screen::CONTINUE:
            image.fill(qRgb(70, 120, 180));
            box(image, 40, 40, 320, 120, qRgb(250, 250, 250));
            word(image, 60, 60, "Continue", plain, 3);
            return image;
        case Screen::SUMMARY:
            return draw_summary_top(m_party[(size_t)std::min<int>(m_slot, (int)m_party.size() - 1)], m_world.look, m_clock);
        case Screen::HATCHING:
            image.fill(qRgb(16, 24, 60));
            ball(image, 200 + 20 * std::sin((double)m_clock / 160.0), 120, 50, 62, qRgb(238, 232, 214));
            return image;
        case Screen::BATTLE:
            image.fill(qRgb(150, 200, 230));
            ball(image, 290, 90, 40, 40, qRgb(120, 90, 60));
            return image;
        case Screen::MENU:
        case Screen::PARTY:
        case Screen::CHOICE:
            image.fill(qRgb(214, 226, 238));
            word(image, 40, 60, "Party", plain, 4);
            return image;
        default:
            break;
        }
        //  The world, with a box of words over it.
        image = draw_road(m_world.eggs ? m_x : 40, m_screen == Screen::WORLD ? m_clock : 0);
        if (m_screen != Screen::WORLD){
            box(image, 10, 176, 380, 58, qRgb(250, 250, 250));
            word(image, 24, 186, std::string(3 + (size_t)m_line, 'k') + " some words", plain, 2);
        }
        return image;
    }
    QImage draw_bottom() const{
        const QRgb plain = qRgb(40, 44, 52);
        QImage image(BOTTOM_WIDTH, BOTTOM_HEIGHT, QImage::Format_RGB32);
        switch (m_screen){
        case Screen::BLACK:
        case Screen::LOADING:
        case Screen::TITLE:
        case Screen::HATCHING:
            image.fill(qRgb(0, 0, 0));
            return image;
        case Screen::SUMMARY:
            return draw_summary_bottom(m_party[(size_t)std::min<int>(m_slot, (int)m_party.size() - 1)], m_world.look);
        case Screen::MENU:
            image.fill(qRgb(60, 90, 140));
            for (int c = 0; c < 6; c++){
                box(image, 14 + 152 * (c % 2), 16 + 72 * (c / 2), 140, 60, qRgb(240, 240, 246));
            }
            return image;
        case Screen::PARTY:
        case Screen::CHOICE:
            image.fill(qRgb(70, 110, 90));
            for (int c = 0; c < 6; c++){
                const int x = 8 + 156 * (c % 2);
                const int y = 10 + 74 * (c / 2);
                if (c >= (int)m_party.size()){
                    box(image, x, y, 148, 64, qRgb(60, 96, 80));
                    continue;
                }
                box(image, x, y, 148, 64, c == m_cursor ? qRgb(250, 230, 150) : qRgb(230, 236, 240));
                const Mon& mon = m_party[(size_t)c];
                const int hop = (m_clock / 300 + c) % 2 == 0 ? 0 : 4;
                ball(image, x + 22, y + 34 - hop, 12, mon.egg ? 15 : 12, mon.egg ? qRgb(238, 232, 214) : qRgb(120, 90, 180));
                word(image, x + 44, y + 14, mon.egg ? "Egg" : "Name", plain, 2);
            }
            if (m_screen == Screen::CHOICE){
                box(image, 180, 60, 130, 120, qRgb(255, 255, 255));
                word(image, 190, 70, "Summary", plain, 2);
            }
            return image;
        case Screen::KEYBOARD:
            image.fill(qRgb(230, 230, 230));
            for (int c = 0; c < 40; c++){
                box(image, 10 + 30 * (c % 10), 60 + 40 * (c / 10), 26, 34, qRgb(120, 120, 130));
            }
            return image;
        case Screen::BATTLE:
            image.fill(qRgb(40, 40, 60));
            box(image, 60, 60, 200, 80, qRgb(210, 60, 60));
            return image;
        default:
            break;
        }
        image.fill(qRgb(30, 120, 160));
        for (int c = 0; c < 9; c++){
            ball(image, 50 + 110 * (c % 3), 50 + 70 * (c / 3), 22, 22, qRgb(90, 180, 210));
        }
        return image;
    }

    World m_world;
    Dice m_dice;
    int64_t m_clock = 0;
    int64_t m_changed = 0;
    Screen m_screen = Screen::WORLD;
    std::vector<std::string> m_held;
    std::vector<Mon> m_party;
    int m_cursor = 0;
    int m_slot = 0;
    int m_line = 0;
    bool m_after_gift = false;
    double m_x = 0;
    double m_way = 0;
    int m_steps = 0;
    bool m_egg_waits = false;
    bool m_facing_man = true;
    Shot m_shot;
};


class TestHost : public HuntHost{
public:
    virtual void log(const std::string& text, Color color) override{
        (void)color;
        lines += text + "\n";
    }
    virtual void count(HuntCount what) override{
        counts[(size_t)what]++;
    }
    virtual std::string save(const QImage& picture, const std::string& name) override{
        (void)picture;
        saved.push_back(name);
        return "saved";
    }
    virtual void keep_normal(const SummaryPictures& pictures, bool by_person) override{
        (void)pictures;
        by_person_count += by_person ? 1 : 0;
        kept++;
    }
    std::string lines;
    int counts[5] = {0, 0, 0, 0, 0};
    std::vector<std::string> saved;
    int kept = 0;
    int by_person_count = 0;
};

std::vector<KeyStep> keys(const std::string& text){
    std::vector<KeyStep> steps;
    (void)parse_keys(text, steps);
    return steps;
}

GiftHunt gift_hunt(){
    GiftHunt hunt;
    hunt.timing.press_gap_ms = 400;
    hunt.to_world = keys("A, WAIT:800, A, WAIT:3500");
    hunt.take = keys("A*5, B*6");
    hunt.to_summary = keys("X, WAIT:300, A, WAIT:300, RIGHT, A, A");
    return hunt;
}

EggHunt egg_hunt(){
    EggHunt hunt;
    hunt.timing.press_gap_ms = 400;
    hunt.to_world = keys("A, WAIT:800, A, WAIT:3500");
    hunt.lap = keys("LEFT:2500, RIGHT:2500");
    hunt.ask = keys("UP, A*3, B*4");
    hunt.to_party = keys("X, WAIT:300, A, WAIT:300");
    hunt.ride = keys("LEFT:3000, RIGHT:3000");
    hunt.eggs = 3;
    return hunt;
}

//  Normal summaries that a person has looked at.
void teach(NormalSummaries& normal, const Look& look, int count, uint32_t seed = 7){
    Dice dice(seed);
    for (int c = 0; c < count; c++){
        normal.learn(pictures_of(random_mon(dice, false), look, 1700 * c, 6));
    }
}


class Checks{
public:
    void operator()(bool ok, const std::string& what){
        if (!ok){
            m_failures += what + "\n";
        }
    }
    UnitTestResult result() const{
        if (m_failures.empty()){
            return true;
        }
        return m_failures;
    }

private:
    std::string m_failures;
};

const char* name_of(HuntEnd end){
    switch (end){
    case HuntEnd::SHINY:    return "SHINY";
    case HuntEnd::LOOK:     return "LOOK";
    case HuntEnd::FIRST:    return "FIRST";
    case HuntEnd::FINISHED: return "FINISHED";
    case HuntEnd::TROUBLE:  return "TROUBLE";
    }
    return "?";
}
std::string about(const HuntResult& result, const Pretended3DS& console){
    return std::string(" [") + name_of(result.end) + ": " + result.text + " Resets " + std::to_string(console.resets) +
        ", received " + std::to_string(console.received) + ", hatched " + std::to_string(console.hatched) + "]";
}


//
//  The tests
//

class Test_Keys : public UnitTest{
public:
    Test_Keys() : UnitTest("AIPlaysAll::ThreeDSPokemon - buttons as text, the gifts, the ride") {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        std::vector<KeyStep> steps;
        check(parse_keys("X, a*2, Right ,LEFT:2000; WAIT:1500\nTOUCH:160/120, A+B, C-LEFT:300", steps).empty(), "all kinds of keys");
        check(steps.size() == 9, "nine steps: " + std::to_string(steps.size()));
        if (steps.size() == 9){
            check(steps[0].state.buttons == std::vector<std::string>{"X"} && steps[0].hold_ms == 100, "X");
            check(steps[1].state.buttons == std::vector<std::string>{"A"} && steps[2].name == "A", "A twice");
            check(steps[4].state.buttons == std::vector<std::string>{"LEFT"} && steps[4].hold_ms == 2000, "LEFT held");
            check(steps[5].state.buttons.empty() && steps[5].hold_ms == 1500, "a wait");
            check(steps[6].state.touch_x == 160 && steps[6].state.touch_y == 120, "a touch");
            check(steps[7].state.buttons.size() == 2, "two at once");
            check(steps[8].state.circle_x == -1 && steps[8].hold_ms == 300, "the circle pad");
        }
        check(parse_keys("  ", steps).empty() && steps.empty(), "nothing is nothing");
        for (const char* wrong : {"HOME", "A*0", "A*x", "LEFT:", "LEFT:5", "WAIT", "TOUCH:320/10", "TOUCH:10", "FIRE", "L+R+START+SELECT", "A+"}){
            check(!parse_keys(wrong, steps).empty() && steps.empty(), std::string(wrong) + " is refused");
        }

        check(gifts_of(GiftGame::XY).size() == 4 && gifts_of(GiftGame::USUM).size() == 6, "the gifts of each game");
        for (const GiftInfo& gift : gifts()){
            const std::string name = gift.name;
            check(name.find("Lucario") == std::string::npos && name.find("Zygarde") == std::string::npos, "never shiny: " + name);
            check(std::string(gift_places(gift.game)).find("<b>" + name + ":</b>") != std::string::npos, "where to save for " + name);
        }

        check(keys_to_summary(1) == "A, A" && keys_to_summary(2) == "RIGHT, A, A", "the first row of the party");
        check(keys_to_summary(5) == "DOWN, DOWN, A, A" && keys_to_summary(6) == "DOWN, DOWN, RIGHT, A, A", "the last row of the party");

        //  A ride: turns are short, an egg stops it, a battle does not end.
        RideWatch watch;
        int64_t now = 0;
        const auto ride = [&](int64_t ms, double moved, RideWatch::Action expected, const char* what){
            for (int64_t c = 0; c < ms; c += 700){
                now += 700;
                const RideWatch::Action action = watch.next(now, moved);
                if (c + 700 >= ms){
                    check(action == expected, what);
                }
            }
        };
        ride(7000, 0.6, RideWatch::Action::RIDE, "riding");
        ride(1400, 0.0, RideWatch::Action::RIDE, "a turn");
        ride(3500, 0.6, RideWatch::Action::RIDE, "riding on");
        ride(4200, 0.0, RideWatch::Action::PRESS_B, "\"Oh?\"");
        ride(4900, 0.3, RideWatch::Action::RIDE, "the egg hatches");
        ride(2100, 0.0, RideWatch::Action::PRESS_B, "the words after it");
        check(watch.stops() == 0 && watch.stopped(), "the stop is not over yet");
        ride(21700, 0.6, RideWatch::Action::RIDE, "riding again");
        check(watch.stops() == 1, "one stop");
        ride(98000, 0.0, RideWatch::Action::STUCK, "a battle");
        return check.result();
    }
};


class Test_Eyes : public UnitTest{
public:
    Test_Eyes() : UnitTest("AIPlaysAll::ThreeDSPokemon - a shiny in the summary") {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checks check;
        std::string numbers;
        for (int quality : {60, 75}){
            Look look;
            look.quality = quality;
            for (int learned : {1, 3}){
                NormalSummaries normal;
                teach(normal, look, learned);
                Dice dice(99);
                int alarms = 0;
                double most = 0;
                double least = 1;
                std::string first;
                for (int c = 0; c < 40; c++){
                    const SummaryJudgement judged = normal.judge(pictures_of(random_mon(dice, false), look, 911 * c, 6));
                    most = std::max(most, judged.new_colours);
                    least = std::min(least, judged.layout);
                    if (judged.answer != SummaryAnswer::NORMAL){
                        alarms++;
                        first = first.empty() ? judged.why : first;
                    }
                }
                numbers += "quality " + std::to_string(quality) + ", " + std::to_string(learned) + " learned: " +
                    std::to_string(alarms) + " of 40 normal ones stopped, new colours at most " + std::to_string(most * 100) +
                    "%, layout at least " + std::to_string(least * 100) + "%. ";
                check(alarms == 0, "normal ones are normal (quality " + std::to_string(quality) + ", learned " + std::to_string(learned) + "): " +
                    std::to_string(alarms) + " not, first: " + first);

                //  Every way to be shiny.
                for (int kind = 0; kind < 3; kind++){
                    int seen = 0;
                    std::string missed;
                    for (int c = 0; c < 12; c++){
                        Look other = look;
                        //  The star at different places; the normal ones have nothing there.
                        const int places[4][2] = {{168, 18}, {186, 90}, {70, 40}, {180, 210}};
                        other.star_x = places[c % 4][0];
                        other.star_y = places[c % 4][1];
                        other.star_below = c >= 8;
                        Mon mon = random_mon(dice, false);
                        mon.star = kind != 1;
                        mon.colours = kind != 0;
                        const SummaryJudgement judged = normal.judge(pictures_of(mon, other, 733 * c, 6));
                        seen += judged.answer == SummaryAnswer::SHINY ? 1 : 0;
                        missed = judged.answer == SummaryAnswer::SHINY ? missed : judged.why + " (place " + std::to_string(c % 4) + ")";
                    }
                    check(seen == 12, std::string(kind == 0 ? "only the star" : kind == 1 ? "only the colours" : "the star and the colours") +
                        ": " + std::to_string(seen) + " of 12 seen, last missed: " + missed);
                }
                //  A star over something that is always there, and a small one.
                int covered = 0;
                int small = 0;
                for (int c = 0; c < 6; c++){
                    Mon mon = random_mon(dice, false);
                    Look other = look;
                    other.star_x = c < 3 ? 338 : 20 * c - 20;
                    other.star_y = c < 3 ? 45 + 24 * c : 17;
                    mon.star = true;
                    covered += normal.judge(pictures_of(mon, other, 733 * c, 6)).answer != SummaryAnswer::NORMAL ? 1 : 0;
                    mon.star = false;
                    SummaryPictures pictures;
                    for (int k = 0; k < 6; k++){
                        QImage top = draw_summary_top(mon, look, 500 * k);
                        star(top, 160 + 5 * c, 18 + c, 4, qRgb(228, 40, 44));
                        pictures.top.push_back(through_jpeg(top, quality));
                        pictures.bottom.push_back(through_jpeg(draw_summary_bottom(mon, look), quality));
                    }
                    small += normal.judge(pictures).answer == SummaryAnswer::SHINY ? 1 : 0;
                }
                check(covered == 6, "a star over a number or the name: " + std::to_string(covered) + " of 6");
                check(small == 6, "a star of 9 pixels: " + std::to_string(small) + " of 6");
                Mon odd = random_mon(dice, false);
                odd.odd = 1;
                check(normal.judge(pictures_of(odd, look, 0, 6)).answer == SummaryAnswer::DIFFERENT, "a mark nobody knows is different");
                Mon egg;
                egg.egg = true;
                check(normal.judge(pictures_of(egg, look, 0, 6)).answer != SummaryAnswer::NORMAL, "an egg is not a normal one");
                Mon partner;
                check(normal.judge(pictures_of(partner, look, 0, 6)).answer != SummaryAnswer::NORMAL, "another Pokémon is not a normal one");
                SummaryPictures road;
                for (int c = 0; c < 6; c++){
                    road.top.push_back(through_jpeg(draw_road(3, 500 * c), quality));
                    road.bottom.push_back(QImage(BOTTOM_WIDTH, BOTTOM_HEIGHT, QImage::Format_RGB32));
                    road.bottom.back().fill(qRgb(0, 0, 0));
                }
                check(normal.judge(road).answer == SummaryAnswer::OTHER_SCREEN, "the road is another screen");

                const Mon same = random_mon(dice, true);
                const SummaryPictures one = pictures_of(same, look, 0, 6);
                normal.set_last(one);
                check(normal.judge(pictures_of(same, look, 4321, 6)).same_as_last, "the same one again");
                check(!normal.judge(pictures_of(random_mon(dice, false), look, 0, 6)).same_as_last, "another one");
            }
        }
        NormalSummaries nothing;
        check(nothing.judge(pictures_of(Mon(), Look(), 0, 2)).answer == SummaryAnswer::OTHER_SCREEN, "without a normal one nothing is normal");

        //  How far the road moved.
        const QImage home = through_jpeg(draw_road(0, 0), 60);
        for (double x : {0.0, 1.0, -1.0, 3.0, -4.0}){
            const SceneShift shift = scene_shift(home, through_jpeg(draw_road(x, 1234), 60));
            check(
                shift.sure && std::abs(shift.x + (int)std::lround(x * TILE)) <= 2 && std::abs(shift.y) <= 2,
                "the road, " + std::to_string(x) + " tiles further: " + std::to_string(shift.x) + ", " + std::to_string(shift.y)
            );
        }
        QImage black(TOP_WIDTH, TOP_HEIGHT, QImage::Format_RGB32);
        black.fill(qRgb(0, 0, 0));
        check(!scene_shift(home, black).sure, "a black screen is no road");
        logger.log("3DS Pokémon: " + numbers);
        return check.result();
    }
};


class Test_CoveredStar : public UnitTest{
public:
    Test_CoveredStar() : UnitTest("AIPlaysAll::ThreeDSPokemon - a star over something that is always there") {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        struct Place{
            const char* what;
            int x;
            int y;
        };
        //  On the red ball at 14, 18 (partly), on the sign of the sex at 146,
        //  17, on the name of a stat and a number, and at the model (its
        //  colours are left out there; the red of the ball is not one of them).
        static const Place PLACES[] = {
            {"over the red ball", 22, 18}, {"over the red ball", 14, 27}, {"over the red ball", 20, 24},
            {"over the sign of the sex", 145, 17}, {"over the sign of the sex", 148, 19}, {"over the sign of the sex", 142, 15},
            {"over the name of a stat", 224, 68}, {"over the name of a stat", 236, 116}, {"over a number", 340, 92},
            {"next to the model", 148, 100}, {"next to the model", 40, 110}, {"next to the model", 60, 80}, {"next to the model", 152, 190},
            {"at the edge of the model", 134, 152}, {"at the edge of the model", 134, 168}, {"at the edge of the model", 128, 184},
            {"at the edge of the model", 110, 200}, {"at the edge of the model", 38, 176},
        };
        for (int quality : {60, 75}){
            Look look;
            look.quality = quality;
            for (int learned : {1, 4}){
                for (bool only_male : {false, true}){
                    NormalSummaries normal;
                    Dice dice(31);
                    for (int c = 0; c < learned; c++){
                        Mon mon = random_mon(dice, false);
                        mon.female = !only_male && c % 2 == 0;
                        normal.learn(pictures_of(mon, look, 1700 * c, 6));
                    }
                    const std::string which =
                        " (quality " + std::to_string(quality) + ", " + std::to_string(learned) + " learned" + (only_male ? ", all male)" : ")");
                    for (const Place& place : PLACES){
                        for (bool female : {false, true}){
                            Mon mon = random_mon(dice, false);
                            mon.female = female;
                            Look other = look;
                            other.star_x = place.x;
                            other.star_y = place.y;
                            mon.star = true;
                            const std::string where =
                                std::string(place.what) + " at " + std::to_string(place.x) + ", " + std::to_string(place.y) +
                                (female ? ", female" : ", male") + which;
                            const SummaryJudgement seen = normal.judge(pictures_of(mon, other, 733 * place.x, 6));
                            check(
                                seen.answer == SummaryAnswer::SHINY || seen.answer == SummaryAnswer::DIFFERENT,
                                "a star " + where + ": " + seen.why
                            );
                            //  The same one without it.
                            mon.star = false;
                            const SummaryJudgement without = normal.judge(pictures_of(mon, other, 733 * place.x, 6));
                            check(without.answer == SummaryAnswer::NORMAL, "no star " + where + ": " + without.why);
                        }
                    }
                }
            }
        }
        return check.result();
    }
};


class Test_Gifts : public UnitTest{
public:
    Test_Gifts() : UnitTest("AIPlaysAll::ThreeDSPokemon - the hunt for a gift, on a pretended 3DS") {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const auto play = [](Pretended3DS& console, NormalSummaries& normal, TestHost& host, const GiftHunt& hunt, const SummaryPictures& asked = SummaryPictures()){
            return run_gift_hunt(console, host, normal, hunt, asked);
        };

        //  From nothing: the first one is for a person, then the hunt goes on
        //  to the shiny, and a start after it does not reset it.
        {
            World world;
            world.shiny_at = 9;
            Pretended3DS console(world, 1);
            NormalSummaries normal;
            TestHost host;
            GiftHunt hunt = gift_hunt();
            const HuntResult first = play(console, normal, host, hunt);
            check(first.end == HuntEnd::FIRST && first.summary.valid() && console.received == 1, "the first one" + about(first, console));
            check(host.saved.size() > 15, "a picture of every button: " + std::to_string(host.saved.size()));
            const int presses = console.presses;
            const HuntResult again = play(console, normal, host, hunt, first.summary);
            check(again.end == HuntEnd::LOOK && console.presses == presses, "without an answer nothing is pressed" + about(again, console));
            hunt.this_one_is_normal = true;
            const HuntResult found = play(console, normal, host, hunt, first.summary);
            check(found.end == HuntEnd::SHINY && console.received == 9, "the shiny" + about(found, console));
            check(host.by_person_count == 1, "one was called normal by a person");
            check(console.has_shiny() && console.shinies_lost == 0, "it is still there");
            hunt.this_one_is_normal = false;
            const int before = console.presses;
            const HuntResult careful = play(console, normal, host, hunt, found.summary);
            check(careful.end == HuntEnd::LOOK && console.presses == before && console.has_shiny(), "a start with a shiny on the screen presses nothing" + about(careful, console));
            const HuntResult without = play(console, normal, host, hunt);
            check(without.end == HuntEnd::LOOK && console.presses == before && console.has_shiny(), "... also when it is not known" + about(without, console));
        }
        //  Each sign alone.
        for (int sign = 0; sign < 2; sign++){
            World world;
            world.shiny_at = 6;
            world.star = sign == 0;
            world.colours = sign == 1;
            Pretended3DS console(world, 5);
            NormalSummaries normal;
            teach(normal, world.look, 1);
            TestHost host;
            const HuntResult found = play(console, normal, host, gift_hunt());
            check(found.end == HuntEnd::SHINY && console.received == 6 && console.has_shiny(), std::string("by the ") + (sign == 0 ? "star" : "colours") + about(found, console));
        }
        //  A number of resets, none shiny.
        {
            World world;
            Pretended3DS console(world, 3);
            NormalSummaries normal;
            teach(normal, world.look, 1);
            TestHost host;
            GiftHunt hunt = gift_hunt();
            hunt.resets = 12;
            const HuntResult done = play(console, normal, host, hunt);
            check(done.end == HuntEnd::FINISHED && console.resets == 12 && host.counts[(size_t)HuntCount::NORMAL] == 12, "12 resets" + about(done, console));
        }
        //  The picture stops for good while a shiny is there: nothing is
        //  pressed after it, and it is not reset.
        for (int64_t when : {118000, 126000, 131000, 136000}){
            World world;
            world.shiny_at = 1;
            world.picture_stops_at = when;
            Pretended3DS console(world, 4);
            NormalSummaries normal;
            teach(normal, world.look, 2);
            TestHost host;
            const HuntResult stopped = play(console, normal, host, gift_hunt());
            const bool fine = stopped.end == HuntEnd::TROUBLE || stopped.end == HuntEnd::SHINY;
            check(fine && console.shinies_lost == 0 && console.last_press_ms <= when + PICTURE_OLD_MS + 1000, "no picture from " + std::to_string(when) + about(stopped, console));
        }
        //  ... and for a while.
        {
            World world;
            world.shiny_at = 3;
            world.picture_stops_at = 126000;
            world.picture_back_at = 146000;
            Pretended3DS console(world, 4);
            NormalSummaries normal;
            teach(normal, world.look, 2);
            TestHost host;
            const HuntResult found = play(console, normal, host, gift_hunt());
            check(found.end == HuntEnd::SHINY && console.received == 3 && host.lines.find("The picture is back") != std::string::npos, "the picture came back" + about(found, console));
        }
        //  The buttons stop arriving.
        {
            World world;
            world.buttons_dead_at = 200000;
            Pretended3DS console(world, 6);
            NormalSummaries normal;
            teach(normal, world.look, 2);
            TestHost host;
            const HuntResult stopped = play(console, normal, host, gift_hunt());
            check((stopped.end == HuntEnd::TROUBLE || stopped.end == HuntEnd::LOOK) && console.now_ms() < 400000, "dead buttons" + about(stopped, console));
        }
        {
            World world;
            world.resets_ignored = 1;
            world.shiny_at = 2;
            Pretended3DS console(world, 6);
            NormalSummaries normal;
            teach(normal, world.look, 2);
            TestHost host;
            const HuntResult found = play(console, normal, host, gift_hunt());
            check(found.end == HuntEnd::SHINY && host.lines.find("once more") != std::string::npos, "a reset that did not arrive" + about(found, console));
            console.world().resets_ignored = 1000;
            console.show_summary(0);
            const HuntResult stopped = play(console, normal, host, gift_hunt());
            check(stopped.end == HuntEnd::LOOK, "another Pokémon's summary is open" + about(stopped, console));
        }
        {
            World world;
            world.resets_ignored = 1000;
            Pretended3DS console(world, 6);
            NormalSummaries normal;
            teach(normal, world.look, 2);
            TestHost host;
            const HuntResult stopped = play(console, normal, host, gift_hunt());
            check(stopped.end == HuntEnd::TROUBLE && stopped.text.find("two resets") != std::string::npos && console.received == 0, "no reset arrives" + about(stopped, console));
        }
        //  The menu does not open: once, and never again (with a shiny).
        {
            World world;
            world.menus_ignored = 1;
            world.menus_ignored_after = 2;
            world.shiny_at = 4;
            Pretended3DS console(world, 8);
            NormalSummaries normal;
            teach(normal, world.look, 2);
            TestHost host;
            const HuntResult found = play(console, normal, host, gift_hunt());
            check(found.end == HuntEnd::SHINY && console.received == 4 && host.lines.find("opening the summary again") != std::string::npos, "the menu did not open once" + about(found, console));
        }
        {
            World world;
            world.menus_ignored = 1000;
            world.menus_ignored_after = 2;
            world.shiny_at = 2;
            Pretended3DS console(world, 8);
            NormalSummaries normal;
            teach(normal, world.look, 2);
            TestHost host;
            const HuntResult stopped = play(console, normal, host, gift_hunt());
            check(stopped.end == HuntEnd::LOOK && console.has_shiny() && console.shinies_lost == 0, "the menu does not open any more" + about(stopped, console));
        }
        //  ... with a normal one. The screen that was kept is no summary then:
        //  it is not learned, and it does not keep the real one from being so.
        {
            World world;
            world.menus_ignored = 1000;
            world.menus_ignored_after = 2;
            world.shiny_at = 4;
            Pretended3DS console(world, 8);
            NormalSummaries normal;
            teach(normal, world.look, 2);
            TestHost host;
            GiftHunt hunt = gift_hunt();
            const HuntResult stopped = play(console, normal, host, hunt);
            check(stopped.end == HuntEnd::LOOK && stopped.summary.valid() && console.received == 2, "the menu does not open" + about(stopped, console));
            hunt.this_one_is_normal = true;
            const size_t known = normal.count();
            const int presses = console.presses;
            const HuntResult refused = play(console, normal, host, hunt, stopped.summary);
            check(
                refused.end == HuntEnd::TROUBLE && normal.count() == known && host.by_person_count == 0 && console.presses == presses,
                "a screen that is no summary is not learned" + about(refused, console)
            );
            console.world().menus_ignored = 0;
            console.show_summary(1);
            console.wait(1000);
            const HuntResult found = play(console, normal, host, hunt, stopped.summary);
            check(
                found.end == HuntEnd::SHINY && host.by_person_count == 1 && console.received == 4 && console.shinies_lost == 0,
                "its summary, opened by hand" + about(found, console)
            );
        }
        //  The party is full: the gift goes to a box, and the same one is seen.
        {
            World world;
            world.party_full = true;
            Pretended3DS console(world, 9);
            NormalSummaries normal;
            teach(normal, world.look, 2);
            TestHost host;
            const HuntResult stopped = play(console, normal, host, gift_hunt());
            check(stopped.end == HuntEnd::TROUBLE && stopped.text.find("party full") != std::string::npos && console.resets <= 8, "the party is full" + about(stopped, console));
        }
        //  A gift that is the same for everybody.
        {
            World world;
            world.always_the_same = true;
            world.shiny_at = 11;
            world.colours = false;
            Pretended3DS console(world, 10);
            NormalSummaries normal;
            Dice dice(3);
            normal.learn(pictures_of(random_mon(dice, true), world.look, 0, 6));
            TestHost host;
            GiftHunt hunt = gift_hunt();
            hunt.alike = 24;
            const HuntResult found = play(console, normal, host, hunt);
            check(found.end == HuntEnd::SHINY && console.received == 11, "always the same one" + about(found, console));
        }
        //  Too few presses: nothing is received, so the summary is another one's.
        {
            World world;
            world.talk_lines = 30;
            Pretended3DS console(world, 11);
            NormalSummaries normal;
            teach(normal, world.look, 2);
            TestHost host;
            const HuntResult stopped = play(console, normal, host, gift_hunt());
            check((stopped.end == HuntEnd::LOOK || stopped.end == HuntEnd::SHINY) && console.resets == 1, "still talking" + about(stopped, console));
        }
        return check.result();
    }
};


class Test_Eggs : public UnitTest{
public:
    Test_Eggs() : UnitTest("AIPlaysAll::ThreeDSPokemon - the hunt with eggs, on a pretended 3DS") {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        World road;
        road.eggs = true;

        {
            Pretended3DS console(road, 1);
            NormalSummaries normal;
            TestHost host;
            const HuntResult stopped = run_egg_hunt(console, host, normal, egg_hunt(), SummaryPictures());
            check(stopped.end == HuntEnd::TROUBLE && console.presses == 0, "without a normal one it does not start" + about(stopped, console));

            Dice dice(2);
            console.set_party({Mon(), random_mon(dice, false)});
            console.show_summary(1);
            console.wait(500);
            const HuntResult learned = learn_normal(console, host, normal, egg_hunt().timing);
            check(learned.end == HuntEnd::FINISHED && normal.count() == 1, "a normal one is remembered" + about(learned, console));
        }
        //  Rounds until the shiny, the fifth egg.
        for (int sign = 0; sign < 2; sign++){
            World world = road;
            world.shiny_at = 5;
            world.star = sign == 0;
            world.colours = sign == 1;
            Pretended3DS console(world, 21);
            NormalSummaries normal;
            teach(normal, world.look, 1);
            TestHost host;
            const HuntResult found = run_egg_hunt(console, host, normal, egg_hunt(), SummaryPictures());
            check(found.end == HuntEnd::SHINY && console.resets == 2 && console.has_shiny() && console.shinies_lost == 0, "the shiny egg" + about(found, console) + "\n" + host.lines);
        }
        //  Two rounds without one.
        {
            World world = road;
            Pretended3DS console(world, 22);
            NormalSummaries normal;
            teach(normal, world.look, 1);
            TestHost host;
            EggHunt hunt = egg_hunt();
            hunt.rounds = 2;
            const HuntResult done = run_egg_hunt(console, host, normal, hunt, SummaryPictures());
            check(done.end == HuntEnd::FINISHED && console.resets == 2 && console.hatched == 6 && host.counts[(size_t)HuntCount::HATCHED] == 6, "two rounds" + about(done, console) + "\n" + host.lines);
            check(console.furthest <= 32, "it stays on its way: up to " + std::to_string(console.furthest) + " tiles from the man");
        }
        //  Eggs that hatch before the party is full, a shiny as well.
        for (int shiny : {0, 1}){
            World world = road;
            world.egg_steps = 30;
            world.shiny_at = shiny;
            Pretended3DS console(world, 23);
            NormalSummaries normal;
            teach(normal, world.look, 1);
            TestHost host;
            EggHunt hunt = egg_hunt();
            hunt.rounds = 1;
            const HuntResult done = run_egg_hunt(console, host, normal, hunt, SummaryPictures());
            check(done.end == (shiny ? HuntEnd::SHINY : HuntEnd::FINISHED) && console.shinies_lost == 0, "eggs that hatch early" + about(done, console) + "\n" + host.lines);
        }
        //  Only the eggs of the party.
        for (int shiny : {0, 1}){
            Pretended3DS console(road, 24);
            Dice dice(5);
            std::vector<Mon> party{Mon()};
            for (int c = 0; c < 5; c++){
                Mon egg = random_mon(dice, false);
                egg.egg = true;
                egg.steps = 200 + 30 * c;
                egg.star = shiny != 0 && c == 3;
                party.push_back(egg);
            }
            console.set_party(party);
            NormalSummaries normal;
            teach(normal, road.look, 1);
            TestHost host;
            EggHunt hunt = egg_hunt();
            hunt.eggs = 5;
            hunt.only_hatch = true;
            const HuntResult done = run_egg_hunt(console, host, normal, hunt, SummaryPictures());
            check(done.end == (shiny ? HuntEnd::SHINY : HuntEnd::FINISHED) && console.resets == 0 && (shiny ? console.has_shiny() : console.hatched == 5), "the eggs of the party" + about(done, console) + "\n" + host.lines);
            check(console.furthest <= 32, "it stays on its way with the eggs of the party: up to " + std::to_string(console.furthest) + " tiles");
        }
        //  It stops at an odd one that is not shiny. A person calls it normal,
        //  and the others of that round are looked at, without a reset.
        {
            World world = road;
            world.odd_at = 4;
            world.shiny_at = 6;
            Pretended3DS console(world, 29);
            NormalSummaries normal;
            teach(normal, world.look, 1);
            TestHost host;
            EggHunt hunt = egg_hunt();
            const HuntResult odd = run_egg_hunt(console, host, normal, hunt, SummaryPictures());
            check(odd.end == HuntEnd::LOOK && console.resets == 2, "an odd one" + about(odd, console) + "\n" + host.lines);
            const HuntResult learned = learn_normal(console, host, normal, hunt.timing);
            check(learned.end == HuntEnd::FINISHED, "the odd one is a normal one" + about(learned, console));
            hunt.only_hatch = true;
            const HuntResult found = run_egg_hunt(console, host, normal, hunt, SummaryPictures());
            check(
                found.end == HuntEnd::SHINY && console.resets == 2 && console.has_shiny() && console.shinies_lost == 0,
                "the others of that round" + about(found, console) + "\n" + host.lines
            );
        }
        //  One that hatched before the start is no egg, also not when it is the
        //  first of them, or has the colours of an egg.
        for (int c = 0; c < 4; c++){
            World world = road;
            if (c >= 2){
                world.look.shiny = qRgb(238, 232, 214);
            }
            Dice dice(6);
            Mon shiny = random_mon(dice, false);
            shiny.star = true;
            shiny.colours = true;
            Mon egg = random_mon(dice, false);
            egg.egg = true;
            egg.steps = 300;
            Pretended3DS console(world, 30);
            console.set_party({Mon(), c % 2 == 0 ? shiny : random_mon(dice, false), c % 2 == 0 ? egg : shiny, egg});
            NormalSummaries normal;
            teach(normal, world.look, 1);
            TestHost host;
            EggHunt hunt = egg_hunt();
            hunt.only_hatch = true;
            const HuntResult found = run_egg_hunt(console, host, normal, hunt, SummaryPictures());
            check(
                found.end == HuntEnd::SHINY && console.resets == 0 && console.hatched == 0 && host.counts[(size_t)HuntCount::SHINY] == 1,
                "a shiny that had hatched before (" + std::to_string(c) + ")" + about(found, console) + "\n" + host.lines
            );
        }
        //  No egg comes; a battle; eggs that never hatch.
        {
            World world = road;
            world.lay_steps = 0;
            Pretended3DS console(world, 25);
            NormalSummaries normal;
            teach(normal, world.look, 1);
            TestHost host;
            EggHunt hunt = egg_hunt();
            hunt.laps = 4;
            const HuntResult stopped = run_egg_hunt(console, host, normal, hunt, SummaryPictures());
            check(stopped.end == HuntEnd::TROUBLE && stopped.text.find("no egg came") != std::string::npos, "no eggs" + about(stopped, console));
        }
        {
            World world = road;
            world.battle_at = 300000;
            Pretended3DS console(world, 26);
            NormalSummaries normal;
            teach(normal, world.look, 1);
            TestHost host;
            const HuntResult stopped = run_egg_hunt(console, host, normal, egg_hunt(), SummaryPictures());
            check(stopped.end == HuntEnd::TROUBLE && stopped.text.find("battle") != std::string::npos, "a battle" + about(stopped, console));
        }
        {
            World world = road;
            world.egg_steps = 1000000;
            Pretended3DS console(world, 27);
            NormalSummaries normal;
            teach(normal, world.look, 1);
            TestHost host;
            EggHunt hunt = egg_hunt();
            hunt.eggs = 1;
            hunt.hatch_minutes = 6;
            const HuntResult stopped = run_egg_hunt(console, host, normal, hunt, SummaryPictures());
            check(stopped.end == HuntEnd::TROUBLE && stopped.text.find("not hatched") != std::string::npos && console.resets == 1, "eggs that do not hatch" + about(stopped, console));
        }
        //  No picture while a shiny has hatched.
        for (int64_t when : {150000, 210000, 260000, 330000}){
            World world = road;
            world.shiny_at = 1;
            world.picture_stops_at = when;
            Pretended3DS console(world, 28);
            NormalSummaries normal;
            teach(normal, world.look, 1);
            TestHost host;
            const HuntResult stopped = run_egg_hunt(console, host, normal, egg_hunt(), SummaryPictures());
            check((stopped.end == HuntEnd::TROUBLE || stopped.end == HuntEnd::SHINY) && console.shinies_lost == 0 && console.resets <= 1, "no picture on the road from " + std::to_string(when) + about(stopped, console));
        }
        return check.result();
    }
};


}


void add_tests_ThreeDSPokemon(UnitTestDatabase& database){
    database.add<Test_Keys>();
    database.add<Test_Eyes>();
    database.add<Test_CoveredStar>();
    database.add<Test_Gifts>();
    database.add<Test_Eggs>();
}


}
}
}
