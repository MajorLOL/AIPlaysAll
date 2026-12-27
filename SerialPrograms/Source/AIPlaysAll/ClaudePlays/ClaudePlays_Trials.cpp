/*  AIPlaysAll AI Plays: Trials
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <utility>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QString>
#include <QTemporaryDir>
#include <QUrl>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "AIPlaysAll/Assistant/Assistant_AiService.h"
#include "ClaudePlays_Trials.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


using Assistant::AiService;
using Assistant::PlayAi;
using Price = Assistant::PlayAiFacts::Price;


namespace{

template <typename Type>
struct Slug{
    Type value;
    const char* slug;
};
const Slug<TryEnd> END_SLUGS[] = {
    {TryEnd::SOLVED,        "solved"},
    {TryEnd::LOST,          "lost"},
    {TryEnd::WRONG_DONE,    "wrong-done"},
    {TryEnd::GAVE_UP,       "gave-up"},
    {TryEnd::ACTIONS,       "actions"},
    {TryEnd::COST,          "cost"},
    {TryEnd::TIME,          "time"},
    {TryEnd::NOT_PLAYED,    "not-played"},
};
const Slug<Price> PRICE_SLUGS[] = {
    {Price::FREE,       "free"},
    {Price::PLAN,       "plan"},
    {Price::KNOWN,      "known"},
    {Price::UNKNOWN,    "unknown"},
};
const Slug<AiService> SERVICE_SLUGS[] = {
    {AiService::CLAUDE,     "claude"},
    {AiService::OPENAI,     "openai"},
    {AiService::CHATGPT,    "chatgpt"},
    {AiService::OPENROUTER, "openrouter"},
    {AiService::LOCAL,      "local"},
};

template <typename Type, size_t COUNT>
const char* slug_of(const Slug<Type> (&slugs)[COUNT], Type value){
    for (const Slug<Type>& entry : slugs){
        if (entry.value == value){
            return entry.slug;
        }
    }
    return "";
}
template <typename Type, size_t COUNT>
bool read_slug(const Slug<Type> (&slugs)[COUNT], const std::string& slug, Type& value){
    for (const Slug<Type>& entry : slugs){
        if (slug == entry.slug){
            value = entry.value;
            return true;
        }
    }
    return false;
}

QString qt(const std::string& text){
    return QString::fromStdString(text);
}
QString escaped(const std::string& text){
    return qt(text).toHtmlEscaped();
}
const QString YES_MARK = QString::fromUtf8("\xe2\x9c\x93");
const QString NO_MARK = QString::fromUtf8("\xe2\x9c\x97");

//  "12" or "12.5"
QString number(double value){
    const double rounded = std::round(value * 10) / 10;
    return QString::number(rounded, 'f', rounded == std::floor(rounded) ? 0 : 1);
}
QString minutes(double seconds){
    return seconds < 90
        ? tr_ui("%1 s").arg(QString::number(seconds, 'f', 0))
        : tr_ui("%1 min").arg(QString::number(seconds / 60, 'f', 1));
}

//  The tasks that every one of these AIs solved at least once.
std::vector<size_t> solved_by_all(const std::vector<AiStanding>& standings, size_t first, size_t last, size_t trials){
    std::vector<size_t> common;
    for (size_t trial = 0; trial < trials; trial++){
        bool all = true;
        for (size_t index = first; index < last; index++){
            all = all && standings[index].cells[trial].solved > 0;
        }
        if (all){
            common.push_back(trial);
        }
    }
    return common;
}
double mean_actions(const AiStanding& standing, const std::vector<size_t>& trials){
    double sum = 0;
    for (size_t trial : trials){
        sum += standing.cells[trial].mean_actions();
    }
    return trials.empty() ? 0 : sum / (double)trials.size();
}
bool same(double x, double y){
    return std::abs(x - y) < 1e-9;
}
std::optional<double> usd_for_each(Price price, double usd, size_t solved){
    if (solved == 0 || (price != Price::KNOWN && price != Price::FREE)){
        return std::nullopt;
    }
    return price == Price::FREE ? 0 : usd / (double)solved;
}
//  The later try can have another price than the ones before it.
Price together(Price x, Price y){
    if (x == Price::UNKNOWN || y == Price::UNKNOWN){
        return Price::UNKNOWN;
    }
    return x == Price::KNOWN || y == Price::KNOWN ? Price::KNOWN : x;
}

}   //  namespace



const char* try_end_slug(TryEnd end){
    return slug_of(END_SLUGS, end);
}
std::string try_end_words(TryEnd end){
    switch (end){
    case TryEnd::SOLVED:        return tr_ui("Solved").toStdString();
    case TryEnd::LOST:          return tr_ui("Lost").toStdString();
    case TryEnd::WRONG_DONE:    return tr_ui("Said that it was done, and it was not").toStdString();
    case TryEnd::GAVE_UP:       return tr_ui("Gave up").toStdString();
    case TryEnd::ACTIONS:       return tr_ui("Used up its actions").toStdString();
    case TryEnd::COST:          return tr_ui("Used up its money").toStdString();
    case TryEnd::TIME:          return tr_ui("Used up its time").toStdString();
    case TryEnd::NOT_PLAYED:    return tr_ui("Could not play (does not count)").toStdString();
    }
    return "";
}


bool fits_limits(const TrialTry& earlier, const TrialLimits& now){
    //  A limit then that is no lower than the one now.
    const auto as_far = [](double then, double limit){
        return then <= 0 || (limit > 0 && then >= limit - 1e-9);
    };
    const auto within = [](double used, double limit){
        return limit <= 0 || used <= limit + 1e-9;
    };
    if (earlier.limits.actions == 0){
        //  It does not say.
        return false;
    }
    switch (earlier.end){
    case TryEnd::ACTIONS:   return as_far((double)earlier.limits.actions, (double)now.actions);
    case TryEnd::COST:      return as_far(earlier.limits.cost_usd, now.cost_usd);
    case TryEnd::TIME:      return as_far(earlier.limits.minutes, now.minutes);
    case TryEnd::SOLVED:
    case TryEnd::LOST:
    case TryEnd::WRONG_DONE:
    case TryEnd::GAVE_UP:
    case TryEnd::NOT_PLAYED:
        break;
    }
    return
        within((double)earlier.actions, (double)now.actions) && within(earlier.cost_usd, now.cost_usd) &&
        within(earlier.seconds, now.minutes * 60);
}

Price settle_price(const Assistant::PlayAiFacts& facts, const Assistant::PlayUsage& usage){
    if (facts.price == Price::PLAN || usage.requests == 0){
        return facts.price;
    }
    if (!usage.cost_known){
        return Price::UNKNOWN;
    }
    switch (facts.price){
    case Price::FREE:       return usage.cost_usd > 0 ? Price::KNOWN : Price::FREE;
    //  The service says with each answer what it cost.
    case Price::UNKNOWN:    return facts.estimated ? Price::UNKNOWN : Price::KNOWN;
    case Price::KNOWN:
    case Price::PLAN:
        break;
    }
    return facts.price;
}


std::optional<double> AiStanding::usd_per_solved() const{
    return usd_for_each(price, cost_usd, solved);
}
std::optional<double> AiStanding::common_usd_per_solved() const{
    return compared ? usd_for_each(price, common_usd, common_solved) : std::nullopt;
}

TrialTable make_trial_table(const std::vector<TrialTry>& tries){
    TrialTable table;
    for (const TrialTry& played : tries){
        size_t trial = 0;
        while (trial < table.trials.size() && table.trials[trial].id != played.trial){
            trial++;
        }
        if (trial == table.trials.size()){
            table.trials.push_back(TrialTable::Trial{played.trial, played.trial_name});
        }
        size_t index = 0;
        while (index < table.standings.size() && !(table.standings[index].ai == played.ai)){
            index++;
        }
        if (index == table.standings.size()){
            AiStanding standing;
            standing.ai = played.ai;
            standing.name = played.ai_name;
            standing.price = played.price;
            table.standings.push_back(std::move(standing));
        }
        AiStanding& standing = table.standings[index];
        if (standing.cells.size() <= trial){
            standing.cells.resize(trial + 1);
        }
        AiStanding::Cell& cell = standing.cells[trial];
        //  (Also what a try cost that broke off: it is paid for.)
        standing.tokens += played.tokens;
        standing.cost_usd += played.cost_usd;
        cell.cost_usd += played.cost_usd;
        standing.price = together(standing.price, played.price);
        standing.dropped_out = !played.counts();
        if (!played.counts()){
            standing.not_played++;
            cell.not_played++;
            continue;
        }
        standing.tried++;
        standing.actions += played.actions;
        standing.seconds += played.seconds;
        standing.thinking_seconds += played.thinking_seconds;
        standing.turns += played.turns;
        cell.tried++;
        if (played.solved()){
            standing.solved++;
            cell.solved++;
            cell.actions_solved += played.actions;
        }
    }
    for (AiStanding& standing : table.standings){
        standing.cells.resize(table.trials.size());
    }

    //  An AI that could not be reached any more missed the tasks from there on
    //  (perhaps after some tries of the same task): it would leave little to
    //  compare the others by.
    for (AiStanding& standing : table.standings){
        standing.compared = standing.tried > 0;
        for (size_t trial = 0; trial < table.trials.size(); trial++){
            const bool others = std::any_of(table.standings.begin(), table.standings.end(), [&](const AiStanding& each){
                return each.cells[trial].tried > 0;
            });
            const AiStanding::Cell& cell = standing.cells[trial];
            if (others && cell.tried == 0 && (cell.not_played > 0 || standing.dropped_out)){
                standing.compared = false;
            }
        }
        table.compared += standing.compared ? 1 : 0;
    }
    if (table.compared == 0){
        //  Each of them dropped out somewhere.
        for (AiStanding& standing : table.standings){
            standing.compared = standing.tried > 0;
            table.compared += standing.compared ? 1 : 0;
        }
    }
    for (size_t trial = 0; trial < table.trials.size(); trial++){
        const bool all = std::all_of(table.standings.begin(), table.standings.end(), [&](const AiStanding& standing){
            return !standing.compared || standing.cells[trial].tried > 0;
        });
        if (all && table.compared > 0){
            table.common.push_back(trial);
        }
    }
    for (AiStanding& standing : table.standings){
        for (size_t trial : table.common){
            const AiStanding::Cell& cell = standing.cells[trial];
            standing.common_tried += cell.tried;
            standing.common_solved += cell.solved;
            standing.common_usd += cell.cost_usd;
            if (cell.tried > 0){
                standing.common_rate += (double)cell.solved / (double)cell.tried / (double)table.common.size();
            }
        }
    }

    //  (An AI that could not play at all goes last.)
    std::stable_sort(table.standings.begin(), table.standings.end(), [](const AiStanding& x, const AiStanding& y){
        if (x.compared != y.compared){
            return x.compared;
        }
        if ((x.tried == 0) != (y.tried == 0)){
            return y.tried == 0;
        }
        return !same(x.common_rate, y.common_rate) && x.common_rate > y.common_rate;
    });
    //  Those that solved as large a part: by the actions they took for what all
    //  of them solved, then by what it cost.
    for (size_t first = 0; first < table.compared;){
        size_t last = first + 1;
        while (last < table.compared && same(table.standings[last].common_rate, table.standings[first].common_rate)){
            last++;
        }
        const std::vector<size_t> common = solved_by_all(table.standings, first, last, table.trials.size());
        std::stable_sort(
            table.standings.begin() + (ptrdiff_t)first, table.standings.begin() + (ptrdiff_t)last,
            [&](const AiStanding& x, const AiStanding& y){
                const double actions_x = mean_actions(x, common);
                const double actions_y = mean_actions(y, common);
                if (!same(actions_x, actions_y)){
                    return actions_x < actions_y;
                }
                const std::optional<double> cost_x = x.common_usd_per_solved();
                const std::optional<double> cost_y = y.common_usd_per_solved();
                return cost_x && (!cost_y || *cost_x < *cost_y);
            }
        );
        if (first == 0 && last > 1){
            table.clear_winner =
                !common.empty() &&
                !same(mean_actions(table.standings[0], common), mean_actions(table.standings[1], common));
        }else if (first == 0){
            table.clear_winner = table.standings[0].common_solved > 0;
        }
        first = last;
    }

    std::optional<double> lowest;
    for (size_t index = 0; index < table.standings.size(); index++){
        const std::optional<double> cost = table.standings[index].common_usd_per_solved();
        if (cost && (!lowest || *cost < *lowest)){
            lowest = cost;
            table.cheapest = index;
        }
    }

    bool counted = false;
    for (size_t trial : table.common){
        for (const AiStanding& standing : table.standings){
            if (!standing.compared){
                continue;
            }
            const size_t these = standing.cells[trial].tried;
            table.even = table.even && these == table.standings.front().cells[trial].tried;
            table.least_tries = counted ? std::min(table.least_tries, these) : these;
            counted = true;
        }
    }

    const auto is_compared = [&](const TrialTry& played){
        return played.counts() && std::any_of(table.standings.begin(), table.standings.end(), [&](const AiStanding& each){
            return each.compared && each.ai == played.ai;
        });
    };
    for (const TrialTry& poor : tries){
        if (poor.end != TryEnd::COST || !is_compared(poor)){
            continue;
        }
        const double had = poor.limits.cost_usd;
        for (const TrialTry& rich : tries){
            if (
                rich.trial == poor.trial && !(rich.ai == poor.ai) && is_compared(rich) && rich.cost_usd > had &&
                (rich.limits.cost_usd <= 0 || rich.limits.cost_usd > had * 1.01)
            ){
                table.uneven_money = true;
            }
        }
    }
    return table;
}


std::string trial_cost_words(double usd, Price price){
    switch (price){
    case Price::FREE:       return tr_ui("free").toStdString();
    case Price::PLAN:       return tr_ui("on your plan").toStdString();
    case Price::KNOWN:      break;
    case Price::UNKNOWN:    return tr_ui("not known").toStdString();
    }
    //  Small amounts: that is the difference between these models.
    return (usd > 0 && usd < 0.0001
        ? QString("< $0.0001")
        : "$" + QString::number(usd, 'f', usd < 0.1 ? 4 : 2)
    ).toStdString();
}

std::vector<std::string> trial_verdict(const TrialTable& table){
    std::vector<std::string> lines;
    const auto say = [&](const QString& line){
        lines.push_back(line.toStdString());
    };
    if (table.standings.empty()){
        return lines;
    }
    const auto score = [](const AiStanding& standing){
        return tr_ui("%1 of %2 solved").arg(standing.common_solved).arg(standing.common_tried);
    };
    const bool several = table.compared > 1;
    const AiStanding& best = table.standings.front();
    if (std::all_of(table.standings.begin(), table.standings.end(), [](const AiStanding& each){ return each.solved == 0; })){
        say(tr_ui("No AI solved a task."));
    }else if (!several){
        say(tr_ui("%1: %2.").arg(qt(best.name), score(best)));
    }else if (table.common.empty()){
        say(tr_ui("These AIs did not play the same tasks, so they cannot be compared."));
    }else{
        const AiStanding& next = table.standings[1];
        if (!same(best.common_rate, next.common_rate)){
            say(tr_ui("Best: %1, with %2. Next comes %3, with %4.").arg(qt(best.name), score(best), qt(next.name), score(next)));
        }else if (table.clear_winner){
            say(tr_ui("Best: %1, with %2. %3 did as well, with %4, but took more actions.").arg(
                qt(best.name), score(best), qt(next.name), score(next)
            ));
        }else{
            say(tr_ui("%1, with %2, and %3, with %4, played equally well.").arg(
                qt(best.name), score(best), qt(next.name), score(next)
            ));
        }
    }

    if (table.cheapest && several){
        //  (Two local models both cost nothing.)
        const double lowest = table.standings[*table.cheapest].common_usd_per_solved().value_or(0);
        QString names;
        for (const AiStanding& standing : table.standings){
            const std::optional<double> cost = standing.common_usd_per_solved();
            if (cost && same(*cost, lowest)){
                names += (names.isEmpty() ? "" : ", ") + qt(standing.name);
            }
        }
        say(lowest <= 0
            ? tr_ui("Cheapest: %1 (costs nothing).").arg(names)
            : tr_ui("Cheapest: %1 (about %2 for each solved task).").arg(names, qt(trial_cost_words(lowest, Price::KNOWN)))
        );
    }
    for (const AiStanding& standing : table.standings){
        if (standing.price == Price::PLAN){
            say(tr_ui(
                "%1 plays on your ChatGPT plan: no bill for each request, but it uses up a part of what the plan allows."
            ).arg(qt(standing.name)));
        }else if (standing.price == Price::UNKNOWN && standing.tried > 0){
            say(tr_ui("The price of %1 is not known, so it is not compared on cost.").arg(qt(standing.name)));
        }
        if (standing.not_played > 0){
            say(tr_ui("%1 could not play %2 times: those tries do not count. The report says why.").arg(qt(standing.name)).arg(standing.not_played));
        }
        if (!standing.compared && standing.tried > 0){
            say(tr_ui("%1 missed a task that way, so it is not compared with the others.").arg(qt(standing.name)));
        }
    }

    if (several && !table.common.empty() && table.common.size() < table.trials.size()){
        QString names;
        for (size_t trial : table.common){
            names += (names.isEmpty() ? "" : ", ") + tr_ui(qt(table.trials[trial].name));
        }
        say(tr_ui("Not every AI played every task. This goes by the ones that all of them played: %1.").arg(names));
    }
    if (several && !table.even){
        say(tr_ui("Not every AI had each task as many times, so compare them with care."));
    }
    if (several && table.uneven_money){
        say(tr_ui("Not every AI was allowed as much money for the same task, so compare them with care."));
    }
    if (several && !table.common.empty() && table.least_tries < 3){
        say(tr_ui(
            "With fewer than three tries for each task, luck plays a large part: the same AI does not play the same "
            "way twice."
        ));
    }
    return lines;
}


std::string trial_table_html(const TrialTable& table){
    if (table.standings.empty()){
        return "";
    }
    QString html = "<table cellspacing='0' cellpadding='4'><tr>";
    const auto head = [&](const QString& text){
        html += "<th align='left'>" + text + "</th>";
    };
    head(tr_ui("AI").toHtmlEscaped());
    head(tr_ui("Solved").toHtmlEscaped());
    for (const TrialTable::Trial& trial : table.trials){
        head(tr_ui(qt(trial.name)).toHtmlEscaped());
    }
    head(tr_ui("Cost").toHtmlEscaped());
    head(tr_ui("Cost for each solved task").toHtmlEscaped());
    head(tr_ui("Thinks for").toHtmlEscaped());
    html += "</tr>";
    for (const AiStanding& standing : table.standings){
        const auto cell = [&](const QString& text){
            html += "<td>" + text + "</td>";
        };
        html += "<tr>";
        cell("<b>" + escaped(standing.name) + "</b>");
        cell(tr_ui("%1 of %2").arg(standing.solved).arg(standing.tried));
        for (const AiStanding::Cell& task : standing.cells){
            if (task.tried == 0){
                cell(task.not_played > 0 ? QString("?") : QString("-"));
                continue;
            }
            //  How often it was solved, and in how many actions.
            QString text = task.solved > 0 ? YES_MARK : NO_MARK;
            if (task.tried > 1){
                text += QString(" %1/%2").arg(task.solved).arg(task.tried);
            }
            if (task.solved > 0){
                text += " (" + number(task.mean_actions()) + ")";
            }
            cell(text);
        }
        cell(escaped(trial_cost_words(standing.cost_usd, standing.price)));
        const std::optional<double> each = standing.usd_per_solved();
        cell(each ? escaped(trial_cost_words(*each, standing.price)) : QString("-"));
        cell(standing.turns == 0 ? QString("-") : tr_ui("%1 s a turn").arg(
            QString::number(standing.thinking_seconds / (double)standing.turns, 'f', 1)
        ));
        html += "</tr>";
    }
    html += "</table>";
    return html.toStdString();
}


std::string trial_stop_words(const TrialStop& stop){
    const auto usd = [](double amount){
        return qt(trial_cost_words(amount, Price::KNOWN));
    };
    switch (stop.kind){
    case TrialStop::Kind::NOT:
        break;
    case TrialStop::Kind::NO_BEGINNING:
        return tr_ui("No AI solved \"%1\", so \"%2\" cannot begin.").arg(
            tr_ui(qt(stop.task)), tr_ui(qt(stop.next_task))
        ).toStdString();
    case TrialStop::Kind::TOTAL_COST:
        return (stop.reserved_usd > 0
            ? tr_ui(
                "The next tries could go over the most that everything together may cost (%1): about %2 is spent, and %3 is set "
                "aside for AIs whose price is not known."
            ).arg(usd(stop.total_usd), usd(stop.spent_usd), usd(stop.reserved_usd))
            : tr_ui(
                "The next tries could go over the most that everything together may cost (%1): about %2 is spent."
            ).arg(usd(stop.total_usd), usd(stop.spent_usd))
        ).toStdString();
    case TrialStop::Kind::NOBODY:
        return (tr_ui("None of the AIs can be reached.") + " " + qt(stop.note)).trimmed().toStdString();
    }
    return "";
}


bool TrialBudget::Payer::pays() const{
    return facts.price != Price::FREE && facts.price != Price::PLAN;
}
bool TrialBudget::Payer::counted() const{
    return facts.price == Price::KNOWN || (facts.price == Price::UNKNOWN && facts.estimated);
}

namespace{

//  Less than this buys no try.
const double LEAST_USD = 0.01;
const double ROUNDING_USD = 1e-10;

}   //  namespace

TrialBudget::TrialBudget(double total_usd, double try_usd, size_t tries)
    : m_total(std::max(total_usd, 0.0))
    , m_try(m_total > 0 && (try_usd <= 0 || try_usd > m_total) ? m_total : std::max(try_usd, 0.0))
    , m_share(m_total / (double)std::max<size_t>(tries, 1))
    , m_least(m_try > 0 ? std::min(m_try, LEAST_USD) : LEAST_USD)
{}
double TrialBudget::most_for(const Payer& payer, double scale) const{
    if (!payer.counted()){
        return m_try;
    }
    const double before = payer.dearest_usd <= 0 ? m_try : std::max(payer.dearest_usd, m_least);
    return std::min(m_try, std::max(m_least, scale * std::min(before, m_try)));
}
double TrialBudget::kept_for(const Payer& payer, double scale) const{
    if (!payer.pays()){
        return 0;
    }
    return payer.counted() ? most_for(payer, scale) + payer.over_usd : m_share;
}
bool TrialBudget::begin_round(const std::vector<Payer>& payers){
    if (m_total <= 0){
        return true;
    }
    const auto fits = [&](double scale){
        double all = 0;
        for (const Payer& each : payers){
            all += kept_for(each, scale);
        }
        return all <= left() + ROUNDING_USD;
    };
    //  Enough for every AI to use the limit of a try.
    m_scale = m_try / m_least;
    if (fits(m_scale)){
        return true;
    }
    if (!fits(0)){
        return false;
    }
    double too_much = m_scale;
    m_scale = 0;
    for (int step = 0; step < 60; step++){
        const double middle = (m_scale + too_much) / 2;
        (fits(middle) ? m_scale : too_much) = middle;
    }
    //  With a good deal less than they needed before, they would only fail.
    const bool played = std::any_of(payers.begin(), payers.end(), [](const Payer& each){
        return each.pays() && each.counted() && each.dearest_usd > 0;
    });
    return !played || m_scale >= 0.9;
}
std::optional<double> TrialBudget::allow(const Payer& payer, const std::vector<Payer>& after) const{
    if (m_total <= 0){
        return m_try;
    }
    double most = left() - payer.over_usd;
    for (const Payer& each : after){
        most -= kept_for(each, m_scale);
    }
    const double allowed = std::min(most_for(payer, m_scale), most);
    if (!payer.pays() || !payer.counted()){
        //  (Should it cost something after all; or nobody can say what.)
        return std::max(allowed, m_least);
    }
    //  (begin_round() uses the money up to ROUNDING_USD.)
    if (allowed < m_least - 2 * ROUNDING_USD){
        return std::nullopt;
    }
    return allowed;
}
void TrialBudget::count(Payer& payer, const Assistant::PlayUsage& usage, TryEnd end, double allowed_usd){
    if (payer.pays() && payer.counted() && allowed_usd > 0){
        payer.over_usd = std::max(payer.over_usd, usage.cost_usd - allowed_usd);
    }
    payer.facts.price = settle_price(payer.facts, usage);
    if (payer.facts.price == Price::PLAN){
        return;
    }
    m_spent += usage.cost_usd;
    if (end != TryEnd::NOT_PLAYED){
        //  (One that broke off says little about what a whole one costs.)
        payer.dearest_usd = std::max(payer.dearest_usd, usage.cost_usd);
    }
    if (m_total <= 0 || !payer.pays()){
        return;
    }
    double most = 0;
    if (usage.requests > 0){
        most = usage.cost_known && payer.counted() ? 0 : m_share;
    }else if (end == TryEnd::TIME){
        //  Broken off before the first answer: it is paid for all the same.
        most = payer.counted() ? allowed_usd : m_share;
    }
    m_reserved += std::max(most - usage.cost_usd, 0.0);
}
TrialStop TrialBudget::stop() const{
    TrialStop stop;
    stop.kind = TrialStop::Kind::TOTAL_COST;
    stop.total_usd = m_total;
    stop.spent_usd = m_spent;
    stop.reserved_usd = m_reserved;
    return stop;
}


std::string trial_results_html(
    const std::vector<TrialTry>& tries, const std::string& report_path, const TrialStop& stop
){
    QString html;
    const TrialTable table = make_trial_table(tries);
    for (const std::string& line : trial_verdict(table)){
        html += "<b>" + escaped(line) + "</b><br>";
    }
    if (stop){
        html += escaped(trial_stop_words(stop)) + "<br>";
    }
    if (tries.empty()){
        return html.toStdString();
    }
    html += qt(trial_table_html(table));
    html += tr_ui("Between brackets: the actions it took.").toHtmlEscaped() + " <a href=\"" +
        QUrl::fromLocalFile(QFileInfo(qt(report_path)).absoluteFilePath()).toString(QUrl::FullyEncoded).toHtmlEscaped() +
        "\">" + tr_ui("The report, with every try").toHtmlEscaped() + "</a>";
    return html.toStdString();
}


std::string trial_report_html(
    const std::string& game, const std::vector<TrialTry>& tries, const std::vector<TrialTry>& earlier
){
    const QString title = tr_ui("Which AI plays best?");
    QString html =
        "<!DOCTYPE html>\n<html><head><meta charset=\"utf-8\">\n<title>" + title.toHtmlEscaped() + "</title>\n<style>\n"
        ":root{color-scheme:light dark}\n"
        "body{font:16px/1.5 system-ui,sans-serif;max-width:1100px;margin:2rem auto;padding:0 1rem}\n"
        "table{border-collapse:collapse;margin:1rem 0;display:block;overflow-x:auto}\n"
        "th,td{text-align:left;vertical-align:top;padding:.4rem .7rem;border-bottom:1px solid #8886}\n"
        "h2{margin-top:2.2rem}\n.small{opacity:.75;font-size:.9rem}\n"
        "</style></head><body>\n";
    html += "<h1>" + title.toHtmlEscaped() + "</h1>\n";
    html += "<p>" + escaped(game) + (tries.empty() ? QString() : ", " + escaped(tries.back().when)) + "</p>\n";

    const auto overview = [&](const std::vector<TrialTry>& these){
        const TrialTable table = make_trial_table(these);
        for (const std::string& line : trial_verdict(table)){
            html += "<p>" + escaped(line) + "</p>\n";
        }
        html += qt(trial_table_html(table)) + "\n";
    };
    overview(tries);
    html += "<p class=\"small\">" + tr_ui(
        "Between brackets: the actions it took, on average, for a task that it solved. An action is one thing that the AI "
        "has the program do: a look, some button presses, a walk, a whole battle. Costs are estimated from the public "
        "prices; the invoice of the service is what counts."
    ).toHtmlEscaped() + "</p>\n";

    if (!earlier.empty()){
        std::vector<TrialTry> all = earlier;
        all.insert(all.end(), tries.begin(), tries.end());
        html += "<h2>" + tr_ui("Together with the comparisons before this one").toHtmlEscaped() + "</h2>\n";
        overview(all);
        const bool other_build = std::any_of(earlier.begin(), earlier.end(), [&](const TrialTry& old){
            return !tries.empty() && old.build != tries.back().build;
        });
        if (other_build){
            html += "<p class=\"small\">" + tr_ui(
                "Some of these were played with another build of the program, which may have helped the AIs in another way."
            ).toHtmlEscaped() + "</p>\n";
        }
    }

    html += "<h2>" + tr_ui("Every try").toHtmlEscaped() + "</h2>\n<table><tr>";
    for (const QString& head : {
        tr_ui("Task"), tr_ui("AI"), tr_ui("How it ended"), tr_ui("Actions"), tr_ui("Cost"), tr_ui("Time"), tr_ui("Note")
    }){
        html += "<th>" + head.toHtmlEscaped() + "</th>";
    }
    html += "</tr>\n";
    for (const TrialTry& played : tries){
        QString end = qt(try_end_words(played.end));
        if (!played.checked && played.counts()){
            end += " (" + tr_ui("the AI's own word, not checked") + ")";
        }
        html += "<tr><td>" + tr_ui(qt(played.trial_name)).toHtmlEscaped() + "</td><td>" + escaped(played.ai_name) + "</td><td>" +
            end.toHtmlEscaped() + "</td><td>" + QString::number(played.actions) + "</td><td>" +
            escaped(trial_cost_words(played.cost_usd, played.price)) + "</td><td>" + minutes(played.seconds).toHtmlEscaped() +
            "</td><td>" + escaped(played.note) + "</td></tr>\n";
    }
    html += "</table>\n</body></html>\n";
    return html.toStdString();
}



std::vector<TrialTry> load_tries(const std::string& path, std::string* damaged){
    std::vector<TrialTry> tries;
    if (!QFile::exists(qt(path))){
        return tries;
    }
    JsonValue json;
    try{
        json = load_json_file(path);
    }catch (Exception&){}
    const JsonObject* file = json.to_object();
    const JsonArray* list = file == nullptr ? nullptr : file->get_array("tries");
    if (list == nullptr){
        //  These were paid for: perhaps the user can save something of it.
        const std::string aside = path + ".damaged";
        QFile::remove(qt(aside));
        if (!QFile::rename(qt(path), qt(aside))){
            throw FileException(nullptr, PA_CURRENT_FUNCTION, "The results of earlier comparisons cannot be read.", path);
        }
        if (damaged != nullptr){
            *damaged = aside;
        }
        return tries;
    }
    for (const JsonValue& value : *list){
        const JsonObject* entry = value.to_object();
        TrialTry played;
        if (
            entry == nullptr ||
            !read_slug(SERVICE_SLUGS, entry->get_string_default("service"), played.ai.service) ||
            !read_slug(END_SLUGS, entry->get_string_default("end"), played.end) ||
            !read_slug(PRICE_SLUGS, entry->get_string_default("price"), played.price) ||
            !entry->read_string(played.ai.model, "model") || !entry->read_string(played.trial, "trial")
        ){
            continue;
        }
        played.ai_name = entry->get_string_default("name");
        played.trial_name = entry->get_string_default("trial_name");
        played.beginning = entry->get_string_default("beginning");
        played.checked = entry->get_boolean_default("checked", true);
        entry->read_integer(played.actions, "actions");
        entry->read_integer(played.requests, "requests");
        entry->read_integer(played.tokens, "tokens");
        entry->read_integer(played.turns, "turns");
        played.cost_usd = entry->get_double_default("cost_usd");
        played.seconds = entry->get_double_default("seconds");
        played.thinking_seconds = entry->get_double_default("thinking_seconds");
        played.note = entry->get_string_default("note");
        played.when = entry->get_string_default("when");
        entry->read_integer(played.limits.actions, "max_actions");
        played.limits.cost_usd = entry->get_double_default("max_cost_usd");
        played.limits.minutes = entry->get_double_default("max_minutes");
        played.build = entry->get_string_default("build");
        tries.push_back(std::move(played));
    }
    return tries;
}

void save_tries(const std::string& path, const std::vector<TrialTry>& tries){
    JsonArray list;
    for (const TrialTry& played : tries){
        JsonObject entry;
        entry["service"] = slug_of(SERVICE_SLUGS, played.ai.service);
        entry["model"] = played.ai.model;
        entry["name"] = played.ai_name;
        entry["trial"] = played.trial;
        entry["trial_name"] = played.trial_name;
        entry["beginning"] = played.beginning;
        entry["end"] = slug_of(END_SLUGS, played.end);
        entry["checked"] = played.checked;
        entry["actions"] = played.actions;
        entry["requests"] = played.requests;
        entry["tokens"] = played.tokens;
        entry["turns"] = played.turns;
        entry["cost_usd"] = played.cost_usd;
        entry["price"] = slug_of(PRICE_SLUGS, played.price);
        entry["seconds"] = played.seconds;
        entry["thinking_seconds"] = played.thinking_seconds;
        entry["note"] = played.note;
        entry["when"] = played.when;
        entry["max_actions"] = played.limits.actions;
        entry["max_cost_usd"] = played.limits.cost_usd;
        entry["max_minutes"] = played.limits.minutes;
        entry["build"] = played.build;
        list.push_back(std::move(entry));
    }
    JsonObject file;
    file["tries"] = std::move(list);
    const QByteArray text = QByteArray::fromStdString(file.dump());
    QSaveFile whole(qt(path));
    if (!whole.open(QIODevice::WriteOnly) || whole.write(text) != text.size() || !whole.commit()){
        throw FileException(nullptr, PA_CURRENT_FUNCTION, "The results could not be written.", path);
    }
}



namespace{

TrialTry test_try(const char* model, const char* trial, TryEnd end, uint64_t actions, double usd, Price price = Price::KNOWN){
    TrialTry played;
    played.ai.model = model;
    played.ai_name = std::string("AI ") + model;
    played.trial = trial;
    played.trial_name = std::string("Task ") + trial;
    played.beginning = "b";
    played.end = end;
    played.actions = actions;
    played.cost_usd = usd;
    played.price = price;
    played.when = "2026-12-26 15:04";
    return played;
}

class Test_ClaudePlaysTrials : public UnitTest{
public:
    Test_ClaudePlaysTrials()
        : UnitTest("AIPlaysAll::ClaudePlays - trials: which AI plays best, and which is the cheapest")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        const auto order = [](const TrialTable& table){
            std::string names;
            for (const AiStanding& standing : table.standings){
                names += standing.ai.model;
            }
            return names;
        };

        {
            //  More solved wins, whatever it costs. The cheapest is by what a
            //  solved task cost, with the tries that failed.
            const TrialTable table = make_trial_table({
                test_try("a", "1", TryEnd::SOLVED, 10, 0.010),
                test_try("b", "1", TryEnd::SOLVED, 30, 0.200),
                test_try("a", "2", TryEnd::ACTIONS, 40, 0.030),
                test_try("b", "2", TryEnd::SOLVED, 20, 0.300),
            });
            check(order(table) == "ba", "more solved comes first: " + order(table));
            check(table.clear_winner && table.even && table.least_tries == 1, "a clear winner, after one try each");
            check(table.cheapest && table.standings[*table.cheapest].ai.model == "a", "the cheapest");
            check(same(table.standings[1].usd_per_solved().value_or(-1), 0.040), "the failed try is paid for too");
            check(table.trials.size() == 2 && table.trials[0].name == "Task 1", "the tasks, in their order");
        }
        {
            //  As many solved: the fewest actions, counted for what both solved.
            const TrialTable table = make_trial_table({
                test_try("a", "1", TryEnd::SOLVED, 12, 0.01),
                test_try("b", "1", TryEnd::SOLVED, 10, 0.02),
                test_try("a", "2", TryEnd::SOLVED, 1, 0.01),
                test_try("b", "2", TryEnd::LOST, 90, 0.02),
                test_try("a", "3", TryEnd::WRONG_DONE, 5, 0.01),
                test_try("b", "3", TryEnd::SOLVED, 50, 0.02),
            });
            check(order(table) == "ba" && table.clear_winner, "the fewest actions for the same tasks: " + order(table));
        }
        {
            //  Equal in all: the cheaper one is first, and nobody is "the best".
            const TrialTable table = make_trial_table({
                test_try("a", "1", TryEnd::SOLVED, 10, 0.02),
                test_try("b", "1", TryEnd::SOLVED, 10, 0.01),
            });
            check(order(table) == "ba" && !table.clear_winner, "equal: " + order(table));
            const std::vector<std::string> verdict = trial_verdict(table);
            check(verdict.size() == 3, "a verdict in three lines: " + std::to_string(verdict.size()));
        }
        {
            //  A try that was not played does not count against the AI, but what
            //  it cost does. Without a price there is no cheapest.
            const TrialTable table = make_trial_table({
                test_try("a", "1", TryEnd::SOLVED, 10, 0, Price::UNKNOWN),
                test_try("b", "1", TryEnd::NOT_PLAYED, 0, 0.01),
                test_try("a", "2", TryEnd::SOLVED, 10, 0, Price::UNKNOWN),
                test_try("b", "2", TryEnd::SOLVED, 40, 0.01),
            });
            const AiStanding& b = table.standings[order(table) == "ab" ? 1 : 0];
            check(order(table) == "ab" && b.tried == 1 && b.not_played == 1 && !b.compared, "not played: " + order(table));
            check(table.compared == 1 && !table.cheapest, "it missed a task: not compared");
            check(same(b.usd_per_solved().value_or(-1), 0.02), "what broke off is paid for");
        }
        {
            //  It got the task at the second go: compared all the same, and a
            //  price that is not known is not a low one.
            const TrialTable table = make_trial_table({
                test_try("a", "1", TryEnd::SOLVED, 10, 0, Price::UNKNOWN),
                test_try("b", "1", TryEnd::NOT_PLAYED, 0, 0.01),
                test_try("b", "1", TryEnd::SOLVED, 40, 0.01),
            });
            check(order(table) == "ab" && table.compared == 2 && table.even, "a second go: " + order(table));
            check(table.cheapest && table.standings[*table.cheapest].ai.model == "b", "unknown is not cheap");
        }
        {
            //  The run ended before "b" played the hard task: that is no merit.
            const TrialTable table = make_trial_table({
                test_try("a", "1", TryEnd::SOLVED, 10, 0.01),
                test_try("b", "1", TryEnd::SOLVED, 20, 0.01),
                test_try("a", "2", TryEnd::LOST, 90, 0.20),
            });
            check(order(table) == "ab" && table.clear_winner && table.common.size() == 1, "by what both played: " + order(table));
            check(same(table.standings[0].common_usd, 0.01) && same(table.standings[0].cost_usd, 0.21), "and its costs");
            const std::vector<std::string> verdict = trial_verdict(table);
            check(verdict.size() == 4 && verdict[2].find("Task 1") != std::string::npos, "it says so");
        }
        {
            //  Nothing in common.
            const TrialTable table = make_trial_table({
                test_try("a", "1", TryEnd::SOLVED, 10, 0.01),
                test_try("b", "2", TryEnd::SOLVED, 20, 0.02),
            });
            check(table.common.empty() && !table.cheapest && !table.clear_winner, "nothing in common");
            check(trial_verdict(table).size() == 1, "and no verdict");
        }
        {
            //  Two that go on do not suffer from the one that dropped out.
            const TrialTable table = make_trial_table({
                test_try("a", "1", TryEnd::SOLVED, 10, 0.01),
                test_try("b", "1", TryEnd::SOLVED, 20, 0.01),
                test_try("c", "1", TryEnd::SOLVED, 5, 0.01),
                test_try("a", "2", TryEnd::LOST, 10, 0.01),
                test_try("b", "2", TryEnd::SOLVED, 20, 0.01),
                test_try("c", "2", TryEnd::NOT_PLAYED, 0, 0),
                test_try("c", "2", TryEnd::NOT_PLAYED, 0, 0),
            });
            check(order(table) == "bac" && table.common.size() == 2 && table.compared == 2, "one dropped out: " + order(table));
        }
        {
            //  It dropped out after one try of the first task.
            const TrialTable table = make_trial_table({
                test_try("a", "1", TryEnd::SOLVED, 10, 0.01),
                test_try("b", "1", TryEnd::SOLVED, 20, 0.01),
                test_try("a", "1", TryEnd::NOT_PLAYED, 0, 0),
                test_try("a", "1", TryEnd::NOT_PLAYED, 0, 0),
                test_try("b", "1", TryEnd::LOST, 20, 0.01),
                test_try("b", "2", TryEnd::SOLVED, 20, 0.01),
                test_try("b", "2", TryEnd::SOLVED, 20, 0.01),
            });
            check(order(table) == "ba" && table.compared == 1 && table.common.size() == 2, "dropped out half-way: " + order(table));
        }
        {
            //  It could not be reached once, and played on: the task that it did
            //  not get to yet is not held against it.
            std::vector<TrialTry> tries{
                test_try("b", "1", TryEnd::NOT_PLAYED, 0, 0),
                test_try("b", "1", TryEnd::SOLVED, 10, 0.01),
                test_try("a", "1", TryEnd::SOLVED, 20, 0.01),
                test_try("a", "2", TryEnd::SOLVED, 20, 0.01),
            };
            const TrialTable table = make_trial_table(tries);
            check(order(table) == "ba" && table.compared == 2 && table.common == std::vector<size_t>{0}, "one hiccup: " + order(table));
            tries.push_back(test_try("b", "2", TryEnd::NOT_PLAYED, 0, 0));
            check(make_trial_table(tries).compared == 1, "but the task that it missed is");
        }
        {
            //  Out of money with less than the other one had, and needed.
            std::vector<TrialTry> tries{
                test_try("a", "1", TryEnd::SOLVED, 20, 0.30),
                test_try("b", "1", TryEnd::COST, 20, 0.21),
            };
            tries[0].limits.cost_usd = 0.5;
            tries[1].limits.cost_usd = 0.2;
            const size_t lines = trial_verdict(make_trial_table(tries)).size();
            check(make_trial_table(tries).uneven_money, "less money");
            tries[0].cost_usd = 0.10;
            check(!make_trial_table(tries).uneven_money, "the other one did not need it");
            check(trial_verdict(make_trial_table(tries)).size() + 1 == lines, "that is said");
        }
        {
            //  Playing more often is no merit (tries of an earlier run count along).
            const TrialTable table = make_trial_table({
                test_try("a", "1", TryEnd::SOLVED, 20, 0.01),
                test_try("a", "1", TryEnd::SOLVED, 20, 0.01),
                test_try("b", "1", TryEnd::SOLVED, 10, 0.02),
            });
            check(order(table) == "ba" && table.clear_winner && !table.even, "as good, in fewer actions: " + order(table));
        }
        {
            //  A model that was free first, and costs money now.
            const TrialTable table = make_trial_table({
                test_try("a", "1", TryEnd::SOLVED, 10, 0, Price::FREE),
                test_try("a", "2", TryEnd::SOLVED, 10, 0.04, Price::KNOWN),
            });
            check(same(table.standings[0].usd_per_solved().value_or(-1), 0.02), "no longer free");
        }
        {
            using Assistant::PlayAiFacts;
            using Assistant::PlayUsage;
            PlayAiFacts facts;
            PlayUsage usage;
            facts.price = Price::FREE;
            check(settle_price(facts, usage) == Price::FREE, "nothing was asked");
            usage.requests = 2;
            check(settle_price(facts, usage) == Price::FREE, "free");
            usage.cost_usd = 0.1;
            check(settle_price(facts, usage) == Price::KNOWN, "it was not free after all");
            facts.price = Price::UNKNOWN;
            check(settle_price(facts, usage) == Price::KNOWN, "the service said what it cost");
            facts.estimated = true;
            check(settle_price(facts, usage) == Price::UNKNOWN, "a guess stays one");
            facts.price = Price::KNOWN;
            usage.cost_known = false;
            check(settle_price(facts, usage) == Price::UNKNOWN, "an answer without a price");
            facts.price = Price::PLAN;
            check(settle_price(facts, usage) == Price::PLAN, "the plan");
        }
        {
            //  An earlier try counts along when these limits would have changed
            //  nothing.
            TrialTry old = test_try("a", "1", TryEnd::SOLVED, 30, 0.10);
            old.seconds = 300;
            const TrialLimits now{40, 0.50, 30};
            check(!fits_limits(old, now), "an old file does not say its limits");
            old.limits = {100, 0, 60};
            check(fits_limits(old, now) && !fits_limits(old, {20, 0.50, 30}), "solved within the limits");
            check(!fits_limits(old, {40, 0.05, 30}) && !fits_limits(old, {40, 0.50, 4}), "too dear, too slow");
            check(fits_limits(old, {40, 0, 30}), "no limit on the cost");
            old.end = TryEnd::ACTIONS;
            old.limits = {5, 0.50, 30};
            check(!fits_limits(old, now) && fits_limits(old, {5, 0.50, 30}), "it got five actions only");
            old.end = TryEnd::COST;
            check(fits_limits(old, now) && !fits_limits(old, {40, 1, 30}) && !fits_limits(old, {40, 0, 30}), "it got less money");
            old.end = TryEnd::TIME;
            check(fits_limits(old, now) && !fits_limits(old, {40, 0.50, 60}), "it got less time");
        }
        {
            //  The total, shared over the tries.
            using Assistant::PlayUsage;
            const auto payer = [](Price price, bool estimated = false){
                TrialBudget::Payer one;
                one.facts.price = price;
                one.facts.estimated = estimated;
                return one;
            };
            const auto used = [](double usd, bool known = true){
                PlayUsage usage;
                usage.requests = 1;
                usage.cost_usd = usd;
                usage.cost_known = known;
                return usage;
            };
            const auto is = [](std::optional<double> amount, double wanted){ return amount && same(*amount, wanted); };
            {
                TrialBudget budget(2, 0.5, 8);
                std::vector<TrialBudget::Payer> two{payer(Price::KNOWN), payer(Price::KNOWN)};
                check(budget.begin_round(two) && is(budget.allow(two[0], {two[1]}), 0.5), "the first round");
                budget.count(two[0], used(0.5), TryEnd::COST, 0.5);
                check(is(budget.allow(two[1], {}), 0.5), "the second one gets as much");
                budget.count(two[1], used(0.1), TryEnd::SOLVED, 0.5);
                check(budget.begin_round(two) && is(budget.allow(two[0], {two[1]}), 0.5), "the second round");
                budget.count(two[0], used(0.45), TryEnd::SOLVED, 0.5);
                budget.count(two[1], used(0.1), TryEnd::SOLVED, 0.5);
                //  $0.85 is left, for a dear one ($0.50) and a cheap one ($0.15).
                check(budget.begin_round(two) && is(budget.allow(two[0], {two[1]}), 0.5), "the third round");
                budget.count(two[0], used(0.5), TryEnd::COST, 0.5);
                check(is(budget.allow(two[1], {}), 0.35), "what is left for the last one");
                budget.count(two[1], used(0.1), TryEnd::SOLVED, 0.35);
                check(!budget.begin_round(two) && same(budget.spent_usd(), 1.75), "no fourth round");
                const TrialStop stop = budget.stop();
                check(stop && same(stop.total_usd, 2) && same(stop.spent_usd, 1.75) && same(stop.reserved_usd, 0), "why");
            }
            {
                //  One that costs nearly nothing does not keep the others from
                //  playing: 12 rounds of $0.54 fit three times in $2.00.
                TrialBudget budget(2, 0.5, 36);
                std::vector<TrialBudget::Payer> three(3, payer(Price::KNOWN));
                size_t rounds = 0;
                while (budget.begin_round(three) && rounds < 12){
                    for (size_t which = 0; which < three.size(); which++){
                        const std::vector<TrialBudget::Payer> after(three.begin() + (ptrdiff_t)which + 1, three.end());
                        const std::optional<double> allowed = budget.allow(three[which], after);
                        check(allowed && *allowed >= (which == 0 ? 0.5 : 0.03) - 1e-9, "enough for each");
                        budget.count(three[which], used(which == 0 ? 0.5 : 0.02), TryEnd::SOLVED, allowed.value_or(0));
                    }
                    rounds++;
                }
                check(rounds == 3 && same(budget.spent_usd(), 1.62), "three rounds: " + std::to_string(rounds));
            }
            {
                //  Less for each when less is left, but for all of them.
                TrialBudget budget(1, 0.5, 8);
                std::vector<TrialBudget::Payer> four(4, payer(Price::KNOWN));
                check(budget.begin_round(four) && is(budget.allow(four[0], {four[1], four[2], four[3]}), 0.25), "a quarter each");
                budget.count(four[0], used(0.01), TryEnd::SOLVED, 0.25);
                check(is(budget.allow(four[1], {four[2], four[3]}), 0.25), "not more for the next one");
                budget.count(four[1], used(0.53), TryEnd::COST, 0.25);
                check(is(budget.allow(four[2], {four[3]}), 0.21), "one that went over it leaves less");
                budget.count(four[2], used(0.46), TryEnd::COST, 0.21);
                check(!budget.allow(four[3], {}), "nothing left");
                check(!budget.begin_round(four), "nor for a round");
                check(budget.allow(payer(Price::FREE), {}).has_value(), "but a free one can play");
            }
            {
                //  The last round of what is left: as much for each, whatever
                //  their place in the table.
                TrialBudget budget(2, 0.5, 16);
                std::vector<TrialBudget::Payer> four(4, payer(Price::KNOWN));
                for (const double cost : {0.03, 0.07, 0.15, 0.30}){
                    check(budget.begin_round(four), "a round of four");
                    for (size_t which = 0; which < four.size(); which++){
                        const std::vector<TrialBudget::Payer> after(four.begin() + (ptrdiff_t)which + 1, four.end());
                        const std::optional<double> allowed = budget.allow(four[which], after);
                        check(cost < 0.30 ? allowed && *allowed > 0.39 : is(allowed, 0.25), "the same for each");
                        budget.count(four[which], used(std::min(cost, 0.25)), TryEnd::COST, allowed.value_or(0));
                    }
                }
                check(!budget.begin_round(four) && same(budget.spent_usd(), 2), "all of it is spent");
            }
            {
                //  Just not enough for what they had before: a little less each,
                //  with room for the last request of both.
                TrialBudget budget(2, 0.5, 4);
                std::vector<TrialBudget::Payer> two(2, payer(Price::KNOWN));
                check(budget.begin_round(two), "the first of two");
                budget.count(two[0], used(0.52), TryEnd::COST, 0.5);
                budget.count(two[1], used(0.52), TryEnd::COST, 0.5);
                check(budget.begin_round(two) && is(budget.allow(two[0], {two[1]}), 0.46), "the second of two");
                budget.count(two[0], used(0.47), TryEnd::COST, 0.46);
                check(is(budget.allow(two[1], {}), 0.46), "as much for the other one");
            }
            {
                //  Neither does one that costs less than a cent.
                TrialBudget budget(2, 0.5, 12);
                std::vector<TrialBudget::Payer> three(3, payer(Price::KNOWN));
                check(budget.begin_round(three), "two dear ones and a cheap one");
                budget.count(three[0], used(0.51), TryEnd::COST, 0.5);
                budget.count(three[1], used(0.51), TryEnd::COST, 0.5);
                budget.count(three[2], used(0.004), TryEnd::SOLVED, 0.5);
                check(budget.begin_round(three) && is(budget.allow(three[2], {}), 0.01), "a cent for the cheap one");
            }
            {
                //  A round that may begin has something for the first of it as
                //  well, also when that one costs next to nothing.
                TrialBudget budget(2, 0.5, 16);
                std::vector<TrialBudget::Payer> two(2, payer(Price::KNOWN));
                const std::vector<std::vector<double>> costs{{0.005, 0.52}, {0.008, 0.45}, {0.0025, 0.51}};
                for (const std::vector<double>& each : costs){
                    check(budget.begin_round(two), "a cheap one and a dear one");
                    for (size_t which = 0; which < two.size(); which++){
                        const std::optional<double> allowed =
                            budget.allow(two[which], which == 0 ? std::vector<TrialBudget::Payer>{two[1]} : std::vector<TrialBudget::Payer>{});
                        check(allowed.has_value(), "their tries");
                        budget.count(two[which], used(each[which]), TryEnd::SOLVED, allowed.value_or(0));
                    }
                }
                check(budget.begin_round(two) && budget.allow(two[0], {two[1]}).has_value(), "a tight round for the cheap one");
            }
            {
                //  Runs of AIs that cost more and more: the total holds, up to the
                //  last request of a try, and nobody is left out on purpose.
                uint32_t seed = 1;
                const auto chance = [&]{
                    seed = seed * 1664525 + 1013904223;
                    return (double)(seed >> 8) / (double)(1 << 24);
                };
                size_t cut_short = 0;
                size_t stopped = 0;
                for (size_t run = 0; run < 2000; run++){
                    //  In the second half no request goes over what a try may
                    //  cost: then every round is played whole.
                    const double most_over = run < 1000 ? 0.02 : 0;
                    const size_t ais = 1 + run % 5;
                    TrialBudget budget(2, 0.5, ais * 8);
                    std::vector<TrialBudget::Payer> payers(ais, payer(Price::KNOWN));
                    bool out = false;
                    for (size_t round = 0; round < 8 && !out && budget.begin_round(payers); round++){
                        for (size_t which = 0; which < ais && !out; which++){
                            const std::vector<TrialBudget::Payer> after(payers.begin() + (ptrdiff_t)which + 1, payers.end());
                            const std::optional<double> allowed = budget.allow(payers[which], after);
                            out = !allowed;
                            if (allowed){
                                //  (In every other run the first one costs next to nothing.)
                                const double dear = which == 0 && run % 2 == 0 ? 0.01 : (double)(which + 1) * 0.2;
                                const double cost = std::min(chance() * dear, *allowed + most_over * chance());
                                budget.count(payers[which], used(cost), cost > *allowed ? TryEnd::COST : TryEnd::SOLVED, *allowed);
                            }
                        }
                    }
                    (run < 1000 ? cut_short : stopped) += out ? 1 : 0;
                    check(budget.spent_usd() <= 2.02, "the total holds: " + std::to_string(budget.spent_usd()));
                }
                check(cut_short < 50, "rounds that were not played whole: " + std::to_string(cut_short));
                check(stopped == 0, "rounds that stopped for nothing: " + std::to_string(stopped));
            }
            {
                //  A try that broke off early: the second go gets a whole one.
                TrialBudget budget(2, 0.5, 4);
                std::vector<TrialBudget::Payer> four(4, payer(Price::KNOWN));
                check(budget.begin_round(four) && is(budget.allow(four[0], {four[1], four[2], four[3]}), 0.5), "four of $0.50");
                budget.count(four[0], used(0.03), TryEnd::NOT_PLAYED, 0.5);
                check(is(budget.allow(four[0], {four[1], four[2], four[3]}), 0.47), "once more");
            }
            {
                //  A price that nobody knows: each try is its share.
                TrialBudget budget(2, 0.5, 4);
                std::vector<TrialBudget::Payer> two{payer(Price::UNKNOWN), payer(Price::FREE)};
                for (int round = 0; round < 4; round++){
                    check(budget.begin_round(two), "round " + std::to_string(round));
                    budget.count(two[0], used(0, false), TryEnd::SOLVED, 0.5);
                    budget.count(two[1], used(0), TryEnd::SOLVED, 0.5);
                }
                check(same(budget.reserved_usd(), 2) && same(budget.spent_usd(), 0) && !budget.begin_round(two), "all of it");
            }
            {
                //  Nor is it held back to that share; and it stays so when its
                //  first try broke off and told the price.
                TrialBudget budget(2, 0.5, 400);
                std::vector<TrialBudget::Payer> one{payer(Price::UNKNOWN)};
                check(budget.begin_round(one) && is(budget.allow(one[0], {}), 0.5), "a price that is not known");
                budget.count(one[0], used(0.02), TryEnd::NOT_PLAYED, 0.5);
                check(one[0].counted() && is(budget.allow(one[0], {}), 0.5), "now it is, once more");
            }
            {
                TrialBudget budget(2, 0.5, 4);
                TrialBudget::Payer one = payer(Price::UNKNOWN);
                budget.count(one, used(0.03), TryEnd::SOLVED, 0.5);
                check(one.facts.price == Price::KNOWN && same(budget.spent_usd(), 0.03) && same(budget.reserved_usd(), 0), "now it is known");
                one = payer(Price::UNKNOWN, true);
                budget.count(one, used(0.03), TryEnd::SOLVED, 0.5);
                check(one.facts.price == Price::UNKNOWN && same(budget.spent_usd(), 0.06) && same(budget.reserved_usd(), 0), "a guess counts");
                one = payer(Price::FREE);
                budget.count(one, used(0.04), TryEnd::SOLVED, 0.5);
                check(one.pays() && same(budget.spent_usd(), 0.10), "not free after all");
                one = payer(Price::KNOWN);
                budget.count(one, PlayUsage(), TryEnd::TIME, 0.4);
                check(same(budget.reserved_usd(), 0.4), "broken off before the first answer");
                budget.count(one, PlayUsage(), TryEnd::NOT_PLAYED, 0.4);
                check(same(budget.reserved_usd(), 0.4), "not reached: nothing to pay");
                one = payer(Price::PLAN);
                budget.count(one, used(0.7), TryEnd::SOLVED, 0.5);
                check(!one.pays() && same(budget.spent_usd(), 0.10), "the plan pays");
            }
            {
                TrialBudget budget(0, 0, 4);
                std::vector<TrialBudget::Payer> one{payer(Price::UNKNOWN)};
                check(budget.begin_round(one) && is(budget.allow(one[0], {}), 0), "no limits at all");
                budget.count(one[0], used(90, false), TryEnd::SOLVED, 0);
                check(budget.begin_round(one) && same(budget.reserved_usd(), 0), "nor later");
                TrialBudget each(0, 0.3, 4);
                check(each.begin_round(one) && is(each.allow(one[0], {}), 0.3), "a limit for each try only");
                TrialBudget together(0.2, 0.5, 1);
                check(together.begin_round(one) && is(together.allow(one[0], {}), 0.2), "never more than the total");
            }
        }
        {
            TrialStop stop;
            check(!stop && trial_stop_words(stop).empty(), "it did not stop");
            stop.kind = TrialStop::Kind::NO_BEGINNING;
            stop.task = "Task 1";
            stop.next_task = "Task <2>";
            const std::string page = trial_results_html({test_try("a", "1", TryEnd::LOST, 1, 0)}, "report.html", stop);
            check(page.find("Task 1") != std::string::npos && page.find("Task &lt;2&gt;") != std::string::npos, "why it stopped");
            stop.kind = TrialStop::Kind::TOTAL_COST;
            stop.total_usd = 2;
            stop.spent_usd = 1.5;
            const std::string spent = trial_stop_words(stop);
            stop.reserved_usd = 0.25;
            const std::string reserved = trial_stop_words(stop);
            check(
                spent.find("$2.00") != std::string::npos && spent.find("$1.50") != std::string::npos &&
                reserved.find("$0.25") != std::string::npos,
                "the amounts: " + spent + " " + reserved
            );
        }
        {
            //  The file: written, read, and not lost when it is damaged.
            QTemporaryDir folder;
            const std::string path = folder.filePath("results.json").toStdString();
            std::string damaged;
            check(folder.isValid() && load_tries(path, &damaged).empty() && damaged.empty(), "no file yet");
            TrialTry kept = test_try("a", "1", TryEnd::COST, 12, 0.25, Price::KNOWN);
            kept.limits = {40, 0.5, 30};
            kept.build = "1.2.3";
            kept.note = "\"quoted\"\n\xe2\x9c\x93";
            save_tries(path, {kept, kept});
            const std::vector<TrialTry> read = load_tries(path, &damaged);
            check(
                read.size() == 2 && damaged.empty() && read[0].ai == kept.ai && read[0].end == kept.end &&
                read[0].actions == 12 && same(read[0].cost_usd, 0.25) && read[0].limits.actions == 40 &&
                same(read[0].limits.cost_usd, 0.5) && same(read[0].limits.minutes, 30) && read[0].build == "1.2.3" &&
                read[0].note == kept.note && read[0].price == Price::KNOWN,
                "what was written is read again"
            );
            QFile file(folder.filePath("results.json"));
            check(file.resize(file.size() / 2), "cut short");
            check(load_tries(path, &damaged).empty() && !damaged.empty(), "a damaged file");
            check(!QFile::exists(qt(path)) && QFile::exists(qt(damaged)), "is kept under another name");
        }
        {
            //  An AI that never played is not the next best one, and does not
            //  make the others uneven.
            const TrialTable table = make_trial_table({
                test_try("a", "1", TryEnd::NOT_PLAYED, 0, 0),
                test_try("b", "1", TryEnd::LOST, 10, 0.01),
                test_try("c", "1", TryEnd::SOLVED, 10, 0.01),
            });
            check(order(table) == "cba" && table.even && table.least_tries == 1, "never played: " + order(table));
            const TrialTable two = make_trial_table({
                test_try("a", "1", TryEnd::NOT_PLAYED, 0, 0),
                test_try("c", "1", TryEnd::SOLVED, 10, 0.01),
            });
            const std::vector<std::string> verdict = trial_verdict(two);
            check(!verdict.empty() && verdict[0].find("AI a") == std::string::npos, "it is not compared: " + (verdict.empty() ? "" : verdict[0]));
        }
        {
            //  Nothing solved, and nothing at all.
            const TrialTable table = make_trial_table({
                test_try("a", "1", TryEnd::TIME, 10, 0.02, Price::FREE),
            });
            check(!table.cheapest && !table.clear_winner && !table.standings[0].usd_per_solved(), "nothing solved");
            check(trial_verdict(table).size() == 1, "and that is all there is to say");
            const TrialTable none = make_trial_table({});
            check(trial_verdict(none).empty() && trial_table_html(none).empty() && !none.cheapest, "nothing at all");
        }
        {
            //  What an AI says is text, not HTML.
            std::vector<TrialTry> tries{
                test_try("<a>", "1", TryEnd::SOLVED, 10, 0.02),
                test_try("b", "1", TryEnd::SOLVED, 10, 0.01, Price::PLAN),
            };
            tries[0].note = "<script>alert(1)</script> & done";
            const std::string page = trial_report_html("Test", tries, {tries[1]});
            check(page.find("<script>") == std::string::npos && page.find("&lt;script&gt;") != std::string::npos, "the note is escaped");
            check(page.find("AI <a>") == std::string::npos && page.find("AI &lt;a&gt;") != std::string::npos, "the name is escaped");
        }
        check(
            trial_cost_words(0, Price::KNOWN) == "$0.0000" && trial_cost_words(0.00001, Price::KNOWN) == "< $0.0001" &&
            trial_cost_words(0.0123, Price::KNOWN) == "$0.0123" && trial_cost_words(1.239, Price::KNOWN) == "$1.24",
            "amounts"
        );
        for (const Slug<TryEnd>& entry : END_SLUGS){
            TryEnd read = TryEnd::SOLVED;
            check(
                read_slug(END_SLUGS, try_end_slug(entry.value), read) && read == entry.value &&
                !try_end_words(entry.value).empty(),
                std::string("the end ") + entry.slug
            );
        }

        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

}   //  namespace

void add_tests_ClaudePlaysTrials(UnitTestDatabase& database){
    database.add<Test_ClaudePlaysTrials>();
}



}
}
}
