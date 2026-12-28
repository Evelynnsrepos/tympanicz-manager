// YearStats: turns a year of listening into the numbers on the wrapped cards. Pure, no network and no files
// (unit-tested in tests/test_wrapped.cpp).
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QVariantMap>

namespace YearStats {

struct Input {
    int year = 0;
    QJsonArray sessions;               // Audiobookshelf listening sessions, also of other years
    QJsonArray progress;               // Audiobookshelf mediaProgress, for the finished books
    QList<QJsonObject> plays;          // PlayLog::read
    QList<QJsonObject> serverPlays;    // PlayLog::readServerPlays
};

// {seconds, bookSeconds, podcastSeconds, musicSeconds, books, shows, artists, songs: [{itemId, title, author, seconds, plays}]
//  (the most first, at most 5; songs 50), authors: [{title, seconds}], narrator, bookCount, finished, songCount, plays,
//  days, busiest: {date, seconds}, streak, months: [12 x seconds], hours: [24 x seconds], mood, undated}
// mood: early | day | evening | night, when most of it happened. undated: seconds of music without a date.
QVariantMap of(const Input &in);

}
