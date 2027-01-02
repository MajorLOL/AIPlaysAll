/*  AIPlaysAll Pokemon GO Bot (AIPlaysAll itself plays Pokémon GO on the phone: the steps of the bot over the agent)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoBot.h.
 *
 */

#include <chrono>
#include <cmath>
#include <future>
#include <stdexcept>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTime>
#include <QRegularExpression>
#include <QTimeZone>
#include "AIPlaysAll_PokemonGoBot.h"
#include "AIPlaysAll_PokemonGoCatch.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoMap.h"
#include "AIPlaysAll_PokemonGoRocketFight.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_StuckWatch.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Bot{

namespace{
const double BAG_FULL_WAIT = 30 * 60;               //  s: no spinning after the message that the bag is full (spin_stop.BAG_FULL_WAIT)
const double STEP_ERROR_WAIT = 10;                  //  s after a step that failed (the loop of gamebot.py)
}


std::vector<Detection> PhoneDetector::map(const cv::Mat& img, const cv::Rect& box, double threshold, int top){
    const cv::Rect inside = box & cv::Rect(0, 0, img.cols, img.rows);
    if (inside.width <= 0 || inside.height <= 0){
        return {};
    }
    return m_phone.map_objects(img(inside), threshold, top);
}

std::vector<std::vector<Detection>> PhoneDetector::maps(const cv::Mat& img, const std::vector<cv::Rect>& boxes, double threshold, int top){
    std::vector<cv::Mat> parts;
    std::vector<size_t> which;                  //  (a box outside the picture shows nothing)
    for (size_t c = 0; c < boxes.size(); c++){
        const cv::Rect inside = boxes[c] & cv::Rect(0, 0, img.cols, img.rows);
        if (inside.width > 0 && inside.height > 0){
            parts.push_back(img(inside));
            which.push_back(c);
        }
    }
    std::vector<std::vector<Detection>> found = m_phone.map_looks(parts, threshold, top);
    std::vector<std::vector<Detection>> out(boxes.size());
    for (size_t c = 0; c < which.size(); c++){
        out[which[c]] = std::move(found[c]);
    }
    return out;
}


Switches playable(const Switches& asked, bool heat){
    Switches out = asked;
    //  (Everything is ported now: the weekly round of the teams too, #367 and #382.  Build 0.3.0.32 still switched it off here, so the
    //  option "Keep the teams up to date" did nothing.)
    //  The pause for the heat needs the temperatures, and only an agent of 0.2.4 or later can give them.
    if (!heat){
        out["heat_pause"] = false;
    }
    //  The vote over pictures for weak hits on the map (only in C++, AIPlaysAll_PokemonGoMap.h): on unless the program says otherwise.
    if (out.find("sight_vote") == out.end()){
        out["sight_vote"] = true;
    }
    //  The sight filters (feet of the trainer, the Rocket "R", the thorough look at a small stop out of reach): the same.
    if (out.find("sight_filters") == out.end()){
        out["sight_filters"] = true;
    }
    return out;
}


PhoneBot::PhoneBot(Phone::AgentHost& phone, const Switches& switches, const Texts& texts, const QString& folder)
    : m_phone(phone)
    , m_switches(playable(switches, phone.reads_heat()))
    , m_texts(texts)
    , m_folder(folder)
    , m_detector(phone)
    , m_eyes(m_detector)
    , m_random(std::random_device{}())
{
    m_map.catching = m_switches["catch"];
    m_map.spin = m_switches["spin"];
    //  The data of the Pokémon and their moves (battles, Team GO Rocket): in the program itself (build 0.3.0.6 never loaded it).
    QString data_error;
    if (!Battle::data_loaded() && !Battle::load_data(Battle::BUILT_IN_DATA, data_error)){
        m_phone.log("battle: the data of the battles could not be loaded (" + data_error + ")");
    }
    //  The layout check tells the log of a new size of the screen (and judges its shape) when it is on.
    m_phone.watch_size(layout_active());
    //  The Start button of the program: a new run right away ("button"); otherwise (the bot was started again) a run that is still going carries on.
    const auto force = m_texts.find("daily_force");
    m_daily.force = force == m_texts.end() ? QString("button") : force->second;
    //  The sight diary, and the bars of the map looks when sight-thresholds.json says other ones.
    m_sight = std::make_unique<Sight::Diary>(m_folder, [this](const QString& line){ m_phone.log(line); });
    m_usual_th = m_eyes.th;
    if (!m_folder.isEmpty()){
        QString said;
        if (Sight::load_thresholds(m_folder + "/sight-thresholds.json", m_eyes.th, said)){
            log(said);
            m_usual_th.reset();                         //  (the person's own go before those of a repair)
        }
    }
    //  What the throws learned before (load_cal()).
    if (!m_folder.isEmpty()){
        QFile file(m_folder + "/gamebot_throw.json");
        if (file.open(QIODevice::ReadOnly)){
            const QJsonObject saved = QJsonDocument::fromJson(file.readAll()).object();
            if (Throw::cal_load(m_memory.cal, saved)){
                log("throw: what was learned of the throws is taken from gamebot_throw.json");
            }
        }
    }
    PartCounts::tells_its_parts();
    m_phone.set_on_line([this](const QString& line){
        on_line(line);
        watch_storage(line);
    });
}

PhoneBot::~PhoneBot(){
    m_phone.watch_size(false);
    {
        std::lock_guard<std::mutex> lock(m_running_lock);
        for (auto& one : m_running){
            if (one.second->thread.joinable()){
                one.second->thread.join();
            }
        }
    }
    m_phone.set_on_line(std::function<void(const QString&)>());
    storage_done();
}


//  ---- how the parts go (AIPlaysAll_PokemonGoParts.h)

namespace{
//  s that a Pokémon is not chosen against Team GO Rocket after it was not in the list or had lost too much HP.
const double LEFT_OUT_FOR = 12 * 3600;
//  The lines of the log that are kept for the reason of a go: more than the longest go writes (a round of the gifts).
const qsizetype LINES_KEPT = 1000;
}

void PhoneBot::on_line(const QString& text){
    if (Parts::round_goes_on(text)){            //  (23 December: "Stuck? No progress for 30:00" on Discord in the middle of the weekly round; 29 December: of the gifts)
        note_run_progress();
    }
    std::optional<Parts::LineWatch::Note> note;
    {
        std::lock_guard<std::mutex> lock(m_lines_lock);
        m_lines << text;
        m_lines_count++;
        if (m_lines.size() > 2 * LINES_KEPT){
            m_lines.remove(0, m_lines.size() - LINES_KEPT);
        }
        note = m_line_watch.line(text, monotonic());
        m_ran_away = m_ran_away || text == "too many misses - running away";
    }
    if (note.has_value()){
        PartCounts::note(part_name(note->part, note->kind), note->result.outcome, note->result.why, (int64_t)(note->seconds * 1000), note->kind);
    }
}

void PhoneBot::watch_storage(const QString& text){
    if (!Storage::says_something(text)){
        return;
    }
    std::optional<Storage::News> news;
    try{
        QJsonObject memory = read_json(Storage::MEMORY_FILE);
        const QJsonObject before = memory.value(package()).toObject();
        QJsonObject app = before;
        news = Storage::line(text, app, wall());
        if (app != before){
            memory[package()] = app;
            write_json(Storage::MEMORY_FILE, memory);
        }
        m_room_part = part_name(Storage::PART, PartCounts::Kind::NORMAL);       //  (each app has a storage of its own)
        if (app.contains("full") && !m_full_since.has_value()){
            m_full_since = monotonic();
            if (!news.has_value()){
                news = Storage::still_full(app);        //  (told less than a day ago: only in the log, once each time that the app is played)
            }
        }else if (!app.contains("full") && m_full_since.has_value()){
            storage_done();                             //  (there is room again)
        }
        if (!app.contains("full")){
            m_reward_waits.remove(package());
        }
    }catch (const std::exception&){
        //  (the file cannot be written: it is told again the next time)
    }
    if (news.has_value() && m_storage_report){
        m_storage_report(package(), *news);
    }
}

void PhoneBot::storage_done(){
    if (m_full_since.has_value()){
        PartCounts::note(m_room_part, PartCounts::Outcome::FAILED, Storage::PART_WHY,
            (int64_t)((monotonic() - *m_full_since) * 1000), PartCounts::Kind::LUCK);
        m_full_since.reset();
    }else if (m_caught > m_caught_before){
        PartCounts::note(m_room_part, PartCounts::Outcome::WORKED, "", 0, PartCounts::Kind::LUCK);
    }
    m_caught_before = m_caught;
}

uint64_t PhoneBot::lines_told(){
    std::lock_guard<std::mutex> lock(m_lines_lock);
    return m_lines_count;
}

QStringList PhoneBot::lines_since(uint64_t count){
    std::lock_guard<std::mutex> lock(m_lines_lock);
    const uint64_t first = m_lines_count - (uint64_t)m_lines.size();        //  (how many were let go of)
    return count <= first ? m_lines : m_lines.mid((qsizetype)(count - first));
}

cv::Mat PhoneBot::quick_screenshot(){
    return quick_screenshot_grab(std::function<void()>());
}

void PhoneBot::timers(){
    if (m_spin_at.has_value() && wall() >= *m_spin_at){
        m_spin_at.reset();
        m_map.spin = m_switches["spin"];
        m_map.bag_is_full = false;
        log("spinning PokéStops again (the pause for the full bag is over)");
    }
    if (m_catch_at.has_value() && wall() >= *m_catch_at){
        m_catch_at.reset();
        Step::resume_catching(*this, m_map);
    }
}

QString PhoneBot::counts() const{
    return QString("(this run: %1 stops, %2 caught, %3 fled)").arg(m_stops).arg(m_caught).arg(m_fled);
}

double PhoneBot::uniform(double lo, double hi){
    return std::uniform_real_distribution<double>(lo, hi)(m_random);
}
double PhoneBot::unit(){
    return std::uniform_real_distribution<double>(0.0, 1.0)(m_random);
}

bool PhoneBot::setting(const QString& key, bool fallback){
    const auto it = m_switches.find(key);
    return it == m_switches.end() ? fallback : it->second;
}
bool PhoneBot::wanted(const QString& key){
    //  (gamebot.wanted(): on when the web interface does not say; the two of the daily run and the full storage are off then.)
    const auto it = m_switches.find(key);
    if (it == m_switches.end()){
        return key != "spin_only_when_full" && key != "daily_cycle";
    }
    return it->second;
}

QString PhoneBot::count(const QString& key){
    if (key == "stops"){
        m_stops++;
    }else if (key == "caught" || key == "fled"){
        const bool caught = key == "caught";
        (caught ? m_caught : m_fled)++;
        bool ran_away = false;
        {
            std::lock_guard<std::mutex> lock(m_lines_lock);
            std::swap(ran_away, m_ran_away);
        }
        //  (A catch is counted in the middle of the look at the catch screen: that time is its own too.)
        const double now = monotonic();
        const double took = m_encounter_s + (m_encounter_from.has_value() ? now - *m_encounter_from : 0);
        PartCounts::note(Parts::CATCH, caught ? PartCounts::Outcome::WORKED : PartCounts::Outcome::FAILED,
            caught ? "" : ran_away ? "not caught with all its balls: the bot ran away" : "it fled, or was gone after the last ball",
            (int64_t)(took * 1000), PartCounts::Kind::LUCK);
        m_encounter_s = 0;
        if (m_encounter_from.has_value()){
            m_encounter_from = now;
        }
    }
    if (m_on_count){
        m_on_count(key);
    }
    return counts();
}

bool PhoneBot::gifts_round(){
    return Gifts::rounds([&](bool stop_when_full){
        return counted(Parts::GIFTS, PartCounts::Kind::NORMAL, [&]{ return Gifts::gifts_round(*this, stop_when_full); },
            [](const Gifts::Round&, const QStringList& lines){ return Parts::gifts_result(lines); });
    }, [&]{
        log("gifts: cleaning up the bag first, then the rest of the gifts");
        try{
            return clean_bag();
        }catch (const Flow::Interrupted&){
            throw;
        }catch (const std::exception& e){
            log(QString("bag clean-up: error ") + QString::fromUtf8(e.what()));
            bag_to_map();
            return 0;
        }
    }, setting("bag_clean", true));                     //  (the option 'Clean up a full bag')
}
bool PhoneBot::quests_due(const cv::Mat& img){
    return Quests::quests_due(*this, m_quests, img);
}
QString PhoneBot::claim_quests(){
    return counted(Parts::QUESTS, PartCounts::Kind::NORMAL, [&]{
        const QString got = Quests::claim_quests(*this, m_quests);
        return got == "nothing" ? Quests::claim_rest(*this, m_quests) : got;        //  (still gold: the rest of the research)
    }, Parts::menu_result);
}
bool PhoneBot::eggs_due(const cv::Mat& img){
    return Quests::eggs_due(*this, m_eggs, img);
}
QString PhoneBot::incubate_eggs(){
    return counted(Parts::EGGS, PartCounts::Kind::NORMAL, [&]{ return Quests::incubate_eggs(*this, m_eggs); }, Parts::menu_result);
}
QString PhoneBot::rocket_battle(){
    m_rocket_fights = 0;
    return counted(Parts::ROCKET, PartCounts::Kind::NORMAL, [&]{ return Rocket::rocket_battle(*this); },
        [&](const QString& result, const QStringList& lines){ return Parts::rocket_result(result, m_rocket_fights > 0, lines); });
}
QString PhoneBot::screen_state(const cv::Mat& small){
    return Loop::fight_state(*this, small);
}
void PhoneBot::rocket_fight(){
    m_rocket_fights++;
    RocketFight::rocket_fight(*this);
}
std::optional<Lineups::Choice> PhoneBot::best_party(const QString& who, const Lineups::Party& now){
    if (m_lineups == nullptr){
        return std::nullopt;
    }
    const std::vector<Lineups::Lineup> lineups = Lineups::of(who, m_lineups->lineups(wall()));
    if (lineups.empty()){
        log(QString("rocket: the Pokémon of %1 are not known - the party stays as it is").arg(Lineups::title(who)));
        return std::nullopt;
    }
    const std::vector<Lineups::Own> own = Lineups::own_from(load_collection());
    if (own.size() < 3){
        log("rocket: there is no scan of the Pokémon of this game (Your Pokémon and teams) - the party stays as it is");
        return std::nullopt;
    }
    LeftOut& out = m_left_out[package()];
    if (wall() - out.since > LEFT_OUT_FOR){
        out.mons.clear();
    }
    const std::optional<Lineups::Choice> choice = Lineups::choose(lineups, own, now, out.mons);
    if (!choice.has_value()){
        log(QString("rocket: no better party against %1 in the scan of %2 Pokémon").arg(Lineups::title(who)).arg(own.size()));
    }
    return choice;
}
void PhoneBot::leave_out(const QString& name, int cp){
    LeftOut& out = m_left_out[package()];
    if (out.mons.empty()){
        out.since = wall();
    }
    out.mons.insert({name, cp});
}
void PhoneBot::party_fights(const std::array<int, 3>& cps){
    for (size_t i = 0; i < 3; i++){                         //  (a second tap can fall on a page that fades already: what was read stays)
        m_in_fight[i] = cps[i] > 0 ? cps[i] : m_in_fight[i];
    }
}
void PhoneBot::party_lost(){
    if (!revives_party() || m_lost_told){
        return;
    }
    m_lost_told = true;
    if (!m_fainted.lost(package(), m_in_fight)){
        log("revive: the CP of the party that lost are not known - nobody gets a Revive");
    }else if (std::find(m_in_fight.begin(), m_in_fight.end(), 0) != m_in_fight.end()){
        log("revive: not all of the CP of the party that lost are known - the others get a Revive");
    }
}
void PhoneBot::check_menu_full(){
    Bag::check_menu_full(*this, m_map);
}
void PhoneBot::check_all_full(){
    Bag::check_all_full(*this, m_map);
}
int PhoneBot::clean_bag(){
    const Phone::AgentHost::AsItSays names(m_phone);        //  (what is thrown away goes by what the game says, not by a repair)
    return counted(Parts::BAG, PartCounts::Kind::NORMAL, [&]{ return Bag::clean_bag(*this, m_bag); }, Parts::bag_result);
}
void PhoneBot::bag_to_map(){
    Bag::bag_to_map(*this);
}

QString PhoneBot::shell(const QStringList& args){
    QStringList words = args;
    if (!words.isEmpty() && words.front() == "adb"){
        words.pop_front();
    }
    if (!words.isEmpty() && words.front() == "shell"){
        words.pop_front();
    }
    //  A command comes as one word for each part, or whole as one word (`"input keyevent 123 67 67"`, as gamebot.py gives it to the shell).
    const QString line = words.join(' ');
    words = line.split(' ', Qt::SkipEmptyParts);
    QString error;
    if (words.size() == 3 && words[0] == "am" && words[1] == "force-stop"){
        if (words[2] != m_phone.package()){
            throw std::runtime_error("only the Pokémon GO app that is played can be closed: " + words[2].toStdString());
        }
        m_phone.stop_game();
        return QString();
    }
    //  `input keyevent <key> [<key> ...]`: each key by its number or as KEYCODE_<name>, one after the other.  (gamebot.py sends keys by number:
    //  `input keyevent 66` for Enter, and the search field of the teams and the shiny look is emptied with `input keyevent 123 67 67 ...` (end,
    //  then 40 x delete).  Build 0.3.0.33 stopped at the first, build 0.3.12.4 at the second with "not a command that the agent can give the
    //  phone": only one key, by a name the agent knew, got through.  It still did in build 0.3.18.3: the 41 keys come whole, as one word.)
    if (words.size() >= 3 && words[0] == "input" && words[1] == "keyevent"){
        std::vector<QString> names;
        std::vector<int> codes;
        for (qsizetype c = 2; c < words.size(); c++){
            bool number = false;
            const int code = words[c].toInt(&number);
            if (number && code >= 0 && code <= 300){
                names.emplace_back();
                codes.push_back(code);
            }else if (words[c].startsWith("KEYCODE_") && words[c].size() > 8){
                names.push_back(words[c].mid(8));
                codes.push_back(-1);
            }else{
                throw std::runtime_error("not a key that the agent can give the phone: " + words[c].toStdString());
            }
        }
        for (size_t c = 0; c < codes.size(); c++){
            const bool sent = codes[c] >= 0 ? m_phone.agent().keycode(codes[c], &error) : m_phone.agent().key(names[c], &error);
            if (!sent){
                throw std::runtime_error(("the key " + (codes[c] >= 0 ? QString::number(codes[c]) : names[c]) + " did not reach the phone: " + error).toStdString());
            }
        }
        return QString();
    }
    if (words.size() == 2 && words[0] == "pidof"){
        //  gamebot.py waits here until the game runs again; the agent cannot say whether it does, so the bot ends the run.
        log("the game is closed and the agent cannot tell when it is open again: the bot stops here - start it again when the game is open");
        throw Flow::Interrupted();
    }
    //  `input text '<text>'` (the search of the Pokémon storage, the name of a tag; gamebot._type_text()): /v1/text of the agent, which takes
    //  letters, digits, spaces and . , _ @ : / + - & (the & of a search from agent 0.5.5 on).  What it does not take is left out.
    if (line.startsWith("input text ")){
        QString typed = line.mid(11).trimmed();
        if (typed.size() >= 2 && typed.startsWith('\'') && typed.endsWith('\'')){
            typed = typed.mid(1, typed.size() - 2);
        }
        typed.replace("%s", " ");
        static const QRegularExpression not_taken("[^A-Za-z0-9 ._@:,/+&-]");
        const QString sent = QString(typed).remove(not_taken);
        if (sent != typed){
            log("the phone is given '" + sent + "' in place of '" + typed + "' (the agent types only letters, digits and . , _ @ : / + - &)");
        }
        if (!m_phone.agent().text(sent.left(200), &error)){
            throw std::runtime_error(("the text '" + sent + "' did not reach the phone: " + error
                + (sent.contains('&') ? " (typing & needs agent 0.5.5)" : "")).toStdString());
        }
        return QString();
    }
    throw std::runtime_error("not a command that the agent can give the phone: " + words.join(" ").toStdString());
}

QJsonValue PhoneBot::bag_keep_saved(){
    const auto it = m_texts.find("bag_keep");
    if (it == m_texts.end()){
        return QJsonValue();
    }
    const QJsonDocument doc = QJsonDocument::fromJson(it->second.toUtf8());
    return doc.isObject() ? QJsonValue(doc.object()) : QJsonValue();
}

void PhoneBot::run_done(){
    m_daily.done = true;                                //  (the daily run goes on with the next app)
}

std::optional<QByteArray> PhoneBot::read_file(const QString& file){
    if (m_folder.isEmpty()){
        const auto it = m_files.find(file);
        return it == m_files.end() ? std::nullopt : std::optional<QByteArray>(it->second);
    }
    QFile in(m_folder + "/" + file);
    if (!in.open(QIODevice::ReadOnly)){
        return std::nullopt;
    }
    return in.readAll();
}

bool PhoneBot::write_file(const QString& file, const QByteArray& data){
    if (m_folder.isEmpty()){
        m_files[file] = data;
        return true;
    }
    QFile out(m_folder + "/" + file);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)){
        return false;
    }
    out.write(data);
    return true;
}

std::optional<QByteArray> PhoneBot::gift_state_read(const QString& file){
    return read_file(file);
}

void PhoneBot::gift_state_write(const QString& file, const QByteArray& json){
    if (!write_file(file, json)){
        log("gifts: the memory of the day cannot be written to " + m_folder + "/" + file);
    }
}

void PhoneBot::resume_spin_later(){
    m_spin_at = wall() + BAG_FULL_WAIT;
}

//  ---- the daily run

namespace{
const char* const DAILY_FILE = "gamebot_daily.json";
}

double PhoneBot::daily_step(){
    timers();
    return Step::step(*this, m_map, m_step);
}

std::optional<QJsonObject> PhoneBot::read_daily(){
    const std::optional<QByteArray> data = read_file(DAILY_FILE);
    if (!data.has_value()){
        return std::nullopt;
    }
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(*data, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()){
        return std::nullopt;                            //  (no file that can be used: the daily run starts as if there were none)
    }
    return doc.object();
}

void PhoneBot::write_daily(const QJsonObject& daily){
    if (!write_file(DAILY_FILE, QJsonDocument(daily).toJson(QJsonDocument::Compact))){
        log("daily run: the file of the run cannot be written to " + m_folder + "/" + DAILY_FILE);
    }
}

QJsonValue PhoneBot::setting_value(const QString& key){
    const auto it = m_texts.find(key);
    return it == m_texts.end() ? QJsonValue(QJsonValue::Undefined) : QJsonValue(it->second);
}

QStringList PhoneBot::game_packages(){
    const QStringList only{QString(Start::MAIN_PACKAGE)};
    QStringList packages;
    QString error;
    if (!m_phone.agent().app_list(packages, &error)){
        if (!m_told_packages){
            m_told_packages = true;
            log("the installed Pokémon GO apps cannot be listed (" + error + ") - only the Play Store app is played");
        }
        return only;
    }
    return packages.isEmpty() ? only : packages;
}

Start::Settings PhoneBot::battle_settings(){
    Start::Settings settings;
    const auto on = m_switches.find("battle");
    settings.battle = on != m_switches.end() && on->second;
    const auto text = [&](const char* key) -> std::optional<QString>{
        const auto it = m_texts.find(QString::fromLatin1(key));
        return it == m_texts.end() ? std::nullopt : std::optional<QString>(it->second);
    };
    settings.app = text("battle_app").value_or(QString());
    settings.league = text("battle_league");
    if (const std::optional<QString> count = text("battle_count")){
        bool ok = false;
        const int n = count->trimmed().toInt(&ok);
        if (ok){
            settings.count = n;
        }
    }
    return settings;
}

bool PhoneBot::battle_wanted(){
    return battle_settings().battle;                    //  (the order of the apps stays the same when one is done for today)
}

QString PhoneBot::battle_app(){
    return Start::choose(battle_settings(), m_phone.battles_done_today()).app;
}

void PhoneBot::reset_for_game(){
    //  reset_for_game() of gamebot.py: the game is played from the start.
    m_quests = Quests::State();                         //  (the other app has rewards of its own: 'nothing to claim' or a full storage of this one says nothing of it)
    m_eggs.full = false;                                //  (the other app has a storage of its own: said again when that one is full)
    storage_done();
    m_look_left.reset();
    m_map.spin = true;
    m_map.catching = true;
    m_map.storage_full = false;
    m_map.bag_is_full = false;
    m_map.menu_check_last = 0.0;
    m_map.gift_last = 0.0;                              //  (the gifts round straight away)
    m_map.gift_fails = 0;
    m_map.bag_start.reset();                            //  (and before it, the bag: is there room?)
    m_map.bag_cleaned.reset();                          //  (this bag was not cleaned up yet: without it a full one closed the app at once, up to 20 minutes after the other app's)
    m_map.bag_gave = false;
    m_map.rotation.steps = 0;
    m_map.cooldown.clear();
    m_map.misses.clear();
    m_map.spin_fails = 0;
    m_map.stops_rest_until = 0.0;
    m_map.rocket_rest_until = 0.0;
    m_map.rocket_fails = 0;
    Map::reset_encounter(*this, m_map);                 //  (the time of the last app can be up right after a throw)
    m_spin_at.reset();                                  //  (the pauses of the last game are over)
    m_catch_at.reset();
    m_app_held = 0;
    m_daily.done = false;
}

void PhoneBot::close_game_completely(){
    //  gamebot.close_game_completely(): after a catch since the last look, first the shinies, the 100% Pokémon ... of the last day.
    if (m_find_report && !m_find_kinds.empty() && m_caught > 0 && m_caught != m_finds_checked){
        m_finds_checked = m_caught;
        try{
            check_finds();
        }catch (const Flow::Interrupted&){
            throw;
        }catch (const std::runtime_error& e){          //  (the look is extra: the game is closed all the same)
            log(QString("finds: the look at the storage failed (%1)").arg(QString::fromStdString(e.what())));
        }
    }
    Bag::close_game_completely(*this);
}

namespace{

struct FindKind{
    const char* search;                                 //  the word in the search of the storage
    const char* name;                                   //  in the log
    const char* file;                                   //  of the picture; and gamebot_<file>.json: the ones that were told
};
const FindKind& find_kind(PhoneBot::Find find){
    static const FindKind SHINY{"shiny", "shinies", "shinies"};
    static const FindKind PERFECT{"4*", "100% Pokémon", "perfect"};
    static const FindKind XXL{"xxl", "XXL Pokémon", "xxl"};
    static const FindKind XXS{"xxs", "XXS Pokémon", "xxs"};
    switch (find){
    case PhoneBot::Find::PERFECT:
        return PERFECT;
    case PhoneBot::Find::XXL:
        return XXL;
    case PhoneBot::Find::XXS:
        return XXS;
    case PhoneBot::Find::SHINY:
        break;
    }
    return SHINY;
}

}

QString PhoneBot::find_search(const std::vector<Find>& kinds){
    QStringList words;
    for (Find find : kinds){
        words << find_kind(find).search;
    }
    return words.join(',') + "&age0";
}

std::optional<Teams::StorageLook> PhoneBot::search_finds(const std::vector<Find>& kinds){
    Teams::StorageLook res = counted(Parts::FINDS, PartCounts::Kind::NORMAL,
        [&]{ return Teams::storage_look(*this, find_search(kinds)); },
        [](const Teams::StorageLook& look, const QStringList&){
            return look.ok && !look.shot.empty() ? Parts::Result{PartCounts::Outcome::WORKED, ""}
                : Parts::Result{PartCounts::Outcome::FAILED, look.why.isEmpty() ? "the storage was not searched" : look.why.toStdString()};
        }
    );
    if (!res.ok || res.shot.empty()){
        log("finds: the storage was not searched (" + (res.why.isEmpty() ? QString("unknown") : res.why) + ")");
        return std::nullopt;
    }
    return res;
}

std::vector<std::pair<QString, int>> PhoneBot::new_finds(const std::vector<std::pair<QString, int>>& found, const QString& memory, bool keep){
    QJsonObject apps = read_json(memory);
    QJsonObject seen = apps.value(package()).toObject();
    const std::vector<std::pair<QString, int>> fresh = Teams::new_shinies(found, seen, wall());
    if (keep){
        apps[package()] = seen;
        write_json(memory, apps);
    }
    return fresh;
}

void PhoneBot::check_finds(){
    if (m_find_kinds.size() == 1){
        tell_new(m_find_kinds.front());
        return;
    }
    //  A look takes half a minute, and nearly always there is nothing new: so first one look for all of them.
    const QString memory = "gamebot_finds.json";
    const std::optional<Teams::StorageLook> res = search_finds(m_find_kinds);
    if (!res.has_value()){
        return;
    }
    const std::vector<std::pair<QString, int>> found = Nav::storage_tiles(res->lines, res->shot.cols, res->shot.rows);
    const size_t fresh = new_finds(found, memory, false).size();
    log(QString("finds: %1 special ones in the last day, %2 new").arg(found.size()).arg(fresh));
    if (fresh == 0){
        return;
    }
    //  (One Pokémon can be more than one of them.  What could not be looked at now is looked at after the next catch.)
    bool all = true;
    for (Find find : m_find_kinds){
        all &= tell_new(find);
    }
    if (all){
        new_finds(found, memory, true);
    }
}

bool PhoneBot::tell_new(Find find){
    const std::optional<Teams::StorageLook> res = search_finds({find});
    if (!res.has_value()){
        return false;
    }
    const FindKind& kind = find_kind(find);
    const std::vector<std::pair<QString, int>> found = Nav::storage_tiles(res->lines, res->shot.cols, res->shot.rows);
    const std::vector<std::pair<QString, int>> fresh = new_finds(found, QString("gamebot_") + kind.file + ".json", true);
    QStringList told;
    for (const std::pair<QString, int>& f : fresh){
        told << (f.first.isEmpty() ? QString("(name not read)") : f.first) + " CP " + QString::number(f.second);
    }
    log(QString::fromUtf8(kind.name) + QString(": %1 in the last day, %2 new").arg(found.size()).arg(fresh.size()) + (fresh.empty() ? QString() : ": " + told.join(", ")));
    if (!fresh.empty() && m_find_report){
        const QString name = QString(kind.file) + "-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".png";
        m_phone.save_picture(name, res->shot);
        m_find_report(find, package(), fresh, (int)found.size(), m_folder.isEmpty() ? QString() : m_folder + "/pictures/" + name);
    }
    return true;
}

bool PhoneBot::reward_waits(){
    return m_map.storage_full && m_reward_waits.value(package(), -1) == daily_start();
}

bool PhoneBot::battles_wait(){
    m_look_left.reset();
    if (!m_map.storage_full || !battle_wanted() || m_phone.battles_done_today()){
        return false;
    }
    if (reward_waits()){
        return true;
    }
    log("battle: the Pokémon storage is full - first a look whether a battle can start, then the battle parties");
    const Flow::Info info = counted(Parts::BATTLES, PartCounts::Kind::NORMAL, [&]{ return Flow::open_menu(m_phone, true); },
        [](const Flow::Info& look, const QStringList&){
            return look.storage_full ? std::optional<Parts::Result>(Parts::Result{PartCounts::Outcome::NOTHING, ""}) : std::nullopt;
        }
    );
    if (info.done_today){
        m_phone.mark_battles_done();
    }
    if (info.storage_full){
        m_reward_waits[package()] = daily_start();
    }
    if (info.leave){
        m_look_left = info.catch_reward;                //  (no parties from here, and no battles before the normal bot is done with that screen)
    }
    return info.storage_full || info.leave;
}

Start::AutoBattle PhoneBot::auto_battle(const QString& package, const Daily::Beat& beat, const Daily::Ask&, const Daily::Ask& time_up){
    if (m_look_left.has_value()){
        Start::AutoBattle later;
        later.resume = *m_look_left;
        m_look_left.reset();
        return later;
    }
    if (reward_waits()){
        log("battle: the reward of the last set waits for room in the Pokémon storage - no battles and no battle parties until you make room in the game");
        return Start::AutoBattle();
    }
    //  What the battles are asked for and told while they go on (see Phone::Hooks): the run's beat() and time_up(), the names of the team, the count.
    Phone::Hooks hooks;
    hooks.beat = beat;
    hooks.no_more = time_up;
    hooks.team_names = [this]{ return m_team_names; };
    hooks.fighters = [this](const Nav::Lines& screen){ return Teams::fighters(load_teams(), screen); };
    hooks.day_count = [this](const QString& key){
        (key == "won" ? m_won : m_lost)++;
        if (m_on_count){
            m_on_count(key);
        }
        return QString("(this run: %1 won, %2 lost)").arg(m_won).arg(m_lost);
    };
    struct Hooked{
        Phone::AgentHost& phone;
        ~Hooked(){ phone.set_hooks(Phone::Hooks()); }
    } hooked{m_phone};
    m_phone.set_hooks(hooks);
    //  The battles begin on the map: the Pokémon that a set gave is caught or gone.  It was remembered through 20 minutes of battles (11 December 2026,
    //  23:09 to 23:31), and after a throw the normal bot takes a green button of a screen that it does not know for the OK of the catch.
    Map::reset_encounter(*this, m_map);
    //  Every app of the run fights its own battles (MajorLOL, 22 December 2026); 'battle_app' says which one goes first.
    Start::Settings settings = battle_settings();
    settings.app = package;
    const Start::Runner battles = [this](Flow::Host& host, const std::vector<Battle::Mon>& team, int count){
        const Flow::Run res = counted(Parts::BATTLES, PartCounts::Kind::NORMAL, [&]{ return Flow::battle_run(host, team, count); }, Parts::battles_result);
        if (res.storage_full){
            m_reward_waits[this->package()] = daily_start();
        }
        return res;
    };
    return Start::auto_battle(m_phone, package, settings, m_phone.battles_done_today(), [&]{
        const std::vector<Battle::Mon> team = battle_team();
        m_team_names.clear();
        for (const Battle::Mon& mon : team){
            m_team_names << mon.name;
        }
        return team;
    }, battles, [this]{ Map::bag_before_battles(*this, m_map); });
}

std::vector<Battle::Mon> PhoneBot::battle_team(){
    //  The team that was made for this app; else battle_team.json, which is that of the app that was chosen; else the preset.
    const QString app = package();
    const Start::Choice choice = Start::choose(battle_settings(), false);
    const QJsonArray entries = Teams::battle_team_from_file(load_teams(), choice.league);
    if (!entries.isEmpty()){
        return Battle::team_of(entries);
    }
    if (app == choice.app){
        return m_phone.load_team();
    }
    log("battle: no team of " + app + " for '" + choice.league + "' yet (Your Pokémon and teams makes one) - the preset team is used");
    return Battle::build_team(Battle::default_team());
}

bool PhoneBot::teams_due(const QString&){
    if (!wanted("teams_weekly")){
        return false;
    }
    if (m_pvpoke == nullptr || m_pvpoke->table().empty()){
        if (!m_told_teams){
            m_told_teams = true;
            log("teams: keeping the teams up to date needs PvPoke's data, which this run does not have");
        }
        return false;
    }
    return Teams::teams_due(load_collection(), wall());
}

void PhoneBot::teams_refresh(const QString&, const Daily::Ask& stop){
    const bool made = counted(Parts::TEAMS, PartCounts::Kind::NORMAL, [&]{ return Teams::teams_refresh(*this, [&]{ return stop && stop(); }); },
        [&](bool done, const QStringList& lines){ return Parts::teams_result(done, stop && stop(), lines); }
    );
    if (made && !(stop && stop())){
        m_parties_tried[package()] = daily_start();     //  (the round made the battle parties too, or could not)
    }
}

double PhoneBot::daily_start(){
    const std::optional<QJsonObject> daily = read_daily();
    return daily.has_value() ? daily->value("start").toDouble() : 0;
}

bool PhoneBot::parties_due(const QString&){
    //  First the teams themselves, also when no party is asked for: the battles that come next look in them too.
    if (m_teams_looked.value(package(), -1) != daily_start()){
        m_teams_looked[package()] = daily_start();
        renew_teams();
    }
    //  (once per daily run and app: the program goes on for days, and a screen that was not read today can be read tomorrow)
    if (!wanted("battle_parties") || m_pvpoke == nullptr || m_parties_tried.value(package(), -1) == daily_start()){
        return false;
    }
    return Teams::parties_due(*this);
}

void PhoneBot::renew_teams(){
    if (m_pvpoke == nullptr){
        return;
    }
    try{
        Teams::renew_teams(*this);
    }catch (const Flow::Interrupted&){
        throw;
    }catch (const std::exception& e){
        log(QString("teams: error %1").arg(QString::fromUtf8(e.what())));
    }
}

void PhoneBot::make_parties(const QString&, const Daily::Beat& beat, const Daily::Ask& stop){
    m_parties_tried[package()] = daily_start();
    counted(Parts::PARTY, PartCounts::Kind::NORMAL,
        [&]{ return Teams::make_battle_parties(*this, load_teams(), [&]{ if (beat){ beat(); } }, [&]{ return stop && stop(); }); },
        [&](int made, const QStringList& lines){
            return Parts::party_result(made, (int)Teams::party_wanted(load_teams(), table()).size(), stop && stop(), lines);
        }
    );
    if (stop && stop()){
        m_parties_tried.remove(package());              //  (cut short: the next turn goes on with it)
    }
}


//  ---- your Pokémon and the teams

QJsonObject PhoneBot::read_json(const QString& file){
    const std::optional<QByteArray> data = read_file(file);
    if (!data.has_value()){
        return QJsonObject();
    }
    const QJsonDocument doc = QJsonDocument::fromJson(*data);
    return doc.isObject() ? doc.object() : QJsonObject();
}

void PhoneBot::write_json(const QString& file, const QJsonObject& object){
    if (m_folder.isEmpty()){
        m_files[file] = QJsonDocument(object).toJson(QJsonDocument::Compact);
        return;
    }
    if (!Teams::write_object(m_folder + "/" + file, object)){
        throw std::runtime_error(("the file " + file + " cannot be written in " + m_folder).toStdString());
    }
}

QJsonObject PhoneBot::load_collection(){
    return read_json(QFileInfo(Teams::collection_file(QString(), package())).fileName());
}

void PhoneBot::save_collection(const QJsonObject& collection){
    write_json(QFileInfo(Teams::collection_file(QString(), package())).fileName(), collection);
}

QJsonObject PhoneBot::load_teams(){
    return read_json(QFileInfo(Teams::teams_file(QString(), package())).fileName());
}

void PhoneBot::make_teams(const QJsonObject& collection){
    if (m_pvpoke == nullptr || m_pvpoke->table().empty()){
        throw std::runtime_error("the teams cannot be made without PvPoke's data");
    }
    const std::vector<Collection::League> leagues = Collection::leagues_from(collection.value("leagues").toArray());
    const Collection::Ranks ranks = m_pvpoke->ranks(leagues);
    QJsonObject out = Collection::make_teams(collection, leagues, m_pvpoke->table(), ranks);
    out["ready"] = Collection::ready_teams(collection, leagues, m_pvpoke->table(), ranks);
    out["made"] = now_text();
    const QString game_of = collection.value("game").toString();
    out["game"] = game_of.isEmpty() ? package() : game_of;
    write_json(QFileInfo(Teams::teams_file(QString(), package())).fileName(), out);
}

const Collection::Table& PhoneBot::table(){
    if (m_pvpoke == nullptr){
        throw std::runtime_error("PvPoke's species are not there");
    }
    return m_pvpoke->table();
}

QJsonArray PhoneBot::formats(){
    return m_pvpoke == nullptr ? QJsonArray() : m_pvpoke->formats();
}

bool PhoneBot::write_battle_team(const QJsonObject& teams){
    const Start::Settings settings = battle_settings();
    const QString app = settings.app.isEmpty() ? QString(Teams::MAIN_PACKAGE) : settings.app;
    if (package() != app){
        return false;
    }
    QString league = settings.league.value_or(QString()).trimmed();
    if (league.isEmpty()){
        league = QString::fromUtf8(Start::BATTLE_LEAGUE);
    }
    league = league.left(40);
    const QJsonArray entries = Teams::battle_team_from_file(teams, league);
    if (entries.isEmpty()){
        return false;
    }
    const QByteArray data = QJsonDocument(entries).toJson(QJsonDocument::Indented);
    if (!write_file("battle_team.json", data)){
        throw std::runtime_error(("battle_team.json cannot be written in " + m_folder).toStdString());
    }
    QStringList names;
    for (const QJsonValue& e : entries){
        names.append(e.toObject().value("species").toString());
    }
    log("teams: the battle team is now " + names.join(", ") + " (" + league + ")");
    return true;
}

double PhoneBot::slot_time(double now, int hours, int minutes){
    //  time.mktime((year, month, day, hours, minutes, 0, 0, 0, -1)) of the day of `now`: hours and minutes that are too big or too small go to the
    //  next or the last day (in clock time, as mktime does).
    const QDate day = QDateTime::fromSecsSinceEpoch((qint64)std::floor(now), QTimeZone::systemTimeZone()).date();
    const long long total = (long long)hours * 60 + minutes;
    const long long days = total >= 0 ? total / 1440 : -((-total + 1439) / 1440);
    const long long rest = total - days * 1440;
    const QDateTime moment(day.addDays((qint64)days), QTime((int)(rest / 60), (int)(rest % 60)), QTimeZone::systemTimeZone());
    return (double)moment.toSecsSinceEpoch();
}

QString PhoneBot::local_text(double moment){
    return QDateTime::fromSecsSinceEpoch((qint64)std::floor(moment), QTimeZone::systemTimeZone()).toString("yyyy-MM-dd HH:mm");
}

std::vector<Events::Window> PhoneBot::event_windows(double now){
    if (m_events == nullptr || !setting("events", false)){
        return {};
    }
    return m_events->windows(now);
}

QStringList PhoneBot::event_notes(double now){
    if (m_events == nullptr || !setting("events", false)){
        return {};
    }
    return Events::today_notes(m_events->windows(now), now, m_events->zone());
}


double PhoneBot::throw_ball(std::optional<bool>& hit){
    m_memory.ball = m_map.enc.throws + 1;
    const double t = Throw::throw_ball(*this, m_memory);
    hit = m_memory.hit;
    return t;
}

QString PhoneBot::ball(){
    const QString chosen = setting_text("ball", "poke").toLower();
    return chosen == "great" || chosen == "ultra" ? chosen : QString("poke");
}

QStringList PhoneBot::berry_order(){
    const auto it = m_texts.find("berries");
    if (it == m_texts.end()){
        return {"pinap", "razz", "nanab"};              //  BERRY_ORDER of gamebot.py
    }
    QStringList out;
    for (const QString& one : it->second.split(',', Qt::SkipEmptyParts)){
        out << one.trimmed().toLower();
    }
    return out;
}

Point PhoneBot::to_real(double x, double y){
    const int width = m_phone.screen_width();
    const int height = m_phone.screen_height();
    if (width <= 0 || height <= 0){
        return Point{(int)std::nearbyint(x), (int)std::nearbyint(y)};
    }
    //  int(round(x * w / REF_W)) of spin_stop.to_real (round() goes to the even one at a half, as nearbyint does).
    return Point{(int)std::nearbyint(x * width / Loop::REF_W), (int)std::nearbyint(y * height / Loop::REF_H)};
}

double PhoneBot::gauss(double mu, double sigma){
    return std::normal_distribution<double>(mu, sigma)(m_random);
}

QString PhoneBot::setting_text(const QString& key, const QString& fallback){
    const auto text = m_texts.find(key);
    if (text != m_texts.end()){
        return text->second;
    }
    const auto on = m_switches.find(key);
    if (on != m_switches.end()){
        return on->second ? "True" : "False";               //  str() of a yes or no of Python
    }
    return fallback;
}

Throw::Later PhoneBot::screenshot_later(){
    //  (As std::async: the last one that holds this waits for the picture.)
    struct Shot{
        std::promise<cv::Mat> taken;
        std::shared_future<cv::Mat> picture = taken.get_future().share();
        PoolThread thread;                                  //  the last member: it uses the others
    };
    const std::shared_ptr<Shot> shot = std::make_shared<Shot>();
    shot->thread = PoolThread([this, raw = shot.get()]{
        try{
            raw->taken.set_value(m_phone.screenshot());
        }catch (...){
            raw->taken.set_exception(std::current_exception());
        }
    });
    return [shot]{ return shot->picture.get(); };
}

QString PhoneBot::send(const QStringList& args){
    //  The commands of the throw (see Throw::touch_line(), aim()): "input swipe x1 y1 x2 y2 ms", "input motionevent ACTION x y", or a
    //  shell line with motionevents.  The places are on the real screen already.
    QStringList words = args;
    if (!words.isEmpty() && words.front() == "adb"){
        words.pop_front();
    }
    if (!words.isEmpty() && words.front() == "shell"){
        words.pop_front();
    }
    const QString line = words.join(" ");
    QString error;
    static const QRegularExpression swipe_re("^input swipe (\\d+) (\\d+) (\\d+) (\\d+) (\\d+)$");
    const QRegularExpressionMatch swipe = swipe_re.match(line.trimmed());
    if (swipe.hasMatch()){
        if (!m_phone.agent().swipe(swipe.captured(1).toInt(), swipe.captured(2).toInt(), swipe.captured(3).toInt(), swipe.captured(4).toInt(),
                                   swipe.captured(5).toInt(), &error)){
            throw std::runtime_error("the swipe did not reach the phone: " + error.toStdString());
        }
        return QString();
    }
    static const QRegularExpression touch_re("motionevent (DOWN|MOVE|UP) (\\d+) (\\d+)");
    std::vector<MobileTouch> events;
    QRegularExpressionMatchIterator it = touch_re.globalMatch(line);
    while (it.hasNext()){
        const QRegularExpressionMatch m = it.next();
        events.push_back(MobileTouch{m.captured(1), m.captured(2).toInt(), m.captured(3).toInt()});
    }
    if (events.empty()){
        throw std::runtime_error("not a command that the agent can give the phone: " + line.toStdString());
    }
    QString out;
    if (!m_phone.agent().touch(events, out, &error)){
        throw std::runtime_error("the touch did not reach the phone: " + error.toStdString());
    }
    return out;
}

int PhoneBot::adb_start(const QStringList& argv, bool capture){
    (void)capture;
    std::lock_guard<std::mutex> lock(m_running_lock);
    const int handle = m_next_handle++;
    std::unique_ptr<Running> running = std::make_unique<Running>();
    Running* slot = running.get();
    slot->thread = PoolThread([this, argv, slot]{
        try{
            slot->out = send(argv);
        }catch (const std::exception& e){
            slot->error = QString::fromUtf8(e.what());
        }
    });
    m_running.emplace(handle, std::move(running));
    return handle;
}

QString PhoneBot::adb_communicate(int handle){
    std::unique_ptr<Running> running;
    {
        std::lock_guard<std::mutex> lock(m_running_lock);
        const auto it = m_running.find(handle);
        if (it == m_running.end()){
            return QString();
        }
        running = std::move(it->second);
        m_running.erase(it);
    }
    if (running->thread.joinable()){
        running->thread.join();
    }
    //  (an error of the agent is what the phone "wrote": the throw looks for the words of a phone that does not know touch events)
    return running->error.isEmpty() ? running->out : running->error;
}

void PhoneBot::adb_wait(int handle){
    adb_communicate(handle);
}

void PhoneBot::adb(const QStringList& args){
    send(args);
}

std::pair<double, double> PhoneBot::throw_params(double cx, double cy, double w, double h){
    const std::optional<std::pair<double, double>> p = m_phone.throw_params(cx, cy, w, h);
    return p.has_value() ? *p : std::make_pair(Throw::THROW_FALLBACK_DY, Throw::THROW_FALLBACK_MS);
}

void PhoneBot::save_cal(const Throw::Cal& cal){
    if (m_folder.isEmpty()){
        return;
    }
    QFile file(m_folder + "/gamebot_throw.json");
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
        log("throw: what was learned cannot be written to " + file.fileName());
        return;
    }
    file.write(QJsonDocument(Throw::cal_file(cal)).toJson(QJsonDocument::Indented));
}

std::pair<std::optional<double>, std::optional<double>> PhoneBot::read_heat(){
    //  read_heat() of gamebot.py: (the phone's battery, the processor of the Pi the Python bot ran on), nothing for what cannot be read.
    //  The phone is on this computer's USB: there is no such processor to read.
    std::optional<double> phone;
    QString error;
    if (!m_phone.agent().heat(phone, &error)){
        if (!m_told_heat){
            m_told_heat = true;
            log("the temperatures cannot be read through the agent (" + error + "): no pause for the heat until it can");
        }
        return {std::nullopt, std::nullopt};
    }
    return {phone, std::nullopt};
}

void PhoneBot::told_no_power(){
    if (!m_told_power){
        m_told_power = true;
        log("the agent cannot say whether the phone is awake or shows its lock screen (agent 0.2.5 and later can): the phone is taken as awake and unlocked");
    }
}

QString PhoneBot::power_state(){
    //  "mWakefulness=Awake" in S.adb("shell", "dumpsys", "power"): the agent looks for it, here it is said again for what asks.
    if (!m_phone.reads_power()){
        told_no_power();
        return "mWakefulness=Awake";
    }
    bool awake = false;
    QString error;
    if (!m_phone.agent().power_awake(awake, &error)){
        throw std::runtime_error(("the power of the phone could not be asked: " + error).toStdString());
    }
    return awake ? "mWakefulness=Awake" : "mWakefulness=Asleep";
}

cv::Mat PhoneBot::screenshot(){
    cv::Mat img = m_phone.screenshot();
    if (layout_active()){
        //  (the log of the new size, and whether the shape of the screen is supported, are the layout check's: _normalize() of spin_stop.py)
        Layout::screen_seen(m_layout, *this, m_phone.screen_width(), m_phone.screen_height());
    }
    return img;
}

std::optional<MobileDisplayFiles> PhoneBot::display_files(){
    MobileDisplayFiles files;
    QString error;
    if (!m_phone.agent().display_files(files, &error)){
        return std::nullopt;
    }
    return files;
}

QString PhoneBot::wm_size_text(){
    QString text;
    QString error;
    if (!m_phone.agent().display_wm(text, &error)){
        throw std::runtime_error(error.toStdString());
    }
    return text;
}

void PhoneBot::wm_size_set(const QString& size){
    QString error;
    if (!m_phone.agent().display_size(size, &error)){
        throw std::runtime_error(error.toStdString());
    }
    m_phone.screen_changed();
}

void PhoneBot::wm_size_reset(){
    QString error;
    if (!m_phone.agent().display_reset(&error)){
        throw std::runtime_error(error.toStdString());
    }
    m_phone.screen_changed();
}

std::optional<QString> PhoneBot::record_text(){
    const std::optional<MobileDisplayFiles> files = display_files();
    return files.has_value() ? files->record : std::nullopt;
}

QString PhoneBot::record_write(const QJsonObject& record){
    QString error;
    if (m_phone.agent().display_record(record, &error)){
        return QString();
    }
    return error.isEmpty() ? QString("the agent refused it") : error;
}

void PhoneBot::record_forget(){
    QString error;
    m_phone.agent().display_forget(&error);
}

bool PhoneBot::file_exists(const QString& which){
    const std::optional<MobileDisplayFiles> files = display_files();
    if (!files.has_value()){
        return false;
    }
    if (which == "allow"){
        return files->allow;
    }
    if (which == "no_adapt"){
        return files->no_adapt;
    }
    return which == "record" && files->record.has_value();
}

QString PhoneBot::file_path(const QString& which){
    //  (the places of the Python bot, when the agent cannot say)
    const std::optional<MobileDisplayFiles> files = display_files();
    if (which == "allow"){
        return files.has_value() && !files->allow_path.isEmpty() ? files->allow_path : QString("~/gamebot_allow_unsupported");
    }
    if (which == "no_adapt"){
        return files.has_value() && !files->no_adapt_path.isEmpty() ? files->no_adapt_path : QString("~/gamebot_no_display_change");
    }
    return files.has_value() && !files->record_path.isEmpty() ? files->record_path : QString("~/gamebot_wm_override.json");
}

std::optional<Layout::ScreenRead> PhoneBot::read_screen(bool){
    //  detect_screen() of spin_stop.py looks at every display of the phone with `screencap` and wakes the phone up when all are black.  The agent plays on
    //  one display (its option --display) and says its size, which does not depend on whether the screen is lit: nothing to wake up here.
    MobileInfo info;
    QString error;
    if (!m_phone.agent().info(info, &error) || info.width <= 0 || info.height <= 0){
        return std::nullopt;
    }
    return Layout::ScreenRead{info.width, info.height, info.model};
}

void PhoneBot::layout_start(){
    if (!layout_active()){
        log("the agent cannot change the display size or read the switch files (agent 0.2.6 and later can): the shape of the screen is not checked");
        return;
    }
    try{
        if (Layout::detect_screen(m_layout, *this, true)){
            const Layout::Screen& screen = m_layout.screen;
            log(QString("screen check: %1; using the display %2x%3").arg(screen.model.isEmpty() ? QString("unknown phone") : screen.model).arg(screen.w).arg(screen.h));
            if (!screen.note.isEmpty()){
                log("screen check: " + screen.note);
            }
        }else{
            log("screen check: no display can be captured (is the phone connected, and is USB debugging on?)");
        }
        Layout::layout_init(m_layout, *this);
    }catch (const Flow::Interrupted&){
        throw;
    }catch (const std::exception& e){
        log(QString("screen check failed: ") + QString::fromUtf8(e.what()));
    }
}

void PhoneBot::layout_end(){
    if (!layout_active()){
        return;
    }
    try{
        Layout::restore_display(m_layout, *this);
    }catch (...){
        //  (it is the end of the run: whatever was not put back can be with `adb shell wm size reset`, and the log said so)
    }
}

bool PhoneBot::keyguard_showing(){
    if (!m_phone.reads_power()){
        told_no_power();
        return false;
    }
    bool locked = false;
    QString error;
    if (!m_phone.agent().power_locked(locked, &error)){
        throw std::runtime_error(("the lock screen of the phone could not be asked: " + error).toStdString());
    }
    return locked;
}

Front what_is_in_front(const QStringList& focus, const QStringList& app, const QString& package){
    const auto any = [](const QStringList& windows, std::initializer_list<const char*> words){
        for (const QString& window : windows){
            for (const char* word : words){
                if (window.contains(QLatin1String(word), Qt::CaseInsensitive)){
                    return true;
                }
            }
        }
        return false;
    };
    const auto the_game = [&](const QStringList& windows){
        for (const QString& window : windows){
            if ((!package.isEmpty() && window.contains(package)) || window.contains("com.nianticlabs.pokemongo")){
                return true;
            }
        }
        return false;
    };
    if (any(focus, {"Application Not Responding", "Application Error"})){
        return the_game(focus) ? Front::BROKEN : Front::OTHER;
    }
    if (focus.contains("NotificationShade") || focus.contains("StatusBar")){
        return Front::SHADE;
    }
    if (the_game(focus) || the_game(app)){
        return Front::GAME;
    }
    //  (Without the name of an app, as "PopupWindow:1a2b", nothing is known.)
    QStringList windows;
    for (const QString& window : focus + app){
        if (window.contains('/')){
            windows.append(window);
        }
    }
    if (windows.isEmpty()){
        return Front::UNKNOWN;
    }
    //  (Not the app of the dialer itself: somebody who left that open is not calling.)
    if (any(windows, {"incallui", "InCall", "voip"})){
        return Front::CALL;
    }
    //  (Only the name of the app: many an app has a "LauncherActivity".)
    for (QString& window : windows){
        window = window.section('/', 0, 0);
    }
    return any(windows, {"launcher", "com.miui.home"}) ? Front::HOME : Front::OTHER;
}

bool PhoneBot::front(Front& now, QString& name){
    QStringList focus;
    QStringList app;
    if (!m_phone.agent().power_front(focus, app)){
        return false;
    }
    const QStringList windows = focus + app;
    name = windows.isEmpty() ? QString() : windows.front().section('/', 0, 0);
    now = what_is_in_front(focus, app, package());
    return true;
}

namespace{
//  Does something when it goes, however that is.
class AtEnd{
public:
    explicit AtEnd(std::function<void()> end) : m_end(std::move(end)){}
    AtEnd(const AtEnd&) = delete;
    AtEnd& operator=(const AtEnd&) = delete;
    ~AtEnd(){ m_end(); }
private:
    std::function<void()> m_end;
};
}

void PhoneBot::hold(bool on, double played){
    if (on && m_holding++ == 0){
        m_held_from = monotonic();
    }
    m_held -= played;
    if (!on && --m_holding == 0){
        m_held += monotonic() - m_held_from;
    }
}

double PhoneBot::play_clock(){
    return (m_holding > 0 ? m_held_from : monotonic()) - m_held;
}

void PhoneBot::tell_person(const QString& title, const QString& what){
    if (m_person_report){
        m_person_report(title, what);
    }else{
        log(title + ". " + what);
    }
}

void PhoneBot::watch_front(bool on, bool game_up){
    if (on){
        m_phone.set_front_watch([this](bool unknown){ look_front(unknown); }, game_up, m_waits.every, m_waits.sometimes);
    }else{
        m_phone.set_front_watch({});
    }
}

void PhoneBot::look_front(bool unknown){
    //  Before this the bot pressed BACK and the close buttons that it thought to see in whatever stood on the screen: a call, the settings, a question
    //  of Android.
    QString name;
    Front now = Front::UNKNOWN;
    //  (a phone that does not answer is told by what comes next)
    if (!m_phone.reads_power() || !front(now, name) || now == Front::GAME || now == Front::UNKNOWN){
        return;
    }
    const QString first = name;
    log("Pokémon GO is not in front of the phone: " + first);
    QString anew;
    {
        const double start = monotonic();
        double aside = 0;
        hold(true);
        const AtEnd released([&]{
            const double other = std::max(0.0, monotonic() - start - aside);
            const double not_played = std::min(other, std::max(0.0, m_waits.not_played - m_app_held));
            m_app_held += not_played;
            hold(false, other - not_played);
        });
        anew = wait_for_game(now, name, aside);
    }
    if (!anew.isEmpty()){
        log(anew + " - starting Pokémon GO again");
        restart_game();
    }
    log("Pokémon GO is in front again");
    if (unknown || !anew.isEmpty()){
        //  The caller has a picture of something else, or was in the middle of a game that is closed now: the step starts anew.
        throw std::runtime_error(("Pokémon GO was not in front (" + first + "): looking again").toStdString());
    }
}

void PhoneBot::look_later(){
    sleep(m_waits.look);
    note_run_progress();                                //  (waiting on purpose is not stuck)
}

QString PhoneBot::wait_for_game(Front now, QString name, double& aside){
    const double start = monotonic();
    int backs = 0;
    int woken = 0;
    bool home = false;
    bool brought_back = false;
    bool told_call = false;
    const auto look_again = [&]{
        //  No answer is no news: a hiccup of the phone in the middle of a call does not mean that the game is back.  (A phone that stays away ends the
        //  sleep.)
        int says_nothing = 0;
        while (true){
            Front next = Front::UNKNOWN;
            QString who;
            if (front(next, who) && (next != Front::UNKNOWN || ++says_nothing >= 3)){
                now = next;
                name = who;
                return;
            }
            look_later();
        }
    };
    while (now != Front::GAME && now != Front::UNKNOWN){
        const double looked = monotonic();
        const double passed = looked - start - aside;
        bool as_long_as_it_takes = false;               //  a call and a lock screen
        if (now == Front::BROKEN){
            return "Android says that Pokémon GO does not answer or stopped";
        }
        if (now == Front::HOME && home){
            return "the home screen is in front";
        }
        home = now == Front::HOME;
        if (now == Front::SHADE && woken < 3 && wake("")){
            woken++;
        }else if (now == Front::SHADE && locked_now()){
            unlock();
            as_long_as_it_takes = true;
        }else if (now == Front::SHADE && backs < 2){
            backs++;
            back();
            sleep(1);
        }else if (now == Front::CALL){
            if (aside >= m_waits.start_again && !told_call){
                told_call = true;
                tell_person("There is a call on the phone", name + " is on the screen. The run waits until the call is over, and goes on by itself.");
            }
            look_later();
            as_long_as_it_takes = true;
        }else if (passed >= m_waits.start_again){
            return "another app has been in front for too long";
        }else{
            if (passed >= m_waits.bring_back && !brought_back){
                brought_back = true;
                log("putting Pokémon GO in front again");
                start_game();
            }else if (brought_back && (name != m_app_told || looked - m_app_told_at >= 3600)){
                //  (once in an hour for an app that comes back after every start of the game)
                m_app_told = name;
                m_app_told_at = looked;
                tell_person("Another app is in front of Pokémon GO", "Look at the phone: " + name + " is on the screen. The bot touches nothing there, and goes on when Pokémon GO is in front.");
            }
            look_later();
        }
        look_again();
        if (as_long_as_it_takes){
            aside += monotonic() - looked;
        }
    }
    return QString();
}

bool PhoneBot::wake(const QString& why){
    if (power_state().contains("mWakefulness=Awake")){
        return false;
    }
    log("the phone is asleep - waking it up" + why);
    key_wakeup();
    sleep(2);
    return true;
}

void PhoneBot::wake_for_start(){
    //  (Only the steps looked at this, after the game had started: a run at 08:00 started the game behind a dark screen, waited
    //  minutes for a map that it could not see, and started it again.)
    for (int attempt = 1; attempt <= 3; attempt++){     //  (one question that fails must not start the game behind a lock screen)
        try{
            wake(" before the game starts");
            unlock();
            return;
        }catch (const Flow::Interrupted&){
            throw;
        }catch (const std::exception& e){
            log(QString("the phone could not be woken before the start: ") + QString::fromUtf8(e.what()));
        }
        sleep(1);
    }
}

bool PhoneBot::locked_now(){
    //  (A phone that says "locked" with an app in front does not stand on its lock screen: the words of `dumpsys window` differ per phone, and a
    //  wrong one must not hold up a run that can play.)
    if (!keyguard_showing()){
        return false;
    }
    QStringList focus;
    QStringList app;
    if (!m_phone.agent().power_front(focus, app)){
        return true;
    }
    return focus.filter("/").isEmpty();
}

void PhoneBot::unlock(){
    if (!locked_now()){
        m_locked_told = false;
        return;
    }
    hold(true);
    const AtEnd released([this]{ hold(false); });
    //  (No answer is no news: the lock screen is still there.  A phone that stays away ends the sleep.)
    const auto answer = [this](const std::function<bool()>& ask, bool without){
        try{
            return ask();
        }catch (const Flow::Interrupted&){
            throw;
        }catch (const std::exception& e){
            log(QString::fromUtf8(e.what()));
            return without;
        }
    };
    int tries = 0;
    double tried = 0;
    do{
        const bool quick = tries < 3;                   //  (a swipe can miss on a phone that is just awake)
        if (quick || monotonic() - tried >= m_waits.unlock_again){
            const bool again = tries++ > 0;
            const auto take_away = [&]{
                if (again){
                    wake("");
                }
                return Lock::unlock(*this);
            };
            if (answer(take_away, false)){
                break;
            }
            tried = monotonic();
            if (quick){
                continue;
            }
        }
        if (!m_locked_told){
            m_locked_told = true;
            tell_person("The phone is locked", "Unlock the phone by hand: it asks for a PIN, a pattern or a finger. The run waits and goes on by itself.");
        }
        look_later();
    }while (answer([this]{ return locked_now(); }, true));
    m_locked_told = false;
    log("the phone is unlocked: the run goes on");
}

void PhoneBot::dismiss_keyguard(){
    QString error;
    if (!m_phone.agent().unlock(&error)){
        throw std::runtime_error(("the lock screen of the phone could not be taken away: " + error).toStdString());
    }
}

cv::Mat PhoneBot::quick_screenshot_grab(const std::function<void()>& on_grab){
    //  spin_stop.quick_screenshot(): a picture of the live video (a tenth of a second) when it runs, else a screenshot.  For looking
    //  at the map, the ring and the ball; text that has to be read sharply wants screenshot().
    cv::Mat img;
    std::optional<std::pair<cv::Mat, double>> live;
    try{
        live = m_phone.live_picture();
    }catch (const Flow::Interrupted&){
        throw;
    }catch (const std::exception& e){
        log(QString("live video picture failed: ") + QString::fromUtf8(e.what()));
    }
    if (live.has_value()){
        img = live->first;
        m_quick_live = true;
        m_quick_t = live->second;
    }else{
        m_quick_live = false;
        m_quick_t = monotonic();
        img = screenshot();                             //  (also the layout check hears of a new size of the screen)
    }
    if (on_grab){
        try{
            on_grab();
        }catch (const Flow::Interrupted&){
            throw;
        }catch (const std::exception& e){
            log(QString("action after the screenshot failed: ") + QString::fromUtf8(e.what()));
        }
    }
    return img;
}

bool PhoneBot::revive_fainted(){
    if (!revives_party()){
        m_fainted.forget(package());
        return false;
    }
    const std::vector<int> cps = m_fainted.next(package());
    if (cps.empty()){
        return false;
    }
    const Phone::AgentHost::AsItSays names(m_phone);        //  (what is used up goes by what the game says, not by a repair)
    const Revive::Result res = counted(Parts::REVIVES, PartCounts::Kind::NORMAL, [&]{ return Revive::give(*this, m_bag, cps); },
        [&](const Revive::Result& now, const QStringList& lines){
            return Parts::revive_result((int)now.given.size(), now.missed(), lines);
        });
    revived(res);
    return true;
}
void PhoneBot::revived(const Revive::Result& res){
    //  Who has all its HP again can be chosen against Team GO Rocket again.  (One with the ordinary Revive has too little HP for that.)
    for (int cp : res.whole()){
        std::erase_if(m_left_out[package()].mons, [cp](const std::pair<QString, int>& mon){ return mon.second == cp; });
    }
    m_fainted.done(package(), res);
}
double PhoneBot::do_map(const cv::Mat& img){
    m_in_fight = {0, 0, 0};                                 //  (the next fight is another one, and its party can be too)
    m_lost_told = false;
    if (revive_fainted()){
        return 1;
    }
    if (m_usual_th.has_value()){
        m_eyes.th = m_phone.repaired_thresholds(*m_usual_th);
    }
    return Map::do_map(*this, m_map, m_eyes, img);
}
double PhoneBot::do_pokestop(const cv::Mat& img){
    const int before = m_stops;
    return counted(Parts::SPIN, PartCounts::Kind::LUCK, [&]{ return Map::do_pokestop(*this, m_map, img); },
        [&](double, const QStringList& lines){ return Parts::spin_result(m_stops > before, lines); });
}
double PhoneBot::do_encounter(const cv::Mat& img){
    if (m_map.catching && wanted("catch")){
        if (m_map.enc.start == 0){                      //  (another Pokémon: what was left of the last one is not its time)
            m_encounter_s = 0;
        }
        m_encounter_from = monotonic();
        const auto look_ended = [&]{
            m_encounter_s += monotonic() - *m_encounter_from;
            m_encounter_from.reset();
        };
        try{
            const double wait = Catch::do_encounter(*this, m_map, img);
            look_ended();
            return wait;
        }catch (...){
            look_ended();
            throw;
        }
    }
    //  Not catching (only spinning, or the storage is full): the catch screen opened anyway (a Pokémon came up by itself, or was tapped
    //  by the person).
    log("catch screen, but catching is off - running away");
    tap(Catch::RUN_BTN.x, Catch::RUN_BTN.y);
    Map::reset_encounter(*this, m_map);
    return 3;
}

void PhoneBot::resume_catch_later(double seconds){
    m_catch_at = wall() + seconds;
}


namespace{
void run_steps(PhoneBot& bot, const std::function<void()>& beat){
    const bool daily = bot.wanted("daily_cycle");
    bot.watch_front(true, !daily);                      //  (the daily run starts the game itself)
    const AtEnd watched([&bot]{ bot.watch_front(false); });
    bot.layout_start();
    //  A display size that this run changed is put back when it ends, however it ends (atexit of gamebot.layout_init()).
    class PutBack{
    public:
        explicit PutBack(PhoneBot& owner) : m_bot(owner){}
        PutBack(const PutBack&) = delete;
        PutBack& operator=(const PutBack&) = delete;
        ~PutBack(){ m_bot.layout_end(); }
    private:
        PhoneBot& m_bot;
    } put_back(bot);
    //  A step that takes long is told, with where its time went (the phone, the text, the models, the touches, the waits).
    const double SLOW_STEP = 5.0;
    while (!bot.stop()){
        double wait = 0.0;
        (void)bot.take_timing();
        const auto step_start = std::chrono::steady_clock::now();
        try{
            if (!bot.screen_ok()){
                //  A screen shape that the bot cannot play on: do not tap (main() of gamebot.py).  The display is adapted when that is possible, and
                //  the bot waits for a screen that can be played on (a foldable may be unfolded) when it is not.
                if (bot.layout_adapt("the screen has another shape than the canvas")){
                    continue;
                }
                bot.wait_unsupported();
                continue;
            }
            if (daily){
                wait = Daily::daily_cycle(bot, bot.daily_state());
                //  Waiting for the next daily run (tomorrow 08:00, an event) is on purpose, not stuck: without this the stuck watch sent
                //  "Stuck? No progress for 30:00" to Discord 25 min after each run ended (build 0.3.12.4, 16 December).
                if (bot.daily_state().waiting.has_value()){
                    note_run_progress();
                    bot.phone().needed(false);          //  (PhoneBot::watchdog() says so when a game is played again)
                }
            }else{
                bot.timers();
                wait = Step::step(bot, bot.map_state(), bot.step_state());
            }
        }catch (const Flow::Interrupted&){
            throw;
        }catch (const std::exception& e){
            if (bot.stop()){
                break;
            }
            const QString what = QString::fromUtf8(e.what());
            bot.log("error: " + what);
            wait = STEP_ERROR_WAIT;
        }
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - step_start).count();
        if (took >= SLOW_STEP){
            const QString spent = bot.take_timing();
            bot.log(QString("slow step: %1 s%2, then a pause of %3 s").arg(took, 0, 'f', 1)
                .arg(spent.isEmpty() ? QString() : " (" + spent + ")")
                .arg(wait, 0, 'f', 1));
        }
        if (beat){
            beat();
        }
        bot.sleep(wait);
    }
    throw Flow::Interrupted();
}
}

void run(PhoneBot& bot, const std::function<void()>& beat, double phone_gone_after){
    class GiveUp{
    public:
        GiveUp(Phone::AgentHost& phone, double seconds) : m_phone(phone){
            m_phone.needed(true);
            m_phone.give_up_after(seconds);
        }
        GiveUp(const GiveUp&) = delete;
        GiveUp& operator=(const GiveUp&) = delete;
        ~GiveUp(){ m_phone.give_up_after(-1); }
    private:
        Phone::AgentHost& m_phone;
    } give_up(bot.phone(), phone_gone_after);
    try{
        run_steps(bot, beat);
    }catch (const Flow::Interrupted&){
        //  A phone that is gone ends every wait of the bot as Stop does: here it is told apart from the person who stops.
        if (const std::optional<QString> gone = bot.phone().gone()){
            throw PhoneGone(gone->toStdString());
        }
        throw;
    }
}


}
}
}
}
