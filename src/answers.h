// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDBusArgument>
#include <QObject>
#include <QTimer>
#include <QVariantMap>
#include <tuple>

// What the app answers when the search of the desktop asks: org.kde.krunner1, and the recent ones with lu.waldrich.App1.
// https://github.com/jvwaldrich0/waldrich/blob/main/docs/protocol.md
// This file and answers.cpp are the same in every app. What is of the app is in its Source.
struct Found {
    QString id, title, subtitle;
    bool close = false; // it begins with what was typed
    QStringList actions = {}; // the ids of those that it has
    qint64 time = 0; // when it was last used, in seconds since 1970; 0 when that isn't known
};

using RemoteAction = std::tuple<QString, QString, QString>; // id, text, icon
using RemoteMatch = std::tuple<QString, QString, QString, int, double, QVariantMap>; // id, title, icon, kind, relevance, more
using RemoteRecent = std::tuple<QString, QString, QString, QString, qlonglong>; // id, title, subtitle, icon, time

#if QT_VERSION < QT_VERSION_CHECK(6, 10, 0) // later ones have these
template<class... T>
QDBusArgument &operator<<(QDBusArgument &out, const std::tuple<T...> &row)
{
    out.beginStructure();
    std::apply([&](const T &...one) { (out << ... << one); }, row);
    out.endStructure();
    return out;
}

template<class... T>
const QDBusArgument &operator>>(const QDBusArgument &in, std::tuple<T...> &row)
{
    in.beginStructure();
    std::apply([&](T &...one) { (in >> ... >> one); }, row);
    in.endStructure();
    return in;
}
#endif

class Source
{
public:
    virtual ~Source() = default;
    virtual QList<RemoteAction> actions() const { return {}; } // always the same ones
    virtual QList<Found> match(const QString &words, int most) const = 0; // the best first
    virtual QList<Found> recent(int) const { return {}; } // the last one first
    virtual void run(const QString &id, const QString &action, const QString &token) = 0; // the id may be old or made up; the token is of Wayland, for the window to come to the front
};

class Answers : public QObject
{
    Q_OBJECT

public:
    // At /runner of the session bus. The app asks for its name on the bus after this.
    Answers(Source *source, const QString &icon, QObject *parent = nullptr);
    int serve(const QString &name); // for a program that is only there for this: until nobody asked for a while

private:
    friend class Krunner1;
    friend class App1;
    void asked(bool last = false);
    Source *const m_source;
    const QString m_icon;
    QString m_token;
    QTimer m_end;
};
