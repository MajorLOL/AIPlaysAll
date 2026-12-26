/*  AIPlaysAll Phone Game: a made-up game for the tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A phone that shows words and buttons which a test makes up, as the real
 *  game would: a touch on a button does what the test says. No picture of a
 *  game is in here.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PhoneGamePretend_H
#define PokemonAutomation_AIPlaysAll_PhoneGamePretend_H

#include <functional>
#include <vector>
#include <QPainter>
#include <QStringList>
#include "AIPlaysAll_PhoneGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PhoneGame{


class PretendGame : public Host{
public:
    struct Item{
        QString text;                       //  empty: a button without words
        QRect box;
        std::function<void()> touched;      //  empty: only text
        QColor color = QColor(20, 20, 20);
    };

    PretendGame(int width, int height)
        : m_width(width)
        , m_height(height)
    {}

    //  What the game shows now.
    virtual std::vector<Item> shows() = 0;
    //  A touch beside every button, and Android's back key.
    virtual void touched_nothing(){}
    virtual void went_back(){}

    //  An item with its middle at a part of the width and the height.
    Item item(const QString& text, double x, double y, std::function<void()> touched = nullptr, QColor color = QColor(20, 20, 20)) const{
        const int w = std::max(40, (int)text.size() * 14);
        const int h = 34;
        return Item{text, QRect((int)(x * m_width) - w / 2, (int)(y * m_height) - h / 2, w, h), std::move(touched), color};
    }

    virtual double now() override{ return clock; }
    virtual void wait(int msec) override{ clock += msec / 1000.; }
    virtual void log(const QString& text, Color) override{ notes << text; }
    virtual QImage picture() override{
        //  (A look takes a moment, so that nothing can go round without the clock.)
        clock += 0.3;
        QImage image(m_width, m_height, QImage::Format_RGB32);
        image.fill(QColor(20, 20, 20));
        QPainter painter(&image);
        for (const Item& one : shows()){
            painter.fillRect(one.box.adjusted(-6, -6, 6, 6), one.color);
        }
        return image;
    }
    virtual std::vector<TextLine> read(const QImage&) override{
        std::vector<TextLine> ret;
        for (const Item& one : shows()){
            if (!one.text.isEmpty()){
                TextLine line;
                line.text = one.text;
                line.box = one.box;
                ret.push_back(std::move(line));
            }
        }
        return ret;
    }
    using Host::tap;
    virtual void tap(int x, int y, int) override{
        for (const Item& one : shows()){
            if (one.touched && one.box.contains(x, y)){
                touches << one.text;
                one.touched();
                return;
            }
        }
        touches << "(nothing)";
        touched_nothing();
    }
    virtual void swipe(int, int, int, int, int) override{}
    virtual void back() override{
        touches << "(back)";
        went_back();
    }
    virtual void start_app(const QString& package) override{ started << package; }
    virtual void stop_app(const QString& package) override{ stopped << package; }
    virtual void keep_picture(const QImage&, const QString& what) override{ kept << what; }

    double clock = 0;
    QStringList notes;
    QStringList touches;
    QStringList started;
    QStringList stopped;
    QStringList kept;

private:
    const int m_width;
    const int m_height;
};


}
}
}
#endif
