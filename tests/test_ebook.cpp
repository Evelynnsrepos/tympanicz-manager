// Unit tests for EPUB helpers: spine order and language from OPF, chapter HTML clean-up, and the mapping
// between reading position and the whole-book progress Audiobookshelf stores.
#include <QTest>

#include "ebook/EbookReader.h"
#include "ebook/ReadAloud.h"
#include "ebook/ZipFile.h"

#include <QTemporaryDir>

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
    void language()
    {
        const auto lang = [](const char *tag) { return EbookReader::languageFromOpf(QByteArray("<metadata>") + tag + "</metadata>"); };
        QCOMPARE(lang("<dc:language>de-AT</dc:language>"), QString("de"));
        QCOMPARE(lang("<dc:language id=\"l\"> ger</dc:language>"), QString("de"));
        QCOMPARE(lang("<dc:language>en</dc:language>"), QString("en"));
        QCOMPARE(lang("<dc:language>und</dc:language>"), QString());
        QCOMPARE(lang(""), QString());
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
    void progressMapping()
    {
        QCOMPARE(EbookReader::bookProgress(0, 0, 4), 0.0);
        QCOMPARE(EbookReader::bookProgress(2, 0.5, 4), 0.625);
        QCOMPARE(EbookReader::bookProgress(3, 1.0, 4), 1.0);
        QCOMPARE(EbookReader::bookProgress(1, 0.5, 0), 0.0);
        const auto p = EbookReader::positionFromProgress(0.625, 4);
        QCOMPARE(p.first, 2);
        QCOMPARE(p.second, 0.5);
        QCOMPARE(EbookReader::positionFromProgress(1.0, 4).first, 3);   // finished -> last chapter, not past it
        QCOMPARE(EbookReader::positionFromProgress(1.0, 4).second, 1.0);
        QCOMPARE(EbookReader::positionFromProgress(-1, 4).first, 0);
    }
    void sentences()
    {
        const QStringList s = ReadAloud::sentencesFromHtml(
            "<h1>Chapter 1</h1><p>Hello there. \"Who are you?\" she asked! Wait...</p><p>Next para</p>");
        QCOMPARE(s, QStringList({"Chapter 1", "Hello there.", "\"Who are you?\"", "she asked!", "Wait...", "Next para"}));
    }
    void unzip()
    {
        QTemporaryDir tmp;
        QFile f(tmp.filePath("b.epub"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArray::fromBase64("UEsDBBQAAAAAAESIfl1vYassFAAAABQAAAAIAAAAbWltZXR5cGVhcHBsaWNhdGlvbi9lcHViK3ppcFBLAwQUAAAACABEiH5d9TUKYxIAAAAzAQAADwAAAE9FQlBTL2NoMS54aHRtbLMpsMtIzcnJVxgliSFt9AvsAFBLAwQUAAAAAABEiH5dgxbcjAEAAAABAAAACwAAAC4uL2V2aWwudHh0eFBLAQIUAxQAAAAAAESIfl1vYassFAAAABQAAAAIAAAAAAAAAAAAAACAAQAAAABtaW1ldHlwZVBLAQIUAxQAAAAIAESIfl31NQpjEgAAADMBAAAPAAAAAAAAAAAAAACAAToAAABPRUJQUy9jaDEueGh0bWxQSwECFAMUAAAAAABEiH5dgxbcjAEAAAABAAAACwAAAAAAAAAAAAAAgAF5AAAALi4vZXZpbC50eHRQSwUGAAAAAAMAAwCsAAAAowAAAAAA"));
        f.close();
        ZipFile zip(f.fileName());
        QVERIFY(zip.isReadable());
        QCOMPARE(zip.fileData("mimetype"), QByteArray("application/epub+zip"));
        QVERIFY(zip.fileData("OEBPS/ch1.xhtml").startsWith("<p>hello hello"));
        QVERIFY(zip.extractAll(tmp.filePath("out")));
        QVERIFY(QFile::exists(tmp.filePath("out/OEBPS/ch1.xhtml")));
        QVERIFY(!QFile::exists(tmp.filePath("evil.txt")));
    }
};

QTEST_MAIN(EbookTest)
#include "test_ebook.moc"
