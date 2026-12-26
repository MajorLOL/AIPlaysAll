/*  AIPlaysAll Recognition (repairs of what a program knows of the screens of a game, as data)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_Recognition.h.
 *
 */

#include <algorithm>
#include <cmath>
#include <utility>
#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include "AIPlaysAll_Update.h"
#include "AIPlaysAll_Recognition.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Recognition{


//  ---- the words

QString plain(const QString& word){
    QString out;
    for (const QChar c : word.normalized(QString::NormalizationForm_D)){
        if (c.isLetterOrNumber()){                  //  (the accents are marks of their own now, and left out)
            out += c.toUpper();
        }
    }
    return out;
}

namespace{

//  The words of a text. Every kind of white space is between two words, also the one that does not break a line.
QStringList words_in(const QString& text){
    static const QRegularExpression space("\\s+", QRegularExpression::UseUnicodePropertiesOption);
    return text.split(space, Qt::SkipEmptyParts);
}

}

Phrase phrase_of(const QString& text){
    Phrase out;
    for (const QString& word : words_in(text)){
        const QString p = plain(word);
        if (!p.isEmpty()){
            out << p;
        }
    }
    return out;
}

namespace{

//  How many letters differ, one is missing or one is too many (Levenshtein). Stops counting above `most`.
int mistakes(const QString& a, const QString& b, int most){
    const int n = (int)a.size();
    const int m = (int)b.size();
    if (std::abs(n - m) > most){
        return most + 1;
    }
    std::vector<int> row((size_t)m + 1);
    for (int j = 0; j <= m; j++){
        row[(size_t)j] = j;
    }
    for (int i = 1; i <= n; i++){
        int corner = row[0];
        row[0] = i;
        for (int j = 1; j <= m; j++){
            const int up = row[(size_t)j];
            const int same = corner + (a[i - 1] == b[j - 1] ? 0 : 1);
            row[(size_t)j] = std::min({same, up + 1, row[(size_t)j - 1] + 1});
            corner = up;
        }
    }
    return row[(size_t)m];
}

int letters(const QStringList& words){
    int out = 0;
    for (const QString& word : words){
        out += (int)word.size();
    }
    return out;
}

}

bool same_word(const QString& read, const QString& meant){
    if (read == meant){
        return true;
    }
    const int most = meant.size() >= 10 ? 2 : meant.size() >= 6 ? 1 : 0;
    return most > 0 && mistakes(read, meant, most) <= most;
}

bool is_said(const Phrase& read, const Phrase& phrase){
    const qsizetype length = phrase.size();
    if (length == 0){
        return false;
    }
    for (qsizetype i = 0; i + length <= read.size(); i++){
        bool there = true;
        for (qsizetype k = 0; k < length && there; k++){
            there = same_word(read[i + k], phrase[k]);
        }
        if (there){
            return true;
        }
    }
    const QString one = phrase.join(QString());
    return length > 1 && std::any_of(read.begin(), read.end(), [&](const QString& word){ return same_word(word, one); });
}

std::vector<std::pair<size_t, size_t>> find_phrase(const Words& words, const Phrase& phrase){
    std::vector<std::pair<size_t, size_t>> out;
    if (phrase.isEmpty()){
        return out;
    }
    std::vector<std::pair<QString, size_t>> said;       //  (what has no letters is not in the way)
    for (size_t i = 0; i < words.size(); i++){
        QString p = plain(words[i].text);
        if (!p.isEmpty()){
            said.emplace_back(std::move(p), i);
        }
    }
    const size_t length = (size_t)phrase.size();
    for (size_t i = 0; i + length <= said.size();){
        bool there = true;
        for (size_t k = 0; k < length && there; k++){
            there = same_word(said[i + k].first, phrase[(qsizetype)k]);
        }
        if (there){
            out.emplace_back(said[i].second, said[i + length - 1].second);
            i += length;
        }else{
            i++;
        }
    }
    return out;
}


//  ---- the picture

void color_at(const cv::Mat& img, const Spot& at, int color[3]){
    color[0] = color[1] = color[2] = 0;
    if (img.empty() || img.type() != CV_8UC3){
        return;
    }
    const int reach = std::max(1, img.cols / 200);
    const int x = std::clamp((int)std::lround(at.x * img.cols), 0, img.cols - 1);
    const int y = std::clamp((int)std::lround(at.y * img.rows), 0, img.rows - 1);
    const int x0 = std::max(0, x - reach);
    const int y0 = std::max(0, y - reach);
    const int x1 = std::min(img.cols, x + reach + 1);
    const int y1 = std::min(img.rows, y + reach + 1);
    const cv::Scalar mean = cv::mean(img(cv::Rect(x0, y0, x1 - x0, y1 - y0)));
    for (int i = 0; i < 3; i++){
        color[i] = (int)std::lround(mean[2 - i]);       //  (BGR)
    }
}

const Words& Look::words(){
    if (!m_words.has_value()){
        m_words = m_read ? m_read() : Words();
    }
    return *m_words;
}

QString Look::text(){
    QStringList out;
    for (const Word& word : words()){
        out << word.text;
    }
    return out.join(' ');
}

bool Look::colors_fit(const When& when, QStringList* misses) const{
    bool fit = !m_img.empty();
    for (const Pixel& pixel : when.pixels){
        int color[3];
        color_at(m_img, pixel.at, color);
        bool same = true;
        for (int i = 0; i < 3; i++){
            same = same && std::abs(color[i] - pixel.color[i]) <= pixel.off;
        }
        if (same){
            continue;
        }
        fit = false;
        if (misses == nullptr){
            return false;
        }
        *misses << QString("the colour at (%1, %2) is [%3, %4, %5], not [%6, %7, %8]").arg(pixel.at.x).arg(pixel.at.y)
            .arg(color[0]).arg(color[1]).arg(color[2]).arg(pixel.color[0]).arg(pixel.color[1]).arg(pixel.color[2]);
    }
    return fit;
}

namespace{

Words in_area(const Words& words, const Area& area){
    Words out;
    for (const Word& word : words){
        if (area.holds(word.at)){
            out.push_back(word);
        }
    }
    return out;
}

}

bool Look::fits(const When& when, QStringList* misses){
    bool fit = colors_fit(when, misses);                //  (first: it costs next to nothing)
    if (!fit && misses == nullptr){
        return false;
    }
    if (when.words.empty() && when.not_words.empty()){
        return fit;
    }
    const Words said = in_area(words(), when.area);
    for (const bool wanted : {true, false}){
        for (const Phrase& phrase : wanted ? when.words : when.not_words){
            if (find_phrase(said, phrase).empty() != wanted){
                continue;
            }
            fit = false;
            if (misses == nullptr){
                return false;
            }
            *misses << QString("\"%1\" is %2").arg(phrase.join(' '), wanted ? "not read" : "read as well");
        }
    }
    return fit;
}

QString Look::around(const Spot& at, double width, double height){
    Area box;
    box.x0 = std::clamp(at.x - width / 2, 0.0, std::max(0.0, 1.0 - width));
    box.y0 = std::clamp(at.y - height / 2, 0.0, std::max(0.0, 1.0 - height));
    box.x1 = box.x0 + width;
    box.y1 = box.y0 + height;
    QStringList out;
    for (const Word& word : in_area(words(), box)){
        out << word.text;
    }
    return out.join(' ');
}

std::optional<Spot> Look::find(const Phrase& phrase, const Area& area){
    const Words said = in_area(words(), area);
    std::optional<Spot> lowest;
    for (const std::pair<size_t, size_t>& range : find_phrase(said, phrase)){
        Spot middle;
        for (size_t i = range.first; i <= range.second; i++){
            middle.x += said[i].at.x;
            middle.y += said[i].at.y;
        }
        const double count = (double)(range.second - range.first + 1);
        middle.x /= count;
        middle.y /= count;
        if (!lowest.has_value() || middle.y > lowest->y){
            lowest = middle;
        }
    }
    return lowest;
}


//  ---- the file

QString Book::about() const{
    return QString("number %1 of %2 (%3 repair%4)").arg(number).arg(date).arg(size()).arg(size() == 1 ? "" : "s");
}

Book joined(const Book& own, const Book& book){
    Book out = own;
    out.number = book.number;
    out.date = book.date;
    out.done += book.done;
    out.left_out += book.left_out;
    out.cards.insert(out.cards.end(), book.cards.begin(), book.cards.end());
    out.said.insert(out.said.end(), book.said.begin(), book.said.end());
    out.screens.insert(out.screens.end(), book.screens.begin(), book.screens.end());
    out.places.insert(out.places.end(), book.places.begin(), book.places.end());
    out.numbers.insert(out.numbers.end(), book.numbers.begin(), book.numbers.end());
    return out;
}

namespace{

//  What cannot be read of a repair; it is left out then.
struct Wrong{
    QString why;
};

constexpr int MOST_REPAIRS = 200;
constexpr int MOST_CONDITIONS = 16;
constexpr int MOST_LETTERS = 300;
constexpr double APART = 0.02;                          //  two colours nearer to each other than this are one place

//  The log is shown as a text with markup: a file that came from elsewhere has no part in that.
bool is_plain_text(const QString& text){
    return std::all_of(text.begin(), text.end(), [](const QChar c){
        const QChar::Category kind = c.category();
        return c != '<' && kind != QChar::Other_Control && kind != QChar::Other_Format && kind != QChar::Separator_Line && kind != QChar::Separator_Paragraph;
    });
}

//  A name of the file as it goes into a message.
QString shown(const QString& name){
    static const QRegularExpression other("[^A-Za-z0-9_.-]");
    return name.left(40).replace(other, "?");
}

QString text_of(const QJsonObject& o, const char* key, int most = 80){
    const QJsonValue v = o.value(QLatin1String(key));
    const QString text = v.toString().trimmed();
    if (!v.isString() || text.isEmpty() || text.size() > most){
        throw Wrong{QString("\"%1\" is not a text of 1 to %2 letters").arg(key).arg(most)};
    }
    if (!is_plain_text(text)){
        throw Wrong{QString("\"%1\" has a sign in it that does not belong in a text").arg(key)};
    }
    return text;
}

double number_of(const QJsonValue& v, double low, double high, const QString& what){
    const double d = v.toDouble();
    if (!v.isDouble() || !std::isfinite(d) || d < low || d > high){
        throw Wrong{QString("%1 is not a number from %2 to %3").arg(what).arg(low).arg(high)};
    }
    return d;
}

QJsonArray list_of(const QJsonValue& v, int least, int most, const QString& what){
    const QJsonArray list = v.toArray();
    if (!v.isArray() || list.size() < least || list.size() > most){
        throw Wrong{least == most ? QString("%1 is not a list of %2").arg(what).arg(least)
                                  : QString("%1 is not a list of %2 to %3").arg(what).arg(least).arg(most)};
    }
    return list;
}

Spot spot_of(const QJsonValue& v, const QString& what){
    const QJsonArray list = list_of(v, 2, 2, what);
    return Spot{number_of(list[0], 0, 1, what), number_of(list[1], 0, 1, what)};
}

Area area_of(const QJsonValue& v, const QString& what){
    const QJsonArray list = list_of(v, 4, 4, what);
    Area area;
    area.x0 = number_of(list[0], 0, 1, what);
    area.y0 = number_of(list[1], 0, 1, what);
    area.x1 = number_of(list[2], 0, 1, what);
    area.y1 = number_of(list[3], 0, 1, what);
    if (area.x0 >= area.x1 || area.y0 >= area.y1){
        throw Wrong{what + " has no size"};
    }
    return area;
}

//  A name that this build does not know means something that it cannot do: the repair is not half used.
void only(const QJsonObject& o, const QStringList& known, const QString& what){
    for (const QString& key : o.keys()){
        if (!known.contains(key)){
            throw Wrong{QString("this build does not know \"%1\" of %2").arg(shown(key), what)};
        }
    }
}

std::vector<Phrase> phrases_of(const QJsonObject& o, const char* key){
    std::vector<Phrase> out;
    const QJsonValue v = o.value(QLatin1String(key));
    if (v.isUndefined()){
        return out;
    }
    for (const QJsonValue& item : list_of(v, 1, MOST_CONDITIONS, QString("\"%1\"").arg(key))){
        const Phrase phrase = phrase_of(item.toString());
        if (!item.isString() || phrase.isEmpty() || item.toString().size() > 80){
            throw Wrong{QString("\"%1\" has something in it that is not words").arg(key)};
        }
        out.push_back(phrase);
    }
    return out;
}

//  How many places the colours are at: one that is asked twice says no more than once.
size_t places_of(const std::vector<Pixel>& pixels){
    std::vector<Spot> places;
    for (const Pixel& pixel : pixels){
        if (std::none_of(places.begin(), places.end(), [&](const Spot& at){
            return std::abs(at.x - pixel.at.x) < APART && std::abs(at.y - pixel.at.y) < APART;
        })){
            places.push_back(pixel.at);
        }
    }
    return places.size();
}

When when_of(const QJsonObject& repair){
    const QJsonValue v = repair.value("if");
    if (!v.isObject()){
        throw Wrong{"\"if\" is not there"};
    }
    const QJsonObject o = v.toObject();
    only(o, {"words", "not_words", "area", "pixels"}, "\"if\"");
    When when;
    when.words = phrases_of(o, "words");
    when.not_words = phrases_of(o, "not_words");
    if (o.contains("area")){
        when.area = area_of(o.value("area"), "\"area\"");
    }
    if (o.contains("pixels")){
        for (const QJsonValue& item : list_of(o.value("pixels"), 1, MOST_CONDITIONS, "\"pixels\"")){
            if (!item.isObject()){
                throw Wrong{"\"pixels\" has something in it that is not a colour at a place"};
            }
            const QJsonObject p = item.toObject();
            only(p, {"at", "color", "off"}, "a colour");
            Pixel pixel;
            pixel.at = spot_of(p.value("at"), "\"at\"");
            const QJsonArray color = list_of(p.value("color"), 3, 3, "\"color\"");
            for (int i = 0; i < 3; i++){
                pixel.color[i] = (int)number_of(color[i], 0, 255, "\"color\"");
            }
            if (p.contains("off")){
                pixel.off = (int)number_of(p.value("off"), 1, 50, "\"off\"");
            }
            when.pixels.push_back(pixel);
        }
    }
    //  Too little to go by: it would be found on any screen.
    int said = 0;
    for (const Phrase& phrase : when.words){
        said += letters(phrase);
    }
    if (said < 6 && places_of(when.pixels) < 2){
        throw Wrong{"\"if\" says too little: 6 letters of words or 2 colours at two places at least"};
    }
    return when;
}

QStringList names_of(const QJsonObject& o, const char* key, const QStringList& allowed){
    QStringList out;
    if (!o.contains(QLatin1String(key))){
        return out;
    }
    for (const QJsonValue& item : list_of(o.value(QLatin1String(key)), 1, MOST_CONDITIONS, QString("\"%1\"").arg(key))){
        if (!allowed.contains(item.toString())){
            throw Wrong{QString("this build does not know the screen \"%1\"").arg(shown(item.toString()))};
        }
        out << item.toString();
    }
    return out;
}

Action action_of(const QJsonValue& v, const Game& game, const When& when){
    const QJsonObject o = v.toObject();
    if (!v.isObject() || o.size() != 1){
        throw Wrong{"\"do\" has something in it that is not one thing to do"};
    }
    only(o, {"tap_word", "tap_button", "tap", "back", "wait"}, "\"do\"");
    Action action;
    if (o.contains("tap_word")){
        action.kind = Action::TAP_WORD;
        action.word = phrase_of(text_of(o, "tap_word"));
        if (action.word.isEmpty()){
            throw Wrong{"\"tap_word\" has no letters"};
        }
        QStringList said;
        for (const Phrase& phrase : when.words){
            said << phrase.join(' ');
        }
        const QString why = game.refuses(action.word.join(' '), said.join(' '));
        if (!why.isEmpty()){
            throw Wrong{QString("a tap on \"%1\" may not be made (%2)").arg(action.word.join(' '), why)};
        }
    }else if (o.contains("tap_button")){
        action.kind = Action::TAP_BUTTON;
        action.button = text_of(o, "tap_button");
        if (game.buttons.find(action.button) == game.buttons.end()){
            throw Wrong{QString("this build does not know the button \"%1\"").arg(action.button)};
        }
    }else if (o.contains("tap")){
        action.kind = Action::TAP;
        action.at = spot_of(o.value("tap"), "\"tap\"");
    }else{
        const char* key = o.contains("back") ? "back" : "wait";
        if (o.value(QLatin1String(key)) != QJsonValue(true)){
            throw Wrong{QString("\"%1\" is not true").arg(key)};
        }
        action.kind = o.contains("back") ? Action::BACK : Action::WAIT;
    }
    return action;
}

//  "0.3.24" or "0.3.24.2" as a version_number().
int until_of(const QJsonObject& o){
    if (!o.contains("until")){
        return 0;
    }
    static const QRegularExpression version("^[0-9]\\.[0-9]{1,2}\\.[0-9]{1,2}(\\.[0-9]{1,4})?$");
    const QString text = o.value("until").toString();
    if (!version.match(text).hasMatch()){
        throw Wrong{"\"until\" is not a build like 0.3.24 or 0.3.24.2"};
    }
    return version_number(text.count('.') == 3 ? text : text + ".0");
}

//  One repair into the book.
void read_repair(const QJsonObject& o, const Repair& base, const Game& game, Book& book){
    static const QStringList COMMON{"id", "kind", "why", "until"};
    const QString kind = text_of(o, "kind");
    if (kind == "card"){
        only(o, COMMON + QStringList{"if", "on", "do"}, "a card");
        Card card;
        static_cast<Repair&>(card) = base;
        card.when = when_of(o);
        card.on = names_of(o, "on", game.screens + game.moments);
        const bool plays = std::any_of(card.on.begin(), card.on.end(), [&](const QString& name){ return game.play_screens.contains(name); });
        if (plays && places_of(card.when.pixels) < 2){
            throw Wrong{"a card over a screen where the game is played needs 2 colours at two places at least"};
        }
        for (const QJsonValue& item : list_of(o.value("do"), 1, 8, "\"do\"")){
            card.actions.push_back(action_of(item, game, card.when));
        }
        book.cards.push_back(std::move(card));
    }else if (kind == "words"){
        only(o, COMMON + QStringList{"read", "means", "with"}, "words");
        Said said;
        static_cast<Repair&>(said) = base;
        said.read = phrase_of(text_of(o, "read"));
        said.means = words_in(text_of(o, "means").toUpper());
        said.with = phrases_of(o, "with");
        if (letters(said.read) < 4){
            throw Wrong{"\"read\" says too little: 4 letters at least"};
        }
        if (phrase_of(said.means.join(' ')) == said.read){
            throw Wrong{"\"read\" and \"means\" are the same"};
        }
        const QString why = game.keeps(said.read.join(' '));
        if (!why.isEmpty()){
            throw Wrong{QString("\"%1\" may not be given another name (%2)").arg(said.read.join(' '), why)};
        }
        const QString kept_off = game.refuses(said.means.join(' '), QString());
        if (!kept_off.isEmpty()){
            throw Wrong{QString("\"%1\" may not be another name of anything (%2)").arg(phrase_of(said.means.join(' ')).join(' '), kept_off)};
        }
        book.said.push_back(std::move(said));
    }else if (kind == "screen"){
        only(o, COMMON + QStringList{"if", "is"}, "a screen");
        Screen screen;
        static_cast<Repair&>(screen) = base;
        screen.when = when_of(o);
        screen.is = text_of(o, "is");
        if (!game.screens.contains(screen.is)){
            throw Wrong{QString("this build does not know the screen \"%1\"").arg(screen.is)};
        }
        //  (the map is looked for many times a second: no time to read, and both looks at a screen have to say the same)
        if (!screen.when.words.empty() || !screen.when.not_words.empty()){
            throw Wrong{"a screen is known by its colours, not by words"};
        }
        if (places_of(screen.when.pixels) < 2){
            throw Wrong{"a screen needs 2 colours at two places at least"};
        }
        book.screens.push_back(std::move(screen));
    }else if (kind == "place"){
        only(o, COMMON + QStringList{"if", "from", "to"}, "a place");
        Place place;
        static_cast<Repair&>(place) = base;
        place.when = when_of(o);
        place.from = area_of(o.value("from"), "\"from\"");
        place.to = spot_of(o.value("to"), "\"to\"");
        book.places.push_back(std::move(place));
    }else if (kind == "number"){
        only(o, COMMON + QStringList{"name", "value"}, "a number");
        Number number;
        static_cast<Repair&>(number) = base;
        number.name = text_of(o, "name");
        const auto range = game.numbers.find(number.name);
        if (range == game.numbers.end()){
            throw Wrong{QString("this build does not know the number \"%1\"").arg(number.name)};
        }
        number.value = number_of(o.value("value"), range->second.low, range->second.high, "\"value\"");
        book.numbers.push_back(std::move(number));
    }else{
        throw Wrong{QString("this build does not know the kind \"%1\"").arg(kind)};
    }
}

}

std::optional<Book> read_book(const QByteArray& json, const Game& game, int build, QString& error){
    QJsonParseError problem;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &problem);
    if (!doc.isObject()){
        error = "it is not a JSON object (" + problem.errorString() + ")";
        return std::nullopt;
    }
    const QJsonObject o = doc.object();
    const int format = o.value("format").toInt(0);
    if (format > FORMAT){
        error = "it is made for a newer build of AIPlaysAll";
        return std::nullopt;
    }
    if (format < 1){
        error = "it does not say its format";
        return std::nullopt;
    }
    if (o.value("game").toString() != game.id){
        error = "it is not for " + game.id;
        return std::nullopt;
    }
    Book book;
    book.number = o.value("number").toInt(0);
    book.date = o.value("date").toString();
    if (book.number < 1 || book.number > 999999 || !QDate::fromString(book.date, Qt::ISODate).isValid() || book.date.size() != 10){
        error = "its number or its date is not right";
        return std::nullopt;
    }
    if (!o.value("repairs").isArray() || o.value("repairs").toArray().size() > MOST_REPAIRS){
        error = QString("it has no list of at most %1 repairs").arg(MOST_REPAIRS);
        return std::nullopt;
    }
    static const QRegularExpression id_pattern("^[a-z0-9][a-z0-9-]{2,59}$");
    std::set<QString> ids;
    int index = 0;
    for (const QJsonValue& item : o.value("repairs").toArray()){
        index++;
        Repair base;
        base.id = item.toObject().value("id").toString();
        const bool named = id_pattern.match(base.id).hasMatch();
        const QString name = named ? base.id : QString("repair %1").arg(index);
        try{
            if (!item.isObject()){
                throw Wrong{"it is not a JSON object"};
            }
            const QJsonObject repair = item.toObject();
            if (!named){
                throw Wrong{"its \"id\" is not a name of small letters, digits and -"};
            }
            if (!ids.insert(base.id).second){
                throw Wrong{"there are two with this \"id\""};
            }
            base.why = text_of(repair, "why", MOST_LETTERS);
            const int until = until_of(repair);
            if (until > 0 && build > 0 && build >= until){
                book.done++;                            //  (this build knows it by itself)
                continue;
            }
            read_repair(repair, base, game, book);
        }catch (const Wrong& wrong){
            book.left_out << name + ": " + wrong.why;
        }
    }
    return book;
}


//  ---- at work

Repairs::Repairs(Game game, std::function<std::shared_ptr<const Book>()> book, std::function<void(const QString&)> log, std::function<double()> clock)
    : m_game(std::move(game))
    , m_book(std::move(book))
    , m_log(std::move(log))
    , m_clock(std::move(clock))
{}

std::shared_ptr<const Book> Repairs::book() const{
    static const std::shared_ptr<const Book> NOTHING = std::make_shared<const Book>();
    std::shared_ptr<const Book> now = m_book ? m_book() : nullptr;
    return now ? now : NOTHING;
}

std::shared_ptr<const Book> Repairs::current(){
    std::shared_ptr<const Book> now = book();
    std::lock_guard<Mutex> lock(m_lock);
    if (now != m_last){
        m_last = now;
        m_used.clear();
        m_rests.clear();
        m_told.clear();
    }
    return now;
}

void Repairs::tell_once(const Repair& repair, const QString& what){
    {
        std::lock_guard<Mutex> lock(m_lock);
        if (!m_told.insert(repair.id).second){
            return;
        }
    }
    m_log(QString("recognition: the repair \"%1\" is used: %2 (%3)").arg(repair.id, what, repair.why));
}

QString Repairs::refused(Look& look, const Spot& at, const QString& says) const{
    const QString label = look.around(at, m_game.touch_width, m_game.touch_height);
    const QString name = says.isEmpty() && phrase_of(label).isEmpty() ? look.around(at, m_game.icon_width, m_game.icon_height) : QString();
    if (phrase_of(name).isEmpty()){
        return m_game.refuses((says + " " + label).trimmed(), look.text());
    }
    //  (perhaps that is its name, and perhaps it is a button of which nothing is read: neither may be kept off)
    const QString why = m_game.refuses(name, look.text());
    return why.isEmpty() ? m_game.refuses("OK", look.text()) : why;
}

bool Repairs::may_use(const Card& card){
    std::lock_guard<Mutex> lock(m_lock);
    const auto rest = m_rests.find(card.id);
    return rest == m_rests.end() || m_clock() >= rest->second;
}

void Repairs::used(const Card& card){
    bool rest = false;
    {
        std::lock_guard<Mutex> lock(m_lock);
        const double now = m_clock();
        std::vector<double>& times = m_used[card.id];
        std::erase_if(times, [&](double t){ return t < now - CARD_WITHIN; });
        times.push_back(now);
        if ((int)times.size() >= CARD_TIMES){
            times.clear();
            m_rests[card.id] = now + CARD_REST;
            rest = true;
        }
    }
    if (rest){
        m_log(QString("recognition: the repair \"%1\" was used %2 times in %3 s and the screen came back: left alone for %4 min")
            .arg(card.id).arg(CARD_TIMES).arg(CARD_WITHIN, 0, 'f', 0).arg(CARD_REST / 60, 0, 'f', 0));
    }
}

bool Repairs::card(Look& look, const QString& screen, Hands& hands){
    const std::shared_ptr<const Book> now = current();
    for (const Card& card : now->cards){
        if (card.on.isEmpty() ? m_game.play_screens.contains(screen) : !card.on.contains(screen)){
            continue;
        }
        if (!may_use(card) || !look.fits(card.when)){
            continue;
        }
        for (const Action& action : card.actions){
            std::optional<Spot> at;
            QString says;
            switch (action.kind){
            case Action::TAP_WORD:
                says = action.word.join(' ');
                at = look.find(action.word);
                break;
            case Action::TAP_BUTTON:
                says = m_game.buttons.at(action.button);
                at = hands.repair_button(look.img(), action.button);
                break;
            case Action::TAP:
                at = action.at;
                break;
            case Action::BACK:
                m_log(QString("recognition: the repair \"%1\" - going back (%2)").arg(card.id, card.why));
                used(card);
                hands.repair_back();
                return true;
            case Action::WAIT:
                m_log(QString("recognition: the repair \"%1\" - waiting (%2)").arg(card.id, card.why));
                used(card);
                return true;
            }
            if (!at.has_value()){
                continue;
            }
            const QString why = refused(look, *at, says);
            if (!why.isEmpty()){
                m_log(QString("recognition: the repair \"%1\" does not tap at (%2, %3): %4").arg(card.id)
                    .arg(at->x, 0, 'f', 3).arg(at->y, 0, 'f', 3).arg(why));
                continue;
            }
            m_log(QString("recognition: the repair \"%1\" - tapping %2 at (%3, %4) (%5)").arg(
                card.id,
                action.kind == Action::TAP_WORD ? says : action.kind == Action::TAP_BUTTON ? "the button " + action.button : QString("its place"),
                QString::number(at->x, 'f', 3), QString::number(at->y, 'f', 3), card.why
            ));
            used(card);
            hands.repair_tap(*at);
            return true;
        }
    }
    return false;
}

bool Repairs::say(Words& words){
    const std::shared_ptr<const Book> now = current();
    if (now->said.empty() || words.empty()){
        return false;
    }
    const Words read = words;                           //  (what is asked for is asked of what the game says)
    bool changed = false;
    for (const Said& said : now->said){
        if (!std::all_of(said.with.begin(), said.with.end(), [&](const Phrase& phrase){ return !find_phrase(read, phrase).empty(); })){
            continue;
        }
        std::vector<std::pair<size_t, size_t>> found = find_phrase(words, said.read);
        std::erase_if(found, [&](const std::pair<size_t, size_t>& range){ return words[range.first].line != words[range.second].line; });
        for (auto range = found.rbegin(); range != found.rend(); ++range){      //  (from the end, so that the places before it stay right)
            const Word first = words[range->first];
            const Word last = words[range->second];
            const size_t old_size = range->second - range->first + 1;
            const size_t size = (size_t)said.means.size();
            Words other;
            for (size_t i = 0; i < size; i++){
                Word word;
                word.text = said.means[(qsizetype)i];
                word.line = first.line;
                if (size == old_size){
                    word.at = words[range->first + i].at;
                }else{
                    const double part = size == 1 ? 0.5 : (double)i / (double)(size - 1);
                    word.at = Spot{first.at.x + (last.at.x - first.at.x) * part, first.at.y + (last.at.y - first.at.y) * part};
                }
                other.push_back(std::move(word));
            }
            words.erase(words.begin() + (ptrdiff_t)range->first, words.begin() + (ptrdiff_t)range->second + 1);
            words.insert(words.begin() + (ptrdiff_t)range->first, other.begin(), other.end());
            changed = true;
        }
        if (!found.empty()){
            tell_once(said, QString("\"%1\" is read as \"%2\"").arg(said.read.join(' '), said.means.join(' ')));
        }
    }
    return changed;
}

std::optional<QString> Repairs::screen(Look& look){
    const std::shared_ptr<const Book> now = current();
    for (const Screen& screen : now->screens){
        if (!look.fits(screen.when)){
            continue;
        }
        tell_once(screen, "this is the screen " + screen.is);
        return screen.is;
    }
    return std::nullopt;
}

bool Repairs::moves(const Spot& at) const{
    const std::shared_ptr<const Book> now = book();
    return std::any_of(now->places.begin(), now->places.end(), [&](const Place& place){ return place.from.holds(at); });
}

bool Repairs::moves_any() const{
    return !book()->places.empty();
}

std::optional<Spot> Repairs::place(Look& look, const Spot& at){
    const std::shared_ptr<const Book> now = current();
    for (const Place& place : now->places){
        if (!place.from.holds(at) || !look.fits(place.when)){
            continue;
        }
        const QString why = refused(look, place.to, QString());
        if (!why.isEmpty()){
            m_log(QString("recognition: the repair \"%1\" does not tap at (%2, %3): %4").arg(place.id)
                .arg(place.to.x, 0, 'f', 3).arg(place.to.y, 0, 'f', 3).arg(why));
            return std::nullopt;
        }
        tell_once(place, QString("a touch at (%1, %2) goes to (%3, %4)")
            .arg(at.x, 0, 'f', 3).arg(at.y, 0, 'f', 3).arg(place.to.x, 0, 'f', 3).arg(place.to.y, 0, 'f', 3));
        return place.to;
    }
    return at;
}

double Repairs::number(const QString& name, double usual) const{
    const std::shared_ptr<const Book> now = book();
    for (const Number& number : now->numbers){
        if (number.name == name){
            return number.value;
        }
    }
    return usual;
}


}
}
}
