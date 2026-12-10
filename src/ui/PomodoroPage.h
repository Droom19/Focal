#pragma once

#include <QWidget>

class CandleWidget;
class DataStore;
class PomodoroTimer;
class ProgressRing;
class QLabel;
class QLineEdit;
class QPushButton;
class QVBoxLayout;

// Study > Pomodoro: the candle timer plus today's focus summary.
class PomodoroPage : public QWidget {
    Q_OBJECT
public:
    PomodoroPage(DataStore* store, PomodoroTimer* timer, QWidget* parent = nullptr);

private:
    void refreshTimer();     // clock, candle, buttons
    void refreshSummary();   // ring and list of today's sessions

    DataStore* m_store;
    PomodoroTimer* m_timer;
    CandleWidget* m_candle;
    QLabel* m_stage;
    QLabel* m_time;
    QLineEdit* m_intention;
    QPushButton* m_startButton;
    QPushButton* m_resetButton;
    QPushButton* m_skipButton;
    ProgressRing* m_ring;
    QVBoxLayout* m_sessionList;
};
