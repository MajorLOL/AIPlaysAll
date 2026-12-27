/*  AIPlaysAll Window Video: a window on this computer as the video input
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  For a game that this computer shows itself, in a window of another program:
 *  Remote Play of a PlayStation or an Xbox, a game of this PC, an emulator. No
 *  capture card, and no OBS Studio with its virtual camera in between
 *  (experimental).
 *
 *  Qt takes the picture (QWindowCapture; on Windows with
 *  Windows.Graphics.Capture, so the window may be behind other windows, but not
 *  minimized). What is done with it: AIPlaysAll_WindowPicture.h.
 *
 *  The window is chosen by its title, in a menu that comes when "A window on
 *  this computer" is picked under Video Input. The title is saved: the window
 *  is found again when it is opened later, also in the next run. Never another
 *  window in its place.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_WindowVideo_H
#define PokemonAutomation_AIPlaysAll_WindowVideo_H

#include <atomic>
#include <memory>
#include <string>
#include <QStringList>
#include "Common/Cpp/Concurrency/Mutex.h"
#include "CommonFramework/VideoPipeline/VideoSourceDescriptor.h"
#include "CommonFramework/VideoPipeline/VideoSource.h"
#include "AIPlaysAll_WindowPicture.h"
#include "AIPlaysAll_WindowPlace.h"

class QApplication;
class QObject;

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace AIPlaysAll{


class VideoSourceDescriptor_Window : public VideoSourceDescriptor{
public:
    VideoSourceDescriptor_Window()
        : VideoSourceDescriptor(VideoSourceType::Window)
    {}
    explicit VideoSourceDescriptor_Window(std::string title)
        : VideoSourceDescriptor(VideoSourceType::Window)
        , m_title(std::move(title))
    {}

    //  A new descriptor from the saved title. Descriptors are not changed once
    //  made (#2128).
    static std::shared_ptr<const VideoSourceDescriptor_Window> from_json(const JsonValue& json);

    //  Empty: no window was chosen yet.
    const std::string& title() const{ return m_title; }

    virtual bool operator==(const VideoSourceDescriptor& x) const override;
    virtual std::string display_name() const override;

    //  Shows the windows that are open now, in a menu at the mouse. nullptr
    //  (keep this one) when none is picked.
    virtual std::shared_ptr<const VideoSourceDescriptor> run_post_select() const override;
    virtual JsonValue to_json() const override;

    virtual std::unique_ptr<VideoSource> make_VideoSource(
        Logger& logger,
        Resolution resolution,
        VideoFormat format,
        FramesPerSecond fps
    ) const override;

private:
    const std::string m_title;
};



class VideoSource_Window : public VideoSource{
public:
    enum class State{
        NOT_CHOSEN,     //  no title
        WAITING,        //  the window is not open
        MINIMIZED,      //  it is, but Windows draws nothing of it
        NOT_SUPPORTED,  //  not on this computer (Linux with Wayland)
        SHOWN,
    };

    //  What a picture shows of which window, for a program that clicks in it
    //  (AIPlaysAll_PhoneGameWindow.h). In pixels of the screen.
    struct View{
        //  nullptr: not known (not Windows, or its title bar was not measured).
        WindowHandle window = nullptr;
        //  What the program draws itself, without the title bar and the borders.
        int width = 0;
        int height = 0;
        //  The part of that which is on the canvas.
        PictureBox part;
    };

    //  "resolution": 1280x720, or else 1920x1080 is made. "black_bars": black
    //  bars around a 16:9 game are cut off; not for a window of another shape
    //  (both screens of a 3DS), of which a part can be black for a while.
    //  "every": no more than one picture in this time.
    VideoSource_Window(
        Logger& logger, std::string title, Resolution resolution, bool black_bars = true,
        std::chrono::milliseconds every = std::chrono::milliseconds(0)
    );
    virtual ~VideoSource_Window();

    virtual Resolution current_resolution() const override{
        return m_resolution;
    }
    virtual VideoFormat current_format() const override{
        return VideoFormat::OTHER;
    }
    virtual FramesPerSecond current_fps() const override{
        return 60;
    }
    virtual const VideoFormatSet& supported_formats() const override{
        return m_formats;
    }

    //  The picture is as old as the window's own last change at most 0.1 s: a
    //  window that stands still gives no new pictures, but the last one is
    //  still what it shows.
    virtual VideoSnapshot snapshot_latest_blocking() override;
    virtual VideoSnapshot snapshot_recent_nonblocking(WallClock min_time) override;

    virtual QWidget* make_display_QtWidget(QWidget* parent) override;

    State state() const{ return m_state.load(std::memory_order_acquire); }

    //  The last picture, and what it shows.
    VideoSnapshot snapshot_with_view(View& view);

private:
    class Finder;   //  In the thread of the window: looks for the window.
    class Worker;   //  In a thread of its own: takes the pictures of it.
    class Display;

    void publish(const VideoSnapshot& snapshot, const View& view);
    void no_picture(State state);

private:
    Logger& m_logger;
    const std::string m_title;
    const Resolution m_resolution;
    const bool m_black_bars;
    const std::chrono::milliseconds m_every;
    VideoFormatSet m_formats;

    std::atomic<State> m_state;
    std::atomic<bool> m_stopping{false};
    //  The worker has no window: the finder looks for it.
    std::atomic<bool> m_needs_window{false};

    Mutex m_lock;
    VideoSnapshot m_last;
    View m_view;

    std::unique_ptr<QObject> m_finder;
    QObject* m_worker = nullptr;
};



//  For as long as one of these is there, a window is shown whole: black next to
//  its 16:9 middle is not cut off. For a program that plays what has another
//  shape (the two screens of a Nintendo DS), and that has to know where a point of
//  the picture is in the window.
class WholeWindow{
public:
    WholeWindow();
    ~WholeWindow();
    WholeWindow(const WholeWindow&) = delete;
    void operator=(const WholeWindow&) = delete;
};


//  The test of all of it together (CI and by hand), with a real window:
//  "--window-test <folder>" starts the program again as a window with a known
//  picture ("--window-test-window <title>"), shows that window with a
//  VideoSource_Window, and checks the picture, also after that window was
//  closed and opened again. Report: <folder>/window-test.txt, with the pictures.
//  Exit code 0: it works; 2: windows cannot be shown on this computer.
extern const char* const WINDOW_TEST_OPTION;
extern const char* const WINDOW_TEST_WINDOW_OPTION;
//  Is this one of the two?
bool is_window_test(int argc, char* argv[]);
int run_window_test(QApplication& application, int argc, char* argv[]);


//  The titles of the windows of other programs that are open now. In the thread
//  of the interface only.
QStringList titles_of_other_windows();


void add_tests_WindowVideo(UnitTestDatabase& database);


}
}
#endif
