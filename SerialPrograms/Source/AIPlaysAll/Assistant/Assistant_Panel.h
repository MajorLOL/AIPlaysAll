/*  AIPlaysAll Assistant: Panel
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The panel at the right of the main window: the conversation with Claude,
 *  the box to write in, and behind its "Settings" the key, the model and
 *  the repository. Without a key it shows how to connect.
 *
 *  It shows what the service does and hands it what the user asks: the
 *  conversation itself, the tools and the keys are the service's.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Assistant_Panel_H
#define PokemonAutomation_AIPlaysAll_Assistant_Panel_H

#include <functional>
#include <map>
#include <memory>
#include <vector>
#include <QString>
#include <QWidget>
#include "Assistant_Service.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QTextBrowser;
class QTimer;
class QVBoxLayout;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


//  Puts Markdown into a text view the way the panel shows Claude's answers:
//  headings no larger than the text needs, code on its own background.
void show_markdown(QTextBrowser& view, const QString& markdown);

//  A window with the changes of the conversation as "-" and "+" lines.
void show_changes_window(QWidget* parent, const QString& diff);


class Panel : public QWidget{
public:
    static constexpr int MIN_WIDTH = 340;
    static constexpr int MAX_WIDTH = 1000;

    Panel(QWidget& parent, Service& service);
    ~Panel();

    enum class Page{
        CHAT,
        CONNECT,
        SETTINGS,
    };
    //  The page that fits: the chat with a key, how to connect without.
    void show_start_page();
    void show_page(Page page);
    Page page() const;

    void focus_input();
    //  Whether a program runs in the main window, and what the window says
    //  of it ("Running AI Plays  1:23"): shown along the top of the panel
    //  while it runs, so that a run is seen with the panel open too.
    void set_program_state(bool running, const QString& text);
    //  For the tests: the line along the top (empty: not shown).
    QString program_state_text() const;
    void set_input(const QString& text);
    //  As if the user wrote it and pressed Enter.
    void send(const QString& text);

    //  Called when the user closes the panel with its own button.
    std::function<void()> on_close;

protected:
    virtual void changeEvent(QEvent* event) override;
    virtual bool eventFilter(QObject* object, QEvent* event) override;

private:
    class Card;
    struct ServiceBox;

    QWidget* make_header();
    QWidget* make_chat_page();
    QWidget* make_connect_page();
    QWidget* make_settings_page();

    void connect_agent();
    void refresh_models();
    void refresh_settings_page();
    //  The box "Remember the key on this computer", and the note under it.
    QCheckBox* make_remember_box(QWidget* parent);
    QLabel* make_protection_note(QWidget* parent);
    //  The passphrase of the keys (optional, Windows only): set, change,
    //  remove, and unlock at a new start. On the page of the first key and on
    //  the settings, like the box above.
    QWidget* make_passphrase_box(QWidget* parent);
    void refresh_protection();
    void refresh_meter();
    void refresh_send_button();
    void refresh_empty_state();

    //  The conversation as it is shown.
    void add_row(QWidget* widget, Qt::Alignment alignment = Qt::Alignment());
    void add_user_message(const QString& text);
    void add_note(const QString& text);
    Card* add_card(const QString& kind, const QString& title, const QString& text);
    void close_open_cards();
    void clear_conversation();
    void scroll_to_end();
    void render_answer();

    void send_from_input();
    void start_new_chat();
    void begin_new_chat();
    void save_key();
    void test_key();
    void use_claude();
    //  Whether there is such a key, for the line above its field.
    QString key_state_text(Secret secret) const;
    void refresh_workspace_note();
    //  "AI services": who answers, and what each service needs for that.
    QWidget* make_service_box(QWidget* parent, ServiceBox& box);
    //  Its field for a key, with the buttons under it.
    void add_key_field(ServiceBox& box, QVBoxLayout* layout);
    //  Of ChatGPT: the buttons to sign in and out.
    void add_account_buttons(ServiceBox& box, QVBoxLayout* layout);
    //  Signs in with the browser. "another": at ChatGPT, not with the account of
    //  the last time.
    void sign_in(ServiceBox& box, bool another);
    //  The user chose a service for everything, or for what plays.
    void choose_services();
    //  All of "AI services", as the settings have it.
    void refresh_services();
    //  After a change of who answers: the rest of the panel follows.
    void services_changed();
    void refresh_service(ServiceBox& box);
    //  Asks the service for its models, unless the panel has them.
    void load_models(ServiceBox& box);
    //  The list of models of one of its two choices, as the settings have it.
    void fill_models(const ServiceBox& box, QComboBox* combo, const ChosenModel& chosen);
    //  What the user picked or typed in that list.
    void take_model(ServiceBox& box, QComboBox* combo, ChosenModel& chosen, const QString& picked = QString());
    void hide_result(ServiceBox& box);
    void save_key_of(ServiceBox& box);
    //  Another key, or none.
    void key_changed(ServiceBox& box, const QString& what);
    void test_service(ServiceBox& box);
    //  The part of the settings for a local model, as the settings have it.
    void refresh_local_model();
    //  Takes what is in the fields of the local model into the settings.
    void save_local_model();
    //  And what is in the fields of its price.
    void save_local_price();
    //  What to know about its address: what it costs, and who can read along.
    void refresh_local_note();
    //  Under the empty chat: where what is written goes.
    void refresh_where_it_goes();

private:
    Service& m_service;
    std::shared_ptr<bool> m_alive;

    QStackedWidget* m_pages = nullptr;
    QComboBox* m_model = nullptr;
    QPushButton* m_new_chat = nullptr;
    QPushButton* m_settings_button = nullptr;
    QLabel* m_run_line = nullptr;

    //  The chat.
    QScrollArea* m_scroll = nullptr;
    //  The conversation is scrolled to its end, and stays there.
    bool m_at_end = true;
    //  The answers are about to be shown again in the colors of a new theme.
    bool m_recolor_pending = false;
    QWidget* m_rows_widget = nullptr;
    QVBoxLayout* m_rows = nullptr;
    QWidget* m_empty = nullptr;
    QLabel* m_where_it_goes = nullptr;
    QLabel* m_status = nullptr;
    QPlainTextEdit* m_input = nullptr;
    QPushButton* m_send = nullptr;
    QLabel* m_meter = nullptr;
    QTimer* m_render_timer = nullptr;

    //  The answer that is coming in: its view (made with its first text)
    //  and its text so far.
    QTextBrowser* m_answer = nullptr;
    QString m_answer_text;
    //  The lines of the tool calls under way, by the call's id.
    std::map<QString, QLabel*> m_tool_lines;
    std::map<QString, QString> m_tool_texts;
    //  Cards that wait for the user.
    std::vector<Card*> m_open_cards;

    //  How to connect.
    QLineEdit* m_key_field = nullptr;
    QLabel* m_key_error = nullptr;

    //  The settings: AI services.
    QComboBox* m_service_choice = nullptr;
    QComboBox* m_play_choice = nullptr;
    //  A service with a key or an account, and a list of models.
    struct ServiceBox{
        AiService service;
        Secret secret;
        ChosenModel Settings::* model;
        ChosenModel Settings::* play_model;

        QWidget* outer = nullptr;
        QLabel* key_state = nullptr;
        //  (Not of ChatGPT: it has the three buttons.)
        QLineEdit* key = nullptr;
        QPushButton* sign_in = nullptr;
        QPushButton* other_account = nullptr;
        QPushButton* sign_out = nullptr;
        QLabel* key_result = nullptr;
        QLabel* model_label = nullptr;
        QComboBox* model_choice = nullptr;
        QLabel* model_facts = nullptr;
        //  Only when what plays asks this service as well, but may have another
        //  model.
        QWidget* play_row = nullptr;
        QComboBox* play_choice = nullptr;
        QLabel* play_facts = nullptr;
        //  Only at OpenRouter: the models of OpenAI all see pictures.
        QCheckBox* pictures = nullptr;
        QLabel* list_note = nullptr;
        QPushButton* test = nullptr;
        QLabel* result = nullptr;
        //  Its list was asked for and did not come in yet.
        bool asking = false;
    };
    ServiceBox m_openai{
        AiService::OPENAI, Secret::OPENAI_KEY, &Settings::openai_model, &Settings::openai_play_model
    };
    ServiceBox m_chatgpt{
        AiService::CHATGPT, Secret::CHATGPT_ACCOUNT, &Settings::chatgpt_model, &Settings::chatgpt_play_model
    };
    ServiceBox m_openrouter{
        AiService::OPENROUTER, Secret::OPENROUTER_KEY, &Settings::openrouter_model, &Settings::openrouter_play_model
    };
    ServiceBox* const m_boxes[3] = {&m_chatgpt, &m_openai, &m_openrouter};
    //  Where the user sees how much of a ChatGPT plan is used: under the box to
    //  write in, while the chat runs on it.
    QWidget* m_plan_row = nullptr;
    //  A local model.
    QWidget* m_local_box = nullptr;
    QComboBox* m_local_server = nullptr;
    QLineEdit* m_local_url = nullptr;
    QComboBox* m_local_model = nullptr;
    QLineEdit* m_local_key = nullptr;
    QLabel* m_local_key_state = nullptr;
    QLineEdit* m_local_input_usd = nullptr;
    QLineEdit* m_local_output_usd = nullptr;
    QLabel* m_local_note = nullptr;
    QLabel* m_local_result = nullptr;

    //  The settings.
    QLabel* m_key_state = nullptr;
    QLineEdit* m_key_replace = nullptr;
    QLabel* m_key_result = nullptr;
    QLineEdit* m_api_workspace = nullptr;
    QLabel* m_api_workspace_note = nullptr;
    QComboBox* m_effort = nullptr;
    QDoubleSpinBox* m_ask_at = nullptr;
    QDoubleSpinBox* m_day_limit = nullptr;
    QDoubleSpinBox* m_month_limit = nullptr;
    QLabel* m_spent = nullptr;
    QComboBox* m_watch = nullptr;
    QLabel* m_token_state = nullptr;
    QLineEdit* m_token_field = nullptr;
    QLineEdit* m_owner = nullptr;
    QLineEdit* m_repository = nullptr;
    QLineEdit* m_branch = nullptr;
    QLabel* m_model_hint = nullptr;

    //  The choice to keep the keys in the file or in memory only, and the
    //  note on how they are kept: on the page of the first key and on the
    //  settings.
    std::vector<QCheckBox*> m_remember_boxes;
    std::vector<QLabel*> m_protection_notes;
    struct PassphraseBox{
        QWidget* box;
        QLabel* state;
        QLineEdit* field;
        QPushButton* set;
        QPushButton* unlock;
        QPushButton* remove;
        QPushButton* forget;
        QLabel* result;
    };
    std::vector<PassphraseBox> m_passphrase_boxes;
};



}
}
}
#endif
