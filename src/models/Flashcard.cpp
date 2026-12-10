#include "Flashcard.h"

#include <cmath>

#include <QJsonArray>

namespace {
constexpr int MaxInterval = 3650;   // never schedule more than ~10 years ahead
constexpr double MinEase = 1.3, MaxEase = 5.0;

// Grows an interval in floating point and caps it before converting to int,
// so huge values can never overflow.
int grow(int interval, double factor)
{
    return int(std::round(qMin(double(MaxInterval), interval * factor)));
}
} // namespace

void Flashcard::review(Rating rating, const QDate& today)
{
    switch (rating) {
    case Rating::Hard:   // see it again soon (later in this same session)
        ease = qMax(MinEase, ease - 0.2);
        interval = 0;
        break;
    case Rating::Good:   // 1 day, then 3 days, then grow by ease
        interval = interval == 0 ? 1 : interval == 1 ? 3 : grow(interval, ease);
        break;
    case Rating::Easy:   // grow faster and make future intervals longer
        ease = qMin(MaxEase, ease + 0.15);
        interval = interval == 0 ? 4 : grow(interval, ease * 1.3);
        break;
    }
    due = today.addDays(interval);
}

QString Flashcard::previewInterval(Rating rating) const
{
    Flashcard copy = *this;
    copy.review(rating, QDate::currentDate());
    if (copy.interval == 0)
        return QStringLiteral("again today");
    return copy.interval == 1 ? QStringLiteral("1 day") : QString("%1 days").arg(copy.interval);
}

QJsonObject Flashcard::toJson() const
{
    return {{"id", id}, {"question", question}, {"answer", answer}, {"ease", ease},
            {"interval", interval}, {"due", due.toString(Qt::ISODate)}};
}

Flashcard Flashcard::fromJson(const QJsonObject& o)
{
    Flashcard c;
    c.id = o["id"].toString();
    c.question = o["question"].toString();
    c.answer = o["answer"].toString();
    c.ease = qBound(MinEase, o["ease"].toDouble(2.5), MaxEase);
    c.interval = qBound(0, o["interval"].toInt(), MaxInterval);
    c.due = QDate::fromString(o["due"].toString(), Qt::ISODate);
    if (!c.due.isValid())
        c.due = QDate::currentDate();
    return c;
}

int Deck::dueCount(const QDate& today) const
{
    int n = 0;
    for (const Flashcard& c : cards)
        n += c.isDue(today);
    return n;
}

QJsonObject Deck::toJson() const
{
    QJsonArray arr;
    for (const Flashcard& c : cards)
        arr.append(c.toJson());
    return {{"id", id}, {"name", name}, {"cards", arr}};
}

Deck Deck::fromJson(const QJsonObject& o)
{
    Deck d;
    d.id = o["id"].toString();
    d.name = o["name"].toString();
    for (const QJsonValue& v : o["cards"].toArray())
        d.cards.append(Flashcard::fromJson(v.toObject()));
    return d;
}
