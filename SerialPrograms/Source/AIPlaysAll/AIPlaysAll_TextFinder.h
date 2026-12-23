/*  AIPlaysAll Text Finder
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The model that finds where the lines of text are on the screen, for the
 *  programs that read several lines at once (AutoStory, AI Plays). It is
 *  PP-OCRv6 tiny detection of PaddleOCR (June 2026, Apache 2.0, 1.8 MB) and is
 *  part of the program: ":/aiplaysall/PP-OCRv6_tiny_det.onnx" (aiplaysall.qrc).
 *  The file is PaddleOCR's own "inference.onnx", unchanged:
 *  https://huggingface.co/PaddlePaddle/PP-OCRv6_tiny_det_onnx
 *
 *  Pokemon Automation uses PP-OCRv5 server detection: 88 MB, a download of 79 MB
 *  at its first use ("PaddleOCRDetection"), and 40 to 80 times as long on the
 *  same picture (CHANGES.md, section 9). A program that lists that download does
 *  not wait for it here.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_TextFinder_H
#define PokemonAutomation_AIPlaysAll_TextFinder_H

#include <string>
#include <string_view>

namespace PokemonAutomation{
namespace AIPlaysAll{


extern const char* const TEXT_FINDER_NAME;      //  PP-OCRv6_tiny_det.onnx

//  The bytes of the model, where they are in the program: nothing is copied.
//  Empty if this program was linked without AIPlaysAll's resources; the text
//  reading then uses Pokemon Automation's model.
std::string_view text_finder_model();

//  True for a download that this program does not need, because it brings its
//  own: "PaddleOCRDetection" with the model above in the program.
bool replaces_download(const std::string& resource_slug);



}
}
#endif
