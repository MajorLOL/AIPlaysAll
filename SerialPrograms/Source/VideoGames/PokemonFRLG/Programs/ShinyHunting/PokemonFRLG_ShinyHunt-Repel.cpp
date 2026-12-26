/*  Shiny Hunt - Repel
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <QString>
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_LocationsDatabase.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryDetector.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_StatsReader.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryActions.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWords.h"
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "PokemonFRLG_ShinyHunt-Repel.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using AIPlaysAll::tr_ui;


ShinyHuntRepel_Descriptor::ShinyHuntRepel_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:ShinyHuntRepel",
        Pokemon::STRING_POKEMON + " FRLG", "Shiny Hunt - Repel",
        "",
        "Hunt one rare species: with a Repel on and the right level in the lead, the common ones stay away.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct ShinyHuntRepel_Descriptor::Stats : public StatsTracker{
    Stats()
        : encounters(m_stats["Encounters"])
        , wanted(m_stats["Wanted"])
        , shinies(m_stats["Shinies"])
        , repels(m_stats["Repels"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Encounters");
        m_display_order.emplace_back("Wanted", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Shinies");
        m_display_order.emplace_back("Repels", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& encounters;
    std::atomic<uint64_t>& wanted;      //  Of the chosen species (counted when the names are read).
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& repels;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> ShinyHuntRepel_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


namespace{

const char* const DEFAULT_SPECIES = "scyther";

std::string species_name(const std::string& slug){
    const Pokemon::PokemonNames* names = Pokemon::get_pokemon_name_nothrow(slug);
    return names != nullptr ? names->display_name() : slug;
}

const StringSelectDatabase& place_names(){
    static const StringSelectDatabase names = Pokemon::make_locations_database("PokemonFRLG/Locations.json");
    return names;
}
std::string place_name(const RepelPlace& place){
    const size_t index = place_names().search_index_by_slug(place.location);
    const std::string name = index < place_names().size() ? place_names()[index].display_name : place.location;
    return place.ground == RepelGround::GRASS
        ? name
        : tr_ui("%1 (on the water)").arg(QString::fromStdString(name)).toStdString();
}

QString percent(double part){
    const double value = part * 100;
    return QString::number(value, 'f', value < 9.95 && std::abs(value - std::round(value)) > 0.05 ? 1 : 0) + "%";
}
QString number(double value){
    return QString::number(value, 'f', value < 9.95 ? 1 : 0);
}

std::shared_ptr<const StringSelectDatabase> species_list(const std::vector<RepelPlace>& places){
    std::vector<StringSelectEntry> entries;
    for (const std::string& slug : repel_species(places)){
        entries.emplace_back(slug, species_name(slug));
    }
    std::sort(entries.begin(), entries.end(), [](const StringSelectEntry& x, const StringSelectEntry& y){
        return x.display_name < y.display_name;
    });
    auto ret = std::make_shared<StringSelectDatabase>();
    for (StringSelectEntry& entry : entries){
        ret->add_entry(std::move(entry));
    }
    return ret;
}
std::shared_ptr<const StringSelectDatabase> place_list(const std::vector<RepelHunt>& hunts){
    auto ret = std::make_shared<StringSelectDatabase>();
    for (const RepelHunt& hunt : hunts){
        ret->add_entry(StringSelectEntry(
            hunt.place->slug(),
            tr_ui("%1, with a Lv. %2 lead").arg(
                QString::fromStdString(place_name(*hunt.place)), QString::number(hunt.lead_level)
            ).toStdString()
        ));
    }
    return ret;
}

//  For the constructor: the lists get their entries right after it.
std::shared_ptr<const StringSelectDatabase> empty_list(){
    auto ret = std::make_shared<StringSelectDatabase>();
    ret->add_entry(StringSelectEntry("none", "-"));
    return ret;
}


enum class SpinEnd{
    BATTLE,
    DIALOG,
    NOTHING,
};

//  Turns in place until a battle starts, a text comes up, or "limit" is
//  over.
//
//  A press in the direction the player already faces is a step, not a turn:
//  it uses the Repel, and it walks the player out of the grass. Two things
//  keep that from happening:
//
//  - Three directions in turn, never only two. When the game misses a press,
//    the next one is still a turn. With left and right only, it would be a
//    step, and so would all presses after it: a step takes longer than the
//    time to the next press, which the game then misses too.
//
//  - After a battle the player faces the direction of the turn that started
//    it, any of the three. So the next call starts with the fourth: this
//    one uses up (or down, with "down"), left and right, the next one the
//    other. Call it with "down" swapped every time.
SpinEnd turn_in_place(
    ConsoleHandle& console, ProControllerContext& context,
    bool down, bool watch_dialogs, std::chrono::milliseconds limit
){
    const Milliseconds HOLD = 33ms;
    const Milliseconds RELEASE = 150ms;

    BlackScreenWatcher battle_triggered(COLOR_RED);
    AdvanceBattleDialogWatcher battle_entered(COLOR_RED);
    WhiteDialogWatcher dialog(COLOR_RED);

    std::vector<PeriodicInferenceCallback> watchers{battle_triggered, battle_entered};
    if (watch_dialogs){
        watchers.emplace_back(dialog);
    }

    context.wait_for_all_requests();
    const int ret = run_until<ProControllerContext>(
        console, context,
        [=](ProControllerContext& subcontext){
            //  After a battle the game takes no buttons until the picture has
            //  faded in.
            pbf_wait(subcontext, 700ms);

            const JoystickPosition turns[] = {
                {0, down ? -1. : +1.},
                {-1, 0},
                {+1, 0},
            };
            for (Milliseconds time = 0ms; time < limit; time += 3 * (HOLD + RELEASE)){
                for (const JoystickPosition& turn : turns){
                    pbf_move_left_joystick(subcontext, turn, HOLD, RELEASE);
                }
            }
            //  The screen of a battle turns black about 1.5 seconds after
            //  the turn that started it.
            pbf_wait(subcontext, 2500ms);
            subcontext.wait_for_all_requests();
        },
        watchers
    );
    switch (ret){
    case 0:
    case 1:
        return SpinEnd::BATTLE;
    case 2:
        return SpinEnd::DIALOG;
    default:
        return SpinEnd::NOTHING;
    }
}


//  The level of the party member in this place (1 to 6), from its summary.
//  -1: not read. Starts and ends in the overworld.
int read_party_level(
    ConsoleHandle& console, ProControllerContext& context,
    StartMenuContext menu, Language language, int place
){
    open_party_menu_from_overworld(console, context, menu);
    //  LEFT from any place on the right goes to the first one.
    pbf_press_dpad(context, DPAD_LEFT, 160ms, 500ms);
    for (int c = 1; c < place; c++){
        pbf_press_dpad(context, DPAD_DOWN, 160ms, 340ms);
    }
    //  The first choice of the menu is SUMMARY.
    pbf_press_button(context, BUTTON_A, 160ms, 800ms);
    pbf_press_button(context, BUTTON_A, 160ms, 500ms);
    context.wait_for_all_requests();

    int level = -1;
    SummaryWatcher summary(COLOR_RED);
    if (wait_until(console, context, 6000ms, {summary}) == 0){
        pbf_wait(context, 800ms);
        context.wait_for_all_requests();
        PokemonFRLG_Stats stats;
        StatsReader(COLOR_RED).read_page1(console.logger(), language, console.video().snapshot(), stats);
        if (stats.level.has_value() && *stats.level >= 1 && *stats.level <= 100){
            level = (int)*stats.level;
        }
    }
    pbf_mash_button(context, BUTTON_B, 3000ms);
    context.wait_for_all_requests();
    return level;
}


//  Names that differ in one letter or sign, which the text reading can take
//  for each other. Empty: none.
std::string look_alike(const std::string& species){
    static const std::map<std::string, std::string> PAIRS{
        {"nidorina", "nidorino"}, {"nidorino", "nidorina"},
        {"nidoran-f", "nidoran-m"}, {"nidoran-m", "nidoran-f"},
    };
    const auto iter = PAIRS.find(species);
    return iter == PAIRS.end() ? "" : iter->second;
}

//  Whether the names that are read say that the Repel works.
class RepelCheck{
public:
    RepelCheck(const RepelPlace& place, int lead_level){
        const std::vector<std::string> left = repel_species_left(place, lead_level);
        const std::set<std::string> still_here(left.begin(), left.end());
        for (const RepelSlot& slot : place.wild){
            if (!still_here.contains(slot.species) && !still_here.contains(look_alike(slot.species))){
                m_kept_away.insert(species_name(slot.species));
            }
        }
    }

    //  True: three in a row that a Repel should keep away. (A name that was
    //  not read, or is not of this place, says nothing.)
    bool seen(const std::string& name){
        if (!name.empty()){
            const bool wrong = m_kept_away.contains(name);
            m_wrong = wrong ? m_wrong + 1 : 0;
            m_right = wrong ? 0 : m_right + 1;
        }
        return m_wrong >= 3;
    }
    //  Many in a row that a Repel lets through.
    bool works() const{
        return m_right >= 20;
    }
    void restart(){
        m_wrong = 0;
        m_right = 0;
    }

private:
    std::set<std::string> m_kept_away;
    int m_wrong = 0;
    int m_right = 0;
};


}


ShinyHuntRepel::~ShinyHuntRepel(){
    LEAD_PLACE.remove_listener(*this);
    PLACE.remove_listener(*this);
    SPECIES.remove_listener(*this);
    GAME_VERSION.remove_listener(*this);
}
ShinyHuntRepel::ShinyHuntRepel()
    : HOW_TO(
        "<b>Before you start:</b> text speed Fast and the game's sound on (a shiny is heard). Choose a Pokémon and a "
        "place below, and put a healthy Pokémon of the level it says first in the party: a Repel keeps every wild "
        "Pokémon away that is weaker. Give it a Smoke Ball, so that it can always run from the strong ones that are "
        "left. Stand at that place in the grass (or anywhere in a cave), facing left or right."
        "<br><br>"
        "The program turns in place. That uses no steps of the Repel or of the Safari Zone, so one Repel is enough "
        "for the whole hunt. Set the game language under \"Encounters per Species\" too: then the program also sees "
        "whether the Repel works."
        "<br><br>"
        "Experimental: not tried on a Switch yet."
    )
    , GAME_VERSION(
        "<b>Game Version:</b>",
        {
            {GameVersion::FIRERED,      "firered",      "FireRed"},
            {GameVersion::LEAFGREEN,    "leafgreen",    "LeafGreen"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        GameVersion::FIRERED
    )
    , SPECIES(
        "<b>Pokémon to hunt:</b><br>Only the ones that a Repel helps to find.",
        empty_list(),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , PLACE(
        "<b>Place:</b><br>The best one first.",
        empty_list(),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , ADVICE("")
    , REPEL(
        "<b>Repel:</b><br>Any Repel will do. The program can find it in the bag of an English or a Spanish game.",
        {
            {RepelSource::FROM_BAG,     "bag",          "The program uses one from the bag"},
            {RepelSource::ALREADY_ON,   "already-on",   "It is already on"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        RepelSource::FROM_BAG
    )
    , LEAD_PLACE(
        "<b>Lead:</b><br>A Pokémon with the ability Illuminate (such as Staryu) at the first place makes wild "
        "Pokémon come twice as often, also when it has fainted. If it has, the Repel goes by the level of the second one. "
        "This helps most in caves.",
        {
            {LeadPlace::FIRST,              "first",        "The first Pokémon of the party"},
            {LeadPlace::BEHIND_ILLUMINATE,  "illuminate",   "The second one, behind a fainted one with Illuminate"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        LeadPlace::FIRST
    )
    , GO_HOME_WHEN_DONE(true)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATION_SHINY("Shiny found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_SHINY,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(GAME_VERSION);
    PA_ADD_OPTION(SPECIES);
    PA_ADD_OPTION(PLACE);
    PA_ADD_STATIC(ADVICE);
    PA_ADD_OPTION(REPEL);
    PA_ADD_OPTION(LEAD_PLACE);
    PA_ADD_OPTION(SPECIES_TALLY);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);

    ShinyHuntRepel::on_config_value_changed(this);
    GAME_VERSION.add_listener(*this);
    SPECIES.add_listener(*this);
    PLACE.add_listener(*this);
    LEAD_PLACE.add_listener(*this);
}

void ShinyHuntRepel::on_config_value_changed(void* object){
    //  A new list is a change too, and comes back here.
    if (m_updating.exchange(true)){
        return;
    }
    try{
        update_choices();
    }catch (...){
        m_updating = false;
        throw;
    }
    m_updating = false;
}

void ShinyHuntRepel::update_choices(){
    const int game = GAME_VERSION == GameVersion::LEAFGREEN ? 1 : 0;
    if (m_shown_game != game){
        m_hunts.clear();
        m_places = load_repel_places(game == 1);
        std::shared_ptr<const StringSelectDatabase> list = species_list(m_places);
        const bool has_default = list->search_index_by_slug(DEFAULT_SPECIES) < list->size();
        SPECIES.set_database(std::move(list), has_default ? DEFAULT_SPECIES : "");
        m_shown_game = game;
        m_shown_species.clear();
    }
    const std::string species = SPECIES.slug();
    if (m_shown_species != species){
        m_hunts = repel_hunts(m_places, species);
        PLACE.set_database(place_list(m_hunts), "");
        //  The best place, not the one of the species before. (Saved options
        //  set their own place after this.)
        PLACE.set_by_index(0);
        m_shown_species = species;
    }
    const std::string place = PLACE.slug();
    for (const RepelHunt& hunt : m_hunts){
        if (hunt.place->slug() == place){
            ADVICE.set_text(hunt_text(hunt, species));
        }
    }
}

std::string ShinyHuntRepel::hunt_text(const RepelHunt& hunt, const std::string& species) const{
    const bool illuminate = LEAD_PLACE == LeadPlace::BEHIND_ILLUMINATE;
    const QString name = QString::fromStdString(species_name(species));

    QString text = "<b>" + tr_ui("Lead: Lv. %1.").arg(hunt.lead_level) + "</b>";
    if (hunt.lead_level_min < hunt.lead_level_max){
        text += " " + tr_ui("Lv. %1 to %2 is nearly as good.").arg(hunt.lead_level_min).arg(hunt.lead_level_max);
    }
    text += "<br>" + tr_ui("With the Repel, %1 of the Pokémon you meet here is %2. Without it, %3.").arg(
        percent(hunt.chance.share()), name, percent(hunt.normal_share)
    );

    QString others;
    for (const std::string& slug : repel_species_left(*hunt.place, hunt.lead_level)){
        if (slug != species){
            others += (others.isEmpty() ? "" : ", ") + QString::fromStdString(species_name(slug));
        }
    }
    if (!others.isEmpty()){
        text += " " + tr_ui("Also still here: %1.").arg(others);
    }

    const double per_hour = repel_species_per_hour(*hunt.place, species, hunt.lead_level, illuminate);
    const RepelPlace* normal_place = nullptr;
    const double normal = best_normal_per_hour(m_places, species, normal_place);
    text += "<br>" + tr_ui("About %1 an hour. Without a Repel, the best place is %2 with about %3 an hour.").arg(
        number(per_hour),
        normal_place == nullptr ? "-" : QString::fromStdString(place_name(*normal_place)),
        number(normal)
    );
    text += " " + tr_ui("A shiny takes about %1 hours on average.").arg(number(8192 / per_hour));
    text += "<br>" + tr_ui("Worked out from the game's own tables, with 17 seconds for each battle. Not timed on a console yet.");
    return text.toStdString();
}


void ShinyHuntRepel::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    ShinyHuntRepel_Descriptor::Stats& stats = env.current_stats<ShinyHuntRepel_Descriptor::Stats>();

    const std::vector<RepelPlace> places = load_repel_places(GAME_VERSION == GameVersion::LEAFGREEN);
    const std::string species = SPECIES.slug();
    const std::string wanted = species_name(species);
    const std::string place_slug = PLACE.slug();
    const std::vector<RepelHunt> hunts = repel_hunts(places, species);
    const auto hunt = std::find_if(hunts.begin(), hunts.end(), [&](const RepelHunt& item){
        return item.place->slug() == place_slug;
    });
    if (hunt == hunts.end()){
        throw UserSetupError(env.console, "Choose the Pokémon and the place again: a Repel does not help for " + wanted + " there.");
    }
    const RepelPlace& place = *hunt->place;

    //  The names on the menus. English when the game language is not set.
    const Language language = SPECIES_TALLY.enabled() ? (Language)SPECIES_TALLY.LANGUAGE : Language::English;
    const bool can_use_repel = story_language_supported(language);
    if (REPEL == RepelSource::FROM_BAG && !can_use_repel){
        throw UserSetupError(
            env.console,
            "The program finds the Repel only in the bag of an English or a Spanish game. Use one yourself, and set "
            "\"Repel\" to \"It is already on\"."
        );
    }
    const bool illuminate = LEAD_PLACE == LeadPlace::BEHIND_ILLUMINATE;
    const int party_place = illuminate ? 2 : 1;
    const StartMenuContext menu = place.location.starts_with("safari_zone_")
        ? StartMenuContext::SAFARI_ZONE
        : StartMenuContext::STANDARD;

    home_black_border_check(env.console, context);
    SPECIES_TALLY.reset();

    env.log(
        "Hunting " + wanted + " at " + place.slug() + ", best with a Lv. " + std::to_string(hunt->lead_level) + " lead.",
        COLOR_BLUE
    );

    //  The lead. One that is too strong would keep the hunted Pokemon away
    //  too: look twice before stopping for it.
    int lead_level = -1;
    for (int attempt = 0; attempt < 2; attempt++){
        const int level = read_party_level(env.console, context, menu, language, party_place);
        if (level > 0){
            lead_level = level;
            if (repel_chance(place, species, level).target > 0){
                break;
            }
        }
    }
    if (lead_level < 0){
        env.log("The level of the lead could not be read. Going on as if it is right.", COLOR_ORANGE);
        lead_level = hunt->lead_level;
    }else if (repel_chance(place, species, lead_level).target <= 0){
        throw UserSetupError(
            env.console,
            "The Pokémon at place " + std::to_string(party_place) + " of the party is Lv. " + std::to_string(lead_level) +
            ". With a Repel on, that keeps every " + wanted + " here away too. Put one of Lv. " +
            std::to_string(hunt->lead_level) + " there."
        );
    }else if (lead_level < hunt->lead_level_min || lead_level > hunt->lead_level_max){
        env.log(
            "The lead is Lv. " + std::to_string(lead_level) + ". That works, but Lv. " + std::to_string(hunt->lead_level) +
            " finds " + wanted + " more often: about " +
            number(hunt->per_hour).toStdString() + " an hour instead of " +
            number(repel_species_per_hour(place, species, lead_level, false)).toStdString() + ".",
            COLOR_ORANGE
        );
    }else{
        env.log("The lead is Lv. " + std::to_string(lead_level) + ": good.", COLOR_BLUE);
    }

    //  The bag, with the routine of the AutoStory.
    StoryRuntime rt(env.console, context);
    rt.standalone = true;
    rt.has_dex = true;
    story_set_language(language);
    auto put_on_repel = [&]{
        if (!can_use_repel){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "The Repel is not on (any more). Use one and start again.",
                env.console
            );
        }
        if (!story_use_repel(rt, menu)){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "No Repel was found in the bag. If one is still on from the last hunt, set \"Repel\" to \"It is already "
                "on\". If the game is not in English, set its language under \"Encounters per Species\".",
                env.console
            );
        }
        stats.repels++;
        env.update_stats();
    };
    if (REPEL == RepelSource::FROM_BAG){
        put_on_repel();
    }

    //  Six times the mean wait: longer than that is 1 battle in 400, and
    //  twice in a row is a problem.
    const double wait_seconds = repel_seconds_to_battle(place, lead_level, illuminate);
    const Milliseconds limit((int64_t)(60000 + wait_seconds * 6000));
    env.log(
        "A battle about every " + std::to_string((int)std::lround(wait_seconds)) + " seconds of turning. None within " +
        std::to_string(limit.count() / 1000) + " seconds, twice in a row, stops the program."
    );

    RepelCheck check(place, lead_level);
    bool down = false;
    bool watch_dialogs = true;
    int without_battle = 0;     //  Turns that ended without a battle, in a row.
    int repels_in_vain = 0;
    while (true){
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        const SpinEnd end = turn_in_place(env.console, context, down, watch_dialogs, limit);
        down = !down;

        if (end == SpinEnd::DIALOG){
            //  "REPEL's effect wore off...": only after real steps, so it
            //  should not come. A text goes away with B; a white floor that
            //  looks like one does not.
            context.wait_for_all_requests();
            env.log("A text came up: " + story_read_dialog(rt), COLOR_ORANGE);
            pbf_press_button(context, BUTTON_B, 160ms, 1000ms);
            context.wait_for_all_requests();
            if (WhiteDialogDetector(COLOR_RED).detect(env.console.video().snapshot())){
                env.log("It is still there after B: this place only looks like a text. Not looking for texts any more.", COLOR_ORANGE);
                watch_dialogs = false;
                continue;
            }
            put_on_repel();
            continue;
        }

        bool shiny = false;
        bool battle = end == SpinEnd::BATTLE;
        if (battle){
            try{
                shiny = handle_encounter(env.console, context, true);
            }catch (OperationFailedException&){
                if (!in_overworld(env.console, context)){
                    throw;
                }
                env.log("No battle started. Still in the overworld.", COLOR_RED);
                battle = false;
            }
        }
        if (!battle){
            stats.errors++;
            env.update_stats();
            if (++without_battle >= 2){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "No battle started, twice in a row. Is the player in the grass or in the cave of the chosen place, "
                    "and is the lead not stronger than Lv. " + std::to_string(hunt->lead_level_max) + "?",
                    env.console
                );
            }
            //  Out of any menu or text.
            pbf_mash_button(context, BUTTON_B, 2000ms);
            continue;
        }
        without_battle = 0;

        const std::string name = SPECIES_TALLY.count(env.console, shiny);
        if (name == wanted){
            stats.wanted++;
        }
        if (shiny){
            stats.shinies++;
            env.update_stats();
            AIPlaysAll::send_shiny_found(env, env.console, NOTIFICATION_SHINY, "ShinyHunt-Repel", name);
            break;
        }
        stats.encounters++;
        env.update_stats();

        flee_battle(env.console, context);
        context.wait_for_all_requests();

        if (check.seen(name)){
            check.restart();
            if (++repels_in_vain > 2){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "The Repel does not work: " + name + " and others that it should keep away still come. Is the "
                    "Pokémon at place " + std::to_string(party_place) + " of the party healthy and Lv. " +
                    std::to_string(hunt->lead_level) + ", and is this " + place_name(place) + "?",
                    env.console
                );
            }
            env.log("Three in a row that a Repel should keep away. Using one.", COLOR_ORANGE);
            put_on_repel();
        }else if (check.works()){
            repels_in_vain = 0;
        }
    }

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



//  The lists of the page depend on each other, also when saved options are
//  loaded.
namespace{

class Test_ShinyHuntRepelOptions : public UnitTest{
public:
    Test_ShinyHuntRepelOptions()
        : UnitTest("PokemonFRLG::ShinyHuntRepelOptions")
    {}

    static std::string shown(const ShinyHuntRepel& program, const std::string& option){
        const JsonValue json = program.to_json();
        const JsonObject* object = json.to_object();
        const std::string* value = object == nullptr ? nullptr : object->get_string(option);
        return value == nullptr ? "" : *value;
    }

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        ShinyHuntRepel program;
        if (shown(program, "GAME_VERSION") != "firered" || shown(program, "SPECIES") != DEFAULT_SPECIES){
            return "A new page starts with " + shown(program, "SPECIES") + " in " + shown(program, "GAME_VERSION");
        }
        const std::string first_place = shown(program, "PLACE");

        size_t tried = 0;
        for (const std::string game : {"firered", "leafgreen"}){
            const std::vector<RepelPlace> places = load_repel_places(game == "leafgreen");
            for (const std::string& species : repel_species(places)){
                scope.throw_if_cancelled();
                for (const RepelHunt& hunt : repel_hunts(places, species)){
                    JsonObject saved;
                    saved["GAME_VERSION"] = game;
                    saved["SPECIES"] = species;
                    saved["PLACE"] = hunt.place->slug();
                    program.load_json(std::move(saved));
                    if (shown(program, "GAME_VERSION") != game ||
                        shown(program, "SPECIES") != species ||
                        shown(program, "PLACE") != hunt.place->slug()
                    ){
                        return
                            game + ", " + species + ", " + hunt.place->slug() + " came back as " +
                            shown(program, "GAME_VERSION") + ", " + shown(program, "SPECIES") + ", " + shown(program, "PLACE");
                    }
                    tried++;
                }
            }
        }
        logger.log(std::to_string(tried) + " choices are saved and loaded.");

        //  Another species goes to its own best place, also when it is at
        //  the chosen place too.
        const std::string shared_place = "grass/route_17";
        JsonObject saved;
        saved["GAME_VERSION"] = "firered";
        saved["SPECIES"] = "raticate";
        saved["PLACE"] = shared_place;
        program.load_json(std::move(saved));
        const std::vector<RepelPlace> places = load_repel_places(false);
        const std::string best = repel_hunts(places, "fearow")[0].place->slug();
        JsonObject other;
        other["SPECIES"] = "fearow";
        program.load_json(std::move(other));
        if (best == shared_place || shown(program, "PLACE") != best){
            return "Fearow after Raticate is at " + shown(program, "PLACE") + ", not at " + best;
        }

        program.restore_defaults();
        if (shown(program, "GAME_VERSION") != "firered" ||
            shown(program, "SPECIES") != DEFAULT_SPECIES ||
            shown(program, "PLACE") != first_place
        ){
            return "Restore Defaults gives " + shown(program, "SPECIES") + " at " + shown(program, "PLACE");
        }
        return true;
    }
};

}

void add_tests_ShinyHuntRepel(UnitTestDatabase& database){
    database.add<Test_ShinyHuntRepelOptions>();
}



}
}
}
