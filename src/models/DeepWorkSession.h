#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QString>

// A timed deep-work block with a self-rated productivity score (1-5).
struct DeepWorkSession {
    QDateTime start;
    int minutes = 0;
    QString intention;
    int rating = 3;
    QString note;

    QJsonObject toJson() const
    {
        return {{"start", start.toString(Qt::ISODate)}, {"minutes", minutes},
                {"intention", intention}, {"rating", rating}, {"note", note}};
    }

    static DeepWorkSession fromJson(const QJsonObject& o)
    {
        return {QDateTime::fromString(o["start"].toString(), Qt::ISODate), o["minutes"].toInt(),
                o["intention"].toString(), o["rating"].toInt(3), o["note"].toString()};
    }
};
