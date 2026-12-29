/*  AIPlaysAll Assistant: Panel
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <utility>
#include <QAbstractTextDocumentLayout>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDesktopServices>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFontDatabase>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWheelEvent>
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "AIPlaysAll/AIPlaysAll_Panel.h"
#include "AIPlaysAll/AIPlaysAll_Theme.h"
#include "CommonFramework/Logging/Logger.h"
#include "Assistant_Panel.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


namespace{

const char* const KEY_HELP_URL = "https://platform.claude.com/docs/en/get-api-key";
const char* const WORKSPACES_URL = "https://platform.claude.com/settings/workspaces";
const char* const CONSOLE_URL = "https://platform.claude.com/";
const char* const BILLING_URL = "https://platform.claude.com/settings/billing";
const char* const KEYS_URL = "https://platform.claude.com/settings/keys";
const char* const SPEND_LIMITS_URL = "https://platform.claude.com/settings/spend-limits";
const char* const OLLAMA_ANTHROPIC_URL = "https://docs.ollama.com/api/anthropic-compatibility";
const char* const OPENAI_BILLING_URL = "https://platform.openai.com/settings/organization/billing/overview";
const char* const OPENAI_KEYS_URL = "https://platform.openai.com/api-keys";
const char* const OPENAI_DATA_URL = "https://developers.openai.com/api/docs/guides/your-data";
const char* const OPENROUTER_CREDITS_URL = "https://openrouter.ai/settings/credits";
const char* const OPENROUTER_KEYS_URL = "https://openrouter.ai/settings/keys";
const char* const OPENROUTER_PRIVACY_URL = "https://openrouter.ai/settings/privacy";
const char* const LMSTUDIO_ANTHROPIC_URL = "https://lmstudio.ai/docs/developer/anthropic-compat";
const char* const TOKEN_HELP_URL = "https://github.com/settings/personal-access-tokens/new";

//  The marks in front of a tool's line: at work, done, failed.
const QString MARK_BUSY = QString::fromUtf8("\xe2\x80\xa2");        //  a bullet
const QString MARK_DONE = QString::fromUtf8("\xe2\x9c\x93");        //  a check mark
const QString MARK_FAILED = QString::fromUtf8("\xc3\x97");          //  a multiplication sign


//  The Markdown a text view shows, kept as a property of the view.
const char* const MARKDOWN_PROPERTY = "ppMarkdown";

//  A text view as high as its text: it never scrolls itself, the
//  conversation around it does.
class TextView : public QTextBrowser{
public:
    explicit TextView(QWidget* parent)
        : QTextBrowser(parent)
    {
        setObjectName("ppAssistantText");
        setFrameShape(QFrame::NoFrame);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        setOpenExternalLinks(true);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        viewport()->setAutoFillBackground(false);
        document()->setDocumentMargin(0);
        //  A list's items a little in from the text, not far.
        document()->setIndentWidth(16);
        //  Text to read: a size larger than the labels around it.
        QFont larger = font();
        if (larger.pointSizeF() > 0){
            larger.setPointSizeF(larger.pointSizeF() + 1.0);
            setFont(larger);
        }
        setFixedHeight(fontMetrics().lineSpacing());
    }

    //  As high as the text is at the width the view has.
    void fit(){
        const int width = viewport()->width();
        if (width <= 0){
            return;
        }
        document()->setTextWidth(width);
        const int height = std::max(
            (int)std::ceil(document()->size().height()) + 1, fontMetrics().lineSpacing()
        );
        if (height != m_height){
            m_height = height;
            setFixedHeight(height);
        }
    }

    //  How wide the text would be on lines of its own, without wrapping.
    int ideal_width(){
        document()->setTextWidth(-1);
        const int width = (int)std::ceil(document()->idealWidth()) + 2;
        fit();
        return width;
    }

protected:
    virtual void resizeEvent(QResizeEvent* event) override{
        QTextBrowser::resizeEvent(event);
        fit();
    }
    //  The wheel scrolls the conversation, not this view.
    virtual void wheelEvent(QWheelEvent* event) override{
        event->ignore();
    }

private:
    int m_height = -1;
};


//  What the user wrote: a bubble at the right, as wide as its text and no
//  wider than the row allows.
class BubbleRow : public QWidget{
public:
    BubbleRow(QWidget* parent, const QString& text)
        : QWidget(parent)
    {
        QHBoxLayout* layout = new QHBoxLayout(this);
        layout->setContentsMargins(LEFT_ROOM, 0, 0, 0);
        layout->setSpacing(0);
        layout->addStretch(1);
        m_bubble = new QFrame(this);
        m_bubble->setObjectName("ppUserBubble");
        QVBoxLayout* inner = new QVBoxLayout(m_bubble);
        inner->setContentsMargins(PADDING, 8, PADDING, 8);
        m_view = new TextView(m_bubble);
        m_view->setPlainText(text);
        inner->addWidget(m_view);
        layout->addWidget(m_bubble);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

protected:
    virtual void resizeEvent(QResizeEvent* event) override{
        QWidget::resizeEvent(event);
        const int room = width() - LEFT_ROOM;
        if (room <= 2 * PADDING){
            return;
        }
        const int wanted = m_view->ideal_width() + 2 * PADDING;
        const int bubble = std::min(wanted, room);
        if (bubble != m_bubble->width()){
            m_bubble->setFixedWidth(bubble);
        }
    }

private:
    static constexpr int LEFT_ROOM = 44;
    static constexpr int PADDING = 12;
    QFrame* m_bubble;
    TextView* m_view;
};


//  The lines of a change in colors: taken out, put in, where.
class DiffColors : public QSyntaxHighlighter{
public:
    explicit DiffColors(QTextDocument* document)
        : QSyntaxHighlighter(document)
    {}

protected:
    virtual void highlightBlock(const QString& text) override{
        const ThemeColors& theme = theme_colors();
        QTextCharFormat format;
        if (text.startsWith("=== ")){
            format.setForeground(theme.text);
            format.setFontWeight(QFont::Bold);
        }else if (text.startsWith("@@")){
            format.setForeground(theme.muted);
        }else if (text.startsWith('+')){
            format.setForeground(theme.ok);
        }else if (text.startsWith('-')){
            format.setForeground(theme.danger);
        }else{
            return;
        }
        setFormat(0, (int)text.size(), format);
    }
};


QLabel* make_label(QWidget* parent, const char* object_name, const QString& text){
    QLabel* label = new QLabel(text, parent);
    label->setObjectName(object_name);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    return label;
}

QPushButton* make_button(QWidget* parent, const char* object_name, const QString& text){
    QPushButton* button = new QPushButton(text, parent);
    button->setObjectName(object_name);
    button->setCursor(Qt::PointingHandCursor);
    return button;
}

//  A link under a text, opened in the browser. Its text is in the language of
//  the program (the filter of the language cannot see it inside the link).
QLabel* make_link(QWidget* parent, const QString& text, const char* url){
    QLabel* label = new QLabel(parent);
    label->setObjectName("ppAssistantLink");
    label->setTextFormat(Qt::RichText);
    const QString address = QString::fromLatin1(url);
    const auto show = [label, text, address]{
        label->setText("<a href=\"" + address + "\">" + tr_ui(text).toHtmlEscaped() + "</a>");
    };
    show();
    on_language_changed(label, show);
    label->setOpenExternalLinks(true);
    label->setToolTip(address);
    return label;
}

//  Under what a test of an AI found.
QString test_verdict(bool ok){
    return ok
        ? tr_ui("It works: this AI can do all that AIPlaysAll asks of it.")
        : tr_ui("Not everything works with this model: see above.");
}

QString first_line(const QString& text, int length){
    QString line = text.section('\n', 0, 0).simplified();
    if (line.size() > length){
        line = line.left(length - 3) + "...";
    }
    return line;
}

}



void show_markdown(QTextBrowser& view, const QString& markdown){
    const ThemeColors& theme = theme_colors();
    //  Kept with the view: the backgrounds below are the theme's of this
    //  moment, and are made again when the theme changes.
    view.setProperty(MARKDOWN_PROPERTY, markdown);
    QTextDocument* document = view.document();
    document->setMarkdown(markdown, QTextDocument::MarkdownDialectGitHub);

    const QFont base = view.font();
    const qreal base_size = base.pointSizeF() > 0 ? base.pointSizeF() : 9.0;
    QTextCursor cursor(document);
    cursor.beginEditBlock();
    for (QTextBlock block = document->begin(); block.isValid(); block = block.next()){
        QTextBlockFormat format = block.blockFormat();
        const int heading = format.headingLevel();
        const bool code =
            format.hasProperty(QTextFormat::BlockCodeFence) || format.hasProperty(QTextFormat::BlockCodeLanguage);
        cursor.setPosition(block.position());
        if (heading > 0){
            //  A heading of an answer is a line in bold, not a title.
            cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            QTextCharFormat characters;
            characters.setProperty(QTextFormat::FontSizeAdjustment, 0);
            characters.setFontPointSize(base_size * (heading <= 2 ? 1.12 : 1.0));
            characters.setFontWeight(QFont::DemiBold);
            cursor.mergeCharFormat(characters);
            format.setTopMargin(heading <= 2 ? 12 : 8);
            format.setBottomMargin(4);
            cursor.setBlockFormat(format);
        }else if (code){
            //  On its own background, and wrapped where a line is longer
            //  than the panel is wide: nothing of it is out of sight.
            format.setBackground(theme.dark ? theme.field : theme.surface_alt);
            format.setLeftMargin(8);
            format.setRightMargin(8);
            format.setNonBreakableLines(false);
            cursor.setBlockFormat(format);
        }else{
            //  Room between paragraphs, less between the items of a list.
            if (block.textList() == nullptr){
                format.setBottomMargin(7);
            }else{
                format.setTopMargin(2);
                format.setBottomMargin(2);
            }
            cursor.setBlockFormat(format);
            //  Code inside a line.
            for (QTextBlock::iterator part = block.begin(); !part.atEnd(); ++part){
                const QTextFragment fragment = part.fragment();
                if (!fragment.isValid() || !fragment.charFormat().fontFixedPitch()){
                    continue;
                }
                QTextCursor range(document);
                range.setPosition(fragment.position());
                range.setPosition(fragment.position() + fragment.length(), QTextCursor::KeepAnchor);
                QTextCharFormat characters;
                characters.setBackground(theme.surface_alt);
                range.mergeCharFormat(characters);
            }
        }
    }
    cursor.endEditBlock();
}


void show_changes_window(QWidget* parent, const QString& diff){
    //  In the panel of the main window, like the other panels; a window of its
    //  own only where there is no panel.
    PanelOverlay* panel = PanelOverlay::of(parent);
    QWidget* window = nullptr;
    QDialog* dialog = nullptr;
    if (panel != nullptr){
        window = new QWidget(panel);
    }else{
        dialog = new QDialog(parent);
        dialog->setAttribute(Qt::WA_DeleteOnClose, true);
        dialog->setWindowTitle(tr_ui("Changes of this conversation"));
        dialog->resize(900, 640);
        window = dialog;
    }
    QVBoxLayout* layout = new QVBoxLayout(window);
    if (panel != nullptr){
        layout->setContentsMargins(0, 0, 0, 0);
    }
    QLabel* lead = new QLabel(
        "The lines taken out (-) and put in (+), with a few lines around them. Nothing of this is on GitHub "
        "until you approve the commit.", window
    );
    lead->setObjectName("ppMuted");
    lead->setWordWrap(true);
    layout->addWidget(lead);
    QPlainTextEdit* text = new QPlainTextEdit(window);
    text->setObjectName("ppAssistantDiff");
    text->setReadOnly(true);
    text->setLineWrapMode(QPlainTextEdit::NoWrap);
    text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    new DiffColors(text->document());
    text->setPlainText(diff.isEmpty() ? QString("No changes.") : diff);
    layout->addWidget(text, 1);
    QHBoxLayout* buttons = new QHBoxLayout();
    buttons->addStretch(1);
    QPushButton* close = make_button(window, "ppSecondary", "Close");
    buttons->addWidget(close);
    layout->addLayout(buttons);
    if (panel != nullptr){
        QPointer<PanelOverlay> panel_pointer(panel);
        QObject::connect(close, &QPushButton::clicked, window, [panel_pointer]{
            if (panel_pointer != nullptr){
                panel_pointer->hide_panel();
            }
        });
        PanelOverlay::Options options;
        options.wide = true;
        options.own = true;
        panel->show_panel(tr_ui("Changes of this conversation"), window, options);
        if (panel->content() != window){
            delete window;
        }
        return;
    }
    QObject::connect(close, &QPushButton::clicked, dialog, &QDialog::close);
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}



//  A box in the conversation with a title, a text and buttons: a question
//  to the user, a commit, something that went wrong.
class Panel::Card : public QFrame{
public:
    Card(QWidget* parent, const QString& kind, const QString& title, const QString& text)
        : QFrame(parent)
    {
        setObjectName("ppCard");
        setProperty("kind", kind);
        //  As high as its text needs at the width it gets.
        QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
        QVBoxLayout* layout = new QVBoxLayout(this);
        layout->setContentsMargins(12, 10, 12, 10);
        layout->setSpacing(6);
        if (!title.isEmpty()){
            QLabel* title_label = make_label(this, "ppCardTitle", title);
            QFont bold = title_label->font();
            bold.setBold(true);
            title_label->setFont(bold);
            layout->addWidget(title_label);
        }
        if (!text.isEmpty()){
            QLabel* text_label = make_label(this, "ppCardText", text);
            text_label->setTextInteractionFlags(Qt::TextSelectableByMouse);
            layout->addWidget(text_label);
        }
        m_buttons = new QWidget(this);
        m_button_row = new QHBoxLayout(m_buttons);
        m_button_row->setContentsMargins(0, 2, 0, 0);
        m_button_row->setSpacing(8);
        m_button_row->addStretch(1);
        m_buttons->setVisible(false);
        layout->addWidget(m_buttons);
        m_outcome = make_label(this, "ppCardText", QString());
        m_outcome->setVisible(false);
        layout->addWidget(m_outcome);
    }

    QPushButton* add_button(const QString& label, bool primary, std::function<void()> action){
        QPushButton* button = make_button(m_buttons, primary ? "ppPrimary" : "ppSecondary", label);
        m_button_row->insertWidget(m_button_row->count() - 1, button);
        m_buttons->setVisible(true);
        QObject::connect(button, &QPushButton::clicked, this, [action](bool){
            if (action){
                action();
            }
        });
        return button;
    }

    //  The question is answered: no buttons any more, and what came of it.
    void resolve(const QString& outcome){
        m_resolved = true;
        m_buttons->setVisible(false);
        m_outcome->setText(outcome);
        m_outcome->setVisible(!outcome.isEmpty());
    }
    bool resolved() const{ return m_resolved; }

    //  Called when the card is closed without the user's answer.
    std::function<void()> on_dismiss;

private:
    QWidget* m_buttons;
    QHBoxLayout* m_button_row;
    QLabel* m_outcome;
    bool m_resolved = false;
};



Panel::Panel(QWidget& parent, Service& service)
    : QWidget(&parent)
    , m_service(service)
    , m_alive(std::make_shared<bool>(true))
{
    setObjectName("ppAssistant");
    setAttribute(Qt::WA_StyledBackground, true);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(1, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(make_header());

    //  A program that runs in the main window, while it runs.
    m_run_line = new QLabel(this);
    m_run_line->setObjectName("ppAssistantRun");
    m_run_line->setWordWrap(true);
    m_run_line->setStyleSheet(
        "QLabel#ppAssistantRun{background: rgba(76, 141, 255, 46); border-left: 3px solid #4C8DFF; "
        "padding: 6px 10px; margin: 0px 8px 4px 8px; font-weight: 600;}"
    );
    m_run_line->hide();
    layout->addWidget(m_run_line);

    m_pages = new QStackedWidget(this);
    m_pages->addWidget(make_chat_page());
    m_pages->addWidget(make_connect_page());
    m_pages->addWidget(make_settings_page());
    layout->addWidget(m_pages, 1);

    m_render_timer = new QTimer(this);
    m_render_timer->setSingleShot(true);
    m_render_timer->setInterval(60);
    connect(m_render_timer, &QTimer::timeout, this, [this]{
        render_answer();
    });

    connect_agent();
    refresh_models();
    refresh_meter();
    refresh_send_button();
    refresh_empty_state();
    show_start_page();

    //  A key saved elsewhere in the program: the panel goes on from "connect" by
    //  itself.
    QTimer* key_watch = new QTimer(this);
    key_watch->setInterval(1000);
    connect(key_watch, &QTimer::timeout, this, [this]{
        if (page() == Page::CONNECT && m_service.has_ai(AiUse::CHAT)){
            show_start_page();
            refresh_settings_page();
        }
    });
    key_watch->start();

    //  The texts that are put together here, again in the new language.
    on_language_changed(this, [this]{
        refresh_settings_page();
        refresh_meter();
    });
}

void Panel::set_program_state(bool running, const QString& text){
    if (!running){
        m_run_line->hide();
        m_run_line->clear();
        return;
    }
    const QString shown = QString(QChar(0x25B6)) + "  " + (text.isEmpty() ? tr_ui("Running") : text);
    if (m_run_line->text() != shown){
        m_run_line->setText(shown);
    }
    if (m_run_line->isHidden()){
        m_run_line->show();
    }
}

QString Panel::program_state_text() const{
    return m_run_line->isHidden() ? QString() : m_run_line->text();
}

Panel::~Panel(){
    *m_alive = false;
    //  The service outlives the panel: it must not call into it any more.
    m_service.agent().set_events(Agent::Events());
    m_service.on_commit = nullptr;
    m_service.on_show_changes = nullptr;
    m_service.on_watch = nullptr;
    m_service.on_sign_in_ended = nullptr;
}

QWidget* Panel::make_header(){
    QWidget* header = new QWidget(this);
    header->setObjectName("ppAssistantHeader");
    QHBoxLayout* layout = new QHBoxLayout(header);
    layout->setContentsMargins(14, 8, 8, 6);
    layout->setSpacing(2);

    QLabel* title = new QLabel("AI Assistant", header);
    title->setObjectName("ppAssistantTitle");
    title->setFont(display_font(26));
    layout->addWidget(title);
    layout->addStretch(1);

    m_new_chat = make_button(header, "ppGhost", "New chat");
    m_new_chat->setToolTip("Start a new conversation. A new one costs fewer tokens than a long one.");
    layout->addWidget(m_new_chat);
    connect(m_new_chat, &QPushButton::clicked, this, [this](bool){
        start_new_chat();
    });

    m_settings_button = make_button(header, "ppGhost", "Settings");
    m_settings_button->setToolTip("The API key, the model, and the repository the AI works on");
    layout->addWidget(m_settings_button);
    //  Settings only opens the settings; it does not switch back and forth.
    //  Pressed again on the settings, it used to jump to the chat or the
    //  "Connect Claude" page, which looks almost the same, so the text
    //  seemed to jump. Back to the chat is the link at the top of the page.
    //  The button stays lit while the settings are open.
    m_settings_button->setCheckable(true);
    connect(m_settings_button, &QPushButton::clicked, this, [this](bool){
        show_page(Page::SETTINGS);
    });

    QPushButton* close = make_button(header, "ppGhost", QString::fromUtf8("\xc3\x97"));
    close->setToolTip("Close this panel. The conversation stays.");
    close->setAccessibleName("Close the panel");
    close->setFixedWidth(30);
    layout->addWidget(close);
    connect(close, &QPushButton::clicked, this, [this](bool){
        if (on_close){
            on_close();
        }
    });
    return header;
}

QWidget* Panel::make_chat_page(){
    QWidget* page = new QWidget(this);
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_scroll = new QScrollArea(page);
    m_scroll->setObjectName("ppAssistantScroll");
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->viewport()->setAutoFillBackground(false);
    m_rows_widget = new QWidget(m_scroll);
    m_rows_widget->setObjectName("ppAssistantRows");
    m_scroll->setWidget(m_rows_widget);
    m_rows_widget->setAutoFillBackground(false);
    m_rows = new QVBoxLayout(m_rows_widget);
    m_rows->setContentsMargins(14, 6, 14, 10);
    m_rows->setSpacing(8);
    m_rows->addStretch(1);
    layout->addWidget(m_scroll, 1);
    //  The conversation stays at its end while it grows (and when the
    //  window changes size), unless the user scrolled up to read.
    {
        QScrollBar* bar = m_scroll->verticalScrollBar();
        connect(bar, &QScrollBar::rangeChanged, this, [this, bar](int, int maximum){
            if (m_at_end){
                bar->setValue(maximum);
            }
        });
        connect(bar, &QScrollBar::valueChanged, this, [this, bar](int value){
            m_at_end = value >= bar->maximum() - 24;
        });
    }

    //  Before the first message: what to ask.
    {
        m_empty = new QWidget(m_rows_widget);
        QVBoxLayout* empty = new QVBoxLayout(m_empty);
        empty->setContentsMargins(0, 18, 0, 0);
        empty->setSpacing(8);
        QLabel* heading = new QLabel("Ask about a program", m_empty);
        heading->setObjectName("ppAssistantTitle");
        heading->setFont(display_font(30));
        heading->setWordWrap(true);
        empty->addWidget(heading);
        empty->addWidget(make_label(
            m_empty, "ppMuted",
            "What it does, why a run went wrong, or something to build or fix. The AI looks things up in "
            "the program, its log and its source."
        ));
        empty->addSpacing(6);
        struct Suggestion{
            const char* text;
            bool send;
        };
        const Suggestion SUGGESTIONS[] = {
            {"What does the open program do, and what do its options mean?", true},
            {"Why did the last run stop? Look at the log.", true},
            {"I want to change a program: ", false},
        };
        for (const Suggestion& suggestion : SUGGESTIONS){
            const QString text = QString::fromLatin1(suggestion.text);
            QPushButton* button = make_button(
                m_empty, "ppSuggestion", suggestion.send ? text : text.trimmed().chopped(1) + QString::fromUtf8("\xe2\x80\xa6")
            );
            const bool send_now = suggestion.send;
            connect(button, &QPushButton::clicked, this, [this, text, send_now](bool){
                if (send_now){
                    send(text);
                }else{
                    set_input(text);
                    focus_input();
                }
            });
            empty->addWidget(button);
        }
        empty->addSpacing(6);
        m_where_it_goes = make_label(m_empty, "ppAssistantSmall", QString());
        empty->addWidget(m_where_it_goes);
        m_rows->insertWidget(0, m_empty);
    }

    //  What is being waited for.
    m_status = make_label(page, "ppAssistantStatus", QString());
    m_status->setContentsMargins(16, 0, 14, 4);
    m_status->setVisible(false);
    layout->addWidget(m_status);

    //  The box to write in.
    QWidget* composer = new QWidget(page);
    QVBoxLayout* composer_layout = new QVBoxLayout(composer);
    composer_layout->setContentsMargins(12, 4, 12, 10);
    composer_layout->setSpacing(6);
    m_input = new QPlainTextEdit(composer);
    m_input->setObjectName("ppAssistantInput");
    m_input->setPlaceholderText("Ask a question, or say what to build or fix");
    m_input->setAccessibleName("Message to the AI");
    m_input->setTabChangesFocus(true);
    m_input->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_input->installEventFilter(this);
    composer_layout->addWidget(m_input);
    const auto fit_input = [this]{
        //  One line high, up to six: more than that scrolls.
        const int lines = std::clamp((int)m_input->document()->size().height(), 1, 6);
        m_input->setFixedHeight(lines * m_input->fontMetrics().lineSpacing() + 26);
    };
    connect(m_input, &QPlainTextEdit::textChanged, this, [this, fit_input]{
        fit_input();
        refresh_send_button();
    });
    fit_input();

    QHBoxLayout* bottom = new QHBoxLayout();
    bottom->setContentsMargins(0, 0, 0, 0);
    bottom->setSpacing(8);
    m_model = new QComboBox(composer);
    m_model->setObjectName("ppAssistantModel");
    m_model->setAccessibleName("Model");
    m_model->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    bottom->addWidget(m_model);
    connect(m_model, &QComboBox::activated, this, [this](int index){
        const QString model = m_model->itemData(index).toString();
        if (model.isEmpty() || model == m_service.settings().chat_model){
            return;
        }
        m_service.settings().chat_model = model;
        m_service.save_settings();
        refresh_models();
    });
    m_meter = new QLabel(composer);
    m_meter->setObjectName("ppAssistantSmall");
    m_meter->setTextFormat(Qt::PlainText);
    m_meter->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    bottom->addWidget(m_meter, 1);
    m_send = make_button(composer, "ppPrimary", "Send");
    m_send->setMinimumWidth(72);
    bottom->addWidget(m_send);
    connect(m_send, &QPushButton::clicked, this, [this](bool){
        if (m_service.agent().busy()){
            m_service.agent().stop();
        }else{
            send_from_input();
        }
    });
    composer_layout->addLayout(bottom);
    m_plan_row = new QWidget(composer);
    m_plan_row->setAutoFillBackground(false);
    {
        QHBoxLayout* plan = new QHBoxLayout(m_plan_row);
        plan->setContentsMargins(0, 0, 0, 0);
        plan->setSpacing(8);
        QLabel* using_plan = new QLabel("Using ChatGPT plan", m_plan_row);
        using_plan->setObjectName("ppAssistantSmall");
        plan->addWidget(using_plan);
        plan->addWidget(make_link(m_plan_row, "Manage usage", CHATGPT_USAGE_URL));
        plan->addStretch(1);
    }
    m_plan_row->setVisible(false);
    composer_layout->addWidget(m_plan_row);
    layout->addWidget(composer);
    return page;
}

QWidget* Panel::make_connect_page(){
    //  It scrolls: with the steps to a key it is longer than a low window.
    QScrollArea* scroll = new QScrollArea(this);
    scroll->setObjectName("ppAssistantFormScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);
    QWidget* page = new QWidget(scroll);
    page->setObjectName("ppAssistantForm");
    scroll->setWidget(page);
    page->setAutoFillBackground(false);
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(16, 22, 16, 16);
    layout->setSpacing(10);

    QLabel* heading = new QLabel("Connect an AI", page);
    heading->setObjectName("ppAssistantTitle");
    heading->setFont(display_font(30));
    layout->addWidget(heading);
    layout->addWidget(make_label(
        page, "ppCardText",
        "Ask about the programs here, have one built or fixed, or let the AI play. It runs on your own "
        "Claude API key, billed to you by Anthropic for what it uses."
    ));
    layout->addWidget(make_label(
        page, "ppCardText",
        "What you write, and what the AI looks up for its answers (lines of the log, source files, pictures "
        "of the game while it plays), goes to Anthropic. Nothing is sent before you add a key."
    ));

    //  The way to a key, step by step, each with the page of the Console it
    //  happens on. The Console's own words (buttons, menus) stay in English:
    //  the Console is in English.
    layout->addSpacing(6);
    {
        QLabel* title = make_label(page, "ppCardTitle", "Get a key, step by step");
        QFont bold = title->font();
        bold.setBold(true);
        title->setFont(bold);
        layout->addWidget(title);
    }
    struct Step{
        const char* text;
        const char* link_text;
        const char* url;
    };
    const Step steps[] = {
        {
            "Make an account in the Claude Console, Anthropic's site for the API (the old address "
            "console.anthropic.com leads there too). A Claude Pro or Max subscription does not count: the API "
            "is paid for apart.",
            "Open the Claude Console", CONSOLE_URL
        },
        {
            "Add credit: Settings, Billing, then buy credits. The API is paid in advance; AIPlaysAll uses only "
            "what you put in.",
            "Billing, in the Claude Console", BILLING_URL
        },
        {
            "Make a workspace of its own, for example \"AIPlaysAll\": Settings, Workspaces, Create workspace. Its "
            "costs and limits are then apart from the rest.",
            "Workspaces, in the Claude Console", WORKSPACES_URL
        },
        {
            "Make the key: Settings, API keys, Create key. If the Console asks where your code runs, choose "
            "\"Somewhere else\" (use an API key). Give the key a name and set its workspace (Scope) to AIPlaysAll.",
            "API keys, in the Claude Console", KEYS_URL
        },
        {
            "Copy the key: it starts with sk-ant-. The Console shows it only once; lost it, make a new one.",
            nullptr, nullptr
        },
        {
            "Paste the key in the box below and press \"Test the key\": AIPlaysAll asks the API which models "
            "the key can use, which costs nothing. It keeps the key when it works.",
            nullptr, nullptr
        },
        {
            "If you like, set a monthly spend limit: Settings, Limits, Workspace limits, choose AIPlaysAll, "
            "then Set limit. The AI stops when the limit is reached.",
            "Spend limits, in the Claude Console", SPEND_LIMITS_URL
        },
    };
    int number = 0;
    for (const Step& step : steps){
        number++;
        QHBoxLayout* row = new QHBoxLayout();
        row->setSpacing(8);
        QLabel* digit = make_label(page, "ppCardTitle", QString::number(number) + ".");
        digit->setWordWrap(false);
        digit->setAlignment(Qt::AlignRight | Qt::AlignTop);
        digit->setMinimumWidth(digit->fontMetrics().horizontalAdvance("00."));
        row->addWidget(digit, 0, Qt::AlignTop);
        QVBoxLayout* body = new QVBoxLayout();
        body->setSpacing(2);
        body->addWidget(make_label(page, "ppCardText", step.text));
        if (step.url != nullptr){
            body->addWidget(make_link(page, step.link_text, step.url));
        }
        row->addLayout(body, 1);
        layout->addLayout(row);
    }
    layout->addSpacing(6);

    QLabel* field_label = make_label(page, "ppCardTitle", "API key");
    layout->addWidget(field_label);
    m_key_field = new QLineEdit(page);
    m_key_field->setObjectName("ppAssistantField");
    m_key_field->setEchoMode(QLineEdit::Password);
    m_key_field->setPlaceholderText("sk-ant-...");
    m_key_field->setAccessibleName("Claude API key");
    layout->addWidget(m_key_field);
    m_key_error = make_label(page, "ppAssistantProblem", QString());
    m_key_error->setVisible(false);
    layout->addWidget(m_key_error);
    layout->addWidget(make_remember_box(page));
    layout->addWidget(make_passphrase_box(page));
    QHBoxLayout* buttons = new QHBoxLayout();
    buttons->setSpacing(8);
    QPushButton* test = make_button(page, "ppPrimary", "Test the key");
    test->setToolTip("Asks the Claude API which models the key can use. Costs nothing.");
    QPushButton* save = make_button(page, "ppSecondary", "Save the key");
    buttons->addWidget(test);
    buttons->addWidget(save);
    buttons->addStretch(1);
    layout->addLayout(buttons);
    connect(test, &QPushButton::clicked, this, [this](bool){
        test_key();
    });
    connect(save, &QPushButton::clicked, this, [this](bool){
        save_key();
    });
    connect(m_key_field, &QLineEdit::returnPressed, this, [this]{
        test_key();
    });
    layout->addWidget(make_link(page, "How to get an API key", KEY_HELP_URL));
    layout->addWidget(make_label(
        page, "ppAssistantSmall",
        "In the Claude Console, make the key for one workspace: it then works here as it is. (A key that was "
        "not made for one workspace needs the workspace's ID, under Settings in this panel.)"
    ));
    layout->addWidget(make_protection_note(page));

    //  Or another AI.
    const auto other_title = [&](const QString& text){
        layout->addSpacing(10);
        QLabel* title = make_label(page, "ppCardTitle", text);
        QFont bold = title->font();
        bold.setBold(true);
        title->setFont(bold);
        layout->addWidget(title);
    };
    const auto use_service = [this](AiService service){
        m_service.settings().service = service;
        m_service.save_settings();
        show_page(Page::SETTINGS);
        services_changed();
    };
    other_title("Or use another AI, such as GPT or Gemini");
    layout->addWidget(make_label(
        page, "ppCardText",
        "OpenAI makes GPT, the AI of ChatGPT: sign in with ChatGPT to use your plan (Plus or Pro), or pay for what you "
        "use with a key of OpenAI. OpenRouter sells nearly every AI with one account. The chat and AI Plays then work "
        "with the one that you choose."
    ));
    {
        const auto add_other = [&](const char* text, AiService service){
            QPushButton* other = make_button(page, "ppSecondary", text);
            layout->addWidget(other, 0, Qt::AlignLeft);
            connect(other, &QPushButton::clicked, this, [use_service, service](bool){
                use_service(service);
            });
        };
        add_other("Use your ChatGPT plan instead", AiService::CHATGPT);
        add_other("Use a key of OpenAI instead", AiService::OPENAI);
        add_other("Use OpenRouter instead", AiService::OPENROUTER);
    }

    //  Or no key at all: a model of the user's own.
    other_title("Or run a model on your own computer");
    layout->addWidget(make_label(
        page, "ppCardText",
        "No key needed: AIPlaysAll can talk to a local model through Ollama, LM Studio or llama.cpp instead. "
        "Free and private, but a small model is far weaker than Claude, and AI Plays needs one that sees "
        "pictures."
    ));
    {
        QPushButton* local = make_button(page, "ppSecondary", "Use a local model instead");
        layout->addWidget(local, 0, Qt::AlignLeft);
        connect(local, &QPushButton::clicked, this, [this, use_service](bool){
            use_service(AiService::LOCAL);
            m_local_url->setFocus();
        });
    }
    layout->addStretch(1);
    return scroll;
}

QWidget* Panel::make_settings_page(){
    QScrollArea* scroll = new QScrollArea(this);
    scroll->setObjectName("ppAssistantFormScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);
    QWidget* page = new QWidget(scroll);
    page->setObjectName("ppAssistantForm");
    scroll->setWidget(page);
    page->setAutoFillBackground(false);
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(16, 6, 16, 16);
    layout->setSpacing(8);

    QPushButton* back = make_button(page, "ppBack", QString::fromUtf8("\xe2\x80\xb9  Back to the chat"));
    layout->addWidget(back, 0, Qt::AlignLeft);
    connect(back, &QPushButton::clicked, this, [this](bool){
        show_start_page();
    });

    const auto section = [&](const QString& title){
        layout->addSpacing(8);
        QLabel* label = make_label(page, "ppCardTitle", title);
        QFont bold = label->font();
        bold.setBold(true);
        label->setFont(bold);
        layout->addWidget(label);
    };
    const auto field = [&](const QString& placeholder, const QString& name){
        QLineEdit* edit = new QLineEdit(page);
        edit->setObjectName("ppAssistantField");
        edit->setPlaceholderText(placeholder);
        edit->setAccessibleName(name);
        return edit;
    };

    //  Who answers (Assistant_AiService.h), and what each service needs.
    section("AI services");
    layout->addWidget(make_label(
        page, "ppCardText",
        "Choose which AI answers. AIPlaysAll never goes to another one by itself, not even when this one fails or "
        "your credit is used up."
    ));
    const auto service_choice = [&](const char* text){
        layout->addWidget(make_label(page, "ppCardText", text));
        QComboBox* box = new QComboBox(page);
        box->setObjectName("ppAssistantChoice");
        box->setAccessibleName(text);
        layout->addWidget(box);
        connect(box, &QComboBox::activated, this, [this](int){
            choose_services();
        });
        return box;
    };
    m_service_choice = service_choice("The AI for everything");
    m_play_choice = service_choice("The AI that plays");
    m_play_choice->setToolTip(
        "For everything that looks at a game: AI Plays, the rescue of Auto Story, the detours of the chat, the "
        "stream's commentary and the look at a running program."
    );
    for (ServiceBox* box : m_boxes){
        layout->addWidget(make_service_box(page, *box));
    }
    m_local_box = new QWidget(page);
    m_local_box->setAutoFillBackground(false);
    {
        QVBoxLayout* box = new QVBoxLayout(m_local_box);
        box->setContentsMargins(0, 2, 0, 0);
        box->setSpacing(6);
        box->addWidget(make_label(
            m_local_box, "ppCardText",
            "A local model runs on your own computer, or another one on your network. It costs nothing per "
            "message, but it is only as good as the model: a small model plays and answers much worse than "
            "Claude."
        ));
        box->addWidget(make_label(
            m_local_box, "ppCardText",
            "An address on the internet works too, when that service speaks the same API. What you send then goes "
            "to that service, and it can cost money: fill in its price below."
        ));
        box->addWidget(make_label(
            m_local_box, "ppCardText",
            "The server has to speak the Messages API (at /v1/messages): Ollama 0.14 or later, LM Studio 0.4.1 "
            "or later, and llama.cpp's llama-server of December 2025 or later do. The model has to support "
            "tools (all of AIPlaysAll's AI works through them), and for AI Plays and \"look at the game\" it has "
            "to see pictures (a vision model, such as Qwen3-VL or Gemma 3). Give it a context of 32,768 tokens or "
            "more: the instructions of AI Plays alone are long."
        ));
        QHBoxLayout* server_row = new QHBoxLayout();
        server_row->setSpacing(8);
        server_row->addWidget(make_label(m_local_box, "ppCardText", "Server"));
        m_local_server = new QComboBox(m_local_box);
        m_local_server->setObjectName("ppAssistantChoice");
        m_local_server->setAccessibleName("Server");
        m_local_server->addItem("Ollama", "http://localhost:11434");
        m_local_server->addItem("LM Studio", "http://localhost:1234");
        m_local_server->addItem("llama.cpp (llama-server)", "http://localhost:8080");
        m_local_server->addItem("Another address", QString());
        m_local_server->setToolTip("Fills in the usual address of that server on this computer.");
        server_row->addWidget(m_local_server, 1);
        box->addLayout(server_row);
        m_local_url = field("http://localhost:11434", "Address of the local model's server");
        m_local_url->setParent(m_local_box);
        box->addWidget(m_local_url);
        box->addWidget(make_label(m_local_box, "ppCardText", "Model"));
        m_local_model = new QComboBox(m_local_box);
        m_local_model->setObjectName("ppAssistantChoice");
        m_local_model->setEditable(true);
        m_local_model->setInsertPolicy(QComboBox::NoInsert);
        m_local_model->setAccessibleName("Name of the local model");
        m_local_model->lineEdit()->setPlaceholderText("qwen3-vl:8b");
        m_local_model->setToolTip(
            "The model's name as the server knows it (\"ollama list\" shows them). \"Test the connection\" "
            "fills in the list."
        );
        box->addWidget(m_local_model);
        m_local_key_state = make_label(m_local_box, "ppAssistantSmall", QString());
        box->addWidget(m_local_key_state);
        m_local_key = field("Key, only if the server asks for one", "Key of the local model's server");
        m_local_key->setParent(m_local_box);
        m_local_key->setEchoMode(QLineEdit::Password);
        box->addWidget(m_local_key);
        box->addWidget(make_label(
            m_local_box, "ppCardText",
            "Its price in US dollars for a million tokens. Empty: free on your own network. Filled in: the cost "
            "limits below count it."
        ));
        QHBoxLayout* price_row = new QHBoxLayout();
        price_row->setSpacing(8);
        m_local_input_usd = field("Read, such as 0.10", "Price of a million tokens read");
        m_local_output_usd = field("Written, such as 0.50", "Price of a million tokens written");
        for (QLineEdit* edit : {m_local_input_usd, m_local_output_usd}){
            edit->setParent(m_local_box);
            edit->setToolTip(
                "The service's own page with prices has them, as input and output. For this address and this "
                "model: after a change of those, fill it in again."
            );
            price_row->addWidget(edit, 1);
        }
        box->addLayout(price_row);
        m_local_note = make_label(m_local_box, "ppAssistantProblem", QString());
        m_local_note->setVisible(false);
        box->addWidget(m_local_note);
        QHBoxLayout* buttons = new QHBoxLayout();
        buttons->setSpacing(8);
        QPushButton* test = make_button(m_local_box, "ppPrimary", "Test the connection");
        test->setToolTip(
            "Asks the server for its models, then gives the model a tool to call and a picture to look at. "
            "A big model may take a minute."
        );
        buttons->addWidget(test);
        buttons->addStretch(1);
        box->addLayout(buttons);
        m_local_result = make_label(m_local_box, "ppCardText", QString());
        m_local_result->setVisible(false);
        box->addWidget(m_local_result);
        box->addWidget(make_label(
            m_local_box, "ppAssistantSmall",
            "With a local model the model choices of the chat and of the AI Plays programs and the effort are not "
            "used, and the cost limits only for a model with a price. The API key of Claude stays saved: switch "
            "back above at any time."
        ));
        box->addWidget(make_link(m_local_box, "Ollama: using it as an Anthropic API", OLLAMA_ANTHROPIC_URL));
        box->addWidget(make_link(m_local_box, "LM Studio: its Anthropic-compatible API", LMSTUDIO_ANTHROPIC_URL));

        connect(m_local_server, &QComboBox::activated, this, [this](int index){
            const QString address = m_local_server->itemData(index).toString();
            if (address.isEmpty()){
                m_local_url->setFocus();
                return;
            }
            m_local_url->setText(address);
            save_local_model();
        });
        connect(m_local_url, &QLineEdit::editingFinished, this, [this]{
            save_local_model();
        });
        connect(m_local_model->lineEdit(), &QLineEdit::editingFinished, this, [this]{
            save_local_model();
        });
        connect(m_local_model, &QComboBox::activated, this, [this](int){
            save_local_model();
        });
        for (QLineEdit* edit : {m_local_input_usd, m_local_output_usd}){
            connect(edit, &QLineEdit::editingFinished, this, [this]{
                save_local_price();
            });
        }
        const auto save_key = [this]{
            const QString key = m_local_key->text().trimmed();
            if (key.isEmpty()){
                return;
            }
            QString error;
            m_service.secrets().set(Secret::LOCAL_MODEL_KEY, key, error);
            m_local_key->clear();
            refresh_local_model();
        };
        connect(m_local_key, &QLineEdit::returnPressed, this, save_key);
        connect(test, &QPushButton::clicked, this, [this, save_key](bool){
            save_key();
            save_local_model();
            save_local_price();
            m_local_result->setText(tr_ui("Asking the local model... (a big model may take a minute)"));
            m_local_result->setVisible(true);
            const std::shared_ptr<bool> alive = m_alive;
            m_service.test_ai(m_service.model_of(AiService::LOCAL, AiUse::CHAT), [this, alive](const QString& report, bool ok){
                if (!*alive){
                    return;
                }
                m_local_result->setText(report + "\n" + test_verdict(ok));
                refresh_local_model();
                refresh_models();
                refresh_send_button();
            });
        });
    }
    layout->addWidget(m_local_box);

    //  The key.
    section("Claude API key");
    m_key_state = make_label(page, "ppCardText", QString());
    layout->addWidget(m_key_state);
    m_key_replace = field("A new key: sk-ant-...", "A new Claude API key");
    m_key_replace->setEchoMode(QLineEdit::Password);
    layout->addWidget(m_key_replace);
    {
        QHBoxLayout* buttons = new QHBoxLayout();
        buttons->setSpacing(8);
        QPushButton* save = make_button(page, "ppSecondary", "Save");
        QPushButton* test = make_button(page, "ppSecondary", "Test the key");
        QPushButton* forget = make_button(page, "ppSecondary", "Forget the key");
        test->setToolTip("Asks the Claude API which models the key can use. Costs nothing.");
        buttons->addWidget(save);
        buttons->addWidget(test);
        buttons->addWidget(forget);
        buttons->addStretch(1);
        layout->addLayout(buttons);
        m_key_result = make_label(page, "ppCardText", QString());
        m_key_result->setVisible(false);
        layout->addWidget(m_key_result);
        const auto save_now = [this]{
            const QString key = m_key_replace->text().trimmed();
            if (key.isEmpty()){
                return;
            }
            QString error;
            m_service.secrets().set(Secret::CLAUDE_API_KEY, key, error);
            m_key_replace->clear();
            m_key_result->setText(
                !error.isEmpty() ? error :
                m_service.secrets().remembers() ? QString("Saved.") : QString("Kept until you close the program.")
            );
            m_key_result->setVisible(true);
            refresh_settings_page();
            refresh_send_button();
        };
        connect(save, &QPushButton::clicked, this, [save_now](bool){
            save_now();
        });
        connect(m_key_replace, &QLineEdit::returnPressed, this, save_now);
        connect(test, &QPushButton::clicked, this, [this](bool){
            if (!m_service.secrets().has(Secret::CLAUDE_API_KEY)){
                m_key_result->setText("There is no key to test.");
                m_key_result->setVisible(true);
                return;
            }
            m_key_result->setText("Asking the Claude API...");
            m_key_result->setVisible(true);
            const std::shared_ptr<bool> alive = m_alive;
            m_service.refresh_models([this, alive](const QString& error){
                if (!*alive){
                    return;
                }
                if (error.isEmpty()){
                    m_key_result->setText(
                        tr_ui("The key works: it can use %1 models.").arg(QString::number(m_service.models().size()))
                    );
                    refresh_models();
                }else{
                    m_key_result->setText(error);
                }
            });
        });
        connect(forget, &QPushButton::clicked, this, [this](bool){
            QString error;
            m_service.secrets().set(Secret::CLAUDE_API_KEY, QString(), error);
            m_key_result->setText("The key is forgotten.");
            m_key_result->setVisible(true);
            refresh_settings_page();
            refresh_send_button();
        });
    }
    layout->addWidget(make_link(page, "How to get an API key", KEY_HELP_URL));
    layout->addWidget(make_remember_box(page));
    layout->addWidget(make_protection_note(page));
    layout->addWidget(make_passphrase_box(page));

    //  The workspace, for a key that was not made for one.
    layout->addSpacing(4);
    layout->addWidget(make_label(
        page, "ppCardText",
        "Workspace ID. Only for a key that was not made for one workspace: the Claude API then has to be told "
        "which workspace to use."
    ));
    m_api_workspace = field("wrkspc_...  (empty for a key of one workspace)", "Workspace ID of the Claude API");
    layout->addWidget(m_api_workspace);
    m_api_workspace_note = make_label(page, "ppAssistantProblem", QString());
    m_api_workspace_note->setVisible(false);
    layout->addWidget(m_api_workspace_note);
    layout->addWidget(make_link(page, "The workspaces and their IDs, in the Claude Console", WORKSPACES_URL));
    connect(m_api_workspace, &QLineEdit::editingFinished, this, [this]{
        const QString id = clean_workspace_id(m_api_workspace->text());
        if (id != m_api_workspace->text()){
            m_api_workspace->setText(id);
        }
        if (id != m_service.settings().api_workspace_id){
            m_service.settings().api_workspace_id = id;
            m_service.save_settings();
        }
        refresh_workspace_note();
    });

    //  The model and the cost.
    section("Model and cost");
    m_model_hint = make_label(page, "ppCardText", QString());
    layout->addWidget(m_model_hint);
    {
        QHBoxLayout* row = new QHBoxLayout();
        row->setSpacing(8);
        row->addWidget(make_label(page, "ppCardText", "Effort"));
        m_effort = new QComboBox(page);
        m_effort->setObjectName("ppAssistantChoice");
        m_effort->setAccessibleName("Effort");
        m_effort->addItem("The model's own", QString());
        m_effort->addItem("Low: quickest and cheapest", "low");
        m_effort->addItem("Medium", "medium");
        m_effort->addItem("High: most thorough", "high");
        m_effort->setToolTip("How much the model thinks and looks up before it answers. More costs more tokens.");
        row->addWidget(m_effort, 1);
        layout->addLayout(row);
        connect(m_effort, &QComboBox::activated, this, [this](int index){
            m_service.settings().chat_effort = m_effort->itemData(index).toString();
            m_service.save_settings();
        });
    }
    {
        QHBoxLayout* row = new QHBoxLayout();
        row->setSpacing(8);
        QLabel* label = make_label(page, "ppCardText", "Ask before a conversation costs more than");
        row->addWidget(label, 1);
        m_ask_at = new QDoubleSpinBox(page);
        m_ask_at->setObjectName("ppAssistantChoice");
        m_ask_at->setAccessibleName("Ask before a conversation costs more than");
        m_ask_at->setPrefix("$ ");
        m_ask_at->setDecimals(2);
        m_ask_at->setRange(0.0, 100.0);
        m_ask_at->setSingleStep(0.5);
        m_ask_at->setSpecialValueText("Never ask");
        m_ask_at->setToolTip("Estimated from the public prices. 0: never ask.");
        row->addWidget(m_ask_at);
        layout->addLayout(row);
        connect(m_ask_at, &QDoubleSpinBox::valueChanged, this, [this](double value){
            m_service.settings().ask_at_usd = value;
            m_service.save_settings();
        });
    }
    //  The limits of every request together, per day and per month
    //  (Assistant_Budget.h).
    {
        const auto limit_row = [&](const char* text, double maximum, double step){
            QHBoxLayout* row = new QHBoxLayout();
            row->setSpacing(8);
            row->addWidget(make_label(page, "ppCardText", text), 1);
            QDoubleSpinBox* box = new QDoubleSpinBox(page);
            box->setObjectName("ppAssistantChoice");
            box->setAccessibleName(text);
            box->setPrefix("$ ");
            box->setDecimals(2);
            box->setRange(0.0, maximum);
            box->setSingleStep(step);
            box->setSpecialValueText("No limit");
            box->setToolTip(
                "For everything that asks the AI together: the chat, AI Plays and the AI's watch. Estimated "
                "from the public prices; a limit in Anthropic's console is the one the bill keeps to. 0: no "
                "limit."
            );
            row->addWidget(box);
            layout->addLayout(row);
            return box;
        };
        m_day_limit = limit_row("The most the AI may cost per day", 1000.0, 1.0);
        connect(m_day_limit, &QDoubleSpinBox::valueChanged, this, [this](double value){
            m_service.settings().day_limit_usd = value;
            m_service.save_settings();
        });
        m_month_limit = limit_row("The most the AI may cost per month", 10000.0, 10.0);
        connect(m_month_limit, &QDoubleSpinBox::valueChanged, this, [this](double value){
            m_service.settings().month_limit_usd = value;
            m_service.save_settings();
        });
        m_spent = make_label(page, "ppCardText", QString());
        layout->addWidget(m_spent);
    }
    //  Claude's watch over a running program (Assistant_Watch.h).
    {
        QHBoxLayout* row = new QHBoxLayout();
        row->setSpacing(8);
        row->addWidget(make_label(page, "ppCardText", "The AI looks at a running program"), 1);
        m_watch = new QComboBox(page);
        m_watch->setObjectName("ppAssistantChoice");
        m_watch->setAccessibleName("The AI looks at a running program");
        m_watch->addItem("Never", 0);
        m_watch->addItem("Every 5 minutes", 5);
        m_watch->addItem("Every 15 minutes", 15);
        m_watch->addItem("Every 30 minutes", 30);
        m_watch->addItem("Every hour", 60);
        m_watch->setToolTip(
            "The AI gets one picture of the console and says whether it shows the game, or no picture, the "
            "console's own menu or an error. When the game is gone twice in a row, the log and this panel say so. "
            "Nothing is pressed. About $0.002 a look with Claude Haiku."
        );
        row->addWidget(m_watch);
        layout->addLayout(row);
        connect(m_watch, &QComboBox::activated, this, [this](int index){
            m_service.settings().watch_minutes = m_watch->itemData(index).toInt();
            m_service.save_settings();
            m_service.apply_watch_settings();
        });
    }

    //  The source.
    section("The program's source on GitHub");
    layout->addWidget(make_label(
        page, "ppCardText",
        "The AI reads the source here, and puts its changes on a branch of its own (claude/...) for you to "
        "merge with a pull request."
    ));
    {
        QHBoxLayout* row = new QHBoxLayout();
        row->setSpacing(6);
        m_owner = field("owner", "Repository owner");
        m_repository = field("repository", "Repository name");
        row->addWidget(m_owner, 1);
        row->addWidget(new QLabel("/", page));
        row->addWidget(m_repository, 1);
        layout->addLayout(row);
        QHBoxLayout* branch_row = new QHBoxLayout();
        branch_row->setSpacing(8);
        branch_row->addWidget(make_label(page, "ppCardText", "Changes are made for the branch"));
        m_branch = field("branch", "Base branch");
        branch_row->addWidget(m_branch, 1);
        layout->addLayout(branch_row);
        const auto save_repository = [this]{
            Settings& settings = m_service.settings();
            const Repository standard = m_service.hooks().repository;
            const QString owner = m_owner->text().trimmed();
            const QString name = m_repository->text().trimmed();
            const QString branch = m_branch->text().trimmed();
            //  Only what differs from where this build comes from is kept.
            settings.repository_owner = owner == standard.owner ? QString() : owner;
            settings.repository_name = name == standard.name ? QString() : name;
            settings.base_branch = branch == standard.base_branch ? QString() : branch;
            m_service.save_settings();
        };
        connect(m_owner, &QLineEdit::editingFinished, this, save_repository);
        connect(m_repository, &QLineEdit::editingFinished, this, save_repository);
        connect(m_branch, &QLineEdit::editingFinished, this, save_repository);
    }
    m_token_state = make_label(page, "ppCardText", QString());
    layout->addWidget(m_token_state);
    m_token_field = field("A GitHub token: github_pat_...", "GitHub token");
    m_token_field->setEchoMode(QLineEdit::Password);
    layout->addWidget(m_token_field);
    {
        QHBoxLayout* buttons = new QHBoxLayout();
        buttons->setSpacing(8);
        QPushButton* save = make_button(page, "ppSecondary", "Save");
        QPushButton* forget = make_button(page, "ppSecondary", "Forget the token");
        buttons->addWidget(save);
        buttons->addWidget(forget);
        buttons->addStretch(1);
        layout->addLayout(buttons);
        const auto save_now = [this]{
            const QString token = m_token_field->text().trimmed();
            if (token.isEmpty()){
                return;
            }
            QString error;
            m_service.secrets().set(Secret::GITHUB_TOKEN, token, error);
            m_token_field->clear();
            refresh_settings_page();
            if (!error.isEmpty()){
                m_token_state->setText(error);
            }
        };
        connect(save, &QPushButton::clicked, this, [save_now](bool){
            save_now();
        });
        connect(m_token_field, &QLineEdit::returnPressed, this, save_now);
        connect(forget, &QPushButton::clicked, this, [this](bool){
            QString error;
            m_service.secrets().set(Secret::GITHUB_TOKEN, QString(), error);
            refresh_settings_page();
        });
    }
    layout->addWidget(make_label(
        page, "ppAssistantSmall",
        "Reading needs no token. For commits: a fine-grained token for this one repository, with the "
        "permissions \"Contents: Read and write\" and \"Actions: Read-only\" (to read a build's log)."
    ));
    layout->addWidget(make_link(page, "Make a token on GitHub", TOKEN_HELP_URL));

    layout->addStretch(1);
    return scroll;
}

void Panel::connect_agent(){
    Agent::Events events;
    events.answer_begin = [this]{
        m_answer = nullptr;
        m_answer_text.clear();
        m_status->setText("The AI is thinking...");
        m_status->setVisible(true);
    };
    events.text = [this](const QString& text){
        m_answer_text += text;
        if (!m_render_timer->isActive()){
            m_render_timer->start();
        }
    };
    events.text_restart = [this]{
        m_answer_text.clear();
        render_answer();
    };
    events.tool_begin = [this](const QString& id, const QString& what){
        //  The text so far is complete: shown before the tool's line.
        render_answer();
        m_answer = nullptr;
        m_answer_text.clear();
        const QString shown = tr_ui(what);
        QLabel* line = make_label(m_rows_widget, "ppToolLine", MARK_BUSY + "  " + shown);
        m_tool_lines[id] = line;
        m_tool_texts[id] = shown;
        add_row(line);
        m_status->setVisible(false);
    };
    events.tool_progress = [this](const QString& id, const QString& progress){
        const auto line = m_tool_lines.find(id);
        if (line != m_tool_lines.end()){
            line->second->setText(MARK_BUSY + "  " + m_tool_texts[id] + " (" + progress + ")");
        }
    };
    events.tool_end = [this](const QString& id, bool ok, const QString& result){
        const auto line = m_tool_lines.find(id);
        if (line == m_tool_lines.end()){
            return;
        }
        line->second->setText((ok ? MARK_DONE : MARK_FAILED) + "  " + m_tool_texts[id]);
        line->second->setProperty("failed", !ok);
        //  What Claude got back, for who wants to know.
        line->second->setToolTip(result.size() > 700 ? result.left(700) + "..." : result);
        m_tool_lines.erase(line);
        m_tool_texts.erase(id);
    };
    events.approve = [this](const ApprovalRequest& request, std::function<void(bool approved)> answer){
        Card* card = add_card("ask", request.title, request.text);
        const std::shared_ptr<bool> answered = std::make_shared<bool>(false);
        const auto decide = [card, answered, answer](bool approved, const QString& outcome){
            if (*answered){
                return;
            }
            *answered = true;
            card->resolve(outcome);
            if (answer){
                answer(approved);
            }
        };
        const QString accepted = request.accept_label;
        card->add_button(request.accept_label, true, [decide, accepted]{
            decide(true, tr_ui("You chose: %1.").arg(tr_ui(accepted)));
        });
        if (!request.details_label.isEmpty()){
            card->add_button(request.details_label, false, request.show_details);
        }
        card->add_button(request.decline_label, false, [decide]{
            decide(false, "You chose not to.");
        });
        card->on_dismiss = [decide]{
            decide(false, "Not answered.");
        };
        m_open_cards.push_back(card);
        m_status->setVisible(false);
    };
    events.status = [this](const QString& what){
        m_status->setText(what);
        m_status->setVisible(!what.isEmpty());
    };
    events.usage = [this](const Usage&){
        refresh_meter();
    };
    events.finished = [this](const TurnEnd& end){
        render_answer();
        m_answer = nullptr;
        m_answer_text.clear();
        m_status->setVisible(false);
        //  Calls that never ended, questions never answered.
        for (auto& line : m_tool_lines){
            line.second->setText(MARK_FAILED + "  " + m_tool_texts[line.first]);
        }
        m_tool_lines.clear();
        m_tool_texts.clear();
        close_open_cards();

        if (end.kind == TurnEnd::Kind::STOPPED){
            add_note("Stopped.");
        }else if (!end.message.isEmpty()){
            const bool problem = end.kind == TurnEnd::Kind::FAILED || end.kind == TurnEnd::Kind::REFUSED;
            Card* card = add_card(problem ? "problem" : "ask", QString(), end.message);
            if (end.can_go_on()){
                card->add_button(end.kind == TurnEnd::Kind::FAILED ? "Try again" : "Go on", true, [this, card]{
                    card->resolve(QString());
                    if (!m_service.agent().busy()){
                        m_service.agent().go_on();
                        refresh_send_button();
                    }
                });
                m_open_cards.push_back(card);
            }
        }
        refresh_send_button();
        refresh_meter();
    };
    m_service.agent().set_events(std::move(events));

    m_service.on_commit = [this](const CommitInfo& info){
        Card* card = add_card(
            "done", tr_ui("Committed to %1").arg(info.branch),
            first_line(info.message, 120) + "\n" +
            (info.files.size() == 1 ? tr_ui("1 file.") : tr_ui("%1 files.").arg(QString::number(info.files.size()))) + " " +
            tr_ui("Open the pull request to have it built and to merge it.")
        );
        const QString pull_request = info.pull_request_url;
        const QString commit = info.commit_url;
        card->add_button("Open pull request", true, [pull_request]{
            QDesktopServices::openUrl(QUrl(pull_request));
        });
        card->add_button("View the commit", false, [commit]{
            QDesktopServices::openUrl(QUrl(commit));
        });
    };
    m_service.on_show_changes = [this]{
        show_changes_window(window(), m_service.workspace().changes_diff());
    };
    m_service.on_watch = [this](const QString& line, bool problem){
        global_logger_tagged().log(line.toStdString(), problem ? COLOR_RED : COLOR_BLUE);
        add_card(
            problem ? "problem" : "done",
            problem ? tr_ui("The game is not on the screen") : tr_ui("The game is back"),
            line
        );
    };
    m_service.on_sign_in_ended = [this]{
        m_chatgpt.key_result->setVisible(false);
        services_changed();
    };
}

void Panel::refresh_where_it_goes(){
    const OtherModel other = m_service.other_model(AiUse::CHAT);
    if (!other.active()){
        m_where_it_goes->setText(tr_ui(
            "Runs on your own API key. What you write, and what the AI looks up with its tools, goes to "
            "Anthropic."
        ));
    }else if (!other.ready()){
        m_where_it_goes->setText(not_ready_text(other));
    }else if (other.service == AiService::OPENAI){
        m_where_it_goes->setText(tr_ui(
            "Runs on %1, with your key of OpenAI. What you write, and what it looks up with its tools, goes to OpenAI."
        ).arg(other.shown_name()));
    }else if (other.service == AiService::CHATGPT){
        m_where_it_goes->setText(tr_ui(
            "Runs on %1, on your ChatGPT plan. What you write, and what it looks up with its tools, goes to OpenAI."
        ).arg(other.shown_name()));
    }else if (other.service == AiService::OPENROUTER){
        m_where_it_goes->setText(tr_ui(
            "Runs on %1, through your account at OpenRouter. What you write, and what it looks up with its tools, "
            "goes to OpenRouter and on to who runs that model."
        ).arg(other.shown_name()));
    }else if (on_own_network(other.base_url)){
        m_where_it_goes->setText(tr_ui(
            "Runs on your own model, %1. What you write, and what it looks up with its tools, goes to %2, on your "
            "own network."
        ).arg(other.shown_name(), other.base_url));
    }else{
        m_where_it_goes->setText(tr_ui(
            "Runs on the model %1. What you write, and what it looks up with its tools, goes to %2."
        ).arg(other.shown_name(), other.base_url));
    }
}

void Panel::refresh_models(){
    refresh_where_it_goes();
    const OtherModel other = m_service.other_model(AiUse::CHAT);
    m_plan_row->setVisible(other.service == AiService::CHATGPT && other.ready());
    if (other.active()){
        //  Everything goes to the one model of the settings: nothing to choose here.
        const QString line = other.ready()
            ? tr_ui("%1 answers. It is chosen in the settings, under \"AI services\".").arg(other.shown_name())
            : not_ready_text(other);
        m_model->blockSignals(true);
        m_model->clear();
        m_model->addItem(other.ready() ? other.shown_name() : tr_ui("No model yet"), other.model);
        m_model->blockSignals(false);
        m_model->setEnabled(false);
        m_model->setToolTip(line);
        if (m_model_hint != nullptr){
            m_model_hint->setText(line);
        }
        return;
    }
    m_model->setEnabled(true);
    const QString current = m_service.settings().chat_model;
    m_model->blockSignals(true);
    m_model->clear();
    bool found = false;
    for (const ModelChoice& model : m_service.models()){
        m_model->addItem(model.name, model.id);
        m_model->setItemData(m_model->count() - 1, model_hint(model.id), Qt::ToolTipRole);
        if (model.id == current){
            m_model->setCurrentIndex(m_model->count() - 1);
            found = true;
        }
    }
    if (!found && !current.isEmpty()){
        m_model->addItem(current, current);
        m_model->setCurrentIndex(m_model->count() - 1);
    }
    m_model->blockSignals(false);
    const QString hint = model_hint(current);
    m_model->setToolTip(
        tr_ui(hint.isEmpty() ? QString("The model that answers.") : hint) + " " +
        tr_ui("Another model takes over from the next message on.")
    );
    if (m_model_hint != nullptr){
        m_model_hint->setText(
            tr_ui("The model is chosen under the box you write in.") +
            (hint.isEmpty() ? QString() : " " + m_model->currentText() + ": " + tr_ui(hint))
        );
    }
}

namespace{

//  What the settings say about a service.
struct ServiceWords{
    AiService service;
    const char* title;
    const char* what;
    const char* where_it_goes;
    //  Of one with a key.
    const char* key_hint;
    const char* key_name;
    const char* key_forgotten;
    const char* model_name;
    const char* play_model_name;
    const char* test_hint;
    const char* costs;
    struct Link{
        const char* text;
        const char* url;
    };
    Link links[3];
};
const ServiceWords SERVICE_WORDS[] = {
    {
        AiService::CHATGPT,
        "ChatGPT (experimental)",
        "GPT on your own ChatGPT plan: it takes Plus or Pro. What the AI does here counts toward what your plan lets "
        "you use, and costs nothing on top of that. A program that you start goes on using it until the program stops.",
        "What you send, with the pictures of the game, goes to OpenAI. OpenAI lets only you use your plan: what viewers "
        "of your stream start (a detour, a question) does not go there. For that, choose another AI that plays.",
        "", "", "",
        "Model on your ChatGPT plan",
        "Model on your ChatGPT plan that plays",
        "Asks OpenAI whether the sign-in works, then gives the model a tool to call and a picture to look at, as AI "
        "Plays does. A few short requests on your plan.",
        "With ChatGPT the model choices of the chat and of the AI Plays programs are not used: this model answers. "
        "The cost limits below do not count it: your plan has limits of its own.",
        {{"Manage usage, at ChatGPT", CHATGPT_USAGE_URL}, {nullptr, nullptr}, {nullptr, nullptr}},
    },
    {
        AiService::OPENAI,
        "OpenAI (experimental)",
        "GPT, straight from its maker. You pay OpenAI for what you use: buy credit there first (at least $5). A ChatGPT "
        "plan does not pay for this: to use yours, choose ChatGPT above.",
        "What you send, with the pictures of the game, goes to OpenAI. OpenAI says that it does not train its models "
        "with it unless you allow that there, and that it keeps it for up to 30 days to look for abuse.",
        "Paste a key: sk-...",
        "Key of OpenAI",
        "The key is forgotten here. At OpenAI it still exists, until you delete it there.",
        "Model at OpenAI",
        "Model at OpenAI that plays",
        "Asks OpenAI whether the key works, then gives the model a tool to call and a picture to look at, as AI "
        "Plays does. A few short requests, at the price of the model: less than a cent for most.",
        "With OpenAI the model choices of the chat and of the AI Plays programs are not used: this model answers. "
        "The cost limits below count it, at the prices of December 2026.",
        {
            {"Buy credit, at OpenAI", OPENAI_BILLING_URL},
            {"Make a key, at OpenAI", OPENAI_KEYS_URL},
            {"What OpenAI does with what you send", OPENAI_DATA_URL},
        },
    },
    {
        AiService::OPENROUTER,
        "OpenRouter (experimental)",
        "OpenRouter sells nearly every AI with one account: GPT, Gemini, Grok, Claude and many open models. You pay "
        "OpenRouter: buy credit there first, on which it charges a small fee. Some models are free, for a limited "
        "number of requests a day.",
        "You have to be 18 or older for it. What you send, with the pictures of the game, goes to OpenRouter and on "
        "to who runs the model. What they may keep of it is a setting of your account there.",
        "Or paste a key: sk-or-...",
        "Key of OpenRouter",
        "The key is forgotten here. At OpenRouter it still exists, until you delete it there.",
        "Model at OpenRouter",
        "Model at OpenRouter that plays",
        "Asks OpenRouter whether the key works, then gives the model a tool to call and a picture to look at, as AI "
        "Plays does. A few short requests, at the price of the model: less than a cent for most.",
        "With OpenRouter the model choices of the chat and of the AI Plays programs are not used: this model answers. "
        "The cost limits below count it.",
        {
            {"Buy credit, at OpenRouter", OPENROUTER_CREDITS_URL},
            {"Your keys, at OpenRouter", OPENROUTER_KEYS_URL},
            {"What may be kept of what you send, at OpenRouter", OPENROUTER_PRIVACY_URL},
        },
    },
};

const ServiceWords& words_of(AiService service){
    for (const ServiceWords& words : SERVICE_WORDS){
        if (words.service == service){
            return words;
        }
    }
    return SERVICE_WORDS[0];
}

}

QWidget* Panel::make_service_box(QWidget* parent, ServiceBox& box){
    const ServiceWords& words = words_of(box.service);
    QWidget* outer = new QWidget(parent);
    box.outer = outer;
    outer->setAutoFillBackground(false);
    QVBoxLayout* layout = new QVBoxLayout(outer);
    layout->setContentsMargins(0, 8, 0, 0);
    layout->setSpacing(6);
    const auto model_box = [&](QWidget* owner, const char* name){
        QComboBox* combo = new QComboBox(owner);
        combo->setObjectName("ppAssistantChoice");
        combo->setAccessibleName(name);
        //  (OpenRouter has a few hundred names: typing a part of one finds it.)
        combo->setEditable(true);
        combo->setInsertPolicy(QComboBox::NoInsert);
        combo->setMaxVisibleItems(16);
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(12);
        combo->completer()->setCompletionMode(QCompleter::PopupCompletion);
        combo->completer()->setFilterMode(Qt::MatchContains);
        combo->completer()->setCaseSensitivity(Qt::CaseInsensitive);
        combo->lineEdit()->setPlaceholderText("Type a part of its name, such as GPT");
        return combo;
    };

    {
        QLabel* title = make_label(outer, "ppCardTitle", words.title);
        QFont bold = title->font();
        bold.setBold(true);
        title->setFont(bold);
        layout->addWidget(title);
    }
    layout->addWidget(make_label(outer, "ppCardText", words.what));
    layout->addWidget(make_label(outer, "ppCardText", words.where_it_goes));
    box.key_state = make_label(outer, "ppCardText", QString());
    layout->addWidget(box.key_state);
    if (box.service == AiService::CHATGPT){
        add_account_buttons(box, layout);
    }else{
        add_key_field(box, layout);
    }
    box.key_result = make_label(outer, "ppCardText", QString());
    box.key_result->setVisible(false);
    layout->addWidget(box.key_result);

    box.model_label = make_label(outer, "ppCardText", "Model");
    layout->addWidget(box.model_label);
    box.model_choice = model_box(outer, words.model_name);
    layout->addWidget(box.model_choice);
    box.model_facts = make_label(outer, "ppAssistantSmall", QString());
    layout->addWidget(box.model_facts);
    box.play_row = new QWidget(outer);
    box.play_row->setAutoFillBackground(false);
    {
        QVBoxLayout* row = new QVBoxLayout(box.play_row);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(6);
        row->addWidget(make_label(box.play_row, "ppCardText", "Model that plays"));
        box.play_choice = model_box(box.play_row, words.play_model_name);
        row->addWidget(box.play_choice);
        box.play_facts = make_label(box.play_row, "ppAssistantSmall", QString());
        row->addWidget(box.play_facts);
    }
    layout->addWidget(box.play_row);
    if (box.service == AiService::OPENROUTER){
        box.pictures = new QCheckBox("List only models that see pictures", outer);
        box.pictures->setObjectName("ppAssistantCheck");
        box.pictures->setToolTip("AI Plays and \"look at the game\" need a model that sees pictures. The chat alone does not.");
        box.pictures->setChecked(true);
        layout->addWidget(box.pictures);
        connect(box.pictures, &QCheckBox::toggled, this, [this, &box](bool){
            refresh_service(box);
        });
    }
    box.list_note = make_label(outer, "ppAssistantProblem", QString());
    box.list_note->setVisible(false);
    layout->addWidget(box.list_note);

    const auto take = [this, &box](QComboBox* combo, ChosenModel Settings::* chosen){
        connect(combo, &QComboBox::activated, this, [this, &box, combo, chosen](int index){
            take_model(box, combo, m_service.settings().*chosen, combo->itemData(index).toString());
        });
        connect(combo->lineEdit(), &QLineEdit::editingFinished, this, [this, &box, combo, chosen]{
            take_model(box, combo, m_service.settings().*chosen);
        });
    };
    take(box.model_choice, box.model);
    take(box.play_choice, box.play_model);

    box.test = make_button(outer, "ppPrimary", "Test this AI");
    box.test->setToolTip(words.test_hint);
    layout->addWidget(box.test, 0, Qt::AlignLeft);
    connect(box.test, &QPushButton::clicked, this, [this, &box](bool){
        test_service(box);
    });
    box.result = make_label(outer, "ppCardText", QString());
    box.result->setVisible(false);
    layout->addWidget(box.result);
    layout->addWidget(make_label(outer, "ppAssistantSmall", words.costs));
    for (const ServiceWords::Link& link : words.links){
        if (link.text != nullptr){
            layout->addWidget(make_link(outer, link.text, link.url));
        }
    }
    return outer;
}

void Panel::add_key_field(ServiceBox& box, QVBoxLayout* layout){
    const ServiceWords& words = words_of(box.service);
    if (box.service == AiService::OPENROUTER){
        box.sign_in = make_button(box.outer, "ppPrimary", "Sign in with OpenRouter");
        box.sign_in->setToolTip(
            "Opens OpenRouter in your browser. Say yes there, and AIPlaysAll gets a key of its own, which you can "
            "take back at OpenRouter at any time."
        );
        connect(box.sign_in, &QPushButton::clicked, this, [this, &box](bool){
            sign_in(box, false);
        });
        layout->addWidget(box.sign_in, 0, Qt::AlignLeft);
    }
    box.key = new QLineEdit(box.outer);
    box.key->setObjectName("ppAssistantField");
    box.key->setPlaceholderText(words.key_hint);
    box.key->setAccessibleName(words.key_name);
    box.key->setEchoMode(QLineEdit::Password);
    layout->addWidget(box.key);
    QHBoxLayout* buttons = new QHBoxLayout();
    buttons->setSpacing(8);
    QPushButton* save = make_button(box.outer, "ppSecondary", "Save");
    QPushButton* forget = make_button(box.outer, "ppSecondary", "Forget the key");
    buttons->addWidget(save);
    buttons->addWidget(forget);
    buttons->addStretch(1);
    layout->addLayout(buttons);
    connect(save, &QPushButton::clicked, this, [this, &box](bool){
        save_key_of(box);
    });
    connect(box.key, &QLineEdit::returnPressed, this, [this, &box]{
        save_key_of(box);
    });
    connect(forget, &QPushButton::clicked, this, [this, &box, forgotten = words.key_forgotten](bool){
        QString error;
        m_service.secrets().set(box.secret, QString(), error);
        key_changed(box, error.isEmpty() ? tr_ui(forgotten) : error);
    });
}

void Panel::add_account_buttons(ServiceBox& box, QVBoxLayout* layout){
    QHBoxLayout* buttons = new QHBoxLayout();
    buttons->setSpacing(8);
    box.sign_in = make_button(box.outer, "ppPrimary", "Continue with ChatGPT");
    box.sign_in->setToolTip(
        "Opens OpenAI in your browser. Say yes there, and AIPlaysAll can use your plan until you sign out here or "
        "disconnect it in the settings of ChatGPT."
    );
    box.other_account = make_button(box.outer, "ppSecondary", "Another account");
    box.sign_out = make_button(box.outer, "ppSecondary", "Sign out");
    for (QPushButton* button : {box.sign_in, box.other_account, box.sign_out}){
        buttons->addWidget(button);
    }
    buttons->addStretch(1);
    layout->addLayout(buttons);
    connect(box.sign_in, &QPushButton::clicked, this, [this, &box](bool){
        sign_in(box, false);
    });
    connect(box.other_account, &QPushButton::clicked, this, [this, &box](bool){
        sign_in(box, true);
    });
    connect(box.sign_out, &QPushButton::clicked, this, [this, &box](bool){
        const std::shared_ptr<bool> alive = m_alive;
        QString error;
        m_service.chatgpt().sign_out(error, [this, alive, &box](bool confirmed){
            //  (Unless somebody signed in again in the meantime.)
            if (*alive && !confirmed && !m_service.chatgpt_account().signed_in()){
                box.key_result->setText(tr_ui(
                    "Signed out here, but OpenAI did not confirm it. To be sure, disconnect AIPlaysAll in the settings "
                    "of ChatGPT too."
                ));
            }
        });
        key_changed(box, error.isEmpty() ? tr_ui("Signed out.") : error);
    });
}

void Panel::sign_in(ServiceBox& box, bool another){
    const bool chatgpt = box.service == AiService::CHATGPT;
    box.key_result->setVisible(true);
    if (m_service.secrets().locked()){
        //  The new key could not be kept.
        box.key_result->setText(key_state_text(box.secret));
        return;
    }
    const std::shared_ptr<bool> alive = m_alive;
    const auto done = [this, alive, chatgpt, &box](const QString& error){
        if (*alive){
            key_changed(
                box,
                !error.isEmpty() ? error :
                chatgpt ? tr_ui("Signed in.") : tr_ui("Signed in. Now choose a model below.")
            );
            if (chatgpt){
                //  Its models too, whatever page is open: one of them is chosen then.
                load_models(box);
            }
        }
    };
    const QUrl page = chatgpt ? m_service.sign_in_chatgpt(another, done) : m_service.sign_in_openrouter(done);
    if (page.isEmpty()){
        box.key_result->setText(chatgpt
            ? tr_ui("AIPlaysAll could not wait for your browser on this computer.")
            : tr_ui(
                "AIPlaysAll could not wait for your browser on this computer. Make a key at OpenRouter and paste "
                "it here instead."
            )
        );
        return;
    }
    box.key_result->setText(tr_ui("Say yes in your browser: AIPlaysAll waits for it."));
    QDesktopServices::openUrl(page);
}

void Panel::choose_services(){
    Settings& settings = m_service.settings();
    const AiService service = (AiService)m_service_choice->currentData().toInt();
    const int plays = m_play_choice->currentData().toInt();
    const bool apart = plays >= 0;
    const AiService play_service = apart ? (AiService)plays : settings.play_service;
    if (service == settings.service && apart == settings.play_apart && play_service == settings.play_service){
        return;
    }
    settings.service = service;
    settings.play_apart = apart;
    settings.play_service = play_service;
    for (const ServiceBox* box : m_boxes){
        if (
            apart && play_service == box->service && service != box->service &&
            (settings.*(box->play_model)).id.isEmpty()
        ){
            //  Until now the model above played: its choice is out of sight now.
            settings.*(box->play_model) = settings.*(box->model);
        }
    }
    m_service.save_settings();
    services_changed();
}

void Panel::services_changed(){
    refresh_services();
    refresh_models();
    refresh_meter();
    refresh_send_button();
}

void Panel::refresh_services(){
    const Settings& settings = m_service.settings();
    //  Filled here and not once: their texts are in the language of the program.
    const auto fill = [](QComboBox* box, bool same, int current){
        box->blockSignals(true);
        box->clear();
        if (same){
            box->addItem(tr_ui("The same one"), -1);
        }
        box->addItem(tr_ui("Claude, through Anthropic's API (the default)"), (int)AiService::CLAUDE);
        box->addItem(tr_ui("ChatGPT: GPT, on your ChatGPT plan"), (int)AiService::CHATGPT);
        box->addItem(tr_ui("OpenAI: GPT, with a key of OpenAI"), (int)AiService::OPENAI);
        box->addItem(tr_ui("OpenRouter: GPT, Gemini and nearly every other AI"), (int)AiService::OPENROUTER);
        box->addItem(tr_ui("A local model (Ollama, LM Studio, llama.cpp...)"), (int)AiService::LOCAL);
        if (current == (int)AiService::NOT_KNOWN){
            box->addItem(tr_ui("One that this version does not know"), current);
        }
        box->setCurrentIndex(std::max(0, box->findData(current)));
        box->blockSignals(false);
    };
    fill(m_service_choice, false, (int)settings.service);
    fill(m_play_choice, true, settings.play_apart ? (int)settings.play_service : -1);

    const auto in_use = [&](AiService service){
        return settings.service == service || (settings.play_apart && settings.play_service == service);
    };
    m_local_box->setVisible(in_use(AiService::LOCAL));
    refresh_local_model();
    for (ServiceBox* box : m_boxes){
        box->outer->setVisible(in_use(box->service));
        refresh_service(*box);
        if (in_use(box->service) && page() == Page::SETTINGS){
            load_models(*box);
        }
    }
}

void Panel::refresh_service(ServiceBox& box){
    const Settings& settings = m_service.settings();
    const ChosenModel& chosen = settings.*box.model;
    const ChosenModel& play_chosen = settings.*box.play_model;
    box.key_state->setText(key_state_text(box.secret));
    if (box.service == AiService::CHATGPT){
        const ChatGptAccount account = m_service.chatgpt_account();
        box.sign_in->setVisible(!account.signed_in());
        box.other_account->setVisible(!account.signed_in() && !account.client.isEmpty());
        box.sign_out->setVisible(account.signed_in());
    }
    const bool answers = settings.service == box.service;
    const bool plays = settings.play_apart && settings.play_service == box.service;
    //  (Only what plays asks this service: then only its model is chosen here.)
    box.model_label->setVisible(answers || !plays);
    box.model_choice->setVisible(answers || !plays);
    box.play_row->setVisible(plays);
    fill_models(box, box.model_choice, chosen);
    fill_models(box, box.play_choice, play_chosen);
    const auto show_facts = [&](QLabel* label, bool has_model, AiUse use, const QString& without){
        label->setText(has_model ? model_facts_text(m_service.model_of(box.service, use)) : without);
        label->setVisible(!label->text().isEmpty());
    };
    show_facts(box.model_facts, (answers || !plays) && !chosen.id.isEmpty(), AiUse::CHAT, QString());
    show_facts(
        box.play_facts, !play_chosen.id.isEmpty(), AiUse::PLAY,
        answers ? tr_ui("No model is chosen here: the one above plays.") : QString()
    );
}

void Panel::fill_models(const ServiceBox& box, QComboBox* combo, const ChosenModel& chosen){
    //  Not under the hands of who is typing in it.
    if (combo->lineEdit()->hasFocus() && combo->lineEdit()->isModified()){
        return;
    }
    combo->blockSignals(true);
    combo->clear();
    for (const ModelChoice& model : m_service.service_models(box.service)){
        if (!model.facts.pictures && box.pictures != nullptr && box.pictures->isChecked() && model.id != chosen.id){
            continue;
        }
        combo->addItem(model.name, model.id);
        combo->setItemData(combo->count() - 1, model_facts_text(model.facts), Qt::ToolTipRole);
    }
    const int index = chosen.id.isEmpty() ? -1 : combo->findData(chosen.id);
    combo->setCurrentIndex(index);
    combo->setEditText(index >= 0 ? combo->itemText(index) : chosen.name.isEmpty() ? chosen.id : chosen.name);
    combo->blockSignals(false);
}

void Panel::take_model(ServiceBox& box, QComboBox* combo, ChosenModel& chosen, const QString& picked){
    const QString text = picked.isEmpty() ? combo->currentText().trimmed() : picked;
    const Settings& settings = m_service.settings();
    ChosenModel next;
    bool strange = false;
    if (!text.isEmpty()){
        const std::vector<ModelChoice>& models = m_service.service_models(box.service);
        const auto found = std::find_if(models.begin(), models.end(), [&](const ModelChoice& model){
            return model.id.compare(text, Qt::CaseInsensitive) == 0 || model.name.compare(text, Qt::CaseInsensitive) == 0;
        });
        if (found != models.end()){
            next = ChosenModel{found->id, found->name, found->facts};
        }else if (text == chosen.name || text == chosen.id){
            next = chosen;
        }else if (
            box.service == AiService::OPENROUTER
                ? text.contains('/') && !text.contains(' ')
                : is_openai_model_id(text) && !m_service.lacks_model(box.service, text.toLower())
        ){
            //  A name as the service wants it ("gpt-6-luna-2026-10-01",
            //  "openai/gpt-6.2-sol"), of a model that its list does not have for
            //  us.
            next.id = box.service == AiService::OPENROUTER ? text : text.toLower();
        }else{
            //  Half a name, or something else (a key that was pasted here): what
            //  was chosen stays.
            next = chosen;
            strange = true;
        }
    }else if (combo == box.model_choice || settings.service != box.service){
        //  Emptied. (What plays may have none: then it is the one above.)
        next = m_service.usual_model(box.service);
    }
    const bool chose = strange || !picked.isEmpty() || combo->lineEdit()->isModified();
    combo->lineEdit()->setModified(false);
    if (next.id != chosen.id){
        chosen = next;
        m_service.save_settings();
        hide_result(box);
        services_changed();
    }else{
        //  (Also what came in while the user was typing.)
        fill_models(box, combo, chosen);
    }
    if (chose){
        box.list_note->setText(strange ? tr_ui("There is no such model in the list: your choice stays as it was.") : QString());
        box.list_note->setVisible(strange);
    }
}

//  A result is about the key and the model of then. (Not while a test runs: it
//  says there that it is asking.)
void Panel::hide_result(ServiceBox& box){
    if (box.test->isEnabled()){
        box.result->setVisible(false);
    }
}

void Panel::load_models(ServiceBox& box){
    if (box.asking){
        return;
    }
    if (m_service.has_service_models(box.service)){
        box.list_note->setVisible(false);
        return;
    }
    if (box.service == AiService::CHATGPT ? !m_service.chatgpt_account().signed_in() :
        box.service == AiService::OPENAI && !m_service.secrets().has(box.secret)
    ){
        //  OpenAI gives its list only to who it knows.
        box.list_note->setVisible(false);
        return;
    }
    box.asking = true;
    const std::shared_ptr<bool> alive = m_alive;
    m_service.refresh_service_models(box.service, [this, alive, &box](const QString& error){
        if (!*alive){
            return;
        }
        //  After an error it is asked again when the page is opened again, not
        //  by what refreshes the page now.
        box.list_note->setText(
            error.isEmpty() ? QString() : tr_ui("The list of models did not come in. %1").arg(error)
        );
        box.list_note->setVisible(!error.isEmpty());
        refresh_service(box);
        refresh_models();
        box.asking = false;
    });
}

void Panel::save_key_of(ServiceBox& box){
    const QString key = box.key == nullptr ? QString() : box.key->text().trimmed();
    if (key.isEmpty()){
        return;
    }
    QString error;
    m_service.secrets().set(box.secret, key, error);
    box.key->clear();
    key_changed(
        box,
        !error.isEmpty() ? error :
        m_service.secrets().remembers() ? tr_ui("Saved.") : tr_ui("Kept until you close the program.")
    );
}

void Panel::key_changed(ServiceBox& box, const QString& what){
    m_service.stop_signing_in(box.service);
    if (box.service != AiService::OPENROUTER){
        m_service.forget_service_models(box.service);
    }
    box.key_result->setText(what);
    box.key_result->setVisible(true);
    hide_result(box);
    services_changed();
}

void Panel::test_service(ServiceBox& box){
    save_key_of(box);
    const bool answers = m_service.settings().service == box.service;
    const OtherModel first = m_service.model_of(box.service, answers ? AiUse::CHAT : AiUse::PLAY);
    const OtherModel second = m_service.model_of(box.service, AiUse::PLAY);
    box.result->setText(tr_ui("Asking the model... (it may take a minute)"));
    box.result->setVisible(true);
    box.test->setEnabled(false);
    const std::shared_ptr<bool> alive = m_alive;
    const auto show = [this, &box](const QString& text){
        box.result->setText(text);
        box.result->setVisible(true);
        box.test->setEnabled(true);
        services_changed();
    };
    //  With its name: another one may be chosen by the time that it answers.
    const auto result_of = [](const OtherModel& model, const QString& report, bool ok){
        const QString result = report + "\n" + test_verdict(ok);
        return model.ready() ? model.shown_name() + "\n" + result : result;
    };
    m_service.test_ai(first, [this, alive, first, second, show, result_of](const QString& report, bool ok){
        if (!*alive){
            return;
        }
        const QString above = result_of(first, report, ok);
        if (second.model == first.model || !first.ready()){
            show(above);
            return;
        }
        m_service.test_ai(second, [alive, above, second, show, result_of](const QString& other_report, bool other_ok){
            if (*alive){
                show(above + "\n\n" + result_of(second, other_report, other_ok));
            }
        });
    });
}

QString Panel::key_state_text(Secret secret) const{
    const SecretStore& secrets = m_service.secrets();
    if (secret == Secret::CHATGPT_ACCOUNT && !secrets.locked() && !secrets.unreadable(secret)){
        const ChatGptAccount account = m_service.chatgpt_account();
        return !account.signed_in() ? tr_ui("You are not signed in with ChatGPT.") :
            account.name.isEmpty() ? tr_ui("You are signed in with ChatGPT.") :
            tr_ui("You are signed in with ChatGPT as %1.").arg(account.name);
    }
    if (secrets.has(secret)){
        const QString end = secrets.get(secret).right(4);
        return secrets.remembers()
            ? tr_ui("A key is saved (it ends in ...%1). Enter a new one to replace it.").arg(end)
            : tr_ui(
                "A key is in use (it ends in ...%1). It is not saved: it is gone when you close "
                "the program. Enter a new one to replace it."
            ).arg(end);
    }
    if (secrets.locked()){
        return tr_ui("The keys are locked with your passphrase: enter it below to use them.");
    }
    if (secrets.unreadable(secret) && secret == Secret::CHATGPT_ACCOUNT){
        return tr_ui(
            "You were signed in with another Windows account or on another computer, and that cannot be read here. "
            "Sign in again."
        );
    }
    if (secrets.unreadable(secret)){
        return tr_ui(
            "A key was saved by another Windows account or on another computer and cannot be read here. "
            "Enter it again."
        );
    }
    return secrets.remembers() ? tr_ui("No key is saved.") : tr_ui("No key is in use.");
}

QCheckBox* Panel::make_remember_box(QWidget* parent){
    QCheckBox* box = new QCheckBox("Remember the key on this computer", parent);
    box->setObjectName("ppAssistantCheck");
    box->setAccessibleName("Remember the keys on this computer");
    box->setToolTip(
        "On: the keys are saved, encrypted for your Windows account, and are there at the next start.\n"
        "Off: the keys stay in memory until you close the program and are never written to the disk, so no "
        "other program that runs as you can read them from a file. You enter them again at each start."
    );
    box->setChecked(m_service.secrets().remembers());
    connect(box, &QCheckBox::toggled, this, [this](bool remember){
        QString error;
        m_service.secrets().set_remembers(remember, error);
        refresh_protection();
        refresh_settings_page();
        if (!error.isEmpty()){
            add_note(error);
        }
    });
    m_remember_boxes.push_back(box);
    return box;
}

QLabel* Panel::make_protection_note(QWidget* parent){
    QLabel* note = make_label(parent, "ppAssistantSmall", m_service.secrets().protection_text());
    m_protection_notes.push_back(note);
    return note;
}

QWidget* Panel::make_passphrase_box(QWidget* parent){
    PassphraseBox p;
    p.box = new QWidget(parent);
    QVBoxLayout* layout = new QVBoxLayout(p.box);
    layout->setContentsMargins(0, 4, 0, 0);
    layout->setSpacing(6);
    p.state = make_label(p.box, "ppAssistantSmall", QString());
    layout->addWidget(p.state);
    p.field = new QLineEdit(p.box);
    p.field->setObjectName("ppAssistantField");
    p.field->setEchoMode(QLineEdit::Password);
    p.field->setAccessibleName("Passphrase of the keys");
    layout->addWidget(p.field);
    QHBoxLayout* buttons = new QHBoxLayout();
    buttons->setSpacing(8);
    p.set = make_button(p.box, "ppSecondary", "Lock with this passphrase");
    p.unlock = make_button(p.box, "ppPrimary", "Unlock");
    p.remove = make_button(p.box, "ppSecondary", "Remove the passphrase");
    p.forget = make_button(p.box, "ppSecondary", "Forgot it");
    p.forget->setToolTip(tr_ui("Removes the locked keys and the passphrase from this computer: you enter the keys again."));
    buttons->addWidget(p.unlock);
    buttons->addWidget(p.set);
    buttons->addWidget(p.remove);
    buttons->addWidget(p.forget);
    buttons->addStretch(1);
    layout->addLayout(buttons);
    p.result = make_label(p.box, "ppAssistantSmall", QString());
    p.result->setVisible(false);
    layout->addWidget(p.result);
    m_passphrase_boxes.push_back(p);

    QLineEdit* field = p.field;
    QLabel* result = p.result;
    const auto done = [this, field, result](bool ok, const QString& success, const QString& error){
        field->clear();
        result->setText(ok ? tr_ui(success) : tr_ui(error));
        result->setVisible(true);
        refresh_protection();
        refresh_settings_page();
        refresh_send_button();
        if (ok && page() == Page::CONNECT && m_service.has_ai(AiUse::CHAT)){
            show_page(Page::CHAT);
        }
    };
    connect(p.set, &QPushButton::clicked, this, [this, field, done](bool){
        QString error;
        const bool ok = m_service.secrets().set_passphrase(field->text(), error);
        done(ok, "The keys are locked with the passphrase. At the next start, AIPlaysAll asks for it here.", error);
    });
    connect(p.field, &QLineEdit::returnPressed, this, [this, p]{
        (m_service.secrets().locked() ? p.unlock : p.set)->click();
    });
    connect(p.unlock, &QPushButton::clicked, this, [this, field, done](bool){
        QString error;
        const bool ok = m_service.secrets().unlock(field->text(), error);
        done(ok, "The keys are open until you close the program.", error);
    });
    connect(p.remove, &QPushButton::clicked, this, [this, done](bool){
        QString error;
        const bool ok = m_service.secrets().set_passphrase(QString(), error);
        done(ok, "The passphrase is removed: the keys are encrypted with your Windows account only.", error);
    });
    connect(p.forget, &QPushButton::clicked, this, [this, done](bool){
        QString error;
        const bool ok = m_service.secrets().forget_locked(error);
        done(ok, "The locked keys and the passphrase are removed. Enter the key again.", error);
    });
    refresh_protection();
    return p.box;
}

void Panel::refresh_protection(){
    const SecretStore& secrets = m_service.secrets();
    for (QCheckBox* box : m_remember_boxes){
        box->blockSignals(true);
        box->setChecked(secrets.remembers());
        box->setEnabled(!secrets.locked());
        box->blockSignals(false);
    }
    for (QLabel* note : m_protection_notes){
        note->setText(secrets.protection_text());
    }
    const bool supported = SecretStore::passphrase_supported();
    for (const PassphraseBox& p : m_passphrase_boxes){
        //  Only where it means something: Windows, and keys on the disk.
        p.box->setVisible(supported && (secrets.remembers() || secrets.locked()));
        const bool locked = secrets.locked();
        const bool has = secrets.has_passphrase();
        if (locked){
            p.state->setText(tr_ui("The keys are locked with your passphrase. Enter it to use them."));
            p.field->setPlaceholderText(tr_ui("Passphrase"));
        }else if (has){
            p.state->setText(tr_ui("The keys are locked with a passphrase too. Enter a new one to change it."));
            p.field->setPlaceholderText(tr_ui("New passphrase"));
        }else{
            p.state->setText(tr_ui(
                "Optional: lock the keys with a passphrase as well. Another program that runs as you then also "
                "needs it; you enter it at each start. At least 8 characters. Forgotten, the keys have to be "
                "entered again."
            ));
            p.field->setPlaceholderText(tr_ui("New passphrase"));
        }
        p.unlock->setVisible(locked);
        p.forget->setVisible(locked);
        p.set->setVisible(!locked);
        p.set->setText(tr_ui(has ? "Change the passphrase" : "Lock with this passphrase"));
        p.remove->setVisible(!locked && has);
    }
}

void Panel::refresh_settings_page(){
    SecretStore& secrets = m_service.secrets();
    m_key_state->setText(key_state_text(Secret::CLAUDE_API_KEY));
    if (secrets.has(Secret::GITHUB_TOKEN)){
        m_token_state->setText(tr_ui("A token is saved (it ends in ...%1).").arg(secrets.get(Secret::GITHUB_TOKEN).right(4)));
    }else if (secrets.locked()){
        m_token_state->setText("The keys are locked with your passphrase.");
    }else if (secrets.unreadable(Secret::GITHUB_TOKEN)){
        m_token_state->setText("A token was saved by another Windows account and cannot be read here. Enter it again.");
    }else{
        m_token_state->setText("No token is saved: the AI can read the source, not commit.");
    }
    m_api_workspace->setText(m_service.settings().api_workspace_id);
    refresh_workspace_note();
    refresh_services();
    const Repository repository = m_service.repository();
    m_owner->setText(repository.owner);
    m_repository->setText(repository.name);
    m_branch->setText(repository.base_branch);
    const int effort = m_effort->findData(m_service.settings().chat_effort);
    m_effort->setCurrentIndex(effort < 0 ? 0 : effort);
    m_ask_at->blockSignals(true);
    m_ask_at->setValue(m_service.settings().ask_at_usd);
    m_ask_at->blockSignals(false);
    m_day_limit->blockSignals(true);
    m_day_limit->setValue(m_service.settings().day_limit_usd);
    m_day_limit->blockSignals(false);
    m_month_limit->blockSignals(true);
    m_month_limit->setValue(m_service.settings().month_limit_usd);
    m_month_limit->blockSignals(false);
    {
        const QDate today = QDate::currentDate();
        m_spent->setText(
            tr_ui("Spent so far, estimated: $%1 today, $%2 this month.").arg(
                QString::number(m_service.spending().day(today), 'f', 2),
                QString::number(m_service.spending().month(today), 'f', 2)
            )
        );
    }
    {
        int index = m_watch->findData(m_service.settings().watch_minutes);
        if (index < 0){
            //  A number set in the file by hand: shown as it is.
            m_watch->addItem(tr_ui("Every %1 minutes").arg(m_service.settings().watch_minutes), m_service.settings().watch_minutes);
            index = m_watch->count() - 1;
        }
        m_watch->setCurrentIndex(index);
    }
    refresh_models();
}

void Panel::refresh_meter(){
    const Agent& agent = m_service.agent();
    if (agent.usage().requests == 0){
        m_meter->setText(QString());
        m_meter->setToolTip(QString());
        return;
    }
    m_meter->setText(usage_text(agent.usage()));
    const OtherModel other = m_service.other_model(AiUse::CHAT);
    if (other.service == AiService::CHATGPT){
        m_meter->setToolTip(
            tr_ui(
                "What this conversation used so far. It counts toward your ChatGPT plan. Each message sends the "
                "conversation along again, now about %1 tokens: a new chat starts small."
            ).arg(QString::number(agent.conversation_tokens()))
        );
        return;
    }
    if (other.service == AiService::OPENAI){
        m_meter->setToolTip(
            tr_ui(
                "What this conversation used so far, and what that costs at OpenAI's prices of December 2026 (an "
                "estimate: the bill is OpenAI's). Each message sends the conversation along again, now about %1 "
                "tokens: a new chat starts small."
            ).arg(QString::number(agent.conversation_tokens()))
        );
        return;
    }
    if (other.service == AiService::OPENROUTER){
        m_meter->setToolTip(
            tr_ui(
                "What this conversation used so far, and what that costs, as OpenRouter says it or at the prices it "
                "lists (an estimate: the bill is OpenRouter's). Each message sends the conversation along again, "
                "now about %1 tokens: a new chat starts small."
            ).arg(QString::number(agent.conversation_tokens()))
        );
        return;
    }
    if (other.active()){
        m_meter->setToolTip(
            tr_ui(
                "What this conversation used so far, and what that costs at the price in the settings (an "
                "estimate). Each message sends the conversation along again, now about %1 tokens: a new chat "
                "starts small."
            ).arg(QString::number(agent.conversation_tokens()))
        );
        return;
    }
    m_meter->setToolTip(
        tr_ui(
            "What this conversation used so far, and what that costs at Anthropic's public prices (an "
            "estimate: the bill is Anthropic's). Each message sends the conversation along again, now about "
            "%1 tokens: a new chat starts small."
        ).arg(QString::number(agent.conversation_tokens()))
    );
}

void Panel::refresh_send_button(){
    const bool busy = m_service.agent().busy();
    m_send->setText(busy ? "Stop" : "Send");
    m_send->setEnabled(busy || !m_input->toPlainText().trimmed().isEmpty());
    m_model->setEnabled(!busy && !m_service.other_model(AiUse::CHAT).active());
    m_new_chat->setEnabled(!m_service.agent().empty() || busy);
}

void Panel::refresh_empty_state(){
    m_empty->setVisible(m_service.agent().empty() && !m_service.agent().busy() && m_rows->count() <= 2);
}

Panel::Page Panel::page() const{
    switch (m_pages->currentIndex()){
    case 1:
        return Page::CONNECT;
    case 2:
        return Page::SETTINGS;
    default:
        return Page::CHAT;
    }
}

void Panel::show_page(Page target){
    m_settings_button->setChecked(target == Page::SETTINGS);
    switch (target){
    case Page::CHAT:
        m_pages->setCurrentIndex(0);
        break;
    case Page::CONNECT:
        m_key_error->setVisible(false);
        m_pages->setCurrentIndex(1);
        break;
    case Page::SETTINGS:
        m_key_result->setVisible(false);
        for (ServiceBox* box : m_boxes){
            if (!m_service.signing_in(box->service)){
                box->key_result->setVisible(false);
            }
            hide_result(*box);
        }
        //  (First the page: what it shows is only loaded for an open page.)
        m_pages->setCurrentIndex(2);
        refresh_settings_page();
        break;
    }
}

void Panel::show_start_page(){
    //  (Another AI that still misses something: the chat says what. The page to
    //  connect is about a key of Claude.)
    const bool chosen = m_service.has_ai(AiUse::CHAT) || m_service.other_model(AiUse::CHAT).active();
    show_page(chosen ? Page::CHAT : Page::CONNECT);
}

void Panel::focus_input(){
    if (page() == Page::CONNECT){
        m_key_field->setFocus(Qt::OtherFocusReason);
    }else if (page() == Page::CHAT){
        m_input->setFocus(Qt::OtherFocusReason);
    }
}

void Panel::set_input(const QString& text){
    m_input->setPlainText(text);
    QTextCursor cursor = m_input->textCursor();
    cursor.movePosition(QTextCursor::End);
    m_input->setTextCursor(cursor);
}

void Panel::refresh_local_model(){
    const Settings& settings = m_service.settings();
    if (!m_local_url->hasFocus()){
        m_local_url->setText(settings.local_url);
    }
    {
        const QString address = normalize_local_url(settings.local_url);
        int preset = m_local_server->count() - 1;
        for (int index = 0; index < m_local_server->count() - 1; index++){
            if (m_local_server->itemData(index).toString() == address){
                preset = index;
            }
        }
        m_local_server->setCurrentIndex(preset);
    }
    if (!(m_local_model->lineEdit()->hasFocus() && m_local_model->lineEdit()->isModified())){
        m_local_model->blockSignals(true);
        m_local_model->clear();
        for (const ModelChoice& model : m_service.local_models()){
            m_local_model->addItem(model.id, model.id);
        }
        m_local_model->setEditText(settings.local_model);
        m_local_model->blockSignals(false);
    }
    const QString key = m_service.secrets().get(Secret::LOCAL_MODEL_KEY);
    m_local_key_state->setText(
        key.isEmpty()
            ? tr_ui("No key: most local servers need none.")
            : tr_ui("A key is saved (it ends in ...%1). Enter a new one to replace it.").arg(key.right(4))
    );
    const auto show_price = [](QLineEdit* edit, double usd){
        if (!edit->hasFocus()){
            edit->setText(usd < 0 ? QString() : QString::number(usd, 'g', 10));
        }
    };
    show_price(m_local_input_usd, settings.local_input_usd);
    show_price(m_local_output_usd, settings.local_output_usd);
    refresh_local_note();
}

void Panel::refresh_local_note(){
    const Settings& settings = m_service.settings();
    OtherModel local;
    local.service = AiService::LOCAL;
    local.base_url = normalize_local_url(settings.local_url);
    local.input_usd = settings.local_input_usd;
    local.output_usd = settings.local_output_usd;
    QStringList lines;
    if (!local.base_url.isEmpty()){
        const bool own = on_own_network(local.base_url);
        if (local.price() == OtherModel::Price::UNKNOWN){
            lines.append(own
                ? tr_ui("Fill in both prices (0: free). Until then the cost limits do not count this model.")
                : tr_ui(
                    "This address is not on your own network, so it can cost money. Fill in both prices (0: "
                    "free). Until then the cost limits do not count this model."
                )
            );
        }
        if (!own && local.base_url.startsWith("http://")){
            lines.append(tr_ui(
                "This address starts with http://, not https://: others can read what you send on its way, the "
                "key too."
            ));
        }
    }
    m_local_note->setText(lines.join("\n"));
    m_local_note->setVisible(!lines.isEmpty());
}

void Panel::save_local_price(){
    Settings& settings = m_service.settings();
    bool all_read = true;
    const auto read = [&all_read](const QLineEdit* edit, double& usd){
        //  "0.10", "0,10", "$0.10".
        const QString text = edit->text().trimmed().remove('$').trimmed().replace(',', '.');
        if (text.isEmpty()){
            usd = -1;
            return;
        }
        bool number = false;
        const double entered = text.toDouble(&number);
        if (!number || !(entered >= 0 && entered <= 10000)){
            all_read = false;
            return;
        }
        usd = entered;
    };
    double input_usd = settings.local_input_usd;
    double output_usd = settings.local_output_usd;
    read(m_local_input_usd, input_usd);
    read(m_local_output_usd, output_usd);
    if (!all_read){
        m_local_note->setText(tr_ui("That is not a price: enter a number like 0.10."));
        m_local_note->setVisible(true);
        return;
    }
    if (input_usd != settings.local_input_usd || output_usd != settings.local_output_usd){
        settings.local_input_usd = input_usd;
        settings.local_output_usd = output_usd;
        m_service.save_settings();
    }
    refresh_local_note();
}

void Panel::save_local_model(){
    Settings& settings = m_service.settings();
    QString address = m_local_url->text().trimmed();
    const QString normalized = normalize_local_url(address);
    if (!normalized.isEmpty()){
        address = normalized;
        m_local_url->setText(address);
    }
    const QString model = m_local_model->currentText().trimmed();
    m_local_model->lineEdit()->setModified(false);
    if (address == settings.local_url && model == settings.local_model){
        return;
    }
    settings.local_url = address;
    settings.local_model = model;
    //  The price was of the model before.
    settings.local_input_usd = -1;
    settings.local_output_usd = -1;
    m_local_input_usd->clear();
    m_local_output_usd->clear();
    m_service.save_settings();
    if (!address.isEmpty() && normalized.isEmpty()){
        m_local_result->setText(tr_ui("That is not an address: enter one like http://localhost:11434."));
        m_local_result->setVisible(true);
    }
    refresh_local_model();
    refresh_models();
    refresh_send_button();
}

void Panel::refresh_workspace_note(){
    const QString id = m_service.settings().api_workspace_id;
    //  What the Console shows as a workspace's ID starts like this; a name
    //  entered instead would only come back as an error of the API.
    const bool odd = !id.isEmpty() && !id.startsWith("wrkspc_");
    if (odd){
        m_api_workspace_note->setText(
            "A workspace ID starts with wrkspc_ (the Console's page Workspaces shows it), not with the "
            "workspace's name."
        );
    }
    m_api_workspace_note->setVisible(odd);
}

//  A key of Claude was entered on the page for it: Claude is the choice then.
void Panel::use_claude(){
    if (m_service.settings().service != AiService::CLAUDE){
        m_service.settings().service = AiService::CLAUDE;
        m_service.save_settings();
        services_changed();
    }
}

void Panel::save_key(){
    const QString key = m_key_field->text().trimmed();
    if (key.isEmpty()){
        m_key_error->setText("Paste your API key in the box first.");
        m_key_error->setVisible(true);
        return;
    }
    QString error;
    m_service.secrets().set(Secret::CLAUDE_API_KEY, key, error);
    m_key_field->clear();
    if (!error.isEmpty()){
        //  Kept for this run all the same.
        add_note(error);
    }
    use_claude();
    show_page(Page::CHAT);
    refresh_send_button();
    focus_input();
}

//  Keeps the key, asks the Claude API which models it can use, and opens the
//  chat when that worked. A key the API turns down is forgotten again and
//  stays in the box, with the API's answer under it.
void Panel::test_key(){
    const QString key = m_key_field->text().trimmed();
    if (key.isEmpty()){
        m_key_error->setText("Paste your API key in the box first.");
        m_key_error->setVisible(true);
        return;
    }
    QString error;
    m_service.secrets().set(Secret::CLAUDE_API_KEY, key, error);
    if (!error.isEmpty()){
        //  Kept for this run all the same.
        add_note(error);
    }
    m_key_error->setText("Asking the Claude API...");
    m_key_error->setVisible(true);
    const std::shared_ptr<bool> alive = m_alive;
    m_service.refresh_models([this, alive, key](const QString& answer){
        if (!*alive){
            return;
        }
        if (!answer.isEmpty()){
            //  Only the key that was tested: another may have been saved since.
            if (m_service.secrets().get(Secret::CLAUDE_API_KEY) == key){
                QString ignored;
                m_service.secrets().set(Secret::CLAUDE_API_KEY, QString(), ignored);
            }
            m_key_error->setText(answer);
            m_key_error->setVisible(true);
            refresh_send_button();
            return;
        }
        m_key_field->clear();
        m_key_error->setVisible(false);
        use_claude();
        refresh_models();
        add_note(tr_ui("The key works: it can use %1 models.").arg(QString::number(m_service.models().size())));
        show_page(Page::CHAT);
        refresh_send_button();
        focus_input();
    });
}

void Panel::send(const QString& text){
    if (m_service.agent().busy() || text.trimmed().isEmpty()){
        return;
    }
    if (!m_service.has_ai(AiUse::CHAT)){
        //  Another AI is chosen, and something is missing there: that page says
        //  what.
        show_page(m_service.other_model(AiUse::CHAT).active() ? Page::SETTINGS : Page::CONNECT);
        return;
    }
    show_page(Page::CHAT);
    close_open_cards();
    add_user_message(text.trimmed());
    m_service.ask(text.trimmed());
    refresh_send_button();
    refresh_empty_state();
}

void Panel::send_from_input(){
    const QString text = m_input->toPlainText().trimmed();
    if (text.isEmpty() || m_service.agent().busy()){
        return;
    }
    m_input->clear();
    send(text);
}

void Panel::start_new_chat(){
    const size_t changes = m_service.workspace().changes().size();
    if (changes > 0){
        //  Asked in the panel of the window, not in a window of its own.
        QPointer<Panel> self(this);
        confirm_in_panel(
            window(), tr_ui("New chat"),
            (changes == 1
                ? tr_ui("This conversation changed 1 file without committing.")
                : tr_ui("This conversation changed %1 files without committing.").arg(QString::number(changes))
            ) + " " + tr_ui("A new chat forgets those changes.") + "\n\n" + tr_ui("Start a new chat?"),
            tr_ui("New chat"),
            [self]{
                if (self != nullptr){
                    self->begin_new_chat();
                }
            }
        );
        return;
    }
    begin_new_chat();
}
void Panel::begin_new_chat(){
    m_service.new_conversation();
    clear_conversation();
    refresh_meter();
    refresh_send_button();
    refresh_empty_state();
    show_start_page();
    focus_input();
}

void Panel::add_row(QWidget* widget, Qt::Alignment alignment){
    //  In front of the stretch that keeps the rows at the top.
    m_rows->insertWidget(m_rows->count() - 1, widget, 0, alignment);
    m_empty->setVisible(false);
}

void Panel::add_user_message(const QString& text){
    add_row(new BubbleRow(m_rows_widget, text));
    scroll_to_end();
}

void Panel::add_note(const QString& text){
    add_row(make_label(m_rows_widget, "ppToolLine", text));
}

Panel::Card* Panel::add_card(const QString& kind, const QString& title, const QString& text){
    Card* card = new Card(m_rows_widget, kind, title, text);
    add_row(card);
    return card;
}

void Panel::close_open_cards(){
    //  (A card's answer can end a turn, which comes back here: the list is
    //  taken first.)
    std::vector<Card*> cards = std::move(m_open_cards);
    m_open_cards.clear();
    for (Card* card : cards){
        if (card->resolved()){
            continue;
        }
        if (card->on_dismiss){
            card->on_dismiss();
        }else{
            card->resolve(QString());
        }
    }
}

void Panel::clear_conversation(){
    m_open_cards.clear();
    m_tool_lines.clear();
    m_tool_texts.clear();
    m_answer = nullptr;
    m_answer_text.clear();
    m_status->setVisible(false);
    //  All rows but the first (what to ask) and the last (the stretch).
    while (m_rows->count() > 2){
        QLayoutItem* item = m_rows->takeAt(1);
        if (item->widget() != nullptr){
            item->widget()->deleteLater();
        }
        delete item;
    }
}

void Panel::scroll_to_end(){
    //  Now, and again whenever the rows change size (see the scroll bar's
    //  handlers).
    m_at_end = true;
    QScrollBar* bar = m_scroll->verticalScrollBar();
    bar->setValue(bar->maximum());
}

void Panel::render_answer(){
    m_render_timer->stop();
    if (m_answer_text.trimmed().isEmpty()){
        if (m_answer != nullptr){
            m_answer->clear();
        }
        return;
    }
    if (m_answer == nullptr){
        TextView* view = new TextView(m_rows_widget);
        m_answer = view;
        add_row(view);
        m_status->setVisible(false);
    }
    show_markdown(*m_answer, m_answer_text);
    static_cast<TextView*>(m_answer)->fit();
}

void Panel::changeEvent(QEvent* event){
    QWidget::changeEvent(event);
    //  The colors of the answers follow the theme: the text by itself, the
    //  backgrounds of their code by showing them again. Once the theme is
    //  all there, and once for the several events one change of it sends.
    const bool theme_changed = event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange;
    if (!theme_changed || m_rows_widget == nullptr || m_recolor_pending){
        return;
    }
    m_recolor_pending = true;
    const std::shared_ptr<bool> alive = m_alive;
    QTimer::singleShot(0, this, [this, alive]{
        if (!*alive){
            return;
        }
        m_recolor_pending = false;
        for (QSyntaxHighlighter* colors : window()->findChildren<QSyntaxHighlighter*>()){
            colors->rehighlight();
        }
        for (QTextBrowser* view : m_rows_widget->findChildren<QTextBrowser*>()){
            const QVariant markdown = view->property(MARKDOWN_PROPERTY);
            if (!markdown.isValid()){
                continue;
            }
            show_markdown(*view, markdown.toString());
            if (TextView* text = dynamic_cast<TextView*>(view)){
                text->fit();
            }
        }
    });
}

bool Panel::eventFilter(QObject* object, QEvent* event){
    if (object == m_input && event->type() == QEvent::KeyPress){
        const QKeyEvent* key = static_cast<QKeyEvent*>(event);
        const bool enter = key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter;
        //  Enter sends; with Shift it is a new line.
        if (enter && !(key->modifiers() & Qt::ShiftModifier)){
            if (!m_service.agent().busy()){
                send_from_input();
            }
            return true;
        }
    }
    return QWidget::eventFilter(object, event);
}



}
}
}
