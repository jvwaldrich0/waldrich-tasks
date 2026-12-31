// SPDX-License-Identifier: GPL-3.0-or-later
// The size of the text and the speed of the animations follow the desktop, also while the window is open.
#include "desktop.h"

#include <KConfigGroup>
#include <QFont>
#include <QGuiApplication>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestLook : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void text()
    {
        const auto points = [](qreal size) { QFont font; font.setPointSizeF(size); return font; };
        QFont pixels;
        pixels.setPixelSize(20);
        QGuiApplication::setFont(points(10));
        Desktop desktop;
        QSignalSpy changed(&desktop, &Desktop::textScaleChanged);
        QCOMPARE(desktop.textScale(), 1.0);
        QGuiApplication::setFont(points(13));
        QCOMPARE(changed.size(), 1);
        QCOMPARE(desktop.textScale(), 1.3);
        QGuiApplication::setFont(pixels);
        QCOMPARE(desktop.textScale(), 1.5);
    }
    void animations()
    {
        const auto set = [](int speed) { KConfig(u"kdeglobals"_s).group(u"KDE"_s).writeEntry("AnimationDurationFactor", speed, KConfig::Notify); };
        set(1);
        Desktop desktop;
        QCOMPARE(desktop.pace(), 1.0);
        set(0); // by another program, while this one runs
        QTRY_COMPARE(desktop.pace(), 0.0);
        set(1);
        QTRY_COMPARE(desktop.pace(), 1.0);
    }
};

int main(int argc, char *argv[])
{
    QTemporaryDir home; // the settings of the desktop aren't touched
    qputenv("XDG_CONFIG_HOME", home.path().toUtf8());
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    TestLook test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_look.moc"
