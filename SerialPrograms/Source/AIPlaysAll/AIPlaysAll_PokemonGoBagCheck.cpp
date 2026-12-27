/*  AIPlaysAll Pokemon GO Bag Check (the item bag, played on the stories of the Python code)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The file of Mobile/tools/make_bag_golden.py holds little stories of what gamebot.py does with the item bag: the names and the rules of what the bag
 *  keeps, the rows of a page of the bag, the question 'Discard <item>?', the ways of looking at a page, the way to the bag and back, the clean-up of a
 *  full bag, the red FULL marks of the main menu and closing the game when everything is full.  Some of them are played on a pretend phone that changes
 *  its screen with every touch (see Mobile/tools/make_bag_golden.py).  What the code was GIVEN: the screenshots, the text reader's lines and the number
 *  in the box of the question, the answers of adb.  What it DID: the taps, swipes and BACK, the waits, the log lines, the pictures that are kept, the
 *  daily run being told that it is over, and at the end of every call what it returned (or raised) and what it remembers.  The first event that
 *  differs ends that story.
 *
 *  What the phones of the runs asked for later is played on a pretend bag (AIPlaysAll_PokemonGoPretend.h): a bag that really gets emptier.
 *
 */

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <opencv2/imgproc.hpp>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "AIPlaysAll_PokemonGoBag.h"
#include "AIPlaysAll_PokemonGoPretend.h"
#include "AIPlaysAll_PokemonGoStory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Bag{

namespace{

using Story::Abort;
using Story::describe;


class Replay : public Story::Host, public Bag::Host{
public:
    Replay(const QJsonObject& test_case, double start, std::vector<Story::Scene>& cache)
        : Story::Host(test_case, start, cache)
    {
    }

    //  ---- Loop::Host (the check for the map is the real one: the pictures decide)
    bool on_map(const cv::Mat& img) override{ return Loop::map_visible(img); }

    //  ---- Flow::Host
    void swipe(int x1, int y1, int x2, int y2, int ms) override{
        const QString doing = QString("a swipe (%1, %2) to (%3, %4) in %5 ms").arg(x1).arg(y1).arg(x2).arg(y2).arg(ms);
        const QJsonArray event = out("swipe", doing);
        if (event.at(2).toInt() != x1 || event.at(3).toInt() != y1 || event.at(4).toInt() != x2 || event.at(5).toInt() != y2 || event.at(6).toInt() != ms){
            fail("the swipe differs: the Python code did " + describe(event) + ", the port: " + doing);
        }
    }

    //  The strip with the number of the question: the story also says how many lines the code was told to read.
    QString ocr_line(const cv::Mat& img, int lines) override{
        const QJsonArray next = peek("a reading of a strip of text");
        if (next.at(0).toString() == "ocr_text" && next.size() > 6 && next.at(6).toInt() != lines){
            fail(QString("the reading differs: the Python code read %1 lines, the port %2: %3").arg(next.at(6).toInt()).arg(lines).arg(describe(next)));
        }
        return Story::Host::ocr_line(img, lines);
    }

    //  ---- Bag::Host
    void swipes(const std::vector<Loop::Stroke>& strokes) override{
        const QString doing = QString("%1 touches in one command").arg(strokes.size());
        const QJsonArray event = out("swipes", doing);
        const QJsonArray was = event.at(2).toArray();
        bool differs = (size_t)was.size() != strokes.size();
        for (size_t i = 0; !differs && i < strokes.size(); i++){
            const QJsonArray s = was.at((qsizetype)i).toArray();
            differs = s.at(0).toInt() != strokes[i].x1 || s.at(1).toInt() != strokes[i].y1 || s.at(2).toInt() != strokes[i].x2
                || s.at(3).toInt() != strokes[i].y2 || s.at(4).toInt() != strokes[i].ms;
        }
        if (differs){
            QString mine;
            for (const Loop::Stroke& s : strokes){
                mine += QString("[%1,%2,%3,%4,%5]").arg(s.x1).arg(s.y1).arg(s.x2).arg(s.y2).arg(s.ms);
            }
            fail("the touches differ: the Python code did " + describe(event) + ", the port: " + doing + " " + mine);
        }
    }
    QString shell(const QStringList& args) override{
        const QString doing = "the adb command " + args.join(' ');
        const QJsonArray event = input("adb", doing);
        QStringList was;
        for (const QJsonValue& v : event.at(2).toArray()){
            was << v.toString();
        }
        if (was != args){
            fail("the adb command differs: the Python code did " + describe(event) + ", the port: " + doing);
        }
        if (event.at(4).isString()){
            throw std::runtime_error(event.at(4).toString().toStdString());
        }
        return event.at(3).toString();
    }
    QString package() override{ return spec().value("package").toString("com.nianticlabs.pokemongo"); }
    QJsonValue bag_keep_saved() override{
        const QJsonValue v = m_settings.value("bag_keep");
        return v.isUndefined() ? QJsonValue(QJsonValue::Null) : v;
    }
    void run_done() override{
        const QJsonArray event = out("run_state", "the daily run is told that it is over");
        if (event.at(2).toString() != "done" || !event.at(3).toBool()){
            fail("the daily run was told something else: the Python code did " + describe(event));
        }
    }
};


//  ---- what the stories hold

Nav::Lines lines_of(const QJsonArray& list){
    Nav::Lines lines;
    for (const QJsonValue& v : list){
        const QJsonArray a = v.toArray();
        Nav::Line one;
        one.text = a.at(0).toString();
        one.x = a.at(1).toInt();
        one.y = a.at(2).toInt();
        for (const QJsonValue& w : a.at(3).toArray()){
            const QJsonArray word = w.toArray();
            one.words.push_back(Nav::Word{word.at(0).toString(), word.at(1).toInt(), word.at(2).toInt()});
        }
        lines.push_back(one);
    }
    return lines;
}
QJsonArray lines_json(const Nav::Lines& lines){
    QJsonArray out;
    for (const Nav::Line& line : lines){
        QJsonArray words;
        for (const Nav::Word& w : line.words){
            words.append(QJsonArray{w.text, w.x, w.y});
        }
        out.append(QJsonArray{line.text, line.x, line.y, words});
    }
    return out;
}
QJsonValue optional_int(const std::optional<int>& x){
    return x.has_value() ? QJsonValue(*x) : QJsonValue(QJsonValue::Null);
}
QJsonValue spot_json(const Spot& s){
    return QJsonArray{s.first, s.second};
}
QJsonArray rules_json(const std::vector<std::pair<QString, int>>& rules){
    QJsonArray out;
    for (const std::pair<QString, int>& r : rules){
        out.append(QJsonArray{r.first, r.second});
    }
    return out;
}
QJsonValue dialog_json(const std::optional<Dialog>& d){
    if (!d.has_value()){
        return QJsonValue(QJsonValue::Null);
    }
    QJsonValue n = QJsonValue(QJsonValue::Null);
    if (d->n.has_value()){
        n = QJsonValue((double)*d->n);
    }
    return QJsonArray{d->title, n, spot_json(d->yes), spot_json(d->no), d->number_y};
}

//  The plan that a call gives (nothing: the one that the person set).
std::vector<Rule> plan_of(Replay& host, const QJsonObject& call){
    if (call.value("plan").isNull() || call.value("plan").isUndefined()){
        return plan(host);
    }
    std::vector<Rule> out;
    for (const QJsonValue& v : call.value("plan").toArray()){
        const QJsonArray a = v.toArray();
        out.push_back(Rule{a.at(0).toString(), a.at(1).isNull() ? std::nullopt : std::optional<int>(a.at(1).toInt())});
    }
    return out;
}

//  What the code remembers.
QJsonObject state_json(const Map::State& map, const State& state){
    return QJsonObject{{"bag_full", map.bag_is_full}, {"ocr_variant", state.ocr_variant}, {"spin", map.spin}, {"storage_full", map.storage_full}};
}
void apply(Map::State& map, State& state, const QJsonObject& init, Replay& host){
    for (auto it = init.begin(); it != init.end(); ++it){
        const QString key = it.key();
        if (key == "ocr_variant"){
            state.ocr_variant = it.value().toInt();
        }else if (key == "storage_full"){
            map.storage_full = it.value().toBool();
        }else if (key == "bag_full"){
            map.bag_is_full = it.value().toBool();
        }else if (key == "spin"){
            map.spin = it.value().toBool();
        }else{
            host.fail("the story starts with something that the check does not know: " + key);
        }
    }
}

//  One call of a story; returns what it returned, as the stories hold it.
QJsonValue run_call(Replay& host, Map::State& map, State& state, const QJsonObject& call){
    const QString fn = call.value("fn").toString();
    const auto picture = [&]{ return host.picture(call.value("img").toInt()); };
    const auto lines = [&]{ return lines_of(call.value("lines").toArray()); };
    const QJsonValue null = QJsonValue(QJsonValue::Null);
    if (fn == "plain_name"){
        return plain_name(call.value("text").toString());
    }
    if (fn == "rules"){
        return rules_json(rules(call.value("saved")));
    }
    if (fn == "bag_plan"){
        QJsonArray out;
        for (const Rule& r : plan(host)){
            out.append(QJsonArray{r.name, optional_int(r.keep)});
        }
        return out;
    }
    if (fn == "bag_keep"){
        return optional_int(keep_for(call.value("name").toString(), plan_of(host, call)));
    }
    if (fn == "bag_rows"){
        QJsonArray out;
        for (const Row& r : rows(lines(), call.value("h").toInt(), plan_of(host, call))){
            out.append(QJsonArray{r.name, r.keep, r.x, r.y, optional_int(r.count)});
        }
        return out;
    }
    if (fn == "bag_like"){
        return bag_like(lines());
    }
    if (fn == "canvas"){
        const std::pair<int, int> at = canvas(picture(), call.value("x").toDouble(), call.value("y").toDouble());
        return QJsonArray{at.first, at.second};
    }
    if (fn == "discard_dialog"){
        return dialog_json(discard_dialog(host, picture()));
    }
    if (fn == "set_discard_number"){
        const std::pair<cv::Mat, std::optional<Dialog>> got = call.contains("tries")
            ? set_discard_number(host, call.value("target").toInt(), call.value("tries").toInt())
            : set_discard_number(host, call.value("target").toInt());
        return QJsonObject{{"d", dialog_json(got.second)}, {"img", host.index_of(got.first)}};
    }
    if (fn == "bag_ocr"){
        return lines_json(call.contains("y0") ? bag_ocr(host, state, picture(), call.value("y0").toInt()) : bag_ocr(host, state, picture()));
    }
    if (fn == "open_bag"){
        const std::optional<std::pair<cv::Mat, Nav::Lines>> got = open_bag(host);
        if (!got.has_value()){
            return null;
        }
        return QJsonObject{{"img", host.index_of(got->first)}, {"lines", lines_json(got->second)}};
    }
    if (fn == "bag_to_map"){
        bag_to_map(host);
        return null;
    }
    if (fn == "clean_bag"){
        return clean_bag(host, state);
    }
    if (fn == "check_menu_full"){
        check_menu_full(host, map);
        return null;
    }
    if (fn == "close_game_completely"){
        close_game_completely(host);
        return null;
    }
    if (fn == "check_all_full"){
        check_all_full(host, map);
        return null;
    }
    if (fn == "leave_question"){
        leave_question(host, call.value("kind").toString(), lines());
        return null;
    }
    if (fn == "cancel_exit"){
        cancel_exit(host, lines());
        return null;
    }
    if (fn == "cancel_discard"){
        cancel_discard(host, lines());
        return null;
    }
    host.fail("the story asks for the call " + fn + ", which the check does not know");
}

//  One story; returns an empty text when the port did the same, or what went another way.
QString play(const QJsonObject& test_case, double start, std::vector<Story::Scene>& cache){
    Replay host(test_case, start, cache);
    Map::State map;
    State state;
    try{
        apply(map, state, host.spec().value("init").toObject(), host);
        for (const QJsonValue& v : host.spec().value("calls").toArray()){
            const QJsonObject call = v.toObject();
            host.begin(call);
            apply(map, state, call.value("init").toObject(), host);
            QJsonValue result;
            QString what;
            bool threw = false;
            try{
                result = run_call(host, map, state, call);
            }catch (const Abort&){
                throw;
            }catch (const std::exception& e){
                threw = true;
                what = QString::fromUtf8(e.what());
            }
            if (threw){
                host.raised(what);
            }else{
                host.result(result);
            }
            host.state(state_json(map, state));
        }
        host.finish_story();
    }catch (const Abort&){
    }
    return host.failed ? host.message : QString();
}


//  ---- a pretend bag (27 December 2026)
//
//  A full bag as in the run of that day: the list with its badges, and the question 'Discard <item>?' whose + goes on at 1 after the last one.  The digits
//  are drawn small (the fonts of the game, Lato Light and Lato Heavy, as dots) and the text reader leaves out what Tesseract left out that day.

struct Dots{
    int width;
    const char* rows;               //  every row as hexadecimal numbers, a multiple of four dots wide
};
const Dots THIN_DOTS[10] = {
    {19, "03f800ffc01c0e03803030038600186001ce000cc000cc000cc000ec000ec000ec000ec000ec000ec000ec000ce000c6000c6001c7001830030180700e1e007f8000e00"},
    {15, "018003800f801d8039807180e180818001800180018001800180018001800180018001800180018001800180018001807ffc7ffe"},
    {17, "07f001ffc0380e0300606007060030e00300003000030000300006000060000c0001c0003800070000e0001c0003800070000e0001c0003800070000ffff0ffff800000"},
    {17, "07f000ffc01c0e03007070030600306003000030000300007000060001c001f0000fc0000e000030000300001800018c0018c0018e003860030700603c3c00ff8003c00"},
    {20, "000e0000e0001e0003600066000e6000c60018600306007060060600c06018060380603006060060c0060ffffeffffe00060000600006000060000600006000060"},
    {16, "1ffe1ffe180030003000300030003000300063807ff07878001c000e00060007000300030003000700060006000ce0387ff03fe00000"},
    {17, "00380007000060000c0001c000380003000060000c0001c00019e003ff807c1e070060e0030c0030c0018c0018c0018c0018c0030e003060070300e01ffc00ff0000000"},
    {18, "ffff8ffff80001800030000300006000060000c0001c0001800038000300007000060000e0000c0001c0001800038000300007000060000e0000c0001c00018000"},
    {17, "07f001ffc0380e030060600306003060030600306003070060300e01c1c007f001ffc0380e060070e0030c0018c0018c0018c0018c003860030700703c1e01ff8003c00"},
    {16, "07f01ff8381c70066007c003c003c003c003c003e0036007700e3e7e0fec001800380030006000e000c001800380070006000e000000"},
};
const Dots BOLD_DOTS[10] = {
    {21, "01fc0007ff000fff801fffc03fffe03f07e07e03f07e03f0fc03f0fc01f8fc01f8fc01f8fc01f8fc01f8fc01f8fc01f8fc01f8fc01f8fc01f8fc01f8fc01f87e03f07e03f07e07f03f8fe01fffc01fff800fff0003fe0000f000"},
    {18, "00f8001f8003f800ff801ff803ff807ff80fff807df8079f8001f8001f8001f8001f8001f8001f8001f8001f8001f8001f8001f8001f8001f8001f803fffc3fffc3fffc3fffc3fffc"},
    {20, "03fc00fff01fff83fffc3fffe7e07e7c07efc07e7807f0007e0007e0007e000fc000fc001f8003f0007e000fe001fc003f8007f000fe001fc003f8007fffeffffffffffffffffffff"},
    {20, "03fc007ff01fff83fffc3fffe7e07e7e07efc03e7803e0003e0007e000fc00ff800ff000ff000ffc00ffe0007e0003f0003f1003ff803ffc03ffc07e7f0fe7fffc3fff81fff007fe001f00"},
    {22, "0007e0000fe0000fe0001fe0003fe0007fe000ffe000fbe001f3e003f3e007e3e007c3e00fc3e01f83e03f03e03e03e07e03e0fffffcfffffcfffffc7ffffc3ffff80003e00003e00003e00003e00003e00003e00003c0"},
    {20, "0fffe0fffe1fffe1fffc1fff81f0001f0001f0003e0003e0003ef003ffe03fff83fffc3fffc000fe0007e0003e0003f0003f0003f0007e3007e7c0fe7fffcffff87fff01ffe007f80"},
    {21, "001f80003f80007f0000fe0001fc0001f80003f80007f00007e0000fc0001f80003ffe003fff807fffc07fffe0ff0ff0fc03f0fc03f0fc03f0f801f8f801f0fc03f0fc03f07c07e07f0fe03fffc01fff800fff0003fc00"},
    {20, "ffffffffffffffffffff7ffff0003e0007e0007c000fc000f8001f8001f8003f0003f0007e0007e000fc000fc001f8001f8003f0003f0007e0007e000fc000fc001f8001f0001e000"},
    {20, "03fc00fff01fff83fffc3f0fc7e07e7e07e7c07e7c03e7c07e7e07e3e07c3fff81fff00fff01fffc7fffe7e07efc03ffc03ffc03ffc03ffc03ffc03ffe07e7fffe3fffc1fff807fe001f00"},
    {20, "03fc00fff01fff83fffc7f0fc7e07efc03efc03ffc03ffc03ffc03ffc03ffc07e7f0fe7fffe3fffc1fffc07ff8001f8003f0007e000fc000fc001f8003f0007f000fe001fc001f800"},
};

//  A number on the picture, `dot` pixels a dot; (x, y) is its left top.  Returns how wide it is.
int draw_number(cv::Mat& img, const Dots (&digits)[10], int number, int x, int y, int dot, int gap, bool draw = true){
    const int from = x;
    for (const QChar c : QString::number(number)){
        const Dots& digit = digits[c.digitValue()];
        const int wide = (digit.width + 3) / 4;
        const QString rows = digit.rows;
        for (qsizetype i = 0; draw && i < rows.size(); i++){
            const int bits = QString(rows.at(i)).toInt(nullptr, 16);
            for (int b = 0; b < 4; b++){
                if ((bits & (8 >> b)) != 0){
                    cv::rectangle(img, cv::Rect(x + (int)(i % wide * 4 + b) * dot, y + (int)(i / wide) * dot, dot, dot), cv::Scalar(108, 105, 68), cv::FILLED);
                }
            }
        }
        x += digit.width * dot + gap;
    }
    return x - gap - from;
}

struct Item{
    QString name;
    int count = 0;
    QString in_list;                //  the number as the reader of the page reads it ("": not at all)
    bool badge = true;              //  the badge can be read
};

class PretendBag : public Pretend::Game{
public:
    std::vector<Item> items;
    int keep_poke = 300;
    double late = 0;                //  s: the picture is this old (a slow PC)
    int most = 9999;                //  the question takes no more touches at this number
    bool twice = false;             //  a touch on + counts two times
    bool dead = false;              //  the trash cans do nothing
    bool blind = false;             //  a number of two digits or more cannot be read
    int asked = 0;                  //  how often the question came up
    int looks = 0;                  //  how many pictures of it were taken
    State state;

    PretendBag(std::vector<Item> has) : items(std::move(has)){
        map = true;
        m_rest = 1628 - all();
    }

    int left(const QString& name) const{
        for (const Item& item : items){
            if (item.name == name){
                return item.count;
            }
        }
        return 0;
    }
    bool says(const QString& words) const{
        for (const QString& line : told){
            if (line.contains(words)){
                return true;
            }
        }
        return false;
    }

    cv::Mat picture() override{
        cv::Mat img(Loop::REF_H, Loop::REF_W, CV_8UC3, cv::Scalar(240, 253, 250));
        if (m_item >= 0){
            const int n = shown();
            const int wide = draw_number(img, THIN_DOTS, n, 0, 0, 6, 20, false);
            draw_number(img, THIN_DOTS, n, 884 - wide / 2, 866, 6, 20);
            looks++;
            if (blind && n > 9){                                //  (upside down: no shape that is known)
                const cv::Mat digits = img(cv::Rect(560, 800, 650, 280));
                cv::Mat turned;
                cv::flip(digits, turned, 0);
                turned.copyTo(digits);
            }
        }else if (m_bag){
            for (size_t i = 0; i < items.size(); i++){
                const int y = row(i);
                if (items[i].badge && y + 250 < img.rows && y > 0){
                    cv::circle(img, cv::Point(200, y + 100), 110, cv::Scalar(70, 30, 170), cv::FILLED);          //  the picture of the item reaches into the badge
                    cv::rectangle(img, cv::Rect(106, y + 191, 200, 86), cv::Scalar(224, 240, 232), cv::FILLED);
                    draw_number(img, BOLD_DOTS, items[i].name == m_was.name && t < m_was_until ? m_was.count : items[i].count, 163, y + 203, 2, 5);
                }
            }
        }else{
            img = cv::Scalar(90, 70, 60);
        }
        return img;
    }
    Nav::Lines lines() override{
        if (m_item >= 0){
            return {line("DISCARD " + items[(size_t)m_item].name.toUpper() + "?", 884, 628), line("YES", 884, 1313), line("NO", 884, 1587)};
        }
        if (!m_bag){
            return {line("POKEMON", 440, 1500), line("ITEMS", 1314, 1500)};
        }
        Nav::Lines page{line("ITEMS", 772, 190), line(QString("%1/1625").arg(all() + m_rest), 772, 278)};
        for (size_t i = 0; i < items.size(); i++){
            const int y = row(i);
            if (items[i].name == "Poké Ball"){
                page.push_back(line("POKÉ BALLS", 772, y - 190));
            }
            if (y > 100 && y < 2150){
                //  (the X button at the bottom of the screen stands over the last letter)
                page.push_back(line(y > 1700 && items[i].name == "Poké Ball" ? QString("POKÉ BAL") : items[i].name.toUpper(), 600, y));
                if (!items[i].in_list.isEmpty()){
                    page.push_back(line(items[i].in_list, 190, y + 232));
                }
            }
        }
        return page;
    }
    //  The strip with the number of the question, as Tesseract read it that day (the code of that day then ends at 52, 11 and 50, as the run did); of a
    //  badge it read no x.
    QString ocr_line(const cv::Mat&, int) override{
        if (m_item < 0){
            return "20)";
        }
        if (blind && shown() > 9){
            return "";
        }
        const std::map<int, QString> wrong{{12, "1?"}, {17, "1/"}, {27, "2/"}, {87, "8 /"}, {174, "17/"}};
        const auto it = wrong.find(shown());
        return it != wrong.end() ? it->second : QString::number(shown());
    }

    void touch(int x, int y) override{
        const auto at = [&](int to_x, int to_y){ return std::abs(x - to_x) < 60 && std::abs(y - to_y) < 60; };
        if (m_item >= 0){
            Item& item = items[(size_t)m_item];
            const std::pair<double, int>& last = m_numbers.back();
            if ((at(1283, 945) || at(459, 945)) && last.second < most){
                const int n = last.second + (x > 884 ? twice ? 2 : 1 : -1);
                m_numbers.push_back({t, n > item.count ? 1 : n < 1 ? item.count : n});
            }else if (at(884, 1313) || at(884, 1587)){
                if (y < 1450){
                    m_was = item;
                    m_was_until = t + late;
                    item.count -= last.second;
                    if (!item.in_list.isEmpty()){
                        item.in_list = QString("X%1").arg(item.count);
                    }
                }
                m_item = -1;
                std::erase_if(items, [](const Item& one){ return one.count <= 0; });
            }
        }else if (at(MENU_BTN.x, MENU_BTN.y)){
            map = !map;
            m_bag = false;
            m_scroll = 0;
        }else if (!m_bag && !map){
            m_bag = at(1314, 1695);
        }else if (m_bag && !dead){
            for (size_t i = 0; i < items.size(); i++){
                if (at(1414, row(i) - 37)){
                    m_item = (int)i;
                    m_numbers = {{0.0, 1}};
                    asked++;
                }
            }
        }
    }
    void swipes(const std::vector<Loop::Stroke>& strokes) override{
        for (const Loop::Stroke& s : strokes){
            t += 0.17;                                          //  (a touch of 70 ms and a pause of 100 ms)
            touch(s.x1, s.y1);
        }
    }
    void drag(int, int y1, int, int y2) override{
        if (m_bag && m_item < 0){
            m_scroll = std::clamp(m_scroll + y1 - y2, 0, std::max(0, (int)items.size() * 541 - 1500));
        }
    }
    void go_back() override{ m_item = -1; }
    int clean_bag() override{ return Bag::clean_bag(*this, state); }
    QJsonValue bag_keep_saved() override{
        return QJsonObject{{"Potion", 0}, {"Max Potion", 30}, {"Revive", 0}, {"Max Revive", 30}, {"Poké Ball", keep_poke}, {"Great Ball", 0}, {"Ultra Ball", 200},
            {"Razz Berry", 30}, {"Nanab Berry", 30}, {"Pinap Berry", 60}, {"Golden Razz Berry", 9999}};
    }

private:
    bool m_bag = false;
    int m_item = -1;                                            //  the item of the question that is open
    int m_scroll = 0;
    int m_rest = 0;                                             //  the items that the list does not show
    std::vector<std::pair<double, int>> m_numbers;              //  the number of the question, and since when
    Item m_was;                                                 //  the last item that something was discarded of, as it was before ...
    double m_was_until = 0;                                     //  ... and until when the list still shows that

    static Nav::Line line(const QString& text, int x, int y){
        Nav::Line out;
        out.text = text;
        out.x = x;
        out.y = y;
        int at = x;
        for (const QString& word : text.split(' ')){
            out.words.push_back(Nav::Word{word, at, y});
            at += 150;
        }
        return out;
    }
    int row(size_t i) const{ return 500 + (int)i * 541 - m_scroll; }
    int all() const{
        int sum = 0;
        for (const Item& item : items){
            sum += item.count;
        }
        return sum;
    }
    int shown() const{
        int n = m_numbers.front().second;
        for (const std::pair<double, int>& one : m_numbers){
            if (one.first <= t - late){
                n = one.second;
            }
        }
        return n;
    }
};

//  Returns what went wrong.
QStringList pretend_checks(){
    QStringList wrong;
    const auto check = [&](const QString& what, bool ok, const PretendBag& bag){
        if (!ok){
            wrong << what + ": " + bag.told.mid(std::max<qsizetype>(0, bag.told.size() - 14)).join(" | ");
        }
    };
    //  The bag of 11:06: 1628 of 1625.  (The clean-up of that day took six and a half minutes and discarded four.)
    const std::vector<Item> full{{"Potion", 2, "X2"}, {"Max Potion", 30, "X30"}, {"Max Revive", 30, "X30"}, {"Poké Ball", 327, "X327"}, {"Great Ball", 12, "X12"},
        {"Ultra Ball", 202, "X202"}, {"Razz Berry", 36, ""}, {"Nanab Berry", 117, "X117"}, {"Pinap Berry", 58, "X58"}, {"Golden Razz Berry", 114, "X114"}};
    for (const double late : {0.0, 2.0}){
        PretendBag bag(full);
        bag.late = late;
        const double from = bag.t;
        const int gone = bag.clean_bag();
        const QString how = late > 0 ? QString("a full bag on a slow PC") : QString("a full bag");
        check(how + ": the numbers that are set are what is left", bag.left("Poké Ball") == 300 && bag.left("Great Ball") == 0 && bag.left("Ultra Ball") == 200
            && bag.left("Razz Berry") == 30 && bag.left("Nanab Berry") == 30 && bag.left("Pinap Berry") == 58 && gone == 136, bag);
        check(how + ": every number is read, and no question gets NO", !bag.says("answering NO") && !bag.says("not read"), bag);
        check(how + ": the heading of the balls is no item, and the balls are one kind", !bag.says("Poke Balls") && !bag.says("Poke Ball: 300"), bag);
        check(how + QString(": it takes not much longer than the touches (%1 s)").arg(bag.t - from, 0, 'f', 0), bag.t - from < (late > 0 ? 160 : 90), bag);
        check(how + ": back on the map", bag.map, bag);
    }
    //  Numbers that the reader did not get right, and others.
    for (const int want : {1, 7, 12, 17, 27, 38, 45, 60, 87, 100, 132}){
        PretendBag bag({{"Poké Ball", 160, "X160"}});
        bag.keep_poke = 160 - want;
        (void)bag.clean_bag();
        if (bag.left("Poké Ball") != 160 - want || bag.asked != 1){
            check(QString("discarding %1 of 160").arg(want), false, bag);
        }
    }
    {   //  The question takes no touches from 20 on: 20 go, and 20 more the second time.
        PretendBag bag({{"Poké Ball", 400, "X400"}});
        bag.most = 20;
        (void)bag.clean_bag();
        check("a number that stays too low is a YES as well", bag.left("Poké Ball") == 360 && bag.asked == 2, bag);
    }
    {   //  A number that nothing can read: nothing goes, and it is not looked at four times after every round of touches.
        PretendBag bag({{"Poké Ball", 700, "X700"}});
        bag.blind = true;
        (void)bag.clean_bag();
        check(QString("a number that cannot be read (%1 looks)").arg(bag.looks), bag.left("Poké Ball") == 700 && bag.asked == 2 && bag.looks <= 30, bag);
    }
    for (const double late : {5.0, 9.0}){       //  Whatever the age of the picture: never more than is allowed.
        PretendBag bag(full);
        bag.late = late;
        (void)bag.clean_bag();
        check(QString("pictures of %1 s ago").arg(late), bag.left("Poké Ball") >= 300 && bag.left("Ultra Ball") >= 200 && bag.left("Razz Berry") >= 30 && bag.left("Nanab Berry") >= 30, bag);
    }
    {   //  A small pile that the list shows as a big one: + went round, and what the question then shows is no number to go by.
        PretendBag bag({{"Nanab Berry", 12, "X72", false}, {"Golden Razz Berry", 1600, "X1600"}});
        (void)bag.clean_bag();
        check("a number that went round discards nothing", bag.left("Nanab Berry") == 12 && bag.asked == 2, bag);
    }
    {   //  Every touch counts twice: never more than wanted.
        PretendBag bag(full);
        bag.twice = true;
        (void)bag.clean_bag();
        check("touches that count twice", bag.left("Poké Ball") >= 300 && bag.left("Ultra Ball") >= 200 && bag.left("Razz Berry") >= 30 && bag.left("Nanab Berry") >= 30, bag);
    }
    {   //  More than all the touches of one question: what they made of it goes.
        PretendBag bag({{"Poké Ball", 1300, "X1300"}});
        (void)bag.clean_bag();
        check("a thousand of them", bag.left("Poké Ball") >= 300 && bag.left("Poké Ball") < 800, bag);
    }
    {   //  The page reads 91 where 51 are there, and the badge cannot be read: the 61 that would go do not exist.
        PretendBag bag({{"Nanab Berry", 51, "X91", false}, {"Golden Razz Berry", 1600, "X1600"}});
        (void)bag.clean_bag();
        check("a number of the list that is read too high discards nothing", bag.left("Nanab Berry") == 51 && bag.asked == 2, bag);
        PretendBag good({{"Nanab Berry", 51, "X91"}, {"Golden Razz Berry", 1600, "X1600"}});
        (void)good.clean_bag();
        check("the badge is believed before the reading of the page", good.left("Nanab Berry") == 30, good);
    }
    {
        PretendBag bag(full);
        bag.dead = true;
        (void)bag.clean_bag();
        check("trash cans that do nothing: nothing goes, and back on the map", bag.left("Poké Ball") == 327 && bag.map, bag);
    }
    return wrong;
}

}


int run_bag_checks(const QString& golden, QStringList& report, bool stop_at_first){
    QFile file(golden);
    if (!file.open(QIODevice::ReadOnly)){
        report << "FAILED: the stories of the item bag are not there: " + golden;
        return 1;
    }
    const QJsonObject root = QJsonDocument::fromJson(qUncompress(file.readAll())).object();
    const QJsonArray cases = root.value("cases").toArray();
    const double start = root.value("start").toDouble(1000.0);
    int failed = 0;
    std::vector<Story::Scene> cache;
    for (const QJsonValue& v : cases){
        const QJsonObject test_case = v.toObject();
        const QString what = play(test_case, start, cache);
        if (!what.isEmpty()){
            report << QString("FAILED: in the story '%1' the port does something else than the Python code: %2").arg(test_case.value("id").toString(), what);
            failed++;
            if (stop_at_first){
                return failed;
            }
        }
    }
    if (cases.isEmpty()){
        report << "FAILED: the file of the item bag has no stories";
        return failed + 1;
    }
    for (const QString& what : pretend_checks()){
        report << "FAILED: a pretend bag, " + what;
        failed++;
        if (stop_at_first){
            return failed;
        }
    }
    report << QString("item bag: %1 stories played, %2 went another way").arg(cases.size()).arg(failed);
    return failed;
}


}
}
}
}
