/*  AIPlaysAll Assistant: AI services
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The services that the program can ask, and what it knows of a model of
 *  theirs. The user chooses one for everything and, if they like, another one
 *  for what plays. The program never goes from one to another by itself: that
 *  could cost money somewhere the user did not choose.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Assistant_AiService_H
#define PokemonAutomation_AIPlaysAll_Assistant_AiService_H

#include <QString>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


enum class AiService{
    CLAUDE,         //  Claude, at Anthropic's own API (the default).
    OPENAI,         //  GPT, at OpenAI's own API (Assistant_OpenAi.h).
    CHATGPT,        //  The same, on the user's ChatGPT plan (Assistant_ChatGpt.h).
    OPENROUTER,     //  Nearly every AI, at https://openrouter.ai (Assistant_OpenRouter.h).
    LOCAL,          //  A model of the user's own, or one at an address they entered.
    NOT_KNOWN,      //  One that a later version of the program can ask, and this one cannot.
};

//  What a request is for.
enum class AiUse{
    CHAT,           //  The chat of the panel.
    PLAY,           //  All that plays or watches a game: AI Plays, the rescue, the
                    //  commentary, the look at a running program.
    VIEWERS,        //  What the viewers of the stream start: the detours of the chat,
                    //  and an answer to one of them. The one that plays does it, as
                    //  long as its service allows that (see serves()).
};


//  Whether a service may be asked for that: a ChatGPT plan is for its user alone
//  (OpenAI's terms), not for what somebody else starts.
inline bool serves(AiService service, AiUse use){
    return service != AiService::CHATGPT || use != AiUse::VIEWERS;
}


//  What a model costs and what it can do, as far as it is known.
struct ModelFacts{
    //  US dollars for a million tokens. 0: free. Negative: not known.
    double input_usd = -1;
    double output_usd = -1;
    //  Of what the service still had from the request before. Negative: as
    //  input_usd.
    double cache_read_usd = -1;
    double cache_write_usd = -1;
    //  Tokens. 0: not known.
    int context = 0;
    int max_output = 0;
    //  A request that sends more than so many tokens costs so many times as
    //  much, for what it sends and for what it writes. 0: no such rule.
    int long_tokens = 0;
    double long_input = 1;
    double long_output = 1;
    //  It costs a part of what the user's plan allows, not money by the token.
    bool on_plan = false;
    //  Not empty: the price is not known, and this is that of the model with this
    //  name.
    QString counted_like;
    //  It sees pictures.
    bool pictures = true;
    //  It thinks before it answers, and can be told how much.
    bool effort = false;
};



}
}
}
#endif
