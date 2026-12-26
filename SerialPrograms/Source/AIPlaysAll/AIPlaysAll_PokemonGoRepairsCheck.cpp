/*  AIPlaysAll Pokemon GO Repairs Check (holds the repairs of new screens to what docs/RECOGNITION.md says of them)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoRepairs.h.  The screens are drawn here: there are no
 *  pictures of the game in this repository, and none are needed for this.  GitHub is a
 *  function that gives what a story says.
 *
 */

#include <atomic>
#include <chrono>
#include <cmath>
#include <map>
#include <stdexcept>
#include <thread>
#include <opencv2/imgproc.hpp>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include "AIPlaysAll_PokemonGoCatch.h"
#include "AIPlaysAll_PokemonGoLoop.h"
#include "AIPlaysAll_Update.h"
#include "AIPlaysAll_UpdateSignature.h"
#include "AIPlaysAll_PokemonGoRepairs.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Repair{

using Recognition::Book;
using Recognition::Keeper;
using Recognition::KeeperOptions;
using Recognition::Look;
using Recognition::Repairs;
using Recognition::Spot;
using Recognition::Word;
using Recognition::Words;

namespace{


//  ---- what the stories are made of

const cv::Scalar GREEN_BGR(148, 215, 120);

cv::Mat page(const cv::Scalar& colour = cv::Scalar(225, 250, 235)){
    return cv::Mat(Loop::REF_H, Loop::REF_W, CV_8UC3, colour);
}

void draw_button(cv::Mat& img, double y0, double y1, double x0, double x1, const cv::Scalar& colour = GREEN_BGR){
    const int r = (int)((y1 - y0) * img.rows / 2);
    const int top = (int)(y0 * img.rows);
    const int left = (int)(x0 * img.cols);
    const int right = (int)(x1 * img.cols);
    cv::rectangle(img, cv::Rect(left + r, top, right - left - 2 * r, 2 * r), colour, cv::FILLED);
    cv::circle(img, cv::Point(left + r, top + r), r, colour, cv::FILLED, cv::LINE_AA);
    cv::circle(img, cv::Point(right - r, top + r), r, colour, cv::FILLED, cv::LINE_AA);
}

void draw_square(cv::Mat& img, double x, double y, const cv::Scalar& colour){
    cv::rectangle(img, cv::Rect((int)(x * img.cols) - 40, (int)(y * img.rows) - 40, 80, 80), colour, cv::FILLED);
}

QByteArray file_of(const QByteArray& repairs, int number = 7){
    return "{\"format\": 1, \"game\": \"pokemon-go\", \"number\": " + QByteArray::number(number) + ", \"date\": \"2026-12-26\", \"repairs\": [" + repairs + "]}";
}

std::shared_ptr<const Book> book_of(const QByteArray& repairs, QString* why = nullptr, int build = 0){
    QString error;
    std::optional<Book> book = Recognition::read_book(file_of(repairs), game(), build, error);
    if (!book.has_value()){
        book = Book();
    }
    if (why != nullptr){
        *why = (QStringList{error} + book->left_out).join("; ");
    }
    return std::make_shared<const Book>(std::move(*book));
}

//  "ME AND YOU" on the line `y`, every word a tenth of the screen further from `x` on.
void add_line(Words& words, const QString& text, double x, double y){
    const int line = words.empty() ? 0 : words.back().line + 1;
    double at = x;
    for (const QString& word : text.split(' ')){
        words.push_back(Word{word, Spot{at, y}, line});
        at += 0.1;
    }
}

class Fingers : public Recognition::Hands{
public:
    QStringList done;
    void repair_tap(const Spot& at) override{ done << QString("%1 %2").arg(at.x, 0, 'f', 2).arg(at.y, 0, 'f', 2); }
    void repair_back() override{ done << "back"; }
    std::optional<Spot> repair_button(const cv::Mat& img, const QString& kind) override{ return find_button(img, kind); }
    QString take(){
        const QString out = done.join(", ");
        done.clear();
        return out;
    }
};


//  ---- GitHub, as the program asks it

struct GitHub{
    std::map<QString, QByteArray> files;
    bool away = false;
    bool made = true;                           //  (is the release there?)
    QStringList asked;

    void publish(const QByteArray& file, const QString& name, const QByteArray& seed = QByteArray(), const QString& signed_as = QString()){
        files[name] = file;
        if (!seed.isEmpty()){
            QByteArray key;
            files[name + SIGNATURE_SUFFIX] = sign_for_test(
                seed, signed_text(Recognition::RELEASE, signed_as.isEmpty() ? name : signed_as, sha256(file)), key
            );
        }
    }
    static QString sha256(const QByteArray& data){
        return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
    }
    QByteArray list() const{
        QJsonArray assets;
        for (const auto& file : files){
            assets.append(QJsonObject{{"name", file.first}, {"digest", "sha256:" + sha256(file.second)}, {"browser_download_url", "https://example.com/other"}});
        }
        return QJsonDocument(QJsonObject{{"tag_name", Recognition::RELEASE}, {"assets", assets}}).toJson();
    }
    QByteArray get(const QString& url){
        asked << url.section('/', -1);
        if (away){
            throw std::runtime_error("Host not found");
        }
        if (url == Recognition::release_url()){
            if (!made){
                throw Recognition::NotThere("Not Found");
            }
            return list();
        }
        for (const auto& file : files){
            if (url == Recognition::file_url(file.first)){
                return file.second;
            }
        }
        throw std::runtime_error("Not Found");
    }
    Recognition::Download download(){
        return [this](const QString& url, qint64, const std::function<bool()>&){ return get(url); };
    }
};


const char* const FRIENDS = R"({"id": "friends", "kind": "card", "why": "The new friendship level", "if": {"words": ["FOREVER FRIENDS", "BONUSES UNLOCKED"], "not_words": ["CANCEL"]},
    "do": [{"tap_word": "CONTINUE"}, {"tap_button": "green"}, {"back": true}]})";
const char* const BANNER = R"({"id": "banner", "kind": "card", "why": "A banner over the map", "on": ["mapScreen"],
    "if": {"pixels": [{"at": [0.2, 0.3], "color": [250, 200, 40]}, {"at": [0.8, 0.3], "color": [30, 60, 200]}]}, "do": [{"tap": [0.5, 0.4]}]})";

}


int run_repair_checks(const QString& cases, QStringList& report){
    int failed = 0;
    int done = 0;
    const auto check = [&](bool ok, const QString& what){
        done++;
        if (!ok){
            failed++;
            report << "FAILED: repairs: " + what;
        }
    };

    //  ---- the file: the same answers as the check of the workflow
    {
        QFile file(cases);
        const QJsonObject all = file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
        const QJsonArray repairs = all.value("repairs").toArray();
        const QJsonArray files = all.value("files").toArray();
        check(repairs.size() >= 50 && files.size() >= 7, "the stories of " + cases + " are there");
        for (const QJsonValue& value : repairs){
            const QJsonObject story = value.toObject();
            QString why;
            const std::shared_ptr<const Book> book = book_of(QJsonDocument(story.value("repair").toObject()).toJson(), &why);
            const bool ok = book->size() == 1 && book->left_out.isEmpty();
            check(ok == story.value("ok").toBool() && ok == why.isEmpty(), story.value("name").toString() + ": " + (ok ? QString("taken") : why));
        }
        for (const QJsonValue& value : files){
            const QJsonObject story = value.toObject();
            const QJsonValue content = story.value("file");
            const QByteArray json = content.isArray() ? QJsonDocument(content.toArray()).toJson() : QJsonDocument(content.toObject()).toJson();
            QString error;
            const bool ok = Recognition::read_book(json, game(), 0, error).has_value();
            check(ok == story.value("ok").toBool() && ok == error.isEmpty(), story.value("name").toString() + ": " + (ok ? QString("taken") : error));
        }
        QString error;
        check(!Recognition::read_book("{\"format\": 1,", game(), 0, error).has_value() && !error.isEmpty(), "half a file is not used");

        //  One that is not right does not take the others along.
        QString why;
        const std::shared_ptr<const Book> book = book_of(QByteArray(FRIENDS) + ", {\"id\": \"later\", \"kind\": \"later\", \"why\": \"No\"}, " + BANNER + ", " + FRIENDS, &why);
        check(book->cards.size() == 2 && book->left_out.size() == 2 && why.contains("later: ") && why.contains("two with this"), "the others of a file are used: " + why);
        check(book->about() == "number 7 of 2026-12-26 (2 repairs)", "what the log says of a file: " + book->about());

        //  "until": the first build that knows it by itself.
        const QByteArray until = R"({"id": "until", "kind": "number", "why": "No", "until": "0.3.24", "name": "sight.tile", "value": 0.5})";
        check(book_of(until, nullptr, version_number("0.3.23.9"))->size() == 1, "a repair is used in the builds before \"until\"");
        const std::shared_ptr<const Book> later = book_of(until, nullptr, version_number("0.3.24.1"));
        check(later->size() == 0 && later->done == 1 && later->left_out.isEmpty(), "and not in that build and later ones");
        check(book_of(until, nullptr, 0)->size() == 1, "a build of one's own uses all of them");

        //  The file in this program.
        const std::optional<Book> built_in = Recognition::read_book(Recognition::built_in(game().id), game(), 0, error);
        check(built_in.has_value() && built_in->number >= 1 && built_in->left_out.isEmpty(),
            "the file in the program is right: " + (built_in.has_value() ? built_in->left_out.join("; ") : error));
    }

    //  ---- words
    {
        check(Recognition::plain("Pokémon?") == "POKEMON" && Recognition::phrase_of(" Let's  GO! - ") == (QStringList{"LETS", "GO"}), "words are held to each other without accents and signs");
        check(Recognition::phrase_of(QString("GO") + QChar(0x00A0) + "PASS") == (QStringList{"GO", "PASS"}), "the space that does not break a line is one too");
        check(Recognition::is_said({"SEE", "POWERUP"}, {"POWER", "UP"}) && Recognition::is_said({"THE", "POWER", "UP"}, {"POWER", "UP"})
            && !Recognition::is_said({"TEAM", "UP"}, {"POWER", "UP"}) && !Recognition::is_said({"POWER"}, {"POWER", "UP"}), "two words may be read as one");
        check(Recognition::same_word("FRIENOS", "FRIENDS") && !Recognition::same_word("GOLD", "HOLD") && !Recognition::same_word("FRIDAYS", "FRIENDS")
            && Recognition::same_word("C0NGRATULATI0NS", "CONGRATULATIONS"), "a long word may be misread a little, a short one not");
        Words words;
        add_line(words, "NOW FOREVER", 0.3, 0.5);
        add_line(words, "| FRIENDS !", 0.3, 0.55);
        check(Recognition::find_phrase(words, QStringList{"FOREVER", "FRIENDS"}).size() == 1, "words can go on on the next line, signs are not in the way");
        check(Recognition::find_phrase(words, QStringList{"NOW", "FRIENDS"}).empty(), "but not with another word between them");
    }

    double clock = 1000;
    std::shared_ptr<const Book> book;
    QStringList lines;
    Repairs repairs(game(), [&]{ return book; }, [&](const QString& line){ lines << line; }, [&]{ return clock; });
    Fingers fingers;
    int readings = 0;
    const auto look = [&](const cv::Mat& img, const Words& words){
        return Look(img, [&readings, words]{
            readings++;
            return words;
        });
    };

    //  ---- cards
    {
        cv::Mat img = page();
        draw_button(img, 0.80, 0.86, 0.2, 0.8);
        Words words;
        add_line(words, "YOU ARE NOW FOREVER FRIENDS!", 0.2, 0.4);
        add_line(words, "3 NEW BONUSES UNLOCKED!", 0.2, 0.5);

        Look none = look(img, words);
        check(!card(repairs, none, "onbekend", fingers) && readings == 0 && fingers.done.isEmpty(), "without repairs nothing is read and nothing is touched");

        book = book_of(FRIENDS);
        Look plain = look(img, words);
        check(card(repairs, plain, "onbekend", fingers), "the card is known");
        const QString tapped = fingers.take();          //  (Vision::button_spot(): a little below the middle)
        check(tapped == "0.50 0.84", "its green button is tapped, for the word is not there: " + tapped);
        check(lines.size() == 1 && lines.last().contains("friends") && lines.last().contains("The new friendship level"), "the log says which repair and why");
        Words more = words;
        add_line(more, "CONTINUE", 0.5, 0.95);
        Look with_word = look(img, more);
        check(card(repairs, with_word, IN_MENUS, fingers) && fingers.take() == "0.50 0.95" && readings == 2, "the word first, when it is there; read once");
        Look no_button = look(page(), words);
        check(card(repairs, no_button, AT_START, fingers) && fingers.take() == "back", "BACK when there is neither");
        more = words;
        add_line(more, "CANCEL", 0.5, 0.9);
        Look question = look(img, more);
        check(!card(repairs, question, "onbekend", fingers) && fingers.done.isEmpty(), "not when it says what the card does not say");
        Look playing = look(img, words);
        const int before = readings;
        check(!card(repairs, playing, "mapScreen", fingers) && !card(repairs, playing, "encounterScreen", fingers) && readings == before,
            "where the game is played, no card is looked for that does not name the screen");

        //  A button that the bot keeps off: whatever the repair says.
        more = words;
        add_line(more, "TRANSFER ALL", 0.4, 0.83);
        Look forbidden = look(img, more);
        lines.clear();
        check(card(repairs, forbidden, "onbekend", fingers) && fingers.take() == "back", "a green button that says TRANSFER ALL is not tapped, the next thing is done");
        check(!lines.isEmpty() && lines.first().contains("does not tap"), "and the log says so: " + lines.join(" | "));
        more = words;
        add_line(more, "CONFIRM YOUR PURCHASE ON GOOGLE PLAY", 0.1, 0.6);
        Look purchase = look(img, more);
        check(card(repairs, purchase, "onbekend", fingers) && fingers.take() == "back", "nor a button without words on a screen that asks for money");

        clock += 1000;      //  (not eight times in a row, which is the check below)
        for (const char* label : {"TRANSFEP", "POWERUP", "EXCHANGE FOR 150"}){
            more = words;
            add_line(more, label, 0.4, 0.83);
            Look misread = look(img, more);
            check(card(repairs, misread, "onbekend", fingers) && fingers.take() == "back", QString("nor one that says ") + label);
        }
        more = words;
        add_line(more, "WELCOME TO THE SHOP", 0.1, 0.1);
        Look sells = look(img, more);
        check(card(repairs, sells, "onbekend", fingers) && fingers.take() == "back", "nor a button without words where things are sold");

        //  The text could not be read: nothing is known of what a button says.
        bool threw = false;
        try{
            Look unread(img, []() -> Words{ throw std::runtime_error("no answer"); });
            (void)card(repairs, unread, "onbekend", fingers);
        }catch (const std::runtime_error&){
            threw = true;
        }
        check(threw && fingers.done.isEmpty(), "nothing is touched when the screen cannot be read");

        //  A card that does not go away.
        clock += 1000;
        int times = 0;
        lines.clear();
        for (int i = 0; i < 20; i++){
            Look again = look(img, words);
            times += card(repairs, again, "onbekend", fingers) ? 1 : 0;
            clock += 3;
        }
        check(times == Repairs::CARD_TIMES, QString("a card that comes back every time is left alone after %1 times (%2)").arg(Repairs::CARD_TIMES).arg(times));
        check(lines.last().contains("left alone"), "and the log says so: " + lines.last());
        clock += Repairs::CARD_REST;
        Look rested = look(img, words);
        check(card(repairs, rested, "onbekend", fingers), "and tried again later");
        for (int i = 0; i < Repairs::CARD_TIMES; i++){
            Look again = look(img, words);
            (void)card(repairs, again, "onbekend", fingers);
        }
        Look resting = look(img, words);
        check(!card(repairs, resting, "onbekend", fingers), "it rests again");
        book = book_of(FRIENDS);
        Look mended = look(img, words);
        check(card(repairs, mended, "onbekend", fingers), "newer repairs do not wait for the rest of the old ones");
        fingers.done.clear();

        //  By its colours, over the map.
        book = book_of(BANNER);
        cv::Mat map = page(cv::Scalar(110, 200, 130));
        Look clean = look(map, {});
        const int read_before = readings;
        check(!card(repairs, clean, "mapScreen", fingers) && readings == read_before, "the map without the banner: nothing, and nothing is read");
        draw_square(map, 0.2, 0.3, cv::Scalar(45, 195, 245));
        draw_square(map, 0.8, 0.3, cv::Scalar(195, 65, 35));
        Look banner = look(map, {});
        check(card(repairs, banner, "mapScreen", fingers) && fingers.take() == "0.50 0.40", "the banner is tapped");
        Look elsewhere = look(map, {});
        check(!card(repairs, elsewhere, "menusScreen", fingers), "only on the screens that the repair names");
    }

    //  ---- words that changed
    {
        book = book_of(R"({"id": "team-up", "kind": "words", "why": "Another name", "read": "TEAM UP", "means": "BATTLE PARTY"},
            {"id": "holiday", "kind": "words", "why": "The cup of the week", "read": "FESTIVE CUP", "means": "GREAT LEAGUE", "with": ["CHOOSE YOUR LEAGUE"]})");
        Nav::Lines read_lines;
        const auto add = [&](const QString& text, int x, int y){
            Nav::Line line;
            line.text = text;
            line.x = x;
            line.y = y;
            for (const QString& word : text.split(' ')){
                line.words.push_back(Nav::Word{word, x, y});
                x += 200;
            }
            read_lines.push_back(line);
        };
        add("GO BATTLE LEAGUE", 300, 200);
        add("TEAM UP!", 600, 900);
        add("FESTIVE CUP", 600, 1200);
        const Nav::Lines untouched = read_lines;
        lines.clear();
        check(say(repairs, read_lines, 1768, 2208), "a page with the new words");
        check(read_lines[1].text == "BATTLE PARTY" && read_lines[1].words.size() == 2 && read_lines[1].words[1].text == "PARTY"
            && read_lines[1].words[1].x == 800 && read_lines[1].words[1].y == 900, "they are read as the old ones, in the same place");
        check(read_lines[0].text == untouched[0].text && read_lines[2].text == "FESTIVE CUP", "the other lines stay, and what asks for more words waits for them");
        add("CHOOSE YOUR LEAGUE", 500, 100);
        (void)say(repairs, read_lines, 1768, 2208);
        check(read_lines[2].text == "GREAT LEAGUE", "with those words it is read: " + read_lines[2].text);
        Nav::Lines again = untouched;
        (void)say(repairs, again, 1768, 2208);
        check(lines.size() == 2, QString("the log says it once for each (%1)").arg(lines.size()));
        check(say(repairs, QString("TEAM UP")) == "BATTLE PARTY" && say(repairs, QString("LEAVE")) == "LEAVE", "the label of a button too");
        Nav::Lines split;
        split.swap(read_lines);
        read_lines.clear();
        add("MY TEAM", 300, 200);
        add("UP NOW", 300, 400);
        check(!say(repairs, read_lines, 1768, 2208), "words of two lines are not one name");
    }

    //  ---- the screen, and how sure
    {
        const std::pair<QString, double> menus{"menusScreen", 0.8};
        const std::pair<QString, double> doubt{"menusScreen", 0.42};
        book = book_of("");
        Look nothing = look(page(), {});
        check(screen(repairs, nothing, menus) == menus && screen(repairs, nothing, doubt) == doubt, "without repairs the screen is what the classifier says");
        book = book_of(R"({"id": "snow", "kind": "screen", "why": "Snow", "is": "encounterScreen",
            "if": {"pixels": [{"at": [0.1, 0.1], "color": [250, 250, 255]}, {"at": [0.9, 0.1], "color": [240, 245, 255]}]}})");
        cv::Mat snow = page(cv::Scalar(110, 200, 130));
        Look green = look(snow, {});
        check(screen(repairs, green, menus) == menus, "another picture is not that screen");
        draw_square(snow, 0.1, 0.1, cv::Scalar(255, 250, 250));
        draw_square(snow, 0.9, 0.1, cv::Scalar(250, 240, 245));
        Look white = look(snow, {});
        check(screen(repairs, white, doubt) == std::make_pair(QString("encounterScreen"), 1.0), "the screen of the repair");
        Look unread(snow, []() -> Words{ throw std::runtime_error("no answer"); });
        check(repairs.screen(unread) == std::optional<QString>("encounterScreen"), "nothing is read for it");
        book = book_of(R"({"id": "sure", "kind": "number", "why": "No", "name": "class.sure", "value": 0.4}, {"id": "pokemon", "kind": "number", "why": "No", "name": "sight.pokemon", "value": 0.35})");
        check(screen(repairs, white, doubt) == std::make_pair(QString("menusScreen"), 0.5), "0.42 is sure enough when 0.4 is asked");
        check(screen(repairs, white, {"menusScreen", 0.3}).second == 0.3, "and 0.3 is not");
        book = book_of(R"({"id": "sure", "kind": "number", "why": "No", "name": "class.sure", "value": 0.7}, {"id": "pokemon", "kind": "number", "why": "No", "name": "sight.pokemon", "value": 0.35})");
        check(screen(repairs, white, {"menusScreen", 0.6}).second < 0.5 && screen(repairs, white, menus) == menus, "0.6 is not sure enough when 0.7 is asked");
        //  A ball that is ready to be thrown: the catch screen, whatever the classifier and the repair of its number say.
        cv::Mat ball = page(cv::Scalar(110, 200, 130));
        draw_square(ball, 877.0 / Loop::REF_W, 1870.0 / Loop::REF_H, cv::Scalar(30, 30, 220));
        draw_square(ball, 877.0 / Loop::REF_W, 1960.0 / Loop::REF_H, cv::Scalar(30, 30, 220));
        Look ready = look(ball, {});
        const std::pair<QString, double> catching{"encounterScreen", Catch::TH_CLASS};
        check(Catch::believed(doubt, ball) == catching, "the drawn ball is one for the bot");
        check(screen(repairs, ready, doubt) == catching && screen(repairs, ready, {"menusScreen", 0.6}) == catching && screen(repairs, ready, menus) == menus,
            "a ball that is ready stays the catch screen when more is asked of the classifier");
        const Brain::Thresholds usual = Brain::default_thresholds();
        const Brain::Thresholds now = thresholds(repairs, usual);
        check(now.pokemon == 0.35 && now.weak == usual.weak && now.tile == usual.tile && now.vote == usual.vote, "one number changes, the others stay");
    }

    //  ---- a button that moved
    {
        book = book_of(R"({"id": "menu", "kind": "place", "why": "The menu button is on the left now", "from": [0.4, 0.9, 0.6, 1], "to": [0.1, 0.95],
            "if": {"pixels": [{"at": [0.1, 0.93], "color": [220, 60, 60]}, {"at": [0.1, 0.97], "color": [255, 255, 255]}]}})");
        cv::Mat img = page(cv::Scalar(110, 200, 130));
        check(repairs.moves(Spot{0.5, 0.95}) && !repairs.moves(Spot{0.5, 0.5}), "only touches in that part of the screen are looked at");
        Look old = look(img, {});
        const std::optional<Spot> stays = repairs.place(old, Spot{0.5, 0.95});
        check(stays.has_value() && stays->x == 0.5, "on a screen as it was the touch stays where it was");
        draw_square(img, 0.1, 0.93, cv::Scalar(60, 60, 220));
        draw_square(img, 0.1, 0.97, cv::Scalar(255, 255, 255));
        Look moved = look(img, {});
        const std::optional<Spot> goes = repairs.place(moved, Spot{0.5, 0.95});
        check(goes.has_value() && goes->x == 0.1 && goes->y == 0.95, "on the new one it goes along");
        Words shop;
        add_line(shop, "SHOP", 0.12, 0.95);
        Look buys = look(img, shop);
        check(!repairs.place(buys, Spot{0.5, 0.95}).has_value(), "but not to a button that is kept off");
        //  An icon with its name under it (the main menu, which has the shop on it).
        for (const auto& icon : {std::make_pair("ITEMS", true), std::make_pair("SHOP", false)}){
            Words menu;
            add_line(menu, icon.first, 0.12, 0.885);
            add_line(menu, icon.second ? "SHOP" : "ITEMS", 0.8, 0.885);
            book = book_of(R"({"id": "menu", "kind": "place", "why": "No", "from": [0.4, 0.9, 0.6, 1], "to": [0.12, 0.8],
                "if": {"pixels": [{"at": [0.1, 0.93], "color": [220, 60, 60]}, {"at": [0.1, 0.97], "color": [255, 255, 255]}]}})");
            Look icons = look(img, menu);
            check(repairs.place(icons, Spot{0.5, 0.95}).has_value() == icon.second, QString("an icon goes by the name under it: ") + icon.first);
        }
        //  Of the menu of the catch: without any name near it, where things are sold.
        Words sells;
        add_line(sells, "SHOP", 0.8, 0.1);
        Look nameless = look(img, sells);
        check(!repairs.place(nameless, Spot{0.5, 0.95}).has_value(), "one without a name is not touched where things are sold");
    }

    //  ---- the labels of the buttons
    {
        cv::Mat img = page();
        draw_button(img, 0.80, 0.86, 0.2, 0.8);
        Nav::Line line;
        line.text = "SOMETHING NEW";
        line.words = {Nav::Word{"SOMETHING", 700, 700}, Nav::Word{"NEW", 1000, 700}};
        const Reading reading{[&](const cv::Mat&){ return Nav::Lines{line}; }, [](const cv::Mat&){ return QString("GOT IT"); }};
        const Words words = read(img, reading);
        Look labels(img, [&]{ return words; });
        const std::optional<Spot> at = labels.find(QStringList{"GOT", "IT"});
        check(words.size() == 4 && at.has_value() && std::abs(at->x - 0.5) < 0.02 && std::abs(at->y - 0.83) < 0.02, "the label of a green button is read with the page, and found on the button");
        check(!find_button(page(), "green").has_value() && !find_button(img, "orange").has_value(), "a button that is not there is not found");
    }

    //  ---- where they come from
    QTemporaryDir folder;
    check(folder.isValid(), "a folder for the files");
    const QString kept = folder.path() + "/recognition";
    QStringList log;
    Mutex log_lock;
    GitHub github;
    const auto options = [&](const QByteArray& in_the_program){
        KeeperOptions out;
        out.game = game();
        out.folder = kept;
        out.in_the_program = in_the_program;
        out.download = github.download();
        out.log = [&](const QString& text, bool warning){
            std::lock_guard<Mutex> lock(log_lock);
            log << (warning ? "! " : "") + text;
        };
        return out;
    };
    const auto told = [&](const QString& what){
        std::lock_guard<Mutex> lock(log_lock);
        const bool out = log.join('\n').contains(what);
        return out;
    };
    const QByteArray first = file_of("", 1);
    const QByteArray second = file_of(FRIENDS, 2);
    const QByteArray third = file_of(QByteArray(FRIENDS) + "," + BANNER, 3);

    //  (a build without a public key: the SHA-256 alone)
    set_update_public_key_for_test(QByteArray());
    {
        Keeper keeper(options(first));
        check(keeper.book()->number == 1 && keeper.book()->size() == 0, "it begins with the file in the program");
        github.made = false;
        check(!keeper.look() && keeper.book()->number == 1 && !told("!"), "GitHub has no release yet: nothing changes, and that is no warning: " + log.join(" | "));
        github.made = true;
        check(!keeper.look() && keeper.book()->number == 1 && !told("!"), "nor is it one without files: " + log.join(" | "));
        github.publish(second, "pokemon-go-2.json");
        github.publish(third, "arknights-9.json");
        github.files["pokemon-go-99.zip"] = "x";
        check(keeper.look() && keeper.book()->number == 2 && keeper.book()->cards.size() == 1, "a newer one is used at once: " + log.join(" | "));
        github.asked.clear();
        check(!keeper.look() && github.asked.size() == 1, "and not fetched again");
        check(QFile::exists(keeper.cache_file()), "it is kept on this computer");
    }
    {
        github.away = true;
        log.clear();
        Keeper keeper(options(first));
        check(keeper.book()->number == 2, "the next time it is there without internet");
        check(!keeper.look() && !keeper.look() && log.filter("could not be asked").size() == 1 && keeper.book()->number == 2, "no internet is said once: " + log.join(" | "));
        github.away = false;
        Keeper newer(options(third));
        check(newer.book()->number == 3, "a build with a newer file in it uses that one");
        check(!newer.look() && newer.book()->number == 3, "and does not go back to an older one of GitHub");
    }
    {
        //  What is not what it says.
        github.publish(file_of(FRIENDS, 5), "pokemon-go-6.json");
        log.clear();
        Keeper keeper(options(first));
        check(!keeper.look() && keeper.book()->number == 2 && told("number 5"), "a file with another number than its name is not used: " + log.join(" | "));
        check(keeper.look() == false && github.asked.filter("pokemon-go-6").size() == 1, "nor fetched again in this run");
        github.files.erase("pokemon-go-6.json");
        github.publish(third, "pokemon-go-3.json");
        KeeperOptions changed = options(first);
        changed.download = [&](const QString& url, qint64, const std::function<bool()>&){
            const QByteArray data = github.get(url);
            return url.endsWith("pokemon-go-3.json") ? data + " " : data;
        };
        log.clear();
        Keeper wrong(changed);
        check(!wrong.look() && wrong.book()->number == 2 && told("SHA-256"), "nor one that was changed on its way: " + log.join(" | "));
        github.files.erase("pokemon-go-3.json");
        QFile cache(wrong.cache_file());
        check(cache.open(QIODevice::WriteOnly) && cache.write("{") == 1, "the kept file is damaged");
        cache.close();
        Keeper damaged(options(first));
        check(damaged.book()->number == 1 && told("fetched before are not used"), "it is not used, the one in the program is");
    }

    //  With a public key every file has to be signed.
    {
        const QByteArray seed(32, '\x21');
        const QByteArray other(32, '\x42');
        QByteArray key;
        (void)sign_for_test(seed, "x", key);
        set_update_public_key_for_test(key);
        (void)QDir(kept).removeRecursively();
        github.files.clear();
        github.publish(second, "pokemon-go-2.json");
        log.clear();
        Keeper none(options(first));
        check(!none.look() && none.book()->number == 1 && told("pokemon-go-2.json could not be fetched"), "without its .sig it is not used: " + log.join(" | "));
        github.publish(second, "pokemon-go-2.json", seed);
        check(none.look() && none.book()->number == 2, "with its .sig it is, also when that came later");
        github.publish(third, "pokemon-go-3.json", other);
        check(!none.look() && none.book()->number == 2 && told("signature is not right"), "not with the signature of another key");
        github.files.clear();
        //  An old file that is right, under the name of a newer one: its signature is of the old name.
        github.publish(second, "pokemon-go-4.json", seed, "pokemon-go-2.json");
        check(!none.look() && none.book()->number == 2, "nor with the signature of another name");
        Keeper again(options(first));
        check(again.book()->number == 2, "the kept file has its signature with it");
        QFile cache(again.cache_file());
        check(cache.open(QIODevice::WriteOnly) && cache.write(third) == third.size(), "somebody changes the kept file");
        cache.close();
        log.clear();
        Keeper tampered(options(first));
        check(tampered.book()->number == 1 && told("fetched before are not used"), "then it is not used: " + log.join(" | "));
    }
    reset_update_public_key_for_test();

    //  A file of one's own.
    {
        set_update_public_key_for_test(QByteArray());
        (void)QDir(kept).removeRecursively();
        github.files.clear();
        Keeper keeper(options(second));
        check(keeper.book()->size() == 1 && !keeper.read_own(), "no file of one's own");
        QDir().mkpath(kept);
        const auto write = [&](const QByteArray& data){
            QFile file(keeper.own_file());
            check(file.open(QIODevice::WriteOnly) && file.write(data) == data.size(), "own.json is written");
        };
        write(file_of(BANNER, 1));
        check(keeper.read_own() && keeper.book()->cards.size() == 2 && keeper.book()->cards[0].id == "banner" && keeper.book()->number == 2, "its repairs come first, the others stay");
        write("no json");
        check(keeper.read_own() && keeper.book()->cards.size() == 1 && told("own.json cannot be used"), "one that is not right is said, and not used");
        QFile::remove(keeper.own_file());
        check(keeper.read_own() && keeper.book()->cards.size() == 1, "and it can go again");
        reset_update_public_key_for_test();
    }

    //  By itself, in the background; and a Stop does not wait for the internet.
    {
        set_update_public_key_for_test(QByteArray());
        github.publish(third, "pokemon-go-3.json");
        const auto wait_for = [](const std::function<bool()>& ready){
            for (int i = 0; i < 500 && !ready(); i++){
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            return ready();
        };
        {
            Keeper keeper(options(first));
            keeper.start();
            check(wait_for([&]{ return keeper.book()->number == 3; }), "started, it fetches them by itself");
        }
        std::atomic<bool> asked{false};
        KeeperOptions slow = options(first);
        slow.folder.clear();
        slow.download = [&](const QString&, qint64, const std::function<bool()>& stop) -> QByteArray{
            asked = true;
            for (int i = 0; i < 2000 && !stop(); i++){
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            throw std::runtime_error("stopped");
        };
        std::chrono::steady_clock::time_point begin;
        {
            Keeper keeper(slow);
            keeper.start();
            check(wait_for([&]{ return asked.load(); }), "a slow connection");
            begin = std::chrono::steady_clock::now();
        }
        check(std::chrono::steady_clock::now() - begin < std::chrono::seconds(5), "the end of a run does not wait for it");
        KeeperOptions off = options(first);
        off.folder.clear();
        off.fetch = false;
        github.asked.clear();
        {
            Keeper keeper(off);
            keeper.start();
            keeper.ask_now();
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        check(github.asked.isEmpty(), "and nothing is asked when the person does not want that");
        reset_update_public_key_for_test();
    }

    report << QString("the repairs of new screens do what docs/RECOGNITION.md says (%1 of %2 checks)").arg(done - failed).arg(done);
    return failed;
}


}
}
}
}
