/*  Story Training
 *
 *  AIPlaysAll's own.
 *
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <set>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/FatalProgramException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Exceptions/UnexpectedBattleException.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/Tools/ErrorDumper.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "VideoGames/PokemonSV/Inference/Battles/PokemonSV_NormalBattleMenus.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_DirectionDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_LetsGoHpReader.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_LetsGoKillDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_OverworldDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_OverworldSensors.h"
#include "VideoGames/PokemonSV/Programs/Battles/PokemonSV_BasicCatcher.h"
#include "VideoGames/PokemonSV/Programs/Battles/PokemonSV_Battles.h"
#include "VideoGames/PokemonSV/Programs/Farming/PokemonSV_MaterialFarmerTools.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_GameEntry.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_SaveGame.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.h"
#include "AIPlaysAll/AIPlaysAll_PartCounts.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "PokemonSV_AutoStoryTools.h"
#include "PokemonSV_PaldeaMap.h"
#include "PokemonSV_StoryTraining.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

namespace PartCounts = AIPlaysAll::PartCounts;


namespace{

std::string duration_text(WallDuration duration){
    return AIPlaysAll::short_duration(std::chrono::duration_cast<Milliseconds>(duration).count());
}

}


//
//  The places
//

namespace{

StoryTrainingPlace make_place(
    std::string name, size_t checkpoint,
    int lowest_level, int highest_level,
    std::vector<StoryTrainingWalk> walks,
    bool open_country = false
){
    return {
        std::move(name), checkpoint, lowest_level, highest_level,
        nullptr, nullptr, std::move(walks), open_country, std::nullopt, std::nullopt
    };
}
const bool OPEN_COUNTRY = true;

StoryTrainingPlace cascarrafa(){
    //  Only to heal: at Porto Marinada, the next one, the starter trains faster.
    //  Out along the Asado Desert, which begins some way from the town.
    StoryTrainingPlace place = make_place("Cascarrafa", 35, 20, 44, {
        {{{2.17, 12, 9600ms}}, nullptr},
    });
    //  Seen on a Switch: a flight to the western Pokemon Center ends behind it. The desk is at the
    //  other side, so nobody answers. At the northern one the player lands in front of the desk.
    place.story_pokecenter = paldea_place(1402, 2710);
    place.pokecenter = paldea_place(1425, 2542);
    return place;
}

}

const std::vector<StoryTrainingPlace>& story_training_places(){
    //  The directions are those in which the segments leave or reach these Pokemon Centers, so there
    //  is a way. Reach: some can lead into the desk, StoryTrainingWays takes those out. The levels
    //  and the numbers of steps are estimates.
    static const std::vector<StoryTrainingPlace> places{
        //  The road to Mesagoza. The story walks it with Let's Go too.
        make_place("Los Platos", 12, 5, 16, {
            {{{0, 14}}, nullptr},
            {{{0, 4}, {0.29, 8}}, nullptr},
        }),
        //  Seen on a Switch: three to four knock-outs per round this way. Along the road (0.14) it was
        //  not one.
        make_place("South Province (Area Two)", 23, 8, 24, {
            {{{1.49, 12}}, nullptr},
        }, OPEN_COUNTRY),
        make_place("Cortondo (West)", 29, 10, 28, {
            {{{0.43, 14}}, nullptr},
        }),
        make_place("West Province (Area One) Central", 30, 14, 32, {
            {{{4.71, 12}}, nullptr},
        }, OPEN_COUNTRY),
        //  Seen on a Switch: three knock-outs per round this way, more than all others.
        make_place("West Province (Area One) North", 32, 14, 36, {
            {{{0.88, 12}}, nullptr},
        }, OPEN_COUNTRY),
        cascarrafa(),
        //  Twice: before the gym of Cascarrafa, and after it.
        make_place("Porto Marinada", 37, 24, 50, {
            {{{4.68, 0, 1200ms}, {4.04, 12}}, nullptr},
        }),
        make_place("Porto Marinada", 39, 24, 50, {
            {{{4.68, 0, 1200ms}, {4.04, 12}}, nullptr},
        }),
        make_place("South Province (Area Three)", 41, 12, 30, {
            {{{0.14, 10}}, nullptr},
        }, OPEN_COUNTRY),
        make_place("East Province (Area One)", 47, 14, 32, {
            {{{2.06, 0, 1600ms}, {1.43, 12}}, nullptr},
            {{{2.06, 0, 1600ms}, {2.36, 12}}, nullptr},
        }, OPEN_COUNTRY),
        make_place("East Province (Area Two)", 50, 18, 38, {
            {{{0, 0, 1200ms}, {5.2, 12}}, nullptr},
        }, OPEN_COUNTRY),
        make_place("Levincia (North)", 54, 20, 56, {
            {{{1.34, 0, 3600ms}, {6.04, 12}}, nullptr},
        }),
        //  The road of the story to Montenevera.
        make_place("Glaseado Mountain", 64, 34, 64, {
            {{{1.448679, 0, 1600ms}, {1.27, 12}}, nullptr},
        }, OPEN_COUNTRY),
        //  The way of the Material Farmer. It glides, so the ride needs that: the story is here
        //  after the last Titan. The steps are those of the Material Farmer too.
        make_place("North Province (Area Three)", 68, 40, 98, {
            {
                {{5.3, 13, 0ms, 800ms}},
                [](SingleSwitchProgramEnvironment& env, ProControllerContext& context){
                    move_to_start_position_for_letsgo1(env.program_info(), env.console, context);
                }
            },
        }),
    };
    return places;
}

const StoryTrainingPlace* story_training_place(size_t checkpoint){
    for (const StoryTrainingPlace& place : story_training_places()){
        if (place.checkpoint == checkpoint){
            return &place;
        }
    }
    return nullptr;
}

const StoryTrainingPlace* story_catching_place(size_t checkpoint){
    //  No training there. The way is a guess, landed() finds more.
    static const StoryTrainingPlace EAST_PROVINCE_3 = make_place("East Province (Area Three)", 59, 20, 60, {
        {{{0, 12}}, nullptr},
    }, OPEN_COUNTRY);
    static const StoryTrainingPlace NORTH_PROVINCE_2 = make_place("North Province (Area Two)", 80, 40, 98, {
        {{{0, 12}}, nullptr},
    }, OPEN_COUNTRY);
    switch (checkpoint){
    case 33:    //  Dark
        return story_training_place(32);
    case 48:    //  Fire
        return story_training_place(47);
    case 59:    //  Poison
        return &EAST_PROVINCE_3;
    case 69:    //  Fairy
        return story_training_place(68);
    case 80:    //  Fighting
        return &NORTH_PROVINCE_2;
    default:
        return nullptr;
    }
}


//
//  The way to walk
//

namespace{

double turned(double north, double by){
    return std::fmod(north + by + 4 * PI, 2 * PI);
}
//  Between two directions, 0 to PI.
double angle_between(double x, double y){
    const double angle = turned(x, -y);
    return std::min(angle, 2 * PI - angle);
}

//  The desk is wide, and the walls beside it are too.
const double DESK_ANGLE = 1.0;
//  Closer to a way that is there already it is the same way.
const double SAME_WAY = 0.3;

}

StoryTrainingWays::StoryTrainingWays(const StoryTrainingPlace& place)
    : m_open_country(place.open_country)
{
    for (const StoryTrainingWalk& walk : place.walks){
        m_ways.push_back({walk});
    }
}

bool StoryTrainingWays::has_way_near(double north) const{
    return std::any_of(m_ways.begin(), m_ways.end(), [&](const Way& way){
        return !way.walk.go_to_start && way.walk.legs.size() == 1 && angle_between(way.walk.legs[0].north, north) < SAME_WAY;
    });
}

void StoryTrainingWays::landed(double north){
    if (m_landed){
        return;
    }
    m_landed = true;

    const double desk = turned(north, PI);
    std::erase_if(m_ways, [&](const Way& way){
        return !way.walk.go_to_start && angle_between(way.walk.legs[0].north, desk) < DESK_ANGLE;
    });

    if (m_open_country || m_ways.empty()){
        //  A fan, away from the desk. In a town only its middle.
        for (double by : {0., +0.6, -0.6, +1.2, -1.2}){
            const double way = turned(north, by);
            if ((m_open_country || std::abs(by) < 1) && !has_way_near(way)){
                m_ways.push_back({{{{way, 12}}, nullptr}});
            }
        }
        return;
    }

    //  A town: not far from the ways of the story, there can be a door.
    const size_t known = m_ways.size();
    for (size_t c = 0; c < known; c++){
        if (m_ways[c].walk.go_to_start){
            continue;
        }
        for (double by : {+0.4, -0.4}){
            StoryTrainingWalk walk = m_ways[c].walk;
            double& last = walk.legs.back().north;
            last = turned(last, by);
            if (walk.legs.size() > 1 || (angle_between(last, desk) >= DESK_ANGLE && !has_way_near(last))){
                m_ways.push_back({std::move(walk)});
            }
        }
    }
}

//  Wins per second. With two wins in a minute on top, so that one bad round is not the end of a way.
double StoryTrainingWays::score(const Way& way) const{
    return ((double)way.wins + 2) / (way.seconds + 60);
}
size_t StoryTrainingWays::pick() const{
    //  Each one gets a turn. That takes minutes, and a training hours.
    for (size_t c = 0; c < m_ways.size(); c++){
        if (m_ways[c].rounds == 0){
            return c;
        }
    }
    size_t best = 0;
    for (size_t c = 1; c < m_ways.size(); c++){
        if (score(m_ways[c]) > score(m_ways[best])){
            best = c;
        }
    }
    return best;
}
void StoryTrainingWays::done(size_t way, uint64_t wins, WallDuration took){
    m_ways[way].rounds++;
    m_ways[way].wins += wins;
    m_ways[way].seconds += std::chrono::duration<double>(took).count();
}
void StoryTrainingWays::failed(size_t way){
    //  About what it costs: the reset, and what was won since the last save.
    done(way, 0, std::chrono::minutes(10));
}
std::string StoryTrainingWays::text(size_t way) const{
    const Way& x = m_ways[way];
    std::string text = "way " + std::to_string(way + 1) + " of " + std::to_string(m_ways.size());
    if (!x.walk.legs.empty()){
        text += " (north at " + tostr_fixed(x.walk.legs.back().north, 2) + ")";
    }
    if (x.rounds == 0){
        return text + ", for the first time";
    }
    return text + ", " + std::to_string(x.wins) + (x.wins == 1 ? " win" : " wins") + " in " + std::to_string(x.rounds) +
        (x.rounds == 1 ? " round" : " rounds") + " so far";
}


//
//  Something in the way
//

namespace{

//  The part of the box that looks the same in both pictures. In blocks, so that the noise of a
//  capture card does not count.
double same_part(
    const ImageViewRGB32& before, const ImageViewRGB32& after,
    const ImageFloatBox& box, size_t columns, size_t rows
){
    size_t same = 0;
    for (size_t row = 0; row < rows; row++){
        for (size_t column = 0; column < columns; column++){
            const ImageFloatBox block(
                box.x + box.width * (double)column / (double)columns, box.y + box.height * (double)row / (double)rows,
                box.width / (double)columns, box.height / (double)rows
            );
            const FloatPixel x = image_stats(extract_box_reference(before, block)).average;
            const FloatPixel y = image_stats(extract_box_reference(after, block)).average;
            const double difference = std::max({std::abs(x.r - y.r), std::abs(x.g - y.g), std::abs(x.b - y.b)});
            same += difference < 12 ? 1 : 0;
        }
    }
    return (double)same / (double)(columns * rows);
}

//  The square in the minimap, around the player.
const ImageFloatBox MINIMAP(0.8624, 0.7550, 0.0875, 0.1556);
//  Next to the player: the ground, and what is in front of it.
const ImageFloatBox LEFT_OF_PLAYER(0.02, 0.35, 0.34, 0.40);
const ImageFloatBox RIGHT_OF_PLAYER(0.64, 0.35, 0.34, 0.33);

}

bool story_player_stood_still(const ImageViewRGB32& before, const ImageViewRGB32& after){
    if (!before || !after || before.width() != after.width() || before.height() != after.height()){
        return false;
    }
    //  Measured in pictures of a Switch. The minimap: 0.96 and more against a wall, 0.62 and less
    //  after a step, also in a desert without anything on its map. Wild Pokemon move on it too.
    if (same_part(before, after, MINIMAP, 21, 21) < 0.85){
        return false;
    }
    //  One side is enough: next to the player there can be a waterfall, or a Pokemon.
    return
        same_part(before, after, LEFT_OF_PLAYER, 20, 14) >= 0.7 ||
        same_part(before, after, RIGHT_OF_PLAYER, 20, 12) >= 0.7;
}

void StoryTrainingDetour::go_aside(){
    m_tries++;
    m_aside = 2;
}
bool StoryTrainingDetour::stepped(bool stood_still){
    if (m_gave_up){
        return false;
    }
    if (!stood_still){
        if (m_aside == 0){
            return false;
        }
        m_aside--;
        m_gone_aside++;
        return m_aside == 0;
    }
    if (m_aside == 0 && m_tries < 3){
        go_aside();
        return true;
    }
    if (!m_left){
        m_gave_up = true;
        return true;
    }
    //  The other side. First back to where it began.
    m_left = false;
    m_tries = 0;
    go_aside();
    m_aside += m_gone_aside;
    m_gone_aside = 0;
    return true;
}
double StoryTrainingDetour::turn() const{
    return m_aside == 0 ? 0 : m_left ? +1.2 : -1.2;
}
std::string StoryTrainingDetour::text() const{
    if (m_gave_up){
        return "no way past what is in the way here.";
    }
    if (m_aside == 0){
        return "past it, and ahead again.";
    }
    return std::string("something is in the way. Around it to the ") + (m_left ? "left." : "right.");
}


//
//  The pace
//

namespace{
//  R, and until the Pokemon is out.
const Milliseconds SEND_OUT_PRESS = 160ms;
const Milliseconds SEND_OUT_RELEASE = 1600ms;
}

Milliseconds StoryTrainingPace::wait() const{
    return std::min(m_longest, std::max<Milliseconds>(800ms, m_expected + 500ms - SEND_OUT_PRESS - SEND_OUT_RELEASE));
}
void StoryTrainingPace::first_knockout(Milliseconds after){
    //  One slow battle does not slow down all steps after it.
    m_expected = std::max(after, Milliseconds(m_expected.count() * 4 / 5));
}


//
//  Little HP
//

bool StoryTrainingLowHp::is_worth_it() const{
    if (m_max_misses == 0){
        return false;
    }
    //  On a Switch the rounds, with the way back and the healing, gave one knock-out in 42 seconds.
    //  In that time it is sent out 7 times. A time that wins gives almost two of them, so one in 12
    //  is as good.
    return m_sent < m_tries || m_won * 12 >= m_sent;
}
bool StoryTrainingLowHp::go_on(bool won){
    m_sent++;
    m_won += won;
    m_misses = won ? 0 : m_misses + 1;
    return m_misses < m_max_misses && is_worth_it();
}
std::string StoryTrainingLowHp::text() const{
    if (m_sent == 0){
        return "";
    }
    return " Sent out with little HP: " + std::to_string(m_sent) + " times so far, and " + std::to_string(m_won) + " times it won.";
}


//
//  The evolution
//

StoryEvolution::StoryEvolution(std::vector<int> levels, size_t max_rounds, size_t max_empty_rounds)
    : m_levels(std::move(levels))
    , m_max_rounds(max_rounds)
    , m_max_empty_rounds(max_empty_rounds)
{
    std::sort(m_levels.begin(), m_levels.end());
}
bool StoryEvolution::read(int level, bool by_battles){
    //  At the start it can be past an evolution. The story has battles of its own, so then it has
    //  evolved in one of those, or will.
    if (m_level == 0){
        std::erase_if(m_levels, [&](int x){ return x < level; });
    }
    const bool evolved = m_level != 0 && by_battles && level > m_level && !m_levels.empty() && level >= m_levels.front();
    m_level = level;
    if (evolved){
        m_levels.erase(m_levels.begin());
        m_rounds = m_empty_rounds = 0;
    }
    return evolved;
}
bool StoryEvolution::due() const{
    return m_level != 0 && !m_levels.empty() && m_level + 1 >= m_levels.front();
}
bool StoryEvolution::round_done(size_t wins){
    if (!due()){
        return false;
    }
    m_rounds++;
    m_empty_rounds += wins == 0 ? 1 : 0;
    if (m_rounds < m_max_rounds && m_empty_rounds < m_max_empty_rounds){
        return false;
    }
    m_levels.erase(m_levels.begin());
    m_rounds = m_empty_rounds = 0;
    return true;
}


//
//  The level and the clock
//

StoryTrainingWatch::StoryTrainingWatch(int goal, const StoryTrainingSettings& settings, WallClock now)
    : m_goal(goal)
    , m_settings(settings)
    , m_start(now)
    , m_last_read(WallClock::min())
    , m_last_gain(now)
    , m_last_win(now)
    , m_took(WallDuration::zero())
{}

bool StoryTrainingWatch::time_to_read(WallClock now) const{
    return m_last_read == WallClock::min() || now - m_last_read >= m_settings.read_level_every;
}
bool StoryTrainingWatch::is_doubtful(int level) const{
    return m_level == 0 || level >= m_goal || level < m_level || level > m_level + 3;
}

bool StoryTrainingWatch::read(int level, WallClock now){
    m_last_read = now;
    m_not_read = 0;
    m_level = level;
    if (m_first == 0){
        m_first = m_best = level;
        return false;
    }
    //  After a reset it can be a level that was there before.
    if (level <= m_best){
        return false;
    }
    m_best = level;
    m_took = now - m_last_gain;
    m_last_gain = now;
    m_went_back = 0;
    return true;
}
void StoryTrainingWatch::not_read(){
    m_last_read = WallClock::min();
    m_not_read++;
}
void StoryTrainingWatch::went_back(){
    m_last_read = WallClock::min();
    m_went_back++;
}
void StoryTrainingWatch::won(uint64_t total, WallClock now){
    if (total > m_wins){
        m_wins = total;
        m_last_win = now;
    }
}

std::string StoryTrainingWatch::stop_reason(WallClock now) const{
    if (m_not_read >= m_settings.unread_limit){
        return "the level could not be read " + std::to_string(m_not_read) + " times in a row";
    }
    if (m_went_back >= m_settings.reset_limit){
        return "it went back to the last save " + std::to_string(m_went_back) + " times without a new level";
    }
    if (now - std::max(m_last_gain, m_last_win) >= m_settings.no_level_limit || now - m_last_gain >= m_settings.slow_level_limit){
        return "there was no new level for " + duration_text(now - m_last_gain);
    }
    if (m_settings.time_limit > WallDuration::zero() && now - m_start >= m_settings.time_limit){
        return "the time for it is over (" + duration_text(now - m_start) + ")";
    }
    const double hours = std::chrono::duration<double>(now - m_start).count() / 3600;
    if (hours >= 1 && (double)m_wins < m_settings.least_wins_per_hour * hours){
        return "there were only " + std::to_string(m_wins) + " wins in " + duration_text(now - m_start);
    }
    return "";
}

std::string StoryTrainingWatch::level_text(uint64_t knockouts) const{
    std::string text = "Level " + std::to_string(m_level) + " of " + std::to_string(m_goal) +
        " after " + duration_text(m_last_gain - m_start) + " (this level: " + duration_text(m_took) + ", " +
        std::to_string(knockouts) + " knock-outs so far).";
    if (m_level < m_goal && m_level > m_first){
        //  Later levels take longer, unless the place gives more.
        const WallDuration per_level = (m_last_gain - m_start) / (m_level - m_first);
        text += " At this pace at least " + duration_text(per_level * (m_goal - m_level)) + " to go.";
    }
    return text;
}


//
//  The training
//

namespace{

//  In pixels of MapPlace, 1.4 per meter. A round of 12 steps goes about 280 meters.
const double AT_POKECENTER = 80;
const double AROUND_POKECENTER = 550;

class Training{
public:
    Training(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, AutoStoryStats& stats,
        int goal, const std::function<std::optional<int>()>& read_level,
        const StoryTrainingPlace& place, const StoryTrainingSettings& settings
    );

    //  False: better somewhere else, see can_go_elsewhere.
    bool run();
    void catch_until(size_t party, size_t wanted, const std::function<std::optional<size_t>()>& read_party_size);
    std::vector<std::string> catch_wanted(const StoryWanted& wanted);
    bool is_out_of_balls() const{ return m_out_of_balls; }

private:
    bool go_on_until_reached();
    //  Returns true if it can go on somewhere else. Without that, it throws.
    bool stop_if_it_has_to();
    void back_to_last_save(const std::string& why);

    //  Returns true if the level is reached.
    bool check_level();
    std::optional<int> read_once();

    //  How far a walk is, to go on with it after a battle.
    struct WalkProgress{
        size_t leg = 0;
        size_t steps = 0;       //  Of this leg.
        bool walked = false;    //  The first part of this leg.
        size_t battles = 0;
    };

    //  A walk, and the flight back. Without a walk, only the flight. `to_story`: not back to where it
    //  trains, but to where the story goes on.
    void round(const StoryTrainingWalk* walk, bool to_story = false);
    void find_pokecenters();
    void fly_back(ProControllerContext& context, bool to_story);
    //  Whether the story goes on somewhere else than where it trains.
    bool is_away() const;
    void walk_and_battle(ProControllerContext& context, const StoryTrainingWalk& walk, WalkProgress& progress);
    void turn_to(ProControllerContext& context, double north);
    void look_around();
    //  Returns true if something was knocked out.
    bool lets_go_step(ProControllerContext& context, const LetsGoKillWatcher& kill_picture, Milliseconds stride);
    //  After a step. `before`: the picture right before it walked.
    bool stood_still(const VideoSnapshot& before);
    //  After a step. Returns true if the HP is a reason to go back.
    bool back_for_hp(bool was_low, bool won);
    void wait_for_knockouts(ProControllerContext& context, const LetsGoKillWatcher& kill_picture);
    void throw_step(ProControllerContext& context, Milliseconds stride);

    void wild_battle();
    void win_by_mashing();
    void choose_battle(ProControllerContext& context);
    bool can_still_battle(const VideoSnapshot& screen, size_t& lists_closed);
    void shiny_battle();
    [[noreturn]] void stop_in_shiny_battle(const std::string& why);
    void catch_battle();
    [[noreturn]] void stop_catching(const std::string& why);
    //  The one in this battle, if it is one to catch. Else empty.
    std::string wanted_opponent();
    bool has_goal() const;

    void heal();
    bool train_at_next_pokecenter();
    //  From where it trains, and back to there. Always where the story goes on, so that the program
    //  can be stopped at any time.
    void save();
    void save_here();

    //  A round of battles of its own, not of Let's Go.
    bool own_battles() const{ return m_catching || m_evolution.due(); }
    bool hp_is_low() const;
    bool has_sound();
    uint64_t knockouts() const{ return std::max(m_heard.load(), m_seen.load()); }
    void knocked_out();
    bool save_is_due() const;
    void tell(const std::string& text, Color color = COLOR_PURPLE);
    void show_level();

private:
    SingleSwitchProgramEnvironment& m_env;
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    AutoStoryStats& m_stats;
    const int m_goal;
    const std::function<std::optional<int>()>& m_read_level;
    const StoryTrainingPlace& m_place;
    const StoryTrainingSettings& m_settings;

    const WallClock m_start;
    StoryTrainingWatch m_watch;
    StoryTrainingWays m_ways;
    StoryTrainingPace m_pace;
    StoryTrainingLowHp m_low_hp;
    std::optional<size_t> m_way;    //  Of the round that runs now.
    StoryEvolution m_evolution;
    bool m_lets_go = true;          //  Since the last reading of the level.

    //  Before the sensors, which write to it.
    std::atomic<uint64_t> m_heard;
    std::atomic<uint64_t> m_seen;
    //  When the first one of this step was knocked out. min(): none yet.
    std::atomic<WallClock> m_first_of_step;
    LetsGoHpWatcher m_hp;
    OverworldSensors m_sensors;
    OverworldBattleTracker m_battles;

    //  False: the next flight ends without a look at the map. See fly_to_pokecenter_and_heal().
    bool m_look_after_flight = true;

    //  Not known: it flies to the closest one on the map.
    bool m_looked_for_pokecenters = false;
    bool m_go_elsewhere = false;
    bool m_heal_at_story = false;       //  Nobody answers at the desk where it trains.
    std::optional<MapPlace> m_story;    //  Where the story goes on.
    std::optional<MapPlace> m_home;     //  Where it trains and heals.
    PaldeaGuess m_here;
    bool m_check_landing = true;

    WallClock m_last_save;
    bool m_saved = false;
    bool m_heal = true;
    size_t m_rounds = 0;
    size_t m_rounds_since_heal = 0;
    size_t m_wins = 0;              //  Of battles of its own.
    std::optional<bool> m_has_sound;
    bool m_stood_still = false;     //  In the last step.
    bool m_kept_list = false;       //  A picture of what can_still_battle() was asked about.

    bool m_catching = false;
    size_t m_catch_battles = 0;
    size_t m_caught = 0;
    size_t m_balls_since_save = 0;
    bool m_out_of_balls = false;
    const StoryWanted* m_wanted = nullptr;      //  Only these. Null: all.
    std::vector<std::string> m_caught_wanted;
};


Training::Training(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, AutoStoryStats& stats,
    int goal, const std::function<std::optional<int>()>& read_level,
    const StoryTrainingPlace& place, const StoryTrainingSettings& settings
)
    : m_env(env)
    , m_console(env.console)
    , m_context(context)
    , m_stats(stats)
    , m_goal(goal)
    , m_read_level(read_level)
    , m_place(place)
    , m_settings(settings)
    , m_start(current_time())
    , m_watch(goal, settings, m_start)
    , m_ways(place)
    , m_pace(settings.wait_per_step)
    , m_low_hp(settings.low_hp_misses, settings.low_hp_tries)
    , m_evolution(settings.evolves_at, settings.evolution_rounds, settings.evolution_empty_rounds)
    , m_heard(0)
    , m_seen(0)
    , m_first_of_step(WallClock::min())
    , m_hp(COLOR_RED)
    , m_sensors(env.logger(), env.console, context)
    , m_battles(env.logger(), m_sensors)
    , m_last_save(WallClock::min())
{
    m_sensors.lets_go_kill.set_detected_callback([this](float){
        m_heard++;
        knocked_out();
        return false;
    });
}

void Training::knocked_out(){
    WallClock none = WallClock::min();
    m_first_of_step.compare_exchange_strong(none, current_time());
}

void Training::tell(const std::string& text, Color color){
    m_env.log("Training at " + m_place.name + ": " + text, color);
}

void Training::show_level(){
    const std::string text = "Training: level " + std::to_string(m_watch.level()) + " of " + std::to_string(m_goal);
    m_console.overlay().add_log(text, COLOR_WHITE);
    const AIPlaysAll::StoryProgress progress = AIPlaysAll::story_progress();
    if (progress.running){
        AIPlaysAll::story_progress_step(progress.step, progress.step_count, text);
    }
}


bool Training::run(){
    if (check_level()){
        tell("level " + std::to_string(m_watch.level()) + " is enough already, nothing to do.");
        return true;
    }
    if (m_watch.level() != 0 && (m_watch.level() < m_place.lowest_level || m_watch.level() > m_place.highest_level)){
        tell(
            "this place is meant for levels " + std::to_string(m_place.lowest_level) + " to " +
            std::to_string(m_place.highest_level) + ", so it can go slowly or badly.",
            COLOR_ORANGE
        );
    }

    while (true){
        PartCounts::Go go("Train the first Pokemon");
        try{
            const bool reached = go_on_until_reached();
            go.worked();
            return reached;
        }catch (OperationFailedException& e){
            //  A lost battle, a flight that failed, no answer at the desk, ...
            go.failed(e.message());
            dump_image(m_console.logger(), m_env.program_info(), m_console.video(), "TrainingWentWrong");
            if (m_way){
                m_ways.failed(*m_way);
                m_way.reset();
            }
            back_to_last_save(e.message());
            if (m_go_elsewhere){
                return false;
            }
        }
    }
}

bool Training::go_on_until_reached(){
    find_pokecenters();
    const bool save_first = save_is_due();
    round(nullptr, save_first);
    if (save_first){
        save_here();
        if (is_away()){
            round(nullptr);
        }
    }
    while (true){
        //  The player stands where the flight ends.
        if (save_is_due()){
            save();
        }

        if (m_heal || hp_is_low() || m_rounds_since_heal >= m_settings.rounds_per_heal){
            heal();
        }
        if ((m_watch.time_to_read(current_time()) || m_evolution.due()) && check_level()){
            break;
        }

        m_watch.won(knockouts() + m_wins, current_time());
        if (stop_if_it_has_to()){
            round(nullptr, true);
            save_here();
            return false;
        }

        look_around();
        const bool battles = m_evolution.due();
        m_lets_go |= !battles;
        m_way = m_ways.pick();
        tell(
            "round " + std::to_string(m_rounds + 1) + ", " + m_ways.text(*m_way) +
            (battles ? ". With battles of its own: at the next level it can evolve." : ".")
        );
        const size_t wins = m_wins;
        const uint64_t knocked_out_before = knockouts();
        const WallClock round_start = current_time();
        round(&m_ways.walk(*m_way));
        m_ways.done(*m_way, m_wins - wins + knockouts() - knocked_out_before, current_time() - round_start);
        m_way.reset();
        if (battles && m_evolution.round_done(m_wins - wins)){
            tell("that level did not come in battles of its own. It evolves in a battle of the story then.", COLOR_ORANGE);
        }
        m_rounds++;
        m_rounds_since_heal++;
        AIPlaysAll::story_progress_note("");
    }

    tell("done, level " + std::to_string(m_watch.level()) + " after " + duration_text(current_time() - m_start) + ".", COLOR_GREEN);
    if (m_heal || m_rounds_since_heal > 0){
        heal();
    }
    //  The checkpoints start where a flight ends, not at the desk.
    round(nullptr, true);
    save_here();
    return true;
}

bool Training::save_is_due() const{
    if (m_last_save == WallClock::min()){
        return true;
    }
    //  A battle of its own can be lost, and every win there is a big part of the level.
    const WallDuration age = current_time() - m_last_save;
    return age >= m_settings.save_every || (m_evolution.due() && age >= m_settings.save_every / 5);
}

bool Training::stop_if_it_has_to(){
    const std::string reason = m_watch.stop_reason(current_time());
    if (reason.empty()){
        return false;
    }
    if (m_settings.can_go_elsewhere){
        tell(reason + ". Going on where the story is.", COLOR_ORANGE);
        m_go_elsewhere = true;
        return true;
    }
    throw_and_log<FatalProgramException>(
        m_env.logger(), ErrorReportMode::NO_ERROR_REPORT,
        "The training at " + m_place.name + " stopped: " + reason + ".\n"
        "The first Pokemon is level " + (m_watch.level() == 0 ? "?" : std::to_string(m_watch.level())) +
        ", the goal is level " + std::to_string(m_goal) + ". " +
        std::to_string(knockouts()) + " knock-outs and " + std::to_string(m_wins) + " battles won in " + duration_text(current_time() - m_start) + ".\n" +
        (m_saved
            ? "The last save is at the Pokemon Center of " + m_place.name + ". "
            : std::string("The last save is the one from before the training. ")
        ) +
        "Train it yourself to that level from there, or start again.",
        m_console
    );
}

void Training::back_to_last_save(const std::string& why){
    m_watch.went_back();
    tell("something went wrong, back to the last save. " + why, COLOR_RED);
    AIPlaysAll::run_resets_count();
    AIPlaysAll::story_progress_note("Something went wrong in the training: back to the last save");
    m_context.wait_for_all_requests();
    reset_game(m_env.program_info(), m_console, m_context);
    m_stats.m_reset++;
    m_env.update_stats();
    m_heal = true;
    m_here = {m_story, AT_POKECENTER};
    m_check_landing = true;
    if (m_evolution.lost()){
        tell("going on without battles of its own. It evolves in a battle of the story then.", COLOR_ORANGE);
    }
    //  Here too: if the flight is what fails, the training never gets to its rounds.
    stop_if_it_has_to();
}


bool Training::check_level(){
    std::optional<int> level = read_once();
    if (level && m_watch.is_doubtful(*level) && read_once() != level){
        level = std::nullopt;
    }
    if (!level){
        m_watch.not_read();
        tell("the level of the first Pokemon could not be read.", COLOR_RED);
        return false;
    }
    if (m_watch.read(*level, current_time())){
        tell(m_watch.level_text(knockouts()), COLOR_BLUE);
    }
    if (m_evolution.read(*level, !m_lets_go)){
        tell("it has evolved, or this is no starter.", COLOR_BLUE);
        m_last_save = WallClock::min();
    }
    m_lets_go = false;
    show_level();
    return m_watch.reached();
}
std::optional<int> Training::read_once(){
    try{
        const std::optional<int> level = m_read_level();
        return level && 1 <= *level && *level <= 100 ? level : std::nullopt;
    }catch (UnexpectedBattleException&){
        throw;
    }catch (OperationFailedException& e){
        m_env.log("Reading the level failed. " + e.message(), COLOR_RED);
    }
    press_Bs_to_back_to_overworld(m_env.program_info(), m_console, m_context);
    return std::nullopt;
}


//  Where the player is now is where the story goes on, unless the place says something else.
void Training::find_pokecenters(){
    if (m_place.go_there || m_looked_for_pokecenters){
        return;
    }
    m_looked_for_pokecenters = true;
    m_story = m_place.story_pokecenter;
    for (size_t tries = 0; tries < 3 && !m_story; tries++){
        try{
            const std::optional<MapPlace> here = locate_player(m_env.program_info(), m_console, m_context, {});
            if (here){
                m_story = closest_pokecenter(*here);
            }
        }catch (UnexpectedBattleException&){
            wild_battle();
        }catch (OperationFailedException& e){
            tell("looking at the map failed. " + e.message(), COLOR_ORANGE);
            press_Bs_to_back_to_overworld(m_env.program_info(), m_console, m_context);
        }
    }
    if (!m_story){
        tell("the map does not show at which Pokemon Center this is. It flies to the closest one each time.", COLOR_ORANGE);
        return;
    }
    m_home = m_place.pokecenter ? m_place.pokecenter : m_story;
    m_here = {m_story, AT_POKECENTER};
}
bool Training::is_away() const{
    return m_home && m_story && paldea_distance(*m_home, *m_story) > 1;
}
void Training::fly_back(ProControllerContext& context, bool to_story){
    if (m_place.go_there){
        m_place.go_there(m_env, context, to_story);
        return;
    }
    const std::optional<MapPlace> target = to_story ? m_story : m_home;
    if (!target){
        reset_to_pokecenter(m_env.program_info(), m_console, context);
        return;
    }
    //  A save at another one would be a wrong place for the story.
    const bool check_landing = m_look_after_flight && (m_check_landing || to_story || save_is_due());
    fly_to_pokecenter_with_retries(m_env.program_info(), m_console, context, *target, m_here, check_landing);
    m_here = {target, AT_POKECENTER};
    //  If it did not look this time, it does after the next flight.
    m_check_landing = !m_look_after_flight;
}


void Training::round(const StoryTrainingWalk* walk, bool to_story){
    if (walk != nullptr){
        m_here.within = AROUND_POKECENTER;
        m_here.anywhere = true;
    }
    WalkProgress progress;
    bool walking = walk != nullptr;
    const size_t caught = m_caught;
    m_battles.report_out_of_battle();
    for (size_t battles = 0;;){
        try{
            NormalBattleMenuWatcher battle_menu(COLOR_RED);
            const int ret = run_until<ProControllerContext>(
                m_console, m_context,
                [&](ProControllerContext& context){
                    if (walking){
                        walk_and_battle(context, *walk, progress);
                        walking = false;
                    }
                    fly_back(context, to_story);
                    context.wait_for_all_requests();
                },
                {battle_menu}
            );
            if (ret < 0){
                return;
            }
        }catch (UnexpectedBattleException&){}
        if (++battles > m_settings.battles_per_round){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "One battle after another, without a way back to the Pokemon Center.",
                m_console
            );
        }
        wild_battle();

        //  In a round of battles there is more than one, else a level takes hours. Not where the walk
        //  starts with a way of its own.
        progress.battles++;
        walking = walking && own_battles();
        if (walking && walk->goes_on){
            //  A long way: everything on it, before it goes back.
            walking = !has_goal();
        }else{
            walking = walking && !walk->go_to_start && progress.battles < m_settings.evolution_battles_per_round;
            //  Back to save it.
            walking = walking && m_caught == caught;
        }
        walking = walking && !m_out_of_balls;
    }
}

void Training::walk_and_battle(ProControllerContext& context, const StoryTrainingWalk& walk, WalkProgress& progress){
    if (walk.go_to_start){
        walk.go_to_start(m_env, context);
    }

    //  The camera behind the player.
    pbf_press_button(context, BUTTON_L, 400ms, 320ms);
    context.wait_for_all_requests();

    LetsGoKillWatcher kill_picture(
        m_env.logger(), COLOR_RED, false, {0.71, 0.15, 0.04, 0.08},
        [this]{
            m_seen++;
            knocked_out();
        }
    );
    m_low_hp.start_round();
    run_until<ProControllerContext>(
        m_console, context,
        [&](ProControllerContext& context){
            if (progress.battles > 0){
                //  The HP after the battle.
                context.wait_for(std::chrono::milliseconds(1500));
                if (hp_is_low()){
                    return;
                }
            }
            for (; progress.leg < walk.legs.size(); progress.leg++, progress.steps = 0, progress.walked = false){
                const StoryTrainingLeg& leg = walk.legs[progress.leg];
                StoryTrainingDetour detour;
                turn_to(context, leg.north);
                if (leg.walk > 0ms && !progress.walked){
                    progress.walked = true;
                    pbf_move_left_joystick(context, {0, +1}, leg.walk, 160ms);
                }
                while (progress.steps < leg.steps && !detour.gave_up()){
                    const bool was_low = hp_is_low();
                    bool won = false;
                    if (own_battles()){
                        throw_step(context, leg.stride);
                    }else{
                        won = lets_go_step(context, kill_picture, leg.stride);
                    }
                    //  A step against a wall is no step of the way.
                    progress.steps += m_stood_still ? 0 : 1;
                    if (back_for_hp(was_low, won)){
                        return;
                    }
                    if (detour.stepped(m_stood_still)){
                        tell(detour.text(), COLOR_ORANGE);
                        if (!detour.gave_up()){
                            turn_to(context, turned(leg.north, detour.turn()));
                        }
                    }
                }
            }
        },
        {m_hp, kill_picture}
    );
}

void Training::turn_to(ProControllerContext& context, double north){
    try{
        DirectionDetector().change_direction(m_env.program_info(), m_console, context, north);
    }catch (UnexpectedBattleException&){
        throw;
    }catch (OperationFailedException&){
        //  Something covers the N on the minimap. Any way is good enough for a round.
        tell("the minimap does not show where north is. Walking on straight ahead.", COLOR_ORANGE);
    }
}

//  Which way the player faces, away from the desk of the Pokemon Center.
void Training::look_around(){
    if (m_ways.has_landed()){
        return;
    }
    pbf_press_button(m_context, BUTTON_L, 400ms, 320ms);
    m_context.wait_for_all_requests();
    const VideoSnapshot screen = m_console.video().snapshot();
    const double north = screen ? DirectionDetector().get_current_direction(m_console, screen) : -1;
    if (north < 0){
        //  Once more before the next round. Until then one of the ways that it knows.
        if (m_ways.empty()){
            m_ways.landed(0);
        }
        return;
    }
    m_ways.landed(north);
    tell("north is at " + tostr_fixed(north, 2) + " in front of the Pokemon Center, " + std::to_string(m_ways.size()) + " ways to try.");
}

//  As use_lets_go_to_clear_in_front(), but knock-outs that are only seen count too: that one needs
//  the sound. And it walks on as soon as nothing is there to battle.
bool Training::lets_go_step(ProControllerContext& context, const LetsGoKillWatcher& kill_picture, Milliseconds stride){
    const double hp_before = m_hp.last_known_value();
    const WallClock start = current_time();
    m_first_of_step = WallClock::min();

    pbf_press_button(context, BUTTON_R, SEND_OUT_PRESS, SEND_OUT_RELEASE);
    pbf_wait(context, m_pace.wait());
    context.wait_for_all_requests();

    //  It lost HP: there is a battle, which is not over yet.
    const WallClock until = start + SEND_OUT_PRESS + SEND_OUT_RELEASE + m_settings.wait_per_step;
    while (m_first_of_step.load() == WallClock::min() && current_time() < until){
        const double hp = m_hp.last_known_value();
        if (hp <= 0 || hp_before <= 0 || hp > hp_before - 0.02){
            break;
        }
        context.wait_for(std::chrono::milliseconds(200));
    }

    wait_for_knockouts(context, kill_picture);
    const VideoSnapshot before = m_console.video().snapshot();
    pbf_move_left_joystick(context, {0, +1}, stride, 80ms);
    context.wait_for_all_requests();
    m_stood_still = stood_still(before);
    wait_for_knockouts(context, kill_picture);

    const WallClock first = m_first_of_step.load();
    if (first == WallClock::min()){
        return false;
    }
    m_pace.first_knockout(std::chrono::duration_cast<Milliseconds>(first - start));
    return true;
}

bool Training::back_for_hp(bool was_low, bool won){
    if (!hp_is_low()){
        return false;
    }
    //  In a battle of its own it can faint.
    if (!own_battles()){
        if (!was_low && m_low_hp.is_worth_it()){
            tell("low on HP. Going on while it still wins.");
            return false;
        }
        if (was_low && m_low_hp.go_on(won)){
            return false;
        }
    }
    tell("low on HP, back to the Pokemon Center." + m_low_hp.text(), COLOR_ORANGE);
    return true;
}

//  Until there was none for a while.
void Training::wait_for_knockouts(ProControllerContext& context, const LetsGoKillWatcher& kill_picture){
    const WallClock limit = current_time() + std::chrono::seconds(60);
    while (true){
        const WallClock last_kill = std::max(m_sensors.lets_go_kill.last_kill(), kill_picture.last_kill());
        if (last_kill == WallClock::min()){
            return;
        }
        const WallClock until = std::min(last_kill + m_settings.wait_for_next_kill, limit);
        if (until <= current_time()){
            return;
        }
        context.wait_until(until);
    }
}


//  round() sees the battle.
void Training::throw_step(ProControllerContext& context, Milliseconds stride){
    const VideoSnapshot before = m_console.video().snapshot();
    throw_ball_and_walk(context, stride);
    m_stood_still = stood_still(before);
}

bool Training::stood_still(const VideoSnapshot& before){
    const VideoSnapshot after = m_console.video().snapshot();
    return before && after && story_player_stood_still(before, after);
}


void Training::wild_battle(){
    const bool is_shiny = m_battles.report_battle_menu_detected() == OverworldBattleTracker::Detection::NEW_SHINY_BATTLE;
    m_battles.report_in_battle();
    m_heal = true;
    if (is_shiny){
        shiny_battle();
    }else if (m_catching && !hp_is_low()){
        catch_battle();
    }else if (m_evolution.due()){
        tell("a battle of its own. Winning it with the first move.");
        win_by_mashing();
        m_wins++;
    }else if (hp_is_low()){
        tell("a wild Pokemon started a battle, with little HP left. Running away.");
        run_from_battle(m_console, m_context);
    }else if (m_settings.win_battles && (m_settings.win_without_sound || has_sound())){
        tell("a wild Pokemon started a battle. Winning it with the first move.");
        if (m_settings.evolves_at.empty()){
            choose_battle(m_context);
            run_wild_battle_press_A(m_console, m_context, BattleStopCondition::STOP_OVERWORLD, {}, true);
        }else{
            //  A late evolution can come in any battle.
            win_by_mashing();
        }
        m_wins++;
    }else{
        tell("a wild Pokemon started a battle. Running away.");
        run_from_battle(m_console, m_context);
    }
    m_battles.report_out_of_battle();
}

//  An evolution comes after the battle, and can ask which move to forget: run_wild_battle_press_A()
//  does not know that screen. A chooses the first move every time. B is not pressed: it would stop
//  the evolution.
void Training::win_by_mashing(){
    const WallClock deadline = current_time() + std::chrono::minutes(5);
    int ret = -1;
    size_t lists_closed = 0;
    //  How often A was pressed in the list of moves since the battle menu was there. The first one
    //  without PP stays in that list, and a battle did not end in 5 minutes.
    const size_t MAX_MOVE_PRESSES = 4;
    size_t move_presses = 0;
    while (true){
        SwapMenuWatcher fainted(COLOR_PURPLE);
        OverworldWatcher overworld(m_console.logger(), COLOR_CYAN);
        //  Without another Pokemon that can battle.
        WipeoutWatcher wipeout(COLOR_RED);
        ret = run_until<ProControllerContext>(
            m_console, m_context,
            [&](ProControllerContext& context){
                OverworldDetector is_over;
                while (current_time() < deadline){
                    //  Not in the overworld: that could talk to a trainer.
                    const VideoSnapshot screen = m_console.video().snapshot();
                    if (screen && is_over.detect(screen)){
                        context.wait_for(std::chrono::milliseconds(500));
                        continue;
                    }
                    choose_battle(context);
                    if (screen && NormalBattleMenuDetector(COLOR_RED).detect(screen)){
                        move_presses = 0;
                    }else if (screen && MoveSelectDetector(COLOR_RED).detect(screen) && ++move_presses > MAX_MOVE_PRESSES){
                        tell("the move cannot be chosen, maybe it has no PP left. Trying the next one.", COLOR_ORANGE);
                        pbf_press_dpad(context, DPAD_DOWN, 160ms, 320ms);
                        move_presses = 0;
                    }
                    pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                    context.wait_for_all_requests();
                }
            },
            {fainted, overworld, wipeout}
        );
        if (ret != 0 || !can_still_battle(m_console.video().snapshot(), lists_closed)){
            break;
        }
    }
    if (ret != 1){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            ret >= 0
                ? "The first Pokemon lost a battle with a wild Pokemon."
                : "A battle with a wild Pokemon was not over after 5 minutes.",
            m_console
        );
    }
}

//  The stick of the walk can have moved the cursor of the battle menu. A would open the list of your
//  Pokemon then, or run away.
void Training::choose_battle(ProControllerContext& context){
    NormalBattleMenuDetector menu(COLOR_RED);
    const VideoSnapshot screen = m_console.video().snapshot();
    if (screen && menu.detect(screen) && menu.detect_slot(screen) != 0){
        m_console.log("The cursor of the battle menu is not on the first line. Moving it there.", COLOR_ORANGE);
        menu.move_to_slot(m_console, context, 0);
    }
}

//  An arrow at the left is not always the list that comes after a lost battle. It can be the same
//  list from the battle menu, which B closes, or a part of the battle that looks like an arrow. On a
//  Switch a battle was "lost" 0.7 seconds after it began.
bool Training::can_still_battle(const VideoSnapshot& screen, size_t& lists_closed){
    if (screen && !m_kept_list){
        m_kept_list = true;
        dump_image(m_console.logger(), m_env.program_info(), "TrainingListInBattle", screen);
    }

    //  No B if it is gone by itself: that would stop an evolution.
    auto wait_for_list = [this](Milliseconds duration){
        SwapMenuWatcher list(COLOR_PURPLE);
        return wait_until(m_console, m_context, duration, {list}) == 0;
    };
    m_context.wait_for(std::chrono::milliseconds(1000));
    if (!wait_for_list(1000ms)){
        tell("that was not the list of your Pokemon. The battle goes on.", COLOR_ORANGE);
        return true;
    }
    pbf_press_button(m_context, BUTTON_B, 160ms, 1840ms);
    m_context.wait_for_all_requests();
    //  After a lost battle B can go back too, to the question before the list. A opens it again then.
    if (++lists_closed > 3 || wait_for_list(1000ms)){
        return false;
    }
    tell("the list of your Pokemon was open. The battle goes on.", COLOR_ORANGE);
    return true;
}

void Training::shiny_battle(){
    tell("a shiny!", COLOR_BLUE);
    if (m_settings.notif_status_update){
        send_program_status_notification(m_env, *m_settings.notif_status_update, "A shiny in the training at " + m_place.name + ".");
    }
    if (m_settings.language == Language::None || m_settings.shiny_ball.empty() || m_settings.shiny_ball_limit == 0){
        stop_in_shiny_battle("The program does not catch it itself");
    }

    CatchResult result = CatchResult::TIMED_OUT;
    try{
        result = basic_catcher(
            m_console, m_context, m_settings.language,
            m_settings.shiny_ball, m_settings.shiny_ball_limit, false
        ).result;
    }catch (OperationFailedException& e){
        //  Not a reset, which would lose it.
        stop_in_shiny_battle(e.message());
    }
    switch (result){
    case CatchResult::POKEMON_CAUGHT:
        tell("the shiny is caught.", COLOR_GREEN);
        m_last_save = WallClock::min();     //  Saves at the Pokemon Center.
        m_caught++;
        return;
    case CatchResult::POKEMON_FAINTED:
        tell("the shiny is gone.", COLOR_RED);
        return;
    case CatchResult::OWN_FAINTED:
        stop_in_shiny_battle("Your own Pokemon fainted");
    case CatchResult::OUT_OF_BALLS:
        stop_in_shiny_battle("There are no balls left to throw");
    case CatchResult::BALL_LIMIT_REACHED:
        stop_in_shiny_battle("It is still not caught after " + std::to_string(m_settings.shiny_ball_limit) + " balls");
    default:
        stop_in_shiny_battle("A ball could not be thrown");
    }
}
void Training::stop_in_shiny_battle(const std::string& why){
    throw_and_log<FatalProgramException>(
        m_env.logger(), ErrorReportMode::NO_ERROR_REPORT,
        "A shiny started a battle in the training at " + m_place.name + ". " + why + ", so the program stops here: "
        "the battle is still open, catch it yourself. Then save the game at the Pokemon Center and start again.",
        m_console
    );
}


//
//  Catching for the party
//

namespace{
//  Without a ball in the bag X gives no list of balls, and basic_catcher() would press it for good.
class DeadlineWatcher : public VisualInferenceCallback{
public:
    explicit DeadlineWatcher(WallClock deadline)
        : VisualInferenceCallback("DeadlineWatcher")
        , m_deadline(deadline)
    {}
    using VisualInferenceCallback::process_frame;
    virtual void make_overlays(VideoOverlaySet&) const override{}
    virtual bool process_frame(const ImageViewRGB32&, WallClock) override{
        return current_time() >= m_deadline;
    }
private:
    const WallClock m_deadline;
};
}

void Training::catch_until(size_t party, size_t wanted, const std::function<std::optional<size_t>()>& read_party_size){
    m_catching = true;
    find_pokecenters();
    round(nullptr);
    size_t rounds_without = 0;
    size_t not_in_party = 0;
    while (party < wanted){
        const std::string text = "Party: " + std::to_string(party) + " of " + std::to_string(wanted) + " Pokemon";
        m_console.overlay().add_log(text, COLOR_WHITE);
        const AIPlaysAll::StoryProgress progress = AIPlaysAll::story_progress();
        if (progress.running){
            AIPlaysAll::story_progress_step(progress.step, progress.step_count, text);
        }

        if (m_heal || hp_is_low()){
            heal();
        }
        look_around();
        m_way = m_ways.pick();
        tell("round " + std::to_string(m_rounds + 1) + " to catch a Pokemon, " + m_ways.text(*m_way) + ".");
        const size_t caught_before = m_caught;
        const size_t battles_before = m_catch_battles;
        const WallClock round_start = current_time();
        round(&m_ways.walk(*m_way));
        m_ways.done(*m_way, m_catch_battles - battles_before, current_time() - round_start);
        m_way.reset();
        m_rounds++;

        if (m_caught == caught_before){
            if (m_out_of_balls && m_balls_since_save > 0){
                throw_and_log<OperationFailedException>(
                    m_env.logger(), ErrorReportMode::NO_ERROR_REPORT,
                    "All Poke Balls were thrown at " + m_place.name + " without a catch."
                );
            }
            if (m_out_of_balls){
                stop_catching("there are no Poke Balls in the bag");
            }
            if (++rounds_without >= m_settings.rounds_without_catch){
                stop_catching("it caught nothing in " + std::to_string(rounds_without) + " rounds");
            }
            continue;
        }

        rounds_without = 0;
        const size_t now = read_party_size().value_or(party + 1);
        tell("the party has " + std::to_string(now) + " Pokemon now.", COLOR_GREEN);
        if (now > party){
            party = now;
        }else if (++not_in_party >= 2){
            stop_catching("what it catches does not come into the party, but into the Boxes");
        }
        m_out_of_balls = false;
        save();
    }

    heal();
    round(nullptr, true);
    save_here();
}

std::vector<std::string> Training::catch_wanted(const StoryWanted& wanted){
    m_catching = true;
    find_pokecenters();
    m_wanted = &wanted;
    for (size_t rounds = 0; rounds < m_settings.rounds_without_catch && !has_goal() && !m_out_of_balls; rounds++){
        if (rounds > 0){
            heal();
            round(nullptr);
        }
        if (!m_place.walks.front().go_to_start){
            look_around();
        }
        m_way = m_ways.pick();
        std::string names;
        for (const std::string& goal : wanted.goals){
            names += (names.empty() ? "" : " or ") + goal;
        }
        tell("looking for " + names + ", " + m_ways.text(*m_way) + ".");
        const size_t battles_before = m_catch_battles;
        const WallClock round_start = current_time();
        round(&m_ways.walk(*m_way));
        m_ways.done(*m_way, m_catch_battles - battles_before, current_time() - round_start);
        m_way.reset();
        m_rounds++;
    }
    heal();
    round(nullptr, true);
    save_here();
    return m_caught_wanted;
}

bool Training::has_goal() const{
    return m_wanted != nullptr && std::any_of(m_caught_wanted.begin(), m_caught_wanted.end(), [this](const std::string& slug){
        return std::find(m_wanted->goals.begin(), m_wanted->goals.end(), slug) != m_wanted->goals.end();
    });
}

std::string Training::wanted_opponent(){
    std::set<std::string> names;
    try{
        names = read_singles_opponent(m_env.program_info(), m_console, m_context, m_settings.language);
    }catch (OperationFailedException& e){
        tell("the name of the wild Pokemon cannot be read. " + e.message(), COLOR_ORANGE);
        return "";
    }
    for (const std::vector<std::string>* list : {&m_wanted->goals, &m_wanted->also}){
        for (const std::string& slug : *list){
            const bool has_it = std::find(m_caught_wanted.begin(), m_caught_wanted.end(), slug) != m_caught_wanted.end();
            if (names.find(slug) != names.end() && !has_it){
                return slug;
            }
        }
    }
    tell("a wild " + (names.empty() ? std::string("Pokemon without a name that can be read") : *names.begin()) + ", not one to catch.");
    return "";
}

void Training::catch_battle(){
    std::string wanted;
    if (m_wanted != nullptr){
        wanted = wanted_opponent();
        if (wanted.empty()){
            //  Beaten, else the next ball lands on the same one.
            win_by_mashing();
            return;
        }
    }
    m_catch_battles++;
    tell("a wild Pokemon. Throwing balls at it, at most " + std::to_string(m_settings.balls_per_battle) + ".");
    size_t thrown = 0;
    std::optional<CatchResult> result;
    DeadlineWatcher deadline(current_time() + std::chrono::minutes(1) + m_settings.balls_per_battle * std::chrono::seconds(30));
    run_until<ProControllerContext>(
        m_console, m_context,
        [&](ProControllerContext& context){
            result = basic_catcher(
                m_console, context, m_settings.language,
                m_settings.catch_ball, m_settings.balls_per_battle, false,
                [&]{ thrown++; }
            ).result;
        },
        {deadline}
    );
    m_balls_since_save += thrown;

    if (result){
        switch (*result){
        case CatchResult::POKEMON_CAUGHT:
            tell("caught" + (wanted.empty() ? "" : " a " + wanted) + ", with " + std::to_string(thrown) + (thrown == 1 ? " ball." : " balls."), COLOR_GREEN);
            m_caught++;
            if (!wanted.empty()){
                m_caught_wanted.emplace_back(wanted);
            }
            return;
        case CatchResult::POKEMON_FAINTED:
            tell("the wild Pokemon is gone.", COLOR_ORANGE);
            return;
        case CatchResult::OWN_FAINTED:
            throw_and_log<OperationFailedException>(
                m_env.logger(), ErrorReportMode::NO_ERROR_REPORT,
                "The first Pokemon fainted while the program threw balls at a wild one."
            );
        case CatchResult::OUT_OF_BALLS:
            m_out_of_balls = true;
            break;
        default:
            break;
        }
    }else if (thrown == 0){
        m_out_of_balls = true;
    }
    tell(
        m_out_of_balls
            ? "there is no Poke Ball left. Running away."
            : "not caught after " + std::to_string(thrown) + (thrown == 1 ? " ball" : " balls") + ". Running away.",
        COLOR_ORANGE
    );
    run_from_battle(m_console, m_context);
}

void Training::stop_catching(const std::string& why){
    throw_and_log<FatalProgramException>(
        m_env.logger(), ErrorReportMode::NO_ERROR_REPORT,
        "The story goes to a base of Team Star now, and nobody gets in there with fewer than " + std::to_string(TEAM_STAR_PARTY) + " Pokemon. "
        "The program catches wild ones for that at the Pokemon Center of " + m_place.name + ", but " + why + ".\n"
        "Put them in the party behind your starter yourself: catch them (the Pokemon Center sells Poke Balls), or take them out of the Boxes. "
        "Then save the game at this Pokemon Center and start again.",
        m_console
    );
}


void Training::heal(){
    tell("healing at the Pokemon Center.");
    if (m_heal_at_story){
        round(nullptr, true);
    }
    bool looked = true;     //  After the last flight.
    for (size_t tries = 1;; tries++){
        try{
            heal_at_pokecenter(m_env.program_info(), m_console, m_context);
            break;
        }catch (OperationFailedException& e){
            tell("that failed. " + e.message(), COLOR_ORANGE);
            press_Bs_to_back_to_overworld(m_env.program_info(), m_console, m_context);
            looked = tries % 2 == 0;
            if (!looked){
                //  Once more at the same desk.
                m_look_after_flight = false;
                try{
                    round(nullptr, m_heal_at_story);
                }catch (...){
                    m_look_after_flight = true;
                    throw;
                }
                m_look_after_flight = true;
            }else if (tries > 2 || !train_at_next_pokecenter()){
                throw;
            }
        }
    }
    //  Back from the desk.
    pbf_move_left_joystick(m_context, {0, -1}, 800ms, 400ms);
    m_context.wait_for_all_requests();
    if (m_heal_at_story || !looked){
        round(nullptr);
    }
    m_hp.clear();
    m_heal = false;
    m_rounds_since_heal = 0;
}

//  At some of them the player lands behind the building, and nobody answers there.
bool Training::train_at_next_pokecenter(){
    if (m_place.go_to_other_desk){
        if (!m_place.go_to_other_desk()){
            return false;
        }
        tell("nobody can be asked here. Healing at another Pokemon Center.", COLOR_ORANGE);
        round(nullptr);
        return true;
    }
    if (m_settings.can_go_elsewhere && is_away() && !m_heal_at_story){
        tell("nobody can be asked here. Healing where the story is.", COLOR_ORANGE);
        m_heal_at_story = true;
        round(nullptr, true);
        return true;
    }
    if (!m_story || is_away()){
        return false;
    }
    tell("nobody can be asked here. Going on at the next Pokemon Center, and back here to save.", COLOR_ORANGE);
    for (size_t nth = 0;; nth++){
        m_home = next_pokecenter(*m_story, nth);
        m_here.within = AROUND_POKECENTER;
        m_here.anywhere = false;
        m_check_landing = true;
        try{
            round(nullptr);
            break;
        }catch (OperationFailedException& e){
            //  Maybe the player has not been there yet, and then it is not on the map.
            tell("the player cannot get there. " + e.message(), COLOR_ORANGE);
            if (nth >= 2){
                m_home = m_story;
                throw;
            }
            press_Bs_to_back_to_overworld(m_env.program_info(), m_console, m_context);
        }
    }
    //  None of the ways that the story knows.
    StoryTrainingPlace place = m_place;
    place.walks.clear();
    m_ways = StoryTrainingWays(place);
    m_way.reset();
    return true;
}

void Training::save(){
    if (!is_away()){
        save_here();
        return;
    }
    round(nullptr, true);
    save_here();
    round(nullptr);
}
void Training::save_here(){
    save_game_from_overworld(m_env.program_info(), m_console, m_context);
    m_last_save = current_time();
    m_saved = true;
    m_balls_since_save = 0;
    tell("saved.");
}


bool Training::hp_is_low() const{
    const double hp = m_hp.last_known_value();
    return hp > 0 && hp < m_settings.heal_below;
}

bool Training::has_sound(){
    if (!m_has_sound){
        //  The detectors tell it after 10 seconds.
        if (current_time() - m_start < std::chrono::seconds(12)){
            return true;
        }
        try{
            m_sensors.throw_if_no_sound();
            m_has_sound = true;
        }catch (UserSetupError&){
            m_has_sound = false;
            tell("no sound of the game, so a shiny in a battle would not be noticed. The program runs from battles.", COLOR_ORANGE);
        }
    }
    return *m_has_sound;
}


}


//  As the quests of the Blueberry Academy do.
void throw_ball_and_walk(ProControllerContext& context, Milliseconds stride){
    ssf_press_button(context, BUTTON_ZR, 0ms, 1600ms);
    ssf_press_button(context, BUTTON_ZL, 800ms, 400ms);
    ssf_press_button(context, BUTTON_ZL, 1200ms, 400ms);
    pbf_wait(context, 4000ms);
    pbf_move_left_joystick(context, {0, +1}, stride, 400ms);
    context.wait_for_all_requests();
}

std::vector<std::string> catch_wanted(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    AutoStoryStats& stats,
    const StoryWanted& wanted,
    const StoryTrainingPlace& place,
    const StoryTrainingSettings& settings,
    bool& out_of_balls
){
    if (wanted.goals.empty() || settings.language == Language::None || place.walks.empty()){
        throw InternalProgramError(&env.logger(), PA_CURRENT_FUNCTION, "Catching without a place, a name or a language.");
    }
    context.wait_for_all_requests();
    //  The level does not matter here.
    const std::function<std::optional<int>()> no_level = []{ return std::nullopt; };
    Training training(env, context, stats, 100, no_level, place, settings);
    const std::vector<std::string> caught = training.catch_wanted(wanted);
    out_of_balls = training.is_out_of_balls();
    return caught;
}

bool train_lead_to_level(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    AutoStoryStats& stats,
    int level,
    const std::function<std::optional<int>()>& read_level,
    const StoryTrainingPlace& place,
    const StoryTrainingSettings& settings
){
    if (level < 1 || level > 100 || !read_level || place.walks.empty()){
        throw InternalProgramError(&env.logger(), PA_CURRENT_FUNCTION, "Training without a place, a goal or a way to read the level.");
    }
    context.wait_for_all_requests();
    return Training(env, context, stats, level, read_level, place, settings).run();
}

void catch_for_party(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    AutoStoryStats& stats,
    size_t party, size_t wanted,
    const std::function<std::optional<size_t>()>& read_party_size,
    const StoryTrainingPlace& place,
    const StoryTrainingSettings& settings
){
    if (wanted > 6 || !read_party_size || place.walks.empty()){
        throw InternalProgramError(&env.logger(), PA_CURRENT_FUNCTION, "Catching without a place or a way to read the party.");
    }
    context.wait_for_all_requests();
    //  The level does not matter here.
    const std::function<std::optional<int>()> no_level = []{ return std::nullopt; };
    Training(env, context, stats, 100, no_level, place, settings).catch_until(party, wanted, read_party_size);
}


//
//  Tests
//

namespace{

class Test_StoryTrainingWatch : public UnitTest{
public:
    Test_StoryTrainingWatch() : UnitTest("PokemonSV::AutoStory - when a training goes on, and when it stops") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        using std::chrono::minutes;
        const WallClock start = current_time();
        StoryTrainingSettings settings;
        settings.time_limit = minutes(200);

        StoryTrainingWatch watch(20, settings, start);
        if (!watch.time_to_read(start) || !watch.is_doubtful(12) || watch.read(12, start) || watch.reached()){
            return "The first level.";
        }
        if (watch.time_to_read(start + minutes(3)) || !watch.time_to_read(start + minutes(4))){
            return "When to read the level.";
        }
        if (watch.is_doubtful(12) || watch.is_doubtful(14) || !watch.is_doubtful(11) || !watch.is_doubtful(16) || !watch.is_doubtful(20)){
            return "Which level needs a second look.";
        }
        if (!watch.read(13, start + minutes(10)) || watch.level_text(7) !=
            "Level 13 of 20 after 10m 0s (this level: 10m 0s, 7 knock-outs so far). At this pace at least 1h 10m to go."
        ){
            return "A new level: " + watch.level_text(7);
        }
        //  Back at the last save it is level 12 again: no new level, also when it is 13 again.
        watch.went_back();
        if (watch.read(12, start + minutes(20)) || watch.read(13, start + minutes(30)) || !watch.stop_reason(start + minutes(54)).empty()){
            return "Levels after a reset.";
        }
        if (watch.stop_reason(start + minutes(55)) != "there was no new level for 45m 0s"){
            return "No new level: " + watch.stop_reason(start + minutes(55));
        }
        {
            //  A high level takes long, but there are knock-outs. The same number again is no win.
            StoryTrainingWatch slow = watch;
            slow.won(5, start + minutes(50));
            slow.won(5, start + minutes(80));
            if (!slow.stop_reason(start + minutes(94)).empty() || slow.stop_reason(start + minutes(95)).empty()){
                return "A slow level with knock-outs.";
            }
            StoryTrainingSettings long_settings;
            StoryTrainingWatch never(90, long_settings, start);
            never.won(1000, start + minutes(359));
            if (!never.stop_reason(start + minutes(359)).empty() || never.stop_reason(start + minutes(360)).empty()){
                return "Knock-outs, but never a level.";
            }
        }
        {
            //  Away from the story, a slow place is left. Not in the first hour.
            StoryTrainingSettings elsewhere;
            elsewhere.least_wins_per_hour = 25;
            StoryTrainingWatch few(90, elsewhere, start);
            few.won(20, start + minutes(59));
            if (!few.stop_reason(start + minutes(59)).empty() || few.stop_reason(start + minutes(60)) != "there were only 20 wins in 1h 0m"){
                return "Too few knock-outs: " + few.stop_reason(start + minutes(60));
            }
            few.won(51, start + minutes(119));
            if (!few.stop_reason(start + minutes(120)).empty() || few.stop_reason(start + minutes(130)).empty()){
                return "Enough knock-outs, and then too few.";
            }
        }
        for (size_t c = 0; c < 4; c++){
            watch.not_read();
        }
        if (!watch.stop_reason(start + minutes(31)).empty() || !watch.time_to_read(start + minutes(31))){
            return "Four times not read.";
        }
        watch.not_read();
        if (watch.stop_reason(start + minutes(31)).empty()){
            return "Five times not read.";
        }
        if (!watch.read(14, start + minutes(32)) || !watch.stop_reason(start + minutes(33)).empty()){
            return "Read again.";
        }
        for (size_t c = 0; c < 6; c++){
            watch.went_back();
        }
        if (watch.stop_reason(start + minutes(33)).empty()){
            return "Six times back to the last save.";
        }
        watch.read(20, start + minutes(199));
        if (!watch.reached() || !watch.stop_reason(start + minutes(199)).empty() || watch.stop_reason(start + minutes(200)).empty()){
            return "The end.";
        }
        return true;
    }
};

class Test_StoryEvolution : public UnitTest{
public:
    Test_StoryEvolution() : UnitTest("PokemonSV::AutoStory - a training lets the starter evolve") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        {
            StoryEvolution evolution({36, 16}, 3, 2);
            if (evolution.due() || evolution.read(13, false) || evolution.due() || evolution.read(14, false) || evolution.due()){
                return "Long before it.";
            }
            if (evolution.read(15, false) || !evolution.due() || evolution.round_done(1) || evolution.read(15, true) || !evolution.due()){
                return "One level before it.";
            }
            if (!evolution.read(16, true) || evolution.due()){
                return "It evolved.";
            }
            if (evolution.read(17, true) || evolution.read(34, false) || evolution.due() || evolution.read(35, false) || !evolution.due()){
                return "The second one.";
            }
            if (evolution.round_done(1) || evolution.round_done(2) || !evolution.round_done(1) || evolution.due() || evolution.round_done(0)){
                return "When it gives up.";
            }
        }
        {
            //  Nothing to battle there, or it loses.
            StoryEvolution evolution({16, 36}, 30, 6);
            evolution.read(15, false);
            if (evolution.round_done(0) || evolution.round_done(3) || evolution.lost() || evolution.lost() || !evolution.lost() || evolution.due()){
                return "Rounds without a win.";
            }
        }
        {
            //  Let's Go went past the level.
            StoryEvolution evolution({16, 36}, 3, 2);
            if (evolution.read(14, false) || evolution.read(16, false) || !evolution.due() || !evolution.read(17, true) || evolution.due()){
                return "Past the level.";
            }
        }
        for (int level : {16, 17, 36, 40}){
            StoryEvolution evolution({16, 36}, 3, 2);
            if (evolution.read(level, false) || evolution.due() != (level == 16 || level == 36)){
                return "It starts at level " + std::to_string(level) + ".";
            }
        }
        return true;
    }
};

class Test_StoryTrainingWays : public UnitTest{
public:
    Test_StoryTrainingWays() : UnitTest("PokemonSV::AutoStory - a training finds out which way to walk") {}

    static std::string norths(const StoryTrainingWays& ways){
        std::string text;
        for (size_t c = 0; c < ways.size(); c++){
            for (const StoryTrainingLeg& leg : ways.walk(c).legs){
                text += (text.empty() ? "" : " ") + tostr_fixed(leg.north, 2);
            }
        }
        return text;
    }

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        using std::chrono::seconds;
        {
            //  As on a Switch at South Province (Area Two): 3.93 leads into the desk.
            StoryTrainingWays ways(make_place("", 1, 1, 2, {{{{0.14, 12}}, nullptr}, {{{3.93, 12}}, nullptr}}, OPEN_COUNTRY));
            if (ways.has_landed() || ways.size() != 2 || ways.pick() != 0){
                return "Before it has landed.";
            }
            ways.landed(0.91);
            ways.landed(3);
            if (!ways.has_landed() || norths(ways) != "0.14 0.91 1.51 2.11 5.99"){
                return "Around the desk: " + norths(ways);
            }
            if (ways.text(0) != "way 1 of 5 (north at 0.14), for the first time"){
                return ways.text(0);
            }

            //  Each one gets a turn, and then the best one goes on.
            const uint64_t wins[] = {1, 0, 0, 3, 0};
            size_t turns[5] = {};
            for (size_t c = 0; c < 40; c++){
                const size_t way = ways.pick();
                turns[way]++;
                ways.done(way, wins[way], seconds(80));
            }
            if (turns[0] != 1 || turns[1] != 1 || turns[2] != 1 || turns[3] != 36 || turns[4] != 1){
                return "The best way.";
            }
            if (ways.text(3) != "way 4 of 5 (north at 2.11), 108 wins in 36 rounds so far"){
                return ways.text(3);
            }
        }
        {
            //  A good way that goes wrong: others first, but it is not lost.
            StoryTrainingWays ways(make_place("", 1, 1, 2, {{{{1, 12}}, nullptr}, {{{2, 12}}, nullptr}}));
            ways.done(0, 4, seconds(80));
            if (ways.pick() != 1){
                return "The second way.";
            }
            ways.done(1, 0, seconds(80));
            if (ways.pick() != 0){
                return "The first way.";
            }
            ways.failed(0);
            if (ways.pick() != 1){
                return "After a reset.";
            }
            for (size_t c = 0; c < 5; c++){
                ways.done(1, 0, seconds(80));
            }
            if (ways.pick() != 0){
                return "The other way gives nothing.";
            }
        }
        {
            //  A town. A walk of two parts keeps the first one.
            StoryTrainingWays ways(make_place("", 1, 1, 2, {{{{6.2, 14}}, nullptr}, {{{0, 4}, {0.29, 8}}, nullptr}}));
            ways.landed(0.2);
            if (norths(ways) != "6.20 0.00 0.29 0.32 5.80 0.00 0.69 0.00 6.17"){
                return "A town: " + norths(ways);
            }
            StoryTrainingWays into_the_desk(make_place("", 1, 1, 2, {{{{3, 14}}, nullptr}}));
            into_the_desk.landed(0.2);
            if (norths(into_the_desk) != "0.20 0.80 5.88"){
                return "A town, into the desk: " + norths(into_the_desk);
            }
        }
        {
            //  With a way of its own to the start, the desk does not matter.
            const StoryTrainingWalk walk{{{3, 13}}, [](SingleSwitchProgramEnvironment&, ProControllerContext&){}};
            StoryTrainingWays ways(make_place("", 1, 1, 2, {walk}));
            ways.landed(0.2);
            if (norths(ways) != "3.00"){
                return "A start of its own: " + norths(ways);
            }
        }
        return true;
    }
};

class Test_StoryTrainingDetour : public UnitTest{
public:
    Test_StoryTrainingDetour() : UnitTest("PokemonSV::AutoStory - a training walks around what is in the way") {}

    //  L and R: a step to that side, A: ahead. In lower case the player stood still.
    static std::string walk(const std::function<bool(char side, size_t step)>& is_free, size_t steps = 20){
        StoryTrainingDetour detour;
        std::string text;
        for (size_t step = 0; step < steps && !detour.gave_up(); step++){
            const char side = detour.turn() == 0 ? 'A' : detour.turn() > 0 ? 'L' : 'R';
            const bool moved = is_free(side, step);
            text += moved ? side : (char)(side + 'a' - 'A');
            const double before = detour.turn();
            //  On a line of its own: in one comparison, each compiler has its own order.
            const bool told = detour.stepped(!moved);
            if (told != (detour.gave_up() || detour.turn() != before)){
                return text + " turned without a word";
            }
        }
        return text + (detour.gave_up() ? " gave up" : "");
    }

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        TEST_RESULT_COMPONENT_EQUAL_STR(walk([](char, size_t){ return true; }, 5), std::string("AAAAA"), "nothing");
        TEST_RESULT_COMPONENT_EQUAL_STR(
            walk([](char, size_t step){ return step != 2; }, 8), std::string("AAaLLAAA"), "a rock"
        );
        {
            //  A wall, open after four steps to the left.
            size_t left = 0;
            auto is_free = [&](char side, size_t){
                left += side == 'L';
                return side != 'A' || left >= 4;
            };
            TEST_RESULT_COMPONENT_EQUAL_STR(walk(is_free, 9), std::string("aLLaLLAAA"), "a wall");
        }
        {
            //  A corner to the left after three steps: back past where it began.
            int at = 0;
            auto is_free = [&](char side, size_t){
                if (side == 'A'){
                    return at < -1;
                }
                if (side == 'L' && at == 3){
                    return false;
                }
                at += side == 'L' ? 1 : -1;
                return true;
            };
            TEST_RESULT_COMPONENT_EQUAL_STR(walk(is_free, 14), std::string("aLLaLlRRRRRAAA"), "a corner");
        }
        TEST_RESULT_COMPONENT_EQUAL_STR(walk([](char, size_t){ return false; }), std::string("alr gave up"), "locked in");
        TEST_RESULT_COMPONENT_EQUAL_STR(
            walk([](char side, size_t){ return side != 'A'; }, 40), std::string("aLLaLLaLLaRRRRRRRRaRRaRRa gave up"), "a long wall"
        );
        return true;
    }
};

class Test_StoryStoodStill : public ImageUnitTest{
public:
    Test_StoryStoodStill(const std::string& image)
        : ImageUnitTest("PokemonSV::AutoStory - whether the player stood still - " + image, {image})
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES;
    }

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope, const std::vector<ImageRGB32>& images
    ) const override{
        const ImageRGB32& before = images[0];
        const double scale = (double)before.width() / 1920;
        TEST_RESULT_COMPONENT_EQUAL_STR(story_player_stood_still(before, before), true, "the same picture");
        TEST_RESULT_COMPONENT_EQUAL_STR(story_player_stood_still(before, ImageRGB32()), false, "no picture");

        //  A Pokemon walks by, also on the minimap.
        ImageRGB32 after = before.copy();
        fill(after, 100 * scale, 400 * scale, 500 * scale, 400 * scale);
        fill(after, 1690 * scale, 850 * scale, 40 * scale, 40 * scale);
        TEST_RESULT_COMPONENT_EQUAL_STR(story_player_stood_still(before, after), true, "a Pokemon");

        //  A step on foot moves the minimap by a good 10 pixels, and with it the ground.
        after = before.copy();
        move_down(after, before, 1622 * scale, 781 * scale, 236 * scale, 236 * scale, 10 * scale);
        TEST_RESULT_COMPONENT_EQUAL_STR(story_player_stood_still(before, after), false, "a step");
        return true;
    }

private:
    static void fill(ImageRGB32& image, double x0, double y0, double width, double height){
        for (size_t y = (size_t)y0; y < (size_t)(y0 + height); y++){
            for (size_t x = (size_t)x0; x < (size_t)(x0 + width); x++){
                image.pixel(x, y) = 0xffe040c0;
            }
        }
    }
    static void move_down(
        ImageRGB32& image, const ImageRGB32& from, double x0, double y0, double width, double height, double by
    ){
        for (size_t y = (size_t)(y0 + by); y < (size_t)(y0 + height); y++){
            for (size_t x = (size_t)x0; x < (size_t)(x0 + width); x++){
                image.pixel(x, y) = from.pixel(x, y - (size_t)by);
            }
        }
    }
};

class Test_StoryTrainingPace : public UnitTest{
public:
    Test_StoryTrainingPace() : UnitTest("PokemonSV::AutoStory - how long a step of the training waits") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        StoryTrainingPace pace(4000ms);
        if (pace.wait() != 1240ms){
            return "At the start.";
        }
        for (Milliseconds after : {500ms, 1420ms, 1020ms, 1760ms, 600ms}){
            pace.first_knockout(after);
        }
        if (pace.wait() != 800ms){
            return "Fast knock-outs.";
        }
        pace.first_knockout(5900ms);
        if (pace.wait() != 4000ms){
            return "A slow one.";
        }
        for (size_t c = 0; c < 5; c++){
            pace.first_knockout(1000ms);
        }
        if (pace.wait() > 1000ms){
            return "Fast again.";
        }
        return true;
    }
};

class Test_StoryTrainingLowHp : public UnitTest{
public:
    Test_StoryTrainingLowHp() : UnitTest("PokemonSV::AutoStory - a training goes on with little HP while it wins") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        {
            StoryTrainingLowHp low(3, 24);
            if (!low.is_worth_it() || !low.text().empty()){
                return "At the start.";
            }
            if (!low.go_on(false) || !low.go_on(false) || !low.go_on(true) || !low.go_on(false) || !low.go_on(false) || low.go_on(false)){
                return "Three misses in a row.";
            }
            if (!low.is_worth_it() || low.text() != " Sent out with little HP: 6 times so far, and 1 times it won."){
                return "After the first round:" + low.text();
            }
            low.start_round();
            if (!low.go_on(false)){
                return "The next round.";
            }
        }
        {
            //  Nothing at all: it stops trying.
            StoryTrainingLowHp low(4, 24);
            size_t rounds = 0;
            for (; low.is_worth_it() && rounds < 100; rounds++){
                low.start_round();
                while (low.go_on(false)){}
            }
            if (rounds != 6){
                return "Tried for " + std::to_string(rounds) + " rounds.";
            }
        }
        {
            //  One in four, as with enough HP.
            StoryTrainingLowHp low(4, 24);
            for (size_t c = 0; c < 200; c++){
                if (!low.go_on(c % 4 == 3)){
                    return "One in four: stopped after " + std::to_string(c + 1) + ".";
                }
            }
        }
        if (StoryTrainingLowHp(0, 24).is_worth_it()){
            return "Turned off.";
        }
        return true;
    }
};

class Test_StoryTrainingPlaces : public UnitTest{
public:
    Test_StoryTrainingPlaces() : UnitTest("PokemonSV::AutoStory - the training places") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        size_t last_checkpoint = 0;
        for (const StoryTrainingPlace& place : story_training_places()){
            if (place.checkpoint <= last_checkpoint || story_training_place(place.checkpoint) != &place){
                return place.name + ": its checkpoint.";
            }
            last_checkpoint = place.checkpoint;
            if (place.lowest_level < 1 || place.highest_level <= place.lowest_level || place.walks.empty()){
                return place.name;
            }
            for (const std::optional<MapPlace>& pokecenter : {place.story_pokecenter, place.pokecenter}){
                if (pokecenter && paldea_distance(*pokecenter, closest_pokecenter(*pokecenter)) > 0.01){
                    return place.name + ": there is no Pokemon Center.";
                }
            }
            if (place.pokecenter && !place.story_pokecenter){
                return place.name + ": where does the story go on?";
            }
            for (const StoryTrainingWalk& walk : place.walks){
                size_t steps = 0;
                for (const StoryTrainingLeg& leg : walk.legs){
                    steps += leg.steps;
                    if (leg.north < 0 || leg.north >= 2 * PI){
                        return place.name + ": a direction.";
                    }
                    if (leg.stride < 500ms || leg.stride > 2000ms){
                        return place.name + ": how far a step goes.";
                    }
                }
                if (steps == 0){
                    return place.name + ": a walk without battles.";
                }
            }
        }
        size_t bases = 0;
        for (size_t checkpoint = 0; checkpoint < 120; checkpoint++){
            const StoryTrainingPlace* place = story_catching_place(checkpoint);
            if (place == nullptr){
                continue;
            }
            bases++;
            if (place->walks.empty()){
                return "Where to catch Pokemon at checkpoint " + std::to_string(checkpoint);
            }
        }
        if (bases != 5){
            return "The bases of Team Star: " + std::to_string(bases);
        }
        return story_training_place(0) == nullptr;
    }
};

}

void add_tests_StoryTraining(UnitTestDatabase& database){
    database.add<Test_StoryTrainingWatch>();
    database.add<Test_StoryEvolution>();
    database.add<Test_StoryTrainingWays>();
    database.add<Test_StoryTrainingDetour>();
    for (const char* image : {"ZeroGateDay_True.png", "ZeroGateNight_True.png", "ZeroGateNightBike_1_True.png"}){
        database.add<Test_StoryStoodStill>(std::string("PokemonSV/OverworldDetector/") + image);
    }
    database.add<Test_StoryTrainingPace>();
    database.add<Test_StoryTrainingLowHp>();
    database.add<Test_StoryTrainingPlaces>();
}


}
}
}
