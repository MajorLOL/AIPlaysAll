/*  AIPlaysAll Pokemon GO Lineups (the known Pokémon of Team GO Rocket, and the best three of your own against them)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoLineups.h.
 *
 */

#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSaveFile>
#include "AIPlaysAll_PokemonGoCollection.h"
#include "AIPlaysAll_PokemonGoLineups.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Lineups{

namespace{

//  ---- the lines of the screen with BATTLE

struct Said{
    const char* line;
    const char* who;
};
//  (pokemongohub.net/post/guide/team-go-rocket-battle-guide, pokemongo.fandom.com/wiki/Team_GO_Rocket_Grunts and pokemon.gameinfo.io, December 2026.  A
//  Grunt without a type and the one that plays Giovanni have more lines than these: then the recommended party stays.  The lines of the leaders and of
//  Giovanni: the "prebattle screen" of their pages with quotes on bulbapedia.bulbagarden.net; "I never lose." and "I envy you" were seen on a real phone,
//  28 December 2026, under the names Leader Arlo and Leader Sierra.)
const Said SAID[] = {
    {"Go, my super bug Pokemon!", "bug"},
    {"Wherever there is light, there is also shadow.", "dark"},
    {"ROAR! ...How'd that sound?", "dragon"},
    {"Get ready to be shocked!", "electric"},
    {"Check out my cute Pokemon!", "fairy"},
    {"This buff physique isn't just for show!", "fighting"},
    {"Do you know how hot Pokemon fire breath can get?", "fire"},
    {"Battle against my Flying-type Pokemon!", "flying"},
    {"Ke...ke...ke...ke...ke...ke!", "ghost"},
    {"Don't tangle with us!", "grass"},
    {"You'll be defeated into the ground!", "ground"},
    {"You're gonna be frozen in your tracks.", "ice"},
    {"Normal does not mean weak.", "normal"},
    {"Coiled and ready to strike!", "poison"},
    {"Are you scared of psychics that use unseen power?", "psychic"},
    {"Let's rock and roll!", "rock"},
    {"You're no match for my iron will!", "steel"},
    {"These waters are treacherous!", "water"},
    {"Winning is for winners.", "any"},
    {"Don't bother. I've already won.", "any"},
    {"Get ready to be defeated!", "any"},
    {"Fooled ya, twerp.", "decoy"},
    {"I can't believe you fell for it!", "decoy"},
    {"In the name of the boss, I'll destroy you!", "decoy"},
    {"You'll never get to him!", "decoy"},
    {"It feels good to see you disappointed.", "decoy"},
    {"Wanna get to the boss, do ya? You'll have to defeat me!", "decoy"},
    {"I'll do anything to protect the boss!", "decoy"},
    {"You've been bamboozled, punk!", "decoy"},
    {"Get lost! You'll never find him.", "decoy"},
    {"What, did you think finding the boss was going to be that easy?", "decoy"},
    {"My strength comes from my loyalty to Team GO Rocket.", "cliff"},
    {"I will do anything and everything for Team GO Rocket.", "cliff"},
    {"I owe the boss my life. I'd do anything for him.", "cliff"},
    {"Team GO Rocket saved me. It's time to return the favor!", "cliff"},
    {"Add my name to your list of weaknesses.", "cliff"},
    {"Too bad you'll be losing this battle!", "cliff"},
    {"It's time to learn your place in the world.", "arlo"},
    {"I never lose.", "arlo"},
    {"Prepare yourself for a world of hurt.", "arlo"},
    {"Arrogance leads to failure.", "arlo"},
    {"Your defeat comes on swift wings.", "arlo"},
    {"I envy you - you get to battle me!", "sierra"},
    {"This will be a battle I'm sure you'll never forget.", "sierra"},
    {"You already know this, but you don't stand a chance.", "sierra"},
    {"You can't possibly match my skill, dear.", "sierra"},
    {"I do hope you like the taste of failure!", "sierra"},
    {"I will not tolerate your interference.", "giovanni"},
    {"You cannot stop me... but I'm amused by your attempt.", "giovanni"},
    {"Your professor has not prepared you for what is to come.", "giovanni"},
    {"You've made it this far. Let me see just how strong you are.", "giovanni"},
    {"You will never defeat Team GO Rocket.", "giovanni"},
};
const double LINE_LIKE = 0.85;                          //  a line that the reader misread a little ("shocked" and "defeated" of two of them: 0.80)
const int LINE_PARTS = 3;                               //  a long line is on so many lines of the screen at most

const char* const NAMED[] = {"cliff", "arlo", "sierra", "giovanni"};
const int NAME_WRONG = 1;                               //  so many letters of a name can be read wrong ...
const int LEADER_WRONG = 2;                             //  ... and of the word LEADER before it

//  The letters of a text in small ones, without accents, spaces and signs.
QString letters(const QString& text){
    static const QRegularExpression other("[^a-z]");
    return text.normalized(QString::NormalizationForm_D).toLower().remove(other);
}

//  So many letters are changed, put in or left out between two words.  (Of a name of four letters one wrong letter is a quarter: a part of the letters
//  that are the same, as for the long lines above, does not tell ARIO from another word.)
int letters_apart(const QString& a, const QString& b){
    std::vector<int> row((size_t)b.size() + 1);
    for (size_t k = 0; k < row.size(); k++){
        row[k] = (int)k;
    }
    for (qsizetype i = 0; i < a.size(); i++){
        int corner = row[0];
        row[0] = (int)i + 1;
        for (size_t k = 1; k < row.size(); k++){
            const int above = row[k];
            row[k] = std::min({above + 1, row[k - 1] + 1, corner + (a[i] == b[(qsizetype)k - 1] ? 0 : 1)});
            corner = above;
        }
    }
    return row.back();
}

//  The name of a leader or Giovanni on one line of the screen.
struct Named{
    QString name;                                       //  "" for none
    bool leader = false;                                //  the word LEADER stands before it
    int wrong = 0;                                      //  the letters of the name that were read wrong
};

//  The name plate of a leader says "Leader Arlo" (a real phone, 28 December 2026; nothing was made of that line before, and every leader was fought with
//  the recommended party).  The reader gives LEADER ARLO or LEADER.ARLO, or both words as one.  Giovanni has no such word before his name.
Named named_on(const QString& line){
    static const QRegularExpression between("[^\\p{L}\\p{N}]+");
    static const QString LEADER_WORD = "leader";
    QStringList words;
    for (const QString& word : line.split(between, Qt::SkipEmptyParts)){
        words << letters(word);
    }
    for (const char* name : NAMED){
        for (qsizetype i = 0; i < words.size(); i++){
            if (i > 0 && letters_apart(words[i - 1], LEADER_WORD) <= LEADER_WRONG){
                const int wrong = std::min(letters_apart(words[i], name), letters_apart(words.mid(i).join(""), name));
                if (wrong <= NAME_WRONG){
                    return Named{name, true, wrong};
                }
            }
            for (qsizetype cut = LEADER_WORD.size() - LEADER_WRONG; cut <= LEADER_WORD.size() + LEADER_WRONG && cut < words[i].size(); cut++){
                const int wrong = letters_apart(words[i].mid(cut), name);
                if (wrong <= NAME_WRONG && letters_apart(words[i].left(cut), LEADER_WORD) <= LEADER_WRONG){
                    return Named{name, true, wrong};
                }
            }
        }
    }
    const QString whole = words.join("");
    for (const char* name : NAMED){
        const int wrong = letters_apart(whole, name);
        if (wrong <= NAME_WRONG){
            return Named{name, false, wrong};
        }
    }
    return Named();
}

//  The word GRUNT is on this line.
bool says_grunt(const QString& line){
    const QStringList words = line.split(' ', Qt::SkipEmptyParts);
    return std::any_of(words.begin(), words.end(), [](const QString& word){ return letters_apart(letters(word), "grunt") <= NAME_WRONG; });
}


//  ---- the strength of the Pokémon of Team GO Rocket (see the header)

const double ROCKET_SCALE = 0.63251;                    //  the CP multiplier of a Grunt's Pokémon for a trainer of level 40
const double ROCKET_ATTACK = 4.0;
const double ROCKET_DEFENSE = 2.0;
const double ROCKET_CHARGED = 0.5625;                   //  their charged attacks are not charged up fully
const double LEADER = 1.05;                             //  the strength of a leader against that of a Grunt ...
const double GIOVANNI = 1.15;                           //  ... and of Giovanni
//  Of these two nobody knows how strong they really are.  At the numbers above no three of the 2016 Pokémon of a real scan win from any of the four on
//  paper (28 December 2026): the part of the line-ups that is beaten was 0 for every party, none was clearly better than the recommended one and none was
//  ever chosen, though players do beat them.  So their battle is played at this strength and at these parts of it, and the average counts.
const double LEADER_PARTS[] = {1.0, 0.85, 0.7};
const double SHIELDS = 2;                               //  yours in every battle, and those of a leader and Giovanni

//  ---- the choice

const size_t STRONGEST = 250;                           //  so many of your Pokémon are looked at, those with the highest CP ...
const size_t BEST_OF_ALL = 10;                          //  ... and of those the best ones against the whole line-up are tried in threes ...
const size_t BEST_OF_PLACE = 3;                         //  ... with the best ones against each of its three places
const size_t LIKE_IT = 10;                              //  a Pokémon of the party that is not known counts as the average of so many with about its CP

//  What two Pokémon do to each other, a turn is half a second.  The parts of the HP of the other one.
struct Duel{
    double fast = 0;                                    //  yours: by the fast attacks in a turn ...
    double charged = 0;                                 //  ... by the charged ones ...
    double every = 1;                                   //  ... of which there is one in so many turns
    double foe_fast = 0;                                //  the same for theirs
    double foe_charged = 0;
    double foe_every = 1;
};

//  A mean over the pairs of a fast and a charged move.
struct Rates{
    double fast = 0;
    double charged = 0;
    double every = 1;
};

std::vector<Battle::Move> moves_of(const QStringList& ids){
    std::vector<Battle::Move> out;
    for (const QString& id : ids){
        Battle::Move move;
        if (id != "FRUSTRATION" && id != "RETURN" && Battle::move_by_id(id, move)){
            out.push_back(move);
        }
    }
    return out;
}

//  `mean_time`: the mean of the time that it takes (what to expect of one that you have), else the mean of the damage.
Rates rates(const Battle::Mon& a, const Battle::Mon& b, const std::vector<Battle::Move>& fast, const std::vector<Battle::Move>& charged, double strength, bool mean_time){
    double time = 0;
    double all = 0;
    double by_charged = 0;
    double every = 0;
    int pairs = 0;
    for (const Battle::Move& f : fast){
        const double each = Battle::damage(f, a, b) / (double)std::max(f.turns, 1);
        for (const Battle::Move& c : charged){
            const double turns = f.gain > 0 ? c.energy * (double)std::max(f.turns, 1) / f.gain : 1000.0;
            const double burst = strength * Battle::damage(c, a, b) / turns;
            time += 1 / (each + burst);
            all += each + burst;
            by_charged += burst / (each + burst);
            every += turns;
            pairs++;
        }
    }
    Rates out;
    if (pairs == 0){
        return out;
    }
    const double total = (mean_time ? pairs / time : all / pairs) / b.max_hp;
    const double share = by_charged / pairs;
    out.fast = total * (1 - share);
    out.charged = total * share;
    out.every = every / pairs;
    return out;
}

struct Foe{
    Battle::Mon mon;
    std::vector<Battle::Move> fast;
    std::vector<Battle::Move> charged;
};

std::optional<Foe> foe_of(const QString& species, double strength){
    Battle::MonSpec spec;
    spec.species = species;
    Foe out;
    if (!Battle::make_mon(spec, out.mon)){
        return std::nullopt;
    }
    Battle::Mon& mon = out.mon;
    mon.atk = strength * ROCKET_SCALE * ROCKET_ATTACK * (mon.base[0] + 15);
    mon.dfn = strength * ROCKET_SCALE * ROCKET_DEFENSE * (mon.base[1] + 15);
    mon.max_hp = std::floor(strength * ROCKET_SCALE * (2 * std::floor(mon.base[2] / 2.0) + 14));
    mon.hp = mon.max_hp;
    out.fast = moves_of(Battle::species_fast(species));
    out.charged = moves_of(Battle::species_charged(species));
    return out;
}

Duel duel_of(const Own& own, const Foe& foe){
    const Rates mine = rates(own.mon, foe.mon, moves_of(own.fast), moves_of(own.charged), 1.0, true);
    const Rates theirs = rates(foe.mon, own.mon, foe.fast, foe.charged, ROCKET_CHARGED, false);
    return Duel{mine.fast, mine.charged, mine.every, theirs.fast, theirs.charged, theirs.every};
}

//  The turns until `part` of the HP is gone; the first `shields` charged attacks do nothing.
double turns_for(double part, double fast, double charged, double every, double shields){
    const double shut = shields * every;
    if (part <= fast * shut){
        return part / std::max(fast, 1e-9);
    }
    return (part + charged * shut) / std::max(fast + charged, 1e-9);
}
double part_in(double turns, double fast, double charged, double every, double shields){
    return fast * turns + charged * std::max(0.0, turns - shields * every);
}

//  Three against three, one after the other.  See Choice::score.
double play(const std::array<const Duel*, 9>& duels, const std::array<double, 3>& health, double foe_shields){
    std::array<double, 3> mine = health;
    double foe = 1.0;                                   //  the HP that the enemy in front has left
    double shields = SHIELDS;
    size_t i = 0;
    size_t k = 0;
    while (i < 3 && k < 3){
        if (mine[i] <= 0){
            i++;
            continue;
        }
        const Duel& d = *duels[3 * i + k];
        const double win = turns_for(foe, d.fast, d.charged, d.every, foe_shields);
        const double lose = turns_for(mine[i], d.foe_fast, d.foe_charged, d.foe_every, shields);
        const double turns = std::min(win, lose);
        const double hit = part_in(turns, d.foe_fast, d.foe_charged, d.foe_every, shields);
        foe -= part_in(turns, d.fast, d.charged, d.every, foe_shields);
        shields = std::max(0.0, shields - turns / d.foe_every);
        foe_shields = std::max(0.0, foe_shields - turns / d.every);
        mine[i] = lose <= win ? 0.0 : std::max(0.0, mine[i] - hit);
        if (win <= lose){
            k++;
            foe = 1.0;
        }
    }
    if (k >= 3){
        return 1.0 + (mine[0] + mine[1] + mine[2]) / 3;
    }
    return ((double)k + 1.0 - std::clamp(foe, 0.0, 1.0)) / 3;
}

//  A Pokémon that can be in the party, with its duels against every species of the line-ups.
struct Fighter{
    const Own* own = nullptr;                           //  nothing: one of the party on the screen that is not known
    int place = -1;                                     //  its place in the party on the screen
    double health = 1.0;
    std::vector<Duel> duels;
};

//  How much of the enemies one Pokémon beats before it is out, for the first choice of who is tried.  (At most 3: to beat the whole team twice is no better.)
double worth(const Duel& d){
    const double win = turns_for(1.0, d.fast, d.charged, d.every, 0);
    const double lose = turns_for(1.0, d.foe_fast, d.foe_charged, d.foe_every, 1);
    return std::min(lose / std::max(win, 1e-9), 3.0);
}

QString plain_name(const QString& name){                //  "Ninetales (Alolan)" is found as Ninetales
    static const QRegularExpression form(" [(].*");
    return QString(name).remove(form);
}

}   //  namespace


std::vector<Lineup> parse(const QByteArray& json, QString* error){
    std::vector<Lineup> out;
    QJsonParseError problem;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &problem);
    if (doc.isNull() || !doc.isArray()){
        if (error != nullptr){
            *error = doc.isNull() ? "no JSON (" + problem.errorString() + ")" : QString("no list of line-ups");
        }
        return out;
    }
    static const char* const PLACES[3] = {"firstPokemon", "secondPokemon", "thirdPokemon"};
    for (const QJsonValue& item : doc.array()){
        const QJsonObject o = item.toObject();
        Lineup lineup;
        lineup.name = o.value("name").toString().trimmed();
        lineup.type = o.value("type").toString().trimmed().toLower();
        bool whole = !lineup.name.isEmpty();
        for (size_t i = 0; i < 3; i++){
            for (const QJsonValue& pokemon : o.value(PLACES[i]).toArray()){
                const QString species = Battle::find_species(pokemon.toObject().value("name").toString(), 0.9);
                if (!species.isEmpty() && !lineup.places[i].contains(species)){
                    lineup.places[i] << species;
                }
            }
            whole = whole && !lineup.places[i].isEmpty();
        }
        if (whole){
            out.push_back(std::move(lineup));
        }
    }
    if (out.empty() && error != nullptr){
        *error = "no line-up in it";
    }
    return out;
}


QString who(const Nav::Lines& screen){
    //  The name plate: LEADER and a name, or a name alone on a line.  That one counts with Team GO Rocket on the same screen, and not where a Grunt is (a
    //  PokéStop can have such a name).
    bool rocket = false;
    bool grunt = false;
    Named named;
    QStringList read;
    for (const Nav::Line& line : screen){
        const Named one = named_on(line.text);
        if (one.leader){
            return one.name;
        }
        if (!one.name.isEmpty() && (named.name.isEmpty() || one.wrong < named.wrong)){
            named = one;
        }
        const QString text = letters(line.text);
        rocket = rocket || text.contains("rocket");
        grunt = grunt || says_grunt(line.text);
        read << text;
    }
    if (!rocket || grunt){
        named = Named();
    }
    if (!named.name.isEmpty() && named.wrong == 0){
        return named.name;
    }
    QString best;
    double most = LINE_LIKE;
    for (qsizetype i = 0; i < read.size(); i++){
        QString text;
        for (qsizetype k = i; k < read.size() && k < i + LINE_PARTS; k++){
            text += read[k];
            for (const Said& said : SAID){
                const QString line = letters(said.line);
                if (std::abs((double)(line.size() - text.size())) > 0.4 * (double)line.size()){
                    continue;
                }
                const double same = Nav::similarity(text, line);
                if (same > most || (same == most && best.isEmpty())){
                    most = same;
                    best = said.who;
                }
            }
        }
    }
    return best.isEmpty() ? named.name : best;          //  (a name with a letter that is wrong says less than a whole line)
}

std::vector<Lineup> of(const QString& who, const std::vector<Lineup>& all){
    std::vector<Lineup> out;
    if (who.isEmpty()){
        return out;
    }
    const bool leader = std::any_of(std::begin(NAMED), std::end(NAMED), [&](const char* name){ return who == name; });
    for (const Lineup& lineup : all){
        const QString name = lineup.name.toLower();
        const bool grunt = name.contains("grunt") && lineup.type.isEmpty();
        const bool decoy = name.contains("decoy");
        if (leader ? name == who : who == "any" ? grunt && !decoy : who == "decoy" ? grunt && decoy : lineup.type == who){
            out.push_back(lineup);
        }
    }
    return out;
}

QString title(const QString& who){
    if (who.isEmpty()){
        return "an unknown one";
    }
    for (const char* name : NAMED){
        if (who == name){
            return who.left(1).toUpper() + who.mid(1);
        }
    }
    return who == "any" ? QString("a Grunt without a type") : who == "decoy" ? QString("the Grunt that plays Giovanni") : QString("the %1 Grunt").arg(who);
}


Book::Book(std::function<QByteArray(const QString& url)> fetch, const QString& folder, std::function<void(const QString&)> log)
    : m_fetch(std::move(fetch))
    , m_folder(folder)
    , m_log(std::move(log))
{}

void Book::use(const QByteArray& data, double fetched){
    QString error;
    std::vector<Lineup> lineups = parse(data, &error);
    if (!error.isEmpty()){
        throw std::runtime_error(error.toStdString());
    }
    m_lineups = std::move(lineups);
    m_fetched = fetched;
}

void Book::load_file(){
    m_loaded = true;
    if (m_folder.isEmpty()){
        return;
    }
    QFile file(m_folder + "/" + CACHE_FILE);
    if (!file.open(QIODevice::ReadOnly)){
        return;
    }
    const QJsonObject o = QJsonDocument::fromJson(file.readAll()).object();
    try{
        use(QJsonDocument(o.value("lineups").toArray()).toJson(QJsonDocument::Compact), o.value("fetched").toDouble());
    }catch (const std::exception&){
        m_lineups.clear();
        m_fetched = 0;
    }
}

const std::vector<Lineup>& Book::lineups(double now){
    if (!m_loaded){
        load_file();
    }
    if (now - m_fetched < REFRESH_EVERY || now - m_tried < RETRY_AFTER || !m_fetch){
        return m_lineups;
    }
    m_tried = now;
    try{
        const QByteArray data = m_fetch(QString::fromLatin1(SOURCE_URL));
        use(data, now);
        if (!m_folder.isEmpty()){
            QJsonObject o;
            o["source"] = QString::fromLatin1(SOURCE_URL);
            o["fetched"] = now;
            o["lineups"] = QJsonDocument::fromJson(data).array();
            QDir().mkpath(m_folder);
            QSaveFile file(m_folder + "/" + CACHE_FILE);
            if (file.open(QIODevice::WriteOnly)){
                file.write(QJsonDocument(o).toJson(QJsonDocument::Compact));
                (void)file.commit();
            }
        }
        if (m_log){
            m_log(QString("rocket: the line-ups of Team GO Rocket of %1 are read: %2").arg(QString::fromLatin1(SOURCE_NAME)).arg(m_lineups.size()));
        }
    }catch (const std::exception& e){
        if (m_log){
            m_log(QString("rocket: the line-ups of Team GO Rocket of %1 cannot be read (%2) - %3").arg(QString::fromLatin1(SOURCE_NAME), QString::fromUtf8(e.what()),
                m_lineups.empty() ? "the recommended party is used" : "those of the last time are used"));
        }
    }
    return m_lineups;
}


std::vector<Own> own_from(const QJsonObject& collection){
    std::vector<Own> out;
    for (const QJsonValue& v : collection.value("mons").toArray()){
        const QJsonObject o = v.toObject();
        const QJsonArray ivs = o.value("ivs").toArray();
        const double level = o.value("level").toDouble();
        Own own;
        own.cp = o.value("cp").toInt();
        if (ivs.size() != 3 || level < 1 || level > 51 || own.cp <= 0 || !Collection::well_read(o) || Collection::is_gone(o) || Collection::is_away(o)){
            continue;
        }
        Battle::MonSpec spec;
        spec.species = o.value("species").toString();
        spec.level = level;
        spec.ivs = std::vector<int>{ivs.at(0).toInt(), ivs.at(1).toInt(), ivs.at(2).toInt()};
        spec.shadow = o.value("shadow").toBool();
        if (!Battle::make_mon(spec, own.mon) || std::abs(own.mon.cp - own.cp) > 1){
            continue;
        }
        own.name = plain_name(own.mon.name);
        const QJsonObject moves = o.value("moves").toObject();
        for (const QJsonValue& move : moves.value("charged").toArray()){
            own.charged << move.toString();
        }
        if (!moves.value("fast").toString().isEmpty()){
            own.fast << moves.value("fast").toString();
        }
        if (moves_of(own.fast).empty()){
            own.fast = Battle::species_fast(own.mon.species);
        }
        if (moves_of(own.charged).empty()){
            own.charged = Battle::species_charged(own.mon.species);
        }
        out.push_back(std::move(own));
    }
    return out;
}


std::optional<Choice> choose(const std::vector<Lineup>& lineups, const std::vector<Own>& own, const Party& now, const LeftOut& out){
    //  The enemies: every species once (of a leader and Giovanni once for each strength).
    std::vector<Foe> foes;
    QHash<QString, size_t> foe_index;
    std::vector<std::array<std::vector<size_t>, 3>> teams;
    double foe_shields = 0;
    for (const Lineup& lineup : lineups){
        const QString name = lineup.name.toLower();
        const bool boss = name == "giovanni";
        const bool leader = !name.contains("grunt");
        foe_shields = leader ? SHIELDS : foe_shields;
        for (const double part : LEADER_PARTS){
            if (part < 1.0 && !leader){
                continue;
            }
            const double strength = part * (boss ? GIOVANNI : leader ? LEADER : 1.0);
            std::array<std::vector<size_t>, 3> team;
            for (size_t i = 0; i < 3; i++){
                for (const QString& species : lineup.places[i]){
                    const QString key = species + QString(" %1").arg(strength);
                    if (!foe_index.contains(key)){
                        const std::optional<Foe> foe = foe_of(species, strength);
                        if (!foe.has_value()){
                            continue;
                        }
                        foe_index.insert(key, foes.size());
                        foes.push_back(*foe);
                    }
                    team[i].push_back(foe_index.value(key));
                }
            }
            if (std::none_of(team.begin(), team.end(), [](const std::vector<size_t>& place){ return place.empty(); })){
                teams.push_back(std::move(team));
            }
        }
    }
    if (teams.empty() || own.size() < 3){
        return std::nullopt;
    }

    //  Which of your Pokémon are those of the party on the screen?
    std::vector<const Own*> strong;
    for (const Own& one : own){
        strong.push_back(&one);
    }
    std::stable_sort(strong.begin(), strong.end(), [](const Own* a, const Own* b){ return a->cp > b->cp; });
    std::array<const Own*, 3> known = {nullptr, nullptr, nullptr};
    std::vector<Own> made;                              //  (those that are not in the scan, by the name on the screen)
    made.reserve(3);
    for (size_t i = 0; i < 3; i++){
        //  (the name is half behind a button: with another one the CP alone is not enough)
        for (const Own* one : strong){
            if (one->cp == now[i].cp && (now[i].name.isEmpty() || Nav::similarity(letters(one->name), letters(now[i].name)) >= 0.6)
                && std::find(known.begin(), known.end(), one) == known.end()){
                known[i] = one;
                break;
            }
        }
        if (known[i] == nullptr && !now[i].name.isEmpty()){
            const auto team = Battle::team_from_party({{now[i].name, now[i].cp}}, {});
            if (team.has_value() && team->size() == 1){
                made.push_back(Own{team->front(), plain_name(team->front().name), now[i].cp,
                    Battle::species_fast(team->front().species), Battle::species_charged(team->front().species)});
                known[i] = &made.back();
            }
        }
    }

    const auto fight_all = [&](const Own& one){
        std::vector<Duel> duels;
        for (const Foe& foe : foes){
            duels.push_back(duel_of(one, foe));
        }
        return duels;
    };
    std::vector<Fighter> all;
    for (const Own* one : strong){
        if (all.size() >= STRONGEST){
            break;
        }
        const auto same = std::find(known.begin(), known.end(), one);
        const bool in_party = same != known.end();
        const bool other_of_kind = !in_party && std::any_of(known.begin(), known.end(), [&](const Own* k){ return k != nullptr && k->mon.species == one->mon.species; });
        if (other_of_kind || (!in_party && out.contains({one->name, one->cp}))){
            continue;
        }
        Fighter f{one, in_party ? (int)(same - known.begin()) : -1, 1.0, fight_all(*one)};
        if (in_party){
            f.health = now[(size_t)f.place].health;
        }
        all.push_back(std::move(f));
    }
    //  The party on the screen: those in it that are not among the strongest, and one that nobody knows.
    std::array<size_t, 3> party{};
    for (size_t i = 0; i < 3; i++){
        const auto there = std::find_if(all.begin(), all.end(), [&](const Fighter& f){ return f.place == (int)i; });
        if (there != all.end()){
            party[i] = (size_t)(there - all.begin());
            continue;
        }
        Fighter f{known[i], (int)i, now[i].health, {}};
        if (known[i] != nullptr){
            f.duels = fight_all(*known[i]);
        }else{
            std::vector<const Fighter*> alike;
            for (const Fighter& one : all){
                if (one.own != nullptr){
                    alike.push_back(&one);
                }
            }
            std::stable_sort(alike.begin(), alike.end(), [&](const Fighter* a, const Fighter* b){
                return std::abs(a->own->cp - now[i].cp) < std::abs(b->own->cp - now[i].cp);
            });
            alike.resize(std::min(alike.size(), LIKE_IT));
            f.duels.resize(foes.size(), Duel{0, 0, 0, 0, 0, 0});
            for (size_t k = 0; k < foes.size(); k++){
                Duel& d = f.duels[k];
                for (const Fighter* one : alike){
                    const Duel& e = one->duels[k];
                    const double share = 1.0 / (double)alike.size();
                    d.fast += share * e.fast;
                    d.charged += share * e.charged;
                    d.every += share * e.every;
                    d.foe_fast += share * e.foe_fast;
                    d.foe_charged += share * e.foe_charged;
                    d.foe_every += share * e.foe_every;
                }
            }
            if (alike.empty()){
                return std::nullopt;
            }
        }
        party[i] = all.size();
        all.push_back(std::move(f));
    }

    //  Who is tried: the best ones against everything, against each place, and the party on the screen.
    const auto value = [&](const Fighter& f, std::optional<size_t> place){
        double sum = 0;
        double count = 0;
        for (const auto& team : teams){
            for (size_t i = 0; i < 3; i++){
                for (size_t k : team[i]){
                    if (!place.has_value() || *place == i){
                        sum += f.health * worth(f.duels[k]) / (double)team[i].size();
                        count += 1.0 / (double)team[i].size();
                    }
                }
            }
        }
        return sum / count;
    };
    std::vector<size_t> tried(party.begin(), party.end());
    const auto add_best = [&](std::optional<size_t> place, size_t count){
        std::vector<std::pair<double, size_t>> order;
        for (size_t i = 0; i < all.size(); i++){
            if (all[i].own != nullptr){
                order.emplace_back(value(all[i], place), i);
            }
        }
        std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b){ return a.first > b.first; });
        std::set<QString> kinds;
        for (const auto& one : order){
            if (kinds.size() >= count){
                break;
            }
            if (kinds.insert(all[one.second].own->mon.species).second && std::find(tried.begin(), tried.end(), one.second) == tried.end()){
                tried.push_back(one.second);
            }
        }
    };
    add_best(std::nullopt, BEST_OF_ALL);
    for (size_t i = 0; i < 3; i++){
        add_best(i, BEST_OF_PLACE);
    }

    const auto judge = [&](const std::array<size_t, 3>& trio, double& wins){
        std::array<double, 3> health{};
        for (size_t i = 0; i < 3; i++){
            health[i] = all[trio[i]].health;
        }
        double score = 0;
        wins = 0;
        for (const auto& team : teams){
            double sum = 0;
            double won = 0;
            int played = 0;
            for (size_t a : team[0]){
                for (size_t b : team[1]){
                    for (size_t c : team[2]){
                        std::array<const Duel*, 9> duels{};
                        for (size_t i = 0; i < 3; i++){
                            const std::vector<Duel>& d = all[trio[i]].duels;
                            duels[3 * i] = &d[a];
                            duels[3 * i + 1] = &d[b];
                            duels[3 * i + 2] = &d[c];
                        }
                        const double how = play(duels, health, foe_shields);
                        sum += how;
                        won += how >= 1 ? 1 : 0;
                        played++;
                    }
                }
            }
            score += sum / played / (double)teams.size();
            wins += won / played / (double)teams.size();
        }
        return score;
    };
    Choice choice;
    choice.now = judge(party, choice.wins_now);
    choice.score = choice.now;
    std::optional<std::array<size_t, 3>> best;
    for (size_t a : tried){
        for (size_t b : tried){
            for (size_t c : tried){
                const std::array<size_t, 3> trio = {a, b, c};
                bool good = a != b && a != c && b != c;
                for (size_t i = 0; good && i < 3; i++){
                    const Fighter& f = all[trio[i]];
                    good = f.place < 0 || f.place == (int)i;
                    for (size_t k = 0; good && k < i; k++){
                        const Fighter& other = all[trio[k]];
                        good = f.own == nullptr || other.own == nullptr || f.own->mon.species != other.own->mon.species;
                    }
                }
                double wins = 0;
                const double score = good ? judge(trio, wins) : 0;
                if (good && score > choice.score + 1e-9){
                    best = trio;
                    choice.score = score;
                    choice.wins = wins;
                }
            }
        }
    }
    if (!best.has_value() || (choice.score < choice.now + GAIN && choice.wins < choice.wins_now + GAIN)){
        return std::nullopt;
    }
    for (size_t i = 0; i < 3; i++){
        const Fighter& f = all[(*best)[i]];
        choice.party[i] = f.place >= 0 ? std::pair<QString, int>{f.own != nullptr ? f.own->name : now[i].name, now[i].cp}
                                       : std::pair<QString, int>{f.own->name, f.own->cp};
    }
    return choice;
}


}
}
}
}
