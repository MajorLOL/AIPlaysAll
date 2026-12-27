/*  AIPlaysAll Arknights: the tests of the list of the operators, with a made-up game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_ArknightsPlay.h"
#include "AIPlaysAll_ArknightsOperators.h"
#include "AIPlaysAll_PhoneGamePretend.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace PhoneGame;

namespace{


//  The home screen and the Operator page: two rows of cards that move to the left and to the right.
class PretendOperators : public PretendGame{
public:
    static constexpr int WIDTH = 1600;
    static constexpr int HEIGHT = 720;
    static constexpr int CARD = 210;

    struct Card{
        QString name;               //  as it is read
        QString level;
        bool tiny = false;         //  only read when its part of the screen is read by itself
    };

    PretendOperators()
        : PretendGame(WIDTH, HEIGHT)
    {}

    bool opened = false;
    bool opens = true;
    std::vector<Card> cards;        //  a column of two at a time
    int scrolled = 0;               //  in pixels
    double speed = 1;               //  how far the list goes for a swipe
    bool level_at_the_right = false;
    int swipes = 0;

    int most() const{
        return std::max(0, ((int)cards.size() + 1) / 2 * CARD - WIDTH + 60);
    }

    std::vector<Item> on_page(bool tiny){
        std::vector<Item> ret;
        const auto text = [&](const QString& words, int x, int y){
            const int w = std::max(24, (int)words.size() * 10);
            ret.push_back(Item{words, QRect(x - w / 2, y - 12, w, 24), nullptr});
        };
        for (size_t i = 0; i < cards.size(); i++){
            const Card& card = cards[i];
            const int left = 20 + (int)(i / 2) * CARD - scrolled;
            const int bottom = i % 2 == 0 ? 370 : 680;
            text(card.level, level_at_the_right ? left + 190 : left + 30, bottom - 60);
            if (i % 3 == 0){
                text("7", left + 170, bottom - 110);        //  the rank of the skills
            }
            if (card.tiny && !tiny){
                continue;
            }
            const qsizetype space = card.name.size() > 14 ? card.name.lastIndexOf(' ') : -1;
            if (space > 0){
                text(card.name.left(space), left + 100, bottom - 26);
                text(card.name.mid(space + 1), left + 100, bottom);
            }else{
                text(card.name, left + 100, bottom);
            }
        }
        //  What the edge of the screen cuts off is not read.
        std::erase_if(ret, [](const Item& one){ return one.text.isEmpty() || one.box.left() < 0 || one.box.right() >= WIDTH; });
        return ret;
    }

    virtual std::vector<Item> shows() override{
        std::vector<Item> ret;
        if (opened){
            ret = on_page(false);
            ret.push_back(item("Level", 0.7, 0.03));
            return ret;
        }
        for (const char* word : {"Terminal", "Squads", "Store", "Recruit", "Missions", "Friends", "Base"}){
            ret.push_back(item(word, 0.1 + 0.1 * (double)ret.size(), 0.45));
        }
        ret.push_back(item("Operator", 0.82, 0.45, [this]{ opened = opens; }));
        return ret;
    }
    //  Every pixel says where it is, so that a part of the picture can be read by itself.
    virtual QImage picture() override{
        clock += 0.3;
        QImage image(WIDTH, HEIGHT, QImage::Format_RGB32);
        for (int y = 0; y < HEIGHT; y++){
            QRgb* line = (QRgb*)image.scanLine(y);
            for (int x = 0; x < WIDTH; x++){
                line[x] = qRgb(x / 64, x % 64, y / 12);
            }
        }
        return image;
    }
    virtual std::vector<TextLine> read(const QImage& picture) override{
        if (picture.width() == WIDTH){
            return PretendGame::read(picture);
        }
        const QRgb corner = picture.pixel(0, 0);
        const QRect part(qRed(corner) * 64 + qGreen(corner), qBlue(corner) * 12, picture.width(), picture.height());
        std::vector<TextLine> ret;
        for (const Item& one : on_page(true)){
            if (part.contains(one.box)){
                TextLine line;
                line.text = one.text;
                line.box = one.box.translated(-part.topLeft());
                ret.push_back(std::move(line));
            }
        }
        return ret;
    }
    virtual void swipe(int x1, int, int x2, int, int) override{
        swipes++;
        scrolled = std::clamp(scrolled + (int)std::lround((x1 - x2) * speed), 0, most());
    }
};


class Test_ArknightsOperators : public UnitTest{
public:
    Test_ArknightsOperators()
        : UnitTest("AIPlaysAll::Arknights - the list of the operators on a made-up phone")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  Who there is.
        std::set<std::string> names;
        for (const OperatorFact& one : operator_facts()){
            names.insert(one.name);
            check(one.stars >= 1 && one.stars <= 6, std::string("stars of ") + one.name);
            check(!QString::fromUtf8(one.name).contains(',') && !QString::fromUtf8(one.name).contains('"'), std::string("a name that breaks the table: ") + one.name);
        }
        check(names.size() == operator_facts().size() && names.contains("Amiya") && names.contains("Młynar") && names.contains("W"), "every name once");

        //  What a level says about the Elite phase.
        check(proven_elite(6, 81) == 2 && proven_elite(5, 71) == 2 && proven_elite(4, 61) == 2 && proven_elite(3, 41) == 1, "the last phase");
        check(!proven_elite(6, 80) && !proven_elite(5, 60) && !proven_elite(4, 45) && !proven_elite(3, 40), "what can be more than one phase");
        check(proven_elite(2, 30) == 0 && proven_elite(1, 1) == 0 && !proven_elite(2, 31) && !proven_elite(6, 0), "1 and 2 stars, and levels that there are not");

        const auto fact = [&](size_t i) -> const OperatorFact&{ return operator_facts()[i * 37 % operator_facts().size()]; };
        const auto level_of = [&](size_t i){ return 1 + (int)(i * 23) % highest_level(fact(i).stars); };
        const auto fill = [&](PretendOperators& game, size_t many){
            for (size_t i = 0; i < many; i++){
                game.cards.push_back({QString::fromUtf8(fact(i).name), QString::number(level_of(i))});
            }
        };
        const auto run_list = [&](PretendOperators& game, int& events){
            events = 0;
            PlayOptions options;
            options.happened = [&](Event event){ events += event == Event::OPERATOR ? 1 : 0; };
            ArknightsPlayer player(game, options);
            return player.read_operators();
        };
        int events = 0;

        for (const double speed : {1., 3.3}){
            //  The page stands somewhere in the middle when it opens. The second time the list flies on past a whole screen.
            const std::string where = speed > 1 ? " (a list that flies on)" : "";
            PretendOperators game;
            game.speed = speed;
            fill(game, 61);
            game.scrolled = 1500;
            game.cards[4].name = "?#~";                 //  can not be read at all
            game.cards[33].name = "%&";
            game.cards[34].level = "";                  //  a card without a level
            game.cards[9].tiny = true;                 //  read on a second look
            game.cards[21].level = "LV" + game.cards[21].level;
            game.cards[50] = {"", ""};                  //  neither a name nor a level: a hole in the row
            const OperatorList list = run_list(game, events);
            check(list.operators.size() == 58 && events == 58, "everyone who can be read, once" + where + ": " + std::to_string(list.operators.size()));
            check(list.not_read == 3, "and the others are counted" + where + ": " + std::to_string(list.not_read) + " near " + list.near_those.join(", ").toStdString());
            std::map<std::string, const OperatorEntry*> by_name;
            for (const OperatorEntry& one : list.operators){
                by_name[one.who->name] = &one;
            }
            for (size_t i = 0; i < 61; i++){
                const OperatorFact& who = fact(i);
                const auto it = by_name.find(who.name);
                if (i == 4 || i == 33 || i == 50){
                    check(it == by_name.end(), std::string("not read, so not on the list: ") + who.name);
                    continue;
                }
                if (it == by_name.end()){
                    check(false, std::string("missing: ") + who.name + where);
                    continue;
                }
                const int level = i == 34 ? 0 : level_of(i);        //  (0: none)
                const int listed = it->second->level.value_or(0);
                check(listed == level, std::string("the level of ") + who.name + where + ": " + std::to_string(listed) + " in place of " + std::to_string(level));
                if (level > 0){
                    check(it->second->elite == proven_elite(who.stars, level), std::string("the phase of ") + who.name);
                }
            }
            check(list.operators.size() > 2 && list.operators[0].who == &fact(0) && list.operators[1].who == &fact(1) && list.operators[2].who == &fact(2), "in the order of the page" + where);
            check(game.swipes < 80, "it stops at the end: " + std::to_string(game.swipes));
        }
        {   //  All of them, so that every name is read as that name.
            PretendOperators game;
            for (const OperatorFact& one : operator_facts()){
                game.cards.push_back({QString::fromUtf8(one.name), "30"});
            }
            const OperatorList list = run_list(game, events);
            check(list.operators.size() == operator_facts().size() && list.not_read == 0, "every operator that there is: " + std::to_string(list.operators.size()) + ", not read " + std::to_string(list.not_read));
        }
        //  A level that belongs to the card beside it must not come on the list. Seen from a name before the first level, or
        //  (when that name was not read) from levels that those operators can not have.
        for (const bool first_unread : {false, true}){
            const std::string where = first_unread ? " (the first names not read)" : "";
            PretendOperators game;
            game.level_at_the_right = true;
            if (first_unread){
                fill(game, 41);
                game.cards[0].name = game.cards[1].name = "?#~";
            }else{
                for (size_t i = 0; i < 41; i++){
                    game.cards.push_back({QString::fromUtf8(operator_facts()[i].name), QString::number(20 + i)});
                }
            }
            const OperatorList list = run_list(game, events);
            check(list.operators.size() == (first_unread ? 39 : 41), "the levels stand somewhere else, the names are read" + where + ": " + std::to_string(list.operators.size()));
            check(std::none_of(list.operators.begin(), list.operators.end(), [](const OperatorEntry& one){ return one.level.has_value(); }), "no level then" + where);
            check(game.notes.join(" / ").contains("The levels do not fit"), "and it says so" + where);
        }
        {   //  Few of them, and a page that does not open.
            PretendOperators game;
            fill(game, 5);
            const OperatorList list = run_list(game, events);
            check(list.operators.size() == 5 && list.not_read == 0 && game.swipes < 12, "a new player");
            PretendOperators closed;
            closed.opens = false;
            bool failed = false;
            try{
                run_list(closed, events);
            }catch (const PartFailed& part){
                failed = part.why.contains("The Operator page");
            }
            check(failed, "a page that does not open");
        }

        //  The files.
        OperatorList list;
        list.operators.push_back({&operator_facts()[0], 85, 2});
        const auto accent = std::find_if(operator_facts().begin(), operator_facts().end(), [](const OperatorFact& one){ return std::string(one.name) == "Młynar"; });
        list.operators.push_back({&*accent, std::nullopt, std::nullopt});
        list.not_read = 2;
        check(operators_csv(list) == QByteArray("Name,Stars,Class,Elite,Level\r\nAak,6,Specialist,2,85\r\nMłynar,6,Guard,,\r\n"), "the table: " + operators_csv(list).toStdString());
        QTemporaryDir folder;
        const QString saved = save_operators(list, folder.filePath("Arknights"), QDateTime(QDate(2026, 12, 27), QTime(8, 5, 9)));
        check(saved.endsWith("Arknights/Operators-20261227-080509"), "where it is saved: " + saved.toStdString());
        QFile csv(saved + ".csv");
        check(csv.open(QIODevice::ReadOnly) && csv.readAll() == operators_csv(list), "the table is saved");
        QFile json(saved + ".json");
        check(json.open(QIODevice::ReadOnly), "the other file is saved");
        const QJsonObject object = QJsonDocument::fromJson(json.readAll()).object();
        const QJsonArray operators = object["operators"].toArray();
        check(object["cards_not_read"].toInt() == 2 && operators.size() == 2, "what is in it");
        check(operators[0].toObject()["level"].toInt() == 85 && operators[0].toObject()["elite"].toInt() == 2, "a level and a phase");
        check(operators[1].toObject()["name"].toString() == QString::fromUtf8("Młynar") && operators[1].toObject()["level"].isNull() && operators[1].toObject()["elite"].isNull(), "nothing where nothing is known");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


}   //  namespace


void add_tests_ArknightsOperators(UnitTestDatabase& database){
    database.add<Test_ArknightsOperators>();
}


}
}
}
