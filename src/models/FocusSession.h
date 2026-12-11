#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QString>

// One Pomodoro focus block: finished (the candle burned down) or ended early
// with Skip / Reset / closing Focal. Only running time counts; pauses don't.
struct FocusSession {
    QString id;          // unique: lets a recovered session be recorded only once
    QDateTime start;     // first time the block was started
    QDateTime end;       // when it was recorded (stats use this day)
    int seconds = 0;     // real focused time
    bool completed = false;   // candle fully burned (earns the stars)
    QString label;

    int minutes() const { return seconds / 60; }

    QJsonObject toJson() const
    {
        return {{"id", id}, {"start", start.toString(Qt::ISODate)},
                {"end", end.toString(Qt::ISODate)}, {"seconds", seconds},
                {"minutes", minutes()},   // kept for older versions of Focal
                {"completed", completed}, {"label", label}};
    }

    static FocusSession fromJson(const QJsonObject& o)
    {
        FocusSession s;
        s.id = o["id"].toString();
        s.end = QDateTime::fromString(o["end"].toString(), Qt::ISODate);
        s.start = QDateTime::fromString(o["start"].toString(), Qt::ISODate);
        // Saves from before partial sessions only had whole, completed minutes.
        s.seconds = o.contains("seconds") ? o["seconds"].toInt() : o["minutes"].toInt() * 60;
        s.seconds = qMax(0, s.seconds);
        s.completed = o.contains("completed") ? o["completed"].toBool() : true;
        s.label = o["label"].toString();
        return s;
    }
};
