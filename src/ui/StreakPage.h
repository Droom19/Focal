#pragma once

#include <QWidget>

class DataStore;
class ProgressRing;
class QLabel;

// Study > Streak: current/best streak, today's goal ring and the heatmap.
class StreakPage : public QWidget {
    Q_OBJECT
public:
    explicit StreakPage(DataStore* store, QWidget* parent = nullptr);

private:
    void refresh();

    DataStore* m_store;
    ProgressRing* m_ring;
    QLabel* m_goalText;
    QLabel* m_current;
    QLabel* m_best;
};
