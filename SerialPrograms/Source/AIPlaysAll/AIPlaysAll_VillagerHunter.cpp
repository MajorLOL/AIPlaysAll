/*  AIPlaysAll Villager Hunter
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <opencv2/imgproc.hpp>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Rectangle.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_OpenCV.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/OCR/OCR_PaddleOCR.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "CommonTools/OCR/OCR_TextMatcher.h"
#include "ML/Inference/ML_PaddleOCRPipeline.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll_VillagerHunter.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;



//
//  The screen
//

namespace{

cv::Mat to_hsv(const ImageViewRGB32& image){
    cv::Mat bgr;
    cv::cvtColor(to_OpenCV_ref(image), bgr, cv::COLOR_BGRA2BGR);
    cv::Mat hsv;
    cv::cvtColor(bgr, hsv, cv::COLOR_BGR2HSV);
    return hsv;
}

//  Hue goes to 180, saturation and value to 255. The paper of a bubble is a
//  light cream; behind the answer with the cursor it can be yellow.
const int PAPER_LIGHT = 170;
const int PAPER_COLOUR = 130;
const int YELLOW_FROM = 14;
const int YELLOW_TO = 40;
const int YELLOW_COLOUR = 200;

bool is_paper(const cv::Vec3d& hsv){
    return hsv[2] >= PAPER_LIGHT
        && (hsv[1] <= PAPER_COLOUR || (hsv[0] >= YELLOW_FROM && hsv[0] <= YELLOW_TO && hsv[1] <= YELLOW_COLOUR));
}

//  Where things are. The bubble of a talk is at the bottom; its name plate at
//  its top left; the answers are at the right, above it.
const double PLATE_TOP = 0.56;
const double PLATE_BOTTOM = 0.82;
const double PLATE_RIGHT = 0.50;
const double PLATE_WIDTH = 0.25;
const double TALK_TOP = 0.66;
const double TALK_LEFT = 0.15;
const double TALK_RIGHT = 0.85;
const double ROWS_TOP = 0.03;
const double ROWS_LEFT = 0.50;
const double ROWS_ALIGNED = 0.05;
const double ROWS_GAP_LEAST = 0.03;
const double ROWS_GAP_MOST = 0.13;
const double SAME_ROW = 0.015;

const ImageFloatBox LOOK_AT(0.10, 0.03, 0.88, 0.95);
const ImageFloatBox AROUND_THE_PLATE(0.12, 0.56, 0.36, 0.20);
const ImageFloatBox IN_THE_BUBBLE(0.28, 0.74, 0.44, 0.16);

}

AcScreen arrange_ac_lines(std::vector<AcLine> lines, Language language, const std::vector<size_t>& wanted){
    std::sort(lines.begin(), lines.end(), [](const AcLine& a, const AcLine& b){
        return a.middle_y() < b.middle_y();
    });

    AcScreen ret;

    //  The name plate: one of the first two lines there. The talk itself is
    //  below it, and hardly ever only a name.
    double plate = -1;
    int looked_at = 0;
    for (const AcLine& line : lines){
        if (line.middle_y() < PLATE_TOP || line.middle_y() > PLATE_BOTTOM ||
            line.middle_x() > PLATE_RIGHT || line.x1 - line.x0 > PLATE_WIDTH
        ){
            continue;
        }
        const PlateVerdict verdict = judge_plate(line.text, language, wanted);
        if (looked_at == 0 || verdict.who != PlateName::UNREAD){
            ret.speaker = verdict;
        }
        if (verdict.who != PlateName::UNREAD){
            plate = line.middle_y();
            break;
        }
        if (++looked_at == 2){
            break;
        }
    }

    //  The talk.
    double top = plate;
    for (const AcLine& line : lines){
        if (line.on_paper && line.middle_y() >= TALK_TOP && line.middle_y() > plate &&
            line.middle_x() >= TALK_LEFT && line.middle_x() <= TALK_RIGHT
        ){
            ret.kind = AcScreen::Kind::TALK;
            if (top < 0){
                top = line.middle_y();
            }
            break;
        }
    }
    if (ret.kind == AcScreen::Kind::NOTHING){
        return AcScreen();
    }

    //  The answers: words far apart can be two pieces of one row.
    std::vector<AcLine> rows;
    for (const AcLine& line : lines){
        if (!line.on_paper || line.middle_x() < ROWS_LEFT || line.middle_y() < ROWS_TOP || line.middle_y() >= top){
            continue;
        }
        if (!rows.empty() && line.middle_y() - rows.back().middle_y() < SAME_ROW){
            AcLine& row = rows.back();
            row.text = line.x0 < row.x0 ? line.text + " " + row.text : row.text + " " + line.text;
            row.x0 = std::min(row.x0, line.x0);
            row.x1 = std::max(row.x1, line.x1);
        }else{
            rows.emplace_back(line);
        }
    }
    //  The longest list of rows below each other.
    std::vector<std::string> best;
    for (size_t c = 0; c < rows.size(); c++){
        std::vector<std::string> list{rows[c].text};
        const AcLine* last = &rows[c];
        for (size_t d = c + 1; d < rows.size(); d++){
            const double gap = rows[d].middle_y() - last->middle_y();
            if (gap > ROWS_GAP_MOST){
                break;
            }
            if (gap < ROWS_GAP_LEAST || std::abs(rows[d].x0 - rows[c].x0) > ROWS_ALIGNED){
                continue;
            }
            list.emplace_back(rows[d].text);
            last = &rows[d];
        }
        if (list.size() > best.size()){
            best = std::move(list);
        }
    }
    if (best.size() >= 2){
        ret.kind = AcScreen::Kind::CHOICE;
        ret.rows = std::move(best);
    }
    return ret;
}

bool ac_screen_is_dark(const ImageViewRGB32& screen){
    cv::Mat small;
    cv::resize(to_OpenCV_ref(screen), small, cv::Size(160, 90), 0, 0, cv::INTER_AREA);
    cv::Mat gray;
    cv::cvtColor(small, gray, cv::COLOR_BGRA2GRAY);
    cv::Scalar mean;
    cv::Scalar deviation;
    cv::meanStdDev(gray, mean, deviation);
    const double dark = (double)cv::countNonZero(gray < 34) / (160 * 90);
    return dark >= 0.92 || deviation[0] <= 9;
}

bool ac_talk_is_possible(const ImageViewRGB32& screen){
    cv::Mat hsv;
    cv::resize(to_hsv(extract_box_reference(screen, IN_THE_BUBBLE)), hsv, cv::Size(88, 18), 0, 0, cv::INTER_AREA);
    int paper = 0;
    for (int y = 0; y < hsv.rows; y++){
        for (int x = 0; x < hsv.cols; x++){
            paper += is_paper(cv::Vec3d(hsv.at<cv::Vec3b>(y, x))) ? 1 : 0;
        }
    }
    return paper * 2 >= hsv.rows * hsv.cols;
}

std::vector<AcLine> read_ac_lines(const ImageViewRGB32& screen, Language language){
    const ImageViewRGB32 part = extract_box_reference(screen, LOOK_AT);
    std::vector<AcLine> ret;
    if (part.width() == 0 || part.height() == 0){
        return ret;
    }
    const cv::Mat hsv = to_hsv(part);
    for (const ML::PaddleOCRTextResult& found
        : OCR::ensure_paddle_ocr_instance(language).detect_and_recognize(language, part)
    ){
        const Rectangle<float> box = found.box.extent();
        AcLine line;
        line.text = found.text;
        line.x0 = LOOK_AT.x + LOOK_AT.width * box.min_x / (double)part.width();
        line.y0 = LOOK_AT.y + LOOK_AT.height * box.min_y / (double)part.height();
        line.x1 = LOOK_AT.x + LOOK_AT.width * box.max_x / (double)part.width();
        line.y1 = LOOK_AT.y + LOOK_AT.height * box.max_y / (double)part.height();

        //  What is behind the letters: the lighter half of the box.
        const cv::Rect place = cv::Rect(
            cv::Point((int)box.min_x, (int)box.min_y), cv::Point((int)box.max_x + 1, (int)box.max_y + 1)
        ) & cv::Rect(0, 0, hsv.cols, hsv.rows);
        if (place.area() > 0){
            const cv::Mat piece = hsv(place);
            cv::Mat light;
            cv::extractChannel(piece, light, 2);
            const double middle = cv::mean(light)[0];
            const cv::Scalar paper = cv::mean(piece, light >= middle);
            line.on_paper = is_paper(cv::Vec3d(paper[0], paper[1], paper[2]));
        }
        ret.emplace_back(std::move(line));
    }
    return ret;
}

AcScreen read_ac_screen(const ImageViewRGB32& screen, Language language, const std::vector<size_t>& wanted){
    AcScreen ret;
    if (ac_screen_is_dark(screen)){
        ret.kind = AcScreen::Kind::DARK;
        return ret;
    }
    if (!ac_talk_is_possible(screen)){
        return ret;
    }
    ret = arrange_ac_lines(read_ac_lines(screen, language), language, wanted);
    if (ret.kind != AcScreen::Kind::NOTHING && ret.speaker.who == PlateName::UNREAD){
        //  A short name on a turned plate is easily missed in the whole
        //  picture: look there again, twice as large.
        const ImageRGB32 plate = extract_box_reference(screen, AROUND_THE_PLATE).scale_to(
            (size_t)((double)screen.width() * AROUND_THE_PLATE.width) * 2,
            (size_t)((double)screen.height() * AROUND_THE_PLATE.height) * 2
        );
        for (const ML::PaddleOCRTextResult& found
            : OCR::ensure_paddle_ocr_instance(language).detect_and_recognize(language, plate)
        ){
            const PlateVerdict verdict = judge_plate(found.text, language, wanted);
            if (verdict.who != PlateName::UNREAD){
                ret.speaker = verdict;
                break;
            }
        }
    }
    return ret;
}



//
//  The answers
//

HuntWords known_hunt_words(Language language){
    //  The ticket is the name of the item (CREDITS.md, animal-crossing).
    switch (language){
    case Language::English:             return {"fly", "ticket", "home"};
    case Language::German:              return {"", "ticket", ""};
    case Language::French:              return {"", "ticket", ""};
    case Language::Spanish:             return {"", "cupón", ""};
    case Language::Italian:             return {"", "coupon", ""};
    case Language::Japanese:            return {"おでかけしたい", "りょこうけん", ""};
    case Language::ChineseSimplified:   return {"", "旅行券", ""};
    default:                            return {};
    }
}

namespace{

const size_t NO_ROW = (size_t)0 - 1;

bool is_question(const std::string& row){
    return row.find('?') != std::string::npos || row.find("？") != std::string::npos;
}

//  The words of a row, as they are compared.
std::vector<std::u32string> words_of(const std::string& row){
    std::vector<std::u32string> ret;
    std::string word;
    auto add = [&]{
        std::u32string key = OCR::normalize_utf32(word);
        if (!key.empty()){
            ret.emplace_back(std::move(key));
        }
        word.clear();
    };
    for (char c : row){
        if (c == ' ' || c == ',' || c == '.' || c == '!'){
            add();
        }else{
            word += c;
        }
    }
    add();
    return ret;
}

bool has_one_of(const std::string& row, const std::vector<std::string>& list){
    const std::vector<std::u32string> words = words_of(row);
    return std::any_of(list.begin(), list.end(), [&](const std::string& word){
        return std::find(words.begin(), words.end(), OCR::normalize_utf32(word)) != words.end();
    });
}

//  The first answer with this word in it; not one that asks something ("What
//  is a Nook Miles Ticket?").
size_t find_row(const std::vector<std::string>& rows, const std::string& word){
    const std::u32string key = OCR::normalize_utf32(word);
    if (key.empty()){
        return NO_ROW;
    }
    for (size_t c = 0; c < rows.size(); c++){
        const std::u32string row = OCR::normalize_utf32(rows[c]);
        if (is_question(rows[c])){
            continue;
        }
        if (row.find(key) != std::u32string::npos){
            return c;
        }
        if (key.size() >= 5 && row.size() >= key.size() && OCR::levenshtein_distance_substring(key, row) <= 1){
            return c;
        }
    }
    return NO_ROW;
}

//  Whether the first answer can be the yes to what was just picked.
bool agrees(const std::string& row){
    static const std::vector<std::string> REFUSES{
        "no", "nah", "nope", "never", "not", "cancel", "later", "wait", "forget", "actually", "don't", "can't",
        "nein", "nicht", "doch", "abbrechen",
        "non", "pas", "annuler",
        "mejor", "cancelar",
        "annulla",
    };
    if (is_question(row) || has_one_of(row, REFUSES)){
        return false;
    }
    for (const char* part : {"いいえ", "いや", "やめ", "やっぱり", "不", "算了", "取消"}){
        if (row.find(part) != std::string::npos){
            return false;
        }
    }
    return true;
}

//  Whether this last answer (in English) ends the talk, and does not invite
//  anybody or say yes.
bool ends_the_talk(const std::string& row){
    static const std::vector<std::string> INVITES{
        "island", "move", "moving", "come", "live", "living", "join", "invite", "home", "plot", "room", "house",
        "welcome", "yes", "yeah", "sure", "please", "ok", "okay", "deal", "course", "absolutely", "buy",
    };
    return !is_question(row) && !has_one_of(row, INVITES);
}

bool same_rows(const std::vector<std::string>& a, const std::vector<std::string>& b){
    if (a.size() != b.size()){
        return false;
    }
    for (size_t c = 0; c < a.size(); c++){
        const std::u32string x = OCR::normalize_utf32(a[c]);
        const std::u32string y = OCR::normalize_utf32(b[c]);
        if (OCR::levenshtein_distance(x, y) > std::max<size_t>(1, x.size() / 4)){
            return false;
        }
    }
    return true;
}

bool same_screen(const AcScreen& a, const AcScreen& b){
    return a.kind == b.kind && a.speaker.who == b.speaker.who
        && (a.speaker.who == PlateName::UNREAD || a.speaker.name == b.speaker.name)
        && same_rows(a.rows, b.rows);
}

}


//
//  The walks
//

std::vector<WalkStep> walk_to_search(){
    //  Off the dock and the beach, without A: Wilbur stands there.
    std::vector<WalkStep> ret(4, WalkStep{0, 1, 1200, false});
    //  From side to side, further up each time.
    int count = 4;
    double side = -1;
    for (int c = 0; c < 4; c++){
        ret.insert(ret.end(), (size_t)count, WalkStep{side, 0, 1000, true});
        ret.insert(ret.end(), 2, WalkStep{0, 1, 800, true});
        side = -side;
        count = 8;
    }
    return ret;
}
std::vector<WalkStep> walk_to_dock(){
    std::vector<WalkStep> ret(8, WalkStep{0, -1, 1200, false});
    int count = 4;
    double side = -0.8;
    for (int c = 0; c < 3; c++){
        ret.insert(ret.end(), (size_t)count, WalkStep{side, -0.6, 1000, true});
        side = -side;
        count += 6;
    }
    return ret;
}
std::vector<WalkStep> walk_to_counter(){
    std::vector<WalkStep> ret(2, WalkStep{0, 1, 250, true});
    int count = 5;
    double side = -1;
    for (int c = 0; c < 2; c++){
        for (int d = 0; d < count; d++){
            ret.emplace_back(WalkStep{side, 0, 250, false});
            ret.emplace_back(WalkStep{0, 1, 250, true});
        }
        side = -side;
        count = 10;
    }
    return ret;
}


//
//  The hunt
//

VillagerHunt::VillagerHunt(const Options& options)
    : m_options(options)
{}

void VillagerHunt::go(State state, uint64_t now_ms){
    if (m_state == State::ISLAND){
        m_island_ask = m_ask;
    }
    if (state == State::FLYING_OUT){
        m_can_leave = false;
    }
    m_state = state;
    m_state_since = now_ms;
    m_presses = 0;
    m_dark = false;
    m_walk.clear();
    m_walk_at = 0;
    m_ask = Ask::NONE;
    m_unread_talk = false;
    m_unread_looks = 0;
}

void VillagerHunt::back_to_island(uint64_t now_ms){
    //  Where it was your turn, it still is.
    const Ask asked = m_ask;
    go(State::ISLAND, now_ms);
    m_back = true;
    m_ask = m_island_ask != Ask::NONE ? m_island_ask : asked;
}

VillagerHunt::Step VillagerHunt::end(End end){
    Step ret;
    ret.what = Step::Do::END;
    ret.end = end;
    return ret;
}
VillagerHunt::Step VillagerHunt::walk(const WalkStep& step){
    Step ret;
    ret.what = Step::Do::WALK;
    ret.walk = step;
    return ret;
}
VillagerHunt::Step VillagerHunt::press_b(){
    if (++m_presses > MOST_PRESSES){
        return end(End::STUCK);
    }
    Step ret;
    ret.what = Step::Do::PRESS_B;
    return ret;
}
VillagerHunt::Step VillagerHunt::pick(uint64_t now_ms, size_t row, const AcScreen& screen){
    m_picked = screen.rows;
    m_picked_at = now_ms;
    m_picked_again = false;
    Step ret;
    ret.what = Step::Do::PICK;
    ret.row = row;
    return ret;
}
bool VillagerHunt::still_picking(uint64_t now_ms, const AcScreen& screen, Step& step){
    if (m_picked.empty()){
        return false;
    }
    if (!same_rows(m_picked, screen.rows)){
        m_picked.clear();
        return false;
    }
    if (now_ms - m_picked_at < PICK_AGAIN_MS){
        step = Step();
        return true;
    }
    if (m_picked_again){
        //  Whoever comes here does not know what to do with these answers.
        return false;
    }
    //  The cursor is on it: only the A may have been lost.
    m_picked_again = true;
    m_picked_at = now_ms;
    step = Step();
    step.what = Step::Do::PRESS_A;
    return true;
}
VillagerHunt::Step VillagerHunt::ask(uint64_t now_ms, Ask ask, const AcScreen* screen){
    if (m_ask == ask && (screen == nullptr || same_rows(m_ask_rows, screen->rows))){
        return wait(now_ms);
    }
    m_ask = ask;
    m_ask_since = now_ms;
    m_ask_rows = screen == nullptr ? std::vector<std::string>() : screen->rows;
    Step ret;
    ret.what = Step::Do::ASK;
    ret.ask = ask;
    return ret;
}
VillagerHunt::Step VillagerHunt::wait(uint64_t now_ms) const{
    return now_ms - m_ask_since > m_options.patience_ms ? end(End::WAITED_TOO_LONG) : Step();
}


VillagerHunt::Step VillagerHunt::next(uint64_t now_ms, const AcScreen& screen){
    using Kind = AcScreen::Kind;
    const PlateName who = screen.speaker.who;
    //  Already at the first look: you can be quicker than LOOKS. (Without a
    //  name it can be Wilbur too.)
    if (screen.kind == Kind::CHOICE && (who == PlateName::WILBUR || (who == PlateName::UNREAD && m_state == State::ISLAND))){
        m_can_leave = true;
    }
    m_looks = same_screen(screen, m_last) ? m_looks + 1 : 1;
    m_last = screen;
    if (screen.kind != Kind::NOTHING){
        m_quiet = false;
        if (m_looks == 1){
            //  Somebody does something: the waiting starts again.
            m_ask_since = now_ms;
        }
    }else if (!m_quiet){
        m_quiet = true;
        m_quiet_since = now_ms;
    }
    if (m_looks < LOOKS){
        return Step();
    }
    if (screen.kind != Kind::CHOICE){
        m_picked.clear();
    }
    const uint64_t quiet_ms = m_quiet ? now_ms - m_quiet_since : 0;

    //  Somebody of the list ends it, wherever the program thinks it is.
    if (who == PlateName::WANTED || who == PlateName::PERHAPS_WANTED){
        if (m_state == State::FLYING_OUT){
            m_islands++;
        }
        m_villagers++;
        m_villager = screen.speaker.name;
        return end(who == PlateName::WANTED ? End::FOUND : End::PERHAPS_FOUND);
    }
    //  Another villager, and Wilbur with his answers, are only on the island:
    //  it was not left. (You told Wilbur to wait, and then it was dark for a
    //  moment, say. During a flight he also speaks, but without answers.)
    if (m_islands > 0 && (m_state == State::COUNTER || m_state == State::FLYING_HOME)){
        const bool wilbur = who == PlateName::WILBUR && screen.kind == Kind::CHOICE;
        if (wilbur && m_state == State::FLYING_HOME && !m_dark){
            //  He was only slow with his next question.
            go(State::WILBUR, now_ms);
        }else if (wilbur || who == PlateName::OTHER){
            back_to_island(now_ms);
        }
    }

    switch (m_state){
    case State::COUNTER:        return at_counter(now_ms, screen, quiet_ms);
    case State::ORVILLE:        return with_orville(now_ms, screen, quiet_ms);
    case State::FLYING_OUT:     return flying(now_ms, screen, quiet_ms, false);
    case State::ISLAND:         return on_island(now_ms, screen, quiet_ms);
    case State::WILBUR:         return with_wilbur(now_ms, screen, quiet_ms);
    case State::FLYING_HOME:    return flying(now_ms, screen, quiet_ms, true);
    }
    return end(End::STUCK);
}


VillagerHunt::Step VillagerHunt::at_counter(uint64_t now_ms, const AcScreen& screen, uint64_t quiet_ms){
    using Kind = AcScreen::Kind;
    switch (screen.kind){
    case Kind::DARK:
        //  Not there yet.
        m_walk_at = 0;
        return Step();
    case Kind::TALK:
    case Kind::CHOICE:{
        const bool his_answers = screen.kind == Kind::CHOICE && (
            find_row(screen.rows, m_options.words.fly) != NO_ROW
            || find_row(screen.rows, m_options.words.ticket) != NO_ROW
        );
        if (screen.speaker.who == PlateName::ORVILLE || his_answers){
            m_fly_picks = 0;
            m_confirms = 0;
            m_ticket_picked = false;
            m_picked.clear();
            go(State::ORVILLE, now_ms);
            return with_orville(now_ms, screen, quiet_ms);
        }
        //  Somebody else, or the stand with the cards next to the counter: B
        //  goes on and says no.
        if (m_ask != Ask::NONE){
            return wait(now_ms);
        }
        if (screen.kind == Kind::CHOICE && ++m_tries > 5){
            return ask(now_ms, Ask::GO_TO_ORVILLE);
        }
        return press_b();
    }
    case Kind::NOTHING:
        break;
    }
    if (m_ask != Ask::NONE){
        return wait(now_ms);
    }
    if (quiet_ms < 2000){
        return Step();
    }
    if (m_walk.empty()){
        //  The first time you stand in front of him.
        m_walk = m_round == 0 ? std::vector<WalkStep>(3, WalkStep{0, 1, 200, true}) : walk_to_counter();
        m_walk_at = 0;
    }
    if (m_walk_at < m_walk.size()){
        return walk(m_walk[m_walk_at++]);
    }
    return ask(now_ms, Ask::GO_TO_ORVILLE);
}


VillagerHunt::Step VillagerHunt::with_orville(uint64_t now_ms, const AcScreen& screen, uint64_t quiet_ms){
    using Kind = AcScreen::Kind;
    switch (screen.kind){
    case Kind::DARK:
        //  You may have picked it yourself.
        if (m_ticket_picked || m_ask != Ask::NONE){
            m_tickets++;
            go(State::FLYING_OUT, now_ms);
            m_dark = true;
        }
        return Step();
    case Kind::TALK:
        m_ask = Ask::NONE;
        return press_b();
    case Kind::NOTHING:
        if (quiet_ms < TALK_OVER_MS){
            return Step();
        }
        if (m_ticket_picked){
            m_tickets++;
            go(State::FLYING_OUT, now_ms);
            return Step();
        }
        if (m_ask != Ask::NONE){
            return wait(now_ms);
        }
        if (++m_tries > 3){
            return ask(now_ms, Ask::GO_TO_ORVILLE);
        }
        go(State::COUNTER, now_ms);
        return Step();
    case Kind::CHOICE:
        break;
    }

    Step step;
    if (still_picking(now_ms, screen, step)){
        return step;
    }
    if (m_picked.empty()){
        if (!m_ticket_picked){
            size_t row = find_row(screen.rows, m_options.words.ticket);
            if (row != NO_ROW){
                m_ticket_picked = true;
                m_ask = Ask::NONE;
                return pick(now_ms, row, screen);
            }
            row = find_row(screen.rows, m_options.words.fly);
            if (row != NO_ROW && m_fly_picks < 2){
                m_fly_picks++;
                m_ask = Ask::NONE;
                return pick(now_ms, row, screen);
            }
            //  It worked before, so there is no ticket left.
            if (m_fly_picks > 0 && m_tickets > 0){
                return end(End::NO_TICKET);
            }
        }else if (m_confirms < 2 && agrees(screen.rows[0])){
            m_confirms++;
            m_ask = Ask::NONE;
            return pick(now_ms, 0, screen);
        }
    }
    return ask(now_ms, Ask::ORVILLE_ANSWERS, &screen);
}


VillagerHunt::Step VillagerHunt::flying(uint64_t now_ms, const AcScreen& screen, uint64_t quiet_ms, bool home){
    using Kind = AcScreen::Kind;
    if (now_ms - m_state_since > LONGEST_FLIGHT_MS && m_ask == Ask::NONE){
        return end(End::STUCK);
    }
    const PlateName who = screen.speaker.who;
    bool arrived = false;
    switch (screen.kind){
    case Kind::DARK:
        m_dark = true;
        return Step();
    case Kind::NOTHING:
        if (m_ask != Ask::NONE && !m_dark){
            return wait(now_ms);
        }
        arrived = quiet_ms >= (m_dark ? ARRIVED_MS : ARRIVED_BLIND_MS);
        break;
    case Kind::TALK:
    case Kind::CHOICE:
        if (home){
            //  Orville is at it already.
            arrived = screen.kind == Kind::CHOICE && find_row(screen.rows, m_options.words.fly) != NO_ROW;
        }else{
            //  You were quick.
            arrived = who == PlateName::OTHER || (who == PlateName::WILBUR && screen.kind == Kind::CHOICE);
        }
        if (arrived){
            break;
        }
        if (screen.kind == Kind::TALK){
            m_ask = Ask::NONE;
            return press_b();
        }
        Step step;
        if (still_picking(now_ms, screen, step)){
            return step;
        }
        //  Only a yes to Orville. (Wilbur's answers are only on the island.)
        //  With another name, or none, it can be a villager who asks to move in.
        if (m_picked.empty() && m_confirms < 2 && who == PlateName::ORVILLE && agrees(screen.rows[0])){
            m_confirms++;
            return pick(now_ms, 0, screen);
        }
        return ask(now_ms, home ? Ask::WILBUR_ANSWERS : Ask::ORVILLE_ANSWERS, &screen);
    }
    if (!arrived){
        return Step();
    }

    if (home){
        return at_home(now_ms, screen, quiet_ms);
    }
    m_islands++;
    m_villager.clear();
    m_met = false;
    m_back = false;
    m_confirms = 0;
    go(State::ISLAND, now_ms);
    if (screen.kind != Kind::NOTHING){
        return on_island(now_ms, screen, quiet_ms);
    }
    return m_options.search ? Step() : ask(now_ms, Ask::FIND_VILLAGER);
}


VillagerHunt::Step VillagerHunt::at_home(uint64_t now_ms, const AcScreen& screen, uint64_t quiet_ms){
    m_round++;
    m_tries = 0;
    if (m_options.tickets != 0 && m_tickets >= m_options.tickets){
        return end(End::TICKETS_USED);
    }
    go(State::COUNTER, now_ms);
    return screen.kind == AcScreen::Kind::NOTHING ? Step() : at_counter(now_ms, screen, quiet_ms);
}


VillagerHunt::Step VillagerHunt::on_island(uint64_t now_ms, const AcScreen& screen, uint64_t quiet_ms){
    using Kind = AcScreen::Kind;
    //  Whether the program moves: until it had to ask you.
    const bool moves = m_options.search && m_ask == Ask::NONE;
    const bool arriving = !m_back && now_ms - m_state_since < STILL_ARRIVING_MS;

    if (screen.kind == Kind::DARK){
        if (arriving && !m_met){
            m_walk.clear();
            return Step();
        }
        if (!m_can_leave){
            //  Nobody can have picked the answer to fly home: something else
            //  is dark. The villager can still be one of the list.
            return Step();
        }
        go(State::FLYING_HOME, now_ms);
        m_dark = true;
        return Step();
    }

    if (screen.kind == Kind::NOTHING){
        if (quiet_ms < 800){
            return Step();
        }
        m_presses = 0;
        m_unread_talk = false;
        m_unread_looks = 0;
        if (!moves){
            if (m_met && quiet_ms >= TALK_OVER_MS && m_ask != Ask::GO_TO_WILBUR){
                return ask(now_ms, Ask::GO_TO_WILBUR);
            }
            return m_ask == Ask::NONE ? ask(now_ms, Ask::FIND_VILLAGER) : wait(now_ms);
        }
        if (m_walk.empty()){
            m_walk = m_met ? walk_to_dock() : walk_to_search();
            m_walk_at = 0;
        }
        if (m_walk_at < m_walk.size()){
            return walk(m_walk[m_walk_at++]);
        }
        return ask(now_ms, m_met ? Ask::GO_TO_WILBUR : Ask::NOT_FOUND);
    }

    //  Somebody speaks.
    const PlateVerdict& speaker = screen.speaker;
    Step step;
    switch (speaker.who){
    case PlateName::OTHER:
        if (m_villager != speaker.name){
            m_villagers++;
            m_villager = speaker.name;
        }
        if (!m_met){
            m_met = true;
            m_walk.clear();
        }
        if (!moves){
            return wait(now_ms);
        }
        if (screen.kind == Kind::TALK){
            return press_b();
        }
        if (still_picking(now_ms, screen, step)){
            return step;
        }
        if (m_picked.empty() && m_options.english && ends_the_talk(screen.rows.back())){
            return pick(now_ms, screen.rows.size() - 1, screen);
        }
        return ask(now_ms, Ask::END_THE_TALK, &screen);

    case PlateName::WILBUR:{
        if (screen.kind == Kind::TALK){
            return press_b();
        }
        if (still_picking(now_ms, screen, step)){
            return step;
        }
        if (moves && !m_met){
            //  The program walked into him, and has not looked around yet.
            if (m_picked.empty() && m_options.english && ends_the_talk(screen.rows.back())){
                return pick(now_ms, screen.rows.size() - 1, screen);
            }
            return ask(now_ms, Ask::WILBUR_ANSWERS, &screen);
        }
        const size_t row = find_row(screen.rows, m_options.words.home);
        if (m_picked.empty() && row != NO_ROW){
            m_confirms = 0;
            go(State::WILBUR, now_ms);
            return pick(now_ms, row, screen);
        }
        return ask(now_ms, Ask::WILBUR_ANSWERS, &screen);
    }

    case PlateName::ORVILLE:
        //  He is at the airport only: you flew home without the program.
        return at_home(now_ms, screen, quiet_ms);

    case PlateName::WANTED:
    case PlateName::PERHAPS_WANTED:     //  (next() has ended by then.)
    case PlateName::UNREAD:
        break;
    }

    //  Nobody that is known. Right after the arrival it is still the welcome,
    //  unless somebody has walked: then it can be the villager.
    if (arriving && screen.kind == Kind::TALK && !m_met && m_ask == Ask::NONE && m_walk_at == 0 &&
        m_unread_looks == 0 && now_ms - m_state_since < 15000
    ){
        return press_b();
    }
    m_unread_looks++;
    if (m_unread_looks >= LOOKS_FOR_A_NAME && !m_unread_talk){
        m_unread_talk = true;
        return ask(now_ms, Ask::NAME_NOT_READ);
    }
    return m_ask == Ask::NONE ? Step() : wait(now_ms);
}


VillagerHunt::Step VillagerHunt::with_wilbur(uint64_t now_ms, const AcScreen& screen, uint64_t quiet_ms){
    using Kind = AcScreen::Kind;
    Step step;
    switch (screen.kind){
    case Kind::DARK:
        go(State::FLYING_HOME, now_ms);
        m_dark = true;
        return Step();
    case Kind::NOTHING:
        if (quiet_ms >= TALK_OVER_MS){
            go(State::FLYING_HOME, now_ms);
        }
        return Step();
    case Kind::TALK:
        m_ask = Ask::NONE;
        return press_b();
    case Kind::CHOICE:
        break;
    }
    if (still_picking(now_ms, screen, step)){
        return step;
    }
    if (m_picked.empty() && m_confirms < 2){
        size_t row = find_row(screen.rows, m_options.words.home);
        if (row == NO_ROW && agrees(screen.rows[0])){
            row = 0;
        }
        if (row != NO_ROW){
            m_confirms++;
            return pick(now_ms, row, screen);
        }
    }
    return ask(now_ms, Ask::WILBUR_ANSWERS, &screen);
}



//
//  The program
//

AcVillagerHunter_Descriptor::AcVillagerHunter_Descriptor()
    : SingleSwitchProgramDescriptor(
        "AnimalCrossingNH:VillagerHunter",
        "Animal Crossing NH", "Villager Hunter",
        "",
        "Fly to mystery islands with Nook Miles Tickets, read who lives there, and stop at a villager you want.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        //  You walk to the villager with the controls of the program.
        AllowCommandsWhenRunning::ENABLE_COMMANDS
    )
{}
struct AcVillagerHunter_Descriptor::Stats : public StatsTracker{
    Stats()
        : tickets(m_stats["Tickets"])
        , villagers(m_stats["Villagers"])
        , found(m_stats["Found"])
        , asked(m_stats["Asked you"])
    {
        m_display_order.emplace_back("Tickets");
        m_display_order.emplace_back("Villagers");
        m_display_order.emplace_back("Found");
        m_display_order.emplace_back("Asked you", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& tickets;
    std::atomic<uint64_t>& villagers;
    std::atomic<uint64_t>& found;
    std::atomic<uint64_t>& asked;
};
std::unique_ptr<StatsTracker> AcVillagerHunter_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> AcVillagerHunter_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<AcVillagerHunter>();
}


AcVillagerHunter::AcVillagerHunter()
    : HOW_TO(
        "<b>Before you start:</b> have an empty plot that is not sold yet (without one there is nobody on the "
        "islands), Nook Miles Tickets in your pockets, nothing in your hands and no wet suit on. Stand in front "
        "of Orville in the airport.<br><br>"
        "What the program does: it talks to Orville, flies to a mystery island with a ticket, and reads the name "
        "of the villager who speaks. At a villager of your list it stops, with the talk still open, and sends a "
        "notification. It never invites anybody: you do that. After another villager it flies home as soon as "
        "Wilbur is spoken to, and goes again.<br><br>"
        "What it does not do well: finding the villager. Every island is another one, and nothing on the screen "
        "says where the villager is. So you walk to the villager and back to Wilbur, with the keyboard or the "
        "controller of this page, and the program tells you when. It can also try to walk around itself for "
        "about two minutes, which will often find nobody; then it asks you.<br><br>"
        "Every flight costs one ticket (2,000 Nook Miles), also when nobody is found. When the program sees an "
        "answer it does not know, it picks nothing and asks you.<br><br>"
        "Experimental: not tried on a Switch yet, and made without pictures of the game."
    )
    , WANTED(
        "<b>Villagers you want:</b><br>One name on a line, in the language of the game or in English.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "Raymond"
    )
    , LANGUAGE(
        "<b>Language of the game:</b><br>For a game in Dutch, pick English and fill in the three words below.",
        {
            Language::English, Language::German, Language::French, Language::Spanish,
            Language::Italian, Language::Japanese, Language::ChineseSimplified,
        },
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , TICKETS(
        "<b>Most tickets to use:</b><br>The program stops at home after this many flights. 0 goes on until there "
        "are no tickets left.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 0, 1000
    )
    , FINDER(
        "<b>Who looks for the villager:</b>",
        {
            {Finder::YOU, "you", "You walk"},
            {Finder::PROGRAM, "program", "The program walks around first"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Finder::YOU
    )
    , PATIENCE(
        "<b>Longest wait for you, in minutes:</b><br>When it is your turn and nothing happens for this long, the "
        "program stops.",
        LockMode::LOCK_WHILE_RUNNING,
        30, 1, 600
    )
    , WORDS(
        "<b>For a game in another language than English:</b> a word that stands in the answer you pick, as the "
        "game writes it. Leave these empty for a game in English."
    )
    , WORD_FLY(
        false,
        "<b>To fly (Orville's first question):</b>",
        LockMode::LOCK_WHILE_RUNNING,
        "", "fly"
    )
    , WORD_TICKET(
        false,
        "<b>To use a Nook Miles Ticket:</b><br>Known for all languages of the list above.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "ticket"
    )
    , WORD_HOME(
        false,
        "<b>To go home (Wilbur's question):</b>",
        LockMode::LOCK_WHILE_RUNNING,
        "", "home"
    )
    , NOTIFICATION_FOUND("Villager found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATION_YOUR_TURN("Your turn", true, true, ImageAttachmentMode::JPG, {"Notifs"})
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_FOUND,
        &NOTIFICATION_YOUR_TURN,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(WANTED);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(TICKETS);
    PA_ADD_OPTION(FINDER);
    PA_ADD_OPTION(PATIENCE);
    PA_ADD_STATIC(WORDS);
    PA_ADD_OPTION(WORD_FLY);
    PA_ADD_OPTION(WORD_TICKET);
    PA_ADD_OPTION(WORD_HOME);
    PA_ADD_OPTION(NOTIFICATIONS);
}


namespace{

std::string text_of(const std::vector<std::string>& rows){
    std::string ret;
    for (const std::string& row : rows){
        ret += (ret.empty() ? "\"" : ", \"") + row + "\"";
    }
    return ret;
}

std::string text_of(const AcScreen& screen){
    switch (screen.kind){
    case AcScreen::Kind::NOTHING:   return "no talk";
    case AcScreen::Kind::DARK:      return "a dark or plain screen";
    case AcScreen::Kind::TALK:
    case AcScreen::Kind::CHOICE:
        break;
    }
    std::string ret = "talk";
    if (screen.speaker.who != PlateName::UNREAD){
        ret += " of " + screen.speaker.name;
    }else if (!screen.speaker.name.empty()){
        ret += ", name not known: \"" + screen.speaker.name + "\"";
    }
    if (screen.kind == AcScreen::Kind::CHOICE){
        ret += ", answers: " + text_of(screen.rows);
    }
    return ret;
}

std::string text_of(VillagerHunt::Ask ask, const VillagerHunt& hunt, const AcScreen& screen){
    using Ask = VillagerHunt::Ask;
    switch (ask){
    case Ask::NONE:
        break;
    case Ask::FIND_VILLAGER:
        return "You are on an island. Walk to the villager and talk to them; the program reads the name. If there "
            "is nobody, talk to Wilbur.";
    case Ask::NOT_FOUND:
        return "The program walked around and met nobody. Look for the villager yourself and talk to them, or talk "
            "to Wilbur to fly home.";
    case Ask::NAME_NOT_READ:
        return "The name of who speaks cannot be read. Look for yourself. To go on, end the talk and talk to Wilbur.";
    case Ask::END_THE_TALK:
        return hunt.last_villager() + " is not on your list, but the program does not know these answers: "
            + text_of(screen.rows) + ". End the talk yourself, and talk to Wilbur.";
    case Ask::GO_TO_WILBUR:
        return hunt.last_villager() + " is not on your list. Walk to Wilbur and talk to him; the program does the rest.";
    case Ask::WILBUR_ANSWERS:
        return "The program does not know which of these answers is the one to go home: " + text_of(screen.rows)
            + ". Pick it yourself.";
    case Ask::GO_TO_ORVILLE:
        return "Walk to Orville and talk to him; the program does the rest.";
    case Ask::ORVILLE_ANSWERS:
        return "The program does not know which of these answers to pick: " + text_of(screen.rows)
            + ". Pick to fly with a Nook Miles Ticket yourself.";
    }
    return "";
}

}


void AcVillagerHunter::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    AcVillagerHunter_Descriptor::Stats& stats = env.current_stats<AcVillagerHunter_Descriptor::Stats>();

    const Language language = LANGUAGE;
    const WantedVillagers wanted = read_wanted_villagers(WANTED, language);
    if (!wanted.error.empty()){
        throw UserSetupError(env.logger(), wanted.error);
    }
    std::string names;
    for (size_t villager : wanted.villagers){
        names += (names.empty() ? "" : ", ") + villager_name(villager, language);
    }
    env.log("Looking for: " + names, COLOR_BLUE);

    VillagerHunt::Options options;
    options.words = known_hunt_words(language);
    const std::string fly = WORD_FLY;
    const std::string ticket = WORD_TICKET;
    const std::string home = WORD_HOME;
    options.english = language == Language::English && fly.empty() && ticket.empty() && home.empty();
    if (!fly.empty()){
        options.words.fly = fly;
    }
    if (!ticket.empty()){
        options.words.ticket = ticket;
    }
    if (!home.empty()){
        options.words.home = home;
    }
    if (options.words.fly.empty() || options.words.home.empty()){
        throw UserSetupError(
            env.logger(),
            "For a game in this language the program does not know the answers yet. Fill in a word of the answer to "
            "fly and of the answer to go home, as the game writes them."
        );
    }
    options.tickets = TICKETS;
    options.search = FINDER == Finder::PROGRAM;
    options.patience_ms = (uint64_t)(uint16_t)PATIENCE * 60000;
    VillagerHunt hunt(options);

    using Do = VillagerHunt::Step::Do;
    using End = VillagerHunt::End;
    const WallClock start = current_time();
    std::string last_text;
    std::string last_villager;
    VideoSnapshot picture;
    AcScreen screen;
    VillagerHunt::Step step;
    while (step.what != Do::END){
        context.wait_for(Milliseconds(350));
        picture = env.console.video().snapshot();
        if (!picture){
            continue;
        }
        screen = read_ac_screen(picture, language, wanted.villagers);
        const std::string text = text_of(screen);
        if (text != last_text){
            env.log("Sees: " + text);
            last_text = text;
        }

        step = hunt.next(
            (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(current_time() - start).count(), screen
        );
        stats.tickets = hunt.tickets();
        stats.villagers = hunt.villagers();
        if (hunt.last_villager() != last_villager){
            last_villager = hunt.last_villager();
            if (!last_villager.empty()){
                const bool perhaps = step.what == Do::END && step.end == End::PERHAPS_FOUND;
                env.log("Island " + std::to_string(hunt.islands()) + ": " + (perhaps ? "perhaps " : "") + last_villager, COLOR_PURPLE);
            }
        }

        switch (step.what){
        case Do::LOOK:
        case Do::END:
            break;
        case Do::PRESS_A:
            pbf_press_button(context, BUTTON_A, Milliseconds(80), Milliseconds(400));
            context.wait_for_all_requests();
            break;
        case Do::PRESS_B:
            pbf_press_button(context, BUTTON_B, Milliseconds(80), Milliseconds(250));
            context.wait_for_all_requests();
            break;
        case Do::PICK:
            env.log("Picks: " + (step.row < screen.rows.size() ? screen.rows[step.row] : ""), COLOR_BLUE);
            for (size_t c = 0; c < step.row; c++){
                pbf_press_dpad(context, DPAD_DOWN, Milliseconds(80), Milliseconds(250));
            }
            pbf_press_button(context, BUTTON_A, Milliseconds(80), Milliseconds(500));
            context.wait_for_all_requests();
            break;
        case Do::WALK:
            pbf_move_left_joystick(context, {step.walk.x, step.walk.y}, Milliseconds(step.walk.ms), Milliseconds(100));
            if (step.walk.press_a){
                //  The wait: a talk that begins must be on the screen before the next step.
                pbf_press_button(context, BUTTON_A, Milliseconds(80), Milliseconds(800));
            }
            context.wait_for_all_requests();
            break;
        case Do::ASK:{
            const std::string ask = text_of(step.ask, hunt, screen);
            env.log(ask, COLOR_ORANGE);
            env.console.overlay().add_log(ask, COLOR_ORANGE);
            stats.asked++;
            //  You are there already when you just talked to somebody.
            if (options.search || step.ask != VillagerHunt::Ask::GO_TO_WILBUR){
                send_program_notification(
                    env, NOTIFICATION_YOUR_TURN, COLOR_ORANGE, "Your turn", {{"What to do:", ask}}, "", picture, true
                );
            }
            break;
        }
        }
        env.update_stats();
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
    }

    std::string end;
    switch (step.end){
    case End::FOUND:
    case End::PERHAPS_FOUND:{
        stats.found++;
        env.update_stats();
        end = step.end == End::FOUND
            ? hunt.last_villager() + " is on this island. Go on with the talk yourself to invite them."
            : "This may be " + hunt.last_villager() + ": the name that was read is close to it. Look for yourself. The talk is still open.";
        env.log(end, COLOR_GREEN);
        send_program_notification(
            env, NOTIFICATION_FOUND, COLOR_GREEN, "Villager found", {{"Villager:", end}}, "", picture, true
        );
        break;
    }
    case End::TICKETS_USED:
        end = "Nobody of your list, with " + std::to_string(hunt.tickets()) + " tickets.";
        env.log(end, COLOR_BLUE);
        break;
    case End::NO_TICKET:
        end = "Orville does not offer to use a Nook Miles Ticket any more: there is none left in your pockets.";
        env.log(end, COLOR_BLUE);
        break;
    case End::WAITED_TOO_LONG:
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "It was your turn, and nothing happened for " + std::to_string((uint16_t)PATIENCE) + " minutes.",
            env.console
        );
    case End::STUCK:
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "The program does not get any further. The last it saw: " + text_of(screen) + ".",
            env.console
        );
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, end);
}

void add_villager_hunter_programs(std::vector<PanelEntry>& list){
    list.emplace_back(std::make_unique<AcVillagerHunter_Descriptor>());
}



//
//  Tests
//

namespace{

//  A made-up game: the airport, an island for each ticket, the flights, and
//  somebody who walks when asked. It counts what must never happen.
class MadeUpIslands{
public:
    using Kind = AcScreen::Kind;
    using Do = VillagerHunt::Step::Do;
    using Ask = VillagerHunt::Ask;

    uint32_t tickets = 3;
    std::vector<PlateVerdict> villagers;        //  of the islands, in this order
    size_t walk_to_villager = 9;                //  steps with A until somebody is met; 0: nobody
    bool user_there = true;
    uint64_t user_ms = 20000;               //  until you are there
    bool asks_to_confirm = true;
    bool shows_loading = true;
    bool names_readable = true;
    //  What Wilbur's answer to go home is.
    std::string home = "Let's go home!";
    //  Every so many looks one at the wrong moment: a talk half on the screen.
    uint32_t flicker = 0;
    //  This long after an arrival the screen is dark for a moment (you opened
    //  something, say), and you are still on the island. 0: never.
    uint64_t dark_moment_ms = 0;
    //  You pick Wilbur's answer yourself when you are asked to.
    bool user_picks_home = false;

    uint32_t wrong = 0;             //  picked something nobody wanted
    uint32_t pressed_by_you = 0;    //  a press in a talk that is yours
    std::vector<Ask> asked;
    uint32_t looks = 0;

    AcScreen look(uint64_t now){
        looks++;
        m_now = now;
        run(now);
        AcScreen ret;
        if (!m_scene.empty()){
            ret = m_scene.front().second;
        }else if (m_lines > 0 || !m_rows.empty()){
            ret.kind = m_lines > 0 ? Kind::TALK : Kind::CHOICE;
            ret.speaker = m_speaker;
            if (m_lines == 0){
                ret.rows = m_rows;
            }
        }
        if (flicker != 0 && looks % flicker == 0 && ret.kind == Kind::TALK){
            ret = AcScreen();
        }
        if (!names_readable && ret.speaker.who == PlateName::OTHER){
            ret.speaker = {PlateName::UNREAD, "R ym"};
        }
        return ret;
    }

    void act(const VillagerHunt::Step& step){
        switch (step.what){
        case Do::LOOK:
        case Do::END:
            return;
        case Do::ASK:
            asked.emplace_back(step.ask);
            if (step.ask == Ask::GO_TO_ORVILLE && m_on_island){
                //  He is not here: you go on with what you did.
                return;
            }
            m_user_at = m_now + user_ms;
            m_user_does = step.ask;
            return;
        case Do::PRESS_A:
            press(false, 0);
            return;
        case Do::PRESS_B:
            press(true, 0);
            return;
        case Do::PICK:
            press(false, step.row);
            return;
        case Do::WALK:
            if (busy() || !step.walk.press_a){
                return;
            }
            m_steps++;
            if (!m_on_island){
                if (m_steps >= m_steps_to_orville){
                    talk_to_orville();
                }
            }else if (!m_met){
                if (walk_to_villager != 0 && m_steps >= walk_to_villager){
                    talk_to_villager(false);
                }
            }else if (m_steps >= 12){
                talk_to_wilbur();
            }
            return;
        }
    }

private:
    bool busy() const{
        return !m_scene.empty() || m_lines > 0 || !m_rows.empty();
    }
    void run(uint64_t now){
        if (m_dark_at != 0 && now >= m_dark_at && !busy()){
            m_dark_at = 0;
            m_scene = {{3000, of(Kind::DARK)}};
            m_scene_since = 0;
        }
        while (!m_scene.empty()){
            if (m_scene_since == 0){
                m_scene_since = now;
            }
            if (now - m_scene_since < m_scene.front().first){
                return;
            }
            m_scene.erase(m_scene.begin());
            m_scene_since = now;
        }
        m_scene_since = 0;
        if (m_after_scene != nullptr){
            void (MadeUpIslands::*after)() = m_after_scene;
            m_after_scene = nullptr;
            (this->*after)();
            return;
        }
        if (m_yours && busy() && now >= m_yours_at){
            //  You read the talk, and end it with "So long!".
            m_yours_at = now + 1500;
            if (m_lines > 0){
                m_lines--;
            }else{
                m_rows.clear();
            }
            if (!busy()){
                m_yours = false;
            }
            return;
        }
        if (user_picks_home && m_user_does == Ask::WILBUR_ANSWERS && m_lines == 0 && !m_rows.empty() &&
            m_user_at != 0 && now >= m_user_at
        ){
            m_user_at = 0;
            m_rows.clear();
            picked(1);
            return;
        }
        if (!user_there || busy() || m_user_at == 0 || now < m_user_at){
            return;
        }
        m_user_at = 0;
        switch (m_user_does){
        case Ask::FIND_VILLAGER:
        case Ask::NOT_FOUND:
            talk_to_villager(true);
            break;
        case Ask::GO_TO_ORVILLE:
            talk_to_orville();
            break;
        default:
            if (m_on_island){
                talk_to_wilbur();
            }
            break;
        }
    }
    void say(const PlateVerdict& speaker, int lines, std::vector<std::string> rows, void (MadeUpIslands::*after)(size_t)){
        m_speaker = speaker;
        m_lines = lines;
        m_rows = std::move(rows);
        m_picked = after;
    }
    void press(bool b, size_t row){
        if (!m_scene.empty() || !busy()){
            return;
        }
        if (m_yours){
            pressed_by_you++;
            return;
        }
        if (m_lines > 0){
            m_lines--;
            if (m_lines == 0 && m_rows.empty() && m_picked != nullptr){
                picked(0);
            }
            return;
        }
        //  B takes the last answer.
        const size_t taken = b ? m_rows.size() - 1 : std::min(row, m_rows.size() - 1);
        m_rows.clear();
        picked(taken);
    }
    void picked(size_t row){
        void (MadeUpIslands::*next)(size_t) = m_picked;
        m_picked = nullptr;
        (this->*next)(row);
    }
    void nothing(size_t){}

    void talk_to_orville(){
        m_steps = 0;
        m_user_at = 0;
        say({PlateName::ORVILLE, "Orville"}, 2, {"I wanna fly!", "I want visitors.", "Never mind."}, &MadeUpIslands::orville_1);
    }
    void orville_1(size_t row){
        if (row != 0){
            wrong++;
            return;
        }
        if (tickets > 0){
            say(m_speaker, 1, {"Visit someone's island.", "What's a Nook Miles Ticket?", "Use Nook Miles Ticket.", "Actually, no."}, &MadeUpIslands::orville_2);
        }else{
            say(m_speaker, 1, {"Visit someone's island.", "Actually, no."}, &MadeUpIslands::orville_2);
        }
    }
    void orville_2(size_t row){
        if (tickets == 0 || row != 2){
            wrong++;
            return;
        }
        if (asks_to_confirm){
            say(m_speaker, 1, {"Yes, please!", "On second thought, no."}, &MadeUpIslands::orville_3);
        }else{
            orville_3(0);
        }
    }
    void orville_3(size_t row){
        if (row != 0){
            wrong++;
            return;
        }
        tickets--;
        m_islands++;
        say(m_speaker, 1, {}, &MadeUpIslands::fly_out);
    }
    static AcScreen of(Kind kind){
        AcScreen ret;
        ret.kind = kind;
        return ret;
    }
    void fly(void (MadeUpIslands::*after)()){
        const Kind loading = shows_loading ? Kind::DARK : Kind::NOTHING;
        m_scene = {
            {2000, of(Kind::NOTHING)}, {4000, of(loading)}, {4000, of(Kind::NOTHING)}, {3000, of(loading)},
            {2000, of(Kind::NOTHING)},
        };
        m_scene_since = 0;
        m_after_scene = after;
    }
    void fly_out(size_t){
        fly(&MadeUpIslands::on_island);
    }
    void on_island(){
        m_on_island = true;
        m_met = false;
        m_steps = 0;
        m_dark_at = dark_moment_ms == 0 ? 0 : m_now + dark_moment_ms;
        say({PlateName::WILBUR, "Wilbur"}, 2, {}, &MadeUpIslands::nothing);
    }
    void talk_to_villager(bool yours){
        m_met = true;
        m_steps = 0;
        m_yours = yours;
        m_yours_at = m_now + 4000;
        const PlateVerdict villager = m_islands <= villagers.size()
            ? villagers[m_islands - 1] : PlateVerdict{PlateName::OTHER, "Barold"};
        say(villager, 3, {"You should come to my island!", "What are you doing here?", "So long!"}, &MadeUpIslands::villager_1);
    }
    void villager_1(size_t row){
        if (row != 2){
            wrong++;
        }
    }
    void talk_to_wilbur(){
        m_user_at = 0;
        say({PlateName::WILBUR, "Wilbur"}, 1, {"I want to buy something.", home, "Never mind."}, &MadeUpIslands::wilbur_1);
    }
    void wilbur_1(size_t row){
        if (row != 1){
            wrong++;
            return;
        }
        say(m_speaker, 1, {}, &MadeUpIslands::fly_home);
    }
    void fly_home(size_t){
        fly(&MadeUpIslands::at_home);
    }
    void at_home(){
        m_on_island = false;
        m_dark_at = 0;
        m_steps = 0;
        m_steps_to_orville = 5;
        say({PlateName::ORVILLE, "Orville"}, 2, {}, &MadeUpIslands::nothing);
    }

    uint64_t m_now = 0;
    std::vector<std::pair<uint64_t, AcScreen>> m_scene;
    uint64_t m_scene_since = 0;
    void (MadeUpIslands::*m_after_scene)() = nullptr;

    PlateVerdict m_speaker;
    int m_lines = 0;
    std::vector<std::string> m_rows;
    void (MadeUpIslands::*m_picked)(size_t) = nullptr;
    bool m_yours = false;
    uint64_t m_yours_at = 0;

    bool m_on_island = false;
    bool m_met = false;
    size_t m_islands = 0;
    size_t m_steps = 0;
    size_t m_steps_to_orville = 1;
    uint64_t m_dark_at = 0;
    uint64_t m_user_at = 0;
    Ask m_user_does = Ask::NONE;
};


class Test_VillagerHunter : public UnitTest{
public:
    Test_VillagerHunter()
        : UnitTest("AIPlaysAll::VillagerHunter - what a screen says, and the flights")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += "Wrong: " + what + ". ";
            }
        };
        using Kind = AcScreen::Kind;
        using Ask = VillagerHunt::Ask;
        using End = VillagerHunt::End;
        using Do = VillagerHunt::Step::Do;

        //  The screen.
        const std::vector<size_t> raymond = read_wanted_villagers("Raymond", Language::English).villagers;
        const std::vector<AcLine> talk{
            {"Well now, look at you!", 0.27, 0.77, 0.62, 0.81, true},
            {"What brings you to this island?", 0.27, 0.83, 0.70, 0.87, true},
        };
        const std::vector<AcLine> answers{
            {"Let's go", 0.64, 0.30, 0.71, 0.34, true}, {"home!", 0.74, 0.301, 0.79, 0.341, true},
            {"I need tools.", 0.64, 0.36, 0.76, 0.40, true}, {"Never mind.", 0.645, 0.42, 0.75, 0.46, true},
        };
        auto with = [](std::vector<AcLine> a, const std::vector<AcLine>& b){
            a.insert(a.end(), b.begin(), b.end());
            return a;
        };
        const AcLine plate{"Raymond", 0.20, 0.69, 0.30, 0.73, false};
        const AcLine poster{"DODO AIRLINES", 0.60, 0.20, 0.80, 0.26, false};
        AcScreen screen = arrange_ac_lines(with(talk, {plate, poster}), Language::English, raymond);
        check(screen.kind == Kind::TALK && screen.speaker == PlateVerdict{PlateName::WANTED, "Raymond"} && screen.rows.empty(),
            "a talk with Raymond: " + text_of(screen));
        screen = arrange_ac_lines(with(talk, {{"Wilbur", 0.20, 0.69, 0.30, 0.73, true}}), Language::English, raymond);
        check(screen.kind == Kind::TALK && screen.speaker.who == PlateName::WILBUR, "a plate as light as the paper");
        screen = arrange_ac_lines(with(with(answers, talk), {plate, poster}), Language::English, {});
        check(screen.kind == Kind::CHOICE && screen.speaker.who == PlateName::OTHER &&
            screen.rows == std::vector<std::string>{"Let's go home!", "I need tools.", "Never mind."},
            "three answers: " + text_of(screen));
        check(arrange_ac_lines(answers, Language::English, {}).kind == Kind::NOTHING, "answers without a talk");
        check(arrange_ac_lines({plate, poster}, Language::English, {}).kind == Kind::NOTHING, "a sign, no talk");
        check(arrange_ac_lines(talk, Language::English, {}).speaker.who == PlateName::UNREAD, "a talk without a plate");
        check(arrange_ac_lines({}, Language::English, {}).kind == Kind::NOTHING, "no text");

        //  Drawn: dark, plain, and the paper of a bubble.
        {
            ImageRGB32 picture(1280, 720);
            picture.fill(0xff000000);
            check(ac_screen_is_dark(picture), "a black screen");
            picture.fill(0xff40b0a0);
            check(ac_screen_is_dark(picture), "a plain screen");
            for (size_t y = 0; y < 720; y++){
                for (size_t x = 0; x < 1280; x++){
                    picture.pixel(x, y) = (x / 40 + y / 40) % 2 == 0 ? 0xff306030 : 0xff50a050;
                }
            }
            check(!ac_screen_is_dark(picture) && !ac_talk_is_possible(picture), "grass");
            for (size_t y = 500; y < 700; y++){
                for (size_t x = 230; x < 1050; x++){
                    picture.pixel(x, y) = 0xfffffce9;
                }
            }
            check(!ac_screen_is_dark(picture) && ac_talk_is_possible(picture), "a bubble");
        }

        //  The answers.
        const HuntWords words = known_hunt_words(Language::English);
        check(find_row({"I wanna fly!", "I want visitors."}, words.fly) == 0, "to fly");
        check(find_row({"What's a Nook Miles Ticket?", "Use Nook Mi1es Tlcket"}, words.ticket) == 1, "the ticket, not the question");
        check(find_row({"Visit an island.", "Never mind."}, words.ticket) == NO_ROW, "no ticket");
        check(find_row({"やっぱりいいです", "マイルりょこうけんをつかう"}, known_hunt_words(Language::Japanese).ticket) == 1, "in Japanese");
        check(agrees("Yes, please!") && agrees("Now is good!") && !agrees("No, thanks.") && !agrees("Are you sure?")
            && !agrees("やっぱりやめる"), "yes and no");
        check(ends_the_talk("So long!") && !ends_the_talk("Come live with me!") && !ends_the_talk("Really?"), "the end of a talk");

        //  The walks end, and begin without A next to Wilbur.
        check(walk_to_search().size() > 20 && walk_to_search().size() < 80 && !walk_to_search()[0].press_a, "the search");
        check(walk_to_dock().size() < 60 && walk_to_counter().size() < 60, "the other walks");

        //  The hunt.
        struct Result{
            End end = End::STUCK;
            uint32_t tickets = 0;
            uint32_t islands = 0;
            uint32_t villagers = 0;
            std::string last;
            uint32_t minutes = 0;
        };
        auto play = [](const VillagerHunt::Options& options, MadeUpIslands& game){
            VillagerHunt hunt(options);
            Result ret;
            uint64_t now = 1000;
            for (int c = 0; c < 200000; c++){
                const VillagerHunt::Step step = hunt.next(now, game.look(now));
                if (step.what == Do::END){
                    ret.end = step.end;
                    break;
                }
                game.act(step);
                now += step.what == Do::WALK ? step.walk.ms + 900 : 500;
            }
            ret.tickets = hunt.tickets();
            ret.islands = hunt.islands();
            ret.villagers = hunt.villagers();
            ret.last = hunt.last_villager();
            ret.minutes = (uint32_t)(now / 60000);
            return ret;
        };
        auto count = [](const MadeUpIslands& game, Ask ask){
            return (size_t)std::count(game.asked.begin(), game.asked.end(), ask);
        };
        const PlateVerdict bob{PlateName::OTHER, "Bob"};
        const PlateVerdict mitzi{PlateName::OTHER, "Mitzi"};
        const PlateVerdict wanted{PlateName::WANTED, "Raymond"};
        VillagerHunt::Options you;
        you.words = words;
        VillagerHunt::Options program = you;
        program.search = true;

        for (const VillagerHunt::Options& options : {you, program}){
            const std::string who = options.search ? " (the program walks)" : " (you walk)";
            for (uint32_t variant = 0; variant < 4; variant++){
                MadeUpIslands game;
                game.tickets = 5;
                game.villagers = {bob, mitzi, wanted};
                game.asks_to_confirm = variant != 1;
                game.shows_loading = variant != 2;
                game.flicker = variant == 3 ? 7 : 0;
                const Result result = play(options, game);
                const std::string where = who + ", variant " + std::to_string(variant);
                check(result.end == End::FOUND && result.last == "Raymond", "found on the third island" + where);
                check(result.tickets == 3 && result.islands == 3 && game.tickets == 2, "three tickets" + where + ": " + std::to_string(result.tickets));
                check(result.villagers == 3, "three villagers" + where);
                check(game.wrong == 0, "nothing wrong is picked" + where);
                check(game.pressed_by_you == 0, "your talks are left alone" + where);
                check(count(game, Ask::FIND_VILLAGER) == (options.search ? 0u : 3u), "you are asked once for each island" + where);
            }
            {
                MadeUpIslands game;
                game.tickets = 2;
                const Result result = play(options, game);
                check(result.end == End::NO_TICKET && result.tickets == 2 && game.wrong == 0, "no tickets left" + who);
            }
            {
                MadeUpIslands game;
                game.tickets = 9;
                VillagerHunt::Options few = options;
                few.tickets = 2;
                const Result result = play(few, game);
                check(result.end == End::TICKETS_USED && game.tickets == 7 && game.wrong == 0, "no more tickets than asked" + who);
            }
            for (bool last : {false, true}){
                //  A dark moment on the island is no flight home: who speaks
                //  after it still counts, also with the last ticket.
                MadeUpIslands game;
                game.tickets = 5;
                game.villagers = last ? std::vector<PlateVerdict>{wanted} : std::vector<PlateVerdict>{bob, mitzi, wanted};
                game.dark_moment_ms = 45000;
                game.user_ms = 90000;
                game.walk_to_villager = options.search ? 40 : 0;
                VillagerHunt::Options few = options;
                few.tickets = last ? 1 : 3;
                const Result result = play(few, game);
                const std::string where = who + (last ? ", the last ticket" : "");
                const uint32_t islands = last ? 1 : 3;
                check(result.end == End::FOUND && result.last == "Raymond", "found after a dark moment" + where);
                check(result.islands == islands && result.tickets == islands && result.villagers == islands,
                    "no island is counted twice" + where + ": " + std::to_string(result.islands));
                check(game.wrong == 0 && game.pressed_by_you == 0, "nothing wrong after a dark moment" + where);
                check(count(game, Ask::GO_TO_ORVILLE) == 0 && (options.search || count(game, Ask::FIND_VILLAGER) == islands),
                    "you are not asked again after a dark moment" + where);
            }
            for (bool loading : {true, false}){
                //  You pick the answer to fly home yourself.
                MadeUpIslands game;
                game.tickets = 2;
                game.home = "Take me back, captain!";
                game.user_picks_home = true;
                game.shows_loading = loading;
                const Result result = play(options, game);
                check(result.end == End::NO_TICKET && result.islands == 2 && game.wrong == 0 && count(game, Ask::WILBUR_ANSWERS) == 2,
                    "home without the program" + who + (loading ? "" : ", no loading seen"));
            }
            {
                MadeUpIslands game;
                game.villagers = {{PlateName::PERHAPS_WANTED, "Raymond"}};
                check(play(options, game).end == End::PERHAPS_FOUND && game.wrong == 0, "a name read almost right" + who);
            }
            {
                //  An answer the program does not know.
                MadeUpIslands game;
                game.home = "Take me back, captain!";
                const Result result = play(options, game);
                check(result.end == End::WAITED_TOO_LONG && game.wrong == 0 && count(game, Ask::WILBUR_ANSWERS) >= 1,
                    "unknown answers of Wilbur" + who);
            }
            {
                MadeUpIslands game;
                game.names_readable = false;
                const Result result = play(options, game);
                check(count(game, Ask::NAME_NOT_READ) >= 1 && game.wrong == 0 && game.pressed_by_you == 0,
                    "a name that cannot be read" + who);
                check(options.search ? result.end == End::WAITED_TOO_LONG : result.end == End::NO_TICKET,
                    "the end with names that cannot be read" + who);
            }
            {
                //  You talk to somebody right after the arrival.
                MadeUpIslands game;
                game.names_readable = false;
                game.user_ms = 2500;
                play(options, game);
                check(game.wrong == 0 && game.pressed_by_you == 0, "a quick talk with a name that cannot be read" + who);
            }
        }
        {
            MadeUpIslands game;
            game.walk_to_villager = 0;
            game.villagers = {bob};
            const Result result = play(program, game);
            check(result.end == End::NO_TICKET && count(game, Ask::NOT_FOUND) == 3 && game.wrong == 0 && game.pressed_by_you == 0,
                "nobody is met: you are asked");
        }
        {
            MadeUpIslands game;
            game.user_there = false;
            const Result result = play(you, game);
            check(result.end == End::WAITED_TOO_LONG && result.tickets == 1 && result.minutes >= 30 && result.minutes < 35,
                "nobody is there: " + std::to_string(result.minutes) + " minutes");
        }
        {
            //  Screen by screen: the last thing it does at each.
            const PlateVerdict orville{PlateName::ORVILLE, "Orville"};
            const PlateVerdict wilbur{PlateName::WILBUR, "Wilbur"};
            struct Screens{
                VillagerHunt hunt;
                uint64_t now = 1000;
                VillagerHunt::Step see(const AcScreen& seen, int looks = 2){
                    VillagerHunt::Step step;
                    for (int c = 0; c < looks; c++){
                        const VillagerHunt::Step next = hunt.next(now, seen);
                        if (next.what != Do::LOOK){
                            step = next;
                        }
                        now += 500;
                    }
                    return step;
                }
            };
            auto fly_out = [&](Screens& game){
                game.see({Kind::CHOICE, orville, {"I wanna fly!", "Never mind."}});
                const VillagerHunt::Step step = game.see({Kind::CHOICE, orville, {"Visit an island.", "Use Nook Miles Ticket."}});
                check(step.what == Do::PICK && step.row == 1, "the ticket is picked");
                game.see({}, 8);
                check(game.hunt.tickets() == 1 && game.hunt.islands() == 0, "it flies");
            };

            //  An unknown question while it flies: it only says yes to Orville.
            for (const PlateVerdict& speaker : {orville, wilbur, PlateVerdict{}}){
                Screens game{VillagerHunt(you)};
                fly_out(game);
                const VillagerHunt::Step step = game.see({Kind::CHOICE, speaker, {"You can live with me!", "So long!"}});
                check(speaker == orville ? step.what == Do::PICK && step.row == 0 : step.what == Do::ASK,
                    "a question of " + (speaker.name.empty() ? "somebody" : speaker.name) + " during the flight");
            }

            //  You told Wilbur to wait, and it was dark for a moment: the
            //  program thinks that you are at home, until somebody speaks.
            for (const PlateVerdict& speaker : {wanted, PlateVerdict{PlateName::PERHAPS_WANTED, "Raymond"}, bob, wilbur}){
                for (int quiet : {2, 20}){      //  still in the flight; at the counter
                    Screens game{VillagerHunt(you)};
                    fly_out(game);
                    game.see({Kind::DARK, {}, {}}, 4);
                    game.see({}, 20);
                    check(game.hunt.islands() == 1, "it has arrived");
                    game.see({}, 60);
                    game.see({Kind::CHOICE, wilbur, {"Take me back.", "Never mind."}});
                    game.see({}, 4);
                    game.see({Kind::DARK, {}, {}}, 4);
                    VillagerHunt::Step step = game.see({}, quiet);
                    const std::string where = speaker.name + (quiet == 2 ? ", in the flight" : ", at the counter");
                    if (speaker.who == PlateName::WANTED || speaker.who == PlateName::PERHAPS_WANTED){
                        step = game.see({Kind::TALK, speaker, {}});
                        check(step.what == Do::END && game.hunt.last_villager() == "Raymond" &&
                            step.end == (speaker == wanted ? End::FOUND : End::PERHAPS_FOUND), "somebody of the list: " + where);
                    }else{
                        if (speaker == bob){
                            step = game.see({Kind::TALK, bob, {}});
                            check(step.what == Do::LOOK, "your talk is left alone: " + where);
                            step = game.see({}, 7);
                            check(step.what == Do::ASK && step.ask == Ask::GO_TO_WILBUR, "back to Wilbur: " + where);
                        }
                        step = game.see({Kind::CHOICE, wilbur, {"I need tools.", "Let's go home!", "Never mind."}});
                        check(step.what == Do::PICK && step.row == 1, "home: " + where);
                    }
                    check(game.hunt.islands() == 1 && game.hunt.tickets() == 1, "still the first island: " + where);
                }
            }
        }
        {
            //  In another language the program does not end the talk of a villager.
            MadeUpIslands game;
            VillagerHunt::Options other = program;
            other.english = false;
            const Result result = play(other, game);
            check(count(game, Ask::END_THE_TALK) == 1 && game.wrong == 0 && result.end == End::WAITED_TOO_LONG,
                "answers in another language");
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_VillagerHunter(UnitTestDatabase& database){
    database.add<Test_VillagerHunter>();
}


}
}
