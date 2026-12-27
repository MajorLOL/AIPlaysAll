/*  Hisui Ribbon
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <set>
#include <string>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_DialogDetector.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_OverworldDetector.h"
#include "PokemonLA_HisuiRibbon.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{
    using namespace Pokemon;



//  ---------------------------------------------------------------------
//  One Pokemon after the other
//  ---------------------------------------------------------------------

std::vector<ListMove> moves_between_slots(size_t from, size_t to){
    if (to / PASTURE_SIZE < from / PASTURE_SIZE){
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "The program does not go back to an earlier pasture.");
    }
    std::vector<ListMove> moves(to / PASTURE_SIZE - from / PASTURE_SIZE, ListMove::NEXT_PASTURE);
    const size_t from_row = from % PASTURE_SIZE / PASTURE_COLUMNS;
    const size_t to_row = to % PASTURE_SIZE / PASTURE_COLUMNS;
    const size_t from_column = from % PASTURE_COLUMNS;
    const size_t to_column = to % PASTURE_COLUMNS;
    //  Not over the edge: next to the last column is the party.
    if (from_row < to_row){
        moves.insert(moves.end(), to_row - from_row, ListMove::DOWN);
    }else{
        moves.insert(moves.end(), from_row - to_row, ListMove::UP);
    }
    if (from_column < to_column){
        moves.insert(moves.end(), to_column - from_column, ListMove::RIGHT);
    }else{
        moves.insert(moves.end(), from_column - to_column, ListMove::LEFT);
    }
    return moves;
}

StudioResult prepare_pokemon(StudioGame& game, size_t first, size_t end, ListCursor cursor){
    StudioResult result;
    bool open = false;
    size_t at = 0;              //  where the cursor is; of the last time when the list is closed
    for (size_t slot = first; slot < end; slot++){
        if (!open){
            game.open_list();
            open = true;
            switch (cursor){
            case ListCursor::FIRST_PASTURE: at = 0; break;
            case ListCursor::SAME_PASTURE:  at -= at % PASTURE_SIZE; break;
            case ListCursor::LAST_CHOSEN:   break;
            }
        }
        game.move(moves_between_slots(at, slot));
        at = slot;
        if (game.is_empty_slot()){
            result.empty++;
            if (result.prepared == 0 && result.empty >= PASTURE_SIZE){
                result.nothing_there = true;
                break;
            }
            continue;
        }
        game.choose();
        open = false;
        result.prepared++;
    }
    if (open){
        game.close_list();
    }
    return result;
}



//  ---------------------------------------------------------------------
//  The program
//  ---------------------------------------------------------------------

HisuiRibbon_Descriptor::HisuiRibbon_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLA:HisuiRibbon",
        STRING_POKEMON + " LA", "Hisui Ribbon",
        "",
        "Prepare whole pastures of " + STRING_POKEMON + " at the Photography Studio, which gives them the Hisui Ribbon.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
class HisuiRibbon_Descriptor::Stats : public StatsTracker{
public:
    Stats()
        : prepared(m_stats["Prepared"])
        , empty(m_stats["Empty Slots"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Prepared");
        m_display_order.emplace_back("Empty Slots", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& prepared;
    std::atomic<uint64_t>& empty;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> HisuiRibbon_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


HisuiRibbon::HisuiRibbon()
    : HOW_TO(
        "<b>Experimental:</b> not tried on a console, and there were no pictures of the studio to build it with.<br>"
        "<b>What it does:</b> it talks to Dagero in the Photography Studio, chooses \"Prepare a Pokémon\" and takes the next "
        "one of your pastures, again and again. That is enough for the Hisui Ribbon: no picture has to be taken.<br>"
        "<b>Before you start:</b> stand right in front of Dagero, so that A talks to him, with the pasture to begin with as "
        "the first one in the list.<br>"
        "<b>Try one first:</b> turn on \"Only One\" and watch. If a menu goes wrong, change the numbers below. Legends: "
        "Arceus does not show this ribbon: you see it in Pokémon HOME, or after a transfer to a later game."
    )
    , PASTURES(
        "<b>Number of Pastures:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 32
    )
    , FIRST_SLOT(
        "<b>First Slot:</b><br>1 is top left, 30 is bottom right. To go on where the program stopped.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 30
    )
    , ONLY_ONE(
        "<b>Only One:</b><br>Prepare one Pokémon and stop, to see whether the settings are right.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , CURSOR(
        "<b>When the List Opens Again:</b><br>Look where the cursor is when you prepare a second Pokémon by hand.",
        {
            {ListCursor::FIRST_PASTURE, "first",        "The cursor is on the first Pokémon of the first pasture"},
            {ListCursor::SAME_PASTURE,  "same-pasture", "The cursor is on the first Pokémon of the same pasture"},
            {ListCursor::LAST_CHOSEN,   "last-chosen",  "The cursor is on the one that was chosen last"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        ListCursor::FIRST_PASTURE
    )
    , SKIP_EMPTY(
        "<b>Skip Empty Slots:</b><br>Looks at the top right, where the pastures show the chosen Pokémon. Off: every slot "
        "must have a Pokémon.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , DIALOGS_BEFORE_MENU(
        "<b>Dialogs before Dagero's Menu:</b><br>How many times A is pressed after he starts to talk, until his menu is there.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 0, 10
    )
    , MENU_ROW(
        "<b>Place of \"Prepare a Pokémon\" in the Menu:</b><br>1 is the top one.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 6
    )
    , CONFIRMS(
        "<b>Presses of A for a Pokémon:</b><br>One to choose it, and one for each question after that.",
        LockMode::LOCK_WHILE_RUNNING,
        2, 1, 6
    )
    , DIALOG_DELAY(
        "<b>Time per Dialog:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        "1500 ms"
    )
    , LIST_DELAY(
        "<b>Time for the List to Open:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        "3000 ms"
    )
    , NOTIFICATION_STATUS("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(PASTURES);
    PA_ADD_OPTION(FIRST_SLOT);
    PA_ADD_OPTION(ONLY_ONE);
    PA_ADD_OPTION(CURSOR);
    PA_ADD_OPTION(SKIP_EMPTY);
    PA_ADD_OPTION(DIALOGS_BEFORE_MENU);
    PA_ADD_OPTION(MENU_ROW);
    PA_ADD_OPTION(CONFIRMS);
    PA_ADD_OPTION(DIALOG_DELAY);
    PA_ADD_OPTION(LIST_DELAY);
    PA_ADD_OPTION(NOTIFICATIONS);
}



class HisuiRibbon::OnConsole : public StudioGame{
public:
    OnConsole(HisuiRibbon& program, SingleSwitchProgramEnvironment& env, ProControllerContext& context)
        : m_program(program)
        , m_env(env)
        , m_stream(env.console)
        , m_context(context)
    {}

    virtual void open_list() override{
        const Milliseconds dialog_delay = m_program.DIALOG_DELAY;

        for (size_t attempt = 0;; attempt++){
            pbf_press_button(m_context, BUTTON_A, 160ms, 240ms);
            m_context.wait_for_all_requests();
            NormalDialogDetector dialog(m_stream.logger(), m_stream.overlay(), true);
            if (wait_until(m_stream, m_context, std::chrono::seconds(5), {{dialog}}) == 0){
                break;
            }
            if (attempt >= 2){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "Dagero does not talk. Stand right in front of him.",
                    m_stream
                );
            }
        }
        m_context.wait_for(dialog_delay);
        for (uint8_t c = 0; c < m_program.DIALOGS_BEFORE_MENU; c++){
            pbf_press_button(m_context, BUTTON_A, 160ms, dialog_delay);
        }
        for (uint8_t c = 1; c < m_program.MENU_ROW; c++){
            pbf_press_dpad(m_context, DPAD_DOWN, 160ms, 340ms);
        }
        pbf_press_button(m_context, BUTTON_A, 160ms, m_program.LIST_DELAY);
        m_context.wait_for_all_requests();
    }

    virtual void move(const std::vector<ListMove>& moves) override{
        for (ListMove item : moves){
            switch (item){
            case ListMove::NEXT_PASTURE:    pbf_press_button(m_context, BUTTON_R, 160ms, 1840ms); break;
            case ListMove::LEFT:            pbf_press_dpad(m_context, DPAD_LEFT, 160ms, 340ms); break;
            case ListMove::RIGHT:           pbf_press_dpad(m_context, DPAD_RIGHT, 160ms, 340ms); break;
            case ListMove::UP:              pbf_press_dpad(m_context, DPAD_UP, 160ms, 340ms); break;
            case ListMove::DOWN:            pbf_press_dpad(m_context, DPAD_DOWN, 160ms, 340ms); break;
            }
        }
        //  Until the Pokemon at the right is drawn.
        pbf_wait(m_context, 1000ms);
        m_context.wait_for_all_requests();
    }

    virtual bool is_empty_slot() override{
        if (!m_program.SKIP_EMPTY){
            return false;
        }
        //  As in the Self Box Trade: this is white when there is a Pokemon.
        const auto snapshot = m_stream.video().snapshot();
        const bool empty = !is_white(image_stats(extract_box_reference(snapshot, ImageFloatBox(0.925, 0.100, 0.014, 0.030))));
        if (empty){
            m_stream.log("Skipping empty slot.", COLOR_ORANGE);
            m_env.current_stats<HisuiRibbon_Descriptor::Stats>().empty++;
            m_env.update_stats();
        }
        return empty;
    }

    virtual void choose() override{
        for (uint8_t c = 0; c < m_program.CONFIRMS; c++){
            pbf_press_button(m_context, BUTTON_A, 160ms, m_program.DIALOG_DELAY);
        }
        m_context.wait_for_all_requests();
        back_to_player("Did not get out of the studio's menus after choosing a Pokemon.");
        HisuiRibbon_Descriptor::Stats& stats = m_env.current_stats<HisuiRibbon_Descriptor::Stats>();
        stats.prepared++;
        m_env.update_stats();
        send_program_status_notification(m_env, m_program.NOTIFICATION_STATUS);
    }

    virtual void close_list() override{
        back_to_player("Did not get out of the list.");
    }

private:
    void back_to_player(const std::string& error){
        OverworldDetector overworld(m_stream.logger(), m_stream.overlay());
        const int ret = run_until<ProControllerContext>(
            m_stream, m_context,
            [](ProControllerContext& context){
                pbf_mash_button(context, BUTTON_B, 30000ms);
            },
            {{overworld}}
        );
        if (ret < 0){
            m_env.current_stats<HisuiRibbon_Descriptor::Stats>().errors++;
            m_env.update_stats();
            OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::NO_ERROR_REPORT, error, m_stream);
        }
        m_context.wait_for(std::chrono::milliseconds(1000));
    }

private:
    HisuiRibbon& m_program;
    SingleSwitchProgramEnvironment& m_env;
    VideoStream& m_stream;
    ProControllerContext& m_context;
};


void HisuiRibbon::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    //  Connect the controller.
    require_player(env.console, context, BUTTON_LCLICK);

    const size_t first = (size_t)FIRST_SLOT - 1;
    const size_t end = ONLY_ONE ? first + 1 : PASTURE_SIZE * PASTURES;
    OnConsole game(*this, env, context);
    const StudioResult result = prepare_pokemon(game, first, end, CURSOR);

    env.update_stats();
    if (result.nothing_there || (result.prepared == 0 && result.empty > 0)){
        throw UserSetupError(
            env.logger(),
            "Every slot looked empty. If there are Pokemon in it, turn \"Skip Empty Slots\" off."
        );
    }
    send_program_finished_notification(
        env, NOTIFICATION_PROGRAM_FINISH,
        std::to_string(result.prepared) + " prepared."
    );
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

//  A studio with pastures, where the cursor does what the option says.
class MadeUpStudio : public StudioGame{
public:
    std::set<size_t> empty;             //  slots without a Pokemon
    ListCursor cursor = ListCursor::FIRST_PASTURE;
    std::vector<size_t> prepared;
    size_t opened = 0;
    size_t closed = 0;
    std::string wrong;

    virtual void open_list() override{
        expect(!m_open, "opened twice");
        m_open = true;
        opened++;
        switch (cursor){
        case ListCursor::FIRST_PASTURE: m_pasture = 0; m_row = 0; m_column = 0; break;
        case ListCursor::SAME_PASTURE:  m_row = 0; m_column = 0; break;
        case ListCursor::LAST_CHOSEN:   break;
        }
    }
    virtual void move(const std::vector<ListMove>& moves) override{
        expect(m_open, "moved in a closed list");
        for (ListMove item : moves){
            switch (item){
            case ListMove::NEXT_PASTURE:    m_pasture++; break;
            case ListMove::LEFT:            expect(m_column > 0, "over the left edge"); m_column--; break;
            case ListMove::RIGHT:           expect(m_column < 5, "over the right edge"); m_column++; break;
            case ListMove::UP:              expect(m_row > 0, "over the top"); m_row--; break;
            case ListMove::DOWN:            expect(m_row < 4, "over the bottom"); m_row++; break;
            }
        }
    }
    virtual bool is_empty_slot() override{
        return empty.contains(slot());
    }
    virtual void choose() override{
        expect(m_open, "chose in a closed list");
        prepared.push_back(slot());
        m_open = false;
    }
    virtual void close_list() override{
        expect(m_open, "closed twice");
        m_open = false;
        closed++;
    }

private:
    size_t slot() const{
        return m_pasture * 30 + m_row * 6 + m_column;
    }
    void expect(bool ok, const std::string& what){
        if (!ok){
            wrong += what + "\n";
        }
    }

    bool m_open = false;
    size_t m_pasture = 0;
    size_t m_row = 0;
    size_t m_column = 0;
};

class Test_HisuiRibbon : public UnitTest{
public:
    Test_HisuiRibbon() : UnitTest("PokemonLA::HisuiRibbon - a made-up photography studio"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        //  Two pastures with some empty slots, for every place of the cursor.
        for (ListCursor cursor : {ListCursor::FIRST_PASTURE, ListCursor::SAME_PASTURE, ListCursor::LAST_CHOSEN}){
            const std::string name = "cursor " + std::to_string((int)cursor) + ": ";
            MadeUpStudio game;
            game.cursor = cursor;
            game.empty = {0, 5, 6, 29, 30, 31, 40, 59};
            const StudioResult result = prepare_pokemon(game, 0, 60, cursor);
            std::vector<size_t> all;
            for (size_t c = 0; c < 60; c++){
                if (!game.empty.contains(c)){
                    all.push_back(c);
                }
            }
            if (!game.wrong.empty()){
                return name + game.wrong;
            }
            if (game.prepared != all || result.prepared != 52 || result.empty != 8 || result.nothing_there){
                return name + std::to_string(result.prepared) + " prepared, " + std::to_string(result.empty) + " empty";
            }
            //  The list stays open over an empty slot, and is closed at the end.
            if (game.opened != 53 || game.closed != 1){
                return name + "opened " + std::to_string(game.opened) + ", closed " + std::to_string(game.closed);
            }
        }
        {   //  Only one, from the middle.
            MadeUpStudio game;
            const StudioResult result = prepare_pokemon(game, 17, 18, ListCursor::FIRST_PASTURE);
            if (game.prepared != std::vector<size_t>{17} || result.prepared != 1 || game.closed != 0 || !game.wrong.empty()){
                return "only one";
            }
        }
        {   //  Nothing but empty slots: stop after one pasture.
            MadeUpStudio game;
            for (size_t c = 0; c < 300; c++){
                game.empty.insert(c);
            }
            const StudioResult result = prepare_pokemon(game, 0, 300, ListCursor::LAST_CHOSEN);
            if (!result.nothing_there || result.empty != 30 || game.closed != 1){
                return "all empty";
            }
        }
        {
            const std::vector<ListMove> moves = moves_between_slots(4, 61);
            const std::vector<ListMove> wanted = {
                ListMove::NEXT_PASTURE, ListMove::NEXT_PASTURE, ListMove::LEFT, ListMove::LEFT, ListMove::LEFT
            };
            if (moves != wanted || !moves_between_slots(7, 7).empty()){
                return "moves";
            }
        }
        return true;
    }
};

}

void add_tests_HisuiRibbon(UnitTestDatabase& database){
    database.add<Test_HisuiRibbon>();
}



}
}
}
