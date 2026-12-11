#pragma once

#include <QDate>
#include <QList>
#include <QWidget>

class BannerWidget;
class DataStore;
class PomodoroTimer;
class ProgressRing;
class SegmentedControl;
struct PlannerTask;
class QFrame;
class QLabel;
class QPushButton;
class QVBoxLayout;

// Home hub: today's priorities and agenda, a focus card that controls the
// shared Pomodoro timer, and a one-week mini calendar.
class TodayPage : public QWidget {
    Q_OBJECT
public:
    TodayPage(DataStore* store, PomodoroTimer* timer, QWidget* parent = nullptr);

signals:
    void newTaskRequested(bool scheduled);   // scheduled: preset a time (Agenda)
    void editTaskRequested(const QString& taskId);
    void deleteTaskRequested(const QString& taskId);
    void editProfileRequested();   // banner buttons open "Edit profile"
    void taskMenuRequested(const QString& taskId, const QDate& date, const QPoint& globalPos);
    void openPlanner(const QDate& date);
    void openPomodoro();

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void refresh();
    void refreshTimer();
    void refreshWeek();
    QFrame* listCard(const QString& title, QLabel*& counter, QVBoxLayout*& list, bool scheduled);
    // One task line: done check, time, title, category, duration, edit, delete.
    QWidget* taskRow(const PlannerTask* t, const QDate& day);
    void fillPending();   // Agenda's "Pending" view

    DataStore* m_store;
    PomodoroTimer* m_timer;
    QWidget* m_plainHeader;
    BannerWidget* m_banner;
    QWidget* m_bannerSpace;   // reserves room above the cards while a banner shows
    QLabel* m_subtitle;
    QLabel* m_priorityCount;
    QLabel* m_agendaCount;
    QVBoxLayout* m_priorities;
    QVBoxLayout* m_agenda;
    SegmentedControl* m_agendaMode;   // 0 = Today, 1 = Pending
    ProgressRing* m_ring;
    QPushButton* m_focusButton;
    QLabel* m_goalLabel;
    QLabel* m_weekLabel;
    QDate m_weekMonday;
    bool m_followWeek = true;   // the strip shows the current week
    QList<QPushButton*> m_dayButtons;
};
