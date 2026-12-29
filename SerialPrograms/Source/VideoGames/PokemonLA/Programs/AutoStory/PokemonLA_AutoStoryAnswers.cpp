/*  Pokemon Legends: Arceus - AutoStory, what to answer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <iterator>
#include "PokemonLA_AutoStoryAnswers.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{


namespace{

//  " would you like to return " with a space around every word.
std::string words_of(const std::string& text){
    std::string ret = " ";
    for (const char c : text){
        const unsigned char x = (unsigned char)c;
        if (x < 128 && std::isalnum(x)){
            ret += (char)std::tolower(x);
        }else if (c == '\'' || x >= 128){
            continue;       //  "don't", "Pokemon" with its accent
        }else if (ret.back() != ' '){
            ret += ' ';
        }
    }
    if (ret.back() != ' '){
        ret += ' ';
    }
    return ret;
}
bool has(const std::string& words, const std::string& wanted){
    return words.find(" " + wanted + " ") != std::string::npos;
}

//  An answer that says no, or that ends the talk.
bool declines(const std::string& words){
    static const char* const WORDS[] = {
        "no", "not", "nope", "never", "dont", "cant", "wont", "cancel", "later", "wait", "quit", "leave", "nothing",
        "give up", "admit defeat", "never mind", "gotta go", "not yet", "stop",
    };
    return std::any_of(std::begin(WORDS), std::end(WORDS), [&](const char* word){ return has(words, word); });
}

}


size_t answer_for(
    const std::string& question, const std::vector<std::string>& answers,
    const StoryAnswers& how, size_t asked_before
){
    if (answers.size() < 2){
        return 0;
    }
    std::vector<std::string> words;
    std::transform(answers.begin(), answers.end(), std::back_inserter(words), words_of);
    const auto find = [&](const std::string& wanted){
        size_t c = 0;
        while (c < words.size() && !has(words[c], wanted)){
            c++;
        }
        return c;
    };

    //  The one that was given did not bring it on: the next one.
    const auto next = [&](size_t answer){ return (answer + asked_before) % answers.size(); };

    //  The professor, at a camp.
    const size_t village = find("village");
    if (village < words.size()){
        if (how.to_village){
            return next(village);
        }
        return next(village == 0 ? 1 : 0);
    }
    //  Adaman or Irida: "I'll go with Adaman". (When both are named, or none, it
    //  is another question.)
    if (find("adaman") < words.size() && find("irida") < words.size()){
        const std::string companion = words_of(how.companion);
        return next(find(companion.substr(1, companion.size() - 2)) % words.size());
    }
    //  Uxie: the eyes of Combee, Zubat, Unown, Magneton and Dusclops.
    const size_t eyes = find("60131");
    if (eyes < words.size()){
        return next(eyes);
    }
    //  After a battle with a noble was lost.
    const size_t on = find("continue battle");
    if (on < words.size()){
        return next(on);
    }
    size_t first = 0;
    while (first < words.size() && declines(words[first])){
        first++;
    }
    //  "You don't want to come with me?"
    if (first < words.size() && has(words_of(question), "give up") && words[first] == " yes "){
        const size_t no = find("no");
        return next(no < words.size() ? no : first);
    }
    return next(first % words.size());
}


int points_to_next_star(const std::string& report){
    const std::string words = words_of(report);
    const std::string wanted = " to next rank ";
    const size_t at = words.find(wanted);
    if (at == std::string::npos){
        return -1;
    }
    //  "to next rank 500 pts", or with "Research points 0 pts" read between.
    //  The numbers are in a column of their own: the last one belongs to it.
    int number = -1;
    int digits = 0;
    bool in_number = false;
    for (size_t c = at + wanted.size(); c < words.size(); c++){
        const char x = words[c];
        if (x >= '0' && x <= '9'){
            digits = in_number ? digits * 10 + (x - '0') : x - '0';
            in_number = true;
            if (digits > 99999){
                return -1;
            }
        }else if (in_number){
            in_number = false;
            number = digits;
        }
    }
    return number;
}


}
}
}
