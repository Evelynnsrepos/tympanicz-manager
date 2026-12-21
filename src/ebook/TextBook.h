// TextBook: turns a plain text file into chapters of sentences for AudiobookMaker. Chapters come from
// heading lines ("Chapter 3", "II. Kapitel", "Prologue"); a text without any is cut into even parts.
#pragma once

#include <QCoreApplication>
#include <QList>
#include <QStringList>

class TextBook
{
    Q_DECLARE_TR_FUNCTIONS(TextBook)

public:
    struct Chapter { QString title; QStringList sentences; };

    static QString decode(const QByteArray &bytes);   // UTF-8 or UTF-16/32 with a BOM, else Latin-1
    static QList<Chapter> chapters(const QString &text);
};
