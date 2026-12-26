/*  AIPlaysAll Phone Game: how a game on the phone is played by its words
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "AIPlaysAll_PhoneGamePlayer.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PhoneGame{


namespace{

//  A window that stays, however often it is answered, is not answered for ever.
const int MOST_IN_A_ROW = 8;
//  Nor are all of them together, without a screen in between that has none.
const int MOST_ANSWERS = 40;
//  One that only has to be waited for (a download), two seconds at a time: half an hour.
const int MOST_WAITS = 900;

double middle_value(const QImage& picture, const QRect& box, double (*value)(QRgb)){
    const QRect area = box.intersected(picture.rect());
    if (area.isEmpty()){
        return 0;
    }
    std::vector<double> values;
    const int step_x = std::max(1, area.width() / 64);
    const int step_y = std::max(1, area.height() / 32);
    for (int y = area.top(); y <= area.bottom(); y += step_y){
        for (int x = area.left(); x <= area.right(); x += step_x){
            values.push_back(value(picture.pixel(x, y)));
        }
    }
    const auto middle = values.begin() + (std::ptrdiff_t)(values.size() / 2);
    std::nth_element(values.begin(), middle, values.end());
    return *middle;
}

}


double lightness(const QImage& picture, const QRect& box){
    return middle_value(picture, box, [](QRgb pixel){
        return (0.299 * qRed(pixel) + 0.587 * qGreen(pixel) + 0.114 * qBlue(pixel)) / 255.;
    });
}

double blueness(const QImage& picture, const QRect& box){
    return middle_value(picture, box, [](QRgb pixel){
        return (qBlue(pixel) - qRed(pixel)) / 255.;
    });
}

void play_program(const std::function<void()>& what){
    try{
        what();
    }catch (const GameStopped& stopped){
        throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, stopped.why.toStdString());
    }catch (const PartFailed& failed){
        throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, failed.why.toStdString());
    }
}


Player::Player(Host& host, std::vector<Window> windows, QStringList yes_words, QStringList no_words)
    : m_host(host)
    , m_windows(std::move(windows))
    , m_yes(std::move(yes_words))
    , m_no(std::move(no_words))
{}

void Player::say(const QString& text, Color color){
    m_host.log(text, color);
}

bool Player::press(const Screen& screen, const QStringList& words, const Area& area, Match match, int wait_msec){
    const std::optional<Found> found = screen.find_any(words, area, match);
    if (!found){
        return false;
    }
    m_host.tap(*found);
    m_host.wait(wait_msec);
    return true;
}

bool Player::agree(const Screen& screen){
    return press(screen, m_yes);
}

bool Player::decline(const Screen& screen){
    if (!press(screen, m_no)){
        m_host.back();
        m_host.wait(1200);
    }
    return true;
}

void Player::count_answer(const Screen& screen){
    if (++m_answers > MOST_ANSWERS){
        m_host.keep_picture(screen.picture(), "window after window");
        throw GameStopped{"The game keeps showing windows, whatever is answered. Look at the phone, and press Start again."};
    }
}

bool Player::answer(const Screen& screen){
    m_waiting = false;
    if (answer_own(screen)){
        count_answer(screen);
        return true;
    }
    for (const Window& window : m_windows){
        const bool here = std::all_of(window.words.begin(), window.words.end(), [&](const char* words){
            return screen.says(words);
        });
        if (!here){
            continue;
        }
        m_in_a_row = m_last_window == &window ? m_in_a_row + 1 : 1;
        m_last_window = &window;
        if (window.answer == Answer::STOP){
            m_host.keep_picture(screen.picture(), window.words.front());
            throw GameStopped{window.say};
        }
        if (m_in_a_row > (window.answer == Answer::WAIT ? MOST_WAITS : MOST_IN_A_ROW)){
            m_host.keep_picture(screen.picture(), window.words.front());
            throw GameStopped{QString("The game keeps showing the same window (%1). Look at the phone, and press Start again.").arg(window.say)};
        }
        if (m_in_a_row == 1){
            say(window.say);
        }
        Answer reply = window.answer;
        if (reply == Answer::YES && costs_money(screen)){
            say("That would cost something: the answer is no.", COLOR_ORANGE);
            reply = Answer::NO;
        }
        if (reply != Answer::WAIT){
            count_answer(screen);
        }
        switch (reply){
        case Answer::YES:
            if (!(window.button != nullptr ? press(screen, {window.button}) : agree(screen))){
                //  The button is not there yet (a window that still opens), or has no words that could be read.
                m_host.wait(1000);
            }
            break;
        case Answer::NO:
            //  (The button of a window that is agreed to is not the one that says no.)
            if (window.answer != Answer::NO || window.button == nullptr || !press(screen, {window.button})){
                (void)decline(screen);
            }
            break;
        case Answer::TAP:
            m_gifts += m_in_a_row == 1 ? 1 : 0;
            m_host.tap(beside(screen));
            m_host.wait(1200);
            break;
        case Answer::BACK:
            m_host.back();
            m_host.wait(1200);
            break;
        case Answer::WAIT:
        case Answer::STOP:
            m_waiting = true;
            m_host.wait(2000);
            break;
        }
        return true;
    }
    m_last_window = nullptr;
    m_in_a_row = 0;
    m_answers = 0;
    return false;
}

Screen Player::look(){
    for (;;){
        const double from = m_host.now();
        Screen screen = m_host.look();
        if (!answer(screen)){
            return screen;
        }
        if (m_waiting){
            m_waited += m_host.now() - from;
        }
    }
}

std::optional<Screen> Player::look_for(double seconds, const std::function<bool(const Screen&)>& seen, int every_msec){
    const double end = m_host.now() - m_waited + seconds;
    for (;;){
        Screen screen = look();
        if (seen(screen)){
            return screen;
        }
        if (m_host.now() - m_waited >= end){
            return std::nullopt;
        }
        m_host.wait(every_msec);
    }
}

bool Player::part(const QString& name, const std::function<void()>& what){
    say(name + ".", COLOR_BLUE);
    try{
        what();
        return true;
    }catch (const PartFailed& failed){
        say(name + ": " + failed.why, COLOR_ORANGE);
        m_host.keep_picture(m_host.picture(), name);
        return false;
    }
}


}
}
}
