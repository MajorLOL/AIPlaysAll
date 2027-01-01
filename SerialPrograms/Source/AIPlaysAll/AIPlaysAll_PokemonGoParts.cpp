/*  AIPlaysAll Pokemon GO Parts (how each part of the Pokémon GO bot went, for "What failed": AIPlaysAll_PartCounts.h)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <initializer_list>
#include <QRegularExpression>
#include "AIPlaysAll_PokemonGoParts.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Parts{

using PartCounts::Kind;
using PartCounts::Outcome;


namespace{

QString u(const char* text){
    return QString::fromUtf8(text);
}

//  "battle: ..." -> "...": the part is named already.  Without the name of the kept picture "(see debug/g_battle_s6.png)": that is in the log.
QString without_start(QString line){
    static const QRegularExpression picture(" ?\\((see )?debug/[^()]*\\)");
    line.remove(picture);
    for (const char* start : {
        "battle: ", "rocket: ", "quests: ", "eggs: ", "bag clean-up: ", "bag: ", "gifts: ", "teams: ", "party: ", "revive: ",
        "leagues: ", "storage: ", "scan: ", "tags: ", "shinies: "
    }){
        if (line.startsWith(QLatin1String(start))){
            return line.mid(QLatin1String(start).size());
        }
    }
    return line;
}

//  The last line that has one of these texts.
std::optional<QString> last_with(const QStringList& lines, std::initializer_list<const char*> texts){
    for (qsizetype c = lines.size(); c-- > 0;){
        for (const char* text : texts){
            if (lines[c].contains(u(text))){
                return lines[c];
            }
        }
    }
    return std::nullopt;
}

//  What comes after `text` in the last line that has it.
std::optional<QString> after(const QStringList& lines, const char* text){
    const std::optional<QString> line = last_with(lines, {text});
    if (!line.has_value()){
        return std::nullopt;
    }
    const QString mark = u(text);
    return line->mid(line->lastIndexOf(mark) + mark.size()).trimmed();
}

}


std::string last_reason(const QStringList& lines, const QString& start){
    if (!start.isEmpty()){
        for (qsizetype c = lines.size(); c-- > 0;){
            if (lines[c].startsWith(start)){
                return without_start(lines[c]).toStdString();
            }
        }
    }
    return lines.isEmpty() ? std::string() : without_start(lines.back()).toStdString();
}

Result rocket_result(const QString& result, bool fought, const QStringList& lines){
    if (result == "catch"){
        return {Outcome::WORKED, ""};
    }
    if (result == "full"){
        return {Outcome::FAILED, "the Pokemon storage is full: the game refuses the battle"};
    }
    if (result == "map"){
        return {Outcome::FAILED, fought
            ? "the fight ended without a Shadow Pokemon to catch (lost?)"
            : "back on the map without a fight"};
    }
    //  (Always the same words, whatever came after it on the way to the map.)
    if (fought && last_with(lines, {"rocket: the fight was lost"}).has_value()){
        return {Outcome::FAILED, last_with(lines, {"DONE does not close its page"}).has_value()
            ? "the fight was lost, and DONE did not close its page"
            : "the fight was lost"};
    }
    return {Outcome::FAILED, last_reason(lines, "rocket: ")};
}

Result revive_result(int given, int left, const QStringList& lines){
    if (left <= 0){
        return {given > 0 ? Outcome::WORKED : Outcome::NOTHING, ""};
    }
    //  (Nothing in the bag to give is no failure of the bot.)
    if (last_with(lines, {"revive: no Revive and no Max Revive in the bag"}).has_value()){
        return {Outcome::NOTHING, ""};
    }
    static const QRegularExpression who("CP [0-9]+(, [0-9]+)*");
    return {Outcome::FAILED, QString::fromStdString(last_reason(lines, "revive: ")).replace(who, "a Pokemon").toStdString()};
}

std::optional<Result> battles_result(const Flow::Run& run, const QStringList& lines){
    if (run.fought > 0){
        return Result{Outcome::WORKED, ""};
    }
    if (run.done_today || run.catch_reward.value_or(false)){
        return Result{Outcome::NOTHING, ""};
    }
    if (run.storage_full){                                      //  (waits for the person: Storage::PART says so, with how long)
        return Result{Outcome::NOTHING, ""};
    }
    if (std::optional<QString> why = after(lines, "the party screen was not reached: ")){
        if (why->startsWith(u("a Pokémon to catch came up"))){
            return Result{Outcome::NOTHING, ""};                //  (a reward that was claimed first: the battles come after it)
        }
        //  (After "the league list: " come the words of the whole screen.)
        const QString list = "is not on the league list";
        const qsizetype at = why->indexOf(list);
        if (at >= 0){
            why->truncate(at + list.size());
        }
        return Result{Outcome::FAILED, without_start(*why).toStdString()};
    }
    if (const std::optional<QString> why = after(lines, "did not finish normally: ")){
        if (*why == "stopped"){
            return std::nullopt;
        }
        return Result{Outcome::FAILED, "a battle did not finish normally: " + why->toStdString()};
    }
    if (last_with(lines, {"the run time is up"}).has_value()){
        return Result{Outcome::NOTHING, ""};
    }
    if (last_with(lines, {"not fighting"}).has_value()){
        return Result{Outcome::FAILED, "the party screen was that of another league"};
    }
    return Result{Outcome::FAILED, "no battle was started"};
}

std::optional<Result> gifts_result(const QStringList& lines){
    if (!last_with(lines, {"gifts: checking friend list"}).has_value()){
        return std::nullopt;                                    //  (all done today: the list was not opened)
    }
    if (last_with(lines, {"opened ✔", "gift sent to"}).has_value()){
        return Result{Outcome::WORKED, ""};
    }
    if (last_with(lines, {"friend list not found"}).has_value()){
        return Result{Outcome::FAILED, "the friend list was not found"};
    }
    if (last_with(lines, {"lost the friend list"}).has_value()){
        return Result{Outcome::FAILED, "the friend list was lost on the way"};
    }
    if (last_with(lines, {"not one friend was read"}).has_value()){
        return Result{Outcome::FAILED, "no friend could be read on the friend list"};
    }
    //  (The names of the friends stay out of it: these reasons go to Discord too.)
    if (last_with(lines, {"the gift screen is still open"}).has_value()){
        return Result{Outcome::FAILED, "OPEN was tapped, but the gift screen stayed open"};
    }
    if (last_with(lines, {"the send screen is still open"}).has_value()){
        return Result{Outcome::FAILED, "SEND was tapped, but the send screen stayed open"};
    }
    if (last_with(lines, {"SEND GIFT button not found", "SEND button not found"}).has_value()){
        return Result{Outcome::FAILED, "the button to send a gift was not found"};
    }
    if (last_with(lines, {"opened nothing", "another profile opened"}).has_value()){
        return Result{Outcome::FAILED, "the tap on a friend did not open the right profile"};
    }
    //  (The icon was coloured, so a gift could be sent.)
    if (last_with(lines, {"could not send a gift to"}).has_value()){
        return Result{Outcome::FAILED, "the list of gifts did not open after the tap on the gift icon"};
    }
    return Result{Outcome::NOTHING, ""};
}

Result menu_result(const QString& result, const QStringList& lines){
    if (result == "failed"){
        return {Outcome::FAILED, last_reason(lines)};
    }
    if (result == "nothing"){
        return {Outcome::NOTHING, ""};
    }
    if (result == "full"){
        return {Outcome::FAILED, "the Pokemon storage is full: the reward does not fit"};
    }
    return {Outcome::WORKED, ""};
}

Result party_result(int made, int wanted, bool stopped, const QStringList& lines){
    if (made >= wanted){
        return {wanted > 0 ? Outcome::WORKED : Outcome::NOTHING, ""};
    }
    if (stopped){
        return {Outcome::NOTHING, ""};
    }
    for (qsizetype c = lines.size(); c-- > 0;){
        const QString& line = lines[c];
        bool step = !line.startsWith("party: ") || line.startsWith("party: slot ") || line.startsWith("party: the list has no ")
            || line.contains(" is pale in the list, so it cannot fight now ");      //  (what came of it always follows)
        for (const char* text : {" holds the team of ", "the card is named", "DONE at", "tapping the tab", ": filling the party", ": a new party (",
                                 ": the + asks for the name", ": the new party has its name", " - searching once more", " are made again without it",
                                 " is replaced by "}){
            step = step || line.contains(QLatin1String(text));
        }
        if (!step){
            return {Outcome::FAILED, without_start(line).toStdString()};
        }
    }
    return {Outcome::FAILED, "not every league got its party"};
}

Result teams_result(bool done, bool stopped, const QStringList& lines){
    if (!done){
        return {Outcome::FAILED, last_reason(lines, "leagues: ")};
    }
    static const QRegularExpression read(u("^scan: [1-9][0-9]* Pokémon read in"));
    for (const QString& line : lines){
        if (read.match(line).hasMatch()){
            return {Outcome::WORKED, ""};
        }
    }
    if (stopped){
        return {Outcome::NOTHING, ""};
    }
    const std::optional<QString> problem = last_with(lines, {
        "the Pokémon storage did not open", "APPRAISE is not in the menu", "the appraisal bars did not come"
    });
    return problem.has_value() ? Result{Outcome::FAILED, without_start(*problem).toStdString()} : Result{Outcome::WORKED, ""};
}

Result bag_result(int discarded, const QStringList& lines){
    if (discarded > 0){
        return {Outcome::WORKED, ""};
    }
    const std::optional<QString> problem = last_with(lines, {
        "the bag did not open", "the bag closed", "its number was not read", "did not come up", "answering NO"
    });
    if (problem.has_value()){
        return {Outcome::FAILED, without_start(*problem).toStdString()};
    }
    return {Outcome::FAILED, "the bag is full, and nothing in it is above the numbers to keep (the options of the clean-up)"};
}

std::optional<Result> spin_result(bool spun, const QStringList& lines){
    if (spun){
        return Result{Outcome::WORKED, ""};
    }
    if (const std::optional<QString> line = last_with(lines, {"spin failed", "spin refused"})){
        return Result{Outcome::FAILED, line->section(" - ", 0, 0).toStdString()};
    }
    return Result{Outcome::NOTHING, ""};                       //  (spun already, or the bag is full: that is a part of its own)
}


bool round_goes_on(const QString& line){
    static const QRegularExpression next(u("^(scan: \\d+: |teams: \\S+ CP \\d+: moves |tags: .* has the tag |party: slot \\d|gift from .* opened ✔$|gift sent to .* ✔$"
        "|bag clean-up: discarded [1-9])"));
    return next.match(line).hasMatch();
}


std::optional<LineWatch::Note> LineWatch::line(const QString& text, double now){
    const auto done = [&](std::optional<double>& since, const char* part, Kind kind, Outcome outcome, const std::string& why){
        Note out{part, kind, Result{outcome, why}, since.has_value() ? now - *since : 0.0};
        since.reset();
        return out;
    };
    if (text == u("restarting Pokémon GO")){
        m_starting = now;
        m_tapped.reset();
        return std::nullopt;
    }
    if (m_starting.has_value()){
        if (text.startsWith(u("Pokémon GO is on the map ("))){
            return done(m_starting, START, Kind::NORMAL, Outcome::WORKED, "");
        }
        if (text.startsWith(u("Pokémon GO did not reach the map"))){
            return done(m_starting, START, Kind::NORMAL, Outcome::FAILED, "it did not reach the map in time");
        }
    }
    if (text.startsWith(u("Pokémon on map (")) && text.endsWith("- tapping")){
        m_tapped = now;
        return std::nullopt;
    }
    if (m_tapped.has_value()){
        if (text == "encounter opened"){
            return done(m_tapped, OPEN, Kind::LUCK, Outcome::WORKED, "");
        }
        if (text.startsWith("no encounter after tapping")){
            return done(m_tapped, OPEN, Kind::LUCK, Outcome::FAILED, "its catch screen did not open after the tap");
        }
    }
    return std::nullopt;
}


//  ---- the check: lines of real runs (December 2026)

int run_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const char* what){
        log += QString(ok ? "  ok: " : "  FAILED: ") + what + "\n";
        failed += ok ? 0 : 1;
    };

    {
        const Result none = rocket_result("failed", false, {"rocket: BATTLE", "rocket: too many screens that are not known - stopping"});
        check(none.outcome == Outcome::FAILED && none.why == "too many screens that are not known - stopping", "Team GO Rocket: given up, with why");
        check(rocket_result("map", false, {}).outcome == Outcome::FAILED && rocket_result("map", true, {}).outcome == Outcome::FAILED
            && rocket_result("map", true, {}).why != rocket_result("map", false, {}).why, "Team GO Rocket: back on the map, with or without a fight");
        check(rocket_result("full", false, {}).why == "the Pokemon storage is full: the game refuses the battle", "Team GO Rocket: a full storage, with why");
        const QString lost = u("rocket: the fight was lost - DONE, never REMATCH (the Pokémon have fainted)");
        const Result beaten = rocket_result("failed", true, {lost, "rocket: the fight was lost - back on the map"});
        check(beaten.outcome == Outcome::FAILED && beaten.why == "the fight was lost"
            && rocket_result("failed", true, {lost, "rocket: too many screens that are not known - stopping"}).why == beaten.why,
            "Team GO Rocket: a lost fight, in the same words whatever came after it");
        check(rocket_result("failed", true, {lost, "rocket: the fight was lost, and DONE does not close its page - stopping"}).why
            == "the fight was lost, and DONE did not close its page", "Team GO Rocket: a lost fight whose page stays");
        check(rocket_result("catch", true, {}).outcome == Outcome::WORKED, "Team GO Rocket: the Shadow Pokemon to catch is a success");
    }
    {
        check(revive_result(3, 0, {"revive: CP 3554 got a Max Revive (28 before, 27 now)"}).outcome == Outcome::WORKED, "Revives: all of them");
        check(revive_result(0, 0, {"revive: CP 3536, 3289 is not in the list of the Pokemon without HP"}).outcome == Outcome::NOTHING, "Revives: nobody needs one, no failure");
        check(revive_result(1, 2, {"revive: no Revive and no Max Revive in the bag for CP 3536, 3289"}).outcome == Outcome::NOTHING, "Revives: none left in the bag, no failure");
        const Result two = revive_result(1, 2, {"revive: CP 3554 got a Max Revive (30 before, 29 now)",
            "revive: CP 3536, 3289 is not found in the list, and not all of it was read (see debug/g_revive_unread.png)"});
        check(two.outcome == Outcome::FAILED && two.why == "a Pokemon is not found in the list, and not all of it was read", "Revives: why not, without the CP");
        check(revive_result(0, 3, {"revive: the bag did not open", "bag: step 1"}).why == "the bag did not open", "Revives: the bag did not open");
    }
    {
        Flow::Run run;
        std::optional<Result> r = battles_result(run, {
            "battle: 5 battle(s) in 'Great League' with AZUMARILL",
            "battle: the party screen was not reached: the league 'Great League' is not on the league list: CHOOSE YOUR LEAGUE ULTRA LEAGUE",
            "battle: leaving the league screens - answering YES to 'Exit the Trainer Battle?' (no battle was started)",
        });
        check(r.has_value() && r->outcome == Outcome::FAILED && r->why == "the league 'Great League' is not on the league list",
            "battles: the reason, not the words of the screen nor the way back");
        r = battles_result(run, {"battle: the party screen was not reached: an unknown screen (see debug/g_battle_s6.png)"});
        check(r.has_value() && r->why == "an unknown screen", "battles: without the name of the kept picture");
        r = battles_result(run, {"battle: battle 1 did not finish normally: back on the map"});
        check(r.has_value() && r->outcome == Outcome::FAILED && r->why == "a battle did not finish normally: back on the map", "battles: one without a result");
        check(!battles_result(run, {"battle: battle 1 did not finish normally: stopped"}).has_value(), "battles: stopped by the person is no go");
        r = battles_result(run, {"battle: the run time is up - no new battle after 0"});
        check(r.has_value() && r->outcome == Outcome::NOTHING, "battles: no time left is no failure");
        r = battles_result(run, {u("battle: the party screen was not reached: a Pokémon to catch came up after the claim (a reward)")});
        check(r.has_value() && r->outcome == Outcome::NOTHING, "battles: a reward to catch comes first");
        run.done_today = true;
        check(battles_result(run, {"battle: the party screen was not reached: all done"})->outcome == Outcome::NOTHING, "battles: done for today is no failure");
        run = Flow::Run();
        run.storage_full = true;
        check(battles_result(run, {u("battle: the party screen was not reached: the Pokémon storage is full: the reward of the last set cannot be collected")})->outcome
            == Outcome::NOTHING, "battles: a reward that waits for room in the storage is no failure");
        run = Flow::Run();
        run.fought = 2;
        check(battles_result(run, {"battle: the party screen was not reached: x"})->outcome == Outcome::WORKED, "battles: some fought is a success");
    }
    {
        check(!gifts_result({}).has_value(), "gifts: not looked is no go");
        check(gifts_result({"gifts: checking friend list", u("gift sent to somebody ✔"), "gifts: SEND button not found for other"})->outcome == Outcome::WORKED,
            "gifts: one sent is a success");
        const std::optional<Result> lost = gifts_result({"gifts: checking friend list", "gifts: tapped OPEN for SomeFriend but the gift screen is still open", "gifts: done (today: 0 opened, 0 sent)"});
        check(lost->outcome == Outcome::FAILED && lost->why.find("SomeFriend") == std::string::npos, "gifts: none opened, without the friend's name");
        check(gifts_result({"gifts: checking friend list", "gifts: SomeFriend already has a gift from you (arrow) - not visiting", "gifts: done (today: 0 opened, 9 sent)"})->outcome == Outcome::NOTHING,
            "gifts: nobody left is no failure");
        const std::optional<Result> list = gifts_result({"gifts: checking friend list", "could not send a gift to SomeFriend (already sent today?)", "gifts: done (today: 0 opened, 0 sent)"});
        check(list->outcome == Outcome::FAILED && list->why.find("SomeFriend") == std::string::npos, "gifts: none could be sent, without the friend's name");
        const std::optional<Result> none = gifts_result({"gifts: checking friend list", "gifts: not one friend was read on the list (see debug/g_gifts_start.png)", "gifts: done (today: 0 opened, 0 sent)"});
        check(none->outcome == Outcome::FAILED && none->why == "no friend could be read on the friend list", "gifts: no friend read is a failure, with why");
    }
    {
        check(menu_result("nothing", {"eggs: no free incubator that costs no PokéCoins"}).outcome == Outcome::NOTHING, "eggs: no free incubator is no failure");
        const Result r = menu_result("failed", {"quests: the quest button is gold - looking at the GO Pass", "quests: the quest screen did not open"});
        check(r.outcome == Outcome::FAILED && r.why == "the quest screen did not open", "the GO Pass: failed, with why");
        check(menu_result("claimed", {}).outcome == Outcome::WORKED && menu_result("incubated", {}).outcome == Outcome::WORKED, "claimed and incubated are successes");
        check(menu_result("full", {}).outcome == Outcome::FAILED, "a reward that does not fit in the full storage is a failure");
    }
    {
        const QString held = "party: Great League: the party AIPlaysAll holds the team of Great League already";
        const Result r = party_result(1, 2, false, {"party: AZUMARILL CP 1498 is not in the list (CP 12) - see debug/g_party_search.png", held});
        check(r.outcome == Outcome::FAILED && r.why.find("AZUMARILL") == 0, "the parties: one of two is a failure, with why");
        const Result left = party_result(1, 2, false, {"party: DONE was not found", "party: the list has no Palkia CP 4654 (TAGS POKEMON Q (0))",
            "party: MASTER LEAGUE: Palkia CP 4654 is not there any more - the teams are made again without it",
            "party: MASTER LEAGUE: Palkia CP 4654 is replaced by Snorlax CP 3230, the team is now Snorlax CP 3230", held});
        check(left.why == "DONE was not found", "the parties: what became of a Pokémon that is gone is told as the reason");
        const Result pale = party_result(1, 2, false, {"party: DONE was not found",
            "party: Lapras CP 1489 is pale in the list, so it cannot fight now (it has no HP left and needs a Revive, or it is away) - see debug/g_party_search.png",
            "party: GREAT LEAGUE: Lapras CP 1489 cannot fight now - the teams are made again without it",
            "party: GREAT LEAGUE: Lapras CP 1489 is replaced by Azumarill CP 1498, the team is now Azumarill CP 1498", held});
        check(pale.why == "DONE was not found", "the parties: a Pokémon that is pale and was replaced is told as the reason");
        const Result named = party_result(1, 2, false, {"party: OK does not close it - CANCEL", "party: GREAT LEAGUE: a new party (the + of the section) for Lapras CP 1489",
            "party: GREAT LEAGUE: the + asks for the name of the new party - AIPlaysAll", "party: GREAT LEAGUE: the new party has its name (OK at (936, 1270))", held});
        check(named.why == "OK does not close it - CANCEL", "the parties: a step of the second league is told as the reason");
        check(party_result(2, 2, false, {held}).outcome == Outcome::WORKED && party_result(1, 2, true, {held}).outcome == Outcome::NOTHING
            && party_result(0, 1, false, {held}).why == "not every league got its party", "the parties: all of them, and cut short");
        check(teams_result(true, false, {"scan: APPRAISE is not in the menu (x)", u("scan: 12 Pokémon read in 3 min (12 in the collection of ares)")}).outcome == Outcome::WORKED
            && teams_result(true, false, {"scan: APPRAISE is not in the menu (x)", u("scan: 0 Pokémon read in 3 min")}).outcome == Outcome::FAILED
            && teams_result(true, true, {}).outcome == Outcome::NOTHING && teams_result(true, false, {}).outcome == Outcome::WORKED
            && teams_result(false, false, {"leagues: not read - x"}).why == "not read - x", "the weekly round: read, not read, and cut short");
    }
    {
        check(round_goes_on("scan: 12: azumarill CP 1498 IVs 0/15/15 level 40 (12)") && round_goes_on("teams: ho_oh CP 2151: moves None / FIRE_BLAST, candy None, XL None")
            && round_goes_on("tags: Azumarill CP 1498 has the tag 'Great League'") && round_goes_on("party: slot 1: Azumarill CP 1498 at (1, 2)"),
            "the weekly round goes on: no reason to say that the bot is stuck");
        check(!round_goes_on("scan: the appraisal bars did not come (debug/g_scan_appraise.png)") && !round_goes_on("teams: weekly round for ares - the leagues changed")
            && !round_goes_on("party: tapping the tab PARTY at (1, 2)") && !round_goes_on(""), "a line of the weekly round that is no next Pokemon");
        check(round_goes_on(u("gift from somebody opened ✔")) && round_goes_on(u("gift sent to somebody else ✔")) && round_goes_on("bag clean-up: discarded 12 Super Potion")
            && round_goes_on("bag clean-up: discarded 3 Potion (2 fewer than wanted)"), "gifts and the bag go on: no reason to say that the bot is stuck");
        check(!round_goes_on("gifts: checking friend list") && !round_goes_on(u("gifts: the friend list is there already - no gift sent to somebody"))
            && !round_goes_on("bag clean-up: done - 0 items discarded") && !round_goes_on("bag clean-up: Razz Berry: 12 - kept"), "a line of the gifts or the bag that did nothing");
    }
    {
        check(bag_result(120, {}).outcome == Outcome::WORKED, "the bag: items discarded is a success");
        const Result r = bag_result(0, {"bag clean-up: Potion: its number was not read - left as it is", "bag clean-up: done - 0 items discarded"});
        check(r.outcome == Outcome::FAILED && r.why == "Potion: its number was not read - left as it is", "the bag: a number that was not read");
        check(bag_result(0, {"bag clean-up: Razz Berry: 12 - kept", "bag clean-up: done - 0 items discarded"}).why.find("numbers to keep") != std::string::npos,
            "the bag: all of it is kept");
    }
    {
        const std::optional<Result> none = spin_result(false, {"spin failed (3% of the ring is purple, 1% before the swipes) - closing stop",
            u("the PokéStops take no spin now (2 times in a row) - leaving them alone for 10 min")});
        check(none->outcome == Outcome::FAILED && none->why == "spin failed (3% of the ring is purple, 1% before the swipes)", "a stop that took no spin, with what was seen");
        check(spin_result(false, {"spin refused (the game says 'TRY AGAIN LATER.', and the bag is not full)"})->why.find("TRY AGAIN") != std::string::npos,
            "a stop that says no, with what the game says");
        check(spin_result(false, {"stop already spun - closing"})->outcome == Outcome::NOTHING, "a stop spun before is no failure");
    }
    {
        LineWatch watch;
        check(!watch.line("encounter opened", 1).has_value(), "a Pokemon that came by itself is no tap");
        watch.line(u("Pokémon on map (218, 1375) [0.94] - tapping"), 10);
        std::optional<LineWatch::Note> n = watch.line("no encounter after tapping (218, 1375) [unknown screen] - skipping for 30 min (nothing opened there before either)", 18);
        check(n.has_value() && n->part == QString(OPEN) && n->result.outcome == Outcome::FAILED && n->seconds == 8.0 && n->kind == Kind::LUCK, "a tap that opened nothing, with its time");
        check(!watch.line(u("Pokémon on map (1, 2) [0.34] gone at second look (0.1) - looking again"), 20).has_value()
            && !watch.line("encounter opened", 21).has_value(), "a Pokemon that was gone was not tapped");
        watch.line(u("restarting Pokémon GO"), 100);
        n = watch.line(u("Pokémon GO is on the map (40 s after starting; closing the old game took 1.0 s, first screenshot after 4 s)"), 140);
        check(n.has_value() && n->part == QString(START) && n->result.outcome == Outcome::WORKED && n->seconds == 40.0, "the game started");
    }
    return failed;
}


}
}
}
}
