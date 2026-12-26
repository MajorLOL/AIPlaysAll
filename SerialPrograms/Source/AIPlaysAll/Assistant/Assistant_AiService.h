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

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


enum class AiService{
    CLAUDE,         //  Claude, at Anthropic's own API (the default).
    OPENAI,         //  GPT, at OpenAI's own API (Assistant_OpenAi.h).
    OPENROUTER,     //  Nearly every AI, at https://openrouter.ai (Assistant_OpenRouter.h).
    LOCAL,          //  A model of the user's own, or one at an address they entered.
    NOT_KNOWN,      //  One that a later version of the program can ask, and this one cannot.
};

//  What a request is for.
enum class AiUse{
    CHAT,           //  The chat of the panel.
    PLAY,           //  All that plays or watches a game: AI Plays, the rescue, the
                    //  detours of the chat, the commentary, the look at a running program.
};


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
