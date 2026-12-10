#include "HeatmapWidget.h"

#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>

#include "Theme.h"
#include "data/DataStore.h"

namespace {
constexpr double LeftLabels = 40;   // room for "Mon / Wed / Fri"
constexpr double TopLabels = 22;    // room for month names
constexpr double Gap = 5;
}

HeatmapWidget::HeatmapWidget(DataStore* store, QWidget* parent) : QWidget(parent), m_store(store)
{
    setMouseTracking(true);
    setMinimumHeight(200);
    auto reload = [this] { m_minutes = m_store->focusMinutesByDay(); update(); };
    connect(m_store, &DataStore::changed, this, reload);
    reload();
}

QDate HeatmapWidget::startDate() const
{
    QDate today = QDate::currentDate();
    return today.addDays(-(today.dayOfWeek() - 1)).addDays(-7 * (Weeks - 1));
}

QRectF HeatmapWidget::cellRect(int week, int day) const
{
    const double cell = qMin((width() - LeftLabels) / Weeks - Gap, (height() - TopLabels - 30) / 7 - Gap);
    // Center the grid horizontally when the height is what limits the cell size.
    const double gridW = LeftLabels + Weeks * (cell + Gap) - Gap;
    const double left = (width() - gridW) / 2 + LeftLabels;
    return QRectF(left + week * (cell + Gap), TopLabels + day * (cell + Gap), cell, cell);
}

QColor HeatmapWidget::colorFor(int minutes) const
{
    const int goal = m_store->settings.dailyGoalMinutes;
    if (minutes <= 0)
        return Theme::SurfaceAlt;
    double level = minutes < goal * 0.5 ? 0.3 : minutes < goal ? 0.55 : minutes < goal * 1.5 ? 0.8 : 1.0;
    return Theme::mix(Theme::SurfaceAlt, Theme::Primary, level);
}

void HeatmapWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QFont small(Theme::FontFamily);
    small.setPointSize(8);
    p.setFont(small);

    const QLocale en(QLocale::English);
    const QDate start = startDate();
    const QDate today = QDate::currentDate();

    // Weekday labels.
    p.setPen(Theme::TextMuted);
    for (int d : {0, 2, 4}) {
        QRectF r = cellRect(0, d);
        p.drawText(QRectF(r.left() - LeftLabels, r.top(), LeftLabels - 8, r.height()), Qt::AlignRight | Qt::AlignVCenter,
                   en.dayName(d + 1, QLocale::ShortFormat));
    }

    int lastMonth = -1;
    for (int w = 0; w < Weeks; ++w) {
        const QDate monday = start.addDays(7 * w);
        if (monday.month() != lastMonth) {   // month label above the first week of each month
            lastMonth = monday.month();
            QRectF r = cellRect(w, 0);
            p.setPen(Theme::TextMuted);
            p.drawText(QRectF(r.left(), 0, 80, TopLabels - 4), Qt::AlignLeft | Qt::AlignVCenter,
                       en.monthName(monday.month(), QLocale::ShortFormat));
        }
        for (int d = 0; d < 7; ++d) {
            const QDate day = monday.addDays(d);
            if (day > today)
                continue;
            QRectF r = cellRect(w, d);
            p.setPen(Qt::NoPen);
            p.setBrush(colorFor(m_minutes.value(day)));
            p.drawRoundedRect(r, 4, 4);
            if (day == today) {
                p.setPen(QPen(Theme::Accent, 2));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 4, 4);
            }
        }
    }

    // Legend: Less [] [] [] [] [] More
    const double sq = 12;
    const int goal = m_store->settings.dailyGoalMinutes;
    const int samples[] = {0, goal / 4, goal * 3 / 4, goal, goal * 2};
    double x = width() - 5 * (sq + 4) - 40;
    const double y = height() - sq - 4;
    p.setPen(Theme::TextMuted);
    p.drawText(QRectF(x - 40, y - 2, 36, sq + 4), Qt::AlignRight | Qt::AlignVCenter, tr("Less"));
    for (int m : samples) {
        p.setPen(Qt::NoPen);
        p.setBrush(colorFor(m));
        p.drawRoundedRect(QRectF(x, y, sq, sq), 3, 3);
        x += sq + 4;
    }
    p.setPen(Theme::TextMuted);
    p.drawText(QRectF(x + 2, y - 2, 40, sq + 4), Qt::AlignLeft | Qt::AlignVCenter, tr("More"));
}

void HeatmapWidget::mouseMoveEvent(QMouseEvent* event)
{
    const QDate start = startDate();
    for (int w = 0; w < Weeks; ++w) {
        for (int d = 0; d < 7; ++d) {
            const QDate day = start.addDays(7 * w + d);
            if (day <= QDate::currentDate() && cellRect(w, d).contains(event->position())) {
                const int minutes = m_minutes.value(day);
                QString text = QLocale(QLocale::English).toString(day, "ddd, MMM d") +
                               QString(" · %1 min").arg(minutes);
                if (minutes >= m_store->settings.dailyGoalMinutes)
                    text += tr(" · goal met");
                QToolTip::showText(event->globalPosition().toPoint(), text, this);
                return;
            }
        }
    }
    QToolTip::hideText();
}
