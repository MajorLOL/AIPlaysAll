/*  AIPlaysAll Error Pictures
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The small drawings of the help after an error (AIPlaysAll_ErrorHelp.h): which
 *  cable, which light, which setting. Drawn here, without words, so that one
 *  drawing is right in every language.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ErrorPictures_H
#define PokemonAutomation_AIPlaysAll_ErrorPictures_H

#include <QRectF>
#include "AIPlaysAll_ErrorHelp.h"

class QPainter;

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Width by height of a drawing.
constexpr double HELP_PICTURE_RATIO = 1.6;

//  As large as fits in the middle of "r", with a background of its own.
void draw_help_picture(QPainter& painter, const QRectF& r, HelpPicture picture);


}
}
#endif
