/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: menus and the move guard
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_GameNames.h"
#include "AIPlaysAll_DragonQuestMonsters.h"
#include "AIPlaysAll_PokemonOrreMenu.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

//  A pixel is another one when red, green and blue differ this much together.
constexpr int OTHER_PIXEL = 60;
//  And a line, or the place left of it where a mark can be, when this part of
//  its pixels is. (The red mark is about 0.2 of that place.)
constexpr double OTHER_PART = 0.07;
//  The letters of a text are about 0.05 of its box.
constexpr double OTHER_TEXT_PART = 0.01;
//  The place of the mark: so many times the height of the letters.
constexpr double MARK_ROOM = 1.8;

double center_x(const ImageFloatBox& box){ return box.x + box.width / 2; }
double center_y(const ImageFloatBox& box){ return box.y + box.height / 2; }

//  The same line in two pictures.
bool same_place(const ImageFloatBox& x, const ImageFloatBox& y){
    return std::abs(x.x - y.x) < 0.02 && std::abs(center_y(x) - center_y(y)) < 0.4 * std::max(x.height, y.height);
}

size_t letters_of(const std::string& text){
    size_t ret = 0;
    for (char ch : text){
        ret += (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
    }
    return ret;
}

size_t distance(const std::u32string& x, const std::u32string& y){
    std::vector<size_t> row(y.size() + 1);
    for (size_t c = 0; c < row.size(); c++){
        row[c] = c;
    }
    for (size_t r = 1; r <= x.size(); r++){
        size_t diagonal = row[0];
        row[0] = r;
        for (size_t c = 1; c < row.size(); c++){
            const size_t replaced = diagonal + (x[r - 1] == y[c - 1] ? 0 : 1);
            diagonal = row[c];
            row[c] = std::min({replaced, row[c] + 1, row[c - 1] + 1});
        }
    }
    return row.back();
}

double other_part(const ImageViewRGB32& before, const ImageViewRGB32& now, double x0, double y0, double x1, double y1){
    const double width = (double)std::min(before.width(), now.width());
    const double height = (double)std::min(before.height(), now.height());
    auto pixel = [](double part, double all){ return (size_t)(std::clamp(part, 0.0, 1.0) * all); };
    size_t all = 0;
    size_t other = 0;
    for (size_t y = pixel(y0, height); y < pixel(y1, height); y++){
        for (size_t x = pixel(x0, width); x < pixel(x1, width); x++){
            const uint32_t a = before.pixel(x, y);
            const uint32_t b = now.pixel(x, y);
            int difference = 0;
            for (int shift = 0; shift < 24; shift += 8){
                difference += std::abs((int)((a >> shift) & 0xff) - (int)((b >> shift) & 0xff));
            }
            all++;
            other += difference > OTHER_PIXEL;
        }
    }
    return all == 0 ? 0 : (double)other / (double)all;
}

//  The mark went away from this line, or came to it.
bool looks_different(const ImageViewRGB32& before, const ImageViewRGB32& now, const ImageFloatBox& box){
    //  (The height of the letters, as a part of the width.)
    const double letter = box.height * (double)now.height() / (double)std::max<size_t>(now.width(), 1);
    return
        other_part(before, now, box.x - MARK_ROOM * letter, box.y, box.x - 0.1 * letter, box.y + box.height) > OTHER_PART ||
        other_part(before, now, box.x, box.y, box.x + box.width, box.y + box.height) > OTHER_PART;
}

const std::vector<std::pair<std::string, std::u32string>>& all_moves(){
    static const std::vector<std::pair<std::string, std::u32string>> MOVES = []{
        std::vector<std::pair<std::string, std::u32string>> ret;
        for (size_t c = 0;; c++){
            std::string name = NintendoSwitch::PokemonFRLG::game_move_name(Language::English, c);
            if (name.empty()){
                break;
            }
            std::u32string letters = OCR::normalize_utf32(name);
            ret.emplace_back(std::move(name), std::move(letters));
        }
        return ret;
    }();
    return MOVES;
}

}   //  namespace



bool orre_line_has(const OrreLine& line, const std::string& words){
    return orre_says(line.text, words);
}
bool orre_same_words(const std::string& x, const std::string& y){
    const std::u32string a = OCR::normalize_utf32(x);
    const std::u32string b = OCR::normalize_utf32(y);
    return distance(a, b) <= std::max(a.size(), b.size()) / 6;
}

bool orre_has_word(const std::string& text, std::initializer_list<const char*> words){
    std::string word;
    for (size_t c = 0; c <= text.size(); c++){
        const char ch = c < text.size() ? text[c] : ' ';
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')){
            word += ch;
            continue;
        }
        if (ch == '\''){
            continue;
        }
        if (!word.empty() && std::any_of(words.begin(), words.end(), [&](const char* x){ return orre_same_words(word, x); })){
            return true;
        }
        word.clear();
    }
    return false;
}
bool orre_is_question(const std::string& text){
    return text.find('?') != std::string::npos || (orre_says(text, "YES") && text.find("NO") != std::string::npos);
}
bool orre_never_yes(const std::string& text){
    return orre_is_question(text) && orre_has_word(text, {
        "save", "saved", "saving", "overwrite", "replace", "erase", "delete", "format", "forget", "release", "discard", "toss",
    });
}
bool orre_text_changed(const ImageViewRGB32& before, const ImageViewRGB32& now, const ImageFloatBox& box){
    return other_part(before, now, box.x, box.y, box.x + box.width, box.y + box.height) > OTHER_TEXT_PART;
}


//
//  Where the mark is
//

std::vector<OrreLine> OrreMenu::with_words(const std::vector<OrreLine>& lines){
    std::vector<OrreLine> ret;
    std::copy_if(lines.begin(), lines.end(), std::back_inserter(ret), [](const OrreLine& line){
        return letters_of(line.text) >= 3;
    });
    return ret;
}

OrreMenu::OrreMenu(const std::vector<OrreLine>& lines)
    : m_lines(with_words(lines))
{}

void OrreMenu::pressed(
    OrrePress button, const ImageViewRGB32& before, const ImageViewRGB32& now,
    const std::vector<OrreLine>& lines
){
    const bool once_more = button == m_last_button && m_last_changed;
    m_last_button = button;
    m_last_changed = false;

    const std::vector<OrreLine> old = std::move(m_lines);
    m_lines = with_words(lines);

    //  The lines that say the same in both pictures: an explanation of the line
    //  with the mark is not one of the menu.
    size_t stayed = 0;
    std::vector<ImageFloatBox> changed;
    for (const OrreLine& line : m_lines){
        const auto same = std::find_if(old.begin(), old.end(), [&](const OrreLine& x){
            return same_place(x.box, line.box) && orre_same_words(x.text, line.text);
        });
        if (same == old.end()){
            continue;
        }
        stayed++;
        if (looks_different(before, now, line.box)){
            changed.emplace_back(line.box);
        }
    }
    if (stayed < 2 || 2 * stayed < old.size()){
        //  Another page.
        m_chosen.reset();
        m_changed.clear();
        m_stays_up = m_stays_down = false;
        return;
    }
    if (changed.empty()){
        //  The press did nothing. The one before it did: it is at the end.
        if (once_more && !m_chosen && m_changed.size() == 2){
            m_stays_up |= button == OrrePress::UP;
            m_stays_down |= button == OrrePress::DOWN;
            if (m_stays_up && m_stays_down){
                //  Seen at both ends, with only these two lines: one press that
                //  got lost does not make it wrong.
                const bool first_is_above = center_y(m_changed[0]) < center_y(m_changed[1]);
                m_chosen = m_changed[first_is_above == (button == OrrePress::UP) ? 0 : 1];
            }
        }
        return;
    }
    if (changed.size() != 2){
        m_chosen.reset();
        m_changed.clear();
        m_stays_up = m_stays_down = false;
        return;
    }
    m_last_changed = true;
    if (m_changed.size() == 2 && !(
        (same_place(changed[0], m_changed[0]) && same_place(changed[1], m_changed[1])) ||
        (same_place(changed[0], m_changed[1]) && same_place(changed[1], m_changed[0]))
    )){
        //  Not a list of two.
        m_stays_up = m_stays_down = false;
    }

    if (m_chosen){
        if (same_place(changed[0], *m_chosen)){
            m_chosen = changed[1];
        }else if (same_place(changed[1], *m_chosen)){
            m_chosen = changed[0];
        }else{
            m_chosen.reset();
        }
    }else if (m_changed.size() == 2){
        //  The line that both presses changed is the one between them.
        auto in_last = [&](const ImageFloatBox& box){
            return same_place(box, m_changed[0]) || same_place(box, m_changed[1]);
        };
        const bool first = in_last(changed[0]);
        const bool second = in_last(changed[1]);
        if (first != second){
            m_chosen = first ? changed[1] : changed[0];
        }
    }
    m_changed = std::move(changed);
}

int OrreMenu::chosen() const{
    for (size_t c = 0; m_chosen && c < m_lines.size(); c++){
        if (same_place(m_lines[c].box, *m_chosen)){
            return (int)c;
        }
    }
    return -1;
}

OrrePress OrreMenu::towards(size_t line){
    const int from = chosen();
    if (from < 0){
        //  Two times down shows it in a list, down and to the right in two
        //  columns. (In a list to the right can be another page.)
        static const OrrePress LIST[] = {OrrePress::DOWN, OrrePress::DOWN, OrrePress::UP, OrrePress::UP};
        static const OrrePress COLUMNS[] = {
            OrrePress::DOWN, OrrePress::DOWN, OrrePress::RIGHT, OrrePress::DOWN, OrrePress::LEFT, OrrePress::UP, OrrePress::UP,
        };
        const bool columns = std::any_of(m_lines.begin(), m_lines.end(), [&](const OrreLine& x){
            return std::abs(center_y(x.box) - center_y(m_lines[line].box)) < 0.4 * x.box.height &&
                std::abs(x.box.x - m_lines[line].box.x) > 0.05;
        });
        const size_t search = m_searches++;
        return columns ? COLUMNS[search % std::size(COLUMNS)] : LIST[search % std::size(LIST)];
    }
    const ImageFloatBox& a = m_lines[(size_t)from].box;
    const ImageFloatBox& b = m_lines[line].box;
    if (std::abs(center_y(a) - center_y(b)) > 0.6 * std::max(a.height, b.height)){
        return center_y(a) < center_y(b) ? OrrePress::DOWN : OrrePress::UP;
    }
    return center_x(a) < center_x(b) ? OrrePress::RIGHT : OrrePress::LEFT;
}


//
//  Moves
//

std::string orre_move_in(const std::string& text){
    const std::u32string letters = OCR::normalize_utf32(text);
    if (letters.size() < 3){
        return "";
    }
    const std::pair<std::string, std::u32string>* best = nullptr;
    size_t fewest = 0;
    bool twice = false;
    for (const auto& move : all_moves()){
        const size_t allowed = move.second.size() / 5;
        const size_t longer = std::max(letters.size(), move.second.size()) - std::min(letters.size(), move.second.size());
        if (longer > allowed){
            continue;
        }
        const size_t mistakes = distance(letters, move.second);
        if (mistakes > allowed){
            continue;
        }
        if (best == nullptr || mistakes < fewest){
            best = &move;
            fewest = mistakes;
            twice = false;
        }else if (mistakes == fewest){
            twice = true;
        }
    }
    //  It could be either of two moves: then it is not known.
    return best == nullptr || twice ? "" : best->first;
}

std::vector<size_t> orre_move_list(const std::vector<OrreLine>& lines){
    std::vector<size_t> ret;
    for (size_t c = 0; c < lines.size(); c++){
        if (!orre_move_in(lines[c].text).empty()){
            ret.emplace_back(c);
        }
    }
    if (ret.size() < 4){
        ret.clear();
    }
    return ret;
}


OrreMoveGuard::~OrreMoveGuard() = default;
OrreMoveGuard::OrreMoveGuard(bool learn, std::vector<DqWords> keep)
    : m_learn(learn)
    , m_keep(std::move(keep))
{
    if (!m_learn){
        return;
    }
    //  As the game writes it: "Toxik" is near enough to be a move for
    //  not_a_move(), so it has to be the same move for keeps() too.
    for (DqWords& words : m_keep){
        std::string name = orre_move_in(words.typed);
        if (!name.empty()){
            words.typed = std::move(name);
        }
    }
}

bool OrreMoveGuard::keeps(const std::string& move) const{
    return std::any_of(m_keep.begin(), m_keep.end(), [&](const DqWords& keep){
        return orre_same_words(move, keep.typed);
    });
}

std::string OrreMoveGuard::new_move(const std::string& question){
    const std::u32string letters = OCR::normalize_utf32(question);
    const std::pair<std::string, std::u32string>* best = nullptr;
    for (const auto& move : all_moves()){
        //  ("SWIFT" is in no other text; of "THUNDERBOLT" and "THUNDER" the
        //  longer one is meant.)
        if (letters.find(move.second) != std::u32string::npos &&
            (best == nullptr || move.second.size() > best->second.size())
        ){
            best = &move;
        }
    }
    return best == nullptr ? "" : best->first;
}

bool OrreMoveGuard::wants(const std::string& question) const{
    if (!m_learn){
        return false;
    }
    //  A move that could not be read may be one that was tried before.
    const std::string move = new_move(question);
    return !move.empty() && std::find(m_refused.begin(), m_refused.end(), move) == m_refused.end();
}
std::string OrreMoveGuard::not_a_move() const{
    if (!m_learn){
        return "";
    }
    for (const DqWords& keep : m_keep){
        //  (Those of the Shadow Pokemon are not in the list of names.)
        if (orre_move_in(keep.typed).empty() && !orre_says(keep.typed, "SHADOW")){
            return keep.typed;
        }
    }
    return "";
}
void OrreMoveGuard::did_not_work(const std::string& question){
    m_refused.emplace_back(new_move(question));
}

int OrreMoveGuard::expendable(const std::vector<OrreLine>& lines, const std::string& question) const{
    const std::vector<size_t> moves = orre_move_list(lines);
    if (moves.empty()){
        return -1;
    }
    //  A line between them that is not a move that is known: maybe one that was
    //  read wrong. Then nothing is certain. (One above or below them is only
    //  never chosen.)
    const ImageFloatBox& first = lines[moves.front()].box;
    double top = first.y;
    double bottom = first.y;
    for (size_t c : moves){
        top = std::min(top, lines[c].box.y);
        bottom = std::max(bottom, lines[c].box.y);
    }
    for (const OrreLine& line : lines){
        const bool between = line.box.y > top && line.box.y < bottom;
        const bool in_column = std::any_of(moves.begin(), moves.end(), [&](size_t c){
            return std::abs(lines[c].box.x - line.box.x) < 0.02;
        });
        if (between && in_column && letters_of(line.text) >= 3 && orre_move_in(line.text).empty()){
            return -1;
        }
    }
    for (size_t c : moves){
        const std::string move = orre_move_in(lines[c].text);
        if (!keeps(move) && move != new_move(question)){
            return (int)c;
        }
    }
    return -1;
}

bool OrreMoveGuard::names_a_kept_move(const std::string& text, const std::string& question) const{
    return std::any_of(m_keep.begin(), m_keep.end(), [&](const DqWords& keep){
        return orre_says(text, keep.typed) && !orre_same_words(new_move(question), keep.typed);
    });
}



//
//  Tests
//

namespace{

//  A menu with a red mark left of a line, or with a lighter line.
struct MadeUpMenu{
    std::vector<std::string> names;
    size_t columns = 1;
    bool lighter = false;       //  Instead of the mark.
    bool explains = false;      //  A line at the bottom about the one that is chosen.
    bool around = false;        //  From the last one to the first.
    size_t cursor = 0;

    ImageFloatBox place(size_t index) const{
        return ImageFloatBox(
            0.20 + 0.35 * (double)(index % columns), 0.20 + 0.08 * (double)(index / columns),
            0.02 * (double)names[index].size(), 0.05
        );
    }
    static void paint(ImageRGB32& image, const ImageFloatBox& box, uint32_t color){
        for (size_t y = (size_t)(box.y * 480); y < (size_t)((box.y + box.height) * 480); y++){
            for (size_t x = (size_t)(box.x * 640); x < (size_t)((box.x + box.width) * 640); x++){
                image.pixel(x, y) = color;
            }
        }
    }
    ImageRGB32 picture() const{
        ImageRGB32 image(640, 480);
        image.fill(0xff304050);
        for (size_t c = 0; c < names.size(); c++){
            const ImageFloatBox box = place(c);
            paint(image, box, lighter && c == cursor ? 0xffe0e0a0 : 0xff607080);
            if (!lighter && c == cursor){
                paint(image, ImageFloatBox(box.x - 0.035, box.y + 0.01, 0.02, 0.03), 0xffc03020);
            }
        }
        return image;
    }
    std::vector<OrreLine> lines() const{
        std::vector<OrreLine> ret;
        for (size_t c = 0; c < names.size(); c++){
            ret.emplace_back(OrreLine{names[c], place(c)});
            //  Next to it, and not a line of its own.
            ret.emplace_back(OrreLine{"x" + std::to_string(c), ImageFloatBox(0.90, place(c).y, 0.04, 0.05)});
        }
        if (explains){
            ret.emplace_back(OrreLine{"This is " + names[cursor] + " number " + std::to_string(cursor), ImageFloatBox(0.1, 0.9, 0.5, 0.05)});
        }
        return ret;
    }
    void press(OrrePress button){
        const size_t last = names.size() - 1;
        switch (button){
        case OrrePress::DOWN:
            if (cursor + columns <= last) cursor += columns; else if (around) cursor %= columns;
            break;
        case OrrePress::UP:
            if (cursor >= columns) cursor -= columns; else if (around) cursor = last - (last - cursor) % columns;
            break;
        case OrrePress::RIGHT:
            if (cursor % columns + 1 < columns && cursor < last) cursor++;
            break;
        case OrrePress::LEFT:
            if (cursor % columns > 0) cursor--;
            break;
        default:
            break;
        }
    }
};

class Test_PokemonOrre_Menu : public UnitTest{
public:
    Test_PokemonOrre_Menu()
        : UnitTest("AIPlaysAll::PokemonOrre - the mark of a menu that nobody has seen before")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  Two texts, as short white lines in a dark box.
        auto text = [](size_t letters, size_t shifted){
            ImageRGB32 image(640, 480);
            image.fill(0xff203040);
            for (size_t c = 0; c < letters; c++){
                MadeUpMenu::paint(image, ImageFloatBox(0.1 + 0.03 * (double)c + 0.01 * (double)(c % 3 * shifted), 0.8, 0.008, 0.06), 0xffffffff);
            }
            return image;
        };
        const ImageFloatBox box(0.01, 0.75, 0.98, 0.2);
        check(!orre_text_changed(text(16, 0), text(16, 0), box), "the same text");
        check(orre_text_changed(text(16, 0), text(16, 1), box), "another text of the same length");
        check(orre_text_changed(text(16, 0), text(0, 0), box), "the text is gone");
        check(orre_text_changed(text(0, 0), text(16, 0), box), "a text came");

        const std::vector<std::string> bag{"POKE BALL", "GREAT BALL", "ULTRA BALL", "MASTER BALL", "CANCEL"};
        const std::vector<std::string> party{"UMBREON", "ESPEON", "MAKUHITA", "BAYLEEF", "SKIPLOOM", "YANMA"};
        for (int kind = 0; kind < 16; kind++){
            MadeUpMenu made_up;
            made_up.columns = kind % 2 == 0 ? 1 : 2;
            made_up.names = made_up.columns == 1 ? bag : party;
            made_up.lighter = kind / 2 % 2 == 1;
            made_up.explains = kind / 4 % 2 == 1;
            made_up.around = kind / 8 % 2 == 1;
            for (size_t from = 0; from < made_up.names.size(); from++){
                for (size_t to = 0; to < made_up.names.size(); to++){
                    MadeUpMenu game = made_up;
                    game.cursor = from;
                    OrreMenu menu(game.lines());
                    int presses = 0;
                    for (; presses < 25; presses++){
                        size_t line = 0;
                        while (line < menu.lines().size() && menu.lines()[line].text != game.names[to]){
                            line++;
                        }
                        if (menu.chosen() >= 0 && (size_t)menu.chosen() == line){
                            break;
                        }
                        const ImageRGB32 before = game.picture();
                        const OrrePress button = menu.towards(line);
                        game.press(button);
                        menu.pressed(button, before, game.picture(), game.lines());
                    }
                    check(
                        presses < 25 && game.cursor == to,
                        "menu " + std::to_string(kind) + ", from " + game.names[from] + " to " + game.names[to] + ": on "
                            + game.names[game.cursor] + " after " + std::to_string(presses)
                    );
                }
            }
        }

        //  Two lines: both change every time. Which one has the mark is only known
        //  when it stays at the ends, and not when it goes around.
        for (int kind = 0; kind < 4; kind++){
            for (size_t to = 0; to < 2; to++){
                MadeUpMenu two;
                two.names = {"NEW GAME", "CONTINUE"};
                two.cursor = (size_t)kind % 2;
                two.around = kind / 2 == 1;
                OrreMenu menu(two.lines());
                int presses = 0;
                for (; presses < 12 && menu.chosen() != (int)to; presses++){
                    const ImageRGB32 before = two.picture();
                    const OrrePress button = menu.towards(to);
                    two.press(button);
                    menu.pressed(button, before, two.picture(), two.lines());
                    check(menu.chosen() < 0 || (size_t)menu.chosen() == two.cursor, "two lines: the wrong one");
                }
                if (two.around){
                    //  And after all the presses it is where it was.
                    check(menu.chosen() < 0 && two.cursor == (size_t)kind % 2, "of two lines that go around it is not known");
                }else{
                    check(two.cursor == to && presses <= 8, "of two lines: " + std::to_string(presses) + " presses");
                }
            }
        }

        //  Everything changes: another menu.
        MadeUpMenu first;
        first.names = bag;
        MadeUpMenu second;
        second.names = party;
        OrreMenu other(first.lines());
        other.pressed(OrrePress::DOWN, first.picture(), second.picture(), second.lines());
        check(other.chosen() == -1 && other.lines().size() == party.size(), "another menu begins again");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


class Test_PokemonOrre_MoveGuard : public UnitTest{
public:
    Test_PokemonOrre_MoveGuard()
        : UnitTest("AIPlaysAll::PokemonOrre - a move that has to stay is never forgotten")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        auto list = [](const std::vector<std::string>& texts){
            std::vector<OrreLine> ret;
            for (size_t c = 0; c < texts.size(); c++){
                ret.emplace_back(OrreLine{texts[c], ImageFloatBox(0.3, 0.2 + 0.1 * (double)c, 0.2, 0.05)});
            }
            return ret;
        };

        check(orre_move_in("SHADOW BALL") == orre_move_in("SHAD0W BALL") && !orre_move_in("SHADOW BALL").empty(), "a wrong letter");
        check(orre_move_in("FAKE OUT") == orre_move_in("Fake Out") && !orre_move_in("FAKE OUT").empty(), "capitals");
        check(orre_move_in("SUMMARY").empty() && orre_move_in("CANCEL").empty() && orre_move_in("PP 10/15").empty(), "not a move");

        const std::string question = "Delete a move to make\nroom for THUNDERBOLT?\nYES\nNO";
        check(OrreMoveGuard::new_move(question) == orre_move_in("THUNDERBOLT"), "the new move: " + OrreMoveGuard::new_move(question));

        const OrreMoveGuard never(false, {});
        check(!never.wants(question), "without the option the answer is no");

        OrreMoveGuard guard(true, split_words("Surf, Ice Beam"));
        check(guard.wants(question), "with it, it looks");
        check(!guard.wants("Delete a move to make\nroom for xxxxx?"), "not for a move that could not be read");
        check(guard.keeps("SURF") && guard.keeps("ICE BEAM") && !guard.keeps("ICY WIND") && !guard.keeps("TACKLE"), "what has to stay");

        check(guard.expendable(list({"SURF", "TACKLE", "GROWL", "ICE BEAM"}), question) == 1, "the first one that may go");
        check(guard.expendable(list({"SURF", "ICE BEAM", "TACKLE", "BITE", "THUNDERBOLT"}), question) == 2, "with the new move in the list");
        check(guard.expendable(list({"SURF", "ICE BEAM", "THUNDERBOLT", "BITE"}), question) == 3, "never the new move");
        check(guard.expendable(list({"SURF", "ICE BEAM", "SURF", "ICE BEAM"}), question) == -1, "all of them have to stay");
        check(guard.expendable(list({"TACKLE", "GROWL", "BITE"}), question) == -1, "only three of them were read");
        check(guard.expendable(list({"TACKLE", "GRxxWLzz", "BITE", "SURF", "THUNDERBOLT"}), question) == -1, "one of them was read wrong");

        check(guard.names_a_kept_move("Is it OK to forget SURF?", question), "the game asks about SURF");
        check(!guard.names_a_kept_move("Is it OK to forget TACKLE?", question), "TACKLE may go");

        check(orre_never_yes("Would you like to save the game?") && orre_never_yes("Is it OK to\noverwrite it?"), "about the save");
        check(orre_never_yes("YES\nNO\nWould you like to save"), "a question that is not all there yet");
        check(!orre_never_yes("KEV saved the game.") && !orre_never_yes("Are you ready to battle?"), "not about the save");

        for (const auto& [typed, move] : {
            std::pair<const char*, const char*>
            {"Toxik", "TOXIC"},
            {"Earthquaek", "EARTHQUAKE"},
            {"Thunderbotl", "THUNDERBOLT"},
        }){
            const OrreMoveGuard mistyped(true, split_words(typed));
            check(
                !mistyped.not_a_move().empty() || (
                    mistyped.keeps(move) &&
                    mistyped.expendable(list({move, "SURF", "GROWL", "BITE"}), "Delete a move to make\nroom for TACKLE?") == 1 &&
                    mistyped.names_a_kept_move("Is it OK to forget " + std::string(move) + "?", "Delete a move to make\nroom for TACKLE?")
                ),
                std::string(typed) + " is taken for a move, and is not kept"
            );
        }
        check(guard.not_a_move().empty(), "all of them are moves");
        check(OrreMoveGuard(true, split_words("Surf, Shadow Rush, solar beam")).not_a_move().empty(), "a shadow move, and another way to write one");
        check(OrreMoveGuard(true, split_words("Surf, Ice Baem")).not_a_move() == "Ice Baem", "a typing mistake");
        check(OrreMoveGuard(false, split_words("Surf, Ice Baem")).not_a_move().empty(), "that does no harm when nothing is forgotten");

        guard.did_not_work(question);
        check(!guard.wants(question), "not twice for the same move");
        check(guard.wants("Delete a move to make\nroom for THUNDER?"), "another move is another question");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}   //  namespace


void add_tests_PokemonOrreMenu(UnitTestDatabase& database){
    database.add<Test_PokemonOrre_Menu>();
    database.add<Test_PokemonOrre_MoveGuard>();
}



}
}
