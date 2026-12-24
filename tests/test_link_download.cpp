#include "link_download.h"

#include <QtTest>

class TestLinkDownload : public QObject {
  Q_OBJECT

private slots:
  void onlyWebAddresses() {
    QCOMPARE(LinkDownload::parse("  https://example.com/a.zip ").host(), QString("example.com"));
    QCOMPARE(LinkDownload::parse("example.com/a.zip").scheme(), QString("https"));
    QCOMPARE(LinkDownload::parse("example.com:8080/a.zip").port(), 8080);
    for (const char *bad : {"", "hello", "file:///etc/passwd", "ftp://example.com/a", "/home/me/a.zip",
                            "C:\\Users\\me\\a.zip", "gdrive:Photos/a.jpg", "--config=x", "https://",
                            "javascript:alert(1)", "https://example.com/a\nhttps://example.com/b"}) {
      QVERIFY2(!LinkDownload::parse(bad).isValid(), bad);
    }
  }

  void theNameInTheLink() {
    auto name = [](const char *url) { return LinkDownload::nameFrom(LinkDownload::parse(url)); };
    QCOMPARE(name("https://example.com/x/My%20film.mkv?token=1#t"), QString("My film.mkv"));
    QCOMPARE(name("https://example.com/download?id=5"), QString());
    QCOMPARE(name("https://example.com/get.php?id=5"), QString());
    QCOMPARE(name("https://example.com/"), QString());
    QCOMPARE(name("https://example.com/..%2F..%2Fevil.sh"), QString());
    QCOMPARE(name("https://example.com/a%0Ab.txt"), QString());
  }

  void theListCanHoldAnyName() {
    const QUrl url = LinkDownload::parse("https://example.com/a b,\"c\".zip?k=1,2");
    QCOMPARE(LinkDownload::list(url, "x, \"y\".zip"),
             QByteArray("\"https://example.com/a%20b,%22c%22.zip?k=1,2\",\"x, \"\"y\"\".zip\"\n"));
    QCOMPARE(LinkDownload::list(url, QString()).count(",\""), 0);
  }

  void noNameFromTheWebsite() {
    QVERIFY(LinkDownload::hasNoName("2026/12/23 20:21:12 NOTICE: Failed to copyurl: not all URLs "
                                    "copied successfully: CopyURL failed: filename not found in "
                                    "the Content-Disposition header"));
    QVERIFY(!LinkDownload::hasNoName("CopyURL failed: 404 Not Found"));
  }

  void theLinkIsNotOnTheCommandLine() {
    const QStringList a = LinkDownload::args("/tmp/list", "drive:In", false);
    QCOMPARE(a.first(), QString("copyurl"));
    QVERIFY(a.contains("--no-clobber") && a.contains("--header-filename"));
    QCOMPARE(a.mid(a.size() - 2), QStringList({"/tmp/list", "drive:In"}));
    QVERIFY(!LinkDownload::args("/tmp/list", "drive:In", true).contains("--header-filename"));
  }
};

QTEST_GUILESS_MAIN(TestLinkDownload)
#include "test_link_download.moc"
