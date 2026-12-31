// SPDX-License-Identifier: GPL-3.0-or-later
#include "answers.h"

#include <QCoreApplication>
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <utility>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace
{
constexpr int Fewest = 2, Most = 5; // letters, and results: apps and settings aren't pushed away
constexpr int Low = 30, Moderate = 50; // of KRunner::QueryMatch::CategoryRelevance
constexpr auto Idle = 10s;
}

class Krunner1 : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.krunner1")

public:
    explicit Krunner1(Answers *answers)
        : QDBusAbstractAdaptor(answers)
        , m_answers(answers)
    {
    }

public Q_SLOTS:
    QList<RemoteAction> Actions()
    {
        m_answers->asked();
        return m_answers->m_source->actions();
    }
    QList<RemoteMatch> Match(const QString &query)
    {
        m_answers->asked();
        QList<RemoteMatch> out;
        const QString words = query.simplified();
        if (words.size() < Fewest)
            return out;
        const QList<Found> all = m_answers->m_source->match(words, Most);
        for (const Found &one : all)
            out << RemoteMatch{one.id, one.title, m_answers->m_icon, one.close ? Moderate : Low, 1 - 0.1 * out.size(), {{u"subtext"_s, one.subtitle}, {u"actions"_s, one.actions}}};
        return out;
    }
    void SetActivationToken(const QString &token) { m_answers->m_token = token; }
    void Run(const QString &id, const QString &action)
    {
        m_answers->asked();
        m_answers->m_source->run(id, action, std::exchange(m_answers->m_token, {}));
    }
    void Teardown() { m_answers->asked(true); }

private:
    Answers *const m_answers;
};

class App1 : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "lu.waldrich.App1")

public:
    explicit App1(Answers *answers)
        : QDBusAbstractAdaptor(answers)
        , m_answers(answers)
    {
    }

public Q_SLOTS:
    QList<RemoteRecent> Recent(int limit)
    {
        m_answers->asked();
        QList<RemoteRecent> out;
        const QList<Found> all = m_answers->m_source->recent(qBound(0, limit, 50));
        for (const Found &one : all)
            out << RemoteRecent{one.id, one.title, one.subtitle, m_answers->m_icon, one.time};
        return out;
    }

private:
    Answers *const m_answers;
};

Answers::Answers(Source *source, const QString &icon, QObject *parent)
    : QObject(parent)
    , m_source(source)
    , m_icon(icon)
{
    qDBusRegisterMetaType<RemoteAction>();
    qDBusRegisterMetaType<QList<RemoteAction>>();
    qDBusRegisterMetaType<RemoteMatch>();
    qDBusRegisterMetaType<QList<RemoteMatch>>();
    qDBusRegisterMetaType<RemoteRecent>();
    qDBusRegisterMetaType<QList<RemoteRecent>>();
    new Krunner1(this);
    new App1(this);
    QDBusConnection::sessionBus().registerObject(u"/runner"_s, this, QDBusConnection::ExportAdaptors);
}

int Answers::serve(const QString &name)
{
    auto bus = QDBusConnection::sessionBus();
    if (!bus.registerService(name))
        return 1;
    m_end.setSingleShot(true);
    connect(&m_end, &QTimer::timeout, qApp, &QCoreApplication::quit);
    m_end.start(Idle);
    const int code = QCoreApplication::exec();
    // from here on a question starts another one; what came before is still answered, and is out when the bus answers
    bus.unregisterService(name);
    QCoreApplication::processEvents();
    bus.interface()->isServiceRegistered(name);
    return code;
}

// The end of a search also starts a program that had ended by then: it doesn't stay for that.
void Answers::asked(bool last)
{
    if (m_end.isActive())
        m_end.start(last ? 1s : Idle);
}

#include "answers.moc"
