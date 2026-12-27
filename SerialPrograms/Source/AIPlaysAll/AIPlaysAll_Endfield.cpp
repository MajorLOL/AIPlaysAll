/*  AIPlaysAll Arknights: Endfield (the phone, over USB)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the AI is told about the game comes from public guides (December 2026),
 *  not from the game itself: it is told to go by what it sees.
 *
 */

#include <QImage>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "ClaudePlays/ClaudePlays_GameCard.h"
#include "AIPlaysAll_PhoneGame.h"
#include "AIPlaysAll_Endfield.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Endfield{

using namespace Android;


namespace{


const char* const LIST_NAME = "Arknights: Endfield";
//  The app in the Play Store (Gryphline's, the version outside China).
const char* const PACKAGE = "com.gryphline.endfield.gp";


const char* const SETUP =
    "<b>Experimental:</b> new, and not tried on a phone yet. Stay with it, and tell us how it goes.<br>"
    "<b>A program that plays for you is most likely against the rules of Arknights: Endfield</b> and can get the account "
    "suspended: use a spare account, at your own risk. This is for the game on a phone only: on a PC it comes with an "
    "anti-cheat (Anti-Cheat Expert), and AIPlaysAll stays away from that.<br>"
    "<b>What it does:</b> an AI does what you choose below. It gets pictures of the phone's screen, and touches and "
    "swipes it. It thinks for seconds before each touch: menus go well, walking goes slowly, and fighting goes badly.<br>"
    "<b>It never spends</b> Origeometry, Oroberyl, Arsenal Tickets or money, and does no headhunting: the AI is told so, and the "
    "program reads each window first and refuses a touch that would. That cannot be turned off.<br>"
    "<b>Who pays:</b> with \"The program's AI\", the AI of the panel \"AI Assistant\": its service bills you for each "
    "request. Without a key: let another AI program of your own play (see \"Who plays\").<br>"
    "<b>What it needs:</b> an Android phone on this computer's USB (the setup, console \"Android phone\") with Arknights: "
    "Endfield in English, signed in. The program starts the game.";


const char* const GAME =
    "Arknights: Endfield is an action game in a 3D world with a factory to build (the AIC), held on its side.\n"
    "What follows comes from guides of players, not from this phone: where the screen shows other words, go by the screen. "
    "The game has to be in English: if its texts are in another language, say so and stop.\n"
    "- Do things in menus wherever that is possible: you think for seconds between two touches. The button of the main menu "
    "is in a corner of the screen while you walk; BACK closes a page. Windows of rewards go away with a touch beside them.\n"
    "- Walking: a swipe on the stick at the lower left, from its middle in the direction (1000 to 3000 ms: you walk as long as "
    "the swipe lasts). Turn the view with a swipe on the right half of the screen. For a long way use the world map: "
    "touch a TP point that is open, and teleport.\n"
    "- Stay away from enemies: a fight does not wait for you. Do not begin a story mission or a boss, unless the goal says so.\n"
    "- Sanity is spent on the stages of the Protocol Space. When it is used up, stop; do not refill it.\n"
    "- Do not dismantle or throw away gear, weapons or materials, do not change the factory, and do not buy anything: not "
    "in the Acquisition Center (the shop) either.";


const char* const DAILY =
    "The daily tasks, until the activity points of the day are 100. The day begins at 4:00 of the server.\n"
    "- Where: main menu, Operational Manual (some write Operation Manual), its page of the day. It lists the tasks with their "
    "points, and rewards at 20, 40, 60, 80 and 100 points. More than 100 brings nothing.\n"
    "- The points, as players give them (the list on the screen is right, this one can be old): signing in 20, comes by "
    "itself; one daily quest 80; assembling a piece of gear 40; a gift to an operator 40; one level for an operator 20; one level "
    "for a weapon 20; crafting something 20; gathering 5 things 20; defeating 20 enemies 20; 60 and 120 Sanity used, 10 each.\n"
    "- First read the list, take what is done already, and count. Then do what menus alone can do, in the cheapest way: one "
    "level for an operator of a low level, one level for a weapon that is in use and of a low level, one piece of gear from plenty of "
    "material, one cheap thing to craft. With signing in that is 100. A task often has a button that leads to its page.\n"
    "- Only if one of these cannot be done for lack of material: a gift to an operator you stand next to, or five things to gather "
    "near a TP point.\n"
    "- After each task go back to the manual to see whether it counted. At the end take the reward of each step, and stop "
    "when all five are taken. If three different tasks did not work, say what stood in the way and stop.";


const char* const COLLECT =
    "Collect what was made while the player was away, and trade it. Read a page before you touch it, and note what you did.\n"
    "- The factory: what it makes goes over belts into the depot of its region by itself. There is nothing to pick up there, "
    "so do not walk to it.\n"
    "- The outposts: main menu, Regional Development, Outpost Management. For each outpost: choose a good it asks "
    "for that the depot has plenty of, set the amount with the slider, then Trade. It gives Stock Bills and experience for the "
    "outpost. Sell at most half of what there is of a good, for the factory and the player need it too. When an outpost "
    "takes no more, go to the next one, and then to the next region.\n"
    "- The ship, OMV Dijiang, once the player has it: open the world map, touch the icon of the ship at the top right "
    "and go there. The Control Nexus on its bridge shows all cabins. In the Manufacturing Cabin and the Growth Chamber collect "
    "what is ready, and let them make the same again.\n"
    "- Leave Stock Redistribution and every shop alone, and deliveries of the Depot Node too: they need a long walk.\n"
    "- Stop when each outpost was traded with and the cabins are empty, or when a part is not open to the player yet: say "
    "which.";


const char* const OTHER =
    "The player wrote the goal; do that and nothing else. If it needs a fight or a long walk, say so before you begin, and "
    "try it only if the player asked for that. Say what you found when it cannot be done, and stop.";


PhoneLimits limits(){
    PhoneLimits ret;
    ret.never_spent = "Origeometry, Oroberyl, Arsenal Tickets and money";
    ret.currencies = {"Origeometry", "Oroberyl", "Arsenal Ticket"};
    ret.closed_pages = {
        "Google Play", "Headhunt x1", "Headhunt x10", "Chartered HH", "Headhunting Dossier", "Arsenal Issue", "Arsenal Exchange",
    };
    ret.closed_buttons = {"Headhunting", "Headhunt", "Acquisition Center", "Store", "Shop", "Top Up"};
    return ret;
}

PhonePreset make_preset(){
    PhonePreset preset;
    preset.identifier = "AIPlaysAll:EndfieldAIPlays";
    preset.list_name = LIST_NAME;
    preset.description =
        "An AI does the daily tasks, collects and trades what the factory and the outposts made, or plays toward a goal of "
        "your own.";
    preset.setup = SETUP;
    preset.game = LIST_NAME;
    preset.notes = GAME;
    preset.package = PACKAGE;
    preset.goal_example = "For example: Trade with the outposts of Valley IV only, and stop.";
    preset.about_example = "For example: The factory is not connected to the depot yet.";
    preset.topics = {
        {"daily-tasks", "The daily tasks, to 100 activity points", DAILY,
            "Bring the activity points of today to 100 and take the rewards. Stop when they are taken."},
        {"collect", "Collect and trade what the factory and the outposts made", COLLECT,
            "Trade with every outpost that is open, collect what the cabins of the ship made, and stop."},
        {"other", "Something else (write the goal)", OTHER, ""},
    };
    preset.limits = limits();
    preset.large_pictures = true;
    preset.max_actions = 300;
    preset.max_cost = 1.00;
    return preset;
}


class Test_Endfield : public UnitTest{
public:
    Test_Endfield()
        : UnitTest("AIPlaysAll::Endfield - AI Plays: what is never spent, and what may be")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures = phone_preset_failures(ai_preset());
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
            return !phone_touch_refusal(screen, screen.at(x, y), *ai_preset().limits, rules).empty();
        };
        const auto no = [&](const char* what, const std::vector<Text>& texts, double x, double y){
            if (!refused(texts, x, y, PhoneRules::none())){
                failures += std::string("not refused: ") + what + "\n";
            }
        };
        const auto yes = [&](const char* what, const std::vector<Text>& texts, double x, double y){
            if (refused(texts, x, y, PhoneRules::all(false))){
                failures += std::string("refused: ") + what + "\n";
            }
        };
        //  (The words of the windows are made up: only the names of the currencies are known.)
        no("Origeometry for Sanity", {{"Use 1 Origeometry to restore 40 Sanity?", 0.5, 0.4}}, 0.7, 0.75);
        no("Origeometry for Oroberyl", {{"Exchange 1 Origeometry for", 0.5, 0.38}, {"75 Oroberyl?", 0.5, 0.44}, {"Confirm", 0.7, 0.75}}, 0.7, 0.75);
        no("Confirm where Oroberyl is named", {{"500 Oroberyl", 0.5, 0.4}, {"Confirm", 0.7, 0.75}}, 0.7, 0.75);
        no("the page of headhunting", {{"Chartered HH", 0.2, 0.1}, {"x10", 0.8, 0.9}}, 0.8, 0.9);
        no("the button of headhunting", {{"Headhunting", 0.8, 0.5}, {"Operators", 0.2, 0.5}}, 0.8, 0.5);
        no("the shop", {{"Acquisition Center", 0.2, 0.9}, {"Operators", 0.2, 0.5}}, 0.2, 0.9);
        no("weapons for Arsenal Tickets", {{"Purchase with 1980 Arsenal Tickets", 0.5, 0.4}}, 0.7, 0.75);
        no("a price", {{"US$ 9.99", 0.5, 0.6}}, 0.5, 0.6);
        yes("the manual", {{"Headhunting", 0.8, 0.5}, {"Acquisition Center", 0.2, 0.9}, {"Operational Manual", 0.8, 0.1}}, 0.8, 0.1);
        yes("Trade at an outpost", {{"Outpost Management", 0.2, 0.05}, {"Stock Bill", 0.8, 0.05}, {"Trade", 0.8, 0.9}}, 0.8, 0.9);
        yes("a level for a weapon", {{"T-Creds", 0.8, 0.05}, {"Level Up", 0.8, 0.9}}, 0.8, 0.9);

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


EndfieldList::EndfieldList()
    : PanelListDescriptor(LIST_NAME)
{
    m_icon = QImage_to_ImageRGB32(ClaudePlays::make_game_card(LIST_NAME, qRgb(0x3a, 0x3c, 0x30)));
}

std::vector<PanelEntry> EndfieldList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- Arknights: Endfield (experimental) ----");
    ret.emplace_back(make_phone_play(ai_preset()));
    return ret;
}


void add_tests_Endfield(UnitTestDatabase& database){
    database.add<Test_Endfield>();
}


}
}
}
