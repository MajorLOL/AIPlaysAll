/*  AIPlaysAll Nintendo 3DS: the picture from HzMod and ChirunoMod
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>
#include <QBuffer>
#include <QColor>
#include <QHostAddress>
#include <QPainter>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTransform>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "AIPlaysAll_3DS.h"
#include "AIPlaysAll_3DSHzMod.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{


namespace{

//  The types of a message. From HzMod:
constexpr uint8_t HZ_MODE = 0x02;
constexpr uint8_t HZ_TGA = 0x03;
constexpr uint8_t HZ_JPEG = 0x04;
//  To it:
constexpr uint8_t HZ_CONFIG = 0x7e;
//  ChirunoMod, both ways.
constexpr uint8_t CHIRUNO_IMAGE = 0x01;
constexpr uint8_t CHIRUNO_START = 0x02;
constexpr uint8_t CHIRUNO_GOODBYE = 0x03;
constexpr uint8_t CHIRUNO_SETTING = 0x04;

//  More than both screens without any compression.
constexpr uint32_t LARGEST_PACKET = 1 << 20;

uint8_t byte_at(const QByteArray& data, qsizetype at){
    return (uint8_t)data[at];
}
uint32_t u16_at(const QByteArray& data, qsizetype at){
    return byte_at(data, at) | ((uint32_t)byte_at(data, at + 1) << 8);
}

QByteArray chiruno_packet(uint8_t type, uint8_t what, const QByteArray& data){
    QByteArray packet(8, '\0');
    packet[0] = (char)type;
    packet[1] = (char)what;
    packet[4] = (char)data.size();
    return packet + data;
}
QByteArray chiruno_setting(uint8_t what, int value){
    return chiruno_packet(CHIRUNO_SETTING, what, QByteArray(1, (char)value));
}
QByteArray hzmod_setting(uint8_t what, int value){
    QByteArray packet(9, '\0');
    packet[0] = (char)HZ_CONFIG;
    packet[1] = 5;
    packet[4] = (char)what;
    packet[8] = (char)value;
    return packet;
}

int bytes_per_pixel(int format){
    return format == 0 ? 4 : format == 1 ? 3 : 2;
}
QRgb color_of(const uint8_t* pixel, int format){
    const auto wide = [](uint32_t value, int bits){
        return (int)(value * 255 / ((1u << bits) - 1));
    };
    if (format == 0){
        return qRgb(pixel[3], pixel[2], pixel[1]);
    }
    if (format == 1){
        return qRgb(pixel[2], pixel[1], pixel[0]);
    }
    const uint32_t value = pixel[0] | ((uint32_t)pixel[1] << 8);
    switch (format){
    case 2:
        return qRgb(wide(value >> 11, 5), wide((value >> 5) & 0x3f, 6), wide(value & 0x1f, 5));
    case 3:
        return qRgb(wide(value >> 11, 5), wide((value >> 6) & 0x1f, 5), wide((value >> 1) & 0x1f, 5));
    default:
        return qRgb(wide(value >> 12, 4), wide((value >> 8) & 0xf, 4), wide((value >> 4) & 0xf, 4));
    }
}

}


QByteArray hz_start(HzKind kind, int quality){
    const int percent = std::clamp(quality, 1, 100);
    if (kind == HzKind::HZMOD){
        //  (1: the top screen. What the newer builds do with another number is
        //  not known, and none of them has the lower screen.)
        return hzmod_setting(3, percent) + hzmod_setting(0, 1);
    }
    return
        chiruno_setting(1, percent) +
        chiruno_setting(4, 0) +     //  JPEG
        chiruno_setting(5, 0) +     //  every line
        chiruno_setting(3, 3) +     //  both screens
        chiruno_packet(CHIRUNO_START, 0, QByteArray());
}
QByteArray hz_goodbye(HzKind kind){
    return kind == HzKind::HZMOD ? QByteArray() : chiruno_packet(CHIRUNO_GOODBYE, 0, QByteArray());
}


HzRead take_hz_packet(HzKind kind, QByteArray& buffer, HzPacket& packet){
    const bool hzmod = kind == HzKind::HZMOD;
    const qsizetype header = hzmod ? 4 : 8;
    if (buffer.size() < header){
        return HzRead::MORE;
    }
    const uint32_t size = hzmod
        ? u16_at(buffer, 1) | ((uint32_t)byte_at(buffer, 3) << 16)
        : u16_at(buffer, 4) | (u16_at(buffer, 6) << 16);
    if (size > LARGEST_PACKET){
        return HzRead::NONSENSE;
    }
    if (buffer.size() < header + (qsizetype)size){
        return HzRead::MORE;
    }
    packet.type = byte_at(buffer, 0);
    packet.flags = hzmod ? (uint8_t)0 : byte_at(buffer, 1);
    packet.strip = hzmod ? (uint8_t)0 : byte_at(buffer, 2);
    packet.data = buffer.mid(header, (qsizetype)size);
    buffer.remove(0, header + (qsizetype)size);
    return HzRead::PACKET;
}


QImage hz_tga(const QByteArray& data, int format){
    constexpr qsizetype HEADER = 18;
    constexpr uint8_t RUN_LENGTH_BGR = 10;
    if (data.size() < HEADER || format < 0 || format > 4 || byte_at(data, 1) != 0 || byte_at(data, 2) != RUN_LENGTH_BGR){
        return QImage();
    }
    const int width = (int)u16_at(data, 12);
    const int height = (int)u16_at(data, 14);
    if (width < 1 || width > 256 || height < 1 || height > TOP_WIDTH){
        return QImage();
    }
    const int bytes = bytes_per_pixel(format);
    QImage picture(width, height, QImage::Format_RGB32);
    qsizetype at = HEADER + byte_at(data, 0);
    int done = 0;
    const auto put = [&](const uint8_t* pixel){
        if (done < width * height){
            reinterpret_cast<QRgb*>(picture.scanLine(done / width))[done % width] = color_of(pixel, format);
            done++;
        }
    };
    const uint8_t* const raw = reinterpret_cast<const uint8_t*>(data.constData());
    while (done < width * height){
        if (at >= data.size()){
            return QImage();
        }
        const int count = (raw[at] & 0x7f) + 1;
        const bool same = (raw[at] & 0x80) != 0;
        at++;
        if (at + (qsizetype)bytes * (same ? 1 : count) > data.size()){
            return QImage();
        }
        for (int c = 0; c < count; c++){
            put(raw + at);
            if (!same){
                at += bytes;
            }
        }
        if (same){
            at += bytes;
        }
    }
    return picture;
}


//  The picture in a message: of which screen, and from which column on.
bool HzScreens::strip_of(const HzPacket& packet, bool& top, int& column, QImage& strip){
    if (m_kind == HzKind::CHIRUNOMOD){
        constexpr uint8_t TGA = 0x08;
        constexpr uint8_t LOWER = 0x10;
        constexpr uint8_t HALF = 0x20;      //  every other line: not asked for
        constexpr uint8_t IN_STRIPS = 0x08;
        if (packet.type != CHIRUNO_IMAGE || (packet.flags & HALF)){
            return false;
        }
        top = !(packet.flags & LOWER);
        column = (packet.strip & IN_STRIPS) ? (packet.strip & 7) * (top ? TOP_WIDTH : BOTTOM_WIDTH) / 8 : 0;
        strip = (packet.flags & TGA)
            ? hz_tga(packet.data, packet.flags & 7)
            : QImage::fromData(packet.data, "JPEG").rgbSwapped();
        return true;
    }

    if (packet.type == HZ_MODE && packet.data.size() >= 16){
        m_formats[1] = packet.data[0] & 7;
        m_formats[0] = packet.data[8] & 7;
        return false;
    }
    const auto place = [&](uint32_t offset){
        //  The lower screen begins at 400.
        top = offset < (uint32_t)TOP_WIDTH;
        column = (int)offset - (top ? 0 : TOP_WIDTH);
    };
    if (packet.type == HZ_JPEG && packet.data.size() > 8){
        place(u16_at(packet.data, 0));
        strip = QImage::fromData(packet.data.mid(8), "JPEG").rgbSwapped();
        return true;
    }
    if (packet.type == HZ_TGA && packet.data.size() > 18){
        place(u16_at(packet.data, 10));
        strip = hz_tga(packet.data, m_formats[top ? 1 : 0]);
        return true;
    }
    return false;
}

bool HzScreens::add(const HzPacket& packet, int64_t now_ms, bool& top, QImage& picture, int64_t& since_ms){
    int column = 0;
    QImage strip;
    if (!strip_of(packet, top, column, strip)){
        return false;
    }
    Screen& screen = m_screens[top ? 1 : 0];
    const int width = top ? TOP_WIDTH : BOTTOM_WIDTH;
    if (column == 0){
        screen.picture = QImage(width, TOP_HEIGHT, QImage::Format_RGB32);
        screen.picture.fill(Qt::black);
        screen.next = 0;
        screen.since_ms = now_ms;
    }
    //  (Some games draw 256 lines, of which the screen shows the first 240.)
    if (strip.isNull() || strip.width() < TOP_HEIGHT || column != screen.next){
        //  A strip is missing: the picture is left out.
        screen.next = -1;
        return false;
    }
    const QImage upright = strip.copy(0, 0, TOP_HEIGHT, strip.height()).transformed(QTransform().rotate(-90));
    {
        QPainter painter(&screen.picture);
        painter.drawImage(column, 0, upright);
    }
    screen.next += strip.height();
    if (screen.next < width){
        return false;
    }
    screen.next = -1;
    picture = screen.picture;
    since_ms = screen.since_ms;
    return true;
}


//  ---- Tests

namespace{

const QRgb RED = qRgb(220, 30, 30);
const QRgb BLUE = qRgb(30, 30, 220);
const QRgb GREEN = qRgb(30, 200, 30);

//  A screen with its left half in red, its right half in blue, and a green corner
//  at the top right.
QImage made_up_screen(int width){
    QImage screen(width, TOP_HEIGHT, QImage::Format_RGB32);
    QPainter painter(&screen);
    painter.fillRect(0, 0, width / 2, TOP_HEIGHT, QColor(RED));
    painter.fillRect(width / 2, 0, width - width / 2, TOP_HEIGHT, QColor(BLUE));
    painter.fillRect(width - 40, 0, 40, 40, QColor(GREEN));
    painter.end();
    return screen;
}
bool alike(QRgb pixel, QRgb color){
    return
        std::abs(qRed(pixel) - qRed(color)) < 25 &&
        std::abs(qGreen(pixel) - qGreen(color)) < 25 &&
        std::abs(qBlue(pixel) - qBlue(color)) < 25;
}
bool is_made_up_screen(const QImage& picture, int width){
    return
        picture.size() == QSize(width, TOP_HEIGHT) &&
        alike(picture.pixel(4, 4), RED) && alike(picture.pixel(4, 235), RED) && alike(picture.pixel(width / 2 - 12, 120), RED) &&
        alike(picture.pixel(width / 2 + 12, 120), BLUE) && alike(picture.pixel(width - 5, 235), BLUE) &&
        alike(picture.pixel(width - 5, 5), GREEN);
}

//  As the 3DS sends it: "columns" from "column" on, on their side.
QImage sideways(const QImage& screen, int column, int columns){
    return screen.copy(column, 0, columns, TOP_HEIGHT).transformed(QTransform().rotate(90));
}
QByteArray jpeg_of(const QImage& picture){
    QByteArray data;
    QBuffer buffer(&data);
    (void)buffer.open(QIODevice::WriteOnly);
    (void)picture.rgbSwapped().save(&buffer, "JPEG", 90);
    return data;
}
//  In RGB565, each line as runs of the same pixel and the rest as they are.
QByteArray tga_of(const QImage& picture, int column){
    QByteArray data(18, '\0');
    const auto u16 = [&](int at, int value){
        data[at] = (char)(value & 0xff);
        data[at + 1] = (char)(value >> 8);
    };
    data[2] = 10;
    u16(10, column);
    u16(12, picture.width());
    u16(14, picture.height());
    data[16] = 17;
    const auto pixel = [&](int x, int y){
        const QRgb color = picture.pixel(x, y);
        const int value = ((qRed(color) >> 3) << 11) | ((qGreen(color) >> 2) << 5) | (qBlue(color) >> 3);
        QByteArray out(2, '\0');
        out[0] = (char)(value & 0xff);
        out[1] = (char)(value >> 8);
        return out;
    };
    for (int y = 0; y < picture.height(); y++){
        //  Ten as they are, then runs.
        data += (char)9;
        for (int x = 0; x < 10; x++){
            data += pixel(x, y);
        }
        for (int x = 10; x < picture.width();){
            int run = 1;
            while (run < 128 && x + run < picture.width() && picture.pixel(x + run, y) == picture.pixel(x, y)){
                run++;
            }
            data += (char)(0x80 | (run - 1));
            data += pixel(x, y);
            x += run;
        }
    }
    return data + QByteArray(26, '\0');
}

QByteArray hzmod_message(uint8_t type, const QByteArray& data){
    QByteArray out;
    out += (char)type;
    out += (char)(data.size() & 0xff);
    out += (char)((data.size() >> 8) & 0xff);
    out += (char)((data.size() >> 16) & 0xff);
    return out + data;
}
QByteArray hzmod_jpeg(const QImage& strip, int offset){
    QByteArray place(8, '\0');
    place[0] = (char)(offset & 0xff);
    place[1] = (char)(offset >> 8);
    return hzmod_message(HZ_JPEG, place + jpeg_of(strip));
}
QByteArray chiruno_image(const QImage& strip, bool top, int number){
    const QByteArray jpeg = jpeg_of(strip);
    QByteArray out(8, '\0');
    out[0] = 1;
    out[1] = (char)(top ? 1 : 0x11);
    out[2] = (char)(number < 0 ? 0 : 8 | number);
    out[4] = (char)(jpeg.size() & 0xff);
    out[5] = (char)((jpeg.size() >> 8) & 0xff);
    out[6] = (char)((jpeg.size() >> 16) & 0xff);
    return out + jpeg;
}

//  What the made-up program does with a connection, until that ends.
void serve(QTcpSocket& socket, HzKind kind, const std::atomic<bool>& stop){
    const bool hzmod = kind == HzKind::HZMOD;
    const QImage screens[2] = {made_up_screen(BOTTOM_WIDTH), made_up_screen(TOP_WIDTH)};
    QByteArray buffer;
    bool started = false;
    bool both = false;
    for (int count = 0; !stop && socket.state() == QAbstractSocket::ConnectedState;){
        if (socket.bytesAvailable() > 0 || socket.waitForReadyRead(started ? 1 : 50)){
            buffer += socket.readAll();
        }
        HzPacket packet;
        HzRead read = HzRead::PACKET;
        while ((read = take_hz_packet(kind, buffer, packet)) == HzRead::PACKET){
            if (hzmod && packet.type == HZ_CONFIG && packet.data.size() == 5){
                started |= packet.data[0] == 0 && packet.data[4] != 0;
            }else if (!hzmod && packet.type == CHIRUNO_SETTING && packet.data.size() == 1){
                both |= packet.flags == 3 && packet.data[0] == 3;
            }else if (!hzmod && packet.type == CHIRUNO_START){
                started = true;
            }else{
                return;
            }
        }
        if (read == HzRead::NONSENSE){
            return;
        }
        if (!started){
            continue;
        }
        //  A strip of the one screen, then a strip of the other.
        const bool top = !both || count % 2 == 0;
        const int number = (both ? count / 2 : count) % 8;
        const int columns = (top ? TOP_WIDTH : BOTTOM_WIDTH) / 8;
        const QImage strip = sideways(screens[top ? 1 : 0], columns * number, columns);
        (void)socket.write(hzmod ? hzmod_jpeg(strip, columns * number) : chiruno_image(strip, top, number));
        if (!socket.waitForBytesWritten(2000)){
            return;
        }
        count++;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

class Test_ThreeDSHzMod : public UnitTest{
public:
    Test_ThreeDSHzMod()
        : UnitTest("AIPlaysAll::ThreeDS - the pictures of HzMod and ChirunoMod")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        check(
            hz_start(HzKind::HZMOD, 75) == QByteArray::fromHex("7e050000030000004b" "7e0500000000000001"),
            "the start of HzMod: " + hz_start(HzKind::HZMOD, 75).toHex(' ').toStdString()
        );
        check(
            hz_start(HzKind::CHIRUNOMOD, 200) == QByteArray::fromHex(
                "040100000100000064" "040400000100000000" "040500000100000000" "040300000100000003" "0200000000000000"
            ),
            "the start of ChirunoMod: " + hz_start(HzKind::CHIRUNOMOD, 200).toHex(' ').toStdString()
        );
        check(
            hz_goodbye(HzKind::HZMOD).isEmpty() && hz_goodbye(HzKind::CHIRUNOMOD) == QByteArray::fromHex("0300000000000000"),
            "the goodbye"
        );

        const QImage top_screen = made_up_screen(TOP_WIDTH);
        const QImage lower_screen = made_up_screen(BOTTOM_WIDTH);

        //  What came out of a stream of bytes that came in small pieces.
        struct Seen{
            bool top;
            QImage picture;
            int64_t since_ms;
        };
        const auto read = [](HzKind kind, const QByteArray& stream){
            std::vector<Seen> seen;
            HzScreens screens(kind);
            QByteArray buffer;
            int64_t now_ms = 1000;
            for (qsizetype at = 0; at < stream.size(); at += 700){
                buffer += stream.mid(at, 700);
                HzPacket packet;
                while (take_hz_packet(kind, buffer, packet) == HzRead::PACKET){
                    Seen one{false, QImage(), 0};
                    if (screens.add(packet, now_ms, one.top, one.picture, one.since_ms)){
                        seen.push_back(one);
                    }
                    now_ms++;
                }
            }
            return seen;
        };

        //  An older 3DS with HzMod: the top screen, in eight strips.
        {
            QByteArray stream = hzmod_message(HZ_MODE, QByteArray(16, 1));
            //  (The program may begin in the middle of a picture.)
            stream += hzmod_jpeg(sideways(top_screen, 350, 50), 350);
            for (int c = 0; c < 8; c++){
                stream += hzmod_jpeg(sideways(top_screen, 50 * c, 50), 50 * c);
            }
            const std::vector<Seen> seen = read(HzKind::HZMOD, stream);
            check(seen.size() == 1, "one picture of eight strips: " + std::to_string(seen.size()));
            check(seen.size() == 1 && seen[0].top && is_made_up_screen(seen[0].picture, TOP_WIDTH), "the top screen, upright and in its own colours");
            check(seen.size() == 1 && seen[0].since_ms == 1002, "it is as old as its first strip");
        }
        //  A strip that got lost takes its picture with it, and not the next one.
        {
            QByteArray stream;
            for (int round = 0; round < 2; round++){
                for (int c = 0; c < 8; c++){
                    if (round == 1 || c != 3){
                        stream += hzmod_jpeg(sideways(top_screen, 50 * c, 50), 50 * c);
                    }
                }
            }
            const std::vector<Seen> seen = read(HzKind::HZMOD, stream);
            check(seen.size() == 1 && is_made_up_screen(seen[0].picture, TOP_WIDTH), "only the picture that is whole: " + std::to_string(seen.size()));
        }
        //  A game in 16 bits a pixel: TGA. And the lower screen, as the oldest
        //  builds had it, with 256 lines.
        {
            QByteArray mode(16, '\0');
            mode[0] = 2;
            mode[8] = 1;
            QByteArray stream = hzmod_message(HZ_MODE, mode);
            for (int c = 0; c < 8; c++){
                stream += hzmod_message(HZ_TGA, tga_of(sideways(top_screen, 50 * c, 50), 50 * c));
            }
            QImage wide(256, BOTTOM_WIDTH, QImage::Format_RGB32);
            wide.fill(Qt::white);
            {
                QPainter painter(&wide);
                painter.drawImage(0, 0, sideways(lower_screen, 0, BOTTOM_WIDTH));
            }
            stream += hzmod_jpeg(wide, 400);
            const std::vector<Seen> seen = read(HzKind::HZMOD, stream);
            check(seen.size() == 2, "TGA and the lower screen: " + std::to_string(seen.size()));
            check(seen.size() == 2 && seen[0].top && is_made_up_screen(seen[0].picture, TOP_WIDTH), "the top screen in RGB565");
            check(seen.size() == 2 && !seen[1].top && is_made_up_screen(seen[1].picture, BOTTOM_WIDTH), "the lower screen out of 256 lines");

            QByteArray cut = tga_of(sideways(top_screen, 0, 50), 0);
            check(!hz_tga(cut, 2).isNull() && hz_tga(cut.left(cut.size() / 2), 2).isNull(), "a TGA that is cut off");
            check(hz_tga(QByteArray(10, 'x'), 2).isNull() && hz_tga(QByteArray(100, 'x'), 2).isNull(), "something else than a TGA");
        }
        //  An older 3DS with ChirunoMod: a strip of the one screen, a strip of the
        //  other. Then a New 3DS, with whole pictures.
        {
            QByteArray stream;
            for (int c = 0; c < 8; c++){
                stream += chiruno_image(sideways(top_screen, 50 * c, 50), true, c);
                stream += chiruno_image(sideways(lower_screen, 40 * c, 40), false, c);
            }
            stream += chiruno_image(sideways(lower_screen, 0, BOTTOM_WIDTH), false, -1);
            stream += chiruno_image(sideways(top_screen, 0, TOP_WIDTH), true, -1);
            const std::vector<Seen> seen = read(HzKind::CHIRUNOMOD, stream);
            check(seen.size() == 4, "two pictures of each screen: " + std::to_string(seen.size()));
            check(
                seen.size() == 4 && seen[0].top && is_made_up_screen(seen[0].picture, TOP_WIDTH) &&
                !seen[1].top && is_made_up_screen(seen[1].picture, BOTTOM_WIDTH),
                "both screens out of strips"
            );
            check(
                seen.size() == 4 && !seen[2].top && is_made_up_screen(seen[2].picture, BOTTOM_WIDTH) &&
                seen[3].top && is_made_up_screen(seen[3].picture, TOP_WIDTH),
                "both screens whole"
            );
        }
        //  Bytes of something else.
        {
            QByteArray buffer(20, '\xff');
            HzPacket packet;
            check(take_hz_packet(HzKind::HZMOD, buffer, packet) == HzRead::NONSENSE, "HzMod: a message of 16 MB is none");
            check(take_hz_packet(HzKind::CHIRUNOMOD, buffer, packet) == HzRead::NONSENSE, "ChirunoMod: a message of 4 GB is none");
            QByteArray little(3, '\0');
            check(take_hz_packet(HzKind::HZMOD, little, packet) == HzRead::MORE && little.size() == 3, "half a header");
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}


MadeUpHzMod::MadeUpHzMod(HzKind kind)
    : m_kind(kind)
    , m_thread([this]{ run(); })
{
    while (!m_ready){
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}
MadeUpHzMod::~MadeUpHzMod(){
    m_stop = true;
    m_thread.join();
}
void MadeUpHzMod::run(){
    QTcpServer server;
    m_listening = server.listen(QHostAddress::LocalHost, (quint16)HZMOD_PORT);
    m_ready = true;
    while (!m_stop && m_listening){
        //  (On a busy computer two connections come in at once, and only the
        //  first wakes the wait: the other one is taken here.)
        if (!server.hasPendingConnections() && !server.waitForNewConnection(50)){
            continue;
        }
        QTcpSocket* const socket = server.nextPendingConnection();
        if (socket == nullptr){
            continue;
        }
        m_connections++;
        serve(*socket, m_kind, m_stop);
        socket->abort();
        delete socket;
    }
}


void add_tests_ThreeDSHzMod(UnitTestDatabase& database){
    database.add<Test_ThreeDSHzMod>();
}


}
}
}
