/*  Pokemon FRLG AutoStory Question
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Two YES/NO questions that Pokemon Automation's detectors do not see: one
 *  in a battle, and the nurse's. And the text box of a sign, which they do
 *  not tell from someone talking.
 *
 *  1. In a battle: Pokemon Automation's BattleLearnDialogDetector, and the
 *  one question it does not see.
 *
 *  That detector wants a strip at the top of the text box without anything
 *  in it. In the game's font the "?" is two rows higher than the letters,
 *  and those two rows are in that strip. Every question has its "?" on the
 *  second line but one: "Use next POKeMON?", asked in a wild battle when
 *  the Pokemon that is out has fainted. (The logs of 16 to 23 December
 *  2026: 243 questions read, and never this one.) The battle loop waited
 *  some ten seconds each time and then pressed what it presses at a text
 *  box it does not know: A in a battle that is fought ("YES"), but B while
 *  a Pokemon is being caught. That is "NO", which runs from the battle:
 *  HO-OH got away like that on 22 December, and LUGIA four times on the
 *  20th.
 *
 *  So the white YES/NO box is looked for with the edge of the text box
 *  above that strip as well (BattleDialogDetector). A white floor and a
 *  text box look the same to those two: the letters of the box tell them
 *  apart.
 *
 *  2. The nurse's "Would you like me to heal your POKeMON back to perfect
 *  health?". Every other question on the maps has its box at the right edge
 *  of the picture (the game's "yesnobox": x 168 to 216 and y 72 to 104 of
 *  its 240 x 160), and SelectionDialogDetector looks at x 212 to 216. Hers
 *  is a list of choices (her script: "multichoice 19, 8,
 *  MULTICHOICE_YES_NO"), only as wide as its words: x 160 to 192. The floor
 *  of every Pokemon Center has the lines of its tiles there.
 *
 *  3. The text box of a sign has a frame of its own: gray around a band of
 *  light gray, where the box of someone talking is blue and white. The game
 *  reads a sign by itself when the player walks up or down against it
 *  (TrySetUpWalkIntoSignpostScript() in field_control_avatar.c). (Kindle
 *  Road, 31 December 2026: the grass where the story looks for Pokemon ends
 *  above a sign. 120 times its text was "someone talking", and the program
 *  waited 24 seconds for a battle.)
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStoryQuestion_H
#define PokemonAutomation_PokemonFRLG_AutoStoryQuestion_H

#include <stddef.h>
#include <stdint.h>
#include <chrono>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "CommonTools/VisualDetector.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  The letters are (72, 72, 72), their shadow (208, 208, 200) on white: some
//  18 of 100 pixels are dark (13 in a soft picture).
inline bool question_has_letters(const ImageViewRGB32& box){
    const size_t pixels = box.width() * box.height();
    size_t dark = 0;
    for (size_t y = 0; y < box.height(); y++){
        for (size_t x = 0; x < box.width(); x++){
            const uint32_t p = box.pixel(x, y);
            dark += ((p >> 16) & 0xff) + ((p >> 8) & 0xff) + (p & 0xff) < 390 ? 1 : 0;
        }
    }
    return dark * 100 > pixels * 5 && dark * 100 < pixels * 45;
}


class StoryQuestionDetector : public StaticScreenDetector{
public:
    StoryQuestionDetector(Color color)
        : m_question(color)
        , m_text_box(color)
        //  The white of the YES/NO box, as BattleLearnDialogDetector has it.
        , m_box_top(0.805, 0.445, 0.149, 0.006)
        , m_box_right(0.962, 0.445, 0.006, 0.200)
        //  The first two letters of "Yes" and "No": x 200 to 212 and y 76
        //  to 103 of the game's 240 x 160.
        , m_letters(0.833, 0.475, 0.050, 0.169)
    {}

    virtual void make_overlays(VideoOverlaySet& items) const override{
        m_question.make_overlays(items);
        items.add(COLOR_RED, GameSettings::instance().GAME_BOX.inner_to_outer(m_letters));
    }
    virtual bool detect(const ImageViewRGB32& screen) override{
        if (m_question.detect(screen)){
            return true;
        }
        const ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
        return
            is_white(extract_box_reference(game, m_box_top)) &&
            is_white(extract_box_reference(game, m_box_right)) &&
            m_text_box.detect(screen) &&
            question_has_letters(extract_box_reference(game, m_letters));
    }

private:
    BattleLearnDialogDetector m_question;
    BattleDialogDetector m_text_box;
    ImageFloatBox m_box_top;
    ImageFloatBox m_box_right;
    ImageFloatBox m_letters;
};

class StoryQuestionWatcher : public DetectorToFinder<StoryQuestionDetector>{
public:
    StoryQuestionWatcher(Color color)
        : DetectorToFinder("StoryQuestionWatcher", std::chrono::milliseconds(250), color)
    {}
};


//  For a program that throws balls and reads no text: is the question that
//  StoryQuestionDetector saw "Use next POKeMON?", and not "Give a nickname to
//  the captured X?"? The first is one line of text, the other two (the game
//  prints the lines at y 122 to 136 and 138 to 152). An empty box is neither.
//  Only the English texts were checked. A question on two lines counts as the
//  nickname, so that no other language ever gets a YES there.
inline bool asks_for_next_pokemon(const ImageViewRGB32& screen){
    const ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
    auto empty = [&](double y){
        return is_solid(
            extract_box_reference(game, ImageFloatBox(0.045, y, 0.720, 0.040)),
            { 0.176, 0.357, 0.467 }, 0.25, 20
        );
    };
    return !empty(0.781) && empty(0.881);
}


class NurseQuestionDetector : public StaticScreenDetector{
public:
    NurseQuestionDetector(Color color)
        : m_text_box(color)
        //  The white above and to the right of the words: y 72 to 73, and
        //  x 188 to 192.
        , m_box_top(0.672, 0.451, 0.122, 0.006)
        , m_box_right(0.785, 0.455, 0.012, 0.190)
        //  The first two letters of "YES" and "NO": x 168 to 180 and y 76
        //  to 103.
        , m_letters(0.700, 0.475, 0.050, 0.169)
    {}

    virtual void make_overlays(VideoOverlaySet& items) const override{
        m_text_box.make_overlays(items);
        const BoxOption& GAME_BOX = GameSettings::instance().GAME_BOX;
        items.add(COLOR_RED, GAME_BOX.inner_to_outer(m_box_top));
        items.add(COLOR_RED, GAME_BOX.inner_to_outer(m_box_right));
        items.add(COLOR_RED, GAME_BOX.inner_to_outer(m_letters));
    }
    virtual bool detect(const ImageViewRGB32& screen) override{
        const ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
        return
            is_white(extract_box_reference(game, m_box_top)) &&
            is_white(extract_box_reference(game, m_box_right)) &&
            m_text_box.detect(screen) &&
            question_has_letters(extract_box_reference(game, m_letters));
    }

private:
    WhiteDialogDetector m_text_box;
    ImageFloatBox m_box_top;
    ImageFloatBox m_box_right;
    ImageFloatBox m_letters;
};

class NurseQuestionWatcher : public DetectorToFinder<NurseQuestionDetector>{
public:
    NurseQuestionWatcher(Color color)
        : DetectorToFinder("NurseQuestionWatcher", std::chrono::milliseconds(250), color)
    {}
};


//  The text box of a sign. In the game's 240 x 160 its band of light gray
//  (206, 206, 222) is at x 7 to 15 and 225 to 233, with the gray of the frame
//  (107, 115, 123) left of it. At the same places someone's box has white with
//  a spot of light blue in it, and the blue (74, 115, 163) of its frame. So
//  the band has to be one color and a little darker than the white of the
//  box, and the frame dark and gray: that holds in the colors of every known
//  capture card (CaptureCardCalibration).
class SignTextDetector : public StaticScreenDetector{
public:
    SignTextDetector(Color color)
        : m_text_box(color)
        , m_white(0.0708, 0.747, 0.854, 0.006)      //  x 17 to 222, y 119.5 to 120.5
        , m_band_left(0.0375, 0.775, 0.0188, 0.150) //  x 9 to 13.5, y 124 to 148
        , m_band_right(0.9438, 0.775, 0.0188, 0.150)
        , m_frame_left(0.0192, 0.775, 0.0067, 0.150)    //  x 4.6 to 6.2
    {}

    virtual void make_overlays(VideoOverlaySet& items) const override{
        m_text_box.make_overlays(items);
        const BoxOption& GAME_BOX = GameSettings::instance().GAME_BOX;
        items.add(COLOR_RED, GAME_BOX.inner_to_outer(m_band_left));
        items.add(COLOR_RED, GAME_BOX.inner_to_outer(m_band_right));
        items.add(COLOR_RED, GAME_BOX.inner_to_outer(m_frame_left));
    }
    virtual bool detect(const ImageViewRGB32& screen) override{
        if (!m_text_box.detect(screen)){
            return false;
        }
        const ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
        const double white = image_stats(extract_box_reference(game, m_white)).average.sum();
        for (const ImageFloatBox& box : {m_band_left, m_band_right}){
            const ImageStats band = image_stats(extract_box_reference(game, box));
            const double part = band.average.sum() / white;
            if (part < 0.70 || part > 0.98 || band.stddev.sum() > 8){
                return false;
            }
        }
        const ImageStats frame = image_stats(extract_box_reference(game, m_frame_left));
        const double sum = frame.average.sum();
        return sum > white * 0.25 && sum < white * 0.62
            && frame.average.b - frame.average.r < sum * 0.12
            && frame.stddev.sum() < 45;
    }

private:
    WhiteDialogDetector m_text_box;
    ImageFloatBox m_white;
    ImageFloatBox m_band_left;
    ImageFloatBox m_band_right;
    ImageFloatBox m_frame_left;
};


}
}
}
#endif
