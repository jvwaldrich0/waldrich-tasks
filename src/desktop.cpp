// SPDX-License-Identifier: GPL-3.0-or-later
#include "desktop.h"

#include <KConfigGroup>
#include <QEvent>
#include <QFont>
#include <QGuiApplication>

using namespace Qt::StringLiterals;

Desktop::Desktop(QObject *parent)
    : QObject(parent)
    , m_globals(KConfigWatcher::create(KSharedConfig::openConfig(u"kdeglobals"_s)))
{
    qGuiApp->installEventFilter(this);
    connect(m_globals.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == "KDE"_L1)
            Q_EMIT paceChanged();
    });
}

qreal Desktop::textScale() const
{
    const QFont font = QGuiApplication::font();
    return (font.pointSizeF() > 0 ? font.pointSizeF() : font.pixelSize() * 0.75) / 10; // 96 pixels are 72 points
}

qreal Desktop::pace() const
{
    return qBound(0.0, m_globals->config()->group(u"KDE"_s).readEntry("AnimationDurationFactor", 1.0), 4.0);
}

bool Desktop::eventFilter(QObject *object, QEvent *event)
{
    if (object == qGuiApp && event->type() == QEvent::ApplicationFontChange)
        Q_EMIT textScaleChanged();
    return QObject::eventFilter(object, event);
}
