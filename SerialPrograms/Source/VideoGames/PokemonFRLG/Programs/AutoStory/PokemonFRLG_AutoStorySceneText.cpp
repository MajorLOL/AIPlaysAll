/*  Pokemon FRLG AutoStory Scene Text
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll's own file.
 *
 */

#include <algorithm>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonFRLG_AutoStorySceneText.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

namespace{


bool is_letter(char ch){
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
}
char lower(char ch){
    return ch >= 'A' && ch <= 'Z' ? (char)(ch - 'A' + 'a') : ch;
}

//  Only the letters and digits: the marks between them are read wrong the most.
std::string letters_of(const std::string& text){
    std::string ret;
    ret.reserve(text.size());
    for (char ch : text){
        if (is_letter(ch)){
            ret += lower(ch);
        }
    }
    return ret;
}

//  Something is written there. The white floor of the S.S. Anne looks like a
//  text box too, and reads as a few marks.
bool says_something(const std::string& text){
    size_t letters = 0;
    size_t others = 0;
    for (char ch : text){
        if (is_letter(ch)){
            letters++;
        }else if (ch != ' '){
            others++;
        }
    }
    return letters >= 2 && letters >= others;
}

//  How many letters have to be changed, added or left out to make "a" of the
//  beginning of "b" ("whole": of all of "b").
size_t letters_apart(const std::string& a, const std::string& b, bool whole){
    //  A row of the edit distance per letter of "b".
    std::vector<size_t> row(a.size() + 1);
    for (size_t index = 0; index < row.size(); index++){
        row[index] = index;
    }
    size_t best = row.back();
    for (size_t at = 0; at < b.size(); at++){
        size_t diagonal = row[0];
        row[0] = at + 1;
        for (size_t index = 1; index < row.size(); index++){
            const size_t above = row[index];
            row[index] = std::min({row[index - 1] + 1, above + 1, diagonal + (a[index - 1] == b[at] ? 0 : 1)});
            diagonal = above;
        }
        best = std::min(best, row.back());
    }
    return whole ? row.back() : best;
}

//  "a" is how "b" begins.
bool begins_with(const std::string& b, const std::string& a){
    return letters_apart(a, b, false) * 100 <= a.size() * 15;
}

std::vector<std::string> words_of(const std::string& text){
    std::vector<std::string> words;
    std::string word;
    for (char ch : text + " "){
        if (ch != ' ' && ch != '\n' && ch != '\r'){
            word += ch;
        }else if (!word.empty()){
            words.push_back(std::move(word));
            word.clear();
        }
    }
    return words;
}

//  How many words at the start of "next" are the end of "before": the line
//  that stayed in the box when it scrolled.
size_t words_kept(const std::vector<std::string>& next, const std::string& before){
    std::string before_backwards = letters_of(before);
    std::reverse(before_backwards.begin(), before_backwards.end());

    size_t kept = 0;
    int64_t best = 0;
    std::string letters;
    for (size_t count = 1; count <= next.size(); count++){
        letters += letters_of(next[count - 1]);
        //  A line of the box has at most some 36 letters; both of them can
        //  have stayed.
        if (letters.size() > 90){
            break;
        }
        const std::string backwards(letters.rbegin(), letters.rend());
        const size_t wrong = letters_apart(backwards, before_backwards, false);
        //  A few letters alone are there by chance.
        const bool fits = wrong == 0 ? letters.size() >= 5 : letters.size() >= 8 && wrong * 100 <= letters.size() * 15;
        if (!fits){
            continue;
        }
        //  One more word that is not in it costs more than it brings.
        const int64_t worth = (int64_t)letters.size() - 3 * (int64_t)wrong;
        if (worth > best){
            best = worth;
            kept = count;
        }
    }
    return kept;
}


}



bool story_same_text(const std::string& a, const std::string& b, size_t one_in){
    const std::string left = letters_of(a);
    const std::string right = letters_of(b);
    const size_t longest = std::max(left.size(), right.size());
    if (longest < 5){
        return left == right;
    }
    return letters_apart(left, right, true) * one_in <= longest;
}


bool StorySceneText::same_page(const std::string& read){
    if (m_pages.empty()){
        return false;
    }
    Page& last = m_pages.back();
    if (last.text.empty()){
        //  A question that was not read. What comes next is the answer to it.
        return false;
    }
    const std::string before = letters_of(last.text);
    const std::string now = letters_of(read);
    //  The rest of it was printed since the look before.
    if (now.size() >= before.size() && begins_with(now, before)){
        m_was_new = now.size() > before.size();
        last.text = read;
        return true;
    }
    return begins_with(before, now);
}
bool StorySceneText::page(const std::string& read){
    m_was_new = false;
    if (!says_something(read)){
        return false;
    }
    if (!same_page(read)){
        m_pages.push_back(Page{read, false, false});
        m_was_new = true;
    }
    return true;
}
void StorySceneText::question(const std::string& read, bool yes){
    m_was_new = true;
    if (!says_something(read)){
        //  The question was not read. That one came is worth telling.
        if (!m_pages.empty() && m_pages.back().question && m_pages.back().text.empty()){
            return;
        }
        m_pages.push_back(Page{"", true, yes});
        return;
    }
    if (!m_pages.empty() && m_pages.back().question && m_pages.back().text.empty()){
        m_pages.back().text = read;
    }else if (!same_page(read)){
        m_pages.push_back(Page{read, false, false});
    }
    m_pages.back().question = true;
    m_pages.back().yes = yes;
}

std::string StorySceneText::text() const{
    std::string all;
    std::string before;
    for (const Page& page : m_pages){
        const std::vector<std::string> words = words_of(page.text);
        for (size_t index = before.empty() ? 0 : words_kept(words, before); index < words.size(); index++){
            all += (all.empty() ? "" : " ") + words[index];
        }
        if (page.question){
            all += std::string(all.empty() ? "" : " ") + "[a YES/NO question, answered " + (page.yes ? "yes]" : "no]");
        }
        //  After a question the game always begins a new page.
        before = page.question ? std::string() : page.text;
    }
    if (all.size() <= MOST_CHARACTERS){
        return all;
    }
    //  Between two words.
    const std::string left_out = " [...] ";
    size_t head = all.rfind(' ', FROM_THE_BEGINNING);
    if (head == std::string::npos){
        head = FROM_THE_BEGINNING;
    }
    size_t tail = all.find(' ', all.size() - (MOST_CHARACTERS - FROM_THE_BEGINNING - left_out.size()));
    if (tail == std::string::npos){
        tail = all.size() - (MOST_CHARACTERS - FROM_THE_BEGINNING - left_out.size());
    }else{
        tail++;
    }
    return all.substr(0, head) + left_out + all.substr(tail);
}



namespace{

class Test_SceneText : public UnitTest{
public:
    Test_SceneText()
        : UnitTest("PokemonFRLG::AutoStorySceneText - the text of a scene, page by page")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto expect = [&](const std::string& what, const std::string& got, const std::string& wanted){
            if (got != wanted){
                failures += what + ": \"" + got + "\" instead of \"" + wanted + "\". ";
            }
        };
        auto check = [&](const std::string& what, bool good){
            if (!good){
                failures += "not " + what + ". ";
            }
        };
        {
            StorySceneText scene;
            check("empty at the start", scene.empty() && scene.text().empty());
            const bool read = scene.page("") || scene.page(" . -") || scene.page("_ ,. a");
            check("nothing read", !read);
            check("empty after a floor that looks like a text box", scene.empty());
        }
        {
            //  Pages of their own.
            StorySceneText scene;
            scene.page("hello there! glad to meet you!");
            scene.page("welcome to the world of pokemon!");
            expect(
                "two pages", scene.text(),
                "hello there! glad to meet you! welcome to the world of pokemon!"
            );
        }
        {
            //  The box scrolls a line; a letter of the line that stayed is
            //  read differently.
            StorySceneText scene;
            scene.page("the pokemon center is the place to heal your");
            scene.page("p1ace to heal your tired pokemon.");
            scene.page("tired pokemon. it is free!");
            expect(
                "lines that scroll", scene.text(),
                "the pokemon center is the place to heal your tired pokemon. it is free!"
            );
        }
        {
            //  Read while it printed, then whole, then once more.
            StorySceneText scene;
            scene.page("you nee");
            scene.page("you need a drink to get past");
            scene.page("you need a drink to get past the guards.");
            scene.page("you need a drlnk to get past");
            scene.page("you need a drink to get past the guards.");
            expect("a page that prints", scene.text(), "you need a drink to get past the guards.");
        }
        {
            //  Only the line that stayed was there at the look, then the next.
            StorySceneText scene;
            scene.page("the gym leader is away. come back when");
            scene.page("come back when");
            scene.page("come back when the others are beaten.");
            expect(
                "a line that scrolls slowly", scene.text(),
                "the gym leader is away. come back when the others are beaten."
            );
        }
        {
            //  A word that ends one page and begins the next by chance stays.
            StorySceneText scene;
            scene.page("this is for you");
            scene.page("you can use it on water.");
            expect("a word twice", scene.text(), "this is for you you can use it on water.");
        }
        {
            StorySceneText scene;
            scene.page("would you like to rest");
            scene.question("would you like to rest your pokemon?", true);
            scene.question("would you like to rest your pokemon?", true);
            scene.page("okay, i'll take your pokemon for a few seconds.");
            expect(
                "a question", scene.text(),
                "would you like to rest your pokemon? [a YES/NO question, answered yes] "
                "okay, i'll take your pokemon for a few seconds."
            );
        }
        {
            StorySceneText scene;
            scene.question("", false);
            scene.question("", false);
            expect("a question that was not read", scene.text(), "[a YES/NO question, answered no]");
            scene.page("oh. come back when you are hungry.");
            expect(
                "the answer to a question that was not read", scene.text(),
                "[a YES/NO question, answered no] oh. come back when you are hungry."
            );
            StorySceneText other;
            other.question("", true);
            other.question("would you like an apple?", true);
            expect("a question read the second time", other.text(), "would you like an apple? [a YES/NO question, answered yes]");
        }
        {
            StorySceneText scene;
            const bool nothing = scene.was_new();
            scene.page("you need a dr");
            const bool first = scene.was_new();
            scene.page("you need a drink.");
            const bool more = scene.was_new();
            scene.page("you need a drink.");
            check("a page that is new, and one that is not", !nothing && first && more && !scene.was_new());
        }
        {
            //  Long: the beginning and the end.
            StorySceneText scene;
            static const char* const WORDS[] = {
                "apple", "bridge", "cloud", "dragon", "engine", "forest", "garden", "hammer", "island", "jungle",
                "kettle", "ladder", "marble", "needle", "orange", "pepper", "quartz", "ribbon", "silver", "tunnel",
            };
            for (size_t number = 0; number < 200; number++){
                scene.page(
                    std::string(WORDS[number % 20]) + " " + WORDS[(number / 20 + number * 7 + 3) % 20] + " number " +
                    std::to_string(1000 + number) + "."
                );
            }
            const std::string text = scene.text();
            check("cut to the longest", text.size() <= StorySceneText::MOST_CHARACTERS && text.size() > 2300);
            check("the first page there", text.rfind("apple dragon number 1000.", 0) == 0);
            check("the last page there", text.find("number 1199.") == text.size() - 12);
            check("a mark where it was cut", text.find(" [...] ") != std::string::npos);
        }
        {
            check("the same text", story_same_text("The door is locked!", "the d0or is 1ocked"));
            check("another text", !story_same_text("the door is locked!", "the door is open!"));
            check("short texts", story_same_text("ok!", "ok") && !story_same_text("ok", "no"));
            check("one word", !story_same_text("red found one super potion!", "red found one hyper potion!", 20) &&
                story_same_text("red found one super potion!", "red f0und one super potion!", 20));
        }
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

}

void add_tests_AutoStorySceneText(UnitTestDatabase& database){
    database.add<Test_SceneText>();
}


}
}
}
