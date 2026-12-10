#pragma once

#include <QDate>
#include <QMap>
#include <QWidget>

class DataStore;

// GitHub-style calendar of the last ~3 months: one square per day,
// darker slate = more focus minutes. Hover a day to see its total.
class HeatmapWidget : public QWidget {
    Q_OBJECT
public:
    explicit HeatmapWidget(DataStore* store, QWidget* parent = nullptr);
    QSize sizeHint() const override { return {720, 190}; }

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private:
    static constexpr int Weeks = 14;
    QDate startDate() const;                 // Monday of the first column
    QRectF cellRect(int week, int day) const;
    QColor colorFor(int minutes) const;

    DataStore* m_store;
    QMap<QDate, int> m_minutes;
};
