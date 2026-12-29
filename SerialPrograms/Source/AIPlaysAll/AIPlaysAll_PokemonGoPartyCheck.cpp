/*  AIPlaysAll Pokemon GO Party Check (the battle parties held to pictures that are drawn here and played on a pretend game)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoParty.h.  No screenshot of the game is used: the party screen, the PARTY tab and what is on them are drawn with the places
 *  and colours that they have in the game on an unfolded phone.  Then the code of the bot plays two pretend games: one that offers a party for a cup
 *  with a Pokémon in it that may not take part, and the PARTY tab with its sections, cards, names and list of the Pokémon.
 *
 */

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <memory>
#include <vector>
#include <opencv2/imgproc.hpp>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include "AIPlaysAll_PokemonGoBattle.h"
#include "AIPlaysAll_PokemonGoLock.h"
#include "AIPlaysAll_PokemonGoParty.h"
#include "AIPlaysAll_PokemonGoPretend.h"
#include "AIPlaysAll_PokemonGoTeams.h"
#include "AIPlaysAll_PokemonGoVision.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Party{

namespace{

const int W = Loop::REF_W;
const int H = Loop::REF_H;
const cv::Scalar CARD(239, 253, 247);
const cv::Scalar INK(100, 90, 55);
const cv::Scalar GREEN(150, 205, 110);
const cv::Scalar PALE(222, 220, 195);
const cv::Scalar PALE_INK(192, 194, 175);       //  the CP of a pale tile in the list (29 December 2026)

int px(double x){
    return (int)std::lround(x * W);
}
int py(double y){
    return (int)std::lround(y * H);
}
cv::Rect box(double y0, double y1, double x0, double x1){
    return cv::Rect(px(x0), py(y0), px(x1) - px(x0), py(y1) - py(y0));
}
bool in(int x, int y, double y0, double y1, double x0, double x1){
    return box(y0, y1, x0, x1).contains(cv::Point(x, y));
}
void fill(cv::Mat& img, double y0, double y1, double x0, double x1, const cv::Scalar& colour){
    cv::rectangle(img, box(y0, y1, x0, x1), colour, cv::FILLED);
}
void pill(cv::Mat& img, double y0, double y1, double x0, double x1, const cv::Scalar& colour){
    const int r = (py(y1) - py(y0)) / 2;
    cv::rectangle(img, cv::Rect(px(x0) + r, py(y0), px(x1) - px(x0) - 2 * r, 2 * r), colour, cv::FILLED);
    cv::circle(img, cv::Point(px(x0) + r, py(y0) + r), r, colour, cv::FILLED, cv::LINE_AA);
    cv::circle(img, cv::Point(px(x1) - r, py(y0) + r), r, colour, cv::FILLED, cv::LINE_AA);
}
void text(cv::Mat& img, const QString& what, double x, double y, double scale, const cv::Scalar& colour){
    int base = 0;
    const std::string s = what.toStdString();
    const cv::Size size = cv::getTextSize(s, cv::FONT_HERSHEY_SIMPLEX, scale, 4, &base);
    cv::putText(img, s, cv::Point(px(x) - size.width / 2, py(y) + size.height / 2), cv::FONT_HERSHEY_SIMPLEX, scale, colour, 4, cv::LINE_AA);
}

//  A line of the reader: each word in the middle of where it is.
struct Said{
    QString text;
    double x;
};
Nav::Line line_of(const std::vector<Said>& words, double y){
    Nav::Line line;
    QStringList all;
    for (const Said& word : words){
        const QStringList parts = word.text.split(' ');
        for (qsizetype i = 0; i < parts.size(); i++){
            line.words.push_back(Nav::Word{parts[i], px(word.x + 0.05 * ((double)i - 0.5 * (double)(parts.size() - 1))), py(y)});
        }
        all << word.text;
    }
    line.text = all.join(' ');
    line.x = line.words.empty() ? 0 : line.words[0].x;
    line.y = py(y);
    return line;
}


struct Pokemon{
    QString name;
    int cp = 0;
    bool allowed = true;                        //  may take part in the cup
    bool pale = false;                          //  the list dims its CP: it cannot fight now
};

//  ---- the party screen of a cup

cv::Mat party_picture(const std::vector<Pokemon>& party){
    cv::Mat img(H, W, CV_8UC3, cv::Scalar(150, 90, 40));
    fill(img, 0.565, 0.944, 0.066, 0.933, CARD);
    bool good = true;
    for (size_t i = 0; i < 3; i++){
        const double x = std::array<double, 3>{0.312, 0.499, 0.687}[i];
        cv::rectangle(img, box(0.696, 0.800, x - 0.065, x + 0.065), cv::Scalar(235, 215, 195), 4);
        if (party[i].cp == 0){                  //  an empty slot
            text(img, "+", x, 0.75, 4.0, cv::Scalar(120, 120, 120));
            good = false;
            continue;
        }
        const bool here = party[i].allowed;
        good = good && here;
        text(img, QString::number(party[i].cp), x + 0.018, 0.674, 2.2, INK);
        cv::circle(img, cv::Point(px(x), py(0.75)), 60, here ? cv::Scalar(120, 40, 90) : cv::Scalar(235, 215, 220), cv::FILLED);
        text(img, party[i].name, x, 0.822, 1.2, here ? INK : cv::Scalar(215, 210, 200));
    }
    pill(img, 0.827, 0.902, 0.314, 0.684, good ? GREEN : PALE);
    text(img, "USE THIS PARTY", 0.5, 0.866, 1.6, cv::Scalar(255, 255, 255));
    return img;
}
std::vector<Nav::PartyCp> party_numbers(const std::vector<Pokemon>& party){
    std::vector<Nav::PartyCp> out;
    for (size_t i = 0; i < 3; i++){
        if (party[i].cp != 0){
            out.push_back(Nav::PartyCp{party[i].cp, px(std::array<double, 3>{0.33, 0.517, 0.705}[i]), py(0.674)});
        }
    }
    return out;
}

//  ---- the list of the Pokémon

struct Place{
    double x;
    double y;
};
Place tile_place(size_t i){
    return Place{0.20 + 0.30 * (double)(i % 3), 0.34 + 0.17 * (double)(i / 3)};
}
Nav::Lines list_lines(const std::vector<Pokemon>& shown){
    Nav::Lines out{line_of({{"TAGS", 0.27}, {"POKEMON", 0.73}}, 0.06), line_of({{"SEARCH", 0.5}}, 0.248)};
    for (size_t row = 0; row < 3; row++){
        std::vector<Said> numbers, names;
        for (size_t i = 3 * row; i < std::min(shown.size(), 3 * row + 3); i++){
            numbers.push_back(Said{"CP", tile_place(i).x - 0.08});
            numbers.push_back(Said{QString::number(shown[i].cp), tile_place(i).x});
            names.push_back(Said{shown[i].name.toUpper(), tile_place(i).x});
        }
        if (!numbers.empty()){
            out.push_back(line_of(numbers, tile_place(3 * row).y));
            out.push_back(line_of(names, tile_place(3 * row).y + 0.10));
        }
    }
    out.push_back(line_of({{"CANCEL", 0.28}}, 0.93));
    return out;
}

//  The same list on an unfolded phone (24 December 2026): the search field is lower, the tiles are higher, and DONE is under the first three of them.
const double FOLD_FIELD = 0.431;
const double FOLD_CP = 0.599;
const double FOLD_NAME = 0.782;
const size_t FOLD_TILES = 3;
cv::Mat fold_picture(const std::vector<Pokemon>& shown, const QString& search){
    cv::Mat img(H, W, CV_8UC3, CARD);
    for (size_t i = 0; i < std::min(shown.size(), FOLD_TILES); i++){
        text(img, QString::number(shown[i].cp), tile_place(i).x, FOLD_CP, 3.0, shown[i].pale ? PALE_INK : INK);
        text(img, shown[i].name, tile_place(i).x, FOLD_NAME, 2.0, INK);
    }
    text(img, search, 0.5, FOLD_FIELD, 2.0, INK);
    pill(img, 0.848, 0.908, 0.53, 0.93, GREEN);
    pill(img, 0.945, 0.985, 0.10, 0.50, GREEN);             //  (green, and not DONE)
    return img;
}
Nav::Lines fold_lines(const std::vector<Pokemon>& shown, const QString& search){
    //  (what is typed is read in pieces: "CP1395-" and "1500", which is no CP of a Pokémon)
    Nav::Lines out{line_of({{"TAGS", 0.27}, {"POKEMON", 0.73}}, 0.06), line_of({{search.isEmpty() ? QString("SEARCH") : search.toUpper().replace("-", "- "), 0.5}}, FOLD_FIELD)};
    std::vector<Said> numbers, names;
    for (size_t i = 0; i < std::min(shown.size(), FOLD_TILES); i++){
        numbers.push_back(Said{"CP", tile_place(i).x - 0.08});
        numbers.push_back(Said{QString::number(shown[i].cp), tile_place(i).x});
        names.push_back(Said{shown[i].name.toUpper(), tile_place(i).x});
    }
    if (!numbers.empty()){
        out.push_back(line_of(numbers, FOLD_CP));
        out.push_back(line_of(names, FOLD_NAME));
    }
    out.push_back(line_of({{"CANCEL", 0.28}}, 0.878));
    return out;
}
//  The reader can miss the number of a tile that is alone in the list (27 December 2026: 1442 and 1441 when all but one tile were wiped out of a picture
//  of the list; the letters alone, black on white, it reads).
void lose_tile(Nav::Lines& lines, const cv::Mat& img){
    cv::Mat gray;
    cv::cvtColor(img, gray, cv::COLOR_BGR2GRAY);
    if (cv::countNonZero((gray > 0) & (gray < 255)) > 0){
        lines.erase(std::remove_if(lines.begin(), lines.end(), [](const Nav::Line& line){ return std::abs(line.y - py(FOLD_CP)) < 5; }), lines.end());
    }
}
//  Does the search of the game show this one?  "Doublade&cp1497", "cp1395-1496,cp1500".
bool shows(const QString& search, const Pokemon& one){
    static const QRegularExpression cp("^cp(\\d+)(?:-(\\d+))?$");
    for (const QString& part : search.split('&', Qt::SkipEmptyParts)){
        bool any = false;
        for (const QString& way : part.split(',')){
            const QRegularExpressionMatch m = cp.match(way);
            const int from = m.captured(1).toInt();
            any = any || (m.hasMatch() ? one.cp >= from && one.cp <= (m.captured(2).isEmpty() ? from : m.captured(2).toInt())
                                       : one.name.startsWith(way, Qt::CaseInsensitive));
        }
        if (!any){
            return false;
        }
    }
    return true;
}


//  ---- the pretend games

//  The party screen of a cup.
class Cup : public Pretend::Game{
public:
    Cup(std::vector<Pokemon> has, std::vector<Pokemon> list) : party(std::move(has)), m_list(std::move(list)){}
    std::vector<Pokemon> party;
    int slot = -1;                              //  the list is open for this one
    int swaps = 0;
    int used = 0;                               //  taps on USE THIS PARTY
    int opened = 0;                             //  the list was opened this often
    bool opens = true;                          //  a tap on a tile opens the list
    bool types = true;                          //  there is a keyboard to type with
    bool keeps = false;                         //  the list keeps the search when it is opened again
    bool leagues = false;                       //  the list of the leagues is on the screen
    bool misses = false;                        //  the reader misses the number of a tile that is alone
    QString title = "HOLIDAY CUP: GREAT LEAGUE EDITION";     //  what is read of it on the party screen
    QString limit = "1.500";
    double key = 0;                             //  the time that one key takes
    int sticks = 0;                             //  so many times the keyboard stays open after ENTER: the next tap only closes it
    int refuses = 0;                            //  the CP of a Pokémon that the list does not let you choose
    std::map<int, int> misread;                 //  a CP of the party that is read as another one ...
    int misreadings = 0;                        //  ... the first so many times
    QString alone;                              //  what is read above one tile of the party alone
    QString unread;                             //  the Pokémon of the party whose name is not read
    QStringList searched;
    QJsonObject teams;                          //  the teams file
    void choose(const QString& league){ m_league = league; }
    std::vector<std::pair<QString, int>> fighters(const Nav::Lines& screen) override{ return Teams::fighters(teams, screen); }
    Nav::Lines ocr_lines(const cv::Mat& img, int y0, std::optional<int> y1, double threshold) override{
        if (slot < 0 && !y1.has_value()){
            m_looks++;
        }
        Nav::Lines out = Pretend::Game::ocr_lines(img, y0, y1, threshold);
        if (misses && slot >= 0 && found().size() == 1){
            lose_tile(out, img);
        }
        return out;
    }
    QString ocr_line(const cv::Mat&, int) override{ return alone; }
    bool type_in(const QString& text, int erase) override{
        t += key * (double)(erase + 2);         //  (the text itself is one command)
        if (!types){
            return false;
        }
        m_keyboard = sticks > 0;
        sticks--;
        if (m_focus){
            m_field.chop(erase);
            m_field += text;
        }
        m_focus = false;
        searched << m_field;
        return true;
    }

    cv::Mat picture() override{ return slot < 0 ? party_picture(party) : fold_picture(found(), m_field.isEmpty() ? QString("Search") : m_field); }
    Nav::Lines lines() override{
        if (slot >= 0){
            return fold_lines(found(), m_field);
        }
        if (leagues){
            return {line_of({{"CHOOSE YOUR LEAGUE", 0.5}}, 0.10), line_of({{"HOLIDAY CUP: GREAT", 0.7}}, 0.58), line_of({{"LEAGUE EDITION", 0.7}}, 0.61),
                line_of({{"MAX CP PER POKEMON: 1.500", 0.7}}, 0.64)};
        }
        Nav::Lines out{line_of({{title, 0.5}}, 0.22), line_of({{"MAX CP PER POKEMON: " + limit, 0.5}}, 0.26),
            line_of({{"CHOOSE YOUR PARTY", 0.5}}, 0.526)};
        std::vector<Said> numbers, names;
        for (size_t i = 0; i < 3; i++){
            const double x = std::array<double, 3>{0.33, 0.517, 0.705}[i];
            if (party[i].cp != 0){
                numbers.push_back(Said{"CP", x - 0.07});
                const auto wrong = misread.find(party[i].cp);
                numbers.push_back(Said{QString::number(wrong != misread.end() && m_looks <= misreadings ? wrong->second : party[i].cp), x});
                if (party[i].allowed && party[i].name != unread){
                    names.push_back(Said{party[i].name.toUpper(), x});
                }
            }
        }
        out.push_back(line_of(numbers, 0.674));
        out.push_back(line_of(names, 0.822));
        return out;
    }
    void touch(int x, int y) override{
        if (leagues){
            leagues = false;
            return;
        }
        if (slot < 0){
            for (int i = 0; i < 3; i++){
                const double middle = std::array<double, 3>{0.312, 0.499, 0.687}[(size_t)i];
                if (opens && in(x, y, 0.696, 0.80, middle - 0.065, middle + 0.065)){
                    slot = i;
                    opened++;
                    m_chosen.reset();
                    m_field = keeps ? m_field : QString();
                }
            }
            used += in(x, y, 0.827, 0.902, 0.314, 0.684) ? 1 : 0;
            map = map || in(x, y, 0.075, 0.115, 0.075, 0.130);          //  (the round button with the door)
            return;
        }
        if (m_keyboard){
            m_keyboard = false;
            return;
        }
        m_focus = in(x, y, FOLD_FIELD - 0.02, FOLD_FIELD + 0.02, 0.05, 0.95);
        const std::vector<Pokemon> shown = found();
        for (size_t i = 0; i < std::min(shown.size(), FOLD_TILES); i++){
            const double middle = tile_place(i).x;
            bool twice = false;                 //  (no two of a kind)
            for (size_t k = 0; k < 3; k++){
                twice = twice || ((int)k != slot && party[k].name == shown[i].name);
            }
            if (!twice && shown[i].cp != refuses && in(x, y, FOLD_CP - 0.02, FOLD_NAME + 0.01, middle - 0.12, middle + 0.12)){
                m_chosen = shown[i];
            }
        }
        if (in(x, y, 0.848, 0.908, 0.53, 0.93) && m_chosen.has_value()){       //  (DONE does nothing when nothing was chosen)
            party[(size_t)slot] = *m_chosen;
            swaps++;
            slot = -1;
        }else if (in(x, y, 0.848, 0.908, 0.15, 0.40)){
            slot = -1;
        }
    }
    void drag(int, int, int, int) override{}
    void go_back() override{
        slot = m_focus ? slot : -1;             //  (the keyboard first; on the party screen itself it does nothing, as on the phone on 23 December)
        m_focus = false;
    }

private:
    std::vector<Pokemon> found() const{
        std::vector<Pokemon> out;
        std::copy_if(m_list.begin(), m_list.end(), std::back_inserter(out), [&](const Pokemon& one){ return shows(m_field, one); });
        return out;
    }
    std::vector<Pokemon> m_list;                //  in the order in which the game shows it, whatever that is
    std::optional<Pokemon> m_chosen;
    QString m_field;
    bool m_focus = false;
    bool m_keyboard = false;                    //  still open over the bottom of the list
    int m_looks = 0;                            //  the numbers of the party were read this often
};


//  The PARTY tab: a long page of sections with cards, on an unfolded phone.  Everything has the place that it has in the pictures of 27 December 2026.
const double SLOT_X[3] = {0.304, 0.499, 0.694};             //  the middle of the slots, half their width, and their top and bottom under the name
const double SLOT_HALF = 0.068;
const double SLOT_Y[2] = {0.110, 0.219};
const double PENCIL_X = 0.691;
const double TRASH_X = 0.885;
const double CROSS_Y = 0.928;                               //  the round X in the middle, over whatever is under it
const double CROSS_R = 0.040;                               //  (part of the width)
class Tab : public Pretend::Game{
public:
    struct Card{
        QString name;
        std::vector<Pokemon> party;             //  (empty: three slots with a +)
    };
    struct Section{
        QString name;
        std::vector<Card> cards;
    };
    std::vector<Section> sections{
        {"GREAT LEAGUE", {{"New Party", {{"Toxtricity", 1498}, {"Weezing", 1499}, {"Oricorio", 1497}}}}},
        {"ULTRA LEAGUE", {{"New Party", {{"Altaria", 2489}, {"Trevenant", 2492}, {"Swampert", 2477}}}, {"Second", {{"Walrein", 2400}, {"Cresselia", 2399}, {"Registeel", 2398}}}}},
        {"MASTER LEAGUE", {{"New Party", {{"Dialga", 4100}, {"Zacian", 4000}, {"Mewtwo", 4050}}}}},
        {"GYMS & RAIDS", {}},
        {"POWER SPOTS", {}},
    };
    std::vector<Pokemon> owns{{"Lapras", 1489}, {"Noctowl", 1497}, {"Lanturn", 1494}, {"Dialga", 4100}, {"Zacian", 4000}, {"Lugia", 3900}};
    QJsonObject teams;                          //  the teams file
    QString dialog;                             //  "", "name" or "list"
    bool keyboard_first = true;                 //  the name is asked for with the keyboard open, as on the phone on 23 December
    bool enter_closes = true;                   //  ENTER closes the dialog (else only an OK does)
    bool enter_hides = false;                   //  ... or it closes the keyboard alone, as on the phone on 24 December
    int ok_fails = 0;                           //  so many taps on the OK of the name do nothing
    bool asks_name = true;                      //  the + asks for a name (else it makes an empty card named New Party)
    int done_fails = 0;                         //  so many taps on DONE do nothing
    int typos = 0;                              //  so many searches lose their last digit
    bool counts = true;                         //  how many Pokémon the list shows is read
    QString blind;                              //  the reader sees nothing of the tile of this Pokémon
    QStringList pale;                           //  these are pale in the list, and a tap does not choose them
    bool reads_pale = false;                    //  the reader sees a pale CP too
    double fades = 0;                           //  the list is pale for so many s after the first search: it is still coming in
    double closes = 0;                          //  the list closes by itself so many s after the first search (0: never)
    QString now = "2026-12-23 13:55";
    int late_keys = 0;                          //  so many searches do not empty the field first (the keyboard was not open yet)
    bool says_empty = true;                     //  'Select your Pokémon!' on an empty card is read
    QString blinks;                             //  the CPs on the cards are not read in the first look after this: "cancel" (of the list) or "plus"
    int remade = 0;                             //  the teams were made again this often
    int battle_teams = 0;                       //  ... and the team of the battles written
    double roll = 1.7;                          //  how much further than the finger a swipe rolls
    int searches = -1;                          //  the list closes by itself at ENTER after so many searches (-1: never)
    int strangers = 0;                          //  the list was opened for a party of the player
    int trash = 0;
    int wrong_plus = 0;                         //  a + of a section that no party was to be made in
    int opened = 0;                             //  how often the way from the map to this page was gone
    double at = 0;                              //  how far the page is scrolled

    static constexpr double HEAD = 0.223;       //  the height of a section without its cards, and of a card
    static constexpr double CARD_H = 0.368;

    //  Where everything is on the page, from its top.
    struct Spot{
        size_t section;
        int card;                               //  -1: the name of the section itself
        double y;                               //  the line of the name
    };
    std::vector<Spot> spots() const{
        std::vector<Spot> out;
        double y = 0.10;
        for (size_t s = 0; s < sections.size(); s++){
            out.push_back(Spot{s, -1, y + 0.162 - at});
            y += HEAD;
            for (size_t c = 0; c < sections[s].cards.size(); c++){
                out.push_back(Spot{s, (int)c, y + 0.04 - at});
                y += CARD_H;
            }
        }
        return out;
    }
    double length() const{
        double y = 0.10;
        for (const Section& s : sections){
            y += HEAD + CARD_H * (double)s.cards.size();
        }
        return y;
    }

    cv::Mat picture() override{
        close_in_time();
        if (dialog == "list"){
            return fold_picture(found(), m_field.isEmpty() ? QString("Search") : m_field);
        }
        cv::Mat img(H, W, CV_8UC3, cv::Scalar(255, 255, 255));
        fill(img, 0, 0.09, 0, 1, cv::Scalar(90, 40, 70));
        for (const Spot& s : spots()){
            if (s.y < 0.12 || s.y > 0.97){
                continue;
            }
            if (s.card < 0){
                text(img, sections[s.section].name, 0.5, s.y, 1.6, INK);
                cv::circle(img, cv::Point(px(0.907), py(s.y)), px(0.034), cv::Scalar(131, 207, 129), cv::FILLED, cv::LINE_AA);
                text(img, "+", 0.907, s.y, 2.5, cv::Scalar(255, 255, 255));
                continue;
            }
            const Card& card = sections[s.section].cards[(size_t)s.card];
            fill(img, std::max(s.y - 0.03, 0.09), std::min(s.y + 0.31, 1.0), 0.06, 0.94, cv::Scalar(238, 235, 215));
            text(img, card.name, 0.5, s.y, 1.6, INK);
            cv::line(img, cv::Point(px(PENCIL_X - 0.009), py(s.y + 0.008)), cv::Point(px(PENCIL_X + 0.008), py(s.y - 0.008)), INK, 9, cv::LINE_AA);
            cv::rectangle(img, box(s.y - 0.008, s.y + 0.010, TRASH_X - 0.009, TRASH_X + 0.009), INK, 4);
            for (size_t i = 0; i < 3; i++){
                const double x = SLOT_X[i];
                fill(img, std::min(s.y + SLOT_Y[0], 1.0), std::min(s.y + SLOT_Y[1], 1.0), x - SLOT_HALF, x + SLOT_HALF, cv::Scalar(255, 255, 255));
                if (i < card.party.size()){
                    text(img, QString::number(card.party[i].cp), x, s.y + 0.09, 1.8, INK);
                }
            }
        }
        cv::circle(img, cv::Point(px(0.5), py(CROSS_Y)), px(CROSS_R), cv::Scalar(120, 130, 30), cv::FILLED, cv::LINE_AA);
        if (dialog == "name"){
            dimmed_page().copyTo(img);
            fill(img, 0.222, 0.777, 0.03, 0.97, cv::Scalar(248, 255, 250));
            text(img, "Set battle party name", 0.5, 0.289, 1.8, INK);
            cv::rectangle(img, box(0.362, 0.451, 0.126, 0.872), cv::Scalar(200, 210, 60), 4);
            text(img, m_field, 0.25, 0.408, 1.8, INK);
            if (m_keys){
                fill(img, 0.51, 1.0, 0, 1, cv::Scalar(30, 30, 30));
                fill(img, 0.53, 0.58, 0, 1, cv::Scalar(255, 255, 255));
                text(img, "OK", 0.922, 0.555, 1.2, INK);
            }else{
                pill(img, 0.510, 0.621, 0.115, 0.885, cv::Scalar(155, 212, 113));
                text(img, "OK", 0.5, 0.566, 2.0, cv::Scalar(235, 255, 235));
                text(img, "CANCEL", 0.5, 0.691, 2.0, cv::Scalar(150, 200, 70));
            }
        }
        return img;
    }
    Nav::Lines lines() override{
        if (dialog == "list"){
            //  (28 December: "TAGS POKEMON Q (0) AE < PALKIA&CP4654 C) SHOW EVOLUTIONARY LINE CANCEL")
            std::vector<Pokemon> seen = found();
            const QString number = QString("(%1)").arg(seen.size());
            seen.erase(std::remove_if(seen.begin(), seen.end(), [&](const Pokemon& one){ return one.name == blind || (one.pale && !reads_pale); }), seen.end());
            Nav::Lines list = fold_lines(seen, m_field.isEmpty() ? m_field : "< " + m_field + " C)");
            if (!m_field.isEmpty()){
                if (counts){
                    list.push_back(line_of({{"Q", 0.68}, {number, 0.727}}, 0.103));
                }
                list.push_back(line_of({{"SHOW EVOLUTIONARY LINE", 0.45}}, 0.531));
            }
            return list;
        }
        Nav::Lines out{line_of({{"BATTLE", 0.297}, {"PARTY", 0.704}}, 0.068)};
        if (dialog == "name"){
            out.push_back(line_of({{"SET BATTLE PARTY NAME", 0.5}}, 0.289));
            if (m_keys){
                out.push_back(line_of({{m_field.isEmpty() ? QString("-") : m_field.toUpper(), 0.1}, {"OK", 0.922}}, 0.555));
                out.push_back(line_of({{"Q", 0.1}, {"W", 0.2}, {"E", 0.3}, {"R", 0.4}, {"T", 0.5}, {"Y", 0.6}}, 0.728));
                out.push_back(line_of({{"A", 0.1}, {"S", 0.2}, {"D", 0.3}, {"F", 0.4}, {"G", 0.5}}, 0.788));
            }else{
                out.push_back(line_of({{"CANCEL", 0.5}}, 0.691));      //  (the white OK was not read)
            }
            return out;
        }
        for (const Spot& s : spots()){
            if (s.y < 0.12 || s.y > 0.97){
                continue;
            }
            if (s.card < 0){
                out.push_back(line_of({{sections[s.section].name, 0.5}}, s.y));
                continue;
            }
            const Card& card = sections[s.section].cards[(size_t)s.card];
            //  (what the reader made of these on 27 December: the pencil is a 7 or nothing, the trash can UI, UII or UNG)
            out.push_back(line_of({{card.name.toUpper().replace("AIP", "ALP"), 0.5}, {"7", PENCIL_X}, {s.card % 2 == 0 ? "UI" : "UNG", TRASH_X}}, s.y));
            if (card.party.empty() && s.y + 0.067 < 0.99 && says_empty){
                out.push_back(line_of({{"SELECT", 0.247}, {"YOUR", 0.349}, {"POKEMON!", 0.480}}, s.y + 0.067));
            }else if (!card.party.empty() && s.y + 0.09 < 0.99 && !m_blink){
                std::vector<Said> numbers;
                for (size_t i = 0; i < card.party.size(); i++){
                    numbers.push_back(Said{"CP", SLOT_X[i] - 0.05});
                    numbers.push_back(Said{QString::number(card.party[i].cp), SLOT_X[i] + 0.02});
                }
                out.push_back(line_of(numbers, s.y + 0.09));
            }
        }
        m_blink = false;
        return out;
    }
    Nav::Lines ocr_lines(const cv::Mat& img, int y0, std::optional<int> y1, double threshold) override{
        Nav::Lines out = Pretend::Game::ocr_lines(img, y0, y1, threshold);
        if (dialog == "list" && found().size() == 1 && !found()[0].pale){
            lose_tile(out, img);
        }
        return out;
    }
    QJsonObject load_teams() override{
        return teams;
    }
    //  The first three of each league in the collection that are there and were read well (under the cap of the Great League, or over it).  The teams to build
    //  up have those that cannot fight now too.
    void make_teams(const QJsonObject& from) override{
        remade++;
        QJsonObject ready;
        QJsonObject later;
        for (const QJsonValue& league : from.value("leagues").toArray()){
            const QString title = league.toObject().value("title").toString();
            QJsonArray team;
            QJsonArray builds;
            for (const QJsonValue& v : from.value("mons").toArray()){
                const QJsonObject m = v.toObject();
                const int cp = m.value("cp").toInt();
                if ((cp <= 1500) != title.contains("Great") || !Collection::well_read(m) || Collection::is_gone(m)){
                    continue;
                }
                const QJsonObject one{{"mon", m}, {"eval", QJsonObject{{"cp", cp}, {"evolve", false}}}};
                if (builds.size() < 3){
                    builds.append(one);
                }
                if (team.size() < 3 && !Collection::is_away(m)){
                    team.append(one);
                }
            }
            ready[title] = QJsonObject{{"team", team}};
            later[title] = QJsonObject{{"team", builds}};
        }
        teams["leagues"] = from.value("leagues");
        teams["teams"] = later;
        teams["ready"] = ready;
    }
    bool write_battle_team(const QJsonObject&) override{
        battle_teams++;
        return true;
    }
    QString now_text() override{ return now; }
    void touch(int x, int y) override{
        close_in_time();
        if (map){
            map = false;                        //  (the main menu and the Battle screen are not played here)
            opened++;
            return;
        }
        const double fy = (double)y / H;
        if (dialog == "name"){
            if (m_keys ? in(x, y, 0.53, 0.58, 0.88, 0.97) : in(x, y, 0.510, 0.621, 0.115, 0.885)){
                if (ok_fails-- <= 0){
                    name_done();
                }
            }else if (!m_keys && in(x, y, 0.675, 0.707, 0.41, 0.59)){
                dialog.clear();
                if (m_new){                     //  (CANCEL: there is no new party)
                    sections[m_section].cards.pop_back();
                }
            }else{
                m_typing = m_keys || in(x, y, 0.362, 0.451, 0.126, 0.872);
            }
            return;
        }
        if (dialog == "list"){
            const std::vector<Pokemon> shown = found();
            for (size_t i = 0; i < std::min(shown.size(), FOLD_TILES); i++){
                const double middle = tile_place(i).x;
                if (in(x, y, FOLD_CP - 0.02, FOLD_NAME + 0.01, middle - 0.12, middle + 0.12) && m_picked.size() < 3 && !shown[i].pale){
                    m_picked.push_back(shown[i]);
                }
            }
            m_typing = in(x, y, FOLD_FIELD - 0.02, FOLD_FIELD + 0.02, 0.05, 0.95);
            if (in(x, y, 0.848, 0.908, 0.53, 0.93)){
                if (done_fails-- > 0){
                    return;
                }
                sections[m_section].cards[(size_t)m_card].party = m_picked;
                dialog.clear();
            }else if (in(x, y, 0.848, 0.908, 0.15, 0.40)){
                dialog.clear();
                m_blink = blinks == "cancel";
            }
            return;
        }
        if (std::hypot(x - px(0.5), y - py(CROSS_Y)) < px(CROSS_R)){
            map = true;                         //  (the X leaves the Battle screen)
            return;
        }
        for (const Spot& s : spots()){
            if (s.y < 0.12){
                continue;
            }
            if (s.card < 0){
                if (std::hypot(x - px(0.907), y - py(s.y)) < px(0.034)){
                    wrong_plus += sections[s.section].name != "GREAT LEAGUE" && sections[s.section].name != "MASTER LEAGUE" ? 1 : 0;
                    sections[s.section].cards.push_back(Card{"New Party", {}});
                    m_section = s.section;
                    m_card = (int)sections[s.section].cards.size() - 1;
                    m_blink = blinks == "plus";
                    if (asks_name){
                        open_name();
                        m_new = true;
                    }
                    return;
                }
                continue;
            }
            if (std::abs(fy - s.y) < 0.02 && std::abs(x - px(PENCIL_X)) < px(0.018)){
                m_section = s.section;
                m_card = s.card;
                open_name();
                return;
            }
            trash += std::abs(fy - s.y) < 0.02 && std::abs(x - px(TRASH_X)) < px(0.018) ? 1 : 0;
            for (double slot : SLOT_X){
                if (in(x, y, s.y + SLOT_Y[0], s.y + SLOT_Y[1], slot - SLOT_HALF, slot + SLOT_HALF)){
                    m_section = s.section;
                    m_card = s.card;
                    const Card& chosen = sections[s.section].cards[(size_t)s.card];
                    strangers += !chosen.party.empty() && chosen.name != Nav::PARTY_NAME ? 1 : 0;
                    m_picked.clear();
                    m_field.clear();
                    m_typing = false;
                    dialog = "list";
                    return;
                }
            }
        }
    }
    void drag(int, int y1, int, int y2) override{
        if (dialog.isEmpty()){
            at = std::clamp(at + roll * (double)(y1 - y2) / H, 0.0, std::max(length() - 0.9, 0.0));
        }
    }
    void go_back() override{
        if (dialog == "name" && m_keys){
            m_keys = false;
        }else if (!dialog.isEmpty()){
            dialog.clear();
        }else{
            map = true;
        }
    }
    QString shell(const QStringList& args) override{
        const QString line = args.mid(1).join(' ');
        static const QRegularExpression typed("^input text '(.*)'$");
        const QRegularExpressionMatch m = typed.match(line);
        if (m.hasMatch() && m_typing){
            m_field += m.captured(1);
            if (dialog == "list" && typos > 0){
                typos--;
                m_field.chop(1);
            }
        }else if (line.startsWith("input keyevent 123") && m_typing && dialog == "list" && !m_field.isEmpty() && late_keys > 0){
            late_keys--;
        }else if (line.startsWith("input keyevent 123") && m_typing){
            m_field.chop(line.count(" 67"));
        }else if (line == "input keyevent 66" && dialog == "list" && searches >= 0 && searches-- == 0){
            dialog.clear();
        }else if (line == "input keyevent 66" && dialog == "list"){
            m_pale_until = t + fades;
            fades = 0;
            m_closes_at = closes > 0 ? t + closes : 0;
            closes = 0;
        }else if (line == "input keyevent 66" && dialog == "name"){
            if (enter_closes){
                name_done();
            }else if (enter_hides){
                m_keys = false;
                m_typing = false;
            }
        }
        return QString();
    }

private:
    void open_name(){
        dialog = "name";
        m_keys = keyboard_first;
        m_typing = keyboard_first;
        m_new = false;
        m_field = "New Party";
    }
    //  The page behind that dialog: the colours of 24 December, from the left to the right.  Its left side, under the dialog, is just green and bright
    //  enough to be a green button for Vision::wide_buttons(), and it is lower than OK.
    static const cv::Mat& dimmed_page(){
        static const cv::Mat page = []{
            cv::Mat row(1, W, CV_8UC3, cv::Scalar(106, 122, 50));
            for (int x = px(0.023); x < px(0.977); x++){
                const double part = (x - px(0.023)) / (0.954 * W);
                row.at<cv::Vec3b>(0, x) = cv::Vec3b((uchar)(144 - 4 * part), (uchar)(160 - 35 * part), (uchar)(87 - 16 * part));
            }
            cv::Mat out = cv::repeat(row, H, 1);
            out(cv::Range(py(0.825), H), cv::Range::all()) -= cv::Scalar(6, 6, 6);
            return out;
        }();
        return page;
    }
    void name_done(){
        sections[m_section].cards[(size_t)m_card].name = m_field;
        dialog.clear();
    }
    //  The list shows what is searched for ("Lapras&cp1489").
    std::vector<Pokemon> found() const{
        std::vector<Pokemon> out;
        std::copy_if(owns.begin(), owns.end(), std::back_inserter(out), [&](const Pokemon& one){ return shows(m_field, one); });
        for (Pokemon& one : out){
            one.pale = t < m_pale_until || pale.contains(one.name);
        }
        return out;
    }
    void close_in_time(){
        if (m_closes_at > 0 && t >= m_closes_at){
            m_closes_at = 0;
            if (dialog == "list"){
                dialog.clear();
            }
        }
    }
    double m_pale_until = 0;
    double m_closes_at = 0;
    QString m_field;
    bool m_blink = false;
    bool m_keys = false;
    bool m_typing = false;                      //  the field has the focus
    bool m_new = false;                         //  the name is that of a new party
    size_t m_section = 0;
    int m_card = 0;
    std::vector<Pokemon> m_picked;
};

//  A Pokémon of the collection.
QJsonObject scanned(const QString& name, int cp, const QString& how = "name"){
    return QJsonObject{{"id", QString("%1-%2").arg(name).arg(cp)}, {"name", name}, {"cp", cp}, {"how", how}};
}

QJsonObject member(const QString& name, int cp, int becomes, bool evolve = false){
    return QJsonObject{{"mon", QJsonObject{{"name", name}, {"cp", cp}}}, {"eval", QJsonObject{{"cp", becomes}, {"evolve", evolve}}}};
}

}   //  namespace


int run_party_checks(QStringList& report){
    int count = 0;
    int failed = 0;
    auto check = [&](bool good, const QString& what){
        count++;
        if (!good){
            failed++;
            report << "FAILED: " + what;
        }
    };
    auto dimmed = [](const cv::Mat& img){
        cv::Mat out;
        img.convertTo(out, -1, 0.2);
        return out;
    };
    const Pokemon toxtricity{"Toxtricity", 1498};
    const Pokemon weezing{"Weezing", 1499, false};
    const Pokemon oricorio{"Oricorio", 1497};
    const Pokemon noctowl{"Noctowl", 1496};
    const Pokemon skarmory{"Skarmory", 1495, false};
    const Pokemon lanturn{"Lanturn", 1494};

    //  ---- USE THIS PARTY and the tiles above it
    for (const bool dark : {false, true}){
        const QString how = dark ? " (dimmed)" : "";
        const auto shown = [&](const std::vector<Pokemon>& party){ return dark ? dimmed(party_picture(party)) : party_picture(party); };
        const std::vector<Pokemon> good{toxtricity, noctowl, oricorio};
        check(!use_off(shown(good)) && slots_out(shown(good), party_numbers(good)).empty(), "a party that may fight is taken for one that may not" + how);
        const std::vector<Pokemon> second{toxtricity, weezing, oricorio};
        check(use_off(shown(second)), "the pale USE THIS PARTY is not seen" + how);
        check(slots_out(shown(second), party_numbers(second)) == std::vector<int>{1}, "the faded Pokémon in the middle is not seen" + how);
        const std::vector<Pokemon> two{skarmory, noctowl, weezing};
        check(slots_out(shown(two), party_numbers(two)) == std::vector<int>({0, 2}), "two faded Pokémon are not seen" + how);
        const std::vector<Pokemon> empty{toxtricity, oricorio, Pokemon{}};
        check(use_off(shown(empty)) && slots_out(shown(empty), party_numbers(empty)) == std::vector<int>{2}, "the empty slot is not seen" + how);
        check(slots_out(shown(second), {}) == std::vector<int>{1}, "the faded Pokémon is not seen when no CP was read" + how);
    }
    check(!use_off(cv::Mat(H, W, CV_8UC3, cv::Scalar(255, 255, 255))) && !use_off(cv::Mat(H, W, CV_8UC3, CARD)) && !use_off(cv::Mat())
          && !use_off(cv::Mat(H, W, CV_8UC3, cv::Scalar(0, 0, 0))), "a page without the button has a pale one");

    //  ---- the list of the Pokémon
    {
        const std::vector<Pokemon> list{weezing, toxtricity, noctowl, oricorio, skarmory, lanturn};
        const std::vector<Tile> tiles = picker_tiles(list_lines(list), W, H);
        bool same = tiles.size() == list.size();
        for (size_t i = 0; same && i < list.size(); i++){
            const Place p = tile_place(i);
            same = tiles[i].cp == list[i].cp && tiles[i].name == list[i].name.toUpper()
                && in(tiles[i].at.first, tiles[i].at.second, p.y - 0.02, p.y + 0.12, p.x - 0.12, p.x + 0.12);
        }
        check(same, "the tiles of the list are not read");
        check(picker_tiles({line_of({{"SEARCH", 0.5}}, 0.25), line_of({{"CP", 0.1}, {"1494", 0.2}}, 0.86)}, W, H).empty(), "a tile behind DONE is taken");
        //  (what the reader made of that list on 6 December)
        const Nav::Lines real{line_of({{"Q", 0.43}, {"SEARCH", 0.53}}, 0.248), line_of({{"CP", 0.11}, {"1499", 0.2}, {"CE", 0.43}, {"1498", 0.51}, {"CP1497", 0.83}}, 0.345),
            line_of({{"WEEZING", 0.18}, {"TOXTRICITY", 0.5}, {QString::fromUtf8("®NOCTOWL"), 0.80}}, 0.451)};
        const std::vector<Tile> read = picker_tiles(real, W, H);
        check(read.size() == 3 && read[2].cp == 1497 && read[2].name == "NOCTOWL", "the sign in front of a name is kept");
        //  On the unfolded phone of 24 December the names are further down; what is typed in the field is no tile.
        const std::vector<Pokemon> fold{Pokemon{"Snover", 507}, noctowl, oricorio};
        const std::vector<Tile> open = picker_tiles(fold_lines(fold, ""), W, H);
        check(open.size() == 3 && open[0].cp == 507 && open[0].name == "SNOVER" && open[2].name == "ORICORIO", "the tiles of an unfolded phone are not read");
        const std::vector<Tile> search = picker_tiles(fold_lines({noctowl}, "cp1395-1500"), W, H, py(FOLD_FIELD));
        check(search.size() == 1 && search[0].cp == 1496 && search[0].name == "NOCTOWL", QString("what is typed is taken for a tile (%1)").arg(search.size()));
    }

    //  ---- what is searched for
    {
        const auto cap = [](const QString& line){ return cap_of({line_of({{line, 0.5}}, 0.27)}); };
        check(cap("MAX CP PER POKEMON: 1.500") == 1500 && cap("MAX CP PER POKEMON: 500") == 500 && cap("MAX CP PER POKEMON: 2,500") == 2500
              && cap(QString::fromUtf8("MAX CP PET POKÉMON: 1.500 LIMITED")) == 1500 && cap(QString::fromUtf8("MAX CP POKÉMON: 1.500")) == 1500
              && cap("MAX CP PER POKEMON: 1.800") == 0 && cap("MAX CP PER POKEMON: NO LIMIT") == 0 && cap("CHOOSE YOUR PARTY") == 0, "the highest CP of the league is not read");
        check(cp_search(1395, 1500, {}) == "cp1395-1500" && cp_search(1395, 1500, {507, 1497, 1498, 1499}) == "cp1395-1496,cp1500"
              && cp_search(1395, 1500, {1396, 1500}) == "cp1395,cp1397-1499" && cp_search(10, 9, {}).isEmpty() && cp_search(5, 5, {5}).isEmpty(),
              "the search by CP: " + cp_search(1395, 1500, {507, 1497, 1498, 1499}));
        const std::vector<Nav::PartyCp> now = party_numbers({toxtricity, Pokemon{"Snover", 507}, oricorio});
        check(weak_slot(now, W, 1500, {}) == 1 && !weak_slot(now, W, 1500, {507}).has_value() && !weak_slot(now, W, 0, {}).has_value()
              && !weak_slot(party_numbers({toxtricity, Pokemon{"Snorlax", 1346}, oricorio}), W, 1500, {}).has_value(), "the weak Pokémon of a party");
        //  (two parties that the game proposed itself that afternoon: good enough)
        check(!weak_slot(party_numbers({Pokemon{"Miltank", 1424}, Pokemon{"Indeedee", 1482}, Pokemon{"Snorlax", 1461}}), W, 1500, {}).has_value()
              && !weak_slot(party_numbers({Pokemon{"Snorlax", 1461}, Pokemon{"Dubwool", 1389}, Pokemon{"Zeraora", 1424}}), W, 1500, {}).has_value(),
              "a party that the game proposed is changed");
        const auto title = [](const QString& line, double y){ return Nav::Lines{line_of({{line, 0.5}}, y)}; };
        check(is_cup(title("HOLIDAY;CUP: GREAT", 0.2), H, "") && is_cup(title("SAD GREAT LEAGUE EDITION", 0.2), H, "Holiday Cup: Great League Edition")
              && !is_cup(title("GREAT LEAGUE", 0.2), H, "Great League") && !is_cup(title("CUP TEAM", 0.59), H, ""), "which league is a cup");
    }

    //  The Pokémon that can fight now, of the league that the screen names.
    const auto ready = [](const QString& name, int cp, double value){
        return QJsonObject{{"mon", QJsonObject{{"name", "a nickname"}, {"cp", cp}}}, {"eval", QJsonObject{{"form_name", name}, {"value", value}}}};
    };
    const QJsonObject holiday{{"team", QJsonArray{ready("Raichu", 1484, 83.8), ready("Lapras (Shadow)", 1489, 87.6)}},
        {"reserves", QJsonArray{ready("Doublade", 1497, 91.2), ready("Toxtricity", 1498, 87.7), ready("Litleo", 507, 95.0)}}};
    const QJsonObject great_only{{"ready", QJsonObject{{"Great League", QJsonObject{{"team", QJsonArray{ready("Medicham", 1490, 90)}}}}}}};
    QJsonObject both = great_only;
    both["ready"] = QJsonObject{{"Great League", great_only.value("ready").toObject().value("Great League")}, {"Holiday Cup: Great League Edition", holiday}};
    {
        const Nav::Lines cup{line_of({{"HOLIDAY.CUP: GREAT", 0.5}}, 0.20), line_of({{"LEAGUE EDITION", 0.5}}, 0.24), line_of({{"MAX CP PER POKEMON: 1.500", 0.4}}, 0.30)};
        const Nav::Lines plain{line_of({{"GREAT LEAGUE", 0.5}}, 0.24), line_of({{"MAX CP PER POKEMON: 1.500", 0.4}}, 0.30)};
        const std::vector<std::pair<QString, int>> best = Teams::fighters(both, cup);
        check(best.size() == 5 && best[1] == std::pair<QString, int>("Doublade", 1497) && best[3] == std::pair<QString, int>("Lapras", 1489), "the best Pokémon of a cup");
        check(Teams::fighters(both, plain).size() == 1, "the best Pokémon of the league itself");
        check(Teams::fighters(great_only, cup).empty() && Teams::fighters(QJsonObject(), cup).empty(), "a cup is taken for the league of its CP");
    }

    //  ---- a cup with a Pokémon that may not take part
    const auto yes = [](const Flow::Info&){ return true; };
    {
        Cup game({toxtricity, weezing, oricorio}, {weezing, toxtricity, noctowl, oricorio, skarmory, lanturn});
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.swaps == 1 && game.party[1].name == "Noctowl" && game.slot < 0, "Weezing is not changed for Noctowl: " + info.why);
        check(game.used == 0 && !game.map, "the walk to the party screen starts a fight or leaves the screen");
    }
    {   //  The reader misses the number of a tile that is alone, until it gets the letters alone.
        Cup game({toxtricity, weezing, oricorio}, {weezing, toxtricity, noctowl, oricorio, skarmory, lanturn, Pokemon{"Lapras", 1489}});
        game.misses = true;
        game.teams = QJsonObject{{"ready", QJsonObject{{"Holiday Cup: Great League Edition", QJsonObject{{"team", QJsonArray{
            QJsonObject{{"mon", QJsonObject{{"cp", 1489}}}, {"eval", QJsonObject{{"form_name", "Lapras"}, {"value", 90}}}}}}}}}}};
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.swaps == 1 && game.party[1].name == "Lapras" && game.searched == QStringList{"Lapras&cp1489"},
              "a tile alone in the list is not read: " + game.told.join(" / "));
    }
    {   //  The first one of the list may not take part either, and a second Toxtricity would be two of a kind.
        Cup game({toxtricity, weezing, oricorio}, {Pokemon{"Toxtricity", 1500}, skarmory, lanturn});
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.swaps == 2 && game.party[1].name == "Lanturn", "the second choice is not taken: " + game.party[1].name + " " + info.why);
    }
    {   //  Two of them, on a game that dimmed itself.
        Cup game({skarmory, noctowl, weezing}, {weezing, skarmory, oricorio, lanturn});
        game.dim = true;
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && !game.dim && game.party[0].name == "Oricorio" && game.party[2].name == "Lanturn", "two Pokémon are not changed on a dimmed game: " + info.why);
    }
    {   //  Nobody is left: the walk says so in time, and goes back to the map.
        Cup game({toxtricity, weezing, oricorio}, {weezing, skarmory});
        const double t0 = game.t;
        const Flow::Run run = Flow::battle_run(game, {}, 5);
        check(run.fought == 0 && game.used == 0 && game.map && !game.told.contains("RESTARTED") && game.t - t0 < 120 && !game.told.filter("may take part on the phone").isEmpty(),
              QString("a party that cannot be made whole is not given up (%1 s)").arg(game.t - t0, 0, 'f', 0));
    }
    //  The run of 24 December: the list was in another order than by CP, and the first of it was taken, a Snover of CP 507.
    const Pokemon snover{"Snover", 507};
    const Pokemon vanillite{"Vanillite", 620};
    const Pokemon doublade{"Doublade", 1497};
    const Pokemon lapras{"Lapras", 1489};
    const std::vector<Pokemon> recent{snover, vanillite, Pokemon{"Delibird", 415}, noctowl, weezing, lapras, doublade, Pokemon{"Toxtricity", 1453}, oricorio, toxtricity};
    {
        Cup game({toxtricity, weezing, oricorio}, recent);
        game.teams = both;
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.swaps == 1 && game.party[1].name == "Doublade" && game.searched == QStringList{"Doublade&cp1497"},
              "the best Pokémon of the teams file is not taken: " + game.party[1].name + " (" + game.searched.join(" / ") + ") " + info.why);
    }
    {   //  'Holiday Cup' was not read on the party screen (16:31 that day), but it was on the list of the leagues.
        Cup game({toxtricity, weezing, oricorio}, recent);
        game.choose("Great League");
        game.teams = both;
        game.title = "SAD GREAT LEAGUE EDITION";
        game.leagues = true;
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.swaps == 1 && game.party[1].name == "Doublade" && game.searched == QStringList{"Doublade&cp1497"},
              "the cup of the list of the leagues is not used: " + game.party[1].name + " (" + game.searched.join(" / ") + ") " + info.why);
    }
    {   //  The teams file is old: Doublade is gone.
        Cup game({toxtricity, weezing, oricorio}, {snover, vanillite, noctowl, lapras});
        game.teams = both;
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.swaps == 1 && game.party[1].name == "Lapras" && game.searched == QStringList({"Doublade&cp1497", "Lapras&cp1489"}),
              "the next one of the teams file is not taken: " + game.party[1].name + " (" + game.searched.join(" / ") + ") " + info.why);
    }
    for (const bool keeps : {false, true}){     //  No teams file: by CP; and once more when the league does not take that one.
        std::vector<Pokemon> list = recent;
        list[3].allowed = keeps ? false : true;
        Cup game({toxtricity, weezing, oricorio}, list);
        game.keeps = keeps;
        const double t0 = game.t;
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.party[1].name == (keeps ? "Lapras" : "Noctowl") && game.swaps == (keeps ? 2 : 1) && game.searched[0] == "cp1395-1496,cp1500" && game.t - t0 < 45,
              QString("the highest CP is not taken: %1 CP %2 (%3, %4 s) %5").arg(game.party[1].name).arg(game.party[1].cp).arg(game.searched.join(" / "))
              .arg(game.t - t0, 0, 'f', 0).arg(info.why));
    }
    {   //  Only weak ones: the best of them.
        Cup game({toxtricity, weezing, oricorio}, {snover, vanillite, Pokemon{"Delibird", 415}});
        const double t0 = game.t;
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.swaps == 1 && game.opened == 1 && game.party[1].name == "Vanillite" && game.t - t0 < 60,
              QString("of the weak ones the best is not taken: %1 (%2 s) %3").arg(game.party[1].name).arg(game.t - t0, 0, 'f', 0).arg(info.why));
    }
    {   //  Nothing can be typed: the best one that is in view.
        Cup game({toxtricity, weezing, oricorio}, {snover, lapras, vanillite, noctowl});
        game.types = false;
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.swaps == 1 && game.party[1].name == "Lapras", "without a keyboard the best in view is not taken: " + game.party[1].name + " " + info.why);
    }
    {   //  The party of that day may take part, so its Snover would stay for ever: changed, and the next run finds nothing to do.
        Cup game({toxtricity, snover, oricorio}, recent);
        game.teams = both;
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.swaps == 1 && game.party[1].name == "Doublade", "a weak Pokémon stays in the party: " + game.party[1].name + " " + info.why);
        const Flow::Info next = Flow::open_menu(game, true, true, false, yes);
        check(next.ok && game.opened == 1, "a party that is good is changed again");
    }
    {   //  Nothing better: it stays, and is looked at once in a run of battles.
        Cup game({toxtricity, snover, oricorio}, {snover, vanillite, Pokemon{"Toxtricity", 1453}});
        Flow::Swaps swaps;
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes, &swaps);
        const Flow::Info next = Flow::open_menu(game, true, true, false, yes, &swaps);
        check(info.ok && next.ok && game.opened == 1 && game.swaps == 0 && game.slot < 0 && game.party[1].name == "Snover" && !game.map,
              QString("a weak Pokémon with nothing better: opened %1 times, %2 changed, %3").arg(game.opened).arg(game.swaps).arg(info.why + next.why));
        Cup beginner({Pokemon{"Rattata", 210}, snover, Pokemon{"Pidgey", 190}}, {vanillite, snover});
        check(Flow::open_menu(beginner, true, true, false, yes).ok && beginner.opened == 1 && beginner.swaps == 0,
              QString("a party of only weak ones: opened %1 times, %2 changed").arg(beginner.opened).arg(beginner.swaps));
        Cup walk({toxtricity, snover, oricorio}, recent);
        check(Flow::open_menu(walk, true, true).ok && walk.opened == 0, "a weak Pokémon is changed on a walk that does not fight");
    }
    for (const QString& league : {QString("GREAT LEAGUE"), QString("ULTRA LEAGUE")}){   //  An open league: the party is the player's own.
        const bool great = league.startsWith("GREAT");
        Cup game({Pokemon{"Medicham", great ? 1490 : 2490}, Pokemon{"Sableye", 1180}, Pokemon{"Azumarill", great ? 1499 : 2499}},
                 {Pokemon{"Slaking", great ? 1500 : 2500}, noctowl});
        game.title = league;
        game.limit = great ? "1.500" : "2.500";
        check(Flow::open_menu(game, true, true, false, yes).ok && game.opened == 0 && game.party[1].name == "Sableye",
              "the player's own party of the " + league + " is changed: " + game.party[1].name);
        game.party[1] = Pokemon{"Sableye", 1180, false};
        check(Flow::open_menu(game, true, true, false, yes).ok && game.swaps == 1 && game.party[1].name != "Sableye", "a party that the " + league + " does not take stays");
    }
    {   //  A cup of which only the list of the leagues said so.
        Cup game({toxtricity, snover, oricorio}, recent);
        game.choose("Great League");
        game.title = "SAD GREAT LEAGUE EDITION";
        game.leagues = true;
        game.teams = both;
        check(Flow::open_menu(game, true, true, false, yes).ok && game.swaps == 1 && game.party[1].name == "Doublade", "a weak Pokémon stays in a cup of the list");
    }
    //  The strong ones may not take part: one other is tried, then Snover goes back and the battles are fought.
    for (const bool named : {true, false}){     //  (by its name and CP, or by its CP when the name was not read)
        Cup game({toxtricity, snover, oricorio},
                 {Pokemon{"Slaking", 1500, false}, Pokemon{"Machamp", 1490, false}, Pokemon{"Medicham", 1480, false}, vanillite, Pokemon{"Delibird", named ? 507 : 508}, snover});
        game.unread = named ? "" : "Snover";
        Flow::Swaps swaps;
        const double t0 = game.t;
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes, &swaps);
        const double took = game.t - t0;
        check(info.ok && game.swaps == 3 && game.party[1].name == "Snover" && took < 120,
              QString("a weak Pokémon does not go back: %1 CP %2, %3 changed, %4 s, %5").arg(game.party[1].name).arg(game.party[1].cp).arg(game.swaps)
              .arg(took, 0, 'f', 0).arg(info.why + game.told.filter("pale").join(" / ")));
        const Flow::Info next = Flow::open_menu(game, true, true, false, yes, &swaps);
        check(next.ok && game.opened == 3, QString("a weak Pokémon that went back is changed again: opened %1 times").arg(game.opened));
    }
    {   //  The second one may take part.
        Cup game({toxtricity, snover, oricorio}, {snover, Pokemon{"Slaking", 1500, false}, lapras});
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.swaps == 2 && game.party[1].name == "Lapras", "after a weak one no other one is tried: " + game.party[1].name + " " + info.why);
    }
    {   //  It was pale without a weak one, and nobody goes back; the weak one is gone: any other one.
        Cup game({toxtricity, snover, oricorio}, {Pokemon{"Slaking", 1500, false}, vanillite});
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.party[1].name == "Vanillite", "a weak one that is gone leaves no party: " + game.party[1].name + " " + info.why);
    }
    //  Toxtricity CP 1498 is read as 498: once with the others, or each time, but not alone.
    for (const bool always : {false, true}){
        Cup game({toxtricity, noctowl, oricorio}, {doublade, lapras});
        game.misread = {{1498, 498}};
        game.misreadings = always ? 1000 : 1;
        game.alone = always ? "CP 1498" : "";
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.opened == 0 && game.party[0].name == "Toxtricity" && !game.told.filter("it stays").isEmpty(),
              "a Pokémon is thrown out for a CP that was misread: " + game.party[0].name + " " + game.told.filter("battle: Pok").join(" / "));
    }
    //  Slow keys, and a teams file of which nothing is left.
    const std::vector<Pokemon> late{snover, vanillite, Pokemon{"Delibird", 415}, Pokemon{"Snorlax", 1461}, noctowl};
    for (const bool pale : {true, false}){
        Cup game({toxtricity, pale ? weezing : snover, oricorio}, late);
        game.teams = both;
        game.key = 1.2;
        const double t0 = game.t;
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.opened == 1 && game.slot < 0 && game.t - t0 < 85 && game.party[1].name == (pale ? "Noctowl" : "Snover"),
              QString("with slow keys: %1 (%2 s, %3) %4").arg(game.party[1].name).arg(game.t - t0, 0, 'f', 0).arg(game.searched.join(" / ")).arg(info.why));
    }
    {   //  The keyboard is still open after ENTER, so the first tap on the tile is lost.
        Cup game({toxtricity, weezing, oricorio}, recent);
        game.sticks = 1;
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.swaps == 1 && game.opened == 1 && game.party[1].name == "Noctowl" && !game.told.filter("once more").isEmpty(),
              QString("a tap that the keyboard took is not done again: %1, opened %2 times, %3").arg(game.party[1].name).arg(game.opened).arg(info.why));
    }
    {   //  A Pokémon that cannot be chosen: the next one; a weak one stays.
        Cup game({toxtricity, weezing, oricorio}, recent);
        game.refuses = noctowl.cp;
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.party[1].name == "Lapras" && game.opened == 2, "a Pokémon that the list refuses: " + game.party[1].name + " " + info.why);
        Cup weak({toxtricity, snover, oricorio}, {snover, noctowl});
        weak.refuses = noctowl.cp;
        const Flow::Info stays = Flow::open_menu(weak, true, true, false, yes);
        check(stays.ok && weak.opened == 1 && weak.slot < 0 && weak.party[1].name == "Snover", "a weak Pokémon when the list refuses a better one: " + stays.why);
    }
    {   //  Oricorio and Doublade are both CP 1497.
        Cup game({toxtricity, weezing, oricorio}, {snover, vanillite, doublade, oricorio});
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.party[1].name == "Doublade", "another Pokémon with the CP of one of the party is not taken: " + game.party[1].name + " " + info.why);
        Cup both_there({doublade, weezing, oricorio}, {oricorio, doublade, lapras});
        const Flow::Info two = Flow::open_menu(both_there, true, true, false, yes);
        check(two.ok && both_there.party[1].name == "Lapras" && both_there.swaps == 1, "two of the party with the same CP: " + both_there.party[1].name + " " + two.why);
    }
    {   //  A long search that is still in the field is taken out of it whole.
        Cup game({toxtricity, weezing, oricorio}, recent);
        game.keeps = true;
        Flow::Swaps swaps;
        for (int cp : {1400, 1410, 1420, 1430, 1440, 1450}){
            swaps.tried.emplace_back("Pidgey", cp);
        }
        check(Flow::open_menu(game, true, true, false, yes, &swaps).ok && game.searched[0].size() > 60, "the long search: " + game.searched.join(" / "));
        game.party[1] = weezing;
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes, &swaps);
        check(info.ok && game.searched.size() > 1 && game.searched[1].startsWith("cp1395-1399,") && game.searched[1].count("cp1395") == 1,
              "the search before it is still in the field: " + game.searched.join(" / "));
    }
    {   //  The walk alone, without a fight (the part "To the party screen"), changes nothing.
        Cup game({toxtricity, weezing, oricorio}, {noctowl});
        const Flow::Info info = Flow::open_menu(game, true, true);
        check(info.ok && game.swaps == 0 && game.slot < 0, "a party is changed on a walk that does not fight");
    }
    {   //  The party screen of another league than the one that was chosen: not fought in, so its party stays too.
        Cup game({toxtricity, weezing, oricorio}, {noctowl});
        game.choose("Ultra League");
        const Flow::Run run = Flow::battle_run(game, {}, 1);
        check(run.fought == 0 && game.swaps == 0 && game.used == 0 && game.map, "the party of a league that is not fought in is changed: " + game.told.join(" / "));
        Cup right({toxtricity, weezing, oricorio}, {noctowl});
        right.choose("Great League");
        (void)Flow::battle_run(right, Battle::load_team("(no file: the team of the program)"), 1);
        check(right.swaps == 1 && right.used > 0, "the party of the chosen league is not changed: " + right.told.join(" / "));
    }
    {   //  The leagues are asked for in the middle of a set: BACK does nothing on this screen, the door does.
        Cup game({toxtricity, noctowl, oricorio}, {});
        const double t0 = game.t;
        const Flow::Info info = Flow::open_menu(game, false, false, true);
        check(!info.ok && info.why.contains("a set of battles is going on") && game.map && game.t - t0 < 25,
              QString("the leagues are looked for on a party screen for %1 s: %2").arg(game.t - t0, 0, 'f', 0).arg(info.why));
    }
    {   //  USE THIS PARTY is green and does nothing: that was looked at for 240 seconds.
        Cup game({toxtricity, noctowl, oricorio}, {});
        const double t0 = game.t;
        const Flow::Run run = Flow::battle_run(game, Battle::load_team("(no file: the team of the program)"), 1);
        check(run.fought == 0 && game.used >= 3 && game.used < 20 && game.t - t0 < 240,
              QString("a party screen that stays is not given up (%1 taps, %2 s): %3").arg(game.used).arg(game.t - t0, 0, 'f', 0).arg(game.told.join(" / ")));
    }
    {   //  The tile opens something else.
        Cup game({toxtricity, weezing, oricorio}, {noctowl});
        game.opens = false;
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(!info.ok && info.why.contains("did not open") && game.kept.contains("g_battle_swap.png") && game.map, "a list that does not open is not told: " + info.why);
    }
    {
        Cup game({toxtricity, noctowl, oricorio}, {});
        const Flow::Info info = Flow::open_menu(game, true, true, false, yes);
        check(info.ok && game.swaps == 0 && game.kept.contains("g_battle_party.png"), "a party that may fight is changed");
        game.dim = true;                        //  (the way back from a game that dimmed itself)
        check(Flow::to_map(game, true) && !game.dim, "the way back to the map does not wake a dimmed game");
    }

    //  ---- the + and the pencil of the PARTY tab
    {
        Tab tab;
        const cv::Mat img = tab.picture();
        const std::vector<Tab::Spot> spots = tab.spots();
        const std::optional<Nav::Spot> plus = plus_spot(img, py(spots[0].y));
        check(plus.has_value() && std::abs(plus->first - px(0.907)) < 8 && std::abs(plus->second - py(spots[0].y)) < 8, "the + of a section is not found");
        check(!plus_spot(img, py(spots[1].y + 0.2)).has_value(), "a + is found where there is none");
        const std::optional<Nav::Spot> pencil = pencil_spot(img, py(spots[1].y));
        check(pencil.has_value() && std::abs(pencil->first - px(PENCIL_X)) < 12, QString("the pencil is not found (%1)").arg(pencil.has_value() ? pencil->first : -1));
        cv::Mat covered = img.clone();
        fill(covered, spots[1].y - 0.03, spots[1].y + 0.03, PENCIL_X - 0.02, PENCIL_X + 0.02, cv::Scalar(238, 235, 215));
        check(!pencil_spot(covered, py(spots[1].y)).has_value(), "the trash can is taken for the pencil");
        check(!plus_spot(cv::Mat(), 100).has_value() && !pencil_spot(cv::Mat(), 100).has_value(), "an empty picture has a + or a pencil");
    }

    //  ---- 'Set battle party name'
    {
        Tab tab;
        tab.dialog = "name";                    //  (without the keyboard)
        const cv::Mat img = tab.picture();
        const std::vector<Vision::Button> buttons = Vision::wide_buttons(img, 0.3);
        check(buttons.size() == 2 && buttons[0].color == "green" && buttons[0].y0 > 0.777 && buttons[0].x1 < 0.4 && buttons[1].color == "green",
              "the page behind the dialog has no green button lower than OK, as it had on 24 December");
        const NameDialog dialog = name_dialog(img, tab.lines());
        check(in(dialog.ok.first, dialog.ok.second, 0.510, 0.621, 0.115, 0.885), QString("OK is looked for at (%1, %2)").arg(dialog.ok.first).arg(dialog.ok.second));
        check(in(dialog.field.first, dialog.field.second, 0.38, 0.43, 0.126, 0.872), QString("the field is looked for at (%1, %2)").arg(dialog.field.first).arg(dialog.field.second));
        check(dialog.cancel.has_value() && in(dialog.cancel->first, dialog.cancel->second, 0.675, 0.707, 0.41, 0.59), "CANCEL is not found");
        //  The button itself is not seen: the words around it say where it is.
        const cv::Mat white(H, W, CV_8UC3, cv::Scalar(255, 255, 255));
        const NameDialog words = name_dialog(white, tab.lines());
        check(in(words.ok.first, words.ok.second, 0.55, 0.58, 0.4, 0.6), QString("without the green, OK is looked for at (%1, %2)").arg(words.ok.first).arg(words.ok.second));
        //  A phone of 1080 x 2340 (the words of 6 December), and with the keyboard over CANCEL.
        const cv::Mat narrow(2340, 1080, CV_8UC3, cv::Scalar(255, 255, 255));
        const auto at = [](const QString& what, int x, int y){ return Nav::Line{what, x, y, {Nav::Word{what, x, y}}}; };
        const Nav::Line title = at("SET BATTLE PARTY NAME", 540, 888);
        for (const Nav::Lines& lines : {Nav::Lines{title, at("CANCEL", 540, 1428)}, Nav::Lines{title}}){
            const NameDialog told = name_dialog(narrow, lines);
            check(std::abs(told.ok.second - 1259) <= 2 && std::abs(told.field.second - 1046) <= 2 && told.ok.first == 540 && told.cancel.has_value() == (lines.size() == 2),
                  QString("on a narrow phone OK is looked for at (%1, %2) and the field at (%3, %4)").arg(told.ok.first).arg(told.ok.second)
                      .arg(told.field.first).arg(told.field.second));
        }
    }

    //  ---- the cards of the PARTY tab: what was read of the two pictures of 27 December (1768 x 2208), where the slots are on them (418 to 657 wide, 1178 to
    //  1418 high under the card at 937), and those of a phone of 1080 x 2340.
    {
        const auto line = [](int y, std::vector<Nav::Word> words){
            QStringList all;
            for (Nav::Word& word : words){
                word.y = y;
                all << word.text;
            }
            return Nav::Line{all.join(' '), words[0].x, y, words};
        };
        const Nav::Line select = line(1898, {{"SELECT", 437, 0}, {"YOUR", 617, 0}, {"POKEMON!", 849, 0}});
        const Nav::Lines two{line(714, {{"GREAT", 780, 0}, {"LEAGUE", 972, 0}}), line(936, {{"ALPLAYSALL", 882, 0}, {"7", 1216, 0}}),
            line(1084, {{"SELECT", 437, 0}, {"YOUR", 617, 0}, {"POKEMON!", 849, 0}}), line(1750, {{"ALPLAYSALL", 882, 0}, {"7", 1216, 0}, {"UI", 1564, 0}}), select};
        const Nav::Lines below{line(713, {{"GREAT", 780, 0}, {"LEAGUE", 972, 0}}), line(935, {{"NEW", 819, 0}, {"PARTY", 945, 0}, {"UI", 1564, 0}}),
            line(1134, {{"CE", 448, 0}, {"1498", 577, 0}, {"CP", 794, 0}, {"1468", 925, 0}, {"CP", 1138, 0}, {"1497", 1267, 0}}), line(1202, {{"+", 1132, 0}}),
            line(1465, {{"TOXTRICITY", 538, 0}, {"TOGEDEMARU", 882, 0}, {"ORICORIO", 1228, 0}}), line(1750, {{"ALPLAYSALL", 882, 0}, {"UI", 1564, 0}}), select};
        const std::vector<Nav::PartyCard> both_own = Nav::party_cards(two, 714, 2097, 2208, 1768);
        check(both_own.size() == 2 && both_own[0].y == 936 && both_own[1].y == 1750 && Nav::is_own_party(both_own[0].name) && Nav::is_own_party(both_own[1].name)
              && both_own[0].cps.empty() && both_own[1].cps.empty(), QString("two empty parties of ours: %1 are read").arg(both_own.size()));
        const std::vector<Nav::PartyCard> own_below = Nav::party_cards(below, 713, 2097, 2208, 1768);
        check(own_below.size() == 2 && own_below[0].name == "NEW PARTY" && own_below[0].cps == std::vector<int>({1498, 1468, 1497}) && Nav::is_own_party(own_below[1].name),
              QString("our empty party under another one: %1 are read").arg(own_below.size()));
        //  (the trash can as a number; and an empty party with a name that the player chose)
        const Nav::Lines odd{line(936, {{"ALPLAYSALL", 882, 0}, {"11", 1564, 0}}), line(1750, {{"MY", 820, 0}, {"TEAM", 940, 0}, {"UNG", 1564, 0}}), select};
        const std::vector<Nav::PartyCard> cards = Nav::party_cards(odd, 713, 2097, 2208, 1768);
        check(cards.size() == 2 && Nav::is_own_party(cards[0].name) && cards[1].name == "MY TEAM" && cards[1].cps.empty(), "the signs of a card are taken for its name");

        const std::vector<Nav::Spot> wide = Nav::slot_spots(937, 1768, 2208);
        const std::vector<Nav::Spot> narrow = Nav::slot_spots(1058 - 212, 1080, 2340);
        for (int i = 0; i < 3; i++){
            const Nav::Spot& at = wide[(size_t)i];
            const Nav::Spot& on = narrow[(size_t)i];
            check(std::abs(at.first - (537 + 345 * i)) < 40 && std::abs(at.second - 1298) < 40, QString("slot %1 of an unfolded phone is tapped at (%2, %3)").arg(i + 1).arg(at.first).arg(at.second));
            check(std::abs(on.first - (238 + 300 * i)) < 10 && std::abs(on.second - 1162) < 10, QString("slot %1 of a narrow phone is tapped at (%2, %3)").arg(i + 1).arg(on.first).arg(on.second));
        }
    }

    //  ---- a party for each league
    const QJsonObject teams{
        {"leagues", QJsonArray{QJsonObject{{"title", "Master League"}}, QJsonObject{{"title", "Holiday Cup: Great League Edition"}}}},
        {"teams", QJsonObject{
            {"Master League", QJsonObject{{"team", QJsonArray{member("Dialga", 4100, 4600), member("Zacian", 4000, 4329), member("Lugia", 3900, 3900)}}}},
            {"Holiday Cup: Great League Edition", QJsonObject{{"team", QJsonArray{member("Lapras", 1489, 1489), member("Noctowl", 1497, 1500), member("Lanturn", 1494, 1499)}}}},
        }},
    };
    auto holds = [](const Tab& tab, size_t section, const QStringList& names){
        int own = 0;
        bool right = false;
        for (const Tab::Card& card : tab.sections[section].cards){
            QStringList has;
            for (const Pokemon& p : card.party){
                has << p.name;
            }
            own += card.name == Nav::PARTY_NAME ? 1 : 0;
            right = right || (card.name == Nav::PARTY_NAME && has == names);
        }
        return own == 1 && right;
    };
    const QStringList great{"Lapras", "Noctowl", "Lanturn"};
    const QStringList master{"Dialga", "Zacian", "Lugia"};
    struct Way{
        const char* what;
        bool asks_name;
        bool keyboard_first;
        bool enter_closes;
        bool enter_hides;
        double roll;
    };
    for (const Way& way : {
        Way{"as on 23 December", true, true, true, false, 1.7}, Way{"with the OK of the keyboard", true, true, false, false, 1.7},
        Way{"as on 24 December", true, true, false, true, 1.7}, Way{"with the green OK", true, false, false, false, 1.7},
        Way{"with an empty card first", false, false, true, false, 1.7}, Way{"with short swipes", true, true, true, false, 1.0},
        Way{"with swipes that roll on", true, true, true, false, 2.6},
    }){
        Tab tab;
        tab.map = true;
        tab.asks_name = way.asks_name;
        tab.keyboard_first = way.keyboard_first;
        tab.enter_closes = way.enter_closes;
        tab.enter_hides = way.enter_hides;
        tab.roll = way.roll;
        const int made = Teams::make_battle_parties(tab, teams);
        const bool good = made == 2 && holds(tab, 0, great) && holds(tab, 2, master) && tab.trash == 0 && tab.wrong_plus == 0 && tab.map
            && tab.sections[1].cards.size() == 2 && tab.sections[3].cards.empty() && tab.sections[0].cards.size() == 2 && tab.sections[2].cards.size() == 2;
        check(good, QString("the parties of two leagues are not made %1 (%2 made, %3 wrong +, %4 x trash): %5").arg(QLatin1String(way.what)).arg(made).arg(tab.wrong_plus)
            .arg(tab.trash).arg(tab.told.join(" / ")));
        //  Once more: both are there already.
        const int again = Teams::make_battle_parties(tab, teams);
        check(again == 2 && tab.sections[0].cards.size() == 2 && tab.sections[2].cards.size() == 2, QString("the parties are made twice %1").arg(QLatin1String(way.what)));
    }
    {   //  The section of the first league is not on the page: the second one is made in its own section, not where that stood before the scrolling.
        Tab tab;
        tab.map = true;
        tab.sections.erase(tab.sections.begin() + 2);
        const int made = Teams::make_battle_parties(tab, teams);
        check(made == 1 && holds(tab, 0, great) && tab.wrong_plus == 0, "without MASTER LEAGUE the other party is not made in its own section: " + tab.told.join(" / "));
    }
    {   //  A Pokémon of the first team is not seen in the list: the second party is made all the same.
        Tab tab;
        tab.map = true;
        tab.blind = "Lugia";
        const int made = Teams::make_battle_parties(tab, teams);
        check(made == 1 && holds(tab, 0, great) && tab.wrong_plus == 0, "after a party that could not be filled the next one is not made: " + tab.told.join(" / "));
    }
    {   //  OK of the first name does nothing: CANCEL, and the second party is made from the same page.
        Tab tab;
        tab.map = true;
        tab.enter_closes = false;
        tab.enter_hides = true;
        tab.ok_fails = 2;
        const int made = Teams::make_battle_parties(tab, teams);
        check(made == 1 && holds(tab, 0, great) && tab.sections[2].cards.size() == 1 && tab.wrong_plus == 0 && tab.opened == 1 && tab.map
              && tab.kept.contains("g_party_name_ok.png") && !tab.told.filter("LEAGUE: OK does not close").isEmpty(),
              QString("after a name that is not taken the next party is not made from the same page (%1 made, %2 x opened): %3").arg(made).arg(tab.opened).arg(tab.told.join(" / ")));
    }
    {   //  DONE of the first party does nothing: no swipes over the list, and the second party is made all the same.
        Tab tab;
        tab.map = true;
        tab.done_fails = 1;
        const int made = Teams::make_battle_parties(tab, teams);
        check(made == 1 && holds(tab, 0, great) && tab.wrong_plus == 0 && tab.map && !tab.told.filter("is not there after DONE").isEmpty(),
              "after a DONE that does nothing the next party is not made: " + tab.told.join(" / "));
    }
    //  27 December: an empty party of ours was not seen under another one, and every run made one more.  The first of them is filled now, wherever it
    //  stands, and the player's own stay as they are.
    const Tab::Card players{"New Party", {{"Toxtricity", 1498}, {"Togedemaru", 1468}, {"Oricorio", 1497}}};
    const Tab::Card own_empty{Nav::PARTY_NAME, {}};
    const auto names = [](const Tab::Card& card){
        QStringList has;
        for (const Pokemon& p : card.party){
            has << p.name;
        }
        return has;
    };
    for (const std::vector<Tab::Card>& there : {
        std::vector<Tab::Card>{players, own_empty}, std::vector<Tab::Card>{own_empty, own_empty, own_empty}, std::vector<Tab::Card>{players, own_empty, own_empty, own_empty},
        std::vector<Tab::Card>{players, players, Tab::Card{"Second", {}}, Tab::Card{"New Party", {}}, players, players, own_empty},
    }){
        for (const double roll : {1.0, 1.7}){
            Tab tab;
            tab.map = true;
            tab.roll = roll;
            tab.sections[0].cards = there;
            const int made = Teams::make_battle_parties(tab, teams);
            const std::vector<Tab::Card>& now = tab.sections[0].cards;
            bool good = made == 2 && now.size() == there.size() && holds(tab, 2, master) && tab.trash == 0 && tab.map;
            bool filled = false;
            for (size_t i = 0; good && i < there.size(); i++){
                const bool first = there[i].name == Nav::PARTY_NAME && !filled;
                filled = filled || first;
                good = now[i].name == there[i].name && names(now[i]) == (first ? great : names(there[i]));
            }
            check(good, QString("our empty party is not filled among %1 (roll %2, %3 made, %4 cards now): %5").arg(there.size()).arg(roll).arg(made).arg(now.size()).arg(tab.told.join(" / ")));
        }
    }
    {   //  Long sections, as they are on the phone now (seven empty ones of ours) and longer: the card that was filled has no name of a section near it.
        const std::vector<Tab::Card> seven{players, own_empty, own_empty, own_empty, own_empty, own_empty, own_empty, own_empty};
        const std::vector<Tab::Card> last{players, players, players, players, players, own_empty};
        for (const std::vector<Tab::Card>& there : {seven, last}){
            for (const double roll : {1.0, 1.7, 2.1}){
                Tab tab;
                tab.map = true;
                tab.roll = roll;
                tab.sections[0].cards = there;
                tab.sections[2].cards = {players, players, own_empty};
                const int made = Teams::make_battle_parties(tab, teams);
                const std::vector<Tab::Card>& all = tab.sections[0].cards;
                check(made == 2 && all.size() == there.size() && names(all[there.size() == 8 ? 1 : 5]) == great && names(tab.sections[2].cards[2]) == master && tab.trash == 0,
                      QString("two long sections, %1 cards and 3, roll %2: %3 made: %4").arg(there.size()).arg(roll).arg(made).arg(tab.told.join(" / ")));
            }
        }
    }
    {   //  No party of ours: a new one, and an empty one of the player stays empty.
        Tab tab;
        tab.map = true;
        tab.sections[0].cards = {Tab::Card{"New Party", {}}, players, players};
        const int made = Teams::make_battle_parties(tab, teams);
        check(made == 2 && tab.sections[0].cards.size() == 4 && tab.sections[0].cards[0].party.empty() && holds(tab, 0, great) && holds(tab, 2, master),
              QString("the new party is not made next to an empty one of the player (%1 made): %2").arg(made).arg(tab.told.join(" / ")));
        //  ... also when the game makes a card without asking for a name: it cannot be told from the other one.
        Tab old;
        old.map = true;
        old.asks_name = false;
        old.sections[0].cards = {Tab::Card{"New Party", {}}};
        const int others = Teams::make_battle_parties(old, teams);
        check(others == 1 && old.sections[0].cards[0].party.empty() && old.sections[0].cards[0].name == "New Party" && holds(old, 2, master),
              QString("an empty party of the player is filled (%1 made): %2").arg(others).arg(old.told.join(" / ")));
    }
    {   //  The end of a section is not seen: there can be a party of ours further on, so no new one.
        Tab tab;
        tab.map = true;
        tab.sections.resize(3);
        const int made = Teams::make_battle_parties(tab, teams);
        check(made == 1 && holds(tab, 0, great) && tab.sections[2].cards.size() == 1 && !tab.told.filter("the end of the section is not found").isEmpty(),
              QString("a new party is made without a look at the whole section (%1 made): %2").arg(made).arg(tab.told.join(" / ")));
    }
    //  28 December 2026: the party of the Master League failed 14 times in a row on the same Pokémon, which was not there.  Now the teams are made again
    //  without it, and the party gets the new team in the same run.
    const QJsonArray leagues{QJsonObject{{"title", "Master League"}}, QJsonObject{{"title", "Holiday Cup: Great League Edition"}}};
    const QJsonArray small{scanned("Lapras", 1489), scanned("Noctowl", 1497), scanned("Lanturn", 1494)};
    const auto collected = [&](QJsonArray mons){
        for (const QJsonValue& v : small){
            mons.append(v);
        }
        return QJsonObject{{"leagues", leagues}, {"mons", mons}};
    };
    const auto start = [&](Tab& tab, const QJsonArray& big, const QStringList& not_there){
        tab.map = true;
        tab.collection = collected(big);
        tab.make_teams(tab.collection);
        tab.remade = 0;
        tab.owns.clear();
        for (const QJsonValue& v : tab.collection.value("mons").toArray()){
            const QJsonObject m = v.toObject();
            if (!not_there.contains(m.value("name").toString())){
                tab.owns.push_back(Pokemon{m.value("name").toString(), m.value("cp").toInt()});
            }
        }
    };
    const auto gone_ones = [](const Tab& tab){
        QStringList out;
        for (const QJsonValue& v : tab.collection.value("mons").toArray()){
            if (Collection::is_gone(v.toObject())){
                out << v.toObject().value("name").toString();
            }
        }
        return out;
    };
    //  The cards of the player are as they were, and there is no more than one of ours in a section.
    const auto untouched = [&](const Tab& tab){
        const Tab fresh;
        bool good = tab.trash == 0 && tab.wrong_plus == 0 && tab.map && tab.opened >= 1;
        for (size_t s = 0; s < fresh.sections.size(); s++){
            const std::vector<Tab::Card>& before = fresh.sections[s].cards;
            const std::vector<Tab::Card>& after = tab.sections[s].cards;
            good = good && after.size() <= before.size() + 1;
            for (size_t i = 0; good && i < before.size(); i++){
                good = after[i].name == before[i].name && names(after[i]) == names(before[i]);
            }
        }
        return good;
    };
    const QJsonArray big{scanned("Dialga", 4100), scanned("Zacian", 4000), scanned("Lugia", 3900), scanned("Groudon", 3800), scanned("Kyogre", 3700)};
    for (const bool asks_name : {true, false}){
        for (const bool counts : {true, false}){            //  (else it is the empty place of the first tile that says so)
            for (const QStringList& gone : {QStringList{"Dialga"}, QStringList{"Zacian"}, QStringList{"Lugia"}, QStringList{"Dialga", "Groudon"}}){
                Tab tab;
                start(tab, big, gone);
                tab.asks_name = asks_name;
                tab.counts = counts;
                QStringList team;
                for (const QJsonValue& v : big){
                    const QString name = v.toObject().value("name").toString();
                    if (!gone.contains(name) && team.size() < 3){
                        team << name;
                    }
                }
                const int made = Teams::make_battle_parties(tab, tab.load_teams());
                const bool good = made == 2 && holds(tab, 0, great) && holds(tab, 2, team) && untouched(tab) && gone_ones(tab) == gone && tab.remade == gone.size()
                    && tab.battle_teams == tab.remade && tab.told.filter(" is replaced by ").size() == gone.size() && !Teams::parties_due(tab);
                check(good, QString("%1 is not there any more (name asked: %2, number read: %3): %4 made, gone: %5: %6").arg(gone.join("+")).arg(asks_name).arg(counts)
                    .arg(made).arg(gone_ones(tab).join("+"), tab.told.join(" / ")));
                check(!tab.told.filter(QString("MASTER LEAGUE: %1 CP %2 is replaced by Groudon CP 3800, the team is now ").arg(gone[0])
                    .arg(gone[0] == "Dialga" ? 4100 : gone[0] == "Zacian" ? 4000 : 3900)).isEmpty(), "the log does not say what is replaced by what: " + tab.told.join(" / "));
            }
        }
    }
    {   //  Not three left: no party, and it is not asked for again.
        Tab tab;
        start(tab, {big[0], big[1], big[2]}, {"Zacian"});
        const int made = Teams::make_battle_parties(tab, tab.load_teams());
        check(made == 1 && holds(tab, 0, great) && untouched(tab) && gone_ones(tab) == QStringList{"Zacian"} && !Teams::parties_due(tab)
              && !tab.told.filter("MASTER LEAGUE: there are not three").isEmpty(), "two Pokémon are left: " + tab.told.join(" / "));
    }
    {   //  A whole box that is gone: a few of them in one run, the others on the next one.
        Tab tab;
        QJsonArray many = big;
        for (int i = 0; i < 4; i++){
            many.append(scanned(QStringList{"Mewtwo", "Garchomp", "Dragonite", "Metagross"}[i], 3600 - 100 * i));
        }
        start(tab, many, {"Dialga", "Zacian", "Lugia", "Groudon", "Kyogre", "Mewtwo"});
        const int made = Teams::make_battle_parties(tab, tab.load_teams());
        check(made == 1 && holds(tab, 0, great) && untouched(tab) && gone_ones(tab).size() == Teams::PARTY_REPLACED + 1 && Teams::parties_due(tab)
              && !tab.told.filter("the rest on the next run").isEmpty(), "a party is replaced without an end: " + tab.told.join(" / "));
        const int rest = Teams::make_battle_parties(tab, tab.load_teams());
        check(rest == 2 && holds(tab, 2, {"Garchomp", "Dragonite", "Metagross"}) && untouched(tab) && !Teams::parties_due(tab), "the next run does not go on: " + tab.told.join(" / "));
    }
    //  A digit that is not typed, or a tile that is not read: the Pokémon is there, and nothing is remembered.
    for (const int typos : {1, 2}){
        Tab tab;
        start(tab, big, {});
        tab.typos = typos;
        const int made = Teams::make_battle_parties(tab, tab.load_teams());
        check(made == (typos == 1 ? 2 : 1) && holds(tab, 0, great) && holds(tab, 2, master) == (typos == 1) && untouched(tab) && gone_ones(tab).isEmpty() && tab.remade == 0
              && !tab.told.filter("searching once more").isEmpty() && Teams::parties_due(tab) == (typos == 2),
              QString("a search that loses a digit %1 times (%2 made): %3").arg(typos).arg(made).arg(tab.told.join(" / ")));
    }
    {   //  The keyboard comes late: what was typed for the first Pokémon stays in front of the second one, and that shows none.
        Tab tab;
        start(tab, big, {});
        tab.late_keys = 1;
        const int made = Teams::make_battle_parties(tab, tab.load_teams());
        check(made == 2 && holds(tab, 0, great) && holds(tab, 2, master) && untouched(tab) && gone_ones(tab).isEmpty() && tab.remade == 0,
              "a search behind the last one is taken for a Pokémon that is gone: " + gone_ones(tab).join("+") + ": " + tab.told.join(" / "));
    }
    {   //  A name with a sign that the phone cannot type (the ' of Farfetch'd): it is there all the same.
        Tab tab;
        start(tab, {big[0], scanned("Sirfetch'd", 4050), big[1], big[2]}, {});
        const int made = Teams::make_battle_parties(tab, tab.load_teams());
        check(made == 2 && holds(tab, 2, {"Dialga", "Sirfetch'd", "Zacian"}) && untouched(tab) && gone_ones(tab).isEmpty(),
              "a name that cannot be typed is taken for a Pokémon that is gone: " + gone_ones(tab).join("+") + ": " + tab.told.join(" / "));
    }
    for (const char* when : {"cancel", "plus"}){        //  The party of the player is still called New Party, and its CPs are not read when the empty one is looked for.
        Tab tab;
        start(tab, big, {"Dialga"});
        tab.asks_name = false;
        tab.blinks = when;
        const int made = Teams::make_battle_parties(tab, tab.load_teams());
        check(made == 2 && holds(tab, 2, {"Zacian", "Lugia", "Groudon"}) && untouched(tab), QString("a party of the player is filled after %1: %2").arg(when, tab.told.join(" / ")));
    }
    {   //  The empty one of the last try is not seen to be empty: it is left alone, and no second one is made.
        Tab tab;
        start(tab, big, {"Dialga"});
        tab.asks_name = false;
        tab.says_empty = false;
        const int made = Teams::make_battle_parties(tab, tab.load_teams());
        check(made == 1 && holds(tab, 0, great) && untouched(tab) && !tab.told.filter("the empty party of the last try is not found").isEmpty(),
              "an empty party that is not found: " + tab.told.join(" / "));
    }
    for (const std::pair<int, double>& when : {std::pair(0, 1.0), std::pair(1, 1.7), std::pair(2, 2.0), std::pair(4, 1.7)}){
        Tab tab;                                    //  The list closes by itself: where its search field was is a slot of a party of the player.
        start(tab, big, {});
        tab.searches = when.first;
        tab.roll = when.second;
        const int made = Teams::make_battle_parties(tab, tab.load_teams());
        check(made == 1 && tab.strangers == 0 && untouched(tab) && gone_ones(tab).isEmpty(), QString("a list that closes after %1 searches: %2 made, the list opened %3 times for a party of the player: %4")
            .arg(when.first).arg(made).arg(tab.strangers).arg(tab.told.join(" / ")));
    }
    for (const bool counts : {true, false}){
        Tab tab;
        start(tab, big, {});
        tab.blind = "Zacian";
        tab.counts = counts;
        const int made = Teams::make_battle_parties(tab, tab.load_teams());
        check(made == 1 && holds(tab, 0, great) && untouched(tab) && gone_ones(tab).isEmpty() && tab.remade == 0 && Teams::parties_due(tab)
              && !tab.told.filter("Zacian CP 4000 is not in the list").isEmpty() && tab.kept.contains("g_party_search.png"),
              QString("a tile that is not read is taken for a Pokémon that is gone (number read: %1): %2").arg(counts).arg(tab.told.join(" / ")));
    }
    //  28 December 2026, 19:09, and the day after: Metagross CP 3536 is in the list, but pale, after it lost all its HP.  The party gets the next one in the
    //  same run, and the pale one is tried again a day later.
    const auto away_ones = [](const Tab& tab){
        QStringList out;
        for (const QJsonValue& v : tab.collection.value("mons").toArray()){
            if (Collection::is_away(v.toObject())){
                out << v.toObject().value("name").toString();
            }
        }
        return out;
    };
    for (const bool reads : {false, true}){
        for (const QStringList& pale : {QStringList{"Dialga"}, QStringList{"Zacian"}, QStringList{"Lugia"}, QStringList{"Dialga", "Groudon"}}){
            Tab tab;
            start(tab, big, {});
            tab.pale = pale;
            tab.reads_pale = reads;
            QStringList team;
            for (const QJsonValue& v : big){
                const QString name = v.toObject().value("name").toString();
                if (!pale.contains(name) && team.size() < 3){
                    team << name;
                }
            }
            const int made = Teams::make_battle_parties(tab, tab.load_teams());
            check(made == 2 && holds(tab, 0, great) && holds(tab, 2, team) && untouched(tab) && gone_ones(tab).isEmpty() && away_ones(tab) == pale && tab.remade == pale.size()
                  && tab.told.filter(" is pale in the list").size() == pale.size() && tab.told.filter(" is replaced by ").size() == pale.size()
                  && tab.told.filter("searching once more").isEmpty() && !Teams::parties_due(tab),
                  QString("%1 is pale (CP read: %2): %3 made, away: %4: %5").arg(pale.join("+")).arg(reads).arg(made).arg(away_ones(tab).join("+"), tab.told.join(" / ")));
            //  Hours later it is still left out; a day later it is tried again, and it has its HP back or not.
            tab.now = "2026-12-24 08:00";
            check(!Teams::renew_teams(tab) && !Teams::parties_due(tab) && away_ones(tab) == pale, "a pale one is tried again too soon: " + tab.told.join(" / "));
            for (const bool back : {false, true}){
                Tab later = tab;
                later.map = true;
                later.now = "2026-12-24 13:50";
                later.told.clear();
                if (back){
                    later.pale.clear();
                }
                check(Teams::renew_teams(later) && away_ones(later).isEmpty() && Teams::parties_due(later) && !later.told.filter("could not fight, and is tried again").isEmpty(),
                      "a pale one is not tried again a day later: " + later.told.join(" / "));
                const int again = Teams::make_battle_parties(later, later.load_teams());
                check(again == 2 && holds(later, 2, back ? QStringList{"Dialga", "Zacian", "Lugia"} : team) && untouched(later) && away_ones(later) == (back ? QStringList() : pale)
                      && !Teams::parties_due(later), QString("%1 a day later (back: %2), %3 made: %4").arg(pale.join("+")).arg(back).arg(again).arg(later.told.join(" / ")));
            }
        }
    }
    {   //  More of them than a run replaces: a run a day.  The party is there after a few days at most, and from then on every day.
        const QJsonArray many{big[0], big[1], big[2], big[3], big[4], scanned("Rayquaza", 3600), scanned("Palkia", 3500), scanned("Reshiram", 3400), scanned("Zekrom", 3300)};
        for (const auto& [weak, by] : {std::pair<int, int>{3, 1}, {4, 2}, {6, 3}}){
            Tab tab;
            start(tab, many, {});
            QStringList team;
            for (qsizetype i = 0; i < many.size(); i++){
                const QString name = many[i].toObject().value("name").toString();
                if (i < weak){
                    tab.pale << name;
                }else if (team.size() < 3){
                    team << name;
                }
            }
            QStringList days;
            bool good = true;
            for (int day = 1; day <= 4; day++){
                tab.now = QString("2026-12-%1 13:55").arg(22 + day);
                tab.map = true;
                tab.told.clear();
                Teams::renew_teams(tab);
                if (Teams::parties_due(tab)){
                    Teams::make_battle_parties(tab, tab.load_teams());
                }
                const bool full = holds(tab, 2, team) && !Teams::parties_due(tab);
                days << QString("%1 (%2)").arg(full ? "yes" : "no").arg(away_ones(tab).join("+"));
                good = good && untouched(tab) && holds(tab, 0, great) && (full || day < by);
            }
            check(good, QString("%1 pale ones, a run a day, is the party there: %2").arg(weak).arg(days.join(", ")));
            tab.pale.clear();                           //  All of them have their HP back: the best three are in it again.
            for (int day = 1; day <= 1 + (weak - 1) / (int)Teams::AWAY_AGAIN; day++){
                tab.now = QString("2027-01-%1 13:55").arg(day, 2, 10, QChar('0'));
                tab.map = true;
                Teams::renew_teams(tab);
                if (Teams::parties_due(tab)){
                    Teams::make_battle_parties(tab, tab.load_teams());
                }
            }
            check(holds(tab, 2, {"Dialga", "Zacian", "Lugia"}) && away_ones(tab).isEmpty() && untouched(tab), QString("%1 that have their HP back, away: %2").arg(weak).arg(away_ones(tab).join("+")));
        }
    }
    {   //  Which marks come off: those that are there the longest, two at most in that time.
        const auto away = [](const QString& name, const QString& since){
            QJsonObject m = scanned(name, 3000);
            m["away"] = since;
            return m;
        };
        QJsonObject c{{"mons", QJsonArray{away("Dialga", "2026-12-23 09:30"), away("Zacian", "2026-12-22 09:30"), away("Lugia", "2026-12-23 09:29"), scanned("Groudon", 3800),
            away("Kyogre", "2026-12-23 20:00")}}};
        QStringList back;
        for (const char* now : {"2026-12-23 20:00", "2026-12-24 09:30", "2026-12-24 16:00", "2026-12-25 11:59", "2026-12-25 12:00", "2026-12-26 12:00"}){
            back << Teams::away_again(c, now);
        }
        check(back == QStringList{"Zacian CP 3000", "", "Lugia CP 3000, Dialga CP 3000", "", "Kyogre CP 3000", ""}, "the marks that come off: " + back.join(" / "));
        QJsonObject nonsense{{"mons", QJsonArray{away("Dialga", "yesterday"), away("Zacian", "2027-12-22 09:30")}}};
        check(Teams::away_again(nonsense, "2026-12-23 20:00") == "Dialga CP 3000, Zacian CP 3000", "a mark with a time that says nothing stays for good");
        QJsonObject behind{{"mons", QJsonArray{away("Dialga", "2026-12-22 09:30"), away("Zacian", "2026-12-22 09:30"), away("Lugia", "2027-12-22 09:30")}}};
        check(Teams::away_again(behind, "2026-12-23 20:00") == "Lugia CP 3000, Dialga CP 3000", "a mark with a time that is still to come waits behind the others");
    }
    for (const bool reads : {false, true}){             //  Without three others that can fight there is no party, and it is not asked for on every run.
        Tab tab;
        start(tab, {big[0], big[1], big[2]}, {});
        tab.pale = QStringList{"Zacian"};
        tab.reads_pale = reads;
        const int made = Teams::make_battle_parties(tab, tab.load_teams());
        check(made == 1 && holds(tab, 0, great) && untouched(tab) && away_ones(tab) == QStringList{"Zacian"} && !Teams::parties_due(tab)
              && tab.told.filter("there are not three Pokémon left").size() == 1 && tab.told.filter("the same as before").isEmpty(),
              "a pale one of the only three: " + tab.told.join(" / "));
        tab.told.clear();                               //  Asked for by hand it says why there is none.
        tab.map = true;
        check(Teams::make_battle_parties(tab, tab.load_teams()) == 1 && tab.told.filter("party: MASTER LEAGUE: fewer than three Pokémon can fight there now").size() == 1 && untouched(tab),
              "the league without three that can fight is not named: " + tab.told.join(" / "));
    }
    for (const bool reads : {false, true}){             //  The list closes by itself while the pale tile is looked at a second time.
        for (const bool stays : {false, true}){
            for (const double closes : {3.0, 3.5, 4.0, 4.5}){
                Tab tab;
                start(tab, big, {});
                tab.reads_pale = reads;
                tab.roll = 1.0;                         //  (with it a slot of a party of the player is where the search field was)
                tab.closes = closes;
                tab.fades = stays ? 100 : 3;
                Teams::make_battle_parties(tab, tab.load_teams());
                check(tab.strangers == 0 && untouched(tab), QString("a pale list (CP read: %1, it stays: %2) that closes after %3 s: a party of the player was opened %4 times: %5")
                    .arg(reads).arg(stays).arg(closes).arg(tab.strangers).arg(tab.told.join(" / ")));
            }
        }
    }
    for (const bool reads : {false, true}){             //  A list that is still coming in is pale for a moment.
        Tab tab;
        start(tab, big, {});
        tab.fades = 4;
        tab.reads_pale = reads;
        const int made = Teams::make_battle_parties(tab, tab.load_teams());
        check(made == 2 && holds(tab, 0, great) && holds(tab, 2, master) && untouched(tab) && away_ones(tab).isEmpty() && gone_ones(tab).isEmpty() && tab.remade == 0,
              QString("a list that is still pale (CP read: %1): %2").arg(reads).arg(tab.told.join(" / ")));
    }
    {   //  Which tiles are pale, also on a screen that is dimmed.
        Pokemon away{"Metagross", 3536};
        away.pale = true;
        const Pokemon other{"Machamp", 3088};
        const Nav::Lines read{line_of({{"TAGS", 0.27}, {"POKEMON", 0.73}}, 0.06), line_of({{"Q", 0.68}, {"(1)", 0.727}}, 0.103), line_of({{"METAGROSS&CP3536", 0.5}}, FOLD_FIELD)};
        const auto alone = [&](const cv::Mat& list, const Nav::Lines& lines){ return pale_alone(list, {lines}, "Metagross", 3536, py(FOLD_FIELD)); };
        for (const double light : {1.0, 0.5}){
            const auto screen = [&](const std::vector<Pokemon>& shown){
                cv::Mat out;
                fold_picture(shown, "Metagross&cp3536").convertTo(out, -1, light);
                return out;
            };
            const cv::Mat pale_row = screen({away, other, away});
            const std::vector<Tile> tiles = picker_tiles(fold_lines({away, other, away}, ""), W, H);
            check(tiles.size() == 3 && is_pale(pale_row, tiles[0].at) && !is_pale(pale_row, tiles[1].at) && is_pale(pale_row, tiles[2].at), QString("which tile is pale is not seen at light %1").arg(light));
            check(alone(screen({away}), read) && !alone(screen({other}), read) && !alone(screen({}), read), QString("a pale one alone is not seen at light %1").arg(light));
        }
        const cv::Mat list = fold_picture({away}, "Metagross&cp3536");
        Nav::Lines two = read;
        two[1] = line_of({{"Q", 0.68}, {"(2)", 0.727}}, 0.103);
        Nav::Lines typed = read;
        typed[2] = line_of({{"METAGROSS&CP353", 0.5}}, FOLD_FIELD);
        check(!alone(list, two) && !alone(list, typed) && !alone(list, {read[0], read[2]}) && !alone(cv::Mat(), read) && !is_pale(cv::Mat(), {300, 1200}),
              "a tile is pale without a search that shows this one alone");
    }
    {   //  The teams that are on the phone: Palkia CP 4654 of 7 December has 124 HP, so its CP was misread.  They are made again without a scan, once.
        Tab tab;
        start(tab, {big[0], scanned("Palkia", 4654, "name, HP does not fit"), big[1], big[2]}, {"Palkia"});
        const QJsonObject good = tab.teams;
        QJsonObject wrong = good;
        QJsonObject fight = wrong.value("ready").toObject();
        const QJsonObject palkia{{"mon", tab.collection.value("mons").toArray()[1]}, {"eval", QJsonObject{{"cp", 4654}, {"evolve", false}}}};
        fight["Master League"] = QJsonObject{{"team", QJsonArray{member("Dialga", 4100, 4100), member("Zacian", 4000, 4000), palkia}}};
        wrong["ready"] = fight;
        tab.teams = wrong;
        check(!Teams::teams_outdated(tab.teams, tab.collection).isEmpty() && Teams::renew_teams(tab) && tab.remade == 1 && tab.battle_teams == 1 && tab.teams == good
              && !tab.told.filter("Palkia CP 4654 in them was not read well").isEmpty(), "the teams with a misread Pokémon stay: " + tab.told.join(" / "));
        check(!Teams::renew_teams(tab) && tab.remade == 1, "the teams are made again on every run");
        const int made = Teams::make_battle_parties(tab, tab.load_teams());
        check(made == 2 && holds(tab, 2, master) && tab.remade == 1 && !Teams::parties_due(tab), "the party without the misread one: " + tab.told.join(" / "));
        //  ... also when it is a reserve, when one of them is gone, and when the file is of a build that did not know who can fight now.
        fight["Master League"] = QJsonObject{{"team", QJsonArray{member("Dialga", 4100, 4100)}}, {"reserves", QJsonArray{palkia}}};
        wrong["ready"] = fight;
        check(!Teams::teams_outdated(wrong, tab.collection).isEmpty(), "a misread reserve stays");
        QJsonObject later = tab.collection;
        QJsonArray mons = later.value("mons").toArray();
        QJsonObject lugia = mons[3].toObject();
        lugia["gone"] = "2026-12-28 05:00";
        mons[3] = lugia;
        later["mons"] = mons;
        check(Teams::teams_outdated(good, later).contains("Lugia CP 3900 in them is not there any more"), "a Pokémon that is gone stays: " + Teams::teams_outdated(good, later));
        QJsonObject old = good;
        old.remove("ready");
        check(!Teams::teams_outdated(old, tab.collection).isEmpty() && Teams::teams_outdated(good, tab.collection).isEmpty(), "the teams of an old build");
        check(Teams::teams_outdated(QJsonObject(), tab.collection).isEmpty() && Teams::teams_outdated(old, QJsonObject()).isEmpty()
              && Teams::teams_outdated(old, QJsonObject{{"mons", big}}).isEmpty(), "teams are made of nothing");
    }
    {   //  Is it sure that it is not there?  What was read on 28 December, and what can go wrong with it.
        const auto look = [](const QString& typed, const QString& number){
            Nav::Lines out{line_of({{"TAGS", 0.27}, {"POKEMON", 0.73}}, 0.10), line_of({{"AE", 0.89}}, 0.70), line_of({{typed, 0.5}}, FOLD_FIELD),
                line_of({{"SHOW EVOLUTIONARY LINE", 0.45}}, 0.531), line_of({{"CANCEL", 0.28}}, 0.878)};
            if (!number.isEmpty()){
                out.push_back(line_of({{number, 0.727}}, 0.143));
            }
            return out;
        };
        const cv::Mat nothing = fold_picture({}, "Palkia&cp4654");
        const cv::Mat one = fold_picture({{"Palkia", 4654}}, "Palkia&cp4654");
        const auto why = [&](const cv::Mat& list, const QString& typed, const QString& number){
            return not_sure(list, {look(typed, number), look(typed, number)}, "Palkia", 4654, py(FOLD_FIELD));
        };
        check(why(nothing, "< PALKIA&CP4654 C)", "Q (0)").isEmpty() && why(nothing, "< PALKIA& CP4654 X", "(O)").isEmpty() && why(nothing, "PALKIA&CP4654", "").isEmpty()
              && why(nothing, "PALKIA8CP 4654", "").isEmpty(), "an empty list is not sure: " + why(nothing, "< PALKIA&CP4654 C)", "Q (0)"));
        check(!why(nothing, "< PALKIA&CP465 C)", "Q (0)").isEmpty() && !why(nothing, "< PALKIA&CP46540 C)", "Q (0)").isEmpty() && !why(nothing, "< PALKI&CP4654 C)", "Q (0)").isEmpty()
              && !why(nothing, "Q SEARCH", "2342/2350").isEmpty(), "a search that was not typed is taken for an empty list");
        check(!why(nothing, "< DIALGA&CP4100PALKIA&CP4654 C)", "Q (0)").isEmpty() && !why(nothing, "< DIALGA&CP4100 PALKIA&CP4654 C)", "Q (0)").isEmpty()
              && !why(nothing, "< DIALPALKIA&CP4654 C)", "Q (0)").isEmpty(), "a search behind what is left of the last one is taken for an empty list");
        check(!why(one, "< PALKIA&CP4654 C)", "Q (1)").isEmpty() && !why(one, "< PALKIA&CP4654 C)", "").isEmpty() && !why(cv::Mat(), "< PALKIA&CP4654 C)", "").isEmpty(),
              "a list that is not empty is sure");
        check(not_sure(one, {look("PALKIA&CP4654", ""), fold_lines({{"Palkia", 4654}}, "PALKIA&CP4654")}, "Palkia", 4654, py(FOLD_FIELD)) == "it shows CP 4654", "a tile is not seen");
        //  Names with signs of their own, and letters that are read for digits.
        check(not_sure(nothing, {look("< HO-OH&CP4O5O C)", "Q (0)")}, "Ho-Oh", 4050, py(FOLD_FIELD)).isEmpty()
              && not_sure(nothing, {look("< MR. MIME&CP1495 C)", "Q (0)")}, "Mr. Mime", 1495, py(FOLD_FIELD)).isEmpty(), "a name with a sign in it is not sure");
    }
    {   //  When is there something to do?  A party of a league that has no team any more stays in the file.
        Tab tab;
        tab.teams = teams;
        check(Teams::parties_due(tab), "no party is due before the first one is made");
        const QJsonObject made{{"GREAT LEAGUE", QJsonArray{1489, 1497, 1494}}, {"MASTER LEAGUE", QJsonArray{4100, 4000, 3900}}, {"ULTRA LEAGUE", QJsonArray{2500, 2499, 2498}}};
        tab.collection["parties"] = made;
        check(!Teams::parties_due(tab), "a party of a league that is gone makes them due on every run");
        QJsonObject other = made;
        other["GREAT LEAGUE"] = QJsonArray{1489, 1497, 1499};
        tab.collection["parties"] = other;
        check(Teams::parties_due(tab), "another team is not due");
        tab.teams = QJsonObject();
        check(!Teams::parties_due(tab), "a party is due without a team");
    }
    {   //  A team that has to be powered up or evolved first gets no party.
        QJsonObject weak = teams;
        QJsonObject all = weak.value("teams").toObject();
        all["Holiday Cup: Great League Edition"] = QJsonObject{{"team", QJsonArray{member("Litleo", 507, 1493, true), member("Sableye", 316, 1495), member("Snorlax", 1346, 1480)}}};
        weak["teams"] = all;
        QStringList not_ready;
        const std::vector<Teams::PartyWant> want = Teams::party_wanted(weak, Collection::Table(), &not_ready);
        check(want.size() == 1 && want[0].section == "MASTER LEAGUE" && not_ready.size() == 1 && not_ready[0] == "GREAT LEAGUE: Litleo CP 507 of 1493, Sableye CP 316 of 1495",
              "a team that is not powered up gets a party: " + not_ready.join(" / "));
        //  ... unless there are three others that can fight now.
        weak["ready"] = QJsonObject{{"Holiday Cup: Great League Edition", QJsonObject{{"team", QJsonArray{member("Lapras", 1489, 1489), member("Noctowl", 1497, 1497), member("Lanturn", 1494, 1494)}}}}};
        not_ready.clear();
        const std::vector<Teams::PartyWant> now = Teams::party_wanted(weak, Collection::Table(), &not_ready);
        check(now.size() == 2 && not_ready.isEmpty() && now[1].section == "GREAT LEAGUE" && now[1].members == std::vector<std::pair<QString, int>>{{"Lapras", 1489}, {"Noctowl", 1497}, {"Lanturn", 1494}},
              "the team that can fight now gets no party: " + not_ready.join(" / "));
    }

    report << QString("the battle parties: %1 checks, %2 failed").arg(count).arg(failed);
    return failed;
}


}
}
}
}
