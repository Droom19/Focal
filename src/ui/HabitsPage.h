#pragma once

#include <QWidget>

class DataStore;
class QGridLayout;
class QLabel;

// "Habits & Deep Work" tab. The Habits view shows the current week with
// one toggle per day per habit and each habit's weekly completion.
class HabitsPage : public QWidget {
    Q_OBJECT
public:
    explicit HabitsPage(DataStore* store, QWidget* parent = nullptr);

private:
    QWidget* buildHabitsView();
    void refreshHabits();
    void addHabit();
    void editHabit(const QString& id);
    void deleteHabit(const QString& id);

    DataStore* m_store;
    QGridLayout* m_grid;
    QLabel* m_weekLabel;
};
