/*  AIPlaysAll x264 through the system's ffmpeg (Linux)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cstring>
#include "AIPlaysAll_X264Process.h"

#if defined(__linux__)
#include <QProcess>
#include <QStandardPaths>
#include <QStringList>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


#if defined(__linux__)

namespace{

struct Found{
    QString program;    //  empty: none
    QString text;
};

Found find_ffmpeg(){
    Found found;
    const QString program = QStandardPaths::findExecutable("ffmpeg");
    if (program.isEmpty()){
        found.text = "the program ffmpeg is not installed (the package ffmpeg)";
        return found;
    }
    QProcess process;
    process.start(program, {"-hide_banner", "-encoders"});
    if (!process.waitForFinished(10000)){
        process.kill();
        process.waitForFinished(2000);
        found.text = program + " did not answer";
        return found;
    }
    const QString encoders = QString::fromUtf8(process.readAllStandardOutput());
    if (!encoders.contains(" libx264 ")){
        found.text = program + " has no libx264";
        return found;
    }
    found.program = program;
    found.text = program;
    return found;
}

const Found& ffmpeg_program(){
    static const Found found = find_ffmpeg();
    return found;
}

//  The NAL type of the unit that starts at "start" (after its start code).
inline int nal_type(const std::vector<uint8_t>& data, size_t start){
    return start < data.size() ? (data[start] & 0x1f) : -1;
}

}


struct X264Process::Data{
    QProcess process;
    int width = 0;
    int height = 0;
    std::vector<uint8_t> picture;   //  one NV12 picture without padding
    std::vector<uint8_t> pending;   //  what came back and is not a whole access unit yet
};


bool x264_process_available(QString& text){
    const Found& found = ffmpeg_program();
    text = found.text;
    return !found.program.isEmpty();
}

X264Process::~X264Process(){
    if (m_data && m_data->process.state() != QProcess::NotRunning){
        m_data->process.kill();
        m_data->process.waitForFinished(2000);
    }
}

std::unique_ptr<X264Process> X264Process::open(
    int width, int height, int fps, int kbps, int key_interval, QString& error
){
    const Found& found = ffmpeg_program();
    if (found.program.isEmpty()){
        error = found.text + ".";
        return nullptr;
    }
    std::unique_ptr<X264Process> encoder(new X264Process());
    encoder->m_data = std::make_unique<Data>();
    Data& data = *encoder->m_data;
    data.width = width;
    data.height = height;
    data.picture.resize((size_t)width * (size_t)height * 3 / 2);
    const QString rate = QString::number(kbps) + "k";
    const QStringList arguments{
        "-hide_banner", "-loglevel", "error", "-nostdin",
        "-f", "rawvideo", "-pix_fmt", "nv12",
        "-s", QString("%1x%2").arg(width).arg(height),
        "-r", QString::number(fps),
        "-i", "pipe:0",
        "-c:v", "libx264", "-preset", "veryfast", "-tune", "zerolatency",
        "-b:v", rate, "-maxrate", rate, "-bufsize", QString::number(kbps * 2) + "k",
        "-g", QString::number(key_interval), "-bf", "0",
        //  An access unit delimiter before each picture (how they are told
        //  apart here), SPS and PPS before each key frame.
        "-x264-params", "nal-hrd=cbr:aud=1:repeat-headers=1",
        "-color_range", "tv", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
        "-f", "h264", "pipe:1",
    };
    data.process.setProcessChannelMode(QProcess::SeparateChannels);
    data.process.start(found.program, arguments);
    if (!data.process.waitForStarted(10000)){
        error = found.program + " could not be started: " + data.process.errorString();
        return nullptr;
    }
    return encoder;
}

namespace{

//  Takes the whole access units out of "pending" (each starts with an AUD).
//  "all": the last one too (the end of the stream).
void take_units(std::vector<uint8_t>& pending, std::vector<X264Process::Unit>& out, bool all){
    //  The starts of the access units: 00 00 00 01 09 / 00 00 01 09.
    std::vector<size_t> starts;
    for (size_t c = 0; c + 3 < pending.size(); c++){
        if (pending[c] == 0 && pending[c + 1] == 0 && pending[c + 2] == 1 && (pending[c + 3] & 0x1f) == 9){
            starts.push_back(c > 0 && pending[c - 1] == 0 ? c - 1 : c);
            c += 3;
        }
    }
    if (starts.empty()){
        return;
    }
    if (all){
        starts.push_back(pending.size());
    }
    for (size_t c = 0; c + 1 < starts.size(); c++){
        X264Process::Unit unit;
        unit.data.assign(pending.begin() + (std::ptrdiff_t)starts[c], pending.begin() + (std::ptrdiff_t)starts[c + 1]);
        //  A key frame: it has an IDR slice (type 5).
        for (size_t i = 0; i + 3 < unit.data.size(); i++){
            if (unit.data[i] == 0 && unit.data[i + 1] == 0 && unit.data[i + 2] == 1){
                if (nal_type(unit.data, i + 3) == 5){
                    unit.key = true;
                    break;
                }
                i += 2;
            }
        }
        out.push_back(std::move(unit));
    }
    //  (All: the last start is the end, so everything goes.)
    pending.erase(pending.begin(), pending.begin() + (std::ptrdiff_t)starts.back());
}

}

bool X264Process::encode(
    const uint8_t* y, int y_stride, const uint8_t* uv, int uv_stride,
    std::vector<Unit>& out, QString& error
){
    Data& data = *m_data;
    out.clear();
    if (data.process.state() != QProcess::Running){
        error = "ffmpeg (x264) has stopped: " + QString::fromUtf8(data.process.readAllStandardError()).trimmed();
        return false;
    }
    //  The picture without the padding of its rows.
    uint8_t* to = data.picture.data();
    for (int r = 0; r < data.height; r++){
        std::memcpy(to, y + (ptrdiff_t)r * y_stride, (size_t)data.width);
        to += data.width;
    }
    for (int r = 0; r < data.height / 2; r++){
        std::memcpy(to, uv + (ptrdiff_t)r * uv_stride, (size_t)data.width);
        to += data.width;
    }
    data.process.write(reinterpret_cast<const char*>(data.picture.data()), (qint64)data.picture.size());
    //  Written while what comes back is read (else both pipes can fill up).
    int waited = 0;
    while (data.process.bytesToWrite() > 0){
        data.process.waitForBytesWritten(20);
        const QByteArray back = data.process.readAllStandardOutput();
        data.pending.insert(data.pending.end(), back.begin(), back.end());
        if (data.process.state() != QProcess::Running || ++waited > 250){
            error = "ffmpeg (x264) does not take the pictures: " + QString::fromUtf8(data.process.readAllStandardError()).trimmed();
            return false;
        }
    }
    data.process.waitForReadyRead(0);
    const QByteArray back = data.process.readAllStandardOutput();
    data.pending.insert(data.pending.end(), back.begin(), back.end());
    take_units(data.pending, out, false);
    return true;
}

bool X264Process::finish(std::vector<Unit>& out, QString& error){
    Data& data = *m_data;
    out.clear();
    data.process.closeWriteChannel();
    if (!data.process.waitForFinished(10000)){
        data.process.kill();
        data.process.waitForFinished(2000);
        error = "ffmpeg (x264) did not end.";
        return false;
    }
    const QByteArray back = data.process.readAllStandardOutput();
    data.pending.insert(data.pending.end(), back.begin(), back.end());
    take_units(data.pending, out, true);
    return true;
}

#else

struct X264Process::Data{};

bool x264_process_available(QString& text){
    text = "x264 through ffmpeg is only used on Linux.";
    return false;
}
X264Process::~X264Process() = default;
std::unique_ptr<X264Process> X264Process::open(int, int, int, int, int, QString& error){
    error = "x264 through ffmpeg is only used on Linux.";
    return nullptr;
}
bool X264Process::encode(const uint8_t*, int, const uint8_t*, int, std::vector<Unit>& out, QString& error){
    out.clear();
    error = "x264 through ffmpeg is only used on Linux.";
    return false;
}
bool X264Process::finish(std::vector<Unit>& out, QString&){
    out.clear();
    return true;
}

#endif


}
}
