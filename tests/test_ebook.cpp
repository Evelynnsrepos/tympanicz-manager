// Unit tests for EPUB helpers: spine order and language from OPF, chapter HTML clean-up, text files to chapters
// (TextBook), the mapping between reading position and the whole-book progress Audiobookshelf stores, and
// keeping the place in audiobooks made on this device, which grow chapter by chapter (MadeBook).
#include <QTest>

#include "downloads/MadeBook.h"
#include "ebook/EbookReader.h"
#include "ebook/ReadAloud.h"
#include "ebook/TextBook.h"
#include "core/ZipFile.h"
#include "abs/AbsClient.h"
#include "sync/ProgressSync.h"

#include <QStandardPaths>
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
    void textChapters()
    {
        const auto c = TextBook::chapters(
            "My Book\r\n\r\nChapter 1. Down\r\nChapter 2. Up\r\n\r\nCHAPTER I.\r\nDown the Hole\r\n\r\nIt was dark. The first\r\n"
            "Part 2 lines wrap.\r\n\r\nPart one of the plan failed.\r\n\r\nKapitel 2: Der Weg\r\n\r\nHallo.\r\n\r\nEpilogue\r\n\r\nBye.\r\n");
        QStringList titles;
        for (const auto &ch : c)
            titles += ch.title;
        QCOMPARE(titles, QStringList({"Start", "CHAPTER I. Down the Hole", "Kapitel 2: Der Weg", "Epilogue"}));
        QCOMPARE(c[1].sentences, QStringList({"CHAPTER I. Down the Hole", "It was dark.", "The first Part 2 lines wrap.",
                                              "Part one of the plan failed."}));
        QVERIFY(TextBook::chapters(" \n\n").isEmpty());
        QCOMPARE(TextBook::chapters("Just a note.").value(0).sentences, QStringList({"Just a note."}));
        // No headings: parts of 3000 words, nothing lost.
        const auto parts = TextBook::chapters(QString("One two three four five. ").repeated(1300));
        QCOMPARE(parts.size(), 3);
        QCOMPARE(parts[0].sentences.size() + parts[1].sentences.size() + parts[2].sentences.size(), 1300);
    }
    void textEncoding()
    {
        QCOMPARE(TextBook::decode("\xEF\xBB\xBFgr\xC3\xBC\xC3\x9F"), QString::fromUtf8("grüß"));
        QCOMPARE(TextBook::decode("gr\xFC\xDF"), QString::fromUtf8("grüß"));
        QCOMPARE(TextBook::decode(QByteArray("\xFF\xFEh\0i\0", 6)), QString("hi"));
    }
    void madeAudiobookKeepsPlace()
    {
        QStandardPaths::setTestModeEnabled(true);
        QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
        AbsClient abs;
        {
            ProgressSync sync(&abs);
            const int before = sync.pendingCount();
            sync.record({{"itemId", "tts_file_1"}, {"duration", 100.0}}, 42.5, 10, false);
            QCOMPARE(sync.pendingCount(), before);   // never sent to the server
        }
        QCOMPARE(ProgressSync(&abs).resumeTime("tts_file_1", {}), 42.5);   // after a restart
    }
    void firstPartEndsWithChapterOne()
    {
        const QStringList few{"Short."}, lots{QString(2000, 'x')};
        const auto part = [](const QList<QPair<QString, QStringList>> &chapters) {
            MadeBook::Text t;
            for (const auto &c : chapters)
                t.add(c.first, c.second);
            return MadeBook::firstPart(t, "My Book");
        };
        QCOMPARE(part({{"My Book", lots}, {"Introduction", lots}, {"Chapter 1", lots}, {"Chapter 2", lots}}), 3);
        QCOMPARE(part({{"Start", lots}, {"For Anna", few}, {"The Boy", lots}, {"The Girl", lots}}), 3);
        QCOMPARE(part({{"Pages 1-10", lots}, {"Pages 11-20", lots}}), 1);
        QCOMPARE(part({{"", {}}, {"A", few}, {"B", few}, {"C", few}}), 2);   // a small text, the empty one is left out
        QCOMPARE(part({{"Only", few}}), 1);
    }
    void frontMatterIsNoChapter()
    {
        const QStringList few{"Short."}, lots{QString(7000, 'x')};
        MadeBook::Text t;
        t.add("Title Page", few);
        t.add("Table of  Contents", few);
        t.add("Dedication", few);
        t.add("Cover", lots);   // a real chapter with that name
        t.add("Chapter 1", {"It began.", "BookSite.com"});
        t.add("Chapter 2", {"It ended.", "booksite.com"});
        t.dropFrontMatter();
        QCOMPARE(t.titles, QStringList({"Dedication", "Cover", "Chapter 1", "Chapter 2"}));
        QCOMPARE(t.chapters.value(2), QStringList("It began."));
        QCOMPARE(t.chapters.value(3), QStringList("It ended."));
        MadeBook::Text only;
        only.add("Contents", few);
        only.dropFrontMatter();
        QCOMPARE(only.chapters.size(), 1);   // better than no book
    }
    void longChaptersAreCut()
    {
        MadeBook::Text t;
        QStringList novel;
        for (int i = 0; i < 1000; ++i)
            novel << QString(100, 'x') << (i % 5 == 4 ? QStringList{""} : QStringList());
        t.add("One", {QString(60000, 'x')});
        t.add("Two", novel);
        t.add("Three", QStringList(700, QString(100, 'y')));   // no paragraphs at all
        t.splitLong();
        QCOMPARE(t.titles, QStringList({"One", "Two, part 1", "Two, part 2", "Two, part 3", "Two, part 4",
                                        "Three, part 1", "Three, part 2", "Three, part 3"}));
        QCOMPARE(t.chapters[1] + t.chapters[2] + t.chapters[3] + t.chapters[4], novel);   // nothing lost
        QCOMPARE(t.chapters[1].last(), QString());                                        // cut after a paragraph
        QCOMPARE(t.chapters[5].size() + t.chapters[6].size() + t.chapters[7].size(), 700);
        const QList<QStringList> once = t.chapters;
        t.splitLong();
        QCOMPARE(t.chapters, once);
    }
    void madeBookGrows()
    {
        QTemporaryDir tmp;
        const MadeBook book(tmp.filePath("tts_1"));
        MadeBook::Text t;
        t.lang = "de";
        t.engine = "read4u";
        t.add("Vorwort", {QString(100, 'a')});
        t.add("Leer", {"b"});
        t.add("Kapitel 1", {QString(200, 'c'), "", QString(99, 'c')});
        QVERIFY(book.create({{"itemId", "tts_1"}, {"title", "Buch"}}, t));
        QCOMPARE(book.text().chapters, t.chapters);
        QVERIFY(book.addChapter(0, "a.m4a", 10));
        QVERIFY(MadeBook::partial(book.meta()));
        QCOMPARE(MadeBook::wholeDuration(book.meta()), 40.0);   // a quarter of the text took 10 s
        QVERIFY(book.addChapter(1, {}, 0));                        // nothing to say in it
        QVERIFY(book.addChapter(2, "c.m4a", 30));
        QVERIFY(!book.addChapter(2, "d.m4a", 30));
        const QVariantMap m = book.meta();
        QVERIFY(!MadeBook::partial(m));
        QCOMPARE(m.value("tracks").toList().size(), 2);
        QCOMPARE(m.value("chapters").toList().last().toMap().value("title").toString(), QString("Kapitel 1"));
        QCOMPARE(m.value("duration").toDouble(), 40.0);
        QCOMPARE(MadeBook::chapterAt(m, 12), 2);                // the text's third chapter
        QVERIFY(!MadeBook(tmp.filePath("gone")).patch({{"title", "x"}}));
        QVERIFY(!book.saveCover(QByteArray("no image")));
        QCOMPARE(MadeBook::fileName(2, "Who: \"me\"/you?"), QString("003 Who me you.m4a"));
    }
    void chaptersInAnyOrder()
    {
        QTemporaryDir tmp;
        const MadeBook book(tmp.filePath("tts_2"));
        MadeBook::Text t;
        for (int i = 0; i < 6; ++i)
            t.add(QString("Chapter %1").arg(i + 1), {QString(100, 'x')});
        QVERIFY(book.create({{"itemId", "tts_2"}, {"title", "Book"}}, t));
        QVERIFY(book.patch({{"wanted", QVariantList{1, 3, 5}}}));
        QVERIFY(book.addChapter(0, "1.m4a", 10));
        QVERIFY(book.addChapter(3, "4.m4a", 40));
        QVariantMap m = book.meta();
        QCOMPARE(MadeBook::missing(m), QList<int>({1, 2, 4, 5}));
        QCOMPARE(MadeBook::numbers(m.value("wanted")), QList<int>({1, 5}));
        QCOMPARE(MadeBook::wholeDuration(m), 100.0);   // two of the four that will be heard
        double left = 0;
        QCOMPARE(MadeBook::nextAfter(m, 4, &left), 1);
        QCOMPARE(left, 6.0);
        QCOMPARE(MadeBook::nextAfter(m, 15, &left), 4);   // the gap is behind the listener
        QCOMPARE(left, 35.0);

        QCOMPARE(MadeBook::startOf(m, 1), 10.0);
        QVERIFY(book.addChapter(1, "2.m4a", 20));   // into the gap
        QVERIFY(!book.addChapter(1, "2.m4a", 20));
        m = book.meta();
        const QVariantList tracks = m.value("tracks").toList(), chapters = m.value("chapters").toList();
        QCOMPARE(tracks.size(), 3);
        QCOMPARE(tracks[1].toMap().value("file").toString(), QString("2.m4a"));
        QCOMPARE(tracks[2].toMap().value("startOffset").toDouble(), 30.0);
        QCOMPARE(chapters[2].toMap().value("end").toDouble(), 70.0);
        QCOMPARE(m.value("duration").toDouble(), 70.0);
        QVERIFY(book.addChapter(5, "6.m4a", 5));
        QVERIFY(!MadeBook::partial(book.meta()));   // played to the end it is finished, with 3 and 5 skipped
        QCOMPARE(MadeBook::missing(book.meta()), QList<int>({2, 4}));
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
