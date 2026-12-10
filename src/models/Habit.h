#pragma once

#include <QColor>
#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QString>

// A recurring personal habit and the days it was completed.
struct Habit {
    QString id;
    QString name;
    QString emoji;
    QColor color;
    QSet<QDate> doneDays;

    bool isDone(const QDate& d) const { return doneDays.contains(d); }
    void toggle(const QDate& d)
    {
        if (!doneDays.remove(d))
            doneDays.insert(d);
    }

    QJsonObject toJson() const
    {
        QJsonArray days;
        for (const QDate& d : doneDays)
            days.append(d.toString(Qt::ISODate));
        return {{"id", id}, {"name", name}, {"emoji", emoji},
                {"color", color.name()}, {"doneDays", days}};
    }

    static Habit fromJson(const QJsonObject& o)
    {
        Habit h;
        h.id = o["id"].toString();
        h.name = o["name"].toString();
        h.emoji = o["emoji"].toString();
        h.color = QColor(o["color"].toString("#6F8FB0"));
        for (const QJsonValue& v : o["doneDays"].toArray())
            h.doneDays.insert(QDate::fromString(v.toString(), Qt::ISODate));
        return h;
    }
};
