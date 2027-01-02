/*  Pokemon FRLG AI Plays
 *
 *  AIPlaysAll's own program (experimental: not tested on a console yet,
 *  and not against the real Claude API).
 *
 *  The user writes down a goal. Claude gets it with a list of tools, calls
 *  them one at a time, and this program runs each call on the console:
 *
 *  -   "look" sends a picture of the game. Nothing else does unless asked
 *      to: every tool returns what the program reads from the screen by
 *      itself (a text box and its text, a YES/NO question, a battle, the
 *      start menu), which costs a few tokens instead of a picture's.
 *
 *  -   "press" presses buttons. "walk", "battle", "advance_text",
 *      "close_menus", "heal_at_nurse" and "save_game" are routines of the
 *      AutoStory (PokemonFRLG_AutoStoryTools.h): a whole battle or scene
 *      for one call, without a token in between.
 *
 *  -   "use_hm", "teach_hm", "fly_to", "elevator" and "push_boulder"
 *      (PokemonFRLG_ClaudeRoutines.h) do the same for the HM moves and the
 *      elevators.
 *
 *  The session itself is the one of every game's AI Plays
 *  (AIPlaysAll/ClaudePlays/ClaudePlays_Engine.h): the conversation with
 *  the key of the panel "Claude", Claude's notes, the limits. When the
 *  conversation gets long it is started over with the notes and the last
 *  actions, so that a long session does not send its whole past with every
 *  request.
 *
 *  A routine of the AutoStory that does not understand the screen (it
 *  throws an OperationFailedException) does not stop the program: Claude
 *  is told, and decides what to do.
 *
 */

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/MgbaLink/NintendoSwitch_MgbaLink_ProController.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "AIPlaysAll/Assistant/Assistant_Play.h"
#include "AIPlaysAll/AIPlaysAll_FrlgMemory.h"
#include "AIPlaysAll/AIPlaysAll_TwitchStream.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Ending.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_KeyboardTakeover.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Rounds.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Tries.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_StartMenuDetector.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBattle.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMemory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySceneText.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTools.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWords.h"
#include "PokemonFRLG_AiTrials.h"
#include "PokemonFRLG_ClaudeAdvice.h"
#include "PokemonFRLG_ClaudeBattle.h"
#include "PokemonFRLG_ClaudeChallenge.h"
#include "PokemonFRLG_ClaudeRoutines.h"
#include "PokemonFRLG_ClaudeRules.h"
#include "PokemonFRLG_ClaudePlays.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace std::chrono_literals;

using AIPlaysAll::Assistant::PlayCall;
using AIPlaysAll::Assistant::PlayResult;
using AIPlaysAll::Assistant::PlaySession;
using AIPlaysAll::Assistant::PlayTool;
using AIPlaysAll::Assistant::PlayUsage;

//  The session that every game's AI Plays has: the class of this
//  program has the name of its namespace.
namespace Plays = AIPlaysAll::ClaudePlays;
using Plays::money;
using Plays::one_line;
using Plays::trimmed;


ClaudePlays_Descriptor::ClaudePlays_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:ClaudePlays",
        Pokemon::STRING_POKEMON + " FRLG", "AI Plays",
        "",
        "An AI plays toward a goal you write down: it looks at the screen and "
        "presses the buttons, and leaves battles, text and walking to the routines of the Auto Story.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        {
            //  Multi-line OCR (the text of the game).
            "PaddleOCRDetection",
        }
    )
{}

struct ClaudePlays_Descriptor::Stats : public StatsTracker{
    Stats()
        : actions(m_stats["Actions"])
        , battles(m_stats["Battles"])
        , requests(m_stats["Requests to the AI"])
        , tokens(m_stats["Tokens"])
    {
        m_display_order.emplace_back("Actions");
        m_display_order.emplace_back("Battles", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Requests to the AI");
        m_display_order.emplace_back("Tokens");
        //  What it was called before, in the statistics that are saved.
        m_aliases["Requests to Claude"] = "Requests to the AI";
    }

    std::atomic<uint64_t>& actions;
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& requests;
    std::atomic<uint64_t>& tokens;
};

std::unique_ptr<StatsTracker> ClaudePlays_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


namespace{

//  The game draws 240 x 160 pixels, which the console enlarges.
const int GAME_WIDTH = 240;
const int GAME_HEIGHT = 160;

//  The text of the battle text box, as the AutoStory's battles read it.
const ImageFloatBox BATTLE_TEXT_BOX(0.045, 0.770, 0.890, 0.170);
//  Where the screen is looked at for "black", as the game's other
//  programs do.
const ImageFloatBox BLACK_SCREEN_BOX(0.231692, 0.0616538, 0.551385, 0.9045);

//  What the program finds on the screen by itself.
struct ScreenRead{
    std::string text;
    //  A text box, a menu or a battle is in the way of walking.
    bool busy = false;
    //  What a text box or a question says (lower case, as it is read).
    std::string said;
    //  A YES/NO question is open.
    bool question = false;

    //  The game asks whether to save ("Would you like to save the game?",
    //  "There is already a saved file. Is it okay to overwrite it?").
    bool asks_to_save() const{
        return said.find("save") != std::string::npos;
    }
};

ScreenRead read_screen(StoryRuntime& rt){
    rt.context.wait_for_all_requests();
    ScreenRead read;
    VideoSnapshot snapshot = rt.console.video().snapshot();
    if (!snapshot){
        read.text = "No video comes in from the capture card.";
        return read;
    }
    const ImageViewRGB32& frame = *snapshot.frame;
    BattleMenuDetector battle_menu(COLOR_RED);
    BattleDialogDetector battle_box(COLOR_RED);
    SelectionDialogDetector question(COLOR_RED);
    WhiteDialogDetector text_box(COLOR_RED);
    AdvanceWhiteDialogDetector more_text(COLOR_RED);
    StartMenuDetector start_menu(COLOR_RED);
    BlackScreenDetector black(COLOR_RED, GameSettings::instance().GAME_BOX.inner_to_outer(BLACK_SCREEN_BOX));
    //  (The white box first: the edge of it can look like that of a battle's.)
    const bool white_box = question.detect(frame) || text_box.detect(frame);
    if (battle_menu.detect(frame)){
        read.busy = true;
        read.text = "A battle: its menu (FIGHT, BAG, POKeMON, RUN) is open.";
    }else if (!white_box && battle_box.detect(frame)){
        read.busy = true;
        read.text = "A battle: its text box says \"" +
            one_line(read_story_text(rt.console, BATTLE_TEXT_BOX, true), 200) + "\".";
    }else if (white_box){
        //  A page that is still being printed is half a sentence, and its
        //  question is not there yet.
        const StoryPage page = story_wait_for_page(rt, 2500ms, false);
        snapshot = rt.console.video().snapshot();
        read.busy = true;
        read.question = page == StoryPage::QUESTION;
        read.said = story_read_page(rt);
        if (read.question){
            read.text = "A YES/NO question: \"" + one_line(read.said, 200) + "\".";
        }else{
            read.text = "A text box: \"" + one_line(read.said, 200) + "\"" + (
                page == StoryPage::PRINTING ? " (still being printed)."
                : snapshot && more_text.detect(snapshot) ? " (more text follows)."
                : "."
            );
        }
    }else if (start_menu.detect(frame)){
        read.busy = true;
        read.text = "The start menu is open.";
    }else if (black.detect(frame)){
        read.text = "The screen is black (a fade, or a scene loading).";
    }else{
        read.text = "No text box, menu or battle found: the overworld, or a screen the program does not know.";
    }
    return read;
}

//  The game runs in the emulator mGBA, not on a Switch.
ProController_MgbaLink* mgba_of(StoryRuntime& rt){
    return dynamic_cast<ProController_MgbaLink*>(&rt.context.controller());
}

//  AIPlaysAll: on mGBA, what the game's own memory says (the team, the
//  other side of a battle, badges, Pokedex, money: AIPlaysAll_FrlgMemory.h).
//  Nothing on a Switch, or when mGBA's bridge.lua cannot read (older than 0.2).
std::optional<AIPlaysAll::FrlgMemory::Snapshot> memory_snapshot(StoryRuntime& rt){
    ProController_MgbaLink* mgba = mgba_of(rt);
    if (mgba == nullptr){
        return std::nullopt;
    }
    //  Where the party was found last time: tried first.
    static std::atomic<uint32_t> last_party{0};
    static std::atomic<bool> warned{false};
    try{
        const uint32_t known = last_party.load();
        AIPlaysAll::FrlgMemory::Snapshot snapshot = AIPlaysAll::FrlgMemory::read_snapshot(
            [mgba](uint32_t address, size_t bytes){
                return mgba->read_memory(address, bytes);
            },
            known != 0 ? std::optional<uint32_t>(known) : std::nullopt
        );
        if (snapshot.party_address){
            last_party.store(*snapshot.party_address);
        }
        return snapshot;
    }catch (ConnectionException& e){
        if (!warned.exchange(true)){
            rt.console.log(
                "AI Plays: the game's memory could not be read on mGBA (load bridge.lua 0.2 or later): " + e.message(),
                COLOR_ORANGE
            );
        }
        return std::nullopt;
    }
}
//  How it stands, for the challenge rules (PokemonFRLG_ClaudeChallenge.h).
//  Nothing on a Switch.
ChallengeSight challenge_sight(StoryRuntime& rt){
    ProController_MgbaLink* const mgba = mgba_of(rt);
    if (mgba == nullptr){
        return ChallengeSight();
    }
    rt.context.wait_for_all_requests();
    //  (Twice: a rule does not hang on one answer that was lost.)
    for (int attempt = 0; attempt < 2; attempt++){
        try{
            if (const std::optional<AIPlaysAll::FrlgMemory::Snapshot> snapshot = memory_snapshot(rt)){
                return read_challenge(
                    [mgba](uint32_t address, size_t bytes){
                        return mgba->read_memory(address, bytes);
                    },
                    *snapshot
                );
            }
        }catch (ConnectionException&){
            //  Again.
        }
    }
    return ChallengeSight();
}

//  "choosing": the menu of a battle is open; then the best moves of this turn
//  follow (PokemonFRLG_ClaudeBattle.h), without what the challenge forbids.
std::string game_memory(StoryRuntime& rt, bool in_battle, bool choosing, const ClaudeChallenge* challenge){
    const std::optional<AIPlaysAll::FrlgMemory::Snapshot> snapshot = memory_snapshot(rt);
    if (!snapshot){
        return std::string();
    }
    std::string text = AIPlaysAll::FrlgMemory::describe(*snapshot, in_battle);
    if (choosing){
        try{
            const std::string advice = battle_advice(
                [mgba = mgba_of(rt)](uint32_t address, size_t bytes){
                    return mgba->read_memory(address, bytes);
                },
                *snapshot,
                challenge != nullptr ? challenge->battle_limits(challenge_sight(rt)) : BattleLimits()
            );
            text += (text.empty() || advice.empty() ? "" : "\n") + advice;
        }catch (ConnectionException&){
            //  Then without it.
        }
    }
    return text;
}

//  How the party is, for the advice to heal (PokemonFRLG_ClaudeAdvice.h).
PartyHealth party_health(StoryRuntime& rt){
    PartyHealth party;
    party.fighter_hp = rt.memory.player_hp;
    party.lead_fainted = rt.lead_fainted;
    (void)low_on_damage_pp(rt.memory, &party.pp_left, &party.pp_total);
    if (const std::optional<AIPlaysAll::FrlgMemory::Snapshot> snapshot = memory_snapshot(rt)){
        for (const AIPlaysAll::FrlgMemory::PartyMon& mon : snapshot->team){
            if (!mon.is_egg() && mon.max_hp > 0){
                party.team_hp.push_back((double)mon.hp / mon.max_hp);
            }
        }
    }
    return party;
}

//  What a result says about the screen, with the game's memory on mGBA.
std::string screen_words(StoryRuntime& rt, const ScreenRead& screen, const ClaudeChallenge* challenge){
    const std::string memory = game_memory(
        rt, screen.text.rfind("A battle", 0) == 0, screen.text.rfind("A battle: its menu", 0) == 0, challenge
    );
    return memory.empty() ? screen.text : screen.text + " " + memory;
}

//  All the text on the game screen, for the rules of what Claude may not
//  do (PokemonFRLG_ClaudeRules.h): the dark text of the menus and text
//  boxes on the whole screen, and the white text of the lower part (the
//  bag's description of an item, the battle's text box).
const ImageFloatBox WHOLE_GAME(0.0, 0.0, 1.0, 1.0);
const ImageFloatBox LOWER_PART(0.0, 0.6, 1.0, 0.4);

std::string read_for_rules(StoryRuntime& rt, Language language){
    rt.context.wait_for_all_requests();
    return read_story_text(rt.console, WHOLE_GAME, false, language) + " " +
        read_story_text(rt.console, LOWER_PART, true, language);
}

//  The game's language ("Game language": Automatic), from the words of its
//  start menu (language_from_start_menu()). First what is on the screen
//  now (two of the menu's words: it may be another screen); otherwise one
//  press of START, read, and B to close it again. The menu does not open
//  in a battle or a text: then nothing more is pressed. None: not found.
Language find_game_language(StoryRuntime& rt){
    ConsoleHandle& console = rt.console;
    ProControllerContext& context = rt.context;
    context.wait_for_all_requests();
    Language found = language_from_start_menu(read_story_text(console, WHOLE_GAME, false, Language::English), "", 2);
    if (found != Language::None){
        return found;
    }
    StartMenuWatcher start_menu(COLOR_RED);
    const int ret = run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& context){
            pbf_press_button(context, BUTTON_PLUS, 200ms, 1800ms);
        },
        {start_menu}
    );
    if (ret < 0){
        console.log("Game language: the start menu did not open (a battle or a text?).", COLOR_ORANGE);
        return Language::None;
    }
    pbf_wait(context, 300ms);
    context.wait_for_all_requests();
    //  Not Japanese: that needs the Japanese OCR model (85 MB), so a
    //  Japanese game is chosen by hand.
    found = language_from_start_menu(read_story_text(console, WHOLE_GAME, false, Language::English), "", 1);
    pbf_press_button(context, BUTTON_B, 200ms, 800ms);
    context.wait_for_all_requests();
    return found;
}

//  The game's own picture (without the borders around it), as it goes to
//  Claude. Empty without video.
std::string take_picture(StoryRuntime& rt, int enlarge){
    rt.context.wait_for_all_requests();
    VideoSnapshot snapshot = rt.console.video().snapshot();
    if (!snapshot){
        return std::string();
    }
    const ImageViewRGB32& frame = *snapshot.frame;
    const ImageFloatBox game_box = GameSettings::instance().GAME_BOX;
    const ImageViewRGB32 game = extract_box_reference(frame, game_box);
    return AIPlaysAll::Assistant::play_picture(game, GAME_WIDTH, GAME_HEIGHT, enlarge);
}


const char* const LOOK_PARAMETER =
    R"("look":{"type":"boolean","description":"true: a picture of the screen comes back with the result."})";

//  ["CUT","SURF"], for the parameters of a tool. (The names are the program's
//  own: nothing in them needs an escape.)
std::string json_names(const std::vector<std::string>& names){
    std::string list;
    for (const std::string& name : names){
        list += (list.empty() ? "\"" : ",\"") + name + "\"";
    }
    return "[" + list + "]";
}

//  The tools of the game, without the session's own.
std::vector<PlayTool> game_tools(bool allow_save){
    std::vector<PlayTool> tools;
    tools.push_back(PlayTool{
        "look",
        "A picture of the game's screen as it is now, with what the program itself reads from it. A picture "
        "costs far more tokens than the text every tool returns: use it when that text is not enough.",
        R"({"type":"object","properties":{}})",
        true
    });
    tools.push_back(PlayTool{
        "press",
        "Presses buttons one after the other: A, B, START, SELECT, L, R, UP, DOWN, LEFT, RIGHT. For menus, "
        "choices, talking (A) and anything no other tool does. In the overworld a direction turns the player "
        "that way, or takes one step if the player faces that way already: use walk for more.",
        std::string(R"({"type":"object","properties":{"buttons":{"type":"array","items":{"type":"string",)") +
        R"("enum":["A","B","START","SELECT","L","R","UP","DOWN","LEFT","RIGHT"]},)" +
        R"("description":"1 to 20 buttons, pressed in this order."},)" +
        R"("hold_ms":{"type":"integer","description":"How long each is held: 60 to 3000. Leave out for a normal press."},)" +
        LOOK_PARAMETER + R"(},"required":["buttons"]})"
    });
    tools.push_back(PlayTool{
        "walk",
        "Walks the player in the overworld, up to 20 steps one way, each step checked on the video. Stops "
        "early when something is in the way. A wild or trainer battle that starts on the way is fought to its "
        "end by the program, and the result says how it went.",
        std::string(R"({"type":"object","properties":{"direction":{"type":"string",)") +
        R"("enum":["up","down","left","right"]},"steps":{"type":"integer","description":"1 to 20."},)" +
        R"("surfing":{"type":"boolean","description":"Whether the player surfs on water. Known after use_hm: )" +
        R"(only needed when the player was on the water before."},)" +
        LOOK_PARAMETER + R"(},"required":["direction","steps"]})"
    });
    tools.push_back(PlayTool{
        "battle",
        "Fights the battle that is on the screen, or that starts right now, to its end without a token: each "
        "turn the move that does the most damage, new moves learned when they are better, the next Pokemon "
        "sent in when one faints. Returns how it ended.",
        std::string(R"({"type":"object","properties":{"kind":{"type":"string","enum":["wild","trainer"]},)") +
        R"("run":{"type":"boolean","description":"true: run from a wild battle instead of fighting it."},)" +
        LOOK_PARAMETER + R"(},"required":["kind"]})"
    });
    tools.push_back(PlayTool{
        "advance_text",
        "Gets through text and scenes until the player can move again, pressing B for each box, and returns "
        "all that was said. A YES/NO question on the way gets \"answer\" (a nickname is always declined). If a "
        "battle starts instead, it says so: call battle then.",
        std::string(R"({"type":"object","properties":{"answer":{"type":"string","enum":["yes","no"],)") +
        R"("description":"For YES/NO questions. \"no\" if left out."},)" +
        R"("max_seconds":{"type":"integer","description":"Give up after this long: 5 to 300, 120 if left out."},)" +
        LOOK_PARAMETER + "}}"
    });
    tools.push_back(PlayTool{
        "close_menus",
        "Closes menus and text boxes with B until the player stands free in the overworld.",
        std::string(R"({"type":"object","properties":{)") + LOOK_PARAMETER + "}}"
    });
    tools.push_back(PlayTool{
        "heal_at_nurse",
        "In a Pokemon Center, with the player anywhere straight below the nurse (as right after coming in "
        "through the door): walks up to her counter, has the party healed and gets through her text.",
        std::string(R"({"type":"object","properties":{)") + LOOK_PARAMETER + "}}"
    });
    tools.push_back(PlayTool{
        "use_hm",
        "Uses an HM move on what is in the way right next to the player: CUT on a small tree, SURF on water "
        "from the shore, STRENGTH on a boulder (then push_boulder), ROCK SMASH on a cracked rock (a wild "
        "Pokemon that comes out is fought), WATERFALL while surfing right below it. Faces it, presses A, reads "
        "the question and says YES. FLASH lights up a dark cave, without a direction. The program finds who "
        "knows the move.",
        std::string(R"({"type":"object","properties":{"move":{"type":"string","enum":)") +
        json_names(claude_field_moves()) + R"(},"direction":{"type":"string","enum":["up","down","left","right"],)" +
        R"("description":"Where it is, seen from the player."},)" +
        LOOK_PARAMETER + R"(},"required":["move"]})"
    });
    tools.push_back(PlayTool{
        "teach_hm",
        "Teaches an HM from the TM CASE to a Pokemon of the party. One with room for a move learns it. Of one "
        "that knows four the moves are told, and nothing is taught until you call again with \"forget\". Says "
        "so when the Pokemon cannot learn it or knows it already. An HM is not used up, and its move cannot be "
        "forgotten again.",
        std::string(R"({"type":"object","properties":{"move":{"type":"string","enum":)") +
        json_names(claude_hm_moves()) + R"(},"slot":{"type":"integer","description":"Its place in the party: 1 to 6."},)" +
        R"("forget":{"type":"string","description":"The move to replace: its name, or its place, 1 to 4. Only with the goal's leave."},)" +
        LOOK_PARAMETER + R"(},"required":["move","slot"]})"
    });
    tools.push_back(PlayTool{
        "fly_to",
        "Flies to a place of Kanto the player has been to, from outdoors. Lands in front of its Pokemon "
        "Center. The program finds who knows FLY.",
        std::string(R"({"type":"object","properties":{"place":{"type":"string","enum":)") +
        json_names(claude_fly_places()) + R"(},)" + LOOK_PARAMETER + R"(},"required":["place"]})"
    });
    tools.push_back(PlayTool{
        "elevator",
        "In an elevator, wherever the player stands in it: walks to the panel, picks the floor, waits for the "
        "ride and walks out. Silph Co. (1F to 11F), the Rocket Hideout (B1F, B2F, B4F, with the LIFT KEY), the "
        "Celadon Department Store (1F to 5F), the Trainer Tower (down to B1F).",
        std::string(R"({"type":"object","properties":{"floor":{"type":"string","description":)") +
        R"("Such as 5F or B2F."},)" + LOOK_PARAMETER + R"(},"required":["floor"]})"
    });
    tools.push_back(PlayTool{
        "push_boulder",
        "Pushes the boulder right next to the player, tile by tile, and walks after it. Uses STRENGTH first "
        "where it is not on yet. Stops when the boulder does not go any further. Boulders cannot be pulled: "
        "work out the way on a picture first. One that falls into a hole is gone, and it stops there. Leaving the "
        "map puts them back.",
        std::string(R"({"type":"object","properties":{"direction":{"type":"string",)") +
        R"("enum":["up","down","left","right"]},"tiles":{"type":"integer","description":"1 to 10."},)" +
        LOOK_PARAMETER + R"(},"required":["direction","tiles"]})"
    });
    if (allow_save){
        tools.push_back(PlayTool{
            "save_game",
            "Saves the game from the overworld through the start menu. Only when the goal asks for it, or "
            "before something that could go wrong.",
            std::string(R"({"type":"object","properties":{"has_pokedex":{"type":"boolean",)") +
            R"("description":"false if the start menu has no POKeDEX entry yet. true if left out."},)" +
            LOOK_PARAMETER + "}}"
        });
    }
    tools.push_back(PlayTool{
        "wait",
        "Waits without pressing anything: an animation, a scene that plays by itself.",
        std::string(R"({"type":"object","properties":{"ms":{"type":"integer","description":"100 to 10000."},)") +
        LOOK_PARAMETER + R"(},"required":["ms"]})"
    });
    return tools;
}

}   //  namespace


std::string frlg_game_knowledge(){
    //  MajorLOL, 16 December 2026: "make sure Claude knows everything about
    //  the game". A detour of the chat found a tree the program had cut,
    //  grown back, and Claude did not know what to do with it. These are
    //  the game's own ways (pret's pokefirered), for every action Claude
    //  may meet away from the program's path.
    return
        "How FireRed and LeafGreen work (facts of the game; trust them)\n"
        "- Moving: a door, a cave mouth or stairs going up: walk into it. Out of a building: walk down onto "
        "the mat at the bottom edge and on down. Stairs, a ladder or a hole: step onto it. A ledge can only be "
        "jumped down, never climbed: go around. A person or a sign: face it and press A. An item on the ground "
        "(a POKe BALL): face it and press A.\n"
        "- Wild Pokemon live in tall grass, caves and water. A trainer who sees you in a straight line walks up "
        "and battles; a trainer once beaten does not battle again by himself. From a wild battle you may run "
        "(battle with run true; it can fail, try again); from a trainer battle never. If every Pokemon of the "
        "party faints, the player wakes up in the last Pokemon Center visited (at home before the first one), "
        "with the party healed, and loses money: the highest level in the party times 8 without a badge, and "
        "times 16, 24, 36, 48, 60, 80, 100 and 120 with one to eight badges.\n"
        "- The VS SEEKER (a KEY ITEM, from a woman in the Pokemon Center of Vermilion City) gets beaten trainers "
        "to battle again, for levels and money: use it outdoors (not in a building, a cave or a forest) with "
        "beaten trainers on the screen. The ones that want to battle show a \"!!\" for a moment, and then keep "
        "raising a hand or hopping: talk to them. Each use needs 100 steps of walking first, to charge it.\n"
        "- Pokemon Center: the nurse stands behind the counter straight up from the door (heal_at_nurse "
        "heals there). Every town has one except Pallet Town; also Route 4 by Mt. Moon, Route 10 by Rock "
        "Tunnel, the Indigo Plateau, and each of the Sevii Islands. The PC by the counter holds the boxes, and "
        "the rooms upstairs are for links: not for you.\n"
        "- Things in the way, with a Pokemon that knows the move and the gym badge for it: a small tree (CUT), "
        "water from the shore (SURF), a big boulder (STRENGTH), a cracked rock (ROCK SMASH), a waterfall while "
        "surfing (WATERFALL). Stand right next to it and call use_hm. After STRENGTH each walk into a boulder "
        "pushes it one tile (push_boulder). Off the water: walk onto land. Without the move or the badge the "
        "game only says what it is: then that way is shut. The badges: Boulder FLASH, Cascade CUT, Thunder FLY, "
        "Rainbow STRENGTH, Soul SURF, Marsh ROCK SMASH, Volcano WATERFALL.\n"
        "- The HMs: CUT from the captain of the S.S. Anne (Vermilion City), FLASH from an aide of Prof. Oak on "
        "Route 2 (10 kinds of Pokemon caught), FLY in a house on Route 16 west of Celadon City, behind a tree "
        "(CUT), SURF in the Secret House of the Safari Zone (Fuchsia City), STRENGTH from its warden in Fuchsia City "
        "for the GOLD TEETH from the Safari Zone, ROCK SMASH at the Ember Spa north of One Island, WATERFALL in the "
        "Icefall Cave on Four Island. teach_hm teaches them; an HM move cannot be forgotten again (but by the "
        "Move Deleter in Fuchsia City), so give them to a Pokemon that does not fight for you.\n"
        "- What comes back: a tree cut, a rock smashed and a boulder pushed are back in place as soon as the "
        "player leaves that map (a door, a ladder, the edge to the next route); do it again when it is in the "
        "way. Items that were picked up do not come back.\n"
        "- FLY (outdoors only, to a town visited before: fly_to) lands in front of its Pokemon Center. FLASH "
        "lights up a dark cave such as Rock Tunnel (use_hm). From the party menu (START, POKeMON, the Pokemon, "
        "then the move at the top of its list): TELEPORT (to the last Pokemon Center), DIG (out of a cave to "
        "its entrance), SOFTBOILED, SWEET SCENT. FLY or TELEPORT is the fastest way to a Pokemon Center from "
        "outdoors; an ESCAPE ROPE (BAG) does what DIG does.\n"
        "- The start menu (START): POKeDEX, POKeMON, BAG, the player's name, SAVE, OPTION, EXIT; B closes it. "
        "The BAG has pockets (ITEMS, KEY ITEMS, POKe BALLS): LEFT and RIGHT change the pocket, A on an item "
        "gives USE and the rest. A POTION: BAG, ITEMS, the POTION, USE, the Pokemon. The BICYCLE (KEY ITEMS, "
        "outdoors) is faster, and Cycling Road (Routes 16 to 18) needs it. Fishing rods are KEY ITEMS: use one "
        "facing the water. In a battle the menu is FIGHT, BAG, POKeMON, RUN.\n"
        "- Text: A or B moves it on. A YES/NO question opens on YES: A takes it, B or DOWN then A says NO.\n"
        "- Special floors: on ice the player slides until something stops the player; spinning arrow tiles (Viridian "
        "Gym, the Rocket Hideout) carry the player to a stop tile; a current in the water (Seafoam Islands) pushes "
        "while surfing. Warp tiles (Silph Co., Saffron Gym) send the player to another tile; the statues of the "
        "Pokemon Mansion are switches that open and shut its gates. An elevator is a small room, black all "
        "around: walk in and call elevator; the Rocket Hideout's needs the LIFT KEY.\n"
        "- Kanto: Pallet Town, Route 1 north to Viridian City; Route 2 north through Viridian Forest to Pewter "
        "City; Route 3 east, Mt. Moon, Route 4 to Cerulean City. From Cerulean: north Route 24 (Nugget Bridge) "
        "and Route 25 to Bill's house; east Route 9, Route 10 and Rock Tunnel south to Lavender Town; south "
        "Route 5 to Saffron City and Route 6 to Vermilion City (the S.S. Anne, the ferry to the Sevii Islands, "
        "Diglett's Cave on Route 11 back to Route 2). Underground paths join Routes 5 and 6, and Routes 7 and 8. "
        "Saffron's gate guards let you in only after giving them a drink (TEA). Celadon City is west of "
        "Saffron (Route 7), Lavender east (Route 8). From Lavender south: Routes 12 to 15 to Fuchsia City (a "
        "sleeping Snorlax blocks Route 12 until the POKe FLUTE). From Celadon west: Cycling Road south to "
        "Fuchsia. From Fuchsia south over water: Routes 19 and 20, the Seafoam Islands, Cinnabar Island; north "
        "of Cinnabar over water Route 21 back to Pallet Town. West of Viridian: Route 22, the gate, Route 23, "
        "Victory Road, the Indigo Plateau. Gyms: Pewter Brock, Cerulean Misty, Vermilion Lt. Surge, Celadon "
        "Erika, Fuchsia Koga, Saffron Sabrina, Cinnabar Blaine, Viridian Giovanni.\n";
}

std::vector<PlayTool> claude_plays_tools(bool allow_save){
    std::vector<PlayTool> tools = game_tools(allow_save);
    for (PlayTool& tool : Plays::session_tools()){
        tools.push_back(std::move(tool));
    }
    return tools;
}

//  What use_hm, teach_hm, fly_to and push_boulder do, with the buttons: for a
//  language that they do not read.
const char* const HM_BY_HAND =
    "face what is in the way, press A and answer YES; walk into a boulder to push it (after STRENGTH); FLY and "
    "FLASH are at the top of the Pokemon's own list in the party menu (START); an HM is taught from the TM CASE, in "
    "the KEY ITEMS of the bag.";

std::string claude_plays_instructions(
    bool allow_save, bool external, const ClaudeRules& rules, Language language, bool emulator
){
    const bool english = language == Language::English || language == Language::None;
    const std::string language_name = english ? std::string("English") : language_data(language).name;
    std::string text =
        "You are the AI that plays Pokemon FireRed or LeafGreen (" + std::string("in ") + language_name +
        ") " + (emulator ? "in the emulator mGBA through " : "on a real Nintendo Switch through ") +
        std::string(external ? "the tools of the program " : "the program ") + PROGRAM_NAME + ". The program sees the "
        "game " + (emulator ? "in mGBA" : "through a capture card") + " and presses the buttons you ask for. " +
        (external
            ? "The user who runs it gave you the goal in this conversation and reads along in the program's log. "
              "Look before you act, and call done when the goal is reached or cannot be. A call can take minutes "
              "(a battle): wait for its result before you make the next one.\n"
            : "The user who started it gave you a goal and reads along in the program's log.\n") +
        "\n"
        "How to play\n"
        "- You act only through the tools. Each returns, after \"Screen:\", what the program itself reads from "
        "the screen afterwards: a text box and what it says, a YES/NO question, a battle, the start menu. That "
        "costs almost nothing. A picture costs many times more: ask for one (look, or \"look\": true with a "
        "tool) when the text is not enough. In the overworld only a picture shows where the player stands and "
        "what is around, and the program's reading can be wrong: when a result surprises you, look.\n"
        "- A confirms and talks to what the player faces, B cancels and moves text on, START opens the menu. "
        "The overworld is a grid of tiles with the player in the middle of the picture.\n"
        "- Let the program do by itself what it can, without a token: battle fights a whole battle, "
        "advance_text gets through text and scenes, walk takes several steps and fights what comes on the way, "
        "use_hm, teach_hm, fly_to, elevator and push_boulder do in one call what takes 20 presses and more, "
        "close_menus gets back to the overworld. Use press for everything else, several buttons in one call "
        "when you are sure of them.\n"
        + (english
            ? std::string()
            : "- The game is the " + language_name + " one. The program's own reading of the screen (after "
              "\"Screen:\") and its routines were made for the English game: what it reads may be wrong or "
              "missing, so look at a picture whenever a result is unclear. The menus and questions are in " +
              language_name + "; YES is the first choice of a question, NO the second.\n" +
              (story_language_supported(language) ? std::string() :
                "- use_hm, teach_hm, fly_to and push_boulder read the game, and only the English and the Spanish one. "
                "In this one do it yourself: " + std::string(HM_BY_HAND) + "\n"))
        + std::string(external
            ? ""
            : "- The program starts the conversation over now and then to save tokens. Only your notes and the "
              "last few actions come along (and what was tried in vain on the screen as it is then), so keep the "
              "notes up to date.\n") +
        "\n" + frlg_game_knowledge() + "\n"
        "Rules\n"
        "- Work toward the goal in steps you can check. Before each tool call, say in one short sentence what "
        "you are about to do and why.\n";
    text += allow_save
        ? "- Save the game only with save_game, and only when the goal asks for it or before something that "
          "could go wrong.\n"
        : "- Do not save the game: the user has not allowed it in this session.\n";
    text += rule_instructions(rules);
    text += "- Do not teach a move over another, unless the goal says so.\n";
    text += external
        ? "- When the goal is reached, or you see that it cannot be reached from here, call done: the program "
          "stops listening for calls then, and the user starts it again for another goal.\n"
        : "- When the goal is reached, or you see that it cannot be reached from here, call done.\n";
    return text;
}


namespace{


//  The context of Claude's actions, under the program's (or the detour's):
//  the user stops the action that runs by taking the controller with the
//  keyboard (ClaudePlays_Takeover.h), which cancels it. The AutoStory's
//  routines hold on to it (StoryRuntime::context), so it is made anew in
//  the same place afterwards: they go on with the new one.
class ActionLayer{
public:
    explicit ActionLayer(ProControllerContext& parent_context)
        : m_parent(parent_context)
    {
        m_context.emplace(m_parent, m_parent.controller());
    }
    ProControllerContext& context(){
        return *m_context;
    }
    ProControllerContext& parent(){
        return m_parent;
    }
    //  After it was cancelled: once nothing runs in it any more.
    void renew(){
        m_context.reset();
        m_context.emplace(m_parent, m_parent.controller());
    }

private:
    ProControllerContext& m_parent;
    std::optional<ProControllerContext> m_context;
};


//  What a session keeps while it runs.
struct Session{
    Session(SingleSwitchProgramEnvironment& p_env, ProControllerContext& p_context, StoryRuntime& p_rt)
        : env(p_env)
        , context(p_context)
        , rt(p_rt)
    {}

    SingleSwitchProgramEnvironment& env;
    ProControllerContext& context;
    StoryRuntime& rt;

    int enlarge = 2;
    bool allow_save = false;
    //  What Claude may not do, checked on the screen before a press.
    ClaudeRules rules;
    //  The rules of the player's challenge, or null: none.
    ClaudeChallenge* challenge = nullptr;
    //  The game's language: the screen is read in it for the rules.
    Language language = Language::English;
    bool overlay = true;
    //  An AI program of the user's own plays, through the program's server.
    bool external = false;
    //  The calls that ran, in order ("walk up 3", "press A, A"), for the way
    //  back after a chat's detour. Kept only when not null.
    std::vector<std::string>* trail = nullptr;
    //  What was tried and changed nothing.
    Plays::Tries tries;
    //  What works each time, and leads nowhere.
    Plays::Rounds rounds{{
        {"walk up", {"walk up", "UP"}}, {"walk down", {"walk down", "DOWN"}},
        {"walk left", {"walk left", "LEFT"}}, {"walk right", {"walk right", "RIGHT"}},
    }};
    //  Something new came of the action that runs: what was done before it was
    //  no round.
    bool news = false;
    //  The AI plays for a goal of the user's: it is told when to heal, and is
    //  asked to check that the goal is reached. Not in a detour or a rescue:
    //  those are short, and the AutoStory looks after its party and its place
    //  itself.
    bool users_goal = false;
    HealReminder heal;
    HeardTexts heard;
    //  Of a scene whose routine gave up: what was said until then.
    std::string heard_so_far;
    SessionRecord record;
    //  The whole party fainted in the action that runs (for the challenge on a
    //  Switch, where only the picture tells).
    bool lost = false;
    //  For the routines with HM moves (PokemonFRLG_ClaudeRoutines.h).
    ClaudeFieldState field;

    void show(const std::string& text, Color color = COLOR_WHITE) const{
        if (overlay){
            env.console.overlay().add_log(one_line(text, 110), color);
        }
    }
};

const char* const NO_SAVING =
    "The text on the screen asks about saving the game, and the user has not allowed saving in this session. "
    "Nothing was pressed. B says no (and moves a text on).";

//  A tool's own part of its result: what it did. An error if it could not
//  be done as asked.
struct Outcome{
    std::string text;
    bool is_error = false;
    //  Of walk: the steps that were made.
    int steps = 0;
    //  Of press: the buttons that were pressed, also of a call that was refused
    //  halfway.
    std::string pressed;
    //  Something came of it, also where the screen is as before afterwards: a
    //  battle that is over, a text that was read, a healed party, a saved game.
    bool worked = false;
    //  Of a routine: what it did, for the trail ("CUT up", "5F"). Also where it
    //  is an error, if something was done.
    std::string did;

    static Outcome error(std::string why){
        Outcome outcome;
        outcome.text = std::move(why);
        outcome.is_error = true;
        return outcome;
    }
};

//  A press on this screen that the rules above allow: why the player's challenge
//  does not, or nothing.
std::string challenge_refusal(Session& session, const std::string& screen, ClaudeChallenge::Press press){
    return session.challenge == nullptr
        ? std::string()
        : session.challenge->refusal(screen, press, challenge_sight(session.rt));
}
//  "What the AI may not do" on this screen. The PC's menu with STORE has RELEASE as
//  well: a challenge can need it.
ClaudeRules rules_here(const Session& session, const std::string& screen){
    ClaudeRules rules = session.rules;
    if (session.challenge != nullptr && session.challenge->may_store(screen)){
        rules.no_release = false;
    }
    return rules;
}

int64_t integer_between(const JsonObject& input, const char* name, int64_t fallback, int64_t low, int64_t high){
    return std::clamp(input.get_integer_default(name, fallback), low, high);
}

Outcome press_buttons(Session& session, const JsonObject& input){
    const JsonArray* buttons = input.get_array("buttons");
    if (buttons == nullptr || buttons->empty()){
        return Outcome::error("\"buttons\" has to be a list with at least one button.");
    }
    if (buttons->size() > 20){
        return Outcome::error("At most 20 buttons in one call.");
    }
    struct Press{
        bool dpad = false;
        Button button = BUTTON_A;
        DpadPosition direction = DPAD_NONE;
        std::string name;
    };
    std::vector<Press> presses;
    std::string names;
    bool presses_a = false;
    for (size_t index = 0; index < buttons->size(); index++){
        const std::string* given = (*buttons)[index].to_string();
        std::string name;
        if (given != nullptr){
            for (char ch : trimmed(*given)){
                name += (char)std::toupper((unsigned char)ch);
            }
        }
        Press press;
        if (name == "A"){
            press.button = BUTTON_A;
            presses_a = true;
        }else if (name == "B"){
            press.button = BUTTON_B;
        }else if (name == "START"){
            press.button = BUTTON_PLUS;
        }else if (name == "SELECT"){
            press.button = BUTTON_MINUS;
        }else if (name == "L"){
            press.button = BUTTON_L;
        }else if (name == "R"){
            press.button = BUTTON_R;
        }else if (name == "UP"){
            press.dpad = true;
            press.direction = DPAD_UP;
        }else if (name == "DOWN"){
            press.dpad = true;
            press.direction = DPAD_DOWN;
        }else if (name == "LEFT"){
            press.dpad = true;
            press.direction = DPAD_LEFT;
        }else if (name == "RIGHT"){
            press.dpad = true;
            press.direction = DPAD_RIGHT;
        }else{
            return Outcome::error(
                "There is no button \"" + one_line(name, 20) +
                "\". The buttons are A, B, START, SELECT, L, R, UP, DOWN, LEFT, RIGHT. Nothing was pressed."
            );
        }
        press.name = name;
        presses.push_back(press);
        names += (names.empty() ? "" : ", ") + name;
    }
    //  Not a YES to saving, unless the user allowed it. (Claude is told not
    //  to save; this is for the press it makes all the same.)
    if (presses_a && !session.allow_save && read_screen(session.rt).asks_to_save()){
        return Outcome::error(NO_SAVING);
    }
    //  The rules (PokemonFRLG_ClaudeRules.h): the screen is read before a
    //  press of A or START (or LEFT or RIGHT, for the options), and again
    //  after a button that can change the screen.
    const bool guarded = !session.allow_save || session.rules.any();
    //  A challenge: before each A, and before each button where a Pokemon has to get
    //  a nickname (B and the cursor say no).
    const bool nicknames = session.challenge != nullptr && session.challenge->nicknames();
    std::string screen;
    bool screen_read = false;
    std::string pressed;
    //  A direction held for less than 8 frames only turns a player who
    //  faces another way; held longer, a step follows the turn.
    const bool hold_given = input.get_value("hold_ms") != nullptr;
    const Milliseconds hold_asked(integer_between(input, "hold_ms", 160, 60, 3000));
    for (size_t index = 0; index < presses.size(); index++){
        const Press& press = presses[index];
        const RulePress kind = press.dpad
            ? (press.direction == DPAD_LEFT || press.direction == DPAD_RIGHT ? RulePress::SIDEWAYS : RulePress::OTHER)
            : (press.button == BUTTON_A || press.button == BUTTON_PLUS ? RulePress::CONFIRM : RulePress::OTHER);
        const bool is_a = !press.dpad && press.button == BUTTON_A;
        const bool by_rules = guarded && kind != RulePress::OTHER;
        const bool by_challenge = session.challenge != nullptr && (is_a || nicknames);
        if (by_rules || by_challenge){
            if (!screen_read){
                screen = read_for_rules(session.rt, session.language);
                screen_read = true;
            }
            std::string why = by_rules
                ? rule_refusal(screen, kind, session.allow_save, rules_here(session, screen), session.language)
                : std::string();
            //  To a nickname the answer is A, not B.
            bool say_yes = false;
            if (why.empty() && by_challenge){
                why = challenge_refusal(session, screen, is_a ? ClaudeChallenge::Press::A : ClaudeChallenge::Press::OTHER);
                say_yes = !why.empty() && !is_a;
            }
            if (!why.empty()){
                session.env.log("AI Plays: a press refused: " + why + ". The screen: " + one_line(screen, 200), COLOR_ORANGE);
                session.show("Not allowed: " + why, COLOR_ORANGE);
                Outcome refused = Outcome::error(
                    "Not pressed: " + press.name + ", because " + why + ". " +
                    (pressed.empty() ? std::string("Nothing was pressed.") : "Pressed before it: " + pressed + ".") +
                    (say_yes ? " Press A, and write a name." : " Press B to back out of this screen.")
                );
                refused.pressed = pressed;
                return refused;
            }
        }
        pressed += (pressed.empty() ? "" : ", ") + press.name;
        if (!press.dpad){
            //  A, B, START or SELECT can open or close a screen.
            screen_read = false;
        }
        if (press.dpad){
            pbf_press_dpad(session.context, press.direction, hold_given ? hold_asked : Milliseconds(100), 300ms);
            //  In a menu it moved the cursor, in the overworld it turned
            //  the player or took a step: which way the player faces is
            //  for the next walk to find out.
            session.rt.facing = DPAD_NONE;
        }else{
            pbf_press_button(session.context, press.button, hold_given ? hold_asked : Milliseconds(160), 340ms);
        }
    }
    pbf_wait(session.context, 300ms);
    session.context.wait_for_all_requests();
    Outcome outcome;
    outcome.text = "Pressed " + names + ".";
    outcome.pressed = names;
    return outcome;
}

const char* battle_text(StoryBattleResult result){
    switch (result){
    case StoryBattleResult::WON:            return "The battle is won.";
    case StoryBattleResult::RAN:            return "Ran from the battle.";
    case StoryBattleResult::CAUGHT:         return "The wild Pokemon was caught.";
    case StoryBattleResult::LEAD_FAINTED:
        return "The battle is over and not lost, but the first Pokemon of the party fainted in it.";
    case StoryBattleResult::NO_BATTLE:      return "No battle showed up.";
    case StoryBattleResult::LOST:
        return "The whole party fainted: the player whited out and is back at the last Pokemon Center (or at home).";
    case StoryBattleResult::OUT_OF_BALLS:   return "No ball is left in the bag. The battle is still on.";
    }
    return "";
}

//  A nurse, or somebody at home: what the last battle left the party is not what
//  it has now. (As story_heal().)
void party_was_healed(Session& session){
    StoryRuntime& rt = session.rt;
    rt.lead_fainted = false;
    rt.memory.player_hp = -1;
    rt.memory.pp_restored();
    rt.memory.team_down.clear();
    for (double& hp : rt.memory.team_hp){
        hp = -1;
    }
    story_flee_over(rt);
    session.heal.healed();
}

//  What a battle left behind, for Claude.
std::string after_battle(Session& session, StoryBattleResult result){
    StoryRuntime& rt = session.rt;
    switch (result){
    case StoryBattleResult::WON:            session.record.won++; break;
    case StoryBattleResult::LEAD_FAINTED:   session.record.fainted++; break;
    case StoryBattleResult::CAUGHT:         session.record.caught++; break;
    case StoryBattleResult::RAN:            session.record.ran++; break;
    case StoryBattleResult::LOST:
        session.lost |= session.challenge != nullptr;
        session.record.lost++;
        session.field.new_map();
        //  The party was healed on the way.
        party_was_healed(session);
        break;
    case StoryBattleResult::NO_BATTLE:
    case StoryBattleResult::OUT_OF_BALLS:   break;
    }
    //  (To run from one leaves everything as it was.)
    session.news |= result != StoryBattleResult::RAN && result != StoryBattleResult::NO_BATTLE;

    std::string text;
    if (rt.memory.player_hp >= 0){
        text += " The one that fought last has about " + std::to_string((int)(rt.memory.player_hp * 100.0 + 0.5)) +
            "% of its HP.";
    }
    if (rt.memory.level_up_seen){
        rt.memory.level_up_seen = false;
        text += " A Pokemon of the party grew a level.";
    }
    if (rt.flee_until_heal){
        //  (story_battle() set it, or the AutoStory before the session.)
        text += session.users_goal
            ? " walk runs from wild battles until heal_at_nurse."
            : " The party is worn out (low on HP, on attacks, or the first one fainted): walk runs from wild "
              "battles until heal_at_nurse.";
    }
    if (session.users_goal){
        const std::string advice = session.heal.after_battle(party_health(rt));
        text += advice.empty() ? std::string() : " " + advice;
    }
    return text;
}

//  "up" and so on. DPAD_NONE: none of them.
DpadPosition direction_named(const std::string& name){
    return
        name == "up" ? DPAD_UP :
        name == "down" ? DPAD_DOWN :
        name == "left" ? DPAD_LEFT :
        name == "right" ? DPAD_RIGHT : DPAD_NONE;
}

//  A challenge whose next wild battle is one for the AI (the area's first Pokemon,
//  or somebody in the party may not fight): the program's own routine would fight
//  it to its end. Steps that stop when a battle begins, checked in the game's
//  memory (mGBA only).
Outcome walk_and_stop(Session& session, DpadPosition direction, const std::string& name, int steps, ChallengeSight sight){
    StoryRuntime& rt = session.rt;
    ProControllerContext& context = session.context;
    const bool first_one = session.challenge->run().area_is_free(sight.area);
    int made = 0;
    int stood_still = 0;
    const auto stopped = [&](const std::string& why){
        Outcome outcome;
        outcome.text = "Walked " + std::to_string(made) + " of " + std::to_string(steps) + " steps " + name + why;
        outcome.steps = made;
        return outcome;
    };
    while (made < steps){
        //  A press that is too short for a second step (8 frames turn the player,
        //  16 are a step).
        const Milliseconds held = rt.facing == direction ? 170ms : 235ms;
        pbf_press_dpad(context, direction, held, 560ms - held);
        rt.facing = direction;
        const ChallengeSight now = challenge_sight(rt);
        if (!now.memory){
            return stopped(", then the game's memory could not be read. Look before you walk on.");
        }
        const bool moved = now.map != sight.map || now.x != sight.x || now.y != sight.y;
        if (now.map == sight.map){
            made += std::abs(now.x - sight.x) + std::abs(now.y - sight.y);
        }else{
            made++;
        }
        if (!now.battle.empty() && now.battle != sight.battle){
            //  To its menu: B only moves the texts on.
            BattleMenuWatcher menu(COLOR_RED);
            const int seen = run_until<ProControllerContext>(
                session.env.console, context,
                [](ProControllerContext& scope){
                    pbf_wait(scope, 1500ms);
                    for (int press = 0; press < 40; press++){
                        pbf_press_button(scope, BUTTON_B, 160ms, 440ms);
                    }
                },
                {menu}
            );
            context.wait_for_all_requests();
            session.news = true;
            Outcome outcome = stopped(
                std::string(", then a battle came. The program leaves it to you, because of the challenge: ") +
                (now.wild && first_one ? "the area's first Pokemon can be caught" : "not everybody in the party may fight") +
                (seen < 0 ? ". Its menu did not open yet: look." : ". Its menu is open.")
            );
            outcome.worked = true;
            return outcome;
        }
        if (now.map != sight.map){
            rt.facing = DPAD_NONE;
            session.field.new_map();
            return stopped(", then another map came. The other steps were not taken. Look before you walk on.");
        }
        if (moved){
            stood_still = 0;
            sight = now;
            continue;
        }
        if (read_screen(rt).busy){
            rt.facing = DPAD_NONE;
            return stopped(", then a text came up: a scene, or someone who talks. The other steps were not taken.");
        }
        if (++stood_still >= 3){
            return stopped(": the next step did not happen. Something is in the way.");
        }
        pbf_wait(context, 500ms);
    }
    return stopped(".");
}

Outcome walk(Session& session, const JsonObject& input){
    const std::string name = input.get_string_default("direction");
    const DpadPosition direction = direction_named(name);
    if (direction == DPAD_NONE){
        return Outcome::error("\"direction\" has to be up, down, left or right.");
    }
    const int steps = (int)integer_between(input, "steps", 1, 1, 20);
    //  The walking routine takes a text box for a trainer who talks.
    const ScreenRead before = read_screen(session.rt);
    if (before.busy){
        return Outcome::error("The player cannot walk now. Deal with what is on the screen first.");
    }
    session.field.surfing = input.get_boolean_default("surfing", session.field.surfing);
    //  A challenge: who is at the level limit runs from wild battles, on this walk.
    struct RunFromWild{
        StoryRuntime& rt;
        const bool runs;
        RunFromWild(StoryRuntime& p_rt, bool p_runs)
            : rt(p_rt)
            , runs(p_runs && !p_rt.battle.wild_run)
        {
            rt.battle.wild_run |= runs;
        }
        ~RunFromWild(){
            if (runs && !rt.flee_until_heal){
                rt.battle.wild_run = false;
            }
        }
    };
    const ChallengeSight sight = session.challenge != nullptr ? challenge_sight(session.rt) : ChallengeSight();
    if (session.challenge != nullptr && session.challenge->stops_for_wild(sight)){
        return walk_and_stop(session, direction, name, steps, sight);
    }
    const RunFromWild run_from_wild(
        session.rt, session.challenge != nullptr && session.challenge->runs_from_wild(sight)
    );
    Outcome outcome;
    int made = 0;
    for (; made < steps; made++){
        const uint64_t false_battles = session.rt.false_battles;
        bool moved = true;
        const StoryBattleResult result = story_checked_step(
            session.rt, direction, session.field.surfing, false, StoryBattleKind::WILD,
            "AI Plays", false, &moved
        );
        if (!moved){
            outcome.text = "Walked " + std::to_string(made) + " of " + std::to_string(steps) + " steps " + name +
                ": the next step did not happen. Something is in the way, or the picture does not move here.";
            outcome.steps = made;
            return outcome;
        }
        if (result != StoryBattleResult::NO_BATTLE){
            outcome.text = "Walked " + std::to_string(made + 1) + " of " + std::to_string(steps) + " steps " +
                name + ", then a battle came. " + battle_text(result) + after_battle(session, result);
            outcome.steps = made + 1;
            return outcome;
        }
        if (session.rt.false_battles != false_battles){
            //  Something came that looked like a battle, and was none: the
            //  black screen of a door, stairs or a ladder, or the text of a
            //  scene. The steps that are left were meant for before that.
            //  (Surfing or not stays: a REPEL that ran out says so on the water,
            //  too, and it is asked with the next walk.)
            session.rt.facing = DPAD_NONE;
            session.field.strength = false;
            outcome.text = "Walked " + std::to_string(made + 1) + " of " + std::to_string(steps) + " steps " +
                name + ", then the screen went black or a text came up, and no battle: a door, stairs or a ladder "
                "onto another map, or a scene or someone who talks. The other steps were not taken. Look before "
                "you walk on.";
            outcome.steps = made + 1;
            return outcome;
        }
    }
    outcome.text = "Walked " + std::to_string(made) + (made == 1 ? " step " : " steps ") + name + ".";
    outcome.steps = made;
    return outcome;
}

Outcome battle(Session& session, const JsonObject& input){
    const std::string kind_name = input.get_string_default("kind");
    if (kind_name != "wild" && kind_name != "trainer"){
        return Outcome::error("\"kind\" has to be wild or trainer.");
    }
    const bool run = input.get_boolean_default("run", false);
    if (run && kind_name == "trainer"){
        return Outcome::error("There is no running from a trainer battle. Nothing was done.");
    }
    if (session.challenge != nullptr){
        const std::string why = session.challenge->battle_refusal(challenge_sight(session.rt), run);
        if (!why.empty()){
            session.env.log("AI Plays: a battle refused: " + why, COLOR_ORANGE);
            session.show("Not allowed: " + why, COLOR_ORANGE);
            return Outcome::error("Not fought, because " + why + ". Nothing was pressed.");
        }
    }
    const StoryBattleKind kind =
        kind_name == "trainer" ? StoryBattleKind::TRAINER :
        run ? StoryBattleKind::WILD_RUN : StoryBattleKind::WILD_FIGHT;
    const StoryBattleResult result = story_battle(session.rt, kind, "AI Plays", false);
    Outcome outcome;
    outcome.text = battle_text(result);
    if (result != StoryBattleResult::NO_BATTLE){
        outcome.worked = true;
        outcome.text += after_battle(session, result);
    }
    return outcome;
}

Outcome advance_text(Session& session, const JsonObject& input){
    const std::string answer = input.get_string_default("answer", "no");
    if (answer != "yes" && answer != "no"){
        return Outcome::error("\"answer\" has to be yes or no.");
    }
    const Milliseconds limit(integer_between(input, "max_seconds", 120, 5, 300) * 1000);
    const ScreenRead before = read_screen(session.rt);
    if (answer == "yes" && !session.allow_save && before.asks_to_save()){
        return Outcome::error(NO_SAVING);
    }
    //  With rules, a YES goes only to a question that is on the screen now
    //  and that the rules allow: a later one is not seen before it is said.
    if (answer == "yes" && (session.rules.any() || session.challenge != nullptr)){
        if (!before.question){
            return Outcome::error(
                "In this session \"yes\" only goes to a YES/NO question that is on the screen now. Move the "
                "text on to the question first (press B), then call advance_text with \"yes\". Nothing was pressed."
            );
        }
        const std::string why = rule_refusal(read_for_rules(session.rt, session.language), RulePress::CONFIRM, session.allow_save, session.rules, session.language);
        if (!why.empty()){
            session.env.log("AI Plays: a YES refused: " + why, COLOR_ORANGE);
            session.show("Not allowed: " + why, COLOR_ORANGE);
            return Outcome::error("Not answered YES, because " + why + ". Answer \"no\". Nothing was pressed.");
        }
    }
    if (session.challenge != nullptr && before.question){
        const std::string screen = read_for_rules(session.rt, session.language);
        const std::string why = challenge_refusal(
            session, screen, answer == "yes" ? ClaudeChallenge::Press::A : ClaudeChallenge::Press::OTHER
        );
        if (!why.empty() || (answer == "yes" && session.challenge->nicknames() && asks_for_nickname(screen, session.language))){
            //  (The routine below says no to every nickname.)
            session.env.log("AI Plays: an answer refused: " + (why.empty() ? std::string("a nickname") : why), COLOR_ORANGE);
            return Outcome::error(
                answer == "yes" && !why.empty()
                    ? "Not answered YES, because " + why + ". Answer \"no\". Nothing was pressed."
                    : "Not answered: every Pokemon gets a nickname (challenge rule). Press A yourself, and write a name. "
                      "Nothing was pressed."
            );
        }
    }
    //  Every page of it, from the one on the screen.
    StorySceneText scene;
    (void)scene.page(before.said);
    bool say_yes = answer == "yes";
    if (session.challenge != nullptr && session.challenge->nicknames()){
        //  Page by page as long as a text box is there: the routine below would say no
        //  to the question for a nickname, too.
        const WallClock deadline = current_time() + limit;
        ScreenRead page = before;
        int nothing = 0;
        while (current_time() < deadline && nothing < 2){
            const bool nickname = asks_for_nickname(page.said, session.language);
            if (nickname || (page.question && answer == "yes" && !say_yes)){
                session.news = true;
                Outcome outcome;
                outcome.worked = true;
                outcome.text = "The text: \"" + scene.text() + "\" " + (nickname
                    ? std::string("It asks for a nickname now, and every Pokemon gets one (challenge rule): press A for YES") +
                      (page.question ? "" : " once YES and NO are there") + ", and write a name."
                    : std::string("Your YES was given. This is another question: answer it.")
                );
                return outcome;
            }
            if (page.said.empty()){
                //  Between two boxes of a scene, or the end of it.
                if (page.busy){
                    break;
                }
                nothing++;
                pbf_wait(session.context, 1000ms);
            }else{
                nothing = 0;
                pbf_press_button(session.context, page.question && say_yes ? BUTTON_A : BUTTON_B, 160ms, 640ms);
                say_yes &= !page.question;
            }
            page = read_screen(session.rt);
            (void)scene.page(page.said);
        }
    }
    bool battle_started = false;
    {
        struct WriteDown{
            StoryRuntime& rt;
            WriteDown(StoryRuntime& p_rt, StorySceneText& text)
                : rt(p_rt)
            {
                rt.scene_text = &text;
            }
            ~WriteDown(){
                rt.scene_text = nullptr;
            }
        } write_down(session.rt, scene);
        try{
            battle_started = story_cutscene(session.rt, 0ms, limit, say_yes, "AI Plays");
        }catch (OperationFailedException&){
            session.heard_so_far = scene.text();
            throw;
        }
    }
    const std::string said = scene.text();
    Outcome outcome;
    if (said.empty()){
        outcome.text = before.busy ? "Before: " + before.text + " " : "No text came. ";
    }else{
        session.env.log("AI Plays: the text: \"" + said + "\"");
        const bool is_new = session.heard.scene(said);
        session.news |= is_new;
        if (says_healed(said)){
            party_was_healed(session);
            session.record.healed++;
        }
        outcome.text = std::string(is_new ? "" : "(You heard this before.) ") + "The text: \"" + said + "\" ";
    }
    outcome.text += battle_started
        ? "Then a battle came up: call battle."
        : "The player can move again.";
    outcome.worked = battle_started || before.busy || !said.empty();
    return outcome;
}

//  What one of the routines below is asked for, for the trail: "CUT up".
std::string asked_of_routine(const PlayCall& call, const JsonObject& input){
    const auto words = [&](const char* name){
        return one_line(input.get_string_default(name), 20);
    };
    if (call.name == "use_hm"){
        const std::string direction = words("direction");
        return words("move") + (direction.empty() ? "" : " " + direction);
    }
    if (call.name == "teach_hm"){
        return words("move") + " to party slot " + std::to_string(input.get_integer_default("slot", 0));
    }
    if (call.name == "fly_to"){
        return words("place");
    }
    if (call.name == "elevator"){
        return words("floor");
    }
    if (call.name == "push_boulder"){
        return words("direction") + " " + std::to_string(input.get_integer_default("tiles", 1));
    }
    return std::string();
}

//  The routines of PokemonFRLG_ClaudeRoutines.h. False: "call" is none of
//  them.
bool field_routine(Session& session, const PlayCall& call, const JsonObject& input, Outcome& outcome){
    const std::string move = input.get_string_default("move");
    const DpadPosition direction = direction_named(input.get_string_default("direction"));
    std::function<ClaudeRoutineResult()> routine;
    if (call.name == "use_hm"){
        routine = [&]{ return claude_use_hm(session.rt, session.field, move, direction); };
    }else if (call.name == "teach_hm"){
        const int slot = (int)integer_between(input, "slot", 0, 0, 100);
        //  A name, or a place: some AIs write that as a number.
        const JsonValue* const forget = input.get_value("forget");
        const std::string old_move = forget != nullptr && forget->is_integer()
            ? std::to_string(input.get_integer_default("forget"))
            : trimmed(input.get_string_default("forget"));
        routine = [&, slot, old_move]{ return claude_teach_hm(session.rt, session.field, move, slot, old_move); };
    }else if (call.name == "fly_to"){
        routine = [&]{ return claude_fly_to(session.rt, session.field, input.get_string_default("place")); };
    }else if (call.name == "elevator"){
        routine = [&]{ return claude_elevator(session.rt, session.field, input.get_string_default("floor")); };
    }else if (call.name == "push_boulder"){
        const int tiles = (int)integer_between(input, "tiles", 1, 1, 10);
        routine = [&, tiles]{ return claude_push_boulder(session.rt, session.field, direction, tiles); };
    }else{
        return false;
    }
    //  They look for words of the game: what the question is about, the HM's
    //  name, who knows FLY. The elevator reads no words.
    if (call.name != "elevator" && session.language != Language::None && !story_language_supported(session.language)){
        outcome = Outcome::error(
            std::string("This tool reads the English and the Spanish game only. Nothing was done. Do it yourself: ") + HM_BY_HAND
        );
        return true;
    }
    if (read_screen(session.rt).busy){
        outcome = Outcome::error("That works from the overworld only. Deal with what is on the screen first.");
        return true;
    }
    //  A YES is held against the rules, as with press and advance_text.
    session.field.refusal = [&]{
        const std::string screen = read_for_rules(session.rt, session.language);
        std::string why = rule_refusal(
            screen, RulePress::CONFIRM, session.allow_save, session.rules, session.language
        );
        if (why.empty()){
            why = challenge_refusal(session, screen, ClaudeChallenge::Press::A);
        }
        if (!why.empty()){
            session.env.log("AI Plays: a YES refused: " + why, COLOR_ORANGE);
            session.show("Not allowed: " + why, COLOR_ORANGE);
        }
        return why;
    };
    if (call.name == "push_boulder" || (call.name == "use_hm" && move != "FLASH")){
        //  These begin with the D-pad and A. In the bag, a list or a PC, which
        //  the program does not know from the overworld, that picks something.
        //  (The other ones begin with a look for the start menu or the room.)
        story_back_to_overworld(session.rt, "AI Plays");
    }
    const ClaudeRoutineResult result = routine();
    outcome.text = result.text;
    outcome.is_error = result.is_error;
    //  (Also where the screen is as it was: a move that was taught, a flight to
    //  the town the player is in, a boulder that is one tile further.)
    outcome.worked = result.worked || result.battle;
    session.news |= result.worked && call.name == "teach_hm";
    if (result.battle){
        outcome.text += std::string(" ") + battle_text(*result.battle) + after_battle(session, *result.battle);
    }
    outcome.did = !result.did.empty() ? result.did : result.worked ? asked_of_routine(call, input) : std::string();
    return true;
}

Outcome run_tool(Session& session, const PlayCall& call, const JsonObject& input){
    Outcome outcome;
    if (call.name == "look"){
        return outcome;
    }
    if (call.name == "press"){
        return press_buttons(session, input);
    }
    if (call.name == "walk"){
        return walk(session, input);
    }
    if (call.name == "battle"){
        return battle(session, input);
    }
    if (call.name == "advance_text"){
        return advance_text(session, input);
    }
    if (field_routine(session, call, input, outcome)){
        return outcome;
    }
    if (call.name == "close_menus"){
        story_back_to_overworld(session.rt, "AI Plays");
        outcome.text = "The player stands free in the overworld.";
        return outcome;
    }
    if (call.name == "heal_at_nurse"){
        if (session.challenge != nullptr){
            const std::string why = session.challenge->heal_refusal(challenge_sight(session.rt));
            if (!why.empty()){
                session.env.log("AI Plays: the nurse refused: " + why, COLOR_ORANGE);
                session.show("Not allowed: " + why, COLOR_ORANGE);
                return Outcome::error("Not healed: " + why + ". Nothing was pressed.");
            }
        }
        //  The routine walks up to the counter, and ends in front of it.
        story_heal(session.rt, "AI Plays", true);
        party_was_healed(session);
        session.record.healed++;
        session.news = true;
        outcome.text = "The nurse healed the party.";
        outcome.worked = true;
        return outcome;
    }
    if (call.name == "save_game" && session.allow_save){
        story_save(session.rt, input.get_boolean_default("has_pokedex", true));
        story_saved(session.rt, 0);
        session.record.saved++;
        session.news = true;
        outcome.text = "The game is saved.";
        outcome.worked = true;
        return outcome;
    }
    if (call.name == "wait"){
        pbf_wait(session.context, Milliseconds(integer_between(input, "ms", 1000, 100, 10000)));
        session.context.wait_for_all_requests();
        outcome.text = "Waited.";
        return outcome;
    }
    return Outcome::error("There is no tool \"" + one_line(call.name, 40) + "\" in this session.");
}

//  The screen, to tell whether an action changed it. Nothing while the capture
//  card stands still: its last picture does not tell.
Plays::ScreenSight see_screen(StoryRuntime& rt){
    const VideoSnapshot snapshot = rt.console.video().snapshot();
    return snapshot && Plays::is_recent(snapshot.timestamp)
        ? Plays::screen_sight(*snapshot.frame)
        : Plays::ScreenSight();
}

//  One call of Claude, run on the console, with what the screen shows
//  afterwards.
PlayResult run_call(Session& session, const PlayCall& call){
    const JsonValue json = parse_json(call.input);
    const JsonObject no_input;
    const JsonObject& input = json.to_object() != nullptr ? *json.to_object() : no_input;

    if (session.challenge != nullptr && session.challenge->over() && call.name != "look"){
        PlayResult ended;
        ended.is_error = true;
        ended.text = "The challenge is over: " + session.challenge->why_over() + " Nothing was done. Call done.";
        return ended;
    }

    Outcome outcome;
    session.lost = false;
    //  The way back needs what happened, not what was asked: a walk that a
    //  wall stopped is as long as it came, and a call that was refused is not
    //  on it. "broken_off": how far it came is not known.
    const auto on_the_trail = [&](bool broken_off){
        if (session.trail == nullptr || call.name == "look" || call.name == "wait"){
            return;
        }
        if (!broken_off && outcome.is_error && outcome.pressed.empty() && outcome.did.empty()){
            return;
        }
        std::string line = call.name;
        if (call.name == "walk"){
            if (!broken_off && outcome.steps == 0){
                return;
            }
            line += " " + input.get_string_default("direction", "?") + (broken_off
                ? " (not known how far, " + std::to_string(input.get_integer_default("steps", 1)) + " asked)"
                : " " + std::to_string(outcome.steps));
        }else if (call.name == "press" && !broken_off){
            line += " " + outcome.pressed;
        }else if (call.name == "press"){
            const JsonArray* buttons = input.get_array("buttons");
            for (size_t index = 0; buttons != nullptr && index < buttons->size(); index++){
                const std::string* name = (*buttons)[index].to_string();
                line += (index == 0 ? " " : ", ") + (name != nullptr ? one_line(*name, 20) : std::string("?"));
            }
            line += " (not known how many of them)";
        }else if (broken_off){
            const std::string asked = asked_of_routine(call, input);
            line += (asked.empty() ? "" : " " + asked) + " (broken off, not known how far)";
        }else if (!outcome.did.empty()){
            line += " " + one_line(outcome.did, 80);
        }
        session.trail->push_back(line);
    };
    bool gave_up = false;
    const bool acts = call.name != "look" && call.name != "wait";
    const Plays::ScreenSight before = see_screen(session.rt);
    session.tries.before(before, acts);
    session.news = false;
    session.heard_so_far.clear();
    try{
        outcome = run_tool(session, call, input);
    }catch (OperationCancelledException&){
        //  The time was up, or the chat stopped it, in the middle of this call.
        on_the_trail(true);
        throw;
    }catch (OperationFailedException& e){
        //  The routine did not understand the screen: for Claude to sort
        //  out, with a look at it.
        session.env.log("AI Plays: the routine of \"" + call.name + "\" gave up: " + e.message(), COLOR_ORANGE);
        outcome = Outcome::error(
            "The program's routine gave up: " + one_line(e.message(), 300) +
            (session.heard_so_far.empty() ? std::string() : " The text until then: \"" + session.heard_so_far + "\"") +
            " The game is as that left it: look before you go on."
        );
        //  Which way the player faces is not known any more.
        session.rt.facing = DPAD_NONE;
        session.field.strength = false;
        gave_up = true;
    }
    on_the_trail(gave_up);

    PlayResult result;
    result.is_error = outcome.is_error;
    result.text = outcome.text;
    const Plays::ScreenSight after = see_screen(session.rt);
    const ScreenRead screen = read_screen(session.rt);
    std::string challenge_state;
    if (session.challenge != nullptr){
        const ChallengeSight sight = challenge_sight(session.rt);
        std::string challenge_news = session.challenge->update(sight);
        if (call.name == "look"){
            challenge_state = session.challenge->state_words(sight);
        }
        if (challenge_news.empty() && (session.lost || screen.said.find("whited out") != std::string::npos)){
            challenge_news = session.challenge->whited_out();
        }
        if (!challenge_news.empty()){
            session.env.log("AI Plays: the challenge: " + challenge_news, COLOR_BLUE);
            session.show("Challenge: " + challenge_news, COLOR_YELLOW);
            session.news = true;
            result.text += (result.text.empty() ? "" : " ") + std::string("The challenge: ") + challenge_news;
        }
    }
    result.text += (result.text.empty() ? "" : " ") + std::string("Screen: ") +
        screen_words(session.rt, screen, session.challenge) + (challenge_state.empty() ? "" : "\n") + challenge_state;
    session.news |= !screen.said.empty() && session.heard.page(screen.said);
    if (says_healed(screen.said)){
        party_was_healed(session);
    }
    //  An action that did nothing, again and again on the same screen. (A
    //  refused one has its reason in its answer. A walk of no steps can have
    //  turned the player: that is another screen.)
    std::string told;
    if (acts && (!outcome.is_error || gave_up)){
        const Plays::ScreenSight later = see_screen(session.rt);
        if (before.valid() && after.valid() && later.valid()){
            const std::string words =
                call.name == "walk" ? "walk " + input.get_string_default("direction", "?") : Plays::action_words(call);
            told = session.tries.after(
                words,
                !outcome.worked && outcome.steps == 0 && Plays::screen_stayed(before, after, later)
            );
            const std::string round = session.rounds.acted(
                call.name == "press" ? "press " + outcome.pressed : words,
                outcome.steps > 0, before, later
            );
            told = told.empty() && !session.news ? round : told;
        }else{
            session.tries.not_seen();
            session.rounds.forget();
        }
        //  Also where the AI goes on without healing.
        if (session.users_goal && session.heal.action()){
            const std::string advice = session.heal.again(party_health(session.rt));
            told += advice.empty() ? std::string() : "\nThe program: " + advice;
        }
    }else if (before.valid() && after.valid() && !Plays::same_sight(before, after)){
        session.tries.take_back();
    }
    if (session.news){
        session.rounds.news();
    }
    if (call.name == "look" || input.get_boolean_default("look", false)){
        result.image = take_picture(session.rt, session.enlarge);
        if (result.image.empty()){
            result.text += " (No picture could be taken.)";
        }
    }
    result.text += told;
    return result;
}


//  This game for the session: its tools are the AutoStory's routines.
class FrlgGame : public Plays::Game{
public:
    //  "takeover": the user can take the controller; then "layer" is what
    //  the session's context is.
    FrlgGame(Session& session, ActionLayer* layer = nullptr, Plays::Takeover* takeover = nullptr)
        : m_session(session)
        , m_layer(layer)
        , m_takeover(takeover)
    {}

    virtual std::vector<PlayTool> tools() const override{
        return game_tools(m_session.allow_save);
    }
    virtual std::string instructions() const override{
        const std::string text = claude_plays_instructions(
            m_session.allow_save, m_session.external, m_session.rules, m_session.language,
            mgba_of(m_session.rt) != nullptr
        );
        return m_session.challenge == nullptr ? text : text + "\n" + m_session.challenge->instructions();
    }
    virtual std::string screen() override{
        const std::string words = screen_words(m_session.rt, read_screen(m_session.rt), m_session.challenge);
        const std::string state = m_session.challenge == nullptr
            ? std::string()
            : m_session.challenge->state_words(challenge_sight(m_session.rt));
        return state.empty() ? words : words + "\n" + state;
    }
    virtual std::string tried() const override{
        return m_session.tries.empty() ? std::string() : m_session.tries.here(see_screen(m_session.rt));
    }
    virtual std::string advice() const override{
        return m_session.users_goal ? heal_advice(party_health(m_session.rt)) : std::string();
    }
    virtual PlayResult evidence() override{
        PlayResult result = Plays::Game::evidence();
        const std::string record = m_session.record.words();
        result.text += (record.empty() ? "" : " ") + record;
        return result;
    }
    virtual void player_played() override{
        m_session.rounds.forget();
    }
    virtual PlayResult run(const PlayCall& call) override{
        if (m_layer == nullptr || m_takeover == nullptr){
            return run_call(m_session, call);
        }
        after_the_user();
        ProControllerContext& action = m_layer->context();
        if (!m_takeover->start_action([&action]{ action.cancel_now(); })){
            m_session.rounds.forget();
            return stopped();
        }
        //  Before the context goes: the user's key must not cancel it then.
        struct End{
            Plays::Takeover& takeover;
            ~End(){
                takeover.end_action();
            }
        } end{*m_takeover};
        PlayResult result;
        try{
            result = run_call(m_session, call);
            action.wait_for_all_requests();
        }catch (OperationCancelledException&){
            m_takeover->end_action();
            //  The program was stopped (or the detour's time is up): as always.
            m_layer->parent().throw_if_cancelled();
            m_layer->renew();
            m_session.rounds.forget();
            after_the_user();
            return stopped();
        }
        return result;
    }

private:
    //  The user had the controller since the last action: where the player
    //  looks and whether STRENGTH is still on is not known any more.
    void after_the_user(){
        const uint64_t takeovers = m_takeover->takeovers();
        if (takeovers != m_takeovers){
            m_takeovers = takeovers;
            m_session.rt.facing = DPAD_NONE;
            m_session.field.strength = false;
        }
    }
    static PlayResult stopped(){
        PlayResult result;
        result.is_error = true;
        result.text =
            "Stopped: the player took the controller while this ran, and what it held was let go. It may be "
            "half done: the Auto Story's routine did not finish.";
        return result;
    }

    Session& m_session;
    ActionLayer* m_layer;
    Plays::Takeover* m_takeover;
    uint64_t m_takeovers = 0;
};

//  This program for the session: its log, the lines on the video, the
//  numbers under it.
class FrlgHost : public Plays::Host{
public:
    //  "stats": the numbers under the video, if the program is AI Plays
    //  (a deviation of a stream plays in another program).
    //  "take_over": for one step of the AutoStory (a rescue), or null.
    FrlgHost(
        Session& session, ClaudePlays_Descriptor::Stats* stats, Plays::Takeover* user_takeover = nullptr,
        const StoryTakeOver* take_over = nullptr
    )
        : m_session(session)
        , m_stats(stats)
        , m_takeover(user_takeover)
        , m_take_over(take_over)
    {}

    virtual void log(const std::string& text, Color color) override{
        m_session.env.log(text, color);
    }
    virtual void show(const std::string& text, Color color) override{
        m_session.show(text, color);
    }
    virtual void count(uint64_t actions, const PlayUsage& usage) override{
        const uint64_t battles = m_session.rt.wild_battles + m_session.rt.trainer_battles;
        if (m_stats != nullptr){
            m_stats->actions += actions - m_actions;
            m_stats->requests += usage.requests - m_requests;
            m_stats->tokens += usage.tokens - m_tokens;
            m_stats->battles += battles - m_battles;
        }
        m_actions = actions;
        m_requests = usage.requests;
        m_tokens = usage.tokens;
        m_battles = battles;
        if (m_stats != nullptr){
            m_session.env.update_stats();
        }
    }
    virtual CancellableScope& scope() override{
        return m_session.context;
    }
    virtual Plays::Takeover* takeover() override{
        return m_takeover;
    }
    //  The step is done, says the AI: the AutoStory looks.
    virtual std::string before_done(bool reached, uint64_t actions) override{
        return reached && m_take_over != nullptr && m_take_over->check
            ? m_take_over->check(m_session.rt, actions)
            : std::string();
    }
    virtual bool asks_to_check() const override{
        return m_session.users_goal;
    }
    //  A challenge that ends when everybody has fainted.
    virtual std::string after_action(uint64_t, bool& reached) override{
        if (m_session.challenge == nullptr || !m_session.challenge->over()){
            return std::string();
        }
        reached = false;
        return "The challenge is over: " + m_session.challenge->why_over();
    }

private:
    Session& m_session;
    ClaudePlays_Descriptor::Stats* m_stats;
    Plays::Takeover* const m_takeover;
    const StoryTakeOver* const m_take_over;
    //  What the numbers under the video have already.
    uint64_t m_actions = 0;
    uint64_t m_requests = 0;
    uint64_t m_tokens = 0;
    uint64_t m_battles = 0;
};

//  The host of a detour of a Twitch stream: what Claude says also goes to
//  the overlay, as its inner voice.
class DetourHost : public FrlgHost{
public:
    //  "limit_ms": the detour's time, from now. "rescue": a rescue mission
    //  (its goal is the program's own; done is taken as "take_over" says).
    DetourHost(
        Session& session, AIPlaysAll::Twitch::Stream& stream, Plays::Takeover* user_takeover,
        int64_t limit_ms, bool rescue, const StoryTakeOver* take_over
    )
        : FrlgHost(session, nullptr, user_takeover, take_over)
        , m_stream(stream)
        , m_limit_ms(limit_ms)
        , m_rescue(rescue)
        , m_started(std::chrono::steady_clock::now())
    {}
    virtual void show(const std::string& text, Color color) override{
        FrlgHost::show(text, color);
        if (text.compare(0, Plays::AI_SAYS.size(), Plays::AI_SAYS) == 0){
            m_stream.thought(one_line(text.substr(Plays::AI_SAYS.size()), 160));
        }
    }
    //  Claude gave up on the chat's idea with most of its time left (13 Dec
    //  2026: "pick up an item from the ground", done after 2:25 of 10:00
    //  because the first places had only rocks; the viewers saw the detour
    //  "broken off" and the game reset). Not found yet is not "cannot be
    //  done": it is sent on, twice at most. Refused at once (no action:
    //  the rules, say) is taken as it comes.
    virtual std::string before_done(bool reached, uint64_t actions) override{
        if (m_rescue){
            return FrlgHost::before_done(reached, actions);
        }
        const int64_t elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - m_started
        ).count();
        return AIPlaysAll::Twitch::detour_go_on(reached, actions, m_rescue, m_limit_ms, elapsed, m_sent_on);
    }

private:
    AIPlaysAll::Twitch::Stream& m_stream;
    const int64_t m_limit_ms;
    const bool m_rescue;
    const std::chrono::steady_clock::time_point m_started;
    int m_sent_on = 0;
};

}   //  namespace



ClaudePlays::ClaudePlays()
    : SETUP_TEXT(
        "<b>Experimental:</b> this program is new. It has not been tested on a console, and not with a real "
        "API key either: the build machine has none. Watch it, and <b>save the game by hand before you start "
        "it</b>.<br>"
        "<b>What it does:</b> an AI plays toward the goal below. It looks at the "
        "screen, presses the buttons, and leaves whole battles, text and walking to the routines of the "
        "Auto Story. It is slow next to a program made for one task (every decision is a request to the AI), "
        "and it can get lost: it is for things no program exists for.<br>"
        "<b>What it needs:</b> an AI, connected in the panel \"AI Assistant\" (find it with \"Say what you want\"): Claude "
        "with an API key of your own, another AI (GPT, Gemini and more) at OpenAI or OpenRouter, or a model on your own "
        "computer. The pictures of the game and the text read from it are sent to the AI that you chose, and its "
        "service bills you for each request (Anthropic, for Claude). What a session used is in the log and under "
        "the video. Without one: set \"Who plays\" to "
        "\"Another AI program\", and let one of your own play, such as Claude Code or Codex, with this program's tools (see "
        "that option).<br>"
        "<b>Setup:</b> as for the Auto Story. In the game options: Text Speed: Fast. Battle Scene: Off. Battle "
        "Style: Set. Button Mode: not L=A. The game in any of its languages (see \"Game language\")."
    )
    , WHO()
    , GAME_LANGUAGE(
        "<b>Game language:</b><br>The language of your game. The program reads the screen in it to keep the AI "
        "from what it may not do (below), and the AI is told. Automatic: at the start the program reads the "
        "start menu (it presses START and B once, in the overworld) and takes the language of its words; if "
        "that fails, English, and the log says so. Japanese is not found automatically: choose it here. Every language but English is new and experimental: the "
        "program's own routines (walking, battles, text) were made for the English game, so the AI looks at "
        "the pictures more often. Japanese needs the program's OCR model for Japanese, which it downloads "
        "the first time.",
        {
            {GameLanguage::AUTOMATIC,   "auto", "Automatic (from the start menu)"},
            {GameLanguage::ENGLISH,     "eng",  "English"},
            {GameLanguage::SPANISH,     "spa",  "Spanish"},
            {GameLanguage::FRENCH,      "fra",  "French"},
            {GameLanguage::GERMAN,      "deu",  "German"},
            {GameLanguage::ITALIAN,     "ita",  "Italian"},
            {GameLanguage::JAPANESE,    "jpn",  "Japanese"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        GameLanguage::AUTOMATIC
    )
    , GOAL(
        "<b>Goal:</b><br>What the AI should do, in your own words (any language). Say where the player is "
        "if that helps, and when it is done. (Not used when another AI program plays: give the goal to that "
        "program.)",
        LockMode::LOCK_WHILE_RUNNING,
        "Look at the screen and say where the player is and what could be done from here. Do not press "
        "anything.",
        "For example: Walk to the Pokemon Center of this town and heal the party."
    )
    , MODEL(
        "<b>Model:</b><br>(Only when the program's AI plays.) The smallest model is the fastest and by far the cheapest, and enough for simple "
        "goals. A larger one finds its way better and costs many times more.",
        {
            {Model::HAIKU,  "haiku",    "Claude Haiku 5.5 (fastest, cheapest)"},
            {Model::SONNET, "sonnet",   "Claude Sonnet 5.6 (about 20 times the price)"},
            {Model::OPUS,   "opus",     "Claude Opus 5.6 (about 40 times the price)"},
            {Model::FABLE,  "fable",    "Claude Fable 5.2 (about 80 times the price)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Model::HAIKU
    )
    , MAX_ACTIONS(
        "<b>Stop after actions:</b><br>An action is one thing the AI has the program do: a look, some button "
        "presses, a walk, a whole battle.",
        LockMode::LOCK_WHILE_RUNNING,
        100, 1, 100000
    )
    , MAX_COST(
        "<b>Stop at a cost of (US dollars):</b><br>(Only when the program's AI plays.) Estimated from the public prices; the invoice is "
        "what counts. 0: no limit. A spending limit in Anthropic's console holds whatever this program does.",
        LockMode::LOCK_WHILE_RUNNING,
        0.50, 0, 1000
    )
    , PICTURE(
        "<b>Pictures for the AI:</b><br>Larger pictures are easier to read and cost more tokens each. The game "
        "itself draws 240 x 160 pixels.",
        {
            {Picture::SMALL,    "small",    "240 x 160 (about 54 tokens a picture)"},
            {Picture::NORMAL,   "normal",   "480 x 320 (about 216 tokens)"},
            {Picture::LARGE,    "large",    "720 x 480 (about 468 tokens)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Picture::NORMAL
    )
    , ALLOW_SAVE(
        "<b>The AI may save the game:</b><br>Off: the AI is told not to save, has no tool for it, and a press "
        "of A is not made while the game asks whether to save. The AI still presses the buttons, so the "
        "program cannot rule a save out altogether: keep a save of your own.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , RULES()
    , CHALLENGE()
    , OVERLAY_NOTES(
        "<b>Show what the AI does on the video:</b><br>What the AI says and each action, in the log on the "
        "video (turn on \"Log\" above the video). The program's own log has all of it either way.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    add_option(TELL.ORDERS, "ORDERS");
    PA_ADD_STATIC(SETUP_TEXT);
    add_option(WHO.PLAYER, "PLAYER");
    add_option(WHO.PORT, "MCP_PORT");
    add_option(WHO.IDLE, "MCP_IDLE");
    PA_ADD_OPTION(GOAL);
    PA_ADD_OPTION(GAME_LANGUAGE);
    PA_ADD_OPTION(MODEL);
    PA_ADD_OPTION(MAX_ACTIONS);
    PA_ADD_OPTION(MAX_COST);
    PA_ADD_OPTION(PICTURE);
    PA_ADD_OPTION(ALLOW_SAVE);
    PA_ADD_OPTION(RULES);
    PA_ADD_OPTION(CHALLENGE);
    PA_ADD_OPTION(OVERLAY_NOTES);
    add_option(TELL.ALOUD, "ALOUD");
    add_option(TELL.VIEWERS, "VIEWERS");
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    add_option(TAKEOVER.GIVE_BACK_SECONDS, "GIVE_BACK_SECONDS");
    add_option(TAKEOVER.GIVE_BACK, "GIVE_BACK");
    PA_ADD_OPTION(NOTIFICATIONS);
}


void ClaudePlays::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    ClaudePlays_Descriptor::Stats& stats = env.current_stats<ClaudePlays_Descriptor::Stats>();

    env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (FRLG AI Plays, experimental)", COLOR_BLUE);

    //  Another AI program plays: it has its own goal, and the program has no key to
    //  ask for.
    const bool external = WHO.claude_code();
    const std::string goal = trimmed(GOAL);
    if (!external){
        if (goal.empty()){
            throw UserSetupError(env.console, "Write down a goal for the AI first.");
        }
        const std::string unavailable = PlaySession::why_unavailable(context);
        if (!unavailable.empty()){
            throw UserSetupError(env.console, unavailable);
        }
    }

    const Model model = MODEL;
    const uint64_t max_actions = (uint64_t)(uint32_t)MAX_ACTIONS;
    const double max_cost = MAX_COST;

    //  The user takes the controller with the keyboard: Claude waits. The
    //  keyboard works the controller while this program runs.
    Plays::KeyboardTakeover keyboard(env.console, env.console.system_session(), TAKEOVER, true);
    ActionLayer layer(context);

    StoryRuntime rt(env.console, layer.context());
    rt.standalone = true;
    rt.segment_id = "AI Plays";
    rt.has_dex = true;
    //  The steps are checked on the video: that is how a walk knows that
    //  something is in the way.
    rt.verify_walking = true;
    //  Claude saves with its own tool, if at all.
    rt.save_after_heal = false;
    rt.catch_shinies = false;
    //  No team whose party slots have to be kept free.
    rt.party_order_final = true;
    rt.overlay_notes = OVERLAY_NOTES;

    Session session(env, layer.context(), rt);
    session.allow_save = ALLOW_SAVE;
    session.rules = RULES.rules();
    session.overlay = OVERLAY_NOTES;
    session.external = external;
    session.users_goal = true;
    switch ((Picture)PICTURE){
    case Picture::SMALL:    session.enlarge = 1; break;
    case Picture::NORMAL:   session.enlarge = 2; break;
    case Picture::LARGE:    session.enlarge = 3; break;
    }

    story_check_memory_at_start(rt);
    story_memory_reset();
    home_black_border_check(env.console, context);

    story_set_language(Language::English);
    //  The game's language: chosen, or found on the screen.
    switch ((GameLanguage)GAME_LANGUAGE){
    case GameLanguage::AUTOMATIC:{
        const Language found = find_game_language(rt);
        session.language = found == Language::None ? Language::English : found;
        env.log(
            found == Language::None
                ? std::string("Game language: not found on the screen; English. Choose it under \"Game language\" if it is another.")
                : "Game language: " + language_data(found).name + " (from the start menu).",
            found == Language::None ? COLOR_ORANGE : COLOR_BLUE
        );
        session.show("Game language: " + language_data(session.language).name, found == Language::None ? COLOR_ORANGE : COLOR_WHITE);
        break;
    }
    case GameLanguage::ENGLISH:     session.language = Language::English; break;
    case GameLanguage::SPANISH:     session.language = Language::Spanish; break;
    case GameLanguage::FRENCH:      session.language = Language::French; break;
    case GameLanguage::GERMAN:      session.language = Language::German; break;
    case GameLanguage::ITALIAN:     session.language = Language::Italian; break;
    case GameLanguage::JAPANESE:    session.language = Language::Japanese; break;
    }
    //  The AutoStory's routines read the game's text with the words of its
    //  language where they have them (English and Spanish; the others: the
    //  English words, as before).
    story_set_language(session.language);

    //  The player's challenge: a Nuzlocke, a solo run.
    std::optional<ClaudeChallenge> challenge;
    if (CHALLENGE.rules().any()){
        challenge.emplace(
            CHALLENGE.rules(), session.language, SETTINGS_PATH() + "ClaudePlays-Challenge-FRLG.json"
        );
        for (const std::string& line : challenge->begin(challenge_sight(rt), CHALLENGE.START_OVER)){
            env.log("AI Plays: " + line, COLOR_BLUE);
        }
        if (challenge->over()){
            throw UserSetupError(
                env.console,
                "This challenge is over: " + challenge->why_over() + " Start a new game, turn on \"Start the challenge "
                "over\", or turn off \"End the run when all have fainted\"."
            );
        }
        challenge->give_way(session.rules);
        session.challenge = &*challenge;
        if (CHALLENGE.NO_BATTLE_ITEMS){
            rt.battle.heal_in_battle = false;
        }
    }
    const auto challenge_ended = [&]{
        if (challenge){
            env.log("AI Plays: " + challenge->report(), challenge->over() ? COLOR_ORANGE : COLOR_BLUE);
        }
    };

    FrlgGame game(session, &layer, &keyboard.takeover());
    FrlgHost host(session, &stats, &keyboard.takeover());
    //  What the player and the viewers say goes to the AI, what the AI says goes
    //  to the player.
    Plays::PlayerSession player(
        env.console, context, host, game, TELL, "Pokemon FireRed and LeafGreen: AI Plays", external
    );

    if (external){
        Plays::Limits external_limits;
        external_limits.max_actions = max_actions;
        const Plays::Ending ending = Plays::serve_claude_code(env.console, player.host(), player.game(), WHO, external_limits);
        player.ended(context, ending);
        challenge_ended();
        story_log_memory(rt, true);
        env.log("AI Plays: " + ending.summary, ending.reached ? COLOR_BLUE : COLOR_ORANGE);
        session.show(ending.summary, ending.reached ? COLOR_GREEN : COLOR_ORANGE);
        Plays::send_ending(env, NOTIFICATION_PROGRAM_FINISH, ending);
        GO_HOME_WHEN_DONE.run_end_of_program(context);
        return;
    }

    PlaySession::Setup setup = Plays::make_setup(player.game(), model);
    setup.viewers = player.viewers();
    PlaySession claude(std::move(setup));

    env.log(
        "AI Plays: " + PlaySession::who_answers(context, Plays::model_id(model)) + ", at most " + std::to_string(max_actions) +
        " actions" + (max_cost > 0 ? ", at most about " + money(max_cost) : std::string(", no cost limit")) +
        ". Goal: " + one_line(goal, 300),
        COLOR_BLUE
    );
    session.show("The AI plays: " + goal, COLOR_GREEN);

    Plays::Limits limits;
    limits.max_actions = max_actions;
    limits.max_cost = max_cost;
    const Plays::Ending ending = Plays::play(player.host(), player.game(), claude, goal, limits);
    player.ended(context, ending);
    challenge_ended();
    story_log_memory(rt, true);
    if (ending.failed){
        throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, ending.summary);
    }
    env.log("AI Plays: " + ending.summary, ending.reached ? COLOR_BLUE : COLOR_ORANGE);
    session.show(ending.summary, ending.reached ? COLOR_GREEN : COLOR_ORANGE);

    Plays::send_ending(env, NOTIFICATION_PROGRAM_FINISH, ending);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


namespace{

//  What the AutoStory knows goes along with the AI that takes over one step of
//  it, and what happened to the team comes back, however it ends: without it
//  the AI fought with the lead alone where the team fights, and the AutoStory
//  did not know who fainted.
class TakeOverState{
public:
    TakeOverState(const StoryTakeOver* take_over, StoryRuntime& rt)
        : m_story(take_over != nullptr ? take_over->story : nullptr)
        , m_rt(rt)
    {
        if (m_story == nullptr){
            return;
        }
        rt.battle = m_story->battle;
        //  Nothing is caught on the way, and the listener for shiny Pokemon
        //  stays with the AutoStory.
        rt.battle.shiny_watch = nullptr;
        rt.battle.shiny_ask = nullptr;
        rt.battle.shiny_seen = nullptr;
        rt.battle.catch_species.clear();
        rt.battle.catch_legendary = false;
        rt.battle.dex_species.clear();
        rt.battle.dex_all.clear();
        rt.battle.dex_extra.clear();
        rt.battle.scene_after = false;
        rt.memory = m_story->memory;
        //  (A level that grew before this session is not the AI's news.)
        rt.memory.level_up_seen = false;
        rt.team = m_story->team;
        rt.lead_type1 = m_story->lead_type1;
        rt.lead_type2 = m_story->lead_type2;
        rt.lead_fainted = m_story->lead_fainted;
        rt.flee_until_heal = m_story->flee_until_heal;
        rt.always_wild_run = m_story->always_wild_run;
        rt.bag_revives = m_story->bag_revives;
        rt.bag_restores = m_story->bag_restores;
        rt.x_items = m_story->x_items;
        rt.short_story = m_story->short_story;
        rt.short_team = m_story->short_team;
        rt.starter = m_story->starter;
        rt.has_dex = m_story->has_dex;
        rt.encounter_check = m_story->encounter_check;
        rt.trainer_check = m_story->trainer_check;
    }
    ~TakeOverState(){
        if (m_story == nullptr){
            return;
        }
        const bool level_up_seen = m_story->memory.level_up_seen;
        try{
            m_story->memory = m_rt.memory;
        }catch (...){}
        m_story->memory.level_up_seen = m_story->memory.level_up_seen || level_up_seen;
        m_story->lead_fainted = m_rt.lead_fainted;
        m_story->flee_until_heal = m_rt.flee_until_heal;
        m_story->battle.wild_run = m_rt.battle.wild_run;
        m_story->bag_revives = m_rt.bag_revives;
        m_story->bag_restores = m_rt.bag_restores;
        m_story->wild_battles += m_rt.wild_battles;
        m_story->trainer_battles += m_rt.trainer_battles;
        m_story->false_battles += m_rt.false_battles;
        m_story->steps += m_rt.steps;
    }
    TakeOverState(const TakeOverState&) = delete;
    void operator=(const TakeOverState&) = delete;

private:
    StoryRuntime* const m_story;
    StoryRuntime& m_rt;
};

}   //  namespace


ChatDeviationResult play_chat_deviation(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    AIPlaysAll::Twitch::Stream& stream, const AIPlaysAll::Twitch::TwitchStreamOption& option,
    const std::function<std::string(int64_t limit_ms)>& rescue_goal,
    AIPlaysAll::ClaudePlays::TakeoverOptions* takeover_options,
    const std::string& where,
    const StoryTakeOver* take_over
){
    namespace Twitch = AIPlaysAll::Twitch;
    ChatDeviationResult result;
    const std::optional<Twitch::Choice> choice = stream.waiting();
    if (!choice){
        return result;
    }
    //  The last check before Claude is asked (and paid): an idea that the
    //  rules forbid (a Master Ball, saving, selling ...) is refused here in
    //  the chat, without a request, a button or a reset. Not a rescue: its
    //  goal is the program's own.
    if (!rescue_goal){
        const Twitch::Rejection rejection = Twitch::rule_rejection(choice->idea);
        if (rejection != Twitch::Rejection::NONE){
            env.log("Twitch: the chat's deviation \"" + choice->idea + "\" is not allowed; the AI is not asked.", COLOR_ORANGE);
            result.note = "\"" + choice->idea + "\" is not allowed: " + Twitch::rejection_text(rejection) + " See !rules.";
            return result;
        }
    }
    //  (Before the chat hears that it starts, and bets on it.)
    const std::string unavailable = PlaySession::why_unavailable(context, true, true);
    if (!unavailable.empty()){
        env.log("Twitch: the deviation cannot be played: " + unavailable, COLOR_RED);
        result.note = "The AI is not available right now, so nothing was played.";
        return result;
    }
    const int64_t limit = stream.next_limit();
    stream.deviation_begins(limit);
    env.log(
        "Twitch: the chat's deviation starts: \"" + choice->idea + "\" (by " + choice->by + "), at most " +
        Twitch::clock_text(limit) + ".",
        COLOR_PURPLE
    );
    result.played = true;

    //  The deviation plays in a scope of its own, that the watch cancels at
    //  the end of its time: wherever Claude and the buttons are then.
    ProControllerContext sub(context);
    //  The streamer takes the controller with the keyboard: Claude waits
    //  (the detour's clock goes on). Only while the detour plays.
    std::optional<Plays::KeyboardTakeover> keyboard;
    if (takeover_options != nullptr){
        keyboard.emplace(env.console, env.console.system_session(), *takeover_options, true);
    }
    Plays::Takeover* const takeover = keyboard ? &keyboard->takeover() : nullptr;
    ActionLayer layer(sub);
    StoryRuntime rt(env.console, layer.context());
    rt.standalone = true;
    rt.segment_id = "Twitch deviation";
    rt.has_dex = true;
    rt.verify_walking = true;
    rt.save_after_heal = false;
    rt.catch_shinies = false;
    rt.party_order_final = true;
    rt.overlay_notes = true;

    Session session(env, layer.context(), rt);
    session.allow_save = false;
    //  A detour of the chat: every rule, whatever AI Plays has.
    session.rules = ClaudeRules::all();
    //  ... and the moves of the team stay as they are. (No step of a rescue is
    //  about teaching one.)
    session.field.keep_moves = true;
    session.overlay = true;
    session.external = false;
    session.enlarge = 2;
    std::vector<std::string> trail;
    session.trail = &trail;

    FrlgGame game(session, &layer, takeover);
    const TakeOverState state(take_over, rt);
    DetourHost host(session, stream, takeover, limit, (bool)rescue_goal, take_over);
    PlaySession::Setup setup = Plays::make_setup(game, option.MODEL);
    setup.viewers = true;
    PlaySession claude(std::move(setup));
    Plays::Limits limits;
    limits.max_actions = 300;
    limits.max_cost = option.MAX_COST;
    session.show("Chat deviation: " + choice->idea, COLOR_GREEN);

    {
        Twitch::DeviationWatch watch(sub, limit, [&stream]{
            return stream.stop_asked();
        });
        try{
            const std::string goal = rescue_goal ? rescue_goal(limit) : Twitch::deviation_goal(*choice, limit, where);
            const Plays::Ending ending = Plays::play(host, game, claude, goal, limits);
            env.log("Twitch: " + ending.summary, ending.reached ? COLOR_BLUE : COLOR_ORANGE);
            result.reached = ending.reached;
            result.untouched = ending.actions == 0 && (takeover == nullptr || takeover->takeovers() == 0);
            result.note = ending.failed
                ? std::string("The AI could not be reached.")
                : one_line(ending.summary, 200);
        }catch (OperationCancelledException&){
            if (context.cancelled()){
                throw;
            }
            result.timed_out = watch.timed_out();
            result.stopped = !result.timed_out;
            result.note = result.timed_out
                ? "The time of the detour is up."
                : "A moderator ended the detour.";
            env.log("Twitch: " + result.note, COLOR_ORANGE);
        }
    }
    //  What it cost, for the budget of the stream (also when it was cut off).
    stream.add_cost(claude.usage().for_budget(option.MAX_COST));
    result.trail = story_trail_words(trail);
    context.wait_for_all_requests();
    return result;
}


std::string story_trail_words(const std::vector<std::string>& calls){
    std::string words;
    size_t first = calls.size();
    while (first > 0 && calls.size() - first < 40 && words.size() + calls[first - 1].size() < 1400){
        first--;
        words = calls[first] + (words.empty() ? "" : "; ") + words;
    }
    return first == 0 ? words : "(...) " + words;
}

std::string story_rescue_goal(
    const std::string& where, const std::string& task, const std::string& failure, int64_t limit_ms
){
    std::string goal =
        "The program that plays this game by itself (the Auto Story) is stuck at " + where + ": one step fails "
        "again and again, also after its own recoveries and a retry from the save. It has played up to that "
        "step again. Do that one step for it, from where the player is now.\n" + task;
    if (!failure.empty()){
        goal += "What went wrong the last time (the program's words): \"" + one_line(failure, 400) + "\"\n";
    }
    goal +=
        "Call done with reached=true when that is done and the player is free to walk; if it cannot be done, "
        "call done with reached=false. "
        "Spend little: walk with the walk tool where you can, and look only when you need to.\n"
        "You have at most " + AIPlaysAll::Twitch::clock_text(limit_ms) + " (minutes:seconds); after that you "
        "are stopped wherever you are. Do not save the game, do not reset it, and do not open the console's "
        "menus (the program saves by itself).";
    return goal;
}

std::string story_detour_return_goal(
    const std::string& place, const std::string& facing, const std::string& trail, int64_t limit_ms
){
    std::string goal =
        "The chat's detour is over. The program that plays this game by itself (the Auto Story) paused in the "
        "middle of its path for it, and goes on from the exact tile where it paused. Walk the player back to "
        "that tile";
    if (!facing.empty()){
        goal += ", and face " + facing + " there (a short press of that direction turns the player)";
    }
    goal += ".\n";
    if (!place.empty()){
        //  The lines were written for the start of the detour, where the
        //  player stood on that tile (story_where_for_claude()).
        const std::string now = STORY_WHERE_NOW;
        goal += "About that tile (in these lines \"here\" and \"you are\" mean that tile, not where the player "
            "stands now):\n";
        goal += place.compare(0, now.size(), now) == 0 ? "Where it is" + place.substr(now.size()) : place;
    }
    if (!trail.empty()){
        goal += "What was done in the detour, in order (the tools that ran): " + one_line(trail, 1500) + "\n";
    }
    goal +=
        "Go back the way the detour came, each move the other way. Do not talk to anyone, do not "
        "pick anything up and do not take another way through a door on the way: the program's path still "
        "has those to do (a small tree, a cracked rock or a boulder that came back in the way is the exception: "
        "face it, press A and answer YES, as when it was cut, smashed or pushed). "
        "Call done with reached=true when the player stands on that tile, free to walk (the "
        "program checks it on the video and puts the last tiles right itself); if it cannot be done, call done "
        "with reached=false.\n"
        "You have at most " + AIPlaysAll::Twitch::clock_text(limit_ms) + " (minutes:seconds); after that you "
        "are stopped wherever you are. Do not save the game, do not reset it, and do not open the console's "
        "menus.";
    return goal;
}

StoryRescueResult play_story_rescue(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const std::string& goal, double max_cost, uint32_t max_actions, int64_t limit_ms,
    AIPlaysAll::ClaudePlays::TakeoverOptions* takeover_options,
    const std::string& title,
    const StoryTakeOver* take_over,
    bool viewers
){
    StoryRescueResult result;
    const std::string unavailable = PlaySession::why_unavailable(context, true, viewers);
    if (!unavailable.empty()){
        result.note = "The AI cannot play: " + unavailable;
        return result;
    }
    result.played = true;

    //  The rescue plays in a scope of its own, that the watch cancels at the
    //  end of its time: wherever Claude and the buttons are then.
    ProControllerContext sub(context);
    std::optional<Plays::KeyboardTakeover> keyboard;
    if (takeover_options != nullptr){
        keyboard.emplace(env.console, env.console.system_session(), *takeover_options, true);
    }
    Plays::Takeover* const takeover = keyboard ? &keyboard->takeover() : nullptr;
    ActionLayer layer(sub);
    StoryRuntime rt(env.console, layer.context());
    rt.standalone = true;
    rt.segment_id = title;
    rt.has_dex = true;
    rt.verify_walking = true;
    rt.save_after_heal = false;
    rt.catch_shinies = false;
    rt.party_order_final = true;
    rt.overlay_notes = true;

    Session session(env, layer.context(), rt);
    session.allow_save = false;
    //  Every rule (no releasing, selling, trading, options ...), and the team
    //  keeps its moves.
    session.rules = ClaudeRules::all();
    session.field.keep_moves = true;
    session.overlay = true;
    session.external = false;
    session.enlarge = 2;

    const TakeOverState state(take_over, rt);
    FrlgGame game(session, &layer, takeover);
    FrlgHost host(session, nullptr, takeover, take_over);
    //  The cheapest model: a rescue is a short walk, and its budget small.
    PlaySession::Setup setup = Plays::make_setup(game, Plays::Model::HAIKU);
    setup.viewers = viewers;
    PlaySession claude(std::move(setup));
    Plays::Limits limits;
    limits.max_actions = max_actions;
    limits.max_cost = max_cost;
    session.show(title, COLOR_GREEN);

    {
        AIPlaysAll::Twitch::DeviationWatch watch(sub, limit_ms, []{ return false; });
        try{
            const Plays::Ending ending = Plays::play(host, game, claude, goal, limits);
            env.log(title + ": " + ending.summary, ending.reached ? COLOR_BLUE : COLOR_ORANGE);
            result.reached = ending.reached;
            result.note = ending.failed
                ? std::string("The AI could not be reached.")
                : one_line(ending.summary, 200);
        }catch (OperationCancelledException&){
            if (context.cancelled()){
                throw;
            }
            result.timed_out = true;
            result.note = "The time of the rescue is up.";
            env.log(title + ": " + result.note, COLOR_ORANGE);
        }
    }
    const PlayUsage usage = claude.usage();
    result.cost_usd = usage.cost_usd;
    result.cost_known = usage.cost_known;
    result.for_budget = usage.for_budget(max_cost);
    context.wait_for_all_requests();
    return result;
}


namespace{

//  The host of a try of the AI comparison: the game's memory says how it stands.
class TrialHost : public FrlgHost{
public:
    TrialHost(Session& session, const AiTrialSetup& setup)
        : FrlgHost(session, nullptr)
        , m_context(session.context)
        , m_setup(setup)
    {}
    virtual void count(uint64_t actions, const PlayUsage& usage) override{
        FrlgHost::count(actions, usage);
        m_done = actions;
    }
    virtual std::string after_action(uint64_t, bool& reached) override{
        if (m_setup.guard){
            m_setup.guard();
        }
        switch (look(m_context)){
        case TrialCheck::NOT_YET:
            break;
        case TrialCheck::SOLVED:
            reached = true;
            return "The game's memory says that it is done.";
        case TrialCheck::LOST:
            return "The game's memory says that it cannot be done any more.";
        }
        return std::string();
    }
    uint64_t actions() const{ return m_done; }

    //  How it stands, and still a moment later: the game can be in the middle
    //  of moving its data.
    TrialCheck look(ProControllerContext& context) const{
        if (!m_setup.look){
            return TrialCheck::NOT_YET;
        }
        const TrialCheck first = m_setup.look(context);
        if (first == TrialCheck::NOT_YET){
            return first;
        }
        pbf_wait(context, 300ms);
        context.wait_for_all_requests();
        return m_setup.look(context) == first ? first : TrialCheck::NOT_YET;
    }

private:
    ProControllerContext& m_context;
    const AiTrialSetup& m_setup;
    uint64_t m_done = 0;
};

//  No button press goes to another game than the one of the comparison.
class TrialGame : public FrlgGame{
public:
    TrialGame(Session& session, ActionLayer& layer, const AiTrialSetup& setup)
        : FrlgGame(session, &layer, nullptr)
        , m_setup(setup)
    {}
    virtual PlayResult run(const PlayCall& call) override{
        if (m_setup.guard){
            m_setup.guard();
        }
        return FrlgGame::run(call);
    }

private:
    const AiTrialSetup& m_setup;
};

}   //  namespace

AiTrialResult play_ai_trial(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, const AiTrialSetup& setup
){
    using Plays::TryEnd;
    AiTrialResult result;

    //  As a rescue: in a scope of its own, that the watch cancels at the end of
    //  its time. Every try begins the same way, whatever was played before it.
    ProControllerContext sub(context);
    ActionLayer layer(sub);
    StoryRuntime rt(env.console, layer.context());
    rt.standalone = true;
    rt.segment_id = "AI Comparison";
    rt.has_dex = true;
    rt.verify_walking = true;
    rt.save_after_heal = false;
    rt.catch_shinies = false;
    rt.party_order_final = true;
    rt.overlay_notes = true;
    story_memory_reset();
    story_set_language(setup.language);

    Session session(env, layer.context(), rt);
    session.allow_save = false;
    session.rules = ClaudeRules::all();
    session.language = setup.language;
    session.overlay = true;
    session.external = false;
    //  (With all the help of AI Plays.)
    session.users_goal = true;
    session.enlarge = 2;

    TrialGame game(session, layer, setup);
    TrialHost host(session, setup);
    //  (The model named here is not used: "ai" goes first.)
    PlaySession::Setup play_setup = Plays::make_setup(game, Plays::Model::HAIKU);
    play_setup.ai = setup.ai;
    PlaySession ai(std::move(play_setup));
    Plays::Limits limits;
    limits.max_actions = setup.max_actions;
    limits.max_cost = setup.max_cost;
    session.show(setup.title, COLOR_GREEN);

    using Clock = std::chrono::steady_clock;
    const Clock::time_point started = Clock::now();
    bool says_done = false;
    {
        AIPlaysAll::Twitch::DeviationWatch watch(sub, setup.limit_ms, setup.other_game, setup.limit_ms);
        try{
            const Plays::Ending ending = Plays::play(host, game, ai, setup.goal, limits);
            env.log(setup.title + ": " + ending.summary, ending.reached ? COLOR_BLUE : COLOR_ORANGE);
            result.note = one_line(ending.words, 600);
            result.thinking_seconds = ending.timing.thinking_seconds;
            result.turns = ending.timing.turns;
            says_done = ending.reached;
            switch (ending.cause){
            case Plays::Ending::Cause::DONE:        result.end = ending.reached ? TryEnd::WRONG_DONE : TryEnd::GAVE_UP; break;
            case Plays::Ending::Cause::HOST:        result.end = ending.reached ? TryEnd::SOLVED : TryEnd::LOST; break;
            case Plays::Ending::Cause::ACTIONS:     result.end = TryEnd::ACTIONS; break;
            case Plays::Ending::Cause::COST:        result.end = TryEnd::COST; break;
            case Plays::Ending::Cause::AI_STOPPED:  result.end = ending.reached ? TryEnd::WRONG_DONE : TryEnd::GAVE_UP; break;
            case Plays::Ending::Cause::FAILED:      result.end = TryEnd::NOT_PLAYED; break;
            }
        }catch (OperationCancelledException&){
            if (context.cancelled()){
                throw;
            }
            if (setup.guard){
                setup.guard();
            }
            result.end = TryEnd::TIME;
            result.note = "The time of this try is up.";
            env.log(setup.title + ": " + result.note, COLOR_ORANGE);
        }
    }
    result.seconds = std::chrono::duration<double>(Clock::now() - started).count();
    result.actions = host.actions();
    //  A request that is still under way costs money as well.
    ai.stop(context);
    result.usage = ai.usage();

    //  The game gets to rest (a text that closes, a door), and has the last word.
    context.wait_for_all_requests();
    pbf_wait(context, 2000ms);
    context.wait_for_all_requests();
    if (!setup.look){
        if (says_done){
            result.end = TryEnd::SOLVED;
        }
    }else if (result.end != TryEnd::SOLVED && result.end != TryEnd::LOST){
        switch (host.look(context)){
        case TrialCheck::NOT_YET:   break;
        case TrialCheck::SOLVED:    result.end = TryEnd::SOLVED; break;
        case TrialCheck::LOST:      result.end = TryEnd::LOST; break;
        }
    }
    return result;
}



}
}
}
