#pragma once

#include <QDate>
#include <QWidget>

class DataStore;

// Painted month calendar (6 weeks x 7 days). Each day shows small colored
// tags for its tasks. Clicking a day selects it.
class MonthGrid : public QWidget {
    Q_OBJECT
public:
    explicit MonthGrid(DataStore* store, QWidget* parent = nullptr);

    void setMonth(const QDate& anyDayInMonth);
    void setSelectedDate(const QDate& date);
    QDate month() const { return m_month; }

signals:
    void dateClicked(const QDate& date);
    void dateDoubleClicked(const QDate& date);       // on empty space: add a task
    void taskDoubleClicked(const QString& taskId);   // on a task tag: edit it
    void taskMenuRequested(const QString& taskId, const QDate& date, const QPoint& globalPos);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    QDate firstVisibleDay() const;
    QRectF cellRect(int index) const;
    QDate dateAt(const QPointF& pos) const;
    int tagCapacity(const QRectF& cell) const;        // task tags that fit in a cell
    QRectF tagRect(const QRectF& cell, int row) const;
    QString taskAt(const QPointF& pos) const;          // id of the tag under pos (or "+more")

    DataStore* m_store;
    QDate m_month;      // first day of the shown month
    QDate m_selected;
};
