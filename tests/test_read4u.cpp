// Tests for Read4USetup with a stand-in r4u script: both setups (READ4U_APP), reading `r4u info`, changing the
// voice and device, a missing and a too old program. With TYMPANICZ_TEST_R4U=<path to a real r4u>, the same
// walk also runs against that one (give it its own XDG_CONFIG_HOME).
#include "ebook/Read4USetup.h"

#include <QProcess>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class TestRead4U : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

    QString script(const QString &name, const QByteArray &body)
    {
        QFile f(m_dir.filePath(name));
        if (!f.open(QIODevice::WriteOnly))
            return {};
        f.write("#!/bin/sh\n" + body);
        f.close();
        f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        return f.fileName();
    }

    void walk(const QString &program)
    {
        Read4USetup r;
        r.setPath(program);
        QTRY_VERIFY_WITH_TIMEOUT(!r.busy(), 30000);
        QVERIFY2(r.ready(), qPrintable(r.status()));
        QVERIFY(r.status().contains("your own"));
        const QString usual = r.voice();
        QVERIFY(r.voices().contains("kokoro:bf_emma"));

        r.setOwn(true);
        QVERIFY(!r.ready());
        QTRY_VERIFY_WITH_TIMEOUT(!r.busy(), 30000);
        QVERIFY(r.status().contains("just for Tympanicz"));
        r.setVoice("kokoro:bf_emma");
        r.refresh();   // must not get ahead of the change
        QTRY_COMPARE_WITH_TIMEOUT(r.voice(), QString("kokoro:bf_emma"), 30000);
        QTRY_VERIFY_WITH_TIMEOUT(!r.busy(), 30000);
        r.setDevice("cpu");
        QTRY_VERIFY_WITH_TIMEOUT(!r.busy(), 30000);
        QCOMPARE(r.device(), QString("cpu"));

        r.setVoice("nobody");
        QTRY_VERIFY_WITH_TIMEOUT(!r.busy(), 30000);
        QVERIFY2(r.status().contains("nobody"), qPrintable(r.status()));
        QVERIFY(r.ready());
        QCOMPARE(r.voice(), QString("kokoro:bf_emma"));

        r.setOwn(false);   // the usual setup was not touched
        QTRY_VERIFY_WITH_TIMEOUT(!r.busy(), 30000);
        QCOMPARE(r.voice(), usual);
        QCOMPARE(r.device(), QString("auto"));
    }

private slots:
    void initTestCase()
    {
#ifdef Q_OS_WIN
        QSKIP("the stand-in is a shell script");
#endif
        QCoreApplication::setOrganizationName("tympanicz-test");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
        qputenv("READ4U_APP", "someone-else");   // must never leak into the usual setup
    }
    void init() { QSettings().clear(); }

    void bothSetups()
    {
        // Keeps voice and device per READ4U_APP, like the real one.
        walk(script("r4u", R"sh(
s="$(dirname "$0")/state-$READ4U_APP"
[ -f "$s.voice" ] || echo kokoro > "$s.voice"
[ -f "$s.device" ] || echo auto > "$s.device"
case "$1" in
  info) printf '{"version":"0.1.0","app":"%s","device":"%s","voices":[{"label":"kokoro"}],"builtin":["kokoro:bf_emma"],"profiles":{"en":{"studio":"%s"}}}' "$READ4U_APP" "$(cat "$s.device")" "$(cat "$s.voice")";;
  use) [ "$3" = --studio ] || exit 2; [ "$2" != nobody ] || { echo "r4u: There is no voice called nobody." >&2; exit 1; }; echo "$2" > "$s.voice";;
  device) echo "$2" > "$s.device";;
esac
)sh"));
    }

    void realRead4U()
    {
        if (!qEnvironmentVariableIsSet("TYMPANICZ_TEST_R4U"))
            QSKIP("set TYMPANICZ_TEST_R4U to test a real Read4U");
        walk(qEnvironmentVariable("TYMPANICZ_TEST_R4U"));
    }

    void remembersTheChoice()
    {
        { Read4USetup r; r.setOwn(true); }
        Read4USetup r;
        QVERIFY(r.own());
        r.setPath(script("there", "exit 0"));
        QVERIFY(r.installed());
        QProcess p;
        r.prepare(&p, {"extract", "a.pdf"});
        QCOMPARE(p.processEnvironment().value("READ4U_APP"), QString("tympanicz"));
        QCOMPARE(p.arguments(), QStringList({"extract", "a.pdf"}));
        r.setOwn(false);
        r.prepare(&p, {"synth"});
        QVERIFY(!p.processEnvironment().contains("READ4U_APP"));
    }

    void missingOrOld()
    {
        Read4USetup r;
        r.setPath(m_dir.filePath("nothing-here"));
        QVERIFY(!r.installed());
        QTRY_VERIFY(!r.busy());
        QVERIFY(!r.ready());
        QVERIFY2(r.status().contains("isn't installed"), qPrintable(r.status()));
        r.setPath(script("old", "echo 'r4u: no such command' >&2; exit 1"));
        QTRY_VERIFY(!r.busy());
        QVERIFY2(r.status().contains("Update Read4U"), qPrintable(r.status()));
        r.setPath(script("no-version", "echo '{}'"));
        QTRY_VERIFY(!r.busy());
        QVERIFY(!r.ready());
        QVERIFY(r.status().contains("Update Read4U"));
    }
};

QTEST_GUILESS_MAIN(TestRead4U)
#include "test_read4u.moc"
