/*  AIPlaysAll Pokemon GO Vivillon Places (which part of the world gives which pattern of Vivillon)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoVivillon.h.  Pokémon GO does not say which place gives which pattern.  Players found that it follows the regions that the 3DS
 *  games had (a list of the countries and regions there: pocketmonsters.net), with borders on the map in place of the regions that a player could choose.
 *  A country that lies on a border has more than one pattern here.  A country that is not here was left out because no source says what it gives.
 *
 */

#include <algorithm>
#include <functional>
#include <numeric>
#include <QLocale>
#include <QRegularExpression>
#include "AIPlaysAll_PokemonGoVivillon.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Vivillon{


const std::vector<Pattern>& patterns(){
    static const std::vector<Pattern> PATTERNS{
        {"archipelago", "Archipelago"},
        {"continental", "Continental"},
        {"elegant",     "Elegant"},
        {"garden",      "Garden"},
        {"highplains",  "High Plains"},
        {"icysnow",     "Icy Snow"},
        {"jungle",      "Jungle"},
        {"marine",      "Marine"},
        {"meadow",      "Meadow"},
        {"modern",      "Modern"},
        {"monsoon",     "Monsoon"},
        {"ocean",       "Ocean"},
        {"polar",       "Polar"},
        {"river",       "River"},
        {"sandstorm",   "Sandstorm"},
        {"savanna",     "Savanna"},
        {"sun",         "Sun"},
        {"tundra",      "Tundra"},
    };
    return PATTERNS;
}

std::optional<size_t> pattern_index(const QString& key){
    const std::vector<Pattern>& all = patterns();
    for (size_t i = 0; i < all.size(); i++){
        if (key == QLatin1String(all[i].key)){
            return i;
        }
    }
    return std::nullopt;
}

Set bit(size_t pattern){
    return (Set)1 << pattern;
}

QString names(Set set){
    QStringList list;
    for (size_t i = 0; i < patterns().size(); i++){
        if ((set & bit(i)) != 0){
            list << QString::fromLatin1(patterns()[i].name);
        }
    }
    return list.join(", ");
}


namespace{

//  `code`: ISO 3166 (the flags, and Qt's own names of the country).  `names`: the English name first, then other ones that Qt does not have (the languages
//  of AIPlaysAll).  `usual`: what most of it gives, the likeliest first.  `parts`: "pattern:name|name;pattern:name", the parts that give another one.
struct Country{
    const char* code;
    const char* names;
    const char* usual;
    const char* parts;
};

const Country COUNTRIES[] = {
    //  ---- Europe
    {"AL", "Albania|Albanië|Albanien|Albanie", "marine", ""},
    {"AD", "Andorra|Andorre", "meadow", ""},
    {"AT", "Austria|Oostenrijk|Autriche", "marine", "meadow:Vorarlberg"},
    {"BY", "Belarus|Wit-Rusland|Weißrussland|Biélorussie|Bielorrusia", "continental", ""},
    {"BE", "Belgium|Bélgica", "continental", ""},
    {"BA", "Bosnia and Herzegovina|Bosnia|Bosnië|Bosnien|Bosnie", "marine", ""},
    {"BG", "Bulgaria|Bulgarije|Bulgarien|Bulgarie", "marine", ""},
    {"HR", "Croatia|Kroatië|Kroatien|Croatie|Croacia", "marine", ""},
    {"CZ", "Czechia|Czech Republic|Tsjechië|Tschechien|Tchéquie|République tchèque|Chequia|Česká republika", "continental",
        "marine:Jihočeský|Vysočina|Plzeňský|Plzeň|Jihomoravský|Zlínský|South Bohemian|South Moravian"},
    {"DK", "Denmark|Denemarken|Dänemark|Danemark|Dinamarca", "continental", ""},
    {"FO", "Faroe Islands|Faeröer|Färöer|Îles Féroé|Islas Feroe", "tundra", ""},
    {"GL", "Greenland|Groenland|Grönland|Groenlandia", "icysnow", ""},
    {"EE", "Estonia|Estland|Estonie", "continental", ""},
    {"FI", "Finland|Finnland|Finlande|Finlandia", "icysnow", "polar:Åland|Uusimaa|Varsinais-Suomi"},
    {"FR", "France|Frankrijk|Frankreich|Francia", "meadow",
        "continental:Nord-Pas-de-Calais|Hauts-de-France;"
        "marine:Aquitaine|Nouvelle-Aquitaine|Basse-Normandie|Bretagne|Brittany|Pays de la Loire"},
    {"DE", "Germany|Duitsland|Allemagne|Alemania", "continental",
        "marine:Bayern|Bavaria;meadow:Baden-Württemberg|Saarland|Rheinland-Pfalz|Rhineland-Palatinate"},
    {"GI", "Gibraltar", "marine", ""},
    {"GR", "Greece|Griekenland|Griechenland|Grèce|Grecia", "marine", ""},
    {"HU", "Hungary|Hongarije|Ungarn|Hongrie|Hungría", "marine", ""},
    {"IS", "Iceland|IJsland|Island|Islande|Islandia", "tundra", ""},
    {"IE", "Ireland|Ierland|Irland|Irlande|Irlanda", "garden", ""},
    {"IM", "Isle of Man", "garden", ""},
    {"IT", "Italy|Italië|Italien|Italie", "marine", "meadow:Lombardia|Lombardy|Liguria|Piemonte|Piedmont|Valle d'Aosta|Aosta Valley"},
    {"XK", "Kosovo", "marine", ""},
    {"LV", "Latvia|Letland|Lettland|Lettonie|Letonia", "continental", ""},
    {"LI", "Liechtenstein", "meadow", ""},
    {"LT", "Lithuania|Litouwen|Litauen|Lituanie|Lituania", "continental", ""},
    {"LU", "Luxembourg|Luxemburg|Luxemburgo", "continental,meadow", ""},
    {"MT", "Malta|Malte", "marine", ""},
    {"MD", "Moldova|Moldavië|Moldawien|Moldavie|Moldavia", "continental,highplains,marine", ""},
    {"MC", "Monaco|Mónaco", "meadow", ""},
    {"ME", "Montenegro|Monténégro", "marine", ""},
    {"NL", "Netherlands|The Netherlands|Holland|Niederlande|Pays-Bas|Países Bajos", "continental", ""},
    {"MK", "North Macedonia|Macedonia|Noord-Macedonië|Nordmazedonien|Macédoine du Nord|Macedonia del Norte", "marine", ""},
    {"NO", "Norway|Noorwegen|Norwegen|Norvège|Noruega", "polar",
        "continental:Oslo|Akershus|Østfold|Vestfold|Buskerud|Telemark|Agder|Rogaland|Viken;"
        "icysnow:Finnmark|Svalbard;tundra:Hordaland|Møre og Romsdal|Sogn og Fjordane|Vestland"},
    {"PL", "Poland|Polen|Pologne|Polonia", "continental", ""},
    {"PT", "Portugal", "marine", "ocean:Azores|Açores|Azoren|Ponta Delgada;marine,ocean,river:Madeira"},
    {"RO", "Romania|Roemenië|Rumänien|Roumanie|Rumania", "marine", ""},
    {"RU", "Russia|Rusland|Russland|Russie|Rusia|Russian Federation", "polar",
        "continental:Moscow|Moskva|Moscow Oblast|Saint Petersburg|St Petersburg|Leningrad|Leningrad Oblast|Kaliningrad|Kaliningrad Oblast|Pskov Oblast|"
        "Smolensk Oblast|Bryansk Oblast|Tver Oblast|Novgorod Oblast;"
        "highplains:Astrakhan Oblast|Volgograd Oblast|Stavropol Krai|Dagestan|Chechnya|Rostov Oblast;"
        "icysnow:Arkhangelsk Oblast|Republic of Karelia|Karelia|Komi|Murmansk Oblast|Murmansk|Yamalo-Nenets|Sakha|Yakutia|Chukotka;"
        "marine:Krasnodar Krai|Krasnodar"},
    {"SM", "San Marino|Saint-Marin", "marine", ""},
    {"RS", "Serbia|Servië|Serbien|Serbie", "marine", ""},
    {"SK", "Slovakia|Slowakije|Slowakei|Slovaquie|Eslovaquia", "marine", ""},
    {"SI", "Slovenia|Slovenië|Slowenien|Slovénie|Eslovenia", "marine", ""},
    {"ES", "Spain|Spanje|Spanien|Espagne", "marine",
        "meadow:Cataluña|Catalunya|Catalonia|Barcelona;river:Canarias|Canary Islands|Islas Canarias|Las Palmas|Santa Cruz de Tenerife|Tenerife"},
    {"SE", "Sweden|Zweden|Schweden|Suède|Suecia", "continental",
        "icysnow:Norrbotten|Norrbottens län|Norrbotten County|Västerbotten|Västerbottens län|Västerbotten County;"
        "polar:Gävleborg|Gävleborgs län|Gävleborg County|Jämtland|Jämtlands län|Jämtland County|Västernorrland|Västernorrlands län|Västernorrland County"},
    {"CH", "Switzerland|Zwitserland|Suiza", "meadow", ""},
    {"UA", "Ukraine|Oekraïne|Ucrania", "continental,highplains", ""},
    {"GB", "United Kingdom|Great Britain|England|Scotland|Wales|Northern Ireland|Verenigd Koninkrijk|Engeland|Schotland|Vereinigtes Königreich|Royaume-Uni|"
        "Angleterre|Reino Unido|Inglaterra", "garden", ""},
    {"GG", "Guernsey", "marine", ""},
    {"JE", "Jersey", "marine", ""},
    {"VA", "Vatican City|Vaticaanstad|Vatikanstadt|Vatican", "marine", ""},

    //  ---- North and Central America, the Caribbean
    {"US", "United States|United States of America|USA|Verenigde Staten|Vereinigte Staaten|États-Unis|Estados Unidos", "modern",
        "highplains:Arizona|AZ|California|CA|Colorado|CO|Idaho|ID|Montana|MT|Nevada|NV|New Mexico|NM|Oregon|OR|Utah|UT|Washington|WA;"
        "ocean:Hawaii|Hawaiʻi|HI|Honolulu;"
        "polar:Alaska|AK|Connecticut|CT|Maine|ME|Massachusetts|MA|Michigan|MI|New Hampshire|NH|New Jersey|NJ|New York|NY|Pennsylvania|PA|Rhode Island|RI|"
        "Vermont|VT|Wisconsin|WI;"
        "modern:Georgia|GA|Washington DC|District of Columbia;modern,archipelago:Florida|FL;archipelago:Puerto Rico"},
    {"CA", "Canada|Kanada|Canadá", "polar",
        "highplains:British Columbia|BC;icysnow:Northwest Territories|Nunavut|Yukon;modern,polar:Manitoba|MB"},
    {"MX", "Mexico|México|Mexiko|Mexique|Méjico", "sun",
        "archipelago:Yucatán;"
        "highplains:Aguascalientes|Baja California|Baja California Sur|Chihuahua|Coahuila|Durango|Guanajuato|Hidalgo|Jalisco|Nayarit|Nuevo León|Querétaro|"
        "San Luis Potosí|Sinaloa|Sonora|Tamaulipas|Zacatecas"},
    {"BM", "Bermuda", "modern", ""},
    {"BZ", "Belize|Belice", "sun", ""},
    {"KY", "Cayman Islands|Kaaimaneilanden|Kaimaninseln|Îles Caïmans|Islas Caimán", "sun,archipelago", ""},
    {"CR", "Costa Rica", "jungle", ""},
    {"SV", "El Salvador|Salvador", "sun", ""},
    {"GT", "Guatemala", "sun", ""},
    {"HN", "Honduras", "sun", ""},
    {"NI", "Nicaragua", "sun", ""},
    {"PA", "Panama|Panamá", "jungle", ""},
    {"PR", "Puerto Rico", "archipelago", ""},
    {"AI", "Anguilla", "archipelago", ""},
    {"AG", "Antigua and Barbuda|Antigua", "archipelago", ""},
    {"AW", "Aruba", "archipelago", ""},
    {"BS", "Bahamas|The Bahamas|Bahama's", "archipelago", ""},
    {"BB", "Barbados|Barbade", "archipelago,ocean", ""},
    {"VG", "British Virgin Islands", "archipelago", ""},
    {"CU", "Cuba|Kuba", "archipelago", ""},
    {"CW", "Curaçao", "archipelago", ""},
    {"BQ", "Bonaire|Caribbean Netherlands|Sint Eustatius", "archipelago", ""},
    {"SX", "Sint Maarten|Saint Martin", "archipelago", ""},
    {"DM", "Dominica", "archipelago", ""},
    {"DO", "Dominican Republic|Dominicaanse Republiek|Dominikanische Republik|République dominicaine", "archipelago", ""},
    {"GD", "Grenada|Granada", "archipelago,ocean", ""},
    {"GP", "Guadeloupe", "archipelago", ""},
    {"HT", "Haiti|Haïti", "archipelago", ""},
    {"JM", "Jamaica|Jamaika|Jamaïque", "archipelago", ""},
    {"MQ", "Martinique", "archipelago", ""},
    {"MS", "Montserrat", "archipelago", ""},
    {"KN", "Saint Kitts and Nevis|St Kitts and Nevis|St Kitts", "archipelago", ""},
    {"LC", "Saint Lucia|St Lucia", "archipelago", ""},
    {"VC", "Saint Vincent and the Grenadines|St Vincent and the Grenadines|St Vincent", "archipelago", ""},
    {"TT", "Trinidad and Tobago|Trinidad & Tobago|Trinidad en Tobago|Trinidad und Tobago|Trinité-et-Tobago|Trinidad y Tobago|Trinidad", "archipelago,ocean", ""},
    {"TC", "Turks and Caicos Islands|Turks and Caicos", "archipelago", ""},
    {"VI", "US Virgin Islands|U S Virgin Islands|United States Virgin Islands", "archipelago", ""},

    //  ---- South America
    {"AR", "Argentina|Argentinië|Argentinien|Argentine", "savanna",
        "continental:Chubut|La Pampa|Neuquén|Mendoza|Río Negro|San Juan|San Luis;polar:Santa Cruz|Tierra del Fuego"},
    {"BO", "Bolivia|Bolivien|Bolivie", "savanna", ""},
    {"BR", "Brazil|Brazilië|Brasilien|Brésil|Brasil", "savanna", "jungle:Acre|Amazonas|Rondônia|Roraima"},
    {"CL", "Chile|Chili", "marine", "polar:Magallanes"},
    {"CO", "Colombia|Kolumbien|Colombie", "jungle", "archipelago:Atlántico|La Guajira|Magdalena"},
    {"EC", "Ecuador|Équateur", "jungle", "ocean:Galápagos|Galapagos"},
    {"GF", "French Guiana|Frans-Guyana|Französisch-Guayana|Guyane|Guayana Francesa", "jungle", ""},
    {"GY", "Guyana", "jungle", ""},
    {"PY", "Paraguay", "savanna", ""},
    {"PE", "Peru|Perú|Pérou", "savanna",
        "jungle:Amazonas|Cajamarca|Huánuco|La Libertad|Lambayeque|Loreto|Piura|San Martín|Tumbes|Ucayali"},
    {"SR", "Suriname|Surinam", "jungle", ""},
    {"UY", "Uruguay", "savanna", ""},
    {"VE", "Venezuela", "jungle,ocean", "archipelago,ocean:Nueva Esparta|Sucre|Vargas|La Guaira|Falcón|Carabobo|Aragua|Miranda|Anzoátegui|Zulia"},

    //  ---- Africa
    {"BW", "Botswana", "river", ""},
    {"CV", "Cape Verde|Cabo Verde|Kaapverdië|Kap Verde|Cap-Vert", "ocean", ""},
    {"TD", "Chad|Tsjaad|Tschad|Tchad", "river", ""},
    {"DJ", "Djibouti", "sandstorm", ""},
    {"EG", "Egypt|Egypte|Ägypten|Égypte|Egipto", "river", ""},
    {"ER", "Eritrea", "sandstorm", ""},
    {"SZ", "Eswatini|Swaziland", "sun", ""},
    {"LS", "Lesotho", "archipelago,river,sun", ""},
    {"MG", "Madagascar|Madagaskar", "sun,ocean", ""},
    {"ML", "Mali", "river", ""},
    {"MR", "Mauritania|Mauritanië|Mauretanien|Mauritanie", "river", ""},
    {"MU", "Mauritius|Maurice|Mauricio", "ocean", ""},
    {"MZ", "Mozambique|Mosambik", "sun", ""},
    {"NA", "Namibia|Namibië|Namibie", "river", ""},
    {"NE", "Niger", "river", ""},
    {"RE", "Réunion|Reunion|La Réunion", "ocean", ""},
    {"SC", "Seychelles|Seychellen", "ocean", ""},
    {"SO", "Somalia|Somalië|Somalie", "sandstorm", ""},
    {"ZA", "South Africa|Zuid-Afrika|Südafrika|Afrique du Sud|Sudáfrica", "river",
        "archipelago:Eastern Cape|Western Cape|Cape Town;sun:Mpumalanga|KwaZulu-Natal"},
    {"SD", "Sudan|Soedan|Soudan|Sudán", "sandstorm", ""},
    {"ZM", "Zambia|Sambia|Zambie", "sun", ""},
    {"ZW", "Zimbabwe|Simbabwe", "sun", ""},

    //  ---- Asia
    {"AM", "Armenia|Armenië|Armenien|Arménie", "highplains", ""},
    {"AZ", "Azerbaijan|Azerbeidzjan|Aserbaidschan|Azerbaïdjan|Azerbaiyán", "highplains", ""},
    {"BH", "Bahrain|Baréin", "sandstorm", ""},
    {"BD", "Bangladesh|Bangladesch", "monsoon", ""},
    {"BN", "Brunei", "jungle", ""},
    {"KH", "Cambodia|Cambodja|Kambodscha|Cambodge|Camboya", "monsoon", ""},
    {"CN", "China|Chine", "continental",
        "highplains:Inner Mongolia|Nei Menggu|Xinjiang;monsoon:Guangxi|Guizhou|Tibet|Yunnan;polar:Heilongjiang|Jilin|Liaoning"},
    {"CY", "Cyprus|Zypern|Chypre|Chipre", "sandstorm", ""},
    {"GE", "Georgia|Georgië|Georgien|Géorgie", "highplains", ""},
    {"HK", "Hong Kong", "monsoon,highplains", ""},
    {"IN", "India|Indien|Inde", "monsoon",
        "continental:Chandigarh|Haryana|Himachal Pradesh|Punjab|Uttarakhand;jungle:Kerala"},
    {"ID", "Indonesia|Indonesië|Indonesien|Indonésie", "jungle", ""},
    {"IQ", "Iraq|Irak", "sandstorm", ""},
    {"IR", "Iran", "sandstorm", ""},
    {"IL", "Israel|Israël", "sandstorm", ""},
    {"JP", "Japan|Japon|Japón", "elegant", "continental:Nagasaki;monsoon:Okinawa;tundra:Aomori|Hokkaido|Hokkaidō"},
    {"JO", "Jordan|Jordanië|Jordanien|Jordanie|Jordania", "sandstorm", ""},
    {"KZ", "Kazakhstan|Kazachstan|Kasachstan|Kazajistán", "highplains,continental", ""},
    {"KW", "Kuwait|Koeweit|Koweït", "sandstorm", ""},
    {"KG", "Kyrgyzstan|Kirgizië|Kirgisistan|Kirghizistan|Kirguistán", "highplains,continental", ""},
    {"LA", "Laos", "monsoon", ""},
    {"LB", "Lebanon|Libanon|Liban|Líbano", "sandstorm", ""},
    {"MO", "Macau|Macao", "monsoon", ""},
    {"MY", "Malaysia|Maleisië|Malaisie|Malasia", "jungle", ""},
    {"MM", "Myanmar|Birma|Burma|Birmanie|Birmania", "monsoon", ""},
    {"NP", "Nepal|Népal", "monsoon", ""},
    {"OM", "Oman|Omán", "sandstorm", ""},
    {"PH", "Philippines|Filipijnen|Philippinen|Filipinas", "monsoon,jungle", ""},
    {"QA", "Qatar|Katar|Catar", "sandstorm", ""},
    {"SA", "Saudi Arabia|Saoedi-Arabië|Saudi-Arabien|Arabie saoudite|Arabia Saudita|Arabia Saudí", "sandstorm", ""},
    {"SG", "Singapore|Singapur|Singapour", "jungle", ""},
    {"KR", "South Korea|Korea|Zuid-Korea|Südkorea|Corée du Sud|Corea del Sur|Republic of Korea", "continental", ""},
    {"LK", "Sri Lanka", "monsoon,jungle", ""},
    {"SY", "Syria|Syrië|Syrien|Syrie|Siria", "sandstorm", ""},
    {"TW", "Taiwan|Taïwan", "monsoon", "continental:Kinmen|Lienchiang|Penghu"},
    {"TH", "Thailand|Thaïlande|Tailandia", "monsoon", ""},
    {"TR", "Turkey|Türkiye|Turkije|Türkei|Turquie|Turquía", "marine,sandstorm", "highplains:Artvin|Ardahan|Kars|Rize"},
    {"AE", "United Arab Emirates|UAE|Verenigde Arabische Emiraten|Vereinigte Arabische Emirate|Émirats arabes unis|Emiratos Árabes Unidos|Dubai|Abu Dhabi",
        "sandstorm", ""},
    {"UZ", "Uzbekistan|Oezbekistan|Usbekistan|Ouzbékistan|Uzbekistán", "highplains,continental", ""},
    {"VN", "Vietnam|Viet Nam|Việt Nam", "monsoon", ""},
    {"YE", "Yemen|Jemen|Yémen", "sandstorm", ""},

    //  ---- Oceania
    {"AU", "Australia|Australië|Australien|Australie", "river",
        "river:New South Wales|NSW;garden:Tasmania|TAS;sun:Northern Territory|NT;river,sun,savanna:Queensland|QLD"},
    {"FJ", "Fiji|Fidschi|Fidji|Fiyi", "ocean", ""},
    {"PF", "French Polynesia|Frans-Polynesië|Französisch-Polynesien|Polynésie française|Polinesia Francesa|Tahiti", "ocean", ""},
    {"GU", "Guam", "ocean", ""},
    {"KI", "Kiribati", "ocean", ""},
    {"MH", "Marshall Islands|Marshalleilanden|Marshallinseln|Îles Marshall|Islas Marshall", "ocean", ""},
    {"FM", "Micronesia|Mikronesien|Micronésie", "ocean", ""},
    {"NR", "Nauru", "ocean", ""},
    {"NC", "New Caledonia|Nieuw-Caledonië|Neukaledonien|Nouvelle-Calédonie|Nueva Caledonia", "ocean", ""},
    {"NZ", "New Zealand|Nieuw-Zeeland|Neuseeland|Nouvelle-Zélande|Nueva Zelanda", "garden", ""},
    {"MP", "Northern Mariana Islands|Saipan", "ocean", ""},
    {"PW", "Palau", "ocean", ""},
    {"WS", "Samoa", "ocean", ""},
    {"SB", "Solomon Islands|Salomonseilanden|Salomonen|Îles Salomon|Islas Salomón", "ocean", ""},
    {"TO", "Tonga", "ocean", ""},
    {"TV", "Tuvalu", "ocean", ""},
    {"VU", "Vanuatu", "ocean", ""},
};

//  Capitals without accents, with one space in place of everything that is no letter or digit.
QString plain(const QString& text){
    static const std::vector<std::pair<QString, QString>> LETTERS{
        {QString::fromUtf8("Ł"), "L"}, {QString::fromUtf8("Ø"), "O"}, {QString::fromUtf8("Æ"), "AE"}, {QString::fromUtf8("Œ"), "OE"},
        {QString::fromUtf8("Đ"), "D"}, {QString::fromUtf8("Ð"), "D"}, {QString::fromUtf8("Þ"), "TH"},
    };
    QString upper = text.toUpper();
    for (const std::pair<QString, QString>& one : LETTERS){
        upper.replace(one.first, one.second);
    }
    QString out;
    for (const QChar c : upper.normalized(QString::NormalizationForm_KD)){
        if (c.isMark()){
            continue;
        }
        //  (Hawaiʻi, Valle d'Aosta, Bahama's: no space there)
        if (c == QChar('\'') || c.unicode() == 0x2019 || c.unicode() == 0x02BB){
            continue;
        }
        if (c.isLetterOrNumber()){
            out += c;
        }else if (!out.isEmpty() && !out.endsWith(' ')){
            out += ' ';
        }
    }
    return out.trimmed();
}

Set set_of(const QString& keys){
    Set set = 0;
    for (const QString& key : keys.split(',', Qt::SkipEmptyParts)){
        const std::optional<size_t> index = pattern_index(key.trimmed());
        set |= index.has_value() ? bit(*index) : (Set)0;
    }
    return set;
}

//  A name that is looked for: of a country, or of a part of it.
struct Name{
    QString text;                           //  plain()
    size_t country = 0;
    bool part = false;
    Set set = 0;                            //  what that part gives
    QString written;                        //  as it is in the table
};
struct Known{
    QString name;                           //  the English name
    Set usual = 0;
    Set all = 0;
};
struct Atlas{
    std::vector<Known> countries;
    //  Every name, the longest first.  One name can be of two: Georgia is a country and a part of the United States.  And a name can be of none: a country
    //  that is not in the list above (Nigeria is no Niger, and South Sudan no Sudan).
    std::vector<std::pair<QString, std::vector<Name>>> by_text;
    std::map<QString, size_t> codes;
};

const Atlas& atlas(){
    static const Atlas ATLAS = []{
        Atlas out;
        std::map<QString, std::vector<Name>> all;
        for (const Country& c : COUNTRIES){
            const size_t index = out.countries.size();
            const QStringList written = QString::fromUtf8(c.names).split('|');
            Known known;
            known.name = written.first();
            known.usual = set_of(QString::fromLatin1(c.usual));
            known.all = known.usual;
            std::map<QString, bool> own;
            const auto add = [&](const QString& name){
                const QString text = plain(name);
                //  (a native name of one or two letters is no use, but in Chinese and Japanese it is the whole name)
                if (!text.isEmpty() && (text.size() > 2 || text.at(0).unicode() >= 0x2E80) && own.emplace(text, true).second){
                    all[text].push_back(Name{text, index, false, 0, name});
                }
            };
            for (const QString& name : written){
                add(name);
            }
            //  Qt knows how each country is called by the people who live there.
            const QLocale::Territory territory = QLocale::codeToTerritory(QString::fromLatin1(c.code));
            if (territory != QLocale::AnyTerritory){
                add(QLocale::territoryToString(territory));
                for (const QLocale& locale : QLocale::matchingLocales(QLocale::AnyLanguage, QLocale::AnyScript, territory)){
                    add(locale.nativeTerritoryName());
                }
            }
            for (const QString& part : QString::fromUtf8(c.parts).split(';', Qt::SkipEmptyParts)){
                const Set set = set_of(part.section(':', 0, 0));
                known.all |= set;
                for (const QString& name : part.section(':', 1).split('|', Qt::SkipEmptyParts)){
                    all[plain(name)].push_back(Name{plain(name), index, true, set, name});
                }
            }
            out.codes[QString::fromLatin1(c.code)] = index;
            out.countries.push_back(known);
        }
        for (int k = 1; k <= (int)QLocale::LastTerritory; k++){
            const QLocale::Territory territory = (QLocale::Territory)k;
            const QString code = QLocale::territoryToCode(territory);
            if (code.size() != 2 || out.codes.count(code) != 0){
                continue;
            }
            QStringList names{QLocale::territoryToString(territory)};
            for (const QLocale& locale : QLocale::matchingLocales(QLocale::AnyLanguage, QLocale::AnyScript, territory)){
                names << locale.nativeTerritoryName();
            }
            for (const QString& name : names){
                const QString text = plain(name);
                if (text.size() > 3 || (!text.isEmpty() && text.at(0).unicode() >= 0x2E80)){
                    all.try_emplace(text);
                }
            }
        }
        out.by_text.assign(all.begin(), all.end());
        std::stable_sort(out.by_text.begin(), out.by_text.end(), [](const auto& a, const auto& b){ return a.first.size() > b.first.size(); });
        return out;
    }();
    return ATLAS;
}

struct Hit{
    qsizetype at = 0;
    const Name* name = nullptr;
    qsizetype length = 0;
};

//  Where the names stand in a plain() text.  The longest go first, and what is taken is gone: 'New Jersey' is no Jersey.
std::vector<Hit> hits_in(QString text, bool card){
    std::vector<Hit> hits;
    for (const auto& [wanted, same] : atlas().by_text){
        const bool words = wanted.at(0).unicode() < 0x2E80;         //  (Chinese and Japanese have no spaces)
        if (!card && words && wanted.size() <= 2){                  //  (too short for a text that a person wrote: 'or', 'me')
            continue;
        }
        qsizetype from = 0;
        while (true){
            const qsizetype at = text.indexOf(wanted, from);
            if (at < 0){
                break;
            }
            const qsizetype after = at + wanted.size();
            from = at + 1;
            if (words && ((at > 0 && text.at(at - 1) != ' ') || (after < text.size() && text.at(after) != ' '))){
                continue;
            }
            for (const Name& name : same){
                hits.push_back(Hit{at, &name, wanted.size()});
            }
            text.replace(at, wanted.size(), QString(wanted.size(), QChar('#')));
            from = after;
        }
    }
    return hits;
}

Place place_of(const std::vector<Hit>& hits, bool last){
    struct Speaks{
        int score = 0;
        qsizetype at = 0;
        const Name* part = nullptr;
        qsizetype part_at = 0;
    };
    std::map<size_t, Speaks> countries;
    for (const Hit& hit : hits){
        const auto [it, fresh] = countries.try_emplace(hit.name->country);
        Speaks& one = it->second;
        one.score |= hit.name->part ? 1 : 2;
        if (fresh || (last ? hit.at > one.at : hit.at < one.at)){
            one.at = hit.at;
        }
        //  (the last part of the country that is named: 'Santa Cruz, Honolulu, Hawaii'; the first in a text about more than one)
        if (hit.name->part && (one.part == nullptr || (last ? hit.at > one.part_at : hit.at < one.part_at))){
            one.part = hit.name;
            one.part_at = hit.at;
        }
    }
    //  On a card the country itself has to be there: a town can have the name of a part of another country.
    std::optional<size_t> best;
    for (const auto& [country, one] : countries){
        if (last && (one.score & 2) == 0){
            continue;
        }
        if (!best.has_value()){
            best = country;
            continue;
        }
        const Speaks& top = countries[*best];
        const bool better = last ? one.at > top.at : one.score != top.score ? one.score > top.score : one.at < top.at;
        const bool same_spot = one.at == top.at;
        if (same_spot ? one.score > top.score : better){
            best = country;
        }
    }
    Place place;
    if (!best.has_value()){
        return place;
    }
    const Known& known = atlas().countries[*best];
    const Name* part = countries[*best].part;
    place.country = known.name;
    place.usual = part != nullptr ? part->set : known.usual;
    place.region = part != nullptr ? part->written : QString();
    place.all = known.all;
    return place;
}

//  The country of a flag: two of the letters that stand for a flag together (NL is the flag of the Netherlands).
void flags_in(const QString& text, std::vector<Hit>& hits, std::vector<Name>& made){
    const QList<uint> points = text.toUcs4();
    const auto letter = [](uint point){ return point >= 0x1F1E6 && point <= 0x1F1FF; };
    made.reserve((size_t)points.size() / 2 + 1);        //  (the hits point into it)
    for (qsizetype i = 0; i + 1 < points.size(); i++){
        if (letter(points[i]) && letter(points[i + 1])){
            const QString code = QString(QChar((ushort)('A' + points[i] - 0x1F1E6))) + QChar((ushort)('A' + points[i + 1] - 0x1F1E6));
            const auto it = atlas().codes.find(code);
            if (it != atlas().codes.end()){
                made.push_back(Name{code, it->second, false, 0, code});
                hits.push_back(Hit{0, &made.back(), 0});
            }
            i++;
        }
    }
}

}

namespace{
//  'Island' is Iceland in its own language and in German, and it is a word of the names of many other places.
void no_island(const QString& text, std::vector<Hit>& hits){
    static const QRegularExpression ICELAND("(^|[^\\p{L}\\s]|\\b(aus|in|from|nach|auf))\\s*[I\\x{00CD}\\x{00ED}]sland\\b",
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    if (!ICELAND.match(text).hasMatch()){
        std::erase_if(hits, [](const Hit& hit){ return hit.name->text == "ISLAND"; });
    }
}
}

Place place_in_text(const QString& text){
    //  (US, UK and NZ are only taken in capitals: 'add us')
    static const std::vector<std::pair<QRegularExpression, QString>> SHORT{
        {QRegularExpression("\\bU\\.?S\\.?(?![A-Za-z.])"), "United States"},
        {QRegularExpression("\\bU\\.?K\\.?(?![A-Za-z.])"), "United Kingdom"},
        {QRegularExpression("\\bNZ\\b"), "New Zealand"},
    };
    QString full = text;
    for (const std::pair<QRegularExpression, QString>& one : SHORT){
        full.replace(one.first, one.second);
    }
    std::vector<Hit> hits;
    std::vector<Name> made;
    flags_in(text, hits, made);
    std::vector<Hit> named = hits_in(plain(full), false);
    no_island(text, named);
    hits.insert(hits.end(), named.begin(), named.end());
    return place_of(hits, false);
}

Place place_on_card(const QString& text){
    const QString said = plain(text);
    std::vector<Hit> hits = hits_in(said, true);
    no_island(text, hits);
    Place place = place_of(hits, true);
    if (said.isEmpty() || std::any_of(hits.begin(), hits.end(), [&](const Hit& hit){
        return !hit.name->part && hit.at + hit.length == said.size();
    })){
        return place;                                       //  the country is there, at the end
    }
    //  Misread a little: the words at the end that are the most like the name of a country.  (Also when another country is named before it:
    //  a town, or a part of a country, can have the name of one.)
    const QStringList words = said.split(' ');
    double best = 0.83;
    const Name* found = nullptr;
    for (const auto& [wanted, same] : atlas().by_text){
        const qsizetype n = wanted.count(' ') + 1;
        if (same.empty() && (said == wanted || said.endsWith(' ' + wanted))){
            return Place();                                 //  a country that is not in the list
        }
        const auto country = std::find_if(same.begin(), same.end(), [](const Name& name){ return !name.part; });
        if (country == same.end() || wanted.size() < 5 || wanted.startsWith("ISLAND") || n > words.size()){
            continue;
        }
        const QString end = words.mid(words.size() - n).join(' ');
        double like = Nav::similarity(end, wanted);
        if (end.size() == wanted.size() && std::inner_product(end.begin(), end.end(), wanted.begin(), 0, std::plus<int>(), std::not_equal_to<QChar>()) == 1){
            like = std::max(like, 0.9);                     //  (one letter of a short name: ITALV)
        }
        if (like > best){
            best = like;
            found = &*country;
        }
    }
    if (found != nullptr){
        hits.push_back(Hit{said.size(), found, 0});
        place = place_of(hits, true);
    }
    return place;
}

Set patterns_in_text(const QString& text){
    const QString said = " " + plain(text) + " ";
    Set set = 0;
    for (size_t i = 0; i < patterns().size(); i++){
        if (said.contains(" " + plain(QString::fromLatin1(patterns()[i].name)) + " ")){
            set |= bit(i);
        }
    }
    return set;
}

Fit fit(const Place& place, size_t pattern){
    const Set wanted = bit(pattern);
    if (place.usual == 0){
        return Fit::UNKNOWN;
    }
    if (place.usual == wanted){
        return Fit::YES;
    }
    if ((place.usual & wanted) != 0){
        return Fit::MAYBE;
    }
    return place.region.isEmpty() && (place.all & wanted) != 0 ? Fit::PART : Fit::NO;
}


}
}
}
}
