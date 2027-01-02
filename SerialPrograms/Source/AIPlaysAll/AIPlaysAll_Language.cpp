/*  AIPlaysAll Language
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Compiler.h"
#include <algorithm>
#include <atomic>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <vector>
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLibraryInfo>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMetaObject>
#include <QMutex>
#include <QPointer>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QReadWriteLock>
#include <QRegularExpression>
#include <QSet>
#include <QTabBar>
#include <QTableWidget>
#include <QTextEdit>
#include <QTimer>
#include <QTranslator>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>
#include "Common/Cpp/ColoredText.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "Common/Cpp/Logging/LastLogTracker.h"
#include "Common/Cpp/Logging/MultiOutputLogger.h"
#include "Common/Cpp/Options/ConfigOption.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/PersistentSettings.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_BoardReady.h"
#include "AIPlaysAll_Brownout.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_ConsoleGuide.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_NetConsoles.h"
#include "AIPlaysAll_Packages.h"
#include "AIPlaysAll_PhoneUsb.h"
#include "AIPlaysAll_Setup.h"
#include "AIPlaysAll_SwitchPiSetup.h"
#include "AIPlaysAll_VirtualPadSetup.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const NO_LANGUAGE_PROMPT_OPTION = "--no-language-prompt";
const char* const LANGUAGE_TEST_OPTION = "--language-test";


namespace{


const LanguageInfo LANGUAGES[] = {
    {"en", "English"},
    {"nl", "Nederlands"},
    {"de", "Deutsch"},
    {"fr", "Français"},
    {"es", "Español"},
    {"ja", "日本語"},
    {"zh", "简体中文"},
};
constexpr size_t LANGUAGE_COUNT = sizeof(LANGUAGES) / sizeof(LANGUAGES[0]);

//  The code that stands for "Other": the file Languages/custom.json.
const char* const CUSTOM_CODE = "custom";

//  The most texts that are kept in the list of what was not found.
constexpr int MISSING_LIMIT = 4000;


QString code_of(UiLanguage language){
    switch (language){
    case UiLanguage::ENGLISH: return "en";
    case UiLanguage::DUTCH:   return "nl";
    case UiLanguage::GERMAN:  return "de";
    case UiLanguage::FRENCH:  return "fr";
    case UiLanguage::SPANISH: return "es";
    case UiLanguage::JAPANESE: return "ja";
    case UiLanguage::CHINESE: return "zh";
    case UiLanguage::CUSTOM:  return CUSTOM_CODE;
    }
    return "en";
}
UiLanguage language_of(const QString& code){
    if (code == "nl") return UiLanguage::DUTCH;
    if (code == "de") return UiLanguage::GERMAN;
    if (code == "fr") return UiLanguage::FRENCH;
    if (code == "es") return UiLanguage::SPANISH;
    if (code == "ja") return UiLanguage::JAPANESE;
    if (code == "zh") return UiLanguage::CHINESE;
    if (code == CUSTOM_CODE) return UiLanguage::CUSTOM;
    return UiLanguage::ENGLISH;
}

//  The console of the setup, as the codes of its screen ("switch", "switch2",
//  "mobile", "ps3", "xbox", "ps1", "ps2", "gamecube", "n64", "dreamcast", "xbox360", "psremote", "xboxremote",
//  "iphone", "psclassic", "wiiu", "psdirect", "xboxdirect", "steam", "vita", "3ds", "mgba"; empty: none

//  chosen).
QString console_code_of(SetupConsole console){
    switch (console){
    case SetupConsole::SWITCH:   return "switch";
    case SetupConsole::SWITCH2:  return "switch2";
    case SetupConsole::MOBILE:   return "mobile";
    case SetupConsole::PS3:      return "ps3";
    case SetupConsole::XBOX:     return "xbox";
    //  (split_retro_consoles() makes it one of the five at the start: this is for who asks before that.)
    case SetupConsole::RETRO:    return "gamecube";
    case SetupConsole::PS1:      return "ps1";
    case SetupConsole::PS2:      return "ps2";
    case SetupConsole::GAMECUBE: return "gamecube";
    case SetupConsole::N64:      return "n64";
    case SetupConsole::DREAMCAST:    return "dreamcast";
    case SetupConsole::XBOX360:  return "xbox360";
    case SetupConsole::PS_REMOTE:    return "psremote";
    case SetupConsole::XBOX_REMOTE:  return "xboxremote";
    case SetupConsole::IPHONE:   return "iphone";
    case SetupConsole::PS_CLASSIC:   return "psclassic";
    case SetupConsole::WIIU:         return "wiiu";
    case SetupConsole::PS_DIRECT:    return "psdirect";
    case SetupConsole::XBOX_DIRECT:  return "xboxdirect";
    case SetupConsole::STEAM:        return "steam";
    case SetupConsole::VITA:         return "vita";
    case SetupConsole::N3DS:         return "3ds";
    case SetupConsole::MGBA:         return "mgba";
    case SetupConsole::NONE:     break;
    }
    return QString();
}
SetupConsole console_of(const QString& code){
    if (code == "switch") return SetupConsole::SWITCH;
    if (code == "switch2") return SetupConsole::SWITCH2;
    if (code == "mobile") return SetupConsole::MOBILE;
    if (code == "ps3") return SetupConsole::PS3;
    if (code == "xbox") return SetupConsole::XBOX;
    if (code == "ps1") return SetupConsole::PS1;
    if (code == "ps2") return SetupConsole::PS2;
    if (code == "gamecube") return SetupConsole::GAMECUBE;
    if (code == "n64") return SetupConsole::N64;
    if (code == "dreamcast") return SetupConsole::DREAMCAST;
    if (code == "xbox360") return SetupConsole::XBOX360;
    if (code == "psremote") return SetupConsole::PS_REMOTE;
    if (code == "xboxremote") return SetupConsole::XBOX_REMOTE;
    if (code == "iphone") return SetupConsole::IPHONE;
    if (code == "psclassic") return SetupConsole::PS_CLASSIC;
    if (code == "wiiu") return SetupConsole::WIIU;
    if (code == "psdirect") return SetupConsole::PS_DIRECT;
    if (code == "xboxdirect") return SetupConsole::XBOX_DIRECT;
    if (code == "steam") return SetupConsole::STEAM;
    if (code == "vita") return SetupConsole::VITA;
    if (code == "3ds") return SetupConsole::N3DS;
    if (code == "mgba") return SetupConsole::MGBA;
    return SetupConsole::NONE;
}


struct State{
    QReadWriteLock lock;
    QHash<QString, QString> words;
    //  What the translations are: a text that is one of them was translated
    //  already (a text the program made with tr_ui) and is not "missing".
    QSet<QString> translated;
    QString code = "en";

    QMutex missing_lock;
    QSet<QString> missing;
    bool saving_missing_installed = false;
};
State& state(){
    static State instance;
    return instance;
}

//  True while a language other than English is in use. Read by the filter
//  for every event, so not behind a lock.
std::atomic<bool> g_active(false);


QString user_folder_path(){
    //  The languages of the user are the same for every installation.
    return QDir(QString::fromStdString(AIPlaysAll::shared_base_path())).filePath("Languages");
}


bool has_letters(const QString& text){
    for (const QChar c : text){
        if (c.isLetter()) return true;
    }
    return false;
}
bool has_digits(const QString& text){
    for (const QChar c : text){
        if (c.isDigit()) return true;
    }
    return false;
}

void note_missing(const QString& english){
    //  Texts with a number in them are mostly a status that changes (a
    //  count, a time): not for a translator.
    if (english.size() > 600 || !has_letters(english) || has_digits(english)){
        return;
    }
    State& s = state();
    QMutexLocker lock(&s.missing_lock);
    if (s.missing.size() < MISSING_LIMIT){
        s.missing.insert(english);
    }
}


//  A dictionary file: {"English text": "translation", ...}. Keys that start
//  with "@" are for the people who read the file. An empty translation
//  means "not translated yet" and is left out.
bool read_dictionary(const QString& path, QHash<QString, QString>& words, QString* error){
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)){
        if (error != nullptr){
            *error = "cannot open " + path;
        }
        return false;
    }
    QJsonParseError parse_error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parse_error);
    if (parse_error.error != QJsonParseError::NoError || !document.isObject()){
        if (error != nullptr){
            *error = path + ": " + (document.isObject() ? parse_error.errorString() : QString("not a JSON object"));
        }
        return false;
    }
    const QJsonObject object = document.object();
    for (auto iter = object.begin(); iter != object.end(); ++iter){
        if (iter.key().startsWith('@') || !iter.value().isString()){
            continue;
        }
        const QString value = iter.value().toString();
        if (value.isEmpty()){
            continue;
        }
        words.insert(iter.key(), value);
    }
    return true;
}

QString built_in_path(const QString& code){
    return ":/aiplaysall/lang/" + code + ".json";
}

//  The files of a language in the program: lang/<code>.json, then every
//  lang/<code>/*.json in the order of their names. A change that adds texts
//  can put them in a small file of its own (lang/nl/<subject>.json, and the
//  same name for the other languages), so that pull requests made at the same time
//  do not change the same lines. The build lists the files by itself.
QStringList built_in_files(const QString& code){
    QStringList files;
    if (QFile::exists(built_in_path(code))){
        files.append(built_in_path(code));
    }
    const QDir parts(":/aiplaysall/lang/" + code);
    const QStringList names = parts.entryList(QStringList{"*.json"}, QDir::Files, QDir::Name);
    for (const QString& name : names){
        files.append(parts.filePath(name));
    }
    return files;
}

//  The words of a language: the file in the program, then the file of the
//  user over it.
QHash<QString, QString> load_language(const QString& code){
    QHash<QString, QString> words;
    if (code == "en" || code.isEmpty()){
        return words;
    }
    QString error;
    for (const QString& file : built_in_files(code)){
        if (!read_dictionary(file, words, &error)){
            global_logger_tagged().log("Language: " + error.toStdString(), COLOR_RED);
        }
    }
    const QString user_path = QDir(user_folder_path()).filePath(code + ".json");
    if (QFileInfo::exists(user_path)){
        if (!read_dictionary(user_path, words, &error)){
            global_logger_tagged().log("Language: " + error.toStdString(), COLOR_RED);
        }
    }
    return words;
}


//  ---------------------------------------------------------------------
//  The filter: which text of which widget
//  ---------------------------------------------------------------------

//  The text that was on a widget before it was translated, and the text it
//  was translated to, are kept on the widget. The second tells whether the
//  widget still shows what the filter put there (then the first is still
//  the English text) or a new text that the program set since.
struct Kind{
    const char* source;
    const char* shown;
};
constexpr Kind KIND_TEXT        = {"ppSrcText", "ppShownText"};
constexpr Kind KIND_TOOL_TIP    = {"ppSrcTip", "ppShownTip"};
constexpr Kind KIND_TITLE       = {"ppSrcTitle", "ppShownTitle"};
constexpr Kind KIND_PLACEHOLDER = {"ppSrcHint", "ppShownHint"};

//  The colors that a text sets for itself (<font color="blue">), changed just
//  enough to read on the theme in use: the programs write them for a white
//  background. What is readable already stays as it is, and so does
//  everything in the classic themes.
QString readable_colors(const QString& html){
    if (!theme_is_pocket() || !html.contains("color", Qt::CaseInsensitive)){
        return html;
    }
    static const QRegularExpression font_color(
        "(<font\\b[^>]*?\\bcolor\\s*=\\s*)([\"'])([^\"']+)\\2",
        QRegularExpression::CaseInsensitiveOption
    );
    QString out;
    qsizetype last = 0;
    QRegularExpressionMatchIterator matches = font_color.globalMatch(html);
    while (matches.hasNext()){
        const QRegularExpressionMatch match = matches.next();
        const QColor color(match.captured(3).trimmed());
        if (!color.isValid()){
            continue;
        }
        const Color before(0xff000000u | ((uint32_t)color.rgb() & 0xffffffu));
        const Color after = theme_readable(before);
        if ((uint32_t)after == (uint32_t)before){
            continue;
        }
        out += html.mid(last, match.capturedStart(3) - last);
        out += QColor((uint32_t)after).name();
        last = match.capturedEnd(3);
    }
    if (last == 0){
        return html;
    }
    return out + html.mid(last);
}


//  The text to show, for the text that is on the widget now. With "restore"
//  (English) the text before the translation comes back.
QString next_text(
    QObject& holder,
    const QByteArray& source_name,
    const QByteArray& shown_name,
    const QString& current,
    bool restore
){
    const QVariant stored = holder.property(source_name.constData());
    QString source = current;
    if (stored.isValid() && current == holder.property(shown_name.constData()).toString()){
        source = stored.toString();
    }
    const QString shown = readable_colors(restore ? source : tr_ui(source));
    if (stored.isValid() || shown != source){
        if (!stored.isValid() || stored.toString() != source){
            holder.setProperty(source_name.constData(), source);
        }
        if (holder.property(shown_name.constData()).toString() != shown){
            holder.setProperty(shown_name.constData(), shown);
        }
    }
    return shown;
}

void retext(
    QObject& holder, const Kind& kind, const QString& current, bool restore,
    const std::function<void(const QString&)>& set
){
    if (current.isEmpty()){
        return;
    }
    const QString shown = next_text(holder, kind.source, kind.shown, current, restore);
    if (shown != current){
        set(shown);
    }
}
void retext_indexed(
    QObject& holder, const char* base, int index, const QString& current, bool restore,
    const std::function<void(const QString&)>& set
){
    if (current.isEmpty()){
        return;
    }
    const QByteArray source_name = QByteArray("ppSrc") + base + QByteArray::number(index);
    const QByteArray shown_name = QByteArray("ppShown") + base + QByteArray::number(index);
    const QString shown = next_text(holder, source_name, shown_name, current, restore);
    if (shown != current){
        set(shown);
    }
}


void translate_actions(const QList<QAction*>& actions, bool restore){
    for (QAction* action : actions){
        if (action == nullptr || action->isSeparator()){
            continue;
        }
        retext(*action, KIND_TEXT, action->text(), restore, [action](const QString& text){
            action->setText(text);
        });
        retext(*action, KIND_TOOL_TIP, action->toolTip(), restore, [action](const QString& text){
            action->setToolTip(text);
        });
        if (QMenu* menu = action->menu()){
            translate_actions(menu->actions(), restore);
        }
    }
}


//  One widget. The drop-down lists (QComboBox) and the items of lists and
//  trees are left alone on purpose: the programs read what they hold back.
void translate_widget(QWidget& widget, bool restore){
    if (widget.property("ppNoTranslate").toBool()){
        return;
    }

    if (QLabel* label = qobject_cast<QLabel*>(&widget)){
        retext(widget, KIND_TEXT, label->text(), restore, [label](const QString& text){
            label->setText(text);
        });
    }else if (QAbstractButton* button = qobject_cast<QAbstractButton*>(&widget)){
        retext(widget, KIND_TEXT, button->text(), restore, [button](const QString& text){
            button->setText(text);
        });
    }else if (QGroupBox* group = qobject_cast<QGroupBox*>(&widget)){
        retext(widget, KIND_TEXT, group->title(), restore, [group](const QString& text){
            group->setTitle(text);
        });
    }else if (QTabBar* tabs = qobject_cast<QTabBar*>(&widget)){
        for (int c = 0; c < tabs->count(); c++){
            retext_indexed(widget, "Tab", c, tabs->tabText(c), restore, [tabs, c](const QString& text){
                tabs->setTabText(c, text);
            });
        }
    }else if (QMenu* menu = qobject_cast<QMenu*>(&widget)){
        translate_actions(menu->actions(), restore);
    }else if (QMenuBar* bar = qobject_cast<QMenuBar*>(&widget)){
        translate_actions(bar->actions(), restore);
    }else if (QLineEdit* line = qobject_cast<QLineEdit*>(&widget)){
        retext(widget, KIND_PLACEHOLDER, line->placeholderText(), restore, [line](const QString& text){
            line->setPlaceholderText(text);
        });
    }else if (QTextEdit* edit = qobject_cast<QTextEdit*>(&widget)){
        retext(widget, KIND_PLACEHOLDER, edit->placeholderText(), restore, [edit](const QString& text){
            edit->setPlaceholderText(text);
        });
    }else if (QPlainTextEdit* plain = qobject_cast<QPlainTextEdit*>(&widget)){
        retext(widget, KIND_PLACEHOLDER, plain->placeholderText(), restore, [plain](const QString& text){
            plain->setPlaceholderText(text);
        });
    }else if (QTableWidget* table = qobject_cast<QTableWidget*>(&widget)){
        for (int c = 0; c < table->columnCount(); c++){
            QTableWidgetItem* item = table->horizontalHeaderItem(c);
            if (item == nullptr){
                continue;
            }
            retext_indexed(widget, "Column", c, item->text(), restore, [item](const QString& text){
                item->setText(text);
            });
        }
    }else if (QTreeWidget* tree = qobject_cast<QTreeWidget*>(&widget)){
        if (QTreeWidgetItem* header = tree->headerItem()){
            for (int c = 0; c < tree->columnCount(); c++){
                retext_indexed(widget, "Header", c, header->text(c), restore, [header, c](const QString& text){
                    header->setText(c, text);
                });
            }
        }
    }

    retext(widget, KIND_TOOL_TIP, widget.toolTip(), restore, [&widget](const QString& text){
        widget.setToolTip(text);
    });
    if (widget.isWindow()){
        retext(widget, KIND_TITLE, widget.windowTitle(), restore, [&widget](const QString& text){
            widget.setWindowTitle(text);
        });
    }
}


class LanguageFilter : public QObject{
public:
    explicit LanguageFilter(QObject* parent)
        : QObject(parent)
        , m_timer(this)
    {
        //  What the program writes onto a label after it is shown (a status,
        //  a message) is caught here.
        m_timer.setInterval(800);
        connect(&m_timer, &QTimer::timeout, this, [this]{
            sweep(false);
        });
    }

    void set_active(bool active){
        if (active){
            if (!m_timer.isActive()){
                m_timer.start();
            }
        }else{
            m_timer.stop();
        }
    }

    //  Every window, shown or not. "restore": back to English.
    void sweep_all(bool restore){
        const QWidgetList widgets = QApplication::allWidgets();
        for (QWidget* widget : widgets){
            translate_widget(*widget, restore);
        }
    }
    //  The windows that are on screen.
    void sweep(bool restore){
        if (!g_active.load(std::memory_order_acquire)){
            return;
        }
        const QWidgetList widgets = QApplication::allWidgets();
        for (QWidget* widget : widgets){
            if (widget->isVisible()){
                translate_widget(*widget, restore);
            }
        }
    }

protected:
    virtual bool eventFilter(QObject* object, QEvent* event) override{
        const QEvent::Type type = event->type();
        if ((type == QEvent::Polish || type == QEvent::Show) && object->isWidgetType()){
            //  In English the text stays, but its colors are still made
            //  readable (and a text that was translated comes back).
            translate_widget(*static_cast<QWidget*>(object), !g_active.load(std::memory_order_acquire));
        }
        return false;
    }

private:
    QTimer m_timer;
};

LanguageFilter* g_filter = nullptr;


void save_missing_texts(){
    State& s = state();
    QStringList texts;
    QString code;
    {
        QMutexLocker lock(&s.missing_lock);
        texts = QStringList(s.missing.begin(), s.missing.end());
    }
    {
        QReadLocker lock(&s.lock);
        code = s.code;
    }
    if (code == "en" || texts.isEmpty()){
        return;
    }
    //  Only what the language does not have, and nothing that it already
    //  holds in the file of the user: that file is the one to copy from.
    texts.sort();
    QJsonObject object;
    object.insert("@language", code);
    object.insert("@what", "Texts of the program that this language does not translate yet. Fill in the ones you want, "
        "keep %1 and the tags as they are, and put them in " + code + ".json");
    for (const QString& text : texts){
        object.insert(text, QString());
    }
    QDir().mkpath(user_folder_path());
    QFile file(QDir(user_folder_path()).filePath("missing-" + code + ".json"));
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
        file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
    }
}


class SettingListener : public ConfigOption::Listener{
public:
    virtual void on_config_value_changed(void*) override{
        if (qApp == nullptr){
            return;
        }
        QMetaObject::invokeMethod(qApp, []{
            apply_language();
        }, Qt::QueuedConnection);
    }
};
SettingListener g_setting_listener;
bool g_listening = false;


QString setting_code(){
    return code_of(GlobalSettings::instance().LANGUAGE.get());
}


}   //  namespace



const LanguageInfo* language_list(size_t& count){
    count = LANGUAGE_COUNT;
    return LANGUAGES;
}


QString tr_ui(const QString& english){
    if (english.isEmpty() || !g_active.load(std::memory_order_acquire)){
        return english;
    }
    State& s = state();
    bool translated_already = false;
    {
        QReadLocker lock(&s.lock);
        if (!s.words.isEmpty()){
            const auto iter = s.words.constFind(english);
            if (iter != s.words.constEnd()){
                return iter.value();
            }
            //  A text with spaces or line breaks around it: the text in
            //  the middle is looked up and the spaces stay.
            int begin = 0;
            int end = (int)english.size();
            while (begin < end && english[begin].isSpace()){
                begin++;
            }
            while (end > begin && english[end - 1].isSpace()){
                end--;
            }
            if (begin > 0 || end < english.size()){
                const auto inner = s.words.constFind(english.mid(begin, end - begin));
                if (inner != s.words.constEnd()){
                    return english.left(begin) + inner.value() + english.mid(end);
                }
            }
            translated_already = s.translated.contains(english);
        }
    }
    if (!translated_already && has_letters(english)){
        note_missing(english);
    }
    return english;
}
QString tr_ui(const char* english){
    return tr_ui(QString::fromUtf8(english));
}

QString current_language_code(){
    State& s = state();
    QReadLocker lock(&s.lock);
    return s.code;
}


namespace{

struct ChangeListener{
    QPointer<QObject> owner;
    std::function<void()> callback;
};
std::vector<ChangeListener>& change_listeners(){
    static std::vector<ChangeListener> instance;
    return instance;
}

//  Qt's own texts (the buttons of a message box such as OK, Cancel, Yes and
//  No, the file dialog): the translations that come with Qt. The package
//  has them for the languages of the program (windeployqt --translations).
void use_qt_translation(const QString& code){
    static QTranslator* current = nullptr;
    if (current != nullptr){
        QCoreApplication::removeTranslator(current);
        delete current;
        current = nullptr;
    }
    if (code == "en" || QCoreApplication::instance() == nullptr){
        return;
    }
    const QStringList folders{
        QCoreApplication::applicationDirPath() + "/translations",
        QLibraryInfo::path(QLibraryInfo::TranslationsPath),
    };
    //  Qt has Chinese by country: Simplified is zh_CN.
    const QString name = code == "zh" ? QString("zh_CN") : code;
    std::unique_ptr<QTranslator> translator = std::make_unique<QTranslator>();
    for (const QString& folder : folders){
        if (translator->load("qt_" + name, folder) || translator->load("qtbase_" + name, folder)){
            QCoreApplication::installTranslator(translator.get());
            global_logger_tagged().log("Language: Qt's own texts from " + translator->filePath().toStdString(), COLOR_BLUE);
            current = translator.release();
            return;
        }
    }
}

//  The program's own typefaces have no Japanese or Chinese letters: the system
//  gives them. The two share many of their letters but draw some of them
//  differently, and which font comes first depends on the country of Windows.
//  So the language in use says it: the fonts of that language first, whichever
//  of them this computer has (Windows, macOS, Linux).
void use_fallback_fonts(const QString& code){
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    if (QGuiApplication::instance() == nullptr){
        return;
    }
    static const QStringList JAPANESE{
        "Yu Gothic UI", "Meiryo UI", "Meiryo", "MS PGothic",
        "Hiragino Sans", "Hiragino Kaku Gothic ProN",
        "Noto Sans CJK JP", "Noto Sans JP", "IPAexGothic", "TakaoPGothic", "VL PGothic",
    };
    static const QStringList CHINESE{
        "Microsoft YaHei UI", "Microsoft YaHei", "SimHei", "SimSun",
        "PingFang SC", "Hiragino Sans GB",
        "Noto Sans CJK SC", "Noto Sans SC", "Source Han Sans SC", "WenQuanYi Micro Hei", "WenQuanYi Zen Hei",
    };
    QStringList families;
    for (const QString& family : code == "ja" ? JAPANESE : code == "zh" ? CHINESE : QStringList()){
        if (QFontDatabase::hasFamily(family)){
            families << family;
        }
    }
    //  Common: the punctuation, which belongs to no script of its own.
    for (QChar::Script script : {QChar::Script_Han, QChar::Script_Hiragana, QChar::Script_Katakana, QChar::Script_Common}){
        if (QFontDatabase::applicationFallbackFontFamilies(script) != families){
            QFontDatabase::setApplicationFallbackFontFamilies(script, families);
        }
    }
    if (code == "ja" || code == "zh"){
        global_logger_tagged().log(
            "Language: " + (families.isEmpty()
                ? std::string("none of the known fonts for it on this computer, the system picks one.")
                : "its letters from the font " + families.first().toStdString() + "."),
            families.isEmpty() ? COLOR_ORANGE : COLOR_BLUE
        );
    }
#else
    (void)code;
#endif
}

//  Puts a language into use: its dictionary, and every window that is open.
void use_language(const QString& code){
    use_qt_translation(code);
    use_fallback_fonts(code);
    QHash<QString, QString> words = load_language(code);
    const size_t count = (size_t)words.size();
    QSet<QString> translated;
    for (auto iter = words.constBegin(); iter != words.constEnd(); ++iter){
        translated.insert(iter.value());
    }
    State& s = state();
    {
        QWriteLocker lock(&s.lock);
        s.words = std::move(words);
        s.translated = std::move(translated);
        s.code = code;
    }
    const bool english = code == "en";
    const bool was_active = g_active.exchange(!english);
    global_logger_tagged().log("Language: " + code.toStdString() + ", " + std::to_string(count) + " texts.", COLOR_BLUE);
    if (g_filter != nullptr){
        //  Everything that is open: English again, or the new language.
        if (!english || was_active){
            g_filter->sweep_all(english);
        }
        g_filter->set_active(!english);
    }
    //  The windows that make texts themselves. A copy: a callback may open
    //  a window that adds a listener.
    const std::vector<ChangeListener> listeners = change_listeners();
    for (const ChangeListener& listener : listeners){
        if (!listener.owner.isNull() && listener.callback){
            listener.callback();
        }
    }
}

}   //  namespace


void apply_language(){
    use_language(setting_code());
}

void refresh_text_colors(){
    if (g_filter != nullptr){
        g_filter->sweep_all(!g_active.load(std::memory_order_acquire));
    }
}

void preview_language(const QString& code){
    use_language(code);
}

void use_language_words(const QString& code){
    QHash<QString, QString> words;
    size_t count = 0;
    const LanguageInfo* const list = language_list(count);
    const bool known = std::any_of(list, list + count, [&](const LanguageInfo& info){
        return code == info.code;
    });
    if (known && code != "en"){
        for (const QString& file : built_in_files(code)){
            read_dictionary(file, words, nullptr);
        }
    }
    State& s = state();
    {
        QWriteLocker lock(&s.lock);
        s.words = std::move(words);
        s.code = known ? code : QString("en");
    }
    g_active.store(known && code != "en", std::memory_order_release);
}

void on_language_changed(QObject* owner, std::function<void()> callback){
    std::vector<ChangeListener>& list = change_listeners();
    //  The ones whose window is gone.
    list.erase(std::remove_if(list.begin(), list.end(), [](const ChangeListener& item){
        return item.owner.isNull();
    }), list.end());
    list.push_back({QPointer<QObject>(owner), std::move(callback)});
}


void install_language_support(QApplication& application){
    if (g_filter == nullptr){
        g_filter = new LanguageFilter(&application);
        application.installEventFilter(g_filter);
        QObject::connect(&application, &QCoreApplication::aboutToQuit, &application, []{
            save_missing_texts();
        });
    }
    if (!g_listening){
        GlobalSettings::instance().LANGUAGE.add_listener(g_setting_listener);
        g_listening = true;
    }
    apply_language();
}


QString user_language_folder(){
    const QString path = user_folder_path();
    QDir().mkpath(path);
    return path;
}


//  ---------------------------------------------------------------------
//  The setup at the first start
//  ---------------------------------------------------------------------

int setup_log_level(const QString& text, int by_color){
    //  Lines that are no warning, whatever their colour: the time Pokemon
    //  Automation's serial port list took to refresh comes in orange dozens of
    //  times a run, and buried the real warnings of the debug report. Above a
    //  second it has a comma ("2,333 ms") and came in as WARN (build 0.3.0.15).
    static const QRegularExpression HARMLESS("Serial port refresh took [\\d,]+ ms");
    if (text.contains(HARMLESS)){
        return 0;
    }
    //  A serial port that went away comes in red, whichever board it was of:
    //  the cable of a second board that was moved to another USB port stood as
    //  the first error of a run on a board that worked all night (build
    //  0.3.18.8). Worth seeing, no error: a board that goes away in use has
    //  lines of its own ("ReadFile() failed. Error = 5").
    if (text.contains("Serial Port Removed: ")){
        return 1;
    }
    //  Red too, and dealt with by the program itself: a frame that is missing
    //  in the video kept for an error report, and a window of the console
    //  before the game starts ("There is no internet connection", an update
    //  that waits), which it closes. Each stood as the first error of a run
    //  that went on for hours after it (build 0.3.26.11). A window that stays
    //  ends the run with an error of its own.
    static const QRegularExpression DEALT_WITH(
        "StreamHistory worker thread lagging|\\(window \\d+ of at most \\d+\\)"
    );
    if (text.contains(DEALT_WITH)){
        return 1;
    }
    if (by_color > 0){
        return by_color;
    }
    //  The words "error" and "exception" that are no error (build 158: "Shiny
    //  sound detected! Error Coefficient = 0.67" stood as ERROR in the debug
    //  report; the stats of a program count "Errors: 2" every round; Pokemon
    //  Automation's error reports are sent, saved and skipped).
    static const QRegularExpression NOT_ERRORS(
        "error coefficient|error reports?\\b|\\berrors\\s*:\\s*\\d+|\\bno errors?\\b|\\b0 errors?\\b",
        QRegularExpression::CaseInsensitiveOption
    );
    const QString rest = QString(text).remove(NOT_ERRORS);
    if (rest.contains("error", Qt::CaseInsensitive) || rest.contains("exception", Qt::CaseInsensitive)){
        return 2;
    }
    if (text.contains("warning", Qt::CaseInsensitive)){
        return 1;
    }
    return 0;
}


namespace{


//  Keeps the language that was chosen: the setting, and for "Other" the file
//  to start from with the folder open.
void keep_language(const QString& code){
    GlobalSettings& settings = GlobalSettings::instance();
    settings.LANGUAGE.set(language_of(code));
    if (code == CUSTOM_CODE){
        //  A starting point for the file, and the folder open for the user.
        const QString folder = user_language_folder();
        const QString path = QDir(folder).filePath("custom.json");
        if (!QFileInfo::exists(path)){
            QFile file(path);
            if (file.open(QIODevice::WriteOnly)){
                QJsonObject object;
                object.insert("@what", "Your own language. Put the English text of the program as the key and your "
                    "translation as the value. Keep %1 and the tags as they are. Texts that are not here stay English.");
                object.insert("Settings", "");
                file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
            }
        }
        QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
    }
}

//  Keeps the console that was chosen.
void keep_console(const QString& code){
    GlobalSettings::instance().GAME_CONSOLE.set(console_of(code));
}

//  What the page of the phone asks for, as it was kept, and the test of
//  the connection that the page can make.
void fill_mobile(SetupRequest& request){
    GlobalSettings& settings = GlobalSettings::instance();
    request.mobile_host = QString::fromStdString(std::string(settings.MOBILE_HOST));
    request.mobile_port = (int)settings.MOBILE_PORT.current_value();
    request.mobile_token = mobile_token();
    request.mobile_check = [](const QString& host, int port, const QString& token, QString& message, QString& found){
        return check_mobile(host, port, token, message, &found);
    };
    request.mobile_usb_prepare = []{
        PhoneUsb::prepare();
    };
    request.mobile_usb_status = []{
        return PhoneUsb::status();
    };
    request.mobile_usb_choose_adb = [](const QString& path, QString& error){
        return PhoneUsb::choose_adb(path, error);
    };
}

//  Keeps what was typed on that page: the address and the port in the settings,
//  the token apart from them (it is a key).
void keep_mobile(const QString& host, int port, const QString& token){
    GlobalSettings& settings = GlobalSettings::instance();
    (void)settings.MOBILE_HOST.set(host.trimmed().toStdString());
    if (port >= 1 && port <= 65535){
        (void)settings.MOBILE_PORT.set((uint16_t)port);
    }
    QString error;
    if (!set_mobile_token(token, error)){
        global_logger_tagged().log("Setup: " + error.toStdString(), COLOR_RED);
    }
    global_logger_tagged().log(host.trimmed().compare("usb", Qt::CaseInsensitive) == 0
        ? std::string("Setup: the phone is on this computer's USB.")
        : "Setup: the agent of the phone is " + host.trimmed().toStdString() + ":" + std::to_string(port) + "."
    );
}

//  The lines that the program writes, kept for the log panel on the screen
//  with the programs (what "Copy for Claude" copies). It starts listening the
//  first time the setup is asked, with the lines that the program kept until
//  then, and keeps the last 1000.
class SetupLogTap : public Logger{
public:
    using Logger::log;
    virtual void log(const std::string& msg, Color color = Color(), LogLevel = LogLevel::Info) override{
        add(QDateTime::currentMSecsSinceEpoch(), msg, color);
    }

    void listen(){
        if (m_listening.exchange(true)){
            return;
        }
        //  What was written before this: the time is in the line itself.
        const QRegularExpression stamp("^\\d{4}-\\d{1,2}-\\d{1,2} (\\d{1,2}):(\\d{2}):(\\d{2})(?:\\.(\\d+))? - ");
        const QDateTime now = QDateTime::currentDateTime();
        for (const LogLine& line : global_last_log_history().get_recent(400)){
            qint64 msec = now.toMSecsSinceEpoch();
            const QString text = QString::fromStdString(line.text);
            const QRegularExpressionMatch match = stamp.match(text);
            if (match.hasMatch()){
                QDateTime when(now.date(), QTime(match.captured(1).toInt(), match.captured(2).toInt(), match.captured(3).toInt()));
                if (when > now){
                    when = when.addDays(-1);
                }
                msec = when.toMSecsSinceEpoch();
            }
            add(msec, line.text, line.color);
        }
        global_multi_logger().add_listener(*this);
    }

    void poll(quint64 after, std::vector<SetupLogLine>& out){
        std::lock_guard<std::mutex> guard(m_lock);
        for (const SetupLogLine& line : m_lines){
            if (line.serial > after){
                out.push_back(line);
            }
        }
    }

private:
    void add(qint64 msec, const std::string& msg, Color color){
        QString text = QString::fromStdString(msg);
        //  The time of the line is shown on its own.
        const qsizetype cut = text.indexOf(" - [");
        if (cut >= 0 && cut < 40){
            text = text.mid(cut + 3);
        }
        SetupLogLine line;
        line.msec = msec;
        line.text = text;
        line.level = setup_log_level(
            text,
            color == COLOR_RED ? 2 : color == COLOR_ORANGE || color == COLOR_YELLOW ? 1 : 0
        );
        std::lock_guard<std::mutex> guard(m_lock);
        line.serial = ++m_serial;
        m_lines.push_back(std::move(line));
        while (m_lines.size() > 1000){
            m_lines.pop_front();
        }
    }

    std::atomic<bool> m_listening{false};
    std::mutex m_lock;
    std::deque<SetupLogLine> m_lines;
    quint64 m_serial = 0;
};
SetupLogTap& setup_log_tap(){
    static SetupLogTap tap;
    return tap;
}

std::function<void(std::vector<HomeGame>&, std::vector<HomeProgram>&)> g_game_lister;
std::function<void(const QString&, const QString&)> g_game_opener;
std::function<std::unique_ptr<SetupProgramOptions>(QWidget*, int, const QString&)> g_options_maker;
std::function<QString(int, const QString&)> g_options_texter;
//  A game (and the program in it) that was chosen while there was no window
//  to open it.
QString g_chosen_game;
QString g_chosen_program;
//  A button of the top bar of the games or the programs that is the main
//  window's (Settings, Claude, Output, ...) was pressed: what the main window
//  does then (it sets it while it lives), and the same kept for the window
//  that is made next when there is none yet.
std::function<void(const QString& panel)> g_panel_opener;
QString g_open_panel;

//  "first_setup": the setup that comes by itself at the first start (not the
//  one opened from the settings).
void run_and_keep(bool ask_language, bool ask_board, bool play_intro = false, const QString& console_code = QString(), bool first_setup = false){
    GlobalSettings& settings = GlobalSettings::instance();

    SetupRequest request;
    request.ask_language = ask_language;
    request.ask_board = ask_board;
    //  The console is a screen of the setup: asked where the board is asked.
    request.ask_console = ask_board;
    //  And the capture card: before, each installation took the first one
    //  without a word (22 December 2026).
    request.ask_card = ask_board;
    request.console_code = console_code_of(settings.GAME_CONSOLE.get());
    //  Opened for one console (the Consoles guide): that one is picked already.
    if (!console_code.isEmpty()){
        request.console_code = console_code;
    }
    fill_mobile(request);
    fill_net_consoles(request);
    //  The first installation, at its first setup: a board that is plugged in
    //  and works already (the one the user had before) needs no steps. A
    //  second installation sets its own board up, as always.
    if (first_setup && ask_board && is_main_instance()){
        request.board_ready_check = [](const QString& console, QString& port, QString& device){
            return check_board_ready(console, port, device);
        };
        watch_for_brownout();
        request.board_brownouts = []{
            return (quint64)brownouts_seen();
        };
    }
    request.language_code = setting_code();
    request.play_intro = play_intro;
    //  The output log on the screen with the programs, and the build for the
    //  report that it copies.
    setup_log_tap().listen();
    request.log_poll = [](quint64 after, std::vector<SetupLogLine>& out){
        setup_log_tap().poll(after, out);
    };
    request.build = QString::fromStdString(PROGRAM_NAME + " " + PROGRAM_VERSION + ", build " + PROGRAM_BUILD);
    //  The options of a program can show Pokemon Automation's pictures: they
    //  wait for its files, which are downloaded in the background at the start
    //  (AIPlaysAll_Packages.h). Usually they are there long before.
    if (g_options_maker){
        request.make_options = [](QWidget* parent, int game, const QString& program){
            wait_for_packages(false);
            return g_options_maker(parent, game, program);
        };
    }
    if (g_options_texter){
        request.options_text = [](int game, const QString& program){
            wait_for_packages(false);
            return g_options_texter(game, program);
        };
    }
    //  The way back to the overview of the installations, in the corner.
    request.show_overview = []{
        show_instances_overview();
    };
    //  At the start the main window is made after this: the screen stays up
    //  until it is there. (Opened from the settings, it is there already.)
    request.hold_screen = (g_game_opener == nullptr);
    //  No choice of a game here: the main window's own screen is the games
    //  and the programs, with the same pages (a program runs there). A screen
    //  of its own for it ended with a change of window (the screen went, the
    //  main window came, and everything was built again).
    const SetupResult result = run_setup(request);
    if (play_intro){
        global_logger_tagged().log("Intro: done, " + result.intro_note.toStdString() + ".");
    }

    //  Asked is asked: a closed window does not bring the question back at
    //  every start (it is in the settings, under "Open the setup").
    if (ask_language){
        settings.ASK_LANGUAGE = false;
    }
    if (ask_board){
        settings.ASK_SETUP = false;
    }
    if (ask_language && result.language_chosen){
        keep_language(result.language_code);
    }
    if (result.console_chosen){
        keep_console(result.console_code);
        global_logger_tagged().log("Setup: the console is " + result.console_code.toStdString() + ".");
    }
    if (result.mobile_done){
        keep_mobile(result.mobile_host, result.mobile_port, result.mobile_token);
    }
    if (result.board_done && !result.board.isEmpty() && result.board != VIRTUAL_PAD_CODE){
        //  A board after all (the page of the virtual controller keeps that one itself).
        keep_virtual_pad(false);
    }
    if (result.board_done && !result.board.isEmpty() && result.board != SWITCH_PI_CODE){
        leave_switch_pi();
    }
    if (result.board_ready){
        global_logger_tagged().log(
            "Setup: the board on " + result.board_port.toStdString() + " works already; its steps were left out. "
            "A program whose controller was never chosen takes it."
        );
    }
    try{
        PERSISTENT_SETTINGS().write();
    }catch (...){
        global_logger_tagged().log("Setup: the answers could not be written to the settings file.", COLOR_RED);
    }
    //  What was only tried goes back to the language of the settings.
    apply_language();

    //  The game that was chosen: shown in the window when there is one, kept
    //  for the window that is made next when there is not.
    if (!result.game.isEmpty()){
        if (g_game_opener){
            g_game_opener(result.game, result.program);
        }else{
            g_chosen_game = result.game;
            g_chosen_program = result.program;
        }
    }
    if (!result.open_panel.isEmpty()){
        global_logger_tagged().log("Setup: " + result.open_panel.toStdString() + " was pressed in the top bar; the main window opens it.");
        if (g_panel_opener){
            g_panel_opener(result.open_panel);
        }else{
            g_open_panel = result.open_panel;
        }
    }
}


}   //  namespace


void ask_setup_if_needed(){
    GlobalSettings& settings = GlobalSettings::instance();
    const bool ask_language = settings.ASK_LANGUAGE;
    const bool ask_board = settings.ASK_SETUP;
    if (!ask_language && !ask_board){
        return;
    }
    run_and_keep(ask_language, ask_board, false, QString(), true);
}

QString current_console_code(){
    return console_code_of(GlobalSettings::instance().GAME_CONSOLE.get());
}
void open_setup(const QString& console_code){
    run_and_keep(true, true, false, console_code);
}

AppView* make_main_view(
    QWidget* parent,
    std::vector<HomeGame> games, std::vector<HomeProgram> programs,
    AppActions actions, bool test
){
    GlobalSettings& settings = GlobalSettings::instance();
    SetupRequest request;
    request.console_code = console_code_of(settings.GAME_CONSOLE.get());
    fill_mobile(request);
    fill_net_consoles(request);
    request.language_code = setting_code();
    request.games = std::move(games);
    request.programs = std::move(programs);
    setup_log_tap().listen();
    request.log_poll = [](quint64 after, std::vector<SetupLogLine>& out){
        setup_log_tap().poll(after, out);
    };
    request.build = QString::fromStdString(PROGRAM_NAME + " " + PROGRAM_VERSION + ", build " + PROGRAM_BUILD);
    request.make_options = g_options_maker;
    request.options_text = g_options_texter;

    //  A console that is picked on the way is kept at once, as the setup does
    //  when it is over.
    std::function<void(const QString&)> after = std::move(actions.console_chosen);
    actions.console_chosen = [after](const QString& code){
        keep_console(code);
        global_logger_tagged().log("Setup: the console is " + code.toStdString() + ".");
        try{
            PERSISTENT_SETTINGS().write();
        }catch (...){
            global_logger_tagged().log("Setup: the console could not be written to the settings file.", COLOR_RED);
        }
        if (after){
            after(code);
        }
    };
    //  The same for the phone that the setup found.
    std::function<void(const QString&, int, const QString&)> after_mobile = std::move(actions.mobile_kept);
    actions.mobile_kept = [after_mobile](const QString& host, int port, const QString& token){
        keep_mobile(host, port, token);
        try{
            PERSISTENT_SETTINGS().write();
        }catch (...){
            global_logger_tagged().log("Setup: the phone could not be written to the settings file.", COLOR_RED);
        }
        if (after_mobile){
            after_mobile(host, port, token);
        }
    };
    return make_app_view(parent, request, std::move(actions), test);
}

//  The phone on a Raspberry Pi is no longer offered (12 Dec 2026): a phone is on this computer's USB.
//  An address of a Pi that was kept for the phone becomes "usb", once, at the start. The Wii U took
//  the phone's Pi when it had no address of its own (AIPlaysAll_WiiU.cpp): it gets that address as
//  its own first, so it goes on as it did.
static void move_phone_off_pi(){
    GlobalSettings& settings = GlobalSettings::instance();
    const QString host = QString::fromStdString(std::string(settings.MOBILE_HOST)).trimmed();
    if (host.isEmpty() || host.compare("usb", Qt::CaseInsensitive) == 0){
        return;
    }
    if (QString::fromStdString(std::string(settings.WIIU_HOST)).trimmed().isEmpty()){
        (void)settings.WIIU_HOST.set(host.toStdString());
    }
    (void)settings.MOBILE_HOST.set("usb");
    PERSISTENT_SETTINGS().write();
    global_logger_tagged().log(
        "Setup: the phone was on a Raspberry Pi (" + host.toStdString() + "). A phone on a Raspberry Pi is no longer"
        " supported: AIPlaysAll now uses the phone on this computer's USB. Plug the phone into this computer"
        " (Settings, Setup: the tile Android phone shows the steps).",
        COLOR_ORANGE
    );
}

//  The PlayStation, the PlayStation 2, the GameCube, the Nintendo 64 and the Dreamcast were one console,
//  "Retro consoles", until 1 January 2027. Who had that one gets the console of the game that was open
//  last, once, at the start: nothing has to be set up again. (Their board and its steps are the same.)
static void split_retro_consoles(){
    GlobalSettings& settings = GlobalSettings::instance();
    if (settings.GAME_CONSOLE.get() != SetupConsole::RETRO){
        return;
    }
    const std::string* game = PERSISTENT_SETTINGS().panels.get_string("ProgramCategory");
    const QString code = console_of_old_retro(game == nullptr ? QString() : QString::fromStdString(*game));
    settings.GAME_CONSOLE.set(console_of(code));
    PERSISTENT_SETTINGS().write();
    global_logger_tagged().log(
        "Setup: the retro consoles are five consoles of their own now. This installation is for \"" + code.toStdString() +
        "\", by the game that was open last. Another one: Choose another console, on the page with the games.",
        COLOR_BLUE
    );
}

void show_start_screens(bool play_intro, bool ask_setup){
    move_phone_off_pi();
    split_retro_consoles();
    GlobalSettings& settings = GlobalSettings::instance();
    const bool ask_language = ask_setup && settings.ASK_LANGUAGE;
    const bool ask_board = ask_setup && settings.ASK_SETUP;
    //  (The games come in the main window, which is made next and starts on
    //  them: no screen of their own here.)
    if (!ask_language && !ask_board && !play_intro){
        return;
    }
    run_and_keep(ask_language, ask_board, play_intro, QString(), true);
}

size_t count_games_for_setup(){
    std::vector<HomeGame> games;
    std::vector<HomeProgram> programs;
    if (g_game_lister){
        g_game_lister(games, programs);
    }
    return games.size();
}
size_t count_programs_for_setup(){
    std::vector<HomeGame> games;
    std::vector<HomeProgram> programs;
    if (g_game_lister){
        g_game_lister(games, programs);
    }
    return programs.size();
}

size_t count_options_for_setup(){
    std::vector<HomeGame> games;
    std::vector<HomeProgram> programs;
    if (!g_game_lister || !g_options_maker){
        return 0;
    }
    g_game_lister(games, programs);
    //  The first program of each game: made as the panel makes them, and
    //  deleted again (the parent outlives them).
    QWidget parent;
    std::set<int> seen;
    size_t made = 0;
    for (const HomeProgram& program : programs){
        if (!seen.insert(program.game).second){
            continue;
        }
        std::unique_ptr<SetupProgramOptions> options = g_options_maker(&parent, program.game, program.name);
        if (options != nullptr && options->widget() != nullptr){
            made++;
        }
    }
    return made;
}

void set_game_lister(std::function<void(std::vector<HomeGame>&, std::vector<HomeProgram>&)> lister){
    g_game_lister = std::move(lister);
}
void set_options_maker(std::function<std::unique_ptr<SetupProgramOptions>(QWidget* parent, int game, const QString& program)> maker){
    g_options_maker = std::move(maker);
}
void set_options_texter(std::function<QString(int game, const QString& program)> texter){
    g_options_texter = std::move(texter);
}
void set_game_opener(std::function<void(const QString& game, const QString& program)> opener){
    g_game_opener = std::move(opener);
}
QString take_chosen_game(){
    QString game;
    game.swap(g_chosen_game);
    return game;
}
QString take_chosen_program(){
    QString program;
    program.swap(g_chosen_program);
    return program;
}
void set_panel_opener(std::function<void(const QString& panel)> opener){
    g_panel_opener = std::move(opener);
}
QString take_open_panel(){
    QString panel;
    panel.swap(g_open_panel);
    return panel;
}


//  ---------------------------------------------------------------------
//  The test
//  ---------------------------------------------------------------------

QStringList check_translation(const QString& english, const QString& translated){
    QStringList problems;
    if (translated.trimmed().isEmpty()){
        problems << "empty translation";
        return problems;
    }

    //  The parts that must come through as they are.
    static const QRegularExpression placeholders("%\\d+|%n");
    static const QRegularExpression tags("<[^>]+>");
    auto collect = [](const QRegularExpression& pattern, const QString& text){
        QStringList found;
        QRegularExpressionMatchIterator iter = pattern.globalMatch(text);
        while (iter.hasNext()){
            found << iter.next().captured(0);
        }
        found.sort();
        return found;
    };
    if (collect(placeholders, english) != collect(placeholders, translated)){
        problems << "the %1, %2 ... differ";
    }
    if (collect(tags, english) != collect(tags, translated)){
        problems << "the tags (<b>, <br>, <a href=...>) differ";
    }
    if (english.count('\n') != translated.count('\n')){
        problems << "the line breaks differ";
    }
    const auto lead = [](const QString& text){
        int c = 0;
        while (c < text.size() && text[c].isSpace()){
            c++;
        }
        return text.left(c);
    };
    const auto tail = [](const QString& text){
        int c = (int)text.size();
        while (c > 0 && text[c - 1].isSpace()){
            c--;
        }
        return text.mid(c);
    };
    if (lead(english) != lead(translated) || tail(english) != tail(translated)){
        problems << "the spaces at the start or the end differ";
    }
    return problems;
}


namespace{


struct TestResult{
    int failures = 0;
    void check(bool ok, const QString& what){
        if (!ok){
            failures++;
            global_logger_command_line().log("Language test: FAILED: " + what.toStdString(), COLOR_RED);
        }
    }
    //  The same, but for a language that may lag behind the others only a line
    //  in the log: its text stays English until somebody translates it.
    void check_same(bool may_lag, bool ok, const QString& what){
        if (!may_lag){
            check(ok, what);
        }else if (!ok){
            global_logger_command_line().log("Language test: to do: " + what.toStdString(), COLOR_ORANGE);
        }
    }
};

//  Japanese and Chinese came later (25 December 2026), while many pull
//  requests with texts in only the four others were open. What they do not
//  have yet is listed and does not fail the test. Everything else about them
//  is held to the same rules.
bool may_lag_behind(const QString& code){
    return code == "ja" || code == "zh";
}


//  Windows with some text on them, translated and brought back.
void test_filter(TestResult& result, const QString& code, const QHash<QString, QString>& words){
    //  A few entries that are plain text.
    QStringList keys;
    for (auto iter = words.begin(); iter != words.end(); ++iter){
        const QString& key = iter.key();
        if (key.size() >= 4 && key.size() < 60 && !key.contains('%') && !key.contains('<') && !key.contains('&')
            && key.trimmed() == key && iter.value() != key
        ){
            keys << key;
        }
    }
    keys.sort();
    if (keys.size() < 5){
        result.check(false, code + ": too few plain texts to try the filter on");
        return;
    }

    QWidget window;
    QVBoxLayout* layout = new QVBoxLayout(&window);
    QLabel* label = new QLabel(keys[0], &window);
    QPushButton* button = new QPushButton(keys[1], &window);
    button->setToolTip(keys[2]);
    QGroupBox* group = new QGroupBox(keys[3], &window);
    QLineEdit* edit = new QLineEdit(&window);
    edit->setPlaceholderText(keys[4]);
    QTabBar* tabs = new QTabBar(&window);
    tabs->addTab(keys[0]);
    QLabel* kept = new QLabel("Text that no language has", &window);
    layout->addWidget(label);
    layout->addWidget(button);
    layout->addWidget(group);
    layout->addWidget(edit);
    layout->addWidget(tabs);
    layout->addWidget(kept);
    window.setWindowTitle(keys[1]);

    //  The language as the settings would have set it.
    State& s = state();
    {
        QWriteLocker lock(&s.lock);
        s.words = words;
        s.code = code;
    }
    g_active.store(true);
    g_filter->set_active(true);

    window.show();
    QApplication::processEvents();
    result.check(label->text() == words[keys[0]], code + ": label");
    result.check(button->text() == words[keys[1]], code + ": button");
    result.check(button->toolTip() == words[keys[2]], code + ": tool tip");
    result.check(group->title() == words[keys[3]], code + ": group box");
    result.check(edit->placeholderText() == words[keys[4]], code + ": placeholder");
    result.check(tabs->tabText(0) == words[keys[0]], code + ": tab");
    result.check(window.windowTitle() == words[keys[1]], code + ": window title");
    result.check(kept->text() == "Text that no language has", code + ": a text without translation stays");

    //  A text the program sets later.
    label->setText(keys[2]);
    g_filter->sweep(false);
    result.check(label->text() == words[keys[2]], code + ": text set after the window was shown");

    //  Back to English.
    g_active.store(false);
    g_filter->sweep_all(true);
    g_filter->set_active(false);
    result.check(label->text() == keys[2], code + ": back to English (label)");
    result.check(button->text() == keys[1], code + ": back to English (button)");
    result.check(button->toolTip() == keys[2], code + ": back to English (tool tip)");
    result.check(tabs->tabText(0) == keys[0], code + ": back to English (tab)");
    result.check(window.windowTitle() == keys[1], code + ": back to English (window title)");
    {
        QWriteLocker lock(&s.lock);
        s.words.clear();
        s.code = "en";
    }
}


}   //  namespace


int run_language_test(QApplication& application){
    TestResult result;
    install_language_support(application);

    //  The dictionaries that come with the program.
    QSet<QString> reference_keys;
    QSet<QString> reference_parts;
    QString reference_code;
    QHash<QString, QHash<QString, QString>> all;
    for (size_t c = 1; c < LANGUAGE_COUNT; c++){
        const QString code = LANGUAGES[c].code;
        const bool may_lag = may_lag_behind(code);
        QHash<QString, QString> words;
        QHash<QString, QString> found_in;
        QSet<QString> parts;
        bool read = true;
        int clashes = 0;
        const QStringList files = built_in_files(code);
        result.check(files.contains(built_in_path(code)), code + ": " + built_in_path(code) + " is not in the program");
        for (const QString& file : files){
            QHash<QString, QString> file_words;
            QString error;
            if (!read_dictionary(file, file_words, &error)){
                result.check(false, code + ": " + error);
                read = false;
                continue;
            }
            if (file != built_in_path(code)){
                parts.insert(QFileInfo(file).fileName());
                result.check(!file_words.isEmpty(), code + ": " + file + " has no texts");
            }
            //  A text in two files with two different translations: which
            //  one wins would depend on the order of the files.
            for (auto iter = file_words.begin(); iter != file_words.end(); ++iter){
                const auto before = words.constFind(iter.key());
                if (before != words.constEnd() && before.value() != iter.value()){
                    if (clashes++ < 8){
                        result.check(false,
                            code + ": \"" + iter.key().left(70) + "\" is in " + found_in[iter.key()] +
                            " and in " + file + ", translated differently"
                        );
                    }
                }
                words.insert(iter.key(), iter.value());
                found_in.insert(iter.key(), file);
            }
        }
        result.check(clashes == 0, code + ": " + QString::number(clashes) + " texts translated differently in two files");
        if (!read){
            continue;
        }
        result.check(words.size() >= 20, code + ": only " + QString::number(words.size()) + " texts");
        int problems = 0;
        for (auto iter = words.begin(); iter != words.end(); ++iter){
            const QStringList found = check_translation(iter.key(), iter.value());
            for (const QString& problem : found){
                if (problems++ < 12){
                    result.check(false, code + ": \"" + iter.key().left(70) + "\": " + problem);
                }
            }
        }
        result.check(problems == 0, code + ": " + QString::number(problems) + " translations that change what must stay");

        //  The same texts in every language.
        const QSet<QString> keys = QSet<QString>(words.keyBegin(), words.keyEnd());
        if (reference_code.isEmpty()){
            reference_code = code;
            reference_keys = keys;
            reference_parts = parts;
        }else{
            //  The small files have the same names in every language.
            for (const QString& name : reference_parts - parts){
                result.check_same(may_lag, false, code + ": lang/" + code + "/" + name + " is missing, but " + reference_code + " has it");
            }
            for (const QString& name : parts - reference_parts){
                result.check_same(may_lag, false, code + ": lang/" + code + "/" + name + " has no file of the same name in " + reference_code);
            }
            const QSet<QString> missing = reference_keys - keys;
            const QSet<QString> extra = keys - reference_keys;
            int shown = 0;
            for (const QString& key : missing){
                if (shown++ < 8){
                    result.check_same(may_lag, false, code + ": missing, but " + reference_code + " has it: \"" + key.left(70) + "\"");
                }
            }
            shown = 0;
            for (const QString& key : extra){
                if (shown++ < 8){
                    result.check_same(may_lag, false, code + ": extra, " + reference_code + " does not have it: \"" + key.left(70) + "\"");
                }
            }
            result.check_same(may_lag, missing.isEmpty() && extra.isEmpty(),
                code + ": the texts differ from " + reference_code + " (" + QString::number(missing.size()) +
                " missing, " + QString::number(extra.size()) + " extra)"
            );
        }
        //  The guide of the consoles is in every language, whole.
        {
            int shown = 0;
            int absent = 0;
            for (const QString& text : console_guide_texts()){
                if (!words.contains(text)){
                    absent++;
                    if (shown++ < 8){
                        result.check_same(may_lag, false, code + ": the guide of the consoles: missing \"" + text.left(70) + "\"");
                    }
                }
            }
            result.check_same(may_lag, absent == 0, code + ": " + QString::number(absent) + " texts of the guide of the consoles missing");
        }
        global_logger_command_line().log(
            "Language test: " + code.toStdString() + ": " + std::to_string(words.size()) + " texts.",
            COLOR_BLUE
        );
        all.insert(code, words);
    }

    //  The pages of the guide of the consoles.
    result.check(console_guide_self_test() == 0, "the guide of the consoles");

    //  The filter, on windows.
    for (auto iter = all.begin(); iter != all.end(); ++iter){
        test_filter(result, iter.key(), iter.value());
    }

    //  tr_ui: no language, no change; spaces around a text stay.
    {
        State& s = state();
        const QString sample = all.isEmpty() ? QString() : all.begin().key();
        result.check(tr_ui("Text that no language has") == "Text that no language has", "tr_ui without language");
        if (!sample.isEmpty()){
            const QHash<QString, QString>& words = all[sample];
            QString key;
            for (auto iter = words.begin(); iter != words.end(); ++iter){
                if (iter.key().size() >= 4 && !iter.key().contains('%') && iter.key().trimmed() == iter.key()){
                    key = iter.key();
                    break;
                }
            }
            {
                QWriteLocker lock(&s.lock);
                s.words = words;
                s.code = sample;
            }
            g_active.store(true);
            result.check(tr_ui(" " + key + "\n") == " " + words[key] + "\n", "tr_ui keeps the spaces");
            g_active.store(false);
            {
                QWriteLocker lock(&s.lock);
                s.words.clear();
                s.code = "en";
            }
        }
    }

    //  The words alone, for a copy without a window.
    for (auto iter = all.begin(); iter != all.end(); ++iter){
        const QString text = "The update could not be installed, so the build you had was put back. %1";
        use_language_words(iter.key());
        result.check(current_language_code() == iter.key() && tr_ui(text) == iter.value().value(text, text), iter.key() + ": only the words of it");
        use_language_words("../" + iter.key());
        result.check(current_language_code() == "en" && tr_ui(text) == text, "a language that is not in the list is English");
    }
    use_language_words("en");

    global_logger_command_line().log(
        result.failures == 0 ? "Language test: passed." : "Language test: FAILED.",
        result.failures == 0 ? COLOR_BLUE : COLOR_RED
    );
    return result.failures == 0 ? 0 : 1;
}



}
}
