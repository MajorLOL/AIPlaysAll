/*  BDSP AutoStory - Bag item reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <string_view>
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/OCR/OCR_RawTesseractOCR.h"
#include "CommonTools/OCR/OCR_SmallDictionaryMatcher.h"
#include "PokemonBDSP_AutoStoryBagItemReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

namespace{

//  The story's items in the same form as Packages' *OCR.json dictionaries
//  (language -> slug -> names), so it can move to a resource file unchanged.
//  Names are the games' official ones; Poke Ball's match PokeballNameOCR.json.
//  AIPlaysAll: the shops' items after Oreburgh City and the Bicycle; Potions,
//  Revives and Balls as in ItemPrinterPrizeOCR.json and AuctionItemNameOCR.json.
constexpr std::string_view STORY_ITEM_OCR = R"JSON({
"eng": {
    "potion": ["Potion"], "antidote": ["Antidote"], "paralyze-heal": ["Paralyze Heal"],
    "awakening": ["Awakening"], "poke-ball": ["Poké Ball", "Poke Ball"], "repel": ["Repel"],
    "super-repel": ["Super Repel"], "max-repel": ["Max Repel"], "escape-rope": ["Escape Rope"],
    "super-potion": ["Super Potion"], "hyper-potion": ["Hyper Potion"], "max-potion": ["Max Potion"],
    "full-restore": ["Full Restore"], "revive": ["Revive"], "full-heal": ["Full Heal"],
    "burn-heal": ["Burn Heal"], "ice-heal": ["Ice Heal"], "great-ball": ["Great Ball"],
    "ultra-ball": ["Ultra Ball"], "bicycle": ["Bicycle"],
    "x-attack": ["X Attack"], "x-sp-atk": ["X Sp. Atk"], "x-speed": ["X Speed"],
    "master-ball": ["Master Ball"]
},
"fra": {
    "potion": ["Potion"], "antidote": ["Antidote"], "paralyze-heal": ["Anti-Para"],
    "awakening": ["Réveil"], "poke-ball": ["Poké Ball"], "repel": ["Repousse"],
    "super-repel": ["Super Repousse"], "max-repel": ["Repousse Max"], "escape-rope": ["Corde Sortie"],
    "super-potion": ["Super Potion"], "hyper-potion": ["Hyper Potion"], "max-potion": ["Potion Max"],
    "full-restore": ["Guérison"], "revive": ["Rappel"], "full-heal": ["Total Soin"],
    "burn-heal": ["Anti-Brûle"], "ice-heal": ["Antigel"], "great-ball": ["Super Ball"],
    "ultra-ball": ["Hyper Ball"], "bicycle": ["Bicyclette"],
    "x-attack": ["Attaque +"], "x-sp-atk": ["Atq. Spé. +"], "x-speed": ["Vitesse +"],
    "master-ball": ["Master Ball"]
},
"deu": {
    "potion": ["Trank"], "antidote": ["Gegengift"], "paralyze-heal": ["Para-Heiler"],
    "awakening": ["Aufwecker"], "poke-ball": ["Pokéball"], "repel": ["Schutz"],
    "super-repel": ["Superschutz"], "max-repel": ["Top-Schutz"], "escape-rope": ["Fluchtseil"],
    "super-potion": ["Supertrank"], "hyper-potion": ["Hypertrank"], "max-potion": ["Top-Trank"],
    "full-restore": ["Top-Genesung"], "revive": ["Beleber"], "full-heal": ["Hyperheiler"],
    "burn-heal": ["Feuerheiler"], "ice-heal": ["Eisheiler"], "great-ball": ["Superball"],
    "ultra-ball": ["Hyperball"], "bicycle": ["Fahrrad"],
    "x-attack": ["X-Angriff"], "x-sp-atk": ["X-Sp.-Ang."], "x-speed": ["X-Initiative"],
    "master-ball": ["Meisterball"]
},
"spa": {
    "potion": ["Poción"], "antidote": ["Antídoto"], "paralyze-heal": ["Antiparalizador"],
    "awakening": ["Despertar"], "poke-ball": ["Poké Ball", "Poke Ball"], "repel": ["Repelente"],
    "super-repel": ["Superrepelente"], "max-repel": ["Repelente Máximo"], "escape-rope": ["Cuerda Huida"],
    "super-potion": ["Superpoción"], "hyper-potion": ["Hiperpoción"], "max-potion": ["Poción Máxima"],
    "full-restore": ["Restaurar Todo"], "revive": ["Revivir"], "full-heal": ["Cura Total"],
    "burn-heal": ["Antiquemar"], "ice-heal": ["Antihielo"], "great-ball": ["Super Ball"],
    "ultra-ball": ["Ultra Ball"], "bicycle": ["Bicicleta", "Bici"],
    "x-attack": ["Ataque X"], "x-sp-atk": ["At. Especial X"], "x-speed": ["Velocidad X"],
    "master-ball": ["Master Ball"]
},
"ita": {
    "potion": ["Pozione"], "antidote": ["Antidoto"], "paralyze-heal": ["Antiparalisi"],
    "awakening": ["Sveglia"], "poke-ball": ["Poké Ball"], "repel": ["Repellente"],
    "super-repel": ["Superrepellente"], "max-repel": ["Repellente Max"], "escape-rope": ["Fune di fuga"],
    "super-potion": ["Superpozione"], "hyper-potion": ["Iperpozione"], "max-potion": ["Pozione Max"],
    "full-restore": ["Ricarica Totale"], "revive": ["Revitalizzante"], "full-heal": ["Cura Totale"],
    "burn-heal": ["Antiscottatura"], "ice-heal": ["Antigelo"], "great-ball": ["Mega Ball"],
    "ultra-ball": ["Ultra Ball"], "bicycle": ["Bicicletta", "Bici"],
    "x-attack": ["Attacco X"], "x-sp-atk": ["Att. Speciale X"], "x-speed": ["Velocità X"],
    "master-ball": ["Master Ball"]
},
"jpn": {
    "potion": ["キズぐすり"], "antidote": ["どくけし"], "paralyze-heal": ["まひなおし"],
    "awakening": ["ねむけざまし"], "poke-ball": ["モンスターボール"], "repel": ["むしよけスプレー"],
    "super-repel": ["シルバースプレー"], "max-repel": ["ゴールドスプレー"], "escape-rope": ["あなぬけのヒモ"],
    "super-potion": ["いいキズぐすり"], "hyper-potion": ["すごいキズぐすり"], "max-potion": ["まんたんのくすり"],
    "full-restore": ["かいふくのくすり"], "revive": ["げんきのかけら"], "full-heal": ["なんでもなおし"],
    "burn-heal": ["やけどなおし"], "ice-heal": ["こおりなおし"], "great-ball": ["スーパーボール"],
    "ultra-ball": ["ハイパーボール"], "bicycle": ["じてんしゃ"],
    "x-attack": ["プラスパワー"], "x-sp-atk": ["スペシャルアップ"], "x-speed": ["スピーダー"],
    "master-ball": ["マスターボール"]
},
"kor": {
    "potion": ["상처약"], "antidote": ["해독제"], "paralyze-heal": ["마비치료제"],
    "awakening": ["잠깨는약"], "poke-ball": ["몬스터볼"], "repel": ["벌레회피스프레이"],
    "super-repel": ["실버스프레이"], "max-repel": ["골드스프레이"], "escape-rope": ["동굴탈출로프"],
    "super-potion": ["좋은상처약"], "hyper-potion": ["고급상처약"], "max-potion": ["풀회복약"],
    "full-restore": ["회복약"], "revive": ["기력의조각"], "full-heal": ["만병통치제"],
    "burn-heal": ["화상치료제"], "ice-heal": ["얼음상태치료제"], "great-ball": ["슈퍼볼", "수퍼볼"],
    "ultra-ball": ["하이퍼볼"], "bicycle": ["자전거"],
    "x-attack": ["플러스파워"], "x-sp-atk": ["스페셜업"], "x-speed": ["스피드업"],
    "master-ball": ["마스터볼"]
},
"chi_sim": {
    "potion": ["伤药"], "antidote": ["解毒药"], "paralyze-heal": ["解麻药"],
    "awakening": ["解眠药"], "poke-ball": ["精灵球"], "repel": ["除虫喷雾"],
    "super-repel": ["白银喷雾"], "max-repel": ["黄金喷雾"], "escape-rope": ["离洞绳"],
    "super-potion": ["好伤药"], "hyper-potion": ["厉害伤药"], "max-potion": ["全满药"],
    "full-restore": ["全复药"], "revive": ["活力碎片"], "full-heal": ["万灵药"],
    "burn-heal": ["灼伤药"], "ice-heal": ["解冻药"], "great-ball": ["超级球"],
    "ultra-ball": ["高级球"], "bicycle": ["自行车"],
    "x-attack": ["力量强化"], "x-sp-atk": ["特攻强化"], "x-speed": ["速度强化"],
    "master-ball": ["大师球"]
},
"chi_tra": {
    "potion": ["傷藥"], "antidote": ["解毒藥"], "paralyze-heal": ["解麻藥"],
    "awakening": ["解眠藥"], "poke-ball": ["精靈球"], "repel": ["除蟲噴霧"],
    "super-repel": ["白銀噴霧"], "max-repel": ["黃金噴霧"], "escape-rope": ["離洞繩"],
    "super-potion": ["好傷藥"], "hyper-potion": ["厲害傷藥"], "max-potion": ["全滿藥"],
    "full-restore": ["全復藥"], "revive": ["活力碎片"], "full-heal": ["萬靈藥"],
    "burn-heal": ["灼傷藥"], "ice-heal": ["解凍藥"], "great-ball": ["超級球"],
    "ultra-ball": ["高級球"], "bicycle": ["自行車", "腳踏車"],
    "x-attack": ["力量強化"], "x-sp-atk": ["特攻強化"], "x-speed": ["速度強化"],
    "master-ball": ["大師球"]
}
})JSON";

class StoryItemMatcher : public OCR::SmallDictionaryMatcher{
public:
    static constexpr double MAX_LOG10P = -1.40;
    static constexpr double MAX_LOG10P_SPREAD = 0.50;

    static const StoryItemMatcher& instance(){
        static const StoryItemMatcher matcher;
        return matcher;
    }

    std::string read(Logger& logger, Language language, const ImageViewRGB32& image) const{
        if (!languages()[language]){
            return "";
        }
        //  The list's names are dark gray on the white rows and on the
        //  cursor's highlight.
        static const std::vector<OCR::TextColorRange> DARK_TEXT{
            {0xff000000, 0xff606060},
            {0xff000000, 0xff808080},
            {0xff000000, 0xffa0a0a0},
        };
        const OCR::StringMatchResult result = match_substring_from_image_multifiltered(
            &logger, language, image, DARK_TEXT,
            MAX_LOG10P, MAX_LOG10P_SPREAD, 0.01, 0.50
        );
        return result.results.empty() ? "" : result.results.begin()->second.token;
    }

private:
    StoryItemMatcher()
        : SmallDictionaryMatcher(parse_json(std::string(STORY_ITEM_OCR)).to_object_throw())
    {}
};

} // namespace


std::string read_bag_item_slug(Logger& logger, Language language, const ImageViewRGB32& image){
    const std::string slug = StoryItemMatcher::instance().read(logger, language, image);
    return slug.empty() ? tm_slug(OCR::tesseract_ocr_read(Language::English, image)) : slug;
}

std::string tm_slug(const std::string& text){
    const auto digit = [&](size_t i){ return i < text.size() && text[i] >= '0' && text[i] <= '9'; };
    size_t at = 0;
    while (at < text.size() && !digit(at)){
        at++;
    }
    size_t length = 0;
    while (digit(at + length)){
        length++;
    }
    //  "TM035" is TM35.
    if (at > 0 && length == 3 && text[at] == '0'){
        at++;
        length--;
    }
    return at > 0 && (length == 2 || length == 3) ? "tm" + text.substr(at, length) : "";
}


} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation
