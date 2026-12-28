/*  AIPlaysAll Pokemon GO Vivillon Check (the friend codes, the places and a pretend game with an Add Friend screen and gifts)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoVivillon.h.  No screenshot of the game is used: the screens are drawn here, with the places that they have on videos that players
 *  made.  The friend codes and the names are made up.
 *
 */

#include <cmath>
#include <opencv2/imgproc.hpp>
#include "AIPlaysAll_PokemonGoPretend.h"
#include "AIPlaysAll_PokemonGoVivillon.h"

#ifdef _MSC_VER
//  "inherits via dominance": that is what the pretend game is for (see AIPlaysAll_PokemonGoStory.h).
#pragma warning(disable: 4250)
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Vivillon{

namespace{

const int W = Loop::REF_W;
const int H = Loop::REF_H;
const cv::Scalar SKY(235, 250, 208);                    //  the pale green behind a gift
const cv::Scalar GREEN(166, 215, 110);
const cv::Scalar WHITE(255, 255, 255);

Nav::Line line_of(const QString& text, int x, int y){
    Nav::Line line;
    line.text = text;
    line.x = x;
    line.y = y;
    const QStringList words = text.split(' ');
    for (qsizetype i = 0; i < words.size(); i++){
        line.words.push_back(Nav::Word{words[i], x + (int)(130 * (2 * i - words.size() + 1) / 2), y});
    }
    return line;
}
void pill(cv::Mat& img, int cx, int cy, int w, int h, const cv::Scalar& colour){
    cv::rectangle(img, cv::Rect(cx - w / 2 + h / 2, cy - h / 2, w - h, h), colour, cv::FILLED);
    cv::circle(img, cv::Point(cx - w / 2 + h / 2, cy), h / 2, colour, cv::FILLED);
    cv::circle(img, cv::Point(cx + w / 2 - h / 2, cy), h / 2, colour, cv::FILLED);
}
bool close_to(int x, int y, int tx, int ty, int dx, int dy){
    return std::abs(x - tx) <= dx && std::abs(y - ty) <= dy;
}

size_t of(const char* key){
    return pattern_index(QString::fromLatin1(key)).value_or(0);
}


//  The game as far as it takes to ask friends and to open a gift.
class Phone : public Pretend::Game, public Gifts::Host{
public:
    //  ---- what this game is like
    bool asks = false;                          //  a question comes after SEND, and it says nothing when it is done
    bool tall = true;                           //  the field is in view (else the page has to be scrolled)
    bool strange = false;                       //  a screen that nobody knows comes after the code
    int room = 100;                             //  so many friend requests until the limit
    QStringList wrong;                          //  codes that do not exist
    QStringList friends_now;                    //  codes of friends

    QString place = "AALST, VLAANDEREN, BELGIE";
    bool book_full = false;
    int slides_in = 0;                          //  the progress of a research task lies over OPEN for so many looks after the pin

    //  ---- what happened
    QStringList requests;
    bool pinned = false;
    int pin_taps = 0;
    bool opened = false;
    bool opened_pinned = false;
    std::map<QString, QByteArray> files;
    std::map<QString, int> counts;

    QString at = "map";                         //  map, me, list, page, question, message, strange, gift, profile
    QString said;                               //  the message on the screen, for one look or two
    int said_for = 0;

    Phone(){ map = true; }
    void go(const QString& where){
        at = where;
        map = where == "map";
    }

    int field_y() const{ return (tall ? 1500 : 2500) - m_scrolled; }
    int send_y() const{ return field_y() + 230; }

    cv::Mat picture() override{
        if (said_for > 0){
            said_for--;
        }else{
            said.clear();
        }
        if (at != "gift"){
            return cv::Mat(H, W, CV_8UC3, WHITE);
        }
        cv::Mat img(H, W, CV_8UC3, SKY);
        cv::rectangle(img, cv::Rect(600, 250, 560, 320), cv::Scalar(150, 30, 220), cv::FILLED);                 //  the bow
        cv::rectangle(img, cv::Rect(250, 900, 1270, 620), WHITE, cv::FILLED);
        pill(img, 884, 1815, 900, 210, GREEN);
        cv::circle(img, cv::Point(PIN_X, 1815), 78, GREEN, cv::FILLED);
        cv::rectangle(img, cv::Rect(PIN_X - 18, 1780, 36, 70), pinned ? cv::Scalar(20, 190, 245) : WHITE, pinned ? cv::FILLED : 4);
        if (m_slides > 0 && pinned){
            m_slides--;
            cv::rectangle(img, cv::Rect(700, 1690, W - 700, 250), WHITE, cv::FILLED);
        }
        return img;
    }
    Nav::Lines lines() override{
        Nav::Lines out;
        if (!said.isEmpty()){
            out.push_back(line_of(said, 884, 1100));
        }
        if (at == "me" || at == "list"){
            out.push_back(line_of("ME", 290, 240));
            out.push_back(line_of("FRIENDS", 884, 240));
            out.push_back(line_of("SOCIAL", 1380, 240));
        }
        if (at == "list"){
            out.push_back(line_of("One person sent you a Friend Request.", 884, 520));
            out.back().text = out.back().text.toUpper();
            Nav::Line row = line_of("ONLINE", 230, 800);
            for (const Nav::Word& word : {Nav::Word{"ADD", 590, 800}, Nav::Word{"FRIEND", 730, 802}, Nav::Word{"SEARCH", 1070, 800}, Nav::Word{"INVITE", 1480, 800}}){
                row.words.push_back(word);
                row.text += " " + word.text;
            }
            out.push_back(row);
        }else if (at == "page" || at == "keys"){
            const auto add = [&](const QString& text, int y){
                if (y > 100 && y < (at == "keys" ? 1150 : H - 40)){
                    out.push_back(line_of(text, 884, y));
                }
            };
            add("TRAINER CODE QR CODE", 230 - m_scrolled);
            add("9999 8888 7777", field_y() - 700);
            add("SHARE CODE", field_y() - 420);
            add("SEND A FRIEND REQUEST BY ENTERING OR", field_y() - 230);
            add("SCANNING YOUR FRIEND'S TRAINER CODE.", field_y() - 150);
            add(m_field.isEmpty() ? QString("0000 0000 0000") : m_field, field_y());
            if (!m_field.isEmpty()){
                add("SEND", send_y());
            }else{
                add("OR", field_y() + 150);
            }
            add("SCAN QR CODE", field_y() + 420);
            if (at == "keys"){
                out.push_back(line_of(m_field + " OK", 884, 1200));
            }
        }else if (at == "question"){
            out.push_back(line_of("SEND THIS PLAYER A FRIEND REQUEST?", 884, 900));
            out.push_back(line_of("YES", 884, 1200));
            out.push_back(line_of("NO", 884, 1400));
        }else if (at == "message"){
            out.push_back(line_of(m_message, 884, 1000));
            out.push_back(line_of("OK", 884, 1300));
        }else if (at == "strange"){
            out.push_back(line_of("SOMETHING NEW", 884, 1000));
        }else if (at == "gift"){
            out.push_back(line_of("GREETINGS FROM", 1100, 1000));
            out.push_back(line_of("TRINIDAD PLAYGROUND", 1100, 1080));
            out.push_back(line_of(place, 1100, 1150));
            out.push_back(line_of("PRETENDPAL", 1300, 1400));
            out.push_back(line_of("OPEN", 884, 1815));
        }else if (at == "profile"){
            out.push_back(line_of("PRETENDPAL", 400, 300));
            out.push_back(line_of("LEVEL 40", 300, 1950));
            out.push_back(line_of("FRIENDSHIP LEVEL", 1100, 2000));
        }
        return out;
    }
    QString ocr_line(const cv::Mat& img, int) override{         //  the tabs at the top
        return img.rows == 420 && (at == "me" || at == "list") ? QString("ME FRIENDS SOCIAL") : QString();
    }
    void touch(int x, int y) override{
        if (at == "map" && close_to(x, y, Gifts::AVATAR.x, Gifts::AVATAR.y, 60, 60)){
            go("me");
        }else if (at == "me" && close_to(x, y, 884, 230, 150, 60)){
            go("list");
        }else if (at == "list" && close_to(x, y, 660, 790, 180, 90)){
            go("page");
            m_scrolled = 0;
            m_field.clear();
        }else if (at == "page" && close_to(x, y, 884, field_y(), 500, 60)){
            go("keys");
        }else if (at == "keys" && y > 1150 && y < 1250){
            go("page");
        }else if (at == "page" && !m_field.isEmpty() && close_to(x, y, 884, send_y(), 400, 60)){
            send();
        }else if (at == "question"){
            if (close_to(x, y, 884, 1200, 200, 60)){
                requests << m_field;
                m_field.clear();
                go("page");
            }
        }else if (at == "message" && close_to(x, y, 884, 1300, 200, 60)){
            go_back();
        }else if (at == "gift" && close_to(x, y, PIN_X, 1815, 90, 90)){
            pin_taps++;
            if (book_full){
                m_message = "YOUR POSTCARD BOOK IS FULL";
                go("message");
                return;
            }
            pinned = !pinned;
            say(pinned ? "PINNED TO YOUR POSTCARD BOOK!" : "REMOVED FROM YOUR POSTCARD BOOK.", 1);
            m_slides = slides_in;
        }else if (at == "gift" && close_to(x, y, 884, 1815, 450, 105)){
            opened = true;
            opened_pinned = pinned;
            go("profile");
        }else if (at == "list"){
            go("gift");
        }
    }
    void drag(int, int y1, int, int y2) override{
        if (at == "page" || at == "keys"){
            m_scrolled = std::max(0, m_scrolled + y1 - y2);
        }
    }
    void go_back() override{
        if (at == "message"){
            m_field.clear();
            go(m_message.contains("POSTCARD") ? "gift" : "page");
        }else if (at == "keys"){
            go("page");
        }else if (at == "gift" || at == "profile" || at == "page" || at == "question" || at == "strange"){
            go("list");
        }else if (at == "list" || at == "me"){
            go("map");
        }
    }
    bool type_in(const QString& text, int) override{
        if (at != "keys"){
            return false;
        }
        m_field = text;
        go(strange ? "strange" : "page");
        return true;
    }

    QString package() override{ return "com.nianticlabs.pokemongo"; }
    void tap_press(int x, int y, int) override{ tap(x, y); }
    QString today() override{ return "2026-12-28"; }
    std::optional<QByteArray> gift_state_read(const QString& file) override{
        const auto it = files.find(file);
        return it == files.end() ? std::nullopt : std::optional<QByteArray>(it->second);
    }
    void gift_state_write(const QString& file, const QByteArray& json) override{ files[file] = json; }
    QString count(const QString& key) override{
        counts[key]++;
        return QString();
    }
    Pins* pins = nullptr;
    Gifts::Card gift_card(const cv::Mat& img, const QString& name, const Gifts::Button& open) override{
        return pins == nullptr ? Gifts::Card::OPEN : pins->gift(*this, img, name, open);
    }

private:
    static constexpr int PIN_X = 1478;

    void say(const QString& what, int looks){
        said = what;
        said_for = looks;
    }
    void send(){
        if (requests.size() >= room){
            m_message = "YOU HAVE REACHED THE LIMIT OF FRIEND REQUESTS";
            go("message");
        }else if (wrong.contains(m_field)){
            m_message = "INVALID TRAINER CODE";
            go("message");
        }else if (friends_now.contains(m_field)){
            m_message = "YOU ARE ALREADY FRIENDS";
            go("message");
        }else if (asks){
            go("question");
        }else{
            requests << m_field;
            m_field.clear();
            say("FRIEND REQUEST SENT!", 1);
        }
    }

    int m_scrolled = 0;
    int m_slides = 0;
    QString m_field;
    QString m_message;
};

}


int run_vivillon_checks(QStringList& report){
    int failed = 0;
    const auto check = [&](bool ok, const QString& what){
        if (!ok){
            failed++;
            report << "FAILED: Vivillon friends: " + what;
        }
    };

    //  The places.
    {
        struct Case{
            const char* text;
            const char* country;
            const char* pattern;                //  what it gives (nothing: not one pattern)
        };
        for (const Case& c : std::vector<Case>{
            {"from Fiji", "Fiji", "ocean"},
            {"Nederland, daily gifts", "Netherlands", "continental"},
            {"Neuseeland", "New Zealand", "garden"},
            {"Afrique du Sud", "South Africa", "river"},
            {"Hawaii", "United States", "ocean"},
            {"Honolulu, USA", "United States", "ocean"},
            {"New Jersey", "United States", "polar"},
            {"New Mexico, USA", "United States", "highplains"},
            {"Atlanta, Georgia, USA", "United States", "modern"},
            {"Tbilisi, Georgia", "Georgia", "highplains"},
            {"I am in the UK", "United Kingdom", "garden"},
            {"Azores", "Portugal", "ocean"},
            {"Spain, looking for Japan and Brazil", "Spain", "marine"},
            {"Nigeria", "", ""},
            {"Island", "Iceland", "tundra"},
            {"aus Island", "Iceland", "tundra"},
            {"Norfolk Island", "", ""},
            {"Long Island, New York", "United States", "polar"},
            {"South Sudan", "", ""},
            {"please add us", "", ""},
        }){
            const Place got = place_in_text(QString::fromUtf8(c.text));
            check(got.country == QString::fromLatin1(c.country) && (got.country.isEmpty() || got.usual == bit(of(c.pattern))),
                QString("'%1' is taken for '%2' (%3)").arg(QString::fromUtf8(c.text), got.country, names(got.usual)));
        }
        //  Written in its own language, and flags (escaped: Belgium in Japanese is no use, Japan is; the flags of Fiji and of the Netherlands).
        check(place_in_text(QString::fromUtf8("\xe6\x97\xa5\xe6\x9c\xac")).country == "Japan", "Japan in Japanese is not known");
        check(place_in_text(QString::fromUtf8("\xf0\x9f\x87\xab\xf0\x9f\x87\xaf daily")).country == "Fiji", "the flag of Fiji is not known");
        check(place_in_text(QString::fromUtf8("\xf0\x9f\x87\xb3\xf0\x9f\x87\xb1")).country == "Netherlands", "the flag of the Netherlands is not known");

        for (const Case& c : std::vector<Case>{
            {"AALST, VIAANDEREN, BELGIE", "Belgium", "continental"},
            {"RIDDERKERK, ZUID-HOLLAND, NEDERLAND", "Netherlands", "continental"},
            {"NOVI SAD, AP VOJVODINA, SERBIA", "Serbia", "marine"},
            {"MALMO, SKANE COUNTY, SWEDFN", "Sweden", "continental"},
            {"HONOLULU, HAWAII, UNITED STATES", "United States", "ocean"},
            {"SANTA CRUZ, CALIFORNIA, UNITED STATES", "United States", "highplains"},
            {"LA JOLLA, CA, USA", "United States", "highplains"},
            {"NEW YORK, NEW YORK, UNITED STATES", "United States", "polar"},
            {"WASHINGTON, DISTRICT OF COLUMBIA, UNITED STATES", "United States", "modern"},
            {"SANTA CRUZ DE TENERIFE, CANARIAS, ESPANA", "Spain", "river"},
            {"ARLON, LUXEMBOURG, BELGIQUE", "Belgium", "continental"},
            {"SYDNEY, NEW SOUTH WALES, AUSTRALLA", "Australia", "river"},
            {"CHELSEA, WALES STREET, ITALV", "Italy", "marine"},
            {"WIEN, OSTERREICH", "Austria", "marine"},
            {"REYKJAVIK, ISLAND", "Iceland", "tundra"},
            {"FLYING FISH COVE, CHRISTMAS ISLAND", "", ""},
            {"LAGOS, NIGERIA", "", ""},
            {"THANK YOU", "", ""},
        }){
            const Place got = place_on_card(QString::fromUtf8(c.text));
            check(got.country == QString::fromLatin1(c.country) && (got.country.isEmpty() || got.usual == bit(of(c.pattern))),
                QString("the postcard '%1' is taken for '%2' (%3)").arg(QString::fromUtf8(c.text), got.country, names(got.usual)));
        }
        check(patterns().size() == 18, "there are 18 patterns");
        check(names(bit(of("highplains")) | bit(of("sun"))) == "High Plains, Sun", "the names of two patterns");
        check(patterns_in_text("OCEAN please, or icy snow") == (bit(of("ocean")) | bit(of("icysnow"))), "the patterns that a text names");
    }

    //  The friend codes.
    const QString text = QString::fromUtf8(
        "Vivillon list 2026\n"
        "1111 2222 3333 Fiji\n"
        "444455556666 - Nederland\n"
        "7777-8888-9999 USA\n"
        "1111 2222 3333 Fiji\n"
        "\n"
        "Player from Portugal, level 48\n"
        "1212 3434 5656\n"
        "sends Ocean every day\n"
        "\n"
        "1234 1234 1234\n"
        "\n"
        "2222 3333 4444 5555 my card\n"
        "9090 8080 7070 6060 5050 4040 Kiribati\n"
        "\n"
        "3131 4141 5151\n"
        "Mauritius\n"
        "6161 7171 8181\n"
        "Japan\n"
    );
    {
        const Codes got = read_codes(text);
        QStringList all;
        for (const Code& code : got.codes){
            all << code.digits + "=" + code.place.country;
        }
        check(all.join(' ') == "111122223333=Fiji 444455556666=Netherlands 777788889999=United States 121234345656=Portugal 123412341234= "
            "909080807070=Kiribati 606050504040=Kiribati 313141415151=Mauritius 616171718181=Japan", "the friend codes of a text: " + all.join(' '));
        check(got.odd == 1, "a number of sixteen digits is no friend code");
        const auto last = [](const std::vector<Code>& codes){
            QStringList out;
            for (const Code& code : codes){
                out << shown(code.digits);
            }
            return out.join(' ');
        };
        check(last(chosen(got.codes, of("ocean"), true)) == "....3333 ....5656 ....7070 ....4040 ....5151 ....1234", "who is asked for Ocean: " + last(chosen(got.codes, of("ocean"), true)));
        check(last(chosen(got.codes, of("ocean"), false)) == "....3333 ....5656 ....7070 ....4040 ....5151", "who is asked for Ocean, with a country only");
        check(last(chosen(got.codes, of("elegant"), false)) == "....8181", "who is asked for Elegant");
        check(fit(got.codes[2], of("ocean")) == Fit::PART, "only a part of the United States gives Ocean");
        check(read_codes("").codes.empty() && read_codes("2026 1234").codes.empty(), "a year is no friend code");
    }

    //  The button of the pin.
    {
        Phone game;
        game.go("gift");
        const cv::Mat img = game.picture();
        const std::optional<Start::Found> open = Start::find_pill_button(img);
        check(open.has_value(), "OPEN is not found on the drawn gift");
        if (open.has_value()){
            const std::optional<Point> pin = pin_button(img, Gifts::Button{open->x, open->y, open->area});
            check(pin.has_value() && close_to(pin->x, pin->y, 1478, 1815, 12, 12), "the button of the pin is not found right of OPEN");
            check(pin.has_value() && !is_pinned(img, *pin), "a white pin is not pinned");
            game.pinned = true;
            check(pin.has_value() && is_pinned(game.picture(), *pin), "a yellow pin is pinned");
        }
        //  Turned back and forth: the lines of a postcard are level again.
        cv::Mat slant(H, W, CV_8UC1, cv::Scalar(0));
        cv::line(slant, cv::Point(400, 1104 + (int)std::lround(484 * std::tan(4.5 * CV_PI / 180))), cv::Point(1368, 1104 - (int)std::lround(484 * std::tan(4.5 * CV_PI / 180))),
            cv::Scalar(255), 3);
        std::vector<cv::Point> points;
        cv::findNonZero(straight(slant) > 128, points);
        check(!points.empty() && cv::boundingRect(points).height < 12, "a postcard at a slant is put level");
    }

    //  The friend requests, on a pretend game.
    const std::vector<Code> codes = chosen(read_codes(text).codes, of("ocean"), true);
    const QStringList wanted{"111122223333", "121234345656", "909080807070", "606050504040", "313141415151", "123412341234"};
    {
        Phone game;
        const Asked got = ask_friends(game, codes, 20);
        check(got.sent == 6 && got.stopped.isEmpty() && game.requests == wanted, "the friend requests: " + game.requests.join(' ') + " / " + game.told.join(" | "));
        check(game.map && game.counts["asked"] == 6, "it ends on the map");
        const Asked again = ask_friends(game, codes, 20);
        check(again.sent == 0 && game.requests.size() == 6, "a code is asked once");
        const bool hidden = std::none_of(game.told.begin(), game.told.end(), [](const QString& line){ return line.contains("11112222") || line.contains("1111 2222"); });
        check(hidden, "a friend code is whole in the log");
    }
    {
        Phone game;
        game.asks = true;
        game.tall = false;
        const Asked got = ask_friends(game, codes, 2);
        check(got.sent == 2 && game.requests == wanted.mid(0, 2), "a question after SEND and a page that has to be scrolled: " + game.told.join(" | ") + " / " + game.kept.join(' '));
        const Asked more = ask_friends(game, codes, 2);
        check(more.sent == 2 && game.requests == wanted.mid(0, 4), "the next run goes on with the codes that are left");
    }
    {
        Phone game;
        game.wrong << wanted[0];
        game.friends_now << wanted[1];
        game.room = 2;
        const Asked got = ask_friends(game, codes, 20);
        check(got.refused == 1 && got.already == 1 && got.sent == 2 && got.limit && game.requests == wanted.mid(2, 2), "codes that are refused, and the limit: " + game.told.join(" | "));
        const Memory memory = load_memory(game);
        check(memory.asked.size() == 4 && memory.asked.count(wanted[4]) == 0, "the code at the limit is not forgotten");
        check(game.map, "it ends on the map after the limit");
    }
    {
        Phone game;
        game.strange = true;
        const Asked got = ask_friends(game, codes, 20);
        check(got.sent == 0 && !got.stopped.isEmpty() && game.requests.isEmpty() && game.kept.contains("g_friend_unknown.png"), "a screen that is not known ends it, with a picture");
        check(load_memory(game).asked.empty() && game.map, "a code that went nowhere is not remembered as asked");
    }

    //  A gift, on the pretend game: visit_friend() of the gifts with the pins in it.
    struct Visit{
        bool as_listed = false;
        Gifts::State state;
    };
    const auto visit = [](Phone& game, Pins& pins){
        game.pins = &pins;
        game.go("list");
        Gifts::Friend pal;
        pal.name = "PRETENDPAL";
        pal.x = 700;
        pal.y = 1200;
        pal.gift = true;
        Visit out;
        out.as_listed = Gifts::visit_friend(game, pal, true, false, out.state);
        return out;
    };
    const auto wish = [](const char* key, bool keep, bool only){
        Wish out;
        out.pattern = of(key);
        out.keep = keep;
        out.only = only;
        return out;
    };
    {
        Phone game;
        Pins pins(wish("continental", true, false));
        const Visit got = visit(game, pins);
        check(got.as_listed && game.opened && game.opened_pinned && game.pin_taps == 1 && pins.pinned() == 1 && got.state.opened.size() == 1,
            "a postcard of the pattern is pinned, then the gift is opened: " + game.told.join(" | "));
        const Memory memory = load_memory(game);
        check(memory.pinned.count("continental") != 0 && memory.friends.count("PRETENDPAL") != 0 && game.counts["postcards"] == 1, "and it is remembered");
        const QStringList says = summary(memory, of("continental"));
        check(says.size() == 2 && says[0].contains("1 postcard") && says[1].contains("PRETENDPAL"), "the summary: " + says.join(" | "));
        const Memory same = from_json(to_json(memory));
        check(same.pinned == memory.pinned && same.friends == memory.friends && same.asked == memory.asked, "the memory is read back as it was written");
        check(game.at == "list", "the visit ends on the friend list");
    }
    {
        Phone game;
        Pins pins(wish("ocean", true, false));
        visit(game, pins);
        check(game.opened && game.pin_taps == 0, "a postcard of another pattern is not pinned, and its gift is opened");
    }
    {
        Phone game;
        Pins pins(wish("ocean", true, true));
        const Visit got = visit(game, pins);
        check(!game.opened && game.pin_taps == 0 && got.state.opened.isEmpty() && got.state.failed.isEmpty() && game.at == "list", "a gift of another pattern is left when it is to be");
    }
    {
        Phone game;
        game.slides_in = 2;
        Pins pins(wish("continental", false, false));
        visit(game, pins);
        check(game.opened && !game.opened_pinned && game.pin_taps == 2 && pins.pinned() == 1, "a postcard that is not kept is taken out again: " + game.told.join(" | "));
    }
    {
        Phone game;
        game.book_full = true;
        Pins pins(wish("continental", true, false));
        visit(game, pins);
        check(game.pin_taps == 1 && pins.pinned() == 0 && game.at == "list", "a full Postcard Book: " + game.told.join(" | "));
        game.opened = false;
        visit(game, pins);
        check(game.pin_taps == 1 && game.opened, "a full Postcard Book is tried once, and the gifts go on");
    }
    {
        Phone game;
        game.place = "SOMEWHERE, UNREADABLE";
        Pins pins(wish("continental", true, true));
        visit(game, pins);
        check(game.opened && game.pin_taps == 0 && game.kept.contains("g_postcard.png"), "a postcard that cannot be read is not pinned, and a picture of it is kept");
    }
    if (failed == 0){
        report << "Vivillon friends: the friend codes, the places, the friend requests and the pins do what they should on a pretend game";
    }
    return failed;
}


}
}
}
}
