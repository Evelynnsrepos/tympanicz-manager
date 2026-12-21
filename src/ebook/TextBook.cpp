// TextBook implementation: text decoding, chapter heading detection, and joining hard-wrapped lines
// back into paragraphs before they are split into sentences.
#include "TextBook.h"

#include "ReadAloud.h"

#include <QRegularExpression>
#include <QStringDecoder>

namespace {
constexpr int kPartWords = 3000;   // about 20 minutes of speech, for texts without chapters

bool isHeading(const QString &line)
{
    // The word and its number, then nothing, punctuation or a capitalised title: "Part one of the plan" is prose.
    static const QRegularExpression numbered(
        R"re(^(?:(?i:chapter|kapitel|part|teil|book|buch)\s+(?i:\d+|[ivxlc]+|one|two|three|four|five|six|seven|eight|nine|ten|eleven|twelve|eins|zwei|drei|vier|fünf|sechs|sieben|acht|neun|zehn|elf|zwölf)|(?i:\d+\.|[ivxlc]+\.|erstes|zweites|drittes|viertes|fünftes|sechstes|siebtes|achtes|neuntes|zehntes)\s+(?i:kapitel|teil|buch))(?:\s*[.:–—-].*|\s+["'„“]?[\p{Lu}\d].*)?$)re",
        QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression named(
        R"re(^(?:prologue|epilogue|foreword|preface|introduction|afterword|prolog|epilog|vorwort|nachwort|einleitung)[.:]?$)re",
        QRegularExpression::CaseInsensitiveOption);
    return line.size() <= 100 && (numbered.match(line).hasMatch() || named.match(line).hasMatch());
}
}

QString TextBook::decode(const QByteArray &bytes)
{
    QStringDecoder unicode(QStringConverter::encodingForData(bytes).value_or(QStringConverter::Utf8));
    const QString text = unicode(bytes);
    return unicode.hasError() ? QString::fromLatin1(bytes) : text;   // older files, mostly
}

QList<TextBook::Chapter> TextBook::chapters(const QString &text)
{
    QStringList lines = QString(text).replace("\r\n", "\n").replace('\r', '\n').split('\n');
    for (QString &l : lines)
        l = l.simplified();

    QList<Chapter> out;
    Chapter current{tr("Start"), {}};
    QString paragraph;
    bool anyHeading = false, spoken = false;   // spoken: the chapter has more than its own title
    const auto endParagraph = [&] {
        const QStringList s = ReadAloud::sentencesFromText(paragraph);
        spoken |= !s.isEmpty();
        current.sentences += s;
        paragraph.clear();
    };
    const auto endChapter = [&] {
        endParagraph();
        if (spoken)   // a heading alone is a line of the table of contents
            out.append(current);
        spoken = false;
    };
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const QString &line = lines[i];
        // Paragraph starts only, so a wrapped line that happens to begin with "Part 2" stays prose.
        if (paragraph.isEmpty() && isHeading(line)) {
            endChapter();
            anyHeading = true;
            QString title = line;
            // "CHAPTER I." with its name on the next line
            const QString next = lines.value(i + 1);
            if (!next.isEmpty() && next.size() <= 60 && !isHeading(next) && lines.value(i + 2).isEmpty()
                && !QString(".!?,;\"”“").contains(next.back())) {
                title += (title.endsWith('.') || title.endsWith(':') ? " " : ": ") + next;
                ++i;
            }
            current = {title, {title}};
        } else if (line.isEmpty()) {
            endParagraph();
        } else {
            paragraph += (paragraph.isEmpty() ? "" : " ") + line;
        }
    }
    endChapter();
    if (anyHeading || out.isEmpty())
        return out;

    const QStringList all = out.takeFirst().sentences;
    int words = 0;
    for (const QString &s : all) {
        if (out.isEmpty() || words >= kPartWords) {
            out.append({tr("Part %1").arg(out.size() + 1), {}});
            words = 0;
        }
        out.last().sentences.append(s);
        words += int(s.count(' ')) + 1;
    }
    return out;
}
