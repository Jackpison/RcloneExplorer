// Names reach rclone exactly as they are, whatever Qt does to them on macOS.
#include <QtTest>

#include "exact_names.h"

class TestExactNames : public QObject {
  Q_OBJECT

  QByteArray printed(QProcess &p, const QStringList &args) {
    p.start("printf", QStringList("%s|") + args);
    return p.waitForFinished(5000) ? p.readAllStandardOutput() : QByteArray("did not run");
  }

private slots:
  void initTestCase() {
#ifdef Q_OS_WIN
    QSKIP("Windows passes names on unchanged");
#endif
  }

  void bothForms() {
    const QString composed = QString::fromUtf8("Fotos f\xc3\xbcr"); // ü as one character
    const QString decomposed = composed.normalized(QString::NormalizationForm_D);
    QVERIFY(composed != decomposed);
    const QString korean = QString::fromUtf8("\xed\x95\x9c\xea\xb5\xad:\xed\x8f\xb4\xeb\x8d\x94");
    QProcess p;
    KeepExactArguments(&p);
    QCOMPARE(printed(p, {composed, decomposed, korean}),
             composed.toUtf8() + '|' + decomposed.toUtf8() + '|' + korean.toUtf8() + '|');
    QCOMPARE(printed(p, {"plain", "a b"}), QByteArray("plain|a b|")); // started again
    QCOMPARE(printed(p, {korean, "", "'\"$x"}), korean.toUtf8() + "||'\"$x|");
  }

  void environmentAndExitCode() {
    QProcess p;
    KeepExactArguments(&p);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("RB_TEST", "seen");
    p.setProcessEnvironment(env);
    p.start("/bin/sh", {"-c", "echo $RB_TEST; exit 7", QString::fromUtf8("\xc3\xbc")});
    QVERIFY(p.waitForFinished(5000));
    QCOMPARE(p.readAllStandardOutput(), QByteArray("seen\n"));
    QCOMPARE(p.exitCode(), 7);
  }

  void missingProgram() {
    QProcess p;
    KeepExactArguments(&p);
    p.start("/no/such/program", {QString::fromUtf8("\xc3\xbc")});
    QVERIFY(!p.waitForStarted(5000));
    QCOMPARE(p.error(), QProcess::FailedToStart);
  }
};

QTEST_GUILESS_MAIN(TestExactNames)
#include "test_exact_names.moc"
