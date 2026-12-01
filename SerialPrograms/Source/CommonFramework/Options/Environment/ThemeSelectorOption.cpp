/*  Theme Selector Option
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <QCoreApplication>
#include "ThemeSelectorOption.h"

namespace PokemonAutomation{

namespace{

//  What the option is set to.
UiThemeMode current_mode = UiThemeMode::POCKET_NIGHT;

void apply(){
    //  Options can be made before the application is: the main window
    //  applies the theme when it starts.
    if (QCoreApplication::instance() == nullptr){
        return;
    }
    AIPlaysAll::apply_theme(current_mode);
}

}

void apply_current_theme(){
    apply();
}



ThemeSelectorOption::ThemeSelectorOption()
    : EnumDropdownOption<UiThemeMode>(
        "<b>Theme:</b><br>"
        "Night and Day are AIPlaysAll's own looks. "
        "The two classic ones are those of Pok\u00e9mon Automation.",
        {
            //  Other names than before ("default", "dark"): a setting saved
            //  by an older version starts with Night.
            {UiThemeMode::POCKET_NIGHT, "pocket-night",  "Night"},
            {UiThemeMode::POCKET_DAY,   "pocket-day",    "Day"},
            {UiThemeMode::DEFAULT_MODE, "classic",       "Classic (light)"},
            {UiThemeMode::DARK_MODE,    "classic-dark",  "Classic (dark)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        UiThemeMode::POCKET_NIGHT
    )
{}

bool ThemeSelectorOption::set_value(size_t value){
    if (!IntegerEnumDropdownOption::set_value(value)){
        return false;
    }
    current_mode = static_cast<UiThemeMode>(value);
    apply();
    return true;
}
void ThemeSelectorOption::load_json(const JsonValue& json){
    IntegerEnumDropdownOption::load_json(json);
    current_mode = static_cast<UiThemeMode>(current_value());
    apply();
}






}
