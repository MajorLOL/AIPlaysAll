/*  AIPlaysAll Pokémon on the Nintendo 3DS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <memory>
#include <string>
#include <vector>
#include <QDateTime>
#include <QDir>
#include <QImage>
#include <QString>
#include <QStringList>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "ClaudePlays/ClaudePlays_GameCard.h"
#include "AIPlaysAll_Commentary.h"
#include "AIPlaysAll_3DS.h"
#include "AIPlaysAll_3DSLink.h"
#include "AIPlaysAll_3DSPokemonAdapter.h"
#include "AIPlaysAll_3DSPokemonHunt.h"
#include "AIPlaysAll_3DSPokemon.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{

using namespace Hunts;


const char* const XY_LIST_NAME = "Pokémon X and Y";


namespace{


struct HuntStats : public StatsTracker{
    HuntStats()
        : resets(m_stats["Resets"])
        , eggs(m_stats["Eggs"])
        , hatched(m_stats["Hatched"])
        , normal(m_stats["Not shiny"])
        , shinies(m_stats["Shinies"])
    {
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Eggs", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Hatched", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Not shiny");
        m_display_order.emplace_back("Shinies");
    }
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& eggs;
    std::atomic<uint64_t>& hatched;
    std::atomic<uint64_t>& normal;
    std::atomic<uint64_t>& shinies;
};


//  The normal summaries of one hunt, kept as pictures in the user's folder: so
//  the next run goes on with them, and a person can look at them.
class SummaryFolder{
public:
    explicit SummaryFolder(const std::string& code)
        : m_folder(QString::fromStdString(USER_FILE_PATH() + "3DS/Normal-" + code + "/"))
    {}

    void load(NormalSummaries& normal) const{
        for (const QString& name : QDir(m_folder).entryList({"normal-*-top-1.png"}, QDir::Files, QDir::Name)){
            const SummaryPictures one = read(name.left(name.size() - (qsizetype)QString("top-1.png").size()));
            if (one.valid()){
                normal.learn(one);
            }
        }
    }
    void add(const SummaryPictures& pictures, bool by_person){
        const QStringList there = QDir(m_folder).entryList({"normal-*-top-1.png"}, QDir::Files, QDir::Name);
        //  (What a person said is always kept.)
        if (!by_person && there.size() >= 12){
            return;
        }
        int number = 1;
        if (!there.isEmpty()){
            number = there.last().section('-', 1, 1).toInt() + 1;
        }
        write(QString("normal-%1-").arg(number, 3, 10, QChar('0')), pictures);
    }

    //  The one that a person has to look at.
    SummaryPictures asked() const{
        return read("asked-");
    }
    void set_asked(const SummaryPictures& pictures){
        remove("asked-*");
        if (pictures.valid()){
            write("asked-", pictures);
        }
    }

    void forget(){
        remove("normal-*");
        remove("asked-*");
    }

private:
    void write(const QString& start, const SummaryPictures& pictures) const{
        QDir().mkpath(m_folder);
        for (size_t c = 0; c < pictures.top.size(); c++){
            (void)pictures.top[c].save(m_folder + start + "top-" + QString::number(c + 1) + ".png");
        }
        for (size_t c = 0; c < pictures.bottom.size(); c++){
            (void)pictures.bottom[c].save(m_folder + start + "low-" + QString::number(c + 1) + ".png");
        }
    }
    SummaryPictures read(const QString& start) const{
        SummaryPictures out;
        for (int c = 1;; c++){
            const QImage top(m_folder + start + "top-" + QString::number(c) + ".png");
            const QImage bottom(m_folder + start + "low-" + QString::number(c) + ".png");
            if (top.isNull() || bottom.isNull()){
                return out;
            }
            out.top.push_back(top);
            out.bottom.push_back(bottom);
        }
    }
    void remove(const QString& pattern) const{
        QDir folder(m_folder);
        for (const QString& name : folder.entryList({pattern}, QDir::Files)){
            (void)folder.remove(name);
        }
    }

    const QString m_folder;
};


class ProgramHost : public HuntHost{
public:
    ProgramHost(ProgramEnvironment& env, SummaryFolder& folder)
        : m_env(env)
        , m_stats(env.current_stats<HuntStats>())
        , m_folder(folder)
        , m_way(QString::fromStdString(USER_FILE_PATH()) + "3DS/Way-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + "/")
    {}

    virtual void log(const std::string& text, Color color) override{
        m_env.log(text, color);
    }
    virtual void count(HuntCount what) override{
        switch (what){
        case HuntCount::RESET:      m_stats.resets++;   break;
        case HuntCount::NORMAL:     m_stats.normal++;   break;
        case HuntCount::EGG:        m_stats.eggs++;     break;
        case HuntCount::HATCHED:    m_stats.hatched++;  break;
        case HuntCount::SHINY:      m_stats.shinies++;  break;
        }
        m_env.update_stats();
    }
    virtual std::string save(const QImage& picture, const std::string& name) override{
        if (!m_told){
            m_told = true;
            m_env.log("A picture after every button is saved in " + m_way.toStdString());
        }
        QDir().mkpath(m_way);
        const QString file = m_way + QString::fromStdString(name) + ".png";
        return picture.save(file) ? file.toStdString() : std::string();
    }
    virtual void keep_normal(const SummaryPictures& pictures, bool by_person) override{
        m_folder.add(pictures, by_person);
        if (by_person){
            m_folder.set_asked(SummaryPictures());
        }
    }

private:
    ProgramEnvironment& m_env;
    HuntStats& m_stats;
    SummaryFolder& m_folder;
    const QString m_way;
    bool m_told = false;
};


//  The 3DS over the route that the user chose, with a picture of both screens
//  already there. Throws when it is not.
std::unique_ptr<Handheld> open_handheld(ProgramEnvironment& env, CancellableScope& scope, const LinkOption& link){
    std::unique_ptr<Pad> pad = link.open_pad(env.logger(), scope);
    std::unique_ptr<Stream> stream = link.make_stream(env.logger(), 75, true);
    stream->start();
    wait_for_pictures(scope, *stream, 30000);
    return std::make_unique<ConsoleHandheld<Pad, Stream>>(scope, std::move(pad), std::move(stream), clock_ms);
}

std::vector<KeyStep> keys_of(ProgramEnvironment& env, const StringOption& option, const char* what){
    std::vector<KeyStep> steps;
    const std::string wrong = parse_keys(option, steps);
    if (!wrong.empty()){
        throw UserSetupError(env.logger(), std::string(what) + ": " + wrong);
    }
    return steps;
}

//  What the end of a hunt means for the program: a message, or an error.
//  "not_shiny": what to do when it is a normal one after all.
void finish(
    ProgramEnvironment& env, SummaryFolder& folder, const HuntResult& result, const std::string& not_shiny,
    EventNotificationOption& shiny, EventNotificationOption& finished
){
    //  (After an error, the one that was asked about before is still the question.)
    if (result.end != HuntEnd::TROUBLE || result.summary.valid()){
        folder.set_asked(result.summary);
    }
    const ImageRGB32 picture = QImage_to_ImageRGB32(result.picture);
    std::string file;
    if (result.end == HuntEnd::SHINY || result.end == HuntEnd::LOOK){
        const QString name = QString::fromStdString(USER_FILE_PATH()) + "3DS/3DS-" +
            QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".png";
        if (result.picture.save(name)){
            file = " Picture: " + name.toStdString();
        }
    }
    const std::string AFTER = " Shiny: save the game and keep it. Not shiny: " + not_shiny;
    switch (result.end){
    case HuntEnd::SHINY:
        env.log(result.text + " A shiny? Look at the 3DS." + AFTER + file, COLOR_GREEN);
        send_program_notification(
            env, shiny, COLOR_YELLOW, "Shiny found!",
            {
                {"How it was seen:", result.text},
                {"What now:", "The program stopped with its summary open." + AFTER},
            },
            "", picture, true
        );
        Commentary::comment_on(Commentary::Event::SHINY, "a shiny Pokemon");
        send_program_finished_notification(env, finished, "Stopped at a shiny (or a Pokémon in other colours).");
        return;
    case HuntEnd::LOOK:
        env.log(result.text + " It can be a shiny: look at the 3DS." + AFTER + file, COLOR_ORANGE);
        send_program_notification(
            env, shiny, COLOR_ORANGE, "Look at the 3DS",
            {
                {"Why it stopped:", result.text},
                {"What now:", "It can be a shiny, so nothing was reset." + AFTER},
            },
            "", picture, true
        );
        send_program_finished_notification(env, finished, "Stopped: look at the 3DS.");
        return;
    case HuntEnd::FIRST:
        env.log(result.text, COLOR_BLUE);
        send_program_finished_notification(env, finished, result.text, picture);
        return;
    case HuntEnd::FINISHED:
        env.log(result.text, COLOR_BLUE);
        send_program_finished_notification(env, finished, result.text, picture);
        return;
    case HuntEnd::TROUBLE:
        throw OperationFailedExceptionWithScreenshot(
            ErrorReportMode::NO_ERROR_REPORT, result.text, nullptr, QImage_to_ImageRGB32(result.picture)
        );
    }
}


//  About the picture, for both programs.
const char* const PICTURE_NOTE =
    "<b>The picture:</b> the summaries are compared with the pictures of the normal ones. That was made for the picture over Wi-Fi "
    "and tried on drawn screens, not on a 3DS. With a control board the picture comes from the window of cc3dsfs: that was tried "
    "even less. Stay with one of the two during a hunt, and do not change that window. After a change, choose \"Forget the old "
    "ones first\".";


//  ---- Gifts

enum class OnScreen{ GAME, NORMAL_ONE };

IntegerEnumDropdownDatabase gift_database(GiftGame game){
    IntegerEnumDropdownDatabase database;
    size_t index = 0;
    for (const GiftInfo* gift : gifts_of(game)){
        database.add(index++, gift->code, gift->name, true);
    }
    return database;
}

class GiftReset : public ComputerProgramInstance{
public:
    explicit GiftReset(GiftGame game)
        : m_game(game)
        , SETUP_TEXT(
            "<b>Experimental:</b> new, and not tried on a 3DS yet: tell us how it goes. <b>What it needs:</b> a 3DS that works "
            "with the program \"Connect the 3DS\" (in the list Nintendo 2DS/3DS), over Wi-Fi or with a control board: run that one first, "
            "it says what each of the two needs.<br>"
            "<b>Before you start:</b> have one Pokémon in the party, so that the gift comes in the second place, and save in front of "
            "the person who gives it. The program resets the game, takes the gift, opens its summary and compares it with the "
            "ones that were not shiny: a shiny has a red star there, and other colours. When anything is different it stops "
            "and leaves the Pokémon on the screen; it only resets after one that is clearly normal.<br>"
            "<b>The first time</b> it takes one gift and stops: look whether the summary of the gift is open. The pictures of "
            "every button are in the folder 3DS of the user files. The buttons below are a first guess; change them until "
            "it gets there. Then choose \"a Pokémon that is not shiny\" below, and start again."
        )
        , PLACES(gift_places(game))
        , LOCKED(
            game == GiftGame::XY
                ? "<b>Never shiny in X and Y:</b> Korrina's Lucario, the Snorlax on Route 7, Xerneas, Yveltal, Zygarde, Mewtwo, "
                  "Articuno, Zapdos and Moltres. There is no hunt for them, and none can be made."
                : "<b>Never shiny gifts in Ultra Sun and Ultra Moon:</b> Zygarde, Cosmog, and the Pokémon of Totem size. The first "
                  "partner (nothing can be saved before it) and the Egg with Eevee are not for this program."
        )
        , GIFT("<b>The gift:</b>", gift_database(game), LockMode::LOCK_WHILE_RUNNING, 0)
        , NOW(
            "<b>What is on the 3DS now:</b><br>After the program stopped at one that is not shiny, choose the second one: it is "
            "remembered, and the hunt goes on. The program sets this back by itself.",
            {
                {OnScreen::GAME, "game", "The game, saved in front of the gift"},
                {OnScreen::NORMAL_ONE, "normal", "The summary of a Pokémon that is not shiny: remember it and go on"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            OnScreen::GAME
        )
        , TO_WORLD(
            false,
            "<b>Buttons to the game:</b><br>From the title until the player can walk.",
            LockMode::LOCK_WHILE_RUNNING,
            "A, WAIT:2500, A, WAIT:5000",
            "A, WAIT:2500, A, WAIT:5000"
        )
        , TAKE(
            false,
            "<b>Buttons to the gift:</b><br>A until you said yes to the gift, then B: B goes through the rest and says no to "
            "a nickname. An A too many opens the keyboard for the name.",
            LockMode::LOCK_WHILE_RUNNING,
            "A*6, B*12",
            "A*6, B*12"
        )
        , TO_SUMMARY(
            false,
            "<b>Buttons to its summary:</b><br>To the page with its picture and its stats (HP, Attack and so on). Other pages look "
            "alike for every Pokémon, and the program stops after a few that are alike. The menu opens with X.",
            LockMode::LOCK_WHILE_RUNNING,
            "X, WAIT:800, A, WAIT:1200, RIGHT, A, A",
            "X, WAIT:800, A, WAIT:1200, RIGHT, A, A"
        )
        , PRESS_GAP(
            "<b>Wait after each button (ms):</b>",
            LockMode::LOCK_WHILE_RUNNING,
            900, 200, 10000
        )
        , TITLE_MS(
            "<b>Wait for the title (ms):</b><br>After the reset.",
            LockMode::LOCK_WHILE_RUNNING,
            12000, 2000, 60000
        )
        , RESETS(
            "<b>Resets:</b><br>At most this many (0: until a shiny).",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 100000
        )
        , SAVE_STEPS(
            "<b>Save a picture after every button:</b><br>For finding the right buttons, in the folder 3DS of the user files. Always done "
            "the first time.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , FORGET(
            "<b>Forget the old ones first:</b><br>Forget the summaries of this gift that were remembered as normal: for another "
            "game, another language or another kind of fossil. The program sets this back by itself.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , NOTIFICATION_SHINY("Shiny found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
        , NOTIFICATIONS({
            &NOTIFICATION_SHINY,
            &NOTIFICATION_PROGRAM_FINISH,
            &NOTIFICATION_ERROR_FATAL,
        })
    {
        PA_ADD_OPTION(SETUP_TEXT);
        PA_ADD_STATIC(PICTURE);
        PA_ADD_OPTION(LINK);
        PA_ADD_OPTION(PLACES);
        PA_ADD_OPTION(LOCKED);
        PA_ADD_OPTION(GIFT);
        PA_ADD_OPTION(NOW);
        PA_ADD_OPTION(TO_WORLD);
        PA_ADD_OPTION(TAKE);
        PA_ADD_OPTION(TO_SUMMARY);
        PA_ADD_OPTION(PRESS_GAP);
        PA_ADD_OPTION(TITLE_MS);
        PA_ADD_OPTION(RESETS);
        PA_ADD_OPTION(SAVE_STEPS);
        PA_ADD_OPTION(FORGET);
        PA_ADD_OPTION(NOTIFICATIONS);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        const std::vector<const GiftInfo*> list = gifts_of(m_game);
        const size_t index = std::min(GIFT.current_value(), list.size() - 1);
        const GiftInfo& gift = *list[index];
        env.log(
            PROGRAM_NAME + " build " + PROGRAM_BUILD + " (" + (m_game == GiftGame::XY ? "X and Y" : "Ultra Sun and Ultra Moon") +
            ": Shiny Hunt - Gift Reset, " + gift.name + ", experimental)",
            COLOR_BLUE
        );

        GiftHunt hunt;
        hunt.timing.press_gap_ms = (int)(uint32_t)PRESS_GAP;
        hunt.timing.title_ms = (int)(uint32_t)TITLE_MS;
        hunt.to_world = keys_of(env, TO_WORLD, "Buttons to the game");
        hunt.take = keys_of(env, TAKE, "Buttons to the gift");
        hunt.to_summary = keys_of(env, TO_SUMMARY, "Buttons to its summary");
        hunt.resets = RESETS;
        hunt.alike = gift.always_the_same ? 24 : 6;
        hunt.save_every_step = SAVE_STEPS;
        hunt.this_one_is_normal = NOW == OnScreen::NORMAL_ONE;

        SummaryFolder folder(gift.code);
        if (FORGET){
            folder.forget();
            FORGET = false;
        }
        NormalSummaries normal;
        folder.load(normal);
        const SummaryPictures asked = folder.asked();
        env.log(std::to_string(normal.count()) + " normal summaries of before are known.");

        const std::unique_ptr<Handheld> handheld = open_handheld(env, scope, LINK);
        //  Not for the next start: then a shiny can be on the screen.
        NOW.set(OnScreen::GAME);
        ProgramHost host(env, folder);
        const HuntResult result = run_gift_hunt(*handheld, host, normal, hunt, asked);
        finish(
            env, folder, result,
            "start again with \"The summary of a Pokémon that is not shiny\" chosen under \"What is on the 3DS now\".",
            NOTIFICATION_SHINY, NOTIFICATION_PROGRAM_FINISH
        );
    }

private:
    const GiftGame m_game;
    StaticTextOption SETUP_TEXT;
    StaticTextOption PICTURE{PICTURE_NOTE};
    LinkOption LINK;
    StaticTextOption PLACES;
    StaticTextOption LOCKED;
    IntegerEnumDropdownOption GIFT;
    EnumDropdownOption<OnScreen> NOW;
    StringOption TO_WORLD;
    StringOption TAKE;
    StringOption TO_SUMMARY;
    SimpleIntegerOption<uint32_t> PRESS_GAP;
    SimpleIntegerOption<uint32_t> TITLE_MS;
    SimpleIntegerOption<uint32_t> RESETS;
    BooleanCheckBoxOption SAVE_STEPS;
    BooleanCheckBoxOption FORGET;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationsOption NOTIFICATIONS;
};

class GiftReset_Descriptor : public ComputerProgramDescriptor{
public:
    explicit GiftReset_Descriptor(GiftGame game)
        : ComputerProgramDescriptor(
            game == GiftGame::XY ? "AIPlaysAll:XYGiftReset" : "AIPlaysAll:USUMGiftReset",
            game == GiftGame::XY ? XY_LIST_NAME : USUM_LIST_NAME, "Shiny Hunt - Gift Reset",
            "",
            game == GiftGame::XY
                ? "Soft-reset a Pokémon that somebody gives you (Lapras, a first partner, a fossil) until its summary shows a shiny."
                : "Soft-reset a Pokémon that somebody gives you (Poipole, Type: Null, a fossil) until its summary shows a shiny.",
            PanelQualityStanding::EXPERIMENTAL
        )
        , m_game(game)
    {}
    virtual std::unique_ptr<StatsTracker> make_stats() const override{
        return std::make_unique<HuntStats>();
    }
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override{
        return std::make_unique<GiftReset>(m_game);
    }

private:
    const GiftGame m_game;
};


//  ---- Eggs

enum class EggTask{ COLLECT, HATCH, LEARN };

class EggProgram : public ComputerProgramInstance{
public:
    EggProgram()
        : SETUP_TEXT(
            "<b>Experimental:</b> new, and not tried on a 3DS yet: tell us how it goes. <b>What it needs:</b> a 3DS that works "
            "with the program \"Connect the 3DS\" (in the list Nintendo 2DS/3DS), over Wi-Fi or with a control board: run that one first, "
            "it says what each of the two needs.<br>"
            "<b>Before you start:</b> leave two Pokémon that fit together in the Day Care on Route 7 (two from games in different "
            "languages give more shinies). Have one Pokémon in the party, best one with Flame Body or Magma Armor (eggs hatch in half the "
            "steps), and stand right in front of the Day-Care Man, on the Bicycle and without an egg that waits. Save there.<br>"
            "<b>Once per kind of Pokémon:</b> hatch one egg yourself. If it is not shiny, open its summary, choose \"Remember a "
            "normal one\" below and press Start: that is what the others are compared with.<br>"
            "<b>What it does:</b> resets the game, rides back and forth and asks the man until the party has its eggs, rides until "
            "they hatch, and looks at the summary of each. When anything is different it stops and leaves it all as it is. When "
            "all of them are normal it resets the game and does it again: so nothing is saved, and the party never fills up.<br>"
            "<b>The first egg of a round</b> can be the same one every time: the game chooses it when the egg before it is taken. With "
            "parents from different languages or the Shiny Charm that does not matter.<br>"
            "<b>In Lumiose City</b> you can ride around Prism Tower while holding one direction. To hatch there, fill in the "
            "buttons that fly there, or take the eggs there yourself and choose \"Hatch the eggs in the party\"."
        )
        , TASK(
            "<b>What to do:</b>",
            {
                {EggTask::COLLECT, "collect", "Collect eggs, hatch them, reset, and again until a shiny"},
                {EggTask::HATCH, "hatch", "Hatch the eggs in the party, look at them, and stop (never resets)"},
                {EggTask::LEARN, "learn", "Remember a normal one: its summary is on the screen now"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            EggTask::COLLECT
        )
        , EGGS(
            "<b>Eggs in one round:</b><br>In the places 2 to 6 of the party.",
            LockMode::LOCK_WHILE_RUNNING,
            5, 1, 5
        )
        , TO_WORLD(
            false,
            "<b>Buttons to the game:</b><br>From the title until the player can walk.",
            LockMode::LOCK_WHILE_RUNNING,
            "A, WAIT:2500, A, WAIT:5000",
            "A, WAIT:2500, A, WAIT:5000"
        )
        , LAP(
            false,
            "<b>A lap to the man:</b><br>A ride that ends near him, without grass or people in the way. The program goes the last "
            "steps by the picture.",
            LockMode::LOCK_WHILE_RUNNING,
            "LEFT:3500, RIGHT:3500",
            "LEFT:3500, RIGHT:3500"
        )
        , ASK(
            false,
            "<b>Buttons to ask him:</b><br>First turn to him, then A for yes, then B until it is over. The same buttons are used when he "
            "has no egg.",
            LockMode::LOCK_WHILE_RUNNING,
            "UP, A*5, B*8",
            "UP, A*5, B*8"
        )
        , TO_PARTY(
            false,
            "<b>Buttons to the party:</b><br>The list of your Pokémon, with the first one chosen.",
            LockMode::LOCK_WHILE_RUNNING,
            "X, WAIT:800, A, WAIT:1200",
            "X, WAIT:800, A, WAIT:1200"
        )
        , TO_RIDE(
            false,
            "<b>Buttons to where it rides:</b><br>Once, when the eggs are there. Empty: it stays on Route 7.",
            LockMode::LOCK_WHILE_RUNNING,
            "",
            "X, WAIT:800, TOUCH:160/120, A, WAIT:8000"
        )
        , RIDE(
            false,
            "<b>The ride:</b><br>Again and again until they hatch. Around Prism Tower: LEFT:30000",
            LockMode::LOCK_WHILE_RUNNING,
            "LEFT:3500, RIGHT:3500",
            "LEFT:3500, RIGHT:3500"
        )
        , LAPS(
            "<b>Laps:</b><br>At most this many for the eggs of one round.",
            LockMode::LOCK_WHILE_RUNNING,
            60, 1, 1000
        )
        , HATCH_MINUTES(
            "<b>Minutes until they hatch:</b><br>At most. After that it stops with an error, and does not reset.",
            LockMode::LOCK_WHILE_RUNNING,
            30, 1, 600
        )
        , ROUNDS(
            "<b>Rounds:</b><br>At most this many (0: until a shiny).",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 100000
        )
        , PRESS_GAP(
            "<b>Wait after each button (ms):</b>",
            LockMode::LOCK_WHILE_RUNNING,
            900, 200, 10000
        )
        , TITLE_MS(
            "<b>Wait for the title (ms):</b><br>After the reset.",
            LockMode::LOCK_WHILE_RUNNING,
            12000, 2000, 60000
        )
        , SAVE_STEPS(
            "<b>Save a picture after every button of the first round:</b><br>For finding the right buttons, in the folder 3DS of the user files.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , FORGET(
            "<b>Forget the old ones first:</b><br>For another kind of Pokémon, with \"Remember a normal one\". The program sets this back "
            "by itself.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , NOTIFICATION_SHINY("Shiny found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
        , NOTIFICATIONS({
            &NOTIFICATION_SHINY,
            &NOTIFICATION_PROGRAM_FINISH,
            &NOTIFICATION_ERROR_FATAL,
        })
    {
        PA_ADD_OPTION(SETUP_TEXT);
        PA_ADD_STATIC(PICTURE);
        PA_ADD_OPTION(LINK);
        PA_ADD_OPTION(TASK);
        PA_ADD_OPTION(EGGS);
        PA_ADD_OPTION(TO_WORLD);
        PA_ADD_OPTION(LAP);
        PA_ADD_OPTION(ASK);
        PA_ADD_OPTION(TO_PARTY);
        PA_ADD_OPTION(TO_RIDE);
        PA_ADD_OPTION(RIDE);
        PA_ADD_OPTION(LAPS);
        PA_ADD_OPTION(HATCH_MINUTES);
        PA_ADD_OPTION(ROUNDS);
        PA_ADD_OPTION(PRESS_GAP);
        PA_ADD_OPTION(TITLE_MS);
        PA_ADD_OPTION(SAVE_STEPS);
        PA_ADD_OPTION(FORGET);
        PA_ADD_OPTION(NOTIFICATIONS);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (X and Y: Shiny Hunt - Eggs, experimental)", COLOR_BLUE);

        EggHunt hunt;
        hunt.timing.press_gap_ms = (int)(uint32_t)PRESS_GAP;
        hunt.timing.title_ms = (int)(uint32_t)TITLE_MS;
        hunt.to_world = keys_of(env, TO_WORLD, "Buttons to the game");
        hunt.lap = keys_of(env, LAP, "A lap to the man");
        hunt.ask = keys_of(env, ASK, "Buttons to ask him");
        hunt.to_party = keys_of(env, TO_PARTY, "Buttons to the party");
        hunt.to_ride = keys_of(env, TO_RIDE, "Buttons to where it rides");
        hunt.ride = keys_of(env, RIDE, "The ride");
        hunt.eggs = (int)(uint32_t)EGGS;
        hunt.laps = LAPS;
        hunt.hatch_minutes = (int)(uint32_t)HATCH_MINUTES;
        hunt.rounds = ROUNDS;
        hunt.save_every_step = SAVE_STEPS;
        const EggTask task = TASK;
        hunt.only_hatch = task == EggTask::HATCH;
        if (task != EggTask::LEARN && hunt.ride.empty()){
            throw UserSetupError(env.logger(), "The ride: write down at least one button that is held, such as LEFT:3500.");
        }

        SummaryFolder folder("xy-eggs");
        //  (Before that one is forgotten, or answered.)
        m_in_party = m_in_party || folder.asked().valid();
        if (FORGET){
            folder.forget();
            FORGET = false;
        }
        NormalSummaries normal;
        folder.load(normal);
        env.log(std::to_string(normal.count()) + " normal summaries of before are known.");

        const std::unique_ptr<Handheld> handheld = open_handheld(env, scope, LINK);
        ProgramHost host(env, folder);
        const std::string not_shiny =
            "leave its summary open, choose \"Remember a normal one\" under \"What to do\", and press Start. The program sets \"What to do\" to "
            "\"Hatch the eggs in the party\" after that: press Start again, so that the others of this round are looked at as well. "
            "\"Collect eggs\" would reset the game, and lose them.";
        if (task == EggTask::LEARN){
            HuntResult result = learn_normal(*handheld, host, normal, hunt.timing);
            if (result.end == HuntEnd::FINISHED){
                //  When the hunt had stopped at one of a round, the others can
                //  still be eggs, or shiny: a hunt that begins with a reset
                //  would lose them. The same when the user was hatching.
                TASK.set(m_in_party ? EggTask::HATCH : EggTask::COLLECT);
                result.text += m_in_party
                    ? " \"What to do\" is \"Hatch the eggs in the party\" now: press Start, and the others in the party are hatched and looked "
                      "at, without a reset. Choose \"Collect eggs\" when that is done."
                    : " \"What to do\" is \"Collect eggs\" now: press Start, and the hunt begins with a reset.";
            }
            finish(env, folder, result, not_shiny, NOTIFICATION_SHINY, NOTIFICATION_PROGRAM_FINISH);
            return;
        }
        m_in_party = hunt.only_hatch;
        HuntResult result = run_egg_hunt(*handheld, host, normal, hunt, folder.asked());
        //  (Also when it stopped without a summary: the menu did not open.)
        m_in_party = m_in_party || result.end == HuntEnd::SHINY || result.end == HuntEnd::LOOK;
        if (hunt.only_hatch && result.end == HuntEnd::FINISHED){
            result.text += " Choose \"Collect eggs\" under \"What to do\" for the next round: it begins with a reset.";
        }
        finish(env, folder, result, not_shiny, NOTIFICATION_SHINY, NOTIFICATION_PROGRAM_FINISH);
    }

private:
    //  The last hunt was about what is in the party: only the eggs there, or it
    //  stopped at one of them.
    bool m_in_party = false;

    StaticTextOption SETUP_TEXT;
    StaticTextOption PICTURE{PICTURE_NOTE};
    LinkOption LINK;
    EnumDropdownOption<EggTask> TASK;
    SimpleIntegerOption<uint32_t> EGGS;
    StringOption TO_WORLD;
    StringOption LAP;
    StringOption ASK;
    StringOption TO_PARTY;
    StringOption TO_RIDE;
    StringOption RIDE;
    SimpleIntegerOption<uint32_t> LAPS;
    SimpleIntegerOption<uint32_t> HATCH_MINUTES;
    SimpleIntegerOption<uint32_t> ROUNDS;
    SimpleIntegerOption<uint32_t> PRESS_GAP;
    SimpleIntegerOption<uint32_t> TITLE_MS;
    BooleanCheckBoxOption SAVE_STEPS;
    BooleanCheckBoxOption FORGET;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationsOption NOTIFICATIONS;
};

class EggProgram_Descriptor : public ComputerProgramDescriptor{
public:
    EggProgram_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:XYEggs",
            XY_LIST_NAME, "Shiny Hunt - Eggs",
            "",
            "Collect eggs at the Day Care on Route 7, hatch them on the Bicycle, and look at each until one is shiny.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<StatsTracker> make_stats() const override{
        return std::make_unique<HuntStats>();
    }
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override{
        return std::make_unique<EggProgram>();
    }
};


}   //  namespace



XyList::XyList()
    : PanelListDescriptor(XY_LIST_NAME)
{
    m_icon = QImage_to_ImageRGB32(ClaudePlays::make_game_card(XY_LIST_NAME, qRgb(0x1f, 0x5f, 0xa8)));
}

std::vector<PanelEntry> XyList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- X and Y on the 3DS (experimental) ----");
    ret.emplace_back(std::make_unique<GiftReset_Descriptor>(GiftGame::XY));
    ret.emplace_back(std::make_unique<EggProgram_Descriptor>());
    return ret;
}

size_t xy_program_count(){
    return 2;
}

void add_usum_gift_programs(std::vector<PanelEntry>& list){
    list.emplace_back(std::make_unique<GiftReset_Descriptor>(GiftGame::USUM));
}

size_t usum_gift_program_count(){
    return 1;
}


}
}
}
