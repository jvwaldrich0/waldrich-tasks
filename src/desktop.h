// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <KConfigWatcher>
#include <QObject>
#include <QtQml/qqmlregistration.h>

// The text size and the speed of the animations, as the desktop has them now. QML alone isn't told when they change.
class Desktop : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(qreal textScale READ textScale NOTIFY textScaleChanged) // 1 at 10 pt, where KDE starts
    Q_PROPERTY(qreal pace READ pace NOTIFY paceChanged) // 0 is no animations

public:
    explicit Desktop(QObject *parent = nullptr);
    qreal textScale() const;
    qreal pace() const;
    bool eventFilter(QObject *object, QEvent *event) override;

Q_SIGNALS:
    void textScaleChanged();
    void paceChanged();

private:
    KConfigWatcher::Ptr m_globals;
};
