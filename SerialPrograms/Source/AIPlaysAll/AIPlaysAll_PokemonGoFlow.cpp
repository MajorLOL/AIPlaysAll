/*  AIPlaysAll Pokemon GO Flow (the walk around a fight of the Pokémon GO bot)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See the header.  The numbers, the order of the things that are looked at and the words of the log lines are those of
 *  gamebot.py (_settled, button_label, _battle_to_map, battle_open_menu, battle_run); where Python does something in an
 *  expression (an `or`, a walrus) that has a reading of the screen in it, the port does it in the same order, because the
 *  checks hold it to the order of what was read.
 *
 */

#include <algorithm>
#include <cmath>
#include <set>
#include <opencv2/imgproc.hpp>
#include <QRegularExpression>
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoCards.h"
#include "AIPlaysAll_PokemonGoLock.h"
#include "AIPlaysAll_PokemonGoParty.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Flow{

namespace{

const int REF_W = Loop::REF_W;
const int REF_H = Loop::REF_H;

const int BATTLE_NAV_STEPS = 20;            //  screens looked at on the way to the party screen
const double BATTLE_NAV_SECONDS = 240;      //  ... and the most time that may take
const int FIGHT_AGAIN = 6;                  //  a fight that the fight loop let go of is taken up again at most this often
const int COLLECT_TAPS = 6;                 //  gold COLLECT tiles of a Battle screen with a grey BATTLE button tapped at most
const int CLAIM_TAPS = 4;                   //  the claim button of the Battle screen is tapped this often at most
const int CLAIM_STEPS = 14;                 //  screens looked at after it (the rank-up and its rewards) ...
const double CLAIM_SECONDS = 150;           //  ... and the most time that may take
const char* const CLAIM_NOT[] = {"SHOP", "BUY", "COIN", "SHARE", "EXCHANGE", "PREMIUM", "PASS", "PURCHASE"};   //  buttons never tapped there
const double CLAIM_TAP_ON[2] = {0.5, 0.30}; //  where a screen with nothing to tap on it is tapped to go on (tap to continue)
const double HOME_SCROLL[3][2] = {{0.70, 0.56}, {0.64, 0.48}, {0.78, 0.62}};
const int HOME_SCROLL_MS = 900;
const int HOME_TAPS = 4;                    //  the BATTLE button is tapped this often at most
const int POPUP_TAPS = 4;                   //  pop-ups on the way tapped away at most
const double WELCOME_BUTTON[2] = {0.5, 0.916};  //  where LET'S GO! is when the button itself is not seen
const double BAG_FULL_CLOSE[2] = {0.5, 0.912};  //  the round X under 'Your Item Bag is full!' (6 December 2026, Fold3)
const double PARTY_EXIT[2] = {0.104, 0.0955};   //  the round button with the door at the top left of the party screen: back to the map
const int HATCH_TAPS = 10;                  //  an egg hatches ('Oh?'): the middle of the screen is tapped this often at most ...
const double HATCH_EVERY = 2.5;             //  ... this many seconds apart, until the page of the new Pokémon (closed with BACK) or the map
const int HATCH_SEEN = 2;                   //  the hatching is gone through this often at most in one walk to the battles
const int OTHERS_BACK = 3;                  //  a screen that is not known and that came after a tap: BACK when it is still there at this look
const int WAKES = 2;                        //  a game that dimmed itself (nothing was touched for minutes) is woken this often at most in one walk
const int LEAGUES_PARTY = 2;                //  the leagues are asked for and a party screen is there at this many looks: a set is going on in that league
const int PARTY_SWAPS = 6;                  //  Pokémon that may not take part in the league, or are too weak for it, are changed this often at most
const int PARTY_SWAPS_WEAK = 3;             //  ... of which a weak one may need so many: the change, another try, and the weak one back
const double PARTY_SWAP_SECONDS = 10;       //  the look at the party after it (the time of the change itself does not count for the walk)
const double PARTY_SURE_SECONDS = 1.0;      //  a weak Pokémon: its CP is read again so much later
const Point MENU_BTN = {884, 1985};         //  Poké Ball button on the map -> main menu
const double TH_CLASS = 0.5;                //  minimal certainty of the screen classifier

//  A position as fractions of the screen -> canvas pixels.
Point frac_xy(double fx, double fy){
    return Point{(int)(fx * REF_W), (int)(fy * REF_H)};
}
Point frac_xy(const Vision::Spot& p){
    return frac_xy(p.x, p.y);
}

//  Vision::wide_buttons() with a button that has a white line around the inside of its edge (CLAIM REWARDS! of SEASON
//  RESULTS) made whole again: that line cuts it into an upper and a lower strip of the same width, close above each other.
//  Those two become one button (lowest first, as before).
const double FRAME_X = 0.01;                //  two strips of one framed button: the same left and right ends ...
const double FRAME_GAP = 0.03;              //  ... at most this far apart
std::vector<Vision::Button> framed_buttons(std::vector<Vision::Button> buttons){
    std::stable_sort(buttons.begin(), buttons.end(), [](const Vision::Button& a, const Vision::Button& b){ return a.y0 < b.y0; });
    std::vector<Vision::Button> out;
    for (const Vision::Button& b : buttons){
        if (!out.empty()){
            Vision::Button& last = out.back();
            if (last.color == b.color && std::abs(last.x0 - b.x0) <= FRAME_X && std::abs(last.x1 - b.x1) <= FRAME_X
                && b.y0 - last.y1 >= 0.0 && b.y0 - last.y1 <= FRAME_GAP){
                last.y1 = b.y1;
                continue;
            }
        }
        out.push_back(b);
    }
    std::stable_sort(out.begin(), out.end(), [](const Vision::Button& a, const Vision::Button& b){ return a.y1 > b.y1; });
    return out;
}

bool claim_not(const QString& text){
    for (const char* bad : CLAIM_NOT){
        if (text.contains(QLatin1String(bad))){
            return true;
        }
    }
    return false;
}

//  Answer 'Do you want to exit Pokémon GO?' with CANCEL.
void cancel_exit(Host& host, const Nav::Lines& lines){
    for (const Nav::Line& line : lines){
        for (const Nav::Word& w : line.words){
            if (Nav::like(w.text, "CANCEL", 0.8)){
                host.tap(w.x, w.y);
                return;
            }
        }
    }
    host.back();
}

QString battle_kind(Host& host, const cv::Mat& shot, const Nav::Lines& lines){
    const bool on_map = host.on_map(shot);
    return Nav::screen_kind(lines, on_map, host.league(), (double)shot.rows / 2208);
}

QString spot_text(const Spot& s){
    return QString("(%1, %2)").arg(s.first).arg(s.second);
}

}   //  namespace


QString Host::button_label(const cv::Mat& img, const Vision::Button& button){
    return Flow::button_label(*this, img, button);
}

Loop::Result Host::fight(const std::vector<Battle::Mon>& team, const std::vector<Point>& use_spots){
    return Loop::fight_battle(*this, team, use_spots);
}


//  ---- what is looked at

bool screen_changed(const cv::Mat& a, const cv::Mat& b, double share){
    cv::Mat sa;
    cv::Mat sb;
    cv::resize(a, sa, cv::Size(221, 276), 0, 0, cv::INTER_AREA);
    cv::resize(b, sb, cv::Size(221, 276), 0, 0, cv::INTER_AREA);
    long long count = 0;
    for (int y = 0; y < sa.rows; y++){
        for (int x = 0; x < sa.cols; x++){
            int largest = 0;
            for (int c = 0; c < sa.channels(); c++){
                const int d = std::abs((int)sa.ptr<uchar>(y)[x * sa.channels() + c] - (int)sb.ptr<uchar>(y)[x * sb.channels() + c]);
                largest = std::max(largest, d);
            }
            if (largest > 25){
                count++;
            }
        }
    }
    return (double)count / ((double)sa.rows * sa.cols) >= share;
}

cv::Mat settled(Host& host, double first_wait){
    host.sleep(first_wait);
    double t0 = host.wall();
    cv::Mat prev = host.screenshot();
    for (int i = 0; i < 3; i++){
        host.sleep(std::max(1.0 - (host.wall() - t0), 0.0));
        t0 = host.wall();
        const cv::Mat cur = host.screenshot();
        if (!screen_changed(prev, cur, 0.01)){
            return cur;
        }
        prev = cur;
    }
    return prev;
}

cv::Mat label_picture(const cv::Mat& img, const Vision::Button& button){
    const int h = img.rows;
    const int w = img.cols;
    const int y0 = (int)(std::max(button.y0 - 0.012, 0.0) * h);
    const int y1 = (int)(std::min(button.y1 + 0.012, 1.0) * h);
    const int x0 = (int)(button.x0 * w);
    const int x1 = (int)(button.x1 * w);
    const int rows = y1 - y0;
    const int cols = x1 - x0;
    if (rows < 8 || cols <= 0){
        return cv::Mat();
    }
    const cv::Mat crop = img(cv::Rect(x0, y0, cols, rows));
    const double f = 110.0 / rows;      //  (letters of 40 to 60 px: what tesseract reads best)
    cv::Mat resized;
    cv::resize(crop, resized, cv::Size(), f, f, f > 1 ? cv::INTER_CUBIC : cv::INTER_AREA);
    const int ch = resized.rows;
    const int cw = resized.cols;
    std::vector<cv::Mat> channels;
    cv::split(resized, channels);
    cv::Mat darkest = channels[0];
    for (size_t c = 1; c < channels.size(); c++){
        cv::min(darkest, channels[c], darkest);
    }
    cv::Mat top;
    cv::morphologyEx(darkest, top, cv::MORPH_TOPHAT, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(31, 31)));
    //  The label is in the middle of the button (lower down in one that is cut off by the lower edge of the screen).
    const bool cut = button.y1 >= 0.985;
    const int zone_y0 = (int)((cut ? 0.30 : 0.24) * ch);
    const int zone_y1 = (int)((cut ? 0.98 : 0.80) * ch);
    const int zone_x0 = (int)(0.08 * cw);
    const int zone_x1 = (int)(0.92 * cw);
    const cv::Mat zone = top(cv::Rect(zone_x0, zone_y0, zone_x1 - zone_x0, zone_y1 - zone_y0)).clone();
    cv::Mat values = zone.reshape(1, (int)zone.total());
    cv::Mat unused;
    const double otsu = cv::threshold(values, unused, 0, 255, cv::THRESH_BINARY + cv::THRESH_OTSU);
    const double thr = std::max(otsu, 18.0);
    cv::Mat text(ch, cw, CV_8UC1, cv::Scalar(255));
    for (int y = zone_y0; y < zone_y1; y++){
        for (int x = zone_x0; x < zone_x1; x++){
            if ((double)top.at<uchar>(y, x) > thr){
                text.at<uchar>(y, x) = 0;
            }
        }
    }
    cv::Mat padded;
    cv::copyMakeBorder(text, padded, 16, 16, 16, 16, cv::BORDER_CONSTANT, cv::Scalar(255));
    return padded;
}

int cp_in(const QString& text){
    static const QRegularExpression number("^[^0-9/|\\\\]{0,5}(?=.*[0-9])([0-9/]{2,4})$");
    return number.match(QString(text).remove(' ')).captured(1).replace('/', '7').toInt();
}

int cut_out_cp(Loop::Host& host, const cv::Mat& cut, int whole){
    const int digits = cut.empty() ? 0 : cp_in(host.digits_line(cut));
    const int line = cut.empty() ? 0 : cp_in(host.ocr_line(cut));
    if (digits < 10 && line < 10){
        return whole >= 10 ? whole : 0;
    }
    if (digits < 10 || line < 10 || digits == line){
        return std::max(digits, line);
    }
    return whole == digits || whole == line ? whole : 0;
}

namespace{

//  What the CP above one tile of the party is read as when only that is looked at, its dark letters made black on white: x of the column, y of the row.
std::optional<QString> party_tile_text(Host& host, const cv::Mat& shot, int cx, int y){
    const int h = shot.rows;
    const int w = shot.cols;
    const int x0 = std::max((int)(cx - Nav::PARTY_CP_BOX[0] * w), 0);
    const int x1 = std::min((int)(cx + Nav::PARTY_CP_BOX[1] * w), w);
    const int y0 = std::max((int)(y - Nav::PARTY_CP_BOX[2] * h), 0);
    const int y1 = std::min((int)(y + Nav::PARTY_CP_BOX[3] * h), h);
    if (x1 - x0 < 2 || y1 - y0 < 2){
        return std::nullopt;
    }
    cv::Mat gray;
    cv::cvtColor(shot(cv::Rect(x0, y0, x1 - x0, y1 - y0)), gray, cv::COLOR_BGR2GRAY);
    cv::Mat dark;
    cv::threshold(gray, dark, Nav::PARTY_TILE_DARK, 255, cv::THRESH_BINARY);
    cv::Mat padded;
    cv::copyMakeBorder(dark, padded, 20, 20, 20, 20, cv::BORDER_CONSTANT, cv::Scalar(255));
    return host.ocr_line(padded, 1);
}

//  gamebot._party_missing_cps(): the CP numbers of the party screen with the ones the reading of the whole screen left out read again,
//  each from its own tile (Nav::party_missing_columns(), Nav::party_tile_cp()): from left to right.
std::vector<Nav::PartyCp> party_missing_cps(Host& host, const cv::Mat& shot, const std::vector<Nav::PartyCp>& cps){
    const int w = shot.cols;
    std::vector<Nav::PartyCp> out = cps;
    int y = 0;
    if (!cps.empty()){
        y = cps[0].y;
        for (const Nav::PartyCp& c : cps){
            y = std::min(y, c.y);
        }
    }
    for (const int cx : Nav::party_missing_columns(cps, w)){
        const std::optional<QString> read = party_tile_text(host, shot, cx, y);
        if (!read.has_value()){
            continue;
        }
        const QString& text = *read;
        const std::optional<int> cp = Nav::party_tile_cp(text);
        host.log(QString("battle: no CP was read above the tile at x %1 with the others - its own tile says ").arg(cx)
                 + (cp.has_value() ? QString("CP %1").arg(*cp) : "nothing ('" + text + "')"));
        if (cp.has_value()){
            out.push_back(Nav::PartyCp{*cp, cx, y});
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const Nav::PartyCp& a, const Nav::PartyCp& b){ return a.x < b.x; });
    return out;
}

//  Is the CP of this Pokémon of the party what was read?  'I498' is read as 498, and a Pokémon of CP 1498 would be thrown out for it (24 December 2026).
//  So it is read once more from a new picture, with the others (at the full size, the walk reads a smaller picture) and alone; when alone nothing is
//  read, the two pictures decide.
bool party_cp_sure(Host& host, const std::vector<Nav::PartyCp>& cps, int slot){
    host.sleep(PARTY_SURE_SECONDS);
    const cv::Mat shot = host.screenshot();
    const auto of_slot = [&](const std::vector<Nav::PartyCp>& all) -> std::optional<Nav::PartyCp>{
        for (const Nav::PartyCp& cp : all){
            if (Party::column_of(cp, shot.cols) == slot){
                return cp;
            }
        }
        return std::nullopt;
    };
    const std::optional<Nav::PartyCp> first = of_slot(cps);
    const std::optional<Nav::PartyCp> second = of_slot(Nav::party_cps(host.ocr_lines(shot, shot.rows / 2, std::nullopt), shot.rows));
    if (!first.has_value()){
        return false;
    }
    const std::optional<int> alone = Nav::party_tile_cp(party_tile_text(host, shot, first->x, first->y).value_or(QString()));
    const bool sure = second.has_value() ? second->cp == first->cp && alone.value_or(first->cp) == first->cp : alone == first->cp;
    if (!sure){
        host.log(QString("battle: Pokémon %1 of the party was read as CP %2, then as %3 with the others and %4 alone - it stays").arg(slot + 1).arg(first->cp)
            .arg(second.has_value() ? QString("CP %1").arg(second->cp) : QString("nothing"), alone.has_value() ? QString("CP %1").arg(*alone) : QString("nothing")));
    }
    return sure;
}

//  gamebot._party_tiles(): a name of the party screen that the band of the three left out, read again from its own tile (Nav::party_tile_name()).
QString party_tile(Host& host, const cv::Mat& shot, const Nav::PartyCp& c, int y){
    const int h = shot.rows;
    const int w = shot.cols;
    const int x0 = std::max((int)(c.x - Nav::PARTY_NAME_X * w), 0);
    const int x1 = std::min((int)(c.x + Nav::PARTY_NAME_X * w), w);
    const int y0 = std::min(y + (int)(Nav::PARTY_TILE_NAME[0] * h), h);
    const int y1 = std::min(y + (int)(Nav::PARTY_TILE_NAME[1] * h), h);
    if (x1 - x0 < 2 || y1 - y0 < 2){
        return QString();
    }
    cv::Mat gray;
    cv::cvtColor(shot(cv::Rect(x0, y0, x1 - x0, y1 - y0)), gray, cv::COLOR_BGR2GRAY);
    cv::Mat dark;
    cv::threshold(gray, dark, Nav::PARTY_TILE_DARK, 255, cv::THRESH_BINARY);
    cv::Mat padded;
    cv::copyMakeBorder(dark, padded, 20, 20, 20, 20, cv::BORDER_CONSTANT, cv::Scalar(255));
    const QString text = host.ocr_line(padded, 2);
    const QString name = Nav::party_tile_name(text);
    host.log(QString("battle: the name under CP %1 was not read with the others - its own tile says ").arg(c.cp)
             + (name.isEmpty() ? "nothing ('" + text + "')" : "'" + name + "'"));
    return name;
}

}   //  namespace

QString button_label(Loop::Host& host, const cv::Mat& img, const Vision::Button& button){
    const cv::Mat picture = label_picture(img, button);
    if (picture.empty()){
        return QString();
    }
    return host.ocr_line(picture, 1).toUpper();
}


//  ---- the walk

//  hatch_egg(): 'Oh?' on the screen, an egg hatches.  It goes on with taps, not with BACK: tap the middle of the screen until the page of
//  the new Pokémon is there (closed with BACK) or the map.  True when the hatching is over.
bool hatch_egg(Host& host){
    host.log("egg: an egg hatches ('Oh?') - tapping the screen until the Pokémon is there");
    for (int i = 0; i < HATCH_TAPS; i++){
        const Point middle = frac_xy(0.5, 0.5);
        host.tap(middle.x, middle.y);
        host.sleep(HATCH_EVERY);
        host.beat();
        const cv::Mat shot = host.screenshot();
        if (host.on_map(shot)){
            host.log(QString("egg: hatched after %1 tap(s) - the map is back").arg(i + 1));
            return true;
        }
        if (Nav::hatched_page(host.ocr_lines(shot, 100, std::nullopt, 0.6))){
            host.log(QString("egg: hatched after %1 tap(s) - closing the page of the new Pokémon with BACK").arg(i + 1));
            host.back();
            host.sleep(2.0);
            return true;
        }
    }
    host.log(QString("egg: still hatching after %1 taps").arg(HATCH_TAPS));
    return false;
}

bool to_map(Host& host, bool leaving_setup, bool* fight){
    bool setup = leaving_setup;                         //  'Exit the Trainer Battle?' is about a league screen, not about a fight
    int yes_taps = 0;
    int others = 0;                                     //  looks at a screen that is not known
    int parties = 0;                                    //  looks at the party screen
    bool hatch_tried = false;
    int wakes = 0;
    for (int i = 0; i < 10; i++){
        cv::Mat shot = host.screenshot();
        if (wakes < WAKES && Lock::is_dimmed(shot)){    //  (a game that dimmed itself takes no taps; the black between two screens is gone at the next look)
            wakes++;
            host.sleep(1);
            shot = Lock::unlock_game(host, host.screenshot());
        }
        if (host.on_map(shot)){
            return true;
        }
        if (fight != nullptr && Loop::fight_on_picture(host, shot)){
            *fight = true;
            return false;
        }
        const Nav::Lines lines = host.ocr_lines(shot, 100, std::nullopt, 0.6);
        const QString kind = battle_kind(host, shot, lines);
        host.beat();
        setup = setup || (fight != nullptr && (kind == "party" || kind == "league"));
        if (kind == "exit"){
            cancel_exit(host, lines);
        }else if (kind == "exit_battle"){
            const Nav::ExitSpots spots = Nav::exit_battle_spots(lines, (double)shot.rows / 2208);
            if (setup && yes_taps < 3){
                yes_taps++;
                host.log("battle: leaving the league screens - answering YES to 'Exit the Trainer Battle?' "
                         "(no battle was started), at " + spot_text(spots.yes));
                host.tap(spots.yes.first, spots.yes.second);
            }else if (spots.has_no){
                host.tap(spots.no.first, spots.no.second);
            }else{
                host.back();
            }
        }else if (kind == "menu"){
            host.tap(MENU_BTN.x, MENU_BTN.y);           //  the X of the main menu
        }else if (kind == "other" && Nav::hatching(lines) && !hatch_tried){
            hatch_tried = true;                         //  (an egg hatches: BACK does not end that; tapped through once)
            (void)hatch_egg(host);
        }else if (kind == "party" && ++parties >= 2){   //  (BACK did nothing there, ten times: 23 December 2026)
            const Point door = frac_xy(PARTY_EXIT[0], PARTY_EXIT[1]);
            host.tap(door.x, door.y);
        }else if (kind == "other" && Cards::close_card(host, shot, lines, ++others >= 2)){
            //  (a card that BACK does not close was tapped away)
        }else{
            host.back();
        }
        host.sleep(2.5);
    }
    return host.on_map(host.screenshot());
}

Info open_menu(Host& host, bool restart, bool stay, bool leagues_only, const std::function<bool(const Info&)>& may_change, Swaps* tried_before, LastFight last){
    const QString league = host.league();
    Info info;
    const QStringList names = host.team_names();
    const double t0 = host.monotonic();
    int taps_map = 0;
    int taps_home = 0;
    int taps_league = 0;
    std::optional<std::vector<Spot>> menu_spots;
    int others = 0;
    cv::Mat other_shot;                         //  the last screen that was not known
    bool tapped = last == LastFight::NO_RESULT; //  (an attack of a fight that is still on looks like a screen that is not known: no BACK at once)
    bool in_setup = false;                      //  a screen of the menus was seen in this walk, which starts no fight: none is going on
    int yes_taps = 0;                           //  YES to 'Exit the Trainer Battle?' of a league screen
    struct Claim{                               //  the claim button and what follows it
        int taps = 0;
        double since = 0.0;
        int steps = 0;
        int idle = 0;
        int catching = 0;
    } claim;
    int collect_taps = 0;                       //  the gold COLLECT tiles of the rewards of a set
    int collect_catch = 0;
    int scroll_down = 0;                        //  how often the Battle screen was scrolled
    int scroll_up = 0;
    int popups = 0;                             //  pop-ups that were tapped away
    int hatches = 0;                            //  eggs that hatched on the way
    int wakes = 0;                              //  how often the dimmed game was woken
    int swaps = 0;                              //  Pokémon of the party that were changed for another one
    double swap_seconds = 0;                    //  ... and the time that took
    Swaps tried_here;
    Swaps& tried = tried_before != nullptr ? *tried_before : tried_here;
    int league_party = 0;                       //  looks at a party screen when the leagues were asked for
    int max_steps = BATTLE_NAV_STEPS;
    double max_seconds = BATTLE_NAV_SECONDS;
    int step = -1;

    //  A screen that came after the claim button (the rank-up, its rewards): tap what takes it further.
    //  True when the walk has to stop here (info says why).
    auto after_claim = [&](const cv::Mat& shot, const Nav::Lines& lines, double k) -> bool{
        claim.steps++;
        if (claim.steps <= 8){
            host.save_picture(QString("g_battle_claim_%1.png").arg(claim.steps), shot);
        }
        const std::vector<Vision::Button> buttons = Vision::wide_buttons(shot);
        const std::pair<QString, double> screen = host.screen_class(shot);
        if (screen.first == "encounterScreen" && screen.second >= TH_CLASS && buttons.empty() && !Nav::battle_words(lines)){
            claim.catching++;                   //  a Pokémon to catch as a reward (seen twice: no flicker)
            if (claim.catching >= 2){
                info.why = "a Pokémon to catch came up after the claim (a reward)";
                info.leave = true;
                return true;
            }
            return false;
        }
        claim.catching = 0;
        if (claim.steps > CLAIM_STEPS || host.monotonic() - claim.since > CLAIM_SECONDS){
            info.why = "the screens after the claim did not come to an end (see debug/g_battle_claim_*.png)";
            info.leave = true;
            return true;
        }
        std::optional<Point> spot;
        QString what;
        for (const Vision::Button& b : buttons){    //  a green or orange button: CLAIM, OK, NEXT ... (lowest first)
            const QString text = host.button_label(shot, b);
            if (Nav::keep_off_label(text) || claim_not(text)){
                host.log("battle: claiming: not tapping the button '" + text + "'");
                continue;
            }
            spot = frac_xy(Vision::button_spot(b));
            what = "the " + b.color + " button '" + (text.isEmpty() ? QString("label not read") : text) + "'";
            break;
        }
        if (!spot.has_value()){
            const std::vector<Nav::NextWord> words = Nav::next_words(lines, k);
            if (!words.empty()){
                spot = Point{words[0].x, words[0].y};
                what = "'" + words[0].text + "'";
            }
        }
        if (!spot.has_value()){
            claim.idle++;                       //  an animation, or a screen that goes on with a tap anywhere
            if (claim.idle < 2){
                return false;
            }
            spot = frac_xy(CLAIM_TAP_ON[0], CLAIM_TAP_ON[1]);
            what = "the screen (nothing to tap is seen on it)";
        }
        claim.idle = 0;
        host.log(QString("battle: claiming: tapping %1 at (%2, %3)").arg(what).arg(spot->x).arg(spot->y));
        host.tap(spot->x, spot->y);
        return false;
    };

    //  A screen the bot does not know, with a green button: (x, y, label) when that button may be tapped.  It may when its label
    //  says that it only takes the screen further (LET'S GO!, OK, CONTINUE, NEXT BATTLE ...), or when the label is not read and
    //  the button is where NEXT BATTLE is on a result screen.  Never when the label says something else that is read (USE THIS
    //  PARTY, YES, JOIN ...) or when the screen is about buying, leaving or giving something away.
    struct Popup{
        Point at;
        QString text;
    };
    auto popup_button = [&](const cv::Mat& shot, const Nav::Lines& lines) -> std::optional<Popup>{
        if (!Nav::danger_words(lines).isEmpty()){
            return std::nullopt;
        }
        const std::vector<Vision::Button> buttons = framed_buttons(Vision::wide_buttons(shot));
        std::vector<Vision::Button> green;
        for (const Vision::Button& b : buttons){
            if (b.color == "green"){
                green.push_back(b);
            }
        }
        if (green.empty()){                     //  (not found as a button, but the place of NEXT BATTLE is green)
            for (const Vision::Button& b : buttons){
                if (b.color != "orange"){       //  (SEASON RESULTS: CLAIM REWARDS! in orange - only tapped when its
                    continue;                   //   label is read and goes on)
                }
                const QString text = host.button_label(shot, b);
                if (Nav::go_on_label(text) && !Nav::keep_off_label(text) && !claim_not(text)){
                    return Popup{frac_xy(Vision::button_spot(b)), text};
                }
            }
            if (Vision::result_button(shot)){
                return Popup{frac_xy(Vision::TAP_NEXT[0], Vision::TAP_NEXT[1]), "label not read"};
            }
            if (Vision::done_button(shot) && (!Nav::result_word(Loop::result_words(host, shot)).isEmpty() || !Nav::result_kind(lines).isEmpty())){
                return Popup{frac_xy(Vision::TAP_DONE[0], Vision::TAP_DONE[1]), "the check mark of the result screen"};   //  (no NEXT BATTLE there)
            }
            return std::nullopt;
        }
        const QString text = host.button_label(shot, green[0]);
        if (Nav::keep_off_label(text) || claim_not(text)){
            return std::nullopt;
        }
        const Point at = frac_xy(Vision::button_spot(green[0]));
        if (Nav::go_on_label(text)){
            return Popup{at, text};
        }
        if (Vision::result_button(shot) && green[0].y0 < Vision::TAP_NEXT[1] && Vision::TAP_NEXT[1] < green[0].y1){
            return Popup{at, (text.isEmpty() ? QString("label not read") : text) + ", where NEXT BATTLE is"};
        }
        return std::nullopt;
    };

    //  What is done when the walk is over, whatever way it ended.
    auto finally_do = [&](){
        if ((info.ok && stay) || info.fight){
            //  (the caller starts the fight from the party screen, or fights the one that is on the screen)
        }else if (info.leave){
            host.log("battle: the screen is left as it is (no BACK: that could throw a reward away)");
        }else if (!to_map(host, in_setup || last == LastFight::RESULT, stay ? &info.fight : nullptr)){
            if (info.fight){
                //  (it was still behind 'Exit the Trainer Battle?': no restart, that would give it up)
            }else if (restart){
                host.log("battle: could not get back to the map - restarting the game");
                host.restart_game();
            }else{
                host.log("battle: could not get back to the map - the normal bot takes over");
            }
        }
    };

    try{
        for (;;){
            step++;
            if (step >= max_steps){
                info.why = "too many steps";
                break;
            }
            if (host.stop() || host.monotonic() - t0 - swap_seconds > max_seconds){
                info.why = "stopped or out of time";
                break;
            }
            cv::Mat shot = settled(host, step == 0 ? 1.0 : 1.8);
            if (wakes < WAKES && Lock::is_dimmed(shot)){    //  (a game that dimmed itself takes no taps)
                wakes++;
                shot = Lock::unlock_game(host, shot);
            }
            const bool map_now = host.on_map(shot);
            //  A fight that is still going on: no menu is to be found here.  Before 24 December 2026 it was "a screen that is not known",
            //  read for twenty seconds and answered with BACK, five times over, while nobody fought.
            if (stay && !map_now && Loop::fight_on_picture(host, shot)){
                info.why = "a fight is on the screen";
                info.fight = true;
                break;
            }
            const Nav::Lines lines = map_now ? Nav::Lines() : host.ocr_lines(shot, 100, std::nullopt, 0.6);     //  (the map needs no reading)
            const QString kind = battle_kind(host, shot, lines);
            if (kind != "party"){                           //  (the party screen gets its own picture below)
                host.save_picture(QString("g_battle_s%1.png").arg(step), shot);
            }
            if (kind == "other" && Nav::hatching(lines)){  //  an egg hatches ('Oh?'): tapped through, then on as before
                hatches++;
                if (hatches > HATCH_SEEN){
                    info.why = "an egg hatches ('Oh?') and the screen does not go on";
                    break;
                }
                max_steps += 1;
                max_seconds += HATCH_TAPS * HATCH_EVERY;
                (void)hatch_egg(host);
                continue;
            }
            if (collect_taps != 0 && kind != "home" && kind != "party" && kind != "league" && kind != "map" && claim.since == 0.0){
                //  a reward tile was collected and something else is on the screen: a Pokémon to catch (the rewards of a set can be
                //  an encounter, 22 November) - leave it as it is, BACK would run away
                const std::pair<QString, double> screen = host.screen_class(shot);
                if (screen.first == "encounterScreen" && screen.second >= TH_CLASS && !Nav::battle_words(lines)){
                    collect_catch++;
                    if (collect_catch >= 2){
                        host.save_picture("g_battle_reward_catch.png", shot);
                        info.why = "a Pokémon to catch came up as a reward of the set";
                        info.leave = true;
                        info.catch_reward = true;
                        break;
                    }
                    continue;
                }
            }
            host.log(QString("battle: step %1: screen is %2 (%3)").arg(step).arg(kind, Nav::reads(lines, 90)));
            host.beat();
            const double k = (double)shot.rows / 2208;
            if (kind == "party" || kind == "league" || kind == "home" || kind == "menu" || kind == "welcome"){
                in_setup = true;
            }
            if (leagues_only && kind == "league"){
                info.leagues = Nav::read_leagues(lines, shot.cols);
                host.save_picture("g_leagues.png", shot);
                if (!info.leagues.empty()){
                    info.ok = true;
                    QStringList parts;
                    for (const auto& league_cp : info.leagues){
                        parts << QString("%1 (max CP %2)").arg(league_cp.first).arg(league_cp.second);
                    }
                    host.log("leagues: " + parts.join(", "));
                }else{
                    info.why = "the leagues on the list were not read (see debug/g_leagues.png)";
                }
                break;
            }
            if (leagues_only && kind == "party"){           //  (the game went to a party screen by itself: back)
                if (++league_party >= LEAGUES_PARTY){       //  (BACK does nothing there: twenty times, and to_map() leaves by the door)
                    info.why = "a set of battles is going on in a league: the game shows its party screen in place of the leagues";
                    break;
                }
                host.back();
                continue;
            }
            if (kind == "party"){
                info.ok = true;
                info.title = Nav::party_title(lines, k);
                info.members = Nav::party_members(lines, names);
                info.use_spots = Nav::party_use_spots(lines, k);
                const std::vector<Nav::PartyCp> cps = party_missing_cps(host, shot, Nav::party_cps(lines, shot.rows));
                info.seen.clear();                  //  (nothing stays of the look before one of them was changed)
                info.tiles.assign(cps.empty() ? 0 : 3, Battle::PartyTile());
                if (!cps.empty()){                  //  (the names under the CP: a band of their own, see there)
                    int y = cps[0].y;
                    for (const Nav::PartyCp& c : cps){
                        y = std::min(y, c.y);
                    }
                    const int h = shot.rows;
                    //  (by their place, not by their CP: two of a party can have the same one, Oricorio and Doublade both 1497)
                    std::vector<Nav::PartyCp> places = cps;
                    for (size_t i = 0; i < places.size(); i++){
                        places[i].cp = (int)i;
                    }
                    const std::vector<std::pair<QString, int>> named = Nav::party_names(places,
                        host.ocr_lines(shot, y + (int)(Nav::PARTY_NAMES[0] * h), y + (int)(Nav::PARTY_NAMES[1] * h)), shot.cols);
                    for (size_t i = 0; i < std::min<size_t>(cps.size(), 3); i++){
                        Battle::PartyTile& tile = info.tiles[cps.size() < 3 ? (size_t)Party::column_of(cps[i], shot.cols) : i];
                        tile = Battle::PartyTile{QString(), cps[i].cp};
                        for (const std::pair<QString, int>& one : named){
                            if (one.second == (int)i){
                                tile.name = one.first;
                            }
                        }
                        if (tile.name.isEmpty()){
                            tile.name = party_tile(host, shot, cps[i], y);
                        }
                        if (!tile.name.isEmpty()){
                            info.seen.emplace_back(tile.name, tile.cp);
                        }
                    }
                }
                host.save_picture("g_battle_party.png", shot);
                const bool off = may_change && Party::use_off(shot);
                const auto change = [&](std::optional<int> weak) -> QString{
                    const double began = host.monotonic();
                    const QString why = Party::swap_out(host, shot, lines, cps, info.seen, tried, weak);
                    swap_seconds += host.monotonic() - began;
                    swaps++;
                    max_steps++;
                    max_seconds += PARTY_SWAP_SECONDS;
                    return why;
                };
                if (may_change && !off){
                    tried.back.reset();                 //  (the game takes the one that was put in for a weak one)
                }
                //  One far under the limit loses the battle for the other two: looked at once.  Only in a cup, where the game makes the party: in the
                //  open leagues a Sableye of CP 1180 can be the player's own choice.
                if (may_change && !off && !tried.no_weak && swaps + PARTY_SWAPS_WEAK <= PARTY_SWAPS && Party::is_cup(lines, shot.rows, tried.league)){
                    const std::optional<int> weak = Party::weak_slot(cps, shot.cols, Party::cap_of(lines), tried.weak);
                    if (weak.has_value() && may_change(info) && party_cp_sure(host, cps, *weak)){
                        const QString why = change(weak);
                        if (!why.isEmpty()){
                            host.log("battle: it stays in the party: " + why);
                        }
                        tapped = true;
                        info.ok = false;
                        continue;
                    }
                }
                if (off && may_change(info)){           //  (a cup that does not take every type: a tap on the pale button does nothing)
                    const QString why = swaps < PARTY_SWAPS ? change(std::nullopt) : QString("%1 others did not help").arg(swaps);
                    if (why.isEmpty()){
                        tapped = true;
                        info.ok = false;
                        continue;
                    }
                    info.ok = false;
                    info.why = "the game does not take this party in this league (USE THIS PARTY is pale) and no other Pokémon could be chosen: " + why
                        + " - choose a party of Pokémon that may take part on the phone";
                }
                break;
            }
            if (kind == "map"){
                taps_map++;
                if (taps_map > 3){
                    info.why = "the main menu does not stay open";
                    break;
                }
                host.tap(MENU_BTN.x, MENU_BTN.y);
                tapped = true;
            }else if (kind == "menu"){
                if (!menu_spots.has_value()){
                    menu_spots = Nav::menu_battle_spots(lines, k);
                    if (menu_spots->empty()){
                        host.save_picture("g_battle_menu.png", shot);
                        info.why = "the BATTLE tile is not in the main menu (see debug/g_battle_menu.png)";
                        break;
                    }
                }
                if (menu_spots->empty()){
                    info.why = "tapped every spot of the BATTLE tile and the Battle screen did not open";
                    break;
                }
                const Spot spot = menu_spots->front();
                menu_spots->erase(menu_spots->begin());
                host.log(QString("battle: tapping BATTLE in the main menu at (%1, %2)").arg(spot.first).arg(spot.second));
                host.tap(spot.first, spot.second);
                tapped = true;
            }else if (kind == "welcome"){                   //  'Welcome to the GO Battle League' (a new season): LET'S GO!
                popups++;
                if (popups > POPUP_TAPS){
                    info.why = "the pop-up 'Welcome to the GO Battle League' does not go away";
                    break;
                }
                std::vector<Vision::Button> green;
                for (const Vision::Button& b : Vision::wide_buttons(shot)){
                    if (b.color == "green"){
                        green.push_back(b);
                    }
                }
                const Point at = !green.empty() ? frac_xy(Vision::button_spot(green[0])) : frac_xy(WELCOME_BUTTON[0], WELCOME_BUTTON[1]);
                host.log(QString("battle: 'Welcome to the GO Battle League' - tapping LET'S GO! at (%1, %2)").arg(at.x).arg(at.y)
                         + (!green.empty() ? QString() : QString(" (the button was not seen: its usual place)")));
                host.save_picture("g_battle_welcome.png", shot);
                host.tap(at.x, at.y);
                tapped = true;
            }else if (kind == "home" && Nav::max_battles_today(lines)){
                //  'You've reached the maximum number of battles for today.' (22 November, after the third set)
                host.save_picture("g_battle_home.png", shot);
                info.why = "the game says: the maximum number of battles for today is reached";
                info.done_today = true;
                break;
            }else if (kind == "home"){
                std::optional<Vision::Button> button = Vision::home_button(shot);       //  orange: claim first; green: BATTLE; none: not in view
                if (!button.has_value() && Vision::home_button_off(shot)){
                    //  The BATTLE button is grey.  First the rewards of the last set have to be collected: the gold tiles with
                    //  COLLECT under them (22 November: two of them); after them the game asks to claim a new rank (the orange
                    //  button, see above), and then a new set starts with a green BATTLE button.  Grey with nothing to collect:
                    //  no set is left today.
                    std::vector<Spot> tiles = Nav::collect_spots(lines, shot.rows);
                    if (tiles.empty()){
                        for (const Vision::Spot& tile : Vision::gold_tiles(shot)){
                            tiles.push_back(Spot{(int)(tile.x * shot.cols), (int)(tile.y * shot.rows)});
                        }
                    }
                    if (!tiles.empty() && collect_taps < COLLECT_TAPS){
                        collect_taps++;
                        host.log(QString("battle: the BATTLE button is grey - collecting a reward first (COLLECT at (%1, %2))")
                                 .arg(tiles[0].first).arg(tiles[0].second));
                        host.save_picture(QString("g_battle_collect_%1.png").arg(collect_taps), shot);
                        host.tap(tiles[0].first, tiles[0].second);
                        tapped = true;
                        continue;
                    }
                    host.save_picture("g_battle_home.png", shot);
                    info.why = "the BATTLE button is grey - the battles of today are done";
                    info.done_today = true;
                    break;
                }
                QString label = Nav::claim_label(lines, k);
                if ((button.has_value() && button->color == "orange") || !label.isEmpty()){
                    claim.taps++;                   //  something has to be claimed before the next battle
                    if (claim.taps > CLAIM_TAPS){
                        info.why = QString("the claim button of the Battle screen was tapped %1 times and is still there").arg(CLAIM_TAPS);
                        break;
                    }
                    Point at;
                    if (button.has_value() && button->color == "orange"){
                        if (label.isEmpty()){
                            label = host.button_label(shot, *button);
                        }
                        at = frac_xy(Vision::button_spot(*button, 0.25));       //  (not its middle: the round X is there)
                    }else{
                        const Spot fallback = Nav::home_button_fallback(0);
                        at = Point{(int)(fallback.first * k), (int)(fallback.second * k)};
                    }
                    host.log(QString("battle: something has to be claimed before the next battle (button '%1') - tapping it at (%2, %3)")
                             .arg(label.isEmpty() ? QString("not read") : label).arg(at.x).arg(at.y));
                    host.save_picture("g_battle_claim.png", shot);
                    host.tap(at.x, at.y);
                    tapped = true;
                    if (claim.since == 0.0){        //  (the screens that follow take their time: allow for them)
                        max_steps += CLAIM_STEPS + CLAIM_TAPS;
                        max_seconds += CLAIM_SECONDS;
                    }
                    claim.since = host.monotonic();
                    claim.steps = 0;
                    claim.idle = 0;
                    claim.catching = 0;
                    scroll_down = 0;
                    continue;
                }
                const QString text = button.has_value() ? host.button_label(shot, *button) : QString();
                if (button.has_value() && (Nav::premium_above(lines, button->y0 * shot.rows) || claim_not(text))){
                    //  scrolled too far: this is the BATTLE button of the premium rewards (it costs a pass)
                    scroll_up++;
                    if (scroll_up > 2){
                        info.why = "only the BATTLE button of the premium rewards is in view - not tapping that one";
                        break;
                    }
                    host.log("battle: the BATTLE button in view is the one of the premium rewards ('"
                             + (text.isEmpty() ? QString("label not read") : text) + "') - not tapping it, scrolling back up");
                    const Point from = frac_xy(0.5, HOME_SCROLL[0][1]);
                    const Point to = frac_xy(0.5, HOME_SCROLL[0][0]);
                    host.swipe(from.x, from.y, to.x, to.y, HOME_SCROLL_MS);
                    tapped = true;
                    continue;
                }
                if (!button.has_value()){
                    //  No button in view.  When a new set starts ('Choose a reward tier ...') the card is longer and the BATTLE
                    //  button is below the lower edge of the screen: scroll down a little, so that the first BATTLE button comes
                    //  into view (the basic rewards) and not the second one.
                    const std::vector<Spot> found = Nav::home_battle_spots(host.ocr_lines(shot, 1500, std::nullopt, 0.8), k);
                    std::vector<Spot> spots;
                    const size_t keep = found.size() > Nav::HOME_BUTTON_FALLBACKS ? found.size() - Nav::HOME_BUTTON_FALLBACKS : 0;
                    for (size_t i = 0; i < keep; i++){
                        if ((double)found[i].second > 0.93 * shot.rows){            //  (BATTLE at the very bottom, not in a sentence)
                            spots.push_back(found[i]);
                        }
                    }
                    if (!spots.empty() && scroll_down == 0 && taps_home < 2){       //  (its label was read: tap that)
                        taps_home++;
                        host.log(QString("battle: tapping the BATTLE button at its label (%1, %2)").arg(spots[0].first).arg(spots[0].second));
                        host.tap(spots[0].first, spots[0].second);
                        tapped = true;
                        continue;
                    }
                    if (scroll_down < 3){
                        const double y_from = HOME_SCROLL[scroll_down][0];
                        const double y_to = HOME_SCROLL[scroll_down][1];
                        scroll_down++;
                        if (scroll_down == 1){
                            host.save_picture("g_battle_home_top.png", shot);
                        }
                        host.log(QString("battle: no BATTLE button in view on the Battle screen (a new set starts?) - scrolling down (%1 of %2)")
                                 .arg(scroll_down).arg(3));
                        const Point from = frac_xy(0.5, y_from);
                        const Point to = frac_xy(0.5, y_to);
                        host.swipe(from.x, from.y, to.x, to.y, HOME_SCROLL_MS);
                        tapped = true;
                        continue;
                    }
                    if (claim.since != 0.0){        //  (after a claim: something that goes on with a tap?)
                        if (after_claim(shot, lines, k)){
                            break;
                        }
                        tapped = true;
                        continue;
                    }
                    host.save_picture("g_battle_home.png", shot);
                    info.why = "the BATTLE button was not found on the Battle screen (see debug/g_battle_home.png)";
                    break;
                }
                if (claim.since != 0.0){
                    host.log("battle: claimed - the BATTLE button is there");
                    claim.since = 0.0;
                }
                taps_home++;
                if (taps_home > HOME_TAPS){
                    info.why = QString("the BATTLE button was tapped %1 times and nothing happened").arg(HOME_TAPS);
                    break;
                }
                if (taps_home == 1){
                    host.save_picture("g_battle_home.png", shot);
                }
                const Point at = frac_xy(Vision::button_spot(*button, taps_home % 2 ? 0.25 : 0.75));       //  (the X is over its middle)
                host.log(QString("battle: tapping the BATTLE button at (%1, %2)").arg(at.x).arg(at.y)
                         + (!text.isEmpty() ? " ('" + text + "')" : QString())
                         + (scroll_down != 0 ? QString(" after scrolling down %1x").arg(scroll_down) : QString()));
                host.tap(at.x, at.y);
                tapped = true;
            }else if (kind == "league"){
                taps_league++;
                std::vector<Nav::LeagueLine> spots = Nav::league_lines(Nav::open_part(lines), league);
                if (spots.empty()){
                    if (const std::optional<Nav::OpenLeague> other = Nav::league_instead(Nav::open_leagues(lines, shot.cols), league)){
                        host.log(QString("battle: the league '%1' is not open now - taking '%2' (max CP %3) instead").arg(league, other->name).arg(other->cp));
                        spots.push_back(Nav::LeagueLine{other->name, other->x, other->y});
                        info.instead = other->name;
                    }
                }
                if (spots.empty()){
                    host.save_picture("g_battle_leagues.png", shot);
                    info.why = QString("the league '%1' is not on the league list: ").arg(league) + Nav::reads(lines, 120)
                               + " (see debug/g_battle_leagues.png)";
                    break;
                }
                if (taps_league > 2){
                    info.why = QString("the league '%1' was tapped but the party screen did not open").arg(league);
                    break;
                }
                host.log(QString("battle: choosing the league '%1' at (%2, %3)").arg(spots[0].text).arg(spots[0].x).arg(spots[0].y));
                info.chosen = spots[0].text;        //  (the party screen that follows is the one of this league)
                tried.league = info.chosen;
                host.tap(spots[0].x, spots[0].y);
            }else if (kind == "exit"){
                cancel_exit(host, lines);
            }else if (kind == "exit_battle" && (last == LastFight::RESULT || in_setup) && yes_taps < 3){
                //  No fight is on: BACK on a league screen that was not recognised asked this (24 December 2026, 16:36: 'YOUR LEAGUE' was read of
                //  the list; NO was answered for a minute, the game was restarted and the other battles were not fought).  The same when this walk
                //  came through the menus: after a fight that the loop had let go of (25 December, 00:34) and before the first one.
                yes_taps++;
                const Nav::ExitSpots spots = Nav::exit_battle_spots(lines, (double)shot.rows / 2208);
                host.log(QString("battle: %1 - answering YES to 'Exit the Trainer Battle?', at ")
                         .arg(last == LastFight::RESULT ? "the last fight is over" : "the walk came through the menus, no fight is on") + spot_text(spots.yes));
                host.tap(spots.yes.first, spots.yes.second);
                tapped = true;
            }else if (kind == "exit_battle"){
                info.why = "a battle is going on (Exit the Trainer Battle?) - not touching it";
                break;
            }else if (kind == "other" && Nav::bag_full_popup(lines)){
                //  'Your Item Bag is full!' (6 December, after COLLECT): the reward does not fit, so the BATTLE button stays grey.
                //  Its round X closes it - never MANAGE ITEMS (the bag) or UPGRADE ITEM BAG (it costs coins).
                const Point at = frac_xy(BAG_FULL_CLOSE[0], BAG_FULL_CLOSE[1]);
                host.log(QString("battle: 'Your Item Bag is full!' - the reward of the last set does not fit in the bag; closing it "
                                 "with the X at (%1, %2) (never MANAGE ITEMS or UPGRADE) - no battles until the bag has room").arg(at.x).arg(at.y));
                host.save_picture("g_battle_bag_full.png", shot);
                host.tap(at.x, at.y);
                info.why = "the item bag is full: the reward of the last set cannot be collected";
                break;
            }else if (kind == "other" && Nav::storage_full_popup(lines)){
                //  'Your Pokémon storage is full.' (7 December, after COLLECT: the reward of the last set is a Pokémon), the same way:
                //  its X closes it - never MANAGE POKÉMON or GO TO UPGRADES; nothing is sent away, room is made by the player.
                const Point at = frac_xy(BAG_FULL_CLOSE[0], BAG_FULL_CLOSE[1]);
                host.log(QString("battle: 'Your Pokémon storage is full.' - the reward of the last set does not fit; closing it with the X at "
                                 "(%1, %2) (never MANAGE POKÉMON or GO TO UPGRADES) - no battles until there is room in the Pokémon storage").arg(at.x).arg(at.y));
                host.save_picture("g_battle_storage_full.png", shot);
                host.tap(at.x, at.y);
                info.why = "the Pokémon storage is full: the reward of the last set cannot be collected";
                info.storage_full = true;
                break;
            }else if (claim.since != 0.0 && kind == "other"){       //  the screens after the claim button
                if (after_claim(shot, lines, k)){
                    break;
                }
                tapped = true;
            }else{
                std::optional<Popup> found;
                if (kind == "other" && popups < POPUP_TAPS && !Cards::update_question(lines)){      //  (its green OK opens the store)
                    found = popup_button(shot, lines);
                }
                if (found.has_value()){
                    popups++;                       //  a pop-up or a result screen with a button that takes it further
                    const QString read = Nav::reads(lines, 60);
                    if (found->text.startsWith("the check mark")){
                        host.log(QString("battle: a result screen is still there (%1) - tapping %2 at (%3, %4)")
                                 .arg(read, found->text).arg(found->at.x).arg(found->at.y));
                    }else{
                        host.log(QString("battle: a screen with a green button (%1) - tapping '%2' at (%3, %4)")
                                 .arg(read, found->text).arg(found->at.x).arg(found->at.y));
                    }
                    host.save_picture(QString("g_battle_popup_%1.png").arg(popups), shot);
                    host.tap(found->at.x, found->at.y);
                    tapped = true;
                }else{                              //  something in the way, or still loading
                    others++;
                    if (others > 6){                //  (the league screens can take a while to load)
                        info.why = QString("an unknown screen (see debug/g_battle_s%1.png)").arg(step);
                        break;
                    }
                    if (kind == "other" && Cards::close_card(host, shot, lines, others >= 2)){
                        host.save_picture("g_battle_card.png", shot);
                    }else if (!tapped || (others >= OTHERS_BACK && !lines.empty() && !screen_changed(other_shot, shot))){
                        host.back();                //  (after a tap only when the same screen stays: no league screen that is loading)
                    }
                    other_shot = shot;
                }
            }
        }
    }catch (...){
        finally_do();
        throw;
    }
    finally_do();
    if (!info.ok && info.why.isEmpty()){
        info.why = "unknown";
    }
    return info;
}


//  ---- the battles

//  The party that is fought with is the last one with these three CPs.
static void keep_party(std::vector<std::vector<Battle::Mon>>& parties, const std::vector<Battle::Mon>& party){
    const auto same_cps = [&](const std::vector<Battle::Mon>& other){
        return std::equal(other.begin(), other.end(), party.begin(), party.end(), [](const Battle::Mon& a, const Battle::Mon& b){ return a.cp == b.cp; });
    };
    parties.erase(std::remove_if(parties.begin(), parties.end(), same_cps), parties.end());
    parties.push_back(party);
}

Run battle_run(Host& host, const std::vector<Battle::Mon>& team, int count){
    Run res;
    int failures = 0;
    QString league = host.league();                 //  (another one from the moment that this one was not on the list, see below)
    Swaps swaps;                                    //  what was tried on the party
    QString chosen_before;                          //  the league that was chosen on the list in this run
    bool interrupted = false;
    bool unfinished = false;                        //  the last fight ended without a result
    LastFight last = LastFight::NONE;               //  ... for the walk to the party screen
    int battle = 1;                                 //  the number of the battle (for the log)
    int again = 0;                                  //  how often this fight was taken up again
    //  The party when none was read on the party screen: that of the last battle, else the team in mind.  It is not certain that those three are
    //  fighting (on 24 and 25 December 2026 the attacks of three others were kept as theirs), and their CPs are not taken for those of the fight.
    auto guess = [&](QString& who){
        std::vector<Battle::Mon> out = host.parties.empty() ? team : host.parties.back();
        QStringList names;
        for (Battle::Mon& m : out){
            names << QString("%1 (CP %2)").arg(m.label()).arg(m.cp);
            m.sure = false;
            m.cp = 0;
        }
        who = names.join(", ");
        return out;
    };
    QString guessed;
    std::vector<Battle::Mon> fighting = guess(guessed);     //  the party of the last fight
    bool party_read = false;                        //  ... was read on the party screen

    auto done_text = [&](const Loop::Result& fought) -> QString{
        if (fought.result == "win" || fought.result == "loss"){
            return " " + host.day_count(fought.result == "win" ? "won" : "lost");
        }
        return QString();
    };
    auto ended = [&](const Loop::Result& fought){
        unfinished = fought.result.isEmpty();
        last = unfinished ? LastFight::NO_RESULT : LastFight::RESULT;
        if (!unfinished){
            again = 0;
        }else if (fought.why == Loop::TOO_LONG || fought.why == Loop::NO_ANSWER || fought.why == Loop::TOO_MANY_ERRORS){
            again = FIGHT_AGAIN;                    //  (a game or a phone that hangs: the same picture for eight minutes more is of no use)
        }
    };
    //  A fight is on the screen while no fight loop runs (the last one let go of it too early): it is fought on, the menus do not
    //  lead anywhere from here.  True when it has a result now.
    auto fight_on = [&]() -> bool{
        again++;
        host.log("battle: a fight is on the screen - fighting it" + (party_read || guessed.isEmpty() ? QString()
            : ", its party was not seen: it is taken to be " + guessed + ", and may be another one"));
        const Loop::Result fought = host.fight(fighting, {});
        ended(fought);
        if (unfinished){
            return false;
        }
        res.fought++;
        res.wins += fought.result == "win" ? 1 : 0;
        failures = 0;
        host.log(QString("battle: battle %1 done: %2 (%3 won of %4)").arg(battle).arg(fought.result).arg(res.wins).arg(res.fought)
                 + done_text(fought));
        host.beat();
        return true;
    };

    //  The walk back to the map at the end, whatever way the battles ended.
    auto finally_do = [&](){
        if (!interrupted && !(res.leave.has_value() && *res.leave)){
            host.beat();
            cv::Mat shot = host.screenshot();
            //  Not out of a fight that is still going on: YES to 'Exit the Trainer Battle?' or a restart would give it up, and what comes
            //  after the battles would tap in it (on 24 December 2026 the friend list for the gifts was looked for in the second fight).
            //  It is fought to its end first, also when it only shows itself on the way to the map (an attack takes its name boxes away:
            //  the question is answered with NO as long as the last fight has no result).
            bool fight = Loop::fight_on_picture(host, shot);
            for (;;){
                if (fight && again < FIGHT_AGAIN){
                    if (host.stop()){
                        host.log("battle: stopped in the middle of a fight - the fight is left as it is");
                        return;
                    }
                    (void)fight_on();
                    shot = host.screenshot();
                    fight = Loop::fight_on_picture(host, shot);
                    continue;
                }
                fight = false;
                if (host.on_map(shot) || to_map(host, !unfinished, again < FIGHT_AGAIN ? &fight : nullptr)){
                    return;
                }
                if (!fight){
                    host.log("battle: could not get back to the map - restarting the game");
                    host.restart_game();
                    return;
                }
            }
        }
    };

    //  Is this the party screen of the league to fight in?
    struct Fits{
        bool ok = true;
        bool by_choice = false;
    };
    auto fits = [&](const Info& info) -> Fits{
        const QStringList in_mind = Nav::league_words(league);
        if (std::any_of(in_mind.begin(), in_mind.end(), [&](const QString& w){ return !info.instead.isEmpty() && !info.instead.toUpper().contains(w); })){
            league = info.instead;                  //  a league with another name was taken: its party screens are the right ones from now on
        }
        const QStringList words = Nav::league_words(league);
        const QString title = info.title.toUpper();
        Fits out;
        for (const QString& w : words){
            out.ok = out.ok && title.contains(w);
        }
        //  The title is read with OCR and a word can be missing ('2026 LEAGUE EDITION' for the Great League edition: the bot
        //  went back and fought nothing, 22 November).  When the bot chose the league itself on the list, a moment ago or before an
        //  earlier battle of this run (the game stays in that league), by its name, this is its party screen - unless the title
        //  names another.
        if (!info.chosen.isEmpty()){
            chosen_before = info.chosen;
        }
        const QString chosen = chosen_before.toUpper();
        const bool names_other = title.contains("ULTRA") || title.contains("MASTER") || title.contains("LITTLE");
        const bool names_first = !words.isEmpty() && title.contains(words[0]);
        const bool other = names_other && !names_first;
        bool chosen_has_all = true;
        for (const QString& w : words){
            chosen_has_all = chosen_has_all && chosen.contains(w);
        }
        out.by_choice = !out.ok && !chosen.isEmpty() && chosen_has_all && !other;
        out.ok = out.ok || out.by_choice;
        return out;
    };

    try{
        for (int n = 1; n <= count; n++){
            if (host.stop()){
                break;
            }
            host.recheck_shot_mode();               //  (the quiet screens before a battle: a good moment to compare)
            battle = n;
            bool done = false;
            bool stopped = false;
            while (unfinished && !stopped && again < FIGHT_AGAIN && Loop::fight_on_screen(host)){   //  (as long as it is there: the
                done = fight_on();                                                                  //  loop can let go of it twice)
                stopped = !done && host.stop();
            }
            if (stopped){
                break;
            }
            if (done){
                continue;
            }
            if (host.no_more()){                    //  the time of the run is up: the last fight is done, no new one
                host.log(QString("battle: the run time is up - no new battle after %1").arg(res.fought));
                break;
            }
            const Info info = open_menu(host, true, true, false, [&](const Info& now){ return fits(now).ok; }, &swaps, last);
            if (info.fight && again < FIGHT_AGAIN){
                if (!fight_on()){
                    n--;                            //  (still no result: this battle is not counted, and the screen is looked at again)
                }
                continue;
            }
            if (!info.ok){
                host.log("battle: the party screen was not reached: " + info.why);
                res.leave = info.leave;
                res.catch_reward = info.catch_reward;
                res.storage_full = info.storage_full;
                if (info.done_today){
                    res.done_today = true;
                    host.mark_battles_done();
                }
                finally_do();
                return res;
            }
            const auto [title_ok, by_choice] = fits(info);
            host.log(QString("battle: party screen '%1' (team seen: %2)")
                     .arg(info.title.isEmpty() ? QString("?") : info.title, info.members.isEmpty() ? QString("not read") : info.members.join(", "))
                     + (by_choice ? QString(" - the league '%1' was chosen on the list %2").arg(chosen_before, info.chosen.isEmpty() ? QString("before")
                        : QString("just now")) : QString())
                     + (title_ok ? QString() : QString(" - this is not '%1', not fighting").arg(league)));
            if (!title_ok){
                break;
            }
            party_read = !info.tiles.empty();
            if (!party_read){
                fighting = guess(guessed);
                if (!guessed.isEmpty()){
                    host.log("battle: the party on the screen was not read - it is taken to be " + guessed + ", and may be another one");
                }
            }else{
                QStringList notes;
                fighting = Battle::party_on_screen(info.tiles, team, host.parties, notes);
                for (const QString& note : notes){
                    host.log("battle: " + note);
                }
                bool same = fighting.size() == team.size();
                for (size_t i = 0; same && i < team.size(); i++){
                    same = fighting[i].species == team[i].species && fighting[i].cp == team[i].cp;
                }
                if (!same){
                    QStringList now, not_these;
                    for (const Battle::Mon& m : fighting){
                        now << QString("%1 (CP %2)").arg(m.label(), m.cp > 0 ? QString::number(m.cp) : QString("?"));
                    }
                    for (const Battle::Mon& m : team){
                        not_these << m.label();
                    }
                    host.log("battle: the party on the screen is " + now.join(", ") + " - fighting with it"
                             + (not_these.isEmpty() ? QString() : " (not " + not_these.join(", ") + ")"));
                }
                keep_party(host.parties, fighting);
            }
            const Spot use = info.use_spots.at(0);
            host.log(QString("battle: battle %1 of %2 - tapping USE THIS PARTY at (%3, %4)").arg(n).arg(count).arg(use.first).arg(use.second));
            host.tap(use.first, use.second);
            std::vector<Point> spots;
            for (const Spot& s : info.use_spots){
                spots.push_back(Point{s.first, s.second});
            }
            const Loop::Result fought = host.fight(fighting, spots);
            again = 0;
            ended(fought);
            if (!unfinished){
                res.fought++;
                res.wins += fought.result == "win" ? 1 : 0;
                failures = 0;
                host.log(QString("battle: battle %1 done: %2").arg(n).arg(fought.result) + (fought.gave_up ? QString(" (given up)") : QString())
                         + QString(" (%1 won of %2)").arg(res.wins).arg(res.fought) + done_text(fought));
            }else{
                failures++;
                host.log(QString("battle: battle %1 did not finish normally: %2").arg(n).arg(fought.why.isEmpty() ? QString("no result") : fought.why));
                if (failures >= 2 || fought.why == "stopped"){
                    break;
                }
            }
            host.beat();
        }
    }catch (const Interrupted&){
        interrupted = true;                         //  (Ctrl+C: stop here, do not walk back through the menus - BACK in a running
        throw;                                      //  battle would give it up)
    }catch (...){
        finally_do();
        throw;
    }
    finally_do();
    return res;
}


std::vector<std::pair<QString, std::vector<double>>> flow_constants(){
    return {
        {"BATTLE_NAV_STEPS", {(double)BATTLE_NAV_STEPS}},
        {"BATTLE_NAV_SECONDS", {BATTLE_NAV_SECONDS}},
        {"COLLECT_TAPS", {(double)COLLECT_TAPS}},
        {"CLAIM_TAPS", {(double)CLAIM_TAPS}},
        {"CLAIM_STEPS", {(double)CLAIM_STEPS}},
        {"CLAIM_SECONDS", {CLAIM_SECONDS}},
        {"CLAIM_TAP_ON", {CLAIM_TAP_ON[0], CLAIM_TAP_ON[1]}},
        {"HOME_SCROLL", {HOME_SCROLL[0][0], HOME_SCROLL[0][1], HOME_SCROLL[1][0], HOME_SCROLL[1][1], HOME_SCROLL[2][0], HOME_SCROLL[2][1]}},
        {"HOME_SCROLL_MS", {(double)HOME_SCROLL_MS}},
        {"HOME_TAPS", {(double)HOME_TAPS}},
        {"POPUP_TAPS", {(double)POPUP_TAPS}},
        {"WELCOME_BUTTON", {WELCOME_BUTTON[0], WELCOME_BUTTON[1]}},
        {"BAG_FULL_CLOSE", {BAG_FULL_CLOSE[0], BAG_FULL_CLOSE[1]}},
        {"MENU_BTN", {(double)MENU_BTN.x, (double)MENU_BTN.y}},
        {"TH_CLASS", {TH_CLASS}},
        {"FRAME_X", {FRAME_X}},
        {"FRAME_GAP", {FRAME_GAP}},
        {"HATCH_TAPS", {(double)HATCH_TAPS}},
        {"HATCH_EVERY", {HATCH_EVERY}},
        {"HATCH_SEEN", {(double)HATCH_SEEN}},
    };
}


}
}
}
}
