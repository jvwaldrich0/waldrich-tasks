// SPDX-License-Identifier: GPL-3.0-or-later
// The search of the desktop finds the open tasks: the real service, started by a bus of its own, with a window that is made up.
#include "answers.h"

#include <KRunner/ResultsModel>
#include <KRunner/RunnerManager>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QDBusVirtualObject>
#include <QDate>
#include <QDir>
#include <QGuiApplication>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>
#include <signal.h>

using namespace Qt::StringLiterals;

static const QString App = u"lu.waldrich.Tasks"_s, Krunner = u"org.kde.krunner1"_s;

static QDBusMessage ask(const QString &path, const QString &interface, const QString &method, const QVariantList &arguments)
{
    auto message = QDBusMessage::createMethodCall(App, path, interface, method);
    message.setArguments(arguments);
    return QDBusConnection::sessionBus().call(message);
}
static auto match(const QString &query) { return QDBusReply<QList<RemoteMatch>>(ask(u"/runner"_s, Krunner, u"Match"_s, {query})).value(); }
static void run(const QString &id, const QString &action = {}) { ask(u"/runner"_s, Krunner, u"Run"_s, {id, action}); }

// The window, as far as it is asked here.
class Window : public QDBusVirtualObject
{
public:
    QStringList asked;
    QString introspect(const QString &) const override { return {}; }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &) override
    {
        QStringList words{message.member()};
        for (const QVariant &one : message.arguments())
            words << one.toString();
        asked << words.join(u' ');
        return true;
    }
};

class TestAnswers : public QObject
{
    Q_OBJECT
    Window m_window;

    static QString create(const QString &fields) { return QDBusReply<QString>(ask(u"/Tasks"_s, App, u"Create"_s, {fields})).value(); }
    static QString in(int days) { return QDate::currentDate().addDays(days).toString(Qt::ISODate); }

private Q_SLOTS:
    void initTestCase()
    {
        qDBusRegisterMetaType<RemoteMatch>();
        qDBusRegisterMetaType<QList<RemoteMatch>>();
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.registerVirtualObject(u"/Window"_s, &m_window) && bus.registerService(App + u".Window"_s));
    }
    void krunner()
    {
        KRunner::ResultsModel model;
        model.runnerManager()->setAllowedRunners({App});
        const auto find = [&](const QString &query) {
            model.setQueryString(query);
            return QTest::qWaitFor([&] { return !model.querying(); }, 10'000);
        };
        QVERIFY(find(u"w"_s));
        QVERIFY(!QDBusConnection::sessionBus().interface()->isServiceRegistered(App)); // nothing runs before there is something to answer
        create(u"{\"text\": \"Water the plants\", \"date\": \"%1\"}"_s.arg(in(3)));
        create(u"{\"text\": \"Water bill\", \"date\": \"%1\", \"notes\": \"the invoice\"}"_s.arg(in(1)));
        create(uR"({"text": "Buy water"})"_s);
        QVERIFY(find(u"water"_s));
        QCOMPARE(model.rowCount(), 3);
        const auto best = model.getQueryMatch(model.index(0, 0));
        QCOMPARE(best.text(), u"Water bill"_s); // the first one that is due
        QVERIFY(best.subtext().contains(u" · "_s));
        QCOMPARE(best.matchCategory(), u"Tasks"_s);
        QCOMPARE(best.actions().size(), 1);
        QCOMPARE(model.getQueryMatch(model.index(2, 0)).text(), u"Buy water"_s);
        model.run(model.index(0, 0));
        QTRY_VERIFY(!m_window.asked.isEmpty() && m_window.asked.last().startsWith(u"Show "_s));
        QVERIFY(model.runAction(model.index(2, 0), 0));
        QTRY_COMPARE(match(u"buy water"_s).size(), 0); // done
    }
    void open()
    {
        QCOMPARE(match(u"invoice"_s).size(), 0); // only in the notes
        QCOMPARE(match(u" w "_s).size(), 0);
        const QString id = std::get<0>(match(u"plants WATER"_s).value(0));
        QVERIFY(!id.isEmpty());
        ask(u"/runner"_s, Krunner, u"SetActivationToken"_s, {u"token"_s});
        m_window.asked.clear();
        run(id);
        QTRY_COMPARE(m_window.asked, (QStringList{u"Token token"_s, u"Show "_s + id}));
        run(u"rubbish"_s);
        run(u"rubbish"_s, u"done"_s);
        run(id, u"rubbish"_s);
        QTest::qWait(200);
        QCOMPARE(m_window.asked.size(), 2);
        QCOMPARE(match(u"plants"_s).size(), 1);
    }
    void complete()
    {
        // one that repeats goes to its next day, once
        const QString id = create(u"{\"text\": \"Every day\", \"date\": \"%1\", \"repeat\": \"every day\"}"_s.arg(in(0)));
        const QString before = std::get<5>(match(u"every day"_s).value(0)).value(u"subtext"_s).toString();
        run(id, u"done"_s);
        QCOMPARE(match(u"every day"_s).size(), 1);
        QVERIFY(std::get<5>(match(u"every day"_s).value(0)).value(u"subtext"_s).toString() != before);
        ask(u"/Tasks"_s, App, u"Remove"_s, {id});
        QCOMPARE(match(u"every day"_s).size(), 0);
        run(id, u"done"_s);
        for (int i = 0; i < 7; ++i)
            create(uR"({"text": "Many"})"_s);
        QCOMPARE(match(u"many"_s).size(), 5);
    }
    void cleanupTestCase() { ::kill(QDBusConnection::sessionBus().interface()->servicePid(App), SIGTERM); }
};

int main(int argc, char *argv[])
{
    if (!qEnvironmentVariableIsSet("ANSWERS_HOME")) {
        QTemporaryDir home; // nothing of the person who runs this is read or written
        const auto put = [&](const QString &from, const QString &folder) {
            QFile in(from), out(home.filePath(folder) + from.section(u'/', -1));
            if (!QDir(home.path()).mkpath(folder) || !in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly))
                qFatal("%s can't be copied", qPrintable(from));
            out.write(in.readAll().replace(BIN_DIR "/", BUILD_DIR "/")); // the program that was just built
        };
        put(QStringLiteral(BUILD_DIR "/lu.waldrich.Tasks.service"), u"data/dbus-1/services/"_s);
        put(QStringLiteral(BUILD_DIR "/krunner/lu.waldrich.Tasks.desktop"), u"data/krunner/dbusplugins/"_s);
        QDir(home.path()).mkdir(u"run"_s, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        for (const auto &[name, folder] : {std::pair("HOME", ""), {"XDG_CONFIG_HOME", "/config"}, {"XDG_DATA_HOME", "/data"}, {"XDG_STATE_HOME", "/state"}, {"XDG_CACHE_HOME", "/cache"}, {"XDG_RUNTIME_DIR", "/run"}, {"XDG_DATA_DIRS", "/none"}, {"ANSWERS_HOME", ""}})
            qputenv(name, home.path().toUtf8() + folder);
        qputenv("DBUS_SYSTEM_BUS_ADDRESS", "unix:path=/nonexistent");
        qputenv("QT_QPA_PLATFORM", "offscreen");
        QStringList arguments{u"--"_s};
        for (int i = 0; i < argc; ++i)
            arguments << QString::fromLocal8Bit(argv[i]);
        return QProcess::execute(u"dbus-run-session"_s, arguments);
    }
    QGuiApplication app(argc, argv);
    TestAnswers test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_answers.moc"
