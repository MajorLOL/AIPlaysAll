/*  Pokemon FRLG AutoStory Words
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <atomic>
#include <cctype>
#include <mutex>
#include <set>
#include <string_view>
#include "PokemonFRLG_AutoStoryDex.h"
#include "PokemonFRLG_AutoStoryWords.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

namespace{


std::atomic<Language> game_language(Language::English);

std::mutex missing_lock;
std::set<std::string> missing_words;


//  The Spanish game (FireRed/LeafGreen in Spanish). Each entry: the English
//  words as the code looks for them, then what the same line of the Spanish
//  game says, folded (story_fold()); "a|b": one of them. Several English
//  words of one check have the same Spanish words where the Spanish line
//  says it otherwise. Some alternatives are the ways the text reading gets
//  a word wrong, like the English ones ("sp atk").
const std::vector<StoryWord>& spanish_words(){
    static const std::vector<StoryWord> words{
    //  Battle: questions (read_question)
    {"stop", "deja de aprender"},
    {"delete", "sustituir|borrar|olvid"},
    {"room", "sustituir|borrar|olvid"},
    {"forget", "olvid|sustituir"},
    {"next", "siguiente"},
    {"change", "cambiar de pok"},
    {"switch", "cambiar de pok|boton"},
    {"nickname", "mote|dar un nombre"},
    //  Battle: messages
    {"defeated", "derrotaste"},
    {"for winning", "gano"},
    //  (Lost. Not a trainer's "Fuera de combate!", nor "no le quedan" alone:
    //  "... mas movimientos!", "... fuerzas para luchar!".)
    {"whited", "esta fuera de combate|has perdido contra|tuvo que pagar|se ha asustado y|devolverles la forma"},
    {"blacked", "esta fuera de combate|has perdido contra|tuvo que pagar|se ha asustado y|devolverles la forma"},
    {"usable", "no le quedan pok|no le quedan mas pok"},
    {"grew to", "subio al niv|subio a1 niv|subio ai niv"},
    {"exp", "puntos de exp|de exp."},
    {"explosion", "explosion"},
    {"trying to learn", "intenta aprender|quiere aprender"},
    {"moves left", "mas movimientos"},
    {"evolved into", "ha convertido en"},
    //  (Not "atrapado": "Parecia que lo habias atrapado!" is a BALL that
    //  failed. Not "ya esta": "ya esta confuso!".)
    {"gotcha", "ya esta!|ya esta1|ya estal"},
    {"was caught", "ya esta!|ya esta1|ya estal"},
    {"transferred", "fue enviad|se envio"},
    {"pc was full", "estaba llena|estaba lleno"},
    {"dodged", "esquivo la"},
    {"is disabled", "culpa de anul"},
    {"game over", "se acabo el tiempo"},
    {"out of", "no te quedan"},
    {"safari", "safari"},
    {"ball", "ball|bola"},
    //  Battle: party menu texts
    {"energy", "no le quedan fuerzas|fuerzas"},
    {"left to", "no le quedan fuerzas"},
    {"has no", "no le quedan fuerzas"},
    {"already", "ya esta luchando|ya conoce|ya ha sido"},
    {"switched", "se puede cambiar a"},
    {"switching", "impide el cambio"},
    {"prevents", "impide el|impide e1"},
    {"do what", "que quieres hacer|seleccionado"},
    //  Battle: a turn without a hit (story_says_no_hit)
    {"can't move", "no se puede mover|paralizado! no"},
    {"fast asleep", "dormido como"},
    {"frozen solid", "esta congelado|fue congelado"},
    {"flinched", "retrocedio"},
    {"immobilized", "el amor impide"},
    {"hurt itself", "tan confuso que se|a si mismo"},
    {"avoided the attack", "evito el ataque|esquivo el ataque"},
    {"evaded the attack", "evito el ataque|esquivo el ataque"},
    //  Balls (ball_rank)
    {"camouflage", "camuflaje"},
    {"ultimate", "es la mejor"},
    {"without fail", "no falla|atrapa siempre"},
    {"high-grade", "es muy buena"},
    {"high grade", "es muy buena"},
    {"very high", "que la superball"},
    {"quality", "es buena"},
    {"than a standard", "que la poke ball"},
    {"capsule", "capsula"},
    {"somewhat different", "algo distinta"},
    {"comfortable", "acogedora"},
    {"commemorate", "conmemorar"},
    //  Healing (heal_rank, REVIVE/FULL RESTORE in the bag)
    {"faint", "debilitado"},
    {"poison", "enven"},
    {"revive", "revivir"},
    {"revives a", "hace revivir"},
    {" pp", " pp"},
    {"level", "nivel"},
    {"fully restores the hp and", "todos los ps y el estado"},
    {"heals any status", "todos los ps y el estado"},
    {"fully restores the hp", "restaura todos los ps"},
    {"fully restores hp", "restaura todos los ps"},
    {"fully restores", "restaura todos los ps"},
    {"fully restore", "restaura todos los ps"},
    {"fully", "todos los ps|todos sus ps"},
    {" by ", "restaura "},
    {"point", " ps "},
    //  X items (x_item_matches)
    {"base", "nutritiva"},
    {"critical", "critico|eritico"},
    {"reduction", "evita que bajen"},
    {"in battle", "en combate"},
    {"wears off", "desaparece"},
    {"withdrawn", "al cambiar de"},
    {"sp. atk", "at. esp"},
    {"sp.atk", "at.esp"},
    {"sp atk", "at esp"},
    {"sp, atk", "at, esp"},
    {"attack", "el ataque|e1 ataque|el ataq|el atao|el atag"},
    {"speed stat", "velocidad|velocidao|velocioa"},
    {"speed", "velocid|velocioa"},
    {"defense stat", "defensa"},
    {"defense", "defensa"},
    {"accuracy", "precision"},
    //  Bag: key items and items
    {"tms and", "mt y mo|mt y m0"},
    {"holds tm", "mt y mo|mt y m0"},
    {"and hms", "mt y mo|mt y m0"},
    {"case that", "tubo que contiene"},
    {"escape instantly", "huir de una cueva"},
    {"durable rope", "resistente cuerda"},
    {"or a dungeon", "sitios cerrados"},
    {"prevents weak", "salvajes debiles"},
    {"weak wild", "salvajes debiles"},
    {"from appearing", "repele pok"},
    {"raises the level", "aumenta 1 nivel"},
    {"level of a", "aumenta 1 nivel"},
    {"packed with energy", "rebosante de energia"},
    {"share of", "se toman puntos|sin que haya que luchar"},
    {"evolve", "evolucionar a"},
    {"aroma", "aroma que libera"},
    {"reduces", "baja algo la"},
    {"all moves", "todos los ataques"},
    {"pp of all", "todos los ataques"},
    {"of all", "todos los ataques"},
    {"selected move", "que elijas"},
    {"base attack", "que aumenta el ataque|que aumenta e1 ataque|que aumenta el ataq|que aumenta el atao|que aumenta el atag"},
    {"base atta", "que aumenta el ataq|que aumenta e1 ataq"},
    {"base defense", "que aumenta la defensa"},
    {"base defen", "que aumenta la defen"},
    {"colored orange", "naranja"},
    {"orange", "naranja"},
    {"thunderbolt", "un trueno"},
    {"light blue", "azul claro|azul elaro"},
    {"clear light", "azul claro|azul elaro"},
    {"leaf pattern", "una hoja"},
    {"a leaf", "una hoja"},
    {"night sky", "negra como"},
    {"black as", "negra como"},
    {"as the sun", "roja como"},
    {"red as", "roja como"},
    {"indicates trainers", "busca a los"},
    {"want to battle", "quieren luchar"},
    {"battery charges", "se carga al caminar"},
    {"while traveling", "se carga al caminar"},
    //  VS SEEKER results
    {"charged enough", "no esta cargada"},
    {"isn't charged", "no esta cargada"},
    {"steps required", "te faltan"},
    {"fully charge", "te faltan"},
    {"within range", "no hay entrenadores"},
    {"no trainers", "no hay entrenadores"},
    {"turned off", "se ha apagado"},
    {"ready for", "listos para"},
    {"appear", "habra que esperar"},
    {"other trainers", "otros entrenadores"},
    //  Field moves (party menu descriptions)
    {"fly", "lugar conocido"},
    {"known town", "lugar conocido"},
    {"cut", "corta arboles"},
    {"tree", "corta arboles"},
    {"grass", "hierba"},
    {"travel", "nada por el agua"},
    {"on water", "nada por el agua"},
    {"boulder", "pesadas rocas"},
    {"heavy", "pesadas rocas"},
    {"light up", "ilumina"},
    {"darkness", "zonas oscuras"},
    {"shatter", "destroza rocas"},
    {"cracked", "destroza rocas"},
    {"waterfall", "remonta cascadas"},
    {"climb", "remonta"},
    //  Party: teaching a move
    {"compatible", "incompatible"},
    {"can't", "no puede aprender"},
    {"cannot", "no puede aprender"},
    {"four", "cuatro"},
    {"replace", "sustituir"},
    {"wants", "quiere aprender"},
    {"should", "sustituir"},
    {"deleted", "olvid"},
    {"replaced", "olvid|sustituir"},
    {"replaced with", "sustituir"},
    {"should a move", "sustituir"},
    {"learned", "aprendio"},
    {"time to use", "cada cosa en su|su momento"},
    {"isn't the time", "cada cosa en su|su momento"},
    {"the time to", "cada cosa en su|su momento"},
    //  Trash cans (Vermilion gym)
    {"second", "segundo cierre"},
    {"motorized", "puerta mecanica"},
    {"door opened", "puerta mecanica"},
    {"reset", "reajustadas"},
    {"first", "primer cierre"},
    {"turn it on", "pulsalo"},
    //  Ferry
    {"sevii", "archi7|archi 7"},
    {"navel", "ombligo"},
    {"birth", "origen"},
    {"island", "isla"},
    {"other", "mas destinos"},
    {"exit", "salir"},
    {"rock", "roca"},
    //  Mail and held items
    {"mail", "carta|que quieres hacer?"},
    {"mai1", "carta|que quieres hacer?"},
    {"mall", "carta|que quieres hacer?"},
    {"remove", "quita la carta"},
    {"please", "quita la carta"},
    {"send", "enviar"},
    {"remov", "enviar la|quita la"},
    {"pc", "pc"},
    {"full", "esta lleno|esta llena"},
    {"sent", "enviad"},
    {"item", "con el"},
    {"do wh", "que quieres hacer"},
    {"holding", "no lleva"},
    {"anything", "no lleva"},
    {"received", "recibiste|recibio|obtuvo|has recibido"},
    {"share", "repartir"},
    {"from", "recibiste|recibio"},
    {"was sent", "fue enviad|se envio"},
    //  New game
    {"rival", "rival"},
    {"your", "llamas|como te"},
    {"your name is", "te llamas"},
    {"was it", " era "},
    {"played with", "jugando"},
    {"time to go", "en marcha"},
    {"let's go", "adelante"},
    {"lets go", "adelante"},
    {"adventures", "aventuras"},
    //  Saving
    {"saving", "guardando"},
    {"turn off", "no apagues"},
    {"the power", "no apagues"},
    {"saved the", "guardo la partida|ha guardado"},
    {"sure", "seguro"},
    {"overwrite", "sobrescribir"},
    {"arning", "atencion"},
    {"different", "ya hay una partida"},
    {"game file", "partida guardada"},
    {"other file", "los otros datos"},
    {"adventure", "perderas los datos|incluyendo los"},
    {"entirely", "perderas los datos"},
    {"will be", "perderas"},
    {"wore off", "dejado de hacer efecto|se agoto"},
    {"effect wore", "dejado de hacer efecto"},
    //  PC
    {"booted", "encendio el pc"},
    {"which pc", "a que pc"},
    {"be accessed", "a que pc"},
    {"should be", "a que pc"},
    {"accessed", "accedio"},
    {"storage system", "sistema de almacenamiento|almacenamiento de pok|concedido"},
    {"system opened", "sistema de almacenamiento|almacenamiento de pok|concedido"},
    {"can't take", "equipo esta completo|solo llevas"},
    {"cant take", "equipo esta completo|solo llevas"},
    {"any more", "equipo esta completo"},
    {"the last", "solo llevas"},
    //  (The line under the menu, not the menu's own SACAR and DEJAR.)
    {"withdraw", "guardado en|a tu equipo"},
    {"deposit", "guardar algun|equipo en una caja"},
    {"stored in", "ordenar"},
    {"that are stored", "ordenar"},
    {"items held", "mover objetos|mover los objetos"},
    {"move items", "mover objetos|mover los objetos"},
    {"held by", "mover objetos|mover los objetos"},
    {"see you", "hasta otra|hasta pronto"},
    {"box operations", "hacer mas cambios|mas cambios"},
    {"continue box", "hacer mas cambios|mas cambios"},
    {"exit from", "salir de la caja"},
    //  Fishing
    {"beat-up", "nada nueva"},
    {"beat up", "nada nueva"},
    {"beatup", "nada nueva"},
    {"old and beat", "nada nueva"},
    {"good-quality", "buena calidad|una buena cana"},
    {"good quality", "buena calidad|una buena cana"},
    {"goodquality", "buena calidad|una buena cana"},
    {"new, good", "una buena cana"},
    {"new good", "una buena cana"},
    {"quality fishing", "buena calidad|una buena cana"},
    {"high-tech", "alta tecnologia|la mejor cana"},
    {"high tech", "alta tecnologia|la mejor cana"},
    {"hightech", "alta tecnologia|la mejor cana"},
    {"awesome", "la mejor cana"},
    {"time and place", "cada cosa en su|su momento|consejo de oak"},
    {"but not now", "cada cosa en su|su momento"},
    {"for everything", "consejo de oak"},
    {"hook", "anzuelo"},
    {"nibble", "no pican"},
    {"not even", "no pican"},
    {"got away", "se escapo|se ha escapado"},
    {"away safely", "escapaste sin|sin problemas"},
    {"fishing rod", "para pescar|todo tipo de aguas"},
    {"body of water", "todo tipo de aguas|para pescar"},
    {"to fish for", "pesca pok|para pescar"},
    };
    return words;
}

const std::vector<StoryWord>& no_words(){
    static const std::vector<StoryWord> words;
    return words;
}

//  The table of a language as a map, built once.
struct WordMap{
    std::vector<std::pair<std::string_view, std::vector<std::string>>> entries;

    explicit WordMap(const std::vector<StoryWord>& table){
        for (const StoryWord& word : table){
            std::vector<std::string> parts;
            const std::string all = word.words;
            size_t start = 0;
            while (start <= all.size()){
                const size_t bar = all.find('|', start);
                std::string part = all.substr(start, bar == std::string::npos ? std::string::npos : bar - start);
                if (!part.empty()){
                    parts.emplace_back(std::move(part));
                }
                if (bar == std::string::npos){
                    break;
                }
                start = bar + 1;
            }
            entries.emplace_back(word.english, std::move(parts));
        }
    }
    const std::vector<std::string>* find(std::string_view english) const{
        for (const auto& entry : entries){
            if (entry.first == english){
                return &entry.second;
            }
        }
        return nullptr;
    }
};

const WordMap& word_map(Language language){
    static const WordMap spanish(spanish_words());
    static const WordMap none(no_words());
    switch (language){
    case Language::Spanish:
        return spanish;
    default:
        return none;
    }
}

//  One character of UTF-8 text from "i" on (i moves past it), as the plain
//  letter it is without its accent: nothing for the inverted ! and ?, the bytes as they
//  are for what is not Latin.
std::string fold_char(const std::string& text, size_t& i){
    const unsigned char c = (unsigned char)text[i];
    if (c < 0x80){
        i++;
        if (c == '\n' || c == '\r' || c == '\t'){
            return " ";
        }
        return std::string(1, (char)std::tolower(c));
    }
    //  Two bytes: U+0080 .. U+07FF.
    if ((c & 0xe0) == 0xc0 && i + 1 < text.size()){
        const unsigned code = ((c & 0x1fu) << 6) | ((unsigned char)text[i + 1] & 0x3fu);
        const std::string bytes = text.substr(i, 2);
        i += 2;
        switch (code){
        case 0xa1: case 0xbf:   //  The inverted ! and ?
            return "";
        case 0xaa:              //  The small a above
            return "a";
        case 0xba:              //  The small o above (2.o)
            return "o";
        default:;
        }
        //  U+00C0 .. U+00FF: the letter under the accent.
        static const char LATIN[] =
            "aaaaaaaceeeeiiii"  //  C0 .. CF
            "dnooooo ouuuuyts"  //  D0 .. DF
            "aaaaaaaceeeeiiii"  //  E0 .. EF
            "dnooooo ouuuuyty"; //  F0 .. FF
        if (code >= 0xc0 && code <= 0xff){
            const char letter = LATIN[code - 0xc0];
            return letter == ' ' ? bytes : std::string(1, letter);
        }
        return bytes;
    }
    //  Longer: as it is (Japanese, the three dots).
    size_t length = 1;
    if ((c & 0xf0) == 0xe0){
        length = 3;
    }else if ((c & 0xf8) == 0xf0){
        length = 4;
    }
    const std::string bytes = text.substr(i, length);
    i += length;
    return bytes;
}

bool is_letter(char c){
    return c >= 'a' && c <= 'z';
}

std::string only_letters(const std::string& text){
    std::string ret;
    ret.reserve(text.size());
    for (char c : text){
        if (is_letter(c)){
            ret += c;
        }
    }
    return ret;
}

//  "u.sable" as "usable": without the full stops and commas that stand right
//  between two letters. The game has them there only in "S.S. ANNE" and the
//  like.
std::string without_stray_marks(const std::string& text){
    std::string ret;
    ret.reserve(text.size());
    for (size_t i = 0; i < text.size(); i++){
        const bool mark = text[i] == '.' || text[i] == ',';
        if (mark && i > 0 && i + 1 < text.size() && is_letter(text[i - 1]) && is_letter(text[i + 1])){
            continue;
        }
        ret += text[i];
    }
    return ret;
}

//  How many letters of "letters" have to be changed, added or left out for it
//  to be somewhere in "text": 0 if it is there as it is.
size_t letters_wrong(const std::string& text, const std::string& letters){
    //  A row of the edit distance per letter of the text. It may start and
    //  end anywhere in the text (Sellers).
    std::vector<size_t> row(letters.size() + 1);
    for (size_t i = 0; i < row.size(); i++){
        row[i] = i;
    }
    size_t best = row.back();
    for (char c : text){
        size_t diagonal = row[0];
        for (size_t i = 1; i < row.size(); i++){
            const size_t above = row[i];
            row[i] = std::min({row[i - 1] + 1, above + 1, diagonal + (letters[i - 1] == c ? 0 : 1)});
            diagonal = above;
        }
        best = std::min(best, row.back());
    }
    return best;
}


}



void story_set_language(Language language){
    game_language.store(story_language_supported(language) ? language : Language::English);
}
Language story_language(){
    return game_language.load();
}

bool story_language_supported(Language language){
    return language == Language::English || language == Language::Spanish;
}

std::string story_fold(const std::string& text){
    std::string ret;
    ret.reserve(text.size());
    size_t i = 0;
    while (i < text.size()){
        const std::string part = fold_char(text, i);
        //  One space for any run of them.
        if (part == " " && (ret.empty() || ret.back() == ' ')){
            continue;
        }
        ret += part;
    }
    while (!ret.empty() && ret.back() == ' '){
        ret.pop_back();
    }
    return ret;
}

size_t story_find(const std::string& text, const char* english, size_t* length){
    const Language language = game_language.load();
    if (language != Language::English){
        const std::vector<std::string>* words = word_map(language).find(english);
        if (words != nullptr){
            size_t best = std::string::npos;
            size_t best_length = 0;
            for (const std::string& word : *words){
                const size_t at = text.find(word);
                if (at < best){
                    best = at;
                    best_length = word.size();
                }
            }
            if (length != nullptr){
                *length = best_length;
            }
            return best;
        }
        std::lock_guard<std::mutex> lg(missing_lock);
        missing_words.insert(english);
    }
    if (length != nullptr){
        *length = std::char_traits<char>::length(english);
    }
    return text.find(english);
}

bool story_says(const std::string& text, const char* english){
    if (story_find(text, english) != std::string::npos){
        return true;
    }
    //  Build 0.3.19.5 read "MAJOR is out of usable POKeMON!" as "u.sable"
    //  every time: AGATHA won, and the program went on to LANCE (23 December
    //  2026).
    const std::string text_without = without_stray_marks(text);
    return text_without.size() != text.size() && story_find(text_without, english) != std::string::npos;
}
bool story_says(const std::string& text, const std::string& english){
    return story_says(text, english.c_str());
}

bool story_says_prize(const std::string& text){
    if (!story_says(text, "for winning")){
        return false;
    }
    return story_language() == Language::English ||
        (!story_says(text, "exp") && text.find("puntos") == std::string::npos);
}

bool story_says_next_foe(const std::string& text){
    if (story_language() == Language::English){
        return story_says(text, "about to use");
    }
    return !text.empty() && !story_says(text, "exp") && !story_says(text, "grew to") && !story_says(text, "trying to learn");
}

bool story_says_lost(const std::string& text){
    if (story_says(text, "usable") || story_says(text, "whited") || story_says(text, "blacked")){
        return true;
    }
    if (story_language() != Language::English){
        return false;
    }
    //  The letters of each line, without the names and amounts in it, and
    //  how many of them may be wrong: fewer than any other text of the game
    //  is away from it (pokefirered, 13828 texts: 7, 6, 4, 6, 2 and 10).
    struct Line{
        const char* letters;
        size_t wrong;
    };
    static const Line LINES[] = {
        {"isoutofusablepokemon", 4},
        {"playerlostagainst", 3},
        {"astheprizemoney", 2},
        {"panickedandlost", 3},
        {"whitedout", 1},
        {"youshouldrestoreyourpokemontofullhealth", 4},
    };
    const std::string letters = only_letters(text);
    for (const Line& line : LINES){
        if (letters_wrong(letters, line.letters) <= line.wrong){
            return true;
        }
    }
    return false;
}

bool story_says_disabled(const std::string& text){
    return story_says(text, "is disabled") && text.find("no more") == std::string::npos;
}

bool story_says_cannot_leave(const std::string& text){
    if (story_says(text, "switched") || story_says(text, "switching") || story_says(text, "prevents")){
        return true;
    }
    if (story_language() != Language::English){
        return false;
    }
    //  One letter read wrong must not write a healthy member off: by the
    //  letters, as in story_says_lost(). (pokefirered: every other text of
    //  the party menu is at least 6 letters away from both.)
    const std::string letters = only_letters(text);
    return letters_wrong(letters, "cantbeswitchedout") <= 4 || letters_wrong(letters, "preventsswitching") <= 4;
}

bool story_says_no_hit(const std::string& text){
    //  Of a line without a name: the foe's own would have cost it HP.
    if (story_says(text, "hurt itself")){
        return true;
    }
    const bool spanish = story_language() == Language::Spanish;
    const bool foe = spanish
        ? text.find("enemigo") != std::string::npos || text.find("salvaje") != std::string::npos
        : text.rfind("foe ", 0) == 0 || text.rfind("wild ", 0) == 0;
    if (foe){
        return story_says(text, "avoided the attack") || story_says(text, "evaded the attack");
    }
    //  Read while the game still printed it: "X is paralyzed!" can be the
    //  start of "It can't move!" and of "It may be unable to move!". Taken for
    //  the first: a turn too many without a verdict costs the least. The same
    //  for "The attack of ..." in Spanish, of which the end was read as
    //  "fa116!" (the same tester's log).
    auto ends_with = [&](const char* end){
        const std::string e = end;
        return text.size() >= e.size() && text.compare(text.size() - e.size(), e.size(), e) == 0;
    };
    if (spanish
        ? (ends_with(" esta paralizado!") && !ends_with(" no esta paralizado!")) || text.rfind("el ataqu", 0) == 0 || text.rfind("e1 ataqu", 0) == 0
        : ends_with(" is paralyzed!") || text.find("paralyzed! it c") != std::string::npos
    ){
        return true;
    }
    //  ("Ya no esta congelado!": it moves again. "Pero fallo!" is what "But it
    //  failed!" is in Spanish, of the foe's move as well.)
    return
        story_says(text, "can't move") ||
        story_says(text, "fast asleep") ||
        (story_says(text, "frozen solid") && text.find("no esta congelado") == std::string::npos) ||
        story_says(text, "flinched") ||
        story_says(text, "immobilized") ||
        (!spanish && story_says(text, "attack missed"));
}

namespace{
//  "FLAREON fainted...", by the letters. A name has 10 of them at most, and
//  one of each part may be read wrong.
constexpr size_t LONGEST_NAME = 11;
std::string fainted_walking(){
    return story_language() == Language::Spanish ? "sedebilito" : "fainted";
}
}

bool story_may_say_fainted_walking(const std::string& text){
    const std::string end = fainted_walking();
    const std::string letters = only_letters(story_fold(text));
    if (letters.size() <= LONGEST_NAME){
        return true;
    }
    for (size_t name = 1; name <= LONGEST_NAME; name++){
        const std::string rest = letters.substr(name);
        if (rest.size() <= end.size() && letters_wrong(rest, end.substr(0, rest.size())) <= rest.size() / 4){
            return true;
        }
    }
    return false;
}

bool story_says_fainted_walking(const std::string& text, std::string* name){
    const std::string end = fainted_walking();
    const std::string letters = only_letters(story_fold(text));
    if (letters.size() <= end.size() || letters.size() > end.size() + LONGEST_NAME ||
        letters_wrong(letters.substr(letters.size() - end.size()), end) > 1
    ){
        return false;
    }
    if (name != nullptr){
        *name = letters.substr(0, letters.size() - end.size());
    }
    return true;
}

bool story_same_name(const std::string& name, const std::string& slug){
    const std::string a = only_letters(story_fold(name));
    const std::string b = only_letters(slug);
    return a.size() <= b.size() + 1 && letters_wrong(a, b) <= 1;
}

bool story_front_wore_out(
    const std::string& name, int member, const std::string& seen,
    const std::string& training, const std::set<std::string>& became
){
    if (!training.empty()){
        const std::vector<AutoStoryDex::SpeciesInfo>& all = AutoStoryDex::species();
        const bool known = member >= 0 || std::any_of(all.begin(), all.end(), [&](const AutoStoryDex::SpeciesInfo& info){
            return story_same_name(name, info.slug);
        });
        if (known){
            return story_same_name(name, training) ||
                std::any_of(became.begin(), became.end(), [&](const std::string& slug){ return story_same_name(name, slug); });
        }
    }
    return member <= 0 || (!seen.empty() && story_same_name(name, seen));
}

char story_x_item(const std::string& text){
    //  How the description begins, the letters only. With the ones that come
    //  nearest to them: DIRE HIT, and the vitamins (0).
    struct Item{
        char item;
        const char* letters;
    };
    static const std::vector<Item> ENGLISH{
        {'A', "raisestheattackstatofpokemoninbattle"},
        {'D', "raisesthedefensestatofpokemoninbattle"},
        {'P', "raisesthespeedstatofpokemoninbattle"},
        {'Y', "raisestheaccuracystatofpokemoninbattle"},
        {'S', "raisesthespatkstatofpokemoninbattle"},
        {0, "raisesthecriticalhitratioofpokemoninbattle"},
        {0, "itraisesthebaseattackstatofonepokemon"},
        {0, "itraisesthebasedefensestatofonepokemon"},
        {0, "itraisesthebasespeedstatofonepokemon"},
        {0, "itraisesthebasespatkstatofonepokemon"},
        {0, "itraisesthebasespdefstatofonepokemon"},
    };
    static const std::vector<Item> SPANISH{
        {'A', "aumentaelataqueencombate"},
        {'D', "aumentaladefensaencombate"},
        {'P', "aumentalavelocidadencombate"},
        {'Y', "aumentalaprecisiondelosataquesencombate"},
        {'S', "aumentaelatespencombate"},
        {0, "aumentaelindicedegolpecriticoencombate"},
        {0, "bebidaqueaumentaelataquedeunpokemon"},
        {0, "bebidaqueaumentaladefensadeunpokemon"},
        {0, "bebidaquesubelavelocidaddeunpokemon"},
        {0, "bebidaquesubeelatespdeunpokemon"},
        {0, "bebidaqueaumentaladefespdeunpokemon"},
    };
    const std::vector<Item>& items = story_language() == Language::Spanish ? SPANISH : ENGLISH;
    const std::string letters = only_letters(text);
    size_t best = std::string::npos;
    size_t next = std::string::npos;
    char item = 0;
    for (const Item& x : items){
        const size_t wrong = letters_wrong(letters, x.letters);
        if (wrong < best){
            next = best;
            best = wrong;
            item = x.item;
        }else{
            next = std::min(next, wrong);
        }
    }
    //  At most one letter in five wrong, and clearly nearer than any other.
    return best <= 5 && best + 2 <= next ? item : (char)0;
}

std::string story_field_move_described(const std::string& text){
    //  The letters of every description that the party menu has (the game's
    //  own texts), the ones the story does not use as well ("").
    struct FieldMove{
        const char* move;
        const char* letters;
    };
    static const std::vector<FieldMove> ENGLISH{
        {"CUT", "cutatreeorgrass"},
        {"FLY", "flytoaknowntown"},
        {"SURF", "travelonwater"},
        {"STRENGTH", "moveheavyboulders"},
        {"FLASH", "lightupdarkness"},
        {"ROCK SMASH", "shatteracrackedrock"},
        {"WATERFALL", "climbawaterfall"},
        {"", "escapefromhere"},
        {"", "lurewildpokemon"},
        {"", "sharehp"},
        {"", "returntoahealingspot"},
    };
    static const std::vector<FieldMove> SPANISH{
        {"CUT", "cortaarbolesyhierba"},
        {"FLY", "vaaunlugarconocido"},
        {"SURF", "nadaporelagua"},
        {"STRENGTH", "muevepesadasrocas"},
        {"FLASH", "iluminazonasoscuras"},
        {"ROCK SMASH", "destrozarocas"},
        {"WATERFALL", "remontacascadas"},
        {"", "cavaparaescapar"},
        {"", "atraepkmnsalvajes"},
        {"", "comparteps"},
        {"", "vaaunlugardecura"},
    };
    const std::vector<FieldMove>& moves = story_language() == Language::Spanish ? SPANISH : ENGLISH;
    const std::string letters = only_letters(text);
    const FieldMove* found = nullptr;
    size_t best = std::string::npos;
    size_t next = std::string::npos;
    for (const FieldMove& x : moves){
        //  At most one letter in three wrong. (Of any other, not as the next
        //  nearest either: the seven letters of "Share HP" are never far away.)
        const size_t wrong = letters_wrong(letters, x.letters);
        if (wrong * 3 > std::char_traits<char>::length(x.letters)){
            continue;
        }
        if (wrong < best){
            next = best;
            best = wrong;
            found = &x;
        }else{
            next = std::min(next, wrong);
        }
    }
    //  Clearly nearer than any other.
    if (found == nullptr || best + 2 > next){
        return "";
    }
    return found->move;
}

std::vector<std::string> story_words_missing(){
    std::lock_guard<std::mutex> lg(missing_lock);
    return std::vector<std::string>(missing_words.begin(), missing_words.end());
}

Language story_language_from_menu(const std::string& text, int needed){
    //  The words of the load menu (CONTINUE, NEW GAME, OPTION) and of the
    //  start menu (BAG, SAVE, EXIT) in each language of the game, as whole
    //  words (main_menu.c, start_menu.c; the game's own text). Not the
    //  German start menu's OPTION: the same as the English word.
    struct MenuWords{
        Language language;
        std::vector<const char*> words;
    };
    static const MenuWords MENUS[] = {
        {Language::English, {"continue", "new game", "option", "bag", "save", "exit"}},
        {Language::Spanish, {"continuar", "partida nueva", "opciones", "mochila", "guardar", "salir"}},
        {Language::French,  {"continuer", "nouvelle partie", "options", "sac", "sauver", "retour"}},
        {Language::German,  {"weiter", "neues spiel", "optionen", "beutel", "sichern", "beenden"}},
        {Language::Italian, {"continua", "nuovo gioco", "opzioni", "zaino", "salva", "esci"}},
    };
    //  " word word ": letters and digits, one space between.
    std::string words = " ";
    for (char c : story_fold(text)){
        const bool letter = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (letter){
            words += c;
        }else if (words.back() != ' '){
            words += ' ';
        }
    }
    if (words.back() != ' '){
        words += ' ';
    }
    Language best = Language::None;
    int most = 0;
    bool tie = false;
    for (const MenuWords& menu : MENUS){
        int count = 0;
        for (const char* word : menu.words){
            count += words.find(std::string(" ") + word + " ") != std::string::npos ? 1 : 0;
        }
        if (count > most){
            best = menu.language;
            most = count;
            tie = false;
        }else if (count == most && count > 0){
            tie = true;
        }
    }
    return most >= needed && !tie ? best : Language::None;
}

const std::vector<StoryWord>& story_word_table(Language language){
    switch (language){
    case Language::Spanish:
        return spanish_words();
    default:
        return no_words();
    }
}



std::string story_words_test_failures(){
    std::string failures;
    auto check = [&](bool ok, const std::string& what){
        if (!ok){
            failures += what + "\n";
        }
    };
    const Language before = story_language();

    //  The folding: case, accents, the inverted marks, line breaks.
    check(story_fold("\xc2\xa1" "Subi\xc3\xb3 al NIVEL\n12!") == "subio al nivel 12!", "fold: " + story_fold("\xc2\xa1" "Subi\xc3\xb3 al NIVEL\n12!"));
    check(story_fold("POK\xc3\xa9MON  \xc2\xbf" "Qu\xc3\xa9?") == "pokemon que?", "fold: " + story_fold("POK\xc3\xa9MON  \xc2\xbf" "Qu\xc3\xa9?"));
    check(story_fold("Ca\xc3\xb1" "a") == "cana", "fold: the n with tilde");

    //  English: the English words themselves.
    story_set_language(Language::English);
    check(story_says("charmander grew to lv. 12!", "grew to"), "English: grew to");
    check(!story_says("charmander subio al nivel 12!", "grew to"), "English: no Spanish words");
    check(story_says(story_fold("CHARMANDER gained 123 EXP. Points!"), "exp"), "English: the EXP text");
    size_t length = 0;
    check(story_find("it restores the hp by 200 points", " by ", &length) == 18 && length == 4, "English: find with length");
    //  The field moves: as they are, and as two testers' logs have them.
    {
        struct Line{
            const char* text;
            const char* move;
        };
        static const Line LINES[] = {
            {"cut a tree or grass.", "CUT"},
            {"cut o trae or grgbs,", "CUT"},
            {"fly to a known town.", "FLY"},
            {"travel on water.", "SURF"},
            {"trowal on watar,", "SURF"},
            {"move heavy boulders.", "STRENGTH"},
            {"light up darkness.", "FLASH"},
            {"shatter a cracked rock.", "ROCK SMASH"},
            {"climb a waterfall.", "WATERFALL"},
            {"climb a watarfall,", "WATERFALL"},
            {"escape from here.", ""},
            {"lure wild pokemon.", ""},
            {"share hp.", ""},
            {"return to a healing spot.", ""},
            {"efpoc zapdo . lu5r", ""},
            {"", ""},
        };
        for (const Line& line : LINES){
            const std::string move = story_field_move_described(line.text);
            check(move == line.move, std::string("English: field move \"") + line.text + "\": \"" + move + "\"");
        }
    }
    //  A full stop read inside a word, and those that belong in the text.
    check(story_says("major is out of u.sable pokemon!", "usable"), "English: u.sable");
    check(story_says("the wild pidgey evolv,ed into pidgeotto!", "evolved into"), "English: a comma in a word");
    check(!story_says("it is an item. use it.", "itemuse"), "English: a full stop between two words");
    check(story_says("the s.s. anne has set sail.", "s.s. anne"), "English: s.s. anne");

    //  A battle that is lost: the game's own lines, and as they were read or
    //  may be read.
    for (const char* text : {
        "major is out of usable pokemon!",
        "major is out of u.sable pokemon!",
        "major is 0ut 0f usahle p0kemon!",
        "ajor is out of uable pokemon!",
        "player lost against elite four agatha!",
        "p layer 1ost agalnst elite four agatha!",
        "major paid $9900 as the prize money...",
        "major paid $9900 as the pri2e money...",
        "major panicked and lost $500...",
        "major panlcked and iost $500...",
        "major whited out!",
        "major whlted out!",
        "major blacked out!",
        "first, you should restore your pokemon to full health.",
        "first, you shou1d resfore your pokemon to fu1l health.",
    }){
        check(story_says_lost(text), std::string("English: lost: ") + text);
    }
    //  ... and lines that come near, of battles that are not.
    for (const char* text : {
        "",
        "... ... ... ...",
        "player defeated elite four agatha!",
        "major got $9900 for winning!",
        "gengar used hypnosis!",
        "the wild pidgey fled!",
        "foe misdreavus's perish count fell to 3!",
        "charizard's attack missed!",
        "you should be able to win prize money.",
        "if you win, you earn prize money, and your pokemon will grow.",
        "it won't have any effect.",
        "your pokemon have been healed to perfect health.",
        "would you like me to heal your pokemon back to perfect health?",
        "articuno is out of energy!",
    }){
        check(!story_says_lost(text), std::string("English: not lost: ") + text);
    }

    //  The party menu in a battle: the one that is out cannot leave, and the
    //  other reasons why a pick does not come in.
    check(story_says_cannot_leave("venusaur can't be switched out!"), "English: can't be switched out");
    check(story_says_cannot_leave("wobbuffet's shadow tag prevents switching!"), "English: prevents switching");
    check(story_says_cannot_leave("trapinch's arena trap prevents swltching!"), "English: prevents swltching");
    check(story_says_cannot_leave("venusaur can't be swltched 0ut!"), "English: can't be swltched 0ut");
    check(story_says_cannot_leave("wobbuffet's shadow tag prevente swltching!"), "English: prevente swltching");
    for (const char* text : {
        "",
        "electrode has no energy left to battle!",
        "electrode ha5 no enerqy lefl to baffle!",
        "electrode is already in battle!",
        "electrode has already been selected.",
        "an egg can't battle!",
        "do what with electrode?",
        "choose a pokemon.",
    }){
        check(!story_says_cannot_leave(text), std::string("English: can leave: ") + text);
    }

    //  A turn in which the player's own move could not take any HP.
    for (const char* text : {
        "venusaur is paralyzed! it can't move!",
        "venusaur is paralyzed! it c",
        "venusaur is paralyzed!",
        "venusaur is fast asleep.",
        "venusaur is frozen solid!",
        "venusaur flinched!",
        "venusaur is immobilized by love!",
        "it hurt itself in its confusion!",
        "venusaur's attack missed!",
        "foe vileplume avoided the attack!",
        "wild pidgey evaded the attack!",
    }){
        check(story_says_no_hit(text), std::string("English: no hit: ") + text);
    }
    for (const char* text : {
        "",
        "venusaur is paralyzed! it may be unable to move!",
        "foe vileplume is paralyzed! it can't move!",
        "foe vileplume is paralyzed!",
        "venusaur is already paralyzed!",
        "wild pidgey is fast asleep.",
        "foe vileplume flinched!",
        "foe vileplume's attack missed!",
        "venusaur avoided the attack!",
        "venusaur evaded the attack!",
        "venusaur used cut!",
        "it's not very effective...",
        "but it failed!",
    }){
        check(!story_says_no_hit(text), std::string("English: not \"no hit\": ") + text);
    }

    //  The X items, and what comes near them.
    struct Item{
        const char* text;
        char item;
    };
    auto check_items = [&](const std::vector<Item>& items, const std::string& language){
        for (const Item& x : items){
            const char item = story_x_item(story_fold(x.text));
            check(item == x.item, language + ": X item '" + std::string((size_t)(item != 0), item) + "': " + x.text);
        }
    };
    check_items({
        {"Raises the ATTACK stat of\nPOK\xc3\xa9MON in battle. Wears off\nif the POK\xc3\xa9MON is withdrawn.", 'A'},
        {"raises the attaek stat 0f pokmon in battle. wears off", 'A'},
        {"Raises the DEFENSE stat of\nPOK\xc3\xa9MON in battle. Wears off\nif the POK\xc3\xa9MON is withdrawn.", 'D'},
        {"Raises the SPEED stat of\nPOK\xc3\xa9MON in battle. Wears off\nif the POK\xc3\xa9MON is withdrawn.", 'P'},
        {"Raises the accuracy stat of\nPOK\xc3\xa9MON in battle. Wears off\nif the POK\xc3\xa9MON is withdrawn.", 'Y'},
        {"Raises the SP. ATK stat of\nPOK\xc3\xa9MON in battle. Wears off\nif the POK\xc3\xa9MON is withdrawn.", 'S'},
        {"Raises the critical-hit ratio of\nPOK\xc3\xa9MON in battle. Wears off\nif the POK\xc3\xa9MON is withdrawn.", 0},
        {"A nutritious drink for POK\xc3\xa9MON.\nIt raises the base ATTACK stat\nof one POK\xc3\xa9MON.", 0},
        {"A nutritious drink for POK\xc3\xa9MON.\nIt raises the base SPEED stat\nof one POK\xc3\xa9MON.", 0},
        {"A spray-type wound medicine.\nIt restores the HP of one\nPOK\xc3\xa9MON by 20 points.", 0},
        {"", 0},
    }, "English");

    check(story_says_next_foe(story_fold("ELITE FOUR AGATHA is\nabout to use HAUNTER.")), "English: the next foe");
    check(!story_says_next_foe(story_fold("VENUSAUR gained\n1234 EXP. Points!")), "English: not the next foe");

    //  Spanish: the table (the game's own lines, folded).
    story_set_language(Language::Spanish);
    check(story_language() == Language::Spanish, "Spanish: set");
    check(story_says(story_fold("\xc2\xa1" "Derrotaste a ENTRENADOR BRUNO!"), "defeated"), "Spanish: defeated");
    check(story_says(story_fold("\xc2\xbf" "Usas el siguiente POK\xc3\xa9MON?"), "next"), "Spanish: next");
    check(!story_says_next_foe(story_fold("\xc2\xa1" "IVYSAUR gan\xc3\xb3 54\npuntos de EXP.!")), "Spanish: not the next foe");
    check(story_says(story_fold("Medicina en spray, que cura heridas y restaura 200 PS de un POK\xc3\xa9MON."), "point"), "Spanish: point");
    length = 0;
    const std::string potion = story_fold("restaura 200 PS de un POK\xc3\xa9MON.");
    const size_t at = story_find(potion, " by ", &length);
    check(at == 0 && potion.substr(at + length, 3) == "200", "Spanish: the number after the words of \" by \"");
    check(!story_says(story_fold("Es la mejor. Atrapa siempre al POK\xc3\xa9MON."), "camouflage"), "Spanish: no camouflage in the Master Ball");
    check(story_says_lost(story_fold("\xc2\xa1" "A MAJOR no le que.dan POK\xc3\xa9MON!")), "Spanish: lost");
    check(!story_says_lost(story_fold("\xc2\xa1" "Derrotaste a ENTRENADOR BRUNO!")), "Spanish: not lost");
    check(story_says_cannot_leave(story_fold("\xc2\xa1" "No se puede cambiar a \nVENUSAUR!")), "Spanish: can't be switched out");
    check(story_says_cannot_leave(story_fold("\xc2\xa1" "SOMBRATRAMPA de WOBBUFFET\nimpide el cambio!")), "Spanish: prevents switching");
    check(!story_says_cannot_leave(story_fold("\xc2\xa1" "A ELECTRODE no le quedan\nfuerzas para luchar!")), "Spanish: no energy left");
    check(!story_says_cannot_leave(story_fold("\xc2\xa1" "ELECTRODE ya est\xc3\xa1\nluchando!")), "Spanish: already in battle");
    //  The game's own lines ("\n": the line break), and as a tester's run
    //  read them (26 December 2026): which words they say, and which not.
    struct SpanishLine{
        const char* text;
        std::vector<const char*> says;
        std::vector<const char*> says_not;
    };
    const SpanishLine SPANISH_LINES[] = {
        //  A battle.
        {"\xc2\xa1" "IVYSAUR gan\xc3\xb3 54\npuntos de EXP.!", {"exp"}, {"explosion", "grew to"}},
        {"ivysaur gano_77 puntos de exp.!", {"exp"}, {}},
        {"\xc2\xa1" "ROJO gan\xc3\xb3 480$!", {"for winning"}, {"exp"}},
        {"\xc2\xa1" "BULBASAUR subi\xc3\xb3 al\nnivel 6!", {"grew to"}, {"exp"}},
        {"bulbasaur subio a1 nivel 6!", {"grew to"}, {}},
        {"\xc2\xa1" "REFLEJO de POK\xc3\xa9MON\nenemigo subi\xc3\xb3 algo DEFENSA!", {}, {"grew to"}},
        {"\xc2\xa1" "Enhorabuena! \xc2\xa1" "Tu BULBASAUR\nse ha convertido en IVYSAUR!", {"evolved into"}, {}},
        {"IVYSAUR, \xc2\xbf" "quieres \ncambiar de POK\xc3\xa9MON?", {"change", "switch"}, {}},
        {"juan, quieres cambiar de pokmon?", {"change", "switch"}, {}},
        {"\xc2\xa1" "Ya est\xc3\xa1!\n\xc2\xa1" "PIDGEY atrapado!", {"gotcha", "was caught"}, {}},
        {"\xc2\xa1" "Vaya! \xc2\xa1" "Parec\xc3\xad" "a que lo\nhab\xc3\xad" "as atrapado!", {}, {"gotcha", "was caught"}},
        {"ONIX ya est\xc3\xa1\nquemado.", {}, {"gotcha", "was caught"}},
        {"\xc2\xa1" "PIDGEY ya est\xc3\xa1\nconfuso!", {}, {"gotcha", "was caught", "already"}},
        {"PIDGEY fue enviado al PC\nde BILL.", {"transferred"}, {}},
        {"\xc2\xa1" "METAPOD es el POK\xc3\xa9MON enviado\npor CAZABICHOS JAIME!", {}, {"transferred"}},
        {"\xc2\xa1" "Esquiv\xc3\xb3 la BALL! \xc2\xa1" "No has podido\natrapar a este POK\xc3\xa9MON!", {"dodged"}, {"gotcha", "was caught"}},
        {"\xc2\xa1" "PIDGEY esquiv\xc3\xb3\nel ataque!", {}, {"dodged"}},
        {"\xc2\xa1" "IVYSAUR no puede usar\nPLACAJE por culpa de ANULACI\xc3\x93N!", {"is disabled"}, {}},
        {"\xc2\xa1" "PLACAJE de IVYSAUR\nfue desactivado con ANULACI\xc3\x93N!", {}, {"is disabled"}},
        {"\xc2\xa1" "IVYSAUR se\nha liberado de ANULACI\xc3\x93N!", {}, {"is disabled"}},
        {"ENCARGADO: \xc2\xa1No te quedan m\xc3\xa1s\nSAFARI BALLS! \xc2\xa1Se acab\xc3\xb3 el tiempo!", {"game over", "out of", "safari"}, {}},
        {"\xc2\xa1" "Esto se acab\xc3\xb3!", {}, {"game over"}},
        //  The party menu.
        {"PIDGEY seleccionado.", {"do what"}, {"already", "energy"}},
        {"PIDGEY ya ha sido \nseleccionado.", {"already"}, {"energy"}},
        {"\xc2\xa1" "PIDGEY ya est\xc3\xa1\nluchando!", {"already"}, {"gotcha", "energy"}},
        {"PIDGEY ya conoce\nGOLPE A\xc3\x89REO.", {"already"}, {"learned"}},
        {"No puede aprender\nGOLPE A\xc3\x89REO.", {"can't", "cannot"}, {"learned", "wants"}},
        //  The bag.
        {"Aumenta el ATAQUE en combate.\nAl cambiar de POK\xc3\xa9MON, el efecto\ndesaparece.", {"attack", "in battle", "wears off"}, {"base attack", "base atta", "accuracy"}},
        {"Aumenta la PRECISI\xc3\x93N de los\nataques en combate. Al cambiar\nde POK\xc3\xa9MON, el efecto desaparece.", {"accuracy", "in battle"}, {"attack"}},
        {"Aumenta la DEFENSA en combate.\nAl cambiar de POK\xc3\xa9MON, el efecto\ndesaparece.", {"defense", "in battle"}, {"base defense", "base defen"}},
        {"Nutritiva bebida que aumenta\nel ATAQUE de un POK\xc3\xa9MON.", {"base", "base attack", "base atta"}, {"in battle"}},
        {"Nutritiva bebida que aumenta\nla DEFENSA de un POK\xc3\xa9MON.", {"base", "base defense", "base defen"}, {"in battle"}},
        {"Extra\xc3\xb1o tipo de hueso. Suelen\nllevarlo CUBONE o MAROWAK.\nAumenta el ATAQUE.", {}, {"base attack", "base atta"}},
        {"Al llevarlo, se toman puntos\nde EXP. de los combates,\nsin que haya que luchar.", {"share of"}, {}},
        {"Al llevarlo, ganar\xc3\xa1s muchos m\xc3\xa1s\npuntos de EXP. en combate.\nEst\xc3\xa1 lleno de felicidad.", {}, {"share of"}},
        {"Curiosa piedra que hace\nevolucionar a especies de POK\xc3\xa9MON.\nEs roja como el sol.", {"evolve", "as the sun"}, {}},
        {"El POK\xc3\xa9MON que lleve esta piedra\nm\xc3\xa1gica no evolucionar\xc3\xa1.", {}, {"evolve"}},
        {"Restaura completamente\nlos PP de todos los ataques\nde un POK\xc3\xa9MON.", {"all moves", "pp of all", "of all"}, {"selected move", "fully restores"}},
        {"Restaura 10 PP del ataque\nque elijas de un POK\xc3\xa9MON.", {"selected move"}, {"all moves", "of all"}},
        //  The PC (the second one: after the scroll).
        {"Acceso al Sistema de\nAlmacenamiento de POK\xc3\xa9MON", {"storage system", "system opened"}, {"accessed", "withdraw", "deposit"}},
        {"Almacenamiento de POK\xc3\xa9MON\nconcedido.", {"storage system", "system opened"}, {"accessed", "withdraw", "deposit"}},
        {"Accedi\xc3\xb3 al PC de BILL.", {"accessed"}, {"storage system"}},
        {"Pasar un POK\xc3\xa9MON guardado en \nalguna CAJA a tu equipo.", {"withdraw"}, {"deposit", "stored in", "move items"}},
        {"Guardar alg\xc3\xban POK\xc3\xa9MON de tu\nequipo en una CAJA.", {"deposit"}, {"withdraw", "stored in", "move items"}},
        {"Ordenar los POK\xc3\xa9MON de las\nCAJAS y de tu equipo.", {"stored in"}, {"withdraw", "deposit", "move items"}},
        {"Mover los objetos de los POK\xc3\xa9MON\nde las CAJAS o de tu equipo.", {"move items"}, {"withdraw", "deposit", "stored in"}},
        //  Saving over another game (after the scroll).
        {"de la partida incluyendo los\nobjetos y los POK\xc3\xa9MON.", {"adventure"}, {"sure", "overwrite"}},
    };
    for (const SpanishLine& line : SPANISH_LINES){
        const std::string text = story_fold(line.text);
        for (const char* words : line.says){
            check(story_says(text, words), "Spanish: \"" + text + "\" says: " + words);
        }
        for (const char* words : line.says_not){
            check(!story_says(text, words), "Spanish: \"" + text + "\" does not say: " + words);
        }
    }
    for (const char* text : {
        "\xc2\xa1" "A ROJO no le\nquedan POK\xc3\xa9MON!",
        "a juan no le quedan pokmon!",
        "\xc2\xa1" "A ROJO no le quedan\nm\xc3\xa1s POK\xc3\xa9MON!",
        "\xc2\xa1Has perdido contra\nCAMPE\xc3\x93N AZUL!",
        "\xc2\xa1" "ROJO tuvo que pagar\n480$!...",
        "\xc2\xa1" "ROJO se ha asustado\ny ha perdido 480$!...",
        "\xc2\xa1" "ROJO est\xc3\xa1 fuera\nde combate!",
        "Primero, deber\xc3\xad" "as devolverles\nla forma a tus POK\xc3\xa9MON.",
    }){
        check(story_says_lost(story_fold(text)), "Spanish: lost: " + story_fold(text));
    }
    for (const char* text : {
        "",
        "\xc2\xa1" "A ONIX no le quedan\nm\xc3\xa1s movimientos!",
        "\xc2\xa1" "A PIDGEY no le quedan\nfuerzas para luchar!",
        "\xc2\xa1" "Fuera de combate!",
        "\xc2\xa1" "Derrotaste a\nL\xc3\x8d" "DER BROCK!",
    }){
        check(!story_says_lost(story_fold(text)), "Spanish: not lost: " + story_fold(text));
    }
    //  A turn without a hit: the game's lines, and as a tester's run read
    //  them, also with the end not printed yet (28 December 2026).
    for (const char* text : {
        "\xc2\xa1" "VENUSAUR est\xc3\xa1 paralizado!\n\xc2\xa1No se puede mover!",
        "venusaur esta paralizado! no se puede mover",
        "venusaur esta paralizado! no s",
        "venusaur esta paralizado! no",
        "venusaur esta paralizado!",
        "el ataque de venusaur fa116!",
        "e1 ataqu",
        "VENUSAUR est\xc3\xa1\ndormido como un tronco.",
        "\xc2\xa1VENUSAUR est\xc3\xa1\ncongelado!",
        "\xc2\xa1VENUSAUR retrocedi\xc3\xb3!",
        "\xc2\xa1" "El amor impide que\nVENUSAUR ataque!",
        "\xc2\xa1" "Est\xc3\xa1 tan confuso que se\nhiri\xc3\xb3 a s\xc3\xad mismo!",
        "\xc2\xa1" "El ataque de\nVENUSAUR fall\xc3\xb3!",
        "\xc2\xa1VILEPLUME enemigo evit\xc3\xb3\nel ataque!",
        "\xc2\xa1PIDGEY salvaje esquiv\xc3\xb3\nel ataque!",
    }){
        check(story_says_no_hit(story_fold(text)), "Spanish: no hit: " + story_fold(text));
    }
    for (const char* text : {
        "",
        "\xc2\xa1" "VENUSAUR est\xc3\xa1 paralizado!\n\xc2\xa1Quiz\xc3\xa1s no se mueva!",
        "venusaur esta paralizado! qui",
        "vileplume enemigo esta paralizado!",
        "ataque de venusaur subio!",
        "\xc2\xa1VILEPLUME enemigo est\xc3\xa1 paralizado!\n\xc2\xa1No se puede mover!",
        "PIDGEY salvaje est\xc3\xa1\ndormido como un tronco.",
        "\xc2\xa1VENUSAUR ya\nno est\xc3\xa1 paralizado!",
        "\xc2\xa1VENUSAUR ya\nno est\xc3\xa1 congelado!",
        "\xc2\xa1" "El ataque de\nVILEPLUME enemigo fall\xc3\xb3!",
        "\xc2\xa1VENUSAUR evit\xc3\xb3\nel ataque!",
        "\xc2\xa1VENUSAUR us\xc3\xb3\nCORTE!",
        "vileplume enemigo uso paralizador!",
        "\xc2\xa1Pero fall\xc3\xb3!",
    }){
        check(!story_says_no_hit(story_fold(text)), "Spanish: not \"no hit\": " + story_fold(text));
    }
    //  The X items, also as Pokemon Automation's reader gives pictures of
    //  them in the game's font: the Q of ATAQUE and the D of VELOCIDAD.
    check_items({
        {"Aumenta el ATAQUE en combate.\nAl cambiar de POK\xc3\xa9MON, el efecto\ndesaparece.", 'A'},
        {"aumenta el ataoue en combate. al cambiar de pokemon, el efecto desaparece.", 'A'},
        {"aumenta el ataqle en combate. al cambiar de pokemon, el efecto desaparece.", 'A'},
        {"aumenta el ataole en combate. a1 cambiar de pokemon, el efecto desaparece.", 'A'},
        {"aumenta el atague en combate. al cambiar de pokemon, el efecto desaparece.", 'A'},
        {"Aumenta la DEFENSA en combate.\nAl cambiar de POK\xc3\xa9MON, el efecto\ndesaparece.", 'D'},
        {"Aumenta la VELOCIDAD en combate.\nAl cambiar de POK\xc3\xa9MON, el efecto\ndesaparece.", 'P'},
        {"aumenta la velocioao en combate. al cambiar de pokemon, el efecto desaparece.", 'P'},
        {"Aumenta la PRECISI\xc3\x93N de los\nataques en combate. Al cambiar\nde POK\xc3\xa9MON, el efecto desaparece.", 'Y'},
        {"Aumenta el AT. ESP. en combate.\nAl cambiar de POK\xc3\xa9MON, el efecto\ndesaparece.", 'S'},
        {"aumenta el indice de golpe eritico en combate. al cambiar de pokemon, el efecto desaparece.", 0},
        {"Nutritiva bebida que aumenta\nel ATAQUE de un POK\xc3\xa9MON.", 0},
        {"nutritiva bebida que aumenta el ataqlie de un pokemon.", 0},
        {"Extra\xc3\xb1o tipo de hueso. Suelen\nllevarlo CUBONE o MAROWAK.\nAumenta el ATAQUE.", 0},
        {"", 0},
    }, "Spanish");
    //  A trainer is beaten when the prize money comes, not when the first of
    //  the Pokemon faints (a tester's run, 26 December 2026: "The trainer is
    //  beaten: ivysaur gano 157 puntos de exp.!").
    check(story_says_prize(story_fold("\xc2\xa1" "JUAN gan\xc3\xb3\n123$!")), "Spanish: the prize money");
    check(story_says_prize("juan gano o!"), "Spanish: the prize money, the amount read wrong");
    check(!story_says_prize(story_fold("\xc2\xa1" "IVYSAUR gan\xc3\xb3 157\npuntos de EXP.!")), "Spanish: the EXP is no prize");
    check(!story_says_prize("ivysaur gano 157 puntos de ekp.!"), "Spanish: nor with a letter read wrong");
    //  The field moves, as the party menu describes them.
    {
        struct Line{
            const char* text;
            const char* move;
        };
        static const Line LINES[] = {
            {"Corta \xc3\xa1rboles y hierba.", "CUT"},
            {"Va a un lugar conocido.", "FLY"},
            {"Nada por el agua.", "SURF"},
            {"Mueve pesadas rocas.", "STRENGTH"},
            {"Ilumina zonas oscuras.", "FLASH"},
            {"Destroza rocas.", "ROCK SMASH"},
            {"Remonta cascadas.", "WATERFALL"},
            //  How a tester's log has FLY, 27 times out of 27.
            {"%a a un lugar sonocido.", "FLY"},
            //  TELEPORT is the one nearest to it.
            {"Va a un lugar de cura.", ""},
            {"%a a un lugar de sura.", ""},
            {"Cava para escapar.", ""},
            {"Atrae PKMN salvajes.", ""},
            {"Comparte PS.", ""},
            //  No field move under the cursor: the party slots behind it.
            {" artici nu5", ""},
            {" artici l nu5", ""},
            {"", ""},
        };
        for (const Line& line : LINES){
            const std::string text = story_fold(line.text);
            const std::string move = story_field_move_described(text);
            check(move == line.move, "Spanish: field move \"" + text + "\": \"" + move + "\"");
        }
    }
    //  A word without Spanish: the English one, and the list says so.
    check(story_says("no such words xyzzy", "xyzzy"), "Spanish: an English word without Spanish");
    bool listed = false;
    for (const std::string& word : story_words_missing()){
        listed |= word == "xyzzy";
    }
    check(listed, "Spanish: the missing word is listed");
    {
        std::lock_guard<std::mutex> lg(missing_lock);
        missing_words.erase("xyzzy");
    }

    //  The table: every entry folded already (lower case ASCII, no "|" at
    //  either end, no empty alternative), no English words twice.
    std::set<std::string> seen;
    for (const StoryWord& word : story_word_table(Language::Spanish)){
        const std::string words = word.words;
        bool plain = !words.empty() && words.front() != '|' && words.back() != '|' && words.find("||") == std::string::npos;
        for (char c : words){
            plain &= (unsigned char)c < 0x80 && !(c >= 'A' && c <= 'Z');
        }
        check(plain, std::string("table: not folded: ") + word.english);
        check(seen.insert(word.english).second, std::string("table: twice: ") + word.english);
    }
    check(story_word_table(Language::English).empty(), "table: none for English");

    //  The menus.
    check(story_language_from_menu("CONTINUE NEW GAME OPTION", 2) == Language::English, "menu: English load menu");
    check(story_language_from_menu("CONTINUAR PARTIDA NUEVA OPCIONES", 2) == Language::Spanish, "menu: Spanish load menu");
    check(story_language_from_menu("POK\xc3\xa9" "DEX POK\xc3\xa9MON MOCHILA ROJO GUARDAR OPCIONES SALIR", 2) == Language::Spanish, "menu: Spanish start menu");
    check(story_language_from_menu("CONTINUER NOUVELLE PARTIE OPTIONS", 2) == Language::French, "menu: French load menu");
    check(story_language_from_menu("POK\xc3\xa9" "DEX POK\xc3\xa9MON BEUTEL ROT SICHERN OPTION. BEENDEN", 2) == Language::German, "menu: German start menu");
    check(story_language_from_menu("CONTINUA NUOVO GIOCO OPZIONI", 2) == Language::Italian, "menu: Italian load menu");
    check(story_language_from_menu("the dots ...", 2) == Language::None, "menu: nothing");
    check(story_language_from_menu("SALIR", 2) == Language::None, "menu: one word is not enough");

    //  Unsupported languages read as English.
    story_set_language(Language::French);
    check(story_language() == Language::English, "French: English words");

    story_set_language(before);
    return failures;
}


}
}
}
