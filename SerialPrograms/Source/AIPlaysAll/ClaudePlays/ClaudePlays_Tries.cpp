/*  AIPlaysAll AI Plays: what was tried and changed nothing
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <utility>
#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "ClaudePlays_Tries.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace{

//  The screens that are remembered after they were left.
const size_t MAX_PLACES = 20;
//  The actions that are named to the AI. The others are counted.
const size_t MAX_NAMED = 8;

}


std::string action_words(const PlayCall& call){
    QJsonObject input =
        QJsonDocument::fromJson(QByteArray(call.input.data(), (qsizetype)call.input.size())).object();
    input.remove(QLatin1String("look"));
    input.remove(QLatin1String("read"));
    if (input.isEmpty()){
        return call.name;
    }
    //  (Longer than a press of 20 buttons. The list for the AI cuts them.)
    return call.name + " " + one_line(QJsonDocument(input).toJson(QJsonDocument::Compact).toStdString(), 400);
}


int Tries::Place::all() const{
    int count = 0;
    for (const Try& item : tries){
        count += item.count;
    }
    return count;
}

std::string Tries::Place::list() const{
    const size_t named = std::min(tries.size(), MAX_NAMED);
    std::string text;
    //  The last one first.
    for (size_t index = 0; index < named; index++){
        const Try& item = tries[tries.size() - 1 - index];
        text += (text.empty() ? "" : ", ") + one_line(item.words, 120) +
            (item.count == 1 ? "" : " (" + std::to_string(item.count) + " times)");
    }
    if (tries.size() > named){
        const size_t others = tries.size() - named;
        text += " and " + std::to_string(others) + (others == 1 ? " other" : " others");
    }
    return text;
}

void Tries::leave(){
    if (!m_here.tries.empty()){
        m_left.push_back(std::move(m_here));
        if (m_left.size() > MAX_PLACES){
            m_left.pop_front();
        }
    }
    m_here = Place();
}

void Tries::take_back(){
    std::vector<Try>& tries = m_here.tries;
    for (const Unsure& last : m_unsure){
        const auto known = std::find_if(tries.begin(), tries.end(), [&](const Try& item){ return item.words == last.words; });
        if (known == tries.end()){
            continue;
        }
        m_here.in_a_row = std::max(0, m_here.in_a_row - 1);
        if (--known->count == 0){
            tries.erase(known);
        }
    }
    m_unsure.clear();
}

void Tries::settle(Time now){
    m_unsure.erase(
        std::remove_if(m_unsure.begin(), m_unsure.end(), [&](const Unsure& last){ return now >= last.at + COMES_LATE; }),
        m_unsure.end()
    );
}

void Tries::go_to(const ScreenSight& screen){
    if (!screen.valid() || same_sight(m_here.screen, screen)){
        return;
    }
    //  Something changed since the last call. It may be what the last action
    //  did, later than it was looked for.
    take_back();
    leave();
    m_here.screen = screen;
    for (auto iter = m_left.begin(); iter != m_left.end(); ++iter){
        if (same_sight(iter->screen, screen)){
            m_here = std::move(*iter);
            m_left.erase(iter);
            return;
        }
    }
}

std::string Tries::judge(const ScreenSight& screen, Time now){
    const std::vector<std::string> done = std::move(m_done);
    m_done.clear();
    if (done.size() != 1 || !m_seen.valid() || !screen.valid() || thumb_is_black(screen.thumb)){
        return "";
    }
    go_to(m_seen);
    const std::string told = after(done[0], same_sight(m_seen, screen), m_done_at);
    //  (Seen long enough after it, it is sure at once.)
    settle(now);
    return told;
}

std::string Tries::before(const ScreenSight& screen, bool acts, Time now){
    std::string told;
    if (!m_done.empty()){
        if (now >= m_done_at + TOUCH_SHOWS){
            told = judge(screen, now);
        }else if (acts){
            //  Two actions, and one picture after them.
            m_done.clear();
        }else{
            return "";
        }
    }
    go_to(screen);
    //  (Not at a look: until the next action, a change is that of the last.)
    if (acts && screen.valid()){
        settle(now);
    }
    return told;
}

std::string Tries::seen(const ScreenSight& screen, Time now){
    std::string told;
    if (!m_done.empty()){
        if (now < m_done_at + TOUCH_SHOWS){
            //  The next picture tells, against the one before the touch.
            return "";
        }
        told = judge(screen, now);
    }
    m_seen = screen;
    return told;
}

void Tries::done(const std::string& words, Time now){
    m_done.push_back(words);
    m_done_at = now;
}

Tries::Time Tries::shows_at() const{
    return m_done.empty() ? Time::min() : m_done_at + TOUCH_SHOWS;
}

void Tries::not_seen(){
    m_done.clear();
    take_back();
    m_seen = ScreenSight();
}

std::string Tries::after(const std::string& words, bool nothing, Time now){
    if (!m_here.screen.valid()){
        return "";
    }
    if (nothing){
        settle(now);
    }else{
        //  This action did something, or one before it that was slow.
        take_back();
    }
    std::vector<Try>& tries = m_here.tries;
    const auto known = std::find_if(tries.begin(), tries.end(), [&](const Try& item){ return item.words == words; });

    if (!nothing){
        //  It works here (now): what came of it before no longer counts.
        if (known != tries.end()){
            tries.erase(known);
        }
        m_here.in_a_row = 0;
        return "";
    }

    Try item;
    item.words = words;
    if (known != tries.end()){
        item = std::move(*known);
        tries.erase(known);
    }
    item.count++;
    const int same = item.count;
    tries.push_back(std::move(item));
    m_here.in_a_row++;
    m_unsure.push_back(Unsure{words, now});

    if (same != SAME_ACTION && m_here.in_a_row % IN_A_ROW != 0){
        return "";
    }
    const int all = m_here.all();
    std::string text =
        "\nThe program: " + std::to_string(all) + " actions left this screen as it was, as far as it can tell: " +
        m_here.list() + ". If they were meant to change something, do not go on like that: look at the whole screen, "
        "find out what the game waits for, and try something that is not in this list.";
    if (m_here.in_a_row >= NOTHING_WORKS && tries.size() >= 3){
        text += " If no button does anything, the game may not get them: say so and call done.";
    }
    return text;
}

std::string Tries::here(const ScreenSight& screen) const{
    if (same_sight(m_here.screen, screen)){
        return m_here.list();
    }
    for (const Place& place : m_left){
        if (same_sight(place.screen, screen)){
            return place.list();
        }
    }
    return "";
}


}
}
}
