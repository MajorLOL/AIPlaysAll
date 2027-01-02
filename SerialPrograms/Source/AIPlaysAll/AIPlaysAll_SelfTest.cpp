/*  AIPlaysAll Self Test
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Compiler.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <future>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <thread>
#include <string>
#include <vector>
#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QMessageBox>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QProgressBar>
#include <QRadioButton>
#include <QCryptographicHash>
#include <QPainter>
#include <QPixmap>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTextEdit>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QToolTip>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QVideoFrame>
#include <QVideoFrameFormat>
#include <QWheelEvent>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/ColoredText.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Options/BatchOption.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Qt/Options/ConfigWidget.h"
#include "Common/Qt/Redispatch.h"
#include "CommonFramework/AudioPipeline/AudioOption.h"
#include "CommonFramework/AudioPipeline/Sources/AudioSource_Device.h"
#include "CommonFramework/Options/DeviceDropdownAliases.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/Recording/StreamHistoryTracker_SaveFrames.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/Logging/LoggerWindow.h"
#include "CommonFramework/Options/Environment/ThemeSelectorOption.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "CommonFramework/VideoPipeline/Backends/VideoFrameQt.h"
#include "CommonFramework/VideoPipeline/Sources/VideoSource_Null.h"
#include "CommonFramework/VideoPipeline/UI/VideoDisplayWidget.h"
#include "CommonFramework/VideoPipeline/VideoOverlayOption.h"
#include "CommonFramework/VideoPipeline/VideoOverlaySession.h"
#include "CommonFramework/VideoPipeline/VideoPipelineOptions.h"
#include "CommonFramework/VideoPipeline/VideoSession.h"
#include "CommonFramework/VideoPipeline/VideoSource.h"
#include "CommonFramework/VideoPipeline/VideoSourceDescriptor.h"
#include "CommonFramework/VideoPipeline/VideoSourceOption.h"
#include "CommonFramework/Windows/MainWindow.h"
#include "AIPlaysAll/AIPlaysAll_ModelMemory.h"
#include "AIPlaysAll/AIPlaysAll_Panel.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Resources/Pokemon_PokemonSlugs.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBattle.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBirds.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryCutHelper.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBoxes.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBump.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryCoins.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryCollection.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryCollectionText.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryData.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDex.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDexCollection.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryFerryTalk.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryFishing.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryNameMark.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlaceList.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryParts.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryQuestion.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryRescue.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySafari.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScroll.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryShort.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySpareHp.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySlowSteps.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySmallRoom.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTextLines.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTimes.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTools.h"
#include "VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudePlays.h"
#include "VideoGames/PokemonFRLG/Programs/PokemonFRLG_SafariOptimalAction.h"
#include "Assistant/Assistant_ChatGpt.h"
#include "Assistant/Assistant_McpServer.h"
#include "Assistant/Assistant_Panel.h"
#include "Assistant/Assistant_Place.h"
#include "Assistant/Assistant_Play.h"
#include "Assistant/Assistant_SelfTest.h"
#include "Assistant/Assistant_Service.h"
#include "Assistant/Assistant_Settings.h"
#include "ClaudePlays/ClaudePlays_AnyGame.h"
#include "ClaudePlays/ClaudePlays_Engine.h"
#include "ClaudePlays/ClaudePlays_Games.h"
#include "Common/Cpp/Concurrency/PeriodicRunner.h"
#include "Common/Cpp/Logging/FileLogger.h"
#include "ClaudePlays/ClaudePlays_Program.h"
#include "ClaudePlays/ClaudePlays_Sees.h"
#include "AIPlaysAll_About.h"
#include "AIPlaysAll_CardReader.h"
#include "AIPlaysAll_CollectionData.h"
#include "AIPlaysAll_CollectionWays.h"
#include "AIPlaysAll_Home.h"
#include "AIPlaysAll_FastJpeg.h"
#include "AIPlaysAll_FileHolders.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_OldSettings.h"
#include "AIPlaysAll_SettingsSearch.h"
#include "AIPlaysAll_ShinyClip.h"
#include "AIPlaysAll_Theme.h"
#include "AIPlaysAll_TwitchStream.h"
#include "AIPlaysAll_WiiU.h"
#include "AIPlaysAll_Vita.h"
#include "AIPlaysAll_3DS.h"
#include "AIPlaysAll_PokemonDS.h"
#include "AIPlaysAll_3DSPokemon.h"
#include "AIPlaysAll_Android.h"
#include "AIPlaysAll_PhoneGame.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_Setup.h"
#include "AIPlaysAll_SelfTest.h"
#include "AIPlaysAll_TestLog.h"
#include "AIPlaysAll_Update.h"
#include "AIPlaysAll_UpdateDialog.h"
#include "AIPlaysAll_DiskCleanup.h"
#include "AIPlaysAll_Panel.h"
#include "AIPlaysAll_Updater.h"
#include "AIPlaysAll_UpdateKey.h"
#include "AIPlaysAll_UpdateSignature.h"
#include "AIPlaysAll_Resume.h"
#include "AIPlaysAll_Rollback.h"
#include "AIPlaysAll_Mobile.h"
#include "miniz-3.1.2/miniz.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const UI_SCREENSHOTS_OPTION = "--ui-screenshots";


namespace{

//  Lets the program go on (drawing, laying out) for a while.
void let_run(int milliseconds){
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}

//  A connection that answers what it is told to, from the event loop as the
//  network does, and keeps the requests.
class ScriptedTransport : public Assistant::HttpTransport{
public:
    struct Call : public Assistant::HttpCall{
        virtual void abort() override{
            aborted = true;
        }
        bool aborted = false;
    };

    virtual std::shared_ptr<Assistant::HttpCall> send(
        const Assistant::HttpRequest& request,
        DataHandler, DoneHandler on_done
    ) override{
        requests.push_back(request);
        std::shared_ptr<Call> call = std::make_shared<Call>();
        calls.push_back(call);
        if (!silent){
            Assistant::HttpResponse response = answer;
            const QString url = request.url.toString();
            for (const auto& item : answers_by_end){
                if (url.endsWith(item.first)){
                    response = item.second;
                    break;
                }
            }
            QTimer::singleShot(0, &m_context, [call, response, on_done]{
                if (!call->aborted){
                    on_done(response);
                }
            });
        }
        return call;
    }

    //  What the next requests are answered with.
    Assistant::HttpResponse answer;
    //  Unless the address ends with one of these: then its answer.
    std::vector<std::pair<QString, Assistant::HttpResponse>> answers_by_end;
    //  Never answers.
    bool silent = false;
    std::vector<Assistant::HttpRequest> requests;
    std::vector<std::shared_ptr<Call>> calls;

private:
    QObject m_context;
};

//  The list of releases as GitHub answers it.
Assistant::HttpResponse releases_answer(int status, const QByteArray& body){
    Assistant::HttpResponse response;
    response.status = status;
    response.body = body;
    return response;
}

const char RELEASES_JSON[] =
    "[{\"tag_name\":\"v0.1.0.99\",\"draft\":true,\"prerelease\":true,\"published_at\":\"2026-11-26T08:00:00Z\"},"
    "{\"tag_name\":\"v0.1.0.88\",\"draft\":false,\"prerelease\":false,\"published_at\":\"2026-11-25T20:13:48Z\","
    "\"html_url\":\"https://evil.example/v0.1.0.88\"},"
    "{\"tag_name\":\"v0.1.0.9\",\"draft\":false,\"prerelease\":true,\"published_at\":\"2026-10-01T08:00:00Z\"},"
    "{\"tag_name\":\"v1.2.3\",\"draft\":false,\"prerelease\":false,\"published_at\":\"2026-12-01T08:00:00Z\"}]";

//  The channels: every build is a pre-release, a beta (50, 40) is a release.
const char CHANNELS_JSON[] =
    "[{\"tag_name\":\"v0.1.0.88\",\"draft\":false,\"prerelease\":true,\"published_at\":\"2026-11-25T20:13:48Z\","
    "\"body\":\"## What's new\\n\\n* Eighty-eight\\n\"},"
    "{\"tag_name\":\"v0.1.0.50\",\"draft\":false,\"prerelease\":false,\"published_at\":\"2026-11-20T08:00:00Z\","
    "\"body\":\"## Beta\\n\\nTried by hand on 2026-11-21.\\n\\n## What's new\\n\\n* Fifty\\n\"},"
    "{\"tag_name\":\"v0.1.0.45\",\"draft\":false,\"prerelease\":true,\"published_at\":\"2026-11-19T08:00:00Z\","
    "\"body\":\"## What's new\\n\\n* Forty-five\\n\"},"
    "{\"tag_name\":\"v0.1.0.40\",\"draft\":false,\"prerelease\":false,\"published_at\":\"2026-11-10T08:00:00Z\"}]";

//  GitHub's "latest" release, one release and not a list: what the stable
//  channel asks for. Here a beta that was marked stable.
const char LATEST_JSON[] =
    "{\"tag_name\":\"v0.1.0.40\",\"name\":\"AIPlaysAll - V 0.1.0.40 (stable)\",\"draft\":false,\"prerelease\":false,"
    "\"published_at\":\"2026-11-10T08:00:00Z\","
    "\"body\":\"## Stable\\n\\nMarked stable on 2026-11-18.\\n\\n## Beta\\n\\nTried by hand on 2026-11-11.\\n\\n## What's new\\n\\n* Forty\\n\"}";

const char PROJECT_URL[] = "https://github.com/MajorLOL/AIPlaysAll/tree/main";

}


namespace{

//  Defined further down, with the other checks.
int check_settings_search(MainWindow& window, Logger& logger);
int check_window_panels(MainWindow& window, Logger& logger, const std::function<void(const char*)>& save);

//  Takes the pictures. Returns how many of them could not be taken. What it
//  is about to do goes to the log first, so that the log of a test that
//  stopped halfway says where.
int take_pictures(QApplication& application, MainWindow& window, const QString& out, Logger& logger){
    int number = 0;
    int failed = 0;
    auto save_picture = [&](const QPixmap& picture, const char* name){
        number++;
        const QString path = out + "/" + QString::number(number).rightJustified(2, '0') + "-" + name + ".png";
        if (picture.save(path)){
            logger.log("UI test: saved " + path.toStdString());
        }else{
            failed++;
            logger.log("UI test: could not save " + path.toStdString(), COLOR_RED);
        }
        //  A few small pictures, for the log of the build (see the workflow).
        const QString base = QString::fromLatin1(name);
        if (base == "night-blue-about-update" || base == "night-blue-output-log" || base == "night-blue-settings-search" ||
            base == "night-blue-panel-about" || base == "night-blue-panel-output" || base == "night-blue-panel-consoles"
        ){
            picture.scaledToWidth(960, Qt::SmoothTransformation).save(out + "/preview-" + base + ".jpg", "JPG", 72);
        }
    };
    auto save = [&](QWidget& widget, const char* name){
        let_run(700);
        save_picture(widget.grab(), name);
    };
    //  (The window is not on the screen in this test: it can have any size.)
    const int PICTURE_WIDTH = 1600;
    const int PICTURE_HEIGHT = 900;
    auto set_look = [&](UiThemeMode mode){
        logger.log("UI test: theme " + std::to_string((int)mode));
        GlobalSettings::instance().THEME->set(mode);
        let_run(300);
    };
    const std::string GAME = Pokemon::STRING_POKEMON + " FireRed and LeafGreen";
    const std::string PROGRAM = "Auto Story";
    auto open_named = [&](const std::string& program){
        logger.log("UI test: opening " + GAME + ", " + program);
        if (!window.open_program(GAME, program)){
            failed++;
            logger.log("UI test: could not open " + GAME + ", " + program, COLOR_RED);
        }
    };
    auto open_program = [&]{
        open_named(PROGRAM);
    };
    //  The list of a dropdown, opened and drawn without being put on the
    //  screen.
    auto grab_list = [&](QComboBox& box){
        logger.log("UI test: opening a list of " + std::to_string(box.count()) + " rows");
        QWidget* list = box.view()->window();
        list->setAttribute(Qt::WA_DontShowOnScreen, true);
        box.showPopup();
        let_run(400);
        QPixmap picture = list->grab();
        picture.setDevicePixelRatio(1);
        box.hidePopup();
        let_run(100);
        list->setAttribute(Qt::WA_DontShowOnScreen, false);
        return picture;
    };
    //  One picture of the opened list: the longest one among the options of
    //  the open program.
    auto save_lists = [&](const char* name){
        QComboBox* option = nullptr;
        for (QComboBox* box : window.findChildren<QComboBox*>()){
            if (!box->isVisible() || !box->isEnabled() || box->isEditable()){
                continue;
            }
            if (option == nullptr || box->count() > option->count()){
                option = box;
            }
        }
        if (option == nullptr){
            failed++;
            logger.log(std::string("UI test: no dropdown found for ") + name, COLOR_RED);
            return;
        }
        const int MARGIN = 16;
        const QPixmap list = grab_list(*option);
        QPixmap sheet(list.width() + 2 * MARGIN, list.height() + 2 * MARGIN);
        sheet.fill(theme_colors().screen);
        {
            QPainter painter(&sheet);
            painter.drawPixmap(MARGIN, MARGIN, list);
        }
        save_picture(sheet, name);
    };

    window.resize(PICTURE_WIDTH, PICTURE_HEIGHT);
    let_run(500);

    //  Night in the blue of the logo, the look of a new installation: every
    //  page.
    set_look(UiThemeMode::POCKET_NIGHT);
    window.show_games();
    save(window, "night-blue-games");
    //  The setup ends with the choice of a game: it lists the games without
    //  a window, and the game it returns is shown as a click on its
    //  cartridge does.
    {
        std::vector<HomeGame> listed;
        std::vector<HomeProgram> listed_programs;
        describe_all_games(listed, nullptr, &listed_programs);
        bool found = false;
        for (const HomeGame& listed_game : listed){
            if (listed_game.name == QString::fromStdString(GAME)){
                found = listed_game.programs > 0;
            }
        }
        if (!found){
            failed++;
            logger.log("UI test: the games of the setup do not have " + GAME, COLOR_RED);
        }
        //  The collection fills in the options of the programs that catch.
        for (const std::string& wrong : check_filled_options(Collection::all_fillings(Collection::CollectionData::instance()))){
            failed++;
            logger.log("UI test: the collection: " + wrong, COLOR_RED);
        }
        //  Each console has its own games: Pokemon GO is the phone's, the
        //  AI Plays of the PlayStation 3 and of the original Xbox those
        //  consoles', those of the PlayStation, the PlayStation 2, the
        //  GameCube, the Nintendo 64 and the Dreamcast (BlueRetro) theirs, the
        //  others are the Switch's.
        {
            bool go_ok = false;
            bool ps3_ok = false;
            bool xbox_ok = false;
            bool wiiu_ok = false;
            bool vita_ok = false;
            bool n3ds_ok = false;
            bool usum_ok = false;
            bool ds_ok = false;
            bool ds_games_ok = false;
            bool rse_ok = false;
            bool xy_ok = false;
            bool android_ok = false;
            bool forza_ok = false;
            bool xd_ok = false;
            bool colosseum_ok = false;
            bool showdown_ok = false;
            int game_boy_ok = 0;
            int retro_ok = 0;
            bool retro_wrong = false;
            bool switch_ok = true;
            int phone_ok = 0;
            const char* const OTHERS[] = {"mobile", "ps3", "xbox", "ps1", "ps2", "gamecube", "n64", "dreamcast", "xbox360", "psremote", "xboxremote", "iphone", "psclassic", "wiiu", "psdirect", "xboxdirect", "steam", "vita", "3ds", "mgba"};
            //  The lists of the Xbox 360, Remote Play, the iPhone and the PlayStation Classic, and their consoles.
            const std::map<QString, const char*> LATER{
                {"Xbox 360 games", "xbox360"},
                {"PS4 and PS5 games", "psremote"},
                {"Xbox One and Series games", "xboxremote"},
                {"iPhone apps", "iphone"},
                {"PlayStation Classic games", "psclassic"},
                {"PS4 and PS5 games, direct", "psdirect"},
                {"Xbox One and Series games, direct", "xboxdirect"},
                {"Steam Deck and PC games", "steam"},
                //  A game of the PS4 and PS5 with a tile of its own, played direct.
                {"Gran Turismo 7", "psdirect"},
            };
            int later_ok = 0;
            //  The five consoles of BlueRetro, each with its own list.
            const std::map<QString, const char*> RETRO_LISTS{
                {"PlayStation games", "ps1"}, {"PlayStation 2 games", "ps2"}, {"GameCube games", "gamecube"},
                {"Nintendo 64 games", "n64"}, {"Dreamcast games", "dreamcast"},
            };
            for (const HomeGame& listed_game : listed){
                const bool go = listed_game.name.endsWith(" GO");
                const bool ps3 = listed_game.name == "PlayStation 3 games";
                const bool xbox = listed_game.name == "Original Xbox games";
                const bool retro = RETRO_LISTS.count(listed_game.name) != 0;
                const bool wiiu = listed_game.name == WiiU::WIIU_LIST_NAME;
                const bool vita = listed_game.name == Vita::VITA_LIST_NAME;
                const bool n3ds = listed_game.name == ThreeDS::LIST_NAME;
                const bool usum = listed_game.name == ThreeDS::USUM_LIST_NAME;
                const bool ds = listed_game.name == PokemonDS::LIST_NAME;
                //  Every game of the DS, for an AI: on a real one, or in an emulator on this computer.
                const bool ds_games = listed_game.name == "Nintendo DS games";
                //  Shiny Jirachi plays Ruby and Sapphire on a GameCube.
                const bool rse = listed_game.name.endsWith(" Ruby, Sapphire, and Emerald");
                const bool xy = listed_game.name == ThreeDS::XY_LIST_NAME;
                const bool android = listed_game.name == Android::ANDROID_LIST_NAME;
                //  A game of the PC with a program of its own: AI Plays, Drive on its own and Macro.
                const bool forza = listed_game.name == "Forza Horizon";
                //  The two GameCube games in Orre: Pokemon XD is on the Switch 2 too, in its GameCube app.
                const bool xd = listed_game.name.endsWith(" XD: Gale of Darkness");
                const bool colosseum = listed_game.name.endsWith(" Colosseum");
                //  Battles over the network: a game of the PC.
                const bool showdown = listed_game.name.endsWith(" Showdown");
                const auto only = [&](const char* console){
                    bool fine = game_is_for_console(listed_game, console) &&
                        !game_is_for_console(listed_game, "switch") && !game_is_for_console(listed_game, "switch2");
                    for (const char* other : OTHERS){
                        if (QString(other) != QString(console) && game_is_for_console(listed_game, other)){
                            fine = false;
                        }
                    }
                    return fine;
                };
                if (go){
                    go_ok = listed_game.programs == 6 && only("mobile");      //  (the five of AIPlaysAll_PokemonGo.cpp and AI Plays)
                }else if (ps3){
                    ps3_ok = listed_game.programs == 2 && only("ps3");
                }else if (xbox){
                    xbox_ok = listed_game.programs == 2 && only("xbox");
                }else if (wiiu){
                    wiiu_ok = listed_game.programs == (int)WiiU::wiiu_program_count() && only("wiiu");
                }else if (vita){
                    vita_ok = listed_game.programs == (int)Vita::vita_program_count() && only("vita");
                }else if (n3ds){
                    n3ds_ok = listed_game.programs == (int)ThreeDS::program_count() && only("3ds");
                }else if (forza){
                    forza_ok = listed_game.programs == 3 && only("steam");
                }else if (xd){
                    xd_ok = listed_game.programs == 10 && listed_game.consoles == QStringList{"switch2", "gamecube"};
                }else if (colosseum){
                    colosseum_ok = listed_game.programs == 11 && only("gamecube");
                }else if (showdown){
                    showdown_ok = listed_game.programs == 1 && only("steam");
                }else if (android){
                    android_ok = listed_game.programs == (int)Android::android_program_count() && only("mobile");
                }else if (PhoneGame::own_lists().contains(listed_game.name)){
                    if (listed_game.programs >= 1 && only("mobile")){
                        phone_ok++;
                    }
                }else if (usum){
                    usum_ok = listed_game.programs == (int)ThreeDS::usum_program_count() && only("3ds");
                }else if (ds){
                    ds_ok = listed_game.programs == (int)PokemonDS::program_count() && only("3ds");
                }else if (ds_games){
                    ds_games_ok = listed_game.programs == 4 && listed_game.consoles == QStringList{"3ds", "steam"};
                }else if (rse){
                    rse_ok = listed_game.consoles == QStringList{"switch", "switch2", "gamecube"};
                }else if (xy){
                    xy_ok = listed_game.programs == (int)ThreeDS::xy_program_count() && only("3ds");
                }else if (LATER.count(listed_game.name) != 0){
                    if (listed_game.programs == 2 && only(LATER.at(listed_game.name))){
                        later_ok++;
                    }else{
                        retro_wrong = true;
                    }
                }else if (retro){
                    if (listed_game.programs == 2 && only(RETRO_LISTS.at(listed_game.name))){
                        retro_ok++;
                    }else{
                        retro_wrong = true;
                    }
                }else if (game_is_for_console(listed_game, "mgba")){
                    //  The built-in emulator: under "Game Boy", and nowhere else.
                    //  AI Plays and Macro, for the two of Pokemon the Auto Story, and for
                    //  Gold, Silver and Crystal the three shiny hunts.
                    const bool rby = listed_game.name.endsWith(" Red, Blue, and Yellow");
                    const bool gsc = listed_game.name.endsWith(" Gold, Silver, and Crystal");
                    if (listed_game.programs == (gsc ? 6 : rby ? 3 : 2) && only("mgba")){
                        game_boy_ok++;
                    }
                }else{
                    //  (Two games are of the Switch 2 alone: checked below.)
                    const bool switch2_game = listed_game.name.endsWith(" Pokopia") || listed_game.name == "Splatoon Raiders";
                    bool fine = game_is_for_console(listed_game, "switch2") && game_is_for_console(listed_game, "switch") != switch2_game;
                    for (const char* other : OTHERS){
                        if (game_is_for_console(listed_game, other)){
                            fine = false;
                        }
                    }
                    switch_ok = switch_ok && fine;
                }
            }
            if (!go_ok || !ps3_ok || !xbox_ok || !wiiu_ok || !vita_ok || !n3ds_ok || !usum_ok || !xy_ok || !ds_ok || !ds_games_ok || !rse_ok || !android_ok || !forza_ok || !xd_ok || !colosseum_ok || !showdown_ok || retro_ok != 5 || later_ok != (int)LATER.size() || retro_wrong || !switch_ok){
                failed++;
                logger.log("UI test: the games are not divided over the consoles (Pokemon GO for the phone, AI Plays of the PlayStation 3, the original Xbox, the five of BlueRetro, the Xbox 360, Remote Play, the iPhone, the PlayStation Classic and the Wii U for them, the rest for the Switch)", COLOR_RED);
            }
            //  Red/Blue/Yellow, Gold/Silver/Crystal, and "Game Boy" for the rest.
            if (game_boy_ok != 3){
                failed++;
                logger.log("UI test: the three lists of the built-in emulator are not under the Game Boy alone", COLOR_RED);
            }
            //  A program that is for fewer consoles than its game: it still exists, and
            //  the tile counts only the programs for its console.
            {
                const auto count = [&](const char* ending, const char* console){
                    for (size_t c = 0; c < listed.size(); c++){
                        if (listed[c].name.endsWith(ending)){
                            return programs_on_console(listed, listed_programs, (int)c, console);
                        }
                    }
                    return -1;
                };
                const auto of = [&](const char* ending){
                    return count(ending, "");
                };
                const char* const RSE = " Ruby, Sapphire, and Emerald";
                const char* const XD = " XD: Gale of Darkness";
                if (count(RSE, "gamecube") != 2 || count(RSE, "switch") != of(RSE) - 2 || count(XD, "gamecube") != of(XD) - 2 || count(XD, "switch2") != of(XD)){
                    failed++;
                    logger.log("UI test: the programs of a game on more than one console are not divided over them: " +
                        std::to_string(count(RSE, "gamecube")) + " and " + std::to_string(count(RSE, "switch")) + " of " + std::to_string(of(RSE)) + ", " +
                        std::to_string(count(XD, "gamecube")) + " and " + std::to_string(count(XD, "switch2")) + " of " + std::to_string(of(XD)), COLOR_RED);
                }
                for (const char* id : {
                    "PokemonRSE:ShinyJirachi", "PokemonRSE:JirachiCalculator", "PokemonXD:ShinyEevee", "PokemonXD:ClaudePlays",
                    "NintendoSwitch:SwitchWake", "NintendoSwitch:Switch2Wireless",
                }){
                    const bool there = std::any_of(listed_programs.begin(), listed_programs.end(), [&](const HomeProgram& program){
                        return program.id == id && !program.consoles.isEmpty();
                    });
                    if (!there){
                        failed++;
                        logger.log(std::string("UI test: no program is called ") + id + ", which has consoles of its own", COLOR_RED);
                    }
                }
                //  The two games of the Switch 2 alone.
                int switch2_games = 0;
                for (const HomeGame& game : listed){
                    if (game.name.endsWith(" Pokopia") || game.name == "Splatoon Raiders"){
                        switch2_games += game.consoles == QStringList{"switch2"} ? 1 : 0;
                    }
                }
                if (switch2_games != 2){
                    failed++;
                    logger.log("UI test: Pokopia and Splatoon Raiders are not games of the Switch 2 alone", COLOR_RED);
                }
                if (console_of_old_retro("Dreamcast games") != "dreamcast" || console_of_old_retro("PlayStation 3 games") != "gamecube" || console_of_old_retro("") != "gamecube"){
                    failed++;
                    logger.log("UI test: the old console \"retro\" does not become the console of its last game", COLOR_RED);
                }
            }
            if (phone_ok != (int)PhoneGame::own_lists().size()){
                failed++;
                logger.log("UI test: a game of the phone is not in a tile of its own under the phone", COLOR_RED);
            }
            //  A game with AI Plays only: a tile, or a choice of Other Games. Not both, and not neither.
            for (ClaudePlays::GameId id : ClaudePlays::all_games()){
                if (!ClaudePlays::has_only_claude_plays(id)){
                    continue;
                }
                const QString title = QString::fromStdString(ClaudePlays::game_profile(id).title);
                const bool tile = std::any_of(listed.begin(), listed.end(), [&](const HomeGame& game){ return game.name == title; });
                if (tile == ClaudePlays::is_other_games_choice(id)){
                    failed++;
                    logger.log("UI test: " + title.toStdString() + (tile ? " has a tile and is in Other Games too" : " has no tile and is not in Other Games"), COLOR_RED);
                }
            }
        }
        //  The Wii U: the symbols to pair, as typed, and a touch on Claude's
        //  picture, on the GamePad's screen.
        {
            int gx = -1;
            int gy = -1;
            WiiU::touch_point(639, 359, 640, 360, gx, gy);
            int cx = -1;
            int cy = -1;
            WiiU::touch_point(320, 180, 640, 360, cx, cy);
            const bool fine =
                WiiU::sync_code_of("SHDC") == "SHDC" && WiiU::sync_code_of("s h d c") == "SHDC" &&
                WiiU::sync_code_of("0123") == "SHDC" && WiiU::sync_code_of("\xE2\x99\xA0\xE2\x99\xA5\xE2\x99\xA6\xE2\x99\xA3") == "SHDC" &&
                WiiU::sync_code_of("SHD").empty() && WiiU::sync_code_of("SHDX").empty() && WiiU::sync_code_of("SHDCS").empty() &&
                gx == 853 && gy == 479 && cx == 427 && cy == 240;
            if (!fine){
                failed++;
                logger.log("UI test: the Wii U's symbols or touches are not read as they should be", COLOR_RED);
            }
            //  The bridge's STATUS, old (bridge 1) and new, and Vanilla's codes.
            const WiiU::BridgeStatus old_status = WiiU::parse_bridge_status("STATE connected CONSOLE yes");
            const WiiU::BridgeStatus new_status =
                WiiU::parse_bridge_status("STATE connecting CONSOLE no REGION USA FRAMES 42 LAST_ERROR -205");
            const bool bridge_fine =
                old_status.state == "connected" && old_status.paired && old_status.region.empty() && old_status.frames == -1 &&
                new_status.state == "connecting" && !new_status.paired && new_status.region == "USA" &&
                new_status.frames == 42 && new_status.last_error == -205 &&
                WiiU::vanilla_error_text(-205).find("5 GHz") != std::string::npos &&
                WiiU::vanilla_error_text(-4).find("vanilla-pipe") != std::string::npos &&
                WiiU::vanilla_error_text(-999).find("-999") != std::string::npos;
            if (!bridge_fine){
                failed++;
                logger.log("UI test: the Wii U bridge's STATUS or Vanilla's error codes are not read as they should be", COLOR_RED);
            }
        }
        //  The PlayStation Vita: the bits of its buttons, its sticks, the token
        //  as typed, a touch on Claude's picture, and a picture of "shot" (the
        //  game's plane with the shell's over it).
        {
            int tx = -1;
            int ty = -1;
            Vita::touch_point(479, 271, 480, 272, tx, ty);
            auto plane = [](QByteArray& data, uint32_t w, uint32_t h, const std::vector<unsigned char>& rgba){
                const uint32_t fields[] = {w, h, w * 4, 0, (uint32_t)rgba.size()};
                data += "VSHT";
                for (uint32_t field : fields){
                    for (int b = 0; b < 4; b++){
                        data += (char)((field >> (8 * b)) & 0xff);
                    }
                }
                data += QByteArray(reinterpret_cast<const char*>(rgba.data()), (qsizetype)rgba.size());
            };
            QByteArray shot;
            plane(shot, 2, 1, {10, 20, 30, 255, 40, 50, 60, 255});
            plane(shot, 2, 1, {0, 0, 0, 0, 200, 100, 0, 255});
            const QImage picture = Vita::picture_of_shot(shot);
            QByteArray no_shell;
            plane(no_shell, 2, 1, {10, 20, 30, 255, 40, 50, 60, 255});
            plane(no_shell, 0, 0, {});
            const QImage alone = Vita::picture_of_shot(no_shell);
            const std::string token(64, 'a');
            const bool fine =
                Vita::button_bit("CROSS") == 0x4000 && Vita::button_bit("CIRCLE") == 0x2000 &&
                Vita::button_bit("L") == 0x400 && Vita::button_bit("HOME") == 0x10000 && Vita::button_bit("ZL") == 0 &&
                Vita::stick_value(0, false) == 128 && Vita::stick_value(1, false) == 255 && Vita::stick_value(-1, false) == 0 &&
                Vita::stick_value(1, true) == 0 && Vita::stick_value(-1, true) == 255 &&
                Vita::token_of(" " + token + "\n") == token && Vita::token_of(token.substr(1)).empty() &&
                Vita::token_of(std::string(63, 'a') + "g").empty() &&
                tx == 959 && ty == 543 &&
                picture.width() == 2 && picture.height() == 1 &&
                picture.pixel(0, 0) == qRgb(10, 20, 30) && picture.pixel(1, 0) == qRgb(200, 100, 0) &&
                alone.width() == 2 && alone.pixel(1, 0) == qRgb(40, 50, 60) &&
                Vita::picture_of_shot(QByteArray("ERR busy")).isNull();
            if (!fine){
                failed++;
                logger.log("UI test: the Vita's buttons, sticks, token, touches or pictures are not read as they should be", COLOR_RED);
            }
        }
        //  The Nintendo 3DS: the 20 bytes of InputRedirection, the command
        //  that starts NTR's stream, the pieces of a picture put together,
        //  and a touch on the picture of both screens.
        {
            auto u32 = [](const QByteArray& data, int at){
                uint32_t v = 0;
                for (int b = 3; b >= 0; b--){
                    v = (v << 8) | (uint8_t)data[at + b];
                }
                return v;
            };
            const QByteArray none = ThreeDS::input_packet(ThreeDS::PadState());
            ThreeDS::PadState pressed;
            pressed.buttons = {"A", "DOWN", "ZR", "HOME"};
            pressed.touch_x = 320;
            pressed.touch_y = 0;
            pressed.circle_x = 1;
            const QByteArray held = ThreeDS::input_packet(pressed);
            const QByteArray start = ThreeDS::ntr_start_packet(true, 5, 75, 105);
            ThreeDS::FrameAssembler assembler;
            const unsigned char first_bytes[] = {7, 0x01, 2, 0, 0xff, 0xd8, 1};
            const char* first = reinterpret_cast<const char*>(first_bytes);
            const unsigned char last_bytes[] = {7, 0x11, 2, 1, 2, 0xff, 0xd9};
            const char* last = reinterpret_cast<const char*>(last_bytes);
            const char wrong[] = {8, 0x10, 2, 3, 0};
            bool top = false;
            QByteArray jpeg;
            const bool not_yet = !assembler.add(first, sizeof(first_bytes), top, jpeg);
            const bool whole = assembler.add(last, sizeof(last_bytes), top, jpeg);
            const bool missing = !assembler.add(wrong, sizeof(wrong), top, jpeg);
            int tx = -1;
            int ty = -1;
            const bool on_bottom = ThreeDS::touch_point(200, 360, 400, 480, tx, ty);
            int ux = -1;
            int uy = -1;
            const bool on_top = ThreeDS::touch_point(200, 100, 400, 480, ux, uy);
            const QImage both = ThreeDS::both_screens(QImage(), QImage());
            const QImage side(240, 400, QImage::Format_RGB32);
            const bool fine =
                none.size() == 20 && u32(none, 0) == 0xfff && u32(none, 4) == 0x02000000 && u32(none, 8) == 0x007ff7ff &&
                u32(none, 12) == 0x80800081 && u32(none, 16) == 0 &&
                u32(held, 0) == (0xfffu & ~0x1u & ~0x80u) && u32(held, 4) == ((1u << 24) | 0xfffu) &&
                (u32(held, 8) & 0xfff) == 0xdd0 && (u32(held, 8) >> 12) == 0x800 &&
                ((u32(held, 12) >> 8) & 0xff) == 0x2 && u32(held, 16) == 1 &&
                start.size() == 84 && u32(start, 0) == 0x12345678 && u32(start, 12) == 901 &&
                u32(start, 16) == 0x105 && u32(start, 20) == 75 && u32(start, 24) == (210u << 16) &&
                not_yet && whole && top && jpeg == QByteArray("\xff\xd8\x01\x02\xff\xd9", 6) && missing &&
                on_bottom && tx == 160 && ty == 120 && !on_top &&
                both.width() == 400 && both.height() == 480 &&
                ThreeDS::upright(side).width() == 400 && ThreeDS::upright(side).height() == 240;
            if (!fine){
                failed++;
                logger.log("UI test: the 3DS's input, its stream or its touches are not made as they should be", COLOR_RED);
            }
        }
        if (!window.open_game(QString::fromStdString(GAME))){
            failed++;
            logger.log("UI test: the game that the setup chose could not be shown", COLOR_RED);
        }
        save(window, "night-blue-chosen-game");
        window.show_games();
    }
    open_program();
    save(window, "night-blue-program");
    logger.log("UI test: opening the settings");
    window.show_settings();
    save(window, "night-blue-settings");
    //  The search of the settings page: a picture with a word in it, and the
    //  checks.
    if (QLineEdit* search = window.findChild<QLineEdit*>("ppOptionsSearch")){
        search->setText("screen");
        let_run(100);
        save(window, "night-blue-settings-search");
        search->clear();
        let_run(50);
    }
    failed += check_settings_search(window, logger);
    //  The other windows, drawn without being put on the screen, like the
    //  main window in this test (see Main.cpp).
    {
        logger.log("UI test: opening the About window");
        //  With the button that checks for updates, answered by a made-up
        //  GitHub: the test does not use the network.
        //  One that is newer than this build, to show the link as well.
        ScriptedTransport transport;
        transport.answer = releases_answer(
            200, "[{\"tag_name\":\"v0.1.0.9999\",\"draft\":false,\"published_at\":\"2026-11-25T20:13:48Z\"}]"
        );
        std::unique_ptr<QDialog> about = make_about(&window, window.about_info(), &transport);
        about->setAttribute(Qt::WA_DontShowOnScreen, true);
        about->show();
        save(*about, "night-blue-about");
        if (QPushButton* update = about->findChild<QPushButton*>("ppAboutUpdateButton")){
            update->click();
            let_run(100);
            save(*about, "night-blue-about-update");
        }
        about->close();
        about.reset();
    }
    {
        logger.log("UI test: opening the output window");
        LoggerWindow& output = window.output_window();
        if (!output.isVisible()){
            output.setAttribute(Qt::WA_DontShowOnScreen, true);
            output.show();
            save(output, "night-blue-output-log");
            output.hide();
            output.setAttribute(Qt::WA_DontShowOnScreen, false);
        }else{
            save(output, "night-blue-output-log");
        }
    }

    //  The output log, the diagram of the buttons and About are panels over this window, not
    //  windows of their own: one program in one window. Nothing may open next to it.
    failed += check_window_panels(window, logger, [&](const char* name){
        save(window, name);
    });

    //  The other looks: the games and a program.
    struct Look{
        const char* games;
        const char* program;
        UiThemeMode mode;
    };
    const Look LOOKS[] = {
        {"day-blue-games",      "day-blue-program",         UiThemeMode::POCKET_DAY},
        {"classic-light-games", "classic-light-program",    UiThemeMode::DEFAULT_MODE},
        {"classic-dark-games",  "classic-dark-program",     UiThemeMode::DARK_MODE},
    };
    for (const Look& look : LOOKS){
        set_look(look.mode);
        window.show_games();
        save(window, look.games);
        open_program();
        save(window, look.program);
    }

    //  The opened lists of two dropdowns. Last, so that the pictures above
    //  are there whatever happens here.
    struct ListLook{
        const char* name;
        UiThemeMode mode;
    };
    const ListLook LIST_LOOKS[] = {
        {"classic-dark-lists",  UiThemeMode::DARK_MODE},
        {"classic-light-lists", UiThemeMode::DEFAULT_MODE},
        {"day-blue-lists",      UiThemeMode::POCKET_DAY},
        {"night-blue-lists",    UiThemeMode::POCKET_NIGHT},
    };
    for (const ListLook& look : LIST_LOOKS){
        set_look(look.mode);
        open_program();
        let_run(500);
        save_lists(look.name);
    }

    //  An experimental program: its tag in the list, the note in its
    //  header, its options.
    set_look(UiThemeMode::POCKET_NIGHT);
    open_named("Level Trainer");
    let_run(500);
    save(window, "night-blue-level-trainer");
    open_named("Box Namer");
    let_run(500);
    save(window, "night-blue-box-namer");
    open_named("AI Plays");
    let_run(500);
    save(window, "night-blue-claude-plays");
    //  The AI Plays of every other list, here of "Other Games".
    logger.log(std::string("UI test: opening ") + ClaudePlays::OTHER_GAMES_LIST + ", AI Plays");
    if (!window.open_program(ClaudePlays::OTHER_GAMES_LIST, "AI Plays")){
        failed++;
        logger.log(std::string("UI test: could not open ") + ClaudePlays::OTHER_GAMES_LIST + ", AI Plays", COLOR_RED);
    }
    let_run(500);
    save(window, "night-blue-claude-plays-any-game");

    //  Claude: its panel next to a program. The test answers for Claude
    //  and for GitHub itself (Assistant/Assistant_SelfTest.h): the build
    //  machine has no key and uses no network. Everything in front of
    //  those answers is the real thing, so the conversation here also
    //  shows that a change ends up on a branch of its own.
    {
        logger.log("UI test: the panel with Claude, with the test answering for Claude and GitHub");
        Assistant::TestBackend backend;
        const QString folder = out + "/assistant-test";
        QDir().mkpath(folder);
        window.remake_assistant(backend.make_transport(), (folder + "/").toStdString());
        open_program();
        window.show_assistant(true);
        save(window, "night-blue-claude-connect");

        Assistant::Service& service = window.assistant();
        Assistant::Panel& panel = window.assistant_panel();
        QString error;
        service.secrets().set(Assistant::Secret::CLAUDE_API_KEY, "a-key-made-up-for-the-test", error);
        service.secrets().set(Assistant::Secret::GITHUB_TOKEN, "a-token-made-up-for-the-test", error);
        panel.show_start_page();
        save(window, "night-blue-claude-empty");

        //  The keys can be kept in memory only: the box is on the page of the
        //  first key and in the settings, and both follow the switch.
        {
            std::vector<QCheckBox*> boxes;
            for (QCheckBox* box : panel.findChildren<QCheckBox*>()){
                if (box->text() == "Remember the key on this computer"){
                    boxes.push_back(box);
                }
            }
            const auto all_are = [&](bool checked){
                return std::all_of(boxes.begin(), boxes.end(), [&](QCheckBox* box){ return box->isChecked() == checked; });
            };
            bool ok = boxes.size() == 2 && all_are(true) && service.secrets().remembers();
            if (ok){
                boxes[0]->setChecked(false);
                let_run(50);
                ok = !service.secrets().remembers() && all_are(false) && service.secrets().has(Assistant::Secret::CLAUDE_API_KEY);
                boxes[1]->setChecked(true);
                let_run(50);
                ok = ok && service.secrets().remembers() && all_are(true);
            }
            if (!ok){
                failed++;
                logger.log("UI test: the box that keeps the keys in memory only is not on both pages or does not follow the switch", COLOR_RED);
            }
        }

        auto wait_until = [&](const std::function<bool()>& done, const char* what){
            for (int waited = 0; waited < 20000 && !done(); waited += 50){
                let_run(50);
            }
            if (!done()){
                failed++;
                logger.log(std::string("UI test: Claude's panel did not get to ") + what, COLOR_RED);
                return false;
            }
            return true;
        };
        auto find_button = [&](const QString& text){
            QPushButton* found = nullptr;
            for (QPushButton* button : panel.findChildren<QPushButton*>()){
                if (button->text() == text && button->isVisible()){
                    found = button;
                }
            }
            return found;
        };

        //  A question about a run: Claude looks in the log and the source.
        const QString source = QString::fromLatin1(Assistant::TestBackend::SOURCE_FILE);
        backend.claude_calls("read_log", QJsonObject{{"lines", 120}});
        backend.claude_calls("find_files", QJsonObject{{"words", "frlg autostory.cpp"}});
        backend.claude_calls("read_file", QJsonObject{{"path", source}, {"first_line", 40}, {"last_line", 46}});
        backend.claude_says(
            "The run stopped in `C13_02_CHAMPION`: the League was lost **seven times in a row**, and then "
            "the program stops by itself.\n\n"
            "## Where that is\n"
            "`PokemonFRLG_AutoStory.cpp`, line 43:\n\n"
            "```cpp\nif (league_again_losses > 6){\n    throw UserSetupError(env.logger(), \"The League was "
            "lost seven times in a row.\");\n}\n```\n\n"
            "What you can do:\n"
            "- Raise **Extra levels** in the options, so that the team trains further first.\n"
            "- Have the limit changed: say so and I make the change on a branch of its own."
        );
        panel.send("Why did the last run stop?");
        wait_until([&]{ return !service.agent().busy(); }, "the end of an answer");
        save(window, "night-blue-claude-answer");

        //  A change: made, and committed once the user says so.
        backend.claude_calls(
            "edit_file",
            QJsonObject{{"path", source}, {"old_text", "league_again_losses > 6"}, {"new_text", "league_again_losses > 9"}},
            "I will set the limit to ten losses in `PokemonFRLG_AutoStory.cpp`."
        );
        backend.claude_calls(
            "commit_changes",
            QJsonObject{
                {"topic", "League loss limit"},
                {"message", "FRLG Auto Story: stop after ten League losses in a row\n\nThe limit was seven."},
            }
        );
        backend.claude_says(
            "Committed to `claude/league-loss-limit`. Open the pull request with the button above: its build "
            "takes about 7 minutes. Tell me when it is done and I will look whether it passed."
        );
        panel.send("Make it ten losses.");
        if (wait_until([&]{ return find_button("Commit") != nullptr; }, "the question whether to commit")){
            save(window, "night-blue-claude-commit-question");
            find_button("Commit")->click();
        }
        wait_until([&]{ return !service.agent().busy(); }, "the end of the commit");
        save(window, "night-blue-claude-committed");

        const QString branch = "claude/league-loss-limit";
        const bool committed =
            backend.has_branch(branch) &&
            backend.file_on(branch, source).contains("league_again_losses > 9){\r\n") &&
            backend.file_on(Assistant::TestBackend::BASE_BRANCH, source).contains("league_again_losses > 6){\r\n") &&
            backend.requests_to_claude() == 7 &&
            service.workspace().branch() == branch &&
            service.workspace().changes().empty();
        if (committed){
            logger.log(
                "Assistant test: the conversation ended in a commit on a branch of its own, with the base "
                "branch as it was.",
                COLOR_BLUE
            );
        }else{
            failed++;
            logger.log("Assistant test: the conversation did not end in the commit it should have made.", COLOR_RED);
        }

        //  The chat can be asked to look at the game (the tool look_at_game).
        //  Here the real hook of the window answers, with whatever program
        //  is open and whatever its video gives: a picture (a JPEG) or, with
        //  no video, the reason why not, and a name that is no part of the
        //  screen is refused with the list of the parts.
        {
            const Assistant::Tool* look = service.tools().find("look_at_game");
            const auto ask = [&](const QJsonObject& input){
                Assistant::ToolResult answer = Assistant::ToolResult::error("The tool did not answer.");
                if (look != nullptr){
                    look->run(input, Assistant::ToolCallContext(), [&](Assistant::ToolResult result){
                        answer = std::move(result);
                    });
                }
                return answer;
            };
            const Assistant::ToolResult any = ask(QJsonObject());
            const bool picture = !any.is_error && any.image.size() > 3 &&
                (unsigned char)any.image[0] == 0xff && (unsigned char)any.image[1] == 0xd8 && !any.text.isEmpty();
            const Assistant::ToolResult wrong_area = ask(QJsonObject{{"area", "the moon"}});
            const Assistant::ToolResult no_console = ask(QJsonObject{{"console", 99}});
            const bool fine =
                look != nullptr &&
                (picture || (any.is_error && !any.text.isEmpty() && any.image.isEmpty())) &&
                wrong_area.is_error && wrong_area.text.contains("bottom-right") && wrong_area.image.isEmpty() &&
                (no_console.is_error ? no_console.image.isEmpty() && !no_console.text.isEmpty() : false);
            if (fine){
                logger.log(
                    std::string("Assistant test: the chat's look at the game ") +
                    (picture ? "gave a picture of the open program's video." : "said why there is no picture: ") +
                    (picture ? "" : any.text.left(110).toStdString()),
                    COLOR_BLUE
                );
            }else{
                failed++;
                logger.log("Assistant test: the chat's look at the game did not answer as it should have.", COLOR_RED);
            }
        }

        //  A program in which Claude plays (Assistant/Assistant_Play.h): it
        //  talks to Claude from a thread of its own, through this same
        //  connection. Here the "program" is a task that answers a look and
        //  a press with made-up results.
        {
            backend.claude_calls("look", QJsonObject(), "I look at the screen first.");
            backend.claude_calls("press", QJsonObject{{"buttons", QJsonArray{"A"}}});
            backend.claude_says("Nothing more to do here.");
            const int requests_before = backend.requests_to_claude();
            struct Played{
                std::string unavailable = "?";
                std::vector<Assistant::PlayEvent> events;
                Assistant::PlayUsage usage;
                size_t picture_bytes = 0;
            };
            Played played;
            CancellableHolder<CancellableScope> scope;
            AsyncTask task = GlobalThreadPools::unlimited_normal().dispatch_now_blocking([&played, &scope]{
                try{
                    played.unavailable = Assistant::PlaySession::why_unavailable(scope);
                    Assistant::PlaySession::Setup setup;
                    setup.model = "claude-haiku-5-5";
                    setup.system = NintendoSwitch::PokemonFRLG::claude_plays_instructions(false);
                    setup.tools = NintendoSwitch::PokemonFRLG::claude_plays_tools(false);
                    Assistant::PlaySession session(std::move(setup));
                    session.start("Goal: a test of the interface.");
                    for (int round = 0; round < 3; round++){
                        const Assistant::PlayEvent event = session.wait(scope);
                        played.events.push_back(event);
                        if (event.kind != Assistant::PlayEvent::Kind::CALL){
                            break;
                        }
                        Assistant::PlayResult result;
                        result.text = "Screen: made up for the test.";
                        if (event.call.name == "look"){
                            ImageRGB32 frame(1280, 720);
                            frame.fill(0xff204060);
                            result.image = Assistant::play_picture(frame, 240, 160, 2);
                            played.picture_bytes = result.image.size();
                        }
                        session.finish(event.call, std::move(result));
                    }
                    played.usage = session.usage();
                }catch (...){
                    //  Stopped by the scope: what was seen so far tells.
                }
            });
            for (int waited = 0; waited < 20000 && !task.is_finished(); waited += 20){
                let_run(20);
            }
            if (!task.is_finished()){
                scope.cancel(nullptr);
            }
            task.wait_and_ignore_exceptions();
            //  What the session posted on its way out.
            let_run(100);
            const bool played_well =
                played.unavailable.empty() &&
                played.events.size() == 3 &&
                played.events[0].kind == Assistant::PlayEvent::Kind::CALL &&
                played.events[0].call.name == "look" &&
                played.events[0].said == "I look at the screen first." &&
                played.events[1].kind == Assistant::PlayEvent::Kind::CALL &&
                played.events[1].call.name == "press" &&
                played.events[1].call.input == "{\"buttons\":[\"A\"]}" &&
                played.events[2].kind == Assistant::PlayEvent::Kind::ANSWERED &&
                played.picture_bytes > 100 &&
                played.usage.requests == 3 &&
                backend.requests_to_claude() == requests_before + 3;
            if (played_well){
                logger.log(
                    "Assistant test: a program's thread played three turns with Claude (a look with its "
                    "picture, a press, the end).",
                    COLOR_BLUE
                );
            }else{
                failed++;
                logger.log(
                    "Assistant test: a program's thread did not play as it should have: " +
                    std::to_string(played.events.size()) + " events, " + std::to_string(played.usage.requests) +
                    " requests, a picture of " + std::to_string(played.picture_bytes) + " bytes. " + played.unavailable,
                    COLOR_RED
                );
            }
        }

        //  The AI Plays of every game (ClaudePlays/ClaudePlays_AnyGame.h):
        //  a whole session through that same connection, with a console that
        //  is made up here. Its picture changes with every press, so what
        //  the program says about the screen is part of the test.
        {
            backend.claude_calls("look", QJsonObject(), "I look at the screen first.");
            backend.claude_calls("press", QJsonObject{{"buttons", QJsonArray{"A", "DOWN"}}, {"read", "bottom"}});
            backend.claude_calls("hold", QJsonObject{{"left_stick", "up"}, {"buttons", QJsonArray{"B"}}, {"ms", 400}});
            backend.claude_calls("note", QJsonObject{{"text", "The menu is open."}});
            backend.claude_calls("done", QJsonObject{{"reached", true}, {"summary", "Looked, pressed and walked."}});
            const int requests_before = backend.requests_to_claude();

            struct MadeUpConsole : public ClaudePlays::PlayConsole{
                std::vector<std::string> did;
                int presses = 0;
                size_t read_width = 0;
                size_t read_height = 0;
                //  What the game's readers say they see: empty, as in a game
                //  without readers.
                std::string seen;
                virtual const ClaudePlays::PadLayout& layout() const override{
                    return ClaudePlays::pro_controller_layout();
                }
                virtual void hold(const ClaudePlays::PadInput& input, std::chrono::milliseconds duration) override{
                    std::string line = "hold";
                    for (const std::string& button : input.buttons){
                        line += " " + button;
                    }
                    if (input.stick_y > 0.9){
                        line += " stick-up";
                    }
                    did.push_back(line + " " + std::to_string(duration.count()));
                    presses++;
                }
                virtual void mash(const std::string& button, std::chrono::milliseconds) override{
                    did.push_back("mash " + button);
                }
                virtual void wait(std::chrono::milliseconds) override{}
                virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
                    //  A lighter band of 80 lines that moves down with every
                    //  press: a ninth of the picture where it was, and a ninth
                    //  where it is now.
                    std::vector<uint32_t> pixels((size_t)1280 * 720, 0xff204060);
                    const size_t top = (size_t)(presses % 6) * 80;
                    std::fill(pixels.begin() + top * 1280, pixels.begin() + (top + 80) * 1280, 0xffd0d8e8);
                    use(ImageViewRGB32(pixels.data(), 1280 * sizeof(uint32_t), 1280, 720));
                    return true;
                }
                virtual std::string read_text(const ImageViewRGB32& picture) override{
                    read_width = picture.width();
                    read_height = picture.height();
                    return "Start Game\n";
                }
                virtual std::string sees(const ImageViewRGB32&) override{
                    return seen;
                }
            };
            struct TestHost : public ClaudePlays::Host{
                CancellableHolder<CancellableScope> cancel;
                std::vector<std::string> lines;
                uint64_t actions = 0;
                //  An AI that says that the goal is reached is asked to check
                //  it: a test of its own (the others count the requests).
                std::atomic<bool> checks{false};
                virtual void log(const std::string& text, Color) override{ lines.push_back(text); }
                virtual void show(const std::string&, Color) override{}
                virtual void count(uint64_t done, const Assistant::PlayUsage&) override{ actions = done; }
                virtual CancellableScope& scope() override{ return cancel; }
                virtual bool asks_to_check() const override{ return checks; }
            };
            MadeUpConsole console;
            TestHost host;
            ClaudePlays::Ending ending;
            std::vector<std::string> results;
            bool jpeg = false;
            AsyncTask task = GlobalThreadPools::unlimited_normal().dispatch_now_blocking([&]{
                try{
                    ClaudePlays::GameFacts facts;
                    facts.name = "a game made up for the test";
                    //  The game, with what it hands back kept for the checks.
                    struct Watched : public ClaudePlays::AnyGame{
                        using ClaudePlays::AnyGame::AnyGame;
                        std::vector<std::string>* results = nullptr;
                        bool* jpeg = nullptr;
                        virtual Assistant::PlayResult run(const Assistant::PlayCall& call) override{
                            Assistant::PlayResult result = ClaudePlays::AnyGame::run(call);
                            results->push_back(result.text);
                            if (result.image.size() > 3 &&
                                (unsigned char)result.image[0] == 0xff && (unsigned char)result.image[1] == 0xd8
                            ){
                                *jpeg = true;
                            }
                            return result;
                        }
                    };
                    Watched game(console, facts, ClaudePlays::AnyGameOptions());
                    game.results = &results;
                    game.jpeg = &jpeg;
                    Assistant::PlaySession session(ClaudePlays::make_setup(game, ClaudePlays::Model::HAIKU));
                    ending = ClaudePlays::play(host, game, session, "A test of the interface.", ClaudePlays::Limits());
                }catch (...){
                    //  Stopped by the scope: what was done so far tells.
                }
            });
            for (int waited = 0; waited < 30000 && !task.is_finished(); waited += 20){
                let_run(20);
            }
            if (!task.is_finished()){
                host.cancel.cancel(nullptr);
            }
            task.wait_and_ignore_exceptions();
            let_run(100);
            const bool played_well =
                ending.reached && !ending.failed && ending.actions == 3 && host.actions == 3 &&
                backend.requests_to_claude() == requests_before + 5 &&
                console.did == std::vector<std::string>{"hold A 150", "hold DOWN 110", "hold B stick-up 400"} &&
                results.size() == 3 &&
                results[0] == "Screen: still now. [A picture of the screen.]" &&
                jpeg &&
                results[1] ==
                    "Pressed A, DOWN. Screen: 22% of the picture differs from before the action; still now.\n"
                    "Text in its bottom part, as the program reads it:\nStart Game" &&
                console.read_width == 1280 && console.read_height == 360 &&
                results[2].rfind("Held left stick up + B for 400 ms. Screen: 22% of the picture differs", 0) == 0;
            //  The reaction time: every turn of Claude and every action is
            //  timed, in the log of each action and in the summary.
            bool timed_lines = !host.lines.empty();
            size_t timed_actions = 0;
            for (const std::string& line : host.lines){
                if (line.rfind("AI Plays:   ", 0) == 0){
                    timed_actions++;
                    timed_lines = timed_lines && line.find(" (the AI ") != std::string::npos &&
                        line.find(" s, the console ") != std::string::npos;
                }
            }
            const bool timed =
                ending.timing.turns == 5 && ending.timing.actions == 3 && timed_lines && timed_actions == 3 &&
                ending.summary.find("Reaction time: the AI ") != std::string::npos &&
                ClaudePlays::seconds_line(1.96) == "2.0 s";
            ClaudePlays::Timing made_up;
            made_up.thought(1.0);
            made_up.thought(3.0);
            made_up.acted(0.5);
            const bool timing_reads =
                ClaudePlays::timing_line(made_up, "the AI") ==
                    "Reaction time: the AI 2.0 s a turn (slowest 3.0 s), the console 0.5 s an action." &&
                ClaudePlays::timing_line(ClaudePlays::Timing(), "the AI").empty();
            if (!timed || !timing_reads){
                failed++;
                logger.log(
                    "Assistant test: the reaction time of a session is not told as it should be: " +
                    std::to_string(ending.timing.turns) + " turns, " + std::to_string(ending.timing.actions) +
                    " actions timed; " + ending.summary + " | " + ClaudePlays::timing_line(made_up, "the AI"),
                    COLOR_RED
                );
            }
            if (played_well){
                logger.log(
                    "Assistant test: Claude played a session of any game on a made-up console (a look as a "
                    "JPEG, presses with the text read after them, a stick held, a note, done).",
                    COLOR_BLUE
                );
            }else{
                failed++;
                logger.log(
                    "Assistant test: the session of any game did not go as it should have: " + ending.summary +
                    " | " + std::to_string(console.did.size()) + " inputs, " + std::to_string(results.size()) +
                    " results" + (jpeg ? "" : ", no JPEG"),
                    COLOR_RED
                );
                for (const std::string& line : results){
                    logger.log("Assistant test:   a result: " + line, COLOR_RED);
                }
                for (const std::string& line : console.did){
                    logger.log("Assistant test:   an input: " + line, COLOR_RED);
                }
            }

            //  The readers of a game (ClaudePlays/ClaudePlays_Sees.h): what
            //  they recognize ends the result, after the Screen line and
            //  before the notes of a picture; with no reader, or nothing
            //  recognized, the result is as it was.
            {
                MadeUpConsole reading;
                ClaudePlays::GameFacts facts;
                facts.name = "a game made up for the test";
                ClaudePlays::AnyGame game(reading, facts, ClaudePlays::AnyGameOptions());
                Assistant::PlayCall look;
                look.name = "look";
                look.input = "{}";
                const std::string without = game.run(look).text;
                reading.seen = "the main menu";
                const std::string with_one = game.run(look).text;
                reading.seen = "a white dialog box and a blue message box";
                const std::string with_two = game.run(look).text;
                Assistant::PlayCall press;
                press.name = "press";
                press.input = "{\"buttons\": [\"A\"]}";
                const std::string pressed = game.run(press).text;
                const bool readers_work =
                    without == "Screen: still now. [A picture of the screen.]" &&
                    with_one == "Screen: still now. The program sees: the main menu. [A picture of the screen.]" &&
                    with_two ==
                        "Screen: still now. The program sees: a white dialog box and a blue message box. "
                        "[A picture of the screen.]" &&
                    pressed.rfind("Pressed A. Screen: 22% of the picture differs from before the action; still now. "
                        "The program sees: a white dialog box and a blue message box.", 0) == 0;
                if (readers_work){
                    logger.log(
                        "Assistant test: what the readers of a game recognize ends the result (and only then).",
                        COLOR_BLUE
                    );
                }else{
                    failed++;
                    logger.log("Assistant test: failed: the readers of a game in a result", COLOR_RED);
                    for (const std::string& line : {without, with_one, with_two, pressed}){
                        logger.log("Assistant test:   a result: " + line, COLOR_RED);
                    }
                }
            }

            //  An action that changes nothing, again and again (ClaudePlays/
            //  ClaudePlays_Tries.h): the third result says so, and a
            //  conversation that starts over knows what was tried.
            {
                struct StuckConsole : public MadeUpConsole{
                    //  The stream does not stand still.
                    bool fresh = true;
                    //  A wait takes as long as it says.
                    bool waits = false;
                    //  The screen is another one from so many pictures on.
                    int changes_at = 0;
                    virtual void hold(const ClaudePlays::PadInput& input, std::chrono::milliseconds) override{
                        did.push_back(input.buttons.empty() ? "stick" : input.buttons[0]);
                    }
                    virtual void wait(std::chrono::milliseconds duration) override{
                        if (waits){
                            std::this_thread::sleep_for(duration);
                        }
                    }
                    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
                        if (changes_at > 0 && --changes_at == 0){
                            presses++;
                        }
                        return MadeUpConsole::screen(use);
                    }
                    virtual bool picture_is_new() const override{
                        return fresh;
                    }
                };
                ClaudePlays::GameFacts facts;
                facts.name = "a game made up for the test";
                StuckConsole stuck;
                ClaudePlays::AnyGame game(stuck, facts, ClaudePlays::AnyGameOptions());
                Assistant::PlayCall press;
                press.name = "press";
                Assistant::PlayCall look;
                look.name = "look";
                look.input = "{}";
                std::vector<std::string> texts;
                for (const char* input : {
                    "{\"buttons\": [\"A\"]}", "{\"buttons\": [\"A\"], \"read\": \"bottom\"}", "{\"buttons\":[\"A\"],\"look\":\"full\"}",
                }){
                    press.input = input;
                    texts.push_back(game.run(press).text);
                    texts.push_back(game.run(look).text);
                }
                const std::string SAME = "Pressed A. Screen: the same as before the action; still now.";
                const std::string LOOKED = "Screen: still now. [A picture of the screen.]";
                const std::string TOLD = "\nThe program: 3 actions left this screen as it was, as far as it can tell: ";
                bool told_well =
                    texts[0] == SAME && texts[2].rfind(SAME + "\nText in its bottom part", 0) == 0 &&
                    texts[4].rfind(
                        SAME + " [A picture of the screen.]" + TOLD + "press {\"buttons\":[\"A\"]} (3 times). ", 0
                    ) == 0 &&
                    texts[1] == LOOKED && texts[5] == LOOKED;
                //  Not of a screen that came by itself since.
                told_well = told_well && game.tried() == "press {\"buttons\":[\"A\"]} (3 times)";
                stuck.presses++;
                told_well = told_well && game.tried().empty();

                //  Nothing is said of a stream that stands still, and a wait
                //  is not an action.
                StuckConsole still;
                still.fresh = false;
                ClaudePlays::AnyGame unsure(still, facts, ClaudePlays::AnyGameOptions());
                press.input = "{\"buttons\": [\"A\"]}";
                for (int time = 0; time < 3; time++){
                    const std::string text = unsure.run(press).text;
                    told_well = told_well && text == SAME && unsure.tried().empty();
                }
                still.fresh = true;
                told_well = told_well && unsure.tried().empty();
                Assistant::PlayCall pause;
                pause.name = "wait";
                pause.input = "{\"ms\": 1000}";
                for (int time = 0; time < 5; time++){
                    const std::string text = unsure.run(pause).text;
                    told_well = told_well && text.find("The program:") == std::string::npos && unsure.tried().empty();
                }

                //  A touch counts at the next picture, once what it did can be
                //  on it, also where the picture comes a second late.
                StuckConsole phone;
                ClaudePlays::AnyGameOptions late;
                late.timing.video_delay_ms = 1000;
                ClaudePlays::AnyGame touched(phone, facts, late);
                Assistant::PlayCall touch;
                touch.name = "touch";
                touch.input = "{\"x\": 10, \"y\": 20}";
                texts.push_back(touched.run(look).text);
                for (int time = 0; time < 3; time++){
                    touched.done(touch);
                    let_run(500);
                    texts.push_back(touched.run(look).text);
                    let_run(1000);
                    texts.push_back(touched.run(look).text);
                }
                for (size_t index = 6; index < 12; index++){
                    told_well = told_well && texts[index] == LOOKED;
                }
                told_well = told_well &&
                    texts[12].rfind(LOOKED + TOLD + "touch {\"x\":10,\"y\":20} (3 times). ", 0) == 0;
                //  Not in the result of a look that saw the screen change.
                for (bool changes : {false, true}){
                    //  (A look in the same answer waits for what the touch did.)
                    StuckConsole screen;
                    screen.waits = true;
                    ClaudePlays::AnyGame game_of_touches(screen, facts, ClaudePlays::AnyGameOptions());
                    game_of_touches.run(look);
                    for (int time = 0; time < 3; time++){
                        game_of_touches.done(touch);
                        screen.changes_at = changes && time == 2 ? 2 : 0;
                        texts.push_back(game_of_touches.run(look).text);
                    }
                    const bool told = texts.back().find(TOLD + "touch {\"x\":10,\"y\":20} (3 times). ") != std::string::npos;
                    told_well = told_well && told != changes;
                }

                //  Nor when a press shows something for a moment, a little late:
                //  the look behind it sees that, and then it is gone.
                StuckConsole notice;
                ClaudePlays::AnyGame noticed(notice, facts, ClaudePlays::AnyGameOptions());
                for (int time = 0; time < 3; time++){
                    texts.push_back(noticed.run(press).text);
                    told_well = told_well && texts.back() == SAME;
                    notice.changes_at = 2;
                    noticed.run(look);
                    notice.presses--;
                }

                const QJsonObject buttons{{"buttons", QJsonArray{"A"}}};
                backend.claude_calls("press", buttons);
                backend.claude_calls("press", buttons);
                backend.claude_calls("done", QJsonObject{{"reached", false}, {"summary", "Nothing moves."}});
                StuckConsole again;
                TestHost again_host;
                ClaudePlays::Ending again_ending;
                AsyncTask again_task = GlobalThreadPools::unlimited_normal().dispatch_now_blocking([&]{
                    try{
                        ClaudePlays::AnyGame again_game(again, facts, ClaudePlays::AnyGameOptions());
                        Assistant::PlaySession session(ClaudePlays::make_setup(again_game, ClaudePlays::Model::HAIKU));
                        //  The conversation starts over after every action.
                        ClaudePlays::Limits limits;
                        limits.restart_at_tokens = 1;
                        again_ending = ClaudePlays::play(again_host, again_game, session, "A test of the interface.", limits);
                    }catch (...){
                        //  Stopped by the scope: what was done so far tells.
                    }
                });
                for (int waited = 0; waited < 30000 && !again_task.is_finished(); waited += 20){
                    let_run(20);
                }
                if (!again_task.is_finished()){
                    again_host.cancel.cancel(nullptr);
                }
                again_task.wait_and_ignore_exceptions();
                let_run(100);
                std::string first;
                const QJsonArray messages = QJsonDocument::fromJson(backend.last_request()).object().value("messages").toArray();
                if (messages.size() == 1){
                    const QJsonValue content = messages[0].toObject().value("content");
                    first = (content.isArray() ? content.toArray()[0].toObject().value("text") : content).toString().toStdString();
                }
                const bool remembered =
                    again_ending.actions == 2 && !again_ending.failed &&
                    first.find(
                        "Tried on the screen as it is now, which was the same again afterwards: "
                        "press {\"buttons\":[\"A\"]} (2 times)."
                    ) != std::string::npos;
                if (told_well && remembered){
                    logger.log(
                        "Assistant test: an action that changes nothing three times is told, and a conversation that starts "
                        "over knows of it.",
                        COLOR_BLUE
                    );
                }else{
                    failed++;
                    logger.log("Assistant test: failed: an action that changes nothing again and again", COLOR_RED);
                    for (const std::string& line : texts){
                        logger.log("Assistant test:   a result: " + line, COLOR_RED);
                    }
                    logger.log("Assistant test:   the new conversation: " + first, COLOR_RED);
                }
            }

            //  "The goal is reached" is checked first: the AI gets the goal and a
            //  picture, and says it once more. It is asked again when it did
            //  something since, and what it says last is what counts.
            {
                const QJsonObject press{{"buttons", QJsonArray{"A"}}};
                const QJsonObject look{{"image", false}};
                const auto done = [](bool reached, const char* summary){
                    return QJsonObject{{"reached", reached}, {"summary", summary}};
                };
                struct Check{
                    const char* name;
                    std::vector<std::pair<QString, QJsonObject>> calls;
                    size_t asked;
                    bool reached;
                    size_t presses;
                    const char* summary;
                    uint64_t max_actions = 0;
                    size_t looks = 0;
                };
                const std::vector<Check> cases{
                    {"it is", {{"press", press}, {"done", done(true, "Won.")}, {"done", done(true, "Won, I see it.")}},
                        1, true, 1, "The AI says the goal is reached. Won, I see it."},
                    {"it was not yet", {{"done", done(true, "Won.")}, {"press", press}, {"done", done(true, "Now.")}, {"done", done(true, "Yes.")}},
                        2, true, 1, "The AI says the goal is reached. Yes."},
                    {"it cannot be", {{"done", done(true, "Won.")}, {"done", done(false, "The door is shut.")}},
                        1, false, 0, "The AI says the goal is not reached. The door is shut."},
                    {"it says itself that it is not", {{"done", done(false, "The door is shut.")}},
                        0, false, 0, "The AI says the goal is not reached. The door is shut."},
                    {"it is, after a look", {{"done", done(true, "Won.")}, {"look", look}, {"done", done(true, "Yes.")}},
                        1, true, 0, "The AI says the goal is reached. Yes.", 0, 1},
                    {"the session ends at a look", {{"done", done(true, "Won.")}, {"look", look}, {"look", look}},
                        1, true, 0, "The AI says the goal is reached. Won. (It was checking that when the session ended: Stopped after", 1, 1},
                    {"the session ends at a press", {{"done", done(true, "Won.")}, {"press", press}, {"look", look}},
                        1, false, 1, "Stopped after 1 actions", 1},
                };
                size_t checked_well = 0;
                for (const Check& item : cases){
                    for (const auto& [tool, input] : item.calls){
                        backend.claude_calls(tool, input);
                    }
                    const int before = backend.requests_to_claude();
                    MadeUpConsole check_console;
                    TestHost check_host;
                    check_host.checks = true;
                    ClaudePlays::Ending check_ending;
                    AsyncTask check_task = GlobalThreadPools::unlimited_normal().dispatch_now_blocking([&]{
                        try{
                            ClaudePlays::GameFacts facts;
                            facts.name = "a game made up for the test";
                            ClaudePlays::AnyGame game(check_console, facts, ClaudePlays::AnyGameOptions());
                            Assistant::PlaySession session(ClaudePlays::make_setup(game, ClaudePlays::Model::HAIKU));
                            ClaudePlays::Limits limits;
                            if (item.max_actions > 0){
                                limits.max_actions = item.max_actions;
                            }
                            check_ending = ClaudePlays::play(check_host, game, session, "Win the first battle.", limits);
                        }catch (...){
                            //  Stopped by the scope: what was done so far tells.
                        }
                    });
                    for (int waited = 0; waited < 30000 && !check_task.is_finished(); waited += 20){
                        let_run(20);
                    }
                    if (!check_task.is_finished()){
                        check_host.cancel.cancel(nullptr);
                    }
                    check_task.wait_and_ignore_exceptions();
                    let_run(100);
                    size_t asked = 0;
                    for (const std::string& line : check_host.lines){
                        asked += line.find("asked to check it") != std::string::npos ? 1 : 0;
                    }
                    //  The question itself, in the last request. (Not where the
                    //  AI looked or pressed after it: the API has it by then.)
                    const QByteArray last_request = backend.last_request();
                    const bool question = item.asked == 0 || item.looks > 0 || item.max_actions > 0 || (
                        last_request.contains("The goal, word for word: \\\"Win the first battle.\\\"") &&
                        last_request.contains("The picture shows the screen as it is.") &&
                        last_request.contains("image/jpeg")
                    );
                    if (check_ending.failed || check_ending.reached != item.reached || asked != item.asked || !question ||
                        check_console.did.size() != item.presses || check_ending.actions != item.presses + item.looks ||
                        backend.requests_to_claude() - before != (int)item.calls.size() ||
                        check_ending.summary.rfind(item.summary, 0) != 0
                    ){
                        failed++;
                        logger.log(
                            std::string("Assistant test: failed: the check of a goal that is reached, where ") + item.name + ": " +
                            std::to_string(asked) + " times asked" + (question ? "" : ", not with the goal and a picture") + ", " +
                            std::to_string(check_console.did.size()) + " presses, " +
                            std::to_string(backend.requests_to_claude() - before) + " requests; " + check_ending.summary,
                            COLOR_RED
                        );
                    }else{
                        checked_well++;
                    }
                }
                logger.log(
                    "Assistant test: \"the goal is reached\" is checked first: " + std::to_string(checked_well) + " of " +
                    std::to_string(cases.size()) + " as they should be.",
                    checked_well == cases.size() ? COLOR_BLUE : COLOR_RED
                );
            }

            //  Several calls in one answer where the session ends: at the last
            //  action and at the cost, a "done" behind another call counts, and
            //  nothing more is run. A last turn that does not come does not make
            //  the session a failed one.
            {
                const QJsonObject press{{"buttons", QJsonArray{"A"}}};
                const QJsonObject note{{"text", "There."}};
                const QJsonObject done{{"reached", true}, {"summary", "There."}};
                using Calls = std::vector<std::pair<QString, QJsonObject>>;
                struct Case{
                    const char* name;
                    std::vector<Calls> answers;
                    uint64_t max_actions;
                    double max_cost;
                    bool reached;
                    size_t presses;
                    int requests;       //  0: not counted (one that fails is tried again).
                    const char* summary;
                };
                const std::vector<Case> cases{
                    {"done behind a note, with the last action", {{{"press", press}, {"note", note}, {"done", done}}},
                        1, 0, true, 1, 1, "The AI says the goal is reached."},
                    {"done behind a note, in the turn after the last action", {{{"press", press}, {"press", press}}, {{"note", note}, {"done", done}}},
                        1, 0, true, 1, 2, "The AI says the goal is reached."},
                    {"one more press instead of done", {{{"press", press}}, {{"press", press}}},
                        1, 0, false, 1, 2, "Stopped after 1 actions"},
                    {"a tool that does not exist behind the last action", {{{"press", press}, {"no_such_tool", note}}, {{"press", press}}},
                        1, 0, false, 1, 2, "Stopped after 1 actions"},
                    {"done behind a press, over the cost", {{{"press", press}, {"done", done}}},
                        10, 0.000001, true, 0, 1, "The AI says the goal is reached."},
                    {"two presses, over the cost", {{{"press", press}, {"press", press}}},
                        10, 0.000001, false, 0, 1, "Stopped at a cost of about"},
                    {"no answer after the last action", {{{"press", press}}},
                        1, 0, false, 1, 0, "Stopped after 1 actions, the most this session may take. 1 action, "},
                };
                size_t ended_well = 0;
                for (const Case& item : cases){
                    for (const Calls& calls : item.answers){
                        backend.claude_calls_at_once(calls);
                    }
                    const int before = backend.requests_to_claude();
                    MadeUpConsole last_console;
                    TestHost last_host;
                    ClaudePlays::Ending last;
                    AsyncTask last_task = GlobalThreadPools::unlimited_normal().dispatch_now_blocking([&]{
                        try{
                            ClaudePlays::GameFacts facts;
                            facts.name = "a game made up for the test";
                            ClaudePlays::AnyGame game(last_console, facts, ClaudePlays::AnyGameOptions());
                            Assistant::PlaySession session(ClaudePlays::make_setup(game, ClaudePlays::Model::HAIKU));
                            ClaudePlays::Limits limits;
                            limits.max_actions = item.max_actions;
                            limits.max_cost = item.max_cost;
                            last = ClaudePlays::play(last_host, game, session, "A test of the interface.", limits);
                        }catch (...){
                            //  Stopped by the scope: what was done so far tells.
                        }
                    });
                    for (int waited = 0; waited < 60000 && !last_task.is_finished(); waited += 20){
                        let_run(20);
                    }
                    if (!last_task.is_finished()){
                        last_host.cancel.cancel(nullptr);
                    }
                    last_task.wait_and_ignore_exceptions();
                    let_run(100);
                    const int requests = backend.requests_to_claude() - before;
                    if (last.reached != item.reached || last.failed || last_console.did.size() != item.presses ||
                        last.actions != item.presses || (item.requests > 0 && requests != item.requests) ||
                        last.summary.rfind(item.summary, 0) != 0
                    ){
                        failed++;
                        logger.log(
                            std::string("Assistant test: failed: the end of a session with ") + item.name + ": " +
                            std::to_string(last_console.did.size()) + " presses, " + std::to_string(requests) +
                            " requests; " + last.summary,
                            COLOR_RED
                        );
                    }else{
                        ended_well++;
                    }
                }
                logger.log(
                    "Assistant test: the end of a session with several calls in one answer: " +
                    std::to_string(ended_well) + " of " + std::to_string(cases.size()) + " as they should be.",
                    ended_well == cases.size() ? COLOR_BLUE : COLOR_RED
                );
            }

            //  The same game, played by another AI program: through the program's
            //  server, on a real socket of this computer, with a client that
            //  is made up here and speaks as one does. The program's thread
            //  serves, this thread is the client and the interface at once.
            {
                const std::string gate_token = "5f2c9a41d07e3b86a1c4e95d2f08b7a63c1de4f9082a7b5c6d3e1f0a9b8c7d6e";
                MadeUpConsole gate_console;
                TestHost gate_host;
                ClaudePlays::Ending gate_ending;
                std::atomic<int> gate_port(0);
                std::string gate_start_error;
                AsyncTask gate_task = GlobalThreadPools::unlimited_normal().dispatch_now_blocking([&]{
                    try{
                        ClaudePlays::GameFacts facts;
                        facts.name = "a game made up for the test";
                        ClaudePlays::AnyGameOptions options;
                        options.external = true;
                        ClaudePlays::AnyGame game(gate_console, facts, options);
                        Assistant::McpSession::Setup setup;
                        setup.version = "self-test";
                        setup.instructions = game.instructions();
                        setup.tools = ClaudePlays::external_tools(game);
                        setup.token = gate_token;
                        Assistant::McpSession server(std::move(setup));
                        gate_start_error = server.start(gate_host.scope());
                        if (!gate_start_error.empty()){
                            return;
                        }
                        gate_port = server.port();
                        gate_ending = ClaudePlays::serve_external(
                            gate_host, game, server, ClaudePlays::Limits(), std::chrono::seconds(60)
                        );
                    }catch (...){
                        //  Stopped by the scope: what was done so far tells.
                    }
                });
                for (int waited = 0; waited < 10000 && gate_port == 0 && !gate_task.is_finished(); waited += 20){
                    let_run(20);
                }

                std::vector<std::string> gate_wrong;
                const auto gate = [&](bool fine, const std::string& what){
                    if (!fine){
                        gate_wrong.push_back(what);
                    }
                };
                struct Response{
                    bool connected = false;
                    int status = 0;
                    QByteArray body;
                };
                //  One request on a connection of its own, answered and closed.
                const auto talk = [&](const std::string& raw){
                    Response response;
                    QTcpSocket socket;
                    socket.connectToHost(QString("127.0.0.1"), (quint16)gate_port.load());
                    for (int waited = 0; waited < 3000 && socket.state() != QAbstractSocket::ConnectedState; waited += 10){
                        let_run(10);
                    }
                    response.connected = socket.state() == QAbstractSocket::ConnectedState;
                    if (!response.connected){
                        return response;
                    }
                    socket.write(raw.data(), (qint64)raw.size());
                    QByteArray all;
                    for (int waited = 0; waited < 8000; waited += 10){
                        let_run(10);
                        all += socket.readAll();
                        if (socket.state() == QAbstractSocket::UnconnectedState){
                            all += socket.readAll();
                            break;
                        }
                    }
                    const qsizetype end = all.indexOf("\r\n\r\n");
                    if (all.startsWith("HTTP/1.1 ")){
                        response.status = all.mid(9, 3).toInt();
                    }
                    response.body = end < 0 ? QByteArray() : all.mid(end + 4);
                    return response;
                };
                const auto post = [&](
                    const std::string& path, const std::string& host_name, const std::string& token,
                    const std::string& body, const std::string& more = std::string()
                ){
                    std::string text = "POST " + path + " HTTP/1.1\r\nHost: " + host_name + "\r\n";
                    if (!token.empty()){
                        text += "Authorization: Bearer " + token + "\r\n";
                    }
                    text += "Content-Type: application/json\r\nAccept: application/json, text/event-stream\r\n"
                        "Connection: close\r\n" + more + "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
                    return text;
                };
                const std::string own_host = "127.0.0.1:" + std::to_string(gate_port.load());
                const auto rpc = [&](const std::string& body){
                    return talk(post("/mcp", own_host, gate_token, body, "MCP-Protocol-Version: 2025-06-18\r\n"));
                };
                const auto object_of = [](const Response& response){
                    return QJsonDocument::fromJson(response.body).object();
                };
                const auto text_of = [&](const Response& response){
                    return object_of(response).value("result").toObject().value("content").toArray()[0].toObject()
                        .value("text").toString().toStdString();
                };

                gate(gate_port > 0 && gate_start_error.empty(), "the server listens: " + gate_start_error);
                if (gate_port > 0){
                    //  Whatever is refused does not reach the console.
                    gate(talk(post("/mcp", own_host, "", "{}")).status == 401, "no token: 401");
                    gate(talk(post("/mcp", own_host, "not-the-token", "{}")).status == 401, "a wrong token: 401");
                    gate(talk(post("/mcp", "evil.example:" + std::to_string(gate_port.load()), gate_token, "{}")).status == 403, "another host: 403");
                    gate(talk(post("/mcp", own_host, gate_token, "{}", "Origin: https://evil.example\r\n")).status == 403, "a web page's origin: 403");
                    gate(talk(post("/other", own_host, gate_token, "{}")).status == 404, "another path: 404");
                    gate(talk("GET /mcp HTTP/1.1\r\nHost: " + own_host + "\r\nAuthorization: Bearer " + gate_token + "\r\nConnection: close\r\n\r\n").status == 405, "a GET: 405");
                    gate(talk("this is not http\r\n\r\n").status == 400, "something that is no request: 400");
                    gate(talk(post("/mcp", own_host, gate_token, "this is not json")).status == 400, "a body that is no JSON: 400");
                    gate(gate_console.did.empty(), "nothing that was refused reached the console");

                    const Response init = rpc(
                        R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"self-test","version":"1"}}})"
                    );
                    const QJsonObject init_result = object_of(init).value("result").toObject();
                    const QString instructions = init_result.value("instructions").toString();
                    gate(
                        init.status == 200 && init_result.value("serverInfo").toObject().value("name").toString() == "aiplaysall" &&
                        init_result.value("protocolVersion").toString() == "2025-06-18",
                        "the handshake is answered"
                    );
                    gate(
                        instructions.contains("gave you the goal in this conversation") &&
                        !instructions.contains("starts the conversation over"),
                        "the AI program is told the goal is its own and that nothing starts over"
                    );
                    //  Codex shows its model only so much of it at first.
                    gate(
                        instructions.left(512).contains("Look before you act") && instructions.left(512).contains("call done"),
                        "how to begin and to end is in the first 512 characters"
                    );
                    gate(rpc(R"({"jsonrpc":"2.0","method":"notifications/initialized"})").status == 202, "the client's notification is accepted");

                    const Response list = rpc(R"({"jsonrpc":"2.0","id":2,"method":"tools/list"})");
                    std::set<std::string> listed;
                    std::set<std::string> looking;
                    for (const QJsonValue& tool : object_of(list).value("result").toObject().value("tools").toArray()){
                        listed.insert(tool.toObject().value("name").toString().toStdString());
                        if (tool.toObject().value("annotations").toObject().value("readOnlyHint").toBool()){
                            looking.insert(tool.toObject().value("name").toString().toStdString());
                        }
                    }
                    gate(
                        looking == std::set<std::string>{"look", "read_text"},
                        "the tools that press nothing say so, and no other"
                    );
                    gate(
                        listed.count("look") == 1 && listed.count("press") == 1 && listed.count("hold") == 1 &&
                        listed.count("done") == 1 && listed.count("note") == 0,
                        "the tools are the game's and done, without note (the AI program keeps its own)"
                    );

                    const Response looked = rpc(R"({"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"look","arguments":{}}})");
                    const QJsonArray looked_content = object_of(looked).value("result").toObject().value("content").toArray();
                    gate(
                        text_of(looked) == "Screen: still now. [A picture of the screen.]" && looked_content.size() == 2 &&
                        looked_content[1].toObject().value("mimeType").toString() == "image/jpeg" &&
                        QByteArray::fromBase64(looked_content[1].toObject().value("data").toString().toLatin1()).startsWith("\xff\xd8\xff"),
                        "a look comes back as text and a JPEG"
                    );
                    const Response pressed = rpc(
                        R"({"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"press","arguments":{"buttons":["A","DOWN"],"read":"bottom"}}})"
                    );
                    gate(
                        text_of(pressed) ==
                            "Pressed A, DOWN. Screen: 22% of the picture differs from before the action; still now.\n"
                            "Text in its bottom part, as the program reads it:\nStart Game",
                        "a press comes back with what it did to the screen and the text read after it: " + text_of(pressed)
                    );
                    const Response held = rpc(
                        R"({"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"hold","arguments":{"left_stick":"up","buttons":["B"],"ms":400}}})"
                    );
                    gate(
                        text_of(held).rfind("Held left stick up + B for 400 ms. Screen: 22% of the picture differs", 0) == 0,
                        "a hold with a stick: " + text_of(held)
                    );
                    gate(
                        gate_console.did == std::vector<std::string>{"hold A 150", "hold DOWN 110", "hold B stick-up 400"},
                        "the console did what was called, in order"
                    );
                    const Response unknown = rpc(R"({"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"launch_missiles"}})");
                    gate(
                        object_of(unknown).value("error").toObject().value("code").toInt() == -32602 && gate_console.did.size() == 3,
                        "a tool that does not exist is refused and nothing is done"
                    );

                    //  The program does not know the goal of another AI program.
                    gate_host.checks = true;
                    const Response checks = rpc(
                        R"({"jsonrpc":"2.0","id":70,"method":"tools/call","params":{"name":"done","arguments":{"reached":true,"summary":"Done."}}})"
                    );
                    gate(
                        text_of(checks).find("the session is not over yet") != std::string::npos &&
                        text_of(checks).find("Think of the goal the user gave you") != std::string::npos &&
                        object_of(checks).value("result").toObject().value("content").toArray().size() == 2 && !gate_task.is_finished(),
                        "done is checked first, with a picture: " + text_of(checks)
                    );
                    const Response done = rpc(
                        R"({"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"done","arguments":{"reached":true,"summary":"Played through the server."}}})"
                    );
                    gate(text_of(done).find("The session is over") != std::string::npos, "done is answered, and says it is over");
                }
                for (int waited = 0; waited < 10000 && !gate_task.is_finished(); waited += 20){
                    let_run(20);
                }
                if (!gate_task.is_finished()){
                    gate_host.cancel.cancel(nullptr);
                }
                gate_task.wait_and_ignore_exceptions();
                let_run(300);

                //  A call that takes longer than a connection may be silent: the
                //  connection waits for its answer. One that asks nothing goes.
                {
                    struct SlowBackend : public Assistant::McpBackend{
                        std::function<void(Assistant::PlayResult result)> waits;
                        uint64_t number = 0;
                        std::vector<uint64_t> given_up;
                        virtual std::string server_name() const override{ return "slow"; }
                        virtual std::string server_version() const override{ return "1"; }
                        virtual std::string instructions() const override{ return ""; }
                        virtual std::vector<Assistant::PlayTool> tools() const override{
                            return {Assistant::PlayTool{"walk", "Walks for a long time.", ""}};
                        }
                        virtual uint64_t call(
                            const std::string&, const std::string&,
                            std::function<void(Assistant::PlayResult result)> done
                        ) override{
                            waits = std::move(done);
                            return ++number;
                        }
                        virtual void give_up(uint64_t call) override{ given_up.push_back(call); }
                    };
                    SlowBackend slow;
                    Assistant::McpServer server(slow, gate_token);
                    server.set_idle_limit(1000);
                    std::string not_listening;
                    gate(server.listen(0, not_listening), "a second server listens: " + not_listening);
                    QTcpSocket asks;
                    QTcpSocket silent;
                    asks.connectToHost(QString("127.0.0.1"), (quint16)server.port());
                    silent.connectToHost(QString("127.0.0.1"), (quint16)server.port());
                    for (int waited = 0; waited < 3000 && asks.state() != QAbstractSocket::ConnectedState; waited += 10){
                        let_run(10);
                    }
                    const std::string body = R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"walk"}})";
                    const std::string raw =
                        "POST /mcp HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(server.port()) +
                        "\r\nAuthorization: Bearer " + gate_token + "\r\nContent-Length: " + std::to_string(body.size()) +
                        "\r\n\r\n" + body;
                    asks.write(raw.data(), (qint64)raw.size());
                    for (int waited = 0; waited < 8000 && silent.state() != QAbstractSocket::UnconnectedState; waited += 10){
                        let_run(10);
                    }
                    let_run(500);
                    gate(
                        slow.waits && asks.state() == QAbstractSocket::ConnectedState,
                        "a connection stays while its call takes long"
                    );
                    gate(silent.state() == QAbstractSocket::UnconnectedState, "a connection that asks nothing is closed");
                    if (slow.waits){
                        Assistant::PlayResult walked;
                        walked.text = "Walked all the way.";
                        slow.waits(std::move(walked));
                    }
                    QByteArray answer;
                    for (int waited = 0; waited < 3000 && !answer.contains("Walked all the way."); waited += 10){
                        let_run(10);
                        answer += asks.readAll();
                    }
                    gate(
                        answer.startsWith("HTTP/1.1 200 ") && answer.contains("Walked all the way."),
                        "and gets its answer: " + answer.left(60).toStdString()
                    );
                    for (int waited = 0; waited < 8000 && asks.state() != QAbstractSocket::UnconnectedState; waited += 10){
                        let_run(10);
                    }
                    gate(asks.state() == QAbstractSocket::UnconnectedState, "after its answer it is closed when it stays silent");
                    gate(slow.given_up.empty(), "a call that was answered is not given up");

                    //  A client that takes a stream hears meanwhile that its call
                    //  still runs (Claude Code gives up after a minute of nothing).
                    server.set_idle_limit(60000);
                    server.set_progress_every(150);
                    const auto begin = [&](QTcpSocket& socket, const std::string& call){
                        socket.connectToHost(QString("127.0.0.1"), (quint16)server.port());
                        for (int waited = 0; waited < 3000 && socket.state() != QAbstractSocket::ConnectedState; waited += 10){
                            let_run(10);
                        }
                        const std::string request =
                            "POST /mcp HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(server.port()) +
                            "\r\nAuthorization: Bearer " + gate_token +
                            "\r\nAccept: application/json, text/event-stream\r\nContent-Length: " +
                            std::to_string(call.size()) + "\r\n\r\n" + call;
                        socket.write(request.data(), (qint64)request.size());
                    };
                    {
                        QTcpSocket listens;
                        begin(
                            listens,
                            R"({"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"walk","_meta":{"progressToken":"p"}}})"
                        );
                        QByteArray heard;
                        for (int waited = 0; waited < 8000 && heard.count("notifications/progress") < 2; waited += 10){
                            let_run(10);
                            heard += listens.readAll();
                        }
                        gate(
                            heard.startsWith("HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\n") &&
                            heard.contains("\"progress\":1") && heard.contains("\"progress\":2") &&
                            heard.contains("\"progressToken\":\"p\"") && !heard.contains("\"result\""),
                            "a client that waits hears that its call still runs: " + heard.left(300).toStdString()
                        );
                        Assistant::PlayResult walked;
                        walked.text = "Walked on.";
                        slow.waits(std::move(walked));
                        for (int waited = 0; waited < 3000 && listens.state() != QAbstractSocket::UnconnectedState; waited += 10){
                            let_run(10);
                            heard += listens.readAll();
                        }
                        heard += listens.readAll();
                        const qsizetype last = heard.lastIndexOf("data: ");
                        const QJsonObject answered = QJsonDocument::fromJson(heard.mid(last + 6).trimmed()).object();
                        gate(
                            listens.state() == QAbstractSocket::UnconnectedState && answered.value("id").toInt() == 8 &&
                            answered.value("result").toObject().value("content").toArray()[0].toObject()
                                .value("text").toString() == "Walked on.",
                            "the answer is the last event, and the stream ends"
                        );
                        gate(slow.given_up.empty(), "a stream that ended with its answer is not given up");
                    }
                    //  One that goes away gives its call up.
                    {
                        QTcpSocket leaves;
                        begin(leaves, body);
                        for (int waited = 0; waited < 3000 && slow.number < 3; waited += 10){
                            let_run(10);
                        }
                        QByteArray heard;
                        for (int waited = 0; waited < 3000 && !heard.contains(": still running"); waited += 10){
                            let_run(10);
                            heard += leaves.readAll();
                        }
                        gate(heard.contains(": still running\n\n"), "a client that did not ask for progress gets a comment");
                        leaves.abort();
                        for (int waited = 0; waited < 3000 && slow.given_up.empty(); waited += 10){
                            let_run(10);
                        }
                        gate(slow.given_up == std::vector<uint64_t>{3}, "a call whose client went away is given up");
                        slow.waits(Assistant::PlayResult());
                        let_run(50);
                    }
                    //  One that cancels hears no more of the call by its name for it.
                    {
                        QTcpSocket cancels;
                        begin(
                            cancels,
                            R"({"jsonrpc":"2.0","id":9,"method":"tools/call","params":{"name":"walk","_meta":{"progressToken":"c"}}})"
                        );
                        QByteArray heard;
                        for (int waited = 0; waited < 8000 && !heard.contains("notifications/progress"); waited += 10){
                            let_run(10);
                            heard += cancels.readAll();
                        }
                        QTcpSocket says;
                        begin(says, R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":9}})");
                        for (int waited = 0; waited < 3000 && slow.given_up.size() < 2; waited += 10){
                            let_run(10);
                        }
                        let_run(20);
                        cancels.readAll();
                        heard.clear();
                        for (int waited = 0; waited < 3000 && heard.count(": still running") < 2; waited += 10){
                            let_run(10);
                            heard += cancels.readAll();
                        }
                        gate(
                            slow.given_up == std::vector<uint64_t>{3, 4} && heard.contains(": still running") &&
                            !heard.contains("notifications/progress"),
                            "a call that the client cancelled is given up, and its progress is not told any more"
                        );
                        slow.waits(Assistant::PlayResult());
                        let_run(50);
                    }
                    //  One that breaks off at the moment its answer comes: the server
                    //  finds out while it sends. What the client left unread makes
                    //  its end a hard one.
                    {
                        QTcpSocket breaks;
                        breaks.setReadBufferSize(1);
                        begin(
                            breaks,
                            R"({"jsonrpc":"2.0","id":10,"method":"tools/call","params":{"name":"walk","_meta":{"progressToken":"b"}}})"
                        );
                        for (int waited = 0; waited < 3000 && breaks.bytesAvailable() == 0; waited += 10){
                            let_run(10);
                        }
                        let_run(400);
                        breaks.abort();
                        std::this_thread::sleep_for(std::chrono::milliseconds(20));
                        slow.waits(Assistant::PlayResult());
                        let_run(50);
                        QTcpSocket after;
                        begin(after, R"({"jsonrpc":"2.0","id":11,"method":"ping"})");
                        QByteArray heard;
                        for (int waited = 0; waited < 3000 && !heard.contains("\"result\""); waited += 10){
                            let_run(10);
                            heard += after.readAll();
                        }
                        gate(heard.contains("\"result\""), "a client that breaks off as its answer comes does the server no harm");
                    }
                    //  A long row of requests in one go, without the token: each is
                    //  refused, and none waits inside the one before it.
                    {
                        const int MANY = 3000;
                        QTcpSocket row;
                        row.connectToHost(QString("127.0.0.1"), (quint16)server.port());
                        for (int waited = 0; waited < 3000 && row.state() != QAbstractSocket::ConnectedState; waited += 10){
                            let_run(10);
                        }
                        const QByteArray one = "POST /mcp HTTP/1.1\r\nHost: 127.0.0.1:" + QByteArray::number(server.port()) + "\r\n\r\n";
                        row.write(one.repeated(MANY));
                        QByteArray heard;
                        for (int waited = 0; waited < 8000 && heard.count("HTTP/1.1 401 ") < MANY; waited += 10){
                            let_run(10);
                            heard += row.readAll();
                        }
                        gate(heard.count("HTTP/1.1 401 ") == MANY, "a long row of requests is answered one by one");
                    }
                }

                //  A client that gives up on a call and tries again: what had not
                //  begun is not done any more, so nothing is pressed twice. And the
                //  minutes without a call count from the end of the last one.
                {
                    struct SlowGame : public ClaudePlays::Game{
                        Mutex lock;
                        std::vector<std::string> did;
                        std::atomic<bool> go{false};
                        virtual std::vector<Assistant::PlayTool> tools() const override{
                            return {Assistant::PlayTool{"walk", "Walks.", R"({"type":"object","properties":{}})"}};
                        }
                        virtual std::string instructions() const override{ return ""; }
                        virtual std::string screen() override{ return ""; }
                        virtual Assistant::PlayResult run(const Assistant::PlayCall& call) override{
                            {
                                LockGuard<Mutex> lg(lock);
                                did.push_back(call.input);
                            }
                            while (!go){
                                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                            }
                            Assistant::PlayResult result;
                            result.text = "Walked.";
                            return result;
                        }
                        size_t count(){
                            LockGuard<Mutex> lg(lock);
                            return did.size();
                        }
                    };
                    SlowGame slow_game;
                    TestHost slow_host;
                    ClaudePlays::Ending slow_ending;
                    Assistant::McpSession::Setup slow_setup;
                    slow_setup.version = "self-test";
                    slow_setup.tools = ClaudePlays::external_tools(slow_game);
                    slow_setup.token = gate_token;
                    Assistant::McpSession slow_session(std::move(slow_setup));
                    std::atomic<int> slow_port(0);
                    AsyncTask slow_task = GlobalThreadPools::unlimited_normal().dispatch_now_blocking([&]{
                        try{
                            if (!slow_session.start(slow_host.scope()).empty()){
                                return;
                            }
                            slow_port = slow_session.port();
                            slow_ending = ClaudePlays::serve_external(
                                slow_host, slow_game, slow_session, ClaudePlays::Limits(), std::chrono::seconds(4)
                            );
                        }catch (...){
                            //  Stopped by the scope: what was done so far tells.
                        }
                    });
                    for (int waited = 0; waited < 10000 && slow_port == 0 && !slow_task.is_finished(); waited += 20){
                        let_run(20);
                    }
                    const auto ask = [&](QTcpSocket& socket, int id, int step){
                        socket.connectToHost(QString("127.0.0.1"), (quint16)slow_port.load());
                        for (int waited = 0; waited < 3000 && socket.state() != QAbstractSocket::ConnectedState; waited += 10){
                            let_run(10);
                        }
                        const std::string call =
                            R"({"jsonrpc":"2.0","id":)" + std::to_string(id) +
                            R"(,"method":"tools/call","params":{"name":"walk","arguments":{"step":)" + std::to_string(step) + "}}}";
                        const std::string request =
                            "POST /mcp HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(slow_port.load()) +
                            "\r\nAuthorization: Bearer " + gate_token + "\r\nContent-Length: " +
                            std::to_string(call.size()) + "\r\n\r\n" + call;
                        socket.write(request.data(), (qint64)request.size());
                    };
                    const auto answer_of = [&](QTcpSocket& socket){
                        QByteArray heard;
                        for (int waited = 0; waited < 5000 && !heard.contains("Walked."); waited += 10){
                            let_run(10);
                            heard += socket.readAll();
                        }
                        return heard.contains("Walked.");
                    };
                    if (slow_port > 0){
                        QTcpSocket runs;
                        ask(runs, 1, 1);
                        for (int waited = 0; waited < 5000 && slow_game.count() == 0; waited += 10){
                            let_run(10);
                        }
                        QTcpSocket gone;
                        ask(gone, 2, 2);
                        for (int waited = 0; waited < 5000 && slow_session.calls() < 2; waited += 10){
                            let_run(10);
                        }
                        gone.abort();
                        for (int waited = 0; waited < 5000 && slow_session.given_up() < 1; waited += 10){
                            let_run(10);
                        }
                        QTcpSocket again;
                        ask(again, 3, 3);
                        for (int waited = 0; waited < 5000 && slow_session.calls() < 3; waited += 10){
                            let_run(10);
                        }
                        slow_game.go = true;
                        gate(answer_of(runs), "a call that took long is answered");
                        gate(answer_of(again), "the call after it too");
                        {
                            LockGuard<Mutex> lg(slow_game.lock);
                            gate(
                                slow_game.did == std::vector<std::string>{R"({"step":1})", R"({"step":3})"},
                                "a call that was given up before it began is not done"
                            );
                        }
                        //  A call longer than the four seconds without a call that it
                        //  may take is no silence.
                        slow_game.go = false;
                        QTcpSocket longest;
                        ask(longest, 4, 4);
                        let_run(4500);
                        slow_game.go = true;
                        gate(answer_of(longest), "a call longer than the time without calls is answered");
                        //  The program looks four times a second whether that time is over.
                        let_run(400);
                        QTcpSocket next;
                        ask(next, 5, 5);
                        gate(answer_of(next), "and the session goes on after it");
                    }
                    slow_game.go = true;
                    for (int waited = 0; waited < 12000 && !slow_task.is_finished(); waited += 20){
                        let_run(20);
                    }
                    if (!slow_task.is_finished()){
                        slow_host.cancel.cancel(nullptr);
                    }
                    slow_task.wait_and_ignore_exceptions();
                    let_run(100);
                    bool told = false;
                    for (const std::string& line : slow_host.lines){
                        told = told || line.find("stopped waiting for the answer") != std::string::npos;
                    }
                    gate(told, "the log says that the AI program stopped waiting for a call");
                    gate(
                        slow_ending.actions == 4 && slow_ending.summary.rfind("No call came for 1 minute", 0) == 0,
                        "the session ends when no call comes: " + slow_ending.summary
                    );
                }
                gate(
                    gate_ending.reached && gate_ending.actions == 3 && gate_host.actions == 3 &&
                    gate_ending.summary.rfind("The AI says the goal is reached. Played through the server.", 0) == 0,
                    "the session ended as the AI program said: " + gate_ending.summary
                );
                gate(
                    gate_ending.timing.actions == 3 && gate_ending.timing.turns == 4 &&
                    gate_ending.summary.find("Reaction time: the AI program ") != std::string::npos,
                    "the AI program's turns and the console's actions are timed (" + std::to_string(gate_ending.timing.turns) +
                    " turns, " + std::to_string(gate_ending.timing.actions) + " actions)"
                );
                bool connected_log = false;
                for (const std::string& line : gate_host.lines){
                    connected_log = connected_log || line.find("a client connected") != std::string::npos;
                }
                gate(connected_log, "the log says that a client connected");
                if (gate_port > 0){
                    gate(!talk(post("/mcp", own_host, gate_token, "{}")).connected, "the port is closed once the session is over");
                }

                if (gate_wrong.empty()){
                    logger.log(
                        "Assistant test: another AI program played a session of any game through the program's server, on a "
                        "real socket (refusals of a stranger, a stranger's host and a web page's origin, the "
                        "handshake, a look as a JPEG, a press, a hold, done).",
                        COLOR_BLUE
                    );
                }else{
                    failed++;
                    for (const std::string& what : gate_wrong){
                        logger.log("Assistant test: the server for another AI program did not do as it should: " + what, COLOR_RED);
                    }
                }
            }
        }

        panel.show_page(Assistant::Panel::Page::SETTINGS);
        save(window, "night-blue-claude-settings");

        //  Another AI, through OpenRouter: chosen on the settings, signed in with
        //  the browser, tested, and asked in the chat. Then one at OpenAI, with a
        //  key, and one on a ChatGPT plan. The test answers for all of them.
        {
            std::vector<std::string> wrong;
            const auto expect = [&](bool ok, const std::string& what){
                if (!ok){
                    wrong.push_back(what);
                }
            };
            const auto named = [&](auto* like, const char* name){
                using Widget = std::remove_pointer_t<decltype(like)>;
                for (Widget* widget : panel.findChildren<Widget*>()){
                    if (widget->accessibleName() == name){
                        return widget;
                    }
                }
                return (Widget*)nullptr;
            };
            const auto label_with = [&](const char* text){
                const QList<QLabel*> labels = panel.findChildren<QLabel*>();
                return std::any_of(labels.begin(), labels.end(), [&](QLabel* label){
                    return label->isVisible() && label->text().contains(text);
                });
            };
            const auto pick = [](QComboBox* box, int index){
                box->setCurrentIndex(index);
                emit box->activated(index);
            };
            QComboBox* everything = named((QComboBox*)nullptr, "The AI for everything");
            QComboBox* plays = named((QComboBox*)nullptr, "The AI that plays");
            QComboBox* model = named((QComboBox*)nullptr, "Model at OpenRouter");
            QComboBox* play_model = named((QComboBox*)nullptr, "Model at OpenRouter that plays");
            QPushButton* test = nullptr;
            QPushButton* test_openai = nullptr;
            QComboBox* model_openai = named((QComboBox*)nullptr, "Model at OpenAI");
            QLineEdit* key_openai = named((QLineEdit*)nullptr, "Key of OpenAI");
            QComboBox* model_chatgpt = named((QComboBox*)nullptr, "Model on your ChatGPT plan");
            QComboBox* plays_chatgpt = named((QComboBox*)nullptr, "Model on your ChatGPT plan that plays");
            const auto button_of = [&](QComboBox* box, const char* text){
                for (QPushButton* button : panel.findChildren<QPushButton*>()){
                    if (box != nullptr && button->text() == text && button->parentWidget() == box->parentWidget()){
                        return button;
                    }
                }
                return (QPushButton*)nullptr;
            };
            test = button_of(model, "Test this AI");
            test_openai = button_of(model_openai, "Test this AI");
            QPushButton* test_chatgpt = button_of(model_chatgpt, "Test this AI");
            QPushButton* sign_in = button_of(model_chatgpt, "Continue with ChatGPT");
            QPushButton* another = button_of(model_chatgpt, "Another account");
            QPushButton* sign_out = button_of(model_chatgpt, "Sign out");
            if (everything == nullptr || plays == nullptr || model == nullptr || play_model == nullptr || test == nullptr ||
                test_openai == nullptr || model_openai == nullptr || key_openai == nullptr || test_chatgpt == nullptr ||
                sign_in == nullptr || another == nullptr || sign_out == nullptr
            ){
                expect(false, "the settings have no choice of another AI");
            }else{
                using Assistant::AiService;
                using Assistant::AiUse;
                expect(
                    !model->isVisible() && !model_openai->isVisible() && !model_chatgpt->isVisible() &&
                    everything->count() == 5 && plays->count() == 6,
                    "with Claude the parts of the others are hidden"
                );
                //  As after a new start with OpenRouter chosen: the list comes in
                //  when the page opens.
                panel.show_page(Assistant::Panel::Page::CHAT);
                service.settings().openrouter_model = Assistant::ChosenModel();
                service.settings().openrouter_play_model = Assistant::ChosenModel();
                service.settings().service = AiService::OPENROUTER;
                panel.show_page(Assistant::Panel::Page::SETTINGS);
                let_run(200);
                expect(service.service_models(AiService::OPENROUTER).size() == 4 && model->count() == 3, "the settings open with OpenRouter's list");
                panel.show_start_page();
                const QList<QComboBox*> choices = panel.findChildren<QComboBox*>();
                expect(
                    panel.page() == Assistant::Panel::Page::CHAT &&
                    std::any_of(choices.begin(), choices.end(), [](QComboBox* box){
                        return box->isVisible() && box->currentText() == "No model yet";
                    }),
                    "without its key the chat says so, not the page about Claude's key"
                );
                panel.show_page(Assistant::Panel::Page::SETTINGS);
                pick(everything, everything->findData((int)AiService::CLAUDE));
                pick(everything, everything->findData((int)AiService::OPENROUTER));
                let_run(200);
                expect(
                    model->isVisible() && !play_model->isVisible() && model->count() == 3,
                    "OpenRouter's part shows its models that see pictures (" + std::to_string(model->count()) + ")"
                );
                expect(
                    !service.has_ai(AiUse::CHAT) && !service.has_ai(AiUse::PLAY),
                    "without a key of OpenRouter no AI is ready: Claude does not take its place"
                );
                save(window, "night-blue-openrouter-start");

                QString login_error = "no answer";
                const QUrl login = service.sign_in_openrouter([&](const QString& problem){
                    login_error = problem;
                });
                backend.signs_in_with(login);
                const QUrl back(QUrlQuery(login).queryItemValue("callback_url", QUrl::FullyDecoded));
                expect(login.host() == "openrouter.ai" && back.host() == "127.0.0.1", "the page to sign in: " + login.toString().toStdString());
                const auto browse = [&](const QUrl& where, const QByteArray& query){
                    QTcpSocket browser;
                    browser.connectToHost(QString("127.0.0.1"), (quint16)where.port());
                    for (int waited = 0; waited < 3000 && browser.state() != QAbstractSocket::ConnectedState; waited += 10){
                        let_run(10);
                    }
                    browser.write("GET " + (query.startsWith('/') ? QByteArray() : where.path().toUtf8()) + query + " HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
                    for (int waited = 0; waited < 3000 && browser.state() != QAbstractSocket::UnconnectedState; waited += 10){
                        let_run(10);
                    }
                    return browser.readAll().left(12) + ";";
                };
                QByteArray shown = browse(back, "/favicon.ico");
                shown += browse(back, "?code=a%2Bcode");
                for (int waited = 0; waited < 3000 && login_error == "no answer"; waited += 10){
                    let_run(10);
                }
                expect(
                    shown == "HTTP/1.1 404;HTTP/1.1 200;" && login_error.isEmpty() &&
                    service.secrets().get(Assistant::Secret::OPENROUTER_KEY) == Assistant::TestBackend::OPENROUTER_KEY,
                    "signing in with the browser gives a key (" + shown.toStdString() + " " + login_error.toStdString() + ")"
                );

                model->lineEdit()->setText("gpt-6.2");
                emit model->lineEdit()->editingFinished();
                expect(
                    service.settings().openrouter_model.id.isEmpty() && model->currentText().isEmpty(),
                    "half a name chooses nothing"
                );
                pick(model, model->findData("openai/gpt-6.2-sol"));
                expect(
                    service.settings().openrouter_model.id == "openai/gpt-6.2-sol" && service.has_ai(AiUse::CHAT) &&
                    label_with("$2.00 read, $10.00 written"),
                    "a model is chosen from the list, with its price under it"
                );

                backend.claude_calls("look_at_screen", QJsonObject());
                backend.claude_says("Red.");
                const int to_claude = backend.requests_to_claude();
                test->click();
                for (int waited = 0; waited < 5000 && !label_with("It works: this AI can do all"); waited += 20){
                    let_run(20);
                }
                expect(
                    label_with("You can still spend $4.50 with it.") && label_with("It works: this AI can do all") &&
                    backend.requests_to_openrouter().size() == 2 && backend.requests_to_openrouter().back().contains("image/png"),
                    "the test of a model: the key, a tool and a picture"
                );
                const auto area_of = [](QWidget* inside){
                    QWidget* above = inside->parentWidget();
                    while (above != nullptr && qobject_cast<QScrollArea*>(above) == nullptr){
                        above = above->parentWidget();
                    }
                    return qobject_cast<QScrollArea*>(above);
                };
                if (QScrollArea* area = area_of(test)){
                    area->ensureWidgetVisible(test, 0, 160);
                }
                save(window, "night-blue-openrouter-tested");

                //  Another model for what plays.
                pick(plays, plays->findData((int)AiService::OPENROUTER));
                pick(play_model, play_model->findData("google/gemini-test"));
                expect(
                    play_model->isVisible() &&
                    service.other_model(AiUse::CHAT).model == "openai/gpt-6.2-sol" &&
                    service.other_model(AiUse::PLAY).model == "google/gemini-test",
                    "what plays has a model of its own"
                );
                pick(everything, everything->findData((int)AiService::CLAUDE));
                expect(
                    !model->isVisible() && play_model->isVisible() && !service.other_model(AiUse::CHAT).active() &&
                    service.other_model(AiUse::PLAY).model == "google/gemini-test",
                    "and keeps it when Claude answers the rest"
                );
                pick(everything, everything->findData((int)AiService::OPENROUTER));
                pick(plays, plays->findData((int)AiService::CLAUDE));
                expect(
                    !play_model->isVisible() && !service.other_model(AiUse::PLAY).active() && service.has_ai(AiUse::PLAY) &&
                    service.other_model(AiUse::CHAT).active(),
                    "Claude plays, and the chat stays with the other AI"
                );

                panel.show_start_page();
                backend.claude_says("Hello from another AI.");
                panel.send("Who are you?");
                for (int waited = 0; waited < 5000 && (service.agent().busy() || waited < 100); waited += 20){
                    let_run(20);
                }
                expect(
                    backend.requests_to_openrouter().size() == 3 && backend.requests_to_claude() == to_claude,
                    "the chat asks the other AI, and Claude nothing"
                );
                save(window, "night-blue-openrouter-chat");

                panel.show_page(Assistant::Panel::Page::SETTINGS);
                pick(plays, 0);
                pick(everything, 0);
                expect(
                    service.has_ai(AiUse::CHAT) && !service.other_model(AiUse::CHAT).active() && !model->isVisible(),
                    "and back to Claude"
                );
                service.secrets().set(Assistant::Secret::OPENROUTER_KEY, QString(), error);

                //  OpenAI, with a key to paste.
                pick(everything, everything->findData((int)AiService::OPENAI));
                expect(
                    model_openai->isVisible() && !model->isVisible() && model_openai->count() == 4 &&
                    model_openai->currentText() == "GPT-6.1 Terra" && !service.has_ai(AiUse::CHAT),
                    "OpenAI's part shows the models that this version knows, and waits for a key"
                );
                const auto paste = [&](const char* key){
                    key_openai->setText(key);
                    emit key_openai->returnPressed();
                    let_run(200);
                };
                paste("sk-wrong");
                expect(label_with("OpenAI did not accept the key"), "a wrong key of OpenAI is told at once");
                paste(Assistant::TestBackend::OPENAI_KEY);
                expect(
                    !label_with("OpenAI did not accept the key") && model_openai->count() == 4 &&
                    model_openai->findData("gpt-6.5-sol") >= 0 && model_openai->findData("gpt-6.3-astra") < 0,
                    "with the right one the list has what this key can use"
                );
                const auto type = [&](const char* text){
                    model_openai->lineEdit()->setText(text);
                    model_openai->lineEdit()->setModified(true);
                    emit model_openai->lineEdit()->editingFinished();
                    let_run(20);
                    return service.settings().openai_model.id;
                };
                expect(
                    type("sk-proj-a-key-in-the-wrong-field") == "gpt-6.1-terra" && label_with("There is no such model in the list") &&
                    type("gpt-6.3-astra") == "gpt-6.1-terra" && model_openai->currentText() == "GPT-6.1 Terra",
                    "what is no model of this key is not taken for one"
                );
                expect(
                    type("GPT-5.4") == "gpt-5.4" && !label_with("There is no such model in the list") && label_with("$2.50 read, $15.00 written") &&
                    type("") == "gpt-6.1-terra",
                    "an older one that the key can use is, and without any it is the usual one"
                );
                pick(model_openai, model_openai->findData("gpt-6-luna"));
                expect(
                    service.other_model(AiUse::PLAY).model == "gpt-6-luna" && service.has_ai(AiUse::PLAY) &&
                    label_with("$0.10 read, $0.50 written"),
                    "a model of OpenAI is chosen, with its price under it"
                );
                backend.claude_calls("look_at_screen", QJsonObject());
                backend.claude_says("Red.");
                test_openai->click();
                for (int waited = 0; waited < 5000 && !label_with("It works: this AI can do all"); waited += 20){
                    let_run(20);
                }
                expect(
                    label_with("Key: OpenAI takes it.") && label_with("It works: this AI can do all") &&
                    backend.requests_to_openai().size() == 2 && backend.requests_to_openai().back().contains("function_call_output") &&
                    backend.requests_to_openai().back().contains("data:image/png;base64,"),
                    "the test of a model of OpenAI: the key, a tool and a picture"
                );
                if (QScrollArea* area = area_of(test_openai)){
                    area->ensureWidgetVisible(model_openai, 0, 260);
                }
                save(window, "night-blue-openai");
                panel.show_start_page();
                backend.claude_says("Hello from GPT.");
                panel.send("Who are you?");
                for (int waited = 0; waited < 5000 && (service.agent().busy() || waited < 100); waited += 20){
                    let_run(20);
                }
                expect(
                    backend.requests_to_openai().size() == 3 && backend.requests_to_openrouter().size() == 3 &&
                    backend.requests_to_claude() == to_claude,
                    "the chat asks OpenAI, and nobody else"
                );
                panel.show_page(Assistant::Panel::Page::SETTINGS);
                pick(everything, 0);
                expect(service.has_ai(AiUse::CHAT) && !model_openai->isVisible(), "and back to Claude from OpenAI");
                service.secrets().set(Assistant::Secret::OPENAI_KEY, QString(), error);

                //  GPT on a ChatGPT plan: signed in with the browser.
                pick(everything, everything->findData((int)AiService::CHATGPT));
                let_run(100);
                expect(
                    model_chatgpt->isVisible() && !model_openai->isVisible() && model_chatgpt->count() == 0 &&
                    sign_in->isVisible() && !another->isVisible() && !sign_out->isVisible() &&
                    label_with("You are not signed in with ChatGPT.") && !service.has_ai(AiUse::CHAT) && !service.has_ai(AiUse::VIEWERS),
                    "ChatGPT's part waits for the user to sign in"
                );
                const auto sign_in_chatgpt = [&](bool other, const char* answer){
                    login_error = "no answer";
                    const QUrl page = service.sign_in_chatgpt(other, [&](const QString& problem){
                        login_error = problem;
                    });
                    backend.signs_in_with(page);
                    const QUrlQuery asked(page);
                    const QByteArray came = browse(
                        QUrl(asked.queryItemValue("redirect_uri", QUrl::FullyDecoded)),
                        QByteArray(answer) + "&state=" + asked.queryItemValue("state", QUrl::FullyDecoded).toLatin1()
                    );
                    for (int waited = 0; waited < 3000 && login_error == "no answer"; waited += 10){
                        let_run(10);
                    }
                    panel.show_start_page();
                    panel.show_page(Assistant::Panel::Page::SETTINGS);
                    let_run(200);
                    return came == "HTTP/1.1 200;" ? login_error : QString::fromLatin1(came);
                };
                const QString refused = sign_in_chatgpt(false, "?error=access_denied");
                expect(
                    refused.contains("was not completed") && sign_in->isVisible() && !service.has_ai(AiUse::CHAT),
                    "who says no is not signed in: " + refused.toStdString()
                );
                const QString login_answer = sign_in_chatgpt(
                    false, (QByteArray("?code=a%2Bcode&client_id=") + Assistant::TestBackend::CHATGPT_CLIENT).constData()
                );
                expect(
                    login_answer.isEmpty() && !sign_in->isVisible() && sign_out->isVisible() &&
                    label_with("You are signed in with ChatGPT as someone@example.com.") &&
                    model_chatgpt->count() == 3 && model_chatgpt->currentText() == "GPT-6.1 Terra" &&
                    service.has_ai(AiUse::CHAT) && service.has_ai(AiUse::PLAY) && !service.has_ai(AiUse::VIEWERS) &&
                    label_with("It counts toward your ChatGPT plan"),
                    "signed in with ChatGPT, with the usual model of the plan (" + login_answer.toStdString() + ", " +
                    std::to_string(model_chatgpt->count()) + " models, " + model_chatgpt->currentText().toStdString() + ")"
                );
                pick(model_chatgpt, model_chatgpt->findData("gpt-6.2-sol"));
                //  The token is over by now.
                backend.ends_chatgpt_token();
                backend.claude_calls("look_at_screen", QJsonObject());
                backend.claude_says("Red.");
                test_chatgpt->click();
                for (int waited = 0; waited < 5000 && !label_with("It works: this AI can do all"); waited += 20){
                    let_run(20);
                }
                expect(
                    label_with("Sign-in: OpenAI takes it.") && label_with("It works: this AI can do all") &&
                    backend.requests_to_chatgpt().size() == 2 && backend.requests_to_chatgpt().back().contains("data:image/png;base64,"),
                    "the test of a model on a ChatGPT plan: the sign-in, a tool and a picture"
                );
                if (QScrollArea* area = area_of(test_chatgpt)){
                    area->ensureWidgetVisible(model_chatgpt, 0, 260);
                }
                save(window, "night-blue-chatgpt");
                panel.show_start_page();
                backend.claude_says("Hello from your plan.");
                panel.send("Who are you?");
                for (int waited = 0; waited < 5000 && (service.agent().busy() || waited < 100); waited += 20){
                    let_run(20);
                }
                expect(
                    backend.requests_to_chatgpt().size() == 3 && backend.requests_to_openai().size() == 3 &&
                    backend.requests_to_claude() == to_claude && label_with("Using ChatGPT plan") && label_with("Manage usage"),
                    "the chat runs on the plan, and says so"
                );
                save(window, "night-blue-chatgpt-chat");
                panel.show_page(Assistant::Panel::Page::SETTINGS);
                sign_out->click();
                expect(sign_in->isVisible() && another->isVisible() && !sign_out->isVisible(), "signing out ends it at once");
                let_run(200);
                expect(
                    label_with("Signed out.") && !label_with("did not confirm") && !service.has_ai(AiUse::CHAT),
                    "and OpenAI confirms it"
                );
                pick(everything, 0);
                expect(service.has_ai(AiUse::CHAT) && !model_chatgpt->isVisible(), "and back to Claude from ChatGPT");

                //  Only what plays, on the plan.
                pick(plays, plays->findData((int)AiService::CHATGPT));
                const QString again = sign_in_chatgpt(
                    false, (QByteArray("?code=a%2Bcode&client_id=") + Assistant::TestBackend::CHATGPT_CLIENT).constData()
                );
                expect(
                    again.isEmpty() && service.has_ai(AiUse::PLAY) && service.other_model(AiUse::PLAY).model == "gpt-6.2-sol" &&
                    plays_chatgpt != nullptr && plays_chatgpt->isVisible() && plays_chatgpt->currentText() == "GPT-6.2 Sol" &&
                    !service.other_model(AiUse::CHAT).active() && Assistant::ai_place() == Assistant::AiPlace::NOT_FOR_VIEWERS,
                    "only what plays is on the plan, with a model (" + again.toStdString() + " " +
                    service.other_model(AiUse::PLAY).model.toStdString() + ")"
                );
                pick(plays, 0);
                expect(Assistant::ai_place() == Assistant::AiPlace::ANTHROPIC, "and Claude plays again");
                service.secrets().set(Assistant::Secret::CHATGPT_ACCOUNT, QString(), error);
            }
            if (wrong.empty()){
                logger.log(
                    "UI test: another AI through a made-up OpenRouter, OpenAI and ChatGPT: chosen, tested and asked, and back to Claude.",
                    COLOR_BLUE
                );
            }
            for (const std::string& what : wrong){
                failed++;
                logger.log("UI test: another AI did not do as it should: " + what, COLOR_RED);
            }
        }
        panel.show_start_page();
        set_look(UiThemeMode::POCKET_DAY);
        save(window, "day-blue-claude");
        set_look(UiThemeMode::POCKET_NIGHT);

        //  The made-up connection ends with this block: back to the
        //  network, with the files still in the test's folder and without
        //  the made-up keys, so that nothing can be sent with them.
        service.secrets().set(Assistant::Secret::CLAUDE_API_KEY, QString(), error);
        service.secrets().set(Assistant::Secret::GITHUB_TOKEN, QString(), error);
        window.show_assistant(false);
        window.remake_assistant(nullptr, (folder + "/").toStdString());
    }

    //  Back to the first look. (Nothing of this is saved: the program
    //  exits without writing its settings.)
    window.show_games();
    let_run(300);

    logger.log(
        "UI test: " + std::to_string(number - failed) + " of " + std::to_string(number) + " pictures saved.",
        failed == 0 ? COLOR_BLUE : COLOR_RED
    );
    application.processEvents();
    return failed;
}


//  The settings file while the program is open (build 37). It is put in its
//  place in one step. And a program asks, from its own thread, for the
//  options of the panel that is open to be written: the main window does
//  that on the interface's thread. (The AutoStory asks at its start and at
//  each save of the game.) On the build machine, with the real file.
int check_settings_file(MainWindow& window, Logger& logger){
    const std::string GAME = Pokemon::STRING_POKEMON + " FireRed and LeafGreen";
    const std::string PROGRAM = "Auto Story";
    const std::string KEY = "AIPlaysAll:SettingsTest";
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Settings test: failed: " + what, COLOR_RED);
        }
    };
    //  What the file on the disk has under the test's key, and how many
    //  panels.
    size_t panels_in_file = 0;
    auto in_file = [&]() -> std::string{
        panels_in_file = 0;
        try{
            JsonValue json = load_json_file(PROGRAM_SETTING_JSON_PATH());
            const JsonObject* root = json.to_object();
            const JsonObject* panels = root == nullptr ? nullptr : root->get_object("99-Panels");
            if (panels == nullptr){
                return "(no panels)";
            }
            panels_in_file = panels->size();
            const std::string* value = panels->get_string(KEY);
            return value == nullptr ? std::string("(not there)") : *value;
        }catch (...){
            return "(not read)";
        }
    };
    auto left_beside = [&]{
        size_t files = 0;
        for (const QString& name : QDir(QString::fromStdString(SETTINGS_PATH())).entryList(QDir::Files)){
            if (name.contains(".new-")){
                files++;
            }
        }
        return files;
    };
    const size_t one_step_before = PERSISTENT_SETTINGS().writes_in_one_step;
    const size_t old_way_before = PERSISTENT_SETTINGS().writes_the_old_way;
    auto ask_from_another_thread = [&]{
        std::thread other([]{
            request_panel_settings_save();
        });
        other.join();
    };

    //  No program open.
    window.show_games();
    let_run(200);
    PERSISTENT_SETTINGS().panels[KEY] = "first";
    PERSISTENT_SETTINGS().write();
    check(in_file() == "first", "the settings file is written");
    PERSISTENT_SETTINGS().panels[KEY] = "second";
    PERSISTENT_SETTINGS().write();
    check(in_file() == "second", "the settings file is replaced by a newer one");
    check(left_beside() == 0, "nothing is left beside the settings file");

    PERSISTENT_SETTINGS().panels[KEY] = "third";
    ask_from_another_thread();
    let_run(300);
    check(in_file() == "second", "asked for with no program open: nothing is written");

    if (window.open_program(GAME, PROGRAM)){
        let_run(300);
        PERSISTENT_SETTINGS().panels[KEY] = "fourth";
        ask_from_another_thread();
        //  Not on the thread that asked: this one has not come to it yet.
        check(in_file() != "fourth", "asked for from another thread: not written on that thread");
        let_run(300);
        check(
            in_file() == "fourth" && panels_in_file >= 2,
            "asked for from another thread with a program open: its options are in the file a moment later"
        );
        check(left_beside() == 0, "nothing is left beside the settings file after that either");
    }else{
        check(false, "could not open " + GAME + ", " + PROGRAM);
    }
    window.show_games();
    let_run(300);

    //  The test's key out of the settings again.
    {
        JsonObject without;
        for (const auto& item : PERSISTENT_SETTINGS().panels){
            if (item.first != KEY){
                without[item.first] = item.second.clone();
            }
        }
        PERSISTENT_SETTINGS().panels = std::move(without);
        PERSISTENT_SETTINGS().write();
    }
    check(in_file() == "(not there)", "the file as it is without the test's own entry");

    //  Put in place in one step: every time, bar one that something else on
    //  the machine may have got in the way of.
    const size_t one_step = PERSISTENT_SETTINGS().writes_in_one_step - one_step_before;
    const size_t old_way = PERSISTENT_SETTINGS().writes_the_old_way - old_way_before;
    check(
        one_step >= 3 && old_way <= 1,
        "the settings file is put in its place in one step (" + std::to_string(one_step) + " times, " +
        std::to_string(old_way) + " times written the old way)"
    );

    logger.log(
        "Settings test: the settings file is replaced in one step (" + std::to_string(one_step) + " writes, " +
        std::to_string(old_way) + " the old way), and a program's request writes the open panel's options on "
        "the interface's thread: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) +
        " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  Settings written by an older build keep their audio input (FIXES.md, 19):
//  they have it as "InputFile" or "InputDevice", newer ones as
//  "InputSourceType". Only which kind of input comes out is checked: the
//  device itself is not on the build machine.
int check_older_audio_settings(Logger& logger){
    struct Case{
        const char* what;
        const char* source_type;    //  nullptr: settings of an older build
        const char* file;
        const char* device;
        AudioSourceType expected;
    };
    const Case CASES[] = {
        {"older settings with a device",            nullptr, "", "a device", AudioSourceType::Device},
        {"older settings with a file",              nullptr, "sound.wav", "a device", AudioSourceType::File},
        {"older settings without an input",         nullptr, "", "", AudioSourceType::None},
        {"newer settings (the old keys are not looked at)", "InputSource_None", "sound.wav", "a device", AudioSourceType::None},
    };
    int failed = 0;
    for (const Case& test : CASES){
        JsonObject json;
        if (test.source_type != nullptr){
            json["InputSourceType"] = test.source_type;
        }
        json["InputFile"] = test.file;
        json["InputDevice"] = test.device;
        AudioOption option;
        option.load_json(JsonValue(std::move(json)));
        if (option.input_source()->type != test.expected){
            failed++;
            logger.log(std::string("Settings test: the wrong kind of audio input for ") + test.what + ".", COLOR_RED);
        }
    }
    logger.log(
        "Settings test: " + std::to_string(std::size(CASES) - failed) + " of " + std::to_string(std::size(CASES)) +
        " settings came up with the audio input they name.",
        failed == 0 ? COLOR_BLUE : COLOR_RED
    );
    return failed;
}



//  An audio input or output that was saved but is not connected (an unplugged
//  capture card) is not forgotten: saving the settings again keeps its name,
//  it does not count as a device, and the dropdown says it is not connected.
//  The names below are on no build machine.
int check_missing_audio_devices(Logger& logger){
    const std::string INPUT = "AIPlaysAll test: an audio input that is not connected";
    const std::string OUTPUT = "AIPlaysAll test: an audio output that is not connected";
    int failed = 0;
    auto check = [&](bool ok, const char* what){
        if (!ok){
            failed++;
            logger.log(std::string("Missing device test: failed: ") + what + ".", COLOR_RED);
        }
    };

    JsonObject json;
    json["InputSourceType"] = "InputSource_Device";
    json["InputSource_Device"] = INPUT;
    json["OutputDevice"] = OUTPUT;
    AudioOption option;
    option.load_json(JsonValue(std::move(json)));

    check(option.input_source()->type == AudioSourceType::Device, "the input stays a device");
    const AudioDeviceInfo& input = static_cast<const AudioSourceDescriptor_Device&>(*option.input_source()).device_info();
    check(!input, "an input that is not there is not a device");
    check(input.device_name() == INPUT, "the input keeps its name");
    check(input.display_name().empty(), "an input that is not there has no display name");
    check(!option.output_device(), "an output that is not there is not a device");
    check(option.output_device().device_name() == OUTPUT, "the output keeps its name");

    //  Saved and loaded again: the same names.
    const JsonValue saved = option.to_json();
    const JsonObject* obj = saved.to_object();
    check(obj != nullptr, "the settings are an object");
    if (obj != nullptr){
        const std::string* in = obj->get_string("InputSource_Device");
        const std::string* out = obj->get_string("OutputDevice");
        check(in != nullptr && *in == INPUT, "saving keeps the input");
        check(out != nullptr && *out == OUTPUT, "saving keeps the output");
    }
    AudioOption again;
    again.load_json(saved);
    check(
        static_cast<const AudioSourceDescriptor_Device&>(*again.input_source()).device_info().device_name() == INPUT &&
        again.output_device().device_name() == OUTPUT,
        "the saved settings load with the same devices"
    );

    //  A device that is there is still one.
    for (const AudioDeviceInfo& info : AudioDeviceInfo::all_input_devices()){
        check((bool)info && AudioDeviceInfo(info.device_name()), "a connected input is a device");
    }
    check(AudioDeviceInfo() == AudioDeviceInfo() && !AudioDeviceInfo(), "no device is no device");

    //  What the dropdowns say.
    const std::string label = missing_device_label(DeviceAliasType::AUDIO, INPUT);
    check(label.find(" (not connected)") != std::string::npos, "the dropdown says \"not connected\"");

    logger.log(
        failed == 0
            ? std::string("Missing device test: a saved audio input and output that are not connected are kept and shown as not connected.")
            : "Missing device test: " + std::to_string(failed) + " checks failed.",
        failed == 0 ? COLOR_BLUE : COLOR_RED
    );
    return failed;
}



//  The table "Device Aliases" shows the devices of this installation. The rows
//  of the others are hidden, and nothing of them is lost.
int check_device_aliases(Logger& logger){
    int failed = 0;
    auto check = [&](bool ok, const char* what){
        if (!ok){
            failed++;
            logger.log(std::string("Device alias test: failed: ") + what + ".", COLOR_RED);
        }
    };
    using Table = DeviceDropdownAliases;
    const auto SERIAL = DeviceAliasType::SERIAL;
    const auto VIDEO = DeviceAliasType::VIDEO;
    auto set_alias = [](Table& table, const std::string& id, const std::string& alias){
        table.run_on_all_rows([&](DeviceAliasRow& row){
            if (std::string(row.device_id) != id){
                return false;
            }
            row.alias.set(alias);
            return true;
        });
    };

    Table table;
    table.add_device(SERIAL, "COM4", "CH343");
    table.add_device(SERIAL, "COM8", "ESP32-S3");
    table.add_device(VIDEO, "card", "USB3 Video");
    set_alias(table, "COM4", "Switch board");

    table.show_only({Table::device_key(SERIAL, "com8")});
    check(table.current_rows() == 1, "only the installation's own board is shown");
    check(table.lookup(SERIAL, "COM4") == std::optional<std::string>("Switch board"), "a hidden device keeps its alias");
    check(table.known_name(VIDEO, "card") == std::optional<std::string>("USB3 Video"), "a hidden device keeps its name");
    table.add_device(SERIAL, "COM4", "CH343 again");
    check(table.current_rows() == 1, "a hidden device that is connected gets no second row");

    //  Saved and loaded, as at the next start.
    const JsonValue saved = table.to_json();
    check(saved.to_array() != nullptr && saved.to_array()->size() == 3, "the hidden rows are saved");
    Table again;
    again.load_json(saved);
    check(again.lookup(SERIAL, "COM4") == std::optional<std::string>("Switch board"), "the alias is there after a restart");

    again.show_only({});
    check(again.current_rows() == 0, "an installation with a phone shows none");
    again.load_json(saved);
    check(again.current_rows() == 0, "a table that is loaded shows no others either");
    again.restore_defaults();
    check(again.lookup(SERIAL, "COM4").has_value(), "clearing the table leaves the hidden rows");

    again.show_only({Table::device_key(SERIAL, "COM4")});
    check(
        again.current_rows() == 1 && again.lookup(SERIAL, "COM4") == std::optional<std::string>("Switch board"),
        "a device that is used here again comes back with its alias"
    );
    set_alias(again, "COM4", "");
    again.show_only({});
    check(!again.lookup(SERIAL, "COM4"), "an alias that was taken away stays away");
    check(again.to_json().to_array()->size() == 3, "no device is saved twice");

    logger.log(
        failed == 0
            ? std::string("Device alias test: the table shows the devices of this installation and keeps the rest.")
            : "Device alias test: " + std::to_string(failed) + " checks failed.",
        failed == 0 ? COLOR_BLUE : COLOR_RED
    );
    return failed;
}



//  The parts of the assistant that need no connection: reading the API's
//  stream, the prices, line ends, and the file with the keys (on Windows:
//  that it really is encrypted, and comes back).
int check_assistant(const QString& out, Logger& logger){
    const QString folder = out + "/assistant-test";
    QDir().mkpath(folder);
    const Assistant::CheckResult result = Assistant::run_checks(folder, [&](const QString& line){
        logger.log("Assistant test: failed: " + line.toStdString(), COLOR_RED);
    });
    logger.log(
        "Assistant test: " + std::to_string(result.checks - result.failed) + " of " +
        std::to_string(result.checks) + " checks passed.",
        result.failed == 0 ? COLOR_BLUE : COLOR_RED
    );

    //  What Claude gets in the program "AI Plays": tools with a schema
    //  the API takes (an object with its properties), each name once, and
    //  the one that saves only when the user allows it.
    int wrong = 0;
    for (bool allow_save : {false, true}){
        const std::vector<Assistant::PlayTool> tools = NintendoSwitch::PokemonFRLG::claude_plays_tools(allow_save);
        std::set<std::string> names;
        bool saves = false;
        for (const Assistant::PlayTool& tool : tools){
            const JsonValue schema = parse_json(tool.input_schema);
            const JsonObject* object = schema.to_object();
            const bool fine =
                object != nullptr &&
                object->get_string_default("type") == "object" &&
                object->get_object("properties") != nullptr &&
                !tool.name.empty() && !tool.description.empty() &&
                names.insert(tool.name).second;
            if (!fine){
                wrong++;
                logger.log("Assistant test: failed: the tool \"" + tool.name + "\" of AI Plays", COLOR_RED);
            }
            saves = saves || tool.name == "save_game";
            if (tool.only_looks != (tool.name == "look")){
                wrong++;
                logger.log("Assistant test: failed: \"" + tool.name + "\" of AI Plays: whether it only looks", COLOR_RED);
            }
        }
        const std::string instructions = NintendoSwitch::PokemonFRLG::claude_plays_instructions(allow_save);
        if (tools.size() < 8 || saves != allow_save ||
            (instructions.find("Do not save the game") != std::string::npos) == allow_save
        ){
            wrong++;
            logger.log("Assistant test: failed: saving in AI Plays, allowed or not", COLOR_RED);
        }
        //  Played by another AI program: its goal is its own, and nothing is
        //  started over; the rest (saving) is as it is. How to begin and to end
        //  is in what Codex shows its model at once.
        const std::string external = NintendoSwitch::PokemonFRLG::claude_plays_instructions(allow_save, true);
        if (external.find("gave you the goal in this conversation") == std::string::npos ||
            external.find("starts the conversation over") != std::string::npos ||
            instructions.find("starts the conversation over") == std::string::npos ||
            instructions.find("gave you the goal in this conversation") != std::string::npos ||
            external.substr(0, 512).find("call done when the goal is reached or cannot be.") == std::string::npos ||
            (external.find("Do not save the game") != std::string::npos) == allow_save
        ){
            wrong++;
            logger.log("Assistant test: failed: what another AI program is told in AI Plays of FireRed and LeafGreen", COLOR_RED);
        }
        //  The same game in the emulator is not on a Switch.
        const std::string emulated = NintendoSwitch::PokemonFRLG::claude_plays_instructions(
            allow_save, false, NintendoSwitch::PokemonFRLG::ClaudeRules::all(), Language::English, true
        );
        if (instructions.find("on a real Nintendo Switch") == std::string::npos ||
            emulated.find("Nintendo Switch") != std::string::npos || emulated.find("capture card") != std::string::npos ||
            emulated.find("in the emulator mGBA") == std::string::npos
        ){
            wrong++;
            logger.log("Assistant test: failed: what the AI is told FireRed and LeafGreen run on", COLOR_RED);
        }
        //  What Claude knows of the game itself (16 December 2026).
        if (instructions.find("How FireRed and LeafGreen work") == std::string::npos ||
            instructions.find("ROCK SMASH") == std::string::npos ||
            instructions.find("WATERFALL") == std::string::npos ||
            instructions.find("Indigo Plateau") == std::string::npos ||
            external.find("How FireRed and LeafGreen work") == std::string::npos
        ){
            wrong++;
            logger.log("Assistant test: failed: what Claude is told about FireRed and LeafGreen itself", COLOR_RED);
        }
        //  The routines for HMs, Fly, elevators and boulders: there, and told of.
        for (const char* routine : {"use_hm", "teach_hm", "fly_to", "elevator", "push_boulder"}){
            if (names.count(routine) == 0 ||
                instructions.find(routine) == std::string::npos ||
                external.find(routine) == std::string::npos
            ){
                wrong++;
                logger.log(std::string("Assistant test: failed: the routine \"") + routine + "\" of AI Plays", COLOR_RED);
            }
        }
    }
    //  The AI as the AutoStory's rescuer: the part, its step, the failure and
    //  the time are in its goal, and it does not save.
    {
        const std::string task = "The step:\n- walk: up 4 [the program's name for it: Out of the cave]\n";
        const std::string goal = NintendoSwitch::PokemonFRLG::story_rescue_goal(
            "C2_02 Mt. Moon", task, "The player does not move UP: in front of a rock.", 5 * 60 * 1000
        );
        const std::string chat = Twitch::rescue_goal("C2_02 Mt. Moon", task, Twitch::Choice{"go left", "viewer", 2}, 5 * 60 * 1000);
        if (goal.find("C2_02 Mt. Moon") == std::string::npos ||
            goal.find(task) == std::string::npos ||
            goal.find("does not move UP") == std::string::npos ||
            goal.find("5:00") == std::string::npos ||
            goal.find("Do not save the game") == std::string::npos ||
            goal.find("reached=true") == std::string::npos ||
            chat.find("C2_02 Mt. Moon") == std::string::npos ||
            chat.find(task) == std::string::npos ||
            chat.find("go left") == std::string::npos ||
            chat.find("5:00") == std::string::npos ||
            chat.find("Do not save the game") == std::string::npos ||
            chat.find("reached=true") == std::string::npos
        ){
            wrong++;
            logger.log("Assistant test: failed: the goal of the AI's rescue in the Auto Story", COLOR_RED);
        }
    }
    //  ... and that step, for every step of the three stories.
    {
        size_t plans = 0;
        const std::vector<std::string> failed = NintendoSwitch::PokemonFRLG::test_story_rescue(plans);
        for (const std::string& line : failed){
            wrong++;
            logger.log("Assistant test: failed: the step for the AI's rescue in the Auto Story: " + line, COLOR_RED);
        }
        logger.log("Assistant test: " + std::to_string(plans) + " steps of the Auto Story that the AI can be given.");
    }
    //  The way back after a chat's detour that paused the AutoStory in the
    //  middle of a step: the spot, the facing, what the detour did, the
    //  time, and no saving. The lines about the spot were written for the
    //  start of the detour: the AI must not take them for where it is now.
    {
        using namespace NintendoSwitch::PokemonFRLG;
        const StoryScript& script = AutoStoryData::story_CHARMANDER();
        //  The first spot whose tile is known.
        const std::string now = STORY_WHERE_NOW;
        std::string place;
        for (size_t s = 0; s < script.segment_count && place.compare(0, now.size(), now) != 0; s++){
            for (size_t k = 3; k < script.segments[s].step_count && place.compare(0, now.size(), now) != 0; k++){
                place = story_where_for_claude(script, script.segments[s], k);
            }
        }
        const std::string goal = story_detour_return_goal(place, "down", "walk up 3; press A", 3 * 60 * 1000);
        if (place.compare(0, now.size(), now) != 0 ||
            goal.find(STORY_WHERE_NOW) != std::string::npos ||
            goal.find("About that tile") == std::string::npos ||
            goal.find(place.substr(now.size())) == std::string::npos ||
            goal.find("face down") == std::string::npos ||
            goal.find("walk up 3; press A") == std::string::npos ||
            goal.find("3:00") == std::string::npos ||
            goal.find("Do not save the game") == std::string::npos ||
            goal.find("reached=true") == std::string::npos
        ){
            wrong++;
            logger.log("Assistant test: failed: the goal of the AI's way back after a detour in the Auto Story:\n" + goal, COLOR_RED);
        }
        //  Of a long detour the newest calls are in that goal.
        std::vector<std::string> calls(30, "press " + std::string(70, 'A'));
        calls.emplace_back("walk up 9");
        calls.emplace_back("walk left (not known how far, 5 asked)");
        const std::string words = story_trail_words(calls);
        const std::vector<std::string> many(50, "walk up 1");
        if (story_trail_words({}) != "" || story_trail_words({"walk up 3", "press A"}) != "walk up 3; press A" ||
            words.compare(0, 12, "(...) press ") != 0 || words.size() > 1500 ||
            story_detour_return_goal(place, "", words, 60000).find("; walk up 9; walk left (not known how far, 5 asked)\n") == std::string::npos ||
            story_trail_words(many).size() != 6 + 40 * 9 + 39 * 2
        ){
            wrong++;
            logger.log("Assistant test: failed: what is told of a long detour: " + words, COLOR_RED);
        }
    }
    //  The same for the AI Plays of the other games: for each game its
    //  controller, with and without saving and HOME.
    int game_cases = 0;
    std::set<std::string> identifiers;
    for (ClaudePlays::GameId id : ClaudePlays::all_games()){
        const ClaudePlays::GameProfile& profile = ClaudePlays::game_profile(id);
        if (!identifiers.insert(profile.identifier).second){
            wrong++;
            logger.log("Assistant test: failed: two games with the identifier " + profile.identifier, COLOR_RED);
        }
        const ClaudePlays::PadLayout& layout = ClaudePlays::pad_layout(profile.pad);
        for (bool allowed : {false, true}){
            game_cases++;
            ClaudePlays::AnyGameOptions options;
            options.allow_save = allowed;
            options.allow_home = allowed;
            std::vector<Assistant::PlayTool> tools = ClaudePlays::any_game_tools(layout, options, profile.save_routine);
            for (Assistant::PlayTool& tool : ClaudePlays::session_tools()){
                tools.push_back(std::move(tool));
            }
            std::set<std::string> names;
            bool saves = false;
            bool home = false;
            for (const Assistant::PlayTool& tool : tools){
                const JsonValue schema = parse_json(tool.input_schema);
                const JsonObject* object = schema.to_object();
                const bool fine =
                    object != nullptr &&
                    object->get_string_default("type") == "object" &&
                    object->get_object("properties") != nullptr &&
                    !tool.name.empty() && !tool.description.empty() &&
                    names.insert(tool.name).second;
                if (!fine){
                    wrong++;
                    logger.log(
                        "Assistant test: failed: the tool \"" + tool.name + "\" of AI Plays for " + profile.identifier,
                        COLOR_RED
                    );
                }
                saves = saves || tool.name == "save_game";
                home = home || tool.input_schema.find("\"HOME\"") != std::string::npos;
            }
            ClaudePlays::GameFacts facts;
            facts.name = profile.name;
            facts.notes = profile.notes;
            const std::string instructions = ClaudePlays::any_game_instructions(layout, options, facts, profile.save_routine);
            if (tools.size() < 8 || saves != (allowed && profile.save_routine) || home != (allowed && layout.has_home) ||
                (instructions.find("Do not save the game") != std::string::npos) == allowed ||
                (instructions.find("does not know which game") != std::string::npos) != profile.name.empty()
            ){
                wrong++;
                logger.log("Assistant test: failed: what Claude gets for " + profile.identifier, COLOR_RED);
            }
            //  Played by another AI program: its goal is its own and nothing is
            //  started over, in every list.
            ClaudePlays::AnyGameOptions external_options = options;
            external_options.external = true;
            const std::string external_instructions =
                ClaudePlays::any_game_instructions(layout, external_options, facts, profile.save_routine);
            if (external_instructions.find("gave you the goal in this conversation") == std::string::npos ||
                external_instructions.find("starts the conversation over") != std::string::npos ||
                instructions.find("starts the conversation over") == std::string::npos ||
                instructions.find("gave you the goal in this conversation") != std::string::npos ||
                external_instructions.substr(0, 512).find("call done when the goal is reached or cannot be.") == std::string::npos ||
                (external_instructions.find("Do not save the game") != std::string::npos) == allowed
            ){
                wrong++;
                logger.log("Assistant test: failed: what another AI program is told in AI Plays for " + profile.identifier, COLOR_RED);
            }
            //  A game with readers: Claude is told what "The program sees" is
            //  worth (and only then). Which games have them: ClaudePlays_Sees_Tests.cpp.
            ClaudePlays::AnyGameOptions reader_options = options;
            reader_options.readers = true;
            const std::string reader_instructions =
                ClaudePlays::any_game_instructions(layout, reader_options, facts, profile.save_routine);
            if (instructions.find("\"The program sees: ...\"") != std::string::npos ||
                reader_instructions.find("\"The program sees: ...\"") == std::string::npos ||
                reader_instructions.find("a reader can be wrong") == std::string::npos
            ){
                wrong++;
                logger.log("Assistant test: failed: what Claude is told of the readers in AI Plays for " + profile.identifier, COLOR_RED);
            }
            //  A game whose text is not English: Claude is told (and only then).
            ClaudePlays::GameFacts japanese = facts;
            japanese.text_language = "Japanese";
            const std::string japanese_instructions =
                ClaudePlays::any_game_instructions(layout, options, japanese, profile.save_routine);
            if (instructions.find("The text on the screen is in") != std::string::npos ||
                japanese_instructions.find("The text on the screen is in Japanese, and read_text reads it as Japanese") == std::string::npos
            ){
                wrong++;
                logger.log("Assistant test: failed: the language of the text told to Claude for " + profile.identifier, COLOR_RED);
            }
        }
    }
    //  The games that have nothing but AI Plays: their list is its name,
    //  a card, that program and Macro (AIPlaysAll_Macro.h).
    int list_cases = 0;
    for (ClaudePlays::GameId id : ClaudePlays::all_games()){
        if (!ClaudePlays::has_only_claude_plays(id)){
            continue;
        }
        list_cases++;
        const ClaudePlays::GameProfile& profile = ClaudePlays::game_profile(id);
        const ClaudePlays::GameOnlyList list(id);
        const ImageViewRGB32& card = list.icon();
        const std::vector<PanelListDescriptor::ProgramSummary> programs = list.program_summaries();
        if (list.name() != profile.title || !card || card.width() != 256 || card.height() != 128 ||
            programs.size() != 2 || programs[0].name != "AI Plays" || programs[1].name != "Macro"
        ){
            wrong++;
            logger.log("Assistant test: failed: the list of " + profile.title + " (a card, AI Plays and Macro)", COLOR_RED);
        }
    }
    logger.log(
        wrong == 0
            ? "Assistant test: the tools of AI Plays are what the API takes (FireRed and LeafGreen, and " +
              std::to_string(game_cases) + " cases of the " + std::to_string(ClaudePlays::all_games().size()) +
              " other lists; " + std::to_string(list_cases) + " lists have nothing else)."
            : std::string("Assistant test: the tools of AI Plays are not right."),
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return result.failed + wrong;
}



//  The texts of the programs that set a color for themselves (<font color="blue">,
//  written for a white background) in a shade that reads on the theme: on
//  Night and on Day, again after the theme changes while they are open, and
//  not at all in the classic themes. Returns how many checks failed.
int check_text_colors(Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool ok, const char* what){
        checks++;
        if (!ok){
            wrong++;
            logger.log(std::string("Color test: FAILED: ") + what, COLOR_RED);
        }
    };

    const QString BLUE = "<font color=\"blue\" size=4><b>This is the host Switch.</b></font>";
    const QString ORANGE = "<font color='orange'>Warning: this takes a lot of memory.</font>";
    const QString RED = "<font color=\"red\">Careful.</font>";
    const QString PLAIN = "<b>No color of its own.</b>";
    const QString TWICE = "<font color=\"blue\">a</font> and <font color=\"orange\">b</font>";

    QLabel blue(BLUE);
    QLabel orange(ORANGE);
    QLabel red(RED);
    QLabel plain(PLAIN);
    QLabel twice(TWICE);
    QLabel* labels[] = {&blue, &orange, &red, &plain, &twice};

    //  The colors in a text, as colors.
    const auto colors_of = [](const QString& text){
        std::vector<Color> colors;
        static const QRegularExpression pattern("color\\s*=\\s*[\"']([^\"']+)[\"']");
        QRegularExpressionMatchIterator matches = pattern.globalMatch(text);
        while (matches.hasNext()){
            const QColor color(matches.next().captured(1));
            colors.emplace_back(0xff000000u | ((uint32_t)color.rgb() & 0xffffffu));
        }
        return colors;
    };
    //  The text without its colors: nothing else may change.
    const auto without_colors = [](QString text){
        static const QRegularExpression pattern("color\\s*=\\s*[\"'][^\"']*[\"']");
        return text.replace(pattern, "color=");
    };
    const auto readable = [&](const QString& text){
        const std::vector<Color> colors = colors_of(text);
        for (const Color& color : colors){
            if ((uint32_t)theme_readable(color) != (uint32_t)color){
                return false;
            }
        }
        return !colors.empty();
    };

    for (QLabel* label : labels){
        label->setAttribute(Qt::WA_DontShowOnScreen, true);
    }
    const auto show_all = [&]{
        for (QLabel* label : labels){
            label->hide();
            label->show();
        }
    };

    const UiThemeMode before = CURRENT_THEME;

    //  Night: blue does not read on it.
    apply_theme(UiThemeMode::POCKET_NIGHT);
    show_all();
    check(readable(blue.text()) && readable(orange.text()) && readable(red.text()) && readable(twice.text()), "at night every color of a text reads on the background");
    check(blue.text() != BLUE, "at night blue is lightened");
    check(
        without_colors(blue.text()) == without_colors(BLUE) && without_colors(orange.text()) == without_colors(ORANGE) &&
        without_colors(twice.text()) == without_colors(TWICE),
        "only the colors change, not the rest of a text"
    );
    check(plain.text() == PLAIN, "a text without a color is left alone");
    check(colors_of(twice.text()).size() == 2, "both colors of a text are changed");

    //  Day: orange does not read on it.
    apply_theme(UiThemeMode::POCKET_DAY);
    check(readable(blue.text()) && readable(orange.text()) && readable(red.text()) && readable(twice.text()), "by day every color reads, after the theme changed while the labels were open");
    check(orange.text() != ORANGE, "by day orange is darkened");
    check(blue.text() == BLUE, "by day blue is as written again: it reads already");
    check(plain.text() == PLAIN, "a text without a color is still left alone");

    //  A text that the program sets later.
    blue.setText(ORANGE);
    show_all();
    check(readable(blue.text()) && without_colors(blue.text()) == without_colors(ORANGE), "a new text is changed as well");

    //  The classic themes: as written.
    apply_theme(UiThemeMode::DEFAULT_MODE);
    blue.setText(BLUE);
    show_all();
    check(
        blue.text() == BLUE && orange.text() == ORANGE && red.text() == RED && twice.text() == TWICE && plain.text() == PLAIN,
        "in the classic theme the texts are as the programs wrote them"
    );

    apply_theme(before);

    logger.log(
        "Color test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The output window's filter and search: lines in red and orange stay when
//  only the warnings and errors are asked for, lines that come in under the
//  filter follow it, and the search marks, counts and steps through its
//  matches. Returns how many checks failed.
//  The windows that are open next to this one (not counting it).
int other_windows(const QWidget& window){
    int count = 0;
    for (QWidget* widget : QApplication::topLevelWidgets()){
        if (widget != &window && widget->isVisible() && widget->windowType() != Qt::ToolTip){
            count++;
        }
    }
    return count;
}

int check_window_panels(MainWindow& window, Logger& logger, const std::function<void(const char*)>& save){
    int wrong = 0;
    auto check = [&](bool ok, const char* what){
        if (!ok){
            wrong++;
            logger.log(std::string("Panel test: FAILED: ") + what, COLOR_RED);
        }
    };
    AIPlaysAll::PanelOverlay& panel = window.panel_overlay();
    const int others = other_windows(window);
    check(!panel.is_open() && window.window_panel() == MainWindow::WindowPanel::NONE, "no panel is open to begin with");

    struct Case{
        MainWindow::WindowPanel kind;
        const char* title;
        const char* picture;
    };
    const Case CASES[] = {
        {MainWindow::WindowPanel::OUTPUT,   "Output",   "night-blue-panel-output"},
        {MainWindow::WindowPanel::BUTTONS,  "Buttons",  "night-blue-panel-buttons"},
        {MainWindow::WindowPanel::CONSOLES, "Consoles", "night-blue-panel-consoles"},
        {MainWindow::WindowPanel::ABOUT,    "About",    "night-blue-panel-about"},
    };
    for (const Case& one : CASES){
        const std::string name = one.title;
        logger.log("Panel test: " + name);
        window.show_window_panel(one.kind);
        let_run(200);
        check(panel.is_open() && window.window_panel() == one.kind, (name + ": the panel is open").c_str());
        check(panel.title() == QString::fromLatin1(one.title), (name + ": it has its title").c_str());
        check(panel.isVisible() && panel.content() != nullptr && panel.content()->isVisible(), (name + ": what it holds is shown").c_str());
        check(other_windows(window) == others, (name + ": no window opened next to the window").c_str());
        check(panel.content() != nullptr && panel.content()->parentWidget() != nullptr && !panel.content()->isWindow(),
            (name + ": what it holds is no window of its own").c_str());
        check(panel.card_rect().width() > 200 && panel.card_rect().height() > 150 && panel.rect().contains(panel.card_rect()),
            (name + ": the card is inside the window").c_str());
        save(one.picture);

        //  The same button again puts it away; so does Esc, the cross and a click beside the card.
        window.show_window_panel(one.kind);
        check(!panel.is_open() && !panel.isVisible() && window.window_panel() == MainWindow::WindowPanel::NONE, (name + ": the same button puts it away").c_str());

        window.show_window_panel(one.kind);
        let_run(100);
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QApplication::sendEvent(&panel, &escape);
        check(!panel.is_open(), (name + ": Esc puts it away").c_str());

        window.show_window_panel(one.kind);
        let_run(100);
        if (QPushButton* close = panel.findChild<QPushButton*>("ppPanelClose")){
            close->click();
        }
        check(!panel.is_open(), (name + ": the cross puts it away").c_str());

        window.show_window_panel(one.kind);
        let_run(100);
        {
            const QPointF at(4, 4);
            QMouseEvent press(QEvent::MouseButtonPress, at, panel.mapToGlobal(at), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(&panel, &press);
        }
        check(!panel.is_open(), (name + ": a click beside the card puts it away").c_str());
        check(other_windows(window) == others, (name + ": and still no window next to the window").c_str());
    }

    //  One panel at a time: the next one takes the place of the one before.
    window.show_window_panel(MainWindow::WindowPanel::OUTPUT);
    let_run(100);
    QWidget* output = panel.content();
    window.show_window_panel(MainWindow::WindowPanel::BUTTONS);
    let_run(100);
    check(panel.is_open() && panel.title() == "Buttons" && panel.content() != output && output != nullptr && !output->isVisible(), "a second panel takes the place of the first");
    //  The log in its panel also gets Esc from its own search box (which ignores it).
    window.show_window_panel(MainWindow::WindowPanel::OUTPUT);
    let_run(100);
    if (QLineEdit* search = window.output_window().findChild<QLineEdit*>("ppLogSearch")){
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QApplication::sendEvent(search, &escape);
        check(!panel.is_open(), "Esc in the search of the log puts the panel away");
    }else{
        check(false, "the log has its search box in the panel");
    }
    window.show_window_panel(MainWindow::WindowPanel::NONE);
    check(other_windows(window) == others, "no window was left open");
    return wrong;
}

int check_output_window(MainWindow& window, Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool ok, const char* what){
        checks++;
        if (!ok){
            wrong++;
            logger.log(std::string("Output window test: FAILED: ") + what, COLOR_RED);
        }
    };

    LoggerWindow& output = window.output_window();
    QTextEdit* text = output.findChild<QTextEdit*>("centralwidget");
    QCheckBox* problems = output.findChild<QCheckBox*>("ppLogProblems");
    QLineEdit* search = output.findChild<QLineEdit*>("ppLogSearch");
    QPushButton* next = output.findChild<QPushButton*>("ppLogNext");
    QPushButton* previous = output.findChild<QPushButton*>("ppLogPrevious");
    QLabel* matches = output.findChild<QLabel*>("ppLogMatches");
    if (text == nullptr || problems == nullptr || search == nullptr || next == nullptr || previous == nullptr || matches == nullptr){
        logger.log("Output window test: FAILED: the window has no text, filter or search", COLOR_RED);
        return 1;
    }

    //  The text as shown (a space in the log is a non-breaking one).
    const auto shown = [&]{
        return text->toPlainText().replace(QChar(0xa0), ' ');
    };
    const auto wait_for = [&](const QString& what){
        for (int c = 0; c < 200 && !shown().contains(what); c++){
            let_run(50);
        }
        return shown().contains(what);
    };

    output.log("zq7x plain one");
    output.log("zq7x error", COLOR_RED);
    output.log("zq7x warning", COLOR_ORANGE);
    output.log("zq7x plain two", COLOR_BLUE);
    check(wait_for("zq7x plain two"), "the lines came into the window");
    {
        const QString all = shown();
        const qsizetype one = all.indexOf("zq7x plain one");
        const qsizetype error = all.indexOf("zq7x error");
        const qsizetype warning = all.indexOf("zq7x warning");
        const qsizetype two = all.indexOf("zq7x plain two");
        check(one >= 0 && one < error && error < warning && warning < two, "all four lines, in order");
    }

    //  The filter.
    problems->setChecked(true);
    check(
        shown().contains("zq7x error") && shown().contains("zq7x warning") &&
        !shown().contains("zq7x plain one") && !shown().contains("zq7x plain two"),
        "only the red and the orange line stay under the filter"
    );
    output.log("zq7x late plain");
    output.log("zq7x late error", COLOR_RED);
    check(wait_for("zq7x late error"), "a line in red comes in under the filter");
    check(!shown().contains("zq7x late plain"), "a plain line that comes in under the filter stays out");
    problems->setChecked(false);
    check(
        shown().contains("zq7x plain one") && shown().contains("zq7x late plain") && shown().contains("zq7x late error"),
        "without the filter every line is back, also the one that came in under it"
    );

    //  The search.
    search->setText("zq7x");
    check(text->extraSelections().size() == 6, "every match is marked (6)");
    check(matches->text() == AIPlaysAll::tr_ui("Matches: %1").arg(6), "the matches are counted");
    next->click();
    check(text->textCursor().selectedText() == "zq7x", "next selects a match");
    const int first = text->textCursor().selectionStart();
    next->click();
    const int second = text->textCursor().selectionStart();
    check(second > first, "next goes on to the next match");
    previous->click();
    check(text->textCursor().selectionStart() == first, "previous goes back");
    previous->click();
    check(text->textCursor().selectionStart() > second, "previous from the first goes round to the last");
    next->click();
    check(text->textCursor().selectionStart() == first, "next from the last goes round to the first");

    problems->setChecked(true);
    check(
        text->extraSelections().size() == 3 && matches->text() == AIPlaysAll::tr_ui("Matches: %1").arg(3),
        "the search follows the filter (3)"
    );
    problems->setChecked(false);
    search->setText("zq7x no such text");
    check(text->extraSelections().isEmpty() && matches->text() == AIPlaysAll::tr_ui("No matches"), "no matches");
    search->clear();
    check(text->extraSelections().isEmpty() && matches->text().isEmpty(), "an empty search marks nothing");

    //  Copy: the lines that are shown, as plain text (with the filter).
    if (QPushButton* copy = output.findChild<QPushButton*>("ppLogCopy")){
        problems->setChecked(true);
        copy->click();
        const QString copied = QGuiApplication::clipboard()->text();
        check(copied.contains("zq7x error") && copied.contains("zq7x late error") && !copied.contains("zq7x plain one"),
            "Copy copies the lines that are shown");
        check(!copied.contains(QChar(0xa0)) && copied.contains("zq7x late error"), "with plain spaces");
        problems->setChecked(false);
    }else{
        check(false, "the window has a Copy button");
    }

    logger.log(
        "Output window test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}

//  Options that are made for the test of the search: a group with two
//  options, one with an accent in it, a loose one, a group that is closed
//  (what is in it is not made), and one that the program hides.
class SearchTestOptions : public BatchOption{
public:
    SearchTestOptions()
        : BatchOption(LockMode::UNLOCK_WHILE_RUNNING)
        , alpha("Alpha group", LockMode::UNLOCK_WHILE_RUNNING)
        , beta("Beta option", LockMode::UNLOCK_WHILE_RUNNING, false)
        , gamma("Gamma option with caf\xc3\xa9", LockMode::UNLOCK_WHILE_RUNNING, false)
        , delta("Delta option", LockMode::UNLOCK_WHILE_RUNNING, false)
        , closed("Closed group", LockMode::UNLOCK_WHILE_RUNNING, GroupOption::EnableMode::ALWAYS_ENABLED, false, false)
        , inside("Inside option", LockMode::UNLOCK_WHILE_RUNNING, false)
        , secret("Secret option", LockMode::UNLOCK_WHILE_RUNNING, false)
    {
        alpha.add_option(beta, "beta");
        alpha.add_option(gamma, "gamma");
        closed.add_option(inside, "inside");
        secret.set_visibility(ConfigOptionState::HIDDEN);
        add_option(alpha, "alpha");
        add_option(delta, "delta");
        add_option(closed, "closed");
        add_option(secret, "secret");
    }

    GroupOption alpha;
    BooleanCheckBoxOption beta;
    BooleanCheckBoxOption gamma;
    BooleanCheckBoxOption delta;
    GroupOption closed;
    BooleanCheckBoxOption inside;
    BooleanCheckBoxOption secret;
};

//  The search field of the settings: on the options of the settings page as
//  they are, and on a few that are made for it. The settings page has to be
//  open. Returns how many checks failed.
int check_settings_search(MainWindow& window, Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool ok, const char* what){
        checks++;
        if (!ok){
            wrong++;
            logger.log(std::string("Settings search test: FAILED: ") + what, COLOR_RED);
        }
    };

    //  The settings page.
    QLineEdit* search = window.findChild<QLineEdit*>("ppOptionsSearch");
    QLabel* none = window.findChild<QLabel*>("ppOptionsSearchNone");
    if (search == nullptr || none == nullptr || search->parentWidget() == nullptr){
        logger.log("Settings search test: FAILED: the settings page has no search field", COLOR_RED);
        return 1;
    }
    QWidget* panel = search->parentWidget();
    const auto text_of = [](QWidget* widget) -> QString{
        if (QLabel* label = qobject_cast<QLabel*>(widget)){
            return label->text();
        }
        if (QAbstractButton* button = qobject_cast<QAbstractButton*>(widget)){
            return button->text();
        }
        return QString();
    };
    //  An option of the page, by a piece of its explanation.
    const auto option_with = [&](const QString& piece) -> QWidget*{
        for (QWidget* widget : panel->findChildren<QWidget*>()){
            if (text_of(widget).contains(piece)){
                return widget;
            }
        }
        return nullptr;
    };
    const auto shown = [&](const QString& piece){
        QWidget* widget = option_with(piece);
        return widget != nullptr && widget->isVisibleTo(panel);
    };
    const auto hidden_by_program = [&]{
        int count = 0;
        for (QWidget* widget : panel->findChildren<QWidget*>()){
            if (widget->isHidden() && !widget->property("ppSearchHidden").toBool()){
                count++;
            }
        }
        return count;
    };
    const auto hidden_by_search = [&]{
        int count = 0;
        for (QWidget* widget : panel->findChildren<QWidget*>()){
            if (widget->property("ppSearchHidden").toBool()){
                count++;
            }
        }
        return count;
    };

    check(search->text().isEmpty() && none->isHidden(), "the field starts empty, without the message");
    check(option_with("Holds off") != nullptr && option_with("Night and Day are") != nullptr, "the settings have the options the test looks for");
    check(shown("Holds off") && shown("Night and Day are"), "every option is shown to begin with");
    const int hidden_before = hidden_by_program();

    search->setText("holds off");
    check(shown("Holds off") && !shown("Night and Day are"), "a word of the explanation finds the option and hides the others");
    check(none->isHidden(), "no message when something is found");
    search->setText("  HOLDS   Off ");
    check(shown("Holds off") && !shown("Night and Day are"), "capitals and extra spaces do not matter");
    search->setText("pokemon automation");
    check(shown("Night and Day are") && !shown("Holds off"), "a word without the accent finds the theme (Pok\u00e9mon Automation in its explanation)");
    search->setText("qqqq zzzz");
    check(!shown("Holds off") && !shown("Night and Day are"), "nothing is shown for words that nothing has");
    check(!none->isHidden(), "the message comes when nothing is found");
    search->clear();
    check(shown("Holds off") && shown("Night and Day are") && none->isHidden(), "clearing shows everything again, without the message");
    check(hidden_by_search() == 0, "nothing stays hidden by the search once it is cleared");
    check(hidden_by_program() == hidden_before, "what the program hides is the same before and after");

    //  The options that are made for it.
    SearchTestOptions options;
    QWidget host;
    QVBoxLayout* layout = new QVBoxLayout(&host);
    ConfigWidget* widget = ConfigWidget::make_from_option(options, &host);
    layout->addWidget(&widget->widget());
    host.setAttribute(Qt::WA_DontShowOnScreen, true);
    host.show();
    let_run(50);

    const auto row_of = [&](ConfigOption& option) -> QWidget*{
        for (QWidget* inner : host.findChildren<QWidget*>()){
            ConfigWidget* config = dynamic_cast<ConfigWidget*>(inner);
            if (config != nullptr && &config->option() == &option){
                return inner;
            }
        }
        return nullptr;
    };
    const auto is_shown = [&](ConfigOption& option){
        QWidget* row = row_of(option);
        return row != nullptr && row->isVisibleTo(&host);
    };
    //  Which of them are shown: group, beta, gamma, delta, closed group, secret.
    const auto pattern = [&]{
        std::string text;
        for (ConfigOption* option : std::initializer_list<ConfigOption*>{
            &options.alpha, &options.beta, &options.gamma, &options.delta, &options.closed, &options.secret
        }){
            text += is_shown(*option) ? '1' : '0';
        }
        return text;
    };
    QWidget* list = &widget->widget();

    check(row_of(options.beta) != nullptr && row_of(options.inside) == nullptr, "the group that is open has its options and the closed one has not");
    check(pattern() == "111110", "to begin with: all shown but the one that the program hides");
    check(AIPlaysAll::filter_options(*list, "") == 4, "four options (the closed group counts as one)");

    check(AIPlaysAll::filter_options(*list, "beta") == 1 && pattern() == "110000", "an option is shown with the group it is in, and the others are not");
    check(AIPlaysAll::filter_options(*list, "alpha") == 2 && pattern() == "111000", "the title of a group shows everything in it");
    check(AIPlaysAll::filter_options(*list, "alpha beta") == 1 && pattern() == "110000", "a word for the group and a word for the option");
    check(AIPlaysAll::filter_options(*list, "beta gamma") == 0 && pattern() == "000000", "words that are in different options find nothing");
    check(AIPlaysAll::filter_options(*list, "CAFE") == 1 && pattern() == "101000", "an accent does not matter, a capital neither");
    check(AIPlaysAll::filter_options(*list, "option") == 3 && pattern() == "111100", "what the program hides is not found, and stays hidden");
    check(AIPlaysAll::filter_options(*list, "secret") == 0 && pattern() == "000000", "the hidden option is not shown for its own name");
    check(AIPlaysAll::filter_options(*list, "closed") == 1 && pattern() == "000010", "a group that is closed is found by its title");
    check(AIPlaysAll::filter_options(*list, "inside") == 0 && pattern() == "000000", "a group that is closed is not searched inside");
    check(AIPlaysAll::filter_options(*list, "delta") == 1 && pattern() == "000100", "a loose option");
    check(AIPlaysAll::filter_options(*list, "   ") == 4 && pattern() == "111110", "only spaces show everything again, the hidden one still hidden");
    {
        QWidget* secret = row_of(options.secret);
        check(secret != nullptr && secret->isHidden() && !secret->property("ppSearchHidden").toBool(), "the option of the program was never taken over by the search");
    }

    logger.log(
        "Settings search test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The report of where the time of a run went: how a time is written, the
//  lines for a run with goes that did not come through, a run of nothing, and
//  the timer that counts a go as lost when it ends in an exception.
int check_story_times(Logger& logger){
    using namespace NintendoSwitch::PokemonFRLG;
    namespace Times = AutoStoryTimes;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Story times test: FAILED: ") + what, COLOR_RED);
        }
    };
    const auto seconds = [](int64_t count){ return Milliseconds(count * 1000); };

    check(Times::time_text(Milliseconds(0)) == "0 s", "no time");
    check(Times::time_text(Milliseconds(499)) == "0 s" && Times::time_text(Milliseconds(500)) == "1 s", "rounded to the second");
    check(Times::time_text(Milliseconds(-5000)) == "0 s", "no time below nothing");
    check(Times::time_text(seconds(42)) == "42 s", "seconds");
    check(Times::time_text(seconds(25 * 60 + 10)) == "25 min 10 s", "minutes and seconds");
    check(Times::time_text(seconds(3599)) == "59 min 59 s", "just under an hour");
    check(Times::time_text(Milliseconds(3599500)) == "1 h 0 min", "just over: an hour");
    check(Times::time_text(seconds(2 * 3600 + 5 * 60 + 40)) == "2 h 5 min", "hours and minutes");

    Times::Times times;
    check(times.report(seconds(100)).empty(), "no lines for a run without a segment");
    times.add("C01_01", "Alpha", 1, seconds(600), true);
    times.add("C02_01", "Beta", 2, seconds(300), false);
    times.add("C02_01", "Beta", 2, seconds(100), true);
    times.add("C02_02", "Skipped", 2, Milliseconds(400), true);
    check(times.goes() == 4 && times.failed_goes() == 1, "the goes are counted");
    const std::vector<std::string> lines = times.report(seconds(1200));
    check(lines.size() == 4, "a line for the run, two segments and the chapters");
    if (lines.size() == 4){
        check(
            lines[0] == "Where the time went: 20 min 0 s in this run, 16 min 40 s (83 %) in 2 segments, "
            "of which 5 min 0 s (25 %) in goes that did not come through. The rest (3 min 20 s) is the "
            "start, the loads after a reset and what the program does between the segments.",
            "the line for the run"
        );
        check(lines[1] == "  C01_01 (Alpha): 10 min 0 s (50 %)", "the longest segment");
        check(
            lines[2] == "  C02_01 (Beta): 6 min 40 s (33 %), 2 goes, 1 did not come through",
            "the next one, with its goes"
        );
        check(lines[3] == "Longest chapters: 1: 10 min 0 s (50 %), 2: 6 min 40 s (33 %)", "the chapters");
    }
    check(times.report(seconds(1200), 1).size() == 3, "the number of segments listed can be set");
    //  A run time that is shorter than its segments (a clock that went
    //  back): the segments' time is taken for it.
    {
        const std::vector<std::string> short_run = times.report(seconds(10));
        check(
            !short_run.empty() &&
            short_run[0].find("16 min 40 s in this run, 16 min 40 s (100 %)") != std::string::npos,
            "never over 100 %"
        );
    }
    //  One chapter: no line for the chapters. Nothing lost: no word of it.
    {
        Times::Times one;
        one.add("C03_01", "Gamma", 3, seconds(90), true);
        const std::vector<std::string> only = one.report(seconds(100));
        check(
            only.size() == 2 && only[0].find("goes that did not come through") == std::string::npos &&
            only[0].find("in 1 segment.") != std::string::npos,
            "one chapter, nothing lost"
        );
    }
    //  The timer.
    {
        Times::Times timed;
        {
            Times::Timer timer(timed, "T01", "Done", 1);
            timer.done();
        }
        try{
            Times::Timer timer(timed, "T02", "Left by an exception", 1);
            throw std::runtime_error("stop");
        }catch (const std::runtime_error&){
        }
        check(timed.goes() == 2 && timed.failed_goes() == 1, "a go that ends in an exception is lost, one that was done is not");
    }

    logger.log(
        "Story times test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The clip of a shiny: its file name, how its size is written, and what is
//  small enough to send. (The saving and the message need a console.)
int check_shiny_clip(Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Shiny clip test: FAILED: ") + what, COLOR_RED);
        }
    };
    const std::string stamp = "20261126-153012123456";
    check(
        clip_file_name("ShinyHunt-Overworld", stamp) == "Shiny-ShinyHunt-Overworld-20261126-153012123456.mp4",
        "the name has the program and the time"
    );
    check(clip_file_name("Legendary Reset", stamp) == "Shiny-Legendary-Reset-" + stamp + ".mp4", "a space becomes a dash");
    check(clip_file_name("a/b\\c:d*e?\"f<g>h|i", stamp) == "Shiny-abcdefghi-" + stamp + ".mp4", "what a file name cannot have is left out");
    check(clip_file_name("../../x", stamp) == "Shiny-x-" + stamp + ".mp4", "no way out of the folder");
    check(clip_file_name("", stamp) == "Shiny-" + stamp + ".mp4", "no program");
    check(clip_file_name("X", "a:b") == "Shiny-X.mp4", "a time with nothing of a time in it");
    check(clip_file_name("X", "../../y") == "Shiny-X.mp4", "no way out of the folder through the time");

    check(clip_size_text(0) == "0 KB", "no size");
    check(clip_size_text(1) == "1 KB" && clip_size_text(1024) == "1 KB" && clip_size_text(1025) == "2 KB", "a size under a megabyte is rounded up");
    check(clip_size_text(812 * 1024) == "812 KB", "kilobytes");
    check(clip_size_text(1024 * 1024) == "1.0 MB" && clip_size_text(6710886) == "6.4 MB", "megabytes");

    check(!clip_can_be_sent(0), "an empty clip is not sent");
    check(clip_can_be_sent(1) && clip_can_be_sent(CLIP_SEND_LIMIT), "a small clip is sent, also at the limit");
    check(!clip_can_be_sent(CLIP_SEND_LIMIT + 1), "a clip over the limit is not");

    //  A shiny that is told in more than one place.
    {
        OneClipPerShiny clips;
        const int video = 0;
        const int other = 0;
        const WallClock now = current_time();
        check(clips.first(&video, now), "a shiny gets a clip");
        check(!clips.first(&video, now + std::chrono::seconds(5)), "told once more: no second clip");
        check(clips.first(&other, now + std::chrono::seconds(5)), "a shiny on another console gets its own");
        check(clips.first(&video, now + SAME_SHINY), "the next shiny gets a clip");
        check(clips.first(&video, now - std::chrono::hours(1)), "also with the computer's clock set back");
    }
    check(clip_program_name("PokemonSwSh:StatsReset") == "PokemonSwSh-StatsReset", "the name of a program in the name of its clip");

    //  The species in the message "Shiny found".
    check(shiny_species_text("") == "not read", "no species read");
    check(shiny_species_text("pidgey") == "Pidgey", "a slug by its name");
    check(shiny_species_text("Pidgey") == "Pidgey", "a name stays");
    check(shiny_species_text("some-unknown-thing") == "Some Unknown Thing", "an unknown slug with capitals and spaces");
    {
        const auto fields = shiny_found_fields("pidgey", {{"Where:", "Chapter 2: Route 3"}, {"What happens:", ""}});
        check(
            fields.size() == 2 && fields[0].first == "Species:" && fields[0].second == "Pidgey" &&
            fields[1].first == "Where:",
            "the species first, an empty field left out"
        );
        check(shiny_found_fields("", {}).empty(), "no species: no field");
    }

    logger.log(
        "Shiny clip test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The conversion that matched is kept for the next start
//  (VideoFrameConverter::read_known()): a converter that finds it there does not
//  ask Qt at all.
int check_known_video_colors(Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Known video colors test: FAILED: " + what, COLOR_RED);
        }
    };
    QTemporaryDir folder;
    const std::string path = folder.filePath("colors.json").toStdString();

    //  A frame of a size that no other test has, in strong colors.
    QVideoFrameFormat format(QSize(66, 50), QVideoFrameFormat::Format_NV12);
    format.setColorSpace(QVideoFrameFormat::ColorSpace_BT601);
    format.setColorRange(QVideoFrameFormat::ColorRange_Video);
    const auto fill = [](QVideoFrame& picture) -> bool{
        if (!picture.isValid() || !picture.map(QVideoFrame::WriteOnly) || picture.planeCount() < 2){
            return false;
        }
        for (int plane = 0; plane < 2; plane++){
            for (int row = 0; row < (plane == 0 ? 50 : 25); row++){
                uchar* line = picture.bits(plane) + (ptrdiff_t)row * picture.bytesPerLine(plane);
                for (int x = 0; x < 66; x++){
                    line[x] = plane == 0 ? (uchar)(60 + 2 * row + x) : (uchar)(x % 2 == 0 ? 90 : 200);
                }
            }
        }
        picture.unmap();
        return true;
    };
    QVideoFrame frame(format);
    if (!fill(frame)){
        logger.log("Known video colors test: FAILED: no NV12 frame could be made to test with", COLOR_RED);
        return 1;
    }

    const auto write = [&](const std::string& qt, const std::string& conversion){
        JsonObject video;
        video["Width"] = 66;
        video["Height"] = 50;
        video["Pixels"] = (int)QVideoFrameFormat::Format_NV12;
        video["Space"] = (int)frame.surfaceFormat().colorSpace();
        video["Range"] = (int)frame.surfaceFormat().colorRange();
        video["Conversion"] = conversion;
        JsonArray videos;
        videos.push_back(std::move(video));
        JsonObject root;
        root["Qt"] = qt;
        root["Videos"] = std::move(videos);
        root.dump(path);
    };
    check(VideoFrameConverter::read_known(path) == 0, "no file: nothing is known");
    Filesystem::create_directories(Filesystem::Path(folder.path().toStdString()));
    string_to_file(path, "{\"Qt\": ");
    check(VideoFrameConverter::read_known(path) == 0, "half a file: nothing is known");
    //  (Not the conversion that Qt has for these colors, to tell them apart.)
    write("5.0.0", YUV_CONVERSIONS[7].name);
    check(VideoFrameConverter::read_known(path) == 0, "a file of another Qt is not used");
    write(qVersion(), "no such conversion");
    check(VideoFrameConverter::read_known(path) == 0, "nor a conversion that does not exist");
    {
        VideoFrameConverter converter(logger);
        double mean = 0;
        int largest = 0;
        check(
            compare_images(converter.convert(frame), qt_frame_to_image(frame), mean, largest) && largest == 0,
            "a video that is not known is converted by Qt at first"
        );
    }
    write(qVersion(), YUV_CONVERSIONS[7].name);
    check(VideoFrameConverter::read_known(path) == 1, "a file of this Qt is used");
    check(VideoFrameConverter::read_known(path) == 0, "what is known already is not taken again");
    {
        VideoFrameConverter converter(logger);
        double mean = 0;
        int largest = 0;
        check(
            compare_images(converter.convert(frame), yuv_frame_to_image_mapping(frame, YUV_CONVERSIONS[7]), mean, largest) && largest == 0,
            "the first frame has the conversion of the file"
        );
        check(
            compare_images(converter.convert(frame), qt_frame_to_image(frame), mean, largest) && mean > 3,
            "which is not Qt's here"
        );
        QVideoFrameFormat other = format;
        other.setColorRange(QVideoFrameFormat::ColorRange_Full);
        QVideoFrame full(other);
        check(
            fill(full) && compare_images(converter.convert(full), qt_frame_to_image(full), mean, largest) && largest == 0,
            "the same size with other colors is another video, that Qt converts at first"
        );
    }
    const std::string copy = folder.filePath("copy.json").toStdString();
    check(VideoFrameConverter::write_known(copy), "what is known is written");
    try{
        const JsonValue json = load_json_file(copy);
        const JsonObject& root = json.to_object_throw(copy);
        bool there = false;
        for (const JsonValue& item : root.get_array_throw("Videos", copy)){
            const JsonObject& video = item.to_object_throw(copy);
            there = there || (
                video.get_string_default("Video") == "NV12 66 x 50" && video.get_integer_default("Width") == 66 &&
                video.get_integer_default("Height") == 50 && video.get_string_default("Conversion") == YUV_CONVERSIONS[7].name
            );
        }
        check(there && root.get_string_default("Qt") == qVersion(), "with the version of Qt, the video and its conversion");
    }catch (...){
        check(false, "the file that was written can be read");
    }

    //  What a frame says of its colors.
    const auto declared = [](int height, QVideoFrameFormat::ColorSpace space, QVideoFrameFormat::ColorRange range) -> std::string{
        QVideoFrameFormat video(QSize(64, height), QVideoFrameFormat::Format_NV12);
        video.setColorSpace(space);
        video.setColorRange(range);
        const YuvConversion* conversion = declared_conversion(QVideoFrame(video));
        return conversion == nullptr ? "" : conversion->name;
    };
    using Format = QVideoFrameFormat;
    check(declared(64, Format::ColorSpace_BT601, Format::ColorRange_Video) == "BT.601 limited, bilinear", "BT.601");
    check(declared(64, Format::ColorSpace_BT709, Format::ColorRange_Video) == "BT.709 limited, bilinear", "BT.709");
    check(declared(64, Format::ColorSpace_BT601, Format::ColorRange_Full) == "BT.601 full, bilinear", "BT.601 in full range");
    check(declared(64, Format::ColorSpace_BT709, Format::ColorRange_Full) == "BT.709 full, bilinear", "BT.709 in full range");
    check(declared(576, Format::ColorSpace_Undefined, Format::ColorRange_Unknown) == "BT.601 limited, bilinear", "a small video that says nothing");
    check(declared(720, Format::ColorSpace_Undefined, Format::ColorRange_Unknown) == "BT.709 limited, bilinear", "a large one that says nothing");
    check(declared(720, Format::ColorSpace_BT2020, Format::ColorRange_Video).empty(), "a color space that is not ours");

    logger.log(
        "Known video colors test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The display of a program's video is made when it is shown, not for a panel
//  that is kept out of sight (VideoDisplayWidget.h): on Windows it draws with
//  the graphics card, and one in the window made the whole window go that way.
class CountedVideoSource : public VideoSource{
public:
    CountedVideoSource(Logger& logger, int& displays)
        : VideoSource(logger, false)
        , m_displays(displays)
    {}
    virtual Resolution current_resolution() const override{ return Resolution(1280, 720); }
    virtual VideoFormat current_format() const override{ return VideoFormat::OTHER; }
    virtual FramesPerSecond current_fps() const override{ return 60; }
    virtual const VideoFormatSet& supported_formats() const override{ return m_formats; }
    virtual VideoSnapshot snapshot_latest_blocking() override{ return VideoSnapshot(); }
    virtual VideoSnapshot snapshot_recent_nonblocking(WallClock) override{ return VideoSnapshot(); }
    virtual QWidget* make_display_QtWidget(QWidget* parent) override{
        m_displays++;
        QWidget* display = new QWidget(parent);
        display->setObjectName("CountedDisplay");
        return display;
    }
private:
    int& m_displays;
    VideoFormatSet m_formats;
};
class CountedVideoDescriptor : public VideoSourceDescriptor{
public:
    CountedVideoDescriptor(int& displays)
        : VideoSourceDescriptor(VideoSourceType::VideoPlayback)
        , m_displays(displays)
    {}
    virtual bool operator==(const VideoSourceDescriptor& x) const override{ return this == &x; }
    virtual std::string display_name() const override{ return "Counted"; }
    virtual JsonValue to_json() const override{ return JsonValue(); }
    virtual std::unique_ptr<VideoSource> make_VideoSource(
        Logger& logger, Resolution, VideoFormat, FramesPerSecond
    ) const override{
        return std::make_unique<CountedVideoSource>(logger, m_displays);
    }
private:
    int& m_displays;
};
int check_video_display(Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Video display test: FAILED: ") + what, COLOR_RED);
        }
    };
    const auto events = []{
        for (int c = 0; c < 5; c++){
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        }
    };

    int displays = 0;
    VideoSourceOption source_option;
    source_option.set_descriptor(std::make_shared<const CountedVideoDescriptor>(displays));
    VideoOverlayOption overlay_option;
    {
        VideoSession session(logger, source_option);
        VideoOverlaySession overlay(logger, overlay_option);
        QWidget window;
        window.setAttribute(Qt::WA_DontShowOnScreen, true);
        window.resize(800, 600);
        QWidget* panel = new QWidget(&window);
        panel->resize(640, 480);
        panel->hide();
        QVBoxLayout* layout = new QVBoxLayout(panel);
        layout->setContentsMargins(0, 0, 0, 0);
        VideoDisplayWidget* display = new VideoDisplayWidget(*panel, *layout, 0, session, overlay);
        layout->addWidget(display);
        const auto shown = [&]() -> QWidget*{
            return display->findChild<QWidget*>("CountedDisplay");
        };

        window.show();
        events();
        check(session.current_source() != nullptr && displays == 0 && !*display, "a panel out of sight has a source and no display");
        session.reset();
        events();
        check(displays == 0 && !*display, "nor after the video is opened again");

        panel->show();
        events();
        check(displays == 1 && *display && shown() != nullptr && shown()->isVisible(), "it is made when the panel is shown");
        check(shown() != nullptr && shown()->size() == display->overlay().size() && shown()->width() == 640, "in the size of the video");
        panel->hide();
        panel->show();
        events();
        check(displays == 1, "once");
        session.reset();
        events();
        check(displays == 2 && shown() != nullptr && shown()->isVisible(), "a video that is opened again gets its own at once");
        panel->hide();
        session.reset();
        events();
        check(displays == 2 && shown() == nullptr, "and none when the panel is out of sight by then");
        panel->show();
        events();
        check(displays == 3 && shown() != nullptr, "until it is shown again");
        session.set_source(std::make_shared<const VideoSourceDescriptor_Null>());
        events();
        check(displays == 3 && shown() == nullptr && !*display, "no video: no display");
    }

    logger.log(
        "Video display test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  A program that is closed while its video is being opened again. The watchdog
//  does that on a thread of its own when no picture comes in, and a capture card
//  is closed and opened on the thread of the interface (the CameraWidgetQt6 files),
//  which is busy closing the program. Until 2 January 2027 the one waited for the
//  other, and the window stood still for good. This card waits 10 seconds at most,
//  and tells when nobody came. Another thread than the watchdog was not waited for
//  at all: the program closed under it.
struct ClosingCard{
    std::atomic<bool> waiting{false};
    std::atomic<bool> nobody_came{false};
    std::atomic<int> opened{0};
    std::atomic<int> closed{0};

    void ask_interface(){
        if (QThread::currentThread() == QCoreApplication::instance()->thread()){
            return;
        }
        //  (On a thread of its own, so that this one can give up.)
        std::shared_ptr<std::promise<void>> came = std::make_shared<std::promise<void>>();
        std::future<void> wait = came->get_future();
        std::thread([came]{
            run_on_main_thread_and_wait([came]{ came->set_value(); });
        }).detach();
        waiting.store(true);
        if (wait.wait_for(std::chrono::seconds(10)) != std::future_status::ready){
            nobody_came.store(true);
        }
    }
};
class ClosingVideoSource : public VideoSource{
public:
    ClosingVideoSource(Logger& logger, ClosingCard& card)
        : VideoSource(logger, true)
        , m_card(card)
    {
        m_card.ask_interface();
        m_card.opened++;
    }
    virtual ~ClosingVideoSource(){
        m_card.ask_interface();
        m_card.closed++;
    }
    virtual Resolution current_resolution() const override{ return Resolution(1280, 720); }
    virtual VideoFormat current_format() const override{ return VideoFormat::OTHER; }
    virtual FramesPerSecond current_fps() const override{ return 60; }
    virtual const VideoFormatSet& supported_formats() const override{ return m_formats; }
    virtual VideoSnapshot snapshot_latest_blocking() override{ return VideoSnapshot(); }
    virtual VideoSnapshot snapshot_recent_nonblocking(WallClock) override{ return VideoSnapshot(); }
    virtual QWidget* make_display_QtWidget(QWidget* parent) override{ return new QWidget(parent); }
private:
    ClosingCard& m_card;
    VideoFormatSet m_formats;
};
class ClosingVideoDescriptor : public VideoSourceDescriptor{
public:
    ClosingVideoDescriptor(ClosingCard& card)
        : VideoSourceDescriptor(VideoSourceType::VideoPlayback)
        , m_card(card)
    {}
    virtual bool operator==(const VideoSourceDescriptor& x) const override{ return this == &x; }
    virtual std::string display_name() const override{ return "Closing"; }
    virtual JsonValue to_json() const override{ return JsonValue(); }
    virtual std::unique_ptr<VideoSource> make_VideoSource(
        Logger& logger, Resolution, VideoFormat, FramesPerSecond
    ) const override{
        return std::make_unique<ClosingVideoSource>(logger, m_card);
    }
private:
    ClosingCard& m_card;
};
int check_video_close(Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Video close test: FAILED: ") + what, COLOR_RED);
        }
    };

    SimpleIntegerOption<uint8_t>& seconds = GlobalSettings::instance().VIDEO_PIPELINE->AUTO_RESET_SECONDS;
    const uint8_t seconds_before = seconds;
    seconds.set(1);

    ClosingCard card;
    {
        VideoSourceOption option;
        option.set_descriptor(std::make_shared<const ClosingVideoDescriptor>(card));
        VideoSession session(logger, option);
        check(card.opened == 1 && !card.waiting, "the video is opened at once");
        //  No picture comes, so the watchdog opens it again after a second.
        //  Nothing here handles events: the interface is busy.
        for (int c = 0; c < 1000 && !card.waiting; c++){
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        check(card.waiting, "without a picture it is opened again");
    }
    check(!card.nobody_came, "closing the program meanwhile does not make the window stand still");
    check(card.opened == 2 && card.closed == 2, "and no video stays open");

    //  Not the watchdog but another thread opens it again.
    seconds.set(0);
    ClosingCard other;
    PoolThread opens;
    {
        VideoSourceOption option;
        option.set_descriptor(std::make_shared<const ClosingVideoDescriptor>(other));
        VideoSession session(logger, option);
        opens = PoolThread([&session]{ session.reset(); });
        for (int c = 0; c < 1000 && !other.waiting; c++){
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        check(other.waiting, "another thread can open it again too");
    }
    const bool waited = other.opened == 2 && other.closed == 2;
    opens.join();
    check(!other.nobody_came, "closing the program meanwhile does not stand still either");
    check(waited, "and the program only closes when that thread is done");

    //  Once it closes, nothing opens the video again.
    ClosingCard last;
    {
        VideoSourceOption option;
        option.set_descriptor(std::make_shared<const ClosingVideoDescriptor>(last));
        VideoSession session(logger, option);
        check(session.try_shutdown(), "a session that nobody uses closes at once");
        session.reset();
        check(last.opened == 1, "and its video is not opened again after that");
    }
    check(last.closed == 1, "it is closed once");

    seconds.set(seconds_before);

    logger.log(
        "Video close test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The frames of the stream history: a frame as a capture card gives it
//  (NV12), through compress_video_frame() and back. The four colors in it
//  and their places must be those of Qt's own conversion, whichever of the
//  two conversions the converter uses.
int check_history_frames(Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("History frames test: FAILED: ") + what, COLOR_RED);
        }
    };

    //  Four quarters: red, green, blue and gray, in BT.601 as the video of a
    //  console has them.
    struct Yuv{
        uchar y;
        uchar u;
        uchar v;
    };
    const Yuv quarters[4] = {{82, 90, 240}, {145, 54, 34}, {41, 240, 110}, {128, 128, 128}};
    constexpr int WIDTH = 64;
    constexpr int HEIGHT = 48;
    QVideoFrame frame(QVideoFrameFormat(QSize(WIDTH, HEIGHT), QVideoFrameFormat::Format_NV12));
    if (!frame.isValid() || !frame.map(QVideoFrame::WriteOnly) || frame.planeCount() < 2){
        logger.log("History frames test: FAILED: no NV12 frame could be made to test with", COLOR_RED);
        return 1;
    }
    for (int row = 0; row < HEIGHT; row++){
        uchar* line = frame.bits(0) + (ptrdiff_t)row * frame.bytesPerLine(0);
        for (int x = 0; x < WIDTH; x++){
            line[x] = quarters[(row >= HEIGHT / 2 ? 2 : 0) + (x >= WIDTH / 2 ? 1 : 0)].y;
        }
    }
    for (int row = 0; row < HEIGHT / 2; row++){
        uchar* line = frame.bits(1) + (ptrdiff_t)row * frame.bytesPerLine(1);
        for (int x = 0; x < WIDTH / 2; x++){
            const Yuv& color = quarters[(row >= HEIGHT / 4 ? 2 : 0) + (x >= WIDTH / 4 ? 1 : 0)];
            line[2 * x] = color.u;
            line[2 * x + 1] = color.v;
        }
    }
    frame.unmap();

    //  What Qt makes of the frame is what the history showed before.
    const QImage qt = frame.toImage();
    check(!qt.isNull() && qt.width() == WIDTH && qt.height() == HEIGHT, "Qt converts the frame");
    if (qt.isNull()){
        return wrong + 1;
    }

    //  The middle of each quarter: the left and right, top and bottom of the
    //  picture, at any size the history is set to.
    const auto close = [](const QColor& a, const QColor& b){
        return std::abs(a.red() - b.red()) <= 24 && std::abs(a.green() - b.green()) <= 24 && std::abs(a.blue() - b.blue()) <= 24;
    };
    VideoFrameConverter converter(logger);
    bool all_close = true;
    bool all_there = true;
    int size_wrong = 0;
    for (int attempt = 0; attempt < 3; attempt++){
        const std::vector<uchar> jpeg = compress_video_frame(converter, frame);
        if (jpeg.empty()){
            all_there = false;
            continue;
        }
        const QImage back = decompress_video_frame(jpeg);
        if (back.isNull()){
            all_there = false;
            continue;
        }
        //  The same shape as the frame, whatever the size.
        if (back.width() * HEIGHT != back.height() * WIDTH){
            size_wrong++;
        }
        for (int quarter = 0; quarter < 4; quarter++){
            const double fx = (quarter % 2 == 0) ? 0.25 : 0.75;
            const double fy = (quarter / 2 == 0) ? 0.25 : 0.75;
            const QColor expected = qt.pixelColor((int)(fx * qt.width()), (int)(fy * qt.height()));
            const QColor got = back.pixelColor((int)(fx * back.width()), (int)(fy * back.height()));
            if (!close(expected, got)){
                all_close = false;
                logger.log(
                    "History frames test: quarter " + std::to_string(quarter) + ": Qt " + expected.name().toStdString() +
                    ", the history " + got.name().toStdString(),
                    COLOR_RED
                );
            }
        }
    }
    check(all_there, "a frame is a JPEG and back");
    check(size_wrong == 0, "the picture keeps the shape of the frame");
    check(all_close, "the colors of the four quarters are Qt's, in the same places (red, green, blue, gray)");

    //  The own conversion (8 pixels at a time with SSE2) against Qt's: one
    //  of the eight is as close as the converter needs to take over, with
    //  the channels in their places (a swap would be ~50 apart).
    {
        const ImageRGB32 qt_image = qt_frame_to_image(frame);
        QVideoFrame mapped = frame;
        double best = 1e9;
        if (qt_image && mapped.map(QVideoFrame::ReadOnly)){
            for (size_t i = 0; i < YUV_CONVERSION_COUNT; i++){
                const ImageRGB32 own = yuv_frame_to_image(mapped, YUV_CONVERSIONS[i]);
                double mean = 0;
                int largest = 0;
                if (compare_images(own, qt_image, mean, largest)){
                    best = std::min(best, mean);
                }
            }
            mapped.unmap();
        }
        logger.log("History frames test: the own conversion is " + std::to_string(best) + " from Qt's on average (the closest of the eight).");
        check(best <= 4.0, "the own conversion of the frame has Qt's colors");
    }

    //  A frame without anything in it is left out, not an error.
    check(compress_video_frame(converter, QVideoFrame()).empty(), "an empty frame gives nothing");

    //  The video of an error report, written as the program writes it, is one
    //  that the test log takes (is_finished_mp4()). Not every computer can
    //  write one: a Windows Server has no Media Foundation.
    {
        const QTemporaryDir folder;
        const QString path = folder.filePath("Video.mp4");
        StreamHistoryTracker tracker(logger, std::chrono::seconds(30), 0, 0, true);
        const WallClock start = current_time();
        for (int c = 0; c < 4; c++){
            tracker.on_frame(std::make_shared<QtVideoFrame>(start + std::chrono::seconds(c), frame));
        }
        //  A thread of the tracker makes the JPEGs first.
        bool saved = false;
        for (int tries = 0; tries < 20 && !saved; tries++){
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            saved = tracker.save(path.toStdString());
        }
        QFile video(path);
        const QByteArray data = saved && video.open(QIODevice::ReadOnly) ? video.readAll() : QByteArray();
        if (data.isEmpty()){
            logger.log("History frames test: no video can be written on this computer, so none was looked at.", COLOR_ORANGE);
        }else{
            check(is_finished_mp4(data), "the video of an error report is seen as finished once it is saved");

            //  A clip of the same frames, in a size for a small file.
            const QString clip_path = folder.filePath("Clip.mp4");
            constexpr uint64_t CLIP_BYTES = 1024 * 1024;
            QFile clip(clip_path);
            const QByteArray clip_data =
                tracker.save_clip(clip_path.toStdString(), CLIP_BYTES) && clip.open(QIODevice::ReadOnly)
                    ? clip.readAll()
                    : QByteArray();
            check(is_finished_mp4(clip_data) && (uint64_t)clip_data.size() <= CLIP_BYTES, "a clip is written within its size");
        }
    }

    logger.log(
        "History frames test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The own conversion of a frame has a second version, for processors with
//  AVX2: six times as fast. Its pictures must be those of the first version to
//  the last bit, for every kind of frame a card gives and at every width (the
//  programs look for exact colors). In the log: how long both take here.
int check_frame_conversion(Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Frame conversion test: FAILED: " + what, COLOR_RED);
        }
    };

    uint32_t state = 20261223;
    const auto noise = [&](const QSize& size, QVideoFrameFormat::PixelFormat format){
        QVideoFrame frame(QVideoFrameFormat(size, format));
        if (!frame.isValid() || !frame.map(QVideoFrame::WriteOnly)){
            return QVideoFrame();
        }
        for (int plane = 0; plane < frame.planeCount(); plane++){
            uchar* bytes = frame.bits(plane);
            for (int c = 0; c < frame.mappedBytes(plane); c++){
                state = state * 1664525u + 1013904223u;
                bytes[c] = (uchar)(state >> 24);
            }
        }
        frame.unmap();
        return frame;
    };
    const auto same = [](const ImageViewRGB32& a, const ImageViewRGB32& b){
        if (!a || !b || a.width() != b.width() || a.height() != b.height()){
            return false;
        }
        for (size_t row = 0; row < a.height(); row++){
            for (size_t c = 0; c < a.width(); c++){
                if (a.pixel(c, row) != b.pixel(c, row)){
                    return false;
                }
            }
        }
        return true;
    };

    struct Kind{
        QVideoFrameFormat::PixelFormat format;
        const char* name;
    };
    for (const Kind& kind : {
        Kind{QVideoFrameFormat::Format_NV12, "NV12"},
        Kind{QVideoFrameFormat::Format_NV21, "NV21"},
        Kind{QVideoFrameFormat::Format_YUV420P, "YUV420P"},
        Kind{QVideoFrameFormat::Format_YV12, "YV12"},
        Kind{QVideoFrameFormat::Format_YUYV, "YUYV"},
        Kind{QVideoFrameFormat::Format_UYVY, "UYVY"},
    }){
        for (int width : {30, 32, 33, 46, 47, 48, 50, 64, 99, 160}){
            for (int height : {2, 4, 10}){
                QVideoFrame frame = noise(QSize(width, height), kind.format);
                if (!frame.isValid() || !frame.map(QVideoFrame::ReadOnly)){
                    check(false, std::string("no ") + kind.name + " frame could be made to test with");
                    continue;
                }
                for (const YuvConversion& conversion : YUV_CONVERSIONS){
                    check(
                        same(yuv_frame_to_image(frame, conversion, true), yuv_frame_to_image(frame, conversion, false)),
                        std::string(kind.name) + " of " + std::to_string(width) + " x " + std::to_string(height) + ", " + conversion.name
                    );
                }
                frame.unmap();
            }
        }
    }

    //  The frame of a 1080p capture card, a few times: the best of each.
    double best[2] = {1e9, 1e9};
    QVideoFrame large = noise(QSize(1920, 1080), QVideoFrameFormat::Format_NV12);
    if (large.isValid() && large.map(QVideoFrame::ReadOnly)){
        const YuvConversion& conversion = YUV_CONVERSIONS[5];       //  BT.709 limited, bilinear
        for (int c = 0; c < 10; c++){
            const bool fast = c % 2 == 0;
            const auto start = std::chrono::steady_clock::now();
            const ImageRGB32 picture = yuv_frame_to_image(large, conversion, fast);
            const double msec = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            best[fast ? 0 : 1] = std::min(best[fast ? 0 : 1], msec);
        }
        large.unmap();
    }

    logger.log(
        "Frame conversion test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed. " +
        "A frame of 1920 x 1080: " + std::to_string(best[0]) + " ms, without AVX2 " + std::to_string(best[1]) + " ms.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The periodic runner (Common/Cpp/Concurrency/PeriodicRunner.h): a runnable
//  that is removed before it has run once. Its place in the schedule was found
//  by the time of its entry, which was not the time the place was made for, so
//  the place stayed behind and the runner's thread ran what was not there any
//  more: a crash in the first moments of a program that starts and stops at
//  once (the program stops its serial port poller on every way out, also when
//  it was made a moment before). This was a fault of Pokemon Automation's code.
struct CountingRunnable : public PeriodicRunner::Runnable{
    std::atomic<int> count{0};
    virtual void run() noexcept override{
        count++;
    }
};
int check_periodic_runner(Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Periodic runner test: FAILED: ") + what, COLOR_RED);
        }
    };

    {
        PeriodicRunner runner;
        CountingRunnable removed;
        CountingRunnable kept;
        CountingRunnable twin;
        runner.add_runnable(removed, std::chrono::seconds(1));
        runner.remove_runnable(removed);
        runner.add_runnable(kept, std::chrono::milliseconds(50));
        //  Several in one moment: the removal takes its own place, not all of the
        //  places with the same time.
        runner.add_runnable(twin, std::chrono::milliseconds(50));
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        check(kept.count >= 3, "a runnable that stays is run again and again, after another was removed");
        check(twin.count >= 3, "and another that was added in the same moment");
        runner.remove_runnable(twin);
        const int before = kept.count;
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        check(kept.count > before, "one is removed and the other goes on");
        const int twin_count = twin.count;
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        check(twin.count == twin_count, "the one that was removed is not run any more");
        runner.remove_runnable(kept);
        runner.stop();
    }

    //  "Run now" brings a runnable that waits for its turn forward. It looked
    //  for "busy" the wrong way round, so it only did so while the runnable ran:
    //  the serial port poller, which waits 30 s on Windows between two looks,
    //  needs it when a device comes or goes.
    {
        PeriodicRunner runner;
        CountingRunnable slow;
        runner.add_runnable(slow, std::chrono::seconds(60));
        //  Its first turn is one period after it was added (upstream #2085).
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        const int first = slow.count;
        runner.trigger_run_now(slow);
        for (int c = 0; c < 100 && slow.count == first; c++){
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        check(first == 0 && slow.count == 1, "\"run now\" runs a runnable that waits for its turn at once, once");
        runner.remove_runnable(slow);
        runner.stop();
    }

    //  A runner that is stopped at any moment ends: the thread looked at the stop without the lock, and a stop that came between that look and its
    //  wait (nothing scheduled) was lost (it waited for ever; a test of the interface did not end and was killed by the CI).
    {
        int ended = 0;
        for (int round = 0; round < 300; round++){
            PeriodicRunner runner;
            CountingRunnable one;
            runner.add_runnable(one, std::chrono::milliseconds(1));
            std::this_thread::sleep_for(std::chrono::microseconds(100 * (round % 20)));
            runner.remove_runnable(one);
            runner.stop();
            ended++;
        }
        check(ended == 300, "a runner that is stopped at any moment ends");
    }

    logger.log(
        "Periodic runner test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The rotation of the log (Common/Cpp/Logging/FileLogger.h) while a program
//  that was started with the log open still runs. On Windows it had the open
//  file too, and the rename failed until it ended: after an update from the
//  window of an installation, for as long as the new main window was open (23
//  December 2026).
int check_log_rotation(Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Log rotation test: FAILED: " + what, COLOR_RED);
        }
    };

    const int LINES = 500;
    QTemporaryDir folder;
    const QDir dir(folder.path());
    QProcess child;
    child.setStandardOutputFile(QProcess::nullDevice());
    {
        FileLoggerConfig config;
        config.file_path = dir.filePath("rotation.log").toStdString();
        config.max_file_size_bytes = 2000;
        FileLogger file_logger(GlobalThreadPools::unlimited_normal(), config);
#ifdef _WIN32
        //  How it was: a file that the child does get.
        const std::wstring before = dir.filePath("before.txt").toStdWString();
        FILE* inherited = _wfopen(before.c_str(), L"wb");
        child.start("ping", {"-n", "60", "127.0.0.1"});
#else
        child.start("sleep", {"60"});
#endif
        check(child.waitForStarted(30000), "a program that runs for a while starts");
#ifdef _WIN32
        if (inherited != nullptr){
            fclose(inherited);
        }
        logger.log(
            std::string("Log rotation test: a file that the other program inherited ") +
            (QFile::rename(dir.filePath("before.txt"), dir.filePath("after.txt")) ? "can" : "cannot") +
            " be renamed while that runs."
        );
#endif
        for (int line = 0; line < LINES; line++){
            file_logger.log("line " + std::to_string(line));
        }
    }
    check(child.state() == QProcess::Running, "it still runs after the rotation");
    int lines = 0;
    const QStringList files = dir.entryList({"rotation*.log"}, QDir::Files);
    for (const QString& name : files){
        QFile file(dir.filePath(name));
        if (file.open(QIODevice::ReadOnly)){
            lines += (int)file.readAll().count('\n');
        }
    }
    check(files.size() > 1, "the log is renamed while another program runs");
    check(lines == LINES, "no line is lost (" + std::to_string(lines) + " of " + std::to_string(LINES) + ")");
    child.kill();
    child.waitForFinished(10000);

    logger.log(
        "Log rotation test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The memory that the AI models share (AIPlaysAll_ModelMemory.h): a block comes
//  back for the next one of about its size, nobody gets a block that another
//  still has, and what is not used any more goes back to the system.
int check_model_memory(Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Model memory test: FAILED: ") + what, COLOR_RED);
        }
    };
    constexpr size_t MB = 1024 * 1024;

    ModelMemory memory;
    bool aligned = true;
    for (size_t bytes : {(size_t)1, (size_t)64, (size_t)65535, (size_t)65536, (size_t)100001, 3 * MB + 7}){
        char* block = static_cast<char*>(memory.take(bytes));
        aligned = aligned && block != nullptr && (uintptr_t)block % 64 == 0;
        if (block != nullptr){
            block[0] = 1;
            block[bytes - 1] = 1;
        }
        memory.give_back(block);
    }
    check(aligned, "every block starts at a multiple of 64");
    check(memory.stats().in_use == 0 && memory.stats().kept > 3 * MB, "the large blocks are kept when they come back");
    memory.trim();
    check(memory.stats().kept == 0, "and go back to the system when they are not used");

    const uint64_t made = memory.stats().made;
    void* first = memory.take(MB);
    memory.give_back(first);
    void* again = memory.take(MB - 100000);
    check(again == first && memory.stats().made == made + 1 && memory.stats().used_again == 1, "a block is there for the next one of about its size");
    void* second = memory.take(MB);
    check(second != nullptr && second != again && memory.stats().made == made + 2, "a block that is in use is not given twice");
    memory.give_back(again);
    void* small = memory.take(100000);
    check(small != first, "a small one does not get a block that is far too large");
    memory.trim();
    check(memory.stats().kept == 0 && memory.stats().in_use > MB, "what is in use stays");
    memory.trim(std::chrono::hours(1));
    memory.give_back(small);
    memory.give_back(second);
    memory.give_back(nullptr);
    check(memory.stats().in_use == 0, "everything came back");
    memory.trim(std::chrono::hours(1));
    check(memory.stats().kept > MB, "a block that was used a moment ago stays for the next one");

    //  Four models at once: each finds in its blocks what it wrote there.
    std::atomic<int> spoiled{0};
    std::vector<std::thread> threads;
    for (int id = 0; id < 4; id++){
        threads.emplace_back([&memory, &spoiled, id]{
            uint32_t state = (uint32_t)id + 1;
            std::vector<std::pair<uint32_t*, size_t>> mine;
            for (int c = 0; c < 3000; c++){
                state = state * 1664525u + 1013904223u;
                if (mine.size() < 8 && (state >> 24) % 3 != 0){
                    const size_t words = 1000 + (state >> 8) % 60000;
                    uint32_t* block = static_cast<uint32_t*>(memory.take(words * sizeof(uint32_t)));
                    if (block == nullptr){
                        spoiled++;
                        continue;
                    }
                    block[0] = block[words / 2] = block[words - 1] = state;
                    mine.emplace_back(block, words);
                }else if (!mine.empty()){
                    const auto [block, words] = mine.back();
                    mine.pop_back();
                    if (block[0] != block[words - 1] || block[words / 2] != block[0]){
                        spoiled++;
                    }
                    memory.give_back(block);
                }
            }
            for (const auto& [block, words] : mine){
                if (block[0] != block[words - 1] || block[words / 2] != block[0]){
                    spoiled++;
                }
                memory.give_back(block);
            }
        });
    }
    for (std::thread& thread : threads){
        thread.join();
    }
    check(spoiled == 0 && memory.stats().in_use == 0, "four at once do not get each other's blocks");

    logger.log(
        "Model memory test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The program's name, and the settings that a computer has from Pokemon
//  Automation's SerialPrograms: the first start of AIPlaysAll takes them over. A folder with a letter outside ASCII in its name, as a
//  user's folder can have.
int check_old_settings(Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Old settings test: FAILED: ") + what, COLOR_RED);
        }
    };

    check(PROGRAM_NAME == "AIPlaysAll", "the program is called AIPlaysAll");
#ifdef _WIN32
    //  The file of the program is named after it, and so are its settings.
    check(
        Filesystem::application_binary_name().replace_extension().string() == "AIPlaysAll",
        "the program's file is AIPlaysAll.exe"
    );
    const std::string settings_path = PROGRAM_SETTING_JSON_PATH();
    const std::string wanted_end = "AIPlaysAll-Settings.json";
    check(
        settings_path.size() >= wanted_end.size() &&
        settings_path.compare(settings_path.size() - wanted_end.size(), wanted_end.size(), wanted_end) == 0,
        "its settings file is AIPlaysAll-Settings.json"
    );
#endif

    QTemporaryDir temp;
    if (!temp.isValid()){
        logger.log("Old settings test: FAILED: no temporary folder to test in", COLOR_RED);
        return wrong + 1;
    }
    const QString folder = temp.path() + "/Dénnis folder/";
    QDir().mkpath(folder);
    const std::string folder_utf8 = folder.toStdString();
    const std::string new_name = "AIPlaysAll-Settings.json";
    const QString older_file = folder + AIPlaysAll::OLD_SETTINGS_FILE_NAMES[0];
    const QString new_file = folder + QString::fromStdString(new_name);
    const auto write = [](const QString& path, const char* text){
        QFile file(path);
        if (file.open(QIODevice::WriteOnly)){
            file.write(text);
        }
    };
    const auto read = [](const QString& path){
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("(not there)");
    };

    //  A computer that never had settings.
    std::string taken_from = "(none)";
    check(!AIPlaysAll::take_over_old_settings(folder_utf8, new_name, &taken_from), "nothing to take over: nothing happens");
    check(!QFile::exists(new_file), "and no file is made");
    check(taken_from == "(none)", "and no file is named");

    //  The file of SerialPrograms: copied, and left where it is.
    write(older_file, "{\"20-GlobalSettings\": {\"a\": 0}}");
    check(AIPlaysAll::take_over_old_settings(folder_utf8, new_name, &taken_from), "the file of SerialPrograms is taken over");
    check(taken_from == "SerialPrograms-Settings.json", "and named");
    check(read(new_file) == QByteArray("{\"20-GlobalSettings\": {\"a\": 0}}"), "the new file has what the old one had");
    check(read(older_file) == QByteArray("{\"20-GlobalSettings\": {\"a\": 0}}"), "the old file is still there, unchanged");

    //  Both: the new one is the settings now, and is never overwritten.
    write(new_file, "{\"20-GlobalSettings\": {\"a\": 2}}");
    check(!AIPlaysAll::take_over_old_settings(folder_utf8, new_name), "with both files, nothing is taken over");
    check(read(new_file) == QByteArray("{\"20-GlobalSettings\": {\"a\": 2}}"), "the new settings are not overwritten");

    //  SerialPrograms itself has nothing to take over.
    QFile::remove(new_file);
    check(!AIPlaysAll::take_over_old_settings(folder_utf8, AIPlaysAll::OLD_SETTINGS_FILE_NAMES[0]), "SerialPrograms takes nothing from itself");
    check(!AIPlaysAll::take_over_old_settings(folder_utf8, ""), "no name takes nothing");
    check(!QFile::exists(new_file), "and no file is made");

    //  The names that programs had before: the program of the last time, the
    //  runs and the counts of an older build go on under the name of now.
    using AIPlaysAll::program_name_now;
    check(program_name_now("AutoStory") == "Auto Story", "FireRed's AutoStory is Auto Story");
    check(program_name_now("AutoStory (Emerald)") == "Auto Story", "and so is Emerald's");
    check(program_name_now("Pokemon FRLG: AutoStory") == "Pokemon FRLG: Auto Story", "also behind the name of its game");
    check(program_name_now("Auto Story") == "Auto Story" && program_name_now("Egg Fetcher") == "Egg Fetcher", "other names stay as they are");
    check(program_name_now("PokemonFRLG:AutoStory") == "PokemonFRLG:AutoStory", "the name that its options are saved under stays as it is");
    check(AIPlaysAll::list_name_now("Nintendo 3DS") == ThreeDS::LIST_NAME && AIPlaysAll::list_name_now("Dreamcast games") == "Dreamcast games", "the list of the 3DS is that of the 2DS and the 3DS");
    check(program_name_now("Nintendo 3DS: AI Plays") == std::string(ThreeDS::LIST_NAME) + ": AI Plays", "also in front of the name of a program");

    logger.log(
        "Old settings test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  "Check for updates" in the About window: reading the list of releases, the
//  verdict for a build, the request (and that nothing is asked before the
//  button is pressed), and the window with its button. Returns how many
//  checks failed.
int check_updates(Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool ok, const char* what){
        checks++;
        if (!ok){
            wrong++;
            logger.log(std::string("Update test: FAILED: ") + what, COLOR_RED);
        }
    };

    //  Where the releases are.
    const ReleaseLocation location = release_location(PROJECT_URL);
    check(
        location.api_url == "https://api.github.com/repos/MajorLOL/AIPlaysAll/releases?per_page=100" &&
        location.latest_url == "https://api.github.com/repos/MajorLOL/AIPlaysAll/releases/latest" &&
        location.page_url == "https://github.com/MajorLOL/AIPlaysAll/releases" &&
        location.tag_page_url == "https://github.com/MajorLOL/AIPlaysAll/releases/tag/",
        "the addresses of the releases"
    );
    check(!release_location("https://example.com/MajorLOL/AIPlaysAll/tree/x").valid(), "not another site's address");
    check(!release_location("https://github.com/../AIPlaysAll/tree/x").valid(), "no \"..\" for an owner");
    check(!release_location("https://github.com/a b/c/tree/x").valid(), "no space in a name");
    check(!release_location("https://github.com/MajorLOL").valid(), "an address without a repository");
    check(!release_location(QString()).valid(), "no address");

    //  The numbers.
    const auto V = [](int last){
        return version_number(QString("0.1.0.%1").arg(last));
    };
    check(V(88) > 0 && build_of_tag("v0.1.0.88") == V(88), "the version in a name of a build");
    check(build_of_tag("v0.1.0.") == 0 && build_of_tag("v0.1.0") == 0, "a name without a last number");
    check(build_of_tag("v0.1.0.8x") == 0 && build_of_tag("v0.1.0.8.1") == 0, "a name with something after the number");
    check(build_of_tag("v0.0.0.0") == 0 && version_number("0.0.0.0") == 0, "version 0.0.0.0 is none");
    check(build_of_tag("v0.1.0.12345") == 0 && build_of_tag("v10.1.0.1") == 0, "a number that is too long");
    check(build_of_tag("0.1.0.88") == 0 && build_of_tag("pocketpilot-build-88") == 0, "a name without the v, or of the old numbering");
    check(build_of_tag("v1.2.3") == 0, "a release that is not a build");
    check(
        V(9) < V(10) && V(9999) < version_number("0.1.1.0") && version_number("0.1.99.9999") < version_number("0.2.0.0") &&
        version_number("0.9.9.9") < version_number("1.0.0.0") && version_number("9.99.99.9999") > 0 &&
        //  A new version of MILESTONES.md starts its builds again at 1: still after the last of the one before.
        version_number("0.2.0.173") < version_number("0.3.0.1") && version_number("0.9.0.9999") < version_number("1.0.0.1") &&
        //  Day builds (MILESTONES.md, 12 December 2026): <version>.<day>.<N>, after the old 0.3.0.N and a day after every build of the day before.
        version_number("0.3.0.103") < version_number("0.3.8.1") && version_number("0.3.8.40") < version_number("0.3.9.1") &&
        version_number("0.3.99.9999") < version_number("0.4.1.1"),
        "versions are in their order, 9 before 10"
    );
    check(
        version_text(V(88)) == "0.1.0.88" && version_text(version_number("1.20.3.4567")) == "1.20.3.4567" &&
        version_text(V(0)) == "0.1.0.0" && version_text(0) == "0",
        "a version as text, and back"
    );
    check(
        build_of_this_program("0.1.0.88") == V(88) && build_of_this_program(" 0.1.0.12 ") == V(12),
        "the version of this program"
    );
    check(
        build_of_this_program("local") == 0 && build_of_this_program(QString()) == 0 &&
        build_of_this_program("104") == 0 && build_of_this_program("pr7") == 0,
        "a local build, a test build or an old number has no version"
    );

    //  The newest build: by number (9 is before 88), no draft, no other release.
    {
        LatestBuild latest;
        QString error;
        check(newest_build(RELEASES_JSON, latest, error, UpdateChannel::DEV), "the list of releases was read");
        check(latest.build == V(88) && latest.date == "2026-11-25", "the newest build is 0.1.0.88, from the 25th");
        check(newest_build("[]", latest, error, UpdateChannel::DEV) && latest.build == 0, "an empty list has no build");
        check(newest_build("[{\"tag_name\":\"v1\"},5,\"x\",null]", latest, error, UpdateChannel::DEV) && latest.build == 0, "odd entries are passed over");
        error.clear();
        check(!newest_build("not json", latest, error, UpdateChannel::DEV) && !error.isEmpty(), "text that is not JSON");
        error.clear();
        check(!newest_build("{\"message\":\"Not Found\"}", latest, error, UpdateChannel::DEV) && !error.isEmpty(), "an object is not a list");
    }

    //  The channels: a beta is a release that is not a pre-release; every
    //  build counts in the dev channel.
    {
        LatestBuild latest;
        QString error;
        check(newest_build(CHANNELS_JSON, latest, error, UpdateChannel::DEV) && latest.build == V(88), "the dev channel takes every build");
        check(
            newest_build(CHANNELS_JSON, latest, error, UpdateChannel::BETA) && latest.build == V(50) && latest.date == "2026-11-20",
            "the beta channel takes the newest beta"
        );
        const char ONLY_DEV[] = "[{\"tag_name\":\"v0.1.0.9\",\"draft\":false,\"prerelease\":true,\"published_at\":\"2026-10-01T08:00:00Z\"}]";
        check(newest_build(ONLY_DEV, latest, error, UpdateChannel::BETA) && latest.build == 0, "no beta among pre-releases");
        check(newest_build(RELEASES_JSON, latest, error, UpdateChannel::BETA) && latest.build == V(88), "a beta is found among pre-releases");
        UpdateResult result = update_result(releases_answer(200, CHANNELS_JSON), location, V(40), UpdateChannel::BETA);
        check(
            result.state == UpdateState::NEWER_AVAILABLE && result.latest.build == V(50) && result.channel == UpdateChannel::BETA &&
            result.page_url.endsWith("/v0.1.0.50") && result.package_url.contains("/v0.1.0.50/"),
            "beta 40 is told that beta 50 is out, not build 88"
        );
        check(
            result.news.size() == 2 && result.news[0].build == V(50) && result.news[1].build == V(45),
            "what is new up to the beta: builds 50 and 45, not 88"
        );
        check(result.news.size() == 2 && result.news[0].items == QStringList{"Fifty"}, "the section Beta is not what is new");
        result = update_result(releases_answer(200, CHANNELS_JSON), location, V(60), UpdateChannel::BETA);
        check(result.state == UpdateState::NEWER_THAN_PUBLISHED && result.latest.build == V(50), "build 60 is newer than the newest beta");
        result = update_result(releases_answer(200, ONLY_DEV), location, V(5), UpdateChannel::BETA);
        check(result.state == UpdateState::NO_BUILDS && result.channel == UpdateChannel::BETA, "no beta yet: nothing to offer");
        result = update_result(releases_answer(200, CHANNELS_JSON), location, V(40), UpdateChannel::DEV);
        check(
            result.state == UpdateState::NEWER_AVAILABLE && result.latest.build == V(88) && result.news.size() == 3,
            "the dev channel: build 88, and what is new in 88, 50 and 45"
        );
        //  The stable channel: GitHub's "latest", one release and not a list.
        //  Marked stable, or the newest beta while no beta was marked so.
        check(
            newest_build(LATEST_JSON, latest, error, UpdateChannel::STABLE) && latest.build == V(40) && latest.stable,
            "one release, marked stable"
        );
        check(
            newest_build(CHANNELS_JSON, latest, error, UpdateChannel::STABLE) && latest.build == V(50) && !latest.stable,
            "a list in the stable channel: the newest beta, not marked stable"
        );
        check(
            newest_build(CHANNELS_JSON, latest, error, UpdateChannel::BETA) && !latest.stable &&
            newest_build(RELEASES_JSON, latest, error, UpdateChannel::DEV) && !latest.stable,
            "no beta or dev build counts as stable"
        );
        result = update_result(releases_answer(200, LATEST_JSON), location, V(30), UpdateChannel::STABLE);
        check(
            result.state == UpdateState::NEWER_AVAILABLE && result.latest.build == V(40) && result.channel == UpdateChannel::STABLE &&
            result.package_url.contains("/v0.1.0.40/") && result.news.size() == 1 && result.news[0].items == QStringList{"Forty"},
            "stable 30 is told that stable 40 is out, with what is new in it"
        );
        result = update_result(releases_answer(200, LATEST_JSON), location, V(40), UpdateChannel::STABLE);
        check(
            result.state == UpdateState::UP_TO_DATE && update_text(result, "#123456").contains("stable"),
            "stable 40 is up to date, and is told it is the stable build"
        );
        result = update_result(releases_answer(200, CHANNELS_JSON), location, V(50), UpdateChannel::STABLE);
        check(
            result.state == UpdateState::UP_TO_DATE && update_text(result, "#123456").contains("no stable build yet"),
            "beta 50 with no stable build yet: up to date, and told there is none"
        );
        result = update_result(releases_answer(200, LATEST_JSON), location, V(45), UpdateChannel::STABLE);
        check(result.state == UpdateState::NEWER_THAN_PUBLISHED && result.latest.build == V(40), "build 45 is newer than the stable build");
        result = update_result(releases_answer(404, "{\"message\":\"Not Found\"}"), location, V(5), UpdateChannel::STABLE);
        check(result.state == UpdateState::NO_BUILDS && result.channel == UpdateChannel::STABLE, "no release at all: nothing to offer, no error");
        check(
            is_stable_release(QJsonDocument::fromJson("{\"name\":\"AIPlaysAll - V 0.1.0.40 (stable)\"}").object()) &&
            is_stable_release(QJsonDocument::fromJson("{\"body\":\"text\\r\\n## Stable\\r\\n\\r\\nMarked.\"}").object()) &&
            !is_stable_release(QJsonDocument::fromJson("{\"name\":\"AIPlaysAll - V 0.1.0.40 (beta)\",\"body\":\"## Beta\\n\\nStable as a rock.\\n\"}").object()),
            "a stable build is marked in its title or by a heading Stable in its text"
        );
        check(
            channel_of_name("dev") == UpdateChannel::DEV && channel_of_name(" Dev ") == UpdateChannel::DEV &&
            channel_of_name("stable") == UpdateChannel::STABLE && channel_of_name("Stable ") == UpdateChannel::STABLE &&
            channel_of_name("beta") == UpdateChannel::BETA && channel_of_name(QString()) == UpdateChannel::BETA &&
            channel_of_name("x") == UpdateChannel::BETA,
            "the names of the channels: stable, dev, or else beta"
        );
        check(
            QString(channel_name(UpdateChannel::STABLE)) == "stable" && QString(channel_name(UpdateChannel::DEV)) == "dev" &&
            QString(channel_name(UpdateChannel::BETA)) == "beta",
            "and the name of each channel"
        );
    }

    //  The verdict.
    {
        const auto verdict = [&](int status, const QByteArray& body, int current){
            return update_result(releases_answer(status, body), location, current, UpdateChannel::DEV);
        };
        UpdateResult result = verdict(200, RELEASES_JSON, V(80));
        check(result.state == UpdateState::NEWER_AVAILABLE && result.latest.build == V(88), "build 80 is told that 88 is out");
        check(
            result.page_url == "https://github.com/MajorLOL/AIPlaysAll/releases/tag/v0.1.0.88",
            "the page is made from the number, not taken from the answer"
        );
        const QString text = update_text(result, "#123456");
        check(
            text.contains("href=\"" + result.page_url + "\"") && !text.contains("evil.example") &&
            text.contains("0.1.0.88") && text.contains("0.1.0.80") && text.contains("2026-11-25"),
            "the text of a newer build: both numbers, the date and the link"
        );
        check(verdict(200, RELEASES_JSON, V(88)).state == UpdateState::UP_TO_DATE, "build 88 is up to date");
        check(!update_text(verdict(200, RELEASES_JSON, V(88)), "#123456").contains("href"), "no link when it is up to date");
        check(verdict(200, RELEASES_JSON, V(90)).state == UpdateState::NEWER_THAN_PUBLISHED, "build 90 is newer than what is published");
        result = verdict(200, RELEASES_JSON, 0);
        check(result.state == UpdateState::LOCAL_BUILD && result.latest.build == V(88), "a local build is told the newest one, with no verdict");
        result = verdict(200, "[]", V(80));
        check(result.state == UpdateState::NO_BUILDS && result.page_url == location.page_url, "no builds are published");
        for (int status : {403, 404, 429, 500, 301}){
            result = verdict(status, "{}", V(80));
            check(result.state == UpdateState::FAILED && !result.error.isEmpty(), "a status that is not an answer");
        }
        check(verdict(200, "not json", V(80)).state == UpdateState::FAILED, "an answer that cannot be read");
        Assistant::HttpResponse broken;
        broken.error = "Host not found <b>";
        result = update_result(broken, location, V(80), UpdateChannel::DEV);
        const QString failed_text = update_text(result, "#123456");
        check(
            result.state == UpdateState::FAILED && failed_text.contains("Host not found") &&
            !failed_text.contains("<b>") && !failed_text.contains("href"),
            "no connection: the reason, in plain text"
        );
    }

    //  The request, and what happens to it.
    {
        ScriptedTransport transport;
        transport.answer = releases_answer(200, RELEASES_JSON);
        UpdateCheck update(transport, PROJECT_URL, "0.1.0.80", UpdateChannel::DEV);
        check(transport.requests.empty() && !update.running(), "nothing is asked before start");
        int done_calls = 0;
        UpdateResult got;
        update.start([&](const UpdateResult& result){
            done_calls++;
            got = result;
        });
        check(update.running() && done_calls == 0 && transport.requests.size() == 1, "start sends one request and answers later");
        update.start([&](const UpdateResult&){
            done_calls += 100;
        });
        check(transport.requests.size() == 1, "a second start while one runs sends nothing");
        let_run(50);
        check(done_calls == 1 && !update.running() && got.state == UpdateState::NEWER_AVAILABLE, "the answer comes once");
        if (!transport.requests.empty()){
            const Assistant::HttpRequest& request = transport.requests[0];
            bool agent = false;
            bool accept = false;
            bool secret = false;
            for (const Assistant::HttpHeader& header : request.headers){
                const QByteArray name = header.name.toLower();
                agent = agent || name == "user-agent";
                accept = accept || (name == "accept" && header.value.contains("github"));
                secret = secret || name == "authorization" || name == "x-api-key" || name == "cookie";
            }
            check(
                request.method == "GET" && request.url == QUrl(location.api_url) && request.body.isEmpty() && agent && accept,
                "a plain GET of the list, with a user agent"
            );
            check(!secret, "the request carries no key, token or cookie");
        }
        //  Again after the answer.
        update.start([&](const UpdateResult&){
            done_calls++;
        });
        let_run(50);
        check(done_calls == 2 && transport.requests.size() == 2, "a check can be made again");
        //  The stable channel asks for GitHub's "latest" release instead of the list.
        update.set_channel(UpdateChannel::STABLE);
        transport.answer = releases_answer(200, LATEST_JSON);
        update.start([&](const UpdateResult& result){
            done_calls++;
            got = result;
        });
        let_run(50);
        check(
            done_calls == 3 && transport.requests.size() == 3 && transport.requests[2].url == QUrl(location.latest_url) &&
            got.state == UpdateState::NEWER_THAN_PUBLISHED && got.latest.build == V(40) && got.channel == UpdateChannel::STABLE,
            "the stable channel asks for the latest release, and compares with it"
        );
    }
    {
        //  The betas when more than a hundred dev builds came after the
        //  newest one: it is asked for by itself.
        const char DEV_BUILDS[] =
            "[{\"tag_name\":\"v0.1.0.90\",\"draft\":false,\"prerelease\":true,\"published_at\":\"2026-11-30T08:00:00Z\"},"
            "{\"tag_name\":\"v0.1.0.89\",\"draft\":false,\"prerelease\":true,\"published_at\":\"2026-11-29T08:00:00Z\"}]";
        const char NEWEST_BETA[] =
            "{\"tag_name\":\"v0.1.0.50\",\"draft\":false,\"prerelease\":false,\"published_at\":\"2026-11-20T08:00:00Z\","
            "\"body\":\"## What's new\\n\\n* Fifty\\n\"}";
        const auto look = [&](
            const QByteArray& list, const Assistant::HttpResponse& newest, UpdateChannel channel, size_t requests, const char* what
        ){
            ScriptedTransport transport;
            transport.answer = releases_answer(200, list);
            transport.answers_by_end = {{"/releases/latest", newest}};
            UpdateCheck update(transport, PROJECT_URL, "0.1.0.40", channel);
            UpdateResult got;
            int done_calls = 0;
            update.start([&](const UpdateResult& result){
                done_calls++;
                got = result;
            });
            let_run(50);
            check(done_calls == 1 && !update.running() && transport.requests.size() == requests, what);
            return got;
        };
        UpdateResult got = look(DEV_BUILDS, releases_answer(200, NEWEST_BETA), UpdateChannel::BETA, 2, "no beta in the list: two requests, one answer");
        check(
            got.state == UpdateState::NEWER_AVAILABLE && got.latest.build == V(50) && got.latest.date == "2026-11-20" &&
            got.news.size() == 1 && got.news[0].items == QStringList{"Fifty"},
            "beta 50 is found behind the dev builds of the list"
        );
        got = look(DEV_BUILDS, releases_answer(404, "{}"), UpdateChannel::BETA, 2, "no beta at all: two requests, one answer");
        check(got.state == UpdateState::NO_BUILDS && got.channel == UpdateChannel::BETA, "no beta at all: nothing to offer, and no error");
        got = look(DEV_BUILDS, releases_answer(500, "{}"), UpdateChannel::BETA, 2, "no answer about the beta: two requests, one answer");
        check(got.state == UpdateState::FAILED && !got.error.isEmpty(), "no answer about the beta is said, not \"no beta\"");
        got = look(DEV_BUILDS, releases_answer(200, "[]"), UpdateChannel::BETA, 2, "an odd answer about the beta: two requests, one answer");
        check(got.state == UpdateState::NO_BUILDS, "an odd answer about the beta changes nothing");
        got = look(CHANNELS_JSON, releases_answer(500, "{}"), UpdateChannel::BETA, 1, "a beta in the list: one request");
        check(got.state == UpdateState::NEWER_AVAILABLE && got.latest.build == V(50), "the beta of the list");
        got = look(CHANNELS_JSON, releases_answer(500, "{}"), UpdateChannel::DEV, 1, "a build in the list for the dev channel: one request");
        check(got.state == UpdateState::NEWER_AVAILABLE && got.latest.build == V(88), "the dev build of the list");
        //  Builds without this system's package: all the dev builds on macOS.
        const char OTHER_SYSTEMS[] =
            "[{\"tag_name\":\"v0.1.0.90\",\"draft\":false,\"prerelease\":true,\"assets\":[{\"name\":\"of-another-system.zip\"}]},"
            "{\"tag_name\":\"v0.1.0.89\",\"draft\":false,\"prerelease\":true,\"assets\":[]}]";
        got = look(OTHER_SYSTEMS, releases_answer(200, NEWEST_BETA), UpdateChannel::DEV, 2, "no build for this system in the list: two requests, one answer");
        check(got.state == UpdateState::NEWER_AVAILABLE && got.latest.build == V(50), "the dev channel gets the beta then");
        got = look("[]", releases_answer(404, "{}"), UpdateChannel::DEV, 2, "no build at all: two requests, one answer");
        check(got.state == UpdateState::NO_BUILDS && got.channel == UpdateChannel::DEV, "no build at all: nothing to offer, and no error");
    }
    {
        //  The page with the settings: asks at once, in any installation, and
        //  not again within a minute.
        ScriptedTransport transport;
        const char NEWEST[] =
            "{\"tag_name\":\"v0.1.0.88\",\"draft\":false,\"prerelease\":false,\"published_at\":\"2026-11-30T08:00:00Z\","
            "\"body\":\"## What's new\\n\\n* Eighty-eight\\n\"}";
        const auto answers = [&](int status){
            transport.answer = releases_answer(status, RELEASES_JSON);
            transport.answers_by_end = {{"/releases/latest", releases_answer(status, NEWEST)}};
        };
        QWidget window;
        const auto ask = [&](const char* build, bool pressed) -> size_t{
            const size_t before = transport.requests.size();
            look_for_update(&window, PROJECT_URL, build, pressed, &transport);
            const bool looking = update_look().state == UpdateLook::State::LOOKING || !update_look().build.isEmpty();
            const size_t sent = transport.requests.size() - before;
            check(sent == 0 || looking, "it says that it looks");
            look_for_update(&window, PROJECT_URL, build, true, &transport);
            check(transport.requests.size() == before + sent || sent == 0, "one check at a time");
            let_run(50);
            return sent;
        };
        answers(500);
        check(ask("0.1.0.88", false) == 1 && update_look().state == UpdateLook::State::FAILED, "no answer: it does not say that this is the newest one");
        answers(200);
        check(ask("0.1.0.88", false) == 1 && update_look().state == UpdateLook::State::NEWEST, "after no answer it asks again, and this is the newest one");
        const size_t before = transport.requests.size();
        look_for_update(&window, PROJECT_URL, "0.1.0.88", false, &transport);
        check(transport.requests.size() == before, "not again within a minute");
        check(ask("0.1.0.80", true) == 1, "the button asks at any time");
        check(
            update_look().state == UpdateLook::State::NEWER && update_look().build == "0.1.0.88" && !update_look().skipped && newer_build() == "0.1.0.88",
            "a newer build is told, and is in the top bar"
        );
        check(newer_build_tip().contains("0.1.0.88"), "with what is new in it");
        answers(500);
        check(ask("0.1.0.80", true) == 1 && update_look().state == UpdateLook::State::NEWER, "without an answer the newer build stays");
        answers(200);
        check(ask("0.1.0.88", true) == 1 && update_look().state == UpdateLook::State::NEWEST && newer_build().isEmpty(), "and it goes when there is none");
        look_for_update(&window, PROJECT_URL, "a build without a number", true, &transport);
        check(update_look().state == UpdateLook::State::OWN_BUILD, "a build without a number is not compared");
    }
    {
        //  Stopped by its end: nothing is called afterwards.
        ScriptedTransport transport;
        transport.answer = releases_answer(200, RELEASES_JSON);
        int done_calls = 0;
        {
            UpdateCheck update(transport, PROJECT_URL, "0.1.0.80", UpdateChannel::DEV);
            update.start([&](const UpdateResult&){
                done_calls++;
            });
        }
        let_run(50);
        check(done_calls == 0 && transport.calls.size() == 1 && transport.calls[0]->aborted, "a check that is destroyed stops, and says nothing");
    }
    {
        //  A fork without an address on github.com.
        ScriptedTransport transport;
        UpdateCheck update(transport, "https://example.com/x/y/tree/z", "0.1.0.80", UpdateChannel::DEV);
        UpdateResult got;
        int done_calls = 0;
        update.start([&](const UpdateResult& result){
            done_calls++;
            got = result;
        });
        let_run(50);
        check(
            done_calls == 1 && got.state == UpdateState::FAILED && transport.requests.empty(),
            "no address: an error, and nothing sent"
        );
    }

    //  The window.
    {
        AboutInfo info;
        info.name = "AIPlaysAll";
        info.build = "0.1.0.80";
        info.upstream_name = "Pokemon Automation";
        info.upstream_version = "1";
        info.architecture = "x86_64";
        info.compiler = "test";
        info.project_url = PROJECT_URL;
        info.upstream_url = "https://github.com/PokemonAutomation/";

        std::unique_ptr<QDialog> plain = make_about(nullptr, info);
        check(plain->findChild<QPushButton*>("ppAboutUpdateButton") == nullptr, "no button without a connection");
        plain.reset();

        ScriptedTransport transport;
        transport.answer = releases_answer(200, RELEASES_JSON);
        std::unique_ptr<QDialog> about = make_about(nullptr, info, &transport);
        about->setAttribute(Qt::WA_DontShowOnScreen, true);
        about->show();
        QPushButton* button = about->findChild<QPushButton*>("ppAboutUpdateButton");
        QLabel* label = about->findChild<QLabel*>("ppAboutUpdateResult");
        check(button != nullptr && label != nullptr, "the window has the button and the place for the answer");
        if (button != nullptr && label != nullptr){
            let_run(50);
            check(transport.requests.empty() && label->text().isEmpty(), "the window asks nothing by itself");
            button->click();
            check(!button->isEnabled() && !label->text().isEmpty() && transport.requests.size() == 1, "the button asks once and waits");
            button->click();
            check(transport.requests.size() == 1, "pressed again while it waits: nothing more");
            let_run(50);
            check(
                button->isEnabled() && label->text().contains("0.1.0.88") && label->text().contains("releases/tag/v0.1.0.88"),
                "the answer is in the window, with the link"
            );
            check(label->openExternalLinks(), "the link opens in the browser");
            QPushButton* install = about->findChild<QPushButton*>("ppAboutInstallButton");
            check(install != nullptr && !install->isHidden(), "a newer build: the button to install it");
            check(about->findChild<QCheckBox*>("ppAboutUpdateAtStart") != nullptr, "the choice to check at the start");
            check(about->findChild<QCheckBox*>("ppAboutRepairs") != nullptr, "the choice to fetch repairs for the screens of a game");
            QRadioButton* stable_choice = about->findChild<QRadioButton*>("ppAboutChannelStable");
            QRadioButton* beta_choice = about->findChild<QRadioButton*>("ppAboutChannelBeta");
            QRadioButton* dev_choice = about->findChild<QRadioButton*>("ppAboutChannelDev");
            check(
                stable_choice != nullptr && beta_choice != nullptr && dev_choice != nullptr &&
                (int)stable_choice->isChecked() + (int)beta_choice->isChecked() + (int)dev_choice->isChecked() == 1,
                "the choice of the builds to follow, one of the three picked"
            );

            //  A window closed while the check runs.
            transport.silent = true;
            button->click();
            check(transport.requests.size() == 2 && !button->isEnabled(), "a check that is waiting");
        }
        about->close();
        about.reset();
        check(transport.calls.size() == 2 && transport.calls[1]->aborted, "closing the window stops the check");
    }

    logger.log(
        "Update test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


namespace{

QByteArray make_test_zip(const std::vector<std::pair<QString, QByteArray>>& files){
    mz_zip_archive zip;
    memset(&zip, 0, sizeof(zip));
    if (!mz_zip_writer_init_heap(&zip, 0, 0)){
        return QByteArray();
    }
    for (const auto& file : files){
        mz_zip_writer_add_mem(
            &zip, file.first.toUtf8().constData(), file.second.constData(), (size_t)file.second.size(), (mz_uint)MZ_DEFAULT_LEVEL
        );
    }
    void* buffer = nullptr;
    size_t size = 0;
    QByteArray bytes;
    if (mz_zip_writer_finalize_heap_archive(&zip, &buffer, &size)){
        bytes = QByteArray(static_cast<const char*>(buffer), (qsizetype)size);
        mz_free(buffer);
    }
    mz_zip_writer_end(&zip);
    return bytes;
}

bool write_test_file(const QString& path, const QByteArray& bytes){
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

QByteArray read_test_file(const QString& path){
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("<missing>");
}

}

//  Installing an update (AIPlaysAll_Updater.h, AIPlaysAll_UpdateDialog.h): what
//  a release says is new and its SHA-256, unpacking, putting the files over a
//  copy while the user's stay (and everything put back when one cannot be
//  written), a copy next to this one, the download with its check, and the
//  window. All in a folder of its own, without the network. (The step of the
//  new build itself, --apply-update, is the workflow's "Update test".)
int check_updater(const QString& out, Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool ok, const char* what){
        checks++;
        if (!ok){
            wrong++;
            logger.log(std::string("Updater test: FAILED: ") + what, COLOR_RED);
        }
    };

    //  What is new, and the SHA-256.
    check(
        whats_new_items(
            "intro\n## What's new\n* Faster throws by @MajorLOL in https://github.com/x/y/pull/5\n"
            "- **Bold** `code`\n\n## Other\n* not this\n"
        ) == QStringList({"Faster throws", "Bold code"}),
        "the points of \"What's new\", without GitHub's \"by ... in ...\""
    );
    check(whats_new_items("## What’s Changed\r\n* A\r\n").size() == 1, "GitHub's own heading, with a curly quote");
    check(whats_new_items("* a point without a heading").isEmpty(), "no section, no points");
    check(
        whats_new_items(
            "## What's new\n\n* Fixed: Auto Story saves with slow text (#273)\n* New: a button (#5)\n"
            "* A title without a kind\n\nSince v0.2.0.1: https://x\n\n## About this build\n\ntext\n"
        ) == QStringList({"Fixed: Auto Story saves with slow text (#273)", "New: a button (#5)", "A title without a kind"}),
        "the points of .github/scripts/release_notes.py, kinds and numbers kept"
    );
    {
        const int b10 = version_number("0.2.0.10");
        const int b12 = version_number("0.2.0.12");
        check(news_shown_after(b10, b12, true) == b10, "after an update: what is new since the build seen last");
        check(news_shown_after(b10, b12, false) == b10, "a newer build unpacked by hand: the same");
        check(news_shown_after(0, b12, true) == b12 - 1, "updated, no build seen yet: only this build");
        check(news_shown_after(0, b12, false) == -1, "the first start: nothing");
        check(news_shown_after(b12, b12, true) == -1, "seen already: nothing");
        check(news_shown_after(b12, b10, false) == -1, "an older build: nothing");
        check(news_shown_after(b10, 0, true) == -1, "a local build: nothing");
    }

    const QString A64(64, 'a');
    const QString B64(64, 'b');
    const QByteArray releases =
        "[{\"tag_name\":\"v0.2.0.12\",\"draft\":false,\"published_at\":\"2026-11-28T01:00:00Z\","
        "\"body\":\"## What's new\\n* Updates from the program\\n\","
        "\"assets\":[{\"name\":\"" + QByteArray(PACKAGE_FILE_NAME) + "\",\"size\":1234,\"digest\":\"sha256:" + A64.toUpper().toLatin1() + "\","
        "\"browser_download_url\":\"https://evil.example/x.zip\"}]},"
        "{\"tag_name\":\"v0.2.0.11\",\"draft\":false,\"published_at\":\"2026-11-27T01:00:00Z\","
        "\"body\":\"SHA-256 of " + QByteArray(PACKAGE_FILE_NAME) + ": " + B64.toLatin1() + "\"},"
        "{\"tag_name\":\"v0.2.0.10\",\"draft\":false,\"body\":\"## What's new\\n* old\"},"
        "{\"tag_name\":\"v0.2.0.13\",\"draft\":true}]";
    const ReleaseLocation location = release_location(PROJECT_URL);
    Assistant::HttpResponse answer = releases_answer(200, releases);
    UpdateResult result = update_result(answer, location, version_number("0.2.0.10"), UpdateChannel::DEV);
    check(result.state == UpdateState::NEWER_AVAILABLE && result.latest.package_sha256 == A64, "the SHA-256 from GitHub's digest, in lower case");
    check(result.latest.package_size == 1234, "the size of the package");
    check(
        result.package_url == QString("https://github.com/MajorLOL/AIPlaysAll/releases/download/v0.2.0.12/") + PACKAGE_FILE_NAME,
        "the package's address is made from the number, not taken from the answer"
    );
    check(
        result.news.size() == 2 && result.news[0].build == version_number("0.2.0.12") &&
        result.news[0].items == QStringList({"Updates from the program"}) && result.news[1].items.isEmpty(),
        "what is new in each newer build, the newest first, no draft"
    );
    check(news_html(result).contains("Updates from the program") && !news_html(result).contains("<script"), "\"What's new\" as text");
    {
        //  The newest release has no package of this system yet (the Linux
        //  build comes later): the one before it is offered.
        const QByteArray without_package =
            "[{\"tag_name\":\"v0.2.0.14\",\"draft\":false,\"published_at\":\"2026-11-29T01:00:00Z\","
            "\"assets\":[{\"name\":\"Something-else.zip\",\"size\":1}]}," + releases.mid(1);
        const QJsonArray list = QJsonDocument::fromJson(without_package).array();
        check(!release_has_package(list[0].toObject()) && release_has_package(list[1].toObject()), "a release lists this system's package or not");
        check(release_has_package(list[2].toObject()), "a release without a list of files counts");
#if defined(_WIN32) || defined(__linux__)
        const UpdateResult later = update_result(releases_answer(200, without_package), location, version_number("0.2.0.10"), UpdateChannel::DEV);
        check(
            later.state == UpdateState::NEWER_AVAILABLE && later.latest.build == version_number("0.2.0.12"),
            "a release without this system's package is not offered"
        );
#endif
    }
    {
        const QJsonArray list = QJsonDocument::fromJson(releases).array();
        check(package_sha256_of(list[1].toObject()) == B64, "the SHA-256 from the text of the release");
        check(package_sha256_of(list[2].toObject()).isEmpty(), "a release without a SHA-256");
    }
#ifdef _WIN32
    check(can_install(result), "a newer build with a SHA-256 can be installed");
#endif
    check(!can_install(update_result(answer, location, version_number("0.2.0.12"), UpdateChannel::DEV)), "nothing to install when it is up to date");

    //  What is the user's.
    check(
        keep_users_file("UserSettings/PA-Stats.txt") && keep_users_file("AIPlaysAll-Settings.json") &&
        keep_users_file("installations/2/status.json") && keep_users_file("Languages/custom.json") &&
        keep_users_file("AIPlaysAll.log"),
        "the settings, the installations, the languages and the logs are the user's"
    );
    check(
        !keep_users_file("AIPlaysAll.exe") && !keep_users_file("Resources/ResourceDownloadList.json") &&
        !keep_users_file("version.txt") && !keep_users_file("platforms/qwindows.dll"),
        "the program's files are not"
    );

    QTemporaryDir temporary;
    check(temporary.isValid(), "a folder for the test");
    const QString T = temporary.path() + "/";

    //  Unpacking.
    QString error;
    const QByteArray zip = make_test_zip({
        {QString("AIPlaysAll/") + PROGRAM_FILE_NAME, "NEW"}, {"AIPlaysAll/Qt6Core.dll", "new core"},
        {"AIPlaysAll/UserSettings/PA-Stats.txt", ""}, {"AIPlaysAll/Resources/a.json", "new resource"},
    });
    check(write_test_file(T + "new.zip", zip), "the zip of the test");
    check(unpack_zip(T + "new.zip", T + "unpacked", error), "a package is unpacked");
    check(package_root(T + "unpacked") == T + "unpacked/AIPlaysAll/", "the folder with the program in it");
#ifndef _WIN32
    check(QFileInfo(T + "unpacked/AIPlaysAll/" + PROGRAM_FILE_NAME).isExecutable(), "the program from the zip can be started");
#endif
    write_test_file(T + "bad.zip", make_test_zip({{"../evil.txt", "x"}}));
    check(!unpack_zip(T + "bad.zip", T + "bad", error) && !QFile::exists(T + "evil.txt"), "a name that leaves the folder is refused");
    write_test_file(T + "junk.zip", "not a zip");
    check(!unpack_zip(T + "junk.zip", T + "junk", error) && !error.isEmpty(), "what is not a zip");

    //  Over an older copy.
    const QString old = T + "old/";
    write_test_file(old + PROGRAM_FILE_NAME, "OLD");
    write_test_file(old + "Qt6Core.dll", "old core");
    write_test_file(old + "UserSettings/PA-Stats.txt", "my stats");
    write_test_file(old + "Resources/a.json", "old resource");
    write_test_file(old + "only-in-the-old.txt", "stays");
    CopyReport report;
    check(copy_package(T + "unpacked/AIPlaysAll/", old, T + "backup/", report), "the update is put in place");
    check(
        read_test_file(old + PROGRAM_FILE_NAME) == "NEW" && read_test_file(old + "Resources/a.json") == "new resource",
        "the program's files are new"
    );
    check(read_test_file(old + "UserSettings/PA-Stats.txt") == "my stats", "the user's file stays");
    check(read_test_file(old + "only-in-the-old.txt") == "stays", "nothing is deleted");
    check(read_test_file(T + "backup/" + PROGRAM_FILE_NAME) == "OLD", "the old program is in the backup");
    check(report.replaced == 3 && report.added == 0 && report.kept == 1, "what the report counts");

    //  A file that cannot be written: everything goes back.
    const QString blocked = T + "blocked/";
    write_test_file(blocked + PROGRAM_FILE_NAME, "OLD");
    write_test_file(blocked + "Qt6Core.dll", "old core");
    QDir().mkpath(blocked + "Resources/a.json");
    check(!copy_package(T + "unpacked/AIPlaysAll/", blocked, T + "backup2/", report) && !report.error.isEmpty(), "an update that cannot be written fails");
    check(
        read_test_file(blocked + PROGRAM_FILE_NAME) == "OLD" && read_test_file(blocked + "Qt6Core.dll") == "old core" &&
        !QFile::exists(blocked + "UserSettings/PA-Stats.txt"),
        "and everything is as it was"
    );

    //  Who has a file in use (another program: the workflow's "Update test").
    {
        check(programs_using({T, T + "not-there.dll"}, true).empty(), "nobody has a folder or a file that is not there");
#ifdef _WIN32
        //  (A virus scanner can have the file too, for a moment.)
        const auto this_one = [&](bool with_this_one){
            const std::vector<FileHolder> holders = programs_using({blocked + "Qt6Core.dll", T + "not-there.dll"}, with_this_one);
            return std::any_of(holders.begin(), holders.end(), [](const FileHolder& holder){
                return holder.process == (uint32_t)QCoreApplication::applicationPid() && !holder.name.isEmpty() &&
                    holder.program.compare(QFileInfo(QCoreApplication::applicationFilePath()).fileName(), Qt::CaseInsensitive) == 0;
            });
        };
        check(!this_one(true), "a file that this program does not have open");
        QFile held(blocked + "Qt6Core.dll");
        check(held.open(QIODevice::ReadOnly) && this_one(true), "a file that it has: Windows names it");
        check(!this_one(false), "and it is left out of an answer for the user");
#endif
        //  (Each list has a name: g++ takes a list inside a condition for
        //  something "used uninitialized".)
        const FileHolder editor{1, "Visual Studio Code", "Code.exe", false};
        const FileHolder scanner{2, "Virus Scanner", "scanner.exe", true};
        const std::vector<FileHolder> four{
            editor, {3, "Visual Studio Code", "Code.exe", false}, {4, "Steam.exe", "steam.exe", false}, {5, "Old", "", false}
        };
        check(holder_names(four) == "Visual Studio Code (Code.exe), Steam.exe, Old", "the names of who has it, each once");
        const std::vector<FileHolder> both{editor, scanner};
        const std::vector<FileHolder> service{scanner};
        const std::vector<FileHolder> program{{1, "Virus Scanner", "scanner.exe", false}};
        check(
            in_use_text("C:/a 2/b.dll", both).contains("Visual Studio Code (Code.exe), Virus Scanner (scanner.exe)") &&
            in_use_text("b.dll", service) != in_use_text("b.dll", program) &&
            in_use_text("b.dll", std::vector<FileHolder>()).isEmpty(),
            "close a program, and wait for a virus scanner"
        );
    }

    //  Next to this copy.
    const QString beside = side_by_side_folder(old, version_number("0.2.0.12"));
    check(beside == T + "AIPlaysAll 0.2.0.12/", "the folder next to this one");
    write_test_file(T + "data/UserSettings/AIPlaysAll-Settings.json", "{\"x\":1}");
    write_test_file(old + "Resources/a.json", "old resource");
    write_test_file(old + "Resources/PokemonFRLG/downloaded.png", "downloaded");
    write_test_file(old + "DownloadedResources/PaddleOCRDetection/det.onnx", "model");
    {
        Assistant::ChatGptAccount account;
        account.host = "urn:uuid:1";
        account.access = "access-1";
        account.refresh = "refresh-1";
        Assistant::Settings settings;
        settings.chatgpt_host = account.host;
        Assistant::SecretStore keys(T + "data/UserSettings/AIPlaysAll-Assistant-Keys.json");
        QString not_saved;
        check(
            keys.set(Assistant::Secret::CHATGPT_ACCOUNT, account.text(), not_saved) &&
            keys.set(Assistant::Secret::OPENAI_KEY, "sk-proj-test", not_saved) &&
            settings.save(T + "data/UserSettings/AIPlaysAll-Assistant.json"),
            "a sign-in with ChatGPT in the settings"
        );
    }
    bool sign_in_again = false;
    check(
        install_side_by_side(T + "unpacked/AIPlaysAll/", beside, T + "data/", error, old, &sign_in_again),
        "installed next to this copy"
    );
    {
        const Assistant::SecretStore here(T + "data/UserSettings/AIPlaysAll-Assistant-Keys.json");
        const Assistant::SecretStore there(beside + "UserSettings/AIPlaysAll-Assistant-Keys.json");
        Assistant::Settings settings;
        settings.load(beside + "UserSettings/AIPlaysAll-Assistant.json");
        check(
            sign_in_again && !here.get(Assistant::Secret::CHATGPT_ACCOUNT).isEmpty() &&
            there.get(Assistant::Secret::CHATGPT_ACCOUNT).isEmpty() && !there.unreadable(Assistant::Secret::CHATGPT_ACCOUNT) &&
            there.get(Assistant::Secret::OPENAI_KEY) == "sk-proj-test" && settings.chatgpt_host.isEmpty(),
            "the keys go along, and the sign-in with ChatGPT stays in this copy"
        );
    }
    check(
        read_test_file(beside + PROGRAM_FILE_NAME) == "NEW" && read_test_file(beside + "UserSettings/AIPlaysAll-Settings.json") == "{\"x\":1}",
        "with the program and a copy of the settings"
    );
    check(
        read_test_file(beside + "DownloadedResources/PaddleOCRDetection/det.onnx") == "model" &&
        read_test_file(beside + "Resources/PokemonFRLG/downloaded.png") == "downloaded",
        "and the downloaded files, so they are not downloaded again"
    );
    check(read_test_file(beside + "Resources/a.json") == "new resource", "the new build's own resources stay");
    check(side_by_side_folder(old, version_number("0.2.0.12")) == T + "AIPlaysAll 0.2.0.12 (2)/", "a taken name gets a number");

    //  What the step of the new build leaves for the next start.
    {
        bool ok = false;
        QString build;
        QString message;
        check(write_update_outcome(T + "data/", false, "0.2.0.12", "why"), "the note is written");
        check(take_update_outcome(T + "data/", ok, build, message) && !ok && build == "0.2.0.12" && message == "why", "the note is read");
        check(!take_update_outcome(T + "data/", ok, build, message), "and only once");
        QDir().mkpath(T + "data/Updates/0.2.0.12/package");
        clean_old_updates(T + "data/");
        check(!QFileInfo::exists(T + "data/Updates/0.2.0.12"), "what an update left is cleaned up");
        QDir().mkpath(T + "data/Updates/0.2.0.13/package");
        clean_old_updates(T + "data/", 10 * 60);
        check(QFileInfo::exists(T + "data/Updates/0.2.0.13/package"), "a folder of a download going on stays");
        clean_old_updates(T + "data/");
        check(!QFileInfo::exists(T + "data/Updates/0.2.0.13"), "and goes once it is old");
    }

    //  The build before the last update, kept to go back to (AIPlaysAll_Rollback.h).
    {
        const QString data = T + "rollback/";
        const QString backup = data + "Updates/0.2.0.14/backup/";
        write_test_file(backup + PROGRAM_FILE_NAME, "OLD");
        write_test_file(backup + "Resources/r.json", "old resource");
        write_test_file(data + "Updates/running-build.txt", "0.2.0.13");
        check(!previous_build(data).available, "no build before until an update kept one");
        keep_previous_build(data, backup, data + "Updates/0.2.0.14/package/AIPlaysAll/");
        const PreviousBuild previous = previous_build(data);
        check(previous.available && previous.build == "0.2.0.13", "an update keeps the build that ran before, with its number");
        check(read_test_file(previous.files + PROGRAM_FILE_NAME) == "OLD" && !QFileInfo::exists(backup), "its files moved out of the backup");
        clean_old_updates(data);
        check(previous_build(data).available, "the cleaning of Updates/ leaves it");
        //  An update that runs from it (going back with a build that knows
        //  this) does not replace it with itself.
        write_test_file(data + "Updates/backup/" + PROGRAM_FILE_NAME, "NEWER");
        keep_previous_build(data, data + "Updates/backup/", previous.files);
        check(read_test_file(previous_build(data).files + PROGRAM_FILE_NAME) == "OLD", "not when the update runs from that folder");
        //  A backup without the program is no build.
        QDir().mkpath(data + "Updates/0.2.0.15/backup/Resources");
        keep_previous_build(data, data + "Updates/0.2.0.15/backup/", data + "Updates/0.2.0.15/package/");
        check(read_test_file(previous_build(data).files + PROGRAM_FILE_NAME) == "OLD", "a backup without the program does not replace it");
    }

    //  Start again after a crash or a restart of the computer (AIPlaysAll_Resume.h).
    {
        const int64_t MIN = 60 * 1000;
        const int64_t now = 1800000000000LL;
        RunNote note;
        note.game = "Pokemon FRLG";
        note.program = "Auto Story";
        note.started = now - 120 * MIN;
        note.alive = now - 5 * MIN;
        note.resume = true;
        check(decide_resume(note, true, now, {}).resume, "a run that ended while it ran: again");
        check(!decide_resume(note, false, now, {}).resume, "not with the option off now");
        RunNote off = note;
        off.resume = false;
        check(!decide_resume(off, true, now, {}).resume, "not when the option was off at its start");
        RunNote stale = note;
        stale.alive = now - 25 * 60 * MIN;
        stale.started = stale.alive - MIN;
        check(!decide_resume(stale, true, now, {}).resume, "not after more than a day");
        check(!decide_resume(note, true, now, {now - 50 * MIN, now - 30 * MIN, now - 10 * MIN}).resume, "at most 3 in an hour");
        check(decide_resume(note, true, now, {now - 70 * MIN, now - 30 * MIN, now - 10 * MIN}).resume, "the hour before does not count");
        RunNote quick = note;
        quick.resumed = true;
        quick.started = now - 4 * MIN;
        quick.alive = now - 3 * MIN;
        check(!decide_resume(quick, true, now, {}).resume, "a resume that ended again within 3 minutes: not again");
        quick.alive = quick.started + 10 * MIN;
        check(decide_resume(quick, true, now + 10 * MIN, {}).resume, "one that ran longer: again");
        check(!decide_resume(RunNote(), true, now, {}).resume && decide_resume(RunNote(), true, now, {}).why.isEmpty(), "no note: nothing to say");

        const QString folder = T + "resume/";
        check(!resume_pending_in(folder), "no note, nothing pending");
        check(write_run_note(folder, note), "the note is written");
        RunNote read;
        check(read_run_note(folder, read) && read.game == note.game && read.program == note.program &&
            read.started == note.started && read.alive == note.alive && read.resume, "and read back");
        check(resume_pending_in(folder), "a note with the option on is pending for the main window");
        remove_run_note(folder);
        check(!resume_pending_in(folder), "gone when the run ended");
        write_resumes(folder, {now - 10 * MIN, now});
        check(read_resumes(folder) == std::vector<int64_t>({now - 10 * MIN, now}), "the resumes of the hour are kept");
    }

    //  The download.
    //  The download. Signatures are tested below: the build's own key, when
    //  it has one, is set aside until the end of this test.
    set_update_public_key_for_test(QByteArray());
    const QByteArray package = make_test_zip({{QString("AIPlaysAll/") + PROGRAM_FILE_NAME, "NEWER"}});
    const QString package_sha = QString::fromLatin1(QCryptographicHash::hash(package, QCryptographicHash::Sha256).toHex());
    {
        ScriptedTransport transport;
        transport.answer = releases_answer(200, package);
        UpdateDownload download(transport);
        bool called = false;
        bool ok = false;
        QString root;
        std::vector<UpdateDownload::Stage> stages;
        download.start(
            QString("https://github.com/MajorLOL/AIPlaysAll/releases/download/v1/") + PACKAGE_FILE_NAME, package_sha, package.size(), T + "download/",
            [&](UpdateDownload::Stage stage, qint64, qint64){ stages.push_back(stage); },
            [&](bool fine, const QString&, const QString& folder){ called = true; ok = fine; root = folder; }
        );
        check(!called && transport.requests.size() == 1, "the download asks once, and answers later");
        for (int c = 0; c < 100 && !called; c++){
            let_run(20);
        }
        check(called && ok && read_test_file(root + PROGRAM_FILE_NAME) == "NEWER", "downloaded, checked and unpacked");
        check(!QFile::exists(T + "download/" + PACKAGE_FILE_NAME), "the zip is deleted once it is unpacked");
        check(
            std::find(stages.begin(), stages.end(), UpdateDownload::Stage::CHECKING) != stages.end() &&
            std::find(stages.begin(), stages.end(), UpdateDownload::Stage::UNPACKING) != stages.end(),
            "the progress names the check and the unpacking"
        );
        if (!transport.requests.empty()){
            bool secret = false;
            for (const Assistant::HttpHeader& header : transport.requests[0].headers){
                const QByteArray name = header.name.toLower();
                secret = secret || name == "authorization" || name == "cookie";
            }
            check(!secret && transport.requests[0].method == "GET", "a plain GET, without a key or a cookie");
        }
    }
    {
        ScriptedTransport transport;
        transport.answer = releases_answer(200, package);
        UpdateDownload download(transport);
        bool called = false;
        bool ok = true;
        download.start("https://example.com/x.zip", QString(64, '0'), 0, T + "download2/", nullptr,
            [&](bool fine, const QString&, const QString&){ called = true; ok = fine; }
        );
        for (int c = 0; c < 100 && !called; c++){
            let_run(20);
        }
        check(called && !ok, "a package with another SHA-256 is refused");
        check(QDir(T + "download2/").entryList(QDir::Files).isEmpty() && !QFileInfo::exists(T + "download2/package"), "and nothing of it stays");
    }
    {
        ScriptedTransport transport;
        transport.answer = releases_answer(200, package);
        UpdateDownload download(transport);
        bool called = false;
        bool ok = true;
        download.start("https://example.com/x.zip", QString(), 0, T + "download3/", nullptr,
            [&](bool fine, const QString&, const QString&){ called = true; ok = fine; }
        );
        let_run(50);
        check(called && !ok && transport.requests.empty(), "without a SHA-256 nothing is downloaded");
    }

    //  The signature of a package (AIPlaysAll_UpdateSignature.h).
    {
        //  Ed25519 as RFC 8032 has it (its test 1), so that what openssl
        //  signs in the workflow is what is checked here.
        QByteArray rfc_public;
        const QByteArray rfc_signature = sign_for_test(
            QByteArray::fromHex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60"), QByteArray(), rfc_public
        );
        check(
            rfc_public.toHex() == "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a" &&
            QByteArray::fromBase64(rfc_signature.trimmed()).toHex() ==
                "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b",
            "Ed25519 gives the key and the signature of RFC 8032"
        );
        check(
            signed_text("v0.3.10.4", "AIPlaysAll-Windows.zip", QString(64, 'A')) ==
                "AIPlaysAll update signature 1\nv0.3.10.4\nAIPlaysAll-Windows.zip\n" + QByteArray(64, 'a') + "\n",
            "the signed text names the release, the file and the SHA-256"
        );
        QString release;
        QString file;
        check(
            release_and_file_of_url("https://github.com/MajorLOL/AIPlaysAll/releases/download/v0.3.10.4/AIPlaysAll-Windows.zip", release, file) &&
            release == "v0.3.10.4" && file == "AIPlaysAll-Windows.zip",
            "the release and the file are read from the address of the package"
        );
        check(!release_and_file_of_url("https://example.com/x.zip", release, file), "an address that is not one of a release is not");
        check(public_key_of_hex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a") == rfc_public, "a public key in hexadecimal");
        check(public_key_of_hex("d75a98").isEmpty() && public_key_of_hex("").isEmpty(), "and not a short one");

        const QByteArray seed = QByteArray::fromHex("4d616a6f724c4f4c20746573742073656564206f6e6c792c206e6f2073656372");
        const QString sha = QString(64, 'b');
        QByteArray key;
        const QByteArray signature = sign_for_test(seed, signed_text("v1.0.0.1", "AIPlaysAll-Windows.zip", sha), key);
        check(check_update_signature(signature, key, "v1.0.0.1", "AIPlaysAll-Windows.zip", sha) == SignatureCheck::VALID, "a right signature is right");
        check(check_update_signature(signature, key, "v1.0.0.2", "AIPlaysAll-Windows.zip", sha) == SignatureCheck::WRONG, "not for another release");
        check(check_update_signature(signature, key, "v1.0.0.1", "AIPlaysAll-Linux-x86_64.zip", sha) == SignatureCheck::WRONG, "nor for another file");
        check(check_update_signature(signature, key, "v1.0.0.1", "AIPlaysAll-Windows.zip", QString(64, 'c')) == SignatureCheck::WRONG, "nor for another package");
        check(check_update_signature(signature, rfc_public, "v1.0.0.1", "AIPlaysAll-Windows.zip", sha) == SignatureCheck::WRONG, "nor with another key");
        check(check_update_signature("not a signature", key, "v1.0.0.1", "AIPlaysAll-Windows.zip", sha) == SignatureCheck::UNREADABLE, "and text is not a signature");
    }

    //  A build with a public key installs only a signed package.
    {
        const QByteArray seed = QByteArray::fromHex("5369676e656420757064617465732c207465737420736565642c2032303236ff");
        QByteArray key;
        const QString url = QString("https://github.com/MajorLOL/AIPlaysAll/releases/download/v1.0.0.1/") + PACKAGE_FILE_NAME;
        const QByteArray signature = sign_for_test(seed, signed_text("v1.0.0.1", PACKAGE_FILE_NAME, package_sha), key);
        QByteArray wrong_key;
        const QByteArray wrong_signature = sign_for_test(QByteArray(32, 'x'), signed_text("v1.0.0.1", PACKAGE_FILE_NAME, package_sha), wrong_key);
        set_update_public_key_for_test(key);
        check(update_signature_required(), "with a key, a signature is asked for");
        struct Case{
            const char* folder;
            int status;
            QByteArray sig;
            bool installs;
            const char* what;
        };
        const std::vector<Case> cases{
            {"signed1/", 200, signature, true, "a signed package is installed"},
            {"signed2/", 404, QByteArray("Not Found"), false, "a package without a signature is not"},
            {"signed3/", 200, wrong_signature, false, "nor one signed with another key"},
            {"signed4/", 200, QByteArray("garbage"), false, "nor one with a signature that cannot be read"},
        };
        for (const Case& item : cases){
            ScriptedTransport transport;
            transport.answer = releases_answer(200, package);
            transport.answers_by_end.push_back({QString(PACKAGE_FILE_NAME) + SIGNATURE_SUFFIX, releases_answer(item.status, item.sig)});
            UpdateDownload download(transport);
            bool called = false;
            bool ok = !item.installs;
            QString root;
            QString why;
            download.start(url, package_sha, package.size(), T + item.folder, nullptr,
                [&](bool fine, const QString& error, const QString& folder){ called = true; ok = fine; root = folder; why = error; }
            );
            for (int c = 0; c < 100 && !called; c++){
                let_run(20);
            }
            check(called && ok == item.installs, item.what);
            if (item.installs){
                check(read_test_file(root + PROGRAM_FILE_NAME) == "NEWER", "and unpacked");
                check(
                    transport.requests.size() == 2 && transport.requests[1].url.toString() == url + SIGNATURE_SUFFIX,
                    "the signature is fetched from next to the package"
                );
            }else{
                check(
                    !QFileInfo::exists(T + item.folder + "package") && !QFileInfo::exists(T + item.folder + PACKAGE_FILE_NAME),
                    "and nothing of it stays"
                );
                logger.log("Refused: " + why.toStdString());
            }
        }
        set_update_public_key_for_test(QByteArray());
    }

    //  The window: shown, and an update downloaded in it (a dry run).
    {
        ScriptedTransport transport;
        transport.answer = releases_answer(200, package);
        UpdateResult offer = result;
        offer.latest.package_sha256 = package_sha;
        offer.latest.package_size = package.size();
        UpdateTarget target;
        target.program = T + "w/program/";
        target.data = T + "w/data/";
        target.dry_run = true;
        std::unique_ptr<QDialog> window = make_update_dialog(nullptr, offer, target, &transport, true);
        window->setAttribute(Qt::WA_DontShowOnScreen, true);
        window->resize(680, 640);
        window->show();
        let_run(300);
        QLabel* news = window->findChild<QLabel*>("ppUpdateNews");
        QPushButton* install = window->findChild<QPushButton*>("ppUpdateInstall");
        QRadioButton* replace = window->findChild<QRadioButton*>("ppUpdateReplace");
        QRadioButton* next_to = window->findChild<QRadioButton*>("ppUpdateBeside");
        check(news != nullptr && news->text().contains("Updates from the program"), "the window says what is new");
        check(window->findChild<QPushButton*>("ppUpdateSkip") != nullptr, "at the start it offers to skip the build");
        check(window->findChild<QCheckBox*>("ppUpdateAtStart") != nullptr, "and the choice to check at the start");
        check(replace != nullptr && replace->isChecked() && next_to != nullptr, "updating this copy is the default");
        window->grab().save(out + "/updater-window.png");
#ifdef _WIN32
        check(install != nullptr && install->isEnabled(), "the button installs");
        if (install != nullptr && next_to != nullptr){
            next_to->setChecked(true);
            install->click();
            QPushButton* start_new = window->findChild<QPushButton*>("ppUpdateStartNew");
            for (int c = 0; c < 150 && start_new != nullptr && start_new->isHidden(); c++){
                let_run(20);
            }
            check(start_new != nullptr && !start_new->isHidden(), "installed next to this copy from the window");
            check(read_test_file(T + "w/AIPlaysAll 0.2.0.12/AIPlaysAll.exe") == "NEWER", "the new build is in its folder");
            window->grab().save(out + "/updater-window-installed.png");
        }
#else
        check(install != nullptr && !install->isEnabled(), "only Windows installs itself");
#endif
        window->close();
    }

    //  In the main window the update is a panel, as About: no window of its own,
    //  and it does not close while it downloads or installs.
    {
        QWidget host;
        host.setAttribute(Qt::WA_DontShowOnScreen, true);
        host.resize(1000, 760);
        PanelOverlay* panel = new PanelOverlay(&host);
        host.show();
        check(PanelOverlay::of(&host) == panel, "the panel of a window is found");
        show_update_dialog(&host, result, false);
        let_run(200);
        QWidget* shown = panel->content();
        check(panel->is_open() && shown != nullptr && shown->objectName() == "ppUpdateWindow", "the update opens in the panel of the window");
        check(shown != nullptr && !shown->isWindow(), "and not as a window of its own");
        if (shown != nullptr){
            //  The download shows its progress in it, and the buttons stay in
            //  sight (29 December 2026: they fell off the bottom).
            QProgressBar* progress = shown->findChild<QProgressBar*>("ppUpdateProgress");
            QLabel* status = shown->findChild<QLabel*>("ppUpdateStatus");
            QPushButton* later = shown->findChild<QPushButton*>("ppUpdateLater");
            check(progress != nullptr && status != nullptr && later != nullptr, "the update has its progress and its buttons");
            if (progress != nullptr && status != nullptr && later != nullptr){
                host.resize(1000, 1000);
                let_run(50);
                const auto in_sight = [&]{
                    return later->visibleRegion().boundingRect().height() == later->height();
                };
                const int before = panel->card_rect().height();
                check(in_sight(), "the buttons are in sight");
                const QString one_line = "47 / 142 MB";
                const QString three_lines = QStringList{one_line, one_line, one_line}.join("<br>");
                progress->show();
                status->setText(three_lines);
                let_run(100);
                const int during = panel->card_rect().height();
                check(during > before && in_sight(), ("the panel grows with the download: " + std::to_string(before) + ", " + std::to_string(during)).c_str());
                host.grab().save(out + "/updater-panel-download.png");
                status->setText(one_line);
                let_run(100);
                check(panel->card_rect().height() == during, "and does not jump back while it is open");
                host.resize(1000, 500);
                let_run(100);
                check(panel->card_rect().height() <= 500, "it stays inside a small window");
            }
            shown->setProperty("ppUpdateBusy", true);
            panel->hide_panel();
            check(panel->is_open(), "the panel stays while the update is busy");
            shown->setProperty("ppUpdateBusy", false);
            panel->hide_panel();
            check(!panel->is_open(), "and closes when it is not");
        }
        let_run(50);
    }

    //  What is new after an update: once, in the installation that the user
    //  looks at. (Until 1 January 2027 always in installation 1, when that
    //  one was opened.)
    {
        ScriptedTransport transport;
        transport.answer = answer;
        QWidget one;
        QWidget two;
        for (QWidget* window : {&one, &two}){
            window->setAttribute(Qt::WA_DontShowOnScreen, true);
            window->resize(1000, 760);
            window->show();
        }
        PanelOverlay* panel_one = new PanelOverlay(&one);
        PanelOverlay* panel_two = new PanelOverlay(&two);
        const QWidget* looked_at = nullptr;
        int seen = version_number("0.2.0.10");
        WhatsNewSource source;
        source.seen = [&]{ return seen; };
        source.set_seen = [&](int build){ seen = build; };
        source.on_screen = [&](QWidget* window){ return window == looked_at; };
        source.transport = &transport;
        source.look_ms = 10;
        const auto start_both = [&]{
            show_whats_new_once(&one, PROJECT_URL, "0.2.0.12", true, source);
            show_whats_new_once(&two, PROJECT_URL, "0.2.0.12", false, source);
        };

        start_both();
        let_run(100);
        check(
            !panel_one->is_open() && !panel_two->is_open() && transport.requests.empty() && seen == version_number("0.2.0.10"),
            "nobody looks at an installation yet: nothing is shown or asked"
        );
        QWidget about;
        panel_two->show_panel("About", &about);
        looked_at = &two;
        let_run(100);
        check(panel_two->content() == &about && transport.requests.empty(), "a panel that is open stays");
        panel_two->hide_panel();
        let_run(200);
        const QLabel* news = two.findChild<QLabel*>("ppUpdateNews");
        check(
            panel_two->is_open() && news != nullptr && news->text().contains("Updates from the program"),
            "what is new is shown in installation 2, which the user looks at"
        );
        check(seen == version_number("0.2.0.12") && transport.requests.size() == 1, "and it is written down");
        two.grab().save(out + "/whats-new-installation-2.png");
        panel_two->hide_panel();
        looked_at = &one;
        let_run(200);
        check(!panel_one->is_open() && transport.requests.size() == 1, "installation 1 does not show it again");
        start_both();
        let_run(100);
        looked_at = &two;
        let_run(100);
        check(!panel_one->is_open() && !panel_two->is_open() && transport.requests.size() == 1, "nor does any at the next start");

        //  Gone to the other installation while GitHub was asked.
        seen = version_number("0.2.0.10");
        looked_at = &one;
        int looks = 0;
        source.on_screen = [&](QWidget* window){
            if (window == looked_at && ++looks == 1){
                looked_at = nullptr;
                return true;
            }
            return window == looked_at;
        };
        start_both();
        let_run(200);
        check(transport.requests.size() == 2 && !panel_one->is_open() && seen == version_number("0.2.0.10"), "an answer that nobody looks at waits");
        looked_at = &one;
        let_run(200);
        check(panel_one->is_open() && !panel_two->is_open() && transport.requests.size() == 2, "and is shown when the user is back");
        panel_one->hide_panel();

        //  No answer from GitHub.
        seen = version_number("0.2.0.10");
        transport.answer = releases_answer(500, "{}");
        looked_at = &two;
        start_both();
        let_run(200);
        check(!panel_two->is_open() && transport.requests.size() == 3, "without an answer nothing is shown, and it is asked once");
        looked_at = &one;
        let_run(200);
        check(
            panel_one->is_open() && one.findChild<QLabel*>("ppUpdateNews") == nullptr && seen == version_number("0.2.0.10"),
            "the installation that was updated says only that, and the news comes at the next start"
        );
        panel_one->hide_panel();
        let_run(50);
    }

    reset_update_public_key_for_test();
    check(update_signature_required() == (QByteArray(AIPLAYSALL_UPDATE_PUBLIC_KEY).size() == 64), "the key of this build is back");

    logger.log(
        "Updater test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The FRLG AutoStory tells the two NIDORANs apart by the mark at the end of
//  the name in the foe's box: that reader on names drawn for it, as this
//  build was compiled.
int check_name_mark(Logger& logger){
    int cases = 0;
    std::string failures;
    const int wrong = NintendoSwitch::PokemonFRLG::AutoStoryNameMark::check_reader(cases, failures);
    size_t at = 0;
    while (at < failures.size()){
        size_t end = failures.find('\n', at);
        if (end == std::string::npos){
            end = failures.size();
        }
        logger.log("Auto Story test: failed: " + failures.substr(at, end - at), COLOR_RED);
        at = end + 1;
    }
    logger.log(
        "Auto Story test: the mark at the end of a NIDORAN's name was read right in " +
        std::to_string(cases - wrong) + " of " + std::to_string(cases) + " cases (drawn names, and what real runs read).",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The FRLG AutoStory reads a text box of the game line by line: the part
//  that cuts the box into lines, on boxes drawn for it.
int check_text_lines(Logger& logger){
    int checks = 0;
    std::string failures;
    const int wrong = NintendoSwitch::PokemonFRLG::AutoStoryTextLines::check_lines(checks, failures);
    size_t at = 0;
    while (at < failures.size()){
        const size_t end = std::min(failures.size(), failures.find('\n', at));
        logger.log("Auto Story test: failed: " + failures.substr(at, end - at), COLOR_RED);
        at = end + 1;
    }
    logger.log(
        "Auto Story test: the lines of a text box: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  What the FRLG AutoStory catches where: a place's list for each game and
//  which place is worth a wait for a species, and the POKeDEX table through
//  its own file and back, as this build writes and reads it.
int check_collection_lists(const QString& out, Logger& logger){
    using namespace NintendoSwitch::PokemonFRLG;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Auto Story test: failed: ") + what, COLOR_RED);
        }
    };
    //  The center of the Safari Zone (PokemonFRLG_AutoStoryData.h).
    const char* CENTER =
        "chansey:1:1,exeggcute:20:20,nidoran-f:0:20,nidoran-m:20:0,nidorina:5:10,nidorino:10:5,"
        "parasect:5:5,pinsir:0:4,rhyhorn:20:20,scyther:4:0,venonat:15:15";
    std::map<std::string, int> fire_red = story_place_species(CENTER, 0);
    std::map<std::string, int> leaf_green = story_place_species(CENTER, 1);
    check(
        fire_red.size() == 9 && fire_red.count("nidoran-f") == 0 && fire_red.count("pinsir") == 0 &&
        fire_red["nidoran-m"] == 20 && fire_red["scyther"] == 4 && fire_red["nidorina"] == 5,
        "the center of the Safari Zone in FireRed"
    );
    check(
        leaf_green.size() == 9 && leaf_green.count("nidoran-m") == 0 && leaf_green.count("scyther") == 0 &&
        leaf_green["nidoran-f"] == 20 && leaf_green["pinsir"] == 4 && leaf_green["nidorina"] == 10,
        "the center of the Safari Zone in LeafGreen"
    );
    check(
        story_place_species("abra,zubat", 0).size() == 2 && story_place_species(nullptr, 0).empty() &&
        story_place_species(CENTER, -1).size() == 11,
        "a list without numbers, no list, either game"
    );
    check(
        story_place_worth(5, 5) && story_place_worth(3, 5) && !story_place_worth(2, 5) &&
        !story_place_worth(5, 30) && story_place_worth(10, 70) && !story_place_worth(1, 4) && story_place_worth(1, 0),
        "which place is worth a wait"
    );
    //  What Claude is told of the map in a detour of the chat (15 December
    //  2026: in Icefall Cave it did not find the Pokemon Center).
    {
        const StoryScript& script = AutoStoryData::story_BULBASAUR();
        std::string cave;
        std::string center;
        for (size_t s = 0; s < script.segment_count; s++){
            if (std::string(script.segments[s].id) == "C17_01_ICEFALL_CAVE"){
                cave = story_where_for_claude(script, script.segments[s], 29);
                center = story_where_for_claude(script, script.segments[s], 17);
            }
        }
        check(
            cave.find("Where you are now") != std::string::npos && cave.find("Icefall Cave") != std::string::npos &&
            cave.find("from the last Pokemon Center (Four Island Pokemon Center 1F)") != std::string::npos &&
            cave.find("- from Four Island Pokemon Center 1F (7, 4): down 4") != std::string::npos &&
            cave.find("surf up 7") != std::string::npos &&
            center.find("Four Island Pokemon Center 1F (7, 4)") != std::string::npos &&
            center.find("healed at a Pokemon Center") != std::string::npos,
            "where the player is and the way back to the Pokemon Center, for Claude"
        );
        //  Fuchsia City to the Safari Zone: two trees the program cut, that
        //  grow back once the player leaves the map (16 December 2026).
        std::string gate;
        for (size_t s = 0; s < script.segment_count; s++){
            if (std::string(script.segments[s].id) == "C20_09_FUCHSIA"){
                gate = story_where_for_claude(script, script.segments[s], 174);
            }
        }
        check(
            gate.find("Cut tree") != std::string::npos && gate.find("grows back") != std::string::npos &&
            gate.find("press A, and answer YES") != std::string::npos &&
            cave.find("grows back") == std::string::npos,
            "how Claude gets past a tree the program cut, where it grew back"
        );
        //  The other things the program did on the way (16 December 2026:
        //  "do this with all the other actions too"): a rock smashed, a
        //  boulder pushed, the water, a dark cave.
        auto where_at = [&](const char* id, size_t index){
            for (size_t s = 0; s < script.segment_count; s++){
                if (std::string(script.segments[s].id) == id){
                    return story_where_for_claude(script, script.segments[s], index);
                }
            }
            return std::string();
        };
        const std::string rocks = where_at("C12_02_ROCK_SMASH", 15);
        const std::string boulders = where_at("C9_04_VICTORY_ROAD", 4);
        const std::string dark = where_at("C4_02_ROCK_TUNNEL", 12);
        check(
            rocks.find("use ROCK SMASH?") != std::string::npos &&
            boulders.find("use STRENGTH?") != std::string::npos &&
            dark.find("Dark cave") != std::string::npos &&
            cave.find("want to SURF?") != std::string::npos &&
            gate.find("use STRENGTH?") == std::string::npos && gate.find("Dark cave") == std::string::npos,
            "how Claude does itself what the program did on the way (rocks, boulders, water, the dark)"
        );
    }
    //  The table: written as the program writes its files (a mark in front,
    //  Windows line ends), read back.
    std::map<std::string, StoryCollectionCount> counts;
    counts["doduo"] = {2, 0};
    counts["nidoran-f"] = {1, 1};
    counts["pidgey"] = {0, 0};
    std::map<std::string, StoryCollectionCount> back;
    std::map<std::string, StoryCollectionCount> other;
    bool read = false;
    bool not_another = false;
    const std::string path = (out + "/autostory-collection-test.txt").toStdString();
    try{
        string_to_file(path, story_collection_to_text("Charmander", counts));
        std::string text;
        read = file_to_string(path, text) && story_collection_from_text(text, "Charmander", back);
        not_another = !story_collection_from_text(text, "Squirtle", other) && other.empty();
    }catch (...){
    }
    QFile::remove(QString::fromStdString(path));
    check(
        read && back.size() == 2 && back["doduo"].caught == 2 && back["nidoran-f"].caught == 1 &&
        back["nidoran-f"].shiny == 1,
        "the POKeDEX table through its file and back"
    );
    check(not_another, "the POKeDEX table of another starter is not taken");
    std::map<std::string, StoryCollectionCount> older;
    older["doduo"] = {1, 0};
    older["gloom"] = {3, 0};
    check(
        story_collection_merge(older, back) == 2 && older["doduo"].caught == 2 && older["gloom"].caught == 3 &&
        older["nidoran-f"].shiny == 1,
        "the larger count of two tables"
    );
    //  What the table learns from the PC's boxes (23 December 2026: a NIDORAN M
    //  and a MAGIKARP in the first box, neither in the table, and the game
    //  counted two species more than the table).
    {
        using AutoStoryBoxes::boxes_for_table;
        AutoStoryBoxes::BoxCensus boxes;
        boxes.boxes = AutoStoryBoxes::BOX_COUNT;
        boxes.closed = true;
        int cell = 0;
        //  (An EGG has no name to read; DEOXYS is not in this table.)
        for (const char* slug : {"nidoran-m", "nidoran-f", "grimer", "grimer", "magikarp", "", "deoxys"}){
            boxes.put(0, cell++, slug, 5);
        }
        const std::map<std::string, int> table{
            {"grimer", 2}, {"ho-oh", 1}, {"magikarp", 0}, {"nidoran-f", 2}, {"nidoran-m", 0}, {"tauros", 0}
        };
        const std::map<std::string, int> two{{"magikarp", 1}, {"nidoran-m", 1}};
        const AutoStoryBoxes::BoxesForTable found = boxes_for_table(boxes, table, 5);
        check(
            found.fits() && found.more == two && found.species == 2 && found.missing == 2,
            "what lies in the PC's boxes and is not in the POKeDEX table"
        );
        check(
            !boxes_for_table(boxes, table, 4).fits() && !boxes_for_table(boxes, table, 2).fits() &&
            !boxes_for_table(boxes, table, -1).fits(),
            "not taken when the game counts fewer species, or when its number was not read"
        );
        //  With both in the table there is nothing left to learn, until the
        //  boxes have more of a species than the table.
        std::map<std::string, int> learned = table;
        for (const auto& item : found.more){
            learned[item.first] = item.second;
        }
        const bool nothing_left = boxes_for_table(boxes, learned, 5).more.empty();
        boxes.put(1, 0, "magikarp", 12);
        const AutoStoryBoxes::BoxesForTable copy = boxes_for_table(boxes, learned, 5);
        check(
            nothing_left && copy.fits() && copy.species == 0 &&
            copy.more == std::map<std::string, int>{{"magikarp", 2}},
            "nothing twice, and a second one of a species"
        );
    }
    //  A legendary Pokemon that got away and stands in the table as caught:
    //  the night of 22 December 2026 (HO-OH; ARTICUNO is with the player).
    {
        using AutoStoryBoxes::boxes_for_table;
        using AutoStoryBoxes::legendaries_in_no_box;
        AutoStoryBoxes::BoxCensus boxes;
        boxes.boxes = AutoStoryBoxes::BOX_COUNT;
        boxes.closed = true;
        int cell = 0;
        for (const char* slug : {"moltres", "nidoran-m", "magikarp", "lugia", "tauros"}){
            boxes.put(0, cell++, slug, 30);
        }
        std::map<std::string, int> table{
            {"articuno", 1}, {"ho-oh", 1}, {"lugia", 1}, {"magikarp", 0}, {"mewtwo", 0}, {"moltres", 1},
            {"nidoran-m", 0}, {"tauros", 1}
        };
        const std::set<std::string> no_box{"articuno", "ho-oh"};
        //  The game has six: the five of the boxes and ARTICUNO.
        const AutoStoryBoxes::BoxesForTable before = boxes_for_table(boxes, table, 6);
        const bool seen = !before.fits() && before.too_many() == 1 && legendaries_in_no_box(boxes, table) == no_box;
        table["ho-oh"] = 0;
        const AutoStoryBoxes::BoxesForTable after = boxes_for_table(boxes, table, 6);
        check(
            seen && after.fits() && after.too_many() == 0 && after.species == 2,
            "a legendary Pokemon in the POKeDEX table that got away: the game counts one species less"
        );
        table["ho-oh"] = 1;
        table["magikarp"] = 1;
        table["nidoran-m"] = 1;
        const bool also_without_new_ones = boxes_for_table(boxes, table, 6).too_many() == 1;
        boxes.put(0, cell, "", -1);
        check(
            also_without_new_ones && legendaries_in_no_box(boxes, table).empty() &&
            boxes_for_table(boxes, table, 7).too_many() == 0 && boxes_for_table(boxes, table, -1).too_many() == 0,
            "none when a name in the boxes was not read, or when the numbers agree"
        );
    }
    logger.log(
        "Auto Story test: the lists of what comes where in each game, and the POKeDEX table through its file: " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The FRLG AutoStory's money for the POKeDEX collection: whether a Safari
//  Game was joined (the gate house has black at both sides of the
//  picture), which places wait for the money trip, and the trip in the
//  story's data as this build has it.
int check_money_trip(Logger& logger){
    using namespace NintendoSwitch;
    using namespace NintendoSwitch::PokemonFRLG;
    using AutoStorySmallRoom::Sides;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Auto Story test: failed: ") + what, COLOR_RED);
        }
    };

    //  Pictures of the game, 480 by 320: a room between "from" and "to" of
    //  the width (black beside it), boxes over it.
    const size_t DRAWN_WIDTH = 480;
    const size_t DRAWN_HEIGHT = 320;
    struct DrawnBox{
        double x0, y0, x1, y1;
        uint32_t color;
    };
    auto look = [&](double from, double to, const std::vector<DrawnBox>& boxes){
        std::vector<uint32_t> picture(DRAWN_WIDTH * DRAWN_HEIGHT, 0xff000000);
        auto fill = [&](const DrawnBox& box){
            for (size_t y = (size_t)(box.y0 * (double)DRAWN_HEIGHT); y < (size_t)(box.y1 * (double)DRAWN_HEIGHT) && y < DRAWN_HEIGHT; y++){
                for (size_t x = (size_t)(box.x0 * (double)DRAWN_WIDTH); x < (size_t)(box.x1 * (double)DRAWN_WIDTH) && x < DRAWN_WIDTH; x++){
                    //  A little texture, as a map has.
                    picture[y * DRAWN_WIDTH + x] = (x / 8 + y / 8) % 2 == 0 ? box.color : box.color - 0x00101010;
                }
            }
        };
        fill({from, 0, to, 1, 0xff60b860});
        for (const DrawnBox& box : boxes){
            fill(box);
        }
        return AutoStorySmallRoom::black_sides(picture.data(), DRAWN_WIDTH, DRAWN_HEIGHT, DRAWN_WIDTH * sizeof(uint32_t));
    };
    const DrawnBox money_box{0.03, 0.05, 0.63, 0.42, 0xfff8f8f8};
    const DrawnBox text_box{0.02, 0.72, 0.98, 0.98, 0xfff8f8f8};
    const DrawnBox start_menu{0.73, 0.00, 1.00, 0.75, 0xfff8f8f8};
    //  The gate house of the Safari Zone is 9 of the picture's 15 tiles wide.
    check(look(0.2, 0.8, {}) == Sides::BLACK, "the gate house, the player in its middle");
    check(look(4.0 / 15, 13.0 / 15, {}) == Sides::BLACK, "the gate house, the player a tile to the left");
    check(look(0.2, 0.8, {money_box, text_box}) == Sides::BLACK, "the gate house with the money box and a text box");
    check(look(0.2, 0.8, {start_menu}) == Sides::OPEN, "the gate house with the start menu over its right side");
    check(look(0, 1, {}) == Sides::OPEN, "outdoors");
    check(look(0, 0, {}) == Sides::DARK, "a black picture");
    check(look(1.0 / 15, 14.0 / 15, {}) == Sides::OPEN, "a room 13 tiles wide");

    //  Short of money or balls: which places wait.
    check(
        !story_places_wait(1, 1, false, false, true) && !story_places_wait(0, 0, true, true, true) &&
        story_places_wait(1, 0, true, false, true) && story_places_wait(0, 2, true, false, true) &&
        story_places_wait(0, 1, false, true, true),
        "with the money trip to come, every place waits for it"
    );
    check(
        story_places_wait(2, 0, true, false, false) && !story_places_wait(0, 2, true, false, false) &&
        !story_places_wait(1, 1, true, false, false) && story_places_wait(0, 3, false, true, false) &&
        !story_places_wait(1, 0, false, true, false) && story_places_wait(1, 1, true, true, false),
        "without it, only the places that take what is short"
    );

    //  The last town is through: round the towns once more?
    check(
        //  16 November: the round brought four catches, the second CHANSEY
        //  was left.
        story_another_round(1, true, true, false, 2, false) &&
        //  ... and the round after it, if it brings nothing, is the last.
        !story_another_round(1, true, false, false, 3, false) &&
        //  Nothing left at a place of the route.
        !story_another_round(0, true, true, false, 2, false),
        "another round of the towns after a round that brought a catch, none after one that brought nothing"
    );
    check(
        //  Started again where the last run stopped: once round.
        story_another_round(1, false, false, false, 1, false) &&
        !story_another_round(1, false, false, true, 2, false) &&
        //  Short of money or balls with no money trip left, and the most
        //  rounds of a run.
        !story_another_round(3, true, true, false, 2, true) &&
        !story_another_round(3, true, true, false, STORY_MOST_ROUNDS, false),
        "a run that starts at the end goes round once; not when short of money or balls, not for ever"
    );

    //  The end of the route, and Pokemon in the boxes that still evolve by a
    //  level: train on?
    check(
        //  1 January 2027: started again behind the segments that train.
        story_end_training(12, true, false, 0, false, false) == StoryEndTraining::ROUND &&
        //  A round of the Elite Four was lost: at Victory Road, also the
        //  ones with a lot of experience to go.
        story_end_training(5, true, true, 0, false, false) == StoryEndTraining::SLOW &&
        //  Nothing left, or six of the team in the party.
        story_end_training(0, true, false, 0, false, false) == StoryEndTraining::NONE &&
        story_end_training(0, true, true, 1, true, true) == StoryEndTraining::NONE &&
        story_end_training(12, false, false, 0, false, false) == StoryEndTraining::NONE,
        "what still evolves by a level at the end of the route is trained, also in a run that started behind its segments"
    );
    check(
        //  Once more after one that brought a species, slowly after one that
        //  did not, and no more when that brings nothing either.
        story_end_training(2, true, false, 1, false, true) == StoryEndTraining::ROUND &&
        story_end_training(2, true, false, 1, false, false) == StoryEndTraining::SLOW &&
        story_end_training(2, true, false, STORY_MOST_END_PASSES, false, true) == StoryEndTraining::SLOW &&
        story_end_training(2, true, true, 1, true, true) == StoryEndTraining::SLOW &&
        story_end_training(2, true, true, 1, true, false) == StoryEndTraining::NONE,
        "the trainings at the end go on as long as they bring a species"
    );

    //  The story's data: the walk of each REMATCH step (100 steps or more
    //  for the VS SEEKER, back to where it starts, facing the trainer), and
    //  the steps a Safari Game not joined skips (the game itself: one DEX
    //  step in the Safari Zone; then a walk).
    const StoryScript& script = AutoStoryData::story_CHARMANDER();
    int rematches = 0;
    int rematch_wins = 0;
    int shortest_walk = 0;
    bool walks_fine = true;
    int joins = 0;
    bool joins_fine = true;
    int purchases = 0;
    int earn_rematches = 0;
    bool money_segment = false;
    for (size_t s = 0; s < script.segment_count; s++){
        const StorySegment& segment = script.segments[s];
        for (size_t k = 0; k < segment.step_count; k++){
            const StoryStep& step = script.step(segment, k);
            if (step.type == StepType::REMATCH){
                money_segment |= std::string(segment.id).find("_MONEY") != std::string::npos;
                const std::vector<int32_t> legs = script.leg_list(step.legs_a);
                int walked = 0;
                int dx = 0;
                int dy = 0;
                bool plain = true;
                for (int32_t leg_index : legs){
                    const StoryLeg& leg = script.leg(leg_index);
                    const StoryRun* runs = script.leg_runs(leg);
                    for (uint16_t r = 0; r < leg.run_count; r++){
                        plain &= runs[r].kind == RunKind::WALK;
                        walked += runs[r].count;
                        dx += runs[r].direction == DPAD_RIGHT ? runs[r].count : runs[r].direction == DPAD_LEFT ? -(int)runs[r].count : 0;
                        dy += runs[r].direction == DPAD_DOWN ? runs[r].count : runs[r].direction == DPAD_UP ? -(int)runs[r].count : 0;
                    }
                }
                const bool faces = !legs.empty() && script.leg(legs.back()).end == LegEnd::INTERACT &&
                    script.leg(legs.back()).face != DPAD_NONE;
                walks_fine &= plain && walked >= 100 && dx == 0 && dy == 0 && faces && step.p0 > 0 && step.p2 > 0;
                shortest_walk = rematches + earn_rematches == 0 ? walked : std::min(shortest_walk, walked);
                if (step.p4 == 1){
                    //  (The money for the Elite Four in chapter 6: check_prize_money().)
                    earn_rematches++;
                }else{
                    rematches++;
                    rematch_wins += step.p0;
                }
            }
            if (step.type == StepType::BUY && step.p4 > 0){
                purchases++;
            }
            if (step.type == StepType::CUTSCENE && step.p3 > 0){
                joins++;
                int games = 0;
                for (size_t n = k + 1; n <= k + (size_t)step.p3 && n < segment.step_count; n++){
                    const StoryStep& skipped = script.step(segment, n);
                    games += skipped.type == StepType::DEX && skipped.p2 > 0 && (skipped.p2 & 1) != 0 ? 1 : 0;
                }
                const size_t after = k + (size_t)step.p3 + 1;
                joins_fine &= games == 1 && after < segment.step_count && script.step(segment, after).type == StepType::WALK;
            }
        }
    }
    //  (Two REMATCH steps on the money trip, 4 + 5 battles; a third one since
    //  build 35, two battles for the evolution stones; build 54: the same
    //  once more for the stones of the Eevee (STONES_2, 2 battles), and the
    //  same two as on the money trip on the way to each of the three
    //  legendary Pokemon, for their ULTRA BALLs: 2 + 1 + 1 + 3 * 2 = 10
    //  steps, 9 + 2 + 2 + 3 * 9 = 40 battles; build 56: three trips to Lady
    //  Gillian more for the coins of PORYGON: 6 steps, 27 battles; build 57:
    //  two visits more for the vitamins of HITMONTOP: 4 steps, 18 battles.)
    //  Build 62: the last trip of the PORYGON money is one round of four battles, not two
    //  of 4 and 5 (22 battles, 215600, for the 199000 of the packs): 5 steps, 22 battles
    //  there, so 19 steps and 80 battles in all.
    check(
        money_segment && rematches == 19 && rematch_wins == 80 && earn_rematches == 2 && walks_fine && purchases == 4,
        "the money trip in the story's data: the walk for the VS SEEKER, the purchases"
    );
    check(joins >= 8 && joins_fine, "the steps skipped when a Safari Game is not joined");
    logger.log(
        "Auto Story test: money for the collection (a Safari Game not joined: the gate house on drawn pictures; "
        "which places wait; the money trip in the story's data: " + std::to_string(rematch_wins) +
        " battles, a walk of " + std::to_string(shortest_walk) + " steps for the VS SEEKER, " +
        std::to_string(joins) + " Safari Games): " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The YES/NO questions of a battle for the FRLG AutoStory, on drawn
//  pictures: the one with its "?" on the first line of the text box too
//  ("Use next POKeMON?": not seen, it was answered with NO, which runs from
//  a legendary Pokemon).
int check_battle_question(Logger& logger){
    using namespace NintendoSwitch::PokemonFRLG;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Auto Story test: failed: ") + what, COLOR_RED);
        }
    };

    const uint32_t WHITE = 0xfff8f8f8;
    const uint32_t LETTER = 0xff484848;
    const uint32_t GRASS = 0xff90d080;
    enum class Right{
        NOTHING,    //  the ground
        YES_NO,     //  the box of a question
        HP_BOX,     //  the player's Pokemon: cream with a dark edge
    };
    //  A capture of the game's 240 x 160 pixels, in blocks: the ground, the
    //  text box with a line of letters and the "?" on its first or second
    //  line, and what is above it at the right.
    auto look = [&](uint32_t ground, int question_mark, Right right){
        const size_t WIDTH = 1920;
        const size_t HEIGHT = 1080;
        const ImageFloatBox game = GameSettings::instance().GAME_BOX;
        ImageRGB32 image(WIDTH, HEIGHT);
        image.fill(0xff000000);
        auto block = [&](int x, int y, int width, int height, uint32_t color){
            const size_t x0 = (size_t)((game.x + game.width * x / 240) * (double)WIDTH + 0.5);
            const size_t x1 = (size_t)((game.x + game.width * (x + width) / 240) * (double)WIDTH + 0.5);
            const size_t y0 = (size_t)((game.y + game.height * y / 160) * (double)HEIGHT + 0.5);
            const size_t y1 = (size_t)((game.y + game.height * (y + height) / 160) * (double)HEIGHT + 0.5);
            for (size_t py = y0; py < y1 && py < HEIGHT; py++){
                for (size_t px = x0; px < x1 && px < WIDTH; px++){
                    image.pixel(px, py) = color;
                }
            }
        };
        block(0, 0, 240, 112, ground);
        block(0, 112, 240, 48, 0xff484858);
        block(8, 119, 224, 34, 0xff285068);
        for (int line = 0; line < 2; line++){
            const int top = 122 + 16 * line;
            for (int n = 0; n < 16; n++){
                block(10 + 6 * n, top + 3, 1, 9, WHITE);
                block(10 + 6 * n, top + 7, 4, 1, WHITE);
            }
            if (line == question_mark){
                //  Two rows higher than the letters.
                block(106, top + 1, 4, 1, WHITE);
                block(109, top + 1, 1, 6, WHITE);
                block(107, top + 7, 2, 2, WHITE);
                block(107, top + 10, 2, 2, WHITE);
            }
            if (question_mark == 0){
                break;      //  One line.
            }
        }
        if (right == Right::YES_NO){
            block(185, 65, 54, 46, 0xff787390);
            block(188, 68, 48, 40, WHITE);
            for (int line = 0; line < 2; line++){
                for (int n = 0; n < 3 - line; n++){
                    block(200 + 6 * n, 76 + 16 * line, 1, 10, LETTER);
                    block(204 + 6 * n, 76 + 16 * line, 1, 10, LETTER);
                    block(200 + 6 * n, 80 + 16 * line, 5, 1, LETTER);
                }
            }
        }
        if (right == Right::HP_BOX){
            block(126, 74, 108, 36, LETTER);
            block(128, 76, 104, 32, 0xfff8f8d8);
            for (int n = 0; n < 14; n++){
                block(142 + 6 * n, 79, 1, 9, LETTER);
                block(145 + 6 * n, 79, 1, 9, LETTER);
            }
            block(160, 92, 66, 5, LETTER);
        }
        return image;
    };
    StoryQuestionDetector question(COLOR_RED);
    check(question.detect(look(GRASS, 0, Right::YES_NO)), "\"Use next POKeMON?\", its \"?\" on the first line");
    check(question.detect(look(WHITE, 0, Right::YES_NO)), "\"Use next POKeMON?\" on a white floor");
    check(question.detect(look(GRASS, 1, Right::YES_NO)), "a question of two lines");
    check(!question.detect(look(GRASS, 0, Right::NOTHING)), "a text with a \"?\", and no YES/NO box");
    check(!question.detect(look(WHITE, 0, Right::NOTHING)), "a text with a \"?\" on a white floor, and no YES/NO box");
    check(!question.detect(look(WHITE, 0, Right::HP_BOX)), "the HP box of the player's Pokemon on a white floor");
    logger.log(
        "Auto Story test: the YES/NO questions of a battle, on drawn pictures: " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The FRLG AutoStory at the pier of Vermilion City: the sailor's talk as
//  the game's script has it, pressed through without any of it read (his
//  text is blue, which the text reading does not see).
int check_ferry_talk(Logger& logger){
    using namespace NintendoSwitch::PokemonFRLG;
    using AutoStoryFerryTalk::Act;
    using AutoStoryFerryTalk::Look;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Auto Story test: failed: ") + what, COLOR_RED);
        }
    };

    //  A page of his talk, by whether it shows the advance arrow once it
    //  is printed. A on a printed page goes to the next one; A on a page
    //  still printing only hurries it.
    const bool WITH_ARROW = true;
    const bool NO_ARROW = false;
    //  "Oh! That's a MYSTICTICKET! Now that is rare." / "We'll be happy to
    //  take you to NAVEL ROCK anytime." (and the AURORATICKET's two pages).
    const std::vector<bool> TICKET{WITH_ARROW, NO_ARROW};
    //  "Would you like to board a SEAGALLOP ferry?" with the tickets' menu,
    //  the same with the Sevii Islands list, "Okay, everything's in
    //  order." / "SEAGALLOP HI-SPEED 7 will be departing immediately."
    const std::vector<bool> BOARDING{NO_ARROW, NO_ARROW, WITH_ARROW, NO_ARROW};
    auto pages_of = [&](int tickets){
        std::vector<bool> pages;
        for (int t = 0; t < tickets; t++){
            pages.insert(pages.end(), TICKET.begin(), TICKET.end());
        }
        pages.insert(pages.end(), BOARDING.begin(), BOARDING.end());
        return pages;
    };

    struct Run{
        Act end = Act::WAIT;        //  WAIT: still going after 400 looks
        int presses = 0;
        int looks = 0;
        size_t pages_done = 0;
        bool pressed_at_nothing = false;    //  an A without a text box
        bool long_enough = false;
        double seconds = 0;
    };
    //  "printing": how many looks a page takes to print. "missed": the
    //  game misses every so manieth A (0: none). "blind_at", "blind_for":
    //  looks from that one on at which the text box is not made out.
    auto run = [&](
        const std::vector<bool>& pages, int printing, int missed, bool first_row,
        int blind_at = -1, int blind_for = 0
    ){
        Run result;
        AutoStoryFerryTalk::Talk talk;
        size_t page = 0;
        int printed = 0;
        while (result.looks < 400){
            const bool blind = blind_at >= 0 && result.looks >= blind_at && result.looks < blind_at + blind_for;
            result.looks++;
            Look look = Look::NO_BOX;
            if (page < pages.size() && !blind){
                look = printed >= printing && pages[page] ? Look::ARROW : Look::BOX;
            }
            const Act act = AutoStoryFerryTalk::next(talk, look, first_row);
            if (act == Act::PRESS_A){
                result.presses++;
                result.seconds += 1.2;
                if (look == Look::NO_BOX){
                    result.pressed_at_nothing = true;
                }else if (printed < printing){
                    printed = printing;
                }else if (missed > 0 && result.presses % missed == 0){
                    //  Missed by the game: the page stays.
                }else{
                    page++;
                    printed = 0;
                }
                continue;
            }
            if (act == Act::WAIT){
                result.seconds += 0.5;
                printed++;
                continue;
            }
            result.end = act;
            break;
        }
        result.pages_done = page;
        result.long_enough = talk.long_enough();
        return result;
    };
    auto boarded = [](const Run& r, size_t pages){
        return r.end == Act::LEFT && r.pages_done == pages && !r.pressed_at_nothing && r.long_enough;
    };

    //  The first time with the RAINBOW PASS and both tickets: eight pages.
    const Run first = run(pages_of(2), 0, 0, true);
    check(boarded(first, 8) && first.presses == 8, "the first time (both tickets' texts): eight pages, eight presses");
    check(first.seconds < 30, "the first time: well within the 90 seconds of the step");
    //  Slow text: A's that only hurry a page.
    const Run slow = run(pages_of(2), 3, 0, true);
    check(boarded(slow, 8) && slow.presses > 8 && slow.seconds < 60, "the first time with slow text");
    //  Later times, and with one ticket only.
    const Run later = run(pages_of(0), 1, 0, true);
    check(boarded(later, 4), "a later time: the question, the two menus, the two pages of the departure");
    check(boarded(run(pages_of(1), 1, 0, true), 6), "with one ticket's text");
    //  The game misses a press now and then.
    check(boarded(run(pages_of(2), 1, 3, true), 8), "every third A missed by the game");
    check(boarded(run(pages_of(0), 0, 2, true), 4), "every second A missed by the game");
    //  The text box not made out for a moment, at any time of the talk
    //  (also after the fourth press, when the talk could be over): not
    //  taken for its end, and no A without a text box.
    bool blinks_fine = true;
    int blinks = 0;
    for (int tickets = 0; tickets <= 2; tickets += 2){
        for (int at = 0; at < 30; at++){
            for (int looks = 1; looks < AutoStoryFerryTalk::LOOKS_TO_LEAVE; looks++){
                blinks++;
                blinks_fine &= boarded(run(pages_of(tickets), 1, 0, true, at, looks), (size_t)(4 + 2 * tickets));
            }
        }
    }
    check(blinks_fine, "the text box not made out for up to three looks, at any time of the talk");
    //  No text at all: an error, without a press.
    const Run nothing = run({}, 0, 0, true);
    check(
        nothing.end == Act::NO_TEXT && nothing.presses == 0 && nothing.looks == AutoStoryFerryTalk::LOOKS_FOR_TEXT,
        "no text box at all"
    );
    //  A talk shorter than a departure ("The ship set sail."): over, but
    //  only after a longer wait, and marked as too short.
    const Run brief = run({NO_ARROW}, 0, 0, true);
    check(
        brief.end == Act::LEFT && !brief.long_enough && !brief.pressed_at_nothing &&
        brief.looks >= AutoStoryFerryTalk::LOOKS_TO_LEAVE_UNSURE,
        "a talk of one page"
    );
    //  Another row than the first: only the page with the arrow gets A,
    //  the menus are for the reading.
    const Run other_row = run(pages_of(2), 0, 0, false);
    check(
        other_row.end == Act::WAIT && other_row.presses == 1 && other_row.pages_done == 1,
        "another row than the first: no A on a page without the arrow"
    );

    logger.log(
        "Auto Story test: the sailor at the pier of Vermilion City (his pages and menus pressed through without "
        "reading them: the first time with both tickets' texts in " + std::to_string(first.presses) +
        " presses, slow text in " + std::to_string(slow.presses) + ", later times in " +
        std::to_string(later.presses) + "; presses missed by the game; the text box not made out for a "
        "moment, " + std::to_string(blinks) + " ways; no text at all): " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The FRLG AutoStory over open water, where the video cannot count the
//  tiles: a run that ends where the way is shut (AutoStoryBump), played
//  against a line of water and land with a wall at its end, and the water
//  between Five Island and Resort Gorgeous in the story's data.
int check_bump(Logger& logger){
    using namespace NintendoSwitch;
    using namespace NintendoSwitch::PokemonFRLG;
    using AutoStoryBump::Act;
    using AutoStoryBump::Seen;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Auto Story test: failed: ") + what, COLOR_RED);
        }
    };

    struct Trip{
        Act end = Act::PART;
        int at = 0;         //  tiles from the start
        int inputs = 0;
    };
    //  "water" tiles of water, then "land" tiles of land (the first of them
    //  the shore), then what shuts the way. An input is timed for the
    //  water: on land it gets half as far, and the jump onto the shore
    //  takes as long as three tiles of water. "short_by": how many tiles
    //  the first input falls short (the game standing still on the way).
    //  "battle_at": a wild battle stops an input there (-1: none). "blind":
    //  tries at the end at which the video sees no movement without being
    //  sure of it. "waves": at the end, the video takes the waves for
    //  movement every time.
    auto travel = [&](
        int water, int land, int planned, int short_by, int battle_at, int blind, bool waves = false
    ){
        Trip trip;
        const int end = water + land;
        AutoStoryBump::Run run;
        Act act = AutoStoryBump::first(run, planned);
        bool battle_done = battle_at < 0;
        bool first_input = true;
        while (act == Act::WHOLE || act == Act::PART){
            trip.inputs++;
            //  In half tiles of water.
            int budget = 2 * (act == Act::WHOLE ? planned : AutoStoryBump::MORE_TILES);
            if (first_input){
                budget -= 2 * short_by;
                first_input = false;
            }
            const int from = trip.at;
            bool stopped = false;
            while (budget > 0 && trip.at < end){
                //  A step that has begun is finished.
                budget -= trip.at < water ? 2 : (trip.at == water && water > 0 ? 6 : 4);
                trip.at++;
                if (!battle_done && trip.at >= battle_at){
                    battle_done = true;
                    stopped = true;
                    break;
                }
            }
            Seen seen = Seen::MOVED;
            if (stopped){
                seen = Seen::STOPPED;
            }else if (trip.at == from && !waves){
                seen = blind > 0 ? Seen::STILL : Seen::STOOD;
                blind -= blind > 0 ? 1 : 0;
            }
            act = AutoStoryBump::next(run, seen);
        }
        trip.end = act;
        return trip;
    };
    auto arrived = [](const Trip& trip, int end){
        return trip.end == Act::DONE && trip.at == end;
    };

    //  Up the channel: 29 tiles of water to a rock. As timed, one short
    //  (what the run of 30 was each time), three short.
    const Trip channel = travel(29, 0, 29, 1, -1, 0);
    check(arrived(travel(29, 0, 29, 0, -1, 0), 29), "29 tiles of water to a rock, as timed");
    check(arrived(channel, 29), "the same with the first input one tile short");
    check(arrived(travel(29, 0, 29, 3, -1, 0), 29), "the same with it three tiles short");
    //  Along the row to the beach and over it: 16 of water, the shore, 6 of
    //  land. And down to Five Island: 30 of water, the shore, 9 of land.
    const Trip beach = travel(16, 7, 23, 1, -1, 0);
    check(arrived(beach, 23), "16 tiles of water, the shore and 6 tiles of land");
    check(arrived(travel(30, 10, 40, 1, -1, 0), 40), "30 tiles of water, the shore and 9 tiles of land");
    //  A wild battle anywhere on the way, and the first input short by up
    //  to two tiles: there every time, never before the end.
    bool all_arrive = true;
    int ways = 0;
    for (int short_by = 0; short_by <= 2; short_by++){
        for (int battle_at = 0; battle_at <= 40; battle_at++){
            ways += 3;
            all_arrive &= arrived(travel(29, 0, 29, short_by, battle_at <= 29 ? battle_at : -1, 0), 29);
            all_arrive &= arrived(travel(16, 7, 23, short_by, battle_at <= 23 ? battle_at : -1, 0), 23);
            all_arrive &= arrived(travel(30, 10, 40, short_by, battle_at, 0), 40);
        }
    }
    check(all_arrive, "a wild battle anywhere on the way, the first input up to two tiles short");
    //  The video not sure at the end: once, and never (the waves): there
    //  all the same, a few inputs later.
    const Trip unsure = travel(29, 0, 29, 1, -1, 1);
    const Trip never_sure = travel(29, 0, 29, 1, -1, 1000);
    check(arrived(unsure, 29) && unsure.inputs == channel.inputs + 1, "the video not sure at the end once");
    check(
        arrived(never_sure, 29) && never_sure.inputs == channel.inputs + AutoStoryBump::STILL_TO_END - AutoStoryBump::SURE_TO_END,
        "the video never sure at the end"
    );
    //  The waves taken for movement at every input at the end: there all the
    //  same, because the inputs are long enough. Over water, with land at
    //  the end, and with land all the way.
    bool waves_arrive = true;
    int most_inputs = 0;
    for (int short_by = 0; short_by <= 3; short_by++){
        for (int battle_at = -1; battle_at <= 40; battle_at++){
            for (const auto& [water, land] : {
                std::pair<int, int>{29, 0}, {16, 7}, {30, 10}, {0, 16}, {0, 29}, {0, 40}
            }){
                const Trip trip = travel(
                    water, land, water + land, short_by, battle_at <= water + land ? battle_at : -1, 0, true
                );
                waves_arrive &= arrived(trip, water + land);
                most_inputs = std::max(most_inputs, trip.inputs);
            }
        }
    }
    check(waves_arrive, "the waves taken for movement at the end every time");
    //  What the video read at the rock below Resort Gorgeous on 20 and 23
    //  December 2026 (S: the player stands, s: no movement seen, M:
    //  movement). The player was there from the third input on at the
    //  latest; after 40 the run failed.
    int log_inputs = 0;
    for (const std::string readings : {
        "MMMsMMsMSssMMSMMMSMssMSssMsssMsMSMssMSMs",
        "MMsMSsMsMsMMMsssMSMMsMsMsMsMSsMsMSsMssMM",
    }){
        AutoStoryBump::Run run;
        Act act = AutoStoryBump::first(run, 29);
        int inputs = 0;
        while ((act == Act::WHOLE || act == Act::PART) && inputs < (int)readings.size()){
            const char seen = readings[(size_t)inputs++];
            act = AutoStoryBump::next(run, seen == 'S' ? Seen::STOOD : (seen == 's' ? Seen::STILL : Seen::MOVED));
        }
        check(act == Act::DONE && run.by_time && inputs <= 8, "the readings at the rock of December 2026");
        log_inputs = std::max(log_inputs, inputs);
    }
    //  The way shut from the start (not on the water): an error, not an arrival.
    check(travel(0, 0, 29, 0, -1, 0).end == Act::SHUT, "the way shut from the start");

    //  The story's data: the water between Five Island and Resort Gorgeous
    //  is crossed by such runs only (four a round trip: up the channel,
    //  along the row to the beach, back along the row, down the channel),
    //  each the last run of its leg; no other run over water there is
    //  longer than a few tiles.
    const StoryScript& script = AutoStoryData::story_CHARMANDER();
    int money_bumps = 0;
    int stones_bumps = 0;
    int cave_bumps = 0;
    //  ... and the laps for the POKeDEX off Five Island (build 32): up the
    //  same channel and down the column next to it.
    int lap_bumps = 0;
    bool bumps_last = true;
    int longest_other = 0;
    for (size_t s = 0; s < script.segment_count; s++){
        const StorySegment& segment = script.segments[s];
        //  The prize money for the Ultra Balls of the three legendaries of
        //  the Sevii Islands (build 54): the same way to Lady Gillian twice
        //  each, so they count as money trips too.
        const std::string segment_id = segment.id;
        const bool money =
            segment_id.find("_MONEY") != std::string::npos ||
            segment_id.find("_HO_OH") != std::string::npos ||
            segment_id.find("_LUGIA") != std::string::npos ||
            segment_id.find("_DEOXYS") != std::string::npos ||
            segment_id.find("_PORYGON") != std::string::npos ||
            segment_id.find("_VITAMINS") != std::string::npos;
        //  The prize money for the evolution stones (build 35): the same
        //  way to Lady Gillian, once (and once more in build 54).
        const bool stones = segment_id.find("_STONES") != std::string::npos;
        for (size_t k = 0; k < segment.step_count; k++){
            const StoryStep& step = script.step(segment, k);
            if (step.type != StepType::WALK || step.leg < 0){
                continue;
            }
            const StoryLeg& leg = script.leg(step.leg);
            const StoryRun* runs = script.leg_runs(leg);
            //  ... and the way to the Lax Incense in the Lost Cave for the
            //  Wynaut egg (build 54): the same water once more.
            const bool cave =
                std::string(leg.name).find("LostCave") != std::string::npos ||
                std::string(leg.name).find("LaxIncense") != std::string::npos;
            const bool lap = std::string(leg.name).rfind("SurfFiveIsland", 0) == 0;
            for (uint16_t r = 0; r < leg.run_count; r++){
                if (runs[r].kind == RunKind::SURF_BUMP){
                    money_bumps += money ? 1 : 0;
                    stones_bumps += stones ? 1 : 0;
                    cave_bumps += cave ? 1 : 0;
                    lap_bumps += lap ? 1 : 0;
                    bumps_last &= r + 1 == leg.run_count && (money || stones || cave || lap);
                }else if (money && (runs[r].kind == RunKind::SURF || runs[r].kind == RunKind::SURF_CHECKED)){
                    longest_other = std::max(longest_other, (int)runs[r].count);
                }
            }
        }
    }
    //  (4 such runs to a round of Lady Gillian: 17 rounds since build 62, 18 before: the last trip of
    //  the PORYGON money is one round.)
    check(
        money_bumps == 68 && stones_bumps == 8 && bumps_last && longest_other <= 4,
        "the money trips in the story's data: the water to Resort Gorgeous and back"
    );
    check(cave_bumps == 12 && lap_bumps == 4, "the Lost Cave and the laps off Five Island in the story's data: the same water");

    logger.log(
        "Auto Story test: runs that end where the way is shut (over open water the video cannot count tiles: "
        "up the channel in " + std::to_string(channel.inputs) + " inputs with the first one a tile short, "
        "onto the beach in " + std::to_string(beach.inputs) + "; " + std::to_string(ways) +
        " ways with a wild battle on the way; the video not sure at the end, the way shut from the start; "
        "the waves taken for movement: there after at most " + std::to_string(most_inputs) +
        " inputs, with the readings of December 2026 after " + std::to_string(log_inputs) + "; "
        "in the story's data " + std::to_string(money_bumps) + " such runs on the money trip, " +
        std::to_string(cave_bumps) + " to the Lost Cave, " + std::to_string(lap_bumps) + " on the laps off Five Island): " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The FRLG AutoStory over rock stairs (AutoStorySlowSteps): a step up from
//  them or down onto them takes 23 frames, not 16. The marks of the route's
//  data, the timing of an input over them against the game's own steps, and
//  the walk to the grass at the Canyon Entrance.
int check_slow_steps(Logger& logger){
    using namespace NintendoSwitch;
    using namespace NintendoSwitch::PokemonFRLG;
    namespace Slow = AutoStorySlowSteps;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Auto Story test: failed: ") + what, COLOR_RED);
        }
    };
    auto bit = [](int step){ return (uint64_t)1 << step; };

    //  The marks.
    const uint64_t marks = bit(1) | bit(28) | bit(63);
    check(
        Slow::is_slow(marks, 1) && Slow::is_slow(marks, 63) && !Slow::is_slow(marks, 0) &&
        !Slow::is_slow(marks, 64) && !Slow::is_slow(marks, -1),
        "a step is marked or not"
    );
    check(
        Slow::slow_steps(marks, 0, 40) == 2 && Slow::slow_steps(marks, 2, 26) == 0 &&
        Slow::slow_steps(marks, 28, 1) == 1 && Slow::slow_steps(marks, 0, 100) == 3,
        "how many steps of a part of a run are slow"
    );
    check(
        Slow::from_step(marks, 28) == (bit(0) | bit(35)) && Slow::from_step(marks, 64) == 0 &&
        Slow::from_step(marks, 0) == marks,
        "the marks of a run from one of its steps on"
    );
    uint64_t joined = 0;
    check(
        Slow::join(bit(1), 2, bit(0), 1, joined) && joined == (bit(1) | bit(2)),
        "two runs walked as one keep their marks"
    );
    check(Slow::join(marks, 70, 0, 30, joined) && joined == marks, "a run without marks joins any run");
    check(!Slow::join(0, 60, bit(5), 10, joined), "marks that do not fit behind the first run: not joined");

    //  The timing, in the game's terms: a step starts when the one before
    //  it is over and the input is still held. An input for "moves" steps
    //  from step "first" of a run on makes just those, with "slack" frames
    //  to spare either way; the player turned first (8 frames) or not.
    auto lands = [&](uint64_t slow, int first, int moves, double slack){
        const int on_stairs = Slow::slow_steps(slow, first, moves);
        for (int turned = 0; turned <= 1; turned++){
            const double turn = turned * 8.0;
            const double hold = Slow::hold_frames(turn, Slow::STEP_FRAMES, moves, on_stairs);
            if (Slow::steps_made(slow, first, turn, hold - slack) != moves ||
                Slow::steps_made(slow, first, turn, hold + slack) != moves
            ){
                return false;
            }
        }
        return true;
    };
    auto lands_from_anywhere = [&](uint64_t slow, int count){
        for (int first = 0; first < count; first++){
            if (!lands(slow, first, count - first, 7)){
                return false;
            }
        }
        return true;
    };
    bool one_stair = true;
    for (int at = 0; at < 19; at++){
        one_stair &= lands_from_anywhere(bit(at), 19);
    }
    check(one_stair, "a run of 19 with one step on stairs, wherever it is: 7 frames to spare either way");
    //  (Mt. Ember, down from the summit: six of 18.)
    const uint64_t ember = bit(4) | bit(5) | bit(10) | bit(11) | bit(14) | bit(15);
    check(lands_from_anywhere(ember, 18), "a run of 18 with six steps on stairs, and what is left of it after a stop");
    //  Which way the player faces not known: the input allows for half a
    //  turn (4 frames), the game takes none or 8.
    bool unknown_facing = true;
    for (int game_turn = 0; game_turn <= 8; game_turn += 8){
        const double hold = Slow::hold_frames(4, Slow::STEP_FRAMES, 18, 6);
        unknown_facing &= Slow::steps_made(ember, 0, game_turn, hold - 3) == 18;
        unknown_facing &= Slow::steps_made(ember, 0, game_turn, hold + 3) == 18;
    }
    check(unknown_facing, "the same with the facing not known");
    //  Timed without the stairs, as before: one step of 19 on stairs and
    //  three frames lost at a map border, a tile short (the walk to the
    //  Canyon Entrance); two steps, a tile short without a border (Nugget
    //  Bridge); four, two tiles (Victory Road).
    const double stall = 3;
    check(
        Slow::steps_made(bit(7), 0, 8 + stall, Slow::hold_frames(8, Slow::STEP_FRAMES, 19, 0)) == 18 &&
        Slow::steps_made(bit(7), 0, 8 + stall, Slow::hold_frames(8, Slow::STEP_FRAMES, 19, 1)) == 19,
        "one step on stairs and a map border: a tile short as it was timed, there with the stairs counted"
    );
    check(
        Slow::steps_made(bit(8) | bit(35), 0, 0, Slow::hold_frames(0, Slow::STEP_FRAMES, 37, 0)) == 36 &&
        Slow::steps_made(bit(2) | bit(4) | bit(6) | bit(8), 0, 8, Slow::hold_frames(8, Slow::STEP_FRAMES, 15, 0)) == 13,
        "two and four steps on stairs as they were timed: one and two tiles short"
    );

    //  The route's data, all three starters: marks on walking runs only,
    //  inside the run, and every marked run lands on its tile from any of
    //  its steps on.
    struct Counts{
        int runs = 0;
        int steps = 0;
    };
    auto walked = [](RunKind kind){
        return kind == RunKind::WALK || kind == RunKind::CHECKED || kind == RunKind::CHECKED_TRAINER ||
            kind == RunKind::APPROACH || kind == RunKind::BACK;
    };
    bool marks_fine = true;
    bool all_land = true;
    auto count_marks = [&](const StoryScript& script){
        Counts counts;
        for (size_t i = 0; i < script.leg_count; i++){
            const StoryLeg& leg = script.legs[i];
            const StoryRun* runs = script.leg_runs(leg);
            for (uint16_t r = 0; r < leg.run_count; r++){
                const StoryRun& run = runs[r];
                if (run.slow == 0){
                    continue;
                }
                counts.runs++;
                counts.steps += Slow::slow_steps(run.slow, 0, Slow::BITS);
                marks_fine &= walked(run.kind) && run.count <= Slow::BITS &&
                    Slow::slow_steps(run.slow, 0, run.count) == Slow::slow_steps(run.slow, 0, Slow::BITS) &&
                    (run.direction == DPAD_UP || run.direction == DPAD_DOWN);
                all_land &= lands_from_anywhere(run.slow, run.count);
            }
        }
        return counts;
    };
    const Counts bulbasaur = count_marks(AutoStoryData::story_BULBASAUR());
    const Counts squirtle = count_marks(AutoStoryData::story_SQUIRTLE());
    const Counts charmander = count_marks(AutoStoryData::story_CHARMANDER());
    check(
        bulbasaur.runs > 0 && squirtle.runs > 0 && charmander.runs > 0 && marks_fine,
        "the route's data: steps on stairs are marked on runs up and down that are walked, inside the run"
    );
    check(all_land, "the route's data: every run over stairs lands on its tile");

    //  The walk from the Pokemon Center of Seven Island to the grass at the
    //  Canyon Entrance: the run of 19 down, its eighth step onto the stairs
    //  at (8, 14); and the way back, 21 up, the twelfth step off them.
    const StoryScript& script = AutoStoryData::story_CHARMANDER();
    uint64_t to_grass = 0;
    uint64_t to_nurse = 0;
    for (size_t i = 0; i < script.leg_count; i++){
        const StoryLeg& leg = script.legs[i];
        const std::string name = leg.name;
        const StoryRun* runs = script.leg_runs(leg);
        for (uint16_t r = 0; r < leg.run_count; r++){
            if (name == "CollectCanyonEntrance_ToGrass_1" && runs[r].direction == DPAD_DOWN && runs[r].count == 19){
                to_grass = runs[r].slow;
            }
            if (name == "CollectCanyonEntrance_BackToNurse" && runs[r].direction == DPAD_UP && runs[r].count == 21){
                to_nurse = runs[r].slow;
            }
        }
    }
    check(to_grass == bit(7) && to_nurse == bit(11), "the stairs south of Seven Island in the walk to the Canyon Entrance and back");

    logger.log(
        "Auto Story test: rock stairs in the timing of a walk (a step up from them or down onto them takes 23 "
        "frames, not 16: marked in the route's data on " + std::to_string(bulbasaur.runs) + ", " +
        std::to_string(squirtle.runs) + " and " + std::to_string(charmander.runs) +
        " runs for the three starters, " + std::to_string(bulbasaur.steps) + ", " + std::to_string(squirtle.steps) +
        " and " + std::to_string(charmander.steps) + " steps; each of those runs lands on its tile with 7 "
        "frames to spare, from any of its steps on; as it was timed before, a tile short): " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The FRLG AutoStory's look after a run that stopped
//  (AutoStoryScroll::tile_offset_along()): a part of the screen that differs
//  from before the run (a box over the top of it) makes the look unclear,
//  but where the best offset still stands far out it tells how far the run
//  got (Route 10 after Zapdos, 13 December 2026: "(-2, 0) tiles, mismatch
//  15.0, margin 30.4 - unclear", a run of 2 taken as none and walked again,
//  2 tiles too far). A picture of somewhere else, or ground that looks the
//  same a tile further, must still not tell.
int check_look_after_stop(Logger& logger){
    using namespace NintendoSwitch::PokemonFRLG;
    using AutoStoryScroll::Screen;
    using AutoStoryScroll::TileOffset;
    const int W = AutoStoryScroll::SCREEN_WIDTH;
    const int H = AutoStoryScroll::SCREEN_HEIGHT;
    const int T = AutoStoryScroll::TILE_PIXELS;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Auto Story test: failed: " + what, COLOR_RED);
        }
    };
    struct Dice{
        uint32_t state;
        int below(int n){
            state = state * 1664525u + 1013904223u;
            return (int)((state >> 8) % (uint32_t)n);
        }
    };
    //  A map of 40 x 30 tiles of 6 kinds, each kind its own pattern of
    //  pixels; "plain": one kind only.
    const int MAP_W = 40 * T;
    const int MAP_H = 30 * T;
    auto make_map = [&](uint32_t seed, bool plain){
        Dice dice{seed};
        std::vector<uint8_t> kinds(6 * T * T);
        for (size_t i = 0; i < kinds.size(); i++){
            kinds[i] = (uint8_t)(40 + 30 * (int)(i / (T * T)) + dice.below(40));
        }
        std::vector<int> kind(40 * 30);
        for (int& k : kind){
            k = plain ? 0 : dice.below(6);
        }
        std::vector<uint8_t> map((size_t)(MAP_W * MAP_H));
        for (int y = 0; y < MAP_H; y++){
            for (int x = 0; x < MAP_W; x++){
                const int k = kind[(size_t)((y / T) * 40 + x / T)];
                map[(size_t)(y * MAP_W + x)] = kinds[(size_t)(k * T * T + (y % T) * T + x % T)];
            }
        }
        return map;
    };
    //  The screen with its top left at (left, top) of the map; a box of
    //  "box_w" x "box_h" at the top left of the screen covers the map.
    auto draw = [&](Screen& screen, const std::vector<uint8_t>& map, int left, int top, int box_w, int box_h, Dice& noise){
        for (int y = 0; y < H; y++){
            for (int x = 0; x < W; x++){
                int v = map[(size_t)((top + y) * MAP_W + left + x)];
                if (x < box_w && y < box_h){
                    v = (x / 4 + y / 4) % 2 == 0 ? 230 : 10;
                }
                v += noise.below(3) - 1;
                screen.pixels[(size_t)(y * W + x)] = (uint8_t)std::min(255, std::max(0, v));
            }
        }
    };

    Dice noise{7};
    const std::vector<uint8_t> map = make_map(11, false);
    Screen before;
    draw(before, map, 10 * T, 8 * T, 0, 0, noise);

    //  2 tiles to the left, with a box over a third of the screen.
    {
        Screen after;
        draw(after, map, 8 * T, 8 * T, 200, 64, noise);
        const TileOffset offset = AutoStoryScroll::tile_offset_along(before, after, -1, 0, 3);
        logger.log("Auto Story test: look after a stop, 2 tiles left with a box over the screen: " + offset.summary());
        check(offset.x == -2 && offset.y == 0, "the look after the stop did not find the 2 tiles (" + offset.summary() + ")");
        check(!offset.clear, "the box was meant to make the look unclear (" + offset.summary() + ")");
        check(offset.likely, "the look did not stand out with a box over part of the screen (" + offset.summary() + ")");
    }
    //  The same without the box: clear.
    {
        Screen after;
        draw(after, map, 8 * T, 8 * T, 0, 0, noise);
        const TileOffset offset = AutoStoryScroll::tile_offset_along(before, after, -1, 0, 3);
        check(offset.x == -2 && offset.clear && offset.likely, "the look without a box (" + offset.summary() + ")");
    }
    //  Somewhere else altogether: no offset may stand out.
    {
        const std::vector<uint8_t> other = make_map(12345, false);
        Screen after;
        draw(after, other, 8 * T, 8 * T, 0, 0, noise);
        const TileOffset offset = AutoStoryScroll::tile_offset_along(before, after, -1, 0, 3);
        check(!offset.likely, "a picture of somewhere else stood out (" + offset.summary() + ")");
    }
    //  Ground that looks the same a tile further: no telling.
    {
        const std::vector<uint8_t> plain = make_map(21, true);
        Screen key;
        Screen after;
        draw(key, plain, 10 * T, 8 * T, 0, 0, noise);
        draw(after, plain, 8 * T, 8 * T, 200, 64, noise);
        const TileOffset offset = AutoStoryScroll::tile_offset_along(key, after, -1, 0, 3);
        check(!offset.likely, "plain ground stood out (" + offset.summary() + ")");
    }
    //  The numbers of that log, and ones that do not tell.
    check(AutoStoryScroll::likely_offset(15.0, 30.4) && AutoStoryScroll::likely_offset(14.7, 30.3), "Route 10's look");
    check(!AutoStoryScroll::likely_offset(15.0, 12.0), "a small margin");
    check(!AutoStoryScroll::likely_offset(25.0, 45.0), "a high mismatch");
    check(!AutoStoryScroll::likely_offset(18.0, 22.0), "a margin under 1.5 times the mismatch");

    logger.log(
        "Auto Story test: the look after a stop with part of the screen changed: " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  Where the player stands, by the map (AutoStoryPlace): the count of the
//  tiles can be off, the map tells. The screens are drawn from the map data
//  itself, darker and with noise and people on them.
int check_place(Logger& logger){
    using namespace NintendoSwitch::PokemonFRLG;
    using AutoStoryPlace::CELLS_X;
    using AutoStoryPlace::CELLS_Y;
    using AutoStoryPlace::CELL_PIXELS;
    using AutoStoryPlace::Place;
    using AutoStoryScroll::Screen;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Auto Story test: failed: " + what, COLOR_RED);
        }
    };
    uint32_t dice = 7;
    auto below = [&](int n){
        dice = dice * 1664525u + 1013904223u;
        return (int)((dice >> 8) % (uint32_t)n);
    };
    //  The screen with the player on (x, y): the player, "people" others.
    auto draw = [&](Screen& screen, const std::string& map, int x, int y, int people){
        int16_t cells[CELLS_X * CELLS_Y];
        if (!AutoStoryPlace::view_from(cells, map, x, y)){
            return false;
        }
        auto person = [&](int cell_x, int cell_y){
            for (int cy = cell_y; cy < cell_y + 3; cy++){
                for (int cx = cell_x; cx < cell_x + 2; cx++){
                    cells[cy * CELLS_X + cx] = (int16_t)(60 + below(120));
                }
            }
        };
        person(14, 8);
        for (int i = 0; i < people; i++){
            person(below(CELLS_X - 1), below(CELLS_Y - 2));
        }
        for (int py = 0; py < AutoStoryScroll::SCREEN_HEIGHT; py++){
            for (int px = 0; px < AutoStoryScroll::SCREEN_WIDTH; px++){
                const int cell = cells[(py / CELL_PIXELS) * CELLS_X + px / CELL_PIXELS];
                const int v = std::max(0, cell) * 8 / 10 + 20 + below(21) - 10;
                screen.pixels[(size_t)(py * AutoStoryScroll::SCREEN_WIDTH + px)] = (uint8_t)std::min(255, std::max(0, v));
            }
        }
        return true;
    };

    struct Case{
        const char* what;
        const char* map;
        int x;          //  where the route expects the player
        int y;
        int off_x;      //  where the player is, from there
        int off_y;
    };
    const Case CASES[] = {
        {"Route 10, above the gap in the fence, 2 tiles too far", "Route 10", 5, 4, -2, 0},
        {"Route 10, above the gap in the fence, 2 tiles short", "Route 10", 5, 4, 2, 0},
        {"Mt. Moon, a row too high", "Mt Moon 1F", 18, 9, 0, -1},
        {"Mt. Moon, at the right place", "Mt Moon 1F", 18, 9, 0, 0},
        {"a Pokemon Center, a tile beside the nurse", "Celadon City Pokemon Center 1F", 7, 4, 1, 0},
    };
    for (const Case& c : CASES){
        Screen screen;
        if (!draw(screen, c.map, c.x + c.off_x, c.y + c.off_y, 4)){
            check(false, std::string("no such map: ") + c.map);
            continue;
        }
        const Place place = AutoStoryPlace::find_place(screen, c.map, c.x, c.y);
        logger.log(std::string("Auto Story test: place on the map, ") + c.what + ": " + place.summary());
        check(
            place.clear && place.x == c.off_x && place.y == c.off_y,
            std::string("the place on the map, ") + c.what + " (" + place.summary() + ")"
        );
    }

    //  Pictures that must not tell: another place (more than the reach away),
    //  a map that is not there, a black screen.
    {
        Screen screen;
        check(draw(screen, "Mt Moon 1F", 18, 9, 0), "the picture of Mt. Moon");
        Place place = AutoStoryPlace::find_place(screen, "Route 10", 5, 4);
        check(!place.clear, "Mt. Moon passed for Route 10 (" + place.summary() + ")");
        place = AutoStoryPlace::find_place(screen, "Mt Moon 1F", 35, 10);
        check(!place.clear, "another part of Mt. Moon passed for this one (" + place.summary() + ")");
        place = AutoStoryPlace::find_place(screen, "No such map", 5, 4);
        check(!place.known && !place.clear, "a map that is not there");
        const Screen black;
        place = AutoStoryPlace::find_place(black, "Mt Moon 1F", 18, 9);
        check(!place.clear, "a black screen passed for Mt. Moon (" + place.summary() + ")");
    }

    //  In front of the nurse, where the player is after a lost battle: every
    //  Pokemon Center of the route, with people in it. (23 December 2026:
    //  AGATHA won, the text of it was read wrong, and the program saved there
    //  and went on to LANCE.)
    {
        using AutoStoryPlace::Nurse;
        auto nurse_at = [&](const std::string& map, int x, int y, int people){
            Screen screen;
            check(draw(screen, map, x, y, people), "no such map: " + map);
            return AutoStoryPlace::nurse_after_loss(screen);
        };
        std::set<std::string> centers;
        for (const StoryScript* script : {
            &AutoStoryData::story_BULBASAUR(), &AutoStoryData::story_SQUIRTLE(), &AutoStoryData::story_CHARMANDER()
        }){
            for (size_t i = 0; i < script->map_name_count; i++){
                const std::string map = script->map_names[i];
                if (map.find(" Pokemon Center 1F") != std::string::npos){
                    centers.insert(map);
                }
            }
        }
        for (const std::string& map : centers){
            const bool indigo = map.rfind("Indigo Plateau", 0) == 0;
            const bool one = map.rfind("One Island", 0) == 0;
            const int x = indigo ? 13 : one ? 5 : 7;
            const int y = indigo ? 12 : 4;
            const Nurse nurse = indigo ? Nurse::INDIGO_PLATEAU : one ? Nurse::ONE_ISLAND : Nurse::POKEMON_CENTER;
            check(nurse_at(map, x, y, 0) == nurse && nurse_at(map, x, y, 3) == nurse, "in front of the nurse: " + map);
            check(
                nurse_at(map, x, y + 2, 0) == Nurse::NONE && nurse_at(map, x - 1, y, 0) == Nurse::NONE,
                "not in front of the nurse: " + map
            );
        }
        check(centers.size() >= 12, "Pokemon Centers on the route: " + std::to_string(centers.size()));
        //  Where battles end.
        for (const Case& c : {
            Case{"LORELEI", "Pokemon League Loreleis Room", 6, 6, 0, 0},
            Case{"BRUNO", "Pokemon League Brunos Room", 6, 6, 0, 0},
            Case{"AGATHA", "Pokemon League Agathas Room", 6, 6, 0, 0},
            Case{"LANCE", "Pokemon League Lances Room", 6, 9, 0, 0},
            Case{"BROCK", "Pewter City Gym", 6, 6, 0, 0},
            Case{"BLAINE", "Cinnabar Island Gym", 5, 5, 0, 0},
            Case{"GIOVANNI", "Viridian City Gym", 2, 3, 0, 0},
            Case{"Mt. Moon", "Mt Moon 1F", 18, 9, 0, 0},
            Case{"Route 10", "Route 10", 5, 4, 0, 0},
        }){
            check(nurse_at(c.map, c.x, c.y, 2) == Nurse::NONE, std::string("no nurse: ") + c.what);
        }
        check(AutoStoryPlace::nurse_after_loss(Screen()) == Nurse::NONE, "no nurse on a black screen");
    }

    //  The steps in the rooms of the League, for the save that was made after
    //  such a loss: all of them, and no step that starts anywhere else.
    for (const StoryScript* script : {
        &AutoStoryData::story_BULBASAUR(), &AutoStoryData::story_SQUIRTLE(), &AutoStoryData::story_CHARMANDER()
    }){
        int leagues = 0;
        for (size_t s = 0; s < script->segment_count; s++){
            const StorySegment& segment = script->segments[s];
            bool battle = false;
            int walks = 0;
            for (size_t k = 0; k < segment.step_count; k++){
                const StoryStep& step = script->step(segment, k);
                if (step.type == StepType::WALK && step.leg >= 0){
                    const std::string map = script->map_names[script->leg(step.leg).start_map];
                    const bool rooms = map.rfind("Pokemon League ", 0) == 0;
                    const bool champion = std::string(segment.id).find("_CHAMPION") != std::string::npos;
                    check(
                        story_in_league_rooms(*script, segment, k) == (rooms && (battle || champion)),
                        std::string("the rooms of the League: ") + segment.id + " step " + std::to_string(k + 1) + " (" + map + ")"
                    );
                    walks += rooms ? 1 : 0;
                }
                battle |= step.type == StepType::BATTLE;
            }
            leagues += walks > 0 ? 1 : 0;
        }
        //  C10, C13 (three), C15: two segments each; 28 rounds for experience.
        check(leagues == 2 + 6 + 2 + 28, "the segments with a League: " + std::to_string(leagues));
    }

    //  Every map a leg starts on is in the map data, under the same name.
    for (const StoryScript* script : {
        &AutoStoryData::story_BULBASAUR(), &AutoStoryData::story_SQUIRTLE(), &AutoStoryData::story_CHARMANDER()
    }){
        for (size_t i = 0; i < script->map_name_count; i++){
            int16_t cells[CELLS_X * CELLS_Y];
            check(
                AutoStoryPlace::view_from(cells, script->map_names[i], 0, 0),
                std::string("not in the map data: ") + script->map_names[i]
            );
        }
    }

    logger.log(
        "Auto Story test: the player's place on the map: " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  Where the FRLG AutoStory runs from wild battles to keep the lead's HP for the
//  trainers ahead: Viridian Forest and Mt. Moon with BULBASAUR and SQUIRTLE, and
//  up to a battle that was lost.
int check_spare_hp(Logger& logger){
    using namespace NintendoSwitch::PokemonFRLG;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Auto Story saving HP: " + what, COLOR_RED);
        }
    };

    struct Story{
        const char* starter;
        const StoryScript& script;
        bool hard;
    };
    for (const Story& story : {
        Story{"BULBASAUR",  AutoStoryData::story_BULBASAUR(),  true},
        Story{"SQUIRTLE",   AutoStoryData::story_SQUIRTLE(),   true},
        Story{"CHARMANDER", AutoStoryData::story_CHARMANDER(), false},
    }){
        const std::string starter = story.starter;
        const StoryScript& script = story.script;
        int found = 0;
        for (size_t s = 0; s < script.segment_count; s++){
            const StorySegment& segment = script.segments[s];
            const bool way = std::string(segment.id) == "C1_03_VIRIDIAN_FOREST" ||
                std::string(segment.id) == "C2_02_MT_MOON";
            found += way ? 1 : 0;
            //  Up to the last trainer in there, and nowhere else.
            size_t last = (size_t)-1;
            for (size_t k = 0; way && story.hard && k < segment.step_count; k++){
                if (script.step(segment, k).type == StepType::BATTLE){
                    last = k;
                }
            }
            check(!way || !story.hard || last != (size_t)-1, starter + ": there are trainers in " + segment.id);
            for (size_t k = 0; k < segment.step_count; k++){
                const bool expected = last != (size_t)-1 && k <= last;
                check(
                    story_hard_way(script, segment, k, starter) == expected,
                    starter + ": " + segment.id + " step " + std::to_string(k + 1)
                );
                //  No Pokemon Center before the last trainer: the wild battles
                //  are run from all the way.
                check(
                    !expected || script.step(segment, k).type != StepType::HEAL,
                    starter + ": healed in " + segment.id + ", step " + std::to_string(k + 1)
                );
            }
        }
        check(found == 2, starter + ": the story goes through Viridian Forest and Mt. Moon");

        //  Three POTIONs of the Mart in Pewter City (its second item), after
        //  BROCK and before the first trainers on the way to Mt. Moon, and
        //  three SUPER POTIONs of the one in Cerulean City (its second item
        //  too) before the rival there and of the one in Vermilion City (the
        //  same) for Rock Tunnel. Bulbasaur and Squirtle also buy three there
        //  for the rival on the S.S. Anne, and eight in Fuchsia City (its third
        //  item) for Koga.
        std::string potions;
        for (size_t s = 0; s < script.segment_count; s++){
            const StorySegment& segment = script.segments[s];
            bool battles = false;
            for (size_t k = 0; k < segment.step_count; k++){
                const StoryStep& step = script.step(segment, k);
                battles |= step.type == StepType::BATTLE;
                const std::string label = step.label == nullptr ? "" : step.label;
                if (step.type == StepType::BUY && (
                    label == "BuyPotions" || label.find("SuperPotions") != std::string::npos ||
                    label.find("HyperPotions") != std::string::npos
                )){
                    potions += std::string(segment.id) + " " + label + " " + std::to_string(step.p0) + " " +
                        std::to_string(step.p1) + (battles ? " late;" : ";");
                }
            }
        }
        check(
            potions ==
                std::string("C2_01_RUNNING_SHOES_ROUTE3 BuyPotions 1 3;C2_04_RIVAL_NUGGET_BRIDGE BuySuperPotions 1 3;") +
                (starter == "CHARMANDER" ? "" : "C3_02_SS_ANNE BuySuperPotionsForSSAnne 1 3;") +
                "C4_01_ROUTE9 BuySuperPotionsForRockTunnel 1 3;" +
                (starter == "CHARMANDER" ? "" : "C6_03_GRIND_KOGA BuySuperPotionsForKoga 2 8;") +
                (starter == "SQUIRTLE" ? "C7_02_SILPH_CARD_KEY BuyHyperPotionsForSilph 1 5;" : ""),
            starter + ": the POTIONs for Mt. Moon, the rival, Rock Tunnel, Koga and Silph Co.: " + potions
        );
    }

    StoryLostBattle lost;
    check(!lost.ahead(0, 0) && !lost.ahead(12, 5), "nothing was lost");
    lost.lost(12, 7);
    check(lost.ahead(12, 0) && lost.ahead(12, 7), "from the save up to the battle");
    check(lost.ahead(11, 40), "from a save in the part before it");
    lost.lost(12, 3);
    check(lost.ahead(12, 7), "a loss before it: still up to the one further on");
    lost.lost(12, 9);
    check(lost.ahead(12, 9), "a loss further on: up to there");
    check(!lost.ahead(12, 10), "past it: over");
    check(!lost.ahead(12, 0), "and forgotten");
    lost.lost(13, 0);
    check(lost.ahead(12, 11) && lost.ahead(13, 0) && !lost.ahead(14, 0), "the next one");

    logger.log(
        "Auto Story test: saving HP for the trainers ahead: " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The FRLG AutoStory's option "Short story": what each training of the three
//  stories asks for with it and without it, the steps that are only for it, the
//  moves the lead keeps, the tries in the League, and the healing items of the
//  League again.
int check_short_story(Logger& logger){
    using namespace NintendoSwitch::PokemonFRLG;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Auto Story short story: " + what, COLOR_RED);
        }
    };

    static const char* const CHANGED_CHARMANDER =
        "GrindRoute21 52>59 without candies;"
        "GrindVictoryRoad_Lapras 58>54 without candies;GrindVictoryRoad 74>78 with candies;";
    static const char* const CHANGED_SQUIRTLE =
        "GrindRoute7 44>45 without candies;GrindMansion2_Lapras 47>50 without candies;"
        "GrindVictoryRoad_Lapras 58>50 without candies;";
    static const char* const CHANGED_BULBASAUR =
        "GrindRoute7 40>42 without candies;GrindRoute15_Eevee 35>42 without candies;"
        "GrindMansion_Lapras 42>45 without candies;GrindMansion2 62>66 without candies;"
        "GrindVictoryRoad_Lapras 58>50 without candies;GrindVictoryRoad 70>78 with candies;";
    for (const StoryScript* script : {
        &AutoStoryData::story_BULBASAUR(), &AutoStoryData::story_SQUIRTLE(), &AutoStoryData::story_CHARMANDER()
    }){
        const bool charmander = script == &AutoStoryData::story_CHARMANDER();
        const bool squirtle = script == &AutoStoryData::story_SQUIRTLE();
        std::string only_short;
        std::string venusaur;
        int elixirs = 0;
        int trainings = 0;
        int skipped = 0;
        int members = 0;
        std::string changed;
        for (size_t s = 0; s < script->segment_count; s++){
            const StorySegment& segment = script->segments[s];
            for (size_t k = 0; k < segment.step_count; k++){
                const StoryStep& step = script->step(segment, k);
                if (step.type == StepType::HEAL_ITEMS && step.p1 == 1){
                    elixirs++;
                }
                //  What Venusaur gets for the Elite Four in the whole story
                //  too, with a save after it at the end of the segment.
                const std::string label = step.label == nullptr ? "" : step.label;
                if ((step.type == StepType::TALK && label.find("Max Elixir (Route 23)") != std::string::npos) ||
                    (step.type == StepType::TEACH_HM && segment.chapter == 10)
                ){
                    venusaur += std::string(segment.id) + " " + label +
                        (script->step(segment, segment.step_count - 1).type == StepType::SAVE ? ";" : " not saved;");
                }
                if (step.type == StepType::SKIP_UNLESS_SHORT){
                    //  After the segment's last save, to its end, and with a
                    //  save of its own: no other step gets another number.
                    const size_t last = k + (size_t)std::max(0, (int)step.p0);
                    check(
                        k > 0 && script->step(segment, k - 1).type == StepType::SAVE &&
                        last > k && last + 1 == segment.step_count &&
                        script->step(segment, last).type == StepType::SAVE,
                        std::string("the steps of the short story stand at the end: ") + segment.id
                    );
                    only_short += std::string(segment.id) + ":";
                    for (size_t j = k + 1; j <= last && j < segment.step_count; j++){
                        const StoryStep& inner = script->step(segment, j);
                        check(inner.type != StepType::BATTLE && inner.type != StepType::GRIND, "no battle in them");
                        if (inner.type == StepType::TEACH_HM){
                            only_short += std::string(" ") + inner.text;
                        }
                    }
                    only_short += ";";
                    break;
                }
                if (step.type != StepType::GRIND && step.type != StepType::RAISE){
                    continue;
                }
                const StoryTraining plain = story_training(step, false, false);
                check(
                    !plain.skip && plain.level == step.p0 && plain.candies == ((step.p4 & 0x100) != 0),
                    std::string("without the option a training is as it was: ") + step.label
                );
                const StoryTraining with = story_training(step, true, false);
                if (step.type == StepType::RAISE){
                    check(!with.skip && with.level == plain.level, "the option is not for the Pokemon of the boxes");
                    continue;
                }
                trainings++;
                members += step.p2 > 1 ? 1 : 0;
                skipped += with.skip ? 1 : 0;
                //  The lead is trained at each place.
                check(!with.skip || step.p2 > 1, std::string("the lead is not trained: ") + step.label);
                if (!with.skip && (with.level != plain.level || with.candies != plain.candies)){
                    changed += std::string(step.label) + " " + std::to_string(plain.level) + ">" +
                        std::to_string(with.level) + (with.candies ? " with" : " without") + " candies;";
                }
                //  With both options the level of the short story counts.
                const StoryTraining both = story_training(step, true, true);
                const StoryTraining x_items = story_training(step, false, true);
                check(
                    both.skip == with.skip &&
                    (both.skip || both.level == (with.level != plain.level ? with.level : x_items.level)),
                    std::string("both options together: ") + step.label
                );
            }
        }
        check(trainings > 10 && members > 10, "the trainings of a story");
        check(skipped == members - (charmander ? 1 : 3), "the trainings that are left out: " + std::to_string(skipped));
        check(
            changed == (charmander ? CHANGED_CHARMANDER : squirtle ? CHANGED_SQUIRTLE : CHANGED_BULBASAUR),
            "the trainings that change: " + changed
        );
        check(
            only_short == (charmander || squirtle ? "C9_04_VICTORY_ROAD:;" :
                "C5_04_POKEMON_TOWER: RETURN;C9_02_GIOVANNI: EARTHQUAKE|SOLARBEAM|VINE WHIP;"),
            "the steps that are only for it: " + only_short
        );
        check(
            venusaur == (charmander || squirtle ? "" :
                "C9_04_VICTORY_ROAD Pick up item: Max Elixir (Route 23);C10_02_ITEMS Teach EARTHQUAKE;"),
            "what Venusaur gets for the Elite Four: " + venusaur
        );
        check(elixirs == 1, "the MAX ELIXIR once, in the first League");
    }

    //  The moves the lead ends with (level-up moves of pokefirered; the names
    //  are the program's own).
    {
        auto move = [](const std::string& name){
            const std::vector<AutoStoryDex::MoveInfo>& moves = AutoStoryDex::moves();
            for (size_t i = 0; i < moves.size(); i++){
                if (name == moves[i].name){
                    return (int)i;
                }
            }
            return -1;
        };
        auto forgets = [&](const std::vector<std::string>& known, const std::string& learned, const StoryBattleSettings& settings){
            int moves[4] = {-1, -1, -1, -1};
            for (size_t i = 0; i < 4 && i < known.size(); i++){
                moves[i] = move(known[i]);
            }
            const int slot = choose_move_to_forget(moves, move(learned), settings);
            return slot < 0 ? std::string() : known[(size_t)slot];
        };
        StoryBattleSettings venusaur;
        venusaur.lead_type1 = AutoStoryDex::Type::GRASS;
        venusaur.lead_type2 = AutoStoryDex::Type::POISON;
        venusaur.keep_return = true;
        const std::vector<std::string> grass{"RETURN", "VINE WHIP", "RAZOR LEAF", "CUT"};
        check(forgets(grass, "SOLARBEAM", venusaur) == "VINE WHIP", "Venusaur keeps RETURN when it learns SOLARBEAM");
        check(
            forgets({"SWEET SCENT", "VINE WHIP", "RAZOR LEAF", "CUT"}, "RETURN", venusaur) == "SWEET SCENT",
            "SWEET SCENT makes room for RETURN"
        );
        venusaur.keep_return = false;
        check(forgets(grass, "SOLARBEAM", venusaur) == "RETURN", "without the option RETURN is a move as any other");
        //  With "Zapdos and Articuno before the Elite Four" it has no RETURN, and
        //  does not keep SWEET SCENT: RAZOR LEAF stays.
        for (const char* fourth : {"SWEET SCENT", "SLEEP POWDER", "TACKLE", "VINE WHIP"}){
            check(
                forgets({"CUT", "RAZOR LEAF", "EARTHQUAKE", fourth}, "SOLARBEAM", venusaur) == fourth,
                std::string("SOLARBEAM comes for ") + fourth
            );
        }
        StoryBattleSettings blastoise;
        blastoise.lead_type1 = AutoStoryDex::Type::WATER;
        blastoise.lead_type2 = AutoStoryDex::Type::WATER;
        check(forgets({"TACKLE", "WATER PULSE", "SURF", "BITE"}, "SKULL BASH", blastoise) == "TACKLE", "SKULL BASH for TACKLE");
        check(
            forgets({"SKULL BASH", "WATER PULSE", "SURF", "BITE"}, "HYDRO PUMP", blastoise) == "SKULL BASH" &&
            forgets({"TACKLE", "WATER PULSE", "SURF", "BITE"}, "HYDRO PUMP", blastoise) == "TACKLE",
            "Blastoise ends with SURF, HYDRO PUMP, WATER PULSE and BITE"
        );
    }

    //  A room of the first League: three fights from one save, not with half
    //  of the fighters down when the battle began.
    check(story_short_room_again(1, 2, 0) && story_short_room_again(2, 2, 0), "a lost room is tried again twice");
    check(!story_short_room_again(3, 2, 0), "after the third loss the team trains");
    check(!story_short_room_again(1, 2, 1), "not with one of the two down");
    check(story_short_room_again(1, 0, 0), "a team that was not counted");
    check(story_short_room_again(1, 4, 1) && !story_short_room_again(1, 4, 2), "the whole team: half of it down is too much");

    logger.log(
        "Auto Story test: the short story: " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The FRLG AutoStory's option "Zapdos and Articuno before the Elite Four": the
//  trips in the data of the three stories, chapter 11 without them, what the
//  League's trainings ask for, and the team that fights there.
int check_early_birds(Logger& logger){
    using namespace NintendoSwitch;
    using namespace NintendoSwitch::PokemonFRLG;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Auto Story early birds: " + what, COLOR_RED);
        }
    };

    for (const StoryScript* script : {
        &AutoStoryData::story_BULBASAUR(), &AutoStoryData::story_SQUIRTLE(), &AutoStoryData::story_CHARMANDER()
    }){
        const std::string starter =
            script == &AutoStoryData::story_CHARMANDER() ? "CHARMANDER" :
            script == &AutoStoryData::story_SQUIRTLE() ? "SQUIRTLE" : "BULBASAUR";
        const StoryBirdPlaces places = story_bird_places(starter);
        auto say = [&](const std::string& what){
            return starter + ": " + what;
        };
        auto segment_at = [&](const std::string& id){
            for (size_t s = 0; s < script->segment_count; s++){
                if (id == script->segments[s].id){
                    return s;
                }
            }
            return script->segment_count;
        };

        std::string trips;
        std::string learned;
        std::string with_short;
        std::string trainings;
        for (size_t s = 0; s < script->segment_count; s++){
            const StorySegment& segment = script->segments[s];
            const std::string id = segment.id;
            size_t block_until = 0;
            for (size_t k = 0; k < segment.step_count; k++){
                const StoryStep& step = script->step(segment, k);
                if (step.type == StepType::GRIND){
                    //  The same without the birds; with them only the League's.
                    const StoryTraining plain = story_training(step, false, false);
                    const StoryTraining whole = story_training(step, false, false, true);
                    const StoryTraining less = story_training(step, true, false);
                    const StoryTraining both = story_training(step, true, false, true);
                    const bool changes =
                        plain.skip != whole.skip || plain.level != whole.level ||
                        less.skip != both.skip || less.level != both.level;
                    check(!changes || story_birds_change(step), say(std::string("the party is looked at before ") + step.label));
                    if (changes){
                        trainings += std::string(step.label) + " " + (whole.skip ? "-" : std::to_string(whole.level)) + "/" +
                            (both.skip ? "-" : std::to_string(both.level)) + ";";
                        check(id == "C10_01_GRIND_LEAGUE", say("only the training for the League changes, not " + id));
                    }else{
                        check(!story_birds_change(step), say(std::string("the party is not looked at before ") + step.label));
                    }
                }
                if (step.type == StepType::SKIP_UNLESS_SHORT && step.p1 == 1){
                    with_short += id + ";";
                }
                if (step.type != StepType::SKIP_UNLESS_BIRD){
                    continue;
                }
                check(id == STORY_BIRDS_SEGMENT, say("not in " + id));
                const size_t last = k + (size_t)std::max(0, (int)step.p0);
                if (last >= segment.step_count || last <= k){
                    check(false, say("the steps end in the segment"));
                    break;
                }
                if (step.p1 == 0){
                    //  A trip: from the nurse of Saffron City back to her, and a
                    //  save. The next one, or the segment's end, comes after it.
                    check(k == block_until, say("nothing between the trips"));
                    block_until = last + 1;
                    trips += std::string(step.text) + ";";
                    const StoryTile start = story_tile_before(*script, segment, k + 1);
                    check(start.known && start.x == 7 && start.y == 4, say("a trip starts in front of the nurse"));
                    check(script->step(segment, last).type == StepType::SAVE, say("a trip ends with a save"));
                    size_t heal = last;
                    int battles = 0;
                    for (size_t j = k + 1; j < last; j++){
                        const StoryStep& inner = script->step(segment, j);
                        heal = inner.type == StepType::HEAL ? j : heal;
                        if (inner.type == StepType::BATTLE && inner.p1 == 2){
                            battles++;
                            std::string name = inner.label;
                            for (char& ch : name){
                                ch = (char)std::tolower((unsigned char)ch);
                            }
                            check(name == step.text, say("its battle is the bird's"));
                            check(story_early_bird(segment, inner.label) == name, say("the catch is remembered as an early one"));
                            check((inner.p2 & 2) == 0, say("not with the MASTER BALL"));
                            check(
                                ((inner.p2 & 4) != 0) == (name == "zapdos"),
                                say("only ZAPDOS can wait: the boulders in front of ARTICUNO are down for good")
                            );
                            bool saved = false;
                            for (size_t b = j; b-- > k && j - b <= 3;){
                                saved |= script->step(segment, b).type == StepType::SAVE;
                            }
                            check(saved, say("a save right in front of it"));
                        }
                    }
                    check(battles == 1, say("one bird a trip"));
                    const StoryTile end = heal < last ? story_tile_after(*script, segment, heal) : StoryTile();
                    check(
                        end.known && end.map == start.map && end.x == start.x && end.y == start.y,
                        say("a trip ends where it starts")
                    );
                    //  Given up from a save on the way there: home from the same
                    //  nurse, without its battle. Not from the save in front of
                    //  it or behind it, nor from the start of a trip.
                    std::set<size_t> homes;
                    int nurses = 0;
                    for (size_t from = k; from <= last; from++){
                        const StoryBirdTrip trip = story_bird_trip(*script, segment, from);
                        check(
                            from == k ? trip.slug.empty() : trip.slug == step.text && trip.last == last,
                            say("the trip step " + std::to_string(from + 1) + " is in")
                        );
                        if (trip.home == 0){
                            continue;
                        }
                        nurses++;
                        homes.insert(trip.home);
                        //  (Where the walks to the two visits end: both steps come
                        //  right behind a HEAL.)
                        const StoryTile left_from = story_tile_after(*script, segment, from - 1);
                        const StoryTile home_from = story_tile_after(*script, segment, trip.home - 1);
                        check(
                            trip.home > from && trip.home <= last && left_from.known && home_from.known &&
                            left_from.map == home_from.map && left_from.x == home_from.x && left_from.y == home_from.y,
                            say("the way home goes on from where step " + std::to_string(from + 1) + " starts")
                        );
                        for (size_t j = trip.home; j <= last; j++){
                            const StoryStep& inner = script->step(segment, j);
                            check(inner.type != StepType::BATTLE || inner.p1 != 2, say("no bird on the way home"));
                        }
                    }
                    check(nurses == 2 && homes.size() == 2, say("home from the nurse of Saffron City and the one on the way"));
                }else if (step.p1 == 1){
                    //  The balls: what was bought before it; without them the
                    //  whole trip is left out.
                    check(last + 1 == block_until, say("without the balls: not one step of the trip"));
                    int balls = -1;
                    for (size_t j = 0; j < k; j++){
                        const StoryStep& before = script->step(segment, j);
                        if (before.type == StepType::BUY && std::string(before.label).find("Ball") != std::string::npos){
                            balls = before.p1;
                            check(before.p3 >= 40000, say("the League's money is kept"));
                        }
                    }
                    check(balls >= step.p2 && step.p2 > 0, say("enough balls can be bought"));
                    const StoryTile here = story_tile_before(*script, segment, k + 1);
                    check(here.known && here.x == 7 && here.y == 4, say("the balls are bought before the walk"));
                }else{
                    check(step.p1 == 2 && last + 2 == block_until, say("what it learns, then the save"));
                    check(
                        step.p2 == (std::string(step.text) == "zapdos" ? places.zapdos : places.articuno) && step.p2 > 0,
                        say("its party place")
                    );
                    for (size_t j = k + 1; j <= last; j++){
                        const StoryStep& inner = script->step(segment, j);
                        check(inner.type == StepType::TEACH_HM, say("nothing but moves"));
                        learned += std::to_string(inner.p1) + " " + std::string(inner.text).substr(0, std::string(inner.text).find('|')) + ";";
                    }
                }
            }
        }
        check(trips == (starter == "SQUIRTLE" ? "zapdos;" : "zapdos;articuno;"), say("the trips: " + trips));
        check(
            learned == (
                starter == "CHARMANDER" ? "5 SHOCK WAVE;" :
                starter == "SQUIRTLE" ? "6 SHOCK WAVE;1 SURF;1 WATER PULSE;" : "5 THUNDER;"
            ),
            say("the moves: " + learned)
        );
        check(
            with_short == (starter == "BULBASAUR" ? "C9_02_GIOVANNI;" : ""),
            say("of the short story's moves only EARTHQUAKE: " + with_short)
        );
        check(
            trainings == (
                starter == "CHARMANDER"
                    ? "GrindVictoryRoad_Voltorb -/-;GrindVictoryRoad_Eevee -/-;GrindVictoryRoad_Lapras -/54;GrindVictoryRoad 74/74;" :
                starter == "SQUIRTLE"
                    ? "GrindVictoryRoad_Voltorb -/-;GrindVictoryRoad_Eevee -/-;GrindVictoryRoad_Lapras -/50;"
                    : "GrindVictoryRoad_Voltorb -/-;GrindVictoryRoad_Eevee -/-;GrindVictoryRoad_Lapras -/-;GrindVictoryRoad 78/78;"
            ),
            say("the trainings for the League: " + trainings)
        );

        //  Chapter 11: right after a save, and to the segment's end.
        for (const auto& [id, slug] : {
            std::pair<std::string, std::string>("C11_02_ZAPDOS", "zapdos"),
            std::pair<std::string, std::string>("C11_03_ARTICUNO", "articuno")
        }){
            const size_t s = segment_at(id);
            int found = 0;
            for (size_t k = 1; s < script->segment_count && k < script->segments[s].step_count; k++){
                const StorySegment& segment = script->segments[s];
                const StoryStep& step = script->step(segment, k);
                if (step.type != StepType::SKIP_IF_OWNED){
                    continue;
                }
                found++;
                for (size_t j = k + 1; j < segment.step_count; j++){
                    const StoryStep& inner = script->step(segment, j);
                    check(
                        inner.type != StepType::BATTLE || story_early_bird(segment, inner.label).empty(),
                        say(id + ": a catch here is not an early one")
                    );
                }
                check(
                    slug == step.text && step.p1 == 1 && script->step(segment, k - 1).type == StepType::SAVE &&
                    k + (size_t)step.p0 + 1 == segment.step_count,
                    say(id + ": left out when the table has it")
                );
            }
            check(found == 1, say(id + ": asked once"));
        }

        //  Which birds this game caught early is known from the program's own
        //  last save only: a start chosen by hand can be of another playthrough.
        {
            const std::string birds = starter + " articuno,zapdos\n";
            const std::string save = starter + " C8_01_POKEMON_MANSION 12 data\n";
            auto from_files = [&](const std::string& b, const std::string& s, const std::string& id, size_t step){
                return story_birds_in_files(b, s, starter, id, step).size();
            };
            check(from_files(birds, save, "C8_01_POKEMON_MANSION", 12) == 2, say("the birds of the last save"));
            check(from_files(starter + " zapdos\n", save, "C8_01_POKEMON_MANSION", 12) == 1, say("only ZAPDOS"));
            check(from_files(starter + " \n", save, "C8_01_POKEMON_MANSION", 12) == 0, say("none caught early"));
            check(from_files(birds, save, "C8_01_POKEMON_MANSION", 1) == 0, say("a start chosen by hand: another step"));
            check(from_files(birds, save, "C8_01_POKEMON_MANSION", 120) == 0, say("... one that begins the same"));
            check(from_files(birds, starter + " C8_01_POKEMON_MANSION 120\n", "C8_01_POKEMON_MANSION", 12) == 0, say("... and the other way round"));
            check(from_files(birds, save, "C11_02_ZAPDOS", 12) == 0, say("... another segment"));
            check(from_files("OTHER zapdos\n", save, "C8_01_POKEMON_MANSION", 12) == 0, say("another starter's birds"));
            check(from_files("", "", "C8_01_POKEMON_MANSION", 12) == 0, say("no files yet"));
        }

        //  What a start later in the story takes for caught: not the birds of
        //  the option (they may have been left out), but chapter 11's.
        auto known = [&](const std::string& id, const std::string& slug, const std::set<std::string>& left = {}){
            return story_caught_before(*script, segment_at(id), 0, left, false).count(slug) != 0;
        };
        check(!known("C9_02_GIOVANNI", "zapdos") && !known("C9_02_GIOVANNI", "articuno"), say("a start in chapter 9 knows of no bird"));
        check(known("C9_02_GIOVANNI", "voltorb"), say("but of VOLTORB"));
        check(known("C11_03_ARTICUNO", "zapdos") && !known("C11_03_ARTICUNO", "articuno"), say("after ZAPDOS's segment"));
        check(!known("C11_03_ARTICUNO", "zapdos", {"Zapdos"}), say("not one that was left for later"));

        //  The places a shiny leaves free: until the segment is over.
        const size_t birds = segment_at(STORY_BIRDS_SEGMENT);
        check(birds + 1 < script->segment_count && birds > 0, say("the segment is there"));
        if (birds + 1 < script->segment_count && birds > 0){
            //  Without the option not one step of it is carried out: the save in
            //  front of it is the next segment's too.
            const StorySegment& segment = script->segments[birds];
            size_t at = 0;
            while (at < segment.step_count && story_only_looks(script->step(segment, at).type)){
                at += 1 + (size_t)std::max(0, (int)script->step(segment, at).p0);
            }
            check(at == segment.step_count, say("without the option the whole segment is passed over"));
            check(
                script->step(script->segments[birds - 1], script->segments[birds - 1].step_count - 1).type == StepType::SAVE,
                say("a save in front of the segment")
            );
            check(
                story_birds_to_come(*script, script->segments[birds - 1]) && story_birds_to_come(*script, script->segments[birds]) &&
                !story_birds_to_come(*script, script->segments[birds + 1]),
                say("the birds are to come until their segment is over")
            );
        }

        //  The team: the story's own has 4, 5 (ZAPDOS) or 6 (the Cut helper too).
        const size_t own = starter == "CHARMANDER" ? 4 : starter == "BULBASAUR" ? 5 : 6;
        std::vector<StoryTeamMember> team(own);
        team[0].strength = 2;
        if (own > 4){
            team.back().line = {"zapdos"};
            team.back().fights = false;
        }
        check(story_bird_places_to_keep(starter, (int)own) == (own == 4 ? 2 : own == 5 ? 1 : 0), say("the places kept free"));
        const std::vector<StoryTeamMember> with = story_birds_team(team, starter);
        check(with.size() == 6, say("six in the party"));
        if (with.size() == 6){
            const StoryTeamMember& zapdos = with[(size_t)places.zapdos - 1];
            check(zapdos.line.count("zapdos") == 1 && zapdos.fights && zapdos.attacks.size() == 2, say("ZAPDOS fights"));
            check((places.articuno == 6) == (with[5].line.count("articuno") == 1 && with[5].fights), say("ARTICUNO fights"));
        }
        check(with[0].strength == (own == 6 ? 2 : 3), say("what the lead counts for"));
        check((with[0].attacks.size() == 3) == (starter == "BULBASAUR"), say("what Venusaur attacks with"));
        team[0].strength = 5;
        check(story_birds_team(team, starter)[0].strength == 5, say("never less than before"));
        const std::vector<StoryTeamMember> riding = story_birds_team(team, starter, true);
        check(
            riding.size() == (starter == "SQUIRTLE" ? 6u : 5u) && riding.back().line.count("zapdos") == 1 &&
            riding.back().fights == (starter != "SQUIRTLE"),
            say("in a round for experience the sixth place is not a bird's")
        );
        if (starter == "SQUIRTLE"){
            //  In the collection the Cut helper is behind the team, and ZAPDOS fifth.
            team[1].line = {"oddish"};
            const std::vector<StoryTeamMember> moved =
                story_birds_team(story_team_without_helper(team), starter, true, true);
            check(
                story_bird_places(starter, true).zapdos == 5 && moved.size() == 5 && moved.back().fights &&
                moved.back().line.count("zapdos") == 1,
                say("with the Cut helper behind the team ZAPDOS fights in a round for experience, too")
            );
        }
    }
    check(story_birds_team({}, "CHARMANDER").empty(), "no team, no birds");
    check(
        story_early_bird_place("zapdos") != story_early_bird_place("articuno") &&
        story_part_place(story_early_bird_place("zapdos")) == "Trip: Zapdos before the Elite Four",
        "each trip fails for itself"
    );

    logger.log(
        "Auto Story test: Zapdos and Articuno before the Elite Four: " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The FRLG AutoStory's option "Earn money for the Elite Four": the VS SEEKER
//  from Vermilion City, the two trainers of Route 13 in the data of the three
//  stories, and what is bought at the Indigo Plateau with it.
int check_prize_money(Logger& logger){
    using namespace NintendoSwitch;
    using namespace NintendoSwitch::PokemonFRLG;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Auto Story prize money: " + what, COLOR_RED);
        }
    };

    for (const StoryScript* script : {
        &AutoStoryData::story_BULBASAUR(), &AutoStoryData::story_SQUIRTLE(), &AutoStoryData::story_CHARMANDER()
    }){
        size_t seeker_at = (size_t)-1;
        size_t earn_at = (size_t)-1;
        size_t koga_at = (size_t)-1;
        long long prize = 0;
        int sets = 0;
        std::string bought;
        for (size_t s = 0; s < script->segment_count; s++){
            const StorySegment& segment = script->segments[s];
            const std::string id = segment.id;
            koga_at = id == "C6_03_GRIND_KOGA" ? s : koga_at;
            for (size_t k = 0; k < segment.step_count; k++){
                const StoryStep& step = script->step(segment, k);
                if (step.type == StepType::TALK && std::string(step.label) == "VsSeekerWoman" && seeker_at == (size_t)-1){
                    seeker_at = s;
                }
                //  In front of the nurse, but after a talk: a turn first, or the
                //  A is for whoever was talked to.
                if (step.type == StepType::HEAL && k > 0){
                    check(
                        script->step(segment, k - 1).type != StepType::TALK,
                        "a talk right before the nurse, without a turn to her: " + id
                    );
                }
                if (step.type == StepType::BUY && id == "C10_02_ITEMS"){
                    bought += std::string(step.label) + " " + std::to_string(step.p1) + "/" + std::to_string(step.p3) + ";";
                }
                if (step.type != StepType::SKIP_UNLESS_EARN){
                    continue;
                }
                //  A set: at its end the nurse and a save, on the tile where it
                //  starts (it is left out after two failures, and the story
                //  goes on there).
                check(id == "C6_02B_ROUTE13_TRAINERS", "only on Route 13, not in " + id);
                earn_at = s;
                const size_t last = k + (size_t)std::max(0, (int)step.p0);
                const bool ends = last > k + 1 && last < segment.step_count &&
                    script->step(segment, last).type == StepType::SAVE &&
                    script->step(segment, last - 1).type == StepType::HEAL;
                check(ends, "a set ends with the nurse and a save");
                if (!ends){
                    break;
                }
                check(
                    last + 1 == segment.step_count || script->step(segment, last + 1).type == StepType::SKIP_UNLESS_EARN,
                    "nothing but the sets in this segment"
                );
                const StoryTile start = story_tile_before(*script, segment, k + 1);
                //  (The way to the nurse, the step before the HEAL.)
                const StoryTile end = story_tile_after(*script, segment, last - 1);
                check(start.known && start.x == 7 && start.y == 4, "a set starts in front of the nurse");
                check(end.known && end.map == start.map && end.x == start.x && end.y == start.y, "a set ends where it starts");
                int rematches = 0;
                for (size_t j = k + 1; j < last; j++){
                    const StoryStep& inner = script->step(segment, j);
                    if (inner.type != StepType::REMATCH){
                        continue;
                    }
                    rematches++;
                    //  To the second trainer and back: one step to the side.
                    const std::vector<int32_t> over = script->leg_list(inner.legs_b);
                    const std::vector<int32_t> back = script->leg_list(inner.legs_c);
                    const bool walks = over.size() == 1 && back.size() == 1;
                    check(walks, "one walk to the second trainer and one back");
                    if (walks){
                        for (const int32_t index : {over.front(), back.front()}){
                            const StoryLeg& leg = script->leg(index);
                            check(leg.end == LegEnd::INTERACT && leg.face == DPAD_UP, "each walk ends facing a trainer");
                        }
                        const StoryTile first = story_leg_end_tile(*script, script->leg(back.front()));
                        const StoryTile second = story_leg_end_tile(*script, script->leg(over.front()));
                        check(
                            first.known && second.known && first.map == second.map &&
                            second.x == first.x + 1 && second.y == first.y,
                            "the second trainer stands to the right of the first"
                        );
                        //  They walked up to the player at the first battles
                        //  and stay on y = 9 until the map is left: a row
                        //  lower in the first set.
                        sets++;
                        check(first.y == (sets == 1 ? 10 : 8), "in front of the trainers in set " + std::to_string(sets));
                    }
                    check(
                        inner.p4 == 1 && inner.p2 == 2088 && inner.p3 == 1944,
                        "what Beauty Sheila and Beauty Lola pay (72 a level of their last Pokemon: 29 and 27)"
                    );
                    prize += (long long)inner.p0 * (inner.p2 + inner.p3) / 2;
                }
                check(rematches == 1, "one REMATCH step in a set");
                k = last;
            }
        }
        check(seeker_at < earn_at && earn_at + 1 == koga_at, "the VS SEEKER first, and then right before the training for Koga");
        //  With the first battle of each: 24 battles.
        check(prize >= 44000 && prize <= 45000, "the prize money: " + std::to_string(prize));
        check(
            bought == "BuyFullRestore 20/1;BuyRevive 4/1;BuyUltraBalls 5/45000;",
            "what is bought at the Indigo Plateau: " + bought
        );
    }

    logger.log(
        "Auto Story test: the prize money for the Elite Four: " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The FRLG AutoStory's video tracker (AutoStoryScroll) and the flash of a
//  poisoned Pokemon: every five steps the map is drawn as a mosaic for 10
//  frames, and the player walks on through it (FldEffPoison_Start()). The
//  tracker took that for the end of the map and counted no further: on
//  Bond Bridge a battle six tiles on was counted at the flash, and the
//  walk went on from the wrong tile (16 November 2026). Walks over a
//  made-up map of tiles, drawn as the game would draw them.
//
//  Whose count a walk is, is the other half (AutoStoryScroll::counts_run()):
//  a walk that nothing stopped goes by its timing when the map was lost on
//  the way, found again or not; a walk that a battle stops is counted by
//  the video up to the battle.
//
//  And a battle must stay a battle: after its two gray flashes the picture
//  is cut into lines that slide apart, every second one to the left, slowly
//  at first (B_TRANSITION_SLICE). On the rows the tracker compares that is
//  the map moving on in a run to the right, and builds 28 and 29 found the
//  map again in it (16 November 2026: 33 runs in the grass counted as timed
//  with a battle on the way, up to "308 px" for four tiles).
//
//  And a run that is over stands: on Kindle Road the frames after a run down
//  the grass fit badly and do not tell where the map is. Builds 28 and 29
//  left them out, did not see the player stand, and 0.3 seconds later put
//  the map where the walk would have got to ("64 px (4 tiles)" for three).
int check_poison_flash(Logger& logger){
    using namespace NintendoSwitch::PokemonFRLG;
    using AutoStoryScroll::Screen;
    using AutoStoryScroll::Tracker;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Auto Story test: failed: ") + what, COLOR_RED);
        }
    };

    struct Dice{
        uint32_t state;
        int below(int n){
            state = state * 1664525u + 1013904223u;
            return (int)((state >> 8) % (uint32_t)n);
        }
    };
    //  A map of 16 x 16 tiles as brightness values: patches of eight kinds
    //  of tile (paths, trees, water), or one kind only ("plain": ground
    //  that looks the same a tile further). "detail": how much the pixels
    //  of a tile differ. "band": ground that repeats every 8 pixels, as
    //  grass does, with a band of other tiles beside a walk across (1: rows
    //  15 to 17) or a walk up or down (2: columns 20 to 22); "band_seed":
    //  what those tiles are (water at one moment and at another).
    const int TILES_ACROSS = 60;
    const int TILES_DOWN = 40;
    const int MAP_WIDTH = TILES_ACROSS * 16;
    const int MAP_HEIGHT = TILES_DOWN * 16;
    auto make_map = [&](uint32_t seed, bool plain, int detail, int band, uint32_t band_seed){
        Dice dice{seed};
        std::vector<uint8_t> kinds(8 * 256);
        for (int k = 0; k < 8; k++){
            const int spread = (k % 2 == 0 ? 14 : 50) * detail;
            for (int i = 0; i < 256; i++){
                int v = 60 + 22 * k + dice.below(spread) - spread / 2;
                if (k >= 5 && (i % 16 < 2 || i / 16 < 2)){
                    v = 30 + 5 * k;
                }
                kinds[(size_t)(k * 256 + i)] = (uint8_t)std::min(255, std::max(0, v));
            }
        }
        std::vector<int> kind((size_t)(TILES_ACROSS * TILES_DOWN), 0);
        if (band > 0){
            for (int i = 0; i < 256; i++){
                kinds[(size_t)i] = kinds[(size_t)(((i / 16) % 8) * 16 + (i % 16) % 8)];
            }
            Dice tiles{band_seed};
            for (int ty = 0; ty < TILES_DOWN; ty++){
                for (int tx = 0; tx < TILES_ACROSS; tx++){
                    if ((band == 1 && ty >= 15 && ty <= 17) || (band == 2 && tx >= 20 && tx <= 22)){
                        kind[(size_t)(ty * TILES_ACROSS + tx)] = 1 + tiles.below(7);
                    }
                }
            }
        }
        if (!plain){
            for (int n = 0; n < TILES_ACROSS * TILES_DOWN / 6; n++){
                const int k = dice.below(8);
                const int left = dice.below(TILES_ACROSS);
                const int top = dice.below(TILES_DOWN);
                const int right = std::min(TILES_ACROSS, left + 1 + dice.below(5));
                const int bottom = std::min(TILES_DOWN, top + 1 + dice.below(4));
                for (int ty = top; ty < bottom; ty++){
                    for (int tx = left; tx < right; tx++){
                        kind[(size_t)(ty * TILES_ACROSS + tx)] = k;
                    }
                }
            }
        }
        std::vector<uint8_t> map((size_t)(MAP_WIDTH * MAP_HEIGHT));
        for (int py = 0; py < MAP_HEIGHT; py++){
            for (int px = 0; px < MAP_WIDTH; px++){
                const int k = kind[(size_t)((py / 16) * TILES_ACROSS + px / 16)];
                map[(size_t)(py * MAP_WIDTH + px)] = kinds[(size_t)(k * 256 + (py % 16) * 16 + px % 16)];
            }
        }
        return map;
    };
    //  The screen with its top left at (left, top) of the map. "mosaic":
    //  blocks of that many pixels and one more, each showing its top left
    //  pixel (REG_MOSAIC). "gray": blended that far, of 16, towards one gray
    //  (the two flashes that start a battle). "slide": the transition after
    //  them, every second line that many pixels to the left and the lines
    //  between them to the right, black where a line came from
    //  ("slide_left": 0 or 1, which lines go left).
    auto draw = [&](
        Screen& screen, const std::vector<uint8_t>& map, int left, int top,
        int mosaic, int gray, int slide, int slide_left, Dice& noise
    ){
        for (int sy = 0; sy < AutoStoryScroll::SCREEN_HEIGHT; sy++){
            const int moved = slide == 0 ? 0 : ((sy & 1) == slide_left ? slide : -slide);
            for (int sx = 0; sx < AutoStoryScroll::SCREEN_WIDTH; sx++){
                const int from = sx + moved;
                const bool black = from < 0 || from >= AutoStoryScroll::SCREEN_WIDTH;
                const int mx = (((left + from - (mosaic > 0 ? sx % (mosaic + 1) : 0)) % MAP_WIDTH) + MAP_WIDTH) % MAP_WIDTH;
                const int my = (((top + sy - (mosaic > 0 ? sy % (mosaic + 1) : 0)) % MAP_HEIGHT) + MAP_HEIGHT) % MAP_HEIGHT;
                int v = black ? 0 : map[(size_t)(my * MAP_WIDTH + mx)];
                if (gray > 0){
                    v = (v * (16 - gray) + 110 * gray) / 16;
                }
                v += noise.below(3) - 1;
                screen.pixels[(size_t)(sy * AutoStoryScroll::SCREEN_WIDTH + sx)] = (uint8_t)std::min(255, std::max(0, v));
            }
        }
    };

    struct Walk{
        int dir_x = 1;
        int dir_y = 0;
        int tiles = 9;
        int speed = 1;          //  pixels a frame: 1 walking, 2 surfing
        int poison_every = 0;   //  steps between two mosaics (0: none)
        int battle_after = -1;  //  steps; then the battle's flashes, its transition, black, another picture
        int slide_left = 0;     //  which lines of that transition go left (0 or 1)
        int watched = -1;       //  frames the video is looked at after the battle starts (-1: to the end)
        int detail = 3;
        bool plain = false;
        int band = 0;           //  see make_map(); it looks different once the player stands
        bool settle = false;    //  as a run does: the input over, then looked at until the player stands
        int late_every = 0;     //  every so many looks at the video, one comes late (a busy computer)
        int late_ms = 0;        //  ... by this much
        uint32_t seed = 1;
    };
    struct Outcome{
        int tiles = 0;          //  as the video counts them
        bool lost = false;
        bool followed = false;  //  the video followed the map to the end, well
        bool believed = false;  //  a walk that nothing stopped takes its count from the video
        size_t flashes = 0;
    };
    auto take = [&](const Walk& walk){
        const std::vector<uint8_t> map = make_map(walk.seed, walk.plain, walk.detail, walk.band, walk.seed * 7 + 1);
        const std::vector<uint8_t> later = make_map(walk.seed, walk.plain, walk.detail, walk.band, walk.seed * 7 + 1001);
        const std::vector<uint8_t> elsewhere = make_map(walk.seed + 77, false, walk.detail, 0, 0);
        Dice noise{walk.seed * 31 + 5};
        Dice jitter{walk.seed + 9};
        Tracker tracker(walk.dir_x, walk.dir_y, 16.0 / (16.0 / walk.speed) / 16.74 * 1.3);
        tracker.plan(walk.tiles * 16);
        Screen screen;
        const int step_frames = 16 / walk.speed;
        const int walk_frames = walk.tiles * step_frames;
        const int stop_frame = walk.battle_after >= 0 ? walk.battle_after * step_frames : walk_frames;
        static const int MOSAIC_SIZES[10] = {2, 4, 6, 8, 10, 8, 6, 4, 2, 0};
        double next_look = 0;
        int looks = 0;
        for (int frame = 0; frame < walk_frames + 90; frame++){
            const double time_ms = frame * 16.74;
            if (time_ms + 1e-9 < next_look){
                continue;
            }
            if (walk.settle && frame >= walk_frames + 6){
                //  As a run does: the input is over 6 frames after the last
                //  step, and the video is looked at until the player is seen
                //  to stand, for 0.7 seconds at most.
                tracker.input_over();
                if ((!tracker.lost() && looks >= 3 && tracker.still_ms() >= 150) || frame > walk_frames + 6 + 42){
                    break;
                }
            }
            looks++;
            if (walk.battle_after >= 0 && walk.watched >= 0 && frame > stop_frame + walk.watched){
                //  (The input is over: the run looks for the battle itself now.)
                break;
            }
            //  (The tracker looks every 45 ms or so, not at every frame.)
            next_look = time_ms + 40 + jitter.below(11);
            if (walk.late_every > 0 && looks % walk.late_every == 0){
                next_look += walk.late_ms;
            }
            const int pixels = std::min(frame, stop_frame) * walk.speed;
            int mosaic = 0;
            const int step = frame / step_frames;
            const int into_step = frame - step * step_frames;
            if (walk.poison_every > 0 && frame < stop_frame + 10 && step > 0 && step <= walk.tiles &&
                step % walk.poison_every == 0 && into_step < 10 && (walk.battle_after < 0 || frame < stop_frame)
            ){
                mosaic = MOSAIC_SIZES[into_step];
            }
            //  A battle: two fades to gray and back (32 frames), the lines
            //  sliding apart until nothing is left (Slice_Main(): the speed
            //  in 1/256 pixels a frame), black, and the battle's picture.
            int gray = 0;
            int slide = 0;
            bool black = false;
            bool battle_picture = false;
            if (walk.battle_after >= 0 && frame >= stop_frame){
                const int into = frame - stop_frame;
                if (into < 32){
                    const int phase = into % 16;
                    gray = phase < 8 ? (phase + 1) * 2 : (16 - phase) * 2 - 2;
                }else{
                    int rate = 1 << 8;
                    int gain = 1;
                    int gone = 0;
                    for (int n = 0; n <= into - 32 && gone < AutoStoryScroll::SCREEN_WIDTH; n++){
                        gone = std::min(gone + (rate >> 8), (int)AutoStoryScroll::SCREEN_WIDTH);
                        if (rate <= 0xfff){
                            rate += gain;
                        }
                        if (gain < 128){
                            gain <<= 1;
                        }
                    }
                    slide = gone < AutoStoryScroll::SCREEN_WIDTH ? gone : 0;
                    black = gone >= AutoStoryScroll::SCREEN_WIDTH && into < 32 + 37 + 40;
                    battle_picture = gone >= AutoStoryScroll::SCREEN_WIDTH && !black;
                }
            }
            if (battle_picture){
                draw(screen, elsewhere, 300 + (frame - stop_frame) * 3, 200, 0, 0, 0, 0, noise);
            }else if (black){
                for (uint8_t& pixel : screen.pixels){
                    pixel = (uint8_t)noise.below(3);
                }
            }else{
                draw(
                    screen, walk.band > 0 && frame >= walk_frames ? later : map,
                    320 + walk.dir_x * pixels, 240 + walk.dir_y * pixels,
                    mosaic, gray, slide, walk.slide_left, noise
                );
            }
            tracker.add(screen, time_ms);
        }
        Outcome outcome;
        outcome.lost = tracker.lost();
        //  (attempt_moves(): see Tracker::tiles_up_to_change().)
        outcome.tiles = outcome.lost ? tracker.tiles_up_to_change() : tracker.tiles();
        outcome.followed = !tracker.lost() && tracker.reliable();
        outcome.believed = AutoStoryScroll::counts_run(tracker.lost(), tracker.reliable(), tracker.flashes());
        outcome.flashes = tracker.flashes();
        return outcome;
    };

    static const int WAYS[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int walks = 0;
    int plain_walks_right = 0;
    int followed = 0;
    int surfing_followed = 0;
    size_t found_again = 0;
    bool none_wrong = true;         //  no wrong count where the video followed to the end
    bool timed_after_flash = true;  //  lost on the way, nothing stopped the walk: not the video's count
    bool last_step_right = true;
    int battles = 0;
    int battles_lost = 0;
    int battles_right = 0;
    int late_battles = 0;
    int late_battles_right = 0;
    int stands_right = 0;
    for (uint32_t seed = 1; seed <= 2; seed++){
        for (int way = 0; way < 4; way++){
            Walk walk;
            walk.seed = seed;
            walk.dir_x = WAYS[way][0];
            walk.dir_y = WAYS[way][1];
            walks++;
            //  Nothing on the way.
            Outcome outcome = take(walk);
            plain_walks_right += outcome.believed && outcome.tiles == 9 ? 1 : 0;
            //  The mosaic after steps 5 and 10 of 14, walking and surfing.
            walk.tiles = 14;
            walk.poison_every = 5;
            outcome = take(walk);
            followed += outcome.followed && outcome.tiles == 14 ? 1 : 0;
            found_again += outcome.flashes;
            none_wrong &= !outcome.followed || outcome.tiles == 14;
            timed_after_flash &= outcome.flashes == 0 || !outcome.believed;
            walk.speed = 2;
            outcome = take(walk);
            surfing_followed += outcome.followed && outcome.tiles == 14 ? 1 : 0;
            none_wrong &= !outcome.followed || outcome.tiles == 14;
            timed_after_flash &= outcome.flashes == 0 || !outcome.believed;
            walk.speed = 1;
            //  The mosaic after the last step: the player stands.
            walk.tiles = 5;
            outcome = take(walk);
            last_step_right &= (!outcome.followed && !outcome.lost) || outcome.tiles == 5;
            //  Battles: with either half of the lines sliding left, over
            //  maps of little and of much detail, looked at to the end and
            //  for 0.7 and 0.9 seconds (a run of four tiles with the battle
            //  at its first step: the input goes on about that long).
            walk.tiles = 14;
            for (int detail : {1, 3}){
                for (int slide_left = 0; slide_left < 2; slide_left++){
                    for (int watched : {-1, 44, 56}){
                        walk.detail = detail;
                        walk.slide_left = slide_left;
                        walk.watched = watched;
                        //  A battle after 3 steps of 14.
                        walk.poison_every = 0;
                        walk.battle_after = 3;
                        outcome = take(walk);
                        battles++;
                        battles_lost += outcome.lost ? 1 : 0;
                        battles_right += outcome.lost && outcome.tiles == 3 ? 1 : 0;
                        //  The mosaic after step 5, a battle after step 9 (Bond Bridge).
                        walk.poison_every = 5;
                        walk.battle_after = 9;
                        outcome = take(walk);
                        battles++;
                        late_battles++;
                        battles_lost += outcome.lost ? 1 : 0;
                        late_battles_right += outcome.lost && outcome.tiles == 9 ? 1 : 0;
                    }
                }
            }
            walk.detail = 3;
            walk.slide_left = 0;
            walk.watched = -1;
            walk.battle_after = -1;
            walk.poison_every = 0;
            //  Three tiles over ground that repeats, beside water that looks
            //  different once the player stands (Kindle Road).
            walk.tiles = 3;
            walk.plain = true;
            walk.band = way < 2 ? 1 : 2;
            walk.settle = true;
            outcome = take(walk);
            stands_right += !outcome.lost && outcome.tiles == 3 ? 1 : 0;
            walk.band = 0;
            walk.settle = false;
            //  Ground that looks the same a tile further, with the mosaic.
            walk.tiles = 14;
            walk.poison_every = 5;
            walk.plain = true;
            outcome = take(walk);
            none_wrong &= !outcome.followed || outcome.tiles == 14;
        }
    }
    check(plain_walks_right == walks, "a walk of 9 tiles with nothing on the way is counted by the video");
    check(followed >= walks - 1 && found_again >= (size_t)walks, "the mosaic on the way: the walk is followed to its end");
    check(none_wrong, "the mosaic on the way, walking, surfing and over plain ground: no wrong count where the video followed to the end");
    check(
        timed_after_flash &&
        AutoStoryScroll::counts_run(false, true, 0) && !AutoStoryScroll::counts_run(false, true, 1) &&
        !AutoStoryScroll::counts_run(true, true, 0) && !AutoStoryScroll::counts_run(false, false, 0),
        "a walk that nothing stopped is counted by the video only when the map was followed all the way"
    );
    check(last_step_right, "the mosaic after the last step, the player standing: the count is right");
    check(
        battles_lost == battles && battles_right >= battles - late_battles - 1,
        "a battle on the way: the screen is lost at its step and stays lost through the transition"
    );
    check(late_battles_right >= late_battles - 2, "the mosaic, then a battle four steps on: counted at the battle");
    check(
        stands_right == walks,
        "the input over and frames that do not tell where the map is: the player stands, the count stays"
    );
    //  Running (two pixels a frame) on a computer that is busy: every
    //  fifth look at the video comes 100 ms late. On ground that looks the
    //  same a tile further on (Mt. Moon) the video alone cannot tell a tile
    //  from the next then: the walk's own speed and the end of the run tell.
    //  And a battle that starts after a late look is counted at its step.
    //  (5 December 2026, Mt. Moon, a computer at 100% load: runs of seven
    //  read as six, "278 px (17 tiles)" at a battle for 18, and the route
    //  went on a tile off until a rock stood in the way.)
    int late_runs = 0;
    int late_runs_right = 0;
    int late_battles_all = 0;
    int late_battles_counted = 0;
    for (uint32_t seed = 1; seed <= 2; seed++){
        for (int way = 0; way < 4; way++){
            for (int tiles = 4; tiles <= 10; tiles += 3){
                for (int plain = 0; plain <= 1; plain++){
                    Walk walk;
                    walk.seed = seed * 11 + (uint32_t)tiles;
                    walk.dir_x = WAYS[way][0];
                    walk.dir_y = WAYS[way][1];
                    walk.tiles = tiles;
                    walk.speed = 2;
                    walk.plain = plain == 1;
                    walk.settle = true;
                    walk.late_every = 5;
                    walk.late_ms = 100;
                    late_runs++;
                    Outcome outcome = take(walk);
                    if (!outcome.lost && outcome.tiles == tiles){
                        late_runs_right++;
                    }

                    walk.settle = false;
                    walk.battle_after = tiles - 1;
                    walk.watched = 40;
                    late_battles_all++;
                    outcome = take(walk);
                    if (outcome.lost && outcome.tiles == tiles - 1){
                        late_battles_counted++;
                    }
                }
            }
        }
    }
    check(
        late_runs_right == late_runs && late_battles_counted == late_battles_all,
        "running with late looks at the video, also over plain ground: the runs and the battles on the way are counted right"
    );
    //  Running over planks that repeat every 8 pixels, beside water that
    //  looks different a moment later, on a computer that is busy: a look
    //  comes 300 to 500 ms late, the last one before it saw the player
    //  halfway into a step, and the looks after it fit badly anywhere. The
    //  step was finished, and the run goes on to its end at the walk's
    //  speed. (7 December 2026, the bridges of Routes 12 and 13 at 97%:
    //  "54 px (3 tiles)" for four, six times a tile off on the way.)
    int plank_runs = 0;
    int plank_runs_right = 0;
    for (uint32_t seed = 1; seed <= 2; seed++){
        for (int way = 0; way < 4; way++){
            for (int tiles = 2; tiles <= 5; tiles++){
                for (int late_ms : {300, 400, 500}){
                    Walk walk;
                    walk.seed = seed * 17 + (uint32_t)tiles;
                    walk.dir_x = WAYS[way][0];
                    walk.dir_y = WAYS[way][1];
                    walk.tiles = tiles;
                    walk.speed = 2;
                    walk.plain = true;
                    walk.band = way < 2 ? 1 : 2;
                    walk.settle = true;
                    walk.late_every = 4;
                    walk.late_ms = late_ms;
                    plank_runs++;
                    const Outcome outcome = take(walk);
                    //  (More than one tile too far: walk_leg() takes that
                    //  for the video being off, and goes by the run.)
                    if (!outcome.lost && (outcome.tiles == tiles || outcome.tiles > tiles + 1)){
                        plank_runs_right++;
                    }
                }
            }
        }
    }
    check(
        plank_runs_right == plank_runs,
        "running over planks beside water, with looks 300 to 500 ms late: the step a look saw halfway is finished"
    );
    {
        //  A fade is known by its contrast, the mosaic keeps it.
        const std::vector<uint8_t> map = make_map(3, false, 3, 0, 0);
        Dice noise{17};
        Screen plain_picture, mosaic_picture, gray_picture;
        draw(plain_picture, map, 320, 240, 0, 0, 0, 0, noise);
        draw(mosaic_picture, map, 320, 240, 10, 0, 0, 0, noise);
        draw(gray_picture, map, 320, 240, 0, 10, 0, 0, noise);
        const double before = AutoStoryScroll::screen_spread(plain_picture);
        check(
            before > 10 &&
            AutoStoryScroll::screen_spread(mosaic_picture) > 0.8 * before &&
            AutoStoryScroll::screen_spread(gray_picture) < 0.5 * before,
            "a fade to gray takes the picture's contrast, the mosaic leaves it"
        );
    }

    logger.log(
        "Auto Story test: the video tracker and the flash of a poisoned Pokemon (the map as a mosaic for 10 "
        "frames every five steps, the player walking on): of " + std::to_string(walks) + " walks with two "
        "flashes on the way " + std::to_string(followed) + " followed to the end (the map found again " +
        std::to_string(found_again) + " times), surfing " + std::to_string(surfing_followed) +
        "; of " + std::to_string(battles) + " battles on the way, with the lines of their transition sliding "
        "either way, " + std::to_string(battles_lost) + " lost for good and " +
        std::to_string(battles_right + late_battles_right) + " counted at their step; of " +
        std::to_string(walks) + " runs ending where the picture does not tell, " + std::to_string(stands_right) +
        " seen to stand at their tile; the flash after the last step, plain ground; a walk that nothing stopped "
        "goes by its timing when the map was lost on the way; running with late looks: " +
        std::to_string(late_runs_right) + " of " + std::to_string(late_runs) + " runs and " +
        std::to_string(late_battles_counted) + " of " + std::to_string(late_battles_all) + " battles counted right; over planks "
        "beside water with looks 300 to 500 ms late: " + std::to_string(plank_runs_right) + " of " +
        std::to_string(plank_runs) + " runs counted right): " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}



//  Bait, rocks and balls in the Safari Zone: Pokemon Automation's table of
//  Safari actions, which the AutoStory follows for a species it wants,
//  against the game's own rules (PokemonFRLG_AutoStorySafari.h). The files
//  are read here as SafariOptimalAction reads them, from the resources this
//  build is packaged with.
int check_safari_table(Logger& logger){
    using namespace NintendoSwitch;
    using namespace NintendoSwitch::PokemonFRLG;
    namespace Safari = AutoStorySafari;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Auto Story test: failed: " + what, COLOR_RED);
        }
    };

    //  The game's numbers.
    auto about = [](double value, double wanted){ return std::abs(value - wanted) < 0.0006; };
    check(
        Safari::catch_factor(30) == 2 && Safari::catch_factor(45) == 3 && Safari::catch_factor(255) == 20 &&
        Safari::escape_factor(125) == 9 && Safari::escape_factor(25) == 2,
        "the catch factor and the escape factor of a species"
    );
    check(
        about(Safari::ball_chance(2), 0.0490) && about(Safari::ball_chance(3), 0.0809) &&
        about(Safari::ball_chance(20), 0.5028),
        "what a SAFARI BALL catches at full HP"
    );
    check(
        about(Safari::flee_chance(9, 0, 0), 0.45) && about(Safari::flee_chance(9, 3, 0), 0.10) &&
        about(Safari::flee_chance(9, 0, 3), 0.90) && about(Safari::flee_chance(2, 3, 0), 0.05),
        "how often a wild Pokemon flees: as it is, eating, angry"
    );
    check(
        Safari::table_name("nidoran-f") == "nidoran" && Safari::table_name("nidoran-m") == "nidoran" &&
        Safari::table_name("nidorina") == "nidorina" && Safari::table_name("chansey") == "chansey",
        "the two NIDORANs are one in the table"
    );
    {
        //  One turn, by hand: a ball at a CHANSEY with one ball left, and
        //  bait before it (it stays 55 times in 100, and the ball is then
        //  thrown at catch factor 3).
        const double ball = Safari::catch_odds(30, 125, {}, 1);
        const double bait_first = Safari::catch_odds(30, 125, {Safari::Action::BAIT}, 1);
        check(
            about(ball, Safari::ball_chance(2)) && about(bait_first, 0.55 * Safari::ball_chance(3)),
            "the odds of one ball, and of bait and one ball"
        );
    }

    //  The table.
    std::set<std::string> known;
    for (const Safari::Species& one : Safari::species()){
        known.insert(one.name);
    }
    check(known == SAFARI_ZONE_POKEMON_SUBSET, "the species of the table are the ones whose rates are known here");

    const std::string folder = RESOURCE_PATH() + "PokemonFRLG/SafariOptimalAction/International/";
    size_t files = 0;
    size_t cases = 0;
    size_t worse = 0;
    size_t odd_rows = 0;
    double chansey_table = 0;
    double chansey_balls = 0;
    double least_gain_45 = 1;
    bool chansey_bait_first = false;
    bool nidoran_balls_only = false;
    std::string problem;
    for (const Safari::Species& one : Safari::species()){
        const std::string path = folder + safari_table_file(one.name);
        std::vector<std::vector<Safari::Action>> table;
        try{
            JsonValue json = load_json_file(path);
            for (const JsonValue& row_value : json.to_array_throw(path)){
                std::vector<Safari::Action>& row = table.emplace_back();
                for (const JsonValue& action_value : row_value.to_array_throw(path)){
                    const int64_t action = action_value.to_integer_throw(path);
                    if (action < 0 || action > 2){
                        odd_rows++;
                    }
                    row.emplace_back(
                        action == 1 ? Safari::Action::BAIT : (action == 2 ? Safari::Action::ROCK : Safari::Action::BALL)
                    );
                }
            }
        }catch (const Exception& e){
            problem = e.to_str();
            continue;
        }
        if ((int)table.size() != Safari::BALLS_A_GAME){
            problem = path + ": " + std::to_string(table.size()) + " rows";
            continue;
        }
        files++;
        for (int balls = 1; balls <= Safari::BALLS_A_GAME; balls++){
            const std::vector<Safari::Action>& row = table[(size_t)balls - 1];
            const double with_table = Safari::catch_odds(one.catch_rate, one.flee_rate, row, balls);
            const double balls_alone = Safari::catch_odds(one.catch_rate, one.flee_rate, {}, balls);
            cases++;
            if (with_table < balls_alone - 1e-9){
                worse++;
            }
            if (balls != Safari::BALLS_A_GAME){
                continue;
            }
            const std::string name = one.name;
            if (name == "chansey"){
                chansey_table = with_table;
                chansey_balls = balls_alone;
                chansey_bait_first = row.size() > 2 && row[0] == Safari::Action::BAIT && row[1] == Safari::Action::BAIT;
            }
            if (name == "nidoran"){
                nidoran_balls_only = std::count(row.begin(), row.end(), Safari::Action::BAIT) == 0;
            }
            if (one.catch_rate == 45 && one.flee_rate == 125){
                least_gain_45 = std::min(least_gain_45, with_table - balls_alone);
            }
        }
    }
    check(
        files == Safari::species().size() && odd_rows == 0,
        "Pokemon Automation's table of Safari actions: a file for each species, 30 rows each, balls, bait and "
        "rocks" + (problem.empty() ? std::string() : " (" + problem + ")")
    );
    check(
        files > 0 && worse == 0,
        "by the game's rules the table is never worse than balls alone (" + std::to_string(worse) + " of " +
        std::to_string(cases) + " cases)"
    );
    check(
        chansey_bait_first && chansey_table > 0.185 && chansey_balls < 0.105 && chansey_table > 1.8 * chansey_balls,
        "a CHANSEY with 30 balls: bait first, and caught nearly twice as often as with balls alone"
    );
    check(
        least_gain_45 > 0.02 && least_gain_45 < 0.5,
        "the species with catch rate 45 that flee as fast (KANGASKHAN, TAUROS, SCYTHER, PINSIR, DRAGONAIR): "
        "caught more often with the table"
    );
    check(nidoran_balls_only, "a NIDORAN: balls only, as before");

    logger.log(
        "Auto Story test: bait, rocks and balls in the Safari Zone (Pokemon Automation's table of Safari actions "
        "by the game's own rules: " + std::to_string(files) + " species, 1 to 30 SAFARI BALLs left, worse than "
        "balls alone in " + std::to_string(worse) + " of " + std::to_string(cases) + " cases; with 30 balls a "
        "CHANSEY is caught " + std::to_string((int)(chansey_table * 1000 + 0.5)) + " times in 1000, with balls "
        "alone " + std::to_string((int)(chansey_balls * 1000 + 0.5)) + " times): " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


//  The next steps of the POKeDEX collection (experimental): fishing, laps
//  over the water and from rock to rock, Pokemon that are given. What a
//  cast of a rod says (PokemonFRLG_AutoStoryFishing.h), and the story's
//  data as the program plays it: the places fished at, the laps and their
//  steps, the ways to the rods, the scenes of the gifts. And the segments
//  before them, step for step where they were: a save made in one of them
//  with an earlier build goes on where it was.
int check_next_steps(Logger& logger){
    using namespace NintendoSwitch;
    using namespace NintendoSwitch::PokemonFRLG;
    namespace Fishing = AutoStoryFishing;
    using Fishing::Cast;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Auto Story test: failed: " + what, COLOR_RED);
        }
    };

    //  The rods: their descriptions in the bag, as the program reads them.
    const std::string old_rod = "an old and beat-up fishing rod. use it by any body of water to fish for wild pok\xc3\xa9mon.";
    const std::string good_rod = "a new, good-quality fishing rod. use it by any body of water to fish for wild pok\xc3\xa9mon.";
    const std::string super_rod = "an awesome, high-tech fishing rod. use it by any body of water to fish for wild pok\xc3\xa9mon.";
    const std::string rods[3] = {old_rod, good_rod, super_rod};
    check(
        Fishing::is_rod(0) && Fishing::is_rod(2) && !Fishing::is_rod(-1) && !Fishing::is_rod(3) &&
        std::string(Fishing::rod_name(1)) == "GOOD ROD" && std::string(Fishing::rod_name(2)) == "SUPER ROD",
        "the rods by their numbers"
    );
    {
        bool own = true;
        bool others = true;
        for (int rod = 0; rod < Fishing::ROD_COUNT; rod++){
            for (int text = 0; text < Fishing::ROD_COUNT; text++){
                const bool match = Fishing::is_rod_description(rod, rods[text]);
                (rod == text ? own : others) &= rod == text ? match : !match;
            }
        }
        check(own, "each rod is found by its own description");
        check(others, "no rod is taken for another");
    }
    check(
        Fishing::is_rod_description(1, "a new, good quality fishing rod. use it by any body of water") &&
        Fishing::is_rod_description(2, "an awesome, high tech fishing rod.") &&
        Fishing::is_rod_description(0, "an old and beat up fishing rod."),
        "a rod's description with its hyphen read as a space"
    );
    check(
        Fishing::is_rod_description(1, "i new \"quality fishing rod. use it by any body of water to fish for wild pokamon.") &&
        !Fishing::is_rod_description(0, "i new \"quality fishing rod. use it by any body of water to fish for wild pokamon."),
        "the GOOD ROD's description without its \"good-\""
    );
    check(
        !Fishing::is_rod_description(1, "a device that indicates trainers who want to battle. the battery charges while traveling.") &&
        !Fishing::is_rod_description(2, "a folding bicycle that is faster than the running shoes.") &&
        !Fishing::is_rod_description(1, "") && !Fishing::is_rod_description(7, good_rod),
        "other key items are no rod"
    );

    //  A cast.
    check(
        Fishing::read_cast("not even a nibble\xe2\x80\xa5") == Cast::NO_BITE &&
        Fishing::read_cast("not even a nibble..") == Cast::NO_BITE &&
        Fishing::read_cast("it got away..") == Cast::NO_BITE,
        "a cast without a bite"
    );
    check(
        Fishing::read_cast("a pok\xc3\xa9mon's on the hook!") == Cast::BITE &&
        Fishing::read_cast("a pokemon s on the hook") == Cast::BITE,
        "a bite"
    );
    //  The bite's text while it still prints (17 November: read as another
    //  text 30 times, with a B on it): the beginning of it is waited for.
    check(
        Fishing::bite_printing("a pokemon") && Fishing::bite_printing("a pokamon's on the h") &&
        Fishing::bite_printing("a pok\xc3\xa9mon's on t") && Fishing::bite_printing("a pokemon\"") &&
        Fishing::bite_printing("a pokemon's on the hoo") &&
        !Fishing::bite_printing("a pok") && !Fishing::bite_printing("a pokedex") &&
        !Fishing::bite_printing("a pokemon center") && !Fishing::bite_printing("") &&
        !Fishing::bite_printing("repel's effect wore off...") &&
        Fishing::read_cast("a pokemon's on") == Cast::NOTHING_YET &&
        Fishing::read_cast("a pokamon's on the ho") == Cast::NOTHING_YET &&
        Fishing::read_cast("a pokemon's on the hook!") == Cast::BITE,
        "the bite's text while it still prints is waited for"
    );
    check(
        Fishing::read_cast("") == Cast::NOTHING_YET && Fishing::read_cast(". . . .") == Cast::NOTHING_YET &&
        Fishing::read_cast("\xc2\xb7 \xc2\xb7 \xc2\xb7 e") == Cast::NOTHING_YET &&
        Fishing::read_cast(super_rod) == Cast::NOTHING_YET,
        "the dots of a cast, and the bag still closing"
    );
    check(
        Fishing::read_cast("oak: red! there's a time and place for everything! but not now.") == Cast::NOT_HERE &&
        Fishing::read_cast("repel's effect wore off...") == Cast::OTHER,
        "where no rod can be cast, and a text that is not of fishing"
    );
    check(
        !Fishing::no_bite_at_all(0) && !Fishing::no_bite_at_all(Fishing::CASTS_WITHOUT_A_BITE - 1) &&
        Fishing::no_bite_at_all(Fishing::CASTS_WITHOUT_A_BITE) && Fishing::CASTS_WITHOUT_A_BITE >= 18,
        "casts in a row without a bite"
    );

    //  A fishing place's list, and which species it is worth a wait for.
    {
        const char* vermilion_good_rod = "horsea:60:20,krabby:20:60,magikarp:20:20";
        const char* five_island = "gyarados:15:15,horsea:40:0,kingler:0:4,seadra:4:0,shellder:40:0,staryu:0:40";
        const std::map<std::string, int> fire_red = story_place_species(five_island, 0);
        const std::map<std::string, int> leaf_green = story_place_species(five_island, 1);
        check(
            story_place_species(vermilion_good_rod, 0).size() == 3 && fire_red.size() == 4 && leaf_green.size() == 3 &&
            fire_red.count("seadra") != 0 && leaf_green.count("seadra") == 0 && leaf_green.count("kingler") != 0,
            "a fishing place's list in each game"
        );
        //  SEADRA: 4 in 100 where it bites at all (waited for); a PSYDUCK
        //  that bites 5 in 100 and is 3 in 10 in the grass elsewhere: not.
        check(story_place_worth(4, 4) && !story_place_worth(5, 30) && story_place_worth(15, 15), "a rare one that is rare everywhere is waited for");
    }

    //  The story's data.
    const StoryScript& script = AutoStoryData::story_CHARMANDER();
    auto leg_faces = [&](const StoryStep& walk, DpadPosition direction){
        if (walk.type != StepType::WALK || walk.leg < 0 || (size_t)walk.leg >= script.leg_count){
            return false;
        }
        const StoryLeg& leg = script.leg(walk.leg);
        return leg.end == LegEnd::INTERACT && leg.face == direction;
    };
    int fishing_places = 0;
    bool fishing_fine = true;
    int lap_places = 0;
    int lap_steps = 0;
    bool laps_fine = true;
    int rod_ways = 0;
    bool rod_ways_fine = true;
    int gifts = 0;
    bool gifts_fine = true;
    int patient_talks = 0;
    bool patient_fine = true;
    int woken = 0;
    std::string gift_names;
    for (size_t s = 0; s < script.segment_count; s++){
        const StorySegment& segment = script.segments[s];
        for (size_t k = 0; k < segment.step_count; k++){
            const StoryStep& step = script.step(segment, k);
            if (step.type == StepType::DEX && step.p2 > 0 && (step.p2 & 4) != 0){
                //  Fishing: for the table, a rod the story fetches, the
                //  walk before it ending with the player facing the water.
                fishing_places++;
                //  (7: in a Safari Game too, build 52.)
                fishing_fine &= (step.p2 == 6 || step.p2 == 7) && (step.p4 == 1 || step.p4 == 2) && step.dir != DPAD_NONE &&
                    !story_place_species(step.text, 0).empty() && step.p0 > 0 && step.p1 > 0 &&
                    k > 0 && leg_faces(script.step(segment, k - 1), step.dir);
            }
            if (step.type == StepType::DEX && step.p2 > 0 && (step.p2 & 8) != 0){
                //  Laps: for the table, their steps in the same segment,
                //  walks and YES answers (SURF, ROCK SMASH) and waits only,
                //  and a step after them (the way back).
                lap_places++;
                const size_t count = (size_t)std::max(0, (int)step.p4);
                bool fine = step.p2 == 10 && count > 0 && k + count + 1 < segment.step_count &&
                    !story_place_species(step.text, 0).empty() && step.p0 > 0 && step.p1 > 0;
                bool walks = false;
                for (size_t n = 1; fine && n <= count; n++){
                    const StoryStep& lap = script.step(segment, k + n);
                    fine &= lap.type == StepType::WALK || lap.type == StepType::TALK_YES || lap.type == StepType::WAIT;
                    walks |= lap.type == StepType::WALK;
                }
                laps_fine &= fine && walks;
                lap_steps += (int)count;
            }
            if (step.type == StepType::SKIP_IF_ITEM && step.p2 > 0){
                //  The way to a rod (p2 > 0; build 54: the way to the LAX
                //  INCENSE has p2 0 and is none): skipped when nothing is fished for with
                //  it (the step before), and when the bag has it. Both skip
                //  to the segment's end; the one who gives it may have given
                //  it before.
                rod_ways++;
                bool fine = k == 1 && step.p2 >= 2 && step.p2 <= 3 && step.p1 == 1 &&
                    k + 1 + (size_t)std::max(0, (int)step.p0) == segment.step_count;
                if (fine){
                    const StoryStep& before = script.step(segment, 0);
                    fine = before.type == StepType::SKIP_IF_COLLECTED && before.p1 == step.p2 && before.p0 == step.p0 + 1;
                }
                bool asked = false;
                bool places = false;
                for (size_t n = k + 1; n < segment.step_count; n++){
                    const StoryStep& later = script.step(segment, n);
                    asked |= later.type == StepType::TALK_YES && later.p0 > 0 && (later.p0 & 1) != 0;
                }
                for (size_t n = 0; n < script.step_count; n++){
                    const StoryStep& place = script.steps[n];
                    places |= place.type == StepType::DEX && place.p2 > 0 && (place.p2 & 4) != 0 && place.p4 == step.p2 - 1;
                }
                rod_ways_fine &= fine && asked && places;
            }
            if (step.type == StepType::GOT){
                //  A gift: counted after the scene that hands it over, in a
                //  segment that is skipped as a whole once the table has it.
                gifts++;
                gift_names += (gift_names.empty() ? "" : ", ") + std::string(step.text);
                const StoryStep& first = script.step(segment, 0);
                gifts_fine &= k > 0 && script.step(segment, k - 1).type == StepType::CUTSCENE &&
                    script.step(segment, k - 1).p4 == 1 &&
                    first.type == StepType::SKIP_IF_OWNED && std::string(first.text) == step.text && first.p1 == 1 &&
                    1 + (size_t)std::max(0, (int)first.p0) == segment.step_count;
            }
            if ((step.type == StepType::TALK || step.type == StepType::TALK_YES) && step.p1 > 0){
                //  Someone who walks around: A where he comes by.
                patient_talks++;
                patient_fine &= step.p1 >= 60 && step.p2 != 1 && k > 0 &&
                    script.step(segment, k - 1).type == StepType::WALK &&
                    script.leg(script.step(segment, k - 1).leg).end == LegEnd::INTERACT;
            }
            if (step.type == StepType::BATTLE && step.p1 == 2 && step.p2 > 0 && (step.p2 & 4) != 0 && k >= 2 &&
                script.step(segment, k - 1).type == StepType::CUTSCENE &&
                script.step(segment, k - 2).type == StepType::TALK_YES &&
                script.step(segment, 0).type == StepType::SKIP_IF_OWNED
            ){
                //  One that is woken with a YES and may be left asleep.
                woken++;
            }
        }
    }
    check(fishing_places == 15 && fishing_fine, "the places fished at, in the story's data");
    check(lap_places == 4 && laps_fine, "the laps and their steps, in the story's data");
    check(rod_ways == 2 && rod_ways_fine, "the ways to the fishing rods");
    check(gifts == 4 && gifts_fine, "the Pokemon that are given, and their scenes");
    //  The doctor of the Cinnabar Lab 6 times, the woman with HM02 in the
    //  Route 16 house twice (in the story and after it).
    check(patient_talks == 8 && patient_fine, "the talks with someone who walks around");
    check(woken == 1, "the SNORLAX that may be left asleep");

    //  The towns before the next steps: as many steps as in build 31 (a
    //  save in one of them is at the same step). C20_02_CERULEAN had 144: out of
    //  its cave by the ESCAPE ROPE since 2 January 2027, and a save of the builds
    //  before is carried over (story_step_from_rope_data()).
    {
        struct Town{
            const char* id;
            size_t steps;
        };
        const Town towns[] = {
            {"C20_01_START", 1}, {"C20_01B_MONEY", 85}, {"C20_02_CERULEAN", 147}, {"C20_03_MT_MOON", 50},
            {"C20_04_VIRIDIAN", 84}, {"C20_05_VICTORY_ROAD", 26}, {"C20_06_ROUTE10", 66}, {"C20_07_LAVENDER", 136},
            {"C20_08_CELADON", 28}, {"C20_09_FUCHSIA", 296}, {"C20_10_CINNABAR", 74}, {"C20_11_VERMILION_SEVII", 628},
        };
        bool same = true;
        size_t found = 0;
        size_t last_town = 0;
        size_t next_steps = 0;
        for (size_t s = 0; s < script.segment_count; s++){
            const std::string id = script.segments[s].id;
            for (const Town& town : towns){
                if (id == town.id){
                    found++;
                    last_town = s;
                    same &= script.segments[s].step_count == town.steps;
                }
            }
        }
        for (size_t s = last_town + 1; s < script.segment_count; s++){
            next_steps += std::string(script.segments[s].id).rfind("C20_", 0) == 0 ? 1 : 0;
        }
        check(found == std::size(towns) && same, "the towns of the collection have the steps that a save in one of them counts on");
        check(next_steps == 116 && last_town + 1 + next_steps == script.segment_count, "the next steps come after the towns");
    }

    logger.log(
        "Auto Story test: the next steps of the collection (what a cast of a rod says; in the story's data " +
        std::to_string(fishing_places) + " visits of places fished at, " + std::to_string(lap_places) +
        " of laps with " + std::to_string(lap_steps) + " steps, " + std::to_string(rod_ways) + " ways to a rod, " +
        std::to_string(gifts) + " gifts (" + gift_names + "), " + std::to_string(woken) + " woken with the POKe FLUTE): " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}

//  A place of the collection whose visit fails twice in a row is left out
//  for the run, and so is the way to a fishing rod (build 33): the place of
//  a check, the count of the failures, and in the story's data which checks
//  are one trip from a nurse and back.
//  HITMONTOP by vitamins and the number in the Game Corner's coins window (build 57,
//  experimental): the pure parts of both (PokemonFRLG_AutoStoryBoxes.h,
//  PokemonFRLG_AutoStoryCoins.h), and the steps the story's data has for them.
int check_vitamins_and_coins(Logger& logger){
    using namespace NintendoSwitch;
    using namespace NintendoSwitch::PokemonFRLG;
    namespace Boxes = AutoStoryBoxes;
    namespace Coins = AutoStoryCoins;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Auto Story test: failed: " + what, COLOR_RED);
        }
    };

    //  The 25 natures: what they do to the Attack and the Defense.
    {
        struct Nature{
            const char* name;
            int attack;
            int defense;
        };
        static const Nature natures[] = {
            {"Hardy", 100, 100}, {"Lonely", 110, 90}, {"Brave", 110, 100}, {"Adamant", 110, 100}, {"Naughty", 110, 100},
            {"Bold", 90, 110}, {"Docile", 100, 100}, {"Relaxed", 100, 110}, {"Impish", 100, 110}, {"Lax", 100, 110},
            {"Timid", 90, 100}, {"Hasty", 100, 90}, {"Serious", 100, 100}, {"Jolly", 100, 100}, {"Naive", 100, 100},
            {"Modest", 90, 100}, {"Mild", 100, 90}, {"Quiet", 100, 100}, {"Bashful", 100, 100}, {"Rash", 100, 100},
            {"Calm", 90, 100}, {"Gentle", 100, 90}, {"Sassy", 100, 100}, {"Careful", 100, 100}, {"Quirky", 100, 100},
        };
        size_t fine = 0;
        for (const Nature& nature : natures){
            int attack = 0;
            int defense = 0;
            fine += Boxes::nature_percent(nature.name, attack, defense) && attack == nature.attack && defense == nature.defense;
        }
        int attack = 0;
        int defense = 0;
        check(
            fine == std::size(natures) && std::size(natures) == 25 &&
            Boxes::nature_percent("ADAMANT", attack, defense) && attack == 110 && defense == 100 &&
            !Boxes::nature_percent("Dreamy", attack, defense) && !Boxes::nature_percent("", attack, defense),
            "the natures of the game and what they do to the Attack and the Defense (five raise and five lower "
            "each stat, the rest of the 25 leave the pair as it is)"
        );
    }

    //  The stat formula, and what a vitamin adds to it.
    check(
        Boxes::tyrogue_stat(20, 19, 100) == 22 && Boxes::tyrogue_stat(20, 20, 100) == 23 &&
        Boxes::tyrogue_stat(20, 19, 110) == 24 && Boxes::tyrogue_stat(20, 19, 90) == 19 &&
        Boxes::vitamin_x(10, 5, 3) == 18 && Boxes::vitamin_x(10, 24, 8) == 35 && Boxes::vitamin_x(10, 0, 0) == 10 &&
        Boxes::vitamin_x(31, 0, 20) == 56,
        "a TYROGUE's Attack and Defense by the game's formula; 10 EVs a vitamin, no more than 100"
    );

    //  What the aim says about readings that cannot be (no vitamins), and about one that is.
    {
        const Boxes::VitaminAim nothing = Boxes::vitamin_aim(
            Boxes::VitaminGoal::ATTACK_EQUALS_DEFENSE, 19, 20, 3, 4, 100, 100, 0, 0
        );
        const Boxes::VitaminAim same = Boxes::vitamin_aim(
            Boxes::VitaminGoal::ATTACK_EQUALS_DEFENSE, 19, 20, 22, 22, 100, 100, 0, 0
        );
        const Boxes::VitaminAim iron = Boxes::vitamin_aim(
            Boxes::VitaminGoal::DEFENSE_ABOVE_ATTACK, 19, 20, 22, 20, 100, 100, 0, 0
        );
        check(
            nothing.chance < 0 && nothing.protein == 0 && nothing.iron == 0 &&
            same.chance > 0 && same.chance <= 1 && same.attack_fits > 0 && same.defense_fits > 0 &&
            iron.protein == 0 && iron.iron > 0 && iron.chance > 0.5,
            "no vitamins for stats that no IV and EVs make; IRONs only for a HITMONCHAN when the Attack leads (22 against 20: 5 to 7 of them)"
        );
    }

    //  2000 TYROGUE (a fixed sequence of numbers, IVs 0 to 31, EVs of the fights 0 to 24, a nature, then the EVs
    //  of the last fights to level 20): left alone, with the vitamins of two readings for a HITMONTOP, and with
    //  IRONs for a HITMONCHAN.
    {
        uint64_t state = 0x2545F4914F6CDD1DULL;
        auto next = [&](int below){
            state = state * 6364136223846793005ULL + 1442695040888963407ULL;
            return (int)((state >> 33) % (uint64_t)below);
        };
        static const char* const natures[] = {
            "Hardy", "Lonely", "Brave", "Adamant", "Naughty", "Bold", "Docile", "Relaxed", "Impish", "Lax", "Timid",
            "Hasty", "Serious", "Jolly", "Naive", "Modest", "Mild", "Quiet", "Bashful", "Rash", "Calm", "Gentle",
            "Sassy", "Careful", "Quirky"
        };
        const int trials = 2000;
        int unaided_top = 0;
        int aimed_top = 0;
        int unaided_chan = 0;
        int aimed_chan = 0;
        long vitamins = 0;
        bool within = true;
        for (int t = 0; t < trials; t++){
            int ap = 100;
            int dp = 100;
            Boxes::nature_percent(natures[next(25)], ap, dp);
            const int iva = next(32);
            const int ivd = next(32);
            const int eba = next(Boxes::BATTLE_EV_MAX + 1);
            const int ebd = next(Boxes::BATTLE_EV_MAX + 1);
            const int noise_a = next(3);
            const int noise_d = next(2);
            const int a20 = Boxes::tyrogue_stat(Boxes::vitamin_x(iva, eba + noise_a, 0), 20, ap);
            const int d20 = Boxes::tyrogue_stat(Boxes::vitamin_x(ivd, ebd + noise_d, 0), 20, dp);
            unaided_top += a20 == d20;
            unaided_chan += d20 > a20;
            for (int goal = 0; goal < 2; goal++){
                const Boxes::VitaminGoal kind = goal == 0
                    ? Boxes::VitaminGoal::ATTACK_EQUALS_DEFENSE : Boxes::VitaminGoal::DEFENSE_ABOVE_ATTACK;
                int protein = 0;
                int iron = 0;
                for (int round = 0; round < 2; round++){
                    const int a19 = Boxes::tyrogue_stat(Boxes::vitamin_x(iva, eba, protein), 19, ap);
                    const int d19 = Boxes::tyrogue_stat(Boxes::vitamin_x(ivd, ebd, iron), 19, dp);
                    const Boxes::VitaminAim aim = Boxes::vitamin_aim(kind, 19, 20, a19, d19, ap, dp, protein, iron);
                    within &= aim.chance >= 0 && aim.chance <= 1 && aim.protein >= 0 && aim.iron >= 0 &&
                        protein + aim.protein <= Boxes::VITAMIN_MAX_EACH && iron + aim.iron <= Boxes::VITAMIN_MAX_EACH &&
                        (goal == 1 ? aim.protein == 0 : true);
                    if (aim.chance < 0 || (aim.protein == 0 && aim.iron == 0)){
                        break;
                    }
                    protein += aim.protein;
                    iron += aim.iron;
                }
                const int a = Boxes::tyrogue_stat(Boxes::vitamin_x(iva, eba + noise_a, protein), 20, ap);
                const int d = Boxes::tyrogue_stat(Boxes::vitamin_x(ivd, ebd + noise_d, iron), 20, dp);
                if (goal == 0){
                    aimed_top += a == d;
                    vitamins += protein + iron;
                }else{
                    aimed_chan += d > a;
                }
            }
        }
        const double top_unaided = unaided_top / (double)trials;
        const double top_aimed = aimed_top / (double)trials;
        const double chan_unaided = unaided_chan / (double)trials;
        const double chan_aimed = aimed_chan / (double)trials;
        check(
            within && top_unaided > 0.05 && top_unaided < 0.20 && top_aimed > 0.55 && top_aimed < 0.85 &&
            chan_unaided > 0.30 && chan_unaided < 0.60 && chan_aimed > 0.70 && vitamins / (double)trials < 6.0,
            "the vitamins' aim on " + std::to_string(trials) + " TYROGUE: a HITMONTOP in " +
            std::to_string((int)(top_unaided * 100 + 0.5)) + "% left alone, " + std::to_string((int)(top_aimed * 100 + 0.5)) +
            "% aimed (" + std::to_string(vitamins / (double)trials) + " vitamins each); a HITMONCHAN in " +
            std::to_string((int)(chan_unaided * 100 + 0.5)) + "% and " + std::to_string((int)(chan_aimed * 100 + 0.5)) + "%"
        );
    }

    //  The coins window: numbers drawn as the game does (the glyphs of the small font on white, dark grey with a
    //  light grey shadow), at the scales of a capture, a pixel off, with noise.
    {
        uint64_t state = 12345;
        auto noise = [&](int amount){
            state = state * 6364136223846793005ULL + 1442695040888963407ULL;
            return (int)((state >> 33) % (uint64_t)(2 * amount + 1)) - amount;
        };
        auto draw = [&](int value, int width, int height, int off_x, int off_y){
            std::vector<uint8_t> image((size_t)width * (size_t)height, 255);
            const double sx = (double)width / Coins::CROP_W;
            const double sy = (double)height / Coins::CROP_H;
            std::string number = std::to_string(value);
            while ((int)number.size() < Coins::SLOTS){
                number = " " + number;
            }
            for (int y = 0; y < height; y++){
                for (int x = 0; x < width; x++){
                    const int gx = (int)std::floor((x + 0.5) / sx + Coins::CROP_X - off_x) - Coins::DIGIT_X;
                    const int gy = (int)std::floor((y + 0.5) / sy + Coins::CROP_Y - off_y) - Coins::DIGIT_Y;
                    int v = 255;
                    if (gx >= 0 && gx < Coins::SLOTS * Coins::GLYPH_W && gy >= 0 && gy < Coins::GLYPH_H){
                        const char digit = number[(size_t)(gx / Coins::GLYPH_W)];
                        if (digit != ' '){
                            const char ch = Coins::glyph(digit - '0')[gy][gx % Coins::GLYPH_W];
                            v = ch == '#' ? 56 : ch == 'o' ? 216 : 255;
                        }
                    }
                    image[(size_t)y * (size_t)width + (size_t)x] = (uint8_t)std::max(0, std::min(255, v + noise(10)));
                }
            }
            return image;
        };
        static const int values[] = {0, 5, 49, 50, 99, 499, 549, 1049, 1234, 4999, 9549, 9949, 9999, 1000, 8888};
        static const int sizes[][2] = {{192, 66}, {160, 74}, {96, 33}, {256, 88}};
        int tried = 0;
        int read = 0;
        for (int value : values){
            for (const auto& size : sizes){
                for (int off_x = -1; off_x <= 1; off_x++){
                    for (int off_y = -1; off_y <= 0; off_y++){
                        const std::vector<uint8_t> image = draw(value, size[0], size[1], off_x, off_y);
                        const Coins::Reading reading = Coins::read_digits(image, size[0], size[1]);
                        tried++;
                        read += reading.ok && reading.value == value;
                    }
                }
            }
        }
        const std::vector<uint8_t> white((size_t)192 * 66, 255);
        std::vector<uint8_t> junk((size_t)192 * 66);
        for (uint8_t& v : junk){
            v = (uint8_t)(noise(127) + 127);
        }
        check(
            read == tried && !Coins::read_digits(white, 192, 66).ok && !Coins::read_digits(junk, 192, 66).ok &&
            !Coins::read_digits(white, 10, 10).ok,
            "the number in the coins window: " + std::to_string(read) + " of " + std::to_string(tried) +
            " drawings read right, a white window and noise read as nothing"
        );
        check(
            Coins::games_to_residue(50, 12) == 1 && Coins::games_to_residue(49, 12) == 0 &&
            Coins::games_to_residue(51, 12) == 2 && Coins::games_to_residue(99, 12) == 0 &&
            Coins::games_to_residue(148, 12) == 12 && Coins::games_to_residue(20, 12) == 0 &&
            Coins::games_to_residue(9549, 12) == 0 && Coins::games_to_residue(9999, 12) == 0,
            "the games of one COIN that bring the COINS to 49 modulo 50"
        );
        //  From 49 modulo 50 the clerk's packs end at 9999: 500 only below 9500, 50 only below 9950.
        int coins = 49;
        int big = 0;
        int small = 0;
        while (coins < 9500 && big < 19){
            coins += 500;
            big++;
        }
        while (coins < 9950 && small < 9){
            coins += 50;
            small++;
        }
        check(coins == 9999 && big == 19 && small == 9, "49 + 19 packs of 500 + 9 of 50 is 9999 with the clerk's limits");
    }

    //  The story's data.
    {
        const StoryScript& script = AutoStoryData::story_CHARMANDER();
        const StorySegment* vitamins = nullptr;
        const StorySegment* porygon = nullptr;
        size_t vitamins_at = 0;
        size_t level_20_at = 0;
        size_t wynaut_at = 0;
        for (size_t s = 0; s < script.segment_count; s++){
            const std::string id = script.segments[s].id;
            if (id == "C20_79B_VITAMINS"){
                vitamins = &script.segments[s];
                vitamins_at = s;
            }
            if (id == "C20_90_PORYGON"){
                porygon = &script.segments[s];
            }
            if (id == "C20_75_LEVEL_20"){
                level_20_at = s;
            }
            if (id == "C20_79_DAYCARE_14_WYNAUT"){
                wynaut_at = s;
            }
        }
        check(
            vitamins != nullptr && story_once_segment(script, *vitamins) &&
            script.step(*vitamins, 0).type == StepType::SKIP_IF_OWNED &&
            std::string(script.step(*vitamins, 0).text) == "hitmontop" &&
            wynaut_at + 1 == vitamins_at && vitamins_at + 2 == level_20_at,
            "the vitamins' segment: a once segment for HITMONTOP, between WYNAUT's egg and the fourth TYROGUE"
        );
        //  (Build 64) The fourth TYROGUE: a Day Care segment that is left out when the table has
        //  the HITMONTOP, whose trip is left out when a TYROGUE lies in the boxes already. The
        //  other TYROGUE (and every other egg of the Day Care) have no such check.
        {
            const StorySegment* fourth = nullptr;
            size_t day_care_outs = 0;
            size_t outs_with_boxes_check = 0;
            bool fourth_is_tyrogue_check = false;
            for (size_t s = 0; s < script.segment_count; s++){
                const StorySegment& segment = script.segments[s];
                const std::string id = segment.id;
                if (id == "C20_79C_DAYCARE_15_TYROGUE"){
                    fourth = &segment;
                }
                if (id.find("_DAYCARE_") == std::string::npos){
                    continue;
                }
                for (size_t k = 0; k < segment.step_count; k++){
                    const StoryStep& step = script.step(segment, k);
                    if (step.type != StepType::DAYCARE_OUT){
                        continue;
                    }
                    day_care_outs++;
                    if (step.p1 > 0){
                        outs_with_boxes_check++;
                        fourth_is_tyrogue_check = id == "C20_79C_DAYCARE_15_TYROGUE" &&
                            std::string(step.text) == "tyrogue" && step.p1 == 1;
                    }
                }
            }
            check(
                fourth != nullptr && story_once_segment(script, *fourth) &&
                script.step(*fourth, 0).type == StepType::SKIP_IF_OWNED &&
                std::string(script.step(*fourth, 0).text) == "hitmontop" && script.step(*fourth, 0).p1 == 1 &&
                day_care_outs == 16 && outs_with_boxes_check == 1 && fourth_is_tyrogue_check,
                "the fourth TYROGUE (build 64): a once segment for HITMONTOP; its Day Care trip is the only one "
                "of the sixteen that is left out when the boxes hold a TYROGUE"
            );
        }
        //  (23 December 2026) The two parents in the party's fifth and sixth place, and
        //  BULBASAUR's ZAPDOS there: until now no egg was ever bred with that team.
        {
            const Boxes::DaycareRoom charmander = Boxes::daycare_room({true, true, true, true});
            const Boxes::DaycareRoom bulbasaur = Boxes::daycare_room({true, true, true, true, false});
            const Boxes::DaycareRoom squirtle = Boxes::daycare_room({true, false, true, true, true, false});
            const Boxes::DaycareRoom sixth = Boxes::daycare_room({true, true, true, true, false, true});
            const Boxes::DaycareRoom two = Boxes::daycare_room({true, true, true, true, false, false});
            check(
                charmander.fits && charmander.waits == 0 && bulbasaur.fits && bulbasaur.waits == 5 &&
                !squirtle.fits && squirtle.stays == 5 && !sixth.fits && sixth.stays == 6 && !two.fits,
                "room for the Day Care's parents: CHARMANDER's team has it, BULBASAUR's when the one that is only "
                "carried along waits in the PC, SQUIRTLE's not as the story caught it"
            );
            //  (2 January 2027) SQUIRTLE's Cut helper goes behind the team in the collection:
            //  five in the places of BULBASAUR's team, and the boxes have room.
            {
                std::vector<StoryTeamMember> team(6);
                const char* const lines[6] = {"squirtle", "oddish", "voltorb", "eevee", "lapras", "zapdos"};
                for (size_t k = 0; k < 6; k++){
                    team[k].line = {lines[k]};
                    team[k].fights = k != 1 && k != 5;
                }
                const std::vector<StoryTeamMember> five = story_team_without_helper(team);
                bool places = story_has_cut_helper(team) && !story_has_cut_helper(five) && five.size() == 5 &&
                    story_team_without_helper(five).size() == 5 && story_slot_helper_last(2) == 6;
                std::vector<bool> fights;
                for (size_t k = 0; k < five.size(); k++){
                    fights.push_back(five[k].fights);
                }
                for (int slot = 1; places && slot <= 6; slot++){
                    places &= slot == 2 || five[(size_t)story_slot_helper_last(slot) - 1].line == team[(size_t)slot - 1].line;
                }
                const Boxes::DaycareRoom room = Boxes::daycare_room(fights);
                check(
                    places && five[(size_t)STORY_HELPER_STANDS_IN - 1].line.count("eevee") == 1 &&
                    room.fits && room.waits == 5,
                    "SQUIRTLE's Cut helper behind the team: each of the five is found, and the parents have room"
                );
                //  The steps name the places as they were: FLY from the one that is BULBASAUR's
                //  then, and the small trees are not in the way of what is out of a box.
                const StoryScript& squirtles = AutoStoryData::story_SQUIRTLE();
                const StoryScript& bulbasaurs = AutoStoryData::story_BULBASAUR();
                bool flies = squirtles.segment_count == bulbasaurs.segment_count;
                size_t flights = 0;
                std::string with_trees;
                std::string in_the_way;
                for (size_t s = 0; flies && s < squirtles.segment_count; s++){
                    const StorySegment& segment = squirtles.segments[s];
                    const StorySegment& other = bulbasaurs.segments[s];
                    if (segment.chapter < STORY_HELPER_LAST_FROM){
                        continue;
                    }
                    flies &= segment.step_count == other.step_count;
                    bool out = false;
                    for (size_t k = 0; flies && k < segment.step_count; k++){
                        const StoryStep& step = squirtles.step(segment, k);
                        const StoryStep& his = bulbasaurs.step(other, k);
                        if (step.type == StepType::FLY){
                            flights++;
                            flies &= his.type == StepType::FLY && story_slot_helper_last(step.p1) == his.p1;
                        }
                        flies &= step.type != StepType::TEACH_HM && step.type != StepType::FIELD_MOVE;
                        if (step.type == StepType::BOX_OUT && story_cuts_with_box_out(squirtles, segment, k)){
                            with_trees += (with_trees.empty() ? "" : ", ") + std::string(segment.id);
                        }
                        out |= step.type == StepType::LEVEL_OUT || step.type == StepType::EGG_ROOM ||
                            step.type == StepType::DAYCARE_OUT;
                        out &= step.type != StepType::LEVEL_IN && step.type != StepType::EGG_BACK &&
                            step.type != StepType::DAYCARE_END;
                        if (out && step.type == StepType::TALK_YES && std::string(step.label) == "Cut tree"){
                            in_the_way += (in_the_way.empty() ? "" : ", ") + std::string(segment.id);
                        }
                    }
                }
                check(
                    flies && flights > 100 && with_trees == "C20_28_TRADE_MR_MIME" && in_the_way.empty(),
                    "SQUIRTLE's collection flies with BULBASAUR's party place (" + std::to_string(flights) +
                    " flights), and only MR. MIME's trade has a small tree on the way (" + with_trees +
                    (in_the_way.empty() ? "" : "; in the way: " + in_the_way) + ")"
                );
            }
            //  The trip never flies, saves or heals with the member away, and it ends at the PC.
            size_t trips = 0;
            bool trips_fine = true;
            for (const StoryScript* story : {
                &AutoStoryData::story_CHARMANDER(), &AutoStoryData::story_BULBASAUR(), &AutoStoryData::story_SQUIRTLE()
            }){
                for (size_t s = 0; s < story->segment_count; s++){
                    const StorySegment& segment = story->segments[s];
                    for (size_t k = 0; k < segment.step_count; k++){
                        const StoryStep& out = story->step(segment, k);
                        if (out.type != StepType::DAYCARE_OUT){
                            continue;
                        }
                        trips++;
                        const size_t end = k + (size_t)out.p0;
                        int hatches = 0;
                        for (size_t j = k + 1; j <= end && j < segment.step_count; j++){
                            const StoryStep& step = story->step(segment, j);
                            trips_fine &= step.type != StepType::FLY && step.type != StepType::SAVE && step.type != StepType::HEAL;
                            hatches += step.type == StepType::HATCH && step.p0 >= 2000 ? 1 : 0;
                        }
                        trips_fine &= hatches == 1 && end + 1 < segment.step_count &&
                            story->step(segment, end).type == StepType::DAYCARE_END;
                    }
                }
            }
            check(
                trips == 48 && trips_fine,
                "the trips to the Day Care (" + std::to_string(trips) + " in the three stories): one egg hatches in "
                "each, no FLY, nurse or save before the PC is reached again"
            );
            //  What the woman asks: 100 and 100 for each level, a point for each step.
            const int pichu = Boxes::DAYCARE_EGG_STEPS + 3605;
            check(
                Boxes::daycare_fee("pikachu", 3, pichu) == 1600 && Boxes::daycare_fee("ditto", 58, pichu) == 200 &&
                Boxes::daycare_fee("jigglypuff", 5, pichu) == 1600 && Boxes::daycare_fee("ditto", 100, pichu) == 100 &&
                Boxes::daycare_fee("pikachu", -1, pichu) == 1700 && Boxes::daycare_fee("ditto", 58, 0) == 100,
                "the Day Care's fee: a PIKACHU of level 3 gains fifteen levels in 6305 steps, a DITTO of level 58 one"
            );
            check(
                Boxes::daycare_money(932, 1800, true) == Boxes::DaycareMoney::EARN_FIRST &&
                Boxes::daycare_money(932, 1800, false) == Boxes::DaycareMoney::TOO_LITTLE &&
                Boxes::daycare_money(0, 200, true) == Boxes::DaycareMoney::EARN_FIRST &&
                Boxes::daycare_money(1800, 1800, true) == Boxes::DaycareMoney::ENOUGH &&
                Boxes::daycare_money(-1, 1800, true) == Boxes::DaycareMoney::ENOUGH,
                "the money for the Day Care: earned first when a counter showed too little, no trip without it, "
                "and a trip when no counter was seen"
            );
        }
        if (vitamins != nullptr){
            int protein = 0;
            int iron = 0;
            int rematches = 0;
            int wins = 0;
            int item_skips = 0;
            bool buys_after = true;
            bool seen_buy = false;
            for (size_t k = 0; k < vitamins->step_count; k++){
                const StoryStep& step = script.step(*vitamins, k);
                if (step.type == StepType::BUY){
                    seen_buy = true;
                    protein += step.p0 == 1 && step.p1 == 9 ? 1 : 0;
                    iron += step.p0 == 2 && step.p1 == 9 ? 1 : 0;
                }
                if (step.type == StepType::REMATCH){
                    rematches++;
                    wins += step.p0;
                    buys_after &= !seen_buy;
                }
                if (step.type == StepType::SKIP_IF_ITEM){
                    item_skips++;
                    buys_after &= std::string(step.text) == "base attack|base atta";
                }
            }
            check(
                protein == 1 && iron == 1 && rematches == 4 && wins == 18 && item_skips == 1 && buys_after,
                "the vitamins' segment: 18 battles with Lady Gillian (176400) before nine PROTEINs and nine IRONs "
                "from the fifth floor's clerk, all skipped with a PROTEIN in the bag"
            );
        }
        if (porygon != nullptr){
            std::string modes;
            int packs_big = 0;
            int packs_small = 0;
            for (size_t k = 0; k < porygon->step_count; k++){
                const StoryStep& step = script.step(*porygon, k);
                if (step.type != StepType::COINS){
                    continue;
                }
                modes += (char)('0' + step.p0);
                if (step.p0 == 0){
                    packs_big += (int)step.p1;
                    packs_small += (int)step.p2;
                }
            }
            check(
                modes == "0" "343434343434" "0" "2" "1212121212121212121212121212" &&
                packs_big == 19 && packs_small == 10,
                "the Game Corner's steps: a pack of 50, six rounds of a look at the coins' clerk and the machine's "
                "games of one COIN, the packs (19 of 500, 9 of 50), the prizes' clerk first, and the 14 rounds of "
                "build 56 as they were"
            );
        }
    }

    logger.log(
        "Auto Story test: the vitamins' aim and the coins window: " + std::to_string(checks - wrong) + " of " +
        std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}


int check_leave_out(Logger& logger){
    using namespace NintendoSwitch;
    using namespace NintendoSwitch::PokemonFRLG;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Auto Story test: failed: " + what, COLOR_RED);
        }
    };

    check(
        story_trip_place("FishViridian?") == "FishViridian" &&
        story_trip_place("FishViridian_Visit2?") == "FishViridian" &&
        story_trip_place("CollectCeruleanCaveB1F_Visit3?") == "CollectCeruleanCaveB1F" &&
        story_trip_place("CollectSafariCenter2?") == "CollectSafariCenter2" &&
        story_trip_place("CollectRoute3") == "CollectRoute3",
        "the place of a trip: its check without the question mark and the number of the visit"
    );
    check(
        story_trip_place("_Visit2?") == "_Visit2" && story_trip_place("Route_Visit?") == "Route_Visit" &&
        story_trip_place("Route_Visitor?") == "Route_Visitor" && story_trip_place("?").empty() &&
        story_trip_place("").empty(),
        "the place of a trip: labels that only look like a visit's"
    );
    check(
        STORY_PLACE_FAILURES == 2 && !story_place_fails_out(0) && !story_place_fails_out(1) &&
        story_place_fails_out(2) && story_place_fails_out(3) &&
        !story_fishing_off(0) && !story_fishing_off(1) && story_fishing_off(2),
        "left out after two failures in a row; fishing after two of its places"
    );
    {
        StoryPlaceFailures places;
        const bool first = places.failed("FishViridian", true);
        const bool out_after_one = places.place_out("FishViridian");
        const bool second = places.failed("FishViridian", true);
        check(
            !first && !out_after_one && second && places.place_out("FishViridian") &&
            places.failures("FishViridian") == 2,
            "a place is left out at its second failure in a row, not at the first"
        );
        check(
            !places.place_out("FishVermilion") && !places.fishing_out() && places.fishing_left_out == 1,
            "one fishing place left out leaves the other places in"
        );
        places.failed("FishFuchsia", true);
        const bool fourth = places.failed("FishFuchsia", true);
        check(
            fourth && places.fishing_out() && !places.place_out("FishVermilion") &&
            !places.place_out("SurfFiveIsland"),
            "two fishing places left out: fishing is off, and the places themselves are not marked"
        );
    }
    {
        StoryPlaceFailures places;
        places.cannot_work("the segment for HO-OH");
        const bool still_in = !places.place_out("the segment for HO-OH");
        const bool out = places.failed("the segment for HO-OH", false);
        places.leave_out("the segment for LUGIA");
        check(
            still_in && out && places.place_out("the segment for HO-OH") && places.place_out("the segment for LUGIA") &&
            !places.place_out("the segment for DEOXYS"),
            "a trip that cannot work is left out at its next failure"
        );
    }
    {
        StoryPlaceFailures places;
        places.failed("CollectRoute3", false);
        places.went_well("CollectRoute3");
        const bool again = places.failed("CollectRoute3", false);
        check(
            !again && !places.place_out("CollectRoute3") && places.failures("CollectRoute3") == 1,
            "a visit that goes well in between: the failures are not in a row"
        );
        places.failed("CollectRoute3", false);
        places.failed("the way to the GOOD ROD", false);
        const bool way = places.failed("the way to the GOOD ROD", false);
        check(
            places.place_out("CollectRoute3") && way && places.place_out("the way to the GOOD ROD") &&
            !places.fishing_out() && places.fishing_left_out == 0,
            "places that are not fished at (and the way to a rod) do not turn fishing off"
        );
        const bool once_more = places.failed("CollectRoute3", false);
        check(!once_more && places.left_out.size() == 2, "a place is left out once");
        //  All that build 32 added can be left out; more than that stops
        //  the program.
        for (int k = 0; k < STORY_MOST_PLACES_LEFT_OUT - 2; k++){
            const std::string place = "Place" + std::to_string(k);
            places.failed(place, false);
            places.failed(place, false);
        }
        const bool at_most = !places.too_many() && places.left_out.size() == (size_t)STORY_MOST_PLACES_LEFT_OUT;
        places.failed("OneMore", false);
        places.failed("OneMore", false);
        check(
            STORY_MOST_PLACES_LEFT_OUT >= 2 + 2 + 2 + 4 && at_most && places.too_many(),
            "more places left out than all the new ones together: the program stops"
        );
    }

    //  The story's data: the checks that are one trip, and the others.
    const StoryScript& script = AutoStoryData::story_CHARMANDER();
    size_t trips = 0;
    size_t fishing_trips = 0;
    size_t lap_trips = 0;
    size_t at_a_nurse = 0;
    size_t trips_not_named = 0;
    size_t others = 0;
    size_t others_named = 0;
    size_t rod_ways = 0;
    size_t rod_ways_in_place = 0;
    std::set<std::string> places;
    for (size_t s = 0; s < script.segment_count; s++){
        const StorySegment& segment = script.segments[s];
        for (size_t i = 0; i < segment.step_count; i++){
            const StoryStep& step = script.step(segment, i);
            if (step.type == StepType::SKIP_IF_ITEM){
                if (story_rod_way(script, segment, i)){
                    rod_ways++;
                    //  The way is the whole segment: the check of the rod's
                    //  places, the look into the bag, the way, the save.
                    const bool whole = i == 1 && i + (size_t)step.p0 + 1 == segment.step_count &&
                        script.step(segment, 0).type == StepType::SKIP_IF_COLLECTED &&
                        script.step(segment, 0).p1 == step.p2;
                    rod_ways_in_place += whole ? 1 : 0;
                }
                continue;
            }
            if (step.type != StepType::SKIP_IF_COLLECTED || step.p1 > 0){
                continue;
            }
            const std::string label = step.label;
            const bool named =
                label.rfind("Collect", 0) == 0 || label.rfind("Fish", 0) == 0 ||
                label.rfind("Surf", 0) == 0 || label.rfind("Smash", 0) == 0;
            if (!story_plain_trip(script, segment, i)){
                others++;
                others_named += named ? 1 : 0;
                continue;
            }
            trips++;
            trips_not_named += named ? 0 : 1;
            places.insert(story_trip_place(label));
            for (size_t k = i + 1; k <= i + (size_t)step.p0; k++){
                const StoryStep& in = script.step(segment, k);
                if (in.type == StepType::DEX && in.p2 > 0 && (in.p2 & 4) != 0){
                    fishing_trips++;
                }
                if (in.type == StepType::DEX && in.p2 > 0 && (in.p2 & 8) != 0){
                    lap_trips++;
                }
            }
            //  The trip starts where it ends: at the nurse (the step before
            //  is the nurse, or the save of the trip before).
            const StepType before = i > 0 ? script.step(segment, i - 1).type : StepType::WALK;
            at_a_nurse += before == StepType::HEAL || before == StepType::SAVE ? 1 : 0;
        }
    }
    check(
        trips == 108 && trips_not_named == 0 && others_named == 0,
        "every visit of a place of the collection is one trip (108), and nothing else is"
    );
    check(at_a_nurse == trips, "every trip starts at the nurse it ends at");
    check(fishing_trips == 15 && lap_trips == 4, "the trips to fish (15, three of them in a Safari Game) and to walk laps (4)");
    check(others == 27, "the checks of a segment (17) and of an island or a group (10) are not trips");
    check(places.size() == 57, "the places of the trips (49 with two visits or three, 8 Safari Games)");
    check(rod_ways == 2 && rod_ways_in_place == 2, "the two ways to a rod, each a segment of its own that ends with its save");

    //  The segments of the Pokemon that are there once: given up from any
    //  of their saves, the player gets to where the next segment's FLY can
    //  start.
    check(
        story_once_place("hitmonlee") == "the segment for HITMONLEE" &&
        story_once_place("mr-mime") == "the segment for MR-MIME",
        "the segment of a Pokemon that is there once, as a place"
    );
    check(
        story_outdoors("Saffron City") && story_outdoors("Route 16") && story_outdoors("Pallet Town") &&
        !story_outdoors("Saffron City Pokemon Center 1F") && !story_outdoors("Route 16 House") &&
        !story_outdoors("Route ") && !story_outdoors(" City") && !story_outdoors("Cinnabar Island") &&
        !story_outdoors(""),
        "the towns and routes of Kanto by their names"
    );
    size_t once = 0;
    std::string once_ids;
    size_t saves_at_a_nurse = 0;
    size_t saves_outdoors = 0;
    size_t saves_unknown = 0;
    size_t walks_out_wrong = 0;
    bool exp_leave_no = true;
    //  (Build 56) Where a save at a nurse leads to the Sevii Islands, the
    //  segment is not given up: the program stops there with a message.
    size_t sevii_saves = 0;
    size_t sevii_saves_wrong = 0;
    size_t porygon_nurse_saves = 0;
    size_t porygon_sevii = 0;
    for (size_t s = 0; s < script.segment_count; s++){
        const StorySegment& segment = script.segments[s];
        if (!story_once_segment(script, segment)){
            continue;
        }
        once++;
        once_ids += (once_ids.empty() ? "" : ", ") + std::string(segment.id);
        //  The legendary Pokemon (build 54): a save in front of it is in a
        //  cave, and the one after Lady Gillian's battles in a Pokemon Center
        //  of Five Island: not a place such a segment is given up from. The
        //  same for UNOWN (build 55): its saves are in the Pokemon Center of
        //  Seven Island (a Sevii island: FLY does not go from there to Kanto).
        if (std::string(segment.id) == "C20_86_HO_OH" || std::string(segment.id) == "C20_87_LUGIA" ||
            std::string(segment.id) == "C20_88_DEOXYS" || std::string(segment.id) == "C20_89_UNOWN" ||
            std::string(segment.id) == "C20_79B_VITAMINS"){
            //  (Build 56) Its saves at a Pokemon Center of Five or Seven
            //  Island are the ones the segment is not left from: SEVII.
            for (size_t i = 2; i + 1 < segment.step_count; i++){
                if (script.step(segment, i - 1).type != StepType::SAVE ||
                    script.step(segment, i - 2).type != StepType::HEAL){
                    continue;
                }
                const OnceLeave leave = story_once_leave(script, segment, i);
                sevii_saves += leave == OnceLeave::SEVII ? 1 : 0;
                //  (The one that is not on the island: the step after the
                //  last nurse's walk out is a FLY or a walk of Kanto.)
                sevii_saves_wrong += leave == OnceLeave::SEVII || leave == OnceLeave::WALK_OUT_FIRST ? 0 : 1;
            }
            continue;
        }
        //  The Game Corner's slot machines for PORYGON (build 56): the saves
        //  in the Game Corner are not outdoors (no way out is known there);
        //  the one at the nurse of Celadon City walks out into the city.
        if (std::string(segment.id) == "C20_90_PORYGON"){
            for (size_t i = 2; i + 1 < segment.step_count; i++){
                if (script.step(segment, i - 1).type != StepType::SAVE ||
                    script.step(segment, i - 2).type != StepType::HEAL){
                    continue;
                }
                const OnceLeave leave = story_once_leave(script, segment, i);
                porygon_nurse_saves += leave == OnceLeave::WALK_OUT_FIRST ? 1 : 0;
                porygon_sevii += leave == OnceLeave::SEVII ? 1 : 0;
            }
            continue;
        }
        //  A round of the Elite Four for experience (build 46) has the Pokemon
        //  out of its box from its PC to its save: given up from none of them.
        if (script.step(segment, 0).type == StepType::SKIP_IF_NO_LEVELS && script.step(segment, 0).p1 == 2){
            for (size_t i = 2; i + 1 < segment.step_count; i++){
                exp_leave_no &= story_once_leave(script, segment, i) == OnceLeave::NO;
            }
            continue;
        }
        for (size_t i = 2; i + 1 < segment.step_count; i++){
            if (script.step(segment, i - 1).type != StepType::SAVE){
                continue;
            }
            switch (story_once_leave(script, segment, i)){
            case OnceLeave::WALK_OUT_FIRST:{
                saves_at_a_nurse++;
                //  The walk leaves the Pokemon Center: the walk after it
                //  starts on another map, a town.
                const StoryLeg& out = script.leg(script.step(segment, i).leg);
                const StoryStep& after = script.step(segment, i + 1);
                //  (Or the step after it is FLY: only outdoors.)
                const bool fine =
                    after.type == StepType::FLY ||
                    (after.type == StepType::WALK && after.leg >= 0 && (size_t)after.leg < script.leg_count &&
                    script.leg(after.leg).start_map != out.start_map &&
                    script.leg(after.leg).start_map < script.map_name_count &&
                    story_outdoors(script.map_names[script.leg(after.leg).start_map]));
                walks_out_wrong += fine ? 0 : 1;
                break;
            }
            case OnceLeave::FROM_HERE:
                saves_outdoors++;
                break;
            case OnceLeave::PAST_STEP:
            case OnceLeave::NO:
            case OnceLeave::SEVII:
                saves_unknown++;
                break;
            }
        }
    }
    check(
        once == 107 && exp_leave_no &&
        once_ids == "C20_19_DOJO, C20_20_SNORLAX, C20_21_KABUTO, C20_21_OMANYTE, C20_22_AERODACTYL, C20_24_PC_BOXES, C20_25_STONES, "
            "C20_26_TRADE_FARFETCHD, C20_27_TRADE_JYNX, C20_28_TRADE_MR_MIME, C20_29_TRADE_LICKITUNG, "
            "C20_30_MOON_STONE_MANSION, C20_32_MOON_STONE_MT_MOON_1F, "
            "C20_33_MOON_STONE_MT_MOON_B2F, C20_34_SUN_STONE_RUIN_VALLEY, C20_EXP_01_ELITE_FOUR, "
            "C20_EXP_02_ELITE_FOUR, C20_EXP_03_ELITE_FOUR, C20_EXP_04_ELITE_FOUR, C20_EXP_05_ELITE_FOUR, "
            "C20_EXP_06_ELITE_FOUR, C20_EXP_07_ELITE_FOUR, C20_EXP_08_ELITE_FOUR, C20_EXP_09_ELITE_FOUR, "
            "C20_EXP_10_ELITE_FOUR, "
            "C20_35_LEVEL_01, C20_36_LEVEL_02, "
            "C20_37_LEVEL_03, C20_38_LEVEL_04, C20_39_LEVEL_05, C20_40_LEVEL_06, C20_41_LEVEL_07, "
            "C20_42_LEVEL_08, C20_43_LEVEL_09, C20_44_LEVEL_10, C20_45_LEVEL_11, C20_46_LEVEL_12, "
            "C20_47_LEVEL_13, C20_48_LEVEL_14, C20_49_LEVEL_15, C20_50_LEVEL_16, C20_51_LEVEL_17, "
            "C20_52_LEVEL_18, C20_53_LEVEL_19, "
            "C20_EXP_11_ELITE_FOUR, C20_EXP_12_ELITE_FOUR, C20_EXP_13_ELITE_FOUR, "
            "C20_EXP_14_ELITE_FOUR, C20_EXP_15_ELITE_FOUR, C20_EXP_16_ELITE_FOUR, "
            "C20_EXP_17_ELITE_FOUR, C20_EXP_18_ELITE_FOUR, C20_EXP_19_ELITE_FOUR, "
            "C20_EXP_20_ELITE_FOUR, C20_EXP_21_ELITE_FOUR, C20_EXP_22_ELITE_FOUR, "
            "C20_54_FRIEND_01, C20_55_FRIEND_02, C20_56_FRIEND_03, "
            "C20_57_FRIEND_04, C20_58_FRIEND_05, C20_59_FRIEND_06, C20_60_FRIEND_07, C20_61_FRIEND_08, "
            "C20_62_TOGEPI_EGG, C20_63_FRIEND_09, C20_64_FRIEND_10, C20_65_FRIEND_11, "
            "C20_66_DAYCARE_01_PICHU, C20_67_DAYCARE_02_CLEFFA, C20_68_DAYCARE_03_IGGLYBUFF, "
            "C20_69_DAYCARE_04_TOGEPI, C20_70_DAYCARE_05_SMOOCHUM, C20_71_DAYCARE_06_ELEKID, "
            "C20_72_DAYCARE_07_TYROGUE, C20_73_DAYCARE_08_TYROGUE, C20_74_DAYCARE_09_TYROGUE, "
            "C20_75_DAYCARE_10_KABUTO, C20_75_DAYCARE_10_OMANYTE, C20_76_DAYCARE_11_EEVEE, C20_77_DAYCARE_12_EEVEE, "
            "C20_78_DAYCARE_13_EEVEE, C20_79_DAYCARE_14_WYNAUT, C20_79B_VITAMINS, "
            "C20_79C_DAYCARE_15_TYROGUE, "
            "C20_75_LEVEL_20, C20_76_LEVEL_21, C20_77_LEVEL_22, C20_78_LEVEL_23, C20_79_LEVEL_24, "
            "C20_80_LEVEL_25, C20_81_LEVEL_26, C20_82_LEVEL_27, C20_83_LEVEL_28, C20_84_LEVEL_29, "
            "C20_EXP_23_ELITE_FOUR, C20_EXP_24_ELITE_FOUR, C20_EXP_25_ELITE_FOUR, "
            "C20_EXP_26_ELITE_FOUR, C20_EXP_27_ELITE_FOUR, C20_EXP_28_ELITE_FOUR, "
            "C20_85_STONES_2, C20_86_HO_OH, C20_87_LUGIA, C20_88_DEOXYS, C20_89_UNOWN, C20_90_PORYGON",
        "the four segments of Pokemon that are there once, the one that reads the PC's boxes, the one of the "
        "stones, the four trades, the four that fetch a stone (the Moon Stone of the Rocket Hideout is taken by "
        "the story itself), the ten rounds of the Elite Four for experience (five more in build 52), the nineteen "
        "that evolve by level, the eight that evolve by friendship, the Togepi egg (build 47), three more that "
        "evolve by friendship and the nine eggs of the Day Care (build 48, experimental) and eight more that evolve "
        "by level after them (build 51, experimental, and three for the DRATINI of build 52); build 54 "
        "(experimental) adds five eggs (the second KABUTO, three EEVEE, WYNAUT), two more that evolve by level "
        "(KABUTO's line, MAGCARGO), the stones again, and HO-OH, LUGIA and DEOXYS; build 55 (experimental) "
        "adds UNOWN (the Tanoby Key's seven boulders, the Monean Chamber); build 56 (experimental) adds "
        "eighteen more rounds of the Elite Four for experience (twelve after the segments by level, six after the "
        "Day Care's) for what comes out of them with a lot of experience to go, and PORYGON (the Game Corner's "
        "slot machines for 9999 coins) at the end; build 57 (experimental) adds the segment of the vitamins for "
        "a HITMONTOP between the Day Care's eggs and the levels; build 64 (experimental) adds a fourth "
        "TYROGUE after it, for the HITMONTOP that is still missing when none is left in the boxes; the option "
        "\"Fossil at Mt. Moon\" adds OMANYTE's two (the HELIX FOSSIL, its second egg), next to KABUTO's"
    );
    check(
        sevii_saves == 16 && sevii_saves_wrong == 0 && porygon_nurse_saves == 1 && porygon_sevii == 8,
        "a save at a Pokemon Center of the Sevii Islands (Five Island: the three legendary Pokemon of Lady "
        "Gillian's battles, 3 each, the three trips of PORYGON, 8 (3 + 3 + 2: the last trip is one round, build "
        "62), and the vitamins' two visits, 5; Seven Island: UNOWN, 2) is none a segment "
        "is given up from (build 56: the program stops there); the one of Celadon City (PORYGON) walks out "
        "into the city"
    );
    //  (Build 59) LUGIA's script has no text box before its battle (the screen shakes, it cries, then the
    //  battle): a talk waits for a box that never comes (a run of build 54: five failures in a row at the
    //  last step before the battle). The player faces it, A once, and the battle step waits for the battle.
    {
        size_t lugia_talks = 0;
        size_t lugia_battles = 0;
        bool lugia_press_before = false;
        for (size_t s = 0; s < script.segment_count; s++){
            const StorySegment& segment = script.segments[s];
            if (std::string(segment.id) != "C20_87_LUGIA"){
                continue;
            }
            for (size_t i = 1; i < segment.step_count; i++){
                const StoryStep& step = script.step(segment, i);
                if (std::string(step.label) != "Lugia"){
                    continue;
                }
                lugia_talks += step.type == StepType::TALK ? 1 : 0;
                if (step.type == StepType::BATTLE && step.p1 == 2){
                    lugia_battles++;
                    const StoryStep& before = script.step(segment, i - 1);
                    lugia_press_before = before.type == StepType::PRESS && std::string(before.text) == "A";
                }
            }
        }
        //  (Build 60) DEOXYS (level 30, some 74 HP) is not weakened: a hit of the lead (level 100) takes
        //  all its HP (26 tries in a row, the foe fainted before the first ball). p2 & 1: weaken it first
        //  (-1: no flags).
        size_t deoxys_battles = 0;
        size_t deoxys_weakened = 0;
        for (size_t s = 0; s < script.segment_count; s++){
            const StorySegment& segment = script.segments[s];
            if (std::string(segment.id) != "C20_88_DEOXYS"){
                continue;
            }
            for (size_t i = 0; i < segment.step_count; i++){
                const StoryStep& step = script.step(segment, i);
                if (step.type == StepType::BATTLE && step.p1 == 2 && std::string(step.label) == "Deoxys"){
                    deoxys_battles++;
                    deoxys_weakened += step.p2 > 0 && (step.p2 & 1) != 0 ? 1 : 0;
                }
            }
        }
        check(
            deoxys_battles == 1 && deoxys_weakened == 0,
            "DEOXYS is caught with balls at full HP (build 60): its battle step has no weakening"
        );
        //  (Build 62) The legendary Pokemon's segments buy three MAX POTIONs at the Indigo Plateau
        //  before the ULTRA BALLs; the Game Corner is saved after the first pack and before
        //  the 28 packs; the PORYGON money is 22 battles (4 + 5, 4 + 5, 4).
        size_t potion_buys_fine = 0;
        size_t porygon_rematch_wins = 0;
        size_t porygon_rematches = 0;
        bool save_after_first_pack = false;
        bool save_before_big_packs = false;
        bool ferry_is_186 = false;
        size_t game_corner_saves = 0;
        bool game_corner_saves_no = true;
        for (size_t s = 0; s < script.segment_count; s++){
            const StorySegment& segment = script.segments[s];
            const std::string id = segment.id;
            if (id == "C20_86_HO_OH" || id == "C20_87_LUGIA" || id == "C20_88_DEOXYS"){
                int potions = 0;
                bool before_balls = true;
                bool seen_balls = false;
                for (size_t i = 0; i < segment.step_count; i++){
                    const StoryStep& step = script.step(segment, i);
                    if (step.type != StepType::BUY){
                        continue;
                    }
                    const std::string label = step.label;
                    if (label == "BuyMaxPotionsForTheLegend"){
                        potions += step.p0 == 3 && step.p1 == 3 ? 1 : 0;
                        before_balls &= !seen_balls;
                    }else if (label == "BuyUltraBalls"){
                        seen_balls = true;
                    }
                }
                potion_buys_fine += potions == 1 && before_balls && seen_balls ? 1 : 0;
            }
            if (id == "C20_90_PORYGON"){
                bool first_pack_seen = false;
                for (size_t i = 0; i < segment.step_count; i++){
                    const StoryStep& step = script.step(segment, i);
                    if (step.type == StepType::REMATCH){
                        porygon_rematches++;
                        porygon_rematch_wins += (size_t)step.p0;
                    }
                    if (step.type == StepType::COINS && step.p0 == 0 && !first_pack_seen){
                        first_pack_seen = true;
                        save_after_first_pack = i + 1 < segment.step_count && script.step(segment, i + 1).type == StepType::SAVE;
                    }
                    if (std::string(step.label) == "BackToTheCoinsClerk" && step.type == StepType::WALK && i > 0 &&
                        !save_before_big_packs
                    ){
                        save_before_big_packs = script.step(segment, i - 1).type == StepType::SAVE;
                    }
                }
                //  The saves in the Game Corner (after a pack, a game): no way out is known there, so the
                //  segment is not given up from them (build 56: the program stops after two failures).
                for (size_t i = 2; i + 1 < segment.step_count; i++){
                    if (script.step(segment, i - 1).type == StepType::SAVE && script.step(segment, i - 2).type == StepType::COINS){
                        game_corner_saves++;
                        game_corner_saves_no &= story_once_leave(script, segment, i) == OnceLeave::NO;
                    }
                }
                ferry_is_186 = segment.step_count >= 186 &&
                    std::string(script.step(segment, 185).label) == "FerryToVermilion" &&
                    script.step(segment, 184).type == StepType::SAVE;
            }
        }
        check(
            potion_buys_fine == 3,
            "HO-OH, LUGIA and DEOXYS buy three MAX POTIONs at the Indigo Plateau before their ULTRA BALLs (build 62)"
        );
        check(
            porygon_rematches == 5 && porygon_rematch_wins == 22 && ferry_is_186,
            "the PORYGON money is five rounds of Lady Gillian, 22 battles (build 62): the ferry home after the "
            "last one is step 186, after a save"
        );
        check(
            save_after_first_pack && save_before_big_packs && game_corner_saves >= 2 && game_corner_saves_no,
            "the Game Corner is saved after the first pack of 50 and with the COINS at 49 modulo 50, before the "
            "28 packs (build 62)"
        );
        //  The step numbers of a save of build 61, carried over to the data of build 62.
        check(
            story_legacy_step("C20_90_PORYGON", 206) == 186 && story_legacy_step("C20_90_PORYGON", 186) == 186 &&
            story_legacy_step("C20_90_PORYGON", 190) == 186 && story_legacy_step("C20_90_PORYGON", 185) == 185 &&
            story_legacy_step("C20_90_PORYGON", 220) == 201 && story_legacy_step("C20_90_PORYGON", 251) == 233 &&
            story_legacy_step("C20_88_DEOXYS", 99) == 106 && story_legacy_step("C20_88_DEOXYS", 72) == 72 &&
            story_legacy_step("C20_01B_MONEY", 90) == 90,
            "a save of build 61 (three words in the save file) is carried over to the step numbers of build 62"
        );
        //  A save of Charmander's training in the Mansion, carried over to Route 21.
        auto from_mansion = [](const char* data, const char* starter, const char* id, int step){
            std::string segment = id;
            const bool moved = story_save_from_mansion(data, starter, segment, step);
            return (moved ? "" : "= ") + segment + " " + std::to_string(step);
        };
        check(
            from_mansion("f313115905", "Charmander", "C8_03_GRIND_BLAINE", 4) == "C8_03_GRIND_BLAINE 1" &&
            from_mansion("f313115905", "Charmander", "C8_03_GRIND_BLAINE", 1) == "= C8_03_GRIND_BLAINE 1" &&
            from_mansion("f313115905", "Charmander", "C8_03_GRIND_BLAINE", 6) == "C8_04_BLAINE 1" &&
            from_mansion("2eff5c9f46", "Charmander", "C8_05_GRIND_GIOVANNI", 2) == "C8_05_GRIND_GIOVANNI 1" &&
            from_mansion("dfd25a1c54", "Charmander", "C8_05_GRIND_GIOVANNI", 6) == "C8_05_GRIND_GIOVANNI 1" &&
            from_mansion("f313115905", "Charmander", "C9_01_TO_VIRIDIAN", 1) == "C8_05_GRIND_GIOVANNI 1" &&
            from_mansion("f313115905", "Charmander", "C9_01_TO_VIRIDIAN", 6) == "C9_01_TO_VIRIDIAN 2" &&
            from_mansion("f313115905", "Charmander", "C9_01_TO_VIRIDIAN", 7) == "C9_02_GIOVANNI 1" &&
            from_mansion("", "Charmander", "C8_03_GRIND_BLAINE", 3) == "C8_03_GRIND_BLAINE 1",
            "a save of Charmander's training in the Pokemon Mansion goes on with the way to Route 21"
        );
        check(
            from_mansion("f313115905", "Squirtle", "C8_03_GRIND_BLAINE", 4) == "= C8_03_GRIND_BLAINE 4" &&
            from_mansion("aafc2b0b98", "Charmander", "C8_03_GRIND_BLAINE", 9) == "= C8_03_GRIND_BLAINE 9" &&
            from_mansion(AutoStoryData::DATA_ID, "Charmander", "C9_01_TO_VIRIDIAN", 1) == "= C9_01_TO_VIRIDIAN 1" &&
            from_mansion("f313115905", "Charmander", "C8_04_BLAINE", 7) == "= C8_04_BLAINE 7",
            "a save of another starter, of this story data or elsewhere stays where it is"
        );
        //  The saves behind the ESCAPE ROPE of the Berry Forest, and the step a
        //  save goes on with: always the one after a save.
        {
            auto after_save = [&](const char* id, int step){
                for (size_t s = 0; s < script.segment_count; s++){
                    const StorySegment& segment = script.segments[s];
                    if (std::string(segment.id) == id){
                        return step >= 2 && (size_t)step <= segment.step_count + 1 &&
                            script.step(segment, (size_t)step - 2).type == StepType::SAVE;
                    }
                }
                return false;
            };
            bool all_after_a_save = true;
            for (int step : {13, 21, 42, 55}){
                all_after_a_save &= after_save(
                    "C14_11_BOND_BRIDGE", story_step_from_rope_data("dc98d29d79", "C14_11_BOND_BRIDGE", step)
                );
            }
            for (int step : {66, 93, 118, 131, 144}){
                all_after_a_save &= after_save(
                    "C20_02_CERULEAN", story_step_from_rope_data("aafc2b0b98", "C20_02_CERULEAN", step)
                );
            }
            bool rope_in_the_forest = false;
            for (size_t s = 0; s < script.segment_count; s++){
                const StorySegment& segment = script.segments[s];
                for (size_t i = 0; i < segment.step_count; i++){
                    rope_in_the_forest |= script.step(segment, i).type == StepType::ESCAPE_ROPE &&
                        std::string(segment.id) == "C14_11_BOND_BRIDGE";
                }
            }
            check(
                all_after_a_save && !rope_in_the_forest &&
                story_step_from_rope_data(AutoStoryData::DATA_ID, "C14_11_BOND_BRIDGE", 42) == 42 &&
                story_step_from_rope_data("dc98d29d79", "C14_10_BERRY_FOREST", 42) == 42,
                "no ESCAPE ROPE in the Berry Forest (it goes to the Bond Bridge), and a save of the builds before "
                "goes on with the step after its save"
            );
        }
        check(
            lugia_talks == 0 && lugia_battles == 1 && lugia_press_before,
            "LUGIA has no text before its battle (build 59): no talk waits for a text box, the step before the "
            "battle is one press of A"
        );
    }
    check(
        saves_at_a_nurse == 4 && saves_outdoors == 2 && saves_unknown == 0 && walks_out_wrong == 0,
        "from every save in such a segment the player gets outdoors: at a nurse by the walk out of the Pokemon "
        "Center (4: the dojo, the Snorlax, and the stones twice), or the save is outdoors (2)"
    );
    check(
        story_once_leave(script, script.segments[0], 2) == OnceLeave::NO &&
        !story_once_segment(script, script.segments[0]) && !story_plain_trip(script, script.segments[0], 0) &&
        !story_rod_way(script, script.segments[0], 0),
        "a segment of the story is none of these"
    );

    //  A start from a save that is past segments an earlier run left out
    //  (build 37): back to the first of them the table has nothing from.
    {
        auto index_of = [&](const char* id){
            for (size_t s = 0; s < script.segment_count; s++){
                if (std::string(script.segments[s].id) == id){
                    return s;
                }
            }
            return script.segment_count;
        };
        const size_t story_end = script.segment_count;
        const size_t dojo = index_of("C20_19_DOJO");
        const size_t kabuto = index_of("C20_21_KABUTO");
        const size_t port = index_of("C20_23_THREE_ISLE_PORT");
        const size_t pc_boxes = index_of("C20_24_PC_BOXES");
        const size_t farfetchd = index_of("C20_26_TRADE_FARFETCHD");
        const size_t jynx = index_of("C20_27_TRADE_JYNX");
        const size_t mime = index_of("C20_28_TRADE_MR_MIME");
        const size_t lickitung = index_of("C20_29_TRADE_LICKITUNG");
        const size_t mansion = index_of("C20_30_MOON_STONE_MANSION");
        const size_t sun_stone = index_of("C20_34_SUN_STONE_RUIN_VALLEY");
        std::set<std::string> missing = {"farfetch-d", "jynx", "mr-mime", "lickitung"};
        //  (The Day Care wants up to three Tyrogue and, since build 54, four
        //  Eevee: a Pokemon that is not missing is there four times.)
        auto have = [&](const std::string& slug){
            return missing.count(slug) != 0 ? 0 : 4;
        };
        std::vector<size_t> left_open;
        const size_t from_end = story_once_open_before(script, story_end, have, &left_open);
        check(
            lickitung + 1 == mansion && sun_stone + 1 == index_of("C20_EXP_01_ELITE_FOUR") &&
            index_of("C20_EXP_10_ELITE_FOUR") + 1 == index_of("C20_35_LEVEL_01") &&
            index_of("C20_53_LEVEL_19") + 1 == index_of("C20_EXP_11_ELITE_FOUR") &&
            index_of("C20_EXP_22_ELITE_FOUR") + 1 == index_of("C20_54_FRIEND_01") &&
            index_of("C20_61_FRIEND_08") + 1 == index_of("C20_62_TOGEPI_EGG") &&
            index_of("C20_62_TOGEPI_EGG") + 1 == index_of("C20_63_FRIEND_09") &&
            index_of("C20_65_FRIEND_11") + 1 == index_of("C20_66_DAYCARE_01_PICHU") &&
            index_of("C20_74_DAYCARE_09_TYROGUE") + 1 == index_of("C20_75_DAYCARE_10_KABUTO") &&
            index_of("C20_78_DAYCARE_13_EEVEE") + 1 == index_of("C20_79_DAYCARE_14_WYNAUT") &&
            index_of("C20_79_DAYCARE_14_WYNAUT") + 1 == index_of("C20_79B_VITAMINS") &&
            index_of("C20_79B_VITAMINS") + 1 == index_of("C20_79C_DAYCARE_15_TYROGUE") &&
            index_of("C20_79C_DAYCARE_15_TYROGUE") + 1 == index_of("C20_75_LEVEL_20") &&
            index_of("C20_84_LEVEL_29") + 1 == index_of("C20_EXP_23_ELITE_FOUR") &&
            index_of("C20_EXP_28_ELITE_FOUR") + 1 == index_of("C20_85_STONES_2") &&
            index_of("C20_88_DEOXYS") + 1 == index_of("C20_89_UNOWN") &&
            index_of("C20_89_UNOWN") + 1 == index_of("C20_90_PORYGON") &&
            index_of("C20_90_PORYGON") + 1 == story_end && from_end == farfetchd && left_open.size() == 4 &&
            left_open[0] == farfetchd && left_open[1] == jynx && left_open[2] == mime && left_open[3] == lickitung,
            "a save at the story's end with the four trades left out: the start goes back to the first of them"
        );
        //  The egg (build 47): room in the party, the walk until it hatches,
        //  what hatched into the box; no save in between (a reset undoes
        //  all of it, and the party and the boxes agree with the save).
        {
            const size_t egg_index = index_of("C20_62_TOGEPI_EGG");
            size_t room_at = 0;
            size_t hatch_at = 0;
            size_t back_at = 0;
            size_t saves_between = 0;
            bool egg_ok = egg_index < story_end && story_once_segment(script, script.segments[egg_index]);
            if (egg_ok){
                const StorySegment& egg = script.segments[egg_index];
                for (size_t i = 0; i < egg.step_count; i++){
                    const StoryStep& step = script.step(egg, i);
                    room_at = step.type == StepType::EGG_ROOM ? i : room_at;
                    hatch_at = step.type == StepType::HATCH ? i : hatch_at;
                    back_at = step.type == StepType::EGG_BACK ? i : back_at;
                    saves_between += step.type == StepType::SAVE && i + 1 < egg.step_count ? 1 : 0;
                }
                const StoryStep& hatch = script.step(egg, hatch_at);
                egg_ok = room_at > 1 && hatch_at > room_at && back_at > hatch_at && saves_between == 0 &&
                    hatch.p0 > 2805 && hatch.p1 >= 3 && std::string(hatch.text) == "togepi" && hatch.dir != DPAD_NONE;
            }
            check(egg_ok, "the Togepi egg: room in the party, the walk to the hatching, the hatched one into the box, no save between");
        }
        //  The Day Care (build 48, experimental): the parents out of the
        //  boxes, to the woman, up to 24 rounds of walking and asking the man
        //  for the egg, the walk until it hatches, the baby into a box, the
        //  parents back, and no save in between (a reset undoes all of it).
        {
            struct DayCare{
                const char* id;
                const char* slug;
                int copies;
            };
            static const DayCare day_cares[] = {
                {"C20_66_DAYCARE_01_PICHU", "pichu", 1},
                {"C20_67_DAYCARE_02_CLEFFA", "cleffa", 1},
                {"C20_68_DAYCARE_03_IGGLYBUFF", "igglybuff", 1},
                {"C20_69_DAYCARE_04_TOGEPI", "togepi", 2},
                {"C20_70_DAYCARE_05_SMOOCHUM", "smoochum", 1},
                {"C20_71_DAYCARE_06_ELEKID", "elekid", 1},
                {"C20_72_DAYCARE_07_TYROGUE", "tyrogue", 1},
                {"C20_73_DAYCARE_08_TYROGUE", "tyrogue", 2},
                {"C20_74_DAYCARE_09_TYROGUE", "tyrogue", 3},
                {"C20_75_DAYCARE_10_KABUTO", "kabuto", 2},
                {"C20_75_DAYCARE_10_OMANYTE", "omanyte", 2},
                {"C20_76_DAYCARE_11_EEVEE", "eevee", 2},
                {"C20_77_DAYCARE_12_EEVEE", "eevee", 3},
                {"C20_78_DAYCARE_13_EEVEE", "eevee", 4},
                {"C20_79_DAYCARE_14_WYNAUT", "wynaut", 1},
            };
            size_t day_cares_ok = 0;
            for (const DayCare& day_care : day_cares){
                const size_t at = index_of(day_care.id);
                if (at >= story_end || !story_once_segment(script, script.segments[at])){
                    continue;
                }
                const StorySegment& segment = script.segments[at];
                const StoryStep& first = script.step(segment, 0);
                size_t out_at = 0, give_at = 0, first_walk = 0, hatch_at = 0, store_at = 0, take_at = 0, end_at = 0;
                size_t outs = 0, gives = 0, walks = 0, men = 0, hatches = 0, stores = 0, takes = 0, ends = 0;
                size_t saves_between = 0;
                bool walks_fit = true;
                bool texts_fit = true;
                for (size_t i = 0; i < segment.step_count; i++){
                    const StoryStep& step = script.step(segment, i);
                    switch (step.type){
                    case StepType::DAYCARE_OUT:
                        outs++, out_at = i;
                        texts_fit &= std::string(step.text) == day_care.slug;
                        break;
                    case StepType::DAYCARE_GIVE:
                        gives++, give_at = i;
                        break;
                    case StepType::DAYCARE_WALK:
                        first_walk = walks == 0 ? i : first_walk;
                        walks++;
                        walks_fit &= step.p0 == 270 && step.p1 == 9;
                        break;
                    case StepType::DAYCARE_MAN:
                        men++;
                        break;
                    case StepType::HATCH:
                        hatches++, hatch_at = i;
                        texts_fit &= std::string(step.text) == day_care.slug;
                        break;
                    case StepType::DAYCARE_STORE:
                        stores++, store_at = i;
                        break;
                    case StepType::DAYCARE_TAKE:
                        takes++, take_at = i;
                        break;
                    case StepType::DAYCARE_END:
                        ends++, end_at = i;
                        break;
                    case StepType::SAVE:
                        saves_between += i + 1 < segment.step_count ? 1 : 0;
                        break;
                    default:
                        break;
                    }
                }
                const bool fine =
                    first.type == StepType::SKIP_IF_OWNED && std::string(first.text) == day_care.slug &&
                    first.p1 == day_care.copies &&
                    outs == 1 && gives == 1 && walks == 24 && men == 25 && hatches == 1 && stores == 1 &&
                    takes == 1 && ends == 1 && walks_fit && texts_fit && saves_between == 0 &&
                    out_at > 1 && give_at > out_at && first_walk > give_at && hatch_at > first_walk &&
                    store_at > hatch_at && take_at > store_at && end_at > take_at &&
                    script.step(segment, segment.step_count - 1).type == StepType::SAVE;
                day_cares_ok += fine ? 1 : 0;
            }
            check(
                day_cares_ok == std::size(day_cares),
                "the fifteen eggs of the Day Care (build 54: five more; a second OMANYTE after the HELIX FOSSIL): the parents out, to the woman, 24 rounds at most, the hatching, the baby into a box, the parents back, no save between"
            );
        }
        left_open.clear();
        const size_t from_mime = story_once_open_before(script, mime, have, &left_open);
        check(
            from_mime == farfetchd && left_open.size() == 2 &&
            story_once_open_before(script, jynx, have) == farfetchd &&
            story_once_open_before(script, farfetchd, have) == farfetchd,
            "a save between two of them: only the ones before it are gone back to"
        );
        missing = {"jynx"};
        check(
            story_once_open_before(script, story_end, have) == jynx &&
            story_once_open_before(script, lickitung, have) == jynx &&
            story_once_open_before(script, mansion, have) == jynx &&
            story_once_open_before(script, jynx, have) == jynx,
            "one trade left open among others that were made"
        );
        missing.clear();
        check(
            story_once_open_before(script, story_end, have) == story_end &&
            story_once_open_before(script, mansion, have) == mansion &&
            story_once_open_before(script, pc_boxes, have) == pc_boxes &&
            story_once_open_before(script, 0, have) == 0 &&
            story_once_open_before(script, story_end + 5, have) == story_end,
            "nothing left open: the start stays where it is"
        );
        missing = {"hitmonlee", "snorlax"};
        check(
            dojo < kabuto && kabuto < port && port < pc_boxes &&
            story_once_open_before(script, story_end, have) == story_end &&
            story_once_open_before(script, port, have) == dojo &&
            story_once_open_before(script, kabuto, have) == dojo,
            "only the segments right before the start count, not ones behind a segment of another kind"
        );
        //  What the end of a run says a new start does. (The run of
        //  23 December 2026: the last save before LUGIA, eggs and three
        //  species at places still open; it said "ends here again".)
        const size_t lugia = index_of("C20_87_LUGIA");
        const std::string towns = "C20_02_CERULEAN";
        auto next = [&](size_t save, bool at_start, const std::string& still){
            return story_next_start(script, save, at_start, have, StoryFossil::DOME, still, towns);
        };
        auto says = [](const std::string& text, const char* words){
            return text.find(words) != std::string::npos;
        };
        missing = {"tyrogue", "wynaut"};
        const std::string eggs = next(lugia, true, "krabby (2), magikarp");
        check(
            says(eggs, "it goes back to 4 segments") && says(eggs, "from C20_72_DAYCARE_07_TYROGUE") &&
            says(eggs, ", and then round the towns once more") && says(eggs, "(krabby (2), magikarp).") &&
            !says(eggs, "ends here again") && !says(next(lugia, true, ""), "towns"),
            "the end of a run with eggs open says that a new start goes back to them"
        );
        missing.clear();
        check(
            says(next(lugia, true, "krabby (2)"), "it goes round the towns once more") &&
            says(next(lugia, true, ""), "ends here again") &&
            says(next(story_end, true, "krabby (2)"), "nothing to play") &&
            says(next(story_end, true, "krabby (2)"), "C20_02_CERULEAN with step 1") &&
            says(next(story_end, true, ""), "ends here again"),
            "nothing open for a new start but places of the route, or nothing at all"
        );
        //  What evolves by a level in the PC's boxes: a start goes on with the
        //  trainings, also from behind the last segment.
        auto next_trained = [&](size_t save, const std::string& still){
            return story_next_start(script, save, true, have, StoryFossil::DOME, still, towns, std::string("DRAGONAIR, SLUGMA"));
        };
        check(
            says(next_trained(story_end, ""), "go on: it goes on with the trainings") &&
            says(next_trained(story_end, ""), "(DRAGONAIR, SLUGMA).") &&
            says(next_trained(story_end, "krabby (2)"), "towns once more") &&
            says(next_trained(story_end, "krabby (2)"), "(krabby (2)), and on with the trainings") &&
            !says(next_trained(story_end, "krabby (2)"), "nothing to play"),
            "the end of a run with Pokemon left to train says that a new start goes on with them"
        );
    }
    //  Where a jump to another segment can start from: every segment of the
    //  collection but the first one is saved outdoors, and so is the end.
    {
        std::string indoors;
        for (size_t s = 0; s < script.segment_count; s++){
            if (script.segments[s].chapter >= 20 && !story_starts_outdoors(script, s)){
                indoors += (indoors.empty() ? "" : ", ") + std::string(script.segments[s].id);
            }
        }
        const size_t boxes_at = story_boxes_segment(script);
        check(
            indoors == "C20_01_START" && story_starts_outdoors(script, script.segment_count) &&
            !story_starts_outdoors(script, 0) && boxes_at < script.segment_count &&
            std::string(script.segments[boxes_at].id) == "C20_24_PC_BOXES",
            "only the first segment of the collection is saved at a nurse (" + indoors + ")"
        );
    }
    //  A walk that ends where wild Pokemon are, with nobody to talk to there: a
    //  battle from its last tile comes up in the next step. That one walks, or
    //  looks for battles, or opens a menu (story_battle_before_menu()).
    {
        std::string unseen;
        int menus = 0;
        for (const StoryScript* story : {
            &AutoStoryData::story_CHARMANDER(), &AutoStoryData::story_BULBASAUR(), &AutoStoryData::story_SQUIRTLE()
        }){
            for (size_t s = 0; s < story->segment_count; s++){
                const StorySegment& segment = story->segments[s];
                for (size_t k = 0; k + 1 < segment.step_count; k++){
                    const StoryStep& walk = story->step(segment, k);
                    if (walk.type != StepType::WALK || walk.leg < 0){
                        continue;
                    }
                    const StoryLeg& leg = story->leg(walk.leg);
                    if (leg.end != LegEnd::STOP || leg.run_count == 0){
                        continue;
                    }
                    const RunKind kind = story->runs[leg.first_run + leg.run_count - 1].kind;
                    if (kind != RunKind::CHECKED && kind != RunKind::SURF_CHECKED){
                        continue;
                    }
                    const StepType next = story->step(segment, k + 1).type;
                    if (story_opens_menu(next)){
                        menus++;
                    }else if (next != StepType::WALK && next != StepType::DEX && next != StepType::CATCH &&
                        next != StepType::ROAM
                    ){
                        unseen += (unseen.empty() ? "" : ", ") + std::string(segment.id) + " step " + std::to_string(k + 2);
                    }
                }
            }
        }
        check(
            unseen.empty() && menus > 0,
            "the steps after a walk in the wild that open a menu look for its battle first (" + std::to_string(menus) +
            " of them; not seen to: " + (unseen.empty() ? std::string("none") : unseen) + ")"
        );
    }

    logger.log(
        "Auto Story test: a place that fails twice in a row is left out for the run (in the story's data " +
        std::to_string(trips) + " trips to " + std::to_string(places.size()) + " places, " +
        std::to_string(fishing_trips) + " of them to fish and " + std::to_string(lap_trips) + " to walk laps; " +
        std::to_string(others) + " checks that are not one trip; " + std::to_string(rod_ways) + " ways to a rod; " +
        std::to_string(once) + " segments for what is done once, with " +
        std::to_string(saves_at_a_nurse + saves_outdoors) + " saves to give them up from): " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}

//  The PC's boxes read (build 34): what the PC's text box says and what is
//  pressed on it, the order of the cells, the list as a file, what the
//  POKeDEX table says of evolving; and in the story's data the segment that
//  reads the boxes.
int check_boxes(Logger& logger){
    using namespace NintendoSwitch;
    using namespace NintendoSwitch::PokemonFRLG;
    namespace Boxes = AutoStoryBoxes;
    using Boxes::PcText;
    using Boxes::PcPress;
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Auto Story test: failed: " + what, COLOR_RED);
        }
    };

    //  The PC's texts, as the program reads them (lower case).
    check(
        Boxes::read_pc_text("ash booted up the pc.") == PcText::BOOTED &&
        Boxes::read_pc_text("which pc should be accessed?") == PcText::WHICH_PC &&
        Boxes::read_pc_text("accessed bill's pc.") == PcText::ACCESSED &&
        Boxes::read_pc_text("accessed someone's pc.") == PcText::ACCESSED &&
        Boxes::read_pc_text("pok\xc3\xa9mon storage system opened.") == PcText::OPENED &&
        Boxes::read_pc_text("pokemon storage system opened") == PcText::OPENED,
        "the PC's texts on the way to its storage menu"
    );
    check(
        Boxes::read_pc_text("you can withdraw a pok\xc3\xa9mon if you have any in a box.") == PcText::WITHDRAW &&
        Boxes::read_pc_text("you can deposit your party pok\xc3\xa9mon in any box.") == PcText::DEPOSIT &&
        Boxes::read_pc_text("you can move pok\xc3\xa9mon that are stored in any box.") == PcText::MOVE_MONS &&
        Boxes::read_pc_text("you can move items held by any pok\xc3\xa9mon in a box or your party.") == PcText::MOVE_ITEMS &&
        Boxes::read_pc_text("see you later!") == PcText::SEE_YA,
        "the five entries of the storage menu, by what the text box says of them"
    );
    check(
        Boxes::read_pc_text("can't take any more pok\xc3\xa9mon.") == PcText::CANNOT &&
        Boxes::read_pc_text("can't deposit the last pok\xc3\xa9mon!") == PcText::CANNOT &&
        Boxes::read_pc_text("continue box operations?") == PcText::BOX_QUESTION &&
        Boxes::read_pc_text("exit from the box?") == PcText::BOX_QUESTION &&
        Boxes::read_pc_text("") == PcText::NONE && Boxes::read_pc_text(". .") == PcText::NONE &&
        Boxes::read_pc_text("ash boo") == PcText::OTHER &&
        Boxes::read_pc_text("repel's effect wore off...") == PcText::OTHER,
        "what the menu refuses, the box view's question, no text, another text"
    );
    check(
        Boxes::pc_press_in(PcText::NONE) == PcPress::WAIT && Boxes::pc_press_in(PcText::OTHER) == PcPress::FAIL &&
        Boxes::pc_press_in(PcText::BOX_QUESTION) == PcPress::FAIL &&
        Boxes::pc_press_in(PcText::WITHDRAW) == PcPress::DOWN && Boxes::pc_press_in(PcText::DEPOSIT) == PcPress::DOWN &&
        Boxes::pc_press_in(PcText::MOVE_ITEMS) == PcPress::UP && Boxes::pc_press_in(PcText::SEE_YA) == PcPress::UP &&
        Boxes::pc_enters_boxes(PcText::MOVE_MONS) && !Boxes::pc_enters_boxes(PcText::WITHDRAW) &&
        !Boxes::pc_enters_boxes(PcText::DEPOSIT) && !Boxes::pc_enters_boxes(PcText::MOVE_ITEMS),
        "A is pressed on no entry of the storage menu but MOVE POKeMON"
    );
    //  The way in, played against the PC as the game has it (pc.inc,
    //  Task_PCMainMenu): from every entry the menu's cursor may be on, with
    //  a party that is full (WITHDRAW refused) or not.
    {
        struct Pc{
            int state = 0;      //  0 "booted", 1 the list, 2 "accessed", 3 "opened", 4 the storage menu, 5 a box view, 6 off
            int cursor = 0;
            int entered = -1;
            bool refused = false;
            bool party_full = false;
            PcText text() const{
                static const PcText entries[5] = {
                    PcText::WITHDRAW, PcText::DEPOSIT, PcText::MOVE_MONS, PcText::MOVE_ITEMS, PcText::SEE_YA,
                };
                switch (state){
                case 0:     return PcText::BOOTED;
                case 1:     return PcText::WHICH_PC;
                case 2:     return PcText::ACCESSED;
                case 3:     return PcText::OPENED;
                case 4:     return refused ? PcText::CANNOT : entries[cursor];
                default:    return PcText::NONE;
                }
            }
            void press(PcPress button){
                const bool a = button == PcPress::A;
                const bool b = button == PcPress::B;
                switch (state){
                case 0:
                case 2:
                case 3:
                    state += a || b ? 1 : 0;
                    break;
                case 1:
                    state = a ? 2 : b ? 6 : 1;
                    break;
                case 4:
                    if (refused){
                        refused = !(a || b);
                    }else if (button == PcPress::UP){
                        cursor = (cursor + 4) % 5;
                    }else if (button == PcPress::DOWN){
                        cursor = (cursor + 1) % 5;
                    }else if (b || (a && cursor == 4)){
                        state = 1;
                    }else if (a && cursor == 0 && party_full){
                        refused = true;
                    }else if (a){
                        state = 5;
                        entered = cursor;
                    }
                    break;
                default:
                    break;
                }
            }
        };
        bool all_in = true;
        int most = 0;
        for (int cursor = 0; cursor < 5; cursor++){
            for (int full = 0; full < 2; full++){
                Pc pc;
                pc.party_full = full == 1;
                int presses = 0;
                bool menu_set = false;
                while (presses < 20 && pc.state < 5){
                    if (pc.state == 4 && !menu_set){
                        pc.cursor = cursor;
                        menu_set = true;
                    }
                    const PcPress button = Boxes::pc_press_in(pc.text());
                    if (button == PcPress::WAIT || button == PcPress::FAIL){
                        break;
                    }
                    pc.press(button);
                    presses++;
                }
                all_in &= pc.state == 5 && pc.entered == 2;
                most = std::max(most, presses);
            }
        }
        check(all_in && most <= 7, "from the PC's first text to the box view, always by MOVE POKeMON");
    }

    //  The cells of a box.
    {
        const std::vector<Boxes::Cell>& order = Boxes::scan_order();
        std::set<int> numbers;
        bool one_step = true;
        for (size_t k = 0; k < order.size(); k++){
            numbers.insert(Boxes::cell_number(order[k]));
            one_step &= Boxes::cell_in_box(order[k]) &&
                (k == 0 || Boxes::cell_moves(order[k - 1], order[k]).size() == 1);
        }
        check(
            order.size() == (size_t)Boxes::BOX_CELLS && numbers.size() == order.size() &&
            *numbers.begin() == 0 && *numbers.rbegin() == Boxes::BOX_CELLS - 1 && one_step &&
            order.front() == Boxes::Cell{0, 2} && order.back() == Boxes::Cell{0, 5},
            "the thirty cells of a box in one line: from where DOWN from the box's name puts the hand to the "
            "top row, each one step from the one before"
        );
        //  The moves from any cell to any other, by the game's rules: UP from
        //  the top row and DOWN from the bottom row leave the cells, LEFT
        //  and RIGHT go round at the edges.
        bool arrive = true;
        for (int from = 0; from < Boxes::BOX_CELLS; from++){
            for (int to = 0; to < Boxes::BOX_CELLS; to++){
                Boxes::Cell at{from / Boxes::BOX_COLUMNS, from % Boxes::BOX_COLUMNS};
                const Boxes::Cell target{to / Boxes::BOX_COLUMNS, to % Boxes::BOX_COLUMNS};
                const std::string moves = Boxes::cell_moves(at, target);
                bool left_cells = false;
                for (char move : moves){
                    if (move == 'U' || move == 'D'){
                        at.row += move == 'U' ? -1 : 1;
                        left_cells |= at.row < 0 || at.row >= Boxes::BOX_ROWS;
                    }else{
                        left_cells |= move == 'L' ? at.column == 0 : at.column == Boxes::BOX_COLUMNS - 1;
                        at.column = (at.column + (move == 'L' ? Boxes::BOX_COLUMNS - 1 : 1)) % Boxes::BOX_COLUMNS;
                    }
                }
                arrive &= !left_cells && at == target &&
                    moves.size() == (size_t)(std::abs(from / Boxes::BOX_COLUMNS - to / Boxes::BOX_COLUMNS) +
                        std::abs(from % Boxes::BOX_COLUMNS - to % Boxes::BOX_COLUMNS));
            }
        }
        check(
            arrive && Boxes::cell_moves(Boxes::Cell{4, 5}, Boxes::Cell{0, 0}) == "LLLLLUUUU" &&
            Boxes::cell_moves(Boxes::Cell{2, 2}, Boxes::Cell{2, 2}).empty() &&
            Boxes::cell_moves(Boxes::Cell{5, 0}, Boxes::Cell{0, 0}).empty(),
            "the hand from any cell to any other without leaving the cells"
        );
    }

    //  What was read, and its file.
    Boxes::BoxCensus census;
    census.boxes = Boxes::BOX_COUNT;
    census.closed = true;
    auto put = [&](int box, int cell, const char* slug, int level){
        Boxes::BoxPokemon one;
        one.box = box;
        one.cell = cell;
        one.slug = slug;
        one.level = level;
        census.pokemon.push_back(one);
    };
    put(0, 3, "nidorina", 25);
    put(0, 4, "metapod", 8);
    put(0, 5, "pidgeotto", 40);
    put(0, 9, "golbat", 30);
    put(0, 10, "", -1);
    put(1, 7, "nidorina", 31);
    put(2, 0, "eevee", 5);
    put(2, 1, "eevee", 25);
    {
        const std::vector<Boxes::BoxPokemon> eevees = census.of("eevee");
        check(
            census.count("eevee") == 2 && census.count("mew") == 0 && census.unread() == 1 &&
            census.in_box(0) == 5 && census.in_box(3) == 0 && census.boxes_used() == 3 &&
            eevees.size() == 2 && eevees[0].level == 25 && eevees[0].cell == 1 && eevees[1].level == 5,
            "what the boxes have of a species, the highest level first"
        );
        const std::string text = Boxes::census_to_text(census);
        Boxes::BoxCensus back;
        const bool read_back = Boxes::census_from_text(text + "# By level (2): a line of the program.\n", back);
        bool same = read_back && back.boxes == census.boxes && back.closed == census.closed &&
            back.pokemon.size() == census.pokemon.size();
        for (size_t k = 0; same && k < census.pokemon.size(); k++){
            same = back.pokemon[k].box == census.pokemon[k].box && back.pokemon[k].cell == census.pokemon[k].cell &&
                back.pokemon[k].slug == census.pokemon[k].slug && back.pokemon[k].level == census.pokemon[k].level;
        }
        check(same && text.find("\n0 10 ? -1\n") != std::string::npos, "the list of the boxes as a file, and read back");
        Boxes::BoxCensus none;
        check(
            !Boxes::census_from_text("", none) && !Boxes::census_from_text("hello\n", none) &&
            !Boxes::census_from_text("boxes 14 closed 1 pokemon 2\n0 0 pidgey 3\n", none) &&
            !Boxes::census_from_text("boxes 14 closed 1 pokemon 1\n0 30 pidgey 3\n", none) &&
            !Boxes::census_from_text("boxes 2 closed 1 pokemon 1\n2 0 pidgey 3\n", none) &&
            !Boxes::census_from_text("boxes 14 closed 1 pokemon 1\n0 0 pidgey 101\n", none) &&
            none.pokemon.empty() && none.boxes == 0 &&
            Boxes::census_from_text("boxes 14 closed 0 pokemon 0\n", none) && !none.closed && none.boxes == 14,
            "a file that is not such a list is not taken for one"
        );
    }

    //  Evolving, from the POKeDEX table: every way of evolving the table
    //  has is understood, in both games.
    size_t count = 0;
    const AutoStoryDex::CollectionEntry* entries = AutoStoryDex::collection(count);
    std::set<std::string> names;
    for (size_t k = 0; k < count; k++){
        names.insert(entries[k].name);
    }
    int hows = 0;
    int understood = 0;
    for (size_t k = 0; k < count; k++){
        for (int game = 0; game < 2; game++){
            const std::string how = entries[k].how[game];
            if (how.rfind("evolve from", 0) != 0){
                continue;
            }
            hows++;
            Boxes::EvolveHow way;
            understood += Boxes::read_evolve_how(how, way) && names.count(way.from) != 0 ? 1 : 0;
        }
    }
    check(hows >= 80 && understood == hows, "every \"evolve from\" of the POKeDEX table is understood");
    {
        Boxes::EvolveHow level;
        Boxes::EvolveHow stone;
        Boxes::EvolveHow sun;
        Boxes::EvolveHow friendship;
        Boxes::EvolveHow stats;
        Boxes::EvolveHow none;
        check(
            Boxes::read_evolve_how("evolve from Metapod: level 10", level) && level.from == "Metapod" &&
            level.by == Boxes::EvolveBy::LEVEL && level.level == 10 &&
            Boxes::read_evolve_how("evolve from Nidorina: Moon Stone", stone) && stone.from == "Nidorina" &&
            stone.by == Boxes::EvolveBy::STONE && stone.stone == "Moon Stone" &&
            Boxes::read_evolve_how("evolve from Gloom: Sun Stone (the only one: Ruin Valley, Six Island) (National Dex)", sun) &&
            sun.by == Boxes::EvolveBy::STONE && sun.stone == "Sun Stone" &&
            Boxes::read_evolve_how("evolve from Golbat: level up with high friendship (220+) (National Dex)", friendship) &&
            friendship.by == Boxes::EvolveBy::FRIENDSHIP &&
            Boxes::read_evolve_how("evolve from Tyrogue: level 20 with Attack = Defense (National Dex)", stats) &&
            stats.by == Boxes::EvolveBy::OTHER && stats.level == 20 &&
            !Boxes::read_evolve_how("Grass/cave: Route 1", none) && !Boxes::read_evolve_how("evolve from : level 10", none) &&
            !Boxes::read_evolve_how("evolve from Metapod: level 0", none) && !Boxes::read_evolve_how("evolve from Metapod", none),
            "a level, a stone, friendship, a level and its stats"
        );
    }
    //  FireRed with Charmander: what only comes by evolving, with nothing in
    //  the table yet and with the boxes above.
    std::vector<Boxes::TableRow> table;
    for (size_t k = 0; k < count; k++){
        if ((entries[k].available & (1 << 2)) == 0){
            continue;
        }
        //  Charmander takes the DOME FOSSIL (the option "Fossil at Mt.
        //  Moon", automatic): OMANYTE's line is not to get.
        const bool other_fossil = story_fossil_excluded(entries[k].slug, (int)StoryFossil::DOME);
        Boxes::TableRow row;
        row.slug = entries[k].slug;
        row.name = entries[k].name;
        row.needed = other_fossil ? 0 : entries[k].copies[0];
        row.how = other_fossil ? story_fossil_excluded_text(entries[k].slug, (int)StoryFossil::DOME) : entries[k].how[0];
        table.push_back(row);
    }
    int by_level = 0;
    int by_stone = 0;
    int by_friendship = 0;
    int by_other = 0;
    {
        const std::vector<Boxes::EvolveLine> plan = Boxes::evolve_plan(table, Boxes::BoxCensus());
        bool none_there = true;
        bool all_named = true;
        for (const Boxes::EvolveLine& line : plan){
            none_there &= line.box < 0 && line.in_boxes == 0;
            all_named &= !line.from_slug.empty();
            switch (line.how.by){
            case Boxes::EvolveBy::LEVEL:        by_level++; break;
            case Boxes::EvolveBy::STONE:        by_stone++; break;
            case Boxes::EvolveBy::FRIENDSHIP:   by_friendship++; break;
            case Boxes::EvolveBy::OTHER:        by_other++; break;
            }
        }
        check(
            table.size() == 175 && plan.size() == 42 && none_there && all_named &&
            by_level == 24 && by_stone == 14 && by_friendship == 3 && by_other == 1,
            "FireRed with Charmander: the 42 species of the table that only come by evolving, and how (build 52: "
            "DRAGONAIR is one of them, 1 bite in 100 of the SUPER ROD)"
        );
        const std::vector<std::string> lines = Boxes::evolve_summary(plan);
        check(
            lines.size() == 1 && lines[0].find("is not in a box (42;") != std::string::npos &&
            lines[0].find("Butterfree (Metapod)") != std::string::npos,
            "with empty boxes every one of them is still to come"
        );
    }
    {
        const std::vector<Boxes::EvolveLine> plan = Boxes::evolve_plan(table, census);
        auto line_of = [&](const std::string& slug){
            for (const Boxes::EvolveLine& line : plan){
                if (line.slug == slug){
                    return line;
                }
            }
            return Boxes::EvolveLine();
        };
        const Boxes::EvolveLine nidoqueen = line_of("nidoqueen");
        const Boxes::EvolveLine butterfree = line_of("butterfree");
        const Boxes::EvolveLine pidgeot = line_of("pidgeot");
        const Boxes::EvolveLine vaporeon = line_of("vaporeon");
        const Boxes::EvolveLine jolteon = line_of("jolteon");
        const Boxes::EvolveLine flareon = line_of("flareon");
        const Boxes::EvolveLine crobat = line_of("crobat");
        check(
            nidoqueen.from_slug == "nidorina" && nidoqueen.in_boxes == 2 && nidoqueen.box == 1 &&
            nidoqueen.cell == 7 && nidoqueen.level == 31 && nidoqueen.how.stone == "Moon Stone" &&
            butterfree.box == 0 && butterfree.cell == 4 && butterfree.level == 8 && butterfree.how.level == 10 &&
            pidgeot.level == 40 && pidgeot.how.level == 36 && crobat.box == 0 && crobat.cell == 9 &&
            crobat.how.by == Boxes::EvolveBy::FRIENDSHIP,
            "for a species that comes by evolving: the one of the boxes to evolve, the highest level first"
        );
        check(
            vaporeon.box == 2 && vaporeon.cell == 1 && vaporeon.level == 25 &&
            jolteon.box == 2 && jolteon.cell == 0 && jolteon.level == 5 &&
            flareon.box < 0 && flareon.in_boxes == 2 && flareon.from_slug == "eevee",
            "one Pokemon of the boxes is for one species only (two EEVEEs: no FLAREON)"
        );
        const std::vector<std::string> lines = Boxes::evolve_summary(plan);
        std::string all;
        for (const std::string& line : lines){
            all += line + "\n";
        }
        check(
            all.find("With a Moon Stone (1), the one to use it on is in a box: Nidoqueen (NIDORINA Lv 31, box 2 cell 8).") != std::string::npos &&
            all.find("Butterfree (METAPOD Lv 8, box 1 cell 5: 2 more to level 10)") != std::string::npos &&
            all.find("Pidgeot (PIDGEOTTO Lv 40, box 1 cell 6: at its next level)") != std::string::npos &&
            all.find("Crobat (GOLBAT Lv 30, box 1 cell 10: friendship)") != std::string::npos &&
            all.find("Flareon (Eevee: the 2 in the boxes are for others)") != std::string::npos &&
            all.find("With a Water Stone (1)") != std::string::npos && all.find("With a Thunder Stone (1)") != std::string::npos,
            "what the boxes have for evolving, as the log says it"
        );
    }

    //  The story's data: one segment reads the boxes, the last one. The
    //  walk before the look ends in a Pokemon Center, the player facing up
    //  (the PC is in the wall above); the segment is skipped as a whole,
    //  starts with FLY and has its only save at its end.
    const StoryScript& script = AutoStoryData::story_CHARMANDER();
    int looks = 0;
    int skips = 0;
    bool looks_fine = true;
    std::string where;
    for (size_t s = 0; s < script.segment_count; s++){
        const StorySegment& segment = script.segments[s];
        for (size_t k = 0; k < segment.step_count; k++){
            const StoryStep& step = script.step(segment, k);
            skips += step.type == StepType::SKIP_IF_BOXES ? 1 : 0;
            if (step.type != StepType::BOXES){
                continue;
            }
            looks++;
            where = segment.id;
            bool fine = k > 0 && script.step(segment, k - 1).type == StepType::WALK &&
                story_once_segment(script, segment) &&
                script.step(segment, 0).type == StepType::SKIP_IF_BOXES;
            if (fine){
                const StoryLeg& leg = script.leg(script.step(segment, k - 1).leg);
                fine = leg.end == LegEnd::INTERACT && leg.face == DPAD_UP && leg.start_map < script.map_name_count &&
                    std::string(script.map_names[leg.start_map]).find("Pokemon Center 1F") != std::string::npos;
            }
            for (size_t n = 0; fine && n + 1 < segment.step_count; n++){
                fine = script.step(segment, n).type != StepType::SAVE;
            }
            looks_fine &= fine;
        }
    }
    check(
        looks == 1 && skips == 1 && looks_fine && where == "C20_24_PC_BOXES" &&
        story_boxes_place() == "the PC's boxes",
        "one segment of the story reads the PC's boxes, in front of the PC of a Pokemon Center"
    );

    //  Evolution stones (build 35). The six stones: found in the bag by the
    //  last line of their description, which no other stone has.
    {
        const std::vector<std::pair<std::string, std::string>> last_lines{
            {"Fire Stone", "it is colored orange."}, {"Thunder Stone", "it has a thunderbolt pattern."},
            {"Water Stone", "it is a clear light blue."}, {"Leaf Stone", "it has a leaf pattern."},
            {"Moon Stone", "it is as black as the night sky."}, {"Sun Stone", "it is as red as the sun."},
        };
        bool own = true;
        bool no_other = true;
        size_t words = 0;
        for (const Boxes::StoneKind& kind : Boxes::stone_kinds()){
            const std::string all = kind.words;
            for (size_t start = 0; start <= all.size();){
                const size_t bar = all.find('|', start);
                const std::string word = all.substr(start, bar == std::string::npos ? std::string::npos : bar - start);
                words++;
                for (const std::pair<std::string, std::string>& line : last_lines){
                    const bool in_line = !word.empty() && line.second.find(word) != std::string::npos;
                    if (line.first == kind.name){
                        own &= in_line;
                    }else{
                        no_other &= !in_line;
                    }
                }
                if (bar == std::string::npos){
                    break;
                }
                start = bar + 1;
            }
        }
        const Boxes::StoneKind* fire = Boxes::stone_kind("Fire Stone");
        const Boxes::StoneKind* thunder = Boxes::stone_kind("Thunder Stone");
        const Boxes::StoneKind* water = Boxes::stone_kind("Water Stone");
        const Boxes::StoneKind* leaf = Boxes::stone_kind("Leaf Stone");
        const Boxes::StoneKind* moon = Boxes::stone_kind("Moon Stone");
        const Boxes::StoneKind* sun = Boxes::stone_kind("Sun Stone");
        check(
            Boxes::stone_kinds().size() == 6 && words == 11 && own && no_other &&
            fire != nullptr && thunder != nullptr && water != nullptr && leaf != nullptr && moon != nullptr &&
            sun != nullptr && Boxes::stone_kind("King's Rock") == nullptr &&
            fire->mart == 2 && thunder->mart == 3 && water->mart == 4 && leaf->mart == 5 &&
            moon->mart == -1 && sun->mart == -1 && std::string(moon->item) == "MOON STONE",
            "the six evolution stones: their words in the bag, their place in the Department Store's list"
        );
    }
    //  Which Pokemon of the boxes get a stone, and what is to buy.
    {
        const std::vector<Boxes::EvolveLine> plan = Boxes::evolve_plan(table, census);
        const std::vector<Boxes::StoneTarget> targets = Boxes::stone_targets(plan);
        const std::vector<std::pair<std::string, int>> needed = Boxes::stones_needed(targets);
        const std::vector<std::pair<std::string, int>> buy = Boxes::stones_to_buy(targets, {});
        const std::vector<std::pair<std::string, int>> buy_less = Boxes::stones_to_buy(targets, {"Water Stone", "Moon Stone"});
        const std::vector<Boxes::StoneTarget> no_moon = Boxes::stone_targets(plan, {"Moon Stone"});
        check(
            targets.size() == 3 && targets[0].slug == "nidoqueen" && targets[0].from_slug == "nidorina" &&
            targets[0].box == 1 && targets[0].cell == 7 && targets[0].stone == "Moon Stone" &&
            targets[1].slug == "vaporeon" && targets[1].from_slug == "eevee" && targets[1].cell == 1 &&
            targets[2].slug == "jolteon" && targets[2].cell == 0 && targets[2].stone == "Thunder Stone",
            "the Pokemon of the boxes that evolve with a stone, in the table's order (FLAREON has no EEVEE left)"
        );
        check(
            needed.size() == 3 && needed[0] == std::make_pair(std::string("Thunder Stone"), 1) &&
            needed[1] == std::make_pair(std::string("Water Stone"), 1) &&
            needed[2] == std::make_pair(std::string("Moon Stone"), 1) &&
            buy.size() == 2 && buy[0].first == "Thunder Stone" && buy[1].first == "Water Stone" &&
            buy_less.size() == 1 && buy_less[0] == std::make_pair(std::string("Thunder Stone"), 1) &&
            no_moon.size() == 2 && no_moon[0].slug == "vaporeon",
            "the stones they take; to buy: those that are sold, less the ones the bag has; none of a stone that is out"
        );
        //  The segment that fetches one stone counts only the ones that take it (build 41).
        check(
            Boxes::stone_targets_only(targets, "Moon Stone").size() == 1 &&
            Boxes::stone_targets_only(targets, "Moon Stone")[0].slug == "nidoqueen" &&
            Boxes::stone_targets_only(targets, "Sun Stone").empty() &&
            Boxes::stone_targets_only(targets, "").size() == targets.size() &&
            Boxes::stone_targets_only(no_moon, "Moon Stone").empty(),
            "only the Pokemon that take the one stone of a segment that fetches it; none of a stone that is out"
        );
        check(
            Boxes::stone_targets_text(targets) ==
                "Nidoqueen (NIDORINA, box 2 cell 8, MOON STONE), Vaporeon (EEVEE, box 3 cell 2, WATER STONE), "
                "Jolteon (EEVEE, box 3 cell 1, THUNDER STONE)",
            "they as the log says them"
        );
        //  After the first one evolved: the table has NIDOQUEEN, the cell has
        //  her, and the other NIDORINA stays what it is.
        std::vector<Boxes::TableRow> table_after = table;
        for (Boxes::TableRow& row : table_after){
            row.have += row.slug == "nidoqueen" ? 1 : 0;
        }
        Boxes::BoxCensus census_after = census;
        census_after.put(1, 7, "nidoqueen", 31);
        const std::vector<Boxes::StoneTarget> then = Boxes::stone_targets(Boxes::evolve_plan(table_after, census_after));
        const Boxes::BoxPokemon* there = census_after.at(1, 7);
        Boxes::BoxCensus one_more = census;
        one_more.put(13, 29, "articuno", 50);
        const std::vector<Boxes::BoxPokemon> row_by_row = census.by_cell(0);
        bool in_order = !row_by_row.empty();
        for (size_t k = 1; k < row_by_row.size(); k++){
            in_order &= row_by_row[k - 1].cell < row_by_row[k].cell;
        }
        check(
            then.size() == 2 && then[0].slug == "vaporeon" && there != nullptr && there->slug == "nidoqueen" &&
            census_after.pokemon.size() == census.pokemon.size() && census_after.count("nidorina") == 1 &&
            census.at(1, 7) != nullptr && census.at(1, 7)->slug == "nidorina" && census.at(5, 5) == nullptr &&
            one_more.pokemon.size() == census.pokemon.size() + 1 && one_more.at(13, 29) != nullptr &&
            in_order && (int)row_by_row.size() == census.in_box(0),
            "the list after an evolution: another Pokemon in the cell, and the one evolved is not looked for again"
        );
    }
    //  The story's data: the segment of the stones.
    {
        size_t stones_segment = 0;
        for (size_t s = 0; s < script.segment_count; s++){
            if (std::string(script.segments[s].id) == "C20_25_STONES"){
                stones_segment = s;
            }
        }
        const StorySegment& segment = script.segments[stones_segment];
        size_t stones_at = 0;
        size_t bag_at = 0;
        int stones = 0;
        int bags = 0;
        int buys = 0;
        int rematches = 0;
        for (size_t k = 0; k < segment.step_count; k++){
            const StoryStep& step = script.step(segment, k);
            if (step.type == StepType::STONES){
                stones++;
                stones_at = k;
            }
            if (step.type == StepType::SKIP_IF_STONES_IN_BAG){
                bags++;
                bag_at = k;
            }
        }
        bool way_fine = bags == 1 && bag_at + (size_t)std::max(0, (int)script.step(segment, bag_at).p0) + 1 < segment.step_count;
        if (way_fine){
            const size_t skipped = (size_t)script.step(segment, bag_at).p0;
            for (size_t k = bag_at + 1; k <= bag_at + skipped; k++){
                buys += script.step(segment, k).type == StepType::BUY_STONES ? 1 : 0;
                rematches += script.step(segment, k).type == StepType::REMATCH ? 1 : 0;
            }
            //  Skipped or not, a FLY comes next.
            way_fine = script.step(segment, bag_at + skipped + 1).type == StepType::FLY;
        }
        bool pc_fine = stones == 1 && stones_at > 0 && script.step(segment, stones_at - 1).type == StepType::WALK;
        if (pc_fine){
            const StoryLeg& leg = script.leg(script.step(segment, stones_at - 1).leg);
            pc_fine = leg.end == LegEnd::INTERACT && leg.face == DPAD_UP && leg.start_map < script.map_name_count &&
                std::string(script.map_names[leg.start_map]).find("Pokemon Center 1F") != std::string::npos;
        }
        check(
            std::string(segment.id) == "C20_25_STONES" && story_once_segment(script, segment) &&
            script.step(segment, 0).type == StepType::SKIP_IF_NO_STONES && way_fine && buys == 1 && rematches == 1 &&
            pc_fine && story_once_leave(script, segment, stones_at) == OnceLeave::PAST_STEP &&
            story_stones_place() == "the evolution stones",
            "the segment of the stones: the prize money and the purchase (skipped with the stones in the bag), "
            "then the PC of a Pokemon Center; given up from its own save past its step"
        );
    }

    //  The segments that fetch a stone that is not sold (build 41): the
    //  check carries the stone and the place ("Moon Stone in Mt. Moon 1F"),
    //  one pick-up that may find nothing, the PC of a Pokemon Center, and
    //  the segment's save.
    {
        check(
            story_stone_fetch_stone("Moon Stone in Mt. Moon 1F") == "Moon Stone" &&
            story_stone_fetch_stone("Sun Stone in Ruin Valley") == "Sun Stone" &&
            story_stone_fetch_stone("").empty() && story_stone_fetch_stone("Moon Stone").empty() &&
            story_stone_fetch_stone(" in the cave").empty() &&
            story_stone_fetch_place("Moon Stone in Mt. Moon 1F") == "the Moon Stone in Mt. Moon 1F" &&
            story_item_may_be_gone("Pick up item (FLAG_HIDE_MT_MOON_1F_POTION)") &&
            story_item_may_be_gone("Pick up stone: Moon Stone (Mt. Moon 1F)") &&
            story_item_may_be_gone("RareCandyMtMoon") && story_item_may_be_gone("RareCandyRoute12") &&
            !story_item_may_be_gone("C20_79_DAYCARE_14_WYNAUT_LaxIncense_PickUp") &&
            !story_item_may_be_gone("Super Nerd Miguel") && !story_item_may_be_gone(""),
            "the text of the check of a segment that fetches a stone: the stone, its place; the pick-ups that may find "
            "nothing (also the Rare Candies on the way)"
        );
        std::string fetch_ids;
        std::set<std::string> fetch_places;
        int moon_ones = 0;
        int sun_ones = 0;
        bool fetch_shape = true;
        for (size_t s = 0; s < script.segment_count; s++){
            const StorySegment& segment = script.segments[s];
            const StoryStep& first = script.step(segment, 0);
            if (segment.step_count < 3 || first.type != StepType::SKIP_IF_NO_STONES || first.text == nullptr ||
                first.text[0] == '\0'
            ){
                continue;
            }
            fetch_ids += (fetch_ids.empty() ? "" : ", ") + std::string(segment.id);
            const std::string stone = story_stone_fetch_stone(first.text);
            const Boxes::StoneKind* kind = Boxes::stone_kind(stone);
            fetch_places.insert(story_stone_fetch_place(first.text));
            moon_ones += stone == "Moon Stone" ? 1 : 0;
            sun_ones += stone == "Sun Stone" ? 1 : 0;
            int picks = 0;
            int pcs = 0;
            size_t pick_at = 0;
            size_t pc_at = 0;
            for (size_t k = 1; k < segment.step_count; k++){
                const StoryStep& step = script.step(segment, k);
                if (step.type == StepType::TALK && step.label != nullptr &&
                    std::string(step.label).rfind("Pick up stone", 0) == 0
                ){
                    picks++;
                    pick_at = k;
                }
                if (step.type == StepType::STONES){
                    pcs++;
                    pc_at = k;
                }
            }
            fetch_shape = fetch_shape && story_once_segment(script, segment) && kind != nullptr && kind->mart < 0 &&
                picks == 1 && pcs == 1 && pick_at < pc_at &&
                story_item_may_be_gone(script.step(segment, pick_at).label) &&
                story_once_leave(script, segment, pc_at) == OnceLeave::PAST_STEP;
        }
        check(
            fetch_ids == "C20_30_MOON_STONE_MANSION, C20_32_MOON_STONE_MT_MOON_1F, "
                "C20_33_MOON_STONE_MT_MOON_B2F, C20_34_SUN_STONE_RUIN_VALLEY" &&
            moon_ones == 3 && sun_ones == 1 && fetch_places.size() == 4 && fetch_shape,
            "the four segments that fetch a stone (3 Moon Stones, the Sun Stone): each its own place, one pick-up, "
            "one PC, given up from its own save past it"
        );
        const StoryStep& plain = script.step(script.segments[0], 0);
        size_t all_stones = script.segment_count;
        for (size_t s = 0; s < script.segment_count; s++){
            if (std::string(script.segments[s].id) == "C20_25_STONES"){
                all_stones = s;
            }
        }
        check(
            plain.type != StepType::SKIP_IF_NO_STONES && all_stones < script.segment_count &&
            script.step(script.segments[all_stones], 0).type == StepType::SKIP_IF_NO_STONES &&
            (script.step(script.segments[all_stones], 0).text == nullptr ||
                script.step(script.segments[all_stones], 0).text[0] == '\0'),
            "the segment of all the stones has no text in its check: it is not one that fetches"
        );
    }

    //  The game's trades (build 36): the one to give out of a box at a PC,
    //  the trader, what the trade gave into the box at the same PC, and no
    //  save in between.
    std::string trade_gets;
    {
        //  ("entries", "count": the POKeDEX table, from above.)
        int trades = 0;
        bool shape = true;
        bool table_says = true;
        bool mail_fine = true;
        bool before_fine = true;
        std::string mails;
        for (size_t s = 0; s < script.segment_count; s++){
            const StorySegment& segment = script.segments[s];
            if (std::string(segment.id).find("_TRADE_") == std::string::npos){
                continue;
            }
            trades++;
            size_t out_at = 0;
            size_t trade_at = 0;
            size_t in_at = 0;
            int outs = 0;
            int deals = 0;
            int ins = 0;
            for (size_t k = 0; k < segment.step_count; k++){
                const StoryStep& step = script.step(segment, k);
                if (step.type == StepType::BOX_OUT){
                    outs++;
                    out_at = k;
                }
                if (step.type == StepType::TRADE){
                    deals++;
                    trade_at = k;
                }
                if (step.type == StepType::BOX_IN){
                    ins++;
                    in_at = k;
                }
            }
            //  SKIP_IF_OWNED (what the trade gives), FLY, ..., BOX_OUT (not
            //  there: on past BOX_IN), ..., TRADE, ..., BOX_IN, the walk
            //  out, the save.
            bool fine = story_once_segment(script, segment) &&
                script.step(segment, 0).type == StepType::SKIP_IF_OWNED &&
                outs == 1 && deals == 1 && ins == 1 && out_at > 1 && out_at < trade_at && trade_at < in_at &&
                in_at + 3 == segment.step_count &&
                out_at + (size_t)std::max(0, (int)script.step(segment, out_at).p0) == in_at &&
                std::string(script.step(segment, 0).text) == script.step(segment, trade_at).text;
            if (fine){
                const StoryStep& to_out = script.step(segment, out_at - 1);
                const StoryStep& to_trade = script.step(segment, trade_at - 1);
                const StoryStep& to_in = script.step(segment, in_at - 1);
                fine = to_out.type == StepType::WALK && to_trade.type == StepType::WALK && to_in.type == StepType::WALK;
                if (fine){
                    const StoryLeg& a = script.leg(to_out.leg);
                    const StoryLeg& b = script.leg(to_trade.leg);
                    const StoryLeg& c = script.leg(to_in.leg);
                    fine = a.end == LegEnd::INTERACT && a.face == DPAD_UP && c.end == LegEnd::INTERACT &&
                        c.face == DPAD_UP && a.start_map == c.start_map && a.start_map < script.map_name_count &&
                        std::string(script.map_names[a.start_map]).find("Pokemon Center 1F") != std::string::npos &&
                        b.end == LegEnd::INTERACT;
                }
                for (size_t k = out_at + 1; k < in_at; k++){
                    const StepType type = script.step(segment, k).type;
                    fine &= type != StepType::SAVE && type != StepType::HEAL && type != StepType::FLY;
                }
            }
            shape &= fine;
            //  The table: what the trade gives is a species that comes
            //  from a trade for what is taken out of the box.
            const std::string get = script.step(segment, trade_at).text;
            const std::string give = script.step(segment, out_at).text;
            bool found = false;
            for (size_t k = 0; k < count; k++){
                if (get != entries[k].slug){
                    continue;
                }
                std::string how;
                for (const char* p = entries[k].how[0]; *p != 0; p++){
                    how += *p >= 'A' && *p <= 'Z' ? (char)(*p - 'A' + 'a') : *p;
                }
                found = entries[k].copies[0] == 1 && how.find("in-game trade (give " + give + ")") != std::string::npos;
            }
            table_says &= found;
            trade_gets += (trade_gets.empty() ? "" : ", ") + get;
            //  What the game's table of trades gives with a MAIL on it (the
            //  generator reads it from there): the JYNX, a FAB MAIL. The
            //  PC does not take it into a box, nor close the party with it
            //  in the hand, until the MAIL is off it.
            const bool holds_mail = script.step(segment, trade_at).p0 != 0;
            mail_fine &= holds_mail == (get == "jynx");
            //  What a BOX_OUT looks for in its cell, for a trade made before.
            before_fine &= story_trade_after(script, segment, out_at) == get &&
                story_trade_after(script, segment, in_at).empty() &&
                story_trade_after(script, segment, trade_at).empty();
            if (holds_mail){
                mails += (mails.empty() ? "" : ", ") + get;
            }
        }
        check(
            trades == 4 && shape && trade_gets == "farfetch-d, jynx, mr-mime, lickitung",
            "the four trades in the story's data: out of a box at a PC, the trader, into the box at the same PC, "
            "no save, nurse or FLY in between; without the one to give, on past all of it"
        );
        check(table_says, "each trade gives a species the FireRed table has from a trade for what the step takes out");
        check(
            mail_fine && mails == "jynx",
            "the trade that gives a Pokemon with a MAIL on it (the JYNX) says so, the others do not"
        );
        check(
            before_fine,
            "the step that takes the Pokemon to give out of a box finds the species its segment's trade gives "
            "(what its cell holds when the trade was made before), and none after the trade or at the box"
        );
    }

    //  Evolving by level (build 43): which of the boxes, in which order, and
    //  the file of a training under way.
    {
        const std::vector<Boxes::EvolveLine> plan = Boxes::evolve_plan(table, census);
        const std::vector<Boxes::LevelTarget> targets = Boxes::level_targets(plan);
        const std::vector<Boxes::LevelTarget> without = Boxes::level_targets(plan, {"pidgeot"});
        check(
            targets.size() == 2 && targets[0].slug == "pidgeot" && targets[0].from_slug == "pidgeotto" &&
            targets[0].level == 40 && targets[0].evolves_at == 36 && targets[0].goal == 41 &&
            targets[1].slug == "butterfree" && targets[1].from_slug == "metapod" && targets[1].box == 0 &&
            targets[1].cell == 4 && targets[1].level == 8 && targets[1].goal == 10 &&
            without.size() == 1 && without[0].slug == "butterfree",
            "the Pokemon of the boxes that evolve by a level: the fewest levels to go first, one at its next level"
        );
        check(
            Boxes::level_goal(8, 10) == 10 && Boxes::level_goal(10, 10) == 11 && Boxes::level_goal(40, 36) == 41 &&
            Boxes::level_goal(-1, 16) == 16 && Boxes::level_goal(100, 36) == 0 && Boxes::level_goal(99, 36) == 100 &&
            Boxes::level_goal(5, 1) == 0 && Boxes::level_goal(5, 101) == 0 &&
            Boxes::levels_to_go(targets[0]) == 1 && Boxes::levels_to_go(targets[1]) == 2,
            "the level a Pokemon is trained to, and the levels still to go"
        );
        check(
            Boxes::level_targets_text(targets) ==
                "Pidgeot (PIDGEOTTO Lv 40, box 1 cell 6, to level 41), Butterfree (METAPOD Lv 8, box 1 cell 5, to level 10)",
            "the targets as one line for the log"
        );
        Boxes::RaiseFile file;
        file.out = true;
        file.box = 2;
        file.cell = 17;
        file.extra = "articuno";
        file.from = "mr-mime";
        file.becomes = "pidgeot";
        file.goal = 36;
        Boxes::RaiseFile back;
        const std::string text = Boxes::raise_to_text(file);
        const bool same = Boxes::raise_from_text(text, back) && back.out && back.box == 2 && back.cell == 17 &&
            back.extra == "articuno" && back.from == "mr-mime" && back.becomes == "pidgeot" && back.goal == 36;
        Boxes::RaiseFile none;
        none.out = true;
        const bool off = Boxes::raise_from_text(Boxes::raise_to_text(Boxes::RaiseFile()), none) && !none.out;
        Boxes::RaiseFile bad;
        check(
            text == "raise 1 2 17 articuno mr-mime pidgeot 36\n" && same && off &&
            !Boxes::raise_from_text("", bad) && !Boxes::raise_from_text("raise", bad) &&
            !Boxes::raise_from_text("raise 1 2 17 articuno mr-mime pidgeot", bad) &&
            !Boxes::raise_from_text("raise 1 2 17 articuno mr-mime pidgeot 1", bad) &&
            !Boxes::raise_from_text("raise 1 x 17 articuno mr-mime pidgeot 36", bad) &&
            !Boxes::raise_from_text("raise 0 1", bad) && !Boxes::raise_from_text("other 1 2 17 a b c 36", bad) &&
            Boxes::raise_from_text("  raise 1 0 0 zapdos eevee jolteon 100\r\n", bad) && bad.out && bad.goal == 100,
            "the file of a training under way, and what is not taken from it"
        );
    }
    {
        int segments = 0;
        bool shape = true;
        bool legs_there = true;
        for (size_t s = 0; s < script.segment_count; s++){
            const StorySegment& segment = script.segments[s];
            if (segment.step_count < 3 || script.step(segment, 0).type != StepType::SKIP_IF_NO_LEVELS ||
                script.step(segment, 0).p1 != 0){
                continue;
            }
            segments++;
            size_t out_at = 0;
            size_t raise_at = 0;
            size_t in_at = 0;
            int outs = 0;
            int raises = 0;
            int ins = 0;
            int saves = 0;
            for (size_t k = 0; k < segment.step_count; k++){
                const StoryStep& step = script.step(segment, k);
                if (step.type == StepType::LEVEL_OUT){
                    out_at = k;
                    outs++;
                }else if (step.type == StepType::RAISE){
                    raise_at = k;
                    raises++;
                    legs_there &= step.legs_a != 0 && step.legs_b != 0 && step.legs_c != 0 && step.p3 > 0;
                }else if (step.type == StepType::LEVEL_IN){
                    in_at = k;
                    ins++;
                }else if (step.type == StepType::SAVE){
                    saves++;
                }
            }
            shape &= story_once_segment(script, segment) && outs == 1 && raises == 1 && ins == 1 && saves == 1 &&
                out_at < raise_at && raise_at < in_at &&
                (size_t)script.step(segment, out_at).p0 == in_at - out_at &&
                script.step(segment, 1).type == StepType::FLY &&
                script.step(segment, segment.step_count - 1).type == StepType::SAVE &&
                script.step(segment, in_at + 1).type == StepType::WALK;
            //  Given up from a save in it: not possible (the Pokemon is out of its box).
            for (size_t i = 2; i + 1 < segment.step_count; i++){
                shape &= story_once_leave(script, segment, i) == OnceLeave::NO;
            }
        }
        check(
            segments == 29 && shape && legs_there && story_level_place("pidgeot") == "raising PIDGEOT" &&
            story_levels_place() == "the evolving by level",
            "the 29 segments that evolve by level (19 before the Day Care, ten after it): FLY, the PC, the training, "
            "the PC, a save at the end only"
        );
    }

    //  DRATINI (build 52, experimental): DRAGONAIR is 1 bite in 100 of the SUPER ROD
    //  in the Safari Zone, DRATINI 15, so the table wants DRATINI twice and has
    //  DRAGONAIR and DRAGONITE come by evolving, as LARVITAR's line does. The
    //  fishing is a segment of its own among the fishing ones: three Safari
    //  Games, each the rod cast at the water of the center area, and the way
    //  out by the gate for when the game is not over by itself.
    {
        auto entry_of = [&](const char* slug){
            for (size_t k = 0; k < count; k++){
                if (std::string(entries[k].slug) == slug){
                    return entries[k];
                }
            }
            return entries[0];
        };
        const AutoStoryDex::CollectionEntry dratini = entry_of("dratini");
        const AutoStoryDex::CollectionEntry dragonair = entry_of("dragonair");
        const AutoStoryDex::CollectionEntry dragonite = entry_of("dragonite");
        Boxes::BoxCensus more = census;
        Boxes::BoxPokemon first;
        first.box = 6;
        first.cell = 1;
        first.slug = "dratini";
        first.level = 18;
        more.pokemon.push_back(first);
        const std::vector<Boxes::LevelTarget> to_dragonair = Boxes::level_targets(Boxes::evolve_plan(table, more));
        Boxes::BoxPokemon second;
        second.box = 6;
        second.cell = 2;
        second.slug = "dragonair";
        second.level = 31;
        more.pokemon.push_back(second);
        const std::vector<Boxes::LevelTarget> to_dragonite = Boxes::exp_targets(Boxes::evolve_plan(table, more));
        bool dragonair_line = false;
        for (const Boxes::LevelTarget& target : to_dragonair){
            dragonair_line |= target.slug == "dragonair" && target.from_slug == "dratini" && target.level == 18 &&
                target.evolves_at == 30 && target.goal == 30;
        }
        bool dragonite_line = false;
        for (const Boxes::LevelTarget& target : to_dragonite){
            dragonite_line |= target.slug == "dragonite" && target.from_slug == "dragonair" && target.level == 31 &&
                target.evolves_at == 55 && target.goal == 55;
        }
        check(
            dratini.copies[0] == 2 && dratini.copies[1] == 2 && dragonair.copies[0] == 0 && dragonair.copies[1] == 0 &&
            dragonite.copies[0] == 0 && std::string(dragonair.how[0]) == "evolve from Dratini: level 30" &&
            std::string(dratini.evolve[0]) == "Dragonair (level 30) -> Dragonite (level 55)" &&
            dragonair_line && dragonite_line,
            "DRATINI twice in the table, DRAGONAIR (level 30) and DRAGONITE (level 55) from the extra one: a "
            "DRATINI of the boxes is trained to level 30, the DRAGONAIR it becomes to 55"
        );

        auto index_of = [&](const char* id){
            for (size_t s = 0; s < script.segment_count; s++){
                if (std::string(script.segments[s].id) == id){
                    return s;
                }
            }
            return script.segment_count;
        };
        const size_t fuchsia = index_of("C20_16_FISH_FUCHSIA");
        const size_t safari = index_of("C20_16B_SAFARI_FISH");
        const size_t five = index_of("C20_17_FIVE_ISLAND_WATER");
        int games = 0;
        bool shape = safari < script.segment_count;
        if (shape){
            const StorySegment& segment = script.segments[safari];
            shape &= !story_once_segment(script, segment) && script.step(segment, 0).type == StepType::SKIP_IF_COLLECTED;
            for (size_t k = 0; k + 1 < segment.step_count; k++){
                const StoryStep& step = script.step(segment, k);
                if (step.type != StepType::DEX){
                    continue;
                }
                games++;
                //  Safari (1), the table (2), fishing (4): the SUPER ROD (2), an hour, no limit of battles
                //  in a row without a catch, DRATINI 15 in 100 of the casts in both games, and the way out:
                //  legs that end on a warp. The game's own end ("The Safari Game is over") follows.
                const std::vector<int32_t> out = script.leg_list(step.legs_b);
                shape &= step.p2 == 7 && step.p4 == 2 && step.p1 == 60 && step.p0 >= 1000 &&
                    std::string(step.text).find("dratini:15:15") != std::string::npos &&
                    std::string(step.text).find("dragonair:1:1") != std::string::npos &&
                    !out.empty() && (script.leg(out.back()).end == LegEnd::WARP_PUSH ||
                        script.leg(out.back()).end == LegEnd::WARP_STEP) &&
                    script.step(segment, k + 1).type == StepType::CUTSCENE;
            }
        }
        check(
            fuchsia + 1 == safari && safari + 1 == five && games == 3 && shape,
            "the Super Rod in the Safari Zone (build 52): three games between the fishing at Fuchsia City and "
            "Five Island, each with the rod cast, DRATINI 15 and DRAGONAIR 1 in 100, and the way out by the gate"
        );
    }

    //  TYROGUE (build 51, experimental): it evolves at level 20 into HITMONLEE,
    //  HITMONCHAN or HITMONTOP, which of them the game decides by its Attack
    //  and Defense. The table wants HITMONCHAN (HITMONLEE comes from the Dojo)
    //  and has HITMONTOP as one that only comes by evolving: a TYROGUE of the
    //  boxes is trained to level 20 for each, whatever comes of it.
    {
        auto table_with = [&](const std::set<std::string>& had){
            std::vector<Boxes::TableRow> rows = table;
            for (Boxes::TableRow& row : rows){
                row.have = had.count(row.slug) != 0 ? 1 : 0;
            }
            return rows;
        };
        auto census_of = [&](const std::vector<std::pair<std::string, int>>& list){
            Boxes::BoxCensus made;
            made.boxes = Boxes::BOX_COUNT;
            made.closed = true;
            int cell = 0;
            for (const auto& item : list){
                Boxes::BoxPokemon one;
                one.box = 13;
                one.cell = cell++;
                one.slug = item.first;
                one.level = item.second;
                made.pokemon.push_back(one);
            }
            return made;
        };
        auto find_line = [](const std::vector<Boxes::EvolveLine>& plan, const std::string& slug){
            for (const Boxes::EvolveLine& line : plan){
                if (line.slug == slug){
                    return line;
                }
            }
            return Boxes::EvolveLine();
        };
        //  After the Day Care: three TYROGUE of level 5, the Dojo's HITMONLEE had.
        const std::set<std::string> had{"hitmonlee", "tyrogue"};
        const std::vector<Boxes::EvolveLine> plan = Boxes::evolve_plan(
            table_with(had), census_of({{"tyrogue", 5}, {"tyrogue", 5}, {"tyrogue", 5}, {"hitmonlee", 25}})
        );
        const Boxes::EvolveLine chan = find_line(plan, "hitmonchan");
        const Boxes::EvolveLine top = find_line(plan, "hitmontop");
        const std::vector<Boxes::LevelTarget> targets = Boxes::level_targets(plan);
        check(
            find_line(plan, "hitmonlee").slug.empty() &&
            chan.from_slug == "tyrogue" && chan.how.by == Boxes::EvolveBy::OTHER && chan.how.level == 20 &&
            chan.box == 13 && chan.cell == 0 && chan.level == 5 &&
            top.from_slug == "tyrogue" && top.how.level == 20 && top.box == 13 && top.cell == 1,
            "TYROGUE: a line for the HITMONCHAN that is wanted and one for HITMONTOP, two TYROGUE of the boxes"
        );
        check(
            targets.size() == 2 && targets[0].slug == "hitmonchan" && targets[0].goal == 20 &&
            targets[0].evolves_at == 20 && Boxes::levels_to_go(targets[0]) == 15 &&
            targets[1].slug == "hitmontop" && targets[1].goal == 20 &&
            Boxes::level_targets(plan, {"hitmonchan"}).size() == 1 &&
            Boxes::exp_targets(plan).empty() && Boxes::stone_targets(plan).empty() &&
            Boxes::friend_targets(plan, std::map<std::string, Boxes::FriendRecord>()).empty(),
            "TYROGUE: trained to level 20 by level, not by the Elite Four's rounds, a stone or friendship"
        );
        //  The first of them became HITMONLEE: the next two are the ones left.
        const std::vector<Boxes::EvolveLine> after_lee = Boxes::evolve_plan(
            table_with(had), census_of({{"hitmonlee", 20}, {"tyrogue", 5}, {"tyrogue", 5}, {"hitmonlee", 25}})
        );
        //  HITMONCHAN came: HITMONTOP is the only one left to try for; and both: nothing.
        const std::vector<Boxes::LevelTarget> one_left = Boxes::level_targets(Boxes::evolve_plan(
            table_with({"hitmonlee", "hitmonchan", "tyrogue"}), census_of({{"hitmonchan", 20}, {"tyrogue", 5}, {"tyrogue", 5}})
        ));
        const std::vector<Boxes::EvolveLine> none_left = Boxes::evolve_plan(
            table_with({"hitmonlee", "hitmonchan", "hitmontop", "tyrogue"}), census_of({{"tyrogue", 5}})
        );
        //  No TYROGUE in the boxes (before the Day Care): no line for it.
        const std::vector<Boxes::EvolveLine> before = Boxes::evolve_plan(
            table_with({"hitmonlee"}), census_of({{"hitmonlee", 25}})
        );
        check(
            find_line(after_lee, "hitmonchan").cell == 1 && find_line(after_lee, "hitmontop").cell == 2 &&
            one_left.size() == 1 && one_left[0].slug == "hitmontop" && one_left[0].cell == 1 &&
            Boxes::level_targets(none_left).empty() && find_line(none_left, "hitmonchan").slug.empty() &&
            find_line(before, "hitmonchan").slug.empty(),
            "TYROGUE: the next ones after a HITMONLEE, only HITMONTOP once HITMONCHAN is there, none when both are, "
            "and no line without a TYROGUE in a box"
        );
        const std::set<std::string> tyrogue_line = Boxes::training_line("tyrogue", "hitmonchan");
        check(
            tyrogue_line == std::set<std::string>({"tyrogue", "hitmonlee", "hitmonchan", "hitmontop"}) &&
            Boxes::training_line("hitmonlee", "hitmonchan") == tyrogue_line &&
            Boxes::training_line("metapod", "butterfree") == std::set<std::string>({"metapod", "butterfree"}),
            "TYROGUE in training can be any of its three evolutions afterwards, the others the two"
        );
    }

    //  Evolving by friendship (build 45): the steps to walk, the file of what
    //  was walked, which of the boxes comes first, and the segments.
    {
        check(
            Boxes::friend_base("golbat") == 70 && Boxes::friend_base("chansey") == 140 &&
            Boxes::friend_base("togepi") == 120 && Boxes::friend_base("zubat") == 70 &&
            Boxes::friend_need("golbat") == 150 && Boxes::friend_need("chansey") == 80 &&
            Boxes::friend_need("togepi") == 100 && Boxes::FRIEND_EVOLVES == 220 && Boxes::FRIEND_BLOCK_STEPS == 128,
            "the friendship a species starts from, and how many points it needs for 220"
        );
        //  A block gives a point with a chance of one in two: for 150 points,
        //  324 blocks are 92 chances in 100 (exact: 0.9176), 378 are all but
        //  sure.
        check(
            Boxes::friend_blocks(0, 1.28) == 0 && Boxes::friend_blocks(-5, 1.28) == 0 &&
            Boxes::friend_blocks(150, 0.0) == 300 && Boxes::friend_blocks(150, 1.28) == 324 &&
            Boxes::friend_blocks(80, 1.28) == 178 && Boxes::friend_blocks(100, 1.28) == 219 &&
            Boxes::friend_blocks(150, 4.0) == 378 &&
            Boxes::friend_blocks(150, 2.0) > Boxes::friend_blocks(150, 1.0) &&
            Boxes::friend_blocks(151, 1.28) > Boxes::friend_blocks(150, 1.28),
            "the blocks of 128 steps to walk for the friendship a species needs"
        );
        bool wider = true;
        for (int tests = 0; tests + 1 < Boxes::FRIEND_TESTS; tests++){
            wider &= Boxes::friend_blocks_wanted("golbat", tests + 1) > Boxes::friend_blocks_wanted("golbat", tests);
        }
        check(
            wider && Boxes::friend_blocks_wanted("golbat", 0) == 324 && Boxes::friend_blocks_wanted("golbat", 3) == 378 &&
            Boxes::friend_blocks_wanted("golbat", 5) == 400 &&
            Boxes::friend_blocks_wanted("golbat", 99) == Boxes::friend_blocks_wanted("golbat", 5) &&
            Boxes::friend_blocks_wanted("golbat", -1) == Boxes::friend_blocks_wanted("golbat", 0) &&
            Boxes::friend_blocks_wanted("chansey", 0) == 178 && Boxes::friend_blocks_wanted("togepi", 0) == 219,
            "a wider margin of steps after each level trained without the evolution"
        );

        Boxes::FriendRecords records;
        records["golbat"].blocks = 120;
        records["golbat"].tests = 1;
        records["chansey"].blocks = 0;
        records["chansey"].tests = 0;
        const std::string text = Boxes::friend_to_text(records);
        Boxes::FriendRecords back;
        Boxes::FriendRecords bad;
        check(
            text == "friend golbat 120 1\n" && Boxes::friend_from_text(text, back) && back.size() == 1 &&
            back["golbat"].blocks == 120 && back["golbat"].tests == 1 &&
            Boxes::friend_from_text("", bad) && bad.empty() &&
            Boxes::friend_from_text("# a comment\r\n\r\nfriend togepi 5 0\r\nfriend golbat 7 2", bad) && bad.size() == 2 &&
            bad["togepi"].blocks == 5 && bad["golbat"].tests == 2 &&
            !Boxes::friend_from_text("friend golbat 1", bad) && !Boxes::friend_from_text("friend golbat x 1", bad) &&
            !Boxes::friend_from_text("friend golbat 1 -1", bad) && !Boxes::friend_from_text("walked golbat 1 1", bad) &&
            !Boxes::friend_from_text("friend golbat 1 1 1", bad) && bad.empty(),
            "the file of what was walked for the friendship, and what is not taken from it"
        );

        //  The boxes of the level test, with a CHANSEY more.
        Boxes::BoxCensus with_chansey = census;
        {
            Boxes::BoxPokemon one;
            one.box = 1;
            one.cell = 10;
            one.slug = "chansey";
            one.level = 20;
            with_chansey.pokemon.push_back(one);
        }
        const std::vector<Boxes::EvolveLine> plan = Boxes::evolve_plan(table, with_chansey);
        const std::vector<Boxes::LevelTarget> only_golbat = Boxes::friend_targets(Boxes::evolve_plan(table, census), Boxes::FriendRecords());
        const std::vector<Boxes::LevelTarget> fresh = Boxes::friend_targets(plan, Boxes::FriendRecords());
        Boxes::FriendRecords nearly;
        nearly["golbat"].blocks = 320;
        Boxes::FriendRecords all_tried;
        all_tried["golbat"].tests = Boxes::FRIEND_TESTS;
        const std::vector<Boxes::LevelTarget> golbat_near = Boxes::friend_targets(plan, nearly);
        const std::vector<Boxes::LevelTarget> golbat_out = Boxes::friend_targets(plan, all_tried);
        const std::vector<Boxes::LevelTarget> chansey_out = Boxes::friend_targets(plan, Boxes::FriendRecords(), {"blissey"});
        check(
            only_golbat.size() == 1 && only_golbat[0].slug == "crobat" && only_golbat[0].from_slug == "golbat" &&
            only_golbat[0].friendship && only_golbat[0].level == 30 && only_golbat[0].goal == 31 &&
            only_golbat[0].blocks == 324 && only_golbat[0].walked == 0 && only_golbat[0].tests == 0 &&
            fresh.size() == 2 && fresh[0].slug == "blissey" && fresh[0].goal == 21 && fresh[0].blocks == 178 &&
            fresh[1].slug == "crobat" &&
            golbat_near.size() == 2 && golbat_near[0].slug == "crobat" && golbat_near[0].walked == 320 &&
            golbat_near[1].slug == "blissey" &&
            golbat_out.size() == 1 && golbat_out[0].slug == "blissey" &&
            chansey_out.size() == 1 && chansey_out[0].slug == "crobat" &&
            Boxes::level_targets(plan).size() == 2,
            "the Pokemon of the boxes that evolve by friendship: the fewest blocks still to walk first, one at its "
            "next level, left out after six levels without it, and not mixed with those that evolve by a level"
        );
        check(
            Boxes::friend_targets_text(fresh) ==
                "Blissey (CHANSEY Lv 20, box 2 cell 11, 0 of 178 blocks of 128 steps walked), "
                "Crobat (GOLBAT Lv 30, box 1 cell 10, 0 of 324 blocks of 128 steps walked)" &&
            Boxes::friend_targets_text(golbat_near).find("320 of 324 blocks") != std::string::npos,
            "the targets as one line for the log"
        );

        Boxes::RaiseFile file;
        file.out = true;
        file.box = 0;
        file.cell = 9;
        file.extra = "articuno";
        file.from = "golbat";
        file.becomes = "crobat";
        file.goal = 31;
        file.friendship = true;
        Boxes::RaiseFile read;
        Boxes::RaiseFile plain;
        plain.out = true;
        plain.box = 0;
        plain.cell = 9;
        plain.extra = "articuno";
        plain.from = "golbat";
        plain.becomes = "crobat";
        plain.goal = 31;
        Boxes::RaiseFile other;
        check(
            Boxes::raise_to_text(file) == "raise 1 0 9 articuno golbat crobat 31 friend\n" &&
            Boxes::raise_from_text(Boxes::raise_to_text(file), read) && read.out && read.friendship && read.goal == 31 &&
            Boxes::raise_to_text(plain) == "raise 1 0 9 articuno golbat crobat 31\n" &&
            Boxes::raise_from_text(Boxes::raise_to_text(plain), read) && read.out && !read.friendship &&
            !Boxes::raise_from_text("raise 1 0 9 articuno golbat crobat 31 level", other) &&
            !Boxes::raise_from_text("raise 1 0 9 articuno golbat crobat 31 friend more", other),
            "the file of a training under way says when it is the one after a walk for friendship"
        );
        check(
            story_friends_place() == "the evolving by friendship" && story_friend_place("crobat") == "walking for CROBAT" &&
            story_friend_place("crobat") != story_level_place("crobat"),
            "the places of the friendship segments for the failures of a run"
        );

        int friends = 0;
        bool shape = true;
        for (size_t s = 0; s < script.segment_count; s++){
            const StorySegment& segment = script.segments[s];
            if (segment.step_count < 3 || script.step(segment, 0).type != StepType::SKIP_IF_NO_LEVELS ||
                script.step(segment, 0).p1 != 1){
                continue;
            }
            friends++;
            size_t out_at = 0;
            size_t pace_at = 0;
            size_t raise_at = 0;
            size_t in_at = 0;
            int outs = 0;
            int paces = 0;
            int raises = 0;
            int ins = 0;
            int saves = 0;
            for (size_t k = 0; k < segment.step_count; k++){
                const StoryStep& step = script.step(segment, k);
                if (step.type == StepType::LEVEL_OUT){
                    out_at = k;
                    outs++;
                    shape &= step.p1 == 1;
                }else if (step.type == StepType::PACE){
                    pace_at = k;
                    paces++;
                    //  A line of 3 tiles or more between two walls, and the direction along it.
                    shape &= step.p1 >= 3 && step.dir != DPAD_NONE;
                }else if (step.type == StepType::RAISE){
                    raise_at = k;
                    raises++;
                }else if (step.type == StepType::LEVEL_IN){
                    in_at = k;
                    ins++;
                }else if (step.type == StepType::SAVE){
                    saves++;
                }
            }
            shape &= story_once_segment(script, segment) && outs == 1 && paces == 1 && raises == 1 && ins == 1 &&
                saves == 1 && out_at < pace_at && pace_at < raise_at && raise_at < in_at &&
                (size_t)script.step(segment, out_at).p0 == in_at - out_at &&
                script.step(segment, 1).type == StepType::FLY &&
                script.step(segment, segment.step_count - 1).type == StepType::SAVE &&
                script.step(segment, pace_at + 1).type == StepType::WALK;
            //  Given up from a save in it: not possible (the Pokemon is out of its box).
            for (size_t i = 2; i + 1 < segment.step_count; i++){
                shape &= story_once_leave(script, segment, i) == OnceLeave::NO;
            }
        }
        check(
            friends == 11 && shape,
            "the eleven segments that evolve by friendship (eight before the egg, three after it): FLY, the PC, the walk, the training, the PC, a save at the end only"
        );
    }

    //  The Elite Four for experience (build 46): which of the boxes, the
    //  places, and the five rounds.
    {
        check(
            Boxes::EXP_ROUND_MIN == 20000 && Boxes::exp_to_go(43, 55) == 86868 && Boxes::exp_to_go(55, 55) == 0 &&
            Boxes::exp_to_go(56, 55) == 0 && Boxes::exp_to_go(0, 50) == 0 && Boxes::exp_to_go(-1, 50) == 0 &&
            Boxes::exp_to_go(50, 101) == 0 && Boxes::exp_to_go(99, 100) == 1000000 - 970299,
            "the experience points to go from a level to another, on the curve of the medium fast group"
        );
        Boxes::BoxCensus more = census;
        auto add = [&](int box, int cell, const char* slug, int level){
            Boxes::BoxPokemon one;
            one.box = box;
            one.cell = cell;
            one.slug = slug;
            one.level = level;
            more.pokemon.push_back(one);
        };
        //  Nothing of the census so far has 20000 points to go (PIDGEOTTO Lv 40
        //  to 41 is 4921, METAPOD Lv 8 to 10 is 488).
        const bool none_yet = Boxes::exp_targets(Boxes::evolve_plan(table, more)).empty();
        add(3, 0, "pupitar", 43);
        const std::vector<Boxes::LevelTarget> one = Boxes::exp_targets(Boxes::evolve_plan(table, more));
        const std::vector<Boxes::LevelTarget> left_out = Boxes::exp_targets(Boxes::evolve_plan(table, more), {"tyranitar"});
        more.pokemon.back().level = 52;
        const std::vector<Boxes::LevelTarget> edge = Boxes::exp_targets(Boxes::evolve_plan(table, more));
        more.pokemon.back().level = 53;
        const std::vector<Boxes::LevelTarget> below = Boxes::exp_targets(Boxes::evolve_plan(table, more));
        more.pokemon.back().level = -1;
        const std::vector<Boxes::LevelTarget> unknown = Boxes::exp_targets(Boxes::evolve_plan(table, more));
        check(
            none_yet && one.size() == 1 && one[0].slug == "tyranitar" && one[0].from_slug == "pupitar" &&
            one[0].level == 43 && one[0].goal == 55 && one[0].exp == 86868 && one[0].box == 3 && one[0].cell == 0 &&
            left_out.empty() && edge.size() == 1 && edge[0].exp == 25767 && below.empty() && unknown.empty(),
            "the Pokemon of the boxes for a round of the Elite Four: 20000 points to go or more, a known level, the "
            "most first"
        );
        //  Build 56: the segments by level leave the ones with 20000 points to go
        //  or more to the rounds of the Elite Four, unless they failed there.
        {
            auto light = [&](int level, const std::set<std::string>& exp_without = std::set<std::string>()){
                more.pokemon.back().level = level;
                return Boxes::level_targets_light(Boxes::evolve_plan(table, more), std::set<std::string>(), exp_without);
            };
            const std::vector<Boxes::LevelTarget> heavy = light(43);
            const std::vector<Boxes::LevelTarget> failed = light(43, {"tyranitar"});
            const std::vector<Boxes::LevelTarget> at_edge = light(52);
            const std::vector<Boxes::LevelTarget> just_below = light(53);
            const std::vector<Boxes::LevelTarget> not_known = light(-1);
            //  (The census has light targets of its own: the PIDGEOTTO and the METAPOD.)
            auto has = [](const std::vector<Boxes::LevelTarget>& targets){
                for (const Boxes::LevelTarget& target : targets){
                    if (target.slug == "tyranitar"){
                        return true;
                    }
                }
                return false;
            };
            check(
                !has(heavy) && has(failed) && !has(at_edge) && has(just_below) && has(not_known) &&
                !heavy.empty() && heavy.size() + 1 == failed.size() && heavy.size() + 1 == just_below.size(),
                "the segments by level leave a Pokemon with 20000 points to go or more to the Elite Four, unless it "
                "failed there twice in a row (then it is trained at Victory Road); a level that is not known is not heavy"
            );
        }
        more.pokemon.back().level = 43;
        check(
            Boxes::exp_targets_text(Boxes::exp_targets(Boxes::evolve_plan(table, more))) ==
                "Tyranitar (PUPITAR Lv 43, box 4 cell 1, to level 55, about 86868 points to go)" &&
            story_exp_rounds_place() == "the Elite Four for experience" &&
            story_exp_place("tyranitar") == "the Elite Four for TYRANITAR" &&
            story_exp_place("tyranitar") != story_level_place("tyranitar"),
            "the targets as one line for the log, and the places of the rounds for the failures of a run"
        );
        {
            //  For "What failed": the visit of 15 December 2026 that looked for a
            //  NIDORAN M that the PC's boxes had.
            using AIPlaysAll::PartCounts::Outcome;
            const std::set<std::string> three{"nidoran-m", "paras", "venonat"};
            const std::map<std::string, int> had{{"nidoran-m", 0}, {"paras", 0}, {"venonat", 1}};
            const std::map<std::string, int> has{{"nidoran-m", 0}, {"paras", 1}, {"venonat", 2}};
            const std::vector<StoryVisitPart> visit =
                story_visit_parts("Route3", three, {"nidoran-m", "venonat"}, had, has, 73, false, false);
            check(
                visit.size() == 3 && visit[0].outcome == Outcome::FAILED &&
                visit[0].why == "none caught in 73 battles at Route3" && visit[1].outcome == Outcome::WORKED &&
                visit[2].outcome == Outcome::WORKED &&
                story_visit_parts("x", {"paras"}, {"paras"}, had, had, 9, false, false)[0].outcome == Outcome::NOTHING &&
                story_visit_parts("x", {"paras"}, {"paras"}, had, had, 900, true, false)[0].outcome == Outcome::NOTHING &&
                story_visit_parts("x", {"paras"}, {"paras"}, had, had, 2, false, true)[0].outcome == Outcome::FAILED &&
                story_part_catch("nidoran-m") == "Catch NIDORAN-M" &&
                story_part_place(story_exp_place("tyranitar")) == story_part_place(story_exp_place("dragonite")) &&
                story_part_place(story_level_place("dragonair")) == story_part_place(story_levels_place()) &&
                story_part_place(story_friend_place("golbat")) == story_part_place(story_friends_place()) &&
                story_part_kind(4) == AIPlaysAll::PartCounts::Kind::LUCK &&
                story_part_kind(14) == AIPlaysAll::PartCounts::Kind::NORMAL &&
                story_part_kind(0) == AIPlaysAll::PartCounts::Kind::NORMAL &&
                story_part_place("FishViridian") == "Trip: FishViridian",
                "how a visit went for each species: caught, one of the two caught, none in 73 battles; too short, a "
                "shiny hunt; and the parts of the places"
            );
        }
        {
            const int64_t lost = 1798000000;
            const std::string text = story_round_lost_text("BULBASAUR", lost);
            const auto left = [&](int64_t now){
                return story_round_lost_hours_left(text, "BULBASAUR", now);
            };
            check(
                text == "BULBASAUR 1798000000\n" && left(lost) == 72 && left(lost + 3599) == 72 && left(lost + 3600) == 71 &&
                left(lost + 72 * 3600 - 1) == 1 && left(lost + 72 * 3600) == 0 && left(lost + 1000 * 3600) == 0,
                "a lost round of the Elite Four keeps the rounds out for three days"
            );
            check(
                left(lost - 1) == 0 && story_round_lost_hours_left(text, "SQUIRTLE", lost) == 0 &&
                story_round_lost_hours_left("\n", "BULBASAUR", lost) == 0 && story_round_lost_hours_left("", "BULBASAUR", lost) == 0 &&
                story_round_lost_hours_left("BULBASAUR x", "BULBASAUR", lost) == 0,
                "not when the clock was set back, for another playthrough, or without a round in the file"
            );
        }
        //  (23 December 2026) A round was lost: what was left to the rounds is trained at Victory Road
        //  at the end of the run, in the last block of the segments by level.
        {
            const std::vector<Boxes::EvolveLine> plan = Boxes::evolve_plan(table, more);
            auto has_tyranitar = [](const std::vector<Boxes::LevelTarget>& targets){
                return std::any_of(targets.begin(), targets.end(), [](const Boxes::LevelTarget& target){
                    return target.slug == "tyranitar";
                });
            };
            bool blocks = true;
            for (const StoryScript* story : {
                &AutoStoryData::story_CHARMANDER(), &AutoStoryData::story_BULBASAUR(), &AutoStoryData::story_SQUIRTLE()
            }){
                size_t first = 0;
                size_t last = 0;
                blocks &= story_last_level_block(*story, first, last) && last == first + 9 &&
                    std::string(story->segments[first].id) == "C20_75_LEVEL_20" &&
                    std::string(story->segments[last].id) == "C20_84_LEVEL_29" &&
                    std::string(story->segments[last + 1].id).rfind("C20_EXP_", 0) == 0;
            }
            check(
                blocks && !has_tyranitar(Boxes::level_targets_light(plan)) && has_tyranitar(Boxes::level_targets(plan)),
                "the trainings at the end of a run that lost a round of the Elite Four: C20_75_LEVEL_20 to "
                "C20_84_LEVEL_29 in the three stories, with the ones that were left to the rounds"
            );
        }

        int rounds = 0;
        bool shape = true;
        for (size_t s = 0; s < script.segment_count; s++){
            const StorySegment& segment = script.segments[s];
            if (segment.step_count < 3 || script.step(segment, 0).type != StepType::SKIP_IF_NO_LEVELS ||
                script.step(segment, 0).p1 != 2){
                continue;
            }
            rounds++;
            size_t out_at = 0;
            size_t in_at = 0;
            size_t nurse_at = 0;
            size_t champion_at = 0;
            int outs = 0;
            int ins = 0;
            int raises = 0;
            int nurses = 0;
            int resets = 0;
            int flies = 0;
            for (size_t k = 0; k < segment.step_count; k++){
                const StoryStep& step = script.step(segment, k);
                if (step.type == StepType::LEVEL_OUT){
                    out_at = k;
                    outs++;
                    shape &= step.p1 == 2;
                }else if (step.type == StepType::LEVEL_IN){
                    in_at = k;
                    ins++;
                }else if (step.type == StepType::RAISE || step.type == StepType::PACE){
                    raises++;
                }else if (step.type == StepType::HEAL){
                    if (nurses == 0){
                        nurse_at = k;
                    }
                    nurses++;
                }else if (step.type == StepType::RESET){
                    resets++;
                    champion_at = k;
                }else if (step.type == StepType::FLY){
                    flies++;
                }
            }
            //  The League (the nurse first, for the loss handler), the Hall of
            //  Fame once, and FLY at the start and again after Oak's rating.
            shape &= story_once_segment(script, segment) && outs == 1 && ins == 1 && raises == 0 && resets == 1 &&
                flies == 2 && nurses >= 1 && out_at < nurse_at && nurse_at < champion_at && champion_at < in_at &&
                (size_t)script.step(segment, out_at).p0 == in_at - out_at &&
                script.step(segment, 1).type == StepType::FLY &&
                script.step(segment, segment.step_count - 1).type == StepType::SAVE &&
                script.step(segment, in_at + 1).type == StepType::WALK &&
                std::string(segment.id).find("_ELITE_FOUR") != std::string::npos &&
                std::string(segment.id).rfind("C20_EXP_", 0) == 0;
        }
        check(
            rounds == 28 && shape,
            "the 28 rounds of the Elite Four for experience (ten before the segments by level, twelve after them, "
            "six after the Day Care's): FLY, the PC, the nurse, the League, the Hall of Fame, FLY back, the PC, a "
            "save at the end"
        );
    }

    logger.log(
        "Auto Story test: the PC's boxes are read, and what is in them gets its stone or is traded (the PC's "
        "texts, the cells, the list as a file, the six stones, the trades for " + trade_gets + "; of the " +
        std::to_string(table.size()) + " species of FireRed with Charmander " +
        std::to_string(by_level + by_stone + by_friendship + by_other) + " only come by evolving: " +
        std::to_string(by_level) + " by level, " + std::to_string(by_stone) + " by a stone, " +
        std::to_string(by_friendship) + " by friendship, " + std::to_string(by_other) + " by level and stats; " +
        std::to_string(hows) + " ways of evolving in the table; in the story's data the segments " + where +
        ", C20_25_STONES, four of trades, four that fetch a stone, ten rounds of the Elite Four, 29 of levels and eleven of "
        "friendship): " +
        std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}

//  What the program calls a species is what Pokemon Automation calls it:
//  its readers of the summary and of the box give those names back, and the
//  program compares them with its own (18 November, build 38: "farfetch-d"
//  read, "farfetchd" in the table, and the trade of the FARFETCH'D failed
//  with the Pokemon in the party). Against the list of Pokemon Automation's
//  (Resources/Pokemon/Pokedex/Pokedex-National.json): the species the
//  program knows, the POKeDEX table with its numbers, the species the
//  story's steps name.
int check_species_names(Logger& logger){
    using namespace NintendoSwitch;
    using namespace NintendoSwitch::PokemonFRLG;
    const std::map<std::string, size_t>* dex = nullptr;
    try{
        dex = &Pokemon::SLUGS_TO_NATIONAL_DEX();
    }catch (const Exception& e){
        logger.log("Auto Story test: the species names were not compared: " + e.to_str(), COLOR_ORANGE);
        return 0;
    }catch (const std::exception& e){
        logger.log(std::string("Auto Story test: the species names were not compared: ") + e.what(), COLOR_ORANGE);
        return 0;
    }
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const std::string& what){
        checks++;
        if (!fine){
            wrong++;
            logger.log("Auto Story test: failed: " + what, COLOR_RED);
        }
    };
    auto unknown = [&](const std::string& slug){
        return dex->count(slug) == 0;
    };

    std::string not_known;
    size_t known_species = 0;
    for (const AutoStoryDex::SpeciesInfo& info : AutoStoryDex::species()){
        known_species++;
        if (unknown(info.slug)){
            not_known += (not_known.empty() ? "" : ", ") + std::string(info.slug);
        }
    }
    check(known_species > 300 && not_known.empty(), "species the program knows that Pokemon Automation names otherwise: " + not_known);

    size_t rows = 0;
    std::string table_wrong;
    {
        size_t count = 0;
        const AutoStoryDex::CollectionEntry* entries = AutoStoryDex::collection(count);
        for (size_t k = 0; k < count; k++){
            rows++;
            auto iter = dex->find(entries[k].slug);
            if (iter == dex->end() || iter->second != (size_t)entries[k].dex){
                table_wrong += (table_wrong.empty() ? "" : ", ") + std::string(entries[k].slug);
            }
        }
    }
    check(rows > 150 && table_wrong.empty(), "POKeDEX table rows whose name or number is not Pokemon Automation's: " + table_wrong);

    //  The steps that name one species: the table asked (SKIP_IF_OWNED),
    //  the one a trade gives, the one a box gives out.
    size_t named = 0;
    std::string steps_wrong;
    const StoryScript& script = AutoStoryData::story_CHARMANDER();
    for (size_t k = 0; k < script.step_count; k++){
        const StoryStep& step = script.steps[k];
        if (step.type != StepType::SKIP_IF_OWNED && step.type != StepType::TRADE && step.type != StepType::BOX_OUT){
            continue;
        }
        named++;
        if (unknown(step.text)){
            steps_wrong += (steps_wrong.empty() ? "" : ", ") + std::string(step.text);
        }
    }
    check(named > 5 && steps_wrong.empty(), "species the story's steps name that Pokemon Automation names otherwise: " + steps_wrong);

    logger.log(
        "Auto Story test: the species names are Pokemon Automation's (" + std::to_string(known_species) + " species, " +
        std::to_string(rows) + " rows of the POKeDEX table with their numbers, " + std::to_string(named) +
        " species the story's steps name): " + std::to_string(checks - wrong) + " of " + std::to_string(checks) +
        " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}

}


int run_ui_screenshots(QApplication& application, MainWindow& window, const std::string& folder){
    Logger& logger = global_logger_tagged();
    const QString out = QString::fromStdString(folder);
    QDir().mkpath(out);
    logger.log("UI test: pictures of the interface go to " + QDir(out).absolutePath().toStdString(), COLOR_BLUE);
    //  An exception must not leave the program: that looks like a crash,
    //  while its message and the pictures taken so far say what went wrong.
    try{
        int failed = take_pictures(application, window, out, logger);
        failed += check_output_window(window, logger);
        failed += check_text_colors(logger);
        failed += check_settings_file(window, logger);
        failed += check_older_audio_settings(logger);
        failed += check_missing_audio_devices(logger);
        failed += check_device_aliases(logger);
        failed += check_assistant(out, logger);
        failed += check_name_mark(logger);
        failed += check_text_lines(logger);
        failed += check_updates(logger);
        failed += check_updater(out, logger);
        failed += check_disk_cleanup(out, logger);
        failed += check_test_log(out, logger);
        failed += check_story_times(logger);
        failed += check_shiny_clip(logger);
        failed += check_known_video_colors(logger);
        failed += check_video_display(logger);
        failed += check_video_close(logger);
        failed += check_history_frames(logger);
        failed += check_frame_conversion(logger);
        failed += check_periodic_runner(logger);
        failed += check_log_rotation(logger);
        failed += check_model_memory(logger);
        failed += check_old_settings(logger);
        failed += fast_jpeg_tests(logger);
        failed += run_instances_checks(logger);
        failed += run_card_reader_checks(logger);
        failed += check_collection_lists(out, logger);
        failed += check_money_trip(logger);
        failed += check_battle_question(logger);
        failed += check_ferry_talk(logger);
        failed += check_bump(logger);
        failed += check_slow_steps(logger);
        failed += check_poison_flash(logger);
        failed += check_look_after_stop(logger);
        failed += check_place(logger);
        failed += check_short_story(logger);
        failed += check_spare_hp(logger);
        failed += check_prize_money(logger);
        failed += check_early_birds(logger);
        failed += check_safari_table(logger);
        failed += check_next_steps(logger);
        failed += check_vitamins_and_coins(logger);
        failed += check_leave_out(logger);
        failed += check_boxes(logger);
        failed += check_species_names(logger);
        return failed == 0 ? 0 : 1;
    }catch (const Exception& e){
        logger.log("UI test: stopped by an exception: " + e.to_str(), COLOR_RED);
    }catch (const std::exception& e){
        logger.log(std::string("UI test: stopped by an exception: ") + e.what(), COLOR_RED);
    }
    return 1;
}


namespace{

//  The window as the screens of the setup: from the games to a program and the
//  settings and back, with Claude's panel over the right. The real programs
//  and settings are opened, as a person opens them. Returns how many checks
//  failed.
int check_app_interface(const QString& out, Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool ok, const char* what){
        checks++;
        if (!ok){
            wrong++;
            logger.log(std::string("App interface test: FAILED: ") + what, COLOR_RED);
        }
    };
    //  Light on a black ground: something is drawn (not only the black).
    auto has_content = [](const QImage& image){
        int lit = 0;
        for (int y = 0; y < image.height(); y += 8){
            for (int x = 0; x < image.width(); x += 8){
                if (image.pixelColor(x, y).lightness() > 40){
                    lit++;
                }
            }
        }
        return lit > 60;
    };

    MainWindow window(nullptr, true);
    window.setAttribute(Qt::WA_DontShowOnScreen, true);
    window.resize(1600, 900);
    window.show();
    AIPlaysAll::AppView* view = window.app_view();
    check(view != nullptr, "the window has the screens of the setup");
    if (view == nullptr){
        return wrong;
    }
    int number = 0;
    auto save = [&](const char* name, bool preview){
        number++;
        let_run(100);
        const QImage picture = view->picture();
        const QString base = QString::number(number).rightJustified(2, '0') + "-" + name;
        if (picture.save(out + "/" + base + ".png")){
            logger.log("App interface test: saved " + base.toStdString() + ".png");
        }else{
            wrong++;
            logger.log("App interface test: could not save " + base.toStdString() + ".png", COLOR_RED);
        }
        if (preview){
            picture.scaledToWidth(960, Qt::SmoothTransformation).save(out + "/preview-" + base + ".jpg", "JPG", 72);
        }
        return picture;
    };
    //  The cross on the left is on every page: Games, Devices, Together and
    //  Runs on its arms, what plays in its middle, and the search and the
    //  settings under it.
    auto menu_there = [&]{
        for (const char* id : {"arm:games", "arm:devices", "arm:together", "arm:runs", "arm:now", "arm:say", "arm:settings"}){
            if (!view->has_button(id)){
                logger.log(std::string("App interface test: not there: ") + id, COLOR_RED);
                return false;
            }
        }
        return true;
    };

    //  ---- the games
    logger.log("App interface test: the games.");
    view->wait(2.5);
    check(view->page() == "games", "the window starts on the games");
    check(menu_there(), "the cross is on the left, with the search and the settings");
    check(!view->has_button("app:settings") && !view->has_button("app:about"), "no bar along the top");
    check(!view->has_button("later"), "no 'Choose later': there is nothing to leave");
    check(has_content(save("games", true)), "the games are drawn");

    //  ---- every arm of the cross, and back on the games
    struct Arm{
        const char* id;
        const char* page;
    };
    for (const Arm& arm : {
        Arm{"arm:devices", "devices"}, Arm{"arm:together", "together"}, Arm{"arm:runs", "runs"},
        Arm{"arm:now", "now"}, Arm{"arm:settings", "preferences"}, Arm{"arm:games", "games"},
    }){
        logger.log(std::string("App interface test: ") + arm.id + ".");
        check(view->click(arm.id), "an arm of the cross can be pressed");
        view->wait(1.5);
        if (view->page() != arm.page){
            logger.log(std::string("App interface test: ") + arm.id + " leads to " + view->page().toStdString() + ", not to " + arm.page, COLOR_RED);
        }
        check(view->page() == arm.page, "each arm of the cross leads to its own page");
        check(menu_there(), "and the cross is there too");
        check(has_content(save(arm.page, true)), "which is drawn");
    }

    //  ---- say what you want
    logger.log("App interface test: say what you want.");
    check(view->click("arm:say"), "'Say what you want' can be pressed");
    view->wait(0.5);
    check(view->has_button("say:box") && view->has_button("say:row:0"), "it opens over the page, with the first choices");
    check(has_content(save("say", true)), "and is drawn");
    view->click("say:close");
    view->wait(0.4);
    check(!view->has_button("say:box") && view->page() == "games", "a click next to it closes it");

    //  A game that has programs.
    logger.log("App interface test: a game and its programs.");
    for (int c = 0; c < 40 && view->page() != "programs"; c++){
        if (view->click("game:" + QString::number(c))){
            view->wait(1.8);
        }
    }
    check(view->page() == "programs", "a game with programs leads to its programs");
    if (view->page() != "programs"){
        return wrong;
    }
    check(menu_there() && view->has_button("room-back"), "the cross is on the programs too, and the way back to the games");
    check(!view->has_button("later"), "and no 'Choose later'");
    check(has_content(save("programs", true)), "the programs are drawn");

    //  Start: the program runs on the page with the programs.
    logger.log("App interface test: the program.");
    //  The program that is started stops with an error here (no controller),
    //  which Pokemon Automation's code shows in a message box: a box that
    //  waits for a person, from whatever drew the screen next. It is closed as
    //  a person would, for as long as the program is open.
    int boxes = 0;
    QTimer box_closer;
    box_closer.setInterval(150);
    QObject::connect(&box_closer, &QTimer::timeout, [&boxes]{
        QWidget* modal = QApplication::activeModalWidget();
        for (QWidget* top : QApplication::topLevelWidgets()){
            if (modal == nullptr && top->isVisible() && qobject_cast<QMessageBox*>(top) != nullptr){
                modal = top;
            }
        }
        if (modal == nullptr){
            return;
        }
        boxes++;
        if (QDialog* dialog = qobject_cast<QDialog*>(modal)){
            dialog->reject();
        }else{
            modal->close();
        }
    });
    box_closer.start();
    //  (Settings, such as the game's "Game Settings" at the top of its list,
    //  have no Start: the first entry that can be started.)
    bool pressed = view->click("start");
    for (int c = 0; c < 40 && !pressed && view->has_button("prog:" + QString::number(c)); c++){
        view->click("prog:" + QString::number(c));
        view->wait(0.2);
        pressed = view->click("start");
    }
    check(pressed, "Start can be pressed");
    view->wait(1.8);
    check(view->page() == "programs" && view->hosting(), "Start opens the program on the page with the programs, the screen stays");
    check(has_content(save("program-runs-here", true)), "the page is drawn while the program is open");

    check(!view->has_button("program-page"), "no 'Open its page' on the programs: the program runs there");

    //  Its own page (its controller and its video), as a game without a page
    //  of programs opens it. The program that was started may still be
    //  getting ready (no controller here), or have run and stopped: until the
    //  window opens another.
    //  The program that was started (the first that can be: settings have no
    //  Start) stops by itself without a controller here: the page closes it
    //  and takes the card back. Its own page is opened after that, not in the
    //  middle of it. The window's events are let through for it (view->wait()
    //  only moves the screen's time on).
    for (int c = 0; c < 30 && view->hosting(); c++){
        let_run(300);
        view->wait(0.5);
    }
    box_closer.stop();
    logger.log("App interface test: the program that was started is closed again (" + std::to_string(boxes) + " message boxes closed).");
    if (view->hosting()){
        logger.log("App interface test: the program that was started is still open after 15 s (page " + view->page().toStdString() + ").", COLOR_RED);
    }
    const std::string HOST_GAME = Pokemon::STRING_POKEMON + " FireRed and LeafGreen";
    int refused = 0;
    for (int c = 0; c < 40 && view->page() != "host"; c++){
        if (window.open_program(HOST_GAME, "Auto Story")){
            view->wait(1.8);
        }else{
            refused++;
            view->wait(0.5);
        }
    }
    if (view->page() != "host" || !view->hosting()){
        //  What was in the way, for the log of the test.
        logger.log("App interface test: its own page did not open: page " + view->page().toStdString() +
            ", hosting " + (view->hosting() ? "yes" : "no") + ", the window refused " + std::to_string(refused) + " times.", COLOR_RED);
    }
    check(view->page() == "host" && view->hosting(), "a program on its own page is in the window, it does not leave");
    check(view->has_button("host-back"), "the way back is there");
    check(menu_there(), "the cross is on the program too");
    check(has_content(save("program", true)), "the program is drawn");
    let_run(300);

    //  The AI Assistant.
    logger.log("App interface test: the AI Assistant.");
    check(!view->claude_shown(), "the AI Assistant is not shown at first");
    window.show_assistant(true);
    view->wait(0.3);
    check(view->claude_shown(), "it can be shown next to the program");
    check(has_content(save("program-claude", true)), "the AI Assistant is drawn");
    window.show_assistant(false);
    view->wait(0.2);
    check(!view->claude_shown(), "and hidden again");

    //  All the settings, from the page with the most used ones.
    logger.log("App interface test: the settings.");
    check(view->click("arm:settings"), "the settings can be pressed over a program that does not run");
    view->wait(1.8);
    check(view->page() == "preferences", "they are a page of their own");
    check(view->click("all-settings"), "'All settings' can be pressed");
    view->wait(1.8);
    check(view->page() == "host" && view->hosting(), "all the settings open in the window");
    check(menu_there(), "with the same cross");
    check(has_content(save("settings", true)), "the settings are drawn");

    //  Back.
    logger.log("App interface test: back.");
    check(view->click("host-back"), "the way back can be pressed");
    view->wait(1.8);
    if (view->page() != "games" || view->hosting()){
        logger.log("App interface test: back leads to " + view->page().toStdString() + (view->hosting() ? ", with a program open" : ""), COLOR_RED);
    }
    check(view->page() == "games" && !view->hosting(), "back from the settings leads to the games");


    logger.log(
        "App interface test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}

}


int run_app_screenshots(QApplication& application, const std::string& folder){
    (void)application;
    Logger& logger = global_logger_tagged();
    const QString out = QString::fromStdString(folder);
    QDir().mkpath(out);
    logger.log("App interface test: pictures go to " + QDir(out).absolutePath().toStdString(), COLOR_BLUE);
    try{
        return check_app_interface(out, logger) == 0 ? 0 : 1;
    }catch (const Exception& e){
        logger.log("App interface test: stopped by an exception: " + e.to_str(), COLOR_RED);
    }catch (const std::exception& e){
        logger.log(std::string("App interface test: stopped by an exception: ") + e.what(), COLOR_RED);
    }
    return 1;
}



}
}
