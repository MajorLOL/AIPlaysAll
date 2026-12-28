/*  AIPlaysAll Pokemon Showdown: the player of one battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <initializer_list>
#include <random>
#include <stdexcept>
#include <thread>
#include <utility>
#include "Showdown_Dex.h"
#include "Showdown_Search.h"
#include "Showdown_Tracker.h"
#include "Showdown_Player.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


namespace{

//  What the id of a format says: "gen9ou"
struct Format{
    int table = 0;              //  Of the Dex
    bool random_teams = false;  //  Those of the random battles
    bool own_team = false;
    std::string why_not;
};

bool is_one_of(const std::string& text, std::initializer_list<const char*> list){
    return std::any_of(list.begin(), list.end(), [&](const char* one){ return text == one; });
}
bool has_one_of(const std::string& text, std::initializer_list<const char*> list){
    return std::any_of(list.begin(), list.end(), [&](const char* one){ return text.find(one) != std::string::npos; });
}

Format read_format(const std::string& name){
    Format out;
    const std::string id = to_showdown_id(name);
    const auto cannot = [&](const std::string& why){
        out.why_not = "The AI cannot play the format \"" + id + "\": " + why + ".";
        return out;
    };
    if (id.size() < 5 || id.compare(0, 3, "gen") != 0 || id[3] < '1' || id[3] > '9'){
        return cannot("a format starts with its generation, such as \"[Gen 9] Random Battle\"");
    }
    out.table = id[3] - '0';
    std::string rest = id.substr(4);
    static const std::string CHAMPIONS = "champions";
    if (out.table == 9 && rest.compare(0, CHAMPIONS.size(), CHAMPIONS) == 0){
        out.table = Dex::CHAMPIONS;
        rest = rest.substr(CHAMPIONS.size());
    }

    if (is_one_of(rest, {"randombattle", "unratedrandombattle", "randombattleblitz", "monotyperandombattle"})){
        out.random_teams = true;
        return out;
    }
    if (rest == "battlefactory" && out.table >= 6 && out.table <= 9){
        return out;
    }
    if (is_one_of(rest, {
        "ou", "ubers", "ubersuu", "uu", "uubl", "ru", "nu", "pu", "zu", "lc", "lcuu", "nfe", "monotype", "anythinggoes",
    })){
        out.own_team = true;
        return out;
    }
    if (has_one_of(rest, {"doubles", "vgc", "triples", "multi", "freeforall", "2v2", "battlespotspecial"})){
        return cannot("it only knows battles with one Pokemon a side at a time");
    }
    if (has_one_of(rest, {"1v1", "bss", "battlestadium", "battlespot", "gbusingles", "stadium"})){
        return cannot("it does not know battles in which only a part of the team comes along");
    }
    return cannot("it only knows the random battles and the usual tiers (OU, Ubers, UU and so on)");
}


bool is_switch(uint8_t code){
    return code >= SWITCH_1 && code < SWITCH_1 + 6;
}

size_t threads_of(const PlayerSettings& settings){
    if (settings.threads > 0){
        return std::min<size_t>(settings.threads, 128);
    }
    return std::max<size_t>(1, std::thread::hardware_concurrency() / 2);
}

}



struct BattlePlayer::Data{
    const PlayerSettings settings;
    const std::function<void(const std::string&)> log;
    const Format format;
    Tracker tracker;
    Random random;
    //  What the server did not take, for which request.
    int refused_for = -1;
    std::vector<std::string> refused;
    BattleResult result;

    Data(Format p_format, PlayerSettings p_settings, std::function<void(const std::string&)> p_log)
        : settings(p_settings)
        , log(std::move(p_log))
        , format(std::move(p_format))
        , tracker(Dex::get(format.table), format.random_teams)
        , random(((uint64_t)std::random_device()() << 32) | std::random_device()())
    {}

    void say(const std::string& text) const{
        if (log) log(text);
    }

    std::vector<Choosable> open_options() const{
        std::vector<Choosable> out = tracker.options();
        if (refused_for == tracker.request_id()){
            std::erase_if(out, [&](const Choosable& one){
                return std::find(refused.begin(), refused.end(), one.choice) != refused.end();
            });
        }
        return out;
    }

    size_t worlds_wanted(size_t threads) const{
        const double wanted = settings.seconds * (double)threads * WORLDS_A_SECOND;
        return std::max(threads, (size_t)std::clamp(wanted, (double)FEWEST_WORLDS, (double)MOST_WORLDS));
    }

    SearchSettings search_settings(double seconds, size_t threads){
        SearchSettings out;
        out.seconds = seconds;
        out.threads = threads;
        out.seed = random.next() >> 16;
        return out;
    }

    //  Who goes first: a battle of its own for each, against everybody that the other could start with.
    void choose_lead(Decision& decision, const std::vector<Choosable>& options, const std::atomic<bool>* stop){
        const int me = tracker.me();
        const size_t threads = threads_of(settings);
        std::unique_ptr<Worlds> worlds = tracker.worlds(std::max<size_t>(LEAD_WORLDS, threads), random);
        const double seconds = settings.seconds / (double)std::max<size_t>(1, options.size());
        std::vector<int> foes;
        for (size_t c = 0; c < worlds->states.size(); c++){
            foes.push_back((int)(c % 6));
        }
        for (const Choosable& option : options){
            std::vector<State> states;
            for (size_t c = 0; c < worlds->states.size(); c++){
                State state = worlds->states[c];
                Battle battle(tracker.dex(), random);
                int foe = foes[c];
                while (foe > 0 && state.sides[1 - me].team[foe].build == nullptr) foe--;
                for (int side = 0; side < 2; side++){
                    battle.put_in(state, side, side == me ? option.code - SWITCH_1 : foe);
                }
                battle.start(state);
                states.push_back(state);
            }
            const SearchResult found = search(tracker.dex(), states, me, {}, search_settings(seconds, threads), stop);
            double chance = 0;
            for (const Tried& one : found.tried){
                chance += one.share * one.worth;
            }
            decision.looked_at += found.iterations;
            decision.options.push_back({option.choice, option.text, 0, chance});
        }
        std::stable_sort(decision.options.begin(), decision.options.end(), [](const Option& a, const Option& b){
            return a.win_chance > b.win_chance;
        });
        for (Option& option : decision.options){
            option.share = 1.0 / (double)decision.options.size();
        }
    }

    //  Revival Blessing: who does the most good with half of its HP.
    void choose_revived(Decision& decision, const std::vector<Choosable>& options){
        const int me = tracker.me();
        const std::unique_ptr<Worlds> worlds = tracker.worlds(FEWEST_WORLDS, random);
        for (const Choosable& option : options){
            double chance = 0;
            for (State state : worlds->states){
                Battle battle(tracker.dex(), random);
                Mon& mon = state.sides[me].team[option.code - SWITCH_1];
                if (mon.build == nullptr){
                    continue;
                }
                mon.hp = (uint16_t)std::max(1, mon.build->max_hp / 2);
                mon.status = Status::NONE;
                const double worth = Judge(battle, state).worth(battle, state);
                chance += (me == 0 ? worth : 1 - worth) / (double)worlds->states.size();
            }
            decision.options.push_back({option.choice, option.text, 0, chance});
        }
        std::stable_sort(decision.options.begin(), decision.options.end(), [](const Option& a, const Option& b){
            return a.win_chance > b.win_chance;
        });
        for (Option& option : decision.options){
            option.share = 1.0 / (double)decision.options.size();
        }
    }

    //  Shadow Tag and such, when the opponent has that in every guess: the server would refuse to switch.
    bool is_trapped(Worlds& worlds){
        return std::all_of(worlds.states.begin(), worlds.states.end(), [&](State& state){
            uint8_t list[MAX_CHOICES];
            const size_t count = Battle(tracker.dex(), random).choices(state, tracker.me(), list);
            return std::none_of(list, list + count, is_switch);
        });
    }

    void choose(Decision& decision, std::vector<Choosable> options, const std::atomic<bool>* stop){
        const size_t threads = threads_of(settings);
        const std::unique_ptr<Worlds> worlds = tracker.worlds(worlds_wanted(threads), random);
        if (tracker.maybe_trapped() && is_trapped(*worlds)){
            std::vector<Choosable> left = options;
            std::erase_if(left, [](const Choosable& one){ return is_switch(one.code); });
            if (!left.empty()) options = std::move(left);
        }
        std::vector<uint8_t> codes;
        for (const Choosable& option : options){
            codes.push_back(option.code);
        }
        //  Nothing to choose: only to say how it stands.
        const double seconds = options.size() == 1 ? std::min(0.1, settings.seconds) : settings.seconds;
        const SearchResult found = search(tracker.dex(), worlds->states, tracker.me(), codes, search_settings(seconds, threads), stop);
        decision.looked_at = found.iterations;
        for (const Tried& tried : found.tried){
            for (const Choosable& option : options){
                if (option.code == tried.choice){
                    decision.options.push_back({option.choice, option.text, tried.share, tried.worth});
                    break;
                }
            }
        }
        for (const Choosable& option : options){
            if (std::none_of(decision.options.begin(), decision.options.end(), [&](const Option& one){ return one.choice == option.choice; })){
                decision.options.push_back({option.choice, option.text, 0, 0});
            }
        }
    }

    //  How many teams of the opponent it plays against in its head. Many teams looked at for a
    //  short time did as well against itself as few for a long time, and three did worse.
    static constexpr double WORLDS_A_SECOND = 8;        //  And a thread.
    static constexpr size_t FEWEST_WORLDS = 16;
    static constexpr size_t MOST_WORLDS = 64;
    static constexpr size_t LEAD_WORLDS = 12;
};


namespace{

//  "battle-gen9randombattle-123": also with the password of a private one behind it.
std::string format_of_room(const std::string& room){
    const size_t begin = room.find('-');
    if (begin == std::string::npos){
        return room;
    }
    return room.substr(begin + 1, room.find('-', begin + 1) - begin - 1);
}

Format playable(const std::string& room){
    Format format = read_format(format_of_room(room));
    if (!format.why_not.empty()){
        throw std::invalid_argument(format.why_not);
    }
    return format;
}

}


BattlePlayer::~BattlePlayer() = default;
BattlePlayer::BattlePlayer(std::string room, PlayerSettings settings, std::function<void(const std::string&)> log)
    : m_data(std::make_unique<Data>(playable(room), settings, std::move(log)))
{}

std::string BattlePlayer::why_not(const std::string& format){
    return read_format(format).why_not;
}
bool BattlePlayer::needs_team(const std::string& format){
    return read_format(format).own_team;
}

bool BattlePlayer::line(const std::string& line){
    return m_data->tracker.line(line);
}

Decision BattlePlayer::decide(const std::atomic<bool>* stop){
    Data& data = *m_data;
    Decision decision;
    const std::vector<Choosable> options = data.open_options();
    if (!options.empty() && data.tracker.me() >= 0){
        switch (data.tracker.asked()){
        case Tracker::Asked::NOTHING:
            break;
        case Tracker::Asked::TEAM:
            data.choose_lead(decision, options, stop);
            break;
        case Tracker::Asked::REVIVE:
            data.choose_revived(decision, options);
            break;
        case Tracker::Asked::MOVE:
        case Tracker::Asked::SWITCH:
            data.choose(decision, options, stop);
            break;
        }
    }
    if (decision.options.empty()){
        decision.options.push_back({"default", "Whatever the server chooses", 1, 0.5});
    }
    return decision;
}

int BattlePlayer::request_id() const{
    return m_data->tracker.request_id();
}
void BattlePlayer::refuse(const std::string& choice){
    Data& data = *m_data;
    if (data.refused_for != data.tracker.request_id()){
        data.refused_for = data.tracker.request_id();
        data.refused.clear();
    }
    data.refused.push_back(choice);
}

std::string BattlePlayer::describe() const{
    return m_data->tracker.describe();
}
int BattlePlayer::turn() const{
    return m_data->tracker.turn();
}
const BattleResult& BattlePlayer::result() const{
    BattleResult& result = m_data->result;
    const Tracker& tracker = m_data->tracker;
    result.ended = tracker.ended;
    result.tie = tracker.tie;
    result.winner = tracker.winner;
    result.won =
        tracker.ended && !tracker.tie && tracker.me() >= 0 &&
        to_showdown_id(tracker.winner) == to_showdown_id(tracker.player(tracker.me()));
    result.turns = tracker.turn();
    return result;
}
std::string BattlePlayer::foe_name() const{
    const Tracker& tracker = m_data->tracker;
    return tracker.me() < 0 ? std::string() : tracker.player(1 - tracker.me());
}



}
}
}
