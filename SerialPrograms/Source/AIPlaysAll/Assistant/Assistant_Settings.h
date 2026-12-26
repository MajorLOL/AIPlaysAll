/*  AIPlaysAll Assistant: Settings
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the assistant keeps between runs, in two files of the settings
 *  folder:
 *
 *  -   The keys (the Claude API key, the GitHub token), in a file of their
 *      own and never in the program's settings or its log. On Windows they
 *      are encrypted with the user's Windows account (the Data Protection
 *      API): the file is of no use on another computer or to another
 *      account. Elsewhere the file is only readable by the user.
 *  -   The choices: the models, the repository, when to ask about the cost.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Assistant_Settings_H
#define PokemonAutomation_AIPlaysAll_Assistant_Settings_H

#include <QString>
#include "Assistant_AiService.h"
#include "Assistant_Models.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


enum class Secret{
    CLAUDE_API_KEY,
    GITHUB_TOKEN,
    //  The token of the agent of a phone (AIPlaysAll_Mobile.h):
    //  kept in a file of its own, by a store that holds nothing else.
    MOBILE_TOKEN,
    //  What a client of the program's MCP server has to show (Assistant_Mcp.h):
    //  also in a file of its own.
    MCP_TOKEN,
    //  The token of the Twitch account of a stream (AIPlaysAll_TwitchStream.h):
    //  also in a file of its own.
    TWITCH_TOKEN,
    //  The password of OBS's WebSocket server: no longer used since AIPlaysAll
    //  stopped driving OBS (13 December 2026); kept so the names stay in place.
    OBS_PASSWORD,
    //  What "Log in with Twitch" gave besides the token (JSON: the refresh
    //  token, when the token expires, the Client ID): in the file of the token.
    TWITCH_REFRESH,
    //  The stream key of Twitch, for the stream (AIPlaysAll_DirectStream.h): also in a file of its own.
    TWITCH_STREAM_KEY,
    //  The key of the picture of the phone for OBS: no longer used since
    //  13 December 2026 (the phone's page for OBS is gone); kept likewise.
    PHONE_FEED_KEY,
    //  The key of a local model's server (Assistant_Claude.h, OtherModel),
    //  only if that server asks for one: in the file of the Claude API key.
    LOCAL_MODEL_KEY,
    //  The stream key of the second destination of the stream (YouTube, Kick,
    //  AIPlaysAll_DirectStream.h): in the file of the first.
    SECOND_STREAM_KEY,
    //  The key of OpenRouter (Assistant_OpenRouter.h): in the file of the
    //  Claude API key.
    OPENROUTER_KEY,
    //  The key of OpenAI (Assistant_OpenAi.h): likewise.
    OPENAI_KEY,
    //  The user's sign-in with ChatGPT (JSON: Assistant_ChatGpt.h,
    //  ChatGptAccount): likewise.
    CHATGPT_ACCOUNT,
};
constexpr int SECRET_COUNT = 14;

//  Reads every file with keys in the folder of the settings
//  ("AIPlaysAll-...-Keys.json", "-Key.json", "-Token.json"), so that no text that
//  leaves the program has one in it (AIPlaysAll_Scrub.h), also before the part
//  of the program that uses the key runs. (Keys locked with a passphrase: once
//  they are unlocked.)
void hide_kept_keys(const QString& settings_folder);


class SecretStore{
public:
    //  Reads the file. No file: no keys.
    explicit SecretStore(const QString& file_path);

    bool has(Secret secret) const{ return !get(secret).isEmpty(); }
    const QString& get(Secret secret) const;
    //  Keeps a key and writes the file. An empty value forgets the key.
    //  False if the file could not be written ("error" says why): the key
    //  is then kept until the program closes.
    bool set(Secret secret, const QString& value, QString& error);
    //  Forgets one that the file has, also while the keys are locked. False: it
    //  has none. ("error": the file could not be written.)
    bool forget(Secret secret, QString& error);
    //  What the file has of it at this moment: another start of the program with
    //  the same settings may have written it. Empty: nothing that can be read.
    QString in_file(Secret secret) const;

    //  A key is in the file that could not be read here: saved by another
    //  Windows account, or on another computer.
    bool unreadable(Secret secret) const;

    //  Whether the keys are kept in the file (the default) or only in memory,
    //  until the program closes. In memory only, nothing of a key is ever
    //  written, so no other program that runs as this user can read one from
    //  a file (the keys of a file are encrypted for the user, and any program
    //  of the same user can ask Windows to decrypt them).
    bool remembers() const{ return m_remember; }
    //  Changes it and writes the file: off, without the keys that are in it
    //  (the ones in memory stay); on, with the keys that are in memory.
    //  False if the file could not be written ("error" says why).
    bool set_remembers(bool remember, QString& error);

    //  How the keys are kept right now, for the user.
    QString protection_text() const;

    //  The passphrase (optional, off by default; Windows only). With one, the
    //  keys of the file are sealed with the Windows account and with the
    //  passphrase (DPAPI's "entropy", derived from it with PBKDF2): a program
    //  that runs as the user also needs the passphrase to open them. The
    //  passphrase itself is never written; what it gives is kept in memory
    //  for the program, once unlocked, so every store of the program can
    //  read its keys until it closes.
    static bool passphrase_supported();
    bool has_passphrase() const{ return !m_salt.isEmpty(); }
    //  The file has keys sealed with a passphrase, and it was not given yet
    //  in this program: get() has nothing until unlock().
    bool locked() const{ return m_locked; }
    //  Opens the keys. False: a wrong passphrase ("error" says so).
    bool unlock(const QString& passphrase, QString& error);
    //  Seals the keys with a new passphrase (at least 8 characters), or,
    //  empty, with the Windows account only again. Not while locked, and
    //  only for keys that are remembered. False: "error" says why.
    bool set_passphrase(const QString& passphrase, QString& error);
    //  A forgotten passphrase: the keys that were locked with it, and the
    //  passphrase, are removed from the file. They have to be entered again.
    bool forget_locked(QString& error);
    //  Forgets what the passphrase gave in this program: stores made after
    //  this are locked again ("Lock now", and the self-test).
    static void lock_again();

private:
    bool write(QString& error) const;

private:
    QString m_path;
    QString m_values[SECRET_COUNT];
    bool m_unreadable[SECRET_COUNT] = {};
    bool m_remember = true;
    //  The passphrase of the file: its salt, and a known text sealed with
    //  it to check a passphrase against (both empty: none).
    QByteArray m_salt;
    QByteArray m_check;
    bool m_locked = false;
    //  While locked: the keys as the file has them, written back unchanged.
    QString m_sealed[SECRET_COUNT];
};


//  For a copy of the settings: takes the sign-in with ChatGPT out of it. It works
//  in one place, because each of its tokens renews once. True: there was one.
//  ("error": it could not be taken out.)
bool forget_copied_sign_in(const QString& settings_folder, QString& error);


//  A model of a service, as it was chosen from the service's list, with what the
//  list said of it. The next look at the list brings that up to date.
struct ChosenModel{
    QString id;
    QString name;
    ModelFacts facts{};
};


struct Settings{
    //  The model of the chat. (A program in which Claude plays has the
    //  model among its own options.)
    QString chat_model = Models::CHAT_DEFAULT;
    //  "low", "medium", "high". Empty: the model's own default.
    QString chat_effort;
    //  Ask whether to go on each time a conversation has cost this much
    //  more (estimated US dollars). 0: never ask.
    double ask_at_usd = 1.0;
    //  The most Claude may cost per day and per month, whatever asks for it
    //  (estimated US dollars, Assistant_Budget.h). 0: no limit.
    double day_limit_usd = 0;
    double month_limit_usd = 0;
    //  Claude looks at the console of a running program every so many
    //  minutes (Assistant_Watch.h). 0: never.
    int watch_minutes = 0;
    //  The workspace of the Claude API the requests run in ("wrkspc_..."),
    //  for a key that was not made for one workspace: the API wants it named
    //  with each request then. Empty: none is named, as a key of one
    //  workspace needs it.
    QString api_workspace_id;

    //  Who answers (Assistant_AiService.h): for everything, and, with
    //  "play_apart", another one for what plays.
    AiService service = AiService::CLAUDE;
    //  Its name as it was saved, of one that this build does not know.
    QString service_not_known;
    bool play_apart = false;
    AiService play_service = AiService::CLAUDE;
    QString play_service_not_known;

    //  OpenAI: the model for everything, and the one that plays when that is
    //  another one. (What they cost is not saved: Assistant_OpenAi.h has it.)
    ChosenModel openai_model{Models::OPENAI_DEFAULT, QString()};
    ChosenModel openai_play_model;
    //  ChatGPT: the same two. (Which models a plan has, only OpenAI knows: empty
    //  until its list came in.)
    ChosenModel chatgpt_model;
    ChosenModel chatgpt_play_model;
    //  The name of this installation for OpenAI (ChatGptAccount::host), also where
    //  the keys are not remembered.
    QString chatgpt_host;
    //  OpenRouter: the same two.
    ChosenModel openrouter_model;
    ChosenModel openrouter_play_model;

    //  A model of the user's own (Assistant_Claude.h, OtherModel): the address
    //  of its server and the model's name there.
    QString local_url = "http://localhost:11434";
    QString local_model;
    //  What it costs there: US dollars for a million tokens read and written.
    //  0: free. Negative: not filled in (OtherModel::price()).
    double local_input_usd = -1;
    double local_output_usd = -1;

    //  Where the program's source is, and the branch a change is made for.
    QString repository_owner;
    QString repository_name;
    QString base_branch;

    //  The panel: open, and how wide.
    bool panel_open = false;
    int panel_width = 430;

    //  From the file. What the file does not have stays as it is.
    void load(const QString& file_path);
    bool save(const QString& file_path) const;
};

//  A workspace ID as it can be sent: the letters, the digits, "_" and "-"
//  of what was entered. (It becomes a header of each request.)
QString clean_workspace_id(const QString& entered);

//  The files of the panel that a build from before the program was named
//  AIPlaysAll kept under its old name (PocketPilot): moved to their new names,
//  so that the keys and the choices of the panel stay. A file that has its
//  new name already is left alone.
void move_files_of_older_builds(const QString& folder);



}
}
}
#endif
