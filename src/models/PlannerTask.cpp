#include "PlannerTask.h"

#include <QJsonArray>
#include <QLocale>

bool PlannerTask::occursOn(const QDate& d) const
{
    if (!date.isValid() || d < date)
        return false;
    switch (repeat) {
    case Repeat::None:    return d == date;
    case Repeat::Daily:   return true;
    case Repeat::Weekly:
        return weekdays.isEmpty() ? d.dayOfWeek() == date.dayOfWeek()
                                  : weekdays.contains(d.dayOfWeek());
    case Repeat::Monthly:
        // Months without that day (e.g. the 31st) use their last day instead.
        return d.day() == qMin(date.day(), d.daysInMonth());
    }
    return false;
}

void PlannerTask::setDoneOn(const QDate& d, bool done)
{
    if (done)
        completed.insert(d);
    else
        completed.remove(d);
}

QString PlannerTask::repeatText() const
{
    switch (repeat) {
    case Repeat::None:    return {};
    case Repeat::Daily:   return QStringLiteral("Every day");
    case Repeat::Monthly: return QString("Monthly on day %1").arg(date.day());
    case Repeat::Weekly: {
        QList<int> days = weekdays.isEmpty() ? QList<int>{date.dayOfWeek()} : weekdays;
        std::sort(days.begin(), days.end());
        QStringList names;
        for (int d : days)
            names << QLocale(QLocale::English).dayName(d, QLocale::ShortFormat);
        return "Every " + names.join(", ");
    }
    }
    return {};
}

QJsonObject PlannerTask::toJson() const
{
    QJsonArray days, done;
    for (int d : weekdays)
        days.append(d);
    for (const QDate& d : completed)
        done.append(d.toString(Qt::ISODate));
    return {{"id", id}, {"title", title}, {"categoryId", categoryId},
            {"date", date.toString(Qt::ISODate)},
            {"time", time.isValid() ? time.toString("HH:mm") : QString()},
            {"minutes", minutes}, {"repeat", int(repeat)},
            {"weekdays", days}, {"completed", done}};
}

PlannerTask PlannerTask::fromJson(const QJsonObject& o)
{
    PlannerTask t;
    t.id = o["id"].toString();
    t.title = o["title"].toString();
    t.categoryId = o["categoryId"].toString();
    t.date = QDate::fromString(o["date"].toString(), Qt::ISODate);
    t.time = QTime::fromString(o["time"].toString(), "HH:mm");
    t.minutes = o["minutes"].toInt();
    t.repeat = Repeat(qBound(0, o["repeat"].toInt(), 3));
    for (const QJsonValue& v : o["weekdays"].toArray())
        t.weekdays.append(v.toInt());
    for (const QJsonValue& v : o["completed"].toArray())
        t.completed.insert(QDate::fromString(v.toString(), Qt::ISODate));
    return t;
}
