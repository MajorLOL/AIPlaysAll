/*  AIPlaysAll Card Stream
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include "AIPlaysAll_CardStream.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mferror.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <stdio.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
//  The names of Media Foundation's types. (Its functions are looked up when
//  they are needed: MediaFoundation, below.)
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* card_pixels_name(CardPixels pixels){
    switch (pixels){
    case CardPixels::OTHER: return "another format";
    case CardPixels::NV12:  return "NV12";
    case CardPixels::YUYV:  return "YUYV";
    case CardPixels::UYVY:  return "UYVY";
    case CardPixels::P010:  return "P010";
    }
    return "another format";
}

int pick_card_type(const std::vector<CardType>& types, CardPixels pixels, int width, int height, double fps){
    int best = -1;
    double best_rate = 0;
    double best_own = 0;
    for (size_t c = 0; c < types.size(); c++){
        const CardType& type = types[c];
        if (type.pixels != pixels || type.width != width || type.height != height){
            continue;
        }
        if (fps <= 0){
            return (int)c;
        }
        //  Qt names a type after the fastest it can be set to: that number is
        //  the one that was chosen.
        const double rate = std::abs((type.fastest > 0 ? type.fastest : type.fps) - fps);
        const double own = std::abs(type.fps - fps);
        if (best < 0 || rate < best_rate - 0.001 || (rate < best_rate + 0.001 && own < best_own - 0.001)){
            best = (int)c;
            best_rate = rate;
            best_own = own;
        }
    }
    return best;
}

CardLayout card_layout(CardPixels pixels, int width, int height){
    CardLayout layout;
    //  (Windows ends a line at a multiple of four bytes: no such line here.)
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384 || width % 4 != 0 || height % 2 != 0){
        return layout;
    }
    switch (pixels){
    case CardPixels::OTHER:
        return layout;
    case CardPixels::NV12:
    case CardPixels::P010:
        //  The brightness of each pixel, then the colors of each two by two.
        layout.planes = 2;
        layout.line[0] = layout.line[1] = pixels == CardPixels::NV12 ? width : width * 2;
        layout.size[0] = (size_t)layout.line[0] * (size_t)height;
        layout.size[1] = layout.size[0] / 2;
        layout.start[1] = layout.size[0];
        break;
    case CardPixels::YUYV:
    case CardPixels::UYVY:
        layout.planes = 1;
        layout.line[0] = width * 2;
        layout.size[0] = (size_t)layout.line[0] * (size_t)height;
        break;
    }
    layout.bytes = layout.size[0] + layout.size[1];
    return layout;
}


#ifdef _WIN32

namespace{

using Microsoft::WRL::ComPtr;

//  Media Foundation's functions, looked up when they are first needed: some
//  editions of Windows come without it (N, Server), and AIPlaysAll must start
//  there too.
struct MediaFoundation{
    decltype(&::MFStartup) startup = nullptr;
    decltype(&::MFShutdown) shutdown = nullptr;
    decltype(&::MFCreateAttributes) create_attributes = nullptr;
    decltype(&::MFCreateMediaType) create_type = nullptr;
    decltype(&::MFCreateDeviceSource) create_device = nullptr;
    decltype(&::MFCreateSourceReaderFromMediaSource) create_reader = nullptr;
    decltype(&::MFCreateSourceReaderFromURL) create_film_reader = nullptr;

    static const MediaFoundation& instance(){
        static const MediaFoundation functions;
        return functions;
    }
    bool ready() const{
        return startup && shutdown && create_attributes && create_type && create_device && create_reader && create_film_reader;
    }

private:
    MediaFoundation(){
        const HMODULE platform = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        const HMODULE devices = LoadLibraryExW(L"mf.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        const HMODULE readers = LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        find(startup, platform, "MFStartup");
        find(shutdown, platform, "MFShutdown");
        find(create_attributes, platform, "MFCreateAttributes");
        find(create_type, platform, "MFCreateMediaType");
        find(create_device, devices, "MFCreateDeviceSource");
        find(create_reader, readers, "MFCreateSourceReaderFromMediaSource");
        find(create_film_reader, readers, "MFCreateSourceReaderFromURL");
    }
    template <typename Function>
    static void find(Function& function, HMODULE library, const char* name){
        if (library != nullptr){
            function = reinterpret_cast<Function>(reinterpret_cast<void*>(GetProcAddress(library, name)));
        }
    }
};

//  COM and Media Foundation, for as long as a card is open.
class Session{
public:
    Session(){
        //  (A thread that already has COM another way keeps it: that will do.)
        m_com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
        const MediaFoundation& mf = MediaFoundation::instance();
        m_started = mf.ready() && SUCCEEDED(mf.startup(MF_VERSION, MFSTARTUP_FULL));
    }
    ~Session(){
        if (m_started){
            MediaFoundation::instance().shutdown();
        }
        if (m_com){
            CoUninitialize();
        }
    }
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    bool started() const{
        return m_started;
    }

private:
    bool m_com = false;
    bool m_started = false;
};

std::wstring to_wide(const std::string& text){
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), nullptr, 0);
    std::wstring wide((size_t)std::max(length, 0), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), wide.data(), length);
    return wide;
}

std::string error_text(HRESULT error){
    const char* known = "Windows gives an error";
    switch (error){
    case E_ACCESSDENIED:
        known = "Windows does not let programs use the camera (Settings, Privacy, Camera), or another program has the card";
        break;
    case MF_E_HW_MFT_FAILED_START_STREAMING:
        known = "the card is in use, or its USB port is too slow for this format";
        break;
    case MF_E_VIDEO_RECORDING_DEVICE_INVALIDATED:
        known = "the card went away";
        break;
    case MF_E_VIDEO_RECORDING_DEVICE_PREEMPTED:
        known = "another program took the card";
        break;
    }
    char code[24];
    snprintf(code, sizeof(code), " (0x%08lX)", (unsigned long)error);
    return std::string(known) + code;
}

CardPixels pixels_of(const GUID& subtype){
    if (subtype == MFVideoFormat_NV12){
        return CardPixels::NV12;
    }
    if (subtype == MFVideoFormat_YUY2){
        return CardPixels::YUYV;
    }
    if (subtype == MFVideoFormat_UYVY){
        return CardPixels::UYVY;
    }
    if (subtype == MFVideoFormat_P010){
        return CardPixels::P010;
    }
    return CardPixels::OTHER;
}

CardType describe(IMFMediaType* type){
    CardType out;
    GUID subtype = GUID_NULL;
    if (SUCCEEDED(type->GetGUID(MF_MT_SUBTYPE, &subtype))){
        out.pixels = pixels_of(subtype);
    }
    UINT32 width = 0;
    UINT32 height = 0;
    if (SUCCEEDED(MFGetAttributeSize(type, MF_MT_FRAME_SIZE, &width, &height))){
        out.width = (int)width;
        out.height = (int)height;
    }
    auto rate = [type](const GUID& key){
        UINT32 pictures = 0;
        UINT32 seconds = 0;
        if (FAILED(MFGetAttributeRatio(type, key, &pictures, &seconds)) || seconds == 0){
            return 0.0;
        }
        return (double)pictures / (double)seconds;
    };
    out.fps = rate(MF_MT_FRAME_RATE);
    out.slowest = rate(MF_MT_FRAME_RATE_RANGE_MIN);
    out.fastest = rate(MF_MT_FRAME_RATE_RANGE_MAX);
    return out;
}

std::string rate_text(double fps){
    char text[32];
    snprintf(text, sizeof(text), "%.4g", fps);
    return text;
}


class Stream final : public CardStream{
public:
    Stream(PictureFn on_picture, ErrorFn on_error)
        : m_on_picture(std::move(on_picture))
        , m_on_error(std::move(on_error))
    {}
    ~Stream() override{
        m_closing.store(true, std::memory_order_release);
        //  Windows gives back what was asked of it, and says when that is
        //  done. Not longer than this: a card that hangs may not keep the
        //  program.
        if (m_reader && SUCCEEDED(m_reader->Flush((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM))){
            m_callback->wait_flushed(std::chrono::seconds(3));
        }
        if (m_callback){
            m_callback->let_go();
        }
        m_reader.Reset();
        if (m_source){
            //  The card is free for the next one from here on.
            m_source->Shutdown();
        }
    }

    bool open_card(
        const std::string& device, CardPixels pixels, int width, int height, double fps,
        std::string& said
    ){
        const MediaFoundation& mf = MediaFoundation::instance();
        ComPtr<IMFAttributes> options;
        if (!make_options(options, said)){
            return false;
        }
        ComPtr<IMFAttributes> which;
        HRESULT hr = mf.create_attributes(which.GetAddressOf(), 2);
        if (SUCCEEDED(hr)){
            hr = which->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID);
        }
        if (SUCCEEDED(hr)){
            hr = which->SetString(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK, to_wide(device).c_str());
        }
        if (SUCCEEDED(hr)){
            hr = mf.create_device(which.Get(), m_source.GetAddressOf());
        }
        if (SUCCEEDED(hr)){
            hr = mf.create_reader(m_source.Get(), options.Get(), m_reader.GetAddressOf());
        }
        if (FAILED(hr)){
            said = error_text(hr);
            return false;
        }

        std::vector<CardType> types;
        for (DWORD c = 0; c < 10000; c++){
            ComPtr<IMFMediaType> type;
            if (FAILED(m_reader->GetNativeMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, c, type.GetAddressOf()))){
                break;
            }
            types.emplace_back(describe(type.Get()));
        }
        const int index = pick_card_type(types, pixels, width, height, fps);
        if (index < 0){
            said = "none of its " + std::to_string(types.size()) + " types is " + std::to_string(width) + " x " +
                std::to_string(height) + " in " + card_pixels_name(pixels);
            return false;
        }
        select_video();
        //  A type that goes from slow to fast stands at its own rate: asked
        //  for the chosen one first, and as it is when the card does not take
        //  that.
        const CardType& chosen = types[(size_t)index];
        const bool set_rate = fps > 0 && std::abs(chosen.fps - fps) > 0.5 &&
            chosen.slowest > 0 && chosen.slowest <= fps + 0.01 && chosen.fastest >= fps - 0.01;
        hr = E_FAIL;
        for (int with_rate = set_rate ? 1 : 0; with_rate >= 0 && FAILED(hr); with_rate--){
            ComPtr<IMFMediaType> type;
            hr = m_reader->GetNativeMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, (DWORD)index, type.GetAddressOf());
            if (SUCCEEDED(hr) && with_rate == 1){
                hr = MFSetAttributeRatio(type.Get(), MF_MT_FRAME_RATE, (UINT32)std::lround(fps * 1000), 1000);
            }
            if (SUCCEEDED(hr)){
                hr = m_reader->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, type.Get());
            }
        }
        if (FAILED(hr)){
            said = error_text(hr);
            return false;
        }
        CardType opened;
        if (!current_type(opened) || opened.pixels != pixels || opened.width != width || opened.height != height){
            said = "it opened as something else than was asked";
            return false;
        }
        m_must_stay = opened;
        said = std::to_string(width) + " x " + std::to_string(height) + ", " + card_pixels_name(pixels) + ", " +
            rate_text(opened.fps) + " frames a second (type " + std::to_string(index + 1) + " of " + std::to_string(types.size());
        for (const CardType& type : types){
            if (type.pixels == pixels && type.width == width && type.height == height){
                if (std::abs(type.fps - opened.fps) > 0.5){
                    said += "; the first of this size sends " + rate_text(type.fps);
                }
                break;
            }
        }
        said += ")";
        return start(said);
    }

    bool open_film(const std::string& path, CardType& size, std::string& said){
        const MediaFoundation& mf = MediaFoundation::instance();
        ComPtr<IMFAttributes> options;
        if (!make_options(options, said)){
            return false;
        }
        HRESULT hr = mf.create_film_reader(to_wide(path).c_str(), options.Get(), m_reader.GetAddressOf());
        ComPtr<IMFMediaType> type;
        if (SUCCEEDED(hr)){
            select_video();
            hr = mf.create_type(type.GetAddressOf());
        }
        if (SUCCEEDED(hr)){
            hr = type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        }
        if (SUCCEEDED(hr)){
            hr = type->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
        }
        if (SUCCEEDED(hr)){
            hr = m_reader->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, type.Get());
        }
        if (FAILED(hr) || !current_type(size)){
            said = error_text(hr);
            return false;
        }
        return start(said);
    }

private:
    //  What Windows calls. It lives as long as Windows holds it, so it can
    //  outlive the stream (let_go()).
    class Callback final : public IMFSourceReaderCallback{
    public:
        explicit Callback(Stream& stream)
            : m_stream(&stream)
        {}

        //  Waits for the picture that is being handed on; none after it.
        void let_go(){
            std::lock_guard<std::mutex> lg(m_lock);
            m_stream = nullptr;
        }
        void wait_flushed(std::chrono::milliseconds most){
            std::unique_lock<std::mutex> lg(m_flush_lock);
            m_flush_done.wait_for(lg, most, [this]{ return m_flushed; });
        }

        STDMETHODIMP OnReadSample(HRESULT status, DWORD, DWORD flags, LONGLONG time, IMFSample* sample) override{
            std::lock_guard<std::mutex> lg(m_lock);
            if (m_stream != nullptr){
                m_stream->on_sample(status, flags, time, sample);
            }
            return S_OK;
        }
        STDMETHODIMP OnFlush(DWORD) override{
            {
                std::lock_guard<std::mutex> lg(m_flush_lock);
                m_flushed = true;
            }
            m_flush_done.notify_all();
            return S_OK;
        }
        STDMETHODIMP OnEvent(DWORD, IMFMediaEvent*) override{
            return S_OK;
        }

        STDMETHODIMP QueryInterface(REFIID id, void** out) override{
            if (out == nullptr){
                return E_POINTER;
            }
            if (id == __uuidof(IUnknown) || id == __uuidof(IMFSourceReaderCallback)){
                *out = static_cast<IMFSourceReaderCallback*>(this);
                AddRef();
                return S_OK;
            }
            *out = nullptr;
            return E_NOINTERFACE;
        }
        STDMETHODIMP_(ULONG) AddRef() override{
            return ++m_holders;
        }
        STDMETHODIMP_(ULONG) Release() override{
            const ULONG left = --m_holders;
            if (left == 0){
                delete this;
            }
            return left;
        }

    private:
        std::atomic<ULONG> m_holders{1};
        std::mutex m_lock;
        Stream* m_stream;
        std::mutex m_flush_lock;
        std::condition_variable m_flush_done;
        bool m_flushed = false;
    };

    bool make_options(ComPtr<IMFAttributes>& options, std::string& said){
        if (!m_session.started()){
            said = "this Windows has no Media Foundation (the Media Feature Pack)";
            return false;
        }
        m_callback.Attach(new Callback(*this));
        HRESULT hr = MediaFoundation::instance().create_attributes(options.GetAddressOf(), 1);
        if (SUCCEEDED(hr)){
            hr = options->SetUnknown(MF_SOURCE_READER_ASYNC_CALLBACK, m_callback.Get());
        }
        if (FAILED(hr)){
            said = error_text(hr);
        }
        return SUCCEEDED(hr);
    }
    //  Only the video: the other streams of a card (sound, photos) stand still.
    void select_video(){
        m_reader->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
        m_reader->SetStreamSelection((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE);
    }
    bool current_type(CardType& out){
        ComPtr<IMFMediaType> type;
        if (FAILED(m_reader->GetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, type.GetAddressOf()))){
            return false;
        }
        out = describe(type.Get());
        return true;
    }
    //  Windows also says that the type changed when the pictures are the same:
    //  another rate (a program that has the same card), or at the first
    //  picture of a film.
    bool same_pictures(){
        if (m_must_stay.pixels == CardPixels::OTHER){
            return true;
        }
        CardType now;
        return current_type(now) && now.pixels == m_must_stay.pixels &&
            now.width == m_must_stay.width && now.height == m_must_stay.height;
    }
    HRESULT ask(){
        return m_reader->ReadSample((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, nullptr, nullptr, nullptr, nullptr);
    }
    bool start(std::string& said){
        const HRESULT hr = ask();
        if (FAILED(hr)){
            said = error_text(hr);
        }
        return SUCCEEDED(hr);
    }

    //  Below: on a thread of Windows, one call at a time (Callback::m_lock).
    void on_sample(HRESULT status, DWORD flags, LONGLONG time, IMFSample* sample){
        if (m_closing.load(std::memory_order_acquire)){
            return;
        }
        if (FAILED(status)){
            failed(error_text(status));
            return;
        }
        if ((flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) != 0 && !same_pictures()){
            //  Never read with the wrong size.
            failed("the card changed its format");
            return;
        }
        if (sample != nullptr){
            hand_on(time, sample);
        }
        if ((flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0){
            failed("the card stopped");
            return;
        }
        const HRESULT hr = ask();
        if (FAILED(hr)){
            failed(error_text(hr));
        }
    }
    void hand_on(LONGLONG time, IMFSample* sample){
        ComPtr<IMFMediaBuffer> buffer;
        if (FAILED(sample->ConvertToContiguousBuffer(buffer.GetAddressOf()))){
            return;
        }
        BYTE* data = nullptr;
        DWORD bytes = 0;
        if (FAILED(buffer->Lock(&data, nullptr, &bytes))){
            return;
        }
        Picture picture;
        picture.data = data;
        picture.bytes = bytes;
        //  (Windows counts in units of 100 ns.)
        picture.start = time / 10;
        LONGLONG duration = 0;
        if (SUCCEEDED(sample->GetSampleDuration(&duration))){
            picture.end = (time + duration) / 10;
        }
        try{
            m_on_picture(picture);
        }catch (...){
            //  (No memory for it: this picture is left out.)
        }
        buffer->Unlock();
    }
    void failed(const std::string& text){
        if (!m_closing.load(std::memory_order_acquire) && m_on_error){
            m_on_error(text);
        }
    }

private:
    Session m_session;      //  The first here: the last to go.
    PictureFn m_on_picture;
    ErrorFn m_on_error;
    std::atomic<bool> m_closing{false};
    CardType m_must_stay;   //  What the card was opened with; OTHER for a film.
    ComPtr<Callback> m_callback;
    ComPtr<IMFMediaSource> m_source;
    ComPtr<IMFSourceReader> m_reader;
};

}

std::unique_ptr<CardStream> CardStream::open(
    const std::string& device,
    CardPixels pixels, int width, int height, double fps,
    PictureFn on_picture, ErrorFn on_error,
    std::string& said
){
    std::unique_ptr<Stream> stream = std::make_unique<Stream>(std::move(on_picture), std::move(on_error));
    if (!stream->open_card(device, pixels, width, height, fps, said)){
        return nullptr;
    }
    return stream;
}
std::unique_ptr<CardStream> CardStream::open_film(
    const std::string& path,
    PictureFn on_picture, ErrorFn on_error,
    CardType& size, std::string& said
){
    std::unique_ptr<Stream> stream = std::make_unique<Stream>(std::move(on_picture), std::move(on_error));
    if (!stream->open_film(path, size, said)){
        return nullptr;
    }
    return stream;
}

#else

std::unique_ptr<CardStream> CardStream::open(
    const std::string&, CardPixels, int, int, double,
    PictureFn, ErrorFn, std::string& said
){
    said.clear();
    return nullptr;
}
std::unique_ptr<CardStream> CardStream::open_film(
    const std::string&, PictureFn, ErrorFn, CardType&, std::string& said
){
    said.clear();
    return nullptr;
}

#endif


}
}
