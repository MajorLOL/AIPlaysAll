/*  AIPlaysAll Arknights: AI Plays (the phone, over USB)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The explanations are for the AI, in English like the game: each says how that part
 *  works, the words on its buttons, a plan that makes sense and when to stop. Keep
 *  them short, every request to the AI takes them along.
 *
 */

#include <algorithm>
#include <QImage>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_ArknightsBattleTools.h"
#include "AIPlaysAll_ArknightsPlay.h"
#include "AIPlaysAll_ArknightsProgram.h"
#include "AIPlaysAll_ArknightsStrategies.h"
#include "AIPlaysAll_PhoneGame.h"
#include "AIPlaysAll_ArknightsAI.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace Android;


namespace{


const char* const SETUP =
    "<b>Experimental:</b> new, and not tried on a phone yet. Stay with it, and tell us how it goes.<br>"
    "<b>A program that plays for you is most likely against the rules of Arknights</b> and can get the account "
    "suspended: use a spare account, at your own risk.<br>"
    "<b>What it does:</b> an AI plays what you choose below. It gets pictures of the phone's screen, and touches and "
    "swipes it. It thinks for seconds before each touch and pauses a battle to do so, so it is slow, and it "
    "loses battles. A battle takes dozens of actions, a run of Integrated Strategies many hundreds: the two limits below "
    "end it earlier.<br>"
    "<b>It never spends</b> Originite Prime, Orundum or money: the AI is told so, and the program reads each window first and "
    "refuses a touch that would. That cannot be turned off.<br>"
    "<b>Who pays:</b> with \"The program's AI\", the AI of the panel \"AI Assistant\": its service bills you for each "
    "request. Without a key: let another AI program of your own play (see \"Who plays\").<br>"
    "<b>What it needs:</b> an Android phone on this computer's USB (the setup, console \"Android phone\") with the "
    "English version of Arknights, signed in. The program starts the game.";


//  ---- For every topic

const char* const GAME =
    "Arknights is a tower defense game, held on its side.\n"
    "Getting around: the home screen has Terminal (all stages, events and modes), Squads, Operators, Missions, Base and "
    "more. The arrow at the top left of a page goes back, and so does BACK; the house beside it opens a menu to other "
    "pages. An event often has a banner of its own on the home screen. Windows of rewards and most messages go away with "
    "a touch beside them. A question has two halves at the bottom without words: left is no, right is yes. Stories can "
    "be skipped (SKIP, then yes).\n"
    "A battle: enemies walk along fixed routes from the red gates to the blue gate. Each one that gets in takes a Life "
    "Point; at 0 the battle is lost. You put operators in their way.\n"
    "- The bar at the bottom has a card for each operator that is not on the field, with its price in DP. DP come by "
    "themselves, about one a second, and stand above the bar at the right with the Unit Limit (how many more may "
    "stand). A dark card costs more than there is; a red one with a number is one that left the field and has to wait.\n"
    "- Deploying is two swipes. First drag the card to a tile (swipe from the card to the tile, 500 to 800 ms): "
    "the tiles that can take it light up while you drag, low ones for melee (Vanguard, Guard, Defender, most Specialists), "
    "raised ones for ranged (Sniper, Caster, Medic, most Supporters). Then a diamond is around the operator: swipe from the "
    "operator about one tile in the direction it must face (300 ms), and end inside the diamond: outside it the operator goes "
    "back to the bar. It stands only after this second swipe.\n"
    "- Touch an operator on the field: its range shows, with its skill at its lower right (ready when the bar under it is full) "
    "and Retreat at its upper left. Retreat gives back part of its DP; a card can come back later at a higher price. Touch "
    "beside it to close.\n"
    "- Time goes on while you think. The buttons at the top right are the speed (keep it at 1x) and pause. So: pause, "
    "look, decide, let it run, do one thing, pause. While the game is paused nothing can be deployed. In the first "
    "seconds there is nothing to do but wait for DP.\n"
    "- A plan that works on most maps: a Vanguard first where the first route is narrow (cheap, and it makes DP), then a "
    "blocker (Defender or Guard) on each route near the blue gate, facing where they come from, then ranged damage and "
    "a Medic behind them that reach that spot. A melee operator holds up only as many enemies as its block count. Flying "
    "enemies are not held up: Snipers or Casters must reach them. Use skills when a strong enemy arrives. Once the "
    "routes hold, only look now and then.\n"
    "- To leave a battle: the gear or arrow at the top left, then yes. It counts as lost; the game says how much of the Sanity comes back.\n"
    "Sanity is what stages cost. When it is used up, stop: do not refill it, with potions neither, unless the goal says so.";


const char* const MINIGAME =
    "The player describes the minigame in the goal; if that does not say enough, find out yourself.\n"
    "- Where: open the event (its banner on the home screen, or Terminal, Event). A minigame is a button or a tab of "
    "its own on the page of the event, next to the stages and the shop. If it is locked, the page says what has to be "
    "cleared first: tell the player and stop, unless the goal says to do that too.\n"
    "- First learn the rules: read the explanation (an i or a question mark, or the pictures shown at the first start), "
    "and write the rules and the buttons down with note. Try what one touch does before you make plans.\n"
    "- Play round by round. After each round read the result, note what was good and change one thing. Take the "
    "rewards the event gives for it (a page of missions or milestones, Claim or Collect All).\n"
    "- Each of your touches takes seconds. A game of cards, tiles, choices or building goes well; a game that asks for a "
    "touch at the right moment does not: say so after a few tries, and stop.\n"
    "- Stop when the goal is reached, when the day's rounds or rewards are used up, or when three rounds bring nothing.";


const char* const EVENT_STAGES =
    "Clear the stages of an event that were not cleared yet.\n"
    "- Where: the banner on the home screen, or Terminal, Event. The stages are on a map that you swipe sideways, "
    "named by letters and a number (such as AD-1), with EX in the name of the hard ones. Three marks above a "
    "stage are its stars; a stage without them was not cleared, and a lock means that an earlier one comes first. Work "
    "from left to right; EX stages after the normal ones. Parts of an event can open days later.\n"
    "- The page of a stage says its Sanity, the recommended level and its enemies: open those, and look for flying ones, for "
    "ones that cannot be blocked and for a boss, and note them. Leave Challenge Mode off unless the goal asks for it.\n"
    "- Auto Deploy only repeats a battle that was won with 3 stars and without a support unit: on a new stage it cannot be on. "
    "Start, then choose the squad: up to 12 operators, the highest levels, with 2 Vanguards, 2 or 3 that block, 2 Medics, Snipers "
    "and Casters. One support unit of a friend may come along, but then the win gives no Auto Deploy. Then start the "
    "operation.\n"
    "- In the battle, watch where the first enemies walk and build there. For 3 stars no Life Point may be lost.\n"
    "- Lost: note which enemy got through, where and when, and change that (another operator, another tile, "
    "another order). After three losses on one stage leave it, say what it needs, and go on with another that is open.\n"
    "- Practice costs a Practice Plan and no Sanity, and gives no clear: good to see an EX stage first.\n"
    "- Do not buy anything in the event's shop. Stop when all open stages are cleared or the Sanity is used up.";


const char* const INTEGRATED_STRATEGIES =
    "Integrated Strategies is a run through floors of a map with a squad that you build on the way; every run is "
    "different, and it costs no Sanity. It opens after stage 3-8.\n"
    "- Where: Terminal, Integrated Strategies, then a theme. The newest is The Black Flow of the Drowning Seekers; others are "
    "Sui's Garden of Grotesqueries, Sarkaz's Furnaceside Fables, Expeditioner's Joklumarkar, Mizuki & Caerula Arbor and "
    "Phantom & Crimson Solitaire. One run at a time over all themes: if one is under way, go on with it.\n"
    "- Your means in a run: Life Points (what gets through a battle costs them, at 0 the run is over), Hope (recruiting and "
    "promoting cost it; the more stars the more, 3 stars and Temporary Recruitment cost none or little; you get more with each "
    "Command Level), Originium Ingots (the coins of the run, for its trader) and Collectibles (help for the rest "
    "of the run).\n"
    "- Start: Regular Operations, the lowest difficulty unless the goal says otherwise, Select Squad (Leader Squad: more Life "
    "Points; Support Squad: more Hope and ingots; a Tactical squad makes two classes cheaper), then a set of recruitment "
    "vouchers, and Recruit with each: begin with one strong operator with many stars that does damage, then cheap ones that block and "
    "heal. Take only operators whose level is high. Conserve keeps a voucher for later, where the theme has it.\n"
    "- The map: choose the next node among those that light up, read its name, then confirm. Combat (or Operation), "
    "Emergency Ops (harder, better reward: only when the squad is strong), Dreadful Foe (the boss at the end of a floor), "
    "Rogue Trader (shop), Safe House (get Life Points or an upgrade), Encounter, Wish Fulfilled, Lost and Found, Scout, Prophecy (a choice: "
    "read what it costs). Prefer Safe House, Rogue Trader and Encounter when the squad is weak, and battles for "
    "Hope and Collectibles while you do not lose Life Points.\n"
    "- In The Black Flow of the Drowning Seekers walking over the map costs Energy, and without Energy a Hunt, a hard "
    "battle, begins. A Viewpoint gives Energy back; Dreadful Path leaves the area and keeps what is left. Parts "
    "you carry can be too many to move on: Discard some.\n"
    "- Before a battle choose who comes along, then Start. After it take the rewards one by one (Select, Recruit, Obtain), and then Leave now.\n"
    "- The trader takes only ingots: Purchase, Sell, Refresh. Buy recruitment vouchers and collectibles that suit the "
    "squad. The Prospective Investment System there keeps ingots for later runs: put in what you do not need.\n"
    "- Never buy levels of the reward track: that takes Originite Prime.\n"
    "- Giving up a battle ends the whole run. Stop when the run is over (it shows the result: tap to continue until the page of "
    "the theme is back), or when the player's goal is reached. A run that is not finished is kept by the game: you can stop "
    "between two nodes at any time.";


const char* const RECLAMATION =
    "Reclamation Algorithm is a building game with battles, that keeps its state from day to day. It opens after stage 3-8. "
    "Where: Terminal, Reclamation Algorithm, choose a theme, Enter Theme. If the goal names no theme, play Relaunch "
    "Anchor.\n"
    "Relaunch Anchor: build a settlement in a number of days.\n"
    "- Choose a stage of the Main Sequence, the difficulty (Assisted Building Mode is the easy one), a Tactical Tendency (Agriculture and "
    "Cultivation, Business Management, Fortress Warfare, Crafting and Building, Mission Support: what the "
    "days will bring more of), and recruit the first operators; one can be a friend's. Their skills cannot be "
    "changed afterwards.\n"
    "- Each day begins with a Rest Phase: recruit, trade, cook, View Map. Then Start. On the first day deploy the Rhodes "
    "Island Gathering Station, in a place with room around it: enemies come for it.\n"
    "- During the day the field is that of a battle: operators gather, craft and fight. Build and Craft make Constructs from "
    "blueprints out of what was gathered; place them like operators. Missions give Build Score: open them, Select a mission, "
    "and do the one you have the resources for. Keep some fighters near the station.\n"
    "- What counts is the Build Score. Each day has a Daily Construction Index: below it at the end of the day the "
    "construction is halted. The Construction Index of the stage wins it. When the day's index is reached and there "
    "is nothing useful left to do, the day can be ended early (it is saved, and the next Rest Phase follows).\n"
    "- The Sun Valley Vendor takes Crude Gold, the coins of this mode: Purchase, Sell, Refresh. Buy recruit slots and what a "
    "mission lacks. New Rhodes Island (Enter New R.I.) has the lasting upgrades: Plans, Garrison.\n"
    "- Never touch Terminate: it throws the construction away. To stop, end the day or leave at a Rest Phase, "
    "where the game has saved, and go on with Continue later.\n"
    "Tales Within the Sand: an older theme, a map of zones around a Headquarters.\n"
    "- A day has two Acts; what is not used is lost. Going into a zone costs an Act and energy drinks (2, or 3 with "
    "7 operators or more), and who went is tired until the next day: make two squads. Without drinks, cook some.\n"
    "- Resource Zone gives wood, stone and ore, Hunting Zone food, Encounter a choice, Mountain Pass opens a new region, "
    "Conflict Zone and Fortress are fights. Use the Tech Tree, the Workbench (tools and constructs) and the Cooking "
    "Platform at the Headquarters.\n"
    "- Enemy raids walk over the map toward the Headquarters: beat them before they arrive, or defend it. Every third day is a "
    "Calculation Day, when the game saves; only the last two saves are kept.\n"
    "- In a zone, gather first, and leave through the menu when done (Leave Current Zone): that keeps what was gathered. "
    "Emergency Evacuation gives the whole run up, and wiping the save ends it: never do either.\n"
    "In both, note the day, the goal of the day and what is missing, and stop at the end of a day.";


const char* const OTHER =
    "The player wrote the goal; do that and nothing else. If it is not clear where in the game it is, look at the home "
    "screen and the Terminal first. Say what you found when it cannot be done, and stop.";


PhoneLimits limits(){
    PhoneLimits ret;
    ret.never_spent = "Originite Prime, Orundum and money";
    ret.currencies = {"Originite Prime", "Orundum"};
    ret.closed_pages = {
        "Headhunt x1", "Headhunt 1", "Google Play", "Pay with", "Buy the Outfit", "Restore with Originite",
    };
    ret.closed_buttons = {"Headhunt", "Headhunting", "Store"};
    ret.own_shops = {
        "Rogue Trader", "Obscure Trader", "Originium Ingot", "Prospective Investment", "Investment Entrance", "Bulk Sell",
        "Crude Gold", "Sun Valley Vendor", "Trading Post",
    };
    ret.closed_questions = {"Wipe save data", "want to wipe your save", "Confirm Wipe", "Terminate construction", "Emergency Evacuation"};
    ret.questions_why = "a save or a construction is never thrown away";
    return ret;
}

PhonePreset make_preset(){
    PhonePreset preset;
    preset.identifier = "AIPlaysAll:ArknightsAIPlays";
    preset.list_name = LIST_NAME;
    preset.description =
        "An AI plays what you choose: an event's minigame or stages, Integrated Strategies, Reclamation Algorithm, or "
        "a goal of your own.";
    preset.setup = SETUP;
    preset.game = LIST_NAME;
    preset.notes = GAME;
    preset.package = PACKAGE;
    preset.goal_example = "For example: Play one run of Integrated Strategies on the lowest difficulty, and stop at its result.";
    preset.about_example = "For example: My strongest operators are SilverAsh, Exusiai and Eyjafjalla.";
    preset.topics = {
        {"minigame", "A minigame of an event (describe it in the goal)", MINIGAME, ""},
        {"event-stages", "Stages of an event that are not cleared yet, also EX", EVENT_STAGES,
            "Clear the stages of the current event that are not cleared yet, the normal ones first and then the EX stages, "
            "as far as the Sanity goes."},
        {"integrated-strategies", "Integrated Strategies", INTEGRATED_STRATEGIES,
            "Play one run of Integrated Strategies in the newest theme on the lowest difficulty, as far as it "
            "goes. If a run is under way, go on with that one. Stop when its result was shown."},
        {"reclamation-algorithm", "Reclamation Algorithm", RECLAMATION,
            "Play Reclamation Algorithm, the theme Relaunch Anchor: go on with the construction that is under way, or begin the next "
            "stage of the Main Sequence. Reach the index of each day. Stop when the stage is built or halted."},
        {"other", "Something else (write the goal)", OTHER, ""},
    };
    preset.limits = limits();
    preset.make_tools = [](PhoneGame::Host& phone, const PlayTopic*){
        return make_battle_tools(phone, limits());
    };
    //  A battle has small numbers and a grid of tiles, and is long.
    preset.large_pictures = true;
    preset.max_actions = 500;
    preset.max_cost = 1.00;
    return preset;
}


//  The windows of the game, by the words that its English version has for them.
class Test_ArknightsAI : public UnitTest{
public:
    Test_ArknightsAI()
        : UnitTest("AIPlaysAll::Arknights - AI Plays: what is never spent, and what may be")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const PhonePreset& preset = ai_preset();
        failures += phone_preset_failures(preset);

        struct Text{
            const char* words;
            double x;
            double y;
        };
        const auto refused = [&](const std::vector<Text>& texts, double x, double y, const PhoneRules& rules){
            std::vector<PhoneGame::TextLine> lines;
            for (const Text& text : texts){
                const QString words = QString::fromUtf8(text.words);
                const int width = (int)words.size() * 14;
                lines.push_back(PhoneGame::TextLine{words, 1, QRect((int)(text.x * 1600) - width / 2, (int)(text.y * 720) - 17, width, 34)});
            }
            const PhoneGame::Screen screen(QImage(1600, 720, QImage::Format_RGB32), std::move(lines));
            return !phone_touch_refusal(screen, screen.at(x, y), *preset.limits, rules).empty();
        };
        //  The rules of the page are off in the first ones: these hold without them.
        const PhoneRules none = PhoneRules::none();
        const PhoneRules all = PhoneRules::all(false);
        const auto no = [&](const char* what, const std::vector<Text>& texts, double x, double y){
            if (!refused(texts, x, y, none)){
                failures += std::string("not refused: ") + what + "\n";
            }
        };
        const auto yes = [&](const char* what, const std::vector<Text>& texts, double x, double y){
            if (refused(texts, x, y, all)){
                failures += std::string("refused: ") + what + "\n";
            }
        };
        //  (The right half of a question is a picture without words: yes.)
        no("Sanity for Originite Prime", {{"Spend 1 Originite Prime to recover 135 Sanity?", 0.5, 0.4}}, 0.75, 0.75);
        no("the window of the Sanity", {{"Restore with potions", 0.55, 0.12}, {"Restore with Originite Prime", 0.8, 0.12}}, 0.75, 0.8);
        no("Orundum for a pull", {{"Spend 600 Orundum to recruit", 0.5, 0.4}}, 0.75, 0.75);
        no("Originite Prime for Orundum", {{"Spend 4 Originite Prime to", 0.5, 0.38}, {"exchange for 720 Orundum?", 0.5, 0.44}}, 0.75, 0.75);
        no("the page of headhunting", {{"Headhunt x1", 0.65, 0.92}, {"Headhunt x10", 0.85, 0.92}}, 0.85, 0.92);
        no("the button of headhunting", {{"Headhunt", 0.8, 0.7}, {"Terminal", 0.7, 0.3}}, 0.8, 0.7);
        no("the button of the store", {{"Store", 0.6, 0.7}, {"Terminal", 0.7, 0.3}}, 0.6, 0.7);
        no("a level of the reward track", {{"Spend Originite Prime to buy to the level", 0.5, 0.4}, {"Purchase", 0.7, 0.8}}, 0.7, 0.8);
        no("levels in a mode with ingots on the screen", {{"Originium Ingot 12", 0.8, 0.05}, {"Buy level with Originite Prime", 0.5, 0.5}}, 0.5, 0.5);
        no("a payment", {{"Google Play", 0.2, 0.5}, {"1-tap buy", 0.5, 0.9}}, 0.5, 0.9);
        no("the end of a save", {{"Wipe save data?", 0.5, 0.35}}, 0.75, 0.75);
        no("the end of a run in the sand", {{"Emergency Evacuation", 0.5, 0.35}}, 0.75, 0.75);
        no("the end of a construction", {{"Terminate construction?", 0.5, 0.35}, {"Terminate", 0.7, 0.75}}, 0.7, 0.75);

        yes("the Terminal", {{"Headhunt", 0.8, 0.7}, {"Store", 0.6, 0.7}, {"Terminal", 0.7, 0.3}}, 0.7, 0.3);
        yes("Start on a stage with Originite Prime to win", {{"Originite Prime", 0.2, 0.8}, {"Start", 0.9, 0.93}}, 0.9, 0.93);
        yes("a battle", {{"99", 0.95, 0.75}, {"Unit Limit 8", 0.9, 0.8}, {"12", 0.5, 0.97}}, 0.5, 0.5);
        yes("a stone", {{"Stone", 0.5, 0.5}, {"Build Score", 0.8, 0.1}}, 0.5, 0.5);
        yes("Purchase at the Rogue Trader", {{"Rogue Trader", 0.2, 0.1}, {"Originium Ingot", 0.8, 0.05}, {"Purchase", 0.8, 0.85}}, 0.8, 0.85);
        yes("a refresh for ingots", {{"Spend 4 Originium Ingot(s) to refresh shop items?", 0.5, 0.4}, {"Confirm", 0.7, 0.75}}, 0.7, 0.75);
        yes("Purchase at the Sun Valley Vendor", {{"Sun Valley Vendor", 0.2, 0.1}, {"Crude Gold: 12", 0.8, 0.05}, {"Purchase", 0.8, 0.85}}, 0.8, 0.85);
        yes("the end of a visit to a zone", {{"Leave Current Zone", 0.5, 0.35}, {"Confirm", 0.75, 0.75}}, 0.75, 0.75);
        yes("the way out of a question", {{"Spend 1 Originite Prime to recover 135 Sanity?", 0.5, 0.4}, {"Cancel", 0.25, 0.75}}, 0.25, 0.75);
        yes("a recruitment in a run", {{"Initial Recruitment", 0.2, 0.1}, {"Recruit", 0.8, 0.9}}, 0.8, 0.9);

        //  With the rules on, a shop that is none of a mode's own stays closed.
        if (!refused({{"Intelligence Certificate", 0.8, 0.05}, {"Purchase", 0.8, 0.85}}, 0.8, 0.85, all)){
            failures += "not refused: a purchase in the shop of an event\n";
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


}   //  namespace


const PhonePreset& ai_preset(){
    static const PhonePreset preset = make_preset();
    return preset;
}


//  ---- A run past its first two floors

const char* const TWO_FLOORS_GOAL =
    "Get the run of Sarkaz's Furnaceside Fables that is on the screen past its first two floors, Furnace Origin and Wrought "
    "Ironroots. The goal is reached as soon as the map of floor 3, Ashforged Ruins, is there (the name of the floor is in the "
    "middle at the top); the program ends the session then. Nothing after that counts, so save nothing for later: spend the "
    "Originium Ingots and the Hope, and take the safest way over the map.\n"
    "If the run is still at its start, finish that: choose the reward, the recruitment set and the operators that help most to "
    "survive. On the page of the theme touch Continue, and never Abandon.\n"
    "When the run is lost, touch through its results until the page of the theme is back, and call done with reached false. Do not begin "
    "another run: the program does that.";

std::unique_ptr<ClaudePlays::Game> make_two_floors_game(Logger& logger, PhoneGame::Host& phone){
    const std::vector<PlayTopic>& topics = ai_preset().topics;
    const auto topic = std::find_if(topics.begin(), topics.end(), [](const PlayTopic& one){
        return std::string(one.slug) == "integrated-strategies";
    });
    return make_phone_play_game(logger, phone, ai_preset(), topic == topics.end() ? nullptr : &*topic, PhoneRules::all(false));
}

TwoFloorsHost::TwoFloorsHost(PhoneGame::Host& phone, CancellableScope& scope)
    : m_phone(phone)
    , m_scope(scope)
{}
void TwoFloorsHost::log(const std::string& text, Color color){
    m_phone.log(QString::fromStdString(text), color);
}
void TwoFloorsHost::show(const std::string&, Color){}
void TwoFloorsHost::count(uint64_t, const ClaudePlays::PlayUsage&){}

TwoFloorsHost::Run TwoFloorsHost::look(){
    const auto now = [&]{
        const PhoneGame::Screen screen = m_phone.look();
        const std::optional<StrategyTheme> theme = strategy_theme(m_phone, screen);
        if (theme && !theme->under_way){
            return Run::OVER;
        }
        const int floor = theme ? theme->floor.value_or(0) : strategy_floor(screen).value_or(0);
        return floor > 2 ? Run::PASSED : Run::UNDER_WAY;
    };
    //  (Only what two looks agree on ends anything.)
    const Run first = now();
    if (first == Run::UNDER_WAY){
        return first;
    }
    m_phone.wait(1000);
    return now() == first ? first : Run::UNDER_WAY;
}

std::string TwoFloorsHost::before_done(bool, uint64_t){
    if (look() != Run::UNDER_WAY || ++m_sent_back > 3){
        return std::string();
    }
    return
        "The program sees neither the map of floor 3 (Ashforged Ruins) nor the page of the theme without a run. If the run goes on, play "
        "on. If it is over, touch through its results until the page of the theme is back. Then call done again.";
}

std::string TwoFloorsHost::after_action(uint64_t actions, bool& reached){
    //  (A look takes a second or more on a phone: not after every action.)
    if (actions % 4 != 0){
        return std::string();
    }
    const Run run = look();
    reached = run == Run::PASSED;
    return run == Run::PASSED ? "The run is on floor 3." : run == Run::OVER ? "The run is over before floor 3." : std::string();
}


void add_tests_ArknightsAI(UnitTestDatabase& database){
    database.add<Test_ArknightsAI>();
}


}
}
}
