/*  AIPlaysAll Short Sounds
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Short sounds of the program itself through the speakers of the computer: the
 *  beeps of Timed Start (AIPlaysAll_PokemonDS.cpp) and the tune of a message on
 *  this computer (AIPlaysAll_PcAlert.cpp).
 *
 *  Not with Qt's QSoundEffect. Up to Qt 6.12.1, its sound thread can be the last
 *  one that holds a sound that has ended (QTBUG-151895, QTBUG-152329): when that
 *  thread loses the processor right after it told the main thread of the end. It
 *  then takes something apart that belongs to the main thread, and on Linux the
 *  main thread keeps asking for a file that is closed: the program hangs. Here
 *  the sound thread only reads, and owns nothing. Qt 6.12.2 repairs it too.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ShortSounds_H
#define PokemonAutomation_AIPlaysAll_ShortSounds_H

#include <stddef.h>
#include <stdint.h>
#include <atomic>
#include <memory>
#include <vector>
#include <QAudioDevice>
#include <QMediaDevices>

class QAudioSink;

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{


//  What the speakers get: silence, and a sound from the moment that it is asked
//  for.
class ShortSounds{
public:
    static constexpr int RATE = 44100;

    //  Each sound: one channel, RATE samples a second, from -1 to 1.
    explicit ShortSounds(std::vector<std::vector<float>> sounds);

    //  From any thread, and it never waits. A sound that still plays ends for it.
    //  The volume: 0 to 100.
    void play(uint8_t sound, uint8_t volume = 100);

    //  Only for the thread that plays: the next part, the same in every channel.
    void fill(float* out, size_t frames, size_t channels, int rate);

private:
    const std::vector<std::vector<float>> m_sounds;

    //  What was asked for last: a number that goes up, the sound and the volume.
    std::atomic<uint32_t> m_asked{0};

    //  Only for the thread that plays.
    uint32_t m_taken = 0;
    const std::vector<float>* m_playing = nullptr;
    float m_volume = 0;
    double m_position = 0;
};


//  The speakers that the computer uses now, open for as long as this lives. A
//  sound then starts at once. Not longer than needed: a computer with open
//  speakers does not go to sleep. Made and deleted on the main thread.
class Speakers{
public:
    explicit Speakers(std::shared_ptr<ShortSounds> sounds);
    ~Speakers();

private:
    void open();

private:
    const std::shared_ptr<ShortSounds> m_sounds;
    QMediaDevices m_devices;
    QAudioDevice m_device;
    std::unique_ptr<QAudioSink> m_sink;
};


void add_tests_ShortSounds(UnitTestDatabase& database);



}
}
#endif
