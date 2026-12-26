/*  AIPlaysAll Assistant: Sign In with ChatGPT
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  GPT on the user's own ChatGPT plan (Plus or Pro) instead of on credit that
 *  is bought at OpenAI: "Sign in with ChatGPT" for open-source programs
 *  (https://developers.openai.com/siwc/token-sharing-open-source). The user
 *  signs in with the browser (Assistant_BrowserLogin.h), and the program gets
 *  a token that lasts an hour and one that gets the next. The requests are
 *  those of Assistant_OpenAi.h, with a few differences that are here.
 *
 *  OpenAI's terms let the plan be used by the user alone: what somebody else
 *  starts (a vote or a question of a viewer of the stream) does not go there
 *  (AiUse::VIEWERS).
 *
 *  Written after OpenAI's own documentation of 23 December 2026, when this was
 *  a preview. It was not tried with a real account yet: the build machine has
 *  none.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Assistant_ChatGpt_H
#define PokemonAutomation_AIPlaysAll_Assistant_ChatGpt_H

#include <functional>
#include <memory>
#include <vector>
#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QUrl>
#include "Assistant_AiService.h"
#include "Assistant_Claude.h"
#include "Assistant_Http.h"
#include "Assistant_Settings.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


//  Where the user sees how much of the plan is used.
inline constexpr const char* CHATGPT_USAGE_URL = "https://chatgpt.com/settings/usage";


//  The user's account, kept with the keys as one text (Secret::CHATGPT_ACCOUNT).
struct ChatGptAccount{
    //  The name of this installation for OpenAI: made once, and no secret.
    QString host;
    //  The name that OpenAI gave this installation at the first sign-in. It goes
    //  with one account, and stays when the user signs out.
    QString client;
    //  Which account that is, and how it is shown (the e-mail address).
    QString user;
    QString name;
    //  Empty: signed out.
    QString access;
    QString refresh;
    //  When "access" ends, in seconds since 1970.
    qint64 expires = 0;

    bool signed_in() const{ return !access.isEmpty(); }
    void sign_out();

    static ChatGptAccount read(const QString& text);
    QString text() const;
};

//  Reads what the token endpoint gave into "account": of a sign-in (with its
//  "nonce") or of a new token (null). "now": seconds since 1970. An empty
//  answer: it is fine. (Also for the tests.)
QString read_chatgpt_tokens(const QByteArray& body, qint64 now, const QByteArray* nonce, ChatGptAccount& account);


//  Its models, in the order OpenAI gives them. (Also for the tests.)
std::vector<ModelChoice> read_chatgpt_models(const QByteArray& body);
//  The same, from OpenAI itself. "refused": the token is not good (any more).
std::shared_ptr<HttpCall> list_chatgpt_models(
    HttpTransport& transport, const QString& token,
    std::function<void(const std::vector<ModelChoice>& models, const QString& error, bool refused)> done
);

//  openai_request(), without what the plan does not take, and with the tools in
//  a group, as it wants them.
QJsonObject chatgpt_request(const QJsonObject& body);
//  What to tell the user about an error. (Also for the tests.)
QString chatgpt_error_text(const QString& type, const QString& message, const QString& code);


//  Signing in with the browser.
class ChatGptLogin{
public:
    //  "before": what was kept of this installation, of who signed out for one.
    //  "done" is called once, with the account or with the reason there is none.
    ChatGptLogin(
        HttpTransport& transport, const ChatGptAccount& before,
        std::function<void(const ChatGptAccount& account, const QString& error)> done
    );
    ~ChatGptLogin();
    ChatGptLogin(const ChatGptLogin&) = delete;
    void operator=(const ChatGptLogin&) = delete;

    //  Waits for the browser from now on. The page to open in it, or empty
    //  when the program cannot wait here.
    QUrl start();

private:
    struct Shared;
    std::shared_ptr<Shared> m_shared;
};


//  Hands out the token of a request, and gets the next one when it runs out. One
//  at a time: each works once.
class ChatGptTokens{
public:
    //  "lock_path": a file that keeps another start of the program with the same
    //  settings from doing it at the same moment.
    ChatGptTokens(HttpTransport& transport, SecretStore& secrets, const QString& lock_path);
    ~ChatGptTokens();
    ChatGptTokens(const ChatGptTokens&) = delete;
    void operator=(const ChatGptTokens&) = delete;

    ChatGptAccount account() const;
    //  Another account, or the same one with other tokens. False: it could not
    //  be saved ("error" says why), and is there until the program closes.
    bool keep(const ChatGptAccount& account, QString& error);

    //  "refused": a token that OpenAI did not take although its time was not
    //  over: another one then. "done" gets a token, or why there is none ("busy":
    //  that may be over in a moment); it can be called before this returns.
    void get(const QString& refused, ClaudeClient::TokenDone done);

    //  Signs out: here at once, then at OpenAI. "done" gets whether OpenAI
    //  confirmed it. False: the file of the keys still has the sign-in ("error"
    //  says why).
    bool sign_out(QString& error, std::function<void(bool confirmed)> done);

    //  OpenAI ended the sign-in.
    std::function<void()> on_end;

private:
    struct Shared;
    std::shared_ptr<Shared> m_shared;
};



}
}
}
#endif
