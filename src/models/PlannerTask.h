#pragma once

#include <QColor>
#include <QDate>
#include <QJsonObject>
#include <QList>
#include <QSet>
#include <QString>
#include <QTime>

// A colored label for planner tasks (Class, Work, Personal, ...).
struct Category {
    QString id;
    QString name;
    QColor color;

    QJsonObject toJson() const { return {{"id", id}, {"name", name}, {"color", color.name()}}; }
    static Category fromJson(const QJsonObject& o)
    {
        return {o["id"].toString(), o["name"].toString(), QColor(o["color"].toString())};
    }
};

enum class Repeat { None, Daily, Weekly, Monthly };

// A planner task. Repeating tasks store one start date plus a rule,
// and remember which individual days were completed.
struct PlannerTask {
    QString id;
    QString title;
    QString categoryId;
    QDate date;                 // first (or only) day
    QTime time;                 // optional; invalid = no time (shown in Priorities)
    int minutes = 0;            // optional estimated duration
    Repeat repeat = Repeat::None;
    QList<int> weekdays;        // for Weekly: 1 = Monday ... 7 = Sunday
    QSet<QDate> completed;      // days on which this task was done

    bool occursOn(const QDate& d) const;
    bool isDoneOn(const QDate& d) const { return completed.contains(d); }
    void setDoneOn(const QDate& d, bool done);
    QString repeatText() const;  // e.g. "Every Fri, Sat"

    QJsonObject toJson() const;
    static PlannerTask fromJson(const QJsonObject& o);
};
