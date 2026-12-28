/*  AIPlaysAll Arknights (the phone, over USB)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <QDateTime>
#include <QDir>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Options/EditableTableOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "CommonTools/Options/StringSelectOption.h"
#include "ClaudePlays/ClaudePlays_GameCard.h"
#include "AIPlaysAll_ArknightsAI.h"
#include "AIPlaysAll_ArknightsBattle.h"
#include "AIPlaysAll_ArknightsOperators.h"
#include "AIPlaysAll_ArknightsProgram.h"
#include "AIPlaysAll_ArknightsStrategies.h"
#include "AIPlaysAll_ArknightsWorkshop.h"
#include "AIPlaysAll_Arknights.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace PhoneGame;

namespace{


//  ---- The daily round

//  What to make in the Workshop: chosen from the names that the game has.
class WorkshopRow : public EditableTableRow{
public:
    explicit WorkshopRow(EditableTableOption& parent_table)
        : EditableTableRow(parent_table)
        , item(workshop_database(), LockMode::LOCK_WHILE_RUNNING, "Skill Summary - 2")
        , times(LockMode::LOCK_WHILE_RUNNING, 1, 1, 99)
    {
        PA_ADD_OPTION(item);
        PA_ADD_OPTION(times);
    }
    virtual std::unique_ptr<EditableTableRow> clone() const override{
        std::unique_ptr<WorkshopRow> ret = std::make_unique<WorkshopRow>(parent());
        ret->item.set_by_index(item.index());
        ret->times.set(times);
        return ret;
    }

    StringSelectCell item;
    SimpleIntegerCell<uint16_t> times;
};
class WorkshopTable : public EditableTableOption_t<WorkshopRow>{
public:
    WorkshopTable()
        : EditableTableOption_t<WorkshopRow>(
            "<b>What to make in the Workshop:</b><br>From top to bottom, each at most this many times a run.",
            LockMode::LOCK_WHILE_RUNNING
        )
    {}
    virtual std::vector<std::string> make_header() const override{
        return {"Material", "Times"};
    }
    std::vector<WorkshopWish> wishes() const{
        std::vector<WorkshopWish> ret;
        for (const std::unique_ptr<WorkshopRow>& row : copy_snapshot()){
            ret.push_back(WorkshopWish{row->item.slug(), (int)row->times});
        }
        return ret;
    }
};

class DailyRound : public ArknightsProgram{
public:
    DailyRound()
        : ArknightsProgram(
            "<b>What it does:</b> starts the game and goes through the parts below one after the other, each from the "
            "home screen. A part that does not work out is skipped, and named at the end."
        )
        , BASE("<b>Base:</b><br>Collect the products, the orders and the trust.", LockMode::LOCK_WHILE_RUNNING, true)
        , FRIENDS("<b>Friends:</b><br>Visit the Bases of friends, for credits.", LockMode::LOCK_WHILE_RUNNING, true)
        , CREDITS("<b>Credit Store:</b><br>Claim the credits of the day. Nothing is bought.", LockMode::LOCK_WHILE_RUNNING, true)
        , RECRUIT(
            "<b>Recruit:</b><br>Hire who is ready and start new recruitments of nine hours, with the tags that promise "
            "the most stars.",
            LockMode::LOCK_WHILE_RUNNING, true
        )
        , LEAVE_SENIOR(
            "<b>Leave the tag Senior Operator to me:</b><br>A recruitment with Top Operator among its tags is always "
            "left for you to choose. With this on, one with Senior Operator too.",
            LockMode::LOCK_WHILE_RUNNING, false
        )
        , WORKSHOP(
            "<b>Workshop:</b><br>Make the materials of the list below in the Workshop of your Base. It stops when the "
            "materials, the LMD or the Morale of its operator run out.",
            LockMode::LOCK_WHILE_RUNNING, false
        )
        , STAGE(
            "<b>Use up the Sanity:</b><br>Repeat the stage you played last (\"To the most recent stage\") with Auto "
            "Deploy until the Sanity is used up. Without potions.",
            LockMode::LOCK_WHILE_RUNNING, false
        )
        , MISSIONS("<b>Missions:</b><br>Collect the daily and the weekly missions.", LockMode::LOCK_WHILE_RUNNING, true)
        , CLOSE_GAME("<b>Close the game at the end</b>", LockMode::LOCK_WHILE_RUNNING, true)
    {
        PA_ADD_OPTION(BASE);
        PA_ADD_OPTION(FRIENDS);
        PA_ADD_OPTION(CREDITS);
        PA_ADD_OPTION(RECRUIT);
        PA_ADD_OPTION(LEAVE_SENIOR);
        PA_ADD_OPTION(WORKSHOP);
        PA_ADD_OPTION(WORKSHOP_LIST);
        PA_ADD_OPTION(STAGE);
        PA_ADD_OPTION(MISSIONS);
        PA_ADD_OPTION(DOWNLOAD);
        PA_ADD_OPTION(CLOSE_GAME);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        play(env, scope, [&](Host& phone, ArknightsPlayer& player){
            RoundOptions round;
            round.base = BASE;
            round.friends = FRIENDS;
            round.credits = CREDITS;
            round.recruit = RECRUIT;
            round.recruitment.leave_senior = LEAVE_SENIOR;
            if (WORKSHOP){
                round.workshop = WORKSHOP_LIST.wishes();
                if (round.workshop.empty()){
                    phone.log("Workshop: nothing is chosen in the list, so nothing is made.", COLOR_ORANGE);
                }
            }
            round.stage = STAGE;
            round.missions = MISSIONS;
            player.start();
            QStringList missed;
            player.daily_round(round, missed);
            if (CLOSE_GAME){
                phone.stop_app(PACKAGE);
            }
            if (missed.isEmpty()){
                phone.log("The daily round is done.", COLOR_GREEN);
            }else{
                phone.log("The daily round is done, without: " + missed.join(", ") + ". The log above says why.", COLOR_ORANGE);
            }
        });
    }

private:
    BooleanCheckBoxOption BASE;
    BooleanCheckBoxOption FRIENDS;
    BooleanCheckBoxOption CREDITS;
    BooleanCheckBoxOption RECRUIT;
    BooleanCheckBoxOption LEAVE_SENIOR;
    BooleanCheckBoxOption WORKSHOP;
    WorkshopTable WORKSHOP_LIST;
    BooleanCheckBoxOption STAGE;
    BooleanCheckBoxOption MISSIONS;
    BooleanCheckBoxOption CLOSE_GAME;
};


//  ---- A stage, again and again

class RepeatStage : public ArknightsProgram{
public:
    RepeatStage()
        : ArknightsProgram(
            "<b>What it does:</b> starts the stage that is open on the phone again and again, with the game's own Auto "
            "Deploy. Open the page of the stage first (the one with the blue Start button). A stage has Auto Deploy "
            "once you cleared it with 3 stars. With more than one battle a start in the game, each start counts once."
        )
        , TIMES(
            "<b>How many times:</b><br>0: until the Sanity is used up.",
            LockMode::LOCK_WHILE_RUNNING, 0, 0, 9999
        )
        , POTIONS(
            "<b>Sanity potions:</b><br>When the Sanity is used up, take a potion at most this many times. Originite "
            "Prime is never used.",
            LockMode::LOCK_WHILE_RUNNING, 0, 0, 99
        )
    {
        PA_ADD_OPTION(TIMES);
        PA_ADD_OPTION(POTIONS);
        PA_ADD_OPTION(DOWNLOAD);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        play(env, scope, [&](Host&, ArknightsPlayer& player){
            StageOptions options;
            options.times = (int)TIMES;
            options.potions = (int)POTIONS;
            player.repeat_stage(options);
        });
    }

private:
    SimpleIntegerOption<uint32_t> TIMES;
    SimpleIntegerOption<uint32_t> POTIONS;
};


//  ---- Battles by a script

class ScriptText : public TextEditOption{
public:
    ScriptText()
        : TextEditOption(
            "<b>The script:</b><br>One order a line, such as: deploy Myrtle 4,3 right. All of them are in "
            "<a href=\"https://github.com/MajorLOL/AIPlaysAll/blob/main/docs/ARKNIGHTS-SCRIPTS.md\">the guide to the scripts</a>.",
            LockMode::LOCK_WHILE_RUNNING,
            "",
            "stage 1-7\n"
            "deploy Fang 5,4 right\n"
            "at 5 kills: deploy Kroos 4,3 right\n"
            "always skill Kroos"
        )
    {}
    Script script() const{ return read_script(QString::fromStdString(*this)); }
};

enum class ScriptWork{
    PLAY,
    TILES,
};

class BattleScript : public ArknightsProgram{
public:
    BattleScript()
        : ArknightsProgram(
            "<b>What it does:</b> plays battles by a script that you write: who goes where and when, skills, retreats, and "
            "the devices of a stage. For stages without Auto Deploy, for the first time and again.<br>"
            "<b>First</b> choose the squad for the stage in the game, and open the map with the stage on it. With Auto Deploy on, "
            "the program turns it off. A script without a line \"stage\" is for the screen as it is: a battle that is under way, "
            "or a mode with rules of its own.<br>"
            "<b>The tiles:</b> column,row, counted from the top left of the map. For the stages up to 2022 the program has the map; for "
            "others it works out where the tiles are. \"Show the tiles\" draws their numbers on a picture."
        )
        , WORK(
            "<b>What to do:</b>",
            {
                {ScriptWork::PLAY, "play", "Play the script"},
                {ScriptWork::TILES, "tiles", "Show the tiles of the battle that is open"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            ScriptWork::PLAY
        )
        , TIMES(
            "<b>How many times:</b><br>Win each stage of the script this many times. A script without a stage is played this many times.",
            LockMode::LOCK_WHILE_RUNNING, 1, 1, 9999
        )
        , MOST_LOST(
            "<b>Stop after this many lost battles:</b><br>For each stage.",
            LockMode::LOCK_WHILE_RUNNING, 1, 1, 99
        )
    {
        PA_ADD_OPTION(WORK);
        PA_ADD_OPTION(SCRIPT);
        PA_ADD_OPTION(TIMES);
        PA_ADD_OPTION(MOST_LOST);
        PA_ADD_OPTION(DOWNLOAD);
    }

    virtual std::string check_validity() const override{
        const std::string error = ArknightsProgram::check_validity();
        if (!error.empty() || WORK == ScriptWork::TILES){
            return error;
        }
        const Script script = SCRIPT.script();
        if (!script.mistakes.isEmpty()){
            return script.mistakes.join("\n").toStdString();
        }
        if (script.stages.empty() || script.stages.front().orders.empty()){
            return "The script has no orders yet.";
        }
        return std::string();
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        play(env, scope, [&](Host& phone, ArknightsPlayer& player){
            const Script script = SCRIPT.script();
            if (WORK == ScriptWork::TILES){
                show_tiles(phone, script);
                return;
            }
            FightOptions options;
            options.times = (int)TIMES;
            options.most_lost = (int)MOST_LOST;
            options.refuse = [](const Screen& screen, const QPoint& point){
                return QString::fromStdString(Android::phone_touch_refusal(screen, point, *ai_preset().limits, Android::PhoneRules::all(false)));
            };
            int missed = 0;
            for (const StageScript& stage : script.stages){
                if (stage.stage.isEmpty()){
                    for (int turn = 0; turn < options.times; turn++){
                        missed += player.run_script(stage, options);
                    }
                    continue;
                }
                player.open_stage(stage.stage);
                const FightResult result = player.fight(stage, options);
                missed += result.missed;
                phone.log(
                    QString("Stage %1: %2 won, %3 lost").arg(stage.stage).arg(result.won).arg(result.lost)
                        + (result.unknown > 0 ? QString(", %1 whose result was not seen.").arg(result.unknown) : QString(".")),
                    result.lost + result.unknown > 0 ? COLOR_ORANGE : COLOR_BLUE
                );
            }
            if (missed > 0){
                phone.log(QString("The script is done. Orders that did not work out: %1. The log above says why.").arg(missed), COLOR_ORANGE);
            }else{
                phone.log("The script is done.", COLOR_GREEN);
            }
        });
    }

private:
    static void show_tiles(Host& phone, const Script& script){
        //  (A map that the script has is drawn as it is written there: to see whether it is right.)
        Battle battle(phone, script.stages.empty() ? std::nullopt : script.stages.front().map, BattleRules());
        if (!battle.there_is_one(20)){
            throw GameStopped{"There is no battle on the screen. Start one, wait until there is enough DP for a card, and press Start again."};
        }
        const QImage tiles = battle.tiles_picture();
        if (tiles.isNull()){
            phone.keep_picture(phone.picture(), "tiles not found");
            throw GameStopped{"The tiles could not be worked out. Wait until there is enough DP for a card that can stand on many tiles, and press Start again."};
        }
        const QString folder = QString::fromStdString(USER_FILE_PATH() + "Arknights");
        const QString file = folder + "/Tiles-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".png";
        if (!QDir().mkpath(folder) || !tiles.save(file)){
            throw GameStopped{"The picture could not be saved in " + folder + "."};
        }
        phone.log("For the script: " + battle.map()->text(), COLOR_BLUE);
        phone.log("The picture with the tiles: " + file, COLOR_GREEN);
    }

    EnumDropdownOption<ScriptWork> WORK;
    ScriptText SCRIPT;
    SimpleIntegerOption<uint32_t> TIMES;
    SimpleIntegerOption<uint32_t> MOST_LOST;
};


//  ---- Recruit

class Recruit : public ArknightsProgram{
public:
    Recruit()
        : ArknightsProgram(
            "<b>What it does:</b> hires who is ready and fills the empty slots: it reads the five tags, chooses those "
            "that promise the most stars and starts a recruitment of nine hours. A recruitment with the tag Top Operator is always left for you to choose."
        )
        , MOST(
            "<b>New recruitments:</b><br>Start at most this many. Each one takes a Recruitment Permit.",
            LockMode::LOCK_WHILE_RUNNING, 4, 0, 4
        )
        , LEAVE_SENIOR(
            "<b>Leave the tag Senior Operator to me:</b><br>A recruitment with Top Operator among its tags is always "
            "left for you to choose. With this on, one with Senior Operator too.",
            LockMode::LOCK_WHILE_RUNNING, false
        )
        , REFRESH(
            "<b>Refresh the tags:</b><br>When no tag promises more than 3 stars, ask for new tags as long as the game "
            "allows it.",
            LockMode::LOCK_WHILE_RUNNING, true
        )
    {
        PA_ADD_OPTION(MOST);
        PA_ADD_OPTION(LEAVE_SENIOR);
        PA_ADD_OPTION(REFRESH);
        PA_ADD_OPTION(DOWNLOAD);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        play(env, scope, [&](Host&, ArknightsPlayer& player){
            RecruitOptions options;
            options.most = (int)MOST;
            options.leave_senior = LEAVE_SENIOR;
            options.refresh = REFRESH;
            //  Recruit stays as it is when it is open already. Otherwise the game is brought to its home screen first.
            if (place_of(player.look()) != Place::RECRUIT){
                player.start();
            }
            player.open_recruit();
            player.recruit(options);
        });
    }

private:
    SimpleIntegerOption<uint32_t> MOST;
    BooleanCheckBoxOption LEAVE_SENIOR;
    BooleanCheckBoxOption REFRESH;
};


//  ---- Who the player has

class WriteOperatorList : public ArknightsProgram{
public:
    WriteOperatorList()
        : ArknightsProgram(
            "<b>What it does:</b> goes through the Operator page of the game and writes down who you have: name, stars, "
            "class and level. Someone's Elite phase is filled in only where the level proves it (above level 80 is Elite 2 for a "
            "6-star operator) and stays empty otherwise. Potential and skills are pictures in the game and are not in the list.<br>"
            "<b>Where it goes:</b> to two files on this computer, a table (.csv) and a .json, in the folder \"Arknights\" "
            "of the program's files. The log says where. The program never sends the list anywhere: upload it yourself where you want it."
        )
        , CLOSE_GAME("<b>Close the game at the end</b>", LockMode::LOCK_WHILE_RUNNING, false)
    {
        PA_ADD_OPTION(DOWNLOAD);
        PA_ADD_OPTION(CLOSE_GAME);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        play(env, scope, [&](Host& phone, ArknightsPlayer& player){
            player.start();
            const OperatorList list = player.read_operators();
            if (CLOSE_GAME){
                phone.stop_app(PACKAGE);
            }
            if (list.not_read > 0){
                phone.log(
                    QString("Cards that could not be read, so not on the list: %1 (near %2).").arg(list.not_read).arg(list.near_those.join(", ")),
                    COLOR_ORANGE
                );
            }
            const QString folder = QString::fromStdString(USER_FILE_PATH() + "Arknights");
            const QString saved = save_operators(list, folder, QDateTime::currentDateTime());
            if (saved.isEmpty()){
                throw GameStopped{"The list could not be saved in " + folder + "."};
            }
            phone.log(QString("%1 operators, saved as %2.csv and .json").arg(list.operators.size()).arg(saved), COLOR_GREEN);
        });
    }

private:
    BooleanCheckBoxOption CLOSE_GAME;
};


//  ---- Integrated Strategies: a start with 2 Plans

enum class FloorsBy{
    PLAYER,
    AI,
};

class StartWithPlans : public ArknightsProgram{
public:
    StartWithPlans()
        : ArknightsProgram(
            "<b>What it does:</b> looks for a run of Integrated Strategies, <b>Sarkaz's Furnaceside Fables</b>, that begins with the "
            "support reward \"Ready your mind\" (Gain 2 Plans). It begins a run, chooses the squad and reads the three rewards. With "
            "this one among them it takes it and stops: the run is yours.<br>"
            "<b>Why each try takes a while:</b> the game offers these rewards only when the run before it cleared two floors. So after "
            "other rewards that run has to reach floor 3 (Ashforged Ruins). There the program gives it up by itself, and begins the next one.<br>"
            "<b>First</b> open the page of the theme on the phone, with Regular Operations and the difficulty you want. "
            "<b>A run under way that is on floor 3 or later is given up at once</b>; one before that is played on."
        )
        , SQUAD(
            "<b>Squad:</b><br>For every run. It has to be unlocked.",
            strategy_squad_database(), LockMode::LOCK_WHILE_RUNNING, "Leader Squad"
        )
        , FLOORS_BY(
            "<b>Who plays the first two floors:</b><br>You: the program only watches the screen meanwhile, touches nothing, and takes over at "
            "floor 3. An AI: that of the panel \"AI Assistant\", whose service bills you for each request. It is slow and loses "
            "runs, and nobody has tried yet how far it gets.",
            {
                {FloorsBy::PLAYER, "player", "I play them"},
                {FloorsBy::AI, "ai", "An AI plays them (costs money)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            FloorsBy::PLAYER
        )
        , MOST_RUNS(
            "<b>Stop after this many runs:</b><br>0: no limit.",
            LockMode::LOCK_WHILE_RUNNING, 20, 0, 9999
        )
        , PAUSE(
            "<b>Seconds before the next run:</b><br>On the page of the theme, so that you can change the difficulty there: an easy one for "
            "the two floors, say, and your own for the run you look for. The program does not change it.",
            LockMode::LOCK_WHILE_RUNNING, 20, 0, 600
        )
        , MODEL(
            "<b>Model:</b><br>(Only when the program's AI plays.) The smallest model is the fastest and by far the "
            "cheapest, and enough for simple goals. A larger one finds its way better, and costs many times more.",
            {
                {ClaudePlays::Model::HAIKU,  "haiku",    "Claude Haiku 5.5 (fastest, cheapest)"},
                {ClaudePlays::Model::SONNET, "sonnet",   "Claude Sonnet 5.6 (about 20 times the price)"},
                {ClaudePlays::Model::OPUS,   "opus",     "Claude Opus 5.6 (about 40 times the price)"},
                {ClaudePlays::Model::FABLE,  "fable",    "Claude Fable 5.2 (about 80 times the price)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            ClaudePlays::Model::HAIKU
        )
        , MAX_ACTIONS(
            "<b>Stop after actions, for each run:</b><br>(Only when an AI plays.) An action is one thing the AI has the program do: a look, "
            "a touch, a swipe, a wait.",
            LockMode::LOCK_WHILE_RUNNING, 600, 1, 100000
        )
        , MAX_COST(
            "<b>Stop at a cost of (US dollars), for all runs together:</b><br>(Only when an AI plays.) Estimated from the public prices; "
            "the invoice is what counts. 0: no limit.",
            LockMode::LOCK_WHILE_RUNNING, 2.00, 0, 1000
        )
        , NOTIFICATION_FOUND("2 Plans found", true, true)
        , NOTIFICATION_YOUR_TURN("Your turn", true, false)
        , NOTIFICATIONS({
            &NOTIFICATION_FOUND,
            &NOTIFICATION_YOUR_TURN,
            &NOTIFICATION_PROGRAM_FINISH,
            &NOTIFICATION_ERROR_FATAL,
        })
    {
        PA_ADD_OPTION(SQUAD);
        PA_ADD_OPTION(FLOORS_BY);
        PA_ADD_OPTION(MOST_RUNS);
        PA_ADD_OPTION(PAUSE);
        PA_ADD_OPTION(MODEL);
        PA_ADD_OPTION(MAX_ACTIONS);
        PA_ADD_OPTION(MAX_COST);
        PA_ADD_OPTION(DOWNLOAD);
        PA_ADD_OPTION(NOTIFICATIONS);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        const bool ai = FLOORS_BY == FloorsBy::AI;
        if (ai){
            const std::string unavailable = ClaudePlays::PlaySession::why_unavailable(scope);
            if (!unavailable.empty()){
                throw UserSetupError(env.logger(), unavailable);
            }
        }
        play(env, scope, [&](Host& phone, ArknightsPlayer& player){
            PlansOptions options;
            options.squad = SQUAD.slug();
            options.most_runs = (int)MOST_RUNS;
            options.pause_seconds = (int)PAUSE;
            options.your_turn = [&](const QString& what){
                send_program_notification(env, NOTIFICATION_YOUR_TURN, COLOR_PURPLE, "Your turn", {{"Arknights:", what.toStdString()}}, "");
            };
            double spent = 0;
            if (ai){
                options.play_two_floors = [&]{ let_ai_play(env, scope, phone, spent); };
            }
            const PlansResult result = player.look_for_plans(options);
            if (result.found){
                const std::string what = result.chosen
                    ? "The run on the phone begins with 2 Plans: go on with it yourself."
                    : "\"Ready your mind\" (2 Plans) is on the phone: choose it yourself, and go on with that run.";
                env.log(what, COLOR_GREEN);
                send_program_notification(env, NOTIFICATION_FOUND, COLOR_GREEN, "2 Plans found", {{"Arknights:", what}}, "");
            }else{
                phone.log(
                    QString("No start with 2 Plans. Runs: %1, with rewards to choose from: %2.").arg(result.runs).arg(result.looked),
                    COLOR_ORANGE
                );
            }
        });
        send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    }

private:
    void let_ai_play(ProgramEnvironment& env, CancellableScope& scope, Host& phone, double& spent) const{
        const double most = MAX_COST;
        ClaudePlays::Limits limits;
        limits.max_actions = (uint64_t)(uint32_t)MAX_ACTIONS;
        limits.max_cost = most > 0 ? most - spent : 0;
        if (most > 0 && limits.max_cost <= 0){
            throw GameStopped{"The AI has cost what it may. The run is still there: play it on yourself, or raise the limit."};
        }
        const ClaudePlays::Model model = MODEL;
        const std::unique_ptr<ClaudePlays::Game> game = make_two_floors_game(env.logger(), phone);
        TwoFloorsHost host(phone, scope);
        ClaudePlays::PlaySession session(ClaudePlays::make_setup(*game, model));
        env.log(
            "The AI plays the first two floors: " + ClaudePlays::PlaySession::who_answers(scope, ClaudePlays::model_id(model)) + ", at most "
                + std::to_string(limits.max_actions) + " actions"
                + (limits.max_cost > 0 ? ", at most about " + ClaudePlays::money(limits.max_cost) : std::string(", no cost limit")) + ".",
            COLOR_BLUE
        );
        const ClaudePlays::Ending ending = ClaudePlays::play(host, *game, session, TWO_FLOORS_GOAL, limits);
        spent += ending.usage.for_budget(limits.max_cost);
        if (ending.failed){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, ending.summary);
        }
        env.log("AI Plays: " + ending.summary, ending.reached ? COLOR_BLUE : COLOR_ORANGE);
        if (host.look() == TwoFloorsHost::Run::UNDER_WAY){
            throw GameStopped{
                "The AI stopped before floor 3. The run is still there: play it on yourself, or press Start again. " + QString::fromStdString(ending.words)
            };
        }
    }

    StringSelectOption SQUAD;
    EnumDropdownOption<FloorsBy> FLOORS_BY;
    SimpleIntegerOption<uint32_t> MOST_RUNS;
    SimpleIntegerOption<uint32_t> PAUSE;
    EnumDropdownOption<ClaudePlays::Model> MODEL;
    SimpleIntegerOption<uint32_t> MAX_ACTIONS;
    FloatingPointOption MAX_COST;
    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationOption NOTIFICATION_YOUR_TURN;
    EventNotificationsOption NOTIFICATIONS;
};


}   //  namespace


ArknightsList::ArknightsList()
    : PanelListDescriptor(LIST_NAME)
{
    m_icon = QImage_to_ImageRGB32(ClaudePlays::make_game_card(LIST_NAME, qRgb(0x2b, 0x30, 0x38)));
}

std::vector<PanelEntry> ArknightsList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- Arknights (experimental) ----");
    ret.emplace_back(std::make_unique<ArknightsDescriptor>(
        "AIPlaysAll:ArknightsDailyRound", "Daily Round",
        "Collects the Base, visits friends, claims credits, recruits and collects the missions.",
        make<DailyRound>
    ));
    ret.emplace_back(std::make_unique<ArknightsDescriptor>(
        "AIPlaysAll:ArknightsRepeatStage", "Repeat a Stage",
        "Plays the open stage again and again with Auto Deploy, until the Sanity is used up.",
        make<RepeatStage>
    ));
    ret.emplace_back(std::make_unique<ArknightsDescriptor>(
        "AIPlaysAll:ArknightsBattleScript", "Battle Script",
        "Plays battles by a script of yours: who is deployed where and when, with skills and retreats.",
        make<BattleScript>
    ));
    ret.emplace_back(std::make_unique<ArknightsDescriptor>(
        "AIPlaysAll:ArknightsRecruit", "Recruit",
        "Hires who is ready and recruits again, with the tags that promise the most stars.",
        make<Recruit>
    ));
    ret.emplace_back(std::make_unique<ArknightsDescriptor>(
        "AIPlaysAll:ArknightsOperatorList", "Operator List",
        "Writes down the operators you have, in a file on this computer.",
        make<WriteOperatorList>
    ));
    ret.emplace_back(std::make_unique<ArknightsDescriptor>(
        "AIPlaysAll:ArknightsStartWithPlans", "Start with 2 Plans",
        "Integrated Strategies, Sarkaz's Furnaceside Fables: begins runs until one starts with 2 Plans. Two floors of each run are played by you or an AI.",
        make<StartWithPlans>
    ));
    ret.emplace_back(Android::make_phone_play(ai_preset()));
    return ret;
}


}
}
}
