/*  AIPlaysAll Pokemon GO Repairs (new screens of the game without a new build)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoRepairs.h.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <opencv2/imgcodecs.hpp>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include "CommonFramework/Globals.h"
#include "AIPlaysAll_PhoneRules.h"
#include "AIPlaysAll_PokemonGoCards.h"
#include "AIPlaysAll_PokemonGoCatch.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoPhone.h"
#include "AIPlaysAll_PokemonGoStart.h"
#include "AIPlaysAll_PokemonGoText.h"
#include "AIPlaysAll_PokemonGoVision.h"
#include "AIPlaysAll_RecognitionTry.h"
#include "AIPlaysAll_Update.h"
#include "AIPlaysAll_PokemonGoRepairs.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Repair{

using Recognition::Area;
using Recognition::Book;
using Recognition::Look;
using Recognition::Repairs;
using Recognition::Spot;
using Recognition::Word;
using Recognition::Words;


namespace{

//  What the bot calls a screen that it does not know, and what a file calls it.
const char* const NOT_KNOWN = "onbekend";
const char* const UNKNOWN = "unknown";

QString name_in_file(const QString& screen){
    return screen == NOT_KNOWN ? QString(UNKNOWN) : screen;
}

//  What the AI may not touch on the phone, a repair may not either (AIPlaysAll_PhoneRules.h). The battles are the person's own choice here.
Android::PhoneRules rules_of_repairs(){
    Android::PhoneRules rules = Android::PhoneRules::all(true);
    rules.no_players = false;
    return rules;
}

//  How the game says besides that a button takes coins (check_recognition.py reads this list).
const char* const COSTS[] = {"EXCHANGE", "COIN", "COINS"};
//  Where things are sold a button whose words are not read is one that sells (check_recognition.py reads this list).
const char* const SELLS[] = {"SHOP", "EXCHANGE"};

//  What a button of a repair may not say.
const std::vector<Recognition::Phrase>& kept_off(){
    static const std::vector<Recognition::Phrase> ALL = []{
        std::vector<Recognition::Phrase> out;
        for (const std::string& words : Android::phone_rule_buttons(rules_of_repairs())){
            out.push_back(Recognition::phrase_of(QString::fromStdString(words)));
        }
        for (const char* word : COSTS){
            out.push_back(Recognition::Phrase{word});
        }
        return out;
    }();
    return ALL;
}

QString refusal(const QString& button, const QString& screen){
    const Recognition::Phrase label = Recognition::phrase_of(button);
    //  (a button without words that are read is taken for one that says yes)
    const QString says = label.isEmpty() ? QString("OK") : button;
    const std::string why = Android::phone_rule_refusal(says.toStdString(), screen.toStdString(), rules_of_repairs());
    if (!why.empty()){
        return QString::fromStdString(why);
    }
    //  Also when a letter of it is read wrong, or two words as one.
    for (const Recognition::Phrase& phrase : kept_off()){
        if (Recognition::is_said(label, phrase)){
            return "a button that says " + phrase.join(' ') + " is kept off";
        }
    }
    if (label.isEmpty()){
        const Recognition::Phrase all = Recognition::phrase_of(screen);
        for (const char* word : SELLS){
            if (Recognition::is_said(all, Recognition::Phrase{word})){
                return QString("nothing is read on the button, and the screen says ") + word;
            }
        }
    }
    return QString();
}

//  What the bot and the repairs go by to keep off a button stays as the game says it: all of it, and a word of it ("POWER").
QString keeping(const QString& read){
    const QString why = refusal(read, QString());
    if (!why.isEmpty()){
        return why;
    }
    const Recognition::Phrase words = Recognition::phrase_of(read);
    for (const Recognition::Phrase& phrase : kept_off()){
        if (Recognition::is_said(phrase, words)){
            return "it is a part of " + phrase.join(' ');
        }
    }
    Nav::Line line;
    for (const QString& word : words){
        line.words.push_back(Nav::Word{word, 0, 0});
    }
    const QStringList danger = Nav::danger_words(Nav::Lines{line});
    return danger.isEmpty() ? QString() : "the program keeps off a button that says " + danger.join(' ');
}

}


const Recognition::Game& game(){
    static const Recognition::Game GAME = []{
        Recognition::Game out;
        out.id = "pokemon-go";
        out.name = "Pokémon GO";
        out.screens = QStringList{
            "areneScreen", "eggScreen", "encounterScreen", "mapScreen", "menusScreen",
            "pokestopScreen", "rewardScreen", "rocketScreen", "summaryScreen", UNKNOWN,
        };
        out.moments = QStringList{AT_START, IN_MENUS};
        out.play_screens = QStringList{"mapScreen", "encounterScreen", "pokestopScreen"};
        out.buttons = {{"green", ""}, {"orange", ""}, {"x", "CLOSE"}};
        for (const char* name : {"sight.pokemon", "sight.weak", "sight.tile", "sight.vote"}){
            out.numbers[name] = Recognition::Game::Range{0.05, 0.95};
        }
        out.numbers["class.sure"] = Recognition::Game::Range{0.2, 0.95};
        out.refuses = refusal;
        out.keeps = keeping;
        return out;
    }();
    return GAME;
}


//  ---- what is read

namespace{

double part(double value, int whole){
    return whole > 0 ? value / whole : 0;
}

Words words_of(const Nav::Lines& lines, int width, int height){
    Words out;
    int number = 0;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& word : line.words){
            out.push_back(Word{word.text, Spot{part(word.x, width), part(word.y, height)}, number});
        }
        number++;
    }
    return out;
}

}

Words read(const cv::Mat& img, const Reading& reading){
    const Nav::Lines lines = reading.page(img);
    Words out = words_of(lines, img.cols, img.rows);
    int line = (int)lines.size();
    for (const Vision::Button& button : Vision::wide_buttons(img)){
        const cv::Mat picture = Flow::label_picture(img, button);
        const QStringList label = picture.empty() ? QStringList() : reading.line(picture).split(' ', Qt::SkipEmptyParts);
        const Recognition::Phrase phrase = Recognition::phrase_of(label.join(' '));
        if (phrase.isEmpty()){
            continue;
        }
        const Area area{button.x0, button.y0 - 0.01, button.x1, button.y1 + 0.01};
        Words there;
        std::copy_if(out.begin(), out.end(), std::back_inserter(there), [&](const Word& word){ return area.holds(word.at); });
        if (!Recognition::find_phrase(there, phrase).empty()){
            continue;
        }
        const double y = (button.y0 + button.y1) / 2;
        for (qsizetype i = 0; i < label.size(); i++){
            const double x = button.x0 + (button.x1 - button.x0) * ((double)i + 1) / ((double)label.size() + 1);
            out.push_back(Word{label[i], Spot{x, y}, line});
        }
        line++;
    }
    return out;
}

bool say(Repairs& repairs, Nav::Lines& lines, int width, int height){
    Words words = words_of(lines, width, height);
    if (!repairs.say(words)){
        return false;
    }
    std::vector<std::vector<Nav::Word>> now(lines.size());
    for (const Word& word : words){
        now[(size_t)word.line].push_back(Nav::Word{word.text, (int)std::lround(word.at.x * width), (int)std::lround(word.at.y * height)});
    }
    for (size_t i = 0; i < lines.size(); i++){
        QStringList before;
        for (const Nav::Word& word : lines[i].words){
            before << word.text;
        }
        QStringList after;
        for (const Nav::Word& word : now[i]){
            after << word.text;
        }
        if (before != after){
            lines[i].text = after.join(' ');
            lines[i].words = std::move(now[i]);
        }
    }
    return true;
}

QString say(Repairs& repairs, const QString& line){
    Words words;
    for (const QString& text : line.split(' ', Qt::SkipEmptyParts)){
        words.push_back(Word{text, Spot{0.5, 0.5}, 0});
    }
    if (!repairs.say(words)){
        return line;
    }
    QStringList out;
    for (const Word& word : words){
        out << word.text;
    }
    return out.join(' ');
}


//  ---- what is seen

std::optional<Spot> find_button(const cv::Mat& img, const QString& kind){
    if (img.empty()){
        return std::nullopt;
    }
    if (kind == "x"){
        const std::optional<Vision::Spot> x = Cards::round_x(img);
        return x.has_value() ? std::optional<Spot>(Spot{x->x, x->y}) : std::nullopt;
    }
    for (const Vision::Button& button : Vision::wide_buttons(img)){
        if (button.color == kind){
            const Vision::Spot at = Vision::button_spot(button);
            return Spot{at.x, at.y};
        }
    }
    if (kind == "green"){
        if (const std::optional<Start::Found> pill = Start::find_pill_button(img, img.rows / 2)){
            return Spot{part(pill->x, img.cols), part(pill->y, img.rows)};
        }
    }
    return std::nullopt;
}

bool card(Repairs& repairs, Look& look, const QString& screen, Recognition::Hands& hands){
    return repairs.card(look, name_in_file(screen), hands);
}

std::pair<QString, double> screen(Repairs& repairs, Look& look, const std::pair<QString, double>& said){
    if (const std::optional<QString> is = repairs.screen(look)){
        return *is == UNKNOWN ? std::make_pair(QString(NOT_KNOWN), 0.0) : std::make_pair(*is, 1.0);
    }
    //  (a ball that is ready to be thrown says more than the classifier: that answer is not measured again)
    const std::pair<QString, double> seen = Catch::believed(said, look.img());
    if (seen != said){
        return seen;
    }
    //  (the bot itself asks for TH_CLASS everywhere: what is sure enough by the repairs is brought there)
    const double sure = repairs.number("class.sure", Catch::TH_CLASS);
    if (said.second >= sure){
        return {said.first, std::max(said.second, Catch::TH_CLASS)};
    }
    return sure > Catch::TH_CLASS ? Catch::believed({said.first, 0.0}, look.img()) : said;
}

Brain::Thresholds thresholds(const Repairs& repairs, const Brain::Thresholds& usual){
    Brain::Thresholds out;
    out.pokemon = repairs.number("sight.pokemon", usual.pokemon);
    out.weak = repairs.number("sight.weak", usual.weak);
    out.tile = repairs.number("sight.tile", usual.tile);
    out.vote = repairs.number("sight.vote", usual.vote);
    return out;
}


//  ---- the repairs of a run

namespace{

Recognition::KeeperOptions keeper_options(const QString& folder, std::function<void(const QString&, bool)> log){
    Recognition::KeeperOptions options;
    options.game = game();
    options.folder = folder.isEmpty() ? QString() : folder + "/recognition";
    options.build = build_of_this_program(QString::fromStdString(PROGRAM_BUILD));
    options.in_the_program = Recognition::built_in(game().id);
    options.fetch = Recognition::fetch_repairs();
    options.log = std::move(log);
    return options;
}

}

Kit::Kit(const QString& folder, std::function<void(const QString&, bool)> log)
    : m_keeper(keeper_options(folder, log))
    , m_repairs(
        game(),
        [this]{ return m_keeper.book(); },
        [log](const QString& line){
            if (log){
                log(line, false);
            }
        },
        []{ return Phone::now_seconds(); }
    )
{}


//  ---- "--recognition-try"

namespace{

const char* const TRY_OPTION = "--recognition-try";

QString at_text(const Spot& at){
    return QString("(%1, %2)").arg(at.x, 0, 'f', 3).arg(at.y, 0, 'f', 3);
}

//  Hands that only say what they would do.
class Said : public Recognition::Hands{
public:
    QStringList done;
    void repair_tap(const Spot& at) override{ done << "tap " + at_text(at); }
    void repair_back() override{ done << "back"; }
    std::optional<Spot> repair_button(const cv::Mat& img, const QString& kind) override{ return find_button(img, kind); }
};

void try_picture(const QString& path, const Book& book, const Text::Reader& reader, QStringList& out){
    out << "" << "== " + QFileInfo(path).fileName();
    QFile file(path);
    const QByteArray data = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    const cv::Mat loaded = data.isEmpty() ? cv::Mat()
        : cv::imdecode(cv::Mat(1, (int)data.size(), CV_8UC1, const_cast<char*>(data.constData())), cv::IMREAD_COLOR);
    if (loaded.empty()){
        out << "   it cannot be read as a picture";
        return;
    }
    const cv::Mat img = Phone::canvas_of(loaded);
    out << QString("   %1 x %2; the places are parts of the picture (0 to 1)").arg(loaded.cols).arg(loaded.rows);
    const Reading reading{
        [&](const cv::Mat& page){ return reader.lines(page, 0, std::nullopt, 0.6); },
        [&](const cv::Mat& line){ return reader.line(line, 1); },
    };
    Look look(img, [&]{ return read(img, reading); });

    int line = -1;
    QStringList words;
    const auto end_line = [&]{
        if (!words.isEmpty()){
            out << "   reads " + words.join("  ");
        }
        words.clear();
    };
    for (const Word& word : look.words()){
        if (word.line != line){
            end_line();
            line = word.line;
        }
        words << word.text + " " + at_text(word.at);
    }
    end_line();
    for (const auto& kind : game().buttons){
        if (const std::optional<Spot> at = find_button(img, kind.first)){
            out << "   button \"" + kind.first + "\" at " + at_text(*at);
        }
    }

    const auto fits = [&](const Recognition::Repair& repair, const Recognition::When& when){
        QStringList misses;
        if (look.fits(when, &misses)){
            return true;
        }
        out << QString("   \"%1\" does not fit: %2").arg(repair.id, misses.join("; "));
        return false;
    };
    for (const Recognition::Card& card : book.cards){
        if (!fits(card, card.when)){
            continue;
        }
        const std::shared_ptr<Book> only = std::make_shared<Book>();
        only->cards.push_back(card);
        QStringList lines;
        Repairs repairs(game(), [&]{ return only; }, [&](const QString& text){ lines << text; }, []{ return 0.0; });
        Said hands;
        (void)repairs.card(look, card.on.value(0, UNKNOWN), hands);
        out << QString("   \"%1\" FITS: %2").arg(card.id, hands.done.isEmpty() ? QString("nothing is touched") : hands.done.join(", "));
        for (const QString& text : lines){
            out << "      " + text;
        }
    }
    for (const Recognition::Screen& screen : book.screens){
        if (fits(screen, screen.when)){
            out << QString("   \"%1\" FITS: this is the screen %2").arg(screen.id, screen.is);
        }
    }
    for (const Recognition::Place& place : book.places){
        if (!fits(place, place.when)){
            continue;
        }
        const std::shared_ptr<Book> only = std::make_shared<Book>();
        only->places.push_back(place);
        QStringList lines;
        Repairs repairs(game(), [&]{ return only; }, [&](const QString& text){ lines << text; }, []{ return 0.0; });
        const Spot middle{(place.from.x0 + place.from.x1) / 2, (place.from.y0 + place.from.y1) / 2};
        const bool goes = repairs.place(look, middle).has_value();
        out << QString("   \"%1\" FITS: touches from %2 to %3 %4 %5 (it says \"%6\")").arg(
            place.id, at_text(Spot{place.from.x0, place.from.y0}), at_text(Spot{place.from.x1, place.from.y1}),
            goes ? "go to" : "are not made, for nothing may touch", at_text(place.to), look.around(place.to, game().touch_width, game().touch_height));
        for (const QString& text : goes ? QStringList() : lines){
            out << "      " + text;
        }
    }
    for (const Recognition::Said& said : book.said){
        const std::shared_ptr<Book> only = std::make_shared<Book>();
        only->said.push_back(said);
        Repairs repairs(game(), [&]{ return only; }, [](const QString&){}, []{ return 0.0; });
        Words now = look.words();
        if (repairs.say(now)){
            out << QString("   \"%1\" FITS: %2 is read as %3").arg(said.id, said.read.join(' '), said.means.join(' '))
                + (said.with.empty() ? "" : " (not on a button that the program reads by itself: \"with\" is not on it)");
            continue;
        }
        QStringList misses;
        if (Recognition::find_phrase(look.words(), said.read).empty()){
            misses << "\"" + said.read.join(' ') + "\" is not read";
        }
        for (const Recognition::Phrase& phrase : said.with){
            if (Recognition::find_phrase(look.words(), phrase).empty()){
                misses << "\"" + phrase.join(' ') + "\" of \"with\" is not read";
            }
        }
        out << QString("   \"%1\" does not fit: %2").arg(said.id, misses.isEmpty() ? "\"" + said.read.join(' ') + "\" is not on one line" : misses.join("; "));
    }
}

//  What a number is without the repairs.
double usual_number(const QString& name){
    const Brain::Thresholds usual = Brain::default_thresholds();
    return name == "sight.pokemon" ? usual.pokemon : name == "sight.weak" ? usual.weak : name == "sight.tile" ? usual.tile
        : name == "sight.vote" ? usual.vote : Catch::TH_CLASS;
}

}

}
}


bool is_recognition_try(int argc, char** argv){
    return argc > 1 && std::strcmp(argv[1], PokemonGo::Repair::TRY_OPTION) == 0;
}

int run_recognition_try(int argc, char** argv){
    using namespace PokemonGo;
    using namespace PokemonGo::Repair;
    if (argc < 3){
        std::cout << "How to use it: " << TRY_OPTION << " <file.json> [picture...]" << std::endl;
        return 2;
    }
    QCoreApplication application(argc, argv);
    const QStringList arguments = QCoreApplication::arguments();
    const QString path = QFileInfo(arguments.value(2)).absoluteFilePath();
    QStringList out;
    QString error;
    std::optional<Book> book;
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)){
        book = Recognition::read_book(file.readAll(), game(), 0, error);
    }else{
        error = "it cannot be opened";
    }
    if (book.has_value()){
        out << QFileInfo(path).fileName() + ": " + book->about();
        for (const QString& line : book->left_out){
            out << "   LEFT OUT " + line;
        }
        for (const Recognition::Number& number : book->numbers){
            out << QString("   \"%1\": %2 is %3 (without it %4)").arg(number.id, number.name).arg(number.value).arg(usual_number(number.name));
        }
        const Text::Reader reader{QString()};
        if (arguments.size() > 3 && !reader.available()){
            out << "   Tesseract is not installed: nothing is read on the pictures (and a repair touches nothing then)";
        }
        for (const QString& picture : arguments.mid(3)){
            try{
                try_picture(picture, *book, reader, out);
            }catch (const std::exception& e){
                out << QString("   that went wrong: ") + QString::fromUtf8(e.what());
            }
        }
    }else{
        out << QFileInfo(path).fileName() + " cannot be used: " + error;
    }
    const QByteArray text = (out.join('\n') + "\n").toUtf8();
    std::cout << text.toStdString() << std::flush;
    //  (on Windows a program with a window has no console: the same in a file)
    QFile report(path + ".txt");
    if (report.open(QIODevice::WriteOnly)){
        report.write(text);
    }
    return book.has_value() && book->left_out.isEmpty() ? 0 : 1;
}


}
}
