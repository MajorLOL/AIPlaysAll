/*  AIPlaysAll Settings Search
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <vector>
#include <QAbstractButton>
#include <QComboBox>
#include <QGroupBox>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QScrollArea>
#include <QShortcut>
#include <QStringList>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QVBoxLayout>
#include "Common/Qt/Options/BatchWidget.h"
#include "Common/Qt/Options/ConfigWidget.h"
#include "Common/Qt/Options/GroupWidget.h"
#include "Common/Cpp/Options/KeyboardLayoutOption.h"
#include "CommonFramework/Options/CheckForUpdatesOption.h"
#include "CommonFramework/Options/ResolutionOption.h"
#include "CommonFramework/Options/Environment/SleepSuppressOption.h"
#include "CommonFramework/Options/Environment/ThemeSelectorOption.h"
#include "CommonFramework/Recording/StreamHistoryOption.h"
#include "CommonFramework/AudioPipeline/AudioPipelineOptions.h"
#include "CommonFramework/VideoPipeline/VideoPipelineOptions.h"
#include "CommonFramework/ErrorReports/ErrorReports.h"
#include "CommonFramework/Options/DeviceDropdownAliases.h"
#include "Integrations/DiscordSettingsOption.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include <QHBoxLayout>
#include <QPushButton>
#include <QButtonGroup>
#include "AIPlaysAll_PcAlert.h"
#include "AIPlaysAll_Theme.h"
#include "AIPlaysAll_SaveBackup.h"
#include "AIPlaysAll_SettingsSearch.h"
#include "AIPlaysAll_VideoMessages.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace{

//  Set on a row that the search hid, so it is known from one that the
//  program hid itself.
const char HIDDEN_BY_SEARCH[] = "ppSearchHidden";
//  The group of the settings page a row is in (a number of GROUPS below),
//  and on the list the group that is shown (-1: all).
const char ROW_GROUP[] = "ppSettingsGroup";
const char GROUP_WANTED[] = "ppSettingsGroupWanted";


//  The text a widget shows by itself.
void add_own_text(const QWidget& widget, QString& text){
    if (const QLabel* label = qobject_cast<const QLabel*>(&widget)){
        QString shown = label->text();
        if (label->textFormat() != Qt::PlainText && Qt::mightBeRichText(shown)){
            shown = QTextDocumentFragment::fromHtml(shown).toPlainText();
        }
        text += shown + '\n';
    }else if (const QAbstractButton* button = qobject_cast<const QAbstractButton*>(&widget)){
        QString shown = button->text();
        shown.remove('&');
        text += shown + '\n';
    }else if (const QGroupBox* group = qobject_cast<const QGroupBox*>(&widget)){
        text += group->title() + '\n';
    }else if (const QComboBox* box = qobject_cast<const QComboBox*>(&widget)){
        for (int c = 0; c < box->count(); c++){
            text += box->itemText(c) + '\n';
        }
    }
}

//  The text of a widget and of what is in it that is shown (what the
//  program hid is not searched).
void add_text(const QWidget& widget, QString& text){
    if (widget.isHidden() && !widget.property(HIDDEN_BY_SEARCH).toBool()){
        return;
    }
    add_own_text(widget, text);
    for (const QObject* child : widget.children()){
        if (const QWidget* inner = qobject_cast<const QWidget*>(child)){
            add_text(*inner, text);
        }
    }
}

//  The rows of options in a layout: the widgets of options, looking through
//  the boxes that only hold them.
void collect_rows(QLayout* layout, std::vector<QWidget*>& rows){
    if (layout == nullptr){
        return;
    }
    for (int c = 0; c < layout->count(); c++){
        QLayoutItem* item = layout->itemAt(c);
        if (item == nullptr){
            continue;
        }
        if (QWidget* widget = item->widget()){
            if (dynamic_cast<ConfigWidget*>(widget) != nullptr){
                rows.push_back(widget);
            }else{
                collect_rows(widget->layout(), rows);
            }
        }else{
            collect_rows(item->layout(), rows);
        }
    }
}

//  The text that decides if a row is a match: of an option, all it shows; of
//  a group, its title (what is in it is looked at row by row).
QString row_text(QWidget& row){
    QString text;
    if (dynamic_cast<BatchWidget*>(&row) != nullptr){
        return text;
    }
    if (dynamic_cast<GroupWidget*>(&row) != nullptr){
        if (const QGroupBox* box = row.findChild<QGroupBox*>(QString(), Qt::FindDirectChildrenOnly)){
            text = box->title();
        }
        return text;
    }
    add_text(row, text);
    return text;
}

bool has_all(const QString& folded_text, const QStringList& words){
    for (const QString& word : words){
        if (!folded_text.contains(word)){
            return false;
        }
    }
    return true;
}

void set_hidden(QWidget& row, bool hide){
    if (hide){
        //  Not one that the program hides: that one stays as it is.
        if (!row.isHidden()){
            row.setProperty(HIDDEN_BY_SEARCH, true);
            row.setVisible(false);
        }
    }else if (row.property(HIDDEN_BY_SEARCH).toBool()){
        row.setProperty(HIDDEN_BY_SEARCH, false);
        row.setVisible(true);
    }
}

//  Shows or hides a row and what is in it. "above" is the text of the titles
//  of the groups the row is in (folded), which count as part of its text: in
//  "alpha beta" the first word can be the group and the second the option.
//  Returns how many options are shown in it.
//  "wanted" is the group that is shown (-1: all), "group" the one the row
//  is in when it has none of its own (-1: none, the whole page).
size_t filter_row(QWidget& row, const QStringList& words, const QString& above, int wanted = -1, int group = -1){
    if (row.isHidden() && !row.property(HIDDEN_BY_SEARCH).toBool()){
        return 0;
    }
    std::vector<QWidget*> inner;
    collect_rows(row.layout(), inner);
    const QVariant own = row.property(ROW_GROUP);
    if (own.isValid()){
        group = own.toInt();
    }

    const QString text = above + '\n' + fold_search_text(row_text(row));
    size_t shown = 0;
    if (wanted >= 0 && group >= 0 && group != wanted){
        shown = 0;
    }else if (inner.empty()){
        shown = has_all(text, words) && (wanted < 0 || group == wanted) ? 1 : 0;
    }else{
        for (QWidget* item : inner){
            shown += filter_row(*item, words, text, wanted, group);
        }
    }
    set_hidden(row, shown == 0);
    return shown;
}

}


QString fold_search_text(const QString& text){
    const QString decomposed = text.normalized(QString::NormalizationForm_D);
    QString folded;
    folded.reserve(decomposed.size());
    for (const QChar c : decomposed){
        if (c.category() == QChar::Mark_NonSpacing){
            continue;
        }
        folded += c == QChar(0xa0) ? QChar(' ') : c.toCaseFolded();
    }
    return folded;
}

size_t filter_options(QWidget& list, const QString& text){
    const QStringList words = fold_search_text(text).split(' ', Qt::SkipEmptyParts);
    std::vector<QWidget*> rows;
    collect_rows(list.layout(), rows);
    const QVariant wanted = list.property(GROUP_WANTED);
    size_t shown = 0;
    for (QWidget* row : rows){
        shown += filter_row(*row, words, QString(), wanted.isValid() ? wanted.toInt() : -1);
    }
    return shown;
}


namespace{

//  The groups of the settings page (12 December 2026: one long list of
//  options in Pokémon Automation's look was hard to find one's way in).
//  The text of each is English: the language filter translates it.
const char* const GROUPS[] = {
    "Start and setup", "While running", "Watch page", "Updates and files", "Look", "Discord", "Advanced",
};
constexpr int ADVANCED = 6;

int group_of(const ConfigOption& option){
    GlobalSettings& s = GlobalSettings::instance();
    const ConfigOption* const start[] = {
        &s.LANGUAGE, &s.GAME_CONSOLE, &s.MOBILE_HOST, &s.MOBILE_PORT, &s.WIIU_HOST, &s.VITA_HOST,
        &s.N3DS_HOST, &s.N3DS_LIVE_PICTURE, &s.SYSBOT_HOST, &s.OPEN_SETUP_BUTTON, &s.ASK_LANGUAGE, &s.ASK_SETUP,
        &s.ASK_GAME, &s.ASK_PROGRAM, &s.PLAY_INTRO,
    };
    const ConfigOption* const running[] = {
        &s.KEEP_SCREEN_ON, s.PC_ALERTS.get(), &VIDEO_MESSAGES(), &s.WAIT_TIMES, &s.LET_GO_AFTER_STOP, &s.RESUME_AFTER_RESTART, &s.START_WITH_WINDOWS, s.SLEEP_SUPPRESS.get(), s.KEYBOARD_CONTROLS_LAYOUT.get(),
        s.DEVICE_ALIASES.get(), s.STREAM_HISTORY.get(),
    };
    const ConfigOption* const watch[] = {
        &s.WATCH_PAGE, &s.WATCH_HOME_NETWORK, &s.WATCH_PORT, &s.WATCH_TOKEN, &s.WATCH_PASSWORD,
    };
    const ConfigOption* const files[] = {
        s.CHECK_FOR_UPDATES.get(), &s.OPEN_BASE_FOLDER_BUTTON, &s.STATS_FILE, s.SAVE_BACKUPS.get(), &s.TEMP_FOLDER,
        &s.OCR_LIBRARY, &s.OCR_WARNING, &s.RESOURCE_DOWNLOAD_TABLE, &s.DOWNLOAD_ERROR,
    };
    const ConfigOption* const look[] = {
        s.THEME.get(), &s.WALLPAPER, s.WINDOW_SIZE.get(), s.LOG_WINDOW_SIZE.get(),
        &s.LOG_WINDOW_STARTUP, &s.LOG_WINDOW_LEVEL,
    };
    const ConfigOption* const discord[] = {
        &s.m_discord_settings, &s.RICH_PRESENCE, &s.ALL_STATS, s.DISCORD.get(),
    };
    const auto in = [&option](const auto& list){
        for (const ConfigOption* item : list){
            if (item == &option){
                return true;
            }
        }
        return false;
    };
    if (in(start)){
        return 0;
    }
    if (in(running)){
        return 1;
    }
    if (in(watch)){
        return 2;
    }
    if (in(files)){
        return 3;
    }
    if (in(look)){
        return 4;
    }
    if (in(discord)){
        return 5;
    }
    return ADVANCED;
}

//  The rows of the settings page get their group; false when "list" is not
//  that page (no row of the language in it).
bool tag_settings_rows(QWidget& list){
    const ConfigOption* language = &GlobalSettings::instance().LANGUAGE;
    std::vector<QWidget*> top;
    collect_rows(list.layout(), top);
    bool found = false;
    for (QWidget* outer : top){
        std::vector<QWidget*> rows;
        collect_rows(outer->layout(), rows);
        bool page = false;
        for (QWidget* row : rows){
            const ConfigWidget* widget = dynamic_cast<const ConfigWidget*>(row);
            if (widget != nullptr && &widget->option() == language){
                page = true;
                break;
            }
        }
        if (!page){
            continue;
        }
        found = true;
        for (QWidget* row : rows){
            const ConfigWidget* widget = dynamic_cast<const ConfigWidget*>(row);
            row->setProperty(ROW_GROUP, widget != nullptr ? group_of(widget->option()) : ADVANCED);
        }
    }
    return found;
}

}

QLineEdit* add_options_search(QWidget& panel){
    QScrollArea* scroll = panel.findChild<QScrollArea*>("backgroundScrollArea");
    QVBoxLayout* layout = qobject_cast<QVBoxLayout*>(panel.layout());
    if (scroll == nullptr || layout == nullptr || scroll->widget() == nullptr){
        return nullptr;
    }
    const int at = layout->indexOf(scroll);
    if (at < 0){
        return nullptr;
    }

    //  The texts are English here; the language filter of the program
    //  translates them, also when the language is changed.
    QLineEdit* search = new QLineEdit(&panel);
    search->setObjectName("ppOptionsSearch");
    search->setPlaceholderText("Search the settings");
    search->setClearButtonEnabled(true);
    layout->insertWidget(at, search);

    QLabel* none = new QLabel("No setting has these words.", &panel);
    none->setObjectName("ppOptionsSearchNone");
    none->setContentsMargins(6, 4, 6, 4);
    none->setVisible(false);
    layout->insertWidget(at + 1, none);

    QWidget* list = scroll->widget();
    QObject::connect(search, &QLineEdit::textChanged, none, [list, none](const QString& text){
        const size_t shown = filter_options(*list, text);
        none->setVisible(shown == 0 && !text.trimmed().isEmpty());
    });

    //  The settings page: its groups as a row of buttons above the search
    //  ("All" first), each showing only its own options.
    if (tag_settings_rows(*list)){
        QWidget* bar = new QWidget(&panel);
        bar->setObjectName("ppSettingsGroups");
        QHBoxLayout* row = new QHBoxLayout(bar);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(6);
        QButtonGroup* buttons = new QButtonGroup(bar);
        buttons->setExclusive(true);
        for (int c = -1; c < (int)std::size(GROUPS); c++){
            QPushButton* button = new QPushButton(c < 0 ? QString("All") : QString(GROUPS[c]), bar);
            button->setObjectName("ppSettingsGroup");
            button->setCheckable(true);
            button->setChecked(c < 0);
            button->setCursor(Qt::PointingHandCursor);
            buttons->addButton(button, c);
            row->addWidget(button);
        }
        row->addStretch(1);
        //  Round, in the colors of the theme; the chosen one filled.
        const ThemeColors& colors = theme_colors();
        bar->setStyleSheet(QString(
            "QPushButton#ppSettingsGroup{border:1px solid %1;border-radius:14px;padding:5px 14px;"
            "background:transparent;color:%2;font-size:10pt;}"
            "QPushButton#ppSettingsGroup:hover{border-color:%3;}"
            "QPushButton#ppSettingsGroup:checked{background:%3;border-color:%3;color:%4;font-weight:600;}"
        ).arg(colors.line.name(), colors.text.name(), colors.accent.name(), colors.accent_text.name()));
        QObject::connect(buttons, &QButtonGroup::idClicked, search, [list, search, none](int id){
            list->setProperty(GROUP_WANTED, id);
            const size_t shown = filter_options(*list, search->text());
            none->setVisible(shown == 0 && !search->text().trimmed().isEmpty());
        });
        layout->insertWidget(at, bar);
    }
    new QShortcut(QKeySequence::Find, &panel, [search]{
        search->setFocus();
        search->selectAll();
    });
    return search;
}


}
}
