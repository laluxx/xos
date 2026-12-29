#include <QGuiApplication>
#include <QStyleHints>
#include <QtQuickTest/quicktest.h>

int main(int argc, char **argv)
{
    QGuiApplication application(argc, argv);
    // Qt Quick Test adds 500 ms after every synthetic release, including
    // mouseDoubleClickSequence. Accommodate its timestamps in this private
    // process before the first TapHandler caches the platform interval.
    // https://github.com/qt/qtdeclarative/blob/dev/src/qmltest/quicktestevent.cpp
    application.styleHints()->setMouseDoubleClickInterval(1000);
    return quick_test_main(argc, argv, "xos-desktop-interaction", nullptr);
}
