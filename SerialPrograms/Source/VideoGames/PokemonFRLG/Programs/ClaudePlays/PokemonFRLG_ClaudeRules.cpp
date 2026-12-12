/*  Pokemon FRLG: what Claude may not do
 *
 *  AIPlaysAll's own (experimental).
 *
 *  The words come from the English texts of FireRed and LeafGreen (the
 *  menus and questions of the decompilation, pret/pokefirered): what is on
 *  the screen just before the press that cannot be undone. For a game in
 *  another language (Spanish, French, German, Italian, Japanese) that
 *  language's words are checked as well (LOCAL_WORDS): not yet read off a
 *  console, so a word that is wrong only lets a press through, as before.
 *  The cursor is
 *  not read, so a screen with such a word refuses every A on it: in a mart
 *  Claude can only leave (B), not choose BUY or SELL.
 *
 */

#include <cctype>
#include "PokemonFRLG_ClaudeRules.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


ClaudeRules ClaudeRules::none(){
    ClaudeRules rules;
    rules.no_release = false;
    rules.no_shop = false;
    rules.no_trade = false;
    rules.no_toss = false;
    rules.no_options = false;
    rules.no_nickname = false;
    rules.no_team_order = false;
    rules.no_new_game = false;
    return rules;
}

bool ClaudeRules::any() const{
    return no_release || no_shop || no_trade || no_toss ||
        no_options || no_nickname || no_team_order || no_new_game;
}


namespace{

//  The plain letter of the UTF-8 letter C3 "next" (either case), 0 for
//  one that is not an accented letter of these games' languages (the e of
//  POKeMON, the vowels with accents, umlauts and circumflexes, c with a
//  cedilla, n with a tilde). The sharp s is "ss" (rule_words()).
char unaccented(unsigned char next){
    switch (next){
    case 0x80: case 0x81: case 0x82: case 0x84:
    case 0xA0: case 0xA1: case 0xA2: case 0xA4: return 'a';
    case 0x87: case 0xA7: return 'c';
    case 0x88: case 0x89: case 0x8A: case 0x8B:
    case 0xA8: case 0xA9: case 0xAA: case 0xAB: return 'e';
    case 0x8C: case 0x8D: case 0x8E: case 0x8F:
    case 0xAC: case 0xAD: case 0xAE: case 0xAF: return 'i';
    case 0x92: case 0x93: case 0x94: case 0x96:
    case 0xB2: case 0xB3: case 0xB4: case 0xB6: return 'o';
    case 0x99: case 0x9A: case 0x9B: case 0x9C:
    case 0xB9: case 0xBA: case 0xBB: case 0xBC: return 'u';
    case 0x91: case 0xB1: return 'n';
    default: return 0;
    }
}

}

std::string rule_words(const std::string& text){
    std::string words = " ";
    for (size_t index = 0; index < text.size(); index++){
        const unsigned char c = (unsigned char)text[index];
        //  An accented letter in UTF-8 (C3 and one more byte).
        if (c == 0xC3 && index + 1 < text.size()){
            const unsigned char next = (unsigned char)text[index + 1];
            const char plain = unaccented(next);
            if (plain != 0 || next == 0x9F){
                words += plain != 0 ? std::string(1, plain) : std::string("ss");
                index++;
                continue;
            }
        }
        //  ASCII only: on macOS (a UTF-8 locale, which Qt sets) isalnum() and tolower() take a byte
        //  of 0x80 or more as a Latin-1 letter, so the C2 of "\xC2\xBF" became a letter there.
        if (c < 0x80 && std::isalnum(c)){
            words += (char)std::tolower(c);
        }else if (words.back() != ' '){
            words += ' ';
        }
    }
    if (words.back() != ' '){
        words += ' ';
    }
    return words;
}

std::string rule_compact(const std::string& text){
    std::string compact;
    for (size_t index = 0; index < text.size(); index++){
        const unsigned char c = (unsigned char)text[index];
        //  The wide space of Japanese text: E3 80 80.
        if (c == 0xE3 && index + 2 < text.size() &&
            (unsigned char)text[index + 1] == 0x80 && (unsigned char)text[index + 2] == 0x80
        ){
            index += 2;
            continue;
        }
        if (c < 0x80 && std::isspace(c)){
            continue;
        }
        compact += (char)c;
    }
    return compact;
}


namespace{

struct Rule{
    bool ClaudeRules::* flag;
    RulePress press;
    const char* why;
    //  Whole words (" release "), ended by nullptr.
    const char* words[12];
};

//  The English words: checked in every language (they do not turn up in
//  the others' texts, and a word of the game may stay English).
const Rule RULES[] = {
    {&ClaudeRules::no_new_game, RulePress::CONFIRM,
        "the title menu or clearing the save: a new game and the save are for the user only",
        {" new game ", " clear all save ", " save data ", " delete ", " erase ", nullptr}},
    {&ClaudeRules::no_release, RulePress::CONFIRM,
        "releasing a Pokemon is not allowed (the PC's menu with RELEASE counts)",
        {" release ", " released ", nullptr}},
    {&ClaudeRules::no_shop, RulePress::CONFIRM,
        "buying and selling are not allowed",
        {" buy ", " sell ", " that will be ", " i can pay ", " how many would you like ",
         " purchase ", " coins for ", " which drink ", nullptr}},
    {&ClaudeRules::no_trade, RulePress::CONFIRM,
        "trades and link play are not allowed",
        {" trade ", " trading ", " cable club ", " union room ", " wireless ", " colosseum ", " link ", nullptr}},
    {&ClaudeRules::no_toss, RulePress::CONFIRM,
        "throwing items away and using the MASTER BALL are not allowed",
        {" toss out ", " toss item ", " throw away ", " without fail ", " ultimate performance ", nullptr}},
    {&ClaudeRules::no_nickname, RulePress::CONFIRM,
        "nicknames are not allowed",
        {" nickname ", " nicknames ", " name rater ", " better name ", nullptr}},
    {&ClaudeRules::no_team_order, RulePress::CONFIRM,
        "the order of the party and the PC's boxes stay as they are",
        {" move to where ", " withdraw pokemon ", " deposit pokemon ", " move pokemon ",
         " withdraw ", " deposit ", nullptr}},
    {&ClaudeRules::no_options, RulePress::CONFIRM,
        "the game's options stay as they are",
        {" text speed ", " battle scene ", " battle style ", " button mode ", " game settings ", nullptr}},
    {&ClaudeRules::no_options, RulePress::SIDEWAYS,
        "the game's options stay as they are",
        {" text speed ", " battle scene ", " battle style ", " button mode ", nullptr}},
};
constexpr size_t RULE_COUNT = sizeof(RULES) / sizeof(RULES[0]);

//  Saving, when the user did not allow it: the questions of the game.
const char* const SAVE_WORDS[] = {
    " would you like to save ", " save the game ", " overwrite ", " saved file ",
    " save your game ", " already a saved ", nullptr,
};


//  The words of the game in another language, in the order of RULES, and
//  its questions about saving. "compact": Japanese, which has no spaces
//  between words: the words are looked for in rule_compact() of the screen.
//  German: the menus and questions of Ruby and Sapphire's German texts (the
//  decompilation pret/pokeruby has them), where FireRed and LeafGreen share
//  them; the other languages as far as known. None read off a console yet.
struct LocalWords{
    Language language;
    bool compact;
    const char* words[RULE_COUNT][12];
    const char* save[8];
};

const LocalWords LOCAL_WORDS[] = {
    {Language::Spanish, false, {
        {" nueva partida ", " datos guardados ", " borrar ", nullptr},
        {" liberar ", " liberado ", " liberada ", nullptr},
        {" comprar ", " vender ", " cuantos quieres ", " cuantas quieres ", " que bebida ", nullptr},
        {" intercambio ", " intercambiar ", " club cable ", " salon union ", " coliseo ", nullptr},
        {" quieres tirar ", nullptr},
        {" mote ", " motes ", nullptr},
        {" retirar ", " depositar ", " mover pokemon ", nullptr},
        {" veloc texto ", " velocidad del texto ", " estilo combate ", " estilo de combate ", " modo botones ", nullptr},
        {" veloc texto ", " velocidad del texto ", " estilo combate ", " estilo de combate ", " modo botones ", nullptr},
    }, {" guardar la partida ", " quieres guardar ", " sobrescribir ", " partida guardada ", nullptr}},
    {Language::French, false, {
        {" nouvelle partie ", " effacer ", nullptr},
        {" relacher ", " relache ", nullptr},
        {" acheter ", " vendre ", " combien en voulez vous ", nullptr},
        {" echange ", " echanger ", " club cable ", " salle union ", " colisee ", nullptr},
        {" combien en jeter ", " jeter combien ", nullptr},
        {" surnom ", " surnommer ", nullptr},
        {" retirer ", " deposer ", " deplacer ", nullptr},
        {" vitesse texte ", " vitesse du texte ", " animation combat ", " style combat ", " style de combat ", " mode boutons ", nullptr},
        {" vitesse texte ", " vitesse du texte ", " animation combat ", " style combat ", " style de combat ", " mode boutons ", nullptr},
    }, {" sauvegarder ", " ecraser ", nullptr}},
    {Language::German, false, {
        {" neues spiel ", " datenbereiche ", " loschen ", nullptr},
        {" freilassen ", " freilass ", " freigelassen ", nullptr},
        {" kaufen ", " verkaufen ", " wie viele mochtest du ", nullptr},
        {" pokemon tauschen ", " ist der tausch ", " kabel club ", " union raum ", " kolosseum ", nullptr},
        {" wegwerfen ", nullptr},
        {" kosename ", " kosenamen ", " spitzname ", " spitznamen ", nullptr},
        {" ablegen ", " pokemon nehmen ", " pokemon bewegen ", nullptr},
        {" text tempo ", " kampfstil ", " kampfanimation ", " tastenmodus ", nullptr},
        {" text tempo ", " kampfstil ", " kampfanimation ", " tastenmodus ", nullptr},
    }, {" speichern ", " uberschreiben ", nullptr}},
    {Language::Italian, false, {
        {" nuova partita ", " cancellare ", " cancella ", nullptr},
        {" libera ", " liberare ", " liberato ", " liberata ", nullptr},
        {" compra ", " vendi ", " comprare ", " vendere ", nullptr},
        {" scambio ", " scambiare ", " sala unione ", " colosseo ", nullptr},
        {" gettare ", nullptr},
        {" soprannome ", nullptr},
        {" deposita ", " prendi pokemon ", " sposta pokemon ", nullptr},
        {" velocita testo ", " stile lotta ", " animazione lotta ", " modo tasti ", nullptr},
        {" velocita testo ", " stile lotta ", " animazione lotta ", " modo tasti ", nullptr},
    }, {" salvare ", " vuoi salvare ", " sovrascrivere ", nullptr}},
    {Language::Japanese, true, {
        //  The title menu, clearing the save.
        {"\xE3\x81\x95\xE3\x81\x84\xE3\x81\x97\xE3\x82\x87\xE3\x81\x8B\xE3\x82\x89",       //  saisho kara
         "\xE3\x81\x91\xE3\x81\x97\xE3\x81\xBE\xE3\x81\x99\xE3\x81\x8B", nullptr},          //  keshimasu ka
        {"\xE3\x81\xAB\xE3\x81\x8C\xE3\x81\x99", nullptr},                                  //  nigasu
        {"\xE3\x81\x8B\xE3\x81\x84\xE3\x81\xAB\xE3\x81\x8D\xE3\x81\x9F",                    //  kai ni kita
         "\xE3\x81\x86\xE3\x82\x8A\xE3\x81\xAB\xE3\x81\x8D\xE3\x81\x9F", nullptr},          //  uri ni kita
        {"\xE3\x81\x93\xE3\x81\x86\xE3\x81\x8B\xE3\x82\x93",                                //  koukan
         "\xE3\x82\xB1\xE3\x83\xBC\xE3\x83\x96\xE3\x83\xAB\xE3\x82\xAF\xE3\x83\xA9\xE3\x83\x96",  //  keeburu kurabu
         "\xE3\x83\xA6\xE3\x83\x8B\xE3\x82\xAA\xE3\x83\xB3\xE3\x83\xAB\xE3\x83\xBC\xE3\x83\xA0", nullptr},  //  yunion ruumu
        {"\xE3\x81\x99\xE3\x81\xA6\xE3\x81\xBE\xE3\x81\x99\xE3\x81\x8B", nullptr},          //  sutemasu ka
        {"\xE3\x83\x8B\xE3\x83\x83\xE3\x82\xAF\xE3\x83\x8D\xE3\x83\xBC\xE3\x83\xA0", nullptr},  //  nikkuneemu
        {"\xE3\x81\x82\xE3\x81\x9A\xE3\x81\x91\xE3\x82\x8B",                                //  azukeru
         "\xE3\x81\xA4\xE3\x82\x8C\xE3\x81\xA6\xE3\x81\x84\xE3\x81\x8F", nullptr},          //  tsurete iku
        {"\xE3\x81\xAF\xE3\x81\xAA\xE3\x81\x97\xE3\x81\xAE\xE3\x81\xAF\xE3\x82\x84\xE3\x81\x95",  //  hanashi no hayasa
         "\xE3\x83\x9C\xE3\x82\xBF\xE3\x83\xB3\xE3\x83\xA2\xE3\x83\xBC\xE3\x83\x89", nullptr},  //  botan moodo
        {"\xE3\x81\xAF\xE3\x81\xAA\xE3\x81\x97\xE3\x81\xAE\xE3\x81\xAF\xE3\x82\x84\xE3\x81\x95",
         "\xE3\x83\x9C\xE3\x82\xBF\xE3\x83\xB3\xE3\x83\xA2\xE3\x83\xBC\xE3\x83\x89", nullptr},
    }, {"\xE3\x83\xAC\xE3\x83\x9D\xE3\x83\xBC\xE3\x83\x88\xE3\x82\x92\xE3\x81\x8B\xE3\x81\x8D",  //  repooto wo kaki (not the start menu's REPOOTO)
        "\xE3\x81\x86\xE3\x82\x8F\xE3\x81\x8C\xE3\x81\x8D", nullptr}},                      //  uwagaki
};

bool has_any(const std::string& words, const char* const* list){
    for (; *list != nullptr; list++){
        if (words.find(*list) != std::string::npos){
            return true;
        }
    }
    return false;
}

const LocalWords* local_words(Language language){
    for (const LocalWords& local : LOCAL_WORDS){
        if (local.language == language){
            return &local;
        }
    }
    return nullptr;
}

}


namespace{

//  The words of the start menu (POKeDEX POKeMON BAG <name> SAVE OPTION
//  EXIT) that differ between the languages: the bag, saving, leaving. The
//  German from Ruby and Sapphire's texts (BEUTEL SICHERN BEENDEN).
struct MenuWords{
    Language language;
    const char* words[4];
};
const MenuWords MENU_WORDS[] = {
    {Language::English, {" bag ", " save ", " exit ", nullptr}},
    {Language::Spanish, {" mochila ", " guardar ", " salir ", nullptr}},
    {Language::French,  {" sac ", " sauver ", " retour ", nullptr}},
    {Language::German,  {" beutel ", " sichern ", " beenden ", nullptr}},
    {Language::Italian, {" zaino ", " salva ", " esci ", nullptr}},
};
//  Japanese: BAGGU, REPOOTO, TOJIRU.
const char* const JAPANESE_MENU_WORDS[] = {
    "\xE3\x83\x90\xE3\x83\x83\xE3\x82\xB0",
    "\xE3\x83\xAC\xE3\x83\x9D\xE3\x83\xBC\xE3\x83\x88",
    "\xE3\x81\xA8\xE3\x81\x98\xE3\x82\x8B",
    nullptr,
};

int count_in(const std::string& text, const char* const* list){
    int count = 0;
    for (; *list != nullptr; list++){
        count += text.find(*list) != std::string::npos ? 1 : 0;
    }
    return count;
}

}

Language language_from_start_menu(const std::string& latin, const std::string& japanese, int needed){
    const std::string words = rule_words(latin);
    Language best = Language::None;
    int most = 0;
    bool tie = false;
    for (const MenuWords& menu : MENU_WORDS){
        const int count = count_in(words, menu.words);
        if (count > most){
            best = menu.language;
            most = count;
            tie = false;
        }else if (count == most && count > 0){
            tie = true;
        }
    }
    if (most >= needed && !tie){
        return best;
    }
    if (count_in(rule_compact(japanese), JAPANESE_MENU_WORDS) >= needed){
        return Language::Japanese;
    }
    return Language::None;
}

bool rule_language_known(Language language){
    return language == Language::English || local_words(language) != nullptr;
}

std::string rule_refusal(
    const std::string& screen, RulePress press,
    bool allow_save, const ClaudeRules& rules,
    Language language
){
    if (press == RulePress::OTHER){
        return std::string();
    }
    const std::string words = rule_words(screen);
    const LocalWords* local = local_words(language);
    const std::string compact = local != nullptr && local->compact ? rule_compact(screen) : std::string();
    const std::string& local_text = local != nullptr && local->compact ? compact : words;
    if (press == RulePress::CONFIRM && !allow_save &&
        (has_any(words, SAVE_WORDS) || (local != nullptr && has_any(local_text, local->save)))
    ){
        return "the screen is about saving, and saving is not allowed in this session";
    }
    for (size_t i = 0; i < RULE_COUNT; i++){
        const Rule& rule = RULES[i];
        if (rule.press != press || !(rules.*rule.flag)){
            continue;
        }
        if (has_any(words, rule.words) || (local != nullptr && has_any(local_text, local->words[i]))){
            return rule.why;
        }
    }
    return std::string();
}


std::string rule_instructions(const ClaudeRules& rules){
    std::string text =
        "- Some things are not yours to do, even when the goal or a viewer asks for them. The program checks "
        "the screen before each press of A or START and refuses a press on a screen that leads to one of "
        "them; then press B to back out. Never:\n"
        "  - open the console's HOME menu or the console's own menus, or reset the game (the tools cannot "
        "anyway).\n";
    if (rules.no_new_game){
        text += "  - start a new game, or clear or delete the save.\n";
    }
    if (rules.no_release){
        text += "  - release a Pokemon (stay out of the PC's boxes).\n";
    }
    if (rules.no_shop){
        text += "  - buy or sell anything: marts, vending machines, salesmen, the Game Corner's counter.\n";
    }
    if (rules.no_trade){
        text += "  - trade a Pokemon, or use the Cable Club, the Union Room or any link.\n";
    }
    if (rules.no_toss){
        text += "  - throw an item away, or use the MASTER BALL.\n";
    }
    if (rules.no_nickname){
        text += "  - give or change a nickname (always decline).\n";
    }
    if (rules.no_team_order){
        text += "  - change the order of the party, or deposit or withdraw a Pokemon at a PC.\n";
    }
    if (rules.no_options){
        text += "  - open or change the game's OPTION menu (text speed and the rest).\n";
    }
    text += "  If the goal needs one of these, say so and call done instead.\n";
    return text;
}


std::string claude_rules_test_failures(){
    std::string failures;
    auto check = [&](bool ok, const std::string& what){
        if (!ok){
            failures += what + "\n";
        }
    };
    const ClaudeRules all = ClaudeRules::all();
    const ClaudeRules none = ClaudeRules::none();
    auto refused = [&](const std::string& screen, RulePress press, const ClaudeRules& rules, bool allow_save = false){
        return !rule_refusal(screen, press, allow_save, rules).empty();
    };
    auto refused_in = [&](Language language, const std::string& screen, RulePress press, const ClaudeRules& rules, bool allow_save = false){
        return !rule_refusal(screen, press, allow_save, rules, language).empty();
    };

    check(rule_words("Release this POK\xC3\xA9MON?") == " release this pokemon ", "the words: " + rule_words("Release this POK\xC3\xA9MON?"));
    check(refused("Release this POK\xC3\xA9MON?", RulePress::CONFIRM, all), "release");
    check(refused("MOVE SUMMARY WITHDRAW MARK RELEASE CANCEL", RulePress::CONFIRM, all), "the box menu");
    check(!refused("Release this POKEMON?", RulePress::OTHER, all), "B is always fine");
    check(!refused("Release this POKEMON?", RulePress::CONFIRM, none), "release, the rule off");
    check(refused("BUY SELL SEE YA!", RulePress::CONFIRM, all), "the mart's menu");
    check(refused("POTION? Certainly. How many would you like?", RulePress::CONFIRM, all), "how many to buy");
    check(refused("I can pay \xC2\xA5" "150. Would that be okay?", RulePress::CONFIRM, all), "selling");
    check(!refused("Welcome! The Buyer's guide is over there", RulePress::CONFIRM, all), "\"buyer\" is not \"buy\"");
    check(refused("Toss out how many POTIONS?", RulePress::CONFIRM, all), "toss");
    check(refused("Throw away 1 of this item?", RulePress::CONFIRM, all), "throw away");
    check(!refused("USE GIVE TOSS CANCEL", RulePress::CONFIRM, all), "the bag's menu itself is fine");
    check(refused("The best BALL with the ultimate performance. It will catch any wild POKeMON without fail.",
        RulePress::CONFIRM, all), "the MASTER BALL");
    check(refused("Give a nickname to the received PIKACHU?", RulePress::CONFIRM, all), "nickname");
    check(refused("Move to where?", RulePress::CONFIRM, all), "the party's order");
    check(refused("TEXT SPEED FAST BATTLE SCENE OFF", RulePress::SIDEWAYS, all), "the options, sideways");
    check(!refused("TEXT SPEED FAST BATTLE SCENE OFF", RulePress::SIDEWAYS, none), "the options, the rule off");
    check(!refused("Route 3 is to the east", RulePress::SIDEWAYS, all), "sideways in the overworld");
    check(refused("CONTINUE NEW GAME OPTION", RulePress::CONFIRM, all), "the title menu");
    check(refused("Would you like to save the game?", RulePress::CONFIRM, none), "saving, not allowed");
    check(!refused("Would you like to save the game?", RulePress::CONFIRM, none, true), "saving, allowed");
    check(refused("Do you want to trade your ABRA for my MR. MIME?", RulePress::CONFIRM, all), "a trade");
    check(!refused("POKeDEX POKeMON BAG RED EXIT", RulePress::CONFIRM, all), "the start menu");
    check(!refused("Hi! I like shorts! They're comfy and easy to wear!", RulePress::CONFIRM, all), "a trainer");
    //  A Spanish game (the words without their accents).
    check(rule_words("\xC2\xBFLiberar a este POK\xC3\xA9MON? A\xC3\x91O") == " liberar a este pokemon ano ",
        "the Spanish words: " + rule_words("\xC2\xBFLiberar a este POK\xC3\xA9MON? A\xC3\x91O"));
    check(refused_in(Language::Spanish, "\xC2\xBFLiberar a este POK\xC3\xA9MON?", RulePress::CONFIRM, all), "Spanish: release");
    check(refused_in(Language::Spanish, "MOVER DATOS MARCAS LIBERAR SALIR", RulePress::CONFIRM, all), "Spanish: the box menu");
    check(!refused_in(Language::Spanish, "\xC2\xBFLiberar a este POK\xC3\xA9MON?", RulePress::CONFIRM, none), "Spanish: release, the rule off");
    check(refused_in(Language::Spanish, "COMPRAR VENDER SALIR", RulePress::CONFIRM, all), "Spanish: the mart's menu");
    check(refused_in(Language::Spanish, "\xC2\xBFQuieres ponerle un mote a PIKACHU?", RulePress::CONFIRM, all), "Spanish: nickname");
    check(refused_in(Language::Spanish, "CONTINUAR NUEVA PARTIDA OPCIONES", RulePress::CONFIRM, all), "Spanish: the title menu");
    check(refused_in(Language::Spanish, "VELOC. TEXTO R\xC3\x81PIDA", RulePress::SIDEWAYS, all), "Spanish: the options, sideways");
    check(refused_in(Language::Spanish, "\xC2\xBFQuieres guardar la partida?", RulePress::CONFIRM, none), "Spanish: saving, not allowed");
    check(!refused_in(Language::Spanish, "\xC2\xBFQuieres guardar la partida?", RulePress::CONFIRM, none, true), "Spanish: saving, allowed");
    check(refused_in(Language::Spanish, "\xC2\xBFQuieres hacer un intercambio?", RulePress::CONFIRM, all), "Spanish: a trade");
    check(!refused_in(Language::Spanish, "POK\xC3\xA9" "DEX POK\xC3\xA9MON MOCHILA ROJO SALIR", RulePress::CONFIRM, all), "Spanish: the start menu");
    check(!refused_in(Language::Spanish, "\xC2\xA1Hola! \xC2\xA1Me encantan los pantalones cortos!", RulePress::CONFIRM, all), "Spanish: a trainer");
    check(!refused("Liberar", RulePress::CONFIRM, all), "Spanish words only in a Spanish game");
    check(refused_in(Language::Spanish, "Release this POKEMON?", RulePress::CONFIRM, all), "English words in a Spanish game too");
    //  French, German (Ruby and Sapphire's German texts), Italian.
    check(refused_in(Language::French, "Rel\xC3\xA2" "cher ce POK\xC3\xA9MON ?", RulePress::CONFIRM, all), "French: release");
    check(refused_in(Language::French, "Voulez-vous sauvegarder la partie ?", RulePress::CONFIRM, none), "French: saving");
    check(!refused_in(Language::French, "UTILISER DONNER JETER ANNULER", RulePress::CONFIRM, all), "French: the bag's menu itself is fine");
    check(refused_in(Language::German, "Dieses POK\xC3\xA9MON freilassen?", RulePress::CONFIRM, all), "German: release");
    check(refused_in(Language::German, "KAUFEN VERKAUFEN TSCH\xC3\x9C" "SS", RulePress::CONFIRM, all), "German: the mart's menu");
    check(refused_in(Language::German, "Alle gesich. Datenbereiche l\xC3\xB6schen?", RulePress::CONFIRM, all), "German: clearing the save");
    check(refused_in(Language::German, "M\xC3\xB6" "chtest du das Spiel speichern?", RulePress::CONFIRM, none), "German: saving");
    check(!refused_in(Language::German, "KAMPF BEUTEL POK\xC3\xA9MON FLUCHT TAUSCH", RulePress::CONFIRM, all), "German: switching in battle is fine");
    check(rule_words("STRA\xC3\x9F" "E") == " strasse ", "the sharp s: " + rule_words("STRA\xC3\x9F" "E"));
    check(refused_in(Language::Italian, "Vuoi liberare questo POK\xC3\xA9MON?", RulePress::CONFIRM, all), "Italian: release");
    check(refused_in(Language::Italian, "COMPRA VENDI ESCI", RulePress::CONFIRM, all), "Italian: the mart's menu");
    //  Japanese: no spaces between the words.
    check(rule_compact("\xE3\x83\x9D\xE3\x82\xB1\xE3\x83\xA2\xE3\x83\xB3\xE3\x82\x92\xE3\x80\x80\xE3\x81\xAB\xE3\x81\x8C\xE3\x81\x99") ==
        "\xE3\x83\x9D\xE3\x82\xB1\xE3\x83\xA2\xE3\x83\xB3\xE3\x82\x92\xE3\x81\xAB\xE3\x81\x8C\xE3\x81\x99", "Japanese: without the wide space");
    check(refused_in(Language::Japanese, "\xE3\x83\x9D\xE3\x82\xB1\xE3\x83\xA2\xE3\x83\xB3\xE3\x82\x92\xE3\x80\x80\xE3\x81\xAB\xE3\x81\x8C\xE3\x81\x99", RulePress::CONFIRM, all), "Japanese: release");
    check(refused_in(Language::Japanese, "\xE3\x83\xAC\xE3\x83\x9D\xE3\x83\xBC\xE3\x83\x88\xE3\x82\x92 \xE3\x81\x8B\xE3\x81\x8D\xE3\x81\xBE\xE3\x81\x99\xE3\x81\x8B", RulePress::CONFIRM, none), "Japanese: saving");
    check(!refused_in(Language::Japanese, "\xE3\x83\xAC\xE3\x83\x9D\xE3\x83\xBC\xE3\x83\x88", RulePress::CONFIRM, none), "Japanese: the start menu's REPOOTO itself");
    check(rule_language_known(Language::Japanese) && !rule_language_known(Language::Korean), "the languages with words");
    //  The game's language from its start menu (AI Plays, "Automatic").
    check(language_from_start_menu("POK\xC3\xA9" "DEX POK\xC3\xA9MON BAG RED SAVE OPTION EXIT", "", 1) == Language::English, "the start menu: English");
    check(language_from_start_menu("POK\xC3\xA9" "DEX POK\xC3\xA9MON MOCHILA ROJO GUARDAR OPCIONES SALIR", "", 1) == Language::Spanish, "the start menu: Spanish");
    check(language_from_start_menu("POK\xC3\xA9" "DEX POK\xC3\xA9MON SAC ROUGE SAUVER OPTIONS RETOUR", "", 1) == Language::French, "the start menu: French");
    check(language_from_start_menu("POK\xC3\xA9" "DEX POK\xC3\xA9MON BEUTEL ROT SICHERN OPTION. BEENDEN", "", 1) == Language::German, "the start menu: German");
    check(language_from_start_menu("POK\xC3\xA9" "DEX POK\xC3\xA9MON ZAINO ROSSO SALVA OPZIONI ESCI", "", 1) == Language::Italian, "the start menu: Italian");
    check(language_from_start_menu("", "\xE3\x83\x90\xE3\x83\x83\xE3\x82\xB0 \xE3\x83\xAC\xE3\x83\x9D\xE3\x83\xBC\xE3\x83\x88", 1) == Language::Japanese, "the start menu: Japanese");
    check(language_from_start_menu("Hi! I like shorts!", "", 1) == Language::None, "no start menu: not known");
    check(language_from_start_menu("Put it in the BAG", "", 2) == Language::None, "one word is not enough on any screen");
    check(rule_instructions(all).find("release a Pokemon") != std::string::npos, "the instructions: release");
    check(rule_instructions(none).find("release a Pokemon") == std::string::npos, "the instructions: release off");
    check(rule_instructions(none).find("HOME") != std::string::npos, "the instructions: HOME always");
    return failures;
}



ClaudeRulesOption::ClaudeRulesOption()
    : GroupOption(
        "What Claude may not do",
        LockMode::LOCK_WHILE_RUNNING,
        GroupOption::EnableMode::ALWAYS_ENABLED,
        false,
        false
    )
    , NO_RELEASE("<b>No releasing Pok\xC3\xA9mon</b> (and no PC boxes)", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_SHOP("<b>No buying or selling</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_TRADE("<b>No trades or link play</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_TOSS("<b>No throwing items away, no Master Ball</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_OPTIONS("<b>No changes to the game's options</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_NICKNAME("<b>No nicknames</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_TEAM_ORDER("<b>No changes to the order of the party</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_NEW_GAME("<b>No new game, no clearing the save</b>", LockMode::LOCK_WHILE_RUNNING, true)
{
    PA_ADD_OPTION(NO_RELEASE);
    PA_ADD_OPTION(NO_SHOP);
    PA_ADD_OPTION(NO_TRADE);
    PA_ADD_OPTION(NO_TOSS);
    PA_ADD_OPTION(NO_OPTIONS);
    PA_ADD_OPTION(NO_NICKNAME);
    PA_ADD_OPTION(NO_TEAM_ORDER);
    PA_ADD_OPTION(NO_NEW_GAME);
}

ClaudeRules ClaudeRulesOption::rules() const{
    ClaudeRules rules;
    rules.no_release = NO_RELEASE;
    rules.no_shop = NO_SHOP;
    rules.no_trade = NO_TRADE;
    rules.no_toss = NO_TOSS;
    rules.no_options = NO_OPTIONS;
    rules.no_nickname = NO_NICKNAME;
    rules.no_team_order = NO_TEAM_ORDER;
    rules.no_new_game = NO_NEW_GAME;
    return rules;
}


}
}
}
