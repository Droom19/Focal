#pragma once

#include <QDate>
#include <QJsonObject>
#include <QList>
#include <QString>

// How well the user remembered a card.
enum class Rating { Hard, Good, Easy };

// One question/answer card with simplified SM-2 scheduling data.
struct Flashcard {
    QString id;
    QString question;
    QString answer;
    double ease = 2.5;   // interval multiplier
    int interval = 0;    // days until next review (0 = new / again today)
    QDate due = QDate::currentDate();

    bool isDue(const QDate& today) const { return due <= today; }

    // Updates ease, interval and due date after a review.
    void review(Rating rating, const QDate& today);

    // Human-readable next interval for a rating, e.g. "3 days" (used on buttons).
    QString previewInterval(Rating rating) const;

    QJsonObject toJson() const;
    static Flashcard fromJson(const QJsonObject& o);
};

// A named collection of cards.
struct Deck {
    QString id;
    QString name;
    QList<Flashcard> cards;

    int dueCount(const QDate& today) const;

    QJsonObject toJson() const;
    static Deck fromJson(const QJsonObject& o);
};
