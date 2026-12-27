/*  AIPlaysAll Pokemon GO Storage
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <utility>
#include <QRegularExpression>
#include "AIPlaysAll_PokemonGoStorage.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Storage{


std::optional<Places> places(const Nav::Lines& lines, int height){
    //  (Not "12/12", the eggs beside it: no storage has under a hundred places.)
    static const QRegularExpression count("(?<![\\d/])(\\d{1,4}) ?/ ?(\\d{3,4})(?![\\d/])");
    for (const Nav::Line& line : lines){
        if (line.y >= 500 * (height / 2208.0)){
            continue;
        }
        const QRegularExpressionMatch match = count.match(line.text);
        if (match.hasMatch()){
            return Places{match.captured(1).toInt(), match.captured(2).toInt()};
        }
    }
    return std::nullopt;
}


namespace{

QString u(const char* text){ return QString::fromUtf8(text); }

//  The lines of the bot: Map and Step (the storage is full), Teams (the look at the storage), the catch.
const char* const FULL_LINE = "POKÉMON STORAGE FULL";
//  The look at the main menu, first thing when an app is played (Bag).  The map says nothing more after it, so until 27 December 2026 nothing was told at all of
//  a storage that was full from the start.
const char* const MENU_LINE = "menu check: Pokémon storage FULL";
const char* const CAUGHT_LINE = "Pokémon CAUGHT ✔";
const char* const PLACES_LINE = "storage: ";

}

bool says_something(const QString& text){
    return text.startsWith(u(FULL_LINE)) || text.startsWith(u(MENU_LINE)) || text.startsWith(u(CAUGHT_LINE)) || (text.startsWith(u(PLACES_LINE)) && text.endsWith("places used"));
}

News still_full(const QJsonObject& app){
    News news;
    news.full = true;
    news.again = true;
    const int max = app.value("max").toInt();
    if (max > 0){
        news.places = Places{max, max};
    }
    return news;
}

std::optional<News> line(const QString& text, QJsonObject& app, double now){
    const auto tell_full = [&]() -> std::optional<News>{
        if (app.contains("full") && now - app.value("full").toDouble() < AGAIN_AFTER){
            return std::nullopt;
        }
        app["full"] = now;
        News news = still_full(app);
        news.again = false;
        return news;
    };
    if (text.startsWith(u(FULL_LINE)) || text.startsWith(u(MENU_LINE))){
        return tell_full();
    }
    if (text.startsWith(u(CAUGHT_LINE))){
        app.remove("full");                                 //  (there was room: when it is full after this one, that is new)
        return std::nullopt;
    }
    static const QRegularExpression used("^storage: (\\d+) of (\\d+) places used$");
    const QRegularExpressionMatch match = used.match(text);
    if (!match.hasMatch()){
        return std::nullopt;
    }
    const Places now_used{match.captured(1).toInt(), match.captured(2).toInt()};
    if (now_used.max <= 0){
        return std::nullopt;
    }
    app["used"] = now_used.used;
    app["max"] = now_used.max;
    if (now_used.left() == 0){
        return tell_full();
    }
    app.remove("full");
    if (now_used.left() > FEW_LEFT){
        app.remove("few");
        return std::nullopt;
    }
    if (app.contains("few")){
        return std::nullopt;
    }
    app["few"] = now;
    return News{false, now_used, false};
}

QString News::title() const{
    if (full){
        return u("The Pokémon storage is full: nothing is caught");
    }
    const int left = places.has_value() ? places->left() : 0;
    return u("The Pokémon storage is almost full: %1 left").arg(left == 1 ? QString("1 place") : QString("%1 places").arg(left));
}

QString News::what() const{
    return full
        ? u("Only you can make room: transfer Pokémon in the game, or upgrade the storage. Until then the bot catches nothing, puts no egg in an incubator, "
            "does not battle Team GO Rocket, and starts no GO Battle League while a reward of it waits. It goes on by itself when there is room.")
        : u("Nothing is caught any more once it is full. Transfer Pokémon in the game, or upgrade the storage.");
}


//  ---- the check: screens and lines of real runs (December 2026)

int run_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const char* what){
        log += QString(ok ? "  ok: " : "  FAILED: ") + what + "\n";
        failed += ok ? 0 : 1;
    };
    const auto top = [](const QString& text, int y = 300){
        Nav::Line line;
        line.text = text;
        line.x = 900;
        line.y = y;
        return Nav::Lines{line};
    };
    {
        std::optional<Places> read = places(top("367/375 12/12"), 2208);
        check(read.has_value() && read->used == 367 && read->max == 375 && read->left() == 8, "the places of the storage, not the eggs beside them");
        read = places(top("TAGS POKEMON EGGS 2348 / 2350 12/12"), 2208);
        check(read.has_value() && read->used == 2348 && read->max == 2350 && read->left() == 2, "the places in pieces: 2348 / 2350");
        check(!places(top("EGGS 12/12"), 2208).has_value() && !places(top("195 / 195 HP", 1280), 2208).has_value(), "the eggs, or the HP of a Pokémon: no places");
        check(!places(top("23/12/2026"), 2208).has_value(), "a date is no places");
    }
    {
        const double now = 1798032000;
        const QString full = u("POKÉMON STORAGE FULL (gold ball) - only spinning PokéStops until there is room again");
        const QString caught = u("Pokémon CAUGHT ✔ after 1 ball(s) (this run: 0 stops, 2 caught, 0 fled)");
        QJsonObject app;
        std::optional<News> news = line("storage: 303 of 375 places used", app, now);
        check(!news.has_value() && app.value("max").toInt() == 375, "room enough: nothing to tell");
        news = line("storage: 367 of 375 places used", app, now);
        check(news.has_value() && !news->full && news->title() == u("The Pokémon storage is almost full: 8 places left"), "few places left: told");
        news = line("storage: 374 of 375 places used", app, now + 100);
        check(!news.has_value(), "few places left: told once");
        news = line(full, app, now + 200);
        check(news.has_value() && news->full && news->places.has_value() && news->places->used == 375, "full: told");
        check(!line(full, app, now + 3600).has_value() && !line("storage: 375 of 375 places used", app, now + 3700).has_value(), "still full an hour later: not again");
        check(line(full, app, now + 200 + AGAIN_AFTER).has_value(), "still full a day later: told again");
        check(!line(caught, app, now + 90000).has_value() && line(full, app, now + 90100).has_value(), "room was made, and it is full again: told again");
        news = line("storage: 300 of 375 places used", app, now + 90200);
        check(!news.has_value() && !app.contains("full") && !app.contains("few"), "a lot of room was made: all is new again");
        app = QJsonObject();
        news = line(u("POKÉMON STORAGE FULL - transfer some Pokémon; catching paused for 30 min"), app, now);
        check(news.has_value() && news->full && !news->places.has_value(), "full by the notice of the game, before the places were ever read");
        check(!line(u("POKÉMON STORAGE AND BAG FULL - cleaning up the bag first"), app, now).has_value(), "the bag is another matter");
        app = QJsonObject();
        const QString menu = u("menu check: Pokémon storage FULL, bag ok");
        news = line(menu, app, now);
        check(says_something(menu) && news.has_value() && news->full && !news->again, "full from the start, by the look at the main menu: told");
        check(!line(menu, app, now + 600).has_value() && !line(full, app, now + 700).has_value() && still_full(app).again && still_full(app).full,
            "ten minutes later the menu says it again: not told again, only for the log of the next app or run");
        check(!says_something(u("menu check: Pokémon storage ok, bag FULL")), "a full bag alone says nothing of the storage");
    }
    {
        News one;
        one.places = Places{374, 375};
        const QString all = still_full(QJsonObject()).what();
        check(one.title().endsWith("1 place left") && one.what() != all && all.contains("Only you") && all.contains("egg") && all.contains("Rocket")
            && all.contains("GO Battle League"), "the texts: what waits for room, and who can make it");
        check(says_something("storage: 367 of 375 places used") && !says_something("storage: step 0: SETTINGS") && !says_something("encounter opened"),
            "which lines are looked at");
    }
    return failed;
}


}
}
}
}
