/*  AIPlaysAll Pokemon Colosseum: the Celebi of the Japanese bonus disc
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll_PokemonOrreScreen.h"
#include "AIPlaysAll_PokemonAgetoCelebi.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;
using namespace Pokemon;
using namespace std::chrono_literals;


//
//  The calculation
//

namespace{

constexpr uint16_t AGETO_ID = 31121;

uint32_t next_state(uint32_t state){
    return xd_rng_advance(state, 1);
}

const XdStats& base_stats(AgetoGift gift){
    static const XdStats CELEBI{100, 100, 100, 100, 100, 100};
    static const XdStats PIKACHU{35, 55, 30, 50, 40, 90};
    return gift == AgetoGift::CELEBI ? CELEBI : PIKACHU;
}

int stat_at(AgetoGift gift, int nature, size_t stat, int iv, int level){
    const int value = (2 * base_stats(gift)[stat] + iv) * level / 100;
    if (stat == 0){
        return value + level + 10;
    }
    //  The natures count Speed before Sp. Atk.
    static const int ORDER[6] = {-1, 0, 1, 3, 4, 2};
    const int up = nature / 5;
    const int down = nature % 5;
    int percent = 100;
    if (up != down){
        percent += ORDER[stat] == up ? 10 : ORDER[stat] == down ? -10 : 0;
    }
    return (value + 5) * percent / 100;
}

}

AgetoPokemon ageto_pokemon(AgetoGift gift, uint32_t before){
    //  Two numbers with three IVs each, the ability, the two halves of the PID.
    AgetoPokemon ret;
    ret.before = before;
    uint32_t state = next_state(before);
    const uint32_t first = state >> 16;
    state = next_state(state);
    const uint32_t second = state >> 16;
    state = next_state(state);
    for (;;){
        state = next_state(state);
        const uint32_t high = state >> 16;
        state = next_state(state);
        const uint32_t low = state >> 16;
        ret.pid = high << 16 | low;
        //  Never a shiny one: two more numbers.
        if (gift != AgetoGift::CELEBI || (AGETO_ID ^ high ^ low) >= 8){
            break;
        }
    }
    ret.after = state;
    ret.nature = (int)(ret.pid % 25);
    ret.ivs = {
        (int)(first & 31), (int)(first >> 5 & 31), (int)(first >> 10 & 31),
        (int)(second >> 5 & 31), (int)(second >> 10 & 31), (int)(second & 31)
    };
    return ret;
}
std::string AgetoPokemon::to_str() const{
    std::string ret = xd_nature_names()[(size_t)nature] + ", IVs ";
    for (size_t c = 0; c < ivs.size(); c++){
        ret += (c == 0 ? "" : "/") + std::to_string(ivs[c]);
    }
    return ret;
}
XdStats ageto_stats(AgetoGift gift, const AgetoPokemon& pokemon, int level){
    XdStats ret;
    for (size_t c = 0; c < ret.size(); c++){
        ret[c] = stat_at(gift, pokemon.nature, c, pokemon.ivs[c], level);
    }
    return ret;
}

std::array<std::vector<int>, 6> ageto_ivs(const AgetoSeen& seen){
    std::array<std::vector<int>, 6> ret;
    for (size_t stat = 0; stat < 6; stat++){
        for (int iv = 0; iv < 32; iv++){
            if (std::all_of(seen.levels.begin(), seen.levels.end(), [&](const AgetoSeen::AtLevel& at){
                return stat_at(seen.gift, seen.nature, stat, iv, at.level) == at.stats[stat];
            })){
                ret[stat].emplace_back(iv);
            }
        }
    }
    return ret;
}

std::vector<AgetoPokemon> ageto_places(const AgetoSeen& seen, size_t most){
    const std::array<std::vector<int>, 6> ivs = ageto_ivs(seen);
    std::array<std::array<bool, 32>, 6> fits{};
    for (size_t stat = 0; stat < 6; stat++){
        for (int iv : ivs[stat]){
            fits[stat][(size_t)iv] = true;
        }
    }

    //  The upper half of the first number is known but for one bit.
    std::vector<AgetoPokemon> ret;
    for (int hp : ivs[0]) for (int attack : ivs[1]) for (int defense : ivs[2]) for (uint32_t top = 0; top < 2; top++){
        const uint32_t upper = top << 15 | (uint32_t)defense << 10 | (uint32_t)attack << 5 | (uint32_t)hp;
        for (uint32_t lower = 0; lower < 65536; lower++){
            const uint32_t state = upper << 16 | lower;
            const uint32_t second = next_state(state) >> 16;
            if (!fits[3][second >> 5 & 31] || !fits[4][second >> 10 & 31] || !fits[5][second & 31]){
                continue;
            }
            const AgetoPokemon pokemon = ageto_pokemon(seen.gift, xd_rng_advance(state, (uint32_t)-1));
            if (pokemon.nature != seen.nature){
                continue;
            }
            ret.emplace_back(pokemon);
            if (ret.size() >= most){
                return ret;
            }
        }
    }
    return ret;
}

std::optional<AgetoWay> ageto_way(uint64_t steps, uint32_t most_pikachu){
    std::optional<AgetoWay> best;
    for (uint64_t refuse = 0; refuse * AGETO_REFUSE <= steps; refuse++){
        const uint64_t left = steps - refuse * AGETO_REFUSE;
        //  At most this much is left for Pikachu.
        const uint64_t room = (uint64_t)most_pikachu * AGETO_PIKACHU;
        const uint64_t from = left > room ? (left - room + AGETO_FULL_PARTY - 1) / AGETO_FULL_PARTY : 0;
        for (uint64_t full = from; full * AGETO_FULL_PARTY <= left; full++){
            const uint64_t rest = left - full * AGETO_FULL_PARTY;
            if (rest % AGETO_PIKACHU != 0){
                continue;
            }
            const AgetoWay way{(uint32_t)refuse, (uint32_t)full, (uint32_t)(rest / AGETO_PIKACHU)};
            if (!best || way.actions() < best->actions()){
                best = way;
            }
        }
    }
    return best;
}

std::vector<AgetoTarget> ageto_targets(
    uint32_t now, int nature, const XdStats& least_ivs, uint64_t most_steps, uint32_t most_pikachu
){
    std::vector<AgetoTarget> ret;
    uint32_t state = xd_rng_advance(now, AGETO_GIVE_FIRST);
    for (uint64_t steps = 0; steps <= most_steps; steps++, state = next_state(state)){
        const AgetoPokemon celebi = ageto_pokemon(AgetoGift::CELEBI, state);
        bool wanted = nature < 0 || celebi.nature == nature;
        for (size_t c = 0; c < 6; c++){
            wanted &= celebi.ivs[c] >= least_ivs[c];
        }
        if (!wanted){
            continue;
        }
        if (const std::optional<AgetoWay> way = ageto_way(steps, most_pikachu)){
            ret.push_back({steps, *way, celebi});
        }
    }
    std::stable_sort(ret.begin(), ret.end(), [](const AgetoTarget& a, const AgetoTarget& b){
        return a.way.actions() < b.way.actions();
    });
    return ret;
}

bool ageto_asks(const std::string& text){
    //  OCR puts spaces between the letters now and then.
    QString all = QString::fromStdString(text);
    static const QRegularExpression SPACES("\\s+");
    all.remove(SPACES);
    return all.contains(QStringLiteral(u"\u308F\u3051\u3066\u3042\u3052\u308B"))      //  わけてあげる
        || all.contains(QStringLiteral(u"\u3042\u3052\u308B\u304B\u306A"));           //  あげるかな
}



namespace{


//
//  Celebi Calculator
//

std::vector<int> numbers_in(const std::string& text){
    std::vector<int> ret;
    static const QRegularExpression between("[^0-9]+");
    for (const QString& part : QString::fromStdString(text).split(between, Qt::SkipEmptyParts)){
        ret.emplace_back(part.toInt());
    }
    return ret;
}

IntegerEnumDropdownDatabase make_nature_database(bool any){
    IntegerEnumDropdownDatabase ret;
    if (any){
        ret.add(0, "any", "Any");
    }
    for (size_t c = 0; c < xd_nature_names().size(); c++){
        std::string slug = xd_nature_names()[c];
        slug[0] = (char)(slug[0] - 'A' + 'a');
        ret.add(c + 1, slug, xd_nature_names()[c]);
    }
    return ret;
}
const IntegerEnumDropdownDatabase& natures(){
    static const IntegerEnumDropdownDatabase database = make_nature_database(false);
    return database;
}
const IntegerEnumDropdownDatabase& natures_or_any(){
    static const IntegerEnumDropdownDatabase database = make_nature_database(true);
    return database;
}

//  What both programs say above their options.
class CelebiGuideOption : public BatchOption{
public:
    CelebiGuideOption()
        : BatchOption(LockMode::LOCK_WHILE_RUNNING)
        , NEEDS(
            "<b>What you need:</b> a Japanese GameCube (or one that plays Japanese discs), the Japanese Pokemon Colosseum with a "
            "save in which all 48 Shadow Pokemon are purified, the Japanese bonus disc that came with it, a GameCube - Game Boy "
            "Advance link cable, a Game Boy Advance, and at least two Japanese games of Ruby, Sapphire, Emerald, FireRed or "
            "LeafGreen that finished the Pokemon League: one to learn where the game is, and one for the Celebi that you want. "
            "Pikachu also costs 5000 Poke Coupons in that game, which you win at Mt. Battle with its team. A game gets only one "
            "Celebi and one Pikachu. This Celebi is never shiny: only its nature and IVs can be chosen."
        )
    {
        PA_ADD_STATIC(NEEDS);
    }

private:
    StaticTextOption NEEDS;
};

class CelebiCalculator : public ComputerProgramInstance{
public:
    CelebiCalculator()
        : HOW_TO(
            "On the Japanese bonus disc every Celebi and every Pikachu comes from a row of numbers that only moves on when you do "
            "something. So one of them, of which you know the IVs, tells which Celebi comes after what.<br><br>"
            "<b>1.</b> Start the disc. The first Celebi goes to your save of Colosseum itself. Then receive a Pikachu (or a Celebi) in "
            "the first game of the Game Boy Advance, and do not turn the GameCube off after that. <b>2.</b> Give that Pokemon Rare "
            "Candies, without a battle, and type its stats in below for a few levels. "
            "<b>3.</b> Say which Celebi you want, and start this program: it says how often to refuse Celebi and what else to do "
            "before you receive it in the other game. \"Refuse Celebi\" can do most of that for you.<br><br>"
            "Experimental: the calculation was checked with one known Celebi, not on a console."
        )
        , GIFT(
            "<b>The Pokemon that you received:</b>",
            {
                {AgetoGift::PIKACHU,    "pikachu",  "Pikachu"},
                {AgetoGift::CELEBI,     "celebi",   "Celebi"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            AgetoGift::PIKACHU
        )
        , SEEN_NATURE(
            "<b>Its nature:</b>",
            natures(),
            LockMode::LOCK_WHILE_RUNNING,
            1
        )
        , SEEN_STATS(
            false,
            "<b>Its level and stats:</b><br>The level, HP, Attack, Defense, Sp. Atk, Sp. Def and Speed. Then the same again for "
            "another level: with five to ten levels up to about 40, nearly always one place is left.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "10: 28 18 12 17 15 25; 25: 56 38 25 35 32 58"
        )
        , SINCE(
            "<b>Steps since then:</b><br>0 when you did nothing on the disc after it. Otherwise 42488 for each time that you refused "
            "Celebi, 32048 for each time with six Pokemon in the party, 7 for each Pikachu without a memory card.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 4000000000
        )
        , NATURE(
            "<b>The Celebi that you want, nature:</b>",
            natures_or_any(),
            LockMode::LOCK_WHILE_RUNNING,
            0
        )
        , LEAST_IVS(
            false,
            "<b>The Celebi that you want, IVs at least:</b><br>HP, Attack, Defense, Sp. Atk, Sp. Def, Speed.",
            LockMode::LOCK_WHILE_RUNNING,
            "20, 0, 20, 25, 20, 25", "20, 0, 20, 25, 20, 25"
        )
        , MOST_STEPS(
            "<b>Look ahead at most this many steps:</b><br>A million steps is refusing Celebi 24 times.",
            LockMode::LOCK_WHILE_RUNNING,
            5000000, 1000, 50000000
        )
        , MOST_PIKACHU(
            "<b>At most this many times Pikachu:</b><br>Receiving Pikachu on the GameCube and taking the memory card out moves only "
            "7 steps: it makes the way fit exactly. With 0 hardly any Celebi can be reached.",
            LockMode::LOCK_WHILE_RUNNING,
            60, 0, 1000
        )
    {
        PA_ADD_STATIC(HOW_TO);
        PA_ADD_OPTION(GUIDE);
        PA_ADD_OPTION(GIFT);
        PA_ADD_OPTION(SEEN_NATURE);
        PA_ADD_OPTION(SEEN_STATS);
        PA_ADD_OPTION(SINCE);
        PA_ADD_OPTION(NATURE);
        PA_ADD_OPTION(LEAST_IVS);
        PA_ADD_OPTION(MOST_STEPS);
        PA_ADD_OPTION(MOST_PIKACHU);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Celebi Calculator, experimental)", COLOR_BLUE);

        AgetoSeen seen;
        seen.gift = GIFT;
        seen.nature = (int)SEEN_NATURE.current_value() - 1;
        const std::vector<int> numbers = numbers_in(SEEN_STATS);
        if (numbers.empty() || numbers.size() % 7 != 0){
            throw UserSetupError(
                env.logger(), "Type the level and the six stats of the Pokemon that you received: seven numbers for each level."
            );
        }
        for (size_t c = 0; c < numbers.size(); c += 7){
            AgetoSeen::AtLevel at{numbers[c], {}};
            if (at.level < 10 || at.level > 100){
                throw UserSetupError(env.logger(), "A level must be from 10 to 100: " + std::to_string(at.level) + ".");
            }
            std::copy(numbers.begin() + (std::ptrdiff_t)c + 1, numbers.begin() + (std::ptrdiff_t)c + 7, at.stats.begin());
            seen.levels.emplace_back(at);
        }
        const std::vector<int> least = numbers_in(LEAST_IVS);
        XdStats least_ivs;
        if (least.size() != least_ivs.size()){
            throw UserSetupError(env.logger(), "The IVs that you want must be six numbers, such as 20, 0, 20, 25, 20, 25.");
        }
        std::copy(least.begin(), least.end(), least_ivs.begin());

        static const char* const NAMES[6] = {"HP", "Attack", "Defense", "Sp. Atk", "Sp. Def", "Speed"};
        const std::array<std::vector<int>, 6> ivs = ageto_ivs(seen);
        std::string text;
        for (size_t c = 0; c < 6; c++){
            if (ivs[c].empty()){
                throw UserSetupError(
                    env.logger(),
                    std::string("No Pokemon with this nature has these stats: look at ") + NAMES[c] + " again. It must not have been in a "
                    "battle."
                );
            }
            text += std::string(c == 0 ? "" : ", ") + NAMES[c] + " " + std::to_string(ivs[c].front())
                + (ivs[c].size() == 1 ? "" : " to " + std::to_string(ivs[c].back()));
        }
        env.log("Its IVs: " + text + ".");

        const std::vector<AgetoPokemon> places = ageto_places(seen, 1000);
        scope.throw_if_cancelled();
        if (places.empty()){
            throw UserSetupError(
                env.logger(), "The bonus disc does not give a Pokemon with this nature and these stats: something was typed wrong."
            );
        }
        if (places.size() > 1){
            env.log(
                (places.size() >= 1000 ? "More than 1000" : std::to_string(places.size()))
                + " places of the generator fit. Give it more Rare Candies, and add the stats of more levels.",
                COLOR_RED
            );
            return;
        }
        env.log("The generator is found: the Pokemon that you received is " + places[0].to_str() + ".", COLOR_GREEN);

        const uint32_t now = xd_rng_advance(places[0].after, (uint32_t)(uint64_t)SINCE);
        const std::vector<AgetoTarget> targets = ageto_targets(
            now, (int)NATURE.current_value() - 1, least_ivs, MOST_STEPS, MOST_PIKACHU
        );
        if (targets.empty()){
            env.log("No such Celebi can be reached in this many steps. Ask for lower IVs or any nature, or look further.", COLOR_ORANGE);
            return;
        }
        env.log(std::to_string(targets.size()) + " can be reached. The ones with the least work:", COLOR_GREEN);
        for (size_t c = 0; c < std::min<size_t>(targets.size(), 10); c++){
            const AgetoTarget& target = targets[c];
            env.log(
                target.celebi.to_str() + ": refuse Celebi " + std::to_string(target.way.refuse) + " times, offer it "
                + std::to_string(target.way.full_party) + " times to a game with six Pokemon in the party, and receive Pikachu "
                + std::to_string(target.way.pikachu) + " times without a memory card (" + std::to_string(target.steps) + " steps)."
            );
        }
        env.log(
            "The order makes no difference. After that receive Celebi. Go on quickly while Celebi is in the air: when it hovers for a "
            "few seconds, the generator moves on 2792 steps, and then you have to begin again with another Pokemon.",
            COLOR_BLUE
        );
    }

private:
    StaticTextOption HOW_TO;
    CelebiGuideOption GUIDE;
    EnumDropdownOption<AgetoGift> GIFT;
    IntegerEnumDropdownOption SEEN_NATURE;
    StringOption SEEN_STATS;
    SimpleIntegerOption<uint64_t> SINCE;
    IntegerEnumDropdownOption NATURE;
    StringOption LEAST_IVS;
    SimpleIntegerOption<uint32_t> MOST_STEPS;
    SimpleIntegerOption<uint32_t> MOST_PIKACHU;
};

class CelebiCalculator_Descriptor : public ComputerProgramDescriptor{
public:
    CelebiCalculator_Descriptor()
        : ComputerProgramDescriptor(
            "PokemonColosseum:CelebiCalculator",
            STRING_POKEMON + " Colosseum", "Celebi Calculator",
            "",
            "Calculate how to get a Celebi with good IVs from the Japanese bonus disc. No controller needed.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override{
        return std::make_unique<CelebiCalculator>();
    }
};



//
//  Refuse Celebi
//

enum class CelebiAction{
    REFUSE,
    FULL_PARTY,
    HOVER,
};

class RefuseCelebi_Descriptor : public SingleSwitchProgramDescriptor{
public:
    RefuseCelebi_Descriptor()
        : SingleSwitchProgramDescriptor(
            "PokemonColosseum:RefuseCelebi",
            STRING_POKEMON + " Colosseum", "Refuse Celebi",
            "",
            "Refuse the Celebi of the Japanese bonus disc again and again, as often as \"Celebi Calculator\" says.",
            PanelQualityStanding::EXPERIMENTAL,
            ProgramControllerClass::StandardController_NoRestrictions,
            FeedbackType::REQUIRED,
            AllowCommandsWhenRunning::DISABLE_COMMANDS
        )
    {}

    struct Stats : public StatsTracker{
        Stats()
            : times(m_stats["Times"])
        {
            m_display_order.emplace_back("Times");
        }
        std::atomic<uint64_t>& times;
    };
    virtual std::unique_ptr<StatsTracker> make_stats() const override{
        return std::unique_ptr<StatsTracker>(new Stats());
    }
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession&
    ) const override;
};

class RefuseCelebi : public SingleSwitchProgramInstance{
public:
    RefuseCelebi()
        : HOW_TO(
            "Moves the Japanese bonus disc on to the Celebi that you want: \"Celebi Calculator\" says how often.<br><br>"
            "<b>Before you start:</b> stand in front of the shrine on the bonus disc, so that A talks to the old man (Eagun, "
            "\"Rogan\" in Japanese). To refuse, leave the Game Boy Advance turned off: then nothing can be given away by mistake. "
            "To offer Celebi to a full party, connect the Game Boy Advance with six Pokemon in the party of its game.<br><br>"
            "The program presses A through the words, reads the question if you want to share Celebi, and answers it. After the last "
            "time it stops on that question. For this it also needs a BlueRetro adapter for the GameCube, a board that acts as a "
            "wireless Pro Controller, and a capture card.<br><br>"
            "Experimental: made after descriptions and one video, not tried on a console. Watch the first times, count along, and "
            "check with a Pikachu or a Celebi in \"Celebi Calculator\" where the game is, before you use your last Game Boy "
            "Advance game."
        )
        , ACTION(
            "<b>What to do:</b>",
            {
                {CelebiAction::REFUSE,      "refuse",       "Refuse Celebi (42488 steps each)"},
                {CelebiAction::FULL_PARTY,  "full-party",   "Offer it to a full party (32048 steps each)"},
                {CelebiAction::HOVER,       "hover",        "Let it hover in the air, then press A (about 1700 steps a second)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            CelebiAction::REFUSE
        )
        , TIMES(
            "<b>How often:</b><br>For the first two.",
            LockMode::LOCK_WHILE_RUNNING,
            24, 1, 10000
        )
        , MINUTES(
            "<b>Minutes to hover:</b><br>For the last one: start the program while Celebi is in the air and the text waits for A. How "
            "far the game moves on is not exact, so find out again where it is after that.",
            LockMode::LOCK_WHILE_RUNNING,
            10, 1, 10000
        )
        , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
        , NOTIFICATIONS({
            &NOTIFICATION_STATUS_UPDATE,
            &NOTIFICATION_PROGRAM_FINISH,
            &NOTIFICATION_ERROR_FATAL,
        })
    {
        PA_ADD_STATIC(HOW_TO);
        PA_ADD_OPTION(GUIDE);
        PA_ADD_OPTION(ACTION);
        PA_ADD_OPTION(TIMES);
        PA_ADD_OPTION(MINUTES);
        PA_ADD_OPTION(NOTIFICATIONS);
    }

    virtual void start_program_border_check(VideoStream&, FeedbackType) override{}

    virtual void program(SingleSwitchProgramEnvironment& env, CancellableScope& scope) override{
        ProControllerContext context(scope, env.console.controller<ProController>());
        if (!context->is_ready()){
            throw UserSetupError(env.logger(), "Controller is not ready.");
        }
        if ((CelebiAction)ACTION == CelebiAction::HOVER){
            env.log("Celebi hovers for " + std::to_string((uint32_t)MINUTES) + " minutes.", COLOR_BLUE);
            for (uint32_t minute = 0; minute < MINUTES; minute++){
                send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
                context.wait_for(60s);
            }
            press(context, BUTTON_B);
            env.log("Done. Find out again where the game is, with a Pikachu or a Celebi.", COLOR_GREEN);
            send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
            return;
        }
        answer(env, context);
        send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    }

private:
    //  Through a BlueRetro adapter the A of the GameCube is where the B of the
    //  Switch is.
    static void press(ProControllerContext& context, Button button){
        pbf_press_button(context, button, 120ms, 80ms);
        context.wait_for_all_requests();
    }

    void answer(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
        RefuseCelebi_Descriptor::Stats& stats = env.current_stats<RefuseCelebi_Descriptor::Stats>();
        const bool refuse = (CelebiAction)ACTION == CelebiAction::REFUSE;

        //  The first text takes the longest: the model is loaded.
        OCR::ensure_ocr_instances(Language::Japanese, 1);
        OrreView view(OrreGame::COLOSSEUM, OrreConsole::GAMECUBE);
        uint32_t times = 0;
        bool on_question = false;
        std::string last_text;
        WallClock last_question = current_time();
        for (;;){
            VideoSnapshot frame = env.console.video().snapshot();
            if (!frame){
                throw UserSetupError(env.logger(), "There is no picture of the console: check the capture card.");
            }
            view.look_for_borders(*frame.frame);
            const std::string text = OCR::ocr_read(
                Language::Japanese, extract_box_reference(*frame.frame, view.game()), OCR::PageSegMode::AUTO
            );
            if (text != last_text){
                last_text = text;
                env.log("On the screen: " + QString::fromStdString(text).simplified().toStdString());
            }

            if (!ageto_asks(text)){
                on_question = false;
                if (current_time() - last_question > 5min){
                    OperationFailedExceptionWithScreenshot::fire(
                        ErrorReportMode::NO_ERROR_REPORT,
                        "The question if you want to share Celebi was not seen for five minutes. Start in front of the shrine of the bonus "
                        "disc.",
                        env.console
                    );
                }
                //  Not slowly: Celebi must not begin to hover.
                press(context, BUTTON_B);
                context.wait_for(300ms);
                continue;
            }
            last_question = current_time();
            if (on_question){
                //  The answer is not taken yet, or the words are still there.
                context.wait_for(300ms);
                if (++m_same_question > 10){
                    m_same_question = 0;
                    on_question = false;
                    times--;
                    env.log("The question is still there: it is answered again.", COLOR_ORANGE);
                }
                continue;
            }
            if (times >= TIMES){
                break;
            }
            //  YES and NO come a moment after the words, with YES chosen.
            context.wait_for(700ms);
            if (refuse){
                pbf_press_dpad(context, DPAD_DOWN, 120ms, 300ms);
            }
            press(context, BUTTON_B);
            on_question = true;
            m_same_question = 0;
            times++;
            stats.times = times;
            env.update_stats();
            env.log(
                std::string(refuse ? "Refused" : "Offered") + ": " + std::to_string(times) + " of " + std::to_string((uint32_t)TIMES) + ".",
                COLOR_PURPLE
            );
            send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
        }
        env.log(
            "Done: " + std::to_string(times) + " times, "
            + std::to_string((uint64_t)times * (refuse ? AGETO_REFUSE : AGETO_FULL_PARTY))
            + " steps. The game waits on the question if you want to share Celebi.",
            COLOR_GREEN
        );
    }

private:
    int m_same_question = 0;

    StaticTextOption HOW_TO;
    CelebiGuideOption GUIDE;
    EnumDropdownOption<CelebiAction> ACTION;
    SimpleIntegerOption<uint32_t> TIMES;
    SimpleIntegerOption<uint32_t> MINUTES;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};

std::unique_ptr<GameConsole::ConsoleProgramInstance> RefuseCelebi_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<RefuseCelebi>();
}


}   //  namespace


void add_ageto_celebi_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- Celebi (Japanese bonus disc, experimental) ----");
    list.emplace_back(std::make_unique<CelebiCalculator_Descriptor>());
    list.emplace_back(std::make_unique<RefuseCelebi_Descriptor>());
}



//
//  Tests
//

namespace{

class Test_PokemonAgetoCelebi : public UnitTest{
public:
    Test_PokemonAgetoCelebi()
        : UnitTest("AIPlaysAll::PokemonAgetoCelebi - the way to a Celebi")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  One that players know.
        const AgetoPokemon known = ageto_pokemon(AgetoGift::CELEBI, 0xB7306CCC);
        check(
            known.pid == 0x9D0B117D && known.ivs == XdStats{31, 14, 31, 30, 31, 30}
            && xd_nature_names()[(size_t)known.nature] == "Timid",
            "the known Celebi: " + known.to_str()
        );

        for (const AgetoGift gift : {AgetoGift::CELEBI, AgetoGift::PIKACHU}){
            const std::string name = gift == AgetoGift::CELEBI ? "Celebi" : "Pikachu";
            const AgetoPokemon made = ageto_pokemon(gift, 0x31415926);

            //  From its stats back to the generator.
            AgetoSeen seen;
            seen.gift = gift;
            seen.nature = made.nature;
            for (int level : {10, 20, 25, 30, 33, 37, 40, 100}){
                seen.levels.push_back({level, ageto_stats(gift, made, level)});
            }
            const std::vector<AgetoPokemon> places = ageto_places(seen, 100);
            check(!places.empty() && places.size() <= 4, name + ": places that fit: " + std::to_string(places.size()));
            check(
                std::any_of(places.begin(), places.end(), [&](const AgetoPokemon& place){ return place.before == made.before; }),
                name + ": its own place is one of them"
            );
            for (const AgetoPokemon& place : places){
                check(place.ivs == made.ivs && place.nature == made.nature, name + ": every place gives the same one");
            }
            seen.levels[0].stats[2] += 20;
            check(ageto_places(seen, 100).empty(), name + ": wrong stats fit nowhere");
        }

        //  Never a shiny one, and the generator goes on from the last number.
        uint32_t state = 1;
        int again = 0;
        for (int c = 0; c < 100000; c++, state = xd_rng_advance(state, 1)){
            const AgetoPokemon celebi = ageto_pokemon(AgetoGift::CELEBI, state);
            const uint32_t steps = xd_rng_steps(state, celebi.after);
            check((31121 ^ (celebi.pid >> 16) ^ (celebi.pid & 0xffff)) >= 8, "a shiny Celebi");
            check(steps >= 5 && steps % 2 == 1, "the steps for a Celebi");
            again += steps > 5;
        }
        check(again > 0, "a shiny one is made again");

        //  The way to a target.
        check(ageto_way(0, 0) && ageto_way(0, 0)->actions() == 0, "no way at all");
        check(!ageto_way(1, 60), "one step cannot be made");
        const std::optional<AgetoWay> way = ageto_way(3 * 42488 + 2 * 32048 + 5 * 7, 10);
        check(way && way->steps() == 3 * 42488 + 2 * 32048 + 5 * 7 && way->actions() <= 10, "a way that is there");

        const uint32_t now = 0x12345678;
        const XdStats least{20, 0, 20, 20, 20, 20};
        const std::vector<AgetoTarget> targets = ageto_targets(now, -1, least, 2000000, 60);
        check(!targets.empty(), "targets");
        for (const AgetoTarget& target : targets){
            //  What the player does.
            uint32_t here = now;
            for (uint32_t c = 0; c < target.way.refuse; c++) here = xd_rng_advance(here, 42488);
            for (uint32_t c = 0; c < target.way.full_party; c++) here = xd_rng_advance(here, 32048);
            for (uint32_t c = 0; c < target.way.pikachu; c++) here = xd_rng_advance(here, 7);
            const AgetoPokemon celebi = ageto_pokemon(AgetoGift::CELEBI, xd_rng_advance(here, 29278));
            check(celebi.pid == target.celebi.pid && celebi.ivs == target.celebi.ivs, "what comes at the end of the way");
            check(celebi.ivs[0] >= 20 && celebi.ivs[5] >= 20, "and that it is what was asked for");
            check(target.way.pikachu <= 60, "not too often Pikachu");
        }

        check(ageto_asks("セレビィを わけてあげるかな？"), "the question");
        check(ageto_asks("わ け て あ げ る かな"), "the question, with spaces");
        check(!ageto_asks("きみが ともだちの"), "other words");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_PokemonAgetoCelebi(UnitTestDatabase& database){
    database.add<Test_PokemonAgetoCelebi>();
}



}
}
