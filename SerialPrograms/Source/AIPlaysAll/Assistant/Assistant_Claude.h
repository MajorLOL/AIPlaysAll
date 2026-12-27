/*  AIPlaysAll Assistant: Claude API
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  One request to the Messages API of Claude, with the answer read as it
 *  streams in. Written against the API as documented in November 2026
 *  (https://platform.claude.com/docs/en/api/overview, version 2026-10-21):
 *
 *  -   The answer's blocks are kept exactly as the API sent them. The API
 *      checks the thinking blocks of an answer when they are sent back with
 *      the results of tools, and refuses changed ones.
 *  -   No sampling parameters and no forced tool choice: the current models
 *      refuse them.
 *  -   The request asks for automatic prompt caching: what a conversation
 *      repeats (the instructions, the tools, the earlier messages) is then
 *      billed at a fraction of the price.
 *  -   A conversation goes to the API once: after that each request sends only
 *      what is new (see MessageThread).
 *  -   What Claude notes between two tool calls counts as text of the answer,
 *      also from the models that put it in a thinking block (see
 *      Models::NOTES_IN_THINKING). The thinking itself stays hidden.
 *
 *  What a request cost is counted from the answer's usage numbers.
 *
 *  The key goes in the header "x-api-key" (the API's first way, and still
 *  taken next to "Authorization: Bearer"). A key that was not made for one
 *  workspace has to name the workspace with each request, in the header
 *  "anthropic-workspace-id": the user enters its ID in the settings then.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Assistant_Claude_H
#define PokemonAutomation_AIPlaysAll_Assistant_Claude_H

#include <functional>
#include <map>
#include <memory>
#include <vector>
#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include "Assistant_AiService.h"
#include "Assistant_Http.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


//  Tokens used, and what they cost at the public prices (an estimate: the
//  bill is Anthropic's).
struct Usage{
    qint64 input = 0;           //  Read at the full price.
    qint64 cache_write = 0;     //  Read and stored for the next request.
    qint64 cache_read = 0;      //  Taken from the cache.
    qint64 output = 0;          //  Written, thinking included.
    qint64 requests = 0;
    qint64 sent = 0;            //  Bytes: the pictures are most of them.
    double cost_usd = 0;
    //  False once a request was counted whose model has no known price.
    bool cost_known = true;

    void add(const Usage& other);
    qint64 tokens() const{ return input + cache_write + cache_read + output; }
    //  What the last request sent: how large the conversation is by now.
    qint64 prompt() const{ return input + cache_write + cache_read; }
};

//  The price of one request in US dollars, at the public prices of
//  December 2026. A version of Claude that is not known here is counted at the
//  price of its line ("claude-sonnet-..."), or else at the highest price there
//  is: a limit in dollars then still ends what it has to end. False for a
//  model of someone else.
bool estimate_cost(
    const QString& model,
    qint64 input, qint64 cache_write, qint64 cache_read, qint64 output,
    double& usd
);

//  "12.4k tokens, about $0.03" (or without the price).
QString usage_text(const Usage& usage);


struct ModelChoice{
    QString id;         //  As the API wants it: "claude-sonnet-5-6".
    QString name;       //  "Claude Sonnet 5.6"
    QString line;       //  "opus", "sonnet", "haiku", "fable"... or empty.
    //  Not of a model of Claude (Assistant_Models.h) or of the user's own.
    ModelFacts facts{};
};

//  The models offered before the API was asked for its list.
const std::vector<ModelChoice>& known_models();

//  One line on what a model is good for here. Empty if not known.
QString model_hint(const QString& model);


//  A conversation that the API keeps for a few minutes (a "message thread",
//  beta: https://platform.claude.com/docs/en/build-with-claude/message-threads).
//  Each next request then sends only what is new, instead of the whole
//  conversation with all its pictures once more. What Claude sees and what it
//  costs stay the same.
//
//  Whoever has a conversation keeps one of these with it, and gives it with
//  each request next to the whole conversation. The client sends the part that
//  the API does not have yet; when the API cannot go on (it keeps a thread for
//  some five minutes), the client sends everything once more by itself.
class MessageThread{
public:
    //  The messages so far were changed: all of them have to go again.
    void forget(){ m_answer.clear(); }
    //  The next request can send only what is new.
    bool active() const{ return !m_answer.isEmpty() && !m_off; }

private:
    friend class ClaudeClient;
    //  The answer that the next request goes on from. Empty: there is none.
    QString m_answer;
    //  How many messages the API has, that answer included.
    qsizetype m_messages = 0;
    //  One of them has a picture.
    bool m_pictures = false;
    //  What has to stay the same for every request of a thread.
    QByteArray m_fixed;
    //  The API had lost the conversation, and just got all of it again.
    bool m_replayed = false;
    //  The API does not keep this conversation: each request sends all of it.
    bool m_off = false;
};


//  A model that is not Claude at Anthropic: one at OpenAI (Assistant_OpenAi.h,
//  and on a ChatGPT plan Assistant_ChatGpt.h) or at OpenRouter (Assistant_OpenRouter.h), or one at a server of the user's
//  own. All but OpenAI speak the Messages API of Claude, at an address of their
//  own.
//  Whatever the program asks for then goes to that model, under that model's
//  name; the model of a request (a Claude model) is not used. Nothing goes to
//  Anthropic.
//
//  A server of the user's own: Ollama 0.14 and later, LM Studio 0.4.1 and
//  later, llama.cpp's server since December 2025, each at
//  "<address>/v1/messages". The address can also be one on the internet: a
//  service that sells such a model.
//
//  What it costs is counted at its price, and it is held to the limits of the
//  settings like Claude is.
struct OtherModel : public ModelFacts{
    //  CLAUDE: there is no other model, Claude answers.
    AiService service = AiService::CLAUDE;
    //  As normalize_local_url() gives it.
    QString base_url;
    //  The model's name there ("qwen3-vl:8b", "openai/gpt-6.2-sol"...).
    QString model;
    //  How it is called for the user. Empty: as "model".
    QString name;
    //  A local model: only if the server asks for one. Empty: a stand-in is
    //  sent. ChatGPT: the token of the sign-in, which each request asks for once
    //  more (ClaudeClient::set_token_source()).
    QString key;

    //  The user chose it.
    bool active() const{ return service != AiService::CLAUDE; }
    //  And everything that it needs is there. A request to one that is not
    //  ready fails: it never goes to Claude instead.
    bool ready() const;
    const QString& shown_name() const{ return name.isEmpty() ? model : name; }

    enum class Price{
        FREE,       //  It costs nothing, or runs on the user's own network.
        KNOWN,      //  As filled in, or as the service lists it.
        UNKNOWN,    //  Somewhere else, and nothing (or half of it) is known.
    };
    Price price() const;
    //  What tokens cost at that price. 0 unless it is known.
    double cost(const Usage& used) const;
};

//  What to tell the user about one that is not ready().
QString not_ready_text(const OtherModel& model);
//  And about one that sees no pictures, where it has to look at a game.
QString no_pictures_text(const OtherModel& model);
//  And where its service may not be asked for that: see serves().
QString not_for_viewers_text();


struct ClaudeRequest{
    QString model;
    //  The most the answer may be, thinking included.
    int max_tokens = 16000;
    QString system;
    QJsonArray tools;       //  As the API wants them.
    QJsonArray messages;    //  As the API wants them.
    //  "low", "medium", "high"... Empty: the model's own default.
    QString effort;
    //  Of a conversation that only grows. Empty: the API keeps nothing.
    std::shared_ptr<MessageThread> thread;
    //  Which of the user's choices answers.
    AiUse use = AiUse::CHAT;
    //  This one instead, whatever the user chose: for a test of it.
    std::shared_ptr<const OtherModel> ask;
};

struct ClaudeReply{
    bool ok = false;

    //  With an answer:
    QString stop_reason;
    //  The blocks of the answer, as they have to go back to the API.
    QJsonArray content;
    //  Tool calls whose input did not arrive as valid JSON (their ids).
    //  Their "input" is empty in "content".
    QStringList broken_tool_calls;
    QString model;

    //  Without one:
    int status = 0;             //  The HTTP status, 0 without an answer.
    QString error_type;         //  The API's, or "network".
    QString error_message;      //  For the user.

    //  Of all tries together.
    Usage usage;
};


//  What to tell the user about an error of the API. "workspace_named": the
//  request named a workspace (see ClaudeClient). (Also for the tests.)
QString api_error_text(
    const QString& type, int status, const QString& message, const QString& error_code,
    bool workspace_named
);


//  The answer of the API as it streams in (server-sent events), put back
//  together into its blocks.
class MessageStream{
public:
    std::function<void(const QString& text)> on_text;
    std::function<void(const QString& name)> on_tool;
    //  The request asked for what Claude notes between two tool calls: a
    //  thinking block with a text is such a note then, and goes to on_text as a
    //  paragraph of its own. (Never set it for another model than Claude: its
    //  thinking blocks have the whole thinking.)
    bool notes_in_thinking = false;

    void feed(const QByteArray& piece);
    //  No more pieces come.
    void finish();

    //  Anything of an answer came in.
    bool started() const{ return m_started; }
    //  The answer came in to its end.
    bool complete() const{ return m_complete; }
    //  The API reported an error in the stream.
    bool failed() const{ return m_failed; }
    const QString& error_type() const{ return m_error_type; }
    const QString& error_message() const{ return m_error_message; }
    //  OpenRouter says with a number what went wrong, as in the status of an
    //  answer. 0: there is none.
    int error_status() const{ return m_error_status; }

    const QString& stop_reason() const{ return m_stop_reason; }
    const QString& model() const{ return m_model; }
    //  The answer's own id ("msg_...").
    const QString& id() const{ return m_id; }
    QJsonArray content() const;
    QStringList broken_tool_calls() const{ return m_broken_tool_calls; }
    //  Tokens only: no price.
    Usage usage() const{ return m_usage; }
    //  The same of an answer that is stopped halfway. How much was written only
    //  comes at its end: until then some four characters are counted as a token.
    Usage usage_so_far() const;
    //  What the service itself says that the answer cost, in US dollars.
    //  Negative: it does not say.
    double reported_usd() const{ return m_reported_usd; }

private:
    struct Block{
        bool present = false;
        bool closed = false;
        QJsonObject object;
        QString text;           //  Of a text or a thinking block.
        QString signature;
        QByteArray input_json;
        QJsonArray citations;
        bool has_citations = false;
    };

    void handle_line(const QByteArray& line);
    void handle_event(const QByteArray& name, const QByteArray& data);
    void read_usage(const QJsonObject& usage);
    void close_block(Block& block);
    void tell(const QString& text, bool note);
    void tell_note(const Block& block);
    Block& block_at(int index);

private:
    QByteArray m_buffer;
    QByteArray m_event_name;
    QByteArray m_event_data;
    bool m_event_has_data = false;

    std::vector<Block> m_blocks;
    //  Something went to on_text, and the last of it was a note.
    bool m_told = false;
    bool m_told_note = false;
    bool m_started = false;
    bool m_complete = false;
    bool m_failed = false;
    QString m_error_type;
    QString m_error_message;
    int m_error_status = 0;
    QString m_stop_reason;
    QString m_model;
    QString m_id;
    QStringList m_broken_tool_calls;
    Usage m_usage;
    double m_reported_usd = -1;
};


struct ClaudeEvents{
    //  More text of the answer.
    std::function<void(const QString& text)> text;
    //  The answer starts over (a new try): forget its text so far.
    std::function<void()> restart;
    //  Claude starts to call a tool.
    std::function<void(const QString& name)> tool;
    //  What the client waits for ("The API is busy. Trying again in 6 s").
    //  Empty: nothing special any more.
    std::function<void(const QString& what)> status;
    //  The call was aborted: what it used, as far as that is known. (What came
    //  in is paid for, and nobody gets a reply that says so.)
    std::function<void(const Usage& used)> broken_off;
};


//  Whether an address is this computer or one of the user's own network: by
//  its form (localhost, a private address, a name without a dot or one that
//  ends in ".local"), without asking the network.
bool on_own_network(const QString& base_url);

//  An address as the user may enter it ("localhost:11434",
//  "http://127.0.0.1:1234/v1/") as the base the paths go after
//  ("http://localhost:11434"). Without "http://" or "https://" in front it is
//  http on the user's own network and https elsewhere. Empty if it is not an
//  address.
QString normalize_local_url(const QString& entered);

//  What to tell the user about an error of a local model's server.
//  "base_url": where it was asked. (Also for the tests.)
QString local_error_text(const QString& type, int status, const QString& message, const QString& base_url);


//  A conversation without what the AI thought: all of it, as a service takes a
//  conversation without any, not one with some left out.
QJsonArray without_thinking(const QJsonArray& messages);


class ClaudeClient{
public:
    //  Asked for the key at each request, so that a key the user just
    //  entered is used at once.
    using KeySource = std::function<QString()>;

    //  "workspace": the ID of the workspace of the API to run in
    //  ("wrkspc_..."), asked for at each request like the key. For a key
    //  that was not made for one workspace. No source, or an empty ID: no
    //  workspace is named.
    ClaudeClient(HttpTransport& transport, KeySource key, KeySource workspace = KeySource());
    ~ClaudeClient();

    //  One request, with new tries where they can help (the API is busy,
    //  the connection broke). "done" is called once, from the event loop,
    //  unless the returned call is aborted first.
    std::shared_ptr<HttpCall> send(
        const ClaudeRequest& request,
        ClaudeEvents events,
        std::function<void(const ClaudeReply& reply)> done
    );

    //  The models the key can use, the newest of each line first. Costs no
    //  tokens: also the test of a key. An empty error: it worked.
    std::shared_ptr<HttpCall> list_models(
        std::function<void(const std::vector<ModelChoice>& models, const QString& error)> done
    ){
        return list_models(OtherModel(), std::move(done));
    }
    //  Of a local model: the models that its server has (their names as ids),
    //  in the server's order. (Those of OpenRouter: Assistant_OpenRouter.h.)
    std::shared_ptr<HttpCall> list_models(
        const OtherModel& local,
        std::function<void(const std::vector<ModelChoice>& models, const QString& error)> done
    );

    //  The request's body, as it is sent. (Also for the tests.)
    QByteArray request_body(const ClaudeRequest& request) const;
    //  The same, for that model (not active: for Claude).
    QByteArray request_body(const ClaudeRequest& request, const OtherModel& other) const;
    //  The headers of a request to Claude, as they are sent now. (Also for the
    //  tests.)
    std::vector<HttpHeader> request_headers() const;
    //  Of a request to that model (not active: to Claude), with what this
    //  request needs.
    std::vector<HttpHeader> request_headers(const ClaudeRequest& request, const OtherModel& other) const;

    //  Another model instead of Claude (see OtherModel), asked for at each
    //  request. No source, or one that is not active: Claude.
    void set_other_model(std::function<OtherModel(AiUse use)> source){
        m_other = std::move(source);
    }
    //  As its source gives it now.
    OtherModel other_model(AiUse use) const;
    //  Where the token of a request on a ChatGPT plan comes from
    //  (ChatGptTokens::get()): each lasts an hour. "refused": one that OpenAI did
    //  not take.
    using TokenDone = std::function<void(const QString& token, const QString& error, bool busy)>;
    using TokenSource = std::function<void(const QString& refused, TokenDone done)>;
    void set_token_source(TokenSource source){ m_tokens = std::move(source); }
    //  Who answers a request for that model of Claude now: that model, or the
    //  other one (with its address). What one of them thought cannot go to
    //  another: a conversation that moves goes on without it (Agent).
    QString answers(const QString& model, AiUse use) const;
    //  The same for a request that names who answers (ClaudeRequest::ask).
    static QString answers(const QString& model, const OtherModel& other){
        return other.active() ? refused_by(other) : model;
    }

    //  Times between tries: 0 for the tests.
    void set_retry_scale(double scale){ m_retry_scale = scale; }

    //  What Claude may cost across requests (Assistant_Budget.h): "check" is
    //  asked before each try, and a text from it ends the request with that
    //  text instead (error type "budget"); "spent" is told what each try
    //  that got an answer used. Either may be empty.
    void set_spending(std::function<QString()> check, std::function<void(const Usage& used)> spent){
        m_spend_check = std::move(check);
        m_spend_record = std::move(spent);
    }

private:
    class Operation;
    friend class Operation;

    //  As their sources give them now.
    QString current_key() const;
    QString current_workspace() const;
    //  This request asks for the notes between the tool calls.
    bool asks_for_notes(const ClaudeRequest& request, const OtherModel& other) const;

    //  What a request does with the thread of its conversation.
    enum class ThreadUse{
        NONE,           //  Nothing: it sends everything, and the API keeps nothing.
        CREATE,         //  It sends everything, for the API to keep.
        CONTINUE,       //  It sends what the API does not have yet.
    };
    ThreadUse thread_use(const ClaudeRequest& request, const OtherModel& other) const;
    //  The body without the messages.
    QJsonObject request_frame(const ClaudeRequest& request, const OtherModel& other) const;
    //  What has to stay the same for every request of a thread.
    QByteArray thread_fixed(const ClaudeRequest& request, const OtherModel& other) const;

    //  What an API turned out not to take (see send()): left out from then on.
    struct Refused{
        bool auto_cache = false;
        bool effort = false;
        bool notes = false;
        bool version = false;
        bool thinking = false;
        //  A model that was free when it was chosen, and costs money now.
        bool charged = false;
    };
    //  Apart for Claude's API and for each model of OpenRouter.
    static QString refused_by(const OtherModel& other);
    Refused refused(const OtherModel& other) const;

    HttpTransport& m_transport;
    KeySource m_key;
    KeySource m_workspace;
    double m_retry_scale = 1.0;
    std::function<QString()> m_spend_check;
    std::function<void(const Usage& used)> m_spend_record;
    std::function<OtherModel(AiUse use)> m_other;
    TokenSource m_tokens;
    std::map<QString, Refused> m_refused;
    //  Set when the client is gone: operations still on their way stop.
    std::shared_ptr<bool> m_alive;
};



}
}
}
#endif
