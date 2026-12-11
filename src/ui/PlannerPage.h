#pragma once

#include <QDate>
#include <QWidget>

class DataStore;
class MonthGrid;
class QHBoxLayout;
class QLabel;
class QVBoxLayout;

// Monthly planner: calendar grid on the left, the selected day's tasks on
// the right (add, edit, complete, delete). Supports colored categories and
// daily / weekly / monthly repeating tasks.
class PlannerPage : public QWidget {
    Q_OBJECT
public:
    explicit PlannerPage(DataStore* store, QWidget* parent = nullptr);

    // showItsMonth: also flip the calendar to that date's month.
    void selectDate(const QDate& date, bool showItsMonth = true);
    void addTask(const QDate& date, const QTime& time = QTime());

    // Task actions, also used by the Today page.
    void editTask(const QString& id);
    void deleteTask(const QString& id);
    void duplicateTask(const QString& id);
    void setTaskDone(const QString& id, const QDate& day, bool done);
    // Right-click menu: Edit, Mark as done / not done, Duplicate, Delete.
    void showTaskMenu(const QString& id, const QDate& day, const QPoint& globalPos);

private:
    void refreshDay();
    void refreshLegend();

    DataStore* m_store;
    QDate m_selected;
    MonthGrid* m_grid;
    QLabel* m_monthLabel;
    QHBoxLayout* m_legend;
    QLabel* m_dayTitle;
    QLabel* m_daySummary;
    QVBoxLayout* m_dayTasks;
};
