/*  AIPlaysAll Pokemon GO Collection - the check against collection.py
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Reads tests/fixtures/collection_golden.json.qz (Mobile/tools/make_collection_golden.py), asks the port the same questions on the same data and
 *  compares the answers as JSON (numbers that are not whole may differ in the last bits).
 *
 */

#include <algorithm>
#include <cmath>
#include <QFile>
#include <QJsonDocument>
#include "AIPlaysAll_PokemonGoBattle.h"
#include "AIPlaysAll_PokemonGoCollection.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Collection{

namespace{

bool same(const QJsonValue& a, const QJsonValue& b, QString& where, const QString& path){
    if (a.isDouble() && b.isDouble()){
        const double x = a.toDouble();
        const double y = b.toDouble();
        if (x == y || std::abs(x - y) <= 1e-9 * std::max(1.0, std::max(std::abs(x), std::abs(y)))){
            return true;
        }
        where = QString("%1: %2 instead of %3").arg(path).arg(x, 0, 'g', 17).arg(y, 0, 'g', 17);
        return false;
    }
    if (a.type() != b.type()){
        where = QString("%1: %2 instead of %3").arg(path,
            QString::fromUtf8(QJsonDocument(QJsonArray{a}).toJson(QJsonDocument::Compact)),
            QString::fromUtf8(QJsonDocument(QJsonArray{b}).toJson(QJsonDocument::Compact)));
        return false;
    }
    if (a.isArray()){
        const QJsonArray x = a.toArray();
        const QJsonArray y = b.toArray();
        if (x.size() != y.size()){
            where = QString("%1: %2 items instead of %3").arg(path).arg(x.size()).arg(y.size());
            return false;
        }
        for (int i = 0; i < x.size(); i++){
            if (!same(x[i], y[i], where, path + QString("[%1]").arg(i))){
                return false;
            }
        }
        return true;
    }
    if (a.isObject()){
        const QJsonObject x = a.toObject();
        const QJsonObject y = b.toObject();
        for (auto it = y.begin(); it != y.end(); ++it){
            if (!x.contains(it.key())){
                where = path + "." + it.key() + ": missing";
                return false;
            }
        }
        for (auto it = x.begin(); it != x.end(); ++it){
            if (!y.contains(it.key())){
                where = path + "." + it.key() + ": not in the file";
                return false;
            }
            if (!same(it.value(), y.value(it.key()), where, path + "." + it.key())){
                return false;
            }
        }
        return true;
    }
    if (a != b){
        where = path + ": differs";
        return false;
    }
    return true;
}

QJsonValue opt(const QString& s){
    return s.isEmpty() ? QJsonValue() : QJsonValue(s);
}
QJsonValue opt(const std::optional<double>& x){
    return x.has_value() ? QJsonValue(*x) : QJsonValue();
}
QJsonValue opt(const std::optional<int>& x){
    return x.has_value() ? QJsonValue(*x) : QJsonValue();
}

void ivs_of(const QJsonValue& v, int out[3]){
    const QJsonArray a = v.toArray();
    for (int k = 0; k < 3; k++){
        out[k] = k < a.size() ? a[k].toInt() : 0;
    }
}

}

int run_collection_checks(const QString& golden, QStringList& report){
    QFile file(golden);
    if (!file.open(QIODevice::ReadOnly)){
        report.append("FAILED: " + golden + " cannot be read");
        return 1;
    }
    const QJsonObject root = QJsonDocument::fromJson(qUncompress(file.readAll())).object();
    const QJsonObject want = root.value("answers").toObject();
    if (want.isEmpty()){
        report.append("FAILED: " + golden + " has no answers");
        return 1;
    }
    if (!Battle::data_loaded()){
        QString error;
        if (!Battle::load_data(Battle::BUILT_IN_DATA, error)){
            report.append("FAILED: the data of the battles: " + error);
            return 1;
        }
    }
    const Table table = species_table(root.value("table").toArray());
    const QJsonArray formats = root.value("formats").toArray();
    const std::vector<League> leagues = leagues_from(root.value("leagues").toArray());
    Ranks ranks;
    const QJsonObject raw_ranks = root.value("ranks").toObject();
    for (auto it = raw_ranks.begin(); it != raw_ranks.end(); ++it){
        ranks.insert(it.key(), ranking_from(it.value().toArray()));
    }

    QJsonObject got;
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("find_species").toArray()){
            const QString name = v.toArray()[0].toString();
            rows.append(QJsonArray{name, opt(find_species(name, table))});
        }
        got["find_species"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("family_forms").toArray()){
            const QString sid = v.toArray()[0].toString();
            rows.append(QJsonArray{sid, QJsonArray::fromStringList(family_forms(sid, table))});
        }
        got["family_forms"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("parse_cap").toArray()){
            const QString t = v.toArray()[0].toString();
            rows.append(QJsonArray{t, opt(parse_cap(t))});
        }
        got["parse_cap"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("match_format").toArray()){
            const QJsonArray a = v.toArray();
            const std::pair<QString, int> f = match_format(a[0].toString(), a[1].toInt(), formats);
            rows.append(QJsonArray{a[0], a[1], QJsonArray{f.first, f.second}});
        }
        got["match_format"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("identify").toArray()){
            const QJsonArray q = v.toArray()[0].toArray();
            int ivs[3];
            ivs_of(q[1], ivs);
            std::optional<int> hp;
            if (q[2].isDouble()){
                hp = q[2].toInt();
            }
            std::optional<QStringList> types;
            if (q[3].isArray()){
                QStringList t;
                for (const QJsonValue& x : q[3].toArray()){
                    t.append(x.toString());
                }
                types = t;
            }
            const Identified r = identify(q[0].toInt(), ivs, hp, types, q[4].toString(), table);
            rows.append(QJsonArray{q, QJsonArray{opt(r.sid), opt(r.level), r.how}});
        }
        got["identify"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("level_from_cp").toArray()){
            const QJsonArray a = v.toArray();
            int ivs[3];
            ivs_of(a[1], ivs);
            const Species* row = table.get(a[2].toString());
            rows.append(QJsonArray{a[0], a[1], a[2], row ? opt(level_from_cp(row->base, ivs, a[0].toInt(), false)) : QJsonValue()});
        }
        got["level_from_cp"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("power_cost").toArray()){
            const QJsonArray a = v.toArray();
            const QJsonArray f = a[2].toArray();
            const Cost c = power_cost(a[0].toDouble(), a[1].toDouble(), f[0].toBool(), f[1].toBool(), f[2].toBool());
            rows.append(QJsonArray{a[0], a[1], f, QJsonArray{c.dust, c.candy, c.xl}});
        }
        got["power_cost"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("best_under").toArray()){
            const QJsonArray a = v.toArray();
            int ivs[3];
            ivs_of(a[1], ivs);
            const Species* row = table.get(a[0].toString());
            const std::optional<Under> b = best_under(row->base, ivs, a[2].toInt(), a[3].toDouble());
            rows.append(QJsonArray{a[0], a[1], a[2], a[3],
                                   b.has_value() ? QJsonValue(QJsonArray{b->level, b->cp, b->sp}) : QJsonValue(),
                                   iv_fit(row->base, ivs, a[2].toInt())});
        }
        got["best_under"] = rows;
    }
    std::vector<Mon> mons;
    for (const QJsonValue& v : want.value("mons").toArray()){
        mons.push_back(mon_from(v.toObject()));
    }
    got["mons"] = want.value("mons");
    const Evals evals = evaluate(mons, leagues, table, ranks);
    got["evaluate"] = evals_json(evals);
    {
        QJsonArray rows;
        const Ranking& rk = ranks[leagues[0].title];
        for (size_t i = 0; i < mons.size() && i < 40; i++){
            const QStringList forms = family_forms(mons[i].species, table);
            for (int k = 0; k < forms.size() && k < 2; k++){
                const Rank* r = rk.get(forms[k]);
                rows.append(QJsonArray{mons[i].id, forms[k], moves_status(mons[i], forms[k], r ? r->moveset : QStringList(), table)});
            }
        }
        got["moves_status"] = rows;
    }
    got["teams_plain"] = teams_json(build_teams(mons, evals, leagues, table, nullptr));
    const Teams teams = build_teams(mons, evals, leagues, table, &ranks);
    got["teams"] = teams_json(teams);
    {
        const QJsonObject made = make_teams(QJsonObject{{"mons", want.value("mons")}}, leagues, table, ranks);
        got["wanted"] = made.value("wanted");
        got["protected"] = made.value("protected");
        got["best_league"] = made.value("best_league");
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("battle_team").toArray()){
            const QString lg = v.toArray()[0].toString();
            const QJsonArray e = battle_team_entries(teams, lg);
            rows.append(QJsonArray{lg, e.isEmpty() ? QJsonValue() : QJsonValue(e)});
        }
        got["battle_team"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("tag_name").toArray()){
            const QJsonArray a = v.toArray();
            rows.append(QJsonArray{a[0], a[1], tag_name(a[0].toString(), a[1].toInt())});
        }
        got["tag_name"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("bar_value").toArray()){
            const QJsonArray a = v.toArray();
            rows.append(QJsonArray{a[0], a[1], opt(bar_value(a[0].toInt(), a[1].toInt()))});
        }
        got["bar_value"] = rows;
    }

    int differ = 0;
    for (auto it = want.begin(); it != want.end(); ++it){
        QString where;
        if (!got.contains(it.key())){
            report.append("FAILED: collection: " + it.key() + " is not asked");
            differ++;
        }else if (!same(got.value(it.key()), it.value(), where, it.key())){
            report.append("FAILED: collection: " + where);
            differ++;
        }
    }
    report.append(QString("collection: %1 parts of %2 answered as collection.py answers them").arg(want.size() - differ).arg(want.size()));

    //  The teams to fight with now (not in collection.py): your Pokémon as they are, under the cap, of three kinds; and one that is powered up goes
    //  before the same one with better IVs that is not.
    {
        const auto check = [&](bool good, const QString& what){
            if (!good){
                report.append("FAILED: collection: the teams to fight with now: " + what);
                differ++;
            }
        };
        int whole = 0;
        for (const auto& [title, team] : build_teams(mons, evaluate_ready(mons, leagues, table, ranks), leagues, table, &ranks)){
            QStringList names;
            for (const Entry& e : team.team){
                check(e.eval.cp == e.mon->cp && e.mon->cp <= team.cap && !e.eval.evolve && e.eval.form == e.mon->species, title + " has " + e.eval.form + " as it is not");
                check(!names.contains(table.get(e.eval.form)->name), title + " has two of a kind");
                names << table.get(e.eval.form)->name;
            }
            whole += names.size() == 3 ? 1 : 0;
        }
        check(whole > 0, "there is no team of three");

        //  28 December 2026: Palkia CP 4654 was in the team of the Master League, and there is none: its CP was misread, which its HP said.  One that is not
        //  read well is in no team, and one that is gone neither.
        const auto members = [](const QJsonObject& all){
            QStringList out;
            for (const QJsonValue& team : all){
                for (const char* part : {"team", "reserves"}){
                    for (const QJsonValue& e : team.toObject().value(part).toArray()){
                        out << e.toObject().value("mon").toObject().value("id").toString();
                    }
                }
            }
            return out;
        };
        const QJsonObject all{{"mons", want.value("mons")}};
        const QStringList now = members(ready_teams(all, leagues, table, ranks));
        const QJsonObject before = make_teams(all, leagues, table, ranks);
        const QStringList later = members(before.value("teams").toObject());
        check(!now.isEmpty() && !later.isEmpty() && !now[0].isEmpty() && !later[0].isEmpty(), "there are no teams of all Pokémon");
        for (const char* how : {"misread", "gone"}){
            QJsonArray some;
            for (const QJsonValue& v : want.value("mons").toArray()){
                QJsonObject m = v.toObject();
                if (now.contains(m.value("id").toString()) || later.contains(m.value("id").toString())){
                    m[QLatin1String(how) == QLatin1String("gone") ? "gone" : "how"] = QLatin1String(how) == QLatin1String("gone") ? "2026-12-28 05:00" : NOT_FIT;
                }
                some.append(m);
            }
            const QJsonObject rest{{"mons", some}};
            const QJsonObject made = make_teams(rest, leagues, table, ranks);
            for (const QString& id : members(ready_teams(rest, leagues, table, ranks)) + members(made.value("teams").toObject())){
                check(!now.contains(id) && !later.contains(id), QString("%1 is in a team and it is %2").arg(id, QLatin1String(how)));
            }
            //  (one that was misread is still one of yours: it stays among those that are looked at and kept)
            const bool same_ones = made.value("evals") == before.value("evals");
            check(same_ones == (QLatin1String(how) == QLatin1String("misread")), QString("which ones are looked at when some are %1").arg(QLatin1String(how)));
        }
        {   //  One that cannot fight now is in no team to play with, and stays in the ones to build up.
            QJsonArray some;
            for (const QJsonValue& v : want.value("mons").toArray()){
                QJsonObject m = v.toObject();
                if (now.contains(m.value("id").toString())){
                    m["away"] = "2026-12-29 07:40";
                }
                some.append(m);
            }
            const QJsonObject rest{{"mons", some}};
            const QStringList play = members(ready_teams(rest, leagues, table, ranks));
            check(std::none_of(play.begin(), play.end(), [&](const QString& id){ return now.contains(id); }), "one that cannot fight now is in a team to play with: " + play.join(", "));
            check(members(make_teams(rest, leagues, table, ranks).value("teams").toObject()) == later, "one that cannot fight now is taken out of the teams to build up");
        }

        //  Two leagues that the same Pokémon fit in: both get the best three, as the party of a section is made for one of them only.
        League cup = leagues[0];
        cup.title = "A cup with the same Pokémon";
        Ranks both{{leagues[0].title, ranks.value(leagues[0].title)}};
        both.insert(cup.title, ranks.value(leagues[0].title));
        const QJsonObject shared = ready_teams(QJsonObject{{"mons", want.value("mons")}}, {leagues[0], cup}, table, both);
        const auto ids = [&](const QString& title){
            QStringList out;
            for (const QJsonValue& e : shared.value(title).toObject().value("team").toArray()){
                out << e.toObject().value("mon").toObject().value("id").toString();
            }
            return out;
        };
        check(!ids(cup.title).isEmpty() && ids(cup.title) == ids(leagues[0].title), "a cup takes the Pokémon away from the league before it");

        const League great{"Great League", 1500, "all"};
        const Ranking ranking = ranks.value(leagues[0].title);
        const Ranks one{{great.title, ranking}};
        std::vector<Mon> two;
        for (const std::pair<QString, Rank>& r : ranking.rows()){
            const Species* row = table.get(r.first);
            const int good[3] = {0, 15, 15};
            const int bad[3] = {15, 1, 2};
            const std::optional<Under> top = row != nullptr ? best_under(row->base, bad, great.cap) : std::nullopt;
            if (!top.has_value() || top->cp < 1450){
                continue;
            }
            for (const bool strong : {false, true}){
                Mon m;
                m.id = strong ? "strong" : "weak";
                m.species = row->id;
                m.has_ivs = true;
                std::copy_n(strong ? bad : good, 3, m.ivs);
                m.level = strong ? top->level : 5.0;
                m.cp = cp_of(row->base, m.ivs, *m.level);
                two.push_back(m);
            }
            break;
        }
        const Evals found = evaluate_ready(two, {great}, table, one);
        check(two.size() == 2 && found.size() == 1 && found[0].id == "strong", "one that is not powered up is taken for the one that is");
        two[1].cp = 1501;                                   //  (over the cap: it may not fight there)
        const Evals over = evaluate_ready(two, {great}, table, one);
        check(over.size() == 1 && over[0].id == "weak", "one over the cap is taken");
    }
    return differ;
}


}
}
}
}
