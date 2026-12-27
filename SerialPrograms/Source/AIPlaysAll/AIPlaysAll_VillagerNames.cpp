/*  AIPlaysAll Villager Names
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <iterator>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "CommonTools/OCR/OCR_TextMatcher.h"
#include "AIPlaysAll_VillagerNames.h"

namespace PokemonAutomation{
namespace AIPlaysAll{



namespace{

//  English | German | French | Spanish | Italian | Japanese | Chinese. With "/"
//  two names of one language: of America and of Europe (the Netherlands).
//  Copyright (c) 2020 Norviah, MIT: Licenses/animal-crossing-MIT.txt.
const char* const VILLAGERS[] = {
    "Ace|Helge|Boumboum|Uno|Asso|フェザー|羽毛",
    "Admiral|Ansgar|Maréchal|Avutardo|Adolfo|イッテツ|李彻",
    "Agent S|Karin|Ninjette|Fardilia|Agente S|２ごう|阿二",
    "Agnes|Nora|Pansy|Negrea/Nerea|Maia|アグネス|古乃欣",
    "Al|Kokong|Gustave|Álex|Gregorio|たもつ|阿保",
    "Alfonso|Markus|Alphonse|Kaimán|Alfonso|アルベルト|阿泥",
    "Alice|Konny|Alice|Zelanda|Alice|メルボルン|莫儿",
    "Alli|Ali|Allie|Codrila|Alli|クロコ|鳄罗思",
    "Amelia|Adelheid|Aurélie|Amelia|Amelia|アンデス|安地斯",
    "Anabelle|Annabell|Anabelle|Anabel|Annalisa|あるみ|有美",
    "Anchovy|Armin|Miguel|Boquerón|Acciuga|アンチョビ|凤尾",
    "Angus|Angus|Angus|Aliste|Angus|セルバンテス|施万德",
    "Anicotti|Eva|Annie|Clorinda|Squitta|ラザニア|罗萱儿",
    "Ankha|Kleo|Neferti|Patri|Cleo|ナイル|艳后",
    "Annalisa|Annalena|Roberta|Alba|Anita|みやび|小雅",
    "Annalise|Annerose|Âne-lise|Isadora|Lisa|シルブプレ|舒芙蕾",
    "Antonio|Siggi|Antonio|Antonio|Antonio|マコト|阿诚",
    "Apollo|Apollo|Apollon|Apolo|Apollo|アポロ|阿波罗",
    "Apple|Jessi|Esther|Rosi|Cicci|アップル|苹果",
    "Astrid|Astrid|Rhona|Astrid|Stella|キッズ|童儿",
    "Audie|Katharina|Monica|Mónica|Lupilia|モニカ|莫妮卡",
    "Aurora|Sonja|Aurore|Aurora|Aurora|オーロラ|欧若拉",
    "Ava|Gisela|Eva|Ava|Ava|ドミグラ|陶米咕",
    "Avery|Quetzal|Faust|Cuzco|Falco|クスケチャ|安谷斯",
    "Axel|Axel|Axel|Eustakio|Sandro|エックスエル|大大",
    "Azalea|Jasmin|Azalée|Azalea|Ortensia|ペチュニア|碧芊",
    "Baabara|Babsi|Bêêtty|Beelén|Bea|トロワ|华尔滋",
    "Bam|Benjamin|Nacer|Cornelio|Cornelio|タケル|小健",
    "Bangle|Tamara|Bengale|Felina|Tigrizia|ルーズ|卢姿",
    "Barold|Hubert|Manu|Plácido|Placido|ニッシー|阿西",
    "Bea|Bea|Béa|Bea|Cucciola|ベーグル|贝果",
    "Beardo|Berthold|Eustache|Bernabé|Barnaba|ベアード|熊大叔",
    "Beau|Martin|Stefaon|Lope|Gigi|ペーター|彼得",
    "Becky|Inga|Sonya|Ramina|Annetta|アリア|咏旋",
    "Bella|Susi|Belle|Prity|Bella|イザベラ|贝拉",
    "Benedict|Benedikt|Dimitri|Benito|Biagio|ぺしみち|沛希",
    "Benjamin|Wastl|Bernardo|Bernardo|Bernardo|ハチ|小八",
    "Bertha|Berta|Bertha|Berta|Umberta|あんこ|豆沙",
    "Bettina|Schoki|Sabrina|Ottina|Rattina|マルコ|丸子",
    "Bianca|Bettina|Noémie|Bianca|Grattina|コユキ|小雪",
    "Biff|Norbert|Biff|Pipo|Pippo|ガブリエル|贾宝为",
    "Big Top|Benni|Miles|Déivid|Grande C|３ごう|阿三",
    "Bill|Bill|Choco|Paquito|Gino|ピータン|皮蛋",
    "Billy|Hennes|Seguin|Brito|Billy|アーシンド|亚星",
    "Biskit|Keks|Crocket|Amnesio|Buffetto|ロビン|罗宾",
    "Bitty|Biggi|Potama|Ofelia|Rosetta|エーミー|艾咪",
    "Blaire|Klara|Cachou|Azabache|Ghianda|シルエット|小影",
    "Blanche|Christa|Sophie|Rocío|Emilia|しのぶ|小偲",
    "Bluebear|Birte|Myrtille|Celeste|Azzurra|グルミン|娃娃",
    "Bob|Jens|Robert|Arándano|Bob|ニコバン|阿判",
    "Bonbon|Henrike|Sylvette|Chocolat|Lolly|ミミィ|妙妙",
    "Bones|Strolch|Nonos|Cándido|Tobia|トミ|阿富",
    "Boomer|Max|Ethan|Serafino|Icaro|ショーイ|秀益",
    "Boone|Kong|Babouin|Babú|Babu|まんたろう|万泰",
    "Boots|Tilmann|Croko|Braulio|Crocco|ホウサク|丰年",
    "Boris|Bolle|Boris|Boris|Boris|ダリー|达利",
    "Boyd|Boyd|Primo|Bunga|Brando|ボイド|空空",
    "Bree|Jenny|Quenotte|Brie|Ginella|サラ|西瓜皮",
    "Broccolo|Fritzi|Steven|Brócoli|Franco|ブロッコリー|茜蓝",
    "Broffina|Elfriede|Jo|Brunilda|Concetta|カサンドラ|凯西",
    "Bruce|Oswald|Boubou|Aristo|Arturo|ブルース|布鹿斯",
    "Bubbles|Christin|Hippy|Hipólita|Ippolita|チャコ|曹珂",
    "Buck|Rudi|Daniel|Trotón|Trottolo|ヴァヤシコフ|威亚",
    "Bud|Dieter|Léonard|Surfleo|Leo|グラさん|莫敬",
    "Bunnie|Mimmi|Clara|Coni|Bonny|リリアン|莉莉安",
    "Butch|Hasso|Avril|Bruno|Attila|ジョン|约翰",
    "Buzz|Balduin|Phébus|Nabar|Golia|ひでよし|继光",
    "Cally|Hörnchen|Célia|Almendra|Rosa|パセリ|小芹",
    "Camofrog|Tarno|Milos|Comando|Crambo|フルメタル|迷仔",
    "Canberra|Caroline|Kolala|Canberra|Canberra|キャンベラ|简培菈",
    "Candi|Renate|Sucrette|Chuchi|Mella|かんゆ|甘油",
    "Carmen|Hilda|Zoé|Linda|Conny|チョコ|巧蔻",
    "Caroline|Ricarda|Isabelle|Mariló|Carolina|キャロライン|贾萝琳",
    "Carrie|Carola|Kanga|Lola|Taschina|マミィ|妈咪",
    "Cashmere|Lana|Cashmir|Cachemir|Cashmere|ラムール|爱睦",
    "Celia|Lora|Garance|Jazmín|Celia|ティファニー|蒂芬妮",
    "Cephalobot|Tentatron|Octoborg|Octoberto|Polpobot|ギーガー|吉格尔",
    "Cesar|Alfredo|César|César|Cesare|アラン|阿朗",
    "Chabwick|Achim|Zinzin|Gabino|Ottone|のぶお|信雄",
    "Chadder|Charlie|Mozzar|Roque|Gruviero|チーズ|起司",
    "Chai|Chai|Chaï|Chai|Chai|フィーカ|啡卡",
    "Charlise|Tabea|Zabou|Charo|Orsola|チャーミー|恰咪",
    "Chelsea|Chelsea|Chelsea|Chelsea|Chelsea|チェルシー|雀儿喜",
    "Cheri|Claudia|Rosalie|Cerecita|Bonbon|アセロラ|樱桃",
    "Cherry|Bella|Anna|Luna|Amarena|ハンナ|花娜",
    "Chester|Eduard|Placide|Osunio|Clemente|パンタ|胖达",
    "Chevre|Anette|Biquette|Cabriola|Diletta|ユキ|雪儿",
    "Chief|Sascha|Chef|Zoilo|Artiglio|チーフ|施傅",
    "Chops|Clemens|Aaron|Solomín|Lino|トンファン|豚皇",
    "Chow|Chang|Chulin|Pando|Chowchow|チャウヤン|朝阳",
    "Chrissy|Anne|Kristine|Lali|Natascha|クリスチーヌ|克莉琪",
    "Claude|Claude|Claude|Pablo|Claude|ビネガー|阿醋",
    "Claudia|Lilly|Vanina|Lilu|Lilla|マリリン|马丽莲",
    "Clay|Dietmar|Guido|Boliche|Carmelo|どぐろう|子墨",
    "Cleo|Birgit|Cléa|Clotilde|Susanna|アイソトープ|小铀",
    "Clyde|Tommi|Dorian|Moe|Lallo|デースケ|笛笛",
    "Coach|Arnold|Arnold|Cacho|Ercole|テッチャン|大常",
    "Cobb|Rolo|Porken|Franfuá|Wurst|ハカセ|博士",
    "Coco|Koko|Coco|Cocoloca|Coco|やよい|仰韶",
    "Cole|Karl|Épicure|Nicolás|Lello|アマミン|阿甘",
    "Colton|Carsten|Tony|Furio|Furio|アンソニー|安索尼",
    "Cookie|Rosi|Cookie|Purita|Briciola|ペリーヌ|珮琳",
    "Cousteau|Jacques|Figaro|Cousteau|Jacques|ハルマキ|春卷",
    "Cranston|Guido|Gabin|Carmelo|Carmine|トキオ|朱禄",
    "Croque|Carlo|Carlos|Ranolfo|Gracido|タイシ|太子",
    "Cube|Cube|Cube|Cube|Cubetto|ビス|罗斯",
    "Curlos|Locke|Tonton|Carnerio|Boccolo|カルロス|贾洛斯",
    "Curly|Oink|Tirbou|Rufueto|Ricciolo|ハムカツ|胜利",
    "Curt|Kurt|Curt|Gorbaché|Curt|ガンテツ|铁熊",
    "Cyd|Sid|Punk|Ramón|Sid|パンクス|庞克斯",
    "Cyrano|Theo|Cyrano|Cirano|Cirano|さくらじま|阳明",
    "Daisy|Doris|Naomie|Luisa|Fiorella|バニラ|香草",
    "Deena|Olivia|Mina|Martita|Dina|まりも|球藻",
    "Deirdre|Dina|Bichoune|Venada|Daria|ナディア|娣雅",
    "Del|Krokki|Hector|Croco|Krokki|ヤマト|大和",
    "Deli|Anton|Magogo|Cana|Bobo|デリー|德里",
    "Derwin|Erwin|Prof|Torcuato|Mike|ボン|阿坊",
    "Diana|Vroni|Didi|Bambina|Diana|ナタリー|倪家莉",
    "Diva|Dörte|Violette|Morania|Viola|アイーダ|小睫",
    "Dizzy|Bastian|Pachy|Quique|Annibale|ヒュージ|巨巨",
    "Dobie|Sigmund|Loupiot|Germán|Sigmund|けん|阿研",
    "Doc|Gustl|Doc|Crispín|Doc|トビオ|阿飞",
    "Dom/Donny|Dominik|Bouloche|Fibrilio|Ovilio|ちゃちゃまる|茶茶丸",
    "Dora|Dora|Dora|Dori|Serena|とめ|杜美",
    "Dotty|Doro|Dorothée|Katia|Dotty|マーサ|玛莎",
    "Drago|Frederik|Drago|Dragonio|Dragonio|タツオ|阿龙",
    "Drake|Gustav|Colvert|Draco|Drago|フォアグラ|肥肝",
    "Drift|Caspar|Gordon|Surfín|Prospero|ドク|毒仔",
    "Ed|Hermann|Édouard|Crinaldo|Codino|キザノホマレ|马誉",
    "Egbert|Waldemar|Herbert|Norberto|Chicco|しもやけ|黄金鸡",
    "Elise|Steffi|Élise|Mayra|Elisa|モンこ|孟琪",
    "Ellie|Elfi|Ella|Eli|Elly|エクレア|泡芙",
    "Elmer|Emil|Martin|Jacinto|Oreste|サブレ|酥饼",
    "Eloise|Frauke|Éloïse|Eloísa|Eloisa|エレフィン|艾勒芬",
    "Elvis|Leonardo|Elvis|Elvis|Elvis|キング|皇狮",
    "Erik|Erik|Abraham|Cervasio|Cervasio|チャック|查克",
    "Étoile|Etoile|Étoile|Etoile|Étoile|エトワール|彩星",
    "Eugene|Sunny|Jamy|Eucalín|Corrado|ロッキー|罗奇",
    "Eunice|Edith|Bérénice|Lanolina|Tenerina|モヘア|毛海儿",
    "Faith|Finchen|Kolette|Felicia|Calipso|マーチ|游琪",
    "Fang|Grimm|Pierrot|Colmillo|Zanna|シベリア|史培亚",
    "Fauna|Fatima|Bibi|Fauna|Cervina|ドレミ|音音",
    "Felicity|Minka|Maud|Micha|Milly|みかっち|美佳",
    "Filbert|Felix|Filibert|Filberto|Scriccio|リッキー|瑞奇",
    "Flip|Pippo|Rudy|Monet|Benny|さすけ|天佑",
    "Flo|Susanne|Nora|Nieves|Nives|レイラ|蕾拉",
    "Flora|Flora|Justine|Azucena|Rosalba|フララ|胡拉拉",
    "Flurry|Emilie|Emma|Lluvia|Meringa|ゆきみ|雪美",
    "Francine|Manu|Nadine|Natacha|Franca|フランソワ|法蓝琪",
    "Frank|Arthur|Greggae|Aquilino|Frank|ハルク|浩克",
    "Freckles|Quacks|Caro|Rebeca|Semola|マグロ|小鲔",
    "Frett|Jupp|Foufou|Ulises|Lionello|シャンペン|祥平",
    "Freya|Freya|Luppa|Lupita|Freya|ツンドラ|冰冰",
    "Friga|Frieda|Friga|Frida|Frida|サブリナ|谢宾娜",
    "Frita|Martina|Clarabêl|Ovinia|Landa|ウェンディ|温蒂",
    "Frobert|Fritz|Verbert|Croaldo|Froberto|コージィ|江适",
    "Fuchsia|Selina|Rosanne|Rosalina|Fuxia|ジェシカ|洁西卡",
    "Gabi|Gabi|Gaby|Piluca|Gabri|ペチカ|珮琪",
    "Gala|Oinka|Camille|Marita|Lisetta|ためこ|小芽",
    "Gaston|Gaston|Gaston|Gastón|Gaston|モサキチ|猛兔",
    "Gayle|Rosa|Odile|Boni|Codrilla|アリゲッティ|爱莉",
    "Genji|Aki|Kali|Sumo|Genji|ゲンジ|儒林",
    "Gigi|Violetta|Gloria|Cleo|Raganà|リンダ|林妲",
    "Gladys|Sandra|Gladys|Gladis|Marta|ちとせ|仙仙",
    "Gloria|Gustavia|Déborah|Jarrea|Pappy|スワンソン|素返真",
    "Goldie|Bienchen|Mirza|Tere|Dora|キャラメル|牛奶糖",
    "Gonzo|Heribert|Gonzo|Bronco|Gonzo|ゴンゾー|钢锁",
    "Goose|Konrad|Pouli|Gus|Chiricò|ケンタ|肯肯",
    "Graham|Günther|Graham|Roelio|Evaristo|グラハム|麦麦",
    "Greta|Gretel|Greta|Jimena|Greta|ふくこ|如意",
    "Grizzly|Gerald|Grizzly|Gruñón|Grizzly|ムー|穆穆",
    "Groucho|Ernst|Ronchon|Groucho|Groucho|クロー|爪爪",
    "Gruff|Gregor|Grognon|Sátiro|Capriolé|ビリー|比利",
    "Gwen|Judith|Gwen|Fabiola|Gelinda|ポーラ|宝拉",
    "Hamlet|Hamid|Jojo|Bombo|Amleto|ハムスケ|哈姆",
    "Hamphrey|Heinrich|Charles|Arsenio|Nerone|ハムジ|小仓",
    "Hans|Hans|Loran|Hans|Grigilio|スナイル|史奈鲁",
    "Harry|Jürgen|Bob|Harpo|Ercolino|オリバー|欧世豪",
    "Hazel|Nadine|Pamela|Anacarda|Cigliola|アイリス|艾栗丝",
    "Henry|Freddy|Henri|Saperto|Renato|ヘンリー|亨利",
    "Hippeux|Herbert|Paulito|Hipóleo|Poppy|ディビッド|戴维",
    "Hopkins|Poldi|Grignote|Saltiago|Azeglio|プースケ|风杰",
    "Hopper|Hauke|Victor|Güiñón|Pinguaio|ダルマン|达满",
    "Hornsby|Rüdiger|Cornio|Rino|Rino|みつお|光雄",
    "Huck|Knuth|Bajoue|Ricardo|Berto|ストロー|吸管",
    "Hugh|Hugo|Bonno|Jacobo|Jambon|クッチャネ|阿猪",
    "Iggly|Pingi|Urbain|Bobo|Piccio|のりまき|花寿司",
    "Ike|Ike|Isaac|Astillas|Ortensio|ダイク|大功",
    "Ione|Vega|Terra|Auri|Pervinca|スピカ|穗星",
    "Jacob/Jakey|Jesko|Jacob|Repollo|Valerio|ジャコテン|余板",
    "Jacques|Pierre|Jacky|Gorrelmo|Zampiero|ジョッキー|赵奇",
    "Jambette|Jeanette|Gambette|Anquita|Giada|エスメラルダ|翡翠",
    "Jay|Jan|Gérard|Jota/Jairo|Jet|ツバクロ|阿燕",
    "Jeremiah|Jörg|Jérémie|Jeremías|Geremia|クワトロ|阿刻",
    "Jitters|Alex|Gilbert|Camelio|Brivido|ジーニョ|纪诺",
    "Joey|Kalle|Joseph|Pascual|Pino|リチャード|李察",
    "Judy|Misuzu|Laura|Rosezna|Misuzu|みすず|美玲",
    "Julia|Julia|Julie|Julia|Giulia|ジュリア|朱莉亚",
    "Julian|Jimmy|Lico|Azulino|Giuliano|ジュリー|朱黎",
    "June|Juna|Agnès|Hanalulú|June|メイ|阿妹",
    "Kabuki|Kabuki|Kabuki|Kabuki|Kabuki|かぶきち|戈伍纪",
    "Katt|Janine|Kat|Melina|Ofelia|ちょい|巧巧",
    "Keaton|Kai|Enzo|Lucho|Aquilio|フランク|法兰克",
    "Ken|Hannes|Ken|Pichón|Aligalli|クロベエ|乌骨鸡",
    "Ketchup|Pullunda|Ketchup|Kétchup|Ketchup|ケチャップ|番茄酱",
    "Kevin|Kevin|Jean-Bon|Porcinio|Kotekiño|イノッチ|伊比利",
    "Kid Cat|Pit|Câlin|Gatomán|Zampa|１ごう|阿一",
    "Kidd|Bocki|Moktar/Mokhtar|Cabrálex|Vittorio|やさお|文青",
    "Kiki|Kiki|Kiki|Ágata|Kiki|キャビア|余子酱",
    "Kitt|Kerstin|Poquette|Antípoda|Kitt|アップリケ|缝缝",
    "Kitty|Karen|Kitty|Kasandra|Ester|ショコラ|朱古莉",
    "Klaus|Grischa|Klaus|Gruñerto|Maciste|クマロス|熊战士",
    "Knox|Tschiwi|Wolfram|Tono|Kalin|キンカク|金阁",
    "Kody|Bernd|Bill|Orestes|Salomone|アイダホ|艾德豪",
    "Kyle|Wolfgang|Gary|Ataúlfo|Ululo|リカルド|李可",
    "Leonardo|Tim|Dolph|Leocadio|Bengalo|ヒョウタ|阿彪",
    "Leopold|Leandro|Leandro|Leopoldo|Leandro|ティーチャー|老狮",
    "Lily|Liliane|Raina|Lili|Gigliola|レイニー|雷妮",
    "Limberg|Rafael|Gruyère|Camember|Rosico|らっきょ|韭菜",
    "Lionel|Lorenz|Léopold|Lionel|Leonida|ライオネル|赖恩睿",
    "Lobo|Lupo|Lobo|Lupo|Lupen|ブンジロウ|潘奇隆",
    "Lolly|Feline|Linette|Feli|Maty|ラムネ|柠檬娜",
    "Lopez|Eckart|Jon|Agreste|Lopez|トムソン|汤姆",
    "Louie|Ludwig|Louis|Lou|Lou|マッスル|壮壮",
    "Lucha|Lukas|Condor|Plumerio|Loreto|マスカラス|摔角鸦",
    "Lucky|Viktor|Ramsès|Pupas|Felice|ラッキー|大吉",
    "Lucy|Larissa|Lucie|Aurelia|Lucy|ルーシー|露西",
    "Lyman|Pepe|Kalyptus|Chipi|Nicola|オズモンド|敖志明",
    "Mac|Wuffi|Brutus|Pit|Teo|チャンプ|金牌",
    "Maddie|Agnes|Olympe|Martina|Cristina|マロン|麻蓉",
    "Maelle|Sissi|Maëlle|Patidifú|Palmita|アンヌ|安妮",
    "Maggie|Magda|Marjorie|Margarí|Marcella|マーガレット|玛格",
    "Mallary|Marina|Mallory|Mirta|Sofia|スミモモ|苏米",
    "Maple|Mona|Léa|Dulce|Dulcinea|メープル|小枫",
    "Marcel|Ronaldo|Ismaël|Eto|Giosuè|もんじゃ|文字烧",
    "Marcie|Marlies|Selma|Brisa|Adelaide|マリア|玛莉亚",
    "Margie|Elisa|Maguy|Rita|Marianna|サリー|莎莉",
    "Marina|Marianne|Marina|Marina|Marina|タコリーナ|章立娜",
    "Marlo|Marlo|Marlou|Marlo|Goffredo|ドンチャン|胖督",
    "Marshal|Huschke|Mathéo|Munchi|Scott|ジュン|小润",
    "Marty|Marty|Marty|Marty|Marty|マーティー|玛丁",
    "Mathilda|Marga|Mathilde|Pugilda|Matilda|アザラク|亚莎",
    "Megan|Dagmar|Candy|Carmela|Dolcinia|キャンディ|糖果",
    "Melba|Kornelia|Melba|Melba|Melba|アデレード|阿得",
    "Merengue|Maria|Patty|Natura|Irina|パティ|草莓",
    "Merry|Mischka|Suzy|Susi|Katy|さっち|莎莎",
    "Midge|Anna|Michèle|Paloma|Minù|うずまき|小酒窝",
    "Mint|Marika|Amande|Menta|Mentulla|ミント|小敏",
    "Mira|Mira|Grisette|Amparo|Martina|ミラコ|蜜拉",
    "Miranda|Tanya|Maëllis|Miranda|Miranda|ミランダ|米兰达",
    "Mitzi|Miezi|Mistigri|Misi|Zampetta|マール|圆圆",
    "Moe|Tristan|Momo|Tristán|Moe|ジンペイ|仁平",
    "Molly|Monika|Molly|Deira|Molly|カモミ|亚美",
    "Monique|Monique|Monique|Monique|Marylin|ジェーン|珍珍",
    "Monty|Daniel|Lourant|Burton|Mimmo|サルモンティ|皮猴",
    "Moose|Mausbert|Joachim|Sato|Aldo|ピン|阿聘",
    "Mott|Leonhard|Aimé|Jones|Leopold|リック|李克",
    "Muffy|Marion|Charlène|Muaré|Morena|フリル|彭澎",
    "Murphy|Michael|Eddie|Orsón|Marcello|のりお|宪雄",
    "Nan|Zenobi|Nana|Pécora|Nan|スミ|墨墨",
    "Nana|Dorothea|Mireille|Nana|Nanà|チッチ|七七",
    "Naomi|Jolanda|Maiko|Regina|Melina|ハナコ|玉兰",
    "Nate|Nathan|Nathan|Nachete|Gianni|バッカス|巴克思",
    "Nibbles|Knuspi|Lola|Dentina|Rododea|ガリガリ|咬咬",
    "Norma|Nelly|Norma|Norma|Norma|いさこ|晨曦",
    "O'Hare|Nico|Civet|Ernesto|Fritz|サントス|桑托斯",
    "Octavian|Ottfried|Octave|Octavio|Ottavio|おくたろう|张瑜",
    "Olaf|Olaf|Blair|Olaf|Ettore|アントニオ|安东尼",
    "Olive|Linda|Grisa|Osalina|Olivia|ピッコロ|毕克萝",
    "Olivia|Bianca|Olivia|Olivia|Micina|オリビア|奥莉",
    "Opal|Olga|Opaline|Ópalo|Opal|オパール|露露",
    "Ozzie|Oskar|Koko|Koloa|Ozzy|ドングリ|阿栗",
    "Pancetti|Brigitte|Lydie|Talía|Cicciola|ブリトニー|布兰妮",
    "Pango|Mathilda|Mathilda|Aspidora|Carlotta|パトラ|佩希",
    "Paolo|Paolo|Paolo|Paolo|Paolino|パオロ|保罗",
    "Papi|Friedel|Bourrico|Bayo|Pierino|オカッピ|小冈",
    "Pashmina|Pamela|Chavrina|Carla|Pashmina|バーバラ|芭芭拉",
    "Pate|Daune|Terrine|Pati|Camilla|ナッキー|爱哭鬼",
    "Patty|Patricia|Margaux|Vacarena|Patty|カルピ|阿排",
    "Paula|Paula|Wendy|Lizi|Bruna|レイチェル|瑞秋",
    "Peaches|Claire|Prune|Perla|Ronzina|ドサコ|小薰",
    "Peanut|Paulina|Rachida|Belinda|Rachele|ももこ|小桃",
    "Pecan|Noisette|Pécan|Camila|Nocina|レベッカ|雷贝嘉",
    "Peck|Picko|Pec|Picuet|Gheppio|ふみたろう|文雄",
    "Peewee|Manfred|Gogo|Lotar|Kong|ダンベル|哑铃",
    "Peggy|Quiekie|Rose|Peggy|Sally|ちえり|千惠",
    "Pekoe|Sandrine|Pauline|Vera|Mina|ジャスミン|佳敏",
    "Penelope|Penelope|Missy|Adela|Penelope|チューこ|小啾",
    "Petri|Pipette|Shimi|Petri|Petronilla|リカ|理佳",
    "Phil|Ingo|Phil|Amalio|Enzo|ケイン|凯恩",
    "Phoebe|Philippa|Faustine|Avelina|Fenicia|ヒノコ|火鸟",
    "Pierce|Adrian|Napoléon|Hugo|Attilio|セバスチャン|谢博强",
    "Pietro|Pietro|Pietro|Kikolor|Giulivo|ジュペッティ|皮耶罗",
    "Pinky|Pia|Rosine|Violeta|Pinky|タンタン|丹丹",
    "Piper|Iris|Neige|Bárbara|Giuliva|レイコ|丽婷",
    "Pippy|Lotta|Nadia|Méloni|Pippi|ロッタ|罗塔",
    "Plucky|Mareile|Poulette|Herminia|Cocca|パタヤ|帕塔雅",
    "Pompom|Erika|Pompon|Flopi|Erica|のりっぺ|海苔裴",
    "Poncho|Toni|Théo|Poncho|Poncho|ポンチョ|蓬蓬",
    "Poppy|Trita|Irène|Encina|Granella|グミ|软糖",
    "Portia|Isolde|Dalma|Amanda|Porzia|ブレンダ|傅兰",
    "Prince|Prinz|Prince|Felipe|Principe|カール|青呱",
    "Puck|Puck|Hervé|Fredo|Glacido|ホッケー|哈奇",
    "Puddles|Nele|Rénata|Nenúfar|Grazia|チョキ|剪刀",
    "Pudge|Bertram|Gradub|Bollito|Tombolo|きんぞう|阿钦",
    "Punchy|Julian|Cédric|Félix|Felix|ビンタ|尔光",
    "Purrl|Franka|Perle|Wanda|Felidia|たま|小玉",
    "Queenie|Isabella|Reine|Marujita|Regina|タキュ|果果",
    "Quillson|Quentin|Narcisse|Cuálter|Verdonio|タックン|何童",
    "Quinn|Kim|Astair|Alexis|Astro|シオン|席恩",
    "Raddle|Sani|Fabien|Radiolo|Massimo|カックン|嘉俊",
    "Rasher|Ede|Salami|Curtis|Broncio|グレオ|古烈",
    "Raymond|Gunnar|Raymond|Narciso|Raimondo|ジャック|杰克",
    "Reneigh|Andrea|Jennifer|Corcelia|Requina|リアーナ|雷哈娜",
    "Renée|Ilona|Rina|Rina|Renata|おさい|柴姐",
    "Rex|Rex|Léo|Leoncio|Rex|サンデー|晴天",
    "Rhonda|Regina|Renée|Ronda|Roby|ユメコ|梦梦",
    "Ribbot|Robbi|Crabot|Ranobot|Ranabot|ガチャ|锵锵",
    "Ricky|Ronny|Rocky|Altramuz|Sberlo|カジロウ|嘉治",
    "Rilla|Rilla|Rilla|Rila|Rilla|リラ|莉拉",
    "Rio|Verona|Estrella|Río|Rita|デジャネイロ|勒内卢",
    "Rizzo|Ricky|Sourizzi|Ratolón|Rizzo|ちょろきち|悄俊",
    "Roald|Roland|Reynald|Bobi|Angelino|ペンタ|企鹅达",
    "Robin|Jule|Robie|Aria|Rossana|パーチク|喳喳",
    "Rocco|Richi|Bebel|Roco|Rocco|ゴンザレス|孔在来",
    "Rocket|Katrin|Gertrude|Gloria|Kinga|４ごう|阿四",
    "Rod|Manni|Marcel|Rodi|Riccardo|ジャン|阿将",
    "Rodeo|Toro|Flèche|Rodeo|Rodeo|ロデオ|罗迪欧",
    "Rodney|Reinhold|Chico|Chusquis|Rosikkio|ジミー|米米",
    "Rolf|Boris|Ralf|Albino|Rolf|チョモラン|朱穆朗",
    "Rooney|Robert|Mike|Cerillo|Balzak|マイク|麦克",
    "Rory|Leon|Hercule|Rogelio|Ruggero|アーサー|亚瑟",
    "Roscoe|Jolly|Rosco|Jereza|Roscoe|シュバルツ|黑马",
    "Rosie|Sophie|Rosie|Minina|Grinfia|ブーケ|彭花",
    "Roswell|Juri|Roswell|Roswell|Ulfo|ピロンコン|皮隆孔",
    "Rowan|Gisbert|Marito|Miguelón|Ernesto|ゴメス|戈麦斯",
    "Ruby|Rubina|Rubis|Rubí|Rubina|ルナ|月兔",
    "Rudy|Heinz|Rougepif|Rufino|Gomitolo|チャス|茶茶",
    "Sally|Hanne|Damia|Praliné|Rossella|ララミー|拉拉米",
    "Samson|Samson|Samson|Sansón|Sansone|ピース|和平",
    "Sandy|Senta|Ottie|Priscila|Alessia|ラン|小岚",
    "Sasha|Gerrit|Alix|Ariel|Sasha|ミッチェル|蜜雪儿",
    "Savannah|Zara|Savana|Sabana|Savannah|サバンナ|草斑娜",
    "Scoot|Helmut|Scooter|Chema|Guizzo|マモル|阿守",
    "Shari|Uta|Luna|Montse|Ninì|シェリー|雪莉",
    "Sheldon|Steffen|Roy|Matracas|Frugolo|クリス|克栗斯",
    "Shep|Thomas|Mehdi|Fleco|Frangino|ボブ|包伯",
    "Sherb|Morpheus|Capri|Morfeo|Capraldo|レム|雷姆",
    "Shino|Yoshino|Shino|Yuki|Sakura|よしの|佳芝",
    "Simon|Simon|Simon|Simón|Simon|エテキチ|远仁",
    "Skye|Sabine|Marilou|Alderia|Lupilla|リリィ|百合",
    "Sly|Steve|Chuck|Estallón|Driberto|ハイド|海德",
    "Snake|Philip|Jeannot|Rayo|Razzo|モモチ|百川",
    "Snooty|Hilde|Tarina|Rosanari|Lucrezia|こまち|贵妃",
    "Soleil|Samira|Stella|Soraya|Cettina|シャンティ|安安",
    "Sparro|Nestor|Darius|Jaime|Piumardo|ちゅんのすけ|周之翔",
    "Spike|Atze|Rhino|Cornio|Bruto|スクワット|阿蹲",
    "Spork/Crackle|Schwarte|Justin|Espork|Cicciolo|ポーク|肉肉",
    "Sprinkle|Svenja|Laurie|Rizolda|Brina|フラッペ|冰莎",
    "Sprocket|Lutz|Laflèche|Ráfaga|Frankie|ヘルツ|鹤兹",
    "Static|Rudolf|Électro|Protón|Protone|スパーク|闪电",
    "Stella|Stella|Bigoudi|Merina|Merina|アクリル|毡毡",
    "Sterling|Horst|Manfred|Arni|Beccodì|ギンカク|银阁",
    "Stinky|Stefan|Tupux|Micifuz|Puzzolo|アセクサ|男子汗",
    "Stitches|Berry|Miro|Parches|Toppetta|パッチ|玩具熊",
    "Stu|Carlos|Beubeu|Vitorino|Carlos|モーリス|毛乐时",
    "Sydney|Silke|Koaline|Sidney|Sidney|シドニー|思颖",
    "Sylvana|Maren|Mounia|Silvana|Silvana|もんぺ|孟珮",
    "Sylvia|Sylvia|Madsi|Cándida|Silvia|シルビア|希薇亚",
    "T-Bone|Marius|Steakos|Bovi|Victor|ボルシチ|罗宋",
    "Tabby|Zita|Tigri|Liana|Lisca|トラこ|小虎",
    "Tad|Paul|Rénato|Saltonio|Achille|タンボ|阿田",
    "Tammi|Bonni|Lili|Tami|Tammi|エイプリル|四月",
    "Tammy|Tatjana|Vanessa|Aída|Tamara|アネッサ|然姐",
    "Tangy|Tanja|Marine|Tricia|Arancina|ヒャクパー|纯纯",
    "Tank|Frank|Ben|Aníbal|Rinaldo|くるぶし|阿足",
    "Tasha|Natalja|Nadeige|Tania|Teresa|ナターシャ|娜塔丽",
    "Teddy|Torsten|Teddy|Teddy|Teddy|たいへいた|太平",
    "Tex|Matze|Émilien|Tomeo|Freddy|ボルト|伏特",
    "Tia|Eleonore|Fanny|Meralda|Fanny|ティーナ|茉莉",
    "Tiansheng|Tiansheng|Tiansheng|Tiansheng|Tiansheng|テンシン|天圣",
    "Tiffany|Michelle|Tiphaine|Tiffany|Stefania|バズレー|大姐头",
    "Timbra|Tippsi|Sélène|Hebra|Ambra|つかさ|阿司",
    "Tipper|Angela|Valé|Pinta|Tipper|まきば|牧牧",
    "Toby|Toby|Toby|Toby|Toby|トビー|咚比",
    "Tom|Timo|Tom|Zapirón|Isidoro|バンタム|阿邦",
    "Truffles|Luzie|Trufa|Trufas|Grufetta|トンコ|嘟嘟",
    "Tucker|Thorsten|Barry|Pirolo|Sventolo|はじめ|阿原",
    "Tutu|Mandy|Tutu|Tutú|Lola|れんにゅう|恋恋",
    "Twiggy|Twiggy|Titi|Tití|Titti|ピーチク|叽叽",
    "Tybalt|Arne|Jeff|Teobaldo|Ubaldo|ハリマオ|谷丰",
    "Ursala|Ursula|Oursula|Úrsula|Ursula|ネーヤ|妮雅",
    "Velma|Wilma|Véra|Erika|Belarda|ピティエ|班长",
    "Vesta|Dolly|Hélaine|Vesta|Lanella|メリヤス|绵绵",
    "Vic|Klaus|Toto|Artorito|Paco|ノルマン|卢尔曼",
    "Victoria|Emma|Victoria|Victoria|Vittoria|セントアロー|圣萝",
    "Violet|Konga|Gaëlle|Magenta|Konga|ウズメ|吴紫眉",
    "Vivian|Viviane|Viviane|Viviana|Viviana|ヴァネッサ|范妮沙",
    "Vladimir|Vladimir|Vladimir|Vladimir|Vladimir|ガビ|嘉弼",
    "Wade|Staksi|Miglou|Petín|Plinio|カマボコ|竹轮",
    "Walker|Fido|George|Miki|Walter|ベン|阿笨",
    "Walt|Sinan|Walt|Brinco|Zompo|カンロク|袋钢",
    "Wart Jr.|Warzi|Crakos|Saponcio|Porro|サム|山姆",
    "Weber|Volker|Bébert|Paticio|Pasquale|アチョット|卿德",
    "Wendy|Wolli|Karen|Franela|Agnola|みぞれ|雪花",
    "Whitney|Lupa|Blanche|Lupe|Bianca|ビアンカ|毕安卡",
    "Willow|Natascha|Maï|Cuqui|Belinda|マリー|梅丽诺",
    "Winnie|Walli|Anne|Soonia|Clara|マキバスター|马星星",
    "Wolfgang|Weber|Wolfgang|Wolfi|Wolfgang|ロボ|罗博",
    "Yuka|Ute|Calypso|Yuka|Yuka|ユーカリ|尤嘉莉",
    "Zell|Walter|Régis|Corvilo|Antilio|ネルソン|森森",
    "Zoe|Zoe|Cléo|Naricia|Zoe|ビーフン|米粉",
    "Zucker|Ottokar|Marvin|Paulino|Poldo|タコヤ|章丸丸",
};
const char* const ORVILLE = "Orville|Bodo|Morris|Rafa|Dodobaldo|モーリー|莫里";
const char* const WILBUR = "Wilbur|Udo|Rodrigue|Rodri|Dodoardo|ロドリー|陆德里";

//  They come with amiibo only: of the list above, and of version 3.0.
const char* const WITH_AMIIBO[] = {"Chai", "Chelsea", "Étoile", "Marty", "Rilla", "Toby"};
const char* const WITH_AMIIBO_LATER[] = {"Cece", "Viché", "Tulin", "Mineru"};

const size_t LANGUAGES = 7;
const size_t ENGLISH = 0;

size_t column(Language language){
    switch (language){
    case Language::German:              return 1;
    case Language::French:              return 2;
    case Language::Spanish:             return 3;
    case Language::Italian:             return 4;
    case Language::Japanese:            return 5;
    case Language::ChineseSimplified:   return 6;
    default:                            return ENGLISH;
    }
}

std::vector<std::string> split(const std::string& text, char by){
    std::vector<std::string> ret(1);
    for (char c : text){
        if (c == by){
            ret.emplace_back();
        }else{
            ret.back() += c;
        }
    }
    return ret;
}

struct Villager{
    //  For each language: the names, and the same as they are compared.
    std::array<std::vector<std::string>, LANGUAGES> names;
    std::array<std::vector<std::u32string>, LANGUAGES> keys;

    explicit Villager(const char* line){
        const std::vector<std::string> columns = split(line, '|');
        for (size_t c = 0; c < LANGUAGES && c < columns.size(); c++){
            names[c] = split(columns[c], '/');
            for (const std::string& name : names[c]){
                keys[c].emplace_back(OCR::normalize_utf32(name));
            }
        }
    }
    bool is(const std::u32string& key, size_t language) const{
        return std::find(keys[language].begin(), keys[language].end(), key) != keys[language].end();
    }
    //  The letters that differ, from the name of that language that is closest.
    size_t away(const std::u32string& key, size_t language) const{
        size_t ret = (size_t)0 - 1;
        for (const std::u32string& name : keys[language]){
            ret = std::min(ret, OCR::levenshtein_distance(name, key));
        }
        return ret;
    }
    size_t letters(size_t language) const{
        return keys[language].empty() ? 0 : keys[language][0].size();
    }
};

const std::vector<Villager>& villagers(){
    static const std::vector<Villager> list = []{
        std::vector<Villager> ret;
        ret.reserve(std::size(VILLAGERS));
        for (const char* line : VILLAGERS){
            ret.emplace_back(line);
        }
        return ret;
    }();
    return list;
}

//  The villagers with this name. The game's own language goes first, then
//  English, then the others: the same name is somebody else in another language.
std::vector<size_t> find_by_name(const std::u32string& key, size_t language){
    std::vector<size_t> order{language, ENGLISH};
    for (size_t c = 0; c < LANGUAGES; c++){
        order.emplace_back(c);
    }
    std::vector<size_t> ret;
    for (size_t c : order){
        for (size_t v = 0; v < villagers().size(); v++){
            if (villagers()[v].is(key, c)){
                ret.emplace_back(v);
            }
        }
        if (!ret.empty()){
            break;
        }
    }
    return ret;
}

std::string trim(const std::string& text){
    const char* const SPACE = " \t\r";
    const size_t first = text.find_first_not_of(SPACE);
    return first == std::string::npos ? "" : text.substr(first, text.find_last_not_of(SPACE) - first + 1);
}

}


size_t villager_count(){
    return villagers().size();
}
std::string villager_name(size_t villager, Language language){
    if (villager >= villagers().size()){
        return "";
    }
    const std::vector<std::string>& names = villagers()[villager].names[column(language)];
    return names.empty() ? "" : names[0];
}
bool villager_on_islands(size_t villager){
    const std::string name = villager_name(villager, Language::English);
    return std::none_of(std::begin(WITH_AMIIBO), std::end(WITH_AMIIBO), [&](const char* other){ return name == other; });
}


WantedVillagers read_wanted_villagers(const std::string& list, Language game){
    WantedVillagers ret;
    const size_t language = column(game);

    std::string lines = list;
    std::replace(lines.begin(), lines.end(), ',', '\n');
    std::replace(lines.begin(), lines.end(), ';', '\n');
    for (const std::string& line : split(lines, '\n')){
        const std::string name = trim(line);
        const std::u32string key = OCR::normalize_utf32(name);
        if (key.empty()){
            continue;
        }
        const std::string only_amiibo =
            "\"" + name + "\" comes with amiibo only and is never on a mystery island. Take this name off the list.";
        for (const char* later : WITH_AMIIBO_LATER){
            if (key == OCR::normalize_utf32(later)){
                ret.error = only_amiibo;
                return ret;
            }
        }
        const std::vector<size_t> found = find_by_name(key, language);
        if (found.empty()){
            ret.error = "There is no villager with the name \"" + name + "\". Check the spelling.";
            size_t best = std::max<size_t>(1, key.size() / 3) + 1;
            std::string close;
            for (const Villager& villager : villagers()){
                for (size_t c : {language, ENGLISH}){
                    const size_t away = villager.away(key, c);
                    if (away < best && !villager.names[c].empty()){
                        best = away;
                        close = villager.names[c][0];
                    }
                }
            }
            if (!close.empty()){
                ret.error += " Is it \"" + close + "\"?";
            }
            return ret;
        }
        if (std::none_of(found.begin(), found.end(), villager_on_islands)){
            ret.error = only_amiibo;
            return ret;
        }
        for (size_t villager : found){
            if (std::find(ret.villagers.begin(), ret.villagers.end(), villager) == ret.villagers.end()){
                ret.villagers.emplace_back(villager);
            }
        }
    }
    if (ret.villagers.empty()){
        ret.error = "Write down at least one villager you want, one name on a line.";
    }
    return ret;
}


PlateVerdict judge_plate(const std::string& text, Language game, const std::vector<size_t>& wanted){
    const size_t language = column(game);
    const std::u32string key = OCR::normalize_utf32(text);
    if (key.empty()){
        return {PlateName::UNREAD, ""};
    }
    auto wants = [&](size_t villager){
        return std::find(wanted.begin(), wanted.end(), villager) != wanted.end();
    };
    auto name_of = [&](size_t villager){
        return villagers()[villager].names[language][0];
    };

    //  The two of the airline.
    static const Villager orville(ORVILLE);
    static const Villager wilbur(WILBUR);
    if (orville.is(key, language)){
        return {PlateName::ORVILLE, orville.names[language][0]};
    }
    if (wilbur.is(key, language)){
        return {PlateName::WILBUR, wilbur.names[language][0]};
    }

    //  The name itself. Two villagers can have the same one in Japanese and
    //  Italian; then one that is wanted counts.
    size_t other = villagers().size();
    for (size_t v = 0; v < villagers().size(); v++){
        if (villagers()[v].is(key, language)){
            if (wants(v)){
                return {PlateName::WANTED, name_of(v)};
            }
            other = v;
        }
    }
    if (other < villagers().size()){
        //  One letter from a name that is wanted: it can be that one, read
        //  wrong. Not for two names of two characters: 37 Chinese names begin
        //  with the same one, and each would stop the hunt for another.
        for (size_t v : wanted){
            const Villager& villager = villagers()[v];
            if (villager.away(key, language) == 1 && std::max(key.size(), villager.letters(language)) > 2){
                return {PlateName::PERHAPS_WANTED, name_of(v)};
            }
        }
        return {PlateName::OTHER, name_of(other)};
    }

    //  Read wrong, by a letter or so.
    for (size_t v : wanted){
        const Villager& villager = villagers()[v];
        if (villager.away(key, language) <= std::max<size_t>(1, villager.letters(language) / 3)){
            return {PlateName::PERHAPS_WANTED, name_of(v)};
        }
    }
    //  Only one name may be this close, and the name must have letters enough.
    std::vector<std::pair<const Villager*, PlateName>> list{{&orville, PlateName::ORVILLE}, {&wilbur, PlateName::WILBUR}};
    for (const Villager& villager : villagers()){
        list.emplace_back(&villager, PlateName::OTHER);
    }
    size_t best = (size_t)0 - 1;
    size_t count = 0;
    PlateVerdict ret{PlateName::UNREAD, text};
    for (const auto& item : list){
        const size_t letters = item.first->letters(language);
        const size_t away = item.first->away(key, language);
        if (letters < 4 || away > std::max<size_t>(1, letters / 4) || away > best){
            continue;
        }
        count = away < best ? 1 : count + 1;
        best = away;
        ret = {item.second, item.first->names[language][0]};
    }
    return count == 1 ? ret : PlateVerdict{PlateName::UNREAD, text};
}



//
//  Tests
//

namespace{

class Test_VillagerNames : public UnitTest{
public:
    Test_VillagerNames()
        : UnitTest("AIPlaysAll::VillagerNames - the list of the user and the name plates")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += "Wrong: " + what + ". ";
            }
        };
        const std::vector<Language> languages{
            Language::English, Language::German, Language::French, Language::Spanish,
            Language::Italian, Language::Japanese, Language::ChineseSimplified,
        };

        check(villager_count() == 413, "413 villagers: " + std::to_string(villager_count()));
        size_t on_islands = 0;
        for (size_t v = 0; v < villager_count(); v++){
            on_islands += villager_on_islands(v) ? 1 : 0;
            for (Language language : languages){
                const std::string name = villager_name(v, language);
                const std::string where = name + " in " + language_data(language).name;
                check(!name.empty(), "a name for " + std::to_string(v));
                const PlateVerdict wanted = judge_plate(name, language, {v});
                check(wanted.who == PlateName::WANTED && wanted.name == name, "wanted: " + where);
                const PlateVerdict other = judge_plate(name, language, {});
                check(other.who == PlateName::OTHER, "not wanted: " + where);
            }
        }
        check(on_islands == 407, "407 of them can be on an island: " + std::to_string(on_islands));

        //  The list.
        auto list = [](const std::string& text, Language language){
            return read_wanted_villagers(text, language);
        };
        auto names = [](const WantedVillagers& wanted){
            std::string ret = wanted.error;
            for (size_t v : wanted.villagers){
                ret += villager_name(v, Language::English) + ".";
            }
            return ret;
        };
        check(names(list("Raymond\r\n  marshal \n\nKID CAT, Raymond", Language::English)) == "Raymond.Marshal.Kid Cat.",
            "a list: " + names(list("Raymond\r\n  marshal \n\nKID CAT, Raymond", Language::English)));
        check(names(list("Raymond\nJacob\nAnsgar", Language::German)) == "Raymond.Jacob.Admiral.", "German and English names");
        check(names(list("ジャック", Language::Japanese)) == "Raymond.", "a Japanese name");
        check(names(list("ジャック", Language::English)) == "Raymond.", "also for a game in English");
        check(names(list("Jakey", Language::English)) == "Jacob.", "the name of Europe");
        check(list("", Language::English).error.find("at least one") != std::string::npos, "an empty list");
        check(list("Raymnd", Language::English).error.find("\"Raymond\"?") != std::string::npos,
            "a typing error: " + list("Raymnd", Language::English).error);
        check(list("Xylophone", Language::English).error.find("no villager") != std::string::npos, "nobody");
        check(list("Etoile", Language::English).error.find("amiibo") != std::string::npos, "with amiibo only");
        check(list("Tulin", Language::English).error.find("amiibo") != std::string::npos, "of version 3.0");

        //  The plates.
        const std::vector<size_t> raymond = list("Raymond", Language::English).villagers;
        auto plate = [&](const std::string& text, Language language){
            return judge_plate(text, language, raymond).who;
        };
        check(plate("RAYMOND", Language::English) == PlateName::WANTED, "Raymond");
        check(plate("Rayrnond", Language::English) == PlateName::PERHAPS_WANTED, "Raymond, read wrong");
        check(plate("Mitzl", Language::English) == PlateName::OTHER, "Mitzi, read wrong a bit");
        check(plate("Marshall", Language::English) == PlateName::OTHER, "Marshal with a letter more");
        //  The name of somebody else, a letter from one that is wanted.
        auto close = [&](const std::string& text, const std::string& name, Language language){
            return judge_plate(text, language, list(name, language).villagers);
        };
        check(close("Beau", "Bea", Language::English) == PlateVerdict{PlateName::PERHAPS_WANTED, "Bea"}, "Beau can be Bea");
        check(close("Bea", "Beau", Language::English) == PlateVerdict{PlateName::PERHAPS_WANTED, "Beau"}, "Bea can be Beau");
        check(close("Beau", "Bea\nBeau", Language::English) == PlateVerdict{PlateName::WANTED, "Beau"}, "both are wanted");
        check(close("Bob", "Bea", Language::English).who == PlateName::OTHER, "Bob is not Bea");
        check(close("ユキ", "コユキ", Language::Japanese).who == PlateName::PERHAPS_WANTED, "in Japanese");
        check(close("阿诚", "阿保", Language::ChineseSimplified).who == PlateName::OTHER, "half of a Chinese name");
        check(plate("Hello there!", Language::English) == PlateName::UNREAD, "no name");
        check(plate("", Language::English) == PlateName::UNREAD, "nothing");
        check(plate("Orville", Language::English) == PlateName::ORVILLE, "Orville");
        check(plate("Wilbur", Language::English) == PlateName::WILBUR, "Wilbur");
        check(plate("Udo", Language::German) == PlateName::WILBUR, "Wilbur in German");
        check(plate("モーリー", Language::Japanese) == PlateName::ORVILLE, "Orville in Japanese");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_VillagerNames(UnitTestDatabase& database){
    database.add<Test_VillagerNames>();
}


}
}
