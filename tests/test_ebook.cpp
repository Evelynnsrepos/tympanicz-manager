// Unit tests for EPUB helpers: spine order from OPF and chapter HTML clean-up.
#include <QTest>

#include "ebook/EbookReader.h"

class EbookTest : public QObject
{
    Q_OBJECT
private slots:
    void spineOrder()
    {
        const QByteArray opf = R"(<package><manifest>
            <item id="c2" href="text/ch%202.xhtml"/><item id="c1" href="text/ch1.xhtml"/><item id="css" href="s.css"/>
            </manifest><spine><itemref idref="c1"/><itemref idref="c2"/></spine></package>)";
        QCOMPARE(EbookReader::spineFromOpf(opf, "OEBPS"),
                 QStringList({"OEBPS/text/ch1.xhtml", "OEBPS/text/ch 2.xhtml"}));
    }
    void simplify()
    {
        const QString x = R"(<?xml version="1.0"?><html><head><title>T</title><style>p{}</style></head>
            <body><p>Hi</p><img src="../img/a.png"/></body></html>)";
        const QString h = EbookReader::simplifyChapter(x, "OEBPS/text", "/cache/book");
        QVERIFY(!h.contains("<head"));
        QVERIFY(h.contains("<p>Hi</p>"));
        QVERIFY(h.contains("file:///cache/book/OEBPS/img/a.png"));
    }
};

QTEST_MAIN(EbookTest)
#include "test_ebook.moc"
