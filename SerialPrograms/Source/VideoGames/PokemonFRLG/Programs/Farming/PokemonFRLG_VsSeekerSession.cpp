/*  VS Seeker Session
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWords.h"
#include "PokemonFRLG_VsSeekerSession.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


namespace{

//  More steps than the 100 that the VS SEEKER needs: a step that the video
//  counted and the game did not make costs a whole round.
constexpr int LINE_STEPS = 104;

//  The most that a trainer pays who battles again: a LADY with a Pokemon of
//  level 49 (4 x 50 x 49), twice that with the AMULET COIN.
constexpr int MAX_PRIZE = 19600;

//  Two trips in a row without a battle won: something is wrong.
constexpr int MAX_EMPTY_TRIPS = 2;

bool digit(char ch){
    return ch >= '0' && ch <= '9';
}

//  The first number in "text" from "start" on, without the commas in it; "end":
//  where it ends. Empty: none.
std::string next_number(const std::string& text, size_t start, size_t& end){
    size_t at = start;
    while (at < text.size() && !digit(text[at])){
        at++;
    }
    std::string number;
    while (at < text.size()){
        const char ch = text[at];
        const bool comma = (ch == ',' || ch == '.') && at + 1 < text.size() && digit(text[at + 1]);
        if (!digit(ch) && !comma){
            break;
        }
        if (!comma){
            number += ch;
        }
        at++;
    }
    end = at;
    return number;
}

DpadPosition opposite_way(DpadPosition direction){
    switch (direction){
    case DPAD_UP:       return DPAD_DOWN;
    case DPAD_DOWN:     return DPAD_UP;
    case DPAD_LEFT:     return DPAD_RIGHT;
    case DPAD_RIGHT:    return DPAD_LEFT;
    default:            return DPAD_NONE;
    }
}

}   //  namespace


const char* vs_seeker_end_text(VsSeekerEnd end){
    switch (end){
    case VsSeekerEnd::NONE:             break;
    case VsSeekerEnd::BATTLES:          return "The number of battles is won.";
    case VsSeekerEnd::MONEY:            return "The prize money is reached.";
    case VsSeekerEnd::LEVEL:            return "The level is reached.";
    case VsSeekerEnd::BUTTON:           return "Stopped by the button.";
    case VsSeekerEnd::NO_VS_SEEKER:
        return "Stopped: the bag has no VS Seeker. The woman left of the nurse in the Pokemon Center of Vermilion City gives it.";
    case VsSeekerEnd::LEVEL_NOT_READ:   return "Stopped: the level of the first Pokemon could not be read.";
    case VsSeekerEnd::LOST:
        return "Stopped: the team fainted, and the game took some of the money. The player is in front of the nurse "
            "of the last Pokemon Center. The program did not save after that: close the game and open it again to "
            "go back to the last save.";
    case VsSeekerEnd::WORN_OUT:
        return "Stopped: the first Pokemon fainted, or is low on HP or PP. Heal the team and start again.";
    case VsSeekerEnd::NO_BATTLES:       return "Stopped: no battle won for too long.";
    }
    return "";
}


int vs_seeker_prize(const std::string& text, const std::vector<int>& known){
    if (!story_says_prize(text)){
        return 0;
    }
    //  English: "red got $2088 for winning!". The number is the last one before
    //  those words. (The player's name may have one, too.) Spanish: "juan gano
    //  2088$!": the first one after them.
    size_t length = 0;
    const size_t words = story_find(text, "for winning", &length);
    if (words == std::string::npos){
        return 0;
    }
    std::string number;
    size_t end = 0;
    if (story_language() == Language::English){
        const std::string before = text.substr(0, words);
        for (std::string next = next_number(before, 0, end); !next.empty(); next = next_number(before, end, end)){
            number = next;
        }
    }else{
        number = next_number(text, words + length, end);
    }
    //  The sign in front of the number may read as a digit: "82088".
    while (number.size() > 5 || (!number.empty() && std::stoi(number) > MAX_PRIZE)){
        number.erase(0, 1);
    }
    if (number.empty()){
        return 0;
    }
    const int prize = std::stoi(number);
    if (!known.empty()){
        for (int each : known){
            if (prize == each || prize == 2 * each){
                return prize;
            }
        }
        return 0;
    }
    //  (battle_main.c: GetTrainerMoneyToGive(): 4 times something.)
    return prize % 4 == 0 ? prize : 0;
}

int vs_seeker_level(const std::string& text){
    size_t length = 0;
    const size_t words = story_find(text, "grew to", &length);
    if (words == std::string::npos){
        return -1;
    }
    size_t end = 0;
    const std::string number = next_number(text, words + length, end);
    if (number.empty() || number.size() > 3){
        return -1;
    }
    const int level = std::stoi(number);
    return level >= 2 && level <= 100 ? level : -1;
}

bool vs_seeker_worn_out(double hp, bool few_attacks){
    return few_attacks || (hp >= 0 && hp < 0.35);
}

bool vs_seeker_try_again(const std::string& error, int tries){
    return tries < 2 && error.find("story_rematch(): No battle in the first") != std::string::npos;
}



VsSeekerTally::VsSeekerTally(const VsSeekerGoals& goals, int least)
    : m_goals(goals)
    , m_least(least)
{}

void VsSeekerTally::battle(const std::vector<std::string>& texts, const std::vector<int>& known){
    m_last_won = false;
    m_last_unread = false;
    m_last_money = 0;
    int prize = 0;
    for (const std::string& text : texts){
        if (story_says_lost(text)){
            return;     //  (lost() follows.)
        }
        prize = std::max(prize, vs_seeker_prize(text, known));
    }
    m_last_won = true;
    m_last_unread = prize == 0;
    if (prize > 0){
        m_last_read = prize;
    }else{
        prize = m_least > 0 ? m_least : m_last_read;
        m_unread++;
    }
    m_last_money = prize;
    m_wins++;
    m_money += (uint64_t)prize;
}

void VsSeekerTally::lost(bool wild){
    m_losses++;
    if (wild || !m_last_won){
        return;
    }
    m_wins--;
    m_money -= (uint64_t)m_last_money;
    if (m_last_unread){
        m_unread--;
    }
    m_last_won = false;
}

void VsSeekerTally::look_for_level(const std::vector<std::string>& texts){
    if (m_goals.level <= 0){
        return;
    }
    for (const std::string& text : texts){
        m_level_seen |= vs_seeker_level(text) >= m_goals.level;
    }
}

void VsSeekerTally::read_level(int level){
    //  (Another one of the party may have reached it.)
    m_level_seen = false;
    if (level <= 0){
        return;
    }
    m_level = level;
    if (m_first_level < 0){
        m_first_level = level;
    }
}

VsSeekerEnd VsSeekerTally::goal() const{
    if (m_goals.battles > 0 && m_wins >= m_goals.battles){
        return VsSeekerEnd::BATTLES;
    }
    if (m_goals.money > 0 && m_money >= m_goals.money){
        return VsSeekerEnd::MONEY;
    }
    if (m_goals.level > 0 && m_level >= m_goals.level){
        return VsSeekerEnd::LEVEL;
    }
    return VsSeekerEnd::NONE;
}

bool VsSeekerTally::enough() const{
    return m_level_seen || goal() != VsSeekerEnd::NONE;
}

int VsSeekerTally::wanted(int most) const{
    most = std::max(1, most);
    if (m_goals.battles > m_wins){
        return (int)std::min<uint64_t>((uint64_t)most, m_goals.battles - m_wins);
    }
    return most;
}

std::string VsSeekerTally::summary() const{
    std::string text = std::to_string(m_wins) + (m_wins == 1 ? " battle won, " : " battles won, ") +
        std::to_string(m_money) + " prize money";
    if (m_unread > 0){
        text += " (" + std::to_string(m_unread) + " of the amounts not read, counted low)";
    }
    if (m_level > 0){
        text += ", level " + std::to_string(m_first_level);
        if (m_level != m_first_level){
            text += " to " + std::to_string(m_level);
        }
    }
    return text;
}



VsSeekerEnd run_vs_seeker_session(
    VsSeekerIO& io, VsSeekerTally& tally, const VsSeekerGoals& goals, bool nurse
){
    try{
        io.begin();
        if (!io.has_vs_seeker()){
            return VsSeekerEnd::NO_VS_SEEKER;
        }
        tally.read_level(io.read_level());
        if (goals.level > 0 && tally.level() < 0){
            return VsSeekerEnd::LEVEL_NOT_READ;
        }
        int empty_trips = 0;
        while (true){
            const VsSeekerEnd reached = tally.goal();
            if (reached != VsSeekerEnd::NONE){
                return reached;
            }
            if (io.stop_wanted()){
                return VsSeekerEnd::BUTTON;
            }
            const uint64_t before = tally.wins();
            if (nurse){
                io.go_to_trainers();
            }
            const VsSeekerVisit visit = io.battles(tally.wanted(nurse ? goals.battles_per_trip : VS_SEEKER_BATTLES_HERE));
            if (nurse){
                io.go_to_nurse();
            }
            tally.read_level(io.read_level());
            io.trip_done();

            if (visit == VsSeekerVisit::NO_VS_SEEKER){
                return VsSeekerEnd::NO_VS_SEEKER;
            }
            if (tally.goal() != VsSeekerEnd::NONE){
                continue;
            }
            if (!nurse && visit == VsSeekerVisit::WORN_OUT){
                return VsSeekerEnd::WORN_OUT;
            }
            if (!nurse && visit == VsSeekerVisit::NO_BATTLES){
                return VsSeekerEnd::NO_BATTLES;
            }
            empty_trips = tally.wins() == before ? empty_trips + 1 : 0;
            if (empty_trips >= MAX_EMPTY_TRIPS && !io.stop_wanted()){
                return VsSeekerEnd::NO_BATTLES;
            }
        }
    }catch (const VsSeekerLost& lost){
        tally.lost(lost.wild);
        return VsSeekerEnd::LOST;
    }
}



bool vs_seeker_route13(const StoryScript& script, VsSeekerRound& round){
    for (size_t s = 0; s < script.segment_count; s++){
        const StorySegment& segment = script.segments[s];
        if (std::string(segment.id) != "C6_02B_ROUTE13_TRAINERS"){
            continue;
        }
        //  Its first round battles the two for the first time. A later one is
        //  what is needed: the walks, REMATCH, the walks back, the nurse, a save.
        for (size_t k = 0; k < segment.step_count; k++){
            const StoryStep& check = script.step(segment, k);
            if (check.type != StepType::SKIP_UNLESS_EARN || check.p0 < 4 || k + (size_t)check.p0 >= segment.step_count){
                continue;
            }
            VsSeekerRound found;
            const size_t last = k + (size_t)check.p0;
            bool good = script.step(segment, last).type == StepType::SAVE &&
                script.step(segment, last - 1).type == StepType::HEAL;
            for (size_t i = k + 1; good && i + 1 < last; i++){
                const StoryStep& step = script.step(segment, i);
                switch (step.type){
                case StepType::REMATCH:
                    good = found.rematch == nullptr;
                    found.rematch = &step;
                    break;
                case StepType::WALK:
                    (found.rematch == nullptr ? found.there : found.back).push_back(&step);
                    break;
                case StepType::TALK_YES:
                case StepType::WAIT:
                    good = found.rematch != nullptr;
                    found.back.push_back(&step);
                    break;
                default:
                    good = false;
                    break;
                }
            }
            if (good && found.rematch != nullptr && !found.there.empty() && !found.back.empty()){
                found.heal = &script.step(segment, last - 1);
                round = found;
                return true;
            }
        }
    }
    return false;
}



bool VsSeekerLine::possible(DpadPosition trainer, DpadPosition line){
    return opposite_way(trainer) != DPAD_NONE && opposite_way(line) != DPAD_NONE && trainer != line;
}

VsSeekerLine::VsSeekerLine(DpadPosition trainer, DpadPosition line, int length)
    : m_step{}
    , m_script{}
{
    const int moves = std::max(1, length - 1);
    for (int steps = 0; steps < LINE_STEPS; steps += 2 * moves){
        //  (CHECKED: wild Pokemon may live there.)
        m_runs.push_back(StoryRun{line, (uint16_t)moves, RunKind::CHECKED});
        m_runs.push_back(StoryRun{opposite_way(line), (uint16_t)moves, RunKind::CHECKED});
    }

    StoryLeg leg{};
    leg.name = "Line beside the trainer";
    leg.first_run = 0;
    leg.run_count = (uint16_t)m_runs.size();
    leg.start_facing = trainer;
    leg.push = DPAD_NONE;
    leg.face = trainer;
    leg.end = LegEnd::INTERACT;
    leg.dark = false;
    leg.dest_dark = false;
    leg.preview = MapPreview::NONE;
    leg.run = true;
    //  No map: where the player is on it is not known.
    leg.start_map = UINT16_MAX;
    leg.start_x = 0;
    leg.start_y = 0;
    m_legs.push_back(leg);

    //  (Offset 0 is "no list".) A list of one leg, the first.
    m_lists = {0, 1, 0};

    m_step.type = StepType::REMATCH;
    m_step.label = "Trainer beside the player";
    m_step.leg = -1;
    m_step.p4 = 1;
    m_step.dir = DPAD_NONE;
    m_step.text = "";
    m_step.legs_a = 1;

    m_script.runs = m_runs.data();
    m_script.run_count = m_runs.size();
    m_script.legs = m_legs.data();
    m_script.leg_count = m_legs.size();
    m_script.leg_lists = m_lists.data();
    m_script.leg_list_size = m_lists.size();
}

int VsSeekerLine::steps() const{
    int steps = 0;
    for (const StoryRun& run : m_runs){
        steps += run.count;
    }
    return steps;
}


}
}
}
