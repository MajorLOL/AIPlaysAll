/*  AIPlaysAll FFmpeg: the FFmpeg libraries that Qt Multimedia brings along
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLibraryInfo>
#include "AIPlaysAll_FFmpeg.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

void set_library(QLibrary& library, const char* name, int major){
#if defined(_WIN32)
    //  As Qt brings them: "avcodec-61.dll" next to the program.
    library.setFileName(QString("%1-%2").arg(name).arg(major));
#else
    //  Linux and macOS: the copies that came with Qt first, wherever the
    //  package put them (macOS: the app's Frameworks; the AppImage: usr/lib
    //  next to the program's bin; else Qt's own lib folder), then what the
    //  system finds. A plain name only searches the system's folders, where
    //  another major version of FFmpeg may be (Ubuntu 24.04 has 6.1).
#if defined(__APPLE__)
    const QString file = QString("lib%1.%2.dylib").arg(name).arg(major);
#else
    const QString file = QString("lib%1.so.%2").arg(name).arg(major);
#endif
    const QString app = QCoreApplication::applicationDirPath();
    for (const QString& folder : {
        app + "/../Frameworks",
        app + "/../lib",
        app,
        QLibraryInfo::path(QLibraryInfo::LibrariesPath),
    }){
        if (QFileInfo::exists(folder + "/" + file)){
            library.setFileName(QDir::cleanPath(folder + "/" + file));
            return;
        }
    }
    library.setFileNameAndVersion(name, major);
#endif
}

FFmpegLibrary* load_ffmpeg(){
    FFmpegLibrary* ff = new FFmpegLibrary();
    set_library(ff->avutil, "avutil", LIBAVUTIL_VERSION_MAJOR);
    set_library(ff->avcodec, "avcodec", LIBAVCODEC_VERSION_MAJOR);
    set_library(ff->avformat, "avformat", LIBAVFORMAT_VERSION_MAJOR);
    set_library(ff->swscale, "swscale", LIBSWSCALE_VERSION_MAJOR);
    set_library(ff->swresample, "swresample", LIBSWRESAMPLE_VERSION_MAJOR);
    for (QLibrary* library : {&ff->avutil, &ff->avcodec, &ff->avformat, &ff->swscale, &ff->swresample}){
        if (!library->load()){
            ff->error = "the library " + library->fileName() + " of FFmpeg is missing (it comes with Qt Multimedia): " + library->errorString();
            return ff;
        }
    }
#define AIPA_FFMPEG_RESOLVE(library, name)                                              \
    ff->name = reinterpret_cast<decltype(&::name)>(ff->library.resolve(#name));         \
    if (ff->name == nullptr){                                                           \
        ff->error = QString("FFmpeg has no %1 in %2.").arg(#name).arg(ff->library.fileName());  \
        return ff;                                                                      \
    }
    AIPA_FFMPEG_FUNCTIONS(AIPA_FFMPEG_RESOLVE)
#undef AIPA_FFMPEG_RESOLVE

    //  The headers are of FFmpeg 7.1: the libraries must be of the same
    //  major versions, or the structures do not match.
    const unsigned codec = ff->avcodec_version();
    const unsigned format = ff->avformat_version();
    const unsigned util = ff->avutil_version();
    ff->version = QString("avcodec %1.%2.%3, avformat %4.%5.%6, avutil %7.%8.%9")
        .arg(codec >> 16).arg((codec >> 8) & 0xff).arg(codec & 0xff)
        .arg(format >> 16).arg((format >> 8) & 0xff).arg(format & 0xff)
        .arg(util >> 16).arg((util >> 8) & 0xff).arg(util & 0xff);
    if ((int)(codec >> 16) != LIBAVCODEC_VERSION_MAJOR || (int)(format >> 16) != LIBAVFORMAT_VERSION_MAJOR || (int)(util >> 16) != LIBAVUTIL_VERSION_MAJOR){
        ff->error = "FFmpeg is of another version (" + ff->version + ") than this program was built for (FFmpeg 7.1).";
        return ff;
    }
    ff->avformat_network_init();
    ff->ok = true;
    return ff;
}


}

const FFmpegLibrary& ffmpeg_library(){
    static FFmpegLibrary* ff = load_ffmpeg();
    return *ff;
}

QString ffmpeg_error_text(int code){
    char text[256] = {};
    ffmpeg_library().av_strerror(code, text, sizeof(text));
    return QString::fromUtf8(text);
}


}
}
