/*  AIPlaysAll Fate/Grand Order (the programs of the phone)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <memory>
#include <utility>
#include <vector>
#include <QDir>
#include <QStringList>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/ButtonOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "AIPlaysAll/AIPlaysAll_PhoneGame.h"
#include "AIPlaysAll/AIPlaysAll_PhoneView.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_GameCard.h"
#include "FateGrandOrder_Bot.h"
#include "FateGrandOrder.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace FateGrandOrder{

namespace{


//  ---- What the programs share

const char* const PHONE_TEXT =
    "<b>The phone:</b> Fate/Grand Order runs on the Android phone that is plugged into this computer's USB (choose Android phone "
    "as the console in the setup). Open the game on the phone yourself, on the screen that is named here, and press Start. Press "
    "Stop to end it.<br><b>Experimental:</b> tested on example pictures of the game, not on a phone yet. Automation is against the "
    "game's Terms of Service: use a spare account. Saint Quartz is never spent.";

const EnumDropdownDatabase<Server>& server_database(){
    static const EnumDropdownDatabase<Server> database({
        {Server::EN,    "en",   "English"},
        {Server::JP,    "jp",   "Japanese"},
        {Server::KR,    "kr",   "Korean"},
        {Server::TW,    "tw",   "Chinese (Taiwan)"},
        {Server::CN,    "cn",   "Chinese (China)"},
    });
    return database;
}

//  The version of the game: what stands on its buttons.
class ServerOption : public EnumDropdownOption<Server>{
public:
    ServerOption()
        : EnumDropdownOption<Server>(
            "<b>Game:</b><br>The version of the game on the phone. The first time, its button pictures are downloaded (GitHub, less than 1 MB).",
            server_database(),
            LockMode::LOCK_WHILE_RUNNING,
            Server::EN
        )
    {}
};

PhoneGame::PhoneOptions phone_options(){
    PhoneGame::PhoneOptions options;
    options.game = LIST_NAME;
    return options;
}

//  Something that somebody has to look at is an error: it is shown, and goes to Discord when that is on.
void finish(ProgramEnvironment& env, const Ending& ending){
    if (!ending.good){
        throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, ending.why);
    }
    env.log(ending.why, COLOR_BLUE);
}

struct Stats : public StatsTracker{
    Stats()
        : runs(m_stats["Runs"])
        , turns(m_stats["Turns"])
        , fruits(m_stats["Fruits"])
        , withdrawals(m_stats["Lost"])
    {
        m_display_order.emplace_back("Runs");
        m_display_order.emplace_back("Turns");
        m_display_order.emplace_back("Fruits", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Lost", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& runs;
    std::atomic<uint64_t>& turns;
    std::atomic<uint64_t>& fruits;
    std::atomic<uint64_t>& withdrawals;
};
struct SummonStats : public StatsTracker{
    SummonStats()
        : summons(m_stats["Summons"])
    {
        m_display_order.emplace_back("Summons");
    }
    std::atomic<uint64_t>& summons;
};


//  ---- Farm a Quest

const IntegerEnumDropdownDatabase& support_database(bool servants){
    //  0: any. The names are FGA's, which are those of the English game.
    const auto make = [](const std::vector<std::string>& names){
        IntegerEnumDropdownDatabase database;
        database.add(0, "any", "Any");
        for (size_t c = 0; c < names.size(); c++){
            database.add(c + 1, names[c], names[c]);
        }
        return database;
    };
    static const IntegerEnumDropdownDatabase of_servants = make(support_servants());
    static const IntegerEnumDropdownDatabase of_essences = make(support_essences());
    return servants ? of_servants : of_essences;
}

const EnumDropdownDatabase<Use>& use_database(){
    static const EnumDropdownDatabase<Use> database({
        {Use::NEVER,    "never",    "Only what the skill command says"},
        {Use::DANGER,   "danger",   "While a dangerous enemy or an enemy Servant is there"},
        {Use::ALWAYS,   "always",   "Whenever they are ready"},
    });
    return database;
}


//  The classes of the supports, as the second and the third choice.
const EnumDropdownDatabase<SupportClass>& next_class_database(){
    static const EnumDropdownDatabase<SupportClass> database({
        {SupportClass::AS_IT_IS,    "none",         "None"},
        {SupportClass::ALL,         "all",          "All"},
        {SupportClass::SABER,       "saber",        "Saber"},
        {SupportClass::ARCHER,      "archer",       "Archer"},
        {SupportClass::LANCER,      "lancer",       "Lancer"},
        {SupportClass::RIDER,       "rider",        "Rider"},
        {SupportClass::CASTER,      "caster",       "Caster"},
        {SupportClass::ASSASSIN,    "assassin",     "Assassin"},
        {SupportClass::BERSERKER,   "berserker",    "Berserker"},
        {SupportClass::EXTRA,       "extra",        "Extra"},
        {SupportClass::MIX,         "mix",          "Mix"},
    });
    return database;
}


class FarmQuest_Descriptor : public ComputerProgramDescriptor{
public:
    FarmQuest_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:FateGrandOrder:FarmQuest",
            LIST_NAME, "Farm a Quest",
            "",
            "Play the same quest again and again: the support, the battle with your own skill command, the results and the AP.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<StatsTracker> make_stats() const override{ return std::make_unique<Stats>(); }
};

class FarmQuest : public ComputerProgramInstance{
public:
    using Descriptor = FarmQuest_Descriptor;

    FarmQuest()
        : PHONE(PHONE_TEXT)
        , START("<b>Where to start:</b> on the list of quests, with the quest at the top, or anywhere in a run of it. In a battle, start in its first turn: "
            "the skill command begins there.")
        , PLAY(
            "<b>Which quest:</b><br>Always the one at the top of the list: the same one again and again, or the next one each time, such as the floors of a "
            "tower or quests that are only a story. The last two stop when no new quest comes and when the game asks something first. No fruit is eaten for quests without a battle.",
            {
                {Play::SAME,    "same",     "The same quest again and again"},
                {Play::NEXT,    "next",     "The next quest each time: the floors of a tower, story quests"},
                {Play::STORIES, "stories",  "The next quest each time, only those without a battle"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Play::SAME
        )
        , STOP_AFTER_RUN("Run")
        , RUNS(
            "<b>Runs:</b><br>How often the quest is played. 0: until the AP and the fruits below are used up.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 9999
        )
        , BATTLE_TEXT(
            "<h3>The battle</h3>"
            "The skill command is the one of Fate/Grand Automata, so a command from its community works here too. "
            "<b>a b c</b>, <b>d e f</b>, <b>g h i</b>: the skills of the first, second and third Servant. "
            "<b>j k l</b>: the Master's skills. A <b>1</b>, <b>2</b> or <b>3</b> behind a skill: the Servant it is for. "
            "<b>4 5 6</b>: the Noble Phantasms, and <b>n1</b> or <b>n2</b> before them: that many cards first. "
            "<b>x13</b>: Order Change of the first Servant and the third one on the bench. <b>t1</b>: attack the first enemy. "
            "<b>0</b>: nothing. A comma goes to the next turn and <b>,#,</b> to the next wave. A raid has only one wave."
        )
        , COMMAND(
            "<b>Skill command:</b><br>Empty: only cards, and what is chosen below. Example: abc1d4,#,f5,#,g3hi6",
            LockMode::LOCK_WHILE_RUNNING,
            "", "abc1d4,#,f5,#,g3hi6"
        )
        , PHANTASMS("<b>Noble Phantasms:</b><br>When they are used besides the skill command.", use_database(), LockMode::LOCK_WHILE_RUNNING, Use::DANGER)
        , SKILLS("<b>Skills:</b><br>When they are used besides the skill command.", use_database(), LockMode::LOCK_WHILE_RUNNING, Use::NEVER)
        , SKILL_TARGET(
            "<b>Skills that ask for a Servant:</b><br>Who gets them, when they are used besides the skill command.",
            {
                {Target::FIRST,     "1", "The first Servant"},
                {Target::SECOND,    "2", "The second Servant"},
                {Target::THIRD,     "3", "The third Servant"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Target::FIRST
        )
        , AIM("Attack a dangerous enemy or an enemy Servant first", LockMode::LOCK_WHILE_RUNNING, true)
        , PRIORITY(
            "<b>Card priority:</b><br>The best card first: B, A and Q for Buster, Arts and Quick, with W before it when it is effective "
            "and R when it is resisted. One line for each wave; the last line goes on for the waves after it. For another order in each turn "
            "of a wave, write all nine cards again behind a semicolon in the same line: first turn ; second turn. The last one goes on for "
            "the turns after it.",
            LockMode::LOCK_WHILE_RUNNING,
            "WB, WA, WQ, B, A, Q, RB, RA, RQ", "WB, WA, WQ, B, A, Q, RB, RA, RQ"
        )
        , HEALS(
            "<b>Command Spells for HP:</b><br>How many Command Spells a run of this program may use at most to restore the HP of a Servant. 0: none. "
            "After a lost battle none are used.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 3
        )
        , HEAL_BELOW(
            "<b>Restore the HP below:</b><br>At the start of a turn, for the Servant with the least HP, when that is less than this part of them (percent).",
            LockMode::LOCK_WHILE_RUNNING,
            30, 5, 95
        )
        , PAUSE_WAVE(
            "<b>Stop in the battle, at wave:</b><br>The program stops at the start of a turn and leaves the battle open, so that you can go on yourself. 0: never.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 99
        )
        , PAUSE_TURN(
            "<b>And at this turn of the wave:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            1, 1, 99
        )
        , PARTY(
            "<b>Party:</b><br>The number of the party (1 to 15). 0: the party that is chosen in the game.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 15
        )
        , PARTIES(
            "<b>Parties that take turns:</b><br>1: always the same one. With 3, and party 4 above: 4, 5, 6 and then 4 again. For a tower where Servants "
            "get tired.",
            LockMode::LOCK_WHILE_RUNNING,
            1, 1, 15
        )
        , WITHDRAW("After a lost battle: withdraw and go on (it stops after three in a row). Off: stop", LockMode::LOCK_WHILE_RUNNING, false)
        , SUPPORT_TEXT(
            "<h3>The support</h3>"
            "Without a choice, the first support of the list is taken. Somebody who is not in these lists: open the list of supports on "
            "the phone, let the program What the Program Sees save their pictures, and write the names of those pictures below."
        )
        , SUPPORT_CLASS(
            "<b>Class:</b><br>The filter of the list of supports.",
            {
                {SupportClass::AS_IT_IS,    "as-it-is",     "As it is in the game"},
                {SupportClass::ALL,         "all",          "All"},
                {SupportClass::SABER,       "saber",        "Saber"},
                {SupportClass::ARCHER,      "archer",       "Archer"},
                {SupportClass::LANCER,      "lancer",       "Lancer"},
                {SupportClass::RIDER,       "rider",        "Rider"},
                {SupportClass::CASTER,      "caster",       "Caster"},
                {SupportClass::ASSASSIN,    "assassin",     "Assassin"},
                {SupportClass::BERSERKER,   "berserker",    "Berserker"},
                {SupportClass::EXTRA,       "extra",        "Extra"},
                {SupportClass::MIX,         "mix",          "Mix"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            SupportClass::AS_IT_IS
        )
        , SUPPORT_CLASS_2(
            "<b>Second class:</b><br>When nobody fits in the class above. The list is updated after the last class.",
            next_class_database(), LockMode::LOCK_WHILE_RUNNING, SupportClass::AS_IT_IS
        )
        , SUPPORT_CLASS_3("<b>Third class:</b>", next_class_database(), LockMode::LOCK_WHILE_RUNNING, SupportClass::AS_IT_IS)
        , SERVANT("<b>Servant:</b>", support_database(true), LockMode::LOCK_WHILE_RUNNING, 0)
        , OWN_SERVANT(
            false,
            "<b>Servants from your own pictures:</b><br>The names of the pictures, with commas between them.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "servant_1, servant_2"
        )
        , ESSENCE("<b>Craft Essence:</b>", support_database(false), LockMode::LOCK_WHILE_RUNNING, 0)
        , OWN_ESSENCE(
            false,
            "<b>Craft Essences from your own pictures:</b><br>The names of the pictures, with commas between them.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "ce_1, ce_2"
        )
        , LIMIT_BROKEN("Only a Craft Essence at its highest limit break", LockMode::LOCK_WHILE_RUNNING, false)
        , PHANTASM_LEVEL(
            "<b>Noble Phantasm level:</b><br>The support has at least this one (1 to 5). 1: any.",
            LockMode::LOCK_WHILE_RUNNING,
            1, 1, 5
        )
        , SKILL_LEVELS(
            false,
            "<b>Skills at level 10:</b><br>The numbers of the skills that the support must have at level 10. 1, 3: the first and the third. Empty: any level.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "1, 2, 3"
        )
        , APPEND_LEVELS(
            false,
            "<b>Append skills at level 10:</b><br>The same for the append skills (1 to 5). The program looks at them with the game's button Skill Display.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "2"
        )
        , FRIENDS_ONLY("Only friends", LockMode::LOCK_WHILE_RUNNING, false)
        , REFRESHES(
            "<b>Updates of the list:</b><br>How often the list is updated when nobody fits.",
            LockMode::LOCK_WHILE_RUNNING,
            3, 0, 100
        )
        , FIRST_AFTER_ALL("Nobody fits after that: take the first support. Off: stop", LockMode::LOCK_WHILE_RUNNING, true)
        , AP_TEXT("<h3>AP</h3>When the AP are used up, these fruits are eaten, from top to bottom. Saint Quartz is never used.")
        , BRONZE("Bronze Fruit", LockMode::LOCK_WHILE_RUNNING, false)
        , COBALT("Bronzed Cobalt Fruit", LockMode::LOCK_WHILE_RUNNING, false)
        , SILVER("Silver Fruit", LockMode::LOCK_WHILE_RUNNING, false)
        , GOLDEN("Golden Fruit", LockMode::LOCK_WHILE_RUNNING, false)
        , MOST_FRUITS(
            "<b>Fruits at most:</b><br>How many fruits a run of this program may eat, all kinds together.",
            LockMode::LOCK_WHILE_RUNNING,
            3, 1, 999
        )
        , WAIT_FOR_AP("After the fruits: wait until there are AP again. Off: stop", LockMode::LOCK_WHILE_RUNNING, false)
        , MORE_TEXT("<h3>Also</h3>")
        , SKIP_STORY("Skip the story", LockMode::LOCK_WHILE_RUNNING, true)
        , STOP_AT_BOND("Stop when the bond level of a Servant goes up", LockMode::LOCK_WHILE_RUNNING, false)
        , STOP_AT_ESSENCE("Stop when a Servant's bond gives a Craft Essence", LockMode::LOCK_WHILE_RUNNING, false)
        , STOP_AT_REWARD("Stop at the reward for the first clear of a quest", LockMode::LOCK_WHILE_RUNNING, false)
    {
        PA_ADD_OPTION(PHONE);
        PA_ADD_OPTION(START);
        PA_ADD_OPTION(PHONE_VIEW);
        PA_ADD_OPTION(SERVER);
        PA_ADD_OPTION(PLAY);
        PA_ADD_OPTION(STOP_AFTER_RUN);
        PA_ADD_OPTION(RUNS);
        PA_ADD_OPTION(BATTLE_TEXT);
        PA_ADD_OPTION(COMMAND);
        PA_ADD_OPTION(PHANTASMS);
        PA_ADD_OPTION(SKILLS);
        PA_ADD_OPTION(SKILL_TARGET);
        PA_ADD_OPTION(AIM);
        PA_ADD_OPTION(PRIORITY);
        PA_ADD_OPTION(HEALS);
        PA_ADD_OPTION(HEAL_BELOW);
        PA_ADD_OPTION(PAUSE_WAVE);
        PA_ADD_OPTION(PAUSE_TURN);
        PA_ADD_OPTION(PARTY);
        PA_ADD_OPTION(PARTIES);
        PA_ADD_OPTION(WITHDRAW);
        PA_ADD_OPTION(SUPPORT_TEXT);
        PA_ADD_OPTION(SUPPORT_CLASS);
        PA_ADD_OPTION(SUPPORT_CLASS_2);
        PA_ADD_OPTION(SUPPORT_CLASS_3);
        PA_ADD_OPTION(SERVANT);
        PA_ADD_OPTION(OWN_SERVANT);
        PA_ADD_OPTION(ESSENCE);
        PA_ADD_OPTION(OWN_ESSENCE);
        PA_ADD_OPTION(LIMIT_BROKEN);
        PA_ADD_OPTION(PHANTASM_LEVEL);
        PA_ADD_OPTION(SKILL_LEVELS);
        PA_ADD_OPTION(APPEND_LEVELS);
        PA_ADD_OPTION(FRIENDS_ONLY);
        PA_ADD_OPTION(REFRESHES);
        PA_ADD_OPTION(FIRST_AFTER_ALL);
        PA_ADD_OPTION(AP_TEXT);
        PA_ADD_OPTION(BRONZE);
        PA_ADD_OPTION(COBALT);
        PA_ADD_OPTION(SILVER);
        PA_ADD_OPTION(GOLDEN);
        PA_ADD_OPTION(MOST_FRUITS);
        PA_ADD_OPTION(WAIT_FOR_AP);
        PA_ADD_OPTION(MORE_TEXT);
        PA_ADD_OPTION(SKIP_STORY);
        PA_ADD_OPTION(STOP_AT_BOND);
        PA_ADD_OPTION(STOP_AT_ESSENCE);
        PA_ADD_OPTION(STOP_AT_REWARD);
    }

    virtual std::string check_validity() const override{
        const std::string wrong = ComputerProgramInstance::check_validity();
        if (!wrong.empty()){
            return wrong;
        }
        QuestSettings unused;
        std::string error = texts(unused);
        if (error.empty() && PARTIES > 1){
            if (PARTY == 0){
                error = "Parties that take turns: give the number of the first party above it.";
            }else if (PARTY + PARTIES > 16){
                error = "Parties that take turns: there is no party after number 15.";
            }
        }
        if (error.empty() && SUPPORT_CLASS == SupportClass::AS_IT_IS && (SUPPORT_CLASS_2 != SupportClass::AS_IT_IS || SUPPORT_CLASS_3 != SupportClass::AS_IT_IS)){
            error = "Second class: choose the first class too. The program has to know which one the list shows.";
        }
        return error;
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        PictureFolder folder(env.logger(), scope);
        const Pictures pictures(SERVER, [&](const std::string& path){ return folder(path); });
        QuestSettings settings = quest_settings(env.logger(), pictures, folder);
        PhoneGame::AgentPhone phone(env, scope, phone_options());
        DeferredStopButtonOption::ResetOnExit reset_on_exit(STOP_AFTER_RUN);
        settings.stop_asked = [&]{ return STOP_AFTER_RUN.should_stop(); };
        QuestBot bot(phone, pictures, std::move(settings), [&](Event event){
            Stats& stats = env.current_stats<Stats>();
            switch (event){
            case Event::RUN:        stats.runs++; break;
            case Event::TURN:       stats.turns++; break;
            case Event::FRUIT:      stats.fruits++; break;
            case Event::WITHDRAWAL: stats.withdrawals++; break;
            case Event::SUMMON:     return;
            }
            env.update_stats();
        });
        finish(env, bot.run());
    }

private:
    //  What is written as text. Gives what is wrong with it, or nothing.
    std::string texts(QuestSettings& settings) const{
        std::string error;
        if (!SkillCommand::parse(COMMAND, settings.command, error)){
            return "Skill command: " + error;
        }
        if (!CardPriority::parse(PRIORITY, settings.priority, error)){
            return "Card priority: " + error;
        }
        if (!parse_numbers(SKILL_LEVELS, 3, settings.support.skills, error)){
            return "Skills at level 10: " + error;
        }
        if (!parse_numbers(APPEND_LEVELS, 5, settings.support.appends, error)){
            return "Append skills at level 10: " + error;
        }
        return "";
    }

    QuestSettings quest_settings(Logger& logger, const Pictures& pictures, const PictureFolder& folder) const{
        QuestSettings ret;
        const std::string error = texts(ret);
        if (!error.empty()){
            throw UserSetupError(logger, error);
        }
        ret.play = PLAY;
        ret.phantasms = PHANTASMS;
        ret.skills = SKILLS;
        ret.skill_target = SKILL_TARGET;
        ret.aim = AIM;
        ret.heals = HEALS;
        ret.heal_below = HEAL_BELOW;
        ret.pause_wave = PAUSE_WAVE;
        ret.pause_turn = PAUSE_TURN;
        ret.party = PARTY;
        ret.parties = PARTIES;
        ret.withdraw = WITHDRAW;
        ret.runs = RUNS;
        ret.skip_story = SKIP_STORY;
        ret.stop_at_bond = STOP_AT_BOND;
        ret.stop_at_essence = STOP_AT_ESSENCE;
        ret.stop_at_reward = STOP_AT_REWARD;

        for (const auto& [fruit, on] : {
            std::pair<Fruit, bool>{Fruit::BRONZE, BRONZE},
            {Fruit::COBALT, COBALT},
            {Fruit::SILVER, SILVER},
            {Fruit::GOLDEN, GOLDEN},
        }){
            if (on){
                ret.fruits.push_back(fruit);
            }
        }
        ret.most_fruits = MOST_FRUITS;
        ret.wait_for_ap = WAIT_FOR_AP;

        SupportWish& support = ret.support;
        support.filter = SUPPORT_CLASS;
        support.next_filters = {SUPPORT_CLASS_2, SUPPORT_CLASS_3};
        support.limit_broken = LIMIT_BROKEN;
        support.phantasm_level = PHANTASM_LEVEL;
        support.friends_only = FRIENDS_ONLY;
        support.refreshes = REFRESHES;
        support.first_after_all = FIRST_AFTER_ALL;
        const size_t servant = SERVANT.current_value();
        if (servant > 0 && servant <= support_servants().size()){
            support.servants = pictures.servant(support_servants()[servant - 1]);
        }
        const size_t essence = ESSENCE.current_value();
        if (essence > 0 && essence <= support_essences().size()){
            support.essences = pictures.essence(support_essences()[essence - 1]);
        }
        const auto own = [&](const std::string& names, const char* kind, bool servants, std::vector<cv::Mat>& out){
            for (const QString& name : QString::fromStdString(names).split(',', Qt::SkipEmptyParts)){
                //  "servant_1.png", as the folder shows it, is good too.
                QString plain = name.trimmed();
                if (plain.endsWith(".png", Qt::CaseInsensitive)){
                    plain.chop(4);
                }
                const std::string text = plain.toStdString();
                if (text.empty()){
                    continue;
                }
                if (plain == "." || plain.contains("..") || plain.contains('/') || plain.contains('\\') || plain.contains(':')){
                    throw UserSetupError(logger, "\"" + text + "\" is not the name of a picture: give its name without a folder.");
                }
                const std::vector<cv::Mat> found = servants ? pictures.own_servant(text) : pictures.own_essence(text);
                if (found.empty()){
                    throw UserSetupError(
                        logger,
                        "There is no picture \"" + text + "\" in " +
                        QDir::toNativeSeparators(QDir(folder.own_folder()).absoluteFilePath(kind)).toStdString() + "."
                    );
                }
                out.insert(out.end(), found.begin(), found.end());
            }
        };
        own(OWN_SERVANT, "servant", true, support.servants);
        own(OWN_ESSENCE, "ce", false, support.essences);
        return ret;
    }

    StaticTextOption PHONE;
    StaticTextOption START;
    PhoneViewOption PHONE_VIEW;
    ServerOption SERVER;
    EnumDropdownOption<Play> PLAY;
    DeferredStopButtonOption STOP_AFTER_RUN;
    SimpleIntegerOption<uint32_t> RUNS;

    StaticTextOption BATTLE_TEXT;
    TextEditOption COMMAND;
    EnumDropdownOption<Use> PHANTASMS;
    EnumDropdownOption<Use> SKILLS;
    EnumDropdownOption<Target> SKILL_TARGET;
    BooleanCheckBoxOption AIM;
    TextEditOption PRIORITY;
    SimpleIntegerOption<uint32_t> HEALS;
    SimpleIntegerOption<uint32_t> HEAL_BELOW;
    SimpleIntegerOption<uint32_t> PAUSE_WAVE;
    SimpleIntegerOption<uint32_t> PAUSE_TURN;
    SimpleIntegerOption<uint32_t> PARTY;
    SimpleIntegerOption<uint32_t> PARTIES;
    BooleanCheckBoxOption WITHDRAW;

    StaticTextOption SUPPORT_TEXT;
    EnumDropdownOption<SupportClass> SUPPORT_CLASS;
    EnumDropdownOption<SupportClass> SUPPORT_CLASS_2;
    EnumDropdownOption<SupportClass> SUPPORT_CLASS_3;
    IntegerEnumDropdownOption SERVANT;
    StringOption OWN_SERVANT;
    IntegerEnumDropdownOption ESSENCE;
    StringOption OWN_ESSENCE;
    BooleanCheckBoxOption LIMIT_BROKEN;
    SimpleIntegerOption<uint32_t> PHANTASM_LEVEL;
    StringOption SKILL_LEVELS;
    StringOption APPEND_LEVELS;
    BooleanCheckBoxOption FRIENDS_ONLY;
    SimpleIntegerOption<uint32_t> REFRESHES;
    BooleanCheckBoxOption FIRST_AFTER_ALL;

    StaticTextOption AP_TEXT;
    BooleanCheckBoxOption BRONZE;
    BooleanCheckBoxOption COBALT;
    BooleanCheckBoxOption SILVER;
    BooleanCheckBoxOption GOLDEN;
    SimpleIntegerOption<uint32_t> MOST_FRUITS;
    BooleanCheckBoxOption WAIT_FOR_AP;

    StaticTextOption MORE_TEXT;
    BooleanCheckBoxOption SKIP_STORY;
    BooleanCheckBoxOption STOP_AT_BOND;
    BooleanCheckBoxOption STOP_AT_ESSENCE;
    BooleanCheckBoxOption STOP_AT_REWARD;
};


//  ---- Friend Point Summon

class FriendPointSummon_Descriptor : public ComputerProgramDescriptor{
public:
    FriendPointSummon_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:FateGrandOrder:FriendPointSummon",
            LIST_NAME, "Friend Point Summon",
            "",
            "Summon with Friend Points until they are used up or the inventory is full. Never with Saint Quartz.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<StatsTracker> make_stats() const override{ return std::make_unique<SummonStats>(); }
};

class FriendPointSummon : public ComputerProgramInstance{
public:
    using Descriptor = FriendPointSummon_Descriptor;

    FriendPointSummon()
        : PHONE(PHONE_TEXT)
        , START("<b>Where to start:</b> on the page of the Friend Point summon. On another page the program touches nothing and stops.")
        , SUMMONS(
            "<b>Summons:</b><br>How often to summon. 0: until the Friend Points are used up.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 9999
        )
    {
        PA_ADD_OPTION(PHONE);
        PA_ADD_OPTION(START);
        PA_ADD_OPTION(PHONE_VIEW);
        PA_ADD_OPTION(SERVER);
        PA_ADD_OPTION(SUMMONS);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        PictureFolder folder(env.logger(), scope);
        const Pictures pictures(SERVER, [&](const std::string& path){ return folder(path); });
        PhoneGame::AgentPhone phone(env, scope, phone_options());
        SummonBot bot(phone, pictures, SUMMONS, [&](Event event){
            if (event == Event::SUMMON){
                env.current_stats<SummonStats>().summons++;
                env.update_stats();
            }
        });
        finish(env, bot.run());
    }

private:
    StaticTextOption PHONE;
    StaticTextOption START;
    PhoneViewOption PHONE_VIEW;
    ServerOption SERVER;
    SimpleIntegerOption<uint32_t> SUMMONS;
};


//  ---- Event Lottery

class EventLottery_Descriptor : public ComputerProgramDescriptor{
public:
    EventLottery_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:FateGrandOrder:EventLottery",
            LIST_NAME, "Event Lottery",
            "",
            "Empty the boxes of an event's lottery, one after the other, until its items are used up or the Present Box is full.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
};

class EventLottery : public ComputerProgramInstance{
public:
    using Descriptor = EventLottery_Descriptor;

    EventLottery()
        : PHONE(PHONE_TEXT)
        , START("<b>Where to start:</b> on the page of the lottery, where the button to draw is.")
    {
        PA_ADD_OPTION(PHONE);
        PA_ADD_OPTION(START);
        PA_ADD_OPTION(PHONE_VIEW);
        PA_ADD_OPTION(SERVER);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        PictureFolder folder(env.logger(), scope);
        const Pictures pictures(SERVER, [&](const std::string& path){ return folder(path); });
        PhoneGame::AgentPhone phone(env, scope, phone_options());
        finish(env, LotteryBot(phone, pictures).run());
    }

private:
    StaticTextOption PHONE;
    StaticTextOption START;
    PhoneViewOption PHONE_VIEW;
    ServerOption SERVER;
};


//  ---- What the Program Sees

class WhatItSees_Descriptor : public ComputerProgramDescriptor{
public:
    WhatItSees_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:FateGrandOrder:WhatItSees",
            LIST_NAME, "What the Program Sees",
            "",
            "Look at the screen of the phone once and write in the log which screen of the game it is. Nothing is touched.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
};

class WhatItSees : public ComputerProgramInstance{
public:
    using Descriptor = WhatItSees_Descriptor;

    WhatItSees()
        : PHONE(PHONE_TEXT)
        , START(
            "<b>Where to start:</b> on any screen of the game. Use it to check that your phone is understood before you let a program "
            "play, and when a program gets stuck: the log says where the picture is kept."
        )
        , SAVE_SUPPORTS(
            "On the list of supports: save the Servant and the Craft Essence of each support as pictures to look for in Farm a Quest",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
    {
        PA_ADD_OPTION(PHONE);
        PA_ADD_OPTION(START);
        PA_ADD_OPTION(PHONE_VIEW);
        PA_ADD_OPTION(SERVER);
        PA_ADD_OPTION(SAVE_SUPPORTS);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        PictureFolder folder(env.logger(), scope);
        const Pictures pictures(SERVER, [&](const std::string& path){ return folder(path); });
        PhoneGame::AgentPhone phone(env, scope, phone_options());
        const QImage picture = phone.picture();
        for (const std::string& line : describe(picture, pictures, [&](const QImage& part){ return phone.read(part); })){
            env.log(line, COLOR_BLUE);
        }
        phone.keep_picture(picture, "FateGrandOrder-what-it-sees");
        if (SAVE_SUPPORTS){
            save_supports(env, folder, support_pictures(picture, pictures));
        }
    }

private:
    static void save_supports(ProgramEnvironment& env, const PictureFolder& folder, const std::vector<SupportPictures>& supports){
        if (supports.empty()){
            throw UserSetupError(env.logger(), "No support is wholly on the screen: open the list of supports on the phone first.");
        }
        const QDir own(folder.own_folder());
        if (!own.mkpath("servant") || !own.mkpath("ce")){
            throw FileException(&env.logger(), PA_CURRENT_FUNCTION, "The folder could not be made.", own.absolutePath().toStdString());
        }
        int number = 0;
        for (const SupportPictures& support : supports){
            //  The first number that all are free for: servant_4 with ce_4, or a Grand Servant with ce_4 and ce_4b.
            std::vector<std::pair<QString, const QImage*>> files;
            do{
                number++;
                files.clear();
                files.emplace_back("servant/servant_" + QString::number(number), &support.servant);
                for (size_t c = 0; c < support.essences.size(); c++){
                    files.emplace_back("ce/ce_" + QString::number(number) + (c == 0 ? "" : "b"), &support.essences[c]);
                }
            }while (std::any_of(files.begin(), files.end(), [&](const auto& file){ return own.exists(file.first + ".png"); }));
            std::string names;
            for (const auto& [name, picture] : files){
                const QString path = own.absoluteFilePath(name + ".png");
                if (!picture->save(path)){
                    throw FileException(&env.logger(), PA_CURRENT_FUNCTION, "The picture could not be saved.", path.toStdString());
                }
                names += (names.empty() ? "" : ", ") + name.section('/', 1).toStdString();
            }
            env.log(
                "Saved: " + names + ". You can give them another name in " +
                QDir::toNativeSeparators(own.absolutePath()).toStdString() + ".",
                COLOR_BLUE
            );
        }
    }

    StaticTextOption PHONE;
    StaticTextOption START;
    PhoneViewOption PHONE_VIEW;
    ServerOption SERVER;
    BooleanCheckBoxOption SAVE_SUPPORTS;
};


}   //  namespace


FateGrandOrderList::FateGrandOrderList()
    : PanelListDescriptor(LIST_NAME)
{
    m_icon = QImage_to_ImageRGB32(ClaudePlays::make_game_card(LIST_NAME, qRgb(0x1f, 0x3d, 0x7a)));
}

std::vector<PanelEntry> FateGrandOrderList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- " + std::string(LIST_NAME) + " ----");
    ret.emplace_back(make_ComputerProgram<FarmQuest>());
    ret.emplace_back(make_ComputerProgram<FriendPointSummon>());
    ret.emplace_back(make_ComputerProgram<EventLottery>());
    ret.emplace_back(make_ComputerProgram<WhatItSees>());
    return ret;
}

size_t program_count(){
    return 4;
}
std::unique_ptr<ComputerProgramInstance> make_farm_quest(){
    return std::make_unique<FarmQuest>();
}


}
}
}
