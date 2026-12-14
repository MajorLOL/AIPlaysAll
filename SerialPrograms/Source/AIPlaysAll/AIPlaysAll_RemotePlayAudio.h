/*  AIPlaysAll Remote Play audio: the sound of the capture card for player 2
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Part 3 of player 2 over the internet (MajorLOL, 14 December 2026: "ja ik wil
 *  ook geluid"). The sound input of the capture card (the one the setup page
 *  picked, setup_card_audio_id()) is taken as it comes, cut into pieces of
 *  20 ms and sent on a data channel without order and without resending: a
 *  lost piece is a short gap, never a delay. Opus at 96 kbit/s when the FFmpeg
 *  that came with Qt has an Opus encoder, otherwise the samples themselves
 *  (16-bit, 1.5 Mbit/s). The browser plays each piece about 40 ms after it
 *  comes (WebCodecs' AudioDecoder for Opus), close to the picture, which also
 *  takes a few milliseconds.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_RemotePlayAudio_H
#define PokemonAutomation_AIPlaysAll_RemotePlayAudio_H

#include <stdint.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <QByteArray>
#include <QString>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace RemotePlay{


constexpr int SOUND_RATE = 48000;
constexpr int SOUND_CHANNELS = 2;
constexpr int SOUND_PIECE = 960;            //  samples a channel: 20 ms

//  How a piece is packed (byte 1 of its message).
constexpr uint8_t SOUND_OPUS = 1;
constexpr uint8_t SOUND_PCM = 2;            //  16-bit, interleaved, 48 kHz, stereo

//  One message of the "audio" channel: one piece.
//    0     'A'
//    1     SOUND_OPUS or SOUND_PCM
//    2-5   the number of the piece (uint32, LE)
//    6-    the bytes
constexpr size_t SOUND_HEADER = 6;


//  Pieces of 20 ms from samples at 48 kHz, stereo, interleaved floats. Not
//  for two threads at once.
class SoundEncoder{
public:
    SoundEncoder();
    ~SoundEncoder();
    SoundEncoder(const SoundEncoder&) = delete;
    void operator=(const SoundEncoder&) = delete;

    //  "opus": try an Opus encoder of FFmpeg first; without one (or with
    //  "opus" false) the pieces are PCM. Always opens.
    void open(bool opus);
    uint8_t format() const;
    //  "Opus (libopus)", "Opus (FFmpeg's own)" or "PCM".
    std::string name() const;

    //  The messages of the pieces that are whole now; the rest waits.
    std::vector<QByteArray> push(const float* samples, size_t frames);

private:
    struct Data;
    std::unique_ptr<Data> m;
};


//  The sound for player 2: where its pieces go.
struct SoundSink{
    std::function<bool()> wanted;                               //  a player 2 hears now
    std::function<bool()> wants_pcm;                            //  its browser has no Opus
    std::function<void(const std::vector<QByteArray>&)> send;
};

//  The sound input of the capture card, from the thread of the window (it
//  makes a QAudioSource). Returns what it took, or why it is silent, in
//  English for the log.
std::string start_sound(SoundSink sink);
void stop_sound();

//  Samples as the card gives them (any rate, any number of channels): made
//  48 kHz stereo and packed. Also for the tests.
void push_sound(const float* samples, size_t frames, int rate, int channels);

//  How the last piece went ("Opus (...)" or "PCM"), or empty.
std::string sound_how();


//  For the setup test: the pieces, the resampling and the encoder. Returns how
//  many checks failed.
int run_sound_self_check(QString& log);


}
}
}
#endif
