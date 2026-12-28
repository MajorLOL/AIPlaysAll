/*  AIPlaysAll Scrub
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <mutex>
#include <vector>
#include <QRegularExpression>
#include <QStringList>
#include <QUrl>
#include "AIPlaysAll_Scrub.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

struct Rule{
    QRegularExpression pattern;
    QString replacement;
};

const std::vector<Rule>& rules(){
    static const std::vector<Rule> RULES = []{
        const auto I = QRegularExpression::CaseInsensitiveOption;
        std::vector<Rule> list;
        //  A Discord webhook: the address is the whole secret.
        list.push_back({QRegularExpression("https?://(?:[a-z]+\\.)?discord(?:app)?\\.com/api/(?:v\\d+/)?webhooks/\\d+/[A-Za-z0-9._-]+", I), "<webhook address>"});
        //  A topic of ntfy, and a webhook of Home Assistant or n8n: too.
        list.push_back({QRegularExpression("(https?://ntfy\\.[^\\s/\"']+/|ntfy://[^\\s/\"']+/)[^\\s\"']+", I), "\\1<topic>"});
        list.push_back({QRegularExpression("(https?://[^\\s\"']+/webhook/)[^\\s\"']+", I), "\\1<hidden>"});
        //  The key of an AI service: Claude ("sk-ant-"), OpenAI ("sk-",
        //  "sk-proj-"), OpenRouter ("sk-or-") and those that took over that form;
        //  Google, xAI, Groq and Hugging Face.
        list.push_back({QRegularExpression("(?<![A-Za-z0-9])sk-(?:ant|or|proj|svcacct)-[A-Za-z0-9_-]{8,}"), "<api key>"});
        list.push_back({QRegularExpression("(?<![A-Za-z0-9])sk-[A-Za-z0-9_-]{20,}"), "<api key>"});
        list.push_back({QRegularExpression("\\bAIza[A-Za-z0-9_-]{30,}"), "<api key>"});
        list.push_back({QRegularExpression("\\b(?:xai-|gsk_|hf_)[A-Za-z0-9]{20,}"), "<api key>"});
        //  GitHub tokens, the new and the old forms.
        list.push_back({QRegularExpression("github_pat_[A-Za-z0-9_]{20,}"), "<token>"});
        list.push_back({QRegularExpression("\\bgh[pousr]_[A-Za-z0-9]{20,}"), "<token>"});
        //  A token of a sign-in (a JWT: three parts of base64, the first of them
        //  is JSON).
        list.push_back({QRegularExpression("\\beyJ[A-Za-z0-9_-]{8,}\\.[A-Za-z0-9_-]{8,}\\.[A-Za-z0-9_-]{8,}"), "<token>"});
        //  A Discord bot token: three parts with dots.
        list.push_back({QRegularExpression("\\b[MNO][A-Za-z0-9_-]{23,27}\\.[A-Za-z0-9_-]{6}\\.[A-Za-z0-9_-]{27,}"), "<token>"});
        //  A Twitch stream key, alone or at the end of the address of the
        //  stream (rtmp://live.twitch.tv/app/<key>), and a chat token.
        list.push_back({QRegularExpression("(rtmps?://[^\\s/]+(?::\\d+)?/[^\\s/]+/)[^\\s\"']+", I), "\\1<stream key>"});
        list.push_back({QRegularExpression("\\blive_\\d+_[A-Za-z0-9]{10,}"), "<stream key>"});
        list.push_back({QRegularExpression("oauth:[A-Za-z0-9]{10,}", I), "oauth:<hidden>"});
        //  An e-mail address.
        list.push_back({QRegularExpression("\\b[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\\.[A-Za-z]{2,}\\b"), "<e-mail>"});
        //  "Authorization: Bearer abc", "Bearer abc".
        list.push_back({QRegularExpression("\\bBearer\\s+[A-Za-z0-9._~+/=-]{8,}", I), "Bearer <hidden>"});
        //  token = value, "password": "value", api key: value.
        list.push_back({
            QRegularExpression(
                "(\\b(?:[A-Za-z_]*token|[A-Za-z_]*secret|password|passwd|psk|stream[ _-]?key|api[ _-]?key|authorization)\\b[\"']?\\s*[:=]\\s*)(?:\"[^\"]*\"|'[^']*'|[^\\s,;]+)",
                I
            ),
            "\\1<hidden>"
        });
        //  The name of the account in a path (it may have spaces: then it is
        //  all up to the next slash).
        list.push_back({
            QRegularExpression(
                "([A-Za-z]:[\\\\/]+Users[\\\\/]+)(?:[^\\\\/\"'<>|:*?\\r\\n]+(?=[\\\\/])|[^\\\\/\\s\"'<>|:*?]+)",
                I
            ),
            "\\1<user>"
        });
        list.push_back({QRegularExpression("(/(?:Users|home)/)[^/\\s\"'<>|:*?]+"), "\\1<user>"});
        //  The Trainer ID and the Secret ID of a save, as the programs write
        //  them: those of FireRed and LeafGreen, SID Finder of Brilliant Diamond
        //  and Shining Pearl, Shiny Value Finder of Sword and Shield, the shiny
        //  Eevee of XD and the boxes of HOME. By the words around them: any other
        //  number can have five digits too, and the count of SIDs and the
        //  advances stay.
        //  "TID: 12345", "Trainer ID 12345, 8 possible SIDs", "Trainer ID
        //  12345: 678 away from 55555", "(in PKHeX: TID 123456, SID 1234)".
        list.push_back({QRegularExpression("(\\b(?:TID\"?:?|Trainer ID) )\\d{1,6}\\b"), "\\1<trainer id>"});
        list.push_back({QRegularExpression("(Trainer ID <trainer id>: \\d+ away from )\\d{1,5}\\b"), "\\1<trainer id>"});
        //  What was read as a Trainer ID but cannot be one: mostly a part of it.
        list.push_back({
            QRegularExpression("(\\b(?:TrainerId|SummaryNumber)Reader: read \\\\?\")\\d+(\\\\?\", but (?:a Trainer ID|the highest Trainer ID) )"),
            "\\1<trainer id>\\2"
        });
        //  Its digits, one a line. The lines of a stat or a level look the
        //  same, but the whole number comes right after them: those stay.
        list.push_back({
            QRegularExpression(
                "(DigitReader: blob at x=\\d+ -> digit )\\d"
                "(?=[^\\n]*+\\n?+(?:[^\\n]*DigitReader: blob [^\\n]*+\\n){0,20}+(?![^\\n]*DigitReader: \"))"
            ),
            "\\1<hidden>"
        });
        //  "7337 Advances: 64694" and "7337 Advances (97%): 64694", a line of
        //  its own. (Not "Target Advances: 7337".)
        list.push_back({
            QRegularExpression("((?:^|\\]: )\\d+ Advances(?: \\([^)\\n]*%\\))?: )\\d{1,5}(?=\\s*$)", QRegularExpression::MultilineOption),
            "\\1<secret id>"
        });
        //  What was typed as a SID with something else around it, or with a digit
        //  too many: "SID 123" is not a SID, 123456 is not a SID.
        list.push_back({
            QRegularExpression(
                "(\\b(?:Possible SIDs|SIDs from an earlier shiny): (?:\\\\?\")?)"
                "(?:(?!\\\\?\"? is not a SID\\b|\\b(?:Possible SIDs|SIDs from an earlier shiny): )[^\\r\\n])*+"
                "((?:\\\\?\")? is not a SID\\b)"
            ),
            "\\1<secret id>\\2"
        });
        //  "shiny for SID 123, 456 (57% of the SIDs left)", "the target was
        //  shiny for. SIDs left: 123, 456", "The SID is 123, or one of the",
        //  "TID 12345, SID 123".
        list.push_back({
            QRegularExpression("(\\b(?:SID(?: is)?|shiny for\\. SIDs left:) )\\d{1,5}\\b(?:, \\d{1,5}\\b)*"),
            "\\1<secret id>"
        });
        //  "ID No. 123456", also as it is read from a summary. The advances that
        //  belong to it give it back, together with the seeds in the same log.
        list.push_back({QRegularExpression("(\\bID ?N[o0]\\.? ?)\\d{1,6}\\b"), "\\1<trainer id>"});
        list.push_back({
            QRegularExpression("(\\bThis ID No\\. does not belong to these seeds: )\\d{6}\\b(?:, \\d{6}\\b)*"),
            "\\1<trainer id>"
        });
        list.push_back({QRegularExpression("(<secret id>\\), )\\d+(?= advances (?:before|after) the seeds\\b)"), "\\1<hidden>"});
        //  The shiny Eevee of XD: "ID 12345, Quiet, male, stats 31/18", "with ID
        //  12345 (Quiet, male)" and "Quiet, male, ID 12345, IVs 31/18".
        list.push_back({
            QRegularExpression(
                "(\\bID )\\d{1,5}(?=, IVs | \\([A-Za-z]+, (?:fe)?male\\)|, (?:nature \\?|[A-Za-z]+), (?:gender \\?|(?:fe)?male), stats )"
            ),
            "\\1<trainer id>"
        });
        //  A Pokemon in the lists of HOME. (0: not read.)
        list.push_back({QRegularExpression("(\\b(?:ot_id\"?: ?|OT-ID=))[1-9]\\d{0,5}\\b"), "\\1<trainer id>"});
        //  All that was read from the screen where one of the numbers is the ID:
        //  no digit of it stays.
        list.push_back({
            QRegularExpression(
                "(?:\\b(?:Numbers of six digits on the screen: \\d+\\. Text: |Original trainer ID: )|\\G(?!\\A))[^\\d\\r\\n]*\\K\\d"
            ),
            "#"
        });
        //  The options of those programs, in the debug report and as JSON (their
        //  names in quotes: what the AI Assistant sees of the open program). A
        //  quote in the text itself is \" there.
        list.push_back({QRegularExpression("(\\b(?:EARLIER_)?SIDS\"?: ?\")(?:[^\"\\\\\\r\\n]|\\\\.)++"), "\\1<secret id>"});
        list.push_back({QRegularExpression("(\\bTRAINER_IDS\"?: ?\")(?:[^\"\\\\\\r\\n]|\\\\.)++"), "\\1<trainer id>"});
        list.push_back({QRegularExpression("(\\b(?:ID_NO|TRAINER_ID)\"?: ?)[1-9]\\d{0,5}\\b"), "\\1<trainer id>"});
        list.push_back({QRegularExpression("(\\bSECRET_ID\"?: ?)[1-9]\\d{0,4}\\b"), "\\1<secret id>"});
        //  The players of Pokemon GO, as the bot of the phone reads and writes
        //  them: in capitals, 3 to 15 letters and digits. The friends in the
        //  lines about the gifts (AIPlaysAll_PokemonGoGifts.cpp) ...
        const QString PLAYER = "[A-Z0-9_]{3,15}\\b";
        list.push_back({
            QRegularExpression(
                "(\\b(?:gifts: the (?:profile of|tap on)|gifts: tapped(?: (?:OPEN|SEND) for)?|showed a gift from|gift sent to|send a gift to|"
                "the friendship level of|found on the profile of|button not found for|it went wrong with|"
                "the friend list is gone after(?: the visit to)?) )" + PLAYER
            ),
            "\\1<player>"
        });
        list.push_back({QRegularExpression("(\\bgift from )" + PLAYER + "(?= opened\\b)"), "\\1<player>"});
        list.push_back({QRegularExpression("(\\bgifts: )" + PLAYER + "(?= already has a gift\\b)"), "\\1<player>"});
        //  ... and what stood on the screen when the friend list was gone.
        list.push_back({
            QRegularExpression("(\\bthe friend list is gone after [^\\r\\n]*? - on the screen: )'[^\\r\\n]*'"),
            "\\1<hidden>"
        });
        //  Messages of the game with a friend in them.
        list.push_back({QRegularExpression("(\\bYOU AND )" + PLAYER + "(?= ARE\\b)"), "\\1<player>"});
        list.push_back({QRegularExpression("(\\bTRADE WITH )" + PLAYER), "\\1<player>"});
        //  The screens before a battle: the name of the account, and that of the
        //  opponent. All that was read there goes.
        list.push_back({
            QRegularExpression("(\\bscreen is [a-z_ ]+ \\()[^\\r\\n]*?\\b(FINDING OPPONENT|BATTLE STARTING)\\b[^\\r\\n]*"),
            "\\1\\2, <hidden>)"
        });
        //  The memory of the day (gifts_state.json): each name in its lists.
        list.push_back({
            QRegularExpression("((?:\"(?:sent|opened|failed)\": ?\\[|\\G(?!\\A)\", ?)\")" + PLAYER + "(?=\")"),
            "\\1<player>"
        });
        //  The friends for a Vivillon (AIPlaysAll_PokemonGoVivillon.cpp): the
        //  postcard of one, what stood on it, the lists after a run, and the
        //  memory (vivillon.json), which also has the whole friend codes.
        list.push_back({QRegularExpression("(\\bthe postcard of )" + PLAYER + "(?= is\\b)"), "\\1<player>"});
        list.push_back({QRegularExpression("(\\bthe postcard of <player> is not known: )'[^\\r\\n]*'"), "\\1<hidden>"});
        list.push_back({
            QRegularExpression("(\\bvivillon: friends who(?:se postcard can be| sent a postcard) of [^:\\r\\n]+: )[^\\r\\n]+"),
            "\\1<hidden>"
        });
        list.push_back({
            QRegularExpression("((?:\"friends\": ?\\{\\s*|\\G(?!\\A)\": ?\\[[^\\]]*\\],\\s*)\")" + PLAYER + "(?=\": ?\\[)"),
            "\\1<player>"
        });
        list.push_back({QRegularExpression("\"\\d{8}(\\d{4}\": ?\"(?:sent|already|refused)\")"), "\"....\\1"});
        return list;
    }();
    return RULES;
}

//  The longest first: one can be a part of another.
struct Secrets{
    std::mutex lock;
    QStringList list;
};
Secrets& secrets(){
    static Secrets value;
    return value;
}

}


void scrub_secret(const QString& secret){
    const QString value = secret.trimmed();
    if (value.size() < 8){
        return;
    }
    Secrets& known = secrets();
    std::lock_guard<std::mutex> lg(known.lock);
    //  Also as it is written in an address.
    for (const QString& form : {value, QString::fromLatin1(QUrl::toPercentEncoding(value))}){
        if (!known.list.contains(form)){
            known.list.append(form);
        }
    }
    std::stable_sort(known.list.begin(), known.list.end(), [](const QString& a, const QString& b){
        return a.size() > b.size();
    });
}

void forget_scrubbed_secrets(){
    Secrets& known = secrets();
    std::lock_guard<std::mutex> lg(known.lock);
    known.list.clear();
}

QString scrub_private_text(const QString& text){
    QString out = text;
    QStringList known;
    {
        Secrets& all = secrets();
        std::lock_guard<std::mutex> lg(all.lock);
        known = all.list;
    }
    for (const QString& secret : known){
        out.replace(secret, "<hidden>");
    }
    for (const Rule& rule : rules()){
        out.replace(rule.pattern, rule.replacement);
    }
    return out;
}



}
}
