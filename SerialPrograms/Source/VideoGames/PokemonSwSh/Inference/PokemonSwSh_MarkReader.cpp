/*  Mark Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <format>
#include <optional>
#include <utility>
#include "Common/Cpp/Strings/Unicode.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "CommonTools/OCR/OCR_TextMatcher.h"
#include "PokemonSwSh_MarkReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


namespace{

const size_t MARKS = (size_t)Mark::END_LIST - (size_t)Mark::Lunchtime;

struct MarkText{
    const char* name;   //  Null if not known.
    const char* title;
};

//  The names and titles in the languages of the game, in the order of the enum.
//  Names: serebii.net/swordshield/marks.shtml, game8.jp/pokemon-sword-shield/306099,
//  pokepedia.fr/Insigne, pokewiki.de/Zeichen, wikidex.net/wiki/Emblema and
//  wiki.pokemoncentral.it/Emblema.
const MarkText ENGLISH[] = {
    {"Lunchtime Mark", "the Peckish"},
    {"Sleepy-Time Mark", "the Sleepy"},
    {"Dusk Mark", "the Dozy"},
    {"Dawn Mark", "the Early Riser"},
    {"Cloudy Mark", "the Cloud Watcher"},
    {"Rainy Mark", "the Sodden"},
    {"Stormy Mark", "the Thunderstruck"},
    {"Snowy Mark", "the Snow Frolicker"},
    {"Blizzard Mark", "the Shivering"},
    {"Dry Mark", "the Parched"},
    {"Sandstorm Mark", "the Sandswept"},
    {"Misty Mark", "the Mist Drifter"},
    {"Fishing Mark", "the Catch of the Day"},
    {"Curry Mark", "the Curry Connoisseur"},
    {"Uncommon Mark", "the Sociable"},
    {"Rare Mark", "the Recluse"},
    {"Rowdy Mark", "the Rowdy"},
    {"Absent-Minded Mark", "the Spacey"},
    {"Jittery Mark", "the Anxious"},
    {"Excited Mark", "the Giddy"},
    {"Charismatic Mark", "the Radiant"},
    {"Calmness Mark", "the Serene"},
    {"Intense Mark", "the Feisty"},
    {"Zoned-Out Mark", "the Daydreamer"},
    {"Joyful Mark", "the Joyful"},
    {"Angry Mark", "the Furious"},
    {"Smiley Mark", "the Beaming"},
    {"Teary Mark", "the Teary-Eyed"},
    {"Upbeat Mark", "the Chipper"},
    {"Peeved Mark", "the Grumpy"},
    {"Intellectual Mark", "the Scholar"},
    {"Ferocious Mark", "the Rampaging"},
    {"Crafty Mark", "the Opportunist"},
    {"Scowling Mark", "the Stern"},
    {"Kindly Mark", "the Kindhearted"},
    {"Flustered Mark", "the Easily Flustered"},
    {"Pumped-Up Mark", "the Driven"},
    {"Zero Energy Mark", "the Apathetic"},
    {"Prideful Mark", "the Arrogant"},
    {"Unsure Mark", "the Reluctant"},
    {"Humble Mark", "the Humble"},
    {"Thorny Mark", "the Pompous"},
    {"Vigor Mark", "the Lively"},
    {"Slump Mark", "the Worn-Out"},
};

const MarkText JAPANESE[] = {
    {"しょうごのあかし", "はらペコの"},
    {"しょうしのあかし", "おねむな"},
    {"たそがれのあかし", "そろそろねむい"},
    {"あかつきのあかし", "はやくにめざめた"},
    {"どんてんのあかし", "くもをみつめる"},
    {"あめふりのあかし", "あめにむせぶ"},
    {"いかづちのあかし", "かみなりにさわぐ"},
    {"こうせつのあかし", "ゆきにころがる"},
    {"ごうせつのあかし", "こごえふるえる"},
    {"かんそうのあかし", "のどカラカラの"},
    {"さじんのあかし", "すなにまみれる"},
    {"のうむのあかし", "きりにとまどう"},
    {"つりあげられたあかし", "つりたてピチピチの"},
    {"カレーのあかし", "カレーずきな"},
    {"ときどきみるあかし", "ひとになれてる"},
    {"みたことのないあかし", "ひとをしらない"},
    {"わんぱくなあかし", "あばれんぼうの"},
    {"のうてんきなあかし", "なにもかんがえてない"},
    {"きんちょうのあかし", "ドキドキしてる"},
    {"きたいのあかし", "ワクワクしてる"},
    {"カリスマのあかし", "オーラをかんじる"},
    {"れいせいなあかし", "クールな"},
    {"じょうねつのあかし", "アグレッシブな"},
    {"ゆだんのあかし", "ボーっとしてる"},
    {"たこうなあかし", "しあわせそうな"},
    {"ふんぬのあかし", "プンプンおこる"},
    {"びしょうのあかし", "ニコニコわらう"},
    {"ひそうのあかし", "メソメソなく"},
    {"かいちょうのあかし", "ごきげんな"},
    {"げきはつのあかし", "ふきげんな"},
    {"りせいのあかし", "ちてきな"},
    {"ほんのうのあかし", "あれくるう"},
    {"こうかつのあかし", "スキをねらう"},
    {"こわもてのあかし", "いかつい"},
    {"やさがたのあかし", "やさしげな"},
    {"どうようのあかし", "あわてんぼうの"},
    {"こうようのあかし", "やるきまんまんの"},
    {"けんたいのあかし", "やるきゼロの"},
    {"じしんのあかし", "ふんぞりかえった"},
    {"ふしんのあかし", "じしんのない"},
    {"ぼくとつのあかし", "そぼくな"},
    {"ふじゅんのあかし", "きどっている"},
    {"げんきのあかし", "げんきいっぱいの"},
    {"ふちょうのあかし", "どこかくたびれた"},
};

const MarkText SPANISH[] = {
    {"Emblema Almuerzo", "el Hambriento"},
    {"Emblema Noche", "el Adormilado"},
    {"Emblema Ocaso", "el Somnoliento"},
    {"Emblema Alba", "el Madrugador"},
    {"Emblema Nube", "el Obnubilado"},
    {"Emblema Lluvia", "el Empapado"},
    {"Emblema Tormenta", "el Atronador"},
    {"Emblema Nieve", "el Níveo"},
    {"Emblema Nevasca", "el Aterido"},
    {"Emblema Sequedad", "el Sediento"},
    {"Emblema Polvareda", "el Arenoso"},
    {"Emblema Niebla", "el Errante de la Niebla"},
    {"Emblema Pesca", "el Recién Pescado"},
    {"Emblema Curri", "el Entusiasta del Curri"},
    {"Emblema Familiaridad", "el Sociable"},
    {"Emblema Rareza", "el Ermitaño"},
    {"Emblema Travesura", "el Travieso"},
    {"Emblema Despreocupación", "el Despreocupado"},
    {"Emblema Nerviosismo", "el Nervioso"},
    {"Emblema Ilusión", "el Ilusionado"},
    {"Emblema Carisma", "el Carismático"},
    {"Emblema Compostura", "el Sereno"},
    {"Emblema Pasión", "el Apasionado"},
    {"Emblema Distracción", "el Distraído"},
    {"Emblema Felicidad", "el Feliz"},
    {"Emblema Cólera", "el Colérico"},
    {"Emblema Sonrisa", "el Sonriente"},
    {"Emblema Llanto", "el Llorón"},
    {"Emblema Buen Humor", "el Bienhumorado"},
    {"Emblema Mal Humor", "el Malhumorado"},
    {"Emblema Intelecto", "el Intelectual"},
    {"Emblema Impulsividad", "el Impulsivo"},
    {"Emblema Astucia", "el Astuto"},
    {"Emblema Intimidación", "el Amenazante"},
    {"Emblema Amabilidad", "el Amable"},
    {"Emblema Desconcierto", "el Aturullado"},
    {"Emblema Motivación", "el Motivado"},
    {"Emblema Desgana", "el Desidioso"},
    {"Emblema Confianza", "el Confiado"},
    {"Emblema Inseguridad", "el Inseguro"},
    {"Emblema Sencillez", "el Humilde"},
    {"Emblema Altanería", "el Pretencioso"},
    {"Emblema Vigor", "el Vigoroso"},
    {"Emblema Extenuación", "el Extenuado"},
};

const MarkText FRENCH[] = {
    {"Insigne Appétit", "l’Affamé"},
    {"Insigne Minuit", "l’Endormi"},
    {"Insigne Crépuscule", "le Fourbu"},
    {"Insigne Aube", "le Matinal"},
    {"Insigne Nuage", "le Rêveur"},
    {"Insigne Pluie", "le Trempé"},
    {"Insigne Tonnerre", "le Survolté"},
    {"Insigne Neige", "l’Enneigé"},
    {"Insigne Blizzard", "le Grelottant"},
    {"Insigne Sécheresse", "l’Assoiffé"},
    {"Insigne Tempête de Sable", "l’Ensablé"},
    {"Insigne Brume", "l’Égaré"},
    {"Insigne Pêche", "le Frétillant"},
    {"Insigne Curry", "le Gastronome"},
    {"Insigne Sociabilité", "le Sociable"},
    {"Insigne Rareté", "le Rarissime"},
    {"Insigne Espièglerie", "l’Espiègle"},
    {"Insigne Insouciance", "l’Insouciant"},
    {"Insigne Nervosité", "le Tendu"},
    {"Insigne Enthousiasme", "l’Enthousiaste"},
    {"Insigne Charisme", "le Charismatique"},
    {"Insigne Sang-Froid", "l’Imperturbable"},
    {"Insigne Sang-Chaud", "l’Agressif"},
    {"Insigne Inattention", "le Distrait"},
    {"Insigne Bonheur", "le Guilleret"},
    {"Insigne Colère", "le Contrarié"},
    {"Insigne Rire", "le Rieur"},
    {"Insigne Pleurs", "le Pleurnicheur"},
    {"Insigne Bonne Humeur", "le Bien Luné"},
    {"Insigne Saute d’Humeur", "le Mal Luné"},
    {"Insigne Réflexion", "le Réfléchi"},
    {"Insigne Impulsivité", "l’Impulsif"},
    {"Insigne Ruse", "l’Opportuniste"},
    {"Insigne Menace", "le Menaçant"},
    {"Insigne Gentillesse", "le Bienveillant"},
    {"Insigne Panique", "le Paniqué"},
    {"Insigne Entrain", "le Motivé"},
    {"Insigne Nonchalance", "le Nonchalant"},
    {"Insigne Fierté", "le Fier"},
    {"Insigne Abattement", "l’Abattu"},
    {"Insigne Discrétion", "le Taciturne"},
    {"Insigne Frime", "le Frimeur"},
    {"Insigne Énergie", "l’Énergique"},
    {"Insigne Blessure", "le Blessé"},
};

const MarkText GERMAN[] = {
    {"Mittags-Zeichen", "Magenknurrer"},
    {"Mitternachts-Zeichen", "Schlafmütze"},
    {"Abenddämmerungs-Zeichen", "Gähner"},
    {"Morgendämmerungs-Zeichen", "Frühaufsteher"},
    {"Wolken-Zeichen", "Wolkengucker"},
    {"Regen-Zeichen", "Regenplanscher"},
    {"Gewitter-Zeichen", "Krachmacher"},
    {"Schneefall-Zeichen", "Schneetänzer"},
    {"Schneesturm-Zeichen", "Frostbeule"},
    {"Dürre-Zeichen", "Trockenkehle"},
    {"Sandsturm-Zeichen", "Sandwühler"},
    {"Nebel-Zeichen", "Nebelwanderer"},
    {"Angel-Zeichen", "Fang des Tages"},
    {"Curry-Zeichen", "Currykenner"},
    {"Gängigkeits-Zeichen", "Menschenfreund"},
    {"Raritäts-Zeichen", "Eremit"},
    {"Raufbold-Zeichen", "Rowdy"},
    {"Sorglos-Zeichen", "Luftikus"},
    {"Spannungs-Zeichen", "Nervenbündel"},
    {"Vorfreude-Zeichen", "Flitzebogen"},
    {"Charisma-Zeichen", "Charismatiker"},
    {"Gelassenheits-Zeichen", "Ruhepol"},
    {"Hitzkopf-Zeichen", "Heißsporn"},
    {"Achtlos-Zeichen", "Tagträumer"},
    {"Glücklichkeits-Zeichen", "Grinsebacke"},
    {"Wut-Zeichen", "Choleriker"},
    {"Lächel-Zeichen", "Sonnenschein"},
    {"Trübsal-Zeichen", "Heulsuse"},
    {"Heiterkeits-Zeichen", "Optimist"},
    {"Missmut-Zeichen", "Muffel"},
    {"Verstands-Zeichen", "Schlaukopf"},
    {"Impulsiv-Zeichen", "Krawallbürste"},
    {"Listigkeits-Zeichen", "Schlitzohr"},
    {"Grimmig-Zeichen", "Griesgram"},
    {"Sanftmut-Zeichen", "Gute Seele"},
    {"Panik-Zeichen", "Hektiker"},
    {"Ansporn-Zeichen", "Enthusiast"},
    {"Lustlos-Zeichen", "Faulpelz"},
    {"Selbstvertrauens-Zeichen", "Angeber"},
    {"Selbstzweifel-Zeichen", "Selbstzweifler"},
    {"Arglos-Zeichen", "Schussel"},
    {"Scheinheilig-Zeichen", "Wichtigtuer"},
    {"Elan-Zeichen", "Energiebündel"},
    {"Formtief-Zeichen", "Durchhänger"},
};

const MarkText ITALIAN[] = {
    {"Emblema Mezzogiorno", "affamato"},
    {"Emblema Mezzanotte", "assonnato"},
    {"Emblema Tramonto", "sonnolento"},
    {"Emblema Alba", "mattiniero"},
    {"Emblema Nuvolo", "tra le nuvole"},
    {"Emblema Pioggia", "fradicio"},
    {"Emblema Tuoni e Lampi", "tonante"},
    {"Emblema Neve", "delle nevi"},
    {"Emblema Tormenta", "tremante"},
    {"Emblema Arsura", "assetato"},
    {"Emblema Tempesta di Sabbia", "insabbiato"},
    {"Emblema Nebbia", "annebbiato"},
    {"Emblema Pesca", "appena pescato"},
    {"Emblema Curry", "amante del curry"},
    {"Emblema Sporadicità", "socievole"},
    {"Emblema Rarità", "eremita"},
    {"Emblema Monello", "birbante"},
    {"Emblema Spensieratezza", "spensierato"},
    {"Emblema Nervosismo", "inquieto"},
    {"Emblema Speranza", "speranzoso"},
    {"Emblema Carisma", "carismatico"},
    {"Emblema Sangue Freddo", "imperturbabile"},
    {"Emblema Sangue Caldo", "irrequieto"},
    {"Emblema Disattenzione", "distratto"},
    {"Emblema Felicità", "felice"},
    {"Emblema Collera", "furioso"},
    {"Emblema Sorriso", "sorridente"},
    {"Emblema Sconforto", "in lacrime"},
    {"Emblema Buonumore", "allegro"},
    {"Emblema Malumore", "musone"},
    {"Emblema Ragione", "riflessivo"},
    {"Emblema Istinto", "impulsivo"},
    {"Emblema Astuzia", "opportunista"},
    {"Emblema Aria Minacciosa", "minaccioso"},
    {"Emblema Aria Gentile", "gentile"},
    {"Emblema Agitazione", "frettoloso"},
    {"Emblema Entusiasmo", "entusiasta"},
    {"Emblema Pigrizia", "pigrone"},
    {"Emblema Sicurezza", "spavaldo"},
    {"Emblema Insicurezza", "incerto"},
    {"Emblema Ingenuità", "ingenuo"},
    {"Emblema Artificio", "pomposo"},
    {"Emblema Vitalità", "vivace"},
    {"Emblema Sottotono", "sfinito"},
};

const MarkText KOREAN[] = {
    {nullptr, "배가 고픈"},
    {nullptr, "졸린"},
    {nullptr, "슬슬 졸린"},
    {nullptr, "일찍 일어난"},
    {nullptr, "구름을 바라보는"},
    {nullptr, "비에 젖은"},
    {nullptr, "번개에 놀라는"},
    {nullptr, "눈밭을 구르는"},
    {nullptr, "추위에 떠는"},
    {nullptr, "목이 마른"},
    {nullptr, "모래투성이인"},
    {nullptr, "안개 속을 헤매는"},
    {nullptr, "방금 낚아 팔팔한"},
    {nullptr, "카레를 좋아하는"},
    {nullptr, "사람을 따르는"},
    {nullptr, "사람을 모르는"},
    {nullptr, "난폭한"},
    {nullptr, "아무 생각이 없는"},
    {nullptr, "두근거리는"},
    {nullptr, "기대에 찬"},
    {nullptr, "오라가 느껴지는"},
    {nullptr, "쿨한"},
    {nullptr, "적극적인"},
    {nullptr, "멍한"},
    {nullptr, "행복해 보이는"},
    {nullptr, "화가 난"},
    {nullptr, "생긋생긋 웃는"},
    {nullptr, "훌쩍훌쩍 우는"},
    {nullptr, "기분이 좋은"},
    {nullptr, "기분이 나쁜"},
    {nullptr, "지적인"},
    {nullptr, "거칠게 날뛰는"},
    {nullptr, "빈틈을 노리는"},
    {nullptr, "엄격한"},
    {nullptr, "상냥한"},
    {nullptr, "덤벙대는"},
    {nullptr, "의욕이 넘치는"},
    {nullptr, "의욕이 없는"},
    {nullptr, "거만한"},
    {nullptr, "자신감이 없는"},
    {nullptr, "순박한"},
    {nullptr, "잘난 체하는"},
    {nullptr, "기운이 넘치는"},
    {nullptr, "어딘가 지쳐 보이는"},
};

const MarkText CHINESE_SIMPLIFIED[] = {
    {nullptr, "肚子饿扁了的"},
    {nullptr, "想睡觉的"},
    {nullptr, "开始犯困的"},
    {nullptr, "很早就醒来的"},
    {nullptr, "盯着云看的"},
    {nullptr, "在雨中哽咽的"},
    {nullptr, "对打雷大呼小叫的"},
    {nullptr, "在雪里打滚的"},
    {nullptr, "冻得发抖的"},
    {nullptr, "喉咙干渴的"},
    {nullptr, "满身沙子的"},
    {nullptr, "对雾感到困惑的"},
    {nullptr, "刚钓上来活蹦乱跳的"},
    {nullptr, "喜欢咖喱的"},
    {nullptr, "不怕人的"},
    {nullptr, "没见过人类的"},
    {nullptr, "脾气暴躁的"},
    {nullptr, "脑袋空空的"},
    {nullptr, "心跳不已的"},
    {nullptr, "兴奋期待的"},
    {nullptr, "感觉到气场的"},
    {nullptr, "酷酷的"},
    {nullptr, "好斗的"},
    {nullptr, "在发呆的"},
    {nullptr, "看起来很幸福的"},
    {nullptr, "气呼呼的"},
    {nullptr, "笑眯眯的"},
    {nullptr, "泪汪汪的"},
    {nullptr, "心情好的"},
    {nullptr, "心情不好的"},
    {nullptr, "聪慧的"},
    {nullptr, "狂暴的"},
    {nullptr, "伺机而动的"},
    {nullptr, "粗犷的"},
    {nullptr, "温柔的"},
    {nullptr, "慌慌张张的"},
    {nullptr, "充满干劲的"},
    {nullptr, "毫无干劲的"},
    {nullptr, "嚣张跋扈的"},
    {nullptr, "缺乏自信的"},
    {nullptr, "朴素的"},
    {nullptr, "装模作样的"},
    {nullptr, "精力充沛的"},
    {nullptr, "看似疲惫的"},
};

const MarkText CHINESE_TRADITIONAL[] = {
    {nullptr, "肚子餓扁了的"},
    {nullptr, "想睡覺的"},
    {nullptr, "開始犯睏的"},
    {nullptr, "很早就醒來的"},
    {nullptr, "盯著雲看的"},
    {nullptr, "在雨中哽咽的"},
    {nullptr, "對打雷大呼小叫的"},
    {nullptr, "在雪裡打滾的"},
    {nullptr, "凍得發抖的"},
    {nullptr, "喉嚨乾渴的"},
    {nullptr, "滿身沙子的"},
    {nullptr, "對霧感到困惑的"},
    {nullptr, "剛釣上來活蹦亂跳的"},
    {nullptr, "喜歡咖哩的"},
    {nullptr, "不怕人的"},
    {nullptr, "沒見過人類的"},
    {nullptr, "脾氣暴躁的"},
    {nullptr, "腦袋空空的"},
    {nullptr, "心跳不已的"},
    {nullptr, "興奮的"},
    {nullptr, "感覺到氣場的"},
    {nullptr, "酷酷的"},
    {nullptr, "好鬥的"},
    {nullptr, "在發呆的"},
    {nullptr, "看起來很幸福的"},
    {nullptr, "氣呼呼的"},
    {nullptr, "笑瞇瞇的"},
    {nullptr, "淚汪汪的"},
    {nullptr, "心情好的"},
    {nullptr, "心情不好的"},
    {nullptr, "聰慧的"},
    {nullptr, "狂暴的"},
    {nullptr, "伺機而動的"},
    {nullptr, "粗獷的"},
    {nullptr, "溫柔的"},
    {nullptr, "慌慌張張的"},
    {nullptr, "充滿幹勁的"},
    {nullptr, "毫無幹勁的"},
    {nullptr, "囂張跋扈的"},
    {nullptr, "缺乏自信的"},
    {nullptr, "樸素的"},
    {nullptr, "裝模作樣的"},
    {nullptr, "精力充沛的"},
    {nullptr, "看似疲憊的"},
};


const char* const SLUGS[] = {
    "lunchtime",
    "sleepy-time",
    "dusk",
    "dawn",
    "cloudy",
    "rainy",
    "stormy",
    "snowy",
    "blizzard",
    "dry",
    "sandstorm",
    "misty",
    "fishing",
    "curry",
    "uncommon",
    "rare",
    "rowdy",
    "absent-minded",
    "jittery",
    "excited",
    "charismatic",
    "calmness",
    "intense",
    "zoned-out",
    "joyful",
    "angry",
    "smiley",
    "teary",
    "upbeat",
    "peeved",
    "intellectual",
    "ferocious",
    "crafty",
    "scowling",
    "kindly",
    "flustered",
    "pumped-up",
    "zero-energy",
    "prideful",
    "unsure",
    "humble",
    "thorny",
    "vigor",
    "slump",
};

static_assert(std::size(SLUGS) == MARKS);
static_assert(std::size(ENGLISH) == MARKS);
static_assert(std::size(JAPANESE) == MARKS);
static_assert(std::size(SPANISH) == MARKS);
static_assert(std::size(FRENCH) == MARKS);
static_assert(std::size(GERMAN) == MARKS);
static_assert(std::size(ITALIAN) == MARKS);
static_assert(std::size(KOREAN) == MARKS);
static_assert(std::size(CHINESE_SIMPLIFIED) == MARKS);
static_assert(std::size(CHINESE_TRADITIONAL) == MARKS);


struct MarkLanguage{
    const MarkText* texts;
    std::u32string mark;    //  The word that is in the name of every mark.
    std::u32string ribbon;
};
MarkLanguage mark_language(Language language){
    switch (language){
    case Language::English:             return {ENGLISH, U"mark", U"ribbon"};
    case Language::Japanese:            return {JAPANESE, U"あかし", U"リボン"};
    case Language::Spanish:             return {SPANISH, U"emblema", U"cinta"};
    case Language::French:              return {FRENCH, U"insigne", U"ruban"};
    case Language::German:              return {GERMAN, U"zeichen", U"band"};
    case Language::Italian:             return {ITALIAN, U"emblema", U"fiocco"};
    case Language::Korean:              return {KOREAN, U"증표", U"리본"};
    case Language::ChineseSimplified:   return {CHINESE_SIMPLIFIED, U"之证", U"奖章"};
    case Language::ChineseTraditional:  return {CHINESE_TRADITIONAL, U"之證", U"獎章"};
    default:                            return {nullptr, {}, {}};
    }
}

std::u32string normalize(const std::u32string& text){
    return OCR::normalize_utf32(utf32_to_str(text));
}


//  How well "target" fits the line: 0 is perfect. Nothing if it isn't there.
std::optional<double> match_line(const std::u32string& target, const std::u32string& line){
    if (target.empty() || line.empty()){
        return std::nullopt;
    }
    //  A short text is easily part of something else. It has to be the whole line.
    const size_t distance = target.size() < 6
        ? OCR::levenshtein_distance(target, line)
        : OCR::levenshtein_distance_substring(target, line);
    if (distance * 6 > target.size()){
        return std::nullopt;
    }
    return (double)distance / (double)target.size();
}

}



std::string mark_to_string(Mark mark){
    switch (mark){
    case Mark::NONE:
        return "no mark";
    case Mark::UNKNOWN:
        return "a mark that could not be read";
    default:;
    }
    const size_t index = (size_t)mark - (size_t)Mark::Lunchtime;
    if (index >= MARKS){
        return "?";
    }
    return ENGLISH[index].name + std::string(" (") + ENGLISH[index].title + ")";
}


MarkResult find_mark(Language language, const std::vector<std::string>& lines, bool titles){
    const MarkLanguage data = mark_language(language);
    if (data.texts == nullptr){
        return {};
    }

    std::vector<std::u32string> normalized;
    normalized.reserve(lines.size());
    for (const std::string& line : lines){
        normalized.emplace_back(OCR::normalize_utf32(line));
    }

    //  The best fit. Of two that fit as well: the one that is there letter for letter, as
    //  "ごうせつ" and "こうせつ" are the same without their accents, and then the longer one,
    //  as "슬슬 졸린" has "졸린" in it.
    MarkResult best;
    double best_distance = 1;
    bool best_exact = false;
    size_t best_length = 0;
    for (size_t index = 0; index < MARKS; index++){
        for (const char* text : {data.texts[index].name, titles ? data.texts[index].title : nullptr}){
            if (text == nullptr){
                continue;
            }
            const std::u32string target = OCR::normalize_utf32(text);
            for (size_t c = 0; c < lines.size(); c++){
                const std::optional<double> distance = match_line(target, normalized[c]);
                if (!distance){
                    continue;
                }
                const bool exact = lines[c].find(text) != std::string::npos;
                if (*distance > best_distance){
                    continue;
                }
                if (*distance < best_distance || std::pair(exact, target.size()) > std::pair(best_exact, best_length)){
                    best.mark = (Mark)((size_t)Mark::Lunchtime + index);
                    best.text = lines[c];
                    best_distance = *distance;
                    best_exact = exact;
                    best_length = target.size();
                }
            }
        }
    }
    if (best.mark != Mark::NONE){
        return best;
    }

    //  "... Mark", but none that is known. The headline of the page can have the word
    //  too: by itself, in the plural or together with the ribbons. The markings of the
    //  boxes are something else.
    const std::u32string mark = normalize(data.mark);
    const std::u32string ribbon = normalize(data.ribbon);
    const std::u32string marking = normalize(U"marking");
    for (size_t c = 0; c < lines.size(); c++){
        const std::u32string& line = normalized[c];
        if (line.find(mark) == std::u32string::npos ||
            line.find(ribbon) != std::u32string::npos ||
            line.find(marking) != std::u32string::npos ||
            line.size() < mark.size() + 2
        ){
            continue;
        }
        return {Mark::UNKNOWN, lines[c]};
    }
    return {};
}



const EnumDropdownDatabase<MarkFilter>& MarkFilter_Database(){
    static const EnumDropdownDatabase<MarkFilter> DATABASE = []{
        EnumDropdownDatabase<MarkFilter> database{
            {MarkFilter::ANYTHING,          "anything",         "With or without a mark"},
            {MarkFilter::ANY_MARK,          "any-mark",         "Any mark"},
            {MarkFilter::TIME_OR_WEATHER,   "time-or-weather",  "Any time or weather mark"},
            {MarkFilter::PERSONALITY,       "personality",      "Any personality mark"},
        };
        for (size_t c = 0; c < MARKS; c++){
            const Mark mark = (Mark)((size_t)Mark::Lunchtime + c);
            //  Not on a Pokemon that a program can catch over and over again.
            if (mark == Mark::Fishing || mark == Mark::Curry){
                continue;
            }
            database.add(
                (MarkFilter)((int)MarkFilter::FIRST_MARK + (int)mark),
                SLUGS[c], mark_to_string(mark), true
            );
        }
        return database;
    }();
    return DATABASE;
}

bool mark_filter_match(MarkFilter filter, Mark mark){
    if (filter == MarkFilter::ANYTHING){
        return true;
    }
    if (mark == Mark::NONE){
        return false;
    }
    if (mark == Mark::UNKNOWN){
        return true;
    }
    switch (filter){
    case MarkFilter::ANY_MARK:
        return true;
    case MarkFilter::TIME_OR_WEATHER:
        return mark >= Mark::Lunchtime && mark <= Mark::Misty;
    case MarkFilter::PERSONALITY:
        return mark >= Mark::Rowdy && mark <= Mark::Slump;
    default:
        return (int)filter == (int)MarkFilter::FIRST_MARK + (int)mark;
    }
}



namespace{

class Test_MarkReader : public UnitTest{
public:
    Test_MarkReader()
        : UnitTest("PokemonSwSh::MarkReader")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Every name and every title of every language is that mark.
        for (Language language : {
            Language::English, Language::Japanese, Language::Spanish, Language::French,
            Language::German, Language::Italian, Language::Korean,
            Language::ChineseSimplified, Language::ChineseTraditional,
        }){
            const MarkText* texts = mark_language(language).texts;
            for (size_t c = 0; c < MARKS; c++){
                const Mark expected = (Mark)((size_t)Mark::Lunchtime + c);
                for (const char* text : {texts[c].name, texts[c].title}){
                    if (text == nullptr){
                        continue;
                    }
                    const Mark actual = find_mark(language, {"Keldeo", "Lv. 65", text}, text == texts[c].title).mark;
                    if (actual != expected){
                        return std::format(
                            "{} \"{}\": {}", language_data(language).name, text, mark_to_string(actual)
                        );
                    }
                }
            }
        }

        struct Case{
            Language language;
            std::vector<std::string> lines;
            Mark expected;
        };
        for (const Case& item : {
            //  Read badly, or in the middle of a line.
            Case{Language::English, {"Uncomrnon Mark"}, Mark::Uncommon},
            Case{Language::English, {"Keldeo the Recluse"}, Mark::Rare},
            Case{Language::English, {"Title: the Catch of the Dav"}, Mark::Fishing},
            Case{Language::German, {"Raritats-Zeichen"}, Mark::Rare},
            Case{Language::French, {"Insigne Secheresse"}, Mark::Dry},
            //  One is part of the other.
            Case{Language::Korean, {"슬슬 졸린"}, Mark::Dusk},
            //  A mark that isn't in the list.
            Case{Language::English, {"Xyzzyq Mark"}, Mark::UNKNOWN},
            Case{Language::ChineseSimplified, {"稀有之证"}, Mark::UNKNOWN},
            //  The text of the other pages.
            Case{Language::English, {}, Mark::NONE},
            Case{Language::English, {"Ribbons & Marks", "Marks", "Mark"}, Mark::NONE},
            Case{Language::English, {"Best Friends Ribbon"}, Mark::NONE},
            Case{Language::English, {"Change markings"}, Mark::NONE},
            Case{Language::English, {
                "Articuno", "Lv. 70", "No. 144", "Type", "Psychic", "Flying", "Original Trainer",
                "ID No.", "Item", "None", "Exp. Points", "To Next Lv.",
                "Naughty nature.", "Met at Lv. 70 on the Crown Tundra.", "Likes to thrash about.",
                "HP", "Attack", "Sp. Atk", "Competitive", "Hurricane", "Freezing Glare", "Agility", "Recover"
            }, Mark::NONE},
            Case{Language::German, {"Arktos", "Hitziges Wesen", "Liebt es, um sich zu schlagen"}, Mark::NONE},
            Case{Language::None, {"Rare Mark"}, Mark::NONE},
        }){
            const MarkResult actual = find_mark(item.language, item.lines, true);
            if (actual.mark != item.expected){
                return std::format(
                    "\"{}\": {}, from \"{}\"",
                    item.lines.empty() ? "" : item.lines[0], mark_to_string(actual.mark), actual.text
                );
            }
        }

        //  A nature, an ability and a move that look like a title.
        if (find_mark(Language::Italian, {"Gentile"}, false).mark != Mark::NONE ||
            find_mark(Language::Spanish, {"Madrugador"}, false).mark != Mark::NONE ||
            find_mark(Language::French, {"Balle Fer"}, false).mark != Mark::NONE
        ){
            return "A word of another page was taken for a title.";
        }

        //  The filter.
        const MarkFilter RARE = (MarkFilter)((int)MarkFilter::FIRST_MARK + (int)Mark::Rare);
        struct Filter{
            MarkFilter filter;
            Mark mark;
            bool expected;
        };
        for (const Filter& item : {
            Filter{MarkFilter::ANYTHING, Mark::NONE, true},
            Filter{MarkFilter::ANYTHING, Mark::Rare, true},
            Filter{MarkFilter::ANY_MARK, Mark::NONE, false},
            Filter{MarkFilter::ANY_MARK, Mark::UNKNOWN, true},
            Filter{MarkFilter::ANY_MARK, Mark::Slump, true},
            Filter{MarkFilter::TIME_OR_WEATHER, Mark::Lunchtime, true},
            Filter{MarkFilter::TIME_OR_WEATHER, Mark::Misty, true},
            Filter{MarkFilter::TIME_OR_WEATHER, Mark::Uncommon, false},
            Filter{MarkFilter::PERSONALITY, Mark::Rowdy, true},
            Filter{MarkFilter::PERSONALITY, Mark::Slump, true},
            Filter{MarkFilter::PERSONALITY, Mark::Rare, false},
            Filter{RARE, Mark::Rare, true},
            Filter{RARE, Mark::Uncommon, false},
            Filter{RARE, Mark::NONE, false},
            Filter{RARE, Mark::UNKNOWN, true},
        }){
            if (mark_filter_match(item.filter, item.mark) != item.expected){
                return std::format("Filter {} and {}", (int)item.filter, mark_to_string(item.mark));
            }
        }
        const EnumEntry* rare = MarkFilter_Database().find_slug("rare");
        if (rare == nullptr || rare->enum_value != (size_t)RARE){
            return "The filter \"rare\" is not the Rare Mark.";
        }
        return true;
    }
};

}

void add_tests_MarkReader(UnitTestDatabase& database){
    database.add<Test_MarkReader>();
}



}
}
}
