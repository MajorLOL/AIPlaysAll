/*  AIPlaysAll Capture Cards
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The capture cards that AIPlaysAll knows by name, and what the formats of any
 *  card say about it.
 *
 *  Every capture card reaches the program in the same way: Windows lists it as
 *  a video input (Qt Multimedia, which uses Media Foundation), whether it is a
 *  UVC card that needs no driver (Elgato HD60 X, HD60 S+, Cam Link 4K, the
 *  cheap USB 3 dongles, Magewell, Razer Ripsaw, AVerMedia Live Gamer Ultra,
 *  ...) or a card whose maker's driver makes it a video input (Elgato HD60 S,
 *  4K60 S+, the internal Pro cards, AVerMedia's internal cards). So nothing
 *  has to be added for a card to work: this file adds what to tell the user
 *  about the card (does it need a driver, which resolution and frame rate is
 *  best, what to look out for), and the rule for the default format that the
 *  video pipeline follows (QFormatAggregator.cpp).
 *
 *  The facts come from the makers' pages (see CAPTURE-CARDS.md); none of the
 *  cards has been tried with AIPlaysAll yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_CaptureCards_H
#define PokemonAutomation_AIPlaysAll_CaptureCards_H

#include <string>
#include <vector>
#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include "CommonFramework/VideoPipeline/VideoFormats.h"

class QCameraDevice;
class QImage;

namespace PokemonAutomation{

class VideoFeed;

namespace AIPlaysAll{


//  How the card reaches the computer.
enum class CaptureLink{
    USB3,           //  USB 3 (or USB-C, Thunderbolt): uncompressed 1080p at 60 fps.
    USB2,           //  USB 2: 1080p comes compressed, or at fewer frames.
    INTERNAL,       //  A card inside the computer (PCIe).
    VIRTUAL,        //  Not a card: the picture of a program (OBS Studio).
    CAMERA,         //  Not a card: a camera.
};

struct KnownCaptureCard{
    const char* slug;
    const char* name;           //  "Elgato HD60 X"
    //  Pieces of the name Windows gives it, in lower case. A piece that starts
    //  with "=" must be the whole name.
    std::vector<const char*> names;
    CaptureLink link;
    bool needs_driver;          //  The maker's driver must be installed, or Windows shows no card.
    const char* best;           //  "1080p at 60 fps": what to pick under the video.
    const char* note;           //  What to look out for (English; translated where it is shown).
};

//  The cards, the most specific names first.
const std::vector<KnownCaptureCard>& known_capture_cards();

//  The card of a name as Windows gives it ("Game Capture HD60 X"), or nullptr.
const KnownCaptureCard* recognize_capture_card(const QString& description);


//  One format a card offers.
struct CaptureMode{
    int width = 0;
    int height = 0;
    int fps = 0;
    VideoFormat format = VideoFormat::OTHER;
};
//  The formats of a card as the programs see them: with "At most 60 fps from
//  the capture card" (Settings, Video Pipeline) through limit_to_60_fps().
std::vector<CaptureMode> capture_modes(const QCameraDevice& device);

//  The rule of that setting (QFormatAggregator.cpp): of each resolution the
//  rates above 60 are left out when it has one of 60 or less (in any format).
std::vector<CaptureMode> limit_to_60_fps(const std::vector<CaptureMode>& modes);

//  Of two formats at the same frame rate, the one with the lower number is
//  taken: NV12, YUYV and YUV420P need no decoding; MJPEG has to be decoded by
//  the processor; P010 is the 10 bits of an HDR picture, whose colors differ
//  from the ones the readers of the programs expect.
int capture_format_rank(VideoFormat format);

//  A frame rate that is smooth enough to be taken over a larger picture
//  (50 is the TV of Europe; 60 is 59.94 rounded).
bool smooth_frame_rate(size_t fps);

//  The format the program takes when nothing was chosen under the video: the
//  same rule as QFormatAggregator.cpp. Of 4K, 1080p and 1440p the first that
//  comes at 50 fps or more, else the first of 4K, 1080p, 1440p and 720p that
//  is there, else the largest; of that resolution the most frames a second,
//  and of those the format with the lowest rank. (A card that gives 4K at 30
//  and 1080p at 60, like the HD60 X, gets 1080p at 60.)
CaptureMode default_capture_mode(const std::vector<CaptureMode>& modes);


//  What to tell about a card: its name if it is known, and what its formats
//  say (it gives only 30 fps, its fastest format is compressed, ...).
struct CaptureAdvice{
    const KnownCaptureCard* card = nullptr;
    CaptureMode chosen;                 //  The default (width 0: the card gave no formats).
    bool slow = false;                  //  Less than 50 fps at the default: worth a look.
    bool not_a_card = false;            //  A camera.
    bool above_60 = false;              //  More than 60 fps: more than any console sends.
    bool above_1080p = false;           //  Larger than 1080p: more than the programs read.
    QString en;                         //  In English (the log, the report for Claude).
    QString shown;                      //  In the language of the program.
    QStringList shown_lines;            //  The same, one sentence or two a line (the setup page).
    //  Something to look at: slow, compressed, HDR, above 60 fps or 1080p.
    bool worth_a_look() const;
};
CaptureAdvice capture_advice(const QString& description, const std::vector<CaptureMode>& modes);

//  One line for the log when a program opens the card: "Capture card: Elgato
//  HD60 X (USB 3, no driver needed). Best: 1080p at 60 fps. ...".
std::string capture_log_line(const QString& description, const std::vector<CaptureMode>& modes);

//  The cards whose maker's driver must be installed, for the advice when no
//  card is seen: "Elgato HD60 S, ...".
QString cards_that_need_a_driver();


//  The physical device (Windows: its container id, the same for the video and
//  the sound of one USB capture card) of a video input (QCameraDevice::id(),
//  the device's path) or an audio input (QAudioDevice::id(), the endpoint id).
//  Empty when it is not known (not Windows, a device that is gone).
QByteArray camera_container(const QByteArray& camera_id);
QByteArray audio_container(const QByteArray& audio_id);


//  The capture card of the setup page, which a program also takes when its
//  own video input was never chosen. Of "names" (the video inputs, as Windows
//  names them): the one called "wanted" (the card chosen on that page), else
//  the first that is a capture card, else the first. -1: there is none.
int setup_card_index(const QStringList& names, const QString& wanted);
//  The same, but first by the device's id ("ids": QCameraDevice::id() of each
//  of "names"; "wanted_id" the one chosen). Two cards of the same kind have
//  the same name (2x "USB3 Video"): by name both installations took the
//  first (two consoles at once, 10 December 2026). By name when the id is not
//  there (another USB port can give a card another id).
int setup_card_index(
    const QStringList& names, const QString& wanted,
    const QList<QByteArray>& ids, const QByteArray& wanted_id
);
//  Which of them is the card that was chosen for this installation, and no other
//  one. -1: it is not there, or it is not certain which one it is. As a program
//  finds the card that it saved (card_now(), below), or by its name when the id
//  that was kept says nothing: named_card_index(), -1 when there are two with
//  that name, there ever were ("two_seen", camera_kind()), or another
//  installation chose the one that is there ("others", ids).
//  setup_card_index() gives another card then, and that can be the one of
//  another console (24 December 2026: the HD60 X of FireRed was gone, and its
//  page showed the colour bars of the USB3 Video of the second Switch, with
//  the question whether the console was on).
int chosen_card_now(const QStringList& names, const QList<QByteArray>& ids);
int named_card_index(
    const QStringList& names, const QString& wanted,
    const QList<QByteArray>& ids, const QByteArray& wanted_id,
    const QList<QByteArray>& others, const QList<QByteArray>& two_seen
);
//  What the page shows while that card is not there: the first capture card (or
//  one that is not known by its name) that no other installation chose. -1: none.
int stand_in_index(const QStringList& names, const QList<QByteArray>& ids, const QList<QByteArray>& others);
//  The ids of the cards that the other installations chose.
QList<QByteArray> cards_of_others();
//  Which one the page shows after a card came or went: the chosen card
//  ("chosen", see above) when it is there, also when it has just come back;
//  else the one it showed ("used", "used_id") when that is still there. -1:
//  neither is.
int card_index_after_change(
    int chosen, const QStringList& names, const QList<QByteArray>& ids,
    const QString& used, const QByteArray& used_id
);

//  The card that the setup offers first when none was chosen yet for this
//  installation: the first capture card that no other installation has open
//  ("in_use", one for each of "names"), else as setup_card_index() does.
int free_card_index(const QStringList& names, const QList<bool>& in_use);

//  The name and the id of the card chosen on the setup page (of this
//  installation). The id is empty for a choice from before 10 December 2026.
QString setup_card_name();
QByteArray setup_card_id();
//  The user picks a card on the page: it is the one of this installation.
void keep_setup_card(const QString& name, const QByteArray& id);

//  That card now: its id (QCameraDevice::id(), what CameraInfo holds) and
//  name, from the list the video pipeline keeps. Empty: no video input, or
//  the card of this installation is not connected (missing_setup_card()): a
//  program does not take the card of another console in its place.
struct SetupCard{
    std::string id;
    std::string name;
};
SetupCard setup_capture_card();
//  The card of this installation when it is not connected. Its name is empty:
//  it is, or none was chosen. Its id is empty: that id can be another card.
SetupCard missing_setup_card();
//  Does a program that saved this camera take the card chosen on the setup page?
//  When it is that card (also in another USB port) or one that was chosen there
//  before, or when the saved one is not there (any more). False when none was
//  chosen on that page.
bool is_setup_card(const std::string& saved_id);
//  And its sound: is this the sound of a card that was chosen there before?
bool is_earlier_card_audio(const std::string& audio_id);
//  A program starts and has no picture ("video"): what to say when that is
//  because the card of this installation is not connected. Empty: it is not.
//  It ends with what to do: missing_card_advice().
std::string missing_card_text(const VideoFeed& video);
QString missing_card_advice();

//  A camera that a program saved and that is not there any more: Windows
//  gives the same card another id in another USB port (or after a driver
//  update), and the program then had no picture (24 December 2026).
//  camera_kind(): the maker and the product in an id of Windows
//  ("...usb#vid_0fd9&pid_008a&mi_00"); empty when the id does not say them.
//  kinds_with_two(): the kinds of which "ids" has two cards or more. Cheap
//  cards of many brands are of one kind.
//  moved_card_index(): of "ids" the card that must be the saved one: the only
//  one of its kind. -1: none, the saved one is there, or it could be another
//  card: there are two, there ever were ("two_seen", kinds), or another
//  installation chose one with another id ("others").
QByteArray camera_kind(const QByteArray& camera_id);
QList<QByteArray> kinds_with_two(const QList<QByteArray>& ids);
int moved_card_index(
    const QList<QByteArray>& ids, const QByteArray& saved_id,
    const QList<QByteArray>& others, const QList<QByteArray>& two_seen
);
//  card_now(): which of "ids" a program opens that saved "saved_id" and shows
//  "shown_id" now (empty: nothing yet). The saved id stays what the user chose:
//  a card that goes back to its old port is simply there again. "moved_to": the
//  id under which that card was found before; empty when it never moved.
//  An id belongs to the port. So when a card moved and there are two of its
//  kind, the one in the old port can be the card of another console: "doubt",
//  and the user has to choose.
struct CardNow{
    int index;
    bool doubt;
};
CardNow card_now(
    const QList<QByteArray>& ids, const QByteArray& saved_id, const QByteArray& shown_id,
    const QByteArray& moved_to, const QList<QByteArray>& others, const QList<QByteArray>& two_seen
);
//  Every list of GlobalMediaServices comes here (the first one when the program
//  starts): it saves the kinds with two. From any thread.
void remember_cards(const QList<QByteArray>& ids);
//  card_now() for the cards of this computer. An empty id: open the saved one,
//  there is nothing better. "doubt": open none. From any thread.
struct MovedCard{
    std::string id;
    std::string name;
    bool doubt = false;
};
MovedCard moved_capture_card(const std::string& saved_id, const std::string& shown_id = std::string());
//  The user chose this card by hand: it is the right one where it is now.
void capture_card_chosen(const std::string& id);

//  The colour bars that many capture cards show when no HDMI signal comes in
//  (the USB3 Video dongles: white, yellow, cyan, green, magenta, red, blue,
//  black; the 7 bars of SMPTE without the black). Frames come, so the page
//  said "Live"; but the console sends nothing (off, cable, or a dock without
//  enough power).
bool looks_like_color_bars(const QImage& image);

//  While one of these lives, a program takes nothing of the setup page (no
//  card, no sound, no board: setup_capture_card(), setup_card_audio_id() and
//  setup_board_port() answer empty). For the programs that the page with the
//  programs makes only to show their options (PanelLists.cpp): with the card
//  such a program opened the camera that the page itself shows, again with
//  each program that was picked (build 120: no picture, "Stopping Camera...").
class SetupChoicesOff{
public:
    SetupChoicesOff();
    ~SetupChoicesOff();
    SetupChoicesOff(const SetupChoicesOff&) = delete;
    void operator=(const SetupChoicesOff&) = delete;
};
bool setup_choices_off();


//  The sound of a capture card: of the audio inputs ("audio_names", with the
//  physical device of each in "audio_containers", empty when not known), the
//  one of the same USB device as the video ("camera_container"), else the one
//  that shares the most words of its name with "camera_name" (words such as
//  "USB", "Video" or "Audio" do not count). -1: none.
int card_audio_index(
    const QString& camera_name, const QByteArray& camera_container,
    const QStringList& audio_names, const QList<QByteArray>& audio_containers
);

//  The audio input (QAudioDevice::id()) of the setup page's card, which a
//  program also takes when its own audio input was never chosen. Empty: none.
std::string setup_card_audio_id();
//  The audio input of any card. Empty: none.
std::string card_audio_id(const SetupCard& card);


//  The checks of this file: the number that failed, what failed in "report".
int capture_card_tests(QStringList& report);



}
}
#endif
