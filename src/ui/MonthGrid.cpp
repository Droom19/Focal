#include "MonthGrid.h"

#include <QContextMenuEvent>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>

#include "Theme.h"
#include "data/DataStore.h"

namespace {
constexpr double HeaderH = 30;
constexpr double Gap = 6;
constexpr double LineH = 20;
const QString MoreMarker = QStringLiteral("+more");   // taskAt() result for the "+N more" line
}

MonthGrid::MonthGrid(DataStore* store, QWidget* parent) : QWidget(parent), m_store(store)
{
    setMinimumSize(330, 300);
    setCursor(Qt::PointingHandCursor);
    setMonth(QDate::currentDate());
    m_selected = QDate::currentDate();
    connect(m_store, &DataStore::changed, this, qOverload<>(&QWidget::update));
}

void MonthGrid::setMonth(const QDate& anyDayInMonth)
{
    m_month = QDate(anyDayInMonth.year(), anyDayInMonth.month(), 1);
    update();
}

void MonthGrid::setSelectedDate(const QDate& date)
{
    m_selected = date;
    update();
}

QDate MonthGrid::firstVisibleDay() const
{
    return m_month.addDays(1 - m_month.dayOfWeek());   // Monday on or before the 1st
}

QRectF MonthGrid::cellRect(int index) const
{
    const double w = (width() - Gap * 6) / 7.0;
    const double h = (height() - HeaderH - Gap * 5) / 6.0;
    const int row = index / 7, col = index % 7;
    return QRectF(col * (w + Gap), HeaderH + row * (h + Gap), w, h);
}

QDate MonthGrid::dateAt(const QPointF& pos) const
{
    for (int i = 0; i < 42; ++i)
        if (cellRect(i).contains(pos))
            return firstVisibleDay().addDays(i);
    return {};
}

int MonthGrid::tagCapacity(const QRectF& cell) const
{
    return qMax(0, int((cell.height() - 36) / LineH));
}

QRectF MonthGrid::tagRect(const QRectF& cell, int row) const
{
    return QRectF(cell.left() + 5, cell.top() + 34 + row * LineH, cell.width() - 10, LineH - 3);
}

QString MonthGrid::taskAt(const QPointF& pos) const
{
    for (int i = 0; i < 42; ++i) {
        const QRectF cell = cellRect(i);
        if (!cell.contains(pos))
            continue;
        const QList<const PlannerTask*> tasks = m_store->tasksOn(firstVisibleDay().addDays(i));
        const int capacity = tagCapacity(cell);
        // When tasks overflow, the last line shows "+N more" instead of a tag.
        const int shown = tasks.size() > capacity ? capacity - 1 : int(tasks.size());
        for (int t = 0; t < shown; ++t)
            if (tagRect(cell, t).contains(pos))
                return tasks[t]->id;
        if (shown < tasks.size() && capacity > 0 && tagRect(cell, capacity - 1).contains(pos))
            return MoreMarker;
        return {};
    }
    return {};
}

void MonthGrid::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QLocale en(QLocale::English);
    const QDate today = QDate::currentDate();

    // Weekday header.
    QFont headerFont(Theme::FontFamily);
    headerFont.setPointSize(9);
    headerFont.setWeight(QFont::DemiBold);
    p.setFont(headerFont);
    p.setPen(Theme::TextMuted);
    for (int d = 0; d < 7; ++d) {
        const QRectF r = cellRect(d);
        p.drawText(QRectF(r.left(), 0, r.width(), HeaderH - 6), Qt::AlignCenter,
                   en.dayName(d + 1, QLocale::ShortFormat));
    }

    QFont dayFont(Theme::FontFamily);
    dayFont.setPointSize(10);
    QFont taskFont(Theme::FontFamily);
    taskFont.setPointSize(8);
    const QFontMetrics taskMetrics(taskFont);

    for (int i = 0; i < 42; ++i) {
        const QDate day = firstVisibleDay().addDays(i);
        const QRectF r = cellRect(i);
        const bool inMonth = day.month() == m_month.month();

        p.setPen(Qt::NoPen);
        p.setBrush(inMonth ? Theme::mix(Theme::Background, Theme::Surface, 0.45)
                           : Theme::mix(Theme::Background, Theme::Surface, 0.9));
        p.drawRoundedRect(r, 10, 10);
        if (day == m_selected) {
            p.setPen(QPen(Theme::Primary, 2));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 10, 10);
        }

        // Day number; today gets a filled slate circle.
        const QRectF num(r.left() + 6, r.top() + 5, 26, 26);
        p.setFont(dayFont);
        if (day == today) {
            p.setPen(Qt::NoPen);
            p.setBrush(Theme::Primary);
            p.drawEllipse(num);
            p.setPen(Theme::TextOnDark);
        } else {
            p.setPen(inMonth ? Theme::Text : Theme::mix(Theme::TextMuted, Theme::Surface, 0.4));
        }
        p.drawText(num, Qt::AlignCenter, QString::number(day.day()));

        // Task tags, then "+N more" if they don't fit.
        const QList<const PlannerTask*> tasks = m_store->tasksOn(day);
        const int capacity = tagCapacity(r);
        for (int t = 0; t < tasks.size() && t < capacity; ++t) {
            const QRectF tag = tagRect(r, t);
            if (t == capacity - 1 && tasks.size() > capacity) {
                p.setFont(taskFont);
                p.setPen(Theme::TextMuted);
                p.drawText(tag.adjusted(4, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft,
                           tr("+%1 more").arg(tasks.size() - t));
                break;
            }
            const PlannerTask* task = tasks[t];
            const QColor color = m_store->categoryById(task->categoryId).color;
            const bool done = task->isDoneOn(day);
            p.setPen(Qt::NoPen);
            p.setBrush(Theme::mix(color, Theme::Surface, done ? 0.9 : 0.72));
            p.drawRoundedRect(tag, 5, 5);
            p.setBrush(color);
            p.drawEllipse(QPointF(tag.left() + 8, tag.center().y()), 3, 3);

            QFont f = taskFont;
            f.setStrikeOut(done);
            p.setFont(f);
            p.setPen(done ? Theme::TextMuted : Theme::Text);
            const QRectF textRect = tag.adjusted(15, 0, -4, 0);
            p.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
                       taskMetrics.elidedText(task->title, Qt::ElideRight, int(textRect.width())));
        }
    }
}

void MonthGrid::mousePressEvent(QMouseEvent* event)
{
    const QDate d = dateAt(event->position());
    if (d.isValid())
        emit dateClicked(d);
}

void MonthGrid::mouseDoubleClickEvent(QMouseEvent* event)
{
    const QString task = taskAt(event->position());
    const QDate d = dateAt(event->position());
    if (task == MoreMarker)
        emit dateClicked(d);   // "+N more": show the full list in the side panel
    else if (!task.isEmpty())
        emit taskDoubleClicked(task);
    else if (d.isValid())
        emit dateDoubleClicked(d);
}

void MonthGrid::contextMenuEvent(QContextMenuEvent* event)
{
    const QString task = taskAt(event->pos());
    const QDate d = dateAt(event->pos());
    if (d.isValid())
        emit dateClicked(d);   // select the day too, so the side panel follows
    if (!task.isEmpty() && task != MoreMarker)
        emit taskMenuRequested(task, d, event->globalPos());
}
