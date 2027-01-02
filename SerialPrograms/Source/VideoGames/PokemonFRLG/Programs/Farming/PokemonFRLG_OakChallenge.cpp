/*  Professor Oak Challenge
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What it decides is in PokemonFRLG_OakChallengeSession.h. This file is the
 *  program's page, and the session's hands and eyes in the game: all of them
 *  the AutoStory's (its walks, battles, catches, training, nurse, Mart and PC).
 *
 *  Unlike in the AutoStory, nothing is loaded again and retried here: an error
 *  stops the program where it is. After a restart it goes on with what the
 *  table and the party say.
 *
 */

#include <functional>
#include <optional>
#include <set>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Exceptions/ProgramFinishedException.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll/AIPlaysAll_CollectionImport.h"
#include "AIPlaysAll/AIPlaysAll_HuntLog.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "AIPlaysAll/AIPlaysAll_StuckWatch.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryActions.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDex.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMemory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTools.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWords.h"
#include "PokemonFRLG_OakChallenge.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace std::chrono_literals;


OakChallenge_Descriptor::OakChallenge_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:OakChallenge",
        Pokemon::STRING_POKEMON + " FRLG", "Professor Oak Challenge",
        "",
        "Before each gym, register every " + Pokemon::STRING_POKEMON + " that can be had by then. Then beat the gym leader. Up to Misty.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        {
            //  Multi-line OCR (battle text).
            "PaddleOCRDetection",
        }
    )
{}

struct OakChallenge_Descriptor::Stats : public StatsTracker{
    Stats()
        : battles(m_stats["Battles"])
        , level_ups(m_stats["Level-ups"])
        , caught(m_stats["Caught"])
        , evolved(m_stats["Evolved"])
        , losses(m_stats["Losses"])
        , shinies(m_stats["Shinies"])
    {
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Level-ups");
        m_display_order.emplace_back("Caught");
        m_display_order.emplace_back("Evolved");
        m_display_order.emplace_back("Losses", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Shinies", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& level_ups;
    std::atomic<uint64_t>& caught;
    std::atomic<uint64_t>& evolved;
    std::atomic<uint64_t>& losses;
    std::atomic<uint64_t>& shinies;
};

std::unique_ptr<StatsTracker> OakChallenge_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



//  ---- The table

namespace{

const EnumDropdownDatabase<OakStatus>& oak_status_database(){
    static const EnumDropdownDatabase<OakStatus> database{
        {OakStatus::TODO,       "todo",     "To do"},
        {OakStatus::CAUGHT,     "caught",   "Caught"},
        {OakStatus::EVOLVED,    "evolved",  "Evolved"},
        {OakStatus::SKIP,       "skip",     "Skip"},
    };
    return database;
}

const std::string STARTER_ROW = "starter-";

//  The line and the form of a row, in the first part that has it. nullptr: this
//  starter has no such form.
const OakLine* line_of_row(
    const std::vector<OakPart>& parts, const std::string& row, int starter, size_t& form, const OakPart*& part
){
    if (row.rfind(STARTER_ROW, 0) == 0){
        part = &parts.front();
        form = (size_t)(row[STARTER_ROW.size()] - '1');
        for (const OakLine& line : part->lines){
            if (line.starter == starter && form < line.forms.size()){
                return &line;
            }
        }
        return nullptr;
    }
    for (const OakPart& each : parts){
        size_t line = 0;
        if (oak_find(each, row, line, form)){
            part = &each;
            return &each.lines[line];
        }
    }
    return nullptr;
}
std::string species_of_row(const std::vector<OakPart>& parts, const std::string& row, int starter){
    size_t form = 0;
    const OakPart* part = nullptr;
    const OakLine* line = line_of_row(parts, row, starter, form, part);
    return line == nullptr ? std::string() : std::string(line->forms[form].slug);
}

//  The stages of all parts, one after the other: the option "Where the
//  challenge is" has their numbers.
size_t number_of_stage(size_t part, size_t stage){
    size_t ret = stage;
    for (size_t p = 0; p < part; p++){
        ret += oak_challenge_parts()[p].stages.size();
    }
    return ret;
}
void stage_of_number(size_t number, size_t& part, size_t& stage){
    const std::vector<OakPart>& parts = oak_challenge_parts();
    part = 0;
    while (part + 1 < parts.size() && number >= parts[part].stages.size()){
        number -= parts[part].stages.size();
        part++;
    }
    stage = std::min(number, parts[part].stages.size() - 1);
}
const IntegerEnumDropdownDatabase& stage_database(){
    static const IntegerEnumDropdownDatabase database = []{
        IntegerEnumDropdownDatabase ret;
        size_t number = 0;
        for (const OakPart& part : oak_challenge_parts()){
            for (const OakStage& stage : part.stages){
                ret.add(number++, stage.slug, stage.where);
            }
        }
        return ret;
    }();
    return database;
}

}

OakChallengeRow::OakChallengeRow(std::string slug, OakStatus first_status)
    : StaticTableRow(std::move(slug))
    , species(LockMode::LOCK_WHILE_RUNNING, "")
    , source(LockMode::LOCK_WHILE_RUNNING, "")
    , battles(LockMode::LOCK_WHILE_RUNNING, "")
    , time(LockMode::LOCK_WHILE_RUNNING, "")
    , status(oak_status_database(), LockMode::LOCK_WHILE_RUNNING, first_status)
{
    PA_ADD_STATIC(species);
    PA_ADD_STATIC(source);
    PA_ADD_STATIC(battles);
    PA_ADD_STATIC(time);
    add_option(status, "Status");
}

OakChallengeTable::OakChallengeTable(const std::vector<OakPart>& parts)
    : StaticTableOption(
        "<b>Progress:</b><br>What is registered in the Pokedex. The program keeps this up to date, also after a new "
        "game: at the start, what is neither in the party nor in the PC goes back to \"To do\". Set a row to "
        "\"Skip\" to leave it out, for example one that you had and released. Before Misty there are two Moon "
        "Stones for four species: Wigglytuff and Clefable are on \"Skip\" for that.",
        LockMode::LOCK_WHILE_RUNNING
    )
    , m_parts(parts)
{
    std::set<std::string> rows;
    for (const OakPart& part : parts){
        for (const OakLine& line : part.lines){
            for (size_t f = 0; f < line.forms.size(); f++){
                const std::string slug = line.starter >= 0
                    ? STARTER_ROW + std::to_string(f + 1)
                    : std::string(line.forms[f].slug);
                if (rows.insert(slug).second){
                    add_row(std::make_unique<OakChallengeRow>(slug, oak_first_status(slug)));
                }
            }
        }
    }
    finish_construction();
    show_starter(0);
}

std::vector<std::string> OakChallengeTable::make_header() const{
    return {"Species", "From", "Battles (about)", "Time (about)", "Status"};
}

void OakChallengeTable::show_starter(int starter){
    for (StaticTableRow* each : table()){
        OakChallengeRow& row = static_cast<OakChallengeRow&>(*each);
        size_t form = 0;
        const OakPart* part = nullptr;
        const OakLine* line = line_of_row(m_parts, row.slug(), starter, form, part);
        if (line == nullptr){
            continue;
        }
        row.species.set_text(line->forms[form].name);
        if (form > 0){
            if (line->forms[form].stone){
                row.source.set_text("Moon Stone");
                continue;
            }
            const int battles = oak_battles_for(*part, *line, form);
            row.source.set_text("Level " + std::to_string(line->forms[form].level));
            row.battles.set_text(std::to_string(battles));
            row.time.set_text(oak_duration(battles));
            continue;
        }
        std::string from = line->starter >= 0 ? "Your starter" : "";
        for (const OakStage& stage : part->stages){
            for (const OakPlace& place : stage.places){
                for (const std::string& slug : place.species){
                    if (slug == line->forms[0].slug && from.empty()){
                        from = place.name;
                        if (line->version != OakVersion::BOTH){
                            from += std::string(" (") + oak_version_name(line->version) + ")";
                        }
                    }
                }
            }
        }
        row.source.set_text(from);
    }
}

OakTable OakChallengeTable::read(int starter) const{
    OakTable ret;
    for (const StaticTableRow* each : table()){
        const OakChallengeRow& row = static_cast<const OakChallengeRow&>(*each);
        const std::string slug = species_of_row(m_parts, row.slug(), starter);
        if (!slug.empty()){
            ret.set(slug, row.status);
        }
    }
    return ret;
}

void OakChallengeTable::write(const OakTable& progress, int starter){
    for (StaticTableRow* each : table()){
        OakChallengeRow& row = static_cast<OakChallengeRow&>(*each);
        const std::string slug = species_of_row(m_parts, row.slug(), starter);
        if (!slug.empty()){
            row.status.set(progress.get(slug));
        }
    }
}



//  ---- The session in the game

namespace{

class OakGame : public OakChallengeIO{
public:
    OakGame(
        StoryRuntime& rt, bool hit_first,
        std::function<void(const OakState&)> keep,
        std::function<void()> on_numbers, std::function<void()> on_progress, std::function<bool()> stop
    )
        : m_rt(rt)
        , m_parts(oak_challenge_parts())
        , m_script(&m_parts.front().script())
        , m_hit_first(hit_first)
        , m_keep(std::move(keep))
        , m_on_numbers(std::move(on_numbers))
        , m_on_progress(std::move(on_progress))
        , m_stop(std::move(stop))
    {
        m_rt.on_battle = [this]{ battle_over(); };
    }
    ~OakGame(){
        m_rt.on_battle = nullptr;
    }

    virtual void begin() override{
        for (int look = 0; !at_a_nurse(); look++){
            if (look >= 2){
                throw UserSetupError(
                    m_rt.console,
                    "The player does not stand in front of a nurse. Start in the Pokemon Center of Viridian City (or "
                    "of a later town, see the page), in front of the nurse, facing her."
                );
            }
            pbf_wait(m_rt.context, 1000ms);
            m_rt.context.wait_for_all_requests();
        }
        m_rt.facing = DPAD_UP;
    }

    //  Inside, every Pokemon Center looks the same. Outside it shows which one it
    //  is.
    virtual std::string town() override{
        struct Door{
            const OakPart* part;
            const OakStage* stage;
            int32_t out;
            int32_t in;
        };
        std::vector<Door> doors;
        std::set<std::string> towns;
        for (const OakPart& part : m_parts){
            for (const OakStage& stage : part.stages){
                if (!towns.insert(stage.town).second){
                    continue;
                }
                const StorySegment& segment = find_segment(stage.door_segment);
                std::vector<int32_t> legs;
                for (size_t s = 0; s < segment.step_count; s++){
                    const StoryStep& step = m_script->step(segment, s);
                    if (step.type == StepType::WALK){
                        legs.push_back(step.leg);
                    }
                }
                doors.push_back({&part, &stage, legs.at(0), legs.at(1)});
            }
        }
        const Door* here = nullptr;
        guarded([&]{
            //  The way to the door is the same in all of them.
            walk(doors.front().part->script(), doors.front().out);
            //  (The map's name shows for some seconds after a door.)
            for (int look = 0; look < 4 && here == nullptr; look++){
                if (look > 0){
                    pbf_wait(m_rt.context, 1500ms);
                    m_rt.context.wait_for_all_requests();
                }
                AutoStoryScroll::Screen screen;
                if (!story_take_picture(m_rt, screen)){
                    continue;
                }
                for (const Door& door : doors){
                    const StoryScript& script = door.part->script();
                    const StoryLeg& leg = script.leg(door.in);
                    const AutoStoryPlace::Place place = AutoStoryPlace::find_place(
                        screen, script.map_names[leg.start_map], leg.start_x, leg.start_y
                    );
                    m_rt.console.log("Is this " + script.leg_start(leg) + "? " + place.summary());
                    if (place.clear && place.x == 0 && place.y == 0){
                        here = &door;
                        break;
                    }
                }
            }
            if (here == nullptr){
                fail(
                    "The place outside the Pokemon Center is not recognized. The program starts in the Pokemon Center "
                    "of Viridian City, or in that of a later town of the challenge (see the page)."
                );
            }
            walk(here->part->script(), here->in);
            //  A heal: from here on a loss brings the player back to this nurse.
            story_heal(m_rt, here->stage->town, true);
        });
        return here->stage->town;
    }

    virtual std::vector<OakMember> read_party() override{
        std::vector<OakMember> party;
        guarded([&]{
            const int count = story_party_count(m_rt);
            for (int slot = 1; slot <= count; slot++){
                party.push_back(look_at_slot(slot));
            }
        });
        const int starter = oak_starter_in(m_parts.front(), party);
        for (const OakMember& member : party){
            size_t line = 0;
            size_t form = 0;
            if (starter >= 0 && oak_find(m_parts.front(), member.slug, line, form) &&
                m_parts.front().lines[line].starter == starter
            ){
                //  (The PC never takes this one.)
                set_starter(member);
                break;
            }
        }
        return party;
    }
    virtual OakMember read_slot(int slot) override{
        OakMember member;
        guarded([&]{ member = look_at_slot(slot); });
        return member;
    }
    virtual void swap(int a, int b) override{
        guarded([&]{ story_swap_party(m_rt, a, b); });
        another_lead();
    }

    virtual OakPurchase buy_balls(const OakStage& stage, int count, int keep) override{
        OakPurchase ret;
        go(stage.balls_segment, [&](const StoryStep& step){
            for (const std::string& item : stage.sells){
                //  ("sparkles in a red color", "A nugget of pure gold that
                //  gives off a lustrous gleam")
                story_sell(
                    m_rt, item == "STAR PIECE" ? "red color|pretty gem" : "pure gold|lustrous", item, step.label
                );
            }
            m_rt.money_seen = -1;
            story_buy(m_rt, (int)step.p0, count, "Poke Ball", 0, false, keep);
            ret.money = m_rt.money_seen;
            //  (Without a reading of the money it buys as far as that goes, and
            //  does not know how far that was.)
            ret.bought = m_rt.money_seen >= 0 ? m_rt.balls_bought : keep > 0 ? 0 : -1;
        });
        m_rt.no_balls = false;
        return ret;
    }

    virtual OakTrip catch_at(
        const OakPlace& place, const std::vector<std::string>& species, const std::vector<std::string>& more,
        const OakMember& starter
    ) override{
        set_starter(starter);
        const bool hit = m_hit_first && hit_is_safe(place, starter);
        if (m_hit_first && !hit){
            m_rt.console.log(
                "A hit of the starter could make the wild Pokemon there faint: only balls.", COLOR_ORANGE
            );
        }
        go(place.segment, [&](const StoryStep& step){
            StoryStep visit = step;
            visit.p3 = 0;       //  (No count of the POKeDEX is enough here.)
            m_rt.caught.clear();
            for (const std::string& slug : story_species_list(step.text)){
                if (std::find(species.begin(), species.end(), slug) == species.end()){
                    m_rt.caught.insert(slug);
                }
            }
            m_rt.no_balls = false;
            struct Settings{
                StoryRuntime& rt;
                ~Settings(){
                    rt.battle.dex_hit_first = false;
                    rt.dex_more.clear();
                }
            } settings{m_rt};
            m_rt.battle.dex_hit_first = hit;
            m_rt.dex_more = std::set<std::string>(more.begin(), more.end());
            story_dex(m_rt, *m_script, visit);
            m_trip.no_balls = m_rt.no_balls;
        });
        return m_trip;
    }

    virtual OakTrip train(const OakStage& stage, const OakTraining& training) override{
        set_starter(training.starter);
        std::string forms;
        for (const OakForm& form : training.line->forms){
            forms += (forms.empty() ? "" : ",") + std::string(form.slug);
        }
        m_trip = OakTrip();
        const StorySegment& segment = find_segment(stage.training_segment);
        const StoryStep* place = nullptr;
        for (size_t s = 0; s < segment.step_count; s++){
            if (m_script->step(segment, s).type == StepType::GRIND){
                place = &m_script->step(segment, s);
            }
        }
        if (place == nullptr){
            throw InternalProgramError(&m_rt.console.logger(), PA_CURRENT_FUNCTION, "No training place in the walks.");
        }
        StoryStep step = *place;
        //  (The AutoStory heals after four times this many battles, when it can
        //  read the HP.)
        step.p1 = training.heal_every / 4;
        step.p4 = place->p4 & 0xff;         //  The grass line only: no Rare Candies.
        guarded([&]{
            if (training.slot <= 1){
                story_train_at(m_rt, *m_script, step, training.level, (uint64_t)training.most_battles);
                return;
            }
            step.p0 = training.level;
            step.p2 = training.slot;
            step.p3 = training.line->alone_from;
            step.text = forms.c_str();
            story_grind(m_rt, *m_script, step, 0, (uint64_t)training.most_battles);
        });
        another_lead();
        return m_trip;
    }

    virtual std::vector<OakMember> look_in_pc(const OakStage& stage) override{
        std::vector<OakMember> ret;
        go(stage.pc_segment, [&](const StoryStep&){
            bool closed = false;
            in_the_boxes([&]{
                closed = story_boxes(m_rt, "PC") || story_boxes(m_rt, "PC");
                if (closed && m_rt.boxes.unread() > 0){
                    //  A name that was not read may be the one that is looked
                    //  for: one more look, and the better of the two counts.
                    const AutoStoryBoxes::BoxCensus first = m_rt.boxes;
                    if (!story_boxes(m_rt, "PC") || m_rt.boxes.unread() > first.unread()){
                        m_rt.boxes = first;
                        m_rt.boxes_at_save = first;
                        m_rt.boxes_read = true;
                        m_rt.boxes_known = true;
                    }
                }
            });
            if (!closed){
                fail("The boxes of the PC could not be read twice in a row.");
            }
            for (const AutoStoryBoxes::BoxPokemon& one : m_rt.boxes.pokemon){
                ret.push_back({one.slug, one.level});
            }
        }, true);
        return ret;
    }

    virtual void take_out(const OakStage& stage, const std::string& slug) override{
        go(stage.pc_segment, [&](const StoryStep&){
            bool out = false;
            in_the_boxes([&]{ out = story_box_out(m_rt, "PC", slug, "", false); });
            //  (The AutoStory brings such a one back later. This one stays.)
            m_rt.out_box = -1;
            m_rt.out_cell = -1;
            m_rt.out_extra.clear();
            m_rt.out_give.clear();
            m_rt.out_now.clear();
            if (!out){
                fail(
                    std::string(oak_name(m_parts.front(), slug)) + " did not come out of the PC. Take it out by hand "
                    "(put one that is done in its place), then start again."
                );
            }
        }, true);
    }

    virtual void trip(const std::string& segment, const OakMember& starter) override{
        set_starter(starter);
        go(segment);
    }
    virtual void way(const OakStage& stage, const OakMember& starter) override{
        set_starter(starter);
        m_rt.fossil = story_automatic_fossil(
            oak_starter_name(oak_starter_in(m_parts.front(), {starter})), false, ""
        );
        go(stage.way_segment);
    }
    virtual void trade(
        const OakPlace& place, const std::string& give, const std::string& get, const OakMember& starter
    ) override{
        set_starter(starter);
        go(place.segment, [&](const StoryStep& step){
            m_rt.out_now = give;
            const bool traded = story_trade(m_rt, step.label, get, step.p0 != 0);
            m_rt.out_now.clear();
            if (!traded){
                fail(
                    std::string("The trade for ") + oak_name(m_parts.front(), get) + " was made before. Set its row in the "
                    "table to \"Skip\", then start again."
                );
            }
        });
    }
    virtual bool use_stone(int slot) override{
        bool used = false;
        guarded([&]{
            //  "A peculiar stone that makes certain species of POKeMON evolve. It
            //  is as black as the night sky."
            used = story_use_item(m_rt, slot, "night sky|black as", "MOON STONE", false, true, true);
        });
        m_rt.facing = DPAD_UP;
        another_lead();
        return used;
    }

    virtual bool beat_leader(const OakPart& part, const OakMember& starter, bool save) override{
        set_starter(starter);
        m_leader = part.gym_leader;
        m_leader_result = StoryBattleResult::NO_BATTLE;
        m_save_on_the_way = save;
        go(part.stages.back().way_segment);
        return m_leader_result != StoryBattleResult::NO_BATTLE;
    }

    virtual void save(const OakState& state) override{
        try{
            story_save_and_note(m_rt, 0, m_rt.has_dex);
            //  The page "Collection" has these from now on.
            std::vector<std::string> names;
            for (const std::vector<OakMember>* some : {&state.party, &state.boxes}){
                for (const OakMember& member : *some){
                    names.push_back(member.slug);
                }
            }
            AIPlaysAll::Collection::names_registered(
                "PokemonFRLG", names, state.version == OakVersion::LEAFGREEN ? "leafgreen" : "firered"
            );
        }catch (ProgramFinishedException&){
            //  (Too much memory in use: it stops right after the save.)
            m_keep(state);
            throw;
        }
        m_rt.facing = DPAD_UP;
        m_keep(state);
    }
    virtual void store(const OakState& state) override{
        m_keep(state);
    }

    virtual uint64_t battles() override{
        return m_rt.wild_battles;
    }
    virtual void say(const std::string& text) override{
        m_rt.console.log(text, COLOR_BLUE);
        //  (A line on the video for each sentence: they are short there.)
        size_t from = 0;
        while (from < text.size()){
            const size_t dot = text.find(". ", from);
            story_note(m_rt, text.substr(from, dot == std::string::npos ? dot : dot - from), COLOR_CYAN);
            from = dot == std::string::npos ? text.size() : dot + 2;
        }
        AIPlaysAll::note_run_progress();
    }
    virtual void progress() override{
        m_on_progress();
    }
    virtual bool stop_wanted() override{
        return m_stop();
    }

private:
    [[noreturn]] void fail(const std::string& message){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT, "Professor Oak Challenge: " + message, m_rt.console
        );
    }

    //  A loss comes out of the AutoStory's functions as an error, after they
    //  noted it.
    void guarded(const std::function<void()>& action){
        m_rt.whited_out = false;
        try{
            action();
        }catch (OperationFailedException&){
            if (m_rt.whited_out){
                m_rt.console.log("The party fainted: at the nurse again.", COLOR_ORANGE);
                another_lead();
                throw OakLost{m_trip};
            }
            throw;
        }
    }

    //  The box code's errors say that the game is reset. Not here.
    void in_the_boxes(const std::function<void()>& action){
        try{
            action();
        }catch (OperationFailedException& e){
            fail(
                "At the PC something was not as expected. The game was not reset and not saved. Look at the screen: a "
                "Pokemon may still be in the hand. Put it back, leave the PC and go back to the nurse, then start again. (" +
                e.message() + ")"
            );
        }
    }

    //  Its id is that of one part only. (And the script of that part from now on.)
    const StorySegment& find_segment(const std::string& id){
        for (const OakPart& part : m_parts){
            const StoryScript& script = part.script();
            for (size_t s = 0; s < script.segment_count; s++){
                if (id == script.segments[s].id){
                    m_script = &script;
                    return script.segments[s];
                }
            }
        }
        throw InternalProgramError(&m_rt.console.logger(), PA_CURRENT_FUNCTION, "No walks to " + id + ".");
    }

    void walk(const StoryScript& script, int32_t leg){
        m_rt.walking_leg = leg;
        walk_leg(m_rt, script, leg);
        m_rt.walking_leg = -1;
        m_rt.walks_done++;
    }

    //  The steps of a segment, as the AutoStory plays them, and "action" at its
    //  BUY, DEX or TRADE step ("at_pc": after the first walk). A trainer on the way
    //  who was beaten before has no battle.
    void go(
        const std::string& id, const std::function<void(const StoryStep&)>& action = nullptr, bool at_pc = false
    ){
        m_trip = OakTrip();
        const StorySegment& segment = find_segment(id);
        const StoryScript& script = *m_script;
        guarded([&]{
            bool done = false;
            //  The trainer came to the player at the end of a walk, and the battle
            //  is over: no talk with them, and no battle.
            bool came = false;
            bool came_battle = false;
            for (size_t s = 0; s < segment.step_count; s++){
                const StoryStep& step = script.step(segment, s);
                const StepType next = s + 1 < segment.step_count ? script.step(segment, s + 1).type : StepType::SAVE;
                const std::string label = step.label;
                const bool skip_talk = came;
                const bool skip_battle = came_battle;
                came = false;
                came_battle = false;
                if (step.type != StepType::WALK){
                    //  Only right after the warp is the facing the game's.
                    m_rt.arrived_by_warp = false;
                }
                //  A scene that turns into a battle. (When that is the next step,
                //  it is left to it.)
                auto scene = [&](Milliseconds shortest, Milliseconds longest){
                    for (int round = 0; round < 10; round++){
                        if (!story_cutscene(m_rt, shortest, longest, false, label) || next == StepType::BATTLE){
                            break;
                        }
                        story_battle(m_rt, StoryBattleKind::TRAINER, label);
                        shortest = 0ms;
                    }
                };
                switch (step.type){
                case StepType::WALK:
                    walk(script, step.leg);
                    came = m_rt.trainer_came;
                    if (at_pc && !done){
                        done = true;
                        action(step);
                    }
                    break;
                case StepType::BUY:
                case StepType::DEX:
                case StepType::TRADE:
                    action(step);
                    break;
                case StepType::HEAL:
                    story_heal(m_rt, label, true);
                    break;
                case StepType::TALK:
                    if (skip_talk){
                        m_rt.console.log("Already battled on the way: " + label);
                        came_battle = next == StepType::BATTLE;
                        break;
                    }
                    if (story_talk_start(m_rt, label, StoryTalkAlt(), story_item_may_be_gone(label)) &&
                        next != StepType::BATTLE && next != StepType::CUTSCENE
                    ){
                        scene(0ms, 60s);
                    }
                    break;
                case StepType::TALK_YES:
                    //  (Without its question: it was answered before.)
                    story_talk_answer(m_rt, true, label, StoryTalkAlt(), true);
                    break;
                case StepType::BATTLE:{
                    if (skip_battle){
                        break;
                    }
                    const StoryBattleResult result = story_battle(m_rt, StoryBattleKind::TRAINER, label);
                    if (label == m_leader){
                        m_leader_result = result;
                    }
                    break;
                }
                case StepType::CUTSCENE:
                    scene(Milliseconds(step.p0), Milliseconds(step.p1));
                    break;
                case StepType::SKIP_UNLESS_FOSSIL:
                    if (story_other_fossil(step, m_rt.fossil)){
                        s += (size_t)std::max(0, (int)step.p0);
                    }
                    break;
                case StepType::SAVE:
                    if (m_save_on_the_way){
                        story_save_and_note(m_rt, 0, m_rt.has_dex);
                    }
                    break;
                default:
                    fail("A step that this program does not know: " + label);
                }
            }
        });
    }

    bool at_a_nurse(){
        AutoStoryScroll::Screen screen;
        if (!story_take_picture(m_rt, screen)){
            return false;
        }
        AutoStoryPlace::Place place;
        const AutoStoryPlace::Nurse nurse = AutoStoryPlace::nurse_after_loss(screen, &place);
        m_rt.console.log("In front of a nurse? " + place.summary());
        return nurse == AutoStoryPlace::Nurse::POKEMON_CENTER;
    }

    OakMember look_at_slot(int slot){
        OakMember member;
        member.level = story_read_slot(m_rt, slot, &member.slug);
        return member;
    }

    //  The starter is the one that comes in for a weak one, and in front in
    //  every other battle. (A training leaves the types of the one that trained.)
    void set_starter(const OakMember& starter){
        for (const AutoStoryDex::SpeciesInfo& info : AutoStoryDex::species()){
            if (starter.slug != info.slug){
                continue;
            }
            m_rt.lead_type1 = m_rt.battle.lead_type1 = info.type1;
            m_rt.lead_type2 = m_rt.battle.lead_type2 = info.type2;
            m_rt.lead_species = &info;
            m_rt.battle.lead_species = &info;
            break;
        }
        m_rt.lead_level = m_rt.battle.lead_level = starter.level;
        //  (No party slots that have to be put in order for a team.)
        m_rt.party_order_final = true;
        size_t line = 0;
        size_t form = 0;
        if (oak_find(m_parts.front(), starter.slug, line, form)){
            StoryTeamMember member;
            for (const OakForm& each : m_parts.front().lines[line].forms){
                member.line.insert(each.slug);
            }
            member.type1 = m_rt.lead_type1;
            member.type2 = m_rt.lead_type2;
            m_rt.team = {member};
        }
    }
    void another_lead(){
        m_rt.memory.pp_restored();
        for (int& move : m_rt.memory.moves){
            move = -1;
        }
    }

    bool hit_is_safe(const OakPlace& place, const OakMember& starter){
        //  (Past this no starter is weak enough.)
        if (starter.level > 14){
            return false;
        }
        if (m_attack_level != starter.level){
            StoryStats stats;
            guarded([&]{
                if (story_read_stats(m_rt, 1, stats)){
                    m_attack = stats.attack;
                    m_attack_level = starter.level;
                }
            });
        }
        return m_attack_level == starter.level &&
            oak_hit_is_safe(m_parts.front(), place, starter.slug, starter.level, m_attack);
    }

    //  After each battle, before the AutoStory looks at how it ended.
    void battle_over(){
        const StoryBattleMemory& memory = m_rt.memory;
        const std::string caught = !memory.caught.empty() ? memory.caught :
            memory.shiny_caught ? memory.shiny_species : std::string();
        if (!caught.empty()){
            m_trip.caught.push_back(caught);
            //  "Goals and Catches".
            AIPlaysAll::HuntLog::instance().saw("PokemonFRLG", caught, memory.shiny);
            AIPlaysAll::HuntLog::instance().save(true);
        }
        if (!memory.owned_by_mark.empty()){
            m_trip.owned.push_back(memory.owned_by_mark);
        }
        m_trip.shiny |= memory.shiny_caught;
        m_on_numbers();
    }

private:
    StoryRuntime& m_rt;
    const std::vector<OakPart>& m_parts;
    const StoryScript* m_script;        //  of the part of the last segment
    const bool m_hit_first;
    const std::function<void(const OakState&)> m_keep;
    const std::function<void()> m_on_numbers;
    const std::function<void()> m_on_progress;
    const std::function<bool()> m_stop;

    OakTrip m_trip;
    std::string m_leader;
    StoryBattleResult m_leader_result = StoryBattleResult::NO_BATTLE;
    bool m_save_on_the_way = false;
    int m_attack = -1;
    int m_attack_level = -1;
};

}   //  namespace



//  ---- The page

OakChallenge::~OakChallenge(){
    STARTER.remove_listener(*this);
}
OakChallenge::OakChallenge()
    : SETUP_TEXT(
        "<b>Experimental: not tried on a Switch yet.</b> Watch the first trips.<br>"
        "<b>The challenge:</b> before each gym, register every Pokemon that can be had by then, and only then beat "
        "its leader. Before Brock that is 19 species, up to the last form of the starter. Before Misty another 30: "
        "also the Magikarp that is for sale, and the two trades in the game (Farfetch'd and Mr. Mime). Later gyms are "
        "not in this program.<br>"
        "<b>It takes very long:</b> to Brock roughly 4100 battles or 45 hours (with Bulbasaur 3700 battles, 40 hours), "
        "and from there to Misty 1550 battles or 17 hours more. You can "
        "stop at any time: the button below stops it in front of the nurse, after the trip that it is on (up to 56 "
        "battles). Start again there, and it goes on with what is left.<br>"
        "<b>Setup:</b> the game in English. In its options: Text Speed Fast, Battle Scene Off, Battle Style Set, "
        "Button Mode not L=A. Give your Pokemon no nicknames.<br>"
        "<b>Start:</b> in the Pokemon Center of Viridian City, <b>in front of the nurse, facing her</b>, with the "
        "starter in the party and the Pokedex. The old man in the north of the city must have shown you how to "
        "catch a Pokemon: before that he blocks the way. The Auto Story brings a new game to this place: set its "
        "\"End after segment\" to C1_02_GRIND_ROUTE2. It can also start in front of the nurse of Pewter City "
        "(after Brock), Route 4, Cerulean City or Vermilion City: it looks outside which one it is.<br>"
        "<b>What it does:</b> it buys Poke Balls, catches one of each line, and trains them on Route 22, and after "
        "Brock on Route 11. A weak one learns along with the starter until it can win alone. What does not fit in the "
        "party waits in the PC, and is fetched when another one is done. Nothing is ever released. When all are "
        "registered it goes to the gym leader, and on to the next town.<br>"
        "<b>Do not go through Mt. Moon yourself</b> before its Pokemon and those of Route 3 are caught: from Cerulean "
        "City there is no way back to them before Misty.<br>"
        "<b>Poke Balls:</b> the seven catches before Brock take about 13. Without a ball and without money the "
        "program stops: get some by hand, then start again.<br>"
        "<b>After it:</b> the Auto Story can go on from there. Put every Pokemon but the starter into the PC first (its "
        "steps count on the places in the party), save in front of the nurse, and start it at segment "
        "C2_01_RUNNING_SHOES_ROUTE3 after Brock, or C3_01_TO_VERMILION after Misty. (With Squirtle after Misty: first "
        "only C2_06_GRIND_MISTY, which catches a Pokemon for Cut.)"
    )
    , STOP_AFTER_CURRENT("Trip")
    , STARTER(
        "<b>Your starter:</b><br>For the names and numbers in the table. The program looks at the party and "
        "corrects it.",
        {
            {Starter::BULBASAUR,  "bulbasaur",  "Bulbasaur"},
            {Starter::SQUIRTLE,   "squirtle",   "Squirtle"},
            {Starter::CHARMANDER, "charmander", "Charmander"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Starter::BULBASAUR
    )
    , VERSION(
        "<b>Your game:</b><br>Sandshrew and Bellsprout live in LeafGreen, Ekans and Oddish in FireRed. The program "
        "corrects it when it catches one of the other game.",
        {
            {Version::FIRERED,   "firered",   "FireRed"},
            {Version::LEAFGREEN, "leafgreen", "LeafGreen"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Version::FIRERED
    )
    , UNTIL(
        "<b>How far:</b><br>A gym leader is beaten when every species before that gym is registered, with the starter "
        "in front. The program saves in the Gym and goes on, or ends in front of the nurse of that town. \"Everything "
        "before\" ends without that last battle: the leader is yours.",
        {
            {Until::BEFORE_BROCK, "before-brock", "Everything before Brock"},
            {Until::BROCK,        "brock",        "Up to and including Brock"},
            {Until::BEFORE_MISTY, "before-misty", "Everything before Misty"},
            {Until::MISTY,        "misty",        "Up to and including Misty"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Until::MISTY
    )
    , PLACE(
        "<b>Where the challenge is:</b><br>The program keeps this up to date. It looks at the town itself. Only in "
        "Cerulean City, where the challenge comes more than once, does it go by this: set it when you played a part "
        "yourself.",
        stage_database(),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , PROGRESS(oak_challenge_parts())
    , BUY_BALLS(
        "<b>Buy Poke Balls:</b><br>At the nearest Mart: 15 before the first catch, as far as the money goes "
        "(200 each), and more when the bag has none left. After Brock it beats four trainers in Mt. Moon first, for "
        "their money, and sells the Star Piece that lies there and the Nugget from the Nugget Bridge. Off: only the "
        "balls in the bag are used, and nothing is sold.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , HIT_FIRST(
        "<b>One hit before the first ball:</b><br>With half of its HP a Pokemon is caught about twice as often. The "
        "program only does it while the starter is weak enough that a normal hit leaves every wild Pokemon there some "
        "HP. A critical hit can still make one faint: then the next one is caught. Off: only balls, nearly twice as "
        "many.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , STOP_AT_SHINY(
        "<b>Stop at a shiny:</b><br>When a wild Pokemon is shiny (its shiny sound plays), the program stops in the "
        "battle and sends a message: catch it yourself. A shiny one that is still to be caught here gets the best "
        "ball in the bag, and the program stops after it. Off: every shiny gets the best ball, and the "
        "program goes on when it is caught. <b>Needs the game's sound.</b>",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , SAVE(
        "<b>Save the game:</b><br>In front of the nurse: after each trip with a catch, after each evolution, after "
        "the Mart and the PC, every so many battles, and when the program stops there. Off: save by hand, or the "
        "table is ahead of the game after a restart of the console.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , SAVE_EVERY(
        "<b>Save every so many battles:</b><br>At the end of the trip in which that many are reached (a trip is "
        "up to 56 battles).",
        LockMode::LOCK_WHILE_RUNNING,
        50, 10, 1000
    )
    , FAST_BATTLES(
        "<b>Faster battles (experimental):</b><br>Notice the end of a battle by the screen fading to black, "
        "instead of waiting 6 seconds for nothing of a battle to show any more: about 5 seconds less per "
        "battle. See the same option of the Auto Story. Off: the battles end as in the Auto Story's test runs.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , OVERLAY_NOTES(
        "<b>Progress on the video:</b><br>Show what the program does and what is left, each battle's result and HP, "
        "the level, heals and saves in the log on the video (turn on \"Log\" above the video).",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_SHINY("Shiny found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_SHINY,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(SETUP_TEXT);
    PA_ADD_OPTION(STOP_AFTER_CURRENT);
    PA_ADD_OPTION(STARTER);
    PA_ADD_OPTION(VERSION);
    PA_ADD_OPTION(UNTIL);
    PA_ADD_OPTION(PLACE);
    PA_ADD_OPTION(PROGRESS);
    PA_ADD_OPTION(BUY_BALLS);
    PA_ADD_OPTION(HIT_FIRST);
    PA_ADD_OPTION(STOP_AT_SHINY);
    PA_ADD_OPTION(SAVE);
    PA_ADD_OPTION(SAVE_EVERY);
    PA_ADD_OPTION(FAST_BATTLES);
    PA_ADD_OPTION(OVERLAY_NOTES);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);

    STARTER.add_listener(*this);
}

void OakChallenge::on_config_value_changed(void* object){
    PROGRESS.show_starter((int)(Starter)STARTER);
}


void OakChallenge::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    OakChallenge_Descriptor::Stats& stats = env.current_stats<OakChallenge_Descriptor::Stats>();
    DeferredStopButtonOption::ResetOnExit reset_on_exit(STOP_AFTER_CURRENT);

    env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (FRLG Professor Oak Challenge, experimental)", COLOR_BLUE);

    const Until until = UNTIL;
    OakState state;
    state.version = VERSION == Version::LEAFGREEN ? OakVersion::LEAFGREEN : OakVersion::FIRERED;
    stage_of_number(PLACE.current_value(), state.part, state.stage);
    state.until = until == Until::BEFORE_MISTY || until == Until::MISTY ? 1 : 0;
    state.gym = until == Until::BROCK || until == Until::MISTY ? OakGym::TO_DO : OakGym::OFF;
    state.table = PROGRESS.read((int)(Starter)STARTER);
    state.can_buy = BUY_BALLS;

    OakRules rules;
    rules.save = SAVE;
    rules.save_every = (int)(uint16_t)SAVE_EVERY;
    rules.stop_at_shiny = STOP_AT_SHINY;

    StoryRuntime rt(env.console, context);
    rt.standalone = true;
    //  The English game (the AutoStory's words in English; a run of the
    //  AutoStory before may have set another language).
    story_set_language(Language::English);
    rt.segment_id = "Professor Oak Challenge";
    rt.has_dex = true;
    rt.encounter_check = 1500ms;
    rt.trainer_check = rt.encounter_check + 1000ms;
    //  The walks are checked on the video: that is how the program knows
    //  where on the line a battle stopped the player.
    rt.verify_walking = true;
    //  (Only on walks that come after the Running Shoes: the generator marks
    //  them.)
    rt.running = true;
    rt.save_after_heal = false;     //  The session saves.
    //  A shiny that is not wanted: caught, or left to the player.
    rt.catch_shinies = !STOP_AT_SHINY;
    //  No team whose party slots have to be kept free.
    rt.party_order_final = true;
    rt.overlay_notes = OVERLAY_NOTES;
    rt.always_wild_run = true;
    rt.battle.wild_run = true;
    rt.battle.fast_end = FAST_BATTLES;
    rt.battle.shiny_stop = true;

    //  A shiny goes to Discord with its picture (tag Showcase).
    story_shiny_messages(rt, env, NOTIFICATION_SHINY, "OakChallenge");
    if (STOP_AT_SHINY){
        rt.battle.shiny_seen = [tell = rt.battle.shiny_seen](const std::string& species, const std::string& plan){
            tell(species, plan.rfind("Not caught", 0) == 0 ? std::string("The program stops in the battle.") : plan);
        };
    }
    //  Enough pictures a second for the clip of it.
    AIPlaysAll::ShinyClipScope shiny_clip(env.console);
    rt.shiny_watch.reset(new StoryShinyWatch(env.console, context));

    story_check_memory_at_start(rt);
    story_memory_reset();
    home_black_border_check(env.console, context);

    auto keep = [&](const OakState& now){
        if (now.starter >= 0){
            STARTER.set((Starter)now.starter);
        }
        VERSION.set(now.version == OakVersion::LEAFGREEN ? Version::LEAFGREEN : Version::FIRERED);
        PLACE.set_value(number_of_stage(now.part, now.stage));
        PROGRESS.write(now.table, (int)(Starter)STARTER);
        //  (Into the settings file, not only on the page.)
        request_panel_settings_save();
    };
    const OakSession* running = nullptr;
    auto show = [&]{
        stats.battles = rt.wild_battles;
        stats.level_ups = rt.memory.level_ups;
        stats.shinies = rt.shinies;
        if (running != nullptr){
            stats.caught = running->counts().caught;
            stats.evolved = running->counts().evolved;
            stats.losses = running->counts().losses;
        }
        env.update_stats();
    };
    auto progress = [&]{
        show();
        if (state.starter >= 0){
            send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE, oak_left_text(oak_challenge_parts()[state.part], state) + ".");
        }
    };

    std::string summary;
    try{
        OakGame game(
            rt, HIT_FIRST, keep,
            show, progress, [this]{ return STOP_AFTER_CURRENT.should_stop(); }
        );
        OakSession session(game, state, rules);
        running = &session;
        const OakEnd end = session.run();
        show();
        running = nullptr;
        summary = oak_summary(state, end, session.why());
        if (!SAVE){
            summary += " The game is not saved: save it by hand.";
        }
    }catch (const StoryShinyLeft& left){
        //  The battle is still on, at its battle menu: nothing in the game is
        //  pressed any more, and nothing is saved.
        running = nullptr;
        rt.wild_battles++;
        rt.shinies++;
        show();
        const std::string name = left.species.empty() ? "Pokemon" : AIPlaysAll::shiny_species_text(left.species);
        const std::string what = left.why + " The battle is still on: catch it by hand, go back to the nurse and save "
            "the game. Then start again.";
        summary = "Stopped in the battle with a shiny " + name + ". " + what;
        send_program_notification(
            env, NOTIFICATION_SHINY,
            COLOR_YELLOW,
            "The shiny is still in the battle",
            AIPlaysAll::shiny_found_fields(left.species, {{"What happens:", what}}),
            "",
            env.console.video().snapshot(),
            true
        );
    }

    env.log(summary, COLOR_BLUE);
    story_note(rt, summary, COLOR_GREEN);
    if (rt.battle.fast_end){
        env.log(story_fast_end_summary(rt), COLOR_BLUE);
    }
    story_log_memory(rt, true);

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, summary);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
