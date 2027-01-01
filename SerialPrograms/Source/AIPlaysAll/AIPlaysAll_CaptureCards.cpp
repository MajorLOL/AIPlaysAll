/*  AIPlaysAll Capture Cards
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <mutex>
#include <QAudioDevice>
#include <QCameraDevice>
#include <QCameraFormat>
#include <QDateTime>
#include <QImage>
#include <QMediaDevices>
#include <QRegularExpression>
#include <QSettings>
#include "CommonFramework/VideoPipeline/Backends/VideoFrameQt.h"
#include "CommonFramework/VideoPipeline/Backends/MediaServicesQt6.h"
#include "CommonFramework/VideoPipeline/VideoPipelineOptions.h"
#include "CommonFramework/VideoPipeline/VideoSession.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_CaptureCards.h"
#include "AIPlaysAll_OldSettings.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cfgmgr32.h>
#include <mmdeviceapi.h>
#include <propsys.h>
#pragma comment(lib, "cfgmgr32.lib")
#pragma comment(lib, "ole32.lib")
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

//  What to pick under the video.
const char* const BEST_1080_60 = "1080p at 60 fps";
const char* const BEST_4K_60 = "4K or 1080p at 60 fps";
const char* const BEST_720_60 = "720p at 60 fps";
const char* const BEST_60 = "60 fps";

//  What to look out for; several cards share one.
const char* const NOTE_HD60X =
    "4K comes at 30 fps only: 1080p at 60 fps is quicker. Turn HDR off on the console: an HDR picture has other colors than the programs expect.";
const char* const NOTE_4K30 =
    "4K comes at 30 fps only: 1080p at 60 fps is quicker.";
const char* const NOTE_USB3_ONLY =
    "Plug it into a USB 3 port (blue, or USB-C): on USB 2 it gives no picture.";
const char* const NOTE_ELGATO_DRIVER =
    "Install Elgato 4K Capture Utility: it brings the driver. Without it Windows shows no card.";
const char* const NOTE_4KX =
    "For 4K at 60 fps it needs a USB port of 10 Gbit/s; 1080p at 60 fps works on any USB 3 port.";
const char* const NOTE_CAMLINK =
    "It has no HDMI out to a TV: play on the computer's screen, or put an HDMI splitter before it.";
const char* const NOTE_OLD_ELGATO =
    "An old card that compresses the picture itself, so the picture comes late: fine for slow programs, not for exact timing or AI Plays.";
const char* const NOTE_AVER_DRIVER =
    "Install AVerMedia's driver (it comes with RECentral or Streaming Center). Without it Windows shows no card.";
const char* const NOTE_USB2 =
    "A USB 2 card: at 1080p the picture comes compressed or with fewer frames. 720p at 60 fps reacts quicker, if it offers that.";
const char* const NOTE_MAGEWELL =
    "Its own scaler gives every resolution at the full frame rate, with a short and steady delay.";
const char* const NOTE_MS2130 =
    "A cheap USB 3 dongle (most have the MS2130 chip): it takes up to 4K in and gives up to 1080p at 60 fps. Pick an uncompressed format (YUYV or NV12) at 60 fps; it is a few frames later than a branded card.";
const char* const NOTE_MS2109 =
    "A cheap USB 2 dongle (most have the MS2109 chip): 1080p comes compressed (MJPEG), often at 30 fps. 720p at 60 fps reacts quicker; a USB 3 dongle (MS2130) gives 1080p at 60.";
const char* const NOTE_OBS =
    "Set the video of OBS Studio to 60 fps (Settings, Video) and start its virtual camera before the program.";
const char* const NOTE_CAMERA =
    "A camera, not a capture card: pick the capture card under the video.";
const char* const NOTE_BLACKMAGIC =
    "Install Blackmagic Desktop Video: it brings the driver.";
const char* const NOTE_RIPSAW =
    "Take 1080p at 60 fps (the Ripsaw X gives 4K at 30 only).";

QString normalized(const QString& description){
    return description.toLower().replace(QRegularExpression("\\s+"), " ").trimmed();
}

const char* link_text(const KnownCaptureCard& card){
    switch (card.link){
    case CaptureLink::USB3:
        return card.needs_driver ? "USB 3, with the maker's driver" : "USB 3, no driver needed";
    case CaptureLink::USB2:
        return card.needs_driver ? "USB 2, with the maker's driver" : "USB 2, no driver needed";
    case CaptureLink::INTERNAL:
        return "inside the computer, with the maker's driver";
    case CaptureLink::VIRTUAL:
        return "the picture of a program, not a card";
    case CaptureLink::CAMERA:
        return "a camera, not a capture card";
    }
    return "";
}

const char* format_name(VideoFormat format){
    switch (format){
    case VideoFormat::P010:     return "P010";
    case VideoFormat::NV12:     return "NV12";
    case VideoFormat::YUV420P:  return "YUV420P";
    case VideoFormat::YUYV:     return "YUYV";
    case VideoFormat::MJPEG:    return "MJPEG";
    case VideoFormat::OTHER:    return "another format";
    }
    return "another format";
}

//  An English text and its translation, with %1, %2 filled in.
struct Both{
    QString en;
    QString shown;
};
Both both(const char* text, const QStringList& args = QStringList()){
    Both out{QString::fromUtf8(text), tr_ui(text)};
    for (const QString& arg : args){
        out.en = out.en.arg(arg);
        out.shown = out.shown.arg(arg);
    }
    return out;
}
void append(Both& to, const Both& part, QStringList* lines = nullptr){
    if (part.en.isEmpty()){
        return;
    }
    to.en += (to.en.isEmpty() ? "" : " ") + part.en;
    to.shown += (to.shown.isEmpty() ? "" : " ") + part.shown;
    if (lines != nullptr){
        lines->append(part.shown);
    }
}

}



const std::vector<KnownCaptureCard>& known_capture_cards(){
    static const std::vector<KnownCaptureCard> cards{
        //  Elgato. Which ones are UVC and which need a driver: Elgato's
        //  "Elgato Hardware Drivers - Windows 10/11".
        {"elgato-hd60x",    "Elgato HD60 X",            {"hd60 x"},                             CaptureLink::USB3, false, BEST_1080_60, NOTE_HD60X},
        {"elgato-hd60s+",   "Elgato HD60 S+",           {"hd60 s+"},                            CaptureLink::USB3, false, BEST_1080_60, NOTE_USB3_ONLY},
        {"elgato-hd60s",    "Elgato HD60 S",            {"hd60 s"},                             CaptureLink::USB3, true,  BEST_1080_60, NOTE_ELGATO_DRIVER},
        {"elgato-4k60s+",   "Elgato 4K60 S+",           {"4k60 s+"},                            CaptureLink::USB3, true,  BEST_4K_60,   NOTE_ELGATO_DRIVER},
        {"elgato-hd60pro",  "Elgato HD60 Pro",          {"hd60 pro"},                           CaptureLink::INTERNAL, true, BEST_1080_60, NOTE_ELGATO_DRIVER},
        {"elgato-4k60pro",  "Elgato 4K60 Pro",          {"4k60 pro"},                           CaptureLink::INTERNAL, true, BEST_4K_60, NOTE_ELGATO_DRIVER},
        {"elgato-4kpro",    "Elgato 4K Pro",            {"4k pro"},                             CaptureLink::INTERNAL, true, BEST_4K_60, NOTE_ELGATO_DRIVER},
        {"elgato-camlinkpro", "Elgato Cam Link Pro",    {"cam link pro"},                       CaptureLink::INTERNAL, true, BEST_1080_60, NOTE_ELGATO_DRIVER},
        {"elgato-4kx",      "Elgato 4K X",              {"4k x"},                               CaptureLink::USB3, false, BEST_4K_60,   NOTE_4KX},
        {"elgato-4ks",      "Elgato 4K S",              {"elgato 4k s", "=4k s"},               CaptureLink::USB3, false, BEST_1080_60, NOTE_4K30},
        {"elgato-neo",      "Elgato Game Capture Neo",  {"capture neo", "elgato neo"},          CaptureLink::USB3, false, BEST_1080_60, NOTE_4K30},
        {"elgato-camlink4k", "Elgato Cam Link 4K",      {"cam link 4k"},                        CaptureLink::USB3, false, BEST_1080_60, NOTE_CAMLINK},
        {"elgato-camlink",  "Elgato Cam Link",          {"cam link"},                           CaptureLink::USB3, false, BEST_1080_60, NOTE_CAMLINK},
        {"elgato-hd60",     "Elgato Game Capture HD60", {"=game capture hd60", "=elgato game capture hd60"}, CaptureLink::USB2, true, BEST_1080_60, NOTE_OLD_ELGATO},
        {"elgato-hd",       "Elgato Game Capture HD",   {"=game capture hd", "=elgato game capture hd"},     CaptureLink::USB2, true, BEST_720_60, NOTE_OLD_ELGATO},

        //  AVerMedia.
        {"avermedia-gc553", "AVerMedia Live Gamer Ultra", {"live gamer ultra", "gc553"},        CaptureLink::USB3, false, BEST_1080_60, NOTE_4K30},
        {"avermedia-gc551", "AVerMedia Live Gamer Extreme", {"live gamer extreme", "gc550", "gc551"}, CaptureLink::USB3, false, BEST_1080_60, ""},
        {"avermedia-gc555", "AVerMedia Live Gamer Bolt", {"live gamer bolt", "gc555"},          CaptureLink::USB3, false, BEST_4K_60,   ""},
        //  Before the GC311: "gc311" is in its name too, and that one is USB 2.
        {"avermedia-gc311g2", "AVerMedia StreamLine MINI+", {"streamline mini+", "gc311g2"},    CaptureLink::USB3, false, BEST_1080_60, ""},
        {"avermedia-gc311", "AVerMedia Live Gamer Mini", {"live gamer mini", "gc311"},          CaptureLink::USB2, false, BEST_1080_60, NOTE_USB2},
        {"avermedia-gc513", "AVerMedia Live Gamer Portable 2", {"live gamer portable 2", "gc513", "gc510"}, CaptureLink::USB2, false, BEST_1080_60, NOTE_USB2},
        {"avermedia-internal", "AVerMedia Live Gamer 4K or HD (internal)", {"live gamer 4k", "live gamer hd", "gc573", "gc575", "gc570", "gc571"}, CaptureLink::INTERNAL, true, BEST_1080_60, NOTE_AVER_DRIVER},
        {"avermedia",       "AVerMedia",                {"avermedia", "live gamer", "live streamer"}, CaptureLink::USB3, false, BEST_1080_60, ""},

        //  Others with a name of their own.
        {"magewell",        "Magewell USB Capture",     {"usb capture hdmi", "usb capture sdi", "usb capture aio", "magewell"}, CaptureLink::USB3, false, BEST_1080_60, NOTE_MAGEWELL},
        {"razer-ripsaw",    "Razer Ripsaw",             {"ripsaw"},                             CaptureLink::USB3, false, BEST_1080_60, NOTE_RIPSAW},
        {"genki-shadowcast", "Genki ShadowCast",        {"shadowcast"},                         CaptureLink::USB3, false, BEST_1080_60, ""},
        {"blackmagic",      "Blackmagic",               {"blackmagic", "decklink", "ultrastudio", "intensity"}, CaptureLink::INTERNAL, true, BEST_1080_60, NOTE_BLACKMAGIC},
        {"elgato",          "Elgato",                   {"elgato", "game capture"},             CaptureLink::USB3, false, BEST_1080_60, ""},

        //  The cheap dongles without a brand: they call themselves by what they are.
        {"dongle-usb3",     "USB 3 HDMI dongle",        {"usb3 video", "usb3.0 video", "usb 3.0 video", "usb3 capture", "usb3.0 capture", "usb 3.0 capture", "ms2130"}, CaptureLink::USB3, false, BEST_1080_60, NOTE_MS2130},
        {"dongle-usb2",     "USB 2 HDMI dongle",        {"=usb video", "usb2.0 capture", "usb 2.0 capture", "usb2.0 video", "ms2109"}, CaptureLink::USB2, false, BEST_720_60, NOTE_MS2109},

        //  Not cards.
        {"obs",             "OBS Virtual Camera",       {"obs virtual camera", "obs-camera"},   CaptureLink::VIRTUAL, false, BEST_60, NOTE_OBS},
        {"camera",          "Camera",                   {"webcam", "integrated camera", "facetime", "brio", "c920", "c922", "front camera", "rear camera"}, CaptureLink::CAMERA, false, BEST_60, NOTE_CAMERA},
    };
    return cards;
}

const KnownCaptureCard* recognize_capture_card(const QString& description){
    const QString name = normalized(description);
    if (name.isEmpty()){
        return nullptr;
    }
    for (const KnownCaptureCard& card : known_capture_cards()){
        for (const char* piece : card.names){
            if (piece[0] == '='){
                if (name == QString::fromUtf8(piece + 1)){
                    return &card;
                }
            }else if (name.contains(QString::fromUtf8(piece))){
                return &card;
            }
        }
    }
    return nullptr;
}



std::vector<CaptureMode> capture_modes(const QCameraDevice& device){
    std::vector<CaptureMode> modes;
    for (const QCameraFormat& format : device.videoFormats()){
        CaptureMode mode;
        mode.width = format.resolution().width();
        mode.height = format.resolution().height();
        mode.fps = (int)(std::max<float>(format.maxFrameRate(), 0) + 0.5f);
        mode.format = QVideoFrameFormat_to_VideoFormat(format.pixelFormat());
        modes.push_back(mode);
    }
    //  (As the programs: the setting counts from the next start of the video.)
    if (GlobalSettings::instance().VIDEO_PIPELINE->MAX_60_FPS){
        modes = limit_to_60_fps(modes);
    }
    return modes;
}

std::vector<CaptureMode> limit_to_60_fps(const std::vector<CaptureMode>& modes){
    std::vector<CaptureMode> out;
    for (const CaptureMode& mode : modes){
        if (mode.fps <= 60){
            out.push_back(mode);
            continue;
        }
        //  Kept when this resolution has nothing of 60 or less, in any format:
        //  else 1080p at 120 as MJPEG (with no MJPEG of 60) stayed and, with
        //  the most frames, became the default over 1080p at 60 as NV12.
        bool slower = false;
        for (const CaptureMode& other : modes){
            if (other.width == mode.width && other.height == mode.height && other.fps <= 60){
                slower = true;
                break;
            }
        }
        if (!slower){
            out.push_back(mode);
        }
    }
    return out;
}

int capture_format_rank(VideoFormat format){
    switch (format){
    case VideoFormat::NV12:     return 0;
    case VideoFormat::YUYV:     return 1;
    case VideoFormat::YUV420P:  return 2;
    case VideoFormat::MJPEG:    return 3;
    case VideoFormat::P010:     return 4;
    case VideoFormat::OTHER:    return 5;
    }
    return 5;
}

bool smooth_frame_rate(size_t fps){
    return fps >= 50;
}

CaptureMode default_capture_mode(const std::vector<CaptureMode>& modes){
    if (modes.empty()){
        return CaptureMode();
    }
    auto fastest_at = [&](int width, int height, CaptureMode& out){
        bool found = false;
        for (const CaptureMode& mode : modes){
            if (mode.width != width || mode.height != height){
                continue;
            }
            if (!found || mode.fps > out.fps ||
                (mode.fps == out.fps && capture_format_rank(mode.format) < capture_format_rank(out.format))
            ){
                out = mode;
                found = true;
            }
        }
        return found;
    };
    struct Size{
        int width;
        int height;
    };
    static const Size SMOOTH_FIRST[] = {{3840, 2160}, {1920, 1080}, {2560, 1440}};
    static const Size PRIORITIES[] = {{3840, 2160}, {1920, 1080}, {2560, 1440}, {1280, 720}};
    CaptureMode best;
    for (const Size& size : SMOOTH_FIRST){
        if (fastest_at(size.width, size.height, best) && smooth_frame_rate((size_t)best.fps)){
            return best;
        }
    }
    for (const Size& size : PRIORITIES){
        if (fastest_at(size.width, size.height, best)){
            return best;
        }
    }
    //  The largest picture (as the aggregator: the last resolution in its order).
    const CaptureMode* largest = &modes[0];
    for (const CaptureMode& mode : modes){
        if (mode.width > largest->width || (mode.width == largest->width && mode.height > largest->height)){
            largest = &mode;
        }
    }
    fastest_at(largest->width, largest->height, best);
    return best;
}



CaptureAdvice capture_advice(const QString& description, const std::vector<CaptureMode>& modes){
    CaptureAdvice advice;
    advice.card = recognize_capture_card(description);
    advice.chosen = default_capture_mode(modes);
    Both text;
    if (advice.card != nullptr){
        const KnownCaptureCard& card = *advice.card;
        advice.not_a_card = card.link == CaptureLink::CAMERA;
        //  The kind of link and the best choice are texts of their own, in
        //  English in the report and translated in the window.
        const QString name = QString::fromUtf8(card.name);
        append(text, Both{
            QString("%1: %2 (%3).").arg(description, name, QString::fromUtf8(link_text(card))),
            tr_ui("%1: %2 (%3).").arg(description, name, tr_ui(link_text(card))),
        }, &advice.shown_lines);
        append(text, Both{
            QString("Best: %1.").arg(QString::fromUtf8(card.best)),
            tr_ui("Best: %1.").arg(tr_ui(card.best)),
        }, &advice.shown_lines);
        if (card.note[0] != '\0'){
            append(text, both(card.note), &advice.shown_lines);
        }
    }else{
        append(text, both("%1: not one of the cards AIPlaysAll knows by name; it works like any other video input.", {description}), &advice.shown_lines);
    }
    if (advice.chosen.width > 0){
        append(text, both("Without a choice under the video it takes %1p at %2 fps (%3).", {
            QString::number(advice.chosen.height),
            QString::number(advice.chosen.fps),
            QString::fromUtf8(format_name(advice.chosen.format)),
        }), &advice.shown_lines);
        advice.slow = !advice.not_a_card && !smooth_frame_rate((size_t)advice.chosen.fps);
        if (advice.slow){
            append(text, both("That is few frames a second: plug the card into a USB 3 port (blue, or USB-C), or pick 720p at 60 fps under the video if it offers that."), &advice.shown_lines);
        }else if (advice.chosen.format == VideoFormat::MJPEG){
            append(text, both("Its fastest format is compressed (MJPEG): the computer decodes it first, which takes a little time."), &advice.shown_lines);
        }else if (advice.chosen.format == VideoFormat::P010){
            append(text, both("Its fastest format is HDR (P010): turn HDR off on the console for the colors the programs expect."), &advice.shown_lines);
        }
        //  The same as the advice of the wait times (AIPlaysAll_WaitTimes.cpp):
        //  the programs read 1080p, and no console sends more than 60 fps
        //  (above 60 only when "At most 60 fps" was turned off).
        advice.above_1080p = !advice.not_a_card && advice.chosen.height > 1080;
        advice.above_60 = !advice.not_a_card && advice.chosen.fps > 60;
        if (advice.above_1080p){
            append(text, both("The programs read 1080p: a larger picture is only more work for the computer. On a slower computer pick 1080p under the video."), &advice.shown_lines);
        }
        if (advice.above_60){
            append(text, both("%1 fps is more than any console sends (60): each picture comes in a little sooner, but the computer does twice the work. \"At most 60 fps from the capture card\" in the settings (Video Pipeline) is on unless it was turned off: on a slower computer tick it again.", {
                QString::number(advice.chosen.fps),
            }), &advice.shown_lines);
        }
    }
    advice.en = text.en;
    advice.shown = text.shown;
    return advice;
}

bool CaptureAdvice::worth_a_look() const{
    return slow || above_60 || above_1080p ||
        (!not_a_card && (chosen.format == VideoFormat::MJPEG || chosen.format == VideoFormat::P010));
}

std::string capture_log_line(const QString& description, const std::vector<CaptureMode>& modes){
    return ("Capture card: " + capture_advice(description, modes).en).toStdString();
}

QString cards_that_need_a_driver(){
    QStringList names;
    for (const KnownCaptureCard& card : known_capture_cards()){
        if (card.needs_driver){
            names += QString::fromUtf8(card.name);
        }
    }
    return names.join(", ");
}



#ifdef _WIN32
namespace{

//  DEVPKEY_Device_InstanceId and DEVPKEY_Device_ContainerId (devpkey.h), here
//  so that no GUID has to be defined for the linker.
const DEVPROPKEY INSTANCE_ID_KEY = {
    {0x78c34fc8, 0x104a, 0x4aca, {0x9e, 0xa4, 0x52, 0x4d, 0x52, 0x99, 0x6e, 0x57}}, 256
};
const DEVPROPKEY CONTAINER_ID_KEY = {
    {0x8c7ed206, 0x3f8a, 0x4827, {0xb3, 0xab, 0xae, 0x9e, 0x1f, 0xae, 0xfc, 0x6c}}, 2
};

QByteArray guid_text(const GUID& guid){
    wchar_t text[64] = {};
    if (StringFromGUID2(guid, text, 64) <= 0){
        return QByteArray();
    }
    return QString::fromWCharArray(text).toUpper().toUtf8();
}

}

QByteArray camera_container(const QByteArray& camera_id){
    if (camera_id.isEmpty()){
        return QByteArray();
    }
    const std::wstring path = QString::fromUtf8(camera_id).toStdWString();
    DEVPROPTYPE type = 0;
    wchar_t instance[1024] = {};
    ULONG size = sizeof(instance);
    if (CM_Get_Device_Interface_PropertyW(path.c_str(), &INSTANCE_ID_KEY, &type, (PBYTE)instance, &size, 0) != CR_SUCCESS ||
        type != DEVPROP_TYPE_STRING
    ){
        return QByteArray();
    }
    DEVINST node = 0;
    if (CM_Locate_DevNodeW(&node, instance, CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS){
        return QByteArray();
    }
    GUID container = {};
    size = sizeof(container);
    if (CM_Get_DevNode_PropertyW(node, &CONTAINER_ID_KEY, &type, (PBYTE)&container, &size, 0) != CR_SUCCESS ||
        type != DEVPROP_TYPE_GUID
    ){
        return QByteArray();
    }
    return guid_text(container);
}

QByteArray audio_container(const QByteArray& audio_id){
    if (audio_id.isEmpty()){
        return QByteArray();
    }
    //  (The window's thread has COM already: this only counts it once more,
    //  or is told it has another kind, which is fine as well.)
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    QByteArray result;
    IMMDeviceEnumerator* devices = nullptr;
    IMMDevice* device = nullptr;
    IPropertyStore* store = nullptr;
    const std::wstring id = QString::fromUtf8(audio_id).toStdWString();
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&devices)) &&
        SUCCEEDED(devices->GetDevice(id.c_str(), &device)) &&
        SUCCEEDED(device->OpenPropertyStore(STGM_READ, &store))
    ){
        PROPERTYKEY key;
        key.fmtid = CONTAINER_ID_KEY.fmtid;
        key.pid = CONTAINER_ID_KEY.pid;
        PROPVARIANT value;
        PropVariantInit(&value);
        if (SUCCEEDED(store->GetValue(key, &value)) && value.vt == VT_CLSID && value.puuid != nullptr){
            result = guid_text(*value.puuid);
        }
        PropVariantClear(&value);
    }
    if (store != nullptr){
        store->Release();
    }
    if (device != nullptr){
        device->Release();
    }
    if (devices != nullptr){
        devices->Release();
    }
    if (SUCCEEDED(com)){
        CoUninitialize();
    }
    return result;
}
#else
QByteArray camera_container(const QByteArray& camera_id){
    (void)camera_id;
    return QByteArray();
}
QByteArray audio_container(const QByteArray& audio_id){
    (void)audio_id;
    return QByteArray();
}
#endif



namespace{
//  A capture card by its name, not a webcam or a virtual camera.
bool is_capture_card(const QString& name){
    const KnownCaptureCard* card = recognize_capture_card(name);
    return card != nullptr && card->link != CaptureLink::CAMERA && card->link != CaptureLink::VIRTUAL;
}
}
int setup_card_index(const QStringList& names, const QString& wanted){
    if (!wanted.isEmpty()){
        const int index = (int)names.indexOf(wanted);
        if (index >= 0){
            return index;
        }
    }
    for (int c = 0; c < (int)names.size(); c++){
        if (is_capture_card(names[c])){
            return c;
        }
    }
    return names.isEmpty() ? -1 : 0;
}
int free_card_index(const QStringList& names, const QList<bool>& in_use){
    for (int c = 0; c < (int)names.size(); c++){
        if (is_capture_card(names[c]) && !(c < (int)in_use.size() && in_use[c])){
            return c;
        }
    }
    return setup_card_index(names, QString());
}
int setup_card_index(
    const QStringList& names, const QString& wanted,
    const QList<QByteArray>& ids, const QByteArray& wanted_id
){
    if (!wanted_id.isEmpty()){
        for (int c = 0; c < (int)names.size() && c < (int)ids.size(); c++){
            if (ids[c] == wanted_id){
                return c;
            }
        }
    }
    return setup_card_index(names, wanted);
}
int named_card_index(
    const QStringList& names, const QString& wanted,
    const QList<QByteArray>& ids, const QByteArray& wanted_id,
    const QList<QByteArray>& others, const QList<QByteArray>& two_seen
){
    const int count = (int)std::min(names.size(), ids.size());
    const int by_id = wanted_id.isEmpty() ? -1 : (int)ids.indexOf(wanted_id);
    if (by_id >= 0 && by_id < count && (wanted.isEmpty() || names[by_id] == wanted)){
        return by_id;
    }
    int found = -1;
    for (int c = 0; c < count; c++){
        if (wanted.isEmpty() || names[c] != wanted){
            continue;
        }
        const QByteArray kind = camera_kind(ids[c]);
        if (kind.isEmpty()){
            return c;       //  The ids do not say which card it is: the first with its name.
        }
        if (found >= 0 || two_seen.contains(kind) || others.contains(ids[c])){
            return -1;
        }
        found = c;
    }
    return found;
}
int stand_in_index(const QStringList& names, const QList<QByteArray>& ids, const QList<QByteArray>& others){
    int unknown = -1;
    for (int c = 0; c < (int)std::min(names.size(), ids.size()); c++){
        if (others.contains(ids[c])){
            continue;
        }
        if (is_capture_card(names[c])){
            return c;
        }
        if (unknown < 0 && recognize_capture_card(names[c]) == nullptr){
            unknown = c;
        }
    }
    return unknown;
}
int card_index_after_change(
    int chosen, const QStringList& names, const QList<QByteArray>& ids,
    const QString& used, const QByteArray& used_id
){
    if (chosen >= 0){
        return chosen;
    }
    //  By its id first: two cards of the same kind have the same name.
    const int by_id = used_id.isEmpty() ? -1 : (int)ids.indexOf(used_id);
    return by_id >= 0 || used.isEmpty() ? by_id : (int)names.indexOf(used);
}
QString setup_card_name(){
    //  Where the setup page keeps it (AIPlaysAll_Setup.cpp, LiveInput).
    return QSettings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat)
        .value(instance_setting_key("capture_device")).toString();
}
QByteArray setup_card_id(){
    return QSettings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat)
        .value(instance_setting_key("capture_device_id")).toByteArray();
}
namespace{
//  In the Setup store, per installation: the ids of the cards that were chosen
//  before the one that is now.
const char* const EARLIER_KEY = "capture_device_ids_before";
QStringList earlier_cards(const QSettings& settings){
    return settings.value(instance_setting_key(EARLIER_KEY)).toStringList();
}
}
void keep_setup_card(const QString& name, const QByteArray& id){
    //  The id too: two cards of the same kind have the same name.
    QSettings settings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat);
    const QString before = settings.value(instance_setting_key("capture_device_id")).toString();
    QStringList earlier = earlier_cards(settings);
    if (!before.isEmpty() && before.toUtf8() != id && !earlier.contains(before)){
        earlier << before;
        settings.setValue(instance_setting_key(EARLIER_KEY), earlier);
    }
    settings.setValue(instance_setting_key("capture_device"), name);
    settings.setValue(instance_setting_key("capture_device_id"), id);
    capture_card_chosen(id.toStdString());
}
namespace{
std::atomic<int> setup_choices_off_count{0};
}
SetupChoicesOff::SetupChoicesOff(){
    setup_choices_off_count++;
}
SetupChoicesOff::~SetupChoicesOff(){
    setup_choices_off_count--;
}
bool setup_choices_off(){
    return setup_choices_off_count.load() > 0;
}

namespace{
//  The video inputs now, from the list the video pipeline keeps.
void video_inputs(QStringList& names, QList<QByteArray>& ids){
    const QList<QCameraDevice> cameras = GlobalMediaServices::instance().get_all_cameras_blocking();
    for (const QCameraDevice& camera : cameras){
        names << camera.description();
        ids << camera.id();
    }
}
//  The id that a camera, saved by a program, has now: another one in another USB
//  port. Empty: it is not there, or it is not certain which one it is.
std::string id_now(const std::string& saved_id){
    const MovedCard card = moved_capture_card(saved_id);
    if (!card.id.empty() || card.doubt){
        return card.id;
    }
    QStringList names;
    QList<QByteArray> ids;
    video_inputs(names, ids);
    return ids.contains(QByteArray::fromStdString(saved_id)) ? saved_id : std::string();
}
}
SetupCard setup_capture_card(){
    if (setup_choices_off() || current_console_code() == "mgba"){
        return SetupCard();
    }
    QStringList names;
    QList<QByteArray> ids;
    video_inputs(names, ids);
    int index = chosen_card_now(names, ids);
    if (index < 0 && setup_card_name().isEmpty()){
        //  None was chosen: the first capture card.
        index = setup_card_index(names, QString());
    }
    return index < 0 ? SetupCard() : SetupCard{ids[index].toStdString(), names[index].toStdString()};
}
SetupCard missing_setup_card(){
    const QString name = setup_card_name();
    if (setup_choices_off() || name.isEmpty()){
        return SetupCard();
    }
    QStringList names;
    QList<QByteArray> ids;
    video_inputs(names, ids);
    if (chosen_card_now(names, ids) >= 0){
        return SetupCard();
    }
    const QByteArray id = setup_card_id();
    return {camera_kind(id).isEmpty() ? std::string() : id.toStdString(), name.toStdString()};
}
bool is_setup_card(const std::string& saved_id){
    if (setup_choices_off() || setup_card_name().isEmpty()){
        return false;
    }
    const QSettings settings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat);
    if (setup_card_id() == QByteArray::fromStdString(saved_id) ||
        earlier_cards(settings).contains(QString::fromStdString(saved_id))
    ){
        return true;
    }
    const std::string id = id_now(saved_id);
    return id.empty() || id == setup_capture_card().id;
}
bool is_earlier_card_audio(const std::string& audio_id){
    const QStringList earlier = earlier_cards(
        QSettings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat)
    );
    if (setup_choices_off() || earlier.isEmpty()){
        return false;
    }
    QStringList names;
    QList<QByteArray> ids;
    video_inputs(names, ids);
    for (int c = 0; c < (int)ids.size(); c++){
        if (earlier.contains(QString::fromUtf8(ids[c])) &&
            card_audio_id({ids[c].toStdString(), names[c].toStdString()}) == audio_id
        ){
            return true;
        }
    }
    return false;
}
std::string missing_card_text(const VideoFeed& video){
    const VideoSession* session = dynamic_cast<const VideoSession*>(&video);
    if (session == nullptr){
        return std::string();
    }
    //  Only when it has the card of the setup page: the picture can also come
    //  from another card, a window or an emulator that was chosen for it.
    VideoSourceOption option;
    session->save(option);
    if (option.descriptor()->type != VideoSourceType::None || option.m_none_chosen){
        return std::string();
    }
    const std::string name = missing_setup_card().name;
    if (name.empty()){
        return std::string();
    }
    return (
        tr_ui("%1, the capture card of this installation, is not connected.").arg(QString::fromStdString(name)) +
        "\n\n" + missing_card_advice()
    ).toStdString();
}
QString missing_card_advice(){
    return tr_ui("Plug it into this computer and press Start again. Is it plugged in, or do you want to use another one? Then click on the name of the card below the picture and pick it.");
}


QByteArray camera_kind(const QByteArray& camera_id){
    //  \\?\usb#vid_0fd9&pid_008a&mi_00#7&2f1a3b4c&0&0000#{e5323777-...}\global
    //  Between the first two "#"; what follows is the place it is plugged in.
    const QByteArray id = camera_id.toLower();
    const int start = (int)id.indexOf("usb#vid_");
    if (start < 0 || !id.contains("&pid_")){
        return QByteArray();
    }
    const int end = (int)id.indexOf('#', start + 4);
    return end < 0 ? QByteArray() : id.mid(start, end - start);
}
QList<QByteArray> kinds_with_two(const QList<QByteArray>& ids){
    QList<QByteArray> found;
    for (int c = 0; c < (int)ids.size(); c++){
        const QByteArray kind = camera_kind(ids[c]);
        if (kind.isEmpty() || found.contains(kind)){
            continue;
        }
        for (int d = c + 1; d < (int)ids.size(); d++){
            if (ids[d] != ids[c] && camera_kind(ids[d]) == kind){
                found << kind;
                break;
            }
        }
    }
    return found;
}
int moved_card_index(
    const QList<QByteArray>& ids, const QByteArray& saved_id,
    const QList<QByteArray>& others, const QList<QByteArray>& two_seen
){
    const QByteArray kind = camera_kind(saved_id);
    if (kind.isEmpty() || ids.contains(saved_id) || two_seen.contains(kind)){
        return -1;
    }
    for (const QByteArray& other : others){
        //  (The same id: one card for two installations.)
        if (other != saved_id && camera_kind(other) == kind){
            return -1;
        }
    }
    int found = -1;
    for (int c = 0; c < (int)ids.size(); c++){
        if (camera_kind(ids[c]) != kind){
            continue;
        }
        if (found >= 0){
            return -1;
        }
        found = c;
    }
    return found;
}
CardNow card_now(
    const QList<QByteArray>& ids, const QByteArray& saved_id, const QByteArray& shown_id,
    const QByteArray& moved_to, const QList<QByteArray>& others, const QList<QByteArray>& two_seen
){
    //  A running program stays with the card that it shows.
    if (shown_id != saved_id && ids.contains(shown_id)){
        return {(int)ids.indexOf(shown_id), false};
    }
    if (ids.contains(saved_id)){
        //  It moved away from here before, and there are two of its kind: the
        //  card that is here now can be the other one.
        const QByteArray kind = camera_kind(saved_id);
        if (!moved_to.isEmpty() && (two_seen.contains(kind) || kinds_with_two(ids).contains(kind))){
            return {-1, true};
        }
        return {(int)ids.indexOf(saved_id), false};
    }
    return {moved_card_index(ids, saved_id, others, two_seen), false};
}
namespace{
//  In the Setup store, per installation: the cards that moved, as pairs (the id
//  that the programs saved, the id where the card was found).
const char* const MOVED_KEY = "capture_card_moved";
//  Also there, for all installations: the kinds of card of which two were ever
//  connected at the same time. Also kept here, for when the file cannot be
//  written.
const char* const TWO_SEEN_KEY = "capture_card_kinds_with_two";
std::mutex cards_lock;
QStringList two_seen_here;

//  "found" empty: this card did not move (any more). Under cards_lock.
void set_moved(QSettings& settings, const QByteArray& saved, const QByteArray& found){
    const QString key = instance_setting_key(MOVED_KEY);
    const QStringList before = settings.value(key).toStringList();
    QStringList pairs;
    for (int c = 0; c + 1 < (int)before.size(); c += 2){
        if (before[c].toUtf8() != saved){
            pairs << before[c] << before[c + 1];
        }
    }
    if (!found.isEmpty()){
        pairs << QString::fromUtf8(saved) << QString::fromUtf8(found);
    }
    if (pairs != before){
        settings.setValue(key, pairs);
    }
}

//  Under cards_lock.
QList<QByteArray> kinds_seen_twice(const QSettings& settings){
    QList<QByteArray> kinds;
    for (const QString& kind : settings.value(TWO_SEEN_KEY).toStringList() + two_seen_here){
        kinds << kind.toLatin1();
    }
    return kinds;
}
//  card_now() for a card of this installation, with what is kept of it.
CardNow find_card(const QList<QByteArray>& ids, const QByteArray& saved, const QByteArray& shown){
    std::lock_guard<std::mutex> lg(cards_lock);
    QSettings settings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat);
    QByteArray moved_to;
    const QStringList pairs = settings.value(instance_setting_key(MOVED_KEY)).toStringList();
    for (int c = 0; c + 1 < (int)pairs.size(); c += 2){
        if (pairs[c].toUtf8() == saved){
            moved_to = pairs[c + 1].toUtf8();
        }
    }
    const CardNow card = card_now(
        ids, saved, shown, moved_to,
        ids.contains(saved) ? QList<QByteArray>() : cards_of_others(),
        kinds_seen_twice(settings)
    );
    if (card.index >= 0){
        set_moved(settings, saved, ids[card.index] == saved ? QByteArray() : ids[card.index]);
    }
    return card;
}
}
QList<QByteArray> cards_of_others(){
    const QSettings settings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat);
    QList<QByteArray> found;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (const InstanceInfo& instance : InstanceRegistry(shared_base_path()).list(now, false)){
        const std::string id = instance.id.toStdString();
        if (id != current_instance()){
            found << settings.value(instance_setting_key_for("capture_device_id", id)).toByteArray();
        }
    }
    return found;
}
void remember_cards(const QList<QByteArray>& ids){
    const QList<QByteArray> kinds = kinds_with_two(ids);
    if (kinds.isEmpty()){
        return;
    }
    std::lock_guard<std::mutex> lg(cards_lock);
    QSettings settings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat);
    QStringList known = settings.value(TWO_SEEN_KEY).toStringList();
    const int before = (int)known.size();
    for (const QByteArray& kind : kinds){
        const QString name = QString::fromLatin1(kind);
        if (!two_seen_here.contains(name)){
            two_seen_here << name;
        }
        if (!known.contains(name)){
            known << name;
        }
    }
    if ((int)known.size() != before){
        settings.setValue(TWO_SEEN_KEY, known);
    }
}
MovedCard moved_capture_card(const std::string& saved_id, const std::string& shown_id){
    if (setup_choices_off()){
        return MovedCard();
    }
    const QList<QCameraDevice> cameras = GlobalMediaServices::instance().get_all_cameras_blocking();
    const QByteArray saved = QByteArray::fromStdString(saved_id);
    if (camera_kind(saved).isEmpty()){
        return MovedCard();
    }
    QList<QByteArray> ids;
    for (const QCameraDevice& camera : cameras){
        ids << camera.id();
    }

    const CardNow card = find_card(ids, saved, QByteArray::fromStdString(shown_id));
    if (card.index < 0){
        return {std::string(), std::string(), card.doubt};
    }
    return {ids[card.index].toStdString(), cameras[card.index].description().toStdString(), false};
}
int chosen_card_now(const QStringList& names, const QList<QByteArray>& ids){
    const QByteArray id = setup_card_id();
    if (!camera_kind(id).isEmpty()){
        return find_card(ids, id, QByteArray()).index;
    }
    std::lock_guard<std::mutex> lg(cards_lock);
    const QSettings settings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat);
    return named_card_index(names, setup_card_name(), ids, id, cards_of_others(), kinds_seen_twice(settings));
}
void capture_card_chosen(const std::string& id){
    std::lock_guard<std::mutex> lg(cards_lock);
    QSettings settings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat);
    set_moved(settings, QByteArray::fromStdString(id), QByteArray());
}


int card_audio_index(
    const QString& camera_name, const QByteArray& camera_container,
    const QStringList& audio_names, const QList<QByteArray>& audio_containers
){
    //  First the sound of the same USB device (Windows: its container id),
    //  whatever its name: the name of the sound of an Elgato HD60 X did not
    //  share a word with the name of its video ("Audio: no input found"), nor
    //  does "Digital Audio Interface" with "USB Video".
    if (!camera_container.isEmpty()){
        for (int c = 0; c < (int)audio_containers.size() && c < (int)audio_names.size(); c++){
            if (audio_containers[c] == camera_container){
                return c;
            }
        }
    }
    static const QStringList GENERIC{"video", "audio", "capture", "camera", "webcam", "device", "digital", "interface", "input", "usb", "microphone"};
    auto words = [](const QString& text){
        QStringList found;
        for (const QString& word : text.toLower().split(QRegularExpression("[^a-z0-9]+"), Qt::SkipEmptyParts)){
            if (word.size() >= 3 && !GENERIC.contains(word)){
                found << word;
            }
        }
        return found;
    };
    const QStringList wanted = words(camera_name);
    int best = -1;
    int best_score = 0;
    for (int c = 0; c < (int)audio_names.size(); c++){
        int score = 0;
        for (const QString& word : words(audio_names[c])){
            if (wanted.contains(word)){
                score++;
            }
        }
        if (score > best_score){
            best_score = score;
            best = c;
        }
    }
    return best;
}
std::string setup_card_audio_id(){
    return card_audio_id(setup_capture_card());
}
std::string card_audio_id(const SetupCard& card){
    if (card.id.empty()){
        return std::string();
    }
    QStringList names;
    QList<QByteArray> containers;
    const QList<QAudioDevice> inputs = QMediaDevices::audioInputs();
    for (const QAudioDevice& device : inputs){
        names << device.description();
        containers << audio_container(device.id());
    }
    const int index = card_audio_index(
        QString::fromStdString(card.name), camera_container(QByteArray::fromStdString(card.id)),
        names, containers
    );
    return index < 0 ? std::string() : inputs[index].id().toStdString();
}



int capture_card_tests(QStringList& report){
    int failures = 0;
    auto check = [&](bool ok, const QString& what){
        if (!ok){
            failures++;
            report += "FAILED: " + what;
        }
    };
    auto slug = [](const QString& name) -> QString{
        const KnownCaptureCard* card = recognize_capture_card(name);
        return card == nullptr ? QString() : QString::fromUtf8(card->slug);
    };

    //  A program made only for its options takes nothing of the setup page.
    check(!setup_choices_off(), "the setup page's choices are taken");
    {
        SetupChoicesOff only_options;
        check(setup_choices_off(), "not by a program made only for its options");
        check(setup_capture_card().id.empty() && setup_card_audio_id().empty(), "which gets no card and no sound");
    }
    check(!setup_choices_off(), "and after it they are taken again");

    //  The names as Windows gives them.
    check(slug("Game Capture HD60 X") == "elgato-hd60x", "the HD60 X");
    check(slug("Elgato HD60 X") == "elgato-hd60x", "the HD60 X by another name");
    check(slug("Game Capture HD60 S+") == "elgato-hd60s+", "the HD60 S+ is not the HD60 S");
    check(slug("Game Capture HD60 S") == "elgato-hd60s", "the HD60 S");
    check(slug("Game Capture HD60 Pro") == "elgato-hd60pro", "the HD60 Pro");
    check(slug("Game Capture 4K60 Pro MK.2") == "elgato-4k60pro", "the 4K60 Pro MK.2");
    check(slug("Game Capture HD60") == "elgato-hd60", "the old HD60");
    check(slug("Cam Link 4K") == "elgato-camlink4k", "the Cam Link 4K");
    check(slug("Live Gamer ULTRA-Video") == "avermedia-gc553", "the Live Gamer Ultra");
    check(slug("AVerMedia HD Capture GC573 1") == "avermedia-internal", "an internal AVerMedia");
    check(slug("Live Gamer MINI") == "avermedia-gc311", "the Live Gamer Mini");
    check(slug("AVerMedia GC311 1") == "avermedia-gc311", "the Live Gamer Mini by its number");
    check(slug("AVerMedia GC311G2 1") == "avermedia-gc311g2", "the StreamLine MINI+ (GC311G2, USB 3) is not the GC311 (USB 2)");
    check(slug("USB Capture HDMI 4K+") == "magewell", "a Magewell");
    check(slug("Razer Ripsaw HD") == "razer-ripsaw", "a Razer Ripsaw");
    check(slug("USB3 Video") == "dongle-usb3", "a USB 3 dongle");
    check(slug("USB Video") == "dongle-usb2", "a USB 2 dongle");
    check(slug("USB Video Device") == "", "a name with USB Video in it is not a dongle by that alone");
    check(slug("OBS Virtual Camera") == "obs", "OBS");
    check(slug("Integrated Webcam") == "camera", "a webcam");
    check(slug("Some Card") == "", "an unknown card");
    check(recognize_capture_card("") == nullptr, "no name");
    check(cards_that_need_a_driver().contains("Elgato HD60 S") && !cards_that_need_a_driver().contains("HD60 X"),
        "the cards that need a driver");

    //  The default format.
    const std::vector<CaptureMode> hd60x{
        {3840, 2160, 30, VideoFormat::NV12},
        {1920, 1080, 60, VideoFormat::P010},
        {1920, 1080, 60, VideoFormat::NV12},
        {1920, 1080, 60, VideoFormat::YUYV},
        {1280, 720, 60, VideoFormat::NV12},
    };
    CaptureMode chosen = default_capture_mode(hd60x);
    check(chosen.height == 1080 && chosen.fps == 60 && chosen.format == VideoFormat::NV12,
        "4K at 30 and 1080p at 60: 1080p at 60, NV12 before HDR");
    const std::vector<CaptureMode> four_k{
        {3840, 2160, 60, VideoFormat::NV12},
        {1920, 1080, 60, VideoFormat::NV12},
    };
    check(default_capture_mode(four_k).height == 2160, "4K at 60 stays 4K");
    const std::vector<CaptureMode> usb2{
        {1920, 1080, 5, VideoFormat::YUYV},
        {1920, 1080, 30, VideoFormat::MJPEG},
        {1280, 720, 60, VideoFormat::MJPEG},
    };
    chosen = default_capture_mode(usb2);
    check(chosen.height == 1080 && chosen.fps == 30 && chosen.format == VideoFormat::MJPEG,
        "a USB 2 dongle: 1080p at its most frames (not 720p by itself)");
    const std::vector<CaptureMode> odd{
        {640, 480, 30, VideoFormat::YUYV},
        {800, 600, 20, VideoFormat::YUYV},
    };
    check(default_capture_mode(odd).width == 800, "no usual resolution: the largest");
    check(default_capture_mode({}).width == 0, "no formats");

    //  At most 60 fps (the setting), as QFormatAggregator.cpp.
    const std::vector<CaptureMode> hd60x_120{
        {3840, 2160, 30, VideoFormat::NV12},
        {1920, 1080, 120, VideoFormat::NV12},
        {1920, 1080, 60, VideoFormat::NV12},
        {1920, 1080, 120, VideoFormat::MJPEG},
    };
    chosen = default_capture_mode(hd60x_120);
    check(chosen.height == 1080 && chosen.fps == 120 && chosen.format == VideoFormat::NV12, "1080p at 120 when it may");
    const std::vector<CaptureMode> limited = limit_to_60_fps(hd60x_120);
    chosen = default_capture_mode(limited);
    check(chosen.height == 1080 && chosen.fps == 60 && chosen.format == VideoFormat::NV12, "at most 60: 1080p at 60");
    check(limited.size() == 2, "at most 60: also no 1080p at 120 as MJPEG, when 1080p comes at 60 in another format");
    const std::vector<CaptureMode> only_fast{
        {1920, 1080, 60, VideoFormat::NV12},
        {1280, 720, 120, VideoFormat::MJPEG},
    };
    check(limit_to_60_fps(only_fast).size() == 2, "a resolution with nothing of 60 or less is kept as it is");
    check(capture_format_rank(VideoFormat::NV12) < capture_format_rank(VideoFormat::MJPEG) &&
        capture_format_rank(VideoFormat::MJPEG) < capture_format_rank(VideoFormat::P010), "the order of the formats");

    //  The advice.
    CaptureAdvice advice = capture_advice("Game Capture HD60 X", hd60x);
    check(advice.card != nullptr && !advice.slow && advice.en.contains("Elgato HD60 X") && advice.en.contains("1080p at 60 fps (NV12)") &&
        advice.en.contains("Best: 1080p at 60 fps.") && advice.en.contains("HDR"), "the advice of the HD60 X: " + advice.en);
    check(!advice.above_60 && !advice.above_1080p && !advice.worth_a_look() && advice.shown_lines.size() >= 3,
        "the HD60 X at 1080p60 (NV12): nothing to look at (no amber), its note in lines of its own");
    const std::vector<CaptureMode> hdr_first{
        {1920, 1080, 60, VideoFormat::P010},
        {1920, 1080, 30, VideoFormat::NV12},
    };
    advice = capture_advice("Game Capture HD60 X", hdr_first);
    check(advice.chosen.format == VideoFormat::P010 && advice.worth_a_look() && advice.en.contains("HDR (P010)"),
        "HDR as the fastest format is worth a look: " + advice.en);
    advice = capture_advice("Game Capture HD60 X", hd60x_120);
    check(advice.above_60 && !advice.above_1080p && advice.en.contains("At most 60 fps"), "120 fps: the setting is named: " + advice.en);
    advice = capture_advice("Some Card", four_k);
    check(advice.above_1080p && advice.en.contains("1080p under the video"), "4K: 1080p is enough: " + advice.en);
    advice = capture_advice("USB Video", usb2);
    check(advice.slow && advice.en.contains("USB 3 port"), "a slow card is worth a look: " + advice.en);
    advice = capture_advice("Some Card", four_k);
    check(advice.card == nullptr && !advice.slow && advice.en.contains("not one of the cards"), "an unknown card: " + advice.en);
    advice = capture_advice("Integrated Webcam", usb2);
    check(advice.not_a_card && !advice.slow, "a camera is not slow, it is not a card");
    check(QString::fromStdString(capture_log_line("USB3 Video", hd60x)).startsWith("Capture card: USB3 Video: USB 3 HDMI dongle"),
        "the line of the log");

    //  The card of the setup page (and of a program that has none chosen).
    const QStringList inputs{"Integrated Webcam", "OBS Virtual Camera", "USB Video", "Game Capture HD60 X"};
    check(setup_card_index(inputs, "Game Capture HD60 X") == 3, "the card chosen on the setup page");
    check(setup_card_index(inputs, "") == 2, "none chosen: the first capture card, not the webcam or OBS");
    check(setup_card_index(inputs, "Elgato HD60 S") == 2, "the chosen card is not there: the first capture card");
    check(setup_card_index({"Integrated Webcam", "Some Card"}, "") == 0, "no card known by name: the first input");
    check(setup_card_index({}, "USB Video") == -1, "no video input at all");
    {
        //  Two consoles at once: two cards of the same kind, the same name.
        const QStringList two{"Integrated Webcam", "USB3 Video", "USB3 Video"};
        const QList<QByteArray> ids{"cam", "usb#a", "usb#b"};
        check(setup_card_index(two, "USB3 Video", ids, "usb#b") == 2, "two cards with the same name: the one with the chosen id");
        check(setup_card_index(two, "USB3 Video", ids, "usb#a") == 1, "two cards with the same name: the other one too");
        check(setup_card_index(two, "USB3 Video", ids, "gone") == 1, "the chosen id is not there: by name");
        check(setup_card_index(two, "USB3 Video", ids, QByteArray()) == 1, "no id kept (an older choice): by name");
        check(free_card_index(two, {false, true, false}) == 2, "the setup offers the card that no other installation has open");
        check(free_card_index(two, {false, false, false}) == 1, "all cards free: the first capture card");
        check(free_card_index(two, {false, true, true}) == 1, "all cards in use: the first capture card, not the webcam");
        check(free_card_index({}, {}) == -1, "no card to offer");
    }
    {
        //  A saved card that got another id (another USB port).
        const QByteArray old_place = "\\\\?\\usb#vid_0fd9&pid_008a&mi_00#7&1a&0&0000#{e5323777}\\global";
        const QByteArray new_place = "\\\\?\\USB#VID_0FD9&PID_008A&MI_00#8&2b&0&0000#{e5323777}\\global";
        const QByteArray third_place = "\\\\?\\usb#vid_0fd9&pid_008a&mi_00#9&3c&0&0000#{e5323777}\\global";
        const QByteArray webcam = "\\\\?\\usb#vid_046d&pid_0825&mi_00#7&9f&0&0000#{e5323777}\\global";
        check(camera_kind(old_place) == "usb#vid_0fd9&pid_008a&mi_00", "the maker and the product in the id of a card");
        check(camera_kind("/dev/video0").isEmpty() && camera_kind("").isEmpty(), "an id that does not say which card it is");
        check(moved_card_index({webcam, new_place}, old_place, {}, {}) == 1, "the same card in another USB port");
        check(moved_card_index({webcam, old_place}, new_place, {}, {}) == 1, "and back again");
        check(moved_card_index({webcam, old_place, new_place}, old_place, {}, {}) == -1, "the saved card is there: nothing changes");
        check(moved_card_index({webcam}, old_place, {}, {}) == -1, "the card is unplugged: not the webcam");
        check(moved_card_index({new_place, third_place}, old_place, {}, {}) == -1, "two of the same kind: no guess");
        check(moved_card_index({new_place}, old_place, {old_place, webcam, ""}, {}) == 0, "one card for two installations, and a webcam");
        check(moved_card_index({new_place}, old_place, {new_place}, {}) == -1, "another installation chose the card that is there: no guess");
        check(moved_card_index({new_place}, old_place, {third_place}, {}) == -1, "another installation chose a card that is away too: no guess");
        check(moved_card_index({"/dev/video1"}, "/dev/video0", {}, {}) == -1, "Linux: a number says nothing, so no guess");
        //  What a program opens: the card that it saved, or where that card is now.
        const auto now = [&](
            const QList<QByteArray>& ids, const QByteArray& shown, const QByteArray& moved_to,
            const QList<QByteArray>& others, const QList<QByteArray>& two_seen
        ){
            return card_now(ids, old_place, shown, moved_to, others, two_seen);
        };
        const auto is = [](const CardNow& card, int index, bool doubt){
            return card.index == index && card.doubt == doubt;
        };
        const QList<QByteArray> kind{camera_kind(old_place)};
        check(is(now({webcam, old_place}, "", "", {}, {}), 1, false), "the saved card is there");
        check(is(now({webcam, new_place}, "", "", {}, {}), 1, false), "it is in another port");
        check(is(now({webcam, old_place}, new_place, new_place, {}, {}), 1, false), "back in the old port");
        check(is(now({webcam, old_place}, new_place, new_place, {old_place}, {}), 1, false), "the same, one card for two installations");
        check(is(now({third_place}, new_place, new_place, {old_place}, {}), 0, false), "on to a third port");
        check(is(now({webcam}, new_place, new_place, {}, {}), -1, false), "it is unplugged");
        check(is(now({old_place, new_place}, new_place, new_place, {}, kind), 1, false), "a second card in the old port: a running program stays with its card");
        check(is(now({old_place, new_place}, "", new_place, {}, kind), -1, true), "and a program that opens does not take that second card");
        check(is(now({old_place}, "", new_place, {}, kind), -1, true), "also not while the card that moved is unplugged");
        check(is(now({old_place, new_place}, "", new_place, {}, {}), -1, true), "also not when the two were not remembered");
        check(is(now({old_place, new_place}, "", "", {}, kind), 0, false), "two cards, and nothing moved: the saved one");
        check(is(now({new_place}, "", "", {new_place}, {}), -1, false), "the saved card is away, and the one that is there is of another installation");
        //  Two that were connected together are two cards for good. (One of
        //  them drops out while its program runs: not the other console.)
        const QList<QByteArray> two = kinds_with_two({webcam, old_place, third_place});
        check(two == QList<QByteArray>{camera_kind(old_place)}, "two cards of one kind are connected");
        check(kinds_with_two({webcam, old_place, old_place, "/dev/video0", "/dev/video1", ""}).isEmpty(), "no two cards of one kind");
        check(moved_card_index({webcam, third_place}, old_place, {}, two) == -1, "there were two once: no guess");
    }
    {
        //  The card of this installation is unplugged, and that of the second console stays.
        const QString hd = "Game Capture HD60 X";
        const QString dongle = "USB3 Video";
        const QByteArray hd_id = "\\\\?\\usb#vid_0fd9&pid_008a&mi_00#7&1a&0&0000#{e5323777}\\global";
        const QByteArray hd_moved = "\\\\?\\usb#vid_0fd9&pid_008a&mi_00#8&2b&0&0000#{e5323777}\\global";
        const QByteArray dongle_id = "\\\\?\\usb#vid_345f&pid_2130&mi_00#7&4c&0&0000#{e5323777}\\global";
        const QByteArray dongle_two = "\\\\?\\usb#vid_345f&pid_2130&mi_00#9&5d&0&0000#{e5323777}\\global";
        const QByteArray other_maker = "\\\\?\\usb#vid_534d&pid_2109&mi_00#6&7f&0&0000#{e5323777}\\global";
        const QList<QByteArray> others{dongle_id};
        //  As the programs find it (card_now()); no other one in its place.
        const auto now = [&](const QList<QByteArray>& ids, const QByteArray& wanted){
            return card_now(ids, wanted, QByteArray(), QByteArray(), others, {}).index;
        };
        check(now({hd_id, dongle_id}, hd_id) == 0, "the chosen card is there");
        check(now({dongle_id}, hd_id) == -1, "the chosen card is not connected: not the one of the other console");
        check(now({}, hd_id) == -1, "the chosen card is not connected, and no other");
        check(now({dongle_id, hd_moved}, hd_id) == 1, "the chosen card is in another USB port");
        check(now({dongle_id}, dongle_two) == -1, "the one with its name is the card of another installation");
        //  By its name: a choice from before the ids were kept, and Linux,
        //  where the id is a number.
        const auto by_name = [&](
            const QStringList& names, const QString& wanted, const QList<QByteArray>& ids,
            const QByteArray& wanted_id, const QList<QByteArray>& two_seen
        ){
            return named_card_index(names, wanted, ids, wanted_id, others, two_seen);
        };
        check(by_name({dongle, hd}, hd, {dongle_id, hd_moved}, "", {}) == 1, "a choice from before the ids were kept");
        check(by_name({dongle}, hd, {dongle_id}, "", {}) == -1, "and that card is not connected");
        check(by_name({hd, dongle}, "", {hd_id, dongle_id}, "", {}) == -1, "none was chosen");
        check(by_name({dongle}, dongle, {dongle_id}, "", {}) == -1, "the only one with that name was chosen by another installation");
        check(by_name({dongle}, dongle, {dongle_two}, "", {camera_kind(dongle_two)}) == -1, "there were two of them once: it can be the other one");
        check(by_name({dongle, dongle}, dongle, {other_maker, dongle_two}, "", {}) == -1, "there are two with that name, and neither is certain");
        check(by_name({dongle, hd}, hd, {"/dev/video0", "/dev/video2"}, "/dev/video2", {}) == 1, "Linux: the number and the name");
        check(by_name({dongle, hd}, hd, {"/dev/video0", "/dev/video2"}, "/dev/video0", {}) == 1, "the numbers changed places: by its name");
        check(by_name({dongle}, hd, {"/dev/video0"}, "/dev/video0", {}) == -1, "another card has its number now");
        //  What the page shows meanwhile: no card of another installation.
        const QByteArray webcam = "\\\\?\\usb#vid_046d&pid_0825&mi_00#7&9f&0&0000#{e5323777}\\global";
        check(stand_in_index({dongle}, {dongle_id}, others) == -1, "only the card of the other console is there: no picture");
        check(stand_in_index({"Integrated Webcam", dongle, hd}, {webcam, dongle_id, hd_moved}, others) == 2, "a capture card that no other installation chose");
        check(stand_in_index({"Integrated Webcam", dongle, "Some Card"}, {webcam, dongle_id, hd_moved}, others) == 2, "or one that is not known by its name");
        check(stand_in_index({"Integrated Webcam", "OBS Virtual Camera"}, {webcam, "obs"}, {}) == -1, "but no webcam and no picture of a program");

        //  What the page shows after a card came or went.
        check(card_index_after_change(-1, {dongle}, {dongle_id}, hd, hd_id) == -1, "the chosen card, which was shown, went away");
        check(card_index_after_change(-1, {hd, dongle}, {hd_moved, dongle_id}, dongle, dongle_id) == 1, "not the chosen one that comes: the card that is shown stays");
        check(card_index_after_change(0, {hd, dongle}, {hd_id, dongle_id}, dongle, dongle_id) == 0, "the chosen card comes back: it is shown again by itself");
        check(card_index_after_change(-1, {dongle, dongle}, {dongle_id, dongle_two}, dongle, dongle_two) == 1, "of two with one name the one that was shown");
    }

    //  The sound of the card.
    const QStringList sounds{"Microphone (Realtek Audio)", "Digital Audio Interface (3- USB Digital Audio)", "Game Capture HD60 X Audio"};
    const QList<QByteArray> places{"{a}", "{b}", "{c}"};
    check(card_audio_index("USB Video", "{b}", sounds, places) == 1, "the sound of the same USB device, whatever its name");
    check(card_audio_index("Game Capture HD60 X", "", sounds, {}) == 2, "no device known: the name that shares a word");
    check(card_audio_index("USB Video", "", sounds, {}) == -1, "only words like USB and Video in common: none");
    check(card_audio_index("USB Video", "{z}", sounds, places) == -1, "another device and no word: none");
    return failures;
}



//  Each bar is sampled in its middle, over the upper half.
bool looks_like_color_bars(const QImage& image){
    if (image.isNull() || image.width() < 64 || image.height() < 32){
        return false;
    }
    //  Per channel: 1 = high, 0 = low; -1 = a channel in between or a bar that is not one colour.
    const auto pattern = [&](double x0, double x1) -> int{
        int found = -2;
        for (double fy : {0.15, 0.30, 0.45}){
            for (double fx : {0.25, 0.50, 0.75}){
                const int x = std::clamp((int)(image.width() * (x0 + (x1 - x0) * fx)), 0, image.width() - 1);
                const int y = std::clamp((int)(image.height() * fy), 0, image.height() - 1);
                const QRgb rgb = image.pixel(x, y);
                int bits = 0;
                for (int channel : {qRed(rgb), qGreen(rgb), qBlue(rgb)}){
                    bits <<= 1;
                    if (channel >= 150){
                        bits |= 1;
                    }else if (channel > 90){
                        return -1;
                    }
                }
                if (found == -2){
                    found = bits;
                }else if (found != bits){
                    return -1;
                }
            }
        }
        return found;
    };
    //  RGB as bits: white 7, yellow 6, cyan 3, green 2, magenta 5, red 4, blue 1, black 0.
    const auto matches = [&](const std::vector<int>& bars){
        const int n = (int)bars.size();
        int same = 0;
        for (int i = 0; i < n; i++){
            if (pattern((double)i / n, (double)(i + 1) / n) == bars[i]){
                same++;
            }
        }
        return same >= n - 1;
    };
    return matches({7, 6, 3, 2, 5, 4, 1, 0}) || matches({7, 6, 3, 2, 5, 4, 1});
}


}
}
