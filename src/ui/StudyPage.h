#pragma once

#include <QWidget>

class DataStore;
class PomodoroTimer;
class SegmentedControl;

// "Study" tab: Pomodoro, Streak and Flashcards as sub-tabs.
class StudyPage : public QWidget {
    Q_OBJECT
public:
    StudyPage(DataStore* store, PomodoroTimer* timer, QWidget* parent = nullptr);
    void showPomodoro();

private:
    SegmentedControl* m_tabs;
};
