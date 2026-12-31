// SPDX-License-Identifier: GPL-3.0-or-later
#include "finder.h"
#include "service.h"
#include "view.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <algorithm>

using namespace Qt::StringLiterals;

QList<RemoteAction> Finder::actions() const
{
    return {{u"done"_s, tr("Complete"), u"task-complete"_s}};
}

QList<Found> Finder::match(const QString &words, int most) const
{
    const QString typed = plain(words);
    const QStringList all = typed.split(u' ');
    const Tasks *store = m_service->store();
    QList<Task> tasks;
    for (const Task &task : store->all())
        if (const QString text = plain(task.text); !task.gone && !task.done && std::ranges::all_of(all, [&](const QString &word) { return text.contains(word); }))
            tasks << task;
    std::ranges::stable_sort(tasks, {}, [&](const Task &task) { return std::tuple(!plain(task.text).startsWith(typed), task.date.isEmpty(), task.date, task.time.isEmpty(), task.time, -task.priority, task.order); });
    QList<Found> out;
    for (const Task &task : tasks.first(qMin<qsizetype>(most, tasks.size()))) {
        QStringList under{store->projectName(task.project)};
        if (const QDate day = QDate::fromString(task.date, Qt::ISODate); day.isValid())
            under << QLocale().toString(day, day.year() == QDate::currentDate().year() ? u"ddd d MMM"_s : u"d MMM yyyy"_s);
        out << Found{.id = task.id, .title = task.text, .subtitle = under.join(u" · "_s), .close = plain(task.text).startsWith(typed), .actions = {u"done"_s}};
    }
    return out;
}

void Finder::run(const QString &id, const QString &action, const QString &token)
{
    const auto task = m_service->store()->task(id).value<Task>();
    if (task.id.isEmpty() || task.gone)
        return;
    if (action == "done"_L1) {
        if (!task.done) // one that repeats would go on to the next day again
            m_service->SetDone(id, true);
    } else if (action.isEmpty()) {
        if (!token.isEmpty()) {
            const QString window = QStringLiteral(APP_ID) + u".Window"_s;
            QDBusConnection::sessionBus().send(QDBusMessage::createMethodCall(window, u"/Window"_s, window, u"Token"_s) << token);
        }
        m_service->Show(id);
    }
}
