#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QString>

// A completed Pomodoro focus block.
struct FocusSession {
    QDateTime end;
    int minutes = 0;
    QString label;

    QJsonObject toJson() const
    {
        return {{"end", end.toString(Qt::ISODate)}, {"minutes", minutes}, {"label", label}};
    }

    static FocusSession fromJson(const QJsonObject& o)
    {
        return {QDateTime::fromString(o["end"].toString(), Qt::ISODate),
                o["minutes"].toInt(), o["label"].toString()};
    }
};
