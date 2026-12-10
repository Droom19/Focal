#pragma once

#include <QDateTime>
#include <QTimer>
#include <QWidget>

class DataStore;
class QLabel;
class QPushButton;
class QStackedWidget;
class QVBoxLayout;

// Deep Work log: a stopwatch for one focused task, a 1-5 rating at the end,
// this week's stats and the recent session history.
class DeepWorkView : public QWidget {
    Q_OBJECT
public:
    explicit DeepWorkView(DataStore* store, QWidget* parent = nullptr);

private:
    void start();
    void showRunning();   // switch to the stopwatch for DataStore::activeDeepWork
    void finish();
    void cancel();
    void updateClock();
    void refresh();

    DataStore* m_store;
    QTimer m_clock;

    QStackedWidget* m_state;      // 0 = idle, 1 = running
    QLabel* m_runningIntention;
    QLabel* m_elapsed;
    QLabel* m_weekSessions;
    QLabel* m_weekTime;
    QLabel* m_weekRating;
    QVBoxLayout* m_history;
};
