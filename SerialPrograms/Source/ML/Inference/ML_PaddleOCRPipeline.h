/*  ML Paddle OCR
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  
 */

#ifndef PokemonAutomation_ML_PaddleOCRPipeline_H
#define PokemonAutomation_ML_PaddleOCRPipeline_H

#include <atomic>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <onnxruntime_cxx_api.h>
#include <opencv2/opencv.hpp>
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Logging/TaggedLogger.h"
#include "Common/Cpp/Filesystem/FilePath.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "ML_PaddleOCRDetector.h"
#include "ML_PaddleOCRRecognizer.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace ML{


// One piece of text found by `PaddleOCRPipeline::detect_and_recognize()`.
struct PaddleOCRTextResult{
    // Recognized text of this box. Never empty.
    std::string text;
    // How sure the recognition model is of the text: the mean probability of its
    // characters, `MIN_CONFIDENCE` to 1.
    float confidence = 0;
    // Where the text is, in pixel coordinates of the input image.
    PaddleOCRTextBox box;
    // Index of the text line this box belongs to, counting from the top (0-based).
    // Several boxes can share one line, e.g. two words far apart on the same row.
    size_t line_index = 0;
};


// Full PaddleOCR pipeline: text detection (PP-OCRv5 det, DBNet; in AIPlaysAll PP-OCRv6
// tiny det, AIPlaysAll/AIPlaysAll_TextFinder.h) + text recognition (PP-OCRv5 rec, CTC).
//
// There are two ways to use it:
// - `recognize()`: single-line OCR. Assumes the image is already cropped around one
//   line of text. It skips the detection model and instead tightens and pads the crop
//   using a simple Otsu threshold (`crop_to_text_region_with_padding()`). This is fast
//   and is what the majority of our game readers use.
// - `recognize_multiline()`: arbitrary images containing any number of lines. Runs
//   the detection model to find each text region, then runs the recognition model on
//   each region.
//
// The detection model file is the same for all languages. It is loaded lazily on first
// use.
// The recognition model reads text given the image crop of a text line.
// On macOS its backend does not support dynamic size input well, so it would create
// multiple recognition model instances based on different input image widths for most
// languages.
//
// All public methods are thread-safe.
class PaddleOCRPipeline{
public:
    // `detect_and_recognize()` leaves out text that the recognition model is less sure
    // of than this. The detection model also finds things that are not text, e.g. the
    // arrow at the end of a dialog box, and recognition always reads something in them.
    // This is PaddleOCR's own `drop_score`:
    // https://github.com/PaddlePaddle/PaddleOCR/blob/dab3fe35379033fdcb2d0e9572fac0b36c9a9ebf/tools/infer/predict_system.py
    static constexpr float MIN_CONFIDENCE = 0.5f;

    // language_group: the pipeline loads the recognition model of this group and can read
    // every language in it.
    PaddleOCRPipeline(LanguageGroup language_group);
    PaddleOCRPipeline(
        LanguageGroup language_group,
        std::string det_path,
        std::string rec_path,
        std::string dict_path
    );

    // Single-line OCR on an image pre-cropped to one line of text in `language`.
    // It does not run the text detection model. Ensure the image shows one line of text
    // and nothing else. Blank borders are fine: the function will cut them off before
    // running the recognition model.
    std::string recognize(Language language, const ImageViewRGB32& image);

    // Multi-line OCR: detect all text regions in `image` and recognize each of them as
    // text in `language`.
    // Results are in reading order: top to bottom, then left to right within a line.
    // Regions without text, or read with less than `MIN_CONFIDENCE`, are left out.
    // AIPlaysAll: public, for programs that need the place of each text.
    std::vector<PaddleOCRTextResult> detect_and_recognize(
        Language language, const ImageViewRGB32& image
    );

    // Multi-line OCR returning plain text: each detected line is one line of the
    // result, joined by '\n'. Text regions on the same line are joined by a space,
    // except for Chinese and Japanese which do not use spaces between words.
    // It runs the text detection model to find each text region.
    std::string recognize_multiline(Language language, const ImageViewRGB32& image);

    // Return whether a language group can be read: its recognition model file exists, or
    // can be downloaded.
    // The model for Japanese and Chinese (85 MB) is not in AIPlaysAll's package: it is
    // the resource "PaddleOCRChineseJapanese", downloaded at its first use. A build with
    // Pokemon Automation's Resources folder has it there.
    static bool is_model_available(LanguageGroup language_group);

    // Downloads the model of a language group if it is missing. Throws
    // FatalProgramException with what to do if that fails.
    static void ensure_downloaded(LanguageGroup language_group);

    // Get the text detector, loading the detection model if it's not loaded yet.
    // The detection model is in the program (AIPlaysAll/AIPlaysAll_TextFinder.h).
    // Without it there, or with a `det_path` of its own, it is that file: the
    // downloadable resource "PaddleOCRDetection", downloaded at its first use if it is
    // missing (FatalProgramException with what to do if that fails).
    PaddleOCRDetector& detector();

private:
    // Return the (recognition model path, dictionary path) for a language group.
    static std::pair<std::string, std::string> get_paths(LanguageGroup language_group);

    // Load the recognition model's dictionary into `m_dictionary`.
    void load_dictionary(const Filesystem::Path& path);

    // Build a language filter for each language in the Chinese and Japanese group. Load it
    // into `m_language_to_allowed_characters`.
    // Call it after `load_dictionary()`.
    // Throws InternalProgramError if a list is missing or empty.
    void load_language_filter_for_ChineseJapanese_group();

    // Run the recognition model on a BGR image (CV_8UC3) that is already cropped
    // tightly around a single line of text in `language`. Resizes it to the model height,
    // prepares the input tensor, runs the model and CTC-decodes the output.
    // `confidence`: set to the mean probability of the characters read, 0 if there are none.
    std::string recognize_line(
        Language language, const cv::Mat& line_bgr, float* confidence = nullptr
    );

    // The recognition model group.
    PaddleOCRRecognizerVariants m_recognizers;
    // The output character set of the recognition model, in the order of the model's output
    // per-character probabilities. The first entry (index 0) of the model's raw output is
    // the CTC blank, meaning "no character here", so this dictionary starts at raw output
    // index 1. For Asian languages, it also drops the final entry of the raw output, which
    // is the space character.
    std::vector<std::string> m_dictionary;
    // For the PaddleOCRPipeline of the Chinese and Japanese group, we need a language filter
    // to remove the predicted probabilities of characters outside the given language.
    // In that PaddleOCRPipeline, this map is initialized with language -> a vector of
    // which output characters are allowed in that language. The vector's index is the
    // recognition model's raw output vector index.
    std::map<Language, std::vector<bool>> m_language_to_allowed_characters;
    TaggedLogger m_logger;

    // Counts `recognize()` calls, to give each call's debug images unique filenames
    // (see PADDLE_OCR_DEBUG_IMAGE). Atomic because `recognize()` runs on many threads.
    std::atomic<int> m_debug_image_index{0};

    std::string m_det_path;     // Empty: the model in the program.
    Mutex m_detector_lock;
    std::unique_ptr<PaddleOCRDetector> m_detector;
};

// assumes the input image is BGR
cv::Mat crop_to_text_region_with_padding(const cv::Mat& image, int image_index);

// Cut off the empty rows above and below the text, but for a margin of a fifth of the
// text's height. For the box of a detected line, which can be a good deal taller than
// its text: the recognition model scales a line to a fixed height, so the letters would
// get too small. The width stays as it is.
// Assumes the input image is BGR.
cv::Mat crop_empty_rows(const cv::Mat& image);

// Cut off the arrow at the end of a line of text that asks for a button: filled, pointing
// down, with a gap before it (the red one of FireRed). Next to the text it is part of the
// detected line, and the recognition model reads it as V, Y or T. Returns the image as it
// is if the line does not end with that shape, and an empty one if there is nothing else.
// Assumes the input image is BGR.
cv::Mat cut_off_page_arrow(const cv::Mat& image);

// returns binary image of given image
// text pixels are white.
// uses Otsu thresholding
cv::Mat get_binary_image(const cv::Mat& image);

// if the image is narrow/tall, add horizontal padding
// modifies the input image
// assumes input image is BGR
void add_horizontal_padding(cv::Mat& image, int image_index);

// if the image is just a line, add vertical padding
// modifies the input image
// to avoid PaddleOCR hallucinating text
void add_vertical_padding(cv::Mat& image, const cv::Mat& binary_tight_crop, int image_index);

// from given binary image, returns true if it's a horizontal line
bool is_horizontal_line(const cv::Mat& binary, int image_index);

// from given binary image, and single contour within the binary image,
// return true if the given contour is line shaped. 
// density of the contour must be >75%. and at least twice as wide as it is tall
bool is_line_shape(const cv::Mat& binary, const std::vector<cv::Point>& contour);

// assumes input image is BGR
cv::Scalar estimate_background_color(const cv::Mat& image);

// Recognition model input: 8-bit BGR image (CV_8UC3) -> B, G, R planes (NCHW) scaled
// to [-1, 1], written into `dst` (3 * rows * dst_width floats, dst_width >= cols).
// Columns past `cols` are left as they are, so a zero-filled `dst` gives the zero right
// padding the model was trained with.
// Throws InternalProgramError if OpenCV did not write into `dst` (should not happen).
void write_recognition_input_NCHW(const cv::Mat& image_bgr, float* dst, int dst_width);

cv::Rect ImageFloatBox_to_cv_Rect(size_t width, size_t height, const ImageFloatBox& box);

void add_tests_PaddleOCRPipeline(UnitTestDatabase& database);


}
}
#endif
