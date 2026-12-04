#!/bin/bash
# Renders the three tutorial films (Resources/tutorial-*.mp4) again from the
# setup screens as they are now, on Linux (tested on Ubuntu 24.04 with Qt 6.4):
#
#   apt-get install -y qt6-base-dev qt6-multimedia-dev qt6-svg-dev qt6-serialport-dev ffmpeg python3-numpy
#   SerialPrograms/Source/AIPlaysAll/Tools/make_films.sh [work folder]
#
# TutorialFilms.cpp includes AIPlaysAll_Setup.cpp. The rest of the program is
# not linked: the few functions the setup's screens call on the way are given
# here as small stand-ins (English text, no installations, no embedding), the
# others are left unresolved; they are not reached while a film is made.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$(cd "$HERE/../.." && pwd)"            # SerialPrograms/Source
ROOT="$(cd "$SRC/../.." && pwd)"
RES="$SRC/AIPlaysAll/Resources"
WORK="${1:-/tmp/aiplaysall-films}"
mkdir -p "$WORK"
Q=/usr/include/x86_64-linux-gnu/qt6
INC="-I$SRC -I$ROOT -I$ROOT/Common -I$ROOT/3rdParty -I$Q"
for d in "$Q"/Qt*; do INC="$INC -I$d"; done
CXX="g++ -std=c++20 -fPIC -O1 -w"
RCC=/usr/lib/qt6/libexec/rcc

cat > "$WORK/standins.cpp" <<'CPP'
#include <cstdio>
#include <string>
#include <QColor>
#include <QString>
#include <QWidget>
#include "Common/Cpp/Logging/AbstractLogger.h"
namespace PokemonAutomation{
namespace{
class StderrLogger : public Logger{
public:
    using Logger::log;
    void log(const std::string& msg, Color, LogLevel) override{ std::fprintf(stderr, "%s\n", msg.c_str()); }
};
}
Logger& global_logger_tagged(){ static StderrLogger logger; return logger; }
namespace AIPlaysAll{
QString tr_ui(const QString& english){ return english; }
QString tr_ui(const char* english){ return QString::fromUtf8(english); }
bool is_embedded(){ return false; }
void take_keyboard(QWidget*){}
void keyboard_on_click(QWidget*){}
bool is_test_run(){ return true; }
QString instance_setting_key(const QString& key){ return key; }
QString clean_instance_name(const QString& name){ return name; }
void mark_instance_window(QWidget*){}
QString current_language_code(){ return "en"; }
void preview_language(const QString&){}
QString setup_card_name(){ return QString(); }
bool is_net_console(const QString&){ return false; }
QString short_game_name(const QString& name){ return name; }
void game_label_colors(const QString&, QColor& first, QColor& second){ first = Qt::white; second = Qt::white; }
}
}
CPP

# The resources without the films themselves.
grep -v 'tutorial-' "$RES/aiplaysall.qrc" > "$RES/films-tmp.qrc"
(cd "$RES" && "$RCC" --name aiplaysall -o "$WORK/resources.cpp" films-tmp.qrc)
rm -f "$RES/films-tmp.qrc"

pids=()
$CXX $INC -c "$HERE/TutorialFilms.cpp" -o "$WORK/films.o" & pids+=($!)
for f in Firmware Logo Theme BoardReady Scrub OldSettings; do
    $CXX $INC -c "$SRC/AIPlaysAll/AIPlaysAll_$f.cpp" -o "$WORK/$f.o" & pids+=($!)
done
$CXX $INC -c "$WORK/standins.cpp" -o "$WORK/standins.o" & pids+=($!)
$CXX $INC -c "$WORK/resources.cpp" -o "$WORK/resources.o" & pids+=($!)
for p in "${pids[@]}"; do wait "$p"; done
g++ "$WORK"/*.o -o "$WORK/film" -Wl,--unresolved-symbols=ignore-all \
    $(pkg-config --libs Qt6Widgets Qt6Network Qt6SerialPort Qt6Multimedia Qt6MultimediaWidgets Qt6Svg)

for board in pico esp32 esp32s3; do
    "$WORK/film" "$board" "$WORK/$board-video.mp4" "$WORK/$board-events.txt"
    python3 "$HERE/tutorial_audio.py" "$WORK/$board-events.txt" "$WORK/$board-sound.wav"
    ffmpeg -y -loglevel error -i "$WORK/$board-video.mp4" -i "$WORK/$board-sound.wav" \
        -map 0:v -map 1:a -c:v copy -c:a aac -b:a 96k -movflags +faststart "$RES/tutorial-$board.mp4"
done
echo "Films written to $RES"
