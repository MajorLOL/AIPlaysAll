/*  AIPlaysAll Assistant: what Claude may cost per day and per month
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "Assistant_Budget.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


namespace{

//  How long a day stays in the file.
constexpr int KEEP_DAYS = 400;

QString dollars(double usd){
    return QString::number(usd, 'f', 2);
}

}


SpendLedger::SpendLedger(const QString& file_path)
    : m_path(file_path)
{
    QFile file(file_path);
    if (!file.open(QIODevice::ReadOnly)){
        return;
    }
    const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
    for (auto it = object.begin(); it != object.end(); ++it){
        const QDate date = QDate::fromString(it.key(), Qt::ISODate);
        const double usd = it.value().toDouble(-1);
        if (date.isValid() && usd >= 0){
            m_days[date] = usd;
        }
    }
}

double SpendLedger::day(const QDate& date) const{
    auto it = m_days.find(date);
    return it == m_days.end() ? 0 : it->second;
}

double SpendLedger::month(const QDate& date) const{
    double total = 0;
    for (auto it = m_days.lower_bound(QDate(date.year(), date.month(), 1)); it != m_days.end() && it->first <= date; ++it){
        total += it->second;
    }
    return total;
}

bool SpendLedger::add(const QDate& date, double usd){
    if (!date.isValid() || !(usd > 0)){
        return true;
    }
    m_days[date] += usd;
    const QDate oldest = date.addDays(-KEEP_DAYS);
    while (!m_days.empty() && m_days.begin()->first < oldest){
        m_days.erase(m_days.begin());
    }

    QJsonObject object;
    for (const auto& item : m_days){
        object.insert(item.first.toString(Qt::ISODate), item.second);
    }
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly)){
        return false;
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
    return file.commit();
}


QString budget_refusal(double spent_today, double spent_month, double day_limit, double month_limit){
    if (day_limit > 0 && spent_today >= day_limit){
        return tr_ui(
            "The AI has cost about $%1 today, and the most it may cost per day is $%2. Nothing more is sent to "
            "the AI until tomorrow, unless the limit is raised in the settings of the AI Assistant."
        ).arg(dollars(spent_today), dollars(day_limit));
    }
    if (month_limit > 0 && spent_month >= month_limit){
        return tr_ui(
            "The AI has cost about $%1 this month, and the most it may cost per month is $%2. Nothing more is "
            "sent to the AI until next month, unless the limit is raised in the settings of the AI Assistant."
        ).arg(dollars(spent_month), dollars(month_limit));
    }
    return QString();
}



}
}
}
