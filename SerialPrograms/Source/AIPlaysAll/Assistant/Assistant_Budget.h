/*  AIPlaysAll Assistant: what Claude may cost per day and per month
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The limit of a conversation (Settings::ask_at_usd) and of a session of
 *  Claude Plays end with the conversation or the session. A program that
 *  runs all night (a hunt watched by Claude, Claude Plays started again and
 *  again) needs a limit that holds across them: so much per day, so much
 *  per month, whatever asked for it. The idea is dayfine's lab
 *  (github.com/dayfine/Arduino-Source, branch agents, lab/scripts/
 *  lab_claude.py, MIT): every request is priced from its usage and added to
 *  a ledger on disk, and a request is refused once today's or this month's
 *  spending has reached its limit.
 *
 *  The amounts are estimates from the public prices (Assistant_Claude.h):
 *  a spending limit in Anthropic's console is the one the bill keeps to.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Assistant_Budget_H
#define PokemonAutomation_AIPlaysAll_Assistant_Budget_H

#include <map>
#include <QDate>
#include <QString>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


//  What was spent on each day, in estimated US dollars, kept in a file
//  ({"2026-11-28": 0.42, ...}). Days older than about 13 months are dropped
//  when the file is written.
class SpendLedger{
public:
    //  Reads the file. No file, or one that cannot be read: nothing spent.
    explicit SpendLedger(const QString& file_path);

    double day(const QDate& date) const;
    //  The calendar month of "date", up to and with that day.
    double month(const QDate& date) const;

    //  Adds to "date" and writes the file. False if it could not be
    //  written (the amount is still counted until the program closes).
    bool add(const QDate& date, double usd);

private:
    QString m_path;
    std::map<QDate, double> m_days;
};


//  Why a new request may not go out, or empty if it may. A limit of 0 is no
//  limit. (Also for the tests.)
QString budget_refusal(double spent_today, double spent_month, double day_limit, double month_limit);



}
}
}
#endif
