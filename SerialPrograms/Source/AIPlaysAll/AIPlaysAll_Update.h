/*  AIPlaysAll Update
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  "Check for updates": is there a build of AIPlaysAll that is newer than the
 *  one that runs, and what is new in it?
 *
 *  -   One request to the list of releases of this fork on github.com (no
 *      key, no token, nothing of the user's), answered with the numbers of
 *      the builds. A build is a release named "v<version>", with a
 *      version of four numbers ("v0.1.0.3").
 *  -   When there is a newer build, the answer also says what is new in it
 *      (the section "What's new" of each newer release) and the SHA-256 of
 *      its package. The program can then install it itself
 *      (AIPlaysAll_Updater.h); without a SHA-256 it only shows the page.
 *  -   At the start the program checks by itself as well, unless that is
 *      turned off (AIPlaysAll_UpdateDialog.h). The request is the same one.
 *
 *  The links and the address of the package are made here from the number of
 *  the build and the address of this fork; nothing of the answer is used as
 *  an address.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Update_H
#define PokemonAutomation_AIPlaysAll_Update_H

#include <functional>
#include <memory>
#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <vector>
#include "Assistant/Assistant_Http.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Where the releases of a fork are, from the address of its source
//  ("https://github.com/<owner>/<name>/tree/<branch>").
struct ReleaseLocation{
    QString api_url;        //  The list of releases, for the request.
    QString latest_url;     //  GitHub's latest release that is not a pre-release: the stable build, or else the newest beta.
    QString page_url;       //  The page of the releases, for the user.
    QString tag_page_url;   //  The start of the page of one release: the tag follows.
    QString download_url;   //  The start of a file of a release: "<tag>/<file>" follows.
    bool valid() const{ return !api_url.isEmpty(); }
};
ReleaseLocation release_location(const QString& project_url);


//  A version of four numbers ("0.1.0.3") as one number that puts versions in
//  their order: ((a * 100 + b) * 100 + c) * 10000 + d, where a is one digit,
//  b and c have two at most and d four. 0 when the text is not such a
//  version (and for 0.0.0.0).
int version_number(const QString& version);

//  And back: "0.1.0.3".
QString version_text(int number);

//  The version in the name of a release ("v0.1.0.3"), as a number of
//  version_number(), or 0 when the name is not one of a build.
int build_of_tag(const QString& tag);

//  The version of the build that runs, from PROGRAM_BUILD ("0.1.0.3"), as a
//  number of version_number(): 0 for "local" and anything else that is not a
//  version.
int build_of_this_program(const QString& build);


//  The file of a release that is the program (what the workflow publishes).
extern const char* const PACKAGE_FILE_NAME;     //  "AIPlaysAll-Windows.zip", "AIPlaysAll-Linux-x86_64.zip", "AIPlaysAll-Linux-aarch64.zip"

//  The program can put a new build in place itself: on Windows, on Linux
//  when it runs as the AppImage of a release (not a build of one's own), and
//  on macOS when it runs as the AIPlaysAll.app of a release from a folder
//  that may be written.
bool can_update_itself();
//  The folder of the program (ends with "/"): where AIPlaysAll.exe is, or on
//  Linux the folder of the AppImage (not the folder it is mounted in while it
//  runs).
QString this_program_folder();

//  Which builds count. Every merge into main is built, tested and published
//  as a pre-release (.github/workflows/aiplaysall-windows.yml): the dev
//  channel, several a day. A build that was tried by hand on a console is
//  then marked as a release, no longer a pre-release, by the workflow
//  "AIPlaysAll - Beta" (aiplaysall-beta.yml): the beta channel, about one a
//  week. A beta that stood a week without a serious report is marked stable
//  by the same workflow (a section "Stable" in its text, "(stable)" in its
//  title, and GitHub's "latest" release): the stable channel, about one a
//  month. Nothing is rebuilt for either. A new copy of the program follows
//  the stable builds and a copy that was updated before the betas, unless
//  the user chooses otherwise (About; AIPlaysAll_UpdateDialog.h keeps the
//  choice).
enum class UpdateChannel{
    STABLE,     //  GitHub's "latest" release: the newest stable build, or the newest beta while there is none.
    BETA,       //  The releases that are not pre-releases.
    DEV,        //  Every release.
};
const char* channel_name(UpdateChannel channel);        //  "stable", "beta" or "dev": the settings and the log.
UpdateChannel channel_of_name(const QString& name);     //  BETA for anything but "stable" and "dev".

struct LatestBuild{
    int build = 0;          //  A version_number(); 0: no build is published.
    QString date;           //  "2026-11-25", or empty.
    //  The SHA-256 of its package, 64 digits in lower case: from GitHub's
    //  "digest" of the file, or else from the text of the release. Empty: the
    //  release does not say, and the program does not install it itself.
    QString package_sha256;
    qint64 package_size = 0;    //  In bytes; 0: not known.
    //  Marked stable by the workflow "AIPlaysAll - Beta": a section "Stable"
    //  in its text, or "(stable)" at the end of its title.
    bool stable = false;
};

//  What a release says is new in it.
struct ReleaseNotes{
    int build = 0;
    QString date;
    QStringList items;      //  Plain text, one line each.
};

//  The lines of the section "What's new" of the text of a release (a heading
//  "## What's new", or GitHub's own "## What's Changed"): its points, without
//  the "by @someone in https://..." that GitHub adds to each. Empty when there
//  is no such section.
QStringList whats_new_items(const QString& body);

//  Whether one release of the answer is marked stable: see LatestBuild.
bool is_stable_release(const QJsonObject& release);

//  The SHA-256 of the package in one release of the answer: see LatestBuild.
QString package_sha256_of(const QJsonObject& release);

//  False when the release lists its files and the package of this system
//  (PACKAGE_FILE_NAME) is not among them: the Linux build is added to a
//  release some time after the Windows build (aiplaysall-linux-release.yml),
//  and now and then not at all, and the macOS build only to a beta or a
//  stable build, once it is marked (aiplaysall-beta.yml). A release without a
//  list of files counts.
bool release_has_package(const QJsonObject& release);

//  The newest build of the channel in the answer: the list of releases, or
//  one release (GitHub's "latest", what the stable channel asks for).
//  Drafts do not count; pre-releases do in the dev channel only (every build
//  is published as a pre-release, a beta is one that was made a release).
//  A release without this system's package does not count either
//  (release_has_package()), so that Linux and macOS are not offered a build
//  they cannot download.
//  False, with a reason, when the answer is not a list of releases.
bool newest_build(const QByteArray& json, LatestBuild& latest, QString& error, UpdateChannel channel);

//  The answer of the list with one release more: the answer of latest_url.
//  The list as it was when that is not a release.
QByteArray with_release(const QByteArray& list, const QByteArray& release);

//  What is new in the builds of the answer (the list of releases, or one
//  release) after "after" and up to "up_to" (version_number()s; 0: no
//  bound), the newest first, at most
//  MAX_RELEASE_NOTES. Drafts do not count; pre-releases do, since a beta has
//  everything of the builds before it. Empty when the answer cannot be read.
std::vector<ReleaseNotes> release_news(const QByteArray& json, int after, int up_to);

//  After an update (by the program, or a newer build unpacked by hand): the
//  builds whose "What's new" to show once, as "after" of release_news(): the
//  ones after it, up to "current". "seen": the build that last showed it (0:
//  none yet); "updated": the program was updated just now (its last-update
//  outcome said so). -1: nothing to show (a local build, the same build, an
//  older one, or the first start of the program).
int news_shown_after(int seen, int current, bool updated);


enum class UpdateState{
    FAILED,             //  "error" says why.
    NO_BUILDS,          //  Nothing is published (yet).
    LOCAL_BUILD,        //  This program is a local build: it has no number to compare.
    UP_TO_DATE,         //  This is the newest build.
    NEWER_THAN_PUBLISHED,   //  This build is newer than any that is published.
    NEWER_AVAILABLE,    //  A newer build is published.
};

struct UpdateResult{
    UpdateState state = UpdateState::FAILED;
    int current = 0;        //  A version_number(); 0: a local build.
    UpdateChannel channel = UpdateChannel::DEV;     //  Which builds were looked at.
    LatestBuild latest;
    QString error;
    //  The page of the newest build (or of the releases when there is none).
    QString page_url;
    //  The package of the newest build, made from its number (NEWER_AVAILABLE
    //  and LOCAL_BUILD only).
    QString package_url;
    //  What is new in the builds after this one, the newest first (at most
    //  MAX_RELEASE_NOTES of them).
    std::vector<ReleaseNotes> news;
    //  What is new in the newest published builds, whatever build runs (the
    //  newest first, at most MAX_RELEASE_NOTES): for the Discord message,
    //  that also goes out from a program that has the newest build already.
    std::vector<ReleaseNotes> recent_news;
};
constexpr size_t MAX_RELEASE_NOTES = 10;

//  The program can install the newest build itself: it is newer, its
//  SHA-256 is known, and can_update_itself() (Windows, or the Linux AppImage).
bool can_install(const UpdateResult& result);

//  "What's new" of a result as HTML (the texts escaped): a heading and the
//  points of each build. "Nothing is said about it" when there are none.
QString news_html(const UpdateResult& result);

//  What a window says about a result, as an HTML paragraph: the link is made
//  with "link_color".
QString update_text(const UpdateResult& result, const QString& link_color);

//  The result of an answer of the list of releases to this program's build.
UpdateResult update_result(
    const Assistant::HttpResponse& response, const ReleaseLocation& location, int current_build, UpdateChannel channel
);


//  One check. It stops when it is destroyed: nothing is called after that.
class UpdateCheck{
public:
    //  "transport" has to stay for as long as the check.
    UpdateCheck(Assistant::HttpTransport& transport, const QString& project_url, const QString& build, UpdateChannel channel);
    ~UpdateCheck();
    UpdateCheck(const UpdateCheck&) = delete;
    void operator=(const UpdateCheck&) = delete;

    bool running() const{ return m_running; }

    //  Which builds the next check looks at; a check that runs keeps its own.
    UpdateChannel channel() const{ return m_channel; }
    void set_channel(UpdateChannel channel){ m_channel = channel; }

    //  Sends the request. "done" is called once, from the event loop, never
    //  from inside start(). Does nothing when a check is running. Without a
    //  beta in the list, a check of the betas asks for the latest one too;
    //  a check of the stable builds asks for the latest one only.
    void start(std::function<void(const UpdateResult& result)> done);

private:
    //  A plain GET of GitHub's API.
    static Assistant::HttpRequest request_for(const QString& url);

private:
    Assistant::HttpTransport& m_transport;
    ReleaseLocation m_location;
    int m_current;
    UpdateChannel m_channel;
    bool m_running = false;
    std::shared_ptr<Assistant::HttpCall> m_call;
    QObject m_context;      //  For the answer that has to come from the event loop.
};



}
}
#endif
