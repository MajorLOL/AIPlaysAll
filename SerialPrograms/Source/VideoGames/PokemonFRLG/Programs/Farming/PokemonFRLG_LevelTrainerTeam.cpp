/*  Pokemon FRLG Level Trainer: the team
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <QString>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_OcrPreprocessing.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDex.h"
#include "PokemonFRLG_LevelTrainerTeam.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


using AIPlaysAll::tr_ui;

namespace{

//  Where things are on the party menu, in the game's own pixels (240 x 160).
//  (pret pokefirered src/data/party_menu.h, and measured on the pictures of
//  Pokemon Automation's CommandLineTests.) The first one has a box of its own
//  on the left, the others are lines of 24 pixels on the right.
constexpr int HP_BAR_WIDTH = 48;

double bar_left(int place){
    return place == 0 ? 32 : 184;
}
double bar_top(int place){
    return place == 0 ? 59 : 18 + 24 * (place - 1);
}
ImageFloatBox name_box(int place){
    const double left = place == 0 ? 31 : 117;
    const double top = place == 0 ? 37.5 : 13.5 + 24 * (place - 1);
    return ImageFloatBox(left / 240, top / 160, 51.0 / 240, 10.0 / 160);
}

struct Rgb{
    int r = 0;
    int g = 0;
    int b = 0;
    int high() const{ return std::max({r, g, b}); }
    int low() const{ return std::min({r, g, b}); }
};

//  The average color of a part of the game's screen, in the game's pixels.
Rgb average(const ImageViewRGB32& game, double x0, double x1, double y0, double y1){
    const double sx = (double)game.width() / 240;
    const double sy = (double)game.height() / 160;
    const size_t left = (size_t)(x0 * sx);
    const size_t top = (size_t)(y0 * sy);
    const size_t right = std::min(game.width(), std::max(left + 1, (size_t)(x1 * sx)));
    const size_t bottom = std::min(game.height(), std::max(top + 1, (size_t)(y1 * sy)));
    uint64_t r = 0;
    uint64_t g = 0;
    uint64_t b = 0;
    uint64_t count = 0;
    for (size_t y = top; y < bottom; y++){
        for (size_t x = left; x < right; x++){
            const uint32_t pixel = game.pixel(x, y);
            r += (pixel >> 16) & 0xff;
            g += (pixel >> 8) & 0xff;
            b += pixel & 0xff;
            count++;
        }
    }
    Rgb out;
    if (count > 0){
        out.r = (int)(r / count);
        out.g = (int)(g / count);
        out.b = (int)(b / count);
    }
    return out;
}

std::string letters_only(const std::string& text){
    std::string out;
    for (char c : text){
        if (std::isalnum((unsigned char)c)){
            out += (char)std::tolower((unsigned char)c);
        }
    }
    return out;
}

//  Who becomes whom by a level-up (by its level, by friendship, by its stats
//  or at a time of the day); not by a stone or a trade, which do not happen in
//  the grass. From src/data/pokemon/evolution.h of pret pokefirered.
constexpr const char* LEVEL_LINES[] = {
    "bulbasaur ivysaur venusaur", "charmander charmeleon charizard", "squirtle wartortle blastoise",
    "caterpie metapod butterfree", "weedle kakuna beedrill", "pidgey pidgeotto pidgeot", "rattata raticate",
    "spearow fearow", "ekans arbok", "sandshrew sandslash", "nidoran-f nidorina", "nidoran-m nidorino",
    "zubat golbat crobat", "oddish gloom", "paras parasect", "venonat venomoth", "diglett dugtrio",
    "meowth persian", "psyduck golduck", "mankey primeape", "poliwag poliwhirl", "abra kadabra",
    "machop machoke", "bellsprout weepinbell", "tentacool tentacruel", "geodude graveler", "ponyta rapidash",
    "slowpoke slowbro", "magnemite magneton", "doduo dodrio", "seel dewgong", "grimer muk", "gastly haunter",
    "drowzee hypno", "krabby kingler", "voltorb electrode", "cubone marowak", "koffing weezing",
    "rhyhorn rhydon", "chansey blissey", "horsea seadra", "goldeen seaking", "magikarp gyarados",
    "eevee espeon", "eevee umbreon", "omanyte omastar", "kabuto kabutops", "dratini dragonair dragonite",
    "chikorita bayleef meganium", "cyndaquil quilava typhlosion", "totodile croconaw feraligatr",
    "sentret furret", "hoothoot noctowl", "ledyba ledian", "spinarak ariados", "chinchou lanturn",
    "pichu pikachu", "cleffa clefairy", "igglybuff jigglypuff", "togepi togetic", "natu xatu",
    "mareep flaaffy ampharos", "hoppip skiploom jumpluff", "wooper quagsire", "pineco forretress",
    "snubbull granbull", "teddiursa ursaring", "slugma magcargo", "swinub piloswine", "remoraid octillery",
    "houndour houndoom", "phanpy donphan", "tyrogue hitmonchan", "tyrogue hitmonlee", "tyrogue hitmontop",
    "smoochum jynx", "elekid electabuzz", "magby magmar", "larvitar pupitar tyranitar",
    "treecko grovyle sceptile", "torchic combusken blaziken", "mudkip marshtomp swampert",
    "poochyena mightyena", "zigzagoon linoone", "wurmple silcoon beautifly", "wurmple cascoon dustox",
    "lotad lombre", "seedot nuzleaf", "nincada ninjask", "nincada shedinja", "taillow swellow",
    "shroomish breloom", "wingull pelipper", "surskit masquerain", "wailmer wailord", "baltoy claydol",
    "barboach whiscash", "corphish crawdaunt", "feebas milotic", "carvanha sharpedo",
    "trapinch vibrava flygon", "makuhita hariyama", "electrike manectric", "numel camerupt",
    "spheal sealeo walrein", "cacnea cacturne", "snorunt glalie", "azurill marill azumarill",
    "spoink grumpig", "meditite medicham", "swablu altaria", "wynaut wobbuffet", "duskull dusclops",
    "slakoth vigoroth slaking", "gulpin swalot", "whismur loudred exploud", "shuppet banette",
    "aron lairon aggron", "lileep cradily", "anorith armaldo", "ralts kirlia gardevoir",
    "bagon shelgon salamence", "beldum metang metagross",
};

std::vector<std::string> split(const std::string& text, char at){
    std::vector<std::string> out;
    std::string word;
    for (char c : text){
        if (c == at){
            out.push_back(word);
            word.clear();
        }else{
            word += c;
        }
    }
    out.push_back(word);
    return out;
}

//  "85%". Never 0% of a Pokemon that has not fainted.
std::string percent(double part){
    const int value = (int)std::lround(part * 100);
    return std::to_string(part > 0 ? std::max(1, value) : 0) + "%";
}

std::string slot_text(int place){
    return "party slot " + std::to_string(place + 1);
}

struct OnThePage{
    static QString say(const char* english){ return tr_ui(english); }
};
struct InEnglish{
    static QString say(const char* english){ return QString::fromUtf8(english); }
};

}   //  namespace



//  ---- The party menu ----

double read_party_menu_hp(const ImageViewRGB32& frame, int place){
    if (place < 0 || place > 5 || frame.width() == 0 || frame.height() == 0){
        return -1;
    }
    const ImageViewRGB32 game = extract_box_reference(frame, GameSettings::instance().GAME_BOX);
    if (game.width() < 240 || game.height() < 160){
        return -1;
    }
    const double left = bar_left(place);
    const double top = bar_top(place);

    //  The bar has a white edge on all sides. Without it there is no bar.
    //  How bright white is depends on the capture card: 208 to 255 on the test
    //  pictures in the colors of all of Pokemon Automation's measured cards.
    //  Next to nobody the edge is 105 or less, or the text of a box.
    int white = 255;
    const Rgb edges[] = {
        average(game, left - 0.75, left - 0.25, top + 0.4, top + 2.6),
        average(game, left + HP_BAR_WIDTH + 0.25, left + HP_BAR_WIDTH + 0.75, top + 0.4, top + 2.6),
        average(game, left, left + HP_BAR_WIDTH, top - 0.75, top - 0.25),
    };
    for (const Rgb& edge : edges){
        if (edge.low() < 180 || edge.high() - edge.low() > 40){
            return -1;
        }
        white = std::min(white, edge.low());
    }

    //  Green, yellow or red as far as the HP go, then grey. Measured against the
    //  white of the edge, for the same reason.
    const int bright = white * 55 / 100;
    const int grey = white * 75 / 100;
    int filled = 0;
    int empty = 0;
    int unknown = 0;
    int out_of_order = 0;
    for (int c = 0; c < HP_BAR_WIDTH; c++){
        const Rgb color = average(game, left + c + 0.25, left + c + 0.75, top + 0.4, top + 2.6);
        if (color.high() - color.low() > 50 && color.high() > bright && color.b < color.high()){
            filled++;
            out_of_order += empty > 0 ? 1 : 0;
        }else if (color.high() < grey && color.high() - color.low() <= 50){
            empty++;
        }else{
            unknown++;
        }
    }
    if (unknown > 3 || out_of_order > 1){
        return -1;
    }
    //  A column on the border of the two is a mix of them: not counted.
    return (double)filled / (filled + empty);
}

bool party_menu_shows_species(
    Logger& logger, const ImageViewRGB32& frame, int place, const std::string& species
){
    if (species.empty() || place < 0 || place > 5 || frame.width() == 0 || frame.height() == 0){
        return false;
    }
    const ImageViewRGB32 game = extract_box_reference(frame, GameSettings::instance().GAME_BOX);
    //  White letters on blue. Read with this one name to choose from: no result
    //  if it is another.
    const OCR::StringMatchResult result = Pokemon::PokemonNameReader({species}).read_substring(
        logger, Language::English,
        preprocess_for_ocr(extract_box_reference(game, name_box(place))),
        BRIGHT_TEXT_FILTERS()
    );
    return !result.results.empty();
}

double screen_difference(const ImageViewRGB32& before, const ImageViewRGB32& after){
    if (before.width() != after.width() || before.height() != after.height() || before.width() == 0){
        return 1;
    }
    const ImageViewRGB32 a = extract_box_reference(before, GameSettings::instance().GAME_BOX);
    const ImageViewRGB32 b = extract_box_reference(after, GameSettings::instance().GAME_BOX);
    int changed = 0;
    for (int y = 0; y < 160; y++){
        for (int x = 0; x < 240; x++){
            const Rgb one = average(a, x + 0.25, x + 0.75, y + 0.25, y + 0.75);
            const Rgb two = average(b, x + 0.25, x + 0.75, y + 0.25, y + 0.75);
            if (std::abs(one.r - two.r) + std::abs(one.g - two.g) + std::abs(one.b - two.b) > 90){
                changed++;
            }
        }
    }
    return (double)changed / (240 * 160);
}



//  ---- Names ----

int trainer_move_in_text(const std::string& text){
    const std::string read = letters_only(text);
    int best = -1;
    size_t length = 0;
    const std::vector<AutoStoryDex::MoveInfo>& moves = AutoStoryDex::moves();
    for (size_t i = 0; i < moves.size(); i++){
        const std::string name = letters_only(moves[i].name);
        if (name.size() >= 3 && name.size() > length && read.find(name) != std::string::npos){
            best = (int)i;
            length = name.size();
        }
    }
    return best;
}

TrainerMove trainer_move_read(const std::string& text, const std::string& slug, int left, int full){
    TrainerMove out;
    out.move = trainer_move_in_text(text);
    if (out.move < 0){
        out.move = trainer_move_in_text(slug);
    }
    out.full = full;
    if (out.move >= 0){
        //  Up to 8/5 of the move's own PP, with PP UPs.
        const int own = AutoStoryDex::moves()[(size_t)out.move].pp;
        if (full < own || full * 5 > own * 8){
            out.full = own;
        }
    }
    out.left = left <= out.full ? left : -1;
    return out;
}

std::string trainer_species_name(const std::string& species){
    for (const AutoStoryDex::SpeciesInfo& info : AutoStoryDex::species()){
        if (species == info.slug){
            std::string name = info.name;
            while (!name.empty() && name.back() == '?'){
                name.pop_back();
            }
            return name;
        }
    }
    return species;
}

std::set<std::string> learner_words(const std::string& species){
    std::set<std::string> words;
    if (species.empty()){
        return words;
    }
    std::set<std::string> forms{species};
    for (const char* text : LEVEL_LINES){
        const std::vector<std::string> line = split(text, ' ');
        const auto at = std::find(line.begin(), line.end(), species);
        forms.insert(at, line.end());
    }
    for (const std::string& form : forms){
        words.insert(form);
        //  "nidoran-f", "mr-mime": the game writes "NIDORAN", "MR. MIME".
        for (const std::string& part : split(form, '-')){
            if (part.size() >= 4){
                words.insert(part);
            }
        }
    }
    return words;
}

bool learner_is_clear(const std::string& weak, bool nickname, const std::string& helper){
    if (weak.empty() || helper.empty() || nickname){
        return false;
    }
    const std::set<std::string> others = learner_words(helper);
    for (const std::string& word : learner_words(weak)){
        for (const std::string& other : others){
            if (other.find(word) != std::string::npos){
                return false;
            }
        }
    }
    return true;
}



//  ---- What the battles do to the HP and the PP ----

void trainer_fought(
    TrainerMember& member,
    const int moves[4], const uint8_t used[4], uint8_t out_of_pp,
    double hp, const std::string& time
){
    if (hp >= 0){
        member.hp = hp;
        member.hp_time = time;
    }
    for (size_t i = 0; i < 4; i++){
        if (moves[i] < 0){
            continue;
        }
        if (member.moves.size() <= i){
            member.moves.resize(i + 1);
        }
        TrainerMove& known = member.moves[i];
        const int full = AutoStoryDex::moves()[(size_t)moves[i]].pp;
        //  Its PP were read on the summary but not its name: the same move, if
        //  its full PP can be (up to 8/5 of it with PP UPs).
        const bool same = known.move == moves[i] ||
            (known.move < 0 && known.full >= full && known.full * 5 <= full * 8);
        if (!same || known.full < 0){
            //  Learned just now, or never read: a move comes with all its PP.
            known.full = full;
            known.left = full;
        }else if (known.left < 0){
            //  The full PP were read, but not how many are left: rather too few
            //  than too many.
            known.left = known.full / 2;
        }
        known.move = moves[i];
        const int before = known.left;
        known.left = (out_of_pp & (1 << i)) ? 0 : std::max(0, known.left - (int)used[i]);
        member.counted |= known.left != before;
    }
}

void trainer_healed(TrainerTeam& team, const std::string& time){
    for (TrainerMember& member : team.members){
        if (!member.here){
            continue;
        }
        member.hp = 1;
        member.hp_time = time;
        bool all = !member.moves.empty();
        for (TrainerMove& move : member.moves){
            move.left = move.full;
            all &= move.full >= 0;
        }
        if (all){
            member.pp_time = time;
            member.counted = false;
        }
    }
}

bool trainer_damage_pp(const TrainerMember& member, int& left, int& full){
    left = 0;
    full = 0;
    for (const TrainerMove& move : member.moves){
        if (move.move < 0 || move.left < 0 || move.full < 0){
            continue;
        }
        const AutoStoryDex::MoveClass kind = AutoStoryDex::moves()[(size_t)move.move].move_class;
        if (kind == AutoStoryDex::MoveClass::STATUS || kind == AutoStoryDex::MoveClass::AVOID){
            continue;
        }
        left += move.left;
        full += move.full;
    }
    return full > 0;
}



//  ---- A weak Pokemon learns along ----

namespace{
//  Without a nurse the attacks are used up to the last few: enough for one more
//  battle that takes long.
constexpr int LAST_ATTACKS = 5;
}

LearnAlong learn_along_next(const TrainerTeam& team, const LearnAlongRules& rules){
    const TrainerMember& weak = team.members[0];
    const TrainerMember& helper = team.members[(size_t)std::clamp(team.helper, 0, 5)];
    if (weak.hp < 0){
        return LearnAlong::WEAK_NOT_READ;
    }
    if (weak.hp == 0){
        return LearnAlong::WEAK_FAINTED;
    }
    if (helper.hp == 0){
        return LearnAlong::HELPER_FAINTED;
    }
    if (weak.hp < rules.weak_hp){
        return LearnAlong::WEAK_LOW;
    }
    if (helper.hp >= 0 && helper.hp < rules.helper_hp){
        return LearnAlong::HELPER_LOW;
    }
    int left = 0;
    int full = 0;
    if (trainer_damage_pp(helper, left, full) && (rules.nurse ? left * 3 <= full : left <= LAST_ATTACKS)){
        return LearnAlong::HELPER_FEW_PP;
    }
    return LearnAlong::GO_ON;
}

std::string learn_along_why(LearnAlong next, const TrainerTeam& team, const LearnAlongRules& rules){
    const size_t place = (size_t)std::clamp(team.helper, 0, 5);
    const TrainerMember& weak = team.members[0];
    const TrainerMember& helper = team.members[place];
    switch (next){
    case LearnAlong::GO_ON:
        return "";
    case LearnAlong::WEAK_NOT_READ:
        return "the HP of the Pokemon in party slot 1 could not be read";
    case LearnAlong::WEAK_FAINTED:
        return "the Pokemon in party slot 1 fainted";
    case LearnAlong::WEAK_LOW:
        return "the Pokemon in party slot 1 has " + percent(weak.hp) + " of its HP (below " +
            percent(rules.weak_hp) + ")";
    case LearnAlong::HELPER_FAINTED:
        return "the Pokemon in " + slot_text((int)place) + " fainted";
    case LearnAlong::HELPER_LOW:
        return "the Pokemon in " + slot_text((int)place) + " has " + percent(helper.hp) + " of its HP (below " +
            percent(rules.helper_hp) + ")";
    case LearnAlong::HELPER_FEW_PP:{
        int left = 0;
        int full = 0;
        trainer_damage_pp(helper, left, full);
        return "the Pokemon in " + slot_text((int)place) + " has " + std::to_string(left) + " of " +
            std::to_string(full) + " PP left for its attacks";
    }
    }
    return "";
}

bool learn_along_look(
    const LearnAlongRules& rules, int battles_since_look,
    bool weak_fought, bool somebody_fainted
){
    return weak_fought || somebody_fainted ||
        (rules.look_every > 0 && battles_since_look >= rules.look_every);
}

int learn_along_short_rounds(int so_far, uint64_t battles, bool whited_out){
    return whited_out || battles < 2 ? so_far + 1 : 0;
}

std::string helper_problem(const TrainerTeam& team){
    if (team.helper < 1 || team.helper > 5){
        return "no Pokemon is chosen to come in";
    }
    const TrainerMember& helper = team.members[(size_t)team.helper];
    if (!helper.here){
        return "there is no Pokemon in " + slot_text(team.helper) + " (or it is an egg)";
    }
    if (helper.hp == 0){
        return "the Pokemon in " + slot_text(team.helper) + " has fainted";
    }
    return "";
}



//  ---- The list ----

std::string trainer_team_page(const TrainerTeam& team, bool translated){
    QString (*const say)(const char*) = translated ? OnThePage::say : InEnglish::say;
    auto text = [](const std::string& part){
        return QString::fromStdString(part).toHtmlEscaped();
    };

    QString page = say("<b>The team as last read</b> (when, in brackets):");
    bool nobody = true;
    for (size_t i = 0; i < team.members.size(); i++){
        const TrainerMember& member = team.members[i];
        if (!member.here){
            continue;
        }
        nobody = false;
        page += "<br>" + QString::number(i + 1) + ". ";
        page += member.species.empty()
            ? say("Name not read")
            : "<b>" + text(trainer_species_name(member.species)) + "</b>";
        if (member.level > 0){
            page += ", " + say("level %1").arg(member.level);
        }
        if (team.helper > 0 && i == 0){
            page += ", " + say("learns along");
        }else if (team.helper > 0 && (int)i == team.helper){
            page += ", " + say("comes in and fights");
        }
        page += " - ";
        if (member.hp < 0){
            page += say("HP not read");
        }else if (member.hp == 0){
            page += say("fainted (%1)").arg(text(member.hp_time));
        }else{
            page += say("HP %1 (%2)").arg(text(percent(member.hp)), text(member.hp_time));
        }

        QStringList moves;
        for (const TrainerMove& move : member.moves){
            if (move.left < 0 || move.full < 0){
                continue;
            }
            moves += text(
                (move.move < 0 ? std::string("?") : std::string(AutoStoryDex::moves()[(size_t)move.move].name)) +
                " " + std::to_string(move.left) + "/" + std::to_string(move.full)
            );
        }
        page += " - ";
        if (moves.isEmpty()){
            page += say("PP not read");
        }else if (member.pp_time.empty()){
            page += say("PP not read, counted down from full: %1").arg(moves.join(", "));
        }else if (member.counted){
            page += say("PP %1 (%2, its moves since then taken off)").arg(moves.join(", "), text(member.pp_time));
        }else{
            page += say("PP %1 (%2)").arg(moves.join(", "), text(member.pp_time));
        }
    }
    if (nobody){
        return say("<b>The team:</b> not read yet. With \"List of the team\" on, the list comes here once the program runs.").toStdString();
    }
    return page.toStdString();
}

std::string trainer_team_line(const TrainerTeam& team, int place, bool times){
    if (place < 0 || place > 5 || !team.members[(size_t)place].here){
        return "";
    }
    const TrainerMember& member = team.members[(size_t)place];
    auto when = [&](const std::string& time){
        return times && !time.empty() ? " (" + time + ")" : std::string();
    };
    std::string line = std::to_string(place + 1);
    if (!member.species.empty()){
        line += " " + trainer_species_name(member.species);
    }
    if (member.level > 0){
        line += " Lv " + std::to_string(member.level);
    }
    line += ": ";
    if (member.hp < 0){
        line += "HP ?";
    }else if (member.hp == 0){
        line += "fainted" + when(member.hp_time);
    }else{
        line += "HP " + percent(member.hp) + when(member.hp_time);
    }
    std::string moves;
    for (const TrainerMove& move : member.moves){
        if (move.left >= 0 && move.full >= 0){
            moves += " " + std::to_string(move.left) + "/" + std::to_string(move.full);
        }
    }
    if (!moves.empty()){
        line += ", PP" + moves + when(member.pp_time);
    }
    return line;
}


}
}
}
