/*  AIPlaysAll Assistant: Play
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  For a program of a game in which Claude decides what to do. The program
 *  offers what it can do as tools (look at the screen, press buttons, a
 *  whole battle the way another program fights it); Claude calls them; the
 *  program runs each call on the console and says what came of it. The
 *  more a tool does by itself, the fewer tokens a session costs.
 *
 *  The conversation is of the panel's kind (Assistant_Agent.h), with the
 *  user's key and the panel's connection, and is held in the thread of the
 *  interface. The program runs in its own thread: it waits here for the
 *  next call, runs it, and hands back what came of it.
 *
 *  No Qt in this header: programs of the games include it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Assistant_Play_H
#define PokemonAutomation_AIPlaysAll_Assistant_Play_H

#include <stdint.h>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace PokemonAutomation{

class CancellableScope;
class ImageViewRGB32;

namespace AIPlaysAll{
namespace Assistant{

//  Assistant_AiService.h, which has Qt.
enum class AiService;


//  Something the program can do for Claude.
struct PlayTool{
    std::string name;
    //  For Claude: what it does, when to use it, what comes back.
    std::string description;
    //  The JSON schema of its input (an object).
    std::string input_schema;
    //  It only looks: nothing is pressed. An AI program of the user's own is
    //  told (Assistant_McpServer), and may then not ask first, or call several
    //  at once. So not a tool that waits: what comes after it would come first.
    bool only_looks = false;
};

//  Claude asks for a tool.
struct PlayCall{
    std::string id;
    std::string name;
    //  JSON: an object, as the tool's schema says.
    std::string input;
};

//  What came of a call.
struct PlayResult{
    std::string text;
    bool is_error = false;
    //  A picture that goes with the text: the bytes of a PNG or of a JPEG,
    //  as play_picture() packs them. Empty: none.
    std::string image;
};

//  What comes next in the conversation.
struct PlayEvent{
    enum class Kind{
        CALL,       //  Claude calls a tool: run it, then finish() it.
        ANSWERED,   //  Claude ended its turn without a call.
        CUT_OFF,    //  Its answer was as long as an answer may be.
        REFUSED,    //  Claude declined to go on.
        FAILED,     //  The API was not reached or refused the request.
    };
    Kind kind = Kind::FAILED;
    PlayCall call;
    //  For CALL: how many calls of the same answer come after this one.
    size_t calls_left = 0;
    //  What Claude wrote since the last event.
    std::string said;
    //  For REFUSED and FAILED: why, for the user.
    std::string message;
};

//  What a session used so far, all its conversations together.
struct PlayUsage{
    uint64_t requests = 0;
    uint64_t tokens = 0;
    //  Of the requests: the pictures are most of them.
    uint64_t sent_bytes = 0;
    //  At Anthropic's public prices, or at the price that the user filled in
    //  for another model: an estimate. cost_known is false when some of the
    //  requests went to a model without a price: those are not in cost_usd.
    double cost_usd = 0;
    bool cost_known = true;
    //  What it counts for in a budget: with an unknown price, the most that it
    //  was allowed to cost, or a budget would never end.
    double for_budget(double most) const{
        return cost_known || requests == 0 || cost_usd > most ? cost_usd : most;
    }
    //  How large the conversation that goes on is: the tokens its last
    //  request sent.
    uint64_t conversation_tokens = 0;
};


//  How a picture for Claude is packed. PNG keeps every pixel: small for a
//  game that draws few pixels in few colors. JPEG is a tenth of that for
//  the picture of a 3D game, and a conversation sends its pictures again
//  with every request.
enum class PlayPictureFormat{
    PNG,
    JPEG,
};

//  A picture of the game as it goes to Claude: scaled to "width" x "height"
//  (each pixel the average of what it stands for), every pixel then
//  enlarged to a square of "enlarge" pixels a side, and packed. For a game
//  that draws few pixels, its own size and a whole number keep the picture
//  sharp and the file small. As a PNG if it cannot be packed as a JPEG.
//  Empty if there is no picture.
std::string play_picture(
    const ImageViewRGB32& screen, int width, int height, int enlarge = 1,
    PlayPictureFormat format = PlayPictureFormat::PNG
);


//  A part of the screen, as fractions of its width and height. The names are
//  the ones the "look" of AI Plays uses, and the chat uses them for
//  "look_at_game".
struct LookArea{
    const char* name;
    double x;
    double y;
    double width;
    double height;
};
//  The area with this name ("full", "top", "bottom", "left", "right",
//  "center", "top-left", "top-right", "bottom-left", "bottom-right"), in any
//  case. Null if there is none.
const LookArea* find_look_area(const std::string& name);
//  The names, separated by commas, for a message.
std::string look_area_names();

//  The picture of an area of one frame as it goes to Claude, as a JPEG (a PNG
//  where Qt cannot pack one): the whole screen is "width" pixels wide, a part
//  of it at twice the detail, never wider than the frame itself, and the
//  height follows. The size of the picture goes to "picture_width" and
//  "picture_height" (when given; 0 without a picture). Empty if there is no
//  frame.
std::string look_picture(const ImageViewRGB32& frame, const LookArea& area, int width, int* picture_width = nullptr, int* picture_height = nullptr);


//  One AI, by its service and its model: for a program that lets several of
//  them play, whichever the user chose for what plays.
struct PlayAi{
    //  (The first one: Claude.)
    AiService service{};
    //  As the service names it ("claude-haiku-5-5", "openai/gpt-6.2-sol").
    //  Empty: the one that the settings have for that service (not for Claude).
    std::string model;

    bool operator==(const PlayAi& other) const = default;
};

//  What the program knows of such an AI.
struct PlayAiFacts{
    //  With the model filled in.
    PlayAi ai;
    //  For the user: "Claude Haiku 5.5".
    std::string name;
    //  Not empty: it cannot play now, and why (for the user).
    std::string why_not;

    enum class Price{
        FREE,       //  It runs on the user's own network, or costs nothing.
        PLAN,       //  It uses a part of what the user's ChatGPT plan allows.
        KNOWN,
        UNKNOWN,
    };
    Price price = Price::UNKNOWN;
    //  UNKNOWN, but what it uses is counted at the price of a model like it: a
    //  limit on the cost holds, roughly.
    bool estimated = false;
};


class PlaySession{
public:
    struct Setup{
        //  As the API names it: "claude-haiku-5-5".
        std::string model;
        //  This AI answers, whatever the user chose. "model" is not used then.
        std::optional<PlayAi> ai;
        //  "low", "medium", "high". Empty: the model's own.
        std::string effort = "low";
        //  Claude's instructions and tools: the same for the whole session.
        std::string system;
        std::vector<PlayTool> tools;
        //  The most one answer may be, in tokens.
        int max_tokens = 4000;
        //  What viewers of the stream started (AiUse::VIEWERS).
        bool viewers = false;
    };

    //  Why Claude cannot play right now (no key yet), for the user. Empty
    //  if it can. Throws as "scope" does once the program is stopped.
    //  "pictures": it is going to get pictures of the game. "viewers": as in
    //  the Setup.
    static std::string why_unavailable(CancellableScope& scope, bool pictures = true, bool viewers = false);

    //  Who answers when that model of Claude is asked for: that model, or the
    //  other AI that the user chose. For the log. Throws like the one above.
    static std::string who_answers(CancellableScope& scope, const std::string& model);

    //  What is known of that AI, and whether it can play (with pictures of the
    //  game). It may ask the service for its list of models first, which costs
    //  nothing. Throws like the ones above.
    static PlayAiFacts look_up(CancellableScope& scope, const PlayAi& ai);

    explicit PlaySession(Setup setup);
    ~PlaySession();
    PlaySession(const PlaySession&) = delete;
    void operator=(const PlaySession&) = delete;

    //  A new conversation that starts with this message. One that goes on
    //  is dropped, with a call that waits for its result.
    void start(const std::string& message);
    //  After ANSWERED or CUT_OFF: the conversation goes on with this.
    void say(const std::string& message);
    //  After FAILED: the same request once more.
    void retry();

    //  Waits for what comes next. Throws as "scope" does once the program
    //  is stopped.
    PlayEvent wait(CancellableScope& scope);
    //  What came of the call that wait() handed out.
    void finish(const PlayCall& call, PlayResult result);
    //  Breaks off the request that is under way, if there is one, and counts
    //  what it used in usage(). Throws as "scope" does.
    void stop(CancellableScope& scope);

    PlayUsage usage() const;

private:
    struct Shared;
    std::shared_ptr<Shared> m_shared;
};



}
}
}
#endif
